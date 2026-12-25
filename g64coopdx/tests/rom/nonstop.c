/* The Non-stop packs (packs-extra/non-stop and packs-extra/non-stop-straight) with the real game, with the ROM.
 *
 * A host and two players run in one process over a simulated network that delays and loses messages, as in
 * mods.c. The super-wayroom is made from the ROM as the online program makes it (src/client/nonstop.c), and goes
 * after the ROM's bytes with the pack's script. The game's test exits (g64TestExits) take the exits, the same on
 * every machine.
 *   - The super-wayroom: its size, its banks and the textures of the way room's copies that took their world's look.
 *     The players arrive in Atlantis's part, at gate 1. The doors past level 1 are shut.
 *   - A door leads to Atlantis 1, and both players go. The level starts with no fade and no stars, and the glove is
 *     free sooner than the game's 65 frames. The timer starts. Level select leaves the time as it is; the health
 *     cheat puts CHEATS after it.
 *   - Atlantis 1, 2, 3 and the boss lead on. The boss's end leads back to the super-wayroom, in Carnival's part. A
 *     crystal more is due. Atlantis's doors are open; Carnival's are shut.
 *   - Each level's win goes to the player who took its exit: the counts are the same on both machines, the board
 *     shows them after the boss, a level played again doesn't count again, and a player who joins late has them.
 *   - The pack's options for the ball: a form forced, R's change limited, the Power Ball for every player, and no
 *     cheat counted for them.
 *   - The medals at the run's end: the ranks, the ties, none with one player, and the ceremony after the timer's stop.
 *   - No lives: a player's deaths are counted from the run's start, last through moves, reach a player who joins late
 *     and show where the game shows the lives. They don't mark the run with CHEATS. The board at the end lists them.
 *   - The flash over a move fades in and out, and stays below full white.
 *   - The bonus door leads to Atlantis's bonus level, and its end back to Atlantis's part.
 *   - With "straight", the boss's end leads to Carnival 1. After Space's last boss both lead to the bridge.
 *   - At the fountain with 7 crystals due: they fly in one after another, 10 frames apart. The timer stops at the
 *     last one's start, and the players are held. The game's ending then leads to the outro.
 *   - The open ways: a glove walks out of Atlantis's doorway, along the walk, through the cave's way in to the
 *     fountain, out again and into Space's part. With 6 crystals due the fountain takes none. After Space's last
 *     boss a glove walks from the bridge into Space's part and back to the fountain: the crystals fly and the outro
 *     follows.
 *   - With EACH PLAYER FINISHES, two players who come to the fountain together: each finish comes 60 frames after the
 *     player's own arrival, and the medal ceremony opens once.
 *   - The portraits over the doors: 30, each with its door's level. The flyovers of all 30 levels draw on one
 *     machine, the plaques take their pictures in the view's copy, and the game's state doesn't change.
 *   - CATCH-UP: a player 2 wins behind gets the boosts of each strength on both machines, the leader none, and the
 *     time shows CATCH-UP from the option's first use on.
 *   - The boosts in the game: with the same inputs, a glove with a boost walks, rolls, jumps, throws, slaps and
 *     bounces more than without one.
 *   - Non-stop (Christmas) (packs-extra/non-stop-christmas): the same run with its timer and its wins. Each machine's
 *     screen has the same 36 flakes of snow, which fall. Each level has the haze, and its garibs are colored. The
 *     option ICE makes the ground slippery and gives it back.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: nonstop ROM. Without a ROM file it prints that it was skipped and exits with 0. make nonstop runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/cheats.h"
#include "../../src/client/flyover.h"
#include "../../src/client/instances.h"
#include "../../src/client/nonstop.h"
#include "../../src/client/pack.h"
#include "../../src/client/rombanks.h"
#include "../../weemitt/src/port/g64hud.h"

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
int G64NonStopMedalsOf(const uint32_t wins[4], uint32_t present, int player[16], int count[16], int medal[16]);
int G64NonStopMedals(int player[16], int count[16], int medal[16]);
int G64NonStopCeremonyTime(void);
int G64PlayerBallType(int player);
int G64ModsBallCanChange(void);
int G64ModsNextBall(int game);
extern int g64NonStopRemapped, g64NonStopKept;
int G64PlayersReady(void);
void G64NonStopView(const char *const *names);
int port_game_draw_view(void *tasks, int max);
unsigned int port_hash_ram(void);
void G64SwapPlayer(int player);
int G64FontDropped(int reset);
unsigned int G64LuaSessionValue(int key);
int G64NonStopHold(void);
unsigned int G64NonStopClock(void);
int G64PlayerThroughExit(int player);
int G64PlayerInLevel(int player);
int G64NonStopDeaths(int player);
int G64HudLives(void);
int G64SoundListener(int player, float *pos, float *yaw, int *maxDist);
int G64PlayerHoldsBall(int player);
int G64NonStopWalkOpened(void);
int G64NonStopDoorPlaces(float (*pos)[3], int *level, int max);
int G64NonStopDoorView(const char *const *levelNames, int count);
void G64NonStopTestCamera(const float eye[3], const float at[3]);
int G64NonStopPortraits(float (*pos)[3], int *level, int max);
int G64NonStopPortraitSeen(const float pos[3], float *depth);
int G64NonStopPortraitShow(int i, unsigned int image);
int G64Boost(int player, int kind);
int G64PlayerHoldsBall(int who);
void G64PlaceBall(int p, float x, float y, float z);
void G64SetBoost(int player, int speed, int jump, int ball);
int G64BallPosition(int p, float *x, float *y, float *z);
int G64FontDraws(char c, int font);
extern int g64Online;
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
void G64StartPlayers(unsigned present);
void G64SetPresent(unsigned present);
void G64SetStartRecord(int world, const void *save);
void port_game_start_level(int level);

/* enum Level and enum ExitType (weemitt/include/enums.h). */
enum {
    CAVE = 8, ATLANTIS1 = 10, ATLANTIS2 = 11, ATLANTIS3 = 12, ATLANTISBOSS = 13, ATLANTISBONUS = 14, CARNIVAL1 = 15,
    SPACEBOSS1 = 38, SPACEBOSS_TWEEN = 39, SPACEBOSS3 = 40, OUTRO = 47
};
enum { LEVEL_EXIT = 1, SUB_LEVEL_EXIT = 2, WORLD_EXIT = 3, BONUS_DONE_EXIT = 5 };

#define PLAYERS 3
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
/* With EACH PLAYER FINISHES at the fountain: player 1 walks forward from this frame of their game, or never (0). */
static uint32_t walk1;
/* The session's players: 2, or 3 with a player who joins late (player 2). */
static int sessionPlayers = 2;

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

static int in_game(int p);

/* A route for player 0's glove: points on the floor (x, z), in order. routeAt is the next point's number, or -1
   without a route. */
static float route[32][2];
static int routeLen, routeAt = -1;

/* Player 0's stick toward the route's next point, from where machine 0's game has the glove and its camera. A point
   counts as reached within 40 units. */
static void steer(rb_input *in) {
    float cam[3], yaw, gx, gy, gz, fx, fz, dx, dz, n, ahead, side;
    int far;
    if (routeAt < 0 || routeAt >= routeLen || !in_game(0) || !G64PlayerPosition(0, &gx, &gy, &gz) ||
        !G64SoundListener(0, cam, &yaw, &far))
        return;
    dx = route[routeAt][0] - gx;
    dz = route[routeAt][1] - gz;
    n = sqrtf(dx * dx + dz * dz);
    if (n < 40.0f) {
        routeAt++;
        return;
    }
    dx /= n;
    dz /= n;
    /* The stick's up is away from the camera. */
    fx = gx - cam[0];
    fz = gz - cam[2];
    n = sqrtf(fx * fx + fz * fz);
    if (n < 1.0f)
        return;
    fx /= n;
    fz /= n;
    ahead = dx * fx + dz * fz;
    side = dz * fx - dx * fz;
    n = fabsf(ahead) > fabsf(side) ? fabsf(ahead) : fabsf(side);
    in->y = (int8_t)(80.0f * ahead / n);
    in->x = (int8_t)(80.0f * side / n);
}

/* Player 1 steps left and right: the other machine's guesses are sometimes wrong, and the games run frames again. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? 3 : -3);
    if (p == 1 && walk1 && f >= walk1) {
        in.x = 0;
        in.y = 80;
    }
    /* At the last gate, the script's camera looks in at the fountain: player 0 walks forward from frame 60. */
    if (p == 0 && walk && f >= 60)
        in.y = 80;
    /* Player 0 follows the route from frame 60. */
    if (p == 0 && routeAt >= 0 && f >= 60)
        steer(&in);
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

/* The pack whose script the games run. */
static const char *scriptPath = "packs-extra/non-stop/script.lua";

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
    FILE *f = fopen(scriptPath, "rb");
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
    /* Each run loses its own messages, whatever ran before it. */
    rng = 24680;
    set_exits(e, boot, exits, numExits);
    host = g64_ihost_new_with(e, boot, sessionPlayers, 3u, none, CAVE, DEADLINE, host_send, NULL);
    for (p = 0; p < 2; p++) {
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, sessionPlayers, 3u, none, p, CAVE, WINDOW, DEADLINE, player_send,
                                         &ids[p]);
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
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < PLAYERS; p++)
        if (player[p]) {
            desyncs += g64_iclient_desyncs(player[p]);
            again += g64_iclient_rollback_frames(player[p]);
        }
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
                                 "  testWins, testWon, testWorld = game.session(2), game.session(6), game.session(7)\n"
                                 "end\n";

/* The board's line k (1 to 8) on machine 0, or "". */
static const char *board_line(int k) {
    const char *t = in_game(0) ? G64HideBoardLine(k - 1) : NULL;
    return t ? t : "";
}

/* The wins on machine p's game, as its script reads them (testWins), or -1. */
static double wins_on(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return -1;
    rb_engine_game_enter(g);
    return G64LuaGlobal("testWins");
}

/* The doors' names: 30 doors, each to its own level of a world, and the view draws the near ones' names without a
   dropped letter and without a change to the game's state. */
static void door_names(Engine *e) {
    float pos[40][3];
    int level[40], n = 0, k, j, distinct = 1, named = 1, seen = 0, shown = 0, dropped = 0, kept = 0;
    const char *levels[G64_PACK_LEVELS];
    void *view = malloc(engine_state_size(e));
    char text[240];
    for (k = 0; k < G64_PACK_LEVELS; k++)
        levels[k] = g64_level_name(k);
    if (in_game(0))
        n = G64NonStopDoorPlaces(pos, level, 40);
    for (k = 0; k < n; k++) {
        named &= level[k] >= ATLANTIS1 && level[k] < SPACEBOSS3 + 2 && g64_level_name(level[k])[0] != 0;
        for (j = 0; j < k; j++)
            distinct &= level[j] != level[k];
    }
    if (view && n > 0) {
        unsigned before = port_hash_ram();
        float eye[3] = {pos[0][0], pos[0][1], pos[0][2]};
        engine_save(e, view);
        G64SwapPlayer(0);
        G64FontDropped(1);
        seen = G64NonStopDoorView(levels, G64_PACK_LEVELS);
        /* From 400 units straight in front of door 0, with the door's place a little higher than the eye. */
        eye[0] += 400.0f;
        G64NonStopTestCamera(eye, pos[0]);
        shown = G64NonStopDoorView(levels, G64_PACK_LEVELS);
        dropped = G64FontDropped(1);
        engine_load(e, view);
        kept = port_hash_ram() == before;
    }
    free(view);
    snprintf(text, sizeof text,
             "the super-wayroom has %d doors with names (distinct %d, named %d); the view drew %d from the "
             "player's camera and %d in front of door 0, dropped %d letters, kept the state %d",
             n, distinct, named, seen, shown, dropped, kept);
    check(n == 30 && distinct && named && shown >= 1 && shown <= 4 && dropped == 0 && kept, text);
}

/* The portraits' flyovers (docs/non-stop.md, "The portraits' flyovers"), as one machine draws them in its view. */
static int flyJobs, flyLists;
static void fly_count(void *ctx, int job, const void *tasks, int count) {
    (void)ctx;
    (void)job;
    (void)tasks;
    flyJobs++;
    flyLists += count;
}

static void flyovers(Engine *e, void *boot) {
    float pos[G64_NONSTOP_PORTRAITS][3], depth = 0.0f;
    int level[G64_NONSTOP_PORTRAITS], n = 0, k, j, distinct = 1, valid = 1, seen = 0, shown = 0, kept = 0, drawn = 0;
    int again = 0, states = 0, builds = 0;
    unsigned long bytes = 0;
    void *view = malloc(engine_state_size(e));
    char text[300];
    if (in_game(0))
        n = G64NonStopPortraits(pos, level, G64_NONSTOP_PORTRAITS);
    for (k = 0; k < n; k++) {
        valid &= level[k] >= ATLANTIS1 && level[k] < SPACEBOSS3 + 2;
        for (j = 0; j < k; j++)
            distinct &= level[j] != level[k];
    }
    if (view && n == G64_NONSTOP_PORTRAITS) {
        unsigned before = port_hash_ram();
        g64_flyover *f = g64_flyover_new(e, boot);
        float eye[3] = {pos[0][0], pos[0][1], pos[0][2] + 400.0f};
        engine_save(e, view);
        /* The view's copy: the camera in front of portrait 0, and every plaque with a picture of its own. */
        G64SwapPlayer(0);
        G64NonStopTestCamera(eye, pos[0]);
        seen = G64NonStopPortraitSeen(pos[0], &depth) && depth > 300.0f && depth < 500.0f;
        for (k = 0; k < n; k++)
            shown += G64NonStopPortraitShow(k, 0xF0000000u + ((unsigned)k << 16));
        engine_load(e, view);
        /* Every level's flyover, all of them built in one call: more than the states kept. Then the first three again,
           at another time. */
        if (f) {
            drawn = g64_flyover_render(f, level, n, 3.0, n, fly_count, NULL);
            again = g64_flyover_render(f, level, 3, 12.5, n, fly_count, NULL);
            states = g64_flyover_states(f, &bytes, &builds);
        }
        g64_flyover_free(f);
        kept = port_hash_ram() == before;
    }
    free(view);
    snprintf(text, sizeof text,
             "the super-wayroom has %d portraits (levels valid %d, distinct %d); portrait 0 is seen from 400 units %d; "
             "%d plaques took a picture; flyovers drawn %d and %d, with lists %d; %d levels kept of %d built; the state "
             "kept %d",
             n, valid, distinct, seen, shown, drawn, again, flyJobs > 0 && flyLists >= flyJobs, states, builds, kept);
    check(n == G64_NONSTOP_PORTRAITS && valid && distinct && seen && shown == n && drawn == n && again == 3 &&
              flyLists >= flyJobs && states == G64_FLYOVER_STATES && builds >= n && bytes > 0 && kept,
          text);
}

static void run_of_atlantis(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    /* Every visit of the super-wayroom takes Atlantis 1's door at its frame 120: the checks there come before it. */
    const G64TestExit exits[] = {{CAVE, 120, 0, G64_NONSTOP_EXIT(1, 0)},
                                 {ATLANTIS1, 100, 0, LEVEL_EXIT},
                                 {ATLANTIS2, 30, 1, LEVEL_EXIT},
                                 {ATLANTIS3, 30, 0, LEVEL_EXIT},
                                 {ATLANTISBOSS, 30, 0, WORLD_EXIT}};
    char text[300];
    int tex = -1, obj = -1, s[5] = {0}, blocks = 0;
    float x, y, z;
    sessionPlayers = 3;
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
    door_names(e);
    flyovers(e, boot);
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
        /* Player 0 took the exits of Atlantis 1, 3 and the boss, player 1 Atlantis 2's: 3 and 1, a byte each. */
        double w0 = wins_on(0), w1 = wins_on(1);
        int inGame = in_game(0);
        snprintf(text, sizeof text,
                 "the level wins: %.0f on machine 0, %.0f on machine 1 (3 for player 0, 1 for player 1); levels won "
                 "%.0f, world %.0f",
                 w0, w1, inGame ? G64LuaGlobal("testWon") : -1, inGame ? G64LuaGlobal("testWorld") : -1);
        check(w0 == 0x0103 && w1 == w0 && inGame && G64LuaGlobal("testWon") == 15 && G64LuaGlobal("testWorld") == 1,
              text);
        snprintf(text, sizeof text, "the board shows the wins after the boss: [%s] [%s] [%s] [%s]", board_line(2),
                 board_line(3), board_line(4), board_line(5));
        check(!strcmp(board_line(2), "LEVEL WINS") && !strcmp(board_line(3), "1  {0}  3") &&
                  !strcmp(board_line(4), "2  {1}  1") && !strcmp(board_line(5), ""),
              text);
    }
    {
        /* Level select doesn't mark the time: the host's own player uses it to go to the super-wayroom, where both
           players are already, and they stay. Then full health, which marks it. */
        const char *before = in_game(0) ? G64HideBoardLine(0) : NULL, *after;
        g64_cheat_msg m = {1, G64_CHEAT_SEND, 0, CAVE, 0, 0, 0};
        snprintf(text, sizeof text, "no cheat yet, no mark: %s", before ? before : "(none)");
        check(before && strlen(before) == 8 && G64LuaGlobal("testCheats") == 0, text);
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes Level select");
        run(40);
        after = in_game(0) ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text, "Level select leaves the time unmarked: %s", after ? after : "(none)");
        check(after && strlen(after) == 8 && G64LuaGlobal("testCheats") == 0 && g64_iclient_level(player[0]) == CAVE,
              text);
        m.number = 2;
        m.op = G64_CHEAT_HEALTH;
        m.a = 0;
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes the health cheat");
        run(40);
        {
            int inGame = in_game(0);
            const char *marked = inGame ? G64HideBoardLine(0) : NULL;
            snprintf(text, sizeof text, "the health cheat marks the time: %.0f cheats, %s", G64LuaGlobal("testCheats"),
                     marked ? marked : "(none)");
            check(inGame && G64LuaGlobal("testCheats") == 1 && marked && strstr(marked, "   CHEATS") == marked + 8,
                  text);
        }
    }
    {
        /* The super-wayroom's frame 120 takes Atlantis 1's door again. Player 0 takes its exit again: a level won
           once doesn't count again. Then player 2 joins the others and has the counts. */
        uint32_t none[16][2];
        int f1 = run_to(ATLANTIS1, 400), f2 = run_to(ATLANTIS2, 400), f3;
        run(20);
        snprintf(text, sizeof text,
                 "Atlantis 1 played again (in %d and %d frames): the wins stay %.0f, and the board's wins are gone: [%s]",
                 f1, f2, wins_on(0), board_line(2));
        check(f1 >= 0 && f2 >= 0 && wins_on(0) == 0x0103 && wins_on(1) == 0x0103 && !strcmp(board_line(2), ""),
              text);
        memset(none, 0, sizeof none);
        ids[2] = 2;
        player[2] = g64_iclient_new_with(e, boot, 3, 3u, none, 2, ATLANTIS2, WINDOW, DEADLINE, player_send, &ids[2]);
        for (f3 = 0; f3 < 600 && wins_on(2) != 0x0103; f3++)
            run(1);
        run(40);
        snprintf(text, sizeof text, "a player who joins late joins the others in level %d and has the wins: %.0f after %d frames",
                 g64_iclient_level(player[0]), wins_on(2), f3);
        check(g64_iclient_level(player[2]) == g64_iclient_level(player[0]) && wins_on(2) == 0x0103, text);
    }
    clean("Non-stop through Atlantis");
    sessionPlayers = 2;
    stop(e, boot, rom, romSize);
}

/* No lives: the script kills player 0 once in the super-wayroom, before the run's start, and player 1 up to eight
   times in Atlantis 1, more than the game's lives. Atlantis 1's end leads to Atlantis 2. */
static const char deathsExtra[] = "\ntestKills, testEarlyKill = 0, 0\n"
                                  "local testFrame = on_frame\n"
                                  "function on_frame()\n"
                                  "  testFrame()\n"
                                  "  local f = game.frame()\n"
                                  "  if game.level() == 8 and f == 60 and game.kill(0) then testEarlyKill = 1 end\n"
                                  "  if game.level() == 10 and f >= 150 and f <= 990 and (f - 150) % 120 == 0 and game.kill(1) "
                                  "then testKills = testKills + 1 end\n"
                                  "end\n";

/* Machine m's count of player p's deaths, and the number its counter shows for p, drawn as the window program draws
   the view: on a copy of the state, loaded back after. */
static int deaths_on(Engine *e, int m, int p, int *hud) {
    void *view = malloc(engine_state_size(e));
    int n = -1;
    *hud = -1;
    if (view && in_game(m)) {
        n = G64NonStopDeaths(p);
        engine_save(e, view);
        G64SwapPlayer(p);
        *hud = G64HudLives();
        engine_load(e, view);
    }
    free(view);
    return n;
}

static void deaths(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 120, 0, G64_NONSTOP_EXIT(1, 0)}, {ATLANTIS1, 1050, 0, LEVEL_EXIT}};
    char text[300];
    uint32_t none[16][2];
    int kills, early, m, hud, d0, d1, f;
    sessionPlayers = 3;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, deathsExtra, exits, 2))
        return;
    run(100);
    early = in_game(0) ? (int)G64LuaGlobal("testEarlyKill") : -1;
    run_to(ATLANTIS1, 300);
    run(1030);
    kills = in_game(0) ? (int)G64LuaGlobal("testKills") : -1;
    run_to(ATLANTIS2, 300);
    run(40);
    for (m = 0; m < 2; m++) {
        d1 = deaths_on(e, m, 1, &hud);
        d0 = deaths_on(e, m, 0, &f);
        snprintf(text, sizeof text,
                 "no lives: player 1 died %d times in Atlantis 1, more than the game's lives; machine %d in level %d "
                 "counts %d (its counter shows %d), and %d for player 0, whose death before the run's start (%d) "
                 "doesn't count (counter %d)",
                 kills, m, g64_iclient_level(player[m]), d1, hud, d0, early, f);
        check(kills >= 4 && early == 1 && g64_iclient_level(player[m]) == ATLANTIS2 && d1 == kills && hud == kills &&
                  d0 == 0 && f == 0,
              text);
    }
    if (in_game(0)) {
        /* A view of a player who isn't in the level yet, with another player in the globals. */
        void *view = malloc(engine_state_size(e));
        hud = -1;
        if (view) {
            engine_save(e, view);
            G64SwapPlayer(1);
            G64SwapPlayer(2);
            hud = G64HudLives();
            engine_load(e, view);
        }
        free(view);
        snprintf(text, sizeof text, "the counter of a player who isn't in the level yet shows their own number: %d",
                 hud);
        check(hud == 0, text);
    }
    {
        int inGame = in_game(0);
        const char *line = inGame ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text, "the deaths don't mark the run: %u cheats, %s",
                 inGame ? G64LuaSessionValue(15) : 99u, line ? line : "(none)");
        check(inGame && G64LuaSessionValue(15) == 0 && line && strlen(line) == 8, text);
    }
    memset(none, 0, sizeof none);
    ids[2] = 2;
    player[2] = g64_iclient_new_with(e, boot, 3, 3u, none, 2, ATLANTIS2, WINDOW, DEADLINE, player_send, &ids[2]);
    for (f = 0; f < 600 && !(in_game(2) && G64NonStopDeaths(1) == kills && g64_iclient_level(player[2]) == ATLANTIS2);
         f++)
        run(1);
    run(20);
    d1 = deaths_on(e, 2, 1, &hud);
    snprintf(text, sizeof text, "a player who joins late has the deaths: %d for player 1 after %d frames", d1, f);
    check(d1 == kills, text);
    clean("Non-stop's deaths");
    sessionPlayers = 2;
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

/* The ball's forms on both machines: each player's ball on each machine's game, as one number (player 0's * 10 +
   player 1's). -1 when a machine has no game. */
static int balls_on(int m) {
    if (!in_game(m))
        return -1;
    return G64PlayerBallType(0) * 10 + G64PlayerBallType(1);
}

/* The pack's options for the ball (option 0 POWER BALL, 1 RUBBER BALL, 2 BOWLING BALL, 3 BALL BEARING, 4 CRYSTAL
   BALL), set by the host during the game. */
static void ball_options(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(1, 0)}};
    char text[300];
    int can = -1, next = -2;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 1))
        return;
    /* The bowling ball alone. */
    g64_ihost_set_option(host, 1, 0);
    g64_ihost_set_option(host, 3, 0);
    g64_ihost_set_option(host, 4, 0);
    arrive(ATLANTIS1, "the door to Atlantis 1, with the bowling ball alone");
    run(60);
    if (in_game(0))
        can = G64ModsBallCanChange();
    snprintf(text, sizeof text,
             "with the bowling ball alone both balls are bowling balls (%d on machine 0, %d on machine 1), and R "
             "doesn't change it (%d)",
             balls_on(0), balls_on(1), can);
    check(balls_on(0) == 11 && balls_on(1) == 11 && can == 0, text);
    /* Rubber and crystal: the bowling ball isn't allowed any more, and the first form allowed is the rubber ball. */
    g64_ihost_set_option(host, 1, 1);
    g64_ihost_set_option(host, 2, 0);
    g64_ihost_set_option(host, 4, 1);
    run(40);
    if (in_game(0)) {
        can = G64ModsBallCanChange();
        next = G64ModsNextBall(-1);
    }
    snprintf(text, sizeof text,
             "with the rubber and the crystal ball both balls go back to rubber (%d, %d), and R gives the crystal "
             "ball (pick-up %d)",
             balls_on(0), balls_on(1), next);
    check(balls_on(0) == 0 && balls_on(1) == 0 && can == 1 && next == 12, text);
    /* The Power Ball for the run: every ball takes it, R's change has it after the crystal ball, and the run isn't
       marked. */
    g64_ihost_set_option(host, 0, 1);
    run(40);
    if (in_game(0))
        next = G64ModsNextBall(-1);
    {
        const char *b = in_game(0) ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text,
                 "POWER BALL gives both players the Power Ball (%d, %d), R then gives the rubber ball (%d), and the "
                 "time isn't marked: %s",
                 balls_on(0), balls_on(1), next, b ? b : "(none)");
        check(balls_on(0) == 22 && balls_on(1) == 22 && next == -1 && b && strlen(b) == 8, text);
    }
    /* Every option back as it was: the game's own rule, and the Power Ball goes. */
    g64_ihost_set_option(host, 0, 0);
    g64_ihost_set_option(host, 2, 1);
    g64_ihost_set_option(host, 3, 1);
    run(40);
    if (in_game(0)) {
        can = G64ModsBallCanChange();
        next = G64ModsNextBall(7);
    }
    snprintf(text, sizeof text, "with every option as it was the game's own rule is back: R can change (%d), the "
             "game's choice stays (%d)", can, next);
    check(can == 1 && next == 7, text);
    clean("Non-stop's options for the ball");
    stop(e, boot, rom, romSize);
}

/* Player p's ball on machine m's game, or -1. */
static int ball_of(int m, int p) {
    return in_game(m) ? G64PlayerBallType(p) : -1;
}

/* The crystal ball alone, set before the first level: three players, a level change, and a player who joins late.
   The crystal ball has a model of its own, and the other players' balls are made as copies of the first player's
   once the opening ends. */
static void crystal_only(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(1, 0)}, {ATLANTIS1, 100, 0, LEVEL_EXIT}};
    uint32_t none[16][2];
    char text[300];
    int a, b, c = -1, f;
    sessionPlayers = 3;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 2))
        return;
    g64_ihost_set_option(host, 1, 0);
    g64_ihost_set_option(host, 2, 0);
    g64_ihost_set_option(host, 3, 0);
    arrive(ATLANTIS1, "the door to Atlantis 1, with the crystal ball alone");
    run(60);
    a = balls_on(0), b = balls_on(1);
    snprintf(text, sizeof text, "with the crystal ball alone both balls are crystal balls in Atlantis 1 (%d, %d)", a,
             b);
    check(a == 66 && b == 66, text);
    f = run_to(ATLANTIS2, 400);
    run(60);
    a = balls_on(0), b = balls_on(1);
    snprintf(text, sizeof text, "and in Atlantis 2 after %d frames (%d, %d)", f, a, b);
    check(f >= 0 && a == 66 && b == 66, text);
    memset(none, 0, sizeof none);
    ids[2] = 2;
    player[2] = g64_iclient_new_with(e, boot, 3, 3u, none, 2, ATLANTIS2, WINDOW, DEADLINE, player_send, &ids[2]);
    for (f = 0; f < 600 && ball_of(0, 2) != 6; f++)
        run(1);
    run(60);
    a = ball_of(0, 2), b = ball_of(1, 2), c = ball_of(2, 2);
    snprintf(text, sizeof text,
             "a player who joins late has a crystal ball after %d frames: %d on machine 0, %d on 1, %d on its own; "
             "the others' stay %d",
             f, a, b, c, ball_of(2, 0) * 10 + ball_of(2, 1));
    check(a == 6 && b == 6 && c == 6 && ball_of(2, 0) * 10 + ball_of(2, 1) == 66, text);
    clean("the crystal ball alone");
    sessionPlayers = 2;
    stop(e, boot, rom, romSize);
}

/* The Power Ball and the crystal ball alone through Space's boss: its three levels, among them the turret's, where the
   ball isn't played and the forms are left alone. */
static void power_boss(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(6, 3)},
                                 {SPACEBOSS1, 450, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS_TWEEN, 30, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS3, 60, 0, WORLD_EXIT}};
    char text[300];
    int a = -1, b = -1, f, w;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 4))
        return;
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, 0);
    g64_ihost_set_option(host, 2, 0);
    g64_ihost_set_option(host, 3, 0);
    arrive(SPACEBOSS1, "the Space boss's door, with the Power Ball and the crystal ball alone");
    /* The boss's opening holds the players for about 350 frames: the forms wait for it (G64PlayersReady). */
    for (f = 0; f < 420 && !(in_game(0) && G64PlayersReady()); f++)
        run(1);
    run(20);
    a = balls_on(0), b = balls_on(1);
    w = run_to(SPACEBOSS3, 600);
    run(30);
    snprintf(text, sizeof text,
             "with the Power Ball both balls are Power Balls once the boss's opening ends after %d frames (%d, %d), "
             "and the boss's levels lead on to the turret in %d frames",
             f, a, b, w);
    check(f < 420 && a == 22 && b == 22 && w >= 0, text);
    arrive(CAVE, "after the boss with the Power Ball, the super-wayroom");
    clean("the Power Ball through Space's boss");
    stop(e, boot, rom, romSize);
}

/* The medals' ranks, without a game. */
static void medals(void) {
    uint32_t w[4] = {0};
    int pl[16], n[16], m[16], k;
    char text[200];
    /* One player alone: no ceremony, with wins or without. */
    w[0] = 5;
    k = G64NonStopMedalsOf(w, 1u, pl, n, m);
    check(k == 0, "one player alone gets no ceremony");
    /* Players 0, 1, 2 and 5 with 3, 7, 3 and 1 wins; player 6 here with none. */
    w[0] = 3 | 7u << 8 | 3u << 16;
    w[1] = 1u << 8;
    k = G64NonStopMedalsOf(w, 1u << 6, pl, n, m);
    snprintf(text, sizeof text, "the medals: %d players; %d gold (%d), %d and %d silver (%d, %d)", k, pl[0], n[0],
             pl[1], pl[2], m[1], m[2]);
    check(k == 3 && pl[0] == 1 && m[0] == 1 && n[0] == 7 && pl[1] == 0 && pl[2] == 2 && m[1] == 2 && m[2] == 2,
          text);
    /* Two players, one without a win: one medal. */
    memset(w, 0, sizeof w);
    w[0] = 4u << 8;
    k = G64NonStopMedalsOf(w, 3u, pl, n, m);
    check(k == 1 && pl[0] == 1 && m[0] == 1, "two players, one with every win: one gold medal");
}

/* The flash over a move: it rises for a few frames, stays below full white, and falls to nothing. */
static void flash(void) {
    int a = 0, f, peak = 0, first = -1, in = 0, out = 0;
    char text[200];
    for (f = 0; f < 6; f++) {
        a = g64_nonstop_flash_step(a, 1);
        if (first < 0)
            first = a;
        if (a > peak)
            peak = a;
        if (a < G64_NONSTOP_FLASH_PEAK)
            in++;
    }
    while (a > 0 && out < 100) {
        a = g64_nonstop_flash_step(a, 0);
        out++;
    }
    snprintf(text, sizeof text, "the flash fades in over %d frames (first %d) to %d of 255, and out over %d", in + 1,
             first, peak, out);
    check(first < peak && in >= 2 && peak < 255 && peak >= 150 && out >= 6, text);
    /* Players 0 and 1 in the level; player 0 has gone through an exit. Player 1's flash starts only when every
       player moves with the first one. Player 0's starts either way, and so does a player with no glove here. */
    check(g64_nonstop_flash_gone(0, 1, 3u, 1u) && !g64_nonstop_flash_gone(1, 1, 3u, 1u) &&
              g64_nonstop_flash_gone(1, 0, 3u, 1u) && g64_nonstop_flash_gone(0, 0, 3u, 1u) &&
              g64_nonstop_flash_gone(1, 2, 3u, 0u) && !g64_nonstop_flash_gone(1, 1, 3u, 0u),
          "the flash: any player's exit starts it, and with EACH PLAYER FINISHES only the player's own");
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
                                    "local testAsked, testWinsAsked = false, false\n"
                                    "function on_frame()\n"
                                    "  if game.session(0) == 0 and not testAsked then\n"
                                    "    testAsked = game.add_session(0, game.clock() - game.frame() + 1)\n"
                                    "  end\n"
                                    "  if game.session(2) == 0 and not testWinsAsked then\n"
                                    "    testWinsAsked = game.add_session(2, 0x0201)\n"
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
    int pl[16], n[16], m[16], shown = 0, medalists = 0, gold = -1, silver = -1, ceremonyAt = -1;
    /* The ceremony drawn as the window program draws it (netplay.c): on a copy of the state, loaded back after. */
    static uint64_t tasks[16 * 4];
    static const char *const names[16] = {"HOSTY", "JOINER", "LATE"};
    void *view = malloc(engine_state_size(e));
    int views = 0, drawn = 0, kept = 0, dropped = 0;
    const G64TestExit after[] = {{ATLANTISBOSS, 60, 0, WORLD_EXIT}, {CARNIVAL1 + 3, 60, 0, WORLD_EXIT}};
    memset(&p, 0, sizeof p);
    p.levels = 0x3FFFFFFFu;
    p.hub_target = 7;
    p.worlds_done = 0x7E;
    memset(in, -1, sizeof in);
    walk = 1;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &p, fountainExtra, after, 2))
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
        if (G64NonStopCeremonyTime() >= 0) {
            if (ceremonyAt < 0)
                ceremonyAt = f;
            shown++;
            medalists = G64NonStopMedals(pl, n, m);
            gold = medalists > 0 && m[0] == 1 ? pl[0] : -1;
            silver = medalists > 1 && m[1] == 2 ? pl[1] : -1;
            if (view && shown % 4 == 1) {
                unsigned before = port_hash_ram();
                engine_save(e, view);
                G64FontDropped(1);
                G64SwapPlayer(0);
                G64NonStopView(names);
                drawn += port_game_draw_view(tasks, 16) > 0;
                dropped += G64FontDropped(1);
                engine_load(e, view);
                kept += port_hash_ram() == before;
                views++;
            }
        }
    }
    free(view);
    for (k = 1; k <= 7; k++)
        ok &= in[k] >= 0;
    for (k = 2; k <= 7; k++)
        gaps &= ok && in[k] - in[k - 1] == 10;
    snprintf(text, sizeof text,
             "at the fountain the 7 crystals fly in one after another: in at frames %d %d %d %d %d %d %d; the timer "
             "stops at frame %d",
             in[1], in[2], in[3], in[4], in[5], in[6], in[7], stopped);
    check(ok && gaps && stopped >= 0 && stopped < in[7] && G64LuaGlobal("testStop") > 0, text);
    snprintf(text, sizeof text,
             "the medal ceremony begins %d frames after the stop and shows for %d frames: %d medals, gold for player "
             "%d (2 wins), silver for player %d (1)",
             ceremonyAt - stopped, shown, medalists, gold, silver);
    check(stopped >= 0 && ceremonyAt - stopped >= 5 && shown > 50 && medalists == 2 && gold == 1 && silver == 0,
          text);
    snprintf(text, sizeof text,
             "the ceremony drawn in %d views: %d gave display lists, %d left the memory's hash as it was, %d strings "
             "dropped",
             views, drawn, kept, dropped);
    check(views > 10 && drawn == views && kept == views && dropped == 0, text);
    outro = run_to(OUTRO, 3000);
    snprintf(text, sizeof text, "the game's ending leads to the outro in %d frames", outro);
    check(outro >= 0, text);
    /* The final time stays on the board through the ending and the credits. */
    run(200);
    {
        const char *board = in_game(0) ? G64HideBoardLine(0) : NULL;
        snprintf(text, sizeof text, "the final time shows during the outro: %s", board ? board : "(none)");
        check(board && strlen(board) == 8 && board[2] == ':' && board[5] == '.', text);
        snprintf(text, sizeof text, "the board at the run's end lists the deaths: [%s] [%s] [%s] [%s]", board_line(2),
                 board_line(3), board_line(4), board_line(5));
        check(!strcmp(board_line(2), "DEATHS") && !strcmp(board_line(3), "{0}  0") &&
                  !strcmp(board_line(4), "{1}  0") && !strcmp(board_line(5), ""),
              text);
    }
    walk = 0;
    /* The credits end in the super-wayroom, whose ending would play again: the script sends the players to Atlantis 1.
       Level select stands in for the credits' end. */
    {
        g64_cheat_msg m = {1, G64_CHEAT_SEND, 0, CAVE, 0, 0, 0};
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes Level select in the outro");
    }
    outro = run_to(ATLANTIS1, 1000);
    run(60);
    snprintf(text, sizeof text, "back in the super-wayroom after the run, the players go on in Atlantis 1 (in %d frames) with the final time: %s",
             outro, board_line(1));
    check(outro >= 0 && strlen(board_line(1)) == 8 && !strcmp(board_line(2), ""), text);
    /* A boss beaten after the run leads by the super-wayroom to the next world, also one that was beaten before. */
    for (k = 0; k < 3; k++) {
        static const int boss[3] = {ATLANTISBOSS, CARNIVAL1 + 3, ATLANTISBOSS};
        g64_cheat_msg m = {1, G64_CHEAT_SEND, 0, 0, 0, 0, 0};
        m.a = boss[k];
        check(g64_ihost_cheat(host, 0, &m) == 0, "the host takes Level select after the run");
        run(20);
        outro = run_to(boss[k] + 2, 1000);
        snprintf(text, sizeof text, "after the run, level %d's boss leads to level %d (in %d frames)", boss[k],
                 g64_iclient_level(player[0]), outro);
        check(outro >= 0, text);
        run(40);
    }
    clean("Non-stop's fountain");
    stop(e, boot, rom, romSize);
}

/* ---- The open ways: the cave's tunnel and the doorways onto the walk let a glove pass both ways */

/* Sets the route from "x,z;x,z;...". */
static void set_route(const char *text) {
    int used;
    routeLen = 0;
    while (routeLen < 32 && sscanf(text, "%f,%f%n", &route[routeLen][0], &route[routeLen][1], &used) == 2) {
        routeLen++;
        text += used;
        if (*text != ';')
            break;
        text++;
    }
    routeAt = 0;
}

/* Runs until player 0 reaches the route's end, at most frames frames. reached[k] is the frame of point k, or -1.
   crystals is the highest hubLevel seen on machine 0. */
static void follow(int frames, int *reached, int *crystals) {
    int f, k, s[5];
    for (k = 0; k < 32; k++)
        reached[k] = -1;
    *crystals = 0;
    for (f = 0; f < frames && routeAt < routeLen; f++) {
        k = routeAt;
        run(1);
        if (k >= 0 && k < routeAt)
            reached[k] = f;
        if (in_game(0)) {
            G64NonStopTestState(s);
            if (s[3] > *crystals)
                *crystals = s[3];
        }
    }
}

static int all_reached(const int *reached) {
    int k;
    for (k = 0; k < routeLen; k++)
        if (reached[k] < 0)
            return 0;
    return 1;
}

/* Space's world not done, 6 crystals due: the players arrive in Atlantis's part. Player 0 walks out of its doorway,
   along the walk, through the cave's tunnel to the fountain, out again, and into Space's part. No crystal flies. */
static void open_ways(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress p;
    char text[300];
    int reached[32], crystals, opened = -1, holds = -1;
    float x = 0, y = 0, z = 0;
    memset(&p, 0, sizeof p);
    p.levels = 0x3FFFFFFFu;
    p.hub_target = 6;
    p.worlds_done = 0x3E;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &p, "", NULL, 0))
        return;
    /* The walk's points are 700 apart: the camera turns late, and a glove steered at a far point drifts. */
    set_route("-8400,1000;-7700,1000;-7000,1000;-6300,1000;-5600,1000;-4900,1000;-4200,1000;-3500,1000;-2800,1000;"
              "-2100,1000;-1400,1000;-700,1000;0,1030;0,600;0,250;0,1030;-700,1030;-1400,1000;-1400,600");
    follow(3000, reached, &crystals);
    routeAt = -1;
    if (in_game(0)) {
        opened = G64NonStopWalkOpened();
        holds = G64PlayerHoldsBall(0);
        G64PlayerPosition(0, &x, &y, &z);
    }
    snprintf(text, sizeof text, "the doorways and the cave's tunnel open both ways: %d faces opened", opened);
    check(opened == 28, text);
    snprintf(text, sizeof text,
             "a glove walks from Atlantis's part along the walk to the fountain, out again and into Space's part: "
             "out of the doorway at frame %d, at the tunnel %d, the fountain %d, Space's part %d; ends at %.0f %.0f",
             reached[0], reached[12], reached[14], reached[18], x, z);
    check(all_reached(reached) && z < 700, text);
    snprintf(text, sizeof text, "with 6 crystals due the fountain takes none (%d), and the glove keeps its ball (%d)",
             crystals, holds);
    check(crystals == 0 && holds == 1, text);
    clean("Non-stop's open ways");
    stop(e, boot, rom, romSize);
}

/* After Space's last boss, 7 crystals due: the players arrive at the bridge's gate. Player 0 walks the other way,
   into Space's part, then back along the walk and through the cave's tunnel to the fountain. The crystals fly, the
   timer stops and the ending leads to the outro. */
static void late_fountain(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress p;
    char text[300];
    int reached[32], crystals, outro;
    memset(&p, 0, sizeof p);
    p.levels = 0x3FFFFFFFu;
    p.hub_target = 7;
    p.worlds_done = 0x7E;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &p, fountainExtra, NULL, 0))
        return;
    set_route("-1400,1030;-1400,600;-1400,1030;0,1030;0,600;0,250");
    follow(3000, reached, &crystals);
    routeAt = -1;
    run(200);
    if (in_game(0)) {
        int s[5];
        G64NonStopTestState(s);
        crystals = s[3];
    }
    snprintf(text, sizeof text,
             "a glove at the bridge walks into Space's part, back along the walk and to the fountain: points at frames "
             "%d %d %d %d %d %d; %d crystals in; the timer stops (%d)",
             reached[0], reached[1], reached[2], reached[3], reached[4], reached[5], crystals,
             G64LuaGlobal("testStop") > 0);
    check(all_reached(reached) && crystals == 7 && G64LuaGlobal("testStop") > 0, text);
    outro = run_to(OUTRO, 3000);
    snprintf(text, sizeof text, "after a walk to the fountain the game's ending leads to the outro in %d frames", outro);
    check(outro >= 0, text);
    clean("Non-stop's fountain after a walk");
    stop(e, boot, rom, romSize);
}

/* ---- The option EACH PLAYER FINISHES */

/* Runs until machine p is in level and not moving, at most frames frames. Returns the frames it took, or -1. */
static int run_one_to(int p, int level, int frames) {
    int f;
    for (f = 0; f < frames; f++) {
        if (player[p] && g64_iclient_level(player[p]) == level && !g64_iclient_moving(player[p]))
            return f;
        run(1);
    }
    return -1;
}

/* The session's value key on machine p's game, or 0xFFFFFFFF without a game. */
static unsigned value_on(int p, int key) {
    return in_game(p) ? G64LuaSessionValue(key) : 0xFFFFFFFFu;
}

/* The board's line k (1 to 8) on machine p, or "". */
static const char *board_on(int p, int k) {
    const char *t = in_game(p) ? G64HideBoardLine(k - 1) : NULL;
    return t ? t : "";
}

/* Two players who play apart: each exit moves only its own player, and the flash is only for them. Player 1 runs on
   to Carnival's part of the super-wayroom while player 0 stays in Atlantis 2. A third player joins late, and player 1
   leaves and comes back. */
static void alone_apart(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 120, 0, G64_NONSTOP_EXIT(1, 0)}, {CAVE, 160, 1, G64_NONSTOP_EXIT(1, 0)},
                                 {ATLANTIS1, 200, 0, LEVEL_EXIT},        {ATLANTIS1, 350, 1, LEVEL_EXIT},
                                 {ATLANTIS2, 400, 1, LEVEL_EXIT},        {ATLANTIS3, 60, 1, LEVEL_EXIT},
                                 {ATLANTISBOSS, 60, 1, WORLD_EXIT}};
    char text[300];
    int f, seen = 0, flashes = 0, a1, a2;
    float x = 0, y = 0, z = 0;
    sessionPlayers = 3;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 7))
        return;
    g64_ihost_set_option(host, G64_NONSTOP_ALONE_OPTION, 1);
    a1 = run_one_to(0, ATLANTIS1, 400);
    a2 = run_one_to(1, ATLANTIS1, 400);
    snprintf(text, sizeof text, "each player takes Atlantis 1's door alone: player 0 in %d frames, player 1 %d later",
             a1, a2);
    check(a1 >= 0 && a2 > 0, text);
    /* Player 0 goes through Atlantis 1's exit while player 1 plays it. On machine 1 no frame starts player 1's flash
       (g64_nonstop_flash_gone, as netplay.c asks it). */
    for (f = 0; f < 400 && g64_iclient_level(player[0]) == ATLANTIS1; f++) {
        run(1);
        if (g64_iclient_level(player[1]) == ATLANTIS1 && !g64_iclient_moving(player[1]) && in_game(1)) {
            unsigned inLevel = 0, through = 0;
            int p;
            for (p = 0; p < 16; p++) {
                inLevel |= (unsigned)(G64PlayerInLevel(p) != 0) << p;
                through |= (unsigned)(G64PlayerThroughExit(p) != 0) << p;
            }
            seen++;
            flashes += g64_nonstop_flash_gone(1, 1, inLevel, through);
        }
    }
    run_one_to(0, ATLANTIS2, 200);
    run(20);
    snprintf(text, sizeof text,
             "player 0 moves on to Atlantis 2 alone (level %d), player 1 plays Atlantis 1 on (level %d); player 1's "
             "flash starts on %d of %d frames",
             g64_iclient_level(player[0]), g64_iclient_level(player[1]), flashes, seen);
    check(g64_iclient_level(player[0]) == ATLANTIS2 && g64_iclient_level(player[1]) == ATLANTIS1 && seen > 20 &&
              flashes == 0,
          text);
    /* Player 1 goes on alone: Atlantis 2, where player 0 is, then Atlantis 3, the boss and Carnival's part of the
       super-wayroom. Player 0 stays in Atlantis 2. */
    a1 = run_one_to(1, ATLANTIS2, 400);
    a2 = run_one_to(1, CAVE, 1500);
    run(30);
    if (in_game(1))
        G64PlayerPosition(1, &x, &y, &z);
    snprintf(text, sizeof text,
             "player 1 runs on alone through the boss to Carnival's part (at %.0f %.0f %.0f, in %d and %d frames); player "
             "0 stays in level %d",
             x, y, z, a1, a2, g64_iclient_level(player[0]));
    check(a1 >= 0 && a2 >= 0 && x > G64_NONSTOP_COPY_X(2) - 600 && x < G64_NONSTOP_COPY_X(2) + 600 &&
              g64_iclient_level(player[0]) == ATLANTIS2,
          text);
    /* The level wins: Atlantis 1 to player 0, the rest of Atlantis to player 1. The board after the world's end shows
       to player 0 too, who still plays Atlantis 2. */
    snprintf(text, sizeof text,
             "the level wins are still the first player's through each exit: %#x on machine 0, %#x on machine 1 "
             "(0x301); the board in Atlantis 2: [%s] [%s] [%s] [%s]",
             value_on(0, 2), value_on(1, 2), board_on(0, 2), board_on(0, 3), board_on(0, 4), board_on(0, 5));
    check(value_on(0, 2) == 0x301 && value_on(1, 2) == 0x301 && !strcmp(board_on(0, 2), "LEVEL WINS") &&
              !strcmp(board_on(0, 3), "1  {1}  3") && !strcmp(board_on(0, 4), "2  {0}  1") &&
              !strcmp(board_on(0, 5), ""),
          text);
    snprintf(text, sizeof text, "one clock for both: the timer started at %u and %u; player 0's board shows %s",
             value_on(0, 0), value_on(1, 0), board_on(0, 1));
    check(value_on(0, 0) > 1 && value_on(0, 0) == value_on(1, 0) && strlen(board_on(0, 1)) == 8, text);
    {
        /* A player who joins late starts the run in Atlantis's part of the super-wayroom. */
        uint32_t none[16][2];
        memset(none, 0, sizeof none);
        ids[2] = 2;
        player[2] = g64_iclient_new_with(e, boot, 3, 3u, none, 2, ATLANTIS2, WINDOW, DEADLINE, player_send, &ids[2]);
        f = run_one_to(2, CAVE, 600);
        run(30);
        x = y = z = 0;
        if (in_game(2))
            G64PlayerPosition(2, &x, &y, &z);
        snprintf(text, sizeof text,
                 "a player who joins late starts in Atlantis's part (level %d, at %.0f %.0f %.0f, in %d frames), with "
                 "the session's clock: %u; the others stay in levels %d and %d",
                 g64_iclient_level(player[2]), x, y, z, f, value_on(2, 0), g64_iclient_level(player[0]),
                 g64_iclient_level(player[1]));
        check(f >= 0 && x > G64_NONSTOP_COPY_X(1) - 600 && x < G64_NONSTOP_COPY_X(1) + 600 &&
                  value_on(2, 0) == value_on(0, 0) && g64_iclient_level(player[0]) == ATLANTIS2 &&
                  g64_iclient_level(player[1]) == CAVE,
              text);
    }
    {
        /* Player 1 leaves, and comes back: they start in Carnival's part, at the first level they haven't
           finished. */
        uint32_t none[16][2];
        g64_ihost_drop(host, 1);
        g64_iclient_free(player[1]);
        player[1] = NULL;
        run(60);
        memset(none, 0, sizeof none);
        /* Its program has no game yet: the members of the start leave it out. */
        player[1] = g64_iclient_new_with(e, boot, 3, 1u, none, 1, ATLANTIS2, WINDOW, DEADLINE, player_send, &ids[1]);
        f = run_one_to(1, CAVE, 600);
        run(30);
        x = y = z = 0;
        if (in_game(1))
            G64PlayerPosition(1, &x, &y, &z);
        snprintf(text, sizeof text,
                 "player 1 leaves and comes back to Carnival's part (at %.0f %.0f %.0f, in %d frames), with the wins "
                 "%#x",
                 x, y, z, f, value_on(1, 2));
        check(f >= 0 && x > G64_NONSTOP_COPY_X(2) - 600 && x < G64_NONSTOP_COPY_X(2) + 600 &&
                  value_on(1, 2) == 0x301,
              text);
    }
    run(60);
    clean("Non-stop with EACH PLAYER FINISHES, players apart");
    sessionPlayers = 2;
    stop(e, boot, rom, romSize);
}

/* The medal ceremony's openings on each machine: count them after each frame, from {-1, -1} and {0, 0}. */
static void count_ceremonies(int last[2], int opened[2]) {
    int m, t;
    for (m = 0; m < 2; m++) {
        if (!in_game(m))
            continue;
        t = G64NonStopCeremonyTime();
        opened[m] += t >= 0 && (last[m] < 0 || t < last[m] - 60);
        last[m] = t;
    }
}

/* The fountain with EACH PLAYER FINISHES: both players arrive on the bridge. Player 0 has finished every level and
   walks to the fountain: their crystals fly, they finish, and they leave for the outro alone. Player 1, still short
   of Atlantis's boss, stays and isn't held. Then player 1 has every level, walks there and finishes too. */
static void alone_fountain(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress pr;
    char text[300];
    int f, stopAt = -1, held = 0, out0, out1, last[2] = {-1, -1}, opened[2] = {0, 0};
    unsigned fin0, fin1, started;
    memset(&pr, 0, sizeof pr);
    pr.levels = 0x3FFFFFFFu;
    pr.hub_target = 7;
    pr.worlds_done = 0x7E;
    walk = 1;
    walk1 = 0;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &pr, fountainExtra, NULL, 0))
        return;
    g64_ihost_set_option(host, G64_NONSTOP_ALONE_OPTION, 1);
    g64_ihost_nonstop_levels(host, 0, G64_NONSTOP_NEEDED);
    g64_ihost_nonstop_levels(host, 1, G64_NONSTOP_NEEDED & ~(1u << (ATLANTISBOSS - 10)));
    for (f = 0; f < 400 && value_on(1, G64_NONSTOP_FINISH_KEY) == 0; f++) {
        run(1);
        if (stopAt < 0 && in_game(1) && G64NonStopStopFrame() >= 0)
            stopAt = f;
        if (stopAt >= 0 && in_game(1))
            held |= G64NonStopHold();
    }
    run(30);
    fin0 = value_on(1, G64_NONSTOP_FINISH_KEY);
    started = value_on(1, 0);
    snprintf(text, sizeof text,
             "player 0 finishes at the fountain: the stop at frame %d, the finish %u on machine 1 and %u on machine 0, "
             "nobody held (%d); player 1 hasn't finished (%u) and may not (%#x)",
             stopAt, fin0, value_on(0, G64_NONSTOP_FINISH_KEY), held, value_on(1, G64_NONSTOP_FINISH_KEY + 1),
             value_on(1, G64_NONSTOP_MAY_FINISH_KEY));
    check(stopAt >= 0 && fin0 > started && started > 0 && value_on(0, G64_NONSTOP_FINISH_KEY) == fin0 && !held &&
              value_on(1, G64_NONSTOP_FINISH_KEY + 1) == 0 && value_on(1, G64_NONSTOP_MAY_FINISH_KEY) == 1,
          text);
    snprintf(text, sizeof text, "the board waits for the end of the ceremony: [%s] [%s]", board_on(1, 1), board_on(1, 2));
    check(strlen(board_on(1, 1)) == 8 && !strcmp(board_on(1, 2), ""), text);
    out0 = run_one_to(0, OUTRO, 400);
    run(100);
    snprintf(text, sizeof text,
             "player 0 leaves for the outro alone (in %d frames); player 1 stays in level %d; the outro's board: [%s] "
             "[%s] [%s]",
             out0, g64_iclient_level(player[1]), board_on(0, 1), board_on(0, 2), board_on(0, 3));
    check(out0 >= 0 && g64_iclient_level(player[1]) == CAVE && !strcmp(board_on(0, 2), "FINISHED") &&
              !strncmp(board_on(0, 3), "1  {0}  ", 8) && !strncmp(board_on(0, 1), board_on(0, 3) + 8, 8),
          text);
    /* Player 1 now has every level, and walks to the fountain. */
    g64_ihost_nonstop_levels(host, 1, G64_NONSTOP_NEEDED);
    walk1 = g64_iclient_frame(player[1]) + 20;
    for (f = 0; f < 1500 && value_on(1, G64_NONSTOP_FINISH_KEY + 1) == 0; f++)
        run(1);
    for (f = 0; f < 120; f++) {
        run(1);
        count_ceremonies(last, opened);
    }
    fin1 = value_on(1, G64_NONSTOP_FINISH_KEY + 1);
    snprintf(text, sizeof text,
             "player 1 finishes later with crystals of their own: %u after player 0's %u; player 0's finish stays; the "
             "ceremony opens for player 1 (%d) and not in the outro (%d)",
             fin1, fin0, opened[1], opened[0]);
    check(fin1 > fin0 + 212 && value_on(1, G64_NONSTOP_FINISH_KEY) == fin0 && opened[1] == 1 && opened[0] == 0, text);
    out1 = run_one_to(1, OUTRO, 400);
    last[0] = last[1] = -1;
    opened[0] = opened[1] = 0;
    for (f = 0; f < 120; f++) {
        run(1);
        count_ceremonies(last, opened);
    }
    snprintf(text, sizeof text,
             "player 1 joins player 0 in the outro (in %d frames), and the ceremony doesn't open again (%d %d); the "
             "board: [%s] [%s] [%s] [%s]",
             out1, opened[0], opened[1], board_on(1, 1), board_on(1, 2), board_on(1, 3), board_on(1, 4));
    check(out1 >= 0 && opened[0] == 0 && opened[1] == 0 && !strcmp(board_on(1, 2), "FINISHED") && !strncmp(board_on(1, 3), "1  {0}  ", 8) &&
              !strncmp(board_on(1, 4), "2  {1}  ", 8) && !strncmp(board_on(1, 1), board_on(1, 4) + 8, 8),
          text);
    walk = 0;
    walk1 = 0;
    clean("Non-stop with EACH PLAYER FINISHES, the fountain");
    stop(e, boot, rom, romSize);
}

/* 1 when player p's glove is as near the fountain as the game takes, on their own machine. */
static int at_fountain(int p) {
    float x, y, z, fx, fy, fz;
    return in_game(p) && G64PlayerPosition(p, &x, &y, &z) && G64PlatformPosition(10, &fx, &fy, &fz) &&
           (x - fx) * (x - fx) + (z - fz) * (z - fz) < 600.0f * 600.0f;
}

/* Two players who may both finish come to the fountain together: player 0 walks from frame 60, player 1 from frame
   from1. Each one's finish comes 60 frames after their own arrival, so the order is the order of the arrivals. The
   ceremony opens once on each machine. */
static void alone_together(Engine *e, void *boot, uint32_t from1) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    g64_progress pr;
    char text[300], row[2][16];
    int f, p, first, last[2] = {-1, -1}, opened[2] = {0, 0}, out0, out1;
    unsigned came[2] = {0, 0}, fin[2];
    memset(&pr, 0, sizeof pr);
    pr.levels = 0x3FFFFFFFu;
    pr.hub_target = 7;
    pr.worlds_done = 0x7E;
    walk = 1;
    walk1 = from1;
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, &pr, fountainExtra, NULL, 0))
        return;
    g64_ihost_set_option(host, G64_NONSTOP_ALONE_OPTION, 1);
    g64_ihost_nonstop_levels(host, 0, G64_NONSTOP_NEEDED);
    g64_ihost_nonstop_levels(host, 1, G64_NONSTOP_NEEDED);
    for (f = 0; f < 700; f++) {
        run(1);
        for (p = 0; p < 2; p++)
            if (!came[p] && at_fountain(p))
                came[p] = G64NonStopClock();
        count_ceremonies(last, opened);
    }
    for (p = 0; p < 2; p++)
        fin[p] = value_on(0, G64_NONSTOP_FINISH_KEY + p) - 1;
    out0 = run_one_to(0, OUTRO, 1);
    out1 = run_one_to(1, OUTRO, 1);
    snprintf(text, sizeof text,
             "two players come to the fountain at %u and %u: they finish at %u and %u, 60 frames after their arrivals, "
             "and are in the outro (%d %d); the ceremony opens %d and %d times",
             came[0], came[1], fin[0], fin[1], out0, out1, opened[0], opened[1]);
    check(came[0] && came[1] && fin[0] == came[0] + 60 && fin[1] == came[1] + 60 &&
              value_on(1, G64_NONSTOP_FINISH_KEY) == fin[0] + 1 && value_on(1, G64_NONSTOP_FINISH_KEY + 1) == fin[1] + 1 &&
              out0 == 0 && out1 == 0 && opened[0] == 1 && opened[1] == 1,
          text);
    first = fin[1] < fin[0];
    snprintf(row[0], sizeof row[0], "1  {%d}  ", first);
    snprintf(row[1], sizeof row[1], "2  {%d}  ", !first);
    snprintf(text, sizeof text, "the board has them in the order of their arrivals: [%s] [%s] [%s]", board_on(1, 2),
             board_on(1, 3), board_on(1, 4));
    check(!strcmp(board_on(1, 2), "FINISHED") && !strncmp(board_on(1, 3), row[0], 8) &&
              !strncmp(board_on(1, 4), row[1], 8),
          text);
    walk = 0;
    walk1 = 0;
    clean("Non-stop with EACH PLAYER FINISHES, players who arrive together");
    stop(e, boot, rom, romSize);
}

/* The Next World pack with EACH PLAYER FINISHES: both players have every level but Space's boss. Player 1 goes to
   Atlantis 1; player 0 plays Space's three boss levels through the game's own exits, and lands on the bridge. Only
   player 0 may finish then: the host counted their exits. */
static void alone_space(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 40, 1, G64_NONSTOP_EXIT(1, 0)}, {CAVE, 60, 0, G64_NONSTOP_EXIT(6, 3)},
                                 {SPACEBOSS1, 30, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS_TWEEN, 30, 0, SUB_LEVEL_EXIT},
                                 {SPACEBOSS3, 30, 0, WORLD_EXIT}};
    const uint32_t boss = (1u << (SPACEBOSS1 - 10)) | (1u << (SPACEBOSS_TWEEN - 10)) | (1u << (SPACEBOSS3 - 10));
    char text[300];
    int f, before;
    float x = 0, y = 0, z = 0;
    if (!start(e, boot, G64_PACK_NONSTOP_STRAIGHT, NULL, "", exits, 5))
        return;
    g64_ihost_set_option(host, G64_NONSTOP_ALONE_OPTION, 1);
    g64_ihost_nonstop_levels(host, 0, G64_NONSTOP_NEEDED & ~boss);
    g64_ihost_nonstop_levels(host, 1, G64_NONSTOP_NEEDED & ~boss);
    run_one_to(0, SPACEBOSS1, 400);
    before = (int)value_on(0, G64_NONSTOP_MAY_FINISH_KEY);
    f = run_one_to(0, SPACEBOSS3, 600);
    f = f < 0 ? -1 : run_one_to(0, CAVE, 600);
    run(30);
    if (in_game(0))
        G64PlayerPosition(0, &x, &y, &z);
    snprintf(text, sizeof text,
             "with Next World, player 0 alone through Space's boss levels to the bridge (at %.0f %.0f %.0f, in %d "
             "frames), player 1 in level %d; who may finish: %d before, %u after (player 0 alone)",
             x, y, z, f, g64_iclient_level(player[1]), before, value_on(0, G64_NONSTOP_MAY_FINISH_KEY));
    check(f >= 0 && x > -200 && x < 200 && z > 800 && g64_iclient_level(player[1]) == ATLANTIS1 && before == 0 &&
              value_on(0, G64_NONSTOP_MAY_FINISH_KEY) == 1 && value_on(1, G64_NONSTOP_MAY_FINISH_KEY) == 1,
          text);
    clean("Non-stop (Next World) with EACH PLAYER FINISHES, Space's boss");
    stop(e, boot, rom, romSize);
}

/* CATCH-UP (option 6): player 0 takes the exits of Atlantis 1 and 2, and player 1 trails by 2 wins. Each strength
   gives player 1 its boosts on both machines, and the leader none: per win behind, 2 percent of speed, 1 of jump and
   2 of ball power for each step of strength. The time shows CATCH-UP once the option is on, and keeps it when the
   option goes off again. */
static void catch_up_boosts(int m, int out[2][3]) {
    int p, k;
    for (p = 0; p < 2; p++)
        for (k = 0; k < 3; k++)
            out[p][k] = in_game(m) ? G64Boost(p, k) : -1;
}

static void catch_up(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 60, 0, G64_NONSTOP_EXIT(1, 0)},
                                 {ATLANTIS1, 100, 0, LEVEL_EXIT},
                                 {ATLANTIS2, 30, 0, LEVEL_EXIT}};
    /* The strengths in the order the test sets them, and player 1's boosts at each, 2 wins behind. */
    static const int strength[4] = {0, 3, 1, 0}, want[4][3] = {{0, 0, 0}, {12, 6, 12}, {4, 2, 4}, {0, 0, 0}};
    char text[300];
    int k, m, b[2][3];
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, timerExtra, exits, 3))
        return;
    run(80);
    arrive(ATLANTIS1, "with CATCH-UP, the door to Atlantis 1");
    arrive(ATLANTIS2, "Atlantis 1's end leads to Atlantis 2");
    arrive(ATLANTIS3, "Atlantis 2's end leads to Atlantis 3");
    run(30);
    snprintf(text, sizeof text, "the level wins before CATCH-UP: %.0f (2 for player 0, 0 for player 1)", wins_on(0));
    check(wins_on(0) == 2 && wins_on(1) == 2, text);
    for (k = 0; k < 4; k++) {
        const char *line;
        int ok = 1, marked;
        if (k > 0) {
            g64_ihost_set_option(host, 6, strength[k]);
            run(40);
        }
        for (m = 0; m < 2; m++) {
            catch_up_boosts(m, b);
            snprintf(text, sizeof text,
                     "CATCH-UP %d on machine %d: player 1's boosts %d %d %d (want %d %d %d), player 0's %d %d %d", strength[k],
                     m, b[1][0], b[1][1], b[1][2], want[k][0], want[k][1], want[k][2], b[0][0], b[0][1], b[0][2]);
            check(b[1][0] == want[k][0] && b[1][1] == want[k][1] && b[1][2] == want[k][2] && b[0][0] == 0 &&
                      b[0][1] == 0 && b[0][2] == 0,
                  text);
        }
        line = in_game(0) ? G64HideBoardLine(0) : NULL;
        marked = line && strstr(line, "   CATCH-UP") == line + 8;
        ok = k == 0 ? line && strlen(line) == 8 && G64LuaSessionValue(14) == 0 : marked && G64LuaSessionValue(14) != 0;
        snprintf(text, sizeof text, "CATCH-UP %d: the time %s: %s", strength[k],
                 k == 0 ? "isn't marked" : k == 3 ? "stays marked with the option off" : "is marked", line ? line : "(none)");
        check(ok && G64LuaSessionValue(15) == 0, text);
    }
    check(G64FontDraws('-', 1) && G64FontDraws('-', 0), "the game's fonts draw the hyphen of CATCH-UP");
    clean("Non-stop's CATCH-UP");
    stop(e, boot, rom, romSize);
}

/* The boosts in the game: player 1's glove and ball in Atlantis 1, with the same inputs, without a boost and with
   one of 30 percent of each kind (game.boost). The faster glove walks and rolls the ball faster, jumps higher, and
   throws, slaps and bounces the ball harder. Offline, two players in one engine, as tests/rom/anyball.c. */
typedef struct {
    unsigned levels, allGaribs;
    unsigned char hubTarget, hubLevel, worldComplete, raisedBit;
} TestSave;

static Engine *boostEngine;

static void boost_frame(unsigned short b, signed char y) {
    EngineInput in;
    G64SetPresent(0x3);
    memset(g64Buttons, 0, sizeof g64Buttons);
    memset(g64StickX, 0, sizeof g64StickX);
    memset(g64StickY, 0, sizeof g64StickY);
    g64Buttons[0] = g64Buttons[1] = b;
    g64StickY[0] = g64StickY[1] = y;
    memset(&in, 0, sizeof in);
    in.buttons = b;
    in.y = y;
    engine_step(boostEngine, &in);
}

static float len2(float x, float z) {
    return sqrtf(x * x + z * z);
}

/* One trial from the ready state, with player 1's boosts at pct percent. Gives the measures of player 1: [0] the
   glove's top speed walking, [1] the ball's top speed rolled, [2] the jump's height, [3] the thrown ball's top speed,
   [4] its top upward speed, [5] the slapped ball's top speed, [6] the bounce's top height. In hundredths. */
static void boost_trial(void *ready, int pct, int out[7]) {
    float x, y, z, px, py, pz, top, h0;
    int f;
    memset(out, 0, sizeof(int) * 7);
    /* Walking: let go of the ball, then forward. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    for (f = 0; f < 30; f++)
        boost_frame(f < 10 ? BTN_Z : 0, 0);
    G64PlayerPosition(1, &px, &py, &pz);
    for (top = 0, f = 0; f < 40; f++) {
        boost_frame(0, 80);
        G64PlayerPosition(1, &x, &y, &z);
        if (len2(x - px, z - pz) > top)
            top = len2(x - px, z - pz);
        px = x, py = y, pz = z;
    }
    out[0] = (int)(top * 100.0f + 0.5f);
    /* The jump, from the same place with the ball let go: A held. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    for (f = 0; f < 30; f++)
        boost_frame(f < 10 ? BTN_Z : 0, 0);
    G64PlayerPosition(1, &x, &h0, &z);
    for (top = 0, f = 0; f < 30; f++) {
        boost_frame(f < 12 ? BTN_A : 0, 0);
        G64PlayerPosition(1, &x, &y, &z);
        if (y - h0 > top)
            top = y - h0;
    }
    out[2] = (int)(top * 100.0f + 0.5f);
    /* Rolling: with the ball held, forward. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    G64BallPosition(1, &px, &py, &pz);
    for (top = 0, f = 0; f < 50; f++) {
        boost_frame(0, 80);
        G64BallPosition(1, &x, &y, &z);
        if (len2(x - px, z - pz) > top)
            top = len2(x - px, z - pz);
        px = x, py = y, pz = z;
    }
    out[1] = (int)(top * 100.0f + 0.5f);
    /* The throw: B held, then let go. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    G64BallPosition(1, &px, &py, &pz);
    for (top = 0, h0 = 0, f = 0; f < 30; f++) {
        boost_frame(f < 10 ? BTN_B : 0, 0);
        G64BallPosition(1, &x, &y, &z);
        if (f >= 10 && len2(x - px, z - pz) > top)
            top = len2(x - px, z - pz);
        if (f >= 10 && y - py > h0)
            h0 = y - py;
        px = x, py = y, pz = z;
    }
    out[3] = (int)(top * 100.0f + 0.5f);
    out[4] = (int)(h0 * 100.0f + 0.5f);
    /* The slap: A held, then let go. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    G64BallPosition(1, &px, &py, &pz);
    for (top = 0, f = 0; f < 30; f++) {
        boost_frame(f < 10 ? BTN_A : 0, 0);
        G64BallPosition(1, &x, &y, &z);
        if (f >= 10 && len2(x - px, z - pz) > top)
            top = len2(x - px, z - pz);
        px = x, py = y, pz = z;
    }
    out[5] = (int)(top * 100.0f + 0.5f);
    /* The bounce: B tapped while the ball is held, a few times. */
    engine_load(boostEngine, ready);
    G64SetBoost(1, pct, pct, pct);
    G64BallPosition(1, &x, &h0, &z);
    for (top = 0, f = 0; f < 60; f++) {
        boost_frame(f % 15 < 2 ? BTN_B : 0, 0);
        G64BallPosition(1, &x, &y, &z);
        if (y - h0 > top)
            top = y - h0;
    }
    out[6] = (int)(top * 100.0f + 0.5f);
}

static void boost_effects(Engine *e, void *boot) {
    static const char *const names[7] = {"walking speed", "rolling speed", "jump height", "throw speed",
                                         "throw's lift", "slap speed", "bounce height"};
    TestSave save;
    void *ready = malloc(engine_state_size(e));
    int plain[7], boosted[7], again[7], k, f, holds;
    char text[200];
    if (!ready)
        return;
    boostEngine = e;
    engine_load(e, boot);
    g64Online = 1;
    G64StartPlayers(0x3);
    memset(&save, 0, sizeof save);
    save.levels = 1;
    G64SetStartRecord(0, &save);
    port_game_start_level(ATLANTIS1);
    for (f = 0; f < 400; f++)
        boost_frame(f < 300 && f % 30 == 0 ? BTN_A : 0, 0);
    engine_save(e, ready);
    /* Each ball onto its glove, which takes it. */
    for (k = 0; k < 2; k++) {
        float x, y, z;
        G64PlayerPosition(k, &x, &y, &z);
        G64PlaceBall(k, x, y + 20.0f, z + 15.0f);
    }
    for (f = 0; f < 40; f++)
        boost_frame(0, 0);
    holds = G64PlayerHoldsBall(0) && G64PlayerHoldsBall(1);
    engine_save(e, ready);
    check(holds, "the boosts' trials: both gloves hold their balls");
    boost_trial(ready, 0, plain);
    boost_trial(ready, 30, boosted);
    boost_trial(ready, 0, again);
    for (k = 0; k < 7; k++) {
        snprintf(text, sizeof text, "a boost of 30 percent: the %s is %d, without it %d", names[k], boosted[k],
                 plain[k]);
        check(boosted[k] > plain[k] && plain[k] > 0 && again[k] == plain[k], text);
    }
    free(ready);
    engine_load(e, boot);
}

/* The screen's flakes on machine m (texts of one character): how many, and the sum of their places. */
static int flakes_on(int m, long *sum) {
    G64HudItem items[G64_HUD_MAX];
    int n, i, flakes = 0;
    *sum = 0;
    if (!in_game(m))
        return -1;
    n = G64LuaHud(m, items, G64_HUD_MAX);
    for (i = 0; i < n; i++)
        if (items[i].kind == 1 && strlen(items[i].text) == 1) {
            flakes++;
            *sum += items[i].x * 1000L + items[i].y;
        }
    return flakes;
}

static const char christmasExtra[] =
    "\nlocal testFog, testTint, testSlip, testFrame2 = game.set_fog, game.tint_garib, game.slippery, on_frame\n"
    "local testSeen = {}\n"
    "testHaze, testTints, testIce = -1, 0, -1\n"
    "game.set_fog = function(a, b, c) testHaze = c return testFog(a, b, c) end\n"
    "game.tint_garib = function(k, c)\n"
    "  if testTint(k, c) and c ~= 0xFFFFFF and not testSeen[k] then testSeen[k], testTints = true, testTints + 1 end\n"
    "end\n"
    "game.slippery = function(on) testIce = on and 1 or 0 return testSlip(on) end\n"
    "function on_frame()\n"
    "  testFrame2()\n"
    "  testStart, testClock, testWins, testGaribs = game.session(0), game.clock(), game.session(2), game.garib_count()\n"
    "end\n";

/* Non-stop (Christmas): Non-stop's run, with the snow, the haze, the colored garibs and the option ICE. */
static void christmas(Engine *e, void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const G64TestExit exits[] = {{CAVE, 120, 0, G64_NONSTOP_EXIT(1, 0)}, {ATLANTIS1, 260, 1, LEVEL_EXIT}};
    char text[300];
    long sum0 = 0, sum1 = 0, later = 0;
    int n0, n1, n2;
    double haze, tints, garibs, ice;
    sessionPlayers = 2;
    scriptPath = "packs-extra/non-stop-christmas/script.lua";
    if (!start(e, boot, G64_PACK_NONSTOP_WAYROOM, NULL, christmasExtra, exits, 2)) {
        scriptPath = "packs-extra/non-stop/script.lua";
        return;
    }
    run(100);
    haze = in_game(0) ? G64LuaGlobal("testHaze") : -1;
    snprintf(text, sizeof text, "Christmas: the super-wayroom plays with the haze (color %06X)", (unsigned)haze);
    check(in_game(0) && G64Level() == CAVE && !G64LevelUnplayable() && G64LuaActive() && haze == 0xDDE8F5, text);
    arrive(ATLANTIS1, "Christmas: the door to Atlantis 1");
    run(60);
    /* Both machines at the same frame of the game: the host's hash checks cover the items too. */
    n0 = flakes_on(0, &sum0);
    n1 = flakes_on(1, &sum1);
    run(20);
    n2 = flakes_on(0, &later);
    snprintf(text, sizeof text, "Christmas: %d flakes of snow on machine 0 and %d on machine 1; they fall (%ld, then %ld)",
             n0, n1, sum0, later);
    check(n0 == 36 && n1 == 36 && n2 == 36 && sum0 != later, text);
    haze = in_game(0) ? G64LuaGlobal("testHaze") : -1;
    tints = in_game(0) ? G64LuaGlobal("testTints") : -1;
    garibs = in_game(0) ? G64LuaGlobal("testGaribs") : -1;
    ice = in_game(0) ? G64LuaGlobal("testIce") : -1;
    snprintf(text, sizeof text,
             "Christmas: Atlantis 1 has the haze (%06X), %.0f of its %.0f garibs colored, and no ice (%.0f)",
             (unsigned)haze, tints, garibs, ice);
    check(haze == 0xDDE8F5 && garibs > 10 && tints == garibs && ice == 0, text);
    snprintf(text, sizeof text, "Christmas: the timer runs: [%s]", board_line(1));
    check(in_game(0) && G64LuaGlobal("testStart") > 1 && strlen(board_line(1)) == 8, text);
    g64_ihost_set_option(host, 7, 1);
    run(60);
    ice = in_game(1) ? G64LuaGlobal("testIce") : -1;
    g64_ihost_set_option(host, 7, 0);
    run(60);
    snprintf(text, sizeof text, "Christmas: the option ICE makes the ground slippery (%.0f) and gives it back (%.0f)", ice,
             in_game(1) ? G64LuaGlobal("testIce") : -1);
    check(ice == 1 && in_game(1) && G64LuaGlobal("testIce") == 0, text);
    arrive(ATLANTIS2, "Christmas: Atlantis 1's end leads to Atlantis 2");
    run(40);
    n0 = flakes_on(0, &sum0);
    snprintf(text, sizeof text, "Christmas: Atlantis 2 has the snow (%d flakes), and player 1 has the win (%.0f)", n0,
             in_game(0) ? G64LuaGlobal("testWins") : -1);
    check(n0 == 36 && in_game(0) && G64LuaGlobal("testWins") == 0x0100, text);
    clean("Christmas");
    stop(e, boot, rom, romSize);
    scriptPath = "packs-extra/non-stop/script.lua";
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
    medals();
    flash();
    if (why == NULL) {
        run_of_atlantis(e, boot);
        deaths(e, boot);
        bonus(e, boot);
        straight(e, boot);
        last_world(e, boot, G64_PACK_NONSTOP_WAYROOM, "after Space's last boss, the super-wayroom at the bridge");
        last_world(e, boot, G64_PACK_NONSTOP_STRAIGHT, "with Next World, after Space's last boss, the bridge too");
        bridge(e, boot);
        fountain(e, boot);
        open_ways(e, boot);
        late_fountain(e, boot);
        ball_options(e, boot);
        crystal_only(e, boot);
        power_boss(e, boot);
        alone_apart(e, boot);
        alone_fountain(e, boot);
        alone_together(e, boot, 54);
        alone_together(e, boot, 59);
        alone_together(e, boot, 85);
        alone_space(e, boot);
        catch_up(e, boot);
        boost_effects(e, boot);
        christmas(e, boot);
    }
    printf("%s Non-stop plays the game in one run, the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(hall);
    free(boot);
    engine_free(e);
    return failed;
}
