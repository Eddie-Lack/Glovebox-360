# Custom

_Back to the [guide](README.md)_

`CUSTOM` changes how the game plays: gravity, speeds, the balls, damage, the view and more

With every option at its default, the game plays as it always does

## Open it

- Alone: `SINGLEPLAYER`, `CUSTOM`
- Online: `MULTIPLAYER`, `HOST GAME`, `CUSTOM` (the last bar). It shows `DEFAULT` or `CHANGED`
- While your room waits: `CUSTOM` on `HOSTING`. Your friends see the changes on `JOINING`
- During a game you host: the pause menu's `Custom`, or `Esc`, `Online game`, `Custom`

Left and right change an option. A steps it as right does

With the mouse, click the minus or the plus. Click a slider's bar to set it there

`ADVANCED` shows more options below it

`DEFAULTS` sets every option back

Your choices are kept for next time, in `custom.txt` in the game's settings folder

## Play with them

- Alone: `PLAY`, then the save file and the level. Or turn `NON-STOP` on first: `PLAY` then starts Non-stop
- Online: `START` on the page, or `START` on `HOST GAME`. Every game you host takes them

The host's options count for everyone. A player who joins gets them from the host, also a player who joins late. Only the host can change them

## Change them during a game

Your pause menu's `Custom` has the options, and `ADVANCED` for the rest. Left and right change one

- Everyone gets the change a moment later, at the same frame
- It counts at once, in every level
- Turning `BIG BALL`, `FISH EYE`, `MAD GARIBS`, `SPELL` or `POWER BALL` off ends it
- A player who joins later gets the new values
- `Back to the lobby` keeps them for the next game
- A joiner sees the values, but can't change them
- Not in the level editor

They work with a pack too. A pack's own rules come first where they set the same thing

## The options

A speed of `1X` is the game's own. `2X` is twice as much

| Option | Choices | Default |
| --- | --- | --- |
| `GRAVITY` | `0.25X` to `4X`, in steps of `0.25X` | `1X` |
| `GLOVE SPEED` | `0.25X` to `3X` | `1X` |
| `JUMP HEIGHT` | `0.25X` to `3X` | `1X` |
| `BALL SPEED` | `0.25X` to `3X` | `1X` |
| `THROW STRENGTH` | `0.25X` to `3X` | `1X` |
| `ENEMY SPEED` | `FROZEN`, `SLOW`, `NORMAL`, `FAST`, `HYPER` | `NORMAL` |
| `DAMAGE` | `NONE`, `NORMAL`, `ONE HIT` | `NORMAL` |
| `RUBBER BALL` | `NO`, `YES` | `YES` |
| `BOWLING BALL` | `NO`, `YES` | `YES` |
| `BALL BEARING` | `NO`, `YES` | `YES` |
| `CRYSTAL BALL` | `NO`, `YES` | `YES` |
| `POWER BALL` | `OFF`, `ON` | `OFF` |
| `KEEP BALL` | `OFF`, `ON` | `OFF` |
| `BALL TIME` | `1S` to `10S` | `3S` |
| `FIRST PERSON` | `OFF`, `SPINNING`, `STEADY` | `OFF` |
| `MIRROR WORLD` | `OFF`, `ON` | `OFF` |

On `HOST GAME`'s `CUSTOM` there's `BALLS` too: `OWN` or `SHARED`, as on `HOST GAME`

### Advanced

| Option | Choices | Default |
| --- | --- | --- |
| `CHECKPOINTS` | `OFF`, `ON` | `ON` |
| `GLOVE ACCELERATION` | `0.25X` to `3X` | `1X` |
| `BALL ACCELERATION` | `0.25X` to `3X` | `1X` |
| `SLIPPERY FLOOR` | `OFF`, `ON` | `OFF` |
| `CONTROLS` | `NORMAL`, `REVERSED`, `SWAP A B`, `SWAP B Z`, `INVERT X`, `INVERT Y`, `SIDEWAYS`, `NO C`, `TIPTOE`, `FULL TILT`, `EIGHT WAY`, `AUTO RUN`, `D-PAD ONLY` | `NORMAL` |
| `CAMERA` | `NORMAL`, `UPSIDE DOWN`, `TILTED`, `SWAY`, `ZOOM`, `FAR`, `CLOSE`, `BIRD`, `WORM`, `SPIN`, `SHAKE`, `NO HUD` | `NORMAL` |
| `GLOVE LOOK` | `NORMAL`, `TINY`, `HUGE`, `FLAT`, `LONG`, `HIDDEN`, `RAINBOW`, `WOBBLY` | `NORMAL` |
| `ENEMY LOOK` | `NORMAL`, `GIANT`, `TINY`, `FLAT`, `HIDDEN` | `NORMAL` |
| `BIG BALL` | `OFF`, `ON` | `OFF` |
| `FISH EYE` | `OFF`, `ON` | `OFF` |
| `MAD GARIBS` | `OFF`, `ON` | `OFF` |
| `SPELL` | `NONE`, `HERCULES`, `SPEED`, `FROG`, `BOOMERANG`, `VANISH` | `NONE` |
| `RANDOM BALLS` | `OFF`, `ON` | `OFF` |
| `RANDOM ENEMIES` | `OFF`, `ON` | `OFF` |

## What they do

- `ENEMY SPEED`: `FROZEN` stops the enemies. `HYPER` is the fastest
- `DAMAGE`: `NONE` and nothing hurts you. `ONE HIT` is below
- The four ball forms: `NO` takes that form away. The ball stays a ball when it should turn into it. With all four on `NO` the ball never changes
- `POWER BALL`: your ball is always the power ball
- `KEEP BALL` and `BALL TIME` are below
- `MIRROR WORLD`: the picture is flipped left to right, and so are the stick, the d-pad and the C buttons
- `CHECKPOINTS`: `OFF` and you always go back to the level's start
- `SLIPPERY FLOOR`: every floor is as slippery as ice
- `CONTROLS`, `CAMERA`, the looks and the rest are the effects of the extra mode Chaos, held on for the whole game
- `SPELL`: the spell is cast on every glove again and again
- `RANDOM BALLS`: each level takes away some of the ball forms you left on, and one level in four gives you the power ball
- `RANDOM ENEMIES`: each level gets its own enemy speed, from `SLOW` to `HYPER`, and its own enemy look, from `NORMAL` to `FLAT`
- The randomizer rolls again for each game. A level has the same roll each time you come back, and the same for every player

### One Hit

`DAMAGE` on `ONE HIT`: any damage sends your glove back to the level's start

- A hurt you live through sends you to the start, with full health
- A death sends you to the start too: checkpoints don't work
- The screen shows your `Hits`

### Keep Ball

`KEEP BALL` on: your glove can't let go of its ball

- Z's release, B's throw and A's whack do nothing
- The game can still take your ball: an enemy, deep water, a jump off the ball
- Without your ball for `BALL TIME`, you lose a life and your glove dies
- The screen counts down `No ball` while you're without it
- The seconds left float over your ball too, for everyone to see
- When you come into a level you get 5 more seconds to take your ball. After a death, 2 more
- Online a death takes no life, but `BALL TIME` takes one each time

### First Person

`FIRST PERSON` on `SPINNING`: you see the level through your glove's eyes. The view tips and rolls with the glove: a cartwheel turns it head over heels

- Your own glove doesn't show in your view. The others see it
- On the ball you see from the ball's middle
- C-up shows the game's own camera. So do scenes, the pause menu, and when a level shows you something
- `FREE CAMERA` doesn't count while it's on

The controls are those of a first-person shooter:

- The stick walks the way it points, from where you look. Up walks forward, down walks back
- Left and right walk to the side. The view doesn't turn
- The d-pad works as the stick does
- C-left and C-right turn you. On a modern controller that's the right stick
- A held turn starts slow and speeds up
- The mouse turns you left and right
- The view is wider than the game's: 70 degrees, where the game has 45

When your glove stops, it turns to face where you look, with a small step

`STEADY`: you see from your glove's eyes, and the view stays level

- Cartwheels, L-mashing, bounces and knock backs don't turn the view
- The controls are those of `SPINNING`
- Your glove doesn't turn to where you look when it stops
- The mouse also tilts the view up and down. `INVERT Y` swaps them
- On a ball walk that goes against the stick, the stick turns round for you: the ball goes the way the stick points

## Non-stop

In the `-mods` download, `SINGLEPLAYER`'s `CUSTOM` has `NON-STOP`: `OFF`, `WAYROOM` or `NEXT WORLD`. On `HOST GAME`'s `CUSTOM` it chooses the Non-stop pack on `PACK`

Turned on, Non-stop's own options show under it. See _[Extra game modes](Extra-game-modes.md#non-stop)_

---

_[← Game modes](Game-modes.md)_ · _[Contents](README.md)_ · _[Extra game modes →](Extra-game-modes.md)_
