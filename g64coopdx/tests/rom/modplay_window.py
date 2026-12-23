#!/usr/bin/env python3
"""A pack's PLAY has no practice tools, and PRACTICE's LOAD PACK has them. In the real window, under Xvfb.
A pack of a script alone, RELOAD, lies in the program's own packs folder. Two runs play it alone with the same
controller: the four C buttons at frames 60 to 63, the stick up with D-pad up at frames 100 to 102 (the practice
tools' reset), D-pad down with the stick at rest at frames 120 to 122, and Start at frame 150.
Run play: MODS, the pack's page, PLAY. No practice menu opens, the level doesn't start again, and the pause menu has
no Practice row. The script sees the D-pad press.
Run load: SINGLEPLAYER, PRACTICE, LOAD PACK. The practice menu opens.
    tests/rom/modplay_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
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
from menu import MODS, PRACTICE, WAIT, pref_dir

SCRIPT = """local seen = 0
function on_frame()
  local b = game.buttons(0)
  if b ~= 0 and b ~= seen then
    seen = b
    game.log('buttons ' .. b .. ' at ' .. game.frame())
  end
end
"""

INPUT = "60-63:f:0:0;95-110:0:0:80;100-102:800:0:80;120-122:400:0:0;150-150:1000:0:0"


def start(args, work, display, name, keys):
    folder = os.path.join(pref_dir(os.path.join(work, name)), "packs", "reload")
    os.makedirs(folder)
    with open(os.path.join(folder, "pack.txt"), "w", newline="\n") as f:
        f.write("format=1\nname=RELOAD\n")
    with open(os.path.join(folder, "script.lua"), "w", newline="\n") as f:
        f.write(SCRIPT)
    return Program(args, work, name, display,
                   {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_INPUT": INPUT,
                    "G64_TEST_MENU_LOG": "1", "G64_TEST_PRACTICE_LOG": "1", "WEEMITT_WINDOW_SIZE": "960x720"}, [])


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the program's logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("modplay_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("modplay_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="modplaywindow-")
    ok = True
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    play = load = None
    try:
        # MODS: NONE, Clones, Flood, Garib Island, then RELOAD. Its page: CHOOSE, ADD, PLAY. Then its levels' page.
        play = start(args, work, display, "play",
                     MODS + WAIT + ["down"] * 4 + ["a"] + WAIT + ["down"] * 2 + ["a"] + WAIT * 2 + ["a"])
        m = play.wait_for(r"menu test: the pause menu's rows: (.*)\n", 180, "log")
        ok &= check(m is not None and "Practice" not in m.group(1) and "Continue" in m.group(1),
                    "a pack's PLAY has no Practice row in the pause menu (%s)" % (m and m.group(1)))
        text = play.log()
        ok &= check("singleplayer: level pack" in play.text() + text, "the pack plays alone")
        ok &= check("practice menu:" not in text, "the four C buttons open no practice menu")
        ok &= check(re.search(r"practice: ", text) is None, "the stick with the D-pad makes no practice action")
        seen = [int(v) for v in re.findall(r"script: buttons (\d+) at", text)]
        ok &= check(any(v & 0x0800 for v in seen), "the script sees the D-pad press (%s)" % seen)
        play.stop()
        play = None
        # PRACTICE: LEVEL SELECT, CHEATS, LOAD PACK. Its packs: Clones, Flood, Garib Island, then RELOAD.
        load = start(args, work, display, "load",
                     PRACTICE + ["down", "down", "a"] + WAIT + ["down"] * 3 + ["a"] + WAIT * 2 + ["a"])
        ok &= check(load.wait_for(r"practice menu: Glover Practice\|", 180, "log") is not None,
                    "LOAD PACK has the practice tools: the four C buttons open the practice menu")
    finally:
        for program in (play, load):
            if program:
                program.stop()
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("modplay_window: the logs are in %s" % work)
    print("modplay_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
