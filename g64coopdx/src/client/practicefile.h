/* Practice's files (docs/console-faithful.md, milestone 10): the best times and the ghosts. Pure functions: no game,
 * no file system. netplay.c reads and writes the files in the settings folder, next to settings.ini. They hold the
 * player's own times and paths: no data from the ROM. The fuzz target (tests/fuzz/practicefile_fuzz.c) feeds the
 * parsers random bytes.
 *
 * A level is the game's level number (0 to G64_PRACTICE_LEVELS - 1) and a pack: the pack's name, or "" for the game's
 * own levels. A pack's level never takes the time or the ghost of the game's level with the same number.
 *
 * The best times file (practice-times.txt) is text, one line for each level that has a time:
 *     LEVEL FRAMES PACK
 * LEVEL and FRAMES are decimal. FRAMES is the in-game timer at the level's end, in game frames (20 a second). PACK is
 * the rest of the line: printable ASCII, at most G64_PRACTICE_PACK - 1 characters, and may be empty. Lines that start
 * with # are notes. A line that breaks a rule is left out; the others still count.
 *
 * A ghost file (practice-ghost-LEVEL-HASH.bin, HASH from the pack's name) holds the glove's place on each frame of a
 * run, numbers little-endian:
 *     "G64GHOST" (8 bytes), version (u32, 1), level (u32), time in frames (u32), count (u32), pack's length (u8),
 *     the pack's name, then count places of three f32 (x, y, z)
 * Place n is the glove's place after n frames of the level. Every number is checked, and a place must be finite. */
#ifndef G64_PRACTICEFILE_H
#define G64_PRACTICEFILE_H

#include <stddef.h>
#include <stdint.h>

#define G64_PRACTICE_LEVELS 48
#define G64_PRACTICE_PACK 64
#define G64_BESTS_MAX 256
/* The longest time and the longest ghost: 30 minutes at 20 frames a second. */
#define G64_PRACTICE_MAX_FRAMES (20 * 60 * 30)
#define G64_GHOST_HEAD 25

typedef struct {
    int level;
    int frames;
    char pack[G64_PRACTICE_PACK];
} g64_best;

typedef struct {
    int count;
    g64_best e[G64_BESTS_MAX];
} g64_bests;

/* Reads a best times file of len bytes. Returns the number of times read. */
int g64_bests_parse(const char *text, size_t len, g64_bests *out);
/* Writes the file's text into out (always ended with a 0 when size > 0). Returns the length it needs, without the 0. */
size_t g64_bests_write(const g64_bests *b, char *out, size_t size);
/* The best time of a level, or -1. */
int g64_bests_get(const g64_bests *b, int level, const char *pack);
/* Offers a time: kept when the level has none or a slower one. Returns 1 when it is the new best, 0 when it isn't, and
 * -1 when it can't be kept (a bad level, time or pack, or a full table). */
int g64_bests_offer(g64_bests *b, int level, const char *pack, int frames);
/* 1 when a pack's name may be kept: printable ASCII, shorter than G64_PRACTICE_PACK. */
int g64_practice_pack_ok(const char *pack);

typedef struct {
    int level;
    int frames; /* the run's time */
    int count;  /* the places in pos */
    char pack[G64_PRACTICE_PACK];
    float pos[G64_PRACTICE_MAX_FRAMES][3];
} g64_ghost;

/* Reads a ghost file. Returns 0, or -1 when it breaks a rule (out is then left with count 0). */
int g64_ghost_parse(const uint8_t *d, size_t len, g64_ghost *out);
/* The file's size for a ghost, and the file itself in out (size bytes at least). Returns the bytes written, or 0 when
 * the ghost breaks a rule or out is too small. */
size_t g64_ghost_size(const g64_ghost *g);
size_t g64_ghost_write(const g64_ghost *g, uint8_t *out, size_t size);
/* The ghost file's name for a level and pack: practice-ghost-LEVEL-HASH.bin. */
void g64_ghost_name(char *out, size_t size, int level, const char *pack);

#endif
