#!/usr/bin/env python3
"""Glod's tournament pages in the real window, under Xvfb (docs/podrace/plan.md, milestone 6).

The Glod pack goes in the program's own packs folder. The start screen goes SINGLEPLAYER, GLOD, SLOT 1, types a name,
TOURNAMENT, buys THRUSTERS grade 2 and hires a helper. RACE starts the first race of the first circuit with the
throttle held. The program comes back to the start screen on the race's results, and NEXT goes to the garage. The
slot is in glod.sav.

    tests/rom/glod_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio [--shots DIR]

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
from startscreen import Program, check

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

W = ["w"] * 4
# The first visit. SINGLEPLAYER's first bar is NEW GAME: up goes round to OPTIONS, and GLOD is above it. The garage's
# bars that can be chosen: RACE, DIFFICULTY, the circuit, the split, RACER, PARTS, JUNKYARD, HELPERS, DELETE.
FIRST = (["w"] * 40 + ["a"] + W + ["up", "up", "a"] + W + ["a"] + W + ["t:ACE"] + W + ["down", "a"] + W +
         ["down"] * 5 + ["a"] + W + ["a"] + W + ["a"] + W + ["b"] + W + ["b"] + W + ["down", "down", "a"] + W +
         ["up"] * 7 + ["a"])
# Back from the race: NEXT or RETRY, the results page's one bar.
SECOND = ["w"] * 12 + ["a"] + W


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
    env = {"G64_LAUNCHER_KEYS": ",".join(FIRST) + ";" + ",".join(SECOND), "G64_TEST_INPUT": "1-99999:8000:0:0"}
    if args.shots:
        env["G64_TEST_SHOTS"] = os.path.join(args.shots, "glod-") + ":300,1500,2600"
    one = Program(args, work, "glod", display, env, [])
    try:
        ok &= check(one.wait_for(r"start screen page: GLOD RESULT\nstart screen rows: [^\n]*\n", 900) is not None,
                    "the race runs to its end and the start screen opens on its results")
        ok &= check(one.wait_for(r"start screen page: GLOD RESULT\n[\s\S]*start screen page: GLOD GARAGE\n", 60)
                    is not None, "NEXT goes to the garage")
        text = one.text()
    finally:
        one.stop()
    found = pages(text)
    ok &= check([p for p, _ in found[:9]] == ["MAIN", "SINGLEPLAYER", "GLOD", "GLOD NAME", "GLOD GARAGE", "GLOD PARTS",
                                            "GLOD LINE", "GLOD PARTS", "GLOD GARAGE"],
                "SINGLEPLAYER's GLOD, a slot, its name, the garage, PARTS and a line")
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
    save = os.path.join(folder, "glod.sav")
    data = open(save, "rb").read() if os.path.exists(save) else b""
    ok &= check(data[:4] == b"GLOD" and b"ACE" in data, "glod.sav starts with GLOD and holds the slot ACE")
    if not ok:
        print("\n".join("  %s: %s" % f for f in found))
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--shots")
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
    try:
        ok = run(args, work, display)
    finally:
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
