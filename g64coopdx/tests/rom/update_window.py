#!/usr/bin/env python3
"""The start screen's UPDATE bar (docs/updates.md) in the window under Xvfb, with a test server on this machine.

The program pretends to be release v1.0.0 from glover-forge-linux.tar.gz (the updater's test variables, which only
builds that aren't releases read). Three rounds:

1. The server lists v9.9.9. The first page shows UPDATE with the value v9.9.9, and the choice stays on SINGLEPLAYER:
   A opens SINGLEPLAYER. Back on the first page UPDATE is the first row. A on it starts the download; the server has
   no SHA256SUMS, and the bar says FAILED.
2. The server lists v1.0.0. No bar shows, and the first page's rows don't have UPDATE.
3. settings.ini has check_updates=0: the program asks the server nothing. SETTINGS, ONLINE, CHECK FOR UPDATES turns
   the check on; it runs at once, and the bar shows.

    tests/rom/update_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --sign build/g64sign [--display :N]

It needs the ROM and Xvfb, and skips without them.
"""
import argparse
import http.server
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import Program, check  # noqa: E402


class Handler(http.server.BaseHTTPRequestHandler):
    tag = "v9.9.9"
    log = []

    def log_message(self, *args):
        pass

    def do_GET(self):
        Handler.log.append(self.path)
        if self.path == "/releases":
            body = json.dumps([{"tag_name": Handler.tag, "draft": False, "prerelease": True}]).encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        self.send_error(404)


def rows_of(text, page):
    """The rows of each showing of a page, from G64_LAUNCHER_LOG's lines."""
    lines = text.splitlines()
    found = []
    for k, line in enumerate(lines):
        if line == "start screen page: " + page and k + 1 < len(lines) and lines[k + 1].startswith("start screen rows:"):
            found.append([r.strip() for r in lines[k + 1][len("start screen rows:"):].split(",")])
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default=os.environ.get("GLOVER_ROM", ""))
    ap.add_argument("--exe", required=True)
    ap.add_argument("--sign", required=True)
    ap.add_argument("--display")
    args = ap.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("skipped: no ROM")
        return 0
    if not args.display and not shutil.which("Xvfb"):
        print("skipped: no Xvfb")
        return 0
    xvfb = None
    display = args.display
    if not display:
        rd, wr = os.pipe()
        xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"],
                                pass_fds=(wr,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(wr)
        display = ":" + os.read(rd, 16).decode().strip()
    work = tempfile.mkdtemp(prefix="update-window-")
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    ok = True
    try:
        subprocess.check_call([args.sign, "keygen", os.path.join(work, "private.txt"), os.path.join(work, "public.txt")],
                              stdout=subprocess.DEVNULL)
        env = {"G64_UPDATE_TEST_URL": "http://127.0.0.1:%d" % server.server_address[1],
               "G64_UPDATE_TEST_KEY": open(os.path.join(work, "public.txt")).read().strip(),
               "G64_UPDATE_TEST_VERSION": "v1.0.0", "G64_UPDATE_TEST_BUILD": "glover-forge-linux.tar.gz"}
        wait = ["w"] * 24

        # 1. A newer release.
        Handler.tag, Handler.log = "v9.9.9", []
        keys = wait + ["a", "w", "w", "b", "w", "w", "up", "a"] + ["w"] * 8
        p = Program(args, work, "newer", display, dict(env, G64_LAUNCHER_KEYS=",".join(keys)), [])
        try:
            shown = p.wait_for(r"start screen update: v9\.9\.9", 60) is not None
            failed = p.wait_for(r"start screen update: FAILED", 60) is not None
            text = p.text()
        finally:
            p.stop()
        ok &= check(shown, "the bar shows v9.9.9")
        ok &= check("start screen page: SINGLEPLAYER" in text, "the choice stays on SINGLEPLAYER when the bar comes")
        main_rows = rows_of(text, "MAIN")
        ok &= check(any(r and r[0] == "UPDATE" for r in main_rows), "UPDATE is the first page's first row (%s)" % main_rows)
        ok &= check(failed, "A on UPDATE downloads; without SHA256SUMS the bar says FAILED")
        ok &= check("/releases" in Handler.log and "/download/v9.9.9/SHA256SUMS" in Handler.log,
                    "the check and the download asked the server (%s)" % Handler.log)

        # 2. The same version.
        Handler.tag, Handler.log = "v1.0.0", []
        keys = wait + ["a", "w", "w", "b"] + ["w"] * 8
        p = Program(args, work, "same", display, dict(env, G64_LAUNCHER_KEYS=",".join(keys)), [])
        try:
            p.wait_for(r"start screen page: SINGLEPLAYER", 60)
            time.sleep(3)
            text = p.text()
        finally:
            p.stop()
        main_rows = rows_of(text, "MAIN")
        ok &= check("/releases" in Handler.log, "the check asked the server")
        ok &= check("start screen update:" not in text and len(main_rows) >= 2
                    and all("UPDATE" not in r for r in main_rows), "no bar without a newer release (%s)" % main_rows)

        # 3. The setting off, then on from ONLINE.
        Handler.tag, Handler.log = "v9.9.9", []
        home = os.path.join(work, "off")
        os.makedirs(os.path.join(home, "g64coopdx", "Glover"), exist_ok=True)
        with open(os.path.join(home, "g64coopdx", "Glover", "settings.ini"), "w") as f:
            f.write("[updates]\ncheck_updates=0\n")
        # SETTINGS is the fourth row, ONLINE the third of SETTINGS, CHECK FOR UPDATES the third of ONLINE.
        keys = wait + ["down", "down", "down", "a", "w", "down", "down", "a", "w", "down", "down", "a"] + ["w"] * 16
        p = Program(args, work, "off", display, dict(env, G64_LAUNCHER_KEYS=",".join(keys)), [])
        try:
            p.wait_for(r"start screen page: ONLINE", 60)
            asked_before = list(Handler.log)
            shown = p.wait_for(r"start screen update: v9\.9\.9", 30) is not None
            text = p.text()
        finally:
            p.stop()
        online_rows = rows_of(text, "ONLINE")
        ok &= check(asked_before == [], "with the setting off the program asks nothing (%s)" % asked_before)
        ok &= check(any("CHECK FOR UPDATES" in r for r in online_rows), "ONLINE has CHECK FOR UPDATES (%s)" % online_rows)
        ok &= check(shown and "/releases" in Handler.log, "turned on, the check runs and the bar shows")
        with open(os.path.join(home, "g64coopdx", "Glover", "settings.ini")) as f:
            ok &= check("check_updates=1" in f.read(), "settings.ini keeps the setting")
    finally:
        server.shutdown()
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        if ok:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("the files: %s" % work)
    print("%s the UPDATE bar in the window" % ("ok  " if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
