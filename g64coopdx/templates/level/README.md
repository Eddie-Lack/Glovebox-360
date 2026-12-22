# Level template

A level pack takes the place of one of the game's levels. This one is a copy of the sample pack Garib Island. It
takes the place of Atlantis 1, level 10.

| File | What it is |
| --- | --- |
| `pack.txt` | The pack's name and the level it replaces |
| `about.txt` | One line that MODS shows for the pack |
| `level.xml` | The level's source for Glovebox, the level editor |
| `level.lev` | The level file that Glovebox made from `level.xml` |
| `models.bin` | The raft's model, and the numbers of the bell's banks in your ROM |
| `models/make_raft.py` | Draws the raft from scratch and writes `models/raft.gltf` |
| `script.lua` | Counts each player's garibs and says who reaches the exit first |

`models.bin` holds no data from the game. The bell comes from each player's own ROM.

## Make it yours

1. Copy this folder and name the copy, such as `my-level`
2. Open `level.xml` in Glovebox and change the level
3. In Glovebox, `Export level pack` in the `Export patch` dialog writes `pack.txt`, `level.lev` and `models.bin`
   into your folder
4. Check it with your ROM: `g64pack check my-level --rom glover.z64`
5. Put the folder in `packs` in your own folder and play it: MODS, your pack, `PLAY`

Change `script.lua` while you play, then type `/reload` in the chat. The level starts again with your change.

[Your first mod](../../docs/guide/Your-first-mod.md) has every step. [Garib Island's
README](../../packs/garib-island/README.md) says how the raft was made.
