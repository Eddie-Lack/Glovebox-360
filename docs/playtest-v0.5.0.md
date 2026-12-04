# Playtest of v0.5.0

This build adds a page for each level pack on MODS. You can check a pack and delete the packs you own. Everything
from v0.4.0 still works. The guide for v0.4.0 (playtest-v0.4.0.md) describes the menu, singleplayer and the level
editor.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.5.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release. v0.4.0 can't join v0.5.0.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## A pack's page

On **MODS**, press a pack. Its page opens. The panel shows where the pack comes from (**FOLDER**, **DOWNLOADED** or
**SAVED**), its level, whether it holds game data, and its check.

| Bar | What it does |
| --- | --- |
| CHOOSE | Chooses the pack for HOST GAME |
| PLAY | Plays the pack alone |
| EDIT | Opens the pack in the level editor. Gray when the editor can't open its level |
| CHECK | Runs the checks a host runs before it offers the pack. Shows OK, or the check that failed with the reason in red |
| DELETE | Asks DELETE? with YES and NO. Gray for packs that came with the program, such as the sample pack |

Only downloads and the levels you saved with the Forge can be deleted. Deleting the chosen pack sets the choice to
NONE. **A deleted pack is gone.** Copy its folder from `%APPDATA%\g64coopdx\Glover\packs` first if you want to keep it.

## What to try

1. Open the sample pack's page. Press CHECK. It should say OK. DELETE should be gray.
2. Save a level in the level editor. Go to MODS without restarting. The save should be in the list.
3. Open the save's page. Try PLAY and EDIT.
4. CHOOSE the save, then DELETE it. The choice should go back to NONE.
5. Join a friend's game with a pack, so the pack downloads. Delete the download on MODS.
6. Everything from the v0.4.0 guide still applies. Watch the window's title: it must stay at 0 desyncs.

## Not in this build yet

- A pack folder that holds a subfolder can't be deleted from MODS. Remove it by hand.
- A check's result is forgotten after a game.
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
