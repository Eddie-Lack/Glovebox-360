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

Round styles. The same fade in each style that the window draws (settings.ini's pause_style): the same steps, the
same view hash, the same hash at frame 600; the pane covers its box once open and is gone after the last step.

Round lists. Level select in GLOVER, 8-BIT and MODERN opens; DELUXE's Synergy Center opens, then its first menu.

Round rows. The pause menu in each kind of game: a game alone, the level editor, its canvas, a pack whose script hides
Checkpoint and whose host has options, the Deluxe style and a Singleplayer session. The log names its rows.

Round custom. The pause menu's Custom in a game alone, as its host: GRAVITY, MIRROR WORLD and FIRST PERSON changed
from the list, and the game runs on.

Round stopped. A Singleplayer session (LEVEL SELECT at Atlantis 1): the game frame stays while its pause menu is open,
and the hash at frame 600 is the same as without the menu.

Round settings. The level editor alone (six rows in its pause menu), driven by xdotool's keys and mouse.

1. The Esc bar has no Settings menu in the game ("menu test: the Esc bar has Settings: no").
2. Return (the keyboard's Start) opens the pause menu. Down reaches Settings, C (the keyboard's A) opens it, Down
   reaches Player, C opens it. Down reaches SCOREBUG, Right changes it from CORNER to BAR. options.txt has number 8 = 2
   at once, and its other numbers and lines are as they were.
3. X (the keyboard's B) twice goes back to the main list. Return closes the menu with the fade.
4. With the mouse: the menu again, a click on Settings, a click on Player, Down to NAME TAGS, a click right of its
   value. options.txt has number 7 = 0.
5. Audio: Left on MASTER VOLUME. settings.ini has the volume 10 lower at once.
6. Controls: C on KEYBOARD opens the Controls window. A key's button waits for a key, and a click on the other tab ends
   the wait. Escape closes the window, and the pane is still at KEYBOARD.
7. A virtual controller opens the Controls window the same way. Its B closes it, and the pane is still at KEYBOARD.
   Its next B goes back to the sections.
8. The same, with a click on the window's first key button before the B: the window waits for a key, which a
   controller can't give. The controller's B still closes it, and the wait ends.
9. Appearance: Pause menu's PAUSE MENU goes from GLOVER to 8-BIT and back, kept in settings.ini at once; Glove and
   ball opens.
10. Once Tab has left edit mode, Checkpoint's list opens, and Exit's list opens at Leave: the level editor has no Back
    to the hub.
11. The pause menu's Menu opens the Esc menu, and a virtual controller's D-pad and A move in it: the bar's first menu,
    its Chat item, and the on-screen keyboard on the chat's line, whose Start sends the line (round padmenu).
12. A virtual controller's A on Player's NAME opens the Player window with the on-screen keyboard, whose Start takes the
    name.

PAUSE_SHOTS=DIR keeps a picture of each style and of the lists in DIR.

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
# PAUSE_SHOTS=DIR keeps pictures of the panes there.
SHOTS = os.environ.get("PAUSE_SHOTS")


def screen_shot(display, name, win):
    """A picture of the window in PAUSE_SHOTS, if it is set."""
    if not SHOTS or shutil.which("import") is None:
        return
    os.makedirs(SHOTS, exist_ok=True)
    time.sleep(0.5)
    subprocess.run(["import", "-display", display, "-window", win, os.path.join(SHOTS, name + ".png")],
                   stderr=subprocess.DEVNULL)


def keep_shot(path, name):
    if SHOTS and os.path.exists(path):
        os.makedirs(SHOTS, exist_ok=True)
        shutil.copy(path, os.path.join(SHOTS, name + ".png"))


def style_box(style, count, values=False):
    """The pane's box (x0, y0, x1, y1) in a style, as g64_pause_layout (src/client/pausestyle.c) puts it."""
    count = max(1, min(7, count))
    table = {1: ((272, 192), 24 + 16 * count + 20, 116), 2: ((276, 200), 30 + 18 * count + 14, 112),
             3: ((270, 196), 36 + 19 * count + 16, 114), 4: ((250, 150), 40 + 20 * count + 14, 120),
             5: ((280, 210), 34 + 19 * count + 16, 116), 6: ((284, 200), 70 + 18 * count + 30, 120)}
    if style == 0:
        w, h, mid = 260 if values else 175, count * 16 + 64 if count <= 6 else count * 20 + 44, 110
    else:
        widths, h, mid = table[style]
        w = widths[0] if values else widths[1]
    top = mid - h / 2
    if style == 4:
        x0 = 35 if values else 24
        return (x0, top, x0 + w, top + h)
    return (160 - w / 2, top, 160 + w / 2, top + h)


STYLE_NAMES = ["GLOVER", "8-BIT", "16-BIT", "POLYGON", "MODERN", "FUTURE", "DELUXE"]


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
        return False, None, None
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
    return ok, fadeHash, bases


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


def styles(args, work, display, fadeHash, bases):
    """Round styles. The fade of round fade in each style that the window draws (settings.ini's pause_style): the same
    steps, the game's memory the same after each view's draw, the same hash at frame 600. The window's pane covers
    its box once open, and is gone after the last step."""
    ok = True
    keep_shot(bases[411].replace("plain-", "fade-"), "style-GLOVER")
    for style in range(1, len(STYLE_NAMES)):
        name = "style%d" % style
        folder = os.path.join(work, name, "g64coopdx", "Glover")
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "settings.ini"), "w") as f:
            f.write("[appearance]\npause_style=%d\n" % style)
        h, out, shots = game(args, work, display, name, "400-400:1000:0:0;500-500:1000:0:0",
                             {"G64_TEST_VIEW_HASH": "398-520"})
        what = STYLE_NAMES[style]
        ok &= check("the pause menu's style is %s" % what in out, "%s: the menu takes the style" % what)
        steps = [int(a) for a, b in re.findall(r"menu test: pause ramp (\d+) at frame (\d+)", out)]
        ok &= check(steps == list(range(1, 14)) + list(range(101, 113)) + [0], "%s: the same steps" % what)
        before = dict(re.findall(r"view hash before frame (\d+): ([0-9a-f]+)", out))
        after = dict((f, d) for f, d, _ in re.findall(r"view hash after frame (\d+): ([0-9a-f]+), dropped (\d+)", out))
        same = [f for f in before if after.get(f) == before[f]]
        ok &= check(len(before) >= 100 and len(same) == len(before),
                    "%s: the game's memory is the same after each view's draw (%d of %d)" % (what, len(same), len(before)))
        ok &= check(h == fadeHash, "%s: the same hash at frame 600 (%s, %s)" % (what, h, fadeHash))
        box = style_box(style, 5)
        box = (int(box[0]) + 8, int(box[1]) + 8, int(box[2]) - 8, int(box[3]) - 8)
        try:
            open_cells, _ = pane_cells(shots[411], bases[411])
            gone, _ = pane_cells(shots[511], bases[511])
        except (OSError, KeyError, zlib.error):
            open_cells, gone = set(), {(x, y) for x in range(0, 320, 4) for y in range(0, 240, 4)}
        ok &= check(share(open_cells, box) > 0.5, "%s: the pane covers its box once open (%.2f)"
                    % (what, share(open_cells, box)))
        ok &= check(share(gone, (0, 0, 320, 240)) < 0.02, "%s: and is gone after the last step (%.2f)"
                    % (what, share(gone, (0, 0, 320, 240))))
        keep_shot(shots[411], "style-" + what)
    return ok


def lists(args, work, display):
    """Round lists. The lists that scroll show their marks, and DELUXE's Synergy Center opens: Level select in GLOVER,
    8-BIT and MODERN, and the Synergy Center and its first menu in DELUXE. DELUXE's slot machine is pulled at the
    menu's start and on each pick, and pays three sevens. With PAUSE_SHOTS, a picture of each."""
    ok = True
    down = lambda f: "%d-%d:0:0:-80" % (f, f)
    press = lambda f, b: "%d-%d:%x:0:0" % (f, f, b)
    for style, steps, wants in (
            (0, [down(420), down(425), press(440, 0x8000)], ["Level select"]),
            (1, [down(420), down(425), press(440, 0x8000)], ["Level select"]),
            (4, [down(420), down(425), press(440, 0x8000)], ["Level select"]),
            (6, [down(f) for f in (416, 420, 425, 430, 435, 438)] + [press(440, 0x8000), press(470, 0x8000)],
             ["Synergy Center", "Pause Intelligence"])):
        what = STYLE_NAMES[style]
        name = "lists%d" % style
        folder = os.path.join(work, name, "g64coopdx", "Glover")
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "settings.ini"), "w") as f:
            f.write("[appearance]\npause_style=%d\n" % style)
        _, out, _ = game(args, work, display, name, ";".join([press(400, 0x1000)] + steps),
                         {"G64_TEST_SHOTS": os.path.join(work, name + "-") + ":460,490"})
        if "Level select" in wants:
            ok &= check("menu test: the level list is open" in out, "%s: Level select opens" % what)
        else:
            shows = re.findall(r"menu test: the pause menu shows (.*)", out)
            ok &= check(shows[:2] == wants, "%s: %s opens, then %s (%s)" % (what, wants[0], wants[1], shows))
        keep_shot(os.path.join(work, name + "-00460.png"), "list-%s" % what)
        if style == 6:
            keep_shot(os.path.join(work, name + "-00490.png"), "list-DELUXE-menu")
            pulls = out.count("menu test: the slot machine's lever is pulled")
            ok &= check(pulls == 3, "DELUXE: the slot machine's lever is pulled when the menu opens and on each pick (%d)"
                        % pulls)
        else:
            ok &= check("slot machine" not in out, "%s: no slot machine" % what)
    # DELUXE's slot machine with three sevens: it pays once every reel stands, and the menu still takes its keys.
    name = "slots"
    folder = os.path.join(work, name, "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write("[appearance]\npause_style=6\n")
    _, out, _ = game(args, work, display, name, ";".join([press(400, 0x1000), down(420), down(470), press(520, 0x1000)]),
                     {"G64_TEST_SLOT_WIN": "3", "G64_TEST_SHOTS": os.path.join(work, name + "-") + ":425,480"})
    ok &= check("menu test: the slot machine pays 777" in out, "DELUXE: three sevens pay 777")
    at = re.findall(r"menu test: the pause menu is at (.*)", out)
    ok &= check(at[:2] == ["Checkpoint", "Level select"], "DELUXE: the menu moves during the spin and the show (%s)" % at)
    ok &= check("menu test: the pause menu is closed" in out, "DELUXE: and closes")
    keep_shot(os.path.join(work, name + "-00425.png"), "slots-spin")
    keep_shot(os.path.join(work, name + "-00480.png"), "slots-jackpot")
    return ok


def stopped(args, work, display):
    """Round lists. Level select in GLOVER, 8-BIT and MODERN opens; DELUXE's Synergy Center opens, then its first menu.

Round stopped. A Singleplayer session (LEVEL SELECT at Atlantis 1) stops while its pause menu is open: Start at
    frame 400 opens the menu, the game frame stays the same while the menu waits 60 window frames, and the hash at
    frame 600 is the hash of the same session without the menu. A pick from the stopped menu closes it. The
    row Practice opens the practice menu, and its Warp page resets the level. A held Down goes to the last row and stops
    there. A state saved with frame advance on is saved at once."""
    ok = True
    hashes = {}
    texts = {}
    for name, extra in (("single-plain", {}),
                        ("single-pause", {"G64_TEST_INPUT": "400-400:1000:0:0", "G64_TEST_PAUSE_HOLD": "60"})):
        env = dict({"G64_TEST_MENU_LOG": "1", "G64_TEST_HASH": "600", "SDL_VIDEO_WINDOW_POS": "0,0",
                    "G64_LAUNCHER_ROUNDS": "levels"}, **extra)
        # SINGLEPLAYER's CHOSIS option: LEVEL SELECT's empty file 1 starts as the complete file.
        folder = os.path.join(work, name, "g64coopdx", "Glover")
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "settings.ini"), "w") as f:
            f.write("[solo]\nsolo_chosis=1\n")
        program = Program(args, work, name, display, env, [])
        try:
            m = program.wait_for(r"test hash: host frame 600: ([0-9a-f]+)", 180)
        finally:
            program.stop()
        hashes[name] = m.group(1) if m else None
        texts[name] = program.text()
    out = texts["single-pause"]
    ok &= check(None not in hashes.values(), "both sessions give their hash at frame 600 (%s)" % hashes)
    m = re.search(r"menu test: the stopped game waited (\d+) frames at frame (\d+)", out)
    ok &= check(m is not None and int(m.group(1)) >= 60 and int(m.group(2)) <= 401,
                "the game frame stays at the menu's frame while it waits (%s)" % (m.group(0) if m else None))
    steps = [(int(a), int(b)) for a, b in re.findall(r"menu test: pause ramp (\d+) at frame (\d+)", out)]
    opening = [s for s in steps if s[0] <= 13]
    ok &= check([s[0] for s in opening[:13]] == list(range(1, 14)) and len({s[1] for s in opening[:13]}) == 1,
                "the pane opens in its 12 steps while the game stands (%s)" % opening[:3])
    ok &= check(hashes["single-plain"] == hashes["single-pause"],
                "the hash at frame 600 is the same as without the menu (%s)" % hashes)
    plain = texts["single-plain"]
    ok &= check("the stopped game waited" not in plain, "the session without the menu never stops")

    # A pick from the stopped menu: Return opens it, Down reaches Checkpoint, A opens its list and A picks the row it
    # starts at. The menu closes at the pick, and the game goes on to frame 600.
    folder = os.path.join(work, "single-pick", "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_chosis=1\n")
    program = Program(args, work, "single-pick", display, {"G64_TEST_MENU_LOG": "1", "G64_TEST_HASH": "1200",
                                                            "SDL_VIDEO_WINDOW_POS": "0,0",
                                                            "G64_LAUNCHER_ROUNDS": "levels"}, [])
    env = dict(os.environ, DISPLAY=display)
    try:
        ok &= check(program.wait_for(r"level 10, frame", 120) is not None, "the session starts")
        time.sleep(3)
        out = subprocess.run(["xdotool", "search", "--pid", str(program.proc.pid)], env=env,
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.decode().split()
        win = out[-1] if out else None
        if win:
            subprocess.run(["xdotool", "windowfocus", "--sync", win], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.5)
            for name, wait in (("Return", 1.5), ("Down", 0.6), ("c", 0.6), ("c", 0.6)):
                subprocess.run(["xdotool", "keydown", "--window", win, name], env=env, stderr=subprocess.DEVNULL)
                time.sleep(0.15)
                subprocess.run(["xdotool", "keyup", "--window", win, name], env=env, stderr=subprocess.DEVNULL)
                time.sleep(wait)
        m = program.wait_for(r"menu test: checkpoint sends this player to (.*)\n(.|\n)*menu test: pause ramp 101", 20)
        ok &= check(m is not None, "a pick in Checkpoint's list closes the stopped menu (%s)" % (m and m.group(1)))
        ok &= check(program.wait_for(r"test hash: host frame 1200", 120) is not None, "and the game goes on")
    finally:
        program.stop()

    # Practice in the pause menu opens the practice menu: Return opens the pause menu, a held Down goes to Exit, and Up
    # four times and A open the practice menu at Warp, where that A picks nothing. A, down twice (the stick's key, then
    # the D-pad's) and A then choose Warp's Reset level. The pause menu then opens the practice menu again, on that row,
    # and that A picks nothing there either. Then frame advance on, and Save state.
    folder = os.path.join(work, "single-click", "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_chosis=1\n")
    program = Program(args, work, "single-click", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                             "G64_TEST_PRACTICE_LOG": "1",
                                                             "G64_LAUNCHER_ROUNDS": "levels"}, [])
    try:
        ok &= check(program.wait_for(r"level 10, frame", 120) is not None, "the session starts again")
        time.sleep(3)
        out = subprocess.run(["xdotool", "search", "--pid", str(program.proc.pid)], env=env,
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.decode().split()
        win = out[-1] if out else None
        if win:
            subprocess.run(["xdotool", "windowfocus", "--sync", win], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.5)

            def press(name, wait=0.6, held=0.15):
                subprocess.run(["xdotool", "keydown", "--window", win, name], env=env, stderr=subprocess.DEVNULL)
                time.sleep(held)
                subprocess.run(["xdotool", "keyup", "--window", win, name], env=env, stderr=subprocess.DEVNULL)
                time.sleep(wait)

            press("Return", 1.5)
            press("Down", 0.6, 4)
            rows = re.findall(r"menu test: the pause menu is at (.*)", program.text())
            ok &= check(rows[-1:] == ["Exit"] and "Continue" not in rows, "a held Down stops at Exit (%s)" % rows)
            for name in ("Up", "Up", "Up", "Up", "c"):
                press(name)
            ok &= check(program.wait_for(r"menu test: the pause menu opens the practice menu", 10) is not None and
                        program.wait_for(r"practice menu: Glover Practice\|Warp\|", 10) is not None,
                        "A on Practice opens the practice menu at Warp")
            ok &= check("practice menu: Warp|" not in program.text(), "that A opens no page in it")
            for name in ("c", "Down", "g", "c"):
                press(name)
        ok &= check(program.wait_for(r"practice: reset at frame", 20) is not None,
                    "Warp's Reset level resets the level")
        if win:
            time.sleep(4)

            def go(name, want):
                # Presses a key until the menu's newest line in the log ends with want: a busy machine may lose a press.
                for _ in range(15):
                    lines = re.findall(r"(?:practice menu: |the pause menu is at )(.*)", program.text())
                    if lines and lines[-1].endswith(want):
                        return
                    press(name)

            press("Return", 1.5)
            go("Down", "Practice")
            press("c", 1.5)
            menus = re.findall(r"practice menu: (.*)", program.text())
            ok &= check(menus[-1:] == ["Warp|Reset level|"] and program.text().count("practice: reset at frame") == 1,
                        "Practice opens again at Reset level, and resets nothing (%s)" % menus[-2:])
            # Frame advance on, then Savestate's Save state.
            for name, want in (("x", "Glover Practice|Warp|"), ("Down", "|Frame advance|"),
                               ("c", "Frame advance|Frame advance|")):
                go(name, want)
            press("c")
            for name, want in (("x", "Glover Practice|Frame advance|"), ("Up", "|Savestate|"), ("c", "Savestate|Slot|"),
                               ("Down", "|Save state|")):
                go(name, want)
            press("c")
            ok &= check(program.wait_for(r"practice: frame advance on at frame", 10) is not None and
                        program.wait_for(r"practice: save slot 1 at frame (.|\n)*practice menu: -\|-\|saved state 1", 10)
                        is not None, "with frame advance on, Save state saves at once")
    finally:
        program.stop()
    if not ok:
        print(out[-3000:])
    return ok


def budget(args, work, display):
    """Settings' lists with values hold many strings: the game's text buffer must take them all. The test's input
    opens the pause menu, goes to Settings, Graphics (7 rows), then Player (7 rows), each with a picture."""
    ok = True
    down = lambda f: "%d-%d:0:0:-80" % (f, f)
    press = lambda f, b: "%d-%d:%x:0:0" % (f, f, b)
    # Start; Down three times to Settings (the fourth of five rows: Continue, Checkpoint, Level select, Settings, Exit);
    # A opens the sections at Graphics; A opens it; B back; Down three times to Player; A opens it; Down five times to
    # SCOREBUG.
    steps = [press(400, 0x1000)] + [down(f) for f in (420, 425, 430)] + [press(440, 0x8000), press(445, 0x8000),
             press(470, 0x4000)] + [down(f) for f in (475, 480, 485)] + [press(490, 0x8000)] + \
        [down(f) for f in range(500, 525, 5)]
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
    # A match has no Checkpoint: Settings is the third row.
    steps = [press(400, 0x1000)] + [down(f) for f in (420, 425)] + [press(440, 0x8000)] + \
        [down(f) for f in (445, 450, 455)] + [press(460, 0x8000)] + [down(f) for f in range(470, 495, 5)] + \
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
        # The level editor's host has six rows while they edit: Continue, Level select, Settings, Menu, Invite and
        # Exit. The pane is 160 high round 110 (G64PaneHeight), its first row's text 54 below its top and each row 20
        # below the one before.
        click(160, 110 - 80 + 54 + 2 * 20 - 6)
        ok &= check(wait_more("the pause menu shows Settings", 1), "a click on Settings opens it")
        # The sections' list: Back, Graphics, Audio, Controls, Player, Appearance: 6 rows, 160 high.
        click(160, 110 - 80 + 54 + 4 * 20 - 6)
        ok &= check(wait_more("the pause menu shows Player", 1), "a click on Player opens it")
        # Down to NAME TAGS, then a click on its value's right half.
        ok &= check(press_until("Down", "NAME TAGS YES"), "Down reaches NAME TAGS")
        screen_shot(display, "player", win)
        # The list is Back, NAME, SENSITIVITY, FREE CAMERA, INVERT Y, NAME TAGS and SCOREBUG. At NAME TAGS (row 5 of 7)
        # the pane shows rows 2 to 6: NAME TAGS is its fourth row.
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
        # The first key's button waits for a key. A click on the Controller tab ends the wait: no key is given.
        at = re.findall(r"menu test: key button at (\d+) (\d+)", program.text())[-1]
        before = setting(home, "key.A")
        for x, y in ((0, 0), (-54, -71)):
            subprocess.run(["xdotool", "mousemove", "--window", win, str(int(at[0]) + x), str(int(at[1]) + y)],
                           env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.3)
            subprocess.run(["xdotool", "click", "--window", win, "1"], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.5)
        ok &= check(wait_more("menu test: the wait for a key ended", 0, 5) and
                    "menu test: waiting for a key" in program.text(), "the other tab ends the wait for a key")
        key("n")
        key("Escape")
        time.sleep(0.5)
        ok &= check(re.findall(r"menu test: the pause menu is at (.*)", program.text())[-1].strip() == "KEYBOARD",
                    "the pane is still at KEYBOARD")
        ok &= check(before is not None and setting(home, "key.A") == before, "the next key was given to no input (%s, %s)"
                    % (before, setting(home, "key.A")))

        # 5b. Player: A on NAME opens the Player window, whose field has the keyboard. Escape keeps what was typed.
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Player"), "Down reaches Player")
        key("c")
        time.sleep(0.3)
        ok &= check(press_until("Up", "Back") and (key("Down") or True) and
                    re.findall(r"menu test: the pause menu is at (.*)", program.text())[-1].startswith("NAME"),
                    "the section's first row is NAME")
        key("c")
        time.sleep(1)
        subprocess.run(["xdotool", "type", "--window", win, "--delay", "80", "Ab cd"], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.5)
        key("Escape")
        time.sleep(0.5)
        try:
            with open(os.path.join(folder, "name.txt")) as f:
                name = f.read().strip()
        except OSError:
            name = None
        ok &= check(name == "Ab cd", "the window's field takes the keys at once, and Escape keeps the name (%s)" % name)
        n = log_count("menu test: windows open: Player")
        key("Escape")
        time.sleep(0.5)
        ok &= check(log_count("menu test: windows open: Player") == n, "the Esc bar opens without that window")
        key("Escape")
        time.sleep(0.5)

        # 9. Appearance: its two lists, and the pause menu's style changed and kept in settings.ini.
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Appearance"), "Down reaches Appearance")
        key("c")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Pause menu"), "A opens Appearance, at Pause menu")
        screen_shot(display, "appearance", win)
        key("c")
        ok &= check(press_until("Down", "PAUSE MENU GLOVER"), "A opens Pause menu, at PAUSE MENU GLOVER")
        key("Right")
        time.sleep(0.5)
        ok &= check(setting(home, "pause_style") == "1" and "the pause menu's style is 8-BIT" in program.text(),
                    "Right changes it to 8-BIT, and settings.ini has pause_style=1 (%s)" % setting(home, "pause_style"))
        screen_shot(display, "appearance-8bit", win)
        key("Left")
        time.sleep(0.5)
        ok &= check(setting(home, "pause_style") == "0", "Left changes it back to GLOVER (%s)"
                    % setting(home, "pause_style"))
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Glove and ball"), "Down reaches Glove and ball")
        key("c")
        time.sleep(0.5)
        ok &= check("menu test: the pause menu shows Glove and ball" in program.text(), "A opens Glove and ball")
        screen_shot(display, "glove-and-ball", win)

        # 10. Checkpoint and Exit in the main list.
        n = log_count("the pause menu shows the menu")
        for _ in range(3):
            key("x")
            time.sleep(0.3)
        ok &= check(log_count("the pause menu shows the menu") > n, "B three times goes back to the main list")
        # Checkpoint is there while the host plays: Tab leaves edit mode.
        key("Return")
        time.sleep(1.5)
        key("Tab")
        time.sleep(1.5)
        ok &= check(open_menu(), "the menu opens in play")
        ok &= check(press_until("Up", "Checkpoint"), "Up reaches Checkpoint")
        key("c")
        time.sleep(0.5)
        ok &= check("menu test: the pause menu shows Checkpoint" in program.text(), "A opens Checkpoint's list")
        screen_shot(display, "checkpoint", win)
        key("x")
        time.sleep(0.3)
        ok &= check(press_until("Down", "Exit"), "B goes back; Down reaches Exit")
        key("c")
        time.sleep(0.5)
        ok &= check("menu test: the pause menu shows Exit" in program.text(), "A opens Exit's list")
        lines = [l.strip() for l in re.findall(r"menu test: the pause menu is at (.*)", program.text())]
        # The level editor has no Back to the hub: it would leave the level that is edited.
        ok &= check(lines[-1:] == ["Leave"], "Exit's list opens at Leave, with no Back to the hub (%s)" % lines[-1:])
        screen_shot(display, "exit", win)
        key("x")
        time.sleep(0.3)

        # 11. Menu with the keyboard: the arrows and A move in the Esc bar.
        ok &= check(press_until("Up", "Menu"), "B goes back; Up reaches Menu")
        key("c", "Down", "Down", "c")
        ok &= check(wait_more("menu test: windows open: Chat", 0), "A opens the Esc menu; the arrows and A pick Chat there")
        key("Escape")
        time.sleep(0.3)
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
    # In edit mode there is no Checkpoint and Level select is gray: one Down goes from Continue to Settings.
    steps = [(6, 600), (12, 620)] + [(0, 660)] + [(12, f) for f in (670, 680)] + \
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


def pad_menu(args, work, display):
    """The pause menu's Menu opens the Esc menu, and the controller's D-pad and A move in it. A virtual controller does
    every press: Start, Down past Settings to Menu, A. The bar's first menu has the focus; A opens it, Down moves to its
    second item and A picks it, which opens the Chat window. A on the chat's line opens the on-screen keyboard: A types
    its first key, B takes it away, A types it again, and Start sends the line. Start and B don't close the menu while
    the keyboard is open. B then closes the Esc menu."""
    ok = True
    # In edit mode there is no Checkpoint and Level select is gray: two Downs go from Continue past Settings to Menu.
    steps = [(6, 600)] + [(12, f) for f in (620, 630)] + [(0, 660), (0, 690), (12, 710), (0, 730)] + \
        [(0, 770), (0, 790), (1, 810), (0, 830), (6, 850), (1, 900)]
    plan = ",".join("b:%d:%d:%d" % (button, f, f + 3) for button, f in steps)
    program = Program(args, work, "pad-menu", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                        "WEEMITT_VIRTUAL_PADS": "1", "WEEMITT_VIRTUAL_PLAN": plan},
                      ["--edit-level", "13"])
    try:
        if program.wait_for(r"menu test: closed by the controller's B", 150) is not None:
            time.sleep(1)
    finally:
        program.stop()
    text = program.text()
    at = text.find("menu test: the pause menu is at Menu")
    opened = text.find("menu test: the pause menu opens the Esc menu")
    bar = re.search(r"menu test: the controller is on the bar's (.+)", text)
    shown = re.search(r"menu test: windows open: (?!none)(.+)", text)
    closed = text.find("menu test: closed by the controller's B")
    ok &= check(0 <= at < opened, "Down after Settings reaches Menu, and A opens the Esc menu")
    ok &= check(bar is not None and bar.start() > opened, "the bar's first menu has the controller's focus")
    ok &= check(shown is not None and shown.group(1) == "Chat" and (bar is None or shown.start() > bar.start()),
                "A opens that menu, and Down and A pick its second item, Chat, which opens its window")
    opened = text.find("menu test: the keyboard is open")
    typed = [t.strip() for t in re.findall(r"menu test: the keyboard's text: (.*)", text)]
    done = text.find("menu test: the keyboard finished: A\n")
    ok &= check(shown is not None and 0 <= shown.start() < opened, "A on the chat's line opens the on-screen keyboard")
    ok &= check(typed == ["A", "", "A"], "A types its first key, B takes it away, A types it again (%s)" % typed)
    ok &= check(done > opened >= 0, "Start finishes, and the line is sent")
    ok &= check(done >= 0 and "closed by the controller's" not in text[opened:done],
                "Start and B don't close the menu while the keyboard is open")
    ok &= check(shown is not None and closed > done >= 0, "the controller's B closes the Esc menu")
    if bar is not None and shown is not None:
        print("pause_window: the controller opened %s, then %s" % (bar.group(1), shown.group(1)))
    if not ok:
        print(text[-3000:])
    return ok


def pad_name(args, work, display):
    """The controller's A on the Player section's NAME opens the Player window with the on-screen keyboard. A types its
    first key, Start takes the name, and B closes the window."""
    ok = True
    # In edit mode there is no Checkpoint and Level select is gray: one down goes from Continue to Settings. Player is
    # its fourth section.
    steps = [(6, 600), (12, 620), (0, 660)] + [(12, f) for f in (670, 680, 690)] + \
        [(0, 700), (0, 720), (0, 750), (6, 780), (1, 810)]
    plan = ",".join("b:%d:%d:%d" % (button, f, f + 3) for button, f in steps)
    program = Program(args, work, "pad-name", display, {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0",
                                                        "WEEMITT_VIRTUAL_PADS": "1", "WEEMITT_VIRTUAL_PLAN": plan},
                      ["--edit-level", "13", "--name", "PADDY"])
    try:
        if program.wait_for(r"menu test: closed by the controller's B", 150) is not None:
            time.sleep(1)
    finally:
        program.stop()
    text = program.text()
    good = re.search(r"windows open: Player\n(?:.*\n)*?menu test: the keyboard is open\n(?:.*\n)*?"
                     r"menu test: the keyboard finished: PADDYA\n(?:.*\n)*?menu test: closed by the controller's B", text)
    ok &= check(good is not None, "the controller's A on NAME opens the on-screen keyboard, and Start takes the name")
    if not ok:
        print(text[-3000:])
    return ok


def pad_b_key_wait(args, work, display):
    """The controller's B closes the Controls window while it waits for a key (round settings, step 8)."""
    ok = True
    # In edit mode there is no Checkpoint and Level select is gray: one Down goes from Continue to Settings.
    steps = [(6, 600), (12, 620)] + [(0, 660)] + [(12, f) for f in (670, 680)] + \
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


def rows(args, work, display):
    """Round rows. The pause menu opens in each kind of game, and its rows are the table's (src/client/pausemenu.h):
    a game alone, the level editor, its canvas, a pack whose script hides Checkpoint and whose host has options,
    the Deluxe style, and a Singleplayer session with practice. The log names the rows each time the menu opens."""
    ok = True
    # At frame 400 the editor still waits for the end of level 13's opening. On the canvas the host edits by then: a
    # parked glove has no Checkpoint.
    base = "Continue, Checkpoint, Level select, Settings, Custom, Menu, Exit"
    hide = os.path.join(ROOT, "packs-extra", "hide-and-seek")
    cases = (
        ("alone", None, None, base, "Back to the hub, Leave"),
        ("editor", ["--edit-level", "13"], None,
         "Continue, Checkpoint, Level select (gray), Settings, Menu, Invite, Exit", "Leave"),
        ("canvas", ["--canvas"], None, "Continue, Settings, Menu, Invite, Exit", "Leave"),
        ("hidepack", ["--pack", hide, "--start-level", "13"], None,
         "Continue, Level select, Settings, Mod options, Custom, Menu, Exit", "Back to the hub, Leave"),
        ("deluxe", None, "[appearance]\npause_style=6\n",
         "Continue, Checkpoint, Level select, Settings, Custom, Menu, Synergy Center, Exit", "Back to the hub, Leave"),
    )
    for name, where, ini, want, ways in cases:
        if ini:
            folder = os.path.join(work, "rows-" + name, "g64coopdx", "Glover")
            os.makedirs(folder, exist_ok=True)
            with open(os.path.join(folder, "settings.ini"), "w") as f:
                f.write(ini)
        _, out, _ = game(args, work, display, "rows-" + name, "400-400:1000:0:0;500-500:1000:0:0",
                         {"G64_TEST_SHOTS": os.path.join(work, "rows-" + name + "-") + ":460"}, where)
        got = re.findall(r"menu test: the pause menu's rows: (.*)", out)
        ok &= check(got[:1] == [want], "%s: the rows are %s (%s)" % (name, want, got[:1]))
        got = re.findall(r"menu test: the pause menu's ways out: (.*)", out)
        ok &= check(got[:1] == [ways], "%s: the ways out are %s (%s)" % (name, ways, got[:1]))
        keep_shot(os.path.join(work, "rows-" + name + "-00460.png"), "rows-" + name)
    # A Singleplayer session (LEVEL SELECT) has practice's tools.
    folder = os.path.join(work, "rows-single", "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_chosis=1\n")
    program = Program(args, work, "rows-single", display,
                      {"G64_TEST_MENU_LOG": "1", "SDL_VIDEO_WINDOW_POS": "0,0", "G64_LAUNCHER_ROUNDS": "levels",
                       "G64_TEST_INPUT": "400-400:1000:0:0", "G64_TEST_PAUSE_HOLD": "30"}, [])
    try:
        m = program.wait_for(r"menu test: the pause menu's rows: (.*)\n", 180)
    finally:
        program.stop()
    want = "Continue, Checkpoint, Level select, Practice, Settings, Custom, Menu, Exit"
    ok &= check(m is not None and m.group(1) == want, "single: the rows are %s (%s)" % (want, m and m.group(1)))
    return ok


def custom(args, work, display):
    """Round custom. The pause menu's Custom in a game alone, as its host: A opens the list at GRAVITY, right changes
    it, up goes round past Back and ADVANCED to MIRROR WORLD and FIRST PERSON, and right turns each on. The log names
    each change, and the game runs on to frame 600."""
    ok = True
    down = lambda f: "%d-%d:0:0:-80" % (f, f)
    up = lambda f: "%d-%d:0:0:80" % (f, f)
    right = lambda f: "%d-%d:0:80:0" % (f, f)
    press = lambda f, b: "%d-%d:%x:0:0" % (f, f, b)
    steps = [press(400, 0x1000)] + [down(f) for f in (420, 425, 430, 435)] + [press(440, 0x8000), right(450)]
    steps += [up(455), up(460), up(465), right(470), up(475), right(480), press(490, 0x1000)]
    # The second press of a quick double press on Custom changes nothing in the list that it opened.
    steps.append(press(443, 0x8000))
    hash_, out, _ = game(args, work, display, "custom", ";".join(steps),
                         {"G64_TEST_SHOTS": os.path.join(work, "custom-") + ":485,560"})
    ok &= check("menu test: the pause menu shows Custom" in out, "Custom opens")
    ok &= check("menu test: the pause menu is at GRAVITY 1X" in out, "Custom opens at GRAVITY")
    ok &= check("GRAVITY is 1.5X" not in out, "a second quick press doesn't change it")
    for want in ("GRAVITY is 1.25X", "MIRROR WORLD is ON", "FIRST PERSON is SPINNING"):
        ok &= check("g64coopdx: custom option " + want in out, "the host changes %s" % want)
    ok &= check(hash_ is not None, "the game runs on to frame 600 with the changes")
    keep_shot(os.path.join(work, "custom-00485.png"), "custom-list")
    keep_shot(os.path.join(work, "custom-00560.png"), "custom-game")
    if not ok:
        print(out[-3000:])
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--keep", action="store_true", help="keep the pictures and the logs")
    p.add_argument("--round", choices=["fade", "styles", "lists", "rows", "custom", "stopped", "settings", "hoops", "padmenu"], help="run one round only")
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
        if args.round in (None, "fade", "styles"):
            good, fadeHash, bases = fade(args, work, display)
            ok &= good
            if good and args.round != "styles":
                ok &= gate(args, work, display, fadeHash)
            if good:
                ok &= styles(args, work, display, fadeHash, bases)
        if args.round in (None, "lists"):
            ok &= lists(args, work, display)
        if args.round in (None, "rows"):
            ok &= rows(args, work, display)
        if args.round in (None, "custom"):
            ok &= custom(args, work, display)
        if args.round in (None, "stopped"):
            ok &= stopped(args, work, display)
        if args.round == "hoops":
            ok &= budget_hoops(args, work, display)
        if args.round in (None, "settings"):
            ok &= budget(args, work, display)
            ok &= budget_hoops(args, work, display)
            ok &= settings(args, work, display)
            ok &= pad_b(args, work, display)
            ok &= pad_b_key_wait(args, work, display)
            ok &= pad_name(args, work, display)
        if args.round in (None, "settings", "padmenu"):
            ok &= pad_menu(args, work, display)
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
