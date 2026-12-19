/* g64coopdx: Glod's road (docs/podrace/redesign.md), as pure functions on plain numbers, as in g64podphys.h. They
   use only + - * / and square roots. The game includes this file in g64pod.c, and tests/net/podroad_test.c tests it
   without the game. The game compiles it as C++ too.

   A road is the racing line used as the floor: each point's height, and its half width to each side. A pod on a road
   never touches the level's floor or walls. The road's edges are walls. */
#ifndef G64PODROAD_H
#define G64PODROAD_H

#include "g64podsteer.h"

#define G64RD_LAYER 150.0f /* two stretches of road less than this apart in height are one layer */
#define G64RD_EDGE 24.0f   /* the floor goes on this far past the wall: a pod pushed into a wall still has ground */
#define G64RD_LIMIT 30000.0f /* a road's points stay inside this, on each axis: the drawing's vertices are 16 bits */
#define G64RD_HALF_MIN 60.0f /* a road's narrowest half width */

/* A place beside the road: the segment, the share along it, the road's height and half width there, the distance
   from the center line, and the unit vector from the place toward the center line (0, 0 on the line). */
typedef struct {
    int32_t seg;
    float t, y, w, dist, nx, nz;
} G64RDPlace;

/* The road's place nearest (x, z). Where the road passes over itself, the layer nearest the height y wins. Returns 0
   for a line that is no road. */
static int32_t g64rd_locate(const G64PSLine *l, float x, float z, float y, G64RDPlace *out) {
    int32_t segs = l->loop ? l->count : l->count - 1, k, found = 0;
    float best = 0.0f;
    if (l->count < 2)
        return 0;
    for (k = 0; k < segs; k++) {
        const G64PSPoint *a = &l->pt[k], *b = &l->pt[k + 1 < l->count ? k + 1 : 0];
        float dx = b->x - a->x, dz = b->z - a->z, len2 = dx * dx + dz * dz, t, px, pz, h, ex, ez, d2, dy, score;
        if (len2 < 0.0001f)
            continue;
        t = ((x - a->x) * dx + (z - a->z) * dz) / len2;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        px = a->x + dx * t, pz = a->z + dz * t;
        h = a->y + (b->y - a->y) * t;
        ex = px - x, ez = pz - z;
        d2 = ex * ex + ez * ez;
        dy = h > y ? h - y : y - h;
        dy = dy > G64RD_LAYER ? dy - G64RD_LAYER : 0.0f;
        score = d2 + dy * dy;
        if (!found || score < best) {
            float d = g64pp_sqrt(d2);
            best = score;
            found = 1;
            out->seg = k;
            out->t = t;
            out->y = h;
            out->w = a->w + (b->w - a->w) * t;
            out->dist = d;
            out->nx = d > 0.001f ? ex / d : 0.0f;
            out->nz = d > 0.001f ? ez / d : 0.0f;
        }
    }
    return found;
}

/* The road's floor at (x, z) for a pod whose floor may be at most top high, or G64PP_NO_GROUND off the road. A road
   that rises faster than a pod's step is still its floor: a pod never falls through a road. */
static float g64rd_ground(const G64PSLine *l, float x, float z, float top) {
    G64RDPlace p;
    if (!g64rd_locate(l, x, z, top - G64PP_STEP, &p) || p.dist > p.w + G64RD_EDGE)
        return G64PP_NO_GROUND;
    return p.y;
}

/* The road's walls: 1 when the path from a to b leaves the road. hit is the point at the wall and (nx, nz) the unit
   vector from the wall toward the road. A path that starts outside the road is stopped only when it goes farther
   out: a pod outside can always come back. */
static int32_t g64rd_sweep(const G64PSLine *l, const float a[3], const float b[3], float hit[3], float *nx, float *nz) {
    G64RDPlace pa, pb;
    float over, from, f;
    if (!g64rd_locate(l, b[0], b[2], a[1], &pb) || pb.dist <= pb.w)
        return 0;
    if (!g64rd_locate(l, a[0], a[2], a[1], &pa))
        return 0;
    over = pb.dist - pb.w;
    from = pa.dist - pa.w;
    if (from >= 0.0f) {
        if (over <= from)
            return 0;
        f = 0.0f;
    } else {
        f = -from / (over - from);
    }
    hit[0] = a[0] + (b[0] - a[0]) * f;
    hit[1] = a[1] + (b[1] - a[1]) * f;
    hit[2] = a[2] + (b[2] - a[2]) * f;
    *nx = pb.nx, *nz = pb.nz;
    return 1;
}

/* 1 when the line can be a road: every point inside the limit, and no half width under the least. */
static int32_t g64rd_ok(const G64PSLine *l) {
    int32_t k;
    if (l->count < 3)
        return 0;
    for (k = 0; k < l->count; k++) {
        const G64PSPoint *p = &l->pt[k];
        if (!(p->x > -G64RD_LIMIT && p->x < G64RD_LIMIT && p->y > -G64RD_LIMIT && p->y < G64RD_LIMIT &&
              p->z > -G64RD_LIMIT && p->z < G64RD_LIMIT && p->w >= G64RD_HALF_MIN && p->w <= 1000.0f))
            return 0;
    }
    return 1;
}

#endif
