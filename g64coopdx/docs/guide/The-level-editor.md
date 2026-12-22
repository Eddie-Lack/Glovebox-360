# The level editor

_Back to the [guide](README.md)_

The Forge is an editor inside the running game. One button switches you between playing and editing.

The game goes on while you edit, for everyone

## Start it

`LEVEL EDITOR` on the first page starts a game on your computer alone, in edit mode

| Bar | What it opens |
| --- | --- |
| `CANVAS` | Space boss 1's arena without the boss, with a random song from the game's levels |
| `EDIT LEVEL` | A level of the game, from a list. The hubs are last |
| `EDIT PACK` | A level pack. A pack the editor can't open is gray, at the end. The panel shows the pack's level |
| `MY LEVELS` | A pack you saved with the Forge |

Only the level editor has edit mode. A game from `MULTIPLAYER` has none.

Space boss 2 isn't on `EDIT LEVEL`: it's a scene. The Wayroom isn't there either.

Go into a level to edit. The hub has almost nothing that can be moved.

The game's opening and closing scenes can't be edited

## Edit mode

- The picture has an orange frame
- Your camera flies
- Pick an object, and the camera comes near it and orbits it
- Your glove and ball leave the level while you edit. Nothing can touch them
- When you switch back, they come back on the floor below your camera, or above it if the camera is under the ground
- Over water or over nothing, they come back where you started editing
- The fog moves far away, and the game's tips and counts of health, lives and garibs don't show

### Edit mode waits?

While your glove is dying or held, during a scene, or before a level's opening has ended, the frame is gray with an hourglass

Edit mode begins by itself once the game allows it. Press the button again to stop waiting.

## The controls

Edit mode uses a two-stick pad, or the keyboard and mouse. Your `Controls` settings don't apply in it.

| Action | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Switch between playing and editing | Back (View) | `Tab` |
| Fly | Left stick | `W` `A` `S` `D` |
| Fly down, up | LB, RB, or LT, RT | `Left Shift`, `Space` |
| Look around, or orbit the picked object | Right stick | Hold the right button and move the mouse |
| Fly speed: 0.25, 0.5, 1, 2 or 4 times | Click the left stick | Wheel, with nothing picked |
| Pick an object | A: the object at the cross in the middle | Left click on it |
| Drop the picked object | B, or A with nothing at the cross | Right click without moving, or left click on nothing |
| Camera back behind your glove's place | B, with nothing picked | `H` |
| Move it along the ground | Left stick | `W` `A` `S` `D`, or drag with the left button |
| Move it down, up | LT, RT | `Left Shift`, `Space` |
| Turn it left, right | LB, RB, with the palette closed | `Q`, `E` |
| Its snap: Off, 15, 45, 90 degrees | X | `G`, or `Snap` |
| Reset its turn to 0 | Y | `R`, or `Reset` |
| Orbit nearer, farther | D-pad left, right | Wheel, with an object picked |
| Undo, redo | D-pad down, up, with the palette closed | `Ctrl`+`Z`, `Ctrl`+`Y` (or `Ctrl`+`Shift`+`Z`), or `Undo`, `Redo` |
| Open or close the palette | Click the right stick. B closes it | `F`, or `Add`. `Esc` closes it |
| The palette's kind | D-pad left, right | Left, Right, or click the kind's picture |
| The palette's row | D-pad up, down | Up, Down |
| Add the chosen thing | A | `Enter`, or click the row |
| Copy the picked object | Y, with the palette open | `C`, or `Copy` |
| Delete the picked object | X, with the palette open | The `Delete` key, or `Delete` |
| Lock or unlock it | Click the left stick, with the palette closed | `L`, or `Lock` |
| Save the level as a pack | Hold LB and RB for one second, with the palette open | `Ctrl`+`S`, or `Save` |
| Type exact numbers | | Click `X`, `Y`, `Z` or `Yaw` in the panel, type, press `Enter` |
| Your pause menu | Start | `Enter` |
| The menu | | `Esc`, with the palette closed |

The buttons in the right column are in the panel. With a pad, the panel shows the button for each row.

The panel shows the picked object's place and its turn in degrees

`Esc`, `Online game`, `Forge` switches too

## The marks

- A dot marks each object near you that you can pick: brown for a platform, red for an enemy, yellow for a garib, blue for a pick-up
- A gray square marks one that can't be moved
- A white ring marks the object you aim at
- A yellow ring marks the picked object, with a tick toward its front when it can turn
- A red ring and a padlock: it can't be moved
- A small red cross: your pick found nothing
- Objects too small to see, or very far away, can't be picked

## What you can move

You can pick platforms, enemies, garibs and pick-ups

- The level's ground and water can't be moved
- Nor can platforms tied to other platforms, or that swing, push, shrink or crumble
- Platforms and enemies can be turned. A platform that tilts or spins by itself can't
- A platform on a path moves with its whole path. An enemy moves with its home
- The snap belongs to the object. With a snap, each press turns one step. With it off, hold to turn, slowly then faster

## Adding things

The palette offers what the level's banks hold: platforms, enemies, the four kinds of garib, and pick-ups

- The platforms list starts with the level's own platforms. A line ends them, then other models follow
- Small blocks at a row's right show the model's size, one to four
- A dim row with a red dot can't be added now
- Bosses, their helpers, the hub's chicken and the evil glove can't be added, copied or deleted
- The palette stays open after an add
- An add goes where the cross meets the ground. A wall or a rock in the way stops it in front of the wall
- Two models with one name show as "NAME" and "NAME 2"
- A new object appears beside the picked one, or where the middle of your view meets the ground. It's picked at once
- A new platform stands still and is solid. A new enemy rests at its place
- A copy of a platform on a path stands still

An add is refused when it doesn't fit: the game's memory is full, the level has its 30 enemies or 128 pick-ups, the model has too many faces, or the level would get too big

A red cross shows for two seconds beside the button that was refused

## Delete, lock, undo

- A deleted object is gone for everyone. Your undo brings it back
- A platform that a puzzle needs, an exit, or an object that can't be moved can't be deleted
- A locked object has a padlock. Nobody moves, turns or deletes it until someone unlocks it. Anyone can lock and unlock
- Undo and redo are your own: your moves, turns, adds and deletes, up to 64. A lock isn't a step
- Press undo as often as you like, or hold `Ctrl`+`Z`: each press waits for the one before
- If another player changed the object since, your undo is refused and the step is gone. A red ring beats round the object
- An undo on a locked object is refused, and the step stays. Undo it once it's unlocked

## Back sides

Many surfaces show from one side only. From behind, many walls vanish.

`Back sides` in the panel draws their backs too, see-through. It's on at first.

Only your own picture changes, and only in edit mode

## Save your level

`Save` writes the level you're in as a level pack

- The pack's name is in the `Name` field: "Forge" and the level's name, until you type another
- A level you saved and opened again keeps its pack's name: `Save` writes over it. Another pack's level gets "Forge" and the pack's name
- The orange sheet hides while you type a name
- An orange dot on `Save` means the level has edits that no save has. `Leave` then asks `Leave without saving?`
- A green check mark means it's saved. A red cross means it isn't, and the log says why
- An orange sheet with an arrow beside `Save` means a pack with that name exists. The save writes over it
- The pack goes in `packs` in your own folder, such as `%APPDATA%\g64coopdx\Glover\packs`
- Things the game changed by itself, such as a taken garib, are saved as the level has them at its start
- Locks aren't saved
- A pack saved from another pack keeps that pack's script and models
- Every player can save. The save is written on their own computer
- A level that holds more than the game loads can't be saved
- A level of the game that you didn't change can't be saved

To edit it again, choose it on `MY LEVELS`. To play it, choose it on `HOST GAME`'s `PACK` and press `SOLO` or `START`.

Glovebox opens the pack's `level.lev` with its `Import XML` dialog

### A level saved from the game's own levels stays on your computer!

It holds that level, which is game data from your ROM. The host never sends it to another player.

Its name on `PACK` is orange, and `START` is gray. Play it with `SOLO`.

The canvas counts too: it's made from the game's level 38

To play your level with friends, build on a pack that holds no game data, such as Garib Island

## Edit with friends

The pause menu has `Invite`. It opens a room and shows its code, such as "Room ABC123", on the bar and in the chat.

- Friends join with `JOIN GAME` and the code
- They start in edit mode too
- Everyone sees each change at the same moment
- Each friend's computer makes the canvas or the game's level from its own ROM. Nothing of the game is sent
- The room isn't on the list of open games
- With a pack that holds a level of the game, `Invite` is gray

## Good to know

- Alone in edit mode, enemies have nobody to chase
- An enemy that follows a set route may walk back toward it after a move
- A glove on a platform that's moved away falls
- The pause menu's `Checkpoint` doesn't move you while you edit
- The changes last until the level ends, unless you save
- The canvas's doors stay shut. It has no exit

---

_[← Extra game modes](Extra-game-modes.md)_ · _[Contents](README.md)_ · _[Your first mod →](Your-first-mod.md)_
