/* A libFuzzer target for the reader of a pack's options (src/client/packopts.c). A host's pack comes from the
 * network, and the menu and the host read its script's text for game.option calls. Each option the reader takes must
 * be within the limits that the menu and the host rely on: a number below G64_PACK_OPTIONS, a label, a unit and the
 * values' names that end within their arrays, a name for each value, min up to max, a step of 1 or more, and a
 * default within the range.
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
        char shown[G64_OPTION_NAME + 16];
        if (memchr(o[n].label, 0, sizeof o[n].label) == NULL || memchr(o[n].unit, 0, sizeof o[n].unit) == NULL ||
            memchr(o[n].names, 0, sizeof o[n].names) == NULL || strchr(o[n].names, '%') ||
            o[n].label[0] == 0 || strchr(o[n].label, '%') || strchr(o[n].unit, '%') || o[n].min > o[n].max || o[n].step < 1 || o[n].def < o[n].min ||
            o[n].def > o[n].max || o[n].min < -G64_OPTION_LIMIT || o[n].max > G64_OPTION_LIMIT ||
            g64_pack_option_clamp(&o[n], o[n].def) != o[n].def)
            abort();
        /* An option with flags: each flag has a name that fits, and the values are every set of them. */
        if (o[n].flags) {
            int k;
            if (o[n].flags < 2 || o[n].flags > G64_OPTION_MAX_NAMES || o[n].min != 0 || o[n].step != 1 ||
                o[n].max != (1 << o[n].flags) - 1 || g64_pack_option_switch(&o[n]))
                abort();
            for (k = 0; k < o[n].flags; k++)
                if (!g64_pack_option_flag(&o[n], k, shown, sizeof shown) || shown[0] == 0 || strchr(shown, '+') ||
                    strlen(shown) >= G64_OPTION_NAME)
                    abort();
            if (g64_pack_option_flag(&o[n], o[n].flags, shown, sizeof shown))
                abort();
        }
        /* Every value of the option has a text that fits. */
        if (o[n].names[0]) {
            int v;
            for (v = o[n].min; v <= o[n].max; v += o[n].step) {
                g64_pack_option_text(&o[n], v, shown, sizeof shown);
                if (shown[0] == 0 || strchr(shown, '|') || strlen(shown) >= G64_OPTION_NAME)
                    abort();
            }
        }
    }
    if (found != got)
        abort();
    return 0;
}
