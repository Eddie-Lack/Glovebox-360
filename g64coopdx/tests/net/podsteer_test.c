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
    w.stick = 0.0f;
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
    (void)g64pp_strip;
    (void)g64pp_scorch;
    (void)g64pp_block;
    (void)g64pp_draft_from;
    (void)g64pp_draft;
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

    /* A shortcut across the far end, from point 26 to point 54: a pod near its end is placed past it, and only while
       it comes from the shortcut's start. */
    {
        static const int32_t cut[1][2] = {{26, 54}};
        const G64PSPoint *e = &l.pt[50];
        p = g64ps_progress_cuts(&l, 28, e->x, 0.0f, e->z, cut, 1);
        check(p.seg >= 49 && p.seg <= 50, "a pod at the shortcut's end comes back on the line there");
        p = g64ps_progress(&l, 28, e->x, 0.0f, e->z);
        check(p.seg <= 36, "without the shortcut, its place stays near its last segment");
        p = g64ps_progress_cuts(&l, 10, e->x, 0.0f, e->z, cut, 1);
        check(p.seg <= 18, "a pod short of the shortcut's start is not moved to its end");
        p = g64ps_progress_cuts(&l, 28, 600.0f, 0.0f, 2650.0f, cut, 1);
        check(p.seg >= 26 && p.seg <= 28, "a pod still on the line keeps its place");
    }
    /* A shortcut that ends near a lap's last point: the search near its end does not reach the next lap. */
    {
        static const int32_t cut[1][2] = {{100, 125}};
        const G64PSPoint *e = &l.pt[2];
        p = g64ps_progress_cuts(&l, 110, e->x, 0.0f, e->z, cut, 1);
        check(p.seg >= 106, "a pod near the start, coming from a shortcut's start, stays in this lap");
    }

    /* The boost strips: one on each straight of the oval, a quarter of the way along it. */
    {
        G64PSStrip st[G64PS_STRIPS];
        int n = g64ps_strips(&l, st, G64PS_STRIPS);
        check(n == 2, "the oval has two strips, one on each straight");
        check(n == 2 && st[0].a[0] > 599.0f && st[0].a[0] < 601.0f && st[0].a[2] > 650.0f && st[0].a[2] < 800.0f &&
                  st[0].b[2] - st[0].a[2] > G64PS_STRIP_LONG - 1.0f && st[0].w == G64PS_STRIP_HALF,
              "the first strip is on the right straight, a quarter of the way up, its whole length long");
        check(n == 2 && st[1].a[0] < -599.0f && st[1].b[2] < st[1].a[2], "the second runs down the left straight");
        check(n == 2 && g64ps_on_strip(&st[0], 620.0f, 30.0f, 850.0f) && !g64ps_on_strip(&st[0], 650.0f, 0.0f, 850.0f) &&
                  !g64ps_on_strip(&st[0], 600.0f, 0.0f, 600.0f) && !g64ps_on_strip(&st[0], 600.0f, 200.0f, 850.0f),
              "a point is on a strip only within its width, its length and its height");
        check(g64ps_strips(&l, st, 1) == 1, "the count asked for is the most");
    }

    /* The hazards: four on the oval's 9770 units, jets and barriers in turn, none near a strip. */
    {
        G64PSStrip st[G64PS_STRIPS];
        G64PSHazard hz[G64PS_HAZARDS];
        int ns = g64ps_strips(&l, st, G64PS_STRIPS), n = g64ps_hazards(&l, st, ns, hz, G64PS_HAZARDS), k, near = 0;
        int on = 0, warn = 0, f, moved = 0;
        float nx = 0.0f, nz = 0.0f, depth = 0.0f, lo = 1e9f, hi = -1e9f;
        check(n == 4 && hz[0].kind == G64PS_JET && hz[1].kind == G64PS_BARRIER && hz[2].kind == G64PS_JET &&
                  hz[3].kind == G64PS_BARRIER,
              "the oval has four hazards: a jet, a barrier, a jet, a barrier");
        for (k = 0; k < n; k++)
            for (f = 0; f < ns; f++)
                near += g64ps_strip_dist2(&st[f], hz[k].x, hz[k].z) < G64PS_HAZARD_CLEAR * G64PS_HAZARD_CLEAR;
        check(near == 0, "no hazard is near a strip");
        for (f = 0; f < G64PS_JET_CYCLE; f++) {
            on += g64ps_jet_state(&hz[0], f) == 1;
            warn += g64ps_jet_state(&hz[0], f) == 2;
        }
        check(on == G64PS_JET_ON && warn == G64PS_JET_WARN, "a jet burns and sputters for its frames of each cycle");
        for (f = 0; f < 200 && !g64ps_jet_state(&hz[0], f); f++)
            ;
        while (g64ps_jet_state(&hz[0], f) != 1)
            f++;
        check(g64ps_in_jet(&hz[0], f, hz[0].x + 10.0f, hz[0].y + 30.0f, hz[0].z) &&
                  !g64ps_in_jet(&hz[0], f, hz[0].x + 60.0f, hz[0].y + 30.0f, hz[0].z) &&
                  !g64ps_in_jet(&hz[0], f + G64PS_JET_ON, hz[0].x, hz[0].y + 30.0f, hz[0].z),
              "a pod is in a jet only within its flame, while it burns");
        for (f = 0; f < G64PS_BAR_CYCLE; f++) {
            float v = g64ps_bar_at(&hz[1], f);
            lo = v < lo ? v : lo, hi = v > hi ? v : hi;
            moved += f > 0 && v != g64ps_bar_at(&hz[1], f - 1);
        }
        check(lo < -hz[1].w * 0.7f && hi > hz[1].w * 0.7f && moved == G64PS_BAR_CYCLE - 1,
              "a barrier slides from one side of the line to the other and back");
        {
            float v = g64ps_bar_at(&hz[1], 0), x = hz[1].x - hz[1].dz * v - hz[1].dx * 20.0f;
            float z = hz[1].z + hz[1].dx * v - hz[1].dz * 20.0f;
            int hit = g64ps_bar_hit(&hz[1], 0, x, hz[1].y + 5.0f, z, 14.0f, &nx, &nz, &depth);
            check(hit && nx * hz[1].dx + nz * hz[1].dz < -0.99f && depth > 5.0f && depth < 7.0f,
                  "a pod that drives into a barrier is pushed back the way it came");
            check(!g64ps_bar_hit(&hz[1], 0, x - hz[1].dx * 30.0f, hz[1].y + 5.0f, z - hz[1].dz * 30.0f, 14.0f, &nx,
                                 &nz, &depth),
                  "a pod short of the barrier does not touch it");
            /* The bot's lane: away from where the barrier will be when it gets there; its own lane far from any. */
            {
                float bx = hz[1].x - hz[1].dx * 200.0f, bz = hz[1].z - hz[1].dz * 200.0f, lane;
                int when = (int)(200.0f / 40.0f);
                lane = g64ps_hazard_lane(hz, n, 0, bx, bz, 40.0f, 0.1f);
                check((g64ps_bar_at(&hz[1], when) > 0.0f) == (lane < 0.0f) && (lane > 0.5f || lane < -0.5f),
                      "a bot moves to the side the barrier will not be on");
                lane = g64ps_hazard_lane(hz, n, 0, hz[0].x - hz[0].dx * 100.0f, hz[0].z - hz[0].dz * 100.0f, 40.0f,
                                         0.1f);
                check((hz[0].across > 0.0f) == (lane < 0.0f), "a bot moves away from a jet's side");
                check(g64ps_hazard_lane(hz, n, 0, 0.0f, -5000.0f, 40.0f, 0.1f) == 0.1f,
                      "far from every hazard, a bot keeps its lane");
            }
        }
    }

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

    /* The pace for the nearest player. */
    check(g64ps_pace(0.0f) == 1.0f && g64ps_pace(3.0f) == 1.0f && g64ps_pace(-3.0f) == 1.0f,
          "near a player a bot drives at its own pace");
    check(g64ps_pace(60.0f) < 1.0f && g64ps_pace(60.0f) >= 0.94f && g64ps_pace(-60.0f) > 1.0f &&
              g64ps_pace(-60.0f) <= 1.06f,
          "far ahead of every player it is a little slower, far behind a little faster");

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
