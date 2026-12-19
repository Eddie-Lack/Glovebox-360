/* The Non-stop mode's super-wayroom (docs/non-stop.md).
 *
 * Every machine makes the super-wayroom from its own ROM at the session's start, as it makes the canvas (canvas.h).
 * No machine sends it, and it is never saved. It takes the crystal cave's place (level 8) in a session whose pack
 * has nonstop= (pack.h). It holds:
 *   - the cave's own file at its own place: the fountain, the crystals' pedestals, the water, the scene of the
 *     game's ending. Its first gate and its way out to the hub are left out;
 *   - six copies of the wayroom's (level 42) landscape and platforms in a row beside the cave, one for each world,
 *     Atlantis farthest and Space nearest. Each copy's tags move to G64_NONSTOP_TAG(world, tag). Its doors lead to
 *     its world's levels through exit types G64_NONSTOP_EXIT(world, slot). Its first gate, its way back to the hub,
 *     its puzzles and its lights are left out. In each copy the wayroom's own objects (object bank 67) have new ids,
 *     G64_NONSTOP_ID(world, id): the game loads bank 67 once for each world, with that world's textures
 *     (weemitt's g64nonstop.c);
 *   - in each copy, a few pieces of scenery from its world's first level, made to fit (props);
 *   - a wide walk along the six copies' doorways and a bridge from its end into the cave;
 *   - seven gates first in the file: one in each copy where the players arrive, and one at the bridge.
 *
 * Pure functions: no game, no network, no clock. tests/rom/nonstop.c plays the level, and
 * tests/fuzz/nonstop_fuzz.c feeds g64_nonstop_build random bytes. */
#ifndef G64_NONSTOP_H
#define G64_NONSTOP_H

#include <stddef.h>
#include <stdint.h>

#include "pack.h"

/* The level the super-wayroom takes the place of: enum Level's CAVE. */
#define G64_NONSTOP_LEVEL 8
/* The worlds, 1 (Atlantis) to 6 (Space), and the levels a door of a world's copy leads to: slot 0 to 4 for level 1,
   level 2, level 3, the boss and the bonus level. */
#define G64_NONSTOP_WORLDS 6
#define G64_NONSTOP_EXIT(world, slot) (40 + 5 * ((world) - 1) + (slot))
#define G64_NONSTOP_TAG(world, tag) (100 + 30 * (world) + (tag))
#define G64_NONSTOP_ID(world, id) ((uint32_t)(id) ^ (0x9E3779B9u * (uint32_t)(world)))
/* The portraits over the doors: one for each door, 5 in each world's copy (weemitt's G64NonStopPortraits). */
#define G64_NONSTOP_PORTRAITS (5 * G64_NONSTOP_WORLDS)
/* The gates: gate 1 to 6 in each world's copy, gate 7 on the bridge. */
#define G64_NONSTOP_GATES 7
/* The wayroom's own object bank, and the most props in one copy. */
#define G64_NONSTOP_WAY_BANK 67
#define G64_NONSTOP_PROPS 4

/* Where things are, in the game's units. A world's copy stands at x = G64_NONSTOP_COPY_X(world) and z =
   G64_NONSTOP_COPY_Z: its doorway then lines up with the cave's. */
#define G64_NONSTOP_COPY_STEP 1400.0f
#define G64_NONSTOP_COPY_X(world) (-G64_NONSTOP_COPY_STEP * (float)(G64_NONSTOP_WORLDS + 1 - (world)))
#define G64_NONSTOP_COPY_Z 391.0f
/* Gate 7, on the walk in front of the cave's way in. */
#define G64_NONSTOP_BRIDGE_X 5.0f
#define G64_NONSTOP_BRIDGE_Z 1040.0f

/* A prop: an object of the world's first level that the copy shows, by id, with its radius. */
typedef struct {
    uint32_t id;
    float radius;
} g64_nonstop_prop;

/* What the build needs from the ROM: the cave's and the wayroom's files, and for each world up to
   G64_NONSTOP_PROPS props. way_bank says whether an id is one of bank 67's own (and of no bank the cave's level
   loads before it): those get new ids in the copies. */
typedef struct {
    const uint8_t *cave;
    size_t caveSize;
    const uint8_t *way;
    size_t waySize;
    g64_nonstop_prop props[G64_NONSTOP_WORLDS][G64_NONSTOP_PROPS];
    int numProps[G64_NONSTOP_WORLDS];
    int (*way_bank)(void *user, uint32_t id);
    void *user;
} g64_nonstop_parts;

/* Builds the super-wayroom. Returns NULL, with the file in *out (the caller frees it); or a message, and *out is
   NULL. The result passes the structure check (levcheck.h). Every byte of the parts is untrusted. */
const char *g64_nonstop_build(const g64_nonstop_parts *parts, uint8_t **out, size_t *outSize);

/* The same from a ROM: the files, the ids of bank 67 and the props come from the ROM's banks, which has (the
   index of the ROM's banks, rombanks.h) and rom give. */
const char *g64_nonstop_level(const uint8_t *rom, size_t romSize, g64_bank_has_fn has, void *user, uint8_t **out,
                              size_t *outSize);

/* The white flash over a move online (netplay.c): its alpha on the next drawn frame, from its alpha now. While cover
   is 1 (the player has gone through the exit, or the move waits) it rises by G64_NONSTOP_FLASH_IN a frame up to
   G64_NONSTOP_FLASH_PEAK; then it falls by G64_NONSTOP_FLASH_OUT a frame to 0. */
#define G64_NONSTOP_FLASH_PEAK 200
#define G64_NONSTOP_FLASH_IN 70
#define G64_NONSTOP_FLASH_OUT 20
int g64_nonstop_flash_step(int alpha, int cover);
/* Whether the flash starts for player me (netplay.c): 1 when me has no glove in the level, or a player has gone
   through an exit. inLevel and through have a bit for each player with a glove in the level and for each who has gone
   through an exit in its last frame. Every player moves with the first one through an exit, so any player's exit
   starts it. With the option EACH PLAYER FINISHES (alone) only me's own exit does. */
int g64_nonstop_flash_gone(int alone, int me, unsigned inLevel, unsigned through);

#endif
