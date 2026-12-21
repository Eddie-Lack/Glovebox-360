/* A libFuzzer target for practice's files (src/client/practicefile.c): the best times file and a ghost file, as
 * they may be on disk. Every time read must be in range, and must write and read back the same. A ghost that reads
 * must have finite places in range, and must write back to the same bytes. A savestate or recording file that reads
 * must have its parts inside the file, inputs a controller can give, and must write back to the same bytes.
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
static uint8_t inputs[4 * G64_STATEFILE_INPUTS];

/* A savestate or recording file that reads: its parts inside the file, buttons a controller has, and the same bytes
   when written back. */
static void check_statefile(const uint8_t *data, size_t size) {
    g64_statefile f;
    int k;
    if (g64_statefile_parse(data, size, &f) != 0)
        return;
    if (f.stateOffset != G64_STATEFILE_HEAD || f.stateSize == 0 || f.stateOffset + f.stateSize > size ||
        f.inputOffset + 4 * (size_t)f.inputs != size || f.level < 0 || f.level >= G64_PRACTICE_LEVELS ||
        (f.kind == G64_STATEFILE_STATE) != (f.inputs == 0))
        abort();
    for (k = 0; k < f.inputs; k++) {
        uint16_t b;
        int8_t x, y;
        g64_statefile_input(data, &f, k, &b, &x, &y);
        if (b & ~G64_STATEFILE_BUTTONS)
            abort();
    }
    {
        uint8_t *again = malloc(size);
        memcpy(inputs, data + f.inputOffset, 4 * (size_t)f.inputs);
        if (!again || g64_statefile_write(f.kind, f.level, f.pack, data + f.stateOffset, f.stateSize, inputs,
                                          f.inputs, again, size) != size ||
            memcmp(again, data, size) != 0)
            abort();
        free(again);
    }
}

static void put32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* The CRC-32 the file format uses. */
static uint32_t crc_of(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    int k;
    for (i = 0; i < n; i++) {
        c ^= d[i];
        for (k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* A random input almost never has the magic, sizes and CRC right. This copy gets a header that fits its length,
   with the kind, level and count taken from the input's bytes, and the right CRC. It must read. */
static void check_fixed_statefile(const uint8_t *data, size_t size) {
    uint8_t *copy;
    size_t body;
    uint32_t kind, count = 0;
    if (size <= G64_STATEFILE_HEAD + 1 || size > G64_STATEFILE_HEAD + (1u << 20))
        return;
    body = size - G64_STATEFILE_HEAD;
    kind = (data[12] & 1) ? G64_STATEFILE_RECORDING : G64_STATEFILE_STATE;
    if (kind == G64_STATEFILE_RECORDING) {
        count = 1 + data[24] % 64;
        if (4 * (size_t)count >= body)
            kind = G64_STATEFILE_STATE, count = 0;
    }
    copy = malloc(size);
    if (!copy)
        return;
    memcpy(copy, data, size);
    memcpy(copy, "G64PSTAT", 8);
    put32le(copy + 8, 1);
    put32le(copy + 12, kind);
    put32le(copy + 16, data[16] % G64_PRACTICE_LEVELS);
    put32le(copy + 20, (uint32_t)(body - 4 * (size_t)count));
    put32le(copy + 24, count);
    put32le(copy + 32, crc_of(copy + G64_STATEFILE_HEAD, body));
    {
        g64_statefile f;
        if (g64_statefile_parse(copy, size, &f) != 0)
            abort();
    }
    check_statefile(copy, size);
    free(copy);
}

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
    check_statefile(data, size);
    check_fixed_statefile(data, size);
    return 0;
}
