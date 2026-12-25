/* The game-mode packs Flood and Clones (packs/flood, packs/clones) with the real game, with the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages, as in
 * cheats.c. Each pack is a script alone: it plays over the game's own levels. The test adds a few lines to the end of
 * the pack's script: they count what happened in global variables that the test reads, and move a glove where a rule
 * must act. Every machine runs the same lines.
 *   - Flood, Atlantis 1: the water rises after its wait, and the screen counts the wait down; a glove put under it
 *     dies within a frame or two, which is no fall. With the checkpoint far above the water, the water goes on rising
 *     through the death. With no dry place in the level, it sinks below the checkpoint. With player 0 on a dry place
 *     and the checkpoint under water, the water stays, and player 1 comes back beside player 0. A level without a
 *     flood has no surface.
 *   - Clones, Atlantis 1, players who stand still, but whose gloves are moved away from where they came into play:
 *     clones show, the screen shows the nearest clone's distance, a clone's touch kills, every death takes a life of
 *     the game's own counter, and after the third the player starts the level again with three lives. The exit stays
 *     locked.
 *   - Clones, Atlantis 1: player 0's glove is put on every garib of the level in turn. Every purple garib is taken:
 *     the clones go and the exit opens. Again with the host's option PURPLE GARIBS at 3: the level has 3 purple
 *     garibs in place of the 6 it chose at its start, before the option came.
 *   - A script turns the first-person mode on and then off: every machine's game has the mode, and its hash holds
 *     it. FIRST PERSON, the custom option, is in custom.c.
 *   - A script reads where the players look (game.look): player 0's view stays, player 1's turns every frame and
 *     has no direction in some frames. Both machines read the same values, and nothing before the first call.
 *   - game.input('no_z'): a glove whose player taps Z stays where it is, and the script still reads Z. Without
 *     the call the taps move the glove.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: mods ROM. Without a ROM file it prints that it was skipped and exits with 0. make mods runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../src/client/instances.h"
#include "../../weemitt/src/port/g64hud.h"

int G64Level(void);
int G64PlayerHealth(int p);
int G64PlayerDying(int p);
int G64RespawnPlace(int p, float *x, float *y, float *z);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64TestSurface(float *y);
int G64ModsExitLocked(void);
int G64ClonePosition(int k, float *x, float *y, float *z);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
double G64LuaGlobalOf(int script, const char *name);
unsigned G64LuaStops(void);
const char *G64LuaShown(int player);
const char *G64LuaGlobalText(const char *name);
int G64LineRow(const char *text, int k, char *out, int size);
int G64FirstPerson(void);
unsigned int G64ModsHash(void);

enum { ATLANTIS1 = 10, ATLANTIS3 = 12 };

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

/* Player 1 steps left and right, so the other machine's guesses about them are sometimes wrong and the games go
   back and run frames again. With still set, player 1's stick only moves a little inside the game's dead zone: the
   glove stays still, but the guesses are still wrong at times. */
static int jumper;
/* With looker set, the players' inputs carry a view direction: player 0 a quarter turn left and a quarter of the way
   up, player 1 another one every frame, and none in 5 frames of every 50. */
static int looker;
/* With zTapper set, player 0 presses Z for 4 frames of every 8. */
static int zTapper;

static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? (still ? 3 : 50) : (still ? -3 : -50));
    /* With jumper set, player 0 presses A for 2 frames of every 60, and again 12 frames later in the air. */
    if (p == 0 && jumper && (f % 60 < 2 || (f % 60 >= 12 && f % 60 < 14)))
        in.buttons = 0x8000;
    if (zTapper && p == 0 && f % 8 < 4)
        in.buttons |= 0x2000;
    if (looker && p == 0) {
        in.look_yaw = 16384;
        in.look_pitch = 32768 + 8192;
    }
    if (looker && p == 1 && f % 50 >= 5) {
        in.look_yaw = (uint16_t)(f * 2579u);
        in.look_pitch = (uint16_t)(1 + f * 131u % 65535u);
    }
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

/* The pack's script with the test's lines after it, as the game reads a pack's script: after the ROM's bytes. */
static uint8_t *withScript;

static int start(Engine *e, const void *boot, int level, const char *file, const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    /* With no file, the script is the test's lines alone. */
    FILE *f = file ? fopen(file, "rb") : NULL;
    long n = 0;
    size_t extraSize = strlen(extra);
    int p;
    if (file && !f) {
        check(0, file);
        return 0;
    }
    if (f) {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fseek(f, 0, SEEK_SET);
    }
    withScript = malloc(romSize + (size_t)n + extraSize);
    if (!withScript || (f && fread(withScript + romSize, 1, (size_t)n, f) != (size_t)n)) {
        if (f)
            fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
    if (f)
        fclose(f);
    memcpy(withScript, rom, romSize);
    memcpy(withScript + romSize + n, extra, extraSize);
    engine_set_rom(e, withScript, romSize + (size_t)n + extraSize);
    g64_instances_pack_script((unsigned)romSize, (unsigned)((size_t)n + extraSize));
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    host = g64_ihost_new_with(e, boot, PLAYERS, 3u, none, level, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, PLAYERS, 3u, none, p, level, WINDOW, DEADLINE, player_send, &ids[p]);
    }
    return host && player[0] && player[1];
}

/* As start, with several scripts in the ROM buffer one after another, in their order: the files', then the test's
   lines as the last. */
static int start_list(Engine *e, const void *boot, int level, const char *const *files, int scripts, const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    unsigned at[G64_SCRIPTS_MAX], size[G64_SCRIPTS_MAX];
    size_t total = romSize, extraSize = strlen(extra);
    int p, k;
    withScript = malloc(romSize + (256u << 10) * (unsigned)scripts + extraSize);
    if (!withScript) {
        check(0, "memory for the scripts");
        return 0;
    }
    memcpy(withScript, rom, romSize);
    for (k = 0; k < scripts; k++) {
        FILE *f = fopen(files[k], "rb");
        size_t n = f ? fread(withScript + total, 1, 256u << 10, f) : 0;
        if (f)
            fclose(f);
        if (n == 0) {
            check(0, files[k]);
            return 0;
        }
        at[k] = (unsigned)total;
        size[k] = (unsigned)n;
        total += n;
    }
    memcpy(withScript + total, extra, extraSize);
    at[scripts] = (unsigned)total;
    size[scripts] = (unsigned)extraSize;
    total += extraSize;
    engine_set_rom(e, withScript, total);
    g64_instances_pack_scripts(at, size, scripts + 1);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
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
    unsigned desyncs = g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]);
    unsigned long long again = g64_iclient_rollback_frames(player[0]) + g64_iclient_rollback_frames(player[1]);
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
}

/* The test's lines for Flood: deaths are counted. At frame 320 player 1's glove goes 400 below where it is. At frame
   620 the water is 20 below player 1's checkpoint and the glove goes under it. At frame 900 player 0 stands on the
   high ground at the exit, and at frame 920 the water is just over player 1's glove. */
static const char floodExtra[] =
    "\ntestDeaths0, testDeaths1, testKill1, testPlaced = 0, 0, -1, -1\n"
    "local testDeath = on_death\n"
    "function on_death(p)\n"
    "  if p == 0 then testDeaths0 = testDeaths0 + 1 else testDeaths1 = testDeaths1 + 1 end\n"
    "  if p == 1 and testKill1 < 0 then testKill1 = game.frame() end\n"
    "  testDeath(p)\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  if game.frame() == 320 and game.has_player(1) then\n"
    "    local x, y, z = game.pos(1)\n"
    "    game.place(1, x, y - 400, z)\n"
    "    testPlaced = game.frame()\n"
    "  end\n"
    "  if game.frame() == 620 then\n"
    "    local x, y, z = game.checkpoint(1)\n"
    "    flood = y - 20\n"
    "    game.place(1, x, y - 400, z)\n"
    "  end\n"
    "  if game.frame() == 900 then game.place(0, 80, 235, -2643) end\n"
    "  if game.frame() == 920 then\n"
    "    local x, y, z = game.checkpoint(1)\n"
    "    game.place(1, x, y, z)\n"
    "    flood = y + 10\n"
    "  end\n"
    "end\n";

static void flood(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    float y0 = 0, y1 = 0, sy = 0, x, y, z, x0 = 0, z0 = 0;
    int kind = 0, p, ok = 1;
    char text[240];
    still = 0;
    if (!start(e, boot, ATLANTIS1, "packs/flood/script.lua", floodExtra))
        return;
    run(150);
    for (p = 0; p < PLAYERS; p++)
        ok &= in_game(p) && G64LuaActive() && G64Level() == ATLANTIS1;
    check(ok, "Flood: the script runs in both games, in Atlantis 1");
    if (in_game(0)) {
        kind = G64TestSurface(&y0);
        G64PlayerPosition(0, &x, &y, &z);
    }
    snprintf(text, sizeof text, "Flood: the water is there, %.1f below the start (the glove at %.1f); text [%s]", y - y0,
             y, G64LuaShown(0));
    check(kind == 1 && y - y0 > 100 && y - y0 < 200 && strstr(G64LuaShown(0), "Flood   Rises in ") != NULL, text);
    run(160);
    if (in_game(0))
        G64TestSurface(&y1);
    snprintf(text, sizeof text, "Flood: the water rises after its wait: from %.2f to %.2f", y0, y1);
    check(y1 > y0 + 5, text);
    run(100);
    if (in_game(0))
        G64TestSurface(&sy);
    snprintf(text, sizeof text, "Flood: while player 1's glove dies, the water stays: %.2f, %.2f before the death",
             sy, y1);
    check(in_game(1) && G64PlayerDying(1) && sy > y1, text);
    run(200);
    if (in_game(0)) {
        G64TestSurface(&sy);
        G64RespawnPlace(1, &x, &y, &z);
    }
    snprintf(text, sizeof text,
             "Flood: player 1's glove, put under the water at frame %.0f, dies at frame %.0f; player 0 doesn't die "
             "(%.0f deaths)",
             G64LuaGlobal("testPlaced"), G64LuaGlobal("testKill1"), G64LuaGlobal("testDeaths0"));
    check(G64LuaGlobal("testPlaced") > 0 && G64LuaGlobal("testKill1") >= G64LuaGlobal("testPlaced") &&
              G64LuaGlobal("testKill1") <= G64LuaGlobal("testPlaced") + 2 && G64LuaGlobal("testDeaths0") == 0,
          text);
    snprintf(text, sizeof text, "Flood: the death with a dry checkpoint, %.1f above the water, doesn't lower the water",
             y - sy);
    check(y - sy > 80 && sy > y1, text);
    run(200);
    ok = in_game(1) && !G64PlayerDying(1);
    if (in_game(1))
        G64PlayerPosition(1, &x, &y, &z);
    G64TestSurface(&sy);
    snprintf(text, sizeof text, "Flood: player 1 is back and plays, %.1f above the water, after %.0f deaths; text [%s]",
             y - sy, G64LuaGlobal("testDeaths1"), G64LuaShown(1));
    check(ok && y > sy && y - sy > 60 && G64LuaGlobal("testDeaths1") == 2 &&
              strstr(G64LuaShown(1), " m below") != NULL,
          text);
    run(320);
    /* Player 0 stood low too when the water came up at frame 620, and died then. */
    ok = in_game(1) && !G64PlayerDying(1) && G64LuaGlobal("testDeaths0") == 1;
    G64TestSurface(&y1);
    G64PlayerPosition(1, &x, &y, &z);
    G64PlayerPosition(0, &x0, &y0, &z0);
    snprintf(text, sizeof text,
             "Flood: with player 0 on a dry place the water stays, from %.1f to %.1f, and player 1 comes back %.1f from "
             "player 0, %.1f above it, after %.0f deaths (player 0: %.0f)",
             sy, y1, sqrtf((x - x0) * (x - x0) + (z - z0) * (z - z0)), y - y1, G64LuaGlobal("testDeaths1"),
             G64LuaGlobal("testDeaths0"));
    check(ok && G64LuaGlobal("testDeaths1") == 3 && y1 > sy + 100 && y > y1 + 60 && fabsf(x - x0) < 100 &&
              fabsf(z - z0) < 100,
          text);
    clean("Flood in Atlantis 1");
    stop(e, rom, romSize);

    if (!start(e, boot, ATLANTIS3, "packs/flood/script.lua", ""))
        return;
    run(300);
    kind = in_game(0) ? G64TestSurface(&y0) : -1;
    check(kind == 0 && G64LuaActive(), "Flood: Atlantis 3 has no flood: no surface");
    clean("Flood in Atlantis 3");
    stop(e, rom, romSize);
}

/* The test's lines for Clones: deaths, kills, new starts and clones seen are counted. With collect set, player 0's
   glove goes to each of the level's garibs in turn, one every 3 frames from frame 60. */
static const char clonesCount[] =
    "\ntestDeaths0, testKills, testStarts, testCloneSeen, testLocked, testCloneText, testNone = 0, 0, 0, 0, 0, 0, 0\n"
    "testLives, testMost = -1, 0\n"
    "local testShow = game.show\n"
    "game.show = function(p, t, ...)\n"
    "  if string.find(t, '\\nClone ', 1, true) then testCloneText = testCloneText + 1 testCloneLine = t end\n"
    "  return testShow(p, t, ...)\n"
    "end\n"
    "local testDeath = on_death\n"
    "function on_death(p) if p == 0 then testDeaths0 = testDeaths0 + 1 end; testDeath(p) end\n"
    "local testKill = game.kill\n"
    "game.kill = function(p) local r = testKill(p); if r then testKills = testKills + 1 end; return r end\n"
    "local testStart = game.to_start\n"
    "game.to_start = function(p)\n"
    "  local none = game.lives(p) == 0\n"
    "  local r = testStart(p)\n"
    "  if r then testStarts = testStarts + 1; if none then testNone = testNone + 1 end end\n"
    "  return r\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  if game.has_player(0) then testLives = game.lives(0); if testLives > testMost then testMost = testLives end end\n"
    "  for k = 0, 7 do if game.clone_pos(k) then testCloneSeen = testCloneSeen + 1 end end\n";
/* Players who stand still: their clones start only once they have moved away from where they came into play. Every
   200 frames each glove is put 80 further along x, and stands there. */
static const char clonesStep[] =
    "  if game.frame() % 200 == 100 then\n"
    "    for p = 0, 1 do\n"
    "      if game.has_player(p) and not game.dying(p) then\n"
    "        local x, y, z = game.pos(p)\n"
    "        game.place(p, x + 80, y, z)\n"
    "      end\n"
    "    end\n"
    "  end\n";
static const char clonesCollect[] =
    "  local f = game.frame()\n"
    "  if f >= 60 and f % 3 == 0 and game.has_player(0) then\n"
    "    local k = (f - 60) // 3\n"
    "    local x, y, z, can = game.garib(k)\n"
    "    if x then game.place(0, x, y, z) end\n"
    "  end\n";

static void clones(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char extra[2048], text[300];
    int k, shown, locked;
    float x, y, z;
    still = 1;
    snprintf(extra, sizeof extra, "%s%send\n", clonesCount, clonesStep);
    if (!start(e, boot, ATLANTIS1, "packs/clones/script.lua", extra))
        return;
    run(400);
    locked = in_game(0) && G64ModsExitLocked();
    snprintf(text, sizeof text, "Clones: the exit is locked, and clones show (%.0f clone frames); text [%s]",
             G64LuaGlobal("testCloneSeen"), in_game(0) ? G64LuaShown(0) : "");
    check(locked && G64LuaGlobal("testCloneSeen") > 0 && strstr(G64LuaShown(0), "Purple garibs 0/") != NULL, text);
    run(1400);
    in_game(0);
    {
        char row[2][48] = {"", ""};
        int rows = 0;
        while (rows < 2 && G64LineRow(G64LuaGlobalText("testCloneLine"), rows, row[rows], (int)sizeof row[rows]))
            rows++;
        snprintf(text, sizeof text,
                 "Clones: the screen showed the nearest clone's distance %.0f times, on a row of its own: [%s] "
                 "[%s]",
                 G64LuaGlobal("testCloneText"), row[0], row[1]);
        check(G64LuaGlobal("testCloneText") > 0 && rows == 2 && strncmp(row[0], "PURPLE GARIBS 0/", 16) == 0 &&
                  strncmp(row[1], "CLONE ", 6) == 0,
              text);
    }
    snprintf(text, sizeof text,
             "Clones: players who stand still are killed by their clones: %.0f kills, player 0 died %.0f times, "
             "%.0f new starts of the level, %.0f with no lives left, at most %.0f lives; text [%s]",
             G64LuaGlobal("testKills"), G64LuaGlobal("testDeaths0"), G64LuaGlobal("testStarts"),
             G64LuaGlobal("testNone"), G64LuaGlobal("testMost"), G64LuaShown(0));
    check(G64LuaGlobal("testKills") >= 3 && G64LuaGlobal("testDeaths0") >= 3 && G64LuaGlobal("testStarts") >= 1 &&
              G64LuaGlobal("testNone") == G64LuaGlobal("testStarts") && G64LuaGlobal("testMost") == 3 &&
              G64ModsExitLocked(),
          text);
    clean("Clones, standing still");
    stop(e, rom, romSize);

    still = 0;
    snprintf(extra, sizeof extra, "%s%send\n", clonesCount, clonesCollect);
    if (!start(e, boot, ATLANTIS1, "packs/clones/script.lua", extra))
        return;
    run(600);
    in_game(0);
    shown = 0;
    for (k = 0; k < 64; k++)
        shown += G64ClonePosition(k, &x, &y, &z);
    locked = G64ModsExitLocked();
    snprintf(text, sizeof text,
             "Clones: player 0's glove takes every garib: the exit is open (%d), no clone shows (%d) after %.0f clone "
             "frames; text [%s]",
             !locked, shown, G64LuaGlobal("testCloneSeen"), G64LuaShown(0));
    /* The player has the 5 lives back that they came with. */
    check(!locked && shown == 0 && G64LuaGlobal("testLives") >= 5 && G64LuaGlobal("testCloneSeen") > 0 && strstr(G64LuaShown(0), "Purple garibs 6/6") != NULL, text);
    clean("Clones, the purple garibs taken");
    stop(e, rom, romSize);

    /* PURPLE GARIBS, the script's option 1, at 3. */
    if (!start(e, boot, ATLANTIS1, "packs/clones/script.lua", extra))
        return;
    g64_ihost_set_option(host, 1, 3);
    run(600);
    in_game(0);
    locked = G64ModsExitLocked();
    snprintf(text, sizeof text, "Clones with 3 purple garibs: every garib taken opens the exit (%d); text [%s]",
             !locked, G64LuaShown(0));
    check(!locked && strstr(G64LuaShown(0), "Purple garibs 3/3") != NULL, text);
    clean("Clones with 3 purple garibs");
    stop(e, rom, romSize);
}

/* The test's lines for the first-person mode, after the line that turns it on: the mode goes off at frame 300. Before
   that, player 1 steps from side to side (controller) and player 0 is moved along x every 40 frames. */
static const char firstExtra[] =
    "\nlocal testFrame = on_frame\n"
    "function on_frame()\n"
    "  if testFrame then testFrame() end\n"
    "  if game.frame() % 40 == 20 and game.has_player(0) then\n"
    "    local x, y, z = game.pos(0)\n"
    "    game.place(0, x + 20, y, z)\n"
    "  end\n"
    "  if game.frame() == 300 then game.first_person('off') end\n"
    "end\n";

static void first_person(Engine *e, const void *boot, int mode, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240], lines[1024];
    int p, ok = 1;
    unsigned h0 = 0, h1 = 0;
    still = 0;
    snprintf(lines, sizeof lines, "%s\n%s", name, firstExtra);
    if (!start(e, boot, ATLANTIS1, NULL, lines))
        return;
    run(200);
    for (p = 0; p < PLAYERS; p++) {
        ok &= in_game(p) && G64LuaActive() && G64FirstPerson() == mode;
        if (p == 0)
            h0 = G64ModsHash();
        else
            h1 = G64ModsHash();
    }
    snprintf(text, sizeof text, "%s: both games have the mode (%d), and their hashes hold it (%08x %08x)", name, mode,
             h0, h1);
    check(ok && h0 != 0 && h0 == h1, text);
    run(200);
    ok = 1;
    for (p = 0; p < PLAYERS; p++)
        ok &= in_game(p) && G64FirstPerson() == 0;
    check(ok, "the script turns the mode off on every machine");
    snprintf(text, sizeof text, "%s in Atlantis 1", name);
    clean(text);
    stop(e, rom, romSize);
}

/* The test's lines for game.look: the first call is at frame 60. The sums stop at frame 250, which every machine has
   confirmed when the test reads them. */
static const char lookLines[] =
    "game.first_person('steady')\n"
    "lookEarly, lookN0, lookN1, lookNone1, lookSum = 0, 0, 0, 0, 0\n"
    "lookY0, lookP0 = -9, -9\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if f < 60 or f > 250 then return end\n"
    "  local y, p = game.look(0)\n"
    "  if y then lookN0 = lookN0 + 1; lookY0 = y; lookP0 = p end\n"
    "  if y and f == 60 then lookEarly = 1 end\n"
    "  y, p = game.look(1)\n"
    "  if y then lookN1 = lookN1 + 1; lookSum = lookSum + math.sin(y) * math.cos(p)\n"
    "  elseif f > 62 then lookNone1 = lookNone1 + 1 end\n"
    "  if game.look(2) or game.look(15) then lookEarly = 1 end\n"
    "end\n";

static void look(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double v[2][7];
    unsigned h[2] = {0, 0};
    int p, k, ok = 1;
    static const char *const names[7] = {"lookEarly", "lookN0", "lookN1", "lookNone1", "lookSum", "lookY0", "lookP0"};
    still = 0;
    looker = 1;
    if (!start(e, boot, ATLANTIS1, NULL, lookLines)) {
        looker = 0;
        return;
    }
    run(40);
    for (p = 0; p < PLAYERS; p++)
        ok &= in_game(p) && G64ModsHash() != 0;
    run(260);
    for (p = 0; p < PLAYERS; p++) {
        ok &= in_game(p) && G64LuaActive();
        for (k = 0; k < 7; k++)
            v[p][k] = G64LuaGlobal(names[k]);
        h[p] = G64ModsHash();
    }
    snprintf(text, sizeof text,
             "game.look: player 0 looks along yaw %.4f and pitch %.4f in %.0f frames; player 1 has a direction in %.0f "
             "frames and none in %.0f (sum %.4f); nothing at the first call (%.0f)",
             v[0][5], v[0][6], v[0][1], v[0][2], v[0][3], v[0][4], v[0][0]);
    check(ok && v[0][0] == 0 && v[0][1] >= 185 && v[0][2] >= 160 && v[0][3] >= 15 && v[0][5] > 1.5707 &&
              v[0][5] < 1.5709 && v[0][6] > 0.3926 && v[0][6] < 0.3928,
          text);
    /* The machines are at different frames, and player 1's direction of the frame is in the hash: the host's hash
       checks compare equal frames (clean). */
    check(memcmp(v[0], v[1], sizeof v[0]) == 0 && h[0] != 0 && h[1] != 0,
          "game.look: both machines read the same directions, and their hashes hold them");
    clean("game.look in Atlantis 1");
    looker = 0;
    stop(e, rom, romSize);
}

/* The test's lines for game.input('no_z'): from frame 100 on, how far player 0's glove is from where it was then, and
   the frames in which the script read Z. */
static const char noZLines[] =
    "zX, zZ, zFar, zSeen = 0, 0, 0, 0\n"
    "function on_frame()\n"
    "  local f = game.frame()\n"
    "  if not game.has_player(0) or f < 100 or f > 300 then return end\n"
    "  local x, y, z = game.pos(0)\n"
    "  if f == 100 then zX, zZ = x, z end\n"
    "  local d = math.sqrt((x - zX) ^ 2 + (z - zZ) ^ 2)\n"
    "  if d > zFar then zFar = d end\n"
    "  if game.buttons(0) & 0x2000 ~= 0 then zSeen = zSeen + 1 end\n"
    "end\n";

static void no_z(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300], lines[1024];
    double far[2][2], seen[2][2];
    int p, pass, ok = 1;
    for (pass = 0; pass < 2; pass++) {
        still = 0;
        zTapper = 1;
        snprintf(lines, sizeof lines, "%s%s", pass ? "game.input('no_z')\n" : "", noZLines);
        if (!start(e, boot, ATLANTIS1, NULL, lines)) {
            zTapper = 0;
            return;
        }
        run(350);
        for (p = 0; p < PLAYERS; p++) {
            ok &= in_game(p) && G64LuaActive();
            far[pass][p] = G64LuaGlobal("zFar");
            seen[pass][p] = G64LuaGlobal("zSeen");
        }
        clean(pass ? "game.input('no_z') in Atlantis 1" : "Z taps in Atlantis 1");
        zTapper = 0;
        stop(e, rom, romSize);
    }
    snprintf(text, sizeof text,
             "game.input('no_z'): Z taps move the glove %.0f without it and %.0f with it; the script reads Z in %.0f "
             "frames",
             far[0][0], far[1][0], seen[1][0]);
    check(ok && far[0][0] > 100 && far[1][0] < 5 && seen[1][0] >= 95 && seen[0][0] == seen[1][0] &&
              far[0][0] == far[0][1] && far[1][0] == far[1][1] && seen[1][0] == seen[1][1],
          text);
}

/* The events of phase 5 in the real game, online: on_start runs once on every machine; player 0's jumps and double
   jumps come as on_action; a puzzle variable that the script sets comes back as on_puzzle; the level's enemies can
   be read. The counts are the same on every machine. */
static const char eventsExtra[] =
    "testStarts, testJumps, testDoubles, testPuzzle, testEnemies, testRead = 0, 0, 0, -1, 0, 0\n"
    "function on_start() testStarts = testStarts + 1; testEnemies = game.enemy_count() end\n"
    "function on_action(p, a)\n"
    "  if p == 0 and a == 'jump' then testJumps = testJumps + 1 end\n"
    "  if p == 0 and a == 'double_jump' then testDoubles = testDoubles + 1 end\n"
    "end\n"
    "function on_puzzle(n, v) if n == 99 then testPuzzle = v end end\n"
    "function on_frame()\n"
    "  if game.frame() == 100 then game.set_var(99, -7) end\n"
    "  if game.frame() == 101 then\n"
    "    for k = 0, game.enemy_count() - 1 do\n"
    "      local x, y, z, kind, alive = game.enemy(k)\n"
    "      if x and kind >= 0 then testRead = testRead + 1 end\n"
    "    end\n"
    "  end\n"
    "end\n";

static void events(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double v[2][6];
    int p, i, same = 1;
    static const char *const names[6] = {"testStarts", "testJumps", "testDoubles", "testPuzzle", "testEnemies",
                                         "testRead"};
    still = 0;
    jumper = 1;
    if (!start(e, boot, ATLANTIS1, NULL, eventsExtra))
        return;
    run(600);
    for (p = 0; p < PLAYERS; p++) {
        in_game(p);
        for (i = 0; i < 6; i++)
            v[p][i] = G64LuaGlobal(names[i]);
    }
    for (i = 0; i < 6; i++)
        same &= v[0][i] == v[1][i];
    snprintf(text, sizeof text,
             "events: %.0f start, %.0f jumps, %.0f double jumps, puzzle %.0f, %.0f enemies, %.0f read; the same on "
             "both machines (%d)",
             v[0][0], v[0][1], v[0][2], v[0][3], v[0][4], v[0][5], same);
    check(same && v[0][0] == 1 && v[0][1] >= 5 && v[0][2] >= 1 && v[0][3] == -7 && v[0][4] > 0 && v[0][5] == v[0][4],
          text);
    clean("events in Atlantis 1");
    stop(e, rom, romSize);
    jumper = 0;
}

/* A hook in the real game, online: before_pickup leaves a pick-up at player 0's glove where it is until frame 200,
   then lets the glove take it. The glove stands still on it. */
static const char hookExtra[] =
    "testAsked, testTaken, testTakenAt, testSpawned = 0, 0, -1, 0\n"
    "function before_pickup(p, kind)\n"
    "  if p == 0 then testAsked = testAsked + 1 end\n"
    "  return game.frame() >= 200\n"
    "end\n"
    "function on_pickup(p) if p == 0 then testTaken = testTaken + 1; testTakenAt = game.frame() end end\n"
    "function on_frame()\n"
    "  if game.frame() == 60 and game.has_player(0) then\n"
    "    local x, y, z = game.pos(0)\n"
    "    if game.spawn_pickup(0, x, y, z, 100) then testSpawned = 1 end\n"
    "  end\n"
    "end\n";

static void hooks(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double v[2][4];
    int p, i, same = 1;
    static const char *const names[4] = {"testSpawned", "testAsked", "testTaken", "testTakenAt"};
    still = 1;
    jumper = 0;
    if (!start(e, boot, ATLANTIS1, NULL, hookExtra))
        return;
    run(400);
    for (p = 0; p < PLAYERS; p++) {
        in_game(p);
        for (i = 0; i < 4; i++)
            v[p][i] = G64LuaGlobal(names[i]);
    }
    for (i = 0; i < 4; i++)
        same &= v[0][i] == v[1][i];
    snprintf(text, sizeof text,
             "hooks: the pick-up is there (%.0f), before_pickup stops it %.0f times, then it is taken %.0f times at "
             "frame %.0f; the same on both machines (%d)",
             v[0][0], v[0][1], v[0][2], v[0][3], same);
    check(same && v[0][0] == 1 && v[0][1] >= 100 && v[0][2] == 1 && v[0][3] >= 200 && v[0][3] <= 202, text);
    clean("hooks in Atlantis 1");
    stop(e, rom, romSize);
    still = 0;
}

/* Objects in the real game, online: at frame 100 the script spawns a copy of the level's first enemy by player 0,
   moves it, and moves the first platform that moves; at frame 200 it removes the copy. */
static const char objectsExtra[] =
    "testSpawned, testAlive, testMovedTo, testPlatform, testRemoved, testGone = -1, 0, 0, -1, 0, 0\n"
    "function on_frame()\n"
    "  if game.frame() == 100 and game.has_player(0) then\n"
    "    local _, _, _, kind = game.enemy(0)\n"
    "    local x, y, z = game.pos(0)\n"
    "    testSpawned = game.spawn_enemy(kind, x + 150, y + 20, z) or -2\n"
    "    if testSpawned >= 0 and game.move_enemy(testSpawned, x + 200, y + 20, z) then\n"
    "      local ex = game.enemy(testSpawned)\n"
    "      testMovedTo = ex - x\n"
    "    end\n"
    "    for k = 0, game.platform_count() - 1 do\n"
    "      local px, py, pz = game.platform(k)\n"
    "      if px and game.move_platform(k, px, py + 30, pz) then testPlatform = k break end\n"
    "    end\n"
    "  end\n"
    "  if game.frame() == 101 and testSpawned >= 0 then\n"
    "    local _, _, _, _, alive = game.enemy(testSpawned)\n"
    "    testAlive = alive and 1 or 0\n"
    "  end\n"
    "  if game.frame() == 200 and testSpawned >= 0 then\n"
    "    testRemoved = game.remove_enemy(testSpawned) and 1 or 0\n"
    "  end\n"
    "  if game.frame() == 201 and testSpawned >= 0 then\n"
    "    local _, _, _, _, alive = game.enemy(testSpawned)\n"
    "    testGone = alive and 0 or 1\n"
    "  end\n"
    "end\n";

static void objects(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    double v[2][6];
    int p, i, same = 1;
    static const char *const names[6] = {"testSpawned", "testAlive", "testMovedTo", "testPlatform", "testRemoved",
                                         "testGone"};
    still = 1;
    jumper = 0;
    if (!start(e, boot, ATLANTIS1, NULL, objectsExtra))
        return;
    run(300);
    for (p = 0; p < PLAYERS; p++) {
        in_game(p);
        for (i = 0; i < 6; i++)
            v[p][i] = G64LuaGlobal(names[i]);
    }
    for (i = 0; i < 6; i++)
        same &= v[0][i] == v[1][i];
    snprintf(text, sizeof text,
             "objects: enemy %.0f spawned, alive %.0f, moved to %.0f from the glove, platform %.0f moved, removed %.0f, "
             "gone %.0f; the same on both machines (%d)",
             v[0][0], v[0][1], v[0][2], v[0][3], v[0][4], v[0][5], same);
    check(same && v[0][0] >= 0 && v[0][1] == 1 && v[0][2] > 150 && v[0][3] >= 0 && v[0][4] == 1 && v[0][5] == 1,
          text);
    clean("objects in Atlantis 1");
    stop(e, rom, romSize);
    still = 0;
}

/* The sample game mode Swarm (packs-extra/swarm), a script alone, online in Atlantis 1 with players who stand still:
   its waves bring in enemies that come to the gloves, the enemies' hits cost points and not health, the exits stay
   locked, and both players' screens show the HUD. The test's lines count the new enemies and the hits after the
   pack's own. */
static const char swarmExtra[] =
    "\ntestSpawns, testHits = 0, 0\n"
    "local testHurt = before_hurt\n"
    "function before_hurt(p, d) testHits = testHits + 1 return testHurt(p, d) end\n"
    "function on_enemy_spawn(k) testSpawns = testSpawns + 1 end\n";

static void swarm(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    G64HudItem items[G64_HUD_MAX];
    double v[2][2];
    int p, i, same = 1, health = 1, hud = 1;
    still = 1;
    jumper = 0;
    if (!start(e, boot, ATLANTIS1, "packs-extra/swarm/script.lua", swarmExtra))
        return;
    run(1200);
    for (p = 0; p < PLAYERS; p++) {
        int n, own = 0;
        in_game(p);
        v[p][0] = G64LuaGlobal("testSpawns");
        v[p][1] = G64LuaGlobal("testHits");
        health &= G64PlayerHealth(0) == 3 && G64PlayerHealth(1) == 3;
        n = G64LuaHud(p, items, G64_HUD_MAX);
        hud &= n >= 3 && items[0].kind == 2;
        for (i = 0; i < n; i++)
            own |= items[i].kind == 1 && items[i].player == p && strncmp(items[i].text, "POINTS ", 7) == 0;
        hud &= own;
    }
    for (i = 0; i < 2; i++)
        same &= v[0][i] == v[1][i];
    in_game(0);
    snprintf(text, sizeof text,
             "Swarm: %.0f enemies came in, %.0f hits cost no health (%d), the exits are locked (%d), the HUD shows the "
             "points (%d); the same on both machines (%d)",
             v[0][0], v[0][1], health, G64ModsExitLocked(), hud, same);
    check(same && v[0][0] >= 6 && v[0][1] >= 1 && health && G64ModsExitLocked() && hud, text);
    clean("Swarm in Atlantis 1");
    stop(e, rom, romSize);
    still = 0;
}

/* The work of every pack's script, online with rollback: each pack plays 600 frames in its start level, and the test
   prints the most work that one frame's call and one frame's hooks used, against their limits. The work is counted
   in steps of Lua (g64lua.c), the same on every machine. The time each pack took goes to stderr, which differs. */
void G64LuaWorkPeak(long long *frame, long long *hooks);

static void work(Engine *e, const void *boot) {
    static const struct {
        const char *dir;
        int level;
    } packs[] = {{"packs/flood", 10},           {"packs/clones", 10},          {"packs-extra/basketball", 38},
                 {"packs-extra/basketball-sim", 38}, {"packs-extra/chaos", 10}, {"packs-extra/garib-race", 10},
                 {"packs-extra/glod", 20},      {"packs-extra/hide-and-seek", 10}, {"packs-extra/horror", 10},
                 {"packs-extra/hot-floor", 10}, {"packs-extra/hot-potato", 10}, {"packs-extra/hunter-1", 10},
                 {"packs-extra/lava-waves", 10}, {"packs-extra/non-stop", 8},  {"packs-extra/non-stop-christmas", 8},
                 {"packs-extra/prop-hunt", 10},
                 {"packs-extra/shrinking-world", 10}, {"packs-extra/swarm", 10}, {"packs-extra/tag", 10},
                 {"packs-extra/tethered", 10}, {"templates/game-mode", 10}, {"templates/level", 10}};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char path[128], text[300];
    unsigned k;
    still = 0;
    jumper = 1;
    for (k = 0; k < sizeof packs / sizeof packs[0]; k++) {
        long long frame = 0, hooks = 0;
        clock_t t0;
        snprintf(path, sizeof path, "%s/script.lua", packs[k].dir);
        if (!start(e, boot, packs[k].level, path, ""))
            return;
        t0 = clock();
        run(600);
        fprintf(stderr, "work: %s took %.0f ms of processor time for 600 frames of 3 machines\n", packs[k].dir,
                (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
        in_game(0);
        G64LuaWorkPeak(&frame, &hooks);
        snprintf(text, sizeof text, "work of %s: a frame's call up to %lld of 2000000, its hooks up to %lld of 1000000",
                 packs[k].dir, frame, hooks);
        check(G64LuaActive() && frame < 2000000 / 2 && hooks < 1000000 / 2, text);
        stop(e, rom, romSize);
    }
    jumper = 0;
}

/* Several packs' scripts in one session: Flood and Swarm, then a test script of a third pack. Each keeps its own
   variables, its own values of the session and its own options, and each runs within its share of a frame's work. The
   test script asks to add to its own value 1, and the host sets its option 0. None of the scripts stops. */
static const char severalExtra[] =
    "testFrames, testFlood = 0, 0\n"
    "function on_frame()\n"
    "  testFrames = testFrames + 1\n"
    "  if game.frame() == 40 and game.has_player(0) then game.add_session(1, 4) end\n"
    "  testOwn = game.session(1)\n"
    "  testOption = game.option(0, 'X', 2, 0, 9)\n"
    "end\n";

static void several(Engine *e, const void *boot) {
    static const char *const files[2] = {"packs/flood/script.lua", "packs-extra/swarm/script.lua"};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    double v[2][5];
    long long frame = 0, hooks = 0;
    int p, i, same = 1;
    still = 0;
    jumper = 1;
    if (!start_list(e, boot, ATLANTIS1, files, 2, severalExtra))
        return;
    g64_ihost_set_script_option(host, 2, 0, 7);
    run(600);
    for (p = 0; p < PLAYERS; p++) {
        in_game(p);
        v[p][0] = G64LuaGlobalOf(2, "testFrames");
        v[p][1] = G64LuaGlobalOf(2, "testOwn");
        v[p][2] = G64LuaGlobalOf(2, "testOption");
        v[p][3] = G64LuaGlobalOf(0, "testFrames") + G64LuaGlobalOf(1, "testFrames");
        v[p][4] = G64LuaStops();
    }
    for (i = 0; i < 5; i++)
        same &= v[0][i] == v[1][i];
    in_game(0);
    G64LuaWorkPeak(&frame, &hooks);
    snprintf(text, sizeof text,
             "Flood, Swarm and a test script together: %.0f frames, own value %.0f, option %.0f, its variable in the "
             "others %.0f, stops %.0f; a frame's call up to %lld of 666666, hooks up to %lld of 333333; the same on "
             "both machines (%d)",
             v[0][0], v[0][1], v[0][2], v[0][3], v[0][4], frame, hooks, same);
    check(same && v[0][0] > 500 && v[0][1] == 4 && v[0][2] == 7 && v[0][3] == -2 && v[0][4] == 0 &&
              frame < 2000000 / 3 && hooks < 1000000 / 3,
          text);
    clean("three scripts in Atlantis 1");
    stop(e, rom, romSize);
    jumper = 0;
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (mods ROM)\n");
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
    flood(e, boot);
    clones(e, boot);
    first_person(e, boot, 1, "game.first_person('always')");
    first_person(e, boot, 2, "game.first_person('steady')");
    look(e, boot);
    no_z(e, boot);
    events(e, boot);
    hooks(e, boot);
    objects(e, boot);
    swarm(e, boot);
    work(e, boot);
    several(e, boot);
    printf("%s the game-mode packs keep their rules and the game the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
