/* g64coopdx: what the extra game-mode packs' scripts may change in the game (g64rules.h): lines between players'
   gloves, a pulsing color on a player's ball, balls that gloves can't let go of, checkpoints that take no touch, a push
   on a glove, and a life taken. The scripts that use them are the packs in packs-extra/ of the repository around this
   copy of weemitt.

   Everything here is part of the game's state. The variables below are saved with the game's other variables, and
   G64RulesHash puts them in the hash that machines compare. The lines' vertices are on the game's heap. The lines'
   ends for the picture (lineFrom, lineTo) come from the gloves once a frame and change nothing in the game. */
PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "game.h"
#include "jalloc.h"
#include "hand.h"
#include "ball.h"
#include "camera.h"
#include "maths.h"
#include "display.h"
#include "actor.h"
#include "debris.h"
#include "sound.h"
#include "spell.h"
#include "../port/soundtable.h"
#include "g64players.h"
#include "g64rules.h"
#include "g64custom.h"

extern s32 frameCount;
extern Actor camera;
extern Vec3 zero;
extern Debris debris[120];
extern SpriteAnim debrisAnimation[];
s32 G64PlayerPosition(s32 player, f32 *x, f32 *y, f32 *z);
s32 G64ActorOwner(Actor *a, s32 *isBall);
s32 G64RulesPlayerIn(s32 who);
s32 G64GlobalsPlayer(void);
void G64RulesPlayerOut(s32 slot);

/* ---- Lines */

/* Each line's two players plus 1 (0: no line) and its color. */
static s8 lineA[G64_RULE_LINES], lineB[G64_RULE_LINES];
static u32 lineColor[G64_RULE_LINES];
/* Where each line's ends are for the picture, and whether it shows. */
static Vec3 lineFrom[G64_RULE_LINES], lineTo[G64_RULE_LINES];
static u8 lineShown[G64_RULE_LINES];
/* A strip of four vertices from (0, -1) to (1, 1), on the level's heap: a matrix stretches it between the ends. It is
   made in the game's step, when a script first sets a line in a level, and never changes. */
static PTR32(Vtx) lineVtx;

static void make_line(void) {
    Vtx *v = (Vtx *)JallocAlloc(sizeof(Vtx) * 4, 1, "G64Line");
    s32 i;
    if (v == NULL)
        return;
    for (i = 0; i < 4; i++) {
        v[i].v.ob[0] = (s16)(i & 1);
        v[i].v.ob[1] = (s16)(i < 2 ? -1 : 1);
        v[i].v.ob[2] = 0;
        v[i].v.flag = 0;
        v[i].v.tc[0] = 0;
        v[i].v.tc[1] = 0;
        v[i].v.cn[0] = 0xFF;
        v[i].v.cn[1] = 0xFF;
        v[i].v.cn[2] = 0xFF;
        v[i].v.cn[3] = 0xFF;
    }
    lineVtx = v;
}

void G64RulesSetLine(s32 k, s32 a, s32 b, u32 rgb) {
    if (k < 0 || k >= G64_RULE_LINES || a < 0 || a >= G64_MAX_PLAYERS || b < 0 || b >= G64_MAX_PLAYERS)
        return;
    lineA[k] = (s8)(a + 1);
    lineB[k] = (s8)(b + 1);
    lineColor[k] = rgb & 0xFFFFFF;
    if (lineVtx == NULL)
        make_line();
}

void G64RulesRemoveLine(s32 k) {
    if (k < 0 || k >= G64_RULE_LINES)
        return;
    lineA[k] = lineB[k] = 0;
    lineColor[k] = 0;
    lineShown[k] = 0;
}

/* After the players' proxies, in the game's own frame and in a view. */
void G64RulesProxies(void) {
    s32 k;
    for (k = 0; k < G64_RULE_LINES; k++) {
        Vec3 *f = &lineFrom[k], *t = &lineTo[k];
        lineShown[k] = lineA[k] != 0 && G64PlayerPosition(lineA[k] - 1, &f->x, &f->y, &f->z) &&
                       G64PlayerPosition(lineB[k] - 1, &t->x, &t->y, &t->z);
    }
}

/* Half the line's width in the level's units. */
#define LINE_HALF 1.6f

/* Drawn with the world's translucent things, after a script's surface. Each line is a flat strip that faces the
   camera: its matrix takes x along the line and y across it, square to the line and to the way the camera looks. */
void G64RulesDraw(void) {
    Vtx *v = lineVtx;
    s32 k, set = 0;
    for (k = 0; k < G64_RULE_LINES; k++) {
        Matrix m;
        Mtx *mtx;
        Vec3 d, look, side;
        f32 len;
        u32 c;
        if (!lineShown[k] || v == NULL)
            continue;
        d.x = lineTo[k].x - lineFrom[k].x;
        d.y = lineTo[k].y - lineFrom[k].y;
        d.z = lineTo[k].z - lineFrom[k].z;
        look.x = (lineFrom[k].x + lineTo[k].x) * 0.5f - camera.pos.x;
        look.y = (lineFrom[k].y + lineTo[k].y) * 0.5f - camera.pos.y;
        look.z = (lineFrom[k].z + lineTo[k].z) * 0.5f - camera.pos.z;
        side.x = d.y * look.z - d.z * look.y;
        side.y = d.z * look.x - d.x * look.z;
        side.z = d.x * look.y - d.y * look.x;
        len = sqrtf(side.x * side.x + side.y * side.y + side.z * side.z);
        if (len < 0.001f)
            continue;
        if (!set) {
            set = 1;
            gDPPipeSync(glistp++);
            gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN | G_CULL_BOTH);
            gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH);
            if (fog.on) {
                gDPSetRenderMode(glistp++, G_RM_FOG_SHADE_A, G_RM_ZB_CLD_SURF2);
                gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0,
                                  COMBINED);
            } else {
                gDPSetRenderMode(glistp++, G_RM_ZB_CLD_SURF, G_RM_ZB_CLD_SURF2);
                gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, SHADE, 0, PRIMITIVE, 0, 0, 0,
                                  0, PRIMITIVE);
            }
        }
        c = lineColor[k];
        gDPSetPrimColor(glistp++, 0, 0, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 230);
        side.x *= LINE_HALF / len;
        side.y *= LINE_HALF / len;
        side.z *= LINE_HALF / len;
        m.m[0][0] = d.x, m.m[0][1] = d.y, m.m[0][2] = d.z, m.m[0][3] = 0.0f;
        m.m[1][0] = side.x, m.m[1][1] = side.y, m.m[1][2] = side.z, m.m[1][3] = 0.0f;
        m.m[2][0] = 0.0f, m.m[2][1] = 0.0f, m.m[2][2] = 1.0f, m.m[2][3] = 0.0f;
        m.m[3][0] = lineFrom[k].x, m.m[3][1] = lineFrom[k].y, m.m[3][2] = lineFrom[k].z, m.m[3][3] = 1.0f;
        mtx = NextObjectMtx();
        guMtxF2L(m.m, mtx);
        gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
        gSPVertex(glistp++, v, 4, 0);
        gSP2Triangles(glistp++, 0, 2, 1, 0, 1, 2, 3, 0);
        gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
    }
    if (set)
        gDPPipeSync(glistp++);
}

/* For tests: 1 and the ends of line k when it shows. */
s32 G64TestRuleLine(s32 k, f32 *ends) {
    if (k < 0 || k >= G64_RULE_LINES || !lineShown[k])
        return 0;
    ends[0] = lineFrom[k].x, ends[1] = lineFrom[k].y, ends[2] = lineFrom[k].z;
    ends[3] = lineTo[k].x, ends[4] = lineTo[k].y, ends[5] = lineTo[k].z;
    return 1;
}

/* ---- Balls' colors */

static u32 ballTint[G64_MAX_PLAYERS];

void G64RulesTintBall(s32 p, u32 rgb) {
    if (p < 0 || p >= G64_MAX_PLAYERS)
        return;
    ballTint[p] = rgb & 0xFFFFFF;
}

/* The color goes from itself to half of it and back, once a second. */
u32 G64RulesTint(Actor *a) {
    s32 p, isBall, pulse, ch, i;
    u32 c, out = 0;
    p = G64ActorOwner(a, &isBall);
    if (p < 0 || !isBall || ballTint[p] == 0)
        return 0;
    c = ballTint[p];
    pulse = frameCount % 20;
    pulse = pulse < 10 ? pulse : 20 - pulse;
    for (i = 0; i < 3; i++) {
        ch = (s32)((c >> (i * 8)) & 0xFF);
        ch = ch - ch * pulse / 20;
        out |= (u32)ch << (i * 8);
    }
    return out ? out : 0x010101;
}

/* ---- The ball kept, the checkpoints off */

static s32 keepBall;
static s32 noCheckpoints;

void G64RulesKeepBall(s32 on) {
    keepBall = on != 0;
}

void G64RulesCheckpoints(s32 on) {
    noCheckpoints = on == 0;
}

/* The hand's own moves that let go of the ball: Z's release, B's throw, A's whack on the ground and in the air. A drop
   that the game makes (an enemy, deep water, a teleport) isn't one of them. */
s32 G64RulesBlocks(s32 action) {
    /* The script's rule, or the custom option KEEP BALL (g64custom.c). */
    if (!keepBall && !G64CustomKeepBall())
        return 0;
    return action == HAND_RELEASE || action == HAND_THROWAIM || action == HAND_PREWHACK ||
           action == HAND_AIRBOURNEWHACK;
}

s32 G64RulesNoCheckpoints(void) {
    return noCheckpoints || G64CustomNoCheckpoints();
}

/* ---- The pause menu's rows */

static u32 pauseHidden;

void G64RulesPauseRow(s32 row, s32 on) {
    if (row != G64_RULE_PAUSE_CHECKPOINT && row != G64_RULE_PAUSE_HUB)
        return;
    if (on)
        pauseHidden &= ~(u32)row;
    else
        pauseHidden |= (u32)row;
}

u32 G64RulesPauseHidden(void) {
    return pauseHidden;
}

/* ---- Mr Tip's hats, the session's next level */

static s32 noTips;
static s32 nextLevel; /* the level plus 1, or 0 */

void G64TipsClose(void);

void G64RulesTips(s32 on) {
    noTips = on == 0;
    if (noTips)
        G64TipsClose();
}

s32 G64RulesNoTips(void) {
    return noTips;
}

void G64RulesRequestLevel(s32 level) {
    if (level >= 0 && level < NUM_LEVELS)
        nextLevel = level + 1;
}

s32 G64RulesLevelRequest(void) {
    return nextLevel - 1;
}

/* ---- Effects and sounds */

/* 1 when the level's banks have the pictures of this kind of debris. AddDebris takes the next kind's pictures for
   one without its own. */
static s32 debris_ready(s32 type) {
    return debrisAnimation[type].frames != NULL && debrisAnimation[type].frames->textures != NULL &&
           debrisAnimation[type].frames->count > 0;
}

static s32 debris_free(void) {
    s32 i, n = 0;
    for (i = 0; i < 120; i++)
        n += !debris[i].active;
    return n;
}

s32 G64RulesEffect(s32 kind, f32 x, f32 y, f32 z) {
    static const s16 needs[G64_EFFECTS][2] = {{POPA, POPB}, {STAR, STAR}, {SPLASH, SPLASH},
                                             {FAIRY, FAIRY}, {PUFF, PUFF}, {GLOW, FAIRY_HALF}};
    Vec3 at, was = camera.pos;
    s32 i, room;
    if (kind < 0 || kind >= G64_EFFECTS || !GameBeingPlayed() || !debris_ready(needs[kind][0]) ||
        !debris_ready(needs[kind][1]))
        return 0;
    room = debris_free();
    if (room < 2)
        return 0;
    at.x = x, at.y = y, at.z = z;
    /* AddDebris leaves out what is far from the camera in the globals, which is one player's. The others may be near:
       the camera stands beside the place while the effect is made. */
    camera.pos.x = x, camera.pos.y = y + 40.0f, camera.pos.z = z + 100.0f;
    switch (kind) {
        case G64_EFFECT_EXPLOSION:
            AddDebris(POPA, &at, &zero, NULL, NULL);
            AddDebris(POPB, &at, &zero, NULL, NULL);
            CreateDustCircleScaled(&at, 4, 0.0f, 5.0f);
            PlaySample(106, &at, 100, 128);
            break;
        case G64_EFFECT_STARS:
            CreateStarCircle(&at, 5, STAR);
            PlaySample(147, &at, 100, 128);
            break;
        case G64_EFFECT_SPLASH:
            CreateSplashCircle(&at, 5, 6.0f);
            PlaySample(2, &at, 100, 128);
            break;
        case G64_EFFECT_SPARKLES:
            for (i = 0; i < 8; i++) {
                Vec3 from = at, vel = zero;
                from.x += Random(25) - 12;
                from.y += Random(25) - 6;
                from.z += Random(25) - 12;
                vel.y = 1.0f;
                AddDebris(FAIRY, &from, &vel, NULL, NULL);
            }
            break;
        case G64_EFFECT_BURST:
            CreatePuffCircle(&at);
            PlaySample(146, &at, 100, 200);
            break;
        case G64_EFFECT_FLASH:
            AddBulletFlash(&at);
            break;
    }
    camera.pos = was;
    return debris_free() < room;
}

/* The sounds that scripts name (src/port/g64lua.c, game.sound), in the order of their names there: the sample and
   its pitch, 128 for its own. */
static const s16 scriptSounds[G64_SCRIPT_SOUNDS][2] = {
    {140, 128}, /* garib: a garib taken */
    {147, 128}, /* pickup: a pick-up taken */
    {142, 128}, /* good: a cheat's chime */
    {217, 112}, /* bad: a menu left, lower */
    {179, 128}, /* tick: a step in a menu */
    {216, 128}, /* select: a menu's choice */
    {334, 180}, /* start: a gate */
    {280, 128}, /* checkpoint */
    {143, 128}, /* life: an extra life */
    {106, 128}, /* boom: an explosion */
};

void G64RulesSound(s32 p, s32 kind) {
    if (kind < 0 || kind >= G64_SCRIPT_SOUNDS || p < -1 || p >= G64_MAX_PLAYERS)
        return;
    soundtable_flat(scriptSounds[kind][0], 100, scriptSounds[kind][1], p);
}

/* ---- A push, the ball, a life */

/* A push adds at most this much speed in each direction, in the game's units. */
#define PUSH_MAX 200.0f

static f32 clampf(f32 v) {
    return v < -PUSH_MAX ? -PUSH_MAX : v > PUSH_MAX ? PUSH_MAX : v;
}

void G64RulesPush(s32 p, f32 x, f32 y, f32 z) {
    s32 slot = G64RulesPlayerIn(p);
    if (slot < 0)
        return;
    x = clampf(x), y = clampf(y), z = clampf(z);
    hand.vel.x += x, hand.vel.y += y, hand.vel.z += z;
    /* A ball the glove holds or walks on goes with it. */
    if (ball.link == &hand || hand.link == &ball)
        ball.vel.x += x, ball.vel.y += y, ball.vel.z += z;
    G64RulesPlayerOut(slot);
}

/* A free ball: one that no glove holds or walks on, and that the game hasn't parked out of play. */
static s32 ball_free(void) {
    return ball.link != &hand && hand.link != &ball && !ballStatic;
}

s32 G64RulesBallPlace(s32 p, f32 x, f32 y, f32 z) {
    s32 slot = G64RulesPlayerIn(p), ok;
    if (slot < 0)
        return 0;
    ok = ball_free();
    if (ok) {
        ball.pos.x = x, ball.pos.y = y, ball.pos.z = z;
        ZERO_VECTOR(&ball.vel);
    }
    G64RulesPlayerOut(slot);
    return ok;
}

s32 G64RulesBallPush(s32 p, f32 x, f32 y, f32 z) {
    s32 slot = G64RulesPlayerIn(p), ok;
    if (slot < 0)
        return 0;
    ok = ball_free();
    if (ok)
        ball.vel.x += clampf(x), ball.vel.y += clampf(y), ball.vel.z += clampf(z);
    G64RulesPlayerOut(slot);
    return ok;
}

s32 G64RulesBallSpeed(s32 p, f32 *x, f32 *y, f32 *z) {
    s32 slot = G64RulesPlayerIn(p);
    if (slot < 0)
        return 0;
    *x = ball.vel.x, *y = ball.vel.y, *z = ball.vel.z;
    G64RulesPlayerOut(slot);
    return 1;
}

/* Each player's ball size as a script set it: the radius of the ball's first sphere. 0 is the game's own. */
static f32 ballSize[G64_MAX_PLAYERS];

/* A radius from 2 to 30 sets the size, 0 gives the game's own back. Gives the ball's radius now, or -1 when the player
   isn't in this level. */
f32 G64RulesBallSize(s32 p, s32 set, f32 radius) {
    s32 slot = G64RulesPlayerIn(p);
    f32 now;
    if (slot < 0)
        return -1.0f;
    if (set) {
        if (radius == 0.0f && ballSize[p] != 0.0f && ball.obj->spheres[0].targetRadius != 0.0f)
            ball.obj->spheres[0].targetRadius = ball.phys->radius;
        ballSize[p] = radius;
    }
    now = ball.obj->spheres[0].radius;
    G64RulesPlayerOut(slot);
    return now;
}

/* In the ball's frame, for the player in the globals: the size a script set, or 0. */
f32 G64RulesBallSizeNow(void) {
    s32 p = G64GlobalsPlayer();
    return p >= 0 && p < G64_MAX_PLAYERS ? ballSize[p] : 0.0f;
}

s32 G64RulesHasBall(s32 p) {
    s32 slot = G64RulesPlayerIn(p), has;
    if (slot < 0)
        return -1;
    has = IsHandHoldingBall() || hand.state->mode == HAND_BALLWALK;
    G64RulesPlayerOut(slot);
    return has;
}

s32 G64RulesTakeLife(s32 p) {
    s32 slot = G64RulesPlayerIn(p), took = 0;
    if (slot < 0)
        return 0;
    if (player.lives > 0) {
        player.lives--;
        took = 1;
    }
    G64RulesPlayerOut(slot);
    return took;
}

/* ---- A script's camera, a glove's turn */

/* Each player's camera as a script set it: where it is and what it looks at. camOn has a bit for each player. */
static u32 camOn;
static Vec3 camPos[G64_MAX_PLAYERS], camAt[G64_MAX_PLAYERS];

void G64RulesCameraSet(s32 p, s32 on, f32 x, f32 y, f32 z, f32 ax, f32 ay, f32 az) {
    if (p < 0 || p >= G64_MAX_PLAYERS)
        return;
    if (!on) {
        camOn &= ~(1u << p);
        return;
    }
    camOn |= 1u << p;
    camPos[p].x = x, camPos[p].y = y, camPos[p].z = z;
    camAt[p].x = ax, camAt[p].y = ay, camAt[p].z = az;
}

/* After MoveCam, for the player in the globals: the script's camera takes the place of the game's. The game's own
   camera goes on from there when the script lets go. */
void G64RulesCamera(void) {
    s32 p = G64GlobalsPlayer();
    if (p < 0 || p >= G64_MAX_PLAYERS || !((camOn >> p) & 1))
        return;
    camera.pos = camPos[p];
    cameraInfo.actor.pos = camAt[p];
    ZERO_VECTOR(&camera.vel);
    CalcCameraRot();
}

s32 G64RulesCameraOn(void) {
    s32 p = G64GlobalsPlayer();
    return p >= 0 && p < G64_MAX_PLAYERS && ((camOn >> p) & 1);
}

s32 G64RulesTurn(s32 p, f32 angle) {
    s32 slot = G64RulesPlayerIn(p);
    if (slot < 0)
        return 0;
    hand.rot.y = hand.rotAim.y = Aabs(angle);
    G64RulesPlayerOut(slot);
    return 1;
}

/* ---- The level's memory */

/* The level's heap is freed (FreeLevel, through G64ExtraPlayersFree): nothing here points into it any more. The lines
   and colors name players of the level, and go too. The two rules stay. */
void G64RulesFree(void) {
    s32 k;
    for (k = 0; k < G64_RULE_LINES; k++)
        G64RulesRemoveLine(k);
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        ballTint[k] = 0, ballSize[k] = 0.0f;
    camOn = 0;
    nextLevel = 0;
    if (lineVtx != NULL)
        JallocFree(&lineVtx);
}

u32 G64RulesHash(void) {
    u32 h = 2166136261u;
    s32 k, used = keepBall || noCheckpoints || pauseHidden || noTips || nextLevel;
    for (k = 0; k < G64_RULE_LINES; k++)
        used |= lineA[k] != 0;
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        used |= ballTint[k] != 0;
    used |= camOn != 0;
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        used |= ballSize[k] != 0.0f;
    if (!used)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(keepBall);
    MIX(noCheckpoints);
    /* Only when a script hid a row: the hashes of the runs before it don't change. */
    if (pauseHidden)
        MIX(pauseHidden);
    /* The same for the hats and for a level asked for. */
    if (noTips)
        MIX(0x71505u);
    if (nextLevel)
        MIX(0x1E7E1000u + (u32)nextLevel);
    for (k = 0; k < G64_RULE_LINES; k++) {
        MIX(lineA[k]);
        MIX(lineB[k]);
        MIX(lineColor[k]);
    }
    for (k = 0; k < G64_MAX_PLAYERS; k++)
        MIX(ballTint[k]);
    /* Only when a script holds a camera: the hashes of the runs before this call don't change. */
    if (camOn) {
        MIX(camOn);
        for (k = 0; k < G64_MAX_PLAYERS; k++) {
            if ((camOn >> k) & 1) {
                const u32 *from = (const u32 *)&camPos[k], *at = (const u32 *)&camAt[k];
                s32 i;
                for (i = 0; i < 3; i++) {
                    MIX(from[i]);
                    MIX(at[i]);
                }
            }
        }
    }
    /* The same for a ball's size. */
    for (k = 0; k < G64_MAX_PLAYERS; k++) {
        if (ballSize[k] != 0.0f) {
            MIX(0xBA115000u + (u32)k);
            MIX(*(const u32 *)&ballSize[k]);
        }
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
