# Prop Hunt

A game mode for g64coopdx: a pack of a script alone. Hide and Seek where each hider looks like an object of the
level. [playing-online.md](../../docs/playing-online.md#prop-hunt) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script of Hide and Seek with `PROPS` set to `true`. Its options at the top also set the buttons that pick another object and settle |

Make it again with `g64pack make packs-extra/prop-hunt --name "Prop Hunt" --script packs-extra/prop-hunt/script.lua`.
`make hide` tests it with three players, a late joiner and the ROM (`tests/rom/hide.c`).
`tests/rom/hide_window.py` plays it in the window.
