/* Non-stop's portraits' flyovers (flyover.h). */
#include "flyover.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* weemitt's port and game (weemitt/src/port/frame.h, g64camera.c, g64nonstop.h). */
typedef struct {
    unsigned int addr;
    unsigned int size;
    int sprite2d;
} fly_task;
void port_game_start_level(int level);
int port_game_draw_view(void *tasks, int max);
void G64SetViewCameraAt(const float pos[3], const float target[3]);
void G64MenuBackdropView(void);
int G64LevelPoints(float (*pos)[3], int max);
/* weemitt's renderer (src/gfx/gfx.h). */
void gfx_hud_hold(int on);

#define TASKS 16
/* The camera's distance from a place as it arrives and as it leaves, its height over it, how far it turns round it
   in one stay, and the height of the point it looks at. */
#define NEAR_FROM 460.0f
#define NEAR_TO 340.0f
#define RISE 190.0f
#define TURN 0.9f
#define AIM 40.0f

void g64_flyover_path_of(const float (*pts)[3], int n, g64_flyover_path *p) {
    float kept[G64_FLYOVER_POINTS][3];
    int used[G64_FLYOVER_POINTS];
    int k, j, m = 0;
    memset(p, 0, sizeof *p);
    p->stops = 1;
    if (n <= 0)
        return;
    if (n > G64_FLYOVER_POINTS)
        n = G64_FLYOVER_POINTS;
    /* The places far enough from those kept before them. */
    for (k = 0; k < n; k++) {
        int near = 0;
        for (j = 0; j < m && !near; j++) {
            float dx = pts[k][0] - kept[j][0], dy = pts[k][1] - kept[j][1], dz = pts[k][2] - kept[j][2];
            near = dx * dx + dy * dy + dz * dz < G64_FLYOVER_APART * G64_FLYOVER_APART;
        }
        if (!near) {
            memcpy(kept[m], pts[k], sizeof kept[m]);
            used[m++] = 0;
        }
    }
    /* From the start, the nearest place not yet on the tour, until the tour is full. */
    memcpy(p->stop[0], kept[0], sizeof p->stop[0]);
    used[0] = 1;
    for (p->stops = 1; p->stops < G64_FLYOVER_STOPS && p->stops < m; p->stops++) {
        const float *from = p->stop[p->stops - 1];
        int best = -1;
        float bestD = 0.0f;
        for (j = 1; j < m; j++) {
            float dx = kept[j][0] - from[0], dy = kept[j][1] - from[1], dz = kept[j][2] - from[2];
            float d = dx * dx + dy * dy + dz * dz;
            if (!used[j] && (best < 0 || d < bestD)) {
                best = j;
                bestD = d;
            }
        }
        used[best] = 1;
        memcpy(p->stop[p->stops], kept[best], sizeof p->stop[0]);
    }
}

void g64_flyover_camera(const g64_flyover_path *p, double seconds, float eye[3], float look[3]) {
    int n = p->stops > 0 ? p->stops : 1;
    double stays = seconds / G64_FLYOVER_STAY;
    int k = (int)fmod(floor(stays), (double)n);
    float u = (float)(stays - floor(stays));
    const float *at = p->stop[k];
    /* Each place is seen from its own side: the stays' angles are far apart. */
    float a = 2.4f * (float)k + TURN * u;
    float r = NEAR_FROM + (NEAR_TO - NEAR_FROM) * u;
    eye[0] = at[0] - r * sinf(a);
    eye[1] = at[1] + RISE;
    eye[2] = at[2] - r * cosf(a);
    look[0] = at[0];
    look[1] = at[1] + AIM;
    look[2] = at[2];
}

int g64_flyover_pick(const int *seen, const float *depth, int n, int max, int *out) {
    int i, k, count = 0;
    for (i = 0; i < n; i++) {
        if (!seen[i] || depth[i] > G64_FLYOVER_FAR)
            continue;
        /* An insertion by depth; the list keeps the max nearest. */
        for (k = count; k > 0 && depth[out[k - 1]] > depth[i]; k--)
            if (k < max)
                out[k] = out[k - 1];
        if (k < max) {
            out[k] = i;
            if (count < max)
                count++;
        }
    }
    return count;
}

typedef struct {
    int level; /* -1 for an empty slot */
    unsigned char *state;
    size_t used;
    unsigned long usedAt;
    g64_flyover_path path;
} fly_state;

struct g64_flyover {
    Engine *e;
    const void *boot;
    unsigned char *back; /* the engine's state while the flyovers draw */
    unsigned char *work; /* a level's state while it is built */
    fly_state s[G64_FLYOVER_STATES];
    unsigned long clock;
    int builds;
};

g64_flyover *g64_flyover_new(Engine *e, const void *boot) {
    g64_flyover *f = calloc(1, sizeof *f);
    int k;
    if (!f)
        return NULL;
    f->e = e;
    f->boot = boot;
    f->back = malloc(engine_state_size(e));
    f->work = malloc(engine_state_size(e));
    if (!f->back || !f->work) {
        g64_flyover_free(f);
        return NULL;
    }
    /* A buffer that never held a state: engine_save copies all of it the first time. */
    memset(f->back, 0, ENGINE_STATE_HEADER);
    memset(f->work, 0, ENGINE_STATE_HEADER);
    for (k = 0; k < G64_FLYOVER_STATES; k++)
        f->s[k].level = -1;
    return f;
}

void g64_flyover_free(g64_flyover *f) {
    int k;
    if (!f)
        return;
    for (k = 0; k < G64_FLYOVER_STATES; k++)
        free(f->s[k].state);
    free(f->back);
    free(f->work);
    free(f);
}

/* Builds level's state into a slot: the one that is empty, or the one used longest ago. The engine's state is
   lost: the caller loads it again. */
static fly_state *build(g64_flyover *f, int level) {
    static const EngineInput none = {0, 0, 0};
    float pts[G64_FLYOVER_POINTS][3];
    fly_state *s = &f->s[0];
    unsigned char *kept;
    int k, n;
    for (k = 1; k < G64_FLYOVER_STATES; k++)
        if (s->level >= 0 && (f->s[k].level < 0 || f->s[k].usedAt < s->usedAt))
            s = &f->s[k];
    free(s->state);
    memset(s, 0, sizeof *s);
    s->level = -1;
    if (engine_load(f->e, f->boot) != 0)
        return NULL;
    port_game_start_level(level);
    for (k = 0; k < G64_FLYOVER_SETTLE; k++)
        engine_step(f->e, &none);
    n = G64LevelPoints(pts, G64_FLYOVER_POINTS);
    g64_flyover_path_of((const float(*)[3])pts, n, &s->path);
    s->used = engine_save(f->e, f->work);
    kept = malloc(s->used);
    if (!kept)
        return NULL;
    memcpy(kept, f->work, s->used);
    s->state = kept;
    s->level = level;
    f->builds++;
    return s;
}

int g64_flyover_render(g64_flyover *f, const int *levels, int n, double seconds, int builds, g64_flyover_draw_fn fn,
                       void *ctx) {
    fly_task tasks[TASKS];
    int j, k, drawn = 0;
    if (!f || n <= 0)
        return 0;
    engine_save(f->e, f->back);
    gfx_hud_hold(1);
    for (j = 0; j < n; j++) {
        fly_state *s = NULL;
        float eye[3], look[3];
        int count;
        for (k = 0; k < G64_FLYOVER_STATES && !s; k++)
            if (f->s[k].level == levels[j] && f->s[k].state)
                s = &f->s[k];
        if (!s) {
            if (builds <= 0 || levels[j] < 0)
                continue;
            builds--;
            if ((s = build(f, levels[j])) == NULL)
                continue;
        }
        s->usedAt = ++f->clock;
        if (engine_load(f->e, s->state) != 0)
            continue;
        g64_flyover_camera(&s->path, seconds, eye, look);
        G64SetViewCameraAt(eye, look);
        G64MenuBackdropView();
        count = port_game_draw_view(tasks, TASKS);
        if (count > 0) {
            fn(ctx, j, tasks, count);
            drawn++;
        }
    }
    engine_load(f->e, f->back);
    gfx_hud_hold(0);
    return drawn;
}

int g64_flyover_states(const g64_flyover *f, unsigned long *bytes, int *builds) {
    int k, n = 0;
    *bytes = 0;
    *builds = f ? f->builds : 0;
    for (k = 0; f && k < G64_FLYOVER_STATES; k++)
        if (f->s[k].level >= 0) {
            n++;
            *bytes += (unsigned long)f->s[k].used;
        }
    return n;
}
