/* Practice's frame gate and quick actions (practice.h). */
#include "practice.h"

#include <string.h>

void g64_practice_gate_init(g64_practice_gate *g) {
    memset(g, 0, sizeof *g);
    g->slow = 1;
}

int g64_practice_gate_run(g64_practice_gate *g) {
    if (g->paused) {
        if (g->steps > 0) {
            g->steps--;
            return 1;
        }
        return 0;
    }
    if (g->slow > 1) {
        /* The first frame of each group runs: the game answers a change of speed at once. */
        int run = g->count == 0;
        g->count = (g->count + 1) % g->slow;
        return run;
    }
    g->count = 0;
    return 1;
}

void g64_practice_gate_pause(g64_practice_gate *g, int on) {
    g->paused = on != 0;
    g->steps = 0;
    g->count = 0;
}

void g64_practice_gate_step(g64_practice_gate *g) {
    if (!g->paused)
        g64_practice_gate_pause(g, 1);
    else if (g->steps < 4)
        g->steps++;
}

void g64_practice_gate_slower(g64_practice_gate *g) {
    g->slow = g->slow >= G64_PRACTICE_SLOW_MAX ? 1 : g->slow + 1;
    g->count = 0;
}

/* The stick's straight direction: 1 up, 2 down, 3 left, 4 right, or 0. */
static int stick_dir(int x, int y) {
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ay >= G64_QUICK_FULL && ax <= G64_QUICK_STRAIGHT)
        return y > 0 ? 1 : 2;
    if (ax >= G64_QUICK_FULL && ay <= G64_QUICK_STRAIGHT)
        return x < 0 ? 3 : 4;
    return 0;
}

int g64_practice_quick_input(g64_practice_quick *q, uint16_t *buttons, int8_t *x, int8_t *y) {
    /* D-pad bits: up 0x0800, down 0x0400, left 0x0200, right 0x0100. */
    static const int actions[3][4] = {
        {G64_QUICK_RESET, G64_QUICK_WARP, G64_QUICK_HUD, G64_QUICK_CHECKPOINT},
        {G64_QUICK_ADVANCE, G64_QUICK_NONE, G64_QUICK_SLOW, G64_QUICK_STEP},
        {G64_QUICK_SAVE, G64_QUICK_LOAD, G64_QUICK_PREV_SLOT, G64_QUICK_NEXT_SLOT},
    };
    static const uint16_t dpad[4] = {0x0800, 0x0400, 0x0200, 0x0100};
    uint16_t pressed = (uint16_t)(*buttons & ~q->last);
    int dir = stick_dir(*x, *y), action = G64_QUICK_NONE, k;
    q->last = *buttons;
    if (dir >= 1 && dir <= 3)
        for (k = 0; k < 4; k++)
            if ((pressed & dpad[k]) && actions[dir - 1][k] != G64_QUICK_NONE) {
                action = actions[dir - 1][k];
                q->dpadHeld |= dpad[k];
                q->stickHeld = 1;
                break;
            }
    q->dpadHeld &= *buttons;
    *buttons = (uint16_t)(*buttons & ~q->dpadHeld);
    if (q->stickHeld) {
        int ax = *x < 0 ? -*x : *x, ay = *y < 0 ? -*y : *y;
        if (ax <= G64_QUICK_REST && ay <= G64_QUICK_REST)
            q->stickHeld = 0;
        else
            *x = *y = 0;
    }
    return action;
}

int g64_practice_lag_window(int *lag, int ran, int dropped) {
    int add = (ran > 1 ? ran - 1 : 0) + (dropped > 0 ? dropped : 0);
    /* At most a minute of frames for one window frame: the window drops anything longer than a quarter second. */
    if (add > 1200)
        add = 1200;
    if (*lag > 0x7FFFFFFF - add)
        *lag = 0x7FFFFFFF;
    else
        *lag += add;
    return add;
}
