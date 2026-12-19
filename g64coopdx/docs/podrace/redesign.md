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
| Road width | 600 to 1,000 units |
| Tightest curve | driven at 80% of top speed without the brake |
| Lap length | 30,000 to 40,000 units, about 40 seconds |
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
- no pod stands still,
- 3 laps take 100 to 140 seconds.

## Milestones

| | Work | Done when |
| --- | --- | --- |
| R1 | The road: its floor, walls, drawing, the script's call, the grid | one test track passes the pass rule, on Linux and Wine with equal output |
| R2 | The bots, the camera and the minimap on a road; banked curves; jumps and open edges | 16 pods race the test track cleanly |
| R3 | The track tool: a road's map as a picture, and a check of widths and curves | a track is checked before a race |
| R4 | Atlantis's three tracks | the owner playtests them on Windows |
| R5 | The other 15 tracks | every track passes the pass rule |
| R6 | Circuits, prizes, saves, menus, results, docs | the ROM tests and `make regress` pass |
