#!/usr/bin/env python3
"""A level pack and two add-ons in one session, with a player who joins late and lacks all three, in the real window,
under Xvfb (docs/scripts.md, "Several scripts at once").
The host plays the sample pack Garib Island, whose script is the session's first, and two add-ons that the test
writes: Mod A and Mod B, packs of a script alone. It starts alone in Garib Island's level. A player who has none of
the packs joins the running game later, takes the download of all three after one answer (--accept-pack), and plays
the level with the host. Each add-on's script logs a line in each game, with its place in the order: script 2 for Mod
A and script 3 for Mod B. Mod B also asks for its own value of the session, and the host's sum comes back. Both
programs must end with 0 desyncs, and the host with 0 hash mismatches. The joiner keeps each download in a folder
named by its id.
    tests/rom/packlist_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
It needs the ROM, Xvfb and xdotool, and skips without them.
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
import startscreen
from startscreen import Program, check
from cheats_window import clean_end, wait_level

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
SAMPLE = os.path.join(ROOT, "packs", "garib-island")
PORT = 27591

MOD_A = """function on_start()
  game.log('Mod A runs in level ' .. game.level())
end
"""

MOD_B = """local asked = false
function on_frame()
  if game.level() == 10 and not asked and game.frame() >= 20 then
    asked = game.add_session(0, 7)
  end
end
function on_session(k)
  game.log('Mod B value ' .. k .. ' is ' .. game.session(k))
end
function on_start()
  game.log('Mod B runs in level ' .. game.level() .. ' with value 0 at ' .. game.session(0))
end
"""


def add_on(work, folder, name, script):
    path = os.path.join(work, folder)
    os.makedirs(path)
    with open(os.path.join(path, "pack.txt"), "w", newline="\n") as f:
        f.write("format=1\nname=%s\n" % name)
    with open(os.path.join(path, "script.lua"), "w", newline="\n") as f:
        f.write(script)
    return path


def text(program):
    return program.text() + program.log()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("packlist_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("packlist_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="packlistwindow-")
    mod_a = add_on(work, "mod-a", "Mod A", MOD_A)
    mod_b = add_on(work, "mod-b", "Mod B", MOD_B)
    ok = True
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    host = joiner = None
    try:
        time.sleep(1)
        host = Program(args, work, "list-host", display, {"SDL_VIDEO_WINDOW_POS": "0,0"},
                       ["--name", "HOSTY", "--host", str(PORT), "--players", "2", "--start-alone", "--pack", SAMPLE,
                        "--add-pack", mod_a, "--add-pack", mod_b, "--start-level", "10"])
        ok &= check(wait_level(host, 10, 120), "the host plays Garib Island's level with two add-ons")
        time.sleep(5)
        joiner = Program(args, work, "list-join", display, {"SDL_VIDEO_WINDOW_POS": "640,0"},
                         ["--name", "LATE", "--join", "127.0.0.1:%d" % PORT, "--accept-pack"])
        ok &= check(wait_level(joiner, 10, 180), "the player who joins late plays the level")
        time.sleep(15)
        got = re.findall(r'downloaded the level pack "([^"]+)"', text(joiner))
        ok &= check(sorted(got) == ["Garib Island", "Mod A", "Mod B"],
                    "the late player downloads all three packs: %s" % ", ".join(got))
        for who, program in (("host", host), ("late player", joiner)):
            t = text(program)
            ok &= check("script 2: Mod A runs in level 10" in t, "on the %s, Mod A runs as script 2" % who)
            ok &= check("script 3: Mod B runs in level 10" in t, "on the %s, Mod B runs as script 3" % who)
        ok &= check("script 3: Mod B value 0 is 7" in text(host), "Mod B's own value 0 comes back from the host as 7")
        ok &= check(not re.search(r"script( \d)?: .* failed", text(host) + text(joiner)), "no script stops")
        packs = os.path.join(work, "list-join", "g64coopdx", "Glover", "packs")
        kept = [n for n in os.listdir(packs) if re.fullmatch(r"[0-9a-f]{32}", n)] if os.path.isdir(packs) else []
        ok &= check(len(kept) == 3, "the late player keeps the three downloads in folders named by their ids (%d)" %
                    len(kept))
        ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
    finally:
        for program in (host, joiner):
            if program:
                program.stop()
        lobby.terminate()
        lobby.wait()
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("packlist_window: the logs are in %s" % work)
    print("packlist_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
