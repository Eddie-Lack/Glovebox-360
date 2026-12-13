/* A libFuzzer target for the Non-stop mode's super-wayroom (src/client/nonstop.c). The input holds the cave's file,
 * the wayroom's file, the props and the ids of bank 67. The build must fail, or give a file that passes the
 * structure check. A cave size of 0 makes the cave and the wayroom the same bytes. g64_nonstop_level then reads the whole input as a ROM: it must fail or give such a file too.
 *
 * Build and run: make fuzz-nonstop (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/levcheck.h"
#include "../../src/client/nonstop.h"

/* An id is one of bank 67's when its low byte's bit is set in the mask the input gives. */
static int way_bank(void *user, uint32_t id) {
    const uint8_t *mask = (const uint8_t *)user;
    return (mask[(id >> 3) & 31] >> (id & 7)) & 1;
}

/* Whether a bank of the "ROM" has an id: half of them. */
static int has(void *user, unsigned num, uint32_t id) {
    (void)user;
    return (int)((num + id) & 1);
}

static void check(const uint8_t *lev, size_t n) {
    size_t at;
    if (g64_lev_check(lev, n, NULL, NULL, &at) != NULL)
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_nonstop_parts parts;
    uint8_t mask[32];
    uint8_t *out = NULL;
    size_t outSize = 0, caveSize, propBytes;
    int w, k;
    if (size < 4 + sizeof mask + G64_NONSTOP_WORLDS)
        return 0;
    memset(&parts, 0, sizeof parts);
    memcpy(mask, data + 2, sizeof mask);
    caveSize = (size_t)(data[0] | data[1] << 8);
    /* The props: for each world a count, then for each prop an id's byte and a radius's byte. */
    propBytes = 2 + sizeof mask;
    for (w = 0; w < G64_NONSTOP_WORLDS && propBytes < size; w++) {
        parts.numProps[w] = data[propBytes++] % (G64_NONSTOP_PROPS + 2);
        if (parts.numProps[w] > G64_NONSTOP_PROPS)
            parts.numProps[w] = G64_NONSTOP_PROPS;
        for (k = 0; k < parts.numProps[w] && propBytes + 1 < size; k++) {
            parts.props[w][k].id = 0x1000u * data[propBytes];
            parts.props[w][k].radius = (float)data[propBytes + 1] * 4.0f;
            propBytes += 2;
        }
    }
    if (propBytes > size)
        return 0;
    if (caveSize > size - propBytes)
        caveSize = size - propBytes;
    parts.cave = data + propBytes;
    parts.caveSize = caveSize ? caveSize : size - propBytes;
    parts.way = data + propBytes + caveSize;
    parts.waySize = size - propBytes - caveSize;
    parts.way_bank = way_bank;
    parts.user = mask;
    if (g64_nonstop_build(&parts, &out, &outSize) == NULL) {
        if (!out)
            abort();
        check(out, outSize);
    } else if (out)
        abort();
    free(out);
    out = NULL;
    if (g64_nonstop_level(data, size, has, NULL, &out, &outSize) == NULL) {
        if (!out)
            abort();
        check(out, outSize);
    }
    free(out);
    return 0;
}
