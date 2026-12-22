# Swap packs

A swap pack holds a player's own pictures for the game's textures. It is the local tier of the two-tier modding
plan: it changes what one machine draws, and never what the game does. The player's guide is
[guide/Swap-packs.md](guide/Swap-packs.md).

## Why a swap can't change the game's state

- The renderer (weemitt's `src/gfx`) reads the game's memory and never writes it. A swap only changes which OpenGL
  texture the renderer binds for a tile.
- The game's code, the rollback, the hashes and the messages don't know of swaps. No message carries a swap pack, a
  swap's key or a swap's picture.
- The tests without a window (`make mods`, `make regress` and the others) build no renderer, so swaps can't reach
  them. `tests/rom/swaps_window.py` plays a level to its exit online with different swaps on the host and the
  joiner, and checks that the session ends with no desync and no hash mismatch.

## A texture's key

The renderer decodes each texture to RGBA8 as it always has (`gfx_tex.c`). The key is the 64-bit FNV-1a hash of:

1. the width, then the height, each as 4 bytes with the lowest first
2. the decoded texels, row by row from the top, each as red, green, blue and alpha

The key is written as 16 lowercase hexadecimal digits. It depends on the picture only: the same texels give the
same key wherever the game keeps them in memory, and whatever their format on the N64. A texture that the game
animates by rewriting its texels has a key for each step.

## Sizes

A swap's picture is the texture's width and height, each times a power of two (1 keeps the size). The renderer
scales the tile's sampler by the same factors (`gfx_tex_scale_sampler`), as it does for an inset. A picture of
another size is kept but not drawn. The longest side is 4096 pixels, and all pictures together hold at most 512 MiB.

## Files

| File | Read by |
| --- | --- |
| `swaps/NAME/swap.txt` | `g64_swap_info_parse` (`src/client/swappack.c`): `name` (needed), `author`, `version`, `description`. Another key refuses the pack |
| `swaps/NAME/textures/KEY[...].png` | `g64_swap_key_from_name` and `g64_swap_png_decode`: every PNG color type and bit depth, no interlacing |
| `swaps.txt` | `g64_swap_list_parse`: `on NAME` or `off NAME`, first line first |

The pictures of one pack are read in the order of their names, byte by byte. Of two pictures for one key, the
first by name is used, on Linux and Windows alike. A pack higher on the list wins a key over the ones below it. A
folder with no line in `swaps.txt` comes after the listed ones, by name, turned on.

The readers are fuzzed (`make fuzz-swappack`) and tested on Linux and under Wine (`make swappack-unit-windows`).

## Dumping textures

With `GLOVER_TEXTURE_DUMP` set, the program writes each texture that the renderer decodes to `texture-dump` in the
program's folder for settings, once per key, as `KEY.png`. Those pictures come from the player's ROM: they stay on
the player's machine.
