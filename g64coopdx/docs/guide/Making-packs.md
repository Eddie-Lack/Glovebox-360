# Making packs

_Back to the [guide](README.md)_

A pack is a folder. It holds a custom level, a script, or both.

- A level pack takes the place of one of the game's levels. Any level: a hub, a boss, a bonus level or a scene too
- A mode is a pack with a script and no level. It plays in the game's own levels

A pack holds no game data. Each player's game takes the models and textures from their own ROM.

## What's in a pack

| File | What it is |
| --- | --- |
| `pack.txt` | The pack's name and level |
| `level.lev` | The level, as Glovebox saves it |
| `script.lua` | A script, if it has one |
| `models.bin` | Your own models, if it has any |

## The easy ways

- Save a level from _[the level editor](The-level-editor.md)_. It writes the pack for you
- In Glovebox, `Export level pack` in the `Export patch` dialog writes a pack, with a `models.bin` when the level needs one

## With g64pack

`g64pack` comes with the game. Run it from a command prompt in the game's folder.

On Linux, write `./g64pack`

1. Edit a level in Glovebox
2. Get it out of Glovebox: the `.lev` button saves it as a `.lev` file. Or build a ROM with it
3. Find the level's number: `g64pack levels` lists them. Atlantis 1 is 10
4. Make the pack:

```
g64pack make MyLevel --name "My level" --level 10 --lev mylevel.lev
g64pack make MyLevel --name "My level" --level 10 --rom built.z64
```

- `--script script.lua` adds a script
- `--models FILE` adds a `models.bin` that Glovebox wrote
- `--rom` takes a ROM that Glovebox built. It refuses the game's own ROM

A mode, with no level:

```
g64pack make MyMode --name "My mode" --script script.lua
```

### Check it

`g64pack check MyLevel` reads the pack as the game does and prints its id

Two players have the same pack when their ids are the same

`g64pack check MyLevel --rom glover.z64` also says whether a host can send it to other players

`MODS`, the pack, `CHECK` runs the same checks in the game

## pack.txt

```
format=1
name=My first level
level=10
```

| Line | What it is |
| --- | --- |
| `format=1` | Always 1 |
| `name=` | The pack's name, 1 to 32 plain characters |
| `level=` | The level it takes the place of. A mode has none |
| `author=` | Who made the pack, up to 32 plain characters |
| `version=` | The pack's own version, up to 16 characters: digits, letters, `.`, `+` and `-` |
| `description=` | What the pack is, up to 120 plain characters |
| `type=` | `shared` or `local`. A host never sends a `local` pack. Without the line, a pack is `shared` |
| `api=` | The version of the script calls the pack was made for. It's `2` in this game, and `1` in v0.19.0. An older game refuses the pack and doesn't run a script with calls it lacks |
| `start=` | A mode only: the level `LEVEL` moves to when the host chooses it, and the level chosen first when you play it alone. `start=10` is Atlantis 1 |

### Don't edit pack.txt by hand!

The pack's id comes from the files' exact bytes, and the game reads only the lines `g64pack` writes

Windows line ends break it. Change a name with `g64pack make`.

The lines from `author=` to `api=` are optional. `g64pack make` writes each one you ask for:

```
g64pack make MyMode --name "My mode" --script script.lua --author "Your name" --version 1.0 --description "A race for garibs" --api 2
```

Add `--type local` for a pack that stays on your computer

`g64pack check` shows them

Each one changes the pack's id, like any change to `pack.txt`. Players with an older copy of your pack download the new one

`g64pack make` doesn't write a `start=` line. The modes that come with the game have one. The format is in _[the level pack](../discovery/level-pack.md)_.

## Scripts

A script is Lua. It runs in every level of the game, not only the pack's own.

It can read the players, move, hurt and heal a glove, show text, draw random numbers, and keep values from level to level

`g64pack make` and `g64pack check` say where a script's text is wrong

A script that stops with an error stays stopped for that game. The chat shows why, with the file and the line. When you play alone, `/reload` in the chat reads the script again. See _[Your first mod](Your-first-mod.md)_

_[Scripts](../scripts.md)_ says how a script runs. _[The script reference](../script-reference.md)_ has every call and limit

## Models

A level can use models you imported into Glovebox, and objects of other levels

- The pack holds your own models in `models.bin`, up to 4 MB
- For objects of another level, it names that level's banks (blocks of the ROM). Each player's game loads them from their own ROM
- A pack names at most 4 texture banks and 4 object banks of the game

A pack can't yet hold a level that needs Glovebox's game mod: rotation and scale on enemies, platforms, pick-ups and water, or the extra level slots. Glovebox says when a level needs it.

## Share it

Send the whole folder: `pack.txt`, `level.lev`, and `script.lua`, `models.bin` and `about.txt` when it has them

Or send one file: `g64pack zip MyLevel MyLevel.zip` writes the pack as a ZIP file. The game reads it as it reads the folder

Or host with it: players without it download it when they join

### A pack made from a level of your ROM never travels!

A pack whose level is one of the game's levels, unchanged or saved from the Forge, holds game data. It only plays on your computer.

## More

- _[The level pack](../discovery/level-pack.md)_: the format
- _[Scripts](../scripts.md)_: writing a script
- _[Playing online](../playing-online.md)_: the full reference, with the command line

---

_[← Your first mod](Your-first-mod.md)_ · _[Contents](README.md)_ · _[Swap packs →](Swap-packs.md)_
