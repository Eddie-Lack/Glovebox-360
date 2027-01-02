/* The custom option CHRISTMAS (weemitt/src/game/g64xmas.h), with the ROM.
 *
 * The test plays with two players. With the option off no level has ice. With it on, each level with water has
 * ice on it, and the levels play on. Level 39, a recorded demo, stays as it was. In Atlantis 2 a glove and a ball stand on the pond's ice, where they sink
 * with the option off. A slam of the glove breaks the thin section above the pond's switch and no other. The glove
 * falls through the hole, walks away under the ice, and a jump brings it back on top. A ball put over the hole
 * falls in; the other player, on whole ice, stays up. A second run gives the same hash.
 *
 * Usage: christmas ROM. Without a ROM it prints that it was skipped and exits with 0. make christmas runs it. Linux
 * and Windows must print the same. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/bruteforce/engine/engine.h"
#include "../../weemitt/src/game/g64customdef.h"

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
void G64CustomSet(const short *values);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
void G64PlacePlayer(int p, float x, float y, float z);
void G64PlaceBall(int p, float x, float y, float z);
int G64Xmas(void);
int G64XmasIceCount(void);
int G64XmasThin(void *actor, int k, float *out);
int G64LevelUnplayable(void);
void port_game_start_level(int level);
unsigned int port_hash_ram(void);

enum { READY = 400, LEVELS = 43, POND = 11, DEMO = 39 };

static Engine *engine;
static void *boot;
static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static void frame(unsigned buttons, int stickY) {
    EngineInput in;
    int p;
    G64SetPresent(0x3);
    for (p = 0; p < 16; p++) {
        g64Buttons[p] = 0;
        g64StickX[p] = g64StickY[p] = 0;
    }
    g64Buttons[0] = (unsigned short)buttons;
    g64StickY[0] = (signed char)stickY;
    memset(&in, 0, sizeof in);
    in.buttons = g64Buttons[0];
    in.y = (int8_t)stickY;
    engine_step(engine, &in);
}

static void frames(int n, unsigned buttons, int stickY) {
    while (n-- > 0)
        frame(buttons, stickY);
}

static void start(int level, int christmas) {
    G64Save s;
    short values[G64C_COUNT];
    engine_load(engine, boot);
    g64_custom_defaults(values);
    values[G64C_CHRISTMAS] = (short)christmas;
    G64CustomSet(values);
    g64Online = 1;
    G64StartPlayers(0x3);
    memset(&s, 0, sizeof s);
    s.levels = 1;
    G64SetStartRecord(0, &s);
    port_game_start_level(level);
    frames(READY, 0, 0);
}

static int thin_count(int *broken) {
    float t[4];
    int k;
    *broken = 0;
    for (k = 0; G64XmasThin(NULL, k, t); k++)
        *broken += t[3] < 0.0f;
    return k;
}

static float glove_y(int p) {
    float x = 0, y = 0, z = 0;
    G64PlayerPosition(p, &x, &y, &z);
    return y;
}

static float ball_y(int p) {
    float x = 0, y = 0, z = 0;
    G64BallPosition(p, &x, &y, &z);
    return y;
}

/* Puts a player's glove and ball above a place for a few frames, then lets them settle. */
static void put(int p, float x, float y, float z) {
    int f;
    for (f = 0; f < 3; f++) {
        G64PlacePlayer(p, x, y + 30.0f, z);
        G64PlaceBall(p, x + 60.0f, y + 30.0f, z);
        frame(0, 0);
    }
}

static void levels(void) {
    int level, broken, ice, thin, offIce = 0, stopped = 0, waters = 0, sections = 0;
    char what[200];
    for (level = 0; level < LEVELS; level++) {
        start(level, 0);
        offIce += G64Xmas() + G64XmasIceCount() + thin_count(&broken);
        start(level, 1);
        ice = G64XmasIceCount();
        thin = thin_count(&broken);
        /* Level 39 plays a recorded demo, which keeps the level as it was recorded. */
        stopped += G64Xmas() != (level != DEMO) || G64LevelUnplayable() || broken;
        waters += ice;
        sections += thin;
        if (ice)
            printf("     level %d: %d waters with ice, %d thin sections\n", level, ice, thin);
    }
    snprintf(what, sizeof what, "with the option off no level has ice (%d); with it on %d waters have ice with %d thin "
             "sections, and every level plays (%d stopped)", offIce, waters, sections, stopped);
    check(offIce == 0 && waters > 0 && sections > 0 && stopped == 0, what);
}

static unsigned pond(int report) {
    float t[4], x, z, top, off0, on0, onBall, under, back, other, ball;
    int k, broken, thin, mine = -1, after;
    char what[300];
    start(POND, 1);
    for (k = 0; G64XmasThin(NULL, k, t); k++)
        if (t[1] > 60.0f && t[1] < 70.0f)
            mine = k;
    G64XmasThin(NULL, mine, t);
    x = t[0];
    top = t[1];
    z = t[2];
    /* Whole ice, 100 units from the thin section. */
    start(POND, 0);
    put(0, x, top, z + 100.0f);
    frames(120, 0, 0);
    off0 = glove_y(0);
    start(POND, 1);
    put(0, x, top, z + 100.0f);
    put(1, x + 15.0f, top, z + 180.0f);
    frames(120, 0, 0);
    on0 = glove_y(0);
    onBall = ball_y(0);
    if (report) {
        snprintf(what, sizeof what, "Atlantis 2's pond (surface %.0f): a glove stands on the ice at %.0f and its ball at "
                 "%.0f; with the option off the glove is at %.0f", top, on0, onBall, off0);
        check(on0 > top + 5.0f && onBall > top + 5.0f && off0 < top, what);
    }
    /* The slam on the thin section: A, then Z in the air. */
    put(0, x, top, z);
    frames(60, 0, 0);
    thin = thin_count(&broken);
    frames(8, 0x8000, 0);
    frames(6, 0, 0);
    frames(3, 0x2000, 0);
    frames(40, 0, 0);
    under = glove_y(0);
    after = 0;
    for (k = 0; G64XmasThin(NULL, k, t); k++)
        after += t[3] < 0.0f ? (k == mine ? 1 : 100) : 0;
    other = glove_y(1);
    if (report) {
        snprintf(what, sizeof what, "a slam breaks the thin section above the pond's switch (%d of %d broken before, "
                 "section %d alone after: %d); the glove falls to %.0f and the other player stays at %.0f", broken, thin,
                 mine, after, under, other);
        check(broken == 0 && after == 1 && under < top - 10.0f && other > top + 5.0f, what);
    }
    /* Away under the ice, then a jump. */
    frames(40, 0, 70);
    frames(10, 0x8000, 70);
    frames(80, 0, 0);
    back = glove_y(0);
    for (k = 0; k < 3; k++) {
        G64PlaceBall(0, x, top + 30.0f, z);
        frame(0, 0);
    }
    frames(12, 0, 0);
    ball = ball_y(0);
    frames(100, 0, 0);
    if (report) {
        snprintf(what, sizeof what, "the glove walks away under the ice and a jump brings it back on top (%.0f); a ball "
                 "over the hole falls in (%.0f)", back, ball);
        check(back > top + 5.0f && ball < top, what);
    }
    return port_hash_ram();
}

int main(int argc, char **argv) {
    EngineOptions opt;
    char err[256];
    unsigned a, b;
    char what[100];
    if (argc < 2 || argv[1][0] == '\0') {
        printf("skipped: no ROM\n");
        return 0;
    }
    engine_default_options(&opt);
    engine = engine_create(argv[1], &opt, err, sizeof err);
    if (engine == NULL) {
        printf("FAIL %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(engine));
    engine_save(engine, boot);
    levels();
    a = pond(1);
    b = pond(0);
    snprintf(what, sizeof what, "a second run gives the same hash %08x", a);
    check(a == b, what);
    printf("%s CHRISTMAS puts ice on the water, with thin sections that break\n", failed ? "FAIL" : "ok  ");
    return failed;
}
