/* A libFuzzer target for Glod online's pick (src/client/podpick.c): the pick, its answer and the session event. Each
 * input goes to the three parsers. A pick that the host checks is either taken as it is or becomes the stock pick, and
 * then it is within the game's limits. What a parser accepts must give the same bytes when written again.
 *
 * Build and run: make fuzz-podpick (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/podpick.h"

static int in_limits(const g64_podpick *p) {
    int k;
    if (p->racer >= G64_PODPICK_RACERS)
        return 0;
    for (k = 0; k < G64_PODPICK_PARTS; k++)
        if (p->grade[k] < 1 || p->grade[k] > G64_PODPICK_GRADES || p->cond[k] > 100)
            return 0;
    return 1;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_podpick_msg m;
    g64_podpick p;
    uint8_t number, result;
    int player;
    if (g64_parse_podpick(data, size, &m) == 0) {
        uint8_t again[G64_PODPICK_MSG_SIZE], ev[G64_PODPICK_EVENT_SIZE];
        g64_podpick before = m.pick, back;
        int r;
        if (m.number == 0 || g64_write_podpick(again, &m) != size || memcmp(again, data, size) != 0)
            abort();
        r = g64_podpick_check(&m.pick);
        if (!in_limits(&m.pick))
            abort();
        if (r == G64_PODPICK_TAKEN && !g64_podpick_same(&m.pick, &before))
            abort();
        if (r != G64_PODPICK_TAKEN && r != G64_PODPICK_STOCK)
            abort();
        /* The checked pick goes into an event that reads back the same. */
        if (g64_write_podpick_event(ev, data[1] & 15, &m.pick) != sizeof ev ||
            g64_parse_podpick_event(ev, sizeof ev, &player, &back) != 0 || player != (data[1] & 15) ||
            !g64_podpick_same(&back, &m.pick))
            abort();
    }
    if (g64_parse_podpick_ack(data, size, &number, &result) == 0) {
        uint8_t again[G64_PODPICK_ACK_SIZE];
        if (number == 0 || result > G64_PODPICK_STOCK || g64_write_podpick_ack(again, number, result) != size ||
            memcmp(again, data, size) != 0)
            abort();
    }
    if (g64_parse_podpick_event(data, size, &player, &p) == 0) {
        uint8_t again[G64_PODPICK_EVENT_SIZE];
        if (player < 0 || player >= 16 || (p.racer != G64_PODPICK_NONE && !in_limits(&p)))
            abort();
        if (g64_write_podpick_event(again, player, &p) != size || memcmp(again, data, size) != 0)
            abort();
    }
    return 0;
}
