# Controls

_Back to the [guide](README.md)_

A gamepad works as an N64 controller

The level editor has its own controls, see _[The level editor](The-level-editor.md)_

## Keyboard and mouse

| Mouse or key | N64 | What it does |
| --- | --- | --- |
| Mouse | | Turns the camera |
| Left click | A, or B with the ball | Jumps. With the ball, bounces it |
| Right click | B, or A with the ball | Points. With the ball, lobs it or slaps it |
| Wheel | C-down | Camera nearer or farther |
| `W` `A` `S` `D` or arrow keys | Stick | Moves. A diagonal is as fast as a straight move |
| `Left Shift` or `Z` | Z | |
| `Space` or `Q` | L | |
| `R` or `E` | R | |
| `C` | A | For menus and tips |
| `X` | B | For menus and tips |
| `I` `K` `J` `L` | C buttons | |
| `T` `G` `F` `H` | D-pad up, down, left, right | |
| `Enter` | Start | Your pause menu |
| `Esc` | | The menu at the top of the window |
| `Y` | | The chat line, in an online game |
| `F11` or `Alt`+`Enter` | | Window or full screen |

Chat and the player list are on _[Playing together](Playing-together.md)_

Change any key or button in `Esc`, `Settings`, `Controls`. In a game, it's your pause menu's `Settings`, `Controls`, `KEYBOARD` or `CONTROLLER`. A key belongs to one input at a time.

### Played an older version?

Your settings keep your old keys: `Space` stays A, and `R` does nothing

`Esc`, `Settings`, `Controls`, `Keyboard`, `Reset to defaults` gives you the new keys

### The clicks

Each click is the button the game wants for what your glove does when the click starts

- Without the ball, left click jumps. Hold right click to point, or click near your ball to grab it
- With the ball, a quick left click bounces it. Hold it to aim a throw, and let go to throw
- With the ball, a short right click lobs it. Hold right click to wind up a slap, and let go to slap
- At a tip, left click is A and right click is B

### The wheel

- Each notch is one of the game's three camera distances
- It stops at the nearest and the farthest
- It does nothing where the game's camera can't zoom, such as in C-up's look-around mode and in scenes
- Each player has their own distance

## The free camera

Online, the mouse turns your own camera. Only you see it.

- It goes all the way round your glove, and stays where you turn it
- Mouse up and down raise and lower it
- The stick and the d-pad move your glove from its point of view
- C-left and C-right turn it too
- It has no walls: it can stand inside one

The game's own camera comes back in C-up's look-around mode, in scenes, and when a level points the camera at something

Things far away that the game's own camera doesn't see, such as enemies, may stand still in your picture

Turn it off with `SETTINGS`, `CAMERA`, `FREE CAMERA`. Then the mouse turns the game's camera with C-left and C-right, and walls stop it.

In solo the mouse always turns the game's camera

The window holds the mouse while you play. It lets go while a menu is open, and when you switch to another window.

## The Esc menu

`Esc` opens a menu at the top of the window

The game goes on while it's open, also when you play alone

Start on a controller closes it. That press doesn't pause the game

| Menu | What it has |
| --- | --- |
| `Settings` | `Graphics`, `Audio`, `Controls` and `Player`. On the start screen and in solo only |
| `Online game` | `Players`, `Chat`, `Cheats`, and the pause menu's choices. Online only |
| `Log` | The log |

Here, `Player` has `Mouse sensitivity` only. The start screen's `SETTINGS` has the rest

In a game, your settings are in your pause menu: see _[Settings in the pause menu](#settings-in-the-pause-menu)_

While you type in a box, your keys go to the box

## Your pause menu

Start (`Enter` on the keyboard) opens your own pause menu online

### It doesn't stop the game!

The others play on, and your glove waits. An enemy can still hurt it.

| Choice | What it does |
| --- | --- |
| `Resume` | Closes the menu |
| `Back to checkpoint` | Your glove and ball go to your last checkpoint, or the level's start |
| `Back to the hub` | Takes you out of the level, as the hub exit does |
| `Level select` | The list of levels. Pick one, and you go there |
| `Settings` | Your settings. See _[below](#settings-in-the-pause-menu)_ |
| `Back to the lobby` | Host only. Asks `Back to the lobby?`, then ends the game for everyone. You all go back to the waiting room, still together, and you can start a new game there |
| `Leave the online game` | Asks `Leave?`, then goes back to the start screen. The others play on |
| `Invite` | In the level editor: opens a room for friends |
| `Leave` | The level editor's name for `Leave the online game` |

Up and down choose, A picks, B or Start closes it

With the mouse: point at a choice, left click picks it, right click closes the menu, and the wheel moves up and down

It fades in and out, as the game's own pause menu does. It takes no button until it's in, about 0.6 seconds

Press Start while it fades out and it opens again

Your glove gets your buttons back as soon as it closes. The sound stays as loud while it's open

### Level select

The list starts at your level

| Button | What it does |
| --- | --- |
| Up, down | Choose a level |
| Left, right | Six rows at a time |
| A | Takes you to the level. The others play on |
| B or `Back` | Back to the pause menu |
| Left click | Takes you to the level you click |
| Right click | Back to the pause menu |
| Wheel | Choose a level |

The host can always use it. You can when the host turns on `Cheats for everyone`. Else it's gray

There's no `Level select` on the level editor's canvas

It's gray in the Forge's edit mode too

The `Esc` menu has it too: `Online game` (`Game` when you play alone), `Level select`, then a level

### Settings in the pause menu

`Settings` has `Graphics`, `Audio`, `Controls` and `Player`. Each row shows its value

| Button | What it does |
| --- | --- |
| Up, down | Choose a row |
| Left, right | Change the value |
| A | Opens a section, or changes the value |
| B or `Back` | Back one list |
| Left click | Chooses the row. On the value's left half it's left, on its right half it's right |
| Right click | Back one list |

| Section | Rows |
| --- | --- |
| `Graphics` | `FULL SCREEN`, `VSYNC`, `FRAME RATE LIMIT`, `RESOLUTION SCALE`, `ANTI-ALIASING`, `TEXTURE FILTERING`, `WIDESCREEN` |
| `Audio` | `MASTER VOLUME`, `MUSIC VOLUME`, `EFFECTS VOLUME`, `MENU MUSIC`, `MUTE UNFOCUSED` |
| `Controls` | `KEYBOARD`, `CONTROLLER`, `DEAD ZONE`, `FULL TILT AT` |
| `Player` | `NAME`, `GLOVE MODEL`, `BALL MODEL`, `COLORS`, `GLOVE COLOR`, `BALL COLOR`, `SENSITIVITY`, `FREE CAMERA`, `INVERT Y`, `NAME TAGS`, `SCOREBUG` |

Each change is kept at once

`KEYBOARD` and `CONTROLLER` open the Controls window with your keys or your buttons, and `NAME` opens a window with your name. B on your controller or `Esc` closes it, also while the window waits for a key

While any `Esc` window is open, your pause menu waits behind it. B on your controller closes that window too, the Chat window included

Your name tags and Mr Tip's box hide while your pause menu shows

The chat's lines hide while a section is open. They're still in the Chat window

## Tips

Press B at a tip to read it. A turns the page, and closes it on the last page.

Reading doesn't stop the game, but nothing hurts you while you read

A tip the game opens by itself opens for every player in the level. Each player closes their own.

---

_[← Settings](Settings.md)_ · _[Contents](README.md)_ · _[Hosting and joining →](Hosting-and-joining.md)_
