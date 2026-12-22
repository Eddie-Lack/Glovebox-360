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
| `W` `A` `S` `D` or arrow keys | Stick | Moves. Online, a diagonal is as fast as a straight move. In solo, it's the N64 stick's corner |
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

### Tips

The game's tips show your own keys and buttons in place of the N64's pictures

- The stick shows as your movement keys, such as `WASD` or `ARROWS`
- With an N64-style controller, or with `Console picture` on, the tips keep the N64's pictures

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
| `Settings` | `Graphics`, `Audio`, `Controls` and `Camera`. On the start screen, in solo and in `STUDIO` only |
| `Online game` | `Players`, `Chat`, `Cheats`, and the pause menu's choices. Online only |
| `Game` | In solo: `Cheats` and `Leave`. In `STUDIO`: `Leave` |
| `Studio` | The studio's windows. In `STUDIO` only. See _[Studio](Studio.md)_ |
| `Log` | The log |

Here, `Camera` has `Mouse sensitivity` only. The start screen's `SETTINGS` has the rest

In a game, your settings are in your pause menu: see _[Settings in the pause menu](#settings-in-the-pause-menu)_

While you type in a box, your keys go to the box

## Your pause menu

Start (`Enter` on the keyboard) opens your own pause menu

### Online it doesn't stop the game!

The others play on, and your glove waits. An enemy can still hurt it.

In `PRACTICE`'s `LEVEL SELECT`, `CHEATS` and `LOAD PACK` it stops the game, as the game's own pause does. The music gets quieter and the effects stop

The level editor never stops

| Choice | What it does |
| --- | --- |
| `Continue` | Closes the menu |
| `Checkpoint` | Your checkpoints. Pick one, and your glove and ball go there. See _[below](#checkpoint)_ |
| `Level select` | The list of levels. Pick one, and you go there |
| `Practice` | The practice tools, in `PRACTICE`'s games only. See _[Practice](Practice.md)_ |
| `Settings` | Your settings. See _[below](#settings-in-the-pause-menu)_ |
| `Mod options` | The pack's options, for the host of a game whose pack has some. Left and right change one |
| `Custom` | The custom options. The host changes them, left and right. Not in the level editor. See _[Custom](Custom.md)_ |
| `Menu` | The `Esc` menu, for your controller. See _[below](#the-esc-menu-with-a-controller)_ |
| `Invite` | In the level editor: opens a room for friends |
| `Exit` | The ways out. See _[below](#exit)_ |

Some game modes hide `Checkpoint`: Hide and Seek, Prop Hunt, Tag and Hot Potato

Every list works the same:

- Up and down choose
- Left and right change a value, or go six rows at a time in a long list
- A picks. On `Back` it goes back
- B goes back one list, and closes the menu on the first one
- Start closes the menu, from any list

With the mouse: point at a choice, left click picks it, right click goes back one list, and the wheel moves up and down

It fades in and out, as the game's own pause menu does. It takes no button until it's in, about 0.6 seconds

Press Start while it fades out and it opens again

Your glove gets your buttons back as soon as it closes. The sound stays as loud while it's open

### Checkpoint

| Row | What it does |
| --- | --- |
| `Back` | Back to the pause menu |
| `Checkpoint 1`, `Checkpoint 2`... | Each checkpoint you've reached in this level, by its number in the level. In most levels `Checkpoint 1` is the level's start |
| `Level start` | The level's start, in a level with no checkpoints |

The list starts at your checkpoint. Picking one makes it your checkpoint

Checkpoints you haven't reached aren't in the list. With the game's cheat that opens every checkpoint, they all are

`Esc`, `Online game`, `Checkpoint` has the same list

### Exit

| Row | What it does |
| --- | --- |
| `Back` | Back to the pause menu |
| `Back to the hub` | Takes you out of the level, as the hub exit does. Not in the level editor |
| `Back to the lobby` | Host only. Asks `Back to the lobby?`, then ends the game for everyone. You all go back to the waiting room, still together. Change the level, the pack or `CUSTOM` there, and start a new game. See _[Hosting and joining](Hosting-and-joining.md#change-the-game-while-you-wait)_ |
| `Leave` | Asks `Leave?`, then goes back to the start screen. The others play on. The level editor asks `Leave without saving?` when you have edits you didn't save |

The list starts at `Back to the hub`, or at `Leave` in the level editor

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

`Settings` has `Graphics`, `Audio`, `Controls`, `Player` and `Appearance`. Each row shows its value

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
| `Player` | `NAME`, `SENSITIVITY`, `FREE CAMERA`, `INVERT Y`, `NAME TAGS`, `SCOREBUG` |
| `Appearance` | Two lists: `Pause menu` (`PAUSE MENU`) and `Glove and ball` (`GLOVE MODEL`, `BALL MODEL`, `COLORS`, `GLOVE COLOR`, `BALL COLOR`) |

Each change is kept at once

`KEYBOARD` and `CONTROLLER` open the Controls window with your keys or your buttons, and `NAME` opens a window with your name. B on your controller or `Esc` closes it, also while the window waits for a key

While any `Esc` window is open, your pause menu waits behind it. B on your controller closes that window too, the Chat window included

Your name tags and Mr Tip's box hide while your pause menu shows

### Pause menu styles

`Appearance`, `Pause menu`, `PAUSE MENU` picks how your pause menu looks. Only you see it. The rows and the buttons stay the same

| Style | What it looks like |
| --- | --- |
| `GLOVER` | The game's own green pane. The default |
| `8-BIT` | A black box with a white frame and blocky letters. It opens in bands, and the arrow blinks |
| `16-BIT` | A blue window with a bevel and a white glove that points at your choice |
| `POLYGON` | A purple slab with chrome edges that swings in, and a spinning gem |
| `MODERN` | A dark card at the left, a pill behind your choice and a thin scroll bar |
| `FUTURE` | A cyan hologram with corner brackets, scan lines and a drifting grid |
| `DELUXE` | Everything at once. It adds `Synergy Center`, with twelve menus of options that do nothing |

`DELUXE`'s options change nothing in the game. Its real rows still work

In VR the headset always shows `GLOVER`

The start screen's `SETTINGS`, `PLAYER` has `PAUSE MENU` too

The chat's lines hide while a section is open. They're still in the Chat window

## The Esc menu with a controller

Your pause menu's `Menu` opens the `Esc` menu over it. Its first menu is lit

| Button | What it does |
| --- | --- |
| D-pad or stick | Moves on the bar, in a menu and in a window |
| A | Opens a menu, picks an item, presses a button or ticks a box |
| B | Closes the `Esc` menu and its windows. Your pause menu stays |

- On a slider, A starts the change, left and right change it, and A ends it
- To get to another window, pick `Menu` again
- A on `Chat`'s line or on `Player`'s `Name` opens a keyboard at the bottom. It works as the start screen's: see _[Typing with a controller](The-menu#typing-with-a-controller)_. Start or `OK` sends the line or takes the name
- The chat key's line (`Y`) is for the keyboard only

## Tips

Press B at a tip to read it. A turns the page, and closes it on the last page.

Reading doesn't stop the game, but nothing hurts you while you read

A tip the game opens by itself opens for every player in the level. Each player closes their own.

---

_[← Settings](Settings.md)_ · _[Contents](README.md)_ · _[Hosting and joining →](Hosting-and-joining.md)_
