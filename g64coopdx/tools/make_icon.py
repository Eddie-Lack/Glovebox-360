#!/usr/bin/env python3
"""Writes the Windows program's icon, weemitt/src/port/g64coopdx.ico, from the window icon's map in
weemitt/src/port/platform.c (set_window_icon): a white glove on a red ball, drawn by hand. Needs Pillow."""
import os, re
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(ROOT, "weemitt/src/port/platform.c")).read()
body = src[src.index("static void set_window_icon"):]
rows = re.findall(r'"([.WRrh]{16})"', body)[:16]
assert len(rows) == 16
colors = {"W": (0xF4, 0xF4, 0xF4, 255), "R": (0xD0, 0x28, 0x28, 255), "r": (0x8C, 0x14, 0x14, 255),
          "h": (0xFF, 0x9A, 0x8A, 255), ".": (0, 0, 0, 0)}
small = Image.new("RGBA", (16, 16))
small.putdata([colors[c] for row in rows for c in row])
big = small.resize((256, 256), Image.NEAREST)
big.save(os.path.join(ROOT, "weemitt/src/port/g64coopdx.ico"), format="ICO",
         sizes=[(16, 16), (32, 32), (48, 48), (64, 64)], bitmap_format="bmp")
