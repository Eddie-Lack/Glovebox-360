/* The hunter's steering without the game (weemitt/src/game/g64huntersteer.h): walking a path behind its end, the
 * ring's oldest place, getting on a path, leading a moving target, the line of sight's triangle test, and the choice
 * of a target. make hunter-unit runs it; make test does too. */
#include <stdio.h>

#include "../../weemitt/src/game/g64huntersteer.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static G64HVec vec(float x, float y, float z) {
    G64HVec v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static int near(float a, float b) {
    return a - b < 0.001f && b - a < 0.001f;
}

#define SIZE 64

/* A path along x, one unit a frame, len places long. */
static void straight(G64HVec *ring, int len) {
    int i;
    for (i = 0; i < len; i++)
        ring[i % SIZE] = vec((float)i, 0, 0);
}

static void follow(void) {
    G64HVec ring[SIZE], pos = vec(0, 0, 0);
    int cursor = 0, i;
    float walked;
    straight(ring, 40);
    /* Three units a frame, never past place 30. */
    for (i = 0; i < 5; i++)
        walked = g64h_follow(&pos, ring, SIZE, 40, &cursor, 30, 3.0f);
    check(near(pos.x, 15) && cursor == 16 && near(walked, 3), "follow: 3 a frame along the path for 5 frames");
    for (i = 0; i < 10; i++)
        walked = g64h_follow(&pos, ring, SIZE, 40, &cursor, 30, 3.0f);
    check(near(pos.x, 30) && cursor == 30 && near(walked, 0), "follow: it stops at its limit, the delay behind the end");
    /* The path's end moves on: the limit with it. */
    walked = g64h_follow(&pos, ring, SIZE, 40, &cursor, 32, 3.0f);
    check(near(pos.x, 32) && cursor == 32 && near(walked, 2), "follow: it walks on when the limit moves on");
    /* A cursor the ring no longer holds goes to its oldest place. */
    straight(ring, 200);
    cursor = 10;
    pos = vec(10, 0, 0);
    g64h_follow(&pos, ring, SIZE, 200, &cursor, 199, 1.0f);
    check(g64h_oldest(SIZE, 200) == 136 && cursor == 136 && near(pos.x, 11),
          "follow: an old cursor goes to the ring's oldest place, and the hunter heads there");
    pos = vec(5, 0, 0);
    cursor = 0;
    check(near(g64h_follow(&pos, ring, SIZE, 0, &cursor, 10, 3.0f), 0) && near(pos.x, 5),
          "follow: an empty path moves nothing");
}

static void nearest(void) {
    G64HVec ring[SIZE], at = vec(20.2f, 3, 0);
    straight(ring, 50);
    check(g64h_nearest(ring, SIZE, 50, 0, &at, 10) == 20, "nearest: the nearest place within reach");
    at = vec(20, 50, 0);
    check(g64h_nearest(ring, SIZE, 50, 0, &at, 10) == -1, "nearest: none within reach");
    at = vec(5, 0, 0);
    check(g64h_nearest(ring, SIZE, 50, 30, &at, 100) == 30, "nearest: only from a place on");
}

static void lead(void) {
    G64HVec hunter = vec(0, 0, 0), target = vec(100, 5, 0), vel = vec(0, 0, 2), aim;
    aim = g64h_lead(&hunter, &target, &vel, 10.0f, 30);
    check(aim.x == 100 && aim.y == 5 && aim.z > 20 && aim.z < 21, "lead: a target 100 away at 2 a frame, 20 ahead");
    vel = vec(0, 0, 0);
    aim = g64h_lead(&hunter, &target, &vel, 10.0f, 30);
    check(aim.x == 100 && aim.z == 0, "lead: a target that stands is its own place");
    vel = vec(0, 0, 5);
    aim = g64h_lead(&hunter, &target, &vel, 1.0f, 30);
    check(near(aim.z, 150), "lead: never more than the most frames ahead");
}

static void sight(void) {
    G64HVec v0 = vec(10, -10, -10), v1 = vec(10, -10, 10), v2 = vec(10, 10, 0);
    G64HVec a = vec(0, 0, 0), b = vec(20, 0, 0), c = vec(5, 0, 0), d = vec(20, 50, 0);
    check(g64h_segment_hits(&a, &b, &v0, &v1, &v2), "sight: a wall across the line blocks it");
    check(g64h_segment_hits(&b, &a, &v0, &v1, &v2), "sight: from its other side too");
    check(!g64h_segment_hits(&a, &c, &v0, &v1, &v2), "sight: a wall beyond the target doesn't");
    check(!g64h_segment_hits(&a, &d, &v0, &v1, &v2), "sight: a line past the wall's edge doesn't");
    v2 = vec(10, -10, 0);
    check(!g64h_segment_hits(&a, &b, &v0, &v1, &v2), "sight: a flat triangle the line runs along doesn't");
    c = vec(10, 0, 30);
    check(g64h_segment_near2d(&a, &b, &c, 31) && !g64h_segment_near2d(&a, &b, &c, 29),
          "sight: the cheap test of a mesh's reach along x and z");
}

static void choose(void) {
    G64HVec hunter = vec(0, 0, 0), players[3];
    players[0] = vec(100, 0, 0);
    players[1] = vec(85, 0, 0);
    players[2] = vec(10, 0, 0);
    check(g64h_choose(&hunter, players, 3, 7, -1) == 2, "choose: the nearest player");
    check(g64h_choose(&hunter, players, 3, 3, -1) == 1, "choose: only players in play");
    check(g64h_choose(&hunter, players, 3, 3, 0) == 0, "choose: the target stays when another is nearer by less than a quarter");
    players[1] = vec(70, 0, 0);
    check(g64h_choose(&hunter, players, 3, 3, 0) == 1, "choose: the target changes for one nearer by more");
    check(g64h_choose(&hunter, players, 3, 0, 0) == -1, "choose: none in play");
}

static void toward(void) {
    G64HVec pos = vec(0, 0, 0), goal = vec(3, 40, 4);
    float moved = g64h_toward(&pos, &goal, 2.5f, 1);
    check(near(pos.x, 1.5f) && near(pos.z, 2) && pos.y == 0 && near(moved, 2.5f), "toward: flat, along x and z only");
    moved = g64h_toward(&pos, &goal, 100, 0);
    check(pos.x == 3 && pos.y == 40 && pos.z == 4, "toward: it stops on its goal");
}

int main(void) {
    follow();
    nearest();
    lead();
    sight();
    choose();
    toward();
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
