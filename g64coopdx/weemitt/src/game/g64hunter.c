/* g64coopdx: the hunter (g64hunter.h). A dark glove with red eyes that chases the nearest player in play. A script
   sets it with a difficulty, reads where it is and whom it touches, and decides what a touch does (the packs Hunter
   1 to 6 and Horror in packs-extra/ of the repository around this copy of weemitt).

   The difficulties:
   1. It walks its target's path, at least 5 seconds behind, slower than a glove runs.
   2. It walks the path at least 3 seconds behind, as fast as a glove runs.
   3. As 2, 1 second behind. While it sees its target, it walks straight at it over the ground.
   4. As 3, but faster than a glove on open ground, and it jumps a gap on its way.
   5. As 4, but it heads for where its target will be.
   6. It flies straight at its target, through walls, slowly, and never stops.
   A hunter that can't get on (stuck, or fallen) comes back on its target's path, behind the target by its delay.

   Everything here is game state, the same on every machine. The variables below lie with the game's other variables
   in a savestate, and G64HunterHash puts them in the hash that machines compare. The paths, the hunters' actors and
   the eyes' vertices are on the game's heap. The steering uses no library math (g64huntersteer.h, maths.c). */
PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "game.h"
#include "jalloc.h"
#include "hand.h"
#include "maths.h"
#include "display.h"
#include "actor.h"
#include "platform.h"
#include "collision.h"
#include "g64players.h"
#include "g64forge.h"
#include "g64hunter.h"
#include "g64huntersteer.h"

extern s32 frameCount;
extern u8 gamePaused;
extern Actor camera;
void AddActor(Actor *actor);
void SubActor(Actor *actor);
Actor *G64PlayerGlove(s32 who);
s32 G64PlayerDying(s32 who);
f32 port_sinf(f32 x);
f32 port_cosf(f32 x);

/* A glove runs about 7 units a frame (measured in Atlantis 3). */
#define GLOVE_SPEED 7.0f
/* Frames of each player's path that are kept. */
#define TRAIL 600
/* A glove that moves farther than this in one frame was moved by the game (a respawn, a teleport): its path starts
   again. */
#define TRAIL_CUT 250.0f
/* How near a hunter must be to a place of the path to get on it. */
#define ACQUIRE 40.0f
/* How near a glove must come to a hunter to touch it. */
#define TOUCH 30.0f
/* How far a hunter sees, and how often it looks (frames). */
#define SIGHT 2000.0f
#define SIGHT_EVERY 4
/* The height of the line of sight above the hunter and the glove. */
#define EYE_HEIGHT 20.0f
/* A step up and a step down that a walking hunter takes; a drop deeper than DROP is a gap. */
#define STEP_UP 30.0f
#define STEP_DOWN 40.0f
#define DROP 250.0f
#define GRAVITY 1.6f
#define JUMP 14.0f
/* A hunter that falls this far below the ground it last stood on comes back on the path. */
#define FALL 1200.0f
/* Every STUCK_EVERY frames: a hunter that wanted to move and moved less than a quarter of it comes back on the path. */
#define STUCK_EVERY 60
/* The frames a hunter that can't come back on the path goes through walls. */
#define GHOST 40
/* How much larger than a player's glove the hunter is drawn. A glove's own scale is 0.05 (hand.c). */
#define HUNTER_SIZE 1.4f
#define GLOVE_SCALE 0.05f
#define FOOT 13.0f
#define HUNTER_TINT 0x2C1C22
#define OUT_TINT 0x8A8A8A

enum { MODE_TRAIL, MODE_DIRECT, MODE_FLY };

/* Each difficulty's delay on the path (frames), its speed on the path, its speed straight at the target, whether it
   looks, jumps and leads. */
typedef struct {
    s16 delay;
    s8 sees, jumps, leads, flies;
    f32 trailSpeed, directSpeed;
} HunterKind;

static const HunterKind kinds[7] = {
    {0, 0, 0, 0, 0, 0.0f, 0.0f},
    {100, 0, 0, 0, 0, GLOVE_SPEED * 0.75f, 0.0f},
    {60, 0, 0, 0, 0, GLOVE_SPEED, 0.0f},
    {20, 1, 0, 0, 0, GLOVE_SPEED, GLOVE_SPEED},
    {20, 1, 1, 0, 0, GLOVE_SPEED, GLOVE_SPEED * 1.25f},
    {20, 1, 1, 1, 0, GLOVE_SPEED, GLOVE_SPEED * 1.25f},
    {0, 0, 0, 0, 1, 0.0f, GLOVE_SPEED * 0.55f},
};

typedef struct {
    s8 kind;      /* the difficulty, 0 for none */
    s8 target;    /* a player, or -1 */
    s8 mode;
    s8 onPath;    /* 1 once it walks its target's path */
    s8 inAir;
    s8 sees;      /* it saw its target at its last look */
    s8 moving;    /* it moved in the last frame */
    s8 blocked;   /* frames before it tries to walk straight again */
    s32 cursor;   /* the place of the path it walks to */
    s32 pathGen;  /* the target's path it walks */
    s32 frames;   /* frames since it was set */
    Vec3 pos, vel;
    f32 yaw;
    f32 groundY;  /* the height of the ground it last stood on */
    Vec3 windowPos; /* where it was at the start of the stuck test's window */
    f32 wanted;   /* how far it wanted to move in the window */
    s32 comebacks;
    s16 wait;     /* frames before it moves */
    s16 ghost;    /* frames it goes straight at its target through walls (come_back) */
} Hunter;

static Hunter hunters[G64_HUNTERS];
static u32 outBits;
static s32 fogOn, fogNear, fogFar;
static u32 fogColor;
/* Each player's path while a hunter is set: its length since it last started, and how many times it started. */
static s32 trailLen[G64_MAX_PLAYERS];
static s32 trailGen[G64_MAX_PLAYERS];
static PTR32(Vec3) trail[G64_MAX_PLAYERS];
static PTR32(Actor) hunterActor[G64_HUNTERS];
static PTR32(AnimState) hunterAnim[G64_HUNTERS];
static PTR32(Vtx) eyeVtx;

static void make_eyes(void);

static G64HVec *hv(Vec3 *v) {
    return (G64HVec *)v;
}

/* ---- What a script sets */

void G64SetHunter(s32 k, s32 difficulty, f32 x, f32 y, f32 z, s32 wait) {
    Hunter *h;
    if (k < 0 || k >= G64_HUNTERS || difficulty < 0 || difficulty > 6 || wait < 0 || wait > G64_HUNTER_MAX_WAIT)
        return;
    h = &hunters[k];
    memset(h, 0, sizeof *h);
    h->target = -1;
    if (difficulty == 0)
        return;
    h->kind = (s8)difficulty;
    h->mode = kinds[difficulty].flies ? MODE_FLY : MODE_TRAIL;
    h->pos.x = x;
    h->pos.y = y;
    h->pos.z = z;
    h->groundY = y;
    h->inAir = !kinds[difficulty].flies;
    h->windowPos = h->pos;
    h->wait = (s16)wait;
}

s32 G64HunterPosition(s32 k, f32 *x, f32 *y, f32 *z) {
    if (k < 0 || k >= G64_HUNTERS || hunters[k].kind == 0)
        return 0;
    *x = hunters[k].pos.x;
    *y = hunters[k].pos.y;
    *z = hunters[k].pos.z;
    return 1;
}

s32 G64HunterTarget(s32 k) {
    if (k < 0 || k >= G64_HUNTERS || hunters[k].kind == 0)
        return -1;
    return hunters[k].target;
}

void G64SetOut(s32 player, s32 out) {
    if (player < 0 || player >= G64_MAX_PLAYERS)
        return;
    if (out) {
        s32 k;
        outBits |= 1u << player;
        /* A hunter that chased the player chooses again at its next step. */
        for (k = 0; k < G64_HUNTERS; k++)
            if (hunters[k].target == player) {
                hunters[k].target = -1;
                hunters[k].onPath = 0;
            }
    } else
        outBits &= ~(1u << player);
}

s32 G64PlayerOut(s32 player) {
    return player >= 0 && player < G64_MAX_PLAYERS && ((outBits >> player) & 1);
}

u32 G64HunterOutBits(void) {
    return outBits;
}

void G64SetHunterFog(s32 on, s32 fogStart, s32 fogEnd, u32 rgb) {
    if (!on) {
        fogOn = 0;
        return;
    }
    if (fogStart < 0 || fogEnd > 1000 || fogStart >= fogEnd)
        return;
    fogOn = 1;
    fogNear = fogStart;
    fogFar = fogEnd;
    fogColor = rgb & 0xFFFFFF;
}

/* A player the hunters may chase and touch: in this game, with a glove, not out, not dying, not in edit mode. */
static s32 in_play(s32 p) {
    return G64PlayerGlove(p) != NULL && !G64PlayerOut(p) && !G64PlayerDying(p) && !G64ForgeParked(p);
}

s32 G64HunterTouch(s32 k) {
    Hunter *h;
    s32 p, i;
    if (k < 0 || k >= G64_HUNTERS || hunters[k].kind == 0)
        return -1;
    h = &hunters[k];
    for (i = -1; i < G64_MAX_PLAYERS; i++) {
        Actor *g;
        p = i < 0 ? h->target : i;
        if (p < 0 || !in_play(p))
            continue;
        g = G64PlayerGlove(p);
        if (g64h_dist(hv(&g->pos), hv(&h->pos)) < TOUCH)
            return p;
    }
    return -1;
}

/* ---- The players' paths */

static s32 any_hunter(void) {
    s32 k;
    for (k = 0; k < G64_HUNTERS; k++)
        if (hunters[k].kind)
            return 1;
    return 0;
}

static void restart_trail(s32 p) {
    trailLen[p] = 0;
    trailGen[p]++;
}

static void record_trails(void) {
    s32 p;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g = G64PlayerGlove(p);
        Vec3 *ring;
        if (g == NULL) {
            if (trailLen[p])
                restart_trail(p);
            continue;
        }
        if (trail[p] == NULL) {
            trail[p] = (Vec3 *)JallocAlloc(sizeof(Vec3) * TRAIL, 1, "G64HunterPath");
            if (trail[p] == NULL)
                continue;
            restart_trail(p);
        }
        ring = trail[p];
        if (trailLen[p] > 0 && g64h_dist(hv(&ring[(trailLen[p] - 1) % TRAIL]), hv(&g->pos)) > TRAIL_CUT)
            restart_trail(p);
        ring[trailLen[p] % TRAIL] = g->pos;
        if (trailLen[p] < 0x7FFFFFFF)
            trailLen[p]++;
    }
}

/* ---- The ground and the line of sight */

/* The height of the ground under a place, from a little above it. 0 when there's none. */
static s32 ground_at(f32 x, f32 y, f32 z, f32 *groundY) {
    Vec3 probe;
    Vec3 *floor;
    Platform *plat;
    f32 alt;
    probe.x = x;
    probe.y = y + STEP_UP;
    probe.z = z;
    alt = Altitude(&probe, &floor, &plat, NULL);
    if (alt < 0.0f || floor == NULL)
        return 0;
    *groundY = probe.y - alt;
    return 1;
}

s32 G64HunterGround(f32 x, f32 y, f32 z, f32 *groundY) {
    if (!GameBeingPlayed())
        return 0;
    return ground_at(x, y, z, groundY);
}

/* The work of the last segment_clear, for a script's budget. */
static s32 clearWork;

static s32 faces_block(Actor *a, const G64HVec *from, const G64HVec *to) {
    u32 k, n;
    clearWork++;
    if (a->inst == NULL || a->inst->obj == NULL || a->inst->obj->mesh == NULL || a->faces == NULL)
        return 0;
    if (!g64h_segment_near2d(from, to, hv(&a->pos), a->radius))
        return 0;
    n = a->inst->obj->mesh->numFaces;
    clearWork += (s32)n;
    for (k = 0; k < n; k++) {
        CollFace *f = &a->faces[k];
        if (g64h_segment_hits(from, to, hv(&f->edgeStart[0]), hv(&f->edgeStart[1]), hv(&f->edgeStart[2])))
            return 1;
    }
    return 0;
}

/* 1 when no collision face of the level or of a platform lies between the two points: the faces Altitude reads. */
static s32 segment_clear(const G64HVec *from, const G64HVec *to) {
    Actor *act;
    Platform *pl;
    clearWork = 0;
    for (act = collisionList.head.collNext; act != &collisionList.head; act = act->collNext)
        if (faces_block(act, from, to))
            return 0;
    for (pl = platformList.head.next; pl != &platformList.head; pl = pl->next) {
        if (pl->flags & 0x84)
            continue;
        /* As Altitude does: a platform's faces follow it once a frame. */
        if (pl->lastUpdate < frameCount)
            RecalculatePlatformInfo(pl);
        if (faces_block(&pl->actor, from, to))
            return 0;
    }
    return 1;
}

/* The same between two places, each at the height of an eye. */
static s32 line_of_sight(const Vec3 *a, const Vec3 *b) {
    G64HVec from, to;
    from.x = a->x;
    from.y = a->y + EYE_HEIGHT;
    from.z = a->z;
    to.x = b->x;
    to.y = b->y + EYE_HEIGHT;
    to.z = b->z;
    return segment_clear(&from, &to);
}

s32 G64HunterClearWork(void) {
    return clearWork;
}

s32 G64HunterClear(const Vec3 *a, const Vec3 *b) {
    G64HVec from, to;
    clearWork = 0;
    if (!GameBeingPlayed())
        return 0;
    from.x = a->x;
    from.y = a->y;
    from.z = a->z;
    to.x = b->x;
    to.y = b->y;
    to.z = b->z;
    return segment_clear(&from, &to);
}

/* ---- Moving */

static void face(Hunter *h, f32 dx, f32 dz) {
    if (dx * dx + dz * dz > 0.01f)
        h->yaw = atan2(dx, dz);
}

/* The least distance across the ground (x and z) from a place to a glove in play, or -1 with none in play. */
static f32 nearest_glove(const Vec3 *at) {
    s32 p;
    f32 best = -1.0f;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g;
        f32 d;
        if (!in_play(p))
            continue;
        g = G64PlayerGlove(p);
        d = g64h_dist2d(hv(&g->pos), hv((Vec3 *)at));
        if (best < 0.0f || d < best)
            best = d;
    }
    return best;
}

/* The hunter comes back on its target's path, at least delay frames behind the target. It never comes nearer to a
   glove in play than it was: it takes the newest place of the path that is as far from every glove as it is. With
   no such place it goes straight at its target through walls for GHOST frames, at its speed on the path, then falls
   to the ground. */
static void come_back(Hunter *h) {
    s32 p = h->target, at, oldest;
    f32 keep;
    Vec3 *ring;
    h->comebacks++;
    h->windowPos = h->pos;
    h->wanted = 0.0f;
    if (p < 0 || trail[p] == NULL || trailLen[p] == 0)
        return;
    ring = trail[p];
    keep = nearest_glove(&h->pos);
    oldest = g64h_oldest(TRAIL, trailLen[p]);
    for (at = trailLen[p] - 1 - kinds[h->kind].delay - 20; at >= oldest; at--)
        if (nearest_glove(&ring[at % TRAIL]) >= keep)
            break;
    if (at < oldest || at < 0) {
        h->ghost = GHOST;
        h->inAir = 0;
        h->onPath = 0;
        h->vel.x = h->vel.y = h->vel.z = 0.0f;
        return;
    }
    h->pos = ring[at % TRAIL];
    h->groundY = h->pos.y;
    h->cursor = at;
    h->pathGen = trailGen[p];
    h->onPath = 1;
    h->inAir = 0;
    h->mode = MODE_TRAIL;
    h->vel.x = h->vel.y = h->vel.z = 0.0f;
    h->windowPos = h->pos;
}

/* A jump or a fall: gravity, a little steering toward the goal, and a landing on the ground. */
static void air_step(Hunter *h, const Vec3 *goal) {
    f32 gy, prevY = h->pos.y;
    if (goal != NULL) {
        G64HVec v;
        v.x = h->vel.x;
        v.y = 0.0f;
        v.z = h->vel.z;
        /* The aim of the horizontal speed turns a little toward the goal. */
        {
            G64HVec want;
            f32 sp = g64h_sqrt(v.x * v.x + v.z * v.z), dx = goal->x - h->pos.x, dz = goal->z - h->pos.z;
            f32 d = g64h_sqrt(dx * dx + dz * dz);
            if (d > 1.0f && sp > 0.1f) {
                want.x = dx / d * sp;
                want.y = 0.0f;
                want.z = dz / d * sp;
                g64h_toward(&v, &want, sp * 0.1f, 1);
                h->vel.x = v.x;
                h->vel.z = v.z;
            }
        }
    }
    h->pos.x += h->vel.x;
    h->pos.y += h->vel.y;
    h->pos.z += h->vel.z;
    h->vel.y -= GRAVITY;
    face(h, h->vel.x, h->vel.z);
    if (h->vel.y <= 0.0f && ground_at(h->pos.x, prevY, h->pos.z, &gy) && gy >= h->pos.y && gy <= prevY + STEP_UP) {
        h->pos.y = gy;
        h->groundY = gy;
        h->inAir = 0;
        h->vel.x = h->vel.y = h->vel.z = 0.0f;
    } else if (h->pos.y < h->groundY - FALL) {
        come_back(h);
    }
}

/* One step over the ground toward goal at speed. 0 when a wall, a step too high or a gap stops it (a hunter that
   jumps jumps a gap). */
static s32 walk(Hunter *h, const Vec3 *goal, f32 speed, s32 jumps) {
    G64HVec next;
    f32 gy, dx, dz;
    if (h->inAir) {
        air_step(h, goal);
        return 1;
    }
    next = *hv(&h->pos);
    g64h_toward(&next, hv((Vec3 *)goal), speed, 1);
    dx = next.x - h->pos.x;
    dz = next.z - h->pos.z;
    if (dx * dx + dz * dz < 0.0001f)
        return 1;
    if (ground_at(next.x, h->pos.y, next.z, &gy)) {
        if (gy <= h->pos.y + STEP_UP && gy >= h->pos.y - STEP_DOWN) {
            h->pos.x = next.x;
            h->pos.z = next.z;
            h->pos.y = gy;
            h->groundY = gy;
            face(h, dx, dz);
            return 1;
        }
        if (gy > h->pos.y + STEP_UP)
            return 0;
    }
    /* A drop. */
    if (jumps) {
        f32 d = g64h_sqrt(dx * dx + dz * dz);
        h->vel.x = dx / d * speed;
        h->vel.z = dz / d * speed;
        h->vel.y = JUMP;
        h->inAir = 1;
        air_step(h, goal);
        return 1;
    }
    if (ground_at(next.x, h->pos.y, next.z, &gy) && h->pos.y - gy <= DROP) {
        h->vel.x = dx * 0.5f;
        h->vel.z = dz * 0.5f;
        h->vel.y = 0.0f;
        h->inAir = 1;
        air_step(h, goal);
        return 1;
    }
    return 0;
}

/* Along the target's path, delay frames behind it at least. */
static void follow_path(Hunter *h, f32 speed) {
    s32 p = h->target;
    Vec3 *ring;
    s32 limit;
    if (p < 0 || trail[p] == NULL || trailLen[p] == 0)
        return;
    ring = trail[p];
    if (h->inAir) {
        air_step(h, &ring[(trailLen[p] - 1) % TRAIL]);
        h->wanted += speed;
        return;
    }
    if (h->pathGen != trailGen[p])
        h->onPath = 0;
    if (!h->onPath) {
        /* To the nearest place of the path, over the ground; on it once there. */
        s32 c = g64h_nearest((G64HVec *)ring, TRAIL, trailLen[p], 0, hv(&h->pos), 1000000.0f);
        if (c >= 0 && g64h_dist(hv(&ring[c % TRAIL]), hv(&h->pos)) <= ACQUIRE) {
            h->onPath = 1;
            h->cursor = c;
            h->pathGen = trailGen[p];
        } else if (c >= 0) {
            h->wanted += speed;
            if (!walk(h, &ring[c % TRAIL], speed, kinds[h->kind].jumps))
                h->moving = 0;
            return;
        } else {
            return;
        }
    }
    limit = trailLen[p] - 1 - kinds[h->kind].delay;
    if (h->cursor >= limit && g64h_dist(hv(&ring[h->cursor % TRAIL]), hv(&h->pos)) < 0.5f)
        return;
    {
        Vec3 before = h->pos;
        g64h_follow(hv(&h->pos), (G64HVec *)ring, TRAIL, trailLen[p], &h->cursor, limit, speed);
        h->wanted += speed;
        h->groundY = h->pos.y;
        face(h, h->pos.x - before.x, h->pos.z - before.z);
    }
}

static void step_hunter(s32 k) {
    Hunter *h = &hunters[k];
    const HunterKind *kd = &kinds[h->kind];
    G64HVec places[G64_MAX_PLAYERS];
    u32 eligible = 0;
    s32 p, target;
    Vec3 before = h->pos;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g = G64PlayerGlove(p);
        places[p].x = places[p].y = places[p].z = 0.0f;
        if (g == NULL)
            continue;
        places[p] = *hv(&g->pos);
        if (in_play(p))
            eligible |= 1u << p;
    }
    h->frames++;
    /* A new choice every 10 frames, or when the target is no longer in play. */
    target = h->target;
    if (target < 0 || !((eligible >> target) & 1) || h->frames % 10 == 0)
        target = g64h_choose(hv(&h->pos), places, G64_MAX_PLAYERS, eligible, h->target);
    if (target != h->target) {
        h->target = (s8)target;
        h->onPath = 0;
        h->sees = 0;
    }
    h->moving = 0;
    if (h->wait > 0) {
        /* It waits where it came out, and looks at its target. */
        h->wait--;
        if (h->inAir)
            air_step(h, NULL);
        if (target >= 0)
            face(h, places[target].x - h->pos.x, places[target].z - h->pos.z);
        h->windowPos = h->pos;
        h->wanted = 0.0f;
        return;
    }
    if (target < 0) {
        if (h->inAir)
            air_step(h, NULL);
        return;
    }
    if (h->ghost > 0) {
        G64HVec goal = places[target];
        g64h_toward(hv(&h->pos), &goal, kd->flies ? kd->directSpeed : kd->trailSpeed, 0);
        face(h, h->pos.x - before.x, h->pos.z - before.z);
        h->moving = 1;
        if (--h->ghost == 0) {
            /* It falls to the ground under it. Over no ground, or ground too far down, it goes on through walls. */
            f32 gy;
            if (ground_at(h->pos.x, h->pos.y, h->pos.z, &gy) && h->pos.y - gy <= DROP) {
                h->inAir = 1;
                h->groundY = gy;
            } else {
                h->ghost = GHOST;
            }
        }
        h->windowPos = h->pos;
        h->wanted = 0.0f;
        return;
    }
    if (kd->flies) {
        G64HVec goal = places[target];
        g64h_toward(hv(&h->pos), &goal, kd->directSpeed, 0);
        face(h, h->pos.x - before.x, h->pos.z - before.z);
    } else {
        if (kd->sees && (h->frames + k) % SIGHT_EVERY == 0)
            h->sees = g64h_dist(hv(&h->pos), &places[target]) < SIGHT && line_of_sight(&h->pos, (Vec3 *)&places[target]);
        if (h->blocked > 0)
            h->blocked--;
        if (kd->sees && h->sees && !h->blocked && (h->mode == MODE_DIRECT || !h->inAir)) {
            Vec3 goal = *(Vec3 *)&places[target];
            if (kd->leads && trail[target] != NULL && trailLen[target] > 4) {
                Vec3 *ring = trail[target];
                const Vec3 *a = &ring[(trailLen[target] - 5) % TRAIL], *b = &ring[(trailLen[target] - 1) % TRAIL];
                G64HVec vel, aim;
                vel.x = (b->x - a->x) * 0.25f;
                vel.y = 0.0f;
                vel.z = (b->z - a->z) * 0.25f;
                aim = g64h_lead(hv(&h->pos), &places[target], &vel, kd->directSpeed, 30);
                goal = *(Vec3 *)&aim;
            }
            h->wanted += kd->directSpeed;
            if (walk(h, &goal, kd->directSpeed, kd->jumps)) {
                h->mode = MODE_DIRECT;
            } else {
                /* Blocked: back to the path for a while. */
                h->blocked = 20;
                h->mode = MODE_TRAIL;
                h->onPath = 0;
            }
        } else {
            if (h->mode == MODE_DIRECT) {
                h->mode = MODE_TRAIL;
                h->onPath = 0;
            }
            follow_path(h, kd->trailSpeed);
        }
    }
    h->moving = g64h_dist(hv(&before), hv(&h->pos)) > 0.5f;
    /* The stuck test. A flying hunter never sticks. */
    if (h->frames % STUCK_EVERY == 0) {
        if (!kd->flies && h->wanted > 100.0f && g64h_dist(hv(&h->windowPos), hv(&h->pos)) < h->wanted * 0.25f)
            come_back(h);
        h->windowPos = h->pos;
        h->wanted = 0.0f;
    }
}

void G64HunterFrame(void) {
    s32 k;
    if (gamePaused || !GameBeingPlayed() || !any_hunter())
        return;
    record_trails();
    /* The eyes' square is made in the step: a draw never changes the heap. */
    if (eyeVtx == NULL)
        make_eyes();
    for (k = 0; k < G64_HUNTERS; k++)
        if (hunters[k].kind)
            step_hunter(k);
}

/* ---- The hunters' actors */

#define ACTOR_LINKS 0x18
#define ACTOR_CLEAR (8 | 0x400 | 0x800)

/* A glove to copy the look from: the first player's that has one. */
static Actor *model_glove(void) {
    s32 p;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g = G64PlayerGlove(p);
        if (g != NULL)
            return g;
    }
    return NULL;
}

static Actor *new_actor(const Actor *from) {
    Actor *a = (Actor *)JallocAlloc(sizeof(Actor), 1, "G64Hunter");
    if (a == NULL)
        return NULL;
    memcpy((u8 *)a + ACTOR_LINKS, (const u8 *)from + ACTOR_LINKS, sizeof(Actor) - ACTOR_LINKS);
    a->flags = (a->flags | 4) & ~ACTOR_CLEAR;
    a->link = NULL;
    AddActor(a);
    /* At the back of the list, as a clone (g64mods.c): the outro takes the first actor. */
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

static void play_anim(AnimState *an, s32 which) {
    s32 i;
    if (which >= an->numAnims || an->current == which)
        return;
    an->current = (s16)which;
    an->time = an->anims[which].start;
    an->loop = 1;
    an->speed = 1.0f;
    an->finishedAnim = 0;
    an->queueLen = 0;
    for (i = 0; i < 5; i++)
        an->queue[i] = -1;
}

void G64HunterProxies(void) {
    s32 k;
    Actor *g = model_glove();
    if (fogOn && GameBeingPlayed()) {
        fog.on = 1;
        fog.min = (s16)fogNear;
        fog.max = (s16)fogFar;
        fog.r = (u8)(fogColor >> 16);
        fog.g = (u8)(fogColor >> 8);
        fog.b = (u8)fogColor;
    }
    for (k = 0; k < G64_HUNTERS; k++) {
        Hunter *h = &hunters[k];
        Actor *a;
        AnimState *an;
        Vec3 rot;
        if (h->kind == 0 || g == NULL) {
            if (hunterActor[k] != NULL) {
                ZERO_VECTOR(&((Actor *)hunterActor[k])->scale);
                ((Actor *)hunterActor[k])->flags &= ~0x100;
            }
            continue;
        }
        if (hunterActor[k] == NULL) {
            hunterActor[k] = new_actor(g);
            if (hunterActor[k] == NULL)
                continue;
        }
        if (hunterAnim[k] == NULL && g->anim != NULL) {
            hunterAnim[k] = (AnimState *)JallocAlloc(sizeof(AnimState), 1, "G64HunterAnim");
            if (hunterAnim[k] != NULL) {
                an = hunterAnim[k];
                *an = *(AnimState *)g->anim;
                an->current = -1;
                play_anim(an, HANDANIM_IDLE1);
            }
        }
        a = hunterActor[k];
        memcpy((u8 *)a + ACTOR_LINKS, (const u8 *)g + ACTOR_LINKS, sizeof(Actor) - ACTOR_LINKS);
        a->flags = (g->flags | 4 | 0x100) & ~ACTOR_CLEAR;
        a->link = NULL;
        a->pos = h->pos;
        a->prevPos = h->pos;
        /* A hunter's place is on the ground. A glove's place is its middle, FOOT above its lowest point (hand.c). */
        a->pos.y += FOOT * HUNTER_SIZE;
        a->prevPos.y = a->pos.y;
        a->vel.x = a->vel.y = a->vel.z = 0.0f;
        rot.x = 0.0f;
        rot.y = h->yaw;
        rot.z = 0.0f;
        a->rot = rot;
        a->rotAim = rot;
        GetQuaternionFromXYZRot(&a->rotQuat, &rot);
        a->scale.x = a->scale.y = a->scale.z = GLOVE_SCALE * HUNTER_SIZE;
        a->alpha = 255;
        an = hunterAnim[k];
        if (an != NULL && g->anim != NULL) {
            an->anims = ((AnimState *)g->anim)->anims;
            an->numAnims = ((AnimState *)g->anim)->numAnims;
            play_anim(an, h->inAir ? HANDANIM_JUMP : h->moving ? HANDANIM_RUN : HANDANIM_IDLE1);
            a->anim = an;
        } else {
            a->anim = NULL;
        }
    }
}

u32 G64HunterTint(Actor *a) {
    s32 k, p, isBall;
    if (a == NULL)
        return 0;
    for (k = 0; k < G64_HUNTERS; k++)
        if (hunterActor[k] != NULL && a == hunterActor[k])
            return HUNTER_TINT;
    if (outBits == 0)
        return 0;
    p = G64ActorOwner(a, &isBall);
    if (p >= 0 && !isBall && G64PlayerOut(p))
        return OUT_TINT;
    return 0;
}

/* ---- The eyes */

/* Two small red squares that face the camera, at the hunter's eyes. They take no fog: they glow in the dark. The
   square's four vertices are on the level's heap, made in the game's step (G64HunterFree frees them); a draw only
   reads them. */
#define EYE_UP 15.0f
#define EYE_FORWARD 6.0f
#define EYE_SIDE 2.2f
#define EYE_SIZE 0.8f
/* Nearer to the camera than EYE_NEAR, an eye isn't drawn: the camera is in the hunter, as in first person at a catch.
   Nearer than EYE_FULL, an eye shrinks with the distance: it never looks larger than it does at EYE_FULL. */
#define EYE_NEAR 70.0f
#define EYE_FULL 300.0f

static void make_eyes(void) {
    static const s16 corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    Vtx *v = (Vtx *)JallocAlloc(sizeof(Vtx) * 4, 1, "G64HunterEyes");
    s32 i;
    if (v == NULL)
        return;
    for (i = 0; i < 4; i++) {
        v[i].v.ob[0] = (s16)(corner[i][0] * 100);
        v[i].v.ob[1] = (s16)(corner[i][1] * 100);
        v[i].v.ob[2] = 0;
        v[i].v.flag = 0;
        v[i].v.tc[0] = v[i].v.tc[1] = 0;
        v[i].v.cn[0] = 255;
        v[i].v.cn[1] = 30;
        v[i].v.cn[2] = 20;
        v[i].v.cn[3] = 255;
    }
    eyeVtx = v;
}

void G64HunterDraw(void) {
    s32 k, side;
    Vtx *v;
    if (!any_hunter())
        return;
    if (eyeVtx == NULL)
        return;
    v = eyeVtx;
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN | G_FOG);
    gSPSetGeometryMode(glistp++, G_SHADE);
    gDPSetRenderMode(glistp++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
    gDPSetCombineLERP(glistp++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
    for (k = 0; k < G64_HUNTERS; k++) {
        Hunter *h = &hunters[k];
        f32 s = port_sinf(h->yaw), c = port_cosf(h->yaw), tx, tz, d;
        if (h->kind == 0 || hunterActor[k] == NULL)
            continue;
        for (side = -1; side <= 1; side += 2) {
            Matrix m;
            Mtx *mtx;
            f32 ex = h->pos.x + (s * EYE_FORWARD + c * EYE_SIDE * side) * HUNTER_SIZE;
            f32 ey = h->pos.y + EYE_UP * HUNTER_SIZE;
            f32 ez = h->pos.z + (c * EYE_FORWARD - s * EYE_SIDE * side) * HUNTER_SIZE;
            f32 sc = EYE_SIZE * HUNTER_SIZE / 100.0f, ty;
            tx = camera.pos.x - ex;
            ty = camera.pos.y - ey;
            tz = camera.pos.z - ez;
            d = g64h_sqrt(tx * tx + ty * ty + tz * tz);
            if (d < EYE_NEAR)
                continue;
            if (d < EYE_FULL)
                sc *= d / EYE_FULL;
            d = g64h_sqrt(tx * tx + tz * tz);
            if (d < 0.01f)
                continue;
            tx /= d;
            tz /= d;
            /* Rows: the square's x along the camera's right, its y up, its z toward the camera; then its place. */
            m.m[0][0] = tz * sc;
            m.m[0][1] = 0.0f;
            m.m[0][2] = -tx * sc;
            m.m[0][3] = 0.0f;
            m.m[1][0] = 0.0f;
            m.m[1][1] = sc;
            m.m[1][2] = 0.0f;
            m.m[1][3] = 0.0f;
            m.m[2][0] = tx * sc;
            m.m[2][1] = 0.0f;
            m.m[2][2] = tz * sc;
            m.m[2][3] = 0.0f;
            m.m[3][0] = ex + tx * 2.0f;
            m.m[3][1] = ey;
            m.m[3][2] = ez + tz * 2.0f;
            m.m[3][3] = 1.0f;
            mtx = NextObjectMtx();
            guMtxF2L(m.m, mtx);
            gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
            gSPVertex(glistp++, v, 4, 0);
            gSP2Triangles(glistp++, 0, 1, 2, 0, 0, 2, 3, 0);
            gSP2Triangles(glistp++, 0, 2, 1, 0, 0, 3, 2, 0);
            gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
        }
    }
    gDPPipeSync(glistp++);
}

/* ---- The level's end, and the hash */

/* The level's heap is freed: the actors leave the actor list, and nothing here points into the heap any more. The
   hunters and the out players stay as the script set them. */
void G64HunterFree(void) {
    s32 k;
    for (k = 0; k < G64_HUNTERS; k++) {
        if (hunterActor[k] != NULL) {
            SubActor(hunterActor[k]);
            JallocFree(&hunterActor[k]);
        }
        if (hunterAnim[k] != NULL)
            JallocFree(&hunterAnim[k]);
        hunters[k].onPath = 0;
    }
    for (k = 0; k < G64_MAX_PLAYERS; k++) {
        if (trail[k] != NULL)
            JallocFree(&trail[k]);
        trailLen[k] = 0;
    }
    if (eyeVtx != NULL)
        JallocFree(&eyeVtx);
}

u32 G64HunterHash(void) {
    u32 h = 2166136261u, w;
    s32 k, used = any_hunter() || outBits != 0 || fogOn;
    /* Once a hunter was set, the paths count too, also after the hunter went away. */
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        used |= trailGen[k] != 0;
    if (!used)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
#define MIXF(f) (memcpy(&w, &(f), sizeof w), MIX(w))
    for (k = 0; k < G64_HUNTERS; k++) {
        Hunter *hu = &hunters[k];
        MIX(hu->kind);
        if (!hu->kind)
            continue;
        MIX(hu->target);
        MIX(hu->mode);
        MIX(hu->onPath);
        MIX(hu->inAir);
        MIX(hu->sees);
        MIX(hu->moving);
        MIX(hu->blocked);
        MIX(hu->cursor);
        MIX(hu->pathGen);
        MIX(hu->frames);
        MIX(hu->comebacks);
        MIX(hu->wait);
        MIX(hu->ghost);
        MIXF(hu->pos.x);
        MIXF(hu->pos.y);
        MIXF(hu->pos.z);
        MIXF(hu->vel.x);
        MIXF(hu->vel.y);
        MIXF(hu->vel.z);
        MIXF(hu->yaw);
        MIXF(hu->groundY);
        MIXF(hu->wanted);
    }
    MIX(outBits);
    MIX(fogOn);
    MIX(fogNear);
    MIX(fogFar);
    MIX(fogColor);
    for (k = 0; k < G64_MAX_PLAYERS; k++) {
        MIX(trailLen[k]);
        MIX(trailGen[k]);
    }
#undef MIXF
#undef MIX
    return h ? h : 1;
}

PORT_C_END
