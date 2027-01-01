#!/usr/bin/env python3
"""Non-stop's portraits' flyovers (docs/non-stop.md, "The portraits' flyovers") in the window under Xvfb.

LOAD PACK plays Non-stop alone in the super-wayroom, three times, with no input. G64_TEST_VIEW_AT holds the view's
camera in Carnival's part, in front of its first three doors. The window takes pictures at frames 400 and 700.

1. With the flyovers. The middle portrait's picture changes from frame 400 to 700: its flyover plays. The floor below
   it stays the same.
2. With G64_TEST_NO_FLYOVERS. The middle portrait shows the game's own picture at both frames: it stays the same, and
   differs from the flyover's.

The two games give the same hash at frame 600: the flyovers change nothing in the game.

3. With the flyovers in a 1280x720 window and --widescreen horplus. The hearts are in the same place at frames 400 and
   401, and the left door's name is over it: the names follow the view's camera.

    tests/rom/nonstop_window.py --rom ROM --exe weemitt/build/studio64/weemitt-studio [--display :N] [--keep]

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

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WAIT = ["w"] * 12
KEYS = ["a"] + WAIT + ["down", "a"] + WAIT + ["down", "down", "a"] + WAIT + ["a"] + WAIT + ["a"]
# Carnival's part, 715 units in front of its doors, a little high.
VIEW = "-7000,180,850,-7000,140,133"
FRAMES = (400, 700)
WIDE_FRAMES = (400, 401)
# In a 960x720 window: the inside of the middle portrait's frame, and the floor below the doors.
PORTRAIT = (445, 335, 545, 400)
FLOOR = (300, 600, 420, 700)
# In a 1280x720 window with the view widened: the hearts at the left edge, and the start of the left door's name over
# the wall.
HEARTS = (60, 600, 220, 660)
NAME = (255, 350, 330, 388)


def mean_diff(a, b, box):
    x0, y0, x1, y1 = box
    total = sum(abs(a[y][x] - b[y][x]) for y in range(y0, y1) for x in range(x0, x1))
    return total / ((x1 - x0) * (y1 - y0))


def run(args, work, display, name, extra, frames=FRAMES, more=()):
    prefix = os.path.join(work, name + "-")
    env = {"G64_LAUNCHER_KEYS": ",".join(["w"] * 40 + KEYS), "G64_TEST_VIEW_AT": VIEW,
           "G64_TEST_SHOTS": prefix + ":" + ",".join(str(f) for f in frames), "G64_TEST_HASH": "600",
           "G64_TEST_LEAVE": str(FRAMES[-1] + 30), "WEEMITT_WINDOW_SIZE": "960x720"}
    env.update(extra)
    p = Program(args, work, name, display, env,
                ["--pack", os.path.join(ROOT, "packs-extra", "non-stop")] + list(more))
    try:
        m = p.wait_for(r"test hash: host frame 600: ([0-9a-f]+)", 400)
        ended = p.wait_for(r"back to the start screen", 200) is not None
    finally:
        p.stop()
    pictures = []
    for f in frames:
        path = prefix + "%05u.png" % f
        pictures.append(read_png(path)[2] if os.path.exists(path) else None)
    return (m.group(1) if m else None), ended, pictures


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
    work = tempfile.mkdtemp(prefix="nonstop-window-")
    ok = True
    try:
        on_hash, on_end, on = run(args, work, display, "flyovers", {})
        off_hash, off_end, off = run(args, work, display, "plain", {"G64_TEST_NO_FLYOVERS": "1"})
        _, _, wide = run(args, work, display, "wide", {"WEEMITT_WINDOW_SIZE": "1280x720"}, WIDE_FRAMES,
                         ["--widescreen", "horplus"])
        ok &= check(on_end and off_end, "both games go back to the start screen")
        have = all(p is not None for p in on + off)
        ok &= check(have, "both games took their pictures")
        if have:
            moved = mean_diff(on[0], on[1], PORTRAIT)
            floor = mean_diff(on[0], on[1], FLOOR)
            ok &= check(moved > 4.0 and floor < 1.0,
                        "the middle portrait's flyover plays: it changes by %.1f from frame %d to %d, the floor by "
                        "%.1f" % (moved, FRAMES[0], FRAMES[1], floor))
            still = mean_diff(off[0], off[1], PORTRAIT)
            other = mean_diff(on[1], off[1], PORTRAIT)
            ok &= check(still < 1.0 and other > 4.0,
                        "without flyovers the portrait stays the game's (it changes by %.1f) and differs from the "
                        "flyover's by %.1f" % (still, other))
        have = all(p is not None for p in wide)
        ok &= check(have, "the widened game took its pictures")
        if have:
            hud = mean_diff(wide[0], wide[1], HEARTS)
            ok &= check(hud < 1.0, "the widened picture's hearts stay in place from frame %d to %d (they change by "
                        "%.1f)" % (WIDE_FRAMES[0], WIDE_FRAMES[1], hud))
            x0, y0, x1, y1 = NAME
            white = sum(1 for y in range(y0, y1) for x in range(x0, x1) if wide[0][y][x] >= 250)
            ok &= check(white > 100, "the door in front of the view's camera has its name over it (%d white pixels)"
                        % white)
        ok &= check(on_hash is not None and on_hash == off_hash,
                    "the same hash at frame 600 with and without the flyovers (%s, %s)" % (on_hash, off_hash))
    finally:
        if xvfb:
            xvfb.terminate()
            xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("the pictures: %s" % work)
    print("%s Non-stop's portraits in the window" % ("ok  " if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
