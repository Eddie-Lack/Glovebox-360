# Non-stop (Next World)

A game mode for g64coopdx, in the extra packs: the whole game in one run, with a timer. It starts in the
super-wayroom, which every machine makes from its own ROM in place of the crystal cave. A boss's end leads straight to the next world's level 1.
[non-stop.md](../../docs/non-stop.md) says how it is built, and
[playing-online.md](../../docs/playing-online.md#non-stop) how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name, `start=8` and `nonstop=straight`. It has no level file: the super-wayroom holds data from the ROM, so no pack carries it |
| `about.txt` | The group on MODS (`NON-STOP`) and this pack's choice of `AFTER A BOSS` |
| `script.lua` | The script, written from scratch: the timer, the board of level wins, the ball's options and the option `EACH PLAYER FINISHES` (each player finishes every level themselves, with a finish and a time of their own) and the option `CATCH-UP` (boosts for the players behind in level wins). Both Non-stop packs have the same one |

`make nonstop` tests it with two players and the ROM (`tests/rom/nonstop.c`).
