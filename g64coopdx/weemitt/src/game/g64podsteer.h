/* g64coopdx: Glod's racing line and its computer racers (g64pod.c), as pure functions on plain numbers, as in
   g64podphys.h. They use only + - * / and square roots. The game includes this file in g64pod.c, and
   tests/net/podsteer_test.c tests it without the game. The game compiles it as C++ too.

   The racing line is a list of points, each with a height and a half width. A lap track's line closes on itself.
   A pod's place on the line is its segment and the share of the way along it (G64PSProgress).

   A computer racer (a bot) reads the line, its pod and the pods near it, and makes a controller's input each frame.
   The physics then runs as for a player. Its choices come from its skill and from its own random numbers, which
   live in its state. Every number here is Glod's own start value (docs/podrace/plan.md, section 11). */
#ifndef G64PODSTEER_H
#define G64PODSTEER_H

#include "g64podphys.h"

#define G64PS_LINE_MAX 256
/* The stretches ahead that a bot reads for its speed: this many, this far apart (units). A stretch d ahead allows
   G64PS_SLOW_PER_UNIT more speed for each unit of d. */
#define G64PS_BACK_COST 900.0f /* the cost of each segment back, squared, in squared units */
#define G64PS_SAMPLES 7
#define G64PS_SAMPLE_GAP 150.0f
#define G64PS_SLOW_PER_UNIT 0.018f
#define G64PS_NARROW_ADD 80.0f   /* a stretch of half width w allows (w + ADD) / FULL of the speed, */
#define G64PS_NARROW_FULL 260.0f /* all of it from a half width of 180 */
#define G64PS_NARROW_MIN 0.6f    /* and at least this share */

/* A line's point: a place and its half width. */
typedef struct {
    float x, y, z, w;
} G64PSPoint;

typedef struct {
    G64PSPoint pt[G64PS_LINE_MAX];
    int32_t count;
    int32_t loop; /* 1 for a lap track */
} G64PSLine;

/* A pod's place on the line: the segment from point seg to the next, the share along it, the signed distance from
   the line to the pod's right (-fz, fx of the segment's way), and the segment's way (dx, dz, a unit vector). */
typedef struct {
    int32_t seg;
    float along, side, dx, dz;
} G64PSProgress;

/* The skills of the difficulties: ROOKIE, PRO, ACE, WIZARD. */
enum { G64PS_ROOKIE, G64PS_PRO, G64PS_ACE, G64PS_WIZARD, G64PS_SKILLS };

typedef struct {
    float speedShare;  /* the share of top speed it drives at on straights */
    float lookFrames;  /* how far ahead it aims, in frames at its speed */
    float cornerCare;  /* how much it slows for a turn ahead: 1 is the right amount, less is late */
    float heatStop;    /* it lets go of a boost at this heat */
    float repairWear;  /* it repairs past this wear */
    int32_t mistakeIn; /* about one mistake in this many frames; 0 for none */
    int32_t boostUse;  /* 1 when it boosts */
} G64PSSkill;

static const G64PSSkill g64ps_skills[G64PS_SKILLS] = {
    {0.84f, 7.0f, 1.25f, 60.0f, 50.0f, 300, 0},
    {0.91f, 7.5f, 1.1f, 75.0f, 60.0f, 600, 1},
    {0.97f, 8.0f, 1.0f, 82.0f, 60.0f, 1200, 1},
    {1.0f, 8.5f, 0.95f, 84.0f, 65.0f, 0, 1},
};

/* A bot's state: 4-byte words only. */
typedef struct {
    uint32_t rng;
    float offset;     /* its place across the line's width, -1 to 1 */
    int32_t mistake;  /* frames left of a mistake: it steers late */
    int32_t boostStep;/* 0 none; 1 the throttle let go; 2 pressed again */
    int32_t skill;
} G64PSBot;

/* A pod near the bot: its place and its velocity. */
typedef struct {
    float x, z, vx, vz;
} G64PSOther;

static uint32_t g64ps_next(uint32_t *r) {
    uint32_t x = *r ? *r : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *r = x;
    return x;
}

static int32_t g64ps_wrap(const G64PSLine *l, int32_t i) {
    if (l->count <= 0)
        return 0;
    if (l->loop) {
        i %= l->count;
        return i < 0 ? i + l->count : i;
    }
    return i < 0 ? 0 : i >= l->count ? l->count - 1 : i;
}

/* The number of segments: a lap track's last point joins the first. */
static int32_t g64ps_segments(const G64PSLine *l) {
    return l->count < 2 ? 0 : l->loop ? l->count : l->count - 1;
}

/* The pod's place on segment s. Returns the squared distance in x and z. */
static float g64ps_on_segment(const G64PSLine *l, int32_t s, float x, float z, G64PSProgress *p) {
    const G64PSPoint *a = &l->pt[g64ps_wrap(l, s)], *b = &l->pt[g64ps_wrap(l, s + 1)];
    float dx = b->x - a->x, dz = b->z - a->z, len2 = dx * dx + dz * dz, t = 0.0f, len, px, pz;
    if (len2 > 0.0001f)
        t = ((x - a->x) * dx + (z - a->z) * dz) / len2;
    t = g64pp_clamp(t, 0.0f, 1.0f);
    len = g64pp_sqrt(len2);
    p->seg = s;
    p->along = t;
    p->dx = len > 0.0001f ? dx / len : 1.0f;
    p->dz = len > 0.0001f ? dz / len : 0.0f;
    px = a->x + dx * t - x;
    pz = a->z + dz * t - z;
    /* The right of the way (dx, dz) is (-dz, dx). */
    p->side = (x - (a->x + dx * t)) * -p->dz + (z - (a->z + dz * t)) * p->dx;
    return px * px + pz * pz;
}

/* The pod's place on the line, searched near its last segment (from - 4 to from + 8), or along the whole line when
   from is -1. A small rise in height between the pod and the line counts too: a bridge over a lower part of the
   line keeps its own segments. */
static G64PSProgress g64ps_progress(const G64PSLine *l, int32_t from, float x, float y, float z) {
    G64PSProgress best, p;
    float bestD = 1.0e30f, d, dy;
    int32_t s, n = g64ps_segments(l), lo, hi;
    best.seg = 0, best.along = 0.0f, best.side = 0.0f, best.dx = 1.0f, best.dz = 0.0f;
    if (n <= 0)
        return best;
    lo = from < 0 ? 0 : from - 4;
    hi = from < 0 ? n - 1 : from + 8;
    for (s = lo; s <= hi; s++) {
        int32_t k = l->loop ? g64ps_wrap(l, s) : s;
        if (k < 0 || k >= n)
            continue;
        d = g64ps_on_segment(l, k, x, z, &p);
        dy = y - l->pt[k].y;
        d += dy * dy * 0.25f;
        /* A segment behind the last costs more: where two parts of the line come near, a pod keeps to its own. */
        if (from >= 0 && s < from)
            d += (float)((from - s) * (from - s)) * G64PS_BACK_COST;
        if (d < bestD)
            bestD = d, best = p;
    }
    return best;
}

/* A point a distance ahead of a place on the line, at a share of the width across it (-1 to 1, to the right). */
static void g64ps_ahead_w(const G64PSLine *l, const G64PSProgress *from, float dist, float across, float out[3],
                          float *width) {
    int32_t s = from->seg, guard;
    float t = from->along;
    for (guard = 0; guard < G64PS_LINE_MAX * 2; guard++) {
        const G64PSPoint *a = &l->pt[g64ps_wrap(l, s)], *b = &l->pt[g64ps_wrap(l, s + 1)];
        float dx = b->x - a->x, dz = b->z - a->z, len = g64pp_sqrt(dx * dx + dz * dz), left = len * (1.0f - t);
        if (dist <= left || (!l->loop && s + 1 >= l->count - 1)) {
            float u = len > 0.0001f ? t + (dist < left ? dist : left) / len : 1.0f, w;
            float rx = len > 0.0001f ? -dz / len : 0.0f, rz = len > 0.0001f ? dx / len : 0.0f;
            u = g64pp_clamp(u, 0.0f, 1.0f);
            w = a->w + (b->w - a->w) * u;
            out[0] = a->x + dx * u + rx * across * w;
            out[1] = a->y + (b->y - a->y) * u;
            out[2] = a->z + dz * u + rz * across * w;
            if (width)
                *width = w;
            return;
        }
        dist -= left;
        t = 0.0f;
        s++;
    }
    out[0] = l->pt[0].x, out[1] = l->pt[0].y, out[2] = l->pt[0].z;
    if (width)
        *width = l->pt[0].w;
}

static void g64ps_ahead(const G64PSLine *l, const G64PSProgress *from, float dist, float across, float out[3]) {
    g64ps_ahead_w(l, from, dist, across, out, 0);
}

/* The line's turn between two distances ahead: 0 straight, 1 a right angle, 2 a full turn back. */
static float g64ps_bend(const G64PSLine *l, const G64PSProgress *from, float near, float far) {
    float a[3], b[3], c[3], ux, uz, vx, vz, ul, vl, dot;
    g64ps_ahead(l, from, near, 0.0f, a);
    g64ps_ahead(l, from, (near + far) * 0.5f, 0.0f, b);
    g64ps_ahead(l, from, far, 0.0f, c);
    ux = b[0] - a[0], uz = b[2] - a[2], vx = c[0] - b[0], vz = c[2] - b[2];
    ul = g64pp_sqrt(ux * ux + uz * uz), vl = g64pp_sqrt(vx * vx + vz * vz);
    if (ul < 0.001f || vl < 0.001f)
        return 0.0f;
    dot = (ux * vx + uz * vz) / (ul * vl);
    return 1.0f - dot;
}

/* A new bot: its skill and its seed. */
static void g64ps_bot_init(G64PSBot *b, int32_t skill, uint32_t seed) {
    b->rng = seed * 2654435761u + 0x9E3779B9u;
    if (!b->rng)
        b->rng = 1;
    b->skill = skill < 0 ? 0 : skill >= G64PS_SKILLS ? G64PS_SKILLS - 1 : skill;
    b->offset = ((float)(g64ps_next(&b->rng) % 1000) / 1000.0f - 0.5f) * 0.8f;
    b->mistake = 0;
    b->boostStep = 0;
}

/* The bot's input for this frame. others holds the other pods near it, count of them. */
static G64PPInput g64ps_drive(G64PSBot *bot, const G64PPParams *par, const G64PPBody *b, const G64PSLine *l,
                              const G64PSProgress *at, const G64PSOther *others, int32_t count) {
    const G64PSSkill *sk = &g64ps_skills[bot->skill];
    G64PPInput in;
    float v = g64pp_forward(b), look, target[3], dx, dz, len, side, ahead, bend, want, across = bot->offset;
    float wear = b->wear[0] > b->wear[1] ? b->wear[0] : b->wear[1], heat = b->heat[0] > b->heat[1] ? b->heat[0] : b->heat[1];
    int32_t k, burning = b->fire[0] || b->fire[1];
    in.stickX = in.stickY = 0;
    in.throttle = 1;
    in.brake = in.slide = in.repair = in.rollLeft = in.rollRight = 0;
    if (g64ps_segments(l) <= 0)
        return in;
    /* A pod just ahead and near the bot's side of the line: move across to the side with more room. */
    for (k = 0; k < count; k++) {
        float ox = others[k].x - b->x, oz = others[k].z - b->z;
        float fwd = ox * b->fx + oz * b->fz, right = ox * -b->fz + oz * b->fx;
        if (fwd > 0.0f && fwd < 90.0f && right > -30.0f && right < 30.0f)
            across += right > 0.0f ? -0.5f : 0.5f;
    }
    across = g64pp_clamp(across, -0.85f, 0.85f);
    /* Aim at a point ahead: farther with speed. */
    look = 60.0f + (v > 0.0f ? v : 0.0f) * sk->lookFrames;
    g64ps_ahead(l, at, look, across, target);
    dx = target[0] - b->x, dz = target[2] - b->z;
    len = g64pp_sqrt(dx * dx + dz * dz);
    if (len > 0.001f) {
        side = (dx * -b->fz + dz * b->fx) / len;
        ahead = (dx * b->fx + dz * b->fz) / len;
        /* The target behind the pod: a full turn toward its side. */
        if (ahead < 0.0f)
            side = side < 0.0f ? -1.0f : 1.0f;
        in.stickX = (int32_t)g64pp_clamp(side * 200.0f, -80.0f, 80.0f);
    }
    /* A mistake: the bot steers late for a few frames. */
    if (bot->mistake > 0) {
        bot->mistake--;
        in.stickX /= 4;
    } else if (sk->mistakeIn > 0 && g64ps_next(&bot->rng) % (uint32_t)sk->mistakeIn == 0) {
        bot->mistake = 4 + (int32_t)(g64ps_next(&bot->rng) % 6);
    }
    /* Speed: its share of top speed on straights, less for a turn ahead. Each stretch ahead allows a speed; a far
       stretch allows more, since there is room to slow down before it. */
    bend = g64ps_bend(l, at, look * 0.5f, look * 2.0f);
    want = par->top * 2.0f;
    for (k = 0; k < G64PS_SAMPLES; k++) {
        float d = (float)k * G64PS_SAMPLE_GAP;
        float bk = g64ps_bend(l, at, d, d + G64PS_SAMPLE_GAP * 2.0f);
        float spot[3], w, allow;
        g64ps_ahead_w(l, at, d, 0.0f, spot, &w);
        /* A narrow stretch allows less: a pod off its side falls or hits a wall. */
        allow = par->top * sk->speedShare * (1.0f - g64pp_clamp(bk * 1.6f * sk->cornerCare, 0.0f, 0.8f)) *
                    g64pp_clamp((w + G64PS_NARROW_ADD) / G64PS_NARROW_FULL, G64PS_NARROW_MIN, 1.0f) +
                d * G64PS_SLOW_PER_UNIT;
        if (allow < want)
            want = allow;
    }
    if (v > want * 1.08f)
        in.brake = 1, in.throttle = 0;
    else if (v > want)
        in.throttle = 0;
    /* A sharp turn: a slide swings the nose round. */
    if (bend > 0.5f && v > par->top * 0.5f)
        in.slide = 1;
    /* Repair: worn or burning, not while boosting. A better bot waits for a straight unless it burns. */
    if (!b->boosting && (burning || (wear > sk->repairWear && (bot->skill < G64PS_ACE || bend < 0.1f)))) {
        in.repair = 1;
        bot->boostStep = 0;
        return in;
    }
    /* The boost: nose down on a straight to fill the meter, then let go of the throttle and press it again. A boost
       goes on past the speed it would drive at, until its heat or a turn. */
    if (sk->boostUse && !burning) {
        if (b->boosting) {
            in.throttle = heat < sk->heatStop && bend <= 0.25f && v < want * 1.1f;
            in.brake = 0;
            bot->boostStep = 0;
        } else if (b->boostCharge >= 1.0f && bend < 0.12f && heat < sk->heatStop - 30.0f) {
            if (bot->boostStep == 0) {
                in.throttle = 0;
                bot->boostStep = 1;
            } else {
                in.throttle = 1;
                in.brake = 0;
                bot->boostStep = 0;
            }
        } else if (bend < 0.08f && v > par->top * 0.62f && in.throttle) {
            in.stickY = 80;
            bot->boostStep = 0;
        }
    }
    return in;
}

#endif
