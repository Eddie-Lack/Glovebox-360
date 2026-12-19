# Archipelago

This page is the design for Archipelago in g64coopdx. Archipelago is a multiworld randomizer (archipelago.gg). It
shuffles the items of several games together. Each player plays their own game. A check in one game can send an item
to another player's game.

Status: built for solo play. The APWorld, the game side, the client and the menu are in. Online co-op with
Archipelago is later work.

## Decided

The owner chose these on 2026-12-12:

- **Checks:** the 54 locations below, and single garibs ("garibsanity") as an option in the first version.
- **Goal:** a number of crystals that the options set, from 1 to 7.
- **Options in the first version:** Starting world, Door keys, Traps and DeathLink, with Garibsanity and the goal's
  options.
- **Game name:** `Glover PC`. Archipelago cannot install two worlds with the same name, and the other world may use
  the plain name.

Later, the owner chose these:

- **Door keys** are named after the level they open, such as "Carnival 3" or "Fear Boss".
- **In-level items** ("Level Gates", on by default): all 17 below, named such as "Fear 1 Drawbridge" and "Carnival 1
  Rocket". A single garib needs its level's gate item only where a test shows it lies past the gate.
- **Difficulty:** always Normal, with the easy difficulty's stick direction on the ball.
- **The start:** a new run skips the castle intro and Mr Tip's first tip. Two settings keep them.
- **Item notices:** the game shows an arriving item's name and its sender's name, for a few seconds. This is an
  exception to the rule that UI text is labels only.
- **The password** is not kept.
- **Each pre-release** carries `glover_pc.apworld` and a template yaml.

## Terms

- **Location** (or **check**): a place or event in the game that holds an item, such as a level's exit.
- **Item**: a thing the server gives to a game, such as a key to a world.
- **Progression item**: an item that the logic needs to reach a location.
- **Logic**: the rules that say which items a location needs.
- **APWorld**: the Python package that tells Archipelago about a game: its locations, items, logic and options.
- **Seed**: one generated game. It fixes which item sits at which location.
- **Slot**: one player in a seed.
- **Client**: the code in the program that talks to the Archipelago server.
- **DeathLink**: an option. When one player dies, every player with DeathLink dies.

## The rule on the other Glover world

An Archipelago world for Glover already exists. Its developer has asked for no AI involvement. This work does not
read, search for, fetch, quote or reuse that project in any form: its APWorld, its client, its docs, its item or
location lists, or its repository. It does not contact its developer. Everything here comes from Archipelago's own
public documentation and code (MIT), from gloveworld (the decompilation), from the game's code in `weemitt/`, and from
tests in the game. Other games' APWorlds may be studied for design only.

## Where it fits

- Archipelago is a mode of Single Player. The SINGLEPLAYER page gets an ARCHIPELAGO row.
- It runs on g64coopdx's own copy of weemitt.
- With Archipelago off, the game plays as before. `make regress` stays at 0 differences.
- The Windows program comes first. Linux builds and tests too.
- Online co-op with Archipelago is later work. Every item and location is an event at a frame, as session events
  are. Solo play applies them at the next frame. A later online mode can put the same events into a session.

## The game facts the design rests on

From gloveworld and the port. "D" is gloveworld, "P" is `weemitt/src`.

- The game has 6 worlds: Atlantis, Carnival, Pirates, Prehistoric, Fear and Space (`enum World`, D
  include/enums.h). Each world has 3 levels, a boss and a bonus level. Space's boss spans levels 38 to 40.
- Each level has a bit: `(world - 1) * 5 + n`. `n` is 0 to 2 for the levels, 3 for the boss and 4 for the bonus.
- The save slot (`SaveSlot`, D include/save.h) holds three 30-bit fields: `levels` (done), `allGaribs` (done with
  every garib) and `visited`. It also holds `hubTarget` (crystals earned) and `hubLevel` (crystals placed in the
  cave).
- `CheckForLevelCompleted` (D game.c) sets the `levels` and `allGaribs` bits at a level's end screen.
- The game does not remember single garibs. Every visit loads them all again. The level file sets their number
  (`numGaribs`, counted in `parse.c` while the level loads).
- The wayroom's doors open in order: a level's door opens when the level before it is done (`StartNewLevel`, D
  game.c).
- A bonus door opens on Normal difficulty when the bonus is done or all 3 levels of the world have every garib
  (`BonusOpen`, D game.c). It never opens on Easy.
- Beating a boss for the first time raises `hubTarget`. The first visit to the cave also gives one. `DoCaveStuff`
  places each crystal and raises `hubLevel`. At 7 crystals placed, the ending plays.
- The hub closes a world's portal while a crystal waits to be placed (`CheckForExit`, D game.c, exit types 6 to 11).
- All of the glove's moves are open from the start. The garib locate spell is the only gated one.
- Potions (`enum Pickup`) change the ball or the glove for a time. They lie in the levels.
- `LoseLife` (P game/hand.c) takes a life. `KillHand` starts a death.

These facts are from the code. The ones marked "test" below need a run in the game with the ROM.

## Locations

The recommended set has 54 locations.

| Location | Count | Sent when |
| --- | --- | --- |
| A level's end | 18 | The level's `levels` bit is set for the first time |
| A level with every garib | 18 | The level's `allGaribs` bit is set for the first time |
| A boss beaten | 6 | The boss's `levels` bit is set for the first time |
| A bonus level's end | 6 | The bonus's `levels` bit is set for the first time |
| A bonus level with every garib | 6 | The bonus's `allGaribs` bit is set for the first time |

The client watches the save slot's bits. A new bit becomes a location event. Nothing in the level code changes for
these.

An option adds single garibs as locations ("garibsanity"). The game has no record of single garibs. A run in the game
with the ROM found how to number them:

- A level's total (`numGaribs`) counts the level file's garibs, without extra lives, and one garib for each enemy that
  drops one when it is beaten (`enemyStats` flag 0x40). For every level, the two parts add up to the total.
- The level file's garibs come first. Their number is their order among the garibs the game makes at load, as the
  Forge numbers them (`G64ForgeGaribMade`).
- The enemies' garibs come next, in the order of the enemies in the game's table (`enemies[]`).
- Every hub map, from `HUB1` to `HUB8`, has all 6 world portals (exit types 6 to 11). Keys can gate them directly.

The APWorld holds each level's count (`GARIB_COUNTS` in `data.py`): 1,496 garibs in all. The counts are numbers only.
`tests/rom/ap.c` checks them against the game with the player's own ROM.

## Items

| Item | Count | Kind | What it does |
| --- | --- | --- | --- |
| A world's key | 6 | Progression | Opens that world's portal in the hub |
| A crystal | 7 | Progression | Raises `hubTarget`; the glove places it in the cave |
| Garib locate spell | 1 | Useful | Turns on the spell, as cheat bit 1 does |
| Extra life | rest | Filler | One life |
| Health | rest | Filler | Full health |

Options add more:

- **Door keys**: 18 progression items, one for each world's level 2, level 3 and boss door. Each is named after its
  level, such as "Carnival 3" or "Fear Boss" (the owner's choice). Each opens its door in the
  wayroom. Without the option, the doors open in the game's order.
- **Traps**: potions that act on arrival, such as the frog or the stun. A trap item is applied at a safe frame.

The hub always loads its last map (`HUB8`, as cheat bit `0x1000000` does). The portals then follow the keys, not the
crystals (test).

## The logic

- The hub and the cave are open at the start. The player starts with one world's key. The option "Starting world"
  picks which, or picks at random.
- A world's levels need its key. Without door keys, the game's order needs nothing more: level 1 opens the way to
  level 2, and so on.
- With door keys, a door needs its key. A level's end leads straight to the next level only with that level's key;
  without it, the glove goes back to the wayroom (`G64ApAfterExit`).
- With Level Gates, a level's end and its every-garib location need the level's in-level item. The game sets the
  every-garib record on the level's end screen, so it needs the end. A single garib needs the item only when the
  distance test puts it past the gate (`GATE_GARIBS` in `data.py`). Without door keys, the game opens a level's door
  once the level before it is done: a door then needs the in-level items of the levels before it, and the boss and
  bonus doors need all three.
- The starting wayroom's three in-level items come at the start with its key ("The start", below).
- Door keys and Level Gates together need Garibsanity: 47 of the 54 items would open the way, and no fill fits
  them. The world refuses that yaml.
- A level's garib location needs the level. The potions a level needs lie in the level, so the logic adds nothing.
- A bonus level needs its world's 3 garib locations. It needs Normal difficulty. The mode plays on Normal.
- The goal needs as many crystals as "Crystals needed" says.

## The goal

The goal is to place a number of crystals in the cave. The option "Crystals needed" sets the number, from 1 to 7.
When the cave holds that many, the client sends the goal (`StatusUpdate` with status 30). At 7 the game's own ending
plays. Below 7, the cave places the crystals and the run is over; the player may keep playing.

## Options

| Option | Values | Recommended default |
| --- | --- | --- |
| Crystals needed | 1 to 7 | 7 |
| Starting world | Atlantis to Space, Random | Atlantis |
| Door keys | On, Off | Off |
| Level Gates | On, Off | On |
| Garibsanity | On, Off | Off |
| Traps | 0 to 100 percent of the filler | 0 |
| DeathLink | On, Off | Off |

## Cheats

A run has solo's Cheats window: the Esc menu's **Game**, **Cheats**. Every cheat is off until the player turns it on.

- **Infinite lives** and **Infinite health** work. They don't open anything.
- **Unlock all levels**, **Level select**, the pause menu's cheat list and **Go to level** are gray. The run's items
  open the portals, the levels and the hub's stages. The game side reads the OPEN LEVELS bit (`0x2000000`) and the
  HUB8 bit (`0x1000000`) as items.
- The window changes solo's own settings (settings.ini's `[solo]`). A run starts with **SINGLEPLAYER**, **OPTIONS**'
  **INFINITE LIVES** and **INFINITE HEALTH** only. Its start leaves **UNLOCK ALL LEVELS**, **LEVEL SELECT CHEAT** and
  **PAUSE CHEAT LIST** off, whatever **OPTIONS** says (`apply_logic_settings` in `weemitt/src/port/platform.c`). The
  log says so when one of them was on.

## DeathLink

- **Sending.** A hook at the start of `LoseLife` sends a death. A death that came from the server is not sent back. A
  death in a bonus level is not sent: the game does not count it as a life.
- **Receiving.** A received death waits for a safe frame. The frame is safe when the game is in play
  (`gameInfo.mode` 4), not paused, the hand is not already dying, and the level is not the cave, the intro or the
  outro. The game then calls `KillHand`. A death that arrives in a bonus level is dropped.
- The Bounce body is `{"time", "source", "cause"}`. The client ignores the copy of its own death by its `time`.
- One death waits at most. Deaths that come while the game is paused, in a tip, the cave or the intro would
  otherwise kill the glove one after another when play goes on. The client keeps one, and the game's queue takes a
  second one as given.

## The save data

The Archipelago save never touches `eeprom.bin`, `eeprom-solo.bin` or the online save. It lives in `archipelago/`
beside the other saves, as two files for each seed and slot. Their name is the seed's name, a dash and a hash of the
seed and the slot (`ap_save_name`):

- `<name>.ap`, the client's save (apsave.h): a version number, the seed's name, the slot's name and the server's
  address (no password), the number of received items whose one-time effects the game has had, whether the goal was
  sent, and the locations already checked. A CRC-32 guards it.
- `<name>.eep`, the game's own save file for the run.

A received death that has not been applied is not saved: it lives in the connection only.

The game writes it as it writes the solo save: a new file, then a replace, with a `.bak` on the first write. A
damaged file starts no run and shows the error. The server's own state (its checked locations and the full item
list on `Sync`) rebuilds the file.

## Where the code goes

| What | Where |
| --- | --- |
| This design | `g64coopdx/docs/archipelago.md` |
| The APWorld (Python) | `g64coopdx/archipelago/glover_pc/` |
| Its tests | `g64coopdx/archipelago/glover_pc/test/`; `archipelago/test.sh` runs them |
| The game's hooks: gates, location events, item grants, deaths | `weemitt/src/game/g64ap.c` and `g64ap.h` |
| The client: connect, sync, checks, items, reconnect, DeathLink | `src/archipelago/` |
| The JSON reader and the WebSocket frames | `src/archipelago/`, each with a fuzz target in `tests/fuzz/` |
| The menu row and its connect page | `weemitt/src/port/g64launcher.cpp` |
| The save file | `weemitt/src/port/platform.c`, beside the solo save |
| The player's guide page | `docs/guide/Archipelago.md` |

The game's hooks never touch the network. The client never touches the game's memory. The two meet at a queue of
events. Each event has a kind, a value and the frame it applies at. The game reads the queue between frames.

## In the game

The window shows a run's status as icons and numbers, with no words (`draw_ap_status` in weemitt/src/port/menu.cpp,
from `G64ApHudInfo` and the client's status):

- **The connection.** A crossed ring in the top right corner. It is gray and blinks while the connection is lost
  and the client connects again (`AP_CLIENT_AWAY`). It is red when the room refused the run or holds another seed
  (`AP_CLIENT_GONE`): the client then stays away, since another try would get the same answer. The game plays on in
  both cases, and its checks are kept for the next connection.
- **The hub.** A padlock over each portal whose key is missing. A crystal in the top left corner, with a number,
  while crystals wait to be placed in the cave.
- **The pause menu.** A strip at the top: the six worlds' keys in the hub's order, lit or dark; under each, with
  door keys, the keys of its level 2, level 3 and boss doors; a crystal with the crystals held and needed, yellow
  once the cave holds what the goal needs; and a star for the garib locate spell.

A shut portal plays no sound: no sample of the game's was chosen for it.

## The network library

Archipelago speaks JSON over WebSocket on port 38281. Hosted rooms use TLS (`wss://`). The server asks clients to
support compression (permessage-deflate) and calls an uncompressed link deprecated.

The recommended stack:

| Part | Library | License |
| --- | --- | --- |
| TLS | mbedTLS 3.6 LTS | Apache-2.0 |
| Compression | zlib | zlib license |
| WebSocket handshake and frames | g64coopdx's own code | MIT |

- mbedTLS 3.6 is one tree of C. It builds with a plain Makefile on Linux and with MinGW-w64 for Windows. Version 4
  splits its crypto into another project.
- The certificates come from the system. On Windows the client reads the system store (`CertOpenSystemStore`). On
  Linux it reads the system's bundle. The program ships no certificate bundle.
- The WebSocket part is small: the HTTP upgrade, frames, masking, and permessage-deflate on zlib. Owning it keeps
  one Makefile and gives each parser a fuzz target.
- The client tries `ws://` first for a bare address, then `wss://`, as Archipelago's own client does.

The other choice is libwebsockets (MIT). It does the whole job, but it is large and builds with CMake. wslay (MIT)
does frames only and was last changed in 2022.

`tools/build_ap_deps.sh` fetches mbedTLS 3.6.8 and zlib 1.3.2 from their official repositories, checks each tag's
commit, and builds them as static libraries for Linux and for Windows into `weemitt/deps/`. `THIRD_PARTY_NOTICES.md`
lists both.

## The client

The client is in `src/archipelago/`:

- `apnet.c`: the connection's own thread. It opens TCP, then TLS when asked, and the WebSocket. The game's thread
  sends and takes whole messages through two queues.
- `apws.c`: the WebSocket's upgrade, frames and compression. The client sends uncompressed messages, which the
  extension allows. It inflates the server's messages up to 4 MB.
- `apjson.c`: a bounded JSON reader, which refuses texts deeper than 32 or with too many nodes, and a writer.
- `approto.c`: the protocol, without I/O. It checks every count, index and id from the server.
- `apsave.c`: the save file, with a CRC-32.
- `apclient.c`: the work of each game update. It gives the game its items, sends the game's checks, deaths and goal,
  keeps the save, and connects again after a lost connection, waiting 5 seconds at first and up to 30.

The client connects with `items_handling` 7: every item comes from the server, the starting key included. It adds
the DeathLink tag when the slot data asks for it.

## Tests

- **Without a server:** the APWorld's tests and Archipelago's generic tests (`AP_TEST_WORLDS=... pytest`); a seed
  generated from a test yaml; the JSON reader and the WebSocket frames against fixed messages; the save file, also
  damaged; the fuzz targets.
- **With a local server:** `MultiServer.py` with the test seed. A script plays the game without a window and checks:
  connect, a location sent, an item received and applied, a reconnect that resyncs, a DeathLink each way, the goal.
- **With the ROM:** the hub with keys, the wayroom with door keys, the crystals and the ending, and `make regress`
  with the mode off.

## What the game test covers

`make ap` (tests/rom/ap.c) runs the game side with the ROM. It checks:

- the garib count of every level against the APWorld, and the numbers of the level file's garibs;
- a garib taken with Garibsanity on, as a location;
- the Atlantis portal, shut without its key and open with it;
- level 2's door with door keys, shut without its key and open with it, and open by the game's rule with the mode
  off;
- the crystals received, as the save's crystals to place;
- level bits as locations, and no location for a boss's garib bit;
- an extra life and a frog trap;
- a death from DeathLink, which takes a life and is not sent back, and a death in the level, which is sent;
- no event and no item with the mode off.

`make regress` shows 0 differences with the hooks in.

## What the client's tests cover

- `make ap-test` (tests/net/ap_test.c): the JSON reader's limits and escapes; the RFC's upgrade example, a wrong
  answer, fragments around a ping, two compressed messages that share a window, broken frames, and a message that
  inflates past 4 MB; the protocol through a whole connection, with the item index rules, Sync, refusals, a room with
  another seed, DeathLink and bad slot data; the save file, with every byte changed in turn; addresses.
- `make ap-live` (tests/net/ap_live.c): two Glover PC slots in a room of Archipelago's own server, plain and with TLS.
  Both connect; each checks its 54 locations and receives its 55 items; one connects again and gets everything back;
  a death goes from one to the other; an unknown slot is refused.
- `make fuzz-approto`, `fuzz-apws` and `fuzz-apsave`: the parsers under libFuzzer.

## The menu

SINGLEPLAYER has an ARCHIPELAGO row (weemitt/src/port/g64launcher.cpp, `PAGE_AP`). Its page has SERVER, SLOT,
PASSWORD and CONNECT.

- The fields keep any printable character as typed. A slot's name is case-sensitive. The game's fonts have capitals
  only, so the page draws a small letter as a smaller capital and "_" as a dash on the line's foot
  (`G64_TITLE_CASE`). The password shows as stars.
- The controller types with the on-screen keyboard (docs/playing-online.md, "The on-screen keyboard"). Its set of
  letters (`apChars`) has both cases, with a case key, and the marks `_!'*,-./:?`. Z takes a letter away.
- CONNECT is gray until SERVER holds an address the client can connect to (`ap_client_address_ok`): the first
  visit's "archipelago.gg:" has no port. A scheme counts in any case.
- A pasted room link, archipelago://slot:password@host:port, goes to its three fields (`split_ap_link`).
- While a bar of typed text is chosen, a move of the mouse chooses no other bar. A click or a key does.
- A change to a field takes the last failure's reason away.
- The program keeps the server and the slot in `archipelago.txt` in its folder. It doesn't keep the password.
- CONNECT starts the client and waits on the page. B while it waits stops the connection. A failed connection
  shows its reason under CONNECT.
- Once the client is ready, solo starts with the run's own save file, `archipelago/<name>.eep`, beside the client's
  save, `archipelago/<name>.ap`. The game makes the file `AP` at Normal the first time (`G64SoloFillSave`), and
  CONTINUE goes on with it. That save has no CHOSIS.
- The start screen gives the game back its memory when it closes. The client then sets the game's mode and items
  again (`ap_client_game_start`). Until then it gives the game no items.
- `ap_client_frame` runs once per window frame in solo (weemitt/src/port/platform.c). Leaving solo writes the save
  and closes the connection.

The new strings are labels: ARCHIPELAGO, SERVER, SLOT, PASSWORD, CONNECT and CONNECTING; the reasons BAD ADDRESS, NO
SERVER, SECURE CONNECTION FAILED, NO SUCH SLOT, WRONG PASSWORD, SLOT IS NOT GLOVER PC, WRONG VERSION, SAVE DAMAGED
and SERVER ERROR; and the ARCHIPELAGO page's CASTLE INTRO and FIRST TIP. The game makes the file name AP. The item notice
joins an item's name and a sender's name with "from", such as "Fear 1 Drawbridge from Alex": the owner's exception
to the labels-only rule.

The page:

- It opens on SERVER or SLOT when one is empty, on PASSWORD when the last good connection used one, and on CONNECT
  otherwise.
- CONNECT reads CONNECTING while it waits, and the cursor stays on it. After a failure the cursor goes to the field
  the reason points at.
- The program keeps the server and the slot only after a good connection.
- B stops a connection at once. A thread stuck in a TCP connect frees itself when it ends.

Item notices show at the top of the picture for 4 seconds each, in the order the items came (`draw_ap_notice` in
weemitt/src/port/menu.cpp). The items held when the game starts show none.

Playtests in the window, under Xvfb, with local Archipelago servers: the page and its fields, CONNECT into the hub,
an Extra Life from the server's console (3 lives to 4), a Frog Trap, a DeathLink from another client (a life lost),
NO SUCH SLOT and NO SERVER. After the fixes: the page opening on SLOT, the cursor back on SLOT after NO SUCH SLOT,
the hub with no castle intro and no tip, and "Crystal from Beta" and "Garib Locate Spell from Beta" as a second slot
checked its locations.

## In-level items

Each in-level item holds back one puzzle near a level's end. While the item is missing, the puzzle's conditions may
hold, but the game doesn't run its actions (`G64ApGateHolds` in `RunPuzzle`, weemitt/src/game/puzzle.c). The puzzle
keeps its times left. The game remembers that the conditions held. When the item arrives in that level, the puzzle
runs at once (`G64PuzzleRunNow`). A button that stays down after one press is covered that way.

The puzzles were found in the level files of the player's ROM: one reviewer per world read each level's puzzles,
tagged platforms and end exit, and a second tried to refute each finding. The numbers count the puzzles from the
first in the game's list, once the level has loaded.

| Item | Level | Puzzle | What it holds back |
| --- | --- | --- | --- |
| Atlantis 1 Door | 10 | 4 | The two halves of the end door |
| Atlantis 2 Door | 11 | 9 | The end door |
| Atlantis 3 Whale | 12 | 18 | The whale's ride to the end |
| Carnival 1 Rocket | 15 | 3 | The rocket up to the end |
| Carnival 2 Fan | 16 | 2 | The fan that stops |
| Carnival 3 Door | 17 | 2 | The door beside the end |
| Pirates 1 Plank | 20 | 15 | The plank to the end boat |
| Pirates 2 Door | 21 | 4 | The exit door |
| Pirates 3 Platform | 22 | 12 | The platform to the end |
| Prehistoric 2 Platforms | 26 | 9 | The platforms across the gap |
| Prehistoric 3 Lift | 27 | 21 | The lift to the end |
| Fear 1 Drawbridge | 30 | 4 | The drawbridge before the end |
| Fear 2 Door | 31 | 1 | The back door before the end |
| Fear 3 Spikes | 32 | 7 | The spikes at the teleport door |
| Space 1 Door | 35 | 15 | The exit door |
| Space 2 Door | 36 | 10 | The two door halves before the end |
| Space 3 Gate | 37 | 13 | The gate on the way to the end |

Prehistoric 1, the bosses and the bonus levels have none. The starting wayroom's three in-level items come with
the starting key. Carnival 2 Fan, Fear 3 Spikes and Prehistoric 2
Platforms are the least certain: a playtest may show that the way around them is open.

The garibs past a gate come from a test of distance (`G64ApGaribsPastGate`): a garib counts as past the gate when it
is no farther from the level's end exit than the gate's object, plus 100 units. An enemy's garib counts at the
enemy's start. The test finds garibs past the gate in 9 levels and none in the other 8. It doesn't follow the level's
paths, so a playtest may move garibs in or out.

## Moves and ball forms

Each of 12 moves may be an item. Each has its own option, off by default. A move that is an item does nothing until
its item arrives. The game asks `G64ApMoveBlocks` in `ConditionsMet` (weemitt/src/game/hand.c), next to the extra
game modes' check. The double jump and the jump onto the ball with L have their own checks. The game's own jumps
still happen: a trampoline, a catapult, a dismount and a quake call `ApplyAction` directly.

| Item | Number | The hand's actions it allows |
| --- | --- | --- |
| Jump | 80 | `HAND_JUMP` |
| Double Jump | 81 | The second A press in the air |
| Cartwheel | 82 | `HAND_CARTWHEEL` |
| Crawl | 83 | `HAND_CRAWL` |
| Fist Slam | 84 | `HAND_SLAM` |
| Climb | 85 | `HAND_CLING`, the ledge grab |
| Push | 86 | `HAND_PUSH` |
| Throw | 87 | `HAND_THROW`, `HAND_THROWAIM`, `HAND_LOB` |
| Bounce | 88 | `HAND_BOUNCE` |
| Slap | 89 | `HAND_PREWHACK`, `HAND_WHACK`, `HAND_AIRBOURNEWHACK` |
| Roll | 90 | `HAND_BALLWALK` |
| Catch | 91 | `HAND_CATCH` |

The ball's forms may be items too: Bowling Ball (100), Ball Bearing (101), Crystal Ball (102) and Power Ball (103). R
changes the ball in a fixed order: Rubber, Bowling, Bearing, Crystal, then back to Rubber. The Power Ball comes after
the Crystal Ball only with the game's cheat. In a run, `G64ApNextBall` takes the next form in that order that the
player holds. With the Power Ball option on, the Power Ball follows the Crystal Ball once its item arrives. The beach
ball and the snowball go back to Rubber, as in the game. With the forms not items, the cycle is the game's own.

The slot data gives `moves` (a mask of 12 bits, one for each move that is an item), `ball_forms` and `power_ball`.
A seed without them has none of these items.

Without the Push item, the glove and the ball move no push block. The game moves a block in the collision code for
any actor with mass (`CollideActorWithPlane`, collision.c), not through the hand's action, so `G64ApPushBlocked`
sits there. Enemies still move blocks. In the ball-steering bonus levels (Prehistoric and Fear), the hop over lava is
the Bounce action, so it needs Bounce too. The Carnival Bonus cannon and the Space Boss 3 turret fire on the A button
itself, so no move item holds them back. The roll that deep water forces on a floating ball stays free.

### Options

Each move has its own option, `shuffle_jump` to `shuffle_catch`, off by default. `ball_forms` (on by default) makes
the Bowling Ball, Ball Bearing and Crystal Ball items. `power_ball` (on by default) adds the Power Ball. Shuffle Jump
needs a game in the multiworld that doesn't shuffle Jump: every level's first check needs Jump, so Glover PC games
that all shuffle it have nowhere to put it.
Jump goes within the run's first checks (`early_items`). Door Keys with three or more of Fist Slam, Push, Throw,
Bounce and Slap need Garibsanity: the items then outnumber the checks that can hold them.

### The logic

A study of each level read its puzzles, platforms and buttons, and the code behind each move and ball form. Scripted
runs of the game then settled the open questions:

- The glove can't jump while it holds the ball. An A tap then lobs the ball, and the lob is the Throw move.
- No move but Throw or Bounce raises the ball 100 units.
- A slapped Bowling ball always breaks a Bowling block. A Bowling ball let go while rolling breaks one only at the
  right moment.
- In Atlantis 2, a Bowling ball sinks onto the button under the water and opens the end door. It also breaks block
  107. So that level's end needs Fist Slam or the Bowling Ball.
- Space's glove buttons 137, 90, 92, 71, 126 and 145 need Fist Slam.

The logic holds only the needs the study rated certain or likely (`NEEDS` in data.py). The owner chose that over the
guesses. A playtest may still find a level that needs more. Fist Slam always needs Jump as well: the game allows a
slam only from a jump. A wall that only a Bowling ball breaks needs Throw or Slap as well: a Bowling ball let go
while rolling breaks one only on a single frame. A wayroom door needs the needs of the levels behind the doors
before it.

| Level | End | Every garib |
| --- | --- | --- |
| Atlantis 1 | Jump, Fist Slam | Jump, Fist Slam |
| Atlantis 2 | Jump, Fist Slam or Bowling Ball | Jump, Fist Slam, Bowling Ball, Throw or Slap |
| Atlantis 3 | Jump | Jump, Fist Slam or Throw |
| Atlantis Boss | Jump, Fist Slam, Throw or Slap or Bounce | |
| Atlantis Bonus | Jump | Jump |
| Carnival 1 | Jump, Fist Slam, Ball Bearing | Jump, Fist Slam, Ball Bearing |
| Carnival 2 | Jump, Fist Slam | Jump, Fist Slam, Bowling Ball, Throw or Slap |
| Carnival 3 | Jump, Fist Slam | Jump, Fist Slam |
| Carnival Boss | Throw, or Bounce and Slap | |
| Pirates 1 | Jump, Fist Slam, Throw, Bowling Ball or Ball Bearing | the same |
| Pirates 2 | Jump | Jump |
| Pirates 3 | Jump | Jump, Fist Slam, Bowling Ball, Throw or Slap |
| Pirates Boss | Throw | |
| Pirates Bonus | Fist Slam | Fist Slam |
| Prehistoric 1 | Jump, Fist Slam, Bowling Ball, Throw or Slap | the same |
| Prehistoric 2 | Jump | Jump, Fist Slam |
| Prehistoric 3 | Jump, Fist Slam | Jump, Fist Slam |
| Prehistoric Bonus | Bounce | Bounce |
| Fear 1 | Jump, Fist Slam, Push | the same |
| Fear 2 | Jump, Throw or Slap | Jump, Push, Throw or Slap |
| Fear 3 | Jump | Jump |
| Fear Boss | Jump, Fist Slam | |
| Space 1 | Jump, Fist Slam | Jump, Fist Slam |
| Space 2 | Jump | Jump |
| Space 3 | Jump | Jump, Fist Slam, Ball Bearing or Throw |

The other levels need none. No level needs Double Jump, Cartwheel, Crawl, Climb, Catch, Roll, the Crystal Ball or
the Power Ball: those items are useful, never needed to finish.

### The start

The starting key comes with what the starting wayroom's three levels need: their in-level items, and the moves and
forms their ends need, except Jump. With Door Keys, the starting wayroom's level 2 key comes too. With fewer items
given, the fill failed on about 1 seed in 10: the first checks were too few for the items that open the rest. With
them, 2,160 seeds across 15 option mixes filled.

## Entrances

The Entrance Randomizer option moves where entrances lead. It is off by default. Its values:

| Value | What moves |
| --- | --- |
| `world_portals` | Each hub portal leads to another world's wayroom |
| `levels_within_worlds` | Each wayroom door leads to another level of the same world |
| `levels_across_worlds` | Each wayroom door leads to a level of any world |

Shuffle Bosses and Bonus Levels (off by default) lets the bosses and bonus levels move with the levels. Without it,
they stay behind their own doors.

A level's place is its level bit: world * 5 + slot. The entrance at a bit is its wayroom door. In the game, a level's
end leads straight to the next level of its world, and level 3's end to the boss. With entrances moved, the end of
the level behind an entrance leads to the level behind the next entrance. A lost level, such as a bonus level that
times out, goes back to the wayroom. After the boss's entrance, the glove goes
to the hub, or to the wayroom when its bonus door is open. After the bonus's entrance, it goes to the wayroom. Keys
open portals: the Atlantis Key opens the Atlantis portal, whichever world is behind it. The hub puts a returning
glove at the portal it went through.

A wayroom door opens as in the game, with the levels behind the doors: door n opens when the level behind door n - 1,
or behind door n, is done. The bonus door opens when the bonus is done, or when every garib of the levels behind
doors 1 to 3 is taken. A boss behind one of those doors counts once beaten.

The game's side is `G64ApAfterExit` in weemitt/src/game/g64ap.c. It runs after the game picks the next level in
`CheckForExits` (game.c) and changes the level and world. `G64ApDoorOpen` and `G64ApBonusOpen` open the doors. The
slot data gives `portals` (6 worlds, 0 to 5) and `entrances` (30 level bits, 0 to 29). A seed without the option
sends neither, and the game's own entrances stay.

### The portraits' flyovers

Each wayroom door has a portrait over it: a plaque platform with tag 11 to 15, or 21 to 25 once the level's garibs
are all found (the higher of the two shows). Tag 11 + k is over door k: level 1, 2, 3, the boss and the bonus. In the
game a plaque shows a fixed picture, such as the door's number.

In every Archipelago run, the nearest portraits play a short flyover of the level their door leads to, as Non-stop's
portraits do (docs/non-stop.md, "The portraits' flyovers"). With moved entrances, that is the level the seed puts
behind the door. Without them, it is the door's own level. A seed with `world_portals` alone moves no door, so its
portraits play their own doors' levels. Outside Archipelago, the portraits stay the game's.

- `G64ApPortraits` (g64ap.c) gives each portrait's middle, its door's level (`G64ApSlotLevel` of the entrance's
  target) and the address its plaque's display list reads its picture from (`G64Plaque` in g64nonstop.c). It reads
  the game's state and changes nothing.
- A run is solo: the game's own state is drawn, and there is no view copy to change. So the plaque's list stays as it
  is. The renderer reads the picture's address as the inset's instead (`gfx_inset_alias` in weemitt/src/gfx/gfx.c, at
  the G_SETTIMG in gfx_dl.c). An inset's own draw reads the game's memory. A level's picture is in the inset slot of
  its level bit, so a picture never shows over a door that leads elsewhere.
- Solo has no boot state. The first flyover makes one: the state from before the start screen (as the start screen's
  backgrounds use it), then power-on. The mode is off in it. Levels are built from it as in Non-stop, and the engine's
  state is saved before and loaded again after: the game's memory, its variables, the save file's bytes and the sound
  table come back as they were.
- `netplay_solo_flyovers` (src/client/netplay.c) runs once for each drawn frame of solo, before the draw
  (weemitt/src/port/platform.c). Pictures are drawn once for each game frame. With solo_blend more frames are drawn
  than the game runs, and those draw none.
- The limits are Non-stop's: the 3 nearest portraits in the picture, within 1,500 units, play; 2 pictures in a game
  frame; 1 level built in a game frame; 6 level states kept, about 45 MB. A wayroom has 5 doors, so a visit keeps all
  of its levels. The boot state adds one state, about 7.4 MB, from the first flyover to the run's end. Every run that
  visits a wayroom pays these, with or without moved entrances.
- The hub's portals have no picture of their worlds. In the level file each portal is an invisible exit box
  (`gbl_bt`, exit types 6 to 11) in the hub's landscape, with no plaque platform near it. Nothing there shows a world,
  so nothing changes.

The tests: `make ap` checks the portraits of the Atlantis and Pirates wayrooms against the slot data, that two doors
lead to the levels their portraits show, and that the five flyovers draw with no change to the state. Without moved
entrances, it checks that the Atlantis and Space wayrooms' portraits give their doors' own levels, and that their
flyovers draw with no change to the state. With the mode off, there are none.
`make apwindow` (tests/rom/ap_window.py) plays a run without a server (`G64_TEST_AP_ENTRANCES`) from Atlantis's
wayroom in the window: the log names the moved levels, the middle portrait's flyover plays, the plaque is the game's
with `G64_TEST_NO_FLYOVERS`, and the hash is the same with and without, with whole frames and with solo_blend. A
third round has no moved entrances (each entrance -1 in the hook): the log names Atlantis's own levels, and the same
checks hold.
Solo takes test pictures with `G64_TEST_SHOTS` at its window frames.

## Warps

A warp is a platform with a teleport record: it sends the glove, the ball or both to a fixed point in the same
level. The game has 12, in 6 levels, and Fear Bonus has 4 more that only wrap its arena's edges. The Warp Randomizer
option links each of the 12 to the arrival point of another, in its own level or another level. It is off by
default.

| Warp | Level | What it is in the game | Pad's area | Arrives in |
| --- | --- | --- | --- | --- |
| 1 | Atlantis 3 | Into the secret room | Main part | Secret Room |
| 2 | Atlantis 3 | Out of the secret room | Secret Room | Main part |
| 3 | Carnival 2 | The pad under the water | Main part | Main part |
| 4 | Carnival 3 | Up from the pit | Pit | Main part |
| 5 | Pirates 3 | The short hop behind the Bowling door | Main part | Main part |
| 6 | Pirates 3 | Up from the secret room, with the ball | Secret Room | Main part |
| 7 | Pirates 3 | Down to the secret room | Main part | Secret Room |
| 8 | Pirates 3 | Up from the secret room (the room's doorway) | Secret Room | Main part |
| 9 | Fear 3 | The teleport door past the spikes | Main part | End Side |
| 10 | Space 1 | Back from the far side | Far Side | Main part |
| 11 | Space 1 | Out to the far side | Main part | Far Side |
| 12 | Space 3 | Up to the upper part, which holds the end | Main part | Upper Part |

**The values.** `decoupled`: each warp's target is drawn on its own. `coupled`: the warps are linked in twos, and
each of a pair leads to where the other arrived in the game. Both draw again until every closed-off area has a way
in: a secret room whose only way in starts inside it would be shut.

**In the game.** `G64ApWarpLeaves` (g64ap.c) is asked in `CheckActorForTeleport` (actor.c). A linked warp takes the
glove and the ball together, also where the game's own warp takes one of them: one arrival point is in water, where
a glove without the ball dies. A ball that rolls in alone stays. A warp to another level ends the level without its
end screen (`G64ApAfterExit`), loads the other level, and puts the glove at the arrival point once the level's start
has set it down. Space 1's far-side arrival moves 270 units: the platform at the game's own point is not there when
the level starts. A death after a warp goes back to the level's own checkpoint, which may be in another area.

**The areas.** The level files hold no walls or floors, so which places connect is read from the positions of the
pads, arrival points, garibs and ends, and from the earlier study of each level. The owner checked the draft
against pictures of each warp. Space 3 changed: its warp is the way up to the end on a fresh visit. The large fan
that also leads up starts from a button up there, and checkpoints 3 and 4 are up there too.
The areas are in `WARP_AREAS` (data.py): each closed-off area, its garibs and whether it holds the level's end.
Carnival 3's pit is entered by a drop. Fear 3's End Side and Space 3's Upper Part hold their levels' ends, so Fear 3
Spikes guards the door's pad and not the end. 

**L-cancelling.** The speedrun community calls mashing L while rolling on the ball L-cancelling. It goes very fast,
and from the main part it reaches the secret rooms of Atlantis 3 and Pirates 3 without their warps. Few players know
it, so the logic counts on it only with the L-Cancelling option, off by default (`TRICK_WALKS` in data.py). It needs
the Roll move, which is then progression.

**The logic.** With the option on, each closed-off area is a region, and reaching it is an event. A warp is an
entrance from its pad's area to the area of the arrival point it leads to. A pad in a level's main part needs what
the level's end needs. A level's end sits in its area. The every-garib check needs every area of its level that
holds garibs. The logic may leave a player in an area with no way on: the pause menu's way back to the hub always
works, and the owner allowed that.

**Garibs that stay collected.** The game builds a level fresh each time the glove enters. With warps linked, a
level's garibs may not all be in reach in one visit. With Garibsanity, a garib that comes back looks the same as one
not yet sent. So with either option on, a garib taken stays taken
(`keepGaribs`): on a later visit it is gone and counts toward the level's total (`take_kept_garibs`). The game sends
every garib taken as a location number, also without Garibsanity. The client keeps them in the run's save and gives
them back to the game at the start. The server ignores the numbers that are no locations of the seed.

The slot data gives `warps`: 12 numbers from 0 to 11, each once. A seed without the option sends none.

## What waits for a test in the game

- Crystals given out of order, and the ending at the goal, played through.
- A received death in every kind of level.
