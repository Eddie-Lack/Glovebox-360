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
/* Boost strips: on the longest straights of the line. */
#define G64PS_STRIPS 3
#define G64PS_STRIP_RUN 700.0f  /* the shortest straight that gets one */
#define G64PS_STRIP_LONG 260.0f /* a strip's longest length */
#define G64PS_STRIP_BEND 0.015f /* the most turn from a straight's first segment (1 - cosine): about 10 degrees */
#define G64PS_STRIP_RISE 0.2f   /* the most rise for each unit along */
#define G64PS_STRIP_HALF 40.0f  /* a strip's widest half width */
#define G64PS_STRIP_HIGH 70.0f  /* a pod this far from the strip's height is not on it */
/* Hazards: fire jets and sliding barriers, spread along the line. */
#define G64PS_HAZARDS 4
#define G64PS_HAZARD_EVERY 1500.0f /* one hazard for each this many units of line */
#define G64PS_HAZARD_CLEAR 300.0f  /* the least way from a hazard to a boost strip */
#define G64PS_JET_RADIUS 34.0f     /* a jet's flame, across */
#define G64PS_JET_HIGH 90.0f       /* and up */
#define G64PS_JET_CYCLE 60         /* frames of a jet's cycle */
#define G64PS_JET_ON 20            /* of which it burns this many */
#define G64PS_JET_WARN 10          /* and sputters this many before */
#define G64PS_BAR_CYCLE 80         /* frames of a barrier's way across and back */
#define G64PS_BAR_SHARE 0.25f      /* a barrier's half length, as a share of the line's half width */
#define G64PS_BAR_THICK 12.0f      /* its half thickness */
#define G64PS_BAR_HIGH 50.0f       /* its height */
#define G64PS_BAR_ROOM 120.0f      /* a barrier only where the line's half width is this or more; else a jet */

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
    float boostPast;   /* a boost goes on up to this many times the speed it drives at */
} G64PSSkill;

static const G64PSSkill g64ps_skills[G64PS_SKILLS] = {
    {0.84f, 7.0f, 1.25f, 60.0f, 50.0f, 300, 0, 1.0f},
    {0.91f, 7.5f, 1.1f, 75.0f, 60.0f, 600, 1, 1.2f},
    {0.97f, 8.0f, 1.0f, 82.0f, 60.0f, 1200, 1, 1.3f},
    {1.0f, 8.5f, 0.95f, 84.0f, 65.0f, 0, 1, 1.45f},
};

/* A bot's state: 4-byte words only. */
typedef struct {
    uint32_t rng;
    float offset;     /* its place across the line's width, -1 to 1 */
    int32_t mistake;  /* frames left of a mistake: it steers late */
    int32_t boostStep;/* 0 none; 1 the throttle let go; 2 pressed again */
    int32_t skill;
    float form;       /* its form in this race, from its seed: times the speed it drives at */
    float pace;       /* and its pace for the nearest player (g64ps_pace), or 1 */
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

/* The pod's place on the line among segments lo to hi, from its last segment from. bestD gets the cost of the best
   place found, and keeps its value when none beats it. A small rise in height between the pod and the line counts
   too: a bridge over a lower part of the line keeps its own segments. */
static void g64ps_progress_in(const G64PSLine *l, int32_t from, int32_t lo, int32_t hi, float x, float y, float z,
                              G64PSProgress *best, float *bestD) {
    G64PSProgress p;
    float d, dy;
    int32_t s, n = g64ps_segments(l);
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
        if (d < *bestD)
            *bestD = d, *best = p;
    }
}

/* The pod's place on the line, searched near its last segment (from - 4 to from + 8), or along the whole line when
   from is -1. */
static G64PSProgress g64ps_progress(const G64PSLine *l, int32_t from, float x, float y, float z) {
    G64PSProgress best;
    float bestD = 1.0e30f;
    int32_t n = g64ps_segments(l);
    best.seg = 0, best.along = 0.0f, best.side = 0.0f, best.dx = 1.0f, best.dz = 0.0f;
    if (n <= 0)
        return best;
    g64ps_progress_in(l, from, from < 0 ? 0 : from - 4, from < 0 ? n - 1 : from + 8, x, y, z, &best, &bestD);
    return best;
}

/* The same, with the line's shortcuts: pairs of points (from, to), count of them. A pod past a shortcut's start
   and short of its end may be on it: the place near its end counts too. */
static G64PSProgress g64ps_progress_cuts(const G64PSLine *l, int32_t from, float x, float y, float z,
                                         const int32_t (*cuts)[2], int32_t count) {
    G64PSProgress best;
    float bestD = 1.0e30f;
    int32_t n = g64ps_segments(l), c;
    best.seg = 0, best.along = 0.0f, best.side = 0.0f, best.dx = 1.0f, best.dz = 0.0f;
    if (n <= 0)
        return best;
    if (from < 0)
        return g64ps_progress(l, from, x, y, z);
    g64ps_progress_in(l, from, from - 4, from + 8, x, y, z, &best, &bestD);
    /* The search near a shortcut's end stops at the line's last segment: on a lap, past it is the next lap. */
    for (c = 0; c < count; c++)
        if (from >= cuts[c][0] - 4 && from < cuts[c][1] - 4)
            g64ps_progress_in(l, from, cuts[c][1] - 4, cuts[c][1] + 8 < n ? cuts[c][1] + 8 : n - 1, x, y, z, &best,
                              &bestD);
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
#define G64PS_FORM 0.03f /* a bot's best and worst form: a race of the same racers ends differently each time */
static void g64ps_bot_init(G64PSBot *b, int32_t skill, uint32_t seed) {
    b->rng = seed * 2654435761u + 0x9E3779B9u;
    if (!b->rng)
        b->rng = 1;
    b->skill = skill < 0 ? 0 : skill >= G64PS_SKILLS ? G64PS_SKILLS - 1 : skill;
    b->offset = ((float)(g64ps_next(&b->rng) % 1000) / 1000.0f - 0.5f) * 0.8f;
    b->mistake = 0;
    b->boostStep = 0;
    b->form = 1.0f + ((float)(g64ps_next(&b->rng) % 1001) / 500.0f - 1.0f) * G64PS_FORM;
    b->pace = 1.0f;
}

/* A bot's pace from its way ahead of the nearest player's pod, in segments (less than 0 behind it): a little slower
   far ahead, a little faster far behind. Within G64PS_PACE_FREE segments it drives as it is. */
#define G64PS_PACE_FREE 4.0f
#define G64PS_PACE_FULL 24.0f
#define G64PS_PACE_SLOW 0.05f
#define G64PS_PACE_FAST 0.05f
static float g64ps_pace(float ahead) {
    float off = g64pp_abs(ahead) - G64PS_PACE_FREE;
    off = g64pp_clamp(off / (G64PS_PACE_FULL - G64PS_PACE_FREE), 0.0f, 1.0f);
    return ahead > 0.0f ? 1.0f - G64PS_PACE_SLOW * off : 1.0f + G64PS_PACE_FAST * off;
}

/* The bot's input for this frame. others holds the other pods near it, count of them. */
static G64PPInput g64ps_drive(G64PSBot *bot, const G64PPParams *par, const G64PPBody *b, const G64PSLine *l,
                              const G64PSProgress *at, const G64PSOther *others, int32_t count) {
    const G64PSSkill *sk = &g64ps_skills[bot->skill];
    G64PPInput in;
    float v = g64pp_forward(b), look, target[3], dx, dz, len, side, ahead, bend, want, across = bot->offset;
    float wear = b->wear[0] > b->wear[1] ? b->wear[0] : b->wear[1], heat = b->heat[0] > b->heat[1] ? b->heat[0] : b->heat[1];
    float share = sk->speedShare * bot->form * bot->pace;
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
        allow = par->top * share * (1.0f - g64pp_clamp(bk * 1.6f * sk->cornerCare, 0.0f, 0.8f)) *
                    g64pp_clamp((w + G64PS_NARROW_ADD) / G64PS_NARROW_FULL, G64PS_NARROW_MIN, 1.0f) +
                d * G64PS_SLOW_PER_UNIT;
        if (allow < want)
            want = allow;
    }
    /* Too fast for a turn ahead: the air brake. Too fast for the straight, after a boost: it only lets go. */
    if (v > want * 1.08f && (want < par->top * share * 0.97f || !sk->boostUse))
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
            in.throttle = heat < sk->heatStop && bend <= 0.25f && v < want * sk->boostPast;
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

/* A boost strip: both ends' x, y, z on the line (the line's height) and its half width. */
typedef struct {
    float a[3], b[3], w;
} G64PSStrip;

/* 1 when segment s rises gently enough for a straight. */
static int32_t g64ps_flat(const G64PSLine *l, int32_t s) {
    const G64PSPoint *a = &l->pt[g64ps_wrap(l, s)], *b = &l->pt[g64ps_wrap(l, s + 1)];
    float dx = b->x - a->x, dz = b->z - a->z, dy = b->y - a->y, len = g64pp_sqrt(dx * dx + dz * dz);
    return len > 1.0f && g64pp_abs(dy) <= len * G64PS_STRIP_RISE;
}

/* The line's boost strips: one on each of its longest straights, up to max (G64PS_STRIPS at most). A straight is a
   run of gentle segments that keep within a small turn of its first segment's way, G64PS_STRIP_RUN long or more.
   Its strip starts a quarter of the way along it. The longest straight comes first; between equal ones, the one
   that starts first. Two straights share no segment. */
static int32_t g64ps_strips(const G64PSLine *l, G64PSStrip *out, int32_t max) {
    int32_t n = g64ps_segments(l), s, k, count = 0;
    uint8_t used[G64PS_LINE_MAX];
    if (max > G64PS_STRIPS)
        max = G64PS_STRIPS;
    if (n < 2 || max <= 0)
        return 0;
    for (s = 0; s < n; s++)
        used[s] = 0;
    while (count < max) {
        int32_t best = -1, bestN = 0;
        float bestLen = 0.0f, lead, along;
        G64PSProgress at;
        G64PSStrip *st = &out[count];
        for (s = 0; s < n; s++) {
            const G64PSPoint *a = &l->pt[s], *b = &l->pt[g64ps_wrap(l, s + 1)];
            float ux = b->x - a->x, uz = b->z - a->z, ul = g64pp_sqrt(ux * ux + uz * uz), len = 0.0f;
            if (used[s] || !g64ps_flat(l, s))
                continue;
            ux /= ul, uz /= ul;
            for (k = 0; k < n && (l->loop || s + k < n); k++) {
                int32_t g = g64ps_wrap(l, s + k);
                const G64PSPoint *c = &l->pt[g], *d = &l->pt[g64ps_wrap(l, g + 1)];
                float vx = d->x - c->x, vz = d->z - c->z, vl = g64pp_sqrt(vx * vx + vz * vz);
                if (used[g] || !g64ps_flat(l, g) || 1.0f - (ux * vx + uz * vz) / vl > G64PS_STRIP_BEND)
                    break;
                len += vl;
            }
            if (len > bestLen)
                best = s, bestLen = len, bestN = k;
        }
        if (best < 0 || bestLen < G64PS_STRIP_RUN)
            break;
        for (k = 0; k < bestN; k++)
            used[g64ps_wrap(l, best + k)] = 1;
        lead = bestLen * 0.25f;
        along = bestLen * 0.4f;
        if (along > G64PS_STRIP_LONG)
            along = G64PS_STRIP_LONG;
        at.seg = best, at.along = 0.0f, at.side = 0.0f, at.dx = 1.0f, at.dz = 0.0f;
        g64ps_ahead_w(l, &at, lead, 0.0f, st->a, &st->w);
        g64ps_ahead(l, &at, lead + along, 0.0f, st->b);
        st->w *= 0.5f;
        if (st->w > G64PS_STRIP_HALF)
            st->w = G64PS_STRIP_HALF;
        count++;
    }
    return count;
}

/* 1 when the point (x, y, z) is over the strip. */
static int32_t g64ps_on_strip(const G64PSStrip *st, float x, float y, float z) {
    float dx = st->b[0] - st->a[0], dz = st->b[2] - st->a[2], len2 = dx * dx + dz * dz, t, side, len;
    if (len2 < 1.0f)
        return 0;
    t = ((x - st->a[0]) * dx + (z - st->a[2]) * dz) / len2;
    if (t < 0.0f || t > 1.0f)
        return 0;
    len = g64pp_sqrt(len2);
    side = ((x - st->a[0]) * -dz + (z - st->a[2]) * dx) / len;
    if (g64pp_abs(side) > st->w)
        return 0;
    return g64pp_abs(y - (st->a[1] + (st->b[1] - st->a[1]) * t)) <= G64PS_STRIP_HIGH;
}

/* A hazard on the line: its kind, its place (x, y, z), the line's way there (dx, dz, a unit vector), the line's half
   width, its own start in its cycle, and its place across the line (-1 to 1, to the right; 0 for a barrier). */
enum { G64PS_JET = 1, G64PS_BARRIER = 2 };

typedef struct {
    int32_t kind;
    float x, y, z, dx, dz, w;
    int32_t phase;
    float across;
} G64PSHazard;

/* The line's length in x and z. */
static float g64ps_length(const G64PSLine *l) {
    int32_t n = g64ps_segments(l), s;
    float len = 0.0f;
    for (s = 0; s < n; s++) {
        const G64PSPoint *a = &l->pt[s], *b = &l->pt[g64ps_wrap(l, s + 1)];
        float dx = b->x - a->x, dz = b->z - a->z;
        len += g64pp_sqrt(dx * dx + dz * dz);
    }
    return len;
}

/* The squared distance in x and z from a point to a strip's middle line. */
static float g64ps_strip_dist2(const G64PSStrip *st, float x, float z) {
    float dx = st->b[0] - st->a[0], dz = st->b[2] - st->a[2], len2 = dx * dx + dz * dz, t = 0.0f, px, pz;
    if (len2 > 0.0001f)
        t = g64pp_clamp(((x - st->a[0]) * dx + (z - st->a[2]) * dz) / len2, 0.0f, 1.0f);
    px = st->a[0] + dx * t - x, pz = st->a[2] + dz * t - z;
    return px * px + pz * pz;
}

/* The line's hazards: one for each G64PS_HAZARD_EVERY units of line, up to max (G64PS_HAZARDS at most), spread
   evenly over its middle 70%. A hazard near a boost strip moves on along the line. They take turns: a jet, then a
   barrier. A barrier needs room: where the line is narrow, a jet takes its place. Jets sit to one side of the line,
   the sides taking turns too. */
static int32_t g64ps_hazards(const G64PSLine *l, const G64PSStrip *strips, int32_t nStrips, G64PSHazard *out,
                             int32_t max) {
    float len = g64ps_length(l);
    int32_t want = (int32_t)(len / G64PS_HAZARD_EVERY), k, t, s, count = 0;
    G64PSProgress at;
    if (max > G64PS_HAZARDS)
        max = G64PS_HAZARDS;
    if (want > max)
        want = max;
    if (l->count < 2 || want <= 0)
        return 0;
    at.seg = 0, at.along = 0.0f, at.side = 0.0f, at.dx = 1.0f, at.dz = 0.0f;
    for (k = 0; k < want; k++) {
        float d = len * (0.15f + 0.7f * ((float)k + 0.5f) / (float)want), p[3], q[3], w, dx, dz, dl;
        G64PSHazard *h = &out[count];
        int32_t clear = 0;
        for (t = 0; t < 3; t++) {
            g64ps_ahead_w(l, &at, d, 0.0f, p, &w);
            clear = 1;
            for (s = 0; s < nStrips; s++)
                if (g64ps_strip_dist2(&strips[s], p[0], p[2]) < G64PS_HAZARD_CLEAR * G64PS_HAZARD_CLEAR)
                    clear = 0;
            if (clear)
                break;
            d += G64PS_HAZARD_CLEAR;
        }
        if (!clear || d >= len)
            continue;
        /* The line's way at the hazard: from a little before it to a little after. */
        g64ps_ahead(l, &at, d - 20.0f, 0.0f, q);
        g64ps_ahead(l, &at, d + 20.0f, 0.0f, p);
        dx = p[0] - q[0], dz = p[2] - q[2];
        dl = g64pp_sqrt(dx * dx + dz * dz);
        g64ps_ahead_w(l, &at, d, 0.0f, p, &w);
        if (dl < 1.0f)
            continue;
        h->kind = count % 2 && w >= G64PS_BAR_ROOM ? G64PS_BARRIER : G64PS_JET;
        h->dx = dx / dl, h->dz = dz / dl, h->w = w;
        h->x = p[0], h->y = p[1], h->z = p[2];
        if (h->kind == G64PS_JET) {
            /* The right of the way (dx, dz) is (-dz, dx). */
            float side = (count / 2) % 2 ? 0.5f : -0.5f;
            h->x += -h->dz * w * side, h->z += h->dx * w * side;
            h->across = side;
        } else {
            h->across = 0.0f;
        }
        h->phase = count * 23;
        count++;
    }
    return count;
}

/* 1 while a jet burns at frame f; 2 while it sputters before. */
static int32_t g64ps_jet_state(const G64PSHazard *h, int32_t f) {
    int32_t c = (f + h->phase) % G64PS_JET_CYCLE;
    if (c < 0)
        c += G64PS_JET_CYCLE;
    if (c < G64PS_JET_ON)
        return 1;
    return c >= G64PS_JET_CYCLE - G64PS_JET_WARN ? 2 : 0;
}

/* 1 when a point is in a burning jet's flame at frame f. The jet's y is the ground. */
static int32_t g64ps_in_jet(const G64PSHazard *h, int32_t f, float x, float y, float z) {
    float dx = x - h->x, dz = z - h->z;
    if (h->kind != G64PS_JET || g64ps_jet_state(h, f) != 1)
        return 0;
    return dx * dx + dz * dz <= G64PS_JET_RADIUS * G64PS_JET_RADIUS && y >= h->y - 20.0f &&
           y <= h->y + G64PS_JET_HIGH;
}

/* A barrier's middle across the line at frame f, from -1 (its left edge) to 1 (its right), times the room it has:
   it slides from one side to the other and back, at an even speed. */
static float g64ps_bar_at(const G64PSHazard *h, int32_t f) {
    int32_t c = (f + h->phase) % G64PS_BAR_CYCLE, half = G64PS_BAR_CYCLE / 2;
    float u;
    if (c < 0)
        c += G64PS_BAR_CYCLE;
    u = c < half ? (float)c / (float)half : (float)(G64PS_BAR_CYCLE - c) / (float)half;
    return (u * 2.0f - 1.0f) * h->w * (1.0f - G64PS_BAR_SHARE);
}

/* A pod of radius r at (x, y, z) against a barrier at frame f. 0 when it doesn't touch. Else 1, with the way out
   (nx, nz, a unit vector) and how far the pod is in. */
static int32_t g64ps_bar_hit(const G64PSHazard *h, int32_t f, float x, float y, float z, float r, float *nx, float *nz,
                             float *depth) {
    float rx = -h->dz, rz = h->dx, cx, cz, u, v, du, dv, half = h->w * G64PS_BAR_SHARE;
    if (h->kind != G64PS_BARRIER || y < h->y - 20.0f || y > h->y + G64PS_BAR_HIGH + 20.0f)
        return 0;
    v = g64ps_bar_at(h, f);
    cx = h->x + rx * v, cz = h->z + rz * v;
    u = (x - cx) * h->dx + (z - cz) * h->dz;
    v = (x - cx) * rx + (z - cz) * rz;
    du = G64PS_BAR_THICK + r - g64pp_abs(u);
    dv = half + r - g64pp_abs(v);
    if (du <= 0.0f || dv <= 0.0f)
        return 0;
    if (du < dv) {
        float sg = u < 0.0f ? -1.0f : 1.0f;
        *nx = h->dx * sg, *nz = h->dz * sg, *depth = du;
    } else {
        float sg = v < 0.0f ? -1.0f : 1.0f;
        *nx = rx * sg, *nz = rz * sg, *depth = dv;
    }
    return 1;
}

/* A bot's place across the line (-1 to 1, to the right) for the hazards ahead: away from a jet, and to the side a
   barrier won't be on when the bot gets there. A pod at (x, z) with forward speed v, at frame f. Returns keep when no
   hazard is near ahead. */
static float g64ps_hazard_lane(const G64PSHazard *hz, int32_t count, int32_t f, float x, float z, float v, float keep) {
    int32_t k;
    for (k = 0; k < count; k++) {
        const G64PSHazard *h = &hz[k];
        float d = (h->x - x) * h->dx + (h->z - z) * h->dz, share;
        if (d <= -20.0f || d > 400.0f)
            continue;
        if (h->kind == G64PS_JET)
            return h->across > 0.0f ? -0.6f : 0.6f;
        share = g64ps_bar_at(h, f + (int32_t)(d / (v > 5.0f ? v : 5.0f))) / (h->w > 1.0f ? h->w : 1.0f);
        return share > 0.0f ? -0.75f : 0.75f;
    }
    return keep;
}

#endif
