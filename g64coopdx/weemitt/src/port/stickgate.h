/* g64coopdx: the mapping from a PC stick to the N64's stick (docs/console-faithful.md, G9). Plain C, no SDL.

   The N64's stick moves inside an octagonal gate. Pushed into a notch, it reads about 80 on one axis straight up,
   down, left or right, and about 70 on both axes in a diagonal notch. A PC pad's stick moves inside a circle. The
   round mapping keeps the direction and makes the length grow from 6 to 80: a full diagonal reads 57 on each axis.
   The octagon mapping keeps the direction and makes the length grow from 6 to the gate's edge in that direction: a
   full diagonal reads 70 on each axis.

   A raw joystick (one without an SDL mapping, such as an N64 controller on an adapter) already has the N64's gate.
   Its axes are scaled each on its own, and the result is held inside the octagon. */
#ifndef STICKGATE_H
#define STICKGATE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The gate's notches, in the game's units: the straight ones and each axis of the diagonal ones. From public
   descriptions of the N64 controller **[measure]**: worn sticks read less, new third-party sticks more. */
#define STICK_GATE_STRAIGHT 80
#define STICK_GATE_DIAGONAL 70

enum { STICK_MAP_ROUND, STICK_MAP_OCTAGON, STICK_MAP_AXES };

/* The N64 stick (about -80 to 80, y as the raw value's sign) for a raw stick position (fx, fy from -1 to 1). dead and
   range are the dead zone and the travel of full tilt, from 0 to 1. mode is a STICK_MAP_ value. */
void stick_map(int mode, double fx, double fy, double dead, double range, int *outX, int *outY);
/* Holds x, y inside the octagonal gate, along their direction. */
void stick_gate_clamp(int *x, int *y);
/* The keyboard's stick: a straight move and a diagonal one at full tilt. octagon 0 gives the round mapping's. */
void stick_keys(int octagon, int up, int down, int left, int right, int *x, int *y);

#ifdef __cplusplus
}
#endif

#endif
