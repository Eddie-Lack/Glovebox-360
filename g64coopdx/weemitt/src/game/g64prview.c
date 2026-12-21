/* g64coopdx: practice's tools that change only this machine's picture (g64prview.h; docs/console-faithful.md,
   milestone 13). Hide objects is a port of the practice ROM's hide.c, and Fog of its fog switch.

   Several of the game's drawing functions also change the game's state: they step animations, place collision
   spheres, age footprints and call Random. A hidden kind's function is therefore always called. Afterwards the
   commands that it wrote to glistp that draw something (vertices, triangles, rectangles, nested display lists)
   become no-ops. Every other command stays: the renderer ends up in the state that the game expects. All of it acts
   only in a view draw (g64ViewDraw), whose writes to the game's memory are thrown away: the game's logic never sees a
   change. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "ball.h"
#include "bullet.h"
#include "debris.h"
#include "game.h"
#include "libc.h"
#include "text.h"
#include "hand.h"
#include "controller.h"
#include "overlay.h"
#include "g64arena.h"
#define G64PRVIEW_GAME
#include "g64prview.h"

extern Actor plaster[4];
extern Actor extraBall[3];
extern Actor fadeOverlay;
extern Actor starOverlay;
extern Debris debris[120];
extern SpriteAnim garibAnimation[];
extern u8 noClip;
extern PTR32(Gfx) glistp;


/* The switches and the counts. Like every variable of the game's code they are in the game's state, and the load
   after a view draw puts back what the game's frame left there: the client sets the switches just before each view
   draw and reads the counts just after it. The game's own frames always see the switches at 0. */
static unsigned hideKinds;
static int fogWanted;
static G64HideStats counting;

/* The sprites of the models of the actors hidden in this view draw. A sprite is drawn after its actor, except a
   sprite of the opaque pass whose actor is drawn in the translucent pass: that one shows, as on the console. */
#define HIDDEN_SPRITES 32
static GameSprite *hiddenSprites[HIDDEN_SPRITES];
static int hiddenCount;

void G64PracticeViewSet(unsigned hide, int fogOff) {
    hideKinds = hide & ((1u << G64_HIDE_KINDS) - 1);
    fogWanted = fogOff != 0;
}

extern s32 frameCount, frameCount2, dispFrameCount;
extern u8 desiredFrameRate;

void G64PracticeCounters(int out[6]) {
    out[0] = frameCount2;
    out[1] = frameCount;
    out[2] = dispFrameCount;
    out[3] = gameInfo.mode;
    out[4] = gameInfo.level;
    out[5] = desiredFrameRate;
}

extern u16 buttonFlag[14];
extern u8 ActiveController;

void G64PracticePadState(int out[7]) {
    const Pad *p = &pad[ActiveController & 3];
    int i, held = 0, pressed = 0, latched = 0;
    for (i = 0; i < 14; i++) {
        held |= p->button[i] ? buttonFlag[i] : 0;
        pressed |= p->pressed[i] ? buttonFlag[i] : 0;
        latched |= p->latch[i] ? buttonFlag[i] : 0;
    }
    out[0] = held;
    out[1] = pressed;
    out[2] = latched;
    out[3] = hand.state != NULL ? hand.state->mode : -1;
    out[4] = handControl.actionTime;
    out[5] = handControl.actionLock;
    out[6] = handControl.noControlTimer;
}

void G64PracticeHideStats(G64HideStats *out) {
    *out = counting;
}

/* The fog of the levels that have it is drawn while fog.on is 1. The game's logic never reads it. */
void G64PracticeViewBegin(void) {
    memset(&counting, 0, sizeof counting);
    hiddenCount = 0;
    if (g64ViewDraw && fogWanted && fog.on) {
        fog.on = 0;
        counting.fogOff = 1;
    }
}

static int hidden(int kind) {
    return g64ViewDraw && kind >= 0 && (hideKinds & (1u << kind)) != 0;
}

/* F3DEX 1.x commands that draw. */
#define CMD_NOOP 0x00
#define CMD_VTX 0x04
#define CMD_DL 0x06
#define CMD_BRANCH_Z 0xB0
#define CMD_TRI2 0xB1
#define CMD_RDPHALF_2 0xB3
#define CMD_RDPHALF_1 0xB4
#define CMD_LINE3D 0xB5
#define CMD_SPRITE2D_DRAW 0xBD
#define CMD_TRI1 0xBF
#define CMD_TEXRECT 0xE4
#define CMD_TEXRECTFLIP 0xE5
#define CMD_FILLRECT 0xF6

static void noop(Gfx *g) {
    g->words.w0 = (u32)CMD_NOOP << 24;
    g->words.w1 = 0;
}

/* Turns the commands in [from, to) that draw into no-ops. lists: also the calls of other display lists. */
static void strip(Gfx *from, Gfx *to, int lists) {
    Gfx *g;
    for (g = from; g < to; g++) {
        u32 op = (u32)g->words.w0 >> 24;
        int drop = 0;
        switch (op) {
        case CMD_VTX:
        case CMD_TRI1:
        case CMD_TRI2:
        case CMD_LINE3D:
        case CMD_FILLRECT:
        case CMD_SPRITE2D_DRAW: drop = 1; break;
        case CMD_DL:
        case CMD_BRANCH_Z: drop = lists; break;
        case CMD_TEXRECT:
        case CMD_TEXRECTFLIP: {
            /* The rectangle's texture coordinates follow in two half commands. */
            int i;
            for (i = 0; i < 2 && g + 1 < to; i++) {
                u32 next = (u32)g[1].words.w0 >> 24;
                if (next != CMD_RDPHALF_1 && next != CMD_RDPHALF_2)
                    break;
                noop(g);
                g++;
                counting.commands++;
            }
            drop = 1;
            break;
        }
        default: break;
        }
        if (drop) {
            noop(g);
            counting.commands++;
        }
    }
}

static int inside(const void *p, const void *base, size_t size) {
    return (const u8 *)p >= (const u8 *)base && (const u8 *)p < (const u8 *)base + size;
}

/* The kind of an actor that DrawActor draws, or -1 for one that is never hidden. */
static int actor_kind(Actor *a) {
    if (a == &hand)
        return G64_HIDE_GLOVE;
    if (a == &ball || inside(a, extraBall, sizeof extraBall) || inside(a, plaster, sizeof plaster))
        return G64_HIDE_BALL;
    if (inside(a, debris, sizeof debris))
        return G64_HIDE_DEBRIS;
    /* PrintFadeOverlay draws the fade and the star transition with DrawActor. */
    if (a == &fadeOverlay || a == &starOverlay || noClip)
        return -1;
    switch (a->type) {
    case LANDSCAPE_ACTOR: return (a->flags & 4) ? G64_HIDE_SCENERY : G64_HIDE_LANDSCAPE;
    case CAMEO_ACTOR: return G64_HIDE_SCENERY;
    case WATER_ACTOR: return G64_HIDE_WATER;
    case PLAT_ACTOR: return G64_HIDE_PLATFORMS;
    case COLLECTABLE_ACTOR: return G64_HIDE_COLLECT;
    case BULLET:
    case BALL: /* a shot of the ball kind (bullet.c): the ball and its copies are found above */
        return G64_HIDE_ENEMIES;
    default: break;
    }
    if (a->type > BULLET && a->type < PLAT_ACTOR)
        return G64_HIDE_ENEMIES;
    /* CreateOrbiter: the pick-up's type plus 1000. */
    if (a->type >= 1000)
        return G64_HIDE_COLLECT;
    return -1;
}

/* Notes the sprites of a hidden actor's model: the tree's nodes in order, at most 64. */
static void note_sprites(Object *obj) {
    Object *stack[16];
    int depth = 0, nodes = 0;
    while (obj != NULL && nodes++ < 64) {
        s32 n = obj->numSprites, i;
        ObjectSprite *sprites = obj->sprites;
        if (n > 0 && n <= 16 && sprites != NULL)
            for (i = 0; i < n && hiddenCount < HIDDEN_SPRITES; i++)
                if (sprites[i].sprite != NULL)
                    hiddenSprites[hiddenCount++] = sprites[i].sprite;
        if (obj->sibling != NULL && depth < (int)(sizeof stack / sizeof stack[0]))
            stack[depth++] = obj->sibling;
        obj = obj->child;
        if (obj == NULL && depth > 0)
            obj = stack[--depth];
    }
}

void G64PracticeHideActor(Actor *actor, Object *obj, Gfx *from) {
    if (!g64ViewDraw || !hideKinds || actor == NULL || !hidden(actor_kind(actor)))
        return;
    strip(from, glistp, 1);
    counting.actors++;
    note_sprites(obj);
}

static int sprite_hidden(GameSprite *s) {
    int i;
    if (inside(s, debris, sizeof debris))
        return hidden(G64_HIDE_DEBRIS);
    if (hidden(G64_HIDE_COLLECT))
        /* A garib's sprite runs one of the four garib animations; so does the garib that the Locate cheat shows. */
        for (i = 0; i < 4; i++)
            if (s->anim.def.frames == garibAnimation[i].frames)
                return 1;
    if (hidden(G64_HIDE_ENEMIES)) {
        Bullet *b = bulletList.head.next;
        for (i = 0; i < 64 && b != NULL && b != &bulletList.head; i++, b = b->next)
            if (inside(s, b->sprites, sizeof b->sprites))
                return 1;
    }
    for (i = 0; i < hiddenCount; i++)
        if (hiddenSprites[i] == s)
            return 1;
    return 0;
}

void G64PracticeHideSprite(GameSprite *sprite, Gfx *from) {
    if (!g64ViewDraw || !hideKinds || sprite == NULL || glistp == from || !sprite_hidden(sprite))
        return;
    strip(from, glistp, 0);
    counting.sprites++;
}

void G64PracticeHideCall(int kind, Gfx *from) {
    if (hidden(kind))
        strip(from, glistp, 0);
}

/* PrintStats calls Random and steps the counters, so it always runs. While the HUD is hidden its commands go: it sets
   up no state of its own. The counters' numbers are texts that ShowText draws after it; PrintStats sets their alpha
   again on every frame that it draws them. */
void G64PracticeHideStatsDrawn(Gfx *from) {
    int i;
    if (!hidden(G64_HIDE_HUD))
        return;
    counting.commands += (int)(glistp - from);
    glistp = from;
    for (i = 0; i < MAX_STATS; i++)
        if (stats[i].text != NULL)
            stats[i].text->a = 0;
}

PORT_C_END
