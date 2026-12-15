/* The Non-stop packs (packs-extra/non-stop and packs-extra/non-stop-straight) with the real game, with the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages, as in
 * mods.c. The super-wayroom is made from the ROM as the online program makes it (src/client/nonstop.c), and goes
 * after the ROM's bytes with the pack's script. The game's test exits (g64TestExits) take the exits, the same on
 * every machine.
 *   - The super-wayroom: its size, its banks and the textures of the way room's copies that took their world's look.
 *     The players arrive in Atlantis's part, at gate 1. The doors past level 1 are shut.
 *   - A door leads to Atlantis 1, and both players go. The level starts with no fade and no stars, and the glove is
 *     free sooner than the game's 65 frames. The timer starts. Level select and the health cheat put CHEATS after it.
 *   - Atlantis 1, 2, 3 and the boss lead on. The boss's end leads back to the super-wayroom, in Carnival's part. A
 *     crystal more is due. Atlantis's doors are open; Carnival's are shut.
 *   - The bonus door leads to Atlantis's bonus level, and its end back to Atlantis's part.
 *   - With "straight", the boss's end leads to Carnival 1. After Space's last boss both lead to the bridge.
 *   - At the fountain with 7 crystals due: they fly in one after another, 10 frames apart. The timer stops at the
 *     last one's start, and the players are held. The game's ending then leads to the outro.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: nonstop ROM. Without a ROM file it prints that it was skipped and exits with 0. make nonstop runs it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/cheats.h"
#include "../../src/client/instances.h"
#include "../../src/client/nonstop.h"
#include "../../src/client/pack.h"
#include "../../src/client/rombanks.h"

typedef struct {
    int level, frame, player, type;
} G64TestExit;
extern G64TestExit g64TestExits[8];
int G64Level(void);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64PlatformPosition(int tag, float *x, float *y, float *z);
int G64LevelUnplayable(void);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64HideBoardLine(int line);
int JallocFreeBlocks(void);
void G64PackTableCounts(int *numTex, int *numObj);
void G64NonStopTestState(int out[5]);
int G64NonStopStopFrame(void);
extern int g64NonStopRemapped, g64NonStopKept;

/* enum Level and enum ExitType (weemitt/include/enums.h). */
enum {
    CAVE = 8, ATLANTIS1 = 10, ATLANTIS2 = 11, ATLANTIS3 = 12, ATLANTISBOSS = 13, ATLANTISBONUS = 14, CARNIVAL1 = 15,
    SPACEBOSS1 = 38, SPACEBOSS_TWEEN = 39, SPACEBOSS3 = 40, OUTRO = 47
};
enum { LEVEL_EXIT = 1, SUB_LEVEL_EXIT = 2, WORLD_EXIT = 3, BONUS_DONE_EXIT = 5 };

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
static int failed, walk;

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

/* Player 1 steps left and right: the other machine's guesses are sometimes wrong, and the games run frames again. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? 3 : -3);
    /* At the fountain, player 0 walks forward from frame 60. */
    if (p == 0 && walk && f >= 60)
        in.y = -80;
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

/* Runs until both machines are in level, at most frames frames. Returns the frames it took, or -1. */
static int run_to(int level, int frames) {
    int f;
    for (f = 0; f < frames; f++) {
        if (g64_iclient_level(player[0]) == level && g64_iclient_level(player[1]) == level &&
            !g64_iclient_moving(player[0]) && !g64_iclient_moving(player[1]))
            return f;
        run(1);
    }
    return -1;
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

/* The ROM, the script with the test's lines, and the super-wayroom, as the online program lays them out. */
static uint8_t *buffer;
static uint8_t *hall;
static size_t hallSize;

/* The test's exits go into the state after power-on: every game is built from it, and each game's state holds them. */
static void set_exits(Engine *e, void *boot, const G64TestExit *exits, int n) {
    int i;
    engine_load(e, boot);
    for (i = 0; i < 8; i++)
        g64TestExits[i] = i < n ? exits[i] : (G64TestExit){-1, 0, 0, 0};
    engine_save(e, boot);
}

static int start(Engine *e, void *boot, int mode, const g64_progress *progress, const char *extra,
                 const G64TestExit *exits, int numExits) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen("packs-extra/non-stop/script.lua", "rb");
    long n;
    size_t extraSize = strlen(extra), hallAt;
    int p;
    if (!f) {
        check(0, "the pack's script is there");
        return 0;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    hallAt = (romSize + (size_t)n + extraSize + 7) & ~(size_t)7;
    buffer = calloc(1, hallAt + hallSize);
    if (!buffer || fread(buffer + romSize, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
    fclose(f);
    memcpy(buffer, rom, romSize);
    memcpy(buffer + romSize + n, extra, extraSize);
    memcpy(buffer + hallAt, hall, hallSize);
    engine_set_rom(e, buffer, hallAt + hallSize);
    g64_instances_pack_script((unsigned)romSize, (unsigned)((size_t)n + extraSize));
    g64_instances_pack(G64_NONSTOP_LEVEL, (unsigned)hallAt, (unsigned)hallSize);
    g64_instances_nonstop(mode);
    g64_instances_start_progress(progress);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    set_exits(e, boot, exits, numExits);
    host = g64_ihost_new_with(e, boot, PLAYERS, 3u, none, CAVE, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, PLAYERS, 3u, none, p, CAVE, WINDOW, DEADLINE, player_send, &ids[p]);
    }
    return host && player[0] && player[1];
}

static void stop(Engine *e, void *boot, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    g64_instances_pack(-1, 0, 0);
    g64_instances_nonstop(0);
    g64_instances_start_progress(NULL);
    set_exits(e, boot, NULL, 0);
    engine_set_rom(e, rom, romSize);
    free(buffer);
    buffer = NULL;
}

static void clean(const char *what) {
    char text[200];
    unsigned desyncs = g64_iclient_desyncs(player[0]) + g64_iclient_desyncs(player[1]);
    unsigned long long again = g64_iclient_rollback_frames(player[0]) + g64_iclient_rollback_frames(player[1]);
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
}

/* Where player p's glove is, on machine 0. */
static void glove(int p, float *x, float *y, float *z) {
    *x = *y = *z = 0;
    if (in_game(0))
        G64PlayerPosition(p, x, y, z);
}

/* 1 when door tag (1 to 4) of world w has moved away. */
static int door_open(int w, int tag) {
    float x, y, z;
    return in_game(0) && G64PlatformPosition(G64_NONSTOP_TAG(w, tag), &x, &y, &z) && y == -5000.0f;
}

/* Runs to the level and says how it started: frames to arrive, no fade and no stars, and the glove's frames without
   control on its first frames. */
static void arrive(int level, const char *name) {
    char text[240];
    int f = run_to(level, 200), s[5] = {0};
    run(3);
    if (in_game(0))
        G64NonStopTestState(s);
    snprintf(text, sizeof text,
             "%s: both players arrive in %d frames; fade %d, stars %d, frames without control %d (the game's opening "
             "has 65 or more)",
             name, f, s[0], s[1], s[2]);
    check(f >= 0 && s[0] == 0 && s[1] == 0 && s[2] < 50, text);
}

static const char timerExtra[] = "\nlocal testFrame = on_frame\n"
                                 "function on_frame()\n"
                                 "  testFrame()\n"
                                 "  testStart, testStop, testClock = game.session(0), game.session(1), game.clock()\n"
                                 "  testCheats = game.session(15)\n"
                                 "end\n";

static void run_of_atlantis(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    /* Every visit of the super-wayroom takes Atlantis 1's door at its frame 120: the checks there come before it. */
    const G64TestExit exits[] = {{CAVE, 120, 0, G64_NONSTOP_EXIT(1, 0)},
                                 {ATLANTIS1, 100, 0, LEVEL_EXIT},
                                 {ATLANTIS2, 30, 0, LEVEL_EXIT},
                                 {ATLANTIS3, 30, 0, LEVEL_EXIT},
                                 {ATLANTISBOSS, 30, 0, WORLD_EXIT}};
    char text[300];
    int tex = -1, obj = -1, s[5] = {0}, blocks = 0;
    float x, y, z;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 5))
        return;
    run(100);
    if (in_game(0)) {
        G64PackTableCounts(&tex, &obj);
        blocks = JallocFreeBlocks();
        G64NonStopTestState(s);
    }
    snprintf(text, sizeof text,
             "the super-wayroom plays: %u bytes, %d texture banks and %d object banks in its table, %d of 1280 heap "
             "blocks free; the way room's copies took %d textures of their worlds and kept %d",
             (unsigned)hallSize, tex, obj, blocks, g64NonStopRemapped, g64NonStopKept);
    check(in_game(0) && G64Level() == CAVE && !G64LevelUnplayable() && tex == 6 && obj == 12 && blocks > 100, text);
    glove(0, &x, &y, &z);
    snprintf(text, sizeof text, "the players arrive in Atlantis's part, at %.0f %.0f %.0f; a crystal is due (%d of %d)",
             x, y, z, s[3], s[4]);
    check(x > G64_NONSTOP_COPY_X(1) - 600 && x < G64_NONSTOP_COPY_X(1) + 600 && s[4] == 1, text);
    check(!door_open(1, 1) && !door_open(1, 2) && !door_open(1, 3), "Atlantis's doors past level 1 are shut");
    arrive(ATLANTIS1, "the door to Atlantis 1");
    run(60);
    snprintf(text, sizeof text, "the timer starts with Atlantis 1: at the session's frame %.0f, now %.0f",
             G64LuaGlobal("testStart") - 1, G64LuaGlobal("testClock"));
    check(in_game(0) && G64LuaGlobal("testStart") > 1 && G64LuaGlobal("testClock") > G64LuaGlobal("testStart"), text);
    arrive(ATLANTIS2, "Atlantis 1's end leads to Atlantis 2");
    arrive(ATLANTIS3, "Atlantis 2's end leads to Atlantis 3");
    arrive(ATLANTISBOSS, "Atlantis 3's end leads to the boss");
    arrive(CAVE, "the boss's end leads back to the super-wayroom");
    run(30);
    glove(0, &x, &y, &z);
    if (in_game(0))
        G64NonStopTestState(s);
    snprintf(text, sizeof text, "back in Carnival's part, at %.0f %.0f %.0f; crystals due: %d", x, y, z, s[4]);
    check(x > G64_NONSTOP_COPY_X(2) - 600 && x < G64_NONSTOP_COPY_X(2) + 600 && s[4] == 2, text);
    check(door_open(1, 1) && door_open(1, 2) && door_open(1, 3) && !door_open(2, 1),
          "Atlantis's doors are open; Carnival's are shut");
    {
        /* A cheat marks the time. The host's own player uses Level select to the super-wayroom, where both players
           are already: they stay. Then full health. Each counts. */
        const char *before = in_game(0) ? G64HideBoardLine(0) : NULL, *after;
        g64_cheat_msg m = {1, G64_CHEAT_SEND, 0, CAVE, 0};
        snprintf(text, sizeof text, "no cheat yet, no mark: %s", before ? before : "(none)");
        check(before && strlen(before) == 8 && G64LuaGlobal("testCheats") == 0, text);
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes Level select");
        run(40);
        after = in_game(0) ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text, "Level select marks the time: %s", after ? after : "(none)");
        check(after && strstr(after, "   CHEATS") == after + 8 && G64LuaGlobal("testCheats") == 1 &&
                  g64_iclient_level(player[0]) == CAVE, text);
        m.number = 2;
        m.op = G64_CHEAT_HEALTH;
        m.a = 0;
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes the health cheat");
        run(40);
        {
            int inGame = in_game(0);
            snprintf(text, sizeof text, "the health cheat counts too: %.0f cheats", G64LuaGlobal("testCheats"));
            check(inGame && G64LuaGlobal("testCheats") == 2, text);
        }
    }
    clean("Non-stop through Atlantis");
    stop(e, boot, rom, romSize);
}

static void bonus(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(1, 4)}, {ATLANTISBONUS, 40, 0, BONUS_DONE_EXIT}};
    char text[240];
    float x, y, z;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, "", exits, 2))
        return;
    arrive(ATLANTISBONUS, "the bonus door leads to Atlantis's bonus level");
    arrive(CAVE, "the bonus level's end leads back to the super-wayroom");
    run(20);
    glove(0, &x, &y, &z);
    snprintf(text, sizeof text, "back in Atlantis's part, at %.0f %.0f %.0f", x, y, z);
    check(x > G64_NONSTOP_COPY_X(1) - 600 && x < G64_NONSTOP_COPY_X(1) + 600, text);
    clean("Non-stop's bonus level");
    stop(e, boot, rom, romSize);
}

static void straight(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(1, 3)}, {ATLANTISBOSS, 30, 0, WORLD_EXIT}};
    if (!start(e, boot, G64_PACK_NONSTOP_STRAIGHT, NULL, "", exits, 2))
        return;
    arrive(ATLANTISBOSS, "the boss's door leads to Atlantis's boss");
    arrive(CARNIVAL1, "with Next World, the boss's end leads straight to Carnival 1");
    run(30);
    clean("Non-stop (Next World)");
    stop(e, boot, rom, romSize);
}

static void last_world(Engine *e, void *boot, int mode, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    /* Space's boss runs through three levels: each leads to the next, and the last one's end is the world's. */
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(6, 3)},
                                 {SPACEBOSS1, 30, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS_TWEEN, 30, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS3, 30, 0, WORLD_EXIT}};
    char text[240];
    float x, y, z;
    if (!start(e, boot, mode, NULL, "", exits, 4))
        return;
    arrive(SPACEBOSS1, "the Space boss's door leads to Space's first boss level");
    arrive(SPACEBOSS3, "the boss's levels lead on");
    arrive(CAVE, name);
    run(30);
    glove(0, &x, &y, &z);
    snprintf(text, sizeof text, "%s: at the bridge's gate, %.0f %.0f %.0f", name, x, y, z);
    check(x > -200 && x < 200 && z > 800, text);
    clean(name);
    stop(e, boot, rom, romSize);
}

/* The walk and the bridge: player 0's glove is put on points of the walk, from the cave's way in to Atlantis's part,
   the seams between its pieces and the doorways of Space's and Atlantis's parts among them. 35 frames later it must
   stand there on the floor. The points are at most 700 apart: a glove put much farther in one frame lands too fast,
   and the game restarts it. walkGood counts the points where it stood, walkLast is the last point's number,
   and walkMiss lists the missed ones, two digits each. */
static const char walkExtra[] =
    "\nlocal walkPoints = {{5, 900}, {-300, 1060}, {-700, 980}, {-1400, 870}, {-1400, 980}, {-2100, 980},\n"
    "  {-2800, 980}, {-3500, 980}, {-4200, 980}, {-4900, 980}, {-5600, 980}, {-6300, 980}, {-7000, 980},\n"
    "  {-7700, 980}, {-8400, 980}, {-8400, 870}}\n"
    "walkGood, walkLast, walkMiss = 0, 0, 0\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local f = game.frame() - 120\n"
    "  local k = f // 40 + 1\n"
    "  if f < 0 or not walkPoints[k] then return end\n"
    "  if f % 40 == 0 then game.place(0, walkPoints[k][1], 25, walkPoints[k][2]) end\n"
    "  if f % 40 == 35 then\n"
    "    local x, y, z = game.pos(0)\n"
    "    if x and math.abs(x - walkPoints[k][1]) < 60 and math.abs(z - walkPoints[k][2]) < 60 and y > 5 and y < 30 then\n"
    "      walkGood = walkGood + 1\n"
    "    else\n"
    "      walkMiss = walkMiss * 100 + k\n"
    "    end\n"
    "    walkLast = k\n"
    "  end\n"
    "end\n";

static void bridge(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress p;
    char text[200];
    int f;
    memset(&p, 0, sizeof p);
    p.levels = 0x3FFFFFFFu;
    p.hub_target = 7;
    p.worlds_done = 0x7E;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &p, walkExtra, NULL, 0))
        return;
    for (f = 0; f < 1200 && G64LuaGlobal("walkLast") < 16; f++)
        run(1);
    snprintf(text, sizeof text, "the walk and the bridge hold a glove at %d of 16 points, from the cave to Atlantis's part (missed: %.0f)",
             (int)G64LuaGlobal("walkGood"), G64LuaGlobal("walkMiss"));
    check(G64LuaGlobal("walkGood") == 16, text);
    clean("Non-stop's walk");
    stop(e, boot, rom, romSize);
}

/* The fountain, with 7 crystals due: player 0's glove walks from the bridge's gate toward it from frame 60. The
   timer starts with the super-wayroom here, as no Atlantis 1 comes first. */
static const char fountainExtra[] = "\nlocal testFrame = on_frame\n"
                                    "local testAsked = false\n"
                                    "function on_frame()\n"
                                    "  if game.session(0) == 0 and not testAsked then\n"
                                    "    testAsked = game.add_session(0, game.clock() - game.frame() + 1)\n"
                                    "  end\n"
                                    "  testFrame()\n"
                                    "  testStop = game.clock_stop() or -1\n"
                                    "end\n";

static void fountain(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress p;
    char text[300];
    int s[5] = {0}, f, in[8], k, stopped = -1, ok = 1, gaps = 1, outro;
    memset(&p, 0, sizeof p);
    p.levels = 0x3FFFFFFFu;
    p.hub_target = 7;
    p.worlds_done = 0x7E;
    memset(in, -1, sizeof in);
    walk = 1;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &p, fountainExtra, NULL, 0))
        return;
    for (f = 0; f < 300; f++) {
        run(1);
        if (!in_game(0))
            continue;
        G64NonStopTestState(s);
        if (s[3] >= 1 && s[3] <= 7 && in[s[3]] < 0)
            in[s[3]] = f;
        if (stopped < 0 && G64NonStopStopFrame() >= 0)
            stopped = f;
    }
    for (k = 1; k <= 7; k++)
        ok &= in[k] >= 0;
    for (k = 2; k <= 7; k++)
        gaps &= ok && in[k] - in[k - 1] == 10;
    snprintf(text, sizeof text,
             "at the fountain the 7 crystals fly in one after another: in at frames %d %d %d %d %d %d %d; the timer "
             "stops at frame %d",
             in[1], in[2], in[3], in[4], in[5], in[6], in[7], stopped);
    check(ok && gaps && stopped >= 0 && stopped < in[7] && G64LuaGlobal("testStop") > 0, text);
    outro = run_to(OUTRO, 3000);
    snprintf(text, sizeof text, "the game's ending leads to the outro in %d frames", outro);
    check(outro >= 0, text);
    /* The final time stays on the board through the ending and the credits. */
    run(200);
    {
        const char *board = in_game(0) ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text, "the final time shows during the outro: %s", board ? board : "(none)");
        check(board && strlen(board) == 8 && board[2] == ':' && board[5] == '.', text);
    }
    walk = 0;
    clean("Non-stop's fountain");
    stop(e, boot, rom, romSize);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    unsigned long romSize = 0;
    const uint8_t *rom;
    G64RomBanks *index;
    const char *why;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        printf("skipped: no ROM (nonstop ROM)\n");
        return 0;
    }
    fclose(f);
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
    rom = engine_rom(e, &romSize);
    index = g64_rombanks_build_game(rom, romSize);
    why = index ? g64_nonstop_level(rom, romSize, g64_rombanks_bank_has, index, &hall, &hallSize) : "no index";
    g64_rombanks_free(index);
    check(why == NULL, why ? why : "the super-wayroom is made from the ROM");
    if (why == NULL) {
        run_of_atlantis(e, boot);
        bonus(e, boot);
        straight(e, boot);
        last_world(e, boot, G64_PACK_NONSTOP_WAYROOM, "after Space's last boss, the super-wayroom at the bridge");
        last_world(e, boot, G64_PACK_NONSTOP_STRAIGHT, "with Next World, after Space's last boss, the bridge too");
        bridge(e, boot);
        fountain(e, boot);
    }
    printf("%s Non-stop plays the game in one run, the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(hall);
    free(boot);
    engine_free(e);
    return failed;
}
