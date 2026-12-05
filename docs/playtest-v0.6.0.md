# Playtest of v0.6.0

This build adds two game modes, Flood and Clones. The mouse now works on the menu, and the wheel zooms the camera.
In the level editor's edit mode, faces that are only visible from one side show from behind too. Everything from
v0.5.0 still works. The guides for v0.4.0 and v0.5.0 (playtest-v0.4.0.md, playtest-v0.5.0.md) describe the menu,
singleplayer, the level editor and MODS.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.6.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release. v0.5.0 can't join v0.6.0.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## Game modes

The two modes are packs on **MODS**: **Clones** and **Flood**. They play in the game's own levels. Their page shows
**ALL LEVELS** as the level, and **EDIT** is gray.

- To play alone: set the level on **MULTIPLAYER**, **HOST GAME**, **LEVEL**, then press **PLAY** on the mode's page.
- To play with a friend: **CHOOSE** the mode, then host as usual. The friend downloads it when they join.

### Flood

Water or lava rises from below. A glove under it dies. Race to the exit.

- It waits 10 seconds, then takes about 2 to 3 minutes to reach the exit.
- After a death you go back to your checkpoint, and the flood drops below it.
- All players in a level share one flood.
- Levels with water: Atlantis 1 and 2, Carnival 1, Pirates 2.
- Levels with lava: Prehistoric 3, Fear 2, Fear 3, Space 3.
- Other levels play as usual.

### Clones

Three dark-purple copies of your glove follow your path, 4, 7 and 10 seconds behind. A clone that touches you kills
you.

- Up to 6 of the level's garibs turn purple. Take them all: the clones go away and the exit opens.
- The exit stays shut until then.
- You have 3 lives in each level. With none left, you start the level again with 3 lives.
- Your clones touch only you. Anyone can take a purple garib.
- The worlds' three levels have clones. Hubs, bosses and bonus levels play as usual.

## Mouse and camera

- On the menu, the glove pointer follows the mouse. Point at a bar to choose it. Left click presses it. Right click
  goes back.
- On a bar with a value, click left or right of the text to change it.
- The wheel scrolls long lists, such as the open games on JOIN GAME.
- In a game, the wheel zooms the camera through the game's three distances. Each player has their own zoom.

## Back sides in the level editor

In edit mode, faces that the game draws from one side only also show from behind, see-through. Examples are doorway
barriers, walls and the floor's underside. The **Back sides** box in the Forge panel turns them off. Play mode never
shows them.

## What to try

1. Play Flood alone in Atlantis 1. Die in the water once, then reach the exit.
2. Play Flood with a friend in a lava level. Is the speed fair?
3. Play Clones alone in Carnival 1. Take all the purple garibs and leave by the exit.
4. In Clones, lose all 3 lives once.
5. Play Clones with a friend. Your clones should pass through your friend.
6. Use only the mouse on the menu: start a game, change a value, scroll a list.
7. Zoom with the wheel in a game, alone and online.
8. In the level editor, look at walls and barriers from behind. Turn **Back sides** off and on.
9. Watch the window's title. It must stay at 0 desyncs.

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
