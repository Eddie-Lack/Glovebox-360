# Swarm

An extra game mode for g64coopdx: a pack of a script alone. Waves of the level's own enemies come for the players.
Each enemy you beat is a point, and a hit costs a point, not health. The first player to the goal wins and opens the
exits. [Extra-game-modes.md](../../docs/guide/Extra-game-modes.md#swarm) says how it plays.

It is the sample of what a script alone can do ([scripts.md](../../docs/scripts.md)): it brings in its own enemies
(`game.spawn_enemy`), sets its own rules with an event and a hook (`on_enemy_death`, `before_hurt`), and draws its
own HUD (`game.hud_box`, `game.hud_text`).

| File | What |
| --- | --- |
| `pack.txt` | The pack's name and its start in Atlantis 1. It names no level: the script plays in the game's own levels |
| `about.txt` | The line the menu shows |
| `script.lua` | The script, written from scratch. Its table `LEVELS` lists the levels that play Swarm |

`make mods` tests it with two players and the ROM (`tests/rom/mods.c`).
