/* The Deluxe pause menu's slot machine (pausestyle.h, G64_PAUSE_DELUXE): three reels that spin when the menu opens
 * and on every pick. It is this machine's own decoration. Nothing here reads or writes the game, the session or a
 * setting. Pure functions. */
#ifndef G64_PAUSESLOTS_H
#define G64_PAUSESLOTS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_SLOT_REELS 3
#define G64_SLOT_STRIP 12

enum {
    G64_SLOT_SEVEN,
    G64_SLOT_CHERRY,
    G64_SLOT_BELL,
    G64_SLOT_DIAMOND,
    G64_SLOT_STAR,
    G64_SLOT_BALL,
    G64_SLOT_SYMBOLS
};

/* What a pull ended in. */
enum { G64_SLOT_NOTHING, G64_SLOT_PAIR, G64_SLOT_THREE, G64_SLOT_SEVENS };

/* What a step started (g64_slots_step). */
enum {
    G64_SLOT_EV_STOP = 1,    /* reel 0 stopped; reel r's is this << r */
    G64_SLOT_EV_WIN = 8,     /* the last reel stopped on a win: g64_slots.win says which */
    G64_SLOT_EV_COIN = 16    /* the counter paid a coin */
};

typedef struct {
    uint32_t rng;
    int pos[G64_SLOT_REELS];  /* each reel's place on its strip, in 256ths of a symbol */
    int left[G64_SLOT_REELS]; /* frames until the reel stops; 0 when it stands */
    int rest[G64_SLOT_REELS]; /* frames since it stopped, up to 255 */
    int lever;                /* frames since the pull, up to 255 */
    int win;                  /* G64_SLOT_*, once every reel stands */
    int party, age;           /* frames left of the win's show, and frames since it began */
    unsigned credits, shown;  /* what was won in all, and what the counter shows */
    unsigned pulls;
} g64_slots;

void g64_slots_init(g64_slots *s, uint32_t seed);
/* Pulls the lever: every reel spins again. */
void g64_slots_pull(g64_slots *s);
/* The same, with the end chosen (G64_SLOT_*). */
void g64_slots_pull_as(g64_slots *s, int win);
/* One frame. Returns the G64_SLOT_EV_ bits of what began. */
unsigned g64_slots_step(g64_slots *s);
/* How many reels spin. */
int g64_slots_spinning(const g64_slots *s);
/* The symbol at place at (any integer) of reel r's strip. */
int g64_slots_symbol(int r, int at);
/* A win's coins and the length of its show in frames. */
unsigned g64_slots_pay(int win);
int g64_slots_show(int win);

#ifdef __cplusplus
}
#endif

#endif
