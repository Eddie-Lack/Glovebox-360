/* g64coopdx: the map scaler (docs/map-scaler.md). A session's scale for the level: one factor for each axis, in
   hundredths. The level file's places, sizes and distances are multiplied by it while the level is read (parse.c).
   Glover, the ball and the enemies keep their own size and speed. At 100/100/100 nothing changes. */
#ifndef G64SCALE_H
#define G64SCALE_H

/* The smallest and largest factor, in hundredths. */
#define G64_SCALE_MIN 25
#define G64_SCALE_MAX 300
#define G64_SCALE_ONE 100
/* A height the game gives an object that is out of the way (a ball that isn't in the level, a hidden platform). */
#define G64_SCALE_HIDDEN (-5000.0f)

/* Sets the scale that the next level start uses. Each factor is clamped to G64_SCALE_MIN .. G64_SCALE_MAX. The game
   that builds an instance calls it before the level starts (src/client/instances.c). */
void G64SetScale(s32 x, s32 y, s32 z);
/* The scale now, in hundredths: axis 0, 1 or 2. */
s32 G64ScaleGet(s32 axis);
/* 1 when the scale is not 100/100/100. */
s32 G64ScaleOn(void);
/* A number for the hash that machines compare: 0 at 100/100/100. */
u32 G64ScaleHash(void);

/* The helpers that parse.c calls on a value it has just read. Each does nothing at 100/100/100. */
/* A place or a size: each axis times its factor. */
void G64ScaleVec(Vec3 *v);
/* One axis of a place or a size (0 x, 1 y, 2 z). A height at G64_SCALE_HIDDEN or below stays. */
void G64ScaleAxis(f32 *v, s32 axis);
/* A distance with no axis, such as a radius: times the largest factor. */
void G64ScaleLen(f32 *v);
/* A distance that must stay below every distance of a scaled area, such as the least step between two random
   points of a box: times the smallest factor. */
void G64ScaleSmallest(f32 *v);
/* A distance that the file gives as a whole number, clamped to 32767: times the largest factor. */
void G64ScaleLen16(s16 *v);

#endif
