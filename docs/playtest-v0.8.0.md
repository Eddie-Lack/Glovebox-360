# Playtest of v0.8.0

This build adds two first-person modes and a map scaler. It also fixes Flood and Clones online: a friend who joined a
game with one of them left at once. v0.8.0 can't play online with v0.7.x. The guide for v0.7.1 (playtest-v0.7.1.md)
describes the rest.

- **First Person** and **First Person (Steady)** are packs, like Flood and Clones. The host picks one in **HOST GAME**,
  on the **PACK** bar.
- The map scaler is a chat command: `/scale X/Y/Z` changes the size of the level for everyone.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.8.0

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

## First Person

You see the level through your glove's eyes. Your own glove is hidden in your view. The others still see it.

- Up walks forward.
- Down turns you round once. Hold it and you walk on the other way.
- Left and right turn you. With up held, you run in an arc.
- C-left, C-right and the mouse turn you too.
- C-up shows the game's own camera.

In **First Person**, the view turns with the glove: a cartwheel turns it head over heels. In **First Person (Steady)**,
the view stays level and looks the way you travel. Cartwheels, L-mashing and short knock-backs don't turn it.

## Map scaler

Open the chat with Y, type the command and press Enter. Every player's level starts again at the new scale.

| Command | What it does |
| --- | --- |
| `/scale 2/1/2` | The level at twice its width and length, at the same height |
| `/scale 1.5` | The same factor on every axis |
| `/scale r` | The level at its own size again |

- Each factor is from 0.25 to 3.
- The host may always scale. The others may scale when the host turns on **Cheats for everyone**.
- Glover keeps his size and speed. So do the enemies.

## What to try

1. Host with **First Person**. Walk, cartwheel and L-mash. Say whether the controls feel right.
2. Do the same with **First Person (Steady)**. The view must not flip in a cartwheel or while you L-mash.
3. With a friend, check that each of you sees the other's glove.
4. Host with Flood or Clones and have a friend join. The friend must stay in the game.
5. In a game, type `/scale 2/1/2`, play a bit, then `/scale r`. Try `/scale 0.5` and `/scale 3` in other levels.
6. With the scale on, go to another level. It should start at the same scale.
7. Watch the window's title: it must stay at 0 desyncs.

## Not in this build yet

- Bosses, the intro and some places the game's code sets keep their place when you scale.
- A scale that differs between X and Z is exact only for objects that are turned about the up axis.
- Enemies see you from as far as before, and moving platforms keep their speed.
- In **First Person**, the view can dip into the ground in a cartwheel.
- In **First Person**, your glove takes a small step when you turn it while it stands.
- The clones' fingers and legs keep a light-blue color.
- EDIT LEVEL can't open the Wayroom.
- A pack folder that holds a subfolder can't be deleted from MODS.
- LEVEL SELECT starts at the level's start. You can't pick a checkpoint.
- The canvas's doors stay shut. It has no exit.

## Report a problem

Write down:

- What you did, and what happened.
- The page or level, the pack or scale, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

For an online game, send the log too. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. Say roughly when the problem happened. Solo writes no log.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
