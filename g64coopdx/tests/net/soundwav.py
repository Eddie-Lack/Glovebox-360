#!/usr/bin/env python3
"""The fuzz corpus's first files for tests/fuzz/soundswap_fuzz.c, written into the folder given: small WAV files of
each kind the reader takes, each after the byte that picks the WAV reader, and a few sounds' names after the byte
that picks the name reader. The sounds are tones made here.
    tests/net/soundwav.py FOLDER
"""
import io
import math
import os
import sys
import wave


def tone(channels, width, rate, frames):
    out = io.BytesIO()
    with wave.open(out, "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(width)
        w.setframerate(rate)
        data = bytearray()
        top = (1 << (8 * width - 1)) - 1
        for i in range(frames):
            v = int(top * 0.5 * math.sin(i * 0.3))
            for _ in range(channels):
                if width == 1:
                    data.append(v // 256 + 128 if top > 255 else v + 128)
                else:
                    data += (v & ((1 << (8 * width)) - 1)).to_bytes(width, "little")
        w.writeframes(bytes(data))
    return out.getvalue()


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    n = 0
    for channels in (1, 2):
        for width in (1, 2, 3):
            for rate in (8000, 22050):
                with open(os.path.join(out, "wav-%d" % n), "wb") as f:
                    f.write(b"\0" + tone(channels, width, rate, 40))
                n += 1
    for name in ("12.wav", "300-engine-loop.wav", "0007-jump.WAV"):
        with open(os.path.join(out, "name-" + name), "wb") as f:
            f.write(b"\1" + name.encode())


if __name__ == "__main__":
    main()
