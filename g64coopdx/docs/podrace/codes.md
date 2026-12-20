# Glod: codes and secrets

A code is a word typed on a slot's **CODES** page. Open it from the slot's modes, type the word on **CODE** and choose
**OK**. Case and spaces at either end don't matter. A code that works is kept in the slot, and the page goes back to
the modes. A word that is not a code does nothing.

The rules are pure code in `src/client/podtour.c` (`g64_podtour_code`).

## The codes

| Code | What it does |
| --- | --- |
| `HIDDEN PODS` | Opens the two secret racers, The Ball and The Wizard |
| `WARP ZONE` | Opens every track in free play and the other modes outside the tournament |
| `TALL HAT` | Opens the `WIZARD` difficulty |
| `LOOKING GLAS` | Opens mirrored tracks outside the tournament |
| `IRON GLOVE` | The cheat `INVINCIBLE`: the engines take no damage and never catch fire |
| `COLD ENGINES` | The cheat `ENDLESS BOOST`: the engines never heat up |
| `SLEEPWALKER` | The cheat `AUTOPILOT`: the pod drives itself |
| `BIG NOGGIN` | The cheat `BIG HEADS`: every pilot is twice as big |
| `BREADCRUMBS` | The cheat `LINE VIEW`: the racing line is drawn for 16 segments ahead |
| `GARIB RAIN` | 5,000 garibs, once per slot |

`LOOKING GLAS` has 12 letters: a slot's name and a code are 12 letters at most.

## The cheats

Once a cheat's code is found, the slot's modes show **CHEATS**. Its page turns each found cheat **ON** or **OFF**.
The cheats play only outside the tournament: in free play, the time trial, Garib Dash, Ball Run and Last Glove. They
apply to every player's pod, never to the bots.

The game gets the cheats as the pack's option 14 (`game.pod_cheats`, bits 1, 2, 4, 8 and 16 in the order of the table
above). The option is a list of flags: a host also sets each cheat on `HOST GAME`'s `OPTIONS` page and in the Esc
menu's **Mod options**.

## Mirrored tracks

A setup page outside the tournament shows **MIRROR** once mirrored tracks are open. A mirrored track is the same track
drawn flipped from left to right. Each player's stick and rolls turn over with it, and the map is flipped too. The
race's logic is the same as on the track as it is, and the game stays exact online.

The game gets the mirror as the pack's option 15 (`game.pod_mirror`).

## Secrets without a code

| Secret | How it opens |
| --- | --- |
| The Ball | Finish Bubble Chute without damage to the engines |
| The Wizard | Win the Crystal Cup at `ACE` or `WIZARD` |
| Mirrored tracks | Win the Crystal Cup at `PRO` or higher |
| Hidden garib bags | Each tournament race has a garib bag off the racing line. Take every bag of a circuit in one run: at the circuit's end, its purse is paid once more for each race |

The garage shows the bags taken in the circuit so far as **BAGS**. A race whose bag was taken shows **GARIB BAG** on its
results. The circuit's last results show the bonus as **BAG BONUS**.
