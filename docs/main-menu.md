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
2. **Back to the menu.** A teardown of an online game: the session, the host's and the client's game copies, the
   pack's ROM, the sound table, and the Forge's and the cheats' state. A teardown of solo: write the save, clear
   its state. The program's main loop becomes menu, mode, menu.
3. **The menu with today's modes.** Singleplayer is SOLO. Multiplayer is HOST GAME and JOIN GAME. The level editor is
   a game alone with edit mode on. Settings opens today's settings. Mods lists the packs. Exit ends the program.
4. **The level editor.** A one-player session with no network port and no input delay. A host flag for edit mode:
   on in the level editor, off in Multiplayer. That changes the protocol. A level and pack picker, edit mode on at
   the start, friends invited by room code, and the blank canvas (stage 5 of [forge.md](forge.md)) as the base. A
   canvas holds no game data, so its levels travel to friends.
5. **Singleplayer with tools.** A one-player session that starts from a save slot and writes its progress back to
   it. Level select and the cheats, with the online game's rules: a death takes no life, and an exit has no end
   screen. Vanilla SOLO and CHOSIS stay.
6. **Mods.** List, choose, delete and check packs, downloads and the editor's saves. Glovebox's Export level pack
   learns to write a turned platform. Several packs in one game is later work: today a game has one pack.
7. **Live backgrounds.** Each background level is built once from the power-on state and kept as a saved state.
   A scripted camera flies through it, with the game's sound off. The menu is drawn over the picture. The intro's
   fly-through has its own level, so it can't be reused for other levels.

## Risks

- A later pull from weemitt must be merged by hand in `src/port/platform.c` and `src/port/menu.cpp`.
- Each new host flag or message changes the protocol. Older builds can't join.
- The Windows program has not been tested in the container: Wine crashes there.
