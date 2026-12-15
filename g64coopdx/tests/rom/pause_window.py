#!/usr/bin/env python3
"""The pause menu in the window, under Xvfb: its fade, and Settings in it.

Round fade. Games alone in level 13. One has no input. One presses Start at game frames 400 and 500.

1. The log shows the pane's steps: "pause ramp 1" to 13 on game frames one after another, then "takes input"; after
   the second Start, 101 to 112, then 0.
2. The pictures (G64_TEST_SHOTS) show the pane grow out of the top left corner, its text come up, the text go and
   the pane shrink into the bottom right corner. The game without input shows the same view without the pane.
3. G64_TEST_VIEW_HASH: the game's memory is the same before each view's draw and after the view's state is loaded
   back, in every frame of both fades: the load undoes the draw. The game's text buffer dropped no string.
4. A third game also presses A at frame 405, while the pane opens: the menu takes no press then, and closes only at
   frame 500. All three games give the same hash at frame 600: the menu changes nothing in the game.

Round settings. The level editor alone (seven rows in its pause menu), driven by xdotool's keys and mouse.

1. The Esc bar has no Settings menu in the game ("menu test: the Esc bar has Settings: no").
2. Return (the keyboard's Start) opens the pause menu. Down reaches Settings, C (the keyboard's A) opens it, Down
   reaches Player, C opens it. Down reaches SCOREBUG, Right changes it from CORNER to BAR. options.txt has number 8 = 2
   at once, and its other numbers and lines are as they were.
3. X (the keyboard's B) twice goes back to the main list. Return closes the menu with the fade.
4. With the mouse: the menu again, a click on Settings, a click on Player, Down to NAME TAGS, a click right of its
   value. options.txt has number 7 = 0.
5. Audio: Left on MASTER VOLUME. settings.ini has the volume 10 lower at once.
6. Controls: C on KEYBOARD opens the Controls window. Escape closes it, and the pane is still at KEYBOARD.
7. A virtual controller opens the Controls window the same way. Its B closes it, and the pane is still at KEYBOARD.
   Its next B goes back to the sections.
8. The same, with a click on the window's first key button before the B: the window waits for a key, which a
   controller can't give. The controller's B still closes it, and the wait ends.

    tests/rom/pause_window.py --exe weemitt/build/studio64/weemitt-studio [--keep]

It needs the ROM, Xvfb and xdotool, and skips without them.
"""
import argparse
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from startscreen import Program, check, free_port  # noqa: E402


def read_rgb(path):
    """A PNG of 8-bit RGB or RGBA as (width, height, rows of (r, g, b))."""
    with open(path, "rb") as f:
        data = f.read()
    at, idat, w, h, kind = 8, b"", 0, 0, 0
    while at < len(data):
        n, tag = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + n]
        if tag == b"IHDR":
            w, h, depth, kind = struct.unpack(">IIBB", body[:10])
        elif tag == b"IDAT":
            idat += body
        at += 12 + n
    bpp = 3 if kind == 2 else 4
    raw = zlib.decompress(idat)
    stride = w * bpp
    prev = bytearray(stride)
    rows = []
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        rows.append([(line[x], line[x + 1], line[x + 2]) for x in range(0, stride, bpp)])
    return w, h, rows


def pane_cells(path, base):
    """The picture's cells of 8 by 8 pixels that the game's green pane covers, as a set of their corners in the
    game's 320 by 240 picture, and the picture. A pixel of the pane is green, and differs from base, a picture of the
    same view without the pane. A cell of the pane has most of its pixels so."""
    w, h, rows = read_rgb(path)
    _, _, before = read_rgb(base)
    cells = set()
    for cy in range(0, h - 7, 8):
        for cx in range(0, w - 7, 8):
            n = 0
            for y in range(cy, cy + 8, 2):
                for x in range(cx, cx + 8, 2):
                    r, g, b = rows[y][x]
                    r0, g0, b0 = before[y][x]
                    n += abs(r - r0) + abs(g - g0) + abs(b - b0) > 60
            if n >= 12:
                cells.add((cx * 320 // w, cy * 240 // h))
    return cells, (w, h, rows)


def share(cells, box):
    """The share of the cells inside box (x0, y0, x1, y1 in the 320 by 240 picture) that the pane covers."""
    inside = [(x, y) for x in range(0, 320, 4) for y in range(0, 240, 4)
              if box[0] <= x < box[2] and box[1] <= y < box[3] and x % 4 == 0 and y % 4 == 0]
    if not inside:
        return 0.0
    return sum((x, y) in cells for x, y in inside) / len(inside)


def bright(picture, box):
    """The count of white pixels (the menu's text) inside box (in the 320 by 240 picture)."""
    w, h, rows = picture
    n = 0
    for y in range(box[1] * h // 240, box[3] * h // 240):
        for x in range(box[0] * w // 320, box[2] * w // 320):
            r, g, b = rows[y][x]
            n += r > 200 and g > 200 and b > 200
    return n


FRAMES = list(range(400, 414)) + list(range(500, 514))


def game(args, work, display, name, inputs, env=None, where=None):
    """A game alone in level 13 (or with the options in where) with the input given, and pictures at FRAMES. Returns
    its hash at frame 600, its output and the pictures' names by frame."""
    port = free_port(socket.SOCK_DGRAM)
    shots = os.path.join(work, name + "-")
    env = dict({"G64_TEST_MENU_LOG": "1", "G64_TEST_HASH": "600", "SDL_VIDEO_WINDOW_POS": "0,0",
                "G64_TEST_SHOTS": shots + ":" + ",".join(str(f) for f in FRAMES)}, **(env or {}))
    if inputs:
        env["G64_TEST_INPUT"] = inputs
    program = Program(args, work, name, display, env,
                      ["--host", str(port), "--start-alone"] + (where or ["--start-level", "13"]))
    paths = {f: "%s%05d.png" % (shots, f) for f in FRAMES}
    try:
        m = program.wait_for(r"test hash: host frame 600: ([0-9a-f]+)", 180)
        end = time.time() + (20 if env["G64_TEST_SHOTS"].startswith(shots + ":") else 2)
        while time.time() < end and not all(os.path.exists(p) for p in paths.values()):
            time.sleep(0.2)
        time.sleep(0.5)
    finally:
        program.stop()
    return (m.group(1) if m else None), program.text(), paths


def fade(args, work, display):
    ok = True
    # The same game without the menu: the pictures show the same view without the pane. The game is exact, and the
    # menu changes nothing in it.
    plain, _, bases = game(args, work, display, "plain", None)
    fadeHash, out, shots = game(args, work, display, "fade", "400-400:1000:0:0;500-500:1000:0:0",
                                {"G64_TEST_VIEW_HASH": "398-520"})
    ok &= check(plain is not None and fadeHash is not None, "both games give their hash at frame 600")
    if not ok:
        print(out[-3000:])
        return False, None
    ok &= check(plain == fadeHash, "the menu and its fade change nothing in the game (%s, %s)" % (plain, fadeHash))

    # 1. The steps, one a game frame.
    steps = [(int(a), int(b)) for a, b in re.findall(r"menu test: pause ramp (\d+) at frame (\d+)", out)]
    opening = [s for s in steps if s[1] < 450]
    closing = [s for s in steps if s[1] >= 450]
    ok &= check([s[0] for s in opening] == list(range(1, 14)),
                "the pane opens in 12 steps, then is open (%s)" % [s[0] for s in opening])
    ok &= check(all(b[1] == a[1] + 1 for a, b in zip(opening, opening[1:])), "one step a game frame on the way in")
    ok &= check(opening and opening[0][1] == 400, "the first step is at Start's frame (%s)" % opening[:1])
    ok &= check([s[0] for s in closing] == list(range(101, 113)) + [0],
                "the pane closes in 12 steps, then is gone (%s)" % [s[0] for s in closing])
    ok &= check(all(b[1] == a[1] + 1 for a, b in zip(closing, closing[1:])), "one step a game frame on the way out")
    taken = out.find("menu test: the pause menu takes input")
    ok &= check(taken > out.find("pause ramp 13 at"), "the menu takes input once the pane is open")

    # 3. The view's draw leaves the game's memory as it was.
    before = dict(re.findall(r"view hash before frame (\d+): ([0-9a-f]+)", out))
    after = {f: (h, int(d)) for f, h, d in re.findall(r"view hash after frame (\d+): ([0-9a-f]+), dropped (\d+)", out)}
    same = [f for f in before if f in after and after[f][0] == before[f]]
    ok &= check(len(before) >= 100 and len(same) == len(before),
                "the game's memory is the same after each view's draw (%d of %d frames)" % (len(same), len(before)))
    dropped = sum(d for _, d in after.values())
    ok &= check(dropped == 0, "the game's text buffer dropped no string (%d)" % dropped)

    # 2. The pictures. The pane of six rows is 175 by 160 round 160, 110 once open (G64PaneView). At step k of 6 on
    # the way in it is k sixths of that, round 26k, 18k. At step j of 5 on the way out it is j sixths smaller, round
    # 160 + 26j, 110 + 20j. The game without the menu shows the same view without the pane.
    def at(f):
        return pane_cells(shots[f], bases[f])
    full = (80, 40, 240, 180)
    c, _ = at(400)
    ok &= check(share(c, (18, 10, 34, 26)) > 0.6 and share(c, full) < 0.1,
                "at the first step a small pane is at the top left (%.2f, %.2f)" % (share(c, (18, 10, 34, 26)), share(c, full)))
    c, _ = at(402)
    ok &= check(share(c, (50, 28, 106, 80)) > 0.6 and share(c, (130, 100, 240, 180)) < 0.1,
                "at the third step it is larger, still left of and above the middle (%.2f, %.2f)"
                % (share(c, (50, 28, 106, 80)), share(c, (130, 100, 240, 180))))
    c, p7 = at(406)
    ok &= check(share(c, full) > 0.6, "at the seventh step the pane is full size round the middle (%.2f)" % share(c, full))
    c, p12 = at(411)
    ok &= check(share(c, full) > 0.5, "at the twelfth step the pane is there (%.2f)" % share(c, full))
    ok &= check(bright(p7, full) * 3 < bright(p12, full) and bright(p12, full) > 200,
                "the text comes up (%d, then %d)" % (bright(p7, full), bright(p12, full)))
    _, p500 = at(500)
    c, p501 = at(501)
    ok &= check(bright(p501, full) < bright(p500, full) and bright(p500, full) > 100,
                "the text goes on the way out (%d, then %d)" % (bright(p500, full), bright(p501, full)))
    c, _ = at(507)
    ok &= check(share(c, (190, 130, 234, 170)) > 0.6 and share(c, (80, 40, 150, 100)) < 0.1,
                "on the way out a smaller pane is right of and below the middle (%.2f, %.2f)"
                % (share(c, (190, 130, 234, 170)), share(c, (80, 40, 150, 100))))
    c, _ = at(511)
    ok &= check(share(c, (0, 0, 320, 240)) < 0.02, "at the last step there is no pane (%.2f)" % share(c, (0, 0, 320, 240)))

    # 5. Between game frames the pane grows smoothly: a picture drawn half way from step 2 to step 3 (G64_TEST_SHOT_T)
    # shows a pane between the two, in size and in place.
    _, _, halves = game(args, work, display, "half", "400-400:1000:0:0;500-500:1000:0:0",
                        {"G64_TEST_SHOT_T": "0.5", "G64_TEST_SHOTS": os.path.join(work, "half-") + ":402,508"})
    # The view without the pane, drawn at the same blend.
    _, _, halfBases = game(args, work, display, "halfplain", None,
                           {"G64_TEST_SHOT_T": "0.5", "G64_TEST_SHOTS": os.path.join(work, "halfplain-") + ":402,508"})

    # The edge that moves is read on a band of rows inside the pane at both steps: the right edge on the way in, the
    # left edge on the way out. The glove and the scene may differ a little between the games elsewhere.
    for a, b, what, band, side in ((401, 402, "grows", (32, 48), max), (507, 508, "shrinks", (160, 176), min)):
        def edge(cells):
            xs = [x for x, y in cells if band[0] <= y < band[1] and ((x < 160) if side is max else (x >= 150))]
            return side(xs) if xs else None
        ea, eb = edge(at(a)[0]), edge(at(b)[0])
        eh = edge(pane_cells(halves[b], halfBases[b])[0])
        between = None not in (ea, eb, eh) and min(ea, eb) < eh < max(ea, eb)
        ok &= check(between, "half way between two steps the pane %s smoothly: its edge at %s lies between %s and %s"
                    % (what, eh, ea, eb))
    return ok, fadeHash


def gate(args, work, display, fadeHash):
    ok = True
    pressed, out, _ = game(args, work, display, "gate", "400-400:1000:0:0;405-405:8000:0:0;500-500:1000:0:0")
    ok &= check(pressed is not None, "the game gives its hash at frame 600")
    closes = re.findall(r"menu test: pause ramp 101 at frame (\d+)", out)
    ok &= check(closes == ["500"], "A while the pane opens picks nothing: the menu closes at Start's frame 500 (%s)"
                % closes)
    ok &= check(pressed == fadeHash, "the hash at frame 600 is the same as with no input (%s, %s)"
                % (pressed, fadeHash))
    # Start at frame 505, while the pane closes, opens the menu again: the pane starts again from its first step.
    again, out, _ = game(args, work, display, "again", "400-400:1000:0:0;500-500:1000:0:0;505-505:1000:0:0",
                         {"G64_TEST_SHOTS": os.path.join(work, "again-") + ":600"})
    steps = [(int(a), int(b)) for a, b in re.findall(r"menu test: pause ramp (\d+) at frame (\d+)", out)]
    late = [s for s in steps if 500 <= s[1] <= 530]
    ok &= check(late[:7] == [(101, 500), (102, 501), (103, 502), (104, 503), (105, 504), (106, 505), (1, 505)]
                and (13, 517) in late,
                "Start while the pane closes opens it again from its first step (%s)" % late[:8])
    ok &= check(again == fadeHash, "the hash at frame 600 is still the same (%s, %s)" % (again, fadeHash))
    return ok


def budget(args, work, display):
    """Settings' lists with values hold many strings: the game's text buffer must take them all. The test's input
    opens the pause menu, goes to Settings, Graphics (7 rows), then Player (10 rows), each with a picture."""
    ok = True
    down = lambda f: "%d-%d:0:0:-80" % (f, f)
    press = lambda f, b: "%d-%d:%x:0:0" % (f, f, b)
    # Start; Down four times to Settings (the fifth of six rows); A opens the sections at Graphics; A opens it; B
    # back; Down three times to Player; A opens it; Down eight times to SCOREBUG.
    steps = [press(400, 0x1000)] + [down(f) for f in (420, 425, 430, 435)] + [press(440, 0x8000), press(445, 0x8000),
             press(470, 0x4000)] + [down(f) for f in (475, 480, 485)] + [press(490, 0x8000)] + \
        [down(f) for f in range(500, 540, 5)]
    _, out, shots = game(args, work, display, "budget", ";".join(steps),
                         {"G64_TEST_VIEW_HASH": "440-560", "G64_TEST_SHOTS": os.path.join(work, "budget-") + ":460,560"})
    after = re.findall(r"view hash after frame (\d+): [0-9a-f]+, dropped (\d+)", out)
    shows = re.findall(r"menu test: the pause menu shows (.*)", out)
    ok &= check(shows[:3] == ["Settings", "Graphics", "Settings"] and "Player" in shows,
                "the input reaches Graphics, then Player (%s)" % shows)
    at = re.findall(r"menu test: the pause menu is at (.*)", out)
    ok &= check(at and at[-1].strip() == "SCOREBUG CORNER", "and SCOREBUG (%s)" % (at[-1:] if at else None))
    dropped = sum(int(d) for _, d in after)
    ok &= check(len(after) >= 100 and dropped == 0,
                "the game's text buffer took every string of the lists (%d frames, %d dropped)" % (len(after), dropped))
    return ok


def budget_hoops(args, work, display):
    """The same lists in a game of Basketball Sim alone, with its arena, scorebug and ticker: the game's text buffer
    must take every string there too. The input goes to Player and down to SCOREBUG, as in budget, and changes the
    scorebug's style on the way back up."""
    ok = True
    down = lambda f: "%d-%d:0:0:-80" % (f, f)
    up = lambda f: "%d-%d:0:0:80" % (f, f)
    press = lambda f, b: "%d-%d:%x:0:0" % (f, f, b)
    steps = [press(400, 0x1000)] + [down(f) for f in (420, 425, 430, 435)] + [press(440, 0x8000)] + \
        [down(f) for f in (445, 450, 455)] + [press(460, 0x8000)] + [down(f) for f in range(470, 510, 5)] + \
        [press(515, 0x0100)] + [up(f) for f in (525, 530, 535)]
    _, out, _ = game(args, work, display, "hoops", ";".join(steps),
                     {"G64_TEST_VIEW_HASH": "440-560", "G64_TEST_SHOTS": os.path.join(work, "hoops-") + ":520,560"},
                     ["--pack", os.path.join(ROOT, "packs-extra", "basketball-sim"), "--start-level", "38"])
    after = re.findall(r"view hash after frame (\d+): [0-9a-f]+, dropped (\d+)", out)
    shows = re.findall(r"menu test: the pause menu shows (.*)", out)
    ok &= check(shows[:2] == ["Settings", "Player"], "the input reaches Player (%s)" % shows)
    at = [a.strip() for a in re.findall(r"menu test: the pause menu is at (.*)", out)]
    ok &= check("SCOREBUG BAR" in at, "and changes SCOREBUG to BAR (%s)" % at[-4:])
    dropped = sum(int(d) for _, d in after)
    ok &= check(len(after) >= 100 and dropped == 0,
                "the game's text buffer took every string in the basketball game (%d frames, %d dropped)"
                % (len(after), dropped))
    if not ok:
        print(out[-3000:])
    return ok


def options_numbers(home):
    """The numbers on options.txt's first line and the lines after it."""
    path = os.path.join(home, "g64coopdx", "Glover", "options.txt")
    try:
        with open(path) as f:
            lines = f.read().split("\n")
    except OSError:
        return None, None
    return [int(v) for v in lines[0].split()], lines[1:]


def setting(home, key):
    try:
        with open(os.path.join(home, "g64coopdx", "Glover", "settings.ini")) as f:
            m = re.search(r"^%s\s*=\s*(\S+)" % re.escape(key), f.read(), re.M)
    except OSError:
        return None
    return m.group(1) if m else None


def settings(args, work, display):
    ok = True
    home = os.path.join(work, "settings")
    folder = os.path.join(home, "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    # Name tags on (number 7), the scorebug CORNER (number 8, style 1), a pack and a level on the lines after it.
    with open(os.path.join(folder, "options.txt"), "w") as f:
        f.write("2 4 0 1 0 0 1 1\nTEST TITLE\n\n13\n")
    numbers0, rest0 = options_numbers(home)
    program = Program(args, work, "settings", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0"},
                      ["--edit-level", "13"])
    env = dict(os.environ, DISPLAY=display)

    def key(*names):
        # Each key is held for a few game frames (20 a second): the game reads the keys once a frame.
        for n in names:
            subprocess.run(["xdotool", "keydown", "--window", win, n], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.15)
            subprocess.run(["xdotool", "keyup", "--window", win, n], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.25)

    def log_count(text):
        return program.text().count(text)

    def wait_more(text, before, seconds=10):
        end = time.time() + seconds
        while time.time() < end:
            if log_count(text) > before:
                return True
            time.sleep(0.1)
        return False

    def press_until(name, text, most=12):
        """Presses the key until the log says text (the newest "is at" line)."""
        for _ in range(most):
            lines = re.findall(r"menu test: the pause menu is at (.*)", program.text())
            if lines and lines[-1].strip() == text:
                return True
            key(name)
            time.sleep(0.2)
        lines = re.findall(r"menu test: the pause menu is at (.*)", program.text())
        return bool(lines) and lines[-1].strip() == text

    def click(x, y):
        """A left click at the point x, y of the game's 320 by 240 picture (the window is 640 by 480)."""
        subprocess.run(["xdotool", "mousemove", "--window", win, str(int(x * 2)), str(int(y * 2))], env=env,
                       stderr=subprocess.DEVNULL)
        time.sleep(0.3)
        subprocess.run(["xdotool", "click", "--window", win, "1"], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.5)

    def open_menu():
        n = log_count("menu test: the pause menu takes input")
        key("Return")
        return wait_more("menu test: the pause menu takes input", n)

    try:
        m = program.wait_for(r"menu test: the Esc bar has Settings: no|g64coopdx - player 1", 120)
        ok &= check(program.wait_for(r"level 13", 60) is not None or m is not None, "the level editor starts")
        time.sleep(3)
        out = subprocess.run(["xdotool", "search", "--pid", str(program.proc.pid)], env=env,
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.decode().split()
        win = out[-1] if out else None
        ok &= check(win is not None, "the window is there")
        if not ok:
            return False
        subprocess.run(["xdotool", "windowactivate", "--sync", win], env=env, stderr=subprocess.DEVNULL)
        subprocess.run(["xdotool", "windowfocus", "--sync", win], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.5)

        # 6. The Esc bar in the game.
        key("Escape")
        time.sleep(0.5)
        ok &= check("menu test: the Esc bar has Settings: no" in program.text(), "the Esc bar has no Settings in the game")
        key("Escape")
        time.sleep(0.5)

        # 1. Keys.
        ok &= check(open_menu(), "Return opens the pause menu, which then takes input")
        ok &= check(press_until("Down", "Settings"), "Down reaches Settings")
        key("c")
        ok &= check(press_until("Down", "Player"), "A opens Settings; Down reaches Player")
        key("c")
        time.sleep(0.3)
        ok &= check("menu test: the pause menu shows Player" in program.text(), "A opens Player")
        ok &= check(press_until("Down", "SCOREBUG CORNER"), "Down reaches SCOREBUG, at CORNER")
        key("Right")
        time.sleep(0.5)
        ok &= check(re.findall(r"menu test: the pause menu is at (.*)", program.text())[-1].strip() == "SCOREBUG BAR",
                    "Right changes it to BAR")
        numbers, rest = options_numbers(home)
        ok &= check(numbers is not None and numbers[7] == 2, "options.txt has the scorebug BAR (number 8 is %s)"
                    % (numbers[7] if numbers else None))
        ok &= check(numbers is not None and numbers[:7] == numbers0[:7] and rest == rest0,
                    "options.txt keeps its other numbers and lines (%s, %s)" % (numbers, rest))

        # 2. Back to the main list, and the fade out.
        key("x")
        time.sleep(0.3)
        ok &= check(program.text().rstrip().count("the pause menu shows Settings") >= 2, "B goes back to the sections")
        key("x")
        time.sleep(0.3)
        ok &= check("menu test: the pause menu shows the menu" in program.text(), "B again goes back to the main list")
        n = log_count("pause ramp 101")
        key("Return")
        ok &= check(wait_more("pause ramp 101", n), "Return closes the menu with the fade")
        time.sleep(1.5)

        # 3. The mouse.
        ok &= check(open_menu(), "the menu opens again")
        # The level editor's host has seven rows: Settings is the fifth. The pane is 184 high round 110, its first
        # row's text 54 below its top and each row 20 below the one before.
        click(160, 110 - 92 + 54 + 4 * 20 - 6)
        ok &= check(wait_more("the pause menu shows Settings", 1), "a click on Settings opens it")
        # The sections' list: Back, Graphics, Audio, Controls, Player: 5 rows, 144 high.
        click(160, 110 - 72 + 54 + 4 * 20 - 6)
        ok &= check(wait_more("the pause menu shows Player", 1), "a click on Player opens it")
        # Down to NAME TAGS, then a click on its value's right half.
        ok &= check(press_until("Down", "NAME TAGS YES"), "Down reaches NAME TAGS")
        # The list is Back, NAME, GLOVE MODEL, BALL MODEL, COLORS, SENSITIVITY, FREE CAMERA, INVERT Y, NAME TAGS and
        # SCOREBUG. At NAME TAGS (row 8 of 10) the pane shows rows 5 to 9: NAME TAGS is its fourth row.
        shown = 3
        click(160 + 260 / 4 + 20, 110 - 72 + 54 + shown * 20 - 6)
        time.sleep(0.5)
        numbers, _ = options_numbers(home)
        ok &= check(numbers is not None and numbers[6] == 0, "a click right of the value turns name tags off "
                    "(number 7 is %s)" % (numbers[6] if numbers else None))
        # A click on the label only chooses the row: the value stays.
        click(160 - 130 + 30, 110 - 72 + 54 + shown * 20 - 6)
        time.sleep(0.5)
        numbers, _ = options_numbers(home)
        ok &= check(numbers is not None and numbers[6] == 0, "a click on the label changes nothing "
                    "(number 7 is %s)" % (numbers[6] if numbers else None))

        # 4. Audio.
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Up", "Audio"), "Up reaches Audio")
        key("c")
        lines = re.findall(r"menu test: the pause menu is at MASTER VOLUME (\d+)", program.text())
        ok &= check(bool(lines), "the section is at MASTER VOLUME")
        volume = int(lines[-1]) if lines else 0
        key("Left")
        time.sleep(0.5)
        ok &= check(setting(home, "master_volume") == str(max(0, volume - 10)),
                    "Left takes settings.ini's master volume from %d to %d at once (%s)"
                    % (volume, max(0, volume - 10), setting(home, "master_volume")))

        # 5. Controls: KEYBOARD opens the Controls window.
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Controls"), "Down reaches Controls")
        key("c")
        ok &= check(press_until("Down", "KEYBOARD"), "the section is at KEYBOARD")
        key("c")
        time.sleep(0.5)
        ok &= check("menu test: window Controls" in program.text() and "menu test: the menu is open" in program.text(),
                    "A on KEYBOARD opens the Controls window")
        key("Escape")
        time.sleep(0.5)
        ok &= check(re.findall(r"menu test: the pause menu is at (.*)", program.text())[-1].strip() == "KEYBOARD",
                    "the pane is still at KEYBOARD")
    finally:
        program.stop()
    if not ok:
        print(program.text()[-4000:])
    return ok


def pad_b(args, work, display):
    """The controller's B closes the Controls window that the pause menu's KEYBOARD opened, and the pane stays at
    KEYBOARD. A virtual controller (WEEMITT_VIRTUAL_PLAN, in game frames) does every press: Start, Down to Settings,
    A, Down to Controls, A, A on KEYBOARD, then B. A second B later goes back to the sections."""
    ok = True
    steps = [(6, 600)] + [(12, f) for f in (620, 630, 640)] + [(0, 660)] + [(12, f) for f in (670, 680)] + \
        [(0, 690), (0, 700), (1, 720), (1, 760)]
    plan = ",".join("b:%d:%d:%d" % (button, f, f + 3) for button, f in steps)
    program = Program(args, work, "pad-b", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                     "WEEMITT_VIRTUAL_PADS": "1", "WEEMITT_VIRTUAL_PLAN": plan},
                      ["--edit-level", "13"])
    try:
        # B at game frame 760 comes about 2 seconds after the first B.
        if program.wait_for(r"menu test: closed by the controller's B", 150) is not None:
            time.sleep(4)
    finally:
        program.stop()
    text = program.text()
    opened = text.find("menu test: window Controls")
    closed = text.find("menu test: closed by the controller's B")
    ok &= check(opened >= 0, "the pad's A on KEYBOARD opens the Controls window")
    ok &= check(closed > opened >= 0, "the controller's B closes it")
    between = text[closed:text.find("the pause menu shows", closed)] if closed >= 0 else ""
    ok &= check(closed >= 0 and "the pause menu is at" not in between,
                "that B doesn't reach the pane: it stays at KEYBOARD")
    ok &= check(closed >= 0 and "the pause menu shows Settings" in text[closed:],
                "the next B goes back to the sections")
    if not ok:
        print(text[-3000:])
    return ok


def pad_b_key_wait(args, work, display):
    """The controller's B closes the Controls window while it waits for a key (round settings, step 8)."""
    ok = True
    steps = [(6, 600)] + [(12, f) for f in (620, 630, 640)] + [(0, 660)] + [(12, f) for f in (670, 680)] + \
        [(0, 690), (0, 700), (1, 800)]
    plan = ",".join("b:%d:%d:%d" % (button, f, f + 3) for button, f in steps)
    program = Program(args, work, "pad-b-key", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                         "WEEMITT_VIRTUAL_PADS": "1", "WEEMITT_VIRTUAL_PLAN": plan},
                      ["--edit-level", "13"])
    env = dict(os.environ, DISPLAY=display)
    try:
        at = program.wait_for(r"menu test: key button at (\d+) (\d+)", 120)
        if at is not None:
            out = subprocess.run(["xdotool", "search", "--pid", str(program.proc.pid)], env=env,
                                 stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.decode().split()
            win = out[-1] if out else None
            if win:
                subprocess.run(["xdotool", "mousemove", "--window", win, at.group(1), at.group(2)], env=env,
                               stderr=subprocess.DEVNULL)
                time.sleep(0.3)
                subprocess.run(["xdotool", "click", "--window", win, "1"], env=env, stderr=subprocess.DEVNULL)
        if program.wait_for(r"menu test: closed by the controller's B", 60) is not None:
            time.sleep(1)
    finally:
        program.stop()
    text = program.text()
    waiting = text.find("menu test: waiting for a key")
    closed = text.find("menu test: closed by the controller's B")
    ok &= check(waiting >= 0, "a click on the first key's button makes the window wait for a key")
    ok &= check(closed > waiting >= 0, "the controller's B closes the window while it waits")
    ok &= check(closed >= 0 and "menu test: the wait for a key ended" in text[waiting:], "the wait for a key ends")
    if not ok:
        print(text[-3000:])
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--keep", action="store_true", help="keep the pictures and the logs")
    p.add_argument("--round", choices=["fade", "settings", "hoops"], help="run one round only")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("pause_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("pause_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="pausewindow-")
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    ok = True
    try:
        if args.round in (None, "fade"):
            good, fadeHash = fade(args, work, display)
            ok &= good
            if good:
                ok &= gate(args, work, display, fadeHash)
        if args.round == "hoops":
            ok &= budget_hoops(args, work, display)
        if args.round in (None, "settings"):
            ok &= budget(args, work, display)
            ok &= budget_hoops(args, work, display)
            ok &= settings(args, work, display)
            ok &= pad_b(args, work, display)
            ok &= pad_b_key_wait(args, work, display)
    finally:
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("pause_window: the pictures and the logs are in %s" % work)
        print("pause_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
