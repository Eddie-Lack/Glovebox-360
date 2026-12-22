#!/usr/bin/env python3
"""The start level and the Cheats window in the real window, under Xvfb.

Three rounds, each with a host and a joiner through a lobby on this machine:

1. The host sets HOST GAME's LEVEL bar to Atlantis 1 with the start screen's keys (G64_LAUNCHER_KEYS) and starts.
   The choice must be in options.txt. Both players must start in level 10. The joiner's Cheats window, opened
   there, has its Level list at level 10. The host stops for three seconds: the joiner shows an hourglass, then
   takes it away.
2. Both have the Cheats window open (G64_TEST_CHEATS), and the mouse clicks its controls, as xdotool gives them. The
   log says where each control is. The joiner's click does nothing while the host doesn't let everyone. The host turns
   on a cheat of the game's list and a cheat of the session, and lets everyone: the joiner's chat says so. The
   joiner then turns on a cheat. The
   host turns a spell on and off for the joiner alone. The host sends the joiner to Atlantis 1 and back to the hub, and then everyone to Atlantis 1.
3. The host starts with the sample pack and --start-level 10. The joiner takes the pack. Both must start in the
   pack's level.
4. The pause menu's Level select, with the keys of the pad as xdotool gives them (G64_TEST_MENU_LOG logs the menu).
   The joiner's row is gray while the host doesn't let everyone use cheats: down skips it, and the joiner stays in
   the hub. The host opens the list, which starts at the hub's first stage, goes down to Atlantis 1 and picks it: the
   host goes to level 10, and the joiner stays. Then the host lets everyone (G64_TEST_OPEN_CHEATS), and the joiner
   picks Atlantis 1 too.

Both programs must end each round with 0 desyncs, and the host with 0 hash mismatches.

    tests/rom/cheats_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

It needs the ROM, Xvfb and xdotool, and skips without them. --shots keeps pictures of each step in DIR.
"""
import argparse
import os
import re
import signal
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import startscreen
from startscreen import Program, check, meet

SHOTS = None


def window_of(pid, display):
    """The program's window. It can take a moment to come."""
    end = time.time() + 60
    while time.time() < end:
        wid = startscreen.window_of(pid, display)
        if wid:
            return wid
        time.sleep(0.5)
    return None


def shot(display, wid, name):
    if SHOTS and wid and shutil.which("import"):
        # A window that isn't the top one can give a black picture.
        subprocess.run(["xdotool", "windowraise", wid, "windowfocus", "--sync", wid],
                       env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)
        time.sleep(0.5)
        subprocess.run(["import", "-window", wid, os.path.join(SHOTS, name + ".png")],
                       env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)


def settle(seconds):
    """A wait for the window to draw before a picture: only with --shots."""
    if SHOTS:
        time.sleep(seconds)


def xdo(display, *words):
    subprocess.run(["xdotool"] + list(words), env=dict(os.environ, DISPLAY=display), stderr=subprocess.DEVNULL)


def clean_end(program, host=True):
    """The last status line of a program's log: no desyncs, and on the host no hash mismatches."""
    lines = re.findall(r"frame \d+, .*?(\d+) desyncs(?:.*?(\d+) hash checks, (\d+) mismatches)?", program.log())
    if not lines:
        return False
    desyncs, checks, mismatches = lines[-1]
    return desyncs == "0" and (not host or (int(checks or 0) > 20 and mismatches == "0"))


def level_now(program):
    """The level of the program's newest status line, and its frame."""
    lines = re.findall(r"level (\d+), frame (\d+)", program.log())
    return (int(lines[-1][0]), int(lines[-1][1])) if lines else (-1, 0)


def wait_level(program, level, seconds):
    """Waits until the program plays the level: its status lines say so, with frames that go on."""
    end = time.time() + seconds
    while time.time() < end:
        if level_now(program)[0] == level:
            return True
        time.sleep(0.3)
    return False


def state(program):
    """The newest cheat state that the program's window shows: on, held, everyone, allowed."""
    lines = re.findall(r"cheats: on (\w+) held (\w+) everyone (\d) allowed (\d)", program.log())
    if not lines:
        return None
    on, held, everyone, allowed = lines[-1]
    return int(on, 16), int(held, 16), int(everyone), int(allowed)


def wait_state(program, test, seconds=15):
    end = time.time() + seconds
    while time.time() < end:
        s = state(program)
        if s is not None and test(s):
            return True
        time.sleep(0.2)
    return False


def click(display, program, wid, what, wait=5.0):
    """Clicks a control of the Cheats window by the place that the log names for it."""
    end = time.time() + wait
    at = None
    while time.time() < end and at is None:
        marks = re.findall(r"cheats: \[%s\] at (-?\d+) (-?\d+)" % re.escape(what), program.log())
        if marks:
            at = marks[-1]
        else:
            time.sleep(0.2)
    if at is None:
        return False
    xdo(display, "windowraise", wid)
    xdo(display, "windowfocus", "--sync", wid)
    xdo(display, "mousemove", "--window", wid, at[0], at[1])
    time.sleep(0.3)
    xdo(display, "click", "1")
    time.sleep(0.4)
    return True


def start_level(args, work, display):
    ok = True
    # MULTIPLAYER, HOST GAME, down to LEVEL, ten levels on (Atlantis 1), a wait for the picture, down to START.
    keys = ["down", "a", "a", "down"] + ["right"] * 10 + ["wait"] * 12 + ["down", "down", "a"]
    host = Program(args, work, "level-host", display, {"G64_LAUNCHER_KEYS": ",".join(keys), "G64_LAUNCHER_START": "2",
                                                       "SDL_VIDEO_WINDOW_POS": "0,0"}, ["--name", "HOSTY"])
    joiner = None
    try:
        options = os.path.join(host.home, "g64coopdx", "Glover", "options.txt")
        end = time.time() + 60
        saved = False
        while time.time() < end and not saved:
            if os.path.exists(options):
                with open(options) as f:
                    lines = f.read().split("\n")
                saved = len(lines) >= 4 and lines[3].strip() == "10"
            time.sleep(0.2)
        ok &= check(saved, "the LEVEL bar's choice is in options.txt")
        settle(0.6)
        shot(display, window_of(host.proc.pid, display), "host-game-level")
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        if not m:
            print(host.text()[-2000:])
            return check(False, "the host gets a room code")
        # The joiner's Cheats window opens in level 10: its Level list starts there.
        joiner = Program(args, work, "level-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                             "SDL_VIDEO_WINDOW_POS": "640,0",
                                                             "G64_TEST_CHEATS": "400"}, ["--name", "BUDDY"])
        ok &= check(joiner.wait_for(r"player 2 of", 90, "log") is not None, "the game starts with two players")
        ok &= check(host.wait_for(r"level 10, frame [3-9]\d\d", 90, "log") is not None, "the host starts in level 10")
        ok &= check(joiner.wait_for(r"level 10, frame [3-9]\d\d", 90, "log") is not None,
                    "the joiner starts in level 10")
        ok &= check(not re.search(r"level 0, frame", host.log() + joiner.log()), "nobody was in the hub")
        ok &= check(joiner.wait_for(r"cheats: the level list starts at 10\n", 30, "log") is not None,
                    "the Cheats window's Level list starts at the player's level")
        # A host that sends nothing for a while: the joiner shows an hourglass, and takes it away when the host is
        # heard again.
        silent = joiner.log().count("the host is silent")
        ok &= check(silent == 0, "no hourglass while the host answers")
        os.kill(host.proc.pid, signal.SIGSTOP)
        time.sleep(2.5)
        shot(display, window_of(joiner.proc.pid, display), "silent-host-joiner")
        time.sleep(0.5)
        os.kill(host.proc.pid, signal.SIGCONT)
        ok &= check(joiner.wait_for(r"the host is silent", 10, "log") is not None and
                    joiner.log().count("the host is silent") == silent + 1, "a silent host shows the hourglass")
        ok &= check(joiner.wait_for(r"the host is heard again", 15, "log") is not None,
                    "the hourglass goes once the host is heard again")
        shot(display, window_of(host.proc.pid, display), "start-level-host")
        shot(display, window_of(joiner.proc.pid, display), "start-level-joiner")
        time.sleep(3)
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
    finally:
        host.stop()
        if joiner:
            joiner.stop()
    return ok


def pack_level(args, work, display):
    """The sample pack and --start-level 10: the game starts in the pack's level, and the joiner gets the pack."""
    ok = True
    host = Program(args, work, "pack-host", display, {"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "2",
                                                     "SDL_VIDEO_WINDOW_POS": "0,0"},
                   ["--name", "HOSTY", "--pack", "packs/garib-island", "--start-level", "10"])
    joiner = None
    try:
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        if not m:
            print(host.text()[-2000:])
            return check(False, "the host gets a room code")
        joiner = Program(args, work, "pack-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                            "G64_LAUNCHER_PACK": "yes",
                                                            "SDL_VIDEO_WINDOW_POS": "640,0"}, ["--name", "BUDDY"])
        ok &= check(host.wait_for(r"level 10, frame [3-9]\d\d", 120, "log") is not None and
                    joiner.wait_for(r"level 10, frame [3-9]\d\d", 120, "log") is not None,
                    "with a pack, both start in level 10")
        ok &= check(not re.search(r"level 0, frame", host.log() + joiner.log()), "nobody was in the hub")
        shot(display, window_of(host.proc.pid, display), "pack-level-host")
        shot(display, window_of(joiner.proc.pid, display), "pack-level-joiner")
        time.sleep(3)
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
    finally:
        host.stop()
        if joiner:
            joiner.stop()
    return ok


def cheats(args, work, display):
    ok = True
    size = {"WEEMITT_WINDOW_SIZE": "640x720", "G64_TEST_CHEATS": "200"}
    host, joiner = meet(args, work, display, dict({"G64_LAUNCHER_START": "2", "SDL_VIDEO_WINDOW_POS": "0,0"}, **size),
                        dict({"SDL_VIDEO_WINDOW_POS": "640,0"}, **size), "cheats")
    if not host:
        return check(False, "the host gets a room code")
    try:
        ok &= check(joiner.wait_for(r"player 2 of", 90, "log") is not None, "the game starts with two players")
        ok &= check(joiner.wait_for(r"cheats: \[everyone\] at", 60, "log") is not None and
                    host.wait_for(r"cheats: \[everyone\] at", 60, "log") is not None, "both have the Cheats window")
        hwid = window_of(host.proc.pid, display)
        jwid = window_of(joiner.proc.pid, display)
        if not hwid or not jwid:
            return check(False, "both programs have a window")
        ok &= check(wait_state(joiner, lambda s: s[3] == 0) and wait_state(host, lambda s: s[3] == 1),
                    "the host may use cheats, the joiner may not")
        settle(1)
        shot(display, hwid, "cheats-host-0")
        shot(display, jwid, "cheats-joiner-0-disabled")
        # The joiner clicks LOW GRAVITY and the host's switch: nothing may change.
        click(display, joiner, jwid, "cheat 8")
        click(display, joiner, jwid, "everyone")
        time.sleep(2)
        ok &= check(state(joiner) == (0, 0, 0, 0) and state(host) == (0, 0, 0, 1),
                    "the joiner's clicks do nothing while the host doesn't let everyone")
        # The host: LOW GRAVITY from the game's list, then Infinite health for the session.
        ok &= check(click(display, host, hwid, "cheat 8"), "the log names the place of LOW GRAVITY")
        ok &= check(wait_state(host, lambda s: s[0] == 0x100) and wait_state(joiner, lambda s: s[0] == 0x100),
                    "the host's LOW GRAVITY is on for both")
        click(display, host, hwid, "health")
        ok &= check(wait_state(host, lambda s: s[1] == 0x40) and wait_state(joiner, lambda s: s[1] == 0x40),
                    "the host's Infinite health holds for both")
        click(display, host, hwid, "unlock")
        ok &= check(wait_state(host, lambda s: s[1] == 0x3000040) and wait_state(joiner, lambda s: s[1] == 0x3000040),
                    "the host's Unlock all levels holds for both")
        settle(0.5)
        shot(display, hwid, "cheats-host-1-on")
        shot(display, jwid, "cheats-joiner-1-shown")
        # The host lets everyone. The joiner turns on BIG BALL.
        click(display, host, hwid, "everyone")
        ok &= check(wait_state(joiner, lambda s: s[2] == 1 and s[3] == 1), "the host lets everyone use cheats")
        ok &= check(joiner.wait_for(r"chat: \* HOSTY: Cheats for everyone on", 10, "log") is not None,
                    "the joiner's chat says that the host let everyone use cheats")
        time.sleep(0.5)
        click(display, joiner, jwid, "cheat 9")
        ok &= check(wait_state(host, lambda s: s[0] & 0x200) and wait_state(joiner, lambda s: s[0] & 0x200),
                    "the joiner's BIG BALL is on for both")
        settle(0.5)
        shot(display, jwid, "cheats-joiner-2-allowed")
        # The joiner can't take the switch back.
        click(display, joiner, jwid, "everyone")
        time.sleep(1.5)
        ok &= check(state(host)[2] == 1, "the joiner can't change the host's switch")
        # Level select: the host chooses player 2 and Atlantis 1, and Go.
        click(display, host, hwid, "player")
        time.sleep(0.5)
        shot(display, hwid, "cheats-host-2-players")
        ok &= check(click(display, host, hwid, "player 2"), "the list of players has the joiner")
        # A spell is each player's own: HERCULES for the joiner alone, on and off again.
        time.sleep(0.5)
        click(display, host, hwid, "cheat 16")
        ok &= check(wait_state(joiner, lambda s: s[0] & 0x10000) and not state(host)[0] & 0x10000,
                    "the host's HERCULES for the joiner is on for the joiner alone")
        time.sleep(0.5)
        click(display, host, hwid, "cheat 16")
        ok &= check(wait_state(joiner, lambda s: not s[0] & 0x10000), "a second click turns it off again")
        click(display, host, hwid, "level")
        time.sleep(0.5)
        shot(display, hwid, "cheats-host-3-levels")
        ok &= check(click(display, host, hwid, "level 10"), "the list of levels has Atlantis 1")
        time.sleep(0.5)
        click(display, host, hwid, "go")
        ok &= check(wait_level(joiner, 10, 60), "Go sends the joiner to level 10")
        time.sleep(3)
        ok &= check(level_now(host)[0] == 0, "the host stays in the hub")
        ok &= check(wait_state(joiner, lambda s: s[1] == 0x3000040 and s[2] == 1, 30),
                    "the session's cheats hold in the joiner's new level")
        shot(display, hwid, "cheats-host-4-sent")
        shot(display, jwid, "cheats-joiner-3-sent")
        # Back to the hub. With OPEN PORTALS on, the hub is its last stage, level 7.
        click(display, host, hwid, "hub")
        ok &= check(wait_level(joiner, 7, 60), "To the hub sends the joiner to the hub with every portal open")
        # Everyone to Atlantis 1.
        click(display, host, hwid, "player")
        time.sleep(0.5)
        click(display, host, hwid, "player everyone")
        time.sleep(0.5)
        click(display, host, hwid, "go")
        ok &= check(wait_level(joiner, 10, 60) and wait_level(host, 10, 60), "Go sends everyone to level 10")
        time.sleep(4)
        shot(display, hwid, "cheats-host-5-everyone")
        shot(display, jwid, "cheats-joiner-4-everyone")
        # The moves between levels bring no notice of their own.
        ok &= check(host.log().count("Cheats for everyone on") == 1 and joiner.log().count("Cheats for everyone on") == 1
                    and "Cheats for everyone off" not in host.log() + joiner.log(),
                    "one notice of Cheats for everyone on each machine")
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
    finally:
        host.stop()
        joiner.stop()
    return ok


def press(display, program, *keys):
    """Keys held long enough for the game's frames to see them, in the program's window."""
    env = dict(os.environ, DISPLAY=display)
    wid = window_of(program.proc.pid, display)
    xdo(display, "windowraise", wid)
    xdo(display, "windowfocus", "--sync", wid)
    time.sleep(0.3)
    for key in keys:
        startscreen.hold(env, key)


def open_pause(display, program, *keys):
    """Start opens the program's pause menu. Its pane fades in over 12 game frames and takes no press until then:
    the keys that follow wait for the log's "takes input"."""
    seen = program.log().count("menu test: the pause menu takes input")
    press(display, program, "Return")
    end = time.time() + 10
    while time.time() < end and program.log().count("menu test: the pause menu takes input") <= seen:
        time.sleep(0.1)
    press(display, program, *keys)


def pause_levels(args, work, display):
    ok = True
    flag = os.path.join(work, "open-cheats")
    size = {"WEEMITT_WINDOW_SIZE": "640x480", "G64_TEST_MENU_LOG": "1"}
    host, joiner = meet(args, work, display,
                        dict({"G64_LAUNCHER_START": "2", "SDL_VIDEO_WINDOW_POS": "0,0", "G64_TEST_OPEN_CHEATS": flag},
                             **size),
                        dict({"SDL_VIDEO_WINDOW_POS": "640,0"}, **size), "pause")
    if not host:
        return check(False, "the host gets a room code")
    try:
        ok &= check(joiner.wait_for(r"player 2 of", 90, "log") is not None, "the game starts with two players")
        ok &= check(wait_level(host, 0, 60) and wait_level(joiner, 0, 60), "both play in the hub")
        time.sleep(3)
        hwid = window_of(host.proc.pid, display)
        jwid = window_of(joiner.proc.pid, display)
        # The joiner: Start, then down three times. Level select is gray: the second down goes past it to Settings,
        # and the third to Custom, which a joiner can open to see the host's values.
        open_pause(display, joiner, "Down")
        settle(1)
        shot(display, jwid, "pause-joiner-gray")
        press(display, joiner, "Down", "Down")
        ok &= check(joiner.wait_for(r"menu test: the pause menu is at Checkpoint\n(.|\n)*"
                                    r"menu test: the pause menu is at Settings\n(.|\n)*"
                                    r"menu test: the pause menu is at Custom\n", 10, "log") is not None,
                    "the joiner's Level select is gray, and down goes past it")
        ok &= check("the level list is open" not in joiner.log(), "the joiner can't open the level list")
        press(display, joiner, "x")
        # The host: Start, down twice to Level select, A. The list opens on the hub's first stage (row 1).
        open_pause(display, host, "Down", "Down")
        ok &= check(host.wait_for(r"menu test: the pause menu is at Level select\n", 10, "log") is not None,
                    "the host's Level select can be chosen")
        press(display, host, "c")
        ok &= check(host.wait_for(r"menu test: the level list is open at row 1\n", 10, "log") is not None,
                    "the list opens at the host's level, the hub's first stage")
        press(display, host, *(["Down"] * 10))
        ok &= check(host.wait_for(r"menu test: the level list is at row 11\n", 10, "log") is not None,
                    "down ten times reaches Atlantis 1")
        settle(1)
        shot(display, hwid, "pause-host-levels")
        press(display, host, "c")
        ok &= check(host.wait_for(r"menu test: level select sends this player to level 10\n", 10, "log") is not None,
                    "A picks Atlantis 1")
        ok &= check(wait_level(host, 10, 60), "the host goes to level 10")
        time.sleep(3)
        ok &= check(level_now(joiner)[0] == 0, "the joiner stays in the hub")
        # The mouse: Start, then a left click on Exit (the last of the host's six rows, 178 of the picture's 240
        # high) opens its list, and a left click on Back to the hub (its second of four rows, 114 high) picks it. A
        # right click closes the menu.
        open_pause(display, host)
        settle(1)
        xdo(display, "mousemove", "--window", hwid, "320", "356")
        settle(1)
        xdo(display, "click", "1")
        ok &= check(host.wait_for(r"menu test: the mouse in the pause menu: 1 at 160 178\n(.|\n)*"
                                  r"menu test: the pause menu shows Exit\n", 10, "log") is not None,
                    "a left click on Exit opens its list")
        settle(1)
        xdo(display, "mousemove", "--window", hwid, "320", "228")
        settle(1)
        shot(display, hwid, "pause-host-mouse")
        xdo(display, "click", "1")
        ok &= check(host.wait_for(r"menu test: the mouse in the pause menu: 1 at 160 114\n", 10, "log") is not None,
                    "a left click in the pause menu, at Back to the hub")
        ok &= check(wait_level(host, 0, 60), "the click sends the host back to the hub")
        time.sleep(2)
        open_pause(display, host)
        settle(1)
        xdo(display, "click", "3")
        ok &= check(host.wait_for(r"menu test: the mouse in the pause menu: 2 at(.|\n)*"
                                  r"menu test: the pause menu is closed\n", 10, "log") is not None,
                    "a right click closes the pause menu")
        # The host lets everyone: the joiner's Level select can be chosen now.
        with open(flag, "w") as f:
            f.write("1\n")
        ok &= check(host.wait_for(r"menu test: the host lets everyone use cheats", 20, "log") is not None,
                    "the host lets everyone use cheats")
        time.sleep(3)
        open_pause(display, joiner, "Down", "Down")
        ok &= check(joiner.wait_for(r"menu test: the pause menu is at Level select\n", 10, "log") is not None,
                    "the joiner's Level select can be chosen now")
        press(display, joiner, "c", *(["Down"] * 10))
        settle(1)
        shot(display, jwid, "pause-joiner-levels")
        press(display, joiner, "c")
        ok &= check(wait_level(joiner, 10, 60), "the joiner goes to level 10")
        time.sleep(4)
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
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
    p.add_argument("--round", type=int, default=0, help="1, 2, 3 or 4 for one round; 0 for all")
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    p.add_argument("--display", help="an X display that is running, such as :201; without it Xvfb starts one")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("cheats_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("cheats_window: skipped, no %s" % tool)
            return
    SHOTS = args.shots
    if SHOTS:
        os.makedirs(SHOTS, exist_ok=True)
    work = tempfile.mkdtemp(prefix="cheatswindow-")
    xvfb = None
    display = args.display
    if not display:
        rd, wr = os.pipe()
        # Xvfb writes its number to the pipe again each time it resets, and stops when it can't. The pipe stays open
        # until the test ends, and -noreset keeps it from resetting when the programs leave for a moment.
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
            ok &= start_level(args, work, display)
        if args.round in (0, 2):
            ok &= cheats(args, work, display)
        if args.round in (0, 3):
            ok &= pack_level(args, work, display)
        if args.round in (0, 4):
            ok &= pause_levels(args, work, display)
    finally:
        lobby.terminate()
        lobby.wait()
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("cheats_window: the logs are in %s" % work)
    print("cheats_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
