#!/usr/bin/env python3
"""Back to the lobby in the real window, under Xvfb.

A host and two joiners meet through a lobby on this machine and play. The host and the first joiner come from the
start screen; the second joiner joins from the command line (--online-join). The host opens the pause menu with the keys of the pad as xdotool gives
them, goes down to Back to the lobby, and answers its question: No first, then Yes, with the controller's A held
through the start screen's first frames (G64_TEST_HOLD_A). The host and the first joiner go
back to the start screen's waiting page with the same session: the host to HOSTING, the joiner to JOINING. The
joiner from the command line has no start screen to go back to: it leaves, as Leave does. A third player who
didn't play the first game joins the waiting room from the start screen. The A held through Yes doesn't press a bar:
the host stays on HOSTING. With the players in, the host chooses the pack Flood on HOSTING's PACK bar (its start
level, Atlantis 1, comes on the LEVEL bar), and both joiners download it from their JOINING pages. The host opens
CUSTOM and sets GRAVITY from 1.25X, set in the first game's pause menu, to 1.5X. The joiners' JOINING pages show the
pack, the level and the option. The host presses START NOW, with Enter held for a quarter of a second: the pause menu
must stay shut. All three play the new game from
power-on in level 10, with Flood's script and the option.

Before that, a game hosted from the start screen for 2 players, with the pack Tag: the joiner fills the room, and
nothing starts. Both wait on their pages for 5 seconds. The joiner's JOINING page shows the NEXT GAME panel. The host
then moves the LEVEL bar to Atlantis 1, and the joiner's panel shows it. The host's Escape asks "Leave?", and No and
a second Escape each give the LEVEL bar back. START NOW starts the game in Atlantis 1 for both. The host changes
Tag's ROUND TIME in the pause menu's Mod options and goes back to the lobby, while the joiner presses A again and
again: the joiner stays in the room, and OPTIONS shows the new ROUND TIME.

Every program must end each game with 0 desyncs, and the host with 0 hash mismatches.

    tests/rom/lobby_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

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
import cheats_window
import startscreen
from cheats_window import clean_end, open_pause, press, wait_level, window_of
from startscreen import Program, check


def tap(display, program, *keys):
    """Keys pressed one by one in the program's window, as the start screen takes them: each press is one step."""
    env = dict(os.environ, DISPLAY=display)
    wid = window_of(program.proc.pid, display)
    subprocess.run(["xdotool", "windowraise", wid], env=env, stderr=subprocess.DEVNULL)
    subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env, stderr=subprocess.DEVNULL)
    time.sleep(0.5)
    # A key that no bar takes first: the first key after the focus can be lost.
    for key in ("w",) + keys:
        subprocess.run(["xdotool", "key", key], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.4)


def to_bar(display, program, label, key="Down", most=14):
    """Moves the chosen bar of a waiting page with key until it is label (the log's "start screen bar")."""
    for _ in range(most):
        bars = re.findall(r"start screen bar: (.*)\n", program.text())
        if bars and bars[-1] == label:
            return True
        tap(display, program, key)
    bars = re.findall(r"start screen bar: (.*)\n", program.text())
    return bool(bars) and bars[-1] == label


def downloaded(program, name, seconds):
    """1 once the program's output or log says that it downloaded the pack name."""
    end = time.time() + seconds
    line = 'downloaded the level pack "%s"' % name
    while time.time() < end:
        if line in program.text() or line in program.log():
            return True
        time.sleep(0.3)
    return False


def step_until(display, program, key, pattern, most=12):
    """Presses key until the program's output has pattern after the presses began. After the first press the window
    keeps its focus: the presses come 0.3 seconds apart, well inside the PACK bar's settle time."""
    env = dict(os.environ, DISPLAY=display)
    start = len(program.text())
    for n in range(most):
        if re.search(pattern, program.text()[start:]):
            return True
        if n == 0:
            tap(display, program, key)
        else:
            subprocess.run(["xdotool", "key", key], env=env, stderr=subprocess.DEVNULL)
            time.sleep(0.3)
    return re.search(pattern, program.text()[start:]) is not None


def full_room(args, work, display):
    """A full room waits for START NOW, and the host changes the level in the meantime. After the game, the lobby keeps
    the joiner and the pack's option."""
    ok = True
    size = {"WEEMITT_WINDOW_SIZE": "640x480", "G64_TEST_MENU_LOG": "1"}
    holdA = os.path.join(work, "full-hold-a")
    host = Program(args, work, "full-host", display, dict({"G64_LAUNCHER_AUTO": "host", "SDL_VIDEO_WINDOW_POS": "0,0"},
                                                          **size),
                   ["--name", "HOSTY", "--players", "2", "--pack", "packs-extra/tag"])
    m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
    if not m:
        print(host.text()[-2000:])
        host.stop()
        return check(False, "the host gets a room code")
    joiner = Program(args, work, "full-join", display,
                     dict({"G64_LAUNCHER_AUTO": "join:" + m.group(1), "SDL_VIDEO_WINDOW_POS": "640,0",
                           "G64_LAUNCHER_PACK": "yes", "G64_TEST_HOLD_A": holdA}, **size),
                     ["--name", "BUDDY"])
    try:
        ok &= check(host.wait_for(r"start screen note: 2 of 2 players are in\n", 60) is not None,
                    "the joiner fills the host's room")
        ok &= check(joiner.wait_for(r"start screen next game: level 0, ", 30) is not None,
                    "the joiner's JOINING page shows the NEXT GAME panel")
        time.sleep(5)
        ok &= check(not re.search(r"player \d of 2", host.text() + host.log() + joiner.text() + joiner.log()),
                    "a full room doesn't start before START NOW")
        ok &= check(joiner.proc.poll() is None and "Waiting for the host to start" in joiner.text(),
                    "the joiner still waits on JOINING")
        # LEVEL ten steps on: Atlantis 1, level 10.
        ok &= check(to_bar(display, host, "LEVEL"), "HOSTING has a LEVEL bar before the first game")
        tap(display, host, *(["Right"] * 10))
        ok &= check(joiner.wait_for(r"start screen next game: level 10, ", 30) is not None,
                    "the joiner's NEXT GAME panel shows the new level")
        ok &= check(not re.search(r"player \d of 2", host.text() + host.log()), "the room still waits")
        for answer, how in (("Return", "No"), ("Escape", "a second Escape")):
            asked = len(host.text())
            tap(display, host, "Escape")
            ok &= check(re.search(r"start screen bar: NO\n", host.text()[asked:]) is not None, "Escape asks first")
            tap(display, host, answer)
            ok &= check(re.findall(r"start screen bar: (.*)\n", host.text())[-1:] == ["LEVEL"],
                        "%s goes back to LEVEL" % how)
        ok &= check(to_bar(display, host, "START NOW", "Up"), "back up to START NOW")
        tap(display, host, "Return")
        ok &= check(host.wait_for(r"player 1 of 2, level 10,", 90, "log") is not None and
                    joiner.wait_for(r"player 2 of 2, level 10,", 90, "log") is not None,
                    "START NOW starts the game in level 10 for both")
        ok &= check(wait_level(host, 10, 60) and wait_level(joiner, 10, 60), "both play in level 10")
        time.sleep(8)
        open_pause(display, host)
        for _ in range(8):
            if host.log().rfind("the pause menu is at Mod options") > host.log().rfind("the pause menu takes input"):
                break
            press(display, host, "Down")
        press(display, host, "c", "Right", "Right")
        ok &= check(host.wait_for(r"menu test: the pause menu is at ROUND TIME 5 MIN\n", 10, "log") is not None,
                    "the host changes Tag's ROUND TIME during the game")
        press(display, host, "x", "x")
        time.sleep(2)
        open_pause(display, host, "Up", "c", "Down", "c", "Up", "c")
        left = len(joiner.text())
        for _ in range(12):
            open(holdA, "w").close()
            time.sleep(0.15)
            os.remove(holdA)
            time.sleep(0.35)
        ok &= check(host.wait_for(r"start screen: back in the lobby, hosting\n", 30) is not None and
                    joiner.wait_for(r"start screen: back in the lobby, joining\n", 30) is not None,
                    "both go back to the lobby")
        ok &= check("start screen page: JOIN GAME" not in joiner.text()[left:],
                    "a joiner who still presses A stays in the lobby")
        ok &= check(to_bar(display, host, "OPTIONS"), "HOSTING has an OPTIONS bar")
        tap(display, host, "Return", "Right")
        ok &= check(host.wait_for(r"start screen option: Tag: ROUND TIME 6 MIN\n", 10) is not None,
                    "ROUND TIME goes on from the game's 5 minutes to 6")
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
    finally:
        host.stop()
        joiner.stop()
    return ok


def back_to_lobby(args, work, display):
    ok = True
    size = {"WEEMITT_WINDOW_SIZE": "640x480", "G64_TEST_MENU_LOG": "1"}
    holdA = os.path.join(work, "hold-a")
    host = Program(args, work, "lobby-host", display,
                   dict({"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "3", "SDL_VIDEO_WINDOW_POS": "0,0",
                         "G64_TEST_HOLD_A": holdA}, **size),
                   ["--name", "HOSTY", "--players", "4"])
    m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
    if not m:
        print(host.text()[-2000:])
        host.stop()
        return check(False, "the host gets a room code")
    joiner = Program(args, work, "lobby-join", display,
                     dict({"G64_LAUNCHER_AUTO": "join:" + m.group(1), "SDL_VIDEO_WINDOW_POS": "640,0"}, **size),
                     ["--name", "BUDDY"])
    direct = Program(args, work, "lobby-direct", display, dict({"SDL_VIDEO_WINDOW_POS": "640,480"}, **size),
                     ["--name", "DIRECT", "--online-join", m.group(1)])
    third = None
    try:
        ok &= check(joiner.wait_for(r"player \d of 4", 90, "log") is not None and
                    direct.wait_for(r"player \d of 4", 90, "log") is not None, "the game starts with three players")
        ok &= check(wait_level(host, 0, 60) and wait_level(joiner, 0, 60) and wait_level(direct, 0, 60),
                    "all three play in the hub")
        time.sleep(3)
        # The joiner's Exit has no Back to the lobby: from Continue, up goes round to Exit, the last row. A opens its
        # list at Back to the hub, and down goes straight to Leave.
        open_pause(display, joiner, "Up", "c", "Down")
        ok &= check(joiner.wait_for(r"menu test: the pause menu shows Exit\n(.|\n)*"
                                    r"menu test: the pause menu is at Back to the hub\n(.|\n)*"
                                    r"menu test: the pause menu is at Leave\n", 10, "log") is not None,
                    "the joiner's pause menu has no Back to the lobby")
        press(display, joiner, "x", "x")
        # The host's Custom during the game: down to Custom, A opens its list at GRAVITY, right changes it. B goes
        # back to the rows, up goes back to Continue, and B closes the menu.
        open_pause(display, host, "Down", "Down", "Down", "Down")
        ok &= check(host.wait_for(r"menu test: the pause menu is at Custom\n", 10, "log") is not None,
                    "the host's pause menu has Custom")
        press(display, host, "c")
        ok &= check(host.wait_for(r"menu test: the pause menu is at GRAVITY 1X\n", 10, "log") is not None,
                    "Custom opens at GRAVITY")
        press(display, host, "Right")
        ok &= check(host.wait_for(r"custom option GRAVITY is 1.25X\n", 10, "log") is not None,
                    "the host changes GRAVITY during the game")
        press(display, host, "x", "Up", "Up", "Up", "Up", "x")
        time.sleep(2)
        # The host: Start, up to Exit, A opens its list, down to Back to the lobby, A asks, and A again answers No
        # (chosen at first).
        open_pause(display, host, "Up", "c", "Down")
        ok &= check(host.wait_for(r"menu test: the pause menu is at Back to the lobby\n", 10, "log") is not None,
                    "the host's pause menu has Back to the lobby")
        press(display, host, "c")
        ok &= check(host.wait_for(r"menu test: the pause menu asks Back to the lobby\?\n", 10, "log") is not None,
                    "Back to the lobby asks first")
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-ask")
        press(display, host, "c")
        time.sleep(2)
        ok &= check("back to the lobby" not in host.log(), "No keeps the game")
        # The menu stays at the row: A asks again, up chooses Yes, and the controller's A, held as a person holds it,
        # answers.
        press(display, host, "c", "Up")
        open(holdA, "w").close()
        time.sleep(0.6)
        os.remove(holdA)
        ok &= check(host.wait_for(r"start screen: back in the lobby, hosting\n", 30) is not None,
                    "the host goes back to its HOSTING page")
        ok &= check(joiner.wait_for(r"start screen: back in the lobby, joining\n", 30) is not None,
                    "the joiner goes back to its JOINING page")
        try:
            code = direct.proc.wait(30)
        except subprocess.TimeoutExpired:
            code = None
        ok &= check(code == 0, "the joiner from the command line leaves")
        ok &= check(host.wait_for(r"back in the lobby, hosting\n(.|\n)*start screen note: 2 of 4 players are in\n", 30)
                    is not None,
                    "the first joiner is in the host's waiting room again, and the other's place is free")
        third = Program(args, work, "lobby-third", display,
                        dict({"G64_LAUNCHER_AUTO": "join:" + m.group(1), "SDL_VIDEO_WINDOW_POS": "320,480"}, **size),
                        ["--name", "THIRD"])
        ok &= check(host.wait_for(r"back in the lobby, hosting\n(.|\n)*start screen note: 3 of 4 players are in\n", 60)
                    is not None,
                    "a third player joins the waiting room")
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-hosting")
        cheats_window.shot(display, window_of(joiner.proc.pid, display), "lobby-joining")
        first = host.log()
        firstOut = host.text()
        lobbyAt = first.rfind("back to the lobby")
        ok &= check(lobbyAt >= 0 and "player 1 of 4" not in first[lobbyAt:],
                    "the A held through Yes doesn't start a game: the host waits on HOSTING")
        joinFirst = {"BUDDY": len(joiner.log()), "THIRD": len(third.log())}
        # The change made during the game is the next game's: the joiner's NEXT GAME panel shows it.
        ok &= check(joiner.wait_for(r"back in the lobby, joining\n(.|\n)*"
                                    r"start screen next game: [^\n]*GRAVITY 1.25X\n", 30) is not None,
                    "the GRAVITY changed during the game stays for the next game")
        # HOSTING's bars in the lobby: COPY CODE, START NOW (chosen at first), CANCEL, LEVEL, PACK, then the rules
        # and CUSTOM. PACK goes through the packs to Flood, whose start level comes on the LEVEL bar.
        ok &= check(to_bar(display, host, "PACK"), "HOSTING has a PACK bar in the lobby")
        ok &= check(step_until(display, host, "Right", r"start screen choice: Flood\n"), "the host chooses Flood")
        ok &= check(host.wait_for(r"start screen choice: Flood\n(.|\n)*start screen session pack: Flood\n"
                                  r"start screen level: 10\n", 10) is not None,
                    "Flood's start level, Atlantis 1, comes on the LEVEL bar")
        for name, who in (("BUDDY", joiner), ("THIRD", third)):
            ok &= check(who.wait_for(r"start screen pack offer: Flood\n", 30) is not None,
                        "%s is asked about Flood" % name)
            ok &= check("start screen pack offer: Clones" not in who.text(),
                        "%s isn't asked about the pack that the bar passed" % name)
            tap(display, who, "Return")
        # The log file of a player who hasn't played yet starts with the game: before it, the lines go to the output.
        ok &= check(downloaded(joiner, "Flood", 60) and downloaded(third, "Flood", 60),
                    "both joiners download Flood in the waiting room")
        ok &= check(host.wait_for(r"start screen choice: Flood\n(.|\n)*start screen players: HOSTY, \w+, \w+\n", 30)
                    is not None, "both joiners are in the room again once they have the pack")
        # CUSTOM: GRAVITY one step up, then B back to HOSTING.
        ok &= check(to_bar(display, host, "CUSTOM"), "HOSTING has a CUSTOM bar in the lobby")
        tap(display, host, "Return")
        ok &= check(host.wait_for(r"start screen custom page: HOST GAME\n", 10) is not None,
                    "CUSTOM opens from HOSTING")
        ok &= check(host.wait_for(r"start screen page: CUSTOM\nstart screen rows: DEFAULTS, ", 10) is not None,
                    "CUSTOM from HOSTING has no START or PLAY: HOSTING's START NOW starts the game")
        ok &= check(to_bar(display, host, "GRAVITY"), "CUSTOM has GRAVITY")
        tap(display, host, "Right")
        ok &= check(host.wait_for(r"start screen custom: GRAVITY 1.5X\n", 10) is not None,
                    "GRAVITY goes on from the game's 1.25X to 1.5X")
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-custom")
        tap(display, host, "Escape")
        ok &= check(host.wait_for(r"start screen custom: GRAVITY 1.5X\n(.|\n)*start screen bar: CUSTOM\n", 10)
                    is not None, "B goes back to HOSTING at CUSTOM")
        for name, who in (("BUDDY", joiner), ("THIRD", third)):
            ok &= check(who.wait_for(r"start screen next game: level 10, pack Flood, balls \w+, GRAVITY 1.5X\n", 30)
                        is not None, "%s's JOINING page shows the pack, the level and GRAVITY" % name)
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-level")
        cheats_window.shot(display, window_of(joiner.proc.pid, display), "lobby-next-game")
        ok &= check(to_bar(display, host, "START NOW", "Up"), "back up to START NOW")
        # START NOW with Enter held as a person holds it: the game must not take that Enter as Start.
        env = dict(os.environ, DISPLAY=display)
        subprocess.run(["xdotool", "keydown", "Return"], env=env, stderr=subprocess.DEVNULL)
        time.sleep(0.25)
        subprocess.run(["xdotool", "keyup", "Return"], env=env, stderr=subprocess.DEVNULL)
        ok &= check(joiner.wait_for(r"player \d of 4, level 10,", 90, "log") is not None,
                    "the joiner plays the new game in level 10")
        ok &= check(host.wait_for(r"player 1 of 4, level 10,", 90, "log") is not None,
                    "the host plays the new game in level 10")
        ok &= check(third.wait_for(r"player \d of 4, level 10,", 90, "log") is not None,
                    "the third player plays the new game in level 10")
        ok &= check(wait_level(host, 10, 60) and wait_level(joiner, 10, 60) and wait_level(third, 10, 60),
                    "all three play in level 10")
        ok &= check(host.log()[len(first):].count("build ") == 1, "the host built the new game once")
        for name, who, at in (("HOSTY", host, len(first)), ("BUDDY", joiner, joinFirst["BUDDY"]),
                              ("THIRD", third, joinFirst["THIRD"])):
            again = who.log()[at:]
            ok &= check('level pack "Flood" is a script' in again and "custom options: gravity=150" in again,
                        "%s's new game has Flood's script and GRAVITY 1.5X" % name)
        time.sleep(2)
        ok &= check("the pause menu is open" not in host.text()[len(firstOut):],
                    "the Enter held on START NOW doesn't open the pause menu")
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-again-host")
        time.sleep(8)
        ok &= check(clean_end(host) and clean_end(joiner, False) and clean_end(third, False),
                    "no desync and no hash mismatch in the new game")
    finally:
        host.stop()
        joiner.stop()
        direct.stop()
        if third:
            third.stop()
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--shots")
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    p.add_argument("--display", help="an X display that is running, such as :201; without it Xvfb starts one")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("lobby_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("lobby_window: skipped, no %s" % tool)
            return
    cheats_window.SHOTS = args.shots
    if args.shots:
        os.makedirs(args.shots, exist_ok=True)
    work = tempfile.mkdtemp(prefix="lobbywindow-")
    xvfb = None
    display = args.display
    if not display:
        rd, wr = os.pipe()
        # Xvfb writes its number to the pipe; -noreset keeps it from resetting when the programs leave for a moment.
        xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"],
                                pass_fds=(wr,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(wr)
        display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    try:
        time.sleep(1)
        ok &= full_room(args, work, display)
        ok &= back_to_lobby(args, work, display)
    finally:
        lobby.terminate()
        lobby.wait()
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("lobby_window: the logs are in %s" % work)
    print("lobby_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
