/* The boss arenas without their bosses, for a pack with bosses=off (pack.h).
 *
 * Every machine makes them from its own ROM at a session's start, as it makes the canvas: no machine sends them. The
 * client puts them after the ROM's bytes in its ROM buffer, and the game loads each in place of the arena's own file
 * (weemitt's G64SetBossFree, LoadLandscapeFile). The game's code for an arena then skips what looks at the boss
 * (G64BossFree in weemitt's g64players.c).
 *
 * The arenas: Atlantis (13), Carnival (18), Pirates (23), Prehistoric (28) and Fortress (33), each stripped by
 * g64_boss_strip (canvas.h), and Space boss 1 (38), which is the canvas (g64_canvas_strip). The control room (39) and
 * the last space boss (40) keep their own files: the control room is a scene that plays for one player, and the game
 * holds every glove in place in the last boss's level.
 *
 * tests/rom/hide.c plays each arena with a pack that has bosses=off. */
#ifndef G64_BOSSFREE_H
#define G64_BOSSFREE_H

#include <stddef.h>
#include <stdint.h>

#define G64_BOSS_ARENAS 6
extern const int g64_boss_arenas[G64_BOSS_ARENAS];

/* The arenas made from a ROM: how many, each one's level, and its offset and size in data. data holds the files one
 * after another, each from an offset that is a multiple of 8. The bytes between them are 0. */
typedef struct {
    int count;
    int level[G64_BOSS_ARENAS];
    size_t at[G64_BOSS_ARENAS], size[G64_BOSS_ARENAS];
    uint8_t *data;
    size_t dataSize;
} g64_boss_free;

/* Makes every arena but skip (a pack's own level, which wins, or -1) from a ROM. Returns NULL, or a message with *out
 * empty. g64_boss_free_release frees data. */
const char *g64_boss_free_make(const uint8_t *rom, size_t romSize, int skip, g64_boss_free *out);
void g64_boss_free_release(g64_boss_free *b);

#endif
