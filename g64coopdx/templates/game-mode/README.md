# Game mode template

A mode is a pack with a script and no level. It plays in the game's own levels.

| File | What it is |
| --- | --- |
| `pack.txt` | The mode's name. A mode has no `level=` line |
| `about.txt` | One line that MODS shows for the mode |
| `script.lua` | Garib Rush: the first player to take 10 garibs wins the level |

1. Make your own pack from this script, in a command prompt in the game's folder:
   `g64pack make packs/my-mode --name "My mode" --script templates/game-mode/script.lua`
2. Write one line about it in `packs/my-mode/about.txt`
3. Play it: MODS, your mode, `PLAY`
4. Change `packs/my-mode/script.lua`, then type `/reload` in the chat. The level starts again with your change

[Your first mod](../../docs/guide/Your-first-mod.md) has every step.
