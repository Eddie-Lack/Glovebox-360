#!/usr/bin/env python3
"""The updater's whole path against a test server on this machine: the check, the download, the signature and hash,
the unpack, the install and the restart. The program is tests/net/update_live.c, the real updater in a made-up
install.

    tests/net/update_live.py --exe build/tests/update_live --sign build/g64sign
    tests/net/update_live.py --exe build/tests/update_live.exe --sign build/g64sign --wine tools/wine.sh

Three rounds, each with a new install of version v1.0.0 and a release v9.9.9:

1. A good release: the bar shows v9.9.9, the program installs it and restarts as the new one. The new files are in
   place, the player's own file and an old pack stay, the user folder's staging is gone, and no .new or .old file is
   left (on Windows after one more start).
2. A release signed with another key: FAILED, and the install is unchanged.
3. A release whose archive was changed after it was signed: FAILED, and the install is unchanged.

The key pair is made for the test and deleted with its folder. The server serves the release list chunked, and each
download through a redirect. With --tls it serves HTTPS with a certificate made for the test (needs openssl), which
the program trusts through G64_AP_CA_FILE.
"""
import argparse
import hashlib
import http.server
import json
import os
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
import time

TAG = "v9.9.9"


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    files = {}
    log = []
    base = ""

    def log_message(self, *args):
        pass

    def do_GET(self):
        Handler.log.append(self.path)
        agent = self.headers.get("User-Agent", "")
        if agent != "g64coopdx-update":
            self.send_error(403)
            return
        if self.path == "/releases":
            body = json.dumps([{"tag_name": TAG, "draft": False, "prerelease": True, "assets": []}]).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            for k in range(0, len(body), 7):
                part = body[k:k + 7]
                self.wfile.write(b"%x\r\n%s\r\n" % (len(part), part))
            self.wfile.write(b"0\r\n\r\n")
            return
        prefix = "/download/%s/" % TAG
        if self.path.startswith(prefix):
            self.send_response(302)
            # As GitHub's: an absolute address with a long signed query (about 540 characters in 2026; here more).
            query = "X-Amz-Credential=a%2Fb%2Bc&X-Amz-Signature=" + "0123456789abcdef" * 80 + "&response-content-type=x+y"
            self.send_header("Location", "%s/files/%s?%s" % (Handler.base, self.path[len(prefix):], query))
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        name = self.path[len("/files/"):].split("?")[0] if self.path.startswith("/files/") else None
        if name in Handler.files:
            data = Handler.files[name]
            self.send_response(200)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        self.send_error(404)


def check(ok, what):
    print("%s: %s" % ("ok" if ok else "FAILED", what))
    sys.stdout.flush()
    return ok


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def read(path):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return None


def make_release(args, work, windows, exe_name, asset, key_dir, tamper):
    """The release's archive, SHA256SUMS and its signature, in the server's table."""
    top = os.path.join(work, "release", "glover-forge-linux")
    shutil.rmtree(os.path.join(work, "release"), ignore_errors=True)
    os.makedirs(top)
    shutil.copy(args.exe, os.path.join(top, exe_name))
    write(os.path.join(top, "g64-build.txt"), asset + "\n")
    write(os.path.join(top, "version.txt"), "new\n")
    write(os.path.join(top, "packs", "new", "pack.txt"), "new pack\n")
    archive = os.path.join(work, "release", asset)
    if windows:
        subprocess.check_call(["zip", "-q", "-r", archive, "."], cwd=top)
    else:
        subprocess.check_call(["tar", "czf", archive, "glover-forge-linux"], cwd=os.path.dirname(top))
    data = open(archive, "rb").read()
    sums = "version %s\n%s  %s\n" % (TAG, hashlib.sha256(data).hexdigest(), asset)
    sums_path = os.path.join(work, "release", "SHA256SUMS")
    write(sums_path, sums)
    env = dict(os.environ)
    env["G64_UPDATE_KEY"] = read(os.path.join(key_dir, "private.txt")).strip()
    subprocess.check_call([args.sign, "sign", sums_path, sums_path + ".sig"], env=env, stdout=subprocess.DEVNULL)
    if tamper:
        data += b"changed"
    Handler.files = {asset: data, "SHA256SUMS": sums.encode(), "SHA256SUMS.sig": open(sums_path + ".sig", "rb").read()}


def install(work, exe, exe_name, asset):
    prog = os.path.join(work, "program")
    shutil.rmtree(prog, ignore_errors=True)
    os.makedirs(prog)
    shutil.copy(exe, os.path.join(prog, exe_name))
    write(os.path.join(prog, "g64-build.txt"), asset + "\n")
    write(os.path.join(prog, "version.txt"), "old\n")
    write(os.path.join(prog, "player.txt"), "mine\n")
    write(os.path.join(prog, "packs", "old", "pack.txt"), "old pack\n")
    user = os.path.join(work, "user")
    shutil.rmtree(user, ignore_errors=True)
    os.makedirs(user)
    return prog, user


def host_path(args, path):
    return ("Z:" + path.replace("/", "\\")) if args.wine else path


def run(args, prog, exe_name, user, port, pub, wait_for, extra=None):
    env = dict(os.environ)
    env.update(extra or {})
    if args.cert:
        env["G64_UPDATE_TEST_URL"] = "https://localhost:%d" % port
        env["G64_AP_CA_FILE"] = host_path(args, args.cert)
    else:
        env["G64_UPDATE_TEST_URL"] = "http://127.0.0.1:%d" % port
    env["G64_UPDATE_TEST_KEY"] = pub
    env["G64_UPDATE_TEST_VERSION"] = "v1.0.0"
    env["G64_UPDATE_TEST_USER"] = ("Z:" + user.replace("/", "\\") + "\\") if args.wine else user + "/"
    cmd = [os.path.join(prog, exe_name)]
    if args.wine:
        env["WINEDEBUG"] = "-all"
        if args.wineprefix:
            env["WINEPREFIX"] = args.wineprefix
        cmd = [args.wine] + cmd
    p = subprocess.Popen(cmd, env=env, cwd=prog, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    deadline = time.time() + (240 if args.wine else 60)
    result = ""
    while time.time() < deadline:
        result = read(os.path.join(prog, "result.txt")) or ""
        if any(line.startswith(wait_for) or line.startswith("end:") for line in result.splitlines()):
            break
        time.sleep(0.2)
    try:
        p.wait(timeout=60)
    except subprocess.TimeoutExpired:
        p.kill()
    # The restarted program on Windows is another process: give it a moment to end.
    time.sleep(3 if args.wine else 0.2)
    return read(os.path.join(prog, "result.txt")) or ""


def leftovers(prog):
    found = []
    for root, _, files in os.walk(prog):
        for f in files:
            if f.endswith(".new") or f.endswith(".old"):
                found.append(os.path.relpath(os.path.join(root, f), prog))
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--sign", required=True)
    ap.add_argument("--wine")
    ap.add_argument("--wineprefix")
    ap.add_argument("--keep", action="store_true")
    ap.add_argument("--tls", action="store_true")
    args = ap.parse_args()
    args.exe = os.path.abspath(args.exe)
    args.sign = os.path.abspath(args.sign)
    if args.wine and os.path.exists(args.wine):
        args.wine = os.path.abspath(args.wine)
    windows = args.exe.endswith(".exe")
    if windows and not args.wine:
        print("skipped: no Wine")
        return 0
    exe_name = "g64coopdx.exe" if windows else "g64coopdx"
    asset = "glover-forge-windows.zip" if windows else "glover-forge-linux.tar.gz"
    work = tempfile.mkdtemp(prefix="update-live-")
    args.cert = None
    if args.tls:
        if not shutil.which("openssl"):
            print("skipped: no openssl")
            return 0
        args.cert = os.path.join(work, "cert.pem")
        key = os.path.join(work, "key.pem")
        subprocess.check_call(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj",
                               "/CN=localhost", "-addext", "subjectAltName=DNS:localhost", "-keyout", key, "-out",
                               args.cert], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    if args.tls:
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(args.cert, key)
        server.socket = ctx.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_address[1]
    Handler.base = ("https://localhost:%d" if args.tls else "http://127.0.0.1:%d") % port
    ok = True
    try:
        keys = os.path.join(work, "keys")
        os.makedirs(keys)
        subprocess.check_call([args.sign, "keygen", os.path.join(keys, "private.txt"), os.path.join(keys, "public.txt")],
                              stdout=subprocess.DEVNULL)
        pub = read(os.path.join(keys, "public.txt")).strip()

        # 1. A good release.
        make_release(args, work, windows, exe_name, asset, keys, False)
        prog, user = install(work, args.exe, exe_name, asset)
        Handler.log = []
        result = run(args, prog, exe_name, user, port, pub, "restarted:")
        lines = result.splitlines()
        ok &= check("bar: " + TAG in lines, "the bar shows %s (%s)" % (TAG, ", ".join(lines)))
        ok &= check("bar: INSTALLING" in lines and "bar: RESTARTING" in lines, "the bar shows the install and the restart")
        ok &= check("restarted: new" in lines, "the new program started")
        ok &= check(read(os.path.join(prog, "version.txt")) == "new\n", "the new files are in place")
        ok &= check(read(os.path.join(prog, "packs", "new", "pack.txt")) == "new pack\n", "a new folder is made")
        ok &= check(read(os.path.join(prog, "player.txt")) == "mine\n", "the player's own file stays")
        ok &= check(read(os.path.join(prog, "packs", "old", "pack.txt")) == "old pack\n", "a file the release lacks stays")
        ok &= check(not os.path.exists(os.path.join(user, "update")), "the staging folder is gone")
        ok &= check("/download/%s/SHA256SUMS.sig" % TAG in Handler.log, "the signature was fetched")
        if windows:
            # The start after the restart removes the .old files that the running program kept.
            os.remove(os.path.join(prog, "result.txt"))
            run(args, prog, exe_name, user, port, pub, "restarted:")
            ok &= check(not os.path.exists(os.path.join(prog, "g64-update-old.txt")), "the list of .old files is gone")
        ok &= check(leftovers(prog) == [], "no .new or .old file is left (%s)" % leftovers(prog))

        # 2. The install held as a game holds it: nothing changes until the hold ends, then the update goes on.
        make_release(args, work, windows, exe_name, asset, keys, False)
        prog, user = install(work, args.exe, exe_name, asset)
        result = run(args, prog, exe_name, user, port, pub, "restarted:", {"LIVE_HOLD": "1"})
        lines = result.splitlines()
        ok &= check("held: old" in lines, "a held install waits after the download (%s)" % ", ".join(lines))
        ok &= check("restarted: new" in lines and read(os.path.join(prog, "version.txt")) == "new\n",
                    "the hold's end installs and restarts")

        # 3. A release build: the test variables count for nothing, and the test server gets no request. Its version
        # is newer than any release: GitHub's answer, if one comes, shows no bar either.
        prog, user = install(work, args.exe, exe_name, asset)
        Handler.log = []
        p_extra = {"LIVE_VERSION": "v99.0.0"}
        result = run(args, prog, exe_name, user, port, pub, "end:", p_extra)
        lines = result.splitlines()
        ok &= check(Handler.log == [], "a release build doesn't use the test server (%s)" % Handler.log)
        ok &= check(not any(line.startswith("bar:") for line in lines) and read(os.path.join(prog, "version.txt"))
                    == "old\n", "a release build shows no bar from the test variables (%s)" % ", ".join(lines))

        # 4. A release signed with another key, 5. an archive changed after the signature.
        for name, other_key, tamper in (("another key", True, False), ("a changed archive", False, True)):
            sign_dir = keys
            if other_key:
                sign_dir = os.path.join(work, "other")
                os.makedirs(sign_dir, exist_ok=True)
                subprocess.check_call([args.sign, "keygen", os.path.join(sign_dir, "private.txt"),
                                       os.path.join(sign_dir, "public.txt")], stdout=subprocess.DEVNULL)
            make_release(args, work, windows, exe_name, asset, sign_dir, tamper)
            prog, user = install(work, args.exe, exe_name, asset)
            result = run(args, prog, exe_name, user, port, pub, "restarted:")
            lines = result.splitlines()
            ok &= check("end: FAILED" in lines, "%s: the bar says FAILED (%s)" % (name, ", ".join(lines)))
            ok &= check(read(os.path.join(prog, "version.txt")) == "old\n" and leftovers(prog) == []
                        and not os.path.exists(os.path.join(prog, "packs", "new")),
                        "%s: the install is unchanged" % name)
            shutil.rmtree(os.path.join(work, "other"), ignore_errors=True)
    finally:
        server.shutdown()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("the files: %s" % work)
    print("%s the updater's whole path%s%s" % ("ok  " if ok else "FAIL", " over HTTPS" if args.tls else "",
                                               " under Wine" if windows else ""))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
