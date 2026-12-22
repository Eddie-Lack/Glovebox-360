/* The swap packs in the program: read at the start and whenever the player changes the list (swappack.h). */
#ifndef G64_SWAPS_H
#define G64_SWAPS_H

#include "swapload.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Reads the list and puts the pictures of the packs that are on in the renderer, in place of the ones before.
   Call it with the renderer's context current, outside a frame. With GLOVER_TEXTURE_DUMP set, it also writes each
   texture that the renderer decodes to the texture-dump folder, named by its key. */
void g64_swaps_load(void);
/* The packs as the last g64_swaps_load found them. */
int g64_swaps_list(const g64_swap_pack **packs);
/* Turns pack i on or off, or moves it by step places on the list (-1 up, 1 down), saves the list and loads the
   pictures again. */
void g64_swaps_set_on(int i, int on);
void g64_swaps_move(int i, int step);
/* The swaps folder, with "/" at its end. */
const char *g64_swaps_folder(void);

#ifdef __cplusplus
}
#endif

#endif
