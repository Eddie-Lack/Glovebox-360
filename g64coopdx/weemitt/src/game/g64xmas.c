/* g64coopdx: the custom option CHRISTMAS (g64xmas.h).
   Every variable here is part of the game's state: the engine's savestates hold the game's statics. */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "actor.h"
#include "platform.h"
#include "weather.h"
#include "water.h"
#include "collect.h"
#include "g64custom.h"
#include "g64xmas.h"

/* The game's snow terrain: a ball that rolls on it grows into a snowball, and a glove leaves prints (ball.c,
   shadow.c). Prehistoric 1's snow has it. */
#define TERRAIN_SNOW 10
/* A face that points up at least this much takes snow. */
#define SNOW_UP 0.5f

/* The game's ice terrain. */
#define TERRAIN_ICE 2
#define ICE_MAX 8
#define THIN_MAX 48
/* A thing this far under the ice can't be reached through it. */
#define THIN_DEPTH 6.0f
#define THIN_MIN 26.0f
#define THIN_MAX_R 60.0f

extern PTR32(void) snowBallBit;
extern s32 autoPlayback;
extern ActorList collisionList;
s32 PlaySample(s16 num, Vec3 *pos, s16 vol, s16 pitch);
void ShatterActor(Actor *actor, void *bit, s32 numBits, f32 scaleMult);

/* 1 while the level has the option. */
static u8 on;
/* The waters with ice: the water's actor carries the ice's faces. */
static Actor *iceActor[ICE_MAX];
static s32 iceCount;
/* The thin sections. state: 0 whole, 1 broken. */
static struct {
    f32 x, y, z, r;
    u8 state;
    u8 ice;
} thin[THIN_MAX];
static s32 thinCount;

s32 G64XmasLoad(s32 num) {
    /* A recorded demo plays its inputs in the level as it was recorded. */
    on = G64CustomChristmas() && gameInfo.mode != 13 && num >= 0 && num < INTRO && autoPlayback != 2;
    iceCount = 0;
    thinCount = 0;
    return on && LevelToWorld(num) != PREHISTORIC;
}

s32 G64Xmas(void) {
    return on;
}

static void SnowFaces(Actor *actor) {
    s32 k;

    if (actor->faces == NULL || actor->inst == NULL) {
        return;
    }
    for (k = 0; k < actor->inst->obj->mesh->numFaces; k++) {
        if (actor->faces[k].terrain == 0 && actor->faces[k].plane.y > SNOW_UP) {
            actor->faces[k].terrain = TERRAIN_SNOW;
        }
    }
}

s32 G64XmasIce(Actor *actor) {
    return on && actor->type == WATER_ACTOR;
}

s32 G64XmasIceAdd(Actor *actor) {
    Actor *c;
    s32 k;
    s32 up = 0;

    if (!G64XmasIce(actor) || iceCount == ICE_MAX) {
        return 0;
    }
    for (k = 0; k < actor->inst->obj->mesh->numFaces; k++) {
        if (actor->faces[k].plane.y > 0.9f) {
            actor->faces[k].terrain = TERRAIN_ICE;
            up++;
        } else {
            actor->faces[k].proj[0] = actor->faces[k].proj[1] = actor->faces[k].proj[2] = actor->faces[k].proj[3] = 0.0f;
        }
    }
    if (up == 0) {
        return 0;
    }
    if (actor->collNext == NULL) {
        c = collisionList.head.collNext;
        collisionList.count++;
        actor->collNext = c;
        actor->collPrev = c->collPrev;
        c->collPrev->collNext = actor;
        c->collPrev = actor;
    }
    iceActor[iceCount++] = actor;
    return 1;
}

static s32 IceOf(Actor *actor) {
    s32 i;

    for (i = 0; i < iceCount; i++) {
        if (iceActor[i] == actor) {
            return i;
        }
    }
    return -1;
}

static s32 IceOfFace(CollFace *face) {
    s32 i;

    for (i = 0; i < iceCount; i++) {
        if (face >= iceActor[i]->faces && face < iceActor[i]->faces + iceActor[i]->inst->obj->mesh->numFaces) {
            return i;
        }
    }
    return -1;
}

static s32 ThinAt(s32 i, f32 x, f32 z, s32 state) {
    s32 k;

    for (k = 0; k < thinCount; k++) {
        if (thin[k].ice == i && thin[k].state == state
            && (x - thin[k].x) * (x - thin[k].x) + (z - thin[k].z) * (z - thin[k].z) < thin[k].r * thin[k].r) {
            return k;
        }
    }
    return -1;
}

/* A thin section above a thing under the ice of a water. */
static void ThinAbove(Vec3 *pos, f32 r) {
    Water *w;
    s32 i;
    s32 k;

    for (w = waterList.head.next; w != &waterList.head; w = w->next) {
        i = w->actor != NULL ? IceOf(w->actor) : -1;
        if (i < 0 || pos->y > w->height - THIN_DEPTH || pos->x < w->box.pos.x || pos->z < w->box.pos.z
            || pos->x > w->box.pos.x + w->box.size.x || pos->z > w->box.pos.z + w->box.size.z) {
            continue;
        }
        r = MIN(MAX(r, THIN_MIN), THIN_MAX_R);
        for (k = 0; k < thinCount; k++) {
            if (thin[k].ice == i
                && (pos->x - thin[k].x) * (pos->x - thin[k].x) + (pos->z - thin[k].z) * (pos->z - thin[k].z)
                       < thin[k].r * thin[k].r / 4.0f) {
                return;
            }
        }
        if (thinCount < THIN_MAX) {
            thin[thinCount].x = pos->x;
            thin[thinCount].y = w->height;
            thin[thinCount].z = pos->z;
            thin[thinCount].r = r;
            thin[thinCount].state = 0;
            thin[thinCount].ice = i;
            thinCount++;
        }
        return;
    }
}

static void ThinSections(void) {
    Platform *platform;
    Collectable *c;
    GaribGroup *group;
    Garib *garib;

    for (platform = platformList.head.next; platform != &platformList.head; platform = platform->next) {
        ThinAbove(&platform->actor.pos, platform->actor.radius);
    }
    for (c = collectableList.head.next; c != &collectableList.head; c = c->next) {
        ThinAbove(&c->actor.pos, 0.0f);
    }
    for (group = garibGroupList.head.next; group != &garibGroupList.head; group = group->next) {
        for (garib = group->garibs.head.next; garib != &group->garibs.head; garib = garib->next) {
            ThinAbove(&garib->sprite.pos, 0.0f);
        }
    }
}

s32 G64XmasIced(Water *water, Actor *actor) {
    s32 i;

    if (!on || water->actor == NULL || (i = IceOf(water->actor)) < 0) {
        return 0;
    }
    return actor->pos.y > water->height - 1.0f && ThinAt(i, actor->pos.x, actor->pos.z, 1) < 0;
}

void G64XmasIceMoved(Water *water, f32 down) {
    Actor *actor = water->actor;
    s32 k;
    s32 j;
    s32 i;

    if (!on || actor == NULL || (i = IceOf(actor)) < 0) {
        return;
    }
    for (k = 0; k < actor->inst->obj->mesh->numFaces; k++) {
        for (j = 0; j < 3; j++) {
            actor->faces[k].edgeStart[j].y -= down;
        }
        actor->faces[k].plane.d = -DOT_PRODUCT((Vec3 *)&actor->faces[k].plane, &actor->faces[k].edgeStart[0]);
    }
    for (k = 0; k < thinCount; k++) {
        if (thin[k].ice == i) {
            thin[k].y = water->height;
        }
    }
}

s32 G64XmasIceHole(CollFace *face, Vec3 *at) {
    s32 i;

    if (!on || iceCount == 0 || (i = IceOfFace(face)) < 0) {
        return 0;
    }
    return ThinAt(i, at->x, at->z, 1) >= 0;
}

void G64XmasIceHit(Actor *actor, CollFace *face, Vec3 *at) {
    Vec3 pos;
    s32 i;
    s32 k;

    if (!on || iceCount == 0 || !(actor->flags & 0x200) || actor->speed <= 1.0f || (i = IceOfFace(face)) < 0
        || (k = ThinAt(i, at->x, at->z, 0)) < 0) {
        return;
    }
    thin[k].state = 1;
    pos.x = thin[k].x;
    pos.y = thin[k].y;
    pos.z = thin[k].z;
    /* Prehistoric 1's ice breaks with this sound. */
    PlaySample(138, &pos, 100, 128);
    if (snowBallBit != NULL) {
        ShatterActor(actor, snowBallBit, 8, 3.0f);
    }
}

s32 G64XmasThin(Actor *actor, s32 k, f32 *out) {
    if (!on || k < 0 || k >= thinCount) {
        return 0;
    }
    out[0] = thin[k].x;
    out[1] = thin[k].y;
    out[2] = thin[k].z;
    out[3] = actor != NULL && iceActor[thin[k].ice] != actor ? 0.0f : thin[k].state ? -thin[k].r : thin[k].r;
    return 1;
}

void G64XmasParsed(void) {
    Actor *actor;
    Platform *platform;

    if (!on) {
        return;
    }
    ThinSections();
    for (actor = actorList.head.next; actor != &actorList.head; actor = actor->next) {
        if (actor->type == LANDSCAPE_ACTOR) {
            SnowFaces(actor);
        }
    }
    for (platform = platformList.head.next; platform != &platformList.head; platform = platform->next) {
        SnowFaces(&platform->actor);
    }
}

void G64XmasWeather(void) {
    if (on) {
        /* Prehistoric 1's snowfall, as game.c starts it. */
        StartWeather(3, 64, 1, 220, 150, 80, 0, -8, 100, -1);
    }
}

s32 G64XmasDrawKind(Actor *actor) {
    if (!on) {
        return 0;
    }
    if (actor->type == WATER_ACTOR) {
        return 2;
    }
    return actor->type == LANDSCAPE_ACTOR || actor->type == PLAT_ACTOR;
}

s32 G64XmasIceCount(void) {
    return on ? iceCount : 0;
}

PORT_C_END
