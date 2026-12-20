/* g64coopdx: the camera director of Glod's watched races (src/client/podwatch.h), without the game. The world is a
   round road with a wall of the level across it and a stretch under a roof. */
#include "../../src/client/podwatch.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define RADIUS 3000.0f
#define POINTS 120
#define HALF 150.0f
#define PI 3.14159265f

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

static int point(void *ctx, int k, float out[4]) {
    float a = 2.0f * PI * (float)k / (float)POINTS;
    (void)ctx;
    if (k < 0 || k >= POINTS)
        return 0;
    out[0] = cosf(a) * RADIUS, out[1] = 0.0f, out[2] = sinf(a) * RADIUS, out[3] = HALF;
    return 1;
}

/* 1 under the roof: a stretch of the road where the level is over every camera. */
static int roofed(float x, float z) {
    return z < 0.0f && x > -300.0f && x < 300.0f;
}

static int sightCalls;
static int sight(void *ctx, const float eye[3], const float at[3]) {
    float d = fabsf(sqrtf(eye[0] * eye[0] + eye[2] * eye[2]) - RADIUS);
    int bad = 0, k;
    (void)ctx;
    sightCalls++;
    if (d <= HALF + 20.0f && eye[1] < 6.0f)
        bad |= G64_PODWATCH_UNDER_ROAD;
    else if (d > HALF - 6.0f && d < HALF + 20.0f && eye[1] < 46.0f)
        bad |= G64_PODWATCH_IN_WALL;
    for (k = 1; k < 16; k++) {
        float f = (float)k / 16.0f, x = eye[0] + (at[0] - eye[0]) * f, y = eye[1] + (at[1] - eye[1]) * f;
        float z = eye[2] + (at[2] - eye[2]) * f, e = fabsf(sqrtf(x * x + z * z) - RADIUS);
        if ((e <= HALF + 14.0f && y < 1.0f) || (e > HALF && e < HALF + 14.0f && y < 40.0f)) {
            bad |= G64_PODWATCH_ROAD;
            break;
        }
    }
    if (roofed(eye[0], eye[2]))
        bad |= G64_PODWATCH_UNDER_LEVEL;
    /* A wall of the level across the road at x 0, on the side of z over 0. */
    if (eye[2] > 0.0f && at[2] > 0.0f && (eye[0] < 0.0f) != (at[0] < 0.0f))
        bad |= G64_PODWATCH_LEVEL;
    return bad;
}

static float angle[16], speed[16];
static int wreckLeft[16];

static void race_at(g64_podwatch_race *r, int frame) {
    int k, j;
    memset(r, 0, sizeof *r);
    r->count = 16;
    r->laps = 3;
    r->phase = frame < 60 ? 2 : 3;
    r->frame = frame;
    r->points = POINTS;
    r->loop = 1;
    for (k = 0; k < 16; k++) {
        g64_podwatch_pod *p = &r->pod[k];
        float a = angle[k], turns = a / (2.0f * PI);
        p->kind = 2;
        p->racer = k;
        p->lap = (int)turns;
        p->seg = (int)((turns - (float)p->lap) * (float)POINTS);
        p->x = cosf(a) * (RADIUS + (float)(k % 4 - 1.5f) * 50.0f), p->y = 10.0f;
        p->z = sinf(a) * (RADIUS + (float)(k % 4 - 1.5f) * 50.0f);
        p->fx = -sinf(a), p->fz = cosf(a);
        p->vx = p->fx * speed[k], p->vz = p->fz * speed[k];
        p->finished = p->lap >= 3;
        p->state = wreckLeft[k] > 40 ? 1 : wreckLeft[k] > 0 ? 2 : (frame + k * 37) % 400 < 30 ? 4 : 0;
    }
    for (k = 0; k < 16; k++) {
        r->pod[k].place = 1;
        for (j = 0; j < 16; j++)
            if (angle[j] > angle[k] || (angle[j] == angle[k] && j < k))
                r->pod[k].place++;
    }
}

int main(void) {
    static const g64_podwatch_world world = {sight, point, NULL};
    g64_podwatch w;
    g64_podwatch_race r;
    g64_podwatch_view v;
    int frame, k, views = 0, never = 0, neverRoof = 0, blocked = 0, away = 0, far = 0, hidden = 0, focusChanges = 0;
    int lastFocus = -1, wreckShown = 0, grid = 1, blockedRun = 0, blockedLongest = 0, used[16] = {0}, pods = 0;
    char text[200];
    g64_podwatch_reset(&w, 12345);
    for (k = 0; k < 16; k++) {
        angle[k] = -(float)(k / 4) * 0.05f;
        speed[k] = 0.0f;
    }
    for (frame = 0; frame < 4200; frame++) {
        for (k = 0; k < 16; k++) {
            speed[k] = frame < 60 ? 0.0f : 40.0f + (float)((k * 7) % 11);
            if (wreckLeft[k] > 0)
                wreckLeft[k]--;
            else
                angle[k] += speed[k] / RADIUS;
        }
        if (frame == 900)
            wreckLeft[5] = 100;
        race_at(&r, frame);
        if (!g64_podwatch_frame(&w, &r, &world, 0, &v)) {
            check(0, "a view for every frame");
            break;
        }
        views++;
        {
            const g64_podwatch_pod *p = &r.pod[v.focus];
            float lx = v.look[0] - v.eye[0], ly = v.look[1] - v.eye[1], lz = v.look[2] - v.eye[2];
            float ax = v.aim[0] - v.eye[0], ay = v.aim[1] - v.eye[1], az = v.aim[2] - v.eye[2];
            float ll = sqrtf(lx * lx + ly * ly + lz * lz), al = sqrtf(ax * ax + ay * ay + az * az);
            float c = ll > 0.0f && al > 0.0f ? (lx * ax + ly * ay + lz * az) / (ll * al) : 1.0f;
            float limit = cosf((float)v.fov * 0.45f * PI / 180.0f);
            away += c < limit;
            far += al > 3500.0f;
            hidden += (p->state & 2) && !(p->state & 1);
            if (v.bad & (G64_PODWATCH_UNDER_ROAD | G64_PODWATCH_IN_WALL))
                never++;
            /* Under the roof every camera is under the level; elsewhere none may be. */
            if ((v.bad & G64_PODWATCH_UNDER_LEVEL) && !roofed(p->x, p->z) && !roofed(v.eye[0], v.eye[2]))
                neverRoof++;
            if ((v.bad & G64_PODWATCH_UNDER_LEVEL) && !roofed(p->x, p->z))
                neverRoof++;
            if (v.bad & (G64_PODWATCH_LEVEL | G64_PODWATCH_ROAD)) {
                blocked++;
                blockedRun++;
                blockedLongest = blockedRun > blockedLongest ? blockedRun : blockedLongest;
            } else {
                blockedRun = 0;
            }
            if (frame < 60)
                grid &= v.shot == G64_PODWATCH_FRONT || v.shot == G64_PODWATCH_SIDE || v.shot == G64_PODWATCH_HIGH;
            if (frame > 900 && frame < 960 && v.focus == 5)
                wreckShown = 1;
            if (v.focus != lastFocus)
                focusChanges++;
            lastFocus = v.focus;
            used[v.focus] = 1;
        }
    }
    for (k = 0; k < 16; k++)
        pods += used[k];
    printf("     %d views, %d cuts, %d changes of the pod, %d pods shown, shots %x, %d sight calls\n", views, w.cuts,
           focusChanges, pods, w.kinds, sightCalls);
    check(views == 4200, "a view for every frame of the race");
    snprintf(text, sizeof text, "%d views from under the road or inside a wall (0)", never);
    check(never == 0, text);
    snprintf(text, sizeof text, "%d views from under the level while the pod is in the open (0)", neverRoof);
    check(neverRoof == 0, text);
    snprintf(text, sizeof text, "%d views that point away from the pod (0)", away);
    check(away == 0, text);
    snprintf(text, sizeof text, "%d views from more than 3,500 units away (0)", far);
    check(far == 0, text);
    snprintf(text, sizeof text, "%d views of a pod that waits to come back (0)", hidden);
    check(hidden == 0, text);
    snprintf(text, sizeof text, "%d views with something in the way, at most %d in a row (under 3%%, at most 9)", blocked,
             blockedLongest);
    check(blocked * 100 < views * 3 && blockedLongest <= 9, text);
    check(focusChanges >= 20 && pods >= 8, "the director shows many pods");
    check((w.kinds & 0xFF) == 0xFF, "every shot is used");
    check(grid, "the countdown is shown from ahead, from the side or from high up");
    check(wreckShown, "a pod that blows up is shown");
    check(w.cuts < views / 20, "a shot lasts a second or more on average");

    /* The watcher's buttons: the next pod in the order of the places, the next shot, and the director's again. */
    {
        int focus, shot, place;
        race_at(&r, frame++);
        g64_podwatch_frame(&w, &r, &world, 0, &v);
        focus = v.focus, place = r.pod[focus].place;
        race_at(&r, frame++);
        g64_podwatch_frame(&w, &r, &world, G64_PODWATCH_NEXT_POD, &v);
        check(v.focus != focus && r.pod[v.focus].place == place % 16 + 1 && w.holdFocus, "a press shows the next pod");
        focus = v.focus;
        for (k = 0; k < 400; k++) {
            race_at(&r, frame++);
            g64_podwatch_frame(&w, &r, &world, 0, &v);
            if (v.focus != focus)
                break;
        }
        check(k == 400, "the chosen pod stays through the next shots");
        race_at(&r, frame++);
        g64_podwatch_frame(&w, &r, &world, G64_PODWATCH_NEXT_SHOT, &v);
        shot = w.holdShot;
        check(shot >= 0 && shot < G64_PODWATCH_SAFE, "a press asks for the next shot");
        race_at(&r, frame++);
        g64_podwatch_frame(&w, &r, &world, G64_PODWATCH_AUTO, &v);
        check(!w.holdFocus && w.holdShot == -1, "a press gives the choices back to the director");
    }
    /* No pod, and a race without a world. */
    memset(&r, 0, sizeof r);
    check(!g64_podwatch_frame(&w, &r, &world, 0, &v), "no view without a pod");
    printf("%s\n", failed ? "FAIL" : "ok: 0 failures");
    return failed != 0;
}
