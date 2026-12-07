/* Tests of the VR view's math (src/client/vrview.c) and of the first-person view's VR heading (firstperson.c),
 * without the game or a headset: the eye's projection from its field of view, symmetric and not; the yaw's sign and
 * the axes; the eye's view from the game's camera; the field of view that covers both eyes; the panel and the sky; the
 * inverse and the blend; the stick and the view that follow the head's yaw; the sky's cylinder; the world's scale; the
 * controllers' mapping (vrinput.c): the buttons, the triggers' and grips' hysteresis, the d-pad, the turns, the menu
 * button's Start and recenter, the merge with the window's pad and the test's controls.
 *
 * It prints values rounded to 3 places: the Linux and the Windows program must print the same.
 *
 * Usage: vrview_test. Exits with 1 if a test fails. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../src/client/firstperson.h"
#include "../../src/client/vrinput.h"
#include "../../src/client/vrview.h"

#define PI_F 3.14159265f

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

static int near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

/* A value to print: one that rounds to zero prints as 0.000, never -0.000, whatever the C library gives. */
static double shown(float v) { return fabsf(v) < 0.0005f ? 0.0 : (double)v; }

/* m * (x, y, z, w), OpenGL's order. */
static void apply(const float m[16], const float v[4], float out[4]) {
    int r;
    for (r = 0; r < 4; r++)
        out[r] = m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * v[3];
}

/* The point after the projection, divided by w. */
static void ndc(const float m[16], float x, float y, float z, float out[3]) {
    float v[4] = {x, y, z, 1.0f}, c[4];
    apply(m, v, c);
    out[0] = c[0] / c[3];
    out[1] = c[1] / c[3];
    out[2] = c[2] / c[3];
}

static g64_vr_pose still_head(void) {
    g64_vr_pose h;
    memset(&h, 0, sizeof h);
    h.orientation = g64_vr_quat_identity();
    return h;
}

int main(void) {
    char text[200];
    float m[16], p[3];
    g64_vr_eye eyes[2];
    g64_vr_fov fov;

    /* The projection: a point at an edge of the field of view lies on the edge of the picture. */
    fov.left = -0.9f, fov.right = 0.7f, fov.up = 0.8f, fov.down = -1.0f;
    g64_vr_projection(&fov, 1.0f, 1000.0f, m);
    ndc(m, tanf(0.7f) * 10.0f, 0.0f, -10.0f, p);
    snprintf(text, sizeof text, "projection: the right edge is at x 1 (%.3f)", shown(p[0]));
    check(near(p[0], 1.0f, 1e-4f), text);
    ndc(m, tanf(-0.9f) * 10.0f, 0.0f, -10.0f, p);
    snprintf(text, sizeof text, "projection: the left edge is at x -1 (%.3f)", shown(p[0]));
    check(near(p[0], -1.0f, 1e-4f), text);
    ndc(m, 0.0f, tanf(0.8f) * 10.0f, -10.0f, p);
    snprintf(text, sizeof text, "projection: the top edge is at y 1 (%.3f)", shown(p[1]));
    check(near(p[1], 1.0f, 1e-4f), text);
    ndc(m, 0.0f, tanf(-1.0f) * 10.0f, -10.0f, p);
    snprintf(text, sizeof text, "projection: the bottom edge is at y -1 (%.3f)", shown(p[1]));
    check(near(p[1], -1.0f, 1e-4f), text);
    ndc(m, 0.0f, 0.0f, -10.0f, p);
    snprintf(text, sizeof text, "projection: straight ahead lies off the middle of an asymmetric eye (%.3f %.3f)",
             shown(p[0]), shown(p[1]));
    check(p[0] > 0.05f && p[1] > 0.05f, text);
    ndc(m, 0.0f, 0.0f, -1.0f, p);
    snprintf(text, sizeof text, "projection: the near plane is at depth -1 (%.3f)", shown(p[2]));
    check(near(p[2], -1.0f, 1e-4f), text);
    ndc(m, 0.0f, 0.0f, -1000.0f, p);
    snprintf(text, sizeof text, "projection: the far plane is at depth 1 (%.3f)", shown(p[2]));
    check(near(p[2], 1.0f, 1e-3f), text);

    /* The game's projection, 45 degrees and 4:3, as guPerspective makes it. */
    g64_vr_game_projection(45.0f, 2.0f, 1000.0f, m);
    snprintf(text, sizeof text, "game projection: 45 degrees and 4:3 (%.3f %.3f)", shown(m[0]), shown(m[5]));
    check(near(m[5], 1.0f / tanf(22.5f * PI_F / 180.0f), 1e-4f) && near(m[0], m[5] * 0.75f, 1e-4f), text);

    /* The yaw's sign and the axes: a positive yaw turns left, a positive pitch looks up. */
    {
        static const float ahead[3] = {0.0f, 0.0f, -1.0f};
        float v[3], yaw, pitch;
        g64_vr_quat q = g64_vr_quat_yaw_pitch(0.4f, 0.0f);
        g64_vr_quat_rotate(q, ahead, v);
        snprintf(text, sizeof text, "a yaw of 0.4 looks to the left (%.3f %.3f %.3f)", shown(v[0]), shown(v[1]),
                 shown(v[2]));
        check(v[0] < -0.38f && v[0] > -0.40f && near(v[1], 0.0f, 1e-5f), text);
        q = g64_vr_quat_yaw_pitch(0.0f, 0.3f);
        g64_vr_quat_rotate(q, ahead, v);
        snprintf(text, sizeof text, "a pitch of 0.3 looks up (%.3f %.3f %.3f)", shown(v[0]), shown(v[1]),
                 shown(v[2]));
        check(near(v[1], sinf(0.3f), 1e-4f), text);
        q = g64_vr_quat_yaw_pitch(-0.7f, 0.25f);
        g64_vr_yaw_pitch(q, &yaw, &pitch);
        snprintf(text, sizeof text, "yaw and pitch come back from the quaternion (%.3f %.3f)", shown(yaw),
                 shown(pitch));
        check(near(yaw, -0.7f, 1e-4f) && near(pitch, 0.25f, 1e-4f), text);
        /* A roll of the head changes neither. */
        q = g64_vr_quat_mul(q, g64_vr_quat_axis(0.0f, 0.0f, 1.0f, 0.5f));
        g64_vr_yaw_pitch(q, &yaw, &pitch);
        snprintf(text, sizeof text, "a roll leaves the yaw and the pitch (%.3f %.3f)", shown(yaw), shown(pitch));
        check(near(yaw, -0.7f, 1e-4f) && near(pitch, 0.25f, 1e-4f), text);
    }

    /* The eye's view from the game's camera. */
    g64_vr_test_eyes(eyes);
    {
        g64_vr_pose head = still_head();
        float v[4] = {0.0f, 0.0f, -50.0f, 1.0f}, c[4], r[4];
        g64_vr_eye_view(g64_vr_quat_identity(), &head, &eyes[1], m);
        apply(m, v, c);
        snprintf(text, sizeof text, "the right eye sees a point ahead to its left by half the eyes' distance (%.3f)",
                 shown(c[0]));
        check(near(c[0], -0.032f * G64_VR_UNITS_PER_METER, 1e-4f) && near(c[2], -50.0f, 1e-4f), text);
        g64_vr_eye_view(g64_vr_quat_identity(), &head, &eyes[0], m);
        apply(m, v, r);
        snprintf(text, sizeof text, "the left eye sees it to its right (%.3f)", shown(r[0]));
        check(near(r[0], 0.032f * G64_VR_UNITS_PER_METER, 1e-4f), text);

        /* The head turns left after the build: what the game's camera saw ahead goes to the right. */
        head.orientation = g64_vr_quat_yaw_pitch(0.3f, 0.0f);
        g64_vr_eye_view(g64_vr_quat_identity(), &head, &eyes[0], m);
        apply(m, v, c);
        snprintf(text, sizeof text, "a head turned left after the build sees the point ahead to the right (%.3f)",
                 shown(c[0] / -c[2]));
        check(near(c[0] / -c[2], tanf(0.3f), 0.01f), text);
        /* The game's camera was built turned as the head is now: the eye only stands aside. */
        g64_vr_eye_view(head.orientation, &head, &eyes[0], m);
        snprintf(text, sizeof text, "built with the head's own turn, the eye's view does not turn (%.3f %.3f %.3f)",
                 shown(m[0]), shown(m[5]), shown(m[10]));
        check(near(m[0], 1.0f, 1e-5f) && near(m[5], 1.0f, 1e-5f) && near(m[10], 1.0f, 1e-5f) &&
                  near(m[8], 0.0f, 1e-5f) && near(m[2], 0.0f, 1e-5f) && near(m[12], 0.032f * G64_VR_UNITS_PER_METER, 1e-4f),
              text);
        /* The head moves 0.1 m to the right: the world goes left by a meter's units times 0.1. */
        head.orientation = g64_vr_quat_identity();
        head.position[0] = 0.1f;
        g64_vr_eye_view(g64_vr_quat_identity(), &head, &eyes[0], m);
        apply(m, v, c);
        snprintf(text, sizeof text, "a head that moves right sees the point move left (%.3f)", shown(c[0]));
        check(near(c[0], (0.032f - 0.1f) * G64_VR_UNITS_PER_METER, 1e-4f), text);
    }

    /* The game's field of view that covers both eyes and the margin. */
    {
        int f = g64_vr_cover_fov(eyes);
        float want = 2.0f * (50.0f + G64_VR_MARGIN * 180.0f / PI_F);
        snprintf(text, sizeof text, "the cover field of view of two 100-degree eyes is %d degrees", f);
        check(f >= (int)want && f <= (int)want + 1, text);
    }

    /* The panel: the middle of the game's screen in front of the head; its corner at the panel's size. */
    {
        g64_vr_eye center = eyes[0];
        g64_vr_eye_draw d;
        g64_vr_pose head = still_head();
        center.pose.position[0] = 0.0f;
        g64_vr_eye_draw_make(g64_vr_quat_identity(), &head, &center, 45.0f, &d);
        ndc(d.panel, 0.0f, 0.0f, 0.5f, p);
        snprintf(text, sizeof text, "panel: the screen's middle is the eye's middle (%.3f %.3f), depth kept (%.3f)",
                 shown(p[0]), shown(p[1]), shown(p[2]));
        check(near(p[0], 0.0f, 1e-4f) && near(p[1], 0.0f, 1e-4f) && near(p[2], 0.5f, 1e-4f), text);
        ndc(d.panel, 1.0f, 1.0f, 0.0f, p);
        snprintf(text, sizeof text, "panel: the screen's corner (%.3f %.3f)", shown(p[0]), shown(p[1]));
        check(near(p[0], G64_VR_PANEL_TAN_X / tanf(50.0f * PI_F / 180.0f), 1e-4f) &&
                  near(p[1], G64_VR_PANEL_TAN_Y / tanf(50.0f * PI_F / 180.0f), 1e-4f),
              text);
        /* The left eye sees the panel a little to its right. */
        g64_vr_eye_draw_make(g64_vr_quat_identity(), &head, &eyes[0], 45.0f, &d);
        ndc(d.panel, 0.0f, 0.0f, 0.0f, p);
        snprintf(text, sizeof text, "panel: the left eye sees it a little to the right (%.3f)", shown(p[0]));
        check(p[0] > 0.005f && p[0] < 0.05f, text);

        /* The sky: the right edge of the game's own 45-degree view lies at that angle in the eye. */
        g64_vr_eye_draw_make(g64_vr_quat_identity(), &head, &center, 45.0f, &d);
        ndc(d.sky, 1.0f, 0.0f, 1.0f, p);
        snprintf(text, sizeof text, "sky: the game's right edge in the eye (%.3f)", shown(p[0]));
        check(near(p[0], tanf(22.5f * PI_F / 180.0f) * 4.0f / 3.0f / tanf(50.0f * PI_F / 180.0f), 1e-3f), text);
        /* A head turned left after the build sees the sky's middle to the right. */
        head.orientation = g64_vr_quat_yaw_pitch(0.2f, 0.0f);
        g64_vr_eye_draw_make(g64_vr_quat_identity(), &head, &center, 45.0f, &d);
        ndc(d.sky, 0.0f, 0.0f, 1.0f, p);
        snprintf(text, sizeof text, "sky: a head turned left sees it go right (%.3f)", shown(p[0]));
        check(near(p[0], tanf(0.2f) / tanf(50.0f * PI_F / 180.0f), 1e-3f), text);
    }

    /* The inverse and the blend. */
    {
        float inv[16], id[16];
        int i, ok = 1;
        g64_vr_projection(&fov, 1.0f, 1000.0f, m);
        ok = g64_vr_mat_inverse(inv, m);
        g64_vr_mat_mul(id, m, inv);
        for (i = 0; i < 16; i++)
            ok &= near(id[i], (i % 5) == 0 ? 1.0f : 0.0f, 1e-4f);
        check(ok, "the inverse of a projection gives the identity");
        memset(m, 0, sizeof m);
        check(!g64_vr_mat_inverse(inv, m), "a matrix of zeros has no inverse");
    }
    {
        float yaw, pitch;
        g64_vr_quat q = g64_vr_quat_slerp(g64_vr_quat_yaw_pitch(0.2f, 0.0f), g64_vr_quat_yaw_pitch(0.6f, 0.0f), 0.25f);
        g64_vr_yaw_pitch(q, &yaw, &pitch);
        snprintf(text, sizeof text, "a quarter of the blend from 0.2 to 0.6 is 0.3 (%.3f)", shown(yaw));
        check(near(yaw, 0.3f, 1e-4f), text);
    }

    /* The center: a head turned 0.7 left and looking up 0.3, at (1, 1.6, -2) meters in the runtime's space. Relative
       to the center, it looks ahead at its own pitch and stands at the middle. A head turned 0.2 more and moved
       0.5 m along the center's forward is turned 0.2 and 0.5 m ahead. */
    {
        static const float ahead[3] = {0.0f, 0.0f, -1.0f};
        g64_vr_pose raw, center, out;
        float yaw, pitch, fwd[3];
        raw.orientation = g64_vr_quat_yaw_pitch(0.7f, 0.3f);
        raw.position[0] = 1.0f, raw.position[1] = 1.6f, raw.position[2] = -2.0f;
        g64_vr_center_make(&raw, &center);
        g64_vr_center_apply(&center, &raw, &out);
        g64_vr_yaw_pitch(out.orientation, &yaw, &pitch);
        snprintf(text, sizeof text, "center: the head at the center looks ahead (%.3f) at its pitch (%.3f), at the "
                 "middle (%.3f %.3f %.3f)", shown(yaw), shown(pitch), shown(out.position[0]), shown(out.position[1]),
                 shown(out.position[2]));
        check(near(yaw, 0.0f, 1e-4f) && near(pitch, 0.3f, 1e-4f) && near(out.position[0], 0.0f, 1e-5f) &&
                  near(out.position[1], 0.0f, 1e-5f) && near(out.position[2], 0.0f, 1e-5f), text);
        g64_vr_quat_rotate(center.orientation, ahead, fwd);
        raw.orientation = g64_vr_quat_yaw_pitch(0.9f, 0.0f);
        raw.position[0] += 0.5f * fwd[0], raw.position[1] += 0.5f * fwd[1], raw.position[2] += 0.5f * fwd[2];
        g64_vr_center_apply(&center, &raw, &out);
        g64_vr_yaw_pitch(out.orientation, &yaw, &pitch);
        snprintf(text, sizeof text, "center: a head turned 0.2 more and 0.5 m forward (%.3f; %.3f %.3f %.3f)",
                 shown(yaw), shown(out.position[0]), shown(out.position[1]), shown(out.position[2]));
        check(near(yaw, 0.2f, 1e-4f) && near(pitch, 0.0f, 1e-4f) && near(out.position[0], 0.0f, 1e-5f) &&
                  near(out.position[1], 0.0f, 1e-5f) && near(out.position[2], -0.5f, 1e-5f), text);
        /* A step to the head's right at the center is a step along +x. */
        raw.orientation = g64_vr_quat_yaw_pitch(0.7f, 0.0f);
        raw.position[0] = 1.0f + cosf(0.7f) * 0.25f, raw.position[1] = 1.6f, raw.position[2] = -2.0f - sinf(0.7f) * 0.25f;
        g64_vr_center_apply(&center, &raw, &out);
        snprintf(text, sizeof text, "center: a step to the right is along +x (%.3f %.3f %.3f)",
                 shown(out.position[0]), shown(out.position[1]), shown(out.position[2]));
        check(near(out.position[0], 0.25f, 1e-5f) && near(out.position[2], 0.0f, 1e-5f), text);
    }

    /* The test head: still at frame 0, turned left at frame 50, its pitch down at frame 200. */
    {
        g64_vr_pose head;
        float yaw, pitch;
        g64_vr_test_head(0.0, &head);
        g64_vr_yaw_pitch(head.orientation, &yaw, &pitch);
        check(near(yaw, 0.0f, 1e-5f) && near(pitch, 0.0f, 1e-5f), "the test head looks ahead at frame 0");
        g64_vr_test_head(50.0, &head);
        g64_vr_yaw_pitch(head.orientation, &yaw, &pitch);
        snprintf(text, sizeof text, "the test head at frame 50 (%.3f %.3f)", shown(yaw), shown(pitch));
        check(near(yaw, 0.5f, 1e-4f) && pitch > 0.0f, text);
    }

    /* The first-person view in VR: it looks along the heading plus the head's yaw, at the head's pitch, and the stick
       walks that way. */
    {
        g64_firstperson f;
        g64_fp_glove g;
        float eye[3], look[3], up[3], yaw;
        uint16_t buttons = 0;
        int8_t x = 0, y = 80;
        memset(&g, 0, sizeof g);
        g.game[2] = -100.0f; /* the game's camera looks along +z: camera.rot.y 0 */
        g64_fp_reset(&f);
        f.vr = 1;
        f.headYaw = 0.5f;
        f.headPitch = 0.3f;
        g64_fp_view(&f, G64_FP_STEADY, 1, 1, 10, &g, eye, look, up);
        yaw = atan2f(look[0] - eye[0], look[2] - eye[2]);
        snprintf(text, sizeof text, "vr: the view looks along the heading plus the head's yaw (%.3f)", shown(yaw));
        check(near(yaw, 0.5f, 1e-3f), text);
        snprintf(text, sizeof text, "vr: the view has the head's pitch (%.3f)", shown((look[1] - eye[1]) / 100.0f));
        check(near((look[1] - eye[1]) / 100.0f, sinf(0.3f), 1e-3f), text);
        snprintf(text, sizeof text, "vr: the up direction is square to the view (%.3f)",
                 shown(fabsf(up[0] * (look[0] - eye[0]) + up[1] * (look[1] - eye[1]) + up[2] * (look[2] - eye[2]))));
        check(near(up[0] * (look[0] - eye[0]) + up[1] * (look[1] - eye[1]) + up[2] * (look[2] - eye[2]), 0.0f, 1e-3f),
              text);
        g64_fp_input(&f, &buttons, &x, &y);
        /* The game moves the glove to camera.rot.y less the stick's angle. */
        yaw = g64_fp_wrap(f.gameYaw - atan2f((float)x, (float)y));
        snprintf(text, sizeof text, "vr: stick up walks the way the head looks (%.3f)", shown(yaw));
        check(near(yaw, 0.5f, 0.03f), text);
        buttons = 0, x = 0, y = 0;
        g64_fp_input(&f, &buttons, &x, &y);
        check(x == 0 && y == 0, "vr: the stick at rest stays at rest");
    }

    /* VR's stick walks the way it points, from where the head looks; it never turns the heading. */
    {
        g64_firstperson f;
        g64_fp_glove g;
        float eye[3], look[3], up[3], yaw, heading;
        uint16_t buttons = 0;
        int8_t x = 80, y = 0;
        memset(&g, 0, sizeof g);
        g.game[2] = -100.0f;
        g64_fp_reset(&f);
        f.vr = 1;
        f.headYaw = 0.5f;
        g64_fp_view(&f, G64_FP_STEADY, 1, 1, 10, &g, eye, look, up);
        heading = f.heading;
        g64_fp_input(&f, &buttons, &x, &y);
        yaw = g64_fp_wrap(f.gameYaw - atan2f((float)x, (float)y));
        snprintf(text, sizeof text, "vr: stick right walks to the right of the head (%.3f)", shown(yaw));
        check(near(yaw, 0.5f - PI_F / 2.0f, 0.03f), text);
        check(f.heading == heading, "vr: stick right doesn't turn the heading");
        buttons = 0, x = 0, y = -80;
        g64_fp_input(&f, &buttons, &x, &y);
        yaw = g64_fp_wrap(f.gameYaw - atan2f((float)x, (float)y));
        snprintf(text, sizeof text, "vr: stick back walks back toward the player (%.3f)", shown(yaw));
        check(near(fabsf(g64_fp_wrap(yaw - 0.5f)), PI_F, 0.03f) && f.heading == heading, text);
        buttons = 0x0002, x = 0, y = 0;
        g64_fp_input(&f, &buttons, &x, &y);
        check(buttons == 0x0002 && f.heading == heading && x == 0 && y == 0,
              "vr: C-left reaches the game and doesn't turn the heading");
        buttons = 0x0001;
        g64_fp_input(&f, &buttons, &x, &y);
        check(buttons == 0x0001 && f.heading == heading, "vr: C-right reaches the game and doesn't turn the heading");
        buttons = 0x0800, x = 0, y = 0;
        g64_fp_input(&f, &buttons, &x, &y);
        yaw = g64_fp_wrap(f.gameYaw - atan2f((float)x, (float)y));
        snprintf(text, sizeof text, "vr: d-pad up walks the way the head looks, as a full stick (%.3f)", shown(yaw));
        check(buttons == 0 && near(yaw, 0.5f, 0.03f) && x * x + y * y > 75 * 75, text);
        g64_fp_turn(&f, -G64_VR_SNAP);
        g64_fp_view(&f, G64_FP_STEADY, 1, 1, 11, &g, eye, look, up);
        yaw = atan2f(look[0] - eye[0], look[2] - eye[2]);
        snprintf(text, sizeof text, "vr: a snap to the right turns the view 30 degrees right (%.3f)", shown(yaw));
        check(near(yaw, 0.5f - G64_VR_SNAP, 1e-3f), text);
    }

    /* VR's eye height: a low-pass by time, the same at 20 and at 60 game frames a second; a big jump at once. */
    {
        float at[2];
        int k;
        for (k = 0; k < 2; k++) {
            g64_firstperson f;
            g64_fp_glove g;
            float eye[3], look[3], up[3];
            int frames = k == 0 ? 20 : 60, i;
            memset(&g, 0, sizeof g);
            g.game[2] = -100.0f;
            g64_fp_reset(&f);
            f.vr = 1;
            f.stepSeconds = 1.0f / (float)frames;
            g64_fp_view(&f, G64_FP_STEADY, 1, 1, 0, &g, eye, look, up);
            g.standY = 19.0f;
            /* A quarter of a second after a step of 19 up. */
            for (i = 1; i <= frames / 4; i++)
                g64_fp_view(&f, G64_FP_STEADY, 1, 1, (uint32_t)i, &g, eye, look, up);
            at[k] = eye[1];
        }
        snprintf(text, sizeof text, "vr: the eye's height after a quarter second: %.2f at 20 Hz, %.2f at 60 Hz",
                 shown(at[0]), shown(at[1]));
        check(near(at[0], at[1], 0.05f) && at[0] > 10.0f + 19.0f * 0.8f && at[0] < 29.0f, text);
        {
            g64_firstperson f;
            g64_fp_glove g;
            float eye[3], look[3], up[3];
            memset(&g, 0, sizeof g);
            g.game[2] = -100.0f;
            g64_fp_reset(&f);
            f.vr = 1;
            g64_fp_view(&f, G64_FP_STEADY, 1, 1, 0, &g, eye, look, up);
            g.standY = 500.0f;
            g64_fp_view(&f, G64_FP_STEADY, 1, 1, 1, &g, eye, look, up);
            check(near(eye[1], 510.0f, 1e-3f), "vr: a jump of the glove of more than 80 units moves the eye at once");
        }
    }

    /* The sky's cylinder. */
    {
        float d[3];
        g64_vr_sky_direction(160.0f, 120.0f, 100.0f, 45.0f, 0.0f, d);
        snprintf(text, sizeof text, "sky: the screen's middle is ahead (%.3f %.3f %.3f)", shown(d[0]), shown(d[1]),
                 shown(d[2]));
        check(near(d[0], 0.0f, 1e-4f) && near(d[1], 0.0f, 1e-4f) && near(d[2], -1.0f, 1e-4f), text);
        g64_vr_sky_direction(160.0f + 100.0f * PI_F / 2.0f, 120.0f, 100.0f, 45.0f, 0.0f, d);
        snprintf(text, sizeof text, "sky: a quarter turn of scroll to the right is to the right (%.3f %.3f %.3f)",
                 shown(d[0]), shown(d[1]), shown(d[2]));
        check(near(d[0], 1.0f, 1e-4f) && near(d[2], 0.0f, 1e-4f), text);
        g64_vr_sky_direction(160.0f + 100.0f * PI_F, 120.0f, 100.0f, 45.0f, 0.0f, d);
        check(near(d[2], 1.0f, 1e-4f), "sky: half a turn of scroll is behind");
        g64_vr_sky_direction(160.0f, 0.0f, 100.0f, 45.0f, 0.2f, d);
        snprintf(text, sizeof text, "sky: the screen's top is up by half the game's view, plus the pitch (%.3f)",
                 shown(asinf(d[1])));
        check(near(asinf(d[1]), 22.5f * PI_F / 180.0f + 0.2f, 1e-3f), text);
    }
    {
        g64_vr_eye center = eyes[0];
        g64_vr_eye_draw d;
        g64_vr_pose head = still_head();
        float v[4] = {0.0f, 0.0f, -1.0f, 0.0f}, c[4];
        center.pose.position[0] = 0.0f;
        /* Built looking up 0.3: the level's ahead is below the eye's middle by that much. */
        g64_vr_eye_draw_make(g64_vr_quat_yaw_pitch(0.0f, 0.3f), &head, &center, 45.0f, &d);
        apply(d.skyYaw, v, c);
        snprintf(text, sizeof text, "sky: the level's ahead, built looking up 0.3, with the head level (%.3f %.3f)",
                 shown(c[0] / c[3]), shown(c[1] / c[3]));
        check(near(d.skyPitch, 0.3f, 1e-4f) && near(c[0] / c[3], 0.0f, 1e-4f) && near(c[1] / c[3], 0.0f, 1e-3f), text);
        /* The head turned left by 0.4 after the build: the level's ahead is to the right in the eye. */
        head.orientation = g64_vr_quat_yaw_pitch(0.4f, 0.0f);
        g64_vr_eye_draw_make(g64_vr_quat_yaw_pitch(0.0f, 0.3f), &head, &center, 45.0f, &d);
        apply(d.skyYaw, v, c);
        snprintf(text, sizeof text, "sky: a head turned left sees the level's ahead to the right (%.3f)",
                 shown(c[0] / c[3]));
        check(near(c[0] / c[3], tanf(0.4f) / tanf(50.0f * PI_F / 180.0f), 1e-3f), text);
    }

    /* The world's scale. */
    {
        g64_vr_pose head = still_head();
        float m[16], v[4] = {0.0f, 0.0f, -50.0f, 1.0f}, c[4];
        check(near(g64_vr_scale_units(G64_VR_SCALE_HUMAN), G64_VR_UNITS_PER_METER, 1e-4f) &&
                  near(23.0f / g64_vr_scale_units(G64_VR_SCALE_HUMAN), 1.64f, 0.01f) &&
                  near(23.0f / g64_vr_scale_units(G64_VR_SCALE_SMALL), 0.6f, 0.01f) &&
                  near(23.0f / g64_vr_scale_units(G64_VR_SCALE_TALL), 2.3f, 0.01f),
              "scale: the eye feels 1.64 m high at HUMAN, 0.6 m at SMALL, 2.3 m at TALL");
        g64_vr_set_units_per_meter(20.0f);
        g64_vr_eye_view(g64_vr_quat_identity(), &head, &eyes[1], m);
        apply(m, v, c);
        snprintf(text, sizeof text, "scale: at 20 units a meter the right eye is 0.64 units right (%.3f)", shown(c[0]));
        check(near(c[0], -0.032f * 20.0f, 1e-4f), text);
        g64_vr_set_units_per_meter(G64_VR_UNITS_PER_METER);
    }

    /* The controllers' mapping. */
    {
        g64_vr_pad p;
        g64_vr_controls c;
        g64_vr_pad_out o;
        const float dt = 0.05f;
        uint16_t b;
        int8_t x, y;
        int i, starts, recenters;
        g64_vr_pad_reset(&p);
        memset(&c, 0, sizeof c);
        c.active = 1;
        c.a = c.b = c.x = c.y = 1;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == (G64_VR_N64_A | G64_VR_N64_B | G64_VR_N64_CLEFT | G64_VR_N64_CRIGHT) && o.x == 0 &&
                  o.y == 0 && o.turn == 0.0f,
              "pad: A, B, X and Y are A, B, C-left and C-right");
        memset(&c, 0, sizeof c);
        c.active = 1;
        c.rt = 0.6f;
        c.lt = 0.6f;
        c.rg = 0.6f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == (G64_VR_N64_Z | G64_VR_N64_L | G64_VR_N64_R), "pad: the right trigger, the left trigger and "
                                                                       "the right grip are Z, L and R");
        c.rt = c.lt = c.rg = 0.45f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == (G64_VR_N64_Z | G64_VR_N64_L | G64_VR_N64_R), "pad: half let go, they stay pressed");
        c.rt = c.lt = c.rg = 0.3f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0, "pad: let go below the release, they come up");
        c.rt = 0.45f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0, "pad: a trigger below the press doesn't press");

        memset(&c, 0, sizeof c);
        c.active = 1;
        c.ly = 1.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.x == 0 && o.y == 80, "pad: the left stick up is the stick up, full");
        c.lx = 1.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        snprintf(text, sizeof text, "pad: the left stick's corner stays in the circle (%d %d)", o.x, o.y);
        check(o.x == 57 && o.y == 57, text);
        c.lx = 0.1f;
        c.ly = -0.1f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.x == 0 && o.y == 0, "pad: the left stick in its dead zone rests");
        c.lg = 0.8f;
        c.lx = -0.7f;
        c.ly = 0.7f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == (G64_VR_N64_DUP | G64_VR_N64_DLEFT) && o.x == 0 && o.y == 0,
              "pad: with the left grip, the left stick is the d-pad (up and left)");
        c.lx = 0.0f;
        c.ly = -0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == G64_VR_N64_DDOWN, "pad: with the left grip, the left stick down is d-pad down");

        memset(&c, 0, sizeof c);
        c.active = 1;
        c.ry = 0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == G64_VR_N64_CUP && o.turn == 0.0f, "pad: the right stick up is C-up, with no turn");
        c.ry = -0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == G64_VR_N64_CDOWN, "pad: the right stick down is C-down");
        c.ry = 0.0f;
        c.rx = 0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0 && near(o.turn, -G64_VR_SNAP, 1e-6f), "pad: the right stick right snaps 30 degrees right");
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.turn == 0.0f, "pad: held there, it doesn't snap again");
        c.rx = 0.5f;
        g64_vr_pad_map(&p, &c, dt, &o);
        c.rx = 0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.turn == 0.0f, "pad: half back and out again, it doesn't snap");
        c.rx = 0.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        c.rx = -0.9f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(near(o.turn, G64_VR_SNAP, 1e-6f), "pad: after rest, left snaps 30 degrees left");
        c.rx = 0.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        c.rx = 0.65f;
        c.ry = 0.8f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == G64_VR_N64_CUP && o.turn == 0.0f, "pad: up and a little right is C-up alone, no snap");
        c.rx = 0.8f;
        c.ry = 0.65f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == G64_VR_N64_CUP && o.turn == 0.0f, "pad: C-up held while the stick swings right: no snap");
        c.rx = c.ry = 0.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        c.rx = 0.8f;
        c.ry = 0.65f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0 && near(o.turn, -G64_VR_SNAP, 1e-6f), "pad: right and a little up snaps, no C-up");

        p.turnMode = G64_VR_TURN_SMOOTH;
        memset(&c, 0, sizeof c);
        c.active = 1;
        c.rx = 1.0f;
        g64_vr_pad_map(&p, &c, 0.1f, &o);
        snprintf(text, sizeof text, "pad: smooth, the right stick right turns 120 degrees a second (%.4f)",
                 shown(o.turn));
        check(near(o.turn, -G64_VR_SMOOTH_RATE * 0.1f, 1e-5f), text);
        g64_vr_pad_map(&p, &c, 0.1f, &o);
        check(near(o.turn, -G64_VR_SMOOTH_RATE * 0.1f, 1e-5f), "pad: smooth, held, it goes on turning");
        p.turnMode = G64_VR_TURN_SNAP;

        /* The menu button: a short press is Start as it comes up; held a second, a recenter and no Start. */
        g64_vr_pad_reset(&p);
        memset(&c, 0, sizeof c);
        c.active = 1;
        starts = recenters = 0;
        for (i = 0; i < 8; i++) {
            c.menu = i < 4;
            g64_vr_pad_map(&p, &c, dt, &o);
            if (i < 4 && (o.buttons & G64_VR_N64_START))
                starts += 100;
            starts += (o.buttons & G64_VR_N64_START) != 0;
            recenters += o.recenter;
        }
        check(starts == 1 && recenters == 0, "pad: a short press of the menu button is Start once, when it comes up");
        starts = recenters = 0;
        for (i = 0; i < 40; i++) {
            c.menu = i < 30;
            g64_vr_pad_map(&p, &c, dt, &o);
            starts += (o.buttons & G64_VR_N64_START) != 0;
            recenters += o.recenter;
            if (o.recenter && (i < 19 || i > 21))
                recenters += 100;
        }
        check(starts == 0 && recenters == 1, "pad: the menu button held a second recenters once, with no Start");

        /* No input: everything comes up, and a held menu button sends nothing. */
        c.menu = 1;
        c.rt = 1.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        c.active = 0;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0 && o.x == 0 && o.y == 0, "pad: without input, all rest");
        c.active = 1;
        c.menu = 0;
        c.rt = 0.0f;
        g64_vr_pad_map(&p, &c, dt, &o);
        check(o.buttons == 0, "pad: the menu button held as the input went away sends no Start");

        /* The merge with the window's pad. */
        memset(&o, 0, sizeof o);
        o.buttons = G64_VR_N64_A;
        b = G64_VR_N64_B;
        x = 20;
        y = 30;
        g64_vr_pad_merge(&o, &b, &x, &y);
        check(b == (G64_VR_N64_A | G64_VR_N64_B) && x == 20 && y == 30,
              "merge: the buttons add up; the window's stick stays while the VR stick rests");
        o.x = -40;
        g64_vr_pad_merge(&o, &b, &x, &y);
        check(x == -40 && y == 0, "merge: the VR stick off its rest is taken");
    }

    /* The fold of window frames and the test's controls. */
    {
        g64_vr_controls a, b, c;
        memset(&a, 0, sizeof a);
        memset(&b, 0, sizeof b);
        b.active = 1;
        b.a = 1;
        b.rt = 0.9f;
        b.lx = 0.5f;
        g64_vr_controls_fold(&a, &b);
        b.a = 0;
        b.rt = 0.1f;
        b.lx = -0.2f;
        g64_vr_controls_fold(&a, &b);
        check(a.active && a.a && near(a.rt, 0.9f, 1e-6f) && near(a.lx, -0.2f, 1e-6f),
              "fold: a press and a trigger between two game frames stay; the stick is the latest");
        check(g64_vr_test_controls("10-20:AM:0:1:0:0:0:1:0:0;30-31:-:0.5:0:-1:0:0:0:1:0", 15, &c) && c.active && c.a &&
                  c.menu && !c.b && near(c.ly, 1.0f, 1e-6f) && near(c.rt, 1.0f, 1e-6f),
              "test controls: frame 15 has A, the menu button, the stick up and the right trigger");
        check(g64_vr_test_controls("10-20:AM:0:1:0:0:0:1:0:0;30-31:-:0.5:0:-1:0:0:0:1:0", 31, &c) && !c.a &&
                  near(c.lx, 0.5f, 1e-6f) && near(c.rx, -1.0f, 1e-6f) && near(c.lg, 1.0f, 1e-6f),
              "test controls: frame 31 has the sticks and the left grip, no buttons");
        check(g64_vr_test_controls("10-20:AM:0:1:0:0:0:1:0:0", 25, &c) && c.active && !c.a && c.ly == 0.0f,
              "test controls: outside every part, all rest");
        check(!g64_vr_test_controls("nonsense", 1, &c), "test controls: text that isn't controls is refused");
    }

    printf("%s the VR view\n", failures ? "FAIL" : "ok  ");
    return failures ? 1 : 0;
}
