/* Non-stop's portraits: a short flyover of each level over its door in the super-wayroom (docs/non-stop.md, "The
 * portraits' flyovers").
 *
 * Each machine draws them on its own, in the view draw. A level's state is built on this machine from the state right
 * after power-on (the client's boot state, from the player's own ROM): the level starts, runs a few frames without
 * input, and is kept as a savestate. It never runs again and is never sent. A flyover's picture is that state drawn
 * from a camera that tours the level's main places. The engine's state is saved before and loaded again after: the game's state
 * doesn't change.
 *
 * The pure functions (the path, the camera, the pick) need no game. g64_flyover_render needs the engine. */
#ifndef G64_FLYOVER_H
#define G64_FLYOVER_H

#include "../../weemitt/bruteforce/engine/engine.h"

/* The most level states kept at once. One more drops the one used longest ago. */
#define G64_FLYOVER_STATES 6
/* The most portraits that play live at once: the nearest in the picture. */
#define G64_FLYOVER_LIVE 3
/* A portrait farther from the camera than this plays no flyover. */
#define G64_FLYOVER_FAR 1500.0f
/* The frames a level runs without input after its start, before its state is kept. */
#define G64_FLYOVER_SETTLE 90
/* The most places of a level that its path goes round. */
#define G64_FLYOVER_POINTS 64

/* A flyover's path: a tour of the level's main places. The camera stays a few seconds at each one and circles it
   slowly, close and a little high: a level's fog hides what is far. Then it cuts to the next place. */
#define G64_FLYOVER_STOPS 8
/* Places closer than this to a place already on the tour are left out. */
#define G64_FLYOVER_APART 400.0f
/* Seconds at each place. */
#define G64_FLYOVER_STAY 5.0f
typedef struct {
    float stop[G64_FLYOVER_STOPS][3]; /* the places, the glove's start first */
    int stops;                        /* how many; at least 1 */
} g64_flyover_path;

/* The path through n places of a level: the glove's start first, then its gates and exits (G64LevelPoints). The
   tour goes from each place to the nearest one not yet seen. */
void g64_flyover_path_of(const float (*pts)[3], int n, g64_flyover_path *p);
/* Where the camera is at a time on the path, and where it looks. */
void g64_flyover_camera(const g64_flyover_path *p, double seconds, float eye[3], float look[3]);
/* The portraits that play live: of the n with seen[i] set, the at most max nearest (by depth) within
   G64_FLYOVER_FAR, in out. Returns how many. */
int g64_flyover_pick(const int *seen, const float *depth, int n, int max, int *out);

typedef struct g64_flyover g64_flyover;
/* boot is the state right after power-on; it must stay while the flyovers do. NULL when out of memory. */
g64_flyover *g64_flyover_new(Engine *e, const void *boot);
void g64_flyover_free(g64_flyover *f);

/* Called with the job's level's state in the engine, drawn from the flyover's camera: its display-list tasks
   (weemitt's PortFrameTask), count of them. */
typedef void (*g64_flyover_draw_fn)(void *ctx, int job, const void *tasks, int count);
/* Draws the flyover of levels[k] for each of n jobs at a time in seconds, with fn. The engine may hold any state: it
   is saved first and loaded again at the end. A level without a state is built first, at most builds of them in
   one call; the others wait. Returns the number of jobs drawn. */
int g64_flyover_render(g64_flyover *f, const int *levels, int n, double seconds, int builds, g64_flyover_draw_fn fn,
                       void *ctx);
/* The level states kept now, their bytes, and the builds so far. */
int g64_flyover_states(const g64_flyover *f, unsigned long *bytes, int *builds);

#endif
