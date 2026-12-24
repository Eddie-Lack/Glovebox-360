/* The first-person view (firstperson.h). */
#include "firstperson.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

float g64_fp_wrap(float a) {
    a = fmodf(a, 2.0f * PI_F);
    if (a > PI_F)
        a -= 2.0f * PI_F;
    else if (a < -PI_F)
        a += 2.0f * PI_F;
    return a;
}

void g64_fp_reset(g64_firstperson *f) {
    memset(f, 0, sizeof *f);
}

void g64_fp_steady_reset(g64_fp_steady *s) {
    memset(s, 0, sizeof *s);
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* The share of the step toward the target, at most max either way. */
static float approach(float from, float to, float share, float max) {
    return g64_fp_wrap(from + clampf(g64_fp_wrap(to - from) * share, -max, max));
}

float g64_fp_steady_step(g64_fp_steady *s, float dx, float dz, float heading) {
    float speed = sqrtf(dx * dx + dz * dz), travel, off, turned;
    if (!s->have) {
        memset(s, 0, sizeof *s);
        s->have = 1;
        s->yaw = g64_fp_wrap(heading);
        s->heading = s->yaw;
    }
    turned = g64_fp_wrap(heading - s->heading);
    s->heading = g64_fp_wrap(heading);
    /* A turn round (the stick pulled back): the view turns to the new heading at once, smoothly. */
    if (turned > G64_FP_ABOUT || turned < -G64_FP_ABOUT)
        s->chase = 1;
    if (s->chase) {
        s->reversed = 0;
        s->yaw = approach(s->yaw, heading, 1.0f, G64_FP_CHASE_TURN);
        if (fabsf(g64_fp_wrap(heading - s->yaw)) < 0.2f)
            s->chase = 0;
        return s->yaw;
    }
    if (speed < G64_FP_MOVING || speed > G64_FP_JUMP) {
        /* Standing or creeping: the view turns as much as the player turned the heading, and no more. */
        s->reversed = 0;
        s->yaw = g64_fp_wrap(s->yaw + turned);
        return s->yaw;
    }
    travel = atan2f(dx, dz);
    off = g64_fp_wrap(travel - s->yaw);
    if (fabsf(off) > G64_FP_BACK) {
        if (++s->reversed < G64_FP_BACK_FRAMES)
            return s->yaw;
    } else {
        s->reversed = 0;
    }
    /* Slower travel turns the view less: at a walk's speed (5) fully. */
    s->yaw = approach(s->yaw, travel, G64_FP_FOLLOW * clampf(speed / 5.0f, 0.25f, 1.0f), G64_FP_MAX_TURN);
    return s->yaw;
}

/* p * m for a point p in the glove's model, in the game's row convention. */
static void transform(const float m[4][4], float x, float y, float z, float out[3]) {
    int j;
    for (j = 0; j < 3; j++)
        out[j] = x * m[0][j] + y * m[1][j] + z * m[2][j] + m[3][j];
}

static void unit(float v[3]) {
    float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (n > 1e-6f) {
        v[0] /= n;
        v[1] /= n;
        v[2] /= n;
    } else {
        v[0] = v[2] = 0.0f;
        v[1] = 1.0f;
    }
}

int g64_fp_view(g64_firstperson *f, int mode, int allowed, int key, uint32_t frame, const g64_fp_glove *g,
                float eye[3], float look[3], float up[3]) {
    float dx = g->game[0] - g->target[0], dz = g->game[2] - g->target[2];
    int wasActive = f->active, step = 0, i;
    /* The game's camera.rot.y: the direction from the camera to the point (camera.c, CalcCameraRot). */
    f->gameYaw = atan2f(dx, dz) + PI_F;
    f->active = 0;
    if (mode != G64_FP_ALWAYS && mode != G64_FP_STEADY) {
        f->mode = G64_FP_OFF;
        return 0;
    }
    if (!allowed) {
        f->mode = mode;
        f->haveLast = 0;
        return 0;
    }
    /* A new game, a new mode, or the first view after the game's camera stood in: the heading starts where the game's
       camera looked, and the Steady view looks that way. Up then walks on as it did in the game's view. */
    if (!f->have || f->key != key || f->mode != mode || !wasActive) {
        f->heading = g64_fp_wrap(f->gameYaw);
        f->have = 1;
        f->key = key;
        f->haveLast = 0;
        f->haveEyeY = 0;
        f->haveViewYaw = 0;
        g64_fp_steady_reset(&f->steady);
    }
    f->mode = mode;
    f->reversed = g->reversed;
    f->facing = g->facing;
    f->onBall = g->onBall;
    if (f->haveLast && frame == f->lastFrame + 1)
        step = 1;
    else if (f->haveLast && frame == f->lastFrame)
        step = -1; /* the same frame drawn again */
    if (step == 1 || !f->steady.have)
        g64_fp_steady_step(&f->steady, step == 1 ? g->pos[0] - f->last[0] : 0.0f,
                           step == 1 ? g->pos[2] - f->last[2] : 0.0f, f->heading);
    for (i = 0; i < 3; i++)
        f->last[i] = g->pos[i];
    f->lastFrame = frame;
    f->haveLast = 1;

    /* The view looks along the heading: the mouse and the stick turn the view, and up walks where it looks. */
    if (!f->haveViewYaw) {
        f->viewYaw = f->heading;
        f->viewChase = 0;
        f->haveViewYaw = 1;
    }
    {
        float d = g64_fp_wrap(f->heading - f->viewYaw);
        if (fabsf(d) > G64_FP_ABOUT)
            f->viewChase = 1;
        if (!f->viewChase) {
            f->viewYaw = f->heading;
        } else if (step == 1) {
            f->viewYaw = g64_fp_wrap(f->viewYaw + clampf(d, -G64_FP_CHASE_TURN, G64_FP_CHASE_TURN));
            if (fabsf(g64_fp_wrap(f->heading - f->viewYaw)) <= G64_FP_CHASE_TURN) {
                f->viewYaw = f->heading;
                f->viewChase = 0;
            }
        }
    }

    if (mode == G64_FP_ALWAYS && g->pose[3][3] != 0.0f) {
        float dir[3] = {g->pose[2][0], g->pose[2][1], g->pose[2][2]};
        /* The glove's pose tips and rolls the view. Its yaw is the view's: the pose is turned about the up axis by
           the angle from the glove's facing to the view's yaw. The glove turns to the heading on its own. */
        float turn = g64_fp_wrap(f->viewYaw - g->facing), cs = cosf(turn), sn = sinf(turn), x;
        transform(g->pose, G64_FP_EYE_X, G64_FP_EYE_Y, G64_FP_EYE_Z, eye);
        unit(dir);
        up[0] = g->pose[1][0];
        up[1] = g->pose[1][1];
        up[2] = g->pose[1][2];
        unit(up);
        /* A turn by the yaw convention of camera.rot.y: x' = x cos + z sin, z' = z cos - x sin. */
        x = dir[0];
        dir[0] = x * cs + dir[2] * sn;
        dir[2] = dir[2] * cs - x * sn;
        x = up[0];
        up[0] = x * cs + up[2] * sn;
        up[2] = up[2] * cs - x * sn;
        {
            /* The eye turns about the glove's place with the view. */
            float ex = eye[0] - g->pos[0], ez = eye[2] - g->pos[2];
            eye[0] = g->pos[0] + ex * cs + ez * sn;
            eye[2] = g->pos[2] + ez * cs - ex * sn;
        }
        for (i = 0; i < 3; i++)
            look[i] = eye[i] + dir[i] * 100.0f;
    } else {
        float target = g->standY + G64_FP_STEADY_HEIGHT, yaw, pitch;
        if (!f->haveEyeY || fabsf(target - f->eyeY) > G64_FP_EYE_JUMP) {
            f->eyeY = target;
            f->haveEyeY = 1;
        } else if (step == 1 && f->vr) {
            /* VR: a low-pass by time, the same at every game frame rate. The bobbing of a walk and of L-mashing is
               smoothed; a jump still lifts the eye. */
            float dt = f->stepSeconds > 0.0f ? f->stepSeconds : 0.05f;
            f->eyeY += (target - f->eyeY) * (1.0f - expf(-dt / G64_FP_VR_EYE_TAU));
        } else if (step == 1) {
            /* L-mashing lifts the glove 19 and drops it again every few frames: the eye follows smoothly. */
            f->eyeY += (target - f->eyeY) * 0.3f;
        }
        yaw = f->viewYaw;
        pitch = mode == G64_FP_STEADY ? clampf(G64_FP_STEADY_PITCH + f->pitch, -G64_FP_PITCH_MAX, G64_FP_PITCH_MAX)
                                      : 0.0f;
        if (f->vr) {
            /* The head turns the view, not the glove's travel. */
            yaw = g64_fp_wrap(f->heading + f->headYaw);
            pitch = clampf(f->headPitch, -G64_FP_VR_PITCH_MAX, G64_FP_VR_PITCH_MAX);
        }
        eye[0] = g->pos[0];
        eye[1] = f->eyeY;
        eye[2] = g->pos[2];
        look[0] = eye[0] + sinf(yaw) * cosf(pitch) * 100.0f;
        look[1] = eye[1] + sinf(pitch) * 100.0f;
        look[2] = eye[2] + cosf(yaw) * cosf(pitch) * 100.0f;
        up[0] = up[2] = 0.0f;
        up[1] = 1.0f;
        if (f->vr) {
            /* Square to the way the view looks, with no roll: the head may look nearly straight up or down. */
            up[0] = -sinf(pitch) * sinf(yaw);
            up[1] = cosf(pitch);
            up[2] = -sinf(pitch) * cosf(yaw);
        }
    }
    f->active = 1;
    return 1;
}

static int8_t clamp_axis(float v) {
    long r = lroundf(v);
    return (int8_t)(r < -80 ? -80 : r > 80 ? 80 : r);
}

/* VR: the stick and the d-pad walk the way they point, from where the head looks: up ahead, right to the right, down
   back toward the player. Nothing here turns the heading: the right stick does (g64_fp_turn). C-left and C-right
   reach the game. */
static void fp_input_vr(g64_firstperson *f, uint16_t *buttons, int8_t *x, int8_t *y) {
    int sx = *x, sy = *y;
    float dir, mag, angle;
    if (sx == 0 && sy == 0 && (*buttons & 0x0F00)) {
        if (*buttons & 0x0800)
            sy = 79;
        else if (*buttons & 0x0400)
            sy = -79;
        if (*buttons & 0x0200)
            sx = -79;
        else if (*buttons & 0x0100)
            sx = 79;
    }
    *buttons = (uint16_t)(*buttons & ~0x0F00);
    if (sx > -G64_FP_DEAD && sx < G64_FP_DEAD && sy > -G64_FP_DEAD && sy < G64_FP_DEAD) {
        *x = *y = 0;
        return;
    }
    mag = sqrtf((float)(sx * sx + sy * sy));
    if (mag > 80.0f)
        mag = 80.0f;
    /* The stick's angle from up, to the right positive; the yaw falls to the right. */
    dir = f->heading + f->headYaw - atan2f((float)sx, (float)sy);
    if (f->mode == G64_FP_STEADY && f->reversed)
        dir += PI_F;
    angle = f->gameYaw - dir;
    *x = clamp_axis(mag * sinf(angle));
    *y = clamp_axis(mag * cosf(angle));
}

void g64_fp_turn(g64_firstperson *f, float radians) {
    if (!f->active)
        return;
    f->heading = g64_fp_wrap(f->heading + radians);
}

void g64_fp_look_code(const float eye[3], const float look[3], uint16_t *yaw, uint16_t *pitch) {
    float dx = look[0] - eye[0], dy = look[1] - eye[1], dz = look[2] - eye[2];
    float flat = sqrtf(dx * dx + dz * dz);
    /* A view straight up or down has no yaw of its own: 0. */
    float y = flat > 0.0f ? atan2f(dx, dz) : 0.0f;
    float p = flat > 0.0f || dy != 0.0f ? atan2f(dy, flat) : 0.0f;
    long steps = lroundf(y * (32768.0f / PI_F));
    long tilt = lroundf(p * (32767.0f / (PI_F * 0.5f)));
    if (tilt > 32767)
        tilt = 32767;
    if (tilt < -32767)
        tilt = -32767;
    *yaw = (uint16_t)(steps & 0xFFFF);
    *pitch = (uint16_t)(32768 + tilt);
}

void g64_fp_look_at(const float eye[3], uint16_t yaw, uint16_t pitch, float look[3]) {
    float y = (float)(int16_t)yaw * (PI_F / 32768.0f), p = (float)((int)pitch - 32768) * (PI_F * 0.5f / 32767.0f);
    /* Never straight up or down: the view's up direction is the world's. */
    if (p > 1.5f)
        p = 1.5f;
    if (p < -1.5f)
        p = -1.5f;
    look[0] = eye[0] + sinf(y) * cosf(p) * 100.0f;
    look[1] = eye[1] + sinf(p) * 100.0f;
    look[2] = eye[2] + cosf(y) * cosf(p) * 100.0f;
}

void g64_fp_input(g64_firstperson *f, uint16_t *buttons, int8_t *x, int8_t *y) {
    int sx, sy;
    float dir, mag, angle;
    if (!f->active)
        return;
    if (f->vr) {
        fp_input_vr(f, buttons, x, y);
        return;
    }
    /* C-right turns right: the yaw falls, as the game's stick to the right turns the glove. A held turn starts slow
       for a small aim and speeds up to G64_FP_C_TURN_MAX. */
    if (*buttons & 0x0003) {
        float turn = G64_FP_C_TURN + (float)f->turnHeld * G64_FP_C_TURN_RAMP;
        if (turn > G64_FP_C_TURN_MAX)
            turn = G64_FP_C_TURN_MAX;
        if (*buttons & 0x0001)
            f->heading = g64_fp_wrap(f->heading - turn);
        if (*buttons & 0x0002)
            f->heading = g64_fp_wrap(f->heading + turn);
        f->turnHeld++;
    } else {
        f->turnHeld = 0;
    }
    *buttons = (uint16_t)(*buttons & ~0x0003);
    sx = *x;
    sy = *y;
    /* The game reads a resting stick and the d-pad as a full stick (controller.c). */
    if (sx == 0 && sy == 0 && (*buttons & 0x0F00)) {
        if (*buttons & 0x0800)
            sy = 79;
        else if (*buttons & 0x0400)
            sy = -79;
        if (*buttons & 0x0200)
            sx = -79;
        else if (*buttons & 0x0100)
            sx = 79;
        *buttons = (uint16_t)(*buttons & ~0x0F00);
    }
    if (sx > -G64_FP_DEAD && sx < G64_FP_DEAD)
        sx = 0;
    if (sy > -G64_FP_DEAD && sy < G64_FP_DEAD)
        sy = 0;
    *x = *y = 0;
    if (sx != 0 || sy != 0) {
        /* The stick walks the way it points, from where the view looks: up ahead, down back, left and right to the
           sides. Right is a quarter turn less than the heading. */
        dir = f->heading - atan2f((float)sx, (float)sy);
        mag = sqrtf((float)(sx * sx + sy * sy));
        /* On a ball walk that goes against the stick (not on Easy), the stick is turned round: the ball goes the way
           the stick points. */
        if (f->mode == G64_FP_STEADY && f->reversed)
            dir += PI_F;
    } else if (f->mode == G64_FP_ALWAYS && !f->onBall &&
               fabsf(g64_fp_wrap(f->heading - f->facing)) > G64_FP_FACE_SLACK) {
        /* The Always view is the glove's: a glove at rest that faces away from the heading (after a strafe, a walk
           back, the mouse, or the right stick) gets a small stick toward it, and turns to it. */
        dir = f->heading;
        mag = (float)G64_FP_TURN_STICK;
    } else {
        return;
    }
    if (mag > 80.0f)
        mag = 80.0f;
    /* The game moves the glove to camera.rot.y less the stick's angle, atan2(x, y). */
    angle = f->gameYaw - dir;
    *x = clamp_axis(mag * sinf(angle));
    *y = clamp_axis(mag * cosf(angle));
}

void g64_fp_motion(g64_firstperson *f, int dx, int dy, int sensitivity, int invertY) {
    /* A tenth of a degree for each count at sensitivity 10. */
    float k = (float)(sensitivity < 1 ? 1 : sensitivity > 40 ? 40 : sensitivity) * (PI_F / 18000.0f);
    if (!f->active)
        return;
    f->heading = g64_fp_wrap(f->heading - (float)dx * k);
    /* Mouse up (dy below 0) looks up. */
    f->pitch = clampf(f->pitch - (float)(invertY ? -dy : dy) * k, -G64_FP_PITCH_MAX, G64_FP_PITCH_MAX);
}
