#!/usr/bin/env python3
"""The start screen's menu, and the way back to it from each mode.

1. Every page, SINGLEPLAYER's OPTIONS and its GAME and CHEATS too: the program walks the menu with the start screen's keys
   (G64_LAUNCHER_KEYS). Each page must show, and each page has its level behind it (the log names each background
   once, with its time and size). SETTINGS opens the Esc menu's CONTROLS, GRAPHICS and AUDIO windows, and Esc gives
   the keys back to the bars. The Audio window has no line about the sound while the sound plays.
   With --shots DIR the test takes a picture of each page and window and keeps them in DIR. The first page's picture
   shows the two friends that the test writes in friends.txt. A host then waits with a listed game of 3 players, and
   the pictures show its page with the room code and the players, and another program's JOIN GAME with the game. A
   joiner comes in, and the host's page counts 2 of 3.
2. EXIT on the first page ends the program.
3. Many rounds: a player hosts alone, presses SINGLEPLAYER's NEW GAME and joins a listed game, then leaves each
   (G64_TEST_LEAVE), --rounds times. A second player hosts the listed game each round. Each kind of game must give
   the same hash at frame 300 (G64_TEST_HASH) every round. Solo's first round may differ: the first game writes the
   save file. The program's memory (VmRSS) must not keep growing. The host of the listed game is kept as a friend in
   friends.txt.
4. The level editor: its pages (EDIT LEVEL, EDIT PACK, MY LEVELS) with a saved level in the program's folder, then
   CANVAS, a level from EDIT LEVEL and the save from MY LEVELS. Each starts alone with no input delay and edit mode
   on, and leaves at a frame. The canvas is level 38. With --shots, its pictures show it in edit mode and in play.
   After the canvas, a game hosted alone in the same program is as before: it is no level editor, it starts in the
   LEVEL bar's level with the player's pack, and it gives the same hash at frame 300 as in a program that never
   edited.
5. SINGLEPLAYER's tools: LEVEL SELECT and CHEATS with CHOSIS (the CHOSIS option on), and LOAD PACK with the sample pack. Each plays alone
   with no input delay and leaves at a frame. LOAD PACK on Clones, a pack of a script alone, opens its levels; B goes
   back, and the level picked is where it plays. Basketball, made for one level, plays there at once. LEVEL SELECT and LOAD PACK offer the cheats, all off; CHEATS opens
   the Cheats window and lets the player use it. In NEW GAME's solo, the Esc menu's Game, Cheats (clicked with
   xdotool) opens solo's Cheats window with every cheat off. After LEVEL SELECT, a game hosted alone gives the same
   hash at frame 300 as in a program that played none.
   Solo's NEW GAME shows the console's boot: the logos, the fly-through and the title menu. SINGLEPLAYER's OPTIONS,
   GAME turns on SKIP TITLE, settings.ini keeps it, and NEW GAME then starts at the file select.
   PRACTICE's quick keys and the practice menu (practice). Practice's second pass (practice), in three runs in one
   settings folder: a stall shows on the lag counter, the level's end is a new best with its times and ghost files,
   the next run shows the ghost on the screen with the same game hash, an equal time is no best, Inspect shows the
   actors, and a run with a save and a load ends modified, with practice-times.txt as it was. The trainers' panel
   shows in that run (G64_TEST_TRAINERS).
6. A start that fails (G64_TEST_NO_START) goes back to the menu with the reason, and the next start plays.
7. MODS: a pack's page with its facts. CHECK passes on the sample pack and fails on a pack whose level file is
   broken, and the result shows on the pack's row. DELETE is gray on the sample pack. DELETE asks, then removes a
   download and a save of the Forge from the disk; the chosen pack's deletion sets the choice to NONE. A pack saved
   while the menu is open shows when MODS opens again. The second click of a double click on a pack presses nothing on
   its page. After DELETE the next pack is chosen. PLAY on a pack that is ADDED plays it, and it is ADDED again after. PLAY and EDIT start the pack alone. PLAY on a pack of a
   script alone opens its levels on its start= level, or else on the LEVEL bar's, and plays at the level picked.
8. The mouse, as xdotool moves and clicks it: a move over a bar chooses it and the game's pointer stands at the
   mouse; a key takes the pointer back to the chosen bar. A left click presses a bar, a right click goes back. Clicks
   on the minus and the plus of INPUT DELAY change it, and a click on its middle steps it as the plus does (options.txt
   keeps it). The first page has six rows and shows
   five: the keys and the wheel scroll it, and a click on a bar of the scrolled page presses that bar. The wheel scrolls
   EDIT LEVEL, and a click on a bar of the scrolled list starts that level. A click on the panel at the right does
   nothing.
9. SINGLEPLAYER's STUDIO: weemitt's studio self-test from the bar, the studio's windows and pause in STUDIO, its
   Leave while paused, and NEW GAME after it without any of them (studio).
10. MODS's SWAPS (swaps): the swap packs in the program's folder, by folder name and all on before a list exists. A
   pack whose swap.txt can't be read is gray. USE turns a pack off, MOVE DOWN moves it, and swaps.txt keeps the
   order and what is on. The pictures in use change at once.

    tests/rom/menu.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

It needs the ROM, Xvfb and xdotool, and skips without them. The pictures (--shots) need ImageMagick's import.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import Program, check, window_of, screenshot, LOBBY_PORT, RELAY_PORT  # noqa: E402

# Each key waits 15 of the start screen's frames. "w" is a key that does nothing.
WAIT = ["w"] * 12

# The walk: the keys that reach each page, from the page before, and the page's heading in the log.
WALK = [
    ([], "MAIN"),
    (["a"], "SINGLEPLAYER"),
    # OPTIONS is SINGLEPLAYER's last row: up from the first row that can be chosen goes round to it.
    (["up", "a"], "OPTIONS"),
    # Up from GAME's first row goes round to its last row, below the window at first.
    (["a", "up"], "OPTIONS GAME"),
    (["b", "down", "a"], "OPTIONS CHEATS"),
    (["b", "b", "up", "a"], "ARCHIPELAGO"),
    (["b", "up", "a"], "CUSTOM"),
    # PRACTICE is two rows above CUSTOM: STUDIO, which starts a game, is between them.
    (["b", "up", "up", "a"], "PRACTICE"),
    (["b", "b", "down", "a"], "MULTIPLAYER"),
    (["a"], "HOST GAME"),
    (["b", "down", "a"], "JOIN GAME"),
    (["b", "b", "down", "a"], "LEVEL EDITOR"),
    (["b", "down", "a"], "SETTINGS"),
    (["a"], "APPEARANCE"),
    (["a"], "PLAYER"),
    (["b", "b", "down", "a"], "CAMERA"),
    (["b", "down", "a"], "ONLINE"),
    (["b", "b", "down", "a"], "MODS"),
]


def shoot(pid, display, path):
    wid = window_of(pid, display)
    if not wid or not shutil.which("import"):
        return False
    r = subprocess.run(["import", "-window", wid, path], env=dict(os.environ, DISPLAY=display),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return r.returncode == 0 and os.path.exists(path)


def read_strip(pid, display, work):
    """The timing strip in a picture of the window, read with tools/stripdecode.py: (the values, the error)."""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
    import stripdecode  # noqa: E402
    path = os.path.join(work, "strip.pgm")
    if not shoot(pid, display, path):
        return None, "no picture"
    with open(path, "rb") as f:
        raw = f.read()
    fields, at = [], 0
    while len(fields) < 4:
        m = re.compile(rb"\s*(#[^\n]*\n\s*)*(\S+)").match(raw, at)
        fields.append(m.group(2))
        at = m.end()
    w, h, top = int(fields[1]), int(fields[2]), int(fields[3])
    if fields[0] != b"P5":
        return None, "not a gray picture"
    # A picture of 16 bits a pixel keeps the high byte of each.
    pic = raw[at + 1:at + 1 + w * h] if top < 256 else raw[at + 1:at + 1 + 2 * w * h:2]
    # The picture fills the window at 4:3, with bars on two sides when the window is wider or taller.
    scale = min(w / 320.0, h / 240.0)
    x0 = (w - 320 * scale) / 2 + stripdecode.STRIP_X * scale
    y0 = (h - 240 * scale) / 2 + stripdecode.STRIP_Y * scale
    data, error, _ = stripdecode.read_band(stripdecode.picture_reader(pic, w, x0, y0, stripdecode.BLOCK_W * scale,
                                                                     scale))
    return data, error


def snap(shots, pid, display, name, wait):
    """With --shots, a picture of the program's window once it has had time to draw (wait, in seconds). Without
    --shots, nothing. Returns whether a picture was written."""
    if not shots:
        return False
    time.sleep(wait)
    return shoot(pid, display, os.path.join(shots, name + ".png"))


def pref_dir(home):
    return os.path.join(home, "g64coopdx", "Glover")


def chosis_on(work, name):
    """SINGLEPLAYER's CHOSIS option on in the program's settings.ini: an empty file 2 is CHOSIS."""
    os.makedirs(pref_dir(os.path.join(work, name)), exist_ok=True)
    with open(os.path.join(pref_dir(os.path.join(work, name)), "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_chosis=1\n")


def walk(args, work, display, shots):
    """Every page, and with --shots a picture of each."""
    ok = True
    # The first page waits longer: the title's opening comes first. Each page then shows for 3 seconds with --shots,
    # or else for 1: its level is built in well under a second, the first time the page draws. The keys count the
    # start screen's frames, which come slower than 60 a second on a busy machine under Xvfb: each page's wait is long.
    keys = ["w"] * 40
    for k, _ in WALK:
        keys += k + (WAIT if shots else ["w"] * 4)
    os.makedirs(pref_dir(os.path.join(work, "walk")), exist_ok=True)
    with open(os.path.join(pref_dir(os.path.join(work, "walk")), "friends.txt"), "w") as f:
        f.write("BEE\nBUDDY\n")
    one = Program(args, work, "walk", display, {"G64_LAUNCHER_KEYS": ",".join(keys), "WEEMITT_WINDOW_SIZE": "960x720"},
                  ["--pack", "packs/garib-island", "--name", "WALKER"])
    try:
        for _, page in WALK:
            m = one.wait_for(r"start screen page: %s\n" % re.escape(page), 180)
            ok &= check(m is not None, "the menu shows %s" % page)
            if m is None:
                break
            if shots and shutil.which("import"):
                name = page.lower().replace(" ", "-")
                ok &= check(snap(shots, one.proc.pid, display, "menu-" + name, 6.0 if page == "MAIN" else 1.0),
                            "a picture of %s" % page)
        # SINGLEPLAYER keeps the plain game, PRACTICE, STUDIO, ARCHIPELAGO and OPTIONS. PRACTICE holds the one-player
        # tools.
        text = one.text()
        # OPTIONS GAME's rows: an arrow below at first, and an arrow above once its last row shows. The arrows' line
        # comes just before the page's.
        a = text.find("start screen scroll: up 0 down 1\nstart screen page: OPTIONS GAME\n")
        b = text.find("start screen page: OPTIONS\n", a) if a >= 0 else -1
        ok &= check(a >= 0 and 0 <= text.find("start screen scroll: up 1 down 0\n", a, b) < b,
                    "OPTIONS GAME shows the arrow below, then the arrow above at its last row")
        # Its seventh row, OPTIONS, is below the window at first, as the first page's EXIT is: the arrow below shows.
        # The walk's way up to OPTIONS shows it.
        ok &= check(re.search(r"start screen scroll: up 0 down 1\nstart screen page: SINGLEPLAYER\nstart screen rows: "
                              r"CONTINUE, NEW GAME, PRACTICE, STUDIO, CUSTOM\n", text) is not None,
                    "SINGLEPLAYER has CONTINUE, NEW GAME, PRACTICE, STUDIO and CUSTOM, and ARCHIPELAGO and OPTIONS below "
                    "them")
        ok &= check(re.search(r"start screen page: PRACTICE\nstart screen rows: LEVEL SELECT, CHEATS, LOAD PACK\n",
                              text) is not None,
                    "PRACTICE has LEVEL SELECT, CHEATS and LOAD PACK")
        # OPTIONS leads to GAME and CHEATS: how solo plays, then the cheats it holds on.
        ok &= check(re.search(r"start screen page: OPTIONS\nstart screen rows: GAME, CHEATS\n", text) is not None and
                    re.search(r"start screen page: OPTIONS GAME\nstart screen rows: SKIP TITLE, EASY BALL, "
                              r"BALLWORLD, CAMERA FOLLOW, CHOSIS\n", text) is not None and
                    re.search(r"start screen page: OPTIONS CHEATS\nstart screen rows: PAUSE CHEAT LIST, INFINITE "
                              r"LIVES, INFINITE HEALTH, UNLOCK ALL LEVELS, LEVEL SELECT CHEAT\n", text) is not None,
                    "SINGLEPLAYER's OPTIONS has GAME and CHEATS, each with its own settings")
        # ARCHIPELAGO: SERVER, SLOT and PASSWORD each have a bar of their own, then CONNECT.
        ok &= check(re.search(r"start screen page: ARCHIPELAGO\nstart screen rows: SERVER, SLOT, PASSWORD, "
                              r"CONNECT(ING)?, ", text) is not None,
                    "ARCHIPELAGO has a bar each for SERVER, SLOT and PASSWORD, then CONNECT")
        # The last page's level is built after its heading shows.
        end = time.time() + 30
        while True:
            built = re.findall(r"background, level (\d+): (\d+) ms, (\d+) KB", one.text())
            if len(built) >= 6 or time.time() > end or one.proc.poll() is not None:
                break
            time.sleep(0.5)
        ok &= check(len(built) == 6 and len(set(b[0] for b in built)) == 6,
                    "six pages have six levels behind them, each built once")
        for level, ms, kb in built:
            print("  level %s: %s ms, %s KB" % (level, ms, kb))
    finally:
        one.stop()
    return ok


STYLES = ["GLOVER", "LIST", "BANDS", "TILES", "WHEEL"]
# HOST GAME has nine rows with no pack: the rows that each style shows at once.
STYLE_ROWS = [5, 9, 8, 9, 9]
# The middle of the first page's fourth row in the 320x240 picture. The first page shows a glove, so TILES draws it
# as LIST does. In WHEEL the fourth row is three below the chosen one.
STYLE_FOURTH = [None, (80, 89), (60, 123), (80, 89), (100, 192)]


def styles(args, work, display, shots):
    """The menu's styles. SETTINGS's APPEARANCE has PLAYER, MENU STYLE, PAUSE MENU and CHRISTMAS; right on MENU STYLE
    sets LIST and settings.ini keeps it. Then each style from settings.ini: HOST GAME shows the style's number of rows, and in
    TILES the grid's right goes to the tile beside."""
    ok = True
    wait = ["w"] * 4
    keys = ["w"] * 40 + ["down", "down", "down", "a"] + wait + ["a"] + wait + ["down", "right"] + wait + ["b", "b"]
    one = Program(args, work, "styles", display, {"G64_LAUNCHER_KEYS": ",".join(keys)}, [])
    try:
        ok &= check(one.wait_for(r"start screen page: APPEARANCE\n"
                                 r"start screen rows: PLAYER, MENU STYLE, PAUSE MENU, CHRISTMAS\n",
                                 180) is not None, "APPEARANCE has PLAYER, MENU STYLE, PAUSE MENU and CHRISTMAS")
        # In LIST the first page shows its sixth row, EXIT, with the others.
        ok &= check(one.wait_for(r"start screen rows: SINGLEPLAYER, MULTIPLAYER, LEVEL EDITOR, SETTINGS, MODS, EXIT\n",
                                 60) is not None, "right on MENU STYLE sets LIST: the first page shows all six rows")
        with open(os.path.join(pref_dir(one.home), "settings.ini")) as f:
            ok &= check(re.search(r"^menu_style=1$", f.read(), re.M) is not None, "settings.ini has menu_style=1")
    finally:
        one.stop()
    for style in range(1, len(STYLES)):
        name = "style%d" % style
        os.makedirs(pref_dir(os.path.join(work, name)), exist_ok=True)
        with open(os.path.join(pref_dir(os.path.join(work, name)), "settings.ini"), "w") as f:
            f.write("[appearance]\nmenu_style=%d\n" % style)
        os.makedirs(pref_dir(os.path.join(work, name + "-mouse")), exist_ok=True)
        shutil.copy(os.path.join(pref_dir(os.path.join(work, name)), "settings.ini"),
                    pref_dir(os.path.join(work, name + "-mouse")))
        long = WAIT if shots else wait
        keys = ["w"] * 40 + ["down", "a"] + wait + ["a", "down", "down"] + long + ["b", "b"] + wait
        # SETTINGS: in TILES its six rows are tiles, and right twice from APPEARANCE is ONLINE. In the others down
        # twice is.
        keys += ["down", "down", "a"] + long + (["right", "right", "a"] if STYLES[style] == "TILES"
                                                   else ["down", "down", "a"])
        one = Program(args, work, name, display, {"G64_LAUNCHER_KEYS": ",".join(keys), "WEEMITT_WINDOW_SIZE": "960x720"},
                      [])
        try:
            m = one.wait_for(r"start screen page: HOST GAME\nstart screen rows: (.*)\n", 180)
            rows = len(m.group(1).split(", ")) if m else 0
            ok &= check(rows == STYLE_ROWS[style], "%s shows %d rows of HOST GAME (%d)"
                        % (STYLES[style], STYLE_ROWS[style], rows))
            if m and shots:
                ok &= check(snap(shots, one.proc.pid, display, "menu-style-%s-host" % STYLES[style].lower(), 2.0),
                            "a picture of HOST GAME in %s" % STYLES[style])
            m = one.wait_for(r"start screen page: SETTINGS\n", 120)
            ok &= check(m is not None, "%s shows SETTINGS" % STYLES[style])
            if m and shots:
                ok &= check(snap(shots, one.proc.pid, display, "menu-style-%s-settings" % STYLES[style].lower(), 2.0),
                            "a picture of SETTINGS in %s" % STYLES[style])
            ok &= check(one.wait_for(r"start screen page: ONLINE\n", 120) is not None,
                        "%s: ONLINE opens from SETTINGS's third row" % STYLES[style])
        finally:
            one.stop()
        # The mouse: a click on the first page's fourth row, SETTINGS, at its place in the style.
        one = Program(args, work, name + "-mouse", display, {"WEEMITT_WINDOW_SIZE": "960x720"}, [])
        try:
            ok &= check(one.wait_for(r"start screen page: MAIN\n", 60) is not None, "%s: the menu shows" % STYLES[style])
            time.sleep(6)
            x, y = STYLE_FOURTH[style]
            move_to(display, one.proc.pid, x * 3, y * 3)
            xmouse(display, one.proc.pid, "click", "1")
            ok &= check(one.wait_for(r"start screen page: SETTINGS\n", 30) is not None,
                        "%s: a click on the fourth row opens SETTINGS" % STYLES[style])
        finally:
            one.stop()
    return ok


def xkey(display, pid, *keys):
    env = dict(os.environ, DISPLAY=display)
    wid = window_of(pid, display)
    if wid:
        subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
        time.sleep(0.3)
    for k in keys:
        subprocess.run(["xdotool", "key", k], env=env)
        time.sleep(0.4)


def windows(args, work, display, shots):
    """SETTINGS' CONTROLS, GRAPHICS and AUDIO open the Esc menu's windows. The arrows and Enter work in them. Esc
    closes each, and so does the X of the window, and the bars take the keys again."""
    ok = True
    one = Program(args, work, "windows", display, {"G64_LAUNCHER_KEYS": "down,down,down,a,down,down,down,a",
                                                   "WEEMITT_WINDOW_SIZE": "960x720", "G64_TEST_MENU_LOG": "1"}, [])
    try:
        for i, name in enumerate(("CONTROLS", "GRAPHICS", "AUDIO")):
            if i > 0:
                xkey(display, one.proc.pid, "Escape")
                time.sleep(1)
                xkey(display, one.proc.pid, "Down", "Return")
            m = one.wait_for(r"start screen window: %s\n" % name, 40)
            ok &= check(m is not None, "SETTINGS, %s opens its window%s" % (name, "" if i == 0 else
                                                                            ", after Esc closed the one before"))
            if m is None:
                break
            snap(shots, one.proc.pid, display, "menu-window-" + name.lower(), 1.5)
            if i == 0:
                xkey(display, one.proc.pid, "Down", "Down", "Return")
                ok &= check(one.wait_for(r"menu test: waiting for a key", 10) is not None,
                            "the arrows and Enter press a button of the Controls window")
                xkey(display, one.proc.pid, "Escape")
        # The program plays sound from its sound library: the Audio window has no line about the sound.
        m = one.wait_for(r"menu test: the Audio window says: (.*)\n", 20)
        ok &= check(m is not None and m.group(1) == "-" and "g64coopdx: sound from" in one.text(),
                    "the Audio window says nothing of the sound while the sound plays (%s)" % (m and m.group(1)))
        # The Audio window opens at 20, 262, and its X is at its top right.
        time.sleep(1)
        closed = one.text().count("menu test: the menu is closed")
        move_to(display, one.proc.pid, 334, 272)
        xmouse(display, one.proc.pid, "click", "1")
        time.sleep(1)
        ok &= check(one.text().count("menu test: the menu is closed") == closed + 1, "a click on its X closes the menu too")
        xkey(display, one.proc.pid, "Escape")
        ok &= check(one.wait_for(r"page: SETTINGS\n(.|\n)*page: MAIN\n", 10) is not None,
                    "the page takes the keys again: Esc goes back")
    finally:
        one.stop()
    # The bar and its windows grow with the game's window.
    big = Program(args, work, "windows-big", display, {"G64_LAUNCHER_KEYS": "down,down,down,a,down,down,down,a",
                                                       "WEEMITT_WINDOW_SIZE": "1920x1080", "G64_TEST_MENU_LOG": "1"}, [])
    try:
        ok &= check(big.wait_for(r"menu test: the windows' scale is 1.5\n", 60) is not None,
                    "in a window of 1920 by 1080 CONTROLS is one and a half times as large")
    finally:
        big.stop()
    # The controller's B (the test key pb) closes a window that a bar opened, and stays on SETTINGS: the next bar
    # opens its own window.
    pad = Program(args, work, "windows-pad", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["down"] * 3 + ["a"] + ["down"] * 3 + ["a"] + ["w"] * 6 + ["pb"] +
                                                 ["w"] * 6 + ["down", "a"]),
                   "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(pad.wait_for(r"start screen window: CONTROLS\n", 40) is not None, "CONTROLS opens its window")
        ok &= check(pad.wait_for(r"start screen window: closed by the controller\n", 60) is not None, "the controller's B closes it")
        ok &= check(pad.wait_for(r"start screen window: GRAPHICS\n", 60) is not None,
                    "the bars take the controller again, on the same page")
    finally:
        pad.stop()
    return ok


def hosting(args, work, display, shots):
    """With --shots: a host waits for 3 players in a listed game with a long title, and a picture shows its page with
    the room code and the players. Another program opens JOIN GAME, and a picture shows the game in the list. A joiner
    comes in: the host counts 2 of 3."""
    ok = True
    title = "A VERY LONG TITLE FOR THE LIST!!"
    # The windows don't overlap: a picture of a window shows what is on the screen there.
    host = Program(args, work, "hosting", display, {"G64_LAUNCHER_AUTO": "host", "WEEMITT_WINDOW_SIZE": "960x720",
                                                    "SDL_VIDEO_WINDOW_POS": "0,0"},
                   ["--players", "3", "--public", title, "--name", "HOSTY"])
    lister = joiner = None
    try:
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        ok &= check(m is not None, "the host gets a room")
        if m is None:
            return ok
        snap(shots, host.proc.pid, display, "menu-hosting", 8)
        lister = Program(args, work, "lister", display, {"G64_LAUNCHER_KEYS": "down,a,down,a",
                                                         "WEEMITT_WINDOW_SIZE": "960x720",
                                                         "SDL_VIDEO_WINDOW_POS": "960,0"}, ["--name", "LISTER"])
        ok &= check(lister.wait_for(r"start screen page: JOIN GAME\n", 60) is not None, "the lister opens JOIN GAME")
        snap(shots, lister.proc.pid, display, "menu-join-list", 8)
        joiner = Program(args, work, "joiner", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                         "SDL_VIDEO_WINDOW_POS": "0,740"},
                         ["--name", "BUDDY"])
        # Under Xvfb the host's window draws black once a second program shows a window over it: the old start
        # screen does the same. The count is read from the log.
        ok &= check(host.wait_for(r"start screen note: 2 of 3 players are in", 60) is not None,
                    "the host's page counts 2 of 3")
    finally:
        for p in (joiner, lister, host):
            if p:
                p.stop()
    return ok


def exit_bar(args, work, display):
    """EXIT, the first page's last bar, ends the program."""
    one = Program(args, work, "exit", display, {"G64_LAUNCHER_KEYS": ",".join(["down"] * 5 + ["a"])}, [])
    try:
        code = one.proc.wait(60)
    except subprocess.TimeoutExpired:
        code = None
    one.stop()
    return check(code == 0, "EXIT ends the program")


def rss(pid):
    try:
        with open("/proc/%d/status" % pid) as f:
            for line in f:
                if line.startswith("VmRSS"):
                    return int(line.split()[1])
    except OSError:
        pass
    return None


def rounds(args, work, display):
    """Host alone, SINGLEPLAYER's NEW GAME, join a listed game; each left; --rounds times."""
    ok = True
    n = args.rounds
    env = {"G64_TEST_HASH": "300", "G64_TEST_LEAVE": "420"}
    host = Program(args, work, "rounds-host", display, dict(env, G64_LAUNCHER_ROUNDS="host2", G64_TEST_LEAVE="700"),
                   ["--public", "ROUNDS", "--name", "BEE"])
    one = Program(args, work, "rounds", display, dict(env, G64_LAUNCHER_ROUNDS="alone,solo,list"), ["--name", "AYE"])
    mem = []
    try:
        seen = 0
        end = time.time() + 150 * n
        while time.time() < end:
            back = one.text().count("back to the start screen")
            if back > seen:
                seen = back
                mem.append(rss(one.proc.pid))
            if back >= 3 * n or one.proc.poll() is not None:
                break
            time.sleep(0.5)
        ok &= check(seen >= 3 * n, "%d rounds of host, solo and join, each back to the menu (%d)" % (n, seen))
        friends = os.path.join(pref_dir(one.home), "friends.txt")
        text = open(friends).read() if os.path.exists(friends) else ""
        ok &= check("BEE" in text.split("\n"), "the host of the listed game is kept as a friend")
        hashes = re.findall(r"test hash: (host|join|solo) frame \d+: ([0-9a-f]+)", one.text())
        for kind in ("host", "join", "solo"):
            got = [h for k, h in hashes if k == kind]
            if kind == "solo":
                got = got[1:]
            ok &= check(len(got) >= (n - 1 if kind == "solo" else n) and len(set(got)) == 1,
                        "every %s game gives the same hash (%s)" % (kind, ", ".join(sorted(set(got)))))
        # Memory, from the second round on: the first round builds what stays (the menu's levels, the sound). A
        # reading falls at any moment of a game's end, so the readings go up and down: the lowest reading of the last
        # third and the highest of all must stay near those of the first third.
        later = [m for m in mem[3:] if m]
        if len(later) >= 6:
            print("  VmRSS after each game, KB: %s" % " ".join(str(m) for m in mem))
            third = len(later) // 3
            first, last = later[:third], later[-third:]
            ok &= check(min(last) <= min(first) + 32 * 1024 and max(later) <= max(first) + 64 * 1024,
                        "the memory doesn't keep growing (lowest %d KB, then %d KB; highest %d KB, then %d KB)" %
                        (min(first), min(last), max(first), max(later)))
    finally:
        one.stop()
        host.stop()
    return ok


# The level editor's pages from the first page, as keys.
EDITOR = ["down", "down", "a"]


def editor_program(args, work, name, display, keys, leave, size="640x480"):
    """A program with a saved level of the Forge (a forge- folder in its packs) that presses keys on the start
    screen."""
    home = os.path.join(work, name)
    saved = os.path.join(pref_dir(home), "packs", "forge-mine")
    shutil.copytree("packs/garib-island", saved)
    with open(os.path.join(saved, "pack.txt"), "w") as f:
        f.write("format=1\nname=MINE\nlevel=10\n")
    return Program(args, work, name, display, {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys),
                                               "G64_TEST_LEAVE": str(leave), "WEEMITT_WINDOW_SIZE": size}, [])


def editor(args, work, display, shots):
    """The level editor's bars: each page, then the canvas, a level and a saved level, each alone in edit mode."""
    ok = True
    # The pages, then B back to LEVEL EDITOR and up to CANVAS.
    keys = EDITOR + WAIT + ["down", "a"] + WAIT + ["b", "down", "a"] + WAIT + ["b", "down", "a"] + WAIT + \
        ["b", "up", "up", "up"] + WAIT + ["a"]
    one = editor_program(args, work, "editor", display, keys, 400, "960x720")
    try:
        for page in ("LEVEL EDITOR", "EDIT LEVEL", "EDIT PACK", "MY LEVELS"):
            m = one.wait_for(r"start screen page: %s\n" % re.escape(page), 90)
            ok &= check(m is not None, "the menu shows %s" % page)
            if m is None:
                return ok
            snap(shots, one.proc.pid, display, "editor-" + page.lower().replace(" ", "-"), 1.5)
        m = one.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+), level editor", 90)
        ok &= check(m is not None and m.group(1) == "38" and m.group(2) == "0",
                    "CANVAS starts the level editor in level 38 with no input delay")
        ok &= check(one.wait_for(r"the canvas: level 38 without its boss", 10) is not None, "the canvas is made")
        ok &= check(one.wait_for(r"forge: parked", 30) is not None, "edit mode is on at the start")
        if shots:
            snap(shots, one.proc.pid, display, "editor-canvas-edit", 4)
            # Tab goes back to play: the glove comes back.
            xkey(display, one.proc.pid, "Tab")
            snap(shots, one.proc.pid, display, "editor-canvas-play", 5)
        ok &= check(one.wait_for(r"back to the start screen", 120) is not None, "the canvas goes back to the menu")
    finally:
        one.stop()
    # A level from EDIT LEVEL: the fifteenth row. The list scrolls, starts at the Crystal cave (level 8) and has the
    # hubs last: the row is Pirates 3 (level 22). Edit mode starts there once its opening has run.
    two = editor_program(args, work, "editlevel", display, EDITOR + ["down", "a"] + WAIT + ["down"] * 14 + ["a"], 600)
    try:
        m = two.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+), level editor", 150)
        ok &= check(m is not None and m.group(1) == "22" and m.group(2) == "0",
                    "EDIT LEVEL's fifteenth row starts Pirates 3 (22) (%s)" %
                    (m and m.group(1)))
        ok &= check(two.wait_for(r"forge: parked", 30) is not None, "edit mode is on in the level")
        ok &= check(two.wait_for(r"back to the start screen", 120) is not None, "the level goes back to the menu")
    finally:
        two.stop()
    # The canvas, then a game hosted alone, against a game hosted alone in a program that never edited. Both have a
    # pack: the canvas puts it away, and it must come back.
    env = {"G64_TEST_HASH": "300", "G64_TEST_LEAVE": "420"}
    pack = ["--pack", "packs/garib-island"]
    after = Program(args, work, "after-canvas", display, dict(env, G64_LAUNCHER_ROUNDS="canvas,alone"), pack)
    fresh = Program(args, work, "fresh-host", display, dict(env, G64_LAUNCHER_ROUNDS="alone"), pack)
    try:
        m = after.wait_for(r"back to the start screen(.|\n)*back to the start screen", 240)
        ok &= check(m is not None, "the canvas, then a game hosted alone, each back to the menu")
        f = fresh.wait_for(r"test hash: host frame 300: ([0-9a-f]+)", 240)
        starts = re.findall(r"player 1 of \d+, level (\d+), deadline \d+, input delay \d+(, level editor)?",
                            after.text())
        hashes = re.findall(r"test hash: host frame 300: ([0-9a-f]+)", after.text())
        ok &= check(len(starts) >= 2 and starts[0] == ("38", ", level editor") and starts[1] == ("0", ""),
                    "after the canvas, the hosted game is no level editor and starts in the hub (%s)" % starts[:2])
        ok &= check(len(hashes) >= 2 and f is not None and hashes[1] == f.group(1),
                    "the hosted game after the canvas gives the hash of a program that never edited (%s, %s)" %
                    (hashes[1:2], f.group(1) if f else None))
        text = after.text()
        canvas_at = text.find("level editor")
        ok &= check(canvas_at >= 0 and
                    text.find('level pack "Garib Island" can download it from this host', canvas_at) > canvas_at,
                    "the player's pack comes back after the canvas: the hosted game offers it")
    finally:
        after.stop()
        fresh.stop()
    # EDIT LEVEL with a pack of Atlantis 1 chosen: the game's own Atlantis 1 is edited, not the pack. The pack comes
    # back for a game hosted after it.
    pick = Program(args, work, "editlevel-pack", display,
                   {"G64_LAUNCHER_ROUNDS": "editlevel,alone", "G64_TEST_LEAVE": "300"}, pack)
    try:
        m = pick.wait_for(r"back to the start screen(.|\n)*back to the start screen", 240)
        ok &= check(m is not None, "EDIT LEVEL with a pack, then a game hosted alone, each back to the menu")
        log = pick.log()
        start = log.find("level 10, deadline")
        ok &= check(start >= 0 and "level editor" in log[start:start + 80] and
                    'takes the place of level 10' not in log[:start],
                    "EDIT LEVEL edits the game's Atlantis 1, not the chosen pack")
        ok &= check('takes the place of level 10' in log[start:], "the pack comes back for the hosted game")
    finally:
        pick.stop()
    # The saved level from MY LEVELS.
    three = editor_program(args, work, "mylevels", display, EDITOR + ["down", "down", "down", "a"] + WAIT + ["a"], 600)
    try:
        m = three.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+), level editor", 120)
        ok &= check(m is not None and m.group(1) == "10", "MY LEVELS starts the saved level in its level")
        ok &= check(three.wait_for(r"back to the start screen", 120) is not None, "the saved level goes back")
    finally:
        three.stop()
    return ok


# SINGLEPLAYER's pages from the first page, as keys. With no file played yet, CONTINUE is gray and NEW GAME is
# picked; on SAVE FILE the first file is empty, and CHOSIS (file 2, with the CHOSIS option on) is picked.
SINGLE = ["a"] + WAIT
# PRACTICE, the row below NEW GAME, from SINGLEPLAYER; its first row is LEVEL SELECT.
PRACTICE = SINGLE + ["down", "a"] + WAIT
# STUDIO, the row below PRACTICE: it starts the game at once.
STUDIO = SINGLE + ["down", "down", "a"]


def single(args, work, display, shots):
    """PRACTICE's LEVEL SELECT, CHEATS and LOAD PACK: each plays alone with no input delay and leaves at a frame.
    LEVEL SELECT and LOAD PACK offer the cheats, all off; CHEATS opens the Cheats window, and the host may use it.
    Solo's Game, Cheats opens solo's Cheats window. Then a game hosted alone after LEVEL SELECT gives the hash of a
    program that never played one."""
    ok = True
    # LEVEL SELECT, CHOSIS, the eleventh row: Atlantis 1 (level 10).
    keys = PRACTICE + ["a"] + WAIT + ["a"] + WAIT + ["down"] * 10 + WAIT + ["a"]
    chosis_on(work, "levelselect")
    one = Program(args, work, "levelselect", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                   "G64_TEST_CHEATS": "1000000", "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        for page in ("SINGLEPLAYER", "PRACTICE", "SAVE FILE", "LEVEL SELECT"):
            m = one.wait_for(r"start screen page: %s\n" % re.escape(page), 90)
            ok &= check(m is not None, "the menu shows %s" % page)
            if m is None:
                return ok
            snap(shots, one.proc.pid, display, "single-" + page.lower().replace(" ", "-"),
                 2.5 if page == "LEVEL SELECT" else 1.5)
        m = one.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 90)
        ok &= check(m is not None and m.group(1) == "10" and m.group(2) == "0" and
                    m.group(3).strip() == ", singleplayer: level select, save file 2",
                    "LEVEL SELECT starts CHOSIS alone at Atlantis 1 with no input delay (%s)" % (m and m.group(0)))
        ok &= check(m is not None and "level editor" not in m.group(0), "it is no level editor")
        snap(shots, one.proc.pid, display, "single-level-select-game", 6)
        c = one.wait_for(r"cheats: on ([0-9a-f]+) held [0-9a-f]+ everyone \d allowed (\d)", 30, "log")
        ok &= check(c is not None and c.group(2) == "1", "LEVEL SELECT offers the cheats")
        ok &= check(c is not None and int(c.group(1), 16) == 0, "LEVEL SELECT starts with every cheat off")
        ok &= check(one.wait_for(r"back to the start screen", 120) is not None, "LEVEL SELECT goes back to the menu")
    finally:
        one.stop()
    # CHEATS, CHOSIS, the first row: the hub.
    keys = PRACTICE + ["down", "a"] + WAIT + ["a"] + WAIT + ["a"]
    chosis_on(work, "cheats")
    two = Program(args, work, "cheats", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                   "G64_TEST_CHEATS": "1000000", "G64_TEST_MENU_LOG": "1", "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(two.wait_for(r"start screen page: CHEATS\n", 300) is not None, "CHEATS' level page is headed CHEATS")
        m = two.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 90)
        ok &= check(m is not None and m.group(1) == "0" and m.group(2) == "0" and
                    m.group(3).strip() == ", singleplayer: cheats, save file 2",
                    "CHEATS starts CHOSIS alone in the hub (%s)" % (m and m.group(0)))
        ok &= check(two.wait_for(r"menu test: the menu is open", 30, "log") is not None or
                    two.wait_for(r"menu test: the menu is open", 5) is not None, "CHEATS opens the menu at the start")
        c = two.wait_for(r"cheats: on [0-9a-f]+ held [0-9a-f]+ everyone \d allowed (\d)", 30, "log")
        ok &= check(c is not None and c.group(1) == "1", "CHEATS lets the player use cheats")
        snap(shots, two.proc.pid, display, "single-cheats-game", 4)
        ok &= check(two.wait_for(r"back to the start screen", 120) is not None, "CHEATS goes back to the menu")
    finally:
        two.stop()
    # NEW GAME (solo): the Esc menu's Game, Cheats opens solo's Cheats window, with every cheat off.
    keys = SINGLE + ["a"]
    five = Program(args, work, "solocheats", display,
                   {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "6000",
                    "G64_TEST_MENU_LOG": "1", "G64_TEST_HASH": "300", "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(five.wait_for(r"test hash: solo frame", 120) is not None, "NEW GAME starts solo")
        time.sleep(1)
        xkey(display, five.proc.pid, "Escape")
        for what in ("solo's Game menu", "solo's Cheats item"):
            at = five.wait_for(r"menu test: %s at (\d+) (\d+)" % re.escape(what), 30, "log") or \
                five.wait_for(r"menu test: %s at (\d+) (\d+)" % re.escape(what), 5)
            ok &= check(at is not None, "solo's Esc menu shows %s" % what[7:])
            if at is None:
                break
            move_to(display, five.proc.pid, int(at.group(1)), int(at.group(2)))
            time.sleep(0.3)
            xmouse(display, five.proc.pid, "click", "1")
        w = five.wait_for(r"menu test: the Cheats window, cheat bits ([0-9a-f]+), level cheats gray: (\d)", 30, "log") or \
            five.wait_for(r"menu test: the Cheats window, cheat bits ([0-9a-f]+), level cheats gray: (\d)", 5)
        ok &= check(w is not None and int(w.group(1), 16) == 0 and w.group(2) == "0",
                    "solo's Game, Cheats opens the Cheats window, with every cheat off (%s)" % (w and w.group(0)))
        snap(shots, five.proc.pid, display, "solo-cheats", 1)
        ok &= check("back to the start screen" not in five.text(), "solo still plays")
        if w is None:
            print(five.text()[-2500:])
            print(five.log()[-2500:])
    finally:
        five.stop()
    # LOAD PACK: the sample pack, at its level.
    keys = PRACTICE + ["down", "down", "a"] + WAIT + ["a"]
    three = Program(args, work, "loadpack", display,
                    {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                     "G64_TEST_CHEATS": "1000000", "WEEMITT_WINDOW_SIZE": "960x720"}, ["--pack", "packs/garib-island"])
    try:
        m = three.wait_for(r"start screen page: LOAD PACK\n", 90)
        ok &= check(m is not None, "the menu shows LOAD PACK")
        snap(shots, three.proc.pid, display, "single-load-pack", 1.5)
        m = three.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 90)
        ok &= check(m is not None and m.group(1) == "10" and m.group(2) == "0" and
                    m.group(3).strip() == ", singleplayer: level pack",
                    "LOAD PACK plays the pack alone at its level (%s)" % (m and m.group(0)))
        c = three.wait_for(r"cheats: on ([0-9a-f]+) held [0-9a-f]+ everyone \d allowed (\d)", 30, "log")
        ok &= check(c is not None and c.group(2) == "1" and int(c.group(1), 16) == 0,
                    "LOAD PACK offers the cheats, all off")
        snap(shots, three.proc.pid, display, "single-load-pack-game", 5)
        ok &= check(three.wait_for(r"back to the start screen", 120) is not None, "LOAD PACK goes back to the menu")
    finally:
        three.stop()
    # LOAD PACK with Clones, a pack of a script alone: its levels open on its start= level. B goes back to LOAD PACK
    # at Clones, A opens the levels again, and up then A plays Training course (level 9), the row above.
    keys = PRACTICE + ["down", "down", "a"] + WAIT + ["a"] + WAIT + ["b"] + WAIT + ["a"] + WAIT + ["up", "a"]
    four = Program(args, work, "loadscript", display,
                   {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                    "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        m = four.wait_for(r"start screen page: PACK LEVELS\n(.|\n)*start screen page: LOAD PACK\n(.|\n)*"
                          r"start screen page: PACK LEVELS\n", 120)
        ok &= check(m is not None, "LOAD PACK on a pack of a script alone opens its levels, and B goes back")
        m = four.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 90)
        ok &= check(m is not None and m.group(1) == "9" and m.group(3).strip() == ", singleplayer: level pack",
                    "LOAD PACK plays Clones alone at the chosen level (%s)" % (m and m.group(0)))
        ok &= check(four.wait_for(r"back to the start screen", 120) is not None, "it goes back to the menu")
    finally:
        four.stop()
    # LOAD PACK with Non-stop, at its start= level, the super-wayroom: once with the stick held up from frame 100 and
    # once without. The player's input reaches the game: the two hashes at frame 300 differ.
    keys = PRACTICE + ["down", "down", "a"] + WAIT + ["a"] + WAIT + ["a"]
    hashes = {}
    for name, extra in (("nonstop-still", {}), ("nonstop-walk", {"G64_TEST_INPUT": "100-300:0:0:80"})):
        five = Program(args, work, name, display,
                       dict({"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_HASH": "300",
                             "G64_TEST_LEAVE": "360", "WEEMITT_WINDOW_SIZE": "960x720"}, **extra),
                       ["--pack", "packs-extra/non-stop"])
        try:
            m = five.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 120)
            ok &= check(m is not None and m.group(1) == "8" and m.group(3).strip() == ", singleplayer: level pack",
                        "LOAD PACK plays Non-stop alone in the super-wayroom (%s)" % (m and m.group(0)))
            h = five.wait_for(r"test hash: host frame 300: ([0-9a-f]+)", 60)
            hashes[name] = h and h.group(1)
            ok &= check(five.wait_for(r"back to the start screen", 120) is not None, "Non-stop goes back to the menu")
        finally:
            five.stop()
    ok &= check(hashes.get("nonstop-still") and hashes.get("nonstop-walk") and
                hashes["nonstop-still"] != hashes["nonstop-walk"],
                "Non-stop in Single Player takes the player's input (%s)" % hashes)
    # LOAD PACK with Basketball, a mode made for its start= level (about.txt's levels=start): A plays it there at
    # once, with no level list.
    keys = PRACTICE + ["down", "down", "a"] + WAIT + ["a"]
    six = Program(args, work, "basketball", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "200",
                   "WEEMITT_WINDOW_SIZE": "960x720"}, ["--pack", "packs-extra/basketball"])
    try:
        m = six.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 120)
        ok &= check(m is not None and m.group(1) == "38" and "PACK LEVELS" not in six.text(),
                    "LOAD PACK plays Basketball at its level without the level list (%s)" % (m and m.group(0)))
        ok &= check(six.wait_for(r"back to the start screen", 120) is not None, "Basketball goes back to the menu")
    finally:
        six.stop()
    # LEVEL SELECT, then a game hosted alone, against a game hosted alone in a program that played none.
    env = {"G64_TEST_HASH": "300", "G64_TEST_LEAVE": "420"}
    chosis_on(work, "after-single")
    after = Program(args, work, "after-single", display, dict(env, G64_LAUNCHER_ROUNDS="levels,alone"), [])
    fresh = Program(args, work, "fresh-host", display, dict(env, G64_LAUNCHER_ROUNDS="alone"), [])
    try:
        m = after.wait_for(r"back to the start screen(.|\n)*back to the start screen", 240)
        ok &= check(m is not None, "LEVEL SELECT, then a game hosted alone, each back to the menu")
        ok &= check(fresh.wait_for(r"back to the start screen", 240) is not None, "the other program's game ends")
        starts = re.findall(r"player 1 of \d+, level (\d+), deadline \d+, input delay \d+(.*)", after.text())
        ok &= check(len(starts) >= 2 and starts[1][1].strip() == "",
                    "after LEVEL SELECT, the hosted game is no single game (%s)" % starts[:2])
        a = re.findall(r"test hash: host frame 300: ([0-9a-f]+)", after.text())
        b = re.findall(r"test hash: host frame 300: ([0-9a-f]+)", fresh.text())
        ok &= check(len(a) >= 2 and len(b) >= 1 and a[1] == b[0],
                    "the hosted game after LEVEL SELECT gives the hash of a program that played none (%s, %s)" %
                    (a[1:2], b[:1]))
    finally:
        after.stop()
        fresh.stop()
    return ok


def solo_boot(args, work, display, shots):
    """Solo's NEW GAME shows the console's boot. SKIP TITLE, the first row of OPTIONS' GAME page, skips it."""
    ok = True
    one = Program(args, work, "soloboot", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + SINGLE + ["a"]), "G64_TEST_LEAVE": "800"}, [])
    try:
        ok &= check(one.wait_for(r"back to the start screen", 120) is not None, "NEW GAME's solo goes back to the menu")
        text = one.text()
        a = text.find("solo: the game shows the logos")
        b = text.find("solo: the game shows the fly-through", a)
        ok &= check(a >= 0 and b > a, "NEW GAME shows the logos, then the fly-through")
    finally:
        one.stop()
    keys = (SINGLE + ["up", "a"] + WAIT + ["a"] + WAIT + ["a"] + WAIT + ["b"] + WAIT + ["b"] + WAIT +
            ["up"] * 5 + ["a"])
    two = Program(args, work, "soloskip", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                   "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(two.wait_for(r"start screen page: OPTIONS\n", 90) is not None, "SINGLEPLAYER shows OPTIONS")
        snap(shots, two.proc.pid, display, "single-options", 1.0)
        ok &= check(two.wait_for(r"back to the start screen", 120) is not None, "the skipped solo goes back to the menu")
        text = two.text()
        ok &= check("solo: the game shows the file select" in text and "solo: the game shows the logos" not in text,
                    "with SKIP TITLE, NEW GAME starts at the file select")
        path = os.path.join(pref_dir(two.home), "settings.ini")
        kept = open(path).read() if os.path.exists(path) else ""
        ok &= check("solo_skip_boot=1" in kept, "settings.ini keeps SKIP TITLE")
    finally:
        two.stop()
    return ok


def walk_script(path, frames):
    """Input for the self-test: the stick and A, B and Start in turns, so the game changes from frame to frame."""
    with open(path, "w") as f:
        for at in range(0, frames, 40):
            k = at // 40
            buttons = (0x1000, 0x8000, 0, 0x4000)[k % 4] if k % 8 < 4 else 0
            x, y = ((60, 0), (0, 60), (-60, 0), (0, -60))[k % 4]
            f.write("%d:%04x:%d:%d\n" % (at, buttons, x, y))
            f.write("%d:0000:%d:%d\n" % (at + 4, x, y))


def studio(args, work, display, shots):
    """SINGLEPLAYER's STUDIO: weemitt's studio self-test from the bar, its windows and its pause, and solo without
    them.

    1. STUDIO from the bar with WEEMITT_STUDIO_SELFTEST: the game runs 1500 frames from power-on with an input script,
       then the program's end checks the recorded timeline. It must exit with 0 failures. Solo's save file stays as
       it was.
    2. STUDIO (G64_LAUNCHER_ROUNDS) opens the Esc menu with every studio window asked for (G64_TEST_STUDIO_WINDOWS):
       the bar, Start a level, States, Points and search and Input draw, and the Esc bar has Studio. All four C
       buttons (I, J, K, L) pause the timeline. The Esc menu's Game, Leave goes back to the start screen while paused.
    3. NEW GAME after it: the same windows asked for draw none, the Esc bar has no Studio, the C buttons pause
       nothing, and the game runs on to a hash and a leave."""
    ok = True
    frames = 1500
    script = os.path.join(work, "studio-input.txt")
    walk_script(script, frames)
    # A solo save of the player's own: STUDIO keeps its save in memory and never writes this file.
    folder = os.path.join(work, "studio-selftest", "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    save = os.path.join(folder, "eeprom-solo.bin")
    mine = bytes((i * 7 + 3) & 0xff for i in range(512))
    with open(save, "wb") as f:
        f.write(mine)
    one = Program(args, work, "studio-selftest", display,
                  {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + STUDIO), "WEEMITT_STUDIO_SELFTEST": "1",
                   "WEEMITT_QUIT_FRAMES": str(frames), "WEEMITT_INPUT_SCRIPT": script}, [])
    try:
        try:
            code = one.proc.wait(400)
        except subprocess.TimeoutExpired:
            code = None
        text = one.text()
        m = re.search(r"studio selftest: (\d+) frames recorded, (\d+) saved states \(every \d+ frames\), (\d+) jumps "
                      r"checked, (\d+) failures", text)
        ok &= check("STUDIO starts at power-on" in text, "the STUDIO bar starts the game at power-on")
        ok &= check(m is not None and int(m.group(1)) >= frames - 10 and int(m.group(3)) > 300 and m.group(4) == "0"
                    and code == 0,
                    "weemitt's studio self-test passes from STUDIO (%s, exit %s)" % (m and m.group(0), code))
        if m is None:
            print(text[-2500:])
    finally:
        one.stop()
    with open(save, "rb") as f:
        ok &= check(f.read() == mine and not os.path.exists(save + ".bak"), "STUDIO leaves solo's save file as it was")

    two = Program(args, work, "studio", display,
                  {"G64_LAUNCHER_ROUNDS": "studio,solo", "G64_TEST_MENU_LOG": "1", "G64_TEST_STUDIO_WINDOWS": "400",
                   "G64_TEST_HASH": "300", "G64_TEST_LEAVE": "700", "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    env = dict(os.environ, DISPLAY=display)

    def c_buttons():
        """All four C buttons together: I, J, K and L held, then let go."""
        wid = window_of(two.proc.pid, display)
        if wid:
            subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.3)
        for k in ("i", "j", "k", "l"):
            subprocess.run(["xdotool", "keydown", k], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.4)
        for k in ("i", "j", "k", "l"):
            subprocess.run(["xdotool", "keyup", k], env=env, stderr=subprocess.DEVNULL)
        time.sleep(1.0)

    def said(pattern, seconds):
        return two.wait_for(pattern, seconds) or two.wait_for(pattern, 3, "log")

    try:
        parts = r"menu test: the studio's parts: bar (\d), Start a level (\d), States (\d), Points and search (\d), " \
                r"Input (\d)"
        ok &= check(said(r"STUDIO starts at power-on", 120) is not None, "STUDIO starts")
        m = said(parts, 60)
        ok &= check(m is not None and m.groups() == ("1",) * 5,
                    "STUDIO's Esc menu draws the studio bar, Start a level, States, Points and search and Input (%s)"
                    % (m and m.group(0)))
        ok &= check(said(r"menu test: the Esc bar has Studio: yes", 10) is not None, "STUDIO's Esc bar has Studio")
        snap(shots, two.proc.pid, display, "studio-windows", 1.0)
        xkey(display, two.proc.pid, "Escape")
        time.sleep(1)
        c_buttons()
        ok &= check(said(r"studio: paused at frame", 20) is not None, "all four C buttons pause STUDIO's timeline")
        snap(shots, two.proc.pid, display, "studio-paused", 1.0)
        # Leave while paused: the next game must not find the pause.
        xkey(display, two.proc.pid, "Escape")
        for what in ("solo's Game menu", "solo's Leave item", "solo's Yes item"):
            at = said(r"menu test: %s at (\d+) (\d+)" % re.escape(what), 20)
            ok &= check(at is not None, "STUDIO's Esc menu shows %s" % what[7:])
            if at is None:
                break
            move_to(display, two.proc.pid, int(at.group(1)), int(at.group(2)))
            time.sleep(0.3)
            xmouse(display, two.proc.pid, "click", "1")
            time.sleep(0.5)
        ok &= check(said(r"STUDIO ends", 30) is not None and said(r"back to the start screen", 30) is not None,
                    "Game, Leave ends STUDIO and goes back to the start screen")
        # NEW GAME: solo.
        ok &= check(said(r"test hash: solo frame", 120) is not None, "NEW GAME's solo runs after STUDIO")
        text = two.text()
        start = text.rfind("STUDIO ends")
        end = time.time() + 60
        m = None
        while time.time() < end and m is None:
            m = re.search(parts, two.text()[start:])
            time.sleep(0.5)
        ok &= check(m is not None and m.groups() == ("0",) * 5,
                    "solo's Esc menu draws none of the studio's parts (%s)" % (m and m.group(0)))
        ok &= check(re.search(r"menu test: the Esc bar has Studio: no", two.text()[start:]) is not None,
                    "solo's Esc bar has no Studio")
        snap(shots, two.proc.pid, display, "solo-no-studio", 1.0)
        xkey(display, two.proc.pid, "Escape")
        time.sleep(1)
        c_buttons()
        ok &= check(two.wait_for(r"back to the start screen(.|\n)*back to the start screen", 120) is not None,
                    "solo runs on to its leave")
        ok &= check("studio: paused" not in two.text()[start:], "the C buttons pause nothing in solo")
        if not ok:
            print(two.text()[-3000:])
    finally:
        two.stop()
    return ok


def practice(args, work, display, shots):
    """PRACTICE's quick keys and menu in the window, from the keyboard's stick (W A S D), D-pad (T G F H) and C
    buttons (I K J L): LEVEL SELECT at Atlantis 1 (G64_LAUNCHER_ROUNDS) saves, hides the HUD, holds the game with frame
    advance, steps twice, lets it go, turns slow motion on and off, loads and resets. Then the four C buttons open the
    practice menu, which saves, opens again where it closed, records and plays back. G64_TEST_PRACTICE_LOG logs each
    action, the menu's page, row and message, and the HUD's timer."""
    ok = True
    # The round's file 1 is empty: with CHOSIS on, it is the complete file.
    chosis_on(work, "practice")
    one = Program(args, work, "practice", display, {"G64_LAUNCHER_ROUNDS": "levels", "G64_TEST_PRACTICE_LOG": "1",
                                                     "G64_TEST_MENU_LOG": "1",
                                                     "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    env = dict(os.environ, DISPLAY=display)

    def chord(hold, tap):
        """The stick key held, the D-pad key pressed and let go, then the stick let go."""
        for args_, wait in ((["keydown", hold], 0.25), (["keydown", tap], 0.1), (["keyup", tap], 0.25),
                            (["keyup", hold], 0.25)):
            subprocess.run(["xdotool"] + args_, env=env, stderr=subprocess.DEVNULL)
            time.sleep(wait)
        time.sleep(1.0)

    def key(name, wait=0.6):
        subprocess.run(["xdotool", "keydown", name], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.1)
        subprocess.run(["xdotool", "keyup", name], env=env, stderr=subprocess.DEVNULL)
        time.sleep(wait)

    def c_buttons(wait=1.0):
        """The four C buttons, pressed one after another and let go."""
        for name in ("i", "k", "j", "l"):
            subprocess.run(["xdotool", "keydown", name], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.05)
        time.sleep(0.2)
        for name in ("i", "k", "j", "l"):
            subprocess.run(["xdotool", "keyup", name], env=env, stderr=subprocess.DEVNULL)
        time.sleep(wait)

    try:
        ok &= check(one.wait_for(r"player 1 of 2, level 10,", 120) is not None, "LEVEL SELECT starts Atlantis 1")
        time.sleep(3)
        wid = window_of(one.proc.pid, display)
        if wid:
            subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.5)
        snap(shots, one.proc.pid, display, "practice-hud", 0)
        for hold, tap in (("a", "t"), ("w", "f"), ("s", "t"), ("s", "h"), ("s", "h")):
            chord(hold, tap)
        time.sleep(2)
        for hold, tap in (("s", "t"), ("s", "f"), ("s", "f"), ("s", "f"), ("s", "f"), ("a", "g"), ("w", "f"),
                          ("w", "t")):
            chord(hold, tap)
        ok &= check(one.wait_for(r"practice: reset at frame", 20, "log") is not None,
                    "the last quick key resets the level")
        time.sleep(3)
        text = one.log()
        said = re.findall(r"practice: (save slot 1|HUD hidden|HUD shown|frame advance on|step|frame advance off|"
                          r"slow motion 1/\d|load slot 1|reset) at frame (\d+)", text)
        names = [w for w, _ in said]
        want = ["save slot 1", "HUD hidden", "frame advance on", "step", "step", "frame advance off", "slow motion 1/2",
                "slow motion 1/3", "slow motion 1/4", "slow motion 1/1", "load slot 1", "HUD shown", "reset"]
        ok &= check(names == want, "each quick key of the practice ROM's defaults makes its action, in order (%s)" % names)
        if names == want:
            at = [int(f) for _, f in said]
            # Frame advance holds the game: the steps come one frame apart, and nothing runs between them, though a
            # second goes by. The frame that runs as frame advance turns on may come before the first step.
            ok &= check(at[3] - at[2] <= 1 and at[4] == at[3] + 1 and at[5] == at[4] + 1,
                        "frame advance holds the game, and each step runs one frame (%s)" % at[2:6])
            ok &= check(at[6] > at[5], "the game runs again once frame advance is off (%s)" % at[5:7])
        ok &= check(re.search(r"practice: HUD timer \d+ frames, level frames \d+", text) is not None,
                    "the HUD reads the game's timer")
        ok &= check("practice: load slot 1" in text and "singleplayer: level select" in one.text(),
                    "the load comes from a one-player session")

        # The practice menu: the four C buttons, the D-pad's down (G), A (C) and B (X). Each check reads the log from
        # the step's start.
        def since(mark, pattern, seconds):
            end = time.time() + seconds
            while time.time() < end:
                m = re.search(pattern, one.log()[mark:])
                if m:
                    return m
                time.sleep(0.2)
            return None

        time.sleep(3)
        mark = len(one.log())
        c_buttons()
        ok &= check(since(mark, r"practice menu: Glover Practice\|Warp\|", 10) is not None,
                    "the four C buttons open the practice menu on its first page")
        snap(shots, one.proc.pid, display, "practice-menu", 0)
        mark = len(one.log())
        key("g")
        key("c")
        key("g")
        ok &= check(since(mark, r"practice menu: Savestate\|Save state\|", 10) is not None,
                    "down and A reach Savestate's Save state")
        snap(shots, one.proc.pid, display, "practice-savestate", 0)
        mark = len(one.log())
        key("c", 2.0)
        ok &= check(since(mark, r"practice menu: -\|-\|saved state 1", 10) is not None,
                    "Save state saves, closes the menu and says so")
        mark = len(one.log())
        c_buttons()
        ok &= check(since(mark, r"practice menu: Savestate\|Save state\|", 10) is not None,
                    "the menu opens again where it was closed")
        key("x")
        mark = len(one.log())
        c_buttons()
        ok &= check(since(mark, r"practice menu: -\|-\|", 10) is not None, "the four C buttons close the menu")
        # The menu's own Frame step, while the menu holds the game: each press runs a frame.
        chord("s", "t")
        c_buttons()
        mark = len(one.log())
        for name in ("g", "g", "c", "g", "c", "c", "c"):
            key(name)
        steps = [int(f) for f in re.findall(r"practice: step at frame (\d+)", one.log()[mark:])]
        ok &= check(len(steps) == 3 and steps[2] == steps[1] + 1 == steps[0] + 2,
                    "Frame step in the menu runs a frame for each press (%s)" % steps)
        for name in ("x", "t", "t"):
            key(name)
        c_buttons()
        chord("s", "t")
        # A recording with the quick keys: stick left with the D-pad's left starts and stops it, right plays it.
        mark = len(one.log())
        chord("a", "f")
        ok &= check(since(mark, r"practice: record at frame", 10) is not None, "the quick key records")
        for _ in range(3):
            key("c", 0.4)
            key("x", 0.4)
        mark = len(one.log())
        chord("a", "f")
        ok &= check(since(mark, r"practice menu: -\|-\|recording stopped", 10) is not None,
                    "the quick key stops the recording")
        mark = len(one.log())
        chord("a", "h")
        ok &= check(since(mark, r"practice: play at frame", 10) is not None, "the quick key plays it back")
        ok &= check(since(mark, r"practice menu: -\|-\|playback done", 30) is not None,
                    "the recording plays to its end")
        # Milestone 12: Game's Movement and camera turns noclip on in the game, and off again.
        time.sleep(2)
        mark = len(one.log())
        c_buttons()
        ok &= check(since(mark, r"practice menu: Glover Practice\|Savestate\|", 10) is not None,
                    "the menu opens on Savestate again")
        for name in ("g", "g", "g", "c"):
            key(name)
        for _ in range(8):
            key("g", 0.3)
        mark = len(one.log())
        key("c")
        ok &= check(since(mark, r"practice menu: Movement and camera\|Moon jump\|", 10) is not None,
                    "Game has Movement and camera")
        key("g")
        snap(shots, one.proc.pid, display, "practice-movement", 0)
        key("c")
        mark = len(one.log())
        c_buttons()
        ok &= check(since(mark, r"practice: the game's tools: moon jump 0, noclip 3,", 10) is not None,
                    "Noclip goes to the game at 8 units a frame")
        mark = len(one.log())
        c_buttons()
        key("c")
        c_buttons()
        ok &= check(since(mark, r"practice: the game's tools: moon jump 0, noclip 0,", 10) is not None,
                    "Noclip off goes to the game")
        # A reset loads the level's start, which has no tools: the client asks for moon jump again. The quick keys
        # are off while noclip is on.
        mark = len(one.log())
        c_buttons()
        key("t")
        key("c")
        c_buttons()
        ok &= check(since(mark, r"practice: the game's tools: moon jump 1,", 10) is not None, "Moon jump goes to the game")
        mark = len(one.log())
        chord("w", "t")
        ok &= check(since(mark, r"practice: reset at frame", 10) is not None, "the quick key resets with moon jump on")
        time.sleep(3)
        tools = re.findall(r"practice: the game's tools: moon jump (\d+),", one.log()[mark:])
        ok &= check(tools[-1:] in (["1"], []), "moon jump holds through the reset (%s)" % tools)
        c_buttons()
        key("c")
        key("g")
        c_buttons()
        # The free camera takes the view from the game's camera, and gives it back.
        mark = len(one.log())
        c_buttons()
        key("g")
        key("g")
        key("h")
        ok &= check(since(mark, r"practice menu: Movement and camera\|Free camera\|", 10) is not None,
                    "Movement and camera has Free camera")
        c_buttons()
        ok &= check(since(mark, r"practice: the free camera starts at ", 10) is not None,
                    "the free camera starts at the game's camera")
        snap(shots, one.proc.pid, display, "practice-freecam", 0)
        c_buttons()
        key("f")
        c_buttons()
        # Inspect's Memory draws its view in the menu's panel.
        mark = len(one.log())
        c_buttons()
        key("x")
        key("x")
        key("g")
        key("c")
        key("g")
        ok &= check(since(mark, r"practice menu: Inspect\|Memory\|", 10) is not None, "Inspect has Memory")
        key("c")
        snap(shots, one.proc.pid, display, "practice-memory", 0)
        # Z pokes the word: it holds its value once the game runs again, and comes back after a reset.
        mark = len(one.log())
        key("z")
        key("x")
        key("x")
        c_buttons()
        ok &= check(since(mark, r"practice: the game's tools: [^\n]*, pokes 1", 10) is not None,
                    "Z in the memory view freezes the word in the game")
        mark = len(one.log())
        chord("w", "t")
        ok &= check(since(mark, r"practice: reset at frame", 10) is not None, "the quick key resets with a poke")
        time.sleep(3)
        pokes = re.findall(r"practice: the game's tools: [^\n]*, pokes (\d+)", one.log()[mark:])
        ok &= check(pokes[-1:] in (["1"], []), "the poke holds through the reset (%s)" % pokes)
        # Inspect's Hide objects hides the level's landscape in the picture alone, and shows it again.
        mark = len(one.log())
        c_buttons()
        key("c")
        for _ in range(7):
            key("g", 0.3)
        key("c")
        ok &= check(since(mark, r"practice menu: Hide objects\|Landscape\|", 10) is not None,
                    "Inspect has Hide objects")
        key("c")
        c_buttons()
        ok &= check(since(mark, r"practice: the view hides \d+ actors, \d+ sprites, [1-9]\d* commands", 10) is not None,
                    "Hide objects takes the landscape out of the picture")
        snap(shots, one.proc.pid, display, "practice-hide", 0)
        mark = len(one.log())
        c_buttons()
        key("c")
        c_buttons()
        ok &= check(since(mark, r"practice: the view hides 0 actors, 0 sprites, 0 commands", 10) is not None,
                    "the landscape comes back")
        # Inspect's Collision view draws the level's faces over the picture, and Face info finds the face at the
        # screen's center.
        mark = len(one.log())
        c_buttons()
        key("x")
        key("t")
        key("c")
        ok &= check(since(mark, r"practice menu: Collision view\|Collision view\|", 10) is not None,
                    "Inspect has Collision view")
        key("h")
        for _ in range(6):
            key("g", 0.3)
        key("c")
        c_buttons()
        m = since(mark, r"practice: the collision view draws (\d+) faces, (\d+) triangles, (\d+) lines; "
                        r"the center's face (is found|is none)", 10)
        ok &= check(m is not None and int(m.group(1)) > 0, "the collision view draws the level's faces (%s)" %
                    (m and m.group(0)))
        ok &= check(since(mark, r"practice: the collision view [^\n]*the center's face is found", 10) is not None,
                    "Face info finds the face at the screen's center")
        snap(shots, one.proc.pid, display, "practice-collision", 0)
        mark = len(one.log())
        c_buttons()
        for _ in range(6):
            key("t", 0.3)
        key("f")
        c_buttons()
        ok &= check(since(mark, r"practice menu: Collision view\|Collision view\|", 10) is not None,
                    "the menu goes back to the view's switch")
        # Show missed taps counts the taps shorter than a game frame. The timing strip draws its band, and the
        # decoder reads the level from a picture of it.
        mark = len(one.log())
        c_buttons()
        key("x")
        for _ in range(3):
            key("g", 0.3)
        ok &= check(since(mark, r"practice menu: Inspect\|Show missed taps\|", 10) is not None,
                    "Inspect has Show missed taps")
        key("c")
        key("g")
        key("c")
        c_buttons()
        for _ in range(8):
            subprocess.run(["xdotool", "key", "--delay", "1", "z"], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.4)
        ok &= check(since(mark, r"practice: missed taps [1-9]", 10) is not None, "a short tap counts as missed")
        time.sleep(1)
        data, error = read_strip(one.proc.pid, display, work)
        ok &= check(data is not None and data[19] == 10, "the timing strip decodes with level 10 (%s)" %
                    (error or (data and data[19])))
        snap(shots, one.proc.pid, display, "practice-strip", 0)
        c_buttons()
        key("c")
        key("t")
        key("c")
        c_buttons()
        # The frame log records the game's frames, and its view shows them.
        mark = len(one.log())
        c_buttons()
        for _ in range(5):
            key("t", 0.3)
        ok &= check(since(mark, r"practice menu: Inspect\|Frame log records\|", 10) is not None,
                    "Inspect has Frame log records")
        key("c")
        c_buttons()
        ok &= check(since(mark, r"practice: the frame log has \d+ entries", 15) is not None, "the frame log records")
        c_buttons()
        key("t")
        key("c")
        ok &= check(since(mark, r"practice menu: Inspect\|Frame log\|", 10) is not None, "Inspect has Frame log")
        snap(shots, one.proc.pid, display, "practice-framelog", 1)
        key("x")
        key("g")
        key("c")
        c_buttons()
        # Spawn actor lists what the level can make, and A makes the first: a garib in front of the glove.
        mark = len(one.log())
        c_buttons()
        for _ in range(4):
            key("g", 0.3)
        ok &= check(since(mark, r"practice menu: Inspect\|Spawn actor\|", 10) is not None, "Inspect has Spawn actor")
        key("c")
        time.sleep(1)
        snap(shots, one.proc.pid, display, "practice-spawn", 0)
        key("c")
        ok &= check(since(mark, r"practice: spawn at frame", 10) is not None, "Spawn actor makes a garib")
        # Savestate's files: slot 1 and the recording written to the settings folder and read back, then the
        # recording read from its file plays.
        time.sleep(1)
        mark = len(one.log())
        c_buttons()
        key("x")
        for _ in range(4):
            key("t", 0.3)
        key("c")
        # The page keeps its row from before: down until the row is Write slot to file.
        found = None
        for _ in range(16):
            row = len(one.log())
            key("g", 0.3)
            found = since(row, r"practice menu: Savestate\|Write slot to file\|", 1)
            if found:
                break
        ok &= check(found is not None, "Savestate has Write slot to file")
        for name in ("c", "g", "c", "g", "c", "g", "c"):
            key(name, 0.5)
        for what in ("slot written to file", "slot read from file", "recording written to file",
                     "recording read from file"):
            ok &= check(since(mark, r"practice: file: " + what, 10) is not None, "Savestate's files: " + what)
        key("x")
        c_buttons()
        mark = len(one.log())
        chord("a", "h")
        ok &= check(since(mark, r"practice menu: -\|-\|playback done", 30) is not None,
                    "the recording from its file plays to its end")
    finally:
        one.stop()
    return ok


def practice_tools(args, work, display, shots):
    """Practice's second pass (milestone 10) in the window: LEVEL SELECT at Atlantis 1 (G64_LAUNCHER_ROUNDS) twice, in
    the same settings folder. G64_TEST_EXITS ends the level at its frame 300. G64_TEST_STALL holds the window once, for
    the lag counter. The first run has no ghost and sets the best time, which writes the times file and the ghost file.
    The second run loads the ghost and shows it. G64_TEST_INSPECT opens the Inspect window after the level's end."""
    ok = True
    first = None
    chosis_on(work, "tools")
    env = {"G64_LAUNCHER_ROUNDS": "levels", "G64_TEST_PRACTICE_LOG": "1", "G64_TEST_EXITS": "10:300:0:1",
           "G64_TEST_HASH": "250", "WEEMITT_WINDOW_SIZE": "960x720"}
    hashes = []
    folder = pref_dir(os.path.join(work, "tools"))
    times = os.path.join(folder, "practice-times.txt")
    one = Program(args, work, "tools", display, dict(env, G64_TEST_STALL="150"), [])
    try:
        ok &= check(one.wait_for(r"player 1 of 2, level 10,", 120) is not None, "LEVEL SELECT starts Atlantis 1")
        ok &= check(one.wait_for(r"practice: a new try of level 10, without a ghost", 30, "log") is not None,
                    "the first try of Atlantis 1 has no ghost")
        ok &= check(one.wait_for(r"practice: lag [1-9]", 60, "log") is not None,
                    "the window's stall shows on the lag counter")
        m = one.wait_for(r"practice: level 10 ends at (\d+) frames(.*)\n", 60, "log")
        first = m and m.group(1)
        ok &= check(m is not None and m.group(2) == ", a new best",
                    "the level's end is a new best (%s)" % (m and m.group(0).strip()))
        time.sleep(2)
        ghosts = [n for n in os.listdir(folder) if n.startswith("practice-ghost-10-")] if os.path.isdir(folder) else []
        text = open(times).read() if os.path.exists(times) else ""
        ok &= check(m is not None and re.search(r"^10 %s *$" % m.group(1), text, re.M) is not None,
                    "the best time is in practice-times.txt (%r)" % text[-40:])
        ok &= check(len(ghosts) == 1, "the ghost is in its own file (%s)" % ghosts)
        hashes.append(re.findall(r"test hash: host frame 250: (\w+)", one.text()))
    finally:
        one.stop()
    # The second run's log starts empty: the program adds to a log it finds.
    for n in os.listdir(folder) if os.path.isdir(folder) else []:
        if n.endswith(".log"):
            os.remove(os.path.join(folder, n))
    two = Program(args, work, "tools", display, dict(env, G64_TEST_INSPECT="420"), [])
    try:
        ok &= check(two.wait_for(r"practice: a new try of level 10, with a ghost", 150, "log") is not None,
                    "the next run's try of Atlantis 1 has the ghost")
        ok &= check(two.wait_for(r"practice: the ghost shows at frame 200", 60, "log") is not None,
                    "the ghost shows during the try")
        snap(shots, two.proc.pid, display, "practice-ghost", 0)
        g = two.wait_for(r"practice: the ghost draws at (-?\d+) (-?\d+), size (\d+), in (\d+)x(\d+)", 10, "log")
        ok &= check(g is not None and 0 <= int(g.group(1)) < int(g.group(4)) and 0 <= int(g.group(2)) < int(g.group(5))
                    and 4 <= int(g.group(3)) <= 400, "the ghost draws on the screen (%s)" % (g and g.group(0)))
        n = two.wait_for(r"practice: level 10 ends at (\d+) frames(.*)\n", 60, "log")
        ok &= check(n is not None and first is not None and n.group(1) == first and n.group(2) == "",
                    "the same time again is no new best (%s)" % (n and n.group(0).strip()))
        m = two.wait_for(r"practice: inspect shows level (\d+), (\d+) actors, seed ([0-9a-f]{8})", 60, "log")
        ok &= check(m is not None and int(m.group(2)) > 0, "Inspect shows the level's actors (%s)" % (m and m.group(0)))
        snap(shots, two.proc.pid, display, "practice-inspect", 0)
        hashes.append(re.findall(r"test hash: host frame 250: (\w+)", two.text()))
        ok &= check(len(hashes[0]) == 1 and hashes[0] == hashes[1],
                    "the game's hash is the same with the ghost as without it (%s)" % hashes)
    finally:
        two.stop()
    # A third run saves and loads with the quick keys before the level's end: the try is modified, and its time is
    # no best.
    for n in os.listdir(folder) if os.path.isdir(folder) else []:
        if n.endswith(".log"):
            os.remove(os.path.join(folder, n))
    before = open(times).read() if os.path.exists(times) else ""
    three = Program(args, work, "tools", display, dict(env, G64_TEST_EXITS="10:600:0:1", G64_TEST_TRAINERS="1",
                                                        G64_TEST_SAVE_EDIT="100:2:0:0"), [])
    xenv = dict(os.environ, DISPLAY=display)
    try:
        ok &= check(three.wait_for(r"practice: a new try of level 10", 150, "log") is not None, "a third try")
        ok &= check(three.wait_for(r"practice: the trainers show L MASH - \| MBZ-L -", 30, "log") is not None,
                    "the trainers' panel shows")
        snap(shots, three.proc.pid, display, "practice-trainers", 0)
        ok &= check(three.wait_for(r"practice: the save editor opens on file 2", 30, "log") is not None,
                    "the Save file window opens")
        time.sleep(1)
        snap(shots, three.proc.pid, display, "practice-save-file", 0)
        time.sleep(1)
        wid = window_of(three.proc.pid, display)
        if wid:
            subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=xenv, stderr=subprocess.DEVNULL)
            time.sleep(0.5)
        for hold, tap in (("a", "t"), ("a", "g")):
            for a in (["keydown", hold], ["keydown", tap], ["keyup", tap], ["keyup", hold]):
                subprocess.run(["xdotool"] + a, env=xenv, stderr=subprocess.DEVNULL)
                time.sleep(0.25)
            time.sleep(1.0)
        ok &= check(three.wait_for(r"practice: this try is modified \(load\)", 30, "log") is not None,
                    "a load makes the try modified")
        n = three.wait_for(r"practice: level 10 ends at (\d+) frames(.*)\n", 60, "log")
        ok &= check(n is not None and n.group(2) == ", modified",
                    "the modified try's end is no best (%s)" % (n and n.group(0).strip()))
        time.sleep(1)
        after = open(times).read() if os.path.exists(times) else ""
        ok &= check(before != "" and after == before, "practice-times.txt stays as it was")
    finally:
        three.stop()
    return ok


def no_start(args, work, display, shots):
    """A game that doesn't start goes back to the menu with the reason. G64_TEST_NO_START makes the program's first
    start fail after the host's instances are made. Each visit of the menu starts LEVEL SELECT with CHOSIS at
    Atlantis 1 (G64_LAUNCHER_ROUNDS): the second start plays, and leaves back to the menu."""
    ok = True
    chosis_on(work, "nostart")
    one = Program(args, work, "nostart", display,
                  {"G64_LAUNCHER_ROUNDS": "levels", "G64_TEST_LEAVE": "300", "G64_TEST_NO_START": "1",
                   "WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        m = one.wait_for(r"the game didn't start: (.*)\n", 150)
        ok &= check(m is not None, "the first start fails (%s)" % (m and m.group(1)))
        if m is None:
            return ok
        n = one.wait_for(r"start screen note: can't start the game\n", 30)
        ok &= check(n is not None and one.proc.poll() is None,
                    "the program stays open, and the menu shows the reason")
        text = one.text()
        ok &= check(text.count("start screen page: MAIN") >= 2, "the menu's first page shows again")
        snap(shots, one.proc.pid, display, "menu-no-start", 0)
        s = one.wait_for(r"player 1 of \d+, level 10, deadline \d+, input delay 0, singleplayer: level select", 150)
        ok &= check(s is not None, "the next start plays")
        ok &= check(one.wait_for(r"singleplayer: level select(.|\n)*back to the start screen", 150) is not None,
                    "and goes back to the menu")
    finally:
        one.stop()
    return ok

# MODS from the first page, as keys.
MODS = ["down"] * 4 + ["a"]
DOWNLOAD_ID = "0123456789abcdef0123456789abcdef"


def own_pack(home, folder, name, level=10):
    """A copy of the sample pack's files in the program's folder for settings, as a download or a save of the Forge
    is written: the pack's files only."""
    path = os.path.join(pref_dir(home), "packs", folder)
    os.makedirs(path)
    for f in ("level.lev", "script.lua", "models.bin"):
        shutil.copy(os.path.join("packs/garib-island", f), path)
    with open(os.path.join(path, "pack.txt"), "w") as f:
        f.write("format=1\nname=%s\nlevel=%d\n" % (name, level))
    return path


def break_level(path):
    """The level file keeps its size and its name, and every byte after the name is 0xFF: no token the game has."""
    lev = os.path.join(path, "level.lev")
    data = bytearray(open(lev, "rb").read())
    end = data.index(0, 4) + 1
    data[end:] = b"\xff" * (len(data) - end)
    with open(lev, "wb") as f:
        f.write(data)


def option_bars(folder):
    """The bars of a pack's options on its page: one for each number its script declares (docs/scripts.md)."""
    try:
        text = open(os.path.join(folder, "script.lua")).read()
    except OSError:
        return 0
    return len(set(re.findall(r"game\.option\(\s*(\d+)\s*,", text)))


def with_packs(args, work):
    """The program in a folder of its own with the sample packs beside it, as a release has them. The test starts it in
    a folder that leads to the same packs."""
    folder = os.path.join(work, "release")
    if not os.path.isdir(folder):
        os.makedirs(folder)
        shutil.copy(args.exe, folder)
        sound = os.path.join(os.path.dirname(args.exe), "g64coopdx-sound.so")
        if os.path.exists(sound):
            shutil.copy(sound, folder)
        os.symlink(os.path.abspath("packs"), os.path.join(folder, "packs"))
    return argparse.Namespace(**dict(vars(args), exe=os.path.join(folder, os.path.basename(args.exe))))


def choices(args, work, display):
    """The choices kept in options.txt: a level pack puts its level on LEVEL, the host's own LEVEL and BALLS come back
    when a pack goes, an add-on from last time plays again and the PACK bar passes over it, and NONE on MODS turns it
    off. A level pack that is broken leaves the choice as it was, and one with a name of spaces shows its folder's
    name. LEVEL SELECT plays an empty save file as a new game, without the add-on."""
    ok = True
    home = os.path.join(work, "choices")
    own_pack(home, "forge-mine", "  ")
    break_level(own_pack(home, "forge-broken", "BROKEN"))
    options = os.path.join(pref_dir(home), "options.txt")
    clones, flood = os.path.abspath("packs/clones"), os.path.abspath("packs/flood")
    with open(options, "w") as f:
        f.write("0 2 0 0 0 0 1 1\n\n\n5\n5 0\n%s\n" % clones)
    # HOST GAME's PACK: Flood (Clones is an add-on), Garib Island, forge-mine (BROKEN doesn't load), then none.
    pack = ["down", "a", "a", "down", "down"] + ["right", "w", "w"] * 4
    # MODS: the add-on's bar says ADDED. NONE turns it off.
    none = ["w"] * 4 + ["b", "b", "down", "down", "down", "a"] + ["w"] * 4 + ["a"] + ["w"] * 4
    # SINGLEPLAYER, PRACTICE, LEVEL SELECT, the sixth file and back, then the first file, and down to hub 2.
    level = ["a", "down", "w", "a", "w", "a", "w", "up", "a", "w", "b", "w", "down", "a", "w", "down", "a"]
    one = Program(args, work, "choices", display, {"G64_LAUNCHER_KEYS": ",".join(["w"] * 20 + pack + none)}, [])
    try:
        ok &= check(one.wait_for(r"start screen add-ons: Clones;\n", 60) is not None, "the add-on from last time plays")
        one.wait_for(r"start screen choice: NONE\nstart screen level: \d+\n", 60)
        got = re.findall(r"start screen choice: (.*)\nstart screen level: (\d+)\n", one.text())
        ok &= check(got[:4] == [("Flood", "10"), ("Garib Island", "10"), ("forge-mine", "10"), ("NONE", "5")],
                    "PACK passes over the add-on and the broken pack, LEVEL goes to each pack's level, and the host's "
                    "own LEVEL comes back (%s)" % got[:4])
        ok &= check(one.wait_for(r"start screen page: MODS\n(.|\n)*start screen choice: NONE\n(.|\n)*"
                                 r"start screen add-ons:\n", 60) is not None, "NONE on MODS turns the add-on off")
        time.sleep(1)
        ok &= check(clones not in open(options).read(), "the add-on isn't kept for the next start")
    finally:
        if not ok:
            print(one.text()[-3000:])
        one.stop()
    with open(options, "w") as f:
        f.write("0 2 0 0 0 0 1 1\n\n\n5\n5 0\n%s\n" % flood)
    one = Program(args, work, "choices", display, {"G64_LAUNCHER_KEYS": ",".join(["w"] * 20 + level)}, [])
    try:
        ok &= check(one.wait_for(r"player 1 of 2, level 1, [^\n]*singleplayer: level select\n", 60, "log") is not None,
                    "LEVEL SELECT plays an empty save file")
        ok &= check(one.wait_for(r'pack "Flood"', 2, "log") is None, "the add-on doesn't play there")
        ok &= check(one.wait_for(r"start screen page: LEVEL SELECT\n(.|\n)*start screen page: SAVE FILE\n"
                                 r"start screen rows: .*\nstart screen row 5: ", 2) is not None,
                    "back from the sixth file's levels, SAVE FILE has the sixth file chosen")
    finally:
        if not ok:
            print(one.text()[-3000:])
        one.stop()
    return ok


def mods(args, work, display, shots):
    """MODS's pack pages: CHECK, DELETE, the choice, and the list kept in sync. The bars: NONE, Clones, Flood, Garib
    Island, then the player's own packs."""
    ok = True
    # Flood's page: CHOOSE, ADD, PLAY, its options, EDIT (gray, skipped), CHECK.
    to_check = 3 + option_bars("packs/flood")
    home = os.path.join(work, "mods")
    download = own_pack(home, DOWNLOAD_ID, "DOWNLOAD")
    broken = own_pack(home, "forge-broken", "BROKEN")
    break_level(broken)
    mine = own_pack(home, "forge-mine", "MINE")
    one = Program(with_packs(args, work), work, "mods", display, {"WEEMITT_WINDOW_SIZE": "960x720"}, [])
    pid = one.proc.pid

    def keys(*k):
        xkey(display, pid, *k)

    def seen(pattern, seconds=20):
        return one.wait_for(pattern, seconds)

    try:
        ok &= check(seen(r"start screen page: MAIN\n", 90) is not None, "the menu shows")
        time.sleep(4)
        keys("Down", "Down", "Down", "Down", "Return")
        m = seen(r"start screen mods: (.*)\n")
        ok &= check(m is not None and m.group(1) == "Clones; Flood; Garib Island; DOWNLOAD; BROKEN; MINE;",
                    "MODS lists the sample packs, the download and the saves (%s)" % (m and m.group(1)))
        # A double click on Clones opens its page. The second click lands on the page's ADD and does nothing there.
        move_to(display, pid, BAR_X, bar_y(1))
        xmouse(display, pid, "click", "--repeat", "2", "--delay", "150", "1")
        ok &= check(seen(r"start screen pack: Clones") is not None, "a double click on Clones opens its page")
        time.sleep(1)
        ok &= check("start screen add-ons: Clones" not in one.text(), "its second click doesn't press ADD")
        keys("Escape")
        # A pack of a script alone: PLAY is on, EDIT is gray, and so is DELETE for a pack in the program's folder.
        keys("Down", "Return")
        m = seen(r"start screen pack: (Flood.*)\n")
        ok &= check(m is not None and m.group(1) == "Flood, FOLDER, game data NO, gray: EDIT DELETE",
                    "a pack of a script alone: EDIT gray (%s)" % (m and m.group(1)))
        keys(*["Down"] * to_check, "Return")
        m = seen(r"start screen check: Flood: (.*)\n")
        ok &= check(m is not None and m.group(1) == "OK", "CHECK passes on a pack of a script alone (%s)"
                    % (m and m.group(1)))
        snap(shots, pid, display, "mods-script-pack", 1)
        # CHOOSE: Flood's start= level goes on HOST GAME's LEVEL bar.
        keys(*["Up"] * to_check, "Return")
        ok &= check(seen(r"start screen choice: Flood\nstart screen level: 10\n") is not None,
                    "CHOOSE on Flood sets LEVEL to its start level")
        ok &= check(seen(r"start screen mods: Clones; Flood \(OK\);") is not None, "back to MODS on its row")
        # CHOOSE on the chosen pack takes the choice back, and CHOOSE again chooses it once more.
        keys("Return", "Return")
        ok &= check(seen(r"start screen choice: Flood\n(.|\n)*start screen choice: NONE\n") is not None,
                    "CHOOSE on the chosen pack chooses NONE")
        keys("Return", "Return")
        ok &= check(seen(r"start screen choice: NONE\n(.|\n)*start screen choice: Flood\n") is not None,
                    "CHOOSE again chooses the pack")
        # ADD on Clones, a pack of a script alone: it plays as an add-on with the chosen pack. ADD again takes it back.
        keys("Up", "Return", "Down", "Return")
        ok &= check(seen(r"start screen add-ons: Clones;\n") is not None, "ADD makes Clones an add-on")
        snap(shots, pid, display, "mods-add-on", 1)
        keys("Return", "Down", "Return")
        ok &= check(seen(r"start screen add-ons: Clones;\n(.|\n)*start screen add-ons:\n") is not None,
                    "ADD again takes it back")
        keys("Down")
        # The sample pack's page: it comes from the program's folder, and DELETE is gray.
        keys("Down", "Return")
        m = seen(r"start screen pack: (Garib Island.*)\n")
        ok &= check(m is not None and m.group(1) == "Garib Island, FOLDER, game data NO, gray: DELETE",
                    "the sample pack's page: FOLDER, no game data, DELETE gray (%s)" % (m and m.group(1)))
        keys("Down", "Down", "Down", "Return")
        m = seen(r"start screen check: Garib Island: (.*)\n")
        ok &= check(m is not None and m.group(1) == "OK", "CHECK passes on the sample pack (%s)" % (m and m.group(1)))
        snap(shots, pid, display, "mods-pack", 1)
        # Down from CHECK skips the gray DELETE: it goes round to CHOOSE. B goes back to MODS.
        keys("Escape")
        m = seen(r"start screen mods: Clones; Flood \(OK\); Garib Island \(OK\);")
        ok &= check(m is not None, "the check's result shows on the pack's row")
        snap(shots, pid, display, "mods-list-checked", 1)
        # The download: DELETE, then YES.
        keys("Down", "Return")
        m = seen(r"start screen pack: (DOWNLOAD.*)\n")
        ok &= check(m is not None and m.group(1) == "DOWNLOAD, DOWNLOADED, game data NO, gray:",
                    "the download's page: DOWNLOADED, every bar on (%s)" % (m and m.group(1)))
        keys("Down", "Down", "Down", "Down", "Return")
        ok &= check(seen(r"start screen page: PACK\n") is not None, "the page shows")
        snap(shots, pid, display, "mods-delete-ask", 1)
        # Two quick presses: the second one does nothing on MODS.
        keys("Up")
        xmouse(display, pid, "key", "--delay", "120", "Return", "Return")
        m = seen(r"start screen delete: DOWNLOAD: (.*)\n")
        ok &= check(m is not None and m.group(1) == "deleted" and not os.path.exists(download),
                    "DELETE removes the download's folder (%s)" % (m and m.group(1)))
        ok &= check(seen(r"start screen mods: Flood \(OK\); Clones; Garib Island \(OK\); BROKEN; MINE;\n") is not None,
                    "the list goes on without the download, the chosen pack first")
        ok &= check(seen(r"start screen delete: DOWNLOAD: (.|\n)*start screen page: MODS\nstart screen rows: .*\n"
                         r"start screen row 4: BROKEN\n") is not None, "MODS shows with the next pack chosen")
        time.sleep(0.5)
        # The broken pack: CHECK fails, and says why.
        keys("Return")
        ok &= check(seen(r"start screen pack: BROKEN, SAVED") is not None, "the broken pack's page")
        keys("Down", "Down", "Down", "Return")
        m = seen(r"start screen check: BROKEN: (.*)\n")
        ok &= check(m is not None and m.group(1).startswith("LEVEL FILE: "),
                    "CHECK fails on a broken level file (%s)" % (m and m.group(1)))
        ok &= check(seen(r"g64coopdx: the check of the pack BROKEN failed: the pack's level file doesn't pass") is not None,
                    "the log says why")
        ok &= check(seen(r"start screen pack: BROKEN, SAVED, game data [\w-]+, gray: CHOOSE PLAY") is not None,
                    "after the failed check, CHOOSE and PLAY are gray")
        snap(shots, pid, display, "mods-check-failed", 1)
        keys("Escape")
        ok &= check(seen(r"BROKEN \(LEVEL FILE\);") is not None, "the failed check shows on the pack's row")
        # A save of the Forge, chosen, then deleted: the choice goes to NONE.
        keys("Down", "Return")
        ok &= check(seen(r"start screen pack: MINE, SAVED, game data NO, gray:\n") is not None, "the save's page")
        keys("Return")
        ok &= check(seen(r"start screen choice: MINE\n") is not None, "CHOOSE chooses the save")
        keys("Return")
        ok &= check(seen(r"start screen choice: MINE\n(.|\n)*start screen page: PACK") is not None,
                    "A on its row opens its page again")
        keys("Down", "Down", "Down", "Down", "Return", "Up", "Return")
        m = seen(r"start screen delete: MINE: (.*)\n")
        ok &= check(m is not None and m.group(1) == "deleted" and not os.path.exists(mine),
                    "DELETE removes the save's folder (%s)" % (m and m.group(1)))
        ok &= check(seen(r"start screen choice: MINE\n(.|\n)*start screen choice: NONE\n"
                         r"start screen level: \d+\nstart screen delete: MINE: deleted") is not None,
                    "deleting the chosen pack sets the choice to NONE")
        options = os.path.join(pref_dir(home), "options.txt")
        ok &= check(not os.path.exists(options) or "forge-mine" not in open(options).read(),
                    "the choice isn't kept for the next start")
        # A save made while the menu is open shows when MODS opens again.
        own_pack(home, "forge-new", "NEW")
        keys("Escape", "Return")
        ok &= check(seen(r"start screen mods: Clones; Flood \(OK\); Garib Island \(OK\); BROKEN \(LEVEL FILE\); NEW;\n") is not None,
                    "a new save shows, and the checks stay with their packs")
        ok &= check(os.path.isdir(broken) and os.path.exists("packs/garib-island/pack.txt"),
                    "nothing else was deleted")
    finally:
        if not ok:
            print(one.text()[-3000:])
        one.stop()
    # EDIT and PLAY from a pack's page: the sample pack in the level editor, then Clones and a pack of the player's
    # own alone. PLAY on a pack of a script alone opens the pack's levels. Clones has start=10: its levels open on
    # Atlantis 1, and A plays there; down first plays Atlantis 2. PLAY-ADDED presses ADD first, then PLAY on the page.
    # ALONE, a script alone without start=, opens on the LEVEL bar's level, the hub's first stage. On the sample pack,
    # which has its own level, PLAY plays at once (single()).
    for bar, row, downs, then, level, pattern in (
            ("EDIT", 3, 2, [], "10", r", level editor"),
            ("PLAY-SCRIPT", 1, 2, ["a"], "10", r", singleplayer: level pack"),
            ("PLAY-SCRIPT-DOWN", 1, 2, ["down", "a"], "11", r", singleplayer: level pack"),
            ("PLAY-ADDED", 1, 1, ["a"] + WAIT + ["down", "down", "a"] + WAIT + ["a"], "10", r", singleplayer: level pack"),
            ("PLAY-SCRIPT-BAR", 4, 2, ["a"], "0", r", singleplayer: level pack")):
        keys = MODS + WAIT + ["down"] * row + ["a"] + WAIT + ["down"] * downs + ["a"]
        if then:
            keys += WAIT * 2 + then
        if bar == "PLAY-SCRIPT-BAR":
            alone = os.path.join(pref_dir(os.path.join(work, "mods-" + bar.lower())), "packs", "alone")
            os.makedirs(alone, exist_ok=True)
            shutil.copy("packs/clones/script.lua", alone)
            with open(os.path.join(alone, "pack.txt"), "w") as f:
                f.write("format=1\nname=ALONE\n")
        two = Program(args, work, "mods-" + bar.lower(), display,
                      {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_LEAVE": "300",
                       "WEEMITT_WINDOW_SIZE": "960x720"}, [])
        try:
            if then:
                ok &= check(two.wait_for(r"start screen page: PACK LEVELS\n", 300) is not None,
                            "%s opens the pack's levels" % bar)
                snap(shots, two.proc.pid, display, "mods-" + bar.lower(), 2)
            m = two.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+)(.*)", 300)
            ok &= check(m is not None and m.group(1) == level and m.group(2) == "0" and pattern in m.group(3),
                        "%s plays the pack alone at level %s (%s)" % (bar, level, m and m.group(0)))
            back = two.wait_for(r"back to the start screen", 300) is not None
            ok &= check(back, "%s goes back to the menu" % bar)
            if bar == "PLAY-ADDED":
                ok &= check(two.wait_for(r"start screen add-ons: Clones;\n(.|\n)*start screen add-ons:\n(.|\n)*"
                                         r"back to the start screen(.|\n)*start screen add-ons: Clones;\n", 20) is not None,
                            "PLAY takes the added pack off the add-ons for its game, and it is ADDED again after it")
            if m is None or not back:
                print(two.text()[-3000:])
        finally:
            two.stop()
    return ok


def swap_pack(home, folder, name, keys):
    """A swap pack in the program's folder for settings, with a picture of one color for each key."""
    path = os.path.join(pref_dir(home), "swaps", folder, "textures")
    os.makedirs(path)
    if name is not None:
        with open(os.path.join(path, "..", "swap.txt"), "w") as f:
            f.write("name=%s\nauthor=Test\n" % name)
    for key in keys:
        row = b"\0" + b"\x10\x20\x30\xff" * 4
        data = zlib.compress(row * 4)

        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)
        with open(os.path.join(path, key + ".png"), "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 4, 8, 6, 0, 0, 0)) +
                    chunk(b"IDAT", data) + chunk(b"IEND", b""))


def swaps(args, work, display, shots):
    """MODS's SWAPS: the list, USE, MOVE DOWN and swaps.txt."""
    ok = True
    home = os.path.join(work, "swaps")
    swap_pack(home, "blue", "BLUE", ["00000000000000a1", "00000000000000a2"])
    swap_pack(home, "red", "RED", ["00000000000000b1"])
    swap_pack(home, "broken", None, ["00000000000000c1"])
    one = Program(args, work, "swaps", display, {"WEEMITT_WINDOW_SIZE": "960x720"}, [])
    pid = one.proc.pid
    listed = os.path.join(pref_dir(home), "swaps.txt")

    def keys(*k):
        xkey(display, pid, *k)

    def seen(pattern, seconds=20):
        return one.wait_for(pattern, seconds)

    try:
        ok &= check(seen(r"swap packs: 3, 3 pictures in use\n", 90) is not None, "the program uses the two packs' pictures")
        ok &= check(seen(r"swap pack broken: no swap.txt") is not None, "it says why the third pack can't be used")
        ok &= check(seen(r"start screen page: MAIN\n", 90) is not None, "the menu shows")
        time.sleep(4)
        # MODS opens on NONE; up goes round to SWAPS, its last bar.
        keys("Down", "Down", "Down", "Down", "Return")
        ok &= check(seen(r"start screen mods: ") is not None, "MODS shows")
        keys("Up", "Return")
        m = seen(r"start screen swaps: (.*)\n")
        ok &= check(m is not None and m.group(1) == "blue on; broken on; red on;",
                    "SWAPS lists the packs by folder, all on (%s)" % (m and m.group(1)))
        snap(shots, pid, display, "swaps-list", 1)
        keys("Return")
        ok &= check(seen(r"start screen page: SWAP\nstart screen rows: USE, MOVE UP, MOVE DOWN\n") is not None, "a pack's page")
        snap(shots, pid, display, "swaps-pack", 1)
        keys("Return")
        ok &= check(seen(r"swap packs: 3, 1 pictures in use\n") is not None, "USE turns BLUE off: RED's picture alone")
        # MOVE UP is gray on the first pack: down goes to MOVE DOWN.
        keys("Down", "Return")
        ok &= check(seen(r"start screen page: SWAP\n(.|\n)*swap packs: 3, 1 pictures in use\n(.|\n)*"
                         r"swap packs: 3, 1 pictures in use\n") is not None, "MOVE DOWN loads the list again")
        keys("Escape")
        m = seen(r"start screen swaps: (broken.*)\n")
        ok &= check(m is not None and m.group(1) == "broken on; blue off; red on;",
                    "B goes back to SWAPS, with BLUE second and off (%s)" % (m and m.group(1)))
        text = open(listed).read() if os.path.exists(listed) else ""
        ok &= check(text == "on broken\noff blue\non red\n", "swaps.txt keeps the order and what is on (%r)" % text)
    finally:
        if not ok:
            print(one.text()[-3000:])
        one.stop()
    # The next start reads the list.
    two = Program(args, work, "swaps", display, {"WEEMITT_WINDOW_SIZE": "960x720"}, [])
    try:
        ok &= check(two.wait_for(r"swap packs: 3, 1 pictures in use\n", 90) is not None,
                    "the next start uses the list as it was left")
    finally:
        two.stop()
    return ok


# The menu's bars in a 960x720 window (three pixels for each of the picture's points): their middle, and the middle
# of the bar of row i of the window (g64title.c: the rows' places are MENU_TOP + MENU_STEP i, that is 54 + 31 i, and
# the bar's middle is 2 points above).
BAR_X = 240


def bar_y(i):
    return 3 * (52 + 31 * i)


def xmouse(display, pid, *words):
    """xdotool's words, for the program's window: mousemove X Y moves the mouse in the window."""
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
    """A move that SDL sees as motion: two steps, the second onto the place."""
    xmouse(display, pid, "mousemove", str(x - 4), str(y - 4))
    time.sleep(0.3)
    xmouse(display, pid, "mousemove", str(x), str(y))
    time.sleep(0.6)


def pale(shot, box):
    """The pale pixels (the pointer's white glove) in a box of the picture."""
    w, h, px = shot
    x0, y0, x1, y1 = box
    n = 0
    for y in range(max(0, y0), min(h, y1)):
        for x in range(max(0, x0), min(w, x1)):
            i = (y * w + x) * 3
            if px[i] > 200 and px[i + 1] > 200 and px[i + 2] > 200:
                n += 1
    return n


def mouse(args, work, display, shots):
    """The start screen with the mouse."""
    ok = True
    one = Program(args, work, "mouse", display, {"WEEMITT_WINDOW_SIZE": "960x720"}, [])
    opts = os.path.join(pref_dir(os.path.join(work, "mouse")), "options.txt")
    try:
        ok &= check(one.wait_for(r"start screen page: MAIN\n", 60) is not None, "the menu shows")
        time.sleep(6)
        pid = one.proc.pid
        # The pointer at the mouse, over the level at the right, and back at the bar after a key.
        move_to(display, pid, 620, 330)
        time.sleep(0.5)
        at = screenshot(pid, display)
        box = (540, 240, 660, 310)
        xmouse(display, pid, "key", "Down")
        time.sleep(1.5)
        back = screenshot(pid, display)
        if at and back:
            ok &= check(pale(at, box) > 150 and pale(back, box) < pale(at, box) // 4,
                        "the pointer stands at the mouse (%d pale pixels), and goes back to the bar after a key (%d)"
                        % (pale(at, box), pale(back, box)))
        # A click on the panel at the right presses nothing.
        move_to(display, pid, 700, 600)
        xmouse(display, pid, "click", "1")
        time.sleep(1.0)
        ok &= check("start screen page: SINGLEPLAYER" not in one.text() and "page: SETTINGS" not in one.text(),
                    "a click on the panel does nothing")
        # SETTINGS (row 3), ONLINE (row 2), INPUT DELAY's plus twice and minus once, then back with a click on BACK and a right click.
        move_to(display, pid, BAR_X, bar_y(3))
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: SETTINGS\n", 10) is not None,
                    "a move over SETTINGS and a left click open SETTINGS")
        move_to(display, pid, BAR_X, bar_y(2))
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: ONLINE\n", 10) is not None, "a click on ONLINE opens it")
        move_to(display, pid, BAR_X, bar_y(0))
        seen = []
        for x, n in ((388, 2), (82, 1), (BAR_X, 1)):
            move_to(display, pid, x, bar_y(0))
            for _ in range(n):
                xmouse(display, pid, "click", "1")
                time.sleep(0.5)
            time.sleep(0.5)
            try:
                with open(opts) as f:
                    seen.append(int(f.read().split()[0]))
            except (OSError, ValueError, IndexError):
                seen.append(-1)
        ok &= check(seen == [3, 2, 3],
                    "two clicks on INPUT DELAY's plus make it 3, a click on its minus 2, a click on its middle 3 (%s)"
                    % seen)
        # BACK above the page's name, at (14, 8) to about (30, 16) in the 320x240 picture: 3 times that here.
        move_to(display, pid, 60, 33)
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"page: ONLINE\n(.|\n)*page: SETTINGS\n", 10) is not None,
                    "a click on BACK goes back to SETTINGS")
        xmouse(display, pid, "click", "3")
        ok &= check(one.wait_for(r"page: SETTINGS\n(.|\n)*page: MAIN\n", 10) is not None,
                    "another right click goes back to the first page")
        # The first page has six rows and shows five. From SETTINGS, two downs choose EXIT and the rows move up by one;
        # an up chooses MODS, now the fourth bar. A click on the fourth bar opens MODS.
        for k in ("Down", "Down", "Up"):
            xmouse(display, pid, "key", k)
            time.sleep(0.8)
        move_to(display, pid, BAR_X, bar_y(3))
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: MODS\n", 10) is not None,
                    "the keys scroll the first page, and a click on its fourth bar opens MODS")
        xmouse(display, pid, "click", "3")
        ok &= check(one.wait_for(r"page: MODS\n(.|\n)*page: MAIN\n", 10) is not None, "a right click goes back")
        # A notch of the wheel down moves the rows up by one: the first bar is MULTIPLAYER.
        move_to(display, pid, BAR_X, bar_y(0))
        xmouse(display, pid, "click", "5")
        time.sleep(1.0)
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: MULTIPLAYER\n", 10) is not None,
                    "the wheel scrolls the first page, and a click on its first bar opens MULTIPLAYER")
        xmouse(display, pid, "click", "3")
        ok &= check(one.wait_for(r"page: MULTIPLAYER\n(.|\n)*page: MAIN\n", 10) is not None,
                    "a right click goes back")
        # LEVEL EDITOR, EDIT LEVEL, five notches of the wheel, and the third bar shown: Carnival 1 (level 15).
        move_to(display, pid, BAR_X, bar_y(2))
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: LEVEL EDITOR\n", 10) is not None, "a click opens LEVEL EDITOR")
        move_to(display, pid, BAR_X, bar_y(1))
        xmouse(display, pid, "click", "1")
        ok &= check(one.wait_for(r"start screen page: EDIT LEVEL\n", 10) is not None, "a click opens EDIT LEVEL")
        move_to(display, pid, BAR_X, bar_y(4))
        xmouse(display, pid, "click", "--repeat", "5", "--delay", "120", "5")
        time.sleep(1.0)
        xmouse(display, pid, "click", "--repeat", "2", "--delay", "120", "4")
        time.sleep(1.0)
        xmouse(display, pid, "click", "--repeat", "2", "--delay", "120", "5")
        time.sleep(1.0)
        if shots:
            subprocess.run(["import", "-window", window_of(pid, display), os.path.join(shots, "menu-mouse-wheel.png")],
                           env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)
        move_to(display, pid, BAR_X, bar_y(2))
        xmouse(display, pid, "click", "1")
        m = one.wait_for(r"player 1 of \d+, level (\d+), deadline \d+, input delay (\d+), level editor", 90)
        ok &= check(m is not None and m.group(1) == "15",
                    "five notches down, two up and two down scroll EDIT LEVEL by five, and a click on the third bar "
                    "starts Carnival 1 (level %s)" % (m and m.group(1)))
    finally:
        one.stop()
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", default="weemitt/build/studio64/weemitt-studio")
    p.add_argument("--lobby", default="build/lobby")
    p.add_argument("--rounds", type=int, default=10)
    p.add_argument("--shots", default=None)
    p.add_argument("--only", default=None,
                   help="walk, styles, exit, rounds, editor, mods, choices, swaps, single, practice, boot, studio or mouse")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("menu: skipped, no ROM (set GLOVER_ROM)")
        return 0
    if not shutil.which("Xvfb") or not shutil.which("xdotool"):
        print("menu: skipped, no Xvfb or xdotool")
        return 0
    args.exe = os.path.abspath(args.exe)
    args.rom = os.path.abspath(args.rom)
    work = tempfile.mkdtemp(prefix="g64menu-")
    shots = args.shots
    if shots:
        os.makedirs(shots, exist_ok=True)
    rd, wr = os.pipe()
    # Xvfb writes its number to the pipe again each time it resets, and stops when it can't. The pipe stays open
    # until the test ends, and -noreset keeps it from resetting when the programs leave for a moment.
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1920x1080x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([os.path.abspath(args.lobby)],
                             env=dict(os.environ, PORT=str(LOBBY_PORT), LOBBY_RELAY_PORT=str(RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)
    ok = True
    try:
        if args.only in (None, "walk"):
            ok &= walk(args, work, display, shots)
            ok &= windows(args, work, display, shots)
            if shots:
                ok &= hosting(args, work, display, shots)
        if args.only in (None, "styles"):
            ok &= styles(args, work, display, shots)
        if args.only in (None, "exit"):
            ok &= exit_bar(args, work, display)
        if args.only in (None, "editor"):
            ok &= editor(args, work, display, shots)
        if args.only in (None, "mods"):
            ok &= mods(args, work, display, shots)
        if args.only in (None, "mods", "choices"):
            ok &= choices(args, work, display)
        if args.only in (None, "swaps"):
            ok &= swaps(args, work, display, shots)
        if args.only in (None, "single"):
            ok &= single(args, work, display, shots)
            ok &= no_start(args, work, display, shots)
        if args.only in (None, "single", "practice"):
            ok &= practice(args, work, display, shots)
            ok &= practice_tools(args, work, display, shots)
        if args.only in (None, "single", "boot"):
            ok &= solo_boot(args, work, display, shots)
        if args.only in (None, "studio"):
            ok &= studio(args, work, display, shots)
        if args.only in (None, "mouse"):
            ok &= mouse(args, work, display, shots)
        if args.only in (None, "rounds"):
            ok &= rounds(args, work, display)
    finally:
        lobby.terminate()
        xvfb.terminate()
        if args.shots:
            print("menu: pictures in %s" % shots)
        shutil.rmtree(work, ignore_errors=True)
    print("menu: %s" % ("passed" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
