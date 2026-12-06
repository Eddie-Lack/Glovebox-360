/* g64coopdx: what the extra game modes' scripts may change in the game (g64chaos.h).
   Every variable here is part of the game's state: the engine's savestates hold the game's statics. G64ChaosHash
   puts them in the hash that machines compare. */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "actor.h"
#include "hand.h"
#include "cheat.h"
#include "collect.h"
#include "controller.h"
#include "g64players.h"
#include "g64scale.h"
#include "g64chaos.h"

extern f32 gravity;

/* ---- The session's seed */

static u32 chaosSeed;

void G64ChaosSetSeed(u32 seed) {
    chaosSeed = seed;
}

u32 G64ChaosSeed(void) {
    return chaosSeed;
}

/* ---- A script's request for the session's scale */

static s32 scaleWanted;
static s32 scaleAsk[3];

static s32 clamp_scale(s32 v) {
    return v < G64_SCALE_MIN ? G64_SCALE_MIN : v > G64_SCALE_MAX ? G64_SCALE_MAX : v;
}

void G64ChaosRequestScale(s32 x, s32 y, s32 z) {
    scaleAsk[0] = clamp_scale(x);
    scaleAsk[1] = clamp_scale(y);
    scaleAsk[2] = clamp_scale(z);
    scaleWanted = 1;
}

s32 G64ChaosScaleRequest(s32 out[3]) {
    if (!scaleWanted)
        return 0;
    out[0] = scaleAsk[0];
    out[1] = scaleAsk[1];
    out[2] = scaleAsk[2];
    return 1;
}

/* ---- Effects */

static s32 lowGravity, reversed, slippery, enemiesTwice;
/* The rows of the game's terrain table (actor.h) and their slip before the slippery floor: a bit for each row
   that changed. */
#define TERRAINS 14
static u32 slipChanged;
static f32 slipBefore[TERRAINS];

void G64ChaosLowGravity(s32 on) {
    on = on != 0;
    if (on == lowGravity)
        return;
    /* As the game's own LOW GRAVITY cheat does it (cheat.c). A halving and a doubling give the same bits back. */
    if (on)
        gravity /= 2.0f;
    else
        gravity *= 2.0f;
    lowGravity = on;
}

void G64ChaosReverseStick(s32 on) {
    reversed = on != 0;
}

s32 G64ChaosReversed(void) {
    return reversed;
}

/* The terrain rows that keep their slip: water (5), death (6), harm (9) and the water's surface (12). */
static s32 keeps_slip(s32 t) {
    return t == 5 || t == 6 || t == 9 || t == 12;
}

void G64ChaosSlippery(s32 on) {
    s32 t;
    f32 ice = 0.0f;
    on = on != 0;
    if (on == slippery)
        return;
    if (on) {
        /* The most slippery ground of the table is the game's ice. Every other ground gets its slip. */
        for (t = 0; t < TERRAINS; t++)
            if (!keeps_slip(t) && terrain[t].slip > ice)
                ice = terrain[t].slip;
        if (ice < 4.0f)
            ice = 4.0f;
        slipChanged = 0;
        for (t = 0; t < TERRAINS; t++) {
            if (keeps_slip(t) || terrain[t].slip >= ice)
                continue;
            slipBefore[t] = terrain[t].slip;
            terrain[t].slip = ice;
            slipChanged |= 1u << t;
        }
    } else {
        for (t = 0; t < TERRAINS; t++)
            if (slipChanged & (1u << t))
                terrain[t].slip = slipBefore[t];
        slipChanged = 0;
    }
    slippery = on;
}

void G64ChaosFastEnemies(s32 on) {
    enemiesTwice = on != 0;
}

s32 G64ChaosEnemiesTwice(void) {
    return enemiesTwice;
}

/* The game's place of player p: its slot, or -1. Slot 0 is the player in the globals. */
static s32 slot_of_player(s32 p) {
    s32 i;
    for (i = 0; i < g64Players && i < G64_MAX_PLAYERS; i++)
        if (g64Member[i] == p)
            return i;
    return -1;
}

/* For the player in the globals: the Hercules spell, as the game's cheat gives it (cheat.c). */
static s32 big_glove(s32 frames) {
    if (player.powerups[HERCULES] || !CheatAllowed(16))
        return 0;
    ActivateCollectable(HERCULES, frames);
    return 1;
}

s32 G64ChaosBigGlove(s32 p, s32 frames) {
    s32 i = slot_of_player(p), r = 0;
    /* A spell waits for the level's opening and every player's glove, as the cheats' spells do (g64cheats.c). */
    if (i < 0 || frames < 1 || !G64PlayersReady())
        return 0;
    if (i == 0) {
        r = big_glove(frames);
    } else if (G64HazardBegin(i)) {
        r = big_glove(frames);
        G64HazardEnd(i);
    }
    return r;
}

Actor *G64PlayerGlove(s32 who);

s32 G64ChaosOnGround(s32 p) {
    Actor *g = G64PlayerGlove(p);
    if (g == NULL || g->obj == NULL)
        return -1;
    return g->obj->onGround != 0;
}

/* For tests (tests/rom/chaos.c): the level's gravity, a terrain row's slip, the stick of the player in the globals
   as the game read it, and enemy k's place (0 when there's no such enemy). */
extern u8 ActiveController;

f32 G64TestGravity(void) {
    return gravity;
}

f32 G64TestSlip(s32 t) {
    return t >= 0 && t < TERRAINS ? terrain[t].slip : 0.0f;
}

s32 G64TestStickY(void) {
    return pad[ActiveController].stickY;
}

s32 G64TestEnemy(s32 k, f32 *x, f32 *y, f32 *z) {
    if (k < 0 || k >= numberOfEnemies)
        return 0;
    *x = enemies[k].actor.pos.x;
    *y = enemies[k].actor.pos.y;
    *z = enemies[k].actor.pos.z;
    return 1;
}

void G64ChaosFrame(void) {
    scaleWanted = 0;
}

u32 G64ChaosHash(void) {
    u32 h = 2166136261u;
    s32 t;
    if (!lowGravity && !reversed && !slippery && !enemiesTwice && !scaleWanted)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(lowGravity | reversed << 1 | slippery << 2 | enemiesTwice << 3 | scaleWanted << 4);
    MIX(slipChanged);
    if (scaleWanted) {
        MIX(scaleAsk[0]);
        MIX(scaleAsk[1]);
        MIX(scaleAsk[2]);
    }
    for (t = 0; t < TERRAINS; t++)
        if (slipChanged & (1u << t)) {
            u32 bits;
            memcpy(&bits, &slipBefore[t], sizeof bits);
            MIX(bits);
        }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
