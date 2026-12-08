# Garib Race

An extra game mode for g64coopdx: a pack of a script alone. Take more garibs than the others in 3 minutes. Touch another player to steal one of theirs. The top player wins.
[playing-online.md](../../docs/playing-online.md#garib-race) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its first lines hold the option RACE TIME, the safe time after a steal and the touch |

Make it again with `g64pack make packs-extra/garib-race --name "Garib Race" --script packs-extra/garib-race/script.lua`.
`make rules` tests it with the ROM (`tests/rom/rules.c`).
