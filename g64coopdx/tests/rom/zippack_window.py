#!/usr/bin/env python3
"""A level pack as one ZIP archive, hosted and joined in the real window, under Xvfb.
The test writes the sample pack Garib Island (pack.txt, level.lev, models.bin) as an archive with build/g64pack zip.
Glovebox's export writes the same bytes for the same files. The host plays the archive with --pack. The joiner has
no copy, takes the download, and both play the pack's level. Both programs must end with 0 desyncs, and the host
with 0 hash mismatches. The joiner keeps the download in a folder named by the archive's id.
    tests/rom/zippack_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--keep]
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
G64PACK = os.path.join(ROOT, "build", "g64pack")
SAMPLE = os.path.join(ROOT, "packs", "garib-island")


def archive(work):
    """The sample pack's level as an archive. Returns its path and its id."""
    folder = os.path.join(work, "garib-island")
    os.makedirs(folder)
    for name in ("pack.txt", "level.lev", "models.bin"):
        shutil.copy(os.path.join(SAMPLE, name), folder)
    path = os.path.join(work, "garib-island.zip")
    out = subprocess.run([G64PACK, "zip", folder, path], capture_output=True, text=True).stdout
    m = re.search(r"id: ([0-9a-f]{32})", out)
    return path, m.group(1) if m else None


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("zippack_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("zippack_window: skipped, no %s" % tool)
            return
    work = tempfile.mkdtemp(prefix="zippackwindow-")
    zip_path, pack_id = archive(work)
    ok = check(pack_id is not None, "g64pack writes the archive (id %s)" % pack_id)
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
        host = Program(args, work, "zip-host", display, {"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "2", "SDL_VIDEO_WINDOW_POS": "0,0"},
                       ["--name", "HOSTY", "--pack", zip_path, "--start-level", "10"])
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        ok &= check(m is not None, "the host plays the archive and gets a room code")
        if m:
            joiner = Program(args, work, "zip-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                               "G64_LAUNCHER_PACK": "yes",
                                                               "SDL_VIDEO_WINDOW_POS": "640,0"},
                             ["--name", "BUDDY"])
            ok &= check(wait_level(host, 10, 120) and wait_level(joiner, 10, 120), "both play the pack's level 10")
            time.sleep(10)
            kept = os.path.join(work, "zip-join", "g64coopdx", "Glover", "packs", pack_id or "-", "level.lev")
            ok &= check(os.path.exists(kept), "the joiner keeps the download in a folder named by the archive's id")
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
            print("zippack_window: the logs are in %s" % work)
    print("zippack_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
