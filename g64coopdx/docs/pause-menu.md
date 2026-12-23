# The pause menu

This page holds the audit of every pause menu in g64coopdx, the framework that all of the session's pause menus now
share, and the decisions the owner may want to change.

## The pause menus there are

A pause menu is what Start opens during a level. The program has two kinds.

| Kind | Where | Drawn and driven by |
| --- | --- | --- |
| The session's pause menu | Every game the session runs: online games (host and joiner), a game alone (`--start-alone`, a pack's SOLO), the level editor and its canvas, Singleplayer's PRACTICE (LEVEL SELECT, CHEATS, LOAD PACK), MODS's PLAY, every pack and game mode (Flood, Clones, Glod, Non-stop, Chaos, Basketball, Hide and Seek, Prop Hunt, Tag, Hot Potato, Hunter and the others), VR | `src/client/netplay.c`, with its rows in `src/client/pausemenu.c` |
| The game's own pause menu | Solo (NEW GAME, CONTINUE), STUDIO, an Archipelago run | The game's code (`UpdatePause` in weemitt's game.c), as on the console |

Both kinds have the Esc menu beside them. The session's pause menu has a copy of its rows in the Esc menu's
**Online game** menu (**Game** in Singleplayer's sessions). Solo has its own **Game** menu there.

### Groups

The session's menu never looked at which pack runs. So every pack and game mode has the same rows as a plain online
game. The rows differ only by these facts:

| Group | What is different | Checked in |
| --- | --- | --- |
| A. Online, joiner | The base rows. **Level select** is gray until the host turns on Cheats for everyone | tests/rom/cheats_window.py |
| B. Online, host with players | Exit's list adds **Back to the lobby** | tests/rom/lobby_window.py |
| Every session but the level editor (A to G) | **Custom**: the host changes the custom options, a joiner sees them | round `custom`, `rows` |
| C. A game alone (`--start-alone`, SOLO) | As A, with Level select usable. Doesn't stop the game | `host-*` pictures, round `rows` |
| D. Level editor | **Invite**; no **Back to the hub**; Level select gray in edit mode | `editor-*` pictures, round `rows` |
| E. Canvas | As D, without **Level select** | `canvas-main` picture, round `rows` |
| F. Singleplayer's PRACTICE and MODS's PLAY | **Practice**, in PRACTICE's games only; the game stops while the menu is open; the Esc bar keeps Settings | `single-*` pictures, rounds `rows` and `stopped` |
| G. Packs and game modes | As A to C. Each mode's own HUD is in the picture with the pane | `glod-*`, `tag-main`, `options-*`, `basketball-main`, `nonstop-main`, `chaos-main` pictures, round `rows` |
| H. VR | Always drawn in the GLOVER style, on the head-locked panel | `vr-main` picture |
| I. The styles | Same rows, other look; DELUXE adds **Synergy Center** | `modern-main`, `pixel-main` pictures, rounds `styles` and `rows` |
| J. The game's own menu | CONTINUE, CHECKPOINT, QUIT GAME, in capitals; no Settings; R or Z opens the cheat list with PAUSE CHEAT LIST | `solo-main` picture |

The rounds are those of tests/rom/pause_window.py. The pictures are not in the repository.

## What the audit found

Ranked by how much each one hurts players. "Fixed" means the framework below fixes it.

| # | Group | Finding | Now |
| --- | --- | --- | --- |
| 1 | G (Glod) | Glod's HUD is drawn over the pane. On the racer page its stats panel covers the lower rows (Menu, Exit), and its racer name sits under the PAUSE title | Fixed: Glod's HUD waits while the pane shows, as the name tags already did. The texts over the balls (Hot Potato's timer) wait too |
| 2 | G (Hide and Seek, Prop Hunt, Tag, Hot Potato) | **Checkpoint** takes a hider, or the player who is it, away from the others in one press. It breaks the mode | Fixed: a script hides it with `game.pause_row`, and the game refuses the choice too. These four packs hide it |
| 3 | F | A click in Practice's list chose a row of the main list, not of Practice's. The next A then acted on Practice's old row | Fixed: the mouse moves the choice of the list that shows, whichever it is. Since milestone 11 the row Practice opens the practice menu, which has no mouse. Round `stopped` resets the level from its Warp page |
| 4 | B, C, G | A host's pack options were only in the Esc menu's **Mod options** window. A controller reached it through **Menu** and the bar. The VR headset doesn't show that window | Fixed: **Mod options** in the pause menu for the host of a pack with options, a list with values as in Settings |
| 5 | all | Start closed the menu from every list but the question before Leave, where it went back to Exit's list | Fixed: Start closes the menu from every list. B goes one list back |
| 6 | all, J | The words differ from the game's own menu: **Resume** against CONTINUE. **Leave the online game** in a game alone, a SOLO pack or MODS's PLAY, where nothing is online; **Leave** in the level editor and Singleplayer | Fixed: **Continue**, and **Leave** everywhere |
| 7 | Esc menu | The Esc menu's copy of the rows found Resume, Leave and Back to the lobby by their places ("item 0", "the last item"). A new row in the wrong place would have broken it | Fixed: it asks each row what it is |
| 8 | all | Each of the seven lists (main, Exit, Checkpoint, Level select, Settings, Deluxe, the question) had its own copy of the keys, with small differences | Fixed: one set of rules for every list (below). Practice's own list is gone: the row opens the practice menu |
| 9 | D | With seven rows, the PAUSE title sits on the level's HUD at the top | Not changed. Eight rows scroll |
| 10 | A | A joiner always sees **Level select**, gray. It can't be picked | Not changed: the rows keep their places, and the gray row says the host can allow it |
| 11 | C, G | A game alone doesn't stop while the menu is open; Singleplayer's sessions do. Both are one player | Not changed: a game alone has a socket, and others may join |
| 12 | all | **Exit**'s list opens at **Back to the hub**, which doesn't ask. Two presses of A leave the level | Not changed: going back to the hub loses only the level's progress, and the player can come back |
| 13 | G (Garib Race, Flood, Clones) | **Back to the hub** leaves a level whose exits the script holds shut | Not changed in the packs. A script may now hide it with `game.pause_row("hub", false)` |
| 14 | J | Solo, STUDIO and Archipelago have the game's own menu: other words, other look, no Settings, no styles | Not changed: see the decisions |
| 15 | A to G online | The menu doesn't stop an online game: the glove waits, and an enemy can still hurt it | Not changed: the others play on. The guide says so in a heading |

What was fine: the fade and its timing, the gray rows, the scrolling lists and their marks, the cursor that starts
where the player is (their level, their checkpoint, **No** in a question), and the menu's state outside the game's
memory. Opening the menu online changes nothing in the game: a choice goes through the player's input or a session
event, as before.

## The framework

`src/client/pausemenu.h` and `pausemenu.c` hold the menu's rows and the rules of its lists. They are plain C, without
the game, and `tests/net/pausemenu_test.c` tests them (`make test`).

### One table of rows

Each row has a label and a list (the main list or Exit's). The enum's order is the menu's order:

    Continue, Checkpoint, Level select, Practice, Settings, Mod options, Custom, Menu, Invite, Synergy Center, Exit
    Exit's list: Back, Back to the hub, Back to the lobby, Leave

A row shows when the game's facts allow it (`g64_pause_facts`: the level editor, the canvas, practice, the host, the
lobby, the options, the Deluxe style, the rows a script hid). `row_shows` in pausemenu.c is the one place with every
mode's difference. `g64_pause_gray` says which rows are gray. `g64_pause_all` gives the Esc menu's copy, in the same
order.

To add a row for a new mode: add it to the enum and the table where it belongs in the order, add its test to
`row_shows`, and do what it does in netplay.c (`kind_pick`, or a list of its own). The Esc menu and the tests then
have it.

### One set of keys for every list

`g64_pause_step` takes one frame's presses and a list's rules (how many rows, whether row 0 is Back, the gray rows,
and what left and right do). Every list follows it:

| Key | What it does |
| --- | --- |
| Up, down | Choose a row, round the ends, past the gray rows |
| Left, right | Change the row's value (Settings, Mod options, Custom, Deluxe), or go a page (Level select, Checkpoint). Nothing in the other lists |
| A | Pick the row. On **Back**, go back |
| B | One list back. On the main list, close the menu |
| Start | Close the menu |

The mouse follows the same rules: a click chooses and picks, a click on a value's halves is left or right, the right
button is B and the wheel is up and down.

### Scripts

A pack's script hides **Checkpoint** or **Back to the hub** with `game.pause_row(name, on)` (docs/scripts.md). The
choice is game state, in the hash, so every machine's menu hides the same row. The game refuses the hidden choice
from any player's input (`G64PlayerActionAt`), and the client sends none. Other rows can't be hidden: Level select is
the host's to allow, and Leave must always be there.

A script can't add rows yet. A row of a script would need its label in the game's state and its choice in the
player's input (a third action beside Checkpoint and Back to the hub). It fits the table: one row kind whose label
comes from the game.

### Practice

**Practice** is a row of the table, shown in the games started from Singleplayer's PRACTICE (`netplay_practice`). A pack's PLAY and CUSTOM's PLAY have no practice tools. It closes the pause menu and
opens the practice menu (the four C buttons' menu, `practice_open` in netplay.c). It has no list of its own.

## Decisions the owner may want to change

- **The game's own pause menu stays in solo, STUDIO and Archipelago.** It is the game's logic: it stops the game,
  lowers the music and lets the player pick a checkpoint hoop. Solo plays as the console does, and STUDIO's timeline
  replays the game's own input. Moving these to the session's menu would change the game's logic and its baseline
  (`make regress`). The session's menu took the game's word **Continue** instead.
- **Resume is now Continue**, the game's own word.
- **Leave the online game is now Leave**, everywhere.
- **Start closes the menu from the question** before Leave and Back to the lobby. B still goes back.
- **Mod options is in the pause menu** for the host of a pack with options, after Settings. The Esc menu keeps its
  window.
- **Custom is in the pause menu** in every session but the level editor, also in Singleplayer's sessions, after Mod
  options. Its list has the CUSTOM page's options and **ADVANCED**, which shows the rest. The host changes a value
  with left and right; a joiner sees the values and can't change them. The Esc menu has a **Custom** window with the
  same, as sliders for the host.
- **Hide and Seek, Prop Hunt, Tag and Hot Potato hide Checkpoint** for the whole game. Glod, Garib Race, Flood,
  Clones and the others keep it. No pack hides Back to the hub.
- **A joiner keeps the gray Level select.** Hiding it would move the rows below it.
- **Glod's HUD and the texts over the balls wait** while the pane shows. The basketball scorebug and the board of
  Hide and Seek stay: they sit at the picture's edges.

## New and changed words

| Before | Now | Where |
| --- | --- | --- |
| Resume | Continue | The main list |
| Leave the online game | Leave | Exit's list, the Esc menu |
| (none) | Mod options | The main list, for the host of a pack with options. The Esc menu already had it |
| (none) | Custom | The main list, in every session but the level editor; the Esc menu's **Online game** menu and its window. Its list's own rows: **ADVANCED**, **Back**, and the options' labels and values from g64customdef.h |

The labels and values in Mod options' list are the pack's own, from its script.
