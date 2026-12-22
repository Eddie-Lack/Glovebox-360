#!/usr/bin/env python3
"""The extra game modes (packs-extra/) in the real window, under Xvfb.

Each pack plays in Atlantis 1 with a host and a joiner through a lobby on this machine. Each runs from a copy with
shorter times, and the rule shows within a minute:

- Lava Waves: low, short waves that start at once.
- Hot Floor: as it is.
- Shrinking World: a round of 30 seconds and steps of 35: the level restarts at 65 and at 30.
- Chaos: a new effect every 5 seconds, each effect in turn from about Mirror World on: the view's and the drawing's
  effects. The host prints the view hash before and after each view's draw: the two must be equal.

Each pack must end with 0 desyncs and the host with 0 hash mismatches. The test's own lobby must run to the end. The
two programs must never lose each other: neither log may say that the other stopped answering, and the joiner's
frames must still go on at the end.

    tests/rom/chaos_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby [--shots DIR] [PACK ...]

PACK is lava, hot, shrink or chaos; without one, all four. It needs the ROM, Xvfb and xdotool, and skips without
them. --shots keeps pictures of each pack in DIR.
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
import startscreen  # noqa: E402
from startscreen import Program, check  # noqa: E402
import cheats_window  # noqa: E402
from cheats_window import window_of, clean_end  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

def effect_index(name):
    """The 0-based place of a Chaos effect in the script's table EFFECTS."""
    names = []
    with open(os.path.join(REPO, "packs-extra", "chaos", "script.lua")) as f:
        for line in f:
            m = re.match(r'  \{name = "([^"]+)"', line) or re.match(r'  with\(.*?\), "([^"]+)"', line)
            if m:
                names.append(m.group(1))
    return names.index(name)


# Each pack: its folder, the script's lines changed, and when to take pictures (seconds after both play).
PACKS = {
    "lava": ("lava-waves", [('game.option(0, "HEAD START", 10, 0, 60, 5, "S") * 20', "0"),
                            ("local DEPTH = 260", "local DEPTH = 15"), ("local AMP = 90", "local AMP = 20"),
                            ('game.option(1, "WAVE TIME", 15, 5, 30, 1, "S") * 20', "100")],
             [0.5, 1.5, 2.5, 3.5, 4.5]),
    "hot": ("hot-floor", [], [1.2, 1.6, 2.0, 2.4, 2.8]),
    "shrink": ("shrinking-world", [('game.option(0, "ROUND TIME", 60, 20, 180, 10, "S") * 20', "600"),
                                   ("local STEP = 10", "local STEP = 35")],
               [3, 40, 70]),
    "chaos": ("chaos", [("local GRACE = 200", "local GRACE = 0"),
                        ('return game.option(0, "EFFECT TIME", 30, 5, 120, 5, "S") * 20', "return 100"),
                        ("local pick = mix(game.seed(), game.level(), k) % #EFFECTS + 1",
                         "local pick = (k + %d) %% #EFFECTS + 1" % (effect_index("Mirror World") - 3))],
              [2.5 + 5 * i for i in range(32)]),
}


def copy_pack(work, name, subst):
    dst = os.path.join(work, "packs", name)
    shutil.copytree(os.path.join(REPO, "packs-extra", name), dst)
    path = os.path.join(dst, "script.lua")
    with open(path) as f:
        text = f.read()
    for a, b in subst:
        assert a in text, a
        text = text.replace(a, b)
    with open(path, "w") as f:
        f.write(text)
    return dst


def status_lines(program):
    return len(re.findall(r"level \d+, frame \d+", program.log()))


def connected(host, joiner):
    """Neither program has lost the other, and the joiner's frames go on: a new status line comes within 7 seconds."""
    lost = re.search(r"stopped answering", host.log() + joiner.log())
    before = status_lines(joiner)
    time.sleep(7)
    return not lost and joiner.proc.poll() is None and status_lines(joiner) > before


def run_pack(args, work, display, lobby, key):
    name, subst, shots = PACKS[key]
    pack = copy_pack(work, name, subst)
    env = {"G64_LAUNCHER_AUTO": "host", "G64_LAUNCHER_START": "2", "SDL_VIDEO_WINDOW_POS": "0,0"}
    if key == "chaos":
        env["G64_TEST_VIEW_HASH"] = "1-4000"
    host = Program(args, work, name + "-host", display, env, ["--name", "HOSTY", "--pack", pack, "--start-level", "10"])
    joiner = None
    ok = True
    try:
        m = host.wait_for(r"Room code: ([A-Z0-9]{6})", 60)
        if not m:
            return check(False, name + ": the host gets a room code")
        joiner = Program(args, work, name + "-join", display, {"G64_LAUNCHER_AUTO": "join:" + m.group(1),
                                                                "G64_LAUNCHER_PACK": "yes",
                                                                "SDL_VIDEO_WINDOW_POS": "640,0"}, ["--name", "BUDDY"])
        ok &= check(host.wait_for(r"level 10, frame [3-9]\d\d", 150, "log") is not None and
                    joiner.wait_for(r"level 10, frame [3-9]\d\d", 150, "log") is not None,
                    name + ": both start in level 10")
        t0 = time.time()
        hw = window_of(host.proc.pid, display)
        jw = window_of(joiner.proc.pid, display)
        for i, at in enumerate(shots):
            while time.time() - t0 < at:
                time.sleep(0.2)
            cheats_window.shot(display, hw, "%s-%d-host" % (name, i + 1))
            cheats_window.shot(display, jw, "%s-%d-joiner" % (name, i + 1))
        ok &= check(connected(host, joiner), name + ": the joiner stays connected, and its frames go on")
        ok &= check(lobby.poll() is None, name + ": the test's own lobby still runs")
        ok &= check(clean_end(host) and clean_end(joiner, False), name + ": no desync and no hash mismatch")
        if key == "chaos":
            out = host.text()
            before = dict(re.findall(r"view hash before frame (\d+): ([0-9a-f]+)", out))
            after = dict((f, h) for f, h, _ in re.findall(r"view hash after frame (\d+): ([0-9a-f]+), dropped (\d+)", out))
            same = [f for f in before if after.get(f) == before[f]]
            ok &= check(len(before) >= 1000 and len(same) >= len(before) - 1,
                        name + ": the game's memory is the same after each view's draw (%d of %d frames)"
                        % (len(same), len(before)))
    finally:
        host.stop()
        if joiner:
            joiner.stop()
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--lobby", required=True)
    p.add_argument("--shots")
    p.add_argument("--keep", action="store_true", help="keep the programs' logs")
    p.add_argument("packs", nargs="*", help="lava, hot, shrink or chaos; without one, all four")
    args = p.parse_args()
    for key in args.packs:
        if key not in PACKS:
            p.error("no pack %s" % key)
    if not args.rom or not os.path.exists(args.rom):
        print("chaos_window: skipped, no ROM (set GLOVER_ROM)")
        return
    for tool in ("Xvfb", "xdotool"):
        if shutil.which(tool) is None:
            print("chaos_window: skipped, no %s" % tool)
            return
    cheats_window.SHOTS = args.shots
    if args.shots:
        os.makedirs(args.shots, exist_ok=True)
    work = tempfile.mkdtemp(prefix="chaoswindow-")
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    lobby = subprocess.Popen([args.lobby], env=dict(os.environ, PORT=str(startscreen.LOBBY_PORT),
                                                    LOBBY_RELAY_PORT=str(startscreen.RELAY_PORT)),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    ok = True
    try:
        time.sleep(1)
        # A lobby that can't take its ports stops at once.
        ok &= check(lobby.poll() is None, "the test's own lobby runs")
        for key in args.packs or list(PACKS):
            if ok:
                ok &= run_pack(args, work, display, lobby, key)
    finally:
        lobby.terminate()
        lobby.wait()
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("chaos_window: the logs are in %s" % work)
    print("chaos_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
