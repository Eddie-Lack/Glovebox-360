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
 *   - Shrinking World, Atlantis 1: after 30 seconds every machine starts the level again at 70/70/70, and the glove's
 *     start is seven tenths as far from the middle. Then player 1 dies three times and is out: player 0 wins. The new
 *     match starts the level again at the normal size, with the deaths and rounds back at 0.
 *   - Chaos, Atlantis 1: the effects that the session's seed picks run on both machines; the same seed picks the same
 *     again and another seed others; effects that would do nothing don't come. Then every effect of the script in turn, in turns of 5
 *     seconds (the shortest effect time), each on for half its turn: both machines' values are the same; the
 *     gravity, the stick as the game reads it, first person, the enemies, the slippery floor, the spells, the
 *     cheats and the invincible glove are as the effect says; after the effect, every value is back as it was and
 *     Chaos's hash is 0. Then effects that stay on through player 1's deaths and end cleanly after, and effects that
 *     end when the script stops with an error. Then every effect straight after the one before, in Atlantis 1 and in
 *     Atlantis's boss level, where Frog Spell doesn't come. Last, the enemies' paths over the same frames with First
 *     Person, which leaves them alone, and with Fast, Hyper, Slow and Frozen Enemies.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: chaos ROM. Without a ROM file it prints that it was skipped and exits with 0. make chaos runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"
#include "../../weemitt/src/port/g64hud.h"

int G64Level(void);
int G64PlayerDying(int p);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64TestSurface(float *y);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
const char *G64LuaGlobalText(const char *name);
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

/* 1 when player p's screen has a script's text that starts with want. */
static int hud_starts(int p, const char *want) {
    static G64HudItem items[G64_HUD_MAX];
    int i, n = G64LuaHud(p, items, G64_HUD_MAX);
    for (i = 0; i < n; i++)
        if (items[i].kind == 1 && strncmp(items[i].text, want, strlen(want)) == 0)
            return 1;
    return 0;
}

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
    int n, at70 = -1, won = -1, at100 = -1, p;
    still = 1;
    if (!start(e, boot, ATLANTIS1, "packs-extra/shrinking-world/script.lua", NULL, shrinkExtra))
        return;
    run_to(150);
    in_game(0);
    G64PlayerPosition(0, &one[0], &one[1], &one[2]);
    n = hud_starts(0, "SIZE 100") && hud_starts(0, "0:2") && hud_starts(0, "P1 3") && hud_starts(0, "P2 3");
    snprintf(text, sizeof text, "Shrinking World: both games at 100, with the size, the clock and the lives (%d)", n);
    check(all_at(100) && n, text);
    /* The round ends at frame 600 of the level. */
    for (n = 0; n < 2000 && at70 < 0; n++) {
        run(1);
        if (n % 5 == 0 && all_at(70))
            at70 = n;
    }
    run(150);
    if (in_game(0))
        G64PlayerPosition(0, &two[0], &two[1], &two[2]);
    snprintf(text, sizeof text,
             "Shrinking World: after 30 seconds both games start Atlantis 1 again at 70 (after %d steps); the start "
             "went from %.1f, %.1f, %.1f to %.1f, %.1f, %.1f; the round's 30 seconds in the session (%.0f); the size "
             "shows (%d)",
             at70, one[0], one[1], one[2], two[0], two[1], two[2], G64LuaGlobal("testRounds"),
             hud_starts(0, "SIZE 70"));
    check(at70 >= 0 && fabsf(two[0] - 0.7f * one[0]) < 3 && fabsf(two[2] - 0.7f * one[2]) < 3 &&
              G64LuaGlobal("testRounds") == 30 && hud_starts(0, "SIZE 70"),
          text);
    /* Player 1 dies three times: player 0 wins. */
    for (n = 0; n < 1500 && won < 0; n++) {
        run(1);
        if (n % 4 == 0)
            for (p = 0; p < PLAYERS; p++)
                if (in_game(p) && hud_starts(p, "{0} WINS") && won < 0 && p == 1)
                    won = n;
    }
    /* The third death's request reaches the session's value a few frames later. */
    run(20);
    in_game(0);
    snprintf(text, sizeof text, "Shrinking World: player 1 is out after 3 deaths (%.0f in the session's value), and "
             "player 0 wins (%d)", G64LuaGlobal("testDeaths"), hud_starts(0, "{0} WINS"));
    check(won >= 0 && hud_starts(0, "{0} WINS") && G64LuaGlobal("testDeaths") == 3 << 4, text);
    for (n = 0; n < 1000 && at100 < 0; n++) {
        run(1);
        if (n % 5 == 0 && all_at(100))
            at100 = n;
    }
    run(40);
    in_game(1);
    snprintf(text, sizeof text,
             "Shrinking World: the new match starts the level again at 100 (after %d steps); deaths %.0f, seconds of "
             "rounds %.0f; player 1 has 3 lives (%d)",
             at100, G64LuaGlobal("testDeaths"), G64LuaGlobal("testRounds"), hud_starts(1, "P2 3"));
    check(at100 >= 0 && G64LuaGlobal("testDeaths") == 0 && G64LuaGlobal("testRounds") == 0 && hud_starts(1, "P2 3"),
          text);
    clean("Shrinking World in Atlantis 1");
    stop(e, rom, romSize);
}

/* ---- Chaos */

#define CHAOS_SCRIPT "packs-extra/chaos/script.lua"
#define MAX_EFFECTS 160

/* The effects' names, in the order of the script's table EFFECTS. */
static char effectName[MAX_EFFECTS][40];
static int effects;

/* Reads the names from the script: a line of the table starts with `  {name = "` or with `  with(`, whose name is
   its second text in quotes. */
static int read_effects(void) {
    FILE *f = fopen(CHAOS_SCRIPT, "rb");
    char line[400];
    int in = 0;
    effects = 0;
    if (!f)
        return 0;
    while (fgets(line, sizeof line, f) && effects < MAX_EFFECTS) {
        const char *q = NULL, *e;
        if (strncmp(line, "local EFFECTS = {", 17) == 0)
            in = 1;
        else if (in && line[0] == '}')
            break;
        if (!in)
            continue;
        if (strncmp(line, "  {name = \"", 11) == 0)
            q = line + 11;
        else if (strncmp(line, "  with(", 7) == 0 && (q = strstr(line, "), \"")) != NULL)
            q += 4;
        if (!q || !(e = strchr(q, '"')) || e - q >= (int)sizeof effectName[0])
            continue;
        memcpy(effectName[effects], q, (size_t)(e - q));
        effectName[effects][e - q] = 0;
        effects++;
    }
    fclose(f);
    return effects;
}

static int effect_index(const char *name) {
    int k;
    for (k = 0; k < effects; k++)
        if (strcmp(effectName[k], name) == 0)
            return k;
    return -1;
}

/* 1 when both machines run effect `want` (its name in the script's chaosName), and show the same text. */
static int both_run(const char *want) {
    int p, ok = 1;
    char shown[2][80];
    for (p = 0; p < PLAYERS; p++) {
        ok &= in_game(p) && strcmp(G64LuaGlobalText("chaosName"), want) == 0;
        snprintf(shown[p], sizeof shown[p], "%s", G64LuaShown(p));
    }
    return ok && strcmp(shown[0], shown[1]) == 0;
}

/* Plays Atlantis 1 with a seed and keeps the names of its first three effects. Gives 1 when both machines ran and
   showed the same three, each another one. */
static int seeded_names(Engine *e, const void *boot, uint32_t seed, const char *const *subst, char names[3][40]) {
    static const int at[3] = {300, 960, 1560};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    int k, ok = 1;
    still = 0;
    g64_instances_canvas(0, seed);
    if (!start(e, boot, ATLANTIS1, CHAOS_SCRIPT, subst, ""))
        return 0;
    for (k = 0; k < 3; k++) {
        run_to((uint32_t)at[k]);
        snprintf(names[k], sizeof names[k], "%s", in_game(0) ? G64LuaGlobalText("chaosName") : "");
        ok &= both_run(names[k]) && (k == 0 || strcmp(names[k], names[k - 1]) != 0);
    }
    ok &= strcmp(names[0], names[2]) != 0;
    clean("Chaos with a seed");
    stop(e, rom, romSize);
    return ok;
}

static void chaos_seeded(Engine *e, const void *boot) {
    /* Without `frames` each turn takes the whole effect time. */
    char pick[120], one[3][40], again[3][40], other[3][40], text[400];
    const char *const plain[] = {"local length = EFFECTS[atPick].frames or slot", "local length = slot", NULL};
    const char *const idle[] = {"local pick = effect_on(n)", pick, NULL};
    int k, ok = seeded_names(e, boot, 0x5EED1234u, plain, one), same = 1, differ = 0;
    snprintf(text, sizeof text, "Chaos: the seed's effects run on both machines, and both show the same: %s, %s, %s",
             one[0], one[1], one[2]);
    check(ok && one[0][0], text);
    ok = seeded_names(e, boot, 0x5EED1234u, plain, again) && seeded_names(e, boot, 0x5EED1235u, plain, other);
    for (k = 0; k < 3; k++) {
        same &= strcmp(one[k], again[k]) == 0;
        differ |= strcmp(one[k], other[k]) != 0;
    }
    snprintf(text, sizeof text, "Chaos: the same seed gives the same effects, another seed others: %s, %s, %s",
             other[0], other[1], other[2]);
    check(ok && same && differ, text);
    /* Rubber Ball with rubber balls and Full Heal with full hearts would do nothing: the next card comes. */
    snprintf(pick, sizeof pick, "local pick = ({%d, %d, %d, %d, %d})[n %% 5 + 1]", effect_index("Rubber Ball") + 1,
             effect_index("Full Heal") + 1, effect_index("Low Gravity") + 1, effect_index("Super Speed") + 1,
             effect_index("Tiptoes") + 1);
    ok = seeded_names(e, boot, 7, idle, one);
    snprintf(text, sizeof text, "Chaos: Rubber Ball and Full Heal don't come where they do nothing: %s, %s, %s",
             one[0], one[1], one[2]);
    check(ok && !strcmp(one[0], "Low Gravity") && !strcmp(one[1], "Super Speed") && !strcmp(one[2], "Tiptoes"), text);
}

/* Each effect in turn: turns of TURN frames from frame 260 (5 seconds, the shortest effect time), each effect on for
   the first half and off for the second. Turn k has effect k. */
#define TURN 100
static const char *const chaosTurns[] = {"local GRACE = 200",
                                         "local GRACE = 260",
                                         "return game.option(0, \"EFFECT TIME\", 30, 5, 120, 5, \"S\") * 20",
                                         "return 100",
                                         "local length = EFFECTS[atPick].frames or slot",
                                         "local length = slot // 2",
                                         "atSlot = math.min(atLength + BREAK, slot)",
                                         "atSlot = slot",
                                         "if pick ~= before and allowed(pick) then",
                                         "if pick ~= before then",
                                         "local pick = effect_on(n)",
                                         "local pick = n % #EFFECTS + 1",
                                         NULL};

int G64ChaosInputKind(void);
int G64ChaosViewKind(void);
int G64ChaosNoHurtNow(void);
int G64ChaosMovePercent(int kind);
unsigned G64ChaosHash(void);
unsigned G64RulesHash(void);
unsigned G64ModsHash(void);

/* The spells' and the three cheats' bits in G64CheatOn. */
#define SPELL_BITS (0x7Fu << 14)
#define CHEAT_BITS ((1u << 9) | (1u << 10) | (1u << 13))

/* One machine's values of the game, to compare. */
typedef struct {
    float gravity;
    float slip[14];
    int stick;
    int reversed;
    int first;
    int twice;
    int input;
    int view;
    int noHurt;
    int moves[3];
    unsigned on[2];
    unsigned chaos, rules, mods;
    char name[40];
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
    s->input = G64ChaosInputKind();
    s->view = G64ChaosViewKind();
    s->noHurt = G64ChaosNoHurtNow();
    for (t = 0; t < 3; t++)
        s->moves[t] = G64ChaosMovePercent(t);
    s->on[0] = G64CheatOn(0);
    s->on[1] = G64CheatOn(1);
    s->chaos = G64ChaosHash();
    s->rules = G64RulesHash();
    s->mods = G64ModsHash();
    snprintf(s->name, sizeof s->name, "%s", G64LuaGlobalText("chaosName"));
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

/* 1 when the two machines' values are the same. The stick is each machine's own player's. The input of the other
   player in the last few frames is only a guess until it comes: Input Lag's and Sticky Buttons' rings of past input,
   in Chaos's hash, may differ for a moment. The host's hash checks compare the confirmed frames. A player who isn't
   in the level yet sees no text. */
static int same(const snap *a, const snap *b) {
    snap x = *a, y = *b;
    x.stick = y.stick = 0;
    if (x.input == 7 || x.input == 18)
        x.chaos = y.chaos = 0;
    if (!x.shown[0] || !y.shown[0]) {
        memset(x.shown, 0, sizeof x.shown);
        memset(y.shown, 0, sizeof y.shown);
    }
    return memcmp(&x, &y, sizeof x) == 0;
}

/* What the effect of turn k must show while it is on: "" when it is right. */
static const char *effect_check(const char *name, const snap *s, const snap *base) {
    static char why[200];
    unsigned both = s->on[0] & s->on[1];
    why[0] = 0;
#define NEED(c, text)                                                                                                  \
    do {                                                                                                               \
        if (!(c))                                                                                                      \
            snprintf(why, sizeof why, "%s", text);                                                                     \
    } while (0)
    if (!strcmp(name, "Low Gravity"))
        NEED(s->gravity == base->gravity / 2, "gravity not half");
    else if (!strcmp(name, "Moon Gravity"))
        NEED(s->gravity == base->gravity / 4, "gravity not a quarter");
    else if (!strcmp(name, "Heavy Gravity"))
        NEED(s->gravity == base->gravity * 2, "gravity not twice");
    else if (!strcmp(name, "Reversed Stick"))
        NEED(s->reversed && base->stick > 0 && s->stick == -base->stick, "the stick up doesn't read down");
    else if (!strcmp(name, "Up Is Down"))
        NEED(s->input && base->stick > 0 && s->stick < -base->stick / 2, "the stick up doesn't read down");
    else if (!strcmp(name, "First Person"))
        NEED(s->first == 1, "no first person");
    else if (!strcmp(name, "Glove Cam"))
        NEED(s->first == 2, "no steady first person");
    else if (!strcmp(name, "Fast Enemies"))
        NEED(s->twice, "the enemies don't run twice");
    else if (!strcmp(name, "Slippery Floor"))
        NEED(s->slip[0] > base->slip[0] && s->slip[0] >= 4.0f, "ground 0 not slippery");
    else if (!strcmp(name, "Big Glove"))
        NEED(both & (1u << 16), "no Hercules spell for both");
    else if (!strcmp(name, "Speed Spell"))
        NEED(both & (1u << 17), "no speed spell for both");
    else if (!strcmp(name, "Frog Spell"))
        NEED(both & (1u << 15), "no frog for both");
    else if (!strcmp(name, "Boomerang Ball"))
        NEED(both & (1u << 18), "no boomerang ball for both");
    else if (!strcmp(name, "Vanish Ball"))
        NEED(both & (1u << 19), "no vanish ball for both");
    else if (!strcmp(name, "Big Ball"))
        NEED(both & (1u << 9), "no BIG BALL");
    else if (!strcmp(name, "Fish Eye"))
        NEED(both & (1u << 10), "no FISH EYE");
    else if (!strcmp(name, "Mad Garibs"))
        NEED(both & (1u << 13), "no MAD GARIBS");
    else if (!strcmp(name, "Invincible"))
        NEED(s->noHurt, "not invincible");
    else if (!strcmp(name, "Super Speed"))
        NEED(s->moves[0] == 200, "speed not 200");
#undef NEED
    return why;
}

static void chaos_turns(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    snap base[2], s[2];
    char text[400];
    int k, t, ok, onFails = 0, offFails = 0, sameFails = 0;
    still = 0;
    g64_instances_canvas(0, 77);
    if (!start(e, boot, ATLANTIS1, CHAOS_SCRIPT, chaosTurns, ""))
        return;
    /* Before the first turn, with player 0's stick up as the game reads it without an effect. */
    run_to(230);
    push0 = 1;
    both(250, base);
    push0 = 0;
    snprintf(text, sizeof text, "Chaos: before the first effect: gravity %.3f, the stick up %d, no effect's state",
             base[0].gravity, base[0].stick);
    check(base[0].gravity > 0 && base[0].stick > 0 && same(&base[0], &base[1]) && !base[0].chaos &&
              !base[0].first && base[0].frame == 250 && base[0].name[0] == 0,
          text);
    for (k = 0; k < effects; k++) {
        uint32_t from = 260 + (uint32_t)k * TURN;
        const char *why;
        /* Player 0 holds the stick up in each turn's first half. */
        run_to(from + 10);
        push0 = 1;
        both(from + 30, s);
        push0 = 0;
        why = effect_check(effectName[k], &s[0], &base[0]);
        if (!why[0] && !same(&s[0], &s[1]))
            why = "the machines differ";
        if (!why[0] && strcmp(s[0].name, effectName[k]) != 0)
            why = "the script runs another effect";
        if (why[0]) {
            printf("FAIL Chaos: %s, on: %s [%s] [%s]\n", effectName[k], why, s[0].name, s[0].shown);
            onFails++;
        }
        sameFails += !same(&s[0], &s[1]);
        /* Off again in the turn's second half: every value back as it was. */
        both(from + 3 * TURN / 4, s);
        ok = s[0].name[0] == 0 && s[0].chaos == 0 && s[0].rules == base[0].rules && s[0].gravity == base[0].gravity &&
             !s[0].first && !s[0].reversed && !((s[0].on[0] | s[0].on[1]) & (SPELL_BITS | CHEAT_BITS)) &&
             same(&s[0], &s[1]);
        for (t = 0; t < 14; t++)
            ok &= s[0].slip[t] == base[0].slip[t];
        if (!ok) {
            printf("FAIL Chaos: %s, off: name [%s], chaos %08x, rules %08x, gravity %.3f, first %d, cheats %x %x\n",
                   effectName[k], s[0].name, s[0].chaos, s[0].rules, s[0].gravity, s[0].first, s[0].on[0],
                   s[0].on[1]);
            offFails++;
        }
    }
    snprintf(text, sizeof text,
             "Chaos: each of the %d effects on in turn, with turns of 5 seconds: %d wrong while on, %d not back as it "
             "was after, %d with the machines' values apart",
             effects, onFails, offFails, sameFails);
    check(effects >= 100 && onFails == 0 && offFails == 0 && sameFails == 0, text);
    clean("Chaos, each effect in turn");
    stop(e, rom, romSize);
}

/* The values that an effect leaves after its end, or after the script stops: "" when every one is back as it was. */
static const char *off_check(const snap *s, const snap *base, int scriptOn) {
    int t;
    if (scriptOn && s->name[0])
        return "an effect is still on";
    if (s->chaos != 0)
        return "Chaos's hash isn't 0";
    if (s->gravity != base->gravity)
        return "the gravity isn't the level's";
    if (s->first || s->reversed || s->input || s->view || s->noHurt || s->twice)
        return "a mode is still on";
    if ((s->on[0] | s->on[1]) & CHEAT_BITS)
        return "a cheat is still on";
    if (scriptOn && ((s->on[0] | s->on[1]) & SPELL_BITS))
        return "a spell is still on";
    for (t = 0; t < 3; t++)
        if (s->moves[t] != 100)
            return "a move's percent isn't 100";
    for (t = 0; t < 14; t++)
        if (s->slip[t] != base->slip[t])
            return "a ground's slip isn't its own";
    return "";
}

/* One effect from frame 260 for half a turn of `slot` frames. The test's lines kill player 1 again and again until
   just before the effect's end, or stop the script with an error at frame stopAt. */
static void chaos_end(Engine *e, const void *boot, const char *name, int stopAt, int slot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char pick[80], extra[900], text[300], slotText[40];
    const char *const subst[] = {"local GRACE = 200",
                                 "local GRACE = 260",
                                 "return game.option(0, \"EFFECT TIME\", 30, 5, 120, 5, \"S\") * 20",
                                 slotText,
                                 "local length = EFFECTS[atPick].frames or slot",
                                 "local length = slot // 2",
                                 "atSlot = math.min(atLength + BREAK, slot)",
                                 "atSlot = slot",
                                 "local pick = effect_on(n)",
                                 pick,
                                 NULL};
    snap base[2], s[2];
    const char *why = "";
    int active;
    /* The effect is on from frame 260 for half a turn; player 1 dies again and again until 40 frames before its end. */
    const int killUntil = 260 + slot / 2 - 60, checkAt = 260 + slot / 2 - 20, offAt = 260 + slot * 3 / 4;
    snprintf(slotText, sizeof slotText, "return %d", slot);
    snprintf(pick, sizeof pick, "local pick = %d", effect_index(name) + 1);
    snprintf(extra, sizeof extra,
             "\ntestKills, testLives = 0, 0\n"
             "local testFrame = on_frame\n"
             "function on_frame()\n"
             "  testFrame()\n"
             "  local f = game.frame()\n"
             "  if %d == 0 and f >= 280 and f < %d and game.has_player(1) and not game.dying(1) then\n"
             "    if game.kill(1) then testKills = testKills + 1 end\n"
             "  end\n"
             "  if game.has_player(1) then testLives = game.lives(1) or 0 end\n"
             "  if f == %d then error('the test stops the script') end\n"
             "end\n",
             stopAt, killUntil, stopAt ? stopAt : -1);
    still = 0;
    g64_instances_canvas(0, 91);
    if (!start(e, boot, ATLANTIS1, CHAOS_SCRIPT, subst, extra))
        return;
    run_to(230);
    push0 = 1;
    both(250, base);
    push0 = 0;
    if (stopAt) {
        both(stopAt + 20, s);
        active = in_game(0) && G64LuaActive();
        why = off_check(&s[0], &base[0], 0);
        if (!why[0] && active)
            why = "the script still runs";
        if (!why[0] && !same(&s[0], &s[1]))
            why = "the machines differ";
        snprintf(text, sizeof text, "Chaos: %s, then the script stops with an error: everything back as it was%s%s",
                 name, why[0] ? ": " : "", why);
        check(!why[0], text);
    } else {
        int kills;
        run_to((uint32_t)checkAt - 20);
        push0 = 1;
        both((uint32_t)checkAt, s);
        push0 = 0;
        why = effect_check(name, &s[0], &base[0]);
        if (!why[0] && strcmp(s[0].name, name) != 0)
            why = "the effect isn't on";
        if (!why[0] && !same(&s[0], &s[1]))
            why = "the machines differ";
        in_game(0);
        kills = (int)G64LuaGlobal("testKills");
        snprintf(text, sizeof text, "Chaos: %s stays on through %d deaths of player 1 (%d lives left)%s%s", name,
                 kills, (int)G64LuaGlobal("testLives"), why[0] ? ": " : "", why);
        check(!why[0] && kills >= 3, text);
        both((uint32_t)offAt, s);
        why = off_check(&s[0], &base[0], 1);
        if (!why[0] && !same(&s[0], &s[1]))
            why = "the machines differ";
        snprintf(text, sizeof text, "Chaos: %s, after its end: everything back as it was%s%s", name,
                 why[0] ? ": " : "", why);
        check(!why[0], text);
    }
    snprintf(text, sizeof text, "Chaos, %s %s", name, stopAt ? "and a stop" : "and deaths");
    clean(text);
    stop(e, rom, romSize);
}

static void chaos_ends(Engine *e, const void *boot) {
    static const char *const deaths[] = {"Up Is Down", "Low Gravity", "Speed Spell", "Glass Glove", "Sticky Ball",
                                         "Big Ball",   "Invincible",  "Rewind",      NULL};
    static const char *const stops[] = {"Up Is Down",    "Low Gravity", "Big Ball",   "Slippery Floor", "Mirror World",
                                        "Hyper Enemies", "Invincible",  "Mega Jump",  "Tiny Gloves",    NULL};
    int k;
    for (k = 0; deaths[k]; k++)
        chaos_end(e, boot, deaths[k], 0, 800);
    for (k = 0; stops[k]; k++)
        chaos_end(e, boot, stops[k], 400, 800);
    /* Many deaths in one effect. A death online takes no life: the lives stay as they were. */
    chaos_end(e, boot, "Up Is Down", 0, 6000);
}

/* Every effect straight after the one before, in turns of 5 seconds, each for its whole length: in Atlantis 1, and in
   Atlantis's boss level, where Frog Spell doesn't come. After the last effect the first, Low Gravity, comes again:
   only its gravity is left. In the boss level Speed Spell takes Frog Spell's turn, and from then on each turn has the
   next effect in the table: it never comes twice in a row. There Reversed Stick comes after the last. */
static void chaos_pass(Engine *e, const void *boot, int level, const char *where) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const char *const subst[] = {"local GRACE = 200",
                                 "local GRACE = 260",
                                 "return game.option(0, \"EFFECT TIME\", 30, 5, 120, 5, \"S\") * 20",
                                 "return 100",
                                 /* No glove moves in the boss level's opening. */
                                 "local LATEST = 400",
                                 "local LATEST = 260",
                                 "local pick = effect_on(n)",
                                 "local pick = n % #EFFECTS + 1",
                                 /* Also the effects that would do nothing here: only `boss` counts. */
                                 "if pick ~= before and allowed(pick) then",
                                 "if pick ~= before and not (EFFECTS[pick].boss == false and BOSS[game.level()]) then",
                                 NULL};
    snap base[2], s[2];
    char text[300];
    int frog = effect_index("Frog Spell"), ok, apart = 0, k;
    const char *why;
    still = 0;
    g64_instances_canvas(0, 55);
    if (!start(e, boot, level, CHAOS_SCRIPT, subst, ""))
        return;
    both(250, base);
    for (k = 0; k < effects; k++) {
        both(260 + (uint32_t)k * TURN + TURN / 2, s);
        if (!same(&s[0], &s[1])) {
            apart++;
            printf("     %s: the machines apart: [%s] [%s], chaos %08x %08x, rules %08x %08x, mods %08x %08x, first %d %d, "
                   "spells %x %x / %x %x\n",
                   effectName[k], s[0].shown, s[1].shown, s[0].chaos, s[1].chaos, s[0].rules, s[1].rules, s[0].mods,
                   s[1].mods, s[0].first, s[1].first, s[0].on[0], s[0].on[1], s[1].on[0], s[1].on[1]);
        }
        if (k == frog) {
            snprintf(text, sizeof text, "Chaos in %s: the turn of Frog Spell has %s", where, s[0].name);
            check(level == ATLANTIS1 ? strcmp(s[0].name, "Frog Spell") == 0 && (s[0].on[0] & (1u << 15))
                                     : strcmp(s[0].name, "Frog Spell") != 0 && !((s[0].on[0] | s[0].on[1]) & (1u << 15)),
                  text);
        }
    }
    both(260 + (uint32_t)effects * TURN + TURN / 2, s);
    {
        snap t = s[0];
        t.chaos = 0;
        if (level == ATLANTIS1) {
            ok = strcmp(s[0].name, "Low Gravity") == 0 && s[0].gravity == base[0].gravity / 2;
            t.gravity = base[0].gravity;
        } else {
            ok = strcmp(s[0].name, "Reversed Stick") == 0 && s[0].reversed;
            t.reversed = 0;
        }
        why = off_check(&t, &base[0], 0);
    }
    ok &= !why[0] && !((s[0].on[0] | s[0].on[1]) & SPELL_BITS) && apart == 0 && same(&s[0], &s[1]);
    snprintf(text, sizeof text,
             "Chaos in %s: the %d effects one after the other, then the first again with nothing else left [%s] %s; "
             "%d times with the machines apart; gravity %.3f of %.3f, reversed %d, spells %x %x",
             where, effects, s[0].name, why, apart, s[0].gravity, base[0].gravity, s[0].reversed,
             s[0].on[0] & SPELL_BITS, s[0].on[1] & SPELL_BITS);
    check(ok, text);
    snprintf(text, sizeof text, "Chaos in %s, every effect after the one before", where);
    clean(text);
    stop(e, rom, romSize);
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

/* One effect from frame 60, turn after turn: `pick` names it in the script. The same inputs in each run. */
static float enemy_run(Engine *e, const void *boot, const char *name, int *n) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char pick[80];
    const char *const subst[] = {"local GRACE = 200",
                                 "local GRACE = 60",
                                 "local LATEST = 400",
                                 "local LATEST = 60",
                                 "local pick = effect_on(n)",
                                 pick,
                                 NULL};
    char text[200];
    float sum;
    snprintf(pick, sizeof pick, "local pick = %d", effect_index(name) + 1);
    still = 0;
    if (!start(e, boot, ATLANTIS1, CHAOS_SCRIPT, subst, ""))
        return 0;
    sum = path(100, 170, n);
    snprintf(text, sizeof text, "Chaos, enemies with %s", name);
    clean(text);
    stop(e, rom, romSize);
    return sum;
}

/* The enemies' paths over the same frames with First Person, which leaves them alone, and with Fast, Hyper, Slow and
   Frozen Enemies. */
static void chaos_enemies(Engine *e, const void *boot) {
    int n[5] = {0};
    float own = enemy_run(e, boot, "First Person", &n[0]);
    float fast = enemy_run(e, boot, "Fast Enemies", &n[1]);
    float hyper = enemy_run(e, boot, "Hyper Enemies", &n[2]);
    float slow = enemy_run(e, boot, "Slow Enemies", &n[3]);
    float frozen = enemy_run(e, boot, "Frozen Enemies", &n[4]);
    char text[300];
    snprintf(text, sizeof text,
             "Chaos: the %d enemies' paths in 70 frames: %.1f as they are, %.1f fast, %.1f hyper, %.1f slow, %.1f "
             "frozen",
             n[0], own, fast, hyper, slow, frozen);
    check(n[0] == n[1] && n[0] == n[4] && own > 20 && fast > 1.6f * own && hyper > 1.25f * fast &&
              slow < 0.75f * own && slow > 0.25f * own && frozen < 0.05f * own,
          text);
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
    if (!read_effects()) {
        printf("FAIL the Chaos script's effects are read\n");
        return 1;
    }
    if (!*only || strstr(only, "seed"))
        chaos_seeded(e, boot);
    if (!*only || strstr(only, "turns"))
        chaos_turns(e, boot);
    if (!*only || strstr(only, "ends"))
        chaos_ends(e, boot);
    if (!*only || strstr(only, "pass")) {
        chaos_pass(e, boot, ATLANTIS1, "Atlantis 1");
        chaos_pass(e, boot, 13, "Atlantis's boss level");
    }
    if (!*only || strstr(only, "enemies"))
        chaos_enemies(e, boot);
    printf("%s the extra game-mode packs keep their rules and the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
