/* A libFuzzer target for the cheats' messages (src/client/cheats.c): a request, its acknowledgment, and the session
 * event. Each input goes to the three parsers. What a parser accepts must be within the limits that the host and the
 * game rely on, and must give the same bytes when written again. The input's first byte also plays a sender: only
 * the host may make a request while the host doesn't let everyone, and only the host may change that.
 *
 * Build and run: make fuzz-cheats (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/cheats.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_cheat_msg m;
    g64_cheat_event e;
    uint8_t number;
    if (g64_parse_cheat(data, size, &m) == 0) {
        uint8_t again[G64_CHEAT_MSG_SIZE];
        int from;
        if (m.number == 0 || (m.target >= 16 && m.target != G64_CHEAT_EVERYONE) || g64_write_cheat(again, &m) != size ||
            memcmp(again, data, size) != 0)
            abort();
        switch (m.op) {
        case G64_CHEAT_SET:
            if (m.a >= G64_CHEAT_COUNT || m.b > 1)
                abort();
            break;
        case G64_CHEAT_SEND:
            if (m.a >= G64_CHEAT_LEVELS && m.a != G64_CHEAT_HUB)
                abort();
            break;
        case G64_CHEAT_HEALTH:
        case G64_CHEAT_CHECKPOINT:
            break;
        case G64_CHEAT_OPEN:
            if (m.a > 1)
                abort();
            break;
        default:
            abort();
        }
        for (from = 0; from < 16; from++) {
            if (g64_cheat_allowed(from, 0, &m) != (from == 0))
                abort();
            if (g64_cheat_allowed(from, 1, &m) != (from == 0 || m.op != G64_CHEAT_OPEN))
                abort();
        }
    }
    if (g64_parse_cheat_ack(data, size, &number) == 0) {
        uint8_t again[G64_CHEAT_ACK_SIZE];
        if (number == 0 || g64_write_cheat_ack(again, number) != size || memcmp(again, data, size) != 0)
            abort();
    }
    if (g64_parse_cheat_event(data, size, &e) == 0) {
        uint8_t again[G64_CHEAT_EVENT_SIZE];
        if (g64_write_cheat_event(again, &e) != size || memcmp(again, data, size) != 0)
            abort();
        switch (e.op) {
        case G64_CHEAT_STATE:
            if ((e.mask & ~G64_CHEAT_HELD) != 0 || e.a > 1)
                abort();
            break;
        case G64_CHEAT_SET:
            if (e.a >= G64_CHEAT_COUNT || e.b > 1 || e.players == 0)
                abort();
            break;
        case G64_CHEAT_SEND:
            if (e.a >= 48 || e.b >= 7 || e.players == 0)
                abort();
            break;
        case G64_CHEAT_HEALTH:
        case G64_CHEAT_CHECKPOINT:
            if (e.players == 0)
                abort();
            break;
        default:
            abort();
        }
    }
    return 0;
}
