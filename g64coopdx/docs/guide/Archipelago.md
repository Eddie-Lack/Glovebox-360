# Archipelago

_Back to the [guide](README.md)_

Archipelago is a multiworld randomizer (_[archipelago.gg](https://archipelago.gg)_). Each player plays their own game. A
check in one game can send an item to another player's game

In Archipelago, this game is `Glover PC`

`SINGLEPLAYER` on the first page, then `ARCHIPELAGO`

| Bar | What it does |
| --- | --- |
| `SERVER` | The room's address and port, such as `archipelago.gg:54321` |
| `SLOT` | Your slot's name, as in your yaml. Capitals count |
| `PASSWORD` | The room's password, if it has one. It shows as stars |
| `CONNECT` | Connects, and the game starts in the hub |

- The room's page shows its address and port. A room on archipelago.gg gets a new port when it sleeps and starts again
- A server you host yourself uses port `38281` unless you change it
- `CONNECT` is gray until `SERVER` holds an address with a port
- Ctrl+V pastes into a bar
- On a controller, left and right step the last letter, A adds a letter and Z takes one away. A held left or right gets faster. Each capital has its small letter one step on
- Small letters show as smaller capitals, and `_` as a low dash
- In `PASSWORD`, the letter you are stepping shows until you add the next

## What changes

- Each world's portal in the hub opens with that world's key. You start with one key
- Crystals come as items. Place them in the cave
- The run is done when the cave holds the crystals your options ask for
- With door keys, each world's level 2, level 3 and boss doors open with items of their own, such as `Carnival 3` or `Fear Boss`
- With Level Gates, on by default, 17 levels hold back a door, bridge or lift near their end until its item arrives, such as `Fear 1 Drawbridge`. You start with the items for your first wayroom's three levels
- With the entrance randomizer, portals lead to other worlds, or doors to other levels. A level's end leads to the level behind the next door. Keys open the portals they are named for
- The Bowling Ball, Ball Bearing and Crystal Ball are items, and R skips a form you don't have. The Power Ball comes after the Crystal Ball once it arrives. Each move can be an item too, such as `Jump` or `Fist Slam`
- With the warp randomizer, the warps inside levels lead to other warps' arrival points, also in other levels. A warp always takes the glove and the ball together. A garib you take then stays taken when you come back to its level
- A run plays at Normal, with the stick working on the ball as on Easy
- A new run skips the castle intro and Mr Tip's first tip. `AP INTRO` and `AP FIRST TIP` on the `PLAYER` page keep them
- Extra lives and full health come as items. With traps, so do the frog and the stun

## Checks

- The end of each level, each boss, and each bonus level
- Every garib of a level
- With Garibsanity, each single garib

## DeathLink

With DeathLink in your yaml, a life you lose is sent to the other players with DeathLink. Their deaths take one of your
lives. Deaths that come while the game is paused count as one

## Your save

Each room and slot has a save of its own, in the `archipelago` folder in your own folder (see
_[Getting started](Getting-started.md)_)

- It doesn't touch `eeprom-solo.bin`
- The game's file is `AP`. `CONNECT` goes on with it
- The program keeps the server and the slot for next time. It doesn't keep the password

## Make a game

Each release has two files for Archipelago, next to the game's downloads: `glover_pc.apworld` and `Glover-PC.yaml`

1. Put `glover_pc.apworld` in Archipelago's `custom_worlds` folder
2. Copy `Glover-PC.yaml`, put your name in it, and change the options you want
3. Give the yaml to the room's host, or generate and host the game yourself

If the connection drops, the game plays on and connects again by itself
