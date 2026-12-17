/* See stickgate.h. */
#include "stickgate.h"

#include <math.h>

/* The distance from the middle to the gate's edge in the direction (ax, ay), a unit vector. The octagon's corners
   are the eight notches. In the first eighth (ax >= ay >= 0) the edge runs from (S, 0) to (D, D). */
static double gate_reach(double ax, double ay) {
    const double S = STICK_GATE_STRAIGHT, D = STICK_GATE_DIAGONAL;
    double t;

    ax = fabs(ax);
    ay = fabs(ay);
    if (ay > ax) {
        t = ax;
        ax = ay;
        ay = t;
    }
    /* The ray r * (ax, ay) meets the edge (S + s (D - S), s D) where r = S D / (ax D - ay (D - S)). */
    return S * D / (ax * D - ay * (D - S));
}

void stick_gate_clamp(int *x, int *y) {
    double len = sqrt((double)*x * *x + (double)*y * *y), reach;

    if (len == 0.0) {
        return;
    }
    reach = gate_reach(*x / len, *y / len);
    if (len > reach) {
        double f = reach / len;
        *x = (int)lround(*x * f);
        *y = (int)lround(*y * f);
    }
}

void stick_map(int mode, double fx, double fy, double dead, double range, int *outX, int *outY) {
    double len = sqrt(fx * fx + fy * fy);
    double t, mag, reach;

    *outX = 0;
    *outY = 0;
    if (range < dead + 0.05) {
        range = dead + 0.05;
    }
    if (len <= dead || len == 0.0) {
        return;
    }
    if (mode == STICK_MAP_AXES) {
        /* Each axis on its own, from the dead zone's edge to full tilt: a stick with the N64's own gate. */
        double sx = fx / len * (len - dead) / (range - dead), sy = fy / len * (len - dead) / (range - dead);

        sx = sx > 1.0 ? 1.0 : sx < -1.0 ? -1.0 : sx;
        sy = sy > 1.0 ? 1.0 : sy < -1.0 ? -1.0 : sy;
        *outX = (int)lround(sx * STICK_GATE_STRAIGHT);
        *outY = (int)lround(sy * STICK_GATE_STRAIGHT);
        stick_gate_clamp(outX, outY);
        return;
    }
    t = (len - dead) / (range - dead);
    if (t > 1.0) {
        t = 1.0;
    }
    /* The game ignores up to 5 on each axis, so the first length that moves the glove is 6. */
    reach = mode == STICK_MAP_OCTAGON ? gate_reach(fx / len, fy / len) : (double)STICK_GATE_STRAIGHT;
    mag = 6.0 + t * (reach - 6.0);
    *outX = (int)lround(fx / len * mag);
    *outY = (int)lround(fy / len * mag);
}

void stick_keys(int octagon, int up, int down, int left, int right, int *x, int *y) {
    int dx = (right ? 1 : 0) - (left ? 1 : 0);
    int dy = (up ? 1 : 0) - (down ? 1 : 0);
    /* Round: a diagonal as long as a straight move, 57 on each axis. Octagon: the diagonal notch. */
    int v = dx && dy ? (octagon ? STICK_GATE_DIAGONAL : 57) : STICK_GATE_STRAIGHT;

    *x = dx * v;
    *y = dy * v;
}
