# Basketball

A game mode for g64coopdx, in the extra packs: a pack of a script alone. Two teams of 1 to 5 places play on a court in
Space boss 1's arena (level 38) without its boss. Bots fill the places that no player takes.
[playing-online.md](../../docs/playing-online.md#basketball) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name, its start in level 38 and the boss arenas without their bosses |
| `script.lua` | The script, written from scratch. It holds the options GAME LENGTH, TEAM SIZE, BOTS and POWER-UPS, and writes the board and the legend. The legend shows for 10 seconds after a player joins, and while the player holds L. The power-up FIRE shows on the board as HOT. The winner stays on the board until the next game. The match itself runs in the game (weemitt's `g64hoops.c`) |

Make it again with `g64pack make packs-extra/basketball --name "Basketball" --script packs-extra/basketball/script.lua`.
`make hoops` tests it with three players, a late joiner and the ROM (`tests/rom/hoops.c`), and in 5 on 5 (run 7).
