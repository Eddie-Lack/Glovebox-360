# Basketball Sim

A game mode for g64coopdx, in the extra packs: a pack of a script alone. It is the match of
[Basketball](../basketball/README.md) in its sim style. Gloves with longer arms and legs play four quarters with a shot
clock, inbound passes, out of bounds, fouls and free throws. There are no power-ups. Teams have 1 to 5 places.
[playing-online.md](../../docs/playing-online.md#basketball-sim) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name, its start in level 38 and the boss arenas without their bosses |
| `script.lua` | The script, written from scratch. It holds the options QUARTER LENGTH, TEAM SIZE, BOTS and FOULS, and writes the board and the legend. The legend shows while a player holds L. The match itself runs in the game (weemitt's `g64hoops.c`, with style 1) |
| `about.txt` | The text the menu shows for the pack |

Make it again with `g64pack make packs-extra/basketball-sim --name "Basketball Sim" --script packs-extra/basketball-sim/script.lua`.
`make hoops` tests it with three players, a late joiner and the ROM (`tests/rom/hoops.c`, run 5), and in 5 on 5 (run 8).
