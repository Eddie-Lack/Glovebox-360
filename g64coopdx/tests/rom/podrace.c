/* The pack Glod (packs-extra/glod) with the real game, with the ROM.
 *
 * A host and its players run in one process over a simulated network that delays and loses messages, as in hoops.c.
 * The session starts in the Training course (level 9), the pack's start level.
 *   1. Two players race. Player 0 holds the throttle and weaves, rolls, slides, noses down and tries to boost. Player
 *      1 holds the throttle and turns in long arcs into the walls. The gloves are parked, the countdown ends, both
 *      pods move far, and at least one hits a wall.
 *   2. Sixteen players race the same way, each with its own pattern: the frame's limits with 16 pods.
 *   3. The mode off: the pack's script in another level (Atlantis 1). The mode's part of the hash stays 0.
 * In runs 1 and 2 no machine is told of a desync, every hash check of the host matches, and frames were run again.
 * Machine 0 draws views as the window program does, with the chase camera of each player's pod. Each view leaves
 * port_hash_ram as it found it.
 *
 * Usage: podrace ROM [RUN]. Without a ROM file it prints that it was skipped and exits with 0. make podrace runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"

int G64Level(void);
int G64LuaActive(void);
void G64SwapPlayer(int player);
int port_game_draw_view(void *tasks, int max);
unsigned int port_hash_ram(void);
unsigned int G64PodHash(void);
int G64PodPhase(void);
int G64PodState(int player, float *x, float *y, float *z, float *fx, float *fz, float *speed);
int G64PodView(int player, float eye[3], float look[3]);
int G64PodTestCount(int which);
int G64ArenaHudViews(void);
float G64PodTestDistance(int player);
int G64ForgeParked(int player);
void G64SetFirstPersonView(const float eye[3], const float look[3], const float up[3]);

enum { TRAINING = 9, ATLANTIS1 = 10 };
enum { PHASE_OFF, PHASE_WAIT, PHASE_GRID, PHASE_RACE };

#define MAXP 16
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 16384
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
static g64_iclient *player[MAXP];
static int ids[MAXP];
static int players;
static int failed;
static int startLevel = TRAINING;
static Engine *viewEngine;
static void *viewState;
static int viewsDrawn, viewsChecked, viewsKept, viewsPod, hudViews0;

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

/* Each player's driving. Every player holds the throttle. Player 0 weaves, rolls, slides and tries to boost: nose
   down, with a let-go of A and a press again every half second. The others turn in long arcs, each with its own period and side. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    in.buttons = 0x8000; /* A: throttle */
    if (p == 0) {
        uint32_t k = f % 240;
        in.x = (int8_t)(k < 80 ? -50 : k < 100 ? 70 : k < 140 ? -70 : k < 180 ? 30 : -30);
        if (k < 70)
            in.y = 80; /* nose down: the meter charges */
        if (k < 80 && (k % 10 == 8 || k % 10 == 9))
            in.buttons = 0; /* let go of A, then press it again: a boost once the meter is full */
        if (k >= 100 && k < 120)
            in.buttons |= 0x2000; /* Z: a slide */
        if (k >= 180 && k < 200)
            in.buttons |= 0x0002; /* C-left: a roll */
        if (k >= 200 && k < 215)
            in.buttons |= 0x0010; /* R: repair */
        if (k >= 220 && k < 230)
            in.buttons |= 0x4000; /* B: the air brake */
    } else {
        uint32_t period = 90 + (uint32_t)p * 17;
        int side = p & 1 ? 1 : -1;
        in.x = (int8_t)(((f / period) % 2 ? 55 : 10) * side);
        if ((f + (uint32_t)p * 7) % 150 < 20)
            in.y = 80;
    }
    return in;
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

static void run(int frames) {
    int p;
    while (frames-- > 0) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < players; p++)
            if (player[p])
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
        /* Machine 0 draws a view after each frame, with its pod's chase camera, as netplay.c does. */
        if (viewState && in_game(0)) {
            static uint64_t tasks[16 * 4];
            float eye[3], look[3];
            static const float up[3] = {0.0f, 1.0f, 0.0f};
            int checked = viewsDrawn % 8 == 0;
            unsigned before = checked ? port_hash_ram() : 0;
            engine_save(viewEngine, viewState);
            G64SwapPlayer(0);
            if (G64PodView(0, eye, look)) {
                G64SetFirstPersonView(eye, look, up);
                viewsPod++;
            }
            port_game_draw_view(tasks, 16);
            engine_load(viewEngine, viewState);
            viewsDrawn++;
            viewsChecked += checked;
            viewsKept += checked && port_hash_ram() == before;
        }
        in_game(0);
        /* POD_TRACE=1 prints machine 0's pods every 10 frames. */
        if (getenv("POD_TRACE") && now % 10 == 0 && G64PodPhase() == PHASE_RACE) {
            float x, y, z, fx, fz, sp;
            int k, st;
            printf("T %u", now);
            for (k = 0; k < players && k < 2; k++)
                if ((st = G64PodState(k, &x, &y, &z, &fx, &fz, &sp)) != 0)
                    printf("  %d:%d %.0f %.0f %.0f f%.2f,%.2f v%.1f", k, st, x, y, z, fx, fz, sp);
            printf("\n");
        }
    }
}

static uint8_t *withScript;

static int start(Engine *e, const void *boot, int n, const char *file) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    long size;
    unsigned members = n >= 32 ? 0xFFFFFFFFu : (1u << n) - 1;
    int p, ok = 1;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    withScript = calloc(1, romSize + (size_t)size);
    if (!withScript || fread(withScript + romSize, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
    fclose(f);
    memcpy(withScript, rom, romSize);
    engine_set_rom(e, withScript, romSize + (size_t)size);
    g64_instances_pack_script((unsigned)romSize, (unsigned)size);
    g64_instances_canvas(0, 0x600D5EEDu);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    viewsDrawn = viewsChecked = viewsKept = viewsPod = 0;
    hudViews0 = G64ArenaHudViews();
    players = n;
    host = g64_ihost_new_with(e, boot, n, members, none, startLevel, DEADLINE, host_send, NULL);
    for (p = 0; p < MAXP; p++) {
        ids[p] = p;
        player[p] = NULL;
        if (p < n) {
            player[p] = g64_iclient_new_with(e, boot, n, members, none, p, startLevel, WINDOW, DEADLINE,
                                             player_send, &ids[p]);
            ok &= player[p] != NULL;
        }
    }
    return host && ok;
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < MAXP; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    g64_instances_canvas(0, 0);
    engine_set_rom(e, rom, romSize);
    free(withScript);
    withScript = NULL;
}

static void clean(const char *what) {
    char text[240];
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < MAXP; p++)
        if (player[p]) {
            desyncs += g64_iclient_desyncs(player[p]);
            again += g64_iclient_rollback_frames(player[p]);
        }
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host));
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0 && again > 0,
          text);
    snprintf(text, sizeof text, "%s: port_hash_ram is as before the view after %d of the %d views checked", what,
             viewsKept, viewsChecked);
    check(viewsKept == viewsChecked && viewsChecked > 0, text);
}

/* Every machine's game is in the level, with the mode's part of the hash set (set 1) or 0 (set 0). */
static void hashed(const char *name, int level, int set) {
    char text[240];
    int p, ok = 1;
    for (p = 0; p < players; p++) {
        unsigned h;
        if (!player[p])
            continue;
        ok &= in_game(p) && G64LuaActive() && G64Level() == level;
        h = ok ? G64PodHash() : 1;
        ok &= set ? h != 0 : h == 0;
    }
    snprintf(text, sizeof text, "%s: every game is in level %d and holds the mode's part of the hash %s", name, level,
             set ? "set" : "at 0");
    check(ok, text);
}

/* A race of n players: the gloves parked, the countdown, then frames of racing. */
static void race(Engine *e, const void *boot, int n, int frames, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    float x0[MAXP], z0[MAXP], fx, fz, sp, y;
    float x = 0.0f, z = 0.0f;
    int p, parked = 1, moved = 0, wait;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    for (wait = 0; wait < 1200 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    snprintf(text, sizeof text, "%s: the race starts after the gloves are parked and the countdown", name);
    check(in_game(0) && G64PodPhase() == PHASE_RACE, text);
    for (p = 0; p < n; p++) {
        parked &= G64ForgeParked(p) != 0;
        if (!G64PodState(p, &x0[p], &y, &z0[p], &fx, &fz, &sp))
            parked = 0;
    }
    snprintf(text, sizeof text, "%s: every player's glove is parked, and every player has a pod", name);
    check(parked, text);
    run(frames);
    in_game(0);
    for (p = 0; p < n; p++) {
        if (G64PodState(p, &x, &y, &z, &fx, &fz, &sp) && G64PodTestDistance(p) > 5.0f * (float)frames)
            moved++;
        if (p < 4)
            printf("pod %d at %a %a %a, %.0f driven\n", p, x, y, z, G64PodTestDistance(p));
    }
    snprintf(text, sizeof text, "%s: %d of %d pods drove more than 5 units a frame on average", name, moved, n);
    check(moved == n, text);
    snprintf(text, sizeof text, "%s: %d frames raced, %d respawns, the hardest hit %d", name, G64PodTestCount(0),
             G64PodTestCount(1), G64PodTestCount(2));
    check(G64PodTestCount(0) >= frames - 20 && G64PodTestCount(2) > 0, text);
    snprintf(text, sizeof text, "%s: machine 0 drew %d views with its pod's camera", name, viewsPod);
    check(viewsPod > frames / 2, text);
    snprintf(text, sizeof text, "%s: the HUD is drawn in %d of the %d views with a pod", name,
             G64ArenaHudViews() - hudViews0, viewsPod);
    check(G64ArenaHudViews() - hudViews0 >= viewsPod - 1 && viewsPod > 0, text);
    /* Player 0 boosts, and the engines heat. A fire and its repair are in the physics' unit tests (make pod-unit): a
       boost on this small track ends at a wall long before an engine burns. */
    snprintf(text, sizeof text, "%s: %d boosts, the hottest engine at %d, %d engines caught fire, %d fires put out, %d "
             "explosions", name, G64PodTestCount(3), G64PodTestCount(7), G64PodTestCount(4), G64PodTestCount(5),
             G64PodTestCount(6));
    check(n > 2 || (G64PodTestCount(3) > 0 && G64PodTestCount(7) > 0), text);
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

static void mode_off(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    startLevel = ATLANTIS1;
    if (!start(e, boot, 2, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        return;
    }
    run(300);
    hashed("the mode off in another level", ATLANTIS1, 0);
    check(in_game(0) && G64PodPhase() == PHASE_OFF && !G64ForgeParked(0), "the mode off: no race, no glove parked");
    stop(e, rom, romSize);
    startLevel = TRAINING;
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    int which = argc > 2 ? atoi(argv[2]) : 0;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (podrace ROM)\n");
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
    viewState = malloc(engine_state_size(e));
    if (!boot || !viewState) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, boot);
    viewEngine = e;
    if (!which || which == 1)
        race(e, boot, 2, 1200, "two players");
    if (!which || which == 2)
        race(e, boot, 16, 400, "sixteen players");
    if (!which || which == 3)
        mode_off(e, boot);
    free(boot);
    free(viewState);
    engine_free(e);
    printf("%s\n", failed ? "FAIL" : "ok: all passed");
    return failed;
}
