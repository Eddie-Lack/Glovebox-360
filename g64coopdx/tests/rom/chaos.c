/* The extra game-mode packs Lava Waves, Hot Floor, Shrinking World and Chaos (packs-extra/) with the real game, with
 * the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages, as in mods.c.
 * Each pack is a script alone. The test adds lines to the end of a pack's script: they count what happened in global
 * variables that the test reads, and move or kill a glove where a rule must act. Every machine runs the same lines.
 *   - Lava Waves, Atlantis 1: the lava rises and falls in waves; a glove put under it dies within a frame or two. The
 *     screen shows how far below the glove the lava is.
 *   - Hot Floor, Atlantis 1: player 1 stands still and is hurt again and again, with "Hot!" before each hurt. Back
 *     from a death, the glove has its grace time before the next hurt.
 *     Player 0 is moved now and then and is never hurt.
 *   - Shrinking World, Atlantis 1: after a minute every machine starts the level again at 90/90/90, and the glove's
 *     start is nine tenths as far from the middle. Then player 1 dies three times and is out: player 0 wins. The new
 *     match starts the level again at the normal size, with the deaths and rounds back at 0.
 *   - Chaos, Atlantis 1: the effects that the session's seed picks show on both screens, as the test works them out
 *     from the seed; another seed picks another first effect. Then each effect in turn, with shorter turns: low
 *     gravity, the reversed stick as the game reads it, first person, fast enemies, the slippery floor, the big
 *     glove; and each one gone again after its turn. Last, the enemies' paths over the same frames with Fast Enemies
 *     and with First Person, which leaves them alone: with Fast Enemies they are much longer.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: chaos ROM. Without a ROM file it prints that it was skipped and exits with 0. make chaos runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"

int G64Level(void);
int G64PlayerDying(int p);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64TestSurface(float *y);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
int G64FirstPerson(void);
int G64ScaleGet(int axis);
int G64FramesRun(void);
int G64ChaosReversed(void);
int G64ChaosEnemiesTwice(void);
unsigned G64CheatOn(int player);
float G64TestGravity(void);
float G64TestSlip(int t);
int G64TestStickY(void);
int G64TestEnemy(int k, float *x, float *y, float *z);

enum { ATLANTIS1 = 10 };

#define PLAYERS 2
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define HERCULES_BIT (1u << 16)

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 24680;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static int ids[PLAYERS];
static int failed, still;
/* Player 0's stick up, for the frames of the reversed stick's check. */
static int push0;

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

/* Player 1 steps left and right (with still set, only inside the dead zone). Player 0 holds the stick up while push0
   is set, and is still otherwise. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? (still ? 3 : 50) : (still ? -3 : -50));
    if (p == 0 && push0)
        in.y = 60;
    return in;
}

static void run(int frames) {
    int p;
    while (frames-- > 0) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < PLAYERS; p++)
            if (player[p])
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
    }
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

/* Runs until machine 0's game has run frame f of its level. */
static void run_to(uint32_t f) {
    int n;
    for (n = 0; n < 6000 && (!player[0] || g64_iclient_frame(player[0]) < f); n++)
        run(1);
}

/* The pack's script, with each `from` of subst replaced by its `to`, and the test's lines after it, as the game reads
   a pack's script: after the ROM's bytes. */
static uint8_t *withScript;

static int start(Engine *e, const void *boot, int level, const char *file, const char *const *subst,
                 const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    char *text;
    long n;
    size_t len;
    int p;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    text = calloc((size_t)n + 4096 + strlen(extra), 1);
    if (!text || fread(text, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(text);
        check(0, "the pack's script is read");
        return 0;
    }
    fclose(f);
    for (; subst && subst[0]; subst += 2) {
        char *at = strstr(text, subst[0]);
        size_t a = strlen(subst[0]), b = strlen(subst[1]);
        if (!at) {
            check(0, subst[0]);
            free(text);
            return 0;
        }
        memmove(at + b, at + a, strlen(at + a) + 1);
        memcpy(at, subst[1], b);
    }
    strcat(text, extra);
    len = strlen(text);
    withScript = malloc(romSize + len);
    if (!withScript) {
        free(text);
        return 0;
    }
    memcpy(withScript, rom, romSize);
    memcpy(withScript + romSize, text, len);
    free(text);
    engine_set_rom(e, withScript, romSize + len);
    g64_instances_pack_script((unsigned)romSize, (unsigned)len);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    push0 = 0;
    host = g64_ihost_new_with(e, boot, PLAYERS, 3u, none, level, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, PLAYERS, 3u, none, p, level, WINDOW, DEADLINE, player_send, &ids[p]);
    }
    return host && player[0] && player[1];
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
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
    char text[200];
    unsigned desyncs = g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]);
    unsigned long long again = g64_iclient_rollback_frames(player[0]) + g64_iclient_rollback_frames(player[1]);
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
}

/* ---- Lava Waves */

static const char lavaExtra[] =
    "\ntestDeaths0, testKill1, testPlaced = 0, -1, -1\n"
    "local testDeath = on_death\n"
    "function on_death(p)\n"
    "  if p == 0 then testDeaths0 = testDeaths0 + 1 end\n"
    "  if p == 1 and testKill1 < 0 then testKill1 = game.frame() end\n"
    "  testDeath(p)\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  if game.frame() == 520 and game.has_player(1) then\n"
    "    local x, y, z = game.pos(1)\n"
    "    game.place(1, x, y - 400, z)\n"
    "    testPlaced = game.frame()\n"
    "  end\n"
    "end\n";

static void lava_waves(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    float y, lo = 1e9f, hi = -1e9f, last = 0, x, gy, z;
    int kind = 0, turns = 0, dir = 0, n;
    char text[240];
    still = 0;
    if (!start(e, boot, ATLANTIS1, "packs-extra/lava-waves/script.lua", NULL, lavaExtra))
        return;
    run_to(150);
    for (n = 150; n < 500; n += 5) {
        run_to((uint32_t)n);
        if (!in_game(0))
            break;
        kind = G64TestSurface(&y);
        if (y < lo)
            lo = y;
        if (y > hi)
            hi = y;
        if (n > 150) {
            int d = y > last ? 1 : y < last ? -1 : 0;
            if (d && dir && d != dir)
                turns++;
            if (d)
                dir = d;
        }
        last = y;
    }
    in_game(0);
    G64PlayerPosition(0, &x, &gy, &z);
    snprintf(text, sizeof text,
             "Lava Waves: lava (%d) rises and falls: from %.1f to %.1f, %d turns, the glove at %.1f", kind, lo, hi,
             turns, gy);
    check(kind == 2 && hi - lo > 120 && turns >= 1 && hi < gy, text);
    run_to(560);
    in_game(0);
    snprintf(text, sizeof text,
             "Lava Waves: player 1's glove, put under the lava at frame %.0f, dies at frame %.0f; player 0 doesn't "
             "(%.0f deaths); player 0's text [%s]",
             G64LuaGlobal("testPlaced"), G64LuaGlobal("testKill1"), G64LuaGlobal("testDeaths0"), G64LuaShown(0));
    check(G64LuaGlobal("testPlaced") > 0 && G64LuaGlobal("testKill1") >= G64LuaGlobal("testPlaced") &&
              G64LuaGlobal("testKill1") <= G64LuaGlobal("testPlaced") + 2 && G64LuaGlobal("testDeaths0") == 0 &&
              strstr(G64LuaShown(0), "Lava Waves   ") != NULL && strstr(G64LuaShown(0), " m below") != NULL,
          text);
    clean("Lava Waves in Atlantis 1");
    stop(e, rom, romSize);
}

/* ---- Hot Floor */

static const char hotExtra[] =
    "\ntestHurt0, testHurt1, testHot1, testGround1, testBacks1, testEarly1 = 0, 0, 0, 0, 0, 0\n"
    "local testDied1, testBack1\n"
    "local testDeath = on_death\n"
    "function on_death(p) if p == 1 then testDied1 = true end; testDeath(p) end\n"
    "local testHurt = game.hurt\n"
    "game.hurt = function(p)\n"
    "  if p == 0 then testHurt0 = testHurt0 + 1 else testHurt1 = testHurt1 + 1 end\n"
    "  if p == 1 and testBack1 and game.frame() - testBack1 < GRACE + hold() - 1 then testEarly1 = testEarly1 + 1 end\n"
    "  testHurt(p)\n"
    "end\n"
    "local testShow = game.show\n"
    "game.show = function(p, t, f) if p == 1 and t == 'Hot!' then testHot1 = testHot1 + 1 end; testShow(p, t, f) end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  if game.on_ground(1) then testGround1 = testGround1 + 1 end\n"
    "  if testDied1 and game.has_player(1) and not game.dying(1) then\n"
    "    testDied1, testBack1, testBacks1 = nil, game.frame(), testBacks1 + 1\n"
    "  end\n"
    "  local f = game.frame()\n"
    "  if f >= 60 and f % 25 == 0 and game.has_player(0) and not game.dying(0) then\n"
    "    local x, y, z = game.pos(0)\n"
    "    game.place(0, x + ((f // 25) % 2 == 0 and 60 or -60), y, z)\n"
    "  end\n"
    "end\n";

static void hot_floor(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    still = 1;
    if (!start(e, boot, ATLANTIS1, "packs-extra/hot-floor/script.lua", NULL, hotExtra))
        return;
    run_to(1100);
    in_game(0);
    snprintf(text, sizeof text,
             "Hot Floor: player 1 stands still: %.0f hurts, %.0f warnings, %.0f frames on the ground, %.0f times back "
             "from a death, %.0f hurts in the grace after it; player 0 is moved and has %.0f hurts",
             G64LuaGlobal("testHurt1"), G64LuaGlobal("testHot1"), G64LuaGlobal("testGround1"),
             G64LuaGlobal("testBacks1"), G64LuaGlobal("testEarly1"), G64LuaGlobal("testHurt0"));
    check(G64LuaGlobal("testHurt1") >= 3 && G64LuaGlobal("testHot1") >= G64LuaGlobal("testHurt1") &&
              G64LuaGlobal("testBacks1") >= 1 && G64LuaGlobal("testEarly1") == 0 && G64LuaGlobal("testHurt0") == 0,
          text);
    clean("Hot Floor in Atlantis 1");
    stop(e, rom, romSize);
}

/* ---- Shrinking World */

/* The session's values the script keeps, and player 1 killed every 120 frames once the level is smaller. */
static const char shrinkExtra[] =
    "\ntestDeaths, testRounds = 0, 0\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  testDeaths, testRounds = game.session(0), game.session(3)\n"
    "  local s = game.scale()\n"
    "  if s < 100 and game.frame() % 120 == 60 and game.has_player(1) and not game.dying(1) then game.kill(1) end\n"
    "end\n";

/* 1 when both machines' games have scale s, in level 10, and the host's session has it. */
static int all_at(int s) {
    uint16_t h[3];
    int p, ok = 1;
    g64_ihost_scale_get(host, h);
    ok = h[0] == s && h[1] == s && h[2] == s;
    for (p = 0; p < PLAYERS; p++)
        ok &= !g64_iclient_moving(player[p]) && in_game(p) && G64ScaleGet(0) == s && G64ScaleGet(1) == s &&
              G64ScaleGet(2) == s && G64Level() == ATLANTIS1;
    return ok;
}

static void shrinking_world(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    float one[3] = {0}, two[3] = {0};
    int n, at90 = -1, won = -1, at100 = -1, p;
    still = 1;
    if (!start(e, boot, ATLANTIS1, "packs-extra/shrinking-world/script.lua", NULL, shrinkExtra))
        return;
    run_to(150);
    in_game(0);
    G64PlayerPosition(0, &one[0], &one[1], &one[2]);
    snprintf(text, sizeof text, "Shrinking World: both games at 100, with the text [%s]", G64LuaShown(0));
    check(all_at(100) && strstr(G64LuaShown(0), "Size 100  Shrinks 0:") && strstr(G64LuaShown(0), "Lives 3"), text);
    /* The round ends at frame 1200 of the level. */
    for (n = 0; n < 2000 && at90 < 0; n++) {
        run(1);
        if (n % 5 == 0 && all_at(90))
            at90 = n;
    }
    run(150);
    if (in_game(0))
        G64PlayerPosition(0, &two[0], &two[1], &two[2]);
    snprintf(text, sizeof text,
             "Shrinking World: after a minute both games start Atlantis 1 again at 90 (after %d steps); the start "
             "went from %.1f, %.1f, %.1f to %.1f, %.1f, %.1f; the round's 60 seconds in the session (%.0f); text [%s]",
             at90, one[0], one[1], one[2], two[0], two[1], two[2], G64LuaGlobal("testRounds"), G64LuaShown(0));
    check(at90 >= 0 && fabsf(two[0] - 0.9f * one[0]) < 3 && fabsf(two[2] - 0.9f * one[2]) < 3 &&
              G64LuaGlobal("testRounds") == 60 && strstr(G64LuaShown(0), "Size 90 ") != NULL,
          text);
    /* Player 1 dies three times: player 0 wins. */
    for (n = 0; n < 1500 && won < 0; n++) {
        run(1);
        if (n % 4 == 0)
            for (p = 0; p < PLAYERS; p++)
                if (in_game(p) && strstr(G64LuaShown(p), "Player 1 wins") && won < 0 && p == 1)
                    won = n;
    }
    /* The third death's request reaches the session's value a few frames later. */
    run(20);
    in_game(0);
    snprintf(text, sizeof text, "Shrinking World: player 1 is out after 3 deaths (%.0f in the session's value), and "
             "player 0 (Player 1 on the screen) wins: [%s]", G64LuaGlobal("testDeaths"), G64LuaShown(0));
    check(won >= 0 && strstr(G64LuaShown(0), "Player 1 wins") != NULL && G64LuaGlobal("testDeaths") == 3 << 4, text);
    for (n = 0; n < 1000 && at100 < 0; n++) {
        run(1);
        if (n % 5 == 0 && all_at(100))
            at100 = n;
    }
    run(40);
    in_game(1);
    snprintf(text, sizeof text,
             "Shrinking World: the new match starts the level again at 100 (after %d steps); deaths %.0f, seconds of "
             "rounds %.0f; text [%s]",
             at100, G64LuaGlobal("testDeaths"), G64LuaGlobal("testRounds"), G64LuaShown(1));
    check(at100 >= 0 && G64LuaGlobal("testDeaths") == 0 && G64LuaGlobal("testRounds") == 0 &&
              strstr(G64LuaShown(1), "Lives 3") != NULL,
          text);
    clean("Shrinking World in Atlantis 1");
    stop(e, rom, romSize);
}

/* ---- Chaos */

static const char *const effectName[] = {"Low Gravity",    "Reversed Stick", "First Person",
                                         "Fast Enemies",   "Slippery Floor", "Big Glove"};

/* The script's mix and choice (packs-extra/chaos/script.lua), in C. */
static uint32_t mix(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a ^ (b * 0x9E3779B1u) ^ (c * 0x85EBCA77u);
    h = (h ^ (h >> 16)) * 0x7FEB352Du;
    h = (h ^ (h >> 15)) * 0x846CA68Bu;
    return h ^ (h >> 16);
}

static int effect_of(uint32_t seed, int k) {
    int pick = (int)(mix(seed, ATLANTIS1, (uint32_t)k) % 6);
    if (k > 0 && pick == (int)(mix(seed, ATLANTIS1, (uint32_t)k - 1) % 6))
        pick = (pick + 1) % 6;
    return pick;
}

/* 1 when both machines show the text. */
static int both_show(const char *want) {
    int p, ok = 1;
    for (p = 0; p < PLAYERS; p++)
        ok &= in_game(p) && strcmp(G64LuaShown(p), want) == 0;
    return ok;
}

static void chaos_seeded(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const uint32_t seed = 0x5EED1234u;
    const int at[3] = {300, 900, 1500};
    uint32_t other = seed + 1;
    char text[300];
    int k, ok = 1;
    still = 0;
    g64_instances_canvas(0, seed);
    if (!start(e, boot, ATLANTIS1, "packs-extra/chaos/script.lua", NULL, ""))
        return;
    text[0] = 0;
    for (k = 0; k < 3; k++) {
        const char *want = effectName[effect_of(seed, k)];
        run_to((uint32_t)at[k]);
        ok &= both_show(want);
        snprintf(text + strlen(text), sizeof text - strlen(text), " %s [%s]", want, in_game(0) ? G64LuaShown(0) : "");
    }
    check(ok, "Chaos: the seed's effects show on both screens:");
    printf("     %s\n", text);
    clean("Chaos with a seed");
    stop(e, rom, romSize);

    while (effect_of(other, 0) == effect_of(seed, 0))
        other++;
    g64_instances_canvas(0, other);
    if (!start(e, boot, ATLANTIS1, "packs-extra/chaos/script.lua", NULL, ""))
        return;
    run_to(300);
    snprintf(text, sizeof text, "Chaos: another seed picks another first effect: %s [%s]",
             effectName[effect_of(other, 0)], in_game(0) ? G64LuaShown(0) : "");
    check(both_show(effectName[effect_of(other, 0)]), text);
    clean("Chaos with another seed");
    stop(e, rom, romSize);
}

/* Each effect in turn: turns of 120 frames from frame 60, First Person 60 frames. Turn k has effect k % 6. */
static const char *const chaosTurns[] = {"local GRACE = 200",
                                         "local GRACE = 60",
                                         "return game.option(0, \"EFFECT TIME\", 30, 10, 120, 5, \"S\") * 20",
                                         "return 120",
                                         "local SHORT = 300",
                                         "local SHORT = 60",
                                         "local pick = mix(game.seed(), game.level(), k) % #EFFECTS + 1",
                                         "local pick = k % #EFFECTS + 1",
                                         "local before = mix(game.seed(), game.level(), k - 1) % #EFFECTS + 1",
                                         "local before = (k - 1) % #EFFECTS + 1",
                                         NULL};

/* Both machines: a value of the game, to compare. */
typedef struct {
    float gravity;
    float slip[14];
    int stick;
    int reversed;
    int first;
    int twice;
    unsigned big[2];
    char shown[64];
    int frame;
} snap;

static int take(int p, snap *s) {
    int t;
    if (!in_game(p))
        return 0;
    s->gravity = G64TestGravity();
    s->frame = G64FramesRun();
    for (t = 0; t < 14; t++)
        s->slip[t] = G64TestSlip(t);
    s->stick = G64TestStickY();
    s->reversed = G64ChaosReversed();
    s->first = G64FirstPerson();
    s->twice = G64ChaosEnemiesTwice();
    s->big[0] = G64CheatOn(0) & HERCULES_BIT;
    s->big[1] = G64CheatOn(1) & HERCULES_BIT;
    snprintf(s->shown, sizeof s->shown, "%s", G64LuaShown(p));
    return 1;
}

/* Both machines at frame f. */
static void both(uint32_t f, snap s[2]) {
    run_to(f);
    memset(s, 0, sizeof(snap) * 2);
    take(0, &s[0]);
    take(1, &s[1]);
}

/* The length of all the enemies' paths from frame a to frame b, on machine 0, and their number. */
#define ENEMIES 64
static float path(uint32_t a, uint32_t b, int *n) {
    float last[ENEMIES][3], x, y, z, sum = 0;
    int k, have = 0;
    uint32_t f;
    *n = 0;
    for (f = a; f <= b; f++) {
        run_to(f);
        if (!in_game(0))
            return 0;
        for (k = 0; k < ENEMIES && G64TestEnemy(k, &x, &y, &z); k++) {
            if (have) {
                float dx = x - last[k][0], dy = y - last[k][1], dz = z - last[k][2];
                sum += sqrtf(dx * dx + dy * dy + dz * dz);
            }
            last[k][0] = x;
            last[k][1] = y;
            last[k][2] = z;
        }
        *n = k;
        have = 1;
    }
    return sum;
}

static void chaos_turns(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    snap base[2], s[2];
    char text[300];
    int t, ok;
    still = 0;
    g64_instances_canvas(0, 77);
    if (!start(e, boot, ATLANTIS1, "packs-extra/chaos/script.lua", chaosTurns, ""))
        return;
    /* Before the first turn. */
    both(40, base);
    check(base[0].gravity > 0 && base[0].gravity == base[1].gravity && !base[0].reversed && !base[0].first &&
              !base[0].twice && base[0].frame == 40,
          "Chaos: before the first effect, gravity is the game's own");
    both(120, s);
    snprintf(text, sizeof text, "Chaos: Low Gravity halves the gravity on both machines: %.3f, %.3f from %.3f [%s]",
             s[0].gravity, s[1].gravity, base[0].gravity, s[0].shown);
    check(s[0].gravity == base[0].gravity / 2 && s[1].gravity == s[0].gravity &&
              strcmp(s[0].shown, "Low Gravity") == 0 && strcmp(s[1].shown, "Low Gravity") == 0,
          text);
    /* Player 0's stick up, as the game reads it without the reversed stick. */
    run_to(150);
    push0 = 1;
    both(165, s);
    push0 = 0;
    base[0].stick = s[0].stick;
    base[1].stick = s[1].stick;
    run_to(220);
    push0 = 1;
    both(245, s);
    push0 = 0;
    snprintf(text, sizeof text,
             "Chaos: Reversed Stick: player 0's stick up reads %d and %d in the game (%d before); gravity back to "
             "%.3f [%s]",
             s[0].stick, s[1].stick, base[0].stick, s[0].gravity, s[0].shown);
    check(s[0].reversed && s[1].reversed && base[0].stick > 0 && base[1].stick == base[0].stick &&
              s[0].stick == -base[0].stick && s[1].stick == -base[0].stick &&
              s[0].gravity == base[0].gravity && strcmp(s[0].shown, "Reversed Stick") == 0,
          text);
    both(330, s);
    check(s[0].first == 1 && s[1].first == 1 && !s[0].reversed && strcmp(s[1].shown, "First Person") == 0,
          "Chaos: First Person on both machines, and the stick no longer reversed");
    both(390, s);
    check(s[0].first == 0 && s[1].first == 0 && s[0].shown[0] == 0,
          "Chaos: First Person ends after its shorter turn, and its name goes");
    both(480, s);
    check(s[0].twice && s[1].twice && strcmp(s[0].shown, "Fast Enemies") == 0 &&
              strcmp(s[1].shown, "Fast Enemies") == 0,
          "Chaos: Fast Enemies on both machines");
    both(600, s);
    ok = !s[0].twice;
    for (t = 0; t < 14; t++) {
        int special = t == 5 || t == 6 || t == 9 || t == 12;
        ok &= s[0].slip[t] == s[1].slip[t];
        ok &= special ? s[0].slip[t] == base[0].slip[t] : s[0].slip[t] >= base[0].slip[t] && s[0].slip[t] >= 4.0f;
    }
    snprintf(text, sizeof text, "Chaos: Slippery Floor: ground 0's slip %.2f from %.2f, the same on both machines [%s]",
             s[0].slip[0], base[0].slip[0], s[0].shown);
    check(ok && s[0].slip[0] > base[0].slip[0] && strcmp(s[0].shown, "Slippery Floor") == 0, text);
    both(740, s);
    ok = 1;
    for (t = 0; t < 14; t++)
        ok &= s[0].slip[t] == base[0].slip[t] && s[1].slip[t] == base[0].slip[t];
    check(ok, "Chaos: every ground's slip is back as it was, to the bit");
    snprintf(text, sizeof text, "Chaos: Big Glove: the Hercules spell for player 0 (%x %x) and player 1 (%x %x) [%s]",
             s[0].big[0], s[1].big[0], s[0].big[1], s[1].big[1], s[0].shown);
    check(s[0].big[0] && s[0].big[1] && s[1].big[0] && s[1].big[1] && strcmp(s[0].shown, "Big Glove") == 0, text);
    both(830, s);
    snprintf(text, sizeof text, "Chaos: after its turn the spell has ended (%x %x), and Low Gravity comes again (%.3f)",
             s[0].big[0], s[0].big[1], s[0].gravity);
    check(!s[0].big[0] && !s[0].big[1] && !s[1].big[0] && s[0].gravity == base[0].gravity / 2, text);
    clean("Chaos, each effect in turn");
    stop(e, rom, romSize);
}

/* One effect from frame 60 to 180: `pick` names it in the script. The same inputs in both runs. */
static float enemy_run(Engine *e, const void *boot, const char *pick, int *n) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const char *const subst[] = {"local GRACE = 200",
                                 "local GRACE = 60",
                                 "local pick = mix(game.seed(), game.level(), k) % #EFFECTS + 1",
                                 pick,
                                 "local before = mix(game.seed(), game.level(), k - 1) % #EFFECTS + 1",
                                 "local before = 0",
                                 NULL};
    char text[200];
    float sum;
    still = 0;
    if (!start(e, boot, ATLANTIS1, "packs-extra/chaos/script.lua", subst, ""))
        return 0;
    sum = path(100, 170, n);
    snprintf(text, sizeof text, "Chaos, enemies with [%s]", pick);
    clean(text);
    stop(e, rom, romSize);
    return sum;
}

/* Fast Enemies against First Person, which leaves the enemies alone, over the same frames. */
static void chaos_enemies(Engine *e, const void *boot) {
    int n0 = 0, n1 = 0;
    float slow = enemy_run(e, boot, "local pick = 3", &n0);
    float fast = enemy_run(e, boot, "local pick = 4", &n1);
    char text[200];
    snprintf(text, sizeof text, "Chaos: with Fast Enemies the %d enemies' paths are %.1f long in 70 frames; %.1f without",
             n1, fast, slow);
    check(n0 == n1 && slow > 20 && fast > 1.6f * slow, text);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    const char *only = argc > 2 ? argv[2] : "";
    if (!rom) {
        printf("skipped: no ROM (chaos ROM)\n");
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
    if (!*only || strstr(only, "lava"))
        lava_waves(e, boot);
    if (!*only || strstr(only, "hot"))
        hot_floor(e, boot);
    if (!*only || strstr(only, "shrink"))
        shrinking_world(e, boot);
    if (!*only || strstr(only, "seed"))
        chaos_seeded(e, boot);
    if (!*only || strstr(only, "turns"))
        chaos_turns(e, boot);
    if (!*only || strstr(only, "enemies"))
        chaos_enemies(e, boot);
    printf("%s the extra game-mode packs keep their rules and the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
