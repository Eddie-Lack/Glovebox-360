/* A platform that is freed while a spike or a vent is on it, and the debris table when it is full
 * (docs/discovery/level-file-safety.md, "Not read").
 *
 * The game's own levels free a platform with a spike or a vent only when the level ends. A level file can put either
 * on a platform that crumbles or breaks. The spike and the vent then read the freed platform. Now the spike goes
 * with its platform, and the vent goes on from where the platform was last.
 *
 * The test plays levels with two players. It frees the platform under a spike (levels 12 and 20) and checks that the
 * spike is gone and no longer hurts a glove at its place. It looks in every level for a vent on a platform, frees
 * each such platform and checks that the vent has none after it and still runs. It fills the debris table and
 * checks that the game takes 120 and no more. Each case then plays on, and a second run must give the same hash.
 *
 * Usage: platgone ROM. Without a ROM it prints that it was skipped and exits with 0. make platgone runs it. Linux
 * and Windows must print the same. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/bruteforce/engine/engine.h"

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
int G64PlayerPosition(int p, float *x, float *y, float *z);
void G64PlacePlayer(int p, float x, float y, float z);
int G64HazardPlace(int kind, int k, float *x, float *y, float *z);
int G64PlayerHealth(int p);
int G64TestUsers(int kind);
int G64TestKillUsedPlatform(int kind, int k);
int G64TestFillDebris(float x, float y, float z);
void port_game_start_level(int level);
int port_game_mode(void);
unsigned int port_hash_ram(void);

enum { READY = 400, RUN = 40, AFTER = 300, LEVELS = 48 };
enum { SPIKES, PLATFORM_VENTS, VENTS };

static Engine *engine;
static void *boot, *ready;
static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static void frame(unsigned f, unsigned present) {
    EngineInput in;
    int p;
    G64SetPresent(present);
    for (p = 0; p < 16; p++) {
        g64Buttons[p] = f < 300 && f % 30 == 0 ? 0x8000 : 0;
        g64StickX[p] = g64StickY[p] = 0;
    }
    memset(&in, 0, sizeof in);
    in.buttons = g64Buttons[0];
    engine_step(engine, &in);
}

/* Starts a level with two players and plays it to the READY state, which it saves. */
static void start(int level) {
    G64Save s;
    unsigned f;
    engine_load(engine, boot);
    g64Online = 1;
    G64StartPlayers(0x3);
    memset(&s, 0, sizeof s);
    s.levels = 1;
    G64SetStartRecord(0, &s);
    port_game_start_level(level);
    for (f = 0; f < READY; f++)
        frame(f, 0x3);
    engine_save(engine, ready);
}

/* A glove dropped on spike k's place for RUN frames: the health it has after. */
static int drop_on(int who, float x, float y, float z) {
    int g;
    for (g = 0; g < RUN; g++) {
        if (g < 1)
            G64PlacePlayer(who, x, y + 12.0f, z);
        frame(READY + (unsigned)g, 0x3);
    }
    return G64PlayerHealth(who);
}

/* Spike k of a level: it hurts a glove, its platform is freed, and then it is gone and hurts no glove. */
static unsigned spike_run(int level, int k, int report) {
    float x = 0, y = 0, z = 0;
    int before, hurt, spikes, left, after, mode, g;
    char what[300];
    engine_load(engine, ready);
    G64HazardPlace(2, k, &x, &y, &z);
    before = G64PlayerHealth(1);
    hurt = drop_on(1, x, y, z);
    engine_load(engine, ready);
    spikes = G64TestUsers(SPIKES);
    G64TestKillUsedPlatform(SPIKES, k);
    left = G64TestUsers(SPIKES);
    after = drop_on(1, x, y, z);
    for (g = 0; g < AFTER; g++)
        frame(READY + RUN + (unsigned)g, 0x3);
    mode = port_game_mode();
    if (report) {
        snprintf(what, sizeof what, "level %d, spike %d: it takes health %d to %d; with its platform freed the level "
                 "has %d of %d spikes, the glove keeps %d at its place, and the level plays on (mode %d)", level, k,
                 before, hurt, left, spikes, after, mode);
        check(hurt == before - 1 && left < spikes && after == before, what);
    }
    return port_hash_ram();
}

static void spike_case(int level, int k) {
    unsigned a, b;
    char what[100];
    start(level);
    a = spike_run(level, k, 1);
    b = spike_run(level, k, 0);
    snprintf(what, sizeof what, "level %d, spike %d: a second run gives the same hash %08x", level, k, a);
    check(a == b, what);
}

/* Every vent on a platform in a level: the platforms are freed one by one. Returns the hash after. */
static unsigned vent_run(int level, int report) {
    int vents, on, n = 0, g;
    char what[300];
    engine_load(engine, ready);
    vents = G64TestUsers(VENTS);
    on = G64TestUsers(PLATFORM_VENTS);
    while (G64TestUsers(PLATFORM_VENTS) > 0 && n < 64) {
        G64TestKillUsedPlatform(PLATFORM_VENTS, 0);
        n++;
    }
    for (g = 0; g < AFTER; g++)
        frame(READY + (unsigned)g, 0x3);
    if (report) {
        snprintf(what, sizeof what, "level %d: %d of %d vents are on a platform; %d platforms freed, %d vents are on "
                 "one after, the level keeps its %d vents and plays on (mode %d)", level, on, vents, n,
                 G64TestUsers(PLATFORM_VENTS), G64TestUsers(VENTS), port_game_mode());
        check(G64TestUsers(PLATFORM_VENTS) == 0 && G64TestUsers(VENTS) == vents, what);
    }
    return port_hash_ram();
}

/* The debris table of a level, filled at player 0's glove. */
static unsigned debris_run(int level, int report) {
    float x = 0, y = 0, z = 0;
    int n, again, g;
    char what[200];
    engine_load(engine, ready);
    G64PlayerPosition(0, &x, &y, &z);
    n = G64TestFillDebris(x, y, z);
    again = G64TestFillDebris(x, y, z);
    for (g = 0; g < AFTER; g++)
        frame(READY + (unsigned)g, 0x3);
    if (report) {
        snprintf(what, sizeof what, "level %d: the debris table takes %d, and %d when asked again; the level plays "
                 "on (mode %d)", level, n, again, port_game_mode());
        check(n == 120 && again == 120, what);
    }
    return port_hash_ram();
}

int main(int argc, char **argv) {
    EngineOptions opt;
    char err[256], what[100];
    unsigned a, b;
    int level, levels = 0;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (platgone ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    engine = engine_create(argv[1], &opt, err, sizeof err);
    if (!engine) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(engine));
    ready = malloc(engine_state_size(engine));
    if (!boot || !ready)
        return 1;
    engine_save(engine, boot);
    spike_case(12, 1);
    spike_case(20, 0);
    for (level = 0; level < LEVELS; level++) {
        start(level);
        if (G64TestUsers(PLATFORM_VENTS) == 0)
            continue;
        levels++;
        a = vent_run(level, 1);
        b = vent_run(level, 0);
        snprintf(what, sizeof what, "level %d: a second run gives the same hash %08x", level, a);
        check(a == b, what);
    }
    snprintf(what, sizeof what, "%d levels have a vent on a platform", levels);
    check(levels > 0, what);
    start(10);
    a = debris_run(10, 1);
    b = debris_run(10, 0);
    snprintf(what, sizeof what, "level 10: a second run gives the same hash %08x", a);
    check(a == b, what);
    printf("%s a freed platform takes its spike along and leaves its vent, and a full debris table takes no more\n",
           failed ? "FAIL" : "ok  ");
    free(ready);
    free(boot);
    engine_free(engine);
    return failed;
}
