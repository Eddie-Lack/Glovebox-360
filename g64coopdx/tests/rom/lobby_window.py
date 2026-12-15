#!/usr/bin/env python3
"""Back to the lobby in the real window, under Xvfb.

A host and two joiners meet through a lobby on this machine and play. The host and the first joiner come from the
start screen; the second joiner joins from the command line (--online-join). The host opens the pause menu with the keys of the pad as xdotool gives
them, goes down to Back to the lobby, and answers its question: No first, then Yes. The host and the first joiner go
back to the start screen's waiting page with the same session: the host to HOSTING, the joiner to JOINING. The
joiner from the command line has no start screen to go back to: it leaves, as Leave does. A third player who
didn't play the first game joins the waiting room from the start screen. The host chooses Atlantis 1 on the page's
LEVEL bar and presses START NOW, with Enter held for a quarter of a second: the pause menu must stay shut. All three play the new game from power-on in level 10.

Every program must end each game with 0 desyncs, and the host with 0 hash mismatches.

    tests/rom/lobby_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

It needs the ROM, Xvfb and xdotool, and skips without them. --shots keeps pictures of each step in DIR.
"""
import argparse
import os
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


def back_to_lobby(args, work, display):
    ok = True
    size = {"WEEMITT_WINDOW_SIZE": "640x480", "G64_TEST_MENU_LOG": "1"}
    host = Program(args, work, "lobby-host", display,
                   dict({"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "3", "SDL_VIDEO_WINDOW_POS": "0,0"}, **size),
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
        # The joiner's Exit has no Back to the lobby: from Resume, up goes round to Exit, the last row. A opens its
        # list at Back to the hub, and down goes straight to Leave.
        open_pause(display, joiner, "Up", "c", "Down")
        ok &= check(joiner.wait_for(r"menu test: the pause menu shows Exit\n(.|\n)*"
                                    r"menu test: the pause menu is at Back to the hub\n(.|\n)*"
                                    r"menu test: the pause menu is at Leave the online game\n", 10, "log") is not None,
                    "the joiner's pause menu has no Back to the lobby")
        press(display, joiner, "x", "x")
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
        # The menu stays at the row: A asks again, up chooses Yes, A answers.
        press(display, host, "c", "Up", "c")
        ok &= check(host.wait_for(r"start screen: back in the lobby, hosting\n", 30) is not None,
                    "the host goes back to its HOSTING page")
        ok &= check(joiner.wait_for(r"start screen: back in the lobby, joining\n", 30) is not None,
                    "the joiner goes back to its JOINING page")
        ok &= check(joiner.wait_for(r"start screen players: HOSTY, (.*, )?BUDDY", 10) is not None,
                    "the joiner's JOINING page lists the host and itself")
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
        # HOSTING's rows in the lobby: COPY CODE, START NOW (chosen at first), CANCEL and LEVEL. Down twice is LEVEL,
        # ten levels on is Atlantis 1, and up twice is START NOW.
        tap(display, host, "Down", "Down", *(["Right"] * 10))
        cheats_window.settle(1)
        cheats_window.shot(display, window_of(host.proc.pid, display), "lobby-level")
        tap(display, host, "Up", "Up")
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
