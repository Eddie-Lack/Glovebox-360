/* Glod's road without the game (weemitt/src/game/g64podroad.h), with the pure physics (g64podphys.h). The road is a
 * square loop with a ramp, and a second loop that passes over the first. make pod-unit runs it; make test does too. */
#include <stdio.h>
#include <string.h>

#include "../../weemitt/src/game/g64podroad.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static G64PSLine road;

static float ground(void *ctx, float x, float z, float top, int32_t *water) {
    (void)ctx;
    *water = 0;
    return g64rd_ground(&road, x, z, top);
}

static int32_t sweep(void *ctx, const float a[3], const float b[3], float hit[3], float *nx, float *nz) {
    (void)ctx;
    return g64rd_sweep(&road, a, b, hit, nx, nz);
}

static void point(float x, float y, float z, float w) {
    G64PSPoint *p = &road.pt[road.count++];
    p->x = x, p->y = y, p->z = z, p->w = w;
}

/* A square loop of side 4000 with corners cut, half width 200. Its far side is 300 higher: the sides rise to it. */
static void square(void) {
    memset(&road, 0, sizeof road);
    road.loop = 1;
    point(-1500, 0, -2000, 200), point(0, 0, -2000, 200), point(1500, 0, -2000, 200);
    point(2000, 50, -1500, 200), point(2000, 150, 0, 200), point(2000, 250, 1500, 200);
    point(1500, 300, 2000, 200), point(0, 300, 2000, 200), point(-1500, 300, 2000, 200);
    point(-2000, 250, 1500, 200), point(-2000, 150, 0, 200), point(-2000, 50, -1500, 200);
}

/* A floor that falls 0.3 for each unit of x, and no walls. */
static float descent(void *ctx, float x, float z, float top, int32_t *water) {
    (void)ctx, (void)z, (void)top;
    *water = 0;
    return -0.3f * x;
}

static int32_t no_wall(void *ctx, const float a[3], const float b[3], float hit[3], float *nx, float *nz) {
    (void)ctx, (void)a, (void)b, (void)hit, (void)nx, (void)nz;
    return 0;
}

int main(void) {
    G64RDPlace p;
    float a[3], b[3], hit[3], nx = 0, nz = 0;
    int32_t stats[G64PP_STATS], k, frame, off = 0, laps = 0, lastSeg = 0;
    G64PPParams par;
    G64PPBody body;
    G64PPInput in;
    G64PPWorld world;
    float least = 1.0e9f;

    (void)g64pp_pair, (void)g64pp_wrecked, (void)g64pp_strip, (void)g64pp_scorch, (void)g64pp_block;
    (void)g64pp_draft_from, (void)g64pp_draft, (void)g64ps_pace;
    (void)g64ps_hazard_lane, (void)g64ps_bar_hit, (void)g64ps_in_jet, (void)g64ps_hazards, (void)g64ps_on_strip;
    (void)g64ps_strips, (void)g64ps_drive, (void)g64ps_bot_init, (void)g64ps_progress_cuts;
    square();
    check(g64rd_ok(&road), "the square is a road");
    check(g64rd_locate(&road, 0, -1900, 0, &p) && p.seg == 0 && p.dist > 99.0f && p.dist < 101.0f && p.nz < -0.99f,
          "a place 100 beside the first straight: its segment, its distance and the way to the center");
    check(g64rd_ground(&road, 0, -2000, 40) == 0.0f, "the floor on the first straight is at 0");
    check(g64rd_ground(&road, 2000, 0, 190) == 150.0f, "the floor half way up the rising side is at 150");
    check(g64rd_ground(&road, 2000, 0, 60) == 150.0f, "a road that is over a pod's step is still its floor");
    check(g64rd_ground(&road, 0, -2000 + 200 + G64RD_EDGE - 1, 40) == 0.0f, "the floor goes on a little past the wall");
    check(g64rd_ground(&road, 0, -1700, 40) == G64PP_NO_GROUND, "no floor far beside the road");
    check(g64rd_ground(&road, 0, 0, 40) == G64PP_NO_GROUND, "no floor in the middle of the loop");

    a[0] = 0, a[1] = 20, a[2] = -2000, b[0] = 100, b[1] = 20, b[2] = -1900;
    check(!sweep(NULL, a, b, hit, &nx, &nz), "a path that stays on the road meets no wall");
    b[0] = 0, b[2] = -1600;
    check(sweep(NULL, a, b, hit, &nx, &nz) && hit[2] > -1801.0f && hit[2] < -1799.0f && nz < -0.99f,
          "a path across the edge meets the wall at the half width, and the normal points to the road");
    a[2] = -1700, b[2] = -1900;
    check(!sweep(NULL, a, b, hit, &nx, &nz), "a path from outside back to the road is free");
    a[2] = -1700, b[2] = -1600;
    check(sweep(NULL, a, b, hit, &nx, &nz) && hit[2] == -1700.0f, "a path from outside farther out is stopped at once");

    /* A pod drives the loop with full throttle and no steering help but the walls: it never leaves the road. */
    for (k = 0; k < G64PP_STATS; k++)
        stats[k] = 50;
    par = g64pp_params(stats);
    g64pp_place(&body, -1500, G64PP_HOVER, -2000, 1.0f, 0.0f);
    world.ground = ground, world.sweep = sweep, world.ctx = NULL;
    world.stick = 0.0f;
    for (frame = 0; frame < 4000; frame++) {
        float tx, tz, cross;
        const G64PSPoint *t;
        g64rd_locate(&road, body.x, body.z, body.y, &p);
        /* Steer toward the point two ahead. */
        t = &road.pt[(p.seg + 2) % road.count];
        tx = t->x - body.x, tz = t->z - body.z;
        cross = body.fx * tz - body.fz * tx;
        memset(&in, 0, sizeof in);
        in.throttle = 1;
        in.stickX = cross > 20.0f ? 60 : cross < -20.0f ? -60 : 0;
        g64pp_frame(&par, &body, &in, &world);
        g64rd_locate(&road, body.x, body.z, body.y, &p);
        off += p.dist > p.w || body.floorY == G64PP_NO_GROUND;
        if (body.y < least)
            least = body.y;
        if (p.seg < lastSeg - 6)
            laps++;
        lastSeg = p.seg;
    }
    printf("     the pod: %d laps, %d frames off the road, lowest height %.1f\n", laps, off, least);
    check(off == 0, "a pod at full throttle never leaves the road");
    check(least > -1.0f, "it never sinks under the road");
    check(laps >= 2, "it drives laps");

    /* The same loop again 600 over the first, as a figure of two layers: a pod stays on its own layer. */
    {
        int32_t n = road.count;
        for (k = 0; k < n; k++)
            point(road.pt[k].x, road.pt[k].y + 600.0f, road.pt[k].z, 200);
        check(g64rd_ground(&road, 0, -2000, 40) == 0.0f, "under an overpass, a low pod is on the lower layer");
        check(g64rd_ground(&road, 0, -2000, 640) == 600.0f, "a high pod is on the upper layer");
    }

    /* A long descent of 0.3: a pod that sticks stays on the ground, and one that doesn't leaves it. */
    {
        int32_t stick, airFrames[2] = {0, 0};
        for (stick = 0; stick < 2; stick++) {
            world.ground = descent, world.sweep = no_wall, world.ctx = NULL;
            world.stick = stick ? 0.6f : 0.0f;
            g64pp_place(&body, 0, G64PP_HOVER, 0, 1.0f, 0.0f);
            for (frame = 0; frame < 300; frame++) {
                memset(&in, 0, sizeof in);
                in.throttle = 1;
                g64pp_frame(&par, &body, &in, &world);
                airFrames[stick] += frame > 100 && body.air > 0;
            }
        }
        printf("     the descent: %d frames in the air without the stick, %d with it\n", airFrames[0], airFrames[1]);
        check(airFrames[0] > 20, "without the stick, a fast pod leaves a floor that falls away");
        check(airFrames[1] == 0, "with the stick, it follows the floor down");
    }

    /* What can be a road. */
    square();
    road.pt[3].w = 20.0f;
    check(!g64rd_ok(&road), "a road with a point too narrow is refused");
    square();
    road.pt[5].x = 31000.0f;
    check(!g64rd_ok(&road), "a road with a point outside the limit is refused");
    road.count = 2;
    check(!g64rd_ok(&road), "two points are no road");

    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
