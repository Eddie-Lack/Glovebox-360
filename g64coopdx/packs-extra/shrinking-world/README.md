# Shrinking World

An extra game mode for g64coopdx: a pack of a script alone. The level gets smaller every minute. The last player
standing wins. Alone, survive as long as you can.
[playing-online.md](../../docs/playing-online.md#shrinking-world) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. It asks for a smaller scale with `game.set_scale` at the end of each round |

Make it again with
`g64pack make packs-extra/shrinking-world --name "Shrinking World" --script packs-extra/shrinking-world/script.lua`.
`make chaos` tests it with two players and the ROM (`tests/rom/chaos.c`).
