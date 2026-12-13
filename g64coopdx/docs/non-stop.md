# Non-stop: the design

This page is the design for the Non-stop mod, before it is built. It says what the game does today, what was
measured, what fits as the owner asked, and what doesn't. Nothing of it is built yet.

**VERIFIED** means read in the code that is named, or measured with the ROM in a probe on this machine (Linux, the
64-bit engine of `make savestates`). **INFERRED** means concluded from that. **UNKNOWN** means not known yet, with the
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
- **Correction to the request:** there are no themed way rooms in the game to put side by side. A look for each world
  is new work ("Each part's look", below).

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
- The sound player has 24 channels for songs and effects together (`musicPlayer.channels`, dma.c) (VERIFIED). Whether
  two songs fit in 24 channels is UNKNOWN. The library's copy can have more channels without any effect on the game.

### Players in a mod stay together

In a session with a pack's script, an exit that one player takes moves every other player too, and a player who
comes later joins the others (`bring_along` and `g64_ihost_add` in instances.c) (VERIFIED). So in Non-stop all the
players are in one level at a time, and one timer is right for all of them.

## The prototype of the super-wayroom

A scratch tool (not committed) wrote one level file: the cave's file at its own place, and 6 copies of the way
room's landscape and platforms, side by side 1,200 units apart. It left out each copy's puzzles, tip, lights, fog,
ball start, first gate and way back to the hub, and gave each copy's tags 100 + 30 × copy + tag. The file is 12,680
bytes and passes the level check (`g64_lev_check`). The probe put it in place of level 8 with object bank 67 as a
retail bank, and played 600 frames with players who press buttons at random (VERIFIED):

| What | Cave alone | Cave and 6 way rooms, 1 player | 16 players |
| --- | --- | --- | --- |
| Starts | yes, 8.7 ms | yes, 12.8 ms | yes, 12.9 ms |
| Free heap at the start | 21,169,280 bytes | 20,226,560 bytes | 20,226,560 bytes |
| Free blocks (of 1,280) at the start / least in play | 1,120 / 1,119 | 426 / 425 | 426 / 425 |
| Collision planes | 10 blocks, 95,920 bytes, work 163,129 | 244 blocks, 904,720 bytes, work 561,841 | the same |
| Peak object matrices (of 1,024) | 110 | 429 | 673 |
| Peak bytes in one display list task | 11,704 | 22,320 | 34,616 |
| A frame of the game | 0.074 ms | 0.24 ms | 1.0 ms |

- A glove put in the first copy stood on its floor. A glove put between two copies fell, as there was no floor.
- Each way room copy takes about 116 of the heap's 1,280 blocks. The parser stops a level that would use more than
  1,100 (`G64_PARSE_BLOCKS`, parse.c). The prototype uses 854.
- The game draws everything within its far plane, also behind the camera (glovebox's docs/technical.md). In the
  cave's far plane all 6 copies are drawn at once: that's the 429 matrices.

So the geometry fits in one level, with room left. The looks, the bridge and the props come on top of it.

## The design

### The pack

- Two packs in one group on MODS, as the Hunter packs are: `group=NON-STOP`, `pick=AFTER A BOSS`, with the variants
  `WAYROOM` and `NEXT WORLD`. A variant is a name, so the menu shows the choice as words (labels only).
- A new manifest key, `nonstop=wayroom` or `nonstop=straight`, as `bosses=off` is one. The manifest's parser and its
  fuzz target take the new key. `start=42`: the run starts in the super-wayroom.
- A short script shows the timer (below). Single Player's LOAD PACK and online play run it the same way.

### The super-wayroom is made on each machine

- `src/client/nonstop.c` (new) makes the super-wayroom from the player's own ROM at the session's start, as
  `canvas.c` makes the canvas and `bossfree.c` the arenas. No machine sends it, and it is never committed. It goes in
  place of level 42, after the ROM's bytes in the ROM buffer (`G64SetBossFree`'s way).
- It is a pure function of the ROM, with a fuzz target, as `g64_canvas_strip` has.
- The layout: the cave stays at its own place, so none of its tokens move: its pedestals, water, vents, enemies,
  ending scene and camera stay right. The way back to the hub at z 875 becomes the bridge's end. The 6 way room
  copies stand in a row beyond the bridge, each with its way back to the hub as its doorway onto a wide walk that
  leads to the bridge. The walk and the bridge are the way room's own floor pieces and the cave's, scaled.
- Whether the cave's and the way room's doorways are open in their models, and the walk can join them, is UNKNOWN.
  A picture of the prototype settles it (the window test can take one).
- Each copy keeps its doors' exits, with new exit types: 40 + 5 × (world - 1) + slot, slot 0 to 4 for levels 1, 2,
  3, the boss and the bonus level. `G64ExitTarget` turns them into a level in Non-stop. The game's own types 16 to 20
  look at `gameInfo.world`, so 6 copies with them would all lead to one world. The doors' barriers (tags 1 to 4) are
  left out: every door is open.
- Tags: the cave keeps 1 to 7 and 10. Each copy's tags move to 100 + 30 × copy + tag. In Non-stop the game skips
  its way room code that uses fixed tags: the doors in `StartNewLevel` (it would move the cave's pedestals 1 to 4),
  `DoWayRoom`, and the doors in `G64ApplyProgress` and `G64CheatBits`. Without that, `DoWayRoom` would read tag 11,
  which no longer exists, and stop the game.
- One level has one fog, one ambient light, one set of lights, one ball start and one first gate. The super-wayroom
  takes the cave's fog and light, and the first gate's place follows the arrival (below).
- The banks: the hub's texture bank (9) and object banks 0, 64, 1 and 67, as level 42 has them, then the cave's
  object bank (10) and each world's texture and object bank for the looks. The texture banks fit: the five slots
  hold the font, generic and hub banks, and the table holds 4, which makes room for 6 worlds. The object banks don't:
  the cave's and 6 worlds' make 7, and the table holds 4 (`RETAIL_MAX`, g64packbanks.c). Non-stop raises the table
  to 8 for its own level. Bank sizes from the ROM: object banks 12, 19, 38, 46, 55 and 27 are 21 to 43 KB packed;
  texture banks 3 to 8 are 51 to 86 KB packed; the largest bank of the game unpacks to 689,824 bytes (texture) and
  288,096 bytes (object) (docs/discovery/model-banks.md). With all of them the heap keeps more than 14 MB free.
- Atlantis and Space share four texture ids with other pictures (glovebox's docs/technical.md). Each world's object
  bank must find its textures in its own world's bank first. Non-stop loads each world's object bank with only its
  own texture bank searched first.

### Each part's look

The game has no look for each world's way room, so this is new. Three ways, with their cost:

1. **The way room in the world's textures, and the world's props** (what was asked). Each world's copy of the way
   room is bank 67 loaded once more, with its texture ids turned into the world's own: the floor, the walls, the
   trim. The ids to use are chosen by hand from each world's texture bank, about 5 a world. The game loads a
   texture's size and format from the texture itself when it draws (`LoadTexture`, banks.c), so another size works;
   the pattern repeats at another scale. Then a few props of each world's own object bank. Cost: high, about 2 weeks
   with the pictures. Risks: 6 more copies of bank 67 cost blocks (up to 22 each, estimated); the blocks then come
   near the parser's 1,100. A copy of a bank under new ids is new code in the bank loader.
2. **The props only**, with the song of the world in each part (below). The way rooms keep the hub's look. Cost:
   medium, about 1 week.
3. **No look of its own**: the hub's way room 6 times, each with its world's song. Cost: small.

Recommendation: 1, if the blocks allow it, else 2. The block count of 1 is measured first in stage 2.

### Where a player arrives

- The super-wayroom's instance keeps the world of the exit that led there (the start record's world, as the way room
  has today). Its first gate moves to that world's part, in front of its door to level 1, as `TOKEN_RESTART` already
  moves the hub's first gate by the world the player came from (parse.c, the `prevWorld` switch).
- The start: world 1, Atlantis's part. After the Space boss: the start of the walk to the bridge.
- In a mod the players move together, so they arrive together.

### Exits

`G64ExitTarget` in Non-stop:

| Exit | Leads to |
| --- | --- |
| A level's end (type 1) | the next level, as today |
| A door of the super-wayroom (types 40 to 69) | that level |
| A boss's end (type 3, and the last boss's scene) | the super-wayroom, in the next world's part; with `straight`, the next world's level 1. After the Space boss, the super-wayroom at the bridge in both |
| A bonus level's end (type 5) | the super-wayroom, in that world's part |
| Space boss 1 to the control room to the last boss (`SUB_LEVEL_EXIT`) | as today |

The progress (levels done, crystals) goes on as in the game: each boss raises `hubTarget`.

### No loading screen

- The new level is built in 5 to 13 ms, within one frame (50 ms).
- In Non-stop the opening respawn is skipped: the first gate's countdown starts at its end, and the glove is in
  place with the camera behind it on the first frame. The star fade in is skipped too. This is game logic behind
  the mode's flag, the same on every machine. Whether the rest of the game, the copy of the first player's start for
  later players included (g64players.c), takes it without a change is UNKNOWN. A test in stage 2 settles it.
- The frames between the exit and the move (the deadline plus the delay) stay. In Single Player the session runs on
  one machine: Non-stop sets the deadline to 1 there, and the gap is 1 frame. Online the gap is 5 frames or more. A
  short white flash at the exit (the game's `FlashScreen`) covers it.
- Another way, for later: the player's machine builds the next level as soon as its own game takes the exit, before
  the host's move comes, and drops it if the move says otherwise. Cost: high, in the netcode's core. Not
  recommended now.

### The music

- When the song changes, the sound library fades the old song out over about 1.5 seconds while the new one fades
  in. The library gets a second song buffer and plays both songs at once, with 48 channels in the library's own
  sound player. Only the library changes, so the online game and its hashes don't (INFERRED from soundout.h). Cost:
  medium. A test plays a change of song and checks that both songs sound and the old one ends.
- If two songs can't share the player well, the fallback is: the old song fades out in half a second and the new one
  fades in. Cost: small.
- In the super-wayroom the game plays each part's world song, chosen by where the first player's glove is
  (`PrepareSong`, which is game state and the same on every machine). The crossfade makes the change smooth.

### The fountain

- The cave's code runs in the super-wayroom in Non-stop. Its tags and places are the cave's own, so it works
  unchanged, except where it starts a flight: Non-stop starts it when the glove is within a set distance of the
  fountain (tag 10), not at z below 500, which is anywhere in the way room part.
- After a crystal is in, and while `hubLevel` is below `hubTarget`, the ball comes back to the glove and the next
  flight starts, with the glove held. Two ways:
  1. **One after another, each when the one before is in** (as asked): 98 frames each, about 34 seconds for 7. The
     timer runs through the first 6.
  2. **One after another, 10 frames apart**: the crystals fly at the same time, each to its own pedestal. The last
     one leaves about 60 frames after the first. Cost: a crystal's flight without the ball, for the 6 that aren't
     the ball. Medium.
- After the seventh crystal the game's ending plays as it does today: the scene in the cave, then the credits.

### The timer

- The time counts the session's frames, 20 a second, from the first frame of Atlantis 1 to the frame the glove loses
  control as the last crystal's flight starts (`caveStage` goes from 0 to 1 with 6 crystals in).
- The session's frame is the host's clock (`h->clock` in instances.c). Each instance's start record gets the clock at
  its start. The move message gets 4 more bytes, and its parser and fuzz target check them. A game's frame on the
  session's clock is then its start plus its own frame: the same on every machine. The frames between two levels
  count.
- The script reads it with a new call, `game.clock()`, keeps the start and the end in the session's values, and
  shows the time with `game.board`: a time only, such as `12:34.56`.
- The timer is the session's: one for all the players, as they move together.

### Online and replay

- Players move together, so an instance rarely has a joiner. A player who joins later replays the level's frames.
  At 0.24 ms a frame with one player, a minute of the super-wayroom takes about 0.3 seconds to replay; with 16
  players, about 1.2 seconds (INFERRED from the frame times above).
- A session holds at most 16 instances (`G64_MAX_INSTANCES`). Non-stop uses one at a time.
- Every game change is behind the Non-stop flag. With it off the game plays as before, and `make regress` must stay
  at 0 differences.

## What fits and what doesn't

| Asked | Fits? |
| --- | --- |
| One super-wayroom with every world's doors, a bridge and the fountain in one level | Yes: the prototype with 6 way rooms and the cave plays with 16 players, within every limit |
| Each world's part in its world's look | Not in the game. New work: way 1, 2 or 3 above |
| Atlantis 1 starts a timer | Yes, with the session's clock |
| An end portal leads to the next level's start | The game does it already. The next level's opening of 67 to 79 frames is skipped |
| No loading screen | Yes in Single Player (1 frame). Online the deadline's 5 frames or more stay, under a flash |
| Music that crossfades | Yes, in the sound library only |
| A boss leads back to the super-wayroom, near the next world | Yes |
| The option to go straight to the next world | Yes, as a pack variant |
| All the crystals one after another | Yes. One at a time takes about 34 seconds |
| The timer stops as the last crystal starts | Yes |

## Questions for the owner

1. The looks: way 1, 2 or 3?
2. The crystals: one when the one before is in (34 seconds), or 10 frames apart?
3. The bonus levels: doors in the super-wayroom, or left out?
4. The doors: all open from the start, or each open when the level before is done, as in the game?
5. After the last crystal: the game's ending and credits, or back to the menu with the time?
6. The level openings with a scene, such as a boss's: keep them, or skip them too?
7. Online, the gap of 5 frames or more under a flash: good enough, or worth the high-cost way?

## Stage 2, when the owner has answered

- `src/client/nonstop.c` and its fuzz target, the manifest key, the session flag and the start record's clock.
- The game's side in `weemitt/src/game/` (a new `g64nonstop.c`): the exits, the arrival, the skipped opening, the
  fountain, the hooks that skip the way room's fixed tags, and the bank table for its level.
- The crossfade in `src/lib/sound.c` and `src/client/soundout.c`.
- `packs-extra/non-stop` and `packs-extra/non-stop-straight`, with the script.
- `make nonstop`: a ROM test on Linux and under Wine with the same output and 0 hash mismatches.
- docs/scripts.md, docs/playing-online.md, the guide's page for extra game modes, and ROBOTS.md's table and
  everyday work.
