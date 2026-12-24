/* g64coopdx: Glod's pod physics (g64pod.c), as pure functions on plain numbers. They use only + - * / and square
   roots, which every machine computes to the same bits. The game includes this file in g64pod.c, and
   tests/net/podphys_test.c tests it without the game. The game compiles it as C++ too.

   Units are the game's world units. Times are logic frames (20 a second). A frame runs G64PP_SUBSTEPS substeps.
   A pod faces along a unit vector in x and z (fx, fz): no angle and no sine runs here. A turn moves the vector by a
   small step at a right angle to it and makes it a unit vector again.

   The world is two callbacks: the ground's height under a point, and a sweep that finds the first wall on a path.
   The game gives the level's collision. The tests give planes and boxes.

   Every number here is Glod's own start value (docs/podrace/plan.md, section 2). */
#ifndef G64PODPHYS_H
#define G64PODPHYS_H

#include <stdint.h>

#define G64PP_SUBSTEPS 4
#define G64PP_STATS 7
#define G64PP_STAT_MAX 200

/* The stats, in this order everywhere: the save, the picks, the bars. */
enum { G64PP_TOP, G64PP_ACCEL, G64PP_TURN, G64PP_TRACTION, G64PP_BRAKE, G64PP_COOL, G64PP_REPAIR };

/* The physics' constants. */
#define G64PP_TOP_LOW 41.0f      /* top speed at stat 0 and at stat 200, units a frame */
#define G64PP_TOP_HIGH 47.0f
#define G64PP_HOVER 10.0f        /* the pod's height over the ground */
#define G64PP_STEP 36.0f         /* a rise up to this is a slope or a step; more is a wall */
#define G64PP_GRAVITY 2.2f       /* units a frame, each frame */
#define G64PP_NOSE_UP_FALL 0.7f  /* gravity's share with the nose up in the air */
#define G64PP_KICK_SLOPE 0.55f  /* a rise steeper than this over the way moved throws the pod up */
#define G64PP_STEP_SLOPE 1.0f   /* a rise steeper than this over the way moved is a step */
#define G64PP_CLIMB_MAX 0.6f     /* the ground's rise throws a pod up at most this share of its speed */
#define G64PP_LAND_SAFE 18.0f    /* a landing faster than this hurts */
#define G64PP_LAND_HURT 1.0f     /* wear for each unit of landing speed past G64PP_LAND_SAFE */
#define G64PP_RADIUS 14.0f       /* the pod's half width */
#define G64PP_RADIUS_ROLLED 6.0f /* rolled onto a side */
#define G64PP_HEIGHT 12.0f       /* the pod's half height, for the pushes between pods */
#define G64PP_DRAG 0.99f         /* forward speed kept each frame without throttle */
#define G64PP_OVER 0.95f         /* the part over top speed kept each frame */
#define G64PP_MAX_TURN 0.12f     /* the highest turn rate, in radians a frame */
#define G64PP_AIR_TURN 0.6f      /* the turn rate's share in the air */
#define G64PP_NOSE_DOWN_TOP 1.04f
#define G64PP_NOSE_DOWN_TURN 0.75f
#define G64PP_NOSE_UP_TOP 0.94f
#define G64PP_NOSE_UP_TURN 1.2f
#define G64PP_ROLL_TURN 1.15f
#define G64PP_ROLL_LIFT 1.1f
#define G64PP_SNAP_FRAMES 6
#define G64PP_WALL_BOUNCE 0.3f
#define G64PP_WALL_SAFE 6.0f /* speed into a wall that does no harm */
#define G64PP_WALL_RUB 0.997f /* the speed kept in each touch: a pod that leans on a wall is slower than one on the road */
#define G64PP_WALL_TURN 0.08f /* the share of the nose's way into the wall that each touch takes away */
#define G64PP_WALL_HURT 0.8f /* wear for each unit past it */
#define G64PP_HARD_HIT 14.0f /* a hit this hard ends a boost */
#define G64PP_POD_HURT 0.5f  /* wear for each unit of closing speed between two pods, past G64PP_WALL_SAFE */
#define G64PP_WATER 0.8f     /* top speed's share over water */
/* The slipstream: the calm air behind another pod. */
#define G64PP_DRAFT_TOP 0.06f    /* top speed's gain in the middle of it */
#define G64PP_DRAFT_NEAR 40.0f   /* it reaches from this far behind a pod */
#define G64PP_DRAFT_FAR 500.0f   /* to this far, fainter with the distance */
#define G64PP_DRAFT_SIDE 45.0f   /* and this far to each side of that pod's path */
#define G64PP_DRAFT_SPEED 0.6f   /* both pods go at least this share of the top speed */
/* Boost. */
#define G64PP_BOOST_READY 0.6f /* the share of top speed from which the meter charges */
#define G64PP_BOOST_CHARGE 12   /* frames of nose down that fill the meter */
#define G64PP_BOOST_WINDOW 8    /* frames to press the throttle again */
#define G64PP_BOOST_START 1.25f
#define G64PP_BOOST_GROW 0.15f
#define G64PP_BOOST_GROW_FRAMES 60
#define G64PP_BOOST_HEAT 1.4f
/* Boost strips on the track. */
#define G64PP_STRIP_TOP 1.35f /* a strip pushes the pod up to this share of top speed */
#define G64PP_STRIP_PUSH 4.0f /* units a frame each frame, at most */
#define G64PP_STRIP_MIN 0.25f /* a pod slower than this share of top speed is not pushed */
#define G64PP_JET_HEAT 6.0f   /* heat for each frame in a fire jet's flame, on each engine */
/* Heat, fire and wear. */
#define G64PP_HEAT_WARN 85.0f
#define G64PP_HEAT_MAX 100.0f
#define G64PP_FIRE_WEAR 1.2f
#define G64PP_WEAR_MAX 100.0f
#define G64PP_FIRE_OUT 10 /* frames of repair that put a fire out */
#define G64PP_REPAIR_TURN 0.9f

/* What a pod's stats make of the physics. */
typedef struct {
    float top;      /* top speed, units a frame */
    float accel;    /* thrust at rest, units a frame each frame */
    float turnGain; /* the share of the gap to the target turn rate closed each frame */
    float keep;     /* the share of sideways speed kept each substep */
    float brake;    /* speed taken by the air brake each frame */
    float cool;     /* heat lost each frame */
    float repair;   /* wear taken off each frame of repair */
    float repairCap; /* top speed's share while repairing */
} G64PPParams;

/* One frame's controls, as the race gives them. The stick is -80..80 on each axis, as the game reads it. */
typedef struct {
    int32_t stickX, stickY;
    int32_t throttle, brake, slide, repair, rollLeft, rollRight;
} G64PPInput;

/* A pod's physics state: 4-byte words only. */
typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float fx, fz;    /* the way the pod faces: a unit vector */
    float yawRate;   /* radians a frame */
    float pitch;     /* -1 nose up .. 1 nose down */
    float roll;      /* -1 on its left side .. 1 on its right side */
    float floorY;    /* the ground's height under the pod at the last substep, or G64PP_NO_GROUND */
    int32_t air;     /* frames in the air */
    float heat[2];   /* the left and right engines */
    float wear[2];
    int32_t fire[2]; /* frames each engine has burned; 0 when it doesn't burn */
    float boostCharge; /* 0..1 */
    int32_t boostTime; /* frames of this boost; 0 while not boosting */
    int32_t boosting;
    int32_t throttleWas; /* the throttle last frame */
    int32_t released;    /* frames since the throttle was let go with a full meter, or -1 */
    int32_t snap;        /* frames of extra grip left after a slide */
    int32_t slideWas;
    int32_t repairTime;  /* frames the repair has been held */
    int32_t water;       /* 1 over water at the last substep */
    float hit;           /* the hardest hit this frame, units a frame into the wall or the other pod */
    float landed;        /* the landing speed this frame, or 0 */
    float draft;         /* the slipstream, 0 to 1: it builds up and fades in about a second */
} G64PPBody;

#define G64PP_NO_GROUND (-1.0e9f)

/* The world. ground gives the highest floor at (x, z) that is not over top, or G64PP_NO_GROUND; *water is 1 when
   that floor is a water's surface. sweep gives 1 when the path from a to b meets a wall: hit is the point and
   (nx, nz) the wall's normal in x and z, a unit vector toward the side the path came from. stick is the steepest
   fall of the floor that a pod on the ground follows without leaving it, as a drop for each unit along; 0 for none. */
typedef struct {
    float (*ground)(void *ctx, float x, float z, float top, int32_t *water);
    int32_t (*sweep)(void *ctx, const float a[3], const float b[3], float hit[3], float *nx, float *nz);
    void *ctx;
    float stick;
} G64PPWorld;

static float g64pp_sqrt(float v) {
    return v > 0.0f ? __builtin_sqrtf(v) : 0.0f;
}

static float g64pp_clamp(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static float g64pp_abs(float v) {
    return v < 0.0f ? -v : v;
}

/* A straight line from lo at stat 0 to hi at stat 200. */
static float g64pp_lerp_stat(int32_t stat, float lo, float hi) {
    float s = (float)(stat < 0 ? 0 : stat > G64PP_STAT_MAX ? G64PP_STAT_MAX : stat);
    return lo + (hi - lo) * s / (float)G64PP_STAT_MAX;
}

/* The physics of seven stats. Acceleration is given as the seconds to 90% of top speed. Thrust a(1 - (v/top)^2)
   reaches 0.9 top in about 1.47 top / a frames: a = 1.47 top / frames. */
static G64PPParams g64pp_params(const int32_t stats[G64PP_STATS]) {
    G64PPParams p;
    float seconds;
    p.top = g64pp_lerp_stat(stats[G64PP_TOP], G64PP_TOP_LOW, G64PP_TOP_HIGH);
    seconds = g64pp_lerp_stat(stats[G64PP_ACCEL], 7.0f, 2.5f);
    p.accel = 1.47f * p.top / (seconds * 20.0f);
    p.turnGain = g64pp_lerp_stat(stats[G64PP_TURN], 0.15f, 0.6f);
    p.keep = g64pp_lerp_stat(stats[G64PP_TRACTION], 0.92f, 0.70f);
    p.brake = g64pp_lerp_stat(stats[G64PP_BRAKE], 0.8f, 4.0f);
    p.cool = g64pp_lerp_stat(stats[G64PP_COOL], 0.4f, 1.6f);
    p.repair = g64pp_lerp_stat(stats[G64PP_REPAIR], 0.3f, 1.5f);
    p.repairCap = g64pp_lerp_stat(stats[G64PP_REPAIR], 0.55f, 0.75f);
    return p;
}

/* A pod at rest at (x, y, z), facing (fx, fz). */
static void g64pp_place(G64PPBody *b, float x, float y, float z, float fx, float fz) {
    float len = g64pp_sqrt(fx * fx + fz * fz);
    int32_t k;
    char *raw = (char *)b;
    for (k = 0; k < (int32_t)sizeof *b; k++)
        raw[k] = 0;
    b->x = x, b->y = y, b->z = z;
    b->fx = len > 0.0f ? fx / len : 0.0f;
    b->fz = len > 0.0f ? fz / len : 1.0f;
    b->floorY = G64PP_NO_GROUND;
    b->released = -1;
}

/* Turns the facing by a radians: a step at a right angle, then a unit vector again. Steps above 0.1 are split. */
static void g64pp_turn(float *fx, float *fz, float a) {
    int32_t n = 1, k;
    float len;
    while (g64pp_abs(a) / (float)n > 0.1f && n < 16)
        n++;
    a /= (float)n;
    for (k = 0; k < n; k++) {
        float x = *fx - a * *fz, z = *fz + a * *fx;
        len = g64pp_sqrt(x * x + z * z);
        if (len > 0.0f)
            *fx = x / len, *fz = z / len;
    }
}

/* The forward speed: velocity along the facing, flat. */
static float g64pp_forward(const G64PPBody *b) {
    return b->vx * b->fx + b->vz * b->fz;
}

static float g64pp_flat_speed(const G64PPBody *b) {
    return g64pp_sqrt(b->vx * b->vx + b->vz * b->vz);
}

/* An engine's share of thrust: less with wear, half while it burns. */
static float g64pp_engine(const G64PPBody *b, int32_t e) {
    float s = 1.0f - b->wear[e] / (2.0f * G64PP_WEAR_MAX);
    return b->fire[e] ? s * 0.5f : s;
}

static float g64pp_radius(const G64PPBody *b) {
    float r = g64pp_abs(b->roll);
    return G64PP_RADIUS + (G64PP_RADIUS_ROLLED - G64PP_RADIUS) * r;
}

/* The top speed now: the stat's, with the nose, the boost, the engines, the repair and water. */
static float g64pp_top(const G64PPParams *p, const G64PPBody *b) {
    float t = p->top, e = (g64pp_engine(b, 0) + g64pp_engine(b, 1)) * 0.5f;
    if (b->pitch > 0.0f)
        t *= 1.0f + (G64PP_NOSE_DOWN_TOP - 1.0f) * b->pitch;
    else
        t *= 1.0f + (1.0f - G64PP_NOSE_UP_TOP) * b->pitch;
    if (b->boosting) {
        float g = (float)b->boostTime / (float)G64PP_BOOST_GROW_FRAMES;
        t *= G64PP_BOOST_START + G64PP_BOOST_GROW * (g > 1.0f ? 1.0f : g);
    }
    t *= 1.0f + G64PP_DRAFT_TOP * b->draft;
    t *= e;
    if (b->repairTime > 0 && !b->boosting)
        t *= p->repairCap;
    if (b->water)
        t *= G64PP_WATER;
    return t;
}

/* 1 while the boost meter keeps its charge. It charges only on the ground; a jump keeps it. */
static int32_t g64pp_boost_ready(const G64PPParams *p, const G64PPBody *b) {
    return !b->boosting && b->repairTime == 0 && !b->fire[0] && !b->fire[1] &&
           g64pp_forward(b) > G64PP_BOOST_READY * p->top;
}

/* The frame's controls: pitch, roll, the turn rate, the boost, heat, fire and repair. The move comes after, in
   substeps (g64pp_substep). */
static void g64pp_controls(const G64PPParams *p, G64PPBody *b, const G64PPInput *in) {
    float sx = g64pp_clamp((float)in->stickX / 80.0f, -1.0f, 1.0f);
    float sy = g64pp_clamp((float)in->stickY / 80.0f, -1.0f, 1.0f);
    float roll = (float)((in->rollRight != 0) - (in->rollLeft != 0));
    float turn, target, pull;
    int32_t e, burning;
    /* The stick forward (y up) is nose down. */
    b->pitch += (sy - b->pitch) * 0.3f;
    b->roll += (roll - b->roll) * 0.2f;
    /* Repair: held, not while boosting. */
    if (in->repair && !b->boosting)
        b->repairTime++;
    else
        b->repairTime = 0;
    /* The turn rate moves toward the stick's target. */
    turn = G64PP_MAX_TURN;
    if (b->pitch > 0.0f)
        turn *= 1.0f + (G64PP_NOSE_DOWN_TURN - 1.0f) * b->pitch;
    else
        turn *= 1.0f - (G64PP_NOSE_UP_TURN - 1.0f) * b->pitch;
    turn *= 1.0f + (G64PP_ROLL_TURN - 1.0f) * g64pp_abs(b->roll);
    if (b->repairTime > 0)
        turn *= G64PP_REPAIR_TURN;
    if (b->air > 0)
        turn *= G64PP_AIR_TURN;
    /* The stick to the right turns the pod to its right: from (fx, fz) toward (-fz, fx) is a positive step. */
    target = sx * turn;
    b->yawRate += (target - b->yawRate) * p->turnGain;
    /* Uneven engines pull toward the stronger side. */
    pull = (g64pp_engine(b, 1) - g64pp_engine(b, 0)) * 0.02f;
    if (g64pp_forward(b) > 1.0f)
        b->yawRate += pull * 0.1f;
    /* The slide and its snap. */
    if (b->slideWas && !in->slide)
        b->snap = G64PP_SNAP_FRAMES;
    else if (b->snap > 0)
        b->snap--;
    if (in->slide)
        b->snap = 0;
    b->slideWas = in->slide != 0;
    /* The boost meter charges with the nose down. */
    if (g64pp_boost_ready(p, b)) {
        if (b->pitch > 0.5f && b->air == 0)
            b->boostCharge += 1.0f / (float)G64PP_BOOST_CHARGE;
        if (b->boostCharge > 1.0f)
            b->boostCharge = 1.0f;
    } else if (!b->boosting) {
        b->boostCharge = 0.0f;
    }
    /* With a full meter, let go of the throttle and press it again within the window: the boost starts. */
    if (b->boostCharge >= 1.0f && b->throttleWas && !in->throttle)
        b->released = 0;
    else if (b->released >= 0 && !in->throttle)
        b->released++;
    if (b->released > G64PP_BOOST_WINDOW)
        b->released = -1;
    if (b->released >= 0 && in->throttle && !b->throttleWas && b->boostCharge >= 1.0f) {
        b->boosting = 1;
        b->boostTime = 0;
        b->boostCharge = 0.0f;
        b->released = -1;
    }
    burning = b->fire[0] || b->fire[1];
    if (b->boosting && (!in->throttle || in->brake || burning))
        b->boosting = 0, b->boostTime = 0;
    if (b->boosting)
        b->boostTime++;
    b->throttleWas = in->throttle != 0;
    /* Heat. */
    for (e = 0; e < 2; e++) {
        if (b->boosting)
            b->heat[e] += G64PP_BOOST_HEAT;
        else
            b->heat[e] -= p->cool;
        b->heat[e] = g64pp_clamp(b->heat[e], 0.0f, G64PP_HEAT_MAX);
        if (b->heat[e] >= G64PP_HEAT_MAX && !b->fire[e])
            b->fire[e] = 1;
        if (b->fire[e]) {
            b->fire[e]++;
            b->wear[e] += G64PP_FIRE_WEAR;
        }
        /* Repair: less wear, and a fire goes out. */
        if (b->repairTime > 0) {
            b->wear[e] -= p->repair;
            if (b->repairTime >= G64PP_FIRE_OUT && b->fire[e]) {
                b->fire[e] = 0;
                b->heat[e] = G64PP_HEAT_WARN - 10.0f;
            }
        }
        b->wear[e] = g64pp_clamp(b->wear[e], 0.0f, G64PP_WEAR_MAX);
    }
}

/* Thrust, drag and the brake along the facing, once a frame before the substeps. */
static void g64pp_thrust(const G64PPParams *p, G64PPBody *b, const G64PPInput *in) {
    float v = g64pp_forward(b), top = g64pp_top(p, b), dv = 0.0f;
    if (b->air > 0)
        return;
    if (in->throttle || b->boosting) {
        if (v < top) {
            float r = v > 0.0f ? v / top : 0.0f;
            float a = b->boosting ? p->accel * 2.0f : p->accel;
            dv = a * (1.0f - r * r);
            if (v + dv > top)
                dv = top - v;
        }
    } else {
        dv = v * (G64PP_DRAG - 1.0f);
    }
    /* Over top speed (after a boost, or with the nose up): the extra fades. */
    if (v > top) {
        float over = (v - top) * (G64PP_OVER - 1.0f);
        if (over < dv)
            dv = over;
    }
    if (in->brake && v > 0.0f)
        dv -= v < p->brake ? v : p->brake;
    b->vx += b->fx * dv;
    b->vz += b->fz * dv;
}

/* Grip: the sideways speed shrinks to keep (less in a slide, more in a snap). The speed that goes turns toward the
   facing, so a turn keeps most of the pod's speed. Grip never adds speed: without that limit a pod that leans on a
   wall speeds up in each substep, because the wall turns its speed sideways again. */
static void g64pp_grip(const G64PPParams *p, G64PPBody *b, int32_t slide) {
    float v = g64pp_forward(b), sideX, sideZ, keep = p->keep, lost, side, was = g64pp_flat_speed(b), now;
    if (b->air > 0)
        return;
    if (slide)
        keep = 1.0f - (1.0f - keep) * 0.5f;
    else if (b->snap > 0)
        keep = 1.0f - (1.0f - keep) * 2.0f;
    keep = g64pp_clamp(keep, 0.0f, 1.0f);
    sideX = b->vx - b->fx * v;
    sideZ = b->vz - b->fz * v;
    side = g64pp_sqrt(sideX * sideX + sideZ * sideZ);
    lost = side * (1.0f - keep);
    b->vx = b->fx * v + sideX * keep;
    b->vz = b->fz * v + sideZ * keep;
    /* Most of the lost sideways speed goes forward, when the pod moves forward. */
    if (v > 0.0f) {
        b->vx += b->fx * lost * 0.8f;
        b->vz += b->fz * lost * 0.8f;
    }
    now = g64pp_flat_speed(b);
    if (now > was) {
        b->vx *= was / now;
        b->vz *= was / now;
    }
}

/* Takes wear on the side of a hit. side < 0 is the left engine, > 0 the right, 0 both. */
static void g64pp_hurt(G64PPBody *b, float wear, float side) {
    if (wear <= 0.0f)
        return;
    if (side < -0.3f)
        b->wear[0] += wear;
    else if (side > 0.3f)
        b->wear[1] += wear;
    else
        b->wear[0] += wear * 0.5f, b->wear[1] += wear * 0.5f;
    b->wear[0] = g64pp_clamp(b->wear[0], 0.0f, G64PP_WEAR_MAX);
    b->wear[1] = g64pp_clamp(b->wear[1], 0.0f, G64PP_WEAR_MAX);
}

/* A hit on a wall with normal (nx, nz): the speed into it bounces back in part, and hurts. A frame's substeps may each
   touch the wall: the engines take the wear of the hardest touch, once. The wall turns the nose along itself: a pod that
   comes in at an angle slides on and doesn't stick with its nose in the wall. */
static void g64pp_wall(G64PPBody *b, float nx, float nz) {
    float into = b->vx * nx + b->vz * nz, side, felt, nose = b->fx * nx + b->fz * nz, len;
    if (into >= 0.0f)
        return;
    felt = b->hit > G64PP_WALL_SAFE ? b->hit : G64PP_WALL_SAFE;
    b->vx -= (1.0f + G64PP_WALL_BOUNCE) * into * nx;
    b->vz -= (1.0f + G64PP_WALL_BOUNCE) * into * nz;
    b->vx *= G64PP_WALL_RUB;
    b->vz *= G64PP_WALL_RUB;
    if (-into > b->hit)
        b->hit = -into;
    /* The wall's side of the pod: the normal points away from the wall, so the wall is on the side of -n. Right of
       the facing is (-fz, fx). */
    side = -(nx * -b->fz + nz * b->fx);
    g64pp_hurt(b, (-into - felt) * G64PP_WALL_HURT, side);
    if (-into > G64PP_HARD_HIT)
        b->boosting = 0, b->boostTime = 0;
    if (nose < 0.0f) {
        b->fx -= nx * nose * G64PP_WALL_TURN;
        b->fz -= nz * nose * G64PP_WALL_TURN;
        len = g64pp_sqrt(b->fx * b->fx + b->fz * b->fz);
        if (len > 0.0f)
            b->fx /= len, b->fz /= len;
    }
}

/* One substep's move: turn, grip, the path in x and z with walls, then the height over the ground. */
static void g64pp_substep(const G64PPParams *p, G64PPBody *b, const G64PPInput *in, const G64PPWorld *w) {
    const float part = 1.0f / (float)G64PP_SUBSTEPS;
    float a[3], to[3], hit[3], nx, nz, r = g64pp_radius(b), floorY, lift, top, moved;
    int32_t water = 0, k;
    g64pp_turn(&b->fx, &b->fz, b->yawRate * part);
    g64pp_grip(p, b, in->slide);
    /* The path, swept a radius farther. A wall stops the pod a radius before it. The sweep runs a step's height over
       the ground: a lower step is no wall, and the ground's probe below lifts the pod onto it. */
    a[0] = b->x, a[1] = b->y - G64PP_HOVER + G64PP_STEP + 1.0f, a[2] = b->z;
    to[0] = b->x + b->vx * part, to[1] = a[1], to[2] = b->z + b->vz * part;
    {
        float dx = to[0] - a[0], dz = to[2] - a[2], len = g64pp_sqrt(dx * dx + dz * dz);
        if (len > 0.001f) {
            float far[3];
            far[0] = to[0] + dx / len * r, far[1] = to[1], far[2] = to[2] + dz / len * r;
            if (w->sweep(w->ctx, a, far, hit, &nx, &nz)) {
                float hx = hit[0] - a[0], hz = hit[2] - a[2], d = g64pp_sqrt(hx * hx + hz * hz) - r;
                if (d < 0.0f)
                    d = 0.0f;
                if (d > len)
                    d = len;
                to[0] = a[0] + dx / len * d, to[2] = a[2] + dz / len * d;
                g64pp_wall(b, nx, nz);
            }
        }
    }
    /* Walls beside the pod push it out. */
    for (k = -1; k <= 1; k += 2) {
        float side[3], from[3];
        from[0] = to[0], from[1] = to[1], from[2] = to[2];
        side[0] = to[0] + (float)k * -b->fz * r, side[1] = to[1], side[2] = to[2] + (float)k * b->fx * r;
        if (w->sweep(w->ctx, from, side, hit, &nx, &nz)) {
            float hx = hit[0] - from[0], hz = hit[2] - from[2], d = g64pp_sqrt(hx * hx + hz * hz);
            to[0] += nx * (r - d), to[2] += nz * (r - d);
            g64pp_wall(b, nx, nz);
        }
    }
    /* A rise of more than a step under the new place is a wall: the pod stays where it was. */
    floorY = w->ground(w->ctx, to[0], to[2], b->y - G64PP_HOVER + G64PP_STEP, &water);
    {
        float mx = to[0] - b->x, mz = to[2] - b->z;
        moved = g64pp_sqrt(mx * mx + mz * mz);
    }
    b->x = to[0], b->z = to[2];
    /* The height: gravity, then the ground. The ground's rise throws the pod up. */
    top = g64pp_top(p, b);
    (void)top;
    b->vy -= G64PP_GRAVITY * part * (b->air > 0 && b->pitch < 0.0f ? G64PP_NOSE_UP_FALL : 1.0f);
    b->y += b->vy * part;
    /* A floor that falls away gently under a pod on the ground: the pod follows it down. */
    if (w->stick > 0.0f && b->air == 0 && b->vy <= 0.0f && b->floorY > G64PP_NO_GROUND && floorY > G64PP_NO_GROUND &&
        floorY < b->floorY && b->floorY - floorY <= moved * w->stick && b->y > floorY + G64PP_HOVER)
        b->y = floorY + G64PP_HOVER;
    if (floorY > G64PP_NO_GROUND && b->y <= floorY + G64PP_HOVER) {
        float speed = g64pp_flat_speed(b);
        if (b->air > 0 && -b->vy > G64PP_LAND_SAFE) {
            b->landed = -b->vy;
            g64pp_hurt(b, (-b->vy - G64PP_LAND_SAFE) * G64PP_LAND_HURT, 0.0f);
        }
        /* A steep slope, a kicker, throws the pod up. A gentle slope only carries it: it doesn't fly off the top. A
           step, steeper than G64PP_STEP_SLOPE, only lifts it onto the step. */
        lift = 0.0f;
        if (b->floorY > G64PP_NO_GROUND && floorY - b->floorY > moved * G64PP_KICK_SLOPE &&
            floorY - b->floorY <= moved * G64PP_STEP_SLOPE)
            lift = (floorY - b->floorY) / part;
        lift *= 1.0f + (G64PP_ROLL_LIFT - 1.0f) * g64pp_abs(b->roll);
        if (lift > speed * G64PP_CLIMB_MAX)
            lift = speed * G64PP_CLIMB_MAX;
        b->y = floorY + G64PP_HOVER;
        b->vy = lift;
        b->air = 0;
    }
    b->floorY = floorY;
    b->water = water;
}

/* One frame of a pod: the controls, the thrust, then the substeps. air counts frames off the ground. */
static void g64pp_frame(const G64PPParams *p, G64PPBody *b, const G64PPInput *in, const G64PPWorld *w) {
    int32_t k, grounded = 0;
    b->hit = 0.0f;
    b->landed = 0.0f;
    g64pp_controls(p, b, in);
    g64pp_thrust(p, b, in);
    for (k = 0; k < G64PP_SUBSTEPS; k++) {
        g64pp_substep(p, b, in, w);
        if (b->air == 0 && b->floorY > G64PP_NO_GROUND && b->y <= b->floorY + G64PP_HOVER + 0.01f)
            grounded = 1;
    }
    if (grounded && b->y <= b->floorY + G64PP_HOVER + 0.01f)
        b->air = 0;
    else
        b->air++;
}

/* Two pods that touch push apart. Each takes wear from the closing speed. Returns 1 when they touched. */
static int32_t g64pp_pair(G64PPBody *a, G64PPBody *b) {
    float dx = b->x - a->x, dz = b->z - a->z, dy = b->y - a->y;
    float ra = g64pp_radius(a), rb = g64pp_radius(b), d, nx, nz, over, close, side;
    if (dy > 2.0f * G64PP_HEIGHT || dy < -2.0f * G64PP_HEIGHT)
        return 0;
    d = g64pp_sqrt(dx * dx + dz * dz);
    if (d >= ra + rb)
        return 0;
    if (d < 0.001f)
        nx = 1.0f, nz = 0.0f;
    else
        nx = dx / d, nz = dz / d;
    over = (ra + rb - d) * 0.5f;
    a->x -= nx * over, a->z -= nz * over;
    b->x += nx * over, b->z += nz * over;
    close = (a->vx - b->vx) * nx + (a->vz - b->vz) * nz;
    if (close > 0.0f) {
        /* Equal pods: the closing speed is swapped along the line between them. */
        a->vx -= nx * close, a->vz -= nz * close;
        b->vx += nx * close, b->vz += nz * close;
        if (close > a->hit)
            a->hit = close;
        if (close > b->hit)
            b->hit = close;
        side = nx * -a->fz + nz * a->fx;
        g64pp_hurt(a, (close - G64PP_WALL_SAFE) * G64PP_POD_HURT, side);
        side = -(nx * -b->fz + nz * b->fx);
        g64pp_hurt(b, (close - G64PP_WALL_SAFE) * G64PP_POD_HURT, side);
    }
    return 1;
}

/* The slipstream at pod b from a pod at (x, z) with velocity (vx, vz): 0 to 1. */
static float g64pp_draft_from(const G64PPParams *p, const G64PPBody *b, float x, float z, float vx, float vz) {
    float dx = x - b->x, dz = z - b->z, fwd = dx * b->fx + dz * b->fz, side = dx * -b->fz + dz * b->fx;
    if (fwd < G64PP_DRAFT_NEAR || fwd > G64PP_DRAFT_FAR || side > G64PP_DRAFT_SIDE || side < -G64PP_DRAFT_SIDE ||
        g64pp_forward(b) < G64PP_DRAFT_SPEED * p->top || vx * b->fx + vz * b->fz < G64PP_DRAFT_SPEED * p->top)
        return 0.0f;
    return 1.0f - (fwd - G64PP_DRAFT_NEAR) / (G64PP_DRAFT_FAR - G64PP_DRAFT_NEAR);
}

/* The pod's slipstream moves toward the strongest one it is in. Once a frame. */
static void g64pp_draft(G64PPBody *b, float strongest) {
    b->draft += (strongest - b->draft) * 0.1f;
}

/* 1 when an engine is worn out: the pod explodes. */
static int32_t g64pp_wrecked(const G64PPBody *b) {
    return b->wear[0] >= G64PP_WEAR_MAX || b->wear[1] >= G64PP_WEAR_MAX;
}

/* A boost strip under a grounded pod: forward speed up to G64PP_STRIP_TOP of the stat's top speed, with no heat.
   Returns 1 when it pushed. Speed past top falls off after (G64PP_OVER). A pod that stands or creeps is not pushed. */
static int32_t g64pp_strip(const G64PPParams *p, G64PPBody *b) {
    float f = g64pp_forward(b), add = p->top * G64PP_STRIP_TOP - f;
    if (b->air > 0 || f < p->top * G64PP_STRIP_MIN || add <= 0.0f)
        return 0;
    if (add > G64PP_STRIP_PUSH)
        add = G64PP_STRIP_PUSH;
    b->vx += b->fx * add;
    b->vz += b->fz * add;
    return 1;
}

/* A frame in a fire jet's flame: both engines heat up. At the most heat an engine catches fire. */
static void g64pp_scorch(G64PPBody *b) {
    int32_t e;
    for (e = 0; e < 2; e++) {
        b->heat[e] = g64pp_clamp(b->heat[e] + G64PP_JET_HEAT, 0.0f, G64PP_HEAT_MAX);
        if (b->heat[e] >= G64PP_HEAT_MAX && !b->fire[e])
            b->fire[e] = 1;
    }
}

/* A moving block that the pod is depth into, with the way out (nx, nz): the pod moves out and hits it as a wall. */
static void g64pp_block(G64PPBody *b, float nx, float nz, float depth) {
    b->x += nx * depth;
    b->z += nz * depth;
    g64pp_wall(b, nx, nz);
}

#endif
