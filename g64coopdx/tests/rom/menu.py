#!/usr/bin/env python3
"""The start screen's menu, and the way back to it from each mode.

1. Every page: the program walks the menu with the start screen's keys (G64_LAUNCHER_KEYS) and the test takes a
   picture of each page. The pictures go to --shots (default: a scratch folder that is deleted). Each page must show,
   and each page has its level behind it (the log names each background once, with its time and size).
2. Each mode and back: SINGLEPLAYER's CONTINUE, then MULTIPLAYER's HOST GAME alone. Each game leaves at a frame
   (G64_TEST_LEAVE) and the start screen comes back. Then EXIT ends the program.
3. Many rounds: a player hosts alone, plays solo and joins a listed game, then leaves each, --rounds times. A second
   player hosts the listed game each round. Each kind of game must give the same hash at frame 300 (G64_TEST_HASH)
   every round. Solo's first round differs: the first game writes the save file. The program's memory (VmRSS) must
   not keep growing.

    tests/rom/menu.py --rom ROM --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

It needs the ROM, Xvfb and xdotool, and skips without them. The pictures need ImageMagick's import.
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
from startscreen import Program, check, window_of, LOBBY_PORT, RELAY_PORT  # noqa: E402

# Each key waits 15 of the start screen's frames. "w" is a key that does nothing.
WAIT = ["w"] * 12

# The walk: the keys that reach each page, from the page before, and the page's heading in the log.
WALK = [
    ([], "MAIN"),
    (["a"], "SINGLEPLAYER"),
    (["b", "down", "a"], "MULTIPLAYER"),
    (["a"], "HOST GAME"),
    (["b", "down", "a"], "JOIN GAME"),
    (["b", "b", "down", "a"], "LEVEL EDITOR"),
    (["b", "down", "a"], "SETTINGS"),
    (["a"], "PLAYER"),
    (["b", "down", "a"], "CAMERA"),
    (["b", "down", "a"], "ONLINE"),
    (["b", "b", "down", "a"], "MODS"),
]


def shoot(pid, display, path):
    wid = window_of(pid, display)
    if not wid or not shutil.which("import"):
        return False
    r = subprocess.run(["import", "-window", wid, path], env=dict(os.environ, DISPLAY=display),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return r.returncode == 0 and os.path.exists(path)


def walk(args, work, display, shots):
    """Every page, with a picture of each."""
    ok = True
    keys = []
    for k, _ in WALK:
        keys += k + WAIT
    one = Program(args, work, "walk", display, {"G64_LAUNCHER_KEYS": ",".join(keys), "WEEMITT_WINDOW_SIZE": "960x720"},
                  ["--pack", "packs/garib-island", "--name", "WALKER"])
    try:
        for _, page in WALK:
            m = one.wait_for(r"start screen page: %s\n" % re.escape(page), 60)
            ok &= check(m is not None, "the menu shows %s" % page)
            if m is None:
                break
            time.sleep(1.0)
            name = page.lower().replace(" ", "-")
            ok &= check(shoot(one.proc.pid, display, os.path.join(shots, "menu-%s.png" % name)),
                        "a picture of %s" % page)
        built = re.findall(r"background, level (\d+): (\d+) ms, (\d+) KB", one.text())
        ok &= check(len(built) == 6 and len(set(b[0] for b in built)) == 6,
                    "six pages have six levels behind them, each built once")
        for level, ms, kb in built:
            print("  level %s: %s ms, %s KB" % (level, ms, kb))
    finally:
        one.stop()
    return ok


def modes(args, work, display):
    """Solo and a game hosted alone (G64_LAUNCHER_ROUNDS), each left at frame 400, then EXIT."""
    ok = True
    one = Program(args, work, "modes", display, {"G64_LAUNCHER_ROUNDS": "solo,alone", "G64_TEST_LEAVE": "400"}, [])
    try:
        ok &= check(one.wait_for(r"start screen round 1: solo", 60) is not None, "the menu starts solo")
        ok &= check(one.wait_for(r"back to the start screen", 120) is not None, "solo goes back to the menu")
        ok &= check(one.wait_for(r"start screen round 2: alone", 60) is not None, "the menu hosts a game alone")
        m = one.wait_for(r"back to the start screen(.|\n)*back to the start screen", 180)
        ok &= check(m is not None, "the online game goes back to the menu")
    finally:
        one.stop()
    quit_keys = ["down"] * 5 + ["a"]
    two = Program(args, work, "exit", display, {"G64_LAUNCHER_KEYS": ",".join(quit_keys)}, [])
    try:
        code = two.proc.wait(60)
    except subprocess.TimeoutExpired:
        code = None
    two.stop()
    ok &= check(code == 0, "EXIT ends the program")
    return ok


def rss(pid):
    try:
        with open("/proc/%d/status" % pid) as f:
            for line in f:
                if line.startswith("VmRSS"):
                    return int(line.split()[1])
    except OSError:
        pass
    return None


def rounds(args, work, display):
    """Host alone, solo, join a listed game; each left; --rounds times."""
    ok = True
    n = args.rounds
    env = {"G64_TEST_HASH": "300", "G64_TEST_LEAVE": "420"}
    host = Program(args, work, "rounds-host", display, dict(env, G64_LAUNCHER_ROUNDS="host2", G64_TEST_LEAVE="700"),
                   ["--public", "ROUNDS", "--name", "BEE"])
    one = Program(args, work, "rounds", display, dict(env, G64_LAUNCHER_ROUNDS="alone,solo,list"), ["--name", "AYE"])
    mem = []
    try:
        seen = 0
        end = time.time() + 150 * n
        while time.time() < end:
            back = one.text().count("back to the start screen")
            if back > seen:
                seen = back
                mem.append(rss(one.proc.pid))
            if back >= 3 * n or one.proc.poll() is not None:
                break
            time.sleep(0.5)
        ok &= check(seen >= 3 * n, "%d rounds of host, solo and join, each back to the menu (%d)" % (n, seen))
        hashes = re.findall(r"test hash: (host|join|solo) frame \d+: ([0-9a-f]+)", one.text())
        for kind in ("host", "join", "solo"):
            got = [h for k, h in hashes if k == kind]
            if kind == "solo":
                got = got[1:]
            ok &= check(len(got) >= (n - 1 if kind == "solo" else n) and len(set(got)) == 1,
                        "every %s game gives the same hash (%s)" % (kind, ", ".join(sorted(set(got)))))
        # Memory, from the second round on: the first round builds what stays (the menu's levels, the sound). A
        # reading falls at any moment of a game's end, so the readings go up and down: the lowest reading of the last
        # third and the highest of all must stay near those of the first third.
        later = [m for m in mem[3:] if m]
        if len(later) >= 6:
            print("  VmRSS after each game, KB: %s" % " ".join(str(m) for m in mem))
            third = len(later) // 3
            first, last = later[:third], later[-third:]
            ok &= check(min(last) <= min(first) + 32 * 1024 and max(later) <= max(first) + 64 * 1024,
                        "the memory doesn't keep growing (lowest %d KB, then %d KB; highest %d KB, then %d KB)" %
                        (min(first), min(last), max(first), max(later)))
    finally:
        one.stop()
        host.stop()
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", default="weemitt/build/studio64/weemitt-studio")
    p.add_argument("--lobby", default="build/lobby")
    p.add_argument("--rounds", type=int, default=10)
    p.add_argument("--shots", default=None)
    p.add_argument("--only", default=None, help="walk, modes or rounds")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("menu: skipped, no ROM (set GLOVER_ROM)")
        return 0
    if not shutil.which("Xvfb") or not shutil.which("xdotool"):
        print("menu: skipped, no Xvfb or xdotool")
        return 0
    args.exe = os.path.abspath(args.exe)
    args.rom = os.path.abspath(args.rom)
    work = tempfile.mkdtemp(prefix="g64menu-")
    shots = args.shots or os.path.join(work, "shots")
    os.makedirs(shots, exist_ok=True)
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-displayfd", str(wr), "-screen", "0", "1920x1080x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    os.close(rd)
    lobby = subprocess.Popen([os.path.abspath(args.lobby)],
                             env=dict(os.environ, PORT=str(LOBBY_PORT), LOBBY_RELAY_PORT=str(RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)
    ok = True
    try:
        if args.only in (None, "walk"):
            ok &= walk(args, work, display, shots)
        if args.only in (None, "modes"):
            ok &= modes(args, work, display)
        if args.only in (None, "rounds"):
            ok &= rounds(args, work, display)
    finally:
        lobby.terminate()
        xvfb.terminate()
        if args.shots:
            print("menu: pictures in %s" % shots)
        shutil.rmtree(work, ignore_errors=True)
    print("menu: %s" % ("passed" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
