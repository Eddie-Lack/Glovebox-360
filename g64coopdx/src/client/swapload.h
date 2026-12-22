/* The swap packs on this machine: the list, and their pictures read into the renderer (swappack.h).
 * Paths are UTF-8, through u8file.h. */
#ifndef G64_SWAPLOAD_H
#define G64_SWAPLOAD_H

#include <stdint.h>

#include "swappack.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char folder[G64_SWAP_FOLDER_MAX];
    int on;
    int ok;                /* swap.txt was read */
    g64_swap_info info;
    char why[128];         /* why swap.txt, or the first picture that couldn't be used, was refused */
    int pictures;          /* pictures with a key in their name */
    int used;              /* pictures put in the renderer */
    int refused;           /* pictures that couldn't be read or used */
} g64_swap_pack;

/* The packs in the swaps folder, in the order of the list file: the listed ones first, then the others by folder
   name, turned on. A listed folder that is gone is left out. Returns the number of packs. */
int g64_swaps_scan(const char *swapsDir, const char *listPath, g64_swap_pack *out, int max);
/* Writes the list file for the packs as they are. Returns 0, or -1. */
int g64_swaps_save(const char *listPath, const g64_swap_pack *p, int count);
/* Reads the pictures of each pack that is on, the first pack first, and passes each to add (gfx_swap_add: 1 added,
   0 the key had one already, -1 refused). Fills in each pack's counts. Returns the number of pictures added. */
int g64_swaps_apply(const char *swapsDir, g64_swap_pack *p, int count,
                    int (*add)(uint64_t key, const uint8_t *rgba, int w, int h));
/* Writes a texture as dir/KEY.png, unless the file is there already. Returns 0, or -1. */
int g64_swaps_dump(const char *dir, uint64_t key, const uint8_t *rgba, int w, int h);

#ifdef __cplusplus
}
#endif

#endif
