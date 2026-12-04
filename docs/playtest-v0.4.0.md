# Playtest of v0.4.0

This build has a new main menu, in the style of Halo: Reach's menus, with every mode in one program. A level of the
game plays behind each page. A game now goes back to the menu when you leave it. Edit mode is now only in the level
editor. Singleplayer has level select and cheats. Everything from v0.3.0 still works, except that a game of
MULTIPLAYER has no edit mode.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.4.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release. v0.3.0 can't join v0.4.0.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## The menu

Up and Down choose a bar. Enter or A presses it. Esc or B goes back.

| Page | Bars |
| --- | --- |
| First page | SINGLEPLAYER, MULTIPLAYER, LEVEL EDITOR, SETTINGS, MODS, EXIT |
| SINGLEPLAYER | CONTINUE, NEW GAME, LEVEL SELECT, CHEATS, LOAD PACK |
| MULTIPLAYER | HOST GAME, JOIN GAME |
| LEVEL EDITOR | CANVAS, EDIT LEVEL, EDIT PACK, MY LEVELS |
| SETTINGS | PLAYER, CAMERA, ONLINE, CONTROLS, PICTURE, SOUND |
| MODS | NONE and each level pack. The pack you choose is the one HOST GAME offers |

To leave a game, use the pause menu's **Leave**, or **Game**, **Leave** in the Esc menu. You come back to the menu.

## Singleplayer

- **CONTINUE** goes on with the save file you played last. **NEW GAME** opens the game's file select.
- **LEVEL SELECT**: pick a save file, then a level. You play alone, with the online game's rules: a death takes no
  life, and an exit has no end screen.
- **CHEATS**: the same, with the Cheats window open.
- **LOAD PACK**: plays a level pack alone.

LEVEL SELECT and CHEATS write back the levels you finish and the levels where you take every garib. Nothing else in
the file changes. The first write keeps the old file as `eeprom-solo.bin.bak`, in `%APPDATA%\g64coopdx\Glover`.
CHOSIS is never written.

## The level editor

Each bar starts a game with just you, in edit mode.

- **CANVAS**: Space boss 1's arena without the boss. Its song is picked at random from the other levels' songs.
- **EDIT LEVEL**: a level of the game.
- **EDIT PACK**: a level pack.
- **MY LEVELS**: a level you saved with the Forge.

To edit with a friend, open the pause menu and press **Invite**. The room code shows in the chat. The friend joins
with **MULTIPLAYER**, **JOIN GAME** and the code.

A level saved from the canvas or from a level of the game holds game data. It stays on your PC, and a friend can't
download it.

## Host and join with a room code

1. The host opens **MULTIPLAYER**, **HOST GAME**, sets **PLAYERS** to 2 and presses **START**.
2. The host presses **COPY CODE** and sends the code to the friend.
3. The friend opens **MULTIPLAYER**, **JOIN GAME**, types the code on the **CODE** bar (Ctrl+V pastes it) and presses
   **JOIN**.

If the program says "no answer from the relay", a firewall blocks UDP. Allow the program through the firewall.

## What to try

1. Look at each page. The level behind it should move slowly.
2. Start a game from each bar, leave it, and start another. Do this many times, in a mixed order.
3. LEVEL SELECT: finish a level on one of your files. Then open the file with NEW GAME and check that the level is
   done.
4. CHEATS: use a few cheats, then leave.
5. CANVAS: build something. Invite a friend and build together. Save it, then open it from MY LEVELS.
6. EDIT LEVEL: edit a level of the game, alone and with a friend.
7. Host a game of MULTIPLAYER. Tab and the Esc menu's Forge item should do nothing.
8. Open the pause menu in edit mode. It should open every time.
9. Watch the window's title. It must stay at 0 desyncs the whole time.

## Not in this build yet

- MODS can't delete or check packs.
- LEVEL SELECT starts at the level's start. You can't pick a checkpoint.
- The canvas's doors stay shut. It has no exit.
- JOIN GAME's bar cuts a long room title short.
- In some boss levels a spell can take hold of one glove and not the other.
- The Windows program has not run on Windows before this playtest.

## Report a problem

Write down:

- What you did, and what happened.
- The page or level, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

Then send the log. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. Say roughly when the problem happened.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
