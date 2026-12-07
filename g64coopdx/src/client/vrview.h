/* The VR view (docs/vr.md): the math that turns a headset's head and eyes into the matrices of each eye's picture.
 *
 * Two times:
 *   - Build time, once a game frame (netplay_frame). The game's camera stands at the glove's eyes and looks where the
 *     head looked then (its yaw and pitch, never its roll). Its field of view is wide enough for both eyes and a
 *     margin. The game builds its display lists with that camera. That head orientation is the build orientation.
 *   - Draw time, each drawn frame and each eye. The renderer replaces the game's projection with the eye's projection
 *     times the eye's view from the game's camera. That view takes the head's latest pose relative to the build
 *     orientation, and the eye's place in the head.
 *
 * Conventions, as OpenXR has them: x is right, y is up and the view looks along -z. A positive yaw turns left; a
 * positive pitch looks up. Positions are in meters; G64_VR_UNITS_PER_METER turns them into the game's units.
 * Matrices are 16 floats in OpenGL's order: column-major, for column vectors. The renderer's row-vector matrices
 * (weemitt's gfx_dl.c) are the same 16 floats.
 *
 * Plain C. Nothing here touches the game's state. */
#ifndef G64_VRVIEW_H
#define G64_VRVIEW_H

/* The game's units in one meter, by default: the world's scale. A glove stands with its middle 13 units over a floor
   (weemitt's docs/host-world.md), and the first-person eye is 10 units higher (G64_FP_STEADY_HEIGHT): 23 units. At 14
   units a meter the eye feels 1.64 m high, as a person's. g64_vr_set_units_per_meter changes it. */
#define G64_VR_UNITS_PER_METER 14.0f
/* The menu's scales (VR SCALE): SMALL (the eye feels 0.6 m high), HUMAN (1.64 m) and TALL (2.3 m). */
#define G64_VR_SCALE_SMALL 0
#define G64_VR_SCALE_HUMAN 1
#define G64_VR_SCALE_TALL 2
#define G64_VR_SCALES 3
/* The margin around both eyes' fields of view that the game's camera covers, in radians: the head may turn this much
   between two game frames before the picture's edges miss parts of the scene. */
#define G64_VR_MARGIN 0.18f
/* The head-locked panel of the screen's parts (the counts, text, menus): its distance in meters, and the tangents of
   half its width and half its height (about 64 by 49 degrees, the game's 4:3). */
#define G64_VR_PANEL_DIST 2.0f
#define G64_VR_PANEL_TAN_X 0.625f
#define G64_VR_PANEL_TAN_Y 0.46875f

typedef struct {
    float x, y, z, w;
} g64_vr_quat;

typedef struct {
    g64_vr_quat orientation;
    float position[3]; /* meters */
} g64_vr_pose;

/* An eye's field of view, as OpenXR's XrFovf: angles in radians; left and down are negative. */
typedef struct {
    float left, right, up, down;
} g64_vr_fov;

typedef struct {
    g64_vr_pose pose; /* the eye in the head's space */
    g64_vr_fov fov;
} g64_vr_eye;

/* What the renderer needs for one eye (weemitt's GfxEye). */
typedef struct {
    float view[16];  /* the eye's view from the game's camera, in game units */
    float panel[16]; /* the game's screen (its clip space) on the head-locked panel, to the eye's clip space */
    float sky[16];   /* the game's screen at its own field of view, far away, to the eye's clip space */
    float skyYaw[16]; /* a direction in the game's camera turned back by its pitch (its yaw alone, level) to the eye's
                         clip space: the sky's cylinder */
    float skyPitch;  /* the game's camera's pitch at build time, radians, up positive */
    float tanLeft, tanRight, tanUp, tanDown;
} g64_vr_eye_draw;

/* The world's scale: the game's units in one meter (G64_VR_UNITS_PER_METER at first). Values outside 1 to 1000 are
   clamped. */
void g64_vr_set_units_per_meter(float units);
float g64_vr_units_per_meter(void);
/* The units per meter of a menu scale (G64_VR_SCALE_SMALL and the others). */
float g64_vr_scale_units(int scale);

g64_vr_quat g64_vr_quat_identity(void);
g64_vr_quat g64_vr_quat_mul(g64_vr_quat a, g64_vr_quat b);
g64_vr_quat g64_vr_quat_conj(g64_vr_quat q);
g64_vr_quat g64_vr_quat_normalize(g64_vr_quat q);
/* The turn by angle radians around the unit axis (x, y, z). */
g64_vr_quat g64_vr_quat_axis(float x, float y, float z, float angle);
/* The yaw, then the pitch: q = yaw(y axis) * pitch(x axis). No roll. */
g64_vr_quat g64_vr_quat_yaw_pitch(float yaw, float pitch);
/* The spherical blend from a to b, t from 0 to 1, the short way round. */
g64_vr_quat g64_vr_quat_slerp(g64_vr_quat a, g64_vr_quat b, float t);
void g64_vr_quat_rotate(g64_vr_quat q, const float v[3], float out[3]);
/* The yaw and the pitch of the way q looks (q times -z). The roll is left out. */
void g64_vr_yaw_pitch(g64_vr_quat q, float *yaw, float *pitch);

/* r = a * b, 4x4 in OpenGL's order. r may not be a or b. */
void g64_vr_mat_mul(float r[16], const float a[16], const float b[16]);
/* The rigid inverse of the pose's matrix (rotation and translation), scaled: the view from the pose. */
void g64_vr_pose_matrix(const g64_vr_pose *p, float scale, float m[16]);
/* The inverse of a 4x4 matrix. Returns 0 when it has none. */
int g64_vr_mat_inverse(float r[16], const float m[16]);
/* The projection of an eye's field of view, OpenGL's style: near and far are distances along -z. */
void g64_vr_projection(const g64_vr_fov *fov, float near, float far, float m[16]);
/* The game's projection: a symmetric vertical field of view in degrees, 4:3, as guPerspective makes it. */
void g64_vr_game_projection(float fovDegrees, float near, float far, float m[16]);

/* The vertical field of view, in whole degrees, of a 4:3 view that covers both eyes plus G64_VR_MARGIN. */
int g64_vr_cover_fov(const g64_vr_eye eyes[2]);

/* The view of an eye from the game's camera. build is the head orientation that the game's camera turned by at build
   time (in the frame the head moves in); head is the head's pose now. */
void g64_vr_eye_view(g64_vr_quat build, const g64_vr_pose *head, const g64_vr_eye *eye, float out[16]);
/* All the renderer needs for one eye. gameFov is the game's own vertical field of view in degrees (before VR widened
   it). */
void g64_vr_eye_draw_make(g64_vr_quat build, const g64_vr_pose *head, const g64_vr_eye *eye, float gameFov,
                          g64_vr_eye_draw *out);

/* A backdrop's point on the sky's cylinder (docs/vr.md, "The sky"). The game scrolls a wrapping backdrop by
   pixelsPerRadian for each radian its camera turns. A point (x, y) of the game's 320 x 240 screen lies at the yaw
   (x - 160) / pixelsPerRadian to the right of the camera's way, and at the height the game's own projection (a
   vertical field of view of gameFov degrees) gives y, plus the camera's pitch. Writes the direction in the camera's
   level frame (x right, y up, -z ahead), for skyYaw. */
void g64_vr_sky_direction(float x, float y, float pixelsPerRadian, float gameFov, float pitch, float dir[3]);

/* The center of the head's space: where the game's camera looks ahead. g64_vr_center_make takes it from a head's pose
   in the runtime's space: the head's yaw and place, without its pitch and roll. g64_vr_center_apply gives a head's
   pose relative to it: the center's yaw and place taken away. */
void g64_vr_center_make(const g64_vr_pose *raw, g64_vr_pose *center);
void g64_vr_center_apply(const g64_vr_pose *center, const g64_vr_pose *raw, g64_vr_pose *out);

/* A headset for tests without one (--vr-test): two eyes 64 mm apart with symmetric fields of view of 50 degrees each
   way. */
void g64_vr_test_eyes(g64_vr_eye eyes[2]);
/* The test's head at a time in game frames: it turns left and right (0.5 radians, every 200 frames) and up and down
   (0.2 radians, every 300 frames). */
void g64_vr_test_head(double frames, g64_vr_pose *head);

#endif
