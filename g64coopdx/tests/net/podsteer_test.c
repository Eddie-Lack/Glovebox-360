/* Glod's racing line and computer racers without the game (weemitt/src/game/g64podsteer.h), with the pure physics
 * (g64podphys.h) on a flat floor. The line is an oval: two straights and two half circles. make pod-unit runs it;
 * make test does too. */
#include <stdio.h>
#include <string.h>

#include "../../weemitt/src/game/g64podsteer.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static float ground(void *ctx, float x, float z, float top, int32_t *water) {
    (void)ctx, (void)x, (void)z;
    *water = 0;
    return 0.0f <= top ? 0.0f : G64PP_NO_GROUND;
}

static int32_t sweep(void *ctx, const float a[3], const float b[3], float hit[3], float *nx, float *nz) {
    (void)ctx, (void)a, (void)b, (void)hit, (void)nx, (void)nz;
    return 0;
}

/* A sine and cosine for the test's oval, from a short series: the test only builds the line with them. */
static void sincos_(float a, float *s, float *c) {
    float a2;
    while (a > 3.14159265f)
        a -= 6.2831853f;
    while (a < -3.14159265f)
        a += 6.2831853f;
    a2 = a * a;
    *s = a * (1 - a2 / 6 * (1 - a2 / 20 * (1 - a2 / 42 * (1 - a2 / 72))));
    *c = 1 - a2 / 2 * (1 - a2 / 12 * (1 - a2 / 30 * (1 - a2 / 56)));
}

/* The oval: straights of length straight along z at x = -r and x = r, joined by half circles of radius r. It runs
   up the right straight (x = r, +z), round the far end, down the left, and round the near end. */
static void oval(G64PSLine *l, float straight, float r, float w, int per) {
    int k, n = 0;
    float s, c;
    for (k = 0; k < per; k++, n++)
        l->pt[n].x = r, l->pt[n].z = straight * k / per;
    for (k = 0; k < per; k++, n++) {
        sincos_(3.14159265f * k / per, &s, &c);
        l->pt[n].x = r * c, l->pt[n].z = straight + r * s;
    }
    for (k = 0; k < per; k++, n++)
        l->pt[n].x = -r, l->pt[n].z = straight - straight * k / per;
    for (k = 0; k < per; k++, n++) {
        sincos_(3.14159265f * k / per, &s, &c);
        l->pt[n].x = -r * c, l->pt[n].z = -r * s;
    }
    for (k = 0; k < n; k++)
        l->pt[k].y = 0.0f, l->pt[k].w = w;
    l->count = n;
    l->loop = 1;
}

typedef struct {
    int laps, frames, boosts, repairs, offLine, worst;
    float far;
} Run;

/* A bot of a skill drives laps of the oval, or until frames run out. Its pod starts at the first point, facing up the
   straight. wear starts the right engine worn. */
static Run drive(const G64PSLine *l, int skill, uint32_t seed, int laps, int frames, float wear) {
    G64PPWorld w;
    G64PPParams par;
    G64PPBody b;
    G64PSBot bot;
    G64PSProgress at;
    Run r;
    int32_t stats[G64PP_STATS], k, last = 0, f, boosting = 0, repairing = 0;
    memset(&r, 0, sizeof r);
    for (k = 0; k < G64PP_STATS; k++)
        stats[k] = 100;
    par = g64pp_params(stats);
    w.ground = ground, w.sweep = sweep, w.ctx = NULL;
    g64pp_place(&b, l->pt[0].x, G64PP_HOVER, l->pt[0].z, 0.0f, 1.0f);
    b.wear[1] = wear;
    g64ps_bot_init(&bot, skill, seed);
    at = g64ps_progress(l, -1, b.x, b.y, b.z);
    for (f = 0; f < frames && r.laps < laps; f++) {
        G64PPInput in = g64ps_drive(&bot, &par, &b, l, &at, NULL, 0);
        float off;
        g64pp_frame(&par, &b, &in, &w);
        at = g64ps_progress(l, at.seg, b.x, b.y, b.z);
        /* A lap: the segment wraps from the last quarter to the first. */
        if (at.seg < l->count / 4 && last > l->count * 3 / 4)
            r.laps++;
        last = at.seg;
        r.boosts += b.boosting && !boosting;
        r.repairs += in.repair && !repairing;
        boosting = b.boosting, repairing = in.repair;
        off = at.side < 0 ? -at.side : at.side;
        if (off > l->pt[at.seg].w)
            r.offLine++;
        if (off > r.far)
            r.far = off;
    }
    r.frames = f;
    r.worst = (int)(b.wear[0] > b.wear[1] ? b.wear[0] : b.wear[1]);
    return r;
}

int main(void) {
    static G64PSLine l;
    G64PSProgress p;
    float pt[3];
    Run rookie, wizard, again, worn, ace;
    char text[200];
    int skill;

    (void)g64pp_pair;
    (void)g64pp_wrecked;
    memset(&rookie, 0, sizeof rookie);
    memset(&wizard, 0, sizeof wizard);
    memset(&ace, 0, sizeof ace);
    oval(&l, 3000.0f, 600.0f, 140.0f, 32);

    /* The line's places. */
    /* The way up the right straight is +z: its right is -x. */
    p = g64ps_progress(&l, -1, 550.0f, 0.0f, 1550.0f);
    check(p.seg == 16 && p.along > 0.5f && p.along < 0.6f && p.side > 49.0f && p.side < 51.0f,
          "a pod 50 to the right of the right straight is on its segment, 50 to the right");
    p = g64ps_progress(&l, -1, -600.0f, 0.0f, 1500.0f);
    check(p.seg >= 64 && p.seg < 80 && p.side > -1.0f && p.side < 1.0f, "a pod on the left straight is on its line");
    p = g64ps_progress(&l, 0, 600.0f, 0.0f, 100.0f);
    g64ps_ahead(&l, &p, 200.0f, 0.0f, pt);
    check(pt[0] > 599.0f && pt[0] < 601.0f && pt[2] > 299.0f && pt[2] < 301.0f, "the point 200 ahead on a straight");
    g64ps_ahead(&l, &p, 200.0f, 1.0f, pt);
    check(pt[0] < 461.0f && pt[0] > 459.0f, "the point ahead at the full width to the right of the way up +z is at -x");
    check(g64ps_bend(&l, &p, 0.0f, 600.0f) < 0.01f, "the straight does not bend");
    p = g64ps_progress(&l, -1, 600.0f, 0.0f, 2900.0f);
    check(g64ps_bend(&l, &p, 100.0f, 900.0f) > 0.2f, "the far end bends");

    /* Bots of each skill drive 3 laps. */
    for (skill = 0; skill < G64PS_SKILLS; skill++) {
        Run r = drive(&l, skill, 7, 3, 6000, 0.0f);
        snprintf(text, sizeof text,
                 "skill %d drives 3 laps in %d frames, %d boosts, off the line's width %d frames, at most %.0f from it",
                 skill, r.frames, r.boosts, r.offLine, r.far);
        check(r.laps == 3 && r.offLine < r.frames / 20 && r.far < 280.0f, text);
        if (skill == G64PS_ROOKIE)
            rookie = r;
        if (skill == G64PS_ACE)
            ace = r;
        if (skill == G64PS_WIZARD)
            wizard = r;
    }
    check(rookie.boosts == 0 && wizard.boosts > 0 && ace.boosts > 0, "ROOKIE never boosts; ACE and WIZARD boost");
    snprintf(text, sizeof text, "WIZARD (%d frames) is faster than ROOKIE (%d)", wizard.frames, rookie.frames);
    check(wizard.frames < rookie.frames, text);

    /* The same seed drives the same race. */
    again = drive(&l, G64PS_WIZARD, 7, 3, 6000, 0.0f);
    check(again.frames == wizard.frames && again.boosts == wizard.boosts && again.far == wizard.far,
          "the same seed gives the same race");

    /* A worn engine: the bot repairs it. */
    worn = drive(&l, G64PS_PRO, 3, 2, 6000, 80.0f);
    snprintf(text, sizeof text, "a bot with an engine at 80 wear repairs (%d times) and ends at %d wear", worn.repairs,
             worn.worst);
    check(worn.laps == 2 && worn.repairs > 0 && worn.worst < 70, text);

    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
