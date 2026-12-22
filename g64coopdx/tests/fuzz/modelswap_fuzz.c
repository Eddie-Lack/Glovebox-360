/* Fuzz target for swap packs' models (src/client/modelswap.c): the input is an OBJ file. The reader must refuse it,
   or give triangles whose places stay in reach and whose indices were inside the file's points. The corpus starts
   with small OBJ files that the Makefile writes. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/modelswap.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    float *tris = NULL;
    int count = 0, i;
    char why[96];
    why[0] = 0;
    if (g64_obj_parse((const char *)data, size, &tris, &count, why, sizeof why) == 0) {
        if (tris == NULL || count < 1 || count > G64_OBJ_TRIANGLES)
            abort();
        for (i = 0; i < count * 3; i++) {
            const float *c = tris + (size_t)i * 8;
            if (!(fabsf(c[0]) <= G64_OBJ_REACH && fabsf(c[1]) <= G64_OBJ_REACH && fabsf(c[2]) <= G64_OBJ_REACH))
                abort();
        }
        free(tris);
    } else if (tris != NULL || why[0] == 0) {
        abort();
    }
    return 0;
}
