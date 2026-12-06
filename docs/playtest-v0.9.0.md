# Playtest of v0.9.0

This build adds 19 extra game modes. They come in a separate download, the "+mods" build. The normal build is the
same as v0.8.0 apart from the game code, so v0.9.0 can't play online with v0.8.0. The guide for v0.8.0
(playtest-v0.8.0.md) describes the rest.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.9.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows-mods.zip` from the release. Everyone in a game needs the same build: all on the
  +mods build, or all on the normal one.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows-mods.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The menu opens.
4. If Windows asks whether to allow the program on networks, allow it.

Each mode is a pack. The host picks it in **HOST GAME**, on the **PACK** bar. `README.md` in the folder describes
each mode under "Extra game modes".

## The modes

| Mode | What it does |
| --- | --- |
| Hunter 1 to 6 | A hunter comes out far away after 5 seconds and chases the nearest player. Its touch catches you. 1 trails behind on your path; 6 flies through walls |
| Horror | First Person (Steady) with a level 5 hunter, in black fog |
| Hide and Seek | The seeker's screen is black for 45 seconds while the others hide. A touch finds a hider, who then seeks too |
| Prop Hunt | Hide and Seek where you look like a level object. D-Up picks another object; D-Down holds you still |
| Tag | A touch passes "it" on. After 3 minutes, whoever was "it" longest loses |
| Tethered | Players are tied in a chain. A glove that goes too far is pulled back |
| Hot Potato | One player's ball glows red and a timer runs. Touch another player to pass it on. Don't hold it at the end |
| Garib Race | The most garibs in 3 minutes wins. Touch a player to steal one |
| One Hit | Any damage sends you to the level's start. Checkpoints don't work |
| Ball Only | You can't let go of your ball. 3 seconds without it costs a life |
| Lava Waves | Lava rises and falls in waves and climbs toward the exit |
| Hot Floor | Standing in one spot for 2 seconds hurts |
| Shrinking World | Every minute the level starts again 10% smaller. The last player standing wins |
| Chaos | A new effect every 30 seconds: low gravity, a reversed stick, first person, fast enemies, a slippery floor or a big glove |

Hide and Seek, Prop Hunt, Tag and Tethered need at least 2 players.

## What to try

1. Play each mode at least once with a friend. Say which are fun, which are too easy or too hard, and what you'd
   change.
2. Try Hunter 1, 3 and 6 alone and online. Each should feel harder than the one before.
3. In Horror, check the hunter can be seen coming, and that the screen never fills with red.
4. In Hide and Seek, the seeker must not see anything while the others hide.
5. Watch the window's title: it must stay at 0 desyncs.

## Not in this build yet

- The hunter's legs, and the legs of a caught player, keep a light-blue color.
- The hunter's exit needs every garib, also those that only puzzles give out.
- Prop Hunt's objects are the garib and the level's small platforms.
- In Hot Potato, two gloves that stand on each other pass the potato back and forth every 2 seconds.
- The lava draws dull red rather than bright orange.
- The level's size changes only when it starts again, so Shrinking World shrinks at each restart.
- The other gaps of v0.8.0 are still there.

## Report a problem

Write down:

- What you did, and what happened.
- The mode, the level, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

For an online game, send the log too. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. Say roughly when the problem happened.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
