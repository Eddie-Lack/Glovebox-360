#!/usr/bin/env python3
"""The VR mode's OpenXR layer (--vr, docs/vr.md), in the window under Xvfb, with Monado's simulated headset.

A game alone in Atlantis 1 (level 10), with no input:

1. Without VR. Its hash at frame 300 is the one the others must give.
2. With --vr and no runtime (XR_RUNTIME_JSON names a file that isn't there). The log says which step failed and that
   the game is drawn flat. The game runs, and its hash is the same.
3. With --vr under Monado: monado-service with its simulated headset (SIMULATED_ENABLE), two simulated simple
   controllers (SIMULATED_LEFT and SIMULATED_RIGHT) and its null compositor (XRT_COMPOSITOR_NULL), which needs no
   display and no headset. The log names the runtime, the system, the OpenGL extension, the swapchains and the
   reference space. The session runs and frames are submitted, with no failed step. The controllers' action set is
   attached, the runtime takes the bindings of every profile, and it binds both hands to the simple controller's
   profile. The simulated controllers press nothing: vr_window.py feeds the mapping instead.
   The window's mirror shows the level in both eyes, and the eyes differ. The hash is the same.
4. With --vr under Monado, the service is stopped after 100 frames. The session ends, the log says the game is drawn
   flat, and the game goes on to the same hash. The window then shows one flat picture, not two eyes.
5. With --vr under Monado, two games from the start screen (SINGLEPLAYER's LEVEL SELECT, each left at frame 420): each
   game starts its own session, submits frames and ends it, and both give the same hash at frame 300.

    tests/rom/vr_xr.py --exe weemitt/build/studio64/weemitt-studio [--keep]

It needs the ROM and Xvfb, and skips without them. Without monado-service, or without an OpenXR loader, it runs only
1 and 2. Each Monado run has its own XDG_RUNTIME_DIR: the service's socket is there.
"""
import argparse
import glob
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import Program, check, free_port  # noqa: E402
from vr_window import busy, eye, read_png  # noqa: E402

LOADERS = ["/usr/lib/x86_64-linux-gnu/libopenxr_loader.so.1", "/usr/lib/libopenxr_loader.so.1",
           "/usr/local/lib/libopenxr_loader.so.1"]


def monado_runtime():
    """The runtime manifest of Monado, or None."""
    for path in [os.environ.get("G64_MONADO_JSON", "")] + glob.glob("/usr/share/openxr/1/openxr_monado.json") + \
            glob.glob("/usr/local/share/openxr/1/openxr_monado.json"):
        if path and os.path.exists(path):
            return path
    return None


class Monado:
    """monado-service with the simulated headset and the null compositor, in its own runtime folder."""

    def __init__(self, work, name, extra=None):
        self.dir = os.path.join(work, name + "-xdg")
        os.makedirs(self.dir, mode=0o700, exist_ok=True)
        env = dict(os.environ, XDG_RUNTIME_DIR=self.dir, XRT_COMPOSITOR_NULL="1", SIMULATED_ENABLE="1", **(extra or {}))
        self.out = open(os.path.join(work, name + "-monado.out"), "w")
        # The service quits when its standard input closes or fails: it gets a pipe that stays open.
        self.proc = subprocess.Popen(["monado-service"], env=env, stdin=subprocess.PIPE, stdout=self.out,
                                     stderr=subprocess.STDOUT)
        end = time.time() + 20
        while time.time() < end and not os.path.exists(os.path.join(self.dir, "monado_comp_ipc")):
            if self.proc.poll() is not None:
                break
            time.sleep(0.1)
        self.ready = os.path.exists(os.path.join(self.dir, "monado_comp_ipc"))

    def stop(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
        if self.proc.stdin:
            self.proc.stdin.close()
        self.out.close()


def run(args, work, display, name, env, extra, frames, during=None):
    """A game alone in level 10. Returns its hash at frame 300, the pictures of the frames and the program's output."""
    port = free_port(socket.SOCK_DGRAM)
    shots = os.path.join(work, name + "-")
    env = dict(env, WEEMITT_WINDOW_SIZE="1280x640", G64_TEST_HASH="300", SDL_VIDEO_WINDOW_POS="0,0")
    if frames:
        env["G64_TEST_SHOTS"] = shots + ":" + ",".join(str(f) for f in frames)
    program = Program(args, work, name, display, env,
                      ["--host", str(port), "--start-alone", "--start-level", "10"] + extra)
    try:
        if during:
            during(program)
        m = program.wait_for(r"test hash: host frame 300: ([0-9a-f]+)", 180)
        paths = ["%s%05d.png" % (shots, f) for f in frames]
        end = time.time() + 20
        while time.time() < end and not all(os.path.exists(p) for p in paths):
            time.sleep(0.2)
        time.sleep(0.5)
    finally:
        program.stop()
    text = program.text()
    if not m or not all(os.path.exists(p) for p in paths):
        return None, None, text
    return m.group(1), paths, text


def has(text, pattern):
    return re.search(pattern, text) is not None


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--keep", action="store_true", help="keep the pictures and the logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("vr_xr: skipped, no ROM (set GLOVER_ROM)")
        return
    if shutil.which("Xvfb") is None:
        print("vr_xr: skipped, no Xvfb")
        return
    work = tempfile.mkdtemp(prefix="vrxr-")
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    ok = True
    try:
        ok = checks(args, work, display)
    finally:
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("vr_xr: the pictures and the logs are in %s" % work)
        print("vr_xr: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


def checks(args, work, display):
    ok = True
    flat, _, _ = run(args, work, display, "flat", {}, [], [])
    ok &= check(flat is not None, "without VR, the game gives its hash at frame 300")
    if not ok:
        return False

    missing = os.path.join(work, "no-runtime.json")
    none, _, text = run(args, work, display, "none", {"XR_RUNTIME_JSON": missing}, ["--vr"], [])
    line = re.search(r"g64coopdx: vr: OpenXR: .*the game is drawn flat", text)
    ok &= check(line is not None, "without a runtime, one line says why and that the game is drawn flat (%s)"
                % (line.group(0) if line else "no line"))
    ok &= check(not has(text, r"vr: session running"), "without a runtime, no session runs")
    ok &= check(none == flat, "without a runtime, the hash at frame 300 is the same (%s, %s)" % (flat, none))

    runtime = monado_runtime()
    loader = any(os.path.exists(p) for p in LOADERS)
    if shutil.which("monado-service") is None or runtime is None or not loader:
        print("vr_xr: the Monado runs skipped: %s" % (
            "no monado-service" if shutil.which("monado-service") is None else
            "no Monado runtime manifest" if runtime is None else "no OpenXR loader (libopenxr_loader.so.1)"))
        return ok

    # The simulated headset with two simulated simple controllers: the runtime binds the khr/simple_controller profile.
    monado = Monado(work, "xr", {"SIMULATED_LEFT": "simple", "SIMULATED_RIGHT": "simple"})
    try:
        ok &= check(monado.ready, "monado-service runs with the simulated headset")
        if not monado.ready:
            return False
        env = {"XR_RUNTIME_JSON": runtime, "XDG_RUNTIME_DIR": monado.dir}
        xr, shots, text = run(args, work, display, "xr", env, ["--vr"], [200, 250])
    finally:
        monado.stop()
    for line in text.splitlines():
        if "g64coopdx: vr:" in line:
            print("    " + line)
    ok &= check(has(text, r"vr: runtime: Monado"), "the log names the runtime")
    ok &= check(has(text, r"vr: system: .*Simulated HMD"), "the log names the system")
    ok &= check(has(text, r"vr: XR_KHR_opengl_enable: offered"), "the runtime offers XR_KHR_opengl_enable")
    ok &= check(has(text, r"vr: swapchain formats: .*GL_SRGB8_ALPHA8"), "the log lists the swapchain formats")
    ok &= check(has(text, r"vr: swapchains: 2 of \d+x\d+, GL_SRGB8_ALPHA8"), "two sRGB swapchains are made")
    ok &= check(has(text, r"vr: reference space: LOCAL"), "the reference space is LOCAL")
    ok &= check(has(text, r"vr: session running"), "the session runs")
    ok &= check(has(text, r"vr: 100 frames submitted"), "frames are submitted (100 or more)")
    ok &= check(not has(text, r"vr: OpenXR: .* failed|drawn flat"), "no step failed, also at the program's end")
    ok &= check(xr == flat, "with the headset, the hash at frame 300 is the same (%s, %s)" % (flat, xr))
    ok &= check(has(text, r"vr: controllers: actions ready"), "the controllers' actions are made and attached")
    ok &= check(not has(text, r"vr: controllers: .*(failed|refused|xrSyncActions)"),
                "the runtime takes every profile's bindings, and the actions sync")
    ok &= check(has(text, r"vr: controllers: /user/hand/left: /interaction_profiles/khr/simple_controller") and
                has(text, r"vr: controllers: /user/hand/right: /interaction_profiles/khr/simple_controller"),
                "the runtime binds the simulated controllers to the simple controller's profile")
    if shots:
        w, h, rows = read_png(shots[0])
        left, right = eye(rows, 0), eye(rows, 1)
        differ = sum(abs(p - q) for ra, rb in zip(left, right) for p, q in zip(ra, rb)) / (len(left) * len(left[0]))
        ok &= check(busy(left) > 10 and busy(right) > 10, "the mirror shows the level in both eyes (%.1f, %.1f)"
                    % (busy(left), busy(right)))
        ok &= check(differ > 0.2, "the two eyes differ (%.2f)" % differ)

    monado = Monado(work, "lost")
    try:
        ok &= check(monado.ready, "monado-service runs again")
        if not monado.ready:
            return False
        env = {"XR_RUNTIME_JSON": runtime, "XDG_RUNTIME_DIR": monado.dir}

        def stop_service(program):
            program.wait_for(r"vr: 100 frames submitted", 60)
            monado.stop()

        lost, shots, text = run(args, work, display, "lost", env, ["--vr"], [300], during=stop_service)
    finally:
        monado.stop()
    ok &= check(has(text, r"vr: 100 frames submitted") and has(text, r"g64coopdx: vr: .*drawn flat"),
                "when the runtime goes away, the log says the game is drawn flat")
    ok &= check(lost == flat, "the game goes on to the same hash at frame 300 (%s, %s)" % (flat, lost))
    if shots:
        w, h, rows = read_png(shots[0])
        left, right = eye(rows, 0), eye(rows, 1)
        differ = sum(abs(p - q) for ra, rb in zip(left, right) for p, q in zip(ra, rb)) / (len(left) * len(left[0]))
        ok &= check(differ > 10, "then the window shows one flat picture, not two eyes (the halves differ by %.1f)"
                    % differ)

    monado = Monado(work, "rounds")
    try:
        ok &= check(monado.ready, "monado-service runs for two games")
        if not monado.ready:
            return False
        env = {"XR_RUNTIME_JSON": runtime, "XDG_RUNTIME_DIR": monado.dir, "G64_LAUNCHER_ROUNDS": "levels",
               "G64_TEST_LEAVE": "420", "G64_TEST_HASH": "300"}
        program = Program(args, work, "rounds", display, env, ["--vr", "--name", "VR"])
        try:
            end = time.time() + 600
            while time.time() < end and program.text().count("back to the start screen") < 2:
                if program.proc.poll() is not None:
                    break
                time.sleep(0.5)
        finally:
            program.stop()
        text = program.text()
    finally:
        monado.stop()
    hashes = re.findall(r"test hash: \w+ frame 300: ([0-9a-f]+)", text)
    ok &= check(text.count("back to the start screen") >= 2, "two games, each left to the start screen")
    ok &= check(len(re.findall(r"vr: session running", text)) >= 2 and len(re.findall(r"vr: session ended", text)) >= 2
                and len(re.findall(r"vr: 100 frames submitted", text)) >= 2,
                "each game starts a session, submits frames and ends it")
    ok &= check(not has(text, r"vr: OpenXR: .* failed|drawn flat"), "no step failed in the two games")
    ok &= check(len(hashes) >= 2 and len(set(hashes[:2])) == 1, "both games give the same hash (%s)" % ", ".join(hashes))
    return ok


if __name__ == "__main__":
    main()
