/* The game-mode pack Basketball (packs-extra/basketball) with the real game, with the ROM.
 *
 * A host and two or three players run in one process over a simulated network that delays and loses messages, as in
 * hunter.c. The session starts in level 38 without its boss (the canvas), as a pack with bosses=off does. The test
 * adds a few lines to the end of the pack's script: they record the match's events in global variables that the test
 * reads. Every machine runs the same lines.
 *   1. Two players who stand still, on different teams, with bots: a whole game of 3 minutes. The level's first
 *      tip-off waits for the level's start. Both teams score, the ball changes hands at least 6 times, shots and
 *      passes happen, a loose ball never lies longer than 120 frames, and the game ends with a winner. After the end
 *      the ball lies still on the floor.
 *   2. Player 0 plays: a held and released B shoots, Z passes. A third player joins during the game and takes a bot's
 *      place on the team with fewer players. Player 1 leaves, and a bot takes their place where their glove was.
 *      Player 0's shoves knock the ball loose, and another than its holder takes it.
 *   3. The mode off: the script in a level other than 38, and another pack's script in level 38. The mode's part of
 *      the hash stays 0.
 *   4. A script stops the match in level 38 and starts it again. While it is off, the bots are gone and every player's
 *      ball is back in the level. The match starts again with its bots.
 *   In runs 1, 2 and 4 no machine is told of a desync, every hash check of the host matches, frames were run again, and
 *   the mode's part of the hash is set on every machine.
 *
 * Usage: hoops ROM. Without a ROM file it prints that it was skipped and exits with 0. make hoops runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/bossfree.h"
#include "../../src/client/instances.h"

int G64Level(void);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64HideBoardLine(int line);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
unsigned int G64HoopsHash(void);
int G64HoopsHasBall(int player);
int G64HoopsTeam(int player);
int G64HoopsScore(int team);
int G64HoopsPhase(void);
int G64HoopsTestBall(int *holder, float *x, float *y, float *z);
int G64HoopsTestCount(int which);
int G64HoopsTestEntity(int i, int *team, float *x, float *z);

enum { ATLANTIS1 = 10, CANVAS = 38 };
/* G64HoopsTestCount's counts (g64hoops.h). */
enum { SHOTS, PASSES, MAKES, STEALS, BLOCKS, CHANGES, DUNKS, POWERS, PLAYER_SHOTS, PLAYER_PASSES, FUMBLES, COUNTS };
/* The ball's states, and the module's entities: players 0 to 15, then each team's 4 bots. */
enum { HELD, FLIGHT, LOOSE, DEAD };
#define BOT0 16
#define BOTS_TEAM 4
#define STALL 120

#define PLAYERS 3
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define SEED 0x5EED1234u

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
static int failed;
/* The level every game starts in, and whether the boss arenas are without their bosses (a pack with bosses=off). */
static int startLevel = CANVAS, bossesOff = 1;
/* With playing set, player 0 plays (run 2). Otherwise every player stands. */
static int playing;
/* What machine 0's game showed, frame by frame: the longest time a loose ball lay, in frames. */
static int looseNow, looseMax;

static int in_game(int p);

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

/* Player 0 when it plays: with the ball it passes at once on every other possession. On the others it runs to a spot
   115 in front of the rim it attacks (outside the dunk's reach), then holds B for 8 frames and lets go: a shot from
   the meter. Without the ball it runs to the ball and taps B while another holds it: a steal, or a call for the pass.
   A held shot is one that the players' count of shots shows within 4 frames after B is let go. */
static int hadBall, possessions, bHeld, shotsAtHold, releasedAt = -1, heldShots;

static rb_input play(uint32_t f) {
    rb_input in;
    float x = 0, y = 0, z = 0, bx = 0, by = 0, bz = 0, tx, tz, dx, dz, d, rimX;
    int holder = -1, have, team;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (!in_game(0) || !G64PlayerPosition(0, &x, &y, &z) || (team = G64HoopsTeam(0)) < 0)
        return in;
    G64HoopsTestBall(&holder, &bx, &by, &bz);
    have = G64HoopsHasBall(0);
    if (have && !hadBall) {
        possessions++;
        bHeld = 0;
    }
    hadBall = have;
    if (releasedAt >= 0 && (int)f - releasedAt <= 4 && G64HoopsTestCount(PLAYER_SHOTS) > shotsAtHold) {
        heldShots++;
        releasedAt = -1;
    } else if (releasedAt >= 0 && (int)f - releasedAt > 4) {
        releasedAt = -1;
    }
    if (getenv("HOOPS_DEBUG") && f % 25 == 0)
        printf("  f%u p0 %.0f %.0f %.0f team %d ball %d holder %d at %.0f %.0f %.0f phase %d\n", f, x, y, z, team,
               G64HoopsTestBall(&holder, &bx, &by, &bz), holder, bx, by, bz, G64HoopsPhase());
    rimX = team == 0 ? 282.0f : -282.0f;
    if (have) {
        tx = rimX - (team == 0 ? 115.0f : -115.0f);
        tz = 1300.0f;
    } else {
        tx = bx;
        tz = bz;
    }
    dx = tx - x;
    dz = tz - z;
    d = dx * dx + dz * dz;
    if (d > 16.0f && !(have && bHeld)) {
        float l = sqrtf(d);
        in.x = (signed char)(dx / l * 70.0f);
        in.y = (signed char)(-dz / l * 70.0f);
    }
    if (have) {
        if (possessions % 2 == 1) {
            if (f % 10 == 5)
                in.buttons |= 0x2000; /* Z: a pass */
        } else {
            float rx = rimX - x, rz = 1300.0f - z;
            if (bHeld || (d < 400.0f && rx * rx + rz * rz > 100.0f * 100.0f)) {
                if (bHeld == 0)
                    shotsAtHold = G64HoopsTestCount(PLAYER_SHOTS);
                if (bHeld < 8)
                    in.buttons |= 0x4000; /* B held: the meter */
                else if (bHeld == 8)
                    releasedAt = (int)f;
                bHeld++;
            }
        }
    } else if (holder >= 0 && f % 12 == 0) {
        in.buttons |= 0x4000; /* B: a steal from an opponent, or a call for a teammate's pass */
    } else if (holder >= 0 && f % 12 == 6) {
        int ht;
        float hx, hz;
        /* Z beside an opponent who holds the ball: a shove. */
        if (G64HoopsTestEntity(holder, &ht, &hx, &hz) && ht != team && (hx - x) * (hx - x) + (hz - z) * (hz - z) < 24.0f * 24.0f)
            in.buttons |= 0x2000;
    }
    return in;
}

/* A player who stands. Player 1's stick moves a little inside the game's dead zone: the glove stays still, but the
   other machines' guesses about it are sometimes wrong, and the games go back and run frames again. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    if (playing && p == 0)
        return play(f);
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? 3 : -3);
    return in;
}

/* After each frame: how long the ball has been loose in machine 0's game. */
static void watch(void) {
    int holder;
    float x, y, z;
    if (!in_game(0))
        return;
    if (G64HoopsTestBall(&holder, &x, &y, &z) == LOOSE && G64HoopsPhase() >= 1) {
        if (++looseNow > looseMax)
            looseMax = looseNow;
    } else {
        looseNow = 0;
    }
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
        watch();
    }
}

/* The pack's script with the test's lines after it, as the game reads a pack's script: after the ROM's bytes. */
static uint8_t *withScript;

static int start(Engine *e, const void *boot, int players, unsigned members, const char *file, const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    long n;
    size_t extraSize = strlen(extra);
    int p, ok = 1;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    {
        /* With bosses=off the boss arenas go after the script, as the client puts them (netplay.c). */
        g64_boss_free arenas;
        size_t end = romSize + (size_t)n + extraSize, at = (end + 7) & ~(size_t)7;
        memset(&arenas, 0, sizeof arenas);
        if (bossesOff && g64_boss_free_make(rom, romSize, -1, &arenas) != NULL) {
            fclose(f);
            check(0, "the boss arenas are made");
            return 0;
        }
        withScript = calloc(1, arenas.count ? at + arenas.dataSize : end);
        if (!withScript || fread(withScript + romSize, 1, (size_t)n, f) != (size_t)n) {
            fclose(f);
            g64_boss_free_release(&arenas);
            check(0, "the pack's script is read");
            return 0;
        }
        fclose(f);
        memcpy(withScript, rom, romSize);
        memcpy(withScript + romSize + n, extra, extraSize);
        g64_instances_boss_free(-1, 0, 0);
        for (p = 0; p < arenas.count; p++)
            g64_instances_boss_free(arenas.level[p], (unsigned)(at + arenas.at[p]), (unsigned)arenas.size[p]);
        if (arenas.count) {
            memcpy(withScript + at, arenas.data, arenas.dataSize);
            end = at + arenas.dataSize;
        }
        g64_boss_free_release(&arenas);
        engine_set_rom(e, withScript, end);
    }
    g64_instances_pack_script((unsigned)romSize, (unsigned)((size_t)n + extraSize));
    /* The session's seed, as the client gives it to every game (netplay.c). */
    g64_instances_canvas(0, SEED);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    looseNow = looseMax = 0;
    hadBall = possessions = bHeld = heldShots = 0;
    releasedAt = -1;
    host = g64_ihost_new_with(e, boot, players, members, none, startLevel, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = NULL;
        if (p < players && ((members >> p) & 1)) {
            player[p] = g64_iclient_new_with(e, boot, players, members, none, p, startLevel, WINDOW, DEADLINE,
                                             player_send, &ids[p]);
            ok &= player[p] != NULL;
        }
    }
    return host && ok;
}

/* Player p comes into the running session. */
static void join(Engine *e, const void *boot, int p, unsigned members) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    player[p] = g64_iclient_new_with(e, boot, PLAYERS, members, none, p, startLevel, WINDOW, DEADLINE, player_send,
                                     &ids[p]);
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    g64_instances_boss_free(-1, 0, 0);
    g64_instances_canvas(0, 0);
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
    char text[240];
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
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0 && again > 0,
          text);
}

/* Every machine's game: in the canvas, with the mode's part of the hash set (set 1) or 0 (set 0). */
static void hashed(const char *name, int level, int set) {
    char text[240], hashes[64] = "";
    int p, ok = 1, n = 0;
    for (p = 0; p < PLAYERS; p++) {
        unsigned h;
        if (!player[p])
            continue;
        ok &= in_game(p) && G64LuaActive() && G64Level() == level;
        h = ok ? G64HoopsHash() : 1;
        ok &= set ? h != 0 : h == 0;
        n += snprintf(hashes + n, sizeof hashes - (size_t)n, "%s%08x", n ? " " : "", h);
    }
    snprintf(text, sizeof text, "%s: every game is in level %d and holds the mode's part of the hash %s (%s)", name,
             level, set ? "set" : "at 0", hashes);
    check(ok, text);
}

/* The number of bots of a team in machine 0's game. */
static int bots(int team) {
    int k, n = 0, t;
    float x, z;
    for (k = BOT0 + team * BOTS_TEAM; k < BOT0 + (team + 1) * BOTS_TEAM; k++)
        n += G64HoopsTestEntity(k, &t, &x, &z) == 2;
    return n;
}

/* The test's lines: the events the script sees, the phase and the players' teams. */
static const char testLines[] =
    "\ntestKinds, testEvents, testLastAt, testOver, testPhase = 0, 0, -1, 0, 0\n"
    "testTeam0, testTeam1, testTeam2 = -1, -1, -1\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local k, p, t, v, at = game.hoops_event()\n"
    "  if k ~= 0 and at ~= testLastAt then\n"
    "    testLastAt = at\n"
    "    testEvents = testEvents + 1\n"
    "    testKinds = testKinds | (1 << k)\n"
    "    if k == 9 then testOver = testOver + 1 end\n"
    "  end\n"
    "  testPhase = game.hoops_phase()\n"
    "  testTeam0, testTeam1, testTeam2 = game.hoops_team(0), game.hoops_team(1), game.hoops_team(2)\n"
    "end\n";

static const char script[] = "packs-extra/basketball/script.lua";

/* Run 1: two players who stand, and bots, for a whole game. */
static void idle_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, c[COUNTS], k;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    run(60);
    {
        int holder;
        float x, y, z;
        in_game(0);
        snprintf(text, sizeof text, "the level's first tip-off waits for the level's start: the phase is %d at frame 60",
                 G64HoopsPhase());
        check(G64HoopsPhase() == 1 && G64HoopsTestBall(&holder, &x, &y, &z) == DEAD, text);
    }
    run(40);
    in_game(0);
    snprintf(text, sizeof text,
             "two players stand: player 0 is on team %.0f and player 1 on team %.0f; RED has %d bots and BLUE %d; "
             "the phase is %.0f",
             G64LuaGlobal("testTeam0"), G64LuaGlobal("testTeam1"), bots(0), bots(1), G64LuaGlobal("testPhase"));
    check(G64LuaGlobal("testTeam0") == 0 && G64LuaGlobal("testTeam1") == 1 && bots(0) == 2 && bots(1) == 2 &&
              G64LuaGlobal("testPhase") >= 1,
          text);
    for (frames = 100; frames < 9000 && !(in_game(0) && G64LuaGlobal("testOver") >= 1); frames += 10)
        run(10);
    run(10);
    in_game(0);
    for (k = 0; k < COUNTS; k++)
        c[k] = G64HoopsTestCount(k);
    snprintf(text, sizeof text,
             "a game of 3 minutes ends after %d frames: RED %d, BLUE %d; %d shots, %d passes, %d makes, %d dunks, "
             "%d steals, %d blocks, %d power-ups, %d changes of hands; a loose ball lay at most %d frames; events "
             "%.0f (kinds %04x); board [%s] [%s]",
             frames, G64HoopsScore(0), G64HoopsScore(1), c[SHOTS], c[PASSES], c[MAKES], c[DUNKS], c[STEALS],
             c[BLOCKS], c[POWERS], c[CHANGES], looseMax, G64LuaGlobal("testEvents"),
             (unsigned)G64LuaGlobal("testKinds"), G64HideBoardLine(0), G64HideBoardLine(1));
    check(G64LuaGlobal("testOver") >= 1 && G64HoopsScore(0) > 0 && G64HoopsScore(1) > 0 && c[SHOTS] > 0 &&
              c[PASSES] > 0 && c[MAKES] > 0 && c[CHANGES] >= 6 && looseMax <= STALL &&
              ((unsigned)G64LuaGlobal("testKinds") & (1u << 9)) && strncmp(G64HideBoardLine(0), "RED ", 4) == 0 &&
              strstr(G64HideBoardLine(1), " WINS") != NULL &&
              c[PLAYER_SHOTS] == 0 && c[PLAYER_PASSES] == 0,
          text);
    {
        /* After the end: the ball lies still on the floor. */
        int holder, state, phase;
        float x0, y0, z0, x1, y1, z1;
        in_game(0);
        phase = G64HoopsPhase();
        G64HoopsTestBall(&holder, &x0, &y0, &z0);
        run(20);
        in_game(0);
        state = G64HoopsTestBall(&holder, &x1, &y1, &z1);
        snprintf(text, sizeof text,
                 "after the game's end the ball lies still: phase %d, state %d, at %.1f %.1f %.1f, then %.1f %.1f %.1f",
                 phase, state, x0, y0, z0, x1, y1, z1);
        check(phase == 4 && G64HoopsPhase() == 4 && state == DEAD && y0 == 9.0f && x0 == x1 && y0 == y1 && z0 == z1,
              text);
    }
    hashed("two players who stand", CANVAS, 1);
    clean("Basketball with two players who stand");
    stop(e, rom, romSize);
}

/* Run 2: player 0 shoots and passes; player 2 joins; player 1 leaves. */
static void players_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, team2, redBots, blueBots, k, t, near = 0;
    float lx = 0, lz = 0, x, z, best = 1e9f;
    playing = 1;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    for (frames = 0; frames < 3000 && !(in_game(0) && heldShots >= 1 && G64HoopsTestCount(PLAYER_PASSES) >= 1);
         frames += 10)
        run(10);
    in_game(0);
    snprintf(text, sizeof text,
             "player 0 plays: after %d frames, %d possessions, %d shots from a held and released B, %d passes with Z",
             frames, possessions, heldShots, G64HoopsTestCount(PLAYER_PASSES));
    check(heldShots >= 1 && G64HoopsTestCount(PLAYER_PASSES) >= 1, text);
    /* Player 2 joins: the teams have one player each, so player 2 goes to RED in a bot's place. */
    join(e, boot, 2, 3u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(2) >= 0); frames += 10)
        run(10);
    run(60);
    in_game(0);
    team2 = G64HoopsTeam(2);
    redBots = bots(0);
    blueBots = bots(1);
    snprintf(text, sizeof text,
             "player 2 joins on team %d (script: %.0f) after %d frames and takes a bot's place: RED has %d bots, BLUE "
             "%d",
             team2, G64LuaGlobal("testTeam2"), frames, redBots, blueBots);
    check(team2 == 0 && G64LuaGlobal("testTeam2") == 0 && redBots == 1 && blueBots == 2, text);
    run(300);
    /* Player 1 leaves: a bot comes in their place. */
    in_game(0);
    G64HoopsTestEntity(1, &t, &lx, &lz);
    g64_ihost_drop(host, 1);
    g64_iclient_free(player[1]);
    player[1] = NULL;
    for (frames = 0; frames < 400 && !(in_game(0) && bots(1) == 3); frames++)
        run(1);
    in_game(0);
    for (k = BOT0 + BOTS_TEAM; k < BOT0 + 2 * BOTS_TEAM; k++) {
        int tt;
        if (G64HoopsTestEntity(k, &tt, &x, &z) == 2) {
            float d = (x - lx) * (x - lx) + (z - lz) * (z - lz);
            if (d < best)
                best = d;
        }
    }
    near = best < 80.0f * 80.0f;
    snprintf(text, sizeof text,
             "player 1 leaves: after %d frames BLUE has %d bots and player 1 no team (%d); a bot is %.0f from where "
             "player 1's glove stood",
             frames, bots(1), G64HoopsTeam(1), sqrtf(best));
    check(bots(1) == 3 && G64HoopsTeam(1) == -1 && near, text);
    run(600);
    in_game(0);
    snprintf(text, sizeof text,
             "the game goes on: RED %d, BLUE %d; %d shots, %d passes, %d changes of hands; player 0's own shots %d "
             "(%d held) and passes %d; a loose ball lay at most %d frames",
             G64HoopsScore(0), G64HoopsScore(1), G64HoopsTestCount(SHOTS), G64HoopsTestCount(PASSES),
             G64HoopsTestCount(CHANGES), G64HoopsTestCount(PLAYER_SHOTS), heldShots, G64HoopsTestCount(PLAYER_PASSES),
             looseMax);
    check(G64HoopsScore(0) + G64HoopsScore(1) > 0 && looseMax <= STALL, text);
    snprintf(text, sizeof text, "player 0's shoves: %d balls knocked loose went to another than their holder",
             G64HoopsTestCount(FUMBLES));
    check(G64HoopsTestCount(FUMBLES) >= 1, text);
    hashed("player 0 plays, a player joins and one leaves", CANVAS, 1);
    clean("Basketball with a player who plays, a late joiner and a player who leaves");
    playing = 0;
    stop(e, rom, romSize);
}

/* Run 3: the mode off. */
static void mode_off(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    playing = 0;
    /* The pack's script in Atlantis 1: it turns the mode off. */
    bossesOff = 0;
    startLevel = ATLANTIS1;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    run(300);
    in_game(0);
    check(G64LuaGlobal("testPhase") == 0 && G64HoopsPhase() == 0,
          "the basketball script in Atlantis 1: the match is off");
    hashed("the basketball script in Atlantis 1", ATLANTIS1, 0);
    stop(e, rom, romSize);
    /* Another pack's script in the canvas. */
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, "packs-extra/hunter-1/script.lua", ""))
        return;
    run(300);
    hashed("the script of Hunter 1 in the canvas", CANVAS, 0);
    stop(e, rom, romSize);
}

/* Run 4: the script stops the match in level 38 for a while, then starts it again. */
static const char stopLines[] =
    "\nlocal stopFrame = on_frame\n"
    "function on_frame()\n"
    "  stopFrame()\n"
    "  local f = game.frame()\n"
    "  if f >= 400 and f < 700 then game.hoops(false) end\n"
    "end\n";

static void stop_start(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int p, ballsBack = 1, bots0, phase;
    float x, y, z, bx, by, bz;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, stopLines))
        return;
    run(300);
    in_game(0);
    bots0 = bots(0) + bots(1);
    hashed("the match before a stop", CANVAS, 1);
    run(250);
    in_game(0);
    phase = G64HoopsPhase();
    for (p = 0; p < 2; p++)
        ballsBack &= G64BallPosition(p, &bx, &by, &bz) && G64PlayerPosition(p, &x, &y, &z) && by > -1000.0f &&
                     (bx - x) * (bx - x) + (bz - z) * (bz - z) < 80.0f * 80.0f;
    snprintf(text, sizeof text,
             "the script stops the match: %d bots before, %d after; the phase is %d; both players' balls are back "
             "beside their gloves: %d",
             bots0, bots(0) + bots(1), phase, ballsBack);
    check(bots0 == 4 && bots(0) + bots(1) == 0 && phase == 0 && ballsBack, text);
    run(300);
    in_game(0);
    snprintf(text, sizeof text, "the script starts the match again: the phase is %d, with %d bots",
             G64HoopsPhase(), bots(0) + bots(1));
    check(G64HoopsPhase() >= 1 && bots(0) + bots(1) == 4, text);
    hashed("the match started again", CANVAS, 1);
    clean("Basketball stopped and started again");
    stop(e, rom, romSize);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (hoops ROM)\n");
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
    /* hoops ROM N runs run N alone. */
    if (argc <= 2 || atoi(argv[2]) == 1)
        idle_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 2)
        players_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 3)
        mode_off(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 4)
        stop_start(e, boot);
    printf("%s the basketball pack plays its match and keeps the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
