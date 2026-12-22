# Swap packs

_Back to the [guide](README.md)_

A swap pack puts your own pictures in place of the game's textures

It changes what your own window shows, and nothing else. The other players see their own swaps, or the game as it is. A game with different swaps on each machine plays the same

The game never sends a swap pack to another player

## Where they go

In `swaps` in your own folder (see _[Your own folder](Getting-started.md#your-own-folder)_), one folder for each pack:

    swaps/
      shiny-glove/
        swap.txt
        textures/
          3b10367fa938c6de.png
          7732cc53bc81b31c-grass.png

The game makes the `swaps` folder at its first start

## swap.txt

Lines of `key=value`. Only `name` is needed

| Key | What it holds |
| --- | --- |
| `name` | The pack's name on the menu, up to 32 characters |
| `author` | Who made it, up to 32 characters |
| `version` | Up to 16 characters |
| `description` | A sentence or two, up to 160 characters |

A line with another key, or a pack without `swap.txt`, shows gray on the menu and isn't used

## The pictures

Each picture is a PNG file in `textures`. Its name starts with the key of the texture it replaces: 16 digits and letters `a` to `f`

After the key, the name may go on after `-`, `_`, a space or `.`, such as `7732cc53bc81b31c-grass.png`

A picture is the texture's size, or that size times 2, 4, 8 and so on, up to 4096 pixels on a side. A picture of another size isn't used

Transparent pixels stay transparent where the game draws the texture with transparency

### Find a texture's key

Start the game with `GLOVER_TEXTURE_DUMP` set:

- Windows: in a command prompt in the game's folder, `set GLOVER_TEXTURE_DUMP=1`, then start the game from the same prompt
- Linux: `GLOVER_TEXTURE_DUMP=1 ./g64coopdx`

Each texture the game draws goes in `texture-dump` in your own folder, as a PNG named by its key. Play the levels you want, then copy the textures you want to change into your pack's `textures` and edit them

A texture the game animates, such as water, is a new texture in each step. Each step has its own key

### Pictures from your ROM never travel!

The textures in `texture-dump` come from your ROM. Keep them, and pictures made from them, on your own machine

## On the menu

`MODS`, then `SWAPS`. See _[SWAPS](The-menu.md#swaps)_

A texture that two packs replace shows the picture of the pack higher on the list

---

_[← Making packs](Making-packs.md)_ · _[Contents](README.md)_ · _[VR →](VR.md)_
