/* g64coopdx: Glod's racers (g64pod.c; docs/podrace/plan.md, section 5), as plain tables and pure functions. The
   names, the pods and the numbers are Glod's own. tests/net/podroster_test.c tests it without the game. The game
   compiles it as C++ too.

   Each racer has seven stats in the order of g64podphys.h: top speed, acceleration, turning, traction, air brake,
   cooling and repair. A racer's stats sum to 700, give or take 40. A strong stat is 130 to 160 and a weak one 50 to
   70. The Wizard's sum is 980. */
#ifndef G64PODROSTER_H
#define G64PODROSTER_H

#include <stdint.h>

#define G64PR_RACERS 24
#define G64PR_NAME 14 /* the longest name with its end */

/* How a racer opens: from the start, by a win in the tournament, or by a secret. */
enum { G64PR_OPEN, G64PR_LOCKED, G64PR_SECRET };

typedef struct {
    char name[G64PR_NAME];
    char pod[G64PR_NAME + 4];
    int32_t stats[7];
    int32_t open;
    uint32_t color; /* the racer's color on the map and the places */
} G64PRRacer;

static const G64PRRacer g64prRacers[G64PR_RACERS] = {
    {"GLOVER", "PALM ROCKET", {105, 105, 105, 100, 95, 95, 95}, G64PR_OPEN, 0xD83030},
    {"FINN", "BUBBLER", {60, 110, 110, 150, 95, 90, 85}, G64PR_OPEN, 0x96D2F0},
    {"PINCH", "CLAWBARGE", {100, 100, 65, 110, 150, 90, 85}, G64PR_OPEN, 0xF06E5A},
    {"GIGGLES", "BIG TOP", {105, 150, 110, 100, 90, 60, 85}, G64PR_OPEN, 0xE8C020},
    {"QUACKERS", "SHOOTING GALLERY", {100, 105, 150, 110, 95, 85, 55}, G64PR_OPEN, 0xF0F0E8},
    {"BARNACLE", "PLANK RUNNER", {150, 95, 95, 60, 100, 105, 95}, G64PR_OPEN, 0x8A5A30},
    {"SQUAWK", "CROWS NEST", {95, 110, 145, 110, 65, 90, 85}, G64PR_OPEN, 0x30B040},
    {"RUMBLE", "FOSSIL FURY", {155, 100, 60, 100, 95, 95, 95}, G64PR_OPEN, 0xE6DCBE},
    {"UGG", "STONE ROLLER", {105, 60, 95, 110, 100, 90, 140}, G64PR_OPEN, 0x968C82},
    {"WISP", "LANTERN", {105, 105, 100, 65, 95, 145, 85}, G64PR_OPEN, 0xFFE060},
    {"HEXA", "CAULDRON", {100, 145, 105, 100, 100, 95, 55}, G64PR_OPEN, 0xB040C0},
    {"ZORP", "SAUCER SLED", {100, 100, 105, 145, 100, 60, 90}, G64PR_OPEN, 0x30C0C0},
    {"RIVET", "TIN CAN", {60, 100, 100, 110, 100, 100, 130}, G64PR_OPEN, 0xF08020},
    {"THIMBLE", "SEWING KIT", {105, 65, 105, 100, 95, 140, 90}, G64PR_OPEN, 0xF08CAA},
    {"SPOOL", "BOBBIN", {100, 105, 105, 140, 60, 95, 95}, G64PR_OPEN, 0x3060D8},
    {"BUTTON", "FOUR HOLES", {95, 95, 95, 95, 95, 95, 95}, G64PR_OPEN, 0x28326E},
    {"MITZI", "SNOWDRIFT", {65, 110, 155, 110, 95, 95, 95}, G64PR_LOCKED, 0xC83C3C},
    {"KNOTTY", "TANGLE", {105, 155, 105, 60, 95, 100, 105}, G64PR_LOCKED, 0xA040C0},
    {"SOCKEYE", "HEEL TOE", {160, 105, 100, 95, 100, 105, 60}, G64PR_LOCKED, 0x50C060},
    {"GARIBALDI", "STAR CARD", {110, 105, 60, 105, 100, 155, 95}, G64PR_LOCKED, 0xE6B428},
    {"BOLT", "SPARK COIL", {160, 110, 100, 100, 95, 55, 105}, G64PR_LOCKED, 0x80F0FF},
    {"CROSS-STITCH", "FIST", {150, 100, 140, 100, 95, 95, 55}, G64PR_LOCKED, 0x404048},
    {"THE BALL", "BOUNCE", {100, 150, 150, 100, 50, 95, 95}, G64PR_SECRET, 0xFF5050},
    {"THE WIZARD", "SPELLBOOK", {140, 140, 140, 140, 140, 140, 140}, G64PR_SECRET, 0x7060FF},
};

/* The racers open at the start, as bits. */
static inline uint32_t g64pr_open_mask(void) {
    uint32_t m = 0;
    int32_t k;
    for (k = 0; k < G64PR_RACERS; k++)
        if (g64prRacers[k].open == G64PR_OPEN)
            m |= 1u << k;
    return m;
}

/* The next open racer from at, stepping by dir (1 or -1) round the roster. at itself when no other is open. */
static inline int32_t g64pr_step(int32_t at, int32_t dir, uint32_t open) {
    int32_t k, r = at;
    for (k = 0; k < G64PR_RACERS; k++) {
        r = (r + (dir < 0 ? G64PR_RACERS - 1 : 1)) % G64PR_RACERS;
        if (open & (1u << r))
            return r;
    }
    return at;
}

/* A racer that is open, nearest after at: at itself when it is open. 0 when none is. */
static inline int32_t g64pr_valid(int32_t at, uint32_t open) {
    if (at < 0 || at >= G64PR_RACERS)
        at = 0;
    if (open & (1u << at))
        return at;
    if (!(open & ((1u << G64PR_RACERS) - 1)))
        return 0;
    return g64pr_step(at, 1, open);
}

/* The bots' racers: count of them, each from the open racers that no one has yet (taken, as bits), in an order from
   the seed. When every open racer is taken, the rest start again from the open ones. Each seed's order is the same on
   every machine. */
static inline void g64pr_bot_racers(uint32_t open, uint32_t taken, uint32_t seed, int32_t count, int32_t *out) {
    int32_t k, n = 0, order[G64PR_RACERS], pool = 0;
    uint32_t s = seed ? seed : 1u;
    for (k = 0; k < G64PR_RACERS; k++)
        if (open & (1u << k))
            order[pool++] = k;
    if (pool == 0) {
        order[0] = 0;
        pool = 1;
    }
    /* A shuffle from the seed: a step of xorshift for each swap. */
    for (k = pool - 1; k > 0; k--) {
        int32_t j, t;
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        j = (int32_t)(s % (uint32_t)(k + 1));
        t = order[k], order[k] = order[j], order[j] = t;
    }
    for (k = 0; k < pool && n < count; k++)
        if (!(taken & (1u << order[k])))
            out[n++] = order[k];
    for (k = 0; n < count; k = (k + 1) % pool)
        out[n++] = order[k];
}

/* A part's bonus to its stat: each grade above 1 adds G64PR_GRADE_ADD at full condition, times the condition in
   percent. The grade is cut to 1 .. cap (1 .. G64PR_GRADES) and the condition to 0 .. 100. 0 to 60. */
#define G64PR_GRADES 6
#define G64PR_GRADE_ADD 12
static inline int32_t g64pr_part_bonus(int32_t grade, int32_t cond, int32_t cap) {
    int32_t top = cap < 1 ? 1 : cap > G64PR_GRADES ? G64PR_GRADES : cap;
    int32_t g = grade < 1 ? 1 : grade > top ? top : grade;
    int32_t c = cond < 0 ? 0 : cond > 100 ? 100 : cond;
    return (g - 1) * G64PR_GRADE_ADD * c / 100;
}

#endif
