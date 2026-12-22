# Cheats and chat commands

_Back to the [guide](README.md)_

## The Cheats window

`Esc`, `Online game`, `Cheats`. It opens at the right edge of the window.

`PRACTICE`'s `LEVEL SELECT`, `CHEATS` and `LOAD PACK` have it too, under `Esc`, `Game`. Every cheat is off until you turn it on. Solo (`CONTINUE`, `NEW GAME`) and Archipelago have their own: see _[Solo's Cheats window](#solos-cheats-window)_

The window is the host's. The other players see the host's choices, and can't change them.

The host's `Cheats for everyone` box lets every player use it. Only the host can change that box.

A cheat happens in the same frame for everyone. A box changes a moment after the click.

| Control | What it does |
| --- | --- |
| `Cheats for everyone` | The host's switch: every player may use the cheats |
| `Infinite health` | Hits take no hearts, for the whole game. Falls, drowning and crushing still kill |
| `Unlock all levels` | Every portal in the hub and every door in the way rooms opens, for the whole game |
| `Player` | Who the buttons below act on: `Everyone`, or one player |
| `Refill health` | Three hearts |
| `Back to checkpoint` | To their last checkpoint, or the level's start |
| `Level` and `Go` | Sends them to the level on the list. A player already there stays |
| `To my level` | Sends them to your level |
| `To the hub` | Sends them to the hub's newest stage |
| `Game` | The game's own cheats, by their names |

Your pause menu's `Level select` sends you alone to a level, with the same rule: the host, or everyone while `Cheats for everyone` is on. See _[Controls](Controls.md)_

### Everyone sees who used a cheat

Each cheat shows in every player's chat, by the window's names:

- `ALICE: INFINITE HEALTH`
- `ALICE: INFINITE HEALTH OFF` when a box goes off
- `ALICE: REFILL HEALTH (BOB)` for one player, `(EVERYONE)` for everyone
- `ALICE: GO TO ATLANTIS 1` for `Go`, `To my level` and `To the hub`
- `ALICE: SCALE 200/100/200` for the map scaler

Your own `Level select` shows only as the notice of where you went

## Solo's Cheats window

In solo (`CONTINUE`, `NEW GAME`) and in Archipelago: `Esc`, `Game`, `Cheats`

- It holds the game's own cheats, infinite lives, infinite energy, open levels and the level select, and `Go` to a level
- They're the same cheats as on `SINGLEPLAYER`, `OPTIONS`, `CHEATS`, and they're kept there
- They're all off at first, as on the console
- In Archipelago, only the lives and the energy work. The level cheats, the pause cheat list and `Go` are gray: they'd open what your items open

### Cheats for the whole game

`Infinite health` and `Unlock all levels` hold in every level, for every player, until someone turns them off

A player who joins later has them too

With `Unlock all levels` on, the hub is its last stage, `HUB 8`. `To the hub` takes a player there at once.

### The Game list

These cheats belong to the level you're in when you click

- They hold for everyone in it, and for players who come in later
- They end when the last player leaves the level
- A cheat with a box stays on until it's turned off
- `ALL CHEATS OFF!` turns off every cheat of your level, and the cheats for the whole game
- `CAMERA ROTATE R` and `CAMERA ROTATE L` turn the chosen players' cameras once

The spells are each player's own: `DEATH SPELL`, `FROG SPELL`, `HERCULES`, `SPEEDUP`, `BOOMERANG BALL`, `VANISH BALL` and `FROGGY`

- Their boxes show and change the player chosen on `Player`
- With `Everyone`, they show your own, and change everyone in your level

A box is disabled for a player in another level, and while the game refuses that cheat:

- The death and frog spells in a boss level
- `CALL BALL` in the cave
- Every spell until the level's opening has ended

`INFINITE LIVES`, `SECRET CHEAT` and `LEVEL SELECT` aren't on the list. They do nothing online.

### Sending players

A player who is sent to a level leaves theirs as through a door. The others play on.

The one-world rule doesn't apply to it

A player in the Forge's edit mode stays where they are

## /scale

Type `/scale X/Y/Z` in the chat to change the size of the level. Y is the height.

| Command | What it does |
| --- | --- |
| `/scale 2/1/2` | Twice as wide and twice as long, at the same height |
| `/scale 1.5` | The same on every axis |
| `/scale r` | The level's own size again |

- Each factor is from 0.25 to 3, with at most two decimals. A factor outside that becomes the nearest end
- The host can always scale. The others can when `Cheats for everyone` is on
- Every player's level starts again at the new scale, also in other levels
- The scale stays for the rest of the game, also for players who join later
- The chat shows `* Scale 2/1/2` when the scale changes
- The level editor refuses it

### What changes size

The ground and walls, objects, platforms, garibs, pick-ups, enemies and their paths, checkpoints, the start, water, wind, sounds and the far view

Glover and the ball keep their size and speed

Platforms and enemies keep their speeds. A longer path takes longer.

### Limits

- Bosses and other places the game's code sets keep their places
- A factor that differs between X and Z is only exact for objects turned about the up axis
- Enemies see and chase as far as before

### The replies

| Reply | Means |
| --- | --- |
| `Scale invalid` | The values can't be read |
| `Scale refused` | You may not |
| `Scale unchanged` | The game has that scale already |

## /reload

Type `/reload` in the chat when you play a pack alone, from `MODS` and `PLAY`. The game reads the scripts of the pack and its add-ons again from their folders, and the level starts again

Use it while you write a script. See _[Your first mod](Your-first-mod.md)_

| Reply | Means |
| --- | --- |
| `Scripts reloaded` | The new scripts run |
| `Reload refused` | Not here: other players are in the game, or the pack came from a host |
| `Reload failed` | A script doesn't load. Nothing changes. The log says why |

---

_[← Practice](Practice.md)_ · _[Contents](README.md)_ · _[Game modes →](Game-modes.md)_
