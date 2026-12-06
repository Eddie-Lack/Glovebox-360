/* A libFuzzer target for the map scaler (src/client/scale.c): the request, its answer, the session event and the
 * chat command. Each input goes to the three parsers and, as a line of text, to the command's reader. What a parser
 * accepts must be within the limits that the host and the game rely on, and must give the same values when written
 * and read again. The input's first byte also plays a sender: only the host may ask while the host doesn't let
 * everyone.
 *
 * Build and run: make fuzz-scale (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/scale.h"

static int in_range(uint16_t v) { return v >= G64_SCALE_LO && v <= G64_SCALE_HI; }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_scale_msg m;
    g64_scale_event e;
    uint8_t number, result;
    if (g64_parse_scale(data, size, &m) == 0) {
        uint8_t again[G64_SCALE_MSG_SIZE];
        g64_scale_msg m2;
        int k;
        if (m.number == 0 || g64_write_scale(again, &m) != size || g64_parse_scale(again, sizeof again, &m2) != 0 ||
            m2.number != m.number || memcmp(m2.s, m.s, sizeof m.s) != 0)
            abort();
        for (k = 0; k < 3; k++)
            if (!in_range(m.s[k]))
                abort();
    }
    if (g64_parse_scale_ack(data, size, &number, &result) == 0) {
        uint8_t again[G64_SCALE_ACK_SIZE];
        if (number == 0 || result > G64_SCALE_REFUSED || g64_write_scale_ack(again, number, result) != size ||
            memcmp(again, data, size) != 0)
            abort();
    }
    if (g64_parse_scale_event(data, size, &e) == 0) {
        uint8_t again[G64_SCALE_EVENT_SIZE];
        int k;
        if (g64_write_scale_event(again, &e) != size || memcmp(again, data, size) != 0)
            abort();
        if (e.players == 0 || e.level >= 48 || e.world >= 7)
            abort();
        for (k = 0; k < 3; k++)
            if (!in_range(e.s[k]))
                abort();
    }
    if (size > 0) {
        int from = data[0] & 15;
        if (g64_scale_allowed(from, 0) != (from == 0) || g64_scale_allowed(from, 1) != 1 || g64_scale_allowed(-1, 1))
            abort();
    }
    {
        /* The chat command: the input as a line of text, at most 63 bytes. A scale it reads is in range, and the
           written form reads back to the same scale. */
        char line[64], text[32];
        uint16_t s[3], s2[3];
        size_t n = size < sizeof line - 1 ? size : sizeof line - 1;
        int r, k;
        memcpy(line, data, n);
        line[n] = 0;
        r = g64_scale_command(line, s);
        if (r < -1 || r > 1)
            abort();
        if (r == 1) {
            for (k = 0; k < 3; k++)
                if (!in_range(s[k]))
                    abort();
            memcpy(line, "/scale ", 7);
            g64_scale_format(line + 7, sizeof line - 7, s);
            if (g64_scale_command(line, s2) != 1 || memcmp(s, s2, sizeof s) != 0)
                abort();
            if (g64_scale_format(text, sizeof text, s) == 0)
                abort();
        }
    }
    return 0;
}
