/* Damaged level files in the real game (docs/discovery/level-file-safety.md, "Damaged files in the game").
 *
 * A level pack from a host must pass the check of its structure (src/client/levcheck.c) before the game reads it. This
 * test makes damaged copies of the game's own level files, keeps the ones that pass that check, and plays them. The
 * game must play such a file or stop it as unplayable (game mode 13). It must never crash, read outside its memory or
 * run without end.
 *
 * A damaged copy is a level's own file with one to four changes. A change sets a field of a token to a value at an
 * edge (0, -1, the largest numbers, a number past a list's end, a float that isn't a number), copies a token to
 * another place, removes a token, or swaps two tokens. The check before loading refuses many copies. Those are
 * counted and not played.
 *
 * For each copy that passes, a child process builds the level from the state right after power-on, with two players
 * who press buttons and push sticks at random, and runs FRAMES frames. The parent prints one line for each copy
 * that failed, and a count at the end. A failed copy is written to build/tests/levfuzz-LEVEL-SEED.lev.
 *
 * Usage: levfuzz ROM [COPIES [FRAMES [LEVEL [SEED]]]]. COPIES is the number of copies for each level (default 40),
 * LEVEL limits the run to one level, and SEED to one copy. With a SEED the copy plays in this process, without a
 * child: for a debugger. Without a ROM file it prints that it was skipped and exits with 0. Linux only: it needs
 * fork. */
#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../weemitt/bruteforce/engine/engine.h"
#include "../../src/client/levcheck.h"
#include "../../src/client/pack.h"

typedef struct {
    unsigned levels, allGaribs;
    unsigned char hubTarget, hubLevel, worldComplete, raisedBit;
} G64Save;
extern int g64Online;
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
void G64StartPlayers(unsigned present);
void G64SetPresent(unsigned present);
void G64SetStartRecord(int world, const G64Save *s);
void G64SetPack(int level, unsigned rom, unsigned size);
void port_game_start_level(int level);
int port_game_mode(void);

enum { LEVELS = 48, UNPLAYABLE = 13, QUIET = 100, SECONDS = 20, TOKENS_MAX = 8192, TRIES = 64 };

/* The buttons a bot may press: A, B, Z, R and the four C buttons. Never Start. */
#define BOT_BUTTONS 0xE01Fu

static unsigned seed;

static unsigned next(void) {
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}

/* The tokens of a file that passes the check: each one's offset. The end token is the last. */
typedef struct {
    size_t at[TOKENS_MAX];
    int count;
} Tokens;

static void note_token(void *user, size_t offset, int token) {
    Tokens *t = user;
    (void)token;
    if (t->count < TOKENS_MAX)
        t->at[t->count++] = offset;
}

/* 16-bit values at the edges of what a field holds. */
static const unsigned short edges16[] = {0x0000, 0x0001, 0x0002, 0x0003, 0xFFFF, 0x7FFF, 0x8000, 0x0063, 0x0064,
                                         0x00FF, 0x0100, 0x03E8, 0x7530, 0x001E, 0x001F, 0x2710};
/* 32-bit floats: zero, a negative zero, not a number, infinities, very large and very small numbers. */
static const unsigned edges32[] = {0x00000000u, 0x80000000u, 0x7FC00000u, 0x7F800000u, 0xFF800000u, 0x7F7FFFFFu,
                                   0xFF7FFFFFu, 0x00000001u, 0x501502F9u, 0xD01502F9u};

static void put16(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void put32(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* One change to a file of n bytes in buf, which has room for cap bytes. Returns the new size. The file's first four
 * bytes, its size, are written again after a change of length. */
static size_t change(uint8_t *buf, size_t n, size_t cap) {
    Tokens *t = calloc(1, sizeof *t);
    size_t at, end, len, out = n;
    int k, kind;
    if (!t)
        return n;
    if (g64_lev_check(buf, n, note_token, t, &at) != NULL || t->count < 2) {
        free(t);
        return n;
    }
    /* A token other than the end token. */
    k = (int)(next() % (unsigned)(t->count - 1));
    at = t->at[k];
    end = t->at[k + 1];
    len = end - at;
    kind = (int)(next() % 8);
    if (kind < 5 && len > 2) {
        /* A field: a 2-byte or a 4-byte value after the token's own two bytes. */
        size_t field = at + 2 + 2 * (next() % ((len - 2) / 2 ? (len - 2) / 2 : 1));
        if (kind < 3 || field + 4 > end) {
            if (field + 2 <= end)
                put16(buf + field, edges16[next() % (sizeof edges16 / sizeof edges16[0])]);
        } else {
            put32(buf + field, edges32[next() % (sizeof edges32 / sizeof edges32[0])]);
        }
    } else if (kind == 5 && n + len <= cap) {
        /* A copy of the token before another token. */
        int j = (int)(next() % (unsigned)t->count);
        size_t to = t->at[j];
        uint8_t *copy = malloc(len);
        if (copy) {
            memcpy(copy, buf + at, len);
            memmove(buf + to + len, buf + to, n - to);
            memcpy(buf + to, copy, len);
            free(copy);
            out = n + len;
        }
    } else if (kind == 6) {
        /* The token removed. */
        memmove(buf + at, buf + end, n - end);
        out = n - len;
    } else if (t->count > 2) {
        /* Two tokens next to each other swapped. */
        if (k + 2 < t->count) {
            size_t len2 = t->at[k + 2] - end;
            uint8_t *copy = malloc(len);
            if (copy) {
                memcpy(copy, buf + at, len);
                memmove(buf + at, buf + end, len2);
                memcpy(buf + at + len2, copy, len);
                free(copy);
            }
        }
    }
    put32(buf, (unsigned)out);
    free(t);
    return out;
}

/* The damaged copy number copy of a level's file. Returns its size, or 0 when no copy passed the check in TRIES
 * tries. buf has room for cap bytes. */
static size_t damaged(const uint8_t *lev, size_t n, size_t cap, uint8_t *buf, int level, unsigned copy,
                      unsigned *refused) {
    int tries, changes, c;
    size_t where;
    seed = 0x9E3779B9u ^ (unsigned)level * 7919u ^ copy * 104729u;
    for (tries = 0; tries < TRIES; tries++) {
        size_t size = n;
        memcpy(buf, lev, n);
        changes = 1 + (int)(next() % 4);
        for (c = 0; c < changes; c++)
            size = change(buf, size, cap);
        if (g64_lev_check(buf, size, NULL, NULL, &where) == NULL && (size != n || memcmp(buf, lev, n) != 0))
            return size;
        (*refused)++;
    }
    return 0;
}

/* With a SEED, a copy that runs too long prints where it is. */
static void where(int sig) {
    void *frames[32];
    int n = backtrace(frames, 32);
    (void)sig;
    backtrace_symbols_fd(frames, n, 2);
    _exit(4);
}

/* The child's run: level with the damaged file. Exits with 0 when it played, 2 when the game stopped it. */
static int run(Engine *engine, void *boot, const uint8_t *rom, unsigned long romSize, int level, const uint8_t *lev,
               size_t size, unsigned frames) {
    uint8_t *with;
    G64Save s;
    unsigned f;
    int p;
    unsigned short buttons[2] = {0, 0};
    signed char sx[2] = {0, 0}, sy[2] = {0, 0};
    with = malloc(romSize + size);
    if (!with)
        return 3;
    memcpy(with, rom, romSize);
    memcpy(with + romSize, lev, size);
    engine_load(engine, boot);
    engine_set_rom(engine, with, romSize + size);
    G64SetPack(level, (unsigned)romSize, (unsigned)size);
    seed = 4242u + (unsigned)level;
    g64Online = 1;
    G64StartPlayers(3u);
    memset(&s, 0, sizeof s);
    s.levels = 1;
    G64SetStartRecord(0, &s);
    port_game_start_level(level);
    for (f = 0; f < frames; f++) {
        EngineInput in;
        G64SetPresent(3u);
        for (p = 0; p < 2; p++) {
            if (f < QUIET) {
                buttons[p] = f % 30 == 0 ? 0x8000 : 0;
            } else if (next() % 12 == 0) {
                sx[p] = (signed char)((int)(next() % 161) - 80);
                sy[p] = (signed char)((int)(next() % 161) - 80);
                buttons[p] = next() % 3 == 0 ? (unsigned short)(next() & BOT_BUTTONS) : 0;
            }
            g64Buttons[p] = buttons[p];
            g64StickX[p] = sx[p];
            g64StickY[p] = sy[p];
        }
        memset(&in, 0, sizeof in);
        in.buttons = g64Buttons[0];
        in.x = g64StickX[0];
        in.y = g64StickY[0];
        engine_step(engine, &in);
    }
    return port_game_mode() == UNPLAYABLE ? 2 : 0;
}

static void keep(int level, unsigned copy, const uint8_t *lev, size_t size) {
    char path[128];
    FILE *f;
    snprintf(path, sizeof path, "build/tests/levfuzz-%d-%u.lev", level, copy);
    f = fopen(path, "wb");
    if (f) {
        fwrite(lev, 1, size, f);
        fclose(f);
    }
}

int main(int argc, char **argv) {
    EngineOptions opt;
    char err[256];
    Engine *engine;
    void *boot;
    unsigned long romSize = 0;
    const uint8_t *rom;
    unsigned copies = argc > 2 ? (unsigned)atoi(argv[2]) : 40;
    unsigned frames = argc > 3 ? (unsigned)atoi(argv[3]) : 600;
    int only = argc > 4 ? atoi(argv[4]) : -1;
    int one = argc > 5;
    unsigned oneCopy = one ? (unsigned)strtoul(argv[5], NULL, 10) : 0;
    unsigned refused = 0, noCopy = 0, played = 0, stopped = 0, failed = 0;
    int level;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        printf("skipped: no ROM (levfuzz ROM)\n");
        return 0;
    }
    fclose(f);
    engine_default_options(&opt);
    engine = engine_create(argv[1], &opt, err, sizeof err);
    if (!engine) {
        printf("FAIL the engine didn't start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(engine));
    if (!boot)
        return 1;
    engine_save(engine, boot);
    rom = engine_rom(engine, &romSize);
    for (level = 0; level < LEVELS; level++) {
        size_t at = 0, n = 0, cap;
        uint8_t *buf;
        unsigned copy;
        if (only >= 0 && level != only)
            continue;
        if (g64_pack_level_from_rom(rom, romSize, level, &at, &n) != NULL)
            continue;
        cap = n * 2 + 64;
        buf = malloc(cap);
        if (!buf)
            return 1;
        for (copy = one ? oneCopy : 0; copy < (one ? oneCopy + 1 : copies); copy++) {
            size_t size = damaged(rom + at, n, cap, buf, level, copy, &refused);
            int status = 0;
            pid_t pid;
            if (size == 0) {
                noCopy++;
                continue;
            }
            if (one) {
                signal(SIGALRM, where);
                alarm(SECONDS);
                return run(engine, boot, rom, romSize, level, buf, size, frames);
            }
            fflush(stdout);
            pid = fork();
            if (pid == 0) {
                alarm(SECONDS);
                _exit(run(engine, boot, rom, romSize, level, buf, size, frames));
            }
            if (pid < 0 || waitpid(pid, &status, 0) < 0) {
                printf("FAIL level %d copy %u: no child process\n", level, copy);
                failed++;
                continue;
            }
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                played++;
            } else if (WIFEXITED(status) && WEXITSTATUS(status) == 2) {
                stopped++;
            } else {
                if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM)
                    printf("FAIL hang   level %d copy %u\n", level, copy);
                else
                    printf("FAIL level %d copy %u: %s %d\n", level, copy, WIFSIGNALED(status) ? "signal" : "exit",
                           WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
                keep(level, copy, buf, size);
                failed++;
            }
        }
        free(buf);
    }
    printf("%s %u copies played, %u stopped as unplayable, %u failed; the check refused %u tries, and %u copies "
           "had no try that passed\n",
           failed ? "FAIL" : "ok  ", played, stopped, failed, refused, noCopy);
    free(boot);
    engine_free(engine);
    return failed != 0;
}
