/* Glod's line tool: a racing line for a level, from the level's own ground and walls. podrace.c runs it with the game
 * ("podrace ROM line LEVEL ..."; make podlines). It maps the floor on a grid with the game's probes, finds a path a
 * pod can drive from the start through the waypoints (and back to the start for a lap track), keeps to the middle of
 * the open ground, and smooths the path into points with a half width each. The points are the pack's own data: they
 * hold no part of the level. The game is reached only through the callbacks. */
#ifndef PODLINE_H
#define PODLINE_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PL_NO_GROUND (-1.0e9f)
#define PL_RISE 34.0f      /* the highest rise between two cells: under the pod's step of 36 */
#define PL_SLOPE 0.0f      /* the rise a cell's width may add: none, as the pod climbs a step at a time */
#define PL_DROP 300.0f     /* the deepest drop between two cells */
#define PL_CLIFF 60.0f     /* a step this high counts as an edge for the line's width */
#define PL_HOVER 37.0f     /* walls are probed this high over the floor: a step's height, as the pod's sweep */
#define PL_APART 4         /* cells around a leg that cost more for the next legs */
#define PL_MAX_CELLS (500 * 500) /* a bigger level gets bigger cells */
#define PL_DECKS 48        /* decks a line may place, as the game takes */
#define PL_DECK_LONG 5000.0f
#define PL_DECK_WIDTH 100.0f /* a deck's half width */
#define PL_DECK_TRIES 12   /* decks for one leg before it fails */
#define PL_LAP_SHORT 2500.0f /* a lap\'s far place nearer than this looks farther with decks */
#define PL_LAP_FAR 6000.0f  /* and no farther than this */
#define PL_SKY_WIDTH 160.0f /* a sky track's half width */
#define PL_WALL_CHECKS 4000 /* pairs checked for walls, best first */
#define PL_DECK_APART 160.0f /* a pair with both ends this near a placed deck's is not placed again */
#define PL_CUTS 2            /* shortcuts on a line */
#define PL_CUT_WIDTH 50.0f   /* a shortcut's half width: narrow */
#define PL_CUT_MIN 10        /* a shortcut skips at least this many points */
#define PL_CUT_SHORT 250.0f  /* and is at least this long */
#define PL_CUT_LONG 2500.0f  /* and at most this long */
#define PL_CUT_SAVE 0.55f    /* and at most this share of the way it skips */
#define PL_CUT_CHECKS 400    /* pairs checked, the most saving first */
#define PL_CUT_MOST 0.2f     /* a shortcut saves at most this share of the whole line */

typedef struct {
    float (*ground)(void *ctx, float x, float z, float top, int *water);
    int (*wall)(void *ctx, const float a[3], const float b[3]);
    /* Gives the level the decks so far: 7 numbers each. NULL for a tool that places none. */
    void (*decks)(void *ctx, const float *d, int count);
    void *ctx;
} PLWorld;

typedef struct {
    const PLWorld *w;
    float x0, z0, cell, top;
    int nx, nz;
    float *floorY;
    int *clear;      /* cells to the nearest edge */
    unsigned short *edges; /* bits 0-7 the neighbors that can be reached, bits 8-15 known */
    float *cost;
    int *from, *heap, heapN, *where;
    unsigned char *used;
} PLGrid;

static const int pl_dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
static const int pl_dz[8] = {0, 0, 1, -1, 1, -1, 1, -1};

static float pl_cx(const PLGrid *g, int i) { return g->x0 + (float)(i % g->nx) * g->cell; }
static float pl_cz(const PLGrid *g, int i) { return g->z0 + (float)(i / g->nx) * g->cell; }

static int pl_cell(const PLGrid *g, float x, float z) {
    int ix = (int)floorf((x - g->x0) / g->cell + 0.5f), iz = (int)floorf((z - g->z0) / g->cell + 0.5f);
    if (ix < 0 || iz < 0 || ix >= g->nx || iz >= g->nz)
        return -1;
    return iz * g->nx + ix;
}

static int pl_walk(const PLGrid *g, int i) { return i >= 0 && g->floorY[i] > PL_NO_GROUND; }

/* 1 when a pod can go from cell i to its neighbor k. */
static int pl_edge(PLGrid *g, int i, int k) {
    int ix = i % g->nx, iz = i / g->nx, jx = ix + pl_dx[k], jz = iz + pl_dz[k], j, ok;
    float a[3], b[3], rise, d;
    if (g->edges[i] & (256 << k))
        return (g->edges[i] >> k) & 1;
    ok = 0;
    if (jx >= 0 && jz >= 0 && jx < g->nx && jz < g->nz) {
        j = jz * g->nx + jx;
        if (pl_walk(g, i) && pl_walk(g, j)) {
            d = g->cell * (k < 4 ? 1.0f : 1.4142f);
            rise = g->floorY[j] - g->floorY[i];
            if (rise <= PL_RISE + PL_SLOPE * d && rise >= -PL_DROP) {
                a[0] = pl_cx(g, i), a[1] = g->floorY[i] + PL_HOVER, a[2] = pl_cz(g, i);
                b[0] = pl_cx(g, j), b[1] = (rise > 0 ? g->floorY[j] : g->floorY[i]) + PL_HOVER, b[2] = pl_cz(g, j);
                ok = !g->w->wall(g->w->ctx, a, b);
            }
        }
    }
    g->edges[i] |= (unsigned short)((256 << k) | (ok << k));
    return ok;
}

/* The map: each cell's floor, and its distance to the nearest edge (no floor, or a step of PL_CLIFF or more). */
static int pl_map(PLGrid *g) {
    int i, k, n = g->nx * g->nz, *queue, qh = 0, qt = 0;
    for (i = 0; i < n; i++) {
        int water;
        g->floorY[i] = g->w->ground(g->w->ctx, pl_cx(g, i), pl_cz(g, i), g->top, &water);
    }
    queue = malloc(sizeof(int) * (size_t)n);
    if (!queue)
        return 0;
    for (i = 0; i < n; i++) {
        int edge = !pl_walk(g, i);
        for (k = 0; k < 4 && !edge; k++) {
            int jx = i % g->nx + pl_dx[k], jz = i / g->nx + pl_dz[k];
            if (jx < 0 || jz < 0 || jx >= g->nx || jz >= g->nz || !pl_walk(g, jz * g->nx + jx) ||
                fabsf(g->floorY[jz * g->nx + jx] - g->floorY[i]) >= PL_CLIFF)
                edge = 1;
        }
        g->clear[i] = edge ? 0 : -1;
        if (edge)
            queue[qt++] = i;
    }
    while (qh < qt) {
        int c = queue[qh++];
        for (k = 0; k < 4; k++) {
            int jx = c % g->nx + pl_dx[k], jz = c / g->nx + pl_dz[k], j;
            if (jx < 0 || jz < 0 || jx >= g->nx || jz >= g->nz)
                continue;
            j = jz * g->nx + jx;
            if (g->clear[j] < 0) {
                g->clear[j] = g->clear[c] + 1;
                queue[qt++] = j;
            }
        }
    }
    free(queue);
    return 1;
}

/* The heap of cells to visit, by cost. */
static void pl_swap(PLGrid *g, int a, int b) {
    int t = g->heap[a];
    g->heap[a] = g->heap[b];
    g->heap[b] = t;
    g->where[g->heap[a]] = a;
    g->where[g->heap[b]] = b;
}

static void pl_up(PLGrid *g, int at, const float *key) {
    while (at > 0 && key[g->heap[(at - 1) / 2]] > key[g->heap[at]]) {
        pl_swap(g, at, (at - 1) / 2);
        at = (at - 1) / 2;
    }
}

static int pl_pop(PLGrid *g, const float *key) {
    int top = g->heap[0], at = 0;
    g->heap[0] = g->heap[--g->heapN];
    g->where[g->heap[0]] = 0;
    g->where[top] = -1;
    for (;;) {
        int l = at * 2 + 1, r = l + 1, m = at;
        if (l < g->heapN && key[g->heap[l]] < key[g->heap[m]])
            m = l;
        if (r < g->heapN && key[g->heap[r]] < key[g->heap[m]])
            m = r;
        if (m == at)
            break;
        pl_swap(g, at, m);
        at = m;
    }
    return top;
}

/* The cheapest path from cell a to cell b, written to path (cells, from a), at most max. Returns its length, or 0.
   A cell near an edge costs more, and so does a cell that the line already used (for a lap's way back). */
static int pl_path(PLGrid *g, int a, int b, int *path, int max) {
    int n = g->nx * g->nz, i, k, len = 0;
    float *key = malloc(sizeof(float) * (size_t)n);
    if (!key)
        return 0;
    for (i = 0; i < n; i++)
        g->cost[i] = 1.0e30f, g->from[i] = -1, g->where[i] = -2;
    g->heapN = 0;
    g->cost[a] = 0.0f;
    key[a] = 0.0f;
    g->heap[g->heapN++] = a;
    g->where[a] = 0;
    while (g->heapN > 0) {
        int c = pl_pop(g, key);
        if (c == b)
            break;
        if (b < 0)
            key[c] = g->cost[c];
        for (k = 0; k < 8; k++) {
            int j = c + pl_dz[k] * g->nx + pl_dx[k];
            float d, step, hx, hz;
            if (!pl_edge(g, c, k))
                continue;
            d = g->cell * (k < 4 ? 1.0f : 1.4142f);
            step = d * (1.0f + 8.0f / (1.0f + (float)g->clear[j])) * (g->used[j] ? 3.0f : 1.0f);
            if (g->cost[c] + step < g->cost[j]) {
                g->cost[j] = g->cost[c] + step;
                g->from[j] = c;
                if (b >= 0) {
                    hx = pl_cx(g, j) - pl_cx(g, b), hz = pl_cz(g, j) - pl_cz(g, b);
                    key[j] = g->cost[j] + sqrtf(hx * hx + hz * hz);
                } else {
                    key[j] = g->cost[j];
                }
                if (g->where[j] < 0) {
                    g->heap[g->heapN] = j;
                    g->where[j] = g->heapN++;
                }
                pl_up(g, g->where[j], key);
            }
        }
    }
    free(key);
    if (b < 0)
        return 0;
    if (g->from[b] < 0 && a != b)
        return 0;
    for (i = b; i >= 0 && len < max; i = g->from[i])
        path[len++] = i;
    for (i = 0; i < len / 2; i++) {
        int t = path[i];
        path[i] = path[len - 1 - i];
        path[len - 1 - i] = t;
    }
    return len;
}

/* The nearest cell with floor to a place, within 10 cells. */
static int pl_snap(const PLGrid *g, float x, float z) {
    int c = pl_cell(g, x, z), r, best = -1, bestD = 1 << 30;
    if (c < 0)
        return -1;
    for (r = -10; r <= 10; r++) {
        int q;
        for (q = -10; q <= 10; q++) {
            int jx = c % g->nx + q, jz = c / g->nx + r;
            if (jx < 0 || jz < 0 || jx >= g->nx || jz >= g->nz || !pl_walk(g, jz * g->nx + jx))
                continue;
            if (q * q + r * r < bestD)
                bestD = q * q + r * r, best = jz * g->nx + jx;
        }
    }
    return best;
}

/* The sky tracks' shapes. */
enum { PL_SKY_OVAL, PL_SKY_TREFOIL, PL_SKY_EIGHT, PL_SKY_PEANUT, PL_SKY_SQUARE, PL_SKY_HILL, PL_SKY_EGG,
       PL_SKY_CUSHION, PL_SKY_SHAPES };
#define PL_SKY_CORNERS 24 /* the corners of a shape other than the oval */

/* Corner i of n of a shape round (0, 0): x, z and a rise over the track's lowest point. Each shape runs the same way
   round: x from cos, z from sin. Its turns are no tighter than about 600 units. */
static void pl_sky_corner(int shape, int i, int n, float out[3]) {
    float t = 6.2831853f * (float)i / (float)n, c = cosf(t), s = sinf(t), r;
    out[2] = 0.0f;
    switch (shape) {
    case PL_SKY_TREFOIL: /* a round triangle */
        r = 1500.0f * (1.0f + 0.12f * cosf(3.0f * t));
        out[0] = r * c, out[1] = r * s;
        break;
    case PL_SKY_EIGHT: /* a figure eight: the second pass of the middle runs under the first */
        out[0] = 2300.0f * s, out[1] = 1500.0f * s * c;
        out[2] = 160.0f * (1.0f + c);
        break;
    case PL_SKY_PEANUT: /* two round ends with a waist */
        r = 1300.0f * (1.0f + 0.25f * cosf(2.0f * t));
        out[0] = r * c * 1.3f, out[1] = r * s;
        break;
    case PL_SKY_SQUARE: { /* a square with round corners */
        float ac = c < 0.0f ? -c : c, as = s < 0.0f ? -s : s;
        out[0] = 1400.0f * (c < 0.0f ? -1.0f : 1.0f) * sqrtf(ac);
        out[1] = 1400.0f * (s < 0.0f ? -1.0f : 1.0f) * sqrtf(as);
        break;
    }
    case PL_SKY_HILL: /* an oval that climbs on one side and falls on the other */
        out[0] = 2000.0f * c, out[1] = 1000.0f * s;
        out[2] = 200.0f * (1.0f + s);
        break;
    case PL_SKY_EGG: /* one end wide, the other narrow */
        r = 1400.0f * (1.0f + 0.2f * c);
        out[0] = r * c * 1.2f, out[1] = r * s;
        break;
    case PL_SKY_CUSHION: /* four round corners with the sides bent in */
        r = 1500.0f * (1.0f + 0.1f * cosf(4.0f * t));
        out[0] = r * c * 1.3f, out[1] = r * s;
        break;
    default:
        out[0] = 1700.0f * c, out[1] = 900.0f * s;
        break;
    }
}

/* A sky track: a closed shape of decks over the level round center, raised in steps of 100 until no wall touches
   it. The oval has straights of longSide and ends of radius r; the other shapes are pl_sky_corner's. */
static int pl_sky(const PLWorld *w, const float center[3], int shape, float longSide, float r, float spacing,
                  float out[][4], int max, float decks[][7], int *nDecks) {
    enum { ENDS = 6 };
    float ring[PL_DECKS][3], y = center[1];
    int corners = 0, i, tries, points = 0;
    if (shape <= PL_SKY_OVAL || shape >= PL_SKY_SHAPES) {
        /* The oval's corners, round in order: the far straight, the right end, the near straight, the left end. */
        for (i = 0; i <= ENDS; i++) {
            float a = -1.5707963f + 3.1415927f * (float)i / ENDS;
            ring[corners][0] = center[0] + longSide * 0.5f + r * cosf(a), ring[corners][1] = center[2] + r * sinf(a);
            ring[corners++][2] = 0.0f;
        }
        for (i = 0; i <= ENDS; i++) {
            float a = 1.5707963f + 3.1415927f * (float)i / ENDS;
            ring[corners][0] = center[0] - longSide * 0.5f + r * cosf(a), ring[corners][1] = center[2] + r * sinf(a);
            ring[corners++][2] = 0.0f;
        }
    } else {
        for (i = 0; i < PL_SKY_CORNERS; i++) {
            pl_sky_corner(shape, i, PL_SKY_CORNERS, ring[corners]);
            ring[corners][0] += center[0], ring[corners][1] += center[2];
            corners++;
        }
    }
    for (tries = 0; tries <= 30; tries++, y += 100.0f) {
        int clear = 1;
        for (i = 0; i < corners && clear; i++) {
            const float *a = ring[i], *b = ring[(i + 1) % corners];
            float p[3], q[3], side;
            for (side = -1.0f; side <= 1.0f && clear; side += 1.0f) {
                float dx = b[0] - a[0], dz = b[1] - a[1], len = sqrtf(dx * dx + dz * dz);
                float ox = -dz / len * PL_SKY_WIDTH * side, oz = dx / len * PL_SKY_WIDTH * side;
                p[0] = a[0] + ox, p[1] = y + a[2] + PL_HOVER, p[2] = a[1] + oz;
                q[0] = b[0] + ox, q[1] = y + b[2] + PL_HOVER, q[2] = b[1] + oz;
                clear &= !w->wall(w->ctx, p, q);
                p[1] = y + a[2] + 4.0f, q[1] = y + b[2] + 4.0f;
                clear &= !w->wall(w->ctx, p, q);
            }
        }
        if (clear)
            break;
    }
    if (tries > 30 || corners > PL_DECKS)
        return 0;
    *nDecks = 0;
    for (i = 0; i < corners; i++) {
        const float *a = ring[i], *b = ring[(i + 1) % corners];
        float dx = b[0] - a[0], dz = b[1] - a[1], dy = b[2] - a[2], len = sqrtf(dx * dx + dz * dz),
              ex = dx / len * 60.0f, ez = dz / len * 60.0f, ey = dy / len * 60.0f, t;
        float *d = decks[(*nDecks)++];
        /* Each deck reaches past its corners: the joins have no gap. */
        d[0] = a[0] - ex, d[1] = y + a[2] - ey, d[2] = a[1] - ez;
        d[3] = b[0] + ex, d[4] = y + b[2] + ey, d[5] = b[1] + ez, d[6] = PL_SKY_WIDTH;
        for (t = 0.0f; t < len && points < max; t += spacing) {
            out[points][0] = a[0] + dx * t / len, out[points][1] = y + a[2] + dy * t / len;
            out[points][2] = a[1] + dz * t / len;
            out[points][3] = PL_SKY_WIDTH - 40.0f;
            points++;
        }
    }
    return points;
}

/* The cells reachable from cell a, as 1s in mark. */
static void pl_reach(PLGrid *g, int a, unsigned char *mark) {
    int i, n = g->nx * g->nz;
    pl_path(g, a, -1, NULL, 0);
    for (i = 0; i < n; i++)
        mark[i] = g->cost[i] < 1.0e29f;
}

/* The cells from which cell b can be reached, as 1s in mark: the search runs back along the edges. */
static int pl_reach_to(PLGrid *g, int b, unsigned char *mark) {
    static const int back[8] = {1, 0, 3, 2, 7, 6, 5, 4};
    int n = g->nx * g->nz, *queue = malloc(sizeof(int) * (size_t)n), qh = 0, qt = 0, k;
    if (!queue)
        return 0;
    memset(mark, 0, (size_t)n);
    mark[b] = 1;
    queue[qt++] = b;
    while (qh < qt) {
        int c = queue[qh++];
        for (k = 0; k < 8; k++) {
            int jx = c % g->nx + pl_dx[k], jz = c / g->nx + pl_dz[k], j;
            if (jx < 0 || jz < 0 || jx >= g->nx || jz >= g->nz)
                continue;
            j = jz * g->nx + jx;
            if (!mark[j] && pl_edge(g, j, back[k])) {
                mark[j] = 1;
                queue[qt++] = j;
            }
        }
    }
    free(queue);
    return 1;
}

/* 1 for a cell of the set with a neighbor out of it. */
static int pl_rim(const PLGrid *g, const unsigned char *mark, int i) {
    int k;
    if (!mark[i] || !pl_walk(g, i))
        return 0;
    for (k = 0; k < 4; k++) {
        int jx = i % g->nx + pl_dx[k], jz = i / g->nx + pl_dz[k];
        if (jx < 0 || jz < 0 || jx >= g->nx || jz >= g->nz || !mark[jz * g->nx + jx])
            return 1;
    }
    return 0;
}

/* A deck from the floor reachable from cell a toward the floor reachable from cell b: the shortest that is no longer
   than PL_DECK_LONG, rises at most half its length and has no wall on its way. deck gets both ends and the half
   width. 1 when there is one. */
typedef struct {
    float score;
    int a, b;
} PLCand;

static int pl_cand_order(const void *x, const void *y) {
    const PLCand *p = x, *q = y;
    return p->score < q->score ? -1 : p->score > q->score ? 1 : p->a - q->a;
}

static int pl_bridge(PLGrid *g, int a, int b, float before[][7], int placed, float deck[7]) {
    int n = g->nx * g->nz, i, j, *ra = NULL, *rb = NULL, na = 0, nb = 0, cands = 0, c, found = 0;
    unsigned char *ma = malloc((size_t)n), *mb = malloc((size_t)n);
    PLCand *cand = NULL;
    float longest = PL_DECK_LONG - 2.0f * g->cell;
    ra = malloc(sizeof(int) * (size_t)n);
    rb = malloc(sizeof(int) * (size_t)n);
    if (!ma || !mb || !ra || !rb)
        goto out;
    pl_reach(g, a, ma);
    if (!pl_reach_to(g, b, mb))
        goto out;
    for (i = 0; i < n; i++) {
        if (ma[i] && mb[i])
            goto out; /* the two meet: the leg's failure is not a gap */
    }
    /* A deck starts at the rim of the floor reached, or for a ramp anywhere on it (every third cell); it ends at the
       rim of the floor that leads to the target. */
    for (i = 0; i < n; i++) {
        int ix = i % g->nx, iz = i / g->nx;
        if (pl_rim(g, ma, i) || (ma[i] && pl_walk(g, i) && g->clear[i] >= 2 && ix % 3 == 0 && iz % 3 == 0))
            ra[na++] = i;
        if (pl_rim(g, mb, i))
            rb[nb++] = i;
    }
    /* Too many pairs: every few of each. */
    while ((double)na * (double)nb > 6.0e7) {
        for (i = 0; 2 * i < na; i++)
            ra[i] = ra[2 * i];
        na = (na + 1) / 2;
        if ((double)na * (double)nb <= 6.0e7)
            break;
        for (i = 0; 2 * i < nb; i++)
            rb[i] = rb[2 * i];
        nb = (nb + 1) / 2;
    }
    /* Each source cell's best pair, by length and rise; then the pairs from the best, the first with no wall on its
       way and not near a deck placed before. */
    cand = malloc(sizeof(*cand) * (size_t)(na > 0 ? na : 1));
    if (!cand)
        goto out;
    for (i = 0; i < na; i++) {
        float ax = pl_cx(g, ra[i]), az = pl_cz(g, ra[i]), ay = g->floorY[ra[i]], best = 1.0e30f;
        int bestJ = -1;
        for (j = 0; j < nb; j++) {
            float dx = pl_cx(g, rb[j]) - ax, dz = pl_cz(g, rb[j]) - az, rise = g->floorY[rb[j]] - ay, d2 = dx * dx + dz * dz,
                  score;
            if (d2 > longest * longest || d2 < g->cell * g->cell * 2.0f || rise * rise * 4.0f > d2)
                continue;
            score = sqrtf(d2) + fabsf(rise) * 2.0f;
            if (score < best)
                best = score, bestJ = rb[j];
        }
        if (bestJ >= 0) {
            cand[cands].score = best, cand[cands].a = ra[i], cand[cands].b = bestJ;
            cands++;
        }
    }
    qsort(cand, (size_t)cands, sizeof(*cand), pl_cand_order);
    if (getenv("PODLINE_DEBUG"))
        fprintf(stderr, "bridge: %d sources, %d targets, %d pairs\n", na, nb, cands);
    for (c = 0; c < cands && c < PL_WALL_CHECKS && !found; c++) {
        float p[3], q[3], dx, dz, d;
        int k, near = 0;
        p[0] = pl_cx(g, cand[c].a), p[1] = g->floorY[cand[c].a] + PL_HOVER, p[2] = pl_cz(g, cand[c].a);
        q[0] = pl_cx(g, cand[c].b), q[1] = g->floorY[cand[c].b] + PL_HOVER, q[2] = pl_cz(g, cand[c].b);
        for (k = 0; k < placed; k++) {
            float ex = before[k][3] - q[0], ez = before[k][5] - q[2], sx = before[k][0] - p[0], sz = before[k][2] - p[2];
            near |= ex * ex + ez * ez < PL_DECK_APART * PL_DECK_APART && sx * sx + sz * sz < PL_DECK_APART * PL_DECK_APART;
        }
        if (near || g->w->wall(g->w->ctx, p, q))
            continue;
        dx = q[0] - p[0], dz = q[2] - p[2], d = sqrtf(dx * dx + dz * dz);
        /* Each end reaches a cell onto its floor. */
        deck[0] = p[0] - dx / d * g->cell, deck[1] = g->floorY[cand[c].a], deck[2] = p[2] - dz / d * g->cell;
        deck[3] = q[0] + dx / d * g->cell, deck[4] = g->floorY[cand[c].b], deck[5] = q[2] + dz / d * g->cell;
        deck[6] = PL_DECK_WIDTH;
        found = 1;
    }
out:
    free(cand);
    free(ma);
    free(mb);
    free(ra);
    free(rb);
    return found;
}

/* 1 when the straight way from cell a to cell b stays on cells a pod can drive, each 2 cells from an edge. */
static int pl_clear_run(PLGrid *g, int a, int b) {
    float ax = pl_cx(g, a), az = pl_cz(g, a), bx = pl_cx(g, b), bz = pl_cz(g, b);
    float len = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
    int steps = (int)(len / (g->cell * 0.5f)) + 1, s, prev = a;
    for (s = 1; s <= steps; s++) {
        int c = pl_cell(g, ax + (bx - ax) * s / steps, az + (bz - az) * s / steps), k, linked = 0;
        if (c < 0 || !pl_walk(g, c) || g->clear[c] < 2)
            return 0;
        if (c != prev) {
            for (k = 0; k < 8; k++)
                if (prev + pl_dz[k] * g->nx + pl_dx[k] == c && pl_edge(g, prev, k))
                    linked = 1;
            if (!linked)
                return 0;
        }
        prev = c;
    }
    return 1;
}

/* The line. start and the waypoints (x, y, z each) are places on the level. loop 1 makes a lap: the line comes back
   to the start. cell is the grid's cell size and margin the room around the places. out gets x, y, z and half width
   for each point, at most max points, spacing apart or more. Returns the points, or 0 with a reason in err. */
static int pl_make(const PLWorld *w, const float start[3], const float *ways, int nways, int loop, int wide, float cell,
                   float margin, float spacing, float out[][4], int max, float decks[][7], int *nDecks, char *err,
                   size_t errSize) {
    PLGrid g;
    float lo[2], hi[2], hiY = start[1];
    int i, n, *path = NULL, len = 0, *keep = NULL, kept = 0, legs, points = 0, ok = 0;
    memset(&g, 0, sizeof g);
    g.w = w;
    lo[0] = hi[0] = start[0], lo[1] = hi[1] = start[2];
    for (i = 0; i < nways; i++) {
        const float *p = &ways[i * 3];
        lo[0] = p[0] < lo[0] ? p[0] : lo[0], hi[0] = p[0] > hi[0] ? p[0] : hi[0];
        lo[1] = p[2] < lo[1] ? p[2] : lo[1], hi[1] = p[2] > hi[1] ? p[2] : hi[1];
        hiY = p[1] > hiY ? p[1] : hiY;
    }
    /* A big level gets bigger cells. */
    {
        float area = (hi[0] - lo[0] + 2 * margin) * (hi[1] - lo[1] + 2 * margin);
        if (area > cell * cell * (float)PL_MAX_CELLS * 0.95f)
            cell = sqrtf(area / ((float)PL_MAX_CELLS * 0.95f));
    }
    *nDecks = 0;
    g.cell = cell;
    g.x0 = lo[0] - margin, g.z0 = lo[1] - margin;
    g.nx = (int)((hi[0] - lo[0] + 2 * margin) / cell) + 1;
    g.nz = (int)((hi[1] - lo[1] + 2 * margin) / cell) + 1;
    g.top = hiY + 600.0f;
    n = g.nx * g.nz;
    if (n > PL_MAX_CELLS) {
        snprintf(err, errSize, "the grid of %d by %d cells is too large", g.nx, g.nz);
        return 0;
    }
    g.floorY = malloc(sizeof(float) * (size_t)n);
    g.clear = malloc(sizeof(int) * (size_t)n);
    g.edges = calloc((size_t)n, sizeof(unsigned short));
    g.cost = malloc(sizeof(float) * (size_t)n);
    g.from = malloc(sizeof(int) * (size_t)n);
    g.heap = malloc(sizeof(int) * (size_t)n);
    g.where = malloc(sizeof(int) * (size_t)n);
    g.used = calloc((size_t)n, 1);
    path = malloc(sizeof(int) * (size_t)n * 4);
    keep = malloc(sizeof(int) * (size_t)n * 4);
    if (!g.floorY || !g.clear || !g.edges || !g.cost || !g.from || !g.heap || !g.where || !g.used || !path || !keep ||
        !pl_map(&g)) {
        snprintf(err, errSize, "out of memory");
        goto done;
    }
    /* A lap with fewer than two waypoints: the floor's far side, then a third place far from both, from what a pod can
       reach from the start. */
    if (loop && nways < 2) {
        static float auto_ways[6];
        int from = pl_snap(&g, start[0], start[2]), far = -1, third = -1;
        float best = 0.0f, ax, az;
        if (from < 0) {
            snprintf(err, errSize, "no floor at the start");
            goto done;
        }
        pl_path(&g, from, -1, path, 0);
        for (i = 0; i < n; i++) {
            float dx = pl_cx(&g, i) - start[0], dz = pl_cz(&g, i) - start[2];
            if (g.cost[i] < 1.0e29f && g.clear[i] >= 3 && dx * dx + dz * dz > best)
                best = dx * dx + dz * dz, far = i;
        }
        /* wide: a small floor round the start takes the far places from all the level's open floor. The legs then
           need decks. */
        if (wide && best < PL_LAP_SHORT * PL_LAP_SHORT) {
            for (i = 0; i < n; i++)
                g.cost[i] = pl_walk(&g, i) ? 0.0f : 1.0e30f;
            best = 0.0f;
            for (i = 0; i < n; i++) {
                float dx = pl_cx(&g, i) - start[0], dz = pl_cz(&g, i) - start[2];
                if (g.cost[i] < 1.0e29f && g.clear[i] >= 4 && dx * dx + dz * dz > best &&
                    dx * dx + dz * dz < PL_LAP_FAR * PL_LAP_FAR)
                    best = dx * dx + dz * dz, far = i;
            }
        } else if (wide) {
            snprintf(err, errSize, "the floor round the start is large");
            goto done;
        }
        if (far < 0) {
            snprintf(err, errSize, "no open floor to reach");
            goto done;
        }
        ax = pl_cx(&g, far), az = pl_cz(&g, far);
        best = 0.0f;
        for (i = 0; i < n; i++) {
            float dx = pl_cx(&g, i) - start[0], dz = pl_cz(&g, i) - start[2];
            float ex = pl_cx(&g, i) - ax, ez = pl_cz(&g, i) - az;
            float d = dx * dx + dz * dz < ex * ex + ez * ez ? dx * dx + dz * dz : ex * ex + ez * ez;
            if (g.cost[i] < 1.0e29f && g.clear[i] >= 3 && d > best)
                best = d, third = i;
        }
        auto_ways[0] = ax, auto_ways[1] = g.floorY[far], auto_ways[2] = az;
        nways = 1;
        if (third >= 0) {
            auto_ways[3] = pl_cx(&g, third), auto_ways[4] = g.floorY[third], auto_ways[5] = pl_cz(&g, third);
            nways = 2;
        }
        ways = auto_ways;
    }
    /* The legs: start, each waypoint, and for a lap the start again. */
    legs = nways + (loop ? 1 : 0);
    {
        int from = pl_snap(&g, start[0], start[2]);
        if (from < 0) {
            snprintf(err, errSize, "no floor at the start");
            goto done;
        }
        path[len++] = from;
        for (i = 0; i < legs; i++) {
            const float *to = i < nways ? &ways[i * 3] : start;
            int target = pl_snap(&g, to[0], to[2]), got, k;
            if (target < 0) {
                snprintf(err, errSize, "no floor at waypoint %d", i);
                goto done;
            }
            got = pl_path(&g, from, target, path + len - 1, n * 4 - len);
            /* No way: a deck over the gap, and the search again. */
            for (k = 0; got == 0 && w->decks && k < PL_DECK_TRIES && *nDecks < PL_DECKS; k++) {
                if (!pl_bridge(&g, from, target, decks, *nDecks, decks[*nDecks]))
                    break;
                (*nDecks)++;
                w->decks(w->ctx, &decks[0][0], *nDecks);
                memset(g.edges, 0, sizeof(unsigned short) * (size_t)n);
                if (!pl_map(&g)) {
                    snprintf(err, errSize, "out of memory");
                    goto done;
                }
                got = pl_path(&g, from, target, path + len - 1, n * 4 - len);
            }
            if (got == 0) {
                snprintf(err, errSize, "no way from waypoint %d to waypoint %d", i - 1, i);
                goto done;
            }
            /* A leg's cells and those near them cost more for the next legs: a way back keeps apart from the way out. */
            for (k = 0; k < got; k++) {
                int c = path[len - 1 + k], ox, oz;
                for (oz = -PL_APART; oz <= PL_APART; oz++)
                    for (ox = -PL_APART; ox <= PL_APART; ox++) {
                        int cx = c % g.nx + ox, cz = c / g.nx + oz;
                        if (cx >= 0 && cz >= 0 && cx < g.nx && cz < g.nz)
                            g.used[cz * g.nx + cx] = 1;
                    }
            }
            len += got - 1;
            from = target;
        }
    }
    /* Straight runs: from each kept cell, the farthest cell of the path that a straight way reaches. */
    keep[kept++] = 0;
    for (i = 0; i < len - 1;) {
        int j = i + 1, best = i + 1;
        float maxRun = spacing * 4.0f;
        for (; j < len; j++) {
            float dx = pl_cx(&g, path[j]) - pl_cx(&g, path[i]), dz = pl_cz(&g, path[j]) - pl_cz(&g, path[i]);
            if (dx * dx + dz * dz > maxRun * maxRun)
                break;
            if (pl_clear_run(&g, path[i], path[j]))
                best = j;
        }
        keep[kept++] = best;
        i = best;
    }
    /* Points along the runs, about spacing apart: more spacing when there would be too many. */
    for (;;) {
        float total = 0.0f, each;
        int k;
        points = 0;
        for (k = 0; k + 1 < kept; k++) {
            int a = path[keep[k]], b = path[keep[k + 1]];
            float ax = pl_cx(&g, a), az = pl_cz(&g, a), bx = pl_cx(&g, b), bz = pl_cz(&g, b);
            float run = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
            int s, steps = (int)(run / spacing) + 1;
            total += run;
            for (s = 0; s < steps; s++) {
                float x = ax + (bx - ax) * s / steps, z = az + (bz - az) * s / steps;
                int c = pl_cell(&g, x, z);
                float width = c >= 0 ? (float)g.clear[c] * cell * 0.9f : 30.0f;
                if (points >= max)
                    break;
                out[points][0] = x;
                out[points][1] = c >= 0 && pl_walk(&g, c) ? g.floorY[c] : g.floorY[a];
                out[points][2] = z;
                out[points][3] = width < 30.0f ? 30.0f : width > 300.0f ? 300.0f : width;
                points++;
            }
        }
        /* A line that doesn't loop ends on its last cell. */
        if (!loop && points < max) {
            int b = path[keep[kept - 1]];
            out[points][0] = pl_cx(&g, b);
            out[points][1] = g.floorY[b];
            out[points][2] = pl_cz(&g, b);
            out[points][3] = out[points > 0 ? points - 1 : 0][3];
            points++;
        }
        if (points < max || spacing > 2000.0f)
            break;
        each = total / (float)(max - 8);
        spacing = each > spacing * 1.1f ? each : spacing * 1.1f;
    }
    /* A lap's last point is the start again: drop it, the line closes on its first. */
    if (loop && points > 2) {
        float dx = out[points - 1][0] - out[0][0], dz = out[points - 1][2] - out[0][2];
        if (dx * dx + dz * dz < spacing * spacing * 0.25f)
            points--;
    }
    /* PODLINE_REACH=FILE writes the cells reachable from the start as a color picture: reachable blue. */
    if (getenv("PODLINE_REACH")) {
        FILE *f = fopen(getenv("PODLINE_REACH"), "wb");
        int from = pl_snap(&g, start[0], start[2]);
        if (f && from >= 0) {
            float ylo = 1.0e30f, yhi = -1.0e30f;
            pl_path(&g, from, -1, path, 0);
            for (i = 0; i < n; i++)
                if (pl_walk(&g, i))
                    ylo = g.floorY[i] < ylo ? g.floorY[i] : ylo, yhi = g.floorY[i] > yhi ? g.floorY[i] : yhi;
            fprintf(f, "P6 %d %d 255\n", g.nx, g.nz);
            for (i = 0; i < n; i++) {
                unsigned char v = pl_walk(&g, i) ? (unsigned char)(40 + 160 * (g.floorY[i] - ylo) / (yhi - ylo + 1.0f)) : 0;
                unsigned char c[3] = {v, v, v};
                if (g.cost[i] < 1.0e29f)
                    c[0] = v / 3, c[1] = v / 2, c[2] = 255;
                fwrite(c, 1, 3, f);
            }
        }
        if (f)
            fclose(f);
    }
    /* PODLINE_MAP=FILE writes the grid as a picture: the floor's height in gray, no floor black, the line white. */
    if (getenv("PODLINE_MAP")) {
        FILE *f = fopen(getenv("PODLINE_MAP"), "wb");
        if (f) {
            float ylo = 1.0e30f, yhi = -1.0e30f;
            unsigned char *px = calloc((size_t)n, 1);
            for (i = 0; i < n; i++)
                if (pl_walk(&g, i))
                    ylo = g.floorY[i] < ylo ? g.floorY[i] : ylo, yhi = g.floorY[i] > yhi ? g.floorY[i] : yhi;
            for (i = 0; px && i < n; i++)
                px[i] = pl_walk(&g, i) ? (unsigned char)(40 + 160 * (g.floorY[i] - ylo) / (yhi - ylo + 1.0f)) : 0;
            for (i = 0; px && i < points; i++) {
                int c = pl_cell(&g, out[i][0], out[i][2]);
                if (c >= 0)
                    px[c] = 255;
            }
            fprintf(f, "P5 %d %d 255\n", g.nx, g.nz);
            fprintf(stderr, "map: x0 %.1f z0 %.1f cell %.1f\n", g.x0, g.z0, g.cell);
            if (px)
                fwrite(px, 1, (size_t)n, f);
            free(px);
            fclose(f);
        }
    }
    ok = points >= 2;
    if (!ok)
        snprintf(err, errSize, "the line is too short");
done:
    free(g.floorY);
    free(g.clear);
    free(g.edges);
    free(g.cost);
    free(g.from);
    free(g.heap);
    free(g.where);
    free(g.used);
    free(path);
    free(keep);
    return ok ? points : 0;
}

/* A shortcut's way: clear of walls at a pod's side and at a step's height, and with no floor over its deck. */
static int pl_cut_clear(const PLWorld *w, const float a[3], const float b[3]) {
    float dx = b[0] - a[0], dz = b[2] - a[2], len = sqrtf(dx * dx + dz * dz), side, t;
    int water;
    if (len < 1.0f)
        return 0;
    for (side = -1.0f; side <= 1.0f; side += 1.0f) {
        float ox = -dz / len * PL_CUT_WIDTH * side, oz = dx / len * PL_CUT_WIDTH * side, p[3], q[3];
        p[0] = a[0] + ox, p[2] = a[2] + oz, q[0] = b[0] + ox, q[2] = b[2] + oz;
        p[1] = a[1] + PL_HOVER, q[1] = b[1] + PL_HOVER;
        if (w->wall(w->ctx, p, q))
            return 0;
        p[1] = a[1] + 4.0f, q[1] = b[1] + 4.0f;
        if (w->wall(w->ctx, p, q))
            return 0;
    }
    for (t = 20.0f; t < len; t += 40.0f) {
        float x = a[0] + dx * t / len, z = a[2] + dz * t / len, y = a[1] + (b[1] - a[1]) * t / len;
        if (w->ground(w->ctx, x, z, y + 200.0f, &water) > y + 30.0f)
            return 0;
    }
    return 1;
}

typedef struct {
    int a, b;
    float save;
} PLCut;

static int pl_cut_order(const void *x, const void *y) {
    const PLCut *p = (const PLCut *)x, *q = (const PLCut *)y;
    if (p->save != q->save)
        return p->save < q->save ? 1 : -1;
    return p->a - q->a;
}

/* The line's shortcuts: up to PL_CUTS pairs of points (a, b) where a narrow deck straight from a to b saves the most
   of the way between them. A shortcut skips at least PL_CUT_MIN points and less than a quarter of the line's
   segments, starts at point 2 or later and ends 3 points before the line's end or sooner. Two shortcuts don't
   overlap. Each gets a deck, added to decks. cuts gets 3 numbers each: a, b and the half width. Returns the count. */
static int pl_cuts(const PLWorld *w, float pts[][4], int count, int loop, float decks[][7], int *nDecks, float *cuts) {
    int segs = loop ? count : count - 1, span = segs / 4 - 1, i, j, n = 0, made = 0, c, tried = 0;
    float *along = malloc(sizeof(float) * (size_t)(count + 1));
    PLCut *cand;
    if (!along || span <= PL_CUT_MIN) {
        free(along);
        return 0;
    }
    along[0] = 0.0f;
    for (i = 1; i < count; i++) {
        float dx = pts[i][0] - pts[i - 1][0], dz = pts[i][2] - pts[i - 1][2];
        along[i] = along[i - 1] + sqrtf(dx * dx + dz * dz);
    }
    cand = malloc(sizeof(PLCut) * (size_t)count * (size_t)span);
    if (!cand) {
        free(along);
        return 0;
    }
    for (i = 2; i < count - 3; i++)
        for (j = i + PL_CUT_MIN; j < i + span && j <= count - 4; j++) {
            float dx = pts[j][0] - pts[i][0], dz = pts[j][2] - pts[i][2], d = sqrtf(dx * dx + dz * dz),
                  way = along[j] - along[i], rise = pts[j][1] - pts[i][1];
            if (d < PL_CUT_SHORT || d > PL_CUT_LONG || d > way * PL_CUT_SAVE || fabsf(rise) > d * 0.3f ||
                way - d > along[count - 1] * PL_CUT_MOST)
                continue;
            cand[n].a = i, cand[n].b = j, cand[n].save = way - d;
            n++;
        }
    qsort(cand, (size_t)n, sizeof *cand, pl_cut_order);
    for (c = 0; c < n && made < PL_CUTS && tried < PL_CUT_CHECKS && *nDecks < PL_DECKS; c++) {
        int k, apart = 1;
        float *d;
        for (k = 0; k < made; k++)
            apart &= cand[c].b + 6 < (int)cuts[k * 3] || cand[c].a > (int)cuts[k * 3 + 1] + 6;
        if (!apart)
            continue;
        tried++;
        if (!pl_cut_clear(w, pts[cand[c].a], pts[cand[c].b]))
            continue;
        cuts[made * 3] = (float)cand[c].a, cuts[made * 3 + 1] = (float)cand[c].b, cuts[made * 3 + 2] = PL_CUT_WIDTH;
        d = decks[(*nDecks)++];
        {
            const float *a = pts[cand[c].a], *b = pts[cand[c].b];
            float dx = b[0] - a[0], dz = b[2] - a[2], len = sqrtf(dx * dx + dz * dz);
            float ex = dx / len * 30.0f, ez = dz / len * 30.0f, ey = (b[1] - a[1]) / len * 30.0f;
            d[0] = a[0] - ex, d[1] = a[1] - ey, d[2] = a[2] - ez;
            d[3] = b[0] + ex, d[4] = b[1] + ey, d[5] = b[2] + ez, d[6] = PL_CUT_WIDTH;
        }
        made++;
    }
    free(cand);
    free(along);
    return made;
}

#endif
