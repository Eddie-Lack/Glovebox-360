# A console-faithful Single Player

This page is the plan for g64coopdx's Single Player. By default the game should play as the console does: the same
logic, timing, load times, picture and input. Every difference from the console becomes an option that the player
turns on. Later come a PRACTICE mode, with the practice ROM's tools, and a STUDIO entry.

"Solo" is SINGLEPLAYER's CONTINUE and NEW GAME: the game itself, from its file select. "The one-player sessions" are
PRACTICE's LEVEL SELECT, CHEATS and LOAD PACK (on SINGLEPLAYER), and MODS's PLAY. They play alone with the
online game's rules. "STUDIO" is SINGLEPLAYER's STUDIO: the game with the studio's timeline and windows.

Marks:

- **[unverified]**: worked out from the code, but not run or measured.
- **[measure]**: needs a measurement on a console.

## The gaps

Each gap has a number, G1 to G22. A gap is a way in which the PC game differs from the console.

### Things the port adds

| # | Gap | Fix |
| --- | --- | --- |
| G1 | Solo took the standalone weemitt's `settings.ini`: Easy ball, the camera's follow speed, Ballworld, the held cheats and Record input. No window showed them | Solo's own settings (done, milestone 1) |
| G2 | The pause menu's cheat list was on | Off by default (done, milestone 1) |
| G3 | CHOSIS took the place of file 2 at every start | An option, off by default, that fills only an empty file 2 (done, milestone 1) |
| G4 | The logos, the fly-through, the title menu and the attract demos were skipped | The console's boot; the skip is an option (done, milestone 3) |
| G5 | The input latch keeps taps shorter than a frame | An option, off by default (done, milestone 2) |
| G6 | The studio's timeline recorded solo, with no window to show it | Off in solo (done, milestone 1) |
| G7 | Solo drew the player's own glove and ball models | The game's own models by default (done, milestone 1) |

### Picture, sound and input

| # | Gap | Fix |
| --- | --- | --- |
| G8 | Frames are blended: the picture is up to one game frame behind | "Original (no blending)" as the default, with frames held by VSync (done, milestone 2) |
| G9 | The stick mapping is round, with a dead zone. A full diagonal is about 20% weaker **[measure]** | The N64's octagon gate as the default (done, milestone 2) |
| G10 | Sound plays about 200 ms after the game asks for it | About 50 ms **[measure]** (done, milestone 2) |
| G11 | The sound reader works out volume and pan again from the camera | The game's own pan and volume (done, milestone 2) |
| G12 | 4x anti-aliasing at window size; no dither and no VI filter | A "console picture" preset (done, milestone 2; off by default) |

### Timing

| # | Gap | Fix |
| --- | --- | --- |
| G13 | The video rate is exactly 60 Hz. NTSC is about 59.83 Hz **[unverified]** | Pace by the measured rate |
| G14 | A load takes one frame. The console takes seconds, then catches up | A load model from measured times |
| G15 | Saves don't stall | Stall for the measured time |
| G16 | No lag frames | A measured lag table for each level |
| G17 | One draw for each game frame | The console's draw counts, with their own regress baseline |
| G18 | The music's requests return at once | Part of the load model |

### Small logic details

| # | Gap | Fix |
| --- | --- | --- |
| G19 | Tiny floats are not flushed to zero | Flushed by default (done, milestone 4). `G64_FLUSH_DENORMALS=0` turns it off. The regress baseline moved with it |
| G20 | Guards change cases where the console would crash or hang | Kept, and listed in the guide's Singleplayer page (done, milestone 4) |
| G21 | The heap is 24 MB. The console's out-of-memory hang can't happen | An option for the console's heap |
| G22 | Some math was never compared with the N64 | Compared with the ROM's code (done, milestone 4). The camera and projection math now follow the ROM's. The owner chose to move the baseline for it |

## The defaults and the options

The defaults are the console's: its boot and title menu, the player's own six files, the game's own ball controls,
no cheats, the game's own models, whole frames without blending, one pad read for each frame, the N64's stick, short
sound buffering, the measured video rate, and the console's load times and save stalls once they are measured.

Every other behavior is an option, off by default. Options that change the logic (Easy ball, the cheats, Ballworld,
the camera's follow speed, the latch) will later show a "MODIFIED" mark on the HUD and the pause screen.

Solo's Cheats window (Esc, **Game**, **Cheats**) changes the same `[solo]` cheats as **OPTIONS**, at once. Each one
stays off until the player turns it on. Opening the window changes nothing.

## Milestones

| # | Milestone | Content | Checks | Status |
| --- | --- | --- | --- | --- |
| 1 | Honest defaults | G1, G2, G3, G6, G7. Solo's own settings. In the one-player sessions, the free camera is off and the D-pad reaches the game | `make regress` at 0 differences. A standalone weemitt's `settings.ini` full of cheats leaves solo's game as it is. File 2 is kept at a solo start. `make menu`, `make solosave` and `make cheats` pass | Done |
| 2 | Console input and picture | G5, G9, G8, G10, G12, and G11. Each old behavior stays as an option | A mapping unit test. A press at frame N moves the glove at N+1. No sound underruns in 10 minutes | Done |
| 3 | Console boot | G4: the logos, the fly-through, the title menu and the attract demos in solo. The skips become options | `make solosave` and `make menu` reach Options and Hi Scores. A demo plays after 600 idle frames | Done |
| 4 | Accuracy clean-up | G19, G22. Update `weemitt/docs/n64-comparison.md`. List G20's guards in the wiki | `make regress` at 0 differences with flushing on | Done. The baseline moved to the commit that turned flushing on |
| 5 | Console measurements | A timing strip in the practice ROM, measured on an EverDrive and a cartridge | The strip agrees with the practice ROM's frame log | |
| 6 | Console timing | G13, G14, G15, G18, from the measurements. Instant loads become an option | A level against a console capture, within one frame for each load **[measure]** | |
| 7 | Draws and lag | G17, then G16, behind a "console frame pacing" setting with its own baseline. Moving a baseline needs the owner | The first 60 frames of each level match the strip log | |
| 8 | PRACTICE, first pass | The menu entry. Warp, reset, savestates, HUD, frame advance, slow motion. The one-player tools move here | A new `tests/rom/practice.c` (`make practice`) | Done |
| 9 | STUDIO entry | The studio's windows for STUDIO only: state files, routes, the Input window | weemitt's studio self-test from the entry | Done |
| 10 | PRACTICE, second pass | Trainers, Inspect, the ghost, RNG tools, best times, the save editor, the lag counter | A test for each tool that can be automated | Done |
| 11 | PRACTICE as the practice ROM | The practice ROM's menu on the four C buttons, its pages, quick actions, bindings, HUD, ten slots and input recordings | `make practice`, the menu's unit test, the `practice` round of `make menu` | Done |

Milestones 1 to 4 need no console. Milestones 5 to 7 wait for the owner's captures. Milestones 8 and 9 can run
alongside them.

## What milestone 1 changed

- **Solo's own settings.** g64coopdx's `settings.ini` keeps the settings that change solo's game in a `[solo]`
  section: `solo_easy_ball`, `solo_ballworld`, `solo_camera_follow`, `solo_infinite_lives`, `solo_infinite_health`,
  `solo_unlock_all`, `solo_level_select`, `solo_pause_cheats`, `solo_record_input`, `solo_chosis`, `solo_models` and
  `solo_free_camera`. weemitt's own names for them are not read, also when the file started as a copy of weemitt's
  (`settings_load` in `weemitt/src/port/settings.c`).
- **Each solo start takes them again** (`apply_logic_settings` in `weemitt/src/port/platform.c`). An online game in
  between sets its own.
- **SINGLEPLAYER, OPTIONS** on the start screen shows every one of them, off by default, in its pages **GAME** and
  **CHEATS** (`PAGE_SOLO_GAME` and `PAGE_SOLO_CHEATS` in `weemitt/src/port/g64launcher.cpp`).
- **The pause cheat list** is off by default in g64coopdx. weemitt's own default stays on.
- **CHOSIS** is the option `solo_chosis`. With it on, an empty file 2 becomes CHOSIS. A file 2 with the player's own
  game is never changed (`G64SoloFillSave` in `weemitt/src/game/g64solo.c`). The save file's reader for LEVEL SELECT
  and CHEATS follows the same rule (`g64_slots_read` in `src/client/soloslots.c`).
- **The glove and ball** are the game's own in solo, unless `solo_models` is on (`g64_launcher_solo`).
- **The studio's timeline** is off in solo. The self-test and `--load-state` keep it.
- **Record input** records solo only, from its start to its end.
- **The free camera** is off in the one-player sessions, unless `solo_free_camera` is on. With it off, the D-pad
  and C-left and C-right reach the game as on the console.

The pull from the standalone weemitt (`weemitt/SOURCE`) also brought "Original (no blending)" (`PHYSICS_FIXED`),
which milestone 2 needs.

## What milestone 2 changed

Solo's input, picture and sound start as the console's. Each old behavior is a row of **SINGLEPLAYER, OPTIONS,
GAME** (`R_CONSOLE_` in `weemitt/src/port/g64launcher.cpp`), kept in `settings.ini`. The one-player sessions and the online
game keep the online game's behavior.

| Gap | Solo's default | The option, and its key | Where |
| --- | --- | --- | --- |
| G5 | A tap shorter than a frame is lost, as on the console | `SHORT TAPS` `YES`, `solo_short_taps` | `keepTaps` and `tapPending` in `weemitt/src/port/platform.c` |
| G9 | The N64's octagon gate | `STICK` `ROUND`, `solo_round_stick` | `weemitt/src/port/stickgate.c`, `settings_stick` |
| G8 | No blending: each drawn frame is the game's last frame, held by VSync | `BLEND FRAMES` `YES`, `solo_blend`; also `Blend frames` in the `Esc` menu's `Graphics` | `fixedRate` in `main` in `platform.c` |
| G10 | 25 to 75 ms of sound delay | `SOUND DELAY` `LONG`, `solo_long_sound` | `soundout_short` in `src/client/soundout.c` |
| G11 | The game's own volume and pan | None: solo always has it | `soundtable_oneshot_mix`, `g64_sound_game_mix` |
| G12 | Off | `CONSOLE PICTURE` `YES`, `console_picture` in `[image]`; also `Console picture` in `Graphics` | `gfx_render_console` in `weemitt/src/gfx/gfx_render.c` |

- **The stick (G9).** A pad's stick goes through the gate: 80 straight, 70 on each axis at a diagonal
  (`STICK_GATE_STRAIGHT`, `STICK_GATE_DIAGONAL` in `stickgate.h`) **[measure]**. A raw adapter's axes are scaled,
  then cut to the gate. The keys give the gate's corner at a diagonal. `tests/net/stickgate_test.c` measures a full
  diagonal: 57, 57 (length 81) round, 70, 70 (length 99) with the gate. The round mapping is exactly the old one.
- **The taps (G5).** Only the window's tap latch (`tapPending`) changes. The game reads its controller once per frame
  in both cases.
- **The press (G8).** `tests/rom/console.py` (`make console`) moves the stick at frame N. The game reads it at the
  start of frame N's update. The glove has its speed in frame N+1's update, and its place changes in frame N+2's.
  The headless game, which has no window loop, gives the same frames: the window adds no frame. The old behaviors
  give the same frames too. Blending changes only the picture: with the console defaults no drawn frame blends two
  game frames (`G64_TEST_DRAW_LOG`), and with `BLEND FRAMES` they do. Each drawn frame then shows the latest game
  frame, which the graphics step drew before the game step ran, as the console's threads do **[unverified]**. With
  blending on, the picture was up to one frame later.
- **The sound (G10).** The device's buffer is 256 samples (about 12 ms) in every game. The sound library makes sound
  in frames of 1104 samples (50 ms), as the console's does. In solo the player keeps one frame and the device's
  buffer ahead of the device (62 ms): a sound comes 12 to 62 ms after the game asked for it, and the device's buffer
  adds 12 ms. When the game's thread falls behind, the device's thread runs the player for one more frame (a refill).
  Online games keep about 200 ms in all. `G64_TEST_SOUND_LOG=1` logs the underruns, the refills and the measured
  delay once a minute. `make console` plays 10 minutes of solo with SDL's dummy driver on Linux. It needs 0
  underruns and every delay under 150 ms. A real device, and Windows, are **[measure]**.
- **The game's own mix (G11).** `PlaySample`, `PlaySampleRadius` and `UpdateContinuousSample` in
  `weemitt/src/game/sound.c` give the sound table the volume and pan they worked out with the game's camera at the
  call. Solo plays those. The online game still mixes for each player's camera at each window frame. The game's logic
  doesn't change: the table lives outside the game's memory.
- **The console picture (G12).** 240 lines, as many pixels across as the window's shape gives (320 at 4:3), no
  multisampling, and the N64 texture filter. On the way to the window a shader applies, from public descriptions of
  the hardware: the RDP's 4 x 4 "magic square" dither to 5 bits a channel, the VI's dither filter (each pixel takes the
  average of the pixels around it that are within one step), and the VI's horizontal blend. It is off by default: the
  doc's list of defaults doesn't hold the picture, and the setting is shared with online games. It changes only this
  machine's picture.
- **Tips.** The game's tips show the player's own keys and buttons in place of the N64's pictures
  (`G64TipLabels` in `weemitt/src/game/g64hide.c`, from `input_label`). The stick shows as the movement keys, such as
  `WASD` or `ARROWS`. An N64-style pad and the console picture keep the N64's pictures. Online, only view draws change.
- **The file name.** On solo's name screen the keyboard types: letters, digits, `Backspace` and `Enter`
  (`G64SoloType` in `weemitt/src/game/g64solo.c`, `WaitNameScr` in `weemitt/src/game/frontend2.c`). The stick still
  works. `Backspace` on an empty name is B. Typing is off while the studio records input: the recording would not
  hold the typed keys.

Open, for the owner's console measurements:

- The stick gate's values (80 and 70) **[measure]**.
- The sound delay on the console, against 25 to 75 ms here **[measure]**.
- The press to picture time on the console, in frames, against the frames here **[measure]**. VSync's hold was
  not checked under Xvfb, which has no VSync.
- The device's buffer of 256 samples also applies online. It was tested with SDL's dummy driver only.
- G11 has no test of its own. Solo's sound was heard only through the dummy driver.
- The dither filter and the horizontal blend, against a capture **[measure]**.
- The tips' glyphs for L, C-up and C-down are worked out from the font's order **[unverified]**.

## What milestone 3 changed

- **Solo shows the console's boot (G4).** `CONTINUE` and `NEW GAME` start as the console does at power-on: the
  logos, the fly-through, then the title menu. Its START, PRACTICE, OPTIONS (with CREDITS and HI SCORES) and TIME
  TRIAL are the game's own. After 600 idle frames on the title menu, the game plays its attract demos. The program
  no longer runs the boot unseen with Start pressed (`platform.c`, after `port_game_init`).
- **The skip is an option.** `SKIP TITLE` is the first row of **SINGLEPLAYER, OPTIONS, GAME**, off by default. It is
  `solo_skip_boot` in `settings.ini`'s `[solo]` section (`PORT_SET_SOLO_SKIP_BOOT`). With it on, solo starts at the
  file select as before (`G64SoloBoot` in `weemitt/src/game/g64solo.c`).
- **CONTINUE and NEW GAME** press their file and NEW GAME once the file select takes input, with or without the
  boot. With the boot, the player gets there with the title menu's START. CHOSIS fills file 2 in `RunGameInit`, as
  before.
- **The way back.** With the boot, B on the file select and QUIT GAME in the pause menu go to the game's title menu,
  as on the console. `Esc`, `Game`, `Leave` goes back to the start screen. With `SKIP TITLE`, both go back to the
  start screen, as before.
- **Not changed.** The one-player sessions (LEVEL SELECT, CHEATS, LOAD PACK) and online games start from the
  power-on state as before. An Archipelago run still starts at the file select.
- **The log** names what the game shows in solo (`G64SoloShows`): the logos, the fly-through, the title menu, the
  options, the high scores, the file select, a demo, a game. `tests/rom/solosave.py` follows the boot with it. It
  goes from the title menu to a demo 630 frames later (600 frames and the fade), then to OPTIONS, HI SCORES and
  CONTINUE's file. NEW GAME and CHOSIS work after the boot, and B on the file select goes back to the title menu.
  `tests/rom/menu.py` checks that NEW GAME shows the boot, and that `SKIP TITLE` is kept and skips it. The older
  runs of `solosave.py` turn on `SKIP TITLE`.
- **The game's screen numbers** in its title menu: 1 the title menu, 2 the file select, 3 the options, 4 the high
  scores, 6 the credits, 11 PRACTICE's start and 12 TIME TRIAL's.

## What milestone 4 changed

- **Tiny floats are flushed (G19).** The game's code flushes
  results below the smallest normal float to 0, as libultra sets the console's FPU to do. It covers the game's
  steps in `weemitt/src/port/frame.c` (`port_fpu_enter`, `port_fpu_leave`), the rollback core's `step` and `event`
  (`src/rollback/engine_game.c`) and the brute forcer's engine (`weemitt/bruteforce/engine/split.c`). Without the
  It is on by default. `G64_FLUSH_DENORMALS=0` in the environment turns it off. Every machine in an online game must
  have the same setting.
- **The baseline moved.** Flushing changed 48 of the 49 regress runs against the old baseline. The cause is tiny values in
  the PC's game that the console makes 0: a collision speed, the camera's speed, the glove's turn. In 5 runs the
  camera's path changes. The brute forcer's sync test in mupen64plus agrees with the flushed game when the emulator
  flushes too. No console was measured. The owner chose to flush by default. `BASELINE_REF` in
  `weemitt/tools/regress.py` now names the commit that turned it on, and `make regress` records the new baseline
  when the old one was made from another commit. The brute forcer's sync test runs the engine without flushing,
  as the emulators it compares with don't flush.
- **The comparison (G22).** `guMtxL2F`, `guMtxF2L` and `guMtxCatL` match the ROM. `guLookAt`, `guLookAtHilite`,
  `guPerspectiveF` and `spScale` differed. They feed only the picture, but their output is in the game's memory.
- **The camera math follows the ROM (G22).** `guLookAtF`, `guPerspectiveF` and `spScale` in `weemitt/src/port/`
  now compute as the ROM's code does. The C library's `tan` is no longer used. The picture changes by single pixels
  on edges, seams and sprites. The game's traces don't change. The owner chose to move the baseline again:
  `BASELINE_REF` now names the commit with this change. `guLookAtHilite` still writes no highlight data.
- **Both are written up** in `weemitt/docs/n64-comparison.md` ("Tiny floats", "The camera and screen math").
- **The guards (G20)** are listed in `docs/guide/Singleplayer.md` ("Where a console would crash").
- **Found on the way.** In `UpdateGaribs` (`weemitt/src/game/collect.c`), `ballDistance` and `handDist` can be
  read before they are set, with one player. In levels 27, 29 and 41 of the regress runs one of them is a NaN.

## What milestone 8 changed

- **The menu.** `SINGLEPLAYER` has `CONTINUE`, `NEW GAME`, `PRACTICE`, `ARCHIPELAGO` and `OPTIONS`. `PRACTICE` is a
  page with `LEVEL SELECT`, `CHEATS` and `LOAD PACK`. The first page keeps its six bars, so `PRACTICE` is a row of
  `SINGLEPLAYER` and not a bar of the first page. The game's title menu has its own `PRACTICE`. The guide tells them
  apart (`docs/guide/Practice.md`).
- **Where the tools work.** Only in the one-player sessions: `PRACTICE`'s three, and MODS's `PLAY`, which is the
  same session as `LOAD PACK` (`netplay_practice` in `src/client/netplay.c`). Solo (`CONTINUE`, `NEW GAME`) has none of them, and stays as milestones 1 to 3 made it.
  Online games have none either.
- **Every tool is a session event.** Save, load and reset are cheat requests with three new ops:
  `G64_CHEAT_RESTART`, `G64_CHEAT_SAVE_STATE` and `G64_CHEAT_LOAD_STATE` (`src/client/cheats.h`). The host takes
  them only with `g64_ihost_set_practice` on, and only for the asking player. A reset is a cheat send to the level's
  own start. Save and load run at the event's frame, on the host's and the client's game alike.
- **Savestates.** Four slots for each side, in `src/rollback/engine_game.c` (`rb_engine_slot_save`,
  `rb_engine_slot_load`). A slot is the engine's whole state, tagged with its level. It loads only in that level.
  After a load the host sends its per-level values again (`resend_after_load` in `src/client/instances.c`). The
  slots end with the session.
- **Frame advance and slow motion.** A gate in front of the host's tick and the client's step
  (`g64_practice_gate` in `src/client/practice.c`). It holds whole frames, as the pause menu's stop does. The game's
  logic for a frame is the same.
- **The HUD.** `G64PracticeHud` in `weemitt/src/game/g64players.c` reads the glove, the ball, `levelFrames` and
  the frames run. `draw_practice_hud` in `weemitt/src/port/menu.cpp` draws it.
- **The controls.** The pause menu's `Practice` list, and the `Esc` menu's `Game`, `Practice`. Quick keys are the
  stick held straight plus a D-pad press (`g64_practice_quick_input`). The speedrun almost never uses the stick.
  Normal play doesn't make them. The press and the stick don't reach the game until they are let go. The guide's
  Practice page has the table.
- **Non-stop.** A load counts as a cheat for a pack's script (`count_cheat`), so a Non-stop run with a load is
  marked. Saves, resets, frame advance and slow motion don't count.
- **The test.** `tests/rom/practice.c` (`make practice`): the quick keys, a host without practice that refuses, a
  save and a load with the same hash on each frame after, a warp, a load refused in another level, a reset, frame
  advance, steps and slow motion. Linux and Wine print the same.
- **Still open.** The slots aren't kept after the session. The HUD's setting isn't kept in `settings.ini`. A held
  step doesn't repeat. Each slot holds the state twice, once for the host and once for the client.
- **For the owner.** On the keyboard, `W` `A` `S` `D` are the stick and `T` `G` `F` `H` the D-pad. A player who walks
  with `W` and taps `T` resets the level. Quick keys could be limited to a controller.

## What milestone 9 changed

- **The menu.** `SINGLEPLAYER` has `CONTINUE`, `NEW GAME`, `PRACTICE`, `STUDIO`, `ARCHIPELAGO` and `OPTIONS`. The first
  page keeps its six bars. `STUDIO` starts a game at once (`R_STUDIO` in `weemitt/src/port/g64launcher.cpp`,
  `g64_launcher_studio`). The guide has a page for it (`docs/guide/Studio.md`).
- **What STUDIO starts into.** The game at power-on: the logos, the fly-through and the title menu, as weemitt's
  studio started without `--level`. The timeline's first frame is power-on, and a route saved there names `power-on`.
  The studio's **Start a level** window is the level choice: it starts a new timeline in the level, and its routes
  name `level N`. A level page on the start screen was not needed.
- **STUDIO's game.** The settings that change the logic are the console's: no held cheats, no pause cheat list, the
  game's own ball controls, no Ballworld, the camera's own follow speed, and the boot shown. The EEPROM starts empty
  and is never written, as weemitt's studio kept its save in memory. Solo's save file, CHOSIS and solo's options
  don't take part. A route then plays the same on every machine. The input is weemitt's studio's: the console
  options of milestone 2 (the taps, the octagon stick, no blending, the short sound) are solo's only. The sound is the
  studio's: it plays while the timeline plays forward.
- **Where the tools work.** One switch, `menu_studio` (`weemitt/src/port/menu.cpp`), is on in STUDIO only. It shows
  the studio's bar, its windows (Points and search, Input, Start a level, States), the `Esc` bar's `Studio` menu, and
  turns on the pause chord and the timeline's keys (`studio_poll` in `platform.c`). Solo, the one-player sessions,
  Archipelago and online games have none of them. A window run with `--load-state` turns it on too.
  `menu_tools_hidden` stays 1: the developer tools stay hidden in STUDIO.
- **STUDIO's Esc bar.** `Settings`, `Game` (only `Leave`), `Studio` and `Log`. STUDIO has no Cheats window: a cheat
  changes the logic, which the timeline's recorded input would not replay.
- **Labels only.** The studio's hint lines (the bar's control line, the States and Start a level paragraphs, the
  search's input limits tooltip) don't show in g64coopdx. The guide has the controls.
- **The way back.** `Leave` ends STUDIO: the pause, the points and a running search end with it (`studio_end` in
  `weemitt/src/port/studio.c`). A new timeline (`studio_started`) keeps nothing of the one before: its states, its
  points, its pause and its origin. Before, a second start kept the old timeline's states after frame 0.
- **The self-test from the entry.** `WEEMITT_STUDIO_SELFTEST=1` in a window run checks the timeline at the
  program's end, as the self-test without a window does: STUDIO from the start screen, or a game from the options
  that isn't online. With `WEEMITT_QUIT_FRAMES` and `WEEMITT_INPUT_SCRIPT` it plays a set number of frames. The
  program exits with 1 when a jump fails.
- **Two fixes the self-test found.** The window wrote to the game's data outside the updates, and a seek didn't:
  - `port_game_cut` keeps the frame before in the game's data. The window now uses its own copy (`online_cut`,
    `WINDOW_CUT` in `platform.c`), as the online game already did. Only the blend of the picture depends on it.
  - The timing bars' scale (`port_debug_timer_scale`) was set every window frame. The timing bars are a developer
    tool, hidden in g64coopdx, so the window no longer sets it.

  Both change the hash of the game's memory in a window (solo's `G64_TEST_HASH`), not the logic. `make regress` runs
  without a window and is not changed.
- **The test.** The `studio` round of `tests/rom/menu.py` (`--only studio`): STUDIO from the bar with the self-test
  through 1500 frames of an input script, with 0 failures and the exit code 0. Then STUDIO opens the `Esc` menu with
  every studio window asked for (`G64_TEST_STUDIO_WINDOWS`): the bar and the four windows draw, and the bar has
  `Studio`. The C buttons pause the timeline, and `Game`, `Leave` goes back while paused. NEW GAME after it: the same
  windows asked for draw none, the bar has no `Studio`, the C buttons pause nothing, and solo runs on to its leave.
- **For the owner.** STUDIO takes weemitt's studio's input: the round stick and the taps shorter than a frame. Solo's
  console input (the octagon stick) could be STUDIO's too. The developer tools (collision, object names, the logic's
  pause) stay hidden in STUDIO; weemitt's studio had them.

## What milestone 10 changed

- **Where the tools work.** Only in the one-player practice sessions (`netplay_practice()`): PRACTICE's LEVEL SELECT,
  CHEATS and LOAD PACK, and MODS's PLAY. Solo, STUDIO, online games and Archipelago have none of them.
- **The lag counter.** It counts this machine's late frames in a try: the window's extra game frames after a stall,
  and the frames that the window's limit of a quarter second dropped (`g64_practice_lag_window` in
  `src/client/practice.c`). It counts nothing while the game is stopped, held by frame advance or slowed. The
  console's own lag frames (G16) are not measured.
- **Tries.** A new instance is a new try: a reset, a warp, a level's end. The client keeps its last three tries
  (`practice_new_try` in `src/client/netplay.c`). A load, frame advance, a step, slow motion, a checkpoint, a cheat,
  a random number rule other than Normal or a scale other than 1 marks the try modified (`practice_mark`).
- **Best times.** The host's reference game reads each level's end in `host_on_final` (`src/client/instances.c`). A
  cheat's exit does not count. The time is `player.levelFrames` (`G64PracticeLevelTime`), the game's own timer at 20
  a second. The client finds the try by its instance and keeps the time when the try wasn't modified and is faster.
  The file is `practice-times.txt` next to `settings.ini`, one line per level and pack (`src/client/practicefile.c`;
  the test `tests/net/practicefile_test.c`, the fuzz target `make fuzz-practicefile`).
- **The ghost.** The client records the glove's place at each frame of the try from the view. A new best saves it
  as `practice-ghost-LL-HASH.bin` (the level, and a hash of the pack's name). A later try of the level draws it as
  a see-through glove with ImGui (`draw_practice_ghost` in `weemitt/src/port/menu.cpp`). It never touches the game's
  memory: the game's hash is the same with and without it.
- **The random number tools.** The new cheat op 11 (`G64_CHEAT_RNG`) carries an action: Normal, Hold, Level start or
  One call. The game takes the seed at the event's frame (`weemitt/src/game/g64practice.c`). Hold puts the seed back
  at the start of each frame (`G64PracticeFrame` in `game_update`). Level start replaces the seed that `SeedRandom`
  sets at each level's start (`G64PracticeSeed`). The rule is in the game's data: a load keeps it, and its hash is
  in `game_hash` (0 while Normal). The host reads the rule from its reference game, keeps it for the session and sends
  it to new instances in the start record and the move message (`G64_MOVE_RNG`). The move's new length and op 11 raise the session's
  protocol to 27. After a load the host sends it
  again as action 4, which only the host may queue. `g64RandomCalls` in `maths.c` counts the calls since the level
  started. It is outside `port_ram`: the logic is unchanged and `make regress` stays at 0 differences.
- **Inspect.** The Esc menu's window reads the view's game once per window frame (`G64PracticeInspect`): the glove,
  the ball, the camera, the random numbers, and the 8 nearest actors from a bounded walk of the actor list.
- **The HUD.** New lines: `LAG`, `RNG`, `BEST`, `LAST` and `MODIFIED`.
- **Trainers.** Two drills for ball tricks, L mash and MBZ-L. Their design follows the practice ROM's trainers of the
  same names. They read the game after each update's logic (`G64PracticeTrainerStep`, called after `GameStep` in
  `weemitt/src/port/frame.c`) and write only their own state, which is in the game's data: a load and a rollback take
  it back with the frame. The game never reads it, and it is not in the hash. `make regress` stays at 0 differences.
  The window draws the result top right when the Esc menu's `Trainers` is on (`draw_practice_trainers`). The test
  plays both drills from Atlantis 2's start, where the glove holds the ball: an L mash every 2 frames is `GOOD` and
  reaches 15.25, one every 4 frames is `SLOPPY`. An MBZ-L with L on time reaches 10.33, and one frame late 8.91.
- **The save editor.** The Esc menu's `Save file` window, in a practice session, sets a file's level and all-garib
  bits in solo's save file (`eeprom-solo.bin`). It reads with `g64_slots_read` and writes with the new
  `g64_slots_set` (`src/client/soloslots.c`), which changes only the file's two words and its checksum, and refuses
  CHOSIS, an empty file, a damaged file and another cartridge's file (tests/net/soloslots_test.c, `make
  fuzz-soloslots`). The first write since the session's start keeps the file as it was as `eeprom-solo.bin.bak`.
  A LEVEL SELECT or CHEATS session now writes back only the bits it gained since its start (`single_write_back` in
  `src/client/netplay.c`). Before, it wrote back everything it started with, and an edit of its own file would have
  been undone. Step 9b of tests/rom/solosave.py (`make solosave`) takes a level away during a session and checks the
  file after its end. The save editor writes the file directly, with no cheat op: the file is solo's, not the
  session's game.
- **The end of a session.** `game_end` puts the random number rule back to Normal. Solo and STUDIO use the same
  game data next.
- **Tests.** `make practice` (`tests/rom/practice.c`) adds the random number tools with a load, a reset and a warp,
  the level's end as the host sees it, and the lag counter's arithmetic. The `practice` round of `tests/rom/menu.py`
  adds a window run twice in the same folder: the lag from a stall (`G64_TEST_STALL`), a new best written to its
  files, the ghost on the screen in the next run with the same game hash at a frame, an equal time that is no best,
  Inspect (`G64_TEST_INSPECT`), and a run with a save and a load that ends modified and leaves the times file as it
  was.

## What milestone 11 changed

- **The menu.** The four C buttons on controller 1 open and close the practice ROM's menu. The keyboard's `I` `K`
  `J` `L` are the C buttons. The menu engine is a port of the practice ROM's own code (`src/client/prmenu.c`): its
  pages, rows, the help line at the bottom, rows that need A held, the repeat of a held direction, and the place it
  reopens at. Its pages are in `src/client/prmenus.c`. Its font is the practice ROM's 5 by 7 font.
- **The drawing.** The client builds a list of boxes and text at 320 by 240 (`pr_draw` in `prmenu.h`). The window
  draws it with ImGui over the game's picture, in a 4:3 box (`draw_practice_menu` in `weemitt/src/port/menu.cpp`).
  The menu, the HUD and the messages are drawn on this machine only. They never touch the game's memory.
- **The quick actions and the bindings.** `src/client/prbind.c` reads controller 1 and controller 2 before each
  frame is sent (`pr_input_frame`). The defaults are the practice ROM's: the stick held up, down or left, with a
  D-pad press. A binding's buttons are taken out of the input that the game gets. The game only sees confirmed
  input, so this is the same on every machine that plays the frame. Controller 2 comes from the debug pad's
  device (`practice_pad2` in `weemitt/src/port/platform.c`).
- **What it replaces.** The bindings replace milestone 8's quick keys. The pause menu's `Practice` row opens the
  new menu in place of milestone 8's list. Milestone 13 removed the list and `g64_practice_quick_input`.
- **The settings file.** The console's SD card and Controller Pak become `practice-settings.txt`, next to
  `settings.ini`. Its first line is `g64coopdx practice settings 2`. A file of version 1 reads with its timer off: the timer was on at first then. It holds the HUD and its places, the bindings,
  the ball controls and the menu's look. Its reader checks every line and every value
  (`tests/fuzz/prsettings_fuzz.c`, `make fuzz-prsettings`).
- **What changes the game goes through the session.** Lives, health, garibs, a power-up and the ball controls are
  the new cheat op 12 (`G64_CHEAT_PRACTICE`). The host checks each value (`g64_practice_value_ok`). The game sets
  them at the event's frame (`G64PracticeSet` in `weemitt/src/game/g64cheats.c`). The ball controls' choice is in
  the game's data and in `G64PracticeHash`.
- **Ten slots and recordings.** The engine has 11 slots (`RB_ENGINE_SLOTS`): ten for the menu and one for the
  recording. Op 13 (`G64_CHEAT_SAVE_AT`) and op 14 (`G64_CHEAT_LOAD_AT`) carry a slot and the low 12 bits of a frame.
  The host puts them first on that exact frame, as a save or a load. It drops one whose frame has passed. A
  recording asks for a save a few frames ahead, then records the inputs that the client sent from that frame. A
  playback asks for a load at a frame, then sends the recorded inputs in place of the controller's from that frame.
  The client checks the engine's save and load counts once the frame is confirmed. The playback is input like any
  other, so the game stays exact.
- **The protocol.** The new ops raise the session's protocol to 28.
- **What stays on this machine.** The menu's hold of the game (`Pause game in this menu`) uses the same frame gate
  as frame advance: the client sends no frame while it holds. The mutes, the menu, the HUD, the messages and the
  settings file are local.
- **The pause menu.** Its `Practice` row now closes the pause menu and opens the practice menu
  (`practice_open` in `src/client/netplay.c`). Nothing else in the pause menu changed.
- **Left out.** Moon jump, noclip, the camera speed and the free camera: they would need new game hooks. The SD
  card's other files, the Controller Pak, the early title menu, the demos, the difficulty from the title, the instant
  reset, the controller display, the full-game timer, the memory views, the collision view, missed taps, the timing
  strip, chaos inputs and the other trainers. The input history is drawn as lines of button sets and their frames (`prh_history`), not as the practice ROM's picture.
- **Tests.** `tests/net/prmenu_test.c` (`make test`, also under Wine) drives the menu, its navigation, holds,
  repeats, the reopen, every default binding, a rebind on controller 2, the settings file and the draw list.
  `make practice` adds slot 10, a save at a frame, a recording played back with the same hashes on each frame, a
  frame that has passed, lives, garibs, health, a power-up and both ball controls. The `practice` round of
  `make menu` opens the menu with the four C buttons, moves in it, saves, reopens where it closed, records and plays
  back.

## What milestone 12 changed

Milestone 12 adds most of the practice ROM's tools that milestone 11 left out.

- **The game's tools.** Moon jump, noclip, the camera's speed, chaos inputs and set action are new values of cheat
  op 12 (`G64_CHEAT_PRACTICE`): `G64_PRACTICE_MOON` to `G64_PRACTICE_BALL_STATE` in `src/client/cheats.h`. The host
  takes them only in a practice session, and only from the player for themselves (`practice_op` in
  `src/client/instances.c`). The game keeps their state in `weemitt/src/game/g64prtools.c`. It is a port of the
  practice ROM's `noclip.c`, `camspeed.c`, `chaos.c` and `setaction.c`. Their state is in the savestate, and
  `G64PracticeHash` has it while any tool is on.
- **Where they act.** `G64PracticeGameInput` changes the player's input in `step_game` (`src/rollback/engine_game.c`)
  before the frame runs: moon jump takes L, noclip hides the buttons and the stick, chaos adds, drops and nudges.
  `G64PracticeToolsFrame` runs at the start of each frame from `G64PracticeFrame`. The camera's speed runs after
  `MoveCam` in `weemitt/src/game/main.c`. Chaos takes its own random numbers. It never calls the game's `Random`.
- **Controller 2's L.** The client marks it in the input with bit `0x0040` (`G64_PRACTICE_PAD2_L`), which no N64
  button uses. The game takes the bit out of every player's buttons, in every session. Only moon jump reads it.
- **The menu's modes come back.** The client compares the menu's moon jump, noclip, camera speed and chaos with the
  game's (`G64PracticeTools`) once a frame, and asks for the difference (`pr_tools_frame`). A reset, a new instance
  or a load of a state made without them gets them again. Chaos is off while recording, as on the console.
- **Pokes.** Cheat op 15 (`G64_CHEAT_POKE`) has a longer request and event: they carry a RDRAM offset and a value.
  The modes are a write now, freeze, random bits, a flipped bit every period, one flip now and the end of one or all
  pokes. `g64_poke_ok` checks the size, the alignment, the value and that the whole poke is inside the game's 8 MB.
  The parser and the host both run it, and `tests/fuzz/cheats_fuzz.c` holds them to it. The game has 8 poke slots.
  A flip in an actor (the glove's, the ball's or one of the level's) keeps off the actor's pointers: on the PC, a
  pointer outside the game's memory stops the program.
- **The memory view.** Inspect's `Memory` and its pokes page are a port of the practice ROM's `memview.c`
  (`src/client/prmemview.c`). The view reads a copy of the game's memory that the client takes after each frame
  (`pr_memory_snapshot`). An edit in place, a watch made into a poke and each poke's change are requests.
- **The free camera.** It is this machine's view only (`pr_free_view` in `src/client/netplay.c`), a port of the
  practice ROM's `freecam.c`. Controller 2's stick comes from `practice_pad2` in `weemitt/src/port/platform.c`. It
  moves 20 times a second, as the game reads its controllers.
- **Display only.** The controller display, the full-game timer and its splits, and the watch list are drawn into the
  practice draw list. The full-game timer counts the console's retraces of each frame that runs. Its splits by
  crystal read the save's crystals (`G64PracticeCrystals`). Their places are in `practice-settings.txt`, with the
  splits.
- **Closer to the console.** Each trainer's row is its own switch (`netplay_practice_trainer_rows`). Lives and
  health change at once. The cheats change once the game runs again: at once when the menu doesn't stop the game,
  else when it closes.
- **The protocol.** The new values and op 15 raise it to 30. 29 is left for another change.
- **Not on the PC, and why.**
  - The SD card and the Controller Pak: the settings, best times and ghosts are already files on the PC.
  - The early title menu and the game's demos: a practice session starts in a level from the session's start,
    without the title screen. The demos would need the game's attract mode inside a session.
  - The `instant` reset: a reset is already a new instance built from the level's start.
  - `Controller 2: debug controls`: controller 2 already has its own bindings. The console's debug controls are the
    game's own leftovers.
- **Not done yet.**
  - Files of the savestate slots and of the recording. A slot's state loads only in the same build, so these files
    would hold for one version only.
  - `Difficulty (from the title)`: a practice session takes the save file's difficulty.
  - `Fog`, `Hide objects`, the collision view, the frame log and `Spawn actor`: they need new hooks in the renderer
    or in the game's actor code.
  - Missed taps and the timing strip. In a practice session the window keeps a tap shorter than a window frame
    (`keepTaps` in `weemitt/src/port/platform.c`). Taps are then missed less often than on the console.
  - The trainers Line keeper, Moon Pound aim, Boss windows and Wall clip, and the trainers' log.
- **Tests.** `make practice` sends every new value and pokes to a host without practice, and to a host with cheats
  but without practice, and checks that nothing changes. It checks the poke's message and event with good and bad
  fields. Then moon jump (stick up with L, and the mark), noclip and its end, the camera's speed in the hash, chaos,
  a set action, a ball state, a write, a freeze that holds against a change of lives, its end, random bits, flips in
  a range, in the glove's actor and in a level's actor, the end of all pokes, and a reset that starts with the tools
  off. A forged mark changes no hash in a session without practice. `tests/net/prmenu_test.c` walks the new rows
  and the memory view's keys. The `practice` round of `make menu` turns noclip on and off from the menu, turns
  moon jump on and checks that it comes back after a reset, starts the free camera, opens the memory view, and
  freezes a word with Z that comes back after a reset.

## What milestone 13 changed

Milestone 13 adds the rest of the practice ROM's tools that milestone 12 left out, but three trainers.

- **The old Practice list is gone.** The pause menu's Practice list and `g64_practice_quick_input` (milestone 8's
  quick input) are removed. The four C buttons open the practice menu, and its bindings are the quick actions.
- **Fog and Hide objects.** `weemitt/src/game/g64prview.c` is a port of the practice ROM's `hide.c`. The switches are
  set right before a view draw (`pr_view_set` in `src/client/netplay.c`). The hidden kinds' code still runs: only
  their drawing commands become no-ops. The load after the view draw puts the game's statics back. The counts of
  what was hidden are read right after the draw (`pr_view_told`).
- **The collision view.** `weemitt/src/game/g64prcoll.c` reads the level's collision faces, the platforms' faces, the
  glove's and the ball's contacts and the spheres, in the view's game. The client owns its buffers. The renderer
  draws them as debug triangles and lines (`gfx_debug_tris` in `weemitt/src/gfx/gfx_debug.c`), with the near plane
  clipped. Face info casts a ray from the picture's center.
- **Show missed taps.** The console reads the controller once a game frame. A tap that starts and ends between two
  reads never reaches the game. The window keeps such a tap until the next frame (`keepTaps`), so the game gets it.
  The client counts these taps (`netplay_practice_taps`): a press and its release that both came between two game
  frames. A press, a release and a press again within one frame isn't seen: the button is down at the frame.
- **The timing strip.** The band has the practice ROM's layout, and `tools/stripdecode.py` reads it. Some of its
  fields mean something else on the PC:
  - `vi` is the count of drawn frames, `cpu` is 0
  - `msgs` and `reads` are the game frames run
  - `frameCount2`, `frameCount` and `dispFrameCount` are the game's
  - `swaps` is the drawn frames with a new game frame, `shown` the low byte of `dispFrameCount`
  - `level`; `mode` with the activity bit (a frame that ran, or one that waited)
  - `levelStarts` is the tries
  - the queues, `missed` and `cost` are 0; the rate and the text bit are the game's
  - the flags are a message on screen, frame advance and the menu
- **The frame log.** The client records the pad and the glove's state of each new game frame (`pr_frame_log_step`).
  The glove's state comes from the view before (`G64PracticePadState`).
- **Difficulty.** Practice value 11 (`G64_PRACTICE_DIFFICULTY`) sets the difficulty of the save in play. The client
  compares the menu's choice with the game's once a frame, as for the tools. The save file on the PC is not written.
  The practice ROM sets it only for a warp from the title.
- **Spawn actor.** Practice value 12 (`G64_PRACTICE_SPAWN`) makes a garib, a pick-up or an enemy 70 units in front of
  the glove. The game makes it at the event's frame with the Forge's add (`G64ForgePracticeAdd` in
  `weemitt/src/game/g64forge.c`), and the Forge's checks: the level's banks must hold the object, and the heap must
  have room. The list comes from `G64ForgePalette` and `G64ForgeCanAdd`, read in the view. The Forge's hash then has
  the add.
- **Savestate and recording files.** A file holds a slot's engine state, its level, the pack's hash and, for a
  recording, its inputs (`g64_statefile_` in `src/client/practicefile.c`). Its header has a magic, a version, the
  sizes and a CRC-32. A read fills the slot on both sides of the process (`rb_engine_slot_put`). The state's piece
  versions are made new: a state from another run never matches the pieces in memory, so a load copies all of it.
  The engine's own header checks the program and the ROM. `engine_state_used` also checks the header's marks: whole
  pages, in order, below the heap's top, with the size they give. A load of the slot is still a session event. A
  read is refused while a request is on its way. The fuzz target `practicefile_fuzz` reads
  files, and also a copy of each with a header that fits and the right CRC-32.
- **Line keeper and the trainers' log.** The line keeper is a port of the practice ROM's. It runs in
  `G64PracticeTrainerStep` and changes nothing in the game. It takes an angle that is not finite, or is far out of
  range, as 0. The trainers' log is the client's: the last 10 results.
- **The protocol.** Values 11 and 12 raise it to 31.
- **Left for milestone 14.** The trainers Moon Pound aim, Boss windows and Wall clip, the trainers' result hold,
  the trainers' log's place in the HUD settings and the collision view's Moon Pound holes.
- **Tests.** `make practice` sends difficulty and spawn actor to hosts without practice, and checks that nothing
  changes. It sets and resets the difficulty, makes a garib and an extra life, and is refused an enemy the level
  doesn't have. It makes a pick-up and an enemy the level has, plays them with input, saves and loads. It writes slot 1 through a file into slot 5, loads it and finds the frames after the save again. It
  walks a line and counts the walk. `make test` checks the file format (`tests/net/practicefile_test.c`) and walks
  the new rows (`tests/net/prmenu_test.c`). The `practice` round of `make menu` hides the landscape, turns the
  collision view on and finds the center's face, counts a missed tap, decodes the timing strip from a picture, records
  the frame log, spawns a garib, writes and reads slot 1 and the recording, and plays the recording read from its
  file.

## What milestone 14 changed

Milestone 14 adds the practice ROM's last three trainers and what goes with them. Practice is then the practice
ROM's, but for the parts listed in milestone 12 as not on the PC.

- **Moon Pound aim.** `weemitt/src/game/g64moonaim.c` is a port of the practice ROM's `moonaim.c`. It reads the
  level's collision faces near the glove, finds the holes above mesh corners, and plays a slam forward for a Z on
  each of the next 8 frames. On the console the trainer's hook runs before a frame; here it runs after one
  (`G64PracticeTrainerStep`). So cell k is a Z in the frame k + 1 frames after the read. The build of the faces is
  done in one call: the PC has no time budget, and the flags `SLOW` and `BUILD` are gone. A slam's result is cell 0
  of the view of the frame before the slam.
- **Boss windows.** `weemitt/src/game/g64bosswin.c` is a port of `bosswin.c`, without its drawing. It reads the
  whale, the Prehistoric boss and the last Space fight. The step after a frame sees what the console's hook sees at
  the start of the next pass, so the pass numbers are the console's.
- **Wall clip.** It uses Moon Pound aim's wall scan (`G64MoonWallScan`). The cancel is a Z in this frame with the
  slap's windup after the frame before, so the live numbers of the frame before are kept for it.
- **The switch in the game.** Moon Pound aim reads many faces each frame. The three run only when the client turns
  them on with practice value 13 (`G64_PRACTICE_TRAINERS`, `G64_TOOL_TRAINERS`), which the host checks like any
  tool. The client compares the menu with the game each frame (`pr_tools_frame`). Their state is in the game's
  statics, outside the hash, like the other trainers'.
- **The drawing.** The client draws the panels with the practice ROM's words and colors
  (`draw_practice_trainers` in `weemitt/src/port/menu.cpp`). It logs each slam, boss event and cancel with the
  tags `MP`, `BW` and `WC` and their colors (`trainer_results` in `src/client/netplay.c`).
- **The result hold and the log's place.** Both are client settings in `practice-settings.txt`: `trainer_hold`, and
  the HUD place `trainer_log`. The hold keeps a copy of the trainer's view and counts game frames, 20 a second as on
  the console. Unlike the practice ROM, the log's place is saved.
- **Moon Pound holes.** The collision view asks `G64MoonHoles` for the holes near the glove, and draws a violet
  post on each, turned to the camera (`add_holes` in `weemitt/src/game/g64prcoll.c`).
- **No lag warnings.** The practice ROM warns that these can add lag. The warnings give the console's cost, and are
  left out.
- **Recordings.** A recording read from a file plays its stick back clamped to a controller's range.
- **The protocol.** Value 13 raises it to 32.
- **Tests.** `make practice` jumps in Pirates 1, reads the aim, presses Z on the frame its cell names, and finds the
  glove's hover at the aim's height. It walks a ball bearing (a poke) to a wall, reads the window, and cancels the
  slap's windup for one result. It reads each of the three boss fights through the session, and a poke of the left
  shoulder's health in the last Space fight is one hit. A host without practice refuses value 13.
  `tests/net/prmenu_test.c` walks the new rows and checks the new settings keys.
