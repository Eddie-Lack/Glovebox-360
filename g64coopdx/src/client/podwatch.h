/* g64coopdx: the camera director of Glod's watched races (the mode WATCH; docs/podrace/plan.md). A watched race has
   16 computer racers and no player's pod. Each machine shows it with its own cameras: the director picks a pod and a
   shot, and changes both every few seconds. It reads the race and writes nothing into the game, so it is outside the
   game's state and its hash.

   The director is pure: the race comes in as plain numbers, and the world through two callbacks. tests/net/
   podwatch_test.c tests it without the game. */
#ifndef G64_PODWATCH_H
#define G64_PODWATCH_H

#include <stdint.h>

#define G64_PODWATCH_PODS 16

/* A pod as the game gives it (G64PodWatchPod in weemitt's g64pod.h, the same layout). */
typedef struct {
    int32_t kind, racer, place, lap, finished;
    int32_t state; /* bits: 1 wrecked, 2 waits to come back, 4 boosts */
    int32_t seg;
    float x, y, z, fx, fz, vx, vz;
} g64_podwatch_pod;

/* The race (G64PodWatchInfo): phase 2 is the countdown, 3 the race, 4 its end. */
typedef struct {
    int32_t count, laps, phase, frame, points, loop;
    g64_podwatch_pod pod[G64_PODWATCH_PODS];
} g64_podwatch_race;

/* The world. sight gives what is wrong with a camera at eye that shows the point at, as bits (0 for a good place).
   point gives the road's point k (x, y, z, half width) and 1, or 0 past the last point. */
#define G64_PODWATCH_UNDER_ROAD 1
#define G64_PODWATCH_UNDER_LEVEL 2
#define G64_PODWATCH_LEVEL 4
#define G64_PODWATCH_ROAD 8
#define G64_PODWATCH_IN_WALL 16
/* A camera with one of these is never used. The others (something between the camera and the pod) may last a few
   frames before the director cuts away. */
#define G64_PODWATCH_NEVER (G64_PODWATCH_UNDER_ROAD | G64_PODWATCH_UNDER_LEVEL | G64_PODWATCH_IN_WALL)
typedef struct {
    int (*sight)(void *ctx, const float eye[3], const float at[3]);
    int (*point)(void *ctx, int k, float out[4]);
    void *ctx;
} g64_podwatch_world;

/* The shots. */
enum {
    G64_PODWATCH_CHASE,   /* behind and above the pod, as a driver sees it */
    G64_PODWATCH_LOW,     /* low behind the cockpit */
    G64_PODWATCH_ONBOARD, /* over the pilot, toward the engines */
    G64_PODWATCH_FRONT,   /* ahead of the engines, looking back at the pod and the pods behind it */
    G64_PODWATCH_SIDE,    /* beside the pod */
    G64_PODWATCH_HIGH,    /* high behind the pod: the pack */
    G64_PODWATCH_ARCH,    /* a fixed camera under an arch ahead, which turns with the pod */
    G64_PODWATCH_BANK,    /* a fixed camera beside the road ahead, which turns with the pod */
    G64_PODWATCH_SAFE,    /* over the pod: the stand-in when no other camera has a good place */
    G64_PODWATCH_SHOTS
};

/* The buttons of a watcher: the next pod, the next shot, and back to the director's own choices. */
#define G64_PODWATCH_NEXT_POD 1
#define G64_PODWATCH_NEXT_SHOT 2
#define G64_PODWATCH_AUTO 4

/* The view of a frame: the camera's place, the point it looks at, the point it shows (the pod, or its engines), the
   field of view in degrees, the pod and the shot, and what sight said of it. */
typedef struct {
    float eye[3], look[3], aim[3];
    int fov, focus, shot, bad;
} g64_podwatch_view;

typedef struct {
    int have;             /* 1 once a shot is chosen */
    int frame;            /* the race's frame of the last call */
    int focus, shot;
    int since, length;    /* frames in this shot, and the frames it is planned to last */
    int badFor;           /* frames in a row with something between the camera and the pod */
    int side;             /* the shot's side: 1 or -1 */
    float reach;          /* a side shot's distance */
    float cam[3], way[2]; /* a fixed camera's place, and the road's way there */
    float face[2];        /* the pod's facing, smoothed */
    int holdFocus;        /* 1 after the watcher chose a pod */
    int holdShot;         /* the watcher's shot, or -1 */
    int state[G64_PODWATCH_PODS]; /* 1 for a wrecked pod whose wreck was shown */
    int recent[3];        /* the last pods shown */
    uint32_t rng;
    int cuts, kinds;      /* for tests: the cuts so far, and the shots used as bits */
} g64_podwatch;

void g64_podwatch_reset(g64_podwatch *w, uint32_t seed);
/* One view. pressed holds the watcher's buttons that went down since the last call. Returns 0 when the race has no
   pod to show. */
int g64_podwatch_frame(g64_podwatch *w, const g64_podwatch_race *r, const g64_podwatch_world *world, unsigned pressed,
                       g64_podwatch_view *out);

#endif
