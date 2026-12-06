# First Person

A game mode for g64coopdx: a pack of a script alone. You see the game through your glove's eyes, in every level. The
view turns, tips and rolls with your glove. [playing-online.md](../../docs/playing-online.md#first-person) says how it
plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. It turns on the view with `game.first_person("always")` |

Make it again with `g64pack make packs/first-person --name "First Person" --script packs/first-person/script.lua`.
`make mods` tests it with two players and the ROM (`tests/rom/mods.c`).
