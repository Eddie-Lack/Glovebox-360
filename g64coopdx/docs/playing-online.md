# Playing online (prototype)

This is the first online version. Two to sixteen players play together over the internet or a local network. Everyone
starts in the hub, the level with the portals to the game's worlds, unless the host chooses another level
([Start](#start)). The hub has a stage for each crystal in its
fountain (HUB1 to HUB8), and everyone starts in the first. Each player can then go through portals and doors alone:
every player sees the level they're in, with the other players who are in it. Each player sees their own glove's
camera. It's a test build: see "Limits" below.

## What you need

- Your own Glover (USA) ROM. Every player needs the same ROM: the host refuses a different one.
- The online program:
  - Windows: `g64coopdx-windows` from the Actions page of the
    [g64coopdx repository](https://github.com/Eddie-Lack/g64coopdx) (the "Online program" workflow) or from a
    release. Unzip it; `g64coopdx.exe`, `g64coopdx-sound.dll` and `SDL2.dll` stay together.
  - Linux: `g64coopdx-linux.tar.gz` from the same places. Its program is `g64coopdx`, with its sound player
    `g64coopdx-sound.so` next to it. In the repository, `make client` builds the same program under weemitt's name
    for it, `weemitt/build/studio64/weemitt-studio`, with `g64coopdx-sound.so` next to it.
  - Without the sound player file the game plays without sound.
  - Both downloads also hold `g64pack`, the tool that makes level packs ([below](#making-a-pack)), and the folder
    `packs`.

## Start

1. Put your ROM next to the program (`g64coopdx.exe` on Windows, `g64coopdx` on Linux) and name it `glover.z64`.
2. Start the program: double-click `g64coopdx.exe` on Windows, or run `./g64coopdx` on Linux. The start screen opens
   ([The menu](#the-menu)).
3. To host: open **MULTIPLAYER**, then **HOST GAME**, set **PLAYERS** and press **START**. The bars are **PLAYERS**, **LEVEL**, **PACK**
   and **START**, then the game's rules: **BALL CONTROLS**, **BALLS**, **WORLDS** and **LISTED**. The screen then shows a room code such as
   `F3J7WZ`; press **COPY CODE** and send it to the other players. The game starts when you press **START NOW**, also
   with fewer players than **PLAYERS**. A full room waits for it too. Below the code, the screen shows how many
   players are in. A joiner's screen says what it waits for. A key or button that is still down when the start screen ends gives the game nothing until it is let
   go: the Enter that pressed **START NOW** doesn't open the pause menu.
   - **LEVEL** is the level the game starts in: Left and Right step through the hub's stages and the game's
     levels, by name. A long name shows without the word LEVEL. It starts at **HUB 1**. Every player starts in that level, and a player who joins later comes
     into it. The start screen keeps the choice for next time.
4. To join: open **MULTIPLAYER**, then **JOIN GAME**, type the code on the **CODE** bar (Ctrl+V pastes it) and press **JOIN**. A room code
   has no I, O, 0 or 1: the **CODE** bar skips them.

### The menu

The start screen is a menu drawn with the game's own bars and letters. The bars (its rows) are down the left. The
screen shows up to five bars. A page with more scrolls: the bars follow your choice as Up and Down move past the
first or the last bar shown, and past the page's very first or last bar the choice goes round to the other end. A
yellow arrow at the left of the bars, above the first or below the last, shows that the page has more bars that way.
JOIN GAME's list of open games has the same arrows. The Esc menu's windows are no taller than the program's window.
A window or list that holds more scrolls, and a yellow arrow at its right edge points where there is more. A
panel at the right shows your player and other facts about the page. A level of the game plays behind each page, and
its name is at the top right. The game's menu theme plays.

| Page | Bars |
| --- | --- |
| First page | **SINGLEPLAYER**, **MULTIPLAYER**, **LEVEL EDITOR**, **SETTINGS**, **MODS**, **EXIT**. The panel shows your name, colors, glove and ball, and **FRIENDS**: the players of your last online game |
| SINGLEPLAYER | **CONTINUE** goes on with the file you played last, and **NEW GAME** starts a new game at the game's file select ([Solo](#solo)). **LEVEL SELECT**, **CHEATS** and **LOAD PACK** play alone with the online game's rules ([Singleplayer's tools](#singleplayers-tools)). **ARCHIPELAGO** plays in an Archipelago room. **OPTIONS** holds solo's own settings ([Solo's options](#solos-options)) |
| MULTIPLAYER | **HOST GAME** and **JOIN GAME**. While a game waits, the panels show the room code and the players who are in. A player with no name shows as PLAYER and their number, as in the game |
| LEVEL EDITOR | **CANVAS**, **EDIT LEVEL**, **EDIT PACK** and **MY LEVELS** ([The level editor](#the-level-editor)) |
| SETTINGS | **PLAYER** (name, models, colors), **CAMERA** (sensitivity, free camera, invert Y), **ONLINE** (input delay, name tags), and **CONTROLS**, **GRAPHICS** and **AUDIO**, which open the Esc menu's windows |
| MODS | **NONE** and each level pack the program finds. The chosen row says **CHOSEN**, **NONE** included. A on **NONE** takes the choice away. A on a pack opens its page ([A pack's page](#a-packs-page)). Packs of one group share one bar, named by the group, such as **HUNTER**: it opens the chosen pack of the group, or the one shown last. The panel shows the highlighted pack: its name, what it is (its `about.txt`), where it comes from (**FOLDER**, **DOWNLOADED** or **SAVED** by the Forge), its level, and **CHOSEN** when it is the choice |

**EXIT** closes the program. When you leave a game that the menu started, you come back to the menu: the pause
menu's **Exit**, **Leave**, or **Game**, **Leave** in the Esc menu during solo. In solo, B on the file select
and **QUIT GAME** in the game's pause menu come back too.

The program keeps the players of your last online game in `friends.txt` in g64coopdx's folder.

On the start screen:

| Key | Controller | What it does |
| --- | --- | --- |
| Up, Down | D-pad or stick | Chooses a bar |
| Left, Right | D-pad or stick | Changes the value on the bar (the chosen bar shows - and + at its ends). In a long list, such as EDIT LEVEL or LEVEL SELECT, moves five bars |
| Page Up, Page Down | | Moves five bars in a long list |
| Enter | A or Start | Presses the bar. On a bar with - and +, it steps the value as Right does |
| Esc | B | Goes back to the page before, or cancels while the program connects. A host on the **HOSTING** page is asked first: the page turns to **LEAVE?**, with **YES** and **NO**. On the first page, Esc opens the menu with **Settings** ([Controls](#controls)) |
| Letters | A and Z | Type on a bar with a blinking mark: a name, a title or a room code. With the controller, A opens the on-screen keyboard ([The on-screen keyboard](#the-on-screen-keyboard)), and Z takes the last letter away |
| Backspace | | Takes back a letter; on other bars it goes back. It doesn't cancel while the program connects |
| F11 or Alt+Enter | | Switches between a window and full screen, as in the game. The program keeps the choice |

The mouse works too:

| Mouse | What it does |
| --- | --- |
| Move over a bar | Chooses the bar |
| Left click | Presses the bar. On a bar with - and +, a click on its left end is -, on its right end +, and on its middle + as well. A click on **BACK**, above the page's name, goes back as B does |
| Right click | Goes back, as B does |
| Wheel | Scrolls a page with more than five bars, such as the first page, EDIT LEVEL, MODS, HOST GAME and the open games on JOIN GAME |

While you use the mouse, the game's pointer, the glove beside the chosen bar, follows it, and its fingertip is the
mouse. A key or the controller sends the pointer back to the bar. The system's pointer is hidden on the start screen,
but for the Esc menu's windows. A click on a gray bar, on a panel or on nothing does nothing. The mouse chooses a bar
only when it moves: a mouse that rests leaves your keys' choice alone.

The controller's buttons are the ones you set under Esc, **Settings**, **Controls** ([Controls](#controls)). The
game's letters have capitals only, so names and titles show in capitals. They keep the letters you typed. A name or
a title takes only the letters, digits and marks that the game's letters have: `!`, `'`, `*`, `,`, `-`, `.`, `/`,
`:` and `?`. A **NAME** left empty shows the name the program uses, `PLAYER`.

### Back to the lobby

The host's pause menu has **Back to the lobby** in its **Exit** list, also under Esc, **Online game**. It asks **Back to the lobby?** first.
**Yes** ends the game for everyone, and the whole party goes back to the start screen's waiting room. The session
stays: the same players, the room code, the chat and the level pack.

- The host lands on **HOSTING**. **START NOW** starts a new game from power-on, as the first one did. A button held
  through **Yes** doesn't press a bar on the start screen.
- A joiner lands on **JOINING** and waits for the start. Leaving there leaves the party, as before the first game.
  Its **PLAYERS** panel lists who is in the waiting room, the host first, as the host's **HOSTING** page does.
- New players can join the waiting room while it has a free place.

### The next game's setup

While the session waits (before the first start, and back in the lobby), **HOSTING** has HOST GAME's bars after
**CANCEL**: **LEVEL**, **PACK**, **OPTIONS** (the pack's options, when it has some), **BALL CONTROLS**, **BALLS**,
**WORLDS** and **CUSTOM**. The host changes them with the players in. Nobody has to leave.

- **PACK** goes through the packs and **NONE**. It passes over a pack that holds a level of the game. The players
  get the choice once it settles: 1.5 seconds after the last step, when the host leaves the bar, or at **START NOW**.
  A pack the bar only passed isn't offered.
- The add-ons ([below](#several-packs-at-once)) stay. The players get the new pack and the add-ons as one list. A
  pack that can't play with the add-ons is refused, and the page shows why.
- Each player in the room who lacks the new pack is asked about it on **JOINING**, as at a join. A player who takes it downloads it there. Until then the host's note counts them as
  getting the pack, and the next game starts without them. They join it once they have it.
- A player who says no, or whose program refuses the pack, leaves the room with the reason on their start screen.
- A pack that stays on the host's machine (one made from a level of the game) can't be chosen while the session waits.
  If one is chosen all the same, the host's page shows why, and the pack goes back to the session's.
- The custom options changed in the pause menu during a game stay for the next one.
- **CUSTOM** opens the CUSTOM page without its **START**. B goes back to **HOSTING**.
- A joiner's **JOINING** page has a **NEXT GAME** panel: the level, the pack, **BALL CONTROLS**, **BALLS**,
  **WORLDS**, **CUSTOM** and each custom option that isn't at its default.
- **START NOW** starts with the latest choices. Only **START NOW** starts a game hosted from the start screen, also
  when the room is full. A player who joins later gets the choices too.
- A player who doesn't answer within 10 seconds loses their place.
- The level editor, singleplayer's tools and a pack's **SOLO** have no **Back to the lobby**.
- A game started from a command prompt has no start screen to go back to. Its host has no **Back to the lobby**, and
  a joiner started that way leaves the game when the host goes back to the lobby.

The number of players is the most the game takes. Players can join a game that has started, while it has a free
place: they come into the level the game started in. If it started in the hub, they come into the hub stage where
the others are, or the hub's newest stage when nobody is in the hub. A player who
leaves frees their place for the next one. The host finds the room code again under Esc, **Online game**,
**Players**.

A host can set **LISTED** to **YES** and type a **TITLE** (the **TITLE** bar shows while **LISTED** is **YES**). Every player with the same version
([below](#everyone-needs-the-same-version)) then sees the game on **JOIN GAME**, below the code, by its title.
Pressing it joins. No code is needed. The game
stays on the list while it has a free place, also after it has started. The panel shows the chosen game's
**PLAYERS** (in, and wanted), **STARTED** (**YES** once its game has started) and its **PING**, in milliseconds: the
time a message takes to the host and back, through the relay. The relay measures the host's part. A **TITLE** takes
up to 32 letters; the bar cuts a long one with `...`. A gray **NO GAMES** shows when nobody has listed a game, and a
gray **OFFLINE** when the relay's list doesn't answer. Without the list, only players with the code
can join. `--public TITLE` does the same from a command prompt.

The start screen keeps the choices on **HOST GAME** for next time, in `options.txt` in g64coopdx's folder
([below](#how-it-works)). `--players N` on the command line sets **PLAYERS** for that run.

### Solo

**SINGLEPLAYER**, **NEW GAME** starts the vanilla game at its file select, with the game's own **NEW GAME** pressed.
The glove is on the first empty file. Pick a file and type your name, and the game starts. **CONTINUE** goes on at
once with the file you played last; its name is on the bar. It's gray until you have played a file. Solo plays as
the console does: no cheats, the game's own glove and ball, and the game's own ball controls. **SINGLEPLAYER**,
**OPTIONS** turns on solo's options ([below](#solos-options)). The Esc menu's **Game**, **Cheats** opens solo's Cheats window
with the same cheats. Each one is off until you turn it on. In an Archipelago run only its lives and health work
([archipelago.md](archipelago.md), "Cheats").

**CHOSIS** is a complete game: every level done, every garib, every crystal in the cave. It's the only file with a
name of more than 3 letters. It's an option, off at first. With **OPTIONS**, **CHOSIS** on, an empty second file
becomes CHOSIS at the file select.

Solo has no title menu. B on the file select takes the glove from the files back to the bars, and B on the bars
takes you back to the start screen. **QUIT GAME** in the game's pause menu goes back to the start screen too.

Solo plays the game's music and sounds, as an online game does. They follow the master, music and effects volumes
under Esc, **Settings**, **Audio**. There's no sound with `--no-sound`.

Solo play keeps its progress. The game saves at the usual times, for example when you leave a level or copy a file.
The save goes to its own file, `eeprom-solo.bin`, in g64coopdx's folder ([below](#how-it-works)). It isn't weemitt's
save, and online games don't touch it. `--save FILE --launcher` uses another file.

- All six files are yours. They're there the next time you start solo.
- With the CHOSIS option on, an empty file 2 becomes CHOSIS, and a CHOSIS file is CHOSIS again at every solo start.
  What you do with CHOSIS isn't kept. Copy it to another file to keep a game that starts from 100%. A file 2 with
  your own game is never changed.
- A damaged save file is read as weemitt reads one: a file whose checksum is wrong comes up empty. A short save
  file is read as far as it goes, and the rest is zeros.
- The first time the game saves in a solo session, the program keeps the file as it was before, as
  `eeprom-solo.bin.bak`. Put that file back in place of `eeprom-solo.bin` to go back to it.

An online game doesn't read or write this file. It starts from an empty save, which lasts as long as the game.
Only Singleplayer's **LEVEL SELECT** and **CHEATS** read it and write to it ([below](#singleplayers-tools)).

### Solo's options

**SINGLEPLAYER**, **OPTIONS** holds solo's own settings in two pages: **GAME** (from **SKIP TITLE** to **MY GLOVE AND
BALL**, **SOLO FREE CAMERA**, **RECORD INPUT**, then the console's rows from **SHORT TAPS** to **CONSOLE PICTURE**) and **CHEATS** (from **PAUSE CHEAT LIST** to **LEVEL SELECT
CHEAT**). The table below has them in the order of `settings.ini`. Each one is off at first, as on the console, and counts from
the next solo start. They're kept in `settings.ini`'s `[solo]` section, under names that start with `solo_`. A
standalone weemitt's settings (its `easy_ball`, its held cheats and the others) don't reach solo, also when g64coopdx's
first `settings.ini` is a copy of weemitt's.

| Bar | What it does |
| --- | --- |
| **EASY BALL** | The stick isn't reversed on the ball, at every difficulty |
| **BALLWORLD** | Every level as the ball alone, with a save of its own (`eeprom-solo-ballworld.bin`) |
| **CAMERA FOLLOW** | How fast the camera follows the glove: 100 (the game's own) to 300, in steps of 25 |
| **CHOSIS** | An empty file 2 becomes CHOSIS |
| **MY GLOVE AND BALL** | The glove and ball models from **SETTINGS**, **PLAYER** |
| **PAUSE CHEAT LIST** | R or Z in the game's pause menu opens the game's cheat list |
| **INFINITE LIVES**, **INFINITE HEALTH** | The game's INFINITE LIVES and INFINITE ENERGY cheats, held on |
| **UNLOCK ALL LEVELS** | The game's OPEN PORTALS and OPEN LEVELS cheats, held on |
| **LEVEL SELECT CHEAT** | The game's LEVEL SELECT cheat, held on |
| **SOLO FREE CAMERA** | The free camera in **LEVEL SELECT**, **CHEATS** and **LOAD PACK**. Off, the d-pad and C-left and C-right reach the game as on the console |
| **RECORD INPUT** | Records solo's input from its start to a `.rec` file |
| **SKIP TITLE** | Solo starts at the file select, without the logos, the fly-through and the title menu |

### Singleplayer's tools

**LEVEL SELECT**, **CHEATS** and **LOAD PACK** play alone, with the online game's rules: a death takes no life, and an
exit has no end screen. There's no network port, no input delay and no **Invite**. Edit mode is off. The free camera
is off, unless **OPTIONS**, **SOLO FREE CAMERA** is on; the pause menu's **SOLO FREE CAMERA** changes that option during these
games. The pause menu's **Exit**, **Leave** and the Esc menu's **Game**, **Leave** go back to the menu. The pause menu stops
these games while it is open ([Your pause menu](#your-pause-menu)).

- **LEVEL SELECT**: pick a file on **SAVE FILE**, then a level. **SAVE FILE** shows each file's levels done, such as
  `12/30`. An empty file is EMPTY, and plays as a new game. With the CHOSIS option on, an empty file 2 is CHOSIS. The game starts in that level with the file's progress. The Esc menu's
  **Game**, **Cheats** opens the Cheats window, with every cheat off.
  Space boss 2 isn't on the list: it's a scene. On CHOSIS, Crystal cave goes on to the ending, as in the game.
- **CHEATS**: the same, with the Esc menu's **Cheats** window open at the start.
- **LOAD PACK**: pick a level pack. It plays alone, in its level, with the Cheats window as in **LEVEL SELECT**. A pack of a script alone has no level of its own:
  its levels open first, with its `start=` level chosen, or else the level of HOST GAME's **LEVEL** bar. The level you
  pick is where it starts. B goes back to **LOAD PACK**. No save file takes part.

What **LEVEL SELECT** and **CHEATS** write back to the file:

- The levels you finish, and the levels where you take every garib, are added to the file's. Any level counts, also
  one the file hadn't reached, and also one you finish with a cheat's help.
- The hub's progress takes the larger of the file's and yours.
- Nothing else changes: not the name, the score, the lives or the sound.
- The file is written after each level you finish, and when you leave.
- The first write keeps the file as it was, as `eeprom-solo.bin.bak`.
- CHOSIS is never written. It's complete already.

## From a command prompt

The same, without the start screen:

```sh
g64coopdx.exe --rom glover.z64 --online-host --players 2
g64coopdx.exe --rom glover.z64 --online-join F3J7WZ
```

On Linux, write `./g64coopdx` in place of `g64coopdx.exe`.

The host's program prints the room code (`Room code: F3J7WZ`). A game hosted this way starts when every player is
in. With
`--start-alone` the host starts at once and the others join the running game. `--start-level N` sets the level the
game starts in, as the **LEVEL** bar does: N is a level's number from 0 to 41, as `g64pack levels` lists them. 0 is
the hub's first stage. The start screen opens unless an
option asks for something else: it opens when the options are only `--rom` and online settings such as `--players`,
`--pack`, `--start-level` or `--name`. `--launcher` opens it in any case. The picture options (`--fullscreen`, `--no-vsync`,
`--max-fps`, `--render-scale`, `--msaa`, `--texture-filter`, `--widescreen`), `--skip-intro` and `--log` count as
such settings too. Any other option, such as a cheat, starts weemitt's own game without the start screen. That game
uses weemitt's save file, `eeprom.bin`, not solo's.

Nobody forwards a port: every player connects out to the relay, which passes the game's packets on inside the room.
The relay runs on the lobby server, the project's own server on the internet. Windows may ask whether to allow the
program on networks. Allow it.

Each program applies your input 1 frame (50 ms) after you press it, and sends it at once: the others then get it
before they need it, and the other gloves move without corrections. The start screen's **INPUT DELAY** (or
`--input-delay N`) changes it, from 0 to 8 frames. A higher value helps when the other gloves still jump to a
corrected place; a lower one makes your own glove answer sooner. Each player chooses their own. It's under
**SETTINGS**, **ONLINE**, and the program keeps it for next time.

Your glove's and ball's colors are under **SETTINGS**, **PLAYER**, **COLORS**: **AUTOMATIC** (the color of your player number),
**CLASSIC** (the game's own), **CROSS-STITCH**, a few plain colors, or **CUSTOM**. CROSS-STITCH makes your glove
Cross-Stitch, the evil glove, in his own colors. With CUSTOM, **GLOVE COLOR** and **BALL COLOR** each step through a
list of colors. A color tints the glove's and the ball's own, so white keeps them as they are.

**GLOVE MODEL** and **BALL MODEL** choose the models of your glove and your ball, each on its own:

| Bar | Models |
| --- | --- |
| GLOVE MODEL | GLOVER (the game's own), CROSS-STITCH, WEEVIL, FISH, BUTTERFLY |
| BALL MODEL | BALL (the game's own), WEEVIL, FISH, BUTTERFLY |

They come from the game's GENERIC bank, which every level has. Nothing more is loaded. A model only changes the
picture: the game itself still has Glover and his ball. The glove's model takes your moves as well as it can: it
walks when you walk, and stands when you stand. When the frog spell turns you into a frog, you're the game's frog.
Your ball keeps the game's look while a cheat has made it an enemy.

A glove and a ball at the right of the start screen show your choice. Every player sees everyone's choice: only the
numbers of your models and colors go over the network, and each program draws the models from its own ROM. The start
screen keeps your choice for next time.

The host is player 1. With **Automatic** colors, player 1's glove keeps the game's colors; player 2's is blue,
player 3's green and player 4's yellow. Player 5's is red, player 6's purple, player 7's orange and player 8's cyan.
Players 9 and 10 are blue, and players 11 to 16 have the colors of players 3 to 8.

Everyone plays with the easy ball controls. The host can set **BALL CONTROLS** to **NORMAL** on **HOST GAME** (or add
`--normal-ball`) for the game's own controls; every player then has them.

The session is in one world at a time. When a player goes through a portal to a world, the hub's portals to the
other worlds are shut for everyone, and the game tells you so when you walk into one. They open again when every
player is back in the hub. The portal to the world the others are in stays open. The host can set **Worlds** to any (or
add `--any-world`) to play without this rule.

A glove takes only its own ball. The host can set **Balls** to shared (or add `--any-ball`). Then balls belong to no
one: your glove takes another player's free ball when it touches it, or catches it in the air as it falls over you,
such as after that player flips it. Then you hold it, throw it, slap it, bounce it, flip it and roll on it as your
own. That player gets the ball you left, where it lies. A glove that holds a ball, or is at it, takes no other: one
ball for each glove. Only the plain ball changes hands, not a power-up's ball. Either way, a ball that is lost kills
the player it first belonged to, whoever has it.

For players far apart, the host can add `--deadline 8` (or more). It gives inputs more time to reach the host: each
step is 50 ms, and the default is 5 (250 ms). A higher value means fewer jumps of the other gloves, but the confirmed
game ([How it works](#how-it-works)) lags further behind.

An address holds at most 4 rooms at the relay at once. A fifth host from the same address gets "your address has 4
open games". A room that the host cancels or leaves closes at once.

If the program says "no answer from the relay", open https://g64coopdx-lobby.fly.dev/v1/info in a browser. A line
such as `"relay":{"port":27065,"rooms":1,"players":2}` shows that the relay runs and how many rooms and players it
holds. The program talks to the relay over UDP, on port 27065. The page opens over the web (TCP), so it can open
while a firewall or a network blocks UDP. Then the game can't reach the relay: allow the program through the
firewall, or try another network.

The window stays open while a game from a command prompt waits for its players. Closing it, or Ctrl+C in the
command prompt, stops the wait.

### Without the relay

Players on one network, or a host who forwards UDP port 27064 on their router, can skip the relay:

```sh
g64coopdx.exe --rom glover.z64 --host 27064 --players 2
g64coopdx.exe --rom glover.z64 --join HOST-ADDRESS:27064
```

`--relay HOST:PORT` uses another relay than the lobby's (`g64coopdx-lobby.fly.dev:27065`); anyone can run the lobby
server (the folder `server/` of the repository).

## A custom level

A level pack is a folder with a custom level that takes the place of one of the game's levels
([discovery/level-pack.md](discovery/level-pack.md)). A pack may take the place of any level: a hub, a boss level, a
bonus level or a scene too. The host starts the program with `--pack FOLDER`. The level shows when you enter the
level it replaces. A pack may also hold a script ([scripts.md](scripts.md)).

On the start screen, **HOST GAME** has a **PACK** bar: Left and Right step through the packs the program finds and
none (`-`). It finds each folder with a `pack.txt` in `packs` next to the program, in `packs` in the folder you
started it in, and the packs it kept from hosts. A pack that doesn't load says why and isn't chosen. The start
screen keeps the choice for next time. HOST GAME has more bars than the screen shows at once
([The menu](#the-menu)).
**MODS** on the first page lists the same packs. The chosen row says **CHOSEN**. A on **NONE** takes the choice away. A on a pack opens its page.

### A pack's page

The page's panel shows what the pack is, where it comes from, its level, **GAME DATA** (**YES** when the pack is made from a
level of your ROM, as a Forge save of a game level is), and the result of its check. Its bars:

| Bar | What it does |
| --- | --- |
| The group's bar, such as **DIFFICULTY** | Only for a pack of a group. Left and right step through the group's packs. When the pack was the choice, the choice goes with it |
| **CHOOSE** | Chooses the pack for **HOST GAME**, and goes back to MODS. It says **CHOSEN** for the chosen pack. On the chosen pack it takes the choice back: no pack is chosen |
| **PLAY** | Plays the pack alone at its level, as **LOAD PACK** does. A pack of a script alone opens its levels first, as on **LOAD PACK** |
| An option, such as **EFFECT TIME** | One bar for each option the pack's script declares ([scripts.md](scripts.md#options)), with its value. Left and right change it, round from one end to the other. The program keeps the values in `mod-options.txt` in its folder. The host's values go to every player at the game's start. During a game, the host changes them in the Esc menu's **Mod options** |
| **EDIT** | Opens the pack in the level editor, as **EDIT PACK** does. Gray for a level the editor doesn't open |
| **CHECK** | Runs the checks a host runs before it offers a pack: the files and models.bin's bank check, the level file's structure, its objects against the level's banks, the retail banks' sprites, and models.bin's rules that need your ROM. The bar then says **OK**, or the name of the check that failed: **FILES**, **SCRIPT**, **LEVEL FILE**, **OBJECTS**, **SPRITES**, **MODELS** or **ROM**. The log says why. After a failed check, **CHOOSE** and **PLAY** are gray (a chosen pack's **CHOOSE** still takes the choice back). The pack's row on MODS shows the result too |
| **DELETE** | Asks **DELETE?**, with **YES** and **NO**. **YES** removes the pack's folder. Deleting the chosen pack sets the choice to **NONE** |

You can delete only your own packs: the downloads and the Forge's saves, in `packs` in g64coopdx's folder. The packs
next to the program, such as Garib Island, can't be deleted: **DELETE** is gray. A pack folder that holds a link or a
folder isn't deleted either.

MODS, LOAD PACK, EDIT PACK and MY LEVELS read the packs again when they open. A new save from the level editor, a new
download, or a folder you copied in shows without a restart.

A pack with options adds **OPTIONS** below **SOLO**: a page with a bar for each option, as on the pack's page in
**MODS**.

To try a pack alone, choose it on **PACK** and press **SOLO** below **START**. The game starts at once in the pack's
level, hosted on your own computer. Nobody else can join it. To edit the pack, use **LEVEL EDITOR**, **EDIT PACK**,
or start the program with `--try-pack FOLDER`.

**PACK** and **LEVEL** are two choices. **START** with a pack starts in the **LEVEL** bar's level. Set **LEVEL** to
the level that the pack replaces, and everyone starts in the pack's level. **SOLO** starts in the pack's level
whatever **LEVEL** says.

The game comes with one pack to try: the folder `packs/garib-island`, in the download and in the repository. It's a
small level of its own in the place of Atlantis 1: a sand island with a row of 11 garibs, three boxes, two checkpoints
and the exit. You land on a wooden raft that hovers over the sand and moves to and fro at the start of the row. A
second raft sits in the sea, and a bell from Carnival stands beside the row. The rafts are the pack's own model. The
bell comes from your own ROM. The game reads its models from banks, which are blocks of the ROM, and the pack names
the bell's banks, not the model. Its script counts each player's garibs on the screen, gives a life to a player who
finds all 11, and says who reaches the exit first. To play it, host with `--pack packs/garib-island`; the game starts
in the hub, and the level is behind Atlantis 1's door: go through the hub's portal to Atlantis, and in its way room
take the door to Atlantis 1. Its source for Glovebox, the level editor, is `level.xml` in the same folder.

A player who joins without the pack can download it from the host:

- On the start screen, the program shows the pack's name and size and asks: **DOWNLOAD AND PLAY** or **LEAVE**.
  Nothing is downloaded before you say yes. If you say no, you leave the game.
- A pack with models also shows the size of its models. Models make a pack larger: they may be up to 4 MB.
- How long a download takes depends on the time a message needs to go to the host and back. The program gets about
  8 KB each time. Over the internet that's often about 100 ms, and then 1 MB takes about 13 seconds. On a home
  network 1 MB takes about 5 seconds. It takes longer when several players download at once.
- The host keeps your place while you download: five minutes for a pack of up to about 1.9 MB. For a larger pack it
  waits longer, up to about 12.5 minutes.
- With options on the command line nobody can be asked. Add `--accept-pack` to download the host's pack. Without
  it, the program ends with a message that names the pack.
- The program checks a downloaded pack before use. The check doesn't catch everything a bad level file can do
  ([discovery/level-file-safety.md](discovery/level-file-safety.md)). Take a pack only from a host you trust.
- The program keeps a downloaded pack in the folder `packs` next to its settings (`%APPDATA%\g64coopdx\Glover\packs`
  on Windows, `~/.local/share/g64coopdx/Glover/packs` on Linux). The next time, it asks and then uses the kept copy.
  Each kept pack has a folder named by its id, such as `packs/109cbc63a4986e863d0b9bde180625c5`. `g64pack check` on
  that folder prints the pack's name. To host a pack you received, use that folder with `--pack`.
- A player who has the folder can still start with `--pack FOLDER`, and nothing is downloaded.
- A player who starts with a pack and joins a host without one plays without it.

### Several packs at once

A host can play a pack and up to 3 add-ons: packs of a script alone, such as Flood. On the start screen, open a mode's
page in **MODS** and press **ADD**. On the command line, add `--add-pack FOLDER` once for each add-on, after
`--pack`. A session plays at most 4 packs, and each pack's script runs on its own ([scripts.md](scripts.md#several-scripts-at-once)).

- The order counts: the pack with a level comes first, then the add-ons in the order they were added. Every player
  runs the scripts in that order.
- A player who joins sees every pack's name and the size of the packs they lack, and answers once. They download
  only what they lack. A pack they kept from an earlier game, or have themselves, is checked again and used.
- Some packs can't play together. A pack with a level can't be an add-on. Two packs can't each start in another
  level, and a Non-stop pack can't be an add-on. The program says why.
- An add-on's options come from its page in **MODS**. During a game, the Esc menu's **Mod options** changes only the
  first pack's.

The host doesn't send a pack in two cases, and a player then needs the folder. The first: the pack's level file
is an unchanged level of the game. That is game data (data from the ROM), which never travels. The second: the
pack's models don't pass the check on the host's ROM. The host's log says which case it was. A pack whose level file
doesn't pass the check of its structure isn't played at all: the program doesn't start with it, from a folder or
from a download. A pack whose level names an object that is in none of the level's banks is never sent: the
host's session stops before it starts. `g64pack check FOLDER --rom ROM` says whether a pack can be downloaded
(`g64pack` is the pack tool, [below](#making-a-pack)). Without `--rom` it can't check the first and the third case,
and it says so.

### Making a pack

The program `g64pack` comes with the game. In the repository, `make packtool` builds it as `build/g64pack`. It makes a
pack from a level you edited in Glovebox. Run it from a command prompt in the game's folder.

On Linux, write `./g64pack` in place of `g64pack` in the commands below.

1. In Glovebox, open the level and edit it.
2. Get the level out of Glovebox, one of two ways:
   - press the `.lev` button, which saves the level as a `.lev` file
   - or build a ROM with your level in it
3. Find the number of the level you edited: `g64pack levels` lists them. Atlantis 1, for example, is 10.
4. Make the pack:

       g64pack make MyLevel --name "My level" --level 10 --lev mylevel.lev
       g64pack make MyLevel --name "My level" --level 10 --rom built.z64

   Add `--script script.lua` for a pack with a script. A pack of a script alone has no level:
   `g64pack make MyMode --name "My mode" --script script.lua`. `--rom` takes a ROM that Glovebox built: `g64pack` refuses
   the retail ROM, whose levels are game data.
5. Host with `--pack MyLevel`. The other players download the pack when they join, or start with the same folder.

`g64pack make` also takes `--author TEXT`, `--version TEXT`, `--description TEXT`, `--type shared|local` and
`--api N`. Each writes its line into `pack.txt` ([discovery/level-pack.md](discovery/level-pack.md) has the rules for
each value). A pack made without them has the same `pack.txt`, and the same id, as before. `g64pack check` prints
the ones a pack has, and says that a host doesn't send a pack of `type=local`.

`g64pack make` and `g64pack check` compile the pack's script as the game does, and end with Lua's message when it
doesn't compile.

`g64pack check MyLevel` reads a pack as the game does and prints its id. Two players have the same pack when their
ids are the same. `g64pack check MyLevel --rom ROM` also checks it against your ROM, as the host does before it sends
a pack. `g64pack check` also prints a line on the level file's structure. A warning there names a part of the file
that the game may read wrongly. The program doesn't start with such a pack, and `g64pack` ends with an error.

To share a pack yourself, send the whole folder: `pack.txt`, `level.lev`, and `script.lua` and `models.bin` when it
has them. `g64pack make` writes `pack.txt`. Don't edit it by hand: the pack's id comes from the files' exact bytes,
and the reader takes only the lines that `g64pack` writes (an editor's Windows line ends, for example, make it fail).
Change a name with `g64pack make`. A folder from someone else is checked as a download is, but the check doesn't
catch everything: take a folder only from someone you trust.

The game also checks a level as it reads it. If a pack's level names something the game doesn't have, the level
can't be played: the game tells you, and sends everyone in it back to the hub.

A pack's level may use models you imported into Glovebox, and objects of another level. The pack holds the
imported models in its `models.bin`. For objects of another level, it names that level's banks, and each player's
game loads them from their own ROM. A pack names at most 4 texture banks and 4 object banks of the game. Glovebox's
**Export level pack** button, in its **Export patch** dialog, writes the pack, with a `models.bin` when the level
needs one. With `--models FILE`, `g64pack make` adds a `models.bin` that Glovebox wrote.

A pack can't yet hold a level that uses what Glovebox's game mod adds: rotation and scale on enemies, platforms,
pick-ups and water, and the extra level slots. Glovebox says when a level needs the mod.

## Game modes

A pack may be a script alone, with no level of its own. It plays in the game's own levels and changes their rules.
MODS shows **ALL LEVELS** as its level. Choose it on **PACK** and host as usual; the joiners download it as they do
any pack. A pack whose modes need a level's garibs and exit sets **LEVEL** to Atlantis 1 when you choose it. You can
change **LEVEL** after. **PLAY** on its page and **LOAD PACK** open the levels under the pack's name, with that level
chosen, or else the level that HOST GAME's **LEVEL** bar names. The pack plays alone from the level you pick. **EDIT**
is gray:
there is no level to edit.

In a game with a pack's script, the players stay together. When one player takes an exit, or is sent to a level, every
other player goes there too. A player who joins later joins the others where they are.

Two such packs come with the game, in `packs/flood` and `packs/clones`. Both start in Atlantis 1. The first-person
view is a custom option now (see "Custom options" below).

### Flood

Water or lava rises through the level from below. A glove under it dies. Race to the exit.

- The flood starts 150 below the level's start. It waits 10 seconds, then rises to just below the exit.
- How fast it rises depends on the level: from about 2 minutes (Carnival 1) to almost 3 minutes (Fear 3, Space 3).
- The screen shows **Rises in** and the seconds of the head start, then how far below your glove the flood is, such
  as **4 m below**. A meter on the screen is 20 of the game's units.
- A glove dies when the flood is 8 units above its feet: you see the water or lava at the glove first. The glove goes
  back to its checkpoint, and the flood keeps rising while it dies. Once the glove is back, the flood drops to 150
  below that checkpoint. Each death at the same checkpoint drops it another 150. So you can always get going again.
- A player who comes into the level later drops the flood to 150 below where they start.
- All the players in a level share one flood. One player's death drops it for everyone.
- The levels with a flood climb from the start up to the exit: Atlantis 1 and 2, Carnival 1 and Pirates 2 have
  water; Prehistoric 3, Fear 2, Fear 3 and Space 3 have lava. The other levels play as usual.

### Clones

Dark copies of your glove follow your path, one after the other. A clone that touches you kills you. Take every
purple garib: the clones go away, and the level's exit opens.

- Each player has three clones. They follow your path 4, 7 and 10 seconds behind you. Keep moving.
- Your clones start once you have moved a few steps from where you came into play: the level's start or your
  checkpoint.
- Your clones touch only you. Other players' clones pass through you.
- The text on the screen shows how far your nearest clone is, such as **Clone 3 m**, on its own row under your
  **Lives**. A meter on the screen is 20 of the game's units. It shows four times a second when the clone is nearer than 10 m.
- After a death your clones go away. They start again once you are back and move on.
- Some of the level's own garibs turn purple: up to 6, never more than a quarter of the level's garibs. The game picks
  them at random when the level starts, the same for everyone.
- Anyone can take a purple garib. When all are taken, every player's clones go away and the exit opens.
- The exit stays shut until then.
- You have 3 lives in each level. Every death takes one. With none left you start the level again from its start,
  with 3 lives. The purple garibs that were taken stay taken.
- The text on the screen shows **Purple garibs** taken and your **Lives**.
- The worlds' three levels have clones: Atlantis, Carnival, Pirates, Prehistoric, Fear and Space. Hubs, bosses and
  bonus levels play as usual.

## Custom options

SINGLEPLAYER's **CUSTOM** and HOST GAME's **CUSTOM** (its last bar) set custom options: gravity, the glove's and the
ball's speeds, the balls, damage, the view and more. **ADVANCED** shows more of them. **DEFAULTS** sets every option
back. With every option at its default the game plays as without them. docs/guide/Custom.md lists every option, its
range and its default. The start screen keeps them in `custom.txt` in the program's folder for settings.

- SINGLEPLAYER's **PLAY** goes to the save files and the levels, and plays the level picked alone with the options.
  With **NON-STOP** on (in the release with mods), it starts Non-stop.
- HOST GAME's **START**, and **START** on the CUSTOM page, host a game with the options. While the session waits,
  **HOSTING**'s **CUSTOM** sets them for the next game ([above](#the-next-games-setup)).
- The host changes them during a game: the pause menu's **Custom**, or Esc, **Online game**, **Custom** (sliders).
  **ADVANCED** shows the rest. A joiner sees the values and can't change them.
- The host's options travel in the session's start message, after the players. Each machine clamps every value to
  its option's range. A joiner and a late joiner take the host's. A client can't change them.
- A change during a game travels as a session event (0x09) in a confirmed frame. Every machine applies it at that
  frame, and clamps each value again. It takes effect from that frame on: every option is read each frame. A cheat
  of the options (**BIG BALL**, **FISH EYE**, **MAD GARIBS**), a **SPELL** and the **POWER BALL** end when they go
  off. The values are in the move message, so a late joiner and a player who moves to another level take the
  current ones. Back to the lobby keeps them for the next game.
- They are game state: the game's hash covers them. Two machines with the same options give the same hashes.
- They work with a pack's script. The script's gravity and speeds multiply with the options'. Where the script sets a
  view, controls or the enemies' speed, the script's choice wins.

The packs First Person, First Person (Steady), One Hit and Best Friends are options now: **FIRST PERSON**,
**DAMAGE** set to **ONE HIT**, and **KEEP BALL** with **BALL TIME**.

A mod may read where each player looks (`game.look`, docs/scripts.md). Your game then sends the direction of your
first-person view with your controller's input, 4 bytes a frame. Each turn of a view is a new input: the other
machines guess it wrong and run those frames again, as they do for a stick that moves. Without such a mod, nothing
is sent.

### FIRST PERSON: SPINNING

You see the level through your glove's eyes. The view tips and rolls with the glove: a cartwheel turns it head over
heels. The controls are those of a first-person shooter. The view is wider than the game's (70 degrees, where the game
has 45).

- Your own glove doesn't show in your view. The others see it as usual.
- The stick walks the way it points, from where you look:
  - Up walks forward. Down walks back.
  - Left and right walk to the side (a strafe). The view doesn't turn.
- The d-pad works as the stick does.
- C-left and C-right turn you. A held turn starts slow and speeds up. On a modern controller, the right stick gives
  them.
- The mouse turns you left and right.
- When your glove stops, it turns to face where you look, with a small step.
- C-up shows the game's own camera. So do the game's scenes, the pause menu and the moments when a level shows you
  something.
- **FREE CAMERA** doesn't count while the option is on.
- On the ball you see from the ball's middle.

### FIRST PERSON: STEADY

You see the level from your glove's eyes. The view stays level.

- Cartwheels, L-mashing, bounces and knock backs don't turn the view.
- The controls and the view's width are those of **SPINNING**. Your glove doesn't turn to where you look when it
  stops.
- The mouse also tilts the view up and down. **INVERT Y** swaps up and down.
- On a ball walk that goes against the stick, the stick is turned round for you: the ball goes the way the stick points.

### DAMAGE: ONE HIT

Any damage sends your glove back to the level's start.

- A hurt that you live through sends you to the start, with full health.
- A death sends you to the start too: the checkpoints don't work.
- The screen shows your **Hits**.

### KEEP BALL

Your glove can't let go of its ball, and can't leave it behind.

- Z's release, B's throw and A's whack do nothing.
- The game can still take your ball away: an enemy, deep water, a jump off the ball.
- Without your ball for **BALL TIME** (3 seconds by default), you lose a life and your glove dies. You come back at
  your checkpoint.
- The screen counts down **No ball** while you're without it.
- The seconds left also float over your ball, for every player to see.
- When you come into a level, you have 5 more seconds to take your ball. After a death you have 2 more.
- Online a death takes no life. **BALL TIME** takes one each time.

### MIRROR WORLD

The picture is flipped left to right, the sky too. The stick's left and right, the d-pad's and the C buttons' change
places with it. In VR the picture isn't flipped, but the controls are.

## Extra game modes

More game modes come in the release with mods, in `packs-extra/`. Each is a pack of a script alone, as the game
modes above are. Host one as you would any pack. They play in every level, except Basketball and Basketball Sim. Hunter 1 to 6,
Horror, Garib Race, Lava Waves, Hot Floor and Shrinking World start in Atlantis 1. Basketball and Basketball Sim start
in Space boss 1, and play only there.

In Hide and Seek, Prop Hunt, Tag, Hot Potato, Garib Race, Shrinking World, Basketball and Basketball Sim the boss arenas of Atlantis, Carnival,
Pirates, Prehistoric, Fortress and Space boss 1 have no boss and no opening scene. Leave them with the level select.

### Tethered

You and the others are tied together in a chain. Stay close.

- Each player is tied to the next, in the order of the player list. A line shows each tie. It turns red while it
  pulls.
- A tie is 400 long. A glove that goes farther is pulled back toward the glove it's tied to. The other glove is
  pulled too.
- A glove that falls pulls the others after it.
- A tie longer than 1600 pulls nothing until you come back closer. That happens after a death: you come back at your
  own checkpoint.
- A glove that dies or comes back isn't pulled, and doesn't pull.
- Alone in a level, nothing is tied. The screen shows **Tethered: 1 player**.

### Hot Potato

One player's ball is the potato. It glows red, and a timer runs. Don't have it when the timer runs out.

- The timer is a random time from 20 to 40 seconds. The screen shows who has the potato and the seconds left.
- The seconds left also float over the potato.
- Touch another player's glove with your glove or with the potato to pass it on. Your glove touching their ball
  counts too.
- The potato can't go straight back to the player who passed it: they are safe for 2 seconds.
- With two or more players, the player who has the potato when the timer runs out is out. They play on in the
  level, but the potato never goes to them. The screen shows **Out**.
- The last player in wins. The screen shows **Winner**. 10 seconds later a new round starts with everyone.
- Alone, you lose a life and your glove dies when the timer runs out.
- After each loss a new timer starts, with the potato on a random player who is still in.

### Garib Race

Take more garibs than the others in 3 minutes.

- The race starts when the level starts. The screen shows the time left and each player's count, the most first.
- Every garib you take adds 1 to your count. The count is the race's own: the game's garib counter counts as usual.
- Touch another player to steal one of their garibs. The faster glove steals from the slower one.
- A player who was stolen from is safe from steals for 3 seconds.
- The level's exits stay shut during the race.
- When the time is up, the player with the most garibs wins. Players with the same count share the win.
- A level without garibs has no race.

### Hide and Seek

One player seeks, the others hide. Touch a hider to find them.

- The first seeker comes from the session. Each new round, the next player by number seeks.
- A round starts with 45 seconds of hiding. The seeker's screen is black, and the seeker can't move.
- Then the seeker has 4 minutes to look.
- A found hider seeks too. A script option (`MODE = "classic"`) makes a found hider watch the seeker who found them
  instead.
- During a round no one sees the name tags, or the other players' levels in the player list.
- The board shows the seekers, then each find with its time.
- The round ends when everyone is found, or when the time runs out. 8 seconds later the next round starts.
- A player who comes in during a round hides.

### Prop Hunt

Hide and Seek, but each hider looks like an object of the level: a garib, a platform, a piece of scenery or a basic prop.

- Each hider starts as an object picked at random.
- As an object you are a ghost. Nothing hurts or kills you: no enemy, hazard, water, fall or pit. Enemies and bullets
  don't aim at you. Enemies, garibs, pick-ups, exits and other players' balls pass through you. You have no shadow,
  your glove makes no sound, and your power-ups end. Your ball is out of the game. An enemy that holds your glove or
  your ball lets go, and the look-around mode ends.
- You walk with the stick or the D-pad. Walls stop you. You go up and down steps and slopes. You never fall: the edge
  of a pit stops you, and over a deeper drop you sink slowly to the ground. In water you sink and walk on the bottom,
  as a glove does. A seeker can reach you there.
- A raises your object and B lowers it. It rises up to 95 units above your glove, about one and a half of the glove's
  double jumps, and stops under a ceiling.
- While you hold Z, the stick and the C buttons turn your object.
- R picks the next object.
- L sets you in place: you can't move until you press L again. You can still call out.
- C-up calls out with Glover's voice. Seekers near your object hear it. You can call once every 2 seconds.
- The controls show in the lower right corner of your picture. They name the keys or the buttons of what you last
  pressed: the keyboard's keys, a controller's buttons (such as **LT** or **RB**), or the N64 controller's buttons.
- While your object is up, your camera rises with it. Only your picture changes.
- As an object you can't jump, slap, crawl or cartwheel. C-down, C-left and C-right still move the camera.
- The seeker finds you by touching your object. The touch reaches a little higher than a glove's: a seeker's double
  jump reaches an object at its top height.
- A found hider looks like a glove again, and plays again on the ground under them. Over a pit or water they come
  back on the last dry ground they stood on. Their ball comes back beside the glove. The same happens when a round
  ends.
- A hider is safe from the level's start. Until the glove is out of the start gate it still looks like a glove, but
  nothing hurts or kills it. It becomes a ghost then.
- As an object you work no puzzle and no camera zone: no switch, pad, zone or trigger of the level notices you. Only
  your camera's own view changes.
- The objects are the level's garib, its platforms that are about a glove's size or a little bigger, and 5 basic props
  that every level has: a sign post, a star pad, a target pad, a round pad and a small striped box. There are up to 24
  in all.

### Tag

One player is "it". Touch another player to pass it on.

- The first player to be it comes from the session. Each new round starts with the next player by number.
- The player who passed it is safe for 2 seconds: it can't come straight back.
- A round lasts 3 minutes. The board shows each player's time as it, longest first. **IT** marks who is it now.
- The ball of the player who is it pulses red, with **IT** over it. Everyone sees it.
- The player who was it longest loses. The board marks them with an X. 8 seconds later the next round starts.
- If the player who is it leaves, the next player by number is it.

### Lava Waves

The floor is lava. A sea of lava rises and falls in waves, and climbs through the level. A glove under it dies. Get
high before each crest, and race to the exit.

- A wave takes 15 seconds from crest to crest. The lava goes 90 up and 90 down.
- The lava starts well below the level's start. After 10 seconds it starts to climb. Its crests stop just below the
  exit.
- The screen shows **Rises in** and the seconds of the head start, then how far below your glove the lava is, such
  as **4 m below**. A meter on the screen is 20 of the game's units.
- A glove dies when the lava is 8 units above its feet: you see the lava at the glove first. The glove goes back to
  its checkpoint, and the waves go on while it dies. Once the glove is back, the lava drops: its crests stay 60 below
  that checkpoint. Each death at the same checkpoint drops it another 60.
- All the players in a level share the lava.
- The levels with lava are those of **Flood**: Atlantis 1 and 2, Carnival 1, Pirates 2, Prehistoric 3, Fear 2,
  Fear 3 and Space 3. The other levels play as usual.

### Hot Floor

The floor is lava. Ground you stand on for 2 seconds hurts your glove. Keep moving.

- Your glove may move a little and still stand on the same ground. Move further, or jump.
- **Hot!** shows 1 second before the ground hurts.
- After a hurt, 2 more seconds on the same ground hurt again.
- In the air nothing hurts.
- When your glove is back from a death, the ground doesn't count for 3 seconds.
- The worlds' three levels have a hot floor. Hubs, bosses and bonus levels play as usual.

### Shrinking World

The level gets smaller every minute. The last player standing wins. Alone, survive as long as you can.

- Each minute the level starts again, a tenth smaller, from 100% down to 30%. Everyone goes back to its start.
- The level can't shrink while you play in it: it shrinks only when it starts again.
- Every level that has players starts again, not only yours.
- With two or more players, each has 3 lives for the whole match. With none left you are **Out**.
- When one player is left, that player wins. **Player 2 wins** names them as the player list does. Then a new match
  starts at 100%.
- Alone, one death ends the run. Your time and your best time of the session show. Then a new run starts at 100%.
- The text on the screen shows the **Size** in percent, the time until it **Shrinks**, and your **Lives** or your **Time**.
- The worlds' three levels shrink. Hubs and bonus levels play as usual. The boss arenas have no boss.

### Chaos

Every 30 seconds a new random effect changes the game. Its name shows on the screen while it lasts. There are 106
effects. The player guide (guide/Extra-game-modes.md, "Chaos") has a line for each.

- The first effect starts after 10 seconds. Each lasts the effect time, until the next one.
- The host sets the effect time with the option **EFFECT TIME**: 5 to 120 seconds, 30 unless set.
- Some effects last less: **First Person** and **Glove Cam** 15 seconds, the hardest effects on the controls and the
  view 10 seconds (**Input Lag**, **Ghost Buttons**, **Stutter**, **Red Light**, **Lights Out**). No effect lasts
  longer than the effect time. With an effect time of 5 seconds, every effect lasts 5 seconds.
- An effect that happens at once, such as **Launch** or **Full Heal**, happens at the start and again every 10
  seconds while it lasts. Its name shows for 3 seconds each time.
- The effects are of these kinds: gravity and moves, pushes, jumps to another place, the controls, the view, how
  gloves, balls and enemies are drawn, enemies, health, the game's spells and cheats, the balls, and the level.
- The view's effects (**Mirror World** to **Lights Out**) are drawn on each machine in its own player's view. The
  drawing's effects (**Tiny Gloves** to **Wobbly Gloves**) change only how things look. Neither changes the game.
- **Frog Spell** doesn't come in a boss level. **Swap Places** and **Huddle** don't come to a player alone.
- The same effect never comes twice in a row.
- The effects come from the session's seed. Everyone gets the same; another session gets others.
- Everything an effect changes goes back at its end, when the level ends and when the script stops.
- Chaos plays in every level.
- A small or a large level isn't an effect. The level's size can't change while you play in it. No effect locks the
  exits.

### Hunter

A dark glove with red eyes hunts you. Its touch catches you. Stay alive, or take every garib.

- The hunter comes out when every player is in the level. It comes out far from all of you: at the garib or the exit
  that is farthest from the nearest glove.
- It stands still for 5 seconds. The screen counts them down: **Runs in 5**, **4** and so on.
- Then it chases the nearest player who is still in play.
- A caught player is out. Your glove turns gray and stands still until the round ends. Alone, a catch ends the
  round.
- The round ends when everyone is caught. Everyone stays caught for 2 seconds, with the hunter where it caught them.
  Then everyone starts the level again, and the hunter comes out again.
- Take every garib of the level: the hunter goes away, and the exit opens. The exit stays shut until then.
- The text on the screen shows how long you have lived since the hunter started to run, how far the hunter is from
  your glove, such as **12 m**, and the time you were caught. A meter on the screen is 20 of the game's units. The
  distance shows once a second, and four times a second when the hunter is nearer than 25 m.
- The worlds' three levels have a hunter: Atlantis, Carnival, Pirates, Prehistoric, Fear and Space.

The six packs are six difficulties:

| Pack | The hunter |
| --- | --- |
| `Hunter 1` | Follows your path, at least 5 seconds behind you. It is slower than your glove |
| `Hunter 2` | Follows your path, at least 3 seconds behind you, as fast as your glove |
| `Hunter 3` | When it sees you, it cuts the corner and comes straight at you. Otherwise it follows your path, 1 second behind |
| `Hunter 4` | As Hunter 3, and faster than your glove on open ground. It jumps gaps |
| `Hunter 5` | As Hunter 4, and it runs to where you will be |
| `Hunter 6` | Flies straight at you, through walls and floors. It is slow, and it never stops |

- A hunter that falls or gets stuck comes back on your path, behind you, but never nearer to you than it was. If
  your path has no such place, it comes through the walls toward you, at its own speed.

### Horror

You see the game from your glove's eyes, as with **FIRST PERSON** on **STEADY**. Black fog hides all but what is near. The
hunter of **Hunter 5** comes for you. Its eyes glow in the dark.

- The rules are those of **Hunter**. The screen doesn't show how far the hunter is.

### Basketball

Two teams, **RED** and **BLUE**, play basketball on a court in Space boss 1's arena, without its boss. Bots fill the
places that no player takes.

- Each team has 3 places, or the number the host sets with **TEAM SIZE**, 1 to 5. You join the team with fewer
  players, **RED** on a tie. If a team is full of bots, you take a bot's place. When you leave, a bot takes yours.
- More players than places still all play. A team then has no bots. Bots fill the other team up to the same number,
  at most 4 bots, or 5 with **TEAM SIZE** 5.
- With **TEAM SIZE** 5 the teams play five on five. Each team's places, its players by number and then its bots, are
  the point guard, the shooting guard, the small forward, the power forward and the center. Off the ball a bot goes to
  its place's spot: the guards to the wings, the forwards to the corners, the center to the post. In **Basketball**
  the forwards and the center also cut to the rim. Each bot first guards the opponent in its own place. The camera
  stands a little farther back.
- **RED** attacks the hoop on the right, **BLUE** the hoop on the left. Each key and the edge of each board are painted
  in the color of the team that attacks it.
- Everyone sees the court from the same camera, from the side and a little above, with both sidelines in view. It
  follows the ball, a little ahead of the team that has it. After a game it moves to the middle of the court.
  **FREE CAMERA** doesn't count while the match runs.
- Your glove has your team's color. A triangle over each player's glove shows the team. Yours is bigger, edged in
  white, and drawn over everything. It rises higher while you hold the ball. A ring on the floor marks who holds the
  ball. A player whose glove is off the screen sees its mark at the screen's edge, on that machine only.
- The game's hearts and counters are hidden while the match runs.
- At a tip-off everyone stands on their spot until the ball goes up, after 1.5 seconds. In the level's first game it goes
  up after almost 4 seconds, once the level's start is over.
- A game lasts 3 minutes. The clock runs only while the ball is in play. A shot on its way when the clock reaches 0
  still counts if it goes in. A tie at the end gives 30 seconds of overtime, again until one team leads.
- A basket is 2 points, a dunk 2, a shot from beyond the arc 3. After a basket the other team gets the ball under the
  hoop it defends.
- The shot clock is 16 seconds. A shot that hits the rim or the board starts it again. A pass off the board doesn't.
  When it runs out, the other team gets the ball.
- There are no fouls, no out of bounds and no traveling. Walls keep the ball on the court.
- A loose ball that no one takes for 6 seconds goes to the nearest glove of the team that didn't touch it last.
- After the game's end the winner shows for 10 seconds. The ball stops, the power-ups go away and every
  power-up's effect ends. The winners jump, and the bots walk to their spots for the next tip-off. Then a new game
  starts.
- A player who touches nothing for 2 seconds is away. Inbounds and the bots' passes go to someone else. An away player
  who holds the ball passes it after 1.5 seconds.
- A player who holds the ball and presses no button passes it to the most open teammate after 7 seconds. A player who
  pressed no button for 15 seconds passes it after 1 second.
- Nobody stands behind a board.
- Basketball plays only in Space boss 1. In any other level the game plays as usual.

The controls:

| Button | With the ball | Without the ball |
| --- | --- | --- |
| Stick or D-pad | Run | Run |
| A | Pass. Point the stick at a teammate, or leave it in the middle for the most open one | Steal, when an opponent holds the ball. Call for a pass, when a teammate holds it |
| B | Hold to shoot, and let go. Near the rim, while you run at it: a dunk | Jump, to block a shot or take a rebound. Press again in the air for a double jump |
| Z | Turbo: run faster while the bar lasts. It fills again when you let go | The same |
| R | Hold to protect the ball: you run at 0.8 times your speed, and steals and shoves take the ball half as often | Nothing |
| C-Down | Nothing | Switch to the bot of your team nearest the ball |
| C-Up | Pass to the teammate nearest the hoop you attack | Switch to the bot of your team nearest the hoop at the ball's end of the court |
| C-Right | Nothing | Shove the nearest opponent. A shoved player may drop the ball |
| L | Hold to see the legend | The same |

- C-Left does nothing. Start opens the pause menu as usual.
- The game gets only the stick and a jump from the mode: B without the ball, and the jump of a shot. A doesn't jump.
- On the court a player's glove runs 1.3 times as fast as in the levels, and the bots keep up with it. Turbo
  multiplies that by 1.4, or by 1.25 with the ball.
- A switch to a bot: your glove takes the bot's place, and the bot takes yours. The ball, the man each one guards, the
  turbo bar and any place in a play stay with the place. Your power-ups stay with you. The two places change at once,
  in the frame of the press, on every machine.
- You switch only to a bot of your own team, never to another player. A switch happens only when the bot is nearer
  than you, when neither glove is in the air, in a dunk, in a shot or shoved, and while the ball is in play or dead
  after a basket. A team with several players: each one switches among the team's bots.
- On offense, C-Down takes you to the bot with the ball: you take the ball. A shot or a dunk on its way when you
  switch still counts as yours.
- With a mouse during the match, the left button is A and the right button is B. Moving the mouse turns no camera,
  and the wheel does nothing: the C buttons belong to the match.
- Holding B jumps and fills a meter beside your glove. A white band on the meter marks the best release: from about
  0.3 to 0.45 seconds. The meter is green there. Let go in the band and it flashes white; anywhere else it flashes
  gray. Too early or too late is worse. After 0.8 seconds the shot goes by itself.
- Your shot's chance falls with distance and with an opponent close to you. A jump shot helps a little. A release in
  the white band helps more, and an opponent close to you then matters less. An open jump shot from beyond the arc with
  the best release goes in about half the time.
- A defender who reaches the ball early in a shot may block it: 7 times in 10, less with easy bots, more with hard ones.
- A defender near the rim may block a dunk: 1 time in 4 before the dunker hangs on the rim, and again at the dunk's end
  for a defender who jumped at the rim. Each defender has one try in a dunk.
- Whoever holds the ball runs a little slower, and turbo helps less with the ball.
- Your steal reaches a little farther than a bot's, and works about half the time.
- A pass can be caught by an opponent on its way.
- A player's steal can't happen in the first 0.4 seconds after the ball changes hands, a bot's in the first 0.75
  seconds.
- A shoved player who drops the ball can't take it back for 0.6 seconds.
- A dunk hangs on the rim for 0.4 seconds before the ball goes down.
- Turbo shows as a bar under your triangle. When it runs out, it works again once the bar is a quarter full. It fills
  in 5 seconds.
- Make 3 baskets in a row: you are **ON FIRE** for 15 seconds, as with the power-up **HOT**.

Power-ups float over the court as spinning gems, each on a ring in its color, at most two at a time, every 9 to 14
seconds. A gem appears in the camera's view, and goes away after 12 seconds. The bots go for a gem only after it has been out for 3 seconds. Run into one
to take it. Its effect lasts 10 seconds. A ring in its color pulses on the floor under your glove, and a small gem
floats beside your triangle.

| Power-up | Color | What it does |
| --- | --- | --- |
| **HOT** | Red-orange. Its ring under a glove pulses orange and white | Your shots go in more often. You dunk from farther out, and your dunks always go in |
| **SPEED** | Yellow | You run faster, and turbo is free |
| **BIG** | Green | Your glove is bigger. It reaches farther to steal, block, catch and take the ball. Your dunks always go in |
| **MAGNET** | Purple | Every steal in reach works. You take the other team's passes and loose balls from farther away |
| **FREEZE** | Cyan | The other team moves slower for 5 seconds. Their gloves flash white |

The court stands in an arena. Each machine draws the arena and the scorebug and plays the crowd's sound for itself. They don't change the game:
machines with another scorebug stay in step.

- The level's own floor and walls are hidden while the match runs. An apron in the teams' colors lies around the court.
- Stands with 6 rows run along the far side, with aisles, and an end stand stands behind each baseline. They have
  nearly 800 seats. **RED**'s fans sit on the left half, **BLUE**'s on the right. Some seats are empty.
- The fans are little Glovers: white gloves upside down, with eyes, two fingers for legs and the cuff on top. Most
  cuffs are in their team's color, the others gray, black, yellow, green or purple. About 3 fans in 20 are bouncing
  balls (red and yellow, pale blue, purple or steel gray) and 1 in 10 is a frog. The benches' players are Glovers in
  their team's color.
- After a basket the scoring team's fans stand up and raise their arms for 4.5 seconds. Half of them jump and sway.
  The balls bounce and the frogs hop. A three, a dunk or **ON FIRE** gives a bigger cheer, for 6.5 seconds. A block
  or a steal gives a short one. At overtime both sides cheer. At the game's end only the winners' fans cheer. In calm
  play the fans start a wave now and then.
- Billboards of made-up sponsors run along the top of the stands. LED boards along the far sideline and the
  baselines scroll the sponsors' names. After a play they show **SCORE!**, **THREE!**, **SLAM DUNK!**, **ON FIRE!**,
  **DEFENSE!** or **OVERTIME!**, and **FINAL** at the game's end.
- A scorer's table at the far sideline shows the score, and the play's word while the LED boards show it. Each team
  has a bench with 3 players.

The scorebug shows the score, the clock, the shot clock, the period and who has the ball. Choose its style in your
pause menu: **Settings**, **Player**, **SCOREBUG**. The program keeps your choice in `options.txt`.

| Style | Where |
| --- | --- |
| **Corner** (the default) | A box in the top left corner. The ball's arrow and the power-up marks are in it |
| **Bar** | A thin bar just above the foot of the picture, with a team at each end and the clocks in the middle |
| **Arcade** | Big gold scores in the top corners and the clock in the middle at the top |
| **Retro** | A small gray box in the top left corner |
| **Off** | The board at the top on a dark plate, as before |

- The shot clock turns red under 5 seconds. It is hidden when the game clock has less time left.
- A team that scores lights up and fades back to its color, its score grows a little for a moment, and a **+2** or
  **+3** shows beside it.
- At the game's end the winner's color is brighter and the loser's darker.
- Each play shows for 4 seconds with the player's name, such as `PLAYER 2  THREE`. A bot's play shows its team's
  name. **SHOT CLOCK**, **OVERTIME**, **TIP-OFF** and the winner, such as **RED WINS**, show too.
- In a picture wider than 4:3 the scorebug keeps to the left edge and the buttons' list to the right edge. Over
  **Bar** the list moves up.

The crowd has its own sound, made by the program: a murmur, cheers and clapping after a play, an "ooh" after a block
or a steal, and a horn when the shot clock runs out, at overtime and at the game's end. A cheer is louder on the
scoring team's side: **RED**'s on the left, **BLUE**'s on the right. The sound follows **Effects volume** and **Master
volume** under your pause menu's **Settings**, **Audio**, and the game's own sound settings.

The board at the top in the middle, on a dark plate, shows the score, the game clock and the shot clock. Its second line shows the
latest event for 2 seconds, such as **RED SCORES 2**, **THREE**, **DUNK**, **STEAL**, **BLOCK** or the power-up taken,
and the winner at the game's end. The legend in the lower right corner shows the buttons for 10 seconds after you join, at each tip-off, and while you hold L. In Basketball Sim it shows in the breaks between periods too. It names the keys or the buttons of what you last pressed, as in **Prop Hunt**.

The host sets the options on the pack's page in MODS, or during a game in the Esc menu's **Mod options**:

| Option | What it sets |
| --- | --- |
| **GAME LENGTH** | Minutes a game lasts, 1 to 10 (3) |
| **TEAM SIZE** | Places on each team, 1 to 5 (3) |
| **BOTS** | How well the bots play: 1 easy, 2 normal, 3 hard (2) |
| **POWER-UPS** | 1 on, 0 off (1) |

A change applies during a tip-off, or else at the next game.

### Basketball Sim

The match of **Basketball** in its sim style. It plays more like a real basketball game, and its gloves have longer
arms and legs. The pack is `packs-extra/basketball-sim`. What **Basketball** says above holds, except for the points
below.

- A game has 4 quarters. A break of 3 seconds follows the first and the third, and a break of 6 seconds is the
  halftime. A tie after the fourth quarter gives an overtime of 1 minute, again until one team leads.
- The clock runs only while the ball is in play. It stops on a dead ball and runs again once an inbound pass is caught.
- The shot clock is 20 seconds. The scorebug and the board show it. When it runs out, the other team inbounds.
- There are no power-ups, no hot streaks and no shoves. The shot meter isn't drawn. A player's glove jumps as **B** goes
  down for a shot. The jump's top comes about 6 frames later. A glove flashes white after a release at the top of its jump (**B** held 6 to 9 frames).
- Shots go in less often than in **Basketball**. The chance falls with the distance, with a defender close by and with a
  shot on the run. A release at the top of the jump raises it. A miss bounces farther from a longer shot. Off the rim
  or the board a miss keeps about two thirds of its speed along the floor.
- The gloves' legs are drawn 2.7 times as long and their arms 2.9 times as long. The arms reach two fifths farther:
  steals, blocks, catches and rebounds. Drawing is the same on every machine's view, and the game's state is the same
  everywhere. A glove in a chosen model keeps its own shape, but its reach is longer too.
- The hoops stand 14 higher than in **Basketball**: the rim is at 70, not 56. The gloves stand taller by about as
  much. The ball is held, passed, caught, picked up and rebounded higher too, and blocks and dunks reach higher.
- A steal succeeds less often than in **Basketball**, and never from behind the ball handler. A try from behind can
  still be a reach-in.
- A pass to a player goes to where the player stands. A pass to a bot leads it.
- **R** without the ball puts your hands up. You move slower, and you block passes and bother shots more. **R**
  with the ball protects it, as in **Basketball**.
- **C-Right** without the ball, within a steal's reach of the other team's ball handler, is a foul on purpose (with
  **FOULS** on). It counts as a reach-in: an inbound, or 2 free throws in the bonus.
- A glove runs 1.12 times as fast as in the levels, and sprint multiplies that by 1.2, or by 1.12 with the ball.
- A long pass or a pass across the key can be caught or tipped by a defender in its way.
- After a basket the other team inbounds from under the hoop. A ball that goes out of bounds goes to the other team,
  from the spot where it left the court. A quarter starts with an inbound at midcourt.
- The inbounder can't move or jump. **A** passes. A bot passes after 1 to 2 seconds, a player after 5 seconds, an away
  player after 2 seconds. Defenders keep away from the inbounder.

Fouls (off with **FOULS** 0):

- A defender right in front of a jump shooter, closing in or in the air, can foul him. A missed shot gives 2 free
  throws, or 3 for a three. A made shot counts, with 1 free throw more. The game clock stops at the foul, and the
  fouled shot can't be blocked.
- A basket, a last free throw made or a ball out of bounds at 0:00 ends the period after the dead ball. No inbound
  follows.
- A failed steal can be a reach-in. The other team inbounds. From a team's fourth foul in a quarter the other team is
  in the bonus: a reach-in then gives 2 free throws.
- A failed block of a dunk can be a foul: 2 free throws, or 1 when the dunk goes in.
- Team fouls start again at 0 each quarter.

The bots in the sim:

- On offense each bot has a spot for the possession: the ball handler takes the top, the others a wing, a corner or
  the post. Off the ball they move between their spot and the one next to it.
- When the handler first comes within 200 of the rim, the bots start a play: a pick and roll (40 in 100), a give and
  go (30), a post up (20) or an isolation (10). Easy bots run an isolation half of the time. A play needs a bot
  teammate.
- In five on five the spots go by place: the handler takes the top, the guards the wings, the forwards the corners and
  the center the post. The spot of the handler's own place stays empty. A pick and roll and a post up take the power
  forward or the center when one is a bot, a give and go a guard or the small forward. In an isolation the others go
  to the far corner, the far wing, the near corner and the far post.
- A bot shoots when its chance from where it stands passes a bar for its difficulty. A three needs three quarters of
  the bar. Under 8 seconds on the shot clock the bar is lower, and under 4 seconds it shoots.
- On defense each bot guards one man, between him and the rim: 18 from a handler near the rim, 26 farther out, and 30
  from a man without the ball, pulled toward the lane. The men change only with the ball's team and at a dead ball.
- A bot helps on a handler near the rim who got past his defender, and the beaten defender takes the helper's man.
  On a screen that holds a defender, the two defenders switch men.
- On a shot the defenders box out. When the ball comes down, two of them go for it. One of the shooter's teammates
  goes for it too: at once if he is within 150 of the ball's landing place, or else when it comes down. The shooter
  and the others get back. A bot that boxes out keeps its ground against other bots.
- A bot never takes a ball that is over the rim and still going in.
- A bot with the ball behind the board comes out in front of the rim before it shoots.
- A player whose glove is off the screen sees its mark at the screen's edge, also in a widened window. It is drawn on
  that machine only.

At a free throw the shooter stands at the line in a white ring. Two of each team wait along the lane and the others
behind the arc. In five on five a third defender waits on the lane too. A player holds **B**: a gold ring closes on
the shooter, and it is white for the best release (**B** held 6 to 9 frames). The shooter doesn't jump. A bot shoots
by itself. After the last free throw goes in, the other team inbounds. After a miss the ball is live.

The scorebug shows the period as **Q1** to **Q4**, then **OT**, **OT2** and on, and **BONUS** beside a team in the
bonus. Its new plays are **FOUL**, **FREE THROW**, **MISSED FREE THROW**, **OUT OF BOUNDS**, **END OF Q1**,
**HALFTIME** and **END OF Q3**. A break's label stays on the scorebug and the board until the next period. The crowd says "ooh" at a foul and cheers a free throw that goes in. A short horn ends
each quarter.

| Option | What it sets |
| --- | --- |
| **QUARTER LENGTH** | Minutes a quarter lasts, 1 to 5 (2) |
| **TEAM SIZE** | Places on each team, 1 to 5 (3) |
| **BOTS** | How well the bots play: 1 easy, 2 normal, 3 hard (2) |
| **FOULS** | 1 on, 0 off (1) |

### Non-stop

The whole game in one run, with a timer (docs/non-stop.md). Two packs, one bar on MODS: `NON-STOP`, with `AFTER A
BOSS` set to `WAYROOM` (the pack Non-stop) or `NEXT WORLD` (the pack Non-stop (Next World)).

- The game starts in the super-wayroom: one level in place of the crystal cave, with a part for each world in that
  world's look and a door to each of its levels. A walk runs past the parts' doorways and on over a bridge into the
  crystal cave.
- The doors open as in the game. The bonus levels' doors are there, and their levels play.
- The timer starts with Atlantis 1, and shows on the screen as minutes, seconds and hundredths.
- A cheat in the session marks the run: `CHEATS` shows after the time. Checkpoint, Health and the cheats of the list
  count, also before the start. Level select doesn't. The host counts them in the session's value 15
  (docs/scripts.md).
- A level's end leads straight to the next level's start. There's no loading screen, no fade and no wait. The music
  crossfades.
- A boss's end leads back to the super-wayroom, in front of the next world's door, or with `NEXT WORLD` straight to
  the next world's level 1. After Space's last boss, both lead to the bridge.
- Near the fountain, every crystal flies back, one every 10 frames. The timer stops when the last one starts. The
  game's ending and credits follow, with the final time.
- Online, a short white flash covers the wait for the next level. It fades in over 3 frames and out over 10. In
  Single Player's LOAD PACK the wait is one frame.
- The first player through a level's exit wins the level: a level's end, a boss's end or a bonus level's end. Each
  level counts once in a run. With two or more players, the board shows the level wins for 10 seconds after each
  world's end, most first. At the run's end a medal ceremony shows the gold, silver and bronze medals for the most
  level wins, in the game's pane, for 10 seconds. Equal wins share a medal. With one player, neither shows.

The option **EACH PLAYER FINISHES** (0, the default; 1 is on) has each player finish every level themselves:

- A level's exit moves only the player who touched it. The others play on in their levels. Each level with players
  in it is its own game, so players may be in many levels at once.
- The flash is only for the player who moves.
- The level wins are as above: the first player through each level's exit. The board of level wins after a world's
  end shows to every player, also those still in other levels.
- The doors are the session's: a door that one player opened is open for everyone. Only a player who has taken the
  end of levels 1 to 3 and the boss of every world, and of Space's three boss levels, can finish. The host counts
  each player's exits.
- At the fountain, all 7 crystals fly for such a player. Their finish is the frame the last one starts. Their time
  counts from the run's start, the first glove into Atlantis 1. Nobody is held. 160 frames (8 seconds) later they go
  to the credits alone. The game's ending scene in the cave doesn't play.
- Where a player who has finished is, the board shows `FINISHED` and a line for each finish, fastest first: the
  rank, the name and the time, 6 at most. The time on the first line runs on until every player in the level has
  finished, then shows the latest of their finishes.
- The medal ceremony shows after each finish, in the super-wayroom and in the credits, for the players there.
- A player who joins late starts in Atlantis's part of the super-wayroom. Their time counts from the run's start too.
  A player who leaves and comes back keeps the levels they finished, and starts in the part of the first world they
  haven't finished. A new player who takes the number of a player who left gets what that player finished.
- Players in one level share it, as in any game online. Where the game ends a level for everyone in it, such as
  Space's first boss and its last boss's scene, all of them move.

The option **CATCH-UP** (**OFF**, the default; **LOW**, **MEDIUM**, **HIGH**) helps the players who are behind:

- A player with fewer level wins than the leader is faster (walking, running, rolling the ball), jumps higher (the
  jump and the double jump) and has more power in the ball (throws, slaps, flips and bounces).
- The boosts grow with the wins the player trails by, up to 5. For each win behind: 2 percent of speed, 1 percent of
  jump and 2 percent of ball power at **LOW**, twice that at **MEDIUM**, three times at **HIGH**. So at **HIGH**, 5
  wins behind gives 30 percent more speed, 15 percent more jump and 30 percent more ball power.
- The leader and the players level with them get nothing.
- A run with **CATCH-UP** on at any time shows `CATCH-UP` after the time, as cheats show `CHEATS`. It stays when the
  option goes off.

Lives and deaths, with or without the option:

- Lives never run out. A death sends you back to your checkpoint, as online play always does.
- The counter where the game shows your lives shows your deaths in the run instead. They count from the run's start
  (the first glove into Atlantis 1) and last through every level. A player who joins late sees everyone's count.
- Deaths don't mark the run: no `CHEATS`.
- At the run's end, the board lists each player's deaths, fewest first. With **EACH PLAYER FINISHES**, each finish's
  line ends with that player's deaths.

The doors' names:

- Each door of the super-wayroom shows the name of its level over it, such as **ATLANTIS 1** or **CARNIVAL BONUS**,
  when you are near. Up to 4 names show at once, the nearest ones. They fade out with distance.

The pack's options for the ball:

| Option | What it does |
| --- | --- |
| **POWER BALL** | 1: the game's cheat ball for the run. Every ball becomes the Power Ball, and R's change has it after the Crystal Ball. It doesn't mark the run (0) |
| **RUBBER BALL**, **BOWLING BALL**, **BALL BEARING**, **CRYSTAL BALL** | 0 leaves that form out of R's change. A ball in a form that is left out becomes the first form allowed: the Power Ball, then the Rubber Ball, Bowling Ball, Ball Bearing and Crystal Ball. With every form and POWER BALL at 0, the ball stays the Rubber Ball and R does nothing (1 each) |

Examples: the Rubber Ball alone is `BOWLING BALL`, `BALL BEARING` and `CRYSTAL BALL` at 0. The Bowling Ball always
is `RUBBER BALL`, `BALL BEARING` and `CRYSTAL BALL` at 0. With `RUBBER BALL` at 1 and the Power Ball on, a ball that
becomes a Rubber Ball again stays one until R changes it, as with the game's cheat. The beach ball and the snowball
stay as the game makes them.

## Names, the player list and chat

Type your name under **SETTINGS**, **PLAYER**, **NAME** (or add `--name NAME`). It can have 16 letters, and the program keeps it for
next time, also a name given with `--name`.

Each other player's name shows over their glove. **NAME TAGS** under **SETTINGS**, **ONLINE** turns it off (**NO**) or on
(**YES**). The tags only change your own picture.

In a game, press Esc and open **Online game**:

- **Players** lists everyone by player number and name, with the level each player is in, by the names that
  `g64pack levels` prints. It shows the room code to every player, with **Copy**: anyone can invite a friend. The
  host has a **Remove** button beside each other player.
  It asks once more before it removes them. A removed player's program says so, and the game goes on for the rest.
  The reason shows in the removed player's picture, which stops there, and in their log. Start, or Esc, **Online
  game**, **Leave**, leaves it.
- **Chat** has the lines everyone wrote and a line to type in, which has the keyboard when the window opens. Press
  Enter or **Send**.

The chat key, Y, opens a line to type in over the picture, without the menu. Enter sends it and closes it; Esc
closes it. If you give Y to an input under **Controls**, the key is that input's.

A new chat line also shows at the bottom left of the picture for a few seconds. Notices, such as a player who left,
show there too. When another player goes to another level, a notice says where, such as "ALICE went to Atlantis 1",
by the names that `g64pack levels` prints. When the host changes **Cheats for everyone**, a notice says so, such as
"HOSTY: Cheats for everyone on". When a player uses a cheat, every player's chat names the player and the cheat
([Cheats](#cheats)).

On a joiner, an hourglass shows in the picture's top left corner when the host has sent nothing for a second and a
half. It goes when the host is heard again. After 10 seconds without the host the game ends.

A player who typed no name is "Player" and their number, such as "Player 2", in the list, the chat and the name tags.

A removed player can't come back: their address is refused for that game. Another player at the same address,
such as someone in the same household, is refused too.

## Everyone needs the same version

Every version of the program plays a slightly different game, and two machines must run the same one. The log of an
online game names your build: the commit the program was built from, as a short code such as `3f5352f67584`. A host
refuses a player whose build is another: that player sees "the host has another version". Download the same release
as the host.

## Controls

A gamepad works as an N64 controller. On the mouse and keyboard:

| Mouse or key | N64 | What it does |
| --- | --- | --- |
| Mouse | | Turns the free camera round your glove; with **FREE CAMERA** off, left and right turn the game's camera with C-left and C-right |
| Left click | A, or B with the ball | Jumps; with the ball, bounces it |
| Right click | B, or A with the ball | Points; with the ball, lobs it or slaps it |
| Wheel | C-down | Brings the camera nearer (away from you) or takes it farther (toward you) |
| W A S D or arrow keys | Stick | Moves; a diagonal is as fast as a straight move |
| Left Shift or Z | Z | |
| Space or Q | L | |
| R or E | R | |
| C | A | For menus and tips |
| X | B | For menus and tips |
| I, K, J, L | C buttons | |
| T, G, F, H | D-pad up, down, left and right | |
| Enter | Start | |
| Esc | | The menu |
| Y | | The chat's line, in an online game |
| F11 or Alt+Enter | | Switches between a window and full screen, as **Full screen** in Esc, **Settings**, **Graphics** does (in a game, **FULL SCREEN** in your pause menu's **Settings**, **Graphics**). The program keeps the choice |

Under Esc, **Settings**, **Controls** you can change every key. In a game, your pause menu's **Settings**,
**Controls**, **KEYBOARD** or **CONTROLLER** opens the same window. A key belongs to one input at a time: when you give
it to another input, the first one loses it, and shows `(none)` if it had no other key.

The master volume (Esc, **Settings**, **Audio**, or in a game your pause menu's **Settings**, **Audio**) starts at 20%. That's a part of the game's own level. Raise it if
the game is too quiet.

The start screen plays the game's menu theme, from your own ROM. **Menu music** (Esc, **Settings**, **Audio**, or
**SETTINGS**, **AUDIO** on the start screen) is **Original** (the default) or **Off**. The music follows the master and the music
volume. It stops when a game or solo starts, and the game's own music plays there. There's none with `--no-sound`.

The window holds the mouse while you play: the pointer's hidden and only its motion counts. It lets go while the
Esc menu or your pause menu is open, and when you switch to another window. When you play alone, it also lets go on
the game's title screen and its menus.

In an online game the mouse turns a free camera, your own. It goes all the way round your glove, as far from it as
the game's camera is, and stays where you turn it. Mouse up and down raise and lower it. **INVERT Y** under
**SETTINGS**, **CAMERA** swaps up and down. The stick and the d-pad move your glove from the free camera's point of view: up moves
it away from the camera. C-left and C-right turn the free camera too. The game's own camera shows in C-up's
look-around mode, in the game's scenes and while a level points the camera at something. Then the mouse turns the
game's camera, as with **FREE CAMERA** off. The free camera has no walls: it can stand inside one.

The game's own camera goes on underneath, the same on every machine, and the game uses it for everything but your
picture. Things that the game leaves out of its own view, such as faraway enemies, may stand still in your picture
when the free camera looks their way.

**FREE CAMERA** under **SETTINGS**, **CAMERA** turns it off (**NO**) or on (**YES**, the default). Off, the mouse turns the game's
camera with the C buttons, as a controller does. Then the camera keeps the game's own rules: walls and floors stop
it, and it turns no faster than a held C button turns it. Moving the mouse up or down does nothing. When you play
alone (solo), the mouse always works this way.

**SENSITIVITY** under **SETTINGS**, **CAMERA** sets how far the camera turns for the same motion, from 1 to 40 (10 at first).
The program keeps these choices with your other settings.

Each click gives the button the game expects for what your glove does when the click starts:

- Without the ball, a left click is A: it jumps. A right click is B: hold it to point, or click near your ball to
  grab it.
- With the ball, a left click is B: a quick click bounces the ball, and a held click aims a throw that goes when
  you let go.
- With the ball, a right click is A. The game lobs the ball for a short A and winds up a slap for a long one. A
  right click that you let go within 4 frames (a fifth of a second) gives a short A: a lob. One that you hold
  longer gives A until you let go, and at least 4 frames of it: the glove winds up and slaps when you let go.
- While you read a tip, a left click is A and a right click is B.

The wheel steps the camera's distance, as C-down does. The game has three distances. Each notch goes one step, and
the wheel stops at the nearest and the farthest. A notch can take C-down twice: C-down goes round the three steps,
and the wheel never does. The wheel does nothing while the game's camera can't zoom: in the look-around mode, in the
game's scenes, while a level holds the camera, and where a level turns the zoom off. Each player has their own
distance. It works alone, online and in the level editor's play mode. In edit mode the wheel belongs to the Forge.

Your mouse sends nothing of its own over the network. It only presses your controller's buttons. The others get them
as your normal input.

If you played before this version, your settings file keeps your old keys: Space stays A, and R does nothing. Esc,
**Settings**, **Controls**, **Keyboard**, **Reset to defaults** gives you the new keys.

Esc opens the menu at the top of the window, as in weemitt, the PC port of Glover that g64coopdx builds on. On the
start screen and in solo, **Settings** has **Graphics**, **Audio**, **Controls** and **Camera**: in Controls you set
your keys and your controller's buttons. **Camera** has **Mouse sensitivity** only. The start screen's
**SETTINGS** has the rest.

In an online game, and in every game that the start screen's Singleplayer tools and the level editor start, the Esc
menu has no **Settings**. The settings are in your pause menu's **Settings** ([below](#your-pause-menu)). Its rows
for your keys, your controller and your name open the Esc menu's **Controls** and **Player** windows. In a game, the
Controls window has your keys and your buttons, without the stick's dead zone and full tilt, and the Player window
has only **Name**. The other choices are rows of the pause menu. **SCOREBUG** is the basketball mode's scorebug on
your machine ([Basketball](#basketball)). A name changes when you leave its box. The program keeps each change, as
the start screen does. A game that failed for you has no pause menu: there the Esc menu has **Settings** again,
until you leave. In those games your new models, colors and name reach everyone: the models and colors in the same game frame on every machine.
**INPUT DELAY** changes only on the start screen. **Online game** has the pause menu's choices ([below](#your-pause-menu))
for the mouse. The game goes on while the menu is open, also when you play alone. Your
keys and your controller still play it. While you type in a box of the menu, such as the chat's line, your keys go to
the box.

The menu has none of weemitt's cheats, enhancements, developer tools or studio tools, online or alone. In solo, it has
**Settings** and **Log** only. In an online game it has **Online game**, with the online game's own cheats
([Cheats](#cheats)), and **Log**. The keys that pause or step the game do
nothing.

## The level editor

**LEVEL EDITOR** on the first page starts a game on your computer alone, at once, in edit mode ([Forge](#forge)).
It has no network port and no input delay. Only the level editor has edit mode: a game of **MULTIPLAYER** has
none.

| Bar | What it starts |
| --- | --- |
| CANVAS | The canvas: Space boss 1's arena without the boss. Its song is one of the game's levels' songs, chosen at random |
| EDIT LEVEL | A level of the game, from a list. Space boss 2 isn't there: it's a scene, and the game moves you on to Space boss 3 by itself |
| EDIT PACK | A level pack, from every pack the program finds. A pack of a level that the editor doesn't open is gray |
| MY LEVELS | A level pack that you saved with the Forge |

From the command line: `--canvas`, `--edit-level N` (a level's number, 0 to 41) or `--try-pack FOLDER`.

You start in edit mode as soon as the game lets you. Tab or Back switches to playing and back.

### Friends in the level editor

The pause menu has **Invite**. It opens a room at the relay for your game. The room code shows on the bar ("Room
ABC123") and in the chat. Friends join with **JOIN GAME** and the code, as they join any game that has started.
They start in edit mode too. Your input delay stays 0, and each friend plays with their own. The room isn't on the
list of open games.

- A friend's computer makes the canvas, or a level of the game, from its own ROM. Nothing of the game is sent.
- A pack that holds a level of the game is never sent. With such a pack, **Invite** is gray.
- The canvas is made from the game's level 38. **A level you save from the canvas holds game data:** it stays on
  your computer, like a save of any of the game's own levels.

## Forge

The Forge is an editor inside the running game. One button switches you between playing and editing. The game goes
on for everyone. While you edit, your glove and ball are out of the level: nothing can touch them. When you switch
back, they come back where your camera is: on the floor below it, or on the floor above it if the camera is under the
ground. Over water or over nothing, they come back where you started editing.

Go into a level to edit: the hub has almost nothing that can be moved. The game's opening and closing scenes can't
be edited.

In edit mode the picture has an orange frame. Your camera flies. Pick an object, and the camera comes near it and
orbits it. You can move the object, and turn it about the vertical axis. You can add objects from a palette, add a
copy of the picked object, delete it, and lock it. A panel shows the object's place and its turn in degrees. It stands right of the picture when the window is wide enough, or else in the picture's top right corner.
The Forge is only in the level editor ([above](#the-level-editor)). The Esc menu's **Online game** menu has **Forge**
there, which switches too. Every player in
the level sees each change at the same moment. The changes last until the level ends, unless you save the level
("Saving the level" below).

Edit mode uses a two-stick pad, or the keyboard and mouse. The Controls settings don't apply in it.

| Action | Two-stick pad | Keyboard and mouse |
| --- | --- | --- |
| Switch between playing and editing | Back (View) | Tab |
| Fly | Left stick | W, A, S, D |
| Fly down, up | LB, RB, or LT, RT | Left Shift, Space |
| Look around; orbit the picked object | Right stick | Hold the right button and move the mouse |
| Fly speed: 0.25, 0.5, 1, 2 or 4 times | Click the left stick: the next step | Wheel, with nothing picked |
| Pick an object | A: the object at the cross in the picture's middle | Left click on it |
| Drop the picked object | B, or A with nothing at the cross | Right click without moving the mouse, or left click on nothing |
| Camera back behind your glove's place | B, with nothing picked | H |
| Move the picked object level with the ground | Left stick | W, A, S, D, or hold the left button and drag |
| Move it down, up | LT, RT | Left Shift, Space |
| Turn it left, right | LB, RB, with the palette closed | Q, E |
| Its snap: Off, 15, 45, 90 degrees | X: the next one | G: the next one, or **Snap** in the panel |
| Reset its turn to 0 | Y | R, or **Reset** in the panel |
| Orbit nearer, farther | D-pad left, right | Wheel, with an object picked |
| Undo, redo | D-pad down, up, with the palette closed | Ctrl+Z, Ctrl+Y (or Ctrl+Shift+Z); **Undo**, **Redo** in the panel |
| Open or close the palette | Click the right stick; B closes it | F, or **Add** in the panel; Esc closes it |
| The palette's kind: platforms, enemies, garibs, pick-ups | D-pad left, right | Left, Right, or click the kind's picture |
| The palette's row | D-pad up, down | Up, Down |
| Add the chosen thing | A | Enter, or click the row |
| Add a copy of the picked object | Y, with the palette open | C, or **Copy** in the panel |
| Delete the picked object | X, with the palette open | Delete, or **Delete** in the panel |
| Lock or unlock the picked object | Click the left stick, with the palette closed | L, or **Lock** in the panel |
| Save the level as a pack | Hold LB and RB together for one second, with the palette open | Ctrl+S, or **Save** in the panel |
| Set exact numbers | | Click **X**, **Y**, **Z** or **Yaw** in the panel, type, press Enter or click elsewhere |
| Your pause menu | Start | Enter |
| The menu | | Esc, with the palette closed and no field typed in |

- A dot marks each object near you that you can pick, in its kind's color: brown for a platform, red for an enemy,
  yellow for a garib, blue for a pick-up. A gray square marks one that can't be moved.
- A white ring marks the object you aim at. A yellow ring marks the picked object, with a tick toward its front when
  it can turn. A red ring and a padlock mean the object can't be moved. A small red cross means a pick found nothing.
- Objects too small to see, or very far away, can't be picked.
- With a pad, the panel shows the button for each row.
- You can pick platforms, enemies, garibs and pick-ups. The level's ground, water, and platforms that are tied to
  other platforms or that swing, push, shrink or crumble can't be moved.
- Platforms and enemies can be turned. A platform that tilts, or that spins by itself, can't.
- The snap belongs to the object. With a snap, each press turns one step, onto multiples of the snap. With the snap
  Off, holding the button turns smoothly: slowly at first, then faster.
- The numbers for a platform on a path are its first path point. The numbers for an enemy are its home. The whole
  path, or the enemy, moves with them.
- The palette offers what the level's banks hold: platforms, the enemies whose models the level has, the four kinds
  of garib, and the pick-ups whose models the level has. A row that can't be added now is dim, with a red dot.
- The platforms' list starts with the models of the level's own platforms. A line ends them, and the banks' other
  models follow. Small blocks at a row's right show the model's size, one to four. The list leaves out the models
  of the level's ground, sky and water, and those the game uses for enemies, pick-ups and its own effects.
- The enemies are those of the game's ordinary levels. A boss, a boss's helper, the hub's chicken and the evil glove
  belong to their own level: they can't be added, copied or deleted.
- The palette stays open after an add. F, B or Esc closes it.
- An added object appears beside the picked object. With nothing picked it appears where the middle of your view
  meets the ground, up to 1,500 units away, or else 300 units ahead of your camera and at most 60 units below it.
  It stands on the floor that your view meets, never under it, and over the level's water. A wall or a rock in the
  way stops it 40 units in front of the wall, on a floor below if one is near. It is picked at once.
- Two platform models with one name show as "NAME" and "NAME 2".
- The edit camera starts where the game's camera was, at least 300 units from your glove and 150 above it. H, or B
  with nothing picked, takes it back there.
- A new platform stands still and is solid. A new enemy rests at its place. A copy takes the kind and the turn of
  its model, and nothing else: the copy of a platform on a path stands still.
- An add that doesn't fit is refused: the game's memory is too full, the level has its 30 enemies or 128 pick-ups,
  the model has too many faces to stand on, or the level would be larger than the game loads from a file.
- A red cross shows for two seconds beside the button that was refused: **Add**, **Copy**, **Delete** or **Lock**.
  **Copy** is dim while a copy would not fit. A refused delete leaves the object picked.
- A deleted object is gone for everyone. Your undo brings the same object back. A platform that a puzzle of the
  level names can't be deleted, and neither can an exit or an object that can't be moved.
- A locked object has a padlock, yellow in the panel. Nobody moves, turns or deletes it, not even the player who
  locked it, until a player unlocks it. Any player can lock and unlock.
- Undo and redo are your own: they take back your moves, turns, adds and deletes, newest first, up to 64. A lock is
  not a step. If another player has
  changed the object since, your undo of it is refused, and the step is gone. A red cross shows beside the buttons,
  and a red ring beats round the object, for two seconds. The undo of a step on a locked object is refused too, and
  the step stays: undo it once the object is unlocked.
- While your glove is dying or held, during a cutscene, or before a level's opening has ended, edit mode waits: the
  frame is gray and the panel shows an hourglass. It begins by itself once the game allows it. Press the button
  again to stop waiting.
- The fog moves far away in edit mode, and the game's tips and its counts of health, lives and garibs don't show.
- Many surfaces show from one side only: the game leaves out their back. The Wayroom's level numbers, doorways and
  many walls vanish when you look from behind. **Back sides** in the panel shows their backs too, see-through. It is
  on at first and stays as you set it until the program ends. Only your own picture changes, and only in edit mode.
  The wheel's zoom in play mode and the others' pictures don't change.
- The pause menu's **Checkpoint** doesn't move you while you edit.

Things to know for now:

- When you are the only player and you edit, enemies have nobody to chase.
- An enemy that follows a set route may walk back toward it after a move.
- A glove that stands on a platform that is moved away falls.
- A lock is not saved with the level.

### Saving the level

**Save** in the panel writes the level you are in as a level pack ("A custom level" above). The pack's name stands in
the **Name** field: "Forge" and the level's name ("Forge Canvas" on the canvas), until you type another. A Forge save
opened again keeps its pack's name, and a save writes over it. Another pack's level gets "Forge" and the pack's name.
An orange dot on **Save** marks edits that no save has; **Leave** then asks "Leave without saving?". A green check mark shows for two seconds
when the pack is written, and a red cross when it isn't. The log says why. An orange sheet with an arrow beside
**Save** means that a saved pack has this name already: the save writes over it.

- The pack holds the level's own file with your changes: moved and turned objects at their new places, no deleted
  objects, and the added ones. Things the game changed by itself, such as a taken garib or a beaten enemy, are saved
  as the level has them at its start.
- The pack goes into the `packs` folder of the program's own folder for settings: `%APPDATA%\g64coopdx\Glover\packs`
  on Windows. Its folder's name is the pack's name in lower case, with `forge-` before it unless the name starts
  with "Forge". A second save with the same name writes over the first.
- To edit it again, choose it on **MY LEVELS**. To play it, choose it on **HOST GAME**'s **PACK** bar, or give its
  folder to `--pack`.
  **SOLO** below the bar starts in the pack's level at once. **START** hosts a game that begins in the **LEVEL**
  bar's level. From the hub, the pack's level is behind its own door.
- A pack saved from the session's own pack keeps that pack's script and models.
- **A pack saved from one of the game's own levels holds that level, which is game data. It plays on your machine,
  and the host never sends it to another player.** Its name on the **PACK** bar is orange, and **START** is gray:
  play it with **SOLO**. Objects that you add or move don't change that. Build on a level pack that holds no game
  data, such as the sample pack, when you want to play your level with friends.
- A level that holds more than the game loads from a file can't be saved. The palette's rows turn dim before that.
- A level of the game that you didn't change can't be saved: there is nothing to save.
- Every player can save. Each save is written on the machine of the player who saves.
- Glovebox opens the pack's `level.lev`: its **Import XML** dialog takes a `.lev` file.

## Cheats

The Esc menu's **Online game** menu has **Cheats**. The window is the host's: the host can use everything in it. The
other players see the window with the host's choices, and can't change them. The host's **Cheats for everyone** box
lets every player use the window. Only the host can change that box.

A click asks the host's program. The change then happens in the same frame on every machine. A box shows the game as
it is, and changes a moment after the click.

| Control | What it does |
| --- | --- |
| **Cheats for everyone** | The host's switch: every player may use the cheats |
| **Infinite health** | The game's INFINITE ENERGY cheat, for the whole game: hits take no hearts. Falls, drowning and crushing still kill |
| **Unlock all levels** | The game's OPEN PORTALS and OPEN LEVELS cheats, for the whole game: every portal in the hub and every door in the way rooms is open |
| **Player** | The player the buttons below act on: **Everyone**, or one player by name |
| **Refill health** | Gives the chosen players three hearts |
| **Back to checkpoint** | Puts the chosen players at their last checkpoint, or at the level's start |
| **Level** and **Go** | Sends the chosen players to the level on the list: a stage of the hub or one of the game's levels. A player who is in that level stays |
| **To my level** | Sends the chosen players to the level you are in |
| **To the hub** | Sends the chosen players to the hub's newest stage |
| **Game** | The game's own list of cheats, with its names |

The window opens at the right edge of the program's window. Three cheats of the game's list do nothing online and
aren't in it: INFINITE LIVES (online a death takes no life), SECRET CHEAT and LEVEL SELECT. INFINITE ENERGY, OPEN
PORTALS and OPEN LEVELS aren't in the list either: they are the boxes at the top.

The three cheats named "for the whole game" (INFINITE ENERGY, OPEN PORTALS and OPEN LEVELS) hold in every level, for every player, until someone turns them off. A
player who joins later has them too. With OPEN PORTALS on, the hub is its last stage (HUB8). A player who stands in
an earlier stage of the hub stays there until they come into the hub again. **To the hub** takes them to the last
stage at once.

The other cheats of the **Game** list belong to one level: the one you are in when you click. They hold for everyone
who is in it, and for players who come into it later. They end when the last player leaves the level. A cheat with a
box stays on until it's turned off. The spells (DEATH SPELL, FROG SPELL, HERCULES, SPEEDUP, BOOMERANG BALL, VANISH
BALL and FROGGY) are each player's own. Their boxes show and change the player chosen under **Player**. With
**Everyone** they show your own, and change everyone in your level. The boxes are disabled for a player who is in
another level. A box is also disabled while the game refuses its cheat: the death and frog spells in a boss level,
CALL BALL in the cave, and every spell until the level's opening has ended. CAMERA ROTATE R and CAMERA ROTATE L turn the chosen players' cameras once. ALL CHEATS OFF! turns off
every cheat of your level, and the three for the whole game. Cheats that are on in other levels stay on.

A player who is sent to a level leaves their level as through a door: the players who stay play on. The one-world
rule (**WORLDS**) doesn't apply to it. A player in the Forge's edit mode stays where they are.

The pause menu's **Level select** makes the same request, for you alone ([Your pause menu](#your-pause-menu)). It
follows the same rule: the host, or everyone while **Cheats for everyone** is on.

Every cheat that the host takes shows in every player's chat as a notice, with the player who used it and the
Cheats window's name in capitals, such as "* ALICE: INFINITE HEALTH". A box turned off adds OFF. A cheat for one
player adds that player's name, and a cheat for everyone adds (EVERYONE), such as "* ALICE: REFILL HEALTH (BOB)".
**Unlock all levels** is one notice. **Level**, **Go**, **To my level** and **To the hub** show as "GO TO" and the
level's name. A change of the map scaler shows as "SCALE" and the three factors in hundredths, such as
"* ALICE: SCALE 200/100/200". The pause menu's **Level select**, which sends only you, has no notice of its own: the
notice that you went to another level says it. Nor has **Cheats for everyone**, which has its own notice.

## Map scaler

Type `/scale X/Y/Z` in the chat to change the size of the level. X and Y and Z are the factors along each axis. Y is
the height. For example, `/scale 2/1/2` makes the level twice as wide and twice as long, at the same height.

| Command | What it does |
| --- | --- |
| `/scale 2/1/2` | The level at twice its width and length |
| `/scale 1.5` | The same factor on every axis |
| `/scale r` | The level at its own size again (1/1/1) |

- Each factor is from 0.25 to 3, with at most two decimals. A factor outside that range becomes the nearest end of it.
- The rule of the cheats applies. The host may always use it. The other players may use it when the host's **Cheats
  for everyone** box is on.
- Every player's level starts again at the new scale, in the same frame on every machine. Players in other levels
  start their level again too.
- The scale stays for the rest of the game. Every level that starts has it, also for players who join later.
- The chat shows `* Scale 2/1/2` when the scale of your game changes.
- The level editor refuses it.

What changes size: the level's ground and walls, objects, platforms, garibs and pick-ups, enemies and their paths,
checkpoints, the start, water, wind, sounds and the far view. Glover and the ball keep their size and speed. Platforms
and enemies keep their speeds: a scaled path takes longer.

Limits:

- Bosses and other places that the game's code sets (not the level's file) keep their places.
- A factor that differs between X and Z is exact only for objects turned about the up axis.
- Enemies see and chase as far as before.

The chat's replies: `Scale invalid` (the values can't be read), `Scale refused` (you may not), `Scale unchanged` (the
game has that scale already).

## Your pause menu

Start (Enter on the keyboard) opens your own pause menu. Online it doesn't stop the game: the others play on, and
your glove waits. An enemy can still hurt your glove while it waits, and so can anything else in the level.

In Singleplayer's sessions (**LEVEL SELECT**, **CHEATS** and **LOAD PACK**) the menu stops the game, as the game's own
pause does. No game frame runs while it is open; its fade still runs. Such a session has no socket and no other
player, so nothing else waits on its frames. The music plays at a quarter of its volume and the effects are silent
until it closes. The level editor never stops: a friend can come in with **Invite**. The menu, the chat's lines over the picture and a script's text are drawn by the game, in its own
letters and panes.

The menu fades in and out as the game's own pause menu does. Its pane grows out of the top left corner, and then its
text comes up. That takes 12 game frames, about 0.6 seconds in a level, and the menu takes no button until it's
done. Start while the menu fades out opens it again, from its first step. Between the game's frames, the pane grows
and shrinks smoothly: the renderer blends its sizes as one group (`G_NOOP` 5 in weemitt/src/gfx/gfx_dl.c). On the way out the text fades, and the pane shrinks into the bottom right corner. Two things differ from the
game's own menu:

- Your glove gets your buttons back as soon as the menu closes. The game's own menu holds Glover while it fades out.
- Online, the sound stays as loud while the menu is open. The game goes on behind it.

A script's line, Mr Tip's box and the name tags wait until the pane has gone. The question before **Leave** (and
before **Back to the lobby**) is a list in the pane, with the question as its title.

The main list holds few rows, as the game's own pause menu does. The ways out are in a list of their own.

| Choice | What it does |
| --- | --- |
| Continue | Closes the menu |
| Checkpoint | Opens the list of your checkpoints, headed CHECKPOINT ([below](#checkpoint)) |
| Level select | Opens the list of levels, headed LEVEL SELECT. It starts at your level. Up and down choose, left and right go six rows at a time, A sends you to the level, and **Back** or B goes back to the menu. Gray when you may not use it |
| Settings | Opens your settings in the pane ([below](#settings-in-the-pause-menu)) |
| Mod options | The host's, in a game whose pack has options: the pack's options, each with its value. Left and right change it by its step, and A steps it on. The Esc menu's **Mod options** window has the same |
| Custom | The custom options ([Custom options](#custom-options)), and **ADVANCED**, which shows the rest. The host changes a value with left and right. A joiner sees them. Not in the level editor |
| Menu | Opens the Esc menu over the pause menu, for the controller ([below](#the-esc-menu-with-a-controller)) |
| Invite | In the level editor, for the host: opens a room for friends, and then shows its code ("Room ABC123"). Gray when the room can't open: the pack holds a level of the game, or no relay is known |
| Exit | Opens the list headed EXIT: **Back**, **Back to the hub**, **Back to the lobby** (the host, online) and **Leave**. It starts at **Back to the hub**. The level editor has no **Back to the hub**: it would leave the level you edit, and its unsaved changes |

| Exit's rows | What they do |
| --- | --- |
| Back to the hub | Takes you out of the level, the same way the hub exit does |
| Back to the lobby | The host's. See [Back to the lobby](#back-to-the-lobby) |
| Leave | Asks "Leave?" with Yes and No, and then goes back to the start screen; the others play on. A game started from a command prompt closes the program |

Every list has the same keys (docs/pause-menu.md): up and down choose, past the gray rows; left and right change a
value or go a page; A picks; B goes back one list, and closes the menu from the main list; Start closes it from any
list. The choices act for you alone. A game mode's script may hide **Checkpoint** or **Back to the hub**
(`game.pause_row`, docs/scripts.md). The Esc menu has the same choices under **Online game** (**Game** when you play alone).
There, **Level select** and **Checkpoint** are lists for the mouse.

Where a list has more rows than the pane shows, a yellow arrow over its rows and one under them show that more rows are there.

### The Esc menu with a controller

**Menu** opens the Esc menu (the bar at the top of the window) over the pause menu. Its first menu is lit: **Online
game**, or **Settings** in Singleplayer's sessions. The D-pad or the stick moves on the bar and in its menus, and A
opens a menu or picks an item. In a window, the D-pad moves between its parts, and A presses a button, ticks a box or
opens a list. On a slider, A starts the change, left and right change the value, and A ends it. B closes the Esc menu
and its windows, and the pause menu stays. To reach another window, open **Menu** again.

The menu reads the controller as the game does, with your own buttons (`port_pad_nav` in
weemitt/src/port/platform.c). The buttons go to ImGui as a gamepad only while a controller opened the menu
(`pad_nav_feed` in weemitt/src/port/menu.cpp). A on a text field (**Chat**'s line, **Player**'s **Name**) opens the
on-screen keyboard ([below](#the-on-screen-keyboard)).

### The on-screen keyboard

A controller types with the on-screen keyboard: a grid of letters with **SPACE** (where the text takes one), **DEL**
and **OK** on its last row. A text with small letters has a case key (**abc** or **ABC**) that switches the grid. The
D-pad or the stick moves on the grid, A presses a key, B takes the last letter away, and Start or **OK** finishes.
While it is open, it has the controller: Start and B don't close the menu or go back a page. The computer's keys still
type. Each text keeps its own letters: a name or a title takes the letters the game's fonts draw, a room code the
code's letters, and Archipelago's fields and the chat both cases.

- On the start screen, A on a bar of typed text (**NAME**, **TITLE**, **CODE**, **SERVER**, **SLOT**, **PASSWORD**)
  opens it in the panels' place at the right, in the menu's colors. The bar shows each letter as it comes.
  **PASSWORD** shows stars. A on a complete room code joins, as before. Z still takes the last letter away. Another
  bar, Esc or a right click closes it.
- In a game, A on **Chat**'s line or on **Player**'s **Name** opens it at the bottom of the window. Start or **OK**
  sends the chat's line, or takes the name.
- The chat key's line (Y) opens from the computer's keyboard only, so it has no on-screen keyboard. The Forge panel's
  **Name** takes no controller focus: the controller can't reach it.

The keyboard itself is src/client/osk.c (`osk.h`), with its test tests/net/osk_test.c. The start screen draws it with
`G64TitleKeyboard` (weemitt/src/game/g64title.c), and the game with `osk_window` (menu.cpp).

### Checkpoint

The list holds **Back**, then each checkpoint that you have reached in this level, by its number in the level
(**Checkpoint 1**, **Checkpoint 3**). In most levels Checkpoint 1 is the level's start. A level with no checkpoints
holds **Level start**. It starts at your checkpoint.
A picks one: your glove and ball go there, and it becomes your checkpoint. A checkpoint you haven't reached isn't in
the list, unless the game's own cheat that shows every checkpoint is on.

The choice goes into your input for the next 8 frames, as the other choices do: the menu's button with the choice in
the stick's x and the checkpoint in its y. The game checks it again on every machine: a gate the player hasn't
reached does nothing. Your checkpoint then stays the one you picked until you touch a gate further on in the list.

### Pause menu styles

**Settings**, **Appearance**, **Pause menu** has one row, **PAUSE MENU**. It picks how your pause menu looks on your
machine. The start screen's **SETTINGS**, **PLAYER** has it too. settings.ini keeps it (`pause_style` in
`[appearance]`).

| Style | Its look |
| --- | --- |
| GLOVER | The game's own green pane, drawn by the game. The default |
| 8-BIT | A black box with a white double frame, our own blocky 5 by 7 letters in four colors, a box that opens in bands and a blinking arrow |
| 16-BIT | A blue window that fades to dark, with a bevel, round corners, drop shadows under the text and a white glove that points at the choice. It unrolls from its middle |
| POLYGON | A purple slab with flat-shaded sides and chrome edges that swings in, a band of light under the choice and a spinning gem |
| MODERN | The picture dims. A dark card at the left with a thin accent line, a light pill behind the choice and a slim scroll bar. It slides in |
| FUTURE | A cyan hologram: a glow, a drifting grid, scan lines, corner brackets, a pulsing bracket round the choice, and a flicker as it opens |
| DELUXE | Everything at once: a turning rainbow frame, sparkles, badges, side panels, a fake assistant box, meters that mean nothing, a ticker of slogans, and a hub called **Synergy Center** with twelve menus of options that change nothing |

The styles other than GLOVER are drawn by the window over the picture (weemitt/src/port/g64pausestyles.cpp), from the
same rows. They never touch the game: the game's state and hash stay the same in every style. The rows stand where
the mouse looks for them (src/client/pausestyle.c). In VR the headset shows the GLOVER pane.

### Settings in the pause menu

**Settings** shows **Back**, **Graphics**, **Audio**, **Controls**, **Player** and **Appearance**. A opens a section. Each row shows
its value. Up and down choose a row, left and right change its value, and A changes it too. **Back** or B goes back.
A click on a row's label chooses the row. A click on its value's left half is left, on its right half right.
A list shows 5 rows at a time, and scrolls with your choice. The program keeps each change at once. Most changes show
at once too. While a list of settings is open, the chat's lines aren't drawn over the picture. They're still in the
Chat window.

| Section | Rows |
| --- | --- |
| Graphics | **FULL SCREEN**, **VSYNC**, **FRAME RATE LIMIT** (30, 60, 120, 144, 240 or **UNLIMITED**), **RESOLUTION SCALE** (50 to 400, in steps of 25), **ANTI-ALIASING** (**OFF**, **2X**, **4X**, **8X**, as far as your graphics card goes), **TEXTURE FILTERING** (**N64**, **BILINEAR**, **NEAREST**), **WIDESCREEN** (**OFF**, **STRETCH**, **EXTEND VIEW**) |
| Audio | **MASTER VOLUME**, **MUSIC VOLUME** and **EFFECTS VOLUME** (0 to 100, in steps of 10), **MENU MUSIC** (**ORIGINAL** or **OFF**), **MUTE UNFOCUSED** |
| Controls | **KEYBOARD** and **CONTROLLER** open the Esc menu's Controls window on that tab, **DEAD ZONE** (0 to 50), **FULL TILT AT** (50 to 100) |
| Player | **NAME** (A opens the Esc menu's Player window, with the name's box; with no name chosen, the row shows the name the others see), **SENSITIVITY**, **FREE CAMERA**, **INVERT Y**, **NAME TAGS**, **SCOREBUG** |
| Appearance | Two lists. **Pause menu**: **PAUSE MENU** ([Pause menu styles](#pause-menu-styles)). **Glove and ball**: **GLOVE MODEL**, **BALL MODEL**, **COLORS** (with **GLOVE COLOR** and **BALL COLOR** for **CUSTOM**) |

While any window of the Esc menu is open (one that a row opened, or the Chat, Players or Cheats window), your keys,
your mouse and your controller go to it. The pause menu waits behind it. B on your controller closes every Esc
window and the bar, unless the Controls window waits for a controller's button. A wait for a key ends with them.
B also closes a window that a row opened after the pause menu has closed. Esc closes them too. The Controls and Player
windows move inside the picture when it is too small for them.

**Physics** has no row: the online game always runs the original way. The VR rows and **INPUT DELAY** are on the
start screen only.

**Level select** asks the host to send you to the level, as the Cheats window's **Go** does ([Cheats](#cheats)). The
host may always use it. The others may while the host lets everyone use cheats. It is gray in the Forge's edit mode,
where a player sent to a level stays. On the level editor's canvas there is no **Level select**. In Singleplayer's tools you are the host, and **Level select** works there too. Picking the level you are in does nothing.

## Tips

Press B at a tip to read it. Reading doesn't stop the game: the others play on, and your glove waits. Nothing
hurts you while you read. A turns the page, and on the last page it closes the tip. The tips that the game opens by
itself open for every player in the level, and each player closes their own.

## How it works

The host confirms every player's input for each frame, a quarter of a second behind its own clock. Every machine
predicts the frames it has no confirmed input for yet, and goes back and runs them again when the confirmed input
differs ([discovery/netcode.md](discovery/netcode.md)). Only inputs cross the network; no game data does. Each machine
checks the hash of its game against the host's every 10 frames. A hash that differs from the host's is a desync.

The window's title starts with g64coopdx, as the program's error boxes do. In a game it shows your player number, how many frames your game runs ahead of the confirmed ones, and any
desyncs. The program also prints a status line every 100 frames.

The messages between you and the host are encrypted: chat, names and inputs can't be read on the way, also not by
the relay. The room code and the version of your program aren't secret.

Each level that has players in it runs as its own game, an instance. Your machine runs only the instance you're in.
The host runs a copy of every instance. When you take an exit, you leave your instance alone. The host puts you in
the instance of the level the exit leads to, or starts a new one. To join an instance that's already running, your
machine builds the level from its start and runs the inputs played in it so far; that takes a moment, and the picture
stops meanwhile. The window's title shows the level number you're in.

You hear your own game: the music of your level, and the sounds near your own glove's camera, wherever the other
players are. Another player's own clicks (their camera, their pause) are theirs alone. The master, music and effects
volumes in Settings work as in weemitt. When the network corrects a wrong guess about another player, a sound it had
started stops, and a sound it had missed plays, up to half a second late.

g64coopdx keeps its own folder for your settings, saves and logs: `%APPDATA%\g64coopdx\Glover` on Windows,
`~/.local/share/g64coopdx/Glover` on Linux. On its
first start it copies weemitt's settings, if there are any, so your keys and picture settings carry over. In an
online game, your own settings that change the game don't apply: weemitt's cheat settings are off (the online game
has its own, [Cheats](#cheats)), the camera follows at the
original game's speed, and the ball controls are the host's choice ([above](#from-a-command-prompt)). Every machine
must run the same game.

Each program writes a log of the online game, `g64coopdx-host.log` or `g64coopdx-join.log`, in that folder. It has a status line every 100 frames. On the host, it also lists where the
host's own game and its copy of the same level differ, when they do: send it with a report of desyncs. It holds no
game data, only addresses and counts.

## Limits

- Every boss sees every player. In the last space boss's level each player has a turret of their own, and the
  boss goes for the players in turn. The shield's glow and the crosshair's fade on screen are the first player's.
- In the Fortress, Prehistoric and Atlantis bonus levels you win or lose alone, and the others play on. When the
  clock runs out, the level ends for everyone. In the Carnival bonus level every player sits on the one cannon with
  an aim of their own: your stick turns your aim, your A fires along it, and in your picture the cannon points where
  you aim. The targets and the score are everyone's.
- Any player takes a garib or a pick-up. The players of a level share one count of garibs. A power-up is its
  taker's own. A power-up that changes the look of the glove or the ball changes it for every player.
- Any player's glove or ball works a puzzle's switch or zone. Each player has their own camera zones.
- An enemy goes for the nearest player, or the one it holds. A bullet that homes in on a glove keeps to that player.
  A bullet that flies straight can only hit the player nearest to it.
- A cutscene plays for the first player in the level. The other players are held while it plays and see its
  camera. In the control room before the last boss, the other players watch the first player's scene.
- An exit takes you at once: there's no spin, fade or end-of-level screen.
- Progress made by another player reaches your level at once, but only some things show it before the level starts
  again. A way room door opens at once. The pedestals in a way room move only at its next start.
- When someone puts a crystal in the hub's fountain, you stay in your hub stage. Your next exit to the hub takes you
  to the newest stage.
- The way back from the crystal cave leads to the hub stage you came from, where the friends you left still are. As
  in the game, the first visit to the cave counts as a crystal, so the hub moves on to its next stage. When nobody's
  left in the stage you came from, the way back leads to the newest stage. Your next exit to the hub from a world or a
  level takes you to the newest stage.
- In the crystal cave, each player who comes with a crystal due has their own flight to the fountain: only their
  glove waits. A player who came with nothing due has no flight, even if a crystal becomes due while they're there.
  If another player puts the last crystal due in first, there's no flight left for you.
- A player who comes into a running level starts a glove's width from where the level put the first player, when
  there's floor there at the same height. Otherwise they start at the same spot.
- Online, the counter where the game shows your lives shows your deaths in this level instead: a death takes no
  life.
- A joiner who leaves vanishes; the game goes on for the others, and someone else can take the place. If the host
  leaves, the game ends: each player's picture stops, with the reason in it, until they leave the online game.
  Start leaves too: a controller has no Esc menu. A Start that was down when the game ended counts once it is let
  go.
- A player who joins a running game waits while their program runs the level's inputs so far. That takes longer
  the longer the level has run.
