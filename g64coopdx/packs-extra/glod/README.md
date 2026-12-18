# Glod

A pod racing game mode for g64coopdx, in the extra packs: a pack of a script alone for now. The race runs in the game
(weemitt's `g64pod.c`). The design and the record of the work are in
[docs/podrace/plan.md](../../docs/podrace/plan.md).

| File | What |
| --- | --- |
| `pack.txt` | The pack's name and its start in the Training course (level 9) |
| `script.lua` | The script, written from scratch. It holds the option LAPS and starts the race |

`make podrace` tests it with the ROM (`tests/rom/podrace.c`).
