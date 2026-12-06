# Tag

A game mode for g64coopdx: a pack of a script alone. One player is "it". A touch passes it on. The player who is it
longest in a round loses. [playing-online.md](../../docs/playing-online.md#tag) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its options at the top set the round's time, the passer's safe time and how near a touch is |

Make it again with `g64pack make packs-extra/tag --name Tag --script packs-extra/tag/script.lua`. `make hide` tests it
with three players, a late joiner and the ROM (`tests/rom/hide.c`). `tests/rom/hide_window.py` plays it in the window.
