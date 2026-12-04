# One program with every mode

The Forge and the cheats go back into g64coopdx later. The game then gets a new main menu, in the style of Halo:
Reach's menus, with every mode in one program. This file holds the owner's decisions and the plan.

## The owner's decisions

The owner answered on 4 December 2026.

| Question | Answer |
| --- | --- |
| The main menu's entries | Singleplayer, Multiplayer, Level editor, Settings, Mods, Exit |
| The look | Reach's layout: the menu down the left, a panel on the right, a level behind. The game's own font and pills |
| The backgrounds | Scenes from the game's levels, flown through like the intro's fly-through, a different level on each page |
| May players edit in Multiplayer? | No. Only the level editor has edit mode |
| Singleplayer's tools (level select, cheats, the editor): the online game's rules, or the vanilla game's? | The online game's rules: a one-player session |
| The name of the Forge mode | "Level editor" for now |
| When to merge the Forge back into g64coopdx | Not yet, but soon |
| The menus to build | The six mockups made with the game's own bars, pointer and fonts over real levels (4 December 2026) |
| The canvas level, for now | Space boss 1's arena (level 38), with the boss removed, and music picked at random from other levels |
| The wording | Simple: "Edit level", not "Edit a level" |

## What has to change

Today every choice on the start screen is one-way. A game never returns to the menu: leaving it ends the program.
Nothing tears a game down. The work goes in this order.

1. **Merge back as is.** Apply `git diff 2c60bb9..HEAD -- g64coopdx/` to g64coopdx and `-- glovebox/` to Glovebox,
   in separate pull requests. Keep g64coopdx's own `BASELINE_REF` (c592b7e), not this repository's. Move the Forge's
   docs into g64coopdx's docs and fix the headers that point to them. Name c592b7e's `weemitt/` as the merge base in
   `weemitt/SOURCE`: weemitt's history was rewritten, and its commit de065e3 no longer exists.
2. **Back to the menu.** Done. A teardown of an online game: the session, the host's and the client's game copies, the
   pack's ROM, the sound table, and the Forge's and the cheats' state. A teardown of solo: write the save, clear
   its state. The program's main loop becomes menu, mode, menu.
3. **The menu with today's modes.** Done, without the level editor's modes: its bars are gray. Singleplayer is SOLO. Multiplayer is HOST GAME and JOIN GAME. The level editor is
   a game alone with edit mode on. Settings opens today's settings. Mods lists the packs. Exit ends the program.
4. **The level editor.** Done. A one-player session with no network port and no input delay. A host flag for edit
   mode: on in the level editor, off in Multiplayer. That changes the protocol. A level and pack picker, edit mode on
   at the start, friends invited by room code, and the canvas as the base. The canvas is made from the ROM's level
   38, so a level saved from it holds game data. It stays on the machine that saved it and is never sent to a
   joiner. Editing the canvas with friends still works: each machine makes the canvas from its own ROM.
5. **Singleplayer with tools.** A one-player session that starts from a save slot and writes its progress back to
   it. Level select and the cheats, with the online game's rules: a death takes no life, and an exit has no end
   screen. Vanilla SOLO and CHOSIS stay.
6. **Mods.** List, choose, delete and check packs, downloads and the editor's saves. Glovebox's Export level pack
   learns to write a turned platform. Several packs in one game is later work: today a game has one pack.
7. **Live backgrounds.** Done. Each background level is built once from the power-on state and kept as a saved state.
   A scripted camera flies through it, with the game's sound off. The menu is drawn over the picture. The intro's
   fly-through has its own level, so it can't be reused for other levels.

## What was built (stage 4)

- **The bars.** LEVEL EDITOR has CANVAS, EDIT LEVEL, EDIT PACK and MY LEVELS. CANVAS starts the canvas. EDIT LEVEL
  lists the game's levels from Hub 1 to Space 3, without Crystal cave (14) and Space boss 2 (39): the game moves the
  players on from those by itself. EDIT PACK lists every pack, and MY LEVELS the Forge's saves (folders named
  `forge-`). A pack of a level the editor doesn't open is gray. EDIT PACK and MY LEVELS are gray with no pack. B on
  the game's wait goes back to the bar that started it.
- **The session.** `netplay_start_editor` (g64coopdx/src/client/netplay.c) hosts a session with no socket: no
  network port, no relay, input delay 0. It starts at once, with 8 places. Every edit is still a session event on a
  confirmed frame, through the host's local queue. The command line has the same: `--canvas`, `--edit-level N` and
  `--try-pack DIR`.
- **Edit mode.** The session's flags have `G64_FLAG_EDIT` (the level editor) and `G64_FLAG_CANVAS` (the canvas). The
  host refuses every Forge message without the edit flag. The flag comes from the start bar: MULTIPLAYER never sets
  it, and a joiner can't change it. The protocol is 20. In the level editor the player is in edit mode at the start,
  as soon as the game lets them. Tab, Back and the Esc menu's Forge work only there.
- **Invite.** The pause menu has Invite in the level editor, for the host. It opens a socket and a room at the relay
  for the running session, and gives the room code in the chat and on the item ("Room ABC123"). Friends join it with
  JOIN GAME, as a game that has started, and start in edit mode too. The host's input delay stays 0. A friend plays
  with their own input delay. The room is never on the list of open games, even with LISTED on YES. A session with a
  pack that can't be sent has no Invite.
- **The canvas.** Level 38's file without the boss: its two enemies (the robot and the evil glove), the puzzle that
  starts the boss's scene, the scene, and the three platforms that only the robot moves (tags 1 to 3, the robot's feet
  and a ball piece, under the floor). The floor, the walls, the doors, the hoop, the lights, the fog and the backdrop
  stay. Every machine makes it from its own ROM (`g64_canvas_strip`, g64coopdx/src/client/canvas.c), so it is the
  same everywhere and inside the hash. What stays is one platform (the spinning hoop, without collision), 14
  landscape pieces (the floor, the walls and the doors), two lights, the backdrop and the fog. The doors are
  scenery: they stay shut, and no puzzle is left to open them. The level has no exit and no trigger. With the puzzle
  gone, the camera keeps the level's own height and distance. Two players played it for 5400 frames with no desync:
  the glove walks and the camera follows.
- **The canvas's music.** The session's start message carries a seed. The canvas plays one of the songs of the
  game's ordinary levels (the hubs, the worlds' levels, the cave and the training course), chosen by the seed. Each
  machine gets the same song.
- **Saves.** A save from the canvas is a normal pack named "Forge Canvas", with level 38. It holds most of level 38
  of the ROM, so it is ROM-derived and stays on this machine.

## What was built (stages 2, 3 and 7)

- **The way back.** `netplay_end` (g64coopdx/src/client/netplay.c) ends an online game: the session, the instances,
  the boot and view states, the pack's ROM, the sound reader and its songs, the Forge's and the cheats' state, and the
  per-game settings of the instances. The engine reads the player's own ROM again. Solo writes its save. The game's
  own state comes back from the state saved before the first start screen. `main` in platform.c loops: menu, mode,
  menu. The pause menu's Leave and solo's new Esc menu **Game**, **Leave** go back to the menu.
- **What was never undone before:** the session's quit flag, the instances, the boot and view states, the copies of
  the sound and the rollback checks, the engine's ROM (it stayed on the pack's), the instances' globals, the start
  screen's fast mode, the level seen by the online game's view (kept by the engine's address), and the state from
  before the start screen (freed after the first visit).
- **The menu.** The first page has SINGLEPLAYER, MULTIPLAYER, LEVEL EDITOR, SETTINGS, MODS and EXIT on the game's
  bars, down the left. Dark glass panels at the right show the player and the friends (the players of the last
  online game, kept in `friends.txt`), the room and its players while a game waits, and the packs on MODS. A tag at
  the top right names the level behind the page.
- **The backgrounds.** Each page has a level: the first page Atlantis 1, SINGLEPLAYER Prehistoric 1, MULTIPLAYER and
  its pages Carnival 1, LEVEL EDITOR Pirates 3, SETTINGS Fear 1 and MODS Space 1. A level is built the first time
  its page shows: power-on, the level's start, then 240 frames without input. Its state is kept. Each frame loads it,
  draws it from a scripted camera, and loads the start screen's state again. Each level has its own camera. Most
  stand above the level's start, drift on a small circle and turn slowly, looking out and down. Fear 1's circles the
  start. The glove, the ball and the counts aren't drawn. The level's logic never runs again, so it makes no sound.
  All of it is freed when a game starts.
- **The cost.** About 7.2 to 7.5 MB and 22 to 65 ms for each level, the first time its page shows. Six levels are
  44 MB.

## What is left

- CONTINUE and NEW GAME both open the game's file select.
- LEVEL SELECT, CHEATS and LOAD PACK (stage 5) are gray.
- The canvas is level 38 for now. A flat canvas with a grid and a death plane is stage 5 of [forge.md](forge.md).
- A canvas save opened with MY LEVELS plays level 38's own song, not a song from the seed: it is a pack, not the
  canvas.
- Invite needs the relay. Without it, the pause menu's Invite says that the relay didn't answer.
- MODS chooses a pack. Deleting and checking packs is stage 6.
- JOIN GAME's bar for a listed game is narrower than before: a long title is cut short.
- Under Xvfb a host's window draws black once a second program's window opens over it. The old start screen does
  the same. The test reads the host's count of players from its log.

## Risks

- A later pull from weemitt must be merged by hand in `src/port/platform.c` and `src/port/menu.cpp`.
- Each new host flag or message changes the protocol. Older builds can't join.
- The Windows program has not been tested in the container: Wine crashes there.
