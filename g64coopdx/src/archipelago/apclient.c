/* The Archipelago client in the program (apclient.h). */
#include "apclient.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#endif

#include "../../weemitt/src/port/u8file.h"
#include "apnet.h"
#include "approto.h"
#include "apsave.h"

/* The game's side (weemitt/src/game/g64ap.h), with the game's s32 and u32 as int and unsigned. */
typedef struct {
    int kind, value;
} G64ApEvent;
typedef struct {
    int doorKeys, garibsanity, crystalsNeeded, levelGates;
    unsigned moves;
    int ballForms, powerBall;
    signed char portalTo[6], slotTo[30], warpTo[12];
    int keepGaribs;
} G64ApMode;
typedef struct {
    unsigned worldKeys, doorKeys;
    int crystals, locateSpell;
    unsigned gates, moves, balls;
} G64ApItems;
void G64ApSetMode(const G64ApMode *mode);
void G64ApSetItems(const G64ApItems *items);
void G64ApSetGaribTaken(int bit, int number);
int G64ApGive(int kind);
int G64ApTakeEvent(G64ApEvent *out);
#define GIVE_LIFE 1
#define GIVE_HEALTH 2
#define GIVE_FROG 3
#define GIVE_STUN 4
#define GIVE_DEATH 5
#define EVENT_LOCATION 1
#define EVENT_DEATH 2
#define EVENT_GOAL 3

#define PATH_MAX_AP 1024
/* Game updates between writes of a changed save, and between tries to connect again. */
#define SAVE_EVERY 20
#define RETRY_FIRST 100
#define RETRY_MOST 600
#define NOTICES 32
#define NOTICE_SECONDS 4.0
#define NOTICE_FADE 0.3

static struct {
    int status, reason;
    char address[AP_SAVE_TEXT + 1];
    char slot[AP_NAME_MAX], password[AP_NAME_MAX], uuid[40];
    char folder[PATH_MAX_AP - 128];
    char savePath[PATH_MAX_AP], gameSave[PATH_MAX_AP];
    ApNet *net;
    ApProto proto;
    int protoUp;
    ApSave save;
    int loaded, dirty, sinceSave;
    int gameOn; /* the game has started (ap_client_game_start) */
    ApSlotData slotData; /* the first connection's, kept while a later one is away */
    /* Notices: the items shown so far, and the queue of texts. noticeAt is when the first one began, or 0. */
    int32_t itemsShown;
    char notices[NOTICES][80];
    int noticeHead, noticeCount;
    double noticeAt;
    int retryIn, retryWait;
    char seed[AP_NAME_MAX];
} c;

static double now_seconds(void) {
#ifdef _WIN32
    FILETIME ft;
    ULARGE_INTEGER t;
    GetSystemTimeAsFileTime(&ft);
    t.LowPart = ft.dwLowDateTime;
    t.HighPart = ft.dwHighDateTime;
    return (double)(t.QuadPart - 116444736000000000ULL) / 1e7;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + tv.tv_usec / 1e6;
#endif
}

/* A version 4 UUID from the clock and the address of the state: Archipelago only needs it to tell clients apart. */
static void make_uuid(char *out, size_t cap) {
    uint64_t a = (uint64_t)(now_seconds() * 1e6) ^ (uint64_t)(uintptr_t)&c, b = a * 6364136223846793005ULL + 1;
    snprintf(out, cap, "%08x-%04x-4%03x-8%03x-%012llx", (unsigned)(a >> 32), (unsigned)(a >> 16) & 0xFFFF,
             (unsigned)a & 0xFFF, (unsigned)(b >> 52) & 0xFFF, (unsigned long long)(b & 0xFFFFFFFFFFFFULL));
}

static int write_save(void) {
    uint8_t buf[AP_SAVE_MAX];
    char tmp[PATH_MAX_AP + 8];
    FILE *f;
    int n;
    if (!c.loaded)
        return 0;
    n = ap_save_write(&c.save, buf, sizeof buf);
    if (n < 0)
        return -1;
    snprintf(tmp, sizeof tmp, "%s.tmp", c.savePath);
    f = u8_fopen(tmp, "wb");
    if (!f)
        return -1;
    if (fwrite(buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        return -1;
    }
    if (fclose(f) != 0)
        return -1;
    return u8_replace(tmp, c.savePath) == 0 ? 0 : -1;
}

/* Loads the save for the room's seed, or starts one. Returns -1 when a save is there but damaged. */
static int load_save(void) {
    char name[96];
    uint8_t buf[AP_SAVE_MAX + 1];
    FILE *f;
    size_t n;
    if (ap_save_name(c.proto.seed, c.slot, name, sizeof name) < 0)
        return -1;
    u8_mkdir(c.folder);
    snprintf(c.savePath, sizeof c.savePath, "%s/%s.ap", c.folder, name);
    snprintf(c.gameSave, sizeof c.gameSave, "%s/%s.eep", c.folder, name);
    memset(&c.save, 0, sizeof c.save);
    f = u8_fopen(c.savePath, "rb");
    if (f) {
        n = fread(buf, 1, sizeof buf, f);
        fclose(f);
        if (ap_save_read(&c.save, buf, n) < 0 || strcmp(c.save.seed, c.proto.seed) != 0
            || strcmp(c.save.slot, c.slot) != 0)
            return -1;
    } else {
        snprintf(c.save.seed, sizeof c.save.seed, "%s", c.proto.seed);
        snprintf(c.save.slot, sizeof c.save.slot, "%s", c.slot);
    }
    memcpy(c.save.server, c.address, sizeof c.save.server);
    c.loaded = 1;
    c.dirty = 1;
    return 0;
}

/* The save's checks and goal go into a new connection's state: they are sent once it is ready. */
static void seed_proto(void) {
    int32_t i;
    for (i = 0; i < AP_LOCATIONS; i++)
        if (c.save.checked[i / 8] >> (i % 8) & 1)
            ap_proto_mark(&c.proto, i);
    ap_proto_send_checks(&c.proto);
    if (c.save.goal)
        ap_proto_goal(&c.proto);
}

static int connect_now(void) {
    if (ap_proto_init(&c.proto, c.slot, c.password, c.uuid, c.seed) < 0)
        return -1;
    c.protoUp = 1;
    if (c.loaded)
        seed_proto();
    c.net = ap_net_start(c.address);
    return c.net ? 0 : -1;
}

static void disconnect(void) {
    if (c.net)
        ap_net_stop(c.net);
    c.net = NULL;
    if (c.protoUp)
        ap_proto_free(&c.proto);
    c.protoUp = 0;
}

int ap_client_begin(const char *address, const char *slot, const char *password, const char *folder) {
    if (c.status != AP_CLIENT_OFF)
        return -1;
    memset(&c, 0, sizeof c);
    if (strlen(address) >= sizeof c.address || strlen(folder) >= sizeof c.folder || strlen(slot) >= sizeof c.slot
        || strlen(password) >= sizeof c.password) {
        c.status = AP_CLIENT_FAILED;
        c.reason = AP_REASON_ADDRESS;
        return 0;
    }
    snprintf(c.address, sizeof c.address, "%s", address);
    snprintf(c.slot, sizeof c.slot, "%s", slot);
    snprintf(c.password, sizeof c.password, "%s", password);
    snprintf(c.folder, sizeof c.folder, "%s", folder);
    make_uuid(c.uuid, sizeof c.uuid);
    c.status = AP_CLIENT_CONNECTING;
    if (connect_now() < 0) {
        c.status = AP_CLIENT_FAILED;
        c.reason = AP_REASON_CONNECT;
    }
    return 0;
}

static void fail(int reason) {
    c.status = AP_CLIENT_FAILED;
    c.reason = reason;
    disconnect();
}

static int reason_of_net(int err) {
    return err == AP_NET_ERR_ADDRESS ? AP_REASON_ADDRESS : err == AP_NET_ERR_TLS ? AP_REASON_TLS : AP_REASON_CONNECT;
}

static int reason_of_refusal(int r) {
    if (r & AP_REFUSED_PASSWORD)
        return AP_REASON_PASSWORD;
    if (r & AP_REFUSED_SLOT)
        return AP_REASON_SLOT;
    if (r & AP_REFUSED_GAME)
        return AP_REASON_GAME;
    if (r & AP_REFUSED_VERSION)
        return AP_REASON_VERSION;
    return AP_REASON_PROTOCOL;
}

/* A garib taken stays taken with linked warps, where a level's garibs may not all be in reach in one visit, and with
   Garibsanity, where a garib that comes back would look like one not yet sent. */
static int keep_garibs(void) {
    return c.slotData.warps[0] >= 0 || c.slotData.garibsanity;
}

/* The entrances for the game: 0 keeps the game's own, else 1 + the world or the level bit. */
static void set_entrances(G64ApMode *m) {
    int i;
    for (i = 0; i < 6; i++)
        m->portalTo[i] = (signed char)(c.slotData.portals[i] + 1);
    for (i = 0; i < 30; i++)
        m->slotTo[i] = (signed char)(c.slotData.entrances[i] + 1);
    for (i = 0; i < 12; i++)
        m->warpTo[i] = (signed char)(c.slotData.warps[i] + 1);
    m->keepGaribs = keep_garibs();
}

/* The garibs the run's save holds as taken, for the game. Call after G64ApSetMode, which forgets them. A garib's
   location is its level bit * 1000 + 100 + its number. */
static void give_taken_garibs(void) {
    int bit, n;
    if (!keep_garibs())
        return;
    for (bit = 0; bit < 30; bit++)
        for (n = 0; n < 128; n++) {
            int location = bit * 1000 + 100 + n;
            if (location < AP_LOCATIONS && ((c.save.checked[location / 8] >> (location % 8) & 1)
                                            || (c.protoUp && ap_proto_checked(&c.proto, location))))
                G64ApSetGaribTaken(bit, n);
        }
}

/* The items held, from the list received, for the game. */
static void give_items(void) {
    G64ApItems it;
    int w, k;
    memset(&it, 0, sizeof it);
    for (w = 0; w < 6; w++) {
        if (ap_proto_count(&c.proto, AP_ITEM_KEY_FIRST + w))
            it.worldKeys |= 1u << w;
        for (k = 0; k < 3; k++)
            if (ap_proto_count(&c.proto, AP_ITEM_DOOR_FIRST + w * 3 + k))
                it.doorKeys |= 1u << (w * 3 + k);
    }
    it.crystals = (int)ap_proto_count(&c.proto, AP_ITEM_CRYSTAL);
    it.locateSpell = ap_proto_count(&c.proto, AP_ITEM_SPELL) > 0;
    for (w = 0; w < AP_GATES; w++)
        if (ap_proto_count(&c.proto, AP_ITEM_GATE_FIRST + w))
            it.gates |= 1u << w;
    for (w = 0; w < AP_MOVES; w++)
        if (ap_proto_count(&c.proto, AP_ITEM_MOVE_FIRST + w))
            it.moves |= 1u << w;
    {
        /* The ball items' forms in the game's BallMode: Bowling 1, Bearing 3, Crystal 6, Power 2. */
        static const int forms[AP_BALLS] = {1, 3, 6, 2};
        for (w = 0; w < AP_BALLS; w++)
            if (ap_proto_count(&c.proto, AP_ITEM_BALL_FIRST + w))
                it.balls |= 1u << forms[w];
    }
    G64ApSetItems(&it);
    /* Items that act once, in the order received, from where the save says the game stopped. */
    while (c.save.itemsApplied < (uint32_t)c.proto.itemCount) {
        int32_t id = c.proto.items[c.save.itemsApplied] - AP_BASE_ID, give = 0;
        if (id == AP_ITEM_LIFE)
            give = GIVE_LIFE;
        else if (id == AP_ITEM_HEALTH)
            give = GIVE_HEALTH;
        else if (id == AP_ITEM_FROG)
            give = GIVE_FROG;
        else if (id == AP_ITEM_STUN)
            give = GIVE_STUN;
        if (give && !G64ApGive(give))
            break; /* the game's queue is full: the rest wait for the next update */
        c.save.itemsApplied++;
        c.dirty = 1;
    }
    while (c.proto.deathsIn > 0 && G64ApGive(GIVE_DEATH))
        c.proto.deathsIn--;
}

/* Queues a notice for each item that came since the last. */
static void queue_notices(void) {
    if (c.proto.itemCount < c.itemsShown)
        c.itemsShown = c.proto.itemCount;
    while (c.itemsShown < c.proto.itemCount) {
        int32_t i = c.itemsShown++;
        const char *item = ap_item_name(c.proto.items[i] - AP_BASE_ID);
        const char *from = c.proto.senders[i] != c.proto.slotNumber ? ap_proto_player(&c.proto, c.proto.senders[i])
                                                                     : NULL;
        char *text;
        if (!item)
            continue;
        if (c.noticeCount >= NOTICES) {
            /* A burst of items: the oldest notice gives way. */
            c.noticeHead = (c.noticeHead + 1) % NOTICES;
            c.noticeCount--;
            c.noticeAt = 0;
        }
        text = c.notices[(c.noticeHead + c.noticeCount) % NOTICES];
        if (from)
            snprintf(text, 80, "%s from %s", item, from);
        else
            snprintf(text, 80, "%s", item);
        c.noticeCount++;
    }
}

int ap_client_notice_waiting(void) {
    return c.noticeCount > 0;
}

int ap_client_notice(char *out, int size, float *alpha) {
    double now = now_seconds(), t;
    while (c.noticeCount > 0) {
        if (c.noticeAt == 0)
            c.noticeAt = now;
        t = now - c.noticeAt;
        if (t < NOTICE_SECONDS) {
            snprintf(out, (size_t)size, "%s", c.notices[c.noticeHead]);
            *alpha = (float)(t < NOTICE_FADE ? t / NOTICE_FADE
                             : t > NOTICE_SECONDS - NOTICE_FADE ? (NOTICE_SECONDS - t) / NOTICE_FADE : 1.0);
            return 1;
        }
        c.noticeHead = (c.noticeHead + 1) % NOTICES;
        c.noticeCount--;
        c.noticeAt = 0;
    }
    return 0;
}

static void take_events(void) {
    G64ApEvent e;
    while (G64ApTakeEvent(&e)) {
        if (e.kind == EVENT_LOCATION && e.value >= 0 && e.value < AP_LOCATIONS) {
            if (!(c.save.checked[e.value / 8] >> (e.value % 8) & 1)) {
                c.save.checked[e.value / 8] |= (uint8_t)(1u << (e.value % 8));
                c.dirty = 1;
            }
            if (c.protoUp)
                ap_proto_check(&c.proto, e.value);
        } else if (e.kind == EVENT_DEATH) {
            /* A death while the connection is away is not sent. */
            if (c.protoUp)
                ap_proto_death(&c.proto, now_seconds());
        } else if (e.kind == EVENT_GOAL) {
            if (!c.save.goal) {
                c.save.goal = 1;
                c.dirty = 1;
            }
            if (c.protoUp)
                ap_proto_goal(&c.proto);
        }
    }
}

void ap_client_frame(void) {
    char *msg;
    size_t len;
    if (c.status == AP_CLIENT_OFF || c.status == AP_CLIENT_FAILED)
        return;
    if (c.net) {
        while ((msg = ap_net_receive(c.net, &len)) != NULL) {
            ap_proto_receive(&c.proto, msg, len);
            free(msg);
        }
    }
    if (c.protoUp && c.proto.state == AP_PROTO_READY && c.status == AP_CLIENT_CONNECTING) {
        G64ApMode m;
        snprintf(c.seed, sizeof c.seed, "%s", c.proto.seed);
        if (load_save() < 0) {
            fail(AP_REASON_SAVE);
            return;
        }
        /* The checks the save holds from an earlier play go to the server now. */
        seed_proto();
        c.slotData = c.proto.slotData;
        m.doorKeys = c.slotData.doorKeys;
        m.garibsanity = c.slotData.garibsanity;
        m.crystalsNeeded = c.slotData.crystalsNeeded;
        m.levelGates = c.slotData.levelGates;
        m.moves = (unsigned)c.slotData.moves;
        m.ballForms = c.slotData.ballForms;
        m.powerBall = c.slotData.powerBall;
        set_entrances(&m);
        G64ApSetMode(&m);
        give_taken_garibs();
        c.status = AP_CLIENT_READY;
    } else if (c.protoUp && c.proto.state == AP_PROTO_READY && c.status == AP_CLIENT_AWAY) {
        c.status = AP_CLIENT_READY;
        c.retryWait = 0;
    }
    if (c.gameOn && (c.status == AP_CLIENT_READY || c.status == AP_CLIENT_AWAY || c.status == AP_CLIENT_GONE)) {
        take_events();
        /* A new connection's list of items is empty until it is ready: the game keeps the items it has. */
        if (c.protoUp && c.proto.state == AP_PROTO_READY) {
            give_items();
            queue_notices();
        }
    }
    /* What the protocol has to send. */
    if (c.protoUp && c.net) {
        while ((msg = ap_proto_take(&c.proto)) != NULL) {
            ap_net_send(c.net, msg);
            free(msg);
        }
    }
    /* A lost connection, or one that never got ready. */
    if (c.protoUp) {
        int st = c.proto.state;
        int netClosed = c.net && ap_net_state(c.net) == AP_NET_CLOSED;
        if (c.status == AP_CLIENT_CONNECTING) {
            if (st == AP_PROTO_REFUSED)
                fail(reason_of_refusal(c.proto.refusal));
            else if (st == AP_PROTO_BROKEN || st == AP_PROTO_WRONG_SEED)
                fail(AP_REASON_PROTOCOL);
            else if (netClosed)
                fail(reason_of_net(ap_net_error(c.net)));
            if (c.status == AP_CLIENT_FAILED)
                return;
        } else if (st == AP_PROTO_REFUSED || st == AP_PROTO_WRONG_SEED) {
            /* The room no longer takes this run: another seed at the address, or a slot or password that changed.
               Connecting again would get the same answer. */
            disconnect();
            c.status = AP_CLIENT_GONE;
        } else if (netClosed || st == AP_PROTO_BROKEN) {
            disconnect();
            c.status = AP_CLIENT_AWAY;
            c.retryWait = c.retryWait ? (c.retryWait * 2 > RETRY_MOST ? RETRY_MOST : c.retryWait * 2) : RETRY_FIRST;
            c.retryIn = c.retryWait;
        }
    } else if (c.status == AP_CLIENT_AWAY && --c.retryIn <= 0) {
        connect_now();
    }
    if (c.dirty && ++c.sinceSave >= SAVE_EVERY) {
        if (write_save() == 0)
            c.dirty = 0;
        c.sinceSave = 0;
    }
}

void ap_client_game_start(void) {
    G64ApMode m;
    if (c.status != AP_CLIENT_READY && c.status != AP_CLIENT_AWAY && c.status != AP_CLIENT_GONE)
        return;
    m.doorKeys = c.slotData.doorKeys;
    m.garibsanity = c.slotData.garibsanity;
    m.crystalsNeeded = c.slotData.crystalsNeeded;
    m.levelGates = c.slotData.levelGates;
    m.moves = (unsigned)c.slotData.moves;
    m.ballForms = c.slotData.ballForms;
    m.powerBall = c.slotData.powerBall;
    set_entrances(&m);
    G64ApSetMode(&m);
    give_taken_garibs();
    c.gameOn = 1;
    /* The items held at the start show no notice: only the ones that come during play. */
    c.itemsShown = c.protoUp ? c.proto.itemCount : 0;
    if (c.protoUp && c.proto.state == AP_PROTO_READY)
        give_items();
}

int ap_client_status(void) {
    return c.status;
}

int ap_client_reason(void) {
    return c.reason;
}

const char *ap_client_game_save(void) {
    return c.loaded ? c.gameSave : NULL;
}

void ap_client_end(void) {
    if (c.status == AP_CLIENT_OFF)
        return;
    if (c.gameOn)
        take_events();
    write_save();
    disconnect();
    G64ApSetMode(NULL);
    memset(&c, 0, sizeof c);
}

int ap_client_address_ok(const char *address) {
    char host[256];
    int port, scheme;
    return address != NULL && ap_net_parse(address, host, sizeof host, &port, &scheme) == 0;
}
