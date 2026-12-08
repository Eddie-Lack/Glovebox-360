/* The extra game-mode packs Tethered, Hot Potato, Garib Race, One Hit and Best Friends (packs-extra/) with the real
 * game, with the ROM.
 *
 * A host and up to three players run in one process over a simulated network that delays and loses messages, as in
 * mods.c. Each pack is a script alone. The test adds a few lines to the end of the pack's script: they count what
 * happened in global variables that the test reads, and move a glove where a rule must act. Every machine runs the
 * same lines.
 *   - Tethered, Atlantis 1, three players: player 2's glove is put far from player 1's. The tie pulls the two back
 *     together, and its line shows. Alone, the screen says so, and nothing is tied. With two players, player 1 walks
 *     away for 15 seconds, without and with its ball: the tie holds it near 400 from player 0.
 *   - Hot Potato, Atlantis 1, three players: the potato passes on a touch; its timer runs out twice: one player is
 *     out, then another, and the last one in wins. The seconds left show over the holder's ball. Alone, a timeout
 *     takes a life.
 *   - Garib Race, Atlantis 1, two players, with the host's option RACE TIME at 1 minute: player 0's glove takes
 *     garibs; player 1's glove runs into it and steals one. The clock counts from 1 minute. When the time is up,
 *     player 0 wins.
 *   - One Hit, Atlantis 1, two players: player 1 is hurt and goes back to the level's start with full health. Then
 *     both gloves die, and both come back at the level's start. On one
 *     machine without the network, a ball through the level's second gate makes no checkpoint while they are off.
 *   - Best Friends, Atlantis 1, two players: Z doesn't let go of the ball. Player 1's glove is put away from its ball:
 *     the seconds left show over its ball, and three seconds later it gives up a life and dies.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: rules ROM. Without a ROM file it prints that it was skipped and exits with 0. make rules runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"

int G64Level(void);
int G64PlayerDying(int p);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
int G64PlayerHealth(int p);
int G64PlayerLives(int p);
int G64PlayerCheckpoint(int p);
int G64GatePosition(int k, float *x, float *y, float *z);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
const char *G64LuaBallText(int player);
int G64TestRuleLine(int k, float *ends);
unsigned int G64RulesHash(void);
int G64RulesHasBall(int p);
int G64ModsExitLocked(void);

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
static int count, players;
static uint32_t now, rng = 24680;
static g64_ihost *host;
static g64_iclient *player[MAX_PLAYERS];
static int ids[MAX_PLAYERS];
static int failed;
/* Frames in which player 0 holds Z: from zFrom, for zFrames frames. Frames in which the last player holds the stick
   forward: from walkFrom, for walkFrames frames. */
static uint32_t zFrom, zFrames, walkFrom, walkFrames;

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
        else if (p->to < players && player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* The last player's stick moves inside the game's dead zone: the glove stays still, but the other machines' guesses
   about it are sometimes wrong, and the games go back and run frames again. Player 0 holds Z when the test asks. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == players - 1 && p > 0) {
        if (f >= walkFrom && f < walkFrom + walkFrames)
            in.y = 80;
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
        for (p = 0; p < players; p++)
            if (player[p])
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
    }
}

/* The pack's script with the test's lines after it, as the game reads a pack's script: after the ROM's bytes. */
static uint8_t *withScript;

static int start(Engine *e, const void *boot, int n, const char *file, const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    long size;
    size_t extraSize = strlen(extra);
    int p, ok = 1;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    withScript = malloc(romSize + (size_t)size + extraSize);
    if (!withScript || fread(withScript + romSize, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
    fclose(f);
    memcpy(withScript, rom, romSize);
    memcpy(withScript + romSize + size, extra, extraSize);
    engine_set_rom(e, withScript, romSize + (size_t)size + extraSize);
    g64_instances_pack_script((unsigned)romSize, (unsigned)((size_t)size + extraSize));
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    players = n;
    zFrom = zFrames = walkFrom = walkFrames = 0;
    host = g64_ihost_new_with(e, boot, n, (1u << n) - 1, none, ATLANTIS1, DEADLINE, host_send, NULL);
    for (p = 0; p < n; p++) {
        ids[p] = p;
        player[p] =
            g64_iclient_new_with(e, boot, n, (1u << n) - 1, none, p, ATLANTIS1, WINDOW, DEADLINE, player_send, &ids[p]);
        ok &= player[p] != NULL;
    }
    return host && ok;
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < players; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    engine_set_rom(e, rom, romSize);
    free(withScript);
    withScript = NULL;
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

static void clean(const char *what) {
    char text[200];
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < players; p++) {
        desyncs += g64_iclient_desyncs(player[p]);
        again += g64_iclient_rollback_frames(player[p]);
    }
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0 &&
              (players < 2 || again > 0),
          text);
}

static float dist(const float *a, const float *b) {
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

/* ---- Tethered */

/* The test's lines for Tethered: pushes are counted. At frame 200, player 2's glove is put 500 from player 1's along
   x. The distance between them is kept at frames 201 and 300. */
static const char tetherExtra[] =
    "\ntestPushes, testD0, testD1, testSolo = 0, -1, -1, 0\n"
    "local testPush = game.push\n"
    "game.push = function(p, x, y, z) testPushes = testPushes + 1; testPush(p, x, y, z) end\n"
    "local testShow = game.show\n"
    "game.show = function(p, t, f) if t == 'Tethered: 1 player' then testSolo = testSolo + 1 end; testShow(p, t, f) end\n"
    "local function testDist()\n"
    "  local ax, ay, az = game.pos(1)\n"
    "  local bx, by, bz = game.pos(2)\n"
    "  return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f == 200 and game.has_player(2) then\n"
    "    local x, y, z = game.pos(1)\n"
    "    game.place(2, x + 500, y + 20, z)\n"
    "  end\n"
    "  testFrame()\n"
    "  if game.has_player(2) then\n"
    "    if f == 201 then testD0 = testDist() end\n"
    "    if f == 300 then testD1 = testDist() end\n"
    "  end\n"
    "end\n";

/* The test's lines for Tethered's walk: player 1 walks forward from frame 200 to 500 (the test's controller). The
   largest distance between players 0 and 1 from frame 220 on, while neither glove dies, is kept. With testGrab set,
   both gloves take their balls first. */
static const char walkExtra[] =
    "\ntestMax, testHas = 0, 0\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if testGrab and f >= 20 and f < 160 then\n"
    "    for p = 0, 1 do\n"
    "      local x, y, z = game.ball_pos(p)\n"
    "      if x and not game.has_ball(p) then game.place(p, x, y + 12, z) end\n"
    "    end\n"
    "  end\n"
    "  testFrame()\n"
    "  if f >= 220 and f < 500 and game.has_player(1) and not game.dying(0) and not game.dying(1) then\n"
    "    local ax, ay, az = game.pos(0)\n"
    "    local bx, by, bz = game.pos(1)\n"
    "    local d = math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)\n"
    "    if d > testMax then testMax = d end\n"
    "    if game.has_ball(1) then testHas = testHas + 1 end\n"
    "  end\n"
    "end\n";

static void walk(Engine *e, const void *boot, int grab) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], extra[2048];
    float a[3], b[3];
    snprintf(extra, sizeof extra, "%stestGrab = %s\n", walkExtra, grab ? "true" : "false");
    if (!start(e, boot, 2, "packs-extra/tethered/script.lua", extra))
        return;
    walkFrom = 200;
    walkFrames = 300;
    run(520);
    in_game(1);
    G64PlayerPosition(0, &a[0], &a[1], &a[2]);
    G64PlayerPosition(1, &b[0], &b[1], &b[2]);
    snprintf(text, sizeof text,
             "Tethered: player 1 walks away for 15 seconds %s: at most %.0f from player 0 (%.0f frames with the ball), "
             "%.0f at the end", grab ? "with its ball" : "without its ball", G64LuaGlobal("testMax"),
             G64LuaGlobal("testHas"), dist(a, b));
    check(G64LuaGlobal("testMax") > 300 && G64LuaGlobal("testMax") < 480 && (!grab || G64LuaGlobal("testHas") > 200),
          text);
    clean(grab ? "Tethered, a walk with the ball" : "Tethered, a walk");
    stop(e, rom, romSize);
}

static void tethered(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    float ends[6], a[3], b[3];
    char text[300];
    int shown, p, ok = 1;
    if (!start(e, boot, 3, "packs-extra/tethered/script.lua", tetherExtra))
        return;
    run(180);
    for (p = 0; p < 3; p++)
        ok &= in_game(p) && G64LuaActive() && G64Level() == ATLANTIS1;
    check(ok, "Tethered: the script runs in all three games, in Atlantis 1");
    in_game(0);
    shown = G64TestRuleLine(0, ends) && G64TestRuleLine(1, ends) && !G64TestRuleLine(2, ends);
    G64PlayerPosition(1, &a[0], &a[1], &a[2]);
    G64PlayerPosition(2, &b[0], &b[1], &b[2]);
    snprintf(text, sizeof text, "Tethered: two lines show, the second from player 1 to player 2 (%.0f and %.0f from "
             "their gloves); hash %08x", dist(ends, a), dist(ends + 3, b), G64RulesHash());
    check(shown && dist(ends, a) < 1 && dist(ends + 3, b) < 1 && G64RulesHash() != 0, text);
    run(200);
    in_game(1);
    snprintf(text, sizeof text,
             "Tethered: player 2's glove, put 500 from player 1's, is pulled back: %.0f apart, then %.0f; %.0f pushes",
             G64LuaGlobal("testD0"), G64LuaGlobal("testD1"), G64LuaGlobal("testPushes"));
    check(G64LuaGlobal("testD0") > 450 && G64LuaGlobal("testD1") > 0 && G64LuaGlobal("testD1") < 440 &&
              G64LuaGlobal("testPushes") > 0,
          text);
    clean("Tethered with three players");
    stop(e, rom, romSize);

    if (!start(e, boot, 1, "packs-extra/tethered/script.lua", tetherExtra))
        return;
    run(300);
    in_game(0);
    snprintf(text, sizeof text, "Tethered alone: no line, no push, and the text [%s]", G64LuaShown(0));
    check(!G64TestRuleLine(0, ends) && G64LuaGlobal("testPushes") == 0 && G64LuaGlobal("testSolo") > 0 &&
              strcmp(G64LuaShown(0), "Tethered: 1 player") == 0,
          text);
    clean("Tethered alone");
    stop(e, rom, romSize);

    walk(e, boot, 0);
    walk(e, boot, 1);
}

/* ---- Hot Potato */

/* The test's lines for Hot Potato: the potato's passes, the texts Out and Winner, and lives taken are counted. From
   frame 40, each glove but the potato's stands 300 from the others, along x. At frame 120 the potato's glove is put
   on the next player's glove. */
static const char potatoExtra[] =
    "\ntestHolder, testPasses, testOut, testWinner, testLives, testLives0 = -1, 0, 0, 0, 0, -1\n"
    "local testTint = game.tint_ball\n"
    "game.tint_ball = function(p, c)\n"
    "  if c then\n"
    "    if testHolder >= 0 and testHolder ~= p then testPasses = testPasses + 1 end\n"
    "    testHolder = p\n"
    "  end\n"
    "  testTint(p, c)\n"
    "end\n"
    "local testShow = game.show\n"
    "game.show = function(p, t, f)\n"
    "  if string.find(t, 'Out', 1, true) == 1 then testOut = testOut + 1 end\n"
    "  if string.find(t, 'Winner', 1, true) == 1 then testWinner = testWinner + 1 end\n"
    "  testShow(p, t, f)\n"
    "end\n"
    "local testTake = game.take_life\n"
    "game.take_life = function(p) local r = testTake(p); if r then testLives = testLives + 1 end; return r end\n"
    "local testStart = {}\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f == 30 then testLives0 = game.lives(0) or -1 end\n"
    "  if f == 40 then\n"
    "    for p = 0, 15 do\n"
    "      if game.has_player(p) then testStart[p] = {game.pos(p)} end\n"
    "    end\n"
    "  end\n"
    "  if f >= 40 and f % 10 == 0 then\n"
    "    for p = 0, 15 do\n"
    "      local s = testStart[p]\n"
    "      if s and game.has_player(p) and p ~= testHolder and not game.dying(p) then\n"
    "        game.place(p, s[1] + 300 * p, s[2], s[3])\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  if f == 120 and testHolder >= 0 then\n"
    "    local q = (testHolder + 1) % 3\n"
    "    if game.has_player(q) then\n"
    "      local x, y, z = game.pos(q)\n"
    "      game.place(testHolder, x, y, z)\n"
    "    end\n"
    "  end\n"
    "  testFrame()\n"
    "end\n";

static void potato(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    if (!start(e, boot, 3, "packs-extra/hot-potato/script.lua", potatoExtra))
        return;
    run(200);
    in_game(0);
    snprintf(text, sizeof text, "Hot Potato: the potato passed on a touch (%.0f passes); text [%s]",
             G64LuaGlobal("testPasses"), G64LuaShown(0));
    check(G64LuaGlobal("testPasses") >= 1 && strstr(G64LuaShown(0), "Potato") != NULL, text);
    {
        /* The potato's seconds left over the holder's ball, as the picture reads them after a step. */
        int holder = (int)G64LuaGlobal("testHolder");
        const char *over = G64LuaBallText(holder);
        snprintf(text, sizeof text, "Hot Potato: the seconds over player %d's ball [%s]", holder, over);
        check(holder >= 0 && over[0] >= '1' && over[0] <= '9' && G64LuaBallText((holder + 1) % 3)[0] == 0, text);
    }
    run(1500);
    in_game(0);
    snprintf(text, sizeof text,
             "Hot Potato: timeouts: Out shown %.0f times, Winner %.0f times, %.0f lives taken; text [%s]",
             G64LuaGlobal("testOut"), G64LuaGlobal("testWinner"), G64LuaGlobal("testLives"), G64LuaShown(0));
    check(G64LuaGlobal("testOut") > 0 && G64LuaGlobal("testWinner") > 0 && G64LuaGlobal("testLives") == 0, text);
    clean("Hot Potato with three players");
    stop(e, rom, romSize);

    if (!start(e, boot, 1, "packs-extra/hot-potato/script.lua", potatoExtra))
        return;
    run(850);
    in_game(0);
    snprintf(text, sizeof text, "Hot Potato alone: a timeout takes a life: %.0f taken, lives %.0f then %d; text [%s]",
             G64LuaGlobal("testLives"), G64LuaGlobal("testLives0"), G64PlayerLives(0), G64LuaShown(0));
    check(G64LuaGlobal("testLives") >= 1 && G64LuaGlobal("testOut") == 0 &&
              G64PlayerLives(0) == (int)G64LuaGlobal("testLives0") - (int)G64LuaGlobal("testLives"),
          text);
    clean("Hot Potato alone");
    stop(e, rom, romSize);
}

/* ---- Garib Race */

/* The test's lines for Garib Race: steals are counted. From frame 60, player 0's glove goes to each of the level's
   first 12 garibs in turn, one every 3 frames. At frame 150, player 1's glove is put on player 0's. */
static const char raceExtra[] =
    "\ntestSteals, testGaribs0 = 0, 0\n"
    "local testShow = game.show\n"
    "game.show = function(p, t, f)\n"
    "  if string.find(t, 'Stole', 1, true) == 1 then testSteals = testSteals + 1 end\n"
    "  testShow(p, t, f)\n"
    "end\n"
    "local testGarib = on_garib\n"
    "function on_garib(p) if p == 0 then testGaribs0 = testGaribs0 + 1 end; testGarib(p) end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f >= 60 and f < 96 and f % 3 == 0 and game.has_player(0) then\n"
    "    local x, y, z = game.garib((f - 60) // 3)\n"
    "    if x then game.place(0, x, y, z) end\n"
    "  end\n"
    "  if f == 150 and game.has_player(1) then\n"
    "    local x, y, z = game.pos(0)\n"
    "    game.place(1, x, y, z)\n"
    "  end\n"
    "  testFrame()\n"
    "end\n";

static void race(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], want[40];
    int locked;
    if (!start(e, boot, 2, "packs-extra/garib-race/script.lua", raceExtra))
        return;
    /* RACE TIME, the script's option 0, at 1 minute: the race ends at frame 1200. */
    g64_ihost_set_option(host, 0, 1);
    run(260);
    in_game(1);
    locked = G64ModsExitLocked();
    snprintf(text, sizeof text,
             "Garib Race: player 0 took %.0f garibs; player 1 ran into player 0 and stole one (%.0f steal texts); the "
             "exit is locked; the clock counts from 1 minute: text [%s]",
             G64LuaGlobal("testGaribs0"), G64LuaGlobal("testSteals"), G64LuaShown(1));
    check(G64LuaGlobal("testGaribs0") >= 3 && G64LuaGlobal("testSteals") == 1 && locked &&
              strstr(G64LuaShown(1), "P2 1") != NULL && strncmp(G64LuaShown(1), "0:4", 3) == 0,
          text);
    run(1100);
    in_game(0);
    snprintf(want, sizeof want, "Winner P1  %.0f", G64LuaGlobal("testGaribs0") - 1);
    snprintf(text, sizeof text, "Garib Race: the time is up and player 0 wins: text [%s], the exit open (%d)",
             G64LuaShown(0), !G64ModsExitLocked());
    check(strcmp(G64LuaShown(0), want) == 0 && !G64ModsExitLocked(), text);
    clean("Garib Race with two players");
    stop(e, rom, romSize);
}

/* ---- One Hit */

/* The test's lines for One Hit: new starts and checkpoints are counted. At frame 200 player 1's glove is put 150
   along x from where it was at frame 100, and at frame 205 it is hurt. At frames 400 and 405 both gloves die. */
static const char oneHitExtra[] =
    "\ntestStarts, testCheckpoints, testSx, testSy, testSz, testHealth = 0, 0, 0, 0, 0, -1\n"
    "local testStart = game.to_start\n"
    "game.to_start = function(p) local r = testStart(p); if r then testStarts = testStarts + 1 end; return r end\n"
    "function on_checkpoint(p) testCheckpoints = testCheckpoints + 1 end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f == 100 and game.has_player(1) then testSx, testSy, testSz = game.pos(1) end\n"
    "  if f == 200 and game.has_player(1) then\n"
    "    game.place(1, testSx + 150, testSy + 10, testSz)\n"
    "  end\n"
    "  if f == 205 and game.has_player(1) then game.hurt(1) end\n"
    "  if f == 400 and game.has_player(0) then game.kill(0) end\n"
    "  if f == 405 and game.has_player(1) then game.kill(1) end\n"
    "  testFrame()\n"
    "  if f == 206 then testHealth = game.health(1) end\n"
    "end\n";

static void one_hit(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    float at[3], at0[3], gate0[3], moved[3];
    int health;
    if (!start(e, boot, 2, "packs-extra/one-hit/script.lua", oneHitExtra))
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
             "One Hit: player 1, put %.0f from the level's start, is hurt and goes back: %.0f new starts, %.0f from the "
             "start, health %d; text [%s]",
             dist(moved, gate0), G64LuaGlobal("testStarts"), dist(at, gate0), health, G64LuaShown(1));
    check(G64LuaGlobal("testStarts") == 1 && dist(moved, gate0) > 120 && dist(at, gate0) < 60 && health == 3 &&
              strstr(G64LuaShown(1), "Hits 1") != NULL,
          text);
    run(400);
    in_game(1);
    G64PlayerPosition(0, &at0[0], &at0[1], &at0[2]);
    G64PlayerPosition(1, &at[0], &at[1], &at[2]);
    snprintf(text, sizeof text,
             "One Hit: both gloves die and come back at the start: dying %d %d, %.0f and %.0f from it; text [%s]",
             G64PlayerDying(0), G64PlayerDying(1), dist(at0, gate0), dist(at, gate0), G64LuaShown(1));
    check(!G64PlayerDying(0) && !G64PlayerDying(1) && dist(at0, gate0) < 60 && dist(at, gate0) < 60 &&
              strstr(G64LuaShown(1), "Hits 2") != NULL,
          text);
    clean("One Hit with two players");
    stop(e, rom, romSize);

}

/* ---- Best Friends */

/* The test's lines for Best Friends: kills, lives taken and frames with the ball are counted. From frame 140 to 220,
   player 0 holds Z (the test's controller). At frame 300 player 1's glove is put 300 from its ball, and stays there. */
static const char ballExtra[] =
    "\ntestKills, testLives, testHas0, testHasAfter, testLives1, testHas1, testKillAt = 0, 0, 0, 0, -1, -1, -1\n"
    "local testKill = game.kill\n"
    "game.kill = function(p)\n"
    "  local r = testKill(p)\n"
    "  if r then testKills = testKills + 1; if testKillAt < 0 then testKillAt = game.frame() end end\n"
    "  return r\n"
    "end\n"
    "local testTake = game.take_life\n"
    "game.take_life = function(p) local r = testTake(p); if r then testLives = testLives + 1 end; return r end\n"
    "local testAt\n"
    "local testFrame = on_frame\n"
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
    "  testFrame()\n"
    "end\n";

static void ball_only(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], extra[2048];
    if (!start(e, boot, 2, "packs-extra/ball-only/script.lua", ballExtra))
        return;
    zFrom = 140;
    zFrames = 80;
    run(260);
    in_game(0);
    snprintf(text, sizeof text,
             "Best Friends: player 0 has the ball (%.0f frames before Z) and keeps it while Z is held (%.0f of 100 "
             "frames)",
             G64LuaGlobal("testHas0"), G64LuaGlobal("testHasAfter"));
    check(G64LuaGlobal("testHas0") > 0 && G64LuaGlobal("testHasAfter") == 100, text);
    /* Frame 330: player 1 has been without the ball for 30 frames. The seconds left show over the ball. */
    run(70);
    in_game(1);
    snprintf(text, sizeof text, "Best Friends: the seconds over player 1's ball [%s], over player 0's [%s]",
             G64LuaBallText(1), G64LuaBallText(0));
    check(strcmp(G64LuaBallText(1), "2") == 0 && G64LuaBallText(0)[0] == 0, text);
    run(130);
    in_game(1);
    snprintf(text, sizeof text,
             "Best Friends: player 1's glove has its ball (%.0f), is put away from it at frame 300 and dies at frame %.0f "
             "(%.0f kills, %.0f lives taken, lives %.0f then %d)",
             G64LuaGlobal("testHas1"), G64LuaGlobal("testKillAt"), G64LuaGlobal("testKills"), G64LuaGlobal("testLives"),
             G64LuaGlobal("testLives1"), G64PlayerLives(1));
    check(G64LuaGlobal("testHas1") == 1 && G64LuaGlobal("testKillAt") >= 355 && G64LuaGlobal("testKillAt") <= 365 &&
              G64LuaGlobal("testKills") == 1 && G64LuaGlobal("testLives") == 1 &&
              G64PlayerLives(1) == (int)G64LuaGlobal("testLives1") - 1,
          text);
    run(300);
    in_game(1);
    snprintf(text, sizeof text,
             "Best Friends: player 1 comes back with the ball and keeps it (%.0f kills, has the ball %d)",
             G64LuaGlobal("testKills"), G64RulesHasBall(1));
    check(G64LuaGlobal("testKills") == 1 && G64RulesHasBall(1) == 1, text);
    clean("Best Friends with two players");
    stop(e, rom, romSize);

    /* Without the rule, Z lets go of the ball. */
    snprintf(extra, sizeof extra, "%sgame.keep_ball(false)\n", ballExtra);
    if (!start(e, boot, 2, "packs-extra/ball-only/script.lua", extra))
        return;
    zFrom = 140;
    zFrames = 80;
    run(260);
    in_game(0);
    snprintf(text, sizeof text, "Best Friends, the rule off: Z lets go of the ball (%.0f frames before, %.0f of 100 after)",
             G64LuaGlobal("testHas0"), G64LuaGlobal("testHasAfter"));
    check(G64LuaGlobal("testHas0") > 0 && G64LuaGlobal("testHasAfter") < 50, text);
    stop(e, rom, romSize);
}

/* ---- The checkpoints off, on one machine */

/* A script can't move a ball. So the gate is tested on one machine, without the network, as respawn.c does: player
   0's ball is put over the level's second gate and falls through it, with the checkpoints off and then on. */
typedef struct {
    unsigned levels, allGaribs;
    unsigned char hubTarget, hubLevel, worldComplete, raisedBit;
} G64Save;
extern int g64Online;
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
void G64StartPlayers(unsigned present);
void G64SetPresent(unsigned present);
void G64SetStartRecord(int world, const G64Save *s);
void G64PlacePlayer(int p, float x, float y, float z);
void G64PlaceBall(int p, float x, float y, float z);
void G64RulesCheckpoints(int on);
void port_game_start_level(int level);

static void direct_frame(Engine *e) {
    EngineInput in;
    G64SetPresent(1);
    memset(g64Buttons, 0, sizeof g64Buttons);
    memset(g64StickX, 0, sizeof g64StickX);
    memset(g64StickY, 0, sizeof g64StickY);
    memset(&in, 0, sizeof in);
    engine_step(e, &in);
}

static void gate(Engine *e, const void *boot) {
    G64Save s;
    float g[3];
    char text[200];
    int on, f, cp[2] = {-9, -9};
    for (on = 0; on < 2; on++) {
        engine_load(e, boot);
        g64Online = 1;
        G64StartPlayers(1);
        memset(&s, 0, sizeof s);
        s.levels = 1;
        G64SetStartRecord(0, &s);
        port_game_start_level(ATLANTIS1);
        for (f = 0; f < 400; f++)
            direct_frame(e);
        G64RulesCheckpoints(on);
        if (!G64GatePosition(1, &g[0], &g[1], &g[2])) {
            check(0, "One Hit: Atlantis 1 has a second gate");
            return;
        }
        for (f = 0; f < 200; f++) {
            if (f < 2) {
                G64PlacePlayer(0, g[0] + 30.0f, g[1] + 60.0f, g[2]);
                G64PlaceBall(0, g[0], g[1] + 40.0f, g[2]);
            }
            direct_frame(e);
        }
        cp[on] = G64PlayerCheckpoint(0);
    }
    G64RulesCheckpoints(1);
    snprintf(text, sizeof text,
             "One Hit: a ball through the second gate makes no checkpoint while they are off (gate %d), and does while "
             "they are on (gate %d)", cp[0], cp[1]);
    check(cp[0] == 0 && cp[1] == 1, text);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    const char *only = argc > 2 ? argv[2] : NULL;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (rules ROM)\n");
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
    if (!only || !strcmp(only, "tethered"))
        tethered(e, boot);
    if (!only || !strcmp(only, "potato"))
        potato(e, boot);
    if (!only || !strcmp(only, "race"))
        race(e, boot);
    if (!only || !strcmp(only, "onehit"))
        one_hit(e, boot);
    if (!only || !strcmp(only, "ball"))
        ball_only(e, boot);
    if (!only || !strcmp(only, "gate"))
        gate(e, boot);
    printf("%s the extra game-mode packs keep their rules and the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
