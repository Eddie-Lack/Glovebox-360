#!/usr/bin/env python3
"""PNG files for tests/net/swappack_test.c, written into the folder given, with the pixels each must decode to.
Each case is NAME.png and, for a file the reader must take, NAME.rgba: the RGBA8 pixels, rows from the top, after
the width and height as 4 bytes each with the lowest first. cases.txt lists each case's name and "ok" or "bad".
The pictures are patterns made here. Every row of a picture takes the next of PNG's five filters.
    tests/net/swappng.py FOLDER
"""
import os
import struct
import sys
import zlib


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def filtered(rows, bpp):
    """Each row with the next filter, 0 to 4."""
    out = b""
    prev = bytes(len(rows[0]))
    for y, row in enumerate(rows):
        kind = y % 5
        line = bytearray()
        for i, v in enumerate(row):
            a = row[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            pred = (0, a, b, (a + b) >> 1, paeth(a, b, c))[kind]
            line.append((v - pred) & 0xFF)
        out += bytes([kind]) + bytes(line)
        prev = row
    return out


def pack_bits(values, depth):
    out = bytearray()
    acc = n = 0
    for v in values:
        acc = (acc << depth) | v
        n += depth
        if n == 8:
            out.append(acc)
            acc = n = 0
    if n:
        out.append(acc << (8 - n))
    return bytes(out)


def make(w, h, ctype, depth, samples, extra=b"", split=1, interlace=0, bad_crc=False, tail=b""):
    """samples(x, y) gives a pixel's samples. Returns the file."""
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    rows = []
    for y in range(h):
        vals = []
        for x in range(w):
            vals.extend(samples(x, y))
        if depth == 16:
            rows.append(b"".join(struct.pack(">H", v) for v in vals))
        elif depth == 8:
            rows.append(bytes(vals))
        else:
            rows.append(pack_bits(vals, depth))
    bpp = max(1, channels * depth // 8)
    z = zlib.compress(filtered(rows, bpp))
    parts = [z[i * len(z) // split:(i + 1) * len(z) // split] for i in range(split)]
    head = chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, depth, ctype, 0, 0, interlace))
    if bad_crc:
        head = head[:-1] + bytes([head[-1] ^ 1])
    return (b"\x89PNG\r\n\x1a\n" + head + extra + b"".join(chunk(b"IDAT", p) for p in parts) +
            tail + chunk(b"IEND", b""))


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    cases = []

    def case(name, data, pixels=None, size=None):
        with open(os.path.join(out, name + ".png"), "wb") as f:
            f.write(data)
        if pixels is None:
            cases.append("%s bad" % name)
            return
        w, h = size
        with open(os.path.join(out, name + ".rgba"), "wb") as f:
            f.write(struct.pack("<II", w, h) + bytes(pixels))
        cases.append("%s ok" % name)

    W, H = 13, 11

    def expect(fn):
        px = []
        for y in range(H):
            for x in range(W):
                px.extend(fn(x, y))
        return px

    for depth in (1, 2, 4, 8, 16):
        top = (1 << depth) - 1
        g = lambda x, y, top=top: (x * 7 + y * 3) % (top + 1)
        scale = lambda v, depth=depth, top=top: v >> 8 if depth == 16 else v * 255 // top
        case("gray%d" % depth, make(W, H, 0, depth, lambda x, y: [g(x, y)]),
             expect(lambda x, y: [scale(g(x, y))] * 3 + [255]), (W, H))
    for depth in (8, 16):
        top = (1 << depth) - 1
        c = lambda x, y, k, top=top: (x * 37 + y * 11 + k * 101) % (top + 1)
        s = lambda v, depth=depth: v >> 8 if depth == 16 else v
        case("rgb%d" % depth, make(W, H, 2, depth, lambda x, y: [c(x, y, 0), c(x, y, 1), c(x, y, 2)]),
             expect(lambda x, y: [s(c(x, y, 0)), s(c(x, y, 1)), s(c(x, y, 2)), 255]), (W, H))
        case("graya%d" % depth, make(W, H, 4, depth, lambda x, y: [c(x, y, 0), c(x, y, 3)]),
             expect(lambda x, y: [s(c(x, y, 0))] * 3 + [s(c(x, y, 3))]), (W, H))
        case("rgba%d" % depth, make(W, H, 6, depth, lambda x, y: [c(x, y, k) for k in range(4)]),
             expect(lambda x, y: [s(c(x, y, k)) for k in range(4)]), (W, H))
    for depth in (1, 2, 4, 8):
        n = min(1 << depth, 200)
        pal = [((i * 53) % 256, (i * 91) % 256, (i * 17) % 256) for i in range(n)]
        alpha = [(i * 29) % 256 for i in range(n // 2)]
        plte = chunk(b"PLTE", b"".join(bytes(p) for p in pal))
        trns = chunk(b"tRNS", bytes(alpha))
        idx = lambda x, y, n=n: (x * 5 + y * 3) % n
        case("pal%d" % depth, make(W, H, 3, depth, lambda x, y: [idx(x, y)], plte + trns),
             expect(lambda x, y: list(pal[idx(x, y)]) + [alpha[idx(x, y)] if idx(x, y) < len(alpha) else 255]),
             (W, H))
    # Transparency by a color, the picture's data in three chunks, and a chunk that the reader may skip.
    key = lambda x, y: 77 if (x + y) % 4 == 0 else (x * 9 + y) % 256
    case("graykey", make(W, H, 0, 8, lambda x, y: [key(x, y)], chunk(b"tRNS", struct.pack(">H", 77)), split=3,
                         tail=chunk(b"tEXt", b"Comment\0made by a test")),
         expect(lambda x, y: [key(x, y)] * 3 + [0 if key(x, y) == 77 else 255]), (W, H))
    rgbkey = lambda x, y: (10, 20, 30) if x == y else (x * 20, y * 20, 99)
    case("rgbkey", make(W, H, 2, 8, lambda x, y: list(rgbkey(x, y)), chunk(b"tRNS", struct.pack(">HHH", 10, 20, 30))),
         expect(lambda x, y: list(rgbkey(x, y)) + [0 if x == y else 255]), (W, H))
    case("onepixel", make(1, 1, 6, 8, lambda x, y: [1, 2, 3, 4]), [1, 2, 3, 4], (1, 1))
    # Files to refuse.
    good = make(W, H, 6, 8, lambda x, y: [x, y, 0, 255])
    case("badcrc", make(W, H, 6, 8, lambda x, y: [x, y, 0, 255], bad_crc=True))
    case("interlaced", make(W, H, 6, 8, lambda x, y: [x, y, 0, 255], interlace=1))
    case("critical", make(W, H, 6, 8, lambda x, y: [x, y, 0, 255], chunk(b"ABCD", b"x")))
    case("cut", good[:len(good) - 30])
    case("nosig", b"\x88" + good[1:])
    case("baddepth", make(W, H, 2, 4, lambda x, y: [1, 2, 3]))
    case("noplte", make(W, H, 3, 8, lambda x, y: [0]))
    case("outofpal", make(W, H, 3, 8, lambda x, y: [x], chunk(b"PLTE", bytes(9))))
    case("toowide", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4097, 1, 8, 6, 0, 0, 0)) +
         chunk(b"IEND", b""))
    raw = bytes([5]) + bytes(W * 4)
    case("badfilter", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, 1, 8, 6, 0, 0, 0)) +
         chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    short = (bytes([0]) + bytes(W * 4)) * (H - 1)
    case("short", b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) +
         chunk(b"IDAT", zlib.compress(short)) + chunk(b"IEND", b""))
    with open(os.path.join(out, "cases.txt"), "w") as f:
        f.write("\n".join(cases) + "\n")


if __name__ == "__main__":
    main()
