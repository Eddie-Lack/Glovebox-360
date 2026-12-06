# Getting started

_Back to the [guide](README.md)_

## What you need

- Windows
- Your own Glover (USA) ROM
- A gamepad, or a keyboard and mouse
- For the level editor: a gamepad with two sticks, or a keyboard and mouse

Every player in a game needs the same ROM. The host refuses a different one.

## Set it up

1. Get the game from the _[releases page](https://github.com/Eddie-Lack/Glovebox-360/releases)_
2. Unzip it into a new folder. Keep all its files together
3. Copy your ROM into that folder and name it `glover.z64`
4. Double-click `g64coopdx.exe`

The start screen opens. See _[The menu](The-menu.md)_.

`g64coopdx.exe`, `g64coopdx-sound.dll` and `SDL2.dll` stay together. Without `g64coopdx-sound.dll` the game plays without sound.

### Windows asks whether to allow the program on networks?

Allow it. Online play needs it.

## On Linux

Take the `.tar.gz` download and unpack it

Put your ROM next to `g64coopdx` as `glover.z64`, and run `./g64coopdx`

`g64coopdx-sound.so` stays next to it

## What's in the folder

| File | What it is |
| --- | --- |
| `g64coopdx.exe` | The game |
| `g64pack.exe` | The tool that makes level packs, see _[Making packs](Making-packs.md)_ |
| `packs` | The packs that come with the game: Garib Island and the _[game modes](Game-modes.md)_ |

## Your own folder

The game keeps your settings, your solo save, your logs and your downloaded and saved packs in its own folder:

- Windows: `%APPDATA%\g64coopdx\Glover`
- Linux: `~/.local/share/g64coopdx/Glover`

Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open it

The first time it starts, it copies the settings of weemitt (the PC port it builds on), if you have any. Your keys and picture settings carry over.

## Your first game

- To play alone, open `SINGLEPLAYER`, then `NEW GAME`. See _[Singleplayer](Singleplayer.md)_
- To play with friends, open `MULTIPLAYER`. See _[Hosting and joining](Hosting-and-joining.md)_
- To build a level, open `LEVEL EDITOR`. See _[The level editor](The-level-editor.md)_

---

_[← Contents](README.md)_ · _[The menu →](The-menu.md)_
