# Glod

A pod racing game mode for g64coopdx, in the extra packs: a pack of a script alone. The race runs in the game
(weemitt's `g64pod.c`). The design and the record of the work are in
[docs/podrace/plan.md](../../docs/podrace/plan.md) and
[docs/podrace/redesign.md](../../docs/podrace/redesign.md).

| File | What |
| --- | --- |
| `pack.txt` | The pack's name and its start in the Training course (level 9) |
| `script.lua` | The script, written from scratch. It holds the options, the 22 roads and the race's start |
| `make_roads.py` | Writes the roads into `script.lua` from straights and arcs. `--check` tests each road against the rules, `--map` draws them |
| `models/make_pods.py` | Writes the pods' models, their far models and the effects' shapes (`weemitt/src/game/g64podmodels.h`) |

`make podrace` tests it with the ROM (`tests/rom/podrace.c`).
