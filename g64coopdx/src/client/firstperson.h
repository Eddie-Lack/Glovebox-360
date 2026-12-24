/* The first-person view: each player sees the level from their own glove's eyes. A pack turns it on with
 * game.first_person (weemitt's g64mods.c), or the custom option FIRST PERSON. The mode is game state, the same on
 * every machine. The view itself is this machine's alone, as the free camera's is (freecam.h): the client draws it
 * from a copy of the game's state, and the game's own camera keeps running underneath, unchanged.
 *
 * Two kinds:
 *   - Always: the view is the glove's own. It tips and rolls with the glove's drawn pose: a cartwheel turns the view
 *     head over heels. Its yaw is the heading's: the pose is turned about the up axis from the glove's facing.
 *   - Steady: the view stands at the glove's eyes and looks along the heading. It stays level. Cartwheels, L-mashing
 *     and the glove's other spins don't turn it.
 * In both, up walks where the view looks.
 *
 * The stick. The game moves the glove by the stick's angle from its own camera (hand.c, ProcessInput). In first
 * person the stick works from a heading of this machine's own instead, which only the player turns. The controls are
 * those of a first-person shooter:
 *   - The stick walks the way it points, from where the view looks: up ahead, down back, left and right to the
 *     sides (a strafe). The view doesn't turn.
 *   - The d-pad acts as a full stick, as the game reads it.
 *   - C-left and C-right turn the heading. A held turn starts slow and speeds up. The game doesn't get them. A
 *     controller's right stick gives them (settings.c).
 *   - The mouse turns the heading.
 *   - Always only: a glove off the ball at rest that faces away from the heading gets a small stick toward it. It
 *     turns to the heading with a small step.
 *   - Steady only: on a ball walk that goes against the stick (not on Easy), the stick is turned round, and the ball
 *     goes the way the stick points. The Always view looks where the glove's eyes look: there the ball goes back, as
 *     in the game.
 * The heading never follows the view. A view that follows the glove's facing would otherwise turn "back" round every
 * frame: the glove turns up to 0.6 radians a frame, and the stick's "back" would follow it. The turned stick is a
 * normal input, which the rollback core carries.
 *
 * Plain C. Nothing it computes enters the game's state except through the stick and the buttons. */
#ifndef G64_FIRSTPERSON_H
#define G64_FIRSTPERSON_H

#include <stdint.h>

/* The game's modes (G64_FIRST_PERSON_* in weemitt's g64mods.h). */
#define G64_FP_OFF 0
#define G64_FP_ALWAYS 1
#define G64_FP_STEADY 2

/* The heading's turn of a held C-left or C-right in its first game frame, in radians (about 3 degrees). Each frame it
   stays held adds G64_FP_C_TURN_RAMP, up to G64_FP_C_TURN_MAX (about 10 degrees). */
#define G64_FP_C_TURN 0.06f
#define G64_FP_C_TURN_RAMP 0.02f
#define G64_FP_C_TURN_MAX 0.18f
/* The first-person view's field of view in degrees. The game's own is 45. */
#define G64_FP_FOV 70
/* The stick's dead zone: a smaller value counts as 0. */
#define G64_FP_DEAD 8
/* In the Always mode, a stick held only to the side gives the glove this much stick toward the heading. The glove
   then turns to face it at a walk. The game reads 5 or less as no stick. */
#define G64_FP_TURN_STICK 7
/* In the Always mode, a glove off the ball that faces more than this away from the heading gets G64_FP_TURN_STICK
   toward it, also with the stick at rest. The mouse and C-left and C-right then turn the view. */
#define G64_FP_FACE_SLACK 0.15f

/* The Steady view's yaw (g64_fp_steady_step). */
typedef struct {
    int have;      /* the yaw is set */
    float yaw;     /* in the convention of the game's camera.rot.y: the view looks along (sin yaw, cos yaw) in x, z */
    float heading; /* the stick's heading at the last step */
    int reversed;  /* game frames in a row in which the glove went back against the view */
    int chase;     /* the heading turned round: the yaw turns to it */
} g64_fp_steady;

/* The Steady yaw follows the glove's travel only at this speed or more, in units a game frame. A glove walks at 5. */
#define G64_FP_MOVING 1.2f
/* A step of more than this is a jump of the glove (a respawn, a rollback's correction), not travel. */
#define G64_FP_JUMP 60.0f
/* Travel more than this angle away from the view is backward. */
#define G64_FP_BACK 1.9f
/* Backward travel turns the view only after this many game frames in a row (a ball walk, which goes against the
   stick; a walk back). Shorter runs (a knock back, a bounce in L-mashing) don't. */
#define G64_FP_BACK_FRAMES 14
/* The share of the angle to the travel that the view turns in one frame, and the most it turns. */
#define G64_FP_FOLLOW 0.2f
/* A turn of the heading by more than this in one frame is a turn round. The yaw then turns to the heading at most
   G64_FP_CHASE_TURN a frame. */
#define G64_FP_ABOUT 1.5f
#define G64_FP_CHASE_TURN 0.3f
#define G64_FP_MAX_TURN 0.16f

typedef struct {
    int mode;          /* the game's mode at the last view */
    int active;        /* the last view was first person: the stick is turned */
    int have;          /* the heading is set */
    int key;           /* the game the heading belongs to; another one sets it again */
    float heading;     /* the stick's heading, in the convention of camera.rot.y */
    float gameYaw;     /* the game's camera's camera.rot.y at the last view */
    float pitch;       /* the Steady view's tilt from the mouse, in radians: up is positive */
    int turnHeld;      /* game frames in a row with C-left or C-right held */
    int reversed;      /* the last view's glove walked a ball that goes against the stick */
    float facing;      /* the last view's glove's facing */
    int onBall;        /* the last view's glove was on the ball */
    g64_fp_steady steady;
    int haveLast;      /* last and lastFrame hold the glove's place at the last drawn frame */
    uint32_t lastFrame;
    float last[3];
    int haveEyeY;      /* the Steady view's eye height, smoothed */
    float eyeY;
    /* The view's yaw: the heading, so that up walks where the view looks. A turn round of the heading (more than
       G64_FP_ABOUT at once) turns it at G64_FP_CHASE_TURN a game frame. */
    int haveViewYaw;
    int viewChase;
    float viewYaw;
    /* VR (vrview.h): the Steady view looks along the heading plus the head's yaw, at the head's pitch, and the stick
       walks along the heading plus the head's yaw. The client sets these before each view. */
    int vr;
    float headYaw;     /* radians, in the convention of camera.rot.y: positive turns left */
    float headPitch;   /* radians: up is positive */
    float stepSeconds; /* the length of a game frame in seconds, for VR's eye height (0: 1/20) */
} g64_firstperson;

/* What the client reads from the game for one view (G64FirstPersonGlove and G64FirstPersonPose). */
typedef struct {
    float pos[3];      /* the glove's place */
    float standY;      /* the height the glove stands at: its place, or the top of its ball while it rolls it */
    int reversed;      /* a ball walk that goes against the stick (G64FirstPersonGlove) */
    float facing;      /* the glove's facing (hand.rot.y), in the convention of camera.rot.y */
    int onBall;        /* the glove is on the ball: it rolls it or walks it */
    float pose[4][4];  /* the glove's drawn pose, in the game's row convention; pose[3][3] 0 when there is none */
    float game[3];     /* the game's camera */
    float target[3];   /* the point it looks at */
} g64_fp_glove;

/* The point in the glove's model that the Always view looks from, and the Steady view's height over standY. */
#define G64_FP_EYE_X 0.0f
#define G64_FP_EYE_Y 7.0f
#define G64_FP_EYE_Z 6.0f
#define G64_FP_STEADY_HEIGHT 10.0f
/* The Steady view's tilt without the mouse: a little down, toward the ground in front of the glove. */
#define G64_FP_STEADY_PITCH (-0.12f)
#define G64_FP_PITCH_MAX 0.9f
/* In VR the head's pitch stops this far from straight up or down. */
#define G64_FP_VR_PITCH_MAX 1.4f
/* In VR the eye's height follows the glove's through a low-pass with this time constant, in seconds. A change of more
   than G64_FP_EYE_JUMP in one game frame (a teleport, a respawn, a level's start) is taken at once. */
#define G64_FP_VR_EYE_TAU 0.12f
#define G64_FP_EYE_JUMP 80.0f

float g64_fp_wrap(float a);
void g64_fp_reset(g64_firstperson *f);

void g64_fp_steady_reset(g64_fp_steady *s);
/* One game frame of the Steady yaw. dx and dz are the glove's step in this frame. heading is the stick's heading: the
 * yaw starts there. While the glove stands or creeps, the yaw turns as much as the heading turned since the last step.
 * While the glove moves, the yaw turns toward its travel: a share of the angle, at most G64_FP_MAX_TURN, less at low
 * speed. Travel against the view turns it only after G64_FP_BACK_FRAMES frames in a row. A turn round of the heading
 * (G64_FP_ABOUT) turns the yaw to the heading. It never reads the glove's facing or its pose, so their spins never reach
 * it. Returns the new yaw. A pure function of its state and arguments. */
float g64_fp_steady_step(g64_fp_steady *s, float dx, float dz, float heading);

/* The view of one drawn frame. mode is the game's mode (G64FirstPerson), allowed says whether the game's camera may
 * be replaced (G64ViewCamera), key names the game (its instance) and frame its frame number. Writes the eye, the
 * point it looks at and the view's up direction, and returns 1; returns 0 when the game's camera stays. */
int g64_fp_view(g64_firstperson *f, int mode, int allowed, int key, uint32_t frame, const g64_fp_glove *g,
                float eye[3], float look[3], float up[3]);
/* The direction from eye to look as an input carries it (rb_input's look_yaw and look_pitch; weemitt's g64mods.h):
 * the yaw as 65536 steps a turn, in the convention of camera.rot.y, and the pitch as 32768 plus 32767 steps a quarter
 * turn, up positive. The pitch is never 0, which stands for no direction. */
void g64_fp_look_code(const float eye[3], const float look[3], uint16_t *yaw, uint16_t *pitch);
/* The way back: the point that a view from eye with such a direction looks at, 100 units away. */
void g64_fp_look_at(const float eye[3], uint16_t yaw, uint16_t pitch, float look[3]);
/* One game frame of input, as freecam.h's g64_freecam_input. Does nothing while the last view wasn't first person. */
void g64_fp_input(g64_firstperson *f, uint16_t *buttons, int8_t *x, int8_t *y);
/* Turns the heading by radians (positive turns left): VR's snap and smooth turn (vrinput.h). Does nothing while the last
 * view wasn't first person. */
void g64_fp_turn(g64_firstperson *f, float radians);
/* Mouse motion while the window holds the mouse: dx turns the heading, dy tilts the Steady view. sensitivity as in
 * g64_freecam_motion. */
void g64_fp_motion(g64_firstperson *f, int dx, int dy, int sensitivity, int invertY);

#endif
