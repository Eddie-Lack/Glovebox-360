#!/usr/bin/env python3
"""/reload in a pack played alone, in the real window, under Xvfb.
A pack of a script alone, RELOAD, lies in the program's own packs folder. The start screen plays it alone (MODS, its
page, PLAY, then A on its levels' page). Its script logs a line at frame 40. The test then changes the script on
disk, types /reload in the Chat window, and the level starts again with the new script: its line comes. The third
script has an error: the log and the chat name the file and the line, and the chat names the pack.
    tests/rom/reload_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
It needs the ROM, Xvfb and xdotool, and skips without them.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import startscreen
from startscreen import Program, check, window_of
from menu import MODS, WAIT, pref_dir

SCRIPT = """function on_frame()
  if game.frame() == 40 then
    game.log('reload test %s')
  end
end
"""

BROKEN = """function on_frame()
  if game.frame() == 40 then
    error('boom')
  end
end
"""


def write(path, text):
    with open(path, "w", newline="\n") as f:
        f.write(text)


def say(display, pid, line):
    """Types a line in the Chat window, which has the keyboard, and sends it."""
    env = dict(os.environ, DISPLAY=display)
    wid = window_of(pid, display)
    subprocess.run(["xdotool", "windowfocus", "--sync", wid], env=env)
    time.sleep(0.5)
    subprocess.run(["xdotool", "type", "--delay", "60", line], env=env)
    subprocess.run(["xdotool", "keydown", "Return"], env=env)
    time.sleep(0.7)
    subprocess.run(["xdotool", "keyup", "Return"], env=env)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the program's logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("reload_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("reload_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="reloadwindow-")
    home = os.path.join(work, "reload")
    folder = os.path.join(pref_dir(home), "packs", "reload")
    os.makedirs(folder)
    write(os.path.join(folder, "pack.txt"), "format=1\nname=RELOAD\n")
    script = os.path.join(folder, "script.lua")
    write(script, SCRIPT % "version 1")
    ok = True
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    program = None
    try:
        # NONE, Clones, Flood, Garib Island, then RELOAD. Its page: CHOOSE, ADD, PLAY.
        keys = MODS + WAIT + ["down"] * 4 + ["a"] + WAIT + ["down"] * 2 + ["a"] + WAIT * 2 + ["a"]
        program = Program(args, work, "reload", display,
                          {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + keys), "G64_TEST_CHAT_FOCUS": "60",
                           "WEEMITT_WINDOW_SIZE": "960x720"}, [])
        ok &= check(program.wait_for(r"script: reload test version 1", 120, "log") is not None,
                    "the pack plays alone, and its script runs")
        ok &= check(program.wait_for(r"menu test: the chat's line has the keyboard", 60, "log") is not None,
                    "the chat's line gets the keyboard")
        write(script, SCRIPT % "version 2")
        time.sleep(1)
        say(display, program.proc.pid, "/reload")
        ok &= check(program.wait_for(r"chat: \* Scripts reloaded", 30, "log") is not None, "the chat says Scripts reloaded")
        ok &= check(program.wait_for(r"script: reload test version 2", 60, "log") is not None,
                    "the level starts again with the new script")
        write(script, BROKEN)
        time.sleep(1)
        say(display, program.proc.pid, "/reload")
        ok &= check(program.wait_for(r"script: on_frame failed: script.lua:3: boom", 60, "log") is not None,
                    "the log names the file and the line of an error")
        ok &= check(program.wait_for(r"chat: \* RELOAD: on_frame failed: script.lua:3: boom", 30, "log") is not None,
                    "the chat names the pack, the file and the line")
    finally:
        if program:
            program.stop()
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("reload_window: the logs are in %s" % work)
    print("reload_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
