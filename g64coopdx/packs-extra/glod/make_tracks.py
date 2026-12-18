#!/usr/bin/env python3
"""Writes Glod's tracks into script.lua, between the lines "-- TRACKS BEGIN" and "-- TRACKS END".

The input is the line tool's output (build/tests/podrace ROM line ..., or make podlines): one LINES[level] = {...}
line of Lua for each track. The tool makes each line on the machine that runs it, from the player's own ROM. A line
holds only the pack's own data: the racing line's points and widths, and the decks.

Each track is stored as text. A point is 10 characters: x, y and z in 3 characters each, at 2 units a step, then the
half width in 1 character, at 8 units a step. A deck is 19 characters: both ends' x, y and z, then its half width.
A shortcut is 5 characters: the points where it leaves and rejoins the line in 2 characters each, then its half width.

Usage: make_tracks.py OUTPUT... (the files with the tool's lines)
"""
import os
import re
import sys

ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
MIN_POINTS = 20
HERE = os.path.dirname(os.path.abspath(__file__))


def three(v):
    q = int(round(v / 2.0)) + 131072
    if not 0 <= q < 262144:
        raise ValueError("a number out of range: %r" % v)
    return ALPHABET[q >> 12] + ALPHABET[(q >> 6) & 63] + ALPHABET[q & 63]


def two(v):
    q = int(v)
    if not 0 <= q < 4096:
        raise ValueError("a point out of range: %r" % v)
    return ALPHABET[q >> 6] + ALPHABET[q & 63]


def one(w):
    return ALPHABET[max(1, min(63, int(round(w / 8.0))))]


def numbers(text):
    return [float(x) for x in text.split(",") if x.strip()]


def read(paths):
    tracks = {}
    pattern = re.compile(r"LINES\[(\d+)\] = \{loop = (true|false), scale = \{(\d+), (\d+), (\d+)\}, "
                         r"points = \{([^}]*)\}, decks = \{([^}]*)\}(?:, cuts = \{([^}]*)\})?\}")
    for path in paths:
        with open(path) as f:
            for line in f:
                m = pattern.match(line.strip())
                if not m:
                    continue
                pts = numbers(m.group(6))
                decks = numbers(m.group(7))
                cuts = numbers(m.group(8) or "")
                if len(pts) // 4 < MIN_POINTS:
                    continue
                level = int(m.group(1))
                tracks[level] = {
                    "kind": "lap" if m.group(2) == "true" else "end",
                    "scale": (int(m.group(3)), int(m.group(4)), int(m.group(5))),
                    "line": "".join(three(pts[i]) + three(pts[i + 1]) + three(pts[i + 2]) + one(pts[i + 3])
                                    for i in range(0, len(pts), 4)),
                    "decks": "".join("".join(three(v) for v in decks[i:i + 6]) + one(decks[i + 6])
                                     for i in range(0, len(decks), 7)),
                    "cuts": "".join(two(cuts[i]) + two(cuts[i + 1]) + one(cuts[i + 2]) for i in range(0, len(cuts), 3)),
                }
    return tracks


def block(tracks):
    out = ["-- TRACKS BEGIN (written by make_tracks.py)", "local TRACKS = {"]
    for level in sorted(tracks):
        t = tracks[level]
        out.append("  [%d] = { \"%s\", %d, %d, %d," % ((level, t["kind"]) + t["scale"]))
        line = t["line"]
        for i in range(0, len(line), 100):
            out.append("    \"%s\"%s" % (line[i:i + 100], " .." if i + 100 < len(line) else ","))
        out.append("    \"%s\"," % t["decks"])
        out.append("    \"%s\" }," % t["cuts"])
    out.append("}")
    out.append("-- TRACKS END")
    return "\n".join(out)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    tracks = read(sys.argv[1:])
    path = os.path.join(HERE, "script.lua")
    with open(path) as f:
        script = f.read()
    begin = script.index("-- TRACKS BEGIN")
    end = script.index("-- TRACKS END") + len("-- TRACKS END")
    script = script[:begin] + block(tracks) + script[end:]
    with open(path, "w") as f:
        f.write(script)
    print("%d tracks: %s" % (len(tracks), " ".join(str(k) for k in sorted(tracks))))


if __name__ == "__main__":
    main()
