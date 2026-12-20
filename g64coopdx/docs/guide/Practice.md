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

The tools are the practice ROM's: the same menu, the same pages, the same quick actions and the same HUD

### Not the game's own PRACTICE!

The game's title menu has a `PRACTICE` too. That one is the game's own mode, in `NEW GAME`

## The menu

Press all four C buttons on controller 1 to open and close the practice menu

On the keyboard the C buttons are `I` `K` `J` `L`: hold all four

| Button | In the menu |
| --- | --- |
| D-pad up and down | The row before or after. Hold to repeat: slowly at first, then faster |
| D-pad left and right | Change a value. On a number, hold Z to change in steps of 10. On Warp's `Level`, hold Z to jump a world |
| A | Choose the row |
| A held | Rows that forget something need A held for 10 game frames. The row fills up while you hold |
| B | Back one page. On the first page, close the menu |
| L | On a binding: clear it |

- The line at the bottom shows what the buttons do on the row
- The menu opens where you closed it: the same page and row
- The game stops while the menu is open. `Pause game in this menu` in `Settings` turns that off
- The game gets no button while the menu is open

The pause menu's `Practice` opens this menu too

## Quick actions

Hold the stick all the way in one straight direction, then press the D-pad

| Stick | D-pad up | D-pad right | D-pad down | D-pad left |
| --- | --- | --- | --- | --- |
| Up | Reset level | Last checkpoint | Warp | Hide HUD |
| Down | Frame advance on or off | One game frame | | Slow motion |
| Left | Save state | Play recording | Load state | Record input (again: stop) |

- A diagonal does nothing
- The game doesn't get the D-pad press
- `Bindings` changes each one

### On the keyboard, walking makes them too!

`W` `A` `S` `D` are the stick, and `T` `G` `F` `H` the D-pad

Walk forward with `W` and tap `T`, and the level starts again

## Controller 2

A second controller can have its own bindings. They need no stick direction

Bind it in `Bindings` by pressing the buttons on controller 2

You can only open the menu with controller 1

## The pages

| Page | What's on it |
| --- | --- |
| `Warp` | Levels, resets and checkpoints |
| `Savestate` | Ten slots, and input recordings |
| `HUD` | What shows over the game |
| `Frame advance` | Frame advance, one frame, slow motion |
| `Game` | Cheats, power-ups, lives, health, random numbers, sound, the ghost, trainers |
| `Inspect` | The glove, the ball and the actors |
| `Ball controls` | `Easy` or `Normal` |
| `Bindings` | The quick actions' buttons |
| `Settings` | Save and load the settings, the menu's look |
| `Version` | This program's build |

## Warp

| Row | What it does |
| --- | --- |
| `Level` | Choose a level. Hold Z and press left or right to jump a world |
| `Go` | Warp to the level. Quick action |
| `Reset level` | Start the level again. Quick action |
| `Last checkpoint` | Back to the last checkpoint. Quick action |
| `Checkpoint` | `0` is the level's start, then each checkpoint you've reached |
| `Checkpoints` | The chosen one and the last one: `0 of 1` is the start and one checkpoint |
| `Go to checkpoint` | Go to the chosen one. Quick action |
| `Lives` | `as is`, `0` to `9`. You start the warped-to level with them |
| `Garibs` | `0` to `99` |
| `Power-up` | `none`, `Rubber ball`, a spell or a ball type |

- Warps and resets happen when the menu closes. The menu closes by itself
- Only `Go` gives the lives, garibs and power-up. `Reset level` doesn't
- The power-up arrives once the level's opening is over and the timer runs
- `Go to checkpoint` takes only checkpoints you've reached in this try

## Savestate

| Row | What it does |
| --- | --- |
| `Slot` | One of ten slots |
| `Save state` | Keeps the game as it is now in the slot. Quick action |
| `Load state` | Puts the game back as it was in the slot, also from another level. Quick action |
| `Record input` | Saves a state, then records your input. Quick action. Again: stop |
| `Play recording` | Loads the recording's state and plays the input back. Quick action |
| `Recording` | Its length in frames, or `recording` or `playing` |
| `This slot` | The slot's level, or `empty` |
| `Pool` | How many of the ten slots have a state |
| `Clear this slot` | Empties the slot. Hold A |
| `Clear all slots` | Empties the ten slots. Hold A. The recording stays |

- A load from another level takes you there first, then loads
- The slots stay until you leave the game
- A recording starts a few frames after you ask, on the frame its state is saved
- A press of your own during a playback takes the controls back
- Frame advance and slow motion stop a recording and a playback
- A recording is up to 30 minutes long

## HUD

Only the timer is on at first, with its frames and the text shadow

| Row | What it shows |
| --- | --- |
| `Timer` | The level's timer, as the game counts it |
| `Timer in frames too` | Adds the game frames to the timer |
| `Input display` | The buttons and the stick |
| `Input history` | Your last button presses under the input display, newest first, with how many frames each was held |
| `Glove position and speed` | Where the glove is, its speed across the ground `h` and up or down `v` |
| `Ball position and speed` | The same for the ball |
| `Glove action` | The glove's action, its time, `ground` or `air`, the lock and the ball's form |
| `Counters` | `Frame counter`, `Lag counter`, `Random seed`, `Last level time` |
| `Text shadow` | A shadow behind the HUD's text |
| `Layout` | The x and y of each item, in steps of 2 pixels |
| `Hide HUD` | Hides or shows the HUD. Quick action |

- `MODIFIED` in red, top right: this try won't count for a best time
- `frame advance` or the slow motion speed, top right
- A red dot and `recording` with its frames, or a green dot and `playing`, top right
- Messages show in the middle. With the menu open, on a box over it

## Frame advance

| Row | What it does |
| --- | --- |
| `Frame advance` | Stops the game, or lets it go on. Quick action |
| `Frame step` | One game frame. Hold its quick action and it repeats after a moment |
| `Slow motion` | `off`, `1/2`, `1/3` or `1/4` |

- The game's timer and the frames count on with each step, as on the console
- A save or load while the game is stopped happens on the next frame

## Game

| Row | What it does |
| --- | --- |
| `Cheats` | The game's cheats. They change when the menu closes |
| `Power-ups` | Choose one, then `Give` |
| `Lives` | `0` to `9`. Set when the menu closes |
| `Health` | `1` to `3`. Set when the menu closes |
| `Random numbers` | `Freeze random numbers`, `one call`, `level start` |
| `Mute music` | On your PC only |
| `Mute sound effects` | On your PC only |
| `Ghost` | Your best run's glove, see below |
| `Trainers` | `L mash timing` and `MBZ-L timing`, see below |

A cheat, a power-up, lives or health make the try `MODIFIED`

## Inspect

`Actors` and `Glove and ball` open a page of the game's values, from the frame shown last

Up and down scroll. B goes back

The Esc menu's `Inspect` window has the same values

## Ball controls

`Easy`: the stick isn't reversed while Glover stands on the ball, whatever the difficulty

`Normal`: the game's own controls, reversed on Medium and Hard

`Easy` is the default. The choice is kept with `Save settings`

## Bindings

One row for each quick action

1. Select the action and press A. The row shows `press`
2. Let go of every button
3. Press the buttons you want, then let go of them all

- On controller 1, the stick direction you hold is part of it
- Nothing for a few seconds cancels. So does B alone, and the four C buttons
- A combination another action had moves to the new one
- L on a row clears it
- The game never sees a bound button while the binding fires

## Settings

| Row | What it does |
| --- | --- |
| `Save settings` | Writes the settings to `practice-settings.txt` |
| `Load settings` | Reads them back |
| `Default settings` | The defaults. Hold A |
| `Status` | `not saved`, `saved`, `loaded`, `defaults` or `failed` |
| `Pause game in this menu` | The game stops while the menu is open |
| `Menu opacity` | `clear`, `25%`, `50%`, `75%`, `85%` or `solid` |
| `Menu position across` | `left`, `center` or `right` |
| `Menu position down` | `top`, `middle` or `low` |
| `Clear practice best times` | Forgets them all. Hold A |
| `Save file` | Opens the Save file window, see below |

- `Save settings` keeps the HUD, its layout, the bindings, the ball controls and the menu's look
- Each practice game starts with the saved settings
- `practice-settings.txt` is next to `settings.ini`

## The Esc menu

`Esc`, `Game`, `Practice` has tools for the mouse

| Item | What it does |
| --- | --- |
| `Save state`, `Load state`, `Slot` | The same slots as the menu's |
| `Reset level` | Starts the level again |
| `Frame advance`, `Step`, `Slow motion` | As in the menu |
| `HUD` | A larger text HUD for the PC |
| `Ghost` | Shows or hides your best run's glove |
| `Random numbers` | `Normal`, `Hold`, `Level start` or `One call` |
| `Inspect` | Opens the Inspect window |
| `Save file` | Opens the Save file window |
| `Trainers` | Shows or hides the trainers, top right |

- `Slot` marks a slot with a save with `*`
- `Step` keeps the menu open: click it again for the next frame

## Best times

The end of a level gives its time: the game's own timer, at 20 a second

The fastest is your best. Each pack keeps its own

A try that you changed doesn't count. These make it `MODIFIED`:

- `Load state`, `Play recording`, `Frame advance`, `Frame step` and `Slow motion`
- `Last checkpoint` and `Go to checkpoint`
- A cheat, held or for one game, a power-up, lives, health, or Warp's extras
- `Random numbers` other than `Normal`
- The map's scale

`Reset level` and `Go` start a new try, which counts again

The best times are in `practice-times.txt`, next to `settings.ini`. One line for each level

### The lag counter is your PC, not the console!

It counts the frames that your PC couldn't show in time, as a slow PC or a stall would

The console's own slow frames aren't counted

## The ghost

Your best run of a level is saved with its time. In your next tries, its glove shows as a see-through glove

- It goes where your glove went, frame for frame
- It stays at its end for 40 frames
- It shows only on your screen. The game doesn't see it

Each level's ghost is a file next to `settings.ini`: `practice-ghost-` then the level

## Random numbers

The game draws its random numbers from one value. Each draw changes it

| Row | What it does |
| --- | --- |
| `Freeze random numbers` | The value now, held at the start of every frame. Again: back to normal |
| `Random numbers: one call` | One draw now. A frozen value moves on too |
| `Random numbers: level start` | The value now, given to each level at its start |

- The choice lasts until you change it. A `Load state` keeps it
- The game starts every level with the same value. `level start` makes that value the one you chose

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

## Not here from the console's practice ROM

- The SD card, the Controller Pak and the full-game timer
- The early title menu, the game's demos, `Difficulty (from the title)` and the `instant` reset
- Moon jump, noclip, camera speed, the free camera and the memory viewer
- The controller display, missed taps, the timing strip and chaos inputs
- The other trainers and their log

---

_[← Singleplayer](Singleplayer.md)_ · _[Contents](README.md)_ · _[Cheats and chat commands →](Cheats-and-chat-commands.md)_
