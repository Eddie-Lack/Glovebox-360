/* A libFuzzer target for the Archipelago client's protocol (src/archipelago/approto.c) and its JSON reader
 * (apjson.c). The input's first byte picks the state the message meets: before RoomInfo, after Connect, or ready
 * with items. The rest is the server's message. The state must stay within its limits, and every message the client
 * would send must be JSON.
 *
 * Build and run: make fuzz-approto (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/archipelago/apjson.h"
#include "../../src/archipelago/approto.h"

static void drain(ApProto *p) {
    char *s;
    while ((s = ap_proto_take(p)) != NULL) {
        size_t len = strlen(s);
        ApJsonNode *nodes = malloc(sizeof *nodes * (len / 2 + 2));
        ApJson d;
        if (!nodes || ap_json_parse(&d, s, len, nodes, (int32_t)(len / 2 + 2)) < 0)
            abort();
        free(nodes);
        free(s);
    }
}

static void say(ApProto *p, const char *m) {
    ap_proto_receive(p, m, strlen(m));
    drain(p);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ApProto p;
    int32_t i;
    if (size < 1)
        return 0;
    if (ap_proto_init(&p, "Glove", "pw\"\\", "u", (data[0] & 4) ? "S1" : "") < 0)
        return 0;
    if (data[0] & 3) {
        say(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]");
    }
    if ((data[0] & 3) >= 2) {
        say(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[7270000],\"slot_data\":"
                "{\"crystals_needed\":7,\"door_keys\":1,\"garibsanity\":1,\"death_link\":1,\"starting_world\":0}}]");
        say(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":0,\"items\":[{\"item\":7270001},{\"item\":7270030}]}]");
    }
    ap_proto_receive(&p, (const char *)data + 1, size - 1);
    drain(&p);
    if (p.itemCount < 0 || p.itemCount > AP_MAX_ITEMS || p.state < 0 || p.state > AP_PROTO_WRONG_SEED
        || p.deathsIn < 0 || p.deathsIn > 1000)
        abort();
    for (i = 0; i < p.itemCount; i++)
        if (p.items[i] != -1 && (p.items[i] < AP_BASE_ID || p.items[i] >= AP_BASE_ID + 1000))
            abort();
    if (p.state == AP_PROTO_READY && (p.slotData.crystalsNeeded < 1 || p.slotData.crystalsNeeded > 7
                                      || p.slotData.startingWorld < 0 || p.slotData.startingWorld > 5))
        abort();
    /* The client's own messages after any input. */
    ap_proto_check(&p, 29999);
    ap_proto_goal(&p);
    ap_proto_death(&p, 1.5);
    drain(&p);
    ap_proto_free(&p);
    return 0;
}
