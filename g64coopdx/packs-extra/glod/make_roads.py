#!/usr/bin/env python3
"""Writes Glod's roads into script.lua, between the lines "-- ROADS BEGIN" and "-- ROADS END".

A road is a track that Glod builds itself (docs/podrace/redesign.md). This file holds each road as a few control
points: x, y, z and the half width. A smooth closed curve (Catmull-Rom) goes through them. The curve is cut into
points the same way apart and stored as text: 10 characters a point. The roads are the pack's own data.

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

ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"


def three(v):
    """A coordinate as 3 characters: 2 units a step."""
    q = int(round(v / 2.0)) + 131072
    if not 0 <= q < 262144:
        raise ValueError("a number out of range: %r" % v)
    return ALPHABET[q >> 12] + ALPHABET[(q >> 6) & 63] + ALPHABET[q & 63]


def one(w):
    """A half width as 1 character: 8 units a step."""
    return ALPHABET[max(1, min(63, int(round(w / 8.0))))]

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

H15 = [
    900, 990, 1070, 1160, 1250, 1340, 1430, 1520, 1610, 1610, 1610, 1610, 1610, 1700, 1700, 1610, 1530, 1440,
    1340, 1250, 1160, 1070, 980, 890, 800, 710, 610, 520, 430, 340, 250, 160, 70, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 70, 170, 260, 350, 440,
    530, 620, 710, 800,
]
H16 = [
    -80, 10, 100, 180, 180, 200, 250, 340, 340, 250, 160, 70, -10, -10, -10, -10, -50, -50, -50, -50, -50, -50,
    -140, -230, -320, -410, -500, -590, -680, -770, -860, -950, -950, -950, -950, -950, -950, -950, -920, -840,
    -750, -660, -570, -480, -400, -310, -220, -130, -50, -40, -40, -30, -30, -30, -30, -30, -30, -30, -30, -30,
    10, 10, 10, -30, -30, -130, -230, -330, -420, -510, -590, -680, -690, -690, -690, -690, -690, -690, -690,
    -600, -520, -430, -340, -250, -170,
]
H17 = [
    1600, 1600, 1600, 1600, 1600, 1600, 1630, 1640, 1730, 1820, 1910, 2000, 2090, 2180, 2270, 2360, 2450, 2540,
    2630, 2720, 2810, 2900, 2990, 3080, 3180, 3270, 3360, 3450, 3540, 3630, 3720, 3810, 3900, 3900, 3810, 3720,
    3630, 3540, 3450, 3360, 3270, 3180, 3090, 3000, 2910, 2820, 2730, 2640, 2550, 2450, 2360, 2270, 2180, 2090,
    2000, 1910, 1820, 1730, 1640, 1550, 1460, 1370, 1280, 1190, 1100, 1010, 920, 830, 780, 780, 780, 780, 780,
    780, 780, 870, 960, 1050, 1140, 1230, 1320, 1410, 1510, 1600,
]
H20 = [
    -150, -60, 30, 120, 120, 100, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 100, 190, 280, 280, 280, 280,
    290, 290, 290, 290, 200, 110, 70, -20, -110, -200, -290, -380, -470, -560, -660, -750, -830, -910, -910,
    -910, -910, -910, -910, -910, -870, -780, -780, -780, -780, -780, -780, -780, -780, -770, -690, -600, -600,
    -690, -710, -710, -710, -740, -790, -790, -790, -790, -790, -790, -790, -790, -700, -610, -510, -420, -330,
    -240,
]
H21 = [
    350, 440, 530, 620, 710, 790, 880, 880, 790, 720, 720, 720, 720, 630, 530, 440, 340, 250, 160, 80, 80, 80,
    80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80,
    80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80, 80,
    80, 80, 80, 80, 80, 80, 90, 180, 270,
]
H22 = [
    1120, 1120, 1120, 1100, 1100, 1100, 1100, 1100, 1100, 1100, 1190, 1280, 1370, 1460, 1460, 1420, 1420, 1420,
    1420, 1420, 1420, 1420, 1420, 1330, 1240, 1150, 1060, 970, 880, 790, 700, 610, 520, 430, 340, 250, 160, 70,
    -20, -110, -200, -290, -380, -470, -560, -650, -740, -830, -920, -1010, -1070, -1070, -1070, -1070, -1070,
    -1070, -1070, -980, -890, -800, -710, -620, -530, -440, -350, -260, -170, -80, 10, 100, 190, 280, 370, 460,
    550, 640, 730, 830, 920, 1010, 1100, 1190, 1190, 1160,
]
H25 = [
    930, 930, 930, 930, 870, 870, 870, 870, 870, 870, 870, 960, 960, 870, 780, 690, 610, 520, 420, 330, 240,
    150, 60, -30, -120, -210, -310, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330,
    -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330, -330,
    -330, -330, -330, -330, -330, -310, -220, -130, -40, 60, 150, 240, 330, 420, 510, 600, 700, 790, 880, 970,
    970, 930, 930,
]
H26 = [
    -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1260, -1260, -1260, -1260,
    -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260,
    -1260, -1260, -1260, -1260, -1260, -1230, -1140, -1050, -960, -880, -880, -910, -990, -990, -990, -1080,
    -1110, -1170, -1170, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180, -1180,
    -1180, -1180, -1180, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260,
    -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1260, -1180,
]
H27 = [
    100, 100, 100, 90, 0, -90, -180, -230, -250, -250, -250, -250, -250, -250, -250, -250, -250, -250, -250,
    -250, -250, -340, -430, -520, -610, -700, -790, -880, -980, -1070, -1160, -1250, -1340, -1350, -1350, -1350,
    -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1350, -1280, -1190,
    -1100, -1010, -920, -830, -740, -650, -560, -470, -380, -290, -200, -110, -20, 70, 70, 70, 70, 70, 70, 70,
    -10, -110, -150, -150, -150, -150, -150, -150, -150, -60, 30, 120, 120,
]
H30 = [
    800, 890, 980, 1070, 1070, 980, 890, 800, 730, 730, 730, 730, 730, 730, 730, 820, 820, 730, 640, 550, 550,
    550, 550, 550, 550, 550, 550, 550, 550, 460, 370, 320, 320, 310, 220, 130, 40, -50, -150, -240, -320, -400,
    -480, -560, -630, -710, -780, -830, -830, -830, -830, -830, -830, -830, -830, -830, -830, -830, -830, -830,
    -830, -830, -830, -750, -660, -570, -480, -390, -300, -210, -110, -20, 70, 160, 250, 340, 430, 520, 620, 710,
]
H31 = [
    480, 570, 650, 740, 830, 920, 920, 920, 830, 740, 650, 570, 470, 390, 390, 390, 390, 390, 390, 390, 450,
    480, 570, 660, 660, 570, 480, 390, 300, 210, 120, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 40, 130, 220, 300,
    390,
]
H32 = [
    330, 330, 250, 160, 70, -30, -110, -200, -300, -360, -450, -540, -630, -720, -810, -870, -870, -870, -870,
    -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870,
    -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -870, -850,
    -760, -670, -580, -490, -400, -310, -220, -130, -40, 50, 140, 230, 300, 390, 410, 500, 520, 560, 560, 560,
    570, 570, 480, 390, 330, 330, 330, 330, 330,
]
H35 = [
    -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680,
    -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -680, -660, -570, -480, -390, -300, -210,
    -120, -20, 70, 160, 240, 320, 400, 480, 550, 590, 670, 700, 700, 700, 700, 700, 700, 760, 840, 920, 1000,
    1000, 920, 830, 740, 640, 550, 460, 370, 280, 190, 100, 0, -90, -180, -270, -360, -450, -540, -630, -680,
    -680, -680, -680,
]
H36 = [
    1850, 1850, 1850, 1850, 1850, 1850, 1850, 1870, 1870, 1780, 1690, 1600, 1500, 1410, 1310, 1220, 1130, 1130,
    1130, 1130, 1130, 1130, 1130, 1170, 1260, 1350, 1440, 1530, 1620, 1710, 1800, 1890, 1980, 2080, 2170, 2170,
    2170, 2130, 2130, 2130, 2130, 2130, 2130, 2130, 2160, 2160, 2160, 2070, 1980, 1890, 1890, 1890, 1890, 1890,
    1890, 1890, 1970, 2060, 2150, 2180, 2180, 2180, 2180, 2180, 2090, 1990, 1890, 1790, 1700, 1700, 1700, 1700,
    1700, 1700, 1700, 1760, 1850, 1940, 2020, 2110, 2200, 2200, 2110, 2030, 1940,
]
H37 = [
    1320, 1350, 1440, 1530, 1530, 1530, 1440, 1350, 1260, 1170, 1080, 990, 900, 810, 720, 710, 710, 620, 530,
    440, 350, 260, 170, 80, -10, -100, -200, -290, -380, -470, -560, -600, -600, -600, -600, -600, -600, -600,
    -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600, -600,
    -600, -600, -600, -600, -600, -600, -600, -580, -490, -400, -310, -220, -130, -40, 50, 140, 230, 320, 410,
    500, 590, 690, 780, 870, 960, 1050, 1140, 1230,
]

H0 = [
    -50, 40, 130, 220, 310, 400, 490, 530, 530, 440, 400, 400, 400, 400, 400, 390, 300, 210, 120, 30, 20, 20,
    20, 20, 20, 20, 20, 110, 110, 110, 110, 110, 140, 240, 240, 240, 170, 170, 170, 170, 170, 120, 120, 120,
    120, 120, 120, 120, 160, 250, 340, 430, 500, 580, 580, 500, 420, 340, 260, 170, 80, -20, -110, -200, -290,
    -380, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -410, -320, -230, -140,
]
H1 = [
    150, 240, 330, 420, 510, 510, 420, 400, 400, 400, 400, 400, 400, 400, 400, 490, 580, 580, 580, 580, 580,
    580, 600, 690, 690, 610, 610, 520, 430, 340, 310, 310, 310, 310, 310, 310, 310, 400, 490, 580, 580, 490,
    400, 310, 220, 130, 40, -50, -140, -230, -320, -410, -420, -420, -420, -420, -420, -420, -420, -420, -420,
    -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -420, -400,
    -310, -220, -130, -40, 60,
]
H8 = [
    1100, 1190, 1280, 1360, 1450, 1540, 1630, 1720, 1800, 1890, 1980, 1980, 1890, 1790, 1700, 1600, 1510, 1420,
    1330, 1240, 1140, 1050, 960, 870, 780, 690, 600, 510, 420, 330, 240, 150, 60, -30, -120, -130, -130, -130,
    -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130,
    -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -130, -120, -40, 50,
    140, 230, 310, 400, 490, 580, 670, 750, 840, 930, 1010,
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
    # Carnival 1. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    15: ((300, 300, 300), line(-7571, 84, 345, [
        ("s", 7600), ("r", 3200, 180), ("s", 1602), ("l", 2600, 25), ("r", 2600, 50), ("l", 2600, 25), ("s",
        1602), ("r", 3200, 180)], 190, H15)),
    # Carnival 2. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    16: ((300, 300, 300), line(3000, 4600, 270, [
        ("s", 4400), ("l", 2100, 90), ("s", 7700), ("l", 2100, 180), ("s", 3500), ("r", 2100, 90), ("s",
        1500), ("l", 2100, 180), ("s", 1300)], 190, H16)),
    # Carnival 3. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    17: ((300, 300, 300), line(3000, 6000, 270, [
        ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120)], 190, H17)),
    # Pirates 1. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    20: ((300, 300, 300), line(8800, -3009, 240, [
        ("s", 7600), ("l", 3200, 180), ("s", 1602), ("r", 2600, 25), ("l", 2600, 50), ("r", 2600, 25), ("s",
        1602), ("l", 3200, 180)], 190, H20)),
    # Pirates 2. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    21: ((300, 300, 300), line(3900, 1900, 270, [
        ("s", 4400), ("r", 2100, 90), ("s", 7700), ("r", 2100, 180), ("s", 3500), ("l", 2100, 90), ("s",
        1500), ("r", 2100, 180), ("s", 1300)], 190, H21)),
    # Pirates 3. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    22: ((300, 300, 300), line(8700, -1500, 180, [
        ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120)], 190, H22)),
    # Prehistoric 1. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    25: ((300, 300, 300), line(216, -1129, 285, [
        ("s", 7600), ("r", 3200, 180), ("s", 1602), ("l", 2600, 25), ("r", 2600, 50), ("l", 2600, 25), ("s",
        1602), ("r", 3200, 180)], 190, H25)),
    # Prehistoric 2. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    26: ((300, 300, 300), line(20069, -575, 255, [
        ("s", 4400), ("l", 2100, 90), ("s", 7700), ("l", 2100, 180), ("s", 3500), ("r", 2100, 90), ("s",
        1500), ("l", 2100, 180), ("s", 1300)], 190, H26)),
    # Prehistoric 3. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    27: ((300, 300, 300), line(7023, 4232, 345, [
        ("s", 7200), ("r", 2600, 120), ("s", 7200), ("r", 2600, 120), ("s", 7200), ("r", 2600, 120)], 190, H27)),
    # Fear 1. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    30: ((300, 300, 300), line(9671, -12384, 165, [
        ("s", 7600), ("l", 3200, 180), ("s", 1602), ("r", 2600, 25), ("l", 2600, 50), ("r", 2600, 25), ("s",
        1602), ("l", 3200, 180)], 190, H30)),
    # Fear 2. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    31: ((300, 300, 300), line(7525, -3631, 195, [
        ("s", 4400), ("l", 2100, 90), ("s", 7700), ("l", 2100, 180), ("s", 3500), ("r", 2100, 90), ("s",
        1500), ("l", 2100, 180), ("s", 1300)], 190, H31)),
    # Fear 3. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    32: ((200, 200, 200), line(-5700, -11818, 60, [
        ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120)], 190, H32)),
    # Space 1. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    35: ((300, 300, 300), line(7400, 8400, 180, [
        ("s", 7600), ("r", 3200, 180), ("s", 1602), ("l", 2600, 25), ("r", 2600, 50), ("l", 2600, 25), ("s",
        1602), ("r", 3200, 180)], 190, H35)),
    # Space 2. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    36: ((300, 300, 300), line(4144, -11456, 45, [
        ("s", 4400), ("r", 2100, 90), ("s", 7700), ("r", 2100, 180), ("s", 3500), ("l", 2100, 90), ("s",
        1500), ("r", 2100, 180), ("s", 1300)], 190, H36)),
    # Space 3. Its place comes from a search: the most of the level's floor under the road, then the least climbing.
    37: ((300, 300, 300), line(2700, 2700, 270, [
        ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120)], 190, H37)),
    # Hub 1, for the Castle Cup. Its place comes from the search.
    0: ((300, 300, 300), line(6400, 3591, 240, [
        ("s", 7600), ("l", 3200, 180), ("s", 1602), ("r", 2600, 25), ("l", 2600, 50), ("r", 2600, 25), ("s",
        1602), ("l", 3200, 180)], 190, H0)),
    # Hub 2, for the Castle Cup. Its place comes from the search.
    1: ((300, 300, 300), line(900, 6418, 300, [
        ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120), ("s", 7200), ("l", 2600, 120)], 190, H1)),
    # The crystal cave, for the Castle Cup. Its place comes from the search.
    8: ((300, 300, 300), line(0, 3400, 270, [
        ("s", 4400), ("r", 2100, 90), ("s", 7700), ("r", 2100, 180), ("s", 3500), ("l", 2100, 90), ("s",
        1500), ("r", 2100, 180), ("s", 1300)], 190, H8)),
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


def lift(ctrl, floor, slope=SLOPE):
    """The control points with heights that clear the floor. floor(x, z) gives the level's floor at a place, or a
    value under -1e8 for none. Returns the points and how many places of the road are still too low."""
    steps = 64
    ctrl = [list(c) for c in ctrl]
    n = len(ctrl)
    low = 0

    def gentle():
        # A low point next to a high one is lifted.
        for _ in range(4 * n):
            for c in range(n):
                for o in ((c - 1) % n, (c + 1) % n):
                    d = math.hypot(ctrl[o][0] - ctrl[c][0], ctrl[o][2] - ctrl[c][2])
                    ctrl[c][1] = max(ctrl[c][1], ctrl[o][1] - slope * d)

    for _ in range(40):
        dense = curve([tuple(c) for c in ctrl], steps)
        need = [-1e9] * n
        low = 0
        for i, x, z in footprint(dense):
            y = floor(x, z)
            if y < -1e8:
                continue
            # The two control points at the ends of this stretch of the curve carry it.
            short = y + CLEAR - dense[i][1]
            for c in (i // steps, (i // steps + 1) % n):
                need[c] = max(need[c], y + CLEAR, ctrl[c][1] + short)
            low += short > 1
        for c in range(n):
            ctrl[c][1] = max(ctrl[c][1], need[c])
        # A dip shorter than 7 points is filled: the road doesn't go down between two rises close together.
        up = [max(ctrl[(c + k) % n][1] for k in range(-3, 4)) for c in range(n)]
        for c in range(n):
            ctrl[c][1] = max(ctrl[c][1], min(up[(c + k) % n] for k in range(-3, 4)))
        gentle()
        if low == 0:
            break
    return [(c[0], math.ceil(c[1] / 10) * 10, c[2], c[3]) for c in ctrl], low


def fit(level, path, slope=SLOPE):
    scale, ctrl = ROADS[level]
    floor = {}
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) == 4 and p[0].lstrip("-").isdigit():
                floor[(int(p[0]), int(p[1]))] = float(p[2])
    ctrl, low = lift(ctrl, lambda x, z: floor.get((round(x), round(z)), -1e9), slope)
    print("road %d: %d places of the road under the level's floor plus %d" % (level, low, CLEAR))
    print(", ".join("(%d, %d, %d, %d)" % c for c in ctrl))
    print("heights: [%s]" % ", ".join("%d" % c[1] for c in ctrl))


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
