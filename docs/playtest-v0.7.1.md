# Playtest of v0.7.1

This build fixes SINGLEPLAYER. Everything from v0.7.0 still works, and v0.7.0 and v0.7.1 can play together online.
The guides for v0.7.0 and v0.6.0 (playtest-v0.7.0.md, playtest-v0.6.0.md) describe the rest.

- NEW GAME now starts a new game. The game's file select opens with its NEW GAME already chosen. Pick an empty file
  and type the name.
- Solo plays the game's music and sound effects. The volumes in SETTINGS apply.
- Solo goes back to the menu when the game would show its own title menu. That happens when you press B on the file
  select's bars, or choose QUIT GAME in the game's pause menu. Your files are saved.
- The menu's music plays again after you quit a game from the game's pause menu.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.7.1

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## What to try

1. Go to SINGLEPLAYER and choose NEW GAME. The file select should open with NEW GAME chosen. Start a game in an empty
   file.
2. Listen. The file select and the levels should have their music and sound effects.
3. Change the volumes in SETTINGS, then start solo again. The game's sound should follow them.
4. On the file select, press B until you leave it. The first B takes the glove from the files to the bars. The next
   should take you back to the menu, with its music.
5. Start a game, open the game's pause menu and choose QUIT GAME. You should be back on the menu, with its music.
6. Choose CONTINUE. It should go on with the file you played last.
7. Play online as before. Watch the window's title: it must stay at 0 desyncs.

## Not in this build yet

- The clones' fingers and legs keep a light-blue color.
- The modes' speed, delays and lives are not tuned by play yet.
- EDIT LEVEL can't open the Wayroom.
- A pack folder that holds a subfolder can't be deleted from MODS.
- LEVEL SELECT starts at the level's start. You can't pick a checkpoint.
- The canvas's doors stay shut. It has no exit.

## Report a problem

Write down:

- What you did, and what happened.
- The page or level, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

For an online game, send the log too. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. Say roughly when the problem happened. Solo writes no log.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
