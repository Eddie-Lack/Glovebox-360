/* Glod's save file, glod.sav (docs/podrace/plan.md, section 13): its four slots, read from and written to bytes.
 *
 * The file, numbers little-endian:
 *   0   "GLOD"
 *   4   the version (u16, 2), the number of slots (u16, 4)
 *   8   each slot: its length (u32), its checksum (u32, FNV-1a of its bytes), then its bytes
 * A slot's bytes are G64_PODSAVE_SLOT long in this version (the layout is in podsave.c). A version 1 file reads with
 * no bags taken. A slot whose length,
 * checksum or any value is wrong reads as empty. The other slots stay.
 *
 * The file is the player's, and may be damaged: every byte is checked before use. tests/fuzz/podsave_fuzz.c fuzzes
 * the reader. */
#ifndef G64_PODSAVE_H
#define G64_PODSAVE_H

#include <stddef.h>
#include <stdint.h>

#include "podecon.h"

#define G64_PODSAVE_SLOTS 4
#define G64_PODSAVE_NAME 12   /* letters, digits and spaces, without an end */
#define G64_PODSAVE_MONEY_MAX 9999999
#define G64_PODSAVE_SLOT 263  /* a slot's bytes in version 2 */
#define G64_PODSAVE_SLOT_V1 262 /* in version 1, which had no bags */
#define G64_PODSAVE_SIZE (8 + G64_PODSAVE_SLOTS * (8 + G64_PODSAVE_SLOT))
#define G64_PODSAVE_TIME_MAX (20 * 60 * 30) /* a best time is at most 30 minutes of frames */

typedef struct {
    int32_t used;
    char name[G64_PODSAVE_NAME + 1];
    int32_t money;
    uint32_t open;                    /* the open racers, as bits of the 24 */
    int32_t racer;                    /* the chosen racer, 0 to 23, an open one */
    G64PEPart parts[G64PE_LINES];
    int32_t helpers;                  /* 0 to 4 */
    G64PEProgress progress;           /* the circuits' best places at each difficulty, 0 to 12 */
    int32_t diff, circuit, race;      /* the tournament now: its difficulty, circuit and next race */
    int32_t split;                    /* the prize split, G64PE_SHARE and the others */
    int32_t points[G64PR_RACERS];     /* the circuit's points so far, 0 to 200 each */
    int32_t last[G64PR_RACERS];       /* each racer's place in the circuit's last race, 0 for none, 1 to 12 */
    uint32_t junkSeed;                /* the junkyard's parts come from it */
    uint32_t junkSold;                /* the junkyard's parts sold since, as bits */
    int32_t best[G64PE_LEVELS];       /* the best time on each track in frames, 0 for none */
    int32_t bestRacer[G64PE_LEVELS];  /* the racer of each best time */
    uint32_t codes;                   /* the codes found, as bits */
    int32_t camera, units, map;       /* the options: 0 or 1 each, map 0 to 2 */
    uint32_t bags;                    /* the hidden garib bags taken in this circuit, as bits of its races */
} G64PodSlot;

/* A new slot with this name (it is cleaned to letters, digits and spaces): the money to start, the open racers,
   Glover, stock parts. */
void g64_podsave_new(G64PodSlot *s, const char *name);

/* 1 when every value of the slot is in range. */
int g64_podsave_valid(const G64PodSlot *s);

/* Writes the four slots: G64_PODSAVE_SIZE bytes into out (max at least that). Returns the bytes written, 0 when max
   is too small. An empty slot is written as zero bytes with its checksum. */
size_t g64_podsave_write(const G64PodSlot slots[G64_PODSAVE_SLOTS], uint8_t *out, size_t max);

/* Reads size bytes of a save file into the four slots. A slot that is damaged, or a file that is too short, reads
   as empty. Returns the number of slots in use. */
int g64_podsave_read(const uint8_t *data, size_t size, G64PodSlot slots[G64_PODSAVE_SLOTS]);

#endif
