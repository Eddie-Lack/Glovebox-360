/* Glod's tournament, shops and money, as plain tables and pure functions (docs/podrace/plan.md, sections 6, 7 and
 * 9). The menus (this machine's) use them; tests/net/podecon_test.c tests them without the game. Every number is
 * Glod's own. Money is garibs. */
#ifndef G64_PODECON_H
#define G64_PODECON_H

#include <stdint.h>
#include <string.h>

#include "../../weemitt/src/game/g64podroster.h"

#define G64PE_LINES 7       /* part lines, one for each stat, in the stats' order */
#define G64PE_GRADES G64PR_GRADES       /* grade 1 is the stock part */
#define G64PE_GRADE_ADD G64PR_GRADE_ADD /* each grade above 1 adds this to its stat at full condition */
#define G64PE_CIRCUITS 8
#define G64PE_RACES_MAX 8   /* the most races in a circuit */
#define G64PE_RACERS 12     /* a tournament race: the player and 11 bots */
#define G64PE_DIFFS 4       /* ROOKIE, PRO, ACE, WIZARD */
#define G64PE_JUNK 6        /* parts on sale in the junkyard */
#define G64PE_HELPERS 4
#define G64PE_GO_ON 4       /* a race must end in this place or better to go on */
#define G64PE_TOP 3         /* a circuit in this place or better opens the next */

/* The levels of each circuit's races, in order; -1 past the last. Every race is on a road (docs/podrace/redesign.md):
   the practice road, three hub levels and three levels of each world. The Crystal Cup races each world's long track
   again. */
static const int8_t g64peCircuits[G64PE_CIRCUITS][G64PE_RACES_MAX] = {
    {9, 0, 1, 8, -1, -1, -1, -1},       /* Castle Cup */
    {10, 11, 12, -1, -1, -1, -1, -1},   /* Atlantis Cup */
    {15, 16, 17, -1, -1, -1, -1, -1},   /* Carnival Cup */
    {20, 21, 22, -1, -1, -1, -1, -1},   /* Pirates Cup */
    {25, 26, 27, -1, -1, -1, -1, -1},   /* Prehistoric Cup */
    {30, 31, 32, -1, -1, -1, -1, -1},   /* Fear Cup */
    {35, 36, 37, -1, -1, -1, -1, -1},   /* Space Cup */
    {12, 17, 22, 27, 32, 37, -1, -1},   /* Crystal Cup: each world's long track again */
};

static const char *const g64peCircuitNames[G64PE_CIRCUITS] = {
    "CASTLE CUP", "ATLANTIS CUP", "CARNIVAL CUP", "PIRATES CUP", "PREHISTORIC CUP", "FEAR CUP", "SPACE CUP",
    "CRYSTAL CUP"};

/* Each level's track name, by level number (docs/podrace/plan.md, "The track list"). */
#define G64PE_LEVELS 43
static const char *const g64peTrackNames[G64PE_LEVELS] = {
    "CASTLE LAWN", "MOAT RUN", "TOWER SPRINT", "FOUNTAIN LOOP", "GARDEN GAUNTLET", "BRIDGE DASH", "COURTYARD KART",
    "GRAND CASTLE", "CRYSTAL CAVE", "PRACTICE RUN", "SHALLOWS", "PIPEWORKS", "WHALE RUN", "SHARK POOL",
    "BUBBLE CHUTE", "MIDWAY", "FUN HOUSE", "BIG WHEEL", "RINGMASTERS RING", "COASTER", "HARBOR", "COVE",
    "SHIPWRECK", "CANNON DECK", "TREASURE SLIDE", "TAR PITS", "LAVA FALLS", "FOSSIL CANYON", "VOLCANO RING",
    "BONE RUN", "GRAVEYARD", "HAUNTED HALL", "CRYPT CLIMB", "MOON COURT", "SPOOK SLIDE", "LAUNCH PAD", "MOON BASE",
    "ASTEROID BELT", "DOCKING RING", "WARP TUNNEL", "CORE RING", "STAR SLIDE", "WAYROOM"};

/* The locked racers' home tracks: a win there opens the racer. -1 for a racer with none. */
static const int8_t g64peHome[G64PR_RACERS] = {
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    25, /* Mitzi: Tar Pits */
    16, /* Knotty: Fun House */
    20, /* Sockeye: Harbor */
    8,  /* Garibaldi: Crystal Cave */
    31, /* Bolt: Haunted Hall */
    37, /* Cross-Stitch: Asteroid Belt */
    -1, -1};

/* Points for places 1 to 8. */
static const int32_t g64pePoints[9] = {0, 10, 8, 6, 5, 4, 3, 2, 1};

/* The prize splits, in percent for places 1 to 4. */
enum { G64PE_SHARE, G64PE_TOP3, G64PE_WINNER, G64PE_SPLITS };
static const int32_t g64peSplit[G64PE_SPLITS][5] = {{0, 40, 28, 20, 12}, {0, 60, 28, 12, 0}, {0, 100, 0, 0, 0}};

/* A new part's price by grade. Grade 2 costs 150, and each grade above about 1.9 times the one before. */
static const int32_t g64pePrice[G64PE_GRADES + 1] = {0, 0, 150, 285, 540, 1030, 1955};

typedef struct {
    int32_t grade; /* 1 to 6 */
    int32_t cond;  /* condition, 0 to 100 */
} G64PEPart;

typedef struct {
    int32_t line, grade, cond, price;
} G64PEJunk;

/* A stat from the racer's base and its part: the grade's bonus times the condition. 0 to 200. */
static inline int32_t g64pe_stat(int32_t base, G64PEPart part) {
    int32_t v = base + g64pr_part_bonus(part.grade, part.cond, G64PE_GRADES);
    return v < 0 ? 0 : v > 200 ? 200 : v;
}

/* A race's purse: 600 in the first circuit, 150 more for each circuit after, times 1, 1.5, 2.25 or 3 for
   the difficulty. */
static inline int32_t g64pe_purse(int32_t circuit, int32_t diff) {
    static const int32_t times[G64PE_DIFFS] = {100, 150, 225, 300};
    int32_t base = 600 + 400 * circuit;
    if (diff < 0 || diff >= G64PE_DIFFS)
        diff = 0;
    return base * times[diff] / 100;
}

/* The prize for a place, from the purse and the split. */
static inline int32_t g64pe_prize(int32_t purse, int32_t split, int32_t place) {
    if (split < 0 || split >= G64PE_SPLITS || place < 1 || place > 4)
        return 0;
    return purse * g64peSplit[split][place] / 100;
}

/* A part's trade-in: 40% of its price, times its condition. Stock parts are worth nothing. */
static inline int32_t g64pe_trade_in(G64PEPart part) {
    if (part.grade < 2 || part.grade > G64PE_GRADES)
        return 0;
    return g64pePrice[part.grade] * 40 / 100 * part.cond / 100;
}

/* The next helper's price, with n hired: 200, then 100 more for each. 0 when all 4 are hired. */
static inline int32_t g64pe_helper_price(int32_t n) {
    return n < 0 || n >= G64PE_HELPERS ? 0 : 200 + 100 * n;
}

/* The shop's repair of a part to 100%: 1 garib for each 1%. */
static inline int32_t g64pe_repair_price(G64PEPart part) {
    return part.grade < 2 ? 0 : 100 - part.cond;
}

/* The race's seed's random numbers: xorshift, never 0. */
static inline uint32_t g64pe_next(uint32_t *s) {
    uint32_t x = *s ? *s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* The junkyard's parts after a race, from its seed: grades 2 to 5, condition 25% to 80%, at 30% of new times the
   condition. */
static inline void g64pe_junkyard(uint32_t seed, G64PEJunk out[G64PE_JUNK]) {
    uint32_t s = seed ^ 0x6A09E667u;
    int32_t k;
    for (k = 0; k < G64PE_JUNK; k++) {
        out[k].line = (int32_t)(g64pe_next(&s) % G64PE_LINES);
        out[k].grade = 2 + (int32_t)(g64pe_next(&s) % 4);
        out[k].cond = 25 + (int32_t)(g64pe_next(&s) % 56);
        out[k].price = g64pePrice[out[k].grade] * 30 / 100 * out[k].cond / 100;
        if (out[k].price < 1)
            out[k].price = 1;
    }
}

/* The wear of a race on the parts: damage (the engines' wear taken in the race, in the physics' units) takes 1% of
   condition for each 4 units, each 1% from a part above grade 1 chosen at random from the seed. Each explosion then
   takes 15% from one such part. Then each helper mends 10% of the most worn part. */
static inline void g64pe_wear(G64PEPart parts[G64PE_LINES], int32_t damage, int32_t explosions, int32_t helpers,
                       uint32_t seed) {
    uint32_t s = seed ^ 0xBB67AE85u;
    int32_t worn[G64PE_LINES], n = 0, k, loss;
    for (k = 0; k < G64PE_LINES; k++)
        if (parts[k].grade >= 2)
            worn[n++] = k;
    if (n > 0) {
        for (loss = damage / 4; loss > 0; loss--) {
            G64PEPart *p = &parts[worn[g64pe_next(&s) % (uint32_t)n]];
            p->cond = p->cond > 0 ? p->cond - 1 : 0;
        }
        for (k = 0; k < explosions; k++) {
            G64PEPart *p = &parts[worn[g64pe_next(&s) % (uint32_t)n]];
            p->cond = p->cond > 15 ? p->cond - 15 : 0;
        }
    }
    for (k = 0; k < helpers && k < G64PE_HELPERS; k++) {
        int32_t j, most = -1;
        for (j = 0; j < G64PE_LINES; j++)
            if (parts[j].grade >= 2 && parts[j].cond < 100 && (most < 0 || parts[j].cond < parts[most].cond))
                most = j;
        if (most < 0)
            break;
        parts[most].cond = parts[most].cond + 10 > 100 ? 100 : parts[most].cond + 10;
    }
}

/* The number of races in a circuit. */
static inline int32_t g64pe_races(int32_t circuit) {
    int32_t n = 0;
    if (circuit < 0 || circuit >= G64PE_CIRCUITS)
        return 0;
    while (n < G64PE_RACES_MAX && g64peCircuits[circuit][n] >= 0)
        n++;
    return n;
}

/* Each difficulty's circuits: the best place in each, 0 for none. */
typedef struct {
    int32_t best[G64PE_DIFFS][G64PE_CIRCUITS];
} G64PEProgress;

/* 1 when the circuit may be run at this difficulty: the first always, the next six once the one before ended in
   the top 3, and the Crystal Cup once the other seven were won. */
static inline int32_t g64pe_circuit_open(const G64PEProgress *g, int32_t diff, int32_t circuit) {
    int32_t k;
    if (diff < 0 || diff >= G64PE_DIFFS || circuit < 0 || circuit >= G64PE_CIRCUITS)
        return 0;
    if (circuit == 0)
        return 1;
    if (circuit < G64PE_CIRCUITS - 1) {
        int32_t b = g->best[diff][circuit - 1];
        return b >= 1 && b <= G64PE_TOP;
    }
    for (k = 0; k < G64PE_CIRCUITS - 1; k++)
        if (g->best[diff][k] != 1)
            return 0;
    return 1;
}

/* 1 when the difficulty may be chosen: ROOKIE and PRO always, ACE once every circuit was won at PRO, WIZARD once
   every circuit was won at ACE. */
static inline int32_t g64pe_diff_open(const G64PEProgress *g, int32_t diff) {
    int32_t k;
    if (diff < 0 || diff >= G64PE_DIFFS)
        return 0;
    if (diff <= 1)
        return 1;
    for (k = 0; k < G64PE_CIRCUITS; k++)
        if (g->best[diff - 1][k] != 1)
            return 0;
    return 1;
}

/* A circuit's standings: the points of each racer (by roster number) so far. The places from 1, best first; a tie
   goes to the better place in the last race, then to the lower roster number. order holds the roster numbers. */
static inline void g64pe_standings(const int32_t points[G64PR_RACERS], const int32_t last[G64PR_RACERS], uint32_t in,
                            int32_t *order, int32_t *count) {
    int32_t n = 0, k, j;
    for (k = 0; k < G64PR_RACERS; k++)
        if (in & (1u << k))
            order[n++] = k;
    for (k = 1; k < n; k++)
        for (j = k; j > 0; j--) {
            int32_t a = order[j - 1], b = order[j], swap;
            int32_t la = last[a] > 0 ? last[a] : 99, lb = last[b] > 0 ? last[b] : 99;
            swap = points[b] > points[a] || (points[b] == points[a] && (lb < la || (lb == la && b < a)));
            if (!swap)
                break;
            order[j - 1] = b, order[j] = a;
        }
    *count = n;
}

#endif
