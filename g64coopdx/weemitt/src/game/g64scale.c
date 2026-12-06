/* g64coopdx: the map scaler (g64scale.h). */
PORT_C_BEGIN
#include "common.h"
#include "g64scale.h"

/* The scale in hundredths, and as factors. Part of the game's state: the engine's savestates hold it. */
static s32 scaleHundredths[3] = {G64_SCALE_ONE, G64_SCALE_ONE, G64_SCALE_ONE};
static f32 scaleFactor[3] = {1.0f, 1.0f, 1.0f};
static f32 scaleLargest = 1.0f;
static f32 scaleSmallest = 1.0f;
static s32 scaleOn;

static s32 clamp_scale(s32 v) {
    return v < G64_SCALE_MIN ? G64_SCALE_MIN : v > G64_SCALE_MAX ? G64_SCALE_MAX : v;
}

void G64SetScale(s32 x, s32 y, s32 z) {
    s32 i;
    scaleHundredths[0] = clamp_scale(x);
    scaleHundredths[1] = clamp_scale(y);
    scaleHundredths[2] = clamp_scale(z);
    scaleLargest = 0.0f;
    scaleSmallest = 100.0f;
    scaleOn = 0;
    for (i = 0; i < 3; i++) {
        /* A division by 100 gives the same bits on every machine. */
        scaleFactor[i] = (f32)scaleHundredths[i] / 100.0f;
        if (scaleFactor[i] > scaleLargest)
            scaleLargest = scaleFactor[i];
        if (scaleFactor[i] < scaleSmallest)
            scaleSmallest = scaleFactor[i];
        if (scaleHundredths[i] != G64_SCALE_ONE)
            scaleOn = 1;
    }
}

s32 G64ScaleGet(s32 axis) {
    return axis >= 0 && axis < 3 ? scaleHundredths[axis] : G64_SCALE_ONE;
}

s32 G64ScaleOn(void) {
    return scaleOn;
}

u32 G64ScaleHash(void) {
    if (!scaleOn)
        return 0;
    return (u32)scaleHundredths[0] | (u32)scaleHundredths[1] << 10 | (u32)scaleHundredths[2] << 20;
}

void G64ScaleAxis(f32 *v, s32 axis) {
    if (!scaleOn || axis < 0 || axis > 2)
        return;
    /* A height of G64_SCALE_HIDDEN or below is the game's mark for an object that is out of the way. It stays. */
    if (axis == 1 && *v <= G64_SCALE_HIDDEN)
        return;
    *v *= scaleFactor[axis];
}

void G64ScaleVec(Vec3 *v) {
    G64ScaleAxis(&v->x, 0);
    G64ScaleAxis(&v->y, 1);
    G64ScaleAxis(&v->z, 2);
}

void G64ScaleLen(f32 *v) {
    if (scaleOn)
        *v *= scaleLargest;
}

void G64ScaleSmallest(f32 *v) {
    if (scaleOn)
        *v *= scaleSmallest;
}

void G64ScaleLen16(s16 *v) {
    f32 f;
    if (!scaleOn)
        return;
    f = (f32)*v * scaleLargest;
    *v = f > 32767.0f ? 32767 : f < -32768.0f ? -32768 : (s16)f;
}

PORT_C_END
