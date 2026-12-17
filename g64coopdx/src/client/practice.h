/* Practice's pure parts (docs/console-faithful.md, milestone 8): the frame gate of frame advance and slow motion,
 * and the quick actions of the controller. No game, no network. netplay.c uses them in Singleplayer's one-player
 * sessions, and tests/rom/practice.c runs the real game through the gate.
 *
 * A quick action is a D-pad press while the stick is held all the way in a straight direction: up, down or left.
 * A diagonal does nothing. The speedrun almost never uses the stick, so normal play doesn't make one. The press that
 * makes an action doesn't reach the game, nor does that D-pad direction until it is let go. The stick doesn't reach
 * the game either until it is back at rest. */
#ifndef G64_PRACTICE_H
#define G64_PRACTICE_H

#include <stdint.h>

/* The frame gate. paused: frame advance is on, and the game runs only the frames that steps asks for. slow: the
 * game runs one frame of every slow (1 to G64_PRACTICE_SLOW_MAX). count is the gate's own. */
#define G64_PRACTICE_SLOW_MAX 4
typedef struct {
    int paused, steps, slow, count;
} g64_practice_gate;

void g64_practice_gate_init(g64_practice_gate *g);
/* One frame of the window's game clock: 1 when the game runs a frame now, 0 when it waits. */
int g64_practice_gate_run(g64_practice_gate *g);
/* Frame advance on or off. Turning it off drops the steps asked for. */
void g64_practice_gate_pause(g64_practice_gate *g, int on);
/* One more frame while paused (at most 4 wait). Turns frame advance on first when it is off, and asks for none. */
void g64_practice_gate_step(g64_practice_gate *g);
/* Slow motion: 1 (off), then 2, 3, 4, then 1 again. */
void g64_practice_gate_slower(g64_practice_gate *g);

enum {
    G64_QUICK_NONE,
    G64_QUICK_RESET,      /* stick up, D-pad up */
    G64_QUICK_CHECKPOINT, /* stick up, D-pad right */
    G64_QUICK_WARP,       /* stick up, D-pad down */
    G64_QUICK_HUD,        /* stick up, D-pad left */
    G64_QUICK_ADVANCE,    /* stick down, D-pad up */
    G64_QUICK_STEP,       /* stick down, D-pad right */
    G64_QUICK_SLOW,       /* stick down, D-pad left */
    G64_QUICK_SAVE,       /* stick left, D-pad up */
    G64_QUICK_NEXT_SLOT,  /* stick left, D-pad right */
    G64_QUICK_LOAD,       /* stick left, D-pad down */
    G64_QUICK_PREV_SLOT,  /* stick left, D-pad left */
};

/* The stick counts as held when one axis is at least G64_QUICK_FULL and the other at most G64_QUICK_STRAIGHT; it
 * is at rest when both are at most G64_QUICK_REST. */
#define G64_QUICK_FULL 60
#define G64_QUICK_STRAIGHT 25
#define G64_QUICK_REST 16

typedef struct {
    uint16_t last;     /* the buttons of the last frame */
    uint16_t dpadHeld; /* D-pad directions that made an action, kept from the game until let go */
    int stickHeld;     /* 1: the stick made an action, and is kept from the game until it is at rest */
} g64_practice_quick;

/* One frame of the controller (the N64's button bits). Returns the action that the frame makes, or
 * G64_QUICK_NONE, and takes out of buttons and the stick what the game must not see. */
int g64_practice_quick_input(g64_practice_quick *q, uint16_t *buttons, int8_t *x, int8_t *y);

/* The lag counter (docs/console-faithful.md, milestone 10). The console's own lag frames aren't measured yet (G16), so
 * the counter counts this machine's late game frames: a game frame that ran in the same window frame as the game frame
 * before it (no picture showed the one before), and a game frame that the window let go after a long stall. ran is
 * the game frames that ran in one window frame, dropped the frames let go. Frames that frame advance, slow motion or
 * the pause menu hold run in no window frame, and aren't lag. Returns the lag frames added. */
int g64_practice_lag_window(int *lag, int ran, int dropped);

#endif
