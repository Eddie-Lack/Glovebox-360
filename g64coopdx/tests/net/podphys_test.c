/* Glod's pod physics without the game (weemitt/src/game/g64podphys.h): thrust and top speed, drag, the air brake,
 * steering and its build-up, grip, the slide and its snap, nose down and nose up, the roll, hover, gravity, ramps
 * and jumps, landings, walls and their hurt, pods that push apart, the boost and its heat, fire, repair and the
 * explosion. make pod-unit runs it; make test does too. */
#include <stdio.h>

#include "../../weemitt/src/game/g64podphys.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

/* The test worlds. kind 0: a flat floor at y 0. kind 1: the floor and a wall across x = wallX, facing -x. kind 2:
   a kicker from z 0 to z 150 that rises to 100, then a drop back to 0. kind 3: water at y 0 everywhere. kind 4: no
   floor at all. kind 5: a gentle ramp from z 0 to z 400 that rises to 100, then a floor at 100. */
typedef struct {
    int kind;
    float wallX;
} World;

static float ground(void *ctx, float x, float z, float top, int32_t *water) {
    World *w = ctx;
    float y = 0.0f;
    (void)x;
    *water = 0;
    if (w->kind == 4)
        return G64PP_NO_GROUND;
    if (w->kind == 2 && z > 0.0f && z < 150.0f)
        y = z * (100.0f / 150.0f);
    if (w->kind == 5 && z > 0.0f)
        y = z < 400.0f ? z * 0.25f : 100.0f;
    if (w->kind == 3)
        *water = 1;
    return y <= top ? y : G64PP_NO_GROUND;
}

static int32_t sweep(void *ctx, const float a[3], const float b[3], float hit[3], float *nx, float *nz) {
    World *w = ctx;
    float t;
    if (w->kind != 1 || !(a[0] < w->wallX && b[0] >= w->wallX))
        return 0;
    t = (w->wallX - a[0]) / (b[0] - a[0]);
    hit[0] = w->wallX, hit[1] = a[1] + (b[1] - a[1]) * t, hit[2] = a[2] + (b[2] - a[2]) * t;
    *nx = -1.0f, *nz = 0.0f;
    return 1;
}

static G64PPWorld world(World *w) {
    G64PPWorld r;
    r.ground = ground;
    r.sweep = sweep;
    r.ctx = w;
    r.stick = 0.0f;
    return r;
}

static G64PPParams stats(int all) {
    int32_t s[G64PP_STATS];
    int k;
    for (k = 0; k < G64PP_STATS; k++)
        s[k] = all;
    return g64pp_params(s);
}

static G64PPInput none(void) {
    G64PPInput in = {0, 0, 0, 0, 0, 0, 0, 0};
    return in;
}

static G64PPInput gas(void) {
    G64PPInput in = none();
    in.throttle = 1;
    return in;
}

/* A pod on the flat floor facing +z, run for frames with one input. */
static void run(const G64PPParams *p, G64PPBody *b, World *w, const G64PPInput *in, int frames) {
    G64PPWorld wd = world(w);
    int k;
    for (k = 0; k < frames; k++)
        g64pp_frame(p, b, in, &wd);
}

static void start(G64PPBody *b) {
    g64pp_place(b, 0.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
}

static void test_speed(void) {
    G64PPParams lo = stats(0), mid = stats(100), hi = stats(200);
    G64PPBody b;
    World w = {0, 0.0f};
    G64PPInput in = gas(), brake = none(), coast = none();
    float v, v2;
    int frames = 0;
    check(lo.top < mid.top && mid.top < hi.top, "the top speed grows with the stat");
    check(hi.top / lo.top > 1.1f && hi.top / lo.top < 1.25f, "top speed differs little: the other stats decide races too");
    start(&b);
    while (g64pp_forward(&b) < 0.9f * mid.top && frames < 400)
        run(&mid, &b, &w, &in, 1), frames++;
    check(frames > 70 && frames < 110, "90% of top speed at stat 100 in about 4.75 seconds");
    start(&b);
    frames = 0;
    while (g64pp_forward(&b) < 0.9f * hi.top && frames < 400)
        run(&hi, &b, &w, &in, 1), frames++;
    check(frames > 35 && frames < 65, "90% of top speed at stat 200 in about 2.5 seconds");
    run(&mid, &b, &w, &in, 400);
    v = g64pp_forward(&b);
    check(v <= mid.top * 1.001f && v > mid.top * 0.97f, "the speed settles at top speed, not past it");
    check(b.z > 0.0f && b.x > -0.001f && b.x < 0.001f, "a straight run stays straight");
    run(&mid, &b, &w, &coast, 20);
    v2 = g64pp_forward(&b);
    check(v2 < v && v2 > v * 0.75f, "without throttle the pod coasts and slows a little");
    brake.brake = 1;
    run(&mid, &b, &w, &brake, 10);
    check(g64pp_forward(&b) < v2 - 9.0f * mid.brake, "the air brake takes its stat's speed each frame");
    run(&mid, &b, &w, &brake, 200);
    check(g64pp_forward(&b) > -0.01f && g64pp_forward(&b) < 0.01f, "the brake stops the pod and does not reverse it");
    check(b.y > G64PP_HOVER - 0.01f && b.y < G64PP_HOVER + 0.01f && b.air == 0, "the pod hovers at its height");
}

static void test_steer(void) {
    G64PPParams lo = stats(0), hi = stats(200), mid = stats(100);
    G64PPBody b;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    float rateLo, rateHi, v;
    start(&b);
    run(&mid, &b, &w, &in, 200);
    v = g64pp_flat_speed(&b);
    in.stickX = 80;
    {
        G64PPBody c = b;
        run(&lo, &c, &w, &in, 3);
        rateLo = c.yawRate;
        c = b;
        run(&hi, &c, &w, &in, 3);
        rateHi = c.yawRate;
    }
    check(rateLo > 0.0f && rateHi > rateLo, "the turning stat builds the turn rate faster");
    run(&mid, &b, &w, &in, 40);
    check(b.yawRate > G64PP_MAX_TURN * 0.98f && b.yawRate <= G64PP_MAX_TURN * 1.001f,
          "the turn rate reaches the highest rate, which is the same at speed");
    check(b.x < 0.0f, "the stick to the right turns toward -x from +z (the pod's right)");
    check(g64pp_flat_speed(&b) > v * 0.9f, "a full turn keeps most of the speed");
    {
        float fl = b.fx * b.fx + b.fz * b.fz;
        check(fl > 0.9999f && fl < 1.0001f, "the facing stays a unit vector");
    }
    {
        /* A slide: the nose swings faster than the path. Its release snaps the path to the nose. */
        G64PPBody s = b, n = b;
        G64PPInput sl = in;
        float sideS, sideN;
        sl.slide = 1;
        run(&mid, &s, &w, &sl, 6);
        run(&mid, &n, &w, &in, 6);
        sideS = s.vx * -s.fz + s.vz * s.fx;
        sideN = n.vx * -n.fz + n.vz * n.fx;
        check(sideS * sideS > sideN * sideN, "a slide keeps more sideways speed");
        sl.slide = 0;
        run(&mid, &s, &w, &sl, 1);
        check(s.snap == G64PP_SNAP_FRAMES - 1 || s.snap == G64PP_SNAP_FRAMES, "letting go of the slide snaps");
        check(g64pp_flat_speed(&s) <= g64pp_flat_speed(&n) * 1.02f, "a slide gives no speed");
    }
}

static void test_pitch_roll(void) {
    G64PPParams mid = stats(100);
    G64PPBody b, d, u;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    start(&b);
    run(&mid, &b, &w, &in, 300);
    d = b, u = b;
    in.stickY = 80;
    run(&mid, &d, &w, &in, 200);
    in.stickY = -80;
    run(&mid, &u, &w, &in, 200);
    check(g64pp_forward(&d) > g64pp_forward(&b) * 1.02f, "nose down is faster");
    check(g64pp_forward(&u) < g64pp_forward(&b) * 0.97f, "nose up is slower");
    in.stickY = 0;
    in.rollLeft = 1;
    run(&mid, &b, &w, &in, 30);
    check(b.roll < -0.99f && g64pp_radius(&b) < G64PP_RADIUS_ROLLED + 0.2f, "C-left rolls the pod onto its side");
}

static void test_ramp(void) {
    G64PPParams mid = stats(100);
    G64PPBody b;
    World w = {2, 0.0f};
    G64PPInput in = gas();
    int k, flew = 0, maxAir = 0;
    float top = 0.0f;
    g64pp_place(&b, 0.0f, G64PP_HOVER, -2000.0f, 0.0f, 1.0f);
    for (k = 0; k < 200; k++) {
        G64PPWorld wd = world(&w);
        g64pp_frame(&mid, &b, &in, &wd);
        if (b.air > 0)
            flew = 1;
        if (b.air > maxAir)
            maxAir = b.air;
        if (b.y > top)
            top = b.y;
    }
    check(flew && maxAir > 4, "a ramp at speed throws the pod into the air");
    check(top > 100.0f + G64PP_HOVER, "the jump rises over the ramp's top");
    check(b.air == 0 && b.y > G64PP_HOVER - 0.01f && b.y < G64PP_HOVER + 0.01f, "the pod lands and hovers again");
    {
        /* A gentle ramp carries the pod up and onto the floor at its top: no jump. */
        World gentle = {5, 0.0f};
        G64PPBody r;
        int air = 0;
        g64pp_place(&r, 0.0f, G64PP_HOVER, -2000.0f, 0.0f, 1.0f);
        for (k = 0; k < 200; k++) {
            G64PPWorld wd = world(&gentle);
            g64pp_frame(&mid, &r, &in, &wd);
            if (r.air > air)
                air = r.air;
        }
        check(air <= 1 && r.y > 100.0f + G64PP_HOVER - 0.01f && r.y < 100.0f + G64PP_HOVER + 0.01f,
              "a gentle ramp carries the pod onto its top without a jump");
    }
    {
        /* A fall from a height hurts: the faster the landing, the more. */
        G64PPBody f;
        World flat = {0, 0.0f};
        G64PPInput nothing = none();
        g64pp_place(&f, 0.0f, 600.0f, 0.0f, 0.0f, 1.0f);
        f.air = 1;
        run(&mid, &f, &flat, &nothing, 60);
        check(f.wear[0] > 0.0f && f.wear[0] == f.wear[1], "a long fall hurts both engines");
        g64pp_place(&f, 0.0f, 40.0f, 0.0f, 0.0f, 1.0f);
        f.air = 1;
        run(&mid, &f, &flat, &nothing, 30);
        check(f.wear[0] == 0.0f, "a short drop doesn't hurt");
    }
    {
        G64PPBody f;
        World none4 = {4, 0.0f};
        G64PPInput nothing = none();
        g64pp_place(&f, 0.0f, 100.0f, 0.0f, 0.0f, 1.0f);
        run(&mid, &f, &none4, &nothing, 20);
        check(f.y < -100.0f && f.air == 20, "with no ground the pod falls");
    }
}

static void test_walls(void) {
    G64PPParams mid = stats(100);
    G64PPBody b;
    World w = {1, 300.0f};
    G64PPInput in = gas();
    int k, crossed = 0;
    g64pp_place(&b, 0.0f, G64PP_HOVER, 0.0f, 1.0f, 0.0f);
    for (k = 0; k < 200; k++) {
        G64PPWorld wd = world(&w);
        g64pp_frame(&mid, &b, &in, &wd);
        if (b.x > 300.0f - G64PP_RADIUS + 0.01f)
            crossed = 1;
    }
    check(!crossed, "a wall stops the pod a radius before it, at any speed");
    check(b.wear[0] + b.wear[1] > 0.0f, "a fast hit hurts");
    {
        /* A slow push into the wall does no harm. */
        G64PPBody s;
        G64PPInput slow = none();
        g64pp_place(&s, 300.0f - G64PP_RADIUS - 3.0f, G64PP_HOVER, 0.0f, 1.0f, 0.0f);
        s.vx = 4.0f;
        run(&mid, &s, &w, &slow, 5);
        check(s.wear[0] + s.wear[1] == 0.0f, "a slow touch does no harm");
    }
    {
        /* The hit's side: a wall on the pod's right hurts the right engine. Facing +z, right is -x... the wall is at
           +x, which is the pod's left. */
        G64PPBody s;
        G64PPInput slide = none();
        g64pp_place(&s, 280.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
        s.vx = 40.0f;
        slide.slide = 1;
        run(&mid, &s, &w, &slide, 3);
        check(s.wear[0] > 0.0f && s.wear[1] == 0.0f, "a wall on the left hurts the left engine");
    }
    {
        /* A pod at top speed runs into a wall at every angle and leans on it with the throttle held. */
        int turn, faster = 0, wrecked = 0, stuck = 0;
        for (turn = 1; turn <= 12; turn++) {
            G64PPBody s;
            G64PPInput lean = gas();
            float was;
            g64pp_place(&s, 200.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
            s.vz = mid.top;
            for (k = 0; k < 120; k++) {
                G64PPWorld wd = world(&w);
                /* The wall is on the pod's left. */
                lean.stickX = k < turn ? -80 : 0;
                was = g64pp_flat_speed(&s);
                g64pp_frame(&mid, &s, &lean, &wd);
                faster += g64pp_flat_speed(&s) > mid.top * 1.001f && g64pp_flat_speed(&s) > was;
            }
            wrecked += g64pp_wrecked(&s);
            stuck += g64pp_flat_speed(&s) < mid.top * 0.5f;
        }
        check(faster == 0, "a wall never makes a pod faster");
        check(wrecked == 0, "one long touch of a wall doesn't wreck a pod");
        check(stuck == 0, "a pod that comes into a wall at an angle slides on along it");
    }
}

/* The slipstream. */
static void test_draft(void) {
    G64PPParams mid = stats(100);
    G64PPBody a, b;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    int k;
    start(&a);
    a.vz = mid.top * 0.95f;
    check(g64pp_draft_from(&mid, &a, a.x, a.z + 100.0f, 0.0f, 40.0f) > 0.8f, "right behind a pod the slipstream is strong");
    check(g64pp_draft_from(&mid, &a, a.x, a.z + 400.0f, 0.0f, 40.0f) < 0.3f, "far behind it is weak");
    check(g64pp_draft_from(&mid, &a, a.x + 80.0f, a.z + 100.0f, 0.0f, 40.0f) == 0.0f &&
              g64pp_draft_from(&mid, &a, a.x, a.z - 100.0f, 0.0f, 40.0f) == 0.0f &&
              g64pp_draft_from(&mid, &a, a.x, a.z + 100.0f, 0.0f, 2.0f) == 0.0f,
          "beside a pod, ahead of it and behind a pod that stands there is none");
    b = a;
    for (k = 0; k < 100; k++) {
        G64PPWorld wd = world(&w);
        g64pp_draft(&a, 1.0f);
        g64pp_frame(&mid, &a, &in, &wd);
        g64pp_frame(&mid, &b, &in, &wd);
    }
    check(g64pp_forward(&a) > g64pp_forward(&b) * 1.04f && g64pp_forward(&a) < g64pp_forward(&b) * 1.07f,
          "a pod in the slipstream is a little faster");
}

static void test_pods(void) {
    G64PPBody a, b;
    g64pp_place(&a, 0.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
    g64pp_place(&b, 20.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
    a.vx = 30.0f;
    check(g64pp_pair(&a, &b), "pods closer than two radii touch");
    check(b.x - a.x >= 2.0f * G64PP_RADIUS - 0.01f, "they push apart");
    check(b.vx > 29.0f && a.vx < 1.0f, "the closing speed passes to the other pod");
    /* Facing +z, a pod's right is -x: b is on a's left, and a on b's right. */
    check(a.wear[0] > 0.0f && a.wear[1] == 0.0f && b.wear[1] > 0.0f && b.wear[0] == 0.0f,
          "each takes wear on the side of the hit");
    g64pp_place(&b, 100.0f, G64PP_HOVER, 0.0f, 0.0f, 1.0f);
    check(!g64pp_pair(&a, &b), "pods apart don't touch");
}

static void test_boost(void) {
    G64PPParams mid = stats(100);
    G64PPBody b, c;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    float base;
    int k, fired = 0;
    start(&b);
    run(&mid, &b, &w, &in, 300);
    base = g64pp_forward(&b);
    in.stickY = 80;
    run(&mid, &b, &w, &in, G64PP_BOOST_CHARGE + 6);
    check(b.boostCharge >= 1.0f, "nose down at speed fills the meter");
    c = b;
    /* Let go, then press again. */
    in.throttle = 0;
    run(&mid, &b, &w, &in, 2);
    in.throttle = 1;
    run(&mid, &b, &w, &in, 1);
    fired = b.boosting;
    check(fired, "letting go of the throttle and pressing it again boosts");
    for (k = 0; k < 40; k++)
        run(&mid, &b, &w, &in, 1);
    check(g64pp_forward(&b) > base * 1.25f, "the boost is faster than top speed");
    check(b.heat[0] > 40.0f && b.heat[0] == b.heat[1], "boosting heats both engines");
    run(&mid, &b, &w, &in, 40);
    check(b.fire[0] && b.fire[1] && !b.boosting, "too long a boost sets the engines on fire and ends the boost");
    {
        float w0 = b.wear[0];
        run(&mid, &b, &w, &in, 10);
        check(b.wear[0] > w0, "a burning engine wears");
    }
    {
        /* Repair puts the fire out after its frames, and takes wear off. */
        G64PPInput rep = gas();
        float w0;
        rep.repair = 1;
        run(&mid, &b, &w, &rep, G64PP_FIRE_OUT + 1);
        check(!b.fire[0] && !b.fire[1], "repair puts a fire out");
        w0 = b.wear[0];
        run(&mid, &b, &w, &rep, 40);
        check(b.wear[0] < w0, "repair takes wear off");
        check(g64pp_forward(&b) < mid.top * mid.repairCap * 1.02f, "repairing caps the speed");
    }
    /* Too slow a press: no boost. */
    in.stickY = 0;
    in.throttle = 0;
    run(&mid, &c, &w, &in, G64PP_BOOST_WINDOW + 4);
    in.throttle = 1;
    run(&mid, &c, &w, &in, 1);
    check(!c.boosting, "a press after the window doesn't boost");
    {
        /* Wear to the limit: the pod is wrecked. */
        G64PPBody x;
        start(&x);
        g64pp_hurt(&x, 250.0f, 1.0f);
        check(g64pp_wrecked(&x) && x.wear[1] == G64PP_WEAR_MAX && x.wear[0] == 0.0f, "an engine at full wear wrecks the pod");
    }
}

static void test_water(void) {
    G64PPParams mid = stats(100);
    G64PPBody b;
    World w = {3, 0.0f};
    G64PPInput in = gas();
    start(&b);
    run(&mid, &b, &w, &in, 400);
    check(g64pp_forward(&b) < mid.top * G64PP_WATER * 1.01f && b.y > G64PP_HOVER - 0.01f, "water holds the pod up, slower");
}

static void test_same(void) {
    /* The same inputs give the same bits. */
    G64PPParams mid = stats(117);
    G64PPBody a, b;
    World w = {2, 0.0f};
    G64PPInput in = gas();
    int k;
    g64pp_place(&a, 3.0f, G64PP_HOVER, -900.0f, 0.1f, 1.0f);
    b = a;
    for (k = 0; k < 300; k++) {
        G64PPWorld wd = world(&w);
        in.stickX = (k * 37) % 161 - 80;
        in.stickY = (k * 11) % 161 - 80;
        in.slide = (k / 7) & 1;
        g64pp_frame(&mid, &a, &in, &wd);
        g64pp_frame(&mid, &b, &in, &wd);
    }
    {
        const unsigned char *x = (const unsigned char *)&a, *y = (const unsigned char *)&b;
        size_t i;
        int same = 1;
        for (i = 0; i < sizeof a; i++)
            same &= x[i] == y[i];
        check(same, "two runs with the same inputs give the same bits");
    }
    printf("pod at %.6f %.6f %.6f\n", (double)a.x, (double)a.y, (double)a.z);
}

/* A boost strip pushes a grounded pod past its top speed, with no heat, and the extra speed falls off after. */
static void test_strip(void) {
    G64PPParams mid = stats(100);
    G64PPBody b;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    G64PPWorld wd = world(&w);
    float v;
    int k, pushed = 0;
    start(&b);
    run(&mid, &b, &w, &in, 200);
    for (k = 0; k < 20; k++) {
        g64pp_frame(&mid, &b, &in, &wd);
        pushed += g64pp_strip(&mid, &b);
    }
    v = g64pp_forward(&b);
    check(pushed > 0 && v > mid.top * 1.2f && v <= mid.top * G64PP_STRIP_TOP * 1.001f,
          "a strip pushes the pod up to its share of top speed");
    check(b.heat[0] == 0.0f && b.heat[1] == 0.0f && !b.boosting, "a strip gives no heat");
    run(&mid, &b, &w, &in, 60);
    check(g64pp_forward(&b) < mid.top * 1.02f, "the extra speed falls off after the strip");
    b.air = 3;
    check(!g64pp_strip(&mid, &b), "a pod in the air is not pushed");
    start(&b);
    b.vz = mid.top * 0.1f;
    check(!g64pp_strip(&mid, &b), "a pod that creeps is not pushed");
}

/* A fire jet heats both engines; a pod that stays in it catches fire. A barrier pushes the pod out and hurts it. */
static void test_hazards(void) {
    G64PPParams mid = stats(100);
    G64PPBody b;
    World w = {0, 0.0f};
    G64PPInput in = gas();
    G64PPWorld wd = world(&w);
    int k;
    start(&b);
    for (k = 0; k < 6; k++) {
        g64pp_scorch(&b);
        g64pp_frame(&mid, &b, &in, &wd);
    }
    check(b.heat[0] > 20.0f && b.heat[1] > 20.0f && !b.fire[0], "a short pass through a jet heats the engines");
    for (k = 0; k < 30; k++) {
        g64pp_scorch(&b);
        g64pp_frame(&mid, &b, &in, &wd);
    }
    check(b.fire[0] && b.fire[1], "a pod that stays in a jet catches fire");
    start(&b);
    b.vz = 30.0f;
    g64pp_block(&b, 0.0f, -1.0f, 8.0f);
    check(b.z < -7.9f && b.vz < 0.0f && b.wear[0] + b.wear[1] > 0.0f, "a barrier pushes the pod back out and hurts it");
}

int main(void) {
    test_speed();
    test_strip();
    test_hazards();
    test_steer();
    test_pitch_roll();
    test_ramp();
    test_walls();
    test_pods();
    test_draft();
    test_boost();
    test_water();
    test_same();
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
