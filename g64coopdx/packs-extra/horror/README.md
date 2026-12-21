# Horror

A game mode for g64coopdx, in the extra packs: a pack of a script alone. You see the game from your glove's eyes, as with the custom option FIRST PERSON on STEADY. Dark fog hides all but what is near.
The hunter of Hunter 5 comes for you.
[playing-online.md](../../docs/playing-online.md#horror) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its lines `DIFFICULTY` and `HORROR` are the only ones that differ between the hunter packs |

Make it again with `g64pack make packs-extra/horror --name "Horror" --script packs-extra/horror/script.lua`. `make hunter` tests
it with two players and the ROM (`tests/rom/hunter.c`).
