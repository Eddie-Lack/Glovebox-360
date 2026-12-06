# The map scaler

The map scaler changes the size of a level along each axis. A player asks with the chat's `/scale X/Y/Z` command
(docs/playing-online.md, "Map scaler"). This page says how it works and what the level parser scales.

## The design

- The scale is three integers in hundredths: 100 is 1. Each is from 25 to 300 (`G64_SCALE_MIN`, `G64_SCALE_MAX` in
  weemitt/src/game/g64scale.h; `G64_SCALE_LO`, `G64_SCALE_HI` in src/client/scale.h). No float crosses the network.
- The game keeps it in statics of g64scale.c. They are in the savestate. `G64ScaleHash` goes into the state hash
  (src/rollback/engine_game.c). It is 0 at 1/1/1. The hash at scale 1 is the hash without the scaler.
- The parser (weemitt/src/game/parse.c) multiplies each position and size of the level's file as it reads it. The
  game then builds its collision from the scaled values: `InitPlanes` and `InitPlatformInfo` apply each actor's
  scale. Nothing else in the game changes.
- A player's request is the message scale (0x0A): a number, then x, y and z as u16. The host clamps each value on
  receipt. The host answers with scaleack (0x0B): done, unchanged or refused. A resent request gets the same answer.
- The host follows the rule of the cheats (`g64_scale_allowed`): the host always, the others when the host lets
  everyone. A host without cheats and the level editor refuse every request. `/scale` needs a session: the chat has
  none without one.
- The host keeps the session's scale. Each instance at another scale gets event 0x07 in its confirmed inputs at a
  frame. The event names the instance's players, its level and its world. In the game it sends those players to the
  same level (`G64CheatSend`), as the level select does. The host builds the new instance at the session's scale
  (the start record, then `G64SetScale` in `build_setup`). `find_instance` never puts a player into an instance at
  another scale. While players remain in the old instance, the host places the event again every 40 frames.
- The move (imsg.h, `G64_MOVE_SCALE`) carries the scale. A player who joins late builds the level at it.

## The cap

Each factor is at most 3.

- The meshes' 16-bit vertices don't change. Each actor's scale goes into its matrix, as the game's own scales do.
- The collision planes keep their number. `InitPlanes` and `InitPlatformInfo` compute them in floats from the
  actor's scale.
- The drawing matrices are 16.16 fixed point (`guMtxF2L`). A translation must stay under 32,768.
- The largest collision extent of a retail level is about 10,100 units. Times 3 that is about 30,300.
- At 3 the lowest ground stays above the game's clamp at y -10,000.
- The far clip (`farPlaneDist`, an s16) is scaled by the largest factor and clamped to 32,767. The fog's start and end
  are fractions of the near-to-far range: they need no change.
- At 4 the largest levels would pass 32,767.

Each factor is at least 0.25. At that scale every level from 0 to 41 runs.

## What the parser scales

"Len" means a length scaled by the largest factor. "Smallest" means by the smallest factor. A height of -5,000 or
lower is the game's mark for a hidden object, and stays.

| Token or record | Scaled | Not scaled |
| --- | --- | --- |
| Landscape, background, cameo objects | position, actor scale | rotation |
| LANDSCALE | the scale vector | |
| HAND_START, BALL_START, CAMERA_START | position | |
| The hub's first restart gate | position, for the hub's own entries | |
| Platform: actor, TOKEN_SCALE, POS, POINT | scale, position, path points | speeds, accelerations, turns, waits |
| COLL_OFFSET | the height offset | |
| Buzzer | both ends | |
| Catapult | its hold position | |
| Teleport | the target position | |
| Fan, magnet | length (Len) | |
| Confine | box position and size | |
| Orbit | center | |
| STRETCH | its maximum | |
| Rope, sine and orbit bridges | each point, each platform's scale | |
| Garib, pickup | position | |
| Enemy | position | facing (w), speed, ranges |
| CONFINE_ENEMY | area position and size | |
| Enemy instructions MOVETO, MOVETO2D, FACETO | the point | speeds |
| RANDOMMOVE | box position and size, its slop (Smallest) | |
| CIRCLE | center, radius (Len) | angle speed |
| Other enemy instructions | | distances to the glove, offsets |
| TOKEN_SOUND | position, range (Len), radius (Len) | |
| Tip | position | |
| Fog | far plane (Len, at most 32,767) | color, start and end fractions |
| Wind | position, size, radius (Len) | |
| Water | box position and size, level, its actor's position and scale | |
| Vent | origin | |
| Cameo instructions | positions, except places relative to the glove (targets -4 and -5) | |
| Puzzle conditions 34 to 41 | box and sphere positions, sizes, radii (Len); the cylinder by axis | |
| Puzzle actions | SET_FOG far plane, START_SOUND place and range, CAM_FIXEDPOS, CAM_CIRCLE center, the place of types 14, 15, 17, 18 and 19, SET_WATERLEVEL | camera distances and heights, times, speeds |

Gravity, every speed and acceleration, angles, enemy proximity and attack ranges, camera distances and offsets from
the glove or an enemy stay as they are.

## Limits

- Places that the game's code sets keep their places: the bosses' moves, the intro, and the far-plane values that
  game.c sets for some levels.
- A factor that differs between X and Z is exact only for objects turned about the up axis.
- Platforms and enemies keep their speeds. A scaled path takes longer.
- Enemies see and chase as far as before.

## A script's scale

A pack's script may ask for the session's scale with `game.set_scale` (docs/scripts.md, "Calls for the extra game
modes"). Shrinking World (`packs-extra/shrinking-world`) does.

- The request is game state for one frame (weemitt's g64chaos.c). The host reads it from the instance's reference game
  after each confirmed frame (`host_on_final` in src/client/instances.c).
- The host takes it as an allowed `/scale`: it sets the session's scale, and every instance restarts through event
  0x07. The level editor ignores it.
- A live change of scale isn't possible. Only the parser scales: `InitPlanes` builds the landscape's collision once,
  while the level is read, and the parser places every object then. A scale set while a level runs changes nothing
  until the level starts again.

## Tests

- `make scale` (tests/rom/scale.c): two players and a late joiner. Refused requests and a forged message; 2/1/2 with
  the start at twice its x and z; play; 1.5/0.5/3 once the host lets everyone; the reset; the hub; a level that
  starts after the scale; two levels at once; the level editor and a host without cheats; 0 desyncs and 0 hash mismatches. The control: a scale on one machine alone gives mismatches.
- `make fuzz-scale` (tests/fuzz/scale_fuzz.c): the three parsers, the rule and the chat command.
- `make regress`: at 1/1/1 the logic is the baseline's.
