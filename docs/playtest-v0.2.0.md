# Playtest of v0.2.0

This build adds stage 2 of the Glover Forge. You can add objects from a palette, copy, delete and lock them, and
save the level as a pack. Everything from v0.1.0 still works.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.2.0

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

## Which level to build on

- **To play with a friend, build on the sample pack.** On **HOST GAME**, choose `GARIB ISLAND` on the **PACK** bar
  and press **START**. In the hub, go through the portal to Atlantis. In its way room, take the door to Atlantis 1.
- A level of the game itself can be edited and saved too, but its saved pack holds game data. It plays only on your
  machine. Its name on the **PACK** bar is orange, and **START** is gray: play it with **SOLO**.

## New controls

Stage 1's controls are the same, except one: the pad's left stick click no longer saves.

| Action | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Open or close the palette | Click the right stick; B closes | F, or **Add**; Esc closes |
| The palette's kind | D-pad left, right | Left, Right, or click the kind's picture |
| The palette's row | D-pad up, down | Up, Down |
| Add the chosen thing | A | Enter, or click the row |
| Copy the picked object | Y, with the palette open | C, or **Copy** |
| Delete the picked object | X, with the palette open | Delete, or **Delete** |
| Lock or unlock the picked object | Click the left stick, with the palette closed | L, or **Lock** |
| Save the level as a pack | Hold LB and RB for one second, with the palette open | Ctrl+S, or **Save** |

What you see:

- The platform list starts with the level's own platforms. A line ends them. Small blocks at a row's right show the
  model's size.
- A dim row with a red dot can't be added now.
- A red cross beside a button means it was refused.
- A yellow padlock means the object is locked.
- After a save, a green check shows. An orange sheet with an arrow beside **Save** means a pack with that name exists
  already, and the save writes over it.

## What to try

1. Host the sample pack together and go into its level. One edits, the other plays.
2. Add a platform, an enemy, a garib and a pick-up. The player stands on the platform and takes the garib.
3. Copy a platform a few times and build a small jump course. The player jumps it.
4. Delete an object, then undo and redo the delete.
5. Lock an object. The other player tries to move and delete it. Then unlock it.
6. Both edit. Each one undoes their own steps. An undo of an object the other changed since is refused.
7. Keep adding until an add is refused.
8. Type a name in the **Name** field and save. Leave, then host the saved pack from the **PACK** bar and play it.
9. Open the saved level in Glovebox: **Import XML**, then the pack's `level.lev`. The packs are in
   `%APPDATA%\g64coopdx\Glover\packs`.
10. Watch the window's title. It must stay at 0 desyncs the whole time.

## Not in this build yet

- An added enemy rests in place. A copy doesn't keep the original's path or script.
- A new platform can sit half in the ground. Raise it with Space or RT.
- Locks aren't saved with the level.
- Bosses, their helpers, the hub's chicken and the evil glove can't be added, copied or deleted. Neither can exits
  and platforms that a puzzle names.
- The game's opening and closing scenes can't be edited, and a few short levels end before edit mode can start.
- Glovebox can't yet export a pack with a turned platform.
- Objects from other worlds' banks come in stage 4.
- The Windows program has not run on Windows before this playtest.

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
