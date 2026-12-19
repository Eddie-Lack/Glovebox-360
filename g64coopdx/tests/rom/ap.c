/* The Archipelago mode's game side (weemitt's g64ap.c, docs/archipelago.md), with the ROM. Each case starts a level
 * from the state right after power-on.
 *   counts:  every level with garibs has the count the APWorld holds (archipelago/glover_pc/data.py), the level
 *            file's garibs and the enemies' garibs add up to it, and the file's garibs get the numbers 0 to n-1.
 *   garib:   a garib taken with Garibsanity on is a location in its level.
 *   portals: without its key, the Atlantis portal in the hub doesn't take the glove out; with the key, it does.
 *   doors:   with door keys, a done level 1 doesn't open level 2's door; the door's key does. With the mode off,
 *            the game's own rule opens it.
 *   crystals: the save's crystal count follows the crystals received.
 *   events:  level bits in the save become locations; a boss level's garib bit does not.
 *   items:   an extra life and a frog trap act in the level.
 *   deathlink: a death from DeathLink takes a life and is not sent back; a death in the level is sent.
 *   start:   a run holds the easy ball controls on; the first hub map skips the castle intro and Mr Tip's first tip,
 *            and keeps both when the player's settings ask for them.
 *   gates:   each of the 17 in-level items finds its puzzle, the object it moves and the level's end; the garibs past
 *            each gate match the APWorld's count; in Fear 1 a held drawbridge stays up until its item arrives, then
 *            comes down; with the item held, or with Level Gates off, nothing holds it.
 *   portraits: with entrances moved, each wayroom portrait names the level its door leads to in the seed, and the
 *            door does lead there; their flyovers draw with no change to the game's state; without moved entrances,
 *            with the mode off and outside a wayroom there are none.
 *   off:     with the mode off, no portal is shut and no event comes.
 * It prints one line per check: make ap runs it on Linux and under Wine and compares the outputs.
 *
 * Usage: ap ROM. Without a ROM file it prints that it was skipped and exits with 0. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/flyover.h"
#include "../../weemitt/bruteforce/engine/engine.h"

typedef struct {
    unsigned levels, allGaribs;
    unsigned char hubTarget, hubLevel, worldComplete, raisedBit;
} G64Save;
typedef struct {
    int kind, value;
} G64ApEvent;
typedef struct {
    int doorKeys, garibsanity, crystalsNeeded, levelGates;
    unsigned moves;
    int ballForms, powerBall;
    signed char portalTo[6], slotTo[30], warpTo[12];
    int keepGaribs;
} G64ApMode;
typedef struct {
    unsigned worldKeys, doorKeys;
    int crystals, locateSpell;
    unsigned gates, moves, balls;
} G64ApItems;

void G64SetStartRecord(int world, const G64Save *s);
void G64PlacePlayer(int p, float x, float y, float z);
int G64GaribPlace(int k, float *x, float *y, float *z);
int G64PlayerPowerup(int p, int type);
int G64KillPlayer(int who);
void port_game_start_level(int level);
void G64ApSetMode(const G64ApMode *mode);
void G64ApSetItems(const G64ApItems *items);
int G64ApGive(int kind);
int G64ApTakeEvent(G64ApEvent *out);
int G64ApLevelBit(int level);
int G64ApGaribsInLevel(void);
int G64ApGaribsMade(void);
int G64ApEnemyGaribs(void);
int G64ApExitPlace(int exitType, float *x, float *y, float *z);
int G64ApDoorSunk(int tag);
int G64ApLives(void);
int G64ApHubTarget(void);
int G64ApLevel(void);
int G64ApNumberAll(unsigned *seen, int words);
void G64ApSetStart(int keepIntro, int keepTip);
int G64ApCameoActive(void);
int G64ApReadingTip(void);
int G64ApEasyBall(void);
int G64ApGaribsPastGate(unsigned *past, int words);
int G64ApTestMeetGate(void);
float G64ApGateSum(void);
int G64ApGatePending(void);
int G64ApNextBall(int form);
void G64ApBallCycle(int *out);
void G64TestChangeBall(int player);
int G64PlayerBallType(int player);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64ApWorld(void);
int G64ApPlatformPlace(int tag, float *x, float *y, float *z);
int G64ApWarpCount(void);
int G64ApWarpInfo(int k, int *warp, float *pad, float *arrival, int *flags);
void G64ApArrive(float x, float y, float z);
void G64ApSetGaribTaken(int bit, int number);
int G64ApGaribsHeld(void);
void ExitLevel(int type, int pause, int complete);
int G64ApPortraits(float (*pos)[3], int *level, unsigned *image, int max);
int G64ApSlotLevel(int bit);
unsigned int port_hash_ram(void);

#define EVENT_LOCATION 1
#define EVENT_DEATH 2
#define GIVE_LIFE 1
#define GIVE_FROG 3
#define GIVE_DEATH 5
#define FROGGY 2
#define WAYROOM 42

/* The APWorld's GARIB_COUNTS, by level bit. 0 for the bosses. */
static const int counts[30] = {50, 60, 80, 0, 25, 65, 80, 80, 0, 20, 70, 60, 80, 0, 50,
                               80, 80, 80, 0, 60, 60, 60, 70, 0, 56, 50, 50, 80, 0, 50};

static Engine *engine;
static void *boot;
static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static void step(unsigned frames) {
    EngineInput in;
    unsigned f;
    for (f = 0; f < frames; f++) {
        memset(&in, 0, sizeof in);
        /* A presses close the tips. */
        in.buttons = f % 30 == 0 ? 0x8000 : 0;
        engine_step(engine, &in);
    }
}

/* A level with the mode on (or off for a NULL mode), these items and this start record. */
static void start(int level, const G64ApMode *mode, const G64ApItems *items, int world, const G64Save *save) {
    G64ApEvent e;
    engine_load(engine, boot);
    G64ApSetMode(mode);
    if (mode && items)
        G64ApSetItems(items);
    if (save)
        G64SetStartRecord(world, save);
    port_game_start_level(level);
    step(5);
    while (G64ApTakeEvent(&e)) {
    }
}

/* Takes the events, and counts those of a kind and value. */
static int events(int kind, int value, int *other) {
    G64ApEvent e;
    int n = 0;
    *other = 0;
    while (G64ApTakeEvent(&e)) {
        if (e.kind == kind && e.value == value)
            n++;
        else
            (*other)++;
    }
    return n;
}

static void counts_case(void) {
    G64ApMode mode = {0, 1, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    int level, bad = 0, levels = 0;
    char what[200];
    for (level = 10; level <= 41; level++) {
        int bit = G64ApLevelBit(level), total, made, enemy, numbered, k;
        unsigned seen[4];
        if (bit < 0 || bit % 5 == 3)
            continue;
        start(level, &mode, NULL, 0, NULL);
        total = G64ApGaribsInLevel();
        made = G64ApGaribsMade();
        enemy = G64ApEnemyGaribs();
        numbered = G64ApNumberAll(seen, 4);
        for (k = 0; k < made; k++)
            if (!(seen[k / 32] >> (k % 32) & 1))
                numbered = -1;
        snprintf(what, sizeof what, "level %d (bit %d): %d garibs (the world says %d), %d from the file numbered 0 to %d, "
                 "%d from enemies", level, bit, total, counts[bit], made, made - 1, enemy);
        check(total == counts[bit] && made + enemy == total && numbered == made, what);
        bad |= total != counts[bit];
        levels++;
    }
    snprintf(what, sizeof what, "%d levels match the world's garib counts", levels);
    check(levels == 24 && !bad, what);
}

static void garib_case(void) {
    G64ApMode mode = {0, 1, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApEvent e;
    float x, y, z;
    int found = 0, other = 0, f;
    start(10, &mode, NULL, 0, NULL);
    step(100);
    check(G64GaribPlace(0, &x, &y, &z), "Atlantis 1 has a garib to take");
    for (f = 0; f < 30; f++) {
        G64PlacePlayer(0, x, y, z);
        step(1);
    }
    while (G64ApTakeEvent(&e)) {
        if (e.kind == EVENT_LOCATION && e.value >= 100 && e.value < 100 + 50)
            found++;
        else
            other++;
    }
    check(found >= 1 && other == 0, "a garib taken in Atlantis 1 is the location of one of its 50 garibs");
}

/* The glove stands on the Atlantis portal for up to 600 frames. Returns the level it is in then. */
static int try_portal(unsigned worldKeys) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {worldKeys, 0, 0, 0, 0, 0, 0};
    G64Save save = {0, 0, 1, 1, 0, 0};
    float x, y, z;
    int f;
    start(0, &mode, &items, 0, &save);
    step(100);
    if (!G64ApExitPlace(6, &x, &y, &z))
        return -1;
    for (f = 0; f < 600 && G64ApLevel() <= 7; f++) {
        if (f < 60)
            G64PlacePlayer(0, x, y + 10.0f, z);
        step(1);
    }
    return G64ApLevel();
}

static void portals_case(void) {
    int shut = try_portal(0), open = try_portal(1);
    char what[160];
    snprintf(what, sizeof what, "without the Atlantis key the glove stays in the hub (level %d)", shut);
    check(shut >= 0 && shut <= 7, what);
    snprintf(what, sizeof what, "with the Atlantis key the portal takes the glove to the wayroom (level %d)", open);
    check(open == WAYROOM, what);
}

static void doors_case(void) {
    G64ApMode mode = {1, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {1, 0, 0, 0, 0, 0, 0}, key = {1, 1, 0, 0, 0, 0, 0};
    G64Save save = {1, 0, 0, 0, 0, 0}; /* Atlantis 1 done */
    int locked, opened, vanilla;
    start(WAYROOM, &mode, &none, 1, &save);
    locked = G64ApDoorSunk(1);
    start(WAYROOM, &mode, &key, 1, &save);
    opened = G64ApDoorSunk(1);
    start(WAYROOM, NULL, NULL, 1, &save);
    vanilla = G64ApDoorSunk(1);
    check(!locked, "with door keys, a done level 1 leaves level 2's door shut");
    check(opened, "level 2's key opens its door");
    check(vanilla, "with the mode off, a done level 1 opens level 2's door");
}

/* Plays until the level changes, for up to 600 frames. Returns the new level. */
static int next_level(void) {
    int from = G64ApLevel(), f;
    for (f = 0; f < 600 && G64ApLevel() == from; f++)
        step(1);
    return G64ApLevel();
}

/* With door keys, a level's end leads to the next level only with its door's key. */
static void door_chain_case(void) {
    G64ApMode mode = {1, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {1, 0, 0, 0, 0, 0, 0}, key = {1, 1, 0, 0, 0, 0, 0};
    int locked, open, world;
    start(10, &mode, &none, 1, NULL);
    step(100);
    ExitLevel(1, 1, 1);
    locked = next_level();
    world = G64ApWorld();
    start(10, &mode, &key, 1, NULL);
    step(100);
    ExitLevel(1, 1, 1);
    open = next_level();
    check(locked == WAYROOM && world == 1, "with door keys, Atlantis 1's end without level 2's key goes to the wayroom");
    check(open == 11, "with level 2's key, Atlantis 1's end leads to Atlantis 2");
}

static void crystals_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {1, 0, 3, 0, 0, 0, 0};
    start(0, &mode, &items, 0, NULL);
    step(10);
    check(G64ApHubTarget() == 3, "3 crystals received give the save 3 crystals to place");
}

static void events_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64Save save = {(1u << 0) | (1u << 3), (1u << 0) | (1u << 3), 1, 0, 0, 0};
    int end0, all0, end3, all3, other;
    start(0, &mode, NULL, 0, &save);
    /* start() took the events of the first frames: set the mode again and look at the next ones. */
    G64ApSetMode(&mode);
    step(2);
    {
        G64ApEvent e;
        end0 = all0 = end3 = all3 = other = 0;
        while (G64ApTakeEvent(&e)) {
            if (e.kind != EVENT_LOCATION)
                other++;
            else if (e.value == 0)
                end0++;
            else if (e.value == 1)
                all0++;
            else if (e.value == 3000)
                end3++;
            else if (e.value == 3001)
                all3++;
            else
                other++;
        }
    }
    check(end0 == 1 && all0 == 1, "Atlantis 1's end and garib bits are two locations, once each");
    check(end3 == 1 && all3 == 0, "the Atlantis boss's bit is a location, and its garib bit is not");
    check(other == 0, "no other events");
}

static void items_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    int lives;
    start(10, &mode, NULL, 0, NULL);
    step(100);
    lives = G64ApLives();
    G64ApGive(GIVE_LIFE);
    G64ApGive(GIVE_FROG);
    step(5);
    check(G64ApLives() == lives + 1, "an extra life gives one life");
    check(G64PlayerPowerup(0, FROGGY) > 0, "a frog trap turns the glove into a frog");
}

static void deathlink_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    int lives, sent, other;
    start(10, &mode, NULL, 0, NULL);
    step(100);
    lives = G64ApLives();
    G64ApGive(GIVE_DEATH);
    step(300);
    sent = events(EVENT_DEATH, 10, &other);
    check(G64ApLives() == lives - 1, "a death from DeathLink takes a life");
    check(sent == 0, "a death from DeathLink is not sent back");
    lives = G64ApLives();
    check(G64KillPlayer(0), "the glove dies in the level");
    step(300);
    sent = events(EVENT_DEATH, 10, &other);
    check(G64ApLives() == lives - 1 && sent == 1, "a death in the level takes a life and is sent once");
    lives = G64ApLives();
    G64ApGive(GIVE_DEATH);
    G64ApGive(GIVE_DEATH);
    G64ApGive(GIVE_DEATH);
    step(900);
    check(G64ApLives() == lives - 1, "three deaths from DeathLink that wait together take one life");
}

/* The first hub map for up to 400 frames, with no presses: 1 when a cameo played, 2 when a tip opened. */
static int hub_start(int keepIntro, int keepTip) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    EngineInput in;
    int f, seen = 0;
    engine_load(engine, boot);
    G64ApSetMode(&mode);
    G64ApSetStart(keepIntro, keepTip);
    port_game_start_level(0);
    for (f = 0; f < 400; f++) {
        memset(&in, 0, sizeof in);
        engine_step(engine, &in);
        seen |= G64ApCameoActive() | G64ApReadingTip() << 1;
    }
    return seen;
}

static void start_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    int skip = hub_start(0, 0), both = hub_start(1, 1), introOnly = hub_start(1, 0);
    char what[160];
    start(10, &mode, NULL, 0, NULL);
    step(5);
    check(G64ApEasyBall(), "a run holds the easy ball controls on");
    snprintf(what, sizeof what, "by default the first hub map plays no castle intro and opens no tip (seen %d)", skip);
    check(skip == 0, what);
    snprintf(what, sizeof what, "with both kept, the castle intro plays and Mr Tip's first tip opens (seen %d)", both);
    check(both == 3, what);
    snprintf(what, sizeof what, "with the intro kept and the tip not, the intro plays and no tip opens (seen %d)",
             introOnly);
    check(introOnly == 1, what);
    G64ApSetStart(0, 0);
}

/* The levels with a gate, and the number of garibs the APWorld counts past each (archipelago/glover_pc/data.py's
   GATE_GARIBS). */
static const int gateLevels[17] = {10, 11, 12, 15, 16, 17, 20, 21, 22, 26, 27, 30, 31, 32, 35, 36, 37};
static const int gatePast[17] = {0, 0, 0, 16, 29, 0, 0, 0, 14, 39, 7, 0, 2, 46, 38, 0, 31};

static void gates_case(void) {
    G64ApMode gated = {0, 0, 7, 1, 0, 0, 0, {0}, {0}, {0}, 0}, open = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {0x3F, 0, 0, 0, 0, 0, 0}, held = {0x3F, 0, 0, 0, 1u << 11, 0, 0};
    int i, ok = 1, before, after, kept;
    float s0, s1, s2;
    char what[200];
    for (i = 0; i < 17; i++) {
        unsigned past[4];
        int n;
        start(gateLevels[i], &gated, &none, 0, NULL);
        n = G64ApGaribsPastGate(past, 4);
        if (n != gatePast[i]) {
            snprintf(what, sizeof what, "level %d: %d garibs past the gate, the world counts %d", gateLevels[i], n,
                     gatePast[i]);
            check(0, what);
            ok = 0;
        }
    }
    check(ok, "the 17 gates find their puzzles, objects and ends, and the garibs past them match the world");

    /* Fear 1: the drawbridge's puzzle meets its conditions without the item. */
    start(30, &gated, &none, 0, NULL);
    step(30);
    s0 = G64ApGateSum();
    before = G64ApTestMeetGate();
    step(200);
    s1 = G64ApGateSum();
    check(before == 1 && G64ApGatePending() && s1 == s0, "Fear 1: without its item, the drawbridge stays up and waits");
    G64ApSetItems(&held);
    step(300);
    s2 = G64ApGateSum();
    check(!G64ApGatePending() && s2 != s1, "Fear 1: when the item arrives, the drawbridge comes down");
    after = G64ApTestMeetGate();
    check(after == 0, "Fear 1: with the item held, nothing holds the drawbridge");
    start(30, &open, &none, 0, NULL);
    kept = G64ApTestMeetGate();
    check(kept == 0, "with Level Gates off, nothing holds the drawbridge");
}

/* Presses A for a few frames on the ground and returns the glove's highest rise. */
static float jump_rise(void) {
    EngineInput in;
    float x, y, z, y0, top;
    int f;
    G64PlayerPosition(0, &x, &y0, &z);
    top = y0;
    for (f = 0; f < 40; f++) {
        memset(&in, 0, sizeof in);
        in.buttons = f < 10 ? 0x8000 : 0;
        engine_step(engine, &in);
        G64PlayerPosition(0, &x, &y, &z);
        if (y > top)
            top = y;
    }
    return top - y0;
}

static void moves_case(void) {
    G64ApMode noJump = {0, 0, 7, 0, 1u << 0, 0, 0, {0}, {0}, {0}, 0}, vanilla = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {0x3F, 0, 0, 0, 0, 0, 0}, jump = {0x3F, 0, 0, 0, 0, 1u << 0, 0};
    float held, missing, off;
    start(10, &vanilla, &none, 0, NULL);
    step(200);
    off = jump_rise();
    start(10, &noJump, &none, 0, NULL);
    step(200);
    missing = jump_rise();
    start(10, &noJump, &jump, 0, NULL);
    step(200);
    held = jump_rise();
    check(off > 20.0f, "with Jump not an item, A jumps");
    check(missing < 1.0f, "with Jump an item and missing, A does not jump");
    check(held > 20.0f && held == off, "with the Jump item held, A jumps as in the game");
}

/* Fear 1's push block (tag 186): the glove walks into it from the west for 150 frames. Returns how far it moved. */
static float push_block(const G64ApMode *mode, const G64ApItems *items) {
    EngineInput in;
    float x0, y0, z0, x, y, z;
    int f;
    start(30, mode, items, 0, NULL);
    step(60);
    if (!G64ApPlatformPlace(186, &x0, &y0, &z0))
        return -1.0f;
    G64PlacePlayer(0, x0 - 53.0f, y0 + 25.0f, z0);
    for (f = 0; f < 60; f++) {
        memset(&in, 0, sizeof in);
        engine_step(engine, &in);
    }
    for (f = 0; f < 150; f++) {
        memset(&in, 0, sizeof in);
        in.x = 74;
        in.y = 31;
        engine_step(engine, &in);
    }
    G64ApPlatformPlace(186, &x, &y, &z);
    return x - x0;
}

static void push_case(void) {
    G64ApMode noPush = {0, 0, 7, 0, 1u << 6, 0, 0, {0}, {0}, {0}, 0}, vanilla = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {0x3F, 0, 0, 0, 0, 0, 0}, push = {0x3F, 0, 0, 0, 0, 1u << 6, 0};
    float off = push_block(&vanilla, &none), missing = push_block(&noPush, &none), held = push_block(&noPush, &push);
    char what[160];
    snprintf(what, sizeof what, "Fear 1's push block: %.1f with Push not an item, %.1f missing, %.1f held", off, missing,
             held);
    check(off > 50.0f && missing == 0.0f && held == off, what);
}

/* R's next form, as a pick-up number: the form's number + 6, or -1 for the Rubber Ball. */
static void balls_case(void) {
    G64ApMode forms = {0, 0, 7, 0, 0, 1, 1, {0}, {0}, {0}, 0}, noPower = {0, 0, 7, 0, 0, 1, 0, {0}, {0}, {0}, 0}, vanilla = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems none = {0x3F, 0, 0, 0, 0, 0, 0}, bearing = {0x3F, 0, 0, 0, 0, 0, 1u << 3},
               all = {0x3F, 0, 0, 0, 0, 0, (1u << 1) | (1u << 2) | (1u << 3) | (1u << 6)};
    int cycle[7], i, same = 1;
    start(10, &vanilla, &none, 0, NULL);
    G64ApBallCycle(cycle);
    for (i = 0; i < 7; i++)
        same &= G64ApNextBall(i) == cycle[i];
    check(same, "with ball forms not items, R's cycle is the game's");
    start(10, &forms, &none, 0, NULL);
    check(G64ApNextBall(0) == -1, "with no ball items, R keeps the Rubber Ball");
    start(10, &forms, &bearing, 0, NULL);
    check(G64ApNextBall(0) == 9 && G64ApNextBall(3) == -1, "with the Ball Bearing alone, R goes Rubber, Bearing, Rubber");
    start(10, &forms, &all, 0, NULL);
    check(G64ApNextBall(0) == 7 && G64ApNextBall(1) == 9 && G64ApNextBall(3) == 12 && G64ApNextBall(6) == 8
              && G64ApNextBall(2) == -1,
          "with every ball item, R goes Rubber, Bowling, Bearing, Crystal, Power, Rubber");
    start(10, &noPower, &all, 0, NULL);
    check(G64ApNextBall(6) == -1, "with Power Ball off, the Crystal Ball goes back to Rubber");
    check(G64ApNextBall(4) == -1 && G64ApNextBall(5) == -1, "the beach ball and the snowball go back to Rubber");

    /* In the game: R's change with the Ball Bearing alone. */
    start(10, &forms, &bearing, 0, NULL);
    step(200);
    G64TestChangeBall(0);
    step(60);
    i = G64PlayerBallType(0);
    G64TestChangeBall(0);
    step(60);
    check(i == 3 && G64PlayerBallType(0) == 0, "in the game, R turns the ball to the Ball Bearing and back to Rubber");
}

static void entrances_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {0x3F, 0, 0, 0, 0, 0, 0};
    G64Save save = {0, 0, 1, 1, 0, 0};
    float x, y, z;
    int f, level, world, chained, back, backWorld, hub, door;

    /* The Atlantis portal leads to the Pirates wayroom. */
    mode.portalTo[0] = 1 + 2;
    start(0, &mode, &items, 0, &save);
    step(100);
    G64ApExitPlace(6, &x, &y, &z);
    for (f = 0; f < 600 && G64ApLevel() <= 7; f++) {
        if (f < 60)
            G64PlacePlayer(0, x, y + 10.0f, z);
        step(1);
    }
    check(G64ApLevel() == WAYROOM && G64ApWorld() == 3, "the Atlantis portal leads to the Pirates wayroom");
    step(100);
    ExitLevel(13, 1, 1);
    hub = next_level();
    step(100);
    {
        float px, py, pz, ax, ay, az, bx, by, bz, da, db;
        G64PlayerPosition(0, &px, &py, &pz);
        G64ApExitPlace(6, &ax, &ay, &az);
        G64ApExitPlace(8, &bx, &by, &bz);
        da = (px - ax) * (px - ax) + (pz - az) * (pz - az);
        db = (px - bx) * (px - bx) + (pz - bz) * (pz - bz);
        check(hub >= 0 && hub <= 7 && da < db, "back from the Pirates wayroom, the glove stands at the Atlantis portal");
    }

    /* Atlantis's level 1 door leads to Carnival 3, whose end leads to Prehistoric 1. The bonus's door leads to
       Carnival's bonus, which ends in the Atlantis wayroom. */
    memset(mode.portalTo, 0, sizeof mode.portalTo);
    mode.slotTo[0] = 1 + 7;
    mode.slotTo[1] = 1 + 15;
    mode.slotTo[4] = 1 + 9;
    mode.slotTo[3] = 1 + 23;
    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    ExitLevel(16, 1, 1);
    level = next_level();
    step(100);
    ExitLevel(1, 1, 1);
    chained = next_level();
    check(level == 17, "Atlantis's level 1 door leads to Carnival 3");
    check(chained == 25, "Carnival 3's end, behind Atlantis's level 1 door, leads to the level behind level 2's door");

    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    ExitLevel(20, 1, 1);
    level = next_level();
    step(100);
    ExitLevel(5, 1, 1);
    back = next_level();
    backWorld = G64ApWorld();
    check(level == 19 && back == WAYROOM && backWorld == 1,
          "the bonus door leads to Carnival's bonus, and its end back to the Atlantis wayroom");

    /* The boss door leads to the Fear boss; its end goes back to the hub. */
    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    ExitLevel(19, 1, 1);
    level = next_level();
    step(100);
    ExitLevel(3, 1, 1);
    hub = next_level();
    check(level == 33 && hub >= 0 && hub <= 7 && G64ApWorld() == 0, "the boss door leads to the Fear boss, and its end to the hub");

    /* A bonus behind level 1's door that is lost goes back to the wayroom, not on to level 2's. */
    mode.slotTo[0] = 1 + 9;
    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    ExitLevel(16, 1, 1);
    level = next_level();
    step(100);
    ExitLevel(5, 1, 0);
    back = next_level();
    check(level == 19 && back == WAYROOM && G64ApWorld() == 1, "a lost bonus behind level 1's door goes back to the wayroom");
    mode.slotTo[0] = 1 + 7;

    /* Level 2's door opens when the level behind level 1's door is done. */
    save.levels = 1u << 7;
    start(WAYROOM, &mode, &items, 1, &save);
    door = G64ApDoorSunk(1);
    save.levels = 1u << 0;
    start(WAYROOM, &mode, &items, 1, &save);
    check(door && !G64ApDoorSunk(1), "level 2's door opens when the level behind level 1's door is done");
    save.levels = 0;
    (void)world;
}

/* The portraits' flyovers (docs/archipelago.md, "The portraits' flyovers"). */
static int flyJobs;
static void fly_count(void *ctx, int job, const void *tasks, int count) {
    (void)ctx;
    (void)job;
    (void)tasks;
    flyJobs += count > 0;
}

static void portraits_case(void) {
    /* The doors of Atlantis and Pirates lead to levels of other worlds; the moved levels' own doors lead back. */
    static const int to[30] = {7, 15, 22, 13, 24, 5, 6, 0, 8, 9, 10, 11, 12, 3, 14,
                               1, 16, 17, 18, 19, 20, 21, 2, 23, 4, 25, 26, 27, 28, 29};
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {0x3F, 0, 0, 0, 0, 0, 0};
    G64Save save = {0, 0, 1, 1, 0, 0};
    float pos[5][3];
    int level[5], n, k, j, w, match, distinct, drawn, led;
    unsigned image[5], before, after;
    uint64_t hashBefore;
    char text[300];
    for (k = 0; k < 30; k++)
        mode.slotTo[k] = (signed char)(1 + to[k]);
    for (w = 1; w <= 3; w += 2) {
        start(WAYROOM, &mode, &items, w, &save);
        step(50);
        n = G64ApPortraits(pos, level, image, 5);
        match = distinct = 1;
        for (k = 0; k < n; k++) {
            match &= level[k] == G64ApSlotLevel(to[(w - 1) * 5 + k]);
            for (j = 0; j < k; j++)
                distinct &= image[j] != image[k];
            distinct &= image[k] != 0;
        }
        snprintf(text, sizeof text,
                 "world %d's wayroom has %d portraits, each with the level its door leads to in the seed (%d), and "
                 "a picture of its own (%d)", w, n, match, distinct);
        check(n == 5 && match && distinct, text);
    }
    /* Atlantis's: the doors lead where the portraits say. */
    led = 1;
    for (k = 0; k < 5; k += 3) {
        start(WAYROOM, &mode, &items, 1, &save);
        step(50);
        n = G64ApPortraits(pos, level, image, 5);
        ExitLevel(16 + k, 1, 1);
        led &= n == 5 && next_level() == level[k];
    }
    check(led, "Atlantis's level 1 and boss doors lead to the levels their portraits show");
    /* The flyovers of Atlantis's five portraits, drawn as the client draws them, change nothing in the game. */
    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    n = G64ApPortraits(pos, level, image, 5);
    before = port_hash_ram();
    hashBefore = engine_hash(engine);
    {
        g64_flyover *f = g64_flyover_new(engine, boot);
        flyJobs = 0;
        drawn = f ? g64_flyover_render(f, level, n, 3.0, n, fly_count, NULL) : 0;
        g64_flyover_free(f);
    }
    after = port_hash_ram();
    snprintf(text, sizeof text, "the flyovers of the %d portraits drawn %d, with lists %d; the state kept %d", n, drawn,
             flyJobs, after == before && engine_hash(engine) == hashBefore);
    check(n == 5 && drawn == 5 && flyJobs == 5 && after == before && engine_hash(engine) == hashBefore, text);
    /* None outside a wayroom. */
    start(10, &mode, &items, 1, &save);
    check(G64ApPortraits(pos, level, image, 5) == 0, "Atlantis 1 has no portraits");
    /* Without moved entrances, each portrait plays its door's own level: in Atlantis's and Space's wayrooms (Space's
       doors lead to the boss and bonus levels of the other branch of G64ApSlotLevel). */
    memset(mode.slotTo, 0, sizeof mode.slotTo);
    for (w = 1; w <= 6; w += 5) {
        start(WAYROOM, &mode, &items, w, &save);
        step(50);
        n = G64ApPortraits(pos, level, image, 5);
        match = 1;
        for (k = 0; k < n; k++)
            match &= level[k] == G64ApSlotLevel((w - 1) * 5 + k);
        snprintf(text, sizeof text,
                 "without moved entrances, world %d's wayroom has %d portraits, each with its door's own level (%d)",
                 w, n, match);
        check(n == 5 && match, text);
    }
    /* Atlantis's own levels' flyovers change nothing in the game either. */
    start(WAYROOM, &mode, &items, 1, &save);
    step(50);
    n = G64ApPortraits(pos, level, image, 5);
    before = port_hash_ram();
    hashBefore = engine_hash(engine);
    {
        g64_flyover *f = g64_flyover_new(engine, boot);
        flyJobs = 0;
        drawn = f ? g64_flyover_render(f, level, n, 3.0, n, fly_count, NULL) : 0;
        g64_flyover_free(f);
    }
    after = port_hash_ram();
    snprintf(text, sizeof text,
             "without moved entrances, the flyovers of the %d portraits drawn %d, with lists %d; the state kept %d", n,
             drawn, flyJobs, after == before && engine_hash(engine) == hashBefore);
    check(n == 5 && drawn == 5 && flyJobs == 5 && after == before && engine_hash(engine) == hashBefore, text);
    /* None with the mode off: outside Archipelago, the portraits stay the game's. */
    start(WAYROOM, NULL, NULL, 1, &save);
    step(50);
    check(G64ApPortraits(pos, level, image, 5) == 0, "with the mode off, the wayroom's portraits stay the game's");
}

/* The glove stands on Atlantis 3's first warp pad (into the secret room) until it has moved far or the level has
   changed. Returns the level; where the glove is then goes to at. */
static int take_warp(const G64ApMode *mode, const G64ApItems *items, float *at) {
    float pad[3], arrival[3], x, y, z;
    int warp, flags, f;
    start(12, mode, items, 1, NULL);
    step(100);
    if (!G64ApWarpInfo(0, &warp, pad, arrival, &flags))
        return -1;
    for (f = 0; f < 900; f++) {
        if (f < 40 && G64ApLevel() == 12)
            G64PlacePlayer(0, pad[0], pad[1] + 10.0f, pad[2]);
        step(1);
    }
    G64PlayerPosition(0, &x, &y, &z);
    at[0] = x;
    at[1] = y;
    at[2] = z;
    return G64ApLevel();
}

static float far(const float *a, const float *b) {
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}

static void warps_case(void) {
    G64ApMode mode = {0, 0, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {0x3F, 0, 0, 0, 0, 0, 0};
    float pad[3], own[3], second[3], fear[3], at[3];
    int warp, flags, level, lives;

    start(12, &mode, &items, 1, NULL);
    check(G64ApWarpCount() == 2 && G64ApWarpInfo(0, &warp, pad, own, &flags) && warp == 0
              && G64ApWarpInfo(1, &warp, pad, second, &flags) && warp == 1,
          "Atlantis 3 has warps 0 and 1");
    start(32, &mode, &items, 1, NULL);
    check(G64ApWarpCount() == 1 && G64ApWarpInfo(0, &warp, pad, fear, &flags) && warp == 8, "Fear 3 has warp 8");
    start(34, &mode, &items, 1, NULL);
    check(G64ApWarpCount() == 0, "Fear Bonus's edges are no warps");

    level = take_warp(&mode, &items, at);
    check(level == 12 && far(at, own) < 300.0f * 300.0f, "unlinked, Atlantis 3's first warp arrives in the secret room");
    mode.warpTo[0] = 1 + 1;
    level = take_warp(&mode, &items, at);
    check(level == 12 && far(at, second) < 300.0f * 300.0f,
          "linked in its level, the first warp arrives where the second arrives");
    mode.warpTo[0] = 1 + 8;
    lives = G64ApLives();
    level = take_warp(&mode, &items, at);
    check(level == 32 && far(at, fear) < 300.0f * 300.0f && G64ApLives() >= lives,
          "linked to Fear 3, the first warp leads to Fear 3's arrival point, with no life lost");
    /* Fear 3's teleport door takes only a glove that holds the ball. Linked, it leads to Atlantis 3's secret room. */
    mode.warpTo[0] = 0;
    mode.warpTo[8] = 1 + 0;
    start(32, &mode, &items, 1, NULL);
    step(100);
    G64ApWarpInfo(0, &warp, pad, fear, &flags);
    lives = G64ApLives();
    for (level = 0; level < 600 && G64ApLevel() == 32; level++) {
        if (level < 40)
            G64ApArrive(pad[0], pad[1], pad[2]);
        step(1);
    }
    step(300);
    G64PlayerPosition(0, &at[0], &at[1], &at[2]);
    check(G64ApLevel() == 12 && far(at, own) < 300.0f * 300.0f && G64ApLives() >= lives,
          "Fear 3's door, taken with the ball and linked to Atlantis 3, leads to the secret room");
    start(12, NULL, NULL, 1, NULL);
    check(G64ApWarpCount() == 0, "with the mode off, no warp is found");
}

/* Kept garibs: garibs an earlier visit took are gone on the next visit and count toward the level's total. */
static void kept_garibs_case(void) {
    G64ApMode keep = {0, 1, 7, 0, 0, 0, 0, {0}, {0}, {0}, 1}, plain = {0, 1, 7, 0, 0, 0, 0, {0}, {0}, {0}, 0};
    G64ApItems items = {0x3F, 0, 0, 0, 0, 0, 0};
    float x, y, z;
    int n, other, some, all, none, taken;

    /* The glove takes a garib of Atlantis 1: a location and a garib held, also without Garibsanity. */
    keep.garibsanity = 0;
    start(10, &keep, &items, 1, NULL);
    step(100);
    G64GaribPlace(0, &x, &y, &z);
    for (n = 0; n < 30; n++) {
        G64PlacePlayer(0, x, y, z);
        step(1);
    }
    {
        G64ApEvent e;
        n = other = 0;
        while (G64ApTakeEvent(&e))
            if (e.kind == EVENT_LOCATION && e.value >= 100 && e.value < 150)
                n++;
    }
    taken = G64ApGaribsHeld();
    check(n >= 1 && taken == n, "kept garibs: a garib taken is kept as a location, also without Garibsanity");
    keep.garibsanity = 1;

    start(10, &keep, &items, 1, NULL);
    for (n = 0; n < 5; n++)
        G64ApSetGaribTaken(0, n);
    step(60);
    some = G64ApGaribsHeld();
    start(10, &keep, &items, 1, NULL);
    for (n = 0; n < 128; n++)
        G64ApSetGaribTaken(0, n);
    step(60);
    all = G64ApGaribsHeld();
    start(10, &plain, &items, 1, NULL);
    for (n = 0; n < 128; n++)
        G64ApSetGaribTaken(0, n);
    step(60);
    none = G64ApGaribsHeld();
    {
        char what[160];
        snprintf(what, sizeof what, "kept garibs: 5 taken before give %d held at the level's start, all taken give %d, and %d without the option",
                 some, all, none);
        check(some >= 1 && some <= 5 && all > 30 && all <= counts[0] && none == 0, what);
    }
    n = events(EVENT_LOCATION, 100, &other);
    check(n == 0, "kept garibs: a garib that was already taken is not sent again");
}

static void off_case(void) {
    G64ApEvent e;
    int n = 0;
    start(10, NULL, NULL, 0, NULL);
    step(100);
    G64KillPlayer(0);
    step(300);
    while (G64ApTakeEvent(&e))
        n++;
    check(n == 0, "with the mode off, a death raises no event");
    check(G64ApGive(GIVE_LIFE) == 0, "with the mode off, no item is queued");
}

int main(int argc, char **argv) {
    EngineOptions opt;
    char err[256];
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (ap ROM)\n");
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
    if (!boot) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(engine, boot);
    counts_case();
    garib_case();
    portals_case();
    doors_case();
    door_chain_case();
    crystals_case();
    events_case();
    items_case();
    deathlink_case();
    start_case();
    gates_case();
    moves_case();
    push_case();
    balls_case();
    entrances_case();
    portraits_case();
    warps_case();
    kept_garibs_case();
    off_case();
    G64ApSetMode(NULL);
    printf("%s the Archipelago mode's game side\n", failed ? "FAIL" : "ok  ");
    engine_free(engine);
    return failed;
}
