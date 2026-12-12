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
- With door keys, a door needs its key.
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
| Garibsanity | On, Off | Off |
| Traps | 0 to 100 percent of the filler | 0 |
| DeathLink | On, Off | Off |

## DeathLink

- **Sending.** A hook at the start of `LoseLife` sends a death. A death that came from the server is not sent back. A
  death in a bonus level is not sent: the game does not count it as a life.
- **Receiving.** A received death waits for a safe frame. The frame is safe when the game is in play
  (`gameInfo.mode` 4), not paused, the hand is not already dying, and the level is not the cave, the intro or the
  outro. The game then calls `KillHand`. A death that arrives in a bonus level is dropped.
- The Bounce body is `{"time", "source", "cause"}`. The client ignores the copy of its own death by its `time`.

## The save data

The Archipelago save is a file of its own. It never touches `eeprom.bin`, `eeprom-solo.bin` or the online save. It
lives in `archipelago/` beside the other saves, one file for each seed and slot:
`archipelago/<seed name>-<slot>.sav`. It holds:

- a version number;
- the seed's name, the slot's name and the server's address (no password);
- one `SaveSlot` image (0x1C bytes), as the game keeps it;
- the index of the next item to receive;
- the items applied so far, by kind (keys, crystals, door keys, spells);
- the locations already checked;
- the checks not yet confirmed by the server;
- the received deaths not yet applied.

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

- The fields keep any printable character as typed. A slot's name is case-sensitive. The page draws what the
  menu's font has. The password shows as stars.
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

The new strings are labels: ARCHIPELAGO, SERVER, SLOT, PASSWORD, CONNECT and CONNECTING, and the reasons BAD
ADDRESS, NO SERVER, SECURE CONNECTION FAILED, NO SUCH SLOT, WRONG PASSWORD, SLOT IS NOT GLOVER PC, SERVER TOO OLD,
SAVE DAMAGED and SERVER ERROR. The game makes the file name AP.

A playtest in the window, under Xvfb, with a local Archipelago server: the page and its fields, CONNECT into the
hub, an Extra Life sent from the server's console (3 lives to 4), a Frog Trap, a DeathLink from another client (a
life lost), NO SUCH SLOT and NO SERVER.

## What waits for a test in the game

- Crystals given out of order, and the ending at the goal, played through.
- A received death in every kind of level.
