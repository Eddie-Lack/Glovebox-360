# Practice

_Back to the [guide](README.md)_

`PRACTICE` on `SINGLEPLAYER` holds the games you play alone with tools

| Bar | What it does |
| --- | --- |
| `LEVEL SELECT` | Pick a file, then a level |
| `CHEATS` | The same as `LEVEL SELECT`, with the `Cheats` window open |
| `LOAD PACK` | Pick a pack and play it alone, in its level |

See _[Singleplayer](Singleplayer.md#level-select-and-cheats)_ for how each one starts

Only these three have the practice tools below

`NEW GAME` and `CONTINUE` don't: they play as the console does

`PLAY` on a pack's page in `MODS` doesn't, and neither does `PLAY` on `CUSTOM`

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

Controller 2 also flies the free camera, and its L is moon jump's button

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
| `Difficulty` | `as the file`, `Easy`, `Medium` or `Hard`. The game you're playing takes it at once, and every level after |

- Warps and resets happen when the menu closes. The menu closes by itself
- Only `Go` gives the lives, garibs and power-up. `Reset level` doesn't
- `Difficulty` doesn't change your save file on the PC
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
| `Write slot to file` | Writes the slot to `practice-state-N.bin` in your settings folder |
| `Read slot from file` | Reads that file back into the slot. Then `Load state` |
| `Write recording to file` | Writes the recording and its state to `practice-recording.bin` |
| `Read recording from file` | Reads it back. Then `Play recording` |
| `Clear this slot` | Empties the slot. Hold A |
| `Clear all slots` | Empties the ten slots. Hold A. The recording stays |

- A load from another level takes you there first, then loads
- The slots stay until you leave the game
- A recording starts a few frames after you ask, on the frame its state is saved
- A press of your own during a playback takes the controls back
- Frame advance and slow motion stop a recording and a playback
- A recording is up to 30 minutes long

### State files only work in this same build!

A file holds the game's memory as this program has it. Another version of g64coopdx, or another ROM, can't read it

A file from a pack's level only goes back into that pack

## HUD

Nothing shows at first. Turn on what you want to see

`Timer in frames too` and `Text shadow` are on at first

| Row | What it shows |
| --- | --- |
| `Timer` | The level's timer, as the game counts it |
| `Timer in frames too` | Adds the game frames to the timer |
| `Input display` | The buttons and the stick |
| `Input history` | Your last button presses under the input display, newest first, with how many frames each was held |
| `Controller display` | A picture of controller 1 or controller 2, lit as you press. `off` at first |
| `Controller display size` | `50%` to `200%` |
| `Glove position and speed` | Where the glove is, its speed across the ground `h` and up or down `v` |
| `Ball position and speed` | The same for the ball |
| `Glove action` | The glove's action, its time, `ground` or `air`, the lock and the ball's form |
| `Counters` | `Frame counter`, `Lag counter`, `Random seed`, `Last level time` |
| `Full-game timer` | A timer over the whole session, see below |
| `Text shadow` | A shadow behind the HUD's text |
| `Layout` | The x and y of each item, in steps of 2 pixels. `Trainer log x` is where the log's lines end |
| `Hide HUD` | Hides or shows the HUD. Quick action |

- `MODIFIED` in red, top right: this try won't count for a best time
- `frame advance` or the slow motion speed, top right
- A red dot and `recording` with its frames, or a green dot and `playing`, top right
- Messages show in the middle. With the menu open, on a box over it

### Full-game timer

| Row | What it does |
| --- | --- |
| `Show the full-game timer` | `game` and the time on the HUD, with the last split under it |
| `Splits` | A split at `each level` you leave, or at `each crystal` you bring back |
| `Start now` | Starts it from 0 |
| `Stop and clear` | Stops it and forgets the splits |
| `Time` | `running`, `stopped` or `done`, and the time |
| `Splits` | Each split's level and time |

It counts the console's time of each game frame that runs: a stopped game doesn't count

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
| `Cheats` | The game's cheats. They change once the game runs again: at once, or when the menu closes if it stops the game |
| `Power-ups` | Choose one, then `Give` |
| `Lives` | `0` to `9`. Set at once |
| `Health` | `1` to `3`. Set at once |
| `Random numbers` | `Freeze random numbers`, `one call`, `level start` |
| `Mute music` | On your PC only |
| `Mute sound effects` | On your PC only |
| `Fog` | `as the level` or `off`. Your picture only |
| `Movement and camera` | Moon jump, noclip, the free camera and the camera's speed, see below |
| `Set action` | Puts the glove in an action, or the ball in a state |
| `Chaos inputs` | `off`, `rare`, `sometimes` or `often`: the game gets buttons you didn't press, misses some you did, and the stick slips. Off while recording |
| `Ghost` | Your best run's glove, see below |
| `Trainers` | `L mash timing`, `MBZ-L timing`, `Line keeper`, `Moon Pound aim`, `Boss windows` and `Wall clip`, each its own switch, and `Trainer log`, see below |

A cheat, a power-up, lives, health, moon jump, noclip, the camera's speed, chaos, a set action, a poke, a difficulty or
a spawned actor make the try `MODIFIED`. A spawned actor shows `MODIFIED actors`

### Movement and camera

| Row | What it does |
| --- | --- |
| `Moon jump` | Hold L with the stick up, or L on controller 2: Glover rises |
| `Noclip` | Glover flies through everything. The stick moves him, D-pad up and down raise and lower him, R is 4 times as fast. The bindings are off meanwhile |
| `Noclip speed` | `2` to `64` units a frame. `8` at first |
| `Free camera` | `off`, or a speed from `2` to `32`. Controller 2 flies it: the stick moves, D-pad up and down rise and fall, C buttons or D-pad left and right turn, R fast, Z slow |
| `Camera speed` | `normal`, `fast` or `faster`: the game's camera turns faster |

The free camera is your view only. The game doesn't know about it

### Set action

| Row | What it does |
| --- | --- |
| `Glove action` | The practice ROM's list, from `idle` to `spin` |
| `Set glove action` | Puts the glove in it on the next frame |
| `Ball state` | `burst`, `release` or `normal` |
| `Set ball state` | Sets it on the next frame |

### Set action and pokes can crash the game!

They change the game in ways it never planned for

## Inspect

`Actors` and `Glove and ball` open a page of the game's values, from the frame shown last

Up and down scroll. B goes back

The Esc menu's `Inspect` window has the same values

| Row | What it does |
| --- | --- |
| `Memory` | The game's memory, at the N64's addresses, see below |
| `Frame log` | The last 256 game frames: buttons held, pressed (yellow) and latched (gray), the action and its time, the action lock and the no-control time. Up and down scroll, L turns recording on or off, Z clears |
| `Frame log records` | On: the frame log keeps each game frame |
| `Show the watch list` | The watched words on the HUD |
| `Collision view` | The level's collision faces over the picture, see below |
| `Hide objects` | Leaves kinds of things out of the picture: the landscape, scenery, water, platforms, Glover, the ball, enemies, power-ups, debris, the sky, the HUD, shadows, footprints, trails and lightning. `Show everything` brings them all back |
| `Spawn actor` | A list of the garibs, power-ups and enemies this level can make now. A makes one in front of Glover |
| `Show missed taps` | Counts the taps that would fall between two game frames on the console, see below |
| `Timing strip` | A band of black and white at the top of the picture, for video captures. `tools/stripdecode.py` reads it |
| `Memory corruption` | Pokes and bit flips, see below |

`Fog` and `Hide objects` only change your picture. The game still runs everything it hides

### Spawn actor can crash the game!

A spawned enemy, garib or power-up is one the level never planned for. Enemies only come in types the level already has

### Collision view

| Row | What it does |
| --- | --- |
| `Collision view` | `off`, `see-through` or `on surfaces` |
| `Radius` | `whole level`, `1000`, `500` or `250` units around Glover |
| `Colors` | `by terrain`, `by kind` (floor, wall, ceiling) or `by object` |
| `Back faces` | `faint`, `hide` or `same` |
| `Faces shown` | Floors, walls, ceilings, water, slippery, low gravity, the landscape and platforms, each its own switch |
| `Wireframe` | `off`, `over faces` or `alone` |
| `Face info` | A panel with the face under Glover and the face at the picture's center |
| `Faces drawn` | How many faces show now |
| `Collision spheres` | Glover's and the ball's spheres |
| `Enemy collision spheres` | The enemies' spheres |
| `Open collision edges` | Edges with a face on one side only, in pink |
| `Moon Pound holes` | A violet post on each hole where a falling glove touches no face |

The faces Glover and the ball touch now are white

Moon Pound holes:

- Some mesh corners have a tiny hole above them. A glove that falls onto one touches no face and goes through the floor
- Each post is 24 units tall and stands on the hole's center
- It shows the holes near Glover, up to 40 of them

### Missed taps

On the console, a tap shorter than a game frame can fall between two reads of the controller. The game never sees it

Your PC keeps such a tap until the next frame, so the game gets it. `Show missed taps` counts the taps the console
would have missed, and shows them orange on the input display

- It counts a press and its release that both came between two game frames
- A press, a release and a press again inside one frame don't count: the button is down when the frame reads it

### Memory

The address, its value as a number, and the 12 lines of words around it

| Button | What it does |
| --- | --- |
| Up, down, left, right | Change the address's digits |
| C left, C right | The value's size: 4, 2 or 1 bytes |
| R | Switch to the value: up and down then change its digit. Each change writes it to the game |
| A | Watches the word |
| L | Clears the watch list |
| Z | Pokes the word: it holds its value |
| Start | The pokes page |
| B | Back |

The watched words are green, the poked ones orange

### Memory corruption

| Row | What it does |
| --- | --- |
| `Pokes` | 8 pokes, with how many are set and running |
| `Apply once pokes` | Writes each `once` poke's value now |
| `Flip region` | `Glove actor`, `Ball actor`, `Level's actors` or `Memory view range` |
| `Range size` | `16 bytes` to `65536 bytes`, around the memory view's address |
| `Flip one random bit` | Flips one bit in the region |
| `Last flip` | Its address, bit and how many flips so far |
| `Clear all pokes` | Ends every poke |

On the pokes page: up and down pick a poke, left and right its mode (`off`, `once`, `freeze`, `random`, `flip`), C left and C right its size, C up and C down the bits that `random` and `flip` change, L and R how often they act. A writes it now, Z clears it

- Pokes only write inside the game's memory
- A flip in an actor never touches its pointers. On the console it can

## Ball controls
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
| `Trainer result hold` | `off`, `1 s`, `2 s` or `3 s`: how long a trainer shows its last result. `1 s` at first |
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

Drills for tricks with the ball, walking straight, the Moon Pound, wall clips and boss hits. They only watch: they change nothing in the game

Each has its own row in `Trainers`. The Esc menu's `Trainers` turns them on or off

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

### LINE

While Glover walks or rolls the ball with the stick held still and the camera behind him, `LINE` says which C button
keeps him on his line: `C-RIGHT`, `C-LEFT` or `OK`

- The line is where he heads once the stick has held still for 4 frames
- Then the view's turn off the line in degrees, the C taps of the last 20 frames, and how far he drifted, `L` or `R`
- A walk of 20 frames or more counts when it ends. Then `LINE` shows its frames and its drift

### MOON POUND

While Glover jumps, a strip of 8 cells shows what a slam does if you press Z on each of the next 8 frames (`+1` to `+8`)

- Green goes through the floor, red lands, olive falls into the void
- Gray: A is still held and lifts the jump, or the action lock would refuse the Z
- A white line marks the cell the numbers below are for
- `AIM`: the way to the nearest hole, in units
- `DIST`: how far it is. `DIST 0.00 INSIDE` is a clip
- `STICK`: the stick that closes the gap with one tap, or `STICK TOO FAR`
- `PHASE`: the height phase. 0.2 to 1.9 can clip
- `NO HOLE NEAR`: no hole within reach
- After the name: `NO EXIT` (the hub's Space exit wouldn't open), `FULL` (too many faces near), `HOLES?` (the list of holes may miss some)

It's quiet on the ground and in water. With Hercules and in the last boss it shows `GLOVE SCALED`

### WALL

For MAZ-R into a wall with the ball bearing. It works while Glover holds the ball

- `WALL`: the ball's distance to the wall in front of it, and its speed towards it
- `WINDOW`: where the clip works. In the air from 6 to 2.95 times the speed plus 3, on the ground 2.6 times
- `Z NOW: IN (3.1 TO SPARE)`, `TOO FAR BY 4.1`, `TOO CLOSE BY 1.2` or `TOO SLOW, NEEDS 3.2`
- `WALL AT AN ANGLE: A GUESS`: the wall is turned more than 30 degrees from the ball's way

When you cancel with Z, it keeps that frame's numbers for 8 frames:

- `CANCEL AT 15.0: IN`
- `R +1 ON TIME`: R belongs on the frame after the cancel
- `CLIPPED (3.7 BEHIND)` or `NO CLIP`

It's quiet with another ball, or with no wall ahead

### Boss windows

For the boss fights where a hit only counts after a wait: the whale in Atlantis, the Prehistoric boss and the last Space fight

- The top line: the boss and `HITS` made. In Space, each shoulder's and the head's health
- `WINDOW IN 12`: 12 frames until a touch counts. `WINDOW OPEN +3`: a touch counts, and has for 3 frames. `OPEN`: no hit yet. In Space, a row for each part
- The newest event: `HIT 49 ON TIME`, or `HIT 52 +3 (0.1S)` for 3 frames late. Green is on time, yellow up to 3 frames late, red later
- `TOUCH 1 EARLY`: a whale touch too soon. Nothing is lost
- `LOST 2 EARLY` (Space) and `LOST BOSS HURT 4` (Prehistoric): the boss ignored it, and the shot or snowball is gone
- `LOST TOO SLOW` and `LOST NOT SNOWBALL`: a snowball that's too slow (3 or less) or too small (9 or less)
- The last 8 events, newest first. The letter is the part: `W` whale, `C` crab, `F` fish, `P` Prehistoric boss, `L` and `R` the shoulders, `H` the head. `X` is a lost touch, `E` an early one
- Atlantis: `CRAB KILL WITHIN n`, `CRAB GETS UP`, `FISH STUN n`, `TOUCHING WHALE`, `TOUCH: BALL NOT FREE`
- Prehistoric: `SNOWBALL READY`, or the ball's size and speed
- Space: `RELOAD`, `SHOTS`, `LASERS` (before the boss leaves) and `AWAY`

The windows are 49 frames for the whale, 34 for the Prehistoric boss and 20 for each Space part. Noclip stops it

### Trainer log

`off`, `5`, `6`, `8` or `10` lines under the panel: each finished L mash run, MBZ-L attempt and walk, each slam, boss event and wall clip cancel

- `MP` lines are slams: `LAND 2.4 FROM A HOLE`, `CLIP`, `NO Z` or `NOT CHECKED`
- `BW` lines are boss events, with the part's letter
- `WC` lines are cancels: `WC IN 15.0 R+1 CLIPPED`
- Green is good, yellow is close, red is lost
- `Trainer log x` and `y` in `HUD`, `Layout` move it. At `152` and `22` it stays under the panel

### Result hold

When an attempt ends, its trainer shows the result for a moment, even if you start again

- `Trainer result hold` in `Settings` sets how long
- A new result takes the panel and starts the time again

## Not here from the console's practice ROM

- The SD card and the Controller Pak. Your settings, best times and ghosts are files on your PC instead
- The early title menu and the game's demos. A practice session starts right in a level
- The `instant` reset. Every reset already starts the level fresh
- `Controller 2: debug controls`. Controller 2 has its own bindings instead

---

_[← Singleplayer](Singleplayer.md)_ · _[Contents](README.md)_ · _[Cheats and chat commands →](Cheats-and-chat-commands.md)_
