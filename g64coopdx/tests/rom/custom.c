/* The custom options (weemitt's g64custom.c, the table in g64customdef.h) with the real game, with the ROM.
 *
 * A host and up to three players run in one process over a simulated network that delays and loses messages, as in
 * rules.c. The options are the session's: every machine builds its games with them (g64_instances_custom).
 *   - The defaults: the options' hash is 0, and the gravity is the level's own.
 *   - Each option at its lowest and highest value, with two players in Atlantis 1: both games have the value, their
 *     hashes are equal, and no machine is told of a desync. GRAVITY's ends give a quarter and four times the level's
 *     gravity.
 *   - Many options at once, with two players and a late joiner: the late joiner's game has the options, and every
 *     hash check matches.
 *   - Values out of range are clamped before a game is built.
 *   - A machine whose game has other options than the host's: the host's hash checks find mismatches.
 *   - DAMAGE at ONE HIT (the pack One Hit before): a hurt sends the glove back to the level's start with full health;
 *     a death counts as a hit; both gloves that die come back at the start.
 *   - KEEP BALL (the pack Best Friends before): Z doesn't let go of the ball; a glove away from its ball shows the
 *     seconds left over its ball and dies after BALL TIME, with a life taken; it comes back with the ball. Without the
 *     option, Z lets go of it.
 *   - FIRST PERSON at SPINNING and STEADY (the packs First Person and First Person (Steady) before): both games have
 *     the mode.
 *   - Changes during the game (g64_ihost_set_custom, the pause menu's Custom), with two players and a late joiner:
 *     every game has each change a few frames later; the late joiner's game starts with the changes made before it
 *     came, and has the next ones; options turned off take their cheats and spell away; a joiner's forged change, as
 *     the event's bytes sent to the host, changes nothing. Every hash check matches.
 *   - The next game's setup in the waiting room: a host session and two joiners over this machine's UDP, back in the
 *     lobby after a game. The host changes the pack to Flood (packs/flood) with the players in, the start level and
 *     the custom options. Each joiner sees the setup in the room's list, downloads the pack and reads it as the
 *     online program does, and the next start gives every machine the host's values. The game built from a joiner's
 *     values and downloaded script, with two players, matches at every hash check.
 *
 * Usage: custom ROM [PART]. Without a ROM file it prints that it was skipped and exits with 0. make custom runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"
#include "../../src/client/bankranges.h"
#include "../../src/client/pack.h"
#include "../../src/net/udp.h"
#include "../../src/session/session.h"
#include "../../weemitt/src/game/g64customdef.h"

int G64Level(void);
int G64PlayerDying(int p);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64PlayerHealth(int p);
int G64PlayerLives(int p);
int G64GatePosition(int k, float *x, float *y, float *z);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
const char *G64LuaBallText(int player);
int G64RulesHasBall(int p);
int G64CustomGet(int i);
int G64CustomOn(void);
unsigned int G64CustomHash(void);
float G64CustomTestGravity(void);
int G64FirstPerson(void);
int G64HasPlayer(int p);
unsigned int G64CustomTestCheats(void);

enum { ATLANTIS1 = 10 };

#define MAX_PLAYERS 3
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define Z_BUTTON 0x2000

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count, places;
static uint32_t now, rng = 13579;
static g64_ihost *host;
static g64_iclient *player[MAX_PLAYERS];
static int ids[MAX_PLAYERS];
static int failed;
/* Frames in which player 0 holds Z: from zFrom, for zFrames frames. */
static uint32_t zFrom, zFrames;
/* 1 while player 1 walks now and then. The tests of the rules that move gloves keep it still. */
static int walking;
/* The level of the next start. */
static int level = ATLANTIS1;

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
        else if (p->to < places && player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* Player 1's stick moves inside the game's dead zone, and now and then walks (walking): the other machines' guesses about it
   are sometimes wrong, and the games go back and run frames again. Player 0 holds Z when the test asks. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1) {
        if (walking && (f / 60) % 4 == 3)
            in.y = 70;
        else
            in.x = (int8_t)((f / 13) % 2 ? 3 : -3);
    }
    if (p == 0 && f >= zFrom && f < zFrom + zFrames)
        in.buttons = Z_BUTTON;
    return in;
}

static void run(int frames) {
    int p;
    while (frames-- > 0) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < places; p++)
            if (player[p])
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
    }
}

/* A script of the test's lines alone, after the ROM's bytes, as the game reads a pack's script. NULL for none. */
static uint8_t *withScript;

/* A game in the level for n places, of which members play from the start, with the options values (NULL for the
   defaults). */
static int start(Engine *e, const void *boot, int n, unsigned members, const short *values, const char *script) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    int p, ok = 1;
    if (script) {
        size_t size = strlen(script);
        withScript = malloc(romSize + size);
        if (!withScript) {
            check(0, "out of memory");
            return 0;
        }
        memcpy(withScript, rom, romSize);
        memcpy(withScript + romSize, script, size);
        engine_set_rom(e, withScript, romSize + size);
        g64_instances_pack_script((unsigned)romSize, (unsigned)size);
    }
    g64_instances_custom(values);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    places = n;
    zFrom = zFrames = 0;
    walking = !script;
    host = g64_ihost_new_with(e, boot, n, members, none, level, DEADLINE, host_send, NULL);
    for (p = 0; p < n; p++) {
        ids[p] = p;
        player[p] = NULL;
        if ((members >> p) & 1) {
            player[p] = g64_iclient_new_with(e, boot, n, members, none, p, level, WINDOW, DEADLINE, player_send,
                                             &ids[p]);
            ok &= player[p] != NULL;
        }
    }
    return host && ok;
}

static void join(Engine *e, const void *boot, int p, unsigned members) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    player[p] = g64_iclient_new_with(e, boot, places, members, none, p, ATLANTIS1, WINDOW, DEADLINE, player_send,
                                     &ids[p]);
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < places; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_custom(NULL);
    if (withScript) {
        g64_instances_pack_script(0, 0);
        engine_set_rom(e, rom, romSize);
        free(withScript);
        withScript = NULL;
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

/* No desync, enough hash checks, none that differ. The lighter form for short runs asks for fewer checks. */
static int exact(int checks, char *text, size_t size, const char *what) {
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < places; p++)
        if (player[p]) {
            desyncs += g64_iclient_desyncs(player[p]);
            again += g64_iclient_rollback_frames(player[p]);
        }
    snprintf(text, size, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    return desyncs == 0 && (int)g64_ihost_hash_matches(host) >= checks && g64_ihost_hash_mismatches(host) == 0 &&
           again > 0;
}

static void clean(const char *what) {
    char text[300];
    check(exact(20, text, sizeof text, what), text);
}

static float dist(const float *a, const float *b) {
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

/* ---- The defaults, each option's ends, many at once */

static float levelGravity;

static void defaults(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[200];
    unsigned h[2] = {1, 1};
    int p, on = 0;
    if (!start(e, boot, 2, 3u, NULL, NULL))
        return;
    run(300);
    for (p = 0; p < 2; p++) {
        if (!in_game(p))
            continue;
        h[p] = G64CustomHash();
        on |= G64CustomOn();
        if (p == 0)
            levelGravity = G64CustomTestGravity();
    }
    snprintf(text, sizeof text, "the defaults: the options' hashes %08x %08x, the level's gravity %.3f", h[0], h[1],
             levelGravity);
    check(h[0] == 0 && h[1] == 0 && !on && levelGravity != 0.0f, text);
    clean("the defaults with two players");
    stop(e, rom, romSize);
}

static void one_end(Engine *e, const void *boot, int i, int v) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char value[24], what[120], text[400];
    short values[G64C_COUNT];
    unsigned h[2] = {0, 1};
    int p, got[2] = {-1, -1}, ok;
    float g = 0.0f;
    g64_custom_defaults(values);
    values[i] = (short)v;
    if (!start(e, boot, 2, 3u, values, NULL))
        return;
    run(240);
    for (p = 0; p < 2; p++)
        if (in_game(p)) {
            got[p] = G64CustomGet(i);
            h[p] = G64CustomHash();
            if (p == 0)
                g = G64CustomTestGravity();
        }
    g64_custom_text(i, v, value, sizeof value);
    snprintf(what, sizeof what, "%s %s", g64CustomDefs[i].label, value);
    ok = exact(5, text, sizeof text, what);
    ok &= got[0] == v && got[1] == v && h[0] == h[1] && (h[0] != 0) == (v != g64CustomDefs[i].def);
    /* GRAVITY: the level's gravity times the factor. */
    if (i == G64C_GRAVITY)
        ok &= fabsf(g - levelGravity * (float)v / 100.0f) < fabsf(levelGravity) * 0.001f;
    snprintf(text + strlen(text), sizeof text - strlen(text), "; both games %d %d, hashes %08x %08x%s", got[0],
             got[1], h[0], h[1], i == G64C_GRAVITY ? "; gravity" : "");
    if (i == G64C_GRAVITY)
        snprintf(text + strlen(text), sizeof text - strlen(text), " %.3f", g);
    check(ok, text);
    stop(e, rom, romSize);
}

static void ends(Engine *e, const void *boot) {
    int i;
    for (i = 0; i < G64C_COUNT; i++) {
        one_end(e, boot, i, g64CustomDefs[i].min);
        one_end(e, boot, i, g64CustomDefs[i].max);
    }
}

/* Many options at once: the moves, the enemies, the ball, the view and the advanced options. */
static void many_values(short *v) {
    g64_custom_defaults(v);
    v[G64C_GRAVITY] = 150;
    v[G64C_GLOVE_SPEED] = 175;
    v[G64C_JUMP] = 125;
    v[G64C_BALL_SPEED] = 200;
    v[G64C_THROW] = 250;
    v[G64C_ENEMIES] = G64C_ENEMIES_FAST;
    v[G64C_DAMAGE] = G64C_DAMAGE_NONE;
    v[G64C_BEARING] = 0;
    v[G64C_POWER_BALL] = 1;
    v[G64C_FIRST_PERSON] = 2;
    v[G64C_MIRROR] = 1;
    v[G64C_ACCEL] = 75;
    v[G64C_BALL_ACCEL] = 300;
    v[G64C_SLIPPERY] = 1;
    v[G64C_CONTROLS] = 4;
    v[G64C_CAMERA] = 9;
    v[G64C_GLOVE_LOOK] = 6;
    v[G64C_ENEMY_LOOK] = 1;
    v[G64C_BIG_BALL] = 1;
    v[G64C_MAD_GARIBS] = 1;
    v[G64C_SPELL] = 2;
}

static void many(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT];
    char text[300];
    int i, ok = 1;
    unsigned h[3] = {0, 0, 0};
    many_values(values);
    if (!start(e, boot, 3, 3u, values, NULL))
        return;
    run(300);
    join(e, boot, 2, 3u);
    run(500);
    for (i = 0; i < G64C_COUNT; i++)
        ok &= in_game(2) && G64CustomGet(i) == values[i];
    for (i = 0; i < 3; i++)
        if (in_game(i))
            h[i] = G64CustomHash();
    snprintf(text, sizeof text,
             "many options at once: the late joiner's game has them (%d), in the level (%d); hashes %08x %08x %08x", ok,
             G64HasPlayer(2), h[0], h[1], h[2]);
    check(ok && G64HasPlayer(2) && h[0] != 0 && h[0] == h[1] && h[1] == h[2], text);
    clean("many options at once, with two players and a late joiner");
    stop(e, rom, romSize);
}

/* Values out of range: each comes into the game clamped to its option's range and steps. */
static void clamped(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT];
    char text[200];
    int i, ok = 1;
    for (i = 0; i < G64C_COUNT; i++)
        values[i] = (short)(i & 1 ? -32768 + i : 32767 - i);
    values[G64C_GRAVITY] = 133;
    if (!start(e, boot, 2, 3u, values, NULL))
        return;
    run(120);
    ok = in_game(1);
    for (i = 0; i < G64C_COUNT; i++) {
        int want = i == G64C_GRAVITY ? 125 : i & 1 ? g64CustomDefs[i].min : g64CustomDefs[i].max;
        if (G64CustomGet(i) != want) {
            ok = 0;
            snprintf(text, sizeof text, "values out of range: %s is %d, not %d", g64CustomDefs[i].label,
                     G64CustomGet(i), want);
            check(0, text);
        }
    }
    check(ok, "values out of range are clamped to their options' ranges and steps");
    stop(e, rom, romSize);
}

/* A machine whose game has other options than the host's: as a client that changed its own. The hash checks see it. */
static void other(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    uint32_t none[16][2];
    short values[G64C_COUNT];
    char text[200];
    g64_custom_defaults(values);
    values[G64C_GRAVITY] = 200;
    memset(none, 0, sizeof none);
    /* Machine 0 and the host with GRAVITY at 2X; machine 1 builds its game with the defaults. */
    if (!start(e, boot, 2, 3u, values, NULL))
        return;
    g64_iclient_free(player[1]);
    g64_instances_custom(NULL);
    player[1] = g64_iclient_new_with(e, boot, 2, 3u, none, 1, ATLANTIS1, WINDOW, DEADLINE, player_send, &ids[1]);
    run(400);
    snprintf(text, sizeof text, "a machine with other options: %u hash checks, %u mismatches, %u desyncs",
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host),
             g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]));
    check(g64_ihost_hash_mismatches(host) > 0 || g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]) > 0,
          text);
    stop(e, rom, romSize);
}

/* ---- DAMAGE: ONE HIT */

/* The test's lines: at frame 100 player 1's place is kept; at frame 200 its glove is put 150 along x from there, and
   at frame 205 it is hurt. At frames 400 and 405 both gloves die. */
static const char oneHitLines[] =
    "testSx, testSy, testSz, testDeaths = 0, 0, 0, 0\n"
    "function on_death(p) testDeaths = testDeaths + 1 end\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f == 100 and game.has_player(1) then testSx, testSy, testSz = game.pos(1) end\n"
    "  if f == 200 and game.has_player(1) then game.place(1, testSx + 150, testSy + 10, testSz) end\n"
    "  if f == 205 and game.has_player(1) then game.hurt(1) end\n"
    "  if f == 400 and game.has_player(0) then game.kill(0) end\n"
    "  if f == 405 and game.has_player(1) then game.kill(1) end\n"
    "end\n";

static void one_hit(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT];
    char text[300];
    float at[3], at0[3], gate0[3], moved[3];
    int health;
    g64_custom_defaults(values);
    values[G64C_DAMAGE] = G64C_DAMAGE_ONE_HIT;
    if (!start(e, boot, 2, 3u, values, oneHitLines))
        return;
    run(320);
    in_game(1);
    G64GatePosition(0, &gate0[0], &gate0[1], &gate0[2]);
    G64PlayerPosition(1, &at[0], &at[1], &at[2]);
    moved[0] = (float)G64LuaGlobal("testSx") + 150;
    moved[1] = (float)G64LuaGlobal("testSy");
    moved[2] = (float)G64LuaGlobal("testSz");
    health = G64PlayerHealth(1);
    snprintf(text, sizeof text,
             "ONE HIT: player 1, put %.0f from the level's start, is hurt and goes back: %.0f from the start, health %d; "
             "text [%s]",
             dist(moved, gate0), dist(at, gate0), health, G64LuaShown(1));
    check(dist(moved, gate0) > 120 && dist(at, gate0) < 60 && health == 3 && strstr(G64LuaShown(1), "Hits 1") != NULL,
          text);
    run(400);
    in_game(1);
    G64PlayerPosition(0, &at0[0], &at0[1], &at0[2]);
    G64PlayerPosition(1, &at[0], &at[1], &at[2]);
    snprintf(text, sizeof text,
             "ONE HIT: both gloves die and come back at the start: dying %d %d, %.0f and %.0f from it, %.0f deaths; "
             "text [%s]",
             G64PlayerDying(0), G64PlayerDying(1), dist(at0, gate0), dist(at, gate0), G64LuaGlobal("testDeaths"),
             G64LuaShown(1));
    check(!G64PlayerDying(0) && !G64PlayerDying(1) && dist(at0, gate0) < 60 && dist(at, gate0) < 60 &&
              G64LuaGlobal("testDeaths") == 2 && strstr(G64LuaShown(1), "Hits 2") != NULL,
          text);
    clean("ONE HIT with two players");
    stop(e, rom, romSize);
}

/* ---- KEEP BALL */

/* The test's lines: deaths, frames with the ball and the lives are counted. Both gloves take their balls first. From
   frame 140 to 220, player 0 holds Z (the test's controller). At frame 300 player 1's glove is put 300 from its ball,
   and stays there for 30 frames. */
static const char keepLines[] =
    "testDeaths, testHas0, testHasAfter, testLives1, testHas1, testDeathAt = 0, 0, 0, -1, -1, -1\n"
    "function on_death(p)\n"
    "  if p == 1 then testDeaths = testDeaths + 1; if testDeathAt < 0 then testDeathAt = game.frame() end end\n"
    "end\n"
    "local testAt\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f >= 20 and f < 40 then\n"
    "    for p = 0, 1 do\n"
    "      local x, y, z = game.ball_pos(p)\n"
    "      if x and not game.has_ball(p) then game.place(p, x, y + 12, z) end\n"
    "    end\n"
    "  end\n"
    "  if f < 140 and game.has_ball(0) then testHas0 = testHas0 + 1 end\n"
    "  if f >= 140 and f < 240 and game.has_ball(0) then testHasAfter = testHasAfter + 1 end\n"
    "  if f == 290 then testLives1 = game.lives(1) end\n"
    "  if f == 299 then testHas1 = game.has_ball(1) and 1 or 0 end\n"
    "  if f == 300 and game.has_player(1) then\n"
    "    local x, y, z = game.pos(1)\n"
    "    testAt = {x + 300, y + 10, z}\n"
    "  end\n"
    "  if testAt and f >= 300 and f < 330 and game.has_player(1) then\n"
    "    game.place(1, testAt[1], testAt[2], testAt[3])\n"
    "  end\n"
    "end\n";

static void keep_ball(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT];
    char text[400];
    g64_custom_defaults(values);
    values[G64C_KEEP_BALL] = 1;
    if (!start(e, boot, 2, 3u, values, keepLines))
        return;
    zFrom = 140;
    zFrames = 80;
    run(260);
    in_game(0);
    snprintf(text, sizeof text,
             "KEEP BALL: player 0 has the ball (%.0f frames before Z) and keeps it while Z is held (%.0f of 100 frames)",
             G64LuaGlobal("testHas0"), G64LuaGlobal("testHasAfter"));
    check(G64LuaGlobal("testHas0") > 0 && G64LuaGlobal("testHasAfter") == 100, text);
    /* Frame 330: player 1 has been without the ball for 30 frames. The seconds left show over the ball. */
    run(70);
    in_game(1);
    snprintf(text, sizeof text, "KEEP BALL: the seconds over player 1's ball [%s], over player 0's [%s]",
             G64LuaBallText(1), G64LuaBallText(0));
    check(strcmp(G64LuaBallText(1), "2") == 0 && G64LuaBallText(0)[0] == 0, text);
    run(130);
    in_game(1);
    snprintf(text, sizeof text,
             "KEEP BALL: player 1's glove has its ball (%.0f), is put away from it at frame 300 and dies at frame %.0f "
             "(%.0f deaths, lives %.0f then %d)",
             G64LuaGlobal("testHas1"), G64LuaGlobal("testDeathAt"), G64LuaGlobal("testDeaths"),
             G64LuaGlobal("testLives1"), G64PlayerLives(1));
    check(G64LuaGlobal("testHas1") == 1 && G64LuaGlobal("testDeathAt") >= 355 && G64LuaGlobal("testDeathAt") <= 366 &&
              G64LuaGlobal("testDeaths") == 1 && G64PlayerLives(1) == (int)G64LuaGlobal("testLives1") - 1,
          text);
    run(300);
    in_game(1);
    snprintf(text, sizeof text, "KEEP BALL: player 1 comes back with the ball and keeps it (%.0f deaths, has the ball %d)",
             G64LuaGlobal("testDeaths"), G64RulesHasBall(1));
    check(G64LuaGlobal("testDeaths") == 1 && G64RulesHasBall(1) == 1, text);
    clean("KEEP BALL with two players");
    stop(e, rom, romSize);

    /* Without the option, Z lets go of the ball. */
    if (!start(e, boot, 2, 3u, NULL, keepLines))
        return;
    zFrom = 140;
    zFrames = 80;
    run(260);
    in_game(0);
    snprintf(text, sizeof text, "KEEP BALL off: Z lets go of the ball (%.0f frames before, %.0f of 100 after)",
             G64LuaGlobal("testHas0"), G64LuaGlobal("testHasAfter"));
    check(G64LuaGlobal("testHas0") > 0 && G64LuaGlobal("testHasAfter") < 50, text);
    stop(e, rom, romSize);

    /* A glove that hasn't had its ball yet loses nothing: in the hubs after the first one the ball is out of play, and
       in Atlantis 1 it lies loose. Nobody presses a button. */
    {
        static const int levels[] = {1, 10};
        int k;
        for (k = 0; k < 2; k++) {
            level = levels[k];
            if (start(e, boot, 2, 3u, values, NULL)) {
                walking = 0;
                run(400);
                in_game(1);
                snprintf(text, sizeof text, "KEEP BALL: nobody dies in level %d before they have the ball (lives %d and %d)",
                         level, G64PlayerLives(0), G64PlayerLives(1));
                check(G64PlayerLives(0) == 5 && G64PlayerLives(1) == 5, text);
                clean("KEEP BALL without a ball");
            }
            stop(e, rom, romSize);
        }
        level = ATLANTIS1;
    }
}

/* ---- FIRST PERSON */

static void first_person(Engine *e, const void *boot, int mode, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT];
    char text[240];
    int p, ok = 1;
    unsigned h[2] = {0, 1};
    g64_custom_defaults(values);
    values[G64C_FIRST_PERSON] = (short)mode;
    if (!start(e, boot, 2, 3u, values, NULL))
        return;
    run(300);
    for (p = 0; p < 2; p++) {
        ok &= in_game(p) && G64FirstPerson() == mode;
        h[p] = G64CustomHash();
    }
    snprintf(text, sizeof text, "FIRST PERSON %s: both games have the mode (%d), and their hashes hold it (%08x %08x)",
             name, mode, h[0], h[1]);
    check(ok && h[0] != 0 && h[0] == h[1], text);
    snprintf(text, sizeof text, "FIRST PERSON %s in Atlantis 1", name);
    clean(text);
    stop(e, rom, romSize);
}

/* ---- Changes during the game */

/* 1 when machine p's game has every value of v. */
static int has_values(int p, const short *v) {
    int i;
    if (!in_game(p))
        return 0;
    for (i = 0; i < G64C_COUNT; i++)
        if (G64CustomGet(i) != v[i])
            return 0;
    return 1;
}

static void live(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    short values[G64C_COUNT], hostNow[G64C_COUNT];
    char text[300];
    unsigned cheats = 0;
    int ok;
    if (!start(e, boot, 3, 3u, NULL, NULL))
        return;
    run(200);
    /* A joiner's forged change: the event's bytes as a message to the host, which takes no change from a joiner. */
    {
        const uint8_t forged[4] = {0x09, G64C_GRAVITY, 0x90, 0x01};
        queue(1, -1, forged, sizeof forged);
    }
    run(60);
    g64_ihost_custom(host, hostNow);
    g64_custom_defaults(values);
    check(has_values(0, values) && has_values(1, values) && !memcmp(hostNow, values, sizeof values),
          "a joiner's forged change of a custom option changes nothing");
    /* The host's changes: many options, all at once as the host's own value. */
    many_values(values);
    g64_ihost_set_custom(host, values);
    run(200);
    ok = has_values(0, values) && has_values(1, values);
    cheats = in_game(0) ? G64CustomTestCheats() : 0;
    check(ok && (cheats & (1u << 9)) && (cheats & (1u << 13)),
          "the host's changes during the game: both games have every value a few frames later, with their cheats");
    /* A late joiner, then more changes: options back to their defaults take their cheats and spell away. */
    join(e, boot, 2, 3u);
    run(400);
    check(has_values(2, values) && G64HasPlayer(2), "the late joiner's game starts with the changes made before");
    values[G64C_GRAVITY] = 50;
    values[G64C_BIG_BALL] = 0;
    values[G64C_MAD_GARIBS] = 0;
    values[G64C_SPELL] = 0;
    values[G64C_POWER_BALL] = 0;
    values[G64C_DAMAGE] = G64C_DAMAGE_ONE_HIT;
    values[G64C_KEEP_BALL] = 1;
    g64_ihost_set_custom(host, values);
    run(300);
    ok = has_values(0, values) && has_values(1, values) && has_values(2, values);
    /* The machines stand at different frames here, and One Hit's and Keep ball's state counts frames: the host's hash
       checks compare them at equal frames (clean, below). */
    cheats = in_game(2) ? G64CustomTestCheats() : ~0u;
    snprintf(text, sizeof text,
             "the next changes reach all three games (%d); BIG BALL, MAD GARIBS and the power ball off (cheats %08x)", ok,
             cheats);
    check(ok && !(cheats & (1u << 9)) && !(cheats & (1u << 13)) && !(cheats & (1u << 4)), text);
    /* Every option back to its default: the options' hash is 0 again once their state is done. */
    g64_ihost_set_custom(host, NULL);
    run(200);
    g64_custom_defaults(values);
    ok = has_values(0, values) && has_values(1, values) && has_values(2, values);
    check(ok, "every option back to its default during the game");
    clean("custom options changed during the game, with two players and a late joiner");
    stop(e, rom, romSize);
}

/* ---- The next game's setup in the waiting room */

#define LOBBY_ROM 0x6c6f6262u
#define LOBBY_BUILD 0x62756c64u

static void pump(g64_session *h, g64_session **j, int joiners, uint32_t *clock, int rounds) {
    int i, k;
    for (i = 0; i < rounds; i++) {
        *clock += 10;
        g64_session_poll(h, *clock, NULL, NULL);
        for (k = 0; k < joiners; k++)
            g64_session_poll(j[k], *clock, NULL, NULL);
    }
}

static void lobby(Engine *e, const void *boot) {
    static const g64_pack_banks banks = {g64_bank_exists, NULL, NULL};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    net_socket *hs, *js[2];
    g64_session *h, *j[2];
    g64_pack pk, got[2];
    g64_pack_offer info;
    net_addr to;
    uint8_t *blob;
    size_t blobSize;
    short values[G64C_COUNT], seen[G64_SESSION_CUSTOM];
    char err[200], name[G64_PACK_NAME_MAX + 1], *script = NULL;
    uint32_t clock = 1;
    int k, i, level = -1, flags = -1, ok;
    memset(&pk, 0, sizeof pk);
    memset(got, 0, sizeof got);
    pk.level = got[0].level = got[1].level = -1;
    if (g64_pack_load("packs/flood", &banks, &pk, err, sizeof err) != 0 || !pk.script) {
        check(0, "the pack Flood loads from packs/flood");
        return;
    }
    blob = g64_pack_blob(&pk, &blobSize);
    memset(&info, 0, sizeof info);
    snprintf(info.name, sizeof info.name, "%s", pk.name);
    info.manifestSize = pk.manifestSize;
    info.levSize = pk.levSize;
    info.scriptSize = pk.scriptSize;
    info.modelsSize = pk.modelsSize;
    net_init();
    hs = net_open(0, err, sizeof err);
    memset(&to, 0, sizeof to);
    to.family = 4, to.ip[0] = 127, to.ip[3] = 1, to.port = net_port(hs);
    /* Four places and two joiners: a full room would start at once. */
    h = g64_session_host(hs, 4, LOBBY_ROM, 0, DEADLINE);
    g64_session_set_build(h, LOBBY_BUILD);
    g64_session_send_pack(h, NULL, NULL);
    for (k = 0; k < 2; k++) {
        js[k] = net_open(0, err, sizeof err);
        j[k] = g64_session_join(js[k], &to, LOBBY_ROM, k ? "two" : "one");
        g64_session_set_build(j[k], LOBBY_BUILD);
    }
    pump(h, j, 2, &clock, 100);
    g64_session_begin(h);
    pump(h, j, 2, &clock, 30);
    ok = g64_session_poll(j[1], clock, NULL, NULL) == G64_SESSION_STARTED && g64_session_lobby(h) == 1;
    pump(h, j, 2, &clock, 30);
    check(ok && g64_session_joined(h) == 3, "lobby: a first game, then the host and two joiners in the lobby");
    /* The host's setup for the next game, with the players in: Atlantis 1, options, and the pack Flood. */
    many_values(values);
    g64_session_set_start_level(h, ATLANTIS1);
    g64_session_set_custom(h, values);
    g64_session_set_pack_name(h, pk.name);
    check(blob && g64_session_lobby_pack(h, pk.id, &info, blob, clock) == 0, "lobby: the host changes its pack");
    pump(h, j, 2, &clock, 30);
    ok = 1;
    for (k = 0; k < 2; k++) {
        ok &= g64_session_room_setup(j[k], &level, &flags, seen, name, sizeof name) && level == ATLANTIS1 &&
              !strcmp(name, "Flood") && !memcmp(seen, values, sizeof values);
        ok &= g64_session_pack_state(j[k]) == G64_PACK_OFFERED && g64_session_pack_accept(j[k]) == 0;
    }
    check(ok, "lobby: each joiner sees the setup in the room's list and gets the offer");
    for (i = 0; i < 3000 && (g64_session_pack_state(j[0]) == G64_PACK_LOADING ||
                             g64_session_pack_state(j[1]) == G64_PACK_LOADING); i++)
        pump(h, j, 2, &clock, 1);
    ok = 1;
    for (k = 0; k < 2; k++) {
        const g64_pack_offer *o = g64_session_pack_offer(j[k]);
        ok &= g64_session_pack_state(j[k]) == G64_PACK_LOADED &&
              g64_pack_from_download(g64_session_pack_bytes(j[k]), g64_session_pack_have(j[k]), o->manifestSize,
                                     o->levSize, o->scriptSize, o->modelsSize, o->id, o->name, &banks, &got[k], err,
                                     sizeof err) == 0 &&
              got[k].scriptSize == pk.scriptSize && !memcmp(got[k].script, pk.script, pk.scriptSize);
        g64_session_pack_ready(j[k]);
    }
    pump(h, j, 2, &clock, 60);
    check(ok && g64_session_joined(h) == 3, "lobby: both joiners download Flood, read it, and count again");
    g64_session_begin(h);
    pump(h, j, 2, &clock, 30);
    ok = 1;
    for (k = 0; k < 2; k++)
        ok &= g64_session_poll(j[k], clock, NULL, NULL) == G64_SESSION_STARTED &&
              g64_session_level(j[k]) == ATLANTIS1 && !memcmp(g64_session_custom(j[k]), values, sizeof values);
    check(ok && g64_session_start_members(h) == 7u, "lobby: the next start gives every machine the host's setup");
    /* The game as a joiner builds it: its own session's values and the script it downloaded. */
    if (got[0].script) {
        script = malloc(got[0].scriptSize + 1);
        if (script) {
            memcpy(script, got[0].script, got[0].scriptSize);
            script[got[0].scriptSize] = 0;
        }
    }
    if (script && start(e, boot, 2, 3u, g64_session_custom(j[0]), script)) {
        run(600);
        check(has_values(0, values) && has_values(1, values),
              "lobby: both games have the options, with Flood's script");
        clean("the next game from the waiting room, with the new pack and options");
        stop(e, rom, romSize);
    } else {
        check(0, "lobby: the game starts from the joiner's values and script");
    }
    free(script);
    for (k = 0; k < 2; k++) {
        g64_pack_free(&got[k]);
        g64_session_free(j[k]);
        net_close(js[k]);
    }
    g64_session_free(h);
    net_close(hs);
    free(blob);
    g64_pack_free(&pk);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    const char *only = argc > 2 ? argv[2] : NULL;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (custom ROM)\n");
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
    defaults(e, boot);
    if (!only || !strcmp(only, "ends"))
        ends(e, boot);
    if (!only || !strcmp(only, "many"))
        many(e, boot);
    if (!only || !strcmp(only, "clamped"))
        clamped(e, boot);
    if (!only || !strcmp(only, "other"))
        other(e, boot);
    if (!only || !strcmp(only, "onehit"))
        one_hit(e, boot);
    if (!only || !strcmp(only, "keep"))
        keep_ball(e, boot);
    if (!only || !strcmp(only, "live"))
        live(e, boot);
    if (!only || !strcmp(only, "lobby"))
        lobby(e, boot);
    if (!only || !strcmp(only, "first")) {
        first_person(e, boot, 1, "SPINNING");
        first_person(e, boot, 2, "STEADY");
    }
    printf("%s the custom options keep the game the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
