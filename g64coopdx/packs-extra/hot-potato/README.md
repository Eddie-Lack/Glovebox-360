# Hot Potato

An extra game mode for g64coopdx: a pack of a script alone. One player's ball is the potato, with a timer. Touch another player to pass it on. Whoever has it when the timer runs out loses a life, or is out with two or more players. The last player in wins.
[playing-online.md](../../docs/playing-online.md#hot-potato) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its first lines hold the timer's range, the touch and the wait between rounds |

Make it again with `g64pack make packs-extra/hot-potato --name "Hot Potato" --script packs-extra/hot-potato/script.lua`.
`make rules` tests it with the ROM (`tests/rom/rules.c`).
