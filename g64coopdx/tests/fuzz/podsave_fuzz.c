/* A libFuzzer target for Glod's save file (src/client/podsave.c), as it may be on disk. Every slot that reads must be
 * valid, and the slots must write and read back the same. Each input is also read with its slots' checksums made
 * right, which lets the fuzzer reach the checks of the values.
 *
 * Build and run: make fuzz-podsave (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/podsave.h"

static G64PodSlot slots[G64_PODSAVE_SLOTS], again[G64_PODSAVE_SLOTS];
static uint8_t out[G64_PODSAVE_SIZE];

static uint8_t fixed[4096];

/* The input with each slot's checksum set to its bytes' FNV-1a. */
static void fix_sums(uint8_t *d, size_t size) {
    size_t at = 8;
    int k;
    for (k = 0; k < G64_PODSAVE_SLOTS && size >= 8 && size - at >= 8; k++) {
        uint32_t len = (uint32_t)d[at] | (uint32_t)d[at + 1] << 8 | (uint32_t)d[at + 2] << 16 | (uint32_t)d[at + 3] << 24;
        uint32_t h = 2166136261u;
        size_t j;
        if (len > size - at - 8)
            return;
        for (j = 0; j < len; j++)
            h = (h ^ d[at + 8 + j]) * 16777619u;
        d[at + 4] = (uint8_t)h, d[at + 5] = (uint8_t)(h >> 8), d[at + 6] = (uint8_t)(h >> 16), d[at + 7] = (uint8_t)(h >> 24);
        at += 8 + len;
    }
}

static int one(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    one(data, size);
    if (size <= sizeof fixed) {
        memcpy(fixed, data, size);
        fix_sums(fixed, size);
        one(fixed, size);
    }
    return 0;
}

static int one(const uint8_t *data, size_t size) {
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
