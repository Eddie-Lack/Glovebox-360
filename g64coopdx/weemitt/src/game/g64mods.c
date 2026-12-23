/* g64coopdx: what a level pack's script may change in the game for a game mode (g64mods.h): a surface drawn over the
   whole level, the level's exits held shut, clones of players' gloves that follow their paths, the garibs' color,
   the first-person view, and each player's boosts.
   The scripts that use them are the packs in packs/ of the repository around this copy of weemitt.

   Everything here is part of the game's state. The variables below are saved with the game's other variables, and
   G64ModsHash puts them in the hash that machines compare. The clones' paths, their actors and the surface's
   vertices are on the game's heap, in its memory: a savestate and the state hash hold them already. */
PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "game.h"
#include "jalloc.h"
#include "hand.h"
#include "maths.h"
#include "display.h"
#include "collect.h"
#include "overlay.h"
#include "actor.h"
#include "g64players.h"
#include "g64forge.h"
#include "g64mods.h"
#include "g64hunter.h"
#include "g64hoops.h"
#include "g64pod.h"
#include "ball.h"
#include "g64ap.h"
#include "g64cheats.h"
#include "g64chaos.h"
#include "g64custom.h"

extern s32 frameCount;
extern u8 gamePaused;
extern Actor camera;
void AddActor(Actor *actor);
void SubActor(Actor *actor);
Actor *G64PlayerGlove(s32 who);

/* ---- The surface */

static s32 surfaceKind;
static f32 surfaceY;
/* The surface's grid of vertices on the level's heap, made when a script first sets a surface in a level. That is
   part of the game's step on every machine; a draw never changes the heap. They never change after that: the
   matrix moves the grid with the camera, and the primitive color makes it shimmer. */
#define SURFACE_SIDE 9
#define SURFACE_STEP 2500
static PTR32(Vtx) surfaceVtx;

static void make_surface(void);

void G64SetSurface(s32 kind, f32 y) {
    if (kind < G64_SURFACE_NONE || kind > G64_SURFACE_LAVA)
        return;
    surfaceKind = kind;
    surfaceY = y;
    if (kind != G64_SURFACE_NONE && surfaceVtx == NULL)
        make_surface();
}

static void make_surface(void) {
    Vtx *v = (Vtx *)JallocAlloc(sizeof(Vtx) * SURFACE_SIDE * SURFACE_SIDE, 1, "G64Surface");
    s32 i, j;
    if (v == NULL)
        return;
    for (i = 0; i < SURFACE_SIDE; i++) {
        for (j = 0; j < SURFACE_SIDE; j++) {
            Vtx *p = &v[i * SURFACE_SIDE + j];
            /* A fixed pattern of lighter and darker vertices, so the plane doesn't look flat. */
            u8 c = (u8)(185 + ((i * 7 + j * 13) % 5) * 17);
            p->v.ob[0] = (s16)((j - SURFACE_SIDE / 2) * SURFACE_STEP);
            p->v.ob[1] = 0;
            p->v.ob[2] = (s16)((i - SURFACE_SIDE / 2) * SURFACE_STEP);
            p->v.flag = 0;
            p->v.tc[0] = 0;
            p->v.tc[1] = 0;
            p->v.cn[0] = c;
            p->v.cn[1] = c;
            p->v.cn[2] = c;
            p->v.cn[3] = 0xFF;
        }
    }
    surfaceVtx = v;
}

/* Drawn with the world's translucent things, after the shadows and the footprints. The grid's middle follows the
   camera in steps of the grid's own size: the pattern stays where it is in the level. */
void G64ModsDrawSurface(void) {
    Matrix m;
    Vtx *v;
    s32 i, j, pulse;
    f32 x, z;
    /* The hunters' eyes (g64hunter.c). */
    G64HunterDraw();
    /* The basketball court and what lies on it (g64hoops.c). */
    G64HoopsDraw();
    /* Glod's pods (g64pod.c). */
    G64PodDraw();
    if (surfaceKind == G64_SURFACE_NONE)
        return;
    v = surfaceVtx;
    if (v == NULL)
        return;
    pulse = frameCount % 40;
    pulse = pulse < 20 ? pulse : 40 - pulse;
    x = (f32)(s32)(camera.pos.x / SURFACE_STEP) * SURFACE_STEP;
    z = (f32)(s32)(camera.pos.z / SURFACE_STEP) * SURFACE_STEP;
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN);
    gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH);
    if (fog.on) {
        gDPSetRenderMode(glistp++, G_RM_FOG_SHADE_A, G_RM_ZB_CLD_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0,
                          COMBINED);
    } else {
        gDPSetRenderMode(glistp++, G_RM_ZB_CLD_SURF, G_RM_ZB_CLD_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0,
                          PRIMITIVE);
    }
    if (surfaceKind == G64_SURFACE_LAVA) {
        gDPSetPrimColor(glistp++, 0, 0, 235 + pulse, 70 + pulse * 3, 10, 235);
    } else {
        gDPSetPrimColor(glistp++, 0, 0, 40 + pulse, 100 + pulse * 2, 200 + pulse * 2, 165);
    }
    guTranslateF(m.m, x, surfaceY, z);
    {
        Mtx *mtx = NextObjectMtx();
        guMtxF2L(m.m, mtx);
        gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    }
    /* A strip of two rows at a time. Each square is drawn from both sides. */
    for (i = 0; i + 1 < SURFACE_SIDE; i++) {
        gSPVertex(glistp++, &v[i * SURFACE_SIDE], SURFACE_SIDE * 2, 0);
        for (j = 0; j + 1 < SURFACE_SIDE; j++) {
            s32 a = j, b = j + 1, c = SURFACE_SIDE + j, d = SURFACE_SIDE + j + 1;
            gSP2Triangles(glistp++, a, c, b, 0, b, c, d, 0);
            gSP2Triangles(glistp++, a, b, c, 0, b, d, c, 0);
        }
    }
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
    gDPPipeSync(glistp++);
}

/* For tests: the surface's kind, and its height in y. */
s32 G64TestSurface(f32 *y) {
    *y = surfaceY;
    return surfaceKind;
}

/* ---- The exits */

static s32 exitLocked;

void G64SetExitLock(s32 on) {
    exitLocked = on != 0;
}

s32 G64ModsExitLocked(void) {
    return exitLocked;
}

/* ---- The first-person view */

/* G64_FIRST_PERSON_OFF, _ALWAYS or _STEADY. The client reads it and draws each player's own view from the glove
   (src/client/firstperson.h). The game itself does nothing else with it. */
static s32 firstPerson;

void G64SetFirstPerson(s32 mode) {
    if (mode < G64_FIRST_PERSON_OFF || mode > G64_FIRST_PERSON_STEADY)
        return;
    firstPerson = mode;
}

s32 G64FirstPerson(void) {
    /* The script's mode, or else the custom option FIRST PERSON (g64custom.c). */
    return firstPerson ? firstPerson : G64CustomFirstPerson();
}

/* ---- The direction of each player's view */

/* Set once a script has called game.look. The machines then send their views' directions, and the hash holds them. */
static s32 lookWanted;
static u16 lookYaw[G64_MAX_PLAYERS];
static u16 lookPitch[G64_MAX_PLAYERS];

void G64SetLooks(const u16 *yaw, const u16 *pitch, s32 players) {
    s32 p;
    if (!lookWanted)
        return;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        lookYaw[p] = p < players ? yaw[p] : 0;
        lookPitch[p] = p < players ? pitch[p] : 0;
    }
}

s32 G64Look(s32 player, f32 *yaw, f32 *pitch) {
    lookWanted = 1;
    if (player < 0 || player >= G64_MAX_PLAYERS || lookPitch[player] == 0)
        return 0;
    /* One multiplication of a whole number each: the same on every machine. */
    *yaw = (f32)(s16)lookYaw[player] * (3.14159265358979f / 32768.0f);
    *pitch = (f32)((s32)lookPitch[player] - 32768) * (1.57079632679490f / 32767.0f);
    return 1;
}

s32 G64LookWanted(void) {
    return lookWanted;
}

/* ---- Clones */

/* One frame of a player's path: what a clone needs to look as the glove did. */
typedef struct ClonePose {
    Vec3 pos;
    Vec3 rot;
    Quat rotQuat;
    Vec3 scale;
    f32 animTime;
    s16 anim;
    s16 alpha;
    s32 flags;
} ClonePose;

/* Each clone's player plus 1 (0: no clone), delay, and the length of its player's path when the clone was set: a
   clone follows the path from there on. The players whose path is kept, a bit each, and each path's length so far.
   A path is a ring of G64_CLONE_PATH frames. */
static s8 clonePlayer[G64_CLONES];
static s16 cloneDelay[G64_CLONES];
static s32 cloneFrom[G64_CLONES];
static u32 recording;
static s32 pathLen[G64_MAX_PLAYERS];
static PTR32(ClonePose) path[G64_MAX_PLAYERS];
static PTR32(Actor) cloneActor[G64_CLONES];
static PTR32(AnimState) cloneAnim[G64_CLONES];

void G64SetClone(s32 k, s32 player, s32 delay) {
    if (k < 0 || k >= G64_CLONES || player < 0 || player >= G64_MAX_PLAYERS || delay < 1 || delay >= G64_CLONE_PATH)
        return;
    clonePlayer[k] = (s8)(player + 1);
    cloneDelay[k] = (s16)delay;
    cloneFrom[k] = (recording & (1u << player)) ? pathLen[player] : 0;
    recording |= 1u << player;
}

void G64RemoveClone(s32 k) {
    if (k < 0 || k >= G64_CLONES)
        return;
    clonePlayer[k] = 0;
    cloneDelay[k] = 0;
    cloneFrom[k] = 0;
}

/* The pose clone k shows now, or NULL. */
static ClonePose *clone_pose(s32 k) {
    s32 p, d, at;
    ClonePose *ring;
    if (k < 0 || k >= G64_CLONES || clonePlayer[k] == 0)
        return NULL;
    p = clonePlayer[k] - 1;
    d = cloneDelay[k];
    ring = path[p];
    if (ring == NULL || pathLen[p] - cloneFrom[k] <= d || G64PlayerGlove(p) == NULL)
        return NULL;
    at = (pathLen[p] - 1 - d) % G64_CLONE_PATH;
    return &ring[at];
}

s32 G64ClonePosition(s32 k, f32 *x, f32 *y, f32 *z) {
    ClonePose *pose = clone_pose(k);
    if (pose == NULL)
        return 0;
    *x = pose->pos.x;
    *y = pose->pos.y;
    *z = pose->pos.z;
    return 1;
}

/* A player's path starts again: their clones follow it from its new start. */
static void forget_path(s32 p) {
    s32 k;
    pathLen[p] = 0;
    for (k = 0; k < G64_CLONES; k++)
        if (clonePlayer[k] == p + 1)
            cloneFrom[k] = 0;
}

/* ---- The ball's forms */

extern s32 cheatActivated;
#define POWERBALL_CHEAT 4

static s32 ballForms = G64_BALL_FORMS_ALL;
/* 1 while game.power_ball keeps the cheat POWERBALL on. */
static s32 powerBall;

void G64SetBallForms(s32 mask) {
    ballForms = mask & G64_BALL_FORMS_ALL;
}

s32 G64BallForms(void) {
    return ballForms;
}

/* The rule now: the script's forms and the custom options' together (g64custom.c), and the Power Ball when either
   keeps it on. */
static s32 forms_now(void) {
    return ballForms & G64CustomBallForms();
}

static s32 power_now(void) {
    return powerBall || G64CustomPowerBall();
}

void G64SetPowerBall(s32 on) {
    on = on != 0;
    if (on == powerBall)
        return;
    /* The game may refuse the cheat now (CheatAllowed): G64ModsFrame asks again on the next frames. */
    powerBall = on;
    if (!on && (cheatActivated & (1 << POWERBALL_CHEAT)))
        G64CheatQuiet(POWERBALL_CHEAT, 0);
}

/* A custom option's change may have taken the power ball away (g64custom.c): the cheat goes off when neither the
   script nor the options keep it. */
void G64ModsPowerCheck(void) {
    if (!power_now() && (cheatActivated & (1 << POWERBALL_CHEAT)))
        G64CheatQuiet(POWERBALL_CHEAT, 0);
}

/* R's order of the forms: Rubber, Bowling, Bearing, Crystal, then Power. */
static const s8 formOrder[5] = {BALL_MODE_NORMAL, BALL_MODE_BOWLING, BALL_MODE_BEARING, BALL_MODE_CRYSTAL,
                                BALL_MODE_POWER};

/* 1 when the rule lets the ball be in form f now. The Power Ball follows the cheat; with no form allowed at all,
   the rubber ball is. */
static s32 allowed(s32 f) {
    s32 power = (cheatActivated & (1 << POWERBALL_CHEAT)) != 0;
    if (f == BALL_MODE_POWER)
        return power;
    if ((forms_now() & G64_BALL_FORMS_ALL) == 0 && !power)
        return f == BALL_MODE_NORMAL;
    return f >= 0 && f < 7 && ((forms_now() >> f) & 1);
}

static s32 pickup_of(s32 f) {
    return f == BALL_MODE_NORMAL ? -1 : f + 6;
}

/* The form R's change gives after form f: the next one in R's order that is allowed, or f itself. */
static s32 next_form(s32 f) {
    s32 i, at = -1;
    for (i = 0; i < 5; i++)
        if (formOrder[i] == f)
            at = i;
    for (i = 1; i <= 5; i++) {
        s32 g = formOrder[(at + i + 5) % 5];
        if (g != f && allowed(g))
            return g;
    }
    return f;
}

s32 G64ModsNextBall(s32 game) {
    /* The Archipelago mode's own rule comes first. */
    if (forms_now() == G64_BALL_FORMS_ALL || G64ApOn())
        return game;
    return pickup_of(next_form(ballControl.type));
}

s32 G64ModsBallCanChange(void) {
    if (forms_now() == G64_BALL_FORMS_ALL || G64ApOn())
        return 1;
    return next_form(ballControl.type) != ballControl.type;
}

/* The ball in the globals: a form the rule leaves out becomes the first one it allows, the Power Ball first. The
   beach ball and the snowball are the game's own: they stay. A ball that is changing, lost, or held by a spell or
   a cheat that stops R's change waits. */
static void force_form(void) {
    s32 f = ballControl.type, i, want = -1;
    if (f == BALL_MODE_BEACH || f == BALL_MODE_SNOW || allowed(f) || ballControl.transformState ||
        ballControl.cancerTimer || ballControl.snow > 0.0f || ballControl.loseTimer || ballControl.state == BALL_BURST ||
        handControl.deathTimer || (cheatActivated & 0x80))
        return;
    if (allowed(BALL_MODE_POWER))
        want = BALL_MODE_POWER;
    for (i = 0; i < 4 && want < 0; i++)
        if (allowed(formOrder[i]))
            want = formOrder[i];
    if (want >= 0 && want != f)
        ActivateCollectable(pickup_of(want), -1);
}

/* Once a frame: the cheat that game.power_ball keeps on, and the forms of every player's ball. */
static void ball_rule(void) {
    s32 i;
    if (power_now() && !(cheatActivated & (1 << POWERBALL_CHEAT)))
        G64CheatQuiet(POWERBALL_CHEAT, 1);
    /* The forms wait for the level's opening and the other players' gloves (G64PlayersReady): those balls are made
       then, as copies of the first player's. They are left alone in the levels where the ball is not played: the
       hub's scenes, the Carnival bonus (a cannon) and the Space boss's last part (a turret), as in ballworld.c's
       InPlay. */
    if (forms_now() == G64_BALL_FORMS_ALL || !G64PlayersReady() || gameInfo.level >= PRESENT ||
        gameInfo.level == CARNIVALBONUS || gameInfo.level == SPACEBOSS3)
        return;
    for (i = 0; i < g64Players && i < G64_MAX_PLAYERS; i++) {
        if (i == 0) {
            force_form();
        } else if (G64HazardBegin(i)) {
            force_form();
            G64HazardEnd(i);
        }
    }
}

/* Once a frame, before the script runs: the gloves of the players whose path is kept go into their paths. A player
   who has no glove here starts a new path when they come back. Nothing is kept while the game is paused. */
void G64ModsFrame(void) {
    s32 p;
    /* The hunters step first (g64hunter.c). */
    G64HunterFrame();
    if ((power_now() || forms_now() != G64_BALL_FORMS_ALL) && !gamePaused && GameBeingPlayed())
        ball_rule();
    if (recording == 0 || gamePaused || !GameBeingPlayed())
        return;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        Actor *g;
        ClonePose *pose;
        if (!(recording & (1u << p)))
            continue;
        g = G64PlayerGlove(p);
        if (g == NULL) {
            forget_path(p);
            continue;
        }
        if (path[p] == NULL) {
            path[p] = (ClonePose *)JallocAlloc(sizeof(ClonePose) * G64_CLONE_PATH, 1, "G64ClonePath");
            if (path[p] == NULL)
                continue;
            forget_path(p);
        }
        pose = &((ClonePose *)path[p])[pathLen[p] % G64_CLONE_PATH];
        pose->pos = g->pos;
        pose->rot = g->rot;
        pose->rotQuat = g->rotQuat;
        pose->scale = g->scale;
        pose->alpha = g->alpha;
        pose->flags = g->flags;
        if (g->anim != NULL) {
            pose->anim = g->anim->current;
            pose->animTime = g->anim->time;
        } else {
            pose->anim = -1;
            pose->animTime = 0.0f;
        }
        /* A path runs for at most 2^31 frames, more than three years of play. */
        if (pathLen[p] < 0x7FFFFFFF)
            pathLen[p]++;
    }
}

/* The actor's links (next, prev, the collision and drawing lists) stay the clone's own, as a player's proxy's do
   (g64players.c). Flags a clone must not have: collisions (8) and the wind (0x400, 0x800). 4 keeps it off the
   collision list. */
#define CLONE_LINKS 0x18
#define CLONE_CLEAR (8 | 0x400 | 0x800)

static void hide_clone(Actor *a) {
    ZERO_VECTOR(&a->scale);
    a->flags &= ~0x100;
}

static Actor *new_clone(const Actor *from) {
    Actor *a = (Actor *)JallocAlloc(sizeof(Actor), 1, "G64Clone");
    if (a == NULL)
        return NULL;
    memcpy((u8 *)a + CLONE_LINKS, (const u8 *)from + CLONE_LINKS, sizeof(Actor) - CLONE_LINKS);
    a->flags = (a->flags | 4) & ~CLONE_CLEAR;
    a->link = NULL;
    AddActor(a);
    /* At the back of the list, as a proxy (new_proxy in g64players.c): the outro takes the first actor. */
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

/* After the players' proxies (main.c, GraphicsStep): each clone's actor is its player's glove as it is now, moved
   and turned and animated as it was then. A clone that isn't shown is hidden. */
void G64ModsProxies(void) {
    s32 k;
    /* The hunters' actors (g64hunter.c). */
    G64HunterProxies();
    /* The basketball bots and match ball (g64hoops.c). */
    G64HoopsProxies();
    /* The pod racers' pilots (g64pod.c). */
    G64PodProxies();
    for (k = 0; k < G64_CLONES; k++) {
        ClonePose *pose = clone_pose(k);
        Actor *g, *a;
        AnimState *an;
        if (pose == NULL) {
            if (cloneActor[k] != NULL)
                hide_clone(cloneActor[k]);
            continue;
        }
        g = G64PlayerGlove(clonePlayer[k] - 1);
        if (cloneActor[k] == NULL) {
            cloneActor[k] = new_clone(g);
            if (cloneActor[k] == NULL)
                continue;
        }
        if (cloneAnim[k] == NULL && g->anim != NULL)
            cloneAnim[k] = (AnimState *)JallocAlloc(sizeof(AnimState), 1, "G64CloneAnim");
        a = cloneActor[k];
        memcpy((u8 *)a + CLONE_LINKS, (const u8 *)g + CLONE_LINKS, sizeof(Actor) - CLONE_LINKS);
        a->flags = (pose->flags | 4) & ~CLONE_CLEAR;
        a->link = NULL;
        a->pos = pose->pos;
        a->prevPos = pose->pos;
        a->vel.x = a->vel.y = a->vel.z = 0.0f;
        a->rot = pose->rot;
        a->rotAim = pose->rot;
        a->rotQuat = pose->rotQuat;
        a->scale = pose->scale;
        a->alpha = pose->alpha;
        an = cloneAnim[k];
        if (g->anim != NULL && an != NULL) {
            *an = *(AnimState *)g->anim;
            if (pose->anim >= 0 && pose->anim < an->numAnims) {
                an->current = pose->anim;
                an->time = pose->animTime;
            }
            an->queueLen = 0;
            a->anim = an;
        } else {
            a->anim = NULL;
        }
    }
}

u32 G64ModsTint(Actor *a) {
    s32 k;
    u32 c;
    if (a == NULL)
        return 0;
    /* The basketball teams' colors (g64hoops.c). */
    c = G64HoopsTint(a);
    if (c)
        return c;
    /* A hunter, and the gloves of the players who are out (g64hunter.c). */
    c = G64HunterTint(a);
    if (c)
        return c;
    for (k = 0; k < G64_CLONES; k++)
        if (cloneActor[k] != NULL && a == cloneActor[k])
            return 0x3A1858;
    return 0;
}

/* ---- Garibs */

/* Garib number k of the level's ordinary garibs, in the order of G64GaribPlace (g64players.c), with the taken ones,
   and the group that holds it. A garib that the Forge deleted isn't counted. */
static Garib *garib_at(s32 k, GaribGroup **group) {
    GaribGroup *g;
    Garib *garib;
    s32 n = 0;
    for (g = garibGroupList.head.prev; g != &garibGroupList.head; g = g->prev) {
        for (garib = g->garibs.head.prev; garib != &g->garibs.head; garib = garib->prev) {
            if (garib->type != NORMAL_GARIB || G64ForgeGaribDeleted(garib))
                continue;
            if (n++ == k) {
                if (group)
                    *group = g;
                return garib;
            }
        }
    }
    return NULL;
}

s32 G64GaribTotal(void) {
    GaribGroup *g;
    Garib *garib;
    s32 n = 0;
    for (g = garibGroupList.head.prev; g != &garibGroupList.head; g = g->prev)
        for (garib = g->garibs.head.prev; garib != &g->garibs.head; garib = garib->prev)
            if (garib->type == NORMAL_GARIB && !G64ForgeGaribDeleted(garib))
                n++;
    return n;
}

s32 G64GaribState(s32 k, f32 *x, f32 *y, f32 *z) {
    Garib *garib;
    if (k < 0)
        return -1;
    garib = garib_at(k, NULL);
    if (garib == NULL)
        return -1;
    *x = garib->sprite.pos.x;
    *y = garib->sprite.pos.y;
    *z = garib->sprite.pos.z;
    /* A group that hangs in the air (suspended) can be taken too: only active matters. */
    return abs(garib->active) == 1;
}

/* For scripts: the level's enemies by their place in the level's table, 0 to numberOfEnemies - 1. The place stays
   the same while the level runs. */
s32 G64EnemyTotal(void) {
    return numberOfEnemies;
}

/* Enemy k's place and kind (the game's number for it, actor.type). Returns 1 while it is alive, 2 while it dies, 0
   when it is asleep or gone, and -1 when there is no enemy k. */
s32 G64EnemyState(s32 k, f32 *x, f32 *y, f32 *z, s32 *kind) {
    Enemy *e;
    if (k < 0 || k >= numberOfEnemies)
        return -1;
    e = &enemies[k];
    *x = e->actor.pos.x;
    *y = e->actor.pos.y;
    *z = e->actor.pos.z;
    *kind = e->actor.type;
    return e->actor.active >= 0 && e->actor.active <= 2 ? e->actor.active : 0;
}

/* The garibs' sprites that a script colored. The garib's picture is red and yellow, with no blue: a color multiplied
   into it alone can't make it purple. PrintSprite draws these with the color multiplied in and the color's blue
   added (G64ModsSpriteTint). Only the drawing reads the list. */
#define TINTED_MAX 256
static PTR32(GameSprite) tinted[TINTED_MAX];
static s32 tintedCount;

s32 G64TintGarib(s32 k, u32 rgb) {
    Garib *garib;
    s32 i;
    if (k < 0)
        return 0;
    garib = garib_at(k, NULL);
    if (garib == NULL)
        return 0;
    garib->sprite.r = (u8)(rgb >> 16);
    garib->sprite.g = (u8)(rgb >> 8);
    garib->sprite.b = (u8)rgb;
    for (i = 0; i < tintedCount && tinted[i] != &garib->sprite; i++)
        ;
    if ((rgb & 0xFFFFFF) == 0xFFFFFF) {
        if (i < tintedCount)
            tinted[i] = tinted[--tintedCount];
    } else if (i == tintedCount && tintedCount < TINTED_MAX) {
        tinted[tintedCount++] = &garib->sprite;
    }
    return 1;
}

s32 G64ModsSpriteTint(GameSprite *sprite, u8 *envBlue) {
    s32 i;
    for (i = 0; i < tintedCount; i++) {
        if (tinted[i] == sprite) {
            *envBlue = (u8)(sprite->b * 3 / 4);
            return 1;
        }
    }
    return 0;
}

/* ---- The level's memory */

/* ---- Boosts (g64mods.h) */

/* Each player's boosts, in percent above the game's own. */
static u8 boosts[G64_MAX_PLAYERS][3];
static s32 boostUsed;

void G64SetBoost(s32 player, s32 speed, s32 jump, s32 ball) {
    s32 v[3], k;
    if (player < 0 || player >= G64_MAX_PLAYERS)
        return;
    v[0] = speed;
    v[1] = jump;
    v[2] = ball;
    for (k = 0; k < 3; k++) {
        boosts[player][k] = (u8)(v[k] < 0 ? 0 : v[k] > G64_BOOST_MAX ? G64_BOOST_MAX : v[k]);
        if (boosts[player][k])
            boostUsed = 1;
    }
}

s32 G64Boost(s32 player, s32 kind) {
    return player >= 0 && player < G64_MAX_PLAYERS && kind >= 0 && kind < 3 ? boosts[player][kind] : 0;
}

s32 G64GlobalsPlayer(void);

/* A boost, or an extra game mode's change to every glove's moves (g64chaos.h): not 0 when the value changes. */
s32 G64BoostHere(s32 kind) {
    return G64Boost(G64GlobalsPlayer(), kind) || G64ChaosMovePercent(kind) != 100;
}

void G64BoostScale(s32 kind, f32 *v) {
    s32 b = G64Boost(G64GlobalsPlayer(), kind);
    s32 c = G64ChaosMovePercent(kind);
    /* Only with a boost: without one the value keeps its bits. */
    if (b)
        *v *= (f32)(100 + b) / 100.0f;
    if (c != 100)
        *v *= (f32)c / 100.0f;
}

/* What G64BoostInputBegin changed, and the values it put back. */
static s32 inputBoosted;
static f32 inputSaved[4];

/* A custom option's percent on a value (g64custom.c). At 100 the value keeps its bits. */
static void custom_scale(s32 pct, f32 *v) {
    if (pct != 100)
        *v *= (f32)pct / 100.0f;
}

void G64BoostInputBegin(void) {
    inputBoosted = G64BoostHere(G64_BOOST_SPEED) != 0 || G64CustomBallSpeed() != 100 || G64CustomAccel() != 100 ||
                   G64CustomBallAccel() != 100;
    if (!inputBoosted)
        return;
    /* The physics blocks can be shared with other actors (the ball's can be the game's own table): ProcessInput
       doesn't write these three, and G64BoostInputEnd puts them back. */
    inputSaved[0] = hand.phys->moveSpeed;
    inputSaved[1] = hand.phys->accel;
    inputSaved[2] = ball.phys->moveSpeed;
    inputSaved[3] = ball.phys->accel;
    G64BoostScale(G64_BOOST_SPEED, &hand.phys->moveSpeed);
    G64BoostScale(G64_BOOST_SPEED, &hand.phys->accel);
    G64BoostScale(G64_BOOST_SPEED, &ball.phys->moveSpeed);
    /* The custom options BALL SPEED, GLOVE ACCELERATION and BALL ACCELERATION. */
    custom_scale(G64CustomBallSpeed(), &ball.phys->moveSpeed);
    custom_scale(G64CustomAccel(), &hand.phys->accel);
    custom_scale(G64CustomBallAccel(), &ball.phys->accel);
}

void G64BoostInputEnd(void) {
    if (!inputBoosted)
        return;
    hand.phys->moveSpeed = inputSaved[0];
    hand.phys->accel = inputSaved[1];
    ball.phys->moveSpeed = inputSaved[2];
    ball.phys->accel = inputSaved[3];
    inputBoosted = 0;
}

/* The level's heap is freed (FreeLevel, through G64ExtraPlayersFree): the clones' actors leave the actor list, and
   nothing here points into the heap any more. What the script set (the surface, the lock, the clones) stays. */
void G64ModsFree(void) {
    s32 k;
    /* The hunters' actors and the players' paths (g64hunter.c). */
    G64HunterFree();
    /* The basketball mode's actors and vertices (g64hoops.c). */
    G64HoopsFree();
    /* Glod's shapes (g64pod.c). */
    G64PodFree();
    tintedCount = 0;
    for (k = 0; k < G64_CLONES; k++) {
        if (cloneActor[k] != NULL) {
            SubActor(cloneActor[k]);
            JallocFree(&cloneActor[k]);
        }
        if (cloneAnim[k] != NULL)
            JallocFree(&cloneAnim[k]);
    }
    for (k = 0; k < G64_MAX_PLAYERS; k++) {
        if (path[k] != NULL)
            JallocFree(&path[k]);
        forget_path(k);
    }
    if (surfaceVtx != NULL)
        JallocFree(&surfaceVtx);
}

u32 G64ModsHash(void) {
    u32 h = 2166136261u;
    s32 k;
    u32 y;
    /* The hunters' part (g64hunter.c): 0 while no script used them. */
    u32 hunter = G64HunterHash();
    /* The basketball mode's part (g64hoops.c): 0 while no script used it. */
    u32 hoops = G64HoopsHash();
    /* Glod's part (g64pod.c): 0 while no script used it. */
    u32 pod = G64PodHash();
    s32 used = surfaceKind != 0 || exitLocked || recording != 0 || firstPerson != 0 || hunter != 0 || hoops != 0 ||
               pod != 0 ||
               ballForms != G64_BALL_FORMS_ALL || powerBall || boostUsed || lookWanted;
    if (!used)
        return 0;
    memcpy(&y, &surfaceY, sizeof y);
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(surfaceKind);
    MIX(y);
    MIX(exitLocked);
    MIX(recording);
    for (k = 0; k < G64_CLONES; k++) {
        MIX(clonePlayer[k]);
        MIX(cloneDelay[k]);
        MIX(cloneFrom[k]);
    }
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        MIX(pathLen[k]);
    /* Mixed in only when set: a hash from before the first-person view stays the same without it. */
    if (firstPerson)
        MIX(0x46500000u | (u32)firstPerson);
    if (hunter)
        MIX(hunter);
    if (hoops)
        MIX(hoops);
    if (pod)
        MIX(pod);
    /* The ball's forms, only when set, as the first-person view. */
    if (ballForms != G64_BALL_FORMS_ALL || powerBall)
        MIX(0x42460000u | (u32)ballForms | ((u32)powerBall << 8));
    /* The boosts, once a script has set one. */
    if (boostUsed)
        for (k = 0; k < G64_MAX_PLAYERS; k++)
            MIX(0x42000000u | ((u32)k << 24) | (u32)boosts[k][0] | ((u32)boosts[k][1] << 8) | ((u32)boosts[k][2] << 16));
    /* The views' directions, once a script has asked for them. */
    if (lookWanted)
        for (k = 0; k < G64_MAX_PLAYERS; k++)
            MIX(0x4C000000u ^ ((u32)k << 28) ^ ((u32)lookYaw[k] << 8) ^ (u32)lookPitch[k] * 2654435761u);
#undef MIX
    return h ? h : 1;
}

PORT_C_END
