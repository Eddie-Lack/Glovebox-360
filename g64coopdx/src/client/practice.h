/* Practice's pure parts (docs/console-faithful.md, milestone 8): the frame gate of frame advance and slow motion,
 * and the lag counter. No game, no network. netplay.c uses them in Singleplayer's one-player sessions, and
 * tests/rom/practice.c runs the real game through the gate. The quick actions are the practice menu's bindings
 * (prbind.h). */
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

/* The lag counter (docs/console-faithful.md, milestone 10). The console's own lag frames aren't measured yet (G16), so
 * the counter counts this machine's late game frames: a game frame that ran in the same window frame as the game frame
 * before it (no picture showed the one before), and a game frame that the window let go after a long stall. ran is
 * the game frames that ran in one window frame, dropped the frames let go. Frames that frame advance, slow motion or
 * the pause menu hold run in no window frame, and aren't lag. Returns the lag frames added. */
int g64_practice_lag_window(int *lag, int ran, int dropped);

#endif
