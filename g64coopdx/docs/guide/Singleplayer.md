# Singleplayer

_Back to the [guide](README.md)_

`SINGLEPLAYER` on the first page

| Bar | What it does |
| --- | --- |
| `CONTINUE` | Goes on with the file you played last, once you're at the file select. Its name is on the bar. Gray until you've played a file |
| `NEW GAME` | The game from its start. At the file select, the glove is on the first empty file |
| `PRACTICE` | `LEVEL SELECT`, `CHEATS` and `LOAD PACK`, with the practice tools. See _[Practice](Practice.md)_ |
| `STUDIO` | The game with the studio: a timeline you pause and scrub, state files, routes and the search. See _[Studio](Studio.md)_ |
| `CUSTOM` | A level, or Non-stop, with your own gravity, speeds, balls and more. See _[Custom](Custom.md)_ |
| `ARCHIPELAGO` | Play in an Archipelago room. See _[Archipelago](Archipelago.md)_ |
| `OPTIONS` | Solo's own settings, in `GAME` and `CHEATS`. See _[Options](#options)_ |

## Solo

`NEW GAME` and `CONTINUE` play the game as it is, with its music and sounds

- The game starts as the console does: the logos, the fly-through, then the title menu
- Start skips the logos and the fly-through
- Wait on the title menu and a demo plays
- The title menu has `OPTIONS` (the volumes, `CREDITS` and `HI SCORES`), `PRACTICE` and `TIME TRIAL`
- `START` on the title menu opens the file select. `CONTINUE` then picks your file for you
- Pick a file and type your name, and the game starts
- On the name screen, type with your keyboard: letters, digits, `Backspace` and `Enter`. `Backspace` on an empty name goes back. The stick works too
- Solo plays as the console does: no cheats, and the game's own glove and ball. `OPTIONS` changes that
- Solo's input, picture and sound are the console's too. See _[Like the console](#like-the-console)_
- The `Esc` menu's `Game`, `Cheats` opens the `Cheats` window. Every cheat is off until you turn it on
- B on the file select goes back to the bars. B on the bars goes back to the title menu
- `QUIT GAME` in the game's pause menu goes back to the title menu
- In the `Esc` menu, `Game`, `Leave` goes back to `SINGLEPLAYER`

### SKIP TITLE

Turn on `OPTIONS`, `GAME`, `SKIP TITLE` to start at the file select

- No logos, no fly-through and no title menu
- B on the file select's bars goes back to `SINGLEPLAYER`
- `QUIT GAME` in the game's pause menu goes back to `SINGLEPLAYER`
- Your settings are in the `Esc` menu's `Settings`

### CHOSIS

`CHOSIS` is a complete game: every level done, every garib, every crystal in the cave

- It's off at first. Turn on `OPTIONS`, `GAME`, `CHOSIS`
- With it on, an empty file 2 becomes `CHOSIS` at every solo start
- A `CHOSIS` file is the same again at every solo start. What you do with it isn't kept
- A file 2 with your own game is never touched
- Copy `CHOSIS` to another file to keep a game that starts from 100%

### Your save

Solo saves at the game's usual times, such as when you leave a level

- The save is `eeprom-solo.bin` in your own folder (see _[Getting started](Getting-started.md)_)
- All six files are yours. File 2 holds `CHOSIS` only when you turn it on
- The first save of a session keeps the file as it was, as `eeprom-solo.bin.bak`. Put it back in place of `eeprom-solo.bin` to go back to it
- A file with a damaged checksum comes up empty

Online games don't read or write this file

## LEVEL SELECT and CHEATS

They're on `PRACTICE`. They play alone, with the online game's rules: a death takes no life, and an exit has no end screen

They have the practice tools: savestates, reset, frame advance, slow motion and a HUD. See _[Practice](Practice.md)_

- The lives in the corner stay as they are: a death doesn't take one

1. Pick a file on `SAVE FILE`. It shows each file's levels done, such as `12/30`. An empty file is `EMPTY`, and plays as a new game
2. Pick a level

The game starts in that level with the file's progress

- Both have the `Cheats` window: `Esc`, `Game`, `Cheats`. Every cheat is off at the start
- `CHEATS` opens the `Cheats` window at the start. See _[Cheats and chat commands](Cheats-and-chat-commands.md)_
- Space boss 2 isn't on the list. It's a scene
- On `CHOSIS`, Crystal cave goes on to the ending
- You start at the level's start. The pause menu's `Checkpoint` takes you to a checkpoint once you've reached it

### What they write back to your file

- The levels you finish, and the levels where you take every garib. Any level counts, even with a cheat's help
- The hub's progress, when yours is further
- Nothing else: not the name, the score, the lives or the sound

The file is written after each level you finish, and when you leave

The first write keeps the old file as `eeprom-solo.bin.bak`

`CHOSIS` is never written

## Options

`OPTIONS` on `SINGLEPLAYER` has two pages: `GAME` and `CHEATS`. Every option starts as on the console

### GAME

| Bar | What it does |
| --- | --- |
| `SKIP TITLE` | Solo starts at the file select. See _[SKIP TITLE](#skip-title)_ |
| `EASY BALL` | The stick isn't reversed on the ball, at every difficulty |
| `BALLWORLD` | Every level as the ball alone. Ballworld has its own save |
| `CAMERA FOLLOW` | How fast the camera follows the glove, from `100` (the game's own) to `300` |
| `CHOSIS` | An empty file 2 becomes `CHOSIS`. See _[CHOSIS](#chosis)_ |
| `MY GLOVE AND BALL` | Your own glove and ball models from `SETTINGS`, `PLAYER` |
| `SOLO FREE CAMERA` | The free camera in `LEVEL SELECT`, `CHEATS` and `LOAD PACK`. Off: the D-pad moves the glove as on the console |
| `RECORD INPUT` | Records solo's input to a file in your folder |
| `SHORT TAPS` | `YES` keeps a tap shorter than a frame. The console misses it |
| `STICK` | `OCTAGON` is the N64 stick's gate. `ROUND` is the online game's |
| `BLEND FRAMES` | `YES` blends two frames for a smooth picture. The picture is then up to a frame late |
| `SOUND DELAY` | `SHORT` plays sound 25 to 75 ms after the game asks for it. `LONG` is about 200 ms |
| `CONSOLE PICTURE` | `YES` draws the picture as an N64 does |

### CHEATS

| Bar | What it does |
| --- | --- |
| `PAUSE CHEAT LIST` | R or Z in the game's pause menu opens the game's cheat list |
| `INFINITE LIVES` | The game's cheat, held on |
| `INFINITE HEALTH` | The game's INFINITE ENERGY cheat, held on |
| `UNLOCK ALL LEVELS` | The game's open portals and open levels cheats, held on |
| `LEVEL SELECT CHEAT` | The game's level select cheat, held on |

Each one counts from the next solo start

They're kept in `settings.ini`, in its `[solo]` part. A standalone weemitt's settings don't reach solo

`CONSOLE PICTURE` is the same setting as `Console picture` in the `Esc` menu's `Graphics`. It's kept in `[image]`, and it counts at once, also online

### Like the console

Solo's input, picture and sound start as the console's:

- The game reads your controller once a frame. A press shorter than a frame doesn't count
- The stick has the N64's octagon gate: a full diagonal reaches the gate's corner
- The keys move the stick as far as a real stick goes: a diagonal is the gate's corner
- Each frame shows the game's last frame, held until the next one. Nothing is blended
- Sound plays 25 to 75 ms after the game asks for it
- Each sound's volume and side are the ones the game itself works out

`LEVEL SELECT`, `CHEATS` and `LOAD PACK` play with the online game's input and sound

## LOAD PACK

`LOAD PACK` is on `PRACTICE`. Pick a pack. It plays alone, in its level.

- The panel shows the chosen pack: what it is, its level, and its check
- A pack with versions, such as `FIRST PERSON`, is one bar. `MODS` picks the version

A game mode has no level of its own: the levels open first, under `LEVEL`

- The level the mode starts in is chosen, or else `HOST GAME`'s `LEVEL`
- Pick a level, and the mode starts there
- B goes back to `LOAD PACK`
- A mode made for one level, such as `BASKETBALL`, starts there at once

No save file takes part

The `Cheats` window is there too: `Esc`, `Game`, `Cheats`. Every cheat is off at the start

## The Esc menu

Every solo game has the same bar: `Settings`, `Game` and `Log`

- `LEVEL SELECT`, `CHEATS` and `LOAD PACK` have no `Cheats for everyone`, no player list and no `To my level`: you play alone

## Leaving

The pause menu's `Exit`, `Leave` and the `Esc` menu's `Game`, `Leave` go back to the page the game started from, on the same bar

The pause menu stops the game while it's open, as the game's own pause does

The pause menu's `Level select` takes you to another level. It works in `LEVEL SELECT` too. See _[Controls](Controls.md)_

## Where a console would crash

The game has spots where a console crashes, hangs or drops a picture

The PC game has guards there, and goes on

These are the ones you can reach in the game itself

| On a console | On the PC |
| --- | --- |
| A spinning platform that touches something with 4 of its faces at once crashes the game | It looks at 4 faces at most, and goes on |
| The frog's tongue when the game's list of shots is full crashes the game | The tongue ends |
| The game runs out of memory and hangs | The memory is 24 MB, so it doesn't run out |
| A frame's picture too big for the graphics task is dropped | The limit is much higher |
| A math error, such as a camera with nothing to look at, hangs the game | The math gives a value and the game goes on |
| A tiny number (below about 1e-38) used in math hangs the game | The PC computes with it |

The console turns a result that tiny into 0

The PC keeps it, so the camera and the glove can move a tiny bit differently

See _[the comparison with the N64](../../weemitt/docs/n64-comparison.md#tiny-floats)_

Packs and online games have more guards: too many objects, vertices, wind or lightning, a missing texture, a broken level file

A level that breaks one stops with a message, or draws less

See _[level file safety](../discovery/level-file-safety.md)_

### A route that crashes a console works here!

A glitch that crashes or hangs the console doesn't on the PC

Check a crash route on a console

---

_[← Playing together](Playing-together.md)_ · _[Contents](README.md)_ · _[Practice →](Practice.md)_
