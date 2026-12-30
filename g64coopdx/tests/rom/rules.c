/* The extra game-mode packs Tethered, Hot Potato and Garib Race (packs-extra/) with the real game, with the ROM, and
 * the checkpoints off (game.checkpoints).
 *
 * A host and up to three players run in one process over a simulated network that delays and loses messages, as in
 * mods.c. Each pack is a script alone. The test adds a few lines to the end of the pack's script: they count what
 * happened in global variables that the test reads, and move a glove where a rule must act. Every machine runs the
 * same lines.
 *   - Tethered, Atlantis 1, three players: player 2's glove is put far from player 1's. The tie pulls the two back
 *     together, and its line shows. Alone, the screen says so, and nothing is tied. With two players, player 1 walks
 *     away for 15 seconds, without and with its ball: the tie holds it near 250 from player 0. Player 1's glove then
 *     hangs beside the edge of the level: it is hauled up to player 0 without a death. With both gloves over nothing,
 *     both die within 6 seconds.
 *   - Hot Potato, Atlantis 1, three players: the potato passes on a touch; its timer runs out twice: one player is
 *     out, then another, and the last one in wins. The seconds left show over the holder's ball. Alone, a timeout
 *     takes a life.
 *   - Garib Race, Atlantis 1, two players, with the host's option RACE TIME at 1 minute: player 0's glove takes
 *     garibs; player 1's glove runs into it and steals one. The clock counts from 1 minute. When the time is up,
 *     player 0 is first, and both go to the next level with a new race.
 *   - The checkpoints off, on one machine without the network: a ball through the level's second gate makes no
 *     checkpoint while they are off. One Hit and Best Friends are custom options now: custom.c tests them.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: rules ROM. Without a ROM file it prints that it was skipped and exits with 0. make rules runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"
#include "../../weemitt/src/port/g64hud.h"

int G64Level(void);
int G64PlayerDying(int p);
int G64PlayerPosition(int p, float *x, float *y, float *z);
void G64SwapPlayer(int p);
int G64BallPosition(int p, float *x, float *y, float *z);
int G64PlayerHealth(int p);
int G64PlayerLives(int p);
int G64PlayerCheckpoint(int p);
int G64GatePosition(int k, float *x, float *y, float *z);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
int G64PlayerInLevel(int player);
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
#define C_UP_BUTTON 0x0008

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
   forward: from walkFrom, for walkFrames frames. Player 0 presses C-up from lookFrom for 3 frames and holds the stick
   forward from lookFrom + 15, for 25 frames. */
static uint32_t zFrom, zFrames, walkFrom, walkFrames, lookFrom;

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
    if (p == 0 && lookFrom && f >= lookFrom && f < lookFrom + 3)
        in.buttons = C_UP_BUTTON;
    if (p == 0 && lookFrom && f >= lookFrom + 15 && f < lookFrom + 40)
        in.y = 80;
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
    zFrom = zFrames = walkFrom = walkFrames = lookFrom = 0;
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
    check(G64LuaGlobal("testMax") > 200 && G64LuaGlobal("testMax") < 330 && (!grab || G64LuaGlobal("testHas") > 200),
          text);
    clean(grab ? "Tethered, a walk with the ball" : "Tethered, a walk");
    stop(e, rom, romSize);
}

/* The test's lines for a glove that hangs: at frame 200, player 0 stands near the edge at the level's start (or beside
   it, with testBoth set), and player 1 is beside it, over nothing. */
static const char hangExtra[] =
    "\ntestHung, testDied0, testDied1, testDist, testY = 0, 0, 0, -1, 0\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f == 200 then\n"
    "    game.place(0, -645, testBoth and -60 or -10, testBoth and 540 or 430)\n"
    "    game.place(1, -645, -60, 540)\n"
    "  end\n"
    "  testFrame()\n"
    "  if f > 200 and game.has_player(1) then\n"
    "    local ax, ay, az = game.pos(0)\n"
    "    local bx, by, bz = game.pos(1)\n"
    "    testDied0, testDied1 = game.dying(0) and 1 or testDied0, game.dying(1) and 1 or testDied1\n"
    "    if not game.ground(bx, by, bz) then testHung = testHung + 1 end\n"
    "    testDist, testY = math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2), by\n"
    "  end\n"
    "end\n";

static void hang(Engine *e, const void *boot, int both) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], extra[2048];
    int died0, died1;
    snprintf(extra, sizeof extra, "%stestBoth = %s\n", hangExtra, both ? "true" : "false");
    if (!start(e, boot, 2, "packs-extra/tethered/script.lua", extra))
        return;
    run(330);
    in_game(1);
    died0 = G64LuaGlobal("testDied0") > 0;
    died1 = G64LuaGlobal("testDied1") > 0;
    snprintf(text, sizeof text,
             "Tethered: %s over nothing for %.0f frames: player 0 died (%d), player 1 died (%d); %.0f apart, player 1 "
             "at height %.0f", both ? "both gloves" : "player 1's glove", G64LuaGlobal("testHung"), died0, died1,
             G64LuaGlobal("testDist"), G64LuaGlobal("testY"));
    check(G64LuaGlobal("testHung") > 5 &&
              (both ? died0 && died1 : !died0 && !died1 && G64LuaGlobal("testDist") < 250 && G64LuaGlobal("testY") > -40),
          text);
    clean(both ? "Tethered, both over nothing" : "Tethered, a glove hauled up");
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
    {
        /* In player 2's view, whose slot is swapped with the first player's, each glove is where it was. */
        float was[3][3], now_[3][3];
        for (p = 0; p < 3; p++)
            G64PlayerPosition(p, &was[p][0], &was[p][1], &was[p][2]);
        G64SwapPlayer(2);
        for (p = 0; p < 3; p++)
            G64PlayerPosition(p, &now_[p][0], &now_[p][1], &now_[p][2]);
        G64SwapPlayer(2);
        check(memcmp(was, now_, sizeof was) == 0 && dist(was[0], was[2]) > 1,
              "Tethered: the gloves have the same places in a view of player 2");
    }
    run(200);
    in_game(1);
    snprintf(text, sizeof text,
             "Tethered: player 2's glove, put 500 from player 1's, is pulled back: %.0f apart, then %.0f; %.0f pushes",
             G64LuaGlobal("testD0"), G64LuaGlobal("testD1"), G64LuaGlobal("testPushes"));
    check(G64LuaGlobal("testD0") > 450 && G64LuaGlobal("testD1") > 0 && G64LuaGlobal("testD1") < 290 &&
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
    hang(e, boot, 0);
    hang(e, boot, 1);
}

/* ---- Hot Potato */

/* The test's lines for Hot Potato: the potato's passes, the texts Out and Winner, the gray gloves of players who are
   out, and lives taken are counted. From frame 40, each glove but the potato's stands 300 from the others, along x. At
   frame 180, with the first timer running, the potato's glove is put on the next player's glove. */
static const char potatoExtra[] =
    "\ntestHolder, testPasses, testOut, testWinner, testLives, testLives0, testGray = -1, 0, 0, 0, 0, -1, 0\n"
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
    "  if f == 180 and testHolder >= 0 then\n"
    "    local q = (testHolder + 1) % 3\n"
    "    if game.has_player(q) then\n"
    "      local x, y, z = game.pos(q)\n"
    "      game.place(testHolder, x, y, z)\n"
    "    end\n"
    "  end\n"
    "  testFrame()\n"
    "  local gray = 0\n"
    "  for p = 0, 15 do if game.out(p) then gray = gray + 1 end end\n"
    "  testGray = math.max(testGray, gray)\n"
    "end\n";

static void potato(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    if (!start(e, boot, 3, "packs-extra/hot-potato/script.lua", potatoExtra))
        return;
    run(260);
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
    run(1700);
    in_game(0);
    snprintf(text, sizeof text,
             "Hot Potato: timeouts: Out shown %.0f times, up to %.0f players out, Winner %.0f times, %.0f lives taken; "
             "text [%s]",
             G64LuaGlobal("testOut"), G64LuaGlobal("testGray"), G64LuaGlobal("testWinner"), G64LuaGlobal("testLives"),
             G64LuaShown(0));
    check(G64LuaGlobal("testOut") > 0 && G64LuaGlobal("testGray") == 2 && G64LuaGlobal("testWinner") > 0 && G64LuaGlobal("testLives") == 0, text);
    clean("Hot Potato with three players");
    stop(e, rom, romSize);

    if (!start(e, boot, 1, "packs-extra/hot-potato/script.lua", potatoExtra))
        return;
    run(1000);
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
    "local testSound = game.sound\n"
    "game.sound = function(p, k)\n"
    "  if k == 'good' then testSteals = testSteals + 1 end\n"
    "  testSound(p, k)\n"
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

/* 1 when player p's screen has a script's text that starts with want. */
static int hud_has(int p, const char *want) {
    static G64HudItem items[G64_HUD_MAX];
    int i, n = G64LuaHud(p, items, G64_HUD_MAX);
    for (i = 0; i < n; i++)
        if (items[i].kind == 1 && strncmp(items[i].text, want, strlen(want)) == 0)
            return 1;
    return 0;
}

static void race(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], want[40];
    int locked, clock, counts;
    if (!start(e, boot, 2, "packs-extra/garib-race/script.lua", raceExtra))
        return;
    /* RACE TIME, the script's option 0, at 1 minute: the race ends at frame 1200. */
    g64_ihost_set_option(host, 0, 1);
    run(260);
    in_game(1);
    locked = G64ModsExitLocked();
    clock = hud_has(1, "0:4");
    counts = hud_has(1, "P2 1");
    snprintf(text, sizeof text,
             "Garib Race: player 0 took %.0f garibs; player 1 ran into player 0 and stole one (%.0f steals, its count "
             "%d); the exit is locked (%d); the clock counts from 1 minute (%d)",
             G64LuaGlobal("testGaribs0"), G64LuaGlobal("testSteals"), counts, locked, clock);
    check(G64LuaGlobal("testGaribs0") >= 3 && G64LuaGlobal("testSteals") == 1 && locked && counts && clock, text);
    run(1000);
    in_game(0);
    snprintf(want, sizeof want, "1  {0}  %.0f", G64LuaGlobal("testGaribs0") - 1);
    snprintf(text, sizeof text, "Garib Race: the time is up, and player 0 is first with [%s] and player 1 second", want);
    check(hud_has(0, want) && hud_has(0, "2  {1}  1") && G64ModsExitLocked(), text);
    run(350);
    locked = in_game(0) && G64Level() == 11 && G64ModsExitLocked() && hud_has(0, "0:");
    snprintf(text, sizeof text, "Garib Race: after the places both go to Atlantis 2, with a new race (%d)", locked);
    check(locked, text);
    clean("Garib Race with two players");
    stop(e, rom, romSize);
}

/* ---- A place that a player left and another player takes */

static void leave(int p) {
    g64_ihost_drop(host, p);
    g64_iclient_free(player[p]);
    player[p] = NULL;
}

static void come(Engine *e, const void *boot, int p) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    g64_ihost_add(host, p);
    player[p] = g64_iclient_new_with(e, boot, players, (1u << players) - 1, none, p, ATLANTIS1, WINDOW, DEADLINE,
                                     player_send, &ids[p]);
}

/* The test's lines for the packs that color a ball: testWrong counts the frames in which a ball has the script's
   color and its player isn't the one the script marks (MARKED is the script's own test of that). */
#define TINT_EXTRA(FORCE, MARKED)                                                                                      \
    "\ntestWrong, testTinted = 0, 0\n"                                                                                \
    "local testColor = {}\n"                                                                                           \
    "local testTint = game.tint_ball\n"                                                                                \
    "game.tint_ball = function(p, c) testColor[p] = c; if c then testTinted = testTinted + 1 end; testTint(p, c) end\n" \
    "local testFrame = on_frame\n"                                                                                     \
    "function on_frame()\n"                                                                                            \
    "  local f = game.frame()\n"                                                                                       \
    "  if f >= 100 and f < 260 and here[1] then " FORCE " end\n"                                                       \
    "  testFrame()\n"                                                                                                  \
    "  for p = 0, 15 do\n"                                                                                             \
    "    if testColor[p] and not (" MARKED ") then testWrong = testWrong + 1 end\n"                                    \
    "  end\n"                                                                                                          \
    "end\n"

static const char potatoPlaceExtra[] = TINT_EXTRA("if holder and holder ~= 1 then give(1) end", "holder == p");
static const char tagPlaceExtra[] = TINT_EXTRA("if phase == 'play' then it = 1 end", "marked == p");
/* Hide and Seek's first seeker is player 1. testSeekers counts the seekers, testRole1 is 1 while player 1 hides. */
static const char hidePlaceExtra[] =
    "\ngame.seed = function() return 1 end\n" TINT_EXTRA("", "marked[p]")
    "testSeekers, testRole1 = 0, 0\n"
    "local testCount = on_frame\n"
    "function on_frame()\n"
    "  testCount()\n"
    "  testSeekers = 0\n"
    "  for p = 0, 15 do if here[p] and role[p] == 'seeker' then testSeekers = testSeekers + 1 end end\n"
    "  testRole1 = here[1] and role[1] == 'hider' and 1 or 0\n"
    "end\n";

/* Player 1 has the script's mark and its ball's color, leaves, and another player takes the place. */
static void tinted_place(Engine *e, const void *boot, const char *name, const char *file, const char *extra, int hide) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double tinted, seekers = 0;
    if (!start(e, boot, 3, file, extra))
        return;
    run(230);
    in_game(0);
    tinted = G64LuaGlobal("testTinted");
    leave(1);
    run(60);
    in_game(0);
    if (hide)
        seekers = G64LuaGlobal("testSeekers");
    come(e, boot, 1);
    run(160);
    in_game(0);
    snprintf(text, sizeof text,
             "%s: player 1 left with the colored ball, and the place's next player has a ball of its own color (%.0f "
             "colorings, %.0f wrong frames)",
             name, tinted, G64LuaGlobal("testWrong"));
    check(tinted >= 1 && G64PlayerInLevel(1) && G64LuaGlobal("testWrong") == 0, text);
    if (hide) {
        snprintf(text, sizeof text,
                 "%s: the seeker left in the hiding time and another player seeks (%.0f seekers); the place's next "
                 "player hides (%.0f)",
                 name, seekers, G64LuaGlobal("testRole1"));
        check(seekers == 1 && G64LuaGlobal("testRole1") == 1, text);
    }
    clean(name);
    stop(e, rom, romSize);
}

/* The test's lines for Garib Race and Swarm: at frame 100 player 1 gets a count (COUNT is the script's table) and
   Garib Race's extra speed. testAtJoin is the count of the place's next player in their first frame. */
#define COUNT_EXTRA(COUNT)                                                                                             \
    "\ntestAtJoin, testBoost1, testWas = -1, 0, true\n"                                                               \
    "local testBoost = game.boost\n"                                                                                   \
    "game.boost = function(p, a, b, c) if p == 1 then testBoost1 = a or 0 end; testBoost(p, a, b, c) end\n"            \
    "local testFrame = on_frame\n"                                                                                     \
    "function on_frame()\n"                                                                                            \
    "  if game.frame() == 100 then " COUNT "[1] = 8; if fast then fast[1] = true; game.boost(1, 25) end end\n"         \
    "  testFrame()\n"                                                                                                  \
    "  local has = game.has_player(1)\n"                                                                               \
    "  if has and not testWas then testAtJoin = " COUNT "[1] or 0 end\n"                                               \
    "  testWas = has\n"                                                                                                \
    "end\n"

static const char racePlaceExtra[] = COUNT_EXTRA("count");
static const char swarmPlaceExtra[] = "\nlocal fast\n" COUNT_EXTRA("points");

static void counted_place(Engine *e, const void *boot, const char *name, const char *file, const char *extra) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    if (!start(e, boot, 3, file, extra))
        return;
    run(150);
    leave(1);
    run(60);
    come(e, boot, 1);
    run(120);
    in_game(0);
    snprintf(text, sizeof text, "%s: the next player in a place starts with nothing (count %.0f, extra speed %.0f)", name,
             G64LuaGlobal("testAtJoin"), G64LuaGlobal("testBoost1"));
    check(G64PlayerInLevel(1) && G64LuaGlobal("testAtJoin") == 0 && G64LuaGlobal("testBoost1") == 0, text);
    clean(name);
    stop(e, rom, romSize);
}

/* The test's lines for Shrinking World: at frame 100 the script kills player VICTIM. */
#define SHRINK_EXTRA(VICTIM)                                                                                           \
    "\ntestDeaths, testOut, testEnded, testBits = 0, 0, 0, 0\n"                                                       \
    "local testFrame = on_frame\n"                                                                                     \
    "function on_frame()\n"                                                                                            \
    "  if game.frame() == 100 and game.has_player(" VICTIM ") then game.kill(" VICTIM ") end\n"                        \
    "  testFrame()\n"                                                                                                  \
    "  testDeaths = deaths[" VICTIM "]\n"                                                                              \
    "  testOut = game.out(" VICTIM ") and 1 or 0\n"                                                                    \
    "  testEnded = ended and 1 or 0\n"                                                                                 \
    "  testBits = game.session(0)\n"                                                                                   \
    "end\n"

static const char shrinkPlaceExtra[] = SHRINK_EXTRA("1");
static const char shrinkAloneExtra[] = SHRINK_EXTRA("0");

static void shrink_place(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double deaths, out, ended;
    if (!start(e, boot, 3, "packs-extra/shrinking-world/script.lua", shrinkPlaceExtra))
        return;
    /* LIVES, the script's option 1, at 1: one death puts a player out. */
    g64_ihost_set_option(host, 1, 1);
    run(250);
    in_game(0);
    deaths = G64LuaGlobal("testDeaths");
    out = G64LuaGlobal("testOut");
    leave(1);
    run(60);
    come(e, boot, 1);
    run(110);
    in_game(0);
    snprintf(text, sizeof text,
             "Shrinking World: player 1 was out (%.0f death, out %.0f) and left; the place's next player has every life "
             "(%.0f deaths, out %.0f, the session's value %.0f)",
             deaths, out, G64LuaGlobal("testDeaths"), G64LuaGlobal("testOut"), G64LuaGlobal("testBits"));
    check(deaths == 1 && out == 1 && G64PlayerInLevel(1) && G64LuaGlobal("testDeaths") == 0 &&
              G64LuaGlobal("testOut") == 0 && G64LuaGlobal("testBits") == 0,
          text);
    clean("Shrinking World with a place taken again");
    stop(e, rom, romSize);

    if (!start(e, boot, 3, "packs-extra/shrinking-world/script.lua", shrinkAloneExtra))
        return;
    g64_ihost_set_option(host, 1, 1);
    run(250);
    in_game(0);
    out = G64LuaGlobal("testOut");
    leave(1);
    leave(2);
    run(40);
    in_game(0);
    ended = G64LuaGlobal("testEnded");
    run(140);
    in_game(0);
    snprintf(text, sizeof text,
             "Shrinking World: player 0 was out (%.0f) when the two others left together; the match ended (%.0f) and a "
             "new one started (%.0f deaths, out %.0f, ended %.0f)",
             out, ended, G64LuaGlobal("testDeaths"), G64LuaGlobal("testOut"), G64LuaGlobal("testEnded"));
    check(out == 1 && ended == 1 && G64LuaGlobal("testDeaths") == 0 && G64LuaGlobal("testOut") == 0 &&
              G64LuaGlobal("testEnded") == 0,
          text);
    come(e, boot, 1);
    come(e, boot, 2);
    run(80);
    clean("Shrinking World with a player left alone");
    stop(e, rom, romSize);
}

static void places(Engine *e, const void *boot) {
    tinted_place(e, boot, "Hot Potato", "packs-extra/hot-potato/script.lua", potatoPlaceExtra, 0);
    tinted_place(e, boot, "Tag", "packs-extra/tag/script.lua", tagPlaceExtra, 0);
    tinted_place(e, boot, "Hide and Seek", "packs-extra/hide-and-seek/script.lua", hidePlaceExtra, 1);
    tinted_place(e, boot, "Prop Hunt", "packs-extra/prop-hunt/script.lua", hidePlaceExtra, 1);
    counted_place(e, boot, "Garib Race", "packs-extra/garib-race/script.lua", racePlaceExtra);
    counted_place(e, boot, "Swarm", "packs-extra/swarm/script.lua", swarmPlaceExtra);
    shrink_place(e, boot);
}

/* ---- A free ball, the camera, the stick and a glove's turn */

void port_game_bodies(float out[9]);

/* tests/rom/freeball.lua puts player 0's ball above its glove and pushes it, makes it small for a while, holds player
   0's camera for 100 frames, turns player 1's glove and reads player 1's stick. Under that camera player 0 presses
   C-up, the button of the look-around mode, and then walks. */
static void freeball(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    float b[9], camX;
    int held, own;
    if (!start(e, boot, 2, "tests/rom/freeball.lua", ""))
        return;
    walkFrom = 120;
    walkFrames = 10;
    lookFrom = 130;
    run(160);
    in_game(1);
    camX = (float)G64LuaGlobal("testCamX");
    snprintf(text, sizeof text,
             "a free ball: placed %.0f, pushed %.0f, its speed along x a frame later %.2f, and it moved %.1f along x in "
             "4 frames; player 1's glove turned %.0f; player 1's stick read %.0f, %.0f",
             G64LuaGlobal("testPlaced"), G64LuaGlobal("testPushed"), G64LuaGlobal("testSpeed"),
             G64LuaGlobal("testMoved"), G64LuaGlobal("testTurned"), G64LuaGlobal("testStickX"),
             G64LuaGlobal("testStickY"));
    check(G64LuaGlobal("testPlaced") == 1 && G64LuaGlobal("testPushed") == 1 && G64LuaGlobal("testSpeed") > 1.0 &&
              G64LuaGlobal("testMoved") > 4.0 && G64LuaGlobal("testTurned") == 1 &&
              G64LuaGlobal("testStickX") == 0 && G64LuaGlobal("testStickY") == 80,
          text);
    in_game(0);
    port_game_bodies(b);
    held = fabsf(b[6] - camX) < 0.01f && b[7] == 150.0f && b[8] == -40.0f;
    run(80);
    in_game(0);
    port_game_bodies(b);
    own = !(fabsf(b[6] - camX) < 0.01f && b[7] == 150.0f && b[8] == -40.0f);
    snprintf(text, sizeof text, "a script's camera: player 0's camera is where the script put it (%d), and the game's "
                                "own again after the script let go (%d)", held, own);
    check(held && own, text);
    snprintf(text, sizeof text, "a ball's size: player 0's ball has the radius %.1f after the script set 6, player 1's "
                                "has %.1f, and player 0's has %.1f after the script let go",
             G64LuaGlobal("testSize"), G64LuaGlobal("testOther"), G64LuaGlobal("testBack"));
    check(fabs(G64LuaGlobal("testSize") - 6.0) < 0.05 && fabs(G64LuaGlobal("testOther") - 9.0) < 0.05 &&
              fabs(G64LuaGlobal("testBack") - 9.0) < 0.05,
          text);
    snprintf(text, sizeof text, "C-up under a script's camera starts no look-around mode: the glove walked %.0f after it",
             G64LuaGlobal("testWalked"));
    check(G64LuaGlobal("testWalked") > 20.0, text);
    clean("A free ball and a script's camera with two players");
    stop(e, rom, romSize);
}

/* tests/rom/firstlook.lua turns the first-person view on. Player 0 presses C-up, the button of the look-around mode,
   and then walks. */
static void firstlook(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    if (!start(e, boot, 2, "tests/rom/firstlook.lua", ""))
        return;
    lookFrom = 130;
    run(200);
    in_game(0);
    snprintf(text, sizeof text, "C-up in the first-person view starts no look-around mode: the glove walked %.0f after it",
             G64LuaGlobal("testWalked"));
    check(G64LuaGlobal("testWalked") > 20.0, text);
    clean("The first-person view with two players");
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
            check(0, "the checkpoints off: Atlantis 1 has a second gate");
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
             "the checkpoints off: a ball through the second gate makes no checkpoint while they are off (gate %d), and does while "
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
    if (!only || !strcmp(only, "places"))
        places(e, boot);
    if (!only || !strcmp(only, "freeball"))
        freeball(e, boot);
    if (!only || !strcmp(only, "firstlook"))
        firstlook(e, boot);
    if (!only || !strcmp(only, "gate"))
        gate(e, boot);
    printf("%s the extra game-mode packs keep their rules and the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
