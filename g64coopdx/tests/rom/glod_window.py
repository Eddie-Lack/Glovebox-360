#!/usr/bin/env python3
"""Glod's tournament pages in the real window, under Xvfb (docs/podrace/plan.md, milestone 6).

The Glod pack goes in the program's own packs folder. The start screen goes SINGLEPLAYER, GLOD, SLOT 1, types a name,
TOURNAMENT, and buys THRUSTERS grade 2. RACE starts the first race of the first circuit with the
throttle held. The program comes back to the start screen on the race's results, and NEXT goes to the garage. Then a
time trial of three laps: its results have a best time, its ghost is kept, and the next run races the ghost. The slot is
in glod.sav, and glod-slot.txt keeps the slot for online games.

Then the program hosts a game alone with the pack Glod through a lobby on this machine: its pick from that slot goes
to the host, and the host takes it (milestone 8).

    tests/rom/glod_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR]

It needs the ROM, Xvfb and xdotool, and skips without them.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import LOBBY_PORT, RELAY_PORT, Program, check

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

W = ["w"] * 4
# The first visit. SINGLEPLAYER's first bar is NEW GAME: up goes round to OPTIONS, and GLOD is above it. A new slot
# opens on its modes: TOURNAMENT is the first. The garage's bars that can be chosen: RACE, DIFFICULTY, the circuit, the
# split, RACER, PARTS, JUNKYARD. The money left doesn't pay a helper: HELPERS is gray.
FIRST = (["w"] * 40 + ["a"] + W + ["up", "up", "a"] + W + ["a"] + W + ["t:ACE"] + W + ["down", "a"] + W + ["a"] + W +
         ["down"] * 5 + ["a"] + W + ["a"] + W + ["a"] + W + ["b"] + W + ["b"] + W + ["up"] * 5 + ["a"])
# Back from the race: NEXT goes to the garage, B to the modes, and TIME TRIAL's setup races its three laps on the next
# track: the race of the tournament may have set a better time on the first. Up goes round to RACE.
SECOND = ["w"] * 12 + ["a"] + W + ["b"] + W + ["down", "down", "a"] + W + ["right"] + W + ["up", "a"]
# Back from the time trial: NEXT goes to the setup, and up goes round to RACE: the run again, with its ghost.
THIRD = ["w"] * 12 + ["a"] + W + ["up", "a"]
# Back from it: NEXT, then B to the modes (TIME TRIAL chosen), LAST GLOVE and back, and down to CODES. Two codes: GARIB RAIN (the money) and
# IRON GLOVE (a cheat). CHEATS then shows below CODES, and its INVINCIBLE is turned on.
FOURTH = (["w"] * 12 + ["a"] + W + ["b"] + W + ["down"] * 3 + ["a"] + W + ["b"] + W + ["down"] * 2 + ["a"] + W +
          ["t:GARIB RAIN"] + W + ["down", "a"] + W +
          ["a"] + W + ["t:IRON GLOVE"] + W + ["down", "a"] + W + ["down", "a"] + W + ["a"] + W + ["w"] * 8)


def pages(text):
    return re.findall(r"start screen page: ([^\n]*)\nstart screen rows: ([^\n]*)\n", text)


def rows_of(found, page):
    for p, rows in found:
        if p == page:
            return rows.split(", ")
    return None


def run(args, work, display):
    ok = True
    home = os.path.join(work, "glod")
    folder = os.path.join(home, "g64coopdx", "Glover")
    shutil.copytree(os.path.join(ROOT, "packs-extra", "glod"), os.path.join(folder, "packs", "glod"))
    env = {"G64_LAUNCHER_KEYS": ";".join(",".join(v) for v in (FIRST, SECOND, THIRD, FOURTH)), "G64_TEST_MENU_LOG": "1",
           # The throttle, and the pause menu for a moment in each race. The race stands still meanwhile. A button held
           # as the menu closes counts once it was let go.
           "G64_TEST_INPUT": "1-199:8000:0:0;200-200:9000:0:0;220-99999:8000:0:0", "G64_TEST_PAUSE_HOLD": "30",
           "WEEMITT_WINDOW_SIZE": "640x480"}
    if args.shots:
        env["G64_TEST_SHOTS"] = os.path.join(args.shots, "glod-") + ":300,1500,2600"
    one = Program(args, work, "glod", display, env, [])
    try:
        ok &= check(one.wait_for(r"start screen page: GLOD RESULT\nstart screen rows: [^\n]*\n", 900) is not None,
                    "the race runs to its end and the start screen opens on its results")
        ok &= check(one.wait_for(r"start screen page: GLOD RESULT\n[\s\S]*start screen page: GLOD SETUP\n"
                                 r"[\s\S]*start screen page: GLOD RESULT\n", 1500) is not None,
                    "the time trial runs to its end")
        ok &= check(one.wait_for(r"ghost of \d+ frames", 300, "log") is not None, "the next run races its ghost")
        ok &= check(one.wait_for(r"start screen: Glod code 9\n[\s\S]*start screen: Glod code 4\n", 600) is not None,
                    "CODES takes GARIB RAIN and IRON GLOVE")
        ok &= check(one.wait_for(r"start screen page: GLOD CHEATS\nstart screen rows: INVINCIBLE\n", 120) is not None,
                    "CHEATS shows the cheat found")
        text = one.text()
    finally:
        one.stop()
    found = pages(text)
    ok &= check(re.search(r"start screen scroll: up 1 down \d\n[\s\S]*start screen scroll: up 0 down 1\n"
                          r"start screen row 1: RACE\n", text.partition("start screen page: GLOD RESULT")[0]) is not None,
                "up to RACE shows the garage's first row, the money, again")
    ok &= check(re.search(r"start screen page: GLOD SETUP\nstart screen rows: .*\nstart screen row \d+: .*\n(?:start screen "
                          r"(?!page).*\n|(?!start screen).*\n)*start screen page: GLOD MODES\nstart screen rows: .*\n"
                          r"start screen row 5: LAST GLOVE\n", text) is not None,
                "back from LAST GLOVE's setup, LAST GLOVE is chosen")
    ok &= check("start screen pointer: the mouse" not in text, "with no mouse the pointer stands at the chosen row")
    ok &= check([p for p, _ in found[:10]] == ["MAIN", "SINGLEPLAYER", "GLOD", "GLOD NAME", "GLOD MODES", "GLOD GARAGE",
                                             "GLOD PARTS", "GLOD LINE", "GLOD PARTS", "GLOD GARAGE"],
                "SINGLEPLAYER's GLOD, a slot, its name, its modes, the garage, PARTS and a line")
    menus = re.findall(r"the pause menu's rows: (.*)\n", text)
    ok &= check(menus[:1] == ["Continue, Settings, Menu, Exit"] and "the pause menu's ways out: Leave\n" in text,
                "a race of the tournament has no way to another track or to other rules (%s)" % menus[:1])
    ok &= check(len(menus) > 1 and "Level select" in menus[1] and "Mod options" in menus[1] and
                "Checkpoint" not in menus[1], "a time trial has both, and no Checkpoint (%s)" % menus[1:2])
    ok &= check("Back to the hub" not in text, "no race has a way to the hub")
    rows = rows_of(found, "GLOD MODES")
    ok &= check(rows == ["TOURNAMENT", "FREE PLAY", "TIME TRIAL", "GARIB DASH", "BALL RUN"],
                "a slot's modes (%s)" % rows)
    rows = rows_of(found, "GLOD SETUP")
    ok &= check(rows is not None and rows[:3] == ["TRACK", "RACER", "LAPS"], "TIME TRIAL's setup (%s)" % rows)
    results = [r.split(", ") for p, r in found if p == "GLOD RESULT"]
    ok &= check(len(results) >= 2 and results[1][:3] == ["PLACE", "TIME", "BEST"] and results[1][-1] == "NEXT",
                "the time trial's results: PLACE, TIME, BEST and NEXT (%s)" % results[1:2])
    # The log lists the rows in the page's window: the first five.
    rows = rows_of(found, "GLOD")
    ok &= check(rows == ["SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4"], "GLOD shows the 4 slots (%s)" % rows)
    rows = rows_of(found, "GLOD NAME")
    ok &= check(rows == ["NAME", "TOURNAMENT"], "an empty slot asks for a name (%s)" % rows)
    rows = rows_of(found, "GLOD GARAGE")
    ok &= check(rows is not None and rows[:3] == ["ACE", "RACE", "DIFFICULTY"], "the garage of slot ACE (%s)" % rows)
    rows = rows_of(found, "GLOD PARTS")
    ok &= check(rows is not None and rows[:2] == ["THRUSTERS", "INTAKES"], "PARTS lists the lines (%s)" % rows)
    rows = rows_of(found, "GLOD LINE")
    ok &= check(rows is not None and rows[-3:] == ["BUY", "SELL", "REPAIR"],
                "a line has BUY, SELL and REPAIR (%s)" % rows)
    rows = rows_of(found, "GLOD RESULT")
    ok &= check(rows is not None and rows[:2] == ["PLACE", "PRIZE"] and rows[-1] in ("NEXT", "RETRY"),
                "the results show PLACE, PRIZE and NEXT or RETRY (%s)" % rows)
    rows = rows_of(found, "GLOD CODES")
    ok &= check(rows == ["CODE", "OK"], "CODES has CODE and OK (%s)" % rows)
    save = os.path.join(folder, "glod.sav")
    data = open(save, "rb").read() if os.path.exists(save) else b""
    ok &= check(data[:4] == b"GLOD" and b"ACE" in data, "glod.sav starts with GLOD and holds the slot ACE")
    kept = os.path.join(folder, "glod-slot.txt")
    slot = open(kept).read().strip() if os.path.exists(kept) else ""
    ok &= check(slot == "0", "glod-slot.txt keeps slot 0 for online games (%r)" % slot)
    ghosts = [n for n in os.listdir(folder) if n.startswith("glod-ghost-") and n.endswith(".bin")]
    ghost = open(os.path.join(folder, ghosts[0]), "rb").read() if ghosts else b""
    ok &= check(len(ghosts) == 1 and ghost[:4] == b"GLGH", "the time trial's ghost is kept (%s)" % ghosts)
    if not ok:
        print("\n".join("  %s: %s" % f for f in found))
    return ok


def online(args, work, display):
    """HOST GAME alone with the pack Glod, chosen in options.txt: the pick goes to the host, which takes it. The pause
    menu's Mod options then has a row for each cheat, and none for the pack's hidden options."""
    folder = os.path.join(work, "glod", "g64coopdx", "Glover")
    with open(os.path.join(folder, "options.txt"), "w") as f:
        f.write("0 0 0 0 0 0 1 1\n\n%s\n9\n" % os.path.join(folder, "packs", "glod"))
    # Start, down from Continue to Mod options, A (a pod race has no Checkpoint), then down through its rows.
    steps = ["300-300:1000:0:0"] + ["%d-%d:0:0:-80" % (f, f) for f in (320, 325, 330)] + ["345-345:8000:0:0"] + \
        ["%d-%d:0:0:-80" % (f, f) for f in range(355, 420, 5)]
    one = Program(args, work, "glod", display, {"G64_LAUNCHER_ROUNDS": "alone", "G64_TEST_LEAVE": "600",
                                                "G64_TEST_MENU_LOG": "1", "G64_TEST_INPUT": ";".join(steps)}, [])
    try:
        sent = one.wait_for(r"Glod: sent the pick of racer (\d+)", 120, "log")
        took = one.wait_for(r"Glod: the host took the pick", 60, "log")
        one.wait_for(r"menu test: the pause menu shows Mod options\n(.*\n)*.*the pause menu is at Back", 60)
    finally:
        one.stop()
    ok = check(sent is not None, "an online game of the pack Glod sends the slot's pick (racer %s)" %
               (sent.group(1) if sent else "none"))
    ok &= check(took is not None, "the host takes the pick")
    rows = re.findall(r"the pause menu is at (.*)", one.text().partition("the pause menu shows Mod options")[2])
    ok &= check("LINE VIEW OFF" in rows and "MIRROR OFF" in rows and not any(r.startswith("_") for r in rows),
                "Mod options has the cheats by their names and no hidden option (%s)" % rows)
    if not ok:
        print(one.text()[-3000:])
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--shots")
    ap.add_argument("--lobby", required=True)
    args = ap.parse_args()
    for tool in ("Xvfb", "xdotool"):
        if not shutil.which(tool):
            print("skipped: no %s" % tool)
            return 0
    if not os.path.exists(args.rom):
        print("skipped: no ROM")
        return 0
    if args.shots:
        os.makedirs(args.shots, exist_ok=True)
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    work = tempfile.mkdtemp(prefix="glod-window-")
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(LOBBY_PORT), LOBBY_RELAY_PORT=str(RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        ok = run(args, work, display)
        ok &= online(args, work, display)
    finally:
        lobby.terminate()
        lobby.wait()
        xvfb.terminate()
        xvfb.wait()
        if os.environ.get("GLOD_KEEP"):
            print("the program's folder: %s" % work)
        else:
            shutil.rmtree(work, ignore_errors=True)
    print("%s Glod's tournament pages in the window" % ("ok  " if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
