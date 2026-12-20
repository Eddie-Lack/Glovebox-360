/* The window's clock under VSync (weemitt/src/port/framepace.h). */
#include <math.h>
#include <stdio.h>
#include "../../weemitt/src/port/framepace.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

int main(void) {
    const double period = 1.0 / 60.0;
    G64FramePace p;
    double sum = 0.0, counted = 0.0, worst = 0.0, out;
    int k;

    /* Passes that start unevenly, three to a game frame: 22, 12 and 16 ms. The pictures show a refresh apart. */
    g64_frame_pace_reset(&p);
    for (k = 0; k < 600; k++) {
        double dt = k % 3 == 0 ? 0.022 : k % 3 == 1 ? 0.012 : 0.016;
        out = g64_frame_pace(&p, dt, period);
        sum += dt, counted += out;
        if (k >= 100 && fabs(out - period) > worst)
            worst = fabs(out - period);
    }
    check(worst < 0.0005, "uneven starts count as even refreshes");
    check(fabs(sum - counted) < period, "the counted time keeps up with the measured time");

    /* A display a little faster than its named rate: the clock follows it. */
    g64_frame_pace_reset(&p);
    sum = counted = 0.0;
    for (k = 0; k < 6000; k++) {
        out = g64_frame_pace(&p, period * 0.99, period);
        sum += period * 0.99, counted += out;
    }
    check(fabs(sum - counted) < period, "a refresh one hundredth shorter is followed");

    /* A missed refresh counts as two. */
    g64_frame_pace_reset(&p);
    for (k = 0; k < 100; k++)
        g64_frame_pace(&p, period, period);
    out = g64_frame_pace(&p, period * 2.0, period);
    check(fabs(out - period * 2.0) < 0.0005, "a pass of two refreshes counts as two");

    /* Passes at another rate than the refresh's are left as measured. */
    g64_frame_pace_reset(&p);
    worst = 0.0;
    for (k = 0; k < 300; k++) {
        out = g64_frame_pace(&p, 0.010, 1.0 / 144.0);
        if (fabs(out - 0.010) > worst)
            worst = fabs(out - 0.010);
    }
    check(worst == 0.0, "100 passes a second on a 144 Hz display stay as measured");

    /* No refresh rate, and a stall. */
    g64_frame_pace_reset(&p);
    check(g64_frame_pace(&p, 0.013, 0.0) == 0.013, "without a refresh rate the time stays as measured");
    for (k = 0; k < 100; k++)
        g64_frame_pace(&p, period, period);
    check(g64_frame_pace(&p, 0.3, period) == 0.3, "a stall stays as measured");

    printf("%s: %d failures\n", failures ? "FAILED" : "ok", failures);
    return failures != 0;
}
