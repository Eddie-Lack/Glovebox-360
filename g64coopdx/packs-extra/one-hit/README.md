# One Hit

An extra game mode for g64coopdx: a pack of a script alone. Any damage sends your glove back to the level's start. The checkpoints don't work.
[playing-online.md](../../docs/playing-online.md#one-hit) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. It turns the checkpoints off and reads each glove's health |

Make it again with `g64pack make packs-extra/one-hit --name "One Hit" --script packs-extra/one-hit/script.lua`.
`make rules` tests it with the ROM (`tests/rom/rules.c`).
