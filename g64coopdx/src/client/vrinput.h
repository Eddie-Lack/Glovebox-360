/* The VR mode's controllers (docs/vr.md, step 3): a headset's two controllers turned into an N64 controller's buttons
 * and stick, a turn of the first-person heading and a recenter. Plain C, without OpenXR: vrxr.c reads the controllers
 * into a g64_vr_controls, and tests drive the mapping without a headset.
 *
 * The mapping, on Touch controllers:
 *
 *   Left stick            the stick: it walks the way the head looks (firstperson.h)
 *   Left grip held        the left stick acts as the d-pad: its four directions
 *   Right stick sideways  a turn of the view: a snap of 30 degrees, or a smooth turn
 *   Right stick up, down  C-up, C-down
 *   A, B                  A, B
 *   X, Y                  C-left, C-right
 *   Right trigger         Z
 *   Left trigger          L
 *   Right grip            R
 *   Menu, a short press   Start, when the button comes up
 *   Menu, held 1 second   recenter: the view's forward is where the head looks; no Start
 *
 * The triggers and the grips are pressed past G64_VR_PRESS and let go below G64_VR_RELEASE. The right stick takes its
 * larger axis only: a snap turn never presses C-up or C-down, and C-up never turns. */
#ifndef G64_VRINPUT_H
#define G64_VRINPUT_H

#include <stdint.h>

/* The N64's buttons, as the game and netplay_frame have them. */
#define G64_VR_N64_A 0x8000
#define G64_VR_N64_B 0x4000
#define G64_VR_N64_Z 0x2000
#define G64_VR_N64_START 0x1000
#define G64_VR_N64_DUP 0x0800
#define G64_VR_N64_DDOWN 0x0400
#define G64_VR_N64_DLEFT 0x0200
#define G64_VR_N64_DRIGHT 0x0100
#define G64_VR_N64_L 0x0020
#define G64_VR_N64_R 0x0010
#define G64_VR_N64_CUP 0x0008
#define G64_VR_N64_CDOWN 0x0004
#define G64_VR_N64_CLEFT 0x0002
#define G64_VR_N64_CRIGHT 0x0001

/* A trigger or a grip presses past this, and lets go below the other. */
#define G64_VR_PRESS 0.55f
#define G64_VR_RELEASE 0.35f
/* The sticks' dead zone: less counts as rest. Past it the stick's value grows from 0 to its full value. */
#define G64_VR_DEAD 0.15f
/* The right stick: an axis presses its C button or turns past G64_VR_STICK_PRESS, and lets go below
   G64_VR_STICK_RELEASE. */
#define G64_VR_STICK_PRESS 0.6f
#define G64_VR_STICK_RELEASE 0.35f
/* The left stick as the d-pad: a direction past this. */
#define G64_VR_DPAD 0.5f
/* The snap turn, in radians (30 degrees), and the smooth turn at a full stick, in radians a second (120 degrees). */
#define G64_VR_SNAP 0.5235988f
#define G64_VR_SMOOTH_RATE 2.0943951f
/* The menu button held this long, in seconds, recenters. */
#define G64_VR_RECENTER_HOLD 1.0f

/* How the right stick turns. */
#define G64_VR_TURN_SNAP 0
#define G64_VR_TURN_SMOOTH 1

/* The controllers at one moment. The sticks go from -1 to 1, up and right positive. The triggers and the grips go
   from 0 to 1. */
typedef struct {
    int active;            /* 0 when the runtime gives no input (the session isn't focused): all rest */
    float lx, ly, rx, ry;  /* the left and the right stick */
    float lt, rt;          /* the left and the right trigger */
    float lg, rg;          /* the left and the right grip */
    int a, b, x, y, menu;  /* the buttons */
} g64_vr_controls;

/* The mapping's state from one game frame to the next. */
typedef struct {
    int turnMode;    /* G64_VR_TURN_SNAP or G64_VR_TURN_SMOOTH */
    int z, l, r;     /* the right trigger, the left trigger and the right grip are pressed */
    int dpad;        /* the left grip is pressed: the left stick is the d-pad */
    int cUp, cDown;  /* the right stick presses C-up or C-down */
    int snapSide;    /* the right stick is out to the side after a snap: -1, 0 or 1; it turns again only after rest */
    int menu;        /* the menu button is down */
    float menuTime;  /* seconds it has been down */
    int recentered;  /* it recentered while down: it sends no Start when it comes up */
} g64_vr_pad;

/* What one game frame gets. */
typedef struct {
    uint16_t buttons;
    int8_t x, y;     /* the stick, -80 to 80, up positive, as the game reads it */
    float turn;      /* radians to add to the first-person heading: positive turns left */
    int recenter;    /* 1 once when the menu button has been held G64_VR_RECENTER_HOLD seconds */
} g64_vr_pad_out;

/* A pad at rest, with the snap turn. */
void g64_vr_pad_reset(g64_vr_pad *p);
/* One game frame. dt is the game frame's length in seconds (the smooth turn and the menu's hold). */
void g64_vr_pad_map(g64_vr_pad *p, const g64_vr_controls *c, float dt, g64_vr_pad_out *out);
/* The window's pad and keyboard with the VR controllers: either can play. The buttons add up; the VR stick is taken
   when it is off its rest. */
void g64_vr_pad_merge(const g64_vr_pad_out *vr, uint16_t *buttons, int8_t *x, int8_t *y);
/* Folds b into a: the buttons pressed in either, the triggers and grips at the larger value, the sticks of b. The
   window frames between two game frames are folded this way: a short press still reaches the game. */
void g64_vr_controls_fold(g64_vr_controls *a, const g64_vr_controls *b);

/* A test's controllers (G64_VR_TEST_PAD): "FROM-TO:BUTTONS:LX:LY:RX:RY:LT:RT:LG:RG", parts separated by ';'. FROM and
   TO are game frames; BUTTONS is a string of the letters A, B, X, Y and M (menu), or '-' for none; the rest are
   numbers from -1 to 1. Writes the controls of the frame (at rest outside every part) and returns 1 when the text was
   read. */
int g64_vr_test_controls(const char *text, uint32_t frame, g64_vr_controls *c);

#endif
