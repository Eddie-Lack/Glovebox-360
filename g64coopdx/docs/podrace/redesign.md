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
| R3 | The track tool: a road's map as a picture, and a check of widths and curves | a track is checked before a race |
| R4 | Atlantis's three tracks | the owner playtests them on Windows |
| R5 | The other 15 tracks | every track passes the pass rule |
| R6 | Circuits, prizes, saves, menus, results, docs | the ROM tests and `make regress` pass |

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
- The view's lens (`G64PodLens`): the field of view is 56 degrees at rest, 74 at top speed and up to 86 in a boost.
  On a road the far plane is at 16,000 units and the level's fog is off. The lens is set in a view draw only.

Not done in R1, and moved to R2: banked curves, jumps and open edges, and scenery beside the road. The training
course is a dark room, and its road runs through black. The level is small beside a road: a level at scale 3 is a
few thousand units wide, and a lap is 40,000. R4 looks at a higher scale limit for the stage.
