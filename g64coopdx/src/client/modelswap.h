/* Swap packs' glove and ball models: a player's own model in place of every glove or ball that their window draws,
 * on this machine only (docs/swap-packs.md).
 *
 * In a swap pack's folder (swappack.h):
 *   models/glove.obj, models/ball.obj   the model, a Wavefront OBJ file
 *   models/glove.png, models/ball.png   its picture, which may be left out
 *
 * The reader takes the lines v, vt, vn and f, and leaves out every other line. A face of more than three corners is
 * cut into triangles from its first corner. A corner without a normal takes its face's.
 *
 * The reader takes bytes that anyone may have written, and never reads or writes outside them
 * (tests/fuzz/modelswap_fuzz.c). */
#ifndef G64_MODELSWAP_H
#define G64_MODELSWAP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_OBJ_MAX (16u << 20)     /* the largest OBJ file */
#define G64_OBJ_POINTS 65536        /* the most v, vt or vn lines */
#define G64_OBJ_TRIANGLES 8192      /* the most triangles, after the faces are cut */
#define G64_OBJ_REACH 32767.0f      /* the farthest a place may be from 0 on each axis, in the model's units */

/* Reads an OBJ file. *tris gets count triangles of three corners each; a corner is 8 numbers: its place (x, y, z),
   its texture place (u, v) and its normal (x, y, z), as gfx_swap_model takes them. Returns 0 with *tris from
   malloc, or -1 with the reason in why. */
int g64_obj_parse(const char *text, size_t n, float **tris, int *count, char *why, size_t whySize);

#ifdef __cplusplus
}
#endif

#endif
