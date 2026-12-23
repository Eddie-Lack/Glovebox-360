# Your first mod

_Back to the [guide](README.md)_

This page goes from an idea to a mod that your friends play. You need the game, your own ROM, and a text editor.

## 1. Choose the kind of mod

| Your idea | The kind of mod | It reaches |
| --- | --- | --- |
| New rules in the game's own levels, such as a race for garibs | A mode: a script with no level | Every player. The host sends it |
| A level of your own | A level pack: a level, and a script if you want one | Every player. The host sends it |
| Your own pictures, sounds, music or models | A swap pack | Your own computer only |

A mode is the quickest start. This page makes one. The other two kinds follow the same steps.

## 2. Start from a template

The game's folder has `templates`, with one folder for each kind:

| Template | What you get |
| --- | --- |
| `templates/game-mode` | Garib Rush: the first player to take 10 garibs wins the level |
| `templates/level` | An island in the place of Atlantis 1, with a script and a raft |
| `templates/texture-pack` | An empty swap pack |

Make your mode from the template's script. In a command prompt in the game's folder:

```
g64pack make packs/my-mode --name "My mode" --script templates/game-mode/script.lua
```

On Linux, write `./g64pack`. The name is 1 to 32 plain characters.

`g64pack` writes the folder `packs/my-mode`, with `pack.txt` and a copy of the script. The game finds packs in
`packs` next to the program. The download has that folder. Make it first if your game's folder has none.

## 3. Say what it is

Make a text file `about.txt` in `packs/my-mode`, and write one line about your mode in it. MODS shows it.

To change the name later, run `g64pack make` again with the new name and your own script:

```
g64pack make packs/my-mode --name "Garib Rush" --script packs/my-mode/script.lua
```

`g64pack make` can also write who made the mode and its version into `pack.txt`:

```
g64pack make packs/my-mode --name "Garib Rush" --script packs/my-mode/script.lua --author "Your name" --version 1.0 --api 2
```

`--api 2` says the script was written for this game's script calls. A game with fewer calls refuses the pack. _[Making packs](Making-packs.md#packtxt)_ has every option

Don't change `pack.txt` by hand. See _[Making packs](Making-packs.md#packtxt)_.

## 4. Play it alone

1. Start the game
2. `MODS`, then your mode
3. `PLAY`, then a level

The mode's text shows at the top of the picture.

## 5. Change it while you play

1. Leave the game running
2. Open `packs/my-mode/script.lua` and change it. For example, change `"GARIBS "` on line 56 to `"MINE "`
3. Save the file
4. In the game, press `Y`, type `/reload` and press `Enter`

The chat says `Scripts reloaded`, and the level starts again with your change.

`/reload` works only when you play alone. With other players, the chat says `Reload refused`.

## 6. When the script stops

A script that fails stops. The chat names the pack, the file and the line:

```
My mode: on_frame failed: script.lua:56: attempt to concatenate a nil value
```

Here the problem is on line 56. Fix it, save, and type `/reload` again. The log has the same line.

## 7. Find the calls

_[The script reference](../script-reference.md)_ lists every call a script can make, every event, and every
limit. The game's code makes that page, so it always matches the game.

_[Scripts](../scripts.md)_ says how a script runs, with examples.

## 8. Check it

`MODS`, your mode, `CHECK` runs the checks a host runs. It says `OK`, or which check failed.

`g64pack` runs the same checks from a command prompt in the game's folder. It prints the pack's name and id, or
ends with what's wrong:

```
g64pack check packs/my-mode
```

## 9. Share it

Make one file of your mod:

```
g64pack zip packs/my-mode my-mode.zip
```

Send `my-mode.zip` to your friends. Each one puts it in `packs` in their own folder. The game reads it as it reads
the folder.

Or host a game with it. Players who don't have it download it when they join. See _[Hosting and
joining](Hosting-and-joining.md)_.

### Don't put game data in a mod!

A mod holds only what you made. Each player's game takes Glover's models, pictures and sounds from their own ROM.
A pack made from a level of your ROM only plays on your computer.

## Next

- _[Making packs](Making-packs.md)_: level packs and `g64pack make`
- _[Swap packs](Swap-packs.md)_: your own pictures, sounds, music and models
- _[The level editor](The-level-editor.md)_: edit a level while it runs

---

_[← The level editor](The-level-editor.md)_ · _[Contents](README.md)_ · _[Making packs →](Making-packs.md)_
