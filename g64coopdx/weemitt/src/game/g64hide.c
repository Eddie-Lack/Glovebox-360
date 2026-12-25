/* g64coopdx: what a script may change for hide-and-seek game modes (g64hide.h): players held still, black screens,
   hidden name tags, watchers, hiders that look like an object of the level, the players' buttons, a score board and
   the session's seed. The packs in packs-extra/ of the repository around this copy of weemitt use them.

   Everything a script sets here is part of the game's state. The variables below are saved with the game's other
   variables, and G64HideHash puts them in the hash that machines compare. A prop is kept as its model's id, the same
   number on every machine. Only the drawing is local: a black screen, a prop in place of a glove, the board's text.
   Each follows from the state, and only a player's view draws it (G64ModelDrawn). */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "actor.h"
#include "banks.h"
#include "collect.h"
#include "overlay.h"
#include "enums.h"
#include "g64players.h"
#include "g64mods.h"
#include "g64hide.h"
#include "camera.h"
#include "hand.h"
#include "ball.h"
#include "controller.h"
#include "enemy.h"
#include "delta.h"
#include "maths.h"
#include "water.h"
#include "g64forge.h"

extern Actor camera;
#include "g64hunter.h"

extern Overlay tipOverlay2;
struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
void AddOverlay(Overlay *overlay);
int G64FontDraws(char c, s32 font);
u32 G64SessionSeed(void);
s32 G64HasPlayer(s32 player);
#include "sound.h"
#include "g64hoopshud.h"

/* used: a script has called one of these. Until then nothing here changes, and the hash is 0. */
static s32 used;
static u32 frozen, blind;
static s32 namesHidden;
static u32 nameHidden; /* the players whose own name tag is hidden, a bit each */
static s8 watching[G64_MAX_PLAYERS]; /* whom each player watches, plus 1 */
static s8 disguise[G64_MAX_PLAYERS]; /* each player's prop, plus 1 */
static u16 rawButtons[G64_MAX_PLAYERS];
/* Each player's stick of this frame, x then y, and whether a script has read a stick. The hash counts the sticks
   only then: the hashes of the runs before this call don't change. */
static s8 rawStick[G64_MAX_PLAYERS][2];
static u8 stickRead;
static char board[G64_HIDE_BOARD_LINES][G64_HIDE_BOARD_TEXT + 1];
static char legend[G64_HIDE_LEGEND_LINES][G64_HIDE_LEGEND_TEXT + 1];
static u32 legendShown;
/* Each prop's height above its glove, 0 to G64_HIDE_LIFT, and its turn: yaw, pitch and roll in 65536ths of a turn.
   Whole numbers: the hash holds them, and no machine rounds them differently. */
static s16 propLift[G64_MAX_PLAYERS];
static u16 propTurn[G64_MAX_PLAYERS][3];
/* The props whose stick the game doesn't get this frame: they hold Z. */
static u32 stickTaken;
/* The players whose glove is out of play while they look like a prop (a ghost): nothing hurts it, nothing touches
   it, it doesn't fall and it isn't drawn (G64HideGhost). ghostFlags keeps the flags it had for its shadow, its
   collisions and the wind, and ghostBallFlags those of the ball, which is parked. ghostStand is the glove's height
   above the ground where it stands, and ghostGround its last place on dry ground: it comes back there when there is no
   ground under it at the end. */
static u32 ghost;
static u32 ghostFlags[G64_MAX_PLAYERS];
static u32 ghostBallFlags[G64_MAX_PLAYERS];
static f32 ghostStand[G64_MAX_PLAYERS];
static Vec3 ghostGround[G64_MAX_PLAYERS];

/* The props: built once a level, when a script first asks. propId is the model's id in the object banks (0 for the
   garib), propScale the size its platform has. */
static s32 propsMade, propCount;
static u32 propId[G64_HIDE_PROPS];
static f32 propScale[G64_HIDE_PROPS];
/* The garib that a garib prop is drawn as: a copy of one of the level's garibs, taken when the props are built. */
static GameSprite garibLook;

static s32 player_ok(s32 p) {
    return p >= 0 && p < G64_MAX_PLAYERS;
}

void G64HideFreeze(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        frozen |= 1u << player;
    else
        frozen &= ~(1u << player);
}

void G64HideBlind(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        blind |= 1u << player;
    else
        blind &= ~(1u << player);
}

void G64HideNames(s32 on) {
    used = 1;
    namesHidden = on != 0;
}

void G64HideName(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        nameHidden |= 1u << player;
    else
        nameHidden &= ~(1u << player);
}

void G64HideWatch(s32 player, s32 who) {
    if (!player_ok(player))
        return;
    used = 1;
    watching[player] = (s8)(player_ok(who) && who != player ? who + 1 : 0);
}

s32 G64HideButtons(s32 player) {
    used = 1;
    return player_ok(player) ? rawButtons[player] : 0;
}

s32 G64HideStick(s32 player, s32 *x, s32 *y) {
    used = 1;
    stickRead = 1;
    if (!player_ok(player))
        return 0;
    *x = rawStick[player][0];
    *y = rawStick[player][1];
    return 1;
}

void G64HideBoard(s32 line, const char *text) {
    s32 i;
    if (line < 0 || line >= G64_HIDE_BOARD_LINES)
        return;
    used = 1;
    for (i = 0; text != NULL && text[i] != 0 && i < G64_HIDE_BOARD_TEXT; i++)
        board[line][i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    board[line][i] = 0;
}

void G64HideLegend(s32 line, const char *text) {
    s32 i;
    if (line < 0 || line >= G64_HIDE_LEGEND_LINES)
        return;
    used = 1;
    for (i = 0; text != NULL && text[i] != 0 && i < G64_HIDE_LEGEND_TEXT; i++)
        legend[line][i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    legend[line][i] = 0;
}

void G64HideLegendShow(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        legendShown |= 1u << player;
    else
        legendShown &= ~(1u << player);
}

u32 G64HideSeed(void) {
    return G64SessionSeed();
}

/* ---- The props */

/* The bank entry of a loaded model, by its instance or by its id. Only reads, as find_loaded in g64models.c does. */
static ObjectBankEntry *entry_of(ObjectInstance *inst, u32 id) {
    s32 x, y;
    for (x = 0; x < 5; x++) {
        if (!objectBanks[x].data)
            continue;
        for (y = 0; y < objectBanks[x].count; y++) {
            ObjectBankEntry *e = &objectBanks[x].entries[y];
            if (inst ? (ObjectInstance *)e->inst == inst : e->crc == id)
                return e;
        }
    }
    return NULL;
}

/* The farthest corner of a model's mesh from its middle, or 0 without a mesh of faces. */
static f32 model_radius(const Object *obj) {
    const Mesh *mesh = NULL;
    const Vec3 *v = NULL;
    f32 far = 0.0f, d;
    s32 i;
    if (obj != NULL)
        mesh = obj->mesh;
    if (mesh != NULL)
        v = (const Vec3 *)mesh->verts;
    if (!v || mesh->numFaces < 1)
        return 0.0f;
    for (i = 0; i < mesh->numVerts; i++) {
        d = v[i].x * v[i].x + v[i].y * v[i].y + v[i].z * v[i].z;
        if (d > far)
            far = d;
    }
    return sqrtf(far);
}

static GameSprite *a_garib_sprite(void);

/* The basic props: models of object bank 1, which every level loads, and the size each is drawn at. By name: the same
   models on every machine. */
static const struct {
    const char *name;
    f32 scale;
} basicProps[] = { { "signpos", 1.0f }, { "glovebu", 1.0f }, { "ballbut", 1.0f }, { "lift", 1.0f }, { "Box02", 0.2f } };

/* A see-through model draws nothing as a prop: the hoop, the big box, the level's glass and light beams. Such a
   model has this flag and an alpha below 255. */
#define SEE_THROUGH 0x2

static s32 see_through(const Object *obj) {
    return (obj->flags & SEE_THROUGH) || obj->alpha[0] != 255;
}

static void add_prop(u32 id, f32 scale) {
    s32 i;
    for (i = 0; i < propCount && propId[i] != id; i++)
        ;
    if (i < propCount || propCount >= G64_HIDE_PROPS)
        return;
    propId[propCount] = id;
    propScale[propCount] = scale;
    propCount++;
}

static s32 same_name(const char *name, const char *want) {
    s32 i;
    for (i = 0; want[i] != 0; i++)
        if (name[i] != want[i])
            return 0;
    return name[i] == 0 || name[i] == '.' || i >= 8;
}

static void add_basic_props(void) {
    s32 b, x, y;
    for (b = 0; b < (s32)(sizeof basicProps / sizeof basicProps[0]); b++)
        for (x = 0; x < 5; x++) {
            if (!objectBanks[x].data)
                continue;
            for (y = 0; y < objectBanks[x].count; y++) {
                ObjectBankEntry *e = &objectBanks[x].entries[y];
                ObjectInstance *inst = (ObjectInstance *)e->inst;
                if (e->crc != 0 && inst != NULL && inst->obj != NULL && same_name(inst->obj->name, basicProps[b].name)
                    && !see_through(inst->obj) && model_radius(inst->obj) > 0.0f)
                    add_prop(e->crc, basicProps[b].scale);
            }
        }
}

/* The garib, when the level has one to copy, then the models of the level's platforms that are about a glove's size,
   each once, in the order of the actor list, then the basic props. The list is the same on every machine. */
static void make_props(void) {
    Actor *a;
    GameSprite *g;
    propsMade = 1;
    propCount = 0;
    /* A garib only when there's one to copy: a prop that has nothing to draw would be invisible. */
    g = a_garib_sprite();
    if (g != NULL) {
        garibLook = *g;
        garibLook.next = garibLook.prev = NULL;
        add_prop(0, 1.0f);
    }
    /* The level's own leave room for the basic props. */
    for (a = actorList.head.next;
         a != &actorList.head && a != NULL && propCount < G64_HIDE_PROPS - (s32)(sizeof basicProps / sizeof basicProps[0]);
         a = a->next) {
        ObjectInstance *inst = (ObjectInstance *)a->inst;
        ObjectBankEntry *e;
        f32 r, s;
        if (a->type != PLAT_ACTOR || inst == NULL || inst->obj == NULL || G64IsProxy(a) || a->alpha == 0)
            continue;
        s = a->scale.x;
        r = model_radius(inst->obj) * s;
        if (s <= 0.0f || r < 8.0f || r > 90.0f || see_through(inst->obj))
            continue;
        e = entry_of(inst, 0);
        if (e == NULL || e->crc == 0)
            continue;
        add_prop(e->crc, s);
    }
    add_basic_props();
}

s32 G64HidePropCount(void) {
    used = 1;
    if (!propsMade)
        make_props();
    return propCount;
}

s32 G64HidePropName(s32 k, char *out, s32 size) {
    ObjectBankEntry *e;
    s32 i;
    if (size < 1 || k < 0 || k >= G64HidePropCount())
        return 0;
    out[0] = 0;
    if (propId[k] == 0) {
        for (i = 0; i < size - 1 && "garib"[i]; i++)
            out[i] = "garib"[i];
        out[i] = 0;
        return 1;
    }
    e = entry_of(NULL, propId[k]);
    if (e == NULL || e->inst == NULL || ((ObjectInstance *)e->inst)->obj == NULL)
        return 0;
    for (i = 0; i < size - 1 && i < 8; i++) {
        char c = ((ObjectInstance *)e->inst)->obj->name[i];
        if (c == 0 || c == '.')
            break;
        out[i] = c >= 32 && c < 127 ? c : '?';
    }
    out[i] = 0;
    return 1;
}

s32 G64HideDisguise(s32 player, s32 k) {
    if (!player_ok(player) || k < -1 || k >= G64HidePropCount())
        return 0;
    disguise[player] = (s8)(k + 1);
    if (k < 0) {
        propLift[player] = 0;
        memset(propTurn[player], 0, sizeof propTurn[player]);
    }
    return 1;
}

s32 G64HidePropPosition(s32 player, f32 *x, f32 *y, f32 *z) {
    if (!player_ok(player) || disguise[player] == 0 || !G64PlayerPosition(player, x, y, z))
        return 0;
    *y += propLift[player];
    return 1;
}

void G64HideCallOut(s32 player) {
    Vec3 at;
    if (!G64HidePropPosition(player, &at.x, &at.y, &at.z))
        return;
    used = 1;
    PlaySample(249, &at, 110, 128);
}

/* ---- The online game's side */

#define B_A 0x8000
#define B_B 0x4000
#define B_Z 0x2000
#define B_DPAD 0x0F00
#define B_CUP 0x0008
#define B_CDOWN 0x0004
#define B_CLEFT 0x0002
#define B_CRIGHT 0x0001
/* A prop rises or sinks this much a frame. It stays this far below a ceiling. */
#define LIFT_STEP 3
#define LIFT_ROOM 12
/* A prop turns this much a frame for each step of the stick, and for a C button. */
#define TURN_STICK 16
#define TURN_C 1024

/* 1 when nothing lies between the glove and a prop lift units above it, with room above the prop. */
static s32 room_above(const Vec3 *glove, s32 lift) {
    Vec3 top = *glove;
    top.y += lift + LIFT_ROOM;
    return G64HunterClear(glove, &top);
}

/* A prop that isn't held rises with A and sinks with B; with Z held the stick and the C buttons turn it. Under a ceiling
   it sinks until there's room. */
static void move_prop(s32 p, u16 b, s32 sx, s32 sy) {
    Vec3 glove;
    s32 lift = propLift[p];
    if (!G64PlayerPosition(p, &glove.x, &glove.y, &glove.z))
        return;
    if ((b & B_A) && !(b & B_B) && lift < G64_HIDE_LIFT) {
        s32 up = lift + LIFT_STEP > G64_HIDE_LIFT ? G64_HIDE_LIFT : lift + LIFT_STEP;
        if (room_above(&glove, up))
            lift = up;
    } else if ((b & B_B) && !(b & B_A)) {
        lift = lift > LIFT_STEP ? lift - LIFT_STEP : 0;
    }
    if (lift > 0 && !room_above(&glove, lift))
        lift = lift > 2 * LIFT_STEP ? lift - 2 * LIFT_STEP : 0;
    propLift[p] = (s16)lift;
    if (b & B_Z) {
        propTurn[p][0] = (u16)(propTurn[p][0] + sx * TURN_STICK);
        propTurn[p][1] = (u16)(propTurn[p][1] - sy * TURN_STICK);
        if (b & B_CUP)
            propTurn[p][1] = (u16)(propTurn[p][1] - TURN_C);
        if (b & B_CDOWN)
            propTurn[p][1] = (u16)(propTurn[p][1] + TURN_C);
        if (b & B_CLEFT)
            propTurn[p][2] = (u16)(propTurn[p][2] + TURN_C);
        if (b & B_CRIGHT)
            propTurn[p][2] = (u16)(propTurn[p][2] - TURN_C);
    }
}

/* ---- A prop's glove out of play

   While a player looks like a prop, their glove is a ghost. The game runs none of the glove's or the ball's own update
   for it (main.c, g64players.c), and moves it here instead: over the ground with the stick, never falling. Nothing
   hurts it or kills it (hand.c), no enemy or bullet aims at it, it takes no garib, pick-up, exit or ball, it has no
   shadow and makes no sound (g64players.c, collect.c). The ball is parked far under the level, as the basketball
   mode parks it. The prop is drawn at the glove's place as before (G64HideModel). */

s32 G64GlobalsPlayer(void);
s32 G64RulesPlayerIn(s32 who);
void G64RulesPlayerOut(s32 slot);
s32 G64PlayerDying(s32 who);
struct Actor *G64PlayerGlove(s32 who);
void ApplyActionIdle(void);
extern s32 controlMethod;
extern s32 ballWithHand;
extern Vec3 ballStart;
extern u8 ActiveController;

/* The flags a ghost's glove and ball don't have: collisions (8), the shadow (0x100) and the wind (0x400, 0x800). */
#define GHOST_FLAGS (8 | 0x100 | 0x400 | 0x800)
/* A ghost walks as fast as a glove runs, about 7 units a frame, at the stick's full tilt. */
#define GHOST_SPEED 7.0f
/* It steps up and down this much, and keeps this far from a wall. A wall is a face across its way this high above it. */
#define GHOST_STEP_UP 30.0f
#define GHOST_STEP_DOWN 40.0f
#define GHOST_REACH 12.0f
#define GHOST_WALL 20.0f
/* Ground deeper than this under it is no ground: a pit. Above ground it sinks at this speed. */
#define GHOST_GLIDE_MAX 400.0f
#define GHOST_GLIDE 8.0f
/* The ball's place while it's parked, as the basketball mode's (g64players.c). */
#define GHOST_BALL_Y (-5000.0f)
/* The ball comes back this far beside the glove and this high above it; with no room beside it, this high over it,
   as after "Back to checkpoint". */
#define GHOST_BALL_SIDE 40.0f
#define GHOST_BALL_LIFT 10.0f
#define GHOST_BALL_DROP 30.0f

s32 G64HideGhost(s32 player) {
    return ghost != 0 && player_ok(player) && ((ghost >> player) & 1);
}

s32 G64HideGlobalsGhost(void) {
    return ghost != 0 && G64HideGhost(G64GlobalsPlayer());
}

s32 G64HideSafe(s32 player) {
    return used && player_ok(player) && (disguise[player] != 0 || ((ghost >> player) & 1));
}

s32 G64HideGlobalsSafe(void) {
    return used && G64HideSafe(G64GlobalsPlayer());
}

/* The water whose surface lies over a place, or NULL. */
static Water *water_over(f32 x, f32 z) {
    Water *w;
    for (w = waterList.head.next; w != &waterList.head && w != NULL; w = w->next)
        if (x >= w->box.pos.x && x <= w->box.pos.x + w->box.size.x && z >= w->box.pos.z
            && z <= w->box.pos.z + w->box.size.z)
            return w;
    return NULL;
}

/* The height of the ground a ghost stands on under a place, from a step above it. 1 and the height, or 0 when there's
   no ground within GHOST_GLIDE_MAX. Water doesn't hold a ghost up: a glove sinks in water and walks on the bottom,
   where a seeker's glove reaches it too (water.c, hand.c), and so does a ghost. *dry is 1 for ground that no water
   covers. */
static s32 ghost_floor(f32 x, f32 y, f32 z, f32 *out, s32 *dry) {
    f32 gy = 0.0f;
    s32 have = G64HunterGround(x, y, z, &gy) && gy >= y - GHOST_GLIDE_MAX;
    Water *w = water_over(x, z);
    *dry = have && (w == NULL || w->height <= gy);
    *out = gy;
    return have;
}

/* One step of the glove in the globals across the ground. 0 when a wall, a step too high or a pit stops it. */
static s32 ghost_step(s32 p, f32 dx, f32 dz) {
    Vec3 from = hand.pos, to;
    f32 d = sqrtf(dx * dx + dz * dz), gy, stand;
    s32 dry;
    if (d < 0.001f)
        return 0;
    to = from;
    to.x += dx + dx / d * GHOST_REACH;
    to.z += dz + dz / d * GHOST_REACH;
    from.y += GHOST_WALL;
    to.y += GHOST_WALL;
    if (!G64HunterClear(&from, &to))
        return 0;
    if (!ghost_floor(hand.pos.x + dx, hand.pos.y, hand.pos.z + dz, &gy, &dry))
        return 0;
    stand = gy + ghostStand[p];
    if (stand > hand.pos.y + GHOST_STEP_UP)
        return 0;
    hand.pos.x += dx;
    hand.pos.z += dz;
    /* Down a slope or a step it keeps to the ground. A deeper drop it sinks down slowly (ghost_settle). */
    if (stand >= hand.pos.y - GHOST_STEP_DOWN)
        hand.pos.y = stand;
    return 1;
}

/* Over ground it sinks to it; on dry ground it notes the place. Over a pit it stays where it is. */
static void ghost_settle(s32 p) {
    f32 gy, stand;
    s32 dry;
    if (!ghost_floor(hand.pos.x, hand.pos.y, hand.pos.z, &gy, &dry))
        return;
    stand = gy + ghostStand[p];
    if (hand.pos.y > stand) {
        hand.pos.y = hand.pos.y - GHOST_GLIDE * deltaTime > stand ? hand.pos.y - GHOST_GLIDE * deltaTime : stand;
    } else if (hand.pos.y < stand) {
        hand.pos.y = stand;
    }
    if (dry && hand.pos.y == stand)
        ghostGround[p] = hand.pos;
}

/* The ball of the player in the globals out of the game: not with the glove, still, far under the level, without its
   shadow. Again whenever something else has moved it (a choice of the pause menu). */
static void ghost_park_ball(void) {
    ballStatic = 2;
    ballWithHand = FALSE;
    ball.link = NULL;
    ball.pos.x = 0.0f;
    ball.pos.y = GHOST_BALL_Y;
    ball.pos.z = 0.0f;
    ball.vel.x = ball.vel.y = ball.vel.z = 0.0f;
    ball.flags &= ~GHOST_FLAGS;
    ballStart = ball.pos;
}

/* Before a glove becomes a ghost, the game lets go of it: the look-around mode ends, and an enemy that holds the
   glove or the ball drops it, as when the glove loses its ball. A prop's buttons can't end these. */
static void ghost_release(void) {
    s32 x;
    if (!GameBeingPlayed() || gameInfo.cameoActive || handControl.deathTimer)
        return;
    if (controlMethod == CONTROL_CAMERA) {
        DeactivateCameraControlMode();
        cameraInfo.exitingControlMode = 0;
    }
    if (ballControl.enemy)
        EnemyDropBall();
    for (x = 0; x < numberOfEnemies; x++)
        if (handControl.attachedTo == &enemies[x].actor) {
            EnemyDropHand();
            break;
        }
}

/* 1 when the glove in the globals may become a ghost now: as for the Forge's edit mode, a glove that dies, comes
   back, rides something or is losing its ball stays in play until it's free. */
static s32 ghost_may(s32 p) {
    f32 gy;
    s32 dry;
    /* A glove that falls into a pit has no ground to walk on as a ghost. It stays in play until it is back. */
    if (!ghost_floor(hand.pos.x, hand.pos.y, hand.pos.z, &gy, &dry))
        return 0;
    return GameBeingPlayed() && !gameInfo.cameoActive && !G64ForgeParked(p) && !G64PlayerDying(p)
           && !handControl.deathTimer && !handControl.attachedTo && !ballControl.enemy && !ballControl.loseTimer
           && (hand.link == NULL || hand.link == &ball) && controlMethod == CONTROL_HAND;
}

static void ghost_enter(s32 p) {
    f32 gy;
    s32 k, dry;
    ghostFlags[p] = hand.flags & GHOST_FLAGS;
    ghostBallFlags[p] = ball.flags & GHOST_FLAGS;
    hand.flags &= ~GHOST_FLAGS;
    hand.link = NULL;
    hand.obj->platform = NULL;
    hand.obj->onGround = 0;
    hand.vel.x = hand.vel.y = hand.vel.z = 0.0f;
    ball.obj->platform = NULL;
    ball.obj->onGround = 0;
    ghost_park_ball();
    /* Its sounds stop, and its power-ups, whose sparkles would show where it is, end. */
    for (k = 0; k < 2; k++) {
        if (handControl.samples[k].handle)
            StopContinuousSample(&handControl.samples[k]);
        if (ballControl.samples[k].handle)
            StopContinuousSample(&ballControl.samples[k]);
    }
    for (k = 0; k < 15; k++)
        DeactivateCollectable(k);
    if (!cameraInfo.overrideTimer) {
        cameraInfo.focus = &hand.pos;
        cameraInfo.focusVel = &hand.vel;
    }
    /* It stands as high over the ground as it does now, or at its radius when it's in the air. */
    ghostStand[p] = hand.radius > 0.0f ? hand.radius : 13.0f;
    ghostGround[p] = hand.pos;
    if (ghost_floor(hand.pos.x, hand.pos.y, hand.pos.z, &gy, &dry)) {
        if (dry && hand.pos.y >= gy && hand.pos.y - gy < GHOST_STEP_UP)
            ghostStand[p] = hand.pos.y - gy;
        if (dry) {
            ghostGround[p].y = gy + ghostStand[p];
        }
    }
    ghost |= 1u << p;
}

/* Where the ball comes back: beside the glove in the globals, on dry ground at the glove's height with nothing
   between them, in the first of four ways that has it. A ball dropped onto the glove would push it. Over the glove
   when no way has ground. */
static void ghost_ball_spot(s32 p, Vec3 *at) {
    static const f32 way[4][2] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
    Vec3 from = hand.pos, to;
    f32 gy;
    s32 k, dry;
    for (k = 0; k < 4; k++) {
        to = hand.pos;
        to.x += way[k][0] * GHOST_BALL_SIDE;
        to.z += way[k][1] * GHOST_BALL_SIDE;
        if (G64HunterClear(&from, &to) && ghost_floor(to.x, hand.pos.y, to.z, &gy, &dry) && dry
            && gy >= hand.pos.y - ghostStand[p] - GHOST_STEP_DOWN && gy <= hand.pos.y) {
            *at = to;
            at->y = hand.pos.y + GHOST_BALL_LIFT;
            return;
        }
    }
    *at = hand.pos;
    at->y += GHOST_BALL_DROP;
}

/* Where the glove comes back: on the ground under it when there's dry ground there, else at its last place on dry
   ground. */
static void ghost_leave(s32 p) {
    f32 gy;
    s32 dry;
    if (ghost_floor(hand.pos.x, hand.pos.y, hand.pos.z, &gy, &dry) && dry) {
        hand.pos.y = gy + ghostStand[p];
    } else {
        hand.pos = ghostGround[p];
    }
    hand.prevPos = hand.pos;
    hand.vel.x = hand.vel.y = hand.vel.z = 0.0f;
    hand.flags |= ghostFlags[p];
    ApplyActionIdle();
    ballStatic = 0;
    ballWithHand = FALSE;
    ball.link = NULL;
    ghost_ball_spot(p, &ball.pos);
    ball.prevPos = ball.pos;
    ball.vel.x = ball.vel.y = ball.vel.z = 0.0f;
    ball.flags |= ghostBallFlags[p];
    ballStart = ball.pos;
    ghost &= ~(1u << p);
    ghostFlags[p] = ghostBallFlags[p] = 0;
    ghostStand[p] = 0.0f;
    memset(&ghostGround[p], 0, sizeof ghostGround[p]);
}

/* Before the frame: a player who looks like a prop becomes a ghost once their glove may, and one who no longer does
   comes back. A player who has gone is forgotten. */
static void ghost_sync(s32 p, s32 players) {
    s32 want = p < players && disguise[p] != 0, slot;
    if (want == G64HideGhost(p))
        return;
    if (G64PlayerGlove(p) == NULL) {
        ghost &= ~(1u << p);
        return;
    }
    slot = G64RulesPlayerIn(p);
    if (slot < 0)
        return;
    if (!want)
        ghost_leave(p);
    else {
        if (!G64ForgeParked(p) && !G64PlayerDying(p))
            ghost_release();
        if (ghost_may(p))
            ghost_enter(p);
    }
    G64RulesPlayerOut(slot);
}

void G64GhostCameraFollow(void);

s32 G64HideGhostStep(void) {
    s32 p;
    f32 mag;
    Vec3 v;
    if (ghost == 0)
        return 0;
    p = G64GlobalsPlayer();
    if (!G64HideGhost(p))
        return 0;
    hand.prevPos = hand.pos;
    hand.vel.x = hand.vel.y = hand.vel.z = 0.0f;
    handControl.idleTime = 0;
    /* MoveHand counts this timer down, and a ghost has no MoveHand. While it runs the glove gets no stick. */
    if (deltaTick && handControl.noControlTimer)
        handControl.noControlTimer--;
    if (ballStatic != 2 || ball.pos.y != GHOST_BALL_Y || ball.link != NULL)
        ghost_park_ball();
    mag = pad[ActiveController].mag;
    if (mag >= 5.0f) {
        /* The stick's way as the game reads it for a walking glove (ProcessInput): from the camera's turn. */
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = GHOST_SPEED * (mag < 80.0f ? mag : 80.0f) / 80.0f * deltaTime;
        RotateVector2D(&v, &v, Aabs(camera.rot.y - pad[ActiveController].angle[0]));
        hand.rot.y = hand.rotAim.y = Aabs(-pad[ActiveController].angle[0] + camera.rot.y);
        /* Along a wall it slides. */
        if (!ghost_step(p, v.x, v.z) && !ghost_step(p, v.x, 0.0f))
            ghost_step(p, 0.0f, v.z);
    }
    ghost_settle(p);
    /* The camera leads with the glove's movement. */
    hand.vel.x = hand.pos.x - hand.prevPos.x;
    hand.vel.y = hand.pos.y - hand.prevPos.y;
    hand.vel.z = hand.pos.z - hand.prevPos.z;
    G64GhostCameraFollow();
    return 1;
}

s32 G64BallPosition(s32 player, f32 *x, f32 *y, f32 *z);

s32 G64HideTestGhost(s32 player) {
    Actor *g = G64PlayerGlove(player);
    f32 x, y, z;
    s32 bits = G64HideGhost(player), slot;
    if (g == NULL)
        return 0;
    bits |= (g->flags & 0x100) ? 2 : 0;
    bits |= (g->flags & 8) ? 4 : 0;
    if (G64BallPosition(player, &x, &y, &z) && y == GHOST_BALL_Y)
        bits |= 8;
    slot = G64RulesPlayerIn(player);
    if (slot >= 0) {
        bits |= controlMethod == CONTROL_CAMERA ? 16 : 0;
        bits |= slot == 0 ? 32 : 0;
        G64RulesPlayerOut(slot);
    }
    return bits;
}

u32 G64HideInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    u32 held = 0;
    s32 p;
    stickTaken = 0;
    if (!used)
        return 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        rawButtons[p] = p < players ? buttons[p] : 0;
        rawStick[p][0] = p < players ? stickX[p] : 0;
        rawStick[p][1] = p < players ? stickY[p] : 0;
        if (((frozen >> p) & 1) || watching[p])
            held |= 1u << p;
        if (disguise[p] == 0 || p >= players)
            continue;
        if (rawButtons[p] & B_Z)
            stickTaken |= 1u << p;
        /* A settled prop stays as it is until it's let go. */
        if (!((held >> p) & 1))
            move_prop(p, rawButtons[p], stickX[p], stickY[p]);
    }
    for (p = 0; p < G64_MAX_PLAYERS; p++)
        ghost_sync(p, players);
    return held;
}

u16 G64HideGameButtons(s32 player, u16 buttons) {
    if (!used || !player_ok(player) || disguise[player] == 0)
        return buttons;
    if (buttons & B_Z)
        return buttons & B_DPAD;
    return buttons & (B_DPAD | B_CDOWN | B_CLEFT | B_CRIGHT);
}

u32 G64HideStickTaken(void) {
    return used ? stickTaken : 0;
}

s32 G64HideNamesHidden(void) {
    return namesHidden;
}

s32 G64HideNameHidden(s32 player) {
    return namesHidden || (player_ok(player) && ((nameHidden >> player) & 1));
}

s32 G64HideIsBlind(s32 player) {
    return player_ok(player) && ((blind >> player) & 1);
}

s32 G64HideWatching(s32 player) {
    if (!player_ok(player) || !watching[player] || !G64HasPlayer(watching[player] - 1))
        return -1;
    return watching[player] - 1;
}

const char *G64HideBoardLine(s32 line) {
    return line >= 0 && line < G64_HIDE_BOARD_LINES ? board[line] : "";
}

/* ---- The drawing, in a view */

/* The black screen: a pane of the game's own, black and as large as the picture. The game draws its counts and its
   text over it. Its own copy: the script's line and the pause menu use tipOverlay2 in the same picture. */
#define BLACK_PANES 4
static Overlay blackPane[BLACK_PANES];
/* A garib for each player who looks like one: a copy of one of the level's garibs at the glove's place. */
static GameSprite garibProp[G64_MAX_PLAYERS];

static GameSprite *a_garib_sprite(void) {
    GaribGroup *g;
    Garib *garib;
    for (g = garibGroupList.head.prev; g != &garibGroupList.head; g = g->prev)
        for (garib = g->garibs.head.prev; garib != &g->garibs.head; garib = garib->prev)
            if (garib->type == NORMAL_GARIB && garib->sprite.tex != NULL && garib->sprite.scaleX != 0)
                return &garib->sprite;
    return NULL;
}

s16 GetStringPixelLength(char *str, f32 sx, f32 sy);

s32 G64HoopsRunning(void);

/* The legend's button tokens and the N64 buttons' names, in the order of G64_HIDE_INPUTS. */
static const char *const inputToken[G64_HIDE_INPUTS] = {"A", "B", "Z", "S", "L", "R", "CU", "CD", "CL", "CR",
                                                         "DU", "DD", "DL", "DR"};
static const char *const inputN64[G64_HIDE_INPUTS] = {"A", "B", "Z", "START", "L", "R", "C-UP", "C-DOWN", "C-LEFT",
                                                       "C-RIGHT", "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT"};
static const char *(*inputLabel)(s32 input);

void G64SetInputLabels(const char *(*fn)(s32 input)) {
    inputLabel = fn;
}

const char *G64InputLabel(s32 input) {
    return inputLabel != NULL && input >= 0 && input < G64_HIDE_INPUTS ? inputLabel(input) : NULL;
}

/* g64coopdx: the game's tips draw the N64's buttons as pictures, the help font's characters 0xA3 to 0xAD. With a
   keyboard or a PC pad, they become the names of what the player presses (G64SetInputLabels). The order is the
   font's, read from the ROM's font index. A, B, Z, the stick, R, C-left and C-right appear in the English tips, and
   the actions there read those buttons. L, C-up and C-down (0xA8, 0xAC, 0xAD) are not in the English tips: they are
   worked out from the font's order **[unverified]**. -1 is the stick, -2 a character that is no button. */
static s32 tip_button(u8 c) {
    static const s8 inputs[11] = {0, 1, 2, -1, -2, 4, 5, 8, 9, 6, 7};
    return c >= 0xA3 && c <= 0xAD ? inputs[c - 0xA3] : -2;
}

/* The stick's name on a keyboard: the four keys' names when each is one letter (such as WASD), ARROWS for the arrow
   keys. NULL keeps the picture: a pad's stick is a stick. Inputs 14 to 17 are the stick's up, down, left and right. */
static const char *tip_stick(void) {
    static char keys[8];
    const char *n[4];
    s32 i, order[4] = {14, 16, 15, 17};
    if (inputLabel == NULL)
        return NULL;
    for (i = 0; i < 4; i++) {
        n[i] = inputLabel(order[i]);
        if (n[i] == NULL || n[i][0] == 0)
            return NULL;
    }
    if (!strcmp(n[0], "Up") && !strcmp(n[1], "Left") && !strcmp(n[2], "Down") && !strcmp(n[3], "Right"))
        return "ARROWS";
    for (i = 0; i < 4; i++) {
        if (n[i][1] != 0)
            return NULL;
        keys[i] = n[i][0];
    }
    keys[4] = 0;
    return keys;
}

s32 G64TipLabels(const char *text, char *out, s32 size) {
    s32 n = 0, k, changed = 0;
    if (inputLabel == NULL || size <= 0)
        return 0;
    for (; *text != 0 && n < size - 1; text++) {
        s32 b = tip_button((u8)*text);
        const char *put = b >= 0 ? inputLabel(b) : b == -1 ? tip_stick() : NULL;
        if (put == NULL || put[0] == 0) {
            out[n++] = *text;
            continue;
        }
        changed = 1;
        for (k = 0; put[k] != 0 && n < size - 1; k++) {
            char c = put[k] >= 'a' && put[k] <= 'z' ? put[k] - 'a' + 'A' : put[k];
            out[n++] = G64FontDraws(c, 1) ? c : ' ';
        }
    }
    out[n] = 0;
    return changed;
}

/* The longest line the legend draws: its text with each token replaced by a name. */
#define LEGEND_ROW 64

/* A legend line as this machine draws it: each button token becomes the name of what the player presses, then the
   characters that the game's small font draws, in capitals; any other becomes a space. */
static void legend_row(char *row, const char *text) {
    s32 n = 0, k, j;
    while (*text != 0 && n < LEGEND_ROW - 1) {
        const char *put = NULL;
        if (*text == '[') {
            for (j = 0; j < G64_HIDE_INPUTS; j++) {
                s32 len = 0;
                while (inputToken[j][len] != 0 && text[1 + len] == inputToken[j][len])
                    len++;
                if (inputToken[j][len] == 0 && text[1 + len] == ']') {
                    put = inputLabel != NULL ? inputLabel(j) : NULL;
                    if (put == NULL || put[0] == 0)
                        put = inputN64[j];
                    text += len + 2;
                    break;
                }
            }
        }
        if (put == NULL) {
            row[n++] = *text++;
            continue;
        }
        for (k = 0; put[k] != 0 && n < LEGEND_ROW - 1; k++)
            row[n++] = put[k];
    }
    row[n] = 0;
    for (k = 0; k < n; k++) {
        char c = row[k] >= 'a' && row[k] <= 'z' ? row[k] - 'a' + 'A' : row[k];
        row[k] = G64FontDraws(c, 1) ? c : ' ';
    }
}

/* The controls' legend: its lines in the lower right corner, right-aligned, above the game's counts there. The
   basketball mode hides the counts: the legend goes down to the picture's foot. */
static void legend_view(void) {
    char row[LEGEND_ROW];
    s32 i, k, n = 0, y, y0;
    f32 widest = 0.0f;
    for (i = 0; i < G64_HIDE_LEGEND_LINES; i++)
        if (legend[i][0])
            n = i + 1;
    SetFont(1);
    y0 = (G64HoopsRunning() ? G64HudLegendBottom() : 192) - 11 * (n - 1);
    for (i = 0, y = y0; i < n; i++, y += 11) {
        legend_row(row, legend[i]);
        k = (s32)strlen(row);
        /* In the basketball mode the legend keeps to the right edge of a widened picture (g64hoopshud.c). */
        if (k > 0) {
            f32 w = GetStringPixelLength(row, 0.55f, 0.55f);
            struct Text *t = NEW_TEXT((s16)(306 - w), (s16)y, 255, 255, 200, 252, 0.55f, 0.55f, 1, row, 0);
            if (w > widest)
                widest = w;
            if (G64HoopsRunning())
                G64HudTextMark(t, 1, 0);
        }
    }
    SetFont(0);
    /* A dark plate under it over the arena (g64hoopshud.c). */
    if (n > 0 && widest > 0.0f)
        G64HudPlate(306 - widest - 5, y0 - 3, 312, y0 + 11 * (n - 1) + 11, 1);
}

void G64HideRaiseView(s32 player) {
    s32 lift;
    if (!used || !player_ok(player) || disguise[player] == 0)
        return;
    lift = propLift[player];
    if (lift <= 0)
        return;
    camera.pos.y += (f32)lift;
    camera.prevPos.y += (f32)lift;
    cameraInfo.actor.pos.y += (f32)lift;
    cameraInfo.actor.prevPos.y += (f32)lift;
}

void G64HideView(s32 player) {
    s32 p;
    if (!used)
        return;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        GameSprite *from;
        f32 x, y, z;
        if (disguise[p] == 0 || propId[disguise[p] - 1] != 0 || watching[p] || !G64HidePropPosition(p, &x, &y, &z))
            continue;
        /* The level's garib when one is left, else the copy taken when the props were built. */
        from = a_garib_sprite();
        if (from == NULL)
            from = &garibLook;
        if (from->tex == NULL)
            continue;
        garibProp[p] = *from;
        garibProp[p].next = garibProp[p].prev = NULL;
        garibProp[p].pos.x = x;
        garibProp[p].pos.y = y;
        garibProp[p].pos.z = z;
        garibProp[p].r = garibProp[p].g = garibProp[p].b = 255;
        garibProp[p].alpha = 255;
        garibProp[p].anim.def.type = 0;
        AddSprite(&garibProp[p], NULL);
    }
    if (player_ok(player) && ((legendShown >> player) & 1) && !G64HideIsBlind(player))
        legend_view();
    if (G64HideIsBlind(player) && tipOverlay2.tex != NULL) {
        /* The pane's picture lets a little of the level through. Four of them leave nothing to see. */
        for (p = 0; p < BLACK_PANES; p++) {
            Overlay *o = &blackPane[p];
            *o = tipOverlay2;
            o->next = o->prev = NULL;
            o->x = 160.0f;
            o->y = 120.0f;
            /* 32 for each point of the picture, with a margin: the pane's rounded corners lie outside it. */
            o->scaleX = 400 * 32;
            o->scaleY = 320 * 32;
            o->r = o->g = o->b = 0;
            o->alpha = 255;
            AddOverlay(o);
        }
    }
}

/* The board's lines on the left, under the game's counts. In the basketball mode, which hides the counts, they are
   centered at the top of the picture. */
void G64HideBoardView(const char *const *lines, s32 count) {
    char row[G64_HIDE_BOARD_TEXT + 1];
    s32 i, k, top = G64HoopsRunning(), y = top ? 10 : 64, shown = 0;
    f32 widest = 0.0f;
    if (count > G64_HIDE_BOARD_LINES)
        count = G64_HIDE_BOARD_LINES;
    /* This machine's scorebug shows the score and the events in place of the board (g64hoopshud.c). */
    if (G64HudOn())
        return;
    SetFont(1);
    for (i = 0; i < count; i++, y += 11) {
        /* The characters that the game's small font draws, in capitals; any other becomes a space. */
        for (k = 0; lines[i] != NULL && lines[i][k] != 0 && k < G64_HIDE_BOARD_TEXT; k++) {
            char c = lines[i][k] >= 'a' && lines[i][k] <= 'z' ? lines[i][k] - 'a' + 'A' : lines[i][k];
            row[k] = G64FontDraws(c, 1) ? c : ' ';
        }
        row[k] = 0;
        if (k > 0) {
            f32 w = GetStringPixelLength(row, 0.55f, 0.55f);
            NEW_TEXT((s16)(top ? 160 - w / 2 : 14), (s16)y, 255, 255, 200, 252, 0.55f, 0.55f, 1, row, 0);
            if (w > widest)
                widest = w;
            shown = i + 1;
        }
    }
    SetFont(0);
    /* In the basketball mode, a dark plate under it over the billboards (g64hoopshud.c). */
    if (top && shown > 0)
        G64HudPlate(160 - widest / 2 - 6, 7, 160 + widest / 2 + 6, 10 + 11 * (shown - 1) + 11, 0);
}

struct Object *G64HideModel(struct Actor *a, f32 *time, f32 *size) {
    s32 owner, isBall, k;
    ObjectBankEntry *e;
    if (!used || a == NULL || a->inst == NULL || a->inst->obj == NULL)
        return NULL;
    owner = G64ActorOwner(a, &isBall);
    if (owner < 0 || !G64ModelDrawn())
        return NULL;
    k = disguise[owner] - 1;
    /* A watcher's glove and ball, and a hider's ball, aren't drawn: drawn at a thousandth of their size. A garib is
       drawn as a sprite (G64HideView). */
    if (watching[owner] || (k >= 0 && (isBall || propId[k] == 0))) {
        *size = 0.001f;
        return a->inst->obj;
    }
    if (k < 0)
        return NULL;
    e = entry_of(NULL, propId[k]);
    if (e == NULL || e->inst == NULL || ((ObjectInstance *)e->inst)->obj == NULL)
        return NULL;
    *time = 0.0f;
    *size = a->scale.x > 0.0f ? propScale[k] / a->scale.x : propScale[k];
    return ((ObjectInstance *)e->inst)->obj;
}

s32 G64HidePose(struct Actor *a, Vec3 *pos, Quat *q) {
    s32 owner, isBall, k;
    f32 h[3], c[3], sn[3];
    s32 i;
    if (!used || a == NULL)
        return 0;
    owner = G64ActorOwner(a, &isBall);
    if (owner < 0 || isBall || watching[owner] || disguise[owner] == 0 || !G64ModelDrawn())
        return 0;
    k = disguise[owner] - 1;
    if (propId[k] == 0)
        return 0;
    if (pos != NULL) {
        *pos = a->pos;
        pos->y += propLift[owner];
    }
    if (q != NULL) {
        /* yaw about y, then pitch about x, then roll about z: q = qy * qx * qz. Only drawn, never kept. */
        for (i = 0; i < 3; i++) {
            h[i] = propTurn[owner][i] * (3.14159265f / 65536.0f);
            c[i] = cosf(h[i]);
            sn[i] = sinf(h[i]);
        }
        q->w = c[0] * c[1] * c[2] + sn[0] * sn[1] * sn[2];
        q->x = c[0] * sn[1] * c[2] + sn[0] * c[1] * sn[2];
        q->y = sn[0] * c[1] * c[2] - c[0] * sn[1] * sn[2];
        q->z = c[0] * c[1] * sn[2] - sn[0] * sn[1] * c[2];
    }
    return 1;
}

/* ---- The level's end, and the hash */

void G64HideFree(void) {
    used = 0;
    frozen = blind = 0;
    namesHidden = 0;
    nameHidden = 0;
    propsMade = propCount = 0;
    memset(watching, 0, sizeof watching);
    memset(disguise, 0, sizeof disguise);
    memset(rawButtons, 0, sizeof rawButtons);
    memset(rawStick, 0, sizeof rawStick);
    stickRead = 0;
    memset(board, 0, sizeof board);
    memset(legend, 0, sizeof legend);
    legendShown = 0;
    memset(propId, 0, sizeof propId);
    memset(propScale, 0, sizeof propScale);
    memset(propLift, 0, sizeof propLift);
    memset(propTurn, 0, sizeof propTurn);
    memset(&garibLook, 0, sizeof garibLook);
    stickTaken = 0;
    ghost = 0;
    memset(ghostFlags, 0, sizeof ghostFlags);
    memset(ghostBallFlags, 0, sizeof ghostBallFlags);
    memset(ghostStand, 0, sizeof ghostStand);
    memset(ghostGround, 0, sizeof ghostGround);
}

/* A float's bits, for the hash. */
static u32 float_bits(f32 f) {
    u32 u;
    memcpy(&u, &f, sizeof u);
    return u;
}

u32 G64HideHash(void) {
    u32 h = 2166136261u;
    s32 i, k;
    if (!used)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(frozen);
    MIX(blind);
    MIX(namesHidden);
    /* Only while one is hidden: the hashes of the runs before this call don't change. */
    if (nameHidden)
        MIX(nameHidden);
    MIX(propCount);
    for (i = 0; i < G64_MAX_PLAYERS; i++) {
        MIX(watching[i]);
        MIX(disguise[i]);
        MIX(rawButtons[i]);
        if (stickRead)
            MIX((u8)rawStick[i][0] | (u32)(u8)rawStick[i][1] << 8);
        MIX(propLift[i]);
        MIX(propTurn[i][0] | (u32)propTurn[i][1] << 16);
        MIX(propTurn[i][2]);
    }
    for (i = 0; i < propCount; i++)
        MIX(propId[i]);
    for (i = 0; i < G64_HIDE_BOARD_LINES; i++)
        for (k = 0; k < G64_HIDE_BOARD_TEXT && board[i][k]; k++)
            MIX((u8)board[i][k]);
    /* The legend counts only once a script set it: the hash of a game without one stays as it was. */
    if (legendShown) {
        MIX(legendShown);
        for (i = 0; i < G64_HIDE_LEGEND_LINES; i++)
            for (k = 0; k < G64_HIDE_LEGEND_TEXT && legend[i][k]; k++)
                MIX((u8)legend[i][k]);
    }
    /* The ghosts count only while there are some: a game without one keeps its hash. */
    if (ghost) {
        MIX(ghost);
        for (i = 0; i < G64_MAX_PLAYERS; i++) {
            if (!((ghost >> i) & 1))
                continue;
            MIX(ghostFlags[i]);
            MIX(ghostBallFlags[i]);
            MIX(float_bits(ghostStand[i]));
            MIX(float_bits(ghostGround[i].x));
            MIX(float_bits(ghostGround[i].y));
            MIX(float_bits(ghostGround[i].z));
        }
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
