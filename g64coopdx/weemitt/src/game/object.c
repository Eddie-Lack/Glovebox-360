PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "actor.h"
#include "jalloc.h"
#include "display.h"
#include "port_win.h"
#include "camera.h"
#include "ball.h"
#include "bullet.h"
#include "debris.h"
#include "game.h"
#include "g64players.h"
#include "g64mods.h"
#include "g64rules.h"
#include "g64hide.h"
#include "g64xmas.h"
#include "g64hoops.h"
#include "g64pod.h"
#include "g64chaos.h"
#include "overlay.h"
#include "platform.h"
#include "banks.h"
#include "blur.h"
#include "footprint.h"
#include "light.h"
#include "timer.h"
#include "object.h"
#include "anim.h"
#include "enemy.h"
#include "shadow.h"
#include "delta.h"
#include "porthooks.h"
#define G64PRVIEW_GAME
#include "g64prview.h"

extern s16 farPlaneDist;
extern Quat zeroQuat;

/* g64coopdx: the basketball sim's longer arms and legs (g64hoops.c, G64HoopsLimbs). DrawActor sets the lengths for a
   glove of the sim in a view draw, and sets them back to 1 after it. They are 1 in every other draw: a draw with
   them at 1 runs as before. limbLift raises the glove's body by the legs' extra length at the current pose: the feet
   stay where they are with legs of length 1. */
static f32 limbLeg = 1.0f;
static f32 limbArm = 1.0f;
static f32 limbHand = 1.0f;
static f32 limbLift = 0.0f;
/* The long limbs' stretched parts are this thick across: copies at their own size cover their ends (below). */
#define LIMB_THIN 0.86f
/* The last thigh drawn: its shin, drawn next, fills the long leg with the thigh's mesh. */
static Object *limbThigh;
/* A long leg's line from the hip to the foot points at most this far from straight down under the glove (the angle's
   cosine, about 57 degrees). Most of the bots' poses stay inside it. The player's sprint, passes and deep landings go
   past it, and long legs there would be drawn as splits. limb_lift turns each thigh of the glove (limbThighObj) to
   limbThighRot, and the draw takes the same turn. */
#define LIMB_SWING 0.55f
static Object *limbThighObj[2];
static f32 limbThighRot[2][3][3];
/* A glove whose body lies flat (the game's skid, in a dive, a lunge or a jump from a run) has its long legs drawn
   another way: they trail behind the body and hang down from it, with the knees bent, as limb_flat sets them. The
   shins' turns go in limbShinObj and limbShinRot. limbAir is the feet's height above the floor (G64HoopsLimbs). */
static Object *limbShinObj[2];
static f32 limbShinRot[2][3][3];
static f32 limbAir;
/* The standing glove's feet lie this far under its origin (the hand's stand), in model units: the floor's place. A
   long foot stays LIMB_CLEAR above it. */
#define LIMB_FEET 118.0f
#define LIMB_CLEAR 12.0f
static void limb_turn(const f32 a[3], const f32 b[3], f32 m[3][3]);
static void limb_dir(Object *obj, s32 kind, f32 d[3]);
void QuaternionToMatrix(Quat *q, f32 mf[4][4]);
void QuatSlerp(Quat *src1, Quat *sp2, f32 t, Quat *dquat);

/* A limb's part by its object's name: 1 the body (GHeart), 2 a thigh, 3 a shin, 4 an arm, 5 a hand, 0 none. */
static s32 limb_kind(Object *obj) {
    if (!memcmp(obj->name, "GHeart", 6))
        return 1;
    if (!memcmp(obj->name, "GThigh", 6))
        return 2;
    if (!memcmp(obj->name, "GShin", 5))
        return 3;
    if (!memcmp(obj->name, "GArm", 4))
        return 4;
    if (!memcmp(obj->name, "GHand", 5))
        return 5;
    return 0;
}

/* The key pair and the fraction between them at time, as TransformAndDrawObject finds them. */
static void limb_keys(const s32 *times, s32 stride, s32 n, f32 time, s32 *from, s32 *to, f32 *t) {
    s32 i;
    *from = *to = n - 1;
    *t = 1.0f;
    for (i = 0; i < n; i++) {
        s32 ki = *(const s32 *)((const u8 *)times + i * stride);
        if (time < ki) {
            if (i > 0) {
                s32 k0 = *(const s32 *)((const u8 *)times + (i - 1) * stride);
                *from = i - 1;
                *to = i;
                *t = (time - k0) / (f32)abs(ki - k0);
            }
            return;
        }
    }
}

/* An object's joint offset and its turn at time, as a row-vector matrix (3 by 3). */
static void limb_pose(Object *o, f32 time, f32 pos[3], f32 rot[3][3]) {
    s32 from, to, r, c;
    f32 t, m[4][4];
    Quat q;
    pos[0] = pos[1] = pos[2] = 0.0f;
    if (o->numPosKeys >= 1) {
        limb_keys(&o->posKeys[0].time, sizeof(PosKey), o->numPosKeys, time, &from, &to, &t);
        pos[0] = o->posKeys[from].pos.x + (o->posKeys[to].pos.x - o->posKeys[from].pos.x) * t;
        pos[1] = o->posKeys[from].pos.y + (o->posKeys[to].pos.y - o->posKeys[from].pos.y) * t;
        pos[2] = o->posKeys[from].pos.z + (o->posKeys[to].pos.z - o->posKeys[from].pos.z) * t;
    }
    if (o->numRotKeys >= 2) {
        limb_keys(&o->rotKeys[0].time, sizeof(RotKey), o->numRotKeys, time, &from, &to, &t);
        QuatSlerp(&o->rotKeys[from].q, &o->rotKeys[to].q, t, &q);
        QuaternionToMatrix(&q, m);
    } else if (o->numRotKeys == 1) {
        QuaternionToMatrix(&o->rotKeys[0].q, m);
    } else {
        for (r = 0; r < 4; r++)
            for (c = 0; c < 4; c++)
                m[r][c] = r == c ? 1.0f : 0.0f;
    }
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            rot[r][c] = m[r][c];
}

/* v times the row-vector matrix m, in place. */
static void limb_mul(f32 v[3], f32 m[3][3]) {
    f32 x = v[0] * m[0][0] + v[1] * m[1][0] + v[2] * m[2][0];
    f32 y = v[0] * m[0][1] + v[1] * m[1][1] + v[2] * m[2][1];
    f32 z = v[0] * m[0][2] + v[1] * m[1][2] + v[2] * m[2][2];
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

/* a = b times c (3 by 3). */
static void limb_mat(f32 a[3][3], f32 b[3][3], f32 c[3][3]) {
    s32 r, k;
    for (r = 0; r < 3; r++)
        for (k = 0; k < 3; k++)
            a[r][k] = b[r][0] * c[0][k] + b[r][1] * c[1][k] + b[r][2] * c[2][k];
}

/* A long leg's thigh turn rot at time, held to LIMB_SWING: the line from the hip to the foot (85 below the knee in the
   shin's frame) turns about the hip to within LIMB_SWING of straight down. up maps the thigh's parent's frame to the
   body's parent's (the glove's). The thigh and its turn go in limbThighObj and limbThighRot. */
static void limb_swing(Object *o, f32 time, f32 rot[3][3], f32 up[3][3]) {
    f32 b[3], to[3], c, h, l, turn[3][3], t1[3][3], t2[3][3];
    s32 r, q, n;
    if (o->child != NULL && limb_kind(o->child) == 3) {
        f32 srot[3][3];
        limb_pose(o->child, time, to, srot);
        b[0] = 0.0f;
        b[1] = -85.0f;
        b[2] = 0.0f;
        limb_mul(b, srot);
        for (r = 0; r < 3; r++)
            b[r] += to[r];
    } else {
        limb_dir(o, 2, b);
    }
    limb_mul(b, rot);
    limb_mul(b, up);
    l = sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
    if (l <= 0.0f)
        l = 1.0f;
    for (r = 0; r < 3; r++)
        b[r] /= l;
    c = -b[1];
    h = sqrtf(b[0] * b[0] + b[2] * b[2]);
    if (c < LIMB_SWING) {
        /* The hip-to-foot line in the glove's frame, turned up or down to LIMB_SWING from down, toward the same
           side. */
        f32 s = sqrtf(1.0f - LIMB_SWING * LIMB_SWING);
        to[0] = h > 0.001f ? b[0] / h * s : 0.0f;
        to[1] = -LIMB_SWING;
        to[2] = h > 0.001f ? b[2] / h * s : s;
        limb_turn(b, to, turn);
        /* rot, then into the glove's frame, the turn there, and back: rot * up * turn * up^T. */
        limb_mat(t1, rot, up);
        limb_mat(t2, t1, turn);
        for (r = 0; r < 3; r++)
            for (q = 0; q < 3; q++)
                rot[r][q] = t2[r][0] * up[q][0] + t2[r][1] * up[q][1] + t2[r][2] * up[q][2];
    }
    for (n = 0; n < 2; n++)
        if (limbThighObj[n] == NULL || limbThighObj[n] == o) {
            limbThighObj[n] = o;
            for (r = 0; r < 3; r++)
                for (q = 0; q < 3; q++)
                    limbThighRot[n][r][q] = rot[r][q];
            return;
        }
}

/* The deepest drop of a leg under the body, in the body's parent's frame: from each thigh's joint down through the
   knee to the foot, 85 below the knee in the shin's frame, at time. up maps o's parent's frame to the body's parent's.
   A long thigh is held by limb_swing. */
static void limb_drop(Object *o, f32 time, f32 up[3][3], f32 *drop) {
    for (; o != NULL; o = o->sibling) {
        f32 pos[3], rot[3][3], chain[3][3];
        limb_pose(o, time, pos, rot);
        if (limb_kind(o) == 2 && limbLeg > 1.0f)
            limb_swing(o, time, rot, up);
        limb_mat(chain, rot, up);
        if (limb_kind(o) == 2 && o->child != NULL && limb_kind(o->child) == 3) {
            Object *shin = o->child;
            f32 knee[3], srot[3][3], foot[3] = {0.0f, -85.0f, 0.0f};
            limb_pose(shin, time, knee, srot);
            limb_mul(foot, srot);
            foot[0] += knee[0];
            foot[1] += knee[1];
            foot[2] += knee[2];
            limb_mul(foot, chain);
            if (-foot[1] > *drop)
                *drop = -foot[1];
        } else if (o->child != NULL) {
            limb_drop(o->child, time, chain, drop);
        }
    }
}

/* v made 1 long; 0 when it has no length. */
static f32 limb_unit(f32 v[3]) {
    f32 l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    s32 r;
    if (l > 0.0f)
        for (r = 0; r < 3; r++)
            v[r] /= l;
    return l;
}

/* rot turned in the glove's frame by turn: rot * up * turn * up^T. up maps rot's parent's frame to the glove's. */
static void limb_turn_in(f32 rot[3][3], f32 up[3][3], f32 turn[3][3]) {
    f32 t1[3][3], t2[3][3];
    s32 r, q;
    limb_mat(t1, rot, up);
    limb_mat(t2, t1, turn);
    for (r = 0; r < 3; r++)
        for (q = 0; q < 3; q++)
            rot[r][q] = t2[r][0] * up[q][0] + t2[r][1] * up[q][1] + t2[r][2] * up[q][2];
}

/* The long legs of a body that lies flat. body is the body's object at time, at pos with the turn rot (in the glove's
   frame), and w is how flat it lies: 0 upright, 1 flat. The legs hang behind the body, on the side away from its
   head. A body between upright and flat takes its upright legs (as limb_swing left them) that part of the way. The
   feet stay LIMB_CLEAR above the floor: legs that would reach lower have their downward parts cut, down to the level
   line or a little above it. It sets the thighs' and the shins' turns. It returns the body's lift: the upright lift,
   less by w. A flat body stays where the game's pose puts it. */
static f32 limb_flat(Object *body, f32 time, f32 pos[3], f32 rot[3][3], f32 lift, f32 w) {
    static const f32 down[3] = {0.0f, -1.0f, 0.0f};
    f32 back[3] = {-rot[1][0], 0.0f, -rot[1][2]}, floor = -LIMB_FEET - limbAir + LIMB_CLEAR;
    Object *o;
    s32 r, n;
    lift *= 1.0f - w;
    if (limb_unit(back) < 0.001f) {
        back[0] = 0.0f;
        back[2] = -1.0f;
    }
    for (o = body->child; o != NULL; o = o->sibling) {
        Object *shin = o->child;
        f32 tpos[3], trot[3][3], kpos[3], srot[3][3], hip[3], chain[3][3], sch[3][3], turn[3][3];
        f32 curT[3], curS[3], dT[3], dS[3], bT[3], bS[3], lt, ls, lo = -0.6f, hi = 1.0f;
        s32 i;
        if (limb_kind(o) != 2 || shin == NULL || limb_kind(shin) != 3)
            continue;
        for (n = 0; n < 2 && limbThighObj[n] != o; n++)
            ;
        if (n == 2)
            continue;
        /* The hip in the glove's frame, and the thigh and the shin as limb_swing left them. */
        limb_pose(o, time, tpos, trot);
        limb_mul(tpos, rot);
        for (r = 0; r < 3; r++)
            hip[r] = pos[r] + tpos[r];
        hip[1] += lift;
        limb_pose(shin, time, kpos, srot);
        limb_mat(chain, limbThighRot[n], rot);
        for (r = 0; r < 3; r++)
            curT[r] = kpos[r];
        lt = limbLeg * limb_unit(curT);
        limb_mul(curT, chain);
        limb_mat(sch, srot, chain);
        for (r = 0; r < 3; r++)
            curS[r] = down[r];
        limb_mul(curS, sch);
        ls = limbLeg * 85.0f;
        /* The flat legs, and the upright ones that part of the way. The thigh hangs 45 degrees below the level line.
           The knee bends 40 degrees toward the body's back: down for a body that faces up, up for one that faces
           down. */
        {
            f32 bend[3] = {-rot[2][0], -rot[2][1], -rot[2][2]}, a;
            for (r = 0; r < 3; r++)
                dT[r] = back[r] * 0.707f + down[r] * 0.707f;
            a = bend[0] * dT[0] + bend[1] * dT[1] + bend[2] * dT[2];
            for (r = 0; r < 3; r++)
                bend[r] -= a * dT[r];
            if (limb_unit(bend) < 0.001f)
                for (r = 0; r < 3; r++)
                    bend[r] = down[r];
            for (r = 0; r < 3; r++)
                dS[r] = dT[r] * 0.766f + bend[r] * 0.643f;
        }
        for (r = 0; r < 3; r++) {
            bT[r] = curT[r] * (1.0f - w) + dT[r] * w;
            bS[r] = curS[r] * (1.0f - w) + dS[r] * w;
        }
        limb_unit(bT);
        limb_unit(bS);
        /* A foot under the floor: the legs' downward parts are cut by a factor, found by halves between 1 and -0.6. */
        if (hip[1] + lt * bT[1] + ls * bS[1] < floor) {
            for (i = 0; i < 10; i++) {
                f32 s = (lo + hi) * 0.5f, a[3] = {bT[0], bT[1] * s, bT[2]}, b[3] = {bS[0], bS[1] * s, bS[2]};
                limb_unit(a);
                limb_unit(b);
                if (hip[1] + lt * a[1] + ls * b[1] < floor)
                    hi = s;
                else
                    lo = s;
            }
            bT[1] *= lo;
            bS[1] *= lo;
            limb_unit(bT);
            limb_unit(bS);
        }
        /* The thigh turned onto bT, then the shin onto bS under the turned thigh. */
        limb_turn(curT, bT, turn);
        limb_turn_in(limbThighRot[n], rot, turn);
        limb_mat(chain, limbThighRot[n], rot);
        limb_mat(sch, srot, chain);
        for (r = 0; r < 3; r++)
            curS[r] = down[r];
        limb_mul(curS, sch);
        limb_turn(curS, bS, turn);
        limb_turn_in(srot, chain, turn);
        limbShinObj[n] = shin;
        for (r = 0; r < 3; r++)
            for (i = 0; i < 3; i++)
                limbShinRot[n][r][i] = srot[r][i];
    }
    return lift;
}

/* The body's lift for legs limbLeg long at time: their extra length below the body at this pose. A body that lies
   flat has its legs from limb_flat. */
static f32 limb_lift(Object *root, f32 time) {
    Object *o;
    f32 drop = 0.0f;
    limbThighObj[0] = limbThighObj[1] = NULL;
    limbShinObj[0] = limbShinObj[1] = NULL;
    for (o = root; o != NULL; o = o->sibling)
        if (limb_kind(o) == 1) {
            f32 pos[3], rot[3][3], w;
            limb_pose(o, time, pos, rot);
            if (o->child != NULL)
                limb_drop(o->child, time, rot, &drop);
            /* How flat the body lies: its head's direction from straight up. Upright to 37 degrees, flat from 66. */
            w = (0.8f - rot[1][1]) * 2.5f;
            if (w > 0.0f && limbLeg > 1.0f && o->child != NULL)
                return limb_flat(o, time, pos, rot, (limbLeg - 1.0f) * drop, w > 1.0f ? 1.0f : w);
            break;
        }
    return (limbLeg - 1.0f) * drop;
}

/* The direction a limb's part is stretched along, in its own frame: down for a shin, toward the next joint for a
   thigh or an arm, and along its own joint offset for a hand. */
static void limb_dir(Object *obj, s32 kind, f32 d[3]) {
    f32 l;
    d[0] = 0.0f;
    d[1] = -1.0f;
    d[2] = 0.0f;
    if ((kind == 2 || kind == 4) && obj->child != NULL && obj->child->numPosKeys > 0) {
        d[0] = obj->child->posKeys[0].pos.x;
        d[1] = obj->child->posKeys[0].pos.y;
        d[2] = obj->child->posKeys[0].pos.z;
    } else if (kind == 5 && obj->numPosKeys > 0) {
        d[0] = obj->posKeys[0].pos.x;
        d[1] = obj->posKeys[0].pos.y;
        d[2] = obj->posKeys[0].pos.z;
    }
    l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (l > 0.0f) {
        d[0] /= l;
        d[1] /= l;
        d[2] /= l;
    }
}

/* The length of a limb's part along its bone, in model units: to the next joint for a thigh or an arm, and to the
   foot (85 below the knee, as limb_drop measures it) for a shin. */
static f32 limb_len(Object *obj, s32 kind) {
    if ((kind == 2 || kind == 4) && obj->child != NULL && obj->child->numPosKeys > 0) {
        Vec3 *p = &obj->child->posKeys[0].pos;
        return sqrtf(p->x * p->x + p->y * p->y + p->z * p->z);
    }
    return kind == 3 ? 85.0f : 0.0f;
}

u32 UpdateCRC(char *ptr);
extern PTR32(ObjectInstance) crystalBall;
extern PTR32(ObjectInstance) crystalBallBit;
extern PTR32(ObjectInstance) snowBallBit;
extern PTR32(ObjectInstance) boulderBit;
extern PTR32(ObjectInstance) icicleBit;
extern PTR32(ObjectInstance) bombExplosion;
extern PTR32(ObjectInstance) frogObj;
extern Actor extraBall[3];
extern Actor plaster[4];
extern s32 actbehave;
extern s32 actcoll;
extern ShadowVtx shadvtx;
extern PTR32(u8) tempObjectPtr;
extern PTR32(Object) tempObjectPtr2;
extern f32 D_80284D74[4][4];
extern s32 texmode;
extern f32 texval1;
extern f32 texval2;
extern s32 frameCount;
f32 SineWave(f32 freq, f32 phase, s32 base);
extern Vec3 actorScale;
extern PTR32(Mtx) staticObjectMtx;
extern Vec3 parentScaleStack[];
extern s32 parentScaleStackLevel;
extern s32 matrixStackCount;
extern u8 calcMtx;
extern u8 staticObj;
extern u8 noClip;
extern u8 gamePaused;
extern u8 animateActors;
extern PTR32(Actor) currentDrawActor;
extern s16 xluOverride;

void PushMatrix(f32 mf[4][4]);
void PopMatrix(void);
void ComputeResultMatrix(void);
void QuaternionToMatrix(Quat *q, f32 mf[4][4]);
void QuatSlerp(Quat *src1, Quat *sp2, f32 t, Quat *dquat);
void MatrixToQuaternion(f32 mf[4][4], Quat *q);

void QuaternionMultiply(Quat *dest, Quat *src1, Quat *src2);

INCLUDE_ASM("asm/nonmatchings/object", pad_801425C8);

extern ActorList distList;
extern Vtx objectsVtx[2][800];
extern PTR32(Vtx) vtxPtr;
extern u8 myMicrocode;
extern u8 UseUCode;
extern u8 UseZMode;
extern u8 draw_buffer;
extern u8 aiSurf;
extern s8 mirrorTextures;
extern PTR32(Actor) foregroundObjects[10];
extern Debris debris[120];
extern s32 numForegroundObjects;
f32 DistanceBetweenPointsSquared(Vec3 *v1, Vec3 *v2);
void InitDisplayLists(void);
void SetRenderMode(void);
/* g64coopdx: the start screen (g64title.c) and the depth clear for it (main.c). */
s32 G64TitleDepth(Actor *a);
s32 G64TitleOutline(Actor *a);
s32 G64TitleOver(void);
void G64TitlePanelsDraw(void);
void G64ClearDepth(void);
void SetupViewing(void);
void ApplyGlobalTransformations(void);
void ProcessBackgroundLights(Actor *actor);
void ClearViewing(void);
void CleanupAndSendDisplayList(s32 flag, s32 flags);
extern u8 changeRenderMode;
extern u8 transparentSurf;
extern u8 xluSurf;
extern s16 xluFact;
struct Platform *TagToFirstPlatform(s32 tag);

s32 InitObject(PTR32(Object) *objp, s16 flags) {
    s32 size = *(s32 *)tempObjectPtr;

    *objp = tempObjectPtr2 = (Object *)(tempObjectPtr + 4);
    if ((*objp)->initialised) {
        return 0;
    }
    (*objp)->flags = flags;
    (*objp)->mesh = (Mesh *)(tempObjectPtr + (u32)(*objp)->mesh);
    (*objp)->scaleKeys = (PosKey *)(tempObjectPtr + (u32)(*objp)->scaleKeys);
    (*objp)->posKeys = (PosKey *)(tempObjectPtr + (u32)(*objp)->posKeys);
    (*objp)->rotKeys = (RotKey *)(tempObjectPtr + (u32)(*objp)->rotKeys);
    (*objp)->mesh->verts = (Vec3 *)(tempObjectPtr + (u32)(*objp)->mesh->verts);
    (*objp)->mesh->faces = (s16(*)[3])(tempObjectPtr + (u32)(*objp)->mesh->faces);
    tempObjectPtr += size;
    if ((*objp)->child) {
        InitObject(&(*objp)->child, flags);
    }
    if ((*objp)->sibling) {
        InitObject(&(*objp)->sibling, flags);
    }
    (*objp)->initialised = TRUE;
    return size;
}

void InitActorStructures(Actor *tempActor, s32 initFlags) {
    char name[24];
    s32 i;

    tempActor->scale.x = tempActor->scale.y = tempActor->scale.z = 1.0f;
    if (initFlags & 1) {
        sprintf(name, "ActBeh%d", actbehave++);
        tempActor->phys = (ActorPhysics *)JallocAlloc(sizeof(ActorPhysics), 1, name);
        tempActor->phys->bottomDiv = 2.5f;
    }
    if (initFlags & 2) {
        sprintf(name, "ActCol%d", actcoll++);
        tempActor->obj = (ActorObject *)JallocAlloc(sizeof(ActorObject), 1, name);
        tempActor->obj->numSpheres = 1;
        tempActor->obj->spheres[0].flags = 32;
        for (i = 0; i < 4; i++) {
            tempActor->obj->planes[i] = NULL;
            tempActor->obj->contactCount[i] = 0;
        }
    }
    if ((initFlags & 4) && tempActor->inst && tempActor->inst->anim) {
        tempActor->anim = (AnimState *)JallocAlloc(sizeof(AnimState), 1, "Act_Anim");
        InitActorAnim(tempActor);
    }
    if (initFlags & 8) {
        tempActor->shadow = (ActorShadow *)JallocAlloc(sizeof(ActorShadow), 1, "Act_Shad");
        tempActor->shadow->shadow = shadvtx;
        tempActor->shadow->shadowAlpha = tempActor->shadow->shadowTarget = 255;
        tempActor->shadow->shadowStep = 10;
    }
    if (initFlags & 16) {
        tempActor->state = (ActorState *)JallocAlloc(sizeof(ActorState), 1, "Act_Stats");
        tempActor->state->index = -1;
        tempActor->state->squash = 0;
        tempActor->state->squashXZ = 1.0f;
        tempActor->state->squashY = 1.0f;
    }
    tempActor->active = 1;
    tempActor->alpha = 100;
}

void InitActor(Actor *tempActor, char *name, f32 x, f32 y, f32 z, s32 initFlags) {
    FindObject(&tempActor->inst, UpdateCRC(name), name, 1);
    if (tempActor->inst) {
        InitActorStructures(tempActor, initFlags);
        tempActor->pos.x = x;
        tempActor->pos.y = y;
        tempActor->pos.z = z;
        tempActor->scale.x = tempActor->scale.y = tempActor->scale.z = 1.0f;
        tempActor->rotQuat = zeroQuat;
    }
}

void InitObjects(void) {
    char name[16];
    Actor *actor;
    s32 i;

    actor = &hand;
    actor->next = NULL;
    actor->flags |= 4;
    if (gameInfo.level == SPACEBOSS3) {
        InitActor(actor, "robot.ndo", 0.0f, 0.0f, 0.0f, -1);
        actor->scale.x = actor->scale.y = actor->scale.z = 0.5f;
        MakeUniqueActor(actor, 38);
    } else {
        if (gameInfo.level == FLYTHRU || gameInfo.level == FLYTHRU2) {
            InitActor(actor, "hoop.ndo", 0.0f, 0.0f, 0.0f, -1);
        } else {
            InitActor(actor, "goodglov.ndo", 0.0f, 0.0f, 0.0f, -1);
        }
        actor->scale.x = actor->scale.y = actor->scale.z = 0.05f;
    }
    AddActor(actor);
    actor = &ball;
    actor->next = NULL;
    actor->flags |= 4;
    InitActor(actor, "gball.ndo", 0.0f, 0.0f, 0.0f, 0x1A);
    AddActor(actor);
    actor->scale.x = actor->scale.y = actor->scale.z = 0.05f;
    sprintf(name, "crystalball.ndo");
    FindObject(&crystalBall, UpdateCRC(name), name, 0);
    sprintf(name, "ballbit.ndo");
    FindObject(&crystalBallBit, UpdateCRC(name), name, 0);
    sprintf(name, "snowbit.ndo");
    FindObject(&snowBallBit, UpdateCRC(name), name, 0);
    sprintf(name, "boulderbit.ndo");
    FindObject(&boulderBit, UpdateCRC(name), name, 0);
    sprintf(name, "frag.ndo");
    FindObject(&icicleBit, UpdateCRC(name), name, 0);
    sprintf(name, "explosion.ndo");
    FindObject(&bombExplosion, UpdateCRC(name), name, 0);
    sprintf(name, "nmefrog.ndo");
    FindObject(&frogObj, UpdateCRC(name), name, 0);
    for (i = 0; i < 3; i++) {
        actor = &extraBall[i];
        actor->next = NULL;
        actor->flags |= 4;
        InitActor(actor, "gball.ndo", 0.0f, 0.0f, 0.0f, 0);
        actor->scale.x = actor->scale.y = actor->scale.z = 0.022222223f;
    }
    for (i = 0; i < 4; i++) {
        actor = &plaster[i];
        actor->next = NULL;
        actor->flags |= 4;
        InitActor(actor, "plaster.ndo", 0.0f, 0.0f, 0.0f, 0x10);
        actor->scale.x = actor->scale.y = actor->scale.z = 0.05f;
    }
    for (i = 0; i < 30; i++) {
        if (!standardBullets[i].numSprites) {
            FindObject(&standardBullets[i].inst, UpdateCRC(standardBullets[i].name), standardBullets[i].name, 0);
        }
    }
}

void CalculateStaticMatrices(void) {
    f32 rotmat[4][4];
    f32 scalemat[4][4];
    f32 transmat[4][4];
    Actor *ptr;
    f32 z;

    for (ptr = actorList.head.next; ptr != &actorList.head; ptr = ptr->next) {
        // unknown construct; the non-static case must come before the type test (reached by a
        // backward jump). The static case falls straight into the loop step. This gives
        // the ROM's branch-likely for the `inst` test; a plain if/else does not.
        if (0) {
        notStatic:
            ptr->staticMtx = NULL;
            continue;
        }
        if (ptr->type != LANDSCAPE_ACTOR) {
            goto notStatic;
        }
        if (ptr->inst) {
            JallocFree(&ptr->staticMtx);
        }
        ptr->staticMtx = (Mtx *)JallocAlloc(sizeof(Mtx), 1, "statMtx");
        z = ptr->pos.z;
        // probably a macro in the original; the do-while changes the ROM's code
        do {
            guTranslateF(transmat, ptr->pos.x, ptr->pos.y, z);
            PushMatrix(transmat);
            QuaternionToMatrix(&ptr->rotQuat, rotmat);
            PushMatrix(rotmat);
            guScaleF(scalemat, ptr->scale.x, ptr->scale.y, ptr->scale.z);
            PushMatrix(scalemat);
            ComputeResultMatrix();
            guMtxF2L(D_80284D74, ptr->staticMtx);
            PopMatrix();
            PopMatrix();
            PopMatrix();
        } while (0);
    }
}

/* DrawActor, with the marks of a host's drawing (porthooks.h) around it. */
#define DRAW_MARKED(actor)                                                                                          \
    do {                                                                                                            \
        if (port_draw_mark_hook != NULL) {                                                                          \
            port_draw_mark_hook(PORT_DRAW_ACTOR, (actor));                                                          \
        }                                                                                                           \
        DrawActor(actor);                                                                                           \
        if (port_draw_mark_hook != NULL) {                                                                          \
            port_draw_mark_hook(PORT_DRAW_ACTOR_END, NULL);                                                         \
        }                                                                                                           \
    } while (0)

void CreateObjects(void) {
    Actor *ptr;
    struct Bullet *bullet;
    GameSprite *sprite;
    s32 i;

    StartTimer(3, "NEAR");
    if (ballControl.numPlasters) {
        UpdatePlasters();
    }
    distList.count = 0;
    distList.head.distNext = distList.head.distPrev = &distList.head;
    for (ptr = actorList.head.next; ptr != &actorList.head; ptr = ptr->next) {
        ptr->distSq = DistanceBetweenPointsSquared(&ptr->pos, &camera.pos);
        AddActorToDistList(ptr);
    }
    EndTimer(3);
    objectMatrix = 0;
    UseZMode = 1;
    noClip = 0;
    vtxPtr = objectsVtx[draw_buffer];
    StartTimer(3, "NEAR");
    UseUCode = myMicrocode;
    InitDisplayLists();
    SetRenderMode();
    SetupViewing();
    ApplyGlobalTransformations();
    if (fog.on) {
        gDPSetFogColor(glistp++, fog.r, fog.g, fog.b, 255);
        /* g64coopdx: the macro divides by the fog's depth, which a level pack's file can make 0 under water
           (overlay.c). */
        gSPFogPosition(glistp++, fog.min, fog.max != fog.min ? fog.max : fog.min + 1);
    }
    /* g64coopdx: the start screen over a level (G64TitleOver) draws only its bars, glove and ball. */
    if (G64TitleOver()) {
        goto foreground;
    }
    for (ptr = distList.head.distNext; ptr != &distList.head; ptr = ptr->distNext) {
        if (!(ptr->inst->obj->flags & 2) && !(ptr->inst->obj->flags & 0x80)) {
            /* g64coopdx: the basketball arena hides the level (g64hoops.c). */
            if (G64HoopsHideActor(ptr)) {
                continue;
            }
            if (!(ptr->inst->obj->flags & 8)) {
                ProcessBackgroundLights(ptr);
            }
            DRAW_MARKED(ptr);
        }
    }
    for (i = 0; i < 120; i++) {
        if (debris[i].active && debris[i].inst) {
            ProcessBackgroundLights((Actor *)&debris[i]);
            DrawActor((Actor *)&debris[i]);
        }
    }
    for (bullet = bulletList.head.next; bullet != &bulletList.head; bullet = bullet->next) {
        if (bullet->actor.inst != NULL && !(bullet->actor.inst->obj->flags & 2)) {
            ProcessBackgroundLights(&bullet->actor);
            DrawActor(&bullet->actor);
        }
    }
    if (spriteList.count) {
        sprite = PrintSpritesOpaque();
        UseUCode = myMicrocode;
        gDPPipeSync(glistp++);
        InitDisplayLists();
        SetRenderMode();
        SetupViewing();
        ApplyGlobalTransformations();
    }
    for (ptr = distList.head.distPrev; ptr != &distList.head; ptr = ptr->distPrev) {
        if ((ptr->inst->obj->flags & 2) && !(ptr->inst->obj->flags & 0x80)) {
            if (G64HoopsHideActor(ptr)) {
                continue;
            }
            if (!(ptr->inst->obj->flags & 8)) {
                ProcessBackgroundLights(ptr);
            }
            DRAW_MARKED(ptr);
        }
    }
    for (bullet = bulletList.head.next; bullet != &bulletList.head; bullet = bullet->next) {
        if (bullet->actor.inst != NULL && (bullet->actor.inst->obj->flags & 2)) {
            ProcessBackgroundLights(&bullet->actor);
            DrawActor(&bullet->actor);
        }
    }
    if (spriteList.count) {
        PrintSpritesTranslucent(sprite);
    }
    if (gameInfo.mode == 4 || gameInfo.mode == 5) {
        DrawHelper();
        aiSurf = 1;
        for (ptr = distList.head.distNext; ptr != &distList.head; ptr = ptr->distNext) {
            if (ptr->inst->obj->flags & 0x80) {
                if (!(ptr->inst->obj->flags & 8)) {
                    ProcessBackgroundLights(ptr);
                }
                SetAIRenderMode(ptr->alpha);
                DRAW_MARKED(ptr);
            }
        }
        aiSurf = 0;
        mirrorTextures = 1;
        {
            /* g64coopdx: practice's Hide objects, in a view draw only (g64prview.c). */
            Gfx *from = glistp;
            ProcessShadows();
            G64PracticeHideCall(G64_HIDE_SHADOWS, from);
            from = glistp;
            DrawFootprints();
            G64PracticeHideCall(G64_HIDE_FOOTPRINTS, from);
            from = glistp;
            UpdateLightning();
            G64PracticeHideCall(G64_HIDE_LIGHTNING, from);
            from = glistp;
            DrawBlurs();
            G64PracticeHideCall(G64_HIDE_TRAILS, from);
        }
        /* g64coopdx: a script's surface over the level (g64mods.c). */
        G64ModsDrawSurface();
        /* g64coopdx: the extra game modes' lines between gloves (g64rules.c). */
        G64RulesDraw();
        mirrorTextures = 0;
    }
foreground:
    ClearViewing();
    noClip = 1;
    SetRenderMode();
    for (i = 0; i < numForegroundObjects; i++) {
        foregroundObjects[i]->distSq = 0;
        if (!(foregroundObjects[i]->inst->obj->flags & 8)) {
            ProcessBackgroundLights(foregroundObjects[i]);
        }
        /* g64coopdx: the game draws its foreground objects without the depth buffer. The start screen's glove and
           ball are solid models: they are drawn with it, on a cleared one, as a level draws its actors. */
        if (G64TitleDepth(foregroundObjects[i])) {
            G64ClearDepth();
            UseZMode = 1;
            SetRenderMode();
        }
        DrawActor(foregroundObjects[i]);
    }
    if (UseZMode) {
        UseZMode = 0;
    }
    /* g64coopdx: the start screen's panels, over a level (g64title.c). */
    if (G64TitleOver()) {
        G64TitlePanelsDraw();
    }
    CleanupAndSendDisplayList(0, 0);
    EndTimer(3);
    gDPPipeSync(glistp++);
    gDPSetCycleType(glistp++, G_CYC_1CYCLE);
}

void DrawActor(Actor *ptr) {
    f32 rotmat[4][4];
    f32 scalemat[4][4];
    f32 transmat[4][4];
    Quat tempQ;
    f32 animTime = 0.0f;
    s32 animating;
    /* g64coopdx: a hide-and-seek prop's glove is drawn at the prop's height, with the prop's own turn and no squash
       (g64hide.c). Its place is game state, so it is also drawn when the glove itself is out of sight. */
    Vec3 posePos;
    Quat poseQ;
    s32 posed = G64HidePose(ptr, &posePos, &poseQ);
    s32 squashed;

    staticObjectMtx = ptr->staticMtx;
    if (staticObjectMtx != NULL && !calcMtx) {
        staticObj = TRUE;
    } else {
        staticObj = FALSE;
    }
    /* g64coopdx: another player's glove and ball (g64players.c) animate even out of this camera's sight. The game's
       state comes from one camera on every machine, and that player's own view must not freeze them. */
    if (!noClip && !G64IsProxy(ptr) && !G64HoopsActor(ptr) && !G64PodActor(ptr) && !posed && !IsActorVisible(ptr)) {
        return;
    }
    animating = !gamePaused && animateActors
        && (ptr->state == NULL || ptr->state->index == -1 || enemies[ptr->state->index].brain.spellTimer[0] == 0);
    /* The animation steps once per original frame, in ticks. The updates in between draw the pose part of the way
       to the next step (AnimDrawTime). */
    if (animating && deltaTick) {
        UpdateAnimations(ptr);
    }
    if (!ptr->alpha) {
        return;
    }
    /* g64coopdx: the pilot of a pod in the camera's way (g64pod.c). */
    if (G64PodActorHidden(ptr)) {
        return;
    }
    matrixStackCount = 0;
    squashed = !posed && ptr->state != NULL && ptr->state->squash != 0.0f;
    if (calcMtx == TRUE || !staticObj) {
        if (posed) {
            guTranslateF(transmat, posePos.x, posePos.y, posePos.z);
        } else {
            guTranslateF(transmat, ptr->pos.x, ptr->pos.y, ptr->pos.z);
        }
        PushMatrix(transmat);
        if (squashed) {
            guScaleF(scalemat, ptr->state->squashXZ, ptr->state->squashY, ptr->state->squashXZ);
            QuaternionToMatrix(&ptr->state->squashQ, rotmat);
            guMtxCatF(scalemat, rotmat, scalemat);
            PushMatrix(scalemat);
            tempQ = ptr->state->squashQ;
            tempQ.w = -tempQ.w;
            QuaternionToMatrix(&tempQ, transmat);
            PushMatrix(transmat);
        }
        QuaternionToMatrix(posed ? &poseQ : &ptr->rotQuat, rotmat);
        PushMatrix(rotmat);
        actorScale.x = ptr->scale.x;
        actorScale.y = ptr->scale.y;
        actorScale.z = ptr->scale.z;
        parentScaleStack[0].x = parentScaleStack[0].y = parentScaleStack[0].z = 1.0f;
        parentScaleStackLevel = 0;
        animTime = 0.0f;
        if (ptr->anim != NULL && ptr->anim->anims != NULL) {
            animTime = animating ? AnimDrawTime(ptr->anim) : ptr->anim->time;
        }
    }
    currentDrawActor = ptr;
    xluOverride = ptr->alpha;
    {
        /* g64coopdx: a hider of a hide-and-seek mode drawn as an object of the level, or not drawn (g64hide.c). Such
           a model has no player's color and no player's textures. */
        f32 hideTime = 0.0f;
        f32 hideSize = 1.0f;
        Object *hideModel = G64HideModel(ptr, &hideTime, &hideSize);
        /* g64coopdx: the basketball mode's parked balls aren't drawn (g64hoops.c). */
        if (hideModel == NULL) {
            hideModel = G64HoopsModel(ptr, &hideTime, &hideSize);
        }
        /* g64coopdx: a pod racer's pilot drawn with its racer's model (g64pod.c). */
        if (hideModel == NULL) {
            hideModel = G64PodModel(ptr, &hideTime, &hideSize);
        }
        /* g64coopdx: each player's glove and ball in that player's color, through the renderer's tint (gfx_dl.c). */
        u32 tint = hideModel != NULL ? 0 : G64ActorTint(ptr);
        /* g64coopdx: the custom option CHRISTMAS: the renderer puts snow on the ground and ice on the water
           (G_NOOP 8 in gfx_dl.c). */
        s32 xmas = hideModel != NULL ? 0 : G64XmasDrawKind(ptr);
        if (xmas == 2) {
            f32 thin[4];
            s32 k;
            s32 j;
            for (k = 0; G64XmasThin(ptr, k, thin); k++) {
                for (j = 0; thin[3] != 0.0f && j < 3; j++) {
                    glistp->words.w0 = 0xC0000009;
                    memcpy(&glistp->words.w1, &thin[j == 0 ? 0 : j + 1], 4);
                    glistp++;
                }
            }
        }
        if (xmas) {
            glistp->words.w0 = 0xC0000008;
            glistp->words.w1 = (u32)xmas;
            glistp++;
        }
        if (tint) {
            glistp->words.w0 = 0xC0000000;
            glistp->words.w1 = 0x67000000 | tint;
            glistp++;
        }
        /* g64coopdx: another player's glove and ball with that player's own textures (a power-up's or a spell's
           look). The renderer puts one texture word for another until the clearing word (gfx_dl.c). */
        u32 texFrom[4];
        u32 texTo[4];
        s32 textures;
        s32 t;
        /* g64coopdx: a player's glove or ball in the model they chose (g64models.c), with its own textures. */
        f32 modelTime = animTime;
        f32 modelSize = 1.0f;
        Object *model = hideModel;
        if (model != NULL) {
            modelTime = hideTime;
            modelSize = hideSize;
        } else {
            model = G64ActorModel(ptr, &modelTime, &modelSize);
        }
        if (model != NULL) {
            actorScale.x *= modelSize;
            actorScale.y *= modelSize;
            actorScale.z *= modelSize;
            textures = 0;
        } else {
            textures = G64ActorTextures(ptr, texFrom, texTo, 4);
        }
        /* g64coopdx: a basketball player's glove with the BIG power-up is drawn larger (g64hoops.c). */
        {
            f32 hoopsSize = G64HoopsSize(ptr);
            actorScale.x *= hoopsSize;
            actorScale.y *= hoopsSize;
            actorScale.z *= hoopsSize;
        }
        /* g64coopdx: an extra game mode's sizes of gloves, balls and enemies in the draw (g64chaos.h). */
        if (G64ChaosDrawsActors()) {
            f32 cx, cy, cz;
            G64ChaosDrawScale(ptr, &cx, &cy, &cz);
            actorScale.x *= cx;
            actorScale.y *= cy;
            actorScale.z *= cz;
        }
        /* g64coopdx: the basketball sim's gloves with longer arms and legs, in a view draw only (g64hoops.c). */
        if (model == NULL && ptr->inst->obj != NULL && G64HoopsLimbs(ptr, &limbLeg, &limbArm, &limbHand, &limbAir)) {
            limbLift = limb_lift(ptr->inst->obj, animTime);
            limbThigh = NULL;
        }
        for (t = 0; t < textures; t++) {
            glistp->words.w0 = 0xC0000001;
            glistp->words.w1 = texFrom[t];
            glistp++;
            glistp->words.w0 = 0xC0000002;
            glistp->words.w1 = texTo[t];
            glistp++;
        }
        /* g64coopdx: the start screen's bars get a black outline in the renderer (gfx_dl.c). The first word's low
           bits are 4; a second word of 1 starts the outlined part and 0 ends it. */
        s32 outline = G64TitleOutline(ptr);
        if (outline) {
            glistp->words.w0 = 0xC0000004;
            glistp->words.w1 = 1;
            glistp++;
        }
        /* g64coopdx: in a view draw, a player's glove and ball have that player's name for the renderer's blend
           between game frames (G_NOOP 6 in gfx_dl.c). Two players with the same model have the same matrices' keys.
           Without names, a glove that comes into the picture takes the other player's glove of the frame before as
           its partner, and slides from that glove's place to its own. */
        extern s32 g64ViewDraw;
        s32 nameBall = 0;
        s32 nameOwner = g64Online && g64ViewDraw ? G64ActorOwner(ptr, &nameBall) : -1;
        if (nameOwner >= 0) {
            glistp->words.w0 = 0xC0000006;
            glistp->words.w1 = 0x03000000 | (u32)nameOwner << 1 | (u32)nameBall;
            glistp++;
        }
        {
            /* g64coopdx: practice's Hide objects, in a view draw only (g64prview.c). */
            Gfx *from = glistp;
            if (model != NULL) {
                TransformAndDrawObject(model, modelTime, 0, 0);
                G64PracticeHideActor(ptr, model, from);
            } else if (ptr->inst->obj != NULL) {
                TransformAndDrawObject(ptr->inst->obj, animTime, 0, 0);
                G64PracticeHideActor(ptr, ptr->inst->obj, from);
            }
        }
        if (nameOwner >= 0) {
            glistp->words.w0 = 0xC0000006;
            glistp->words.w1 = 0;
            glistp++;
        }
        limbLeg = limbArm = limbHand = 1.0f;
        limbLift = 0.0f;
        limbThigh = NULL;
        limbThighObj[0] = limbThighObj[1] = NULL;
        limbShinObj[0] = limbShinObj[1] = NULL;
        if (outline) {
            glistp->words.w0 = 0xC0000004;
            glistp->words.w1 = 0;
            glistp++;
        }
        if (textures) {
            glistp->words.w0 = 0xC0000003;
            glistp->words.w1 = 0;
            glistp++;
        }
        if (tint) {
            glistp->words.w0 = 0xC0000000;
            glistp->words.w1 = 0x67000000;
            glistp++;
        }
        if (xmas) {
            glistp->words.w0 = 0xC0000008;
            glistp->words.w1 = 0;
            glistp++;
        }
    }
    if (calcMtx == TRUE || !staticObj) {
        PopMatrix();
        PopMatrix();
        if (squashed) {
            PopMatrix();
            PopMatrix();
        }
    }
}

/* One more draw of a part's display list dl with the 3 by 3 matrix m and the move t, in its part's frame. */
static void limb_copy(PTR32(u8) dl, f32 m[3][3], const f32 t[3]) {
    f32 mf[4][4];
    Mtx *mtx;
    s32 r, c;
    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++)
            mf[r][c] = m[r][c];
        mf[r][3] = 0.0f;
        mf[3][r] = t[r];
    }
    mf[3][3] = 1.0f;
    PushMatrix(mf);
    ComputeResultMatrix();
    mtx = NextObjectMtx();
    guMtxF2L(D_80284D74, mtx);
    gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    gSPDisplayList(glistp++, dl);
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
    PopMatrix();
}

/* The row-vector turn that takes the unit vector a to the unit vector b. */
static void limb_turn(const f32 a[3], const f32 b[3], f32 m[3][3]) {
    f32 v[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    f32 c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2], k;
    s32 r, q;
    if (c < -0.999f) {
        /* Opposite: half a turn about an axis across a. */
        f32 u[3] = {0.0f, 0.0f, 0.0f}, l;
        u[a[0] * a[0] < 0.5f ? 0 : 2] = 1.0f;
        l = u[0] * a[0] + u[1] * a[1] + u[2] * a[2];
        for (r = 0; r < 3; r++)
            u[r] -= l * a[r];
        l = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        for (r = 0; r < 3; r++)
            for (q = 0; q < 3; q++)
                m[r][q] = 2.0f * u[r] * u[q] / (l * l) - (r == q ? 1.0f : 0.0f);
        return;
    }
    /* Rodrigues for column vectors: I + [v]x + [v]x^2 / (1 + c). Row vectors take its transpose. */
    k = 1.0f / (1.0f + c);
    for (r = 0; r < 3; r++)
        for (q = 0; q < 3; q++)
            m[q][r] = (r == q ? c : 0.0f) + k * v[r] * v[q];
    m[1][2] += v[0], m[2][1] -= v[0];
    m[2][0] += v[1], m[0][2] -= v[1];
    m[0][1] += v[2], m[1][0] -= v[2];
}

void TransformAndDrawObject(Object *obj, f32 time, s16 doKeys, s16 arg3) {
    Quat tempQuat;
    f32 rotmat[4][4];
    f32 scalemat[4][4];
    f32 transmat[4][4];
    Vec3 tempVect;
    f32 XTranslateAmount;
    f32 YTranslateAmount;
    f32 ZTranslateAmount;
    f32 XScaleAmount;
    f32 YScaleAmount;
    f32 ZScaleAmount;
    f32 tempFloat;
    s16 low;
    s16 high;
    s16 fromKey;
    s16 toKey;
    s32 i;
    s32 a;
    GameSprite *sprite;
    /* g64coopdx: the basketball sim's long limbs: the copies of a part drawn at its own size at its ends (below). */
    s32 limbCopies = 0;
    f32 limbM[3][3], limbAt[2][3];
    PTR32(u8) limbDL[2];

    XScaleAmount = 1.0f;
    YScaleAmount = 1.0f;
    ZScaleAmount = 1.0f;
    toKey = -1;
    if (calcMtx == 1 || !staticObj) {
        fromKey = -1;
        if (obj->numPosKeys >= 2) {
            low = 0;
            high = obj->numPosKeys - 1;
            while (low <= high) {
                i = (low + high) >> 1;
                if (obj->posKeys[i].time == time) {
                    break;
                }
                if (time < obj->posKeys[i].time) {
                    high = i - 1;
                } else {
                    low = i + 1;
                }
            }
            if (low > 0) {
                low--;
            }
            for (i = low; i < obj->numPosKeys; i++) {
                if (time < obj->posKeys[i].time) {
                    toKey = i;
                    fromKey = i - 1;
                    break;
                }
            }
            if (fromKey != -1) {
                tempFloat = abs(obj->posKeys[toKey].time - obj->posKeys[fromKey].time);
                tempFloat = (time - obj->posKeys[fromKey].time) / tempFloat;
            } else {
                tempFloat = 1.0f;
                toKey = fromKey = obj->numPosKeys - 1;
            }
            tempVect.x = obj->posKeys[fromKey].pos.x + (obj->posKeys[toKey].pos.x - obj->posKeys[fromKey].pos.x) * tempFloat;
            tempVect.y = obj->posKeys[fromKey].pos.y + (obj->posKeys[toKey].pos.y - obj->posKeys[fromKey].pos.y) * tempFloat;
            tempVect.z = obj->posKeys[fromKey].pos.z + (obj->posKeys[toKey].pos.z - obj->posKeys[fromKey].pos.z) * tempFloat;
            XTranslateAmount = tempVect.x;
            YTranslateAmount = tempVect.y;
            ZTranslateAmount = tempVect.z;
        } else {
            XTranslateAmount = obj->posKeys[0].pos.x;
            YTranslateAmount = obj->posKeys[0].pos.y;
            ZTranslateAmount = obj->posKeys[0].pos.z;
        }
        toKey = -1;
        if (obj->numScaleKeys >= 2) {
            fromKey = -1;
            low = 0;
            high = obj->numScaleKeys - 1;
            while (low <= high) {
                i = (low + high) >> 1;
                if (obj->scaleKeys[i].time == time) {
                    break;
                }
                if (time < obj->scaleKeys[i].time) {
                    high = i - 1;
                } else {
                    low = i + 1;
                }
            }
            if (low > 0) {
                low--;
            }
            for (i = low; i < obj->numScaleKeys; i++) {
                if (time < obj->scaleKeys[i].time) {
                    toKey = i;
                    fromKey = i - 1;
                    break;
                }
            }
            if (fromKey != -1) {
                tempFloat = abs(obj->scaleKeys[toKey].time - obj->scaleKeys[fromKey].time);
                tempFloat = (time - obj->scaleKeys[fromKey].time) / tempFloat;
            } else {
                tempFloat = 1.0f;
                toKey = fromKey = obj->numScaleKeys - 1;
            }
            tempVect.x = obj->scaleKeys[fromKey].pos.x + (obj->scaleKeys[toKey].pos.x - obj->scaleKeys[fromKey].pos.x) * tempFloat;
            tempVect.y = obj->scaleKeys[fromKey].pos.y + (obj->scaleKeys[toKey].pos.y - obj->scaleKeys[fromKey].pos.y) * tempFloat;
            tempVect.z = obj->scaleKeys[fromKey].pos.z + (obj->scaleKeys[toKey].pos.z - obj->scaleKeys[fromKey].pos.z) * tempFloat;
            XScaleAmount = tempVect.x;
            YScaleAmount = tempVect.y;
            ZScaleAmount = tempVect.z;
        } else {
            XScaleAmount = obj->scaleKeys[0].pos.x;
            YScaleAmount = obj->scaleKeys[0].pos.y;
            ZScaleAmount = obj->scaleKeys[0].pos.z;
        }
        if (obj->numRotKeys >= 2) {
            if (obj->flags & 0x40) {
                /* The robot's head light turns once in 40 frames. In continuous time the cycle runs from 1 to 41,
                   and its keys at 1 and 41 hold the same turn. The sum in double is exact at any frameCount. */
                time = fmod(frameCount + (f64)FrameLag(), 40.0) + 1.0;
            }
            toKey = -1;
            fromKey = -1;
            low = 0;
            high = obj->numRotKeys - 1;
            while (low <= high) {
                i = (low + high) >> 1;
                if (obj->rotKeys[i].time == time) {
                    break;
                }
                if (time < obj->rotKeys[i].time) {
                    high = i - 1;
                } else {
                    low = i + 1;
                }
            }
            if (low > 0) {
                low--;
            }
            for (i = low; i < obj->numRotKeys; i++) {
                if (time < obj->rotKeys[i].time) {
                    toKey = i;
                    fromKey = i - 1;
                    break;
                }
            }
            if (fromKey != -1) {
                tempFloat = abs(obj->rotKeys[toKey].time - obj->rotKeys[fromKey].time);
                tempFloat = (time - obj->rotKeys[fromKey].time) / tempFloat;
            } else {
                tempFloat = 1.0f;
                toKey = fromKey = obj->numRotKeys - 1;
            }
            QuatSlerp(&obj->rotKeys[fromKey].q, &obj->rotKeys[toKey].q, tempFloat, &tempQuat);
            QuaternionToMatrix(&tempQuat, rotmat);
            if (obj->sphere != NULL && obj->sphere->platTag[1]) {
                QuaternionMultiply(&TagToFirstPlatform(obj->sphere->platTag[1])->actor.rotQuat, &currentDrawActor->rotQuat, &tempQuat);
            }
        } else {
            QuaternionToMatrix(&obj->rotKeys[0].q, rotmat);
            if (obj->sphere != NULL && obj->sphere->platTag[1]) {
                QuaternionMultiply(&TagToFirstPlatform(obj->sphere->platTag[1])->actor.rotQuat, &currentDrawActor->rotQuat,
                                   &obj->rotKeys[0].q);
            }
        }
        /* g64coopdx: the basketball sim's longer limbs (above): the body goes up, and the knees and hands go out. */
        s32 limb = limbLeg != 1.0f || limbArm != 1.0f ? limb_kind(obj) : 0;
        if (limb == 1) {
            YTranslateAmount += limbLift;
        } else if (limb == 2) {
            /* The thigh's turn as limb_lift held it. */
            s32 n, r, c;
            for (n = 0; n < 2; n++)
                if (limbThighObj[n] == obj)
                    for (r = 0; r < 3; r++)
                        for (c = 0; c < 3; c++)
                            rotmat[r][c] = limbThighRot[n][r][c];
        } else if (limb == 3) {
            /* The shin's turn as limb_flat set it, for a body that lies flat. */
            s32 n, r, c;
            for (n = 0; n < 2; n++)
                if (limbShinObj[n] == obj)
                    for (r = 0; r < 3; r++)
                        for (c = 0; c < 3; c++)
                            rotmat[r][c] = limbShinRot[n][r][c];
            XTranslateAmount *= limbLeg;
            YTranslateAmount *= limbLeg;
            ZTranslateAmount *= limbLeg;
        } else if (limb == 5) {
            XTranslateAmount *= limbArm;
            YTranslateAmount *= limbArm;
            ZTranslateAmount *= limbArm;
        }
        guTranslateF(transmat, XTranslateAmount * actorScale.x * parentScaleStack[parentScaleStackLevel].x,
                     YTranslateAmount * actorScale.y * parentScaleStack[parentScaleStackLevel].y,
                     ZTranslateAmount * actorScale.z * parentScaleStack[parentScaleStackLevel].z);
        rotmat[3][0] = transmat[3][0];
        rotmat[3][1] = transmat[3][1];
        rotmat[3][2] = transmat[3][2];
        rotmat[3][3] = transmat[3][3];
        PushMatrix(rotmat);
        guScaleF(scalemat, XScaleAmount * actorScale.x, YScaleAmount * actorScale.y, ZScaleAmount * actorScale.z);
        if (limb >= 2) {
            /* The part's mesh stretched along its bone d: v * (I + k d d^T) * diag(scale). */
            f32 d[3], diag[3] = {scalemat[0][0], scalemat[1][1], scalemat[2][2]};
            f32 k = (limb <= 3 ? limbLeg : limb == 4 ? limbArm : limbHand) - 1.0f;
            f32 p = 1.0f;
            s32 r, c;
            limb_dir(obj, limb, d);
            if (limb <= 4 && k > 0.0f && obj->displayList != NULL) {
                /* A long thigh, shin or arm. Stretched whole, its round ends and the foot turn into spikes. So copies
                   at its own size make its ends, and a thinner stretched part (LIMB_THIN across) joins them:
                   - a thigh: a copy at the knee; the thin thigh from the hip.
                   - an arm: copies at the shoulder and at the wrist; the thin arm between them.
                   - a shin: the shin and its foot at the leg's end; between the knee and it, its thigh's mesh turned
                     along the shin. The shin's own mesh would put a foot there.
                   The thin parts' ends stay inside the copies. */
                f32 len = limb_len(obj, limb);
                if (limb == 3 && limbThigh != NULL && limbThigh->displayList != NULL) {
                    f32 dt[3], turn[3][3], st[3][3], tl = limb_len(limbThigh, 2), s2;
                    limb_dir(limbThigh, 2, dt);
                    s2 = tl > 0.0f ? k * len / tl : 1.0f;
                    limb_turn(dt, d, turn);
                    for (r = 0; r < 3; r++)
                        for (c = 0; c < 3; c++)
                            st[r][c] = ((r == c ? LIMB_THIN : 0.0f) + (s2 - LIMB_THIN) * d[r] * d[c]) * diag[c];
                    for (r = 0; r < 3; r++)
                        for (c = 0; c < 3; c++)
                            limbM[r][c] = turn[r][0] * st[0][c] + turn[r][1] * st[1][c] + turn[r][2] * st[2][c];
                    limbDL[0] = limbThigh->displayList;
                    for (r = 0; r < 3; r++)
                        limbAt[0][r] = 0.0f;
                    limbCopies = 1;
                    /* The shin itself: its own size, moved down to the leg's end. */
                    k = 0.0f;
                    for (r = 0; r < 3; r++)
                        scalemat[3][r] = (limbLeg - 1.0f) * len * d[r] * diag[r];
                } else if (limb != 3) {
                    /* The thin part reaches halfway to the far copy, which overlaps it: k + 1 long, its round end
                       would stick out past the copy. */
                    p = LIMB_THIN;
                    for (r = 0; r < 3; r++) {
                        for (c = 0; c < 3; c++)
                            limbM[r][c] = r == c ? diag[c] : 0.0f;
                        limbAt[0][r] = k * len * d[r] * diag[r];
                        limbAt[1][r] = 0.0f;
                    }
                    limbDL[0] = limbDL[1] = obj->displayList;
                    limbCopies = limb == 4 ? 2 : 1;
                    k *= 0.5f;
                }
                if (limb == 2)
                    limbThigh = obj;
            }
            for (r = 0; r < 3; r++)
                for (c = 0; c < 3; c++)
                    scalemat[r][c] = ((r == c ? p : 0.0f) + (p == 1.0f ? k : k + 1.0f - p) * d[r] * d[c]) * diag[c];
        }
        PushMatrix(scalemat);
    }
    changeRenderMode = FALSE;
    if (!aiSurf) {
        if (obj->flags & 4) {
            if (!transparentSurf) {
                transparentSurf = TRUE;
                changeRenderMode = TRUE;
            }
        } else if (transparentSurf == TRUE) {
            transparentSurf = FALSE;
            changeRenderMode = TRUE;
        }
        if (obj->flags & 2) {
            if (!xluSurf) {
                xluSurf = TRUE;
                changeRenderMode = TRUE;
            }
            if (obj->displayList == NULL) {
                xluSurf = TRUE;
            }
            tempFloat = xluOverride / 100.0f;
            tempFloat *= obj->alpha[0];
            if (tempFloat > 255.0f) {
                tempFloat = 255.0f;
            }
            if ((s32)tempFloat != xluFact) {
                changeRenderMode = TRUE;
            }
            xluFact = tempFloat;
        } else if (xluSurf == TRUE) {
            xluSurf = FALSE;
            changeRenderMode = TRUE;
        }
        if (changeRenderMode) {
            SetRenderMode();
        }
    } else {
        gDPSetPrimColor(glistp++, 0, 0, 255, 255, 255, obj->alpha[0]);
    }
    if (calcMtx == 1 || !staticObj) {
        Mtx *m = NextObjectMtx();
        ComputeResultMatrix();
        guMtxF2L(D_80284D74, m);
        if (calcMtx == 1 && staticObjectMtx != NULL) {
            guMtxF2L(D_80284D74, staticObjectMtx);
        }
        gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(m), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
        matrixStackCount++;
    } else {
        Mtx *m = NextObjectMtx();
        *m = *staticObjectMtx;
        gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(m), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
        matrixStackCount++;
    }
    if (obj->displayList != NULL) {
        gSPDisplayList(glistp++, obj->displayList);
    } else if (obj->mesh->numFaces != 0) {
        if (obj->flags & 1) {
            if (!(obj->flags & 8)) {
                gSPSetGeometryMode(glistp++, G_LIGHTING);
            } else {
                gSPClearGeometryMode(glistp++, G_LIGHTING);
            }
            WriteObjectDisplayListGouraud(obj);
        } else {
            if (!(obj->flags & 8)) {
                gSPSetGeometryMode(glistp++, G_LIGHTING);
            } else {
                gSPClearGeometryMode(glistp++, G_LIGHTING);
            }
            WriteObjectDisplayListFlat(obj);
        }
    }
    if (obj->numSprites > 0) {
        for (i = 0; i < obj->numSprites; i++) {
            sprite = obj->sprites[i].sprite;
            if (sprite != NULL) {
                obj->sprites[i].sprite->scaleX = obj->sprites[i].width * actorScale.x * XScaleAmount;
                obj->sprites[i].sprite->scaleY = obj->sprites[i].height * actorScale.y * YScaleAmount;
                a = obj->alpha[0] * currentDrawActor->alpha / 100;
                obj->sprites[i].sprite->alpha = MIN(a, 255);
                if (a >= 255) {
                    obj->sprites[i].sprite->flags &= ~1;
                } else {
                    obj->sprites[i].sprite->flags |= 1;
                }
                guMtxXFMF(D_80284D74, obj->sprites->x, obj->sprites->y, obj->sprites->z, &tempVect.x, &tempVect.y, &tempVect.z);
                sprite->pos = tempVect;
            }
        }
    }
    if (obj->sphere != NULL) {
        guMtxXFMF(D_80284D74, 0.0f, 0.0f, 0.0f, &tempVect.x, &tempVect.y, &tempVect.z);
        obj->sphere->prevPos = obj->sphere->pos;
        obj->sphere->pos = tempVect;
        if (obj->sphere->platTag[0]) {
            TagToFirstPlatform(obj->sphere->platTag[0])->actor.pos = tempVect;
        }
    }
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
    matrixStackCount--;
    if (calcMtx == 1 || !staticObj) {
        PopMatrix();
        for (i = 0; i < limbCopies; i++)
            limb_copy(limbDL[i], limbM, limbAt[i]);
        if (obj->child != NULL) {
            parentScaleStack[parentScaleStackLevel + 1].x = XScaleAmount;
            parentScaleStack[parentScaleStackLevel + 1].y = YScaleAmount;
            parentScaleStack[parentScaleStackLevel + 1].z = ZScaleAmount;
            parentScaleStackLevel++;
            TransformAndDrawObject(obj->child, time, doKeys, arg3);
            parentScaleStackLevel--;
        }
        PopMatrix();
        if (obj->sibling != NULL) {
            TransformAndDrawObject(obj->sibling, time, doKeys, arg3);
        }
    }
}

void SlideTextureCoords(Actor *actor, f32 x, f32 y) {
    Object *obj = actor->inst->obj;
    u16 (*texCoord)[2] = obj->mesh->uv;
    u16 (*f)[2] = texCoord;
    u16 (*p)[2] = texCoord;
    Vec3 *vtx[3];
    u16 xtexsize;
    u16 ytexsize;
    s32 xtex;
    s32 ytex;
    s32 dx;
    s32 dz;
    s32 su;
    s32 sv;
    s32 wrapU;
    s32 wrapV;
    s32 i;
    s32 j;

    if (texCoord == NULL) {
        return;
    }
    for (i = 0; i < obj->mesh->numFaces; i++) {
        vtx[0] = &obj->mesh->verts[obj->mesh->faces[i][0]];
        vtx[1] = &obj->mesh->verts[obj->mesh->faces[i][1]];
        vtx[2] = &obj->mesh->verts[obj->mesh->faces[i][2]];
        xtexsize = abs(f[0][0] - f[1][0]);
        xtex = abs(f[0][0] - f[2][0]);
        if ((u16)xtex > xtexsize) {
            xtexsize = xtex;
        }
        ytexsize = abs(f[0][1] - f[1][1]);
        ytex = abs(f[0][1] - f[2][1]);
        if ((u16)ytex > ytexsize) {
            ytexsize = ytex;
        }
        f += 3;
        dx = ABS(vtx[0]->x - vtx[1]->x);
        su = ABS(vtx[0]->x - vtx[2]->x);
        if (dx < su) {
            dx = su;
        }
        dz = ABS(vtx[0]->z - vtx[1]->z);
        sv = ABS(vtx[0]->z - vtx[2]->z);
        if (dz < sv) {
            dz = sv;
        }
        if (actor->scale.x != 0.0f) {
            dx = dx * actor->scale.x;
        }
        if (actor->scale.z != 0.0f) {
            dz = dz * actor->scale.z;
        }
        if (dz != 0) {
            su = x * xtexsize / dz;
        }
        if (dx != 0) {
            sv = y * ytexsize / dx;
        }
        wrapU = FALSE;
        wrapV = FALSE;
        for (j = 0; j < 3; j++) {
            p[0][0] += su;
            if (p[0][0] > 0x7FFF) {
                wrapU = TRUE;
            }
            p[0][1] += sv;
            if (p[0][1] > 0x7FFF) {
                wrapV = TRUE;
            }
            p++;
        }
        if (wrapU) {
            if (su > 0) {
                for (j = 1; j < 4; j++) {
                    p[-j][0] -= xtexsize;
                }
            } else {
                for (j = 1; j < 4; j++) {
                    p[-j][0] += xtexsize;
                }
            }
        }
        if (wrapV) {
            if (sv > 0) {
                for (j = 1; j < 4; j++) {
                    p[-j][1] -= ytexsize;
                }
            } else {
                for (j = 1; j < 4; j++) {
                    p[-j][1] += ytexsize;
                }
            }
        }
    }
}

void DeformTextureCoords(Object *obj) {
    u16 (*texCoord)[2] = obj->mesh->uv;
    u16 (*oTexCoord)[2] = obj->mesh->origUV;
    Vec3 *v;
    s16 *idx;
    s16 *idx2;
    s32 plus;
    s32 j;
    s32 i;

    /* g64coopdx: a pack's mesh has no texture coordinates (src/client/bankcheck.c). A level can still mark its object
       for this with WATER or MODGE. */
    if (texCoord == NULL) {
        return;
    }
    if (texmode == 0) {
        for (i = 0; i < obj->mesh->numFaces; i++) {
            for (j = 0; j < 3; j++) {
                // Integer arithmetic with the offset first gives the ROM operand order.
                idx = PORT_W2P(s16, i * sizeof(*obj->mesh->faces) + (u32)obj->mesh->faces);
                v = &obj->mesh->verts[idx[j]];
                plus = SineWave(20.0f, (s16)(v->x + v->y + v->z), frameCount) * 8.0f;
                (*texCoord)[0] += plus;
                plus = SineWave(20.0f, (s16)(v->x + v->y + v->z) / 2, frameCount) * 8.0f;
                (*texCoord)[1] += plus;
                texCoord++;
            }
        }
    } else {
        for (i = 0; i < obj->mesh->numFaces; i++) {
            for (j = 0; j < 3; j++) {
                idx2 = PORT_W2P(s16, i * sizeof(*obj->mesh->faces) + (u32)obj->mesh->faces);
                v = &obj->mesh->verts[idx2[j]];
                (*texCoord)[0] = (*oTexCoord)[0] + SineWave(20.0f, (v->x + v->z) / texval1, frameCount) * 300.0f;
                (*texCoord)[1] = (*oTexCoord)[1] + SineWave(25.0f, (v->x + v->z) / texval2 + 37.699111848, frameCount) * 300.0f;
                texCoord++;
                oTexCoord++;
            }
        }
    }
}

s32 IsActorVisible(Actor *actor) {
    s32 pad[16]; // forces the original stack frame size
    f32 d = actor->radius + farPlaneDist;

    if (d * d < actor->distSq) {
        return FALSE;
    }
    return TRUE;
}

void HandSwish(Object *obj, f32 time, s16 animStart, s16 animEnd, f32 speed) {
    Quat tempQuat;
    f32 m[4][4];
    f32 rot[4][4];
    f32 trans[4][4];
    Vec3 v;
    f32 tempFloat;
    f32 x;
    f32 y;
    f32 z;
    s16 toKey;
    s16 prev;
    s32 i;

    prev = -1;
    /* The pose for the next update's draw: the pole's animation moves on by speed * deltaTime until then. */
    time += speed * deltaTime;
    toKey = -1;
    if (animEnd < time) {
        time = animStart;
    }
    if (obj->numPosKeys >= 2) {
        for (i = 0; i < obj->numPosKeys; i++) {
            if (time < obj->posKeys[i].time) {
                toKey = i;
                prev = i - 1;
                break;
            }
        }
        if (prev != -1) {
            tempFloat = abs(obj->posKeys[toKey].time - obj->posKeys[prev].time);
            tempFloat = (time - obj->posKeys[prev].time) / tempFloat;
        } else {
            tempFloat = 1.0f;
            toKey = prev = obj->numPosKeys - 1;
        }
        v.x = obj->posKeys[prev].pos.x + (obj->posKeys[toKey].pos.x - obj->posKeys[prev].pos.x) * tempFloat;
        v.y = obj->posKeys[prev].pos.y + (obj->posKeys[toKey].pos.y - obj->posKeys[prev].pos.y) * tempFloat;
        v.z = obj->posKeys[prev].pos.z + (obj->posKeys[toKey].pos.z - obj->posKeys[prev].pos.z) * tempFloat;
        x = v.x;
        y = v.y;
        z = v.z;
    } else {
        x = obj->posKeys[0].pos.x;
        y = obj->posKeys[0].pos.y;
        z = obj->posKeys[0].pos.z;
    }
    toKey = -1;
    if (obj->numRotKeys >= 2) {
        prev = -1;
        for (i = 0; i < obj->numRotKeys; i++) {
            if (time < obj->rotKeys[i].time) {
                toKey = i;
                prev = i - 1;
                break;
            }
        }
        if (prev != -1) {
            tempFloat = abs(obj->rotKeys[toKey].time - obj->rotKeys[prev].time);
            tempFloat = (time - obj->rotKeys[prev].time) / tempFloat;
        } else {
            tempFloat = 1.0f;
            toKey = prev = obj->numRotKeys - 1;
        }
        QuatSlerp(&obj->rotKeys[prev].q, &obj->rotKeys[toKey].q, tempFloat, &tempQuat);
        QuaternionToMatrix(&tempQuat, m);
    } else {
        QuaternionToMatrix(&obj->rotKeys[0].q, m);
    }
    guTranslateF(trans, x * 0.1, y * 0.1, z * 0.1);
    guRotateF(rot, 180.0f, 0.0f, 1.0f, 0.0f);
    guMtxCatF(m, rot, m);
    guMtxCatF(rot, m, m);
    MatrixToQuaternion(m, &hand.rotQuat);
}

INCLUDE_ASM("asm/nonmatchings/object", pad_80145674);


/* g64coopdx: 1 when the vertex buffer that vtxPtr is in has room for n more vertices. A mesh without a display list
   takes 3 vertices for each of its faces each time it's drawn (WriteObjectDisplayListFlat and
   WriteObjectDisplayListGouraud in banks.c), and a bolt of lightning 2 for each point (DrawLightning in light.c).
   Each draw buffer holds 800. The game wrote with no test, and past the end of the second buffer are the game's
   lists of actors: a level file that names many such objects near each other broke them. The test asks where
   vtxPtr is, not draw_buffer: CleanupAndSendDisplayList changes draw_buffer before the fade's overlay is drawn.
   The callers draw nothing when there's no room. For tests: the most vertices a frame asked for, and how many
   draws had no room. */
s32 g64VertexPeak, g64VertexDrops;

s32 G64VertexRoom(s32 n) {
    Vtx *p = vtxPtr;
    Vtx *base = p >= objectsVtx[1] ? objectsVtx[1] : objectsVtx[0];
    s32 used = p - base;

    if (used + n > g64VertexPeak) {
        g64VertexPeak = used + n;
    }
    if (p < objectsVtx[0] || n < 0 || used + n > 800) {
        g64VertexDrops++;
        return FALSE;
    }
    return TRUE;
}

/* The frame's next object matrix. The first 256 are in Dynamic, as on the N64. The ones after them are in
   objectMtxMore. Past the end of both, every caller gets the last place: those objects are drawn wrong, and no
   memory after the table is written. */
typedef char ObjectMtxMoreFits[sizeof(objectMtxMore) <= PORT_WIN_SIZE_objectMtxMore ? 1 : -1];

Mtx *NextObjectMtx(void) {
    s32 n = objectMatrix;

    if (n < OBJECT_MTX_MORE + 256) {
        objectMatrix++;
    } else {
        n = OBJECT_MTX_MORE + 255;
    }
    if (n < 256) {
        return &dynamicp->objectMtx[n];
    }
    return &objectMtxMore[draw_buffer][n - 256];
}

PORT_C_END

