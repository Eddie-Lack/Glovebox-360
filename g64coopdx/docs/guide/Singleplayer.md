# Singleplayer

_Back to the [guide](README.md)_

`SINGLEPLAYER` on the first page

| Bar | What it does |
| --- | --- |
| `CONTINUE` | Goes on at once with the file you played last. Its name is on the bar. Gray until you've played a file |
| `NEW GAME` | The game at its file select. The glove is on the first empty file |
| `LEVEL SELECT` | Pick a file, then a level |
| `CHEATS` | The same as `LEVEL SELECT`, with the `Cheats` window open |
| `LOAD PACK` | Pick a pack and play it alone, in its level |
| `ARCHIPELAGO` | Play in an Archipelago room. See _[Archipelago](Archipelago.md)_ |

## Solo

`NEW GAME` and `CONTINUE` play the game as it is, with its music and sounds

- Pick a file and type your name, and the game starts
- Your glove's and ball's models and colors show in solo too
- B on the file select goes back to the bars. B on the bars goes back to the start screen
- `QUIT GAME` in the game's pause menu goes back to the start screen
- In the `Esc` menu, `Game`, `Leave` goes back too
- Your settings are in the `Esc` menu's `Settings`

### CHOSIS

File 2 is `CHOSIS`, a complete game: every level done, every garib, every crystal in the cave

- It's the same again at every solo start. What you do with it isn't kept
- Copy it to another file to keep a game that starts from 100%

### Your save

Solo saves at the game's usual times, such as when you leave a level

- The save is `eeprom-solo.bin` in your own folder (see _[Getting started](Getting-started.md)_)
- Files 1, 3, 4, 5 and 6 are yours
- The first save of a session keeps the file as it was, as `eeprom-solo.bin.bak`. Put it back in place of `eeprom-solo.bin` to go back to it
- A file with a damaged checksum comes up empty

Online games don't read or write this file

## LEVEL SELECT and CHEATS

These play alone, with the online game's rules: a death takes no life, and an exit has no end screen

1. Pick a file on `SAVE FILE`. It shows each file's levels done, such as `12/30`. An empty file is gray
2. Pick a level

The game starts in that level with the file's progress

- `LEVEL SELECT` has no cheats
- `CHEATS` opens the `Cheats` window at the start. See _[Cheats and chat commands](Cheats-and-chat-commands.md)_
- Space boss 2 isn't on the list. It's a scene
- On `CHOSIS`, Crystal cave goes on to the ending
- You start at the level's start. You can't pick a checkpoint
- `/scale` doesn't work in `LEVEL SELECT`

### What they write back to your file

- The levels you finish, and the levels where you take every garib. Any level counts, even with a cheat's help
- The hub's progress, when yours is further
- Nothing else: not the name, the score, the lives or the sound

The file is written after each level you finish, and when you leave

The first write keeps the old file as `eeprom-solo.bin.bak`

`CHOSIS` is never written

## LOAD PACK

Pick a pack. It plays alone, in its level.

A game mode has no level of its own: the levels open first, under the mode's name

- The level the mode starts in is chosen, or else `HOST GAME`'s `LEVEL`
- Pick a level, and the mode starts there
- B goes back to `LOAD PACK`

No save file takes part

## Leaving

The pause menu's `Leave` and the `Esc` menu's `Game`, `Leave` go back to the menu

The pause menu's `Level select` takes you to another level. It works in `LEVEL SELECT` too, without cheats. See _[Controls](Controls.md)_

---

_[← Playing together](Playing-together.md)_ · _[Contents](README.md)_ · _[Cheats and chat commands →](Cheats-and-chat-commands.md)_
