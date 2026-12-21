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
