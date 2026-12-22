# The menu

_Back to the [guide](README.md)_

The start screen is a menu in the game's own bars and letters

- The bars are down the left
- A panel on the right shows your player and facts about the page
- A level of the game plays behind each page, with its name at the top right
- The game's menu theme plays

The screen shows up to five bars. A page with more scrolls as you move.

A yellow arrow at the left of the bars shows that there are more bars above or below. `JOIN GAME`'s list of games has them too

The `Esc` menu's windows fit in the program's window. A window that holds more scrolls, with a yellow arrow at its right edge where there's more

Past the first or the last bar, the choice goes round to the other end

## The pages

| Page | What's on it |
| --- | --- |
| First page | `UPDATE` when a newer release is out (_[Updates](Settings.md#updates)_), `SINGLEPLAYER`, `MULTIPLAYER`, `LEVEL EDITOR`, `SETTINGS`, `MODS`, `EXIT`. The panel shows your name, colors, glove and ball, and `FRIENDS`: the players of your last online game |
| `SINGLEPLAYER` | `CONTINUE`, `NEW GAME`, `PRACTICE` (`LEVEL SELECT`, `CHEATS`, `LOAD PACK`), `STUDIO`, `CUSTOM`, `ARCHIPELAGO`, `OPTIONS`. See _[Singleplayer](Singleplayer.md)_ |
| `MULTIPLAYER` | `HOST GAME` and `JOIN GAME`. See _[Hosting and joining](Hosting-and-joining.md)_ |
| `LEVEL EDITOR` | `CANVAS`, `EDIT LEVEL`, `EDIT PACK`, `MY LEVELS`. See _[The level editor](The-level-editor.md)_ |
| `SETTINGS` | `PLAYER`, `CAMERA`, `ONLINE`, `CONTROLS`, `GRAPHICS`, `AUDIO`. See _[Settings](Settings.md)_ |
| `MODS` | `NONE`, every pack the game finds, and `SWAPS`. See _[MODS](#mods)_ below |

`EXIT` closes the program

When you leave a game that the menu started, you come back to the menu

## Keys and controller

| Key | Controller | What it does |
| --- | --- | --- |
| Up, Down | D-pad or stick | Chooses a bar |
| Left, Right | D-pad or stick | Changes the value on a bar with - and +. In a long list, moves five bars |
| `Page Up`, `Page Down` | | Moves five bars in a long list |
| `Enter` | A or Start | Presses the bar. On a bar with - and +, steps the value as Right does |
| `Esc` | B | Goes back a page, or cancels while the program connects |
| `Backspace` | | Takes back a letter. On other bars it goes back |
| Letters | A, Z | Type on a bar with a blinking mark |
| `F11` or `Alt`+`Enter` | | Window or full screen. The game keeps the choice |

On the first page, `Esc` opens the menu at the top of the window, with `Settings`

A host on the `HOSTING` page is asked first: the page turns to `LEAVE?`, with `YES` and `NO`

### Typing with a controller

A on a bar with a blinking mark opens a keyboard at the right

| Button | What it does |
| --- | --- |
| D-pad or stick | Moves on the keys |
| A | Presses the key |
| B | Takes the last letter away |
| Start | Done |

- `OK` is done too, and `DEL` takes a letter away
- `SPACE` types a space
- `abc` shows the small letters, `ABC` the capitals. Archipelago's bars only
- Z on the bar still takes the last letter away
- Another bar, `Esc` or a right click closes the keyboard
- A on a whole room code joins, as before

The game's letters are capitals only. Names and titles show in capitals, but keep the letters you typed.

A name or a title takes letters, digits and these marks: `!` `'` `*` `,` `-` `.` `/` `:` `?`

## The mouse

| Mouse | What it does |
| --- | --- |
| Move over a bar | Chooses it |
| Left click | Presses the bar. On a bar with - and +, its left end is -, its right end is +, and its middle is + too |
| Left click on `BACK` | Goes back a page. `BACK` is above the page's name |
| Right click | Goes back a page |
| Wheel | Scrolls a page with more than five bars |

The glove beside the chosen bar follows your mouse. Its fingertip is the pointer.

A key or the controller sends the glove back to the bar

A click on a gray bar, a panel or nothing does nothing

The mouse only chooses a bar when it moves

## MODS

`MODS` lists `NONE` and every pack the game finds

- A or a click on `NONE` turns every mod off
- The chosen row says `CHOSEN`, also `NONE` when no mod is on
- A on a pack opens its page
- Similar modes share one bar, such as `HUNTER` and `FIRST PERSON`. Its page has a bar to pick which one, such as `DIFFICULTY`
- The panel shows the highlighted pack: what it is, its `TYPE` (`LEVEL PACK` or `GAME MODE`), where it comes from (`FOLDER`, `DOWNLOADED` or `SAVED` by the Forge) and its level
- `PLAYERS 2+` shows on a mode that needs at least 2 players, such as `TAG`
- `CHOSEN` with a green mark shows on the chosen one

A pack of a mode alone shows the level it starts in, or `ALL LEVELS`

A pack says what it is in its `about.txt`. A pack without one shows no description

The game finds packs in `packs` next to the program, in `packs` in the folder you started it from, and in `packs` in your own folder (downloads and Forge saves)

MODS reads the packs again each time it opens. A new download, save or copied folder shows without a restart.

`SWAPS`, the last bar, opens the swap packs. See _[SWAPS](#swaps)_ below

### A pack's page

The panel shows what the pack is, where it comes from, its level, `GAME DATA` and its check

`GAME DATA` is `YES` when the pack holds a level from your ROM, as a Forge save of a game level does

A mode with options shows a bar for each one, under `PLAY`. Left and right change it. The game keeps your values for next time

During a game you host, the Esc menu's `Mod options` changes them. Everyone gets the change a moment later

| Bar | What it does |
| --- | --- |
| `CHOOSE` | Chooses the pack for `HOST GAME` and goes back. It says `CHOSEN` for the chosen pack. On the chosen pack it turns the pack off |
| `ADD` | Only on a mode alone. Adds the mode to the chosen pack, as an add-on, and goes back. It says `ADDED`, and the mode's row on `MODS` says `ADDED` too. `ADD` again takes it away. Up to 3 add-ons play with the chosen pack. See _[Several mods at once](#several-mods-at-once)_ |
| `PLAY` | Plays the pack alone, in its level. A mode alone asks for the level first, unless it's made for one level |
| `EDIT` | Opens the pack in the level editor. Gray for a level the editor can't open, and for a mode alone |
| `CHECK` | Runs the checks a host runs before it offers the pack |
| `DELETE` | Asks `DELETE?`. `YES` removes the pack's folder |

`CHECK` then says `OK`, or the check that failed: `FILES`, `SCRIPT`, `LEVEL FILE`, `OBJECTS`, `SPRITES`, `MODELS` or `ROM`. The log says why. After a failed check, `CHOOSE` and `PLAY` are gray.

You can only delete your own packs: downloads and Forge saves. `DELETE` is gray for the packs that came with the game.

### Several mods at once

A game can run the chosen pack and up to 3 add-ons: modes alone, such as `FLOOD`. Each mode's script runs on its own,
in a fixed order: the chosen pack's first, then the add-ons in the order you added them

`HOST GAME`'s `PACK` bar shows the chosen pack and the number of add-ons, such as `GARIB ISLAND +2`

Some packs can't play together, such as two modes that start in other levels. `ADD` then shows why, and the mode
isn't added

A player who joins downloads only the packs they lack, after one question

Deleting the chosen pack sets the choice to `NONE`

## SWAPS

`SWAPS` lists the swap packs in `swaps` in your own folder, each `ON` or `OFF`. See _[Swap packs](Swap-packs.md)_

- A new pack is `ON`, at the end of the list
- A pack without a good `swap.txt` is gray
- The panel shows the highlighted pack: its description, `AUTHOR`, `VERSION`, and the `PICTURES`, `SOUNDS` and `MODELS` in use. A file that can't be used shows why, under them
- A on a pack opens its page

SWAPS reads the packs again each time it opens

### A swap pack's page

| Bar | What it does |
| --- | --- |
| `USE` | `ON` or `OFF`. The change shows at once |
| `MOVE UP` | One place up the list. Gray at the top |
| `MOVE DOWN` | One place down the list. Gray at the bottom |

A texture, sound or model that two packs replace comes from the pack higher on the list

The game keeps the list in `swaps.txt` in your own folder

---

_[← Getting started](Getting-started.md)_ · _[Contents](README.md)_ · _[Settings →](Settings.md)_
