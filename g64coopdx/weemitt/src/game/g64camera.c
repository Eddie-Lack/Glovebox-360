/* g64coopdx: the free camera's hold on a player's view (src/client/freecam.h). The game's camera keeps running as it
   is: the logic reads it, and every machine has the same. Only the picture of a player's view comes from another
   place. The client calls these after G64SwapPlayer and before it draws the view, and loads the game's state again
   after the view. What G64SetViewCamera writes therefore never reaches the game. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "camera.h"
#include "collect.h"
#include "maths.h"
#include "enums.h"
#include "game.h"
#include "g64players.h"
#include "g64hoops.h"
#include "g64rules.h"
#include "overlay.h"
#include "text.h"
#include "texture.h"
#include "hand.h"
#include "save.h"
#include "spacedemo.h"
#include "g64chaos.h"

extern s16 currentSaveSlot;

extern Vec3 cameraUpVect;
extern s16 nearPlaneDist;

extern s32 controlMethod;
extern u8 pauseMode;

/* The game's camera of the view about to be drawn: its place and the point it looks at. Returns 1 when a free camera
   may stand in for it: in a level that is played, with the game's pause menu closed, while the player steers the
   glove or the ball and the game's camera follows them. In the look-around mode (C-up), in the menus, in the game's
   scenes (cameraInfo.mode other than 1) and while a level holds the camera on something (overrideTimer) the game's
   camera stays. */
s32 G64ViewCamera(f32 pos[3], f32 target[3]) {
    pos[0] = camera.pos.x;
    pos[1] = camera.pos.y;
    pos[2] = camera.pos.z;
    target[0] = cameraInfo.actor.pos.x;
    target[1] = cameraInfo.actor.pos.y;
    target[2] = cameraInfo.actor.pos.z;
    /* The basketball mode's side camera is the same for every player: no free camera. */
    if (G64HoopsRunning())
        return 0;
    /* A script's camera is the script's alone (g64rules.c): no free camera. */
    if (G64RulesCameraOn())
        return 0;
    return G64MouseInPlay() && (controlMethod == CONTROL_HAND || controlMethod == CONTROL_BALL) &&
           cameraInfo.mode == 1 && cameraInfo.overrideTimer == 0 && !gameInfo.cameoActive;
}

/* The view's camera stands at pos and looks at the game camera's point. GraphicsStep makes the view from the two, and
   the camera's angles from them (CalcCameraRot). For the view only. */
void G64SetViewCamera(const f32 pos[3]) {
    camera.pos.x = pos[0];
    camera.pos.y = pos[1];
    camera.pos.z = pos[2];
}

/* The Forge's edit camera (src/client/editcam.h): the view's camera stands at pos and looks at target. Garibs keep
   the distance from the camera that their logic measured (collect.c): it is measured again from here, for the draw.
   For the view only. */
void G64SetViewCameraAt(const f32 pos[3], const f32 target[3]) {
    GaribGroup *group;
    Garib *garib;
    camera.pos.x = pos[0];
    camera.pos.y = pos[1];
    camera.pos.z = pos[2];
    camera.prevPos = camera.pos;
    cameraInfo.actor.pos.x = target[0];
    cameraInfo.actor.pos.y = target[1];
    cameraInfo.actor.pos.z = target[2];
    cameraInfo.actor.prevPos = cameraInfo.actor.pos;
    for (group = garibGroupList.head.prev; group != &garibGroupList.head && group != NULL; group = group->prev)
        for (garib = group->garibs.head.prev; garib != &group->garibs.head && garib != NULL; garib = garib->prev)
            if (garib->active)
                garib->distSq = DistanceBetweenPointsSquared(&garib->sprite.pos, &camera.pos);
}

/* The first-person view (src/client/firstperson.h) of the view about to be drawn: the glove's place, the height it
   stands at, its facing (hand.rot.y, in the convention of camera.rot.y), whether it is on the ball, and whether the
   stick works the other way round now. While the glove rolls the ball (JOINED), its place is the ball's middle: it
   stands on the ball's top. On a ball walk the stick works the other way round, except on Easy (controller.c,
   ProcessInput). Returns what G64ViewCamera returns: 0 where the game's camera must stay. */
s32 G64FirstPersonGlove(f32 pos[3], f32 *standY, f32 *facing, s32 *onBall, s32 *reversed) {
    f32 game[3], target[3];
    s32 mode = hand.state != NULL ? hand.state->mode : -1;
    pos[0] = hand.pos.x;
    pos[1] = hand.pos.y;
    pos[2] = hand.pos.z;
    *standY = hand.pos.y;
    *facing = hand.rot.y;
    *onBall = mode == HAND_JOINED || mode == HAND_BALLWALK;
    if (mode == HAND_JOINED && ball.pos.y + ball.radius > *standY)
        *standY = ball.pos.y + ball.radius;
    *reversed = mode == HAND_BALLWALK && controlMethod == CONTROL_HAND
                && !(saveSlot[currentSaveSlot].difficultyLevel == DIFFICULTY_EASY || spaceDemo || easyBallControls);
    return G64ViewCamera(game, target);
}

/* The first-person view: the view's camera stands at the glove's eyes, looks at look, and has up as its up direction.
   This player's own glove isn't drawn in the view. The other players' views draw it as usual. For the view only. */
void G64SetFirstPersonView(const f32 eye[3], const f32 look[3], const f32 up[3]) {
    Vec3 u;
    G64SetViewCameraAt(eye, look);
    /* SetupViewing turns cameraUpVect by the camera's camera.rot.y (main.c): it is stored turned back by that. */
    u.x = up[0];
    u.y = up[1];
    u.z = up[2];
    RotateVector2D(&cameraUpVect, &u, -atan2f(look[0] - eye[0], look[2] - eye[2]));
    hand.alpha = 0;
    /* The eye is closer to walls than the game's camera ever is. A near plane at 6 would open a wall the glove touches
       while its pose turns (a cartwheel shrinks the glove to 6.5). */
    if (nearPlaneDist > 2)
        nearPlaneDist = 2;
}

extern s16 fieldOfView;
extern Actor fadeOverlay;

/* The view's field of view is fov degrees: in VR (g64coopdx's docs/vr.md) wide enough for both of a headset's eyes,
   and in the first-person view a little wider than the game's. The fade's overlay grows as the game grows it for a
   wide view (main.c). Returns the game's own field of view. For the view only. */
s32 G64SetVRView(s32 fov) {
    s32 own = fieldOfView;
    fieldOfView = (s16)fov;
    if (fov > 48) {
        fadeOverlay.scale.x = fadeOverlay.scale.y = fadeOverlay.scale.z = 4.0f;
    }
    return own;
}

/* VR (g64coopdx's docs/vr.md, "The sky"): how the first wrapping backdrop scrolls. The game moves it by wrap times
   its width for each turn of its camera (UpdateBackSprites in overlay.c): perRad pixels of its 320-pixel screen for
   each radian. period is its width in pixels, at its scale. Returns 0 when the level has no wrapping backdrop. Reads
   the game's state only. */
s32 G64VRSky(f32 *perRad, f32 *period) {
    Backdrop *backdrop;
    for (backdrop = backdropList.head.next; backdrop != &backdropList.head && backdrop != NULL;
         backdrop = backdrop->next) {
        if (backdrop->wrap > 0 && backdrop->tex != NULL && backdrop->scaleX > 0) {
            *period = backdrop->tex->width * backdrop->scaleX / 1024.0f;
            *perRad = backdrop->wrap * *period / (2.0f * 3.14159265f);
            return *period > 0.0f;
        }
    }
    *perRad = *period = 0.0f;
    return 0;
}

/* Set in the Forge's edit view alone. It lies with the game's variables in a savestate: the state that is loaded
   again after the draw has it at 0. */
static s32 forgeViewNoHud;

/* The Forge's edit view: the fog begins near the far end of the view, as on the front end's screens (frontend.c). It
   is called on a view's copy of the state, which is loaded again after the draw. */
void G64ForgeViewFog(void) {
    if (fog.min < 990)
        fog.min = 990;
    fog.max = 1000;
    /* The game's counts: their pictures are drawn by PrintStats (overlay.c), their numbers are texts. */
    forgeViewNoHud = 1;
    {
        s32 i;
        for (i = 0; i < MAX_STATS; i++)
            if (stats[i].text)
                stats[i].text->a = 0;
    }
}

/* The start screen's live background (platform.c): a level seen from a scripted camera, with no glove, no ball and
   no counts. The glove and the ball move far away. It is called on a copy of the state, which is loaded again after
   the draw. */
void G64MenuBackdropView(void) {
    s32 i;
    forgeViewNoHud = 1;
    for (i = 0; i < MAX_STATS; i++)
        if (stats[i].text)
            stats[i].text->a = 0;
    hand.pos.x += 1000000.0f;
    hand.prevPos.x += 1000000.0f;
    ball.pos.x += 1000000.0f;
    ball.prevPos.x += 1000000.0f;
}

extern s32 frameCount;
void SetFadeColour(u8 r, u8 g, u8 b);

/* The view's camera up direction rolled by deg degrees about the line of sight. SetupViewing turns cameraUpVect by
   camera.rot.y (main.c), as the game's camera-turn cheats use it (cheat.c). */
static void view_roll(f32 deg) {
    f32 a = deg * 3.14159265f / 180.0f;
    cameraUpVect.x = sinf(a);
    cameraUpVect.y = cosf(a);
    cameraUpVect.z = 0.0f;
}

/* The fade's overlay over the view in a color, alpha 0 to 255. A fade that the game shows already stays if darker. */
static void view_cover(u32 rgb, s32 alpha) {
    if (alpha <= 0 || fadeOverlay.inst == NULL || fadeOverlay.inst->obj == NULL)
        return;
    if (fadeOverlay.alpha >= alpha)
        return;
    SetFadeColour((u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb);
    fadeOverlay.alpha = (s16)alpha;
}

/* A number from -1 to 1 for frame t and a salt, the same on every machine (the view isn't game state anyway). */
static f32 view_noise(s32 t, u32 salt) {
    u32 h = (u32)t * 0x9E3779B1u ^ salt * 0x85EBCA77u;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h ^= h >> 12;
    return (f32)(h % 2001u) / 1000.0f - 1.0f;
}

/* An extra game mode's view effect (g64chaos.h), on the view's copy of the state, which the client loads again after
   the draw. The camera's place changes only where a free camera may stand in for the game's (G64ViewCamera). */
void G64ChaosView(void) {
    s32 kind = G64ChaosViewKind(), allowed, t = frameCount, i, p;
    f32 game[3], target[3], d[3], c, sn, k;
    if (kind == G64_CHAOS_VIEW_NONE || kind >= G64_CHAOS_VIEW_DRAWN)
        return;
    allowed = G64ViewCamera(game, target);
    for (i = 0; i < 3; i++)
        d[i] = game[i] - target[i];
    switch (kind) {
        case G64_CHAOS_VIEW_UPSIDE_DOWN:
            view_roll(180.0f);
            break;
        case G64_CHAOS_VIEW_ROLL:
            view_roll((f32)((t * 6) % 360));
            break;
        case G64_CHAOS_VIEW_TILT:
            view_roll(30.0f);
            break;
        case G64_CHAOS_VIEW_SWAY:
            view_roll(14.0f * sinf((f32)t * 0.12f));
            break;
        case G64_CHAOS_VIEW_ZOOM:
            G64SetVRView(18);
            break;
        case G64_CHAOS_VIEW_FAR:
        case G64_CHAOS_VIEW_CLOSE:
            if (allowed) {
                k = kind == G64_CHAOS_VIEW_FAR ? 2.2f : 0.45f;
                for (i = 0; i < 3; i++)
                    game[i] = target[i] + d[i] * k;
                G64SetViewCamera(game);
            }
            break;
        case G64_CHAOS_VIEW_BIRD:
            if (allowed) {
                game[0] = target[0] + d[0] * 0.1f;
                game[1] = target[1] + 320.0f;
                game[2] = target[2] + d[2] * 0.1f;
                G64SetViewCamera(game);
            }
            break;
        case G64_CHAOS_VIEW_WORM:
            if (allowed) {
                game[1] = target[1] - 12.0f;
                G64SetViewCamera(game);
            }
            break;
        case G64_CHAOS_VIEW_SPIN:
            if (allowed) {
                k = (f32)t * 0.05f;
                c = cosf(k);
                sn = sinf(k);
                game[0] = target[0] + d[0] * c - d[2] * sn;
                game[2] = target[2] + d[0] * sn + d[2] * c;
                G64SetViewCamera(game);
            }
            break;
        case G64_CHAOS_VIEW_SHAKE:
            if (allowed) {
                for (i = 0; i < 3; i++)
                    game[i] += 7.0f * view_noise(t, (u32)i + 1);
                G64SetViewCamera(game);
            }
            view_roll(4.0f * view_noise(t, 9));
            break;
        case G64_CHAOS_VIEW_TINT:
            view_cover(G64ChaosViewColor(), 90);
            break;
        case G64_CHAOS_VIEW_NO_HUD:
            forgeViewNoHud = 1;
            for (i = 0; i < MAX_STATS; i++)
                if (stats[i].text)
                    stats[i].text->a = 0;
            break;
        case G64_CHAOS_VIEW_SLEEPY:
            /* Eyes that close slowly every 6 seconds: 30 frames down, 10 shut, 20 up. */
            p = t % 120;
            view_cover(0x000000, p < 60 ? 0 : p < 90 ? (p - 60) * 8 : p < 100 ? 240 : (120 - p) * 12);
            break;
        case G64_CHAOS_VIEW_LIGHTS_OUT:
            /* The lights go out for one second in every three, with a short fade each way. */
            p = t % 60;
            view_cover(0x000000, p < 40 ? 0 : p < 44 ? (p - 39) * 60 : p < 56 ? 250 : (60 - p) * 60);
            break;
    }
}

/* 1 in the Forge's edit view: the game's own counts (health, lives, garibs) aren't drawn (overlay.c). */
s32 G64ForgeViewNoHud(void) {
    return forgeViewNoHud;
}

void QuaternionToMatrix(Quat *q, Matrix *m);

/* The key of an animation's track at time t: from, to and the share of the way between them. As
   TransformAndDrawObject finds them (object.c). */
static s32 find_key(s32 n, const s32 *times, s32 stride, f32 t, f32 *share, s32 *to) {
    s32 i;
    for (i = 1; i < n; i++) {
        s32 a = *(const s32 *)((const u8 *)times + (i - 1) * stride);
        s32 b = *(const s32 *)((const u8 *)times + i * stride);
        if (t < (f32)b) {
            *to = i;
            *share = (t - (f32)a) / (f32)(b > a ? b - a : 1);
            return i - 1;
        }
    }
    *to = n - 1;
    *share = 1.0f;
    return n - 1;
}

/* The first-person view: the drawn pose of the glove of the view about to be drawn, as a matrix in the game's row
   convention (a point p in the model goes to p * m). It is the glove's place and turn (pos, rotQuat) with the turn and
   place of its model's first part at the animation's time. A cartwheel turns that part. Returns 0 without a model. */
s32 G64FirstPersonPose(f32 m[4][4]) {
    Object *obj;
    Matrix actor, part;
    f32 t = 0.0f, share;
    Quat q;
    Vec3 p;
    s32 from, to;
    if (hand.inst == NULL || hand.inst->obj == NULL)
        return 0;
    obj = hand.inst->obj;
    if (hand.anim != NULL && hand.anim->anims != NULL)
        t = hand.anim->time;
    if (obj->numRotKeys >= 2) {
        from = find_key(obj->numRotKeys, &obj->rotKeys[0].time, sizeof(RotKey), t, &share, &to);
        QuatSlerp(&obj->rotKeys[from].q, &obj->rotKeys[to].q, share, &q);
    } else {
        q = obj->rotKeys[0].q;
    }
    if (obj->numPosKeys >= 2) {
        from = find_key(obj->numPosKeys, &obj->posKeys[0].time, sizeof(PosKey), t, &share, &to);
        p.x = obj->posKeys[from].pos.x + (obj->posKeys[to].pos.x - obj->posKeys[from].pos.x) * share;
        p.y = obj->posKeys[from].pos.y + (obj->posKeys[to].pos.y - obj->posKeys[from].pos.y) * share;
        p.z = obj->posKeys[from].pos.z + (obj->posKeys[to].pos.z - obj->posKeys[from].pos.z) * share;
    } else {
        p = obj->posKeys[0].pos;
    }
    QuaternionToMatrix(&q, &part);
    part.m[3][0] = p.x * hand.scale.x;
    part.m[3][1] = p.y * hand.scale.y;
    part.m[3][2] = p.z * hand.scale.z;
    QuaternionToMatrix(&hand.rotQuat, &actor);
    actor.m[3][0] = hand.pos.x;
    actor.m[3][1] = hand.pos.y;
    actor.m[3][2] = hand.pos.z;
    guMtxCatF(part.m, actor.m, m);
    return 1;
}

PORT_C_END
