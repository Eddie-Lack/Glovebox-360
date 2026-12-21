# Problems and reports

_Back to the [guide](README.md)_

## The window's title

In a game, the title shows:

- Your player number
- How many frames your game runs ahead of the confirmed ones
- Any desyncs
- The level number you're in

### Desyncs should stay at 0!

Every machine checks its game against the host's every 10 frames. A game that differs from the host's is a desync.

If the count goes up, report it, with the logs

## The other gloves jump?

Raise `INPUT DELAY` under `SETTINGS`, `ONLINE`. See _[Settings](Settings.md)_.

For players far apart, the host can start the game from a command prompt with `--deadline 8` or more. See _[Playing online](../playing-online.md)_.

## The picture stops for a moment?

When you go into a level that's already running, your game builds it and plays it up to now. The longer the level has run, the longer it takes.

## Can't connect?

- "the host has another version": download the same release as the host
- "no answer from the relay": see _[Hosting and joining](Hosting-and-joining.md)_
- "your address has 4 open games": close one of your games first

## No sound?

- `g64coopdx-sound.dll` has to be next to `g64coopdx.exe`
- `Esc`, `Settings`, `Audio` says at the top when there's no sound: the library is missing or damaged, or there's no sound device
- The master volume starts at 20%. Raise it in `Esc`, `Settings`, `Audio`. In a game, it's your pause menu's `Settings`, `Audio`

## A pack doesn't load?

`MODS`, the pack, `CHECK` says which check failed. The log says why. See _[The menu](The-menu.md)_.

If a level names something the game doesn't have, the game says so and sends everyone in it back to the hub

## The logs

They're in your own folder:

- Windows: `%APPDATA%\g64coopdx\Glover`
- Linux: `~/.local/share/g64coopdx/Glover`

Paste `%APPDATA%\g64coopdx\Glover` into the Explorer's address bar to open it

| File | Whose |
| --- | --- |
| `g64coopdx-host.log` | The host's |
| `g64coopdx-join.log` | A joiner's |

The logs hold no game data. They're safe to send.

Solo writes no log

## Report a problem

Open an issue on the _[issues page](https://github.com/Eddie-Lack/Glovebox-360/issues)_

Write down:

- What you did, and what happened
- The page, level, pack or mode
- Whether you used a pad or the keyboard and mouse
- The desync count from the window's title, if it isn't 0
- Roughly when it happened

For an online game, add the logs: the host's and the joiner's

A screenshot helps

## Known gaps

- Bosses, the intro and some places the game's code sets don't move when you `/scale`
- With `FIRST PERSON` on, the view can dip into the ground in a cartwheel
- The clones' fingers and legs keep a light-blue color, and so do the legs of the hunter and of a caught player
- The lava of Lava Waves is dull red
- Prop Hunt's objects are only the garib and the level's small platforms
- `EDIT LEVEL` can't open the Wayroom
- `LEVEL SELECT` starts at the level's start. You can only pick a checkpoint you've reached
- The canvas's doors stay shut. It has no exit

---

_[← VR](VR.md)_ · _[Contents](README.md)_
