/* A libFuzzer target for the reader of a pack's options (src/client/packopts.c). A host's pack comes from the
 * network, and the menu and the host read its script's text for game.option calls. Each option the reader takes must
 * be within the limits that the menu and the host rely on: a number below G64_PACK_OPTIONS, a label and a unit that
 * end within their arrays, min up to max, a step of 1 or more, and a default within the range.
 *
 * Build and run: make fuzz-packopts (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/packopts.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_pack_option o[G64_PACK_OPTIONS];
    int n, found = 0, got = g64_pack_options((const char *)data, size, o);
    for (n = 0; n < G64_PACK_OPTIONS; n++) {
        if (!o[n].set)
            continue;
        found++;
        if (memchr(o[n].label, 0, sizeof o[n].label) == NULL || memchr(o[n].unit, 0, sizeof o[n].unit) == NULL ||
            o[n].label[0] == 0 || strchr(o[n].label, '%') || strchr(o[n].unit, '%') || o[n].min > o[n].max || o[n].step < 1 || o[n].def < o[n].min ||
            o[n].def > o[n].max || o[n].min < -G64_OPTION_LIMIT || o[n].max > G64_OPTION_LIMIT ||
            g64_pack_option_clamp(&o[n], o[n].def) != o[n].def)
            abort();
    }
    if (found != got)
        abort();
    return 0;
}
