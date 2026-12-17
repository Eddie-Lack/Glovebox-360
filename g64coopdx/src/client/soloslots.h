/* Solo's save files, read and written from outside the game (Singleplayer's LEVEL SELECT and CHEATS).
 *
 * Solo keeps the game's EEPROM in a file of its own, eeprom-solo.bin (weemitt/src/port/platform.c). The file holds
 * the EEPROM's 512 bytes as the game writes them on the PC, numbers little-endian:
 *   0x000  the cartridge id (8 bytes). A file with another id is a new save: the game empties every file.
 *   0x0F8  six save files of 0x1C bytes (weemitt's SaveSlot): name (3), unused (1), levels (u32), all garibs (u32),
 *          score (u32), lives (u8), difficulty (u8), hub target (u8), hub level (u8), visited (u32), sound (2 x s16)
 *   0x1A0  eight checksums (u32): one for each file, then the high scores' and the best times'.
 * A file whose checksum is wrong reads as empty, as the game reads it (CheckCRC). An empty file's name starts with 13.
 *
 * File 2 may be CHOSIS, a complete game (g64solo.c). With SINGLEPLAYER's CHOSIS option on, solo makes an empty file 2
 * CHOSIS at its start. These functions treat it the same way: a CHOSIS file, or an empty file 2 with the option on,
 * reads as CHOSIS, with every level done, and CHOSIS is never written. Any other file 2 is a file like the others.
 *
 * Every byte of the file is checked before use: the file is the player's, and may be damaged. */
#ifndef G64_SOLOSLOTS_H
#define G64_SOLOSLOTS_H

#include <stddef.h>
#include <stdint.h>

#include "imsg.h"

#define G64_SLOTS 6
#define G64_SLOTS_SIZE 512
#define G64_SLOT_CHOSIS 1
/* Five bits a world for the six worlds: three levels, the boss and the bonus level. */
#define G64_SLOT_ALL_LEVELS 0x3FFFFFFFu

typedef struct {
    int used;         /* the file has a game */
    char name[8];     /* its name, 3 letters, or CHOSIS */
    g64_progress progress;
    int levels_done;  /* the number of level bits set, 0 to 30 */
} g64_slot_info;

/* Reads the six files from size bytes of a save file (size may be 0: no file). cart is the game's cartridge id (4
 * bytes). chosis is the CHOSIS option: 1 makes an empty file 2 read as CHOSIS. Returns the number of files that have a
 * game. */
int g64_slots_read(const uint8_t *data, size_t size, const char cart[4], int chosis, g64_slot_info out[G64_SLOTS]);

/* Adds the session's progress p to file slot in a whole save file (512 bytes, as g64_slots_read took it): the level
 * bits and the all-garib bits are joined, and the hub's target and level take the larger value. Nothing else in the
 * file changes; the file's checksum is made again. Returns 1 when the file changed, 0 when nothing changed or the file
 * can't take it (CHOSIS, an empty file, a file whose checksum is wrong, a file with another cartridge id). */
int g64_slots_merge(uint8_t data[G64_SLOTS_SIZE], const char cart[4], int slot, const g64_progress *p);

/* Sets file slot's level bits and all-garib bits to levels and garibs (the bits above G64_SLOT_ALL_LEVELS are
 * dropped): practice's save editor. The bits above 29 that the file holds stay. Nothing else in the file changes;
 * the file's checksum is made again. Returns 1 when the file changed, 0 when nothing changed or the file can't take it
 * (as g64_slots_merge). */
int g64_slots_set(uint8_t data[G64_SLOTS_SIZE], const char cart[4], int slot, uint32_t levels, uint32_t garibs);

/* The game's checksum (crc.c, UpdateCRCData): CRC-32 with polynomial 0x04C11DB7, not reflected, starting at 0. */
uint32_t g64_slots_crc(const uint8_t *d, size_t n);

#endif
