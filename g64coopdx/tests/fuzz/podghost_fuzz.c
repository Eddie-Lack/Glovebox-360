/* A libFuzzer target for Glod's ghost files (src/client/podghost.c), as they may be on disk. The input is read as it
 * is, then again with its last 4 bytes set to its right checksum, which takes it past the checksum to the values.
 * A ghost that reads must write and read back the same.
 *
 * Build and run: make fuzz-podghost (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/podghost.h"

static g64_podghost ghost, again;
static uint8_t out[G64_PODGHOST_MAX], fixed[G64_PODGHOST_MAX];

static void check(const uint8_t *data, size_t size) {
    size_t n;
    if (!g64_podghost_read(data, size, &ghost)) {
        if (ghost.frames != 0)
            abort();
        return;
    }
    n = g64_podghost_write(&ghost, out);
    if (n != size || memcmp(out, data, n) != 0 || !g64_podghost_read(out, n, &again) || again.time != ghost.time ||
        again.frames != ghost.frames || memcmp(again.pose, ghost.pose, sizeof ghost.pose[0] * ghost.frames) != 0)
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t h = 2166136261u;
    size_t k;
    check(data, size);
    if (size < 20 || size > sizeof fixed)
        return 0;
    memcpy(fixed, data, size);
    for (k = 0; k + 4 < size; k++)
        h = (h ^ fixed[k]) * 16777619u;
    fixed[size - 4] = (uint8_t)h, fixed[size - 3] = (uint8_t)(h >> 8);
    fixed[size - 2] = (uint8_t)(h >> 16), fixed[size - 1] = (uint8_t)(h >> 24);
    check(fixed, size);
    return 0;
}
