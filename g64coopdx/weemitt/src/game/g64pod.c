/* g64coopdx: Glod, a pod racing game mode (g64pod.h; docs/podrace/plan.md in the repository around this copy of
   weemitt). Each player drives a pod. The players' gloves are parked for the race (G64ForgePark) and their balls too
   (G64ParkAllBalls). The pods move by the pure physics of g64podphys.h, against the level's collision.

   The race's state is one static block of 4-byte words, S, in the game's globals: it is in the savestate, and
   G64PodHash walks it. The pods' vertices are on the game's heap. The chase camera is each machine's own view
   (G64PodView): it reads S and writes nothing. */
#include <stddef.h>
#include <string.h>
PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "game.h"
#include "jalloc.h"
#include "hand.h"
#include "ball.h"
#include "maths.h"
#include "display.h"
#include "actor.h"
#include "camera.h"
#include "collision.h"
#include "platform.h"
#include "water.h"
#include "enums.h"
#include "g64players.h"
#include "g64forge.h"
#include "g64pod.h"
#include "g64podphys.h"

#define B_A 0x8000
#define B_B 0x4000
#define B_Z 0x2000
#define B_START 0x1000
#define B_L 0x0020
#define B_R 0x0010
#define B_CU 0x0008
#define B_CD 0x0004
#define B_CL 0x0002
#define B_CR 0x0001

#define PODS G64_POD_MAX
#define COUNTDOWN 60       /* frames of the countdown: 3 seconds */
#define WAIT_MAX 200       /* frames to wait for the gloves to park */
#define SAFE_EVERY 10      /* frames between the places a pod may come back to */
#define RESPAWN_FRAMES 40  /* a fall: 2 seconds */
#define WRECK_FRAMES 60    /* an explosion: 3 seconds */
#define FALL_DEPTH 600.0f  /* below the last ground: out */
#define AIR_OUT 100        /* frames in the air with no ground under the pod: out */
#define GRID_SIDE 40.0f    /* the grid's places: four across */
#define GRID_BACK 70.0f
#define GRID_TRIES 4       /* a place over no ground moves toward the grid's front in this many steps */
#define ENGINE_AHEAD 70.0f /* the engines pull ahead of the cockpit */
#define ENGINE_SIDE 18.0f
#define WRECK_WEAR 60.0f   /* each engine's wear after an explosion */

/* One pod. */
typedef struct {
    s32 kind;     /* 0 none, 1 a player's */
    s32 player;   /* the player's number */
    s32 stats[G64PP_STATS];
    G64PPBody body;
    s32 respawn;  /* frames until the pod comes back; 0 while it races */
    s32 wrecked;  /* 1 while it waits after an explosion */
    f32 safe[5];  /* a place the pod may come back to: x, y, z, fx, fz */
    s32 safeAge;
    f32 eng[2][3]; /* the engines' drawn places, which trail the cockpit */
    s32 color;
    s32 lookBack; /* C-down held */
    f32 dist;     /* the way driven, for tests */
} Pod;

typedef struct {
    s32 used, on;
    s32 phase;
    s32 level;    /* the level the race runs in */
    s32 laps, wantLaps;
    s32 frame;    /* frames since the race began to wait */
    s32 clock;    /* frames since the start */
    s32 count;    /* pods */
    u32 parked;   /* the players parked by the mode */
    f32 gridX, gridY, gridZ, gridFx, gridFz;
    s32 raced, respawns;
    f32 hardest;
    Pod pod[PODS];
} PodState;

static PodState S;
typedef char g64pod_words[sizeof(PodState) % 4 == 0 ? 1 : -1];

/* On the heap: the pods' shapes. */
static PTR32(Vtx) shapeVtx;

/* Each pod's colors: the cockpit's and the engines'. M1 has one look for every pod, in the players' colors. */
static const u32 podColors[PODS][2] = {
    {0xF4F4F0, 0xD83030}, {0xF4F4F0, 0x3060D8}, {0xF4F4F0, 0x30B040}, {0xF4F4F0, 0xE8C020},
    {0xF4F4F0, 0xB040C0}, {0xF4F4F0, 0x30C0C0}, {0xF4F4F0, 0xF08020}, {0xF4F4F0, 0x808080},
    {0x303030, 0xD83030}, {0x303030, 0x3060D8}, {0x303030, 0x30B040}, {0x303030, 0xE8C020},
    {0x303030, 0xB040C0}, {0x303030, 0x30C0C0}, {0x303030, 0xF08020}, {0x303030, 0xF4F4F0}};

/* ---- The world: the level's ground and walls */

/* The highest floor at (x, z) that is not over top, or the water over it. */
static float world_ground(void *ctx, float x, float z, float top, int32_t *water) {
    Vec3 p, *floor;
    Platform *plat;
    Water *w;
    f32 a, y = G64PP_NO_GROUND;
    (void)ctx;
    *water = 0;
    p.x = x, p.y = top, p.z = z;
    a = Altitude(&p, &floor, &plat, NULL);
    if (a >= 0.0f)
        y = top - a;
    for (w = waterList.head.next; w != &waterList.head && w != NULL; w = w->next)
        if (x >= w->box.pos.x && x <= w->box.pos.x + w->box.size.x && z >= w->box.pos.z
            && z <= w->box.pos.z + w->box.size.z && w->height <= top && w->height > y) {
            y = w->height;
            *water = 1;
        }
    return y;
}

/* 1 when a point on a face's plane is inside the face: the projection that AltitudeCheckPlane uses. */
static s32 face_holds(const CollFace *f, const Vec3 *p) {
    f32 u0 = (&p->x)[f->axis[0]] - (&f->edgeStart[0].x)[f->axis[0]];
    f32 v0 = (&p->x)[f->axis[1]] - (&f->edgeStart[0].x)[f->axis[1]];
    f32 alpha, beta = -1.0f, den;
    if (f->proj[0] == 0.0f) {
        if (f->proj[1] == 0.0f || f->proj[2] == 0.0f)
            return 0;
        alpha = u0 / f->proj[1];
        if (alpha >= -0.001f && alpha <= 1.001f)
            beta = (v0 - alpha * f->proj[3]) / f->proj[2];
    } else {
        den = f->proj[3] * f->proj[0] - f->proj[1] * f->proj[2];
        if (den == 0.0f)
            return 0;
        alpha = (v0 * f->proj[0] - u0 * f->proj[2]) / den;
        if (alpha >= -0.001f && alpha <= 1.001f)
            beta = (u0 - alpha * f->proj[1]) / f->proj[0];
    }
    return alpha >= -0.001f && alpha <= 1.001f && !(beta < -0.001f) && !(beta + alpha > 1.001f);
}

/* The nearest wall face the path crosses: a face whose normal is not mostly up. *t is the part of the path before
   it; *best the face. */
static void sweep_faces(CollFace *faces, u32 count, const Vec3 *a, const Vec3 *d, f32 *t, CollFace **best) {
    u32 k;
    for (k = 0; k < count; k++) {
        CollFace *f = &faces[k];
        f32 along = f->plane.x * d->x + f->plane.y * d->y + f->plane.z * d->z;
        f32 at, u;
        Vec3 p;
        if (f->plane.y >= 0.7f || f->plane.y <= -0.7f || (along > -0.0001f && along < 0.0001f))
            continue;
        at = f->plane.x * a->x + f->plane.y * a->y + f->plane.z * a->z + f->plane.d;
        u = -at / along;
        if (!(u >= 0.0f && u < *t))
            continue;
        p.x = a->x + d->x * u;
        p.y = a->y + d->y * u;
        p.z = a->z + d->z * u;
        if (face_holds(f, &p)) {
            *t = u;
            *best = f;
        }
    }
}

static s32 sweep_near(const Vec3 *c, f32 r, const Vec3 *a, const Vec3 *d, f32 len2) {
    f32 u = 0.0f, x, y, z;
    if (len2 > 0.0f) {
        u = ((c->x - a->x) * d->x + (c->y - a->y) * d->y + (c->z - a->z) * d->z) / len2;
        u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    }
    x = a->x + d->x * u - c->x;
    y = a->y + d->y * u - c->y;
    z = a->z + d->z * u - c->z;
    return x * x + y * y + z * z <= r * r;
}

static int32_t world_sweep(void *ctx, const float from[3], const float to[3], float hit[3], float *nx, float *nz) {
    Vec3 a, d;
    Actor *act;
    Platform *plat;
    CollFace *best = NULL;
    f32 t = 1.0f, len2, fl;
    (void)ctx;
    a.x = from[0], a.y = from[1], a.z = from[2];
    d.x = to[0] - from[0], d.y = to[1] - from[1], d.z = to[2] - from[2];
    len2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (!(len2 > 0.0f && len2 < 4.0e8f))
        return 0;
    for (act = collisionList.head.collNext; act != &collisionList.head; act = act->collNext)
        if (sweep_near(&act->pos, act->radius, &a, &d, len2))
            sweep_faces(act->faces, act->inst->obj->mesh->numFaces, &a, &d, &t, &best);
    for (plat = platformList.head.next; plat != &platformList.head; plat = plat->next)
        if (!(plat->flags & 0x84) && sweep_near(&plat->actor.pos, plat->actor.radius, &a, &d, len2))
            sweep_faces(plat->actor.faces, plat->actor.inst->obj->mesh->numFaces, &a, &d, &t, &best);
    if (best == NULL)
        return 0;
    hit[0] = a.x + d.x * t, hit[1] = a.y + d.y * t, hit[2] = a.z + d.z * t;
    /* The normal, flat, toward the side the path came from. */
    *nx = best->plane.x, *nz = best->plane.z;
    if (*nx * d.x + *nz * d.z > 0.0f)
        *nx = -*nx, *nz = -*nz;
    fl = g64pp_sqrt(*nx * *nx + *nz * *nz);
    if (fl < 0.01f)
        return 0;
    *nx /= fl, *nz /= fl;
    return 1;
}

static G64PPWorld the_world(void) {
    G64PPWorld w;
    w.ground = world_ground;
    w.sweep = world_sweep;
    w.ctx = NULL;
    return w;
}

/* ---- What a script sets and reads */

void G64SetPod(s32 on, s32 laps) {
    if (!on) {
        S.on = 0;
        return;
    }
    if (laps < 1 || laps > 9)
        return;
    S.used = 1;
    S.on = 1;
    S.wantLaps = laps;
}

s32 G64PodRunning(void) {
    return S.on && S.phase != G64_POD_OFF && S.level == gameInfo.level;
}

s32 G64PodPhase(void) {
    return G64PodRunning() ? S.phase : G64_POD_OFF;
}

static Pod *pod_of(s32 player) {
    s32 k;
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind == 1 && S.pod[k].player == player)
            return &S.pod[k];
    return NULL;
}

s32 G64PodState(s32 player, f32 *x, f32 *y, f32 *z, f32 *fx, f32 *fz, f32 *speed) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    if (p == NULL)
        return 0;
    *x = p->body.x, *y = p->body.y, *z = p->body.z;
    *fx = p->body.fx, *fz = p->body.fz;
    *speed = g64pp_flat_speed(&p->body);
    return 1 + (p->respawn > 0);
}

s32 G64PodEngines(s32 player, f32 heat[2], f32 wear[2], s32 *fire) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    if (p == NULL)
        return 0;
    heat[0] = p->body.heat[0], heat[1] = p->body.heat[1];
    wear[0] = p->body.wear[0], wear[1] = p->body.wear[1];
    *fire = (p->body.fire[0] ? 1 : 0) | (p->body.fire[1] ? 2 : 0);
    return 1;
}

/* ---- The race */

/* The gloves come back where their pods are, and the balls with them. */
static void stop_race(void) {
    s32 k;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        if (p->kind == 1 && ((S.parked >> p->player) & 1) && G64ForgeParked(p->player))
            G64ForgeUnpark(p->player, p->body.x, p->body.y + 20.0f, p->body.z);
    }
    G64UnparkAllBalls();
    S.parked = 0;
    S.phase = G64_POD_OFF;
    S.count = 0;
    memset(S.pod, 0, sizeof S.pod);
}

/* The grid: from the first player's glove, facing away from that player's camera. */
static void take_grid(void) {
    f32 fx = hand.pos.x - camera.pos.x, fz = hand.pos.z - camera.pos.z, len = g64pp_sqrt(fx * fx + fz * fz);
    S.gridX = hand.pos.x;
    S.gridY = hand.pos.y;
    S.gridZ = hand.pos.z;
    S.gridFx = len > 0.01f ? fx / len : 0.0f;
    S.gridFz = len > 0.01f ? fz / len : 1.0f;
}

static void place_pod(Pod *p, s32 slot) {
    G64PPWorld w = the_world();
    f32 side = ((f32)(slot % 4) - 1.5f) * GRID_SIDE, back = (f32)(slot / 4) * GRID_BACK;
    f32 x = S.gridX, z = S.gridZ, y = S.gridY;
    int32_t water;
    s32 t;
    /* A place with no ground under it moves toward the grid's front. The last try is the front's own place. */
    for (t = GRID_TRIES; t >= 0; t--) {
        f32 k = (f32)t / (f32)GRID_TRIES, g;
        f32 tx = S.gridX + (-S.gridFx * back - S.gridFz * side) * k;
        f32 tz = S.gridZ + (-S.gridFz * back + S.gridFx * side) * k;
        g = w.ground(w.ctx, tx, tz, S.gridY + 60.0f, &water);
        if (g > G64PP_NO_GROUND || t == 0) {
            x = tx, z = tz;
            if (g > G64PP_NO_GROUND)
                y = g;
            break;
        }
    }
    g64pp_place(&p->body, x, y + G64PP_HOVER, z, S.gridFx, S.gridFz);
    p->safe[0] = p->body.x, p->safe[1] = p->body.y, p->safe[2] = p->body.z;
    p->safe[3] = p->body.fx, p->safe[4] = p->body.fz;
    p->eng[0][0] = p->eng[1][0] = x + S.gridFx * ENGINE_AHEAD;
    p->eng[0][1] = p->eng[1][1] = p->body.y;
    p->eng[0][2] = p->eng[1][2] = z + S.gridFz * ENGINE_AHEAD;
}

static void start_grid(s32 players) {
    s32 p, k;
    S.count = 0;
    memset(S.pod, 0, sizeof S.pod);
    for (p = 0; p < players && S.count < PODS; p++) {
        Pod *pod;
        if (!G64HasPlayer(p))
            continue;
        pod = &S.pod[S.count];
        pod->kind = 1;
        pod->player = p;
        pod->color = p % PODS;
        for (k = 0; k < G64PP_STATS; k++)
            pod->stats[k] = 100;
        place_pod(pod, S.count);
        S.count++;
    }
    S.phase = G64_POD_GRID;
    S.clock = 0;
    S.laps = S.wantLaps;
}

static G64PPInput pod_input(u16 b, s8 x, s8 y) {
    G64PPInput in;
    in.stickX = x;
    in.stickY = y;
    in.throttle = (b & B_A) != 0;
    in.brake = (b & B_B) != 0;
    in.slide = (b & B_Z) != 0;
    in.repair = (b & B_R) != 0;
    in.rollLeft = (b & B_CL) != 0;
    in.rollRight = (b & B_CR) != 0;
    return in;
}

/* A pod comes back at its safe place, at rest. */
static void respawn(Pod *p) {
    f32 heat0 = 0.0f, wear0 = p->wrecked ? WRECK_WEAR : p->body.wear[0], wear1 = p->wrecked ? WRECK_WEAR : p->body.wear[1];
    g64pp_place(&p->body, p->safe[0], p->safe[1], p->safe[2], p->safe[3], p->safe[4]);
    p->body.heat[0] = p->body.heat[1] = heat0;
    p->body.wear[0] = wear0;
    p->body.wear[1] = wear1;
    p->wrecked = 0;
    p->respawn = 0;
    S.respawns++;
}

static void engines_trail(Pod *p) {
    s32 e;
    for (e = 0; e < 2; e++) {
        f32 side = e ? -ENGINE_SIDE : ENGINE_SIDE;
        f32 tx = p->body.x + p->body.fx * ENGINE_AHEAD + p->body.fz * side;
        f32 ty = p->body.y + 2.0f;
        f32 tz = p->body.z + p->body.fz * ENGINE_AHEAD - p->body.fx * side;
        /* The engines lead the cockpit: they reach their place in a few frames. */
        p->eng[e][0] += (tx - p->eng[e][0]) * 0.6f;
        p->eng[e][1] += (ty - p->eng[e][1]) * 0.6f;
        p->eng[e][2] += (tz - p->eng[e][2]) * 0.6f;
    }
}

static void race_frame(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    G64PPWorld w = the_world();
    s32 k, j;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        G64PPParams par;
        G64PPInput in;
        if (p->kind != 1)
            continue;
        if (p->respawn > 0) {
            if (--p->respawn == 0)
                respawn(p);
            continue;
        }
        par = g64pp_params(p->stats);
        if (S.phase == G64_POD_RACE && p->player < players)
            in = pod_input(buttons[p->player], stickX[p->player], stickY[p->player]);
        else
            in = pod_input(0, 0, 0);
        p->lookBack = p->player < players && (buttons[p->player] & B_CD) != 0;
        g64pp_frame(&par, &p->body, &in, &w);
        p->dist += g64pp_flat_speed(&p->body);
        if (p->body.hit > S.hardest)
            S.hardest = p->body.hit;
        /* A wrecked pod: it waits, then comes back with worn engines. */
        if (g64pp_wrecked(&p->body)) {
            p->wrecked = 1;
            p->respawn = WRECK_FRAMES;
            continue;
        }
        /* Out of the level: too far below the last ground, or too long with none under it. */
        if (p->body.y < p->safe[1] - FALL_DEPTH || (p->body.air > AIR_OUT && p->body.floorY <= G64PP_NO_GROUND)) {
            p->respawn = RESPAWN_FRAMES;
            continue;
        }
        /* A safe place: on the ground, not over water, now and then. */
        if (p->body.air == 0 && !p->body.water && ++p->safeAge >= SAFE_EVERY) {
            p->safeAge = 0;
            p->safe[0] = p->body.x, p->safe[1] = p->body.y, p->safe[2] = p->body.z;
            p->safe[3] = p->body.fx, p->safe[4] = p->body.fz;
        }
    }
    for (k = 0; k < S.count; k++)
        for (j = k + 1; j < S.count; j++)
            if (S.pod[k].kind && S.pod[j].kind && !S.pod[k].respawn && !S.pod[j].respawn)
                g64pp_pair(&S.pod[k].body, &S.pod[j].body);
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind)
            engines_trail(&S.pod[k]);
}

static void step(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    s32 p, all = 1;
    S.frame++;
    G64ParkAllBalls();
    if (S.phase == G64_POD_OFF) {
        S.phase = G64_POD_WAIT;
        S.level = gameInfo.level;
        S.frame = 0;
        S.parked = 0;
        take_grid();
    }
    if (S.phase == G64_POD_WAIT) {
        for (p = 0; p < players; p++) {
            if (!G64HasPlayer(p) || G64ForgeParked(p))
                continue;
            if (G64ForgePark(p))
                S.parked |= 1u << p;
            else
                all = 0;
        }
        if (all || S.frame > WAIT_MAX)
            start_grid(players);
        return;
    }
    if (S.phase == G64_POD_GRID && ++S.clock >= COUNTDOWN) {
        S.phase = G64_POD_RACE;
        S.clock = 0;
    }
    if (S.phase == G64_POD_RACE) {
        S.clock++;
        S.raced++;
    }
    /* A player who joins during the race: parked, and a pod at the back of the grid. */
    for (p = 0; p < players; p++)
        if (G64HasPlayer(p) && pod_of(p) == NULL && S.count < PODS && G64ForgePark(p)) {
            Pod *pod = &S.pod[S.count];
            s32 k;
            S.parked |= 1u << p;
            memset(pod, 0, sizeof *pod);
            pod->kind = 1;
            pod->player = p;
            pod->color = p % PODS;
            for (k = 0; k < G64PP_STATS; k++)
                pod->stats[k] = 100;
            place_pod(pod, S.count);
            S.count++;
        }
    /* A player who left: the pod goes. */
    for (p = 0; p < S.count; p++)
        if (S.pod[p].kind == 1 && !G64HasPlayer(S.pod[p].player)) {
            S.parked &= ~(1u << S.pod[p].player);
            memmove(&S.pod[p], &S.pod[p + 1], sizeof(Pod) * (size_t)(S.count - p - 1));
            S.count--;
            memset(&S.pod[S.count], 0, sizeof(Pod));
            p--;
        }
    race_frame(buttons, stickX, stickY, players);
}

u32 G64PodInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    if (!S.on || (S.phase != G64_POD_OFF && S.level != gameInfo.level)) {
        /* Off, or the level changed: once, the gloves come back. */
        if (S.phase != G64_POD_OFF)
            stop_race();
        return 0;
    }
    if (!GameBeingPlayed())
        return 0;
    step(buttons, stickX, stickY, players);
    return 1;
}

void G64PodGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY) {
    (void)player;
    /* The game gets no input from a racer: the glove is parked, or waits to be. */
    *buttons = 0;
    *stickX = 0;
    *stickY = 0;
}

/* ---- The view */

#define CAM_BACK 95.0f
#define CAM_UP 34.0f
#define CAM_AHEAD 160.0f

s32 G64PodView(s32 player, f32 eye[3], f32 look[3]) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    f32 fx, fz, sp, vx, vz;
    if (p == NULL || S.phase == G64_POD_WAIT)
        return 0;
    fx = p->body.fx, fz = p->body.fz;
    if (p->lookBack)
        fx = -fx, fz = -fz;
    /* The camera sits behind and above, and looks ahead along the way the pod moves, a little farther with speed. */
    vx = p->body.vx, vz = p->body.vz;
    sp = g64pp_sqrt(vx * vx + vz * vz);
    eye[0] = p->body.x - fx * CAM_BACK;
    eye[1] = p->body.y + CAM_UP;
    eye[2] = p->body.z - fz * CAM_BACK;
    look[0] = p->body.x + fx * (CAM_AHEAD + sp * 2.0f);
    look[1] = p->body.y + 8.0f;
    look[2] = p->body.z + fz * (CAM_AHEAD + sp * 2.0f);
    return 1;
}

/* ---- The drawing */

/* A unit box from -50 to 50 on each axis (the shape's scale is a hundredth), 6 faces of 4 vertices. The top is
   lighter than the sides, the bottom darker. Colors are white shades, times the primitive color. */
#define BOX_VERTS 24

static void vtx(Vtx *v, s32 x, s32 y, s32 z, u8 shade) {
    v->v.ob[0] = (s16)x;
    v->v.ob[1] = (s16)y;
    v->v.ob[2] = (s16)z;
    v->v.flag = 0;
    v->v.tc[0] = v->v.tc[1] = 0;
    v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = shade;
    v->v.cn[3] = 255;
}

static void make_shapes(void) {
    static const s8 faces[6][4][3] = {
        {{-1, 1, -1}, {-1, 1, 1}, {1, 1, 1}, {1, 1, -1}},     /* top */
        {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}}, /* bottom */
        {{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}},     /* front */
        {{-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}, {1, -1, -1}}, /* back */
        {{1, -1, -1}, {1, 1, -1}, {1, 1, 1}, {1, -1, 1}},     /* one side */
        {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}}, /* the other */
    };
    static const u8 shades[6] = {255, 120, 210, 170, 190, 190};
    Vtx *v;
    s32 f, k;
    if (shapeVtx != NULL)
        return;
    v = (Vtx *)JallocAlloc(sizeof(Vtx) * BOX_VERTS, 1, (char *)"G64Pod");
    if (v == NULL)
        return;
    for (f = 0; f < 6; f++)
        for (k = 0; k < 4; k++)
            vtx(&v[f * 4 + k], faces[f][k][0] * 50, faces[f][k][1] * 50, faces[f][k][2] * 50, shades[f]);
    shapeVtx = v;
}

static void draw_mode(void) {
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN | G_CULL_BOTH | G_FOG | G_ZBUFFER);
    gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | G_CULL_BACK | (fog.on ? G_FOG : 0));
    if (fog.on) {
        gDPSetRenderMode(glistp++, G_RM_FOG_SHADE_A, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode(glistp++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE);
    }
}

static void prim(u32 rgb) {
    gDPSetPrimColor(glistp++, 0, 0, (u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb, 255);
}

/* A box of size (sx, sy, sz) at c, with its axes along right r, up u and forward f. */
static void box(const f32 c[3], const f32 r[3], const f32 u[3], const f32 f[3], f32 sx, f32 sy, f32 sz, u32 rgb) {
    Matrix m;
    Mtx *mtx;
    s32 k;
    sx /= 100.0f, sy /= 100.0f, sz /= 100.0f;
    for (k = 0; k < 3; k++) {
        m.m[0][k] = r[k] * sx;
        m.m[1][k] = u[k] * sy;
        m.m[2][k] = f[k] * sz;
        m.m[3][k] = c[k];
    }
    m.m[0][3] = m.m[1][3] = m.m[2][3] = 0.0f;
    m.m[3][3] = 1.0f;
    mtx = NextObjectMtx();
    if (mtx == NULL)
        return;
    guMtxF2L(m.m, mtx);
    prim(rgb);
    gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    gSPVertex(glistp++, shapeVtx, BOX_VERTS, 0);
    for (k = 0; k < 6; k++)
        gSP2Triangles(glistp++, k * 4, k * 4 + 1, k * 4 + 2, 0, k * 4, k * 4 + 2, k * 4 + 3, 0);
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
}

/* A beam from a to b: a thin box along the line. */
static void beam(const f32 a[3], const f32 b[3], f32 w, u32 rgb) {
    f32 c[3], f[3], r[3], u[3], len, fl;
    s32 k;
    for (k = 0; k < 3; k++)
        c[k] = (a[k] + b[k]) * 0.5f, f[k] = b[k] - a[k];
    len = g64pp_sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (len < 0.01f)
        return;
    for (k = 0; k < 3; k++)
        f[k] /= len;
    /* A side at a right angle in x and z, and up from the two. */
    fl = g64pp_sqrt(f[0] * f[0] + f[2] * f[2]);
    if (fl < 0.01f)
        r[0] = 1.0f, r[1] = 0.0f, r[2] = 0.0f;
    else
        r[0] = f[2] / fl, r[1] = 0.0f, r[2] = -f[0] / fl;
    u[0] = f[1] * r[2] - f[2] * r[1];
    u[1] = f[2] * r[0] - f[0] * r[2];
    u[2] = f[0] * r[1] - f[1] * r[0];
    box(c, r, u, f, w, w, len, rgb);
}

/* An engine's color: darker with wear, orange while it burns. */
static u32 wear_color(u32 rgb, f32 wear, s32 fire) {
    s32 r = (s32)(rgb >> 16) & 255, g = (s32)(rgb >> 8) & 255, b = (s32)rgb & 255;
    s32 keep = 256 - (s32)(wear * 1.2f);
    if (fire)
        return (fire & 4) ? 0xFF6010 : 0xFFC020;
    r = r * keep >> 8, g = g * keep >> 8, b = b * keep >> 8;
    return (u32)(r << 16 | g << 8 | b);
}

static void draw_pod(const Pod *p) {
    const G64PPBody *b = &p->body;
    f32 f[3], r[3], u[3], c[3], roll = b->roll, pitch = b->pitch * 0.15f, cr, sr;
    s32 e, k;
    u32 shell = podColors[p->color][0], engine = podColors[p->color][1];
    if (p->respawn > 0 && !p->wrecked && (p->respawn & 2))
        return;
    /* The facing with the nose's tilt, the side, and up with the roll. The roll's turn is a quarter circle at 1;
       its sine and cosine come from a short series. */
    f[0] = b->fx, f[1] = -pitch, f[2] = b->fz;
    {
        f32 a = roll * 1.5707963f, a2 = a * a;
        sr = a * (1.0f - a2 / 6.0f * (1.0f - a2 / 20.0f * (1.0f - a2 / 42.0f)));
        cr = 1.0f - a2 / 2.0f * (1.0f - a2 / 12.0f * (1.0f - a2 / 30.0f));
    }
    r[0] = b->fz * cr, r[1] = sr, r[2] = -b->fx * cr;
    u[0] = -b->fz * sr, u[1] = cr, u[2] = b->fx * sr;
    c[0] = b->x, c[1] = b->y, c[2] = b->z;
    /* The cockpit: a body, a seat's rim and a nose. */
    box(c, r, u, f, 16.0f, 9.0f, 26.0f, shell);
    c[0] = b->x + f[0] * 13.0f, c[1] = b->y + 2.0f, c[2] = b->z + f[2] * 13.0f;
    box(c, r, u, f, 10.0f, 6.0f, 12.0f, engine);
    /* The engines and their cables. */
    for (e = 0; e < 2; e++) {
        f32 from[3];
        from[0] = b->x + f[0] * 12.0f, from[1] = b->y, from[2] = b->z + f[2] * 12.0f;
        box(p->eng[e], r, u, f, 9.0f, 9.0f, 34.0f, wear_color(engine, b->wear[e], b->fire[e]));
        beam(from, p->eng[e], 1.5f, 0x40C0FF);
    }
    /* A short beam between the engines' noses. */
    {
        f32 a[3], z[3];
        for (k = 0; k < 3; k++) {
            a[k] = p->eng[0][k] + f[k] * 14.0f;
            z[k] = p->eng[1][k] + f[k] * 14.0f;
        }
        beam(a, z, 1.0f, 0x40C0FF);
    }
}

void G64PodDraw(void) {
    s32 k;
    if (!G64PodRunning() || S.phase == G64_POD_WAIT)
        return;
    make_shapes();
    if (shapeVtx == NULL)
        return;
    draw_mode();
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind)
            draw_pod(&S.pod[k]);
    gDPPipeSync(glistp++);
}

void G64PodFree(void) {
    /* The heap is freed with the level. */
    shapeVtx = NULL;
}

u32 G64PodHash(void) {
    const u32 *w = (const u32 *)&S;
    u32 h = 2166136261u;
    size_t k;
    if (!S.used)
        return 0;
    for (k = 0; k < sizeof S / 4; k++)
        h = (h ^ w[k]) * 16777619u;
    return h ? h : 1;
}

f32 G64PodTestDistance(s32 player) {
    Pod *p = pod_of(player);
    return p ? p->dist : 0.0f;
}

s32 G64PodTestCount(s32 which) {
    if (which == 0)
        return S.raced;
    if (which == 1)
        return S.respawns;
    if (which == 2)
        return (s32)S.hardest;
    return 0;
}

PORT_C_END
