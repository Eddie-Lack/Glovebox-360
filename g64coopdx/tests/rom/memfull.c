/* A level that fills the game's memory while it runs (docs/discovery/level-file-safety.md, "Memory that fills").
 *
 * The game keeps its blocks of memory in tables (weemitt's jalloc.c). A level that asks for more than the
 * table holds used to stop the program. Now the level stops as unplayable, in the frame where the room ran out, and
 * the program goes on.
 *
 * The test plays Atlantis 1 with two players who press buttons at random. After 100 frames it takes the table's free
 * blocks, all but KEEP, so that the game's own blocks run out while the level plays. The level must then stop as
 * unplayable, and the program must still run frames after it. A second run from the same start must stop in the same
 * frame, with the same game state. KEEP of 0 also checks a table that is full before the frame.
 *
 * Usage: memfull ROM. Without a ROM it prints that it was skipped and exits with 0. make memfull runs it. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/bruteforce/engine/engine.h"

extern int g64Online;
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
void G64StartPlayers(unsigned present);
void G64SetPresent(unsigned present);
void port_game_start_level(int level);
int port_game_mode(void);
int JallocFreeBlocks(void);
void *JallocAlloc(int size, int clear, char *name);

enum { ATLANTIS1 = 10, UNPLAYABLE = 13, FRAMES = 1200, FILL_AT = 100 };
#define BOT_BUTTONS 0xE01Fu

static unsigned seed;

static unsigned next(void) {
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}

/* One run. Returns the frame at which the level stopped as unplayable, or -1, and the state's hash after FRAMES. */
static int run(Engine *e, const void *boot, int keep, uint64_t *hash) {
    unsigned short buttons[2] = {0, 0};
    signed char sx[2] = {0, 0}, sy[2] = {0, 0};
    int f, p, stopped = -1;
    static char name[] = "memfull";
    engine_load(e, boot);
    seed = 4242u;
    g64Online = 1;
    G64StartPlayers(3u);
    port_game_start_level(ATLANTIS1);
    for (f = 0; f < FRAMES; f++) {
        EngineInput in;
        if (f == FILL_AT) {
            while (JallocFreeBlocks() > keep && JallocAlloc(16, 0, name) != NULL) {
            }
        }
        G64SetPresent(3u);
        for (p = 0; p < 2; p++) {
            if (next() % 12 == 0) {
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
        engine_step(e, &in);
        if (stopped < 0 && port_game_mode() == UNPLAYABLE)
            stopped = f;
    }
    *hash = engine_hash(e);
    return stopped;
}

int main(int argc, char **argv) {
    static const int keeps[] = {0, 4, 20};
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    unsigned k;
    int failed = 0;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        printf("skipped: no ROM (memfull ROM)\n");
        return 0;
    }
    fclose(f);
    engine_default_options(&opt);
    e = engine_create(argv[1], &opt, err, sizeof err);
    if (!e) {
        printf("FAIL the engine didn't start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(e));
    if (!boot)
        return 1;
    engine_save(e, boot);
    for (k = 0; k < sizeof keeps / sizeof keeps[0]; k++) {
        uint64_t h1 = 0, h2 = 0;
        int a = run(e, boot, keeps[k], &h1), b = run(e, boot, keeps[k], &h2);
        int ok = a >= FILL_AT && a == b && h1 == h2;
        printf("%s %d blocks left: the level stopped as unplayable at frame %d, and again at %d; the program ran on "
               "to frame %d, with the same state (%d)\n",
               ok ? "ok  " : "FAIL", keeps[k], a, b, FRAMES, h1 == h2);
        failed |= !ok;
    }
    printf("%s a level that fills the game's memory stops as unplayable\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
