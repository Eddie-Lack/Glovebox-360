#!/usr/bin/env python3
"""Solo's console input and sound (docs/console-faithful.md, milestone 2).

Each run starts the online program in a window (under Xvfb), picks SINGLEPLAYER and NEW GAME on the start screen
and plays an input script: A through the file select and the intro into the first level, then the stick to the
right at frame PRESS.

- The press: the trace of each update (--trace-updates) shows the frame at which the glove's speed first changes.
  The game reads the stick at the start of the update of frame PRESS, and its own logic gives the glove its speed in
  the next update: the glove moves at PRESS + 1. The run is made with solo's console defaults and again with the
  old behaviors (SHORT TAPS, the round STICK, BLEND FRAMES and the LONG SOUND DELAY). Both must give PRESS + 1, with
  one update of dt 1 for each frame.
- The sound: one run plays MINUTES minutes of solo with SDL's dummy sound driver and G64_TEST_SOUND_LOG. The program
  logs its underruns (the sound device asked for samples that were not there) and its delay. There must be none.

    tests/rom/console.py --rom ROM --exe weemitt/build/studio64/weemitt-studio [--minutes 10]

The runs keep their settings.ini and save file in a scratch folder, which the test deletes at the end.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

A = "8000:0:0"
NONE = "0:0:0"
RIGHT = "0:80:0"
PRESS = 2110
FPS = 30


def script(extra_frames):
    """The input script's lines: A presses to the first level, the stick at PRESS, then a walk to the end."""
    lines = ["0:" + NONE]
    for f in list(range(190, 646, 90)) + list(range(910, 2000, 120)):
        lines += ["%d:%s" % (f, A), "%d:%s" % (f + 6, NONE)]
    lines += ["%d:%s" % (PRESS, RIGHT), "%d:%s" % (PRESS + 30, NONE)]
    # The rest of a long run: the glove walks a square, and jumps now and then.
    f = PRESS + 60
    moves = ["0:0:80", "0:80:0", "0:0:-80", "0:-80:0"]
    n = 0
    while f < PRESS + extra_frames:
        lines.append("%d:%s" % (f, moves[n % 4]))
        if n % 3 == 0:
            lines += ["%d:8000:0:0" % (f + 20), "%d:%s" % (f + 26, moves[n % 4])]
        f += 60
        n += 1
    lines.append("%d:%s" % (f, NONE))
    return "\n".join(lines) + "\n"


def run(args, work, name, settings, frames, env_extra=(), options=()):
    home = os.path.join(work, name)
    folder = os.path.join(home, "g64coopdx", "Glover")
    os.makedirs(folder)
    with open(os.path.join(folder, "settings.ini"), "w") as f:
        f.write(settings)
    path = os.path.join(home, "input.txt")
    with open(path, "w") as f:
        f.write(script(frames - PRESS))
    env = dict(os.environ)
    env.update({"XDG_DATA_HOME": home, "WEEMITT_WINDOW_SIZE": "640x480", "SDL_AUDIODRIVER": "dummy",
                "G64_LAUNCHER_KEYS": "a,a", "WEEMITT_INPUT_SCRIPT": path, "WEEMITT_QUIT_FRAMES": str(frames)})
    env.update(dict(env_extra))
    cmd = ["xvfb-run", "-a", "-s", "-screen 0 1024x768x24", args.exe, "--rom", args.rom, "--launcher"] + list(options)
    out = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         timeout=frames / FPS * 3 + 300)
    log = out.stdout.decode("utf-8", "replace")
    if out.returncode != 0:
        sys.exit("%s: the program ended with %d\n%s" % (name, out.returncode, log[-2000:]))
    return log


def press(args, work, name, settings):
    """The first frame at which the glove's speed changes after the stick at PRESS."""
    log = run(args, work, name, settings, PRESS + 60, options=("--trace", "--trace-updates"))
    lines = log.splitlines()
    first = None
    updates = {}
    pending = []
    for line in lines:
        if line.startswith("update "):
            pending.append(line)
        m = re.match(r"frame (\d+) ", line)
        if m:
            updates[int(m.group(1))] = pending
            pending = []
    for frame in range(PRESS - 5, PRESS + 10):
        ups = updates.get(frame)
        if not ups:
            sys.exit("%s: no update in frame %d (did the glove reach the level?)" % (name, frame))
        if len(ups) != 1 or " dt 1.0000 " not in ups[0]:
            sys.exit("%s: frame %d has %d updates, not one of dt 1: %s" % (name, frame, len(ups), ups))
        m = re.search(r"hand vel ([-\d.]+) [-\d.]+ ([-\d.]+) ", ups[0])
        if not m:
            sys.exit("%s: frame %d has no glove: %s" % (name, frame, ups[0]))
        if frame >= PRESS - 1 and first is None and (float(m.group(1)) != 0.0 or float(m.group(2)) != 0.0):
            first = frame
    if first is None:
        sys.exit("%s: the glove never moved" % name)
    return first


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--minutes", type=float, default=10.0)
    p.add_argument("--keep", action="store_true", help="keep the scratch folder")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("console: skipped (set GLOVER_ROM or pass --rom)")
        return
    work = tempfile.mkdtemp(prefix="g64console-")
    try:
        console = press(args, work, "console", "[solo]\n")
        print("console defaults: the stick at frame %d, the glove's speed at frame %d" % (PRESS, console))
        old = press(args, work, "old", "[solo]\nsolo_short_taps=1\nsolo_round_stick=1\nsolo_blend=1\n"
                                        "solo_long_sound=1\n")
        print("old behaviors: the stick at frame %d, the glove's speed at frame %d" % (PRESS, old))
        if console != PRESS + 1 or old != PRESS + 1:
            sys.exit("console: the glove must move at frame %d" % (PRESS + 1))
        if args.minutes > 0:
            frames = PRESS + int(args.minutes * 60 * FPS)
            log = run(args, work, "sound", "[solo]\n", frames, env_extra={"G64_TEST_SOUND_LOG": "1"})
            for line in log.splitlines():
                if line.startswith("sound test:"):
                    print(line)
            m = re.search(r"sound: (\d+) underruns in (\d+) seconds", log)
            if not m:
                sys.exit("console: the sound run logged no count of underruns\n" + log[-2000:])
            under, seconds = int(m.group(1)), int(m.group(2))
            print("sound: %d underruns in %d seconds" % (under, seconds))
            if seconds < args.minutes * 60 - 30:
                sys.exit("console: the sound played %d seconds, not %d minutes" % (seconds, args.minutes))
            if under:
                sys.exit("console: %d sound underruns" % under)
        print("console: ok")
    finally:
        if args.keep:
            print("scratch folder: " + work)
        else:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
