/* The window's clock while VSync sets the pace. The window loop measures each pass from its start. The start is not
   the moment the picture shows: a pass that runs a game frame, or one whose picture the graphics card finishes late,
   starts the next pass later, and the pass after it sooner. The pictures still show one refresh apart. A blend
   drawn for the measured time then moves unevenly on the screen.

   g64_frame_pace gives the time to count for a pass: a whole number of refreshes, and a twentieth of the difference
   to the measured time. Over many passes the counted time equals the measured time. Pure code: tests/net/
   framepace_test.c. */
#ifndef G64_FRAMEPACE_H
#define G64_FRAMEPACE_H

#define G64_PACE_WINDOW 30 /* the passes that must keep the refresh's rate before the clock is evened */

typedef struct {
    double owed; /* measured time not yet counted */
    double mean; /* the passes' mean length, in refreshes */
    int steady;  /* passes in a row with the mean near a whole refresh */
} G64FramePace;

static inline void g64_frame_pace_reset(G64FramePace *p) {
    p->owed = 0.0;
    p->mean = 1.0;
    p->steady = 0;
}

/* The time to count for a pass that took dt seconds, with a refresh every `period` seconds. period 0, a stall, or
   passes that don't keep the refresh's rate (a display with a variable refresh rate below its top rate, a card that
   is too slow) give dt unchanged. */
static inline double g64_frame_pace(G64FramePace *p, double dt, double period) {
    double want, out;
    int n;
    if (period <= 0.0 || dt <= 0.0 || dt > 4.5 * period) {
        g64_frame_pace_reset(p);
        return dt;
    }
    p->mean += (dt / period - p->mean) / 16.0;
    if (p->mean > 0.97 && p->mean < 1.03) {
        if (p->steady < G64_PACE_WINDOW)
            p->steady++;
    } else {
        p->steady = 0;
    }
    if (p->steady < G64_PACE_WINDOW) {
        p->owed = 0.0;
        return dt;
    }
    /* A pass counts as two refreshes only when it took most of two. */
    want = p->owed + dt;
    n = (int)(want / period + 0.25);
    if (n < 1)
        n = 1;
    out = (double)n * period + (want - (double)n * period) * 0.05;
    p->owed = want - out;
    return out;
}

#endif
