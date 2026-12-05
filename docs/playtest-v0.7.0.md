# Playtest of v0.7.0

This build changes the look of the menu. The bars have a black outline, and their text does too. A value on a bar,
such as the level on HOST GAME, is in plain yellow without the outline. The screen shows at most 5 bars, with more
space between them. A page with more bars scrolls. Everything from v0.6.0 still works. The guide for v0.6.0
(playtest-v0.6.0.md) describes the game modes, the mouse and the back sides.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.7.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release. v0.6.0 can't join v0.7.0.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## What to try

1. Look at each page of the menu. Is all the text easy to read, on every level behind it?
2. On the first page, go down to EXIT. The bars should scroll.
3. Scroll long pages with the mouse wheel: SETTINGS, EDIT LEVEL, HOST GAME, MODS.
4. Click a bar after scrolling. The bar you click should be the one that opens.
5. Check the gray bars, such as CONTINUE with no save file. They should read as gray.
6. Everything from the v0.6.0 guide still applies. Watch the window's title: it must stay at 0 desyncs.

## Not in this build yet

- The clones' fingers and legs keep a light-blue color.
- The modes' speed, delays and lives are not tuned by play yet.
- EDIT LEVEL can't open the Wayroom.
- A pack folder that holds a subfolder can't be deleted from MODS.
- LEVEL SELECT starts at the level's start. You can't pick a checkpoint.
- The canvas's doors stay shut. It has no exit.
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
