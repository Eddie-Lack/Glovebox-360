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
/* The hash of a pack's name in the ghost file's name (FNV-1a), 2166136261 for the game's own levels. */
uint32_t g64_practice_pack_hash(const char *pack);

/* Savestate and recording files (milestone 13): practice-state-N.bin (slot N, 1 to 10) and practice-recording.bin.
 * The state is the engine's savestate of a slot: this program's own bytes, which hold the game's memory. Only this
 * program with the same ROM can load it (engine_state_used checks that). The file holds the player's own play:
 * it is never sent and never committed. Numbers little-endian:
 *     "G64PSTAT" (8 bytes), version (u32, 1), kind (u32: 1 savestate, 2 recording), level (u32), the state's size
 *     (u32), the inputs' count (u32), the pack's hash (u32, g64_practice_pack_hash), the CRC-32 of every byte after
 *     the header (u32), then the state, then count inputs of 4 bytes: buttons (u16), stick x (s8), stick y (s8)
 * A savestate has no inputs; a recording has 1 to G64_STATEFILE_INPUTS. The reader checks the header, the sizes and
 * the CRC, and leaves out the buttons a controller doesn't have. */
#define G64_STATEFILE_HEAD 36
#define G64_STATEFILE_STATE 1
#define G64_STATEFILE_RECORDING 2
#define G64_STATEFILE_MAX_STATE (96u << 20)
#define G64_STATEFILE_INPUTS (30 * 60 * 30)
/* The buttons of an N64 controller: A, B, Z, Start, the D-pad, L, R and the C buttons. */
#define G64_STATEFILE_BUTTONS 0xFF3Fu

typedef struct {
    int kind, level;
    uint32_t pack;
    size_t stateOffset, stateSize; /* where the state is in the file */
    int inputs;                    /* the inputs' count */
    size_t inputOffset;
} g64_statefile;

/* Reads a file's header and checks it all. Returns 0, or -1 when it breaks a rule. */
int g64_statefile_parse(const uint8_t *d, size_t len, g64_statefile *out);
/* Input n of a file that g64_statefile_parse read: its buttons and stick. */
void g64_statefile_input(const uint8_t *d, const g64_statefile *f, int n, uint16_t *buttons, int8_t *x, int8_t *y);
/* The file's size, and the file in out. inputs holds count inputs of 4 bytes in the file's order (or NULL for a
 * savestate). Returns the bytes written, or 0 when a value breaks a rule or out is too small. */
size_t g64_statefile_size(size_t stateSize, int count);
size_t g64_statefile_write(int kind, int level, uint32_t pack, const uint8_t *state, size_t stateSize,
                           const uint8_t *inputs, int count, uint8_t *out, size_t size);

#endif
