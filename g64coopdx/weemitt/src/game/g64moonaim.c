/* g64coopdx: practice's Moon Pound aim (g64moonaim.h). A port of the practice ROM's moonaim.c. The slam falls through
   the collision mesh at a few mesh vertices, where the game's sphere test finds no contact. While the glove jumps,
   this code plays the slam forward for Z on each of the next 8 reads, with the game's contact test as a pure
   function, and looks for the nearest vertex whose dead zone the fall column could reach. It reads the game's faces
   and writes nothing to the game.

   Two changes from the console. The console spreads the build of the face buffer over several frames and stops
   each part when a time budget runs out. Here the whole build is made in one call, and nothing depends on time.
   The trainer runs after a frame, not before the next one (weemitt/src/port/frame.c): cell k is Z on the read k + 1
   frames from now, so the first cell's slam has one jump pass, and each later cell one more. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "platform.h"
#include "hand.h"
#include "g64moonaim.h"

#define MAX_FACES 192
#define MAX_CANDS 64
#define SLAM_PASSES 12     /* the passes after the jump passes: the slam's start, its hover and ten falls */
#define MAX_JUMPS G64_MOON_CELLS
#define PASSES_MAX (MAX_JUMPS + SLAM_PASSES)
#define FALL 14.0f         /* the slam's fall a pass (hand.c, MaintainAction) */
#define MIN_NY 0.25f       /* the lowest normal.y of a floor */
#define TOL 0.001f         /* the inside test's tolerance (collision.c) */
#define REACH 120.0f
#define BUILD_MOVE 24.0f
#define BUILD_DY 24.0f
#define BUILD_BELOW 330.0f /* the buffer holds the heights from 330 below to 80 above the glove of the build */
#define BUILD_ABOVE 80.0f
#define REFRESH 100
#define CAND_BUILD 72.0f   /* candidates are found this far from the buffer's center */
#define CAND_REACH 40.0f   /* and used this far from the fall column */
#define ZONE_STEPS 16
#define ZONE_RANGE 1.5f    /* the search starts when the column is this near the hole's center */
#define PHASE_WINDOW_TOP 2.0f
#define POLY_MAX 40
#define STICK_PER_UNIT (36.0f / 2.85f) /* raw stick units that move the column 1 unit */
#define STICK_DEAD 5.0f
#define MAX_ACTORS 1024
#define MAX_PLATFORMS 256

typedef struct MFace {
    f32 n[3], d;
    f32 v[3][3];
    f32 edir[3][3];
    f32 elen[3];
    f32 proj[4];
    u8 axis[2];
} MFace;

typedef struct Cand {
    f32 v[3];
    f32 cx, cz; /* the hole's center for a center one unit above the vertex, relative to the vertex */
} Cand;

typedef struct Buf {
    MFace faces[MAX_FACES];
    f32 bb[MAX_FACES][7]; /* lo x, y, z, hi x, y, z, normal.y */
    f32 key[MAX_FACES];   /* the squared distance from the center to the face's box */
    Cand cands[MAX_CANDS];
    int faceCount, candCount, worst;
    f32 x, y, z;          /* the center: the glove when the build was made */
    f32 cover;            /* every face within this distance of the center is in the buffer; < 0: none is sure */
    u8 full, cap;
} Buf;

static Buf act;
static int jumpActive, buildAge, rebuilds;
static f32 mJump, mSlam;
static const G64MoonIn *in;

static f32 Abs(f32 x) { return x < 0.0f ? -x : x; }
static f32 Dot(const f32 *a, const f32 *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static int finite_f(f32 v) { return v == v && v < 3.0e38f && v > -3.0e38f; }

void G64MoonReset(void) {
    jumpActive = 0;
    buildAge = 0;
    act.faceCount = act.candCount = 0;
    act.cover = -1.0f;
    act.full = act.cap = 0;
}

/* ---- The faces */

/* Copies a game face if its corners lie inside the box, with the face's own box in box. 0 if not, if a number is not
   finite, or if the contact test can never find a contact on it. */
static int load_face(const CollFace *c, MFace *o, f32 *box, f32 xlo, f32 xhi, f32 zlo, f32 zhi, f32 ylo, f32 yhi) {
    const f32 *src = (const f32 *)c;
    int i, k, axis;
    for (axis = 0; axis < 3; axis++) {
        f32 lo = axis == 0 ? xlo : axis == 1 ? ylo : zlo, hi = axis == 0 ? xhi : axis == 1 ? yhi : zhi;
        f32 mn = src[4 + axis], mx = mn;
        for (k = 0; k < 3; k++) {
            f32 v = src[4 + 3 * k + axis];
            if (!finite_f(v))
                return 0;
            mn = v < mn ? v : mn;
            mx = v > mx ? v : mx;
        }
        if (mx < lo || mn > hi)
            return 0;
        box[axis] = mn;
        box[3 + axis] = mx;
    }
    for (i = 0; i < 29; i++)
        if (!finite_f(src[i]))
            return 0;
    if (c->axis[0] > 2 || c->axis[1] > 2)
        return 0;
    if ((src[27] == 0.0f && src[28] == 0.0f) || (src[25] == 0.0f && src[26] == 0.0f))
        return 0;
    for (i = 0; i < 3; i++)
        o->n[i] = src[i];
    o->d = src[3];
    for (k = 0; k < 3; k++) {
        for (i = 0; i < 3; i++) {
            o->v[k][i] = src[4 + 3 * k + i];
            o->edir[k][i] = src[13 + 3 * k + i];
        }
        o->elen[k] = src[22 + k];
    }
    for (i = 0; i < 4; i++)
        o->proj[i] = src[25 + i];
    o->axis[0] = c->axis[0];
    o->axis[1] = c->axis[1];
    return 1;
}

static f32 box_key(const f32 *box, f32 cx, f32 cz) {
    f32 dx = box[0] > cx ? box[0] - cx : cx > box[3] ? cx - box[3] : 0.0f;
    f32 dz = box[2] > cz ? box[2] - cz : cz > box[5] ? cz - box[5] : 0.0f;
    return dx * dx + dz * dz;
}

static void find_worst(Buf *b) {
    int j;
    b->worst = 0;
    for (j = 1; j < b->faceCount; j++)
        if (b->key[j] > b->key[b->worst])
            b->worst = j;
}

static void set_box(Buf *b, int i, const f32 *box) {
    int k;
    for (k = 0; k < 6; k++)
        b->bb[i][k] = box[k];
    b->bb[i][6] = b->faces[i].n[1];
}

/* An actor's faces near the center, from its list of faces. A full buffer keeps the nearest. */
static void copy_actor(Buf *b, Actor *a, f32 reach) {
    CollFace *list = a->faces;
    Mesh *mesh;
    f32 dx, dz, rr, ylo = b->y - BUILD_BELOW, yhi = b->y + BUILD_ABOVE;
    int n, i;
    if (list == NULL || a->inst == NULL || a->inst->obj == NULL || (mesh = a->inst->obj->mesh) == NULL ||
        !finite_f(a->pos.x) || !finite_f(a->pos.z) || !finite_f(a->radius) || a->radius < 0.0f)
        return;
    n = mesh->numFaces;
    if (n < 1 || n > 8192)
        return;
    dx = a->pos.x - b->x;
    dz = a->pos.z - b->z;
    rr = reach + a->radius;
    if (dx * dx + dz * dz > rr * rr)
        return;
    for (i = 0; i < n; i++) {
        MFace tmp;
        f32 box[6], k;
        if (!load_face(&list[i], &tmp, box, b->x - reach, b->x + reach, b->z - reach, b->z + reach, ylo, yhi))
            continue;
        k = box_key(box, b->x, b->z);
        if (b->faceCount < MAX_FACES) {
            b->key[b->faceCount] = k;
            b->faces[b->faceCount] = tmp;
            set_box(b, b->faceCount++, box);
            if (b->faceCount == MAX_FACES)
                find_worst(b);
        } else {
            b->full = 1;
            if (k < b->key[b->worst]) {
                b->faces[b->worst] = tmp;
                set_box(b, b->worst, box);
                b->key[b->worst] = k;
                find_worst(b);
            }
        }
    }
}

/* Calls fn on each actor of the landscape's list, then on each platform the slam can touch. */
static void each_actor(void (*fn)(Actor *, void *), void *arg) {
    Actor *a = collisionList.head.collNext;
    Platform *p = platformList.head.next;
    int i;
    for (i = 0; i < MAX_ACTORS && a != NULL && a != &collisionList.head; i++, a = a->collNext)
        fn(a, arg);
    for (i = 0; i < MAX_PLATFORMS && p != NULL && p != &platformList.head; i++, p = p->next)
        if (!(p->flags & 0x84))
            fn(&p->actor, arg);
}

typedef struct {
    Buf *b;
    f32 reach;
} CopyArg;

static void copy_one(Actor *a, void *arg) {
    CopyArg *c = (CopyArg *)arg;
    copy_actor(c->b, a, c->reach);
}

/* ---- The hole candidates */

typedef struct Poly {
    int n;
    f32 p[POLY_MAX][2];
} Poly;

/* Keeps the part of a with ax * x + az * z < c. 0 if the result does not fit. */
static int clip_poly(const Poly *a, Poly *out, f32 ax, f32 az, f32 c) {
    int i;
    out->n = 0;
    for (i = 0; i < a->n; i++) {
        const f32 *p = a->p[i];
        const f32 *q = a->p[(i + 1) % a->n];
        f32 fp = ax * p[0] + az * p[1] - c;
        f32 fq = ax * q[0] + az * q[1] - c;
        if (fp < 0.0f) {
            if (out->n >= POLY_MAX)
                return 0;
            out->p[out->n][0] = p[0];
            out->p[out->n][1] = p[1];
            out->n++;
        }
        if ((fp < 0.0f) != (fq < 0.0f)) {
            f32 t = fp / (fp - fq);
            if (out->n >= POLY_MAX)
                return 0;
            out->p[out->n][0] = p[0] + t * (q[0] - p[0]);
            out->p[out->n][1] = p[1] + t * (q[1] - p[1]);
            out->n++;
        }
    }
    return 1;
}

static f32 poly_stats(const Poly *a, f32 *cx, f32 *cz) {
    f32 area = 0.0f, sx = 0.0f, sz = 0.0f;
    int i;
    if (a->n < 3)
        return 0.0f;
    for (i = 0; i < a->n; i++) {
        const f32 *p = a->p[i];
        const f32 *q = a->p[(i + 1) % a->n];
        f32 cr = p[0] * q[1] - q[0] * p[1];
        area += cr;
        sx += (p[0] + q[0]) * cr;
        sz += (p[1] + q[1]) * cr;
    }
    area *= 0.5f;
    if (Abs(area) < 1e-9f)
        return 0.0f;
    *cx = sx / (6.0f * area);
    *cz = sz / (6.0f * area);
    return Abs(area);
}

/* Whether a center above corner k of face f, in direction w, finds an inside contact on f. */
static int face_catches_dir(const MFace *f, int k, const f32 *w) {
    f32 a[3], b[3], c1[3], c2[3];
    int j = (k + 2) % 3, i;
    if (Dot(f->n, w) <= 0.0f)
        return 0;
    for (i = 0; i < 3; i++) {
        a[i] = f->edir[k][i];
        b[i] = -f->edir[j][i];
    }
    c1[0] = a[1] * w[2] - a[2] * w[1];
    c1[1] = a[2] * w[0] - a[0] * w[2];
    c1[2] = a[0] * w[1] - a[1] * w[0];
    c2[0] = w[1] * b[2] - w[2] * b[1];
    c2[1] = w[2] * b[0] - w[0] * b[2];
    c2[2] = w[0] * b[1] - w[1] * b[0];
    return Dot(c1, f->n) >= 0.0f && Dot(c2, f->n) >= 0.0f;
}

static int same_vertex(const f32 *a, const f32 *b) {
    return Abs(a[0] - b[0]) < 0.05f && Abs(a[1] - b[1]) < 0.05f && Abs(a[2] - b[2]) < 0.05f;
}

typedef struct Incident {
    u8 face, corner;
} Incident;

/* The vertex at corner k of face i: 1 and a candidate when the dead cone of its real edges reaches over a floor face
   that the sphere test misses. */
static int make_candidate(const Buf *b, int i, int k, Cand *out) {
    const f32 *v = b->faces[i].v[k];
    Incident inc[24];
    int nInc = 0, anyFeasible = 0, j, kk, q;
    Poly pa, pb, *cur = &pa, *next = &pb, *tmp;
    f32 areaSum = 0.0f, sx = 0.0f, sz = 0.0f;

    for (j = 0; j < b->faceCount; j++) {
        const MFace *f = &b->faces[j];
        const f32 *bb = b->bb[j];
        if (v[0] < bb[0] - 0.05f || v[0] > bb[3] + 0.05f || v[2] < bb[2] - 0.05f || v[2] > bb[5] + 0.05f ||
            v[1] < bb[1] - 0.05f || v[1] > bb[4] + 0.05f)
            continue;
        for (kk = 0; kk < 3; kk++) {
            if (!same_vertex(f->v[kk], v))
                continue;
            if (j < i && f->n[1] >= MIN_NY)
                return 0; /* an earlier up-facing face has this corner: that corner makes the candidate */
            if (nInc < 24) {
                inc[nInc].face = (u8)j;
                inc[nInc].corner = (u8)kk;
                nInc++;
            }
        }
    }
    /* The dead cone: for every real edge e at the vertex, (P - V) . e < 0, with P - V = d (wx, 1, wz). */
    cur->n = 4;
    cur->p[0][0] = cur->p[0][1] = -8.0f;
    cur->p[1][0] = 8.0f;
    cur->p[1][1] = -8.0f;
    cur->p[2][0] = cur->p[2][1] = 8.0f;
    cur->p[3][0] = -8.0f;
    cur->p[3][1] = 8.0f;
    for (q = 0; q < nInc; q++) {
        const MFace *f = &b->faces[inc[q].face];
        int c = inc[q].corner, p = (c + 2) % 3;
        if (f->elen[c] != -1.0f && f->elen[c] != 0.0f) {
            if (!clip_poly(cur, next, f->edir[c][0], f->edir[c][2], -f->edir[c][1]))
                return 0;
            tmp = cur;
            cur = next;
            next = tmp;
            if (cur->n == 0)
                return 0;
        }
        if (f->elen[p] != -1.0f && f->elen[p] != 0.0f) {
            if (!clip_poly(cur, next, -f->edir[p][0], -f->edir[p][2], f->edir[p][1]))
                return 0;
            tmp = cur;
            cur = next;
            next = tmp;
            if (cur->n == 0)
                return 0;
        }
    }
    /* The part of the cone that lies over a floor face at the vertex. */
    for (q = 0; q < nInc; q++) {
        const MFace *f = &b->faces[inc[q].face];
        int c = inc[q].corner, p = (c + 2) % 3, s;
        f32 ah[2], bh[2], cross, pcx, pcz, area;
        Poly part, part2;
        ah[0] = f->edir[c][0];
        ah[1] = f->edir[c][2];
        bh[0] = -f->edir[p][0];
        bh[1] = -f->edir[p][2];
        if (f->n[1] < MIN_NY)
            continue;
        cross = ah[0] * bh[1] - ah[1] * bh[0];
        if (Abs(cross) < 1e-9f)
            continue;
        if (cross < 0.0f) {
            f32 t0 = ah[0], t1 = ah[1];
            ah[0] = bh[0];
            ah[1] = bh[1];
            bh[0] = t0;
            bh[1] = t1;
        }
        if (!clip_poly(cur, &part, ah[1], -ah[0], 0.0f) || part.n == 0)
            continue;
        if (!clip_poly(&part, &part2, -bh[1], bh[0], 0.0f) || part2.n < 3)
            continue;
        area = poly_stats(&part2, &pcx, &pcz);
        if (area <= 1e-9f)
            continue;
        areaSum += area;
        sx += area * pcx;
        sz += area * pcz;
        /* Is there a direction in this part that no face at the vertex catches? */
        for (s = 0; s <= part2.n && !anyFeasible; s++) {
            f32 wx = pcx, wz = pcz, w[3];
            int caught = 0, r;
            if (s > 0) {
                wx = pcx + 0.9f * (part2.p[s - 1][0] - pcx);
                wz = pcz + 0.9f * (part2.p[s - 1][1] - pcz);
            }
            if (sqrtf(wx * wx + wz * wz) > 3.0f)
                continue;
            w[0] = wx;
            w[1] = 1.0f;
            w[2] = wz;
            for (r = 0; r < nInc && !caught; r++)
                caught = face_catches_dir(&b->faces[inc[r].face], inc[r].corner, w);
            anyFeasible = !caught;
        }
    }
    if (areaSum <= 0.0f || !anyFeasible)
        return 0;
    out->v[0] = v[0];
    out->v[1] = v[1];
    out->v[2] = v[2];
    out->cx = sx / areaSum;
    out->cz = sz / areaSum;
    return 1;
}

/* Fills b around center: the faces, then the candidates. */
static void build(Buf *b, const f32 *center) {
    CopyArg arg;
    int i, k;
    b->faceCount = b->candCount = 0;
    b->full = b->cap = 0;
    b->x = center[0];
    b->y = center[1];
    b->z = center[2];
    arg.b = b;
    arg.reach = REACH;
    each_actor(copy_one, &arg);
    b->cover = REACH;
    if (b->full) {
        b->cover = sqrtf(b->key[b->worst]);
        if (b->cover > REACH)
            b->cover = REACH;
    }
    for (i = 0; i < b->faceCount && !b->cap; i++) {
        const MFace *f = &b->faces[i];
        const f32 *bb = b->bb[i];
        if (f->n[1] < MIN_NY || bb[3] < b->x - CAND_BUILD || bb[0] > b->x + CAND_BUILD || bb[5] < b->z - CAND_BUILD ||
            bb[2] > b->z + CAND_BUILD)
            continue;
        for (k = 0; k < 3; k++) {
            f32 dx = f->v[k][0] - b->x, dz = f->v[k][2] - b->z;
            if (dx * dx + dz * dz > CAND_BUILD * CAND_BUILD)
                continue;
            if (b->candCount >= MAX_CANDS) {
                b->cap = 1;
                break;
            }
            if (make_candidate(b, i, k, &b->cands[b->candCount]))
                b->candCount++;
        }
    }
}

/* ---- The slam against the faces */

typedef struct Sim {
    u8 verdict;
    int passes, jumps;
    f32 P[PASSES_MAX + 1][3];
    f32 R[PASSES_MAX];
} Sim;

/* The center of the glove in each pass, and the radius, for a slam whose Z is read in the last of jumps jump
   passes. */
static void make_path(const f32 *pos, const f32 *vel, int jumps, Sim *s) {
    f32 vx = vel[0], vy = vel[1], vz = vel[2], r = in->radius;
    int k;
    s->jumps = jumps;
    s->passes = jumps + SLAM_PASSES;
    s->P[0][0] = pos[0];
    s->P[0][1] = pos[1];
    s->P[0][2] = pos[2];
    for (k = 0; k < s->passes; k++) {
        f32 dy, d;
        if (k >= jumps)
            r += (in->slamRadius - r) / 4.0f;
        s->R[k] = r;
        if (k <= jumps) {
            dy = vy;
            if (k < jumps)
                vy -= in->gravity;
        } else if (k <= jumps + 2) {
            dy = 0.0f;
        } else {
            dy = -FALL;
        }
        if (k == jumps)
            vy = 0.0f;
        s->P[k + 1][0] = s->P[k][0] + vx;
        s->P[k + 1][1] = s->P[k][1] + dy;
        s->P[k + 1][2] = s->P[k][2] + vz;
        d = sqrtf(vx * vx + vz * vz);
        if (d < 0.1f) {
            vx = vz = 0.0f;
        } else {
            f32 m = k < jumps ? mJump : mSlam;
            vx *= m;
            vz *= m;
        }
    }
}

/* collision.c NearEdges. */
static int near_edge(const f32 *pos, const MFace *f, f32 r) {
    int j, i;
    for (j = 0; j < 3; j++) {
        f32 t, e[3], d[3];
        if (f->elen[j] == -1.0f)
            continue;
        t = Dot(f->edir[j], pos) - Dot(f->v[j], f->edir[j]);
        if (t < 0.0f || t > f->elen[j])
            continue;
        for (i = 0; i < 3; i++) {
            e[i] = f->v[j][i] + f->edir[j][i] * t;
            d[i] = pos[i] - e[i];
        }
        if (Dot(d, d) < r * r)
            return 1;
    }
    return 0;
}

/* CollideActorWithPlane for one sphere. 0: no contact, 1: an inside contact (after is the new center), 2: an edge. */
static int collide(const f32 *c, const f32 *prev, f32 r, const MFace *f, f32 *after) {
    f32 pos[3], dist, q[3], u0, v0, alpha = -1.0f, beta;
    const f32 *p = f->proj;
    int i;
    pos[0] = c[0];
    pos[1] = c[1];
    pos[2] = c[2];
    dist = -(Dot(pos, f->n) + f->d);
    if (dist > 0.0f) {
        int k = 0;
        if (-(Dot(prev, f->n) + f->d) > 0.0f)
            return 0; /* seen from behind */
        while (dist > 0.0f) {
            for (i = 0; i < 3; i++)
                pos[i] = pos[i] * 0.9f + prev[i] * 0.1f;
            k++;
            dist = -(Dot(pos, f->n) + f->d);
            if (k == 20) {
                for (i = 0; i < 3; i++)
                    pos[i] = prev[i];
                dist = -(Dot(pos, f->n) + f->d);
                break;
            }
        }
    }
    if (r < -dist)
        return 0;
    for (i = 0; i < 3; i++)
        q[i] = pos[i] + f->n[i] * dist;
    u0 = q[f->axis[0]] - f->v[0][f->axis[0]];
    v0 = q[f->axis[1]] - f->v[0][f->axis[1]];
    if (p[0] == 0.0f) {
        beta = u0 / p[1];
        if (beta >= -TOL && beta <= 1.0f + TOL && p[2] != 0.0f)
            alpha = (v0 - beta * p[3]) / p[2];
    } else {
        f32 den = p[3] * p[0] - p[1] * p[2];
        if (Abs(den) < 1e-20f)
            return near_edge(pos, f, r) ? 2 : 0;
        beta = (v0 * p[0] - u0 * p[2]) / den;
        if (beta >= -TOL && beta <= 1.0f + TOL)
            alpha = (u0 - beta * p[1]) / p[0];
    }
    if (alpha < -TOL || alpha + beta > 1.0f + TOL)
        return near_edge(pos, f, r) ? 2 : 0;
    for (i = 0; i < 3; i++)
        after[i] = q[i] + f->n[i] * r;
    return 1;
}

/* AltitudeCheckPlane's inside test of the point q on f's plane, with the tolerance tol. */
static int inside_at(const MFace *f, const f32 *q, f32 tol) {
    f32 u0 = q[f->axis[0]] - f->v[0][f->axis[0]];
    f32 v0 = q[f->axis[1]] - f->v[0][f->axis[1]];
    const f32 *p = f->proj;
    f32 alpha, beta;
    if (p[0] == 0.0f) {
        if (p[2] == 0.0f)
            return 0;
        alpha = u0 / p[1];
        if (alpha < -tol || alpha > 1.0f + tol)
            return 0;
        beta = (v0 - alpha * p[3]) / p[2];
    } else {
        f32 den = p[3] * p[0] - p[1] * p[2];
        if (Abs(den) < 1e-20f)
            return 0;
        alpha = (v0 * p[0] - u0 * p[2]) / den;
        if (alpha < -tol || alpha > 1.0f + tol)
            return 0;
        beta = (u0 - alpha * p[1]) / p[0];
    }
    return !(beta < -tol || beta + alpha > 1.0f + tol);
}

static int footprint(const MFace *f, f32 x, f32 z) {
    f32 q[3];
    q[0] = x;
    q[1] = -(f->n[0] * x + f->n[2] * z + f->d) / f->n[1];
    q[2] = z;
    return inside_at(f, q, TOL);
}

static int sims;

/* Plays the slam, with no stick from now on. The verdict is G64_MC_LAND (a contact came first), G64_MC_CLIP (the
   center crossed a floor with no contact), G64_MC_NO_Z (the glove falls too fast for a slam), G64_MC_VOID (nothing
   below) or G64_MC_GREY (the buffer is not sure to hold what the slam reaches). */
static void simulate(const f32 *pos, const f32 *vel, int jumps, Sim *s) {
    static u8 idx[MAX_FACES];
    f32 lo0, hi0, lo2, hi2, ytop, ybot, ex, ez;
    int nIdx = 0, k, i, q;
    sims++;
    make_path(pos, vel, jumps, s);
    if (vel[1] - (f32)jumps * in->gravity <= -9.0f) {
        s->verdict = G64_MC_NO_Z;
        return;
    }
    lo0 = hi0 = s->P[0][0];
    lo2 = hi2 = s->P[0][2];
    ytop = ybot = s->P[0][1];
    for (k = 1; k <= s->passes; k++) {
        ybot = s->P[k][1] < ybot ? s->P[k][1] : ybot;
        ytop = s->P[k][1] > ytop ? s->P[k][1] : ytop;
        lo0 = s->P[k][0] < lo0 ? s->P[k][0] : lo0;
        hi0 = s->P[k][0] > hi0 ? s->P[k][0] : hi0;
        lo2 = s->P[k][2] < lo2 ? s->P[k][2] : lo2;
        hi2 = s->P[k][2] > hi2 ? s->P[k][2] : hi2;
    }
    lo0 -= in->slamRadius + 1.0f;
    hi0 += in->slamRadius + 1.0f;
    lo2 -= in->slamRadius + 1.0f;
    hi2 += in->slamRadius + 1.0f;
    ex = Abs(lo0 - act.x) > Abs(hi0 - act.x) ? Abs(lo0 - act.x) : Abs(hi0 - act.x);
    ez = Abs(lo2 - act.z) > Abs(hi2 - act.z) ? Abs(lo2 - act.z) : Abs(hi2 - act.z);
    if (act.cover <= 0.0f || ex * ex + ez * ez > act.cover * act.cover ||
        ybot - in->slamRadius - 1.0f < act.y - BUILD_BELOW || ytop + in->slamRadius + 1.0f > act.y + BUILD_ABOVE) {
        s->verdict = G64_MC_GREY;
        return;
    }
    ytop = -1e9f;
    ybot = 1e9f;
    for (i = 0; i < act.faceCount; i++) {
        const f32 *b = act.bb[i];
        if (b[3] >= lo0 && b[0] <= hi0 && b[5] >= lo2 && b[2] <= hi2) {
            idx[nIdx++] = (u8)i;
            ytop = b[4] > ytop ? b[4] : ytop;
            ybot = b[1] < ybot ? b[1] : ybot;
        }
    }
    s->verdict = G64_MC_VOID;
    for (k = 0; k < s->passes; k++) {
        const f32 *prev = s->P[k], *cur = s->P[k + 1];
        f32 r = s->R[k] + 1.0f, ylo, yhi, xlo, xhi, zlo, zhi, c[3];
        int contacts = 0, crossed = 0;
        /* Passes above every face near the column touch nothing; below them the fall is over. */
        if ((prev[1] < cur[1] ? prev[1] : cur[1]) - r > ytop)
            continue;
        if ((prev[1] > cur[1] ? prev[1] : cur[1]) + r < ybot)
            break;
        ylo = (prev[1] < cur[1] ? prev[1] : cur[1]) - r;
        yhi = (prev[1] > cur[1] ? prev[1] : cur[1]) + r;
        xlo = (prev[0] < cur[0] ? prev[0] : cur[0]) - r;
        xhi = (prev[0] > cur[0] ? prev[0] : cur[0]) + r;
        zlo = (prev[2] < cur[2] ? prev[2] : cur[2]) - r;
        zhi = (prev[2] > cur[2] ? prev[2] : cur[2]) + r;
        c[0] = cur[0];
        c[1] = cur[1];
        c[2] = cur[2];
        for (q = 0; q < nIdx && contacts < 4; q++) {
            const f32 *b = act.bb[idx[q]];
            f32 after[3];
            int res;
            if (b[4] < ylo || b[1] > yhi || b[3] < xlo || b[0] > xhi || b[5] < zlo || b[2] > zhi)
                continue;
            res = collide(c, prev, s->R[k], &act.faces[idx[q]], after);
            if (res) {
                contacts++;
                if (res == 1) {
                    c[0] = after[0];
                    c[1] = after[1];
                    c[2] = after[2];
                }
            }
        }
        if (contacts) {
            s->verdict = G64_MC_LAND;
            return;
        }
        for (q = 0; q < nIdx && !crossed; q++) {
            const f32 *b = act.bb[idx[q]];
            const MFace *f;
            if (b[6] < MIN_NY || cur[0] < b[0] - 1.0f || cur[0] > b[3] + 1.0f || cur[2] < b[2] - 1.0f ||
                cur[2] > b[5] + 1.0f)
                continue;
            f = &act.faces[idx[q]];
            if (Dot(f->n, prev) + f->d >= 0.0f && Dot(f->n, cur) + f->d < 0.0f && footprint(f, cur[0], cur[2]))
                crossed = 1;
        }
        if (crossed) {
            s->verdict = G64_MC_CLIP;
            return;
        }
    }
}

/* One jump pass with no stick and no contact. */
static void advance_jump(f32 *pos, f32 *vel) {
    f32 d = sqrtf(vel[0] * vel[0] + vel[2] * vel[2]);
    pos[0] += vel[0];
    pos[1] += vel[1];
    pos[2] += vel[2];
    if (d < 0.1f) {
        vel[0] = vel[2] = 0.0f;
    } else {
        vel[0] *= mJump;
        vel[2] *= mJump;
    }
    vel[1] -= in->gravity;
}

/* ---- One game frame */

void G64MoonStep(const G64MoonIn *input, G64MoonView *out) {
    static Sim sim[G64_MOON_CELLS], scratch;
    const Sim *aim;
    int aimCell = -1, grey[G64_MOON_CELLS], k, candShort = 0, flags = 0;

    in = input;
    sims = 0;
    memset(out, 0, sizeof *out);
    out->aimCell = 255;
    out->rebuilds = rebuilds;
    if (in->scaled || in->waterState || in->mode != HAND_JUMP || in->onGround) {
        out->why = in->scaled ? G64_MW_SCALE : in->waterState ? G64_MW_WATER : G64_MW_NOT_JUMP;
        jumpActive = 0;
        return;
    }
    /* Each jump pass keeps 0.7 of the speed (MoveHand, no stick) and the air friction (UpdateActor); a slam pass half
       that. */
    mJump = (1.0f - (1.0f - in->handFriction) / 4.0f) * 0.7f;
    mSlam = mJump * 0.5f;
    /* The face buffer: built again at the start of a jump, when the glove has moved away from the build's center
       sideways or in height, and now and then. */
    {
        f32 dx = in->pos[0] - act.x, dz = in->pos[2] - act.z, dy = in->pos[1] - act.y;
        if (buildAge < 0xFFFF)
            buildAge++;
        if (!jumpActive || act.cover < 0.0f || Abs(dy) > BUILD_DY || dx * dx + dz * dz > BUILD_MOVE * BUILD_MOVE ||
            buildAge >= REFRESH) {
            build(&act, in->pos);
            buildAge = 0;
            rebuilds++;
        }
        jumpActive = 1;
    }
    out->rebuilds = rebuilds;
    out->faces = act.faceCount;
    out->cands = act.candCount;
    if (act.faceCount == 0) {
        out->why = G64_MW_NO_FACES;
        return;
    }
    out->live = 1;
    out->why = G64_MW_OK;
    /* The strip: Z on the read 1 to 8 frames from now. A cell is grey while A still lifts the jump, or while the
       action's lock would refuse its Z. */
    for (k = 0; k < G64_MOON_CELLS; k++) {
        grey[k] = (in->aHeld && in->actionTime < 5) || in->actionLock > k + 1;
        if (!grey[k] && aimCell < 0)
            aimCell = k;
    }
    for (k = 0; k < G64_MOON_CELLS; k++) {
        simulate(in->pos, in->vel, k + 1, &sim[k]);
        out->cell[k] = sim[k].verdict;
        if (grey[k])
            out->cell[k] = (unsigned char)(out->cell[k] == G64_MC_NO_Z ? G64_MC_NO_Z : G64_MC_GREY);
    }
    if (in->aHeld && in->actionTime < 5)
        flags |= G64_MOWF_A_HELD;
    if (aimCell < 0)
        aimCell = 0; /* every cell is grey: the aim follows the first one all the same */
    aim = &sim[aimCell];
    out->aimCell = aimCell;
    out->hover = aim->P[aim->jumps + 1][1];
    out->col[0] = aim->P[aim->jumps + 3][0];
    out->col[1] = aim->P[aim->jumps + 3][2];
    /* The nearest hole. The candidates were found within CAND_BUILD of the build's center. */
    {
        f32 colDist = sqrtf((out->col[0] - act.x) * (out->col[0] - act.x) + (out->col[1] - act.z) * (out->col[1] - act.z));
        f32 best = CAND_BUILD - colDist, bd = 0.0f;
        int bi = -1, i;
        if (best < CAND_REACH)
            candShort = 1;
        else
            best = CAND_REACH;
        for (i = 0; i < act.candCount; i++) {
            const Cand *c = &act.cands[i];
            f32 d = 1e9f, tx, tz, dist;
            if (c->v[1] > in->pos[1])
                continue;
            for (k = aim->jumps + 3; k <= aim->passes; k++) {
                f32 h = aim->P[k][1] - c->v[1];
                if (h > 0.0f && h < d)
                    d = h;
            }
            if (d > 1e8f)
                continue;
            tx = c->v[0] + d * c->cx;
            tz = c->v[2] + d * c->cz;
            dist = sqrtf((tx - out->col[0]) * (tx - out->col[0]) + (tz - out->col[1]) * (tz - out->col[1]));
            if (dist < best) {
                best = dist;
                bi = i;
                bd = d;
            }
        }
        if (bi >= 0) {
            const Cand *c = &act.cands[bi];
            out->hasTarget = 1;
            out->vtx[0] = c->v[0];
            out->vtx[1] = c->v[1];
            out->vtx[2] = c->v[2];
            out->phase = bd;
            out->target[0] = c->v[0] + bd * c->cx;
            out->target[1] = c->v[2] + bd * c->cz;
            out->dx = out->target[0] - out->col[0];
            out->dz = out->target[1] - out->col[1];
            out->dist = best;
            if (aim->verdict == G64_MC_CLIP) {
                out->zoneKnown = 1;
                out->dist = 0.0f;
            } else if (best < ZONE_RANGE && aim->verdict != G64_MC_NO_Z && aim->verdict != G64_MC_GREY &&
                       bd <= PHASE_WINDOW_TOP) {
                /* The nearest column that clips, on the line from the column through the hole's center. The jump
                   passes before the aim cell's Z are played first. */
                f32 ux = best > 1e-6f ? out->dx / best : 0.0f, uz = best > 1e-6f ? out->dz / best : 0.0f;
                f32 span = best + 0.3f, step = span / ZONE_STEPS < 0.02f ? 0.02f : span / ZONE_STEPS, s;
                f32 p0[3], v0[3];
                for (k = 0; k < 3; k++) {
                    p0[k] = in->pos[k];
                    v0[k] = in->vel[k];
                }
                for (k = 0; k < aimCell; k++)
                    advance_jump(p0, v0);
                for (s = step; s <= span; s += step) {
                    f32 pp[3];
                    pp[0] = p0[0] + ux * s;
                    pp[1] = p0[1];
                    pp[2] = p0[2] + uz * s;
                    simulate(pp, v0, 1, &scratch);
                    if (scratch.verdict == G64_MC_CLIP) {
                        out->zoneKnown = 1;
                        out->dist = s;
                        break;
                    }
                }
            }
        }
    }
    /* The direction on the screen, and the stick that would close the gap. */
    if (out->hasTarget) {
        f32 sn = __sinf(in->camYaw), cs = __cosf(in->camYaw), sx, sy;
        out->fwd = out->dx * sn + out->dz * cs;
        out->right = -out->dx * cs + out->dz * sn;
        sx = out->right * STICK_PER_UNIT;
        sy = out->fwd * STICK_PER_UNIT;
        out->stickX = Abs(sx) < 0.5f ? 0.0f : sx + (sx > 0.0f ? STICK_DEAD : -STICK_DEAD);
        out->stickY = Abs(sy) < 0.5f ? 0.0f : sy + (sy > 0.0f ? STICK_DEAD : -STICK_DEAD);
    }
    out->flags = flags | (in->noExit ? G64_MOWF_NO_EXIT : 0) | (act.full ? G64_MOWF_FULL : 0) |
                 ((act.cap || candShort) ? G64_MOWF_CANDS : 0);
    out->sims = sims;
}

/* ---- The holes of the collision view */

int G64MoonHoles(const float center[3], float out[G64_MOON_HOLES][3], int *capped) {
    static Buf hb;
    f32 c[3];
    int i, n;
    c[0] = center[0];
    c[1] = center[1];
    c[2] = center[2];
    build(&hb, c);
    n = hb.candCount < G64_MOON_HOLES ? hb.candCount : G64_MOON_HOLES;
    for (i = 0; i < n; i++) {
        out[i][0] = hb.cands[i].v[0] + hb.cands[i].cx;
        out[i][1] = hb.cands[i].v[1];
        out[i][2] = hb.cands[i].v[2] + hb.cands[i].cz;
    }
    *capped = hb.cap;
    return n;
}

/* ---- The wall in front of the ball (the wall-clip trainer) */

#define WALL_RANGE 60.0f  /* walls this far from the ball (plane distance) and its column are looked at */
#define WALL_BELOW 30.0f  /* faces from this far below the ball's center */
#define WALL_ABOVE 30.0f  /* to this far above it */
#define WALL_MAX_NY 0.3f  /* the largest |normal.y| of a wall */
#define WALL_MIN_COS 0.2f /* the ball's direction must hit the face at least this square on */
#define WALL_TOL 0.02f    /* the inside test is this generous: the seam between two triangles is no gap */

typedef struct {
    const f32 *pos, *dir, *vel;
    G64WallHit *out;
} WallArg;

static void wall_actor(Actor *a, void *arg) {
    WallArg *w = (WallArg *)arg;
    const f32 *pos = w->pos, *dir = w->dir, *vel = w->vel;
    G64WallHit *out = w->out;
    CollFace *list = a->faces;
    f32 dx, dz, rr;
    int n, i, k;
    if (list == NULL || a->inst == NULL || a->inst->obj == NULL || a->inst->obj->mesh == NULL ||
        !finite_f(a->pos.x) || !finite_f(a->pos.z) || !finite_f(a->radius) || a->radius < 0.0f)
        return;
    n = a->inst->obj->mesh->numFaces;
    if (n < 1 || n > 8192)
        return;
    dx = a->pos.x - pos[0];
    dz = a->pos.z - pos[2];
    rr = WALL_RANGE + a->radius;
    if (dx * dx + dz * dz > rr * rr)
        return;
    for (i = 0; i < n; i++) {
        MFace tmp;
        f32 box[6], nd, dist, t, hit[3];
        if (!load_face(&list[i], &tmp, box, pos[0] - WALL_RANGE, pos[0] + WALL_RANGE, pos[2] - WALL_RANGE,
                       pos[2] + WALL_RANGE, pos[1] - WALL_BELOW, pos[1] + WALL_ABOVE))
            continue;
        if (Abs(tmp.n[1]) >= WALL_MAX_NY)
            continue;
        nd = tmp.n[0] * dir[0] + tmp.n[2] * dir[2];
        dist = Dot(tmp.n, pos) + tmp.d;
        if (nd > -WALL_MIN_COS || dist < 0.0f || dist > WALL_RANGE || (out->found && dist >= out->dist))
            continue;
        t = dist / -nd;
        for (k = 0; k < 3; k++)
            hit[k] = pos[k] + (k == 1 ? 0.0f : dir[k] * t);
        if (!inside_at(&tmp, hit, WALL_TOL))
            continue;
        out->found = 1;
        out->dist = dist;
        out->cosA = -nd;
        out->speedN = -(tmp.n[0] * vel[0] + tmp.n[2] * vel[2]);
        for (k = 0; k < 3; k++) {
            out->point[k] = hit[k];
            out->normal[k] = tmp.n[k];
        }
    }
}

int G64MoonWallScan(const float pos[3], const float vel[3], G64WallHit *out) {
    f32 sp = sqrtf(vel[0] * vel[0] + vel[2] * vel[2]), dir[3];
    WallArg w;
    memset(out, 0, sizeof *out);
    if (!(sp >= 1.0f) || !finite_f(sp) || !finite_f(pos[0]) || !finite_f(pos[1]) || !finite_f(pos[2]))
        return 0;
    dir[0] = vel[0] / sp;
    dir[1] = 0.0f;
    dir[2] = vel[2] / sp;
    w.pos = pos;
    w.dir = dir;
    w.vel = vel;
    w.out = out;
    each_actor(wall_actor, &w);
    return out->found;
}

PORT_C_END
