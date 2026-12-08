# Tethered

An extra game mode for g64coopdx: a pack of a script alone. The players are tied together in a chain. A glove pulled past the tie's length is drawn back toward the others. A glove that falls pulls the rest. A line shows each tie.
[playing-online.md](../../docs/playing-online.md#tethered) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its first lines hold the option TIE LENGTH, the tie's pull and its colors |

Make it again with `g64pack make packs-extra/tethered --name "Tethered" --script packs-extra/tethered/script.lua`.
`make rules` tests it with the ROM (`tests/rom/rules.c`).
