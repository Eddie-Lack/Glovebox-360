/* The Archipelago save (docs/archipelago.md, "The save data"): what a run keeps between plays, apart from the game's
 * own save file. One file for each seed and slot, in the program's archipelago/ folder.
 *
 * The file is little-endian:
 *   "G64APSV1" (8 bytes), version (u32, 1),
 *   seed, slot and server (each a u16 length and that many bytes, at most AP_SAVE_TEXT),
 *   items applied (u32): the received items whose one-time effects the game has had,
 *   goal (u8),
 *   the checked locations (AP_LOCATIONS / 8 bytes),
 *   a CRC-32 of everything before it (u32).
 * The reader checks every length and the CRC. A damaged file is refused, never half read. */
#ifndef APSAVE_H
#define APSAVE_H

#include <stddef.h>
#include <stdint.h>

#include "approto.h"

#define AP_SAVE_TEXT 128
#define AP_SAVE_MAX (8 + 4 + 3 * (2 + AP_SAVE_TEXT) + 4 + 1 + AP_LOCATIONS / 8 + 4)

typedef struct ApSave {
    char seed[AP_SAVE_TEXT + 1];
    char slot[AP_SAVE_TEXT + 1];
    char server[AP_SAVE_TEXT + 1];
    uint32_t itemsApplied;
    uint8_t goal;
    uint8_t checked[AP_LOCATIONS / 8];
} ApSave;

/* Writes the save into out. Returns its length, or -1 when cap is too small or a text is too long. */
int ap_save_write(const ApSave *s, uint8_t *out, size_t cap);
/* Reads a save. Returns 0, or -1 for a file that is damaged or not a save. */
int ap_save_read(ApSave *s, const uint8_t *in, size_t len);
/* The file's name for a seed and a slot, without its folder: letters, digits and '-' only, with a hash of both.
   Returns 0, or -1 when cap is too small. */
int ap_save_name(const char *seed, const char *slot, char *out, size_t cap);

#endif
