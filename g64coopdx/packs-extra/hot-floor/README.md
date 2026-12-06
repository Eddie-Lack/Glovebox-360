# Hot Floor

An extra game mode for g64coopdx: a pack of a script alone. The floor is lava. Ground you stand on for 2 seconds
hurts your glove. Keep moving. [playing-online.md](../../docs/playing-online.md#hot-floor) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its table `LEVELS` lists the levels with a hot floor |

Make it again with `g64pack make packs-extra/hot-floor --name "Hot Floor" --script packs-extra/hot-floor/script.lua`.
`make chaos` tests it with two players and the ROM (`tests/rom/chaos.c`).
