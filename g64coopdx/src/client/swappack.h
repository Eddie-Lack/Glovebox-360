/* Swap packs: a player's own pictures in place of the game's textures, on this machine only (docs/swap-packs.md).
 *
 * A swap pack is a folder in the swaps folder of the program's folder for settings:
 *   swap.txt                  lines of key=value: name= (needed), author=, version=, description=
 *   textures/KEY[...].png     a picture for the texture whose key is KEY, 16 hexadecimal digits (gfx.h)
 * The list of swap packs and their order is swaps.txt in the program's folder for settings: a line "on NAME" or
 * "off NAME" for each pack's folder, the first line first. A texture that two packs replace shows the picture of
 * the pack higher on the list.
 *
 * A swap pack never leaves the machine: no message carries one, and the game's state doesn't depend on one.
 *
 * The readers here take bytes that anyone may have written, and never read or write outside them
 * (tests/fuzz/swappack_fuzz.c). */
#ifndef G64_SWAPPACK_H
#define G64_SWAPPACK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_SWAP_INFO_MAX 4096          /* the largest swap.txt */
#define G64_SWAP_LIST_MAX 16384         /* the largest swaps.txt */
#define G64_SWAP_PNG_MAX (32u << 20)    /* the largest picture file */
#define G64_SWAP_SIDE_MAX 4096          /* the longest side of a picture */
#define G64_SWAP_PACKS 64               /* the most swap packs on the list */
#define G64_SWAP_FOLDER_MAX 64          /* the longest folder name, with its end */

typedef struct {
    char name[33];
    char author[33];
    char version[17];
    char description[161];
} g64_swap_info;

/* Reads swap.txt. Returns 0, or -1 with the reason in why: a line that isn't key=value, a key it doesn't know, a
   value too long, a control character, or no name. */
int g64_swap_info_parse(const uint8_t *text, size_t n, g64_swap_info *info, char *why, size_t whySize);

/* The key that a picture's file name gives: 16 hexadecimal digits, then nothing or one of "-", "_", " ", ".",
   and the name ends in ".png" (in any case). Returns 1 with the key, or 0. */
int g64_swap_key_from_name(const char *name, uint64_t *key);

typedef struct {
    char folder[G64_SWAP_FOLDER_MAX];
    int on;
} g64_swap_choice;

/* Reads swaps.txt into at most max choices. Lines it can't read, folder names that g64_pack_folder_name_ok refuses,
   and a folder named again are left out. Returns the number of choices. */
int g64_swap_list_parse(const uint8_t *text, size_t n, g64_swap_choice *out, int max);
/* Writes the choices as swaps.txt into out. Returns the length, or 0 when it doesn't fit. */
size_t g64_swap_list_write(const g64_swap_choice *c, int count, char *out, size_t size);

/* Decodes a PNG file to RGBA8, rows from the top (red first in each pixel). It takes every color type and bit
   depth of the PNG standard, and no interlacing. Returns 0 with *rgba from malloc, or -1 with the reason in why. */
int g64_swap_png_decode(const uint8_t *data, size_t n, uint8_t **rgba, int *w, int *h, char *why, size_t whySize);
/* Encodes RGBA8, rows from the top, as a PNG file. Returns 0 with *out from malloc, or -1. */
int g64_swap_png_encode(const uint8_t *rgba, int w, int h, uint8_t **out, size_t *n);

#ifdef __cplusplus
}
#endif

#endif
