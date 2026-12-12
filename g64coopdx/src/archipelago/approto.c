/* The Archipelago protocol for Glover PC (approto.h). */
#include "approto.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apjson.h"

/* The version of the protocol this client speaks: the APWorld needs 0.6.7 or later. */
#define VERSION_JSON "{\"major\":0,\"minor\":6,\"build\":7,\"class\":\"Version\"}"
/* The number of nodes a message of len bytes can have at most: every node takes 2 bytes but the last. */
#define NODES_FOR(len) ((int32_t)((len) / 2 + 2))
#define MAX_MESSAGE (4u << 20)

static void copy_name(char *dst, const char *src) {
    size_t n = strlen(src);
    if (n >= AP_NAME_MAX)
        n = AP_NAME_MAX - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

int ap_proto_init(ApProto *p, const char *slot, const char *password, const char *uuid, const char *seed) {
    memset(p, 0, sizeof *p);
    p->items = malloc(sizeof(int32_t) * AP_MAX_ITEMS);
    if (!p->items)
        return -1;
    copy_name(p->slot, slot);
    copy_name(p->password, password);
    snprintf(p->uuid, sizeof p->uuid, "%s", uuid);
    copy_name(p->expectSeed, seed);
    p->state = AP_PROTO_WAIT_ROOM;
    p->slotData.crystalsNeeded = 7;
    return 0;
}

void ap_proto_free(ApProto *p) {
    int i;
    for (i = 0; i < p->outCount; i++)
        free(p->out[i]);
    free(p->items);
    memset(p, 0, sizeof *p);
}

static void send_text(ApProto *p, ApOut *o) {
    char *s;
    int n = ap_out_end(o);
    if (n < 0 || p->outCount >= AP_OUTBOX) {
        /* Nothing is lost: a new connection sends every check again. */
        p->state = AP_PROTO_BROKEN;
        return;
    }
    s = malloc((size_t)n + 1);
    if (!s) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    memcpy(s, o->buf, (size_t)n + 1);
    p->out[p->outCount++] = s;
}

char *ap_proto_take(ApProto *p) {
    char *s;
    if (p->outCount == 0)
        return NULL;
    s = p->out[0];
    memmove(p->out, p->out + 1, sizeof(char *) * (size_t)(p->outCount - 1));
    p->outCount--;
    return s;
}

static int valid_location(int64_t id) {
    int64_t n = id - AP_BASE_ID;
    return n >= 0 && n < AP_LOCATIONS;
}

int ap_proto_checked(const ApProto *p, int32_t location) {
    return location >= 0 && location < AP_LOCATIONS && (p->checked[location / 8] >> (location % 8) & 1);
}

static void mark(ApProto *p, int32_t location) {
    p->checked[location / 8] |= (uint8_t)(1u << (location % 8));
}

static char *outbuf(void) {
    return malloc(AP_OUT_MAX);
}

/* Sends every checked location. */
static void send_all_checks(ApProto *p) {
    char *buf = outbuf();
    ApOut o;
    int32_t i, n = 0;
    if (!buf) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    ap_out_init(&o, buf, AP_OUT_MAX);
    ap_out_raw(&o, "[{\"cmd\":\"LocationChecks\",\"locations\":[");
    for (i = 0; i < AP_LOCATIONS; i++)
        if (ap_proto_checked(p, i)) {
            if (n++)
                ap_out_raw(&o, ",");
            ap_out_int(&o, AP_BASE_ID + i);
        }
    ap_out_raw(&o, "]}]");
    if (n)
        send_text(p, &o);
    free(buf);
}

static void send_goal(ApProto *p) {
    char buf[96];
    ApOut o;
    ap_out_init(&o, buf, sizeof buf);
    ap_out_raw(&o, "[{\"cmd\":\"StatusUpdate\",\"status\":30}]");
    send_text(p, &o);
}

void ap_proto_check(ApProto *p, int32_t location) {
    char buf[96];
    ApOut o;
    if (location < 0 || location >= AP_LOCATIONS || ap_proto_checked(p, location))
        return;
    mark(p, location);
    if (p->state != AP_PROTO_READY)
        return;
    ap_out_init(&o, buf, sizeof buf);
    ap_out_raw(&o, "[{\"cmd\":\"LocationChecks\",\"locations\":[");
    ap_out_int(&o, AP_BASE_ID + location);
    ap_out_raw(&o, "]}]");
    send_text(p, &o);
}

void ap_proto_mark(ApProto *p, int32_t location) {
    if (location >= 0 && location < AP_LOCATIONS)
        mark(p, location);
}

void ap_proto_send_checks(ApProto *p) {
    if (p->state == AP_PROTO_READY)
        send_all_checks(p);
}

void ap_proto_goal(ApProto *p) {
    if (p->goal)
        return;
    p->goal = 1;
    if (p->state == AP_PROTO_READY)
        send_goal(p);
}

void ap_proto_death(ApProto *p, double now) {
    char buf[256];
    ApOut o;
    if (p->state != AP_PROTO_READY || !p->slotData.deathLink)
        return;
    snprintf(p->lastDeathTime, sizeof p->lastDeathTime, "%.3f", now);
    ap_out_init(&o, buf, sizeof buf);
    ap_out_raw(&o, "[{\"cmd\":\"Bounce\",\"tags\":[\"DeathLink\"],\"data\":{\"time\":");
    ap_out_raw(&o, p->lastDeathTime);
    ap_out_raw(&o, ",\"source\":");
    ap_out_string(&o, p->slot);
    ap_out_raw(&o, "}}]");
    send_text(p, &o);
}

int32_t ap_proto_count(const ApProto *p, int32_t item) {
    int32_t i, n = 0;
    for (i = 0; i < p->itemCount; i++)
        n += p->items[i] == AP_BASE_ID + item;
    return n;
}

static void send_connect(ApProto *p) {
    char buf[1024];
    ApOut o;
    ap_out_init(&o, buf, sizeof buf);
    ap_out_raw(&o, "[{\"cmd\":\"Connect\",\"password\":");
    ap_out_string(&o, p->password);
    ap_out_raw(&o, ",\"game\":");
    ap_out_string(&o, AP_GAME);
    ap_out_raw(&o, ",\"name\":");
    ap_out_string(&o, p->slot);
    ap_out_raw(&o, ",\"uuid\":");
    ap_out_string(&o, p->uuid);
    /* Items from every world, this one's included, and the starting items: the game holds no items of its own. */
    ap_out_raw(&o, ",\"version\":" VERSION_JSON ",\"items_handling\":7,\"tags\":[\"AP\"],\"slot_data\":true}]");
    send_text(p, &o);
}

static void on_room_info(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t seed = ap_json_get(d, cmd, "seed_name");
    char name[AP_NAME_MAX];
    if (p->state != AP_PROTO_WAIT_ROOM)
        return;
    if (ap_json_string(d, seed, name, sizeof name) < 0) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    memcpy(p->seed, name, sizeof name);
    if (p->expectSeed[0] && strcmp(p->expectSeed, name) != 0) {
        p->state = AP_PROTO_WRONG_SEED;
        return;
    }
    send_connect(p);
    p->state = AP_PROTO_WAIT_CONNECTED;
}

static void on_refused(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t errors = ap_json_get(d, cmd, "errors"), i, n;
    static const struct {
        const char *name;
        int bit;
    } kinds[] = {{"InvalidSlot", AP_REFUSED_SLOT},
                 {"InvalidGame", AP_REFUSED_GAME},
                 {"IncompatibleVersion", AP_REFUSED_VERSION},
                 {"InvalidPassword", AP_REFUSED_PASSWORD},
                 {"InvalidItemsHandling", AP_REFUSED_ITEMS}};
    p->state = AP_PROTO_REFUSED;
    p->refusal = 0;
    n = ap_json_is(d, errors, AP_JSON_ARRAY) ? d->nodes[errors].count : 0;
    for (i = 0; i < n && i < 16; i++) {
        int32_t e = ap_json_at(d, errors, i);
        size_t k;
        int known = 0;
        for (k = 0; k < sizeof kinds / sizeof kinds[0]; k++)
            if (ap_json_string_is(d, e, kinds[k].name)) {
                p->refusal |= kinds[k].bit;
                known = 1;
            }
        if (!known)
            p->refusal |= AP_REFUSED_OTHER;
    }
    if (!p->refusal)
        p->refusal = AP_REFUSED_OTHER;
}

/* A whole number from an object's key, in [lo, hi]. */
static int get_int(const ApJson *d, int32_t obj, const char *key, int64_t lo, int64_t hi, int64_t *out) {
    return ap_json_int(d, ap_json_get(d, obj, key), out) == 0 && *out >= lo && *out <= hi ? 0 : -1;
}

/* Marks the locations of a list. Ids outside this game's are ignored. */
static int mark_list(ApProto *p, const ApJson *d, int32_t list) {
    int32_t k, i, n;
    if (!ap_json_is(d, list, AP_JSON_ARRAY))
        return -1;
    n = d->nodes[list].count;
    for (k = d->nodes[list].child, i = 0; i < n && k >= 0 && k < d->used; i++, k = d->nodes[k].next) {
        int64_t id;
        if (ap_json_int(d, k, &id) == 0 && valid_location(id))
            mark(p, (int32_t)(id - AP_BASE_ID));
    }
    return 0;
}

static void on_connected(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t sd = ap_json_get(d, cmd, "slot_data");
    int64_t team, slot, crystals, doors, garibs, death, world, gatesOn = 0;
    ApSlotData s;
    char buf[160];
    ApOut o;
    if (p->state != AP_PROTO_WAIT_CONNECTED)
        return;
    if (get_int(d, cmd, "team", 0, 1 << 20, &team) < 0 || get_int(d, cmd, "slot", 1, 1 << 20, &slot) < 0
        || get_int(d, sd, "crystals_needed", 1, 7, &crystals) < 0 || get_int(d, sd, "door_keys", 0, 1, &doors) < 0
        || get_int(d, sd, "garibsanity", 0, 1, &garibs) < 0 || get_int(d, sd, "death_link", 0, 1, &death) < 0
        || get_int(d, sd, "starting_world", 0, 5, &world) < 0
        || mark_list(p, d, ap_json_get(d, cmd, "checked_locations")) < 0
        /* level_gates came with the in-level items: a seed made before them has none. */
        || (ap_json_get(d, sd, "level_gates") >= 0 && get_int(d, sd, "level_gates", 0, 1, &gatesOn) < 0)) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    s.crystalsNeeded = (int)crystals;
    s.doorKeys = (int)doors;
    s.garibsanity = (int)garibs;
    s.deathLink = (int)death;
    s.startingWorld = (int)world;
    s.levelGates = (int)gatesOn;
    p->slotData = s;
    p->team = (int)team;
    p->slotNumber = (int)slot;
    p->state = AP_PROTO_READY;
    if (s.deathLink) {
        ap_out_init(&o, buf, sizeof buf);
        ap_out_raw(&o, "[{\"cmd\":\"ConnectUpdate\",\"tags\":[\"AP\",\"DeathLink\"]}]");
        send_text(p, &o);
    }
    send_all_checks(p);
    if (p->goal)
        send_goal(p);
}

static void send_sync(ApProto *p) {
    char buf[64];
    ApOut o;
    ap_out_init(&o, buf, sizeof buf);
    ap_out_raw(&o, "[{\"cmd\":\"Sync\"}]");
    send_text(p, &o);
    send_all_checks(p);
}

static void on_items(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t list = ap_json_get(d, cmd, "items"), k, i, n;
    int64_t index;
    if (p->state != AP_PROTO_READY)
        return;
    if (get_int(d, cmd, "index", 0, AP_MAX_ITEMS, &index) < 0 || !ap_json_is(d, list, AP_JSON_ARRAY)) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    n = d->nodes[list].count;
    /* Index 0 is the whole list again. Any other index must be where the list ends now: if it isn't, the client
       asks for the whole list. */
    if (index != 0 && index != p->itemCount) {
        send_sync(p);
        return;
    }
    if (index + n > AP_MAX_ITEMS) {
        p->state = AP_PROTO_BROKEN;
        return;
    }
    /* Check every item before any is kept. */
    for (k = d->nodes[list].child, i = 0; i < n; i++, k = d->nodes[k].next) {
        int64_t id;
        if (k < 0 || k >= d->used || get_int(d, k, "item", -9007199254740991LL, 9007199254740991LL, &id) < 0) {
            p->state = AP_PROTO_BROKEN;
            return;
        }
    }
    p->itemCount = (int32_t)index;
    for (k = d->nodes[list].child, i = 0; i < n; i++, k = d->nodes[k].next) {
        int64_t id;
        get_int(d, k, "item", -9007199254740991LL, 9007199254740991LL, &id);
        /* Another game's id can't be one of ours: keep only ours, and a stand-in for the others. */
        p->items[p->itemCount++] = id >= AP_BASE_ID && id < AP_BASE_ID + 1000 ? (int32_t)id : -1;
    }
}

static void on_bounced(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t tags = ap_json_get(d, cmd, "tags"), data = ap_json_get(d, cmd, "data"), i, n, link = 0;
    int32_t time = ap_json_get(d, data, "time");
    if (p->state != AP_PROTO_READY || !p->slotData.deathLink || !ap_json_is(d, tags, AP_JSON_ARRAY))
        return;
    n = d->nodes[tags].count;
    for (i = 0; i < n && i < 16; i++)
        if (ap_json_string_is(d, ap_json_at(d, tags, i), "DeathLink"))
            link = 1;
    if (!link || !ap_json_is(d, time, AP_JSON_NUMBER))
        return;
    /* The server sends this client's own death back. Its time tells it apart. */
    if (p->lastDeathTime[0]) {
        char t[40];
        uint32_t len = d->nodes[time].len;
        if (len < sizeof t) {
            memcpy(t, d->text + d->nodes[time].start, len);
            t[len] = 0;
            if (fabs(strtod(t, NULL) - strtod(p->lastDeathTime, NULL)) < 0.0005)
                return;
        }
    }
    if (p->deathsIn < 1000)
        p->deathsIn++;
}

static void on_room_update(ApProto *p, const ApJson *d, int32_t cmd) {
    int32_t list = ap_json_get(d, cmd, "checked_locations");
    if (p->state == AP_PROTO_READY && list >= 0)
        mark_list(p, d, list);
}

int ap_proto_receive(ApProto *p, const char *text, size_t len) {
    ApJson d;
    ApJsonNode *nodes;
    int32_t k, i, n;
    if (len > MAX_MESSAGE || p->state == AP_PROTO_BROKEN)
        return -1;
    nodes = malloc(sizeof *nodes * (size_t)NODES_FOR(len));
    if (!nodes)
        return -1;
    if (ap_json_parse(&d, text, len, nodes, NODES_FOR(len)) < 0 || !ap_json_is(&d, 0, AP_JSON_ARRAY)) {
        free(nodes);
        return -1;
    }
    n = d.nodes[0].count;
    for (k = d.nodes[0].child, i = 0; i < n && k >= 0 && k < d.used; i++, k = d.nodes[k].next) {
        int32_t c = ap_json_get(&d, k, "cmd");
        if (ap_json_string_is(&d, c, "RoomInfo"))
            on_room_info(p, &d, k);
        else if (ap_json_string_is(&d, c, "ConnectionRefused"))
            on_refused(p, &d, k);
        else if (ap_json_string_is(&d, c, "Connected"))
            on_connected(p, &d, k);
        else if (ap_json_string_is(&d, c, "ReceivedItems"))
            on_items(p, &d, k);
        else if (ap_json_string_is(&d, c, "Bounced"))
            on_bounced(p, &d, k);
        else if (ap_json_string_is(&d, c, "RoomUpdate"))
            on_room_update(p, &d, k);
        /* PrintJSON, DataPackage, LocationInfo, InvalidPacket and the others need nothing. */
        if (p->state == AP_PROTO_BROKEN)
            break;
    }
    free(nodes);
    return 0;
}
