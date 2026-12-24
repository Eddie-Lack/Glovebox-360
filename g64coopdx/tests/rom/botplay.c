/* The players that the computer plays (weemitt's g64bots.c) with the real game, with the ROM.
 *
 * A host and four players run in one process over a simulated network that delays and loses messages, as in rules.c,
 * in Atlantis 1. The computer plays players 0 to 2. Player 3 has a controller of its own. The test's script steers
 * the bots:
 *   - game.bot tells the bots from the player.
 *   - Bot 0 walks to a place 150 to the side of its start (game.walk). It gets there.
 *   - Bot 1 presses A for three frames and nothing else (game.press). It jumps and stays where it stood.
 *   - Bot 2 gets no controller from the script. It wanders.
 *   - Player 3 holds its stick forward. The game takes it, and game.press does nothing for it.
 *   - game.aim sets bot 0's view, and game.look reads it.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: botplay ROM. Without a ROM file it prints that it was skipped and exits with 0. make botplay runs it on
 * Linux and under Wine and compares the outputs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"

double G64LuaGlobal(const char *name);
int G64PlayerPosition(int p, float *x, float *y, float *z);

enum { ATLANTIS1 = 10 };

#define PLAYERS 4
#define BOTS 0x7u
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define QUIET 300
#define FRAMES 520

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
static int failed;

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
        else if (p->to < PLAYERS && player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* Every machine sends a stick that changes, the bots' machines too: the game must not take theirs. Player 3 holds
   its stick forward after the level's opening. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 3)
        in.y = (int8_t)(f >= QUIET ? 80 : 0);
    else
        in.x = (int8_t)((f / 13) % 2 ? 80 : -80);
    return in;
}

static const char script[] =
    "testBots, testPress3, testYaw, testPitch = 0, 0, 0, 0\n"
    "testWalk, testJump, testStay, testWander, testOwn = 0, 0, 0, 0, 0\n"
    "local from = {}\n"
    "local function gone(p)\n"
    "  local x, y, z = game.pos(p)\n"
    "  if not x or not from[p] then return 0, 0 end\n"
    "  return math.sqrt((x - from[p][1]) ^ 2 + (z - from[p][3]) ^ 2), y - from[p][2]\n"
    "end\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  testBots = 0\n"
    "  for p = 0, 3 do if game.bot(p) then testBots = testBots + 2 ^ p end end\n"
    "  if f < 300 then\n"
    "    for p = 0, 2 do game.press(p) end\n"
    "    return\n"
    "  end\n"
    "  if f == 300 then\n"
    "    for p = 0, 3 do from[p] = {game.pos(p)} end\n"
    "    game.aim(0, 1, 0.5)\n"
    "  end\n"
    "  local yaw, pitch = game.look(0)\n"
    "  if yaw then testYaw, testPitch = yaw, pitch end\n"
    "  local x, y, z = game.pos(0)\n"
    "  local tx, tz = from[0][1] + 150, from[0][3]\n"
    "  if math.sqrt((x - tx) ^ 2 + (z - tz) ^ 2) > 15 then game.walk(0, tx, tz) else game.press(0) end\n"
    "  testWalk = math.sqrt((x - tx) ^ 2 + (z - tz) ^ 2)\n"
    "  game.press(1, f < 303 and 0x8000 or 0)\n"
    "  local d, up = gone(1)\n"
    "  if up > testJump then testJump = up end\n"
    "  if d > testStay then testStay = d end\n"
    "  d = gone(2)\n"
    "  if d > testWander then testWander = d end\n"
    "  if game.press(3, 0x8000) then testPress3 = 1 end\n"
    "  d = gone(3)\n"
    "  if d > testOwn then testOwn = d end\n"
    "end\n";

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256], text[300];
    void *boot;
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *baseRom;
    uint8_t *withScript;
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p, f, ok = 1;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (botplay ROM)\n");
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
    baseRom = engine_rom(e, &romSize);
    withScript = malloc(romSize + sizeof script);
    if (!boot || !withScript) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, boot);
    memcpy(withScript, baseRom, romSize);
    memcpy(withScript + romSize, script, sizeof script - 1);
    engine_set_rom(e, withScript, romSize + sizeof script - 1);
    g64_instances_pack_script((unsigned)romSize, (unsigned)(sizeof script - 1));
    g64_instances_bots(BOTS);
    memset(none, 0, sizeof none);
    host = g64_ihost_new_with(e, boot, PLAYERS, (1u << PLAYERS) - 1, none, ATLANTIS1, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, PLAYERS, (1u << PLAYERS) - 1, none, p, ATLANTIS1, WINDOW, DEADLINE,
                                         player_send, &ids[p]);
        ok &= player[p] != NULL;
    }
    if (!host || !ok) {
        printf("FAIL the game did not start\n");
        return 1;
    }
    for (f = 0; f < FRAMES; f++) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < PLAYERS; p++)
            g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
    }
    /* Each machine's own game says the same. */
    for (p = 0; p < PLAYERS; p++) {
        float x = 0, y = 0, z = 0;
        if (!in_game(p)) {
            check(0, "a machine has its game");
            continue;
        }
        G64PlayerPosition(0, &x, &y, &z);
        snprintf(text, sizeof text,
                 "machine %d: bots %d, bot 0 is %.0f from its place, bot 1 jumped %.0f and moved %.0f, bot 2 wandered "
                 "%.0f, player 3 walked %.0f, game.press for player 3: %d, bot 0's view %.2f %.2f",
                 p, (int)G64LuaGlobal("testBots"), G64LuaGlobal("testWalk"), G64LuaGlobal("testJump"),
                 G64LuaGlobal("testStay"), G64LuaGlobal("testWander"), G64LuaGlobal("testOwn"),
                 (int)G64LuaGlobal("testPress3"), G64LuaGlobal("testYaw"), G64LuaGlobal("testPitch"));
        check((int)G64LuaGlobal("testBots") == (int)BOTS && G64LuaGlobal("testWalk") <= 15.0 &&
                  G64LuaGlobal("testJump") > 10.0 && G64LuaGlobal("testStay") < 5.0 &&
                  G64LuaGlobal("testWander") > 30.0 && G64LuaGlobal("testOwn") > 30.0 &&
                  (int)G64LuaGlobal("testPress3") == 0 && fabs(G64LuaGlobal("testYaw") - 1.0) < 0.01 &&
                  fabs(G64LuaGlobal("testPitch") - 0.5) < 0.01,
              text);
    }
    for (p = 0; p < PLAYERS; p++) {
        desyncs += g64_iclient_desyncs(player[p]);
        again += g64_iclient_rollback_frames(player[p]);
    }
    snprintf(text, sizeof text, "%u desyncs, %u hash checks, %u mismatches, %llu frames run again", desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
    printf("%s the computer's players follow the script on every machine\n", failed ? "FAIL" : "ok  ");
    for (p = 0; p < PLAYERS; p++)
        g64_iclient_free(player[p]);
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    g64_instances_bots(0);
    engine_set_rom(e, baseRom, romSize);
    free(withScript);
    free(boot);
    engine_free(e);
    return failed;
}
