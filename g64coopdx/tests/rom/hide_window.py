#!/usr/bin/env python3
"""The extra packs Hide and Seek, Prop Hunt and Tag in the real window, under Xvfb.

Three rounds, each with a host and a joiner through a lobby on this machine. The host plays a copy of the pack with
shorter times from --start-level 10, and the joiner takes the pack.

1. Hide and Seek: in the hiding time one of the two pictures is black (the seeker's) and the other isn't.
2. Prop Hunt: pictures in the hiding time and after it: the hider looks like an object of the level. Both players
   hold A for a while first: the hider's object rises, and the hider's view rises with it.
3. Tag: a picture with the board of times.

Both programs must end each round with 0 desyncs, and the host with 0 hash mismatches.

    tests/rom/hide_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

It needs the ROM, Xvfb, xdotool and ImageMagick, and skips without them. --shots keeps the pictures in DIR.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import startscreen
from startscreen import Program, check
from cheats_window import window_of, clean_end, wait_level

SHOTS = None
HERE = os.path.dirname(os.path.abspath(__file__))
PACKS = os.path.join(HERE, "..", "..", "packs-extra")


def picture(display, wid, path):
    """A picture of the window. A window that isn't the top one can give a black picture."""
    subprocess.run(["xdotool", "windowraise", wid, "windowfocus", "--sync", wid],
                   env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)
    time.sleep(0.5)
    subprocess.run(["import", "-window", wid, path], env=dict(os.environ, DISPLAY=display),
                   stderr=subprocess.DEVNULL)
    return os.path.exists(path)


def brightness(path):
    """The picture's mean brightness, 0 to 1, without its top and bottom rows (the menu bar and the chat)."""
    out = subprocess.run(["convert", path, "-gravity", "center", "-crop", "100%x70%+0+0", "-colorspace", "Gray",
                          "-format", "%[fx:mean]", "info:"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        return float(out.stdout.decode().strip())
    except ValueError:
        return -1.0


def frame_of(program):
    lines = re.findall(r"level (\d+), frame (\d+)", program.log())
    return int(lines[-1][1]) if lines else 0


def wait_frame(program, frame, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if frame_of(program) >= frame:
            return True
        time.sleep(0.3)
    return False


def short_pack(work, name, changes):
    """A copy of the pack with other values for some of its options."""
    folder = os.path.join(work, "packs", name)
    shutil.copytree(os.path.join(PACKS, name), folder)
    path = os.path.join(folder, "script.lua")
    with open(path) as f:
        text = f.read()
    for old, new in changes:
        if old not in text:
            raise RuntimeError("%s: no %s" % (name, old))
        text = text.replace(old, new)
    with open(path, "w") as f:
        f.write(text)
    return folder


def play(args, work, display, name, pack, extra=None):
    host = Program(args, work, name + "-host", display, dict({"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "2",
                                                              "SDL_VIDEO_WINDOW_POS": "0,0"}, **(extra or {})),
                   ["--name", "HOSTY", "--pack", pack, "--start-level", "10"])
    m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
    if not m:
        print(host.text()[-2000:])
        host.stop()
        return host, None
    joiner = Program(args, work, name + "-join", display, dict({"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                                "G64_LAUNCHER_PACK": "yes",
                                                                "SDL_VIDEO_WINDOW_POS": "640,0"}, **(extra or {})),
                     ["--name", "BUDDY"])
    return host, joiner


def shots_of(display, host, joiner, label):
    paths = []
    for who, program in (("host", host), ("joiner", joiner)):
        path = os.path.join(SHOTS, "%s-%s.png" % (label, who))
        wid = window_of(program.proc.pid, display)
        paths.append(path if wid and picture(display, wid, path) else None)
    return paths


def hide_and_seek(args, work, display):
    ok = True
    pack = short_pack(work, "hide-and-seek", [('game.option(0, "HIDE TIME", 45, 15, 120, 15, "S") * 20', "40 * 20")])
    host, joiner = play(args, work, display, "hide", pack)
    if not joiner:
        return check(False, "Hide and Seek: the host gets a room code")
    try:
        ok &= check(wait_level(host, 10, 120) and wait_level(joiner, 10, 120), "Hide and Seek: both play level 10")
        # The round starts once the joiner is in the level; 300 frames later the hiding time still runs.
        wait_frame(joiner, 300, 120)
        time.sleep(4)
        a, b = shots_of(display, host, joiner, "hide-and-seek-hiding")
        la, lb = brightness(a) if a else -1, brightness(b) if b else -1
        ok &= check(a and b and min(la, lb) >= 0 and min(la, lb) < 0.05 and max(la, lb) > 0.15,
                    "Hide and Seek: in the hiding time one picture is black (%.3f) and the other isn't (%.3f)"
                    % (min(la, lb), max(la, lb)))
        time.sleep(3)
        ok &= check(clean_end(host) and clean_end(joiner, False), "Hide and Seek: no desync and no hash mismatch")
    finally:
        host.stop()
        joiner.stop()
    return ok


def prop_hunt(args, work, display):
    ok = True
    # Every hider starts as prop 1, an object of the level's platforms (prop 0 is the garib).
    pack = short_pack(work, "prop-hunt", [('game.option(0, "HIDE TIME", 45, 15, 120, 15, "S") * 20', "25 * 20"),
                                          ("(prop[p] or game.random(n) - 1)", "(prop[p] or 1)")])
    # Both hold A from frame 240 to 290 (the controller hook, G64_TEST_INPUT): the hider's object rises to the top.
    host, joiner = play(args, work, display, "prop", pack, {"G64_TEST_INPUT": "240-290:8000:0:0"})
    if not joiner:
        return check(False, "Prop Hunt: the host gets a room code")
    try:
        ok &= check(wait_level(host, 10, 120) and wait_level(joiner, 10, 120), "Prop Hunt: both play level 10")
        wait_frame(joiner, 300, 120)
        time.sleep(3)
        a, b = shots_of(display, host, joiner, "prop-hunt-hiding")
        ok &= check(a is not None and b is not None, "Prop Hunt: pictures in the hiding time")
        # After the hiding time the seeker looks: the hider stands beside them as an object.
        wait_frame(joiner, 300 + 25 * 20 + 60, 180)
        a, b = shots_of(display, host, joiner, "prop-hunt-seeking")
        ok &= check(a is not None and b is not None, "Prop Hunt: pictures in the seeking time")
        time.sleep(2)
        ok &= check(clean_end(host) and clean_end(joiner, False), "Prop Hunt: no desync and no hash mismatch")
    finally:
        host.stop()
        joiner.stop()
    return ok


def tag(args, work, display):
    ok = True
    pack = os.path.join(PACKS, "tag")
    host, joiner = play(args, work, display, "tag", pack)
    if not joiner:
        return check(False, "Tag: the host gets a room code")
    try:
        ok &= check(wait_level(host, 10, 120) and wait_level(joiner, 10, 120), "Tag: both play level 10")
        wait_frame(joiner, 400, 120)
        time.sleep(3)
        a, b = shots_of(display, host, joiner, "tag-times")
        ok &= check(a is not None and b is not None, "Tag: pictures with the board of times")
        time.sleep(2)
        ok &= check(clean_end(host) and clean_end(joiner, False), "Tag: no desync and no hash mismatch")
    finally:
        host.stop()
        joiner.stop()
    return ok


def main():
    global SHOTS
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--shots")
    p.add_argument("--round", type=int, default=0, help="1, 2 or 3 for one round; 0 for all")
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("hide_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool", "import", "convert"):
        if shutil.which(tool) is None:
            print("hide_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="hidewindow-")
    SHOTS = args.shots or os.path.join(work, "shots")
    os.makedirs(SHOTS, exist_ok=True)
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    try:
        time.sleep(1)
        if args.round in (0, 1):
            ok &= hide_and_seek(args, work, display)
        if args.round in (0, 2):
            ok &= prop_hunt(args, work, display)
        if args.round in (0, 3):
            ok &= tag(args, work, display)
    finally:
        lobby.terminate()
        lobby.wait()
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep and not args.shots:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("hide_window: the logs are in %s" % work)
    print("hide_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
