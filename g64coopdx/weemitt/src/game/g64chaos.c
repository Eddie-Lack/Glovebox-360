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
#include "g64cheats.h"
#include "g64custom.h"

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

extern s32 cheatActivated;
extern s32 frameCount;

static s32 reversed, slippery;
/* The rows of the game's terrain table (actor.h) and their slip before the slippery floor: a bit for each row
   that changed. */
#define TERRAINS 14
static u32 slipChanged;
static f32 slipBefore[TERRAINS];

/* A 32-bit mix of three numbers, the same on every machine. */
static u32 mix3(u32 a, u32 b, u32 c) {
    u32 h = a ^ (b * 0x9E3779B1u) ^ (c * 0x85EBCA77u);
    h = (h ^ (h >> 16)) * 0x7FEB352Du;
    h = (h ^ (h >> 15)) * 0x846CA68Bu;
    return h ^ (h >> 16);
}

/* ---- Gravity */

/* The percent that is on (0: the level's own), the level's own gravity, and the value set here. A puzzle that sets
   the gravity changes it from the value set here: that value becomes the level's own. */
static s32 gravityPct;
static f32 gravityOwn, gravityMine;
/* The script's own percent (G64ChaosGravity), 100 without one. gravityPct is what the gravity has now: the script's
   percent times the custom option's (g64custom.c), or 0 for the level's own gravity. */
static s32 gravityChaos = 100;

/* A script's percents are powers of two only. The level's own value comes back from gravityOwn, not by a division. */
static s32 chaos_pct(s32 pct) {
    return pct == 25 || pct == 50 || pct == 200 || pct == 400 ? pct : 100;
}

static f32 gravity_factor(s32 pct) {
    return pct == 100 ? 1.0f : (f32)pct / 100.0f;
}

/* The percent the gravity should have now: the script's times the custom option's, 25 to 400. */
static s32 gravity_wanted(void) {
    s32 pct = gravityChaos * G64CustomGravity() / 100;
    return pct < 25 ? 25 : pct > 400 ? 400 : pct;
}

static void gravity_apply(s32 pct) {
    if (pct == 100) {
        if (gravityPct && gravity == gravityMine)
            gravity = gravityOwn;
        gravityPct = 0;
        return;
    }
    if (!gravityPct)
        gravityOwn = gravity;
    gravityPct = pct;
    gravity = gravityOwn * gravity_factor(pct);
    gravityMine = gravity;
}

void G64ChaosGravity(s32 pct) {
    gravityChaos = chaos_pct(pct);
    gravity_apply(gravity_wanted());
}

void G64ChaosLowGravity(s32 on) {
    G64ChaosGravity(on ? 50 : 100);
}

static void gravity_follow(void) {
    s32 want = gravity_wanted();
    if (want != (gravityPct ? gravityPct : 100)) {
        gravity_apply(want);
        return;
    }
    if (gravityPct && gravity != gravityMine) {
        gravityOwn = gravity;
        gravity = gravityOwn * gravity_factor(gravityPct);
        gravityMine = gravity;
    }
}

void G64ChaosReverseStick(s32 on) {
    reversed = on != 0;
}

s32 G64ChaosReversed(void) {
    return reversed || G64CustomReversed();
}

/* The terrain rows that keep their slip: water (5), death (6), harm (9) and the water's surface (12). */
static s32 keeps_slip(s32 t) {
    return t == 5 || t == 6 || t == 9 || t == 12;
}

/* The script's own slippery floor. The floor is slippery while it or the custom option is on (slip_apply). */
static s32 slipChaos;

static void slip_apply(s32 on) {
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

void G64ChaosSlippery(s32 on) {
    slipChaos = on != 0;
    slip_apply(slipChaos || G64CustomSlippery());
}

/* ---- Enemies */

static s32 enemyKind, enemyTick;

void G64ChaosEnemySpeed(s32 kind) {
    enemyKind = kind > 0 && kind < G64_CHAOS_ENEMIES_KINDS ? kind : 0;
    enemyTick = 0;
}

void G64ChaosFastEnemies(s32 on) {
    G64ChaosEnemySpeed(on ? G64_CHAOS_ENEMIES_FAST : G64_CHAOS_ENEMIES_NORMAL);
}

s32 G64ChaosEnemiesTwice(void) {
    return enemyKind == G64_CHAOS_ENEMIES_FAST;
}

s32 G64ChaosEnemyRuns(void) {
    switch (enemyKind ? enemyKind : G64CustomEnemyKind()) {
        case G64_CHAOS_ENEMIES_FROZEN:
            return 0;
        case G64_CHAOS_ENEMIES_SLOW:
            return (enemyTick++ & 1) == 0;
        case G64_CHAOS_ENEMIES_FAST:
            return 2;
        case G64_CHAOS_ENEMIES_HYPER:
            return 3;
    }
    return 1;
}

/* ---- Moves and hurts */

/* Each kind's percent, or 0 for the game's own. */
static s32 movePct[3];
static s32 noHurt;

static s32 clamp_pct(s32 v) {
    if (v == 100)
        return 0;
    return v < 25 ? 25 : v > 200 ? 200 : v;
}

void G64ChaosMoveScale(s32 speed, s32 jump, s32 ball) {
    movePct[0] = clamp_pct(speed);
    movePct[1] = clamp_pct(jump);
    movePct[2] = clamp_pct(ball);
}

s32 G64ChaosMovePercent(s32 kind) {
    s32 pct, c;
    if (kind < 0 || kind >= 3)
        return 100;
    /* The script's percent times the custom option's (g64custom.c). */
    pct = movePct[kind] ? movePct[kind] : 100;
    c = G64CustomMovePercent(kind);
    if (c != 100)
        pct = pct * c / 100;
    return pct < 10 ? 10 : pct;
}

void G64ChaosNoHurt(s32 on) {
    noHurt = on != 0;
}

s32 G64ChaosNoHurtNow(void) {
    return noHurt || G64CustomNoHurt();
}

/* ---- Cheats */

/* The cheats that this file turned on, a bit for each. */
static u32 chaosCheats;

static s32 cheat_kind(s32 num) {
    return num == 9 || num == 10 || num == 13;
}

void G64ChaosCheat(s32 num, s32 on) {
    u32 bit;
    if (!cheat_kind(num))
        return;
    bit = 1u << num;
    if (on) {
        if ((u32)cheatActivated & bit)
            return;
        G64CheatQuiet(num, 1);
        if ((u32)cheatActivated & bit)
            chaosCheats |= bit;
    } else if (chaosCheats & bit) {
        G64CheatQuiet(num, 0);
        chaosCheats &= ~bit;
    }
}

/* ---- Input */

#define LAG 10
#define B_A 0x8000
#define B_B 0x4000
#define B_Z 0x2000
#define B_DU 0x0800
#define B_DD 0x0400
#define B_DL 0x0200
#define B_DR 0x0100
#define B_R 0x0010
#define B_CL 0x0002
#define B_CR 0x0001
#define B_DPAD (B_DU | B_DD | B_DL | B_DR)
/* Start, and the two bits the client uses for itself (a pause menu's choice): no input effect touches them. */
#define B_KEEP 0x10C0

static s32 inputKind, inputTick;
static u16 lagButtons[G64_MAX_PLAYERS][LAG];
static s8 lagX[G64_MAX_PLAYERS][LAG], lagY[G64_MAX_PLAYERS][LAG];
static u8 stickyLeft[G64_MAX_PLAYERS][16];

void G64ChaosInput(s32 kind) {
    if (kind < 0 || kind >= G64_CHAOS_INPUT_KINDS)
        kind = 0;
    if (kind == inputKind)
        return;
    inputKind = kind;
    inputTick = 0;
    memset(lagButtons, 0, sizeof lagButtons);
    memset(lagX, 0, sizeof lagX);
    memset(lagY, 0, sizeof lagY);
    memset(stickyLeft, 0, sizeof stickyLeft);
}

s32 G64ChaosInputKind(void) {
    return inputKind;
}

/* The input change now: the script's, or else the custom option's (g64custom.c), which keeps no state. */
static s32 input_now(void) {
    return inputKind ? inputKind : G64CustomInputKind();
}

s32 G64ChaosInputBegin(void) {
    if (!input_now())
        return G64CustomMirror();
    if (inputKind)
        inputTick++;
    return 1;
}

/* Red Light, Green Light: 50 frames green, then 30 red. */
s32 G64ChaosRedLight(void) {
    return inputKind == G64_CHAOS_INPUT_RED_LIGHT && inputTick % 80 >= 50;
}

static u16 swap_bits(u16 v, u16 a, u16 b) {
    u16 r = v & ~(a | b);
    if (v & a)
        r |= b;
    if (v & b)
        r |= a;
    return r;
}

/* The d-pad as a stick, as ReadController makes it when the stick is at rest (controller.c). */
static void dpad_stick(u16 *v, s32 *x, s32 *y) {
    if (*x >= -5 && *x <= 5 && *y >= -5 && *y <= 5 && (*v & B_DPAD)) {
        *x = (*v & B_DL) ? -84 : (*v & B_DR) ? 84 : 0;
        *y = (*v & B_DD) ? -84 : (*v & B_DU) ? 84 : 0;
    }
    *v &= ~B_DPAD;
}

/* cos and sin of k sixteenths of a turn, times 1024. */
static const s16 cos16[16] = {1024, 946, 724, 392, 0, -392, -724, -946, -1024, -946, -724, -392, 0, 392, 724, 946};

static s32 clamp_stick(s32 v) {
    return v < -84 ? -84 : v > 84 ? 84 : v;
}

void G64ChaosGameInput(s32 p, u16 *buttons, s8 *stickX, s8 *stickY) {
    u16 v = *buttons, keep = *buttons & B_KEEP;
    s32 x = *stickX, y = *stickY, i, t;
    u32 r;
    if (p < 0 || p >= G64_MAX_PLAYERS)
        return;
    r = mix3(chaosSeed, (u32)inputTick * 16u + (u32)p, (u32)inputKind);
    switch (input_now()) {
        case G64_CHAOS_INPUT_SWAP_AB:
            v = swap_bits(v, B_A, B_B);
            break;
        case G64_CHAOS_INPUT_SWAP_BZ:
            v = swap_bits(v, B_B, B_Z);
            break;
        case G64_CHAOS_INPUT_INVERT_X:
            x = -x;
            v = swap_bits(v, B_DL, B_DR);
            break;
        case G64_CHAOS_INPUT_INVERT_Y:
            y = -y;
            v = swap_bits(v, B_DU, B_DD);
            break;
        case G64_CHAOS_INPUT_SIDEWAYS: {
            /* Up is right, right is down, down is left, left is up. */
            u16 d = v & B_DPAD;
            t = x;
            x = y;
            y = -t;
            v &= ~B_DPAD;
            if (d & B_DU)
                v |= B_DR;
            if (d & B_DR)
                v |= B_DD;
            if (d & B_DD)
                v |= B_DL;
            if (d & B_DL)
                v |= B_DU;
            break;
        }
        case G64_CHAOS_INPUT_DRIFT: {
            /* A push of 30 toward one of eight directions that the session's seed picks. */
            static const s8 dx[8] = {0, 21, 30, 21, 0, -21, -30, -21};
            static const s8 dy[8] = {30, 21, 0, -21, -30, -21, 0, 21};
            dpad_stick(&v, &x, &y);
            x += dx[chaosSeed % 8];
            y += dy[chaosSeed % 8];
            break;
        }
        case G64_CHAOS_INPUT_LAG:
            /* The input of LAG frames before. */
            i = inputTick % LAG;
            {
                u16 b = lagButtons[p][i];
                s32 ox = lagX[p][i], oy = lagY[p][i];
                lagButtons[p][i] = v;
                lagX[p][i] = (s8)x;
                lagY[p][i] = (s8)y;
                v = b;
                x = ox;
                y = oy;
            }
            break;
        case G64_CHAOS_INPUT_GHOST: {
            static const u16 ghost[6] = {B_A, B_B, B_Z, B_R, B_CL, B_CR};
            if (r % 8 == 0)
                v |= ghost[(r >> 8) % 6];
            break;
        }
        case G64_CHAOS_INPUT_NO_A:
            v &= ~B_A;
            break;
        case G64_CHAOS_INPUT_NO_B:
            v &= ~B_B;
            break;
        case G64_CHAOS_INPUT_HICCUPS:
            if (r % 20 == 0)
                v |= B_A;
            break;
        case G64_CHAOS_INPUT_TIPTOE:
            dpad_stick(&v, &x, &y);
            x /= 3;
            y /= 3;
            break;
        case G64_CHAOS_INPUT_FULL:
            dpad_stick(&v, &x, &y);
            t = x < 0 ? -x : x;
            i = y < 0 ? -y : y;
            if (i > t)
                t = i;
            if (t > 8) {
                x = x * 84 / t;
                y = y * 84 / t;
            }
            break;
        case G64_CHAOS_INPUT_DPAD:
            x = y = 0;
            break;
        case G64_CHAOS_INPUT_NO_C:
            v &= ~0x000F;
            break;
        case G64_CHAOS_INPUT_SPIN: {
            /* The stick turns a sixteenth of a turn every 5 frames. */
            s32 k = (inputTick / 5) % 16, c = cos16[k], s = cos16[(k + 12) % 16];
            dpad_stick(&v, &x, &y);
            t = (x * c - y * s) / 1024;
            y = (x * s + y * c) / 1024;
            x = t;
            break;
        }
        case G64_CHAOS_INPUT_AUTO_RUN:
            dpad_stick(&v, &x, &y);
            if (x >= -5 && x <= 5 && y >= -5 && y <= 5)
                y = 84;
            break;
        case G64_CHAOS_INPUT_STICKY:
            /* A button stays held for 15 frames after its release. */
            for (i = 0; i < 16; i++) {
                u16 bit = (u16)(1u << i);
                if (bit & B_KEEP)
                    continue;
                if (v & bit)
                    stickyLeft[p][i] = 15;
                else if (stickyLeft[p][i]) {
                    stickyLeft[p][i]--;
                    v |= bit;
                }
            }
            break;
        case G64_CHAOS_INPUT_SHUFFLE:
            /* A is B, B is Z and Z is A. */
            v = (u16)((v & ~(B_A | B_B | B_Z)) | ((v & B_A) ? B_B : 0) | ((v & B_B) ? B_Z : 0) |
                      ((v & B_Z) ? B_A : 0));
            break;
        case G64_CHAOS_INPUT_STUTTER:
            /* Two frames of every six get no input. */
            if (inputTick % 6 >= 4) {
                v = 0;
                x = y = 0;
            }
            break;
        case G64_CHAOS_INPUT_BUNNY:
            /* A held is pressed again every 4 frames. */
            if (inputTick & 2)
                v &= ~B_A;
            break;
        case G64_CHAOS_INPUT_EIGHT: {
            s32 ex, ey;
            dpad_stick(&v, &x, &y);
            ex = x > 20 ? 1 : x < -20 ? -1 : 0;
            ey = y > 20 ? 1 : y < -20 ? -1 : 0;
            x = ex * (ey ? 60 : 84);
            y = ey * (ex ? 60 : 84);
            break;
        }
        case G64_CHAOS_INPUT_RED_LIGHT:
            if (G64ChaosRedLight()) {
                v = 0;
                x = y = 0;
            }
            break;
        case G64_CHAOS_INPUT_NO_Z:
            /* Z is the script's own button (game.buttons still reads it): no cartwheel, no dive, no ball let go. */
            v &= ~B_Z;
            break;
    }
    /* The custom option MIRROR WORLD (g64custom.c) flips the picture: left and right of the stick, the d-pad and the C
       buttons change places with it. */
    if (G64CustomMirror()) {
        x = -x;
        v = swap_bits(v, B_DL, B_DR);
        v = swap_bits(v, B_CL, B_CR);
    }
    *buttons = (u16)((v & ~B_KEEP) | keep);
    *stickX = (s8)clamp_stick(x);
    *stickY = (s8)clamp_stick(y);
}

/* ---- What every machine draws */

static s32 viewKind;
static u32 viewColor;

void G64ChaosSetView(s32 kind, u32 rgb) {
    viewKind = kind > 0 && kind < G64_CHAOS_VIEW_KINDS ? kind : 0;
    viewColor = viewKind == G64_CHAOS_VIEW_TINT ? rgb & 0xFFFFFF : 0;
}

/* The script's view, or else the custom option CAMERA's (g64custom.c). */
s32 G64ChaosViewKind(void) {
    return viewKind ? viewKind : G64CustomViewKind();
}

u32 G64ChaosViewColor(void) {
    return viewColor;
}

s32 G64ChaosMirror(void) {
    return viewKind == G64_CHAOS_VIEW_MIRROR || G64CustomMirror();
}

/* 1 when the game's draw changes the sizes of gloves, balls or enemies (G64ChaosDrawScale): a script's draw kind, or
   the custom options GLOVE LOOK and ENEMY LOOK. */
s32 G64ChaosDrawsActors(void) {
    return viewKind >= G64_CHAOS_VIEW_DRAWN || G64CustomGloveLook() || G64CustomEnemyLook();
}

/* 1 for an enemy's own actor. */
static s32 is_enemy(Actor *a) {
    s32 k;
    if (a->state == NULL)
        return 0;
    k = a->state->index;
    return k >= 0 && k < numberOfEnemies && &enemies[k].actor == a;
}

/* One draw kind's sizes for an actor that is a glove, a ball or an enemy. */
static void draw_scale(s32 kind, s32 glove, s32 ball, s32 enemy, f32 *xzOut, f32 *hOut) {
    f32 xz = 1.0f, h = 1.0f;
    switch (kind) {
        case G64_CHAOS_VIEW_TINY_GLOVES:
            if (glove)
                xz = h = 0.5f;
            break;
        case G64_CHAOS_VIEW_HUGE_GLOVES:
            if (glove)
                xz = h = 1.8f;
            break;
        case G64_CHAOS_VIEW_FLAT_GLOVES:
            if (glove) {
                xz = 1.3f;
                h = 0.35f;
            }
            break;
        case G64_CHAOS_VIEW_LONG_GLOVES:
            if (glove) {
                xz = 0.7f;
                h = 2.0f;
            }
            break;
        case G64_CHAOS_VIEW_TINY_BALLS:
            if (ball)
                xz = h = 0.5f;
            break;
        case G64_CHAOS_VIEW_NO_GLOVES:
            if (glove)
                xz = h = 0.0f;
            break;
        case G64_CHAOS_VIEW_GIANT_ENEMIES:
            if (enemy)
                xz = h = 2.0f;
            break;
        case G64_CHAOS_VIEW_TINY_ENEMIES:
            if (enemy)
                xz = h = 0.5f;
            break;
        case G64_CHAOS_VIEW_NO_ENEMIES:
            if (enemy)
                xz = h = 0.0f;
            break;
        case G64_CHAOS_VIEW_FLAT_ENEMIES:
            if (enemy) {
                xz = 1.4f;
                h = 0.3f;
            }
            break;
        case G64_CHAOS_VIEW_WOBBLY:
            if (glove) {
                /* A triangle wave of 20 frames: tall and thin, then short and wide. */
                s32 t = frameCount % 20, w = t < 10 ? t : 20 - t;
                h = 0.75f + 0.05f * (f32)w;
                xz = 1.25f - 0.05f * (f32)w;
            }
            break;
    }
    *xzOut = xz;
    *hOut = h;
}

void G64ChaosDrawScale(struct Actor *actor, f32 *x, f32 *y, f32 *z) {
    Actor *a = (Actor *)actor;
    s32 isBall = 0, glove, ball, enemy;
    f32 xz = 1.0f, h = 1.0f, xz2 = 1.0f, h2 = 1.0f;
    *x = *y = *z = 1.0f;
    if (!G64ChaosDrawsActors() || a == NULL)
        return;
    glove = G64ActorOwner(a, &isBall) >= 0;
    ball = glove && isBall;
    glove = glove && !isBall;
    enemy = !glove && !ball && is_enemy(a);
    if (viewKind >= G64_CHAOS_VIEW_DRAWN) {
        draw_scale(viewKind, glove, ball, enemy, &xz, &h);
    } else {
        /* The custom options: the gloves' look and the enemies' look at once. */
        draw_scale(G64CustomGloveLook(), glove, ball, enemy, &xz, &h);
        draw_scale(G64CustomEnemyLook(), glove, ball, enemy, &xz2, &h2);
        xz *= xz2;
        h *= h2;
    }
    *x = *z = xz;
    *y = h;
}

u32 G64ChaosTint(struct Actor *actor) {
    s32 isBall, p, hue, f;
    u32 r, g, b;
    if ((viewKind ? viewKind : G64CustomGloveLook()) != G64_CHAOS_VIEW_RAINBOW || actor == NULL)
        return 0;
    p = G64ActorOwner(actor, &isBall);
    if (p < 0)
        return 0;
    /* A wheel of 768 steps: red to green to blue and back to red. */
    hue = (frameCount * 12 + p * 96 + isBall * 384) % 768;
    f = hue % 256;
    if (hue < 256) {
        r = 255 - f;
        g = f;
        b = 0;
    } else if (hue < 512) {
        r = 0;
        g = 255 - f;
        b = f;
    } else {
        r = f;
        g = 0;
        b = 255 - f;
    }
    return (r << 16 | g << 8 | b) | 0x010101;
}

/* The game's place of player p: its slot, or -1. Slot 0 is the player in the globals. */
static s32 slot_of_player(s32 p) {
    s32 i;
    for (i = 0; i < g64Players && i < G64_MAX_PLAYERS; i++)
        if (g64Member[i] == p)
            return i;
    return -1;
}

/* Each spell's pick-up and its cheat in the game's list (cheat.c). */
static const s8 spellPickup[G64_CHAOS_SPELLS] = {HERCULES, SPEEDUP, FROGGY, BOOMERANGBALL, VANISHBALL};
static const s8 spellCheat[G64_CHAOS_SPELLS] = {16, 17, 15, 18, 19};

/* For the player in the globals: a spell, as the game's cheat gives it (cheat.c), or its end with 0 frames. */
static s32 spell_here(s32 kind, s32 frames) {
    s32 t = spellPickup[kind];
    if (frames == 0) {
        if (player.powerups[t]) {
            /* The cheat ends the speed spell this way: it runs out in the next frame. */
            if (t == SPEEDUP)
                player.powerups[t] = 1;
            else
                DeactivateCollectable(t);
        }
        return 0;
    }
    if (player.powerups[t] || !CheatAllowed(spellCheat[kind]))
        return 0;
    ActivateCollectable(t, frames);
    return 1;
}

s32 G64ChaosSpell(s32 p, s32 kind, s32 frames) {
    s32 i = slot_of_player(p), r = 0;
    /* A spell waits for the level's opening and every player's glove, as the cheats' spells do (g64cheats.c). */
    if (i < 0 || kind < 0 || kind >= G64_CHAOS_SPELLS || frames < 0 || !G64PlayersReady())
        return 0;
    if (i == 0) {
        r = spell_here(kind, frames);
    } else if (G64HazardBegin(i)) {
        r = spell_here(kind, frames);
        G64HazardEnd(i);
    }
    return r;
}

s32 G64ChaosBigGlove(s32 p, s32 frames) {
    return frames < 1 ? 0 : G64ChaosSpell(p, G64_CHAOS_SPELL_HERCULES, frames);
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
    gravity_follow();
    /* The custom option SLIPPERY FLOOR, from the frame the game is built in. */
    slip_apply(slipChaos || G64CustomSlippery());
}

void G64ChaosClear(void) {
    s32 num;
    G64ChaosGravity(100);
    reversed = 0;
    G64ChaosSlippery(0);
    G64ChaosEnemySpeed(0);
    G64ChaosMoveScale(100, 100, 100);
    noHurt = 0;
    G64ChaosInput(0);
    G64ChaosSetView(0, 0);
    for (num = 0; num < 32; num++)
        if (chaosCheats & (1u << num))
            G64ChaosCheat(num, 0);
}

u32 G64ChaosHash(void) {
    u32 h = 2166136261u, bits;
    s32 t, p;
    if (gravityChaos == 100 && !gravityPct && !reversed && !slippery && !enemyKind && !scaleWanted && !movePct[0] && !movePct[1] &&
        !movePct[2] && !noHurt && !chaosCheats && !inputKind && !viewKind)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(reversed | slippery << 2 | scaleWanted << 4 | noHurt << 5 | slipChaos << 6);
    MIX(gravityChaos);
    MIX(gravityPct);
    memcpy(&bits, &gravityOwn, sizeof bits);
    MIX(bits);
    memcpy(&bits, &gravityMine, sizeof bits);
    MIX(bits);
    MIX(enemyKind);
    MIX(enemyTick);
    MIX(movePct[0]);
    MIX(movePct[1]);
    MIX(movePct[2]);
    MIX(chaosCheats);
    MIX(inputKind);
    MIX(inputTick);
    MIX(viewKind);
    MIX(viewColor);
    MIX(slipChanged);
    if (inputKind == G64_CHAOS_INPUT_LAG)
        for (p = 0; p < G64_MAX_PLAYERS; p++)
            for (t = 0; t < LAG; t++)
                MIX(lagButtons[p][t] | (u8)lagX[p][t] << 16 | (u32)(u8)lagY[p][t] << 24);
    if (inputKind == G64_CHAOS_INPUT_STICKY)
        for (p = 0; p < G64_MAX_PLAYERS; p++)
            for (t = 0; t < 16; t++)
                MIX(stickyLeft[p][t]);
    if (scaleWanted) {
        MIX(scaleAsk[0]);
        MIX(scaleAsk[1]);
        MIX(scaleAsk[2]);
    }
    for (t = 0; t < TERRAINS; t++)
        if (slipChanged & (1u << t)) {
            memcpy(&bits, &slipBefore[t], sizeof bits);
            MIX(bits);
        }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
