/* The map scaler of the online game with the real game (src/client/scale.h, weemitt's g64scale.h), with the ROM.
 *
 * A host and its players run in one process over a simulated network that delays and loses messages, as in
 * cheats.c. The test:
 *   - a player who isn't the host asks for a scale, by a request and by a forged message: nothing changes;
 *   - the host asks for 2/1/2: every machine restarts the level at that scale, in one instance, and the glove starts
 *     twice as far out on x and z, at the same height;
 *   - a player who joins late comes into the scaled level;
 *   - the players play; the same scale again is "unchanged";
 *   - the host lets everyone use the cheats: another player's request now works;
 *   - a reset (100/100/100) brings back the level as its file has it;
 *   - the hub at 2/1/2; a level that starts after the scale has it; with players in two levels, both start again;
 *   - the level editor and a host without cheats refuse every request;
 *   - no machine is told of a desync, and every hash check of the host matches;
 *   - the control: a scale that one machine alone has gives hash mismatches.
 *
 * Usage: scale ROM. Without a ROM file it prints that it was skipped and exits with 0. make scale runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/cheats.h"
#include "../../src/client/instances.h"
#include "../../src/client/scale.h"

int G64Level(void);
int G64LevelUnplayable(void);
int G64HasPlayer(int player);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64ScaleGet(int axis);
void G64SetScale(int x, int y, int z);

enum { ATLANTIS1 = 10, PIRATES1 = 20, HUB3 = 2 };

#define PLAYERS 4
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 13579;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static int ids[PLAYERS];
static int failed, still;

static uint32_t rnd(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void queue(int from, int to, const uint8_t *data, size_t len) {
    packet *p;
    if ((int)(rnd() % 1000) < LOSS || count >= MAX_PACKETS || len > sizeof p->data)
        return;
    p = &packets[count++];
    p->at = now + LATENCY;
    p->to = to;
    p->from = from;
    p->len = len;
    memcpy(p->data, data, len);
}

static void host_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user;
    queue(-1, to, data, len);
}

static void player_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)to;
    queue(*(int *)user, -1, data, len);
}

static void deliver(void) {
    int i, kept = 0;
    for (i = 0; i < count; i++) {
        packet *p = &packets[i];
        if (p->at > now) {
            packets[kept++] = *p;
            continue;
        }
        if (p->to < 0)
            g64_ihost_receive(host, p->from, p->data, p->len);
        else if (player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* A player's controller: A presses at first, then a walk that changes every 40 frames. With still set, nobody
   presses anything. */
static rb_input controller(int p, uint32_t f) {
    static const signed char dirs[4][2] = {{0, 60}, {60, 0}, {0, -60}, {-60, 0}};
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (still)
        return in;
    if (f < 200) {
        in.buttons = f % 30 == 0 ? 0x8000 : 0;
    } else {
        in.x = dirs[(f / 40 + (uint32_t)p) % 4][0];
        in.y = dirs[(f / 40 + (uint32_t)p) % 4][1];
    }
    return in;
}

static void frame(void) {
    int p;
    deliver();
    g64_ihost_tick(host);
    for (p = 0; p < PLAYERS; p++)
        if (player[p])
            g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
    now++;
}

static void run(int frames) {
    while (frames-- > 0)
        frame();
}

static void start(Engine *e, const void *boot, int players, unsigned members, int level) {
    uint32_t none[16][2];
    int p;
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    still = 0;
    host = g64_ihost_new_with(e, boot, players, members, none, level, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = NULL;
        if (p < players && (members >> p) & 1)
            player[p] = g64_iclient_new_with(e, boot, players, members, none, p, level, WINDOW, DEADLINE, player_send,
                                             &ids[p]);
    }
}

static void join(Engine *e, const void *boot, int p, unsigned members, int level) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    player[p] = g64_iclient_new_with(e, boot, PLAYERS, members, none, p, level, WINDOW, DEADLINE, player_send, &ids[p]);
}

static void stop(void) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

/* 1 when machine p's game has scale x/y/z. */
static int scaled(int p, int x, int y, int z) {
    return in_game(p) && G64ScaleGet(0) == x && G64ScaleGet(1) == y && G64ScaleGet(2) == z;
}

/* Asks for a scale from player p and runs until the host answers, every player has a game at the session's scale
   and the host has one instance. Returns the answer, or -1 when none came. */
static int ask(int p, int x, int y, int z) {
    uint16_t s[3] = {(uint16_t)x, (uint16_t)y, (uint16_t)z}, want[3];
    int n, q, r = -1, busy = 1;
    g64_iclient_scale(player[p], s);
    for (n = 0; n < 3000 && busy; n++) {
        frame();
        if (r < 0)
            r = g64_iclient_scale_result(player[p]);
        g64_ihost_scale_get(host, want);
        busy = r < 0 || g64_ihost_instances(host) != 1;
        for (q = 0; q < PLAYERS; q++)
            busy |= player[q] && (g64_iclient_moving(player[q]) || !scaled(q, want[0], want[1], want[2]));
    }
    run(40);
    return r;
}

static void clean(int n, const char *what) {
    char text[200];
    int p;
    unsigned desyncs = 0;
    for (p = 0; p < n; p++)
        if (player[p])
            desyncs += g64_iclient_desyncs(player[p]);
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host));
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
}

/* Machine p's glove p, some frames after the level's start with nobody pressing anything. */
static int position(int p, float at[3]) { return in_game(p) && G64PlayerPosition(p, &at[0], &at[1], &at[2]); }

static void scale(Engine *e, const void *boot) {
    char text[240];
    uint8_t forged[G64_SCALE_MSG_SIZE];
    g64_scale_msg m;
    uint16_t s[3];
    float one[3] = {0}, two[3] = {0};
    int r, ok;

    start(e, boot, PLAYERS, 3u, ATLANTIS1);
    still = 1;
    run(300);

    /* A player who isn't the host: a request, and a forged message. */
    r = ask(1, 200, 100, 200);
    m.number = 200, m.s[0] = 300, m.s[1] = 300, m.s[2] = 300;
    g64_ihost_receive(host, 1, forged, g64_write_scale(forged, &m));
    run(100);
    g64_ihost_scale_get(host, s);
    check(r == G64_SCALE_REFUSED && s[0] == 100 && s[1] == 100 && s[2] == 100 && scaled(0, 100, 100, 100) &&
              scaled(1, 100, 100, 100) && g64_ihost_level_of(host, 0) == ATLANTIS1,
          "a player who isn't the host changes nothing: by a request, by a forged message");
    m.number = 1;
    check(g64_ihost_scale(host, 1, m.s) == G64_SCALE_REFUSED && g64_ihost_scale(host, 4, m.s) == G64_SCALE_REFUSED &&
              g64_ihost_scale(host, -1, m.s) == G64_SCALE_REFUSED,
          "the host refuses a player who may not, and a player number that is none");
    /* Values out of range are clamped on receipt. A request of the wrong size or with number 0 is malformed. */
    forged[2] = 0, forged[3] = 0, forged[4] = 0xFF, forged[5] = 0xFF;
    ok = g64_parse_scale(forged, sizeof forged, &m) == 0 && m.s[0] == G64_SCALE_LO && m.s[1] == G64_SCALE_HI;
    ok &= g64_ihost_receive(host, 0, forged, sizeof forged - 1) == -1;
    forged[1] = 0;
    ok &= g64_ihost_receive(host, 0, forged, sizeof forged) == -1;
    check(ok, "a value out of range is clamped on receipt; a request of the wrong size or number 0 is malformed");

    /* The host scales the level. */
    ok = position(0, one);
    r = ask(0, 200, 100, 200);
    run(260);
    ok = ok && position(0, two);
    snprintf(text, sizeof text,
             "the host's 2/1/2 restarts the level at that scale on both machines, in one instance; the glove starts at "
             "%.0f %.0f %.0f, at scale 1 at %.0f %.0f %.0f",
             two[0], two[1], two[2], one[0], one[1], one[2]);
    check(r == G64_SCALE_DONE && scaled(0, 200, 100, 200) && scaled(1, 200, 100, 200) && ok &&
              g64_ihost_level_of(host, 0) == ATLANTIS1 && g64_ihost_level_of(host, 1) == ATLANTIS1 &&
              in_game(1) && G64Level() == ATLANTIS1 && G64HasPlayer(0) && G64HasPlayer(1) &&
              fabsf(two[0] - 2 * one[0]) < 8 && fabsf(two[2] - 2 * one[2]) < 8 && fabsf(two[1] - one[1]) < 8,
          text);

    /* A late joiner. */
    still = 0;
    join(e, boot, 2, 3u, ATLANTIS1);
    r = ask(0, 200, 100, 200);
    run(200);
    check(r == G64_SCALE_SAME && g64_ihost_level_of(host, 2) == ATLANTIS1 && g64_ihost_instances(host) == 1 &&
              scaled(2, 200, 100, 200) && G64HasPlayer(2),
          "a player who joins later comes into the scaled level; the same scale again is unchanged");
    run(400);
    clean(3, "the scaled level, played by three players");

    /* The host lets everyone use the cheats: another player's request now works. */
    if (g64_iclient_cheat(player[0], G64_CHEAT_OPEN, -1, 1, 0) == 0)
        run(200);
    r = ask(2, 150, 50, 300);
    check(r == G64_SCALE_DONE && scaled(0, 150, 50, 300) && scaled(1, 150, 50, 300) && scaled(2, 150, 50, 300),
          "once the host lets everyone, another player's request works: 1.5/0.5/3 on every machine");
    run(300);
    clean(3, "at 1.5/0.5/3");

    /* The reset. */
    still = 1;
    r = ask(1, 100, 100, 100);
    run(260);
    ok = position(0, two);
    check(r == G64_SCALE_DONE && scaled(0, 100, 100, 100) && scaled(1, 100, 100, 100) && scaled(2, 100, 100, 100) &&
              ok && fabsf(two[0] - one[0]) < 1 && fabsf(two[2] - one[2]) < 1,
          "the reset brings back the level as its file has it, on every machine");
    clean(3, "after the reset");
    stop();
}

/* Runs until no player moves and each has a game at scale x/y/z, at most 3000 frames. Then 40 more. */
static int wait_scaled(int x, int y, int z) {
    int n, q, busy = 1;
    for (n = 0; n < 3000 && busy; n++) {
        frame();
        busy = 0;
        for (q = 0; q < PLAYERS; q++)
            busy |= player[q] && (g64_iclient_moving(player[q]) || g64_iclient_cheat_busy(player[q]) ||
                                  !scaled(q, x, y, z));
    }
    run(40);
    return !busy;
}

/* The hub, where an online game starts; a level that starts after the scale; and two instances at once. */
static void hub_and_levels(Engine *e, const void *boot) {
    uint16_t s[3] = {100, 150, 100};
    float at[3] = {0};
    int r, n, ok;
    start(e, boot, PLAYERS, 3u, HUB3);
    run(300);
    r = ask(0, 200, 100, 200);
    ok = position(0, at) && fabsf(at[0]) < 30000 && fabsf(at[2]) < 30000;
    check(r == G64_SCALE_DONE && scaled(0, 200, 100, 200) && scaled(1, 200, 100, 200) && ok &&
              g64_ihost_level_of(host, 0) == HUB3 && g64_ihost_level_of(host, 1) == HUB3 &&
              g64_ihost_instances(host) == 1 && in_game(1) && G64Level() == HUB3 && !G64LevelUnplayable(),
          "the hub at 2/1/2: the same stage, one instance, playable");
    run(300);
    clean(2, "the hub at 2/1/2");
    /* A level that starts after the scale has it. */
    g64_iclient_cheat(player[0], G64_CHEAT_SEND, 1, PIRATES1, 0);
    ok = wait_scaled(200, 100, 200);
    check(ok && g64_ihost_level_of(host, 1) == PIRATES1 && g64_ihost_instances(host) == 2 && in_game(1) &&
              G64Level() == PIRATES1 && !G64LevelUnplayable(),
          "a player sent to another level after the scale finds it at 2/1/2");
    /* Two instances: both start again at the new scale. */
    g64_iclient_scale(player[0], s);
    for (n = 0, r = -1; n < 400 && r < 0; n++) {
        frame();
        r = g64_iclient_scale_result(player[0]);
    }
    ok = wait_scaled(100, 150, 100);
    check(r == G64_SCALE_DONE && ok && g64_ihost_level_of(host, 0) == HUB3 && g64_ihost_level_of(host, 1) == PIRATES1 &&
              g64_ihost_instances(host) == 2,
          "with players in two levels, both levels start again at 1/1.5/1");
    run(300);
    clean(2, "two levels at 1/1.5/1");
    stop();
}

/* The level editor and a host without cheats refuse every request, also the host's own. */
static void refused(Engine *e, const void *boot, int editor) {
    char text[120];
    int r;
    start(e, boot, 2, 3u, ATLANTIS1);
    if (editor)
        g64_ihost_set_edit(host, 1);
    else
        g64_ihost_set_cheats(host, 0);
    run(300);
    r = ask(0, 200, 200, 200);
    snprintf(text, sizeof text, "%s refuses the host's own request", editor ? "the level editor" : "a host without cheats");
    check(r == G64_SCALE_REFUSED && scaled(0, 100, 100, 100) && scaled(1, 100, 100, 100), text);
    stop();
}

/* The control: a scale that one machine alone has must show as hash mismatches. */
static void control(Engine *e, const void *boot) {
    char text[200];
    uint32_t before;
    start(e, boot, 2, 3u, ATLANTIS1);
    run(300);
    still = 1;
    run(100);
    before = g64_ihost_hash_mismatches(host);
    if (in_game(1))
        G64SetScale(200, 100, 200);
    run(100);
    snprintf(text, sizeof text, "the control: a scale on one machine alone gives hash mismatches (%u before, %u after)",
             before, g64_ihost_hash_mismatches(host));
    check(before == 0 && g64_ihost_hash_mismatches(host) > 0, text);
    stop();
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (scale ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    e = engine_create(argv[1], &opt, err, sizeof err);
    if (!e) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(e));
    if (!boot) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, boot);
    scale(e, boot);
    hub_and_levels(e, boot);
    refused(e, boot, 1);
    refused(e, boot, 0);
    control(e, boot);
    printf("%s the map scaler keeps the game the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
