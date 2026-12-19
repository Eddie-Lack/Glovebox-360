# Playing Glod

Glod is a pod race in Glover's world. A pod is a cockpit pulled by two engines on cables. You race it round
Glover's levels against up to 15 others.

Glod is the extra pack `glod` (in `packs-extra/glod`). It comes with the "+mods" build.

## Starting

1. Open `SINGLEPLAYER` and choose `GLOD`
2. Choose a slot. An `EMPTY` slot asks for a name: type it on `NAME` and choose `TOURNAMENT`
3. The slot's modes show. Choose one

A slot keeps your money, racers, parts, best times and codes. The four slots are in `glod.sav` beside the program's
other files.

## The controls

| N64 | Race | Menus |
| --- | --- | --- |
| Stick left and right | Steer | Move |
| Stick forward and back | Nose down and nose up | Move |
| A (held) | Throttle. Let go and press again with a full meter: boost | Choose |
| B (held) | Air brake | Back |
| Z (held) | Slide | |
| R (held) | Repair | |
| C-left and C-right (held) | Roll onto the left or right side | |
| C-down (held) | Look behind | |
| L | Map, places or nothing | |

The keyboard and a pad use the program's own mapping to N64 buttons. See _[Controls](../guide/Controls.md)_.

## Driving

- **Boost.** Nose down to fill the meter. When it is full, let go of A and press it again. A boost heats the
  engines.
- **Heat.** Each engine has a heat bar under its icon. A hot engine beeps. Too hot, and it catches fire.
- **Damage.** Walls, hard landings and other pods wear the engines. A worn engine is darker, smokes and pulls less.
  Too much wear, and the pod explodes. It comes back after a few seconds.
- **Repair.** Hold R to repair while you drive. The pod is slower while you repair. Repair also puts out a fire.
- **Slide and roll.** Hold Z to slide round a tight turn. Roll onto a side to pass through a narrow gap.
- **Falls.** A pod that falls off the track comes back on the racing line.
- **Barriers.** A sliding barrier breaks when you hit it. You lose some speed and the engines take a little wear.
- **After the finish.** Your pod drives on by itself until the race ends.

## The modes

| Mode | What it is |
| --- | --- |
| `TOURNAMENT` | Eight circuits of races for money. Buy parts, hire helpers and open new racers |
| `FREE PLAY` | Any open track and racer, with any number of bots and laps |
| `TIME TRIAL` | One racer alone. Your best run on each track is kept as a ghost to race |
| `GARIB DASH` | Garibs lie along the line. Each one cools the engines and fills the meter. Most garibs wins |
| `BALL RUN` | Each pod tows Glover's ball. A hard hit drops it, and you must go back for it |
| `LAST GLOVE` | At each lap, the last pod is out. The last pod left wins |
| `WATCH` | 16 computer racers race, and you watch |

The modes other than `TOURNAMENT` start from a setup page: `TRACK`, `RACER`, `LAPS`, `BOTS`, `DIFFICULTY`,
`REVERSE`, `PARTS` (`STOCK` or `MY PARTS`) and, once it is open, `MIRROR`. They pay no money and wear no parts.

### Watching a race

`WATCH` fills the grid with 16 computer racers at the `DIFFICULTY` you set. The cameras change by themselves every
few seconds: behind a pod, low behind it, over its pilot, ahead of it, beside it, high over it, and fixed cameras
under the arches and beside the road. They follow the leader, close fights, boosts and wrecks. The HUD and the sound
are the watched pod's.

| N64 | Watching |
| --- | --- |
| A | The next pod, which then stays |
| B | The next camera |
| Z | The cameras choose again |

### The next race by itself

With `AUTO NEXT` on, the results stay for 20 seconds after a race. Then the next race starts on another track. The
tracks come in a shuffled order, and all 22 come up before one repeats. This works when you drive and when you
watch. Leave through the pause menu. Races started this way keep no best time.

## The tournament

The garage is the tournament's page.

| Bar | What it does |
| --- | --- |
| `RACE` | Races the circuit's next track |
| `DIFFICULTY` | `ROOKIE`, `PRO`, `ACE` and the secret `WIZARD`. Each keeps its own circuits |
| The circuit | Changes the circuit. The number is the next race and the circuit's races |
| The split | How the prize is shared: `SHARE`, `TOP 3` or `WINNER` |
| `BAGS` | The hidden garib bags taken in this circuit |
| `RACER` | Your racer. It can change only before a circuit's first race |
| `PARTS` | Buy, sell and repair parts |
| `JUNKYARD` | Worn parts for less |
| `HELPERS` | Hire a helper. Each one mends a worn part after each race |

- A race has you and 11 bots. Finish in the top 4 to go on. Else you race it again, for a tenth of its purse.
- Each place in the top 8 gives points. The circuit's points decide its final place.
- A circuit in the top 3 opens the next one.
- A win on a locked racer's home track opens that racer.
- Each race hides a garib bag off the racing line. Take every bag of a circuit for a bonus at its end.

### The tracks

Every track is a road that Glod builds through a level: wide, walled, with long curves, and about 37,000 units a lap.
A race of 3 laps takes about 2 minutes.

| Circuit | Tracks |
| --- | --- |
| Castle Cup | Practice Run, Castle Lawn, Moat Run, Crystal Cave |
| Atlantis Cup | Shallows, Pipeworks, Whale Run |
| Carnival Cup | Midway, Fun House, Big Wheel |
| Pirates Cup | Harbor, Cove, Shipwreck |
| Prehistoric Cup | Tar Pits, Lava Falls, Fossil Canyon |
| Fear Cup | Graveyard, Haunted Hall, Crypt Climb |
| Space Cup | Launch Pad, Moon Base, Asteroid Belt |
| Crystal Cup | Whale Run, Big Wheel, Shipwreck, Fossil Canyon, Crypt Climb, Asteroid Belt |

## Parts

Each of the seven stats has a part line:

| Stat | Part |
| --- | --- |
| Top speed | `THRUSTERS` |
| Acceleration | `INTAKES` |
| Turning | `FINS` |
| Traction | `SKIDS` |
| Air brake | `FLAPS` |
| Cooling | `RADIATORS` |
| Repair | `PATCH KITS` |

A part has a grade from 1 to 6 and a condition. Grade 1 is the stock part and never wears. A worn part gives less.
The engines' damage in a race wears your parts.

## Online

Host a game with the pack Glod from `MULTIPLAYER`. Up to 16 players race, with bots in the free places. Each
player races the racer and parts of the last slot they chose. The host's option `TOP GRADE` caps the grade at which
everyone's parts count: `1` puts everyone on stock parts.

The option `MODE` at `4` is a watched race: every player watches, each with their own cameras. The option
`AUTO NEXT` is the seconds between a race's end and the next race on another track. `0` turns it off.

A player who joins during a race gets a pod at the back of the grid. On a full grid they take the place of the last bot.
An online race pays nothing and wears nothing.

## Codes and secrets

A slot's `CODES` page takes code words. Some open racers, tracks or the `WIZARD` difficulty. Others open cheats on the
slot's `CHEATS` page. The list is in _[codes.md](codes.md)_.
