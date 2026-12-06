# Hide and Seek

A game mode for g64coopdx: a pack of a script alone. One player seeks, the others hide. The seeker finds a hider by
touching them. [playing-online.md](../../docs/playing-online.md#hide-and-seek) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its options at the top set the mode (`MODE`: `"infection"` or `"classic"`), the hiding and seeking times and how near a touch is |

Make it again with `g64pack make packs-extra/hide-and-seek --name "Hide and Seek" --script
packs-extra/hide-and-seek/script.lua`. `make hide` tests it with three players, a late joiner and the ROM
(`tests/rom/hide.c`). `tests/rom/hide_window.py` plays it in the window.
