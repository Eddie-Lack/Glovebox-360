/* A libFuzzer target for Glod's save file (src/client/podsave.c), as it may be on disk. Every slot that reads must be
 * valid, and the slots must write and read back the same.
 *
 * Build and run: make fuzz-podsave (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/podsave.h"

static G64PodSlot slots[G64_PODSAVE_SLOTS], again[G64_PODSAVE_SLOTS];
static uint8_t out[G64_PODSAVE_SIZE];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int used = g64_podsave_read(data, size, slots), k;
    if (used < 0 || used > G64_PODSAVE_SLOTS)
        abort();
    for (k = 0; k < G64_PODSAVE_SLOTS; k++)
        if (!g64_podsave_valid(&slots[k]))
            abort();
    if (g64_podsave_write(slots, out, sizeof out) != sizeof out || g64_podsave_read(out, sizeof out, again) != used)
        abort();
    if (memcmp(slots, again, sizeof slots) != 0)
        abort();
    return 0;
}
