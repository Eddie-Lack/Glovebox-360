#!/usr/bin/env python3
"""Swap packs in the real window, under Xvfb, with a host and a joiner through a lobby on this machine.
The test first runs the program without a window for a few frames of level 12, with GLOVER_TEXTURE_DUMP set, and
reads the keys of the textures it wrote. It then gives each player other swap packs for those textures, with
pictures of one color: the host's pack paints them magenta at twice their size, and the joiner's list has a pack
that paints them green, then the magenta pack turned off. The pictures are made here and stay in the test's
folder.

Both play level 12 (Atlantis 3, whose exit takes a glove without its ball) of a script pack that puts every glove
at the level's exit from frame 300 on. Each window must
show its own swap's color, both players must leave the level by the exit, and both programs must end with 0
desyncs, and the host with 0 hash mismatches.
    tests/rom/swaps_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
It needs the ROM, Xvfb, xdotool, ImageMagick and Python's zlib, and skips without them.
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
import startscreen
from startscreen import Program, check
from cheats_window import clean_end, level_now, window_of, wait_level
from hide_window import picture, wait_frame
from hud_window import middle_color

SCRIPT = """function on_frame()
  if game.level() ~= 12 or game.frame() < 300 or game.frame() % 20 ~= 0 then
    return
  end
  local x, y, z = game.exit_pos()
  if not x then
    return
  end
  for p = 0, 15 do
    if game.has_player(p) then
      game.place(p, x, y, z)
    end
  end
end

function on_exit(p)
  game.log("swap test: player " .. p .. " left by the exit")
end
"""

DATA = ("g64coopdx", "Glover")


def png(w, h, rgba):
    """A PNG file of one color."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    row = b"\0" + bytes(rgba) * w
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(row * h)) + chunk(b"IEND", b""))


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    return struct.unpack(">II", head[16:24])


def dump_keys(args, work):
    """The keys and sizes of the textures of level 12's first frames."""
    home = os.path.join(work, "dump")
    os.makedirs(home)
    env = dict(os.environ, HOME=home, XDG_DATA_HOME=home, SDL_AUDIODRIVER="dummy", GLOVER_TEXTURE_DUMP="1")
    subprocess.run([args.exe, "--rom", args.rom, "--headless", "120", "--level", "12", "--shot", "119",
                    "--shot-prefix", os.path.join(work, "dump-shot")], env=env, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, timeout=300)
    folder = os.path.join(home, *DATA, "texture-dump")
    keys = []
    if os.path.isdir(folder):
        for name in sorted(os.listdir(folder)):
            if re.match(r"^[0-9a-f]{16}\.png$", name):
                keys.append((name[:16], png_size(os.path.join(folder, name))))
    return keys


def swap_pack(home, folder, name, keys, rgba, scale):
    textures = os.path.join(home, *DATA, "swaps", folder, "textures")
    os.makedirs(textures)
    with open(os.path.join(home, *DATA, "swaps", folder, "swap.txt"), "w") as f:
        f.write("name=%s\n" % name)
    for key, (w, h) in keys:
        with open(os.path.join(textures, "%s-%s.png" % (key, folder)), "wb") as f:
            f.write(png(w * scale, h * scale, rgba))


def write_list(home, lines):
    with open(os.path.join(home, *DATA, "swaps.txt"), "w") as f:
        f.write("".join(line + "\n" for line in lines))


def magenta(c):
    return c[0] > 0.4 and c[2] > 0.4 and c[1] < 0.25


def green(c):
    return c[1] > 0.4 and c[0] < 0.25 and c[2] < 0.25


def shot(display, program, work, label):
    path = os.path.join(work, label + ".png")
    wid = window_of(program.proc.pid, display)
    return middle_color(path) if wid and picture(display, wid, path) else (-1.0, -1.0, -1.0)


def wait_gone(program, level, seconds):
    """Waits until the program's status lines show another level than this one."""
    end = time.time() + seconds
    while time.time() < end:
        now = level_now(program)[0]
        if now >= 0 and now != level:
            return True
        time.sleep(0.3)
    return False


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the programs' logs and pictures")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("swaps_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool", "import", "convert"):
        if shutil.which(tool) is None:
            print("swaps_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="swapswindow-")
    ok = True
    keys = [k for k in dump_keys(args, work) if k[1][0] >= 8 and k[1][1] >= 8]
    ok &= check(len(keys) >= 10, "the dump names the textures of level 12 (%d)" % len(keys))
    host_home = os.path.join(work, "swap-host")
    join_home = os.path.join(work, "swap-join")
    swap_pack(host_home, "magenta", "Magenta", keys, (255, 0, 255, 255), 2)
    swap_pack(join_home, "green", "Green", keys, (0, 255, 0, 255), 1)
    swap_pack(join_home, "magenta", "Magenta", keys, (255, 0, 255, 255), 2)
    write_list(join_home, ["on green", "off magenta"])
    pack = os.path.join(work, "exit-test")
    os.makedirs(pack)
    with open(os.path.join(pack, "pack.txt"), "w") as f:
        f.write("format=1\nname=Exit test\n")
    with open(os.path.join(pack, "script.lua"), "w") as f:
        f.write(SCRIPT)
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
        host = Program(args, work, "swap-host", display, {"G64_LAUNCHER_AUTO": "host", "SDL_VIDEO_WINDOW_POS": "0,0"},
                       ["--name", "HOSTY", "--pack", pack, "--start-level", "12"])
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        ok &= check(m is not None, "the host plays the pack and gets a room code")
        if m:
            joiner = Program(args, work, "swap-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                                "G64_LAUNCHER_PACK": "yes",
                                                                "SDL_VIDEO_WINDOW_POS": "640,0"},
                             ["--name", "BUDDY"])
            ok &= check(re.search(r"swap packs: 1, %d pictures in use" % len(keys), host.text()) is not None,
                        "the host uses its pack's %d pictures" % len(keys))
            ok &= check(wait_level(host, 12, 120) and wait_level(joiner, 12, 120), "both play level 12")
            ok &= check(re.search(r"swap packs: 2, %d pictures in use" % len(keys), joiner.text()) is not None,
                        "the joiner uses the pictures of the pack that is on, and not the other's")
            ok &= check(wait_frame(host, 200, 120) and wait_frame(joiner, 200, 120), "both reach frame 200")
            hc = shot(display, host, work, "host")
            jc = shot(display, joiner, work, "joiner")
            ok &= check(magenta(hc), "the host's picture is its swap's magenta: %s" % (hc,))
            ok &= check(green(jc), "the joiner's picture is its swap's green: %s" % (jc,))
            ok &= check(wait_gone(host, 12, 120) and wait_gone(joiner, 12, 120), "both leave level 12")
            exits = len(re.findall(r"swap test: player \d left by the exit", host.log()))
            ok &= check(exits >= 1, "the host's game saw a player leave by the exit (%d)" % exits)
            time.sleep(5)
            ok &= check(clean_end(host) and clean_end(joiner, False), "no desync and no hash mismatch")
            for program in (host, joiner):
                ok &= check("texture-dump" not in os.listdir(os.path.join(program.home, *DATA)),
                            "a program without GLOVER_TEXTURE_DUMP writes no textures")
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
            print("swaps_window: the logs and pictures are in %s" % work)
    print("swaps_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
