#!/usr/bin/env python3
"""Writes Glod's roads into script.lua, between the lines "-- ROADS BEGIN" and "-- ROADS END".

A road is a track that Glod builds itself (docs/podrace/redesign.md). This file holds each road as a few control
points: x, y, z and the half width. A smooth closed curve (Catmull-Rom) goes through them. The curve is cut into
points the same way apart and stored as text, as make_tracks.py stores a line. The roads are the pack's own data.

Usage: make_roads.py [--check]   (--check prints each road's numbers and writes nothing)
       make_roads.py --places LEVEL          (prints places along the road, for the heights tool)
       make_roads.py --map LEVEL FILE        (writes an SVG of the road from above)
       make_roads.py --fit LEVEL HEIGHTS [SLOPE]  (prints the road's control points with heights that clear the level)

A road must stay clear of its level. The heights tool gives the level's floor on the machine that runs it, from the
player's own ROM: build/tests/podrace ROM heights LEVEL SX SY SZ PLACES > HEIGHTS. --fit lifts each control point
over the floor under its stretch of road, and keeps the slopes gentle. A control point's own height is its least
height. The heights file is made from the ROM: never commit it.
"""
import math
import os
import sys

from make_tracks import one, three

HERE = os.path.dirname(os.path.abspath(__file__))
POINTS = 250  # a line holds at most 256

# level: (scale x, y, z in hundredths, control points)
def line(x, z, heading, parts, half, heights=None, every=450.0):
    """Control points along straights and arcs. heading is in degrees: 0 is +x, 90 is +z. A part is ("s", length),
    ("l", radius, degrees) or ("r", radius, degrees); "l" turns toward lower headings. heights gives each point's
    height, as --fit prints them. The parts must end where they start: the gap is printed if they don't."""
    pts = []
    h = math.radians(heading)
    x0, z0 = x, z
    for part in parts:
        if part[0] == "s":
            n = max(1, round(part[1] / every))
            for k in range(n):
                pts.append((x + math.cos(h) * part[1] * k / n, z + math.sin(h) * part[1] * k / n))
            x, z = x + math.cos(h) * part[1], z + math.sin(h) * part[1]
        else:
            side = -1.0 if part[0] == "l" else 1.0
            r, turn = part[1], math.radians(part[2])
            cx, cz = x - math.sin(h) * r * side, z + math.cos(h) * r * side
            n = max(1, round(r * turn / every))
            for k in range(n):
                a = h + side * turn * k / n
                pts.append((cx + math.sin(a) * r * side, cz - math.cos(a) * r * side))
            h += side * turn
            x, z = cx + math.sin(h) * r * side, cz - math.cos(h) * r * side
    if math.hypot(x - x0, z - z0) > 5.0:
        print("line: the end is %.0f, %.0f from the start" % (x - x0, z - z0))
    if heights is None:
        heights = [0] * len(pts)
    return [(round(px), heights[k], round(pz), half) for k, (px, pz) in enumerate(pts)]


# Each control point's height on a road made with line(), as --fit prints them.
H10 = [
    1850, 1850, 1720, 1590, 1450, 1320, 1190, 1060, 930, 790, 660, 530, 400, 340, 340, 330, 330, 310, 210, 190,
    190, 70, 30, 20, 20, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 70, 140, 210, 280, 360, 430, 500, 570, 640, 710, 780, 850, 920, 1000, 1070, 1140, 1210, 1280, 1350,
    1420, 1490, 1570, 1640, 1710, 1780, 1850,
]
H11 = [
    90, 100, 150, 190, 280, 370, 370, 370, 370, 370, 370, 370, 370, 370, 370, 370, 370, 370, 390, 390, 380, 380,
    380, 280, 190, 100, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80,
]
H12 = [
    1320, 1410, 1490, 1580, 1590, 1590, 1590, 1510, 1560, 1650, 1730, 1830, 1920, 1920, 1880, 1790, 1700, 1600,
    1510, 1420, 1330, 1330, 1330, 1330, 1240, 1150, 1060, 960, 870, 780, 700, 790, 790, 790, 790, 710, 620, 530,
    440, 360, 270, 180, 90, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10,
    90, 180, 270, 360, 440, 530, 620, 710, 800, 880, 970, 1060, 1150, 1230,
]

ROADS = {
    # The training course: the practice road. A wide loop round the course, with two long straights, fast sweeps
    # and one S.
    9: ((250, 40, 200), [
        (0, 400, -4950, 200), (2860, 400, -4950, 200), (5720, 430, -4290, 185), (7260, 520, -1980, 185),
        (7040, 640, 660, 185), (5720, 700, 2530, 185), (3300, 640, 3520, 185), (990, 520, 3190, 185),
        (-1210, 430, 3850, 185), (-3520, 400, 4620, 185), (-5940, 430, 3960, 185), (-7370, 520, 1650, 185),
        (-7260, 600, -990, 185), (-5940, 520, -3520, 185), (-3300, 430, -4840, 200),
    ]),
    # Atlantis 1: over the hall's north wall and down into it, along the hall to the sea, a wide turn over the water,
    # and back north outside the hall's east wall with one bend.
    10: ((300, 300, 300), line(0, -8400, 90, [
        ("s", 8800), ("l", 3000, 180), ("s", 2202), ("r", 2600, 25), ("l", 2600, 50), ("r", 2600, 25), ("s", 2203),
        ("l", 3000, 180)], 190, H10)),
    # Atlantis 2: south down the long walkway, a wide turn round its far end, back up the east side with one bend,
    # and a wide turn into the open floor by the block.
    11: ((300, 300, 300), line(-400, -200, 90, [
        ("s", 7200), ("l", 3500, 180), ("s", 1402), ("r", 2600, 25), ("l", 2600, 50), ("r", 2600, 25), ("s", 1403),
        ("l", 3500, 180)], 190, H11)),
    # Atlantis 3: north up the channel, west down the ramp, across the basin's water, round the west and the south.
    12: ((300, 300, 300), line(7800, 7400, -90, [
        ("s", 4400), ("l", 2100, 90), ("s", 7700), ("l", 2100, 180), ("s", 3500), ("r", 2100, 90), ("s", 1500),
        ("l", 2100, 180), ("s", 1300)], 190, H12)),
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


CLEAR = 70.0   # a road is at least this far over the level's floor
SLOPE = 0.16   # the steepest rise for each unit along, between control points
ACROSS = (-1.0, -0.5, 0.0, 0.5, 1.0)


def footprint(dense):
    """Places under the road: across each of the curve's points, a little wider than the road."""
    n = len(dense)
    out = []
    for i in range(0, n, 4):
        a, b, c = dense[i - 1], dense[i], dense[(i + 1) % n]
        dx, dz = c[0] - a[0], c[2] - a[2]
        length = math.hypot(dx, dz) or 1.0
        rx, rz = -dz / length, dx / length
        for k in ACROSS:
            out.append((i, b[0] + rx * (b[3] + 60) * k, b[2] + rz * (b[3] + 60) * k))
    return out


def places(level):
    for _, x, z in footprint(curve(ROADS[level][1])):
        print("%d %d" % (round(x), round(z)))


def fit(level, path, slope=SLOPE):
    scale, ctrl = ROADS[level]
    floor = {}
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) == 4 and p[0].lstrip("-").isdigit():
                floor[(int(p[0]), int(p[1]))] = float(p[2])
    steps = 64
    ctrl = [list(c) for c in ctrl]
    n = len(ctrl)
    for _ in range(40):
        dense = curve([tuple(c) for c in ctrl], steps)
        need = [-1e9] * n
        low = 0
        for i, x, z in footprint(dense):
            y = floor.get((round(x), round(z)), -1e9)
            if y < -1e8:
                continue
            # The two control points at the ends of this stretch of the curve carry it.
            short = y + CLEAR - dense[i][1]
            for c in (i // steps, (i // steps + 1) % n):
                need[c] = max(need[c], y + CLEAR, ctrl[c][1] + short)
            low += short > 1
        for c in range(n):
            ctrl[c][1] = max(ctrl[c][1], need[c])
        # Gentle slopes: a low point next to a high one is lifted.
        for _ in range(4 * n):
            for c in range(n):
                for o in ((c - 1) % n, (c + 1) % n):
                    d = math.hypot(ctrl[o][0] - ctrl[c][0], ctrl[o][2] - ctrl[c][2])
                    ctrl[c][1] = max(ctrl[c][1], ctrl[o][1] - slope * d)
        if low == 0:
            break
    print("road %d: %d places of the road under the level's floor plus %d" % (level, low, CLEAR))
    print(", ".join("(%d, %d, %d, %d)" % (c[0], math.ceil(c[1] / 10) * 10, c[2], c[3]) for c in ctrl))
    print("heights: [%s]" % ", ".join("%d" % (math.ceil(c[1] / 10) * 10) for c in ctrl))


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


RADIUS_MIN = 1700.0  # the tightest curve a road may have
SLOPE_MAX = 0.35     # the steepest slope a road may have
LIMIT = 30000        # the farthest a point may lie from the level's middle, as the game checks


def broken(pts):
    """The rules a road breaks, as a list of texts."""
    length, tight, steep, narrow = numbers(pts)
    out = []
    if tight < RADIUS_MIN:
        out.append("a curve of radius %d (%d or more)" % (tight, RADIUS_MIN))
    if steep > SLOPE_MAX:
        out.append("a slope of %.2f (%.2f at most)" % (steep, SLOPE_MAX))
    if narrow < 150:
        out.append("a half width of %d (150 or more)" % narrow)
    if any(abs(v) > LIMIT for p in pts for v in p[:3]):
        out.append("a point farther than %d from the middle" % LIMIT)
    return out


def picture(level, path):
    """An SVG of the road from above: the road's edges, and a mark at its first point."""
    pts, _ = even(curve(ROADS[level][1]), POINTS)
    xs, zs = [p[0] for p in pts], [p[2] for p in pts]
    x0, z0, size = min(xs) - 600, min(zs) - 600, max(max(xs) - min(xs), max(zs) - min(zs)) + 1200
    d = " ".join("%s%d,%d" % ("M" if k == 0 else "L", p[0], p[2]) for k, p in enumerate(pts)) + " Z"
    with open(path, "w") as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="%d %d %d %d">\n' % (x0, z0, size, size))
        f.write('<path d="%s" fill="none" stroke="#444" stroke-width="%d"/>\n' % (d, 2 * pts[0][3]))
        f.write('<circle cx="%d" cy="%d" r="260" fill="#d33"/>\n</svg>\n' % (pts[0][0], pts[0][2]))


def main():
    if "--places" in sys.argv:
        return places(int(sys.argv[sys.argv.index("--places") + 1]))
    if "--fit" in sys.argv:
        i = sys.argv.index("--fit")
        return fit(int(sys.argv[i + 1]), sys.argv[i + 2], float(sys.argv[i + 3]) if len(sys.argv) > i + 3 else SLOPE)
    if "--map" in sys.argv:
        i = sys.argv.index("--map")
        return picture(int(sys.argv[i + 1]), sys.argv[i + 2])
    bad = 0
    for level in sorted(ROADS):
        pts, _ = even(curve(ROADS[level][1]), POINTS)
        print("road %d: lap %d units, tightest curve %d, steepest slope %.2f, narrowest half width %d" %
              ((level,) + numbers(pts)))
        for text in broken(pts):
            print("road %d breaks a rule: %s" % (level, text))
            bad += 1
    if bad:
        sys.exit(1)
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
