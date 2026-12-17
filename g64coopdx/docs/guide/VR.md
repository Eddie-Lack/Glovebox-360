# VR

_Back to the [guide](README.md)_

Play in a headset, in first person, from the glove's eyes

The head turns your view. The other players see nothing of it: only your sticks and buttons reach the game

### VR is new, and untested on a real Quest 3!

It was built and tested with a simulated headset. No one has played it in a real headset yet.

If you try it, send the log. See _[Send the log](#send-the-log)_ below.

## What you need

- Windows, and a Quest 3 (or another headset with OpenXR)
- Meta Quest Link (a cable) or Air Link (Wi-Fi), or SteamVR
- `openxr_loader.dll` next to `g64coopdx.exe`. It's in the Windows download

## Start it

1. Install the Meta Quest Link app on the PC
2. In its settings, make Meta Quest Link the active OpenXR runtime
3. Put the headset on and start Link or Air Link. You see the Link home
4. Start g64coopdx
5. `SETTINGS`, `CAMERA`, `VR`: `YES`
6. Start a game: `SINGLEPLAYER`, `PRACTICE`, `LEVEL SELECT`, for example

The headset shows the level. The window shows both eyes side by side.

With SteamVR: connect the Quest to SteamVR (Steam Link, or Link with SteamVR started from it). In SteamVR's settings, make SteamVR the active OpenXR runtime. Then steps 4 to 6.

You can also start the game with `--vr` in place of step 5: `g64coopdx.exe --vr`

The start screen stays in the window. Take the headset off to use it, or use the window's pad and keyboard.

## Controls

| Touch | N64 |
| --- | --- |
| Left stick | Walk. Up walks where you look |
| Left grip held | The left stick is the d-pad |
| Right stick left or right | Turn |
| Right stick up or down | C-up, C-down |
| `A` | A |
| `B` | B |
| `X` | C-left |
| `Y` | C-right |
| Right trigger | Z |
| Left trigger | L |
| Right grip | R |
| Menu button | Start, when you let go |
| Menu button held 1 second | Recenter |

- Your pad and keyboard still work. Both can play at once
- The triggers and grips press past half way
- Down on the left stick walks back toward you. It doesn't turn you round
- On Index controllers: the left `A` and `B` are C-left and C-right, and the left stick's click is Start

## Comfort

- The view never rolls or tips with the glove. A cartwheel doesn't turn it
- The right stick turns 30 degrees at a time
- The eye's height follows the glove smoothly. A respawn moves it at once

### Recenter

Hold the menu button for 1 second. Where you look becomes ahead.

A short press is Start. Start only goes when you let go. Holding it never opens the pause menu.

## Settings

All three are under `SETTINGS`, `CAMERA`

| Bar | What it does |
| --- | --- |
| `VR` | `YES` starts VR in each game. `NO` (the default) doesn't |
| `VR TURN` | `SNAP` (the default) turns 30 degrees at a time. `SMOOTH` turns as long as you hold the stick |
| `VR SCALE` | How big the world feels. `HUMAN` (the default): you're a person. `SMALL`: you're a child. `TALL`: the world feels small |

## Send the log

The log says what the headset and the runtime did

It's `g64coopdx-host.log` in your folder, or `g64coopdx-join.log` when you joined a game:

- Windows: `%APPDATA%\g64coopdx\Glover`
- Paste that into the Explorer's address bar to open it

Or start the game with `--vr --log vr.log`. The log is then `vr.log` next to `g64coopdx.exe`.

Open an issue on the _[issues page](https://github.com/Eddie-Lack/Glovebox-360/issues)_. Add the log, and write down:

- The headset, and Link, Air Link or SteamVR
- What you saw in the headset
- Whether the controls did what this page says

The log holds no game data. It's safe to send.

## Known gaps

- The Esc menu, the Cheats window and the level editor's panel only show in the window
- The pause menu, its `Settings` and the chat show on a flat panel in front of you
- `KEYBOARD`, `CONTROLLER` and `NAME` in the pause menu's `Settings` open a window that only shows in the window
- The controllers don't buzz
- Solo (`NEW GAME`, `CONTINUE`) stays flat. VR works in `LEVEL SELECT`, `CHEATS`, `LOAD PACK` and online games

---

_[← Making packs](Making-packs.md)_ · _[Contents](README.md)_ · _[Problems and reports →](Problems-and-reports.md)_
