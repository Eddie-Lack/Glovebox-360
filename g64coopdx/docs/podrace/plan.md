# Glod: the plan

Glod is a pod racing game made as a mod of g64coopdx. A pod is a small cockpit pulled by two engines on cables. Pods
race through Glover's levels. Glod is a private test mod for the owner.

Glod is a tribute to an N64 pod racing game from 1999. That game is the model for how Glod plays. Glod takes ideas
from it, and nothing else: no names, no characters, no code, no data and no numbers. Everything in Glod is set in
Glover's world. Every number in this plan is Glod's own, and tests and playtests tune it.

This file is the record of the work. Each milestone below is marked when it is done.

## Contents

1. [Where it goes](#1-where-it-goes)
2. [The physics](#2-the-physics)
3. [Smooth at 20 frames a second](#3-smooth-at-20-frames-a-second)
4. [The controls](#4-the-controls)
5. [The roster](#5-the-roster)
6. [Stats, parts and wear](#6-stats-parts-and-wear)
7. [The economy](#7-the-economy)
8. [The tracks](#8-the-tracks)
9. [The tournament](#9-the-tournament)
10. [The modes](#10-the-modes)
11. [Computer racers](#11-computer-racers)
12. [Online races](#12-online-races)
13. [The save file](#13-the-save-file)
14. [Menus and the HUD](#14-menus-and-the-hud)
15. [Sounds](#15-sounds)
16. [Secrets and codes](#16-secrets-and-codes)
17. [UI strings](#17-ui-strings)
18. [Tests](#18-tests)
19. [Milestones](#19-milestones)
20. [The owner's answers](#20-the-owners-answers)

## 1. Where it goes

Glod follows Basketball's pattern. The race runs as game code. The pack holds a short script and the new data.

| Part | Where |
| --- | --- |
| The race: pods, laps, checkpoints, bots, damage, the race's phases, the camera, the state hash | `weemitt/src/game/g64pod.c` (`g64pod.h`) |
| The physics, as pure functions on plain numbers | `weemitt/src/game/g64podphys.h` |
| The bots' steering along a racing line, as pure functions | `weemitt/src/game/g64podsteer.h` |
| The road: the line as the race's floor and walls, as pure functions; its drawing; the pack's road maker | `weemitt/src/game/g64podroad.h`, `make_road` and `draw_road` in `g64pod.c`, `packs-extra/glod/make_roads.py` ([redesign.md](redesign.md)) |
| The HUD and the race's screens, drawn in a view draw only | `weemitt/src/game/g64podhud.c` (`g64podhud.h`) |
| The pods' drawing: cockpit, engines, cables, flames | `weemitt/src/game/g64pod.c`, with the models in `weemitt/src/game/g64podmodels.h` |
| The racers: names, stats, open racers, the bots' picks | `weemitt/src/game/g64podroster.h` |
| The script calls (`game.pod...`) | the block "Calls for Glod" in `weemitt/src/port/g64lua.c` |
| The tracks, built on each machine from its own ROM | `src/client/podtrack.c` (`podtrack.h`) |
| The racing line and checkpoint file of a pack, and its reader | `src/client/podline.h` |
| The tournament, the shops and the prize money, as pure functions | `src/client/podecon.h` |
| The save file and its slots | `src/client/podsave.c` (`podsave.h`) |
| The loadout message and the host's checks | `src/client/podpick.h`, `src/client/instances.c` |
| The menus: title, slots, name, tournament, shops, racer select, results | `src/client/podmenu.c`, drawn with `G64Title` panels |
| Engine and race sounds, made in code | `src/client/podsound.c` |
| The pack: script, lines, checkpoints, track changes, models | `packs-extra/glod/` |
| The pods' models, drawn from scratch | `packs-extra/glod/models/make_pods.py` |
| Tests | `tests/net/pod*_test.c`, `tests/fuzz/pod*_fuzz.c`, `tests/rom/podrace.c` |
| Docs | `docs/podrace/plan.md`, `docs/podrace/playing.md`, `docs/podrace/codes.md` |

The rules that hold everywhere:

- With the mod off, `make regress` shows 0 differences. `G64PodHash` is 0 while the mod has never run.
- The race is game state. It sits in one static block of 4-byte words, inside the savestate, and its hash goes into
  `game_hash`.
- The same inputs give the same state hash every frame, on Linux and under Wine. The bots are part of that.
- The physics uses only `+ - * /` and square roots. Directions are unit vectors, not angles. Turns use a fixed
  rotation step that is renormalized with a square root. No `sin`, `cos` or `atan2` runs in game logic.
- A level made from a ROM level is never committed and never sent. Each machine builds it from its own ROM.
- The tournament, the shops and the save are this machine's own. They are not game state. Only a race is.

### How a race runs

1. The menu (this machine) sets up a race: the track, the laps, the mode, the bots and each player's loadout.
2. Single Player starts a one-player session with the Glod pack at the track's level. Online, the host starts it.
3. Each player's loadout goes to the host as a `podpick` message. The host checks it and puts it into the confirmed
   inputs as an event at a frame.
4. The game parks each glove and its ball, and puts a pod at the grid. The race runs.
5. At the end, the race's result is read from the game. The menu pays the prize, adds wear and writes the save.

## 2. The physics

Units are the game's world units. Times are logic frames: 20 a second. Each logic frame runs 4 substeps. All numbers
here are start values for tuning.

### The pod's state

| Field | Meaning |
| --- | --- |
| `pos`, `vel` | the cockpit's place and velocity |
| `fwd` | a unit vector: the way the pod faces, flat in x and z |
| `yawRate` | the turn rate now, in rotation steps a frame |
| `pitch` | -1 (nose up) to 1 (nose down), eased toward the stick |
| `roll` | -1 (on its left side) to 1 (on its right side), eased toward the C buttons |
| `ground`, `normal`, `air` | the ground's height and its normal under the pod; the frames in the air |
| `heat[2]` | each engine's heat: 0 to 100 |
| `wear[2]` | each engine's damage: 0 to 100 |
| `fire[2]` | frames each engine has burned |
| `boostCharge`, `boostTime` | the boost meter, and the frames of the boost so far |
| `slide`, `snap` | the slide button held; frames of extra grip after it is let go |
| `repairing` | the repair button held |
| `gate`, `lap`, `lapTimes` | the next checkpoint, the lap, each lap's time |
| `respawn` | frames until the pod comes back after an explosion |

The engines' places are drawn only. They trail behind the cockpit on a spring and do not collide.

### Speed

- Thrust: `a = accel * (1 - (v / top)^2)` while the throttle is held. `v` is the forward speed.
- Without throttle, the pod coasts. Drag takes 1% of the speed each frame.
- The air brake takes `brake` from the speed each frame.
- Start values: top speed 36 to 52 units a frame (720 to 1040 units a second). The full roster spans about a third.
  Acceleration reaches 90% of top speed in 3 to 6 seconds.
- Each engine gives half the thrust. A damaged engine gives less. The pod pulls toward its stronger side, and the
  steering must hold it straight.

### Steering

- The stick's x sets a target turn rate. The turning stat sets how fast `yawRate` moves toward it.
- The highest turn rate is the same at any speed. The short line is the fast line.
- Grip: each substep, the sideways part of `vel` shrinks by the traction stat's share. The rest of the speed turns
  toward `fwd`.
- Slide (held): grip is half. The pod's nose swings faster than its path.
- Snap: when slide is let go, grip is doubled for 6 frames. The path swings to the nose. A slide gives no speed.
- Momentum: a pod in the air keeps its velocity. Steering in the air turns the nose only.

### Pitch and roll

- Stick forward: nose down. +4% top speed, -25% turn rate. It charges the boost.
- Stick back: nose up. -6% top speed, +20% turn rate. In the air, gravity is 30% weaker.
- C-left or C-right held: the pod rolls onto that side over 5 frames. A rolled pod is 40% as wide. It turns 15%
  tighter, and leaves a ramp with 10% more lift.

### Hover, ground and jumps

- The pod floats 10 units over the ground. Four probes (front, back, left, right) read the ground's height with the
  game's `Altitude`. They give the ground's height and slope.
- A spring holds the pod at its height. It has strong damping: the pod follows bumps but does not bounce on them.
- Gravity is 2.2 units a frame each frame. That is stronger than the glove's, for short heavy jumps.
- A pod leaves the ground when the ground drops away faster than the spring can follow. A ramp throws the pod.
- A landing faster than 18 units a frame down damages both engines by the excess, 1 wear for each unit.
- Water: the pod hovers over water as over ground, 20% slower.
- Out of the level: a pod that falls 600 units below the last ground, or under the game's death plane, comes back at
  its last checkpoint after 2 seconds.

### Walls and other pods

- Each substep sweeps the pod's path with the game's collision (as `G64ForgeSight` does). A hit stops the pod at
  the wall. The part of the velocity into the wall bounces back at 30%. The rest slides along the wall.
- Damage from a wall is 0.8 wear for each unit of speed into the wall past 6 units a frame. It goes to the engine on
  the side that hit. A hit at top speed takes about a third of an engine. A hard hit ends a boost.
- Pods are circles in x and z (radius 14, or 6 rolled) with a height. Two pods that touch push apart. Each takes
  damage from their closing speed: 0.5 wear for each unit past 6. A faster pod pushes a slower one sideways.
- Moving platforms carry a pod as they carry the glove.

### Boost

- Ready: above 60% of top speed, while not repairing and no engine burns.
- Charge: nose down on the ground fills the meter in 12 frames. A jump keeps the charge. The meter empties when
  the pod drops below the ready speed.
- Fire: with a full meter, let go of the throttle and press it again within 8 frames. Hold it to keep boosting.
- Speed: top speed rises to 125%, and to 140% over the next 3 seconds of boost.
- Heat: each engine heats by 1.4 a frame while boosting. It cools by the cooling stat's rate otherwise.
- Ends: throttle let go, air brake, a hard hit or an engine on fire.

### Heat, fire and explosions

- At 85 heat, the HUD warns and a sound plays.
- At 100 heat, the engine catches fire. A burning engine adds 1.2 wear a frame and gives half thrust.
- A burning engine that reaches 100 wear explodes. Wall hits that take an engine to 100 also explode it.
- An explosion: the pod stops, burns and breaks apart. It comes back at the last checkpoint after 3 seconds, with
  each engine at 60 wear and no heat.

### Repair while driving

- Repair (held) takes wear off both engines at the repair stat's rate. It puts out a fire after 10 frames.
- While repairing, top speed is capped. The cap is 55% of top speed at the lowest repair stat and 75% at the
  highest. Turning is 10% weaker.
- Repair cannot run while boosting.

### The stats in the physics

Each stat is a number from 0 to 200. A stat maps to a physics value along a straight line between a low and a high
end. The table gives the start values.

| Stat | 0 | 200 |
| --- | --- | --- |
| Top speed | 32 units a frame | 56 |
| Acceleration | 90% of top in 7 s | in 2.5 s |
| Turning (how fast the turn rate builds) | 0.15 of the gap a frame | 0.6 |
| Traction (sideways speed kept each substep) | 92% | 70% |
| Air brake | 0.8 units a frame | 4.0 |
| Cooling | 0.4 heat a frame | 1.6 |
| Repair | 0.3 wear a frame | 1.5 |

## 3. Smooth at 20 frames a second

The game's logic runs 20 frames a second. A fast pod moves 50 units or more in one frame. Glod keeps it smooth and
exact in these ways.

- **Drawn frames blend logic frames.** The renderer already draws frames between two logic frames
  (`gfx_interp.c`). The pods and the camera are drawn through the same matrices, so they blend too. The window's
  frame rate is the screen's.
- **4 substeps a frame.** The physics moves the pod in 4 equal parts. Each part sweeps its own path. A wall is never
  skipped. Each part also turns the pod by a quarter of the frame's turn, so a curve stays a curve.
- **The turn rate builds.** The stick sets a target rate, not a heading. The rate moves toward it over a few
  frames. One frame's input never jerks the pod.
- **The camera springs.** The chase camera sits behind and above the pod. It follows a point ahead of the pod on a
  stiff spring, and it leans with the turn. The spring smooths each frame's step.
- **Input once a frame.** The stick and buttons are read once a logic frame, as the game does. The delay is at most
  50 ms. Online, rollback hides the network's delay.

## 4. The controls

The owner chose this layout on 18 December 2026 (section 20).

| N64 | Race | Menus |
| --- | --- | --- |
| Stick left and right | Steer | Move |
| Stick forward and back | Nose down and nose up | Move |
| A (held) | Throttle. Let go and press again with a full meter: boost | Choose |
| B (held) | Air brake | Back |
| Z (held) | Slide | |
| R (held) | Repair | Next page |
| C-left and C-right (held) | Roll onto the left or right side | |
| C-up | Next camera | |
| C-down (held) | Look behind | |
| L | Map, positions or nothing | Previous page |
| Start | Pause | |

The keyboard and the pad use the program's mapping to N64 buttons (`docs/guide/Controls.md`). With its defaults:

| Key | N64 | Race |
| --- | --- | --- |
| `W` `A` `S` `D` or arrows | Stick | Steer, nose |
| `C` | A | Throttle |
| `X` | B | Air brake |
| `Left Shift` or `Z` | Z | Slide |
| `R` or `E` | R | Repair |
| `J` and `L` | C-left, C-right | Roll |
| `I` | C-up | Camera |
| `K` | C-down | Look behind |
| `Space` or `Q` | L | Map |
| `Enter` | Start | Pause |

A pad (XInput layout) with the program's defaults: left stick steers, A throttle, X air brake, left trigger slide,
right shoulder repair, the right stick's left and right roll, its up camera and its down look behind, the left
shoulder map, Start pause.

## 5. The roster

24 racers. 16 are open at the start. 8 start locked. Each has a pod of its own look, drawn from scratch. The pilot
in the cockpit is a model read from the player's ROM, or a new model drawn from scratch where it says "new".

A pilot from the ROM is a model of the game's own, found by name in the level's loaded banks. It shows only where an
actor of the level uses that model, at that actor's size times 0.45. Elsewhere the pilot is the glove. A closed
cockpit raises its pilot. `podrace ROM models LEVEL` lists a level's models and its actors' models, scales and types:
the scan that chose them. The names are Glod's own.

| # | Racer | Pilot | Pod | Open | Strong | Weak |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Glover | the glove (ROM) | Palm Rocket: a white cockpit like an open palm, two red engines | yes | all round | |
| 2 | Finn | a fish of Atlantis (ROM: `LFsBody`) | Bubbler: a glass bowl cockpit, coral engines | yes | traction | top speed |
| 3 | Pinch | a lobster of Pirates (ROM: `Lob_Bod`) | Clawbarge: two claw-shaped engines | yes | air brake | turning |
| 4 | Giggles | a creature of Carnival (ROM: `chuckhe`) | Big Top: a striped tent cockpit | yes | acceleration | cooling |
| 5 | Quackers | a creature of Carnival (ROM: `dennisb`) | Shooting Gallery: two tin-duck engines | yes | turning | repair |
| 6 | Barnacle | a chest of Pirates (ROM: `chestba`) | Plank Runner: a barrel cockpit, cannon engines | yes | top speed | traction |
| 7 | Squawk | a creature of Pirates (ROM: `swishhe`) | Crow's Nest: a basket cockpit, sail fins | yes | turning | air brake |
| 8 | Rumble | a dinosaur of Prehistoric (ROM: `RapHear`) | Fossil Fury: bone engines | yes | top speed | turning |
| 9 | Ugg | a creature of Prehistoric (ROM: `crumpet`) | Stone Roller: round stone engines | yes | repair | acceleration |
| 10 | Wisp | a creature of Fear (ROM: `eth_che`) | Lantern: a lamp cockpit, candle engines | yes | cooling | traction |
| 11 | Hexa | a creature of Fear (ROM: `KBody`) | Cauldron: a pot cockpit, broom engines | yes | acceleration | repair |
| 12 | Zorp | a saucer of Space (ROM: `Yoofo`) | Saucer Sled: dish engines | yes | traction | cooling |
| 13 | Rivet | a creature of Space (ROM: `SukBody`) | Tin Can: a riveted can, coil engines | yes | repair | top speed |
| 14 | Thimble | new: a thimble | Sewing Kit: needle engines | yes | cooling | acceleration |
| 15 | Spool | new: a spool of thread | Bobbin: two bobbins, thread for cables | yes | traction | air brake |
| 16 | Button | new: a big coat button | Four Holes: a flat button cockpit | yes | all round, low | |
| 17 | Mitzi | new: a mitten | Snowdrift: wool-wrapped engines | locked | turning | top speed |
| 18 | Knotty | new: a ball of yarn | Tangle: yarn engines | locked | acceleration | traction |
| 19 | Sockeye | new: a sock | Heel Toe: a sock cockpit, two shoe engines | locked | top speed | repair |
| 20 | Garibaldi | new: a gold five-point star | Star Card: card-shaped fins | locked | cooling | turning |
| 21 | Bolt | new: a gray figure with two sparking rods | Spark Coil: lightning-rod engines | locked | top speed | cooling |
| 22 | Cross-Stitch | new: a black figure with a red cross stitch | Fist: a black cockpit, spiked engines | locked | top speed, turning | repair |
| 23 | The Ball | Glover's ball (ROM: `gball`) | Bounce: the ball itself, rolled between two engines | secret | acceleration, turning | air brake |
| 24 | The Wizard | new: a figure in a purple robe and a pointed hat | Spellbook: a book cockpit, star engines | secret | everything high | |

The screen shows the names in capitals. The pod Crow's Nest shows as `CROWS NEST`: the game's font has no
apostrophe.

The stats, the names and the open racers are in `weemitt/src/game/g64podroster.h`.

### The pods' models

Each pod is drawn from simple shapes (boxes, cylinders, cones, spheres, bars and plates) by
`packs-extra/glod/models/make_pods.py`, which writes `weemitt/src/game/g64podmodels.h`: a cockpit, an engine and a
pilot for each pod (the pilot empty for one from the ROM). Each pod's design follows its racer: a crab's shell with
legs and claw engines, a lantern with candle engines, a spell book with wand engines. A cockpit has hover pads with
lamps and a hitch at its nose for the cables. An engine has a mouth with a fan and an exhaust bell with a lit throat,
where its design allows one.

The light is baked into the vertices' colors. Round shapes are lit along their own normals, which makes them look
round. The light has a key from above, a fill from behind, a share from the sky and the ground, and a highlight on
the glossy colors: metal, glass and paint shine, and wood, wool and stone don't. A mesh is darker at its bottom. Lamp
colors are drawn as they are.

Each pod has a second set of meshes with fewer triangles: the far models. A view draws its own pod and the 5 nearest
pods within 700 units in full, and the others with the far models. A draw that no one sees uses the far models for
every pod. The frame's graphics list holds 20,000 commands: a model that would pass 18,500 is left out. A racer's
models go onto the game's heap the first time a pod needs them, in the race's logic. The game draws the engine twice.

### The pods' effects

The solid parts, in every draw:

- The cockpit and each engine ride up and down a little, each in its own time.
- Two cables run from the hitch to each engine. They hang at rest and pull straight at speed.
- A flap stands out from each engine while the pilot holds the air brake.
- An engine turns darker with wear and red with heat. A burning engine is orange.
- A wrecked pod's parts fly out and fall.

The lights and smoke come after every solid part, see-through, in a view only. Their shapes (a flame, a puff and a
flat shadow) are the last set in `g64podmodels.h`:

- a shadow on the ground under the cockpit and each engine, fainter the higher the pod flies;
- each engine's flame: short and blue on the throttle, longer with speed, long and white-blue in a boost, a small
  orange glow at rest;
- the binder between the engines: a white line with a glow in the racer's color and a spark that jumps along it;
- a red glow round an engine past the heat warning, and flames on a burning engine;
- smoke from a worn engine: gray from 45 wear, black and thicker from 75;
- sparks at the engines during a repair;
- dust behind a fast pod on the ground, and spray over water;
- a wreck's fireball and a column of smoke.

The effects read the race's state and change nothing. Their flicker comes from the race's frame.

The racer select (`game.pod_pick`) comes before the countdown. Each player steps through the open racers with the
stick and picks with A. B takes a pick back. The camera circles the player's pod, and the screen shows the names, the
seven stats as bars and the seconds left. The countdown starts once every player has picked, or when the time is up.
The bots then take open racers that no player has, in an order from the session's seed. A player keeps the last
pick for the next race.

Locked racers open by beating them on their home track in the tournament (section 9). Secret racers open by codes
or by a secret (section 16).

Each racer's seven base stats sum to 700, give or take 40. "Strong" is 130 to 160. "Weak" is 50 to 70. The Wizard's
sum is 980. Final numbers are set in milestone 5 and tuned by races between bots.

## 6. Stats, parts and wear

The seven stats are top speed, acceleration, turning, traction, air brake, cooling and repair. Each stat has one
part line. A pod has one part from each line.

| Stat | Part line |
| --- | --- |
| Top speed | Thrusters |
| Acceleration | Intakes |
| Turning | Fins |
| Traction | Skids |
| Air brake | Flaps |
| Cooling | Radiators |
| Repair | Patch kits |

- Each line has 6 grades. Grade 1 is the stock part. Each grade above adds 12 to its stat at full condition.
- A part has a condition from 0% to 100%. A worn part gives its grade's bonus times its condition. Grade 1 does not
  wear.
- After a race, the race's damage spreads over the parts above grade 1 at random from the race's seed: 1% of
  condition for each 4 units of engine wear taken. Each explosion takes 15% more from one part.
- The racer select screen and the shops show each stat as a bar: the racer's base, the parts' bonus and the wear in
  three shades.

## 7. The economy

The money is garibs (shown as a garib icon and a number).

| Thing | Rule |
| --- | --- |
| A new part | grade 2 costs 150. Each grade above costs about 1.9 times the one before: 150, 285, 540, 1,030 and 1,955 |
| Trade-in | 40% of the part's price, times its condition |
| Junkyard parts | grades 2 to 5, condition 25% to 80%, priced at 30% of new times the condition. 6 parts are on sale. They change after each race, from the race's seed |
| Repair helpers | up to 4. The first costs 200, each one more costs 100 more. After each race, each helper mends 10% of one worn part |
| Repair at the shop | 1 garib for each 1% of one part |
| A race's purse | 600 in the first circuit, 400 more in each circuit after. `PRO`, `ACE` and `WIZARD` pay 1.5, 2.25 and 3 times more |
| A race's entry | free. A race may be run again, for 10% of its purse |

The prize split is chosen before each race:

| Split | 1st | 2nd | 3rd | 4th |
| --- | --- | --- | --- | --- |
| `SHARE` | 40% | 28% | 20% | 12% |
| `TOP 3` | 60% | 28% | 12% | |
| `WINNER` | 100% | | | |

The numbers are tuned so a player who wins about half the races can afford grade 4 in most lines by the fifth
circuit. The rules are in `src/client/podecon.h`. In the unit test, a player who wins every other race and is third
in the rest, with `SHARE`, repairs every part after each race and still has 6 lines at grade 4 after the fifth
circuit. A pure unit test (`podecon_test.c`) plays a whole tournament with fixed placings and checks that.

## 8. The tracks

The tracks of this section were the first design: each level as it is, with a racing line through it. They are gone
from the pack. Glod's 22 tracks are roads now: [redesign.md](redesign.md) has their design, the track list and the
circuits. This section stays as the record of the first design. The racing line, the hazards, the boost strips and
the scale are still used by the roads. The shortcuts and the decks are in the game's code but no road uses them.

Every playable level of Glover is a track: 43 tracks. A track is the ROM's level, built on each machine from its own
ROM, plus the pack's changes. The pack holds only what is new:

- the racing line: points along the track, with a width at each point and the alternatives (shortcuts);
- the checkpoints: gates across the line, which a pod must pass in order;
- the grid: the start places;
- the changes: objects of the level taken out (enemies, garibs, pick-ups, the glove's puzzles), new objects added
  (ramps, bridges, barriers, boost strips, signs), and the scale;
- the new models.

The builder (`podtrack.c`) works as the canvas and Non-stop's super-wayroom do. It reads the level from the ROM,
keeps what the track needs, adds the pack's objects and gives the level to the game. It writes nothing to disk.

### Making the lines

The line tool (`tests/rom/podline.h`, run as `build/tests/podrace ROM line LEVEL SX SY SZ lap|end`; `make podlines`
runs it for each track) loads a level headless at its scale and maps its floor on a grid of 40-unit cells. A pod may
go from one cell to the next when the rise is at most 34 units (under the pod's step of 36), the drop at most 300
units, and no wall stands 37 units over the floor between them. The tool finds the cheapest path from the start
through the restart gates and back (a lap) or to the exit (an end). A lap with fewer than two gates goes to the
farthest cell it can reach and back. The path keeps to the middle of the floor, and a way back keeps 4 cells away
from the way out. The tool makes the path into points about 100 units apart, each with a half width from the room
on each side (30 to 300 units). Its output is a line of Lua with points and widths: the pack's own data, with no data
from the ROM in it. `PODLINE_MAP=FILE` writes the map with the line as a gray picture, and `PODLINE_REACH=FILE` the
cells reachable from the start in blue. Lines are then fixed by hand where a playtest shows a problem.

### Decks: bridges and ramps

A deck is a straight strip from one point to another, with a half width. The pack lists a track's decks
(`game.pod_decks`). A pod drives on a deck as on the level's floor: the deck's height goes from one end to the other.
A deck has no walls; a pod can fall off its sides. Each machine draws the decks as planks. A track has at most 48
decks.

The line tool places the decks. When no path joins two waypoints, it looks at the floor it can reach and the floor
that leads to the next waypoint. For each cell at the rim of the first, or any third cell on it, it takes the best
cell at the rim of the second: the shortest, with the least rise. A deck may be at most 5000 units long and rise at
most half its length, and its way must be clear of walls. The tool takes the best pair that passes, adds the deck and
looks for the path again, up to 12 decks a leg. It prints the decks with the line.

### The milestone 4 scan

The first scan ran the tool on every level at its start scale. It found these problems, and the second scan the
results below:

- Hubs 1, 2 and 5 did not start at their scale in the tool. Runs at the same time shared one script file; each level
  now has its own.
- Pirates 1 and Fear 1 were too big for the grid of 40-unit cells. The cell now grows with the level.
- Most levels have gaps on the way to the exit. Decks bridge them.
- A grid sees only the highest floor at each place. Where floors lie over each other, some exits stay out of reach.
  Those tracks become laps on the floor a pod reaches from the start.

The third scan made the tracks in the pack (`packs-extra/glod/make_tracks.py` writes them into `script.lua`). A lap
whose floor round the start reaches less than 2500 units takes far places from all the level's floor, with decks. A
track keeps a line of 20 points or more. A level with no such line gets a sky track: an oval of 14 decks over the
level, 3000 units long with ends of radius 800, raised until no wall touches it. All 43 levels have a track:

- Point-to-point: Atlantis 1, 2 and 3, Carnival 1, Pirates 1, Fear 3 and Space 1.
- Sky: Carnival bonus, Pirates 3 and bonus, Prehistoric 1, Fear boss and bonus, Space 3 and Space boss 2.
- Laps: the others. Where a level's exit is out of the grid's reach, its track became a lap.

`make podrace` round 4 races every track with one player and three bots at WIZARD: a bot finishes each. The bots
fell 124 times over all 43 tracks, most on Fear 3, Fear 1, Carnival 1 and Carnival 3. Three changes brought that down
from about 400:

- A gentle slope (up to 0.55) carries a pod and no longer throws it off its top. A steeper one, a kicker, still does.
- A pod that falls comes back at the line's next point, facing along the segment after it: past the turn it missed.
- Bots brake earlier for turns, and drive slower on narrow stretches: a half width under 180 units allows less speed.

The sky tracks first had the same shape. Each now has its own (see "Sky shapes").

### Sky shapes

A sky track is a closed shape of decks: 24 corners joined by straight decks, 160 units in half width. Each shape
turns no tighter than about 600 units. The shapes:

| Level | Shape |
| --- | --- |
| Carnival bonus | a round triangle |
| Pirates 3 | a figure eight: the second pass of the middle runs 320 units under the first |
| Pirates bonus | two round ends with a waist |
| Prehistoric 1 | a square with round corners |
| Fear boss | an oval that climbs 400 units on one side and falls on the other |
| Fear bonus | an egg: one end wide, the other narrow |
| Space 3 | four round corners with the sides bent in |
| Space boss 2 | the oval of 14 decks |

A level that gets a sky track later takes a shape by its number.

### Lap and point-to-point

- Lap track: the line closes on itself. A race is 3 laps (2 for long tracks, 5 for arenas).
- Point-to-point track: start to finish, once. The finish is at the level's exit.

### Scale

The map scaler (`docs/map-scaler.md`) makes a level bigger for pods. Each factor is from 0.25 to 3. The table gives
the start scale as x/y/z. y stays lower than x and z so jumps don't grow as much as distances.

### The track list

| Level | Track | Kind | Scale | Changes |
| --- | --- | --- | --- | --- |
| Training course | Practice Run | lap | 2.5/0.4/2.5 | the course's obstacles kept as gates; a loop back to the start. At y 0.4 every step is under a pod's climb. Until the pit is bridged (milestone 4), the lap turns before it |
| Hub 1 | Castle Lawn | lap | 2/1.5/2 | a loop round the castle's grounds |
| Hub 2 | Moat Run | lap | 2/1.5/2 | the loop the other way, through the moat's edge |
| Hub 3 | Tower Sprint | point-to-point | 2/1.5/2 | from the gate to the top of the paths |
| Hub 4 | Fountain Loop | lap | 2/1.5/2 | round the fountain, a short fast lap |
| Hub 5 | Garden Gauntlet | lap | 2/1.5/2 | the hedges as walls, a narrow line |
| Hub 6 | Bridge Dash | point-to-point | 2/1.5/2 | across the bridges, with ramps over gaps |
| Hub 7 | Courtyard Kart | lap | 2.5/1.5/2.5 | a tight lap with hairpins |
| Hub 8 | Grand Castle | lap | 2/1.5/2 | the longest loop of the hub, all paths |
| Crystal cave | Crystal Cave | lap | 3/2/3 | round the cave's rim and through its middle |
| Atlantis 1 | Shallows | point-to-point | 2/1.5/2 | bridges over deep water, the start to the exit |
| Atlantis 2 | Pipeworks | point-to-point | 2/1.5/2 | the pipes as tunnels |
| Atlantis 3 | Whale Run | point-to-point | 2/1.5/2 | ramps over the gaps |
| Atlantis boss | Shark Pool | lap | 3/1.5/3 | an oval round the arena, the boss taken out |
| Atlantis bonus | Bubble Chute | point-to-point | 2/1.5/2 | the bonus run, walls added at its edges |
| Carnival 1 | Midway | point-to-point | 2/1.5/2 | through the stalls |
| Carnival 2 | Fun House | point-to-point | 2/1.5/2 | the fans kept as hazards |
| Carnival 3 | Big Wheel | point-to-point | 2/1.5/2 | ramps between the rides |
| Carnival boss | Ringmaster's Ring | lap | 3/1.5/3 | an oval round the arena |
| Carnival bonus | Coaster | point-to-point | 2/1.5/2 | the bonus run |
| Pirates 1 | Harbor | point-to-point | 2/1.5/2 | along the docks, over the water |
| Pirates 2 | Cove | point-to-point | 2/1.5/2 | through the caves |
| Pirates 3 | Shipwreck | point-to-point | 2/1.5/2 | across the ships' decks, with ramps |
| Pirates boss | Cannon Deck | lap | 3/1.5/3 | an oval round the arena |
| Pirates bonus | Treasure Slide | point-to-point | 2/1.5/2 | the bonus run |
| Prehistoric 1 | Tar Pits | point-to-point | 2/1.5/2 | the tar slows pods |
| Prehistoric 2 | Lava Falls | point-to-point | 2/1.5/2 | the lava sets engines on fire |
| Prehistoric 3 | Fossil Canyon | point-to-point | 2/1.5/2 | the canyon's floor, with ramps |
| Prehistoric boss | Volcano Ring | lap | 3/1.5/3 | an oval round the arena |
| Prehistoric bonus | Bone Run | point-to-point | 2/1.5/2 | the bonus run |
| Fear 1 | Graveyard | point-to-point | 2/1.5/2 | between the graves |
| Fear 2 | Haunted Hall | point-to-point | 2/1.5/2 | through the halls |
| Fear 3 | Crypt Climb | point-to-point | 2/1.5/2 | up the crypt, with ramps |
| Fear boss | Moon Court | lap | 3/1.5/3 | an oval round the arena |
| Fear bonus | Spook Slide | point-to-point | 2/1.5/2 | the bonus run |
| Space 1 | Launch Pad | point-to-point | 2/1.5/2 | low gravity kept |
| Space 2 | Moon Base | point-to-point | 2/1.5/2 | through the base |
| Space 3 | Asteroid Belt | point-to-point | 2/1.5/2 | bridges between rocks |
| Space boss 1 | Docking Ring | lap | 3/1.5/3 | an oval round the arena |
| Space boss, between | Warp Tunnel | point-to-point | 2/1.5/2 | a secret track |
| Space boss 3 | Core Ring | lap | 3/1.5/3 | an oval round the arena |
| Space bonus | Star Slide | point-to-point | 2/1.5/2 | the bonus run |
| Wayroom | Wayroom | lap | 3/1.5/3 | a secret track: a lap round the room |

The kinds, scales and changes are start values. The scan in milestone 4 may change them. The plan will then say what
was changed and why.

### Shortcuts and hazards

- Each track has at least one shortcut: a second branch of the line that is shorter and harder. A rolled pod fits
  some. Others need a jump.
- Hazards come from the level where they fit: water, lava, tar, fans, wind, moving platforms, spikes. New hazards
  are added where a track has none: fire jets and swinging barriers, drawn from scratch.
- A boost strip (new) speeds a pod without heat. Each track has up to three.

### Shortcuts

The line tool finds each track's shortcuts after its line (`pl_cuts` in `tests/rom/podline.h`). A shortcut is a
narrow deck, 50 units in half width, straight from one point of the line to a later one. It skips at least 10
points, and less than a quarter of the line's segments, so it passes at most one checkpoint. It is 250 to 2500 units
long, at most 55% of the way it skips, and rises at most 0.3 for each unit. It saves at most a fifth of the
whole line. Its way must be clear of walls at a
pod's side, and no floor may stand over its deck. The tool takes the two that save the most way and don't overlap.

The pack lists each track's shortcuts (`game.pod_cuts`) and their decks. In the race, a pod between a shortcut's
start and its end may be on it: its place on the line is searched near the shortcut's end too. A WIZARD takes every
shortcut. An ACE takes every other one, by its number and lap. A bot on a shortcut drives a line of its own: the
shortcut's two ends, then the line's next six points. ROOKIE and PRO bots keep to the line.

### Hazards

The game places a track's hazards at the grid, from the racing line (`g64ps_hazards` in `g64podsteer.h`). Every
machine places the same ones. A track gets one for each 1500 units of line, and at most four. They are spread evenly
over the line's middle 70%, and stay 300 units from a boost strip. They take turns: a fire jet, then a sliding
barrier. A barrier needs a half width of 120 units; where the line is narrower, a jet takes its place. A bot moves
across the line for a hazard 400 units ahead or nearer: away from a jet's side, and to the side a barrier won't be on
when it gets there.

- A fire jet stands to one side of the line, at half its width. The sides take turns. It burns 20 frames of each 60,
  and sputters for the 10 before. Its flame is 34 units across and 90 high. Each frame in the flame adds 6 heat to
  both engines. An engine at full heat catches fire.
- A sliding barrier hangs from a rail across the line. It is a quarter of the line's half width long and 50 high. It
  slides from one side to the other and back in 80 frames. A pod that hits it bounces off as from a wall, and takes
  wear as from a wall. On a road a pod breaks through it: the pod keeps 70% of its speed and each engine takes 3
  wear, once in 20 frames.

Each machine draws them: the jet as a gray nozzle with an orange and yellow flame, the barrier in red and white on a
gray rail with two posts.

### Boost strips

The game finds a track's boost strips at the grid, from the racing line (`g64ps_strips` in `g64podsteer.h`). Every
machine finds the same ones. A straight is a run of segments that stay within about 10 degrees of its first segment's
way and rise at most 0.2 for each unit along. A straight of 700 units or more gets a strip. The longest three
straights get one each. A strip starts a quarter of the way along its straight. It is 40% of the straight long, and
at most 260 units. Its half width is half the line's, and at most 40 units. A strip whose ends have no ground under
them is left out.

A grounded pod over a strip gets up to 4 units a frame more speed along its facing, up to 1.35 times its top speed.
It gets no heat. A pod slower than a quarter of its top speed is not pushed. The speed past top falls off after the
strip, as after a boost. Each machine draws a strip as eight flat tiles in two colors: light blue and white.

## 9. The tournament

Eight circuits. Each circuit is a set of races. A circuit's result is the sum of points from its races.

| Circuit | Tracks | Opens |
| --- | --- | --- |
| Castle Cup | Practice Run, Castle Lawn, Moat Run, Crystal Cave | at the start |
| Atlantis Cup | Shallows, Pipeworks, Whale Run, Bubble Chute, Shark Pool | Castle Cup in the top 3 |
| Carnival Cup | Midway, Fun House, Big Wheel, Coaster, Ringmaster's Ring | Atlantis Cup in the top 3 |
| Pirates Cup | Harbor, Cove, Shipwreck, Treasure Slide, Cannon Deck | Carnival Cup in the top 3 |
| Prehistoric Cup | Tar Pits, Lava Falls, Fossil Canyon, Bone Run, Volcano Ring | Pirates Cup in the top 3 |
| Fear Cup | Graveyard, Haunted Hall, Crypt Climb, Spook Slide, Moon Court | Prehistoric Cup in the top 3 |
| Space Cup | Launch Pad, Moon Base, Asteroid Belt, Star Slide, Docking Ring, Core Ring | Fear Cup in the top 3 |
| Crystal Cup | Tower Sprint, Fountain Loop, Garden Gauntlet, Bridge Dash, Courtyard Kart, Grand Castle, Warp Tunnel, Wayroom | every other cup won at this difficulty |

- A race has 12 racers: the player and 11 bots.
- Points: 10, 8, 6, 5, 4, 3, 2, 1 for places 1 to 8.
- Each race of a circuit must be finished in the top 4 to go on. Else the player runs it again (section 7).
- Winning a race beats the race's home racer, if it is locked. That racer opens. Each locked racer has a home track:
  Mitzi Tar Pits, Knotty Fun House, Sockeye Harbor, Garibaldi Crystal Cave, Bolt Haunted Hall, Cross-Stitch Core Ring.
- Difficulties: `ROOKIE`, `PRO`, `ACE`. `ACE` opens when every circuit is won at `PRO`. A secret fourth, `WIZARD`,
  opens when every circuit is won at `ACE`. Each difficulty keeps its own circuits.

## 10. The modes

| Mode | What it is |
| --- | --- |
| `TOURNAMENT` | the circuits, the money, the shops and the parts (section 9) |
| `FREE PLAY` | any open track, any open racer, stock or this save's parts, any number of bots and laps, no money |
| `TIME TRIAL` | one racer alone on a track. The best time and its ghost are kept for each track and racer |
| `ONLINE` | up to 16 players and bots, with the host's rules (section 12) |
| `GARIB DASH` (new) | garibs lie along the line. Each one cools both engines and fills the boost meter. Most garibs at the finish wins, with place as the tie-break |
| `BALL RUN` (new) | each pod tows Glover's ball on a cable. A hard hit or a jump that's too high drops the ball. A pod must go back for it. A pod without its ball can't finish |
| `LAST GLOVE` (new) | at the end of each lap, the last pod is out. The last pod left wins |
| `WATCH` (new) | 16 computer racers race, and the players watch. Each machine's own cameras show the race |

The time trial's ghosts are a pod's place and pose each frame. Each is kept in a file on this machine, beside the
save. A ghost is drawn in a view draw only and changes nothing in the game.

How the modes are built (milestone 7):

- The game takes the mode from `game.pod_mode`. The pack's option `MODE` passes it on.
- Garib Dash: up to 24 garibs float at even steps along the line. A taken garib comes back after 15 seconds. The
  results order the pods by their garibs, then by their places.
- Ball Run: the ball trails 34 units behind its pod. A hit harder than the one that ends a boost, or a landing 6 units
  a frame past a safe one, drops it. A pod takes it back within 36 units. A bot can't drive back along the line: it
  comes back on the line with its ball, as after a fall.
- Last Glove: when the leader starts a lap, the last pod still in is out. Its place is the number of pods still in.
  On a point-to-point track nobody starts a lap, and the mode plays as a race.
- Free play, the time trial and the three new modes use the setup page (section 14). They pay no money and wear no
  parts. A finished race keeps its best time on the track.
- The time trial has no bots. The run is recorded at each frame of the race's clock on this machine. When it is
  faster than the ghost of its track and racer, it becomes the new ghost (`src/client/podghost.c`). A reversed track
  has no ghost.

## 11. Computer racers

Bots drive with the same physics as players. Each frame, a bot's steering makes a stick and buttons. The physics
then runs as for a player.

- **The line.** A bot follows the track's racing line. It keeps its own offset across the line's width, from the
  race's seed. It takes a shortcut by its skill and its seed.
- **Look ahead.** It steers at a point ahead on the line. The distance grows with its speed. It eases off and brakes
  for a turn ahead that is sharper than its speed allows.
- **Pods near it.** It steers out of the way of a pod ahead, and blocks one behind on `ACE`.
- **Boost and heat.** It boosts on straights. A better bot stops before 85 heat. A worse one sometimes overheats.
- **Repair.** It repairs when an engine is past 60 wear, or on fire. A better bot waits for a straight.
- **Mistakes.** Each bot has a mistake rate: a late turn, a wall clipped. The race's seed decides when.
- **Skill.** Each difficulty sets the bots' speed share, their look ahead, their mistakes and their boost use. Each
  bot has its own racer and parts. Its parts' grade grows with the circuit.
- **Catch-up.** On `ROOKIE` and `PRO`, a bot far behind the leader gets up to 4% more top speed. On `ACE` and
  `WIZARD`, none.

The steering is pure code (`g64podsteer.h`) with unit tests.

### Watched races

A watched race is the mode `WATCH` (`game.pod_mode(4)`, the option `MODE` at 4).

- The grid holds 16 computer racers at the race's difficulty. No player has a pod. Every player's glove is parked,
  and so is the glove of a player who joins later. The race ends 3 seconds after the last pod's finish, or 60
  seconds after the first pod's.
- The race is part of the game's state as any race is. The cameras are not: each machine runs its own camera
  director (`src/client/podwatch.c`), which reads the race and the level and writes nothing into the game. Two
  machines can show the same race from different cameras.
- The director picks a pod and a shot, and changes both every 3.5 to 8 seconds. The shots:

  | Shot | The camera |
  | --- | --- |
  | Chase | behind and above the pod, as a driver sees it |
  | Low | low behind the cockpit |
  | Onboard | over the pilot, toward the engines |
  | Front | ahead of the engines, looking back at the pod and the pods behind it |
  | Side | beside the pod, far or near, on either side |
  | High | high behind the pod |
  | Arch | fixed under an arch ahead of the pod. It turns with the pod and its lens closes on a pod far away |
  | Bank | fixed beside the road ahead of the pod, over the wall. It turns with the pod |

- The pod it picks: the leader, a pod that fights for a place (a pod of the next place within 220 units), a pod
  that boosts, and the first three on the last lap count for a pod. The leader near the finish counts most. The
  pod shown now and the last three count against it. A pod that blows up is shown for 2.5 seconds, from the side or
  from high up. The countdown is shown from ahead, from the side or from high up.
- A camera needs a good place. Before a shot is used, and again in every frame, the game checks it
  (`G64PodSight`):

  | Check | A camera fails it when |
  | --- | --- |
  | Under the road | it is below the road's surface, within the road's width |
  | In a wall | it is inside the road's wall, or inside an arch's post or beam |
  | Under the level | a floor of the level is over it within 3,000 units, or it is within 6 units of one |
  | The level in the way | a face of the level's collision is between it and the pod |
  | The road in the way | the path to the pod passes under the road, or through its wall |

  A camera that fails one of the first three is never used: the director cuts to another shot in the same frame.
  Something in the way may last 3 frames for a moving camera and 8 for a fixed one before the director cuts. When
  no shot has a good place, the chase camera is used, and then a camera right over the pod, which is always over
  the road. Every shot looks at the pod or ahead of it, so the pod is in the picture.
- A watcher's buttons: A shows the next pod in the order of the places and keeps it, B asks for the next shot, and
  Z gives the choices back to the director. They change this machine's view only.
- The HUD shows the watched pod: its place, lap, engines, speed and its racer's name, and the map with its dot
  marked. The sound is the watched pod's.
- On a road the view draws 50 segments behind the watched pod and 70 ahead.

### The next race by itself

- The option `AUTO NEXT` is the seconds the results show before the next race, 0 to 60 in steps of 5. At 0 there
  is none. The menu's `AUTO NEXT` row sets 20.
- `game.pod_auto(seconds)` gives the race the seconds. A while after any race's end, the HUD shows a results board:
  each pod's place, color, racer and time. With the seconds set, the board counts them down beside `NEXT`.
- Once they have passed (`game.pod_over()`), the script asks the host for the next track (`game.pod_next(level)`).
  The host sends every player there, as the pause menu's Level select does for one player. It counts no cheat. The
  request uses no new message: the host puts the send into each game as the session event that the Level select
  uses. A parked player takes that event during a Glod race. The pause menu's Level select moves a player during a
  race for the same reason.
- The next track comes from the session's seed. The script shuffles the 22 tracks with it, and the next track is
  the one after the current track in that order. Every machine works out the same order. A track never follows
  itself, and all 22 come up before one repeats.
- It works for driven and watched races. In `SINGLEPLAYER` the session goes on from race to race: the player leaves
  through the pause menu. Such races keep no best time.

## 12. Online races

- The host runs the Glod pack from HOST GAME. Its options set the laps, the bots and their difficulty, the reverse
  way, the mode (4 is a watched race), the seconds before the next race (`AUTO NEXT`) and the top grade. The track is the level the game is in: the pack starts in Practice Run, and the
  host's LEVEL bar or a level select picks another.
- Each player's program sends the host a `podpick` message (`src/client/podpick.h`): a racer and the seven parts, a
  grade and a condition each. It comes from the Glod slot the player opened last (`glod-slot.txt` beside
  `glod.sav`). A player with no slot sends none, and picks in the racer select. Pods have no color of their own: a
  racer's color is its own.
- The pack's option `TOP GRADE` (1 to 6, `game.pod_parts`) is the parts rule. At 1 every pick drives on stock
  parts. At 6 each player's parts count as they are. Between, each part counts at most at that grade.
- The host checks a pick: a racer from 0 to 23, each grade from 1 to 6, each condition from 0 to 100. A pick with
  any other value becomes the stock pick: Glover on stock parts. The host answers with `podpickack`. Every racer
  may be picked: the host cannot see a player's save.
- The host keeps each player's pick and puts it into every game as a session event at a frame (`0x08`, 12 bytes).
  A game that starts later and a player who joins later get it the same way. The pick holds from the next racer
  select or grid. A pick of a player who leaves is taken away.
- A player who joins during a race gets a pod at the back of the grid. On a full grid they take the pod of the bot
  in the last place, where it is.
- A pick is data from the network. Its message, answer and event are fuzzed (`make fuzz-podpick`).
- Up to 16 players. Bots fill the grid up to the host's number, at most 16 pods in all.
- The race's result shows to every player. An online race pays nothing and wears nothing.

## 13. The save file

- One file, `glod.sav`, in the program's own folder, beside settings.ini.
- 4 slots. Each slot holds: the name, the money, the open racers, the chosen racer, the parts owned and each part's
  condition, the helpers, the circuits' places at each difficulty, the race now and its prize split, the best times,
  the codes found, and the options.
- The file has a magic word, a version, a length for each slot and a checksum. A damaged slot reads as empty. The
  other slots stay.
- The file is written to a new file, then renamed over the old one.
- The reader is fuzzed.
- Ghosts are kept as one file a track (`glod-ghost-TRACK-RACER.bin`). Their reader is fuzzed too.

## 14. Menus and the HUD

The menus and the HUD are drawn in the style of Glover's own menus: the game's font, the title screen's panels
(`G64Title`) and the game's colors. They show labels and icons only.

### The menus

The tournament's pages are on the start screen (`weemitt/src/port/g64launcher.cpp`). SINGLEPLAYER shows `GLOD` when
the Glod pack is in a packs folder.

1. `GLOD`: the slots (`SLOT 1` to `SLOT 4`, each with its name, or `EMPTY`).
2. An empty slot asks for a name (`NAME`) on the on-screen keyboard or the keys. `TOURNAMENT` makes the slot.
3. The slot's page: `TOURNAMENT`, `FREE PLAY`, `TIME TRIAL`, `GARIB DASH`, `BALL RUN`, `LAST GLOVE` and `DELETE`.
4. The setup, for every mode but the tournament: `TRACK` (an open circuit's tracks), `RACER` (an open racer), `LAPS`,
   `BOTS` and `DIFFICULTY` (not in the time trial), `REVERSE` (`ON` or `OFF`), `PARTS` (`MY PARTS` or `STOCK`),
   `BEST` (the track's best time), then `RACE`.
5. The garage: the slot's name and money, `RACE` with the next track, `DIFFICULTY`, the circuit with the race's
   number, the split, `RACER` (before a circuit's first race), `PARTS`, `JUNKYARD`, `HELPERS` with the next helper's
   price. Left and right change the difficulty, the circuit, the split and the racer. A difficulty or
   circuit that isn't open yet is passed over.
6. `PARTS`: the seven lines, each with its grade and condition. A line's page has `BUY` (the next grade, less the
   trade-in), `SELL` and `REPAIR`.
7. `JUNKYARD`: the day's used parts, each with its grade, condition and price.
8. `RACE` starts a session alone in the track's level with the Glod pack. The start screen sends the pack's options:
   3 laps, 11 bots, the difficulty, the racer and the parts' bonuses (the options `RACER` and `THRUSTERS` to
   `PATCH KITS`). The race needs no select. The session ends 5 seconds after the race does
   (`netplay_set_pod_end`).
9. The results: `PLACE`, `PRIZE`, `NEW RACER`, the circuit's place, `NEW CIRCUIT`, then `NEXT`, or `RETRY` after a
   place below 4th. Outside the tournament: `PLACE`, `TIME`, `GARIBS` (Garib Dash), `BEST` for a new best time,
   then `NEXT`. The slot is saved in `glod.sav` in the program's own folder.
10. A race left before its end changes nothing in the slot.

The options `RACER`, the part lines, `MODE` and `TOP GRADE` also show as bars on MODS's page for the pack.

### The HUD

| Place | What |
| --- | --- |
| Top left | the position (`1ST` to `16TH`) |
| Top right | the lap (`LAP 2/3`) and the time |
| Bottom right | the speed as a number, a bar under it, and the boost meter with its ready light |
| Bottom left | the two engines: an icon each, green, yellow, red or on fire, and a heat bar each |
| Middle right | the minimap: the line, each pod as a dot in its color (L switches it to the positions, or off) |
| Middle | `WRONG WAY` as an arrow icon, the countdown, `FINISH` |
| Bottom middle | in a watched race, the watched pod's racer |
| After the race | the results board: each pod's place, color, racer and time, and `NEXT` with the seconds until the next race |

## 15. Sounds

Sounds are made in code, as Basketball's crowd is (`crowdsound.c`). They are this machine's own. They read the
race's state and change nothing in it.

- Each pod's engines: a hum whose pitch follows the speed, a rasp when an engine is damaged, a roar while boosting.
  Other pods are quieter with distance, and their pitch shifts as they pass.
- The boost: a rising whoosh. The heat warning: a beep. A fire: a crackle. An explosion: a burst of noise.
- The countdown: three beeps and a high one. A checkpoint: a click. A lap: a chime.
- The game's own sounds from the player's ROM where they fit: the garib's pick-up sound, the menu's sounds.

## 16. Secrets and codes

As built in milestone 9. The player's list is `docs/podrace/codes.md`.

- A code is typed on a slot's `CODES` page and chosen with `OK`. A good code is kept in the slot (its `codes` bits).
  The rules are pure code: `g64_podtour_code` in `src/client/podtour.c`.
- Ten codes: the secret racers, every track outside the tournament, the `WIZARD` difficulty, mirrored tracks, five
  cheats, and 5,000 garibs once.
- The cheats page is a page of the slot, not of the pause menu: `INVINCIBLE`, `ENDLESS BOOST`, `AUTOPILOT`, `BIG
  HEADS`, `LINE VIEW`. Each found cheat is `ON` or `OFF` there. The cheats play only outside the tournament, for
  every player's pod. The game takes them as the pack's option 14 (`game.pod_cheats`).
  - `INVINCIBLE`: after each frame, a player's engines keep the wear they had or less, and never burn. Pod contacts
    are covered too.
  - `ENDLESS BOOST`: a player's heat is 0 after each frame.
  - `AUTOPILOT`: a player's pod drives with a bot's steering at the race's skill. It comes back on the line when it
    is stuck, as a bot does.
  - `BIG HEADS`: every pilot twice as big.
  - `LINE VIEW`: the racing line's next 16 segments drawn as beams, in a view draw only.
  - Two-stick control was dropped: the program's input has one stick for each player.
- Hidden racers: The Ball opens by finishing Bubble Chute without damage. The Wizard opens by winning the Crystal
  Cup at `ACE` or `WIZARD`.
- Hidden tracks: Warp Tunnel and Wayroom are in the Crystal Cup. The code opens every track outside the tournament.
- Mirror tracks open by winning the Crystal Cup at `PRO` or higher, or by the code. The setup page then has
  `MIRROR`. The game takes it as the pack's option 15 (`game.pod_mirror`). The track's logic does not change: each
  player's stick x and C-left and C-right turn over, and the picture is drawn flipped. The renderer negates clip
  space's x for a perspective projection and turns the cull test over (`gfx_set_mirror`). The minimap is flipped too.
- A track's secret: in the tournament, a garib bag lies off the racing line (the hidden option 9, `game.pod_bag`).
  The game looks for it past the line's middle: beyond the line's edge, on ground the line's point reaches without
  a wall, not in water. Each player's pod takes it within 36 units. The race's result says so. Taking every bag of a
  circuit in one run pays the circuit's purse once more for each race at its end. The slot keeps the bags of the
  circuit's run (save version 2).

## 17. UI strings

Every new string on the screen. Racer and track names are in sections 5 and 8.

| Where | Strings |
| --- | --- |
| Title and slots | `GLOD`, `SLOT 1` to `SLOT 4`, `EMPTY`, `NAME`, `TOURNAMENT`, `DELETE` |
| Main page | `TOURNAMENT`, `FREE PLAY`, `TIME TRIAL`, `GARIB DASH`, `BALL RUN`, `LAST GLOVE` |
| Difficulty | `ROOKIE`, `PRO`, `ACE`, `WIZARD` |
| Circuits | `CASTLE CUP`, `ATLANTIS CUP`, `CARNIVAL CUP`, `PIRATES CUP`, `PREHISTORIC CUP`, `FEAR CUP`, `SPACE CUP`, `CRYSTAL CUP` |
| Garage | `RACE`, `DIFFICULTY`, `PARTS`, `JUNKYARD`, `HELPERS`, `RACER`, `BUY`, `SELL`, `REPAIR`, the race's number (`1/4`), money, a part's grade and condition |
| Split | `SHARE`, `TOP 3`, `WINNER` |
| Stats | `TOP SPEED`, `ACCEL`, `TURNING`, `TRACTION`, `AIR BRAKE`, `COOLING`, `REPAIR` |
| Racer select | each racer's and pod's name in capitals (section 5), the seconds left, `READY` |
| Part lines | `THRUSTERS`, `INTAKES`, `FINS`, `SKIDS`, `FLAPS`, `RADIATORS`, `PATCH KITS` |
| Free play and time trial | `TRACK`, `LAPS`, `BOTS`, `REVERSE`, `ON`, `OFF`, `PARTS`, `BEST`, `STOCK`, `MY PARTS`, the option bar `MODE` |
| Online options | the option bars `LAPS`, `BOTS`, `DIFFICULTY`, `REVERSE`, `MODE` and `TOP GRADE` (new in milestone 8) |
| HUD | `1ST` to `16TH`, `LAP`, `FINISH`, `WRONG WAY`, `3`, `2`, `1`, `GO`, `OUT`, Garib Dash's garib count, Ball Run's ball |
| Results | `PLACE` with `1ST` to `16TH`, `TIME`, `GARIBS`, `BEST`, `PRIZE`, `NEXT`, `RETRY` |
| Codes page (new in milestone 9) | `CODES`, `CODE`, `OK` |
| Cheats page (new in milestone 9) | `CHEATS`, `INVINCIBLE`, `ENDLESS BOOST`, `AUTOPILOT`, `BIG HEADS`, `LINE VIEW`, `ON`, `OFF` |
| Setup page (new in milestone 9) | `MIRROR` |
| Bags (new in milestone 9) | `BAGS` and the bags taken (`2/4`) in the garage, `GARIB BAG` and `BAG BONUS` in the results |
| Option bars (new in milestone 9) | `CHEATS`, `MIRROR` |
| Options with names | `OPTIONS` (the bar on `HOST GAME`, for every pack), `RACE`, `GARIB DASH`, `BALL RUN`, `LAST GLOVE`, `WATCH`, `ON`, `OFF`; in the basketball packs `EASY`, `MEDIUM`, `HARD` |
| Unlocks | `NEW RACER`, `NEW CIRCUIT` |
| Watched races and the next race (new) | `WATCH` on the main page, `AUTO NEXT` on the setup page, the option bar `AUTO NEXT` with the unit `S`, `NEXT` on the results board |
| Option bars (changed) | `PARTS 1`, `PARTS 2` and `PARTS 3` take the place of the seven bars named after the part lines: they hold the tournament's part bonuses, three to a bar |

## 18. Tests

| Test | What it checks | Where |
| --- | --- | --- |
| `make test` (`pod-unit`) | the physics: thrust, drag, steering, grip, slide and snap, pitch, roll, hover, gravity, landings, wall sweeps and bounces, pod pushes, boost, heat, fire, repair, explosions; the bots' steering; the roster's stats, steps and the bots' picks, and the batches and sizes of the models, the far models and the effects' shapes; the economy; the line file; the save's slots | `tests/net/podphys_test.c`, `podsteer_test.c`, `podroster_test.c`, `podecon_test.c`, `podline_test.c`, `podsave_test.c` |
| `make test` (`pod-unit`) | the codes, the cheats, the secrets, the bags and their bonus; the save's version 2 and a version 1 file | `tests/net/podtour_test.c`, `podsave_test.c` |
| `make fuzz` | the save file (also with its checksums made right), the ghost file, the line file, the `podpick` message and its event | `tests/fuzz/podsave_fuzz.c`, `podghost_fuzz.c`, `podline_fuzz.c`, `podpick_fuzz.c` |
| `make podrace` (needs the ROM) | rounds added by each milestone, with 2 and 16 players over a lossy network, Linux and Wine compared with `cmp`; 0 hash mismatches | `tests/rom/podrace.c` |
| `make glodwindow` (needs the ROM) | the tournament's pages in the window, under Xvfb: a new slot, its modes, a part bought, a helper hired, a race to its end, the results and `glod.sav`; a time trial, its best time, its ghost file and the next run with the ghost; the slot kept for online games, and a game hosted alone that sends its pick to the host | `tests/rom/glod_window.py` |
| `make test` (`pod-unit`) | the online pick: its message, answer and event written and read back, the host's check and its stock pick, a part's bonus at the top grade | `tests/net/podpick_test.c` |
| `make test` (`pod-unit`) | the tournament: the next track, the shops, the junkyard, the helpers, a race's result, a circuit's end, bad input; the open tracks and a free race's best time; the ghost file written, read back and refused when damaged | `tests/net/podtour_test.c`, `podghost_test.c` |
| `make podrace` rounds 10 and 11 (needs the ROM) | the cheats and the mirror with 2 and 16 players: cool, unhurt engines, the autopilot, big pilots, a mirrored race that differs from the same race; the hidden bag driven to and taken, in its result, and found on most tracks | `tests/rom/podrace.c` |
| `make glodwindow` (milestone 9) | `CODES` with two codes, and `CHEATS` with the cheat found | `tests/rom/glod_window.py` |
| `make test` (`pod-unit`) | the road: its floor, its walls, a road over a pod's step, two layers, a pod at full throttle that never leaves it, a pod that follows a descent, what can be a road; the road maker's rules for every road | `tests/net/podroad_test.c`, `packs-extra/glod/make_roads.py --check` |
| `make podrace` rounds 4 and 5 (needs the ROM) | the pack's 22 tracks, each raced by a bot in both directions | `tests/rom/podrace.c` |
| `make podrace` round 12 (needs the ROM) | the practice road, the three hub roads and the 18 roads of the worlds, each with one player on the autopilot and 15 of the best bots: the pass rule of [redesign.md](redesign.md) | `tests/rom/podrace.c` (`road_race`; `podrace ROM 12 LEVEL` races one road, `podrace ROM heights ...` prints a level's floor for the road maker) |
| `make test` (`podwatch_test`) | the camera director on a test road with a wall and a roofed stretch: every view's place and aim, the pod inside the picture, the distance, hidden pods, the share of blocked views, the variety of pods and shots, the countdown, a wreck shown, the buttons | `tests/net/podwatch_test.c` |
| `make podrace` round 13 (needs the ROM) | a watched race of 3 laps with two players and a late joiner, then a watched lap on each of the 22 roads: 16 bots and no player's pod, the race's end, and every view of the director checked against the real level (never under the road, in a wall or under a floor of the level; never pointing away; blocked under 3% of the views; 5 or more pods and kinds of shot); the view changes no hash | `tests/rom/podrace.c` (`watch_race`; `podrace ROM 13 LEVEL` watches one road) |
| `make podrace` round 14 (needs the ROM) | the next race by itself, watched and driven, three races each: the track from the session's seed, never the same twice in a row, every machine moved, the race started again | `tests/rom/podrace.c` (`auto_next`) |
| `make regress` | 0 differences with the mod off | |

## 19. Milestones

Each milestone ends with its tests passing, the plan corrected, a push, and the run of "Forge builds" that holds the
Windows +mods build named to the owner.

| # | Milestone | Done |
| --- | --- | --- |
| 0 | Research and this plan. The owner's answers to the first questions | done |
| 1 | Physics on one track (Practice Run): the pod, parked gloves and balls, the chase camera, hover, walls, steering, slide, snap, pitch, roll, jumps, one pod model; the pure physics and its tests; `make podrace` round 1 with 2 and 16 players | done. The Training course plays at x 2.5, y 1.5, z 2.5. The grid is four across and moves toward its front where it has no ground |
| 2 | The HUD, boost, heat, damage, fire, explosions, repair, respawn; the first engine sounds | done. The HUD shows the time, the speed, the boost meter and its light, the engines and their heat, and the countdown. The position, the lap, the minimap and `WRONG WAY` need the racing line: they come with milestones 3 and 4. The sounds are made in code (`src/client/podsound.c`). Hits hurt less than the first numbers: medium damage lost an engine at each wall |
| 3 | Computer racers on Practice Run: the steering, the difficulties; the line tool | done. The pack's options are LAPS, BOTS (7) and DIFFICULTY (1 to 4: rookie, pro, ace, wizard). A bot that crawls for 2 seconds comes back on the line. A pod climbs steps up to 36 units, and a step no longer throws it into the air: only a slope does. Practice Run is at y 0.4, with a lap from the start to the pit and back. The HUD shows the place, the lap, the map (L changes it to the places) and `WRONG WAY` |
| 4 | All 43 tracks: the builder, the lines, the checkpoints, the shortcuts, the hazards; a bot finishes every track in every direction | done. Decks (bridges and ramps), the tool's bridge finder, sky tracks with a shape each, 43 tracks in the pack, REVERSE, boost strips, fire jets, sliding barriers, shortcuts; a bot finishes each track both ways (`make podrace` rounds 4 and 5). A bot that falls twice near the same point comes back 3 points farther on. 5 tracks have no straight long enough for a boost strip, and 19 have no shortcut the tool could clear |
| 5 | The roster: 24 pods drawn, the pilots, the stats, the racer select | done. The 24 pods and 10 pilots drawn from scratch, 13 pilots from the ROM (the glove where a model isn't in the level), the stats, the racer select and the bots' racers (`make podrace` rounds 4 to 6) |
| 6 | The tournament, the shops, the junkyard, the helpers, the wear, the save and its slots, the menus | done. The tournament's rules are pure code (`src/client/podtour.c`). Its pages are on the start screen. A race's results come back from the session (`G64PodResult`). The race ends 30 seconds after the last bot finishes, also when the player hasn't. `make podrace` round 7, `make glodwindow` |
| 7 | Free play, the time trial with ghosts and best times, Garib Dash, Ball Run, Last Glove | done. The modes in the game (`game.pod_mode`), the setup page, best times in the slot, the ghost file (`src/client/podghost.c`, fuzzed) and the ghost drawn in a view draw. `make podrace` round 8, `make glodwindow` with a time trial and its ghost. Last Glove plays as a race on a point-to-point track |
| 8 | Online: `podpick`, the host's checks and options, 16 players, late joiners | done. Each player's pick from their last Glod slot (`src/client/podpick.c`, fuzzed), the host's check, the session event, the option `TOP GRADE`; a late joiner on a full grid takes the last bot's pod. `make podrace` round 9 with 2, 16 and a late joiner |
| 9 | Secrets, codes, the cheats page, mirror tracks, polish, `playing.md` | done. Ten codes on a slot's `CODES` page, five cheats on its `CHEATS` page (options 14 and 15 outside the tournament), mirrored tracks drawn flipped with each player's stick turned over, The Ball's and The Wizard's secrets, a hidden garib bag in each tournament race with a bonus for a circuit's bags (save version 2). The strings that were planned but not built (the pause page, the options page, `NEW TRACK`, `TWO STICKS`) are gone from section 17. `make podrace` rounds 10 and 11, `make glodwindow` with codes and cheats, `docs/podrace/codes.md` and `docs/podrace/playing.md` |

After milestone 9 the tracks are redesigned: [redesign.md](redesign.md) has the audit, the road and its
milestones R1 to R6.

## 20. The owner's answers

The owner answered the first questions on 18 December 2026.

| Question | Answer |
| --- | --- |
| The control layout | The face-button layout of section 4: A throttle and boost, B air brake, Z slide, R repair, C-left and C-right roll |
| How much a track changes its level | Bridge most gaps: ramps and bridges make the main line flow. Pits stay beside the line, and some shortcuts need a jump |
| A race's length | About 2 minutes: 3 laps of 35 to 45 seconds, or one point-to-point run. Scales are set to fit |
| How harsh damage is | Medium: walls hurt at speed, a careless race loses an engine or two, and heat is the main risk |
