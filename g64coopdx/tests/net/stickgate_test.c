/* The mapping from a PC stick to the N64's stick (weemitt's src/port/stickgate.h), without the game
 * (docs/console-faithful.md, G9). It measures a full diagonal in the round mapping and in the octagon's, and checks
 * that the round mapping is the one solo had before.
 *
 * It prints each check and ends with a line of failures: make test-windows compares the Linux and Windows outputs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../weemitt/src/port/stickgate.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

/* The settings' defaults: a dead zone of 12% and full tilt at 90% (settings.h). */
#define DEAD 0.12
#define RANGE 0.90

/* The mapping as solo had it before milestone 2, written out again. */
static void old_round(double fx, double fy, int *x, int *y) {
    double len = sqrt(fx * fx + fy * fy), t;
    *x = *y = 0;
    if (len <= DEAD)
        return;
    t = (len - DEAD) / (RANGE - DEAD);
    t = t > 1.0 ? 1.0 : t;
    *x = (int)lround(fx / len * (6.0 + t * 74.0));
    *y = (int)lround(fy / len * (6.0 + t * 74.0));
}

int main(void) {
    int x, y, ox, oy, i, same = 1, inside = 1, grows = 1, last = 0;
    char line[160];
    const double d = sqrt(0.5);

    /* A full diagonal of a PC pad: the stick at the edge of its round gate, at 45 degrees. */
    stick_map(STICK_MAP_ROUND, d, d, DEAD, RANGE, &x, &y);
    printf("round:   full diagonal %d %d (length %.1f), full right %d\n", x, y, sqrt((double)x * x + y * y), 80);
    check(x == 57 && y == 57, "the round mapping gives 57 57 for a full diagonal");
    stick_map(STICK_MAP_OCTAGON, d, d, DEAD, RANGE, &ox, &oy);
    printf("octagon: full diagonal %d %d (length %.1f)\n", ox, oy, sqrt((double)ox * ox + oy * oy));
    check(ox == STICK_GATE_DIAGONAL && oy == STICK_GATE_DIAGONAL, "the octagon gives the diagonal notch, 70 70");
    snprintf(line, sizeof line, "the round diagonal is %.0f%% of the octagon's on each axis", 100.0 * x / ox);
    check(x * 100 / ox == 81, line);

    stick_map(STICK_MAP_OCTAGON, 1.0, 0.0, DEAD, RANGE, &x, &y);
    check(x == 80 && y == 0, "the octagon gives 80 straight right");
    stick_map(STICK_MAP_OCTAGON, 0.0, -1.0, DEAD, RANGE, &x, &y);
    check(x == 0 && y == -80, "the octagon gives -80 straight up (the raw value's sign)");
    stick_map(STICK_MAP_OCTAGON, -d, d, DEAD, RANGE, &x, &y);
    check(x == -70 && y == 70, "the octagon gives -70 70 in another diagonal");
    stick_map(STICK_MAP_OCTAGON, 0.1, 0.05, DEAD, RANGE, &x, &y);
    check(x == 0 && y == 0, "the dead zone gives nothing");

    /* The round mapping is the old one, over a sweep of positions. The octagon's stays inside the gate and grows
       with the push. */
    for (i = 0; i <= 400; i++) {
        double a = i * 0.0157, r = (i % 41) / 40.0;
        int rx, ry;
        stick_map(STICK_MAP_ROUND, r * cos(a), r * sin(a), DEAD, RANGE, &x, &y);
        old_round(r * cos(a), r * sin(a), &rx, &ry);
        same &= x == rx && y == ry;
        stick_map(STICK_MAP_OCTAGON, r * cos(a), r * sin(a), DEAD, RANGE, &x, &y);
        rx = x;
        ry = y;
        stick_gate_clamp(&rx, &ry);
        inside &= abs(rx - x) <= 1 && abs(ry - y) <= 1;
    }
    for (i = 0; i <= 20; i++) {
        stick_map(STICK_MAP_OCTAGON, d * i / 20.0, d * i / 20.0, DEAD, RANGE, &x, &y);
        grows &= x >= last;
        last = x;
    }
    check(same, "the round mapping is solo's old one at 401 positions");
    check(inside, "the octagon's values stay inside the gate");
    check(grows, "a push along the diagonal grows to the notch");

    /* A raw joystick, such as an N64 controller on an adapter, already has the gate: its axes scale each on their
       own, and the octagon only holds them in. */
    stick_map(STICK_MAP_AXES, 0.78, 0.78, DEAD, RANGE, &x, &y);
    printf("axes:    an adapter's diagonal at 78%% on each axis %d %d\n", x, y);
    check(x == 70 && y == 70, "an adapter's full diagonal stays in the notch");
    stick_map(STICK_MAP_AXES, 0.3, 0.0, DEAD, RANGE, &x, &y);
    check(x > 15 && x < 25 && y == 0, "an adapter's small push scales on its axis");

    /* The keyboard's stick. */
    stick_keys(0, 1, 0, 0, 1, &x, &y);
    check(x == 57 && y == 57, "the round keys' diagonal is 57 57");
    stick_keys(1, 1, 0, 0, 1, &x, &y);
    check(x == 70 && y == 70, "the octagon keys' diagonal is 70 70");
    stick_keys(1, 0, 1, 0, 0, &x, &y);
    check(x == 0 && y == -80, "the keys' straight move is 80");

    x = 80;
    y = 80;
    stick_gate_clamp(&x, &y);
    check(x == 70 && y == 70, "80 80 is held to the notch");

    printf("%d failures\n", failures);
    return failures != 0;
}
