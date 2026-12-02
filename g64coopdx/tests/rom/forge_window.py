#!/usr/bin/env python3
"""The Forge's edit mode in the real window, under Xvfb.

Three rounds:

1. A player alone with the sample pack (--try-pack), with the keyboard and the mouse, as xdotool gives them: Tab
   switches to edit mode, a click picks the raft under the cursor, D moves it, G sets its snap and E turns it, R
   resets the turn, Ctrl+Z undoes, a number typed in the panel moves it, Tab switches back. The log must have a line for each, in that order. The panel
   must be in the picture (this check needs ImageMagick's import and convert, and is left out without them).
2. The same player with a two-stick pad (WEEMITT_VIRTUAL_PADS and WEEMITT_VIRTUAL_PLAN): Back, A, the left stick, the
   right trigger, X, the right bumper, Y, the D-pad, B, Back.
3. A host and a joiner through a lobby on this machine, in the hub. The joiner switches to edit mode, picks an object
   (G64_TEST_FORGE_PICK names it, as nothing may be under the cursor), moves it and switches back. The host then does
   the same. Both programs must
   end with 0 desyncs, and the host with 0 hash mismatches.

    tests/rom/forge_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

It needs the ROM, Xvfb and xdotool, and skips without them. --shots keeps pictures of each step in DIR.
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
from startscreen import Program, check, meet, window_of

SHOTS = None


def shot(display, name):
    if SHOTS and shutil.which("import"):
        subprocess.run(["import", "-window", "root", os.path.join(SHOTS, name + ".png")],
                       env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)


def xdo(display, *words):
    subprocess.run(["xdotool"] + list(words), env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)


def hold(display, key, seconds):
    xdo(display, "keydown", key)
    time.sleep(seconds)
    xdo(display, "keyup", key)


def in_order(text, lines):
    """True when each of the patterns is in the text, after the one before it."""
    at = 0
    for line in lines:
        m = re.compile(line).search(text, at)
        if not m:
            return False, line
        at = m.end()
    return True, None


def clean_end(program, host=True):
    """The last status line of a program's log: no desyncs, and on the host no hash mismatches."""
    lines = re.findall(r"frame \d+, .*?(\d+) desyncs(?:.*?(\d+) hash checks, (\d+) mismatches)?", program.log())
    if not lines:
        return False
    desyncs, checks, mismatches = lines[-1]
    return desyncs == "0" and (not host or (int(checks or 0) > 20 and mismatches == "0"))


def panel_drawn(display, wid):
    """The panel is dark and stands in the picture's top right corner, where the sample level has bright sky."""
    if not shutil.which("import") or not shutil.which("convert"):
        return None
    env = dict(os.environ, DISPLAY=display)
    out = subprocess.run("import -window %s png:- | convert png:- -gravity NorthEast -crop 90x16+16+14 +repage "
                         "-colorspace Gray -format '%%[fx:mean]' info:" % wid, shell=True, env=env,
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.decode().strip()
    try:
        return float(out) < 0.35
    except ValueError:
        return False


def alone_keys(args, work, display):
    ok = True
    one = Program(args, work, "forge-keys", display, {"WEEMITT_WINDOW_SIZE": "960x720"},
                  ["--try-pack", "packs/garib-island"])
    try:
        ok &= check(one.wait_for(r"level 10, frame 300", 90, "log") is not None, "the pack's level plays")
        wid = window_of(one.proc.pid, display)
        xdo(display, "windowfocus", "--sync", wid)
        shot(display, "keys-0-play")
        xdo(display, "key", "Tab")
        ok &= check(one.wait_for(r"forge: edit on", 10, "log") is not None, "Tab switches to edit mode")
        time.sleep(1.5)
        drawn = panel_drawn(display, wid)
        if drawn is not None:
            ok &= check(drawn, "the panel is in the picture")
        shot(display, "keys-1-edit")
        # The raft lies in front of the glove's start, under the picture's middle.
        xdo(display, "mousemove", "--window", wid, "480", "430")
        time.sleep(0.5)
        shot(display, "keys-2-aim")
        xdo(display, "click", "1")
        ok &= check(one.wait_for(r"forge: picked \w+ raft", 10, "log") is not None, "a click picks the raft")
        time.sleep(0.5)
        shot(display, "keys-3-picked")
        hold(display, "d", 1.0)
        hold(display, "space", 0.6)
        ok &= check(one.wait_for(r"forge: moved", 10, "log") is not None, "D and Space move it")
        time.sleep(0.5)
        shot(display, "keys-4-moved")
        for _ in range(3):
            xdo(display, "key", "g")
            time.sleep(0.2)
        xdo(display, "key", "e")
        ok &= check(one.wait_for(r"forge: turned \w+ to (90|270)\.0", 10, "log") is not None,
                    "G sets the snap to 90 and E turns it a quarter")
        time.sleep(0.8)
        shot(display, "keys-5-turned")
        xdo(display, "key", "r")
        ok &= check(one.wait_for(r"forge: turned \w+ to 0\.0", 10, "log") is not None, "R resets the turn")
        time.sleep(0.8)
        xdo(display, "key", "ctrl+z")
        ok &= check(one.wait_for(r"forge: undone", 10, "log") is not None, "Ctrl+Z undoes")
        time.sleep(0.8)
        shot(display, "keys-6-undone")
        xdo(display, "key", "ctrl+y")
        time.sleep(0.8)
        # A number typed in the panel's X field. Enter is also Start: held a moment, as a hand holds it, it must not
        # open the pause menu, where the edit keys do nothing.
        xdo(display, "mousemove", "--window", wid, "850", "66")
        time.sleep(0.3)
        xdo(display, "click", "1")
        time.sleep(0.3)
        xdo(display, "key", "ctrl+a")
        xdo(display, "type", "50")
        hold(display, "Return", 0.4)
        ok &= check(one.wait_for(r"forge: moved \w+ to 50\.0", 10, "log") is not None,
                    "a number typed in the panel moves the raft")
        time.sleep(1.0)
        turns = one.log().count("forge: turned")
        xdo(display, "key", "e")
        time.sleep(1.0)
        ok &= check(one.log().count("forge: turned") == turns + 1, "the Enter that ended the number opens no pause menu")
        shot(display, "keys-6b-typed")
        # The right button on nothing drops the raft; held, it turns the camera.
        xdo(display, "mousemove", "--window", wid, "200", "600", "click", "3")
        time.sleep(0.4)
        xdo(display, "mousedown", "3")
        time.sleep(0.2)
        xdo(display, "mousemove_relative", "--", "80", "-20")
        time.sleep(0.3)
        xdo(display, "mouseup", "3")
        hold(display, "w", 0.6)
        shot(display, "keys-7-fly")
        xdo(display, "key", "Tab")
        ok &= check(one.wait_for(r"forge: edit off at", 10, "log") is not None, "Tab switches back to play")
        time.sleep(3)
        shot(display, "keys-8-back")
        good, missing = in_order(one.log(), [r"forge: edit on", r"forge: picked", r"forge: moved", r"forge: turned",
                                             r"forge: turned \w+ to 0\.0", r"forge: undone", r"forge: edit off"])
        ok &= check(good, "the log has the steps in order" + ("" if good else " (missing: %s)" % missing))
        ok &= check("refused" not in one.log(), "nothing was refused")
        one.wait_for(r"NEVER", 4, "log")
        ok &= check(clean_end(one), "alone with the keys: no desyncs and no hash mismatches")
    finally:
        one.stop()
    return ok


def alone_pad(args, work, display):
    ok = True
    # Frames of the game: Back, A on the raft, the left stick, the right trigger, X three times (snap 90), the right
    # bumper, Y, D-pad down and up, B, the left stick ahead, a click of the left stick, the right stick, Back.
    plan = ("b:4:300:303,b:0:340:343,a:0:360:390:32767,a:5:400:420:32767,b:2:430:432,b:2:440:442,b:2:450:452,"
            "b:10:460:462,b:3:480:482,b:12:500:502,b:11:520:522,b:1:540:542,a:1:550:570:-32767,b:7:575:577,"
            "a:2:580:590:20000,b:4:620:623")
    one = Program(args, work, "forge-pad", display,
                  {"WEEMITT_WINDOW_SIZE": "960x720", "WEEMITT_VIRTUAL_PADS": "1", "WEEMITT_VIRTUAL_PLAN": plan},
                  ["--try-pack", "packs/garib-island"])
    try:
        ok &= check(one.wait_for(r"forge: picked \w+ raft", 120, "log") is not None,
                    "Back switches to edit mode and A picks the raft at the picture's middle")
        shot(display, "pad-1-picked")
        ok &= check(one.wait_for(r"forge: turned \w+ to (90|270)\.0", 30, "log") is not None,
                    "X sets the snap and the right bumper turns a quarter")
        shot(display, "pad-2-turned")
        ok &= check(one.wait_for(r"forge: edit off at", 40, "log") is not None, "Back switches back to play")
        time.sleep(2)
        shot(display, "pad-3-back")
        good, missing = in_order(one.log(), [r"forge: edit on", r"forge: picked", r"forge: moved", r"forge: moved",
                                             r"forge: turned", r"forge: turned \w+ to 0\.0", r"forge: undone",
                                             r"forge: undone", r"forge: edit off"])
        ok &= check(good, "the log has the pad's steps in order" + ("" if good else " (missing: %s)" % missing))
        one.wait_for(r"NEVER", 4, "log")
        ok &= check(clean_end(one), "alone with the pad: no desyncs and no hash mismatches")
    finally:
        one.stop()
    return ok


def two_players(args, work, display):
    ok = True
    # The first hub enemy by its ref: kind 1, place 0.
    host, joiner = meet(args, work, display, {"G64_LAUNCHER_START": "2", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                    "G64_TEST_FORGE_PICK": "1000"},
                        {"G64_TEST_FORGE_PICK": "1000", "SDL_VIDEO_WINDOW_POS": "640,0"}, "forge-two")
    if not host:
        return check(False, "the host gets a room code")
    try:
        ok &= check(joiner.wait_for(r"player 2 of", 90, "log") is not None, "the game starts with two players")
        ok &= check(joiner.wait_for(r"level 0, frame 200", 90, "log") is not None, "the joiner plays in the hub")
        wid = window_of(joiner.proc.pid, display)
        entered = False
        for _ in range(12):
            # The hub's opening holds the players for a while: the game refuses edit mode until it is over.
            before = joiner.log().count("forge: edit refused")
            xdo(display, "windowfocus", "--sync", wid)
            xdo(display, "key", "Tab")
            time.sleep(2.5)
            if joiner.log().count("forge: edit refused") == before and "forge: edit on" in joiner.log():
                entered = True
                break
            xdo(display, "key", "j")
        ok &= check(entered, "the joiner switches to edit mode")
        shot(display, "two-1-edit")
        xdo(display, "mousemove", "--window", wid, "40", "400", "click", "1")
        ok &= check(joiner.wait_for(r"forge: picked 1000", 10, "log") is not None, "the joiner picks an object")
        time.sleep(1)
        shot(display, "two-2-picked")
        hold(display, "d", 1.0)
        hold(display, "space", 1.0)
        ok &= check(joiner.wait_for(r"forge: moved 1000", 10, "log") is not None, "the joiner moves it")
        time.sleep(1.5)
        shot(display, "two-3-moved")
        xdo(display, "key", "ctrl+z")
        ok &= check(joiner.wait_for(r"forge: undone", 10, "log") is not None, "the joiner undoes a move")
        xdo(display, "key", "Tab")
        ok &= check(joiner.wait_for(r"forge: edit off at", 10, "log") is not None, "the joiner switches back")
        time.sleep(3)
        shot(display, "two-4-back")
        # The host edits too, while the joiner's glove is in play.
        hwid = window_of(host.proc.pid, display)
        # Without a window manager the windows lie on each other: the host's comes to the top for the mouse.
        xdo(display, "windowraise", hwid)
        xdo(display, "windowfocus", "--sync", hwid)
        xdo(display, "key", "Tab")
        ok &= check(host.wait_for(r"forge: edit on", 10, "log") is not None, "the host switches to edit mode")
        time.sleep(1.5)
        xdo(display, "mousemove", "--window", hwid, "40", "400", "click", "1")
        ok &= check(host.wait_for(r"forge: picked 1000", 10, "log") is not None, "the host picks the same object")
        hold(display, "a", 1.0)
        ok &= check(host.wait_for(r"forge: moved 1000", 10, "log") is not None, "the host moves it")
        time.sleep(1.5)
        shot(display, "two-5-host-moved")
        xdo(display, "key", "Tab")
        ok &= check(host.wait_for(r"forge: edit off at", 10, "log") is not None, "the host switches back")
        time.sleep(6)
        shot(display, "two-6-host-back")
        ok &= check("refused" not in host.log(), "nothing of the host's was refused")
        ok &= check(clean_end(joiner, host=False), "the joiner ends with no desyncs")
        ok &= check(clean_end(host), "the host ends with no desyncs and no hash mismatches")
    finally:
        joiner.stop()
        host.stop()
    return ok


def main():
    global SHOTS
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--shots")
    p.add_argument("--display", help="an X display that is running, such as :201; without it Xvfb starts one")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("forge_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("forge_window: skipped, no %s" % tool)
            return
    SHOTS = args.shots
    if SHOTS:
        os.makedirs(SHOTS, exist_ok=True)
    work = tempfile.mkdtemp(prefix="forgewindow-")
    xvfb = None
    display = args.display
    if not display:
        rd, wr = os.pipe()
        xvfb = subprocess.Popen(["Xvfb", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(wr)
        display = ":" + os.read(rd, 16).decode().strip()
        os.close(rd)
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    try:
        time.sleep(1)
        ok &= alone_keys(args, work, display)
        ok &= alone_pad(args, work, display)
        ok &= two_players(args, work, display)
    finally:
        lobby.terminate()
        lobby.wait()
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        shutil.rmtree(work, ignore_errors=True)
    print("forge_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
