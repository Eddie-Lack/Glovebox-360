# The Glover Forge

The Glover Forge is an in-game level editor for Glover, modeled on Halo: Reach's Forge, in third person. It runs in
g64coopdx's game. [forge-research.md](forge-research.md) holds the research it is based on: Halo 3's and Reach's
Forge, later Forges, third-person editors, and what Glovebox, weemitt and g64coopdx already offer.

## The owner's decisions

The owner answered the research's open questions on 1 December 2026. These answers win over the research's
recommendations.

| Question | Answer |
| --- | --- |
| Where should the Forge live? | g64coopdx only |
| In edit mode, does the game pause or keep running? | Keep running, like Halo |
| With friends, how does switching to edit mode work? | Each player alone, like Halo: each player switches with one button, and their glove vanishes while they edit |
| Who may edit, and may the host undo others' edits? | Every player can edit, every player can undo or lock. Each player has an individual history to undo/redo to |
| Must Forge levels fit the N64 console's limits? | PC limits, with a console meter |
| The palette is limited to the level's banks plus up to 4 retail banks. Acceptable? | No, raise it early |
| Which controls? | Modern two-stick pad, and keyboard and mouse |
| A blank canvas level, like Forge World? | Yes |
| In Reach, was rotation snap per object or global? | Per object |
| In Reach, did safe and kill zones have named shapes with a size? | Yes, shapes and size |
| In Reach, was there a reset option for rotation? | Yes |
| Which parts of Reach's Forge felt best? | The orbit camera, and instant switching between play and edit |
| Which creations do you remember best? | Jump and parkour maps, race tracks, infection maps |

The owner playtests the Windows builds. The owner could not playtest Halo's Forge modes for the research.

## Design rules

- **One button switches a player between playing and editing.** The game keeps running. The editing player's glove
  and ball leave the game while they edit and come back where the camera is when they switch back.
- **Every edit is a session event** that the host puts into an instance's confirmed inputs at a frame, also with one
  player. Undo and redo are edits too. Each player has their own undo and redo history. An edit carries the version
  of the object it changes; an undo of an object that someone else has changed since is refused.
- **Locking:** any player can lock an object. A locked object can't be changed until it is unlocked.
- **The camera orbits the held or picked object.** With nothing picked, it flies freely. It is local to each
  player's machine and does not change the game's state.
- **Placing:** rough placement with the sticks or the mouse, then exact numbers: position, rotation, a rotation snap
  set on each object, and a reset of the rotation.
- **Budgets:** the PC's limits apply. A separate meter shows whether the level still fits a console.
- **Controls:** a two-stick pad, and keyboard and mouse. No layout for the N64 pad.
- **UI text:** labels and icons only.

## Stages

Each stage ends with a Windows build for the owner to playtest, and a short list of what to try.

| Stage | What | Playtest |
| --- | --- | --- |
| 1 | Edit mode on the hosted path (`--try-pack` and hosting alone): one button between playing and editing while the game runs; the orbit camera around a picked object; moving an object with the pad or the mouse; rotation with a per-object snap and a reset; back to play at once. Each move is a session event | Switch modes, pick, move and rotate platforms, garibs and enemies, switch back and play |
| 2 | Adding and deleting objects from a palette; each player's undo and redo; locking; saving the level as a pack and loading it again; the level file written by the game and read back by Glovebox | Build a small jump course, save it, load it, open it in Glovebox |
| 3 | Live budgets: the PC's limits, and the console meter | Fill a level until a limit shows |
| 4 | More object banks than the level's own plus 4 | Place objects from several worlds in one level |
| 5 | The canvas level: flat ground, a grid and a death plane | Build on the canvas |
| 6 | Zones with shapes and sizes (kill, safe), and pieces for race, jump and infection maps: start and finish lines, checkpoints, timers, roles | Make a race track and a jump map |
| 7 | Forging with friends: several players editing one level online, each with their own history | Forge with a friend |
