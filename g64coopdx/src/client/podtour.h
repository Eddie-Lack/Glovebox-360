/* Glod's tournament on a save slot (docs/podrace/plan.md, sections 6, 7 and 9): the next race, the parts' bonuses,
   the garage's shops, and a race's results. Pure code: the start screen's pages call it (g64launcher.cpp), and
   tests/net/podtour_test.c tests it without the game. */
#ifndef G64_PODTOUR_H
#define G64_PODTOUR_H

#include <stdint.h>

#include "podecon.h"
#include "podsave.h"

#define G64PT_BOTS (G64PE_RACERS - 1) /* a tournament race's bots */
#define G64PT_LAPS 3

/* A pod's result as the race gives it: kind 1 the player's, 2 a bot's. bag is 1 when it took the track's hidden garib
   bag. */
typedef struct {
    int32_t kind, racer, place, finished, clock, hurt, blasts, bag;
} G64PTRecord;

/* What a race's results did. */
typedef struct {
    int32_t place;        /* the player's place, 0 when the results had no player */
    int32_t prize;        /* the money won */
    int32_t cost;         /* the money paid to run the race again, when the place was too low */
    int32_t onward;       /* 1 when the player goes on to the next race */
    int32_t best;         /* 1 for a new best time on the track */
    int32_t newRacer;     /* a racer opened, from 1; 0 for none */
    int32_t circuitPlace; /* the circuit's final place when it ended, else 0 */
    int32_t newCircuit;   /* a circuit opened, from 1; 0 for none */
    int32_t bag;          /* 1 when the player took the track's hidden garib bag */
    int32_t bagBonus;     /* the money for every bag of the circuit, paid at its end */
} G64PTOutcome;

/* The codes (docs/podrace/codes.md), as bits of a slot's codes. */
enum {
    G64PT_CODE_SECRET,   /* the secret racers open */
    G64PT_CODE_TRACKS,   /* every track in free play */
    G64PT_CODE_WIZARD,   /* the WIZARD difficulty */
    G64PT_CODE_MIRROR,   /* mirrored tracks in free play */
    G64PT_CODE_INVINCIBLE, /* the cheats: engines that take no damage */
    G64PT_CODE_BOOST,    /* boost without heat */
    G64PT_CODE_AUTOPILOT,
    G64PT_CODE_HEADS,    /* big heads */
    G64PT_CODE_LINE,     /* the racing line drawn */
    G64PT_CODE_MONEY,    /* 5000 garibs, once */
    G64PT_CODES
};
/* The first code that is a cheat, and the game's cheat bit for code c: 1 << (c - G64PT_CODE_INVINCIBLE). */
#define G64PT_CODE_FIRST_CHEAT G64PT_CODE_INVINCIBLE
#define G64PT_CHEATS 5
#define G64PT_MONEY_CODE 5000
/* The cheat bits whose races keep no best time and no ghost: INVINCIBLE, ENDLESS BOOST and AUTOPILOT. */
#define G64PT_CHEAT_BIT(code) (1u << ((code) - G64PT_CODE_FIRST_CHEAT))
#define G64PT_TIMELESS (G64PT_CHEAT_BIT(G64PT_CODE_INVINCIBLE) | G64PT_CHEAT_BIT(G64PT_CODE_BOOST) | \
                        G64PT_CHEAT_BIT(G64PT_CODE_AUTOPILOT))
/* The racers the secrets open: The Ball (on Bubble Chute without damage) and The Wizard (the Crystal Cup won at ACE
   or WIZARD). */
#define G64PT_BALL 22
#define G64PT_WIZARD 23
#define G64PT_BALL_LEVEL 14
#define G64PT_CRYSTAL_CUP 7

/* A code typed on the CODES page. Returns the code's number and makes it the slot's, or -1 for a word that is no
   code. Case and spaces at the ends don't count. A code the slot has works again: it gives no more money. */
int32_t g64_podtour_code(G64PodSlot *s, const char *word);
/* The game's cheat bits (game.pod_cheats) of the cheat codes the slot has, each bit 1 << k for code
   G64PT_CODE_FIRST_CHEAT + k. */
uint32_t g64_podtour_cheats(const G64PodSlot *s);
/* 1 when the difficulty is open: by the tournament, or WIZARD by its code. */
int32_t g64_podtour_diff_open(const G64PodSlot *s, int32_t diff);
/* 1 when mirrored tracks are open: the Crystal Cup won at PRO or above, or the code. */
int32_t g64_podtour_mirror_open(const G64PodSlot *s);

/* The level of the slot's next race, or -1. */
int32_t g64_podtour_level(const G64PodSlot *s);
/* The number of the slot's next race in its circuit, from 1, and the circuit's race count. */
int32_t g64_podtour_race_of(const G64PodSlot *s, int32_t *count);
/* Each stat's bonus from the slot's parts. */
void g64_podtour_bonus(const G64PodSlot *s, int32_t bonus[G64PE_LINES]);

/* Chooses the difficulty and the circuit. A change of either starts the circuit again. Returns 0 if it isn't open. */
int32_t g64_podtour_choose(G64PodSlot *s, int32_t diff, int32_t circuit);
/* 1 when the racer may be chosen now: open, and the circuit has no race run yet. */
int32_t g64_podtour_racer_free(const G64PodSlot *s, int32_t racer);

/* The price of a line's next grade, less the trade-in of the part it replaces; -1 at the top grade. */
int32_t g64_podtour_buy_price(const G64PodSlot *s, int32_t line);
/* The shop: buys the next grade new, sells the part back for grade 1, repairs it to 100%. Each returns 1 when done,
   0 when the money or the part doesn't allow it. */
int32_t g64_podtour_buy(G64PodSlot *s, int32_t line);
int32_t g64_podtour_sell(G64PodSlot *s, int32_t line);
int32_t g64_podtour_repair(G64PodSlot *s, int32_t line);
/* The junkyard's part k (G64PE_JUNK of them): its line, grade, condition and price, and whether it was sold. Buying
   it trades in the part of its line. */
int32_t g64_podtour_junk(const G64PodSlot *s, int32_t k, G64PEJunk *out);
int32_t g64_podtour_junk_buy(G64PodSlot *s, int32_t k);
/* Hires one more repair helper. */
int32_t g64_podtour_helper(G64PodSlot *s);

/* Applies a race's results (count pods) to the slot: the prize, the wear, the junkyard, the points, the opened racers
   and circuits, and the next race. seed is the race's own (the session's), the same for the same race. */
void g64_podtour_result(G64PodSlot *s, const G64PTRecord *records, int32_t count, uint32_t seed, G64PTOutcome *out);

/* The tracks open outside the tournament: each track of a circuit open at some difficulty, in the circuits' order,
   each once; with the code, every track. Returns the count. */
int32_t g64_podtour_tracks(const G64PodSlot *s, int32_t out[G64PE_LEVELS]);
/* Applies a race outside the tournament to the slot: a new best time on its level when timed is 1, and The Ball's
   secret. No money, no wear. The best times are of G64PT_LAPS laps on the track as it is, without the cheats that make
   a race easier (G64PT_TIMELESS): the caller says whether the race was one. */
void g64_podtour_free_result(G64PodSlot *s, int32_t level, const G64PTRecord *records, int32_t count, int32_t timed,
                             G64PTOutcome *out);
#endif
