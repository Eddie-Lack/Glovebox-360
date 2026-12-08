# Best Friends

An extra game mode for g64coopdx: a pack of a script alone. Your glove can't let go of its ball. A glove without its ball for 3 seconds (the option BALL TIME) loses a life.
[playing-online.md](../../docs/playing-online.md#best-friends) says how it plays.

| File | What |
| --- | --- |
| `pack.txt` | The pack's name. It names no level: the script plays in the game's own levels |
| `script.lua` | The script, written from scratch. Its first lines hold the option BALL TIME and the time to take the ball at the start |

Make it again with `g64pack make packs-extra/ball-only --name "Best Friends" --script packs-extra/ball-only/script.lua`.
`make rules` tests it with the ROM (`tests/rom/rules.c`).
