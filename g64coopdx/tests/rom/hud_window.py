#!/usr/bin/env python3
"""A script's HUD in the real window, under Xvfb, with a host and a joiner through a lobby on this machine.
The pack is a script alone (pack.txt names no level). From frame 100 it draws a red box over the middle of every
player's screen, with a text in it, and from frame 500 it takes them away with game.hud_clear. Each program's
picture must show the box's red in its middle while the box is there, and not after. Both programs must end with 0
desyncs, and the host with 0 hash mismatches.
    tests/rom/hud_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
It needs the ROM, Xvfb, xdotool and ImageMagick, and skips without them.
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
from startscreen import Program, check
from cheats_window import clean_end, window_of, wait_level
from hide_window import picture, wait_frame

SCRIPT = """function on_frame()
  if game.frame() == 100 then
    game.hud_box(-1, 160, 120, 200, 120, 0xFF0000, 255)
    game.hud_text(-1, 160, 120, 'HUD TEST', 0xFFFFFF, 2)
  end
  if game.frame() == 500 then game.hud_clear() end
end
"""


def middle_color(path):
    """The mean red, green and blue, 0 to 1, of the middle fifth of the picture."""
    out = subprocess.run(["convert", path, "-gravity", "center", "-crop", "20%x20%+0+0", "-format",
                          "%[fx:mean.r] %[fx:mean.g] %[fx:mean.b]", "info:"], stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL).stdout.decode().split()
    try:
        return tuple(float(v) for v in out)
    except ValueError:
        return (-1.0, -1.0, -1.0)


def red(c):
    """Red over the rest: the box's pane has a dark pattern of its own, which the color multiplies."""
    return c[0] > 0.3 and c[0] > 3 * c[1] and c[0] > 3 * c[2]


def shots(display, programs, work, label):
    colors = []
    for name, program in programs:
        path = os.path.join(work, "%s-%s.png" % (label, name))
        wid = window_of(program.proc.pid, display)
        colors.append(middle_color(path) if wid and picture(display, wid, path) else (-1.0, -1.0, -1.0))
    return colors


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the programs' logs and pictures")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("hud_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool", "import", "convert"):
        if shutil.which(tool) is None:
            print("hud_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="hudwindow-")
    pack = os.path.join(work, "hud-test")
    os.makedirs(pack)
    with open(os.path.join(pack, "pack.txt"), "w") as f:
        f.write("format=1\nname=HUD test\n")
    with open(os.path.join(pack, "script.lua"), "w") as f:
        f.write(SCRIPT)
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
        host = Program(args, work, "hud-host", display, {"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "2",
                                                         "SDL_VIDEO_WINDOW_POS": "0,0"},
                       ["--name", "HOSTY", "--pack", pack, "--start-level", "10"])
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        ok &= check(m is not None, "the host plays the pack and gets a room code")
        if m:
            joiner = Program(args, work, "hud-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                               "G64_LAUNCHER_PACK": "yes",
                                                               "SDL_VIDEO_WINDOW_POS": "640,0"},
                             ["--name", "BUDDY"])
            ok &= check(wait_level(host, 10, 120) and wait_level(joiner, 10, 120), "both play level 10")
            programs = (("host", host), ("joiner", joiner))
            ok &= check(wait_frame(host, 250, 120) and wait_frame(joiner, 250, 120), "both reach frame 250")
            during = shots(display, programs, work, "box")
            ok &= check(all(red(c) for c in during), "the box's red is in the middle of both pictures: %s" % (during,))
            ok &= check(wait_frame(host, 650, 120) and wait_frame(joiner, 650, 120), "both reach frame 650")
            after = shots(display, programs, work, "cleared")
            ok &= check(all(c[0] >= 0 and not red(c) for c in after),
                        "after game.hud_clear the middle isn't red: %s" % (after,))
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
            print("hud_window: the logs and pictures are in %s" % work)
    print("hud_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
