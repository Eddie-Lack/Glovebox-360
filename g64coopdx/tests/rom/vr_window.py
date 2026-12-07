#!/usr/bin/env python3
"""The VR view without a headset (--vr-test, docs/vr.md), in the window under Xvfb.

A game alone in Atlantis 1 (level 10), three times, with no input:

1. Without VR. Its hash at frame 300 is the one the others must give.
2. With --vr-test. The window shows the two eyes side by side. Each eye's picture has the level in it. The two
   differ by a small shift to the side: the right eye sees near things further left than the left eye does. The test
   head turns left by 0.35 radians from frame 200 to 225 and by 0.5 radians to 250: the left eye's picture moves to
   the right by about that angle (99 and 144 pixels of the 640 an eye has here).
3. With --vr-test, G64_VR_TEST_HOLD and G64_VR_TEST_SPEED=10: the head stays still for the draw, and only the views
   the game builds follow the test head, which turns ten times as fast (up to 9 degrees a game frame, as a real head
   may). The picture must stay where it is in frames 200 to 203 and 225, within a pixel. A wrong turn between the
   build and the draw would move it by twice the head's turn. A blend of the drawn frames between two game frames
   that differs from the blend of their views would make it shake.

The three games must give the same hash at frame 300: the head turns only this machine's picture.

Then the controllers (G64_VR_TEST_PAD feeds them through the same mapping as a headset's, src/client/vrinput.h), with
--vr-test and the test head held ahead (G64_VR_TEST_HEAD=0,0):

4. A, the left stick up and the right trigger from the controllers give the same hash as A, the stick up and Z from
   the window's pad (G64_TEST_INPUT). Both differ from a game with no input: the glove jumped and walked.
5. A snap turn to the right before the walk makes the glove walk another way: the hash differs. A snap to the right
   and one back to the left give the walk's hash again.
6. The menu button held 2 seconds recenters (the log says so) and sends no Start: the hash is the one with no input.

Then the sky: Pirates 1 (level 20) with the test head held at 2.6 radians to the left and 0.4 up. The backdrop lies on a
cylinder round the head (docs/vr.md, "The sky"): its clouds reach the eye's left edge. Where only the game's own view
showed it, that edge was one flat color.

    tests/rom/vr_window.py --exe weemitt/build/studio64/weemitt-studio [--keep]

It needs the ROM and Xvfb, and skips without them. The pictures are the program's own (G64_TEST_SHOTS). Their folder is
deleted at the end unless the test fails or --keep is given.
"""
import argparse
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startscreen import Program, check, free_port  # noqa: E402

EYE = 640  # each eye's width and height in the window's picture (a 1280x640 window)


def read_png(path):
    """A PNG of 8-bit RGB or RGBA as (width, height, rows of gray values)."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(path + ": not a PNG")
    at, idat, w, h, kind = 8, b"", 0, 0, 0
    while at < len(data):
        n, tag = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + n]
        if tag == b"IHDR":
            w, h, depth, kind = struct.unpack(">IIBB", body[:10])
            if depth != 8 or kind not in (2, 6):
                raise ValueError(path + ": not 8-bit RGB")
        elif tag == b"IDAT":
            idat += body
        at += 12 + n
    bpp = 3 if kind == 2 else 4
    raw = zlib.decompress(idat)
    stride = w * bpp
    prev = bytearray(stride)
    rows = []
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        rows.append([(line[x] * 3 + line[x + 1] * 6 + line[x + 2]) // 10 for x in range(0, stride, bpp)])
    return w, h, rows


def eye(rows, which, step=1):
    """One eye's picture from the window's (0 the left, 1 the right), every step-th pixel."""
    return [r[which * EYE:(which + 1) * EYE:step] for r in rows[::step]]


def shift(a, b, rows, dxs, dys):
    """The move (dx, dy) that takes picture a's rows to picture b best: b[y + dy][x + dx] is close to a[y][x]. A
    positive dx moves the picture to the right."""
    best = None
    w = len(a[0])
    for dy in dys:
        for dx in dxs:
            x0, x1 = max(0, -dx), min(w, w - dx)
            total, count = 0, 0
            for y in range(rows[0], rows[1]):
                ra, rb = a[y], b[y + dy]
                total += sum(abs(p - q) for p, q in zip(ra[x0:x1], rb[x0 + dx:x1 + dx]))
                count += x1 - x0
            score = total / max(count, 1)
            if best is None or score < best[0]:
                best = (score, dx, dy)
    return best


def busy(picture):
    """How much the gray values vary: a picture with a level in it varies, a blank one does not."""
    values = [v for r in picture for v in r]
    mean = sum(values) / len(values)
    return (sum((v - mean) ** 2 for v in values) / len(values)) ** 0.5


def run(args, work, display, name, env, extra, frames, level=10):
    """A game alone in level 10. Returns its hash at frame 300 and the pictures of the frames (paths), or None."""
    port = free_port(socket.SOCK_DGRAM)
    shots = os.path.join(work, name + "-")
    env = dict(env, WEEMITT_WINDOW_SIZE="1280x640", G64_TEST_HASH="300", SDL_VIDEO_WINDOW_POS="0,0")
    if frames:
        env["G64_TEST_SHOTS"] = shots + ":" + ",".join(str(f) for f in frames)
    program = Program(args, work, name, display, env,
                      ["--host", str(port), "--start-alone", "--start-level", str(level)] + extra)
    try:
        m = program.wait_for(r"test hash: host frame 300: ([0-9a-f]+)", 120)
        paths = ["%s%05d.png" % (shots, f) for f in frames]
        end = time.time() + 20
        while time.time() < end and not all(os.path.exists(p) for p in paths):
            time.sleep(0.2)
        time.sleep(0.5)
    finally:
        program.stop()
    if not m or not all(os.path.exists(p) for p in paths):
        return None, None
    return m.group(1), paths


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--keep", action="store_true", help="keep the pictures and the logs")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("vr_window: skipped, no ROM (set GLOVER_ROM)")
        return
    if shutil.which("Xvfb") is None:
        print("vr_window: skipped, no Xvfb")
        return
    work = tempfile.mkdtemp(prefix="vrwindow-")
    rd, wr = os.pipe()
    xvfb = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(wr), "-screen", "0", "1280x960x24"], pass_fds=(wr,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wr)
    display = ":" + os.read(rd, 16).decode().strip()
    ok = True
    try:
        ok = checks(args, work, display)
    finally:
        xvfb.terminate()
        xvfb.wait()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("vr_window: the pictures and the logs are in %s" % work)
        print("vr_window: %s" % ("ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)


def checks(args, work, display):
    ok = True
    flat, _ = run(args, work, display, "flat", {}, [], [])
    ok &= check(flat is not None, "without VR, the game gives its hash at frame 300")
    vr, shots = run(args, work, display, "vr", {}, ["--vr-test"], [200, 225, 250])
    ok &= check(vr is not None, "with --vr-test, the game gives its hash and its pictures")
    hold, held = run(args, work, display, "hold", {"G64_VR_TEST_HOLD": "1", "G64_VR_TEST_SPEED": "10"}, ["--vr-test"],
                     [200, 201, 202, 203, 225])
    ok &= check(hold is not None, "with the head held for the draw, the game gives its hash and its pictures")
    if not ok:
        return False
    ok &= check(flat == vr == hold, "the hashes at frame 300 are equal (%s, %s, %s)" % (flat, vr, hold))

    w, h, rows = read_png(shots[0])
    ok &= check((w, h) == (2 * EYE, EYE), "the window shows two eyes of %dx%d (%dx%d)" % (EYE, EYE, w, h))
    left, right = eye(rows, 0), eye(rows, 1)
    ok &= check(busy(left) > 10 and busy(right) > 10, "both eyes show the level (%.1f, %.1f)" %
                (busy(left), busy(right)))
    # The ground near the glove, below the panel's counts: the two eyes see it from 6.4 game units apart.
    score, dx, dy = shift(left, right, (440, 620), range(-30, 31), [0])
    differ = sum(abs(p - q) for ra, rb in zip(left, right) for p, q in zip(ra, rb)) / (EYE * EYE)
    ok &= check(differ > 0.2 and -25 <= dx <= -2,
                "the eyes differ (%.2f) by a small shift: the right eye sees the near ground %d pixels to the left"
                % (differ, -dx))

    # The head's turn, at a quarter of the pixels: below the counts at the top, above the ones at the bottom.
    pics = [eye(read_png(s)[2], 0, 4) for s in shots]
    turn = [shift(pics[0], pics[k], (65, 95), range(-50, 51), range(-5, 6)) for k in (1, 2)]
    ok &= check(18 <= turn[0][1] <= 32 and 30 <= turn[1][1] <= 42,
                "as the head turns left, the picture moves right (%d and %d pixels)"
                % (turn[0][1] * 4, turn[1][1] * 4))
    # At half the pixels: a move of one is two of the window's pixels.
    pics = [eye(read_png(s)[2], 0, 2) for s in held]
    moves = [shift(pics[0], pic, (130, 190), range(-8, 9), range(-4, 5))[1:] for pic in pics[1:]]
    ok &= check(all(abs(dx) <= 1 and abs(dy) <= 1 for dx, dy in moves),
                "with the head held for the draw, the picture stays while the views' head turns fast (%s)"
                % ", ".join("%d %d" % (dx * 2, dy * 2) for dx, dy in moves))
    ok &= controllers(args, work, display)
    ok &= sky(args, work, display)
    return ok


def sky(args, work, display):
    _, shots = run(args, work, display, "sky", {"G64_VR_TEST_HEAD": "2.6,0.4"}, ["--vr-test"], [200], level=20)
    if not check(shots is not None, "Pirates 1 gives its picture"):
        return False
    left = eye(read_png(shots[0])[2], 0)
    values = [left[y][x] for y in range(120, 300) for x in range(0, 100)]
    mean = sum(values) / len(values)
    spread = (sum((v - mean) ** 2 for v in values) / len(values)) ** 0.5
    return check(spread > 5, "the sky's clouds reach the eye's left edge, outside the game's own view (spread %.1f)"
                 % spread)


def controllers(args, work, display):
    ok = True
    still = {"G64_VR_TEST_HEAD": "0,0"}
    walk = "100-104:A:0:0:0:0:0:0:0:0;120-200:-:0:1:0:0:0:0:0:0;210-214:-:0:0:0:0:0:1:0:0"
    none, _ = run(args, work, display, "none", still, ["--vr-test"], [])
    pad, _ = run(args, work, display, "pad", dict(still, G64_TEST_INPUT="100-104:8000:0:0;120-200:0:0:80;210-214:2000:0:0"),
                 ["--vr-test"], [])
    vr, _ = run(args, work, display, "vrpad", dict(still, G64_VR_TEST_PAD=walk), ["--vr-test"], [])
    ok &= check(none is not None and pad is not None and vr is not None, "the controller games give their hashes")
    if not ok:
        return False
    ok &= check(vr == pad, "A, the left stick and the right trigger give the hash of A, the stick and Z (%s, %s)"
                % (vr, pad))
    ok &= check(vr != none, "the controllers moved the glove: the hash differs from no input (%s, %s)" % (vr, none))
    snap, _ = run(args, work, display, "snap", dict(still, G64_VR_TEST_PAD="60-62:-:0:0:1:0:0:0:0:0;" + walk),
                  ["--vr-test"], [])
    back, _ = run(args, work, display, "back", dict(still, G64_VR_TEST_PAD="60-62:-:0:0:1:0:0:0:0:0;"
                                                    "70-72:-:0:0:-1:0:0:0:0:0;" + walk), ["--vr-test"], [])
    ok &= check(snap is not None and snap != vr, "a snap turn first makes the glove walk another way (%s, %s)"
                % (snap, vr))
    ok &= check(back == vr, "a snap right and one left give the walk's hash again (%s, %s)" % (back, vr))
    program_out = os.path.join(work, "menu.out")
    held, _ = run(args, work, display, "menu", dict(still, G64_VR_TEST_PAD="100-140:M:0:0:0:0:0:0:0:0"),
                  ["--vr-test"], [])
    text = open(program_out).read() if os.path.exists(program_out) else ""
    ok &= check("vr: recentered (the menu button held)" in text, "the menu button held 2 seconds recenters")
    ok &= check(held == none, "it sends no Start: the hash is the one with no input (%s, %s)" % (held, none))
    return ok


if __name__ == "__main__":
    main()
