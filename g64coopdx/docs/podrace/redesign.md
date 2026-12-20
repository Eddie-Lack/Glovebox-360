# Glod: the track redesign

The first Glod (plan.md, milestones 0 to 9) raced on each level's own floor, made 2 to 3 times bigger. An audit of
that game found that it does not hold its speed. This file says what the audit found and how the tracks change.

## What the audit found

One race ran on each of the 43 tracks with the best computer racers. Four pods were sampled every half second.
Recordings of the window showed the rest.

| Measure, over the 43 tracks | Result |
| --- | --- |
| Time at 30 units a frame or more (top speeds are 32 to 56) | 46% on average |
| Tracks where pods hold that speed at least half the time | 21 |
| Tracks where they hold it under 15% of the time | 13 |
| Time under 10 units a frame | 17% on average |
| Time falling or coming back | 7% on average, 31% on the worst track |
| Tracks where pods fall 10% of the time or more | 13 |

Other findings:

- A level's floor was built for a walking glove. It has narrow ledges, steps and pits. The best bots fall often.
- Pods stop at fixed spots. On one track a pod stood at one point for 2 seconds on two laps.
- Race lengths miss the 2-minute goal. One lap of Practice Run takes 10 seconds. Three tracks ran over 200 seconds.
- Most tracks use the scale 2/1.5/2. A pod at top speed crosses a room in about a second.
- The 16 pods start inside each other on the grid.
- No track edge is drawn. On open ground only the minimap shows the way.
- In caves the camera looks out of the level and the screen goes black.
- Before the countdown the screen shows the glove at the level's start, with the scale's chat line.
- `GLOD` is the sixth bar of `SINGLEPLAYER`, and the page shows five. The garage has nine bars and shows five.
- `FREE PLAY` steps through 43 track names one at a time.
- The parts pages and the junkyard show numbers without a mark that says what they are.
- The results page shows the player's own place and time only.

## The road

A track is now a road that Glod builds, set in the level as scenery. A road is the racing line: its points, each
with a height and a half width. With `game.pod_road(true)` a race uses the line as its floor:

- Pods drive on the road only. The floor's height comes from the line. The level's floor and walls are not used.
- The road's edges are walls. A pod that scrapes a wall loses little speed. A hard hit hurts, as before.
- Each machine draws the road: the surface, an edge stripe on each side, and a low wall.
- Where the road passes over itself, a pod is on the layer nearest its own height.

The line's limit stays 256 points. The pack's tool makes a road's points from a few control points with a smooth
curve (`packs-extra/glod/make_roads.py`).

### The numbers

| What | Value |
| --- | --- |
| Road width | 360 to 400 units: 13 to 14 pods side by side |
| Tightest curve | a radius of 1,700 units or more: driven at full speed. The first road had one of 1,000, and pods hit its wall |
| Lap length | about 40,000 units, 33 to 40 seconds |
| A race | 3 laps, about 2 minutes |
| Curves that need the air brake | at most 2 a track |

### The scenery

Each world is a stage: the level at scale 3 with its sky, textures and landmarks, without enemies, garibs and
puzzles. The road runs over, round and through the landmarks, raised where the ground is rough. The pack holds
points only: no data from the ROM.

### The track list

18 tracks take the place of the 43: three for each of the six worlds (an easy oval, a technical track and a long
fast track). The hub gives the practice track. The circuits, prizes and the save file keep their shape.

## The pass rule

`make podrace` runs each road track with the best bots. A track passes when:

- pods spend at least 85% of the time above 80% of their top speed,
- pods fall or come back under 1% of the time,
- no pod stands still for a second, wrecked pods aside,
- the first pod finishes 3 laps after 95 to 140 seconds.

## Milestones

| | Work | Done when |
| --- | --- | --- |
| R1 | The road: its floor, walls, drawing, the script's call, the grid | done. See "What R1 built" |
| R2 | The bots, the camera and the minimap on a road; banked curves; jumps and open edges | 16 pods race the test track cleanly |
| R3 | The track tool: a road's map as a picture, a check of widths and curves, and a fit over the level's floor | done. See "What R3 built" |
| R4 | Atlantis's three tracks | built and tested. The owner's playtest on Windows is open. See "What R4 built" |
| R5 | The other 15 tracks, and three hub levels for the Castle Cup | done. See "What R5 built" |
| R6 | Circuits, prizes, saves, menus, results, docs | the circuits, the purse and the save are done. See "What R6 has so far" |

## What R1 built

- `g64podroad.h`: the road's place nearest a point, its floor and its walls, as pure functions.
- `g64pod.c`: with a road, the race's ground and wall probes read the road and not the level. The grid's places are
  farther apart. The hidden bag lies just inside a wall. The road's vertices are made at the grid, in the game's
  step. Each view draws the road near its pod: the surface in bands, the edge stripes, the center line and the walls.
- `game.pod_road(on)` in the scripts' calls.
- `make_roads.py` and the practice road in the training course: a lap of 40,560 units, the tightest curve 1,812.
- The level's own track stays in the pack under the road. `ROADS` in `script.lua` wins over `TRACKS`.

The practice road with 15 of the best bots and one player on the autopilot, in `make podrace` round 12:

| Measure | The old track (audit) | The road |
| --- | --- | --- |
| Time at speed | 39% at 30 units a frame or more | 99% above 80% of top speed (35 units a frame or more) |
| Time falling or coming back | 10% | 0% |
| Pods that stood still for a second | not counted | 0 |
| A lap | 10 seconds | 36 seconds |

## What R2 has so far

- An arch stands over the road at every tenth point, in two colors. Arches and the road's bands show the speed.
- The view's lens (`G64PodLens`): the field of view is 56 degrees at rest, 88 at top speed and up to 104 in a boost.
  On a road the far plane is at 16,000 units and the level's fog is off. The lens is set in a view draw only.

## The look of speed

The owner asked for pods that look almost too fast, by the means that films use. All of it is each machine's own
view: it reads the race and writes nothing, and the race's hash does not change.

- **The lens and the camera move against each other.** While the lens opens with speed, the chase camera comes
  closer (95 units behind at rest, 66 at top speed) and lower (34 units up at rest, 21 at top speed). The pod keeps
  about its size, and the road and the sky stretch away from it.
- **A boost leaves the camera behind.** In a boost's first 24 frames the camera falls up to 34 units farther back
  and catches up.
- **The camera trails a turn.** At speed it stands partly behind the way the pod moves, not the way it points. The
  pod shows its side in a turn and a slide.
- **The camera shakes.** From seven tenths of the top speed on it moves up to 1.1 units a frame, and 2.4 in a boost.
- **Speed lines.** Thin streaks stand in the air beside and over the road, at places made from a grid of cells in
  the world. Each is as long as the pod's way in a frame and a half. They show from six tenths of the top speed
  on, brightest in a boost (`draw_speed_lines`).
- **Pylons.** A thin post stands on each side of the road at every second point, close to the wall, in two colors
  (`road_pylon`). Things that are close and pass often show speed best.

- The arches' posts go on 2,400 units below the road, as its supports.
- A pod on a road follows a floor that falls away, up to a drop of 0.6 for each unit along (`stick` in the physics'
  world). Without it a fast pod left the ground on a descent of 0.3. Over a road, the rule "too far below the last
  ground" does not send a pod back.

Open in R2: banked curves, jumps and open edges, and scenery beside the road. The training course is a dark room,
and its road runs through black.

## What R3 built

`packs-extra/glod/make_roads.py` is the track tool.

- `line()` builds a road's control points from straights and arcs. Each arc has an exact radius.
- Every run checks each road: the tightest curve is 1,700 units or more, the steepest slope 0.35 or less, the half
  width 150 or more, and every point lies within 30,000 units of the level's middle. A road that breaks a rule stops
  the run. `make pod-unit` runs the check.
- `--map LEVEL FILE` writes the road from above as an SVG picture.
- `--places LEVEL` prints places under the road. `build/tests/podrace ROM heights LEVEL SX SY SZ PLACES` prints the
  level's highest floor at each place, from the player's own ROM. `--fit LEVEL HEIGHTS [SLOPE]` then prints a height
  for each control point: the road clears the floor by 70 units, and no slope is steeper than SLOPE. The heights
  file is made from the ROM and is never committed.

## What R4 built

The map scaler's limit stays at 3, so a level is at most about 9,000 units long and a lap is 37,000. Each road runs
through the level's main space once and comes back outside it.

| Level | The road | Lap | Tightest curve |
| --- | --- | --- | --- |
| Atlantis 1 | Over the hall's north wall, a descent of 0.3 into the hall, along the hall to the sea, a wide turn over the water, back north outside the east wall | 36,588 | 1,830 |
| Atlantis 2 | South down the long walkway, a wide turn east before the rock at its end, back north with one bend, a wide turn into the open floor by the block | 36,531 | 1,947 |
| Atlantis 3 | North up the channel, over its west wall, west down the ramp, across the basin's water, round the west and the south | 38,183 | 1,751 |

`make podrace` round 12 races each road with 15 of the best bots and one player on the autopilot, and holds it to
the pass rule.

| Road | Time above 80% of top speed | Falling or coming back | First pod's 3 laps |
| --- | --- | --- | --- |
| Atlantis 1 | 99% | 0 | 105 seconds |
| Atlantis 2 | 99% | 0 | 105 seconds |
| Atlantis 3 | 98% | 0 | 110 seconds |

Known gaps: the return legs run through open sky with only the arches beside them. A road covers most of a narrow
floor that it follows. Atlantis 3's road climbs 600 units over the channel's wall, and the best bots had 3 wrecks
there in a race.

## What R5 built

Carnival, Pirates, Prehistoric, Fear and Space have three roads each, in their first three levels. Hub 1, Hub 2 and
the crystal cave have a road each, so every race of the Castle Cup is on a road.

A search placed each of these roads. It takes one of three shapes: an oval with one bend, the shape of Atlantis 3's
road, or a triangle with three long straights. It tries the shape in every direction, 15 degrees apart, at every
place of the level's floor, and mirrored. It keeps the places with the most floor under the road. Of those it takes
the one that climbs least and stays lowest. The exact floor under that road then gives its heights, as in R3.

Fear 3 is at scale 2: at scale 3 the level reaches past 27,000 units from its middle, and a road must stay within
30,000.

The search worked on height maps made from the ROM. They are not in the repository, and neither is the search
script. The roads are in `make_roads.py` as straights, arcs and heights.

`make podrace` round 12 races every road and holds it to the pass rule.

## What R6 has so far

- The circuits hold road levels only. The Castle Cup has the practice road, Hub 1, Hub 2 and the crystal cave. Each
  world's cup has its three roads. The Crystal Cup races each world's third road again.
- A cup of a world has 3 races where it had 5 or 6. A race's purse now grows by 400 for each circuit, where it grew
  by 150. The first five circuits pay about what they paid before.
- Cross-Stitch's home track is Asteroid Belt.
- A save file that holds a race past its circuit's last race reads with that circuit started again. The money, the
  parts and the best places stay.
- The old tracks are gone from the pack: the 21 levels without a road, and every shortcut and deck of the first
  design. The pack holds the 22 roads and nothing else. `make_tracks.py` and `make podlines` are gone with them.
- Mr Tip's text box is closed at the grid, and no tip opens during a race.

Open: the "SCALE" line at a race's start, which other mods share.

## The speed pass

Each road was raced again with one question: where does a pod lose its speed? The race test prints the answer
(`POD_ROAD_SPOTS=1 build/tests/podrace ROM 12 LEVEL`): each place where pods drop under 80% of their top speed, and
each place where a pod wrecks.

Two causes covered every finding. No road needed a change to its curves, its heights or its walls.

| Finding | Where | Cause | Fix |
| --- | --- | --- | --- |
| 1 to 4 places a road where pods dropped to 15% to 38% of top speed | all 22 roads, at each sliding barrier | a barrier stopped a pod as a wall does, and the pod needed about 30 frames to come back to speed | on a road a pod breaks through a barrier: it keeps 70% of its speed and each engine takes 3 wear, once in 20 frames. In Ball Run it still drops the ball |
| 2 to 5 wrecks a race near the end | 8 roads, on the first curve after the finish | a finished pod got no input and coasted into the next wall | a finished pod drives on by itself, as a bot does, until the race ends |

After the pass, the slowest places on every road are the barriers, at about 75% of top speed for under a second. No
pod wrecks or falls on any road with 16 pods. The first pod's three laps take 2,038 to 2,377 frames. On every road the pods are above 80% of top speed 99% of the time.
