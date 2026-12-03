# Playtest of v0.3.0

This build adds two things to the online game: the host chooses the level the game starts in, and a Cheats window.
It also fixes the chat: Enter no longer opens the pause menu. Everything from v0.2.0 still works.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.3.0

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM. The host refuses a different one.
- The file `glover-forge-windows.zip` from the release. Both players need the same release.
- A gamepad with two sticks, or a keyboard and mouse.

## Unzip and start

1. Unzip `glover-forge-windows.zip` into a new folder. Keep all its files together.
2. Copy your ROM into that folder and name it `glover.z64`.
3. Double-click `g64coopdx.exe`. The start screen opens.
4. If Windows asks whether to allow the program on networks, allow it.

The game's own help is in the folder too: `README.md` (playing online) and `FORGE.md` (the Forge's design).

## Host and join with a room code

This is the easy way. Nobody needs to open a port.

1. The host opens **HOST GAME**, sets **PLAYERS** to 2, chooses a level on **LEVEL** and presses **START**.
2. The screen shows a room code, such as `F3J7WZ`. The host presses **COPY CODE** and sends it to the friend.
3. The friend opens **JOIN GAME**, types the code on the **CODE** bar (Ctrl+V pastes it) and presses **JOIN**.
4. The game starts when both are in.

If the friend sees "the host has another version", you have different downloads. Both must use the same zip.

If the program says "no answer from the relay", a firewall blocks UDP. Allow the program through the firewall, or try
the direct way below.

## Host and join directly

Use this only if the room code does not work. On the same home network, nothing else is needed. Over the internet,
the host forwards UDP port 27064 on their router. Open a command prompt
in the folder:

```
g64coopdx.exe --rom glover.z64 --host 27064 --players 2
g64coopdx.exe --rom glover.z64 --join HOST-ADDRESS:27064
```

The first line is for the host. The second is for the friend, with the host's internet address in place of
`HOST-ADDRESS`.

## The start level

**HOST GAME**'s bars are now **PLAYERS**, **LEVEL**, **PACK**, **START** and **SOLO**, then the others. **LEVEL**
steps through the hub's stages and the game's levels with Left and Right. Every player starts in that level. A
friend who joins later comes into it too.

With a pack, **START** begins in the **LEVEL** bar's level. Set it to the level the pack replaces to start in the
pack's level. The sample pack replaces Atlantis 1.

## Cheats

Esc, **Online game**, **Cheats**. The host can use everything. The other players see the host's choices, dimmed,
until the host ticks **Cheats for everyone**.

- **Infinite health** and **Unlock all levels** hold in every level, for everyone.
- **Player** chooses who the buttons below act on: **Everyone**, or one player.
- **Refill health**, **Back to checkpoint**.
- **Level** and **Go** send the chosen players to any level. **To my level** and **To the hub** do what they say.
- **Game** is the game's own cheat list. Its cheats hold for everyone in the level where you click them. The spells
  are each player's own.
- A box is dim while the game refuses its cheat, for example a spell during a level's opening or in a boss level.
- **ALL CHEATS OFF!** turns off your level's cheats and the two at the top.

## What to try

1. Host with **LEVEL** set to a level, not the hub. Both players start there.
2. Host the sample pack with **LEVEL** set to Atlantis 1. Both start on Garib Island.
3. Open **Cheats**. Turn on a few of the game's cheats: low gravity, big ball, a spell. The friend sees them too.
4. Send the friend to another level with **Level** and **Go**, then bring them back with **To my level**.
5. Tick **Cheats for everyone**. The friend uses the window too. Untick it: the friend's controls go dim.
6. Use cheats in a boss level and a bonus level.
7. Combine with the Forge: send everyone to a level, then edit it together.
8. Chat a few lines in a row with Y and Enter, and in the Chat window. The game must not pause.
9. Watch the window's title. It must stay at 0 desyncs the whole time.

## Not in this build yet

- Infinite lives, SECRET CHEAT and LEVEL SELECT aren't in the list. They do nothing online.
- A player in the Forge's edit mode isn't sent anywhere until they switch back to play.
- In some boss levels a spell can take hold of one glove and not the other.
- The Cheats window covers the right edge of the picture, where the garib counter is. You can drag it.
- The Windows program has not run on Windows before this playtest.

## Report a problem

Write down:

- What you did, and what happened.
- The level, and whether you used a pad or the keyboard and mouse.
- The desync count from the window's title, if it is not 0.

Then send the log. It is in `%APPDATA%\g64coopdx\Glover`: `g64coopdx-host.log` for the host and
`g64coopdx-join.log` for the friend. Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open the
folder. The logs hold no game data. A new game adds to the end of the log. Say roughly when the problem happened.

A screenshot helps. Put it all in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the
owner.
