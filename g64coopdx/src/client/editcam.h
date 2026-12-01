/* The Forge's edit camera: a camera of this machine only, for a player in edit mode (forge.h). With nothing picked it
 * flies freely. With an object picked it orbits that object. Like the free camera (freecam.h) it changes only the
 * picture of this player's view, on a copy of the game's state that is loaded again after the draw.
 *
 * Angles follow the game's camera: yaw is the direction the camera looks in, about the vertical axis, and a turn to
 * the right lowers it. pitch is the height of the look: 0 level, positive up, within G64_EC_PITCH. Plain C. */
#ifndef G64_EDITCAM_H
#define G64_EDITCAM_H

#define G64_EC_PITCH 1.5f
#define G64_EC_DIST_MIN 50.0f
#define G64_EC_DIST_MAX 3000.0f
#define G64_EC_SPEEDS 5
/* The fly speed at the middle step, in the game's units for each game frame. */
#define G64_EC_FLY 20.0f
/* The turn of a full stick in one game frame, in radians. */
#define G64_EC_TURN 0.11f
/* How far ahead of the eye the fly camera looks. */
#define G64_EC_AHEAD 100.0f

typedef struct {
    int orbit;       /* 1 while it orbits target */
    float eye[3];
    float yaw, pitch;
    float target[3]; /* the picked object's place */
    float dist;      /* from the eye to the target */
    int speed;       /* the speed step, 0 to G64_EC_SPEEDS - 1 */
} g64_editcam;

/* Starts the fly camera at eye, looking at the point look. */
void g64_editcam_start(g64_editcam *c, const float eye[3], const float look[3]);
/* The speed step's factor: 0.25, 0.5, 1, 2 or 4. */
float g64_editcam_speed(const g64_editcam *c);
void g64_editcam_next_speed(g64_editcam *c, int by);
/* Turns the view: by sticks (right and up from -1 to 1, a game frame's worth) or by radians. */
void g64_editcam_turn(g64_editcam *c, float yaw, float pitch);
/* One game frame of flying: right, ahead and up from -1 to 1. Ahead is level, along the yaw. */
void g64_editcam_fly(g64_editcam *c, float right, float ahead, float up);
/* Starts to orbit target from where the eye is. The eye stays; the view turns to the target. */
void g64_editcam_pick(g64_editcam *c, const float target[3]);
/* One game frame of orbiting: the target's place now, and zoom from -1 (nearer) to 1 (farther). */
void g64_editcam_orbit(g64_editcam *c, const float target[3], float zoom);
/* Back to flying, from where the eye is. */
void g64_editcam_drop(g64_editcam *c);
/* The view: the eye and the point it looks at. */
void g64_editcam_view(const g64_editcam *c, float eye[3], float look[3]);
/* A stick's push (right, ahead) as a move on the ground, by the camera's yaw. */
void g64_editcam_ground(const g64_editcam *c, float right, float ahead, float out[3]);

#endif
