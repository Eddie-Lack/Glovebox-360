/* Tests of the first-person view (src/client/firstperson.c), without the game: the Steady view's yaw through a walk,
 * a cartwheel, L-mashing on the ball, a knock back and a walk back; the stick's heading; the view's eye.
 *
 * The glove's steps below follow what the game does, as a probe of the real game showed it (Atlantis 1):
 *   - A walk: 5.1 a frame along the glove's facing.
 *   - A cartwheel (Z while walking): the glove stops dead for 4 frames, creeping under 0.7 a frame in any direction,
 *     then flies 7.5 a frame along its facing, slows to under 1 and stands. Its facing (hand.rot.y) stays; only the
 *     drawn pose turns head over heels, which the Steady yaw never reads.
 *   - L-mashing on the ball (L pressed every third frame while the stick is held): the glove goes between the ball
 *     walk and rolling the ball. Its speed goes up and down between 0.1 and 5, and now and then it goes back for 2 or
 *     3 frames.
 *
 * Usage: firstperson_test. Exits with 1 if a test fails. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/firstperson.h"

#define PI_F 3.14159265f

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

static float off(float a, float b) { return fabsf(g64_fp_wrap(a - b)); }

/* One frame of travel: speed along yaw. */
static float travel(g64_fp_steady *s, float speed, float yaw, float heading) {
    return g64_fp_steady_step(s, speed * sinf(yaw), speed * cosf(yaw), heading);
}

/* Most the yaw strays from want over frames of a cartwheel along yaw, with the heading fixed. */
static float cartwheel(g64_fp_steady *s, float yaw, float heading) {
    static const float creep[4][2] = {{0.62f, -0.24f}, {0.04f, -0.25f}, {0.30f, 2.9f}, {0.13f, -2.5f}};
    static const float fly[] = {3.5f, 5.6f, 6.9f, 7.6f, 7.4f, 7.1f, 7.3f, 7.3f, 7.2f, 7.0f, 6.7f, 6.5f, 6.2f,
                                6.5f, 4.8f, 3.9f, 3.4f, 3.1f, 1.5f, 0.7f, 0.3f, 0.2f, 0.0f, 0.0f};
    float most = 0.0f, want = s->yaw, d;
    size_t i;
    for (i = 0; i < 4; i++) {
        d = off(g64_fp_steady_step(s, creep[i][0] * sinf(creep[i][1]), creep[i][0] * cosf(creep[i][1]), heading), want);
        most = d > most ? d : most;
    }
    for (i = 0; i < sizeof fly / sizeof fly[0]; i++) {
        d = off(travel(s, fly[i], yaw, heading), want);
        most = d > most ? d : most;
    }
    return most;
}

int main(void) {
    g64_fp_steady s;
    g64_firstperson f;
    g64_fp_glove g;
    float most, eye[3], look[3], up[3], heading;
    char text[200];
    uint16_t buttons;
    int8_t x, y;
    int i, k;

    /* ---- The view's direction as an input carries it */
    {
        static const float at[3] = {10.0f, 20.0f, 30.0f};
        float to[3];
        uint16_t yaw, pitch;
        to[0] = at[0], to[1] = at[1], to[2] = at[2] + 50.0f;
        g64_fp_look_code(at, to, &yaw, &pitch);
        check(yaw == 0 && pitch == 32768, "look: along z, level: yaw 0 and the middle pitch");
        to[0] = at[0] + 50.0f, to[2] = at[2];
        g64_fp_look_code(at, to, &yaw, &pitch);
        check(yaw == 16384 && pitch == 32768, "look: along x: a quarter turn");
        to[0] = at[0] - 50.0f, to[1] = at[1] + 50.0f;
        g64_fp_look_code(at, to, &yaw, &pitch);
        check(yaw == 49152 && pitch == 32768 + 16384, "look: along -x and half way up");
        to[0] = at[0], to[1] = at[1] - 50.0f;
        g64_fp_look_code(at, to, &yaw, &pitch);
        check(yaw == 0 && pitch == 1, "look: straight down: yaw 0 and the lowest pitch, never 0");
        to[1] = at[1];
        g64_fp_look_code(at, to, &yaw, &pitch);
        check(pitch == 32768, "look: no direction at all still gives a pitch that isn't 0");
        /* The way back, for a bot's view: the point looked at gives the same direction again. */
        {
            static const uint16_t dirs[4][2] = {{0, 32768}, {16384, 40000}, {49152, 20000}, {33000, 32000}};
            int d;
            for (d = 0; d < 4; d++) {
                g64_fp_look_at(at, dirs[d][0], dirs[d][1], to);
                g64_fp_look_code(at, to, &yaw, &pitch);
                check(abs((int)(int16_t)(yaw - dirs[d][0])) <= 2 && abs((int)pitch - (int)dirs[d][1]) <= 2,
                      "look: the point of a direction gives it back");
            }
            g64_fp_look_at(at, 0, 1, to);
            check(to[1] < at[1] - 99.0f && to[2] > at[2], "look: straight down stops a little before");
        }
    }


    /* ---- The Steady yaw */

    /* It starts at the heading. */
    memset(&s, 0, sizeof s);
    check(off(g64_fp_steady_step(&s, 0.0f, 0.0f, 1.0f), 1.0f) < 0.001f, "steady: the yaw starts at the heading");

    /* A walk turns it to the way the glove goes, smoothly. */
    for (i = 0, most = 0.0f; i < 40; i++) {
        float before = s.yaw, step;
        travel(&s, 5.1f, 1.64f, 1.64f);
        step = off(s.yaw, before);
        most = step > most ? step : most;
    }
    snprintf(text, sizeof text, "steady: a walk along 1.64 turns the view there (%.3f), at most %.3f a frame", s.yaw,
             most);
    check(off(s.yaw, 1.64f) < 0.02f && most <= G64_FP_MAX_TURN + 0.001f, text);

    /* A cartwheel along the walk doesn't turn it. */
    most = cartwheel(&s, 1.64f, 1.64f);
    snprintf(text, sizeof text, "steady: a cartwheel doesn't turn the view: at most %.3f from where it looked", most);
    check(most < 0.05f, text);

    /* A cartwheel started from an arc: the glove ran in a curve, then cartwheeled along its facing at that moment. */
    memset(&s, 0, sizeof s);
    heading = 0.0f;
    for (i = 0; i < 40; i++) {
        heading += 0.06f;
        travel(&s, 5.1f, heading - 0.1f, heading);
    }
    {
        float yaw0 = s.yaw;
        most = cartwheel(&s, heading - 0.1f, heading);
        snprintf(text, sizeof text,
                 "steady: a cartwheel from an arc turns the view at most %.3f; it ends %.3f from the cartwheel's way",
                 most, off(s.yaw, heading - 0.1f));
        check(most < 0.25f && off(s.yaw, heading - 0.1f) < off(yaw0, heading - 0.1f) + 0.01f, text);
    }

    /* L-mashing on the ball: speeds up and down, slow frames, and short runs back. The heading stays. */
    {
        static const float speed[] = {4.9f, 4.9f, 3.9f, 2.9f, 3.2f, 3.5f, 3.7f, 3.7f, 2.8f, 1.9f, 1.7f, 2.1f,
                                      2.4f, 2.4f, 1.6f, 0.6f, 0.2f, 0.6f, 1.1f, 1.1f, 0.1f, 0.8f, 1.4f, 0.9f,
                                      0.3f, 0.2f, 0.7f, 1.1f, 1.5f, 1.9f, 2.3f, 2.7f, 3.0f, 3.3f, 3.6f, 3.9f};
        static const int back[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                   0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        memset(&s, 0, sizeof s);
        g64_fp_steady_step(&s, 0.0f, 0.0f, 1.88f);
        for (k = 0, most = 0.0f; k < 4; k++)
            for (i = 0; i < (int)(sizeof speed / sizeof speed[0]); i++) {
                float d = off(travel(&s, speed[i], back[i] ? 1.88f - PI_F : 1.88f, 1.88f), 1.88f);
                most = d > most ? d : most;
            }
        snprintf(text, sizeof text, "steady: L-mashing on the ball doesn't turn the view: at most %.3f", most);
        check(most < 0.05f, text);
    }

    /* A knock back (8 frames back at speed) doesn't turn it. */
    memset(&s, 0, sizeof s);
    g64_fp_steady_step(&s, 0.0f, 0.0f, 0.5f);
    for (i = 0; i < 8; i++)
        travel(&s, 6.0f, 0.5f + PI_F, 0.5f);
    check(off(s.yaw, 0.5f) < 0.001f, "steady: a knock back doesn't turn the view");
    /* Travel that goes on going back (a ball walk against the stick, a slide) turns it in the end. */
    for (i = 0; i < 60; i++)
        travel(&s, 5.0f, 0.5f + PI_F, 0.5f);
    check(off(s.yaw, 0.5f + PI_F) < 0.1f, "steady: travel that goes on going back turns the view in the end");

    /* Standing, the view turns as much as the heading turns: a turn on the spot. */
    memset(&s, 0, sizeof s);
    g64_fp_steady_step(&s, 0.0f, 0.0f, 0.0f);
    for (i = 0; i < 10; i++)
        g64_fp_steady_step(&s, 0.0f, 0.0f, 0.12f * (float)(i + 1));
    check(off(s.yaw, 1.2f) < 0.001f, "steady: standing, the view turns with the heading");
    /* A turn round of the heading turns the view round in a few frames. */
    for (i = 0; i < 12; i++)
        g64_fp_steady_step(&s, 0.0f, 0.0f, 1.2f + PI_F);
    check(off(s.yaw, 1.2f + PI_F) < 0.2f, "steady: a turn round turns the view round within 12 frames");
    /* A jump of the glove (a respawn) isn't travel. */
    {
        float yaw0 = s.yaw;
        g64_fp_steady_step(&s, 300.0f, -200.0f, s.heading);
        check(off(s.yaw, yaw0) < 0.001f, "steady: a jump of the glove isn't travel");
    }

    /* ---- The view and the stick */

    memset(&f, 0, sizeof f);
    memset(&g, 0, sizeof g);
    g.pos[0] = 10.0f;
    g.pos[1] = 20.0f;
    g.pos[2] = 30.0f;
    g.standY = 20.0f;
    /* The game's camera looks along +x: the heading starts there. */
    g.game[0] = -300.0f;
    g.game[2] = 0.0f;
    check(!g64_fp_view(&f, G64_FP_OFF, 1, 1, 100, &g, eye, look, up), "off: the game's camera stays");
    check(!g64_fp_view(&f, G64_FP_STEADY, 0, 1, 100, &g, eye, look, up),
          "where the game holds its camera (a scene, the look-around mode), the game's camera stays");
    buttons = 0x0003, x = 10, y = 80;
    g64_fp_input(&f, &buttons, &x, &y);
    check(buttons == 0x0003 && x == 10 && y == 80, "then the input is as it came");

    check(g64_fp_view(&f, G64_FP_STEADY, 1, 1, 101, &g, eye, look, up), "steady: the view is first person");
    snprintf(text, sizeof text, "steady: the eye is at the glove, %.1f over where it stands; it looks along the facing",
             eye[1] - g.standY);
    check(eye[0] == 10.0f && eye[2] == 30.0f && fabsf(eye[1] - g.standY - G64_FP_STEADY_HEIGHT) < 0.01f &&
              look[0] - eye[0] > 90.0f && up[1] == 1.0f,
          text);

    /* Up walks toward the heading (+x here), which is where the game's camera looks: the game's stick is up. */
    buttons = 0, x = 0, y = 80;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 0 && y == 80, "the stick up walks toward the heading");
    /* The d-pad's up does the same, and leaves the buttons. */
    buttons = 0x0800, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(buttons == 0 && x == 0 && y == 79, "the d-pad's up walks toward the heading");
    /* Left and right strafe: the glove walks to the side, and the heading stays. Right is a quarter turn less than
       the heading. The game's camera looks along the heading here, so the game's stick is the same. */
    heading = f.heading;
    buttons = 0, x = -80, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(f.heading == heading && x == -80 && y == 0, "the stick to the left walks to the left; the heading stays");
    buttons = 0, x = 80, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(f.heading == heading && x == 80 && y == 0, "the stick to the right walks to the right");
    /* Back walks back, and the heading stays. A diagonal walks the diagonal. */
    buttons = 0, x = 0, y = -80;
    g64_fp_input(&f, &buttons, &x, &y);
    check(f.heading == heading && x == 0 && y == -80, "back walks back; the view doesn't turn round");
    buttons = 0, x = 40, y = 40;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 40 && y == 40, "a diagonal walks the diagonal");
    /* With the heading a quarter turn to the left of the game's camera, right walks toward the game's up, and up
       toward the game's left. */
    f.heading = g64_fp_wrap(heading + PI_F / 2.0f);
    buttons = 0, x = 80, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    snprintf(text, sizeof text, "the heading turned left: right walks toward the game's up (%d %d)", x, y);
    check(x == 0 && y == 80, text);
    buttons = 0, x = 0, y = 80;
    g64_fp_input(&f, &buttons, &x, &y);
    snprintf(text, sizeof text, "the heading turned left: up walks toward the game's left (%d %d)", x, y);
    check(x == -80 && y == 0, text);
    f.heading = heading;
    /* C-right and C-left turn it, and the game doesn't get them. A held turn speeds up to G64_FP_C_TURN_MAX. */
    heading = f.heading;
    buttons = 0x0001, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(buttons == 0 && fabsf(g64_fp_wrap(heading - f.heading) - G64_FP_C_TURN) < 0.001f,
          "C-right turns the heading right, and the game doesn't get it");
    for (k = 0; k < 30; k++) {
        heading = f.heading;
        buttons = 0x0001, x = 0, y = 0;
        g64_fp_input(&f, &buttons, &x, &y);
    }
    snprintf(text, sizeof text, "a held C-right speeds up to %.3f a frame", g64_fp_wrap(heading - f.heading));
    check(fabsf(g64_fp_wrap(heading - f.heading) - G64_FP_C_TURN_MAX) < 0.001f, text);
    heading = f.heading;
    buttons = 0, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    buttons = 0x0002, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(fabsf(g64_fp_wrap(f.heading - heading) - G64_FP_C_TURN) < 0.001f, "let go, a turn starts slow again");
    f.heading = -PI_F / 2.0f;
    /* A ball walk that goes against the stick: Steady turns the stick round. */
    buttons = 0, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    g.reversed = 1;
    g64_fp_view(&f, G64_FP_STEADY, 1, 1, 102, &g, eye, look, up);
    buttons = 0, x = 0, y = 80;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 0 && y == 80, "steady: on a ball walk against the stick, the stick is turned round");

    /* Steady: the view looks along the heading while the glove walks, also while the heading turns. A turn round of
       the heading turns the view at G64_FP_CHASE_TURN a frame, then the view is on the heading again. */
    {
        g64_firstperson s2;
        g64_fp_glove w = g;
        float yaw;
        int k, frames = 0;
        memset(&s2, 0, sizeof s2);
        w.reversed = 0;
        g64_fp_view(&s2, G64_FP_STEADY, 1, 3, 300, &w, eye, look, up);
        for (k = 1; k <= 10; k++) {
            g64_fp_turn(&s2, 0.1f);
            w.pos[0] += 5.0f; /* travel along +x, away from the heading */
            g64_fp_view(&s2, G64_FP_STEADY, 1, 3, (uint32_t)(300 + k), &w, eye, look, up);
        }
        yaw = atan2f(look[0] - eye[0], look[2] - eye[2]);
        snprintf(text, sizeof text, "steady: walking, the view looks along the heading (%.3f, heading %.3f)", yaw,
                 s2.heading);
        check(off(yaw, s2.heading) < 0.001f, text);
        g64_fp_turn(&s2, PI_F);
        for (k = 11; k <= 30; k++) {
            g64_fp_view(&s2, G64_FP_STEADY, 1, 3, (uint32_t)(300 + k), &w, eye, look, up);
            yaw = atan2f(look[0] - eye[0], look[2] - eye[2]);
            frames++;
            if (off(yaw, s2.heading) < 0.001f)
                break;
        }
        snprintf(text, sizeof text, "steady: a turn round turns the view over %d frames", frames);
        check(frames >= 10 && frames <= 12, text);
    }

    /* Always: the eye is on the glove's pose. Here the pose is the glove upside down, facing -z, at the glove. */
    memset(&f, 0, sizeof f);
    g.reversed = 1;
    memset(g.pose, 0, sizeof g.pose);
    g.pose[0][0] = 1.0f;
    g.pose[1][1] = -1.0f;
    g.pose[2][2] = -1.0f;
    g.pose[3][0] = g.pos[0];
    g.pose[3][1] = g.pos[1];
    g.pose[3][2] = g.pos[2];
    g.pose[3][3] = 1.0f;
    /* The game's camera looks along +z here: the heading starts there. The glove faces it, so the view's yaw needs no
       turn. A flip about the glove's side axis keeps its facing. */
    g.game[0] = 0.0f;
    g.game[2] = -300.0f;
    g.facing = 0.0f;
    check(g64_fp_view(&f, G64_FP_ALWAYS, 1, 2, 200, &g, eye, look, up), "always: the view is first person");
    snprintf(text, sizeof text, "always: the eye turns with the pose (%.1f %.1f %.1f), looks along it, upside down",
             eye[0], eye[1], eye[2]);
    check(fabsf(eye[1] - (g.pos[1] - G64_FP_EYE_Y)) < 0.01f && fabsf(eye[2] - (g.pos[2] - G64_FP_EYE_Z)) < 0.01f &&
              look[2] - eye[2] < -90.0f && up[1] < -0.99f,
          text);
    /* The view looks along the heading, not the glove's facing: the pose turns about the up axis by the angle between
       them. A turn of the heading by 1 radian turns the look from -z by 1 radian, and the eye about the glove. */
    g64_fp_turn(&f, 1.0f);
    g64_fp_view(&f, G64_FP_ALWAYS, 1, 2, 201, &g, eye, look, up);
    snprintf(text, sizeof text, "always: the view turns with the heading (eye %.1f %.1f, look %.1f %.1f)", eye[0],
             eye[2], look[0] - eye[0], look[2] - eye[2]);
    check(fabsf(eye[0] - (g.pos[0] - G64_FP_EYE_Z * sinf(1.0f))) < 0.01f &&
              fabsf(eye[2] - (g.pos[2] - G64_FP_EYE_Z * cosf(1.0f))) < 0.01f &&
              fabsf(look[0] - eye[0] + 100.0f * sinf(1.0f)) < 0.01f &&
              fabsf(look[2] - eye[2] + 100.0f * cosf(1.0f)) < 0.01f && up[1] < -0.99f,
          text);
    g64_fp_turn(&f, -1.0f);
    g64_fp_view(&f, G64_FP_ALWAYS, 1, 2, 202, &g, eye, look, up);
    /* Always: the ball walk's stick stays as the game has it, and a stick to the side strafes. */
    buttons = 0, x = 0, y = 80;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 0 && y == 80, "always: on a ball walk the stick stays as it is");
    buttons = 0, x = 80, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    snprintf(text, sizeof text, "always: a stick to the side walks the glove to the side at a full stick (%d %d)", x,
             y);
    check(x * x + y * y >= 6300 && x * x + y * y <= 6500, text);
    /* Always, off the ball, the stick at rest: a glove that faces the heading gets no stick. After C-left the glove
       faces away from the heading, and gets the small stick toward it. On the ball it doesn't. */
    g.reversed = 0;
    g.onBall = 0;
    g.facing = f.heading;
    g64_fp_view(&f, G64_FP_ALWAYS, 1, 2, 201, &g, eye, look, up);
    buttons = 0, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 0 && y == 0, "always: a glove that faces the heading gets no stick at rest");
    for (k = 0; k < 3; k++) {
        buttons = 0x0002, x = 0, y = 0;
        g64_fp_input(&f, &buttons, &x, &y);
    }
    snprintf(text, sizeof text, "always: after C-left the glove gets a small stick toward the heading (%d %d)", x, y);
    check(buttons == 0 && x * x + y * y >= 36 && x * x + y * y <= 64, text);
    g.onBall = 1;
    g64_fp_view(&f, G64_FP_ALWAYS, 1, 2, 202, &g, eye, look, up);
    buttons = 0, x = 0, y = 0;
    g64_fp_input(&f, &buttons, &x, &y);
    check(x == 0 && y == 0, "always: on the ball the stick at rest stays at rest");

    printf("%s the first-person view\n", failures ? "FAIL" : "ok  ");
    return failures ? 1 : 0;
}
