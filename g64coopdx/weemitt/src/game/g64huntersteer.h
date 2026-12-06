/* g64coopdx: the hunter's steering (g64hunter.c), as pure functions on plain numbers. They use only + - * / and
   square roots, which every machine computes to the same bits. The game includes this file in g64hunter.c, and
   tests/net/hunter_test.c tests it without the game.

   A trail is a ring of a player's places, one a frame. Places are numbered from the trail's start: place i is at
   ring[i % size], and the ring holds places len - size to len - 1. */
#ifndef G64HUNTERSTEER_H
#define G64HUNTERSTEER_H

typedef struct {
    float x, y, z;
} G64HVec;

static float g64h_sqrt(float v) {
    return v > 0.0f ? __builtin_sqrtf(v) : 0.0f;
}

static float g64h_dist(const G64HVec *a, const G64HVec *b) {
    float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;
    return g64h_sqrt(dx * dx + dy * dy + dz * dz);
}

static float g64h_dist2d(const G64HVec *a, const G64HVec *b) {
    float dx = a->x - b->x, dz = a->z - b->z;
    return g64h_sqrt(dx * dx + dz * dz);
}

/* The oldest place the ring still holds. */
static int g64h_oldest(int size, int len) {
    return len > size ? len - size : 0;
}

/* Moves pos toward goal by at most step. With flat set, only along x and z. Returns the distance moved. */
static float g64h_toward(G64HVec *pos, const G64HVec *goal, float step, int flat) {
    float dx = goal->x - pos->x, dy = flat ? 0.0f : goal->y - pos->y, dz = goal->z - pos->z;
    float d = g64h_sqrt(dx * dx + dy * dy + dz * dz);
    if (d <= step) {
        pos->x = goal->x;
        pos->z = goal->z;
        if (!flat)
            pos->y = goal->y;
        return d;
    }
    if (d > 0.0f) {
        pos->x += dx * step / d;
        pos->z += dz * step / d;
        if (!flat)
            pos->y += dy * step / d;
    }
    return d > 0.0f ? step : 0.0f;
}

/* Walks pos along a trail from place *cursor, by at most step, and never past place limit. The cursor moves on to
   each place that pos reaches. A cursor older than the ring's oldest place goes to that place. Returns the distance
   walked. */
static float g64h_follow(G64HVec *pos, const G64HVec *ring, int size, int len, int *cursor, int limit, float step) {
    float walked = 0.0f;
    int c = *cursor, oldest = g64h_oldest(size, len);
    if (len <= 0)
        return 0.0f;
    if (limit > len - 1)
        limit = len - 1;
    if (c < oldest)
        c = oldest;
    if (c > limit)
        c = limit;
    if (c < oldest) {
        *cursor = c;
        return 0.0f;
    }
    while (step > 0.0f) {
        const G64HVec *p = &ring[c % size];
        float d = g64h_dist(pos, p);
        if (d <= step) {
            *pos = *p;
            step -= d;
            walked += d;
            if (c >= limit)
                break;
            c++;
        } else {
            g64h_toward(pos, p, step, 0);
            walked += step;
            break;
        }
    }
    *cursor = c;
    return walked;
}

/* The place of the trail, from place from on, that is nearest to at and within reach. -1 when there's none. The
   earliest of equal ones. */
static int g64h_nearest(const G64HVec *ring, int size, int len, int from, const G64HVec *at, float reach) {
    int i, best = -1;
    float bestD = reach;
    if (from < g64h_oldest(size, len))
        from = g64h_oldest(size, len);
    for (i = from; i < len; i++) {
        float d = g64h_dist(&ring[i % size], at);
        if (d <= bestD) {
            bestD = d;
            best = i;
        }
    }
    return best;
}

/* Where to head for a target that moves at vel a frame: the place it reaches in the frames the hunter needs to get
   there at speed, at most maxFrames. The height stays the target's. */
static G64HVec g64h_lead(const G64HVec *hunter, const G64HVec *target, const G64HVec *vel, float speed, int maxFrames) {
    G64HVec aim = *target;
    float t = speed > 0.0f ? g64h_dist2d(hunter, target) / speed : 0.0f;
    int i;
    if (t > (float)maxFrames)
        t = (float)maxFrames;
    /* Twice: the frames to the aimed place, not to the target's place now. */
    for (i = 0; i < 2; i++) {
        aim.x = target->x + vel->x * t;
        aim.z = target->z + vel->z * t;
        t = speed > 0.0f ? g64h_dist2d(hunter, &aim) / speed : 0.0f;
        if (t > (float)maxFrames)
            t = (float)maxFrames;
    }
    return aim;
}

/* 1 when the segment from a to b passes through the triangle v0 v1 v2, from either side. */
static int g64h_segment_hits(const G64HVec *a, const G64HVec *b, const G64HVec *v0, const G64HVec *v1,
                             const G64HVec *v2) {
    float e1x = v1->x - v0->x, e1y = v1->y - v0->y, e1z = v1->z - v0->z;
    float e2x = v2->x - v0->x, e2y = v2->y - v0->y, e2z = v2->z - v0->z;
    float dx = b->x - a->x, dy = b->y - a->y, dz = b->z - a->z;
    float px = dy * e2z - dz * e2y, py = dz * e2x - dx * e2z, pz = dx * e2y - dy * e2x;
    float det = e1x * px + e1y * py + e1z * pz;
    float tx, ty, tz, u, v, t, qx, qy, qz;
    if (det > -1e-6f && det < 1e-6f)
        return 0;
    tx = a->x - v0->x;
    ty = a->y - v0->y;
    tz = a->z - v0->z;
    u = (tx * px + ty * py + tz * pz) / det;
    if (u < 0.0f || u > 1.0f)
        return 0;
    qx = ty * e1z - tz * e1y;
    qy = tz * e1x - tx * e1z;
    qz = tx * e1y - ty * e1x;
    v = (dx * qx + dy * qy + dz * qz) / det;
    if (v < 0.0f || u + v > 1.0f)
        return 0;
    t = (e2x * qx + e2y * qy + e2z * qz) / det;
    return t > 0.0f && t < 1.0f;
}

/* 1 when the segment from a to b comes within r of c along x and z: a cheap test before the triangles of a mesh. */
static int g64h_segment_near2d(const G64HVec *a, const G64HVec *b, const G64HVec *c, float r) {
    float dx = b->x - a->x, dz = b->z - a->z, ex = c->x - a->x, ez = c->z - a->z;
    float len2 = dx * dx + dz * dz, t = 0.0f, fx, fz;
    if (len2 > 0.0f) {
        t = (ex * dx + ez * dz) / len2;
        if (t < 0.0f)
            t = 0.0f;
        if (t > 1.0f)
            t = 1.0f;
    }
    fx = ex - dx * t;
    fz = ez - dz * t;
    return fx * fx + fz * fz <= r * r;
}

/* The player to chase: the nearest of those with a bit in eligible. The current target stays while it is eligible
   and no other is nearer by more than a quarter. -1 when none is eligible. */
static int g64h_choose(const G64HVec *hunter, const G64HVec *players, int count, unsigned eligible, int current) {
    int p, best = -1;
    float bestD = 0.0f, curD = 0.0f;
    for (p = 0; p < count; p++) {
        float d;
        if (!((eligible >> p) & 1))
            continue;
        d = g64h_dist(hunter, &players[p]);
        if (best < 0 || d < bestD) {
            best = p;
            bestD = d;
        }
        if (p == current)
            curD = d;
    }
    if (current >= 0 && current < count && ((eligible >> current) & 1) && !(bestD * 1.25f < curD))
        return current;
    return best;
}

#endif
