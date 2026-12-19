#!/usr/bin/env python3
"""Writes Glod's roads into script.lua, between the lines "-- ROADS BEGIN" and "-- ROADS END".

A road is a track that Glod builds itself (docs/podrace/redesign.md). This file holds each road as a few control
points: x, y, z and the half width. A smooth closed curve (Catmull-Rom) goes through them. The curve is cut into
points the same way apart and stored as text, as make_tracks.py stores a line. The roads are the pack's own data.

Usage: make_roads.py [--check]   (--check prints each road's numbers and writes nothing)
"""
import math
import os
import sys

from make_tracks import one, three

HERE = os.path.dirname(os.path.abspath(__file__))
POINTS = 250  # a line holds at most 256

# level: (scale x, y, z in hundredths, control points)
ROADS = {
    # The training course: the practice road. A wide loop round the course, with two long straights, fast sweeps
    # and one S.
    9: ((250, 40, 200), [
        (0, 400, -4950, 200), (2860, 400, -4950, 200), (5720, 430, -4290, 185), (7260, 520, -1980, 185),
        (7040, 640, 660, 185), (5720, 700, 2530, 185), (3300, 640, 3520, 185), (990, 520, 3190, 185),
        (-1210, 430, 3850, 185), (-3520, 400, 4620, 185), (-5940, 430, 3960, 185), (-7370, 520, 1650, 185),
        (-7260, 600, -990, 185), (-5940, 520, -3520, 185), (-3300, 430, -4840, 200),
    ]),
}


def curve(ctrl, steps=64):
    """The closed Catmull-Rom curve through the control points, as many points close together."""
    n = len(ctrl)
    out = []
    for i in range(n):
        p0, p1, p2, p3 = ctrl[(i - 1) % n], ctrl[i], ctrl[(i + 1) % n], ctrl[(i + 2) % n]
        for s in range(steps):
            t = s / steps
            out.append(tuple(
                0.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t +
                       (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in range(4)))
    return out


def flat(a, b):
    return math.hypot(b[0] - a[0], b[2] - a[2])


def even(dense, count):
    """count points the same way apart along the closed curve."""
    n = len(dense)
    at = [0.0]
    for i in range(n):
        at.append(at[-1] + flat(dense[i], dense[(i + 1) % n]))
    total = at[-1]
    out, i = [], 0
    for k in range(count):
        d = total * k / count
        while at[i + 1] < d:
            i += 1
        t = (d - at[i]) / max(at[i + 1] - at[i], 1e-9)
        a, b = dense[i], dense[(i + 1) % n]
        out.append(tuple(a[j] + (b[j] - a[j]) * t for j in range(4)))
    return out, total


def numbers(pts):
    """The lap's length, the tightest curve's radius, the steepest slope, the narrowest half width."""
    n = len(pts)
    length = sum(flat(pts[i], pts[(i + 1) % n]) for i in range(n))
    tight, steep = 1e9, 0.0
    for i in range(n):
        a, b, c = pts[i - 1], pts[i], pts[(i + 1) % n]
        ab, bc, ca = flat(a, b), flat(b, c), flat(c, a)
        area = abs((b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])) / 2
        if area > 1e-6:
            tight = min(tight, ab * bc * ca / (4 * area))
        steep = max(steep, abs(c[1] - b[1]) / max(bc, 1e-9))
    return length, tight, steep, min(p[3] for p in pts)


def block(roads):
    out = ["-- ROADS BEGIN (written by make_roads.py)", "local ROADS = {"]
    for level in sorted(roads):
        scale, ctrl = roads[level]
        pts, _ = even(curve(ctrl), POINTS)
        line = "".join(three(p[0]) + three(p[1]) + three(p[2]) + one(p[3]) for p in pts)
        out.append("  [%d] = { \"lap\", %d, %d, %d," % ((level,) + scale))
        for i in range(0, len(line), 100):
            out.append("    \"%s\"%s" % (line[i:i + 100], " .." if i + 100 < len(line) else ","))
        out.append("    \"\",")
        out.append("    \"\" },")
    out.append("}")
    out.append("-- ROADS END")
    return "\n".join(out)


def main():
    for level in sorted(ROADS):
        pts, _ = even(curve(ROADS[level][1]), POINTS)
        print("road %d: lap %d units, tightest curve %d, steepest slope %.2f, narrowest half width %d" %
              ((level,) + numbers(pts)))
    if "--check" in sys.argv:
        return
    path = os.path.join(HERE, "script.lua")
    with open(path) as f:
        script = f.read()
    begin = script.index("-- ROADS BEGIN")
    end = script.index("-- ROADS END") + len("-- ROADS END")
    with open(path, "w") as f:
        f.write(script[:begin] + block(ROADS) + script[end:])


if __name__ == "__main__":
    main()
