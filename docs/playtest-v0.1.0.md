# Playtest of v0.1.0

This is the first playtest of the Glover Forge online. Two players play Glover together. Each one can switch to edit
mode at any time and move things in the level. The game goes on for everyone.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.1.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The start screen opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## Host and join with a room code

This is the easy way. Nobody needs to open a port.

1. The host opens **HOST GAME**, sets **PLAYERS** to 2 and presses **START**.
2. The screen shows a room code, such as `F3J7WZ`. The host presses **COPY CODE** and sends it to the friend.
3. The friend opens **JOIN GAME**, types the code on the **CODE** bar (Ctrl+V pastes it) and presses **JOIN**.
4. The game starts when both are in.

If the friend sees "the host has another version", you have different downloads. Both must use the same zip.

If the program says "no answer from the relay", a firewall blocks UDP. Allow the program through the firewall, or try
the direct way below.

## Host and join directly

Use this only if the room code does not work. On the same home network, nothing else is needed. Over the internet,
the host forwards UDP port 27064 on their router. Open a command prompt
in the folder:

```
g64coopdx.exe --rom glover.z64 --host 27064 --players 2
g64coopdx.exe --rom glover.z64 --join HOST-ADDRESS:27064
```

The first line is for the host. The second is for the friend, with the host's internet address in place of
`HOST-ADDRESS`.

## Before you edit

You start in the hub. The hub has almost nothing that can be moved. Go through a portal into a level first, both of
you into the same level. Pick one with platforms, enemies and garibs.

## Switching

| | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Switch between playing and editing | Back (View) | Tab |

The Esc menu also has **Online game**, **Forge**.

When you switch to editing, your glove and ball leave the level. The picture gets an orange frame. When you switch
back, your glove comes back on the floor under your camera.

Sometimes edit mode waits: while your glove dies or is held, during a cutscene, and at a level's start. The frame is
gray and the panel shows an hourglass. It starts by itself. Press the button again to stop waiting.

## Forge controls

| Action | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Fly | Left stick | W, A, S, D |
| Fly down, up | LB, RB, or LT, RT | Left Shift, Space |
| Look around, or orbit the picked object | Right stick | Hold the right button and move the mouse |
| Fly speed | Click the left stick | Wheel, with nothing picked |
| Pick an object | A: the object at the cross in the middle | Left click on it |
| Drop it | B | Right click without moving the mouse, or left click on nothing |
| Move it level with the ground | Left stick | W, A, S, D, or hold the left button and drag |
| Move it down, up | LT, RT | Left Shift, Space |
| Turn it left, right | LB, RB | Q, E |
| Snap: Off, 15, 45, 90 degrees | X | G, or **Snap** in the panel |
| Reset its turn | Y | R, or **Reset** in the panel |
| Orbit nearer, farther | D-pad left, right | Wheel, with an object picked |
| Undo, redo | D-pad down, up | Ctrl+Z, Ctrl+Y; or **Undo**, **Redo** in the panel |
| Type exact numbers | | Click **X**, **Y**, **Z** or **Yaw** in the panel, type, press Enter |

What you see:

- A colored dot marks each object you can pick: brown for a platform, red for an enemy, yellow for a garib, blue for
  a pick-up. A gray square marks one that can't move.
- A white ring marks what you aim at. A yellow ring marks the picked object.
- A red ring and a padlock mean the object can't move.
- The panel shows the picked object's place (X, Y, Z) and its turn (Yaw) in degrees.

## What to try

1. Both of you go into the same level. One switches to editing, the other keeps playing.
2. The editor moves a platform. The player jumps on it where it now is.
3. The editor moves a platform while the player stands on it.
4. Turn a platform with each snap: Off, 15, 45 and 90 degrees. Then reset it.
5. Move an enemy and a garib. The player takes the garib in its new place.
6. Both switch to editing and move different objects at the same time.
7. Undo and redo a few moves. Then one of you moves an object, and the other tries to undo their own earlier move of
   it. That undo must be refused: a red cross and a beating red ring.
8. Type exact numbers in the panel.
9. Switch back to playing from odd places: high up, under the floor, over water.
10. Try both the pad and the keyboard and mouse.
11. Watch the window's title. It shows desyncs. It must stay at 0 desyncs the whole time.

## Not in this build yet

- Adding a copy of an object, and deleting an object.
- Saving your changes. They last until the level ends.
- Seeing where the other player's edit camera is. An editing player is simply gone from the level.
- Moving the level's ground, water, and platforms that swing, push, shrink, crumble or are tied to others.
- Turning anything other than platforms and enemies, or turning about any axis but the vertical one.
- The game's HUD stays on screen in edit mode.
- The orbit camera can go through floors.
- When you are alone in a level and edit, enemies have nobody to chase.
- An enemy on a set route may walk back toward it after a move.
- This build has never run on Windows before tonight.

## Report a problem

Write down:

- What you did, and what happened.
- The level, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

Then send the log. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. A new game adds to the end of the log. Say roughly when the problem happened.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
