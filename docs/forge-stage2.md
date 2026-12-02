# Forge, stage 2: as built

Stage 2 adds a palette, deleting, copying, locking and saving to the Forge, and lets Glovebox read what the Forge
saves. This file says how it is built, what the messages hold, the controls, the strings and the test results. It
follows [forge.md](forge.md) and [forge-stage1.md](forge-stage1.md).

Terms used here, beside those of stage 1:

- **Ref**: the number that names an object in an event. Its top 4 bits are the kind. Its low 12 bits are the
  object's index.
- **State**: what the Forge did to an object: locked, deleted, added, edited.
- **What**: the number that names a thing to add. Its top 4 bits are the kind. Its low 12 bits are the place in the
  level's object banks (a platform) or the type (an enemy, a garib, a pick-up).
- **Token**: one command of a level file: 2 bytes for its number, then its fields.

## What the build does

- A palette adds platforms, enemies, garibs and pick-ups from what the level's banks hold.
- The picked object can be copied, deleted and locked.
- Each player's undo and redo cover adds and deletes.
- Save writes the level as a g64coopdx level pack. The host plays it with `--pack` or the PACK bar.
- Glovebox's Import XML dialog reads a `.lev` file, such as a saved pack's `level.lev`.
- The edit view no longer draws the game's counts (health, lives, garibs).
- The hash that machines compare holds the Forge's own state.

## Refs that stay

Stage 1 named an object by its place in the game's list. The game's lists change while a level runs:

| List | Change |
| --- | --- |
| Platforms | A broken platform is taken out (`KillPlatform`) |
| Pick-ups | A new one goes to the list's head (`AddCollectable`). A taken one is freed (`SubCollectable`) |
| Garibs | A beaten enemy's garib is put into a group in the middle of the list (`enemy.c`) |

A place in the list then named another object. Locks, the host's versions and each player's history are kept by
ref, so a ref must stay with its object.

- A platform, a garib and a pick-up get their ref when the game puts them in its list: the count of those made
  before them in the level. Hooks in `AddPlatform`, `AddGarib` and `AddCollectable` give it. `SubPlatform` and
  `SubCollectable` end it. A ref is never given twice in a level.
- An enemy's ref is its place in the game's table, which never changes.
- At most 2,048 objects of each kind have a ref (`G64_FORGE_SLOTS`). The game's largest level has about 150
  platforms.
- The tables lie outside the game's memory, with the game's other variables: a savestate holds them. A pointer in
  them is an offset in the game's memory.
- The parser also notes, for each object, the offset of the token that made it (`fileAt`). The save uses it.

## Adding

An added object is made from the level file's own tokens, read by the parser's own handlers.

- `G64ForgeTokens` writes the tokens of one object:

  | Kind | Tokens |
  | --- | --- |
  | Platform | PLATFORM (the object's id and name), a LANDROT if it is turned, POS |
  | Enemy | ENEMY (type, tag 0, place, turn), one NORMAL_INSTRUCTION (rest, with no end), END_ENEMY |
  | Garib | GARIBGROUP (tag 0, there from the start), GARIB (place, type) |
  | Pick-up | PICKUP (type, both times 300, place) |

- `G64ForgeAdd` reads them with `G64ParseObject` (`parse.c`), which takes only these tokens and runs the parser's
  own checks on each. Then it does for the new object what the parser does after a whole file: a platform gets the
  flag for one that stands still, and a garib its height over the ground and its group's middle.
- The same function writes an added object's tokens into a saved level. The saved level then makes the object as
  the add made it.
- Each machine reads the same tokens with the same heap, so each makes the same object. A rollback loads the state
  before the add and reads them again.

### Checks before an add

`G64ForgeCanAdd` runs before every add, and the add is refused when it fails. Nothing is made then.

| Check | Limit |
| --- | --- |
| The heap | 4 MiB stay free after the add, as the parser asks of a level file |
| The block list | 64 blocks stay free (`JallocFreeBlocks`) |
| A platform's model | In the level's banks, with a mesh of 1 to 2,000 faces, and every sprite's texture there |
| An enemy | Its type is 0 to 58, its model is in the banks, and the level has fewer than 30 enemies |
| A garib | Its type is 0 to 3, and its picture is loaded |
| A pick-up | Its type is one the parser makes (not 7 or 9), its model is in the banks, and the level has fewer than 128 |
| Refs | Fewer than 2,048 objects of the kind were made |

The lookups never use the game's `FindObject` with its "vital" flag: a missing object would end the level for
everyone.

The palette (`G64ForgePalette`) lists only what is in the banks, and marks each row with whether it fits now. The
window shows a row that doesn't fit dim, with a red dot. An add that the game refuses shows a red cross beside
**Add** for two seconds.

## Deleting

A deleted object stays in the game's lists and in memory, with its ref. An undo brings back the same object.

| Kind | Delete | Restore |
| --- | --- | --- |
| Platform | Taken out of everything that points at it, as `KillPlatform` does before it frees one (`G64PlatformDetach`). Out of the draw list (`SubActor`). The flag that the collision leaves out is set. Its faces stay | The flag is cleared, the actor is drawn again, and a moving platform's faces are built again |
| Enemy | Its sounds stop. Out of the draw and collision lists. Not active. An enemy that leaves a garib no longer counts as one | It starts again at its home, as after a restart (`RestartEnemy`) |
| Garib | Its sprite is taken out. Not active. It no longer counts | Active, drawn and counted again, at its height over the ground |
| Pick-up | Out of the draw list. Not active | Drawn and active again |

- Only what stage 1 lets a player move can be deleted. A platform with a tag can't: a puzzle may name it.
- An enemy that holds a glove or a ball can't be deleted.
- A restart of the level's enemies, a puzzle that adds an enemy and a puzzle that drops a group of garibs leave
  deleted ones out.

## Locking

A lock is a bit of the object's state in the game. `G64ForgeMove`, `G64ForgeTurn` and `G64ForgeDelete` refuse a
locked object. Any player in edit mode can lock and unlock. A lock is not a step of a history, and it is not saved.

## The messages (protocol 18)

All numbers are little-endian. The forge message and the event keep stage 1's layout. Five ops are new.

**forge** `0x06`, player to host: type, instance (u8), seq (u16), op (u8), flags (u8), expect (u16), then:

| Op | Fields | Bytes in all |
| --- | --- | --- |
| 1 enter | none | 8 |
| 2 leave | x, y, z (f32) | 20 |
| 3 move | ref (u16), x, y, z (f32) | 22 |
| 4 turn | ref (u16), qy, qw, yaw (f32) | 22 |
| 5 add | what (u16), x, y, z (f32) | 22 |
| 6 delete | ref (u16) | 10 |
| 7 restore | ref (u16) | 10 |
| 8 lock | ref (u16) | 10 |
| 9 unlock | ref (u16) | 10 |

**forgeack** `0x07`, host to player: type, instance (u8), seq (u16), result (u8), version (u16), ref (u16). 9 bytes.
`ref` is the object that an add made, else 0.

**Edit event** `0x05`: type, the op in the high 4 bits and the player in the low 4, then the op's fields. At most 16
bytes.

What is checked, on the player's machine before it sends, by the host's parser, and by the game:

- The op is 1 to 9, and the length is the op's own.
- The kind in a ref or a what is below 4.
- Every float is a finite number, and a place is within 100,000 on each axis.
- The undo flag goes only with a move, a turn, a delete or a restore. Only an undo names a version.
- An add, a delete, a restore, a lock and an unlock come only from a player whose enter the game carried out.
- The game checks the index again: an add's against the banks, a ref against the objects that have one.

### Undo and redo

| Step | Undo sends | Redo sends |
| --- | --- | --- |
| Move, turn | The same op with the values before | The same op with the values after |
| Add | Delete of the object the add made | Restore of it |
| Delete | Restore | Delete |

- The host counts a version for each object. A move, a turn, a delete and a restore add 1. An added object starts
  at 1. An undo or a redo names the version it was made against, and the host refuses it when another player's
  edit came after.
- An edit that the game didn't carry out takes its version back, as in stage 1.
- An add that the game refused leaves no step.

## The hash

`G64ForgeHash` is a number of the Forge's own state: the parked players' bits, and each object's state. The compared
hash holds it in its high half (`game_hash` in `src/rollback/engine_game.c`). It is 0 while nobody is parked and no
edit was made, and the compared hash is then as it was without the Forge.

The test reads the number before any edit (0), after a park (not 0), and after a lock, a delete, a restore and an
add on one machine alone: each gives another number.

## Saving

`src/client/forgelev.c` writes the level file. `forge_save` in `src/client/netplay.c` makes the pack.

- The base is the level's own file: the session's pack's `level.lev` in the pack's level, else the ROM's level
  file.
- The writer changes only what an edit changed:

  | Object | Change in the file |
  | --- | --- |
  | Moved platform | Its POS token's place; for a platform on a path, every POINT shifted. One without a place gets a POS |
  | Turned platform | A LANDROT token after its PLATFORM token, or new numbers in the one that is there |
  | Moved or turned enemy | The place and the turn in its ENEMY token. An enemy without a start turn keeps none |
  | Moved garib, pick-up | The place in its own token |
  | Deleted platform | Its PLATFORM token and every token that follows for it, up to the next platform |
  | Deleted enemy | Its ENEMY token and its instructions |
  | Deleted garib, pick-up | Its own token |
  | Added object | Its tokens before the end token |

- A level without edits comes back with the same bytes.
- Objects that the game changed by itself are written as the level's file has them.
- The writer fails when an edited object names no token of its kind, when a place is no number, or when a deleted
  platform's token decides what a later token means. The result must pass the structure check (`levcheck.h`).
- The pack then passes the check for packs from a host, and the check of the level's object ids against the
  level's banks.
- The save reads the game's own state, before the view shows the picked object where the player holds it. A picked
  object that no edit changed is saved as the file has it.
- The pack goes to `packs/forge-NAME` in the program's folder for settings, which the PACK bar lists. Each file is
  written beside its place and then moved there.
- The session's script and models go with the level.

### A turned platform in a level file

The original parser gave every LANDROT token to the last landscape piece. A level file could not say that a
platform is turned. g64coopdx's parser now gives a LANDROT that follows a platform's token to that platform, before
the token that builds its collision (`ParseTokenPlatformTurn`). A scan of the ROM's 48 levels found no LANDROT or
LANDSCALE after a platform, and `make regress` shows 0 differences.

### A saved level of the game never travels

g64coopdx never sends game data over the network. A level saved from one of the game's own levels holds most of
that level. `g64_pack_rom_derived` finds such a file, and `g64_pack_may_send` refuses it: the host does not send the
pack to a joiner. It plays on the machine that has it. A pack saved from a pack that holds no game data, such as
the sample pack, travels as before.

## Glovebox

- `level::lev_xml` turns a level file into XML. It reads a LANDROT after a platform as the platform's turn
  (`level::disassemble_forge`).
- The Import XML dialog takes a `.lev` file and runs its checks on that XML.
- `gbtool levxml FILE-OR-PACK-FOLDER` prints the XML.
- A level with a turned platform counts in Glovebox as one that needs its game mod. Its Export level pack refuses
  such a level. That rule is not changed.

## Controls

Stage 1's controls stay. These are new.

| Action | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Open or close the palette | Click the right stick; B closes it | F, or **Add** in the panel |
| The palette's kind | D-pad left, right | Left, Right, or click the kind's picture |
| The palette's row | D-pad up, down | Up, Down |
| Add the chosen thing | A | Enter, or click the row |
| Add a copy of the picked object | Y, with the palette open | C, or **Copy** |
| Delete the picked object | X, with the palette open | Delete, or **Delete** |
| Lock or unlock the picked object | Click the left stick, with the palette closed | L, or **Lock** |
| Save | Click the left stick, with the palette open | Ctrl+S, or **Save** |

- With the palette open, the pad's D-pad, A, B, X and Y belong to the palette. Undo, redo, the orbit's distance,
  snap, reset and the turn wait until it is closed.
- An added object stands beside the picked object, to the camera's right. With nothing picked it stands 300 units
  ahead of the camera. It is picked at once.
- A copy takes its model's kind, type and turn.
- Enter and the arrows give the game no button while the palette is open.

What the window shows:

- The palette's four tabs are the kinds' pictures. The open tab has an orange frame.
- A row that doesn't fit now is dim, with a red dot.
- A red cross beside **Add** for two seconds: an add, a copy, a delete or a lock was refused.
- A yellow padlock beside the picked object's name, and a yellow **Lock** button: a player locked it. A small
  padlock in the kind's color marks a locked object in the picture.
- A green check mark beside **Save** for two seconds: the pack was written. A red cross: it wasn't.
- With a pad, each row shows its button.

## Strings

New strings of the Forge's panel:

- Buttons and labels: "Add", "Copy", "Delete", "Lock", "Save", "Name".
- The pad's marks: "RS", "LS", "A", "B". ("X" and "Y" were there.)
- The garibs' types, in the palette and as a picked garib's name: "Garib", "Bang", "Extra life", "Mad garib".
- The pick-ups' types: "Stun", "Death", "Frog", "Suction", "Hercules", "Speed up", "Rotor blades", "Bowling ball",
  "Power ball", "Ball bearing", "Beach ball", "Snowball", "Crystal ball", "Boomerang ball", "Vanish ball".
- The save's first name: "Forge" and the level's name, such as "Forge Atlantis 1".

The palette's platforms show their models' names from the player's ROM, and its enemies the names of stage 1.

Icons, not strings: the four kinds' pictures as tabs, the red dot, the red cross, the green check mark, the yellow
padlock, the D-pad with two arms lit.

Glovebox's Import XML dialog, changed texts:

- "The editor reads and checks the file. It must be libgarib level XML, or a level file (.lev) such as a g64coopdx
  pack's level.lev. Anything unknown is refused."
- The file filter "Level XML or .lev".
- "or drop an .xml or .lev file on the window"
- New: "The level file couldn't be read: " and the reader's message.

The log lines, for tests only: `forge: palette open`, `forge: palette closed`, `forge: add WHAT at X Y Z`,
`forge: added REF`, `forge: copy REF at X Y Z`, `forge: delete REF`, `forge: OP REF done`, `forge: OP refused (N)`,
`forge: add refused here`, `forge: copy refused here`, `forge: delete refused here`,
`forge: saved "NAME" to DIR (N changes, M bytes)`, `forge: not saved: WHY`.

## Test results

Run on 2 December 2026, on Linux, with the ROM.

| Test | Result |
| --- | --- |
| `make regress` | 0 of 49 runs differ from the baseline |
| `make test` | All pass. `forge_test`: 66 checks. `forgelev_test`: 12 checks |
| `build/tests/forge ROM` (`make forge`, the Linux part) | 104 checks pass |
| Its stage 2 run, two players and a late joiner | 2,990 frames confirmed by each of 3 players, 0 desyncs, 650 hash checks, 0 mismatches |
| Its save run | 48 of 48 levels come back with the same bytes. 2,961 objects name their own token and stand where it says. Pirates 3 with 11 changes is written, passes the checks, plays from the saved file with every object where the edits left it, and comes back the same when saved again |
| `tests/rom/forge_window.py` (`make forgewindow`) | 64 checks pass: the keys, the pad, the saved pack played, a host with a joiner through a local lobby, and which packs travel: the host sends the sample pack and a Forge save of it, and the joiner plays; it does not send a Forge save of the game's hub |
| `build/tests/instances ROM` | 121 checks pass, with the sample pack still sent to a joiner |
| `tests/rom/startscreen.py` | 37 checks pass |
| `fuzz-forge`, 90 seconds | 7.6 million runs, no finding |
| `fuzz-forgelev`, 90 seconds, from the test's made-up level as its first inputs | 4.2 million runs, no finding |
| `build/tests/levcheck ROM` (`make levcheck`, the Linux part) | Passes: the check still reads every level as the parser does |
| The Windows client | `make -C weemitt studio-windows64`, `lib-windows64-sound` and `make packtool-windows` build, as the workflow runs them |
| The workflow `forge.yml` on the branch's head | The Windows and the Linux job pass |
| Glovebox, `cargo test --workspace` | All pass, with the new tests `reads_a_forge_level` and `reads_the_sample_packs_level`, and the click test's `.lev` import |
| Glovebox on a saved level | `gbtool levxml` prints Pirates 3 as the Forge saved it: the turned platforms hold their SetActorRotation, and the four added objects come before EndLevelData |

The two-player test of adds, deletes, locks and undo is in `g64coopdx/tests/rom/forge.c`, where stage 1's is, and
not in `instances.c`.

The palette in Pirates 3 offers 86 platforms, 15 enemies, 4 garibs and 9 pick-ups.

## What is left

| Left | Why |
| --- | --- |
| No Windows program was run | Wine crashes in this container. The Windows client builds. `make forge` and `make test-windows` compare Linux and Windows output on a machine where Wine runs |
| A saved level of the game can't be played with friends | It holds game data, which never travels. A joiner would need the same folder. The canvas level of stage 5 gives a base without game data |
| A copy takes only the kind, the type and the turn | A copied enemy rests, and a copied path platform stands still. Copying a path or a script means writing them back as tokens |
| An added enemy only rests | Glovebox has a ready script for each enemy type. They are not in the game |
| A platform with a tag can't be deleted | A puzzle of the level may name it. The save would have to take the puzzle out too |
| Locks are not saved | The level file has no place for them |
| No reload of a saved pack into the running game | Loading is `--pack` and the PACK bar, at the session's start |
| A deleted object keeps its memory | The undo brings back the same object. The memory is free again when the level ends |
| The palette has no retail banks that a pack names | It lists the five bank slots. Stage 4 raises the number of banks |
| Glovebox's Export level pack refuses a turned platform | Its rule says only the game mod turns a platform. g64coopdx now does too |
| No hash test that flips a bit on one machine of a session | A machine's game is loaded again from its confirmed state. The test checks that each kind of edit changes the hash, and that honest runs give no mismatch |
| The other player sees nothing of an editor's camera | As in stage 1 |

## What to try in the playtest

Use the sample pack (HOST GAME, PACK: Garib Island) when you want to play the saved level with a friend.

1. Open the palette. Add a platform, an enemy, a garib and a pick-up. Move each one.
2. Copy a turned platform: the copy is turned too.
3. Build a small jump course from platforms. Switch back and jump it.
4. Delete an object, undo, redo.
5. Lock a platform. Let your friend try to move it. Let your friend unlock it.
6. Let your friend move an object you added, then undo your add: it is refused.
7. Type a name and save. Leave the game. Host again with the saved pack on the PACK bar.
8. Open the saved pack's `level.lev` in Glovebox, with Import XML.
9. Add things until a row turns dim, or the red cross shows.
10. Try all of it with the pad too.
