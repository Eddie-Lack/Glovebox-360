/* The blending of 3D sprites between two game frames (weemitt/src/gfx/gfx_interp.c, match_sprites), without the
 * game. A 3D sprite is a texture rectangle that the game places in the world itself (a garib, a particle). The test
 * records two frames of sprites as the recording pass does, then draws a frame halfway between them and checks where
 * each sprite is drawn.
 *
 * The case that went wrong: garibs that stand close together and spin out of step. Each frame shows the next picture
 * of the spin, so a garib's picture in this frame is a neighbor's picture in the last one. A garib took that neighbor
 * as its partner, and the blended frames drew the garibs swapping places. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "gfx_internal.h"

const char *gfx_getenv(const char *name) { return getenv(name); }
void gfx_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

static int failures, checks;
static void check(int ok, const char *what) {
    checks++;
    if (!ok) {
        failures++;
        printf("FAILED: %s\n", what);
    } else {
        printf("ok: %s\n", what);
    }
}

/* A camera at the origin that looks down -z, as a column-major view-projection matrix, and a 320 by 240 screen. */
static GfxRectView view;
static void make_view(void) {
    float n = 10.0f, f = 4000.0f, t = 1.0f / tanf(0.5f);
    int i;
    for (i = 0; i < 16; i++)
        view.vp[i] = 0.0f;
    view.vp[0] = t * 0.75f;
    view.vp[5] = t;
    view.vp[10] = (n + f) / (n - f);
    view.vp[11] = -1.0f;
    view.vp[14] = 2.0f * n * f / (n - f);
    view.vpScale[0] = 160.0f, view.vpScale[1] = 120.0f;
    view.vpTrans[0] = 160.0f, view.vpTrans[1] = 120.0f;
}

/* The screen point and the clip depth of a world point. */
static void screen_of(const float *w, float *x, float *y, float *z) {
    float c[4];
    int k;
    for (k = 0; k < 4; k++)
        c[k] = w[0] * view.vp[k] + w[1] * view.vp[4 + k] + w[2] * view.vp[8 + k] + view.vp[12 + k];
    *x = view.vpTrans[0] + c[0] / c[3] * view.vpScale[0];
    *y = view.vpTrans[1] - c[1] / c[3] * view.vpScale[1];
    *z = c[2] / c[3];
}

/* One sprite of a frame: its picture and its world position. The key is the picture, as the renderer's is (the
 * texture's address and part). */
typedef struct {
    unsigned image;
    float w[3];
} Sprite;

static void record(const Sprite *s, int n) {
    int i;
    gfx_interp_begin_record(0);
    for (i = 0; i < n; i++) {
        float x, y, r[4];
        screen_of(s[i].w, &x, &y, &view.z);
        r[0] = x - 8.0f, r[1] = y - 8.0f, r[2] = x + 8.0f, r[3] = y + 8.0f;
        gfx_interp_record_rect(s[i].image, s[i].image, r, &view);
    }
    gfx_interp_end_record();
}

/* The screen x where the drawn frame at t puts sprite i of the latest frame, or -1000 if it has no record. */
static float drawn_x(const Sprite *s, int i) {
    float r[4] = {0, 0, 0, 0}, z;
    view.z = 0.0f;
    if (!gfx_interp_draw_rect(s[i].image, r, &view, &z))
        return -1000.0f;
    return (r[0] + r[2]) * 0.5f;
}

/* Records frames a and b, then draws b at t = 0.5. Returns 1 when each sprite of b is drawn within 0.5 pixels of the
 * point halfway between where[i] in a and in b. */
static int halfway(const Sprite *a, const Sprite *b, int n, const int *partner) {
    int i, ok = 1;
    record(a, n);
    record(b, n);
    gfx_interp_set(0.5f);
    gfx_interp_begin_draw();
    for (i = 0; i < n; i++) {
        float mid[3], x, y, z, got = drawn_x(b, i);
        int k;
        for (k = 0; k < 3; k++)
            mid[k] = (a[partner[i]].w[k] + b[i].w[k]) * 0.5f;
        screen_of(mid, &x, &y, &z);
        if (fabsf(got - x) > 0.5f) {
            printf("  sprite %d is drawn at x %.1f, not at %.1f\n", i, got, x);
            ok = 0;
        }
    }
    gfx_interp_end_draw();
    gfx_interp_set(1.0f);
    /* The next case starts without a previous frame. */
    gfx_interp_begin_record(1);
    gfx_interp_end_record();
    return ok;
}

int main(void) {
    static const int same[4] = {0, 1, 2, 3};
    Sprite a[4], b[4];
    int i;

    make_view();

    /* Four garibs 10 units apart that stand still. Garib i shows picture 100 + i, then 101 + i: its new picture is
       the one garib i + 1 showed before. */
    for (i = 0; i < 4; i++) {
        a[i].image = 100 + i, b[i].image = 101 + i;
        a[i].w[0] = b[i].w[0] = -15.0f + 10.0f * i;
        a[i].w[1] = b[i].w[1] = 0.0f;
        a[i].w[2] = b[i].w[2] = -300.0f;
    }
    check(halfway(a, b, 4, same), "garibs close together that spin out of step stay in their places");

    /* The same garibs, bobbing up by 1 unit. */
    for (i = 0; i < 4; i++)
        b[i].w[1] = 1.0f;
    check(halfway(a, b, 4, same), "garibs that bob a little keep their partners");

    /* The same garibs drawn in another order in the new frame. */
    {
        Sprite c[4];
        static const int order[4] = {3, 1, 0, 2};
        for (i = 0; i < 4; i++)
            c[i] = b[order[i]];
        for (i = 0; i < 4; i++)
            b[i] = c[i];
        check(halfway(a, b, 4, order), "garibs drawn in another order keep their partners");
    }

    /* Two particles that fly 30 units to the right in a frame and change their picture, 90 units apart. */
    for (i = 0; i < 2; i++) {
        a[i].image = 200 + i, b[i].image = 210 + i;
        a[i].w[0] = -60.0f + 90.0f * i, b[i].w[0] = a[i].w[0] + 30.0f;
        a[i].w[1] = b[i].w[1] = 0.0f;
        a[i].w[2] = b[i].w[2] = -300.0f;
    }
    check(halfway(a, b, 2, same), "moving particles that change their picture still blend along their paths");

    /* A spark of another picture that appears beside a garib, drawn first: the garib keeps its partner, and the spark
       has none (it is drawn where it is). */
    a[0].image = 300, a[0].w[0] = 0.0f, a[0].w[1] = 0.0f, a[0].w[2] = -300.0f;
    b[1] = a[0];
    b[0].image = 400, b[0].w[0] = 2.0f, b[0].w[1] = 0.0f, b[0].w[2] = -300.0f;
    {
        float x[2], sx, sy, sz;
        record(a, 1);
        record(b, 2);
        gfx_interp_set(0.5f);
        gfx_interp_begin_draw();
        for (i = 0; i < 2; i++)
            x[i] = drawn_x(b, i);
        gfx_interp_end_draw();
        gfx_interp_set(1.0f);
        gfx_interp_begin_record(1);
        gfx_interp_end_record();
        screen_of(b[0].w, &sx, &sy, &sz);
        check(fabsf(x[0] - sx) < 0.5f, "a new sprite beside a garib doesn't take the garib's partner");
        screen_of(a[0].w, &sx, &sy, &sz);
        check(fabsf(x[1] - sx) < 0.5f, "the garib stays in its place");
    }

    /* A particle that flies 20 units to the right in a frame, and a new particle of the same picture 10 units
       ahead of it, drawn first. The new one must not take the flying one's partner: the flying one lies nearer to
       it. */
    a[0].image = 500, a[0].w[0] = 0.0f, a[0].w[1] = 0.0f, a[0].w[2] = -300.0f;
    b[1] = a[0];
    b[1].w[0] = 20.0f;
    b[0] = a[0];
    b[0].w[0] = 30.0f;
    {
        float x[2], sx, sy, sz, mid[3] = {10.0f, 0.0f, -300.0f};
        record(a, 1);
        record(b, 2);
        gfx_interp_set(0.5f);
        gfx_interp_begin_draw();
        for (i = 0; i < 2; i++)
            x[i] = drawn_x(b, i);
        gfx_interp_end_draw();
        gfx_interp_set(1.0f);
        gfx_interp_begin_record(1);
        gfx_interp_end_record();
        screen_of(b[0].w, &sx, &sy, &sz);
        check(fabsf(x[0] - sx) < 0.5f, "a new particle ahead of a flying one doesn't take its partner");
        screen_of(mid, &sx, &sy, &sz);
        check(fabsf(x[1] - sx) < 0.5f, "the flying particle blends along its path");
    }

    printf("interp_test: %d of %d checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
