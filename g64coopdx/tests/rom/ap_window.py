#!/usr/bin/env python3
"""An Archipelago run's wayroom portraits (docs/archipelago.md, "The portraits' flyovers") in the window under Xvfb.

SINGLEPLAYER's NEW GAME plays solo from Atlantis's wayroom (--level 42) with no input. G64_TEST_AP_ENTRANCES makes it
an Archipelago run without a server. With the entrance randomizer's doors, Atlantis's doors lead to Carnival 3,
Prehistoric 1, Fear 3, the Pirates boss and the Fear bonus. Without moved entrances (every entrance -1), they lead to
Atlantis's own levels. The window takes pictures at two frames.

1. With the flyovers. The log names the levels behind the five doors, as the seed has them. The middle portrait's
   picture changes between the two frames: its flyover plays. The floor stays the same.
2. With G64_TEST_NO_FLYOVERS. The middle portrait shows the game's own picture at both frames: it stays the same, and
   differs from the flyover's.

Both runs give the same hash at the same frame: the flyovers change nothing in the game. The pair runs with solo's
whole frames and with solo_blend, which draws more frames than the game runs, with moved entrances. It runs once more
with whole frames, without moved entrances.

    tests/rom/ap_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio [--display :N] [--keep]

It needs the ROM and Xvfb, and skips without them. Without --display it starts its own Xvfb. The pictures are the
program's own (G64_TEST_SHOTS). Their folder is deleted at the end unless the test fails or --keep is given.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import Program, check  # noqa: E402
from vr_window import read_png  # noqa: E402

WAIT = ["w"] * 12
# SINGLEPLAYER, then its first row that can be chosen: NEW GAME, as no file was played.
KEYS = ["w"] * 40 + ["a"] + WAIT[:3] + ["a"]
# The entrance at level bit k leads to the level of bit TO[k]: Atlantis's five doors and the doors they take.
TO = [7, 15, 22, 13, 24, 5, 6, 0, 8, 9, 10, 11, 12, 3, 14, 1, 16, 17, 18, 19, 20, 21, 2, 23, 4, 25, 26, 27, 28, 29]
# No moved entrances: each entrance stays the game's.
OWN = [-1] * 30
FRAMES = (200, 320)
HASH = 340
# In a 960x720 window: the inside of the middle portrait's frame (its top is above the picture), and the floor.
PORTRAIT = (420, 5, 530, 85)
FLOOR = (600, 560, 680, 600)


def slot_level(bit):
    """The level behind level bit bit in the game (G64ApSlotLevel in weemitt's g64ap.c)."""
    if bit < 25:
        return 10 + bit
    return 35 + bit % 5 if bit % 5 < 3 else (38 if bit % 5 == 3 else 41)


def mean_diff(a, b, box):
    x0, y0, x1, y1 = box
    total = sum(abs(a[y][x] - b[y][x]) for y in range(y0, y1) for x in range(x0, x1))
    return total / ((x1 - x0) * (y1 - y0))


def run(args, work, display, name, extra, blend, to):
    prefix = os.path.join(work, name + "-")
    folder = os.path.join(work, name, "g64coopdx", "Glover")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write("[solo]\nsolo_blend=%d\n" % blend)
    env = {"G64_LAUNCHER_KEYS": ",".join(KEYS), "G64_TEST_AP_ENTRANCES": "1:" + ",".join(str(t) for t in to),
           "G64_TEST_SHOTS": prefix + ":" + ",".join(str(f) for f in FRAMES), "G64_TEST_HASH": str(HASH),
           "WEEMITT_WINDOW_SIZE": "960x720"}
    env.update(extra)
    p = Program(args, work, name, display, env, ["--launcher", "--level", "42"])
    try:
        m = p.wait_for(r"test hash: solo frame %d: ([0-9a-f]+)" % HASH, 300)
        levels = p.wait_for(r"the wayroom's portraits show levels([ 0-9]*)\n", 5)
    finally:
        p.stop()
    pictures = []
    for f in FRAMES:
        path = prefix + "%05u.png" % f
        pictures.append(read_png(path)[2] if os.path.exists(path) else None)
    shown = [int(v) for v in levels.group(1).split()] if levels else None
    return (m.group(1) if m else None), shown, pictures


def pair(args, work, display, blend, to):
    ok = True
    moved = to != OWN
    what = ("with solo_blend" if blend else "with whole frames") + ("" if moved else ", without moved entrances")
    name = "%d%s" % (blend, "" if moved else "-own")
    on_hash, on_levels, on = run(args, work, display, "flyovers" + name, {}, blend, to)
    off_hash, off_levels, off = run(args, work, display, "plain" + name, {"G64_TEST_NO_FLYOVERS": "1"}, blend, to)
    want = [slot_level(to[k] if to[k] >= 0 else k) for k in range(5)]
    ok &= check(on_levels == want, "%s: the portraits show the levels behind Atlantis's doors in the seed: %s, %s"
                % (what, on_levels, want))
    have = all(p is not None for p in on + off)
    ok &= check(have, "%s: both games took their pictures" % what)
    if have:
        change = mean_diff(on[0], on[1], PORTRAIT)
        floor = mean_diff(on[0], on[1], FLOOR)
        ok &= check(change > 4.0 and floor < 1.0,
                    "%s: the middle portrait's flyover plays: it changes by %.1f from frame %d to %d, the floor by "
                    "%.1f" % (what, change, FRAMES[0], FRAMES[1], floor))
        still = mean_diff(off[0], off[1], PORTRAIT)
        other = mean_diff(on[1], off[1], PORTRAIT)
        ok &= check(still < 1.0 and other > 4.0,
                    "%s: without flyovers the portrait stays the game's (it changes by %.1f) and differs from the "
                    "flyover's by %.1f" % (what, still, other))
    ok &= check(on_hash is not None and on_hash == off_hash,
                "%s: the same hash at frame %d with and without the flyovers (%s, %s)" % (what, HASH, on_hash,
                                                                                          off_hash))
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default=os.environ.get("GLOVER_ROM", ""))
    ap.add_argument("--exe", required=True)
    ap.add_argument("--display")
    ap.add_argument("--keep", action="store_true")
    args = ap.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("skipped: no ROM")
        return 0
    if not args.display and not shutil.which("Xvfb"):
        print("skipped: no Xvfb")
        return 0
    xvfb = None
    display = args.display
    if not display:
        rd, wr = os.pipe()
        xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"],
                                pass_fds=(wr,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(wr)
        display = ":" + os.read(rd, 16).decode().strip()
    work = tempfile.mkdtemp(prefix="ap-window-")
    ok = True
    try:
        ok &= pair(args, work, display, 0, TO)
        ok &= pair(args, work, display, 1, TO)
        ok &= pair(args, work, display, 0, OWN)
    finally:
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("the pictures: %s" % work)
    print("%s an Archipelago run's portraits in the window" % ("ok  " if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
