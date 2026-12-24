#include "pauseslots.h"

#include <string.h>

#define SPEED 150
#define FIRST_STOP 20
#define NEXT_STOP 9

static const unsigned char strips[G64_SLOT_REELS][G64_SLOT_STRIP] = {
    {G64_SLOT_SEVEN, G64_SLOT_CHERRY, G64_SLOT_BELL, G64_SLOT_STAR, G64_SLOT_BALL, G64_SLOT_DIAMOND, G64_SLOT_CHERRY,
     G64_SLOT_SEVEN, G64_SLOT_STAR, G64_SLOT_BELL, G64_SLOT_BALL, G64_SLOT_DIAMOND},
    {G64_SLOT_BELL, G64_SLOT_SEVEN, G64_SLOT_DIAMOND, G64_SLOT_CHERRY, G64_SLOT_STAR, G64_SLOT_BALL, G64_SLOT_SEVEN,
     G64_SLOT_BELL, G64_SLOT_CHERRY, G64_SLOT_DIAMOND, G64_SLOT_BALL, G64_SLOT_STAR},
    {G64_SLOT_STAR, G64_SLOT_BALL, G64_SLOT_SEVEN, G64_SLOT_BELL, G64_SLOT_DIAMOND, G64_SLOT_CHERRY, G64_SLOT_BALL,
     G64_SLOT_STAR, G64_SLOT_SEVEN, G64_SLOT_CHERRY, G64_SLOT_BELL, G64_SLOT_DIAMOND},
};

static uint32_t next(g64_slots *s) {
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x >> 8;
}

int g64_slots_symbol(int r, int at) {
    if (r < 0 || r >= G64_SLOT_REELS)
        return 0;
    at %= G64_SLOT_STRIP;
    return strips[r][at < 0 ? at + G64_SLOT_STRIP : at];
}

unsigned g64_slots_pay(int win) {
    return win == G64_SLOT_SEVENS ? 777u : win == G64_SLOT_THREE ? 100u : win == G64_SLOT_PAIR ? 10u : 0u;
}

int g64_slots_show(int win) {
    return win == G64_SLOT_SEVENS ? 300 : win == G64_SLOT_THREE ? 150 : win == G64_SLOT_PAIR ? 45 : 0;
}

void g64_slots_init(g64_slots *s, uint32_t seed) {
    int r;
    memset(s, 0, sizeof *s);
    s->rng = seed ? seed : 0x2545F491u;
    for (r = 0; r < G64_SLOT_REELS; r++) {
        s->pos[r] = (int)(next(s) % G64_SLOT_STRIP) * 256;
        s->rest[r] = 255;
    }
    s->lever = 255;
}

/* A place on reel r's strip that shows symbol, from a random start. */
static int place_of(g64_slots *s, int r, int symbol) {
    int from = (int)(next(s) % G64_SLOT_STRIP), i;
    for (i = 0; i < G64_SLOT_STRIP; i++)
        if (strips[r][(from + i) % G64_SLOT_STRIP] == symbol)
            return (from + i) % G64_SLOT_STRIP;
    return from;
}

void g64_slots_pull(g64_slots *s) {
    /* The machine is generous: 8 pulls in 100 give three sevens, 22 three alike and 35 a pair. */
    int roll = (int)(next(s) % 100);
    g64_slots_pull_as(s, roll < 8 ? G64_SLOT_SEVENS : roll < 30 ? G64_SLOT_THREE : roll < 65 ? G64_SLOT_PAIR
                                                                                           : G64_SLOT_NOTHING);
}

void g64_slots_pull_as(g64_slots *s, int win) {
    int want[G64_SLOT_REELS], r;
    int a = 1 + (int)(next(s) % (G64_SLOT_SYMBOLS - 1)), b, c;
    if (win == G64_SLOT_SEVENS) {
        want[0] = want[1] = want[2] = G64_SLOT_SEVEN;
    } else if (win == G64_SLOT_THREE) {
        want[0] = want[1] = want[2] = a;
    } else {
        b = (a + 1 + (int)(next(s) % (G64_SLOT_SYMBOLS - 1))) % G64_SLOT_SYMBOLS;
        for (c = 0; c == a || c == b; c++)
            ;
        want[0] = a;
        want[1] = win == G64_SLOT_PAIR ? a : b;
        want[2] = win == G64_SLOT_PAIR ? b : c;
    }
    for (r = 0; r < G64_SLOT_REELS; r++) {
        int span = G64_SLOT_STRIP * 256, to = place_of(s, r, want[r]) * 256;
        s->left[r] = FIRST_STOP + NEXT_STOP * r;
        s->pos[r] = ((to - s->left[r] * SPEED) % span + span) % span;
        s->rest[r] = 0;
    }
    s->lever = 0;
    s->win = G64_SLOT_NOTHING;
    s->party = s->age = 0;
    s->shown = s->credits;
    s->pulls++;
}

int g64_slots_spinning(const g64_slots *s) {
    int r, n = 0;
    for (r = 0; r < G64_SLOT_REELS; r++)
        n += s->left[r] > 0;
    return n;
}

unsigned g64_slots_step(g64_slots *s) {
    unsigned ev = 0;
    int r, was = g64_slots_spinning(s);
    if (s->lever < 255)
        s->lever++;
    for (r = 0; r < G64_SLOT_REELS; r++) {
        if (s->left[r] > 0) {
            s->pos[r] = (s->pos[r] + SPEED) % (G64_SLOT_STRIP * 256);
            if (--s->left[r] == 0)
                ev |= (unsigned)G64_SLOT_EV_STOP << r;
        } else if (s->rest[r] < 255) {
            s->rest[r]++;
        }
    }
    if (was && !g64_slots_spinning(s)) {
        int a = g64_slots_symbol(0, s->pos[0] / 256), b = g64_slots_symbol(1, s->pos[1] / 256),
            c = g64_slots_symbol(2, s->pos[2] / 256);
        s->win = a == b && b == c ? (a == G64_SLOT_SEVEN ? G64_SLOT_SEVENS : G64_SLOT_THREE)
                 : a == b || b == c || a == c ? G64_SLOT_PAIR : G64_SLOT_NOTHING;
        if (s->win) {
            s->credits += g64_slots_pay(s->win);
            s->party = g64_slots_show(s->win);
            s->age = 0;
            ev |= G64_SLOT_EV_WIN;
        }
    }
    if (s->party > 0) {
        s->party--;
        s->age++;
    }
    if (s->shown < s->credits) {
        unsigned step = (s->credits - s->shown) / 24u;
        s->shown += step ? step : 1u;
        ev |= G64_SLOT_EV_COIN;
    }
    return ev;
}
