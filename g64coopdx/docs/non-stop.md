# Non-stop

Non-stop is a mod: the whole game in one run, with a timer. This page says what the game does, what was built, and
what was measured. The packs are `packs-extra/non-stop` and `packs-extra/non-stop-straight`.

**VERIFIED** means read in the code that is named, or measured with the ROM on this machine (Linux, and the Windows
build under Wine where it says so). **INFERRED** means concluded from that. **UNKNOWN** means not known yet, with the
way to settle it.

## What the owner asked for

- The run starts in a super-wayroom: one level with a part for each world and a door to every level of every world.
  Each part looks like its world.
- Entering Atlantis 1 starts a timer.
- A level's end portal sends the player straight to the next level's start: no loading screen, and music that
  crossfades.
- A boss's end platform sends the player back to the super-wayroom, in front of the next world's first level. An
  option sends the player straight to the next world's first level instead.
- After the last world, a wide bridge leads from the super-wayroom to the fountain, in the same level.
- Near the fountain, Glover gives back all his crystals one after another, without leaving and coming back.
- The timer stops when Glover loses control as he starts to give back the last crystal.

## The owner's choices

| Question | Choice |
| --- | --- |
| Each part's look | The wayroom's own objects again for each world, with that world's textures, and props of the world |
| The crystals | One after another, a new one every 10 frames. The timer stops at the frame Glover loses control as the last one starts |
| The bonus levels | Their doors are in, and the levels play. The run doesn't need them |
| The doors | Each opens when the level before is done, as in the game |
| After the last crystal | The game's own ending and credits, with the final time on the screen |
| Openings with a scene, such as a boss's | Kept. What only acts as a loading screen goes: the star fade, and any wait with nothing to see |
| The gap of a move online | A short white flash covers it. Single Player uses a deadline of 2 frames |
| The music | A true crossfade in the sound library, outside the game's state |
| The walk and the cave | Open from every part at any time. The fountain still needs all 7 crystals due |
| After a boss | Back to the super-wayroom (`AFTER A BOSS` `WAYROOM`), or straight to the next world (`NEXT WORLD`) |
| Each player finishes every level | An option, `EACH PLAYER FINISHES`, off by default. On, an exit moves only its own player ("Each player finishes", below) |
| Catch-up | An option, `CATCH-UP`: `OFF` (the default), `LOW`, `MEDIUM`, `HIGH`. A player with fewer level wins than the leader is faster, jumps higher and has more power in the ball ("Catch-up", below) |

## What the game does today

### The way room is one level for every world

- The way room is level 42, one file of 2,080 bytes (VERIFIED, the ROM's level table). It holds 39 landscape pieces,
  21 platforms and 6 exits: the doors to levels 1, 2, 3, the boss and the bonus level (exit types 16 to 20), and the
  way back to the hub (type 13, at x -5, z 484).
- Every object it places is in object bank 67, the way room's own bank, or in the generic banks (VERIFIED, each id
  looked up in the ROM's banks).
- `LoadLevel` (game.c) gives it the hub's texture bank (9) in every world, and the world's object bank, which its
  file doesn't use (VERIFIED).
- So the game has one way room, with one look. Only these parts depend on the world: the doors (platform tags 1 to 4,
  which move away when the level before is done, `StartNewLevel`), the pedestals that show a level's garibs done
  (tags 11 to 15 trade places with 21 to 25, `DoWayRoom` in boss.c), and the song, which is the world's first
  level's (VERIFIED).
- **Correction to the request:** there are no themed way rooms in the game to put side by side. Each part's look is
  new ("Each part's look", below).

### The fountain is in the crystal cave

- The fountain is in level 8, the crystal cave: a file of 1,392 bytes (VERIFIED). It holds 8 landscape pieces and a
  backdrop of object bank 10, 10 platforms, water, 3 enemies, 3 vents, a scene (the game's ending) and one exit, to
  the hub (type 13, at z 875).
- The 7 crystal pedestals are platforms with tags 1 to 7, and the fountain's center is tag 10 (VERIFIED,
  `DoCaveStuff` in game.c).
- A crystal's flight starts when the ball is at z below 500, or 71 frames after the glove came in (`CaveCrystal`).
  The ball flies to the next pedestal, `hubLevel` goes up by one, and the ball is put away (`ballStatic = 2`). The
  player has to leave and come back for the next crystal (VERIFIED).
- Measured with one crystal due: the flight starts at frame 70, the ball reaches the pedestal at frame 156, and the
  crystal is in at frame 168. That's 98 frames, about 5 seconds, from the start of one flight to the next
  (VERIFIED).
- When `hubLevel` reaches 7, the game's ending starts: a scene, then the exit to the credits (`GAME_WON_EXIT`)
  (VERIFIED).
- A run has 7 crystals: the first visit to the cave counts as one (`CAVE_EXIT` sets `hubTarget` to 1), and each
  world's boss adds one (`WORLD_EXIT`) (VERIFIED, game.c).

### Levels already lead to the next level

- Each level's end is an exit of type 1 (`LEVEL_EXIT`), and the game sends it to the level with the next number
  (`CheckForExits`, `G64ExitTarget`) (VERIFIED, every level file of the ROM). So level 1 leads to level 2, level 3
  leads to the boss, and Space 3 leads to Space boss 1. Offline, the game shows its end-of-level screen in between.
  Online, the exit takes the player at once, with no spin, fade or screen.
- **Correction to the request:** "each end portal sends the player to the next level" is the game's own order
  already. What Non-stop changes is the time between the two levels, the next level's opening and the music.
- The bosses end with an exit of type 3 (`WORLD_EXIT`): a platform that takes the ball while Glover holds it. The
  last boss (40) has no exit platform: its scene ends the world (`worldExitTimer`, cameo.c). Space boss 1 (38) leads
  to the control room (39) and then to the last boss with `SUB_LEVEL_EXIT` (nmeprocess2.c) (VERIFIED).
- After a boss the game goes to the hub, or to the way room when the world's bonus level is open (`G64ExitTarget`).

### What a level change costs online

Each level with players in it is its own game, an instance. A move to another level builds the new game from the
state saved after power-on (docs/discovery/netcode.md).

| What | Measured |
| --- | --- |
| Building a level from the power-on state | 5.4 to 7.4 ms (levels 8, 10 to 13, 15, 18, 40, 42) |
| Frames between the exit and the first frame of the next level, on the player's machine | the host's deadline plus the one-way delay: 1 (deadline 1), 2 (deadline 2), 5 (deadline 5), 6 (deadline 5, delay 2), 9 (deadline 5, delay 5) |
| Frames after a level's start before the stick moves the glove | 67 in levels 8, 10, 15, 20, 25, 30, 42; 76 to 79 in levels 11, 12, 35 |
| A frame of the game | 0.03 to 0.19 ms |

All VERIFIED with the probes. During the frames between the exit and the move, the player's machine keeps running the
old level, where the glove stays at the exit (INFERRED from `g64_iclient_step`, which goes on with level 10 until the
move). The program's default deadline is 5 frames (`DEADLINE` in netplay.c).

The 67 frames at a level's start are the level's opening respawn: the first gate's countdown of 65 frames
(`RestartPlayer` in platform.c, the opening in g64players.c), with the fade in (`FadeScreenIn`) (VERIFIED).

### The music

- `PrepareSong` (sound.c) stops the old song, waits for it to end, and loads the new one into the one song buffer
  (VERIFIED). The game can't play two songs at once.
- The music that a player hears comes from a second copy of the game's sound player, in the sound library
  (`src/client/soundout.c`, `src/lib/sound.c`). That copy is outside the online game's state. A crossfade there
  changes nothing in the game and can't cause a desync (VERIFIED by the design of soundout.h).
- The sound player has 24 channels for songs and effects together (`musicPlayer.channels`, dma.c) (VERIFIED). The
  library's player plays two songs at once in them during a crossfade (VERIFIED: a recording of a level change, below).

### Players in a mod stay together

In a session with a pack's script, an exit that one player takes moves every other player too, and a player who
comes later joins the others (`bring_along` and `g64_ihost_add` in instances.c) (VERIFIED). So in Non-stop all the
players are in one level at a time, and one timer is right for all of them. The option `EACH PLAYER FINISHES` turns
this off for Non-stop ("Each player finishes", below).

## What was built

### The packs

- Two packs in one group on MODS: `group=NON-STOP`, `pick=AFTER A BOSS`, with the variants `WAYROOM` and `NEXT WORLD`.
- Each manifest has `start=8` and the key `nonstop=wayroom` or `nonstop=straight` (src/client/pack.c). A pack with
  `nonstop=` has no level of its own: the key and `level=` together are refused. The pack fuzzer checks the key.
- A Non-stop pack newly chosen on the start screen turns HOST GAME's BALLS to SHARED, as `start=` sets LEVEL
  (`choose_pack` in weemitt/src/port/g64launcher.cpp). The host can change it after.
- The script (`script.lua`, the same in both) keeps the time and shows it with `game.board`, as `mm:ss.cc`.
  A cheat in the session, also before the start, adds `CHEATS` after the time. The host counts the cheats it takes in
  the session's value 15. Level select (a send to a level) doesn't count: the owner's choice. The other cheats do.
- The script also shows the level wins after a world's end, and passes the pack's options for the ball to the game
  (below).

### The super-wayroom is made on each machine

- `src/client/nonstop.c` makes the super-wayroom from the player's own ROM at the session's start
  (`g64_nonstop_level`). No machine sends it, and it is never saved. It takes the crystal cave's place, level 8, after
  the ROM's bytes in the ROM buffer (netplay.c, `g64_instances_pack(8, ...)`).
- `make fuzz-nonstop` feeds `g64_nonstop_build` and `g64_nonstop_level` random parts. Each must fail or give a level
  that passes the structure check.
- The file holds, in order (VERIFIED, 14,248 bytes):
  - seven gates: one in each world's part where the players arrive (gates 1 to 6), and one on the bridge (gate 7, at
    x 5, z 1,040). The parser makes the arrival's gate the first (`G64NonStopFirstGate`, parse.c);
  - the cave's file at its own place, without its gate and its way back to the hub. The fountain, the pedestals, the
    water and the ending's scene keep their places and tags;
  - six copies of the wayroom's landscape and platforms, at x = -1,400 × (7 - world) and z + 391, Atlantis farthest
    and Space nearest. Each copy's tags become 100 + 30 × world + tag, and its doors' exit types 40 + 5 × (world -
    1) + slot. Its gate and its way back to the hub are left out;
  - up to 4 props in each part: the landscape pieces its world's first level uses most, of 25 to 400 units, made to
    fit 70 units;
  - the walk and the bridge: 13 pieces of the gate's pad (object bank 1, a flat octagon 160 units across), stretched
    along x, 700 units apart. They make a walk 200 units wide past the six doorways, at z 980 and y 0, and on into
    the cave's way in. A glove stands on all 16 points the test tries.
- The end of each world's doorway (z 902) and of the cave's way in (z 988) is a wall that faces into the doorway.
  In the game a player takes an exit before it. Here the walk lies behind it: a glove came in from the walk, but
  couldn't go out (VERIFIED: a glove stopped at z 889 in a doorway and at z 975 in the cave's way in).
  `OpenWalk` (g64nonstop.c) takes these 28 faces, 4 at each of the 7 ends, out of the collisions when the level
  loads. It zeroes their projections, and `CollideActorWithPlane` passes over such a face. Their picture stays. So
  the walk, the bridge and the cave are open from every part at any time.

### Each part's look

- `G64LoadPackBanks` (g64packbanks.c) loads, for the super-wayroom only: the six worlds' texture banks, each world's
  first level's object bank, and bank 67 six times, once for each world (`NonStopBanks`).
- Each copy of bank 67 gets new ids, `id ^ (0x9E3779B9 × world)`. While a copy loads, each texture it asks for that is
  in the hub's bank is turned into a texture of that world's bank with the same width, height and format, each used
  once where it can be (`G64NonStopTexture`). 126 textures were turned and 6 kept their own (VERIFIED).
- The table of retail banks holds 6 texture banks and 12 object banks for this level. `RETAIL_MAX` stays 4: the
  super-wayroom loads its banks itself.
- The heap: 294 of its 1,280 blocks stay free at the start, so the level uses 986. The parser's limit is 1,100
  (`G64_PARSE_BLOCKS`) (VERIFIED). The option of the choices fits.

### Where a player arrives

- The instance keeps the world of the exit that led there (the start record's world). Its first gate is that world's
  part (`G64NonStopArrive`). With every world done, it is gate 7, on the bridge.
- A run starts in Atlantis's part. The players arrive at x -8,400, z 456.

### Exits

`G64NonStopExit` (g64nonstop.c), from `G64ExitTarget`:

| Exit | Leads to |
| --- | --- |
| A level's end | the next level, as in the game |
| A door of the super-wayroom (types 40 to 69) | that world's level 1, 2, 3, boss or bonus level |
| A boss's end | the super-wayroom, in the next world's part. With `NEXT WORLD`, the next world's level 1. After Space's last boss, the super-wayroom on the bridge in both |
| A bonus level's end, a way back to the hub, quit | the super-wayroom, in that world's part |

The doors open as in the game: a world's door opens when the level before it is done (`DoorOpen`, `OpenDoors`). An
open door's barrier moves to y -5,000. Each boss raises `hubTarget`, as in the game.

### No loading screen

- A new level is built in 5 to 13 ms, within one frame.
- `G64NonStopNoFade`, at the end of `StartNewLevel`: the screen fade and the stars are 0, and the music and the
  effects start at the player's volume (the game starts them at 0 and raises them a tenth at a time).
- The opening's countdown in `RestartPlayer` (platform.c): of its 65 frames, the first 29 show nothing. The glove isn't
  drawn and the camera doesn't move. Non-stop skips them at a level's start (`G64NonStopSkipCountdown`): the countdown
  goes on from 36. The rest is a real scene: the glove's jump out of the gate, with the camera behind it. It stays. A
  death's respawn keeps its whole countdown.
- Openings with a scene of their own, such as a boss's, stay.
- Measured (VERIFIED, `make nonstop`): the screen fade and the stars are 0 at a level's start. A player has no control
  for 32 to 42 frames, against 65 or more in the game. Space's boss levels give control after 2 frames.

### The gap of a move online

- In Single Player, LOAD PACK and MODS's PLAY run the session with a deadline of 2 frames. The input delay there is
  0, and the host ticks before this machine sends its input for the frame: with a deadline of 1 frame, the game
  never gets the player's input.
- Online, the frames between the exit and the move stay. A white flash covers them on each machine, drawn over the
  picture. It starts on the frame its game shows a player gone through the exit (`G64PlayerThroughExit`): every
  player moves with the first one through. It stays while the move waits (`flash_frame` in netplay.c, the overlay in
  menu.cpp). It isn't part of the game's state.
- The flash fades in and out, and is a little less than full white: it rises by 70 a frame to 200 of 255 while a
  player is gone through the exit or the move waits, then falls by 20 a frame (`g64_nonstop_flash_step` in
  nonstop.c). The owner asked for both. With a gap of 2 frames it reaches 140 (INFERRED from the steps, which `make nonstop` checks).

### The music

- The sound library has a new command, `GLOVER_SOUND_SONG_FADE` (src/lib/sound.c). The new song loads into a second
  song buffer and starts at volume 0, while the old song plays on. Over 90 retraces (1.5 seconds) the new one rises
  to the game's volume 80 and the old one falls to 0, with equal power, then the old one stops.
- The second buffer is the library's second frame buffer (`cfb_16_b`, 153,600 bytes): the library's game never draws.
  Every song fits the 110,528 bytes the first buffer gives it.
- The client sends song changes as fades while a Non-stop pack plays (`soundout_crossfade`). A move builds the local
  game again, and its first frames have no song: the song that plays goes on until the new game's song comes.
- In the super-wayroom the game plays the song of the part the first glove is in: its world's first level's song, and
  the cave's in the cave (`Songs` in g64nonstop.c, with 600 units of slack between parts). This is game state, the
  same on every machine. Entering a world's level 1 from its part keeps the song.
- A recording of Atlantis 1 to Atlantis 2 (SDL's disk sound driver): the sound stays at about the same level through
  the fade, with no silence (VERIFIED).

### The fountain

- The cave's code runs in the super-wayroom. A flight starts when a glove is within 600 units of the fountain (tag
  10), not at z below 500 (`Fountain` in g64nonstop.c). The cave's own one-crystal flight and its crystal ball are
  off in the super-wayroom.
- The cave is open before every world is done. So without `EACH PLAYER FINISHES`, no crystal flies until all 7 are
  due (`hubTarget` 7, after Space's last boss). A visit before that changes nothing.
- A player only has to walk there. The ball doesn't have to come along. It doesn't matter how the glove arrives:
  from the bridge's gate, or from any part along the walk (VERIFIED in the test).
- `hubTarget` is 1 from the start (`G64NonStopLevelLoaded`), and each world's boss adds one the first time its end
  is taken (`WORLD_EXIT`, game.c). So it reaches 7 only when all 6 bosses were beaten in the run. A run that skips a
  boss, with Level select or a door, never finishes at the fountain. Neither did it before the walk opened: the
  game's ending needs `hubLevel` 7.
- Every crystal due flies at once, a new one every 10 frames, each to its pedestal, in 40 frames with an arc. Each
  starts with a flash of lightning and a sound, and lands with another. The players are held still while they fly.
- The timer stops at the frame the last one starts (`stopAt`). Measured: crystals in at frames 168 to 228, 10 apart;
  the timer stops at 188 (VERIFIED).
- After the seventh, the game's ending plays, then the credits. The outro comes 122 frames later. The final time stays
  on the board through it (VERIFIED, 200 frames into the outro).

### The timer

- The move message has the host's clock at the instance's start (`G64_MOVE_CLOCK`, 4 bytes; the protocol was 24). A
  game's clock is that plus its own frames run (`G64NonStopClock`). It is the same on every machine.
- `game.clock()` gives it to a script, and `game.clock_stop()` the frame the timer stopped (docs/scripts.md). The
  script keeps the start and the stop in the session's values 0 and 1, and shows the time at 20 frames a second.

### Level wins

- The host counts them (`count_win` in instances.c), from the exits it takes. A level's win goes to the player of
  the first exit at its end that the host takes: a level's end (`LEVEL_EXIT`), a boss's end (`WORLD_EXIT`) or a bonus
  level's end (`BONUS_DONE_EXIT`), from a level of the worlds (10 to 41). The first exit moves every other player
  along (`bring_along`), so their exits in the same level are no longer valid.
- Not counted: the doors of the super-wayroom, a way back to the hub, quit, Level select (`CHEAT_EXIT`), and the parts
  of Space's boss before the last (`SUB_LEVEL_EXIT`, levels 38 and 39). The last boss (40) ends with the game's own
  world exit after its scene. Its win goes to the player whose exit the host takes first then: the game reports
  each glove's exit in the order of its players (INFERRED from `g64Exits`; not measured with two players). The win
  may so go to a player who didn't beat the boss. This is not an issue (the owner's decision).
- Each level counts once in a session: a level played again (its door stays open) gives no second win.
- The counts are session values (docs/scripts.md, "Values that last from level to level"): values 2 to 5 hold a
  byte for each player, value 6 the levels won, values 7 and 8 the last world's end and the host's clock then. They
  travel in the move message, so they last through moves between instances and reach a player who joins late. Every
  game's hash has them (`G64LuaHash`). No message changed, and nothing new is parsed.
- After a boss's end the script shows them on the board's lines 2 to 8 for 200 frames (10 seconds): `LEVEL WINS`,
  then a line for each player, most wins first: the rank, the name and the wins. A level that starts after that
  shows nothing. With one player the board shows nothing.

### Deaths

Non-stop has no lives, in both packs, with or without `EACH PLAYER FINISHES`.

- Online a death never takes a life: every session restarts a glove at its checkpoint (`G64PerPlayerRestart`). This
  holds in Single Player's sessions too. So lives can't run out, and nothing marks the run: value 15 doesn't change.
- The host counts each player's deaths in the run: values 10 to 13, a byte for each player
  (`G64_NONSTOP_DEATHS_KEY` in imsg.h and g64nonstop.h). After each confirmed frame (`host_on_final`) it adds the
  deaths that each instance's reference game counted since the last frame (`G64PlayerDeaths`, from `G64NoteDeath` in
  `LoseLife`, hand.c). A death in a bonus level counts too. Deaths before the run's start (value 0 is 0) don't count.
  A count stops at 255.
- The values travel in the move message, so they last through moves between instances, reach a player who joins
  late, and are in every game's hash (`G64LuaHash`). No message changed, and nothing new is parsed.
- The counter where the game shows the lives shows the player's deaths in the run (`G64HudLives`, from
  `G64NonStopDeaths`), also in Single Player.
- At the run's end, without `EACH PLAYER FINISHES`, the board shows `DEATHS` on line 2 and a line for each player in
  the level, fewest first: the name and the deaths. With the option, each line of `FINISHED` ends with the player's
  deaths, such as `1  {0}  00:09.45  2 DEATHS`.

### The doors' names

- Over each door of the super-wayroom the game draws the name of the level it leads to, in capitals, in the game's
  font (`G64NonStopDoorView` in g64nonstop.c, called from the view in netplay.c). The names are the ones that
  `g64pack levels` prints (`g64_level_name`), such as `ATLANTIS 1` or `PREHISTORIC BOSS`.
- The places come from the level's own exits (`G64NonStopDoorPlaces`): each door's exit platform (types 40 to 69),
  95 units up. A name shows for the 4 nearest doors in the picture within 1,100 units of the camera, and fades out
  over the last 300. The doors behind a wall show too: the draw doesn't test what hides them.
- The projection is the game's own: the camera's place and target, `fieldOfView` and a 4:3 picture (`SetupViewing`
  in main.c). The names are drawn on each machine from the game's state and change nothing in it. They are not in
  the hash.
- They don't show in VR, and not while the pause menu's pane is open or fades.

### The portraits' flyovers

- Each door of the super-wayroom has a portrait over it: a plaque platform of the way room (tags 11 to 15, or 21 to
  25 once the level's garibs are done; the higher of the two shows). Portrait k of a world's part is over its door k:
  level 1, 2, 3, the boss and the bonus level. In the game a plaque shows a fixed picture.
- In Non-stop the nearest portraits play a short flyover of their door's level instead. Each machine draws them on
  its own, in the view draw. They are not in the game's state and not in the hash. Nothing about them crosses the
  network.
- A level's state is built on this machine from the client's state right after power-on, made from the player's own
  ROM: the level starts (`port_game_start_level`), runs 90 frames without input, and is kept as an engine savestate
  (src/client/flyover.c). It never runs again. The hand and the ball are moved out of the picture and the HUD is
  hidden, as for the start screen's backgrounds (`G64MenuBackdropView`).
- The camera tours the level's main places (`G64LevelPoints` in g64nonstop.c): the glove's start, then each gate and
  each exit, by nearest first, at most 8, and none within 400 units of one already on the tour. It stays 5 seconds at
  each place, 190 units up, and circles it slowly from 460 to 340 units away. Then it cuts to the next one. A level's
  fog hides what is far, so a camera high over the whole level shows only fog.
- The picture is drawn into a 256 × 128 texture (gfx_inset_draw in weemitt/src/gfx/gfx.c). In the view's copy of the
  state, the plaque's display list loads its picture from address 0xF0000000 + 65,536 × portrait in place of its own
  32 × 32 texture (`G64NonStopPortraitShow`). The renderer reads the inset there, its sampler scaled by 8 and 4. The
  plaque keeps its frame and its place. The view's copy is loaded again after the draw, as for every view.
- A portrait plays when it is in the picture within 1,500 units of the camera.
- Not in VR, not in the Forge's edit mode, and not where the program has no renderer.

The limits, and why:

| What | Limit | Why |
| --- | --- | --- |
| Portraits that play at once | the 3 nearest | A part shows 3 or 4 doors from its walk. Farther portraits keep their last picture, or the game's own |
| Pictures drawn in a game frame | 2, in turn | Each picture runs the game's whole draw. The game runs 20 frames a second, so with 3 playing each portrait shows about 13 pictures a second. Its camera moves slowly |
| Levels built in a game frame | 1 | A build and its first picture take 17 to 40 ms on the test machine, the build itself 10 to 17 ms. The first two of a session take 140 to 350 ms (INFERRED: the renderer makes its programs and loads the level's textures then). A level is built once, when its portrait first plays |
| Level states kept | 6, the one used longest ago dropped | About 7.4 MB each, so about 45 MB. 6 is more than a part's near doors: a player who walks back finds them still built |
| Picture size | 256 × 128 | 8 and 4 times the plaque's own 32 × 32 picture, and wider than high, as the plaque is |

- MEASURED on the test machine (Linux, software OpenGL under Xvfb): one picture took 6 to 7.7 ms on average, its
  draw in the game and in the renderer together, over 300 game frames in each world's part. Two pictures in a game
  frame are then about 13 ms of the frame's 50 ms (INFERRED: twice the one, not measured). A graphics card draws them
  faster; the game's own part stays.
- The weakest pictures: Carnival 3 and the Fear Factory boss are dark levels, and their flyovers show little more
  than black. Carnival 1's fog is near: much of its picture is the fog's orange.

### The medal ceremony

- From 10 frames after the timer's stop, for 200 frames, the game draws a pane in the middle of the picture
  (`G64NonStopView` in g64nonstop.c, called from the view in netplay.c): the title `MEDALS`, then a line for each
  medal: `GOLD`, `SILVER` or `BRONZE` in its color, the player's name and the wins. The bronze shows first, then the
  silver 15 frames later, then the gold. The pane fades in and out over 6 frames. It waits behind the pause menu's
  pane, which is the same one of the game's.
- The ranks (`G64NonStopMedalsOf`): the most wins first, the lower number on a tie. Equal wins share a rank (1, 1,
  3). A player with no win gets no medal. Players take part with a win or when in the level. With fewer than 2, no
  ceremony.
- The ceremony is drawn from the game's state (the session's values and the stop) and changes nothing in it.
- Measured: the stop at frame 188 of the fountain's level, the ceremony from frame 198; the outro comes after it
  ends (VERIFIED, `make nonstop`).

### The ball's options

The packs have seven options (docs/scripts.md, "Options"): these five for the ball, `EACH PLAYER FINISHES` ("Each
player finishes", below) and `CATCH-UP` ("Catch-up", below). The ball's are each a whole number, 0 or 1, as other
packs' on and off options are. The menus show `OFF` and `ON`:

| Option | Default | What it does |
| --- | --- | --- |
| `POWER BALL` | 0 | 1 turns the game's cheat POWERBALL on for the run (`game.power_ball`) |
| `RUBBER BALL` | 1 | 0 leaves the rubber ball out |
| `BOWLING BALL` | 1 | 0 leaves the bowling ball out |
| `BALL BEARING` | 1 | 0 leaves the ball bearing out |
| `CRYSTAL BALL` | 1 | 0 leaves the crystal ball out |

- The script passes the forms to the game every frame (`game.ball_forms`). The game's side is in g64mods.c
  (`G64SetBallForms`, `G64ModsNextBall`, `G64ModsBallCanChange`, `force_form`).
- R's change gives the next allowed form in R's order: rubber, bowling, bearing, crystal, power. The hook is in
  `HandTransformBall` (ball.c), which Glover's spin and the ball-steering mode both use. The glove doesn't start its
  spin when no other form is allowed (hand.c, ballworld.c). The Archipelago mode's own rule comes first.
- Forcing: a ball in a form that is left out becomes the first allowed form, the Power Ball first, then rubber,
  bowling, bearing, crystal. So `RUBBER BALL` at 0 forces another form from the level's start. With no form allowed
  and no Power Ball, the ball is the rubber ball and R does nothing. A ball that is changing, lost, bursting, with a
  dead glove, or with a spell that stops R's change waits. The beach ball and the snowball stay as the game makes
  them.
- The forms wait for the level's opening and every player's glove (`G64PlayersReady`), as a player's own cheat does.
  The other players' balls are made then, as copies of the first player's. In Space's first boss level that is about
  350 frames after the arrival. The forms are left alone where the ball isn't played: the hub's scenes, the Carnival
  bonus and the Space boss's turret (as `InPlay` in ballworld.c).
- The Power Ball is the game's own cheat (bit 4 of `cheatActivated`), turned on without its flash and message
  (`G64CheatQuiet` in g64cheats.c). The game's `ActivateCheat` flashes the screen white: the quiet switch puts the
  fade and its color back as they were. It changes every ball into the Power Ball, and R's change has it after the
  crystal ball, as in the game. A player who comes later gets it (`G64CheatArrive`). The host never takes it, so the
  run isn't marked. The game may refuse it at some moments (`CheatAllowed`): the game asks again each frame.
- With `RUBBER BALL` at 1, a ball that becomes a rubber ball again stays one, as with the game's cheat.
- The options reach a level a few frames after its start (docs/scripts.md). The forms and the cheat follow then,
  during the level's opening.
- The state (the mask and the cheat's switch) is in `G64ModsHash` only when it isn't the game's own: other packs'
  hashes stay as they were.

### Catch-up

The owner asked for an option that helps the players who are behind. It is the packs' option 6, `CATCH-UP`, with the
values `OFF` (0, the default), `LOW` (1), `MEDIUM` (2) and `HIGH` (3). The menu shows the names: the script declares
them in its `game.option` call (docs/scripts.md, "Options").

- **Behind** means fewer level wins than the leader. The leader is the player with the most wins in the session's
  values 2 to 5, wherever they are. A player's deficit is the leader's wins minus theirs, at most 5 (`CATCH_UP_CAP` in
  the script).
- **A player who left** keeps their wins, as everywhere in Non-stop. The leader can be a player
  who is gone. That is a choice: a player who comes back takes up the lead again, and the boosts don't jump when a
  leader leaves for a moment.
- **The curve.** Linear in the deficit, times the strength, with the cap: for each win behind, 2 percent more speed,
  1 percent more jump and 2 percent more ball power for each step of strength. At `HIGH`, 5 wins behind: 30, 15 and
  30 percent. At `LOW`: 10, 5 and 10. The jump's step is half the others: a jump's height grows with the square of
  its speed.
- **The boosts.** The script computes them each frame from the session's values and the option, which are the same
  on every machine, and gives them to the game (`game.boost`, docs/scripts.md). The game keeps a percent of each
  kind for each player (`G64SetBoost` in g64mods.c) and puts them in `G64ModsHash` once a script has set one.
- **Speed.** Around the glove's input (`ProcessInput`), the glove's top speed and push and the ball's top speed are
  raised by the player's percent and put back after (`G64BoostInputBegin`, `G64BoostInputEnd`; the calls are in
  main.c and in g64players.c's `player_frame`). It covers walking, running, rolling the ball and riding it. The
  physics blocks are never changed for good: the ball's can be the game's shared table. A glove with a speed boost
  keeps a ball that rolls ahead of it, as with the SPEEDUP power-up (hand.c).
- **Jump.** The jump's and the double jump's starting speed (`ApplyAction(HAND_JUMP)` and `HAND_JUMP` in
  `MaintainAction`, hand.c).
- **Ball power.** The throw (`HandThrowActor`) and the slap (`HandWhackActor`), also for their previews, the flip
  (`HAND_LOB`) and the bounce's speed (both places in hand.c).
- Without a boost, every one of these places keeps the game's own numbers bit for bit: the factor is applied only
  when the player has one.
- **The mark.** A run with `CATCH-UP` on at any time shows `CATCH-UP` after the time, as `CHEATS` does. The script
  asks for value 14 once when the option is on; it stays, also when the option goes off.
- Measured with `make nonstop` (VERIFIED): with 30 percent of each, the same inputs give player 1 a walking speed of
  6.74 against 5.14 a frame, a roll of 8.22 against 6.30, a jump 60.9 high against 44.7, a throw of 6.14 against 4.72,
  a slap of 16.38 against 12.60 and a bounce 99.0 high against 57.1.

### Each player finishes

The owner asked for an option: each player must finish each level themselves. A player who touches a level's exit
moves on alone, and the others keep playing their level. It is the packs' option 5, `EACH PLAYER FINISHES`, 0 or 1,
0 by default. The host can change it during a game: from then on, the rule is the new one. A change back to 0 after
a player's finish wasn't tested: the one stop (value 1) and the hub's count of crystals then come back.

What was built (VERIFIED with `make nonstop` unless it says otherwise):

- **Moves.** With the option on, the host takes an exit for its own player only: `bring_along` doesn't run
  (`nonstop_alone` in instances.c). Players are then in many levels at once, one instance for each occupied level, as
  in a game without a mod. The super-wayroom is one instance for each world part a player arrives in (its level and
  the exit's world), as before.
- **The flash.** It starts only for this machine's own player's exit (`g64_nonstop_flash_gone` in nonstop.c, from
  netplay.c). The game shows the option to netplay.c in the session's value 21.
- **The level wins.** Unchanged: the first exit at each level's end that the host takes (`count_win`). The board of
  level wins after a world's end comes from values 7 and 8, so it shows in every level, also to players still in
  another world.
- **Who may finish.** The doors stay the session's: a door one player opened is open for all, and every world's
  level 1 door is open from the start. So the host keeps each player's own exits: a bit for each level of 10 to 41
  whose end (`LEVEL_EXIT`, `WORLD_EXIT`, `SUB_LEVEL_EXIT`) the player took (`note_done`). With levels 1 to 3 and the
  boss of every world, and Space's levels 38, 39 and 40 (`G64_NONSTOP_NEEDED`), the player's bit goes on in value 9
  (`G64_NONSTOP_MAY_FINISH_KEY`). Levels that a player was brought along through while the option was off count. The
  bonus levels don't count. The host keeps this count in every Non-stop run, so value 9 can go on with the option
  off too. Space's levels end with the game's own exits: 38 and 39 with `SUB_LEVEL_EXIT` (nmeprocess2.c and
  controller.c), 40 with `WORLD_EXIT` after its scene (VERIFIED in the code; the test takes them with test exits).
- **The finish.** At the fountain, the crystals fly for a glove near it whose player may finish and hasn't: all 7,
  from 1, whatever the hub's count of crystals says. The hub's count (`hubLevel`) doesn't change, so the cave's own
  ending never starts and no progress event spreads it to other instances. The last crystal's start is the player's
  finish. Nobody is held. The places of the pedestals are taken once, so a second player's crystals fly to the same
  places. The game tells the host in that frame (`G64NonStopFinished`); the host reads it after the confirmed frame
  (`host_on_final`) and sets value 32 + p to the session's clock then, plus 1 (`G64_NONSTOP_FINISH_KEY`). A player
  finishes once.
- **After the finish.** 160 frames later (about the length of the game's ending), the player takes the game's
  `GAME_WON_EXIT` alone (`G64PlayerTakesExit` in g64players.c) to the outro and the credits. Every finish leads to
  the outro of world 0, also one from another world's part, so the finished players meet there
  (`G64NonStopExit`). After the credits the game goes on as it does without the option (not measured). The game's ending scene in
  the cave doesn't play with the option: it is the whole level's, and holds and moves every player in it.
- **The timer.** One start for everyone: value 0, the first glove into Atlantis 1. A player's time is their finish
  minus the start. Value 1 (the one stop) isn't used.
- **The board.** Line 1 runs until every player in the level has finished, then shows the latest of their finishes.
  In the outro of a player alone that is their own final time. While a player in the level has finished, and no
  board of level wins shows, lines 2 to 8 show `FINISHED` and up to 6 finishes, fastest first: the rank, the name and
  the time. The level's own stop and its player (`game.clock_stop`) fill the frames before the host's value comes.
- **The ceremony.** It shows from the level's own stop, as before. In another level it shows from the latest finish
  of a player in the level (`G64NonStopCeremonyTime`). A level with nobody who has finished shows none. So it shows
  after each finish, to the players at the fountain and in the outro.
- **A player who joins late** starts in the super-wayroom, in the part of the world of the first needed level they
  haven't finished: Atlantis's part for a new player (`g64_ihost_add`). Their time counts from the run's start. A
  player who leaves and comes back keeps their count of exits, their finish and their wins. The host knows a player
  only by their number: a new player who takes a number that someone left gets that player's count, finish and wins.
- **A player who leaves** is gone from every list of their level. Nothing waits for them.
- **The values.** The session has 48 values now (`G64_SCRIPT_KEYS`): 16 of the scripts, 16 options, and 16 that the
  host sets for each player (`G64_SCRIPT_PLAYER_KEYS`). A script reads those with `game.session(32 + p)`. The move
  message carries all 48: it is 64 bytes longer, and the protocol is 25. A value from 16 on counts in the hash only
  when it isn't 0, so other packs' hashes stay as they were.
- `G64NonStopHash` has the new state: the release's player, the players who finished here, the last finish, the
  frame of a report, the leave frames.

What the option doesn't change:

- Players in one level share it, as in every game online. Where the game ends a level for everyone in it
  (`ExitLevel` online calls `G64EveryoneExits`), they all move: Space's first boss and the control room
  (`SUB_LEVEL_EXIT`), the last boss's scene, some bonus levels' ends.
- The session's progress (the levels done, the crystals due, the worlds done) is one for everyone. It opens the
  doors and picks the bridge's gate.

### Online and the hash

- Players move together in a session with a script, so the players are in one level at a time, and one timer is
  right for all of them. Not with `EACH PLAYER FINISHES` (above).
- Every game change is behind the Non-stop flag (`G64SetNonStop`). With it off, the game plays as before.
- `G64NonStopHash` (FNV over the mode's state, 0 with the mode off) is in the state hash.

## Tests

- `make nonstop` (tests/rom/nonstop.c), on Linux and under Wine, with the same output and 0 hash mismatches: the
  super-wayroom from the ROM and its banks; a run through Atlantis with the timer; Level select that leaves the time
  unmarked and the health cheat that marks it; the level wins on both machines, the board after the boss, a level
  played again that doesn't count again, and a third player who joins late with the counts; the doors; a bonus
  level; `NEXT WORLD`; Space's last boss to the bridge in both packs; the walk and the bridge; the open ways (player
  0 walks out of Atlantis's doorway, along the walk, through the cave's way in to the fountain, out again and into
  Space's part, with 6 crystals due and none taken, and the ball kept); the fountain after a walk (from the bridge's
  gate into Space's part, back, and to the fountain: the crystals fly, the timer stops, the outro follows); the
  fountain's crystals, the timer's stop, the medal ceremony, the ending and the final time; the ball's options (a form forced,
  R's change limited, the Power Ball for both players without a mark, the game's rule back; the crystal ball alone
  with three players, a level change and a player who joins late; the Power Ball through Space's boss, with no
  flash); the medal ceremony drawn as the window draws it, on a copy of the state, with no change to the memory's
  hash and no string dropped; the medals' ranks, ties and one player alone; the flash's steps.
- No lives: player 1 dies 4 times in Atlantis 1, more than the game's lives, and player 0 once before the run's start.
  Both machines count 4 and 0, the counter shows them, the run isn't marked, and a player who joins late has the
  count. The board at the fountain's end lists the deaths, and the `FINISHED` lines have them.
- The doors' names: 30 doors, each to its own level; drawn from the player's camera and in front of door 0, with no
  letter dropped and no change to the memory's hash.
- The portraits' flyovers: 30 portraits, each with its door's level; portrait 0 seen from 400 units in front; every
  plaque takes its picture in the view's copy; the flyovers of all 30 levels drawn on one machine in one call, more
  than the 6 states kept, then 3 again; no change to the memory's hash, and 0 hash mismatches after.
- With `EACH PLAYER FINISHES`: the flash's rule; two players who take Atlantis 1's door apart, player 0 who moves on
  alone while player 1 plays on, with no flash on player 1's machine; player 1 alone through the boss to Carnival's
  part while player 0 stays in Atlantis 2; the level wins and the board of wins in Atlantis 2; one clock; a third
  player who joins late in Atlantis's part; player 1 who leaves and comes back in Carnival's part. At the fountain:
  player 0 finishes, nobody is held, player 1 (one boss short) can't finish; the board's `FINISHED` list; player 0
  alone to the outro with their time; then player 1 finishes with crystals of their own, joins player 0 in the
  outro, the ceremony shows, and the board has both finishes. With Next World: player 0 alone through Space's three
  boss levels to the bridge, with the count of exits that lets only player 0 finish. 0 hash mismatches.
- `CATCH-UP`: player 0 takes the exits of Atlantis 1 and 2, so player 1 trails by 2 wins. At `OFF`, `HIGH`, `LOW`
  and `OFF` again, both machines give player 1 the boosts of the curve (0, 12 6 12, 4 2 4, 0) and player 0 none. The
  time is unmarked before the option's first use, shows `CATCH-UP` after it, and keeps it with the option off. 0 hash
  mismatches. The boosts in the game: two players in Atlantis 1 in one engine, the same inputs, player 1 with and
  without 30 percent of each; walking, rolling, the jump, the throw and its lift, the slap and the bounce are each
  more with the boost, and the same again without it.
- `make fuzz-nonstop` and the `nonstop=` key in `make fuzz-pack`.
- Pictures of each part, the walk, the bridge and the fountain come from a window run under Xvfb with two players
  (not committed: they hold the game's pictures). So do the pictures of the portraits' flyovers, taken with
  `G64_TEST_VIEW_AT="X,Y,Z,TX,TY,TZ"`, which puts the view's camera at X, Y, Z, looking at TX, TY, TZ.

## What is left

- With `EACH PLAYER FINISHES`, a player who comes into a super-wayroom instance that runs since the session's start
  (a player stayed there) arrives at that instance's first gate, in Atlantis's part, also after Space's last boss
  (INFERRED from `G64NonStopFirstGate`: the gate is picked when the level is parsed). The start and the bridge are
  both the instance of level 8 and world 0. The player walks from there to the fountain along the walk.
- With `EACH PLAYER FINISHES`, the board lists 6 finishes. A 7th player's time shows on line 1 only, once every player
  in their level has finished.
- The flash's test with the option sees no frame of the other player's exit on its own: a test exit removes the glove
  in the same frame. The rule itself is checked.

- The final time during the credits is checked in the game's state, not in a picture of the credits (UNKNOWN whether
  the board draws over the credits screen; a window run to the end settles it).
- Online the flash covers the gap; the gap itself stays (the deadline and the delay, 5 frames or more).
- The ceremony's draw is run in the test, and the board's lines are checked, but neither is checked in a picture
  (UNKNOWN how they look; a window run to the fountain with two players settles it).
- The doors' names aren't checked in a picture (a window run in the super-wayroom settles how they look).
- `CATCH-UP`'s boosts were measured in Atlantis 1 only. Places that use the glove's speed in other ways (the
  catapults, the frog, the rotor power-up, swimming) weren't checked with a boost (UNKNOWN whether they feel right).
