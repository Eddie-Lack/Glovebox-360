/* g64coopdx: practice's game side (g64practice.h). The rule's three numbers live outside the game's memory, in this
   file's variables, which the engine's state holds with the rest of the program's data. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "ball.h"
#include "hand.h"
#include "camera.h"
#include "game.h"
#include "maths.h"
#include "jalloc.h"
#include "libc.h"
#include "g64players.h"
#include "g64practice.h"

extern u32 rseed;
extern u32 g64RandomCalls;
s32 G64FramesRun(void);

static s32 rngMode;
static u32 rngSeed;
static u32 rngChanges;

void G64PracticeRngStart(int mode, unsigned seed) {
    rngMode = mode >= 0 && mode < G64_RNG_MODES ? mode : G64_RNG_NORMAL;
    rngSeed = rngMode != G64_RNG_NORMAL ? seed : 0;
    rngChanges = 0;
}

void G64PracticeRngEvent(int action, int mode, unsigned seed) {
    switch (action) {
        case G64_RNG_DO_NORMAL:
            rngMode = G64_RNG_NORMAL;
            rngSeed = 0;
            break;
        case G64_RNG_DO_LOCK:
            rngMode = G64_RNG_LOCK;
            rngSeed = rseed;
            break;
        case G64_RNG_DO_START:
            rngMode = G64_RNG_START;
            rngSeed = rseed;
            break;
        case G64_RNG_DO_STEP:
            if (rngMode == G64_RNG_LOCK) {
                rseed = rngSeed;
            }
            Random(2);
            if (rngMode == G64_RNG_LOCK) {
                rngSeed = rseed;
            }
            break;
        case G64_RNG_DO_RULE:
            G64PracticeRngStart(mode, seed);
            break;
        default:
            return;
    }
    rngChanges++;
}

void G64PracticeRngRule(int *mode, unsigned *seed, unsigned *changes) {
    *mode = rngMode;
    *seed = rngSeed;
    *changes = rngChanges;
}

void G64PracticeFrame(void) {
    if (rngMode == G64_RNG_LOCK) {
        rseed = rngSeed;
    }
}

void G64PracticeSeed(void) {
    if (rngMode == G64_RNG_START) {
        rseed = rngSeed;
    }
}

void G64PracticeRng(unsigned *seed, unsigned *calls) {
    *seed = rseed;
    *calls = g64RandomCalls;
}

unsigned G64PracticeHash(void) {
    if (rngMode == G64_RNG_NORMAL) {
        return 0;
    }
    return ((u32)rngMode * 0x9E3779B1u) ^ rngSeed;
}

int G64PracticeLevelTime(void) {
    return player.levelFrames;
}

static s32 hand_holds(s32 mode) {
    return mode == HAND_JOINED || mode == HAND_PREWHACK || mode == HAND_THROWAIM || mode == HAND_THROW2CUP
           || mode == HAND_BOUNCE || mode == HAND_BOUNCE2CUP || mode == HAND_AIRBOURNEWHACK || mode == HAND_SPIN
           || mode == HAND_ROTOR;
}

static void vec(float out[3], const Vec3 *v) {
    out[0] = v->x;
    out[1] = v->y;
    out[2] = v->z;
}

void G64PracticeInspect(G64Inspect *out) {
    Actor *a;
    s32 n = 0, k, guard = 0;
    unsigned seed, calls;
    memclear(out, sizeof(*out));
    vec(out->glove.pos, &hand.pos);
    vec(out->glove.vel, &hand.vel);
    out->glove.action = hand.state != NULL ? hand.state->mode : -1;
    out->glove.actionTime = handControl.actionTime;
    out->glove.lock = handControl.actionLock;
    out->glove.onGround = hand.obj != NULL ? hand.obj->onGround : 0;
    out->glove.health = player.health;
    out->glove.lives = player.lives;
    out->glove.garibs = player.garibs;
    vec(out->ball.pos, &ball.pos);
    vec(out->ball.vel, &ball.vel);
    out->ball.form = ball.phys != NULL ? (s32)(ball.phys - &defaultBehaviour[0]) : -1;
    out->ball.onGround = ball.obj != NULL ? ball.obj->onGround : 0;
    out->ball.held = hand.state != NULL && ball.link == &hand && hand_holds(hand.state->mode);
    vec(out->camera, &cameraInfo.actor.pos);
    if (cameraInfo.focus != NULL) {
        vec(out->focus, cameraInfo.focus);
    }
    out->cameraAngle = cameraInfo.focusAngle;
    G64PracticeRng(&seed, &calls);
    out->seed = seed;
    out->calls = calls;
    out->rngMode = rngMode;
    out->rngSeed = rngSeed;
    out->level = gameInfo.level;
    out->levelFrames = player.levelFrames;
    out->framesRun = G64FramesRun();
    /* The actors nearest the glove, nearest first, by a walk of the actor list that stops after 4096 actors. */
    for (a = actorList.head.next; a != NULL && a != &actorList.head && guard < 4096; a = a->next, guard++) {
        G64InspectActor e;
        f32 dx, dy, dz;
        if (a == &hand || a == &ball) {
            continue;
        }
        n++;
        dx = a->pos.x - hand.pos.x;
        dy = a->pos.y - hand.pos.y;
        dz = a->pos.z - hand.pos.z;
        e.type = a->type;
        e.mode = a->state != NULL ? a->state->mode : -1;
        e.hits = a->state != NULL ? a->state->hits : 0;
        vec(e.pos, &a->pos);
        e.distance = sqrtf(dx * dx + dy * dy + dz * dz);
        if (out->actorCount < G64_INSPECT_ACTORS) {
            out->actorCount++;
        } else if (e.distance >= out->actor[G64_INSPECT_ACTORS - 1].distance) {
            continue;
        }
        for (k = out->actorCount - 1; k > 0 && out->actor[k - 1].distance > e.distance; k--) {
            out->actor[k] = out->actor[k - 1];
        }
        out->actor[k] = e;
    }
    out->actors = n;
}

void G64PracticeTrainer(G64Trainer *out) {
    memclear(out, sizeof(*out));
    out->action = hand.state != NULL ? hand.state->mode : -1;
    out->onGround = hand.obj != NULL ? hand.obj->onGround : 0;
    out->holds = hand.state != NULL && ball.link == &hand && hand_holds(hand.state->mode);
    out->onBall = out->action == HAND_BALLWALK;
    out->ballSpeed = sqrtf(ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z);
    out->gloveSpeed = sqrtf(hand.vel.x * hand.vel.x + hand.vel.z * hand.vel.z);
    out->gloveY = hand.pos.y;
    out->gloveVelY = hand.vel.y;
    out->framesRun = G64FramesRun();
}

PORT_C_END
