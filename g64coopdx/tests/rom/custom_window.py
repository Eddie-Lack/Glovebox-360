#!/usr/bin/env python3
"""The start screen's CUSTOM page in the window, under Xvfb.

1. SINGLEPLAYER's CUSTOM, with the start screen's keys (G64_LAUNCHER_KEYS). Right moves GRAVITY's slider twice and
   GLOVE SPEED's once. ADVANCED turns on and shows the advanced options, and CHECKPOINTS turns off. PLAY leads to SAVE
   FILE and the levels, and the level picked plays alone with the options. custom.txt keeps them.
2. The mouse: a click on the middle of a slider's track sets it to the middle of its range. DEFAULTS sets every option
   back, and custom.txt says so.
3. HOST GAME's CUSTOM: BALLS turns to SHARED and GRAVITY's slider moves left. START on the page hosts the game. A
   joiner takes the host's options from the start message: both logs name the same options, and the game ends with
   0 desyncs and 0 hash mismatches.
4. NON-STOP on SINGLEPLAYER's CUSTOM, with packs-extra's Non-stop: the row steps to WAYROOM, and PLAY starts the pack
   alone with the options. The pack has a RUBBER BALL of its own: the custom one plays at its default.
5. Quick and held keys: Return held on SINGLEPLAYER opens its page and nothing more. A second Return right after START
   on HOST GAME doesn't start the game, and one more after a moment does.

    tests/rom/custom_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

It needs the ROM, Xvfb and xdotool, and skips without them.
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
from startscreen import Program, check, window_of, LOBBY_PORT, RELAY_PORT  # noqa: E402

# Each key waits 15 of the start screen's frames. "w" is a key that does nothing.
WAIT = ["w"] * 12
# SINGLEPLAYER's first row that can be chosen is NEW GAME. CUSTOM is three rows below it: PRACTICE, STUDIO, CUSTOM.
SINGLE_CUSTOM = ["a"] + WAIT + ["down", "down", "down", "a"] + WAIT
# The basic options, from GRAVITY: 16 rows, then ADVANCED.
BASIC = 16


def pref_dir(home):
    return os.path.join(home, "g64coopdx", "Glover")


def chosis_on(work, name):
    os.makedirs(pref_dir(os.path.join(work, name)), exist_ok=True)
    with open(os.path.join(pref_dir(os.path.join(work, name)), "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_chosis=1\n")


def custom_file(program):
    try:
        with open(os.path.join(pref_dir(program.home), "custom.txt")) as f:
            return dict(line.strip().split("=", 1) for line in f if "=" in line)
    except OSError:
        return {}


def options_line(program, seconds=90):
    m = program.wait_for(r"custom options:([^\n]*)", seconds, "log")
    return m.group(1).strip() if m else None


def xmouse(display, pid, *words):
    env = dict(os.environ, DISPLAY=display)
    wid = window_of(pid, display)
    if not wid:
        return
    subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    args = []
    for w in words:
        args.append(w)
        if w == "mousemove":
            args += ["--window", wid]
    subprocess.run(["xdotool"] + args, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def move_to(display, pid, x, y):
    xmouse(display, pid, "mousemove", str(x - 4), str(y - 4))
    time.sleep(0.3)
    xmouse(display, pid, "mousemove", str(x), str(y))
    time.sleep(0.6)


# The bars in a 960x720 window, as in tests/rom/menu.py: the middle, and row i's middle.
BAR_X = 240


def bar_y(i):
    return 3 * (52 + 31 * i)


def single(args, work, display):
    ok = True
    # On CUSTOM: PLAY, DEFAULTS (gray: down skips it), GRAVITY. Right twice, down, right once (GLOVE SPEED). Then down to
    # ADVANCED, A turns it on, down to CHECKPOINTS, left turns it off. Up to PLAY: CHECKPOINTS, ADVANCED, the basic
    # rows from GLOVE SPEED, DEFAULTS. PLAY, the file (CHOSIS), the hub.
    keys = (SINGLE_CUSTOM + ["down", "right", "right", "down", "right"] + ["down"] * (BASIC - 1) + ["a", "down", "left"]
            + WAIT + ["up"] * (BASIC + 3) + ["a"] + WAIT + ["a"] + WAIT + ["a"])
    chosis_on(work, "single")
    one = Program(args, work, "single", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "400",
                   "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(one.wait_for(r"start screen custom page: SINGLEPLAYER\n", 90) is not None,
                    "SINGLEPLAYER's CUSTOM opens the page")
        ok &= check(one.wait_for(r"start screen page: CUSTOM\n", 30) is not None, "the page is headed CUSTOM")
        ok &= check(one.wait_for(r"start screen custom: GRAVITY 1\.5X\n", 30) is not None,
                    "right moves GRAVITY's slider twice to 1.5X")
        ok &= check(one.wait_for(r"start screen custom: GLOVE SPEED 1\.25X\n", 30) is not None,
                    "right moves GLOVE SPEED's slider to 1.25X")
        ok &= check(one.wait_for(r"start screen custom: ADVANCED ON\n", 30) is not None, "A turns ADVANCED on")
        ok &= check(one.wait_for(r"start screen custom: CHECKPOINTS OFF\n", 30) is not None,
                    "an advanced option shows and changes")
        ok &= check(one.wait_for(r"start screen page: SAVE FILE\n", 60) is not None, "PLAY leads to SAVE FILE")
        m = one.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay \d+(.*)", 90)
        ok &= check(m is not None and m.group(1) == "0" and "level select" in m.group(2),
                    "the level picked plays alone (%s)" % (m and m.group(0)))
        line = options_line(one)
        ok &= check(line == "gravity=150 glove_speed=125 checkpoints=0", "the game has the options (%s)" % line)
        c = custom_file(one)
        ok &= check(c.get("gravity") == "150" and c.get("glove_speed") == "125" and c.get("checkpoints") == "0" and
                    c.get("advanced") == "1", "custom.txt keeps them")
        ok &= check(one.wait_for(r"back to the start screen", 120) is not None, "the game goes back to the menu")
        if not ok:
            print(one.text()[-3000:])
    finally:
        one.stop()
    return ok


def mouse(args, work, display):
    """A click on the middle of GRAVITY's track (row 2 of the window), then DEFAULTS."""
    ok = True
    home = os.path.join(work, "mouse")
    os.makedirs(pref_dir(home), exist_ok=True)
    with open(os.path.join(pref_dir(home), "custom.txt"), "w") as f:
        f.write("jump=300\n")
    one = Program(args, work, "mouse", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + SINGLE_CUSTOM), "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(one.wait_for(r"start screen page: CUSTOM\n", 90) is not None, "CUSTOM opens")
        time.sleep(1.5)
        move_to(display, one.proc.pid, BAR_X, bar_y(2))
        xmouse(display, one.proc.pid, "click", "1")
        m = one.wait_for(r"start screen custom: GRAVITY (\d+(?:\.\d+)?)X\n", 10)
        ok &= check(m is not None and 2.0 <= float(m.group(1)) <= 2.5,
                    "a click on the middle of GRAVITY's track sets it near the middle (%s)" % (m and m.group(0)))
        move_to(display, one.proc.pid, BAR_X, bar_y(1))
        xmouse(display, one.proc.pid, "click", "1")
        ok &= check(one.wait_for(r"start screen custom: DEFAULTS\n", 10) is not None, "a click on DEFAULTS")
        time.sleep(0.5)
        c = custom_file(one)
        ok &= check(c.get("gravity") == "100" and c.get("jump") == "100", "custom.txt has the defaults (%s)" % c)
        # DEFAULTS is gray now and stays chosen: more presses do nothing.
        xmouse(display, one.proc.pid, "key", "--delay", "200", "Return", "Return")
        time.sleep(1.5)
        t = one.text()
        ok &= check(t.count("start screen custom: DEFAULTS\n") == 1 and "NON-STOP" not in t.split("DEFAULTS\n")[-1] and
                    "page: SAVE FILE" not in t, "Return on the gray DEFAULTS does nothing")
        if not ok:
            print(one.text()[-3000:])
    finally:
        one.stop()
    return ok


def host(args, work, display):
    """HOST GAME's CUSTOM: its last row. On the page: START, DEFAULTS (gray), BALLS, GRAVITY."""
    ok = True
    keys = (["down", "a"] + WAIT + ["a"] + WAIT + ["up", "a"] + WAIT + ["down", "right", "down", "left"] + WAIT +
            ["up", "up", "up", "a"])
    h = Program(args, work, "host", display,
                {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_LAUNCHER_START": "2",
                 "WEEMITT_WINDOW_SIZE": "960x720"}, ["--name", "HOSTY"])
    j = None
    try:
        ok &= check(h.wait_for(r"start screen custom page: HOST GAME\n", 90) is not None, "HOST GAME's CUSTOM opens")
        ok &= check(h.wait_for(r"start screen custom: GRAVITY 0\.75X\n", 30) is not None, "GRAVITY goes to 0.75X")
        m = h.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        ok &= check(m is not None, "START on CUSTOM hosts the game")
        if m is None:
            print(h.text()[-3000:])
            return False
        j = Program(args, work, "join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1)}, ["--name", "BUDDY"])
        hl, jl = options_line(h), options_line(j)
        ok &= check(hl == "gravity=75" and jl == hl, "the joiner has the host's options (%s, %s)" % (hl, jl))
        # The game plays for a while: then the last status lines say how it went.
        end = time.time() + 120
        while time.time() < end:
            f = re.findall(r"level \d+, frame (\d+)", j.log())
            if f and int(f[-1]) > 900:
                break
            time.sleep(1)
        hs = re.findall(r"(\d+) desyncs.*?(\d+) hash checks, (\d+) mismatches", h.log())
        js = re.findall(r"frame (\d+), .*?(\d+) desyncs", j.log())
        ok &= check(bool(hs) and hs[-1][0] == "0" and int(hs[-1][1]) > 20 and hs[-1][2] == "0",
                    "the host: 0 desyncs and 0 hash mismatches (%s)" % (hs[-1:] or None))
        ok &= check(bool(js) and int(js[-1][0]) > 600 and js[-1][1] == "0",
                    "the joiner plays with 0 desyncs (%s)" % (js[-1:] or None))
        if not ok:
            print(h.text()[-2000:])
            print(j.text()[-2000:])
    finally:
        h.stop()
        if j:
            j.stop()
    return ok


def nonstop(args, work, display):
    """SINGLEPLAYER's CUSTOM with Non-stop: PLAY, DEFAULTS (gray), NON-STOP. Right steps it to WAYROOM; down to its
    options, then up to PLAY. DEFAULTS is not gray: custom.txt sets ENEMY SPEED. RUBBER BALL NO stays
    in custom.txt, and the pack's own option plays."""
    ok = True
    pack = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "packs-extra", "non-stop")
    home = os.path.join(work, "nonstop")
    os.makedirs(pref_dir(home), exist_ok=True)
    with open(os.path.join(pref_dir(home), "custom.txt"), "w") as f:
        f.write("enemies=0\nrubber=0\n")
    keys = SINGLE_CUSTOM + ["down", "down", "right"] + WAIT + ["up", "up", "a"]
    one = Program(args, work, "nonstop", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "400",
                   "WEEMITT_WINDOW_SIZE": "960x720"}, ["--pack", pack])
    try:
        ok &= check(one.wait_for(r"start screen custom: NON-STOP WAYROOM\n", 90) is not None,
                    "NON-STOP steps to WAYROOM")
        m = one.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay \d+(.*)", 120)
        ok &= check(m is not None and "level pack" in m.group(2), "PLAY starts Non-stop alone (%s)" % (m and m.group(0)))
        line = options_line(one)
        ok &= check(line == "enemies=0" and custom_file(one).get("rubber") == "0",
                    "Non-stop has the options, without the ball that the pack sets (%s)" % line)
        if not ok:
            print(one.text()[-3000:])
    finally:
        one.stop()
    return ok


def press(args, work, display):
    """Return held on SINGLEPLAYER, and pressed twice on HOST GAME's START. After the game, HOST GAME shows at START."""
    ok = True
    one = Program(args, work, "press", display, {"WEEMITT_WINDOW_SIZE": "960x720", "G64_TEST_LEAVE": "300"}, [])
    pid = one.proc.pid
    try:
        ok &= check(one.wait_for(r"start screen page: MAIN\n", 90) is not None, "the start screen opens")
        time.sleep(1.5)
        xmouse(display, pid, "keydown", "Return", "sleep", "1.5", "keyup", "Return")
        time.sleep(0.5)
        pages = re.findall(r"start screen page: ([^\n]*)", one.text())
        ok &= check(pages == ["MAIN", "SINGLEPLAYER"], "a held Return is one press (%s)" % pages)
        # Back, MULTIPLAYER, HOST GAME, START.
        xmouse(display, pid, "key", "--delay", "250", "Escape", "Down", "Return", "Return", "Down", "Down", "Down")
        ok &= check(one.wait_for(r"start screen page: HOST GAME\n", 10) is not None, "HOST GAME opens")
        time.sleep(0.5)
        xmouse(display, pid, "key", "--delay", "120", "Return", "Return")
        ok &= check(one.wait_for(r"start screen bar: START NOW\n", 20) is not None, "START opens HOSTING at START NOW")
        time.sleep(3)
        ok &= check("player 1 of" not in one.log() and "bar: YES" not in one.text(),
                    "the second quick Return does nothing there")
        xmouse(display, pid, "key", "Return")
        ok &= check(one.wait_for(r"player 1 of \d+, level", 60, "log") is not None, "Return on START NOW starts the game")
        ok &= check(one.wait_for(r"back to the start screen(.|\n)*start screen page: HOST GAME\nstart screen rows: .*\n"
                                 r"start screen row 3: START\n", 90) is not None, "after the game, HOST GAME at START")
        if not ok:
            print(one.text()[-3000:])
    finally:
        one.stop()
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true")
    p.add_argument("--round", default="")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("customwindow: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("customwindow: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="customwindow-")
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    try:
        time.sleep(1)
        for name, fn in (("single", single), ("mouse", mouse), ("host", host), ("nonstop", nonstop),
                         ("press", press)):
            if args.round and args.round != name:
                continue
            print("customwindow: %s" % name)
            ok &= fn(args, work, display)
    finally:
        lobby.terminate()
        xvfb.terminate()
        os.close(rd)
        if not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("customwindow: kept %s" % work)
    print("customwindow: %s" % ("passed" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
