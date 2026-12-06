#!/usr/bin/env python3
"""Pictures of the hunter packs in the real window, under Xvfb, through a lobby server on this machine.

For each pack named, a host starts with the pack in Atlantis 1 (--pack, --start-level 10), and a joiner takes the
pack. The joiner stands at the start. The host's glove walks away with the keyboard, and the hunter comes out. Both
windows are saved as pictures every few seconds. Look at them: the hunter is a large dark glove with red eyes, and a
caught player's glove is gray. At the end both programs must have no desync, and the host no hash mismatch.

    tests/rom/hunter_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby --shots DIR
                               [PACK ...]

PACK is a folder in packs-extra (hunter-1 to hunter-6, horror); without one, hunter-3 and horror. It needs the ROM,
Xvfb, xdotool and ImageMagick's import, and skips without them.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import startscreen
from startscreen import Program, check
from cheats_window import clean_end, window_of, xdo

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def shot(display, wid, path):
    xdo(display, "windowraise", wid, "windowfocus", "--sync", wid)
    time.sleep(0.3)
    subprocess.run(["import", "-window", wid, path], env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)


def one_pack(args, work, display, pack):
    ok = True
    host = Program(args, work, pack + "-host", display, {"G64_LAUNCHER_AUTO": "host", "SDL_VIDEO_WINDOW_POS": "0,0"},
                   ["--name", "HOSTY", "--pack", os.path.join(ROOT, "packs-extra", pack), "--start-level", "10"])
    joiner = None
    try:
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        if not m:
            print(host.text()[-2000:])
            return check(False, "%s: the host gets a room code" % pack)
        joiner = Program(args, work, pack + "-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                               "G64_LAUNCHER_PACK": "yes",
                                                               "SDL_VIDEO_WINDOW_POS": "640,0"}, ["--name", "BUDDY"])
        started = host.wait_for(r"level 10, frame [3-9]\d\d", 120, "log") is not None
        ok &= check(started, "%s: both start in Atlantis 1" % pack)
        if not started:
            return ok
        hwid = window_of(host.proc.pid, display)
        jwid = window_of(joiner.proc.pid, display)
        # The level's opening.
        time.sleep(args.wait)
        # The keyboard goes to the window under the pointer.
        xdo(display, "mousemove", "--window", hwid, "320", "400")
        xdo(display, "windowraise", hwid, "windowfocus", "--sync", hwid)
        # Away from the start: the hunter comes out where the gloves came into play.
        for key, seconds in args.walk:
            xdo(display, "keydown", key)
            time.sleep(seconds)
            xdo(display, "keyup", key)
        for i in range(args.count):
            time.sleep(args.every)
            shot(display, hwid, os.path.join(args.shots, "%s-host-%d.png" % (pack, i)))
            shot(display, jwid, os.path.join(args.shots, "%s-join-%d.png" % (pack, i)))
        time.sleep(2)
        ok &= check(clean_end(host) and clean_end(joiner, False), "%s: no desync and no hash mismatch" % pack)
    finally:
        host.stop()
        if joiner:
            joiner.stop()
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--lobby", required=True)
    ap.add_argument("--shots", required=True)
    ap.add_argument("--wait", type=float, default=6.0)
    ap.add_argument("--every", type=float, default=1.5)
    ap.add_argument("--count", type=int, default=6)
    ap.add_argument("packs", nargs="*")
    args = ap.parse_args()
    # The keys that walk the host's glove away: W, then D (the keyboard's stick, settings.c).
    args.walk = [("w", 1.5), ("d", 0.6)]
    for tool in ("Xvfb", "xdotool", "import"):
        if not shutil.which(tool):
            print("skipped: no %s" % tool)
            return 0
    if not os.path.exists(args.rom):
        print("skipped: no ROM")
        return 0
    os.makedirs(args.shots, exist_ok=True)
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    work = tempfile.mkdtemp(prefix="hunter-window-")
    try:
        time.sleep(1)
        for pack in args.packs or ["hunter-3", "horror"]:
            ok &= one_pack(args, work, display, pack)
    finally:
        lobby.terminate()
        lobby.wait()
        xvfb.terminate()
        xvfb.wait()
        shutil.rmtree(work, ignore_errors=True)
    print("%s the hunter packs in the window" % ("ok  " if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
