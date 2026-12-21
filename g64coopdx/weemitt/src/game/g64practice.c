/* g64coopdx: practice's game side (g64practice.h). The rule's three numbers live outside the game's memory, in this
   file's variables, which the engine's state holds with the rest of the program's data. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "ball.h"
#include "hand.h"
#include "controller.h"
#include "camera.h"
#include "game.h"
#include "maths.h"
#include "jalloc.h"
#include "save.h"
#include "libc.h"
#include "g64players.h"
#include "g64practice.h"

extern u32 rseed;
extern u8 ActiveController;
extern u8 gamePaused;
extern s32 controlMethod;
s32 GameBeingPlayed(void);
extern u32 g64RandomCalls;
s32 G64FramesRun(void);

extern s32 easyBallControls;
static s32 ballSet; /* 1 once practice has set the ball controls in this game */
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
    G64PracticeToolsFrame();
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

void G64PracticeBall(int normal) {
    easyBallControls = !normal;
    ballSet = 1;
}

unsigned G64PracticeHash(void) {
    u32 h = 0;
    if (rngMode != G64_RNG_NORMAL) {
        h = ((u32)rngMode * 0x9E3779B1u) ^ rngSeed;
    }
    if (ballSet) {
        h ^= 0x85EBCA6Bu + (u32)(easyBallControls != 0);
    }
    h ^= G64PracticeToolsHash() * 0xC2B2AE35u;
    return h;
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

/* The trainers' state: in the game's data with the rule, so a load and a rollback take it back with the frame. The
   game never reads it. */
static G64TrainerView trainer;

static float ball_speed(void) {
    return sqrtf(ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z);
}

int G64MbzVerdict(const G64MbzTry *t) {
    if (t->aim < 0) {
        return 100;
    }
    if (t->z < 0) {
        return 101;
    }
    if (t->l < 0) {
        return 102;
    }
    return t->l - (t->z + 1);
}

int G64MashGrade(const G64MashRun *r) {
    int gaps = r->presses - 1;
    if (gaps <= 0) {
        return 0;
    }
    return r->onTime * 10 >= gaps * 9 ? 2 : r->onTime * 10 >= gaps * 7 ? 1 : 0;
}

static void mash_step(int mode, int pressL, float speed) {
    G64MashRun *r = &trainer.mash;
    int onIt = mode == HAND_JOINED || mode == HAND_BALLWALK;
    if (trainer.mashing) {
        r->gap++;
    }
    if (pressL && onIt) {
        if (trainer.mashing) {
            r->onTime += r->gap == G64_MASH_GAP;
        } else {
            memclear(r, sizeof(*r));
            trainer.mashing = 1;
        }
        r->presses++;
        r->gap = 0;
    }
    if (!trainer.mashing) {
        return;
    }
    r->speed = speed;
    if (speed > r->peak) {
        r->peak = speed;
    }
    /* The run ends after a pause, or when the glove no longer holds the ball or stands on it. */
    if (r->gap >= G64_MASH_END || !onIt) {
        if (r->presses >= G64_MASH_MIN) {
            trainer.mashLast = *r;
            trainer.mashRuns++;
        }
        trainer.mashing = 0;
    }
}

static void mbz_step(int mode, const Pad *p, float speed) {
    G64MbzTry *t = &trainer.mbz;
    if (!trainer.mbzOn) {
        int b = p->pressed[BUTTON_B] && (mode == HAND_JOINED || mode == HAND_BOUNCE);
        int a = p->pressed[BUTTON_A] && mode == HAND_JOINED;
        if (!a && !b) {
            return;
        }
        /* The press acts in this frame: the glove's action may already be the aim. */
        trainer.mbzOn = 1;
        trainer.mbzFrame = 0;
        t->start = b ? 'B' : 'A';
        t->aim = t->z = t->l = -1;
        t->before = t->peak = 0.0f;
    } else {
        trainer.mbzFrame++;
    }
    {
        int f = trainer.mbzFrame;
        if (t->aim < 0 && (mode == HAND_THROWAIM || mode == HAND_PREWHACK)) {
            t->aim = f;
            t->before = speed;
        }
        if (t->aim >= 0 && t->z < 0 && p->button[BUTTON_Z]) {
            t->z = f;
        }
        if (t->l < 0 && p->pressed[BUTTON_SHOULDER_LEFT]) {
            t->l = f;
        }
        if (t->l >= 0 && speed > t->peak) {
            t->peak = speed;
        }
        if ((t->l >= 0 && f >= t->l + G64_MBZ_AFTER) || f >= G64_MBZ_LONGEST) {
            trainer.mbzLast = *t;
            trainer.mbzTries++;
            trainer.mbzOn = 0;
        }
    }
}

/* Line keeper: the practice ROM's model. The walker heads where the stick points, turned by the camera's yaw.
   The line is the yaw when the stick has held still for 4 frames. The advice looks 2 frames ahead along the error's
   rate. One frame of C turns the view by 21.82 units over the camera's distance. */
#define LK_LATCH 4
#define LK_SLOW 3.0f
#define LK_BAND 0.10f
#define LK_LOOK 2.0f
#define LK_SMOOTH 4
#define LK_SHARE 20
#define LK_KEEP 0.26667f
#define LK_TAP 21.82f
#define LK_MAX_MOVE 30.0f
#define LK_WALK_MIN 20
static struct {
    int haveRef, havePrevE, nHist, headHist, same, prevTap, lastX, lastY, walkFrames;
    float ref, prevE, prevYaw, hist[LK_SMOOTH];
} lk;

static float wrap_angle(float a) {
    /* A poked or broken angle can be infinite or too large for the steps below to change it. */
    if (!(a > -64.0f && a < 64.0f))
        return 0.0f;
    while (a > 3.14159265f)
        a -= 6.2831853f;
    while (a < -3.14159265f)
        a += 6.2831853f;
    return a;
}

static void line_drop(int why) {
    lk.haveRef = lk.havePrevE = 0;
    lk.nHist = lk.headHist = 0;
    lk.same = 0;
    trainer.lineLive = 0;
    trainer.lineAdvice = 0;
    trainer.lineWhy = why;
}

static void line_step(int mode, const Pad *p) {
    int tap = p->button[BUTTON_C_RIGHT] ? 2 : p->button[BUTTON_C_LEFT] ? 1 : 0, tapped = lk.prevTap, i;
    int walking = !(mode == HAND_JOINED || mode == HAND_BALLWALK);
    float hx = hand.pos.x - hand.prevPos.x, hz = hand.pos.z - hand.prevPos.z;
    float bx = ball.pos.x - ball.prevPos.x, bz = ball.pos.z - ball.prevPos.z;
    float speed = walking ? sqrtf(hx * hx + hz * hz) : sqrtf(bx * bx + bz * bz);
    float dx, dz, d, yaw;
    for (i = 0; i + 1 < G64_LINE_STRIP; i++)
        trainer.lineStrip[i] = trainer.lineStrip[i + 1];
    trainer.lineStrip[G64_LINE_STRIP - 1] = (unsigned char)tap;
    for (i = G64_LINE_STRIP - LK_SHARE, trainer.lineShare = 0; i < G64_LINE_STRIP; i++)
        trainer.lineShare += trainer.lineStrip[i] != 0;
    lk.prevTap = tap;
    if (cameraInfo.mode != 1 || cameraInfo.overrideTimer || cameraInfo.destActive || cameraInfo.orbiting ||
        cameraInfo.angleLock || cameraInfo.blocked || cameraInfo.fallTime) {
        line_drop(G64_LINE_CAMERA);
        return;
    }
    if (speed > LK_MAX_MOVE) {
        line_drop(G64_LINE_JUMPED);
        return;
    }
    if (speed <= LK_SLOW || (walking && (hand.obj == NULL || !hand.obj->onGround))) {
        line_drop(G64_LINE_SLOW);
        return;
    }
    if (p->stickX == 0 || p->stickY == 0) {
        line_drop(G64_LINE_NO_STICK);
        return;
    }
    dx = camera.pos.x - cameraInfo.actor.pos.x;
    dz = camera.pos.z - cameraInfo.actor.pos.z;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 1.0f) {
        line_drop(G64_LINE_CAMERA);
        return;
    }
    yaw = camera.rot.y;
    if (p->stickX == lk.lastX && p->stickY == lk.lastY && lk.same > 0) {
        if (lk.same < 255)
            lk.same++;
    } else {
        lk.haveRef = lk.havePrevE = 0;
        lk.nHist = lk.headHist = 0;
        lk.same = 1;
    }
    lk.lastX = p->stickX;
    lk.lastY = p->stickY;
    if (!lk.haveRef) {
        if (lk.same < LK_LATCH) {
            trainer.lineLive = 0;
            trainer.lineAdvice = 0;
            trainer.lineWhy = G64_LINE_LATCHING;
            return;
        }
        lk.haveRef = 1;
        lk.ref = yaw;
        trainer.lineCross = 0.0f;
    } else {
        /* Each frame's move shifts the walk sideways by its length times the sine of the yaw's error. */
        trainer.lineCross -= speed * __sinf(wrap_angle(lk.prevYaw - lk.ref));
    }
    lk.prevYaw = yaw;
    {
        float rx = -__cosf(yaw), rz = __sinf(yaw);
        float lat = camera.vel.x * rx + camera.vel.z * rz, tapSize = LK_TAP / d, sum = 0.0f, lead;
        float e = wrap_angle(yaw - lk.ref) + lat / (1.0f - LK_KEEP) / d;
        if (lk.havePrevE) {
            float jump = tapped == 2 ? tapSize : tapped == 1 ? -tapSize : 0.0f;
            lk.hist[lk.headHist] = e - lk.prevE - jump;
            lk.headHist = (lk.headHist + 1) % LK_SMOOTH;
            if (lk.nHist < LK_SMOOTH)
                lk.nHist++;
        }
        lk.prevE = e;
        lk.havePrevE = 1;
        for (i = 0; i < lk.nHist; i++)
            sum += lk.hist[i];
        lead = e + LK_LOOK * (lk.nHist ? sum / lk.nHist : 0.0f);
        trainer.lineErr = e;
        trainer.lineAdvice = lead < -LK_BAND ? 1 : lead > LK_BAND ? 2 : 0;
        trainer.lineLive = 1;
        trainer.lineWhy = G64_LINE_OK;
    }
}

/* After line_step: a latched walk that has ended counts when it was long enough. */
static void line_watch(void) {
    if (trainer.lineLive) {
        lk.walkFrames++;
        return;
    }
    if (lk.walkFrames >= LK_WALK_MIN && trainer.lineWhy != G64_LINE_JUMPED) {
        trainer.lineWalks++;
        trainer.lineLastFrames = lk.walkFrames;
        trainer.lineLastCross = trainer.lineCross;
    }
    lk.walkFrames = 0;
}

void G64PracticeTrainerStep(void) {
    const Pad *p = &pad[ActiveController];
    int mode;
    float speed;
    /* Only while the player plays a level: anything else ends what is under way. */
    if (gameInfo.mode != 4 || !GameBeingPlayed() || gamePaused || hand.state == NULL ||
        controlMethod != CONTROL_HAND) {
        trainer.mashing = 0;
        trainer.mbzOn = 0;
        line_drop(G64_LINE_CAMERA);
        line_watch();
        return;
    }
    mode = hand.state->mode;
    speed = ball_speed();
    mash_step(mode, p->pressed[BUTTON_SHOULDER_LEFT], speed);
    mbz_step(mode, p, speed);
    line_step(mode, p);
    line_watch();
}

void G64PracticeTrainers(G64TrainerView *out) {
    *out = trainer;
}

PORT_C_END

extern s16 currentSaveSlot;

/* The crystals that the save in play has: the full-game timer's splits by crystal (src/client/netplay.c). */
int G64PracticeCrystals(void) {
    return saveSlot[currentSaveSlot].hubLevel;
}
