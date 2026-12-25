/* The game-mode packs Hunter 1 to Hunter 6 and Horror (packs-extra/hunter-1 to hunter-6, packs-extra/horror) with
 * the real game, with the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages, as in mods.c.
 * The test adds a few lines to the end of the pack's script: they count what happened in global variables that the
 * test reads. Every machine runs the same lines.
 *   - The seven scripts are the same but for the lines that name the difficulty and Horror.
 *   - Each difficulty, in Atlantis 1: player 0 runs away from the start and stands; player 1 steps from side to side
 *     near the start. The hunter comes out, catches a player, who is out: that glove takes no input and the hunter
 *     never chases it. The hunter then catches the other player. Both stay caught for 2 seconds, and the round ends:
 *     both start the level again. The screen shows the hunter's distance in meters (Horror: none).
 *   - Hunter 3 with BACK AFTER at 5 seconds: player 1's glove keeps away from the hunter. Player 0 is caught, and their
 *     glove, hurt and killed by the game while it is out, stays alive. They watch player 1. After 5 seconds, once
 *     the hunter is far from the start, they are back in play in the same round.
 *   - Horror: the same, and both games are in First Person (Steady).
 *   - Hunter 1, Atlantis 1: player 0's glove is put on every garib of the level in turn. Three of its 50 garibs come
 *     out only through the level's puzzles, so the test's lines give the level 40. Once 40 are taken, the
 *     hunter goes and the exit opens. The host's option HUNTER WAITS is at 10 seconds: the hunter that comes out
 *     in the session's first level waits 200 frames.
 *   - In every run no machine is told of a desync, every hash check of the host matches, frames were run again, and
 *     the hunter's part of the hash is set on both machines.
 *
 * Usage: hunter ROM. Without a ROM file it prints that it was skipped and exits with 0. make hunter runs it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"

int G64Level(void);
int G64ModsExitLocked(void);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
int G64FirstPerson(void);
unsigned int G64HunterHash(void);
int G64HunterPosition(int k, float *x, float *y, float *z);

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
        else if (player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* Both players stand at the level's start. Player 1's stick moves a little inside the game's dead zone: the glove
   stays still, but the other machine's guesses about it are sometimes wrong, and the games go back and run frames
   again. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    int step = 3;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? step : -step);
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
    FILE *f = fopen(file, "rb");
    long n;
    size_t extraSize = strlen(extra);
    int p;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    withScript = malloc(romSize + (size_t)n + extraSize);
    if (!withScript || fread(withScript + romSize, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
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


/* 1 when the two scripts are the same but for the lines that name the difficulty and Horror. */
static char *read_text(const char *file) {
    FILE *f = fopen(file, "rb");
    long n;
    char *t;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    t = malloc((size_t)n + 1);
    if (t && fread(t, 1, (size_t)n, f) != (size_t)n) {
        free(t);
        t = NULL;
    }
    if (t)
        t[n] = 0;
    fclose(f);
    return t;
}

/* The text without its lines that start with "local DIFFICULTY" and "local HORROR", and without the line of the option
   HUNTER WAITS: its default differs. */
static void strip(char *t) {
    char *r = t, *w = t;
    while (*r) {
        char *end = strchr(r, '\n');
        size_t len = end ? (size_t)(end - r + 1) : strlen(r);
        if (strncmp(r, "local DIFFICULTY", 16) != 0 && strncmp(r, "local HORROR", 12) != 0 &&
            strncmp(r, "  return game.option(0, \"HUNTER WAITS\"", 38) != 0) {
            memmove(w, r, len);
            w += len;
        }
        r += len;
    }
    *w = 0;
}

static const char *const scripts[7] = {
    "packs-extra/hunter-1/script.lua", "packs-extra/hunter-2/script.lua", "packs-extra/hunter-3/script.lua",
    "packs-extra/hunter-4/script.lua", "packs-extra/hunter-5/script.lua", "packs-extra/hunter-6/script.lua",
    "packs-extra/horror/script.lua",
};

static void same_scripts(void) {
    char *first = read_text(scripts[0]);
    int i, ok = first != NULL;
    if (first)
        strip(first);
    for (i = 1; i < 7 && ok; i++) {
        char *t = read_text(scripts[i]);
        if (!t) {
            ok = 0;
            break;
        }
        strip(t);
        ok = strcmp(t, first) == 0;
        free(t);
    }
    free(first);
    check(ok, "the seven scripts differ only in their difficulty and Horror lines and the default of HUNTER WAITS");
}

/* The test's lines: what the script does is counted. */
static const char countLines[] =
    "\ntestSeen, testOuts, testStarts, testRemoved, testOutMoved, testBad = 0, 0, 0, 0, 0, 0\n"
    "testFirstOut, testRoundEnd, testFirstSeen, testLastOut, testSawMeters = -1, -1, -1, -1, 0\n"
    "local testSetOut = game.set_out\n"
    "game.set_out = function(p, o)\n"
    "  if o then testOuts = testOuts + 1; if testFirstOut < 0 then testFirstOut = game.frame() end; testLastOut = game.frame() end\n"
    "  testSetOut(p, o)\n"
    "end\n"
    "local testStart = game.to_start\n"
    "game.to_start = function(p) local r = testStart(p); if r then testStarts = testStarts + 1 end; return r end\n"
    "testSpawnAt, testSpawnDist, testHold, testSawCaught, testSawCount = -1, -1, -1, 0, 0\n"
    "local testShow = game.show\n"
    "game.show = function(p, text, ...)\n"
    "  if string.find(text, 'Caught ', 1, true) then testSawCaught = 1 end\n"
    "  if string.find(text, 'Runs in ', 1, true) then testSawCount = 1 end\n"
    "  if string.find(text, ' m', 1, true) then testSawMeters = 1 end\n"
    "  return testShow(p, text, ...)\n"
    "end\n"
    "local testHunter = game.hunter\n"
    "game.hunter = function(k, ...)\n"
    "  if select('#', ...) == 0 and game.hunter_pos(k) then\n"
    "    testRemoved = testRemoved + 1\n"
    "    if testRoundEnd < 0 then testRoundEnd = game.frame() end\n"
    "  end\n"
    "  local d, x, y, z, wait = ...\n"
    "  if d and testSpawnAt < 0 then\n"
    "    testSpawnAt, testHold = game.frame(), wait or 0\n"
    "    for p = 0, 15 do\n"
    "      if game.has_player(p) then\n"
    "        local px, py, pz = game.pos(p)\n"
    "        local dd = math.sqrt((x - px) ^ 2 + (z - pz) ^ 2)\n"
    "        if testSpawnDist < 0 or dd < testSpawnDist then testSpawnDist = dd end\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  testHunter(k, ...)\n"
    "end\n"
    "local testOutAt\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  if game.hunter_pos(0) then\n"
    "    testSeen = testSeen + 1\n"
    "    if testFirstSeen < 0 then testFirstSeen = game.frame() end\n"
    "  end\n"
    "  local t = game.hunter_target(0)\n"
    "  if t and game.out(t) then testBad = testBad + 1 end\n"
    "  if game.has_player(1) and game.out(1) then\n"
    "    local x, y, z = game.pos(1)\n"
    "    if not testOutAt then testOutAt = {x, z} end\n"
    "    local d = math.abs(x - testOutAt[1]) + math.abs(z - testOutAt[2])\n"
    "    if d > testOutMoved then testOutMoved = d end\n"
    "  else\n"
    "    testOutAt = nil\n"
    "  end\n";
/* With collect set, player 0's glove goes to each of the level's garibs in turn, one every 3 frames from frame 60. */
static const char collectLines[] =
    "  local f = game.frame()\n"
    "  if f >= 60 and f % 3 == 0 and game.has_player(0) then\n"
    "    local k = ((f - 60) // 3) % game.garib_count()\n"
    "    local x, y, z, can = game.garib(k)\n"
    "    if x then game.place(0, x, y, z) end\n"
    "    testG0, testTotal, testCount = game.garibs(0), game.level_garibs(), game.garib_count()\n"
    "  end\n";

/* Both machines' games: in the script's level, with the hunter's part of the hash set. */
static void hashed(const char *name) {
    char text[200];
    unsigned h[PLAYERS];
    int p, ok = 1;
    unsigned long long again = 0;
    for (p = 0; p < PLAYERS; p++) {
        ok &= in_game(p) && G64LuaActive() && G64Level() == ATLANTIS1;
        h[p] = ok ? G64HunterHash() : 0;
        ok &= h[p] != 0;
        again += g64_iclient_rollback_frames(player[p]);
    }
    snprintf(text, sizeof text, "%s: both games hold the hunter in their hashes (%08x %08x), %llu frames run again", name,
             h[0], h[1], again);
    check(ok && again > 0, text);
}

/* Each difficulty's fastest step across the ground, in units a frame (g64hunter.c's kinds), and the touch's reach. */
static const double fastest[8] = {0, 5.25, 7.0, 7.0, 8.75, 8.75, 3.85, 8.75};
#define TOUCH 30.0
/* About 10 seconds of a glove's run (7 units a frame). */
#define FAR_ENOUGH 1400.0

/* The fair start: the hunter came out at least FAR_ENOUGH from every glove, waited 5 seconds or more, and caught
   nobody before it could have run to them. */
static void fair_start(const char *name, int which) {
    char text[400];
    double at = G64LuaGlobal("testSpawnAt"), dist = G64LuaGlobal("testSpawnDist"), hold = G64LuaGlobal("testHold");
    double first = G64LuaGlobal("testFirstOut");
    double soonest = at + hold + (dist - TOUCH) / fastest[which];
    snprintf(text, sizeof text,
             "%s: the hunter comes out at frame %.0f, %.0f from the nearest glove, and waits %.0f frames; standing "
             "gloves are caught from frame %.0f, not before %.0f",
             name, at, dist, hold, first, soonest);
    check(at > 0 && dist >= FAR_ENOUGH && hold >= 100 && first >= soonest, text);
}

static void hunt(Engine *e, const void *boot, int which) {
    unsigned long long frames = 0;
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char extra[4096], text[400], name[40];
    int horror = which == 7;
    snprintf(name, sizeof name, horror ? "Horror" : "Hunter %d", which);
    snprintf(extra, sizeof extra, "%send\n", countLines);
    if (!start(e, boot, ATLANTIS1, scripts[which - 1], extra))
        return;
    run(300);
    if (horror) {
        int p, ok = 1;
        for (p = 0; p < PLAYERS; p++)
            ok &= in_game(p) && G64FirstPerson() == 2;
        check(ok, "Horror: both games are in First Person (Steady)");
    }
    for (frames = 300; frames < 4000 && G64LuaGlobal("testRoundEnd") < 0; frames += 100) {
        run(100);
        in_game(0);
        if (getenv("HUNTER_DEBUG")) {
            float hx = 0, hy = 0, hz = 0, x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
            int G64PlayerPosition(int p, float *x, float *y, float *z);
            int G64HunterTarget(int k);
            G64HunterPosition(0, &hx, &hy, &hz);
            G64PlayerPosition(0, &x0, &y0, &z0);
            G64PlayerPosition(1, &x1, &y1, &z1);
            printf("  %llu hunter %.0f %.0f %.0f target %d; p0 %.0f %.0f %.0f; p1 %.0f %.0f %.0f\n", frames, hx, hy, hz,
                   G64HunterTarget(0), x0, y0, z0, x1, y1, z1);
        }
    }
    hashed(name);
    fair_start(name, which);
    run(60);
    in_game(0);
    snprintf(text, sizeof text,
             "%s: the last catch at frame %.0f, the round's end at %.0f; the distance in meters shown: %.0f", name,
             G64LuaGlobal("testLastOut"), G64LuaGlobal("testRoundEnd"), G64LuaGlobal("testSawMeters"));
    check(G64LuaGlobal("testRoundEnd") >= G64LuaGlobal("testLastOut") + 40 &&
              G64LuaGlobal("testSawMeters") == (horror ? 0 : 1),
          text);
    snprintf(text, sizeof text,
             "%s: the hunter comes out at frame %.0f; the first catch at %.0f puts a player out, whose glove moves "
             "%.1f while out; the hunter never chases a player who is out (%.0f); the round ends at %.0f, and %.0f "
             "starts of the level follow; the screen showed Caught (%.0f) and the countdown (%.0f); text [%s]",
             name, G64LuaGlobal("testFirstSeen"), G64LuaGlobal("testFirstOut"), G64LuaGlobal("testOutMoved"),
             G64LuaGlobal("testBad"), G64LuaGlobal("testRoundEnd"), G64LuaGlobal("testStarts"),
             G64LuaGlobal("testSawCaught"), G64LuaGlobal("testSawCount"), G64LuaShown(0));
    check(G64LuaGlobal("testFirstSeen") > 0 && G64LuaGlobal("testFirstOut") > G64LuaGlobal("testFirstSeen") &&
              G64LuaGlobal("testOutMoved") < 2.0 && G64LuaGlobal("testBad") == 0 &&
              G64LuaGlobal("testRoundEnd") > G64LuaGlobal("testFirstOut") && G64LuaGlobal("testStarts") >= 2 &&
              G64ModsExitLocked() && G64LuaGlobal("testSawCaught") == 1 && G64LuaGlobal("testSawCount") == 1,
          text);
    snprintf(text, sizeof text, "%s in Atlantis 1", name);
    clean(text);
    stop(e, rom, romSize);
}

/* Player 1's glove goes to the level's garib that is farthest from the hunter, every 10 frames. The frames at which
   player 0 is caught and is back while the hunter is there are kept. */
static const char backLines[] =
    "  local f = game.frame()\n"
    "  testCaught, testBack = testCaught or -1, testBack or -1\n"
    "  if testCaught < 0 and game.out(0) then testCaught = f end\n"
    "  if testCaught > 0 and testBack < 0 and not game.out(0) and game.hunter_pos(0) then testBack = f end\n"
    "  if f >= 60 and f % 10 == 0 and game.has_player(1) and game.hunter_pos(0) then\n"
    "    local hx, hy, hz = game.hunter_pos(0)\n"
    "    local bx, by, bz, best\n"
    "    for k = 0, game.garib_count() - 1 do\n"
    "      local x, y, z = game.garib(k)\n"
    "      if x then\n"
    "        local d = (x - hx) ^ 2 + (z - hz) ^ 2\n"
    "        if not best or d > best then bx, by, bz, best = x, y + 10, z, d end\n"
    "      end\n"
    "    end\n"
    "    if bx then game.place(1, bx, by, bz) end\n"
    "  end\n";

static void comes_back(Engine *e, const void *boot) {
    int G64HideWatching(int player);
    int G64LuaBefore(const char *event, int a, int b, int n);
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char extra[8192], text[300];
    int frames, hurt = 1, death = 1, watched = -1;
    snprintf(extra, sizeof extra, "%s%send\n", countLines, backLines);
    if (!start(e, boot, ATLANTIS1, scripts[2], extra))
        return;
    /* BACK AFTER, the script's option 1, at 5 seconds. */
    g64_ihost_set_option(host, 1, 5);
    for (frames = 0; frames < 3000 && !(G64LuaGlobal("testCaught") > 0); frames += 10) {
        run(10);
        in_game(0);
    }
    run(60);
    in_game(0);
    watched = G64HideWatching(0);
    hurt = G64LuaBefore("before_hurt", 0, 1, 2);
    death = G64LuaBefore("before_death", 0, 0, 1);
    for (frames = 0; frames < 1000 && !(G64LuaGlobal("testBack") > 0); frames += 10) {
        run(10);
        in_game(0);
    }
    snprintf(text, sizeof text,
             "Hunter 3 with BACK AFTER at 5 seconds: player 0 is caught at frame %.0f, watches player %d, isn't hurt "
             "(%d) and doesn't die (%d), and is back at %.0f", G64LuaGlobal("testCaught"), watched, hurt, death,
             G64LuaGlobal("testBack"));
    check(G64LuaGlobal("testCaught") > 0 && watched == 1 && hurt == 0 && death == 0 &&
              G64LuaGlobal("testBack") >= G64LuaGlobal("testCaught") + 100, text);
    clean("Hunter 3, a player who comes back");
    stop(e, rom, romSize);
}

/* In each of the 18 levels with a hunter: where it comes out, from the gloves at the level's start. */
static void spawn_sweep(Engine *e, const void *boot) {
    static const int levels[18] = {10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 26, 27, 30, 31, 32, 35, 36, 37};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char extra[4096], text[200];
    int i;
    snprintf(extra, sizeof extra, "%send\n", countLines);
    for (i = 0; i < 18; i++) {
        double dist;
        if (!start(e, boot, levels[i], scripts[2], extra))
            return;
        run(200);
        in_game(0);
        dist = G64LuaGlobal("testSpawnDist");
        snprintf(text, sizeof text, "level %d: the hunter comes out at frame %.0f, %.0f from the nearest glove",
                 levels[i], G64LuaGlobal("testSpawnAt"), dist);
        check(G64LuaGlobal("testSpawnAt") > 0 && dist >= FAR_ENOUGH, text);
        stop(e, rom, romSize);
    }
}

static void garibs(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char extra[4096], text[300];
    float x, y, z;
    int locked, there;
    snprintf(extra, sizeof extra, "\ngame.level_garibs = function() return 40 end\n%s%send\n", countLines,
             collectLines);
    if (!start(e, boot, ATLANTIS1, scripts[0], extra))
        return;
    /* HUNTER WAITS, the script's option 0, at 10 seconds. */
    g64_ihost_set_option(host, 0, 10);
    run(1000);
    in_game(0);
    snprintf(text, sizeof text, "Hunter 1 with HUNTER WAITS at 10 seconds: the hunter comes out at frame %.0f and "
             "waits %.0f frames", G64LuaGlobal("testSpawnAt"), G64LuaGlobal("testHold"));
    check(G64LuaGlobal("testSpawnAt") > 0 && G64LuaGlobal("testHold") == 200, text);
    locked = G64ModsExitLocked();
    there = G64HunterPosition(0, &x, &y, &z);
    snprintf(text, sizeof text,
             "Hunter 1: player 0's glove takes the garibs (%.0f of %.0f, %.0f in the lists): the exit is open (%d), "
             "no hunter (%d); text [%s]",
             G64LuaGlobal("testG0"), G64LuaGlobal("testTotal"), G64LuaGlobal("testCount"), !locked, there,
             G64LuaShown(0));
    check(!locked && !there && strstr(G64LuaShown(0), "Exit open") != NULL, text);
    clean("Hunter 1, every garib taken");
    stop(e, rom, romSize);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    int which, from = 1, to = 7;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (hunter ROM)\n");
        return 0;
    }
    fclose(rom);
    /* hunter ROM N runs difficulty N alone (7 for Horror). */
    if (argc > 2) {
        from = to = atoi(argv[2]);
    }
    same_scripts();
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
    for (which = from; which <= to; which++)
        hunt(e, boot, which);
    if (argc <= 2) {
        garibs(e, boot);
        comes_back(e, boot);
        spawn_sweep(e, boot);
    }
    printf("%s the hunter packs keep their rules and the game the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
