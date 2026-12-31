/* The D-pad's push under the free camera, as an rb_input carries it (src/client/freecam.h makes it, engine_game.c gives
 * it to the game).
 *
 * The game reads a D-pad direction as 79 on its axis, and takes 5 off each axis of the stick. A D-pad press that is
 * turned into a stick is therefore weaker than the D-pad. A push keeps the D-pad's strength in any direction: all four
 * D-pad buttons are set, and x and y are the turned push itself, from -112 to 112. No controller's D-pad gives all
 * four buttons. A keyboard can, and the game then reads its stick without the 5. */
#ifndef RB_PUSH_H
#define RB_PUSH_H

#include <stdint.h>

#define RB_PUSH_BUTTONS 0x0F00
/* The square of the longest push: two directions of 79 are 111.7 long, and rounding adds up to 0.7. */
#define RB_PUSH_LONGEST 12640

/* 1 when buttons, x and y are a push. A longer one than the D-pad's is none. */
static inline int rb_push_is(uint16_t buttons, int x, int y) {
    return (buttons & RB_PUSH_BUTTONS) == RB_PUSH_BUTTONS && (x != 0 || y != 0) && x * x + y * y <= RB_PUSH_LONGEST;
}

/* The nearest value that a stick gives. */
static inline int8_t rb_push_stick(int v) { return (int8_t)(v < -80 ? -80 : v > 80 ? 80 : v); }

#endif
