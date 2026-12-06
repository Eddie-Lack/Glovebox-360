# First Person (Steady)

A game mode for g64coopdx: a pack of a script alone. You see the game from your glove's eyes, in every level. The view
stays level and looks the way your glove travels. Cartwheels and L-mashing don't turn it.
[playing-online.md](../../docs/playing-online.md#first-person-steady) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. It turns on the view with `game.first_person("steady")` |

Make it again with `g64pack make packs/first-person-steady --name "First Person (Steady)" --script
packs/first-person-steady/script.lua`. `make mods` tests it with two players and the ROM (`tests/rom/mods.c`).
