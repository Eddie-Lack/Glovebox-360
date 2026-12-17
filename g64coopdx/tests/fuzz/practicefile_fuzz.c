/* A libFuzzer target for practice's files (src/client/practicefile.c): the best times file and a ghost file, as
 * they may be on disk. Every time read must be in range, and must write and read back the same. A ghost that reads
 * must have finite places in range, and must write back to the same bytes.
 *
 * Build and run: make fuzz-practicefile (clang with -fsanitize=fuzzer). */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/practicefile.h"

static g64_bests b, again;
static g64_ghost g;
static char text[64 * 1024];
static uint8_t out[G64_GHOST_HEAD + G64_PRACTICE_PACK + G64_PRACTICE_MAX_FRAMES * 12];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int i, k;
    size_t n;
    g64_bests_parse((const char *)data, size, &b);
    if (b.count < 0 || b.count > G64_BESTS_MAX)
        abort();
    for (i = 0; i < b.count; i++)
        if (b.e[i].level < 0 || b.e[i].level >= G64_PRACTICE_LEVELS || b.e[i].frames <= 0 ||
            b.e[i].frames > G64_PRACTICE_MAX_FRAMES || !g64_practice_pack_ok(b.e[i].pack))
            abort();
    n = g64_bests_write(&b, text, sizeof text);
    if (n >= sizeof text || g64_bests_parse(text, n, &again) != b.count)
        abort();
    for (i = 0; i < b.count; i++)
        if (g64_bests_get(&again, b.e[i].level, b.e[i].pack) != b.e[i].frames)
            abort();
    if (g64_ghost_parse(data, size, &g) == 0) {
        if (g.count <= 0 || g.count > G64_PRACTICE_MAX_FRAMES)
            abort();
        for (k = 0; k < g.count; k++)
            for (i = 0; i < 3; i++)
                if (!isfinite(g.pos[k][i]))
                    abort();
        n = g64_ghost_write(&g, out, sizeof out);
        if (n != size || memcmp(out, data, size) != 0)
            abort();
    } else if (g.count != 0) {
        abort();
    }
    return 0;
}
