# Hunter 5

A game mode for g64coopdx, in the extra packs: a pack of a script alone. A dark glove with red eyes chases the nearest
player. Its touch catches. Difficulty 5 of 6.
[playing-online.md](../../docs/playing-online.md#hunter) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its lines `DIFFICULTY` and `HORROR` are the only ones that differ between the hunter packs |

Make it again with `g64pack make packs-extra/hunter-5 --name "Hunter 5" --script packs-extra/hunter-5/script.lua`. `make hunter` tests
it with two players and the ROM (`tests/rom/hunter.c`).
