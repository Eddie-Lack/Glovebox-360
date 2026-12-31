/* The D-pad's speed under the free camera (src/rollback/push.h), online, with the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages. Both stand at the
 * start of Atlantis 1 and hold the same input from frame 400. Each run turns their free cameras by a fixed angle from
 * the game's camera, as the mouse does. The glove's speed in its first three moving frames must be the N64's for that
 * input: the values below were read from the ROM in an emulator, at the same place. The game's own camera gives them
 * too. A turned input is rounded to whole numbers, which changes the speed by less than 1%.
 *   - The D-pad, one direction and two, with the game's camera and with the free camera at six angles, for the player
 *     in the game's globals and for the other one.
 *   - The stick keeps its own speed.
 *   - MIRROR WORLD turns the D-pad round and keeps its strength.
 *   - No player is told of a desync, and every hash check passes.
 * make dpad runs it on Linux and under Wine and compares the outputs.
 *
 * Usage: dpad ROM. Without a ROM file it prints that it was skipped and exits with 0. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/freecam.h"
#include "../../src/client/instances.h"
#include "../../weemitt/src/game/g64customdef.h"
#include "../../weemitt/src/game/g64practice.h"

typedef struct {
    int level, frame, player, type;
} G64TestExit;
extern G64TestExit g64TestExits[8];
int G64ViewCamera(float pos[3], float target[3]);
void G64SwapPlayer(int player);

enum { ATLANTIS1 = 10, TWO = 2, START = 400, MOVING = 3, LATENCY = 2, LOSS = 30, DEADLINE = 4, WINDOW = 32 };
#define MAX_PACKETS 2048
#define PI_F 3.14159265f

typedef struct {
    uint32_t at;
    int to, from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count, failed, ids[TWO] = {0, 1};
static uint32_t now, rng = 4321;
static g64_ihost *host;
static g64_iclient *player[TWO];

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static void queue(int from, int to, const uint8_t *data, size_t len) {
    packet *p;
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    if ((int)(rng % 1000) < LOSS || count >= MAX_PACKETS || len > sizeof packets[0].data)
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
        if (p->at > now)
            packets[kept++] = *p;
        else if (p->to < 0)
            g64_ihost_receive(host, p->from, p->data, p->len);
        else
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

/* One run: both players hold the input from frame START. Writes the speeds of each glove's first moving frames. */
static void run(Engine *e, void *boot, uint16_t buttons, int8_t y, int freeOn, float turn, float speed[TWO][MOVING]) {
    uint32_t none[16][2];
    g64_freecam fc[TWO];
    void *view = malloc(engine_state_size(e));
    int p, moving[TWO] = {0, 0};
    char what[160];
    memset(none, 0, sizeof none);
    memset(fc, 0, sizeof fc);
    memset(speed, 0, sizeof(float) * TWO * MOVING);
    engine_load(e, boot);
    count = 0;
    host = g64_ihost_new_with(e, boot, TWO, 3u, none, ATLANTIS1, DEADLINE, host_send, NULL);
    for (p = 0; p < TWO; p++) {
        player[p] = g64_iclient_new_with(e, boot, TWO, 3u, none, p, ATLANTIS1, WINDOW, DEADLINE, player_send, &ids[p]);
        fc[p].on = freeOn;
    }
    for (now = 0; now < START + 12; now++) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < TWO; p++) {
            rb_input in;
            rb_engine_game *g;
            memset(&in, 0, sizeof in);
            in.present = 1;
            if (now >= START) {
                in.buttons = buttons;
                in.y = y;
            } else if (now < START - 60 && now % 30 == 0) {
                in.buttons = 0x8000; /* A closes the level's opening tip. */
            }
            fc[p].yaw = fc[p].gameYaw - turn;
            g64_freecam_input(&fc[p], &in.buttons, &in.x, &in.y);
            g64_iclient_step(player[p], in);
            g = g64_iclient_game(player[p]);
            if (g) {
                float game[3], target[3], at[3], v;
                G64Inspect s;
                rb_engine_game_enter(g);
                engine_save(e, view);
                G64SwapPlayer(p);
                g64_freecam_view(&fc[p], game, target, G64ViewCamera(game, target), 1, at);
                G64PracticeInspect(&s);
                engine_load(e, view);
                v = hypotf(s.glove.vel[0], s.glove.vel[2]);
                if (now >= START && moving[p] < MOVING && v > 0.5f)
                    speed[p][moving[p]++] = v;
            }
        }
    }
    snprintf(what, sizeof what, "%u desyncs, %u hash mismatches",
             g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]), g64_ihost_hash_mismatches(host));
    if (g64_iclient_desyncs(player[0]) || g64_iclient_desyncs(player[1]) || g64_ihost_hash_mismatches(host) ||
        g64_ihost_hash_matches(host) < 20)
        check(0, what);
    for (p = 0; p < TWO; p++)
        g64_iclient_free(player[p]);
    g64_ihost_free(host);
    free(view);
}

/* The speeds in the ROM, at the start of Atlantis 1: the first three moving frames of a glove. */
static const float padOne[MOVING] = {2.1944f, 3.5111f, 4.3010f};
static const float padTwo[MOVING] = {3.1034f, 4.9654f, 6.0819f};
static const float fullStick[MOVING] = {2.0555f, 3.2889f, 4.0288f};

static void speeds(Engine *e, void *boot, const char *name, uint16_t buttons, int8_t y, int freeOn, int degrees,
                   const float want[MOVING], float most) {
    float v[TWO][MOVING];
    char what[200];
    int p, i;
    run(e, boot, buttons, y, freeOn, (float)degrees * PI_F / 180.0f, v);
    for (p = 0; p < TWO; p++) {
        int ok = 1;
        for (i = 0; i < MOVING; i++)
            ok &= fabsf(v[p][i] / want[i] - 1.0f) <= most;
        if (freeOn)
            snprintf(what, sizeof what, "%s, free camera at %d degrees, player %d: %.3f %.3f %.3f", name, degrees, p,
                     v[p][0], v[p][1], v[p][2]);
        else
            snprintf(what, sizeof what, "%s, the game's camera, player %d: %.3f %.3f %.3f", name, p, v[p][0], v[p][1],
                     v[p][2]);
        check(ok, what);
    }
}

int main(int argc, char **argv) {
    static const int angles[6] = {0, 15, 30, 45, 100, 200};
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    int i;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (dpad ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    e = engine_create(argv[1], &opt, err, sizeof err);
    boot = e ? malloc(engine_state_size(e)) : NULL;
    if (!boot) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    for (i = 0; i < 8; i++)
        g64TestExits[i] = (G64TestExit){-1, 0, 0, 0};
    engine_save(e, boot);
    speeds(e, boot, "D-pad up", 0x0800, 0, 0, 0, padOne, 0.0005f);
    speeds(e, boot, "D-pad up and right", 0x0900, 0, 0, 0, padTwo, 0.0005f);
    speeds(e, boot, "full stick", 0, 80, 0, 0, fullStick, 0.0005f);
    for (i = 0; i < 6; i++) {
        speeds(e, boot, "D-pad up", 0x0800, 0, 1, angles[i], padOne, 0.01f);
        speeds(e, boot, "D-pad up and right", 0x0900, 0, 1, angles[i], padTwo, 0.01f);
    }
    speeds(e, boot, "full stick", 0, 80, 1, 0, fullStick, 0.0005f);
    {
        short custom[G64C_COUNT];
        g64_custom_defaults(custom);
        custom[G64C_MIRROR] = 1;
        g64_instances_custom(custom);
        speeds(e, boot, "MIRROR WORLD, D-pad up", 0x0800, 0, 1, 30, padOne, 0.01f);
        speeds(e, boot, "MIRROR WORLD, D-pad up and right", 0x0900, 0, 1, 30, padTwo, 0.01f);
    }
    printf("%s the D-pad has its speed under the free camera\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
