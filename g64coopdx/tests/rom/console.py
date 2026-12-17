#!/usr/bin/env python3
"""Solo's console input and sound (docs/console-faithful.md, milestone 2).

Each run starts the online program in a window (under Xvfb), picks SINGLEPLAYER and NEW GAME on the start screen
and plays an input script: A through the file select and the intro into the first level, then the stick to the
right at frame PRESS.

- The press: the trace of each update (--trace-updates) shows the frame at which the glove's speed first changes.
  The game reads the stick at the start of the update of frame PRESS, and its own logic gives the glove its speed in
  the next update. The headless game, which has no window loop, is the reference: the same stick in level 1 gives
  the same offset there. The run is made with solo's console defaults and again with the old behaviors (SHORT TAPS,
  the round STICK, BLEND FRAMES and the LONG SOUND DELAY). Both must give the headless game's offset, with one
  update of dt 1 for each frame.
- The picture: G64_TEST_DRAW_LOG counts the drawn frames that blend two game frames. With the console defaults
  there are none. With BLEND FRAMES there are some.
- The sound: one run plays MINUTES minutes of solo with SDL's dummy sound driver and G64_TEST_SOUND_LOG. The program
  logs its underruns (the sound device found no sample ready), its refills (the device ran the sound player itself)
  and its measured delay once a minute. There must be no underrun, and each delay must be under 150 ms.

    tests/rom/console.py --rom ROM --exe weemitt/build/studio64/weemitt-studio \
        --headless weemitt/build/headless64/weemitt [--minutes 10]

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


def first_speed(name, log, press):
    """The first frame from press - 1 on at which the glove has a speed across the ground."""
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
    for frame in range(press - 5, press + 10):
        ups = updates.get(frame)
        if not ups:
            sys.exit("%s: no update in frame %d (did the glove reach the level?)" % (name, frame))
        if len(ups) != 1 or " dt 1.0000 " not in ups[0]:
            sys.exit("%s: frame %d has %d updates, not one of dt 1: %s" % (name, frame, len(ups), ups))
        m = re.search(r"hand vel ([-\d.]+) [-\d.]+ ([-\d.]+) ", ups[0])
        if not m:
            sys.exit("%s: frame %d has no glove: %s" % (name, frame, ups[0]))
        if frame >= press - 1 and first is None and (float(m.group(1)) != 0.0 or float(m.group(2)) != 0.0):
            first = frame
    if first is None:
        sys.exit("%s: the glove never moved" % name)
    return first - press


def press(args, work, name, settings):
    """The glove's offset from the stick at PRESS, and the last count of whole and blended drawn frames."""
    log = run(args, work, name, settings, PRESS + 60, env_extra={"G64_TEST_DRAW_LOG": "1"},
              options=("--trace", "--trace-updates"))
    draws = re.findall(r"draw test: (\d+) whole, (\d+) blended", log)
    if not draws:
        sys.exit("%s: no count of drawn frames" % name)
    return first_speed(name, log, PRESS), int(draws[-1][0]), int(draws[-1][1])


def headless(args, work):
    """The offset in the headless game: level 1, the stick at frame 300."""
    path = os.path.join(work, "headless.txt")
    with open(path, "w") as f:
        f.write("0:0:0:0\n300:%s\n330:%s\n" % (RIGHT, NONE))
    out = subprocess.run([args.headless, "--rom", args.rom, "--headless", "320", "--level", "1", "--input", path,
                          "--trace", "--trace-updates"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
    return first_speed("headless", out.stdout.decode("utf-8", "replace"), 300)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rom", default=os.environ.get("GLOVER_ROM"))
    p.add_argument("--exe", required=True)
    p.add_argument("--headless", required=True, help="the headless game, the reference for the press")
    p.add_argument("--minutes", type=float, default=10.0)
    p.add_argument("--keep", action="store_true", help="keep the scratch folder")
    args = p.parse_args()
    if not args.rom or not os.path.exists(args.rom):
        print("console: skipped (set GLOVER_ROM or pass --rom)")
        return
    work = tempfile.mkdtemp(prefix="g64console-")
    try:
        ref = headless(args, work)
        print("headless game: the glove's speed %d frame(s) after the stick" % ref)
        console, whole, blended = press(args, work, "console", "[solo]\n")
        print("console defaults: the glove's speed %d frame(s) after the stick; drawn frames: %d whole, %d blended"
              % (console, whole, blended))
        old, owhole, oblended = press(args, work, "old", "[solo]\nsolo_short_taps=1\nsolo_round_stick=1\n"
                                      "solo_blend=1\nsolo_long_sound=1\n")
        print("old behaviors: the glove's speed %d frame(s) after the stick; drawn frames: %d whole, %d blended"
              % (old, owhole, oblended))
        if console != ref or old != ref:
            sys.exit("console: the window must give the headless game's offset, %d" % ref)
        if blended != 0 or whole == 0:
            sys.exit("console: the console defaults blended drawn frames")
        if oblended == 0:
            sys.exit("console: BLEND FRAMES blended no drawn frame")
        if args.minutes > 0:
            frames = PRESS + int(args.minutes * 60 * FPS)
            log = run(args, work, "sound", "[solo]\n", frames, env_extra={"G64_TEST_SOUND_LOG": "1"})
            delays = []
            last = None
            for line in log.splitlines():
                m = re.match(r"sound test: (\d+) seconds played, (\d+) underruns, (\d+) refills, delay (-?\d+) ms", line)
                if m:
                    print(line)
                    last = m
                    delays.append(int(m.group(4)))
            if not last:
                sys.exit("console: the sound run logged no count of underruns\n" + log[-2000:])
            seconds, under, refills = int(last.group(1)), int(last.group(2)), int(last.group(3))
            print("sound: %d underruns and %d refills in %d seconds" % (under, refills, seconds))
            if not delays or max(delays) >= 150 or min(delays) < 0:
                sys.exit("console: the sound's delay left 0 to 150 ms: %s" % delays)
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
