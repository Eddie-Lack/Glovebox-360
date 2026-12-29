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
#include "g64podsteer.h"
#include "g64podroad.h"
#include "g64podroster.h"
#include "g64podmodels.h"
#include "banks.h"
#include "g64arena.h"

struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
s16 GetStringPixelLength(char *str, f32 sx, f32 sy);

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
#define WAIT_MAX 40        /* frames to wait for the gloves to park: one that can't yet is parked as soon as it can */
#define SAFE_EVERY 10      /* frames between the places a pod may come back to */
#define RESPAWN_FRAMES 40  /* a fall: 2 seconds */
#define RESPAWN_SKIP 3     /* points farther on for a pod that is out again near where it came back */
#define WRECK_FRAMES 60    /* an explosion: 3 seconds */
#define LINE_AHEAD 16      /* the line view's segments */
#define FALL_DEPTH 600.0f  /* below the last ground: out */
#define ROAD_BAR_KEEP 0.7f /* on a road, the share of its speed a pod keeps through a barrier */
#define ROAD_BAR_WEAR 3.0f /* and the wear its engines take */
#define ROAD_BAR_WAIT 20   /* frames before a barrier takes speed from the same pod again */
#define ROAD_STICK 0.6f    /* on a road, a pod follows a floor that falls this much for each unit along */
#define AIR_OUT 100        /* frames in the air with no ground under the pod: out */
#define GRID_SIDE 40.0f    /* the grid's places: four across */
#define GRID_BACK 70.0f
#define ROAD_GRID_SIDE 110.0f /* a road's grid: no pod's model inside another's */
#define ROAD_GRID_BACK 150.0f
#define GRID_TRIES 4       /* a place over no ground moves toward the grid's front in this many steps */
#define ENGINE_AHEAD 70.0f /* the engines pull ahead of the cockpit */
#define ENGINE_SIDE 18.0f
#define WRECK_WEAR 60.0f   /* each engine's wear after an explosion */
#define CHECKS 4           /* a lap's checkpoints: the start and three more, even along the line */
#define FINISH_WAIT 600    /* frames the race goes on after the first player finishes: 30 seconds */
#define DECK_COLOR 0x8A5A30u      /* a deck's planks */
#define DECK_POST_COLOR 0x5A3818u /* its posts */
#define DECK_POST_GAP 120.0f      /* between two posts */
#define STUCK_FRAMES 40    /* a bot this long at a crawl comes back on the line */
#define WRONG_FRAMES 20    /* frames of driving back along the line before WRONG WAY shows */
#define BOT_FIRST 100      /* a bot's player number: 100 and up, never a player's */
#define BOOM_FRAMES 14     /* the explosion's fireball */
#define NEAR_HEAR 900.0f   /* another pod is heard from this near */
#define STRIP_TILES 8      /* a boost strip is drawn as this many tiles, in two colors */
#define STRIP_COLOR 0x30D8FFu
#define STRIP_COLOR2 0xF0FCFFu
#define JET_COLOR 0x404448u       /* a fire jet's nozzle */
#define FLAME_COLOR 0xF07818u     /* its flame */
#define FLAME_CORE_COLOR 0xFFE060u
#define BAR_COLOR 0xD82828u       /* a barrier, in two colors */
#define BAR_COLOR2 0xF4F4F0u
#define RAIL_COLOR 0x505058u      /* the rail it slides on */
#define BOT_PICK 100       /* frames until a player whom the computer plays is ready in the select */
#define PICK_STICK 40      /* the stick's x past this steps to the next racer */
#define OVER_WAIT 100     /* the results come this many frames after the race's end */
#define WATCH_WAIT 60     /* a watched race ends this many frames after its last pod's finish */
#define WATCH_LONG 1200   /* or this many after its first pod's */
#define OUT_VIEW 60       /* Last Glove: a racer who is out watches the race after this many frames */
#define OUT_END 60        /* and this many after the last player is out, the race ends as it stands */
#define DUEL_LONG 3600    /* so does a race of players alone in which nobody has gone out for this many frames */
#define BOARD_WAIT 40     /* the results board shows this many frames after the race's end */
#define BOARD_EARLY 60    /* and to a player this many after their own finish, while others still race */
#define AUTO_MAX 120      /* the longest wait before the next race, in seconds */
#define PICK_MAX 60        /* the longest racer select the script may ask for, in seconds */
/* The road's drawing. */
#define ROAD_ACROSS 12
#define ROAD_WALL_HIGH 40.0f
#define ROAD_WALL_OUT 14.0f
#define ROAD_STRIPE 18.0f
#define ROAD_DASH 5.0f /* the center line's half width */
#define ROAD_ARCH_EVERY 10 /* an arch over the road at every this many points */
#define ROAD_ARCH_VERTS 12 /* two posts and a beam, a flat face each, across the road */
#define ROAD_ARCH_HIGH 150.0f
#define ROAD_ARCH_THICK 22.0f
#define ROAD_ARCH_DEEP 2400.0f /* the posts go on this far below the road, as its supports */
#define ROAD_ARCHES (G64PS_LINE_MAX / ROAD_ARCH_EVERY + 1)
/* Pylons: a thin post on each side of the road at every second point, close to the wall. They pass the pod fast and
   often, and show the speed. */
#define ROAD_PYLON_EVERY 2
#define ROAD_PYLON_VERTS 8
#define ROAD_PYLON_HIGH 84.0f
#define ROAD_PYLON_WIDE 5.0f
#define ROAD_PYLONS (G64PS_LINE_MAX / ROAD_PYLON_EVERY + 1)
#define ROAD_PYLON_FIRST (ROAD_ROWS_VERTS + ROAD_ARCHES * ROAD_ARCH_VERTS)
#define ROAD_ROWS_VERTS (ROAD_ACROSS * (G64PS_LINE_MAX + 1))
#define ROAD_AHEAD 70  /* segments drawn ahead of the view's pod */
#define ROAD_BEHIND 12 /* and behind it */
#define ROAD_WATCH_BEHIND 50 /* behind the pod of a watched race's view */
/* The pilots (G64PodProxies). */
#define ACTOR_LINKS 0x18
#define ACTOR_CLEAR (8 | 0x400 | 0x800 | 0x100)
#define PILOT_GLOVE 0.022f /* a glove pilot's scale */
#define PILOT_SIZE 0.45f   /* a model's pilot against its size in the level */
#define PILOT_SEAT 3.5f    /* the seat's top above the cockpit's middle */
#define FOOT_GLOVE 5.0f    /* a glove pilot's feet below its middle at that scale */
#define PICK_SWING 240     /* frames of the select's camera from the pod's front to its back and again */

u32 G64SessionSeed(void);
Actor *G64PlayerGlove(s32 who);
s32 G64IsBot(s32 player);
s32 G64BotScripted(s32 player);

/* One pod. */
typedef struct {
    s32 kind;     /* 0 none, 1 a player's, 2 a bot's */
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
    G64PSBot bot; /* a bot's own state */
    s32 seg;      /* the pod's segment of the racing line */
    s32 near;     /* the segment it is really beside: seg stays at 0 while the pod is behind the start */
    s32 behind;   /* 1 while it is behind the start and has not passed it in its first lap */
    f32 along;    /* the share of the way along it */
    s32 lap;      /* laps done */
    s32 gate;     /* checkpoints passed in this lap */
    s32 finished; /* its place at the finish, from 1; 0 while it races */
    s32 finishClock;
    s32 place;    /* its place now, from 1 */
    s32 wrong;    /* frames of driving back along the line */
    s32 mapMode;  /* the HUD's map: 0 the map, 1 the places, 2 none. L switches it */
    s32 lWas;
    s32 stuck;     /* a bot's frames at a crawl */
    s32 onStrip;   /* 1 while a boost strip pushes it */
    s32 cut;       /* a bot's shortcut, from 1; 0 when it takes none */
    s32 backAt;    /* the line's point it last came back at, from 1; 0 for none */
    s32 racer;     /* the racer, from 0 (g64podroster.h) */
    s32 ready;     /* 1 once its player has chosen in the racer select */
    u16 pickWas;   /* the buttons in the select's last frame */
    s8 stickWas;   /* the stick's x then */
    s8 pad;
    f32 hurt;      /* the engines' wear taken in the race */
    s32 blasts;    /* the pod's explosions in the race */
    s32 garibs;    /* Garib Dash: the garibs taken */
    u32 took[(G64_POD_GARIBS + 31) / 32]; /* the garibs that lie there no more for this pod, as bits */
    s32 out;       /* Last Glove: 1 once the pod is out */
    s32 ballOff;   /* Ball Run: 1 while its ball lies where it fell */
    f32 ball[3];   /* Ball Run: the ball's place */
    s32 autoOn;    /* 1 once the autopilot cheat set up its bot state */
    s32 bag;       /* 1 once a player's pod took the track's hidden garib bag */
    s32 barWait;   /* on a road: frames until a barrier can take speed from the pod again */
    s32 brakeOn;   /* 1 while its air brake is out: the flaps' drawing */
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
    s32 raced, respawns, wrecks, botRespawns;
    s32 boosts, fires, outs; /* boosts started, engines that caught fire, fires put out */
    s32 wantBots, wantSkill; /* what the script asked for */
    s32 finishers, firstFinish;
    G64PSLine line; /* the racing line, from the script; count 0 for none */
    s32 decks;      /* the track's decks (bridges and ramps), from the script */
    f32 deck[G64_POD_DECKS][7]; /* each: x, y, z of one end, x, y, z of the other, half width */
    f32 hardest, hottest;
    s32 strips;     /* the boost strips, found on the line at the grid */
    G64PSStrip strip[G64PS_STRIPS];
    s32 stripPushes; /* pods that came onto a strip */
    s32 hazards;     /* the fire jets and barriers, found on the line at the grid */
    G64PSHazard hazard[G64PS_HAZARDS];
    s32 scorches, knocks; /* frames of pods in a jet's flame; hits on barriers */
    s32 cuts;        /* the shortcuts, from the script: the points where each leaves and rejoins the line */
    int32_t cut[G64_POD_CUTS][2];
    f32 cutW[G64_POD_CUTS];
    s32 cutsTaken;   /* pods that came back on the line from a shortcut */
    s32 wantPick;    /* the racer select's length in seconds, from the script; 0 for none */
    u32 open;        /* the racers open to pick, as bits */
    s32 lastPick[PODS]; /* each player's racer in the last select, from 1; 0 for none */
    s32 doneAt;         /* the clock when the race ended */
    s32 botsDone;       /* the clock when the last bot finished, 0 before */
    s32 fixed[PODS];    /* a player's racer set by the script (game.pod_racer), from 1; 0 for none */
    s32 bonus[PODS][G64PP_STATS]; /* that player's parts: each stat's bonus */
    s32 mode, wantMode; /* the race's mode (G64_POD_RACE_MODE and the others), and the script's for the next grid */
    s32 outLap;         /* Last Glove: the lap whose last pod went out */
    s32 garibs;         /* Garib Dash: the garibs on the line */
    f32 garib[G64_POD_GARIBS][3];
    f32 garibLane[G64_POD_GARIBS]; /* each one's way from the line, as a share of the half width, right over 0 */
    s32 garibSeg[G64_POD_GARIBS];  /* and the line's point it lies at */
    s32 garibsTaken, ballDrops, ballPicks, lastOuts; /* for tests */
    s32 net[PODS];      /* a player's pick from the session (src/client/podpick.h): the racer from 1; 0 for none */
    s32 netPart[PODS][G64PP_STATS]; /* that pick's parts: each grade times 128, plus its condition */
    s32 cap;            /* the highest grade a pick's part counts at (game.pod_parts), 1 to 6; 0 for 6 */
    s32 netPicks;       /* picks from the session taken at a grid or a select, for tests */
    s32 botTaken;       /* bots' pods that a player who joined took, for tests */
    u32 cheats;         /* the players' cheats (game.pod_cheats): G64_POD_CHEAT_INVINCIBLE and the others */
    s32 mirror;         /* 1 for a mirrored track (game.pod_mirror): each player's left and right change places */
    s32 autoFrames;     /* frames a player's pod drove itself, for tests */
    s32 wantBag;        /* the script's choice of a bag in the next race (game.pod_bag) */
    s32 bagOn;          /* 1 when the race has a hidden garib bag */
    f32 bag[3];         /* its place */
    s32 bagSeg;         /* the line's point it lies beside */
    s32 bagsTaken;      /* for tests */
    s32 road;           /* 1 when the line is a road (game.pod_road): the race's floor and walls */
    s32 wantRoad;       /* the script's choice for the next line */
    s32 autoNext;       /* seconds the results show before the next race is due (game.pod_auto); 0 for never */
    s32 nextLevel;      /* the level the script asked for next (game.pod_next), from 1; 0 for none */
    Pod pod[PODS];
} PodState;

static PodState S;
typedef char g64pod_words[sizeof(PodState) % 4 == 0 ? 1 : -1];

/* On the heap: the pods' shapes, and each racer's model once a pod has needed it (cockpit, then engine). */
static PTR32(Vtx) shapeVtx;
static s32 hudPlayer = -1; /* the player whose view is drawn */
/* A watched race's view on this machine (G64PodWatchSet): the pod it shows, and the lens. */
static s32 watchPod = -1;
static s32 watchFov = 60;
static PTR32(Vtx) modelVtx[G64_POD_SETS];
static u8 primA = 255; /* the alpha of the next shapes' primitive color */
/* The road's vertices: ROAD_ACROSS for each of the line's points, and the first point's again after the last. */
static PTR32(Vtx) roadVtx;
static void make_road(void);
/* Each pod's pilot: its actor, and the model it is drawn with (NULL for a glove). */
static PTR32(Actor) pilotActor[PODS];
static PTR32(Object) pilotModel[PODS];

/* ---- The world: the level's ground and walls */

/* The highest deck at (x, z) that is not over top and is over y; else y. A deck is level across its width. */
static f32 deck_ground(f32 x, f32 z, f32 top, f32 y) {
    s32 k;
    if (S.level != gameInfo.level)
        return y;
    for (k = 0; k < S.decks; k++) {
        const f32 *d = S.deck[k];
        f32 dx = d[3] - d[0], dz = d[5] - d[2], len2 = dx * dx + dz * dz, t, side, h;
        if (len2 < 1.0f)
            continue;
        t = ((x - d[0]) * dx + (z - d[2]) * dz) / len2;
        if (t < 0.0f || t > 1.0f)
            continue;
        side = ((x - d[0]) * -dz + (z - d[2]) * dx) / g64pp_sqrt(len2);
        if (side < -d[6] || side > d[6])
            continue;
        h = d[1] + (d[4] - d[1]) * t;
        if (h <= top && h > y)
            y = h;
    }
    return y;
}

/* The highest floor at (x, z) that is not over top, or the water over it. */
static s32 on_road(void) {
    return S.road && S.level == gameInfo.level && S.line.count >= 3;
}

static float world_ground(void *ctx, float x, float z, float top, int32_t *water) {
    Vec3 p, *floor;
    Platform *plat;
    Water *w;
    f32 a, y = G64PP_NO_GROUND;
    (void)ctx;
    *water = 0;
    if (on_road())
        return g64rd_ground(&S.line, x, z, top);
    p.x = x, p.y = top, p.z = z;
    a = Altitude(&p, &floor, &plat, NULL);
    if (a >= 0.0f)
        y = top - a;
    y = deck_ground(x, z, top, y);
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
static void sweep_faces(CollFace *faces, u32 count, const Vec3 *a, const Vec3 *d, f32 *t, CollFace **best, s32 all) {
    u32 k;
    for (k = 0; k < count; k++) {
        CollFace *f = &faces[k];
        f32 along = f->plane.x * d->x + f->plane.y * d->y + f->plane.z * d->z;
        f32 at, u;
        Vec3 p;
        if ((!all && (f->plane.y >= 0.7f || f->plane.y <= -0.7f)) || (along > -0.0001f && along < 0.0001f))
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
    if (on_road())
        return g64rd_sweep(&S.line, from, to, hit, nx, nz);
    a.x = from[0], a.y = from[1], a.z = from[2];
    d.x = to[0] - from[0], d.y = to[1] - from[1], d.z = to[2] - from[2];
    len2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (!(len2 > 0.0f && len2 < 4.0e8f))
        return 0;
    for (act = collisionList.head.collNext; act != &collisionList.head; act = act->collNext)
        if (sweep_near(&act->pos, act->radius, &a, &d, len2))
            sweep_faces(act->faces, act->inst->obj->mesh->numFaces, &a, &d, &t, &best, 0);
    for (plat = platformList.head.next; plat != &platformList.head; plat = plat->next)
        if (!(plat->flags & 0x84) && sweep_near(&plat->actor.pos, plat->actor.radius, &a, &d, len2))
            sweep_faces(plat->actor.faces, plat->actor.inst->obj->mesh->numFaces, &a, &d, &t, &best, 0);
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
    w.stick = on_road() ? ROAD_STICK : 0.0f;
    return w;
}

/* ---- The line tool's probes (tests/rom/podrace.c, "line"): the level's ground, its walls and its marks. They read
   the level and change nothing. */

f32 G64PodProbe(f32 x, f32 z, f32 top, s32 *water) {
    int32_t w = 0;
    f32 y = world_ground(NULL, x, z, top, &w);
    *water = w;
    return y;
}

s32 G64PodWallBetween(const f32 a[3], const f32 b[3]) {
    f32 hit[3], nx, nz;
    return world_sweep(NULL, a, b, hit, &nx, &nz);
}

/* The glove's place, then the restart gates' places, then the exit's: x, y, z each. Returns the gates' count; *exit
   is 1 when the level has an exit. */
s32 G64PodMarks(f32 *start, f32 *gates, s32 max, f32 *exitAt, s32 *exit) {
    Platform *plat;
    s32 n = 0;
    start[0] = hand.pos.x, start[1] = hand.pos.y, start[2] = hand.pos.z;
    for (plat = platformList.head.next; plat != &platformList.head && plat != NULL; plat = plat->next)
        if (plat->restartGate && n < max) {
            gates[n * 3] = plat->actor.pos.x;
            gates[n * 3 + 1] = plat->actor.pos.y;
            gates[n * 3 + 2] = plat->actor.pos.z;
            n++;
        }
    *exit = G64FindExit(1, &exitAt[0], &exitAt[1], &exitAt[2]);
    return n;
}

/* ---- What a script sets and reads */

void G64SetPod(s32 on, s32 laps) {
    if (!on) {
        S.on = 0;
        /* A request that no race carries any more goes. stop_race does it for a race that ran. */
        if (S.phase == G64_POD_OFF)
            S.nextLevel = 0;
        return;
    }
    if (laps < 1 || laps > 9)
        return;
    S.used = 1;
    S.on = 1;
    S.wantLaps = laps;
}

/* The racer select before the grid: seconds 0 for none, up to PICK_MAX. open names the racers that may be picked,
   as bits; 0 keeps the roster's open racers. */
void G64SetPodPick(s32 seconds, u32 open) {
    if (seconds < 0 || seconds > PICK_MAX || open >= (1u << G64PR_RACERS))
        return;
    S.wantPick = seconds;
    S.open = open;
}

void G64SetPodRacer(s32 player, s32 racer, const s32 *bonus) {
    s32 k;
    if (player < 0 || player >= PODS || racer < -1 || racer >= G64PR_RACERS)
        return;
    S.fixed[player] = racer + 1;
    for (k = 0; k < G64PP_STATS; k++)
        S.bonus[player][k] = bonus != NULL && bonus[k] > 0 && bonus[k] <= G64_POD_BONUS_MAX ? bonus[k] : 0;
}

/* The racer at which player's select starts: set (0 to 23), or read with racer -1. Gives the racer of the player's last
   select, or -1. */
s32 G64PodLastPick(s32 player, s32 racer) {
    if (player < 0 || player >= PODS || racer >= G64PR_RACERS)
        return -1;
    if (racer >= 0)
        S.lastPick[player] = racer + 1;
    return S.lastPick[player] - 1;
}

void G64SetPodNetPick(s32 player, s32 racer, const s32 *grade, const s32 *cond) {
    s32 k;
    if (player < 0 || player >= PODS || racer < -1 || racer >= G64PR_RACERS)
        return;
    S.net[player] = racer + 1;
    for (k = 0; k < G64PP_STATS; k++)
        S.netPart[player][k] = racer < 0 || grade == NULL || cond == NULL ? 128
            : (grade[k] < 1 ? 1 : grade[k] > G64PR_GRADES ? G64PR_GRADES : grade[k]) * 128
              + (cond[k] < 0 ? 0 : cond[k] > 100 ? 100 : cond[k]);
}

void G64SetPodCheats(u32 bits) {
    S.cheats = bits & G64_POD_CHEATS_ALL;
}

void G64SetPodBag(s32 on) {
    S.wantBag = on != 0;
}

void G64SetPodMirror(s32 on) {
    S.mirror = on != 0;
}

s32 G64PodMirror(void) {
    return G64PodRunning() && S.mirror && S.level == gameInfo.level;
}

void G64SetPodParts(s32 cap) {
    if (cap < 1 || cap > G64PR_GRADES)
        return;
    S.cap = cap;
}

void G64SetPodAuto(s32 seconds) {
    S.autoNext = seconds < 0 ? 0 : seconds > AUTO_MAX ? AUTO_MAX : seconds;
}

void G64PodRequestNext(s32 level) {
    if (level >= 0 && level < 64)
        S.nextLevel = level + 1;
}

s32 G64PodNextRequest(void) {
    return S.used && S.on && S.nextLevel > 0 ? S.nextLevel - 1 : -1;
}

void G64SetPodMode(s32 mode) {
    if (mode < 0 || mode >= G64_POD_MODES)
        return;
    S.wantMode = mode;
}

void G64SetPodBots(s32 bots, s32 skill) {
    if (bots < 0 || bots > PODS - 1 || skill < 0 || skill >= G64PS_SKILLS)
        return;
    S.wantBots = bots;
    S.wantSkill = skill;
}

/* The next line is a road (docs/podrace/redesign.md): the race's floor and walls. Taken with the line. */
void G64SetPodRoad(s32 on) {
    S.wantRoad = on != 0;
}

/* The line is taken only before the grid: a race keeps the line it started with. */
void G64SetPodLine(const f32 *pts, s32 count, s32 loop) {
    s32 k;
    if (count < 2 || count > G64PS_LINE_MAX || pts == NULL)
        return;
    if (S.phase != G64_POD_OFF && S.phase != G64_POD_WAIT)
        return;
    for (k = 0; k < count; k++) {
        S.line.pt[k].x = pts[k * 4];
        S.line.pt[k].y = pts[k * 4 + 1];
        S.line.pt[k].z = pts[k * 4 + 2];
        S.line.pt[k].w = pts[k * 4 + 3] > 10.0f ? pts[k * 4 + 3] : 10.0f;
    }
    for (; k < G64PS_LINE_MAX; k++)
        S.line.pt[k].x = S.line.pt[k].y = S.line.pt[k].z = S.line.pt[k].w = 0.0f;
    S.line.count = count;
    S.line.loop = loop != 0;
    S.road = S.wantRoad && g64rd_ok(&S.line);
    S.level = gameInfo.level;
    S.cuts = 0;
    memset(S.cut, 0, sizeof S.cut);
    memset(S.cutW, 0, sizeof S.cutW);
}

/* The shortcuts: each leaves the line at point from and comes back at point to, at least 4 points on and less than
   a quarter of the line's segments (one checkpoint's stretch) on. Taken after the line, before the grid. */
void G64SetPodCuts(const f32 *v, s32 count) {
    s32 k, n = 0, segs = S.line.loop ? S.line.count : S.line.count - 1;
    if (count < 0 || count > G64_POD_CUTS || (count > 0 && v == NULL))
        return;
    if (S.phase != G64_POD_OFF && S.phase != G64_POD_WAIT)
        return;
    memset(S.cut, 0, sizeof S.cut);
    memset(S.cutW, 0, sizeof S.cutW);
    for (k = 0; k < count; k++) {
        f32 a = v[k * 3], b = v[k * 3 + 1], w = v[k * 3 + 2];
        if (!(a >= 1.0f && b < (f32)(S.line.count - 1) && b - a >= 4.0f && b - a < (f32)(segs / CHECKS) &&
              w >= 10.0f && w <= 500.0f))
            continue;
        S.cut[n][0] = (int32_t)a, S.cut[n][1] = (int32_t)b, S.cutW[n] = w;
        n++;
    }
    S.cuts = n;
}

/* The track's decks: 7 numbers each (both ends' x, y, z, then the half width), 0 to G64_POD_DECKS of them. Taken
   while no race runs, for the level the game is in. A deck that is too long, too steep or too wide is left out. */
void G64SetPodDecks(const f32 *d, s32 count) {
    s32 k, j, n = 0;
    if (count < 0 || count > G64_POD_DECKS || (count > 0 && d == NULL))
        return;
    if (S.phase != G64_POD_OFF && S.phase != G64_POD_WAIT)
        return;
    memset(S.deck, 0, sizeof S.deck);
    for (k = 0; k < count; k++) {
        const f32 *e = &d[k * 7];
        f32 dx = e[3] - e[0], dz = e[5] - e[2], len = g64pp_sqrt(dx * dx + dz * dz), rise = e[4] - e[1];
        s32 ok = len >= 1.0f && len <= G64_POD_DECK_LONG && e[6] >= 10.0f && e[6] <= 500.0f;
        for (j = 0; j < 7; j++)
            ok &= e[j] > -1.0e6f && e[j] < 1.0e6f;
        if (!ok || rise > len || -rise > len)
            continue;
        for (j = 0; j < 7; j++)
            S.deck[n][j] = e[j];
        n++;
    }
    S.decks = n;
    S.level = gameInfo.level;
}

s32 G64PodRunning(void) {
    return S.on && S.phase != G64_POD_OFF && S.level == gameInfo.level;
}

s32 G64PodPhase(void) {
    return G64PodRunning() ? S.phase : G64_POD_OFF;
}

/* A pod by its player number: a player's own, or a bot's from BOT_FIRST on. */
static Pod *pod_of(s32 player) {
    s32 k;
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind && S.pod[k].player == player)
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
/* The pod that the view being drawn shows: its player's own, or in a watched race the pod this machine watches. */
static Pod *view_pod(void) {
    if (G64PodWatching(hudPlayer))
        return watchPod >= 0 && watchPod < S.count && S.pod[watchPod].kind ? &S.pod[watchPod] : pod_of(hudPlayer);
    return pod_of(hudPlayer);
}

static void stop_race(void) {
    s32 k;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        /* A racer select that starts again keeps the racers it was at. */
        if (S.phase == G64_POD_PICK && p->kind == 1 && p->player < PODS)
            S.lastPick[p->player] = p->racer + 1;
        if (p->kind == 1 && ((S.parked >> p->player) & 1) && G64ForgeParked(p->player))
            G64ForgeUnpark(p->player, p->body.x, p->body.y + 20.0f, p->body.z);
    }
    /* A watched race's players have no pods: their gloves come back at the grid. */
    for (k = 0; k < PODS; k++)
        if (((S.parked >> k) & 1) && pod_of(k) == NULL && G64ForgeParked(k))
            G64ForgeUnpark(k, S.gridX, S.gridY + 20.0f, S.gridZ);
    S.nextLevel = 0;
    G64UnparkAllBalls();
    S.parked = 0;
    S.phase = G64_POD_OFF;
    S.count = 0;
    memset(S.pod, 0, sizeof S.pod);
}

/* The grid: from the first player's glove, facing away from that player's camera. */
static void take_grid(void) {
    f32 fx = hand.pos.x - camera.pos.x, fz = hand.pos.z - camera.pos.z, len;
    S.gridX = hand.pos.x;
    S.gridY = hand.pos.y;
    S.gridZ = hand.pos.z;
    /* With a racing line, the grid is at its start, facing along it. */
    if (S.line.count >= 2) {
        S.gridX = S.line.pt[0].x;
        S.gridY = S.line.pt[0].y;
        S.gridZ = S.line.pt[0].z;
        fx = S.line.pt[1].x - S.line.pt[0].x;
        fz = S.line.pt[1].z - S.line.pt[0].z;
    }
    len = g64pp_sqrt(fx * fx + fz * fz);
    S.gridFx = len > 0.01f ? fx / len : 0.0f;
    S.gridFz = len > 0.01f ? fz / len : 1.0f;
}

static void place_pod(Pod *p, s32 slot) {
    G64PPWorld w = the_world();
    f32 side = ((f32)(slot % 4) - 1.5f) * (on_road() ? ROAD_GRID_SIDE : GRID_SIDE);
    f32 back = (f32)(slot / 4) * (on_road() ? ROAD_GRID_BACK : GRID_BACK);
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

/* The boost strips on the line's longest straights, each end set on the ground under it. A strip with no ground
   under an end is left out. */
static void find_strips(void) {
    G64PSStrip found[G64PS_STRIPS];
    s32 n = S.line.count >= 2 ? g64ps_strips(&S.line, found, G64PS_STRIPS) : 0, k;
    int32_t water;
    S.strips = 0;
    memset(S.strip, 0, sizeof S.strip);
    for (k = 0; k < n; k++) {
        f32 ya = world_ground(NULL, found[k].a[0], found[k].a[2], found[k].a[1] + 20.0f, &water);
        f32 yb = world_ground(NULL, found[k].b[0], found[k].b[2], found[k].b[1] + 20.0f, &water);
        if (ya <= G64PP_NO_GROUND || yb <= G64PP_NO_GROUND)
            continue;
        found[k].a[1] = ya, found[k].b[1] = yb;
        S.strip[S.strips++] = found[k];
    }
}

/* The hazards on the line, each set on the ground under it. A hazard with no ground under it is left out. */
static void find_hazards(void) {
    G64PSHazard found[G64PS_HAZARDS];
    s32 n = S.line.count >= 2 ? g64ps_hazards(&S.line, S.strip, S.strips, found, G64PS_HAZARDS) : 0, k;
    int32_t water;
    S.hazards = 0;
    memset(S.hazard, 0, sizeof S.hazard);
    for (k = 0; k < n; k++) {
        f32 y = world_ground(NULL, found[k].x, found[k].z, found[k].y + 20.0f, &water);
        if (y <= G64PP_NO_GROUND)
            continue;
        found[k].y = y;
        S.hazard[S.hazards++] = found[k];
    }
}

/* The hazards against one pod. */
static void hazards_on(Pod *p) {
    s32 k;
    f32 nx, nz, depth;
    if (p->barWait > 0)
        p->barWait--;
    for (k = 0; k < S.hazards; k++) {
        const G64PSHazard *h = &S.hazard[k];
        if (g64ps_in_jet(h, S.clock, p->body.x, p->body.y - G64PP_HOVER, p->body.z)) {
            g64pp_scorch(&p->body);
            S.scorches++;
        }
        if (g64ps_bar_hit(h, S.clock, p->body.x, p->body.y - G64PP_HOVER, p->body.z, g64pp_radius(&p->body), &nx,
                          &nz, &depth)) {
            /* On a road a pod goes through a barrier: it keeps most of its speed and its engines wear. Elsewhere
               the barrier is a wall. */
            if (!on_road()) {
                g64pp_block(&p->body, nx, nz, depth);
                S.knocks++;
            } else if (p->barWait == 0) {
                p->body.vx *= ROAD_BAR_KEEP, p->body.vz *= ROAD_BAR_KEEP;
                g64pp_hurt(&p->body, ROAD_BAR_WEAR, 0.0f);
                /* It counts as a hard hit: a towed ball falls. */
                if (p->body.hit < G64PP_HARD_HIT + 1.0f)
                    p->body.hit = G64PP_HARD_HIT + 1.0f;
                p->barWait = ROAD_BAR_WAIT;
                S.knocks++;
            }
        }
    }
}

/* The racers that may be picked. */
static u32 open_racers(void) {
    return S.open ? S.open : g64pr_open_mask();
}

/* A set of models on the heap (g64podmodels.h): its three meshes' vertices, made the first time a pod needs it. It
   is made in the race's logic, the same on every machine. The heap is freed with the level (G64PodFree). */
static void need_set(s32 set) {
    const G64PodMesh *m = &g64PodMeshes[set * 3];
    const G64PodBatch *first, *last;
    Vtx *v;
    s32 k, n;
    if (set < 0 || set >= G64_POD_SETS || modelVtx[set] != NULL)
        return;
    first = &g64PodBatches[m[0].first];
    last = m[2].count > 0 ? &g64PodBatches[m[2].first + m[2].count - 1] : &g64PodBatches[m[1].first + m[1].count - 1];
    n = last->vert + last->verts - first->vert;
    v = (Vtx *)JallocAlloc(sizeof(Vtx) * n, 1, (char *)"G64PodModel");
    if (v == NULL)
        return;
    for (k = 0; k < n; k++) {
        const s16 *q = g64PodVerts[first->vert + k];
        v[k].v.ob[0] = q[0], v[k].v.ob[1] = q[1], v[k].v.ob[2] = q[2];
        v[k].v.flag = 0;
        v[k].v.tc[0] = v[k].v.tc[1] = 0;
        v[k].v.cn[0] = (u8)q[3], v[k].v.cn[1] = (u8)q[4], v[k].v.cn[2] = (u8)q[5];
        v[k].v.cn[3] = 255;
    }
    modelVtx[set] = v;
}

/* A racer's models: the full one, the one for the far view, and the effects' shapes. */
static void need_model(s32 r) {
    if (r < 0 || r >= G64PR_RACERS)
        return;
    need_set(r);
    need_set(G64_POD_FAR + r);
    need_set(G64_POD_EFFECTS);
}

/* A pod takes a racer: its stats, and its model. */
static void set_racer(Pod *p, s32 r) {
    s32 k;
    p->racer = r;
    for (k = 0; k < G64PP_STATS; k++) {
        p->stats[k] = g64prRacers[r].stats[k];
        /* A player's parts, when the script set the racer; else when the racer is the player's pick from the
           session, its parts with each grade cut to the script's top grade. */
        if (p->kind == 1 && p->player >= 0 && p->player < PODS && S.fixed[p->player] == r + 1)
            p->stats[k] += S.bonus[p->player][k];
        else if (p->kind == 1 && p->player >= 0 && p->player < PODS && S.fixed[p->player] == 0
                 && S.net[p->player] == r + 1)
            p->stats[k] += g64pr_part_bonus(S.netPart[p->player][k] / 128, S.netPart[p->player][k] % 128,
                                            S.cap > 0 ? S.cap : G64PR_GRADES);
        if (p->stats[k] > G64_POD_STAT_MAX)
            p->stats[k] = G64_POD_STAT_MAX;
    }
    need_model(r);
}

/* A player's racer at the grid: the one picked in the last select, else the first open one after the player's
   number. */
static s32 player_racer(s32 player) {
    u32 open = open_racers();
    if (player >= 0 && player < PODS && S.fixed[player] > 0)
        return S.fixed[player] - 1;
    if (player >= 0 && player < PODS && S.net[player] > 0) {
        S.netPicks++;
        return S.net[player] - 1;
    }
    if (player >= 0 && player < PODS && S.lastPick[player] > 0)
        return g64pr_valid(S.lastPick[player] - 1, open);
    return g64pr_valid(player, open);
}

/* The bots' racers: the open racers no player has, in an order from the session's seed. */
static void bot_racers(void) {
    s32 out[PODS], k, n = 0;
    u32 taken = 0;
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind == 1)
            taken |= 1u << S.pod[k].racer;
        else if (S.pod[k].kind == 2)
            n++;
    g64pr_bot_racers(open_racers(), taken, G64SessionSeed() ^ 0x51ED270Bu, n, out);
    n = 0;
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind == 2)
            set_racer(&S.pod[k], out[n++]);
}


/* ---- The modes */

#define GARIB_REACH 40.0f  /* a pod this near a garib takes it */
#define GARIB_AGAIN 4000.0f /* a garib lies there again for the pod that took it once the pod is this far from it */
#define GARIB_GIVES 0.34f  /* the share of the boost meter that a garib fills, and of the heat that it takes */
#define GARIB_SEE 9        /* a bot steers for a garib this many of the line's points ahead */
#define GARIB_HIGH 14.0f   /* a garib floats this high over the line */
#define BALL_CABLE 34.0f   /* the ball trails this far behind its pod */
#define BALL_LAND (G64PP_LAND_SAFE + 6.0f) /* a landing this fast drops the ball */

#define BAG_REACH 36.0f   /* a pod this near the bag takes it */
#define BAG_OFF 26.0f     /* the bag lies this far beyond the line's edge */
#define BAG_ROAD_IN 30.0f /* on a road: this far inside the wall */

/* A race's hidden garib bag: off the line, past its edge, on ground the line's point reaches without a wall, and
   not in water. The search starts a little past the line's middle and takes the first good place. */
static void find_bag(void) {
    s32 n = S.line.count, t, side;
    S.bagOn = 0;
    if (!S.wantBag || S.mode != G64_POD_RACE_MODE || n < 4)
        return;
    for (t = 0; t < n - 2; t++) {
        s32 i = 1 + (n / 2 + t) % (n - 2);
        const G64PSPoint *q = &S.line.pt[i], *nx = &S.line.pt[i + 1];
        f32 dx = nx->x - q->x, dz = nx->z - q->z, len = g64pp_sqrt(dx * dx + dz * dz);
        if (len < 1.0f)
            continue;
        dx /= len, dz /= len;
        for (side = 1; side >= -1; side -= 2) {
            /* On a road the bag lies by the wall, inside it. */
            f32 off = on_road() ? q->w - BAG_ROAD_IN : q->w + BAG_OFF;
            f32 x = q->x + dz * off * (f32)side, z = q->z - dx * off * (f32)side, y;
            f32 a[3], b[3];
            int32_t water = 0;
            y = world_ground(NULL, x, z, q->y + 40.0f, &water);
            if (y <= G64PP_NO_GROUND || water || y < q->y - 40.0f || y > q->y + 40.0f)
                continue;
            a[0] = q->x, a[1] = q->y + 20.0f, a[2] = q->z;
            b[0] = x, b[1] = y + 20.0f, b[2] = z;
            if (G64PodWallBetween(a, b))
                continue;
            S.bag[0] = x, S.bag[1] = y + GARIB_HIGH, S.bag[2] = z;
            S.bagSeg = i;
            S.bagOn = 1;
            return;
        }
    }
}

/* The garibs' way from side to side of the road, one after another, as shares of the half width. On a
   road of usual width no lane has more than a third of them within a pod's reach. */
static const f32 garibWeave[12] = {0.0f, 0.36f, 0.68f, 0.34f, -0.08f, -0.46f, -0.7f, -0.32f, 0.12f, 0.5f, 0.06f, -0.28f};

/* The mode at the grid: Garib Dash's garibs at even steps along the line, and each pod's ball behind it. Last Glove runs
   until one pod is left. */
static void start_mode(void) {
    s32 k, n = S.line.count;
    S.mode = S.wantMode;
    S.outLap = 0;
    S.garibs = 0;
    if (S.mode == G64_POD_GARIB_DASH && n >= 4) {
        S.garibs = n - 2 < G64_POD_GARIBS ? n - 2 : G64_POD_GARIBS;
        for (k = 0; k < S.garibs; k++) {
            s32 at = 1 + k * (n - 2) / S.garibs;
            const G64PSPoint *q = &S.line.pt[at], *nx = &S.line.pt[at + 1];
            f32 dx = nx->x - q->x, dz = nx->z - q->z, len = g64pp_sqrt(dx * dx + dz * dz);
            f32 off = garibWeave[k % 12] * q->w;
            if (len < 1.0f)
                len = 1.0f, dx = dz = 0.0f;
            S.garib[k][0] = q->x - dz / len * off, S.garib[k][1] = q->y + GARIB_HIGH;
            S.garib[k][2] = q->z + dx / len * off;
            S.garibLane[k] = garibWeave[k % 12];
            S.garibSeg[k] = at;
        }
    }
    if (S.mode == G64_POD_LAST_GLOVE)
        S.laps = 99;
    find_bag();
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        p->ball[0] = p->body.x - p->body.fx * BALL_CABLE;
        p->ball[1] = p->body.y;
        p->ball[2] = p->body.z - p->body.fz * BALL_CABLE;
    }
}

static f32 flat_dist2(const f32 *a, f32 x, f32 z) {
    f32 dx = a[0] - x, dz = a[2] - z;
    return dx * dx + dz * dz;
}

/* A pod's frame in its mode: garibs taken, the ball towed or dropped. */
static void mode_pod(Pod *p) {
    G64PPBody *b = &p->body;
    s32 k;
    if (S.mode == G64_POD_GARIB_DASH && S.phase == G64_POD_RACE && !p->finished)
        for (k = 0; k < S.garibs; k++) {
            f32 d2 = flat_dist2(S.garib[k], b->x, b->z);
            u32 bit = 1u << (k & 31);
            /* Each pod takes its own: a garib that one pod took still lies there for the pods behind it. */
            if (p->took[k >> 5] & bit) {
                if (d2 > GARIB_AGAIN * GARIB_AGAIN)
                    p->took[k >> 5] &= ~bit;
            } else if (d2 < GARIB_REACH * GARIB_REACH && b->y > S.garib[k][1] - 60.0f && b->y < S.garib[k][1] + 60.0f) {
                /* A garib cools both engines and fills a part of the boost meter. */
                p->took[k >> 5] |= bit;
                p->garibs++;
                S.garibsTaken++;
                b->heat[0] *= 1.0f - GARIB_GIVES, b->heat[1] *= 1.0f - GARIB_GIVES;
                b->boostCharge = b->boostCharge + GARIB_GIVES > 1.0f ? 1.0f : b->boostCharge + GARIB_GIVES;
            }
        }
    /* The hidden garib bag: each player's pod may take it once. */
    if (S.bagOn && p->kind == 1 && !p->bag && S.phase == G64_POD_RACE && !p->finished &&
        flat_dist2(S.bag, b->x, b->z) < BAG_REACH * BAG_REACH && b->y > S.bag[1] - 60.0f && b->y < S.bag[1] + 60.0f) {
        p->bag = 1;
        S.bagsTaken++;
    }
    if (S.mode != G64_POD_BALL_RUN)
        return;
    {
        f32 tx = b->x - b->fx * BALL_CABLE, tz = b->z - b->fz * BALL_CABLE;
        p->ball[0] += (tx - p->ball[0]) * 0.5f;
        p->ball[1] += (b->y - p->ball[1]) * 0.5f;
        p->ball[2] += (tz - p->ball[2]) * 0.5f;
        if (S.phase == G64_POD_RACE && !p->finished && (b->hit > G64PP_HARD_HIT || b->landed > BALL_LAND)) {
            /* The ball falls where it is: on the ground under it, or at the pod's height. */
            p->ballOff = 1;
            p->ball[1] = b->floorY > G64PP_NO_GROUND ? b->floorY + 6.0f : b->y;
            S.ballDrops++;
            /* The pod comes back on the line with its ball, as after a fall. */
            p->respawn = RESPAWN_FRAMES;
        }
    }
}

/* How many pods go out when Last Glove's leader starts the next lap, with in of them still in. The number is from the
   grid's size: a game takes at most LAST_LAPS laps. The last two always have a lap to themselves. */
#define LAST_LAPS 5
static s32 next_outs(s32 in) {
    s32 outs = (S.count - 2 + LAST_LAPS - 2) / (LAST_LAPS - 1);
    outs = outs < 1 ? 1 : outs;
    return in <= 2 ? in - 1 : outs > in - 2 ? in - 2 : outs;
}

/* The pods still in. */
static s32 pods_in(void) {
    s32 k, in = 0;
    for (k = 0; k < S.count; k++)
        in += S.pod[k].kind && !S.pod[k].out;
    return in;
}

/* 1 when Last Glove ends as it stands: no player is left in it, or its players have stopped racing. */
static s32 last_over(void) {
    s32 k, players = 0, in[3] = {0, 0, 0}, playerOut = 0, anyOut = 0;
    for (k = 0; k < S.count; k++) {
        const Pod *p = &S.pod[k];
        if (!p->kind)
            continue;
        players += p->kind == 1;
        if (!p->out) {
            in[p->kind]++;
            continue;
        }
        if (p->finishClock > anyOut)
            anyOut = p->finishClock;
        if (p->kind == 1 && p->finishClock > playerOut)
            playerOut = p->finishClock;
    }
    if (players > 0 && in[1] == 0)
        return S.clock - playerOut >= OUT_END;
    return in[2] == 0 && S.clock - anyOut >= DUEL_LONG;
}

/* Last Glove's outs: when the leader starts a new lap, the last pods still in are out. The last pod left wins, and the
   race ends. */
static void mode_frame(void) {
    s32 k, in, lead = 0, outs = 0, over;
    Pod *last, *left = NULL;
    if (S.mode != G64_POD_LAST_GLOVE || S.phase != G64_POD_RACE)
        return;
    over = last_over();
    for (;;) {
        in = 0, last = NULL;
        for (k = 0; k < S.count; k++) {
            Pod *p = &S.pod[k];
            if (!p->kind || p->out)
                continue;
            in++;
            left = p;
            if (p->lap > lead)
                lead = p->lap;
            if (last == NULL || p->place > last->place)
                last = p;
        }
        if (lead > S.outLap)
            S.outLap = lead, outs = next_outs(in);
        if (over)
            outs = in - 1;
        if (in <= 1 || outs <= 0 || last == NULL)
            break;
        outs--;
        last->out = 1;
        last->finished = in;
        last->finishClock = S.clock;
        S.lastOuts++;
    }
    if (in == 1 && left != NULL && !left->finished) {
        left->finished = 1;
        left->finishClock = S.clock;
        if (left->kind == 1 && S.firstFinish == 0)
            S.firstFinish = S.clock;
        S.phase = G64_POD_DONE;
        S.doneAt = S.clock;
    }
}
/* The bot in the last place, or NULL. A finished bot or one that is out stays. */
static Pod *last_bot(void) {
    Pod *last = NULL;
    s32 k;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        if (p->kind == 2 && !p->finished && !p->out && (last == NULL || p->place > last->place))
            last = p;
    }
    return last;
}

static void start_grid(s32 players) {
    /* A watched race: every place on the grid is a bot's, and no player has a pod. */
    s32 p, k, b, watch = S.wantMode == G64_POD_WATCH, bots = watch ? PODS : S.wantBots;
    S.count = 0;
    memset(S.pod, 0, sizeof S.pod);
    G64TipsClose();
    make_road();
    take_grid();
    for (p = 0; p < players && S.count < PODS; p++) {
        Pod *pod;
        if (!G64HasPlayer(p) || watch)
            continue;
        pod = &S.pod[S.count];
        pod->kind = 1;
        pod->player = p;
        pod->color = p % PODS;
        set_racer(pod, player_racer(p));
        place_pod(pod, S.count);
        S.count++;
    }
    /* Last Glove needs a second pod. */
    if (S.wantMode == G64_POD_LAST_GLOVE && S.count == 1 && bots == 0)
        bots = 1;
    /* The bots, behind the players. Each has its own seed from the session's. */
    for (b = 0; b < bots && S.count < PODS; b++) {
        Pod *pod = &S.pod[S.count];
        pod->kind = 2;
        pod->player = BOT_FIRST + b;
        pod->color = S.count % PODS;
        /* The level is in the seed: a racer's form changes from track to track. */
        g64ps_bot_init(&pod->bot, S.wantSkill,
                       G64SessionSeed() ^ (u32)(b * 0x9E3779B1u) ^ (u32)(gameInfo.level * 0x5BD1E995u));
        place_pod(pod, S.count);
        S.count++;
    }
    bot_racers();
    S.finishers = 0;
    S.firstFinish = 0;
    S.botsDone = 0;
    S.doneAt = 0;
    find_strips();
    find_hazards();
    S.phase = S.wantPick > 0 && !watch ? G64_POD_PICK : G64_POD_GRID;
    S.clock = 0;
    S.laps = S.wantLaps;
    start_mode();
}

/* The racer select: each player steps through the open racers with the stick and picks with A; B takes the pick
   back. The grid's countdown starts once every player has picked, or when the time is up. The bots then take the
   racers no player has. */
static void pick_frame(const u16 *buttons, const s8 *stickX, s32 players) {
    s32 k, waiting = 0;
    u32 open = open_racers();
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        u16 b, pressed;
        s8 x;
        if (p->kind != 1 || p->player >= players)
            continue;
        b = buttons[p->player];
        x = stickX[p->player];
        /* A player whom the computer plays keeps the first racer. */
        if (G64IsBot(p->player) && !G64BotScripted(p->player))
            b = 0, x = 0;
        pressed = (u16)(b & ~p->pickWas);
        /* A racer that the script set is ready at once, and so is a pick from the session. */
        if (S.fixed[p->player] > 0 || (S.net[p->player] > 0 && !p->ready)) {
            s32 r = S.fixed[p->player] > 0 ? S.fixed[p->player] - 1 : S.net[p->player] - 1;
            if (p->racer != r || S.fixed[p->player] == 0)
                set_racer(p, r);
            if (S.fixed[p->player] == 0)
                S.netPicks++;
            p->ready = 1;
        } else if (!p->ready) {
            if (x > PICK_STICK && p->stickWas <= PICK_STICK)
                set_racer(p, g64pr_step(p->racer, 1, open));
            else if (x < -PICK_STICK && p->stickWas >= -PICK_STICK)
                set_racer(p, g64pr_step(p->racer, -1, open));
            if ((pressed & B_A) || (G64IsBot(p->player) && !G64BotScripted(p->player) && S.clock >= BOT_PICK))
                p->ready = 1;
        } else if (pressed & B_B) {
            p->ready = 0;
        }
        p->pickWas = b;
        p->stickWas = x;
        waiting += !p->ready;
    }
    if (waiting == 0 || ++S.clock >= S.wantPick * 20) {
        for (k = 0; k < S.count; k++)
            if (S.pod[k].kind == 1 && S.pod[k].player < PODS)
                S.lastPick[S.pod[k].player] = S.pod[k].racer + 1;
        bot_racers();
        S.phase = G64_POD_GRID;
        S.clock = 0;
    }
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
    /* With a racing line, the pod comes back at the line's next point, facing along the segment after it: a pod that
       fell at a turn comes back past it. */
    if (S.line.count >= 2) {
        s32 at = S.line.loop || p->seg + 2 < S.line.count ? p->seg + 1 : p->seg, last = p->backAt - 1;
        const G64PSPoint *a, *b;
        f32 dx, dz, len;
        /* Out again near the point it last came back at: it comes back RESPAWN_SKIP points past that point. */
        if (p->backAt > 0 && at >= last - 2 && at <= last + 1)
            at = last + RESPAWN_SKIP;
        if (!S.line.loop && at > S.line.count - 2)
            at = S.line.count - 2;
        at = g64ps_wrap(&S.line, at);
        p->backAt = at + 1;
        a = &S.line.pt[at], b = &S.line.pt[g64ps_wrap(&S.line, at + 1)];
        dx = b->x - a->x, dz = b->z - a->z, len = g64pp_sqrt(dx * dx + dz * dz);
        p->safe[0] = a->x, p->safe[1] = a->y + G64PP_HOVER, p->safe[2] = a->z;
        p->safe[3] = len > 0.01f ? dx / len : 0.0f, p->safe[4] = len > 0.01f ? dz / len : 1.0f;
        p->along = 0.0f;
    }
    if (S.line.count >= 2)
        p->near = p->backAt - 1, p->behind = 0;
    g64pp_place(&p->body, p->safe[0], p->safe[1], p->safe[2], p->safe[3], p->safe[4]);
    p->body.heat[0] = p->body.heat[1] = heat0;
    p->body.wear[0] = wear0;
    p->body.wear[1] = wear1;
    p->wrecked = 0;
    /* Ball Run: the pod comes back with its ball. A ball in tow comes along. */
    if (p->ballOff) {
        p->ballOff = 0;
        S.ballPicks++;
    }
    p->ball[0] = p->body.x, p->ball[1] = p->body.y, p->ball[2] = p->body.z;
    p->respawn = 0;
    p->cut = 0;
    S.respawns++;
    S.botRespawns += p->kind == 2;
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

/* ---- The racing line: each pod's place on it, its laps, its checkpoints and its place in the race */

static s32 segments(void) {
    return g64ps_segments(&S.line);
}

/* The way the pod has come: laps, then segments and the share along the last. */
static f32 progress(const Pod *p) {
    return (f32)p->lap * (f32)segments() + (f32)p->seg + p->along;
}

static void finish(Pod *p) {
    p->finished = ++S.finishers;
    p->finishClock = S.clock;
    if (p->kind == 1 && S.firstFinish == 0)
        S.firstFinish = S.clock;
}

/* The place on the line that a pod is really beside, searched from its last. */
static G64PSProgress line_near(const Pod *p) {
    return g64ps_progress_cuts(&S.line, p->near, p->body.x, p->body.y, p->body.z, (const int32_t(*)[2])S.cut, S.cuts);
}

/* 1 when a pod in its first lap, now beside segment seg, is behind the start. */
static s32 is_behind(const Pod *p, s32 seg) {
    s32 n = segments();
    if (!S.line.loop || p->lap > 0)
        return 0;
    if (p->near < n / 4 && seg >= n * 3 / 4)
        return 1;
    return p->behind && !(p->near >= n * 3 / 4 && seg < n / 4);
}

/* A pod's place on the line as the race counts it. Before its first pass over the start, a pod is behind the line's
   first point, which is also near the end of a lap line: it counts as at the start. */
static G64PSProgress line_at(const Pod *p) {
    G64PSProgress at = line_near(p);
    if (is_behind(p, at.seg))
        at.seg = 0, at.along = 0.0f;
    return at;
}

/* After a pod's frame: its segment, its checkpoints and laps, a finish, and driving the wrong way. */
static void follow_line(Pod *p) {
    G64PSProgress at;
    s32 n = segments(), was = p->seg, gateSeg;
    if (n <= 0)
        return;
    at = line_near(p);
    p->behind = is_behind(p, at.seg);
    p->near = at.seg;
    if (p->behind) {
        /* Its first lap starts again at the start. */
        at.seg = 0, at.along = 0.0f;
        p->gate = 0;
        was = 0;
    }
    /* A finished pod drives on: its place on the line follows it, and nothing else counts. */
    if (p->finished) {
        p->seg = at.seg, p->along = at.along;
        return;
    }
    S.cutsTaken += at.seg - was > 8 && at.seg - was < n / 2;
    p->seg = at.seg;
    p->along = at.along;
    /* The next checkpoint: passed when the pod reaches its segment, coming from before it. */
    if (p->gate < CHECKS - 1) {
        gateSeg = (p->gate + 1) * n / CHECKS;
        if (p->seg >= gateSeg && p->seg < gateSeg + n / CHECKS && was < gateSeg + 2)
            p->gate++;
    }
    if (S.line.loop) {
        /* A lap: from the line's last quarter into its first, with every checkpoint passed. */
        if (was >= n * 3 / 4 && p->seg < n / 4) {
            /* Ball Run: a lap counts only with the ball. */
            if (p->gate >= CHECKS - 1 && !(S.mode == G64_POD_BALL_RUN && p->ballOff)) {
                p->lap++;
                p->gate = 0;
                /* The pods still on the road finish behind the results board. */
                if (p->lap >= S.laps && S.mode != G64_POD_LAST_GLOVE)
                    finish(p);
            } else {
                /* Back over the start without the checkpoints: the lap doesn't count, and progress stays behind. */
                p->seg = was;
            }
        } else if (was < n / 4 && p->seg >= n * 3 / 4 && p->lap > 0) {
            /* Back over the start the wrong way. */
            p->lap--;
            p->gate = CHECKS - 1;
        }
    } else if (p->seg >= n - 1 && p->along > 0.9f && p->gate >= CHECKS - 1 &&
               !(S.mode == G64_POD_BALL_RUN && p->ballOff)) {
        finish(p);
    }
    /* The wrong way: moving back along the line. */
    if (p->body.vx * at.dx + p->body.vz * at.dz < -5.0f)
        p->wrong++;
    else
        p->wrong = 0;
}

/* Each pod's place: the pods that finished by their finish, then the others by how far they have come. */
static void rank(void) {
    s32 k, j;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        s32 place = 1;
        if (!p->kind)
            continue;
        /* Last Glove: a pod that is out keeps the place it went out at, behind every pod still in. */
        if (p->out) {
            p->place = p->finished;
            continue;
        }
        for (j = 0; j < S.count; j++) {
            Pod *o = &S.pod[j];
            if (j == k || !o->kind || o->out)
                continue;
            if (p->finished) {
                place += o->finished && o->finished < p->finished;
            } else if (o->finished) {
                place++;
            } else {
                f32 a = progress(o), b = progress(p);
                place += a > b || (a == b && j < k);
            }
        }
        p->place = place;
    }
}

/* Garib Dash: a bot steers for the next garib ahead: a ROOKIE for one in four, a WIZARD for each. keep is its own place
   across the line. */
static f32 garib_lane(const Pod *p, s32 seg, f32 keep) {
    s32 k;
    for (k = 0; S.mode == G64_POD_GARIB_DASH && k < S.garibs; k++) {
        s32 ahead = S.garibSeg[k] - seg;
        if (ahead >= 1 && ahead <= GARIB_SEE)
            return (k * 7 + p->player * 3 + p->lap * 5) % 4 <= p->bot.skill ? S.garibLane[k] : keep;
    }
    return keep;
}

/* A bot's input: its steering reads the line, its pod and the pods near it. */
static G64PPInput bot_input(Pod *p, const G64PPParams *par) {
    G64PSOther others[4];
    G64PSProgress at;
    s32 k, n = 0;
    for (k = 0; k < S.count && n < 4; k++) {
        const Pod *o = &S.pod[k];
        f32 dx, dz;
        if (o == p || !o->kind || o->respawn > 0)
            continue;
        dx = o->body.x - p->body.x, dz = o->body.z - p->body.z;
        if (dx * dx + dz * dz > 150.0f * 150.0f)
            continue;
        others[n].x = o->body.x, others[n].z = o->body.z, others[n].vx = o->body.vx, others[n].vz = o->body.vz;
        n++;
    }
    at = line_at(p);
    /* A shortcut: an ACE takes every other one, a WIZARD each. It drives a line of its own: the shortcut's ends,
       then the line's next points. */
    if (p->cut == 0 && p->bot.skill >= G64PS_ACE)
        for (k = 0; k < S.cuts; k++)
            if (at.seg >= S.cut[k][0] - 3 && at.seg <= S.cut[k][0] &&
                (p->bot.skill == G64PS_WIZARD || ((p->player + k + p->lap) & 1) == 0))
                p->cut = k + 1;
    if (p->cut > 0 && (at.seg >= S.cut[p->cut - 1][1] - 4 || at.seg < S.cut[p->cut - 1][0] - 4))
        p->cut = 0;
    if (p->cut > 0) {
        static G64PSLine own;
        G64PSProgress on;
        s32 c = p->cut - 1, j;
        own.pt[0] = S.line.pt[S.cut[c][0]];
        own.pt[0].w = S.cutW[c];
        own.pt[1] = S.line.pt[S.cut[c][1]];
        own.pt[1].w = S.cutW[c];
        own.count = 2;
        for (j = 1; j <= 6 && (S.line.loop || S.cut[c][1] + j < S.line.count); j++)
            own.pt[own.count++] = S.line.pt[g64ps_wrap(&S.line, S.cut[c][1] + j)];
        own.loop = 0;
        on = g64ps_progress(&own, -1, p->body.x, p->body.y, p->body.z);
        return g64ps_drive(&p->bot, par, &p->body, &own, &on, others, n);
    }
    /* The hazards ahead move the bot across the line for a while; its own place comes back after. */
    {
        G64PPInput in;
        f32 keep = p->bot.offset;
        p->bot.offset = g64ps_hazard_lane(S.hazard, S.hazards, S.clock, p->body.x, p->body.z, g64pp_forward(&p->body),
                                          garib_lane(p, at.seg, keep));
        in = g64ps_drive(&p->bot, par, &p->body, &S.line, &at, others, n);
        p->bot.offset = keep;
        return in;
    }
}

/* The invincible cheat: a player's engines keep the wear they had (w0, w1) or less, and never burn. */
static void keep_engines(Pod *p, f32 w0, f32 w1) {
    if (p->kind != 1 || !(S.cheats & G64_POD_CHEAT_INVINCIBLE))
        return;
    p->body.wear[0] = w0 < p->body.wear[0] ? w0 : p->body.wear[0];
    p->body.wear[1] = w1 < p->body.wear[1] ? w1 : p->body.wear[1];
    p->body.fire[0] = p->body.fire[1] = 0;
}

/* 1 for a player's pod that drives itself: by the cheat, or because the computer plays that player and no script gives
   its buttons. */
static s32 self_driven(const Pod *p) {
    return (S.cheats & G64_POD_CHEAT_AUTOPILOT) || (G64IsBot(p->player) && !G64BotScripted(p->player));
}

/* A bot's pace: by its way ahead of the nearest player's pod still in the race (g64ps_pace). */
static f32 bot_pace(const Pod *p) {
    f32 best = 0.0f;
    s32 k, found = 0;
    for (k = 0; k < S.count; k++) {
        const Pod *o = &S.pod[k];
        f32 ahead;
        if (o->kind != 1 || o->finished || o->out)
            continue;
        ahead = progress(p) - progress(o);
        if (!found || g64pp_abs(ahead) < g64pp_abs(best))
            best = ahead, found = 1;
    }
    return found && S.phase == G64_POD_RACE ? g64ps_pace(best) : 1.0f;
}

/* The slipstream of the other pods at p. */
static void draft(Pod *p, const G64PPParams *par) {
    f32 most = 0.0f;
    s32 k;
    for (k = 0; k < S.count; k++) {
        const Pod *o = &S.pod[k];
        f32 d;
        if (o == p || !o->kind || o->respawn > 0 || o->out || g64pp_abs(o->body.y - p->body.y) > ROAD_ARCH_HIGH)
            continue;
        d = g64pp_draft_from(par, &p->body, o->body.x, o->body.z, o->body.vx, o->body.vz);
        most = d > most ? d : most;
    }
    g64pp_draft(&p->body, most);
}

static void race_frame(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    G64PPWorld w = the_world();
    s32 k, j;
    for (k = 0; k < S.count; k++) {
        Pod *p = &S.pod[k];
        G64PPParams par;
        G64PPInput in;
        f32 wear0, wear1;
        if (p->kind == 0 || p->out)
            continue;
        if (p->respawn > 0) {
            if (--p->respawn == 0)
                respawn(p);
            continue;
        }
        par = g64pp_params(p->stats);
        draft(p, &par);
        if (p->kind == 2)
            p->bot.pace = bot_pace(p);
        if (p->kind == 2 && (S.phase == G64_POD_RACE || S.phase == G64_POD_DONE) && S.line.count >= 2)
            in = bot_input(p, &par);
        else if (p->kind == 2)
            in = pod_input(0, 0, 0);
        else if ((S.phase == G64_POD_DONE || (p->finished && S.phase == G64_POD_RACE)) && S.line.count >= 2) {
            /* A player's finished pod drives on by itself, and so does every pod after the race's end. */
            if (!p->autoOn) {
                g64ps_bot_init(&p->bot, S.wantSkill, G64SessionSeed() ^ (u32)(p->player * 0x85EBCA6Bu));
                p->autoOn = 1;
            }
            in = bot_input(p, &par);
        }
        else if (S.phase == G64_POD_RACE && self_driven(p) && S.line.count >= 2 && !p->finished) {
            /* The autopilot: the pod drives itself as a bot of the race's skill does. */
            if (!p->autoOn) {
                g64ps_bot_init(&p->bot, S.wantSkill, G64SessionSeed() ^ (u32)(p->player * 0x85EBCA6Bu));
                p->autoOn = 1;
            }
            in = bot_input(p, &par);
            S.autoFrames++;
        } else if (S.phase == G64_POD_RACE && p->player < players && !p->finished) {
            u16 b = buttons[p->player];
            s8 x = stickX[p->player];
            /* A mirrored track is drawn flipped: the stick's x and the rolls turn over to match. */
            if (S.mirror) {
                x = x == -128 ? 127 : (s8)-x;
                b = (u16)((b & ~(B_CL | B_CR)) | ((b & B_CL) ? B_CR : 0) | ((b & B_CR) ? B_CL : 0));
            }
            in = pod_input(b, x, stickY[p->player]);
        }
        else
            in = pod_input(0, 0, 0);
        if (p->kind == 1 && p->player < players) {
            s32 l = (buttons[p->player] & B_L) != 0;
            p->lookBack = (buttons[p->player] & B_CD) != 0;
            if (l && !p->lWas)
                p->mapMode = (p->mapMode + 1) % 3;
            p->lWas = l;
        }
        wear0 = p->body.wear[0], wear1 = p->body.wear[1];
        {
            s32 boosted = p->body.boosting, burned[2], e;
            f32 worn = p->body.wear[0] + p->body.wear[1];
            burned[0] = p->body.fire[0] != 0, burned[1] = p->body.fire[1] != 0;
            p->brakeOn = in.brake != 0;
            g64pp_frame(&par, &p->body, &in, &w);
            if (p->body.wear[0] + p->body.wear[1] > worn)
                p->hurt += p->body.wear[0] + p->body.wear[1] - worn;
            S.boosts += !boosted && p->body.boosting;
            for (e = 0; e < 2; e++) {
                S.fires += !burned[e] && p->body.fire[e];
                S.outs += burned[e] && !p->body.fire[e];
                if (p->body.heat[e] > S.hottest)
                    S.hottest = p->body.heat[e];
            }
        }
        {
            s32 on = 0, j2;
            for (j2 = 0; j2 < S.strips && !on; j2++)
                on = g64ps_on_strip(&S.strip[j2], p->body.x, p->body.y - G64PP_HOVER, p->body.z);
            on = on && g64pp_strip(&par, &p->body);
            S.stripPushes += on && !p->onStrip;
            p->onStrip = on;
        }
        hazards_on(p);
        mode_pod(p);
        /* The players' cheats: engines that take no wear and never burn, and boost without heat. */
        keep_engines(p, wear0, wear1);
        if (p->kind == 1 && (S.cheats & G64_POD_CHEAT_BOOST))
            p->body.heat[0] = p->body.heat[1] = 0.0f;
        p->dist += g64pp_flat_speed(&p->body);
        follow_line(p);
        /* A bot held by a wall, or a pod on the autopilot: it comes back on the line, as after a fall. */
        if ((p->kind == 2 || (p->autoOn && self_driven(p))) && S.phase == G64_POD_RACE && !p->finished) {
            p->stuck = g64pp_flat_speed(&p->body) < 3.0f ? p->stuck + 1 : 0;
            if (p->stuck >= STUCK_FRAMES) {
                p->stuck = 0;
                p->respawn = RESPAWN_FRAMES;
                continue;
            }
        }
        if (p->body.hit > S.hardest)
            S.hardest = p->body.hit;
        /* A wrecked pod: it waits, then comes back with worn engines. */
        if (g64pp_wrecked(&p->body)) {
            p->wrecked = 1;
            p->blasts++;
            p->respawn = WRECK_FRAMES;
            S.wrecks++;
            continue;
        }
        /* Out of the level: too far below the last ground, or too long with none under it. A road goes down as far
           as it likes: over it, only the time without ground counts. */
        if ((!(on_road() && p->body.floorY > G64PP_NO_GROUND) && p->body.y < p->safe[1] - FALL_DEPTH) ||
            (p->body.air > AIR_OUT && p->body.floorY <= G64PP_NO_GROUND)) {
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
            if (S.pod[k].kind && S.pod[j].kind && !S.pod[k].respawn && !S.pod[j].respawn && !S.pod[k].out &&
                !S.pod[j].out) {
                Pod *a = &S.pod[k], *b = &S.pod[j];
                f32 aw0 = a->body.wear[0], aw1 = a->body.wear[1], bw0 = b->body.wear[0], bw1 = b->body.wear[1];
                g64pp_pair(&a->body, &b->body);
                keep_engines(a, aw0, aw1);
                keep_engines(b, bw0, bw1);
            }
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind)
            engines_trail(&S.pod[k]);
    rank();
    mode_frame();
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
    if (S.phase == G64_POD_PICK)
        pick_frame(buttons, stickX, players);
    else if (S.phase == G64_POD_GRID && ++S.clock >= COUNTDOWN) {
        S.phase = G64_POD_RACE;
        S.clock = 0;
    }
    if (S.phase == G64_POD_RACE) {
        s32 racing = 0, bots = 0, botsOut = 0, first = 0, k;
        s32 watch = S.mode == G64_POD_WATCH;
        S.clock++;
        S.raced++;
        /* The race ends when every player has finished, a while after the first, or a while after every bot has
           finished. Last Glove ends by its own rule (mode_frame). */
        for (k = 0; k < S.count; k++) {
            racing += S.pod[k].kind == 1 && !S.pod[k].finished;
            bots += S.pod[k].kind == 2;
            botsOut += S.pod[k].kind == 2 && !S.pod[k].finished;
            if (S.pod[k].finished && (first == 0 || S.pod[k].finishClock < first))
                first = S.pod[k].finishClock;
        }
        if (bots > 0 && botsOut == 0 && S.botsDone == 0)
            S.botsDone = S.clock;
        if (S.mode != G64_POD_LAST_GLOVE &&
            ((S.firstFinish > 0 && (racing == 0 || S.clock - S.firstFinish >= FINISH_WAIT)) ||
             (S.botsDone > 0 && S.clock - S.botsDone >= (watch ? WATCH_WAIT : FINISH_WAIT)) ||
             (watch && first > 0 && S.clock - first >= WATCH_LONG))) {
            S.phase = G64_POD_DONE;
            S.doneAt = S.clock;
        }
    } else if (S.phase == G64_POD_DONE) {
        S.clock++;
    }
    /* A player who joins during the race: parked, and a pod at the back of the grid. On a full grid they take the
       pod of the bot in the last place, where it is. */
    for (p = 0; p < players; p++)
        if (S.mode == G64_POD_WATCH) {
            /* A watched race: a player who joins is parked, and watches. */
            if (G64HasPlayer(p) && !G64ForgeParked(p) && G64ForgePark(p))
                S.parked |= 1u << p;
        } else if (G64HasPlayer(p) && pod_of(p) != NULL && !G64ForgeParked(p)) {
            /* A level's opening scene held the glove when the race began. */
            if (G64ForgePark(p))
                S.parked |= 1u << p;
        } else if (G64HasPlayer(p) && pod_of(p) == NULL && (S.count < PODS || last_bot() != NULL) && G64ForgePark(p)) {
            Pod *pod;
            S.parked |= 1u << p;
            if (S.count < PODS) {
                pod = &S.pod[S.count];
                memset(pod, 0, sizeof *pod);
                pod->color = p % PODS;
                pod->kind = 1;
                pod->player = p;
                set_racer(pod, player_racer(p));
                place_pod(pod, S.count);
                S.count++;
            } else {
                pod = last_bot();
                memset(&pod->bot, 0, sizeof pod->bot);
                pod->stuck = 0;
                pod->cut = 0;
                pod->kind = 1;
                pod->player = p;
                set_racer(pod, player_racer(p));
                S.botTaken++;
            }
        } else if (G64HasPlayer(p) && pod_of(p) == NULL && !G64ForgeParked(p) && G64ForgePark(p)) {
            /* A full grid with no bot left to take over: the player is parked, and watches until the next race. */
            S.parked |= 1u << p;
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
    /* Each pod's model, also after the level's heap was set up again. */
    for (p = 0; p < S.count; p++)
        if (S.pod[p].kind)
            need_model(S.pod[p].racer);
    race_frame(buttons, stickX, stickY, players);
}

u32 G64PodInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    if (!S.on || (S.phase != G64_POD_OFF && S.level != gameInfo.level)) {
        /* Off, or the level changed: once, the gloves come back. */
        if (S.phase != G64_POD_OFF)
            stop_race();
        return 0;
    }
    /* A script that asks for another level turns the race on for that request alone (game.pod_next is only taken with
       it on). The players leave this level: no race starts here, and no race's screen shows. */
    if (S.phase == G64_POD_OFF && S.nextLevel > 0)
        return 0;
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

/* ---- A watched race: what this machine's camera director reads (src/client/podwatch.h). These read the race and
   the level, and change nothing in the game. */

s32 G64PodWatching(s32 player) {
    const Pod *p;
    if (!G64PodRunning() || S.phase == G64_POD_WAIT || S.phase == G64_POD_PICK)
        return 0;
    p = pod_of(player);
    /* A watched race, or a player who joined a full grid: no pod of their own. */
    if (S.mode == G64_POD_WATCH || p == NULL)
        return p == NULL;
    /* Last Glove: a racer who is out watches the others. */
    return p->out && S.clock - p->finishClock >= OUT_VIEW;
}

s32 G64PodWatchRace(G64PodWatchInfo *out) {
    s32 k;
    memset(out, 0, sizeof *out);
    if (!G64PodRunning() || S.phase == G64_POD_WAIT)
        return 0;
    out->count = S.count;
    out->laps = S.laps;
    out->phase = S.phase;
    out->frame = S.frame;
    out->points = S.line.count;
    out->loop = S.line.loop;
    for (k = 0; k < S.count; k++) {
        const Pod *p = &S.pod[k];
        G64PodWatchPod *o = &out->pod[k];
        o->kind = p->out ? 0 : p->kind;
        o->racer = p->racer;
        o->place = p->place;
        o->lap = p->lap;
        o->finished = p->finished;
        o->state = (p->wrecked ? 1 : 0) | (p->respawn > 0 ? 2 : 0) | (p->body.boosting ? 4 : 0);
        o->seg = p->seg;
        o->x = p->body.x, o->y = p->body.y, o->z = p->body.z;
        o->fx = p->body.fx, o->fz = p->body.fz;
        o->vx = p->body.vx, o->vz = p->body.vz;
    }
    return 1;
}

s32 G64PodRoadPoint(s32 k, f32 out[4]) {
    if (!on_road() || k < 0 || k >= S.line.count)
        return 0;
    out[0] = S.line.pt[k].x, out[1] = S.line.pt[k].y, out[2] = S.line.pt[k].z, out[3] = S.line.pt[k].w;
    return 1;
}

void G64PodWatchSet(s32 pod, s32 fov) {
    watchPod = pod;
    watchFov = fov < 15 ? 15 : fov > 100 ? 100 : fov;
}

#define SIGHT_STEPS 16
#define SIGHT_OVER 3000.0f  /* the level's floors this far over a camera count as over it */
#define SIGHT_CLEAR 6.0f    /* a camera stays this far over a floor */
#define SIGHT_POST 30.0f    /* and this far from an arch's post */

s32 G64PodSight(const f32 eye[3], const f32 at[3]) {
    s32 bad = 0, k;
    Vec3 a, d, top, *floor;
    Platform *plat;
    Actor *act;
    CollFace *best = NULL;
    f32 t = 1.0f, len2, alt;
    if (!G64PodRunning())
        return 0;
    if (on_road()) {
        G64RDPlace pl;
        if (g64rd_locate(&S.line, eye[0], eye[2], eye[1], &pl)) {
            f32 out = pl.w + ROAD_WALL_OUT;
            /* Under the road, or in its wall. */
            if (pl.dist <= out + SIGHT_CLEAR && eye[1] < pl.y + SIGHT_CLEAR)
                bad |= G64_POD_SIGHT_UNDER_ROAD;
            else if (pl.dist > pl.w - SIGHT_CLEAR && pl.dist < out + SIGHT_CLEAR &&
                     eye[1] < pl.y + ROAD_WALL_HIGH + SIGHT_CLEAR)
                bad |= G64_POD_SIGHT_IN_WALL;
        }
        /* In an arch's post or its beam. */
        for (k = 0; k < S.line.count; k += ROAD_ARCH_EVERY) {
            const G64PSLine *l = &S.line;
            const G64PSPoint *p = &l->pt[k], *q = &l->pt[g64ps_wrap(l, k - 1)], *n = &l->pt[g64ps_wrap(l, k + 1)];
            f32 dx = n->x - q->x, dz = n->z - q->z, len = g64pp_sqrt(dx * dx + dz * dz), ex, ez, along, side;
            if (len < 0.01f || eye[1] > p->y + ROAD_ARCH_HIGH + ROAD_ARCH_THICK + SIGHT_CLEAR)
                continue;
            ex = eye[0] - p->x, ez = eye[2] - p->z;
            along = (ex * dx + ez * dz) / len;
            side = (ex * -dz + ez * dx) / len;
            side = side < 0.0f ? -side : side;
            if (along < -SIGHT_POST || along > SIGHT_POST || side > p->w + ROAD_WALL_OUT + ROAD_ARCH_THICK + SIGHT_POST)
                continue;
            if (side > p->w + ROAD_WALL_OUT - SIGHT_POST || eye[1] > p->y + ROAD_ARCH_HIGH - SIGHT_POST)
                bad |= G64_POD_SIGHT_IN_WALL;
        }
        /* The road between the camera and what it shows: a part of the path under the road, or behind its wall. */
        for (k = 1; k < SIGHT_STEPS; k++) {
            f32 f = (f32)k / (f32)SIGHT_STEPS, x = eye[0] + (at[0] - eye[0]) * f, y = eye[1] + (at[1] - eye[1]) * f;
            f32 z = eye[2] + (at[2] - eye[2]) * f;
            if (!g64rd_locate(&S.line, x, z, y, &pl))
                break;
            if ((pl.dist <= pl.w + ROAD_WALL_OUT && y < pl.y + 1.0f) ||
                (pl.dist > pl.w && pl.dist < pl.w + ROAD_WALL_OUT && y < pl.y + ROAD_WALL_HIGH)) {
                bad |= G64_POD_SIGHT_ROAD;
                break;
            }
        }
    }
    /* The level's floors over the camera, or right under it. */
    top.x = eye[0], top.y = eye[1] + SIGHT_OVER, top.z = eye[2];
    alt = Altitude(&top, &floor, &plat, NULL);
    if (alt >= 0.0f && top.y - alt > eye[1] - SIGHT_CLEAR)
        bad |= G64_POD_SIGHT_UNDER_LEVEL;
    /* A face of the level between the camera and what it shows. */
    a.x = eye[0], a.y = eye[1], a.z = eye[2];
    d.x = at[0] - eye[0], d.y = at[1] - eye[1], d.z = at[2] - eye[2];
    len2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (len2 > 0.0f && len2 < 4.0e8f) {
        for (act = collisionList.head.collNext; act != &collisionList.head; act = act->collNext)
            if (sweep_near(&act->pos, act->radius, &a, &d, len2))
                sweep_faces(act->faces, act->inst->obj->mesh->numFaces, &a, &d, &t, &best, 1);
        for (plat = platformList.head.next; plat != &platformList.head; plat = plat->next)
            if (!(plat->flags & 0x84) && sweep_near(&plat->actor.pos, plat->actor.radius, &a, &d, len2))
                sweep_faces(plat->actor.faces, plat->actor.inst->obj->mesh->numFaces, &a, &d, &t, &best, 1);
        if (best != NULL)
            bad |= G64_POD_SIGHT_LEVEL;
    }
    return bad;
}

s32 G64PodNextDue(void) {
    return G64PodRunning() && S.phase == G64_POD_DONE && S.autoNext > 0 && S.clock - S.doneAt >= S.autoNext * 20;
}

/* ---- The view */

static s32 flicker(s32 seed, s32 n);

#define CAM_BACK 95.0f
#define CAM_UP 34.0f
#define CAM_AHEAD 160.0f
#define CAM_WALL 14.0f /* the camera's least way from a road's wall */
#define CAM_WALL_UP 0.2f /* its rise for each unit that the wall moves it in */
/* The camera at speed, as films show speed: it comes closer and lower while the lens opens (G64PodLens), the pod
   pulls away from it at a boost's start, it trails the pod's turn, and it shakes. All of it is the view's own: it
   reads the pod and writes nothing. */
#define CAM_BACK_FAST 66.0f
#define CAM_UP_FAST 21.0f
#define CAM_BOOST_LAG 34.0f  /* farther back at a boost's start */
#define CAM_BOOST_FRAMES 24  /* the frames in which the camera catches up */
#define CAM_TRAIL 0.45f      /* the share of the way the pod moves in the camera's direction */
#define CAM_SHAKE 1.1f       /* units at top speed */
#define CAM_SHAKE_BOOST 2.4f /* and in a boost */

s32 G64PodView(s32 player, f32 eye[3], f32 look[3]) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    f32 fx, fz, sp, vx, vz, bx, bz, top, share, back, up, shake;
    if (p == NULL || S.phase == G64_POD_WAIT || G64PodWatching(player))
        return 0;
    if (S.phase == G64_POD_PICK) {
        /* The select: the camera swings from the pod's front to its back and again, on the side of the road's middle.
           The angle's sine and cosine come from a short series, as the roll's do. */
        f32 t = (f32)(S.frame % PICK_SWING) * 2.0f / (f32)PICK_SWING, a, a2, sa, ca, ox, oz;
        G64RDPlace pl;
        t = t > 1.0f ? 2.0f - t : t;
        a = 0.3f + t * t * (3.0f - 2.0f * t) * 2.5f, a2 = a * a;
        /* From the front toward the pod's right for a positive angle: the right is (-fz, fx). */
        if (on_road() && g64rd_locate(&S.line, p->body.x, p->body.z, p->body.y, &pl) &&
            pl.nx * -p->body.fz + pl.nz * p->body.fx < 0.0f)
            a = -a;
        sa = a * (1.0f - a2 / 6.0f * (1.0f - a2 / 20.0f * (1.0f - a2 / 42.0f * (1.0f - a2 / 72.0f))));
        ca = 1.0f - a2 / 2.0f * (1.0f - a2 / 12.0f * (1.0f - a2 / 30.0f * (1.0f - a2 / 56.0f)));
        ox = p->body.fx * ca - p->body.fz * sa;
        oz = p->body.fz * ca + p->body.fx * sa;
        look[0] = p->body.x + p->body.fx * 30.0f;
        look[1] = p->body.y + 2.0f;
        look[2] = p->body.z + p->body.fz * 30.0f;
        eye[0] = look[0] + ox * 120.0f;
        eye[1] = p->body.y + 40.0f;
        eye[2] = look[2] + oz * 120.0f;
        return 1;
    }
    fx = p->body.fx, fz = p->body.fz;
    vx = p->body.vx, vz = p->body.vz;
    sp = g64pp_sqrt(vx * vx + vz * vz);
    top = g64pp_params(p->stats).top;
    share = top > 0.0f ? g64pp_clamp(sp / top, 0.0f, 1.0f) : 0.0f;
    /* The camera trails a turn: at speed it stands partly behind the way the pod moves, and the pod shows its
       side in a turn and a slide. */
    if (sp > 1.0f && !p->lookBack) {
        f32 mx = fx + (vx / sp - fx) * CAM_TRAIL * share, mz = fz + (vz / sp - fz) * CAM_TRAIL * share;
        f32 ml = g64pp_sqrt(mx * mx + mz * mz);
        if (ml > 0.2f)
            bx = mx / ml, bz = mz / ml;
        else
            bx = fx, bz = fz;
    } else
        bx = fx, bz = fz;
    if (p->lookBack)
        fx = -fx, fz = -fz, bx = fx, bz = fz;
    back = CAM_BACK + (CAM_BACK_FAST - CAM_BACK) * share;
    up = CAM_UP + (CAM_UP_FAST - CAM_UP) * share;
    if (p->body.boosting && p->body.boostTime < CAM_BOOST_FRAMES && !p->lookBack) {
        /* A boost's start: the pod leaps ahead of the camera, which catches up. */
        f32 t = (f32)p->body.boostTime / (f32)CAM_BOOST_FRAMES, in = t < 0.2f ? t * 5.0f : (1.0f - t) / 0.8f;
        back += CAM_BOOST_LAG * in;
    }
    /* The camera sits behind and above, and looks ahead along the way the pod moves, a little farther with speed. */
    eye[0] = p->body.x - bx * back;
    eye[1] = p->body.y + up;
    eye[2] = p->body.z - bz * back;
    look[0] = p->body.x + fx * (CAM_AHEAD + sp * 2.0f);
    look[1] = p->body.y + 8.0f;
    look[2] = p->body.z + fz * (CAM_AHEAD + sp * 2.0f);
    /* The camera stays inside the road's walls. */
    if (on_road()) {
        G64RDPlace pl;
        if (g64rd_locate(&S.line, eye[0], eye[2], p->body.y, &pl) && pl.dist > pl.w - CAM_WALL) {
            f32 in = pl.dist - (pl.w - CAM_WALL);
            eye[0] += pl.nx * in, eye[2] += pl.nz * in;
            /* Nearer to the pod, it looks from higher up. */
            eye[1] += in * CAM_WALL_UP;
        }
    }
    /* The shake: from the top three tenths of the speed on, and stronger in a boost. The look point moves with the
       eye, less. */
    shake = share > 0.7f ? (share - 0.7f) / 0.3f * CAM_SHAKE : 0.0f;
    if (p->body.boosting)
        shake = CAM_SHAKE_BOOST;
    if (shake > 0.0f && S.phase == G64_POD_RACE && !p->wrecked && p->respawn == 0) {
        f32 sx = (f32)(flicker(7001 + p->color, 201) - 100) / 100.0f * shake;
        f32 sy = (f32)(flicker(7002 + p->color, 201) - 100) / 100.0f * shake;
        eye[0] += -bz * sx, eye[2] += bx * sx, eye[1] += sy;
        look[0] += -bz * sx * 0.5f, look[2] += bx * sx * 0.5f, look[1] += sy * 0.5f;
    }
    return 1;
}

/* The view's lens, for a view draw only (its writes are thrown away): the field of view opens with the pod's speed,
   and wider in a boost. On a road the far plane is far enough for the road ahead, and the level's fog is off: the
   way ahead must show. */
#define LENS_REST 56.0f
#define LENS_FAST 88.0f
#define LENS_BOOST 104.0f
#define LENS_FAR 16000
extern s16 fieldOfView;
extern s16 farPlaneDist;
extern Actor fadeOverlay;
#define FLASH_ALPHA 70 /* a flash of lightning in a race: the road shows through it */
#define FLASH_AFTER 40 /* the level's own fade is over this many frames after the race began to wait */
void G64PodLens(s32 player) {
    const Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    f32 top, share, fov;
    if (G64PodRunning()) {
        /* The fade's overlay covers a wide lens, as the game sets it for its own (main.c). */
        fadeOverlay.scale.x = fadeOverlay.scale.y = fadeOverlay.scale.z = 4.0f;
        if (gameInfo.fade2 == 0 && S.frame > FLASH_AFTER && fadeOverlay.alpha > FLASH_ALPHA)
            fadeOverlay.alpha = FLASH_ALPHA;
    }
    if (G64PodWatching(player)) {
        fieldOfView = (s16)watchFov;
        if (on_road()) {
            if (farPlaneDist < LENS_FAR)
                farPlaneDist = LENS_FAR;
            fog.on = 0;
        }
        return;
    }
    if (p == NULL || S.phase == G64_POD_WAIT)
        return;
    if (S.phase == G64_POD_PICK) {
        /* The game's lens. A level's fog can be black or red up to the camera. */
        if (on_road())
            fog.on = 0;
        return;
    }
    top = g64pp_params(p->stats).top;
    share = top > 0.0f ? g64pp_flat_speed(&p->body) / top : 0.0f;
    fov = LENS_REST + (LENS_FAST - LENS_REST) * g64pp_clamp(share, 0.0f, 1.0f);
    if (share > 1.0f)
        fov += (LENS_BOOST - LENS_FAST) * g64pp_clamp((share - 1.0f) / 0.4f, 0.0f, 1.0f);
    fieldOfView = (s16)fov;
    if (on_road()) {
        if (farPlaneDist < LENS_FAR)
            farPlaneDist = LENS_FAR;
        fog.on = 0;
    }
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
    gDPSetPrimColor(glistp++, 0, 0, (u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb, primA);
}

/* 1 when the frame's graphics list has room for n more commands. The list holds 20000 for the whole frame
   (CleanupAndSendDisplayList): a shape that would not fit is left out. */
#define GFX_ROOM 18500
static s32 gfx_room(s32 n) {
    return (s32)(glistp - dynamicp->glist) + n <= GFX_ROOM;
}

/* The name of the next matrix, or 0 for none. The renderer blends a named matrix between two game frames only with
   the same name's (G_NOOP 6 in gfx_dl.c). A pod is many copies of a few shapes close together, and it moves farther
   in a frame than they lie apart: without names the renderer pairs a part with another part, and the pod shakes. */
static u32 mtxName;

static void name_set(u32 name) {
    mtxName = name;
    if (name == 0 && gfx_room(1)) {
        glistp->words.w0 = 0xC0000006;
        glistp->words.w1 = 0;
        glistp++;
    }
}

/* Gives the next matrix its name. Call it once room for the shape is sure. */
static void name_next(void) {
    if (mtxName == 0)
        return;
    glistp->words.w0 = 0xC0000006;
    glistp->words.w1 = mtxName++;
    glistp++;
}

/* The farthest move in a game frame that the renderer still blends (G_NOOP 7 in gfx_dl.c). Its own limits are for
   Glover's speeds. */
#define BLEND_MOVE_LIMIT 400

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
    if (!gfx_room(13))
        return;
    mtx = NextObjectMtx();
    if (mtx == NULL)
        return;
    guMtxF2L(m.m, mtx);
    name_next();
    prim(rgb);
    gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    gSPVertex(glistp++, shapeVtx, BOX_VERTS, 0);
    for (k = 0; k < 6; k++)
        gSP2Triangles(glistp++, k * 4, k * 4 + 1, k * 4 + 2, 0, k * 4, k * 4 + 2, k * 4 + 3, 0);
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
}

/* A set's cockpit (part 0), engine (part 1) or pilot (part 2) at c, with its axes along r, u and f, times the
   primitive color. A set is a racer's models, its far models or the effects' shapes. */
static void model(s32 set, s32 part, const f32 c[3], const f32 r[3], const f32 u[3], const f32 f[3], u32 rgb) {
    const G64PodMesh *m = &g64PodMeshes[set * 3 + part];
    const Vtx *v = modelVtx[set];
    s32 base = g64PodBatches[g64PodMeshes[set * 3].first].vert, k, t;
    f32 sc = 1.0f / (f32)G64_POD_MODEL_SCALE;
    Matrix mm;
    Mtx *mtx;
    if (v == NULL || !gfx_room(m->count * 18 + 7))
        return;
    for (k = 0; k < 3; k++) {
        mm.m[0][k] = r[k] * sc;
        mm.m[1][k] = u[k] * sc;
        mm.m[2][k] = f[k] * sc;
        mm.m[3][k] = c[k];
    }
    mm.m[0][3] = mm.m[1][3] = mm.m[2][3] = 0.0f;
    mm.m[3][3] = 1.0f;
    mtx = NextObjectMtx();
    if (mtx == NULL)
        return;
    guMtxF2L(mm.m, mtx);
    name_next();
    prim(rgb);
    gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    for (k = m->first; k < m->first + m->count; k++) {
        const G64PodBatch *b = &g64PodBatches[k];
        gSPVertex(glistp++, &v[b->vert - base], b->verts, 0);
        for (t = b->tri; t + 1 < b->tri + b->tris; t += 2)
            gSP2Triangles(glistp++, g64PodTris[t][0], g64PodTris[t][1], g64PodTris[t][2], 0, g64PodTris[t + 1][0],
                          g64PodTris[t + 1][1], g64PodTris[t + 1][2], 0);
        if (t < b->tri + b->tris)
            gSP1Triangle(glistp++, g64PodTris[t][0], g64PodTris[t][1], g64PodTris[t][2], 0);
    }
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

/* An engine's color: darker with wear, red with heat, orange while it burns. */
static u32 wear_color(u32 rgb, f32 wear, f32 heat, s32 fire) {
    s32 r = (s32)(rgb >> 16) & 255, g = (s32)(rgb >> 8) & 255, b = (s32)rgb & 255;
    s32 keep = 256 - (s32)(wear * 1.2f), hot = (s32)((heat - 50.0f) * 4.0f);
    if (fire)
        return (fire & 4) ? 0xFF6010 : 0xFFC020;
    r = r * keep >> 8, g = g * keep >> 8, b = b * keep >> 8;
    if (hot > 0) {
        hot = hot > 200 ? 200 : hot;
        g = g * (256 - hot * 2 / 3) >> 8, b = b * (256 - hot) >> 8;
    }
    return (u32)(r << 16 | g << 8 | b);
}

/* One of the effects' shapes (g64podmodels.h: 0 a flame that points along -f, 1 a puff, 2 a flat shadow) at c, sx
   wide, sy high and sz long, in a color and an alpha. */
static void shape(s32 part, const f32 c[3], const f32 r[3], const f32 u[3], const f32 f[3], f32 sx, f32 sy, f32 sz,
                  u32 rgb, s32 alpha) {
    f32 r2[3], u2[3], f2[3];
    s32 k;
    for (k = 0; k < 3; k++)
        r2[k] = r[k] * sx / 100.0f, u2[k] = u[k] * sy / 100.0f, f2[k] = f[k] * sz / 100.0f;
    primA = (u8)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha);
    model(G64_POD_EFFECTS, part, c, r2, u2, f2, rgb);
    primA = 255;
}

/* A puff: a shape with no facing of its own. */
static void puff(f32 x, f32 y, f32 z, f32 size, u32 rgb, s32 alpha) {
    static const f32 r[3] = {1.0f, 0.0f, 0.0f}, u[3] = {0.0f, 1.0f, 0.0f}, f[3] = {0.0f, 0.0f, 1.0f};
    f32 c[3];
    c[0] = x, c[1] = y, c[2] = z;
    shape(1, c, r, u, f, size, size, size, rgb, alpha);
}

/* A number from 0 to n - 1 that changes with the race's frame and differs from seed to seed: the effects' flicker.
   It reads the race's state and changes nothing. */
static s32 flicker(s32 seed, s32 n) {
    u32 h = (u32)(S.frame * 2654435761u) ^ (u32)(seed * 40503u);
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return (s32)(h % (u32)n);
}

/* A wrecked pod: its parts fly out and fall, then the dark cockpit lies there until the pod comes back. */
static void draw_wreck(const Pod *p) {
    static const s8 parts[6][3] = {{0, 5, 0}, {3, 3, 2}, {-3, 4, 2}, {2, 6, -3}, {-2, 3, -3}, {1, 7, 1}};
    const G64PPBody *b = &p->body;
    f32 c[3], r[3], u[3], f[3];
    s32 t = WRECK_FRAMES - p->respawn, k;
    r[0] = 1.0f, r[1] = 0.0f, r[2] = 0.0f;
    u[0] = 0.0f, u[1] = 1.0f, u[2] = 0.0f;
    f[0] = 0.0f, f[1] = 0.0f, f[2] = 1.0f;
    if (t < BOOM_FRAMES * 2) {
        for (k = 0; k < 6; k++) {
            f32 fall = parts[k][1] * (f32)t * 1.6f - 0.22f * (f32)(t * t);
            c[0] = b->x + parts[k][0] * (f32)t * 2.4f;
            c[1] = b->y + (fall > -8.0f ? fall : -8.0f);
            c[2] = b->z + parts[k][2] * (f32)t * 2.4f;
            box(c, r, u, f, 5.0f + (f32)(k & 1) * 3.0f, 4.0f, 7.0f, k & 1 ? g64prRacers[p->racer].color : 0x383430);
        }
    }
    r[0] = b->fz, r[2] = -b->fx;
    f[0] = b->fx, f[2] = b->fz;
    c[0] = b->x, c[1] = b->y - 4.0f, c[2] = b->z;
    box(c, r, u, f, 16.0f, 7.0f, 26.0f, 0x282420);
}

/* The color the pod's parts are drawn in: white, or a ghost's. */
static u32 podTint = 0xFFFFFF;

/* The pods drawn with all their parts in this view, and which they were. A view shows its own pod and the nearest
   few others in full; the rest, and every pod in a draw that no one sees, get the far models. */
#define FULL_NEAR 700.0f
#define FULL_MOST 5
static s32 podsFull;
static u8 podFull[PODS];

static s32 pod_full(const Pod *p) {
    const Pod *me;
    f32 dx, dz;
    if (!g64ViewDraw || podTint != 0xFFFFFF)
        return 0;
    me = view_pod();
    if (me == NULL)
        return 0;
    if (me == p)
        return 1;
    dx = p->body.x - me->body.x, dz = p->body.z - me->body.z;
    if (dx * dx + dz * dz > FULL_NEAR * FULL_NEAR || podsFull >= FULL_MOST)
        return 0;
    podsFull++;
    return 1;
}

/* The pod's axes: the facing with the nose's tilt, the side, and up with the roll. The roll's turn is a quarter
   circle at 1; its sine and cosine come from a short series. */
static void pod_axes(const G64PPBody *b, f32 r[3], f32 u[3], f32 f[3]) {
    f32 a = b->roll * 1.5707963f, a2 = a * a, sr, cr;
    sr = a * (1.0f - a2 / 6.0f * (1.0f - a2 / 20.0f * (1.0f - a2 / 42.0f)));
    cr = 1.0f - a2 / 2.0f * (1.0f - a2 / 12.0f * (1.0f - a2 / 30.0f));
    f[0] = b->fx, f[1] = -b->pitch * 0.15f, f[2] = b->fz;
    r[0] = b->fz * cr, r[1] = sr, r[2] = -b->fx * cr;
    u[0] = -b->fz * sr, u[1] = cr, u[2] = b->fx * sr;
}

/* How far a hovering part rides up or down now: a slow wave of its own for each part. */
static f32 hover_bob(const Pod *p, s32 part) {
    s32 t = (S.frame + p->color * 5 + part * 7) % 24;
    return (f32)(t < 12 ? t : 24 - t) * 0.12f - 0.72f;
}

/* An engine's place as it is drawn: its place in the race, with its hover. */
static void engine_at(const Pod *p, s32 e, f32 at[3]) {
    at[0] = p->eng[e][0], at[1] = p->eng[e][1] + (podTint == 0xFFFFFF ? hover_bob(p, e + 1) : 0.0f), at[2] = p->eng[e][2];
}

static void draw_pod(const Pod *p) {
    const G64PPBody *b = &p->body;
    f32 f[3], r[3], u[3], c[3], eng[2][3], from[3], top = g64pp_params(p->stats).top, share;
    s32 e, k, full, set;
    u32 cable = g64prRacers[p->racer].color;
    if (p->respawn > 0 && !p->wrecked && (p->respawn & 2))
        return;
    if (p->wrecked) {
        if (mtxName)
            mtxName += 0x8000;
        draw_wreck(p);
        return;
    }
    full = pod_full(p);
    /* The far model's shapes have other names than the full model's. */
    if (mtxName && !full)
        mtxName += 0x4000;
    if (podTint == 0xFFFFFF && p >= S.pod && p < S.pod + PODS)
        podFull[p - S.pod] = (u8)full;
    set = full ? p->racer : G64_POD_FAR + p->racer;
    share = top > 0.0f ? g64pp_clamp(g64pp_flat_speed(b) / top, 0.0f, 1.0f) : 0.0f;
    pod_axes(b, r, u, f);
    c[0] = b->x, c[1] = b->y + (podTint == 0xFFFFFF ? hover_bob(p, 0) : 0.0f), c[2] = b->z;
    model(set, 0, c, r, u, f, podTint);
    /* A pilot drawn from scratch sits on the seat, with the cockpit's roll. */
    if (g64PodMeshes[p->racer * 3 + 2].count > 0) {
        f32 seat[3], big = (S.cheats & G64_POD_CHEAT_HEADS) && podTint == 0xFFFFFF ? 2.0f : 1.0f, r2[3], u2[3], f2[3];
        for (k = 0; k < 3; k++) {
            seat[k] = c[k] + u[k] * PILOT_SEAT;
            r2[k] = r[k] * big, u2[k] = u[k] * big, f2[k] = f[k] * big;
        }
        model(set, 2, seat, r2, u2, f2, podTint);
    }
    for (k = 0; k < 3; k++)
        from[k] = c[k] + f[k] * 12.0f;
    for (e = 0; e < 2; e++) {
        f32 to[3], mid[3], side = e ? -1.0f : 1.0f;
        engine_at(p, e, eng[e]);
        model(set, 1, eng[e], r, u, f, wear_color(podTint, b->wear[e], b->heat[e], b->fire[e]));
        /* The cable from the cockpit's hitch to the engine's back: it hangs at rest and pulls straight at speed. */
        for (k = 0; k < 3; k++) {
            to[k] = eng[e][k] - f[k] * 12.0f - r[k] * side * 2.0f;
            mid[k] = (from[k] + r[k] * side * 4.5f + to[k]) * 0.5f;
        }
        mid[1] -= 5.0f * (1.0f - share);
        if (full) {
            f32 hitch[3];
            for (k = 0; k < 3; k++)
                hitch[k] = from[k] + r[k] * side * 4.5f;
            beam(hitch, mid, 1.1f, cable);
            beam(mid, to, 1.1f, cable);
        } else {
            beam(from, to, 1.5f, cable);
        }
        /* The air brake: a flap that stands out from each engine while the pilot brakes. */
        if (full && p->brakeOn) {
            f32 flap[3];
            for (k = 0; k < 3; k++)
                flap[k] = eng[e][k] + r[k] * side * 9.0f - f[k] * 6.0f;
            box(flap, r, u, f, 7.0f, 6.0f, 1.2f, cable);
        }
    }
    /* The binder: the bright line that holds the engines together. Its glow comes in the glow pass. */
    {
        f32 a[3], z[3];
        for (k = 0; k < 3; k++) {
            a[k] = eng[0][k] + f[k] * 6.0f - r[k] * 5.0f;
            z[k] = eng[1][k] + f[k] * 6.0f + r[k] * 5.0f;
        }
        beam(a, z, full ? 0.45f : 1.0f, full ? 0xFFFFFF : cable);
    }
}

/* ---- Pods and barriers in the camera's way: between a player's chase camera and that player's pod they hide the road.
   They are drawn see-through, and a part right at the camera isn't drawn at all. In a view only. */
enum { VEIL_NONE, VEIL_THIN, VEIL_GONE };
#define VEIL_ALPHA 60
#define VEIL_BACK 60.0f  /* from this far behind the camera */
#define VEIL_NEAR 55.0f  /* a part nearer than this isn't drawn */
#define VEIL_SIDE 75.0f  /* the way to each side of the line from the camera to the pod */
#define VEIL_LINE 24.0f  /* and beside the pod itself */

#define VEIL_CHASE 130.0f /* a watcher's camera this near its pod follows it: what is between the two is in the way */
#define VEIL_WATCH 110.0f /* and what is this near any watcher's camera */

/* The eye of the view being drawn and the pod it shows; NULL when nothing can be in its way. */
static const Pod *veil_eye(f32 eye[3]) {
    const Pod *me;
    f32 look[3];
    if (!g64ViewDraw || S.phase == G64_POD_WAIT)
        return NULL;
    if (G64PodWatching(hudPlayer)) {
        me = view_pod();
        eye[0] = camera.pos.x, eye[1] = camera.pos.y, eye[2] = camera.pos.z;
        return me;
    }
    me = pod_of(hudPlayer);
    return me != NULL && G64PodView(hudPlayer, eye, look) ? me : NULL;
}

/* How a part at a place is in the camera's way. */
static s32 covers(const f32 *at) {
    const Pod *me;
    f32 eye[3], dx, dz, len, x, z, along, side;
    me = veil_eye(eye);
    if (me == NULL)
        return VEIL_NONE;
    dx = me->body.x - eye[0], dz = me->body.z - eye[2];
    len = g64pp_sqrt(dx * dx + dz * dz);
    if (len < 1.0f || at[1] > eye[1] + 90.0f || at[1] < eye[1] - 90.0f)
        return VEIL_NONE;
    x = at[0] - eye[0], z = at[2] - eye[2];
    if (len > VEIL_CHASE && G64PodWatching(hudPlayer)) {
        f32 d2 = x * x + z * z;
        return d2 < VEIL_NEAR * VEIL_NEAR ? VEIL_GONE : d2 < VEIL_WATCH * VEIL_WATCH ? VEIL_THIN : VEIL_NONE;
    }
    along = (x * dx + z * dz) / len;
    side = g64pp_abs((x * dz - z * dx) / len);
    if (along < -VEIL_BACK || along > len || side > VEIL_SIDE || (along > len * 0.7f && side > VEIL_LINE))
        return VEIL_NONE;
    return along < VEIL_NEAR ? VEIL_GONE : VEIL_THIN;
}

static s32 pod_veil(const Pod *p) {
    f32 c[3];
    s32 worst, e, v;
    if (!g64ViewDraw || p == view_pod())
        return VEIL_NONE;
    /* The racer select shows the player's own pod alone. */
    if (S.phase == G64_POD_PICK)
        return VEIL_GONE;
    c[0] = p->body.x, c[1] = p->body.y, c[2] = p->body.z;
    worst = covers(c);
    for (e = 0; e < 2; e++) {
        v = covers(p->eng[e]);
        worst = v > worst ? v : worst;
    }
    return worst;
}

/* 1 for a pilot whose pod is in the camera's way in the view being drawn: it isn't drawn (object.c). */
s32 G64PodActorHidden(Actor *a) {
    s32 k;
    if (!g64ViewDraw || a == NULL || !G64PodRunning())
        return 0;
    for (k = 0; k < PODS && k < S.count; k++)
        if (pilotActor[k] != NULL && a == pilotActor[k])
            return pod_veil(&S.pod[k]) != VEIL_NONE;
    return 0;
}

/* A pod's lights and smoke, drawn after every pod's solid parts, see-through: its shadow, the engines' flames,
   the binder's glow and sparks, heat, smoke from worn engines, the sparks of a repair, and dust or spray behind
   it. They are drawn in a view only. */
static void draw_pod_glow(const Pod *p, s32 full) {
    const G64PPBody *b = &p->body;
    f32 f[3], r[3], u[3], eng[2][3], top = g64pp_params(p->stats).top, share, flat[3], side[3], up[3];
    u32 color = g64prRacers[p->racer].color;
    s32 e, k;
    up[0] = 0.0f, up[1] = 1.0f, up[2] = 0.0f;
    flat[0] = b->fx, flat[1] = 0.0f, flat[2] = b->fz;
    side[0] = b->fz, side[1] = 0.0f, side[2] = -b->fx;
    if (p->wrecked) {
        s32 t = WRECK_FRAMES - p->respawn;
        /* The fireball, then a column of smoke. */
        if (t < BOOM_FRAMES)
            for (k = 0; k < 4; k++)
                puff(b->x + (f32)((k & 1) * 16 - 8) * (f32)t * 0.2f, b->y + 4.0f + (f32)(k * t) * 0.9f,
                     b->z + (f32)((k >> 1) * 16 - 8) * (f32)t * 0.2f, 22.0f + (f32)t * (7.0f - (f32)k),
                     k & 1 ? 0xFF8020 : t < BOOM_FRAMES / 2 ? 0xFFF4A0 : 0xD04010, 235 - t * 13);
        for (k = 0; k < 3; k++) {
            s32 age = (t + k * 7) % 21;
            puff(b->x + (f32)(flicker(k + p->color, 5) - 2), b->y + 6.0f + (f32)age * 4.0f, b->z, 12.0f + (f32)age * 1.6f,
                 0x302C28, (170 - age * 8) * (p->respawn > 10 ? 10 : p->respawn) / 10);
        }
        return;
    }
    if (p->respawn > 0)
        return;
    share = top > 0.0f ? g64pp_clamp(g64pp_flat_speed(b) / top, 0.0f, 1.3f) : 0.0f;
    pod_axes(b, r, u, f);
    for (e = 0; e < 2; e++)
        engine_at(p, e, eng[e]);
    /* The shadow on the ground under the pod: fainter the higher the pod flies. */
    if (b->floorY > G64PP_NO_GROUND) {
        f32 c[3], high = b->y - G64PP_HOVER - b->floorY;
        s32 dark = 120 - (s32)(high * 0.8f);
        if (dark > 10) {
            if (full) {
                c[0] = b->x, c[1] = b->floorY + 1.5f, c[2] = b->z;
                shape(2, c, side, up, flat, 30.0f, 100.0f, 40.0f, 0x000000, dark);
                for (e = 0; e < 2; e++) {
                    c[0] = eng[e][0], c[1] = b->floorY + 1.5f + (p->eng[e][1] - b->y), c[2] = eng[e][2];
                    shape(2, c, side, up, flat, 18.0f, 100.0f, 44.0f, 0x000000, dark);
                }
            } else {
                c[0] = (b->x + eng[0][0] + eng[1][0]) / 3.0f, c[1] = b->floorY + 1.5f;
                c[2] = (b->z + eng[0][2] + eng[1][2]) / 3.0f;
                shape(2, c, side, up, flat, 44.0f, 100.0f, 104.0f, 0x000000, dark / 2);
            }
        }
    }
    for (e = 0; e < 2; e++) {
        f32 c[3], len, wide;
        s32 flick = flicker(e * 3 + p->color, 4);
        u32 outer;
        for (k = 0; k < 3; k++)
            c[k] = eng[e][k] - f[k] * 17.0f;
        /* The flame: long and blue-white in a boost, shorter with the speed on the throttle, a glow without it. */
        if (b->boosting) {
            len = 40.0f + (f32)flick * 6.0f, wide = 14.0f, outer = 0x60B8FF;
        } else if (b->throttleWas || share > 0.3f) {
            len = 12.0f + share * 12.0f + (f32)flick * 2.0f, wide = 10.0f, outer = 0x4890FF;
        } else {
            len = 6.0f + (f32)flick, wide = 5.0f, outer = 0xFF9030;
        }
        if (b->fire[e])
            outer = 0xFF7010;
        shape(0, c, r, u, f, wide, wide, len, outer, b->boosting ? 170 : 120);
        if (full || b->boosting)
            shape(0, c, r, u, f, wide * 0.5f, wide * 0.5f, len * 0.62f, outer != 0xFF9030 ? 0xFFFFFF : 0xFFE0A0, 230);
        if (full && b->boosting)
            puff(c[0] - f[0] * len * 0.45f, c[1] - f[1] * len * 0.45f, c[2] - f[2] * len * 0.45f, 6.0f + (f32)flick, 0xFFFFFF, 200);
        /* A burning engine: flames stand on it. */
        if (b->fire[e]) {
            f32 down[3];
            for (k = 0; k < 3; k++)
                down[k] = -u[k], c[k] = eng[e][k] + u[k] * 4.0f + f[k] * (f32)(flick * 3 - 4);
            shape(0, c, r, f, down, 11.0f, 11.0f, 20.0f + (f32)flick * 5.0f, 0xFF7010, 200);
            shape(0, c, r, f, down, 6.0f, 6.0f, 13.0f + (f32)flick * 3.0f, 0xFFE060, 230);
        }
        /* A hot engine glows. */
        if (b->heat[e] > G64PP_HEAT_WARN && !b->fire[e])
            puff(eng[e][0], eng[e][1], eng[e][2], 24.0f + (f32)flick * 2.0f, 0xFF3008,
                 (s32)((b->heat[e] - G64PP_HEAT_WARN) * 6.0f) + 30);
        /* A worn engine smokes: gray from 45 wear, black and thicker from 75. */
        if (b->wear[e] > 45.0f || b->fire[e]) {
            s32 n = (b->wear[e] > 75.0f || b->fire[e]) ? 3 : full ? 2 : 1;
            for (k = 0; k < n; k++) {
                s32 age = (S.frame + e * 4 + k * 5 + p->color) % 14;
                f32 t = (f32)age / 14.0f;
                puff(eng[e][0] - f[0] * (16.0f + 46.0f * t), eng[e][1] + 5.0f + 20.0f * t,
                     eng[e][2] - f[2] * (16.0f + 46.0f * t), 7.0f + 18.0f * t,
                     b->wear[e] > 75.0f || b->fire[e] ? 0x181818 : 0x808080, (s32)(170.0f * (1.0f - t)));
            }
        }
    }
    /* The binder's glow, and a spark that jumps along it. */
    {
        f32 a[3], z[3], m[3], w = 3.0f + (f32)flicker(p->color + 11, 3);
        s32 at = flicker(p->color + 5, 9);
        for (k = 0; k < 3; k++) {
            a[k] = eng[0][k] + f[k] * 6.0f - r[k] * 5.0f;
            z[k] = eng[1][k] + f[k] * 6.0f + r[k] * 5.0f;
            m[k] = a[k] + (z[k] - a[k]) * (f32)(at + 1) / 10.0f;
        }
        primA = 110;
        beam(a, z, w, color);
        primA = 255;
        if (full)
            puff(m[0], m[1] + (f32)(flicker(p->color + 2, 3) - 1), m[2], 3.0f, 0xFFFFFF, 230);
    }
    /* A repair: sparks at the engines. */
    if (b->repairTime > 0)
        for (k = 0; k < (full ? 4 : 2); k++) {
            const f32 *at = eng[k & 1];
            puff(at[0] + (f32)(flicker(k * 7 + 1, 13) - 6), at[1] + (f32)(flicker(k * 7 + 2, 11) - 3),
                 at[2] + (f32)(flicker(k * 7 + 3, 21) - 10), 2.5f + (f32)flicker(k, 3), k & 2 ? 0xFFFFFF : 0xFFE060, 255);
        }
    /* Dust behind a fast pod on the ground, or spray over water. */
    if (b->air == 0 && b->floorY > G64PP_NO_GROUND && share > 0.45f)
        for (k = 0; k < (full ? 4 : 2); k++) {
            s32 age = (S.frame + k * 3 + p->color) % 10;
            f32 t = (f32)age / 10.0f, out = (k & 1 ? -1.0f : 1.0f) * (8.0f + 6.0f * t);
            f32 c[3], size = 6.0f + 14.0f * t;
            c[0] = b->x - b->fx * (6.0f + 34.0f * t) + b->fz * out, c[1] = b->floorY + 1.5f + 2.0f * t;
            c[2] = b->z - b->fz * (6.0f + 34.0f * t) - b->fx * out;
            shape(1, c, side, up, flat, size, size * (b->water ? 0.9f : 0.35f), size, b->water ? 0xE8F4FF : 0xC8B498,
                  (s32)((b->water ? 110.0f : 60.0f) * (1.0f - t) * (share > 1.0f ? 1.0f : share)));
        }
}

/* The glow pass's mode: see-through shapes in the primitive color, in front of nothing nearer, with no fog. */
static void glow_mode(void) {
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN | G_CULL_BOTH | G_FOG);
    gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    if (fog.on) {
        gDPSetRenderMode(glistp++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
        gDPSetCombineLERP(glistp++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode(glistp++, G_RM_ZB_XLU_SURF, G_RM_ZB_XLU_SURF2);
        gDPSetCombineLERP(glistp++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
    }
}

/* The see-through mode of the pods in the camera's way: their shades, with the primitive color's alpha. */
static void veil_mode(void) {
    draw_mode();
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_FOG);
    if (fog.on) {
        gDPSetRenderMode(glistp++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode(glistp++, G_RM_ZB_XLU_SURF, G_RM_ZB_XLU_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0,
                          PRIMITIVE);
    }
}

/* ---- The road's drawing. Each of the line's points has a row of ROAD_ACROSS vertices across the road: a wall's top
   and foot, the edge stripe, the surface, the same on the other side, and the center line. Their places are the world's: the road is
   drawn without a matrix of its own. The rows are made at the grid, in the game's step, on every machine alike. */

static void road_vtx(Vtx *v, f32 x, f32 y, f32 z, u32 rgb) {
    v->v.ob[0] = (s16)x;
    v->v.ob[1] = (s16)y;
    v->v.ob[2] = (s16)z;
    v->v.flag = 0;
    v->v.tc[0] = v->v.tc[1] = 0;
    v->v.cn[0] = (u8)(rgb >> 16), v->v.cn[1] = (u8)(rgb >> 8), v->v.cn[2] = (u8)rgb;
    v->v.cn[3] = 255;
}

/* A road's colors by its level's world: the surface's two shades, and the wall's top and foot between its light bands. */
static const u32 roadColors[8][4] = {
    {0x70707E, 0x3E3E4A, 0x2060E0, 0x183C90}, /* the hubs and the training course: gray and blue */
    {0x6E7E86, 0x384A54, 0x18A8B8, 0x0E5E74}, /* Atlantis: wet stone and turquoise */
    {0x7A6E84, 0x463C54, 0xE03890, 0x8A1C60}, /* Carnival: violet and pink */
    {0x8E7452, 0x5C4630, 0xC83828, 0x7A2018}, /* Pirates: planks and red */
    {0x86745C, 0x54463A, 0x58A030, 0x34641E}, /* Prehistoric: earth and green */
    {0x5C5A6C, 0x302E3E, 0x8038C8, 0x4A1E7C}, /* Fortress of Fear: slate and purple */
    {0x8690A4, 0x4A5468, 0xE88820, 0x8E5010}, /* Space: metal and orange */
    {0x70707E, 0x3E3E4A, 0x2060E0, 0x183C90},
};

static const u32 *road_colors(void) {
    s32 l = gameInfo.level;
    return roadColors[l >= 10 && l < 40 ? l / 5 - 1 : 0];
}

/* A row at point k, written at row `at`. The way across is the mean of the two segments' at the point. */
static void road_row(Vtx *v, s32 at, s32 k) {
    const G64PSLine *l = &S.line;
    const G64PSPoint *p = &l->pt[g64ps_wrap(l, k)], *a = &l->pt[g64ps_wrap(l, k - 1)], *b = &l->pt[g64ps_wrap(l, k + 1)];
    f32 dx = b->x - a->x, dz = b->z - a->z, len = g64pp_sqrt(dx * dx + dz * dz), rx, rz, w = p->w, in = p->w - ROAD_STRIPE;
    /* Bands along the road, two points long: the surface is darker and lighter, the stripes and the walls change
       between two colors, and the center line is a dash and a gap. They show the speed. */
    s32 band = (k >> 1) & 1;
    const u32 *col = road_colors();
    u32 surf = band ? col[0] : col[1], stripe = band ? 0xF0F0F0 : 0xE02828, dash = band ? 0xF0D020 : surf;
    u32 top = band ? 0xF0F0F0 : col[2], foot = band ? 0xA0A0A8 : col[3];
    if (len < 0.01f)
        dx = 0.0f, dz = 1.0f, len = 1.0f;
    rx = -dz / len, rz = dx / len;
    v += at * ROAD_ACROSS;
    road_vtx(&v[0], p->x - rx * (w + ROAD_WALL_OUT), p->y + ROAD_WALL_HIGH, p->z - rz * (w + ROAD_WALL_OUT), top);
    road_vtx(&v[1], p->x - rx * w, p->y, p->z - rz * w, foot);
    road_vtx(&v[2], p->x - rx * w, p->y, p->z - rz * w, stripe);
    road_vtx(&v[3], p->x - rx * in, p->y, p->z - rz * in, stripe);
    road_vtx(&v[4], p->x - rx * in, p->y, p->z - rz * in, surf);
    road_vtx(&v[5], p->x + rx * in, p->y, p->z + rz * in, surf);
    road_vtx(&v[6], p->x + rx * in, p->y, p->z + rz * in, stripe);
    road_vtx(&v[7], p->x + rx * w, p->y, p->z + rz * w, stripe);
    road_vtx(&v[8], p->x + rx * w, p->y, p->z + rz * w, foot);
    road_vtx(&v[9], p->x + rx * (w + ROAD_WALL_OUT), p->y + ROAD_WALL_HIGH, p->z + rz * (w + ROAD_WALL_OUT), top);
    road_vtx(&v[10], p->x - rx * ROAD_DASH, p->y + 1.0f, p->z - rz * ROAD_DASH, dash);
    road_vtx(&v[11], p->x + rx * ROAD_DASH, p->y + 1.0f, p->z + rz * ROAD_DASH, dash);
}

/* The arch at point k: a post on each side, outside the walls, and a beam over the road. Each is one flat face
   across the road, seen by a pod that comes toward it. The posts go on below the road. */
static void road_arch(Vtx *v, s32 k) {
    const G64PSLine *l = &S.line;
    const G64PSPoint *p = &l->pt[g64ps_wrap(l, k)], *a = &l->pt[g64ps_wrap(l, k - 1)], *b = &l->pt[g64ps_wrap(l, k + 1)];
    f32 dx = b->x - a->x, dz = b->z - a->z, len = g64pp_sqrt(dx * dx + dz * dz), rx, rz;
    f32 in = p->w + ROAD_WALL_OUT, out = in + ROAD_ARCH_THICK, y0 = p->y, y1 = p->y + ROAD_ARCH_HIGH;
    f32 y2 = y1 + ROAD_ARCH_THICK, side;
    u32 rgb = (k / ROAD_ARCH_EVERY) & 1 ? 0xF0B020 : 0x30C0F0, dark = (k / ROAD_ARCH_EVERY) & 1 ? 0x906010 : 0x1870A0;
    s32 n = 0;
    if (len < 0.01f)
        dx = 0.0f, dz = 1.0f, len = 1.0f;
    rx = -dz / len, rz = dx / len;
    v += ROAD_ROWS_VERTS + (k / ROAD_ARCH_EVERY) * ROAD_ARCH_VERTS;
    for (side = -1.0f; side <= 1.0f; side += 2.0f) {
        road_vtx(&v[n++], p->x + rx * in * side, y0 - ROAD_ARCH_DEEP, p->z + rz * in * side, dark);
        road_vtx(&v[n++], p->x + rx * out * side, y0 - ROAD_ARCH_DEEP, p->z + rz * out * side, dark);
        road_vtx(&v[n++], p->x + rx * out * side, y2, p->z + rz * out * side, rgb);
        road_vtx(&v[n++], p->x + rx * in * side, y2, p->z + rz * in * side, rgb);
    }
    road_vtx(&v[n++], p->x - rx * in, y1, p->z - rz * in, rgb);
    road_vtx(&v[n++], p->x + rx * in, y1, p->z + rz * in, rgb);
    road_vtx(&v[n++], p->x + rx * in, y2, p->z + rz * in, dark);
    road_vtx(&v[n++], p->x - rx * in, y2, p->z - rz * in, dark);
}

/* The pylons at point k: a flat face across the road on each side, light at the top. An arch's point has none. */
static void road_pylon(Vtx *v, s32 k) {
    const G64PSLine *l = &S.line;
    const G64PSPoint *p = &l->pt[g64ps_wrap(l, k)], *a = &l->pt[g64ps_wrap(l, k - 1)], *b = &l->pt[g64ps_wrap(l, k + 1)];
    f32 dx = b->x - a->x, dz = b->z - a->z, len = g64pp_sqrt(dx * dx + dz * dz), rx, rz;
    f32 in = p->w + ROAD_WALL_OUT + 3.0f, out = in + ROAD_PYLON_WIDE, y0 = p->y, y1 = p->y + ROAD_PYLON_HIGH, side;
    u32 rgb = (k / ROAD_PYLON_EVERY) & 1 ? 0xFFF8E0 : 0xFF5028, dark = (k / ROAD_PYLON_EVERY) & 1 ? 0x8C8878 : 0x902810;
    s32 n = 0;
    if (len < 0.01f)
        dx = 0.0f, dz = 1.0f, len = 1.0f;
    rx = -dz / len, rz = dx / len;
    v += ROAD_PYLON_FIRST + (k / ROAD_PYLON_EVERY) * ROAD_PYLON_VERTS;
    for (side = -1.0f; side <= 1.0f; side += 2.0f) {
        road_vtx(&v[n++], p->x + rx * in * side, y0, p->z + rz * in * side, dark);
        road_vtx(&v[n++], p->x + rx * out * side, y0, p->z + rz * out * side, dark);
        road_vtx(&v[n++], p->x + rx * out * side, y1, p->z + rz * out * side, rgb);
        road_vtx(&v[n++], p->x + rx * in * side, y1, p->z + rz * in * side, rgb);
    }
}

static void make_road(void) {
    Vtx *v = roadVtx;
    s32 k;
    if (!on_road())
        return;
    if (v == NULL)
        v = (Vtx *)JallocAlloc(sizeof(Vtx) * (ROAD_PYLON_FIRST + ROAD_PYLONS * ROAD_PYLON_VERTS), 1, (char *)"G64PodRoad");
    if (v == NULL)
        return;
    for (k = 0; k <= S.line.count; k++)
        road_row(v, k, S.line.loop || k < S.line.count ? k : S.line.count - 1);
    for (k = 0; k < S.line.count; k += ROAD_ARCH_EVERY)
        road_arch(v, k);
    for (k = 0; k < S.line.count; k += ROAD_PYLON_EVERY)
        road_pylon(v, k);
    roadVtx = v;
}

/* The road near the view's pod; all of it when the view has none. The road's faces are seen from both sides. */
static void draw_road(const Pod *me) {
    s32 segs = S.line.loop ? S.line.count : S.line.count - 1, from = 0, n = segs, k, q, watch;
    Vtx *v = roadVtx;
    if (v == NULL || !on_road() || segs < 1)
        return;
    watch = me != NULL && G64PodWatching(hudPlayer);
    if (watch && segs > ROAD_AHEAD + ROAD_WATCH_BEHIND) {
        /* A watched race's cameras also look back along the road. */
        from = me->near - ROAD_WATCH_BEHIND;
        n = ROAD_AHEAD + ROAD_WATCH_BEHIND;
    } else if (me != NULL && !watch && segs > ROAD_AHEAD + ROAD_BEHIND) {
        /* A view that looks back along the road has the most of it on that side. */
        const G64PSPoint *a = &S.line.pt[g64ps_wrap(&S.line, me->near)], *b = &S.line.pt[g64ps_wrap(&S.line, me->near + 1)];
        f32 along = (b->x - a->x) * me->body.fx + (b->z - a->z) * me->body.fz;
        from = me->near - ((me->lookBack ? -along : along) < 0.0f ? ROAD_AHEAD : ROAD_BEHIND);
        n = ROAD_AHEAD + ROAD_BEHIND;
    }
    gSPClearGeometryMode(glistp++, G_CULL_BOTH);
    prim(0xFFFFFF);
    for (k = 0; k < n; k++) {
        s32 i = from + k;
        if (S.line.loop)
            i = g64ps_wrap(&S.line, i);
        else if (i < 0 || i >= segs)
            continue;
        gSPVertex(glistp++, &v[i * ROAD_ACROSS], ROAD_ACROSS * 2, 0);
        for (q = 0; q < ROAD_ACROSS; q += 2)
            gSP2Triangles(glistp++, q, q + 1, q + 1 + ROAD_ACROSS, 0, q, q + 1 + ROAD_ACROSS, q + ROAD_ACROSS, 0);
    }
    for (k = 0; k < n; k++) {
        s32 i = from + k;
        if (S.line.loop)
            i = g64ps_wrap(&S.line, i);
        else if (i < 0 || i >= S.line.count)
            continue;
        if (i % ROAD_ARCH_EVERY != 0)
            continue;
        gSPVertex(glistp++, &v[ROAD_ROWS_VERTS + (i / ROAD_ARCH_EVERY) * ROAD_ARCH_VERTS], ROAD_ARCH_VERTS, 0);
        for (q = 0; q < ROAD_ARCH_VERTS; q += 4)
            gSP2Triangles(glistp++, q, q + 1, q + 2, 0, q, q + 2, q + 3, 0);
    }
    /* The pylons: in a view only. */
    for (k = 0; g64ViewDraw && k < n; k++) {
        s32 i = from + k;
        if (S.line.loop)
            i = g64ps_wrap(&S.line, i);
        else if (i < 0 || i >= S.line.count)
            continue;
        if (i % ROAD_PYLON_EVERY != 0 || i % ROAD_ARCH_EVERY == 0 || !gfx_room(3))
            continue;
        gSPVertex(glistp++, &v[ROAD_PYLON_FIRST + (i / ROAD_PYLON_EVERY) * ROAD_PYLON_VERTS], ROAD_PYLON_VERTS, 0);
        gSP2Triangles(glistp++, 0, 1, 2, 0, 0, 2, 3, 0);
        gSP2Triangles(glistp++, 4, 5, 6, 0, 4, 6, 7, 0);
    }
    gSPSetGeometryMode(glistp++, G_CULL_BACK);
}

/* A deck: a plank 8 units thick under its surface, with a rail of posts on each side. */
static void draw_deck(const f32 *d) {
    f32 a[3], b[3], c[3], f[3], r[3], u[3], len, fl;
    s32 k, posts, i;
    for (k = 0; k < 3; k++)
        a[k] = d[k], b[k] = d[3 + k], f[k] = b[k] - a[k];
    len = g64pp_sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    fl = g64pp_sqrt(f[0] * f[0] + f[2] * f[2]);
    if (len < 1.0f || fl < 0.5f)
        return;
    for (k = 0; k < 3; k++)
        f[k] /= len;
    fl = g64pp_sqrt(f[0] * f[0] + f[2] * f[2]);
    r[0] = f[2] / fl, r[1] = 0.0f, r[2] = -f[0] / fl;
    u[0] = f[1] * r[2] - f[2] * r[1];
    u[1] = f[2] * r[0] - f[0] * r[2];
    u[2] = f[0] * r[1] - f[1] * r[0];
    if (u[1] < 0.0f)
        u[0] = -u[0], u[1] = -u[1], u[2] = -u[2];
    for (k = 0; k < 3; k++)
        c[k] = (a[k] + b[k]) * 0.5f - u[k] * 4.0f;
    box(c, r, u, f, d[6] * 2.0f, 8.0f, len, DECK_COLOR);
    posts = (s32)(len / DECK_POST_GAP) + 1;
    for (i = 0; i <= posts; i++) {
        f32 t = (f32)i / (f32)posts, side;
        for (side = -1.0f; side <= 1.0f; side += 2.0f) {
            f32 p[3];
            for (k = 0; k < 3; k++)
                p[k] = a[k] + (b[k] - a[k]) * t + r[k] * side * d[6] + u[k] * 6.0f;
            box(p, r, u, f, 4.0f, 12.0f, 4.0f, DECK_POST_COLOR);
        }
    }
}

/* A boost strip: tiles flat on the ground, in two colors. */
static void draw_strip(const G64PSStrip *st) {
    f32 f[3], r[3], u[3], len, fl;
    s32 k, i;
    for (k = 0; k < 3; k++)
        f[k] = st->b[k] - st->a[k];
    len = g64pp_sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    fl = g64pp_sqrt(f[0] * f[0] + f[2] * f[2]);
    if (len < 1.0f || fl < 0.5f)
        return;
    for (k = 0; k < 3; k++)
        f[k] /= len;
    fl = g64pp_sqrt(f[0] * f[0] + f[2] * f[2]);
    r[0] = f[2] / fl, r[1] = 0.0f, r[2] = -f[0] / fl;
    u[0] = f[1] * r[2] - f[2] * r[1];
    u[1] = f[2] * r[0] - f[0] * r[2];
    u[2] = f[0] * r[1] - f[1] * r[0];
    if (u[1] < 0.0f)
        u[0] = -u[0], u[1] = -u[1], u[2] = -u[2];
    for (i = 0; i < STRIP_TILES; i++) {
        f32 t = ((f32)i + 0.5f) / (f32)STRIP_TILES, c[3];
        for (k = 0; k < 3; k++)
            c[k] = st->a[k] + (st->b[k] - st->a[k]) * t + u[k] * 1.5f;
        box(c, r, u, f, st->w * 2.0f, 2.0f, len / (f32)STRIP_TILES - 4.0f, (i & 1) ? STRIP_COLOR2 : STRIP_COLOR);
    }
}

/* A hazard's part: a box, sx long along r. In a view, the solid pass (VEIL_NONE) draws the parts that are not
   in the camera's way, and the see-through pass (VEIL_THIN) those that are. */
static void hazard_box(s32 pass, const f32 c[3], const f32 r[3], const f32 u[3], const f32 f[3], f32 sx, f32 sy, f32 sz,
                       u32 rgb) {
    f32 eye[3], at[3], t;
    s32 k, veil = VEIL_NONE;
    if (veil_eye(eye) != NULL) {
        /* The part's point nearest the camera. */
        t = g64pp_clamp((eye[0] - c[0]) * r[0] + (eye[2] - c[2]) * r[2], -sx * 0.5f, sx * 0.5f);
        for (k = 0; k < 3; k++)
            at[k] = c[k] + r[k] * t;
        veil = covers(at);
    }
    if (veil == pass)
        box(c, r, u, f, sx, sy, sz, rgb);
    else if (mtxName)
        mtxName++;
}

/* A hazard: a jet's nozzle and its flame, or a barrier on its rail. */
static void draw_hazard(s32 pass, const G64PSHazard *h) {
    f32 f[3], r[3], u[3], c[3];
    s32 k;
    f[0] = h->dx, f[1] = 0.0f, f[2] = h->dz;
    r[0] = -h->dz, r[1] = 0.0f, r[2] = h->dx;
    u[0] = 0.0f, u[1] = 1.0f, u[2] = 0.0f;
    if (h->kind == G64PS_JET) {
        s32 st = g64ps_jet_state(h, S.clock);
        c[0] = h->x, c[1] = h->y + 4.0f, c[2] = h->z;
        hazard_box(pass, c, r, u, f, 24.0f, 8.0f, 24.0f, JET_COLOR);
        if (st == 1) {
            /* The flame: wide at the foot, thinner toward the top, its height flickering with the clock. */
            f32 tall = G64PS_JET_HIGH * (0.85f + 0.15f * (f32)(S.clock % 3) / 2.0f);
            c[1] = h->y + tall * 0.5f;
            hazard_box(pass, c, r, u, f, G64PS_JET_RADIUS * 1.6f, tall, G64PS_JET_RADIUS * 1.6f, FLAME_COLOR);
            c[1] = h->y + tall * 0.35f;
            hazard_box(pass, c, r, u, f, G64PS_JET_RADIUS * 0.9f, tall * 0.7f, G64PS_JET_RADIUS * 0.9f, FLAME_CORE_COLOR);
        } else if (st == 2 && S.clock % 4 < 2) {
            c[1] = h->y + 14.0f;
            hazard_box(pass, c, r, u, f, 14.0f, 12.0f, 14.0f, FLAME_COLOR);
        }
    } else {
        f32 v = g64ps_bar_at(h, S.clock), half = h->w * G64PS_BAR_SHARE, end;
        /* The rail across the line, on two posts at its edges. */
        for (end = -1.0f; end <= 1.0f; end += 2.0f) {
            for (k = 0; k < 3; k++)
                c[k] = (k == 0 ? h->x : k == 1 ? h->y : h->z) + r[k] * end * h->w;
            c[1] += (G64PS_BAR_HIGH + 16.0f) * 0.5f;
            hazard_box(pass, c, r, u, f, 8.0f, G64PS_BAR_HIGH + 16.0f, 8.0f, RAIL_COLOR);
        }
        c[0] = h->x, c[1] = h->y + G64PS_BAR_HIGH + 12.0f, c[2] = h->z;
        hazard_box(pass, c, r, u, f, h->w * 2.0f, 6.0f, 6.0f, RAIL_COLOR);
        /* The barrier: two halves in two colors. */
        for (end = -1.0f; end <= 1.0f; end += 2.0f) {
            c[0] = h->x + r[0] * (v + end * half * 0.5f);
            c[1] = h->y + G64PS_BAR_HIGH * 0.5f;
            c[2] = h->z + r[2] * (v + end * half * 0.5f);
            hazard_box(pass, c, r, u, f, half, G64PS_BAR_HIGH, G64PS_BAR_THICK * 2.0f, end < 0.0f ? BAR_COLOR : BAR_COLOR2);
        }
    }
}

#define GARIB_COLOR 0xFFD040u
#define GHOST_TINT 0x6080FFu

/* The ghost's pose for the view being drawn, and its racer; ghostOn 0 for none. Set in a view draw only. */
static s32 ghostOn, ghostRacer;
static f32 ghostPose[G64_POD_POSE];

void G64PodGhostView(const f32 *pose, s32 racer) {
    s32 k;
    ghostOn = 0;
    if (pose == NULL || racer < 0 || racer >= G64PR_RACERS)
        return;
    for (k = 0; k < G64_POD_POSE; k++)
        ghostPose[k] = pose[k];
    ghostRacer = racer;
    ghostOn = 1;
}

s32 G64PodPose(s32 player, f32 *pose) {
    const Pod *p = pod_of(player);
    s32 k;
    if (!G64PodRunning() || p == NULL || p->respawn > 0)
        return 0;
    pose[0] = p->body.x, pose[1] = p->body.y, pose[2] = p->body.z;
    pose[3] = p->body.fx, pose[4] = p->body.fz, pose[5] = p->body.pitch, pose[6] = p->body.roll;
    for (k = 0; k < 3; k++)
        pose[7 + k] = p->eng[0][k], pose[10 + k] = p->eng[1][k];
    return 1;
}

s32 G64PodRaceClock(void) {
    if (!G64PodRunning())
        return -1;
    return S.phase == G64_POD_RACE || S.phase == G64_POD_DONE ? S.clock : S.phase == G64_POD_GRID ? 0 : -1;
}
#define GARIB_EDGE 0xFFF0A0u
#define BALL_COLOR 0xE04030u
#define BALL_BAND 0xF4F0E8u
#define BALL_CABLE_COLOR 0x605850u
#define BALL_NEAR 24.0f /* the view's own ball is drawn this near its pod's middle at most */

/* Eight turns of a half circle, for a garib's spin: cosine and sine. */
static const f32 spinCos[8] = {1.0f, 0.92387953f, 0.70710678f, 0.38268343f, 0.0f, -0.38268343f, -0.70710678f, -0.92387953f};
static const f32 spinSin[8] = {0.0f, 0.38268343f, 0.70710678f, 0.92387953f, 1.0f, 0.92387953f, 0.70710678f, 0.38268343f};

/* A garib: a gold star of two thin squares of a size turned against each other, spinning about its upright. */
static void draw_garib(const f32 *at, f32 size) {
    s32 t = (S.clock / 2) & 7, k;
    f32 f[3], r[3], u[3], r2[3], u2[3], c[3];
    f[0] = spinSin[t], f[1] = 0.0f, f[2] = spinCos[t];
    r[0] = spinCos[t], r[1] = 0.0f, r[2] = -spinSin[t];
    u[0] = 0.0f, u[1] = 1.0f, u[2] = 0.0f;
    for (k = 0; k < 3; k++) {
        c[k] = at[k];
        r2[k] = (r[k] + u[k]) * 0.70710678f;
        u2[k] = (u[k] - r[k]) * 0.70710678f;
    }
    box(c, r, u, f, size, size, 3.0f, GARIB_COLOR);
    box(c, r2, u2, f, size, size, 2.5f, GARIB_EDGE);
}

/* 1 when garib k is near enough to the view's pod to draw, and that pod has not taken it. The draw that no one sees
   leaves them out. */
#define GARIB_FAR 5000.0f
#define GARIB_SIZE 24.0f
static s32 garib_near(s32 k) {
    const Pod *me = g64ViewDraw ? view_pod() : NULL;
    const f32 *at = S.garib[k];
    return me != NULL && !((me->took[k >> 5] >> (k & 31)) & 1) && flat_dist2(at, me->body.x, me->body.z) < GARIB_FAR * GARIB_FAR;
}

/* The garib bag: a purple sack tied at its neck, with a garib on top, turning slowly. */
static void draw_bag(const f32 *at) {
    s32 t = (S.clock / 4) & 7;
    f32 f[3], r[3], u[3], c[3], top[3];
    f[0] = spinSin[t], f[1] = 0.0f, f[2] = spinCos[t];
    r[0] = spinCos[t], r[1] = 0.0f, r[2] = -spinSin[t];
    u[0] = 0.0f, u[1] = 1.0f, u[2] = 0.0f;
    c[0] = at[0], c[1] = at[1], c[2] = at[2];
    box(c, r, u, f, 22.0f, 20.0f, 22.0f, 0x8030C0);
    c[1] += 13.0f;
    box(c, r, u, f, 10.0f, 6.0f, 10.0f, 0x6020A0);
    top[0] = at[0], top[1] = at[1] + 26.0f, top[2] = at[2];
    draw_garib(top, 14.0f);
}

/* A pod's ball: a box, and a light band round it turned an eighth of a circle. A towed ball has its cable. */
static void draw_ball(const Pod *p) {
    f32 c[3], x[3] = {1.0f, 0.0f, 0.0f}, y[3] = {0.0f, 1.0f, 0.0f}, z[3] = {0.0f, 0.0f, 1.0f}, a[3], b[3], size = 1.0f;
    s32 k;
    for (k = 0; k < 3; k++) {
        c[k] = p->ball[k];
        a[k] = (x[k] + z[k]) * 0.70710678f;
        b[k] = (z[k] - x[k]) * 0.70710678f;
    }
    /* In its own player's view a ball in tow hangs right before the camera: it is drawn half as big, close behind the
       pod, also when a boost pulls the pod away from it. */
    if (g64ViewDraw && !p->ballOff && p == view_pod()) {
        f32 dx = c[0] - p->body.x, dz = c[2] - p->body.z, len = g64pp_sqrt(dx * dx + dz * dz);
        f32 in = len > BALL_NEAR ? BALL_NEAR / len : 1.0f;
        c[0] = p->body.x + dx * in, c[1] = p->body.y, c[2] = p->body.z + dz * in;
        size = 0.5f;
    }
    c[1] += 8.0f * size;
    box(c, x, y, z, 16.0f * size, 16.0f * size, 16.0f * size, BALL_COLOR);
    box(c, a, y, b, 18.0f * size, 4.0f * size, 18.0f * size, BALL_BAND);
    if (!p->ballOff) {
        f32 from[3];
        from[0] = p->body.x - p->body.fx * 10.0f, from[1] = p->body.y, from[2] = p->body.z - p->body.fz * 10.0f;
        beam(from, c, 1.0f, BALL_CABLE_COLOR);
    } else if (S.frame & 4) {
        /* A dropped ball blinks a light over it. */
        c[1] += 22.0f;
        box(c, x, y, z, 6.0f, 6.0f, 6.0f, GARIB_EDGE);
    }
}


/* The line view cheat: the racing line's next segments ahead of the view's pod, as beams a little above the ground. */
static void draw_line_ahead(const Pod *p) {
    s32 k;
    if (p == NULL || S.line.count < 2)
        return;
    for (k = 1; k <= LINE_AHEAD; k++) {
        s32 i = p->seg + k;
        f32 a[3], b[3];
        if (!S.line.loop && i + 1 >= S.line.count)
            break;
        a[0] = S.line.pt[g64ps_wrap(&S.line, i)].x, a[1] = S.line.pt[g64ps_wrap(&S.line, i)].y + 6.0f;
        a[2] = S.line.pt[g64ps_wrap(&S.line, i)].z;
        b[0] = S.line.pt[g64ps_wrap(&S.line, i + 1)].x, b[1] = S.line.pt[g64ps_wrap(&S.line, i + 1)].y + 6.0f;
        b[2] = S.line.pt[g64ps_wrap(&S.line, i + 1)].z;
        beam(a, b, 2.0f, k & 1 ? 0x40F0FF : 0x20A0FF);
    }
}

static void draw_speed_lines(const Pod *p);

void G64PodDraw(void) {
    s32 k;
    u8 veil[PODS];
    if (roadVtx != NULL && on_road() && S.phase != G64_POD_OFF) {
        draw_mode();
        draw_road(g64ViewDraw ? view_pod() : NULL);
        gDPPipeSync(glistp++);
    }
    if (S.decks > 0 && S.level == gameInfo.level) {
        make_shapes();
        if (shapeVtx != NULL) {
            draw_mode();
            for (k = 0; k < S.decks; k++)
                draw_deck(S.deck[k]);
            gDPPipeSync(glistp++);
        }
    }
    if (!G64PodRunning() || S.phase == G64_POD_WAIT)
        return;
    make_shapes();
    if (shapeVtx == NULL)
        return;
    draw_mode();
    if (S.level == gameInfo.level)
        for (k = 0; k < S.strips; k++)
            draw_strip(&S.strip[k]);
    if (S.level == gameInfo.level)
        for (k = 0; k < S.hazards; k++) {
            mtxName = 0x03000000 + ((u32)k << 8);
            draw_hazard(VEIL_NONE, &S.hazard[k]);
        }
    name_set(0);
    /* A time trial's ghost: drawn in a view draw only, from the pose this machine gave (G64PodGhostView). Its racer's
       model must be on the heap already: a view draw's writes to the game's memory are thrown away. */
    if (g64ViewDraw && ghostOn && S.level == gameInfo.level && modelVtx[G64_POD_FAR + ghostRacer] != NULL) {
        static Pod ghost;
        memset(&ghost, 0, sizeof ghost);
        ghost.kind = 1;
        ghost.racer = ghostRacer;
        ghost.body.x = ghostPose[0], ghost.body.y = ghostPose[1], ghost.body.z = ghostPose[2];
        ghost.body.fx = ghostPose[3], ghost.body.fz = ghostPose[4];
        ghost.body.pitch = ghostPose[5], ghost.body.roll = ghostPose[6];
        for (k = 0; k < 3; k++)
            ghost.eng[0][k] = ghostPose[7 + k], ghost.eng[1][k] = ghostPose[10 + k];
        podTint = GHOST_TINT;
        mtxName = 0x00FF0000;
        draw_pod(&ghost);
        name_set(0);
        podTint = 0xFFFFFF;
    }
    if (g64ViewDraw && S.bagOn && S.level == gameInfo.level) {
        const Pod *me = pod_of(hudPlayer);
        if (me != NULL && !me->bag)
            draw_bag(S.bag);
    }
    if (g64ViewDraw && (S.cheats & G64_POD_CHEAT_LINE) && S.level == gameInfo.level)
        draw_line_ahead(pod_of(hudPlayer));
    if (S.level == gameInfo.level)
        for (k = 0; k < S.garibs; k++)
            if (garib_near(k))
                draw_garib(S.garib[k], GARIB_SIZE);
    podsFull = 0;
    if (gfx_room(1)) {
        glistp->words.w0 = 0xC0000007;
        glistp->words.w1 = BLEND_MOVE_LIMIT;
        glistp++;
    }
    for (k = 0; k < S.count; k++)
        if (S.pod[k].kind && !S.pod[k].out && !(veil[k] = (u8)pod_veil(&S.pod[k]))) {
            /* A name for each of the pod's shapes: the pod's number, and its kind of drawing in draw_pod. */
            mtxName = 0x01000000 + ((u32)k << 16);
            draw_pod(&S.pod[k]);
            if (S.mode == G64_POD_BALL_RUN && (S.pod[k].ballOff || (!S.pod[k].wrecked && !S.pod[k].respawn)) &&
                (&S.pod[k] == view_pod() || !covers(S.pod[k].ball)))
                draw_ball(&S.pod[k]);
        }
    name_set(0);
    /* The pods' lights and smoke: in a view only, after every solid part. */
    if (g64ViewDraw && modelVtx[G64_POD_EFFECTS] != NULL) {
        /* The pods in the camera's way first, see-through. */
        veil_mode();
        primA = VEIL_ALPHA;
        if (S.level == gameInfo.level)
            for (k = 0; k < S.hazards; k++) {
                mtxName = 0x03000000 + ((u32)k << 8);
                draw_hazard(VEIL_THIN, &S.hazard[k]);
            }
        for (k = 0; k < S.count; k++)
            if (S.pod[k].kind && !S.pod[k].out && veil[k] == VEIL_THIN) {
                mtxName = 0x01000000 + ((u32)k << 16);
                draw_pod(&S.pod[k]);
            }
        primA = 255;
        glow_mode();
        for (k = 0; k < S.count; k++)
            if (S.pod[k].kind && !S.pod[k].out && !veil[k]) {
                mtxName = 0x01000000 + ((u32)k << 16) + 0xC000;
                draw_pod_glow(&S.pod[k], podFull[k]);
            }
        name_set(0);
        if (S.level == gameInfo.level && pod_of(hudPlayer) != NULL && !G64PodWatching(hudPlayer))
            draw_speed_lines(pod_of(hudPlayer));
        draw_mode();
    }
    gDPPipeSync(glistp++);
}

/* Speed lines: thin streaks of air beside and over the road, each as long as the way the pod goes in a frame and a
   half. They stand still in the world, at places made from a grid of cells, and the pod rushes through them. They
   show from six tenths of the top speed on, and brightest in a boost. A view's own: nothing is written. */
#define LINES_CELL 110.0f
#define LINES_NEAR 26.0f  /* no line this close to the pod's path */
#define LINES_SIDE 230.0f /* nor farther from it than this */
#define LINES_AHEAD 620.0f
#define LINES_BEHIND 120.0f
#define LINES_MAX 44

static u32 cell_hash(s32 x, s32 y, s32 z) {
    u32 h = (u32)x * 73856093u ^ (u32)y * 19349663u ^ (u32)z * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}

static void draw_speed_lines(const Pod *p) {
    const G64PPBody *b = &p->body;
    f32 sp = g64pp_flat_speed(b), top = g64pp_params(p->stats).top, share, dx, dz, len;
    s32 cx, cy, cz, x0, z0, span, alpha, drawn = 0;
    if (top <= 0.0f || sp < 1.0f || p->wrecked || p->respawn > 0 || S.phase != G64_POD_RACE)
        return;
    share = sp / top;
    alpha = (s32)((share - 0.6f) / 0.4f * 110.0f);
    if (b->boosting)
        alpha += 80;
    if (alpha <= 0)
        return;
    alpha = alpha > 200 ? 200 : alpha;
    dx = b->vx / sp, dz = b->vz / sp;
    len = sp * 1.5f;
    span = (s32)((LINES_AHEAD + LINES_SIDE) / LINES_CELL) + 1;
    x0 = (s32)(b->x / LINES_CELL) - (b->x < 0.0f);
    z0 = (s32)(b->z / LINES_CELL) - (b->z < 0.0f);
    cy = (s32)(b->y / LINES_CELL) - (b->y < 0.0f);
    primA = (u8)alpha;
    for (cx = x0 - span; cx <= x0 + span && drawn < LINES_MAX; cx++)
        for (cz = z0 - span; cz <= z0 + span && drawn < LINES_MAX; cz++) {
            s32 lay;
            for (lay = 0; lay < 2 && drawn < LINES_MAX; lay++) {
                u32 h = cell_hash(cx, cy + lay, cz);
                f32 a[3], c[3], ox, oz, along, side;
                if (h & 1)
                    continue;
                a[0] = ((f32)cx + (f32)((h >> 1) & 255) / 256.0f) * LINES_CELL;
                a[1] = b->y - 6.0f + (f32)lay * 60.0f + (f32)((h >> 9) & 63);
                a[2] = ((f32)cz + (f32)((h >> 15) & 255) / 256.0f) * LINES_CELL;
                ox = a[0] - b->x, oz = a[2] - b->z;
                along = ox * dx + oz * dz;
                side = ox * -dz + oz * dx;
                side = side < 0.0f ? -side : side;
                if (along < -LINES_BEHIND || along > LINES_AHEAD || side < LINES_NEAR || side > LINES_SIDE)
                    continue;
                if (!gfx_room(8))
                    break;
                c[0] = a[0] - dx * len, c[1] = a[1], c[2] = a[2] - dz * len;
                mtxName = 0x02000000 + (h >> 8);
                beam(a, c, 0.7f, b->boosting ? 0xC8F0FF : 0xFFFFFF);
                drawn++;
            }
        }
    primA = 255;
    name_set(0);
}

void G64PodFree(void) {
    s32 k;
    /* The heap is freed with the level. */
    shapeVtx = NULL;
    roadVtx = NULL;
    for (k = 0; k < G64_POD_SETS; k++)
        modelVtx[k] = NULL;
    for (k = 0; k < PODS; k++)
        pilotActor[k] = NULL, pilotModel[k] = NULL;
}

/* ---- The sound's reading (src/client/podsound.h) */

s32 G64PodSound(s32 player, s32 out[G64_POD_SND_WORDS]) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL, *o, *nearest = NULL;
    G64PPParams par;
    f32 best = 1.0e12f, top, d2, dx, dz, d, wear;
    s32 k;
    for (k = 0; k < G64_POD_SND_WORDS; k++)
        out[k] = 0;
    out[G64_POD_SND_STEP] = -1;
    /* A watcher hears the pod that this machine watches. */
    if (G64PodWatching(player) && watchPod >= 0 && watchPod < S.count && S.pod[watchPod].kind)
        p = &S.pod[watchPod];
    if (p == NULL || S.phase == G64_POD_WAIT)
        return 0;
    if (S.phase == G64_POD_GRID)
        out[G64_POD_SND_STEP] = 3 - S.clock / (COUNTDOWN / 3);
    else if (S.phase == G64_POD_RACE && S.clock < COUNTDOWN / 3)
        out[G64_POD_SND_STEP] = 0;
    out[G64_POD_SND_BOOSTING] = p->body.boosting != 0;
    out[G64_POD_SND_WRECKS] = S.wrecks;
    out[G64_POD_SND_FRAME] = S.frame;
    if (p->respawn > 0)
        return 1;
    par = g64pp_params(p->stats);
    top = par.top > 1.0f ? par.top : 1.0f;
    out[G64_POD_SND_SPEED] = (s32)(g64pp_flat_speed(&p->body) / top * 1000.0f);
    if (out[G64_POD_SND_SPEED] > 1200)
        out[G64_POD_SND_SPEED] = 1200;
    out[G64_POD_SND_BOOST] = p->body.boosting ? 1000 : 0;
    wear = p->body.wear[0] > p->body.wear[1] ? p->body.wear[0] : p->body.wear[1];
    out[G64_POD_SND_DAMAGE] = (s32)(wear * 10.0f);
    out[G64_POD_SND_FIRE] = p->body.fire[0] || p->body.fire[1] ? 1000 : 0;
    out[G64_POD_SND_HEAT] = p->body.heat[0] >= G64PP_HEAT_WARN || p->body.heat[1] >= G64PP_HEAT_WARN ? 1000 : 0;
    out[G64_POD_SND_REPAIR] = p->body.repairTime > 0 ? 1000 : 0;
    for (k = 0; k < S.count; k++) {
        o = &S.pod[k];
        if (!o->kind || o == p || o->respawn > 0)
            continue;
        dx = o->body.x - p->body.x, dz = o->body.z - p->body.z;
        d2 = dx * dx + dz * dz;
        if (d2 < best)
            best = d2, nearest = o;
    }
    if (nearest != NULL) {
        f32 ux, uz, closing, share;
        d = g64pp_sqrt(best);
        if (d < NEAR_HEAR) {
            dx = nearest->body.x - p->body.x, dz = nearest->body.z - p->body.z;
            ux = d > 0.01f ? dx / d : 0.0f, uz = d > 0.01f ? dz / d : 0.0f;
            /* The speed at which the two come closer: their pitch rises as they come and falls as they go. */
            closing = (p->body.vx - nearest->body.vx) * ux + (p->body.vz - nearest->body.vz) * uz;
            share = g64pp_flat_speed(&nearest->body) / top;
            out[G64_POD_SND_NEAR_GAIN] = (s32)((1.0f - d / NEAR_HEAR) * 1000.0f);
            out[G64_POD_SND_NEAR_PITCH] = (s32)((300.0f + share * 700.0f) * g64pp_clamp(1.0f + closing / 80.0f, 0.5f, 1.8f));
            /* The pod's right is (-fz, fx). */
            out[G64_POD_SND_NEAR_PAN] = (s32)((ux * -p->body.fz + uz * p->body.fx) * 1000.0f);
        }
    }
    return 1;
}

/* ---- The HUD: this machine's own, drawn in a view draw only (g64ViewDraw). Its texts and rectangles go into the
   view's display list, which is thrown away with the view's writes to the game's memory. Places are in the game's
   320 by 240 points. */


void G64PodHudView(s32 player) {
    hudPlayer = player;
}

/* A rectangle in quarter points, filled with the primitive color (as g64hoopshud.c's). */
static void hud_quad(s32 x0, s32 y0, s32 x1, s32 y1) {
    if (x1 <= x0 || y1 <= y0)
        return;
    x1 -= 4;
    y1 -= 4;
    if (x1 < x0)
        x1 = x0;
    if (y1 < y0)
        y1 = y0;
    GBI_PUT(glistp++, GBI_OP(G_FILLRECT) | _SHIFTL(x1, 12, 12) | _SHIFTL(y1, 0, 12), _SHIFTL(x0, 12, 12) | _SHIFTL(y0, 0, 12));
}

static void hud_color(u32 rgb, s32 a) {
    gDPPipeSync(glistp++);
    gDPSetPrimColor(glistp++, 0, 0, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a);
}

static void hud_rect(f32 x0, f32 y0, f32 x1, f32 y1) {
    hud_quad((s32)(x0 * 4.0f), (s32)(y0 * 4.0f), (s32)(x1 * 4.0f), (s32)(y1 * 4.0f));
}

/* A bar: a dark plate, and part of it filled from the left. */
static void hud_bar(f32 x, f32 y, f32 w, f32 h, f32 share, u32 rgb) {
    share = g64pp_clamp(share, 0.0f, 1.0f);
    hud_color(0x101828, 170);
    hud_rect(x - 1.0f, y - 1.0f, x + w + 1.0f, y + h + 1.0f);
    hud_color(rgb, 240);
    hud_rect(x, y, x + w * share, y + h);
}

/* A text: align 0 left, 1 center, 2 right at x; y is its top. */
static void hud_text(f32 x, f32 y, u32 rgb, s32 font, f32 sc, const char *s, s32 align) {
    char row[24];
    s32 k;
    f32 w;
    for (k = 0; s[k] && k < (s32)sizeof row - 1; k++)
        row[k] = s[k];
    row[k] = 0;
    SetFont(font);
    w = GetStringPixelLength(row, sc, sc);
    NEW_TEXT((s16)(align == 1 ? x - w / 2 : align == 2 ? x - w : x), (s16)y, (rgb >> 16) & 255, (rgb >> 8) & 255,
             rgb & 255, 252, sc, sc, 1, row, 0);
    SetFont(0);
}

static void put_num(char *out, s32 *at, s32 v, s32 width) {
    char d[12];
    s32 n = 0;
    if (v < 0)
        v = 0;
    do {
        d[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0 && n < 11);
    while (n < width)
        d[n++] = '0';
    while (n > 0)
        out[(*at)++] = d[--n];
    out[*at] = 0;
}

/* An engine's icon: a body and a nozzle, in its state's color, and its heat bar under it. */
static void hud_engine(f32 x, f32 y, f32 heat, f32 wear, s32 fire) {
    u32 rgb = wear < 35.0f ? 0x40D060 : wear < 70.0f ? 0xF0C020 : 0xE03020;
    if (fire)
        rgb = (S.frame & 2) ? 0xFF8020 : 0xFFE040;
    hud_color(0x101828, 170);
    hud_rect(x - 2.0f, y - 2.0f, x + 26.0f, y + 14.0f);
    hud_color(rgb, 245);
    hud_rect(x + 2.0f, y, x + 20.0f, y + 12.0f);
    hud_rect(x + 20.0f, y + 2.0f, x + 24.0f, y + 10.0f);
    hud_rect(x, y + 3.0f, x + 2.0f, y + 9.0f);
    hud_bar(x, y + 17.0f, 24.0f, 3.0f, heat / G64PP_HEAT_MAX,
            heat >= G64PP_HEAT_WARN ? ((S.frame & 2) ? 0xFF3020 : 0xFFD040) : 0xF09030);
}

/* The place as 1ST to 16TH. */
static void place_text(char *out, s32 place) {
    static const char *const ends[4] = {"TH", "ST", "ND", "RD"};
    s32 at = 0, e = place % 10;
    put_num(out, &at, place, 1);
    if (place >= 11 && place <= 13)
        e = 0;
    out[at++] = ends[e <= 3 ? e : 0][0];
    out[at++] = ends[e <= 3 ? e : 0][1];
    out[at] = 0;
}

/* The place that counts in the race's mode: in Garib Dash the one by garibs (G64PodResult). */
static s32 mode_place(const Pod *p) {
    G64PodRecord r;
    if (S.mode == G64_POD_GARIB_DASH && G64PodResult((s32)(p - S.pod), &r))
        return r.place;
    return p->finished ? p->finished : p->place;
}

/* A garib's picture: a gold diamond 12 points wide, its middle at (x, y). */
static void hud_garib(f32 x, f32 y) {
    s32 q;
    hud_color(GARIB_COLOR, 250);
    for (q = 0; q < 6; q++)
        hud_rect(x - (f32)q, y - 6.0f + (f32)q, x + 1.0f + (f32)q, y - 5.0f + (f32)q),
        hud_rect(x - (f32)q, y + 5.0f - (f32)q, x + 1.0f + (f32)q, y + 6.0f - (f32)q);
}

/* A dark see-through plate behind a part of the HUD: the skies are as bright as the letters. */
static void hud_plate(f32 x0, f32 y0, f32 x1, f32 y1) {
    hud_color(0x101828, 150);
    hud_rect(x0, y0, x1, y1);
}

/* The map: the line's points and each pod as a dot in its color, fitted into a box at the right of the picture. */
static void hud_map(const Pod *me) {
    f32 x0 = 1.0e9f, x1 = -1.0e9f, z0 = 1.0e9f, z1 = -1.0e9f, sc, bx = 258.0f, by = 64.0f, size = 52.0f;
    s32 k;
    for (k = 0; k < S.line.count; k++) {
        const G64PSPoint *q = &S.line.pt[k];
        x0 = q->x < x0 ? q->x : x0, x1 = q->x > x1 ? q->x : x1;
        z0 = q->z < z0 ? q->z : z0, z1 = q->z > z1 ? q->z : z1;
    }
    sc = x1 - x0 > z1 - z0 ? x1 - x0 : z1 - z0;
    if (sc < 1.0f)
        return;
    sc = size / sc;
    hud_plate(bx - 4.0f, by - 4.0f, bx + size + 4.0f, by + size + 4.0f);
    bx += (size - (x1 - x0) * sc) * 0.5f;
    by += (size - (z1 - z0) * sc) * 0.5f;
    hud_color(0xE0E8F0, 200);
    for (k = 0; k < S.line.count; k++) {
        /* A mirrored track's map is flipped as its picture is. */
        f32 x = bx + (S.mirror ? x1 - S.line.pt[k].x : S.line.pt[k].x - x0) * sc, y = by + (z1 - S.line.pt[k].z) * sc;
        hud_rect(x - 0.75f, y - 0.75f, x + 0.75f, y + 0.75f);
    }
    for (k = 0; k < S.count; k++) {
        const Pod *o = &S.pod[k];
        f32 x, y, r = o == me ? 2.5f : 1.75f;
        if (!o->kind || o->out)
            continue;
        x = bx + (S.mirror ? x1 - o->body.x : o->body.x - x0) * sc, y = by + (z1 - o->body.z) * sc;
        if (o == me) {
            hud_color(0xFFFFFF, 255);
            hud_rect(x - r - 0.75f, y - r - 0.75f, x + r + 0.75f, y + r + 0.75f);
        }
        hud_color(g64prRacers[o->racer].color, 255);
        hud_rect(x - r, y - r, x + r, y + r);
    }
}

/* The places: a row for each pod in the race's order, with its color and its place. */
static void hud_places(const Pod *me) {
    s32 place, k;
    char s[8];
    for (place = 1; place <= S.count && place <= 8; place++)
        for (k = 0; k < S.count; k++) {
            const Pod *o = &S.pod[k];
            f32 y = 60.0f + (f32)(place - 1) * 9.0f;
            if (!o->kind || mode_place(o) != place)
                continue;
            hud_color(0x101828, 170);
            hud_rect(262.0f, y, 310.0f, y + 8.0f);
            hud_color(g64prRacers[o->racer].color, 255);
            hud_rect(264.0f, y + 1.5f, 269.0f, y + 6.5f);
            place_text(s, place);
            hud_text(306.0f, y - 1.0f, o == me ? 0xFFE060 : 0xFFFFFF, 0, 0.45f, s, 2);
        }
}

/* The race on the line: the place, the lap, the map or the places, WRONG WAY and FINISH. */
static void hud_race(const Pod *p) {
    char s[16];
    s32 at = 0, in = S.mode == G64_POD_LAST_GLOVE && S.phase == G64_POD_RACE && !p->out ? pods_in() : 0;
    place_text(s, mode_place(p) > 0 ? mode_place(p) : 1);
    SetFont(0);
    hud_plate(8.0f, 8.0f, 20.0f + (f32)GetStringPixelLength(s, 1.0f, 1.0f),
              S.mode == G64_POD_GARIB_DASH || S.mode == G64_POD_BALL_RUN ? 62.0f : 36.0f);
    /* Last Glove: red while the pod is one of those that go out next. */
    hud_text(14.0f, 12.0f, in > 0 && p->place > in - next_outs(in) ? 0xFF3020 : 0xFFE060, 0, 1.0f, s, 0);
    if (S.line.loop) {
        s32 lap = p->lap + 1 > S.laps ? S.laps : p->lap + 1;
        hud_text(270.0f, 30.0f, 0xFFFFFF, 1, 0.5f, "LAP", 2);
        put_num(s, &at, lap, 1);
        /* Last Glove has no last lap. */
        if (S.mode != G64_POD_LAST_GLOVE) {
            s[at++] = '/';
            put_num(s, &at, S.laps, 1);
        }
        hud_text(306.0f, 29.0f, 0xFFFFFF, 0, 0.6f, s, 2);
    }
    /* Under the place: the garibs taken, or the ball, which blinks while it lies where it fell. */
    if (S.mode == G64_POD_GARIB_DASH) {
        hud_garib(22.0f, 48.0f);
        at = 0;
        put_num(s, &at, p->garibs, 1);
        hud_text(34.0f, 40.0f, 0xFFE060, 0, 0.8f, s, 0);
    } else if (S.mode == G64_POD_BALL_RUN && (!p->ballOff || (S.frame & 4))) {
        hud_color(0x101828, 170);
        hud_rect(14.0f, 40.0f, 30.0f, 56.0f);
        hud_color(BALL_COLOR, 250);
        hud_rect(16.0f, 42.0f, 28.0f, 54.0f);
        hud_color(BALL_BAND, 250);
        hud_rect(16.0f, 46.5f, 28.0f, 49.5f);
    }
    if (p->mapMode == 0)
        hud_map(p);
    else if (p->mapMode == 1)
        hud_places(p);
    /* A watcher sees no word over the picture's middle. */
    if (G64PodWatching(hudPlayer))
        return;
    if (p->out) {
        hud_text(160.0f, 70.0f, 0xFF4030, 1, 1.2f, "OUT", 1);
        place_text(s, p->finished);
        hud_text(160.0f, 96.0f, 0xFFE060, 0, 1.2f, s, 1);
    } else if (p->finished) {
        hud_text(160.0f, 70.0f, 0x60FF80, 1, 1.2f, "FINISH", 1);
        place_text(s, mode_place(p));
        hud_text(160.0f, 96.0f, 0xFFE060, 0, 1.2f, s, 1);
    } else if (p->wrong > WRONG_FRAMES && (S.frame & 4)) {
        /* An arrow that points back, over the words. */
        s32 q;
        hud_color(0xFF3020, 240);
        for (q = 0; q < 12; q++)
            hud_rect(160.0f - (f32)q, 56.0f + (f32)q, 160.0f + (f32)q, 57.0f + (f32)q);
        hud_rect(155.0f, 68.0f, 165.0f, 76.0f);
        hud_text(160.0f, 80.0f, 0xFF4030, 1, 0.8f, "WRONG WAY", 1);
    }
}

/* Digits as bars, right-aligned at x: the results board holds more numbers than the game's text buffer takes. A
   digit is w wide and h high, with bars t thick. ':' and '.' are as wide as a bar. */
static void hud_digits(f32 x, f32 y, f32 w, f32 h, f32 t, u32 rgb, const char *s) {
    /* Each digit's bars as bits: top, top right, bottom right, bottom, bottom left, top left, middle. */
    static const u8 bars[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    f32 wide = 0.0f, m = y + (h - t) * 0.5f;
    s32 k;
    for (k = 0; s[k]; k++)
        wide += (s[k] >= '0' && s[k] <= '9' ? w : t) + t;
    x -= wide - t;
    /* A dark plate behind the digits. */
    hud_color(0x101828, 255);
    hud_rect(x - 1.0f, y - 1.0f, x + wide - t + 1.0f, y + h + 1.0f);
    hud_color(rgb, 255);
    for (k = 0; s[k]; k++) {
        if (s[k] >= '0' && s[k] <= '9') {
            u8 b = bars[s[k] - '0'];
            if (b & 1)
                hud_rect(x, y, x + w, y + t);
            if (b & 2)
                hud_rect(x + w - t, y, x + w, m + t);
            if (b & 4)
                hud_rect(x + w - t, m, x + w, y + h);
            if (b & 8)
                hud_rect(x, y + h - t, x + w, y + h);
            if (b & 16)
                hud_rect(x, m, x + t, y + h);
            if (b & 32)
                hud_rect(x, y, x + t, m + t);
            if (b & 64)
                hud_rect(x, m, x + w, m + t);
            x += w + t;
        } else {
            if (s[k] == ':')
                hud_rect(x, y + h * 0.25f - t * 0.5f, x + t, y + h * 0.25f + t * 0.5f);
            hud_rect(x, y + (s[k] == ':' ? h * 0.75f - t * 0.5f : h - t), x + t, y + (s[k] == ':' ? h * 0.75f + t * 0.5f : h));
            x += t + t;
        }
    }
}

/* The results board, a while after the race's end: a row for each pod in the order of the places, with its place,
   its racer's color and name and its time if it is in, or its garibs in Garib Dash. The view's pod is yellow on a light
   bar, and a player's pod light blue. With the next race due, the seconds until it. The names are the board's only
   text. */
static void hud_board(const Pod *me) {
    G64PodRecord r;
    char s[16];
    s32 cols = S.count > 8 ? 2 : 1, rows = cols == 2 ? (S.count + 1) / 2 : S.count, k, at;
    f32 pitch = rows > 6 ? 19.0f : 22.0f, top = 44.0f;
    if (rows < 1)
        return;
    hud_color(0x101828, 200);
    if (cols == 2)
        hud_rect(8.0f, top - 5.0f, 312.0f, top + (f32)rows * pitch);
    else
        hud_rect(82.0f, top - 5.0f, 238.0f, top + (f32)rows * pitch);
    for (k = 0; k < S.count; k++) {
        f32 x, y;
        u32 rgb;
        if (!G64PodResult(k, &r) || r.place < 1 || r.place > rows * cols)
            continue;
        rgb = &S.pod[k] == me ? 0xFFE060 : r.kind == 1 ? 0x80E0FF : 0xFFFFFF;
        x = cols == 2 ? 12.0f + (f32)((r.place - 1) / rows) * 152.0f : 86.0f;
        y = top + (f32)((r.place - 1) % rows) * pitch;
        if (&S.pod[k] == me) {
            hud_color(0x5878B0, 150);
            hud_rect(x - 1.0f, y - 2.0f, x + 147.0f, y + 15.0f);
        }
        at = 0;
        put_num(s, &at, r.place, 1);
        hud_digits(x + 18.0f, y + 1.0f, 6.0f, 10.0f, 1.5f, 0xFFE060, s);
        hud_color(g64prRacers[r.racer].color, 255);
        hud_rect(x + 22.0f, y + 2.0f, x + 30.0f, y + 10.0f);
        hud_text(x + 34.0f, y + 1.0f, rgb, 1, 0.42f, g64prRacers[r.racer].name, 0);
        if (S.mode == G64_POD_GARIB_DASH) {
            at = 0;
            put_num(s, &at, r.garibs, 1);
            hud_digits(x + 144.0f, y + 2.0f, 4.5f, 8.0f, 1.0f, 0xFFE060, s);
        } else if (S.pod[k].finished) {
            /* In Last Glove, the time at which the pod went out, in gray. */
            s32 t = S.pod[k].finishClock;
            at = 0;
            put_num(s, &at, t / (20 * 60), 1);
            s[at++] = ':';
            put_num(s, &at, t / 20 % 60, 2);
            s[at++] = '.';
            put_num(s, &at, t % 20 / 2, 1);
            hud_digits(x + 144.0f, y + 2.0f, 4.5f, 8.0f, 1.0f, S.pod[k].out ? 0x9098A8 : 0xFFFFFF, s);
        }
    }
    if (S.autoNext > 0 && S.phase == G64_POD_DONE) {
        s32 left = S.autoNext - (S.clock - S.doneAt) / 20;
        at = 0;
        put_num(s, &at, left > 0 ? left : 0, 1);
        hud_text(158.0f, 214.0f, 0xFFFFFF, 1, 0.55f, "NEXT", 2);
        hud_digits(164.0f + (at > 1 ? 18.0f : 8.0f), 213.0f, 7.0f, 12.0f, 2.0f, 0xFFE060, s);
    }
}

/* The racer select: the racer's and the pod's names between two arrows, the seven stats as bars, the seconds left,
   and READY once the player has picked. */
static void hud_pick(const Pod *p) {
    static const char *const labels[G64PP_STATS] = {"TOP SPEED", "ACCEL", "TURNING", "TRACTION",
                                                    "AIR BRAKE", "COOLING", "REPAIR"};
    const G64PRRacer *r = &g64prRacers[p->racer];
    char s[8];
    s32 k, q, at = 0, left = S.wantPick - S.clock / 20;
    put_num(s, &at, left > 0 ? left : 0, 1);
    hud_text(306.0f, 14.0f, 0xFFFFFF, 0, 0.7f, s, 2);
    hud_text(160.0f, 16.0f, 0xFFE060, 0, 1.0f, r->name, 1);
    hud_text(160.0f, 42.0f, 0xFFFFFF, 1, 0.5f, r->pod, 1);
    if (!p->ready) {
        /* The arrows: a triangle of rows at each side. */
        hud_color(0xFFE060, 240);
        for (q = 0; q < 8; q++) {
            hud_rect(40.0f + (f32)q, 24.0f - (f32)q, 41.0f + (f32)q, 25.0f + (f32)q);
            hud_rect(279.0f - (f32)q, 24.0f - (f32)q, 280.0f - (f32)q, 25.0f + (f32)q);
        }
    } else {
        hud_text(160.0f, 96.0f, 0x60FF80, 1, 1.0f, "READY", 1);
    }
    hud_color(0x101828, 150);
    hud_rect(10.0f, 144.0f, 186.0f, 228.0f);
    for (k = 0; k < G64PP_STATS; k++) {
        s32 v = r->stats[k];
        f32 y = 148.0f + (f32)k * 11.0f;
        hud_text(16.0f, y - 1.0f, 0xFFFFFF, 1, 0.42f, labels[k], 0);
        hud_bar(100.0f, y + 1.0f, 80.0f, 5.0f, (f32)v / (f32)G64PP_STAT_MAX,
                v >= 130 ? 0x60E070 : v <= 70 ? 0xF09030 : 0xE8E8E8);
    }
}

s32 G64PaneOverShown(void);
s32 G64PodHud(void) {
    Pod *p;
    G64PPParams par;
    char s[16];
    s32 at = 0, step = -1, watch, board;
    f32 sp, top;
    /* The pause menu's pane is over the middle of the picture: the HUD waits behind it. */
    if (!g64ViewDraw || !G64PodRunning() || S.phase == G64_POD_WAIT || G64PaneOverShown())
        return 0;
    p = pod_of(hudPlayer);
    /* A watcher's HUD is the watched pod's. */
    watch = G64PodWatching(hudPlayer);
    if (watch)
        p = view_pod();
    board = S.phase == G64_POD_DONE && S.clock - S.doneAt >= BOARD_WAIT;
    /* A player who is in sees the results so far while others still race, and on through the race's end. */
    if ((S.phase == G64_POD_RACE || S.phase == G64_POD_DONE) && !watch && p != NULL && p->finished &&
        S.clock - p->finishClock >= BOARD_EARLY)
        board = 1;
    gDPPipeSync(glistp++);
    gDPSetCycleType(glistp++, G_CYC_1CYCLE);
    gDPSetRenderMode(glistp++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(glistp++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    if (S.phase == G64_POD_PICK) {
        if (p != NULL)
            hud_pick(p);
        G64ArenaHudDrawn();
        return 1;
    }
    /* Top right: the race's time. */
    {
        s32 t = S.phase == G64_POD_RACE ? S.clock : S.phase == G64_POD_DONE ? S.doneAt : 0;
        hud_plate(242.0f, 9.0f, 312.0f, !board && p != NULL && S.line.loop ? 46.0f : 32.0f);
        put_num(s, &at, t / (20 * 60), 1);
        s[at++] = ':';
        put_num(s, &at, t / 20 % 60, 2);
        s[at++] = '.';
        put_num(s, &at, t % 20 / 2, 1);
        hud_text(306.0f, 14.0f, 0xFFFFFF, 0, 0.7f, s, 2);
    }
    if (board) {
        /* A watcher's own pod, when they had one, is the row that stands out. */
        hud_board(pod_of(hudPlayer) != NULL ? pod_of(hudPlayer) : p);
        G64ArenaHudDrawn();
        return 1;
    }
    if (watch && p != NULL)
        hud_text(160.0f, 212.0f, 0xFFFFFF, 1, 0.5f, g64prRacers[p->racer].name, 1);
    if (p != NULL && !p->out) {
        const G64PPBody *b = &p->body;
        par = g64pp_params(p->stats);
        top = par.top > 1.0f ? par.top : 1.0f;
        sp = p->respawn > 0 ? 0.0f : g64pp_flat_speed(b);
        /* Bottom right: the speed, its bar, and the boost meter with its light. */
        at = 0;
        put_num(s, &at, (s32)(sp * 15.0f), 1);
        hud_text(306.0f, 186.0f, b->boosting ? 0x80E0FF : 0xFFFFFF, 0, 0.8f, s, 2);
        hud_bar(246.0f, 208.0f, 60.0f, 4.0f, sp / top, b->boosting ? 0x80E0FF : 0xF0F0F0);
        hud_bar(246.0f, 216.0f, 60.0f, 4.0f, b->boosting ? 1.0f : b->boostCharge,
                b->boosting ? ((S.frame & 2) ? 0xFFFFFF : 0x80E0FF) : 0x3080F0);
        hud_color(0x101828, 170);
        hud_rect(234.0f, 214.0f, 242.0f, 222.0f);
        hud_color(b->boostCharge >= 1.0f ? ((S.frame & 4) ? 0x60FF80 : 0xC0FFD0) : b->boosting ? 0x80E0FF : 0x304038, 245);
        hud_rect(235.5f, 215.5f, 240.5f, 220.5f);
        /* Bottom left: the two engines, the left one first. */
        hud_engine(16.0f, 196.0f, b->heat[0], b->wear[0], b->fire[0]);
        hud_engine(46.0f, 196.0f, b->heat[1], b->wear[1], b->fire[1]);
    }
    if (p != NULL && S.line.count >= 2)
        hud_race(p);
    /* The middle: the countdown, then GO. */
    if (S.phase == G64_POD_GRID)
        step = 3 - S.clock / (COUNTDOWN / 3);
    else if (S.phase == G64_POD_RACE && S.clock < COUNTDOWN / 3)
        step = 0;
    if (step >= 1 && step <= 3) {
        s[0] = (char)('0' + step), s[1] = 0;
        hud_text(160.0f, 80.0f, 0xFFE060, 0, 1.6f, s, 1);
    } else if (step == 0) {
        hud_text(160.0f, 84.0f, 0x60FF80, 1, 1.4f, "GO", 1);
    }
    G64ArenaHudDrawn();
    return 1;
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

s32 G64PodRace(s32 pod, s32 *player, s32 *lap, s32 *place, s32 *finished) {
    const Pod *p;
    if (!G64PodRunning() || pod < 0 || pod >= S.count || !S.pod[pod].kind)
        return 0;
    p = &S.pod[pod];
    *player = p->player;
    *lap = p->lap;
    *place = p->place;
    *finished = p->finished;
    return p->kind;
}

/* For tests: the name of the level's loaded object number k, counted over the five object banks, and its bank. 0
   past the last. */
s32 G64PodTestModel(s32 k, char name[9], s32 *bank) {
    s32 x, y, i;
    for (x = 0; x < 5; x++) {
        if (!objectBanks[x].data)
            continue;
        for (y = 0; y < objectBanks[x].count; y++, k--) {
            ObjectInstance *inst = (ObjectInstance *)objectBanks[x].entries[y].inst;
            if (k > 0)
                continue;
            name[0] = 0;
            if (inst != NULL && inst->obj != NULL)
                for (i = 0; i < 8; i++)
                    name[i] = inst->obj->name[i], name[i + 1] = 0;
            *bank = x;
            return 1;
        }
    }
    return 0;
}

/* ---- The pilots

   Each pod's pilot sits in its cockpit. A racer from the game is drawn with the game's own model, found by name in
   the loaded banks of the player's ROM. A racer whose model isn't loaded in this level, and every racer of Glod's
   own, is drawn as a glove. The pilots are actors cloned from a player's glove and posed in the race's logic, the same
   on every machine (G64PodProxies). */

/* Each racer's model by name, empty for a glove, and its height above the seat. A closed cockpit raises its pilot. */
static const char pilots[G64PR_RACERS][8] = {
    "",        "LFsBody", "Lob_Bod", "chuckhe", "dennisb", "chestba", "swishhe", "RapHear",
    "crumpet", "eth_che", "KBody",   "Yoofo",   "SukBody", "",        "",        "",
    "",        "",        "",        "",        "",        "",        "gball",   "",
};
static const s8 pilotLift[G64PR_RACERS] = {0, 8, 0, 0, 0, 6, 0, 0, 0, 14, 8, 6, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0};

/* The loaded model named name (up to 8 letters) and its scale in the level, from an actor of the level drawn with it.
   NULL when no actor of the level has it. */
static Object *loaded_model(const char *name, f32 *scale) {
    Actor *a;
    s32 i;
    if (name[0] == 0)
        return NULL;
    for (a = actorList.head.next; a != &actorList.head && a != NULL; a = a->next) {
        ObjectInstance *inst = (ObjectInstance *)a->inst;
        if (inst == NULL || inst->obj == NULL || a->scale.x <= 0.0f)
            continue;
        for (i = 0; i < 8 && name[i] && inst->obj->name[i] == name[i]; i++)
            ;
        if (i == 8 || (name[i] == 0 && inst->obj->name[i] == 0)) {
            *scale = a->scale.x;
            return inst->obj;
        }
    }
    return NULL;
}

static Actor *pilot_glove(void) {
    s32 p;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g = G64PlayerGlove(p);
        if (g != NULL)
            return g;
    }
    return NULL;
}

/* A new actor at the back of the actor list, as basketball's bots (g64hoops.c). */
static Actor *pilot_actor(const Actor *from) {
    Actor *a = (Actor *)JallocAlloc(sizeof(Actor), 1, (char *)"G64PodPilot");
    if (a == NULL)
        return NULL;
    memcpy((u8 *)a + ACTOR_LINKS, (const u8 *)from + ACTOR_LINKS, sizeof(Actor) - ACTOR_LINKS);
    a->flags = (a->flags | 4) & ~ACTOR_CLEAR;
    a->link = NULL;
    a->anim = NULL;
    AddActor(a);
    if (a->next && a->prev == &actorList.head) {
        a->prev->next = a->next;
        a->next->prev = a->prev;
        a->next = &actorList.head;
        a->prev = actorList.head.prev;
        actorList.head.prev->next = a;
        actorList.head.prev = a;
    }
    return a;
}

void G64PodProxies(void) {
    s32 k;
    Actor *g;
    if (!S.on || S.phase < G64_POD_GRID)
        return;
    g = pilot_glove();
    if (g == NULL)
        return;
    for (k = 0; k < PODS; k++) {
        const Pod *p = &S.pod[k];
        Actor *a;
        Object *m;
        Vec3 rot;
        f32 lift, scale;
        if (p->kind == 0 || p->out || p->wrecked || (p->respawn > 0 && (p->respawn & 2))
            || g64PodMeshes[p->racer * 3 + 2].count > 0) {
            if (pilotActor[k] != NULL)
                ZERO_VECTOR(&((Actor *)pilotActor[k])->scale);
            continue;
        }
        if (pilotActor[k] == NULL) {
            pilotActor[k] = pilot_actor(g);
            if (pilotActor[k] == NULL)
                continue;
        }
        a = pilotActor[k];
        m = loaded_model(pilots[p->racer], &scale);
        pilotModel[k] = m;
        if (m != NULL) {
            scale *= PILOT_SIZE;
            lift = pilotLift[p->racer];
        } else {
            scale = PILOT_GLOVE;
            lift = FOOT_GLOVE;
        }
        /* The big heads cheat: every pilot twice as big. */
        if (S.cheats & G64_POD_CHEAT_HEADS)
            scale *= 2.0f, lift *= 2.0f;
        a->flags = (a->flags | 4) & ~ACTOR_CLEAR;
        a->link = NULL;
        a->anim = NULL;
        a->pos.x = p->body.x;
        a->pos.y = p->body.y + PILOT_SEAT + lift;
        a->pos.z = p->body.z;
        a->prevPos = a->pos;
        a->vel.x = a->vel.y = a->vel.z = 0.0f;
        rot.x = 0.0f;
        rot.y = atan2(p->body.fx, p->body.fz);
        rot.z = 0.0f;
        a->rot = rot;
        a->rotAim = rot;
        GetQuaternionFromXYZRot(&a->rotQuat, &rot);
        a->scale.x = a->scale.y = a->scale.z = scale;
        a->alpha = 255;
    }
}

/* The model a pilot is drawn with: its racer's, or NULL for the glove it was cloned from (object.c, DrawActor). */
Object *G64PodModel(Actor *a, f32 *time, f32 *size) {
    s32 k;
    if (a == NULL || !S.on)
        return NULL;
    for (k = 0; k < PODS; k++)
        if (pilotActor[k] != NULL && a == pilotActor[k]) {
            if (pilotModel[k] == NULL)
                return NULL;
            *time = 0.0f;
            *size = 1.0f;
            return pilotModel[k];
        }
    return NULL;
}

/* 1 for a pilot: drawn also out of this camera's sight (object.c). */
s32 G64PodActor(Actor *a) {
    s32 k;
    if (a == NULL || !S.on)
        return 0;
    for (k = 0; k < PODS; k++)
        if (pilotActor[k] != NULL && a == pilotActor[k])
            return 1;
    return 0;
}

/* ---- Results, for the tournament (netplay.c) */

s32 G64PodOver(void) {
    return G64PodRunning() && S.phase == G64_POD_DONE && S.clock - S.doneAt >= OVER_WAIT;
}

s32 G64PodResult(s32 k, G64PodRecord *out) {
    const Pod *p;
    if (!G64PodRunning() || k < 0 || k >= S.count || S.pod[k].kind == 0)
        return 0;
    p = &S.pod[k];
    out->kind = p->kind;
    out->player = p->player;
    out->racer = p->racer;
    out->place = p->finished ? p->finished : p->place;
    out->finished = p->finished != 0 && !p->out;
    out->clock = out->finished ? p->finishClock : 0;
    out->hurt = (s32)p->hurt;
    out->blasts = p->blasts;
    out->garibs = p->garibs;
    out->bag = p->bag;
    /* Garib Dash: the most garibs first; the race's place breaks a tie. */
    if (S.mode == G64_POD_GARIB_DASH) {
        s32 j, place = 1, mine = out->place;
        for (j = 0; j < S.count; j++) {
            const Pod *o = &S.pod[j];
            s32 theirs = o->finished ? o->finished : o->place;
            if (j != k && o->kind && (o->garibs > p->garibs || (o->garibs == p->garibs && theirs < mine)))
                place++;
        }
        out->place = place;
    }
    return 1;
}

/* For tests: pod k's pilot: 2 drawn from scratch, 1 with its racer's model from the ROM (named in name), 0 as a
   glove, -1 without a pilot. */
s32 G64PodTestPilot(s32 k, char *name) {
    s32 i;
    name[0] = 0;
    if (k < 0 || k >= PODS || S.pod[k].kind == 0)
        return -1;
    if (g64PodMeshes[S.pod[k].racer * 3 + 2].count > 0)
        return 2;
    if (pilotActor[k] == NULL || ((Actor *)pilotActor[k])->scale.x <= 0.0f)
        return -1;
    if (pilotModel[k] == NULL)
        return 0;
    for (i = 0; i < 8; i++)
        name[i] = ((Object *)pilotModel[k])->name[i], name[i + 1] = 0;
    return 1;
}

/* For tests: actor k of the level's list: its model's name, its scale and its height. Returns 0 past the last. */
s32 G64PodTestActor(s32 k, char *name, f32 *scale, f32 *y) {
    Actor *a;
    s32 i;
    for (a = actorList.head.next; a != &actorList.head && a != NULL; a = a->next, k--) {
        ObjectInstance *inst = (ObjectInstance *)a->inst;
        if (k > 0)
            continue;
        name[0] = 0;
        if (inst != NULL && inst->obj != NULL)
            for (i = 0; i < 8; i++)
                name[i] = inst->obj->name[i], name[i + 1] = 0;
        *scale = a->scale.x;
        *y = a->type;
        return 1;
    }
    return 0;
}

/* For tests: the racer of a player's pod (100 and up for a bot), and its first stat; -1 for none. */
s32 G64PodTestRacer(s32 player, s32 *top) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    if (p == NULL)
        return -1;
    *top = p->stats[G64PP_TOP];
    return p->racer;
}

/* For tests: 1 while a pod lies wrecked. */
s32 G64PodTestWrecked(s32 player) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    return p != NULL && p->wrecked;
}

/* For tests: a pod's top speed in units a frame, or 0. */
f32 G64PodTestTop(s32 player) {
    Pod *p = G64PodRunning() ? pod_of(player) : NULL;
    return p != NULL ? g64pp_params(p->stats).top : 0.0f;
}

f32 G64PodTestDistance(s32 player) {
    Pod *p = pod_of(player);
    return p ? p->dist : 0.0f;
}

/* For tests: the hidden bag's place and the line's point beside it, from 1; 0 for none. */
s32 G64PodTestBag(f32 at[3]) {
    if (!S.bagOn)
        return 0;
    at[0] = S.bag[0], at[1] = S.bag[1], at[2] = S.bag[2];
    return S.bagSeg + 1;
}

/* For tests: the line's point k (wrapped on a lap) and player's segment; returns the line's points. */
s32 G64PodTestLine(s32 player, s32 k, f32 at[3], s32 *seg) {
    const Pod *p = pod_of(player);
    if (S.line.count < 2)
        return 0;
    k = g64ps_wrap(&S.line, k);
    at[0] = S.line.pt[k].x, at[1] = S.line.pt[k].y, at[2] = S.line.pt[k].z;
    *seg = p != NULL ? p->seg : 0;
    return S.line.count;
}

s32 G64PodTestCount(s32 which) {
    if (which == 30)
        return roadVtx != NULL && on_road() ? ROAD_ACROSS * (S.line.count + 1) : 0;
    /* 40 to 55: what holds pod which - 40: 1 repairing, 2 a fire, 4 in the air, 8 waiting to come back, 16 boosting. */
    if (which >= 40 && which < 40 + PODS && which - 40 < S.count) {
        const Pod *p = &S.pod[which - 40];
        return (p->body.repairTime > 0) | ((p->body.fire[0] || p->body.fire[1]) << 1) | ((p->body.air > 0) << 2) |
               ((p->respawn > 0) << 3) | ((p->body.boosting != 0) << 4);
    }
    /* 60 to 75: pod which - 60's worse engine wear, and 80 to 95 its worse heat, in hundredths. */
    if (which >= 60 && which < 60 + PODS && which - 60 < S.count) {
        const Pod *p = &S.pod[which - 60];
        return (s32)((p->body.wear[0] > p->body.wear[1] ? p->body.wear[0] : p->body.wear[1]) * 100.0f);
    }
    if (which >= 80 && which < 80 + PODS && which - 80 < S.count) {
        const Pod *p = &S.pod[which - 80];
        return (s32)((p->body.heat[0] > p->body.heat[1] ? p->body.heat[0] : p->body.heat[1]) * 100.0f);
    }
    if (which == 0)
        return S.raced;
    if (which == 1)
        return S.respawns;
    if (which == 2)
        return (s32)S.hardest;
    if (which == 3)
        return S.boosts;
    if (which == 4)
        return S.fires;
    if (which == 5)
        return S.outs;
    if (which == 6)
        return S.wrecks;
    if (which == 7)
        return (s32)S.hottest;
    if (which == 8)
        return S.botRespawns;
    if (which == 9)
        return S.strips;
    if (which == 10)
        return S.stripPushes;
    if (which == 11)
        return S.hazards;
    if (which == 12)
        return S.scorches;
    if (which == 13)
        return S.knocks;
    if (which == 14)
        return S.cuts;
    if (which == 15)
        return S.cutsTaken;
    if (which == 16)
        return S.garibsTaken;
    if (which == 17)
        return S.ballDrops;
    if (which == 18)
        return S.ballPicks;
    if (which == 19)
        return S.lastOuts;
    if (which == 20)
        return S.mode;
    if (which == 21)
        return S.netPicks;
    if (which == 22)
        return S.cap;
    if (which == 23)
        return S.botTaken;
    if (which == 24)
        return (s32)S.cheats;
    if (which == 25)
        return S.mirror;
    if (which == 26)
        return S.autoFrames;
    if (which == 28)
        return S.bagOn ? S.bagsTaken + 1 : 0;
    if (which == 29)
        return S.bagOn;
    if (which == 27)
        return pilotActor[0] != NULL ? (s32)(((Actor *)pilotActor[0])->scale.x * 10000.0f + 0.5f) : 0;
    return 0;
}

PORT_C_END
