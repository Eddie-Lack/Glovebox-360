# Practice

_Back to the [guide](README.md)_

`PRACTICE` on `SINGLEPLAYER` holds the games you play alone with tools

| Bar | What it does |
| --- | --- |
| `LEVEL SELECT` | Pick a file, then a level |
| `CHEATS` | The same as `LEVEL SELECT`, with the `Cheats` window open |
| `LOAD PACK` | Pick a pack and play it alone, in its level |

See _[Singleplayer](Singleplayer.md#level-select-and-cheats)_ for how each one starts

These three have the practice tools below. So does `PLAY` on a pack's page in `MODS`

`NEW GAME` and `CONTINUE` don't: they play as the console does

`STUDIO` has other tools: a timeline, state files and routes. See _[Studio](Studio.md)_

### Not the game's own PRACTICE!

The game's title menu has a `PRACTICE` too. That one is the game's own mode, in `NEW GAME`

## The tools

| Tool | What it does |
| --- | --- |
| `Save state` | Keeps the game as it is now in the chosen slot |
| `Load state` | Puts the game back as it was in the slot |
| `Slot` | `1` to `4` |
| `Reset level` | Starts the level again from its start |
| `Level select` | Takes you to any level |
| `Checkpoint` | Takes you to a checkpoint you've reached |
| `Frame advance` | Stops the game. It moves on one frame at a time |
| `Step` | One frame, with `Frame advance` on |
| `Slow motion` | `Off`, `1/2`, `1/3` or `1/4` of the speed |
| `HUD` | The timers, the glove's place and speed, and your buttons |

- A slot loads only in the level it was saved in. In another level, `Load state` is gray
- A slot is kept until you save over it or leave the game
- `Reset level` keeps your slots
- `Step` turns `Frame advance` on when it's off
- The game's timer and the frames count on with each step, as on the console

## The pause menu

Start opens the pause menu. `Practice` opens the tools

- `Save state`, `Load state`, `Reset level` and `Step` close the menu
- `Load state` is gray when the slot is empty or from another level
- `Step` is gray until `Frame advance` is on
- `Level select` and `Checkpoint` are in the pause menu itself

## Quick keys on the controller

Hold the stick all the way in one straight direction, then press the D-pad

| Stick | D-pad up | D-pad right | D-pad down | D-pad left |
| --- | --- | --- | --- | --- |
| Up | `Reset level` | `Checkpoint` (the last one reached) | `Level select` | `HUD` on or off |
| Down | `Frame advance` on or off | `Step` | | `Slow motion`, next speed |
| Left | `Save state` | Next slot | `Load state` | Previous slot |

- A diagonal does nothing. Stick right does nothing
- The game doesn't get that D-pad press, nor the stick, until you let go of them
- The pause menu works the same and needs no stick

### On the keyboard, walking makes them too!

`W` `A` `S` `D` are the stick, and `T` `G` `F` `H` the D-pad

Walk forward with `W` and tap `T`, and the level starts again

## The Esc menu

`Esc`, `Game`, `Practice` has the same tools for the mouse

- `Slot` marks a slot with a save with `*`
- `Step` keeps the menu open: click it again for the next frame

Below them:

| Item | What it does |
| --- | --- |
| `Ghost` | Shows or hides your best run's glove |
| `Random numbers` | `Normal`, `Hold`, `Level start` or `One call` |
| `Inspect` | Opens the Inspect window |
| `Save file` | Opens the Save file window |
| `Trainers` | Shows or hides the trainers, top right |

## The HUD

On the left, below the counters:

| Line | What it shows |
| --- | --- |
| `TIME` | The level's timer, as the game counts it, then its frames |
| `FRAME` | The frames since the level started |
| `POS` | The glove's place: x, y, z |
| `SPEED` | The glove's speed across the ground, then `Y`, its speed up or down |
| `IN` | The buttons you hold, and the stick's x and y |
| `SLOT` | The chosen slot, `*` when it has a save, `FRAME ADVANCE` and the slow motion speed when they're on |

| `LAG` | Frames this try that your PC ran late |
| `RNG` | The game's random number now, the calls to it since the level started, and `HOLD` or `LEVEL START` |
| `BEST` | Your best time in this level, or `-` |
| `LAST` | The time of the last level you finished, then `NEW BEST` or `MODIFIED` |
| `MODIFIED` | This try won't count for a best time |

The HUD is off at each game's start

## Best times

The end of a level gives its time: the game's own timer, at 20 a second

The fastest is your best. Each pack keeps its own

A try that you changed doesn't count. These make it `MODIFIED`:

- `Load state`, `Frame advance`, `Step` and `Slow motion`
- `Checkpoint`
- A cheat, held or for one game
- `Random numbers` other than `Normal`
- The map's scale

`Reset level` and `Level select` start a new try, which counts again

The best times are in `practice-times.txt`, next to `settings.ini`. One line for each level

### LAG is your PC, not the console!

`LAG` counts the frames that your PC couldn't show in time, as a slow PC or a stall would

The console's own slow frames aren't counted

## The ghost

Your best run of a level is saved with its time. In your next tries, its glove shows as a see-through glove

- It goes where your glove went, frame for frame
- It stays at its end for 40 frames
- It shows only on your screen. The game doesn't see it
- `Ghost` in the Esc menu shows or hides it

Each level's ghost is a file next to `settings.ini`: `practice-ghost-` then the level

## Random numbers

The game draws its random numbers from one value. Each draw changes it

| Choice | What it does |
| --- | --- |
| `Normal` | As the game does |
| `Hold` | The value now, held at the start of every frame |
| `Level start` | The value now, given to each level at its start in place of the game's |
| `One call` | One draw now. With `Hold` or `Level start`, the kept value moves on too |

- The choice lasts until you change it. A `Load state` keeps it
- The game starts every level with the same value. `Level start` makes that value the one you chose

## Inspect

The `Inspect` window shows the game as the last frame left it

| Part | What it shows |
| --- | --- |
| `Glove` | Its place, its speed, its action and the action's time, the lock, whether it's on the ground, health, lives, garibs |
| `Ball` | Its place, its speed, its form, whether it's on the ground, whether the glove holds it |
| `Camera` | Its place, what it looks at, its angle |
| `Random numbers` | The value, the calls since the level started, the choice and its kept value |
| `Actors` | How many, and the 8 nearest the glove: their type, mode, hits, place and distance |

## Save file

Changes solo's save file: which levels are done, and where you have all the garibs

- `1` to `6` pick the file. A file with no game shows `-`
- A row for each world. `1`, `2`, `3`, `Boss` and `Bonus` are its levels
- `Levels` marks a level done, `Garibs` marks all its garibs taken
- `Save` writes the file. Solo reads it at its next start

CHOSIS and an empty file can't be changed: their boxes are gray

The file as it was before the game's first save is kept as `eeprom-solo.bin.bak`, next to the save file

### The game you're playing keeps what it gains!

A `LEVEL SELECT` or `CHEATS` game writes its progress back into its file when you leave

It adds only what it gained in that game. What you took away in `Save file` stays away

## Trainers

Two drills for tricks with the ball. They only watch: they change nothing in the game

| Trick | What it is |
| --- | --- |
| L mash | L again and again while Glover holds the ball or stands on it. He switches between the two, and the ball rolls faster than when he walks on it |
| MBZ-L | While Glover holds or bounces the ball: B (the slap's windup), cancelled with Z, then L on the next frame. The ball's speed goes from 7 to about 10.3 |

A frame here is one frame of the game, as the console runs it: 20 to 30 a second

### L MASH

`L MASH` then the presses, how many were on time, the ball's speed and a grade

- A press is on time 2 frames after the one before
- A run starts with an L while Glover holds the ball or stands on it
- It ends 12 frames after its last press, or when he lets go. It counts from 3 presses
- During a run: the ball's speed now. After it: the run's top speed, then `GOOD` (90% of the gaps on time), `OK` (70%) or `SLOPPY`

### MBZ-L

`MBZ-L` then `B` or `A`, the ball's speed at the aim, its top speed after L, and where L fell

- B while Glover holds or bounces the ball starts it. So does A while he holds it
- L belongs on the frame after the first frame with Z down, once the aim shows
- `ON TIME`, `EARLY` or `LATE` and the frames, or `NO AIM`, `NO Z`, `NO L`
- During an attempt: its frames so far
- It ends 6 frames after L, or 40 frames after its start

---

_[← Singleplayer](Singleplayer.md)_ · _[Contents](README.md)_ · _[Cheats and chat commands →](Cheats-and-chat-commands.md)_
