# Swap packs

A swap pack holds a player's own pictures for the game's textures, and their own sounds for its effects and songs.
It is the local tier of the two-tier modding plan: it changes what one machine draws and plays, and never what the
game does. The player's guide is [guide/Swap-packs.md](guide/Swap-packs.md).

## Why a swap can't change the game's state

- The renderer (weemitt's `src/gfx`) reads the game's memory and never writes it. A swap only changes which OpenGL
  texture the renderer binds for a tile.
- The sound output (`src/client/soundout.c`) gets what to play from the reader of the game's sound table, which
  never changes the game. A swapped effect or song goes to a mixer of its own (`src/client/soundswap.c`) in place of
  the sound player. The game asks for the same sounds either way.
- The game's code, the rollback, the hashes and the messages don't know of swaps. No message carries a swap pack, a
  swap's key or a swap's picture.
- The tests without a window (`make mods`, `make regress` and the others) build no renderer, so swaps can't reach
  them. `tests/rom/swaps_window.py` plays a level to its exit online with different swaps on the host and the
  joiner, pictures and sounds, and checks that the session ends with no desync and no hash mismatch.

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

## Sounds

A sound's number is the game's: the effect number that the sound player's `MusStartEffect2` takes (0 to 1023), or
the song number of `PrepareSong` (1 to 255). The mixer plays up to 32 effects and one song, resampled to the
device's rate with the game's volume (128 is the sound's own), pan (0 to 255, 128 the middle) and pitch (128 the
sound's own, 10 a semitone). With every voice busy, the effect nearest its end makes room. A swapped song stops
the sound player's song, and the sound player's song comes back when the game asks for a song without a swap.
All sounds together hold at most 512 MiB.

With `GLOVER_SOUND_LOG` set, the program prints each effect and song number once, as the game first asks for it.

## Files

| File | Read by |
| --- | --- |
| `swaps/NAME/swap.txt` | `g64_swap_info_parse` (`src/client/swappack.c`): `name` (needed), `author`, `version`, `description`. Another key refuses the pack |
| `swaps/NAME/textures/KEY[...].png` | `g64_swap_key_from_name` and `g64_swap_png_decode`: every PNG color type and bit depth, no interlacing |
| `swaps/NAME/sounds/NUMBER[-...].wav`, `swaps/NAME/music/NUMBER[-...].wav` | `g64_sound_name` and `g64_wav_decode` (`src/client/soundswap.c`): PCM of 8, 16 or 24 bits, 1 or 2 channels, 4000 to 96000 Hz. A name that ends in `-loop.wav` loops |
| `swaps.txt` | `g64_swap_list_parse`: `on NAME` or `off NAME`, first line first |

The pictures and sounds of one pack are read in the order of their names, byte by byte. Of two files for one key
or number, the first by name is used, on Linux and Windows alike. A pack higher on the list wins a key over the ones below it. A
folder with no line in `swaps.txt` comes after the listed ones, by name, turned on.

The readers are fuzzed (`make fuzz-swappack`, `make fuzz-soundswap`) and tested on Linux and under Wine
(`make swappack-unit-windows`, `make soundswap-unit-windows`).

## Dumping textures

With `GLOVER_TEXTURE_DUMP` set, the program writes each texture that the renderer decodes to `texture-dump` in the
program's folder for settings, once per key, as `KEY.png`. Those pictures come from the player's ROM: they stay on
the player's machine.
