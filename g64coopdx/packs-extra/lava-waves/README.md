# Lava Waves

An extra game mode for g64coopdx: a pack of a script alone. The floor is lava. A sea of lava rises and falls in waves,
and climbs through the level. A glove under it dies. Race to the exit.
[playing-online.md](../../docs/playing-online.md#lava-waves) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its table `LEVELS` lists the levels with lava and how long it takes to climb |

Make it again with `g64pack make packs-extra/lava-waves --name "Lava Waves" --script packs-extra/lava-waves/script.lua`.
`make chaos` tests it with two players and the ROM (`tests/rom/chaos.c`).
