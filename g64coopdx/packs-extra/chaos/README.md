# Chaos

An extra game mode for g64coopdx: a pack of a script alone. Every 30 seconds a new random effect changes the game.
Its name shows on the screen while it lasts. [playing-online.md](../../docs/playing-online.md#chaos) says how it
plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its table `EFFECTS` lists the effects |

Make it again with `g64pack make packs-extra/chaos --name Chaos --script packs-extra/chaos/script.lua`.
`make chaos` tests it with two players and the ROM (`tests/rom/chaos.c`).
