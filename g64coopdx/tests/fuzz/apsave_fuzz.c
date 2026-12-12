/* A libFuzzer target for the Archipelago save (src/archipelago/apsave.c). A file the reader takes must be written
 * back to the same bytes, and its texts must end within their buffers.
 *
 * Build and run: make fuzz-apsave (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/archipelago/apsave.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ApSave s;
    uint8_t again[AP_SAVE_MAX];
    int n;
    if (ap_save_read(&s, data, size) != 0)
        return 0;
    if (memchr(s.seed, 0, sizeof s.seed) == NULL || memchr(s.slot, 0, sizeof s.slot) == NULL
        || memchr(s.server, 0, sizeof s.server) == NULL || s.goal > 1 || s.itemsApplied > AP_MAX_ITEMS)
        abort();
    n = ap_save_write(&s, again, sizeof again);
    if (n != (int)size || memcmp(again, data, size) != 0)
        abort();
    return 0;
}
