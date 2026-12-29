/* The pack Glod (packs-extra/glod) with the real game, with the ROM.
 *
 * A host and its players run in one process over a simulated network that delays and loses messages, as in hoops.c.
 * The session starts in the Training course (level 9), the pack's start level.
 *   1. Two players race. Player 0 holds the throttle and weaves, rolls, slides, noses down and tries to boost. Player
 *      1 holds the throttle and turns in long arcs into the walls. The gloves are parked, the countdown ends, both
 *      pods move far, and at least one hits a wall.
 *      Seven bots, the pack's default, race behind them on the racing line: each place is held once, and every bot
 *      gets past its first lap.
 *   2. Sixteen players race the same way, each with its own pattern: the frame's limits with 16 pods, no room for bots.
 *   3. The mode off: another pack's script (Flood) in Atlantis 1. The mode's part of the hash stays 0.
 *   4. Every track of the pack: one player and three bots at WIZARD race one lap, and a bot finishes.
 *   5. The same, each track the other way (the option REVERSE).
 *   6. The racer select with three players.
 *   7. A tournament race, with 2 players and 3 bots, then 16 players: player 0's racer and parts come from the
 *      options RACER and THRUSTERS to PATCH KITS, as the start screen's Glod pages send them. The race runs to its
 *      end, and each pod's result holds a place of its own.
 *   9. Online picks (src/client/podpick.h): each player's program sends the host a racer and parts from a save, the
 *      host checks them and every game drives them, with the option TOP GRADE at 3. A pick with a grade of 9 becomes
 *      the stock pick. Two players and 5 bots, then 16 players, then 3 players and 13 bots on a full grid with a
 *      fourth player who joins during the race and takes the last bot's pod.
 *   8. The modes on Practice Run: Garib Dash with 2 players and 5 bots, then 16 players; Ball Run and Last Glove with
 *      2 players and 5 bots. Garibs are taken and the most garibs wins; a pod that drops its ball comes back with it;
 *      in Last Glove the last pods go out at each lap until one is left, which wins. A duel of the last two players
 *      runs to its end, and a race with no player left in it ends soon.
 *  15. The racer select's camera with four players on three tracks, each both ways: nothing is in its way. With a level
 *      after the 15, on that level's track.
 * In runs 1 and 2 no machine is told of a desync, every hash check of the host matches, and frames were run again.
 * Machine 0 draws views as the window program does, with the chase camera of each player's pod. Each view leaves
 * port_hash_ram as it found it.
 *
 * Usage: podrace ROM [RUN]. Without a ROM file it prints that it was skipped and exits with 0. make podrace runs it.
 *
 * podrace ROM line LEVEL SX SY SZ lap|end|sky prints a racing line for LEVEL at the scale SX/SY/SZ (hundredths) as a
 * line of Lua (podline.h). A lap line goes from the glove's start through the restart gates and back; an end line
 * goes from the start through the gates to the exit. A sky line is a closed shape of decks over the level. make podlines runs it for each track. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"
#include "../../src/client/podwatch.h"
#include "../../weemitt/src/game/g64podroster.h"
#include "podline.h"

int G64Level(void);
int G64LuaActive(void);
void G64SwapPlayer(int player);
int port_game_draw_view(void *tasks, int max);
unsigned int port_hash_ram(void);
unsigned int G64PodHash(void);
int G64PodPhase(void);
int G64PodState(int player, float *x, float *y, float *z, float *fx, float *fz, float *speed);
int G64PodView(int player, float eye[3], float look[3]);
int G64PodRace(int pod, int *player, int *lap, int *place, int *finished);
void G64SetPodDecks(const float *d, int count);
int G64PodTestCount(int which);
int G64PodTestBag(float at[3]);
int G64PodTestLine(int player, int k, float at[3], int *seg);
int G64ArenaHudViews(void);
float G64PodTestDistance(int player);
int G64PodTestRacer(int player, int *top);
float G64PodTestTop(int player);
int G64PodTestWrecked(int player);
typedef struct {
    int kind, player, racer, place, finished, clock, hurt, blasts, garibs, bag;
} PodRecord;
int G64PodOver(void);
int G64PodWatching(int player);
int G64PodWatchRace(g64_podwatch_race *out);
int G64PodRoadPoint(int k, float out[4]);
void G64PodWatchSet(int pod, int fov);
int G64PodSight(const float eye[3], const float at[3]);
void G64PodLens(int player);
int G64PodNextDue(void);
int G64PodResult(int k, PodRecord *out);
int G64PodTestModel(int k, char name[9], int *bank);
int G64PodTestActor(int k, char *name, float *scale, float *y);
int G64PodTestPilot(int k, char *name);
int G64ForgeParked(int player);
int G64ScaleGet(int axis);
float G64PodProbe(float x, float z, float top, int *water);
int G64PodWallBetween(const float a[3], const float b[3]);
int G64PodMarks(float *start, float *gates, int max, float *exitAt, int *exit);
void G64SetFirstPersonView(const float eye[3], const float look[3], const float up[3]);

enum { TRAINING = 9, ATLANTIS1 = 10 };
enum { PHASE_OFF, PHASE_WAIT, PHASE_GRID, PHASE_RACE, PHASE_DONE, PHASE_PICK };

#define MAXP 16
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 16384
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
static g64_iclient *player[MAXP];
static int ids[MAXP];
static int players;
static int failed;
static int startLevel = TRAINING;
static Engine *viewEngine;
static void *viewState;
static int viewsDrawn, viewsChecked, viewsKept, viewsPod, hudViews0;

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

/* A watched race: machine 0's camera director, as netplay.c runs it, and what its views showed. */
static int watchOn, watchHave;
static g64_podwatch watchDir;
static float watchEye[3], watchLook[3];
static struct {
    int views, never, underLevel, underLevelOpen, blocked, blockedRun, blockedLongest, away, far, hidden, changes, last;
    unsigned pods;
} ws;

static int watch_sight(void *ctx, const float eye[3], const float at[3]) {
    (void)ctx;
    return G64PodSight(eye, at);
}

static int watch_point(void *ctx, int k, float out[4]) {
    (void)ctx;
    return G64PodRoadPoint(k, out);
}

/* The cosine of an angle in degrees, 0 to 90, from a short series: the same on every machine. */
static float cos_deg(float deg) {
    float a = deg * 0.017453292f, a2 = a * a;
    return 1.0f - a2 / 2.0f * (1.0f - a2 / 12.0f * (1.0f - a2 / 30.0f * (1.0f - a2 / 56.0f)));
}

static void watch_view(void) {
    static const g64_podwatch_world world = {watch_sight, watch_point, NULL};
    g64_podwatch_race race;
    g64_podwatch_view v;
    const g64_podwatch_pod *p;
    float lx, ly, lz, ax, ay, az, ll, al, over[3], at[3];
    watchHave = 0;
    if (!G64PodWatching(0) || !G64PodWatchRace(&race) || !g64_podwatch_frame(&watchDir, &race, &world, 0, &v))
        return;
    watchHave = 1;
    G64PodWatchSet(v.focus, v.fov);
    memcpy(watchEye, v.eye, sizeof watchEye);
    memcpy(watchLook, v.look, sizeof watchLook);
    p = &race.pod[v.focus];
    lx = v.look[0] - v.eye[0], ly = v.look[1] - v.eye[1], lz = v.look[2] - v.eye[2];
    ax = v.aim[0] - v.eye[0], ay = v.aim[1] - v.eye[1], az = v.aim[2] - v.eye[2];
    ll = sqrtf(lx * lx + ly * ly + lz * lz), al = sqrtf(ax * ax + ay * ay + az * az);
    ws.views++;
    /* The pod, or its engines in the view over the pilot, is inside the picture: within 0.45 of the lens' angle
       from the picture's middle. */
    ws.away += !(ll > 0.0f && al > 0.0f) || (lx * ax + ly * ay + lz * az) / (ll * al) < cos_deg((float)v.fov * 0.45f);
    ws.far += al > 3500.0f;
    ws.hidden += (p->state & 2) && !(p->state & 1);
    ws.never += (v.bad & (G64_PODWATCH_UNDER_ROAD | G64_PODWATCH_IN_WALL)) != 0;
    if (v.bad & G64_PODWATCH_UNDER_LEVEL) {
        /* A floor of the level over the camera counts against the director only where a camera right over the pod
           has none over it. */
        at[0] = p->x, at[1] = p->y + 6.0f, at[2] = p->z;
        over[0] = p->x, over[1] = p->y + 70.0f, over[2] = p->z;
        ws.underLevel++;
        ws.underLevelOpen += !(G64PodSight(over, at) & G64_PODWATCH_UNDER_LEVEL);
    }
    if (v.bad & (G64_PODWATCH_LEVEL | G64_PODWATCH_ROAD)) {
        ws.blocked++;
        ws.blockedRun++;
        ws.blockedLongest = ws.blockedRun > ws.blockedLongest ? ws.blockedRun : ws.blockedLongest;
    } else {
        ws.blockedRun = 0;
    }
    ws.changes += v.focus != ws.last;
    ws.last = v.focus;
    ws.pods |= 1u << v.focus;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* 1 while the players stand still: the track rounds test the bots. */
static int stillPlayers;
/* The racer select: 1 while machine 0's race is in it, and the frame it began. In the select every player presses A,
   but in the select's round, where each player steps to a racer of its own first. */
static int pickNow, pickRound;
static uint32_t pickStart;

static rb_input pick_controller(int p, uint32_t f) {
    rb_input in;
    uint32_t t = f - pickStart;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (!pickRound) {
        in.buttons = 0x8000;
        return in;
    }
    /* Player 0 steps right twice, player 1 left once; both then pick. Player 2 picks, takes it back, steps right
       and waits for the time to run out. */
    if (p == 0) {
        if ((t >= 4 && t < 6) || (t >= 10 && t < 12))
            in.x = 70;
        if (t >= 20)
            in.buttons = 0x8000;
    } else if (p == 1) {
        if (t >= 4 && t < 6)
            in.x = -70;
        if (t >= 20)
            in.buttons = 0x8000;
    } else {
        if (t >= 4 && t < 6)
            in.buttons = 0x8000;
        if (t >= 10 && t < 12)
            in.buttons = 0x4000;
        if (t >= 16 && t < 18)
            in.x = 70;
    }
    return in;
}

/* Each player's driving. Every player holds the throttle. Player 0 weaves, rolls, slides and tries to boost: nose
   down, with a let-go of A and a press again every half second. The others turn in long arcs, each with its own period and side. */
/* Round 11: player 0 drives to the hidden bag. seekIn is its input, made from machine 0's game after each frame. */
static int seekBag;
static rb_input seekIn;
static void seek_step(void) {
    float bag[3], at[3], x, y, z, fx, fz, sp, dx, dz, side, ahead, d;
    int seg, near = G64PodTestBag(bag), count;
    memset(&seekIn, 0, sizeof seekIn);
    seekIn.present = 1;
    if (!near || G64PodPhase() != PHASE_RACE || !G64PodState(0, &x, &y, &z, &fx, &fz, &sp))
        return;
    count = G64PodTestLine(0, 0, at, &seg);
    /* Along the line to the bag's point, then to the bag. */
    if (seg < near - 2 && count > 0)
        G64PodTestLine(0, seg + 2, at, &seg);
    else
        at[0] = bag[0], at[2] = bag[2];
    dx = at[0] - x, dz = at[2] - z;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 1.0f)
        return;
    side = (dx * fz - dz * fx) / d;
    ahead = (dx * fx + dz * fz) / d;
    /* The stick's x turns toward -side; a target behind takes a full turn. */
    side = ahead < 0.0f ? (side < 0.0f ? -1.0f : 1.0f) : side;
    seekIn.x = (int8_t)(-side * 160.0f > 80.0f ? 80 : -side * 160.0f < -80.0f ? -80 : -side * 160.0f);
    seekIn.buttons = ahead > 0.3f || d > 200.0f ? 0x8000 : 0;
    if (getenv("SEEK_TRACE") && now % 20 == 0)
        printf("S %u seg %d/%d near %d at %.0f %.0f pod %.0f %.0f f %.2f %.2f v %.1f d %.0f x %d\n", now, seg, count,
               near, at[0], at[2], x, z, fx, fz, sp, d, seekIn.x);
}

static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (seekBag && p == 0)
        return seekIn;
    if (pickNow)
        return pick_controller(p, f);
    if (pickRound)
        return in;
    if (stillPlayers)
        return in;
    in.buttons = 0x8000; /* A: throttle */
    if (p == 0) {
        uint32_t k = f % 240;
        in.x = (int8_t)(k < 80 ? -50 : k < 100 ? 70 : k < 140 ? -70 : k < 180 ? 30 : -30);
        if (k < 70)
            in.y = 80; /* nose down: the meter charges */
        if (k < 80 && (k % 10 == 8 || k % 10 == 9))
            in.buttons = 0; /* let go of A, then press it again: a boost once the meter is full */
        if (k >= 100 && k < 120)
            in.buttons |= 0x2000; /* Z: a slide */
        if (k >= 180 && k < 200)
            in.buttons |= 0x0002; /* C-left: a roll */
        if (k >= 200 && k < 215)
            in.buttons |= 0x0010; /* R: repair */
        if (k >= 220 && k < 230)
            in.buttons |= 0x4000; /* B: the air brake */
    } else {
        uint32_t period = 90 + (uint32_t)p * 17;
        int side = p & 1 ? 1 : -1;
        in.x = (int8_t)(((f / period) % 2 ? 55 : 10) * side);
        if ((f + (uint32_t)p * 7) % 150 < 20)
            in.y = 80;
    }
    return in;
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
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
        /* Machine 0 draws a view after each frame, with its pod's chase camera, as netplay.c does. */
        if (viewState && in_game(0)) {
            static uint64_t tasks[16 * 4];
            float eye[3], look[3];
            static const float up[3] = {0.0f, 1.0f, 0.0f};
            int checked = viewsDrawn % 8 == 0;
            unsigned before = checked ? port_hash_ram() : 0;
            engine_save(viewEngine, viewState);
            G64SwapPlayer(0);
            /* A watched race: machine 0's director reads the game after the save, as netplay.c does. What it sets
               (the watched pod) goes with the view's other writes. */
            watchHave = 0;
            if (watchOn)
                watch_view();
            if (G64PodView(0, eye, look)) {
                G64SetFirstPersonView(eye, look, up);
                viewsPod++;
            } else if (watchHave) {
                G64SetFirstPersonView(watchEye, watchLook, up);
                G64PodLens(0);
                viewsPod++;
            }
            port_game_draw_view(tasks, 16);
            engine_load(viewEngine, viewState);
            viewsDrawn++;
            viewsChecked += checked;
            viewsKept += checked && port_hash_ram() == before;
        }
        in_game(0);
        if (seekBag)
            seek_step();
        if (!pickNow && G64PodPhase() == PHASE_PICK)
            pickStart = g64_iclient_frame(player[0]);
        pickNow = G64PodPhase() == PHASE_PICK;
        /* POD_TRACE=1 prints machine 0's pods every 10 frames. */
        if (getenv("POD_TRACE") && now % 10 == 0 && G64PodPhase() == PHASE_RACE) {
            float x, y, z, fx, fz, sp;
            int k, st;
            printf("T %u", now);
            for (k = 0; k < players && k < 2; k++)
                if ((st = G64PodState(k, &x, &y, &z, &fx, &fz, &sp)) != 0)
                    printf("  %d:%d %.0f %.0f %.0f f%.2f,%.2f v%.1f", k, st, x, y, z, fx, fz, sp);
            for (k = 100; k < 103; k++)
                if ((st = G64PodState(k, &x, &y, &z, &fx, &fz, &sp)) != 0)
                    printf("  %d:%d %.0f %.0f %.0f v%.1f", k, st, x, y, z, sp);
            printf("\n");
        }
    }
}

#define TRACK_FRAMES 4000 /* 200 seconds for a bot to finish a track */

static uint8_t *withScript;
/* The players in the session at its start, as bits; 0 for all of them. */
static unsigned startMembers;

static int start(Engine *e, const void *boot, int n, const char *file) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    long size;
    unsigned members = startMembers ? startMembers : n >= 32 ? 0xFFFFFFFFu : (1u << n) - 1;
    int p, ok = 1;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    withScript = calloc(1, romSize + (size_t)size);
    if (!withScript || fread(withScript + romSize, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        check(0, "the pack's script is read");
        return 0;
    }
    fclose(f);
    memcpy(withScript, rom, romSize);
    engine_set_rom(e, withScript, romSize + (size_t)size);
    g64_instances_pack_script((unsigned)romSize, (unsigned)size);
    g64_instances_canvas(0, 0x600D5EEDu);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    viewsDrawn = viewsChecked = viewsKept = viewsPod = 0;
    hudViews0 = G64ArenaHudViews();
    players = n;
    host = g64_ihost_new_with(e, boot, n, members, none, startLevel, DEADLINE, host_send, NULL);
    for (p = 0; p < MAXP; p++) {
        ids[p] = p;
        player[p] = NULL;
        if (p < n) {
            player[p] = g64_iclient_new_with(e, boot, n, members, none, p, startLevel, WINDOW, DEADLINE,
                                             player_send, &ids[p]);
            ok &= player[p] != NULL;
        }
    }
    return host && ok;
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < MAXP; p++) {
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
    char text[240];
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < MAXP; p++)
        if (player[p]) {
            desyncs += g64_iclient_desyncs(player[p]);
            again += g64_iclient_rollback_frames(player[p]);
        }
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host));
    /* A player who stands still is always predicted right: the track rounds need no frames run again. */
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0 &&
              (again > 0 || stillPlayers),
          text);
    snprintf(text, sizeof text, "%s: port_hash_ram is as before the view after %d of the %d views checked", what,
             viewsKept, viewsChecked);
    check(viewsKept == viewsChecked && viewsChecked > 0, text);
}

/* Every machine's game is in the level, with the mode's part of the hash set (set 1) or 0 (set 0). */
static void hashed(const char *name, int level, int set) {
    char text[240];
    int p, ok = 1;
    for (p = 0; p < players; p++) {
        unsigned h;
        if (!player[p])
            continue;
        ok &= in_game(p) && G64LuaActive() && G64Level() == level;
        h = ok ? G64PodHash() : 1;
        ok &= set ? h != 0 : h == 0;
    }
    snprintf(text, sizeof text, "%s: every game is in level %d and holds the mode's part of the hash %s", name, level,
             set ? "set" : "at 0");
    check(ok, text);
}

/* The race's order: each pod's place once, the players' pods first and then the bots (the pack's 7, up to 16 pods),
   and every bot through at least one lap of the racing line (a lap counts when it ends). */
static void race_order(int n, int frames, const char *name) {
    char text[240];
    int k, pods = 0, bots = 0, botsLapped = 0, finished = 0, places = 0, kinds = 1, minLap = 99, maxLap = 0;
    for (k = 0; k < 16; k++) {
        int who, lap, place, fin, kind = G64PodRace(k, &who, &lap, &place, &fin);
        if (!kind)
            break;
        pods++;
        if (place >= 1 && place <= 16)
            places |= 1 << (place - 1);
        kinds &= kind == (k < n ? 1 : 2);
        finished += fin != 0;
        if (kind == 2) {
            bots++;
            botsLapped += lap >= 1 || fin;
            minLap = lap < minLap ? lap : minLap;
            maxLap = lap > maxLap ? lap : maxLap;
        }
    }
    snprintf(text, sizeof text, "%s: %d pods, %d of them bots, each place once", name, pods, bots);
    check(kinds && pods == (n + 7 < 16 ? n + 7 : 16) && places == (1 << pods) - 1, text);
    if (bots) {
        snprintf(text, sizeof text, "%s: after %d frames %d of %d bots are past their first lap (laps %d to %d), %d "
                 "pods finished", name, frames, botsLapped, bots, minLap, maxLap, finished);
        check(botsLapped == bots, text);
    }
}

/* A race of n players: the gloves parked, the countdown, then frames of racing. */
static void race(Engine *e, const void *boot, int n, int frames, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    float x0[MAXP], z0[MAXP], fx, fz, sp, y;
    float x = 0.0f, z = 0.0f;
    int p, parked = 1, moved = 0, wait;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    for (wait = 0; wait < 1200 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    snprintf(text, sizeof text, "%s: the race starts after the gloves are parked and the countdown", name);
    check(in_game(0) && G64PodPhase() == PHASE_RACE, text);
    for (p = 0; p < n; p++) {
        parked &= G64ForgeParked(p) != 0;
        if (!G64PodState(p, &x0[p], &y, &z0[p], &fx, &fz, &sp))
            parked = 0;
    }
    snprintf(text, sizeof text, "%s: every player's glove is parked, and every player has a pod", name);
    check(parked, text);
    run(frames);
    in_game(0);
    for (p = 0; p < n; p++) {
        if (G64PodState(p, &x, &y, &z, &fx, &fz, &sp) && G64PodTestDistance(p) > 5.0f * (float)frames)
            moved++;
        if (p < 4)
            printf("pod %d at %a %a %a, %.0f driven\n", p, x, y, z, G64PodTestDistance(p));
    }
    snprintf(text, sizeof text, "%s: %d of %d pods drove more than 5 units a frame on average", name, moved, n);
    check(moved == n, text);
    snprintf(text, sizeof text, "%s: %d frames raced, %d respawns, the hardest hit %d", name, G64PodTestCount(0),
             G64PodTestCount(1), G64PodTestCount(2));
    check(G64PodTestCount(0) >= frames - 20 && G64PodTestCount(2) > 0, text);
    snprintf(text, sizeof text, "%s: machine 0 drew %d views with its pod's camera", name, viewsPod);
    check(viewsPod > frames / 2, text);
    snprintf(text, sizeof text, "%s: the HUD is drawn in %d of the %d views with a pod", name,
             G64ArenaHudViews() - hudViews0, viewsPod);
    check(G64ArenaHudViews() - hudViews0 >= viewsPod - 1 && viewsPod > 0, text);
    /* Player 0 boosts, and the engines heat. A fire and its repair are in the physics' unit tests (make pod-unit): a
       boost on this small track ends at a wall long before an engine burns. */
    snprintf(text, sizeof text, "%s: %d boosts, the hottest engine at %d, %d engines caught fire, %d fires put out, %d "
             "explosions", name, G64PodTestCount(3), G64PodTestCount(7), G64PodTestCount(4), G64PodTestCount(5),
             G64PodTestCount(6));
    check(n > 2 || (G64PodTestCount(3) > 0 && G64PodTestCount(7) > 0), text);
    race_order(n, frames, name);
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

/* The racer select with three players and 7 bots: each player's steps and pick, a pick taken back, the time that
   runs out, and the bots' racers. */
static void pick(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    int wait, picked = 0, racer[3], top[3], bots = 0, distinct = 1, k, j, seen[24];
    if (!start(e, boot, 3, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    pickRound = 1;
    for (wait = 0; wait < 1200 && !(in_game(0) && G64PodPhase() == PHASE_PICK); wait++)
        run(1);
    check(in_game(0) && G64PodPhase() == PHASE_PICK, "the select: it begins once the gloves are parked");
    for (; wait < 2400 && in_game(0) && G64PodPhase() == PHASE_PICK; wait++, picked++)
        run(1);
    snprintf(text, sizeof text, "the select: player 2 took its pick back, and the select ran out after %d frames",
             picked);
    check(picked >= 590 && picked <= 620, text);
    in_game(0);
    for (k = 0; k < 3; k++)
        racer[k] = G64PodTestRacer(k, &top[k]);
    snprintf(text, sizeof text, "the select: the players drive racers %d, %d and %d, with top speed %d, %d and %d",
             racer[0], racer[1], racer[2], top[0], top[1], top[2]);
    check(racer[0] == 2 && racer[1] == 0 && racer[2] == 3 && top[0] == 100 && top[1] == 105 && top[2] == 105, text);
    memset(seen, 0, sizeof seen);
    for (k = 0; k < 3; k++)
        if (racer[k] >= 0 && racer[k] < 24)
            seen[racer[k]]++;
    for (k = 100; k < 116; k++) {
        int r = G64PodTestRacer(k, &j);
        if (r < 0)
            continue;
        bots++;
        if (r >= 16 || seen[r]++)
            distinct = 0;
    }
    snprintf(text, sizeof text, "the select: %d bots, each with an open racer no other pod has", bots);
    check(bots == 7 && distinct, text);
    pickRound = 0;
    for (wait = 0; wait < 200 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    check(in_game(0) && G64PodPhase() == PHASE_RACE, "the select: the countdown, then the race");
    {
        char name[9];
        int gloves = 0, models = 0, drawn = 0, none = 0;
        for (k = 0; k < 16; k++) {
            int m = G64PodTestPilot(k, name);
            gloves += m == 0, models += m == 1, drawn += m == 2, none += m < 0;
        }
        snprintf(text, sizeof text,
                 "the select: %d pilots as gloves, %d with their racer's model, %d drawn, %d places without a pod",
                 gloves, models, drawn, none);
        check(gloves + models + drawn == 10 && none == 6, text);
    }
    run(200);
    hashed("the select", TRAINING, 1);
    clean("the select");
    stop(e, rom, romSize);
}

/* A tournament race: player 0 drives racer 2 with 30 more top speed, as the Glod pages send it. One lap at WIZARD. */
static void tournament(Engine *e, const void *boot, int n, int bots, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    int wait, k, top, racer, count = 0, kinds[3] = {0, 0, 0}, seen[17], distinct = 1, finished = 0, overAt = -1;
    PodRecord r;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, bots);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 4, 3);
    g64_ihost_set_option(host, 5, 30);
    g64_ihost_set_option(host, 9, 1);
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    racer = G64PodTestRacer(0, &top);
    snprintf(text, sizeof text, "%s: player 0 drives racer %d with top speed %d", name, racer, top);
    check(racer == 2 && top == 130, text);
    snprintf(text, sizeof text, "%s: the race has a hidden bag", name);
    check(G64PodTestCount(29) == 1, text);
    for (wait = 0; wait < 9000 && in_game(0) && !G64PodOver(); wait++)
        run(1);
    in_game(0);
    overAt = G64PodOver() ? wait : -1;
    memset(seen, 0, sizeof seen);
    for (k = 0; k < 16 && G64PodResult(k, &r); k++) {
        count++;
        kinds[r.kind >= 0 && r.kind <= 2 ? r.kind : 0]++;
        finished += r.finished;
        if (r.place < 1 || r.place > 16 || seen[r.place]++)
            distinct = 0;
    }
    snprintf(text, sizeof text, "%s: the race is over after %d frames: %d results, %d players, %d bots, %d finished",
             name, overAt, count, kinds[1], kinds[2], finished);
    check(overAt > 0 && count == n + bots && kinds[1] == n && kinds[2] == bots && finished > 0, text);
    snprintf(text, sizeof text, "%s: each pod's place is its own", name);
    check(distinct, text);
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

/* Round 9: online picks. n players, of whom the first members are in the session at its start; the others join during
   the race. Each player's pick is racer (p * 5 + 3) % 24 with every part at grade 6 and full condition, but player
   1's, which has a grade of 9. */
static void online(Engine *e, const void *boot, int n, int members, int bots, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, p, k, ok = 1, answers = 1, top, racer, pods = 0, kinds[3] = {0, 0, 0};
    float f[6];
    startMembers = (1u << members) - 1;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        startMembers = 0;
        check(0, "the session starts");
        return;
    }
    startMembers = 0;
    for (p = members; p < n; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, bots);
    g64_ihost_set_option(host, 13, 3);
    for (p = 0; p < members; p++) {
        g64_podpick pk;
        pk.racer = (uint8_t)((p * 5 + 3) % 24);
        for (k = 0; k < G64_PODPICK_PARTS; k++) {
            pk.grade[k] = p == 1 ? 9 : 6;
            pk.cond[k] = 100;
        }
        g64_iclient_podpick(player[p], &pk);
    }
    for (wait = 0; wait < 1200 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    snprintf(text, sizeof text, "%s: the race starts after %d frames, before the racer select's 30 seconds", name, wait);
    check(in_game(0) && G64PodPhase() == PHASE_RACE && wait < 600, text);
    for (p = 0; p < members; p++) {
        int want = p == 1 ? 0 : (p * 5 + 3) % 24;
        int wantTop = g64prRacers[want].stats[0] + (p == 1 ? 0 : g64pr_part_bonus(6, 100, 3));
        racer = G64PodTestRacer(p, &top);
        if (racer != want || top != (wantTop > 200 ? 200 : wantTop)) {
            printf("player %d drives racer %d at top speed %d, not racer %d at %d\n", p, racer, top, want, wantTop);
            ok = 0;
        }
        answers &= g64_iclient_podpick_result(player[p]) == (p == 1 ? G64_PODPICK_STOCK : G64_PODPICK_TAKEN);
    }
    snprintf(text, sizeof text, "%s: each player drives their pick, with grade 6 cut to 3; the pick with grade 9 is "
             "Glover with stock parts (%d picks taken, top grade %d)", name, G64PodTestCount(21), G64PodTestCount(22));
    check(ok && G64PodTestCount(22) == 3 && G64PodTestCount(21) >= members, text);
    snprintf(text, sizeof text, "%s: the host answered each pick, the one with grade 9 with the stock pick", name);
    check(answers, text);
    if (members < n) {
        run(100);
        for (p = members; p < n; p++) {
            uint32_t none[16][2];
            memset(none, 0, sizeof none);
            player[p] = g64_iclient_new_with(e, boot, n, (1u << members) - 1, none, p, startLevel, WINDOW, DEADLINE,
                                             player_send, &ids[p]);
        }
        for (wait = 0; wait < 1200 && !(in_game(n - 1) && G64PodState(n - 1, &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]));
             wait++)
            run(1);
        run(200);
        in_game(0);
        for (k = 0; k < 16; k++) {
            int who, lap, place, fin, kind = G64PodRace(k, &who, &lap, &place, &fin);
            if (!kind)
                break;
            pods++;
            kinds[kind]++;
        }
        snprintf(text, sizeof text, "%s: %d players join after %d frames: %d pods, %d players' and %d bots'; %d bots' "
                 "pods taken; the joiner's glove is parked", name, n - members, wait, pods, kinds[1], kinds[2],
                 G64PodTestCount(23));
        check(pods == 16 && kinds[1] == n && kinds[2] == 16 - n && G64PodTestCount(23) == n - members &&
                  G64ForgeParked(n - 1),
              text);
    } else {
        run(300);
    }
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

/* A player who joins a full grid once every bot has finished: no bot's pod is left to take. The player is parked and
   watches the race. */
static void full_grid(Engine *e, const void *boot, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    uint32_t none[16][2];
    int wait, k, bots = 0, done = 0, pods = 0, players1 = 0;
    float f[6];
    startMembers = 1;
    if (!start(e, boot, 2, "packs-extra/glod/script.lua")) {
        startMembers = 0;
        check(0, "the session starts");
        return;
    }
    startMembers = 0;
    g64_iclient_free(player[1]);
    player[1] = NULL;
    /* One lap, 15 bots, and no next race by itself. Player 0 stands still. */
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, 15);
    g64_ihost_set_option(host, 8, 0);
    for (wait = 0; wait < 1200 + TRACK_FRAMES && done < 15; wait++) {
        run(1);
        bots = done = 0;
        for (k = 0; in_game(0) && k < 16; k++) {
            int who, lap, place, fin, kind = G64PodRace(k, &who, &lap, &place, &fin);
            bots += kind == 2;
            done += kind == 2 && fin;
        }
    }
    snprintf(text, sizeof text, "%s: %d of %d bots finished", name, done, bots);
    check(bots == 15 && done == 15, text);
    memset(none, 0, sizeof none);
    player[1] = g64_iclient_new_with(e, boot, 2, 1, none, 1, startLevel, WINDOW, DEADLINE, player_send, &ids[1]);
    for (wait = 0; wait < 600 && !(in_game(1) && G64ForgeParked(1)); wait++)
        run(1);
    run(60);
    in_game(1);
    for (k = 0; k < 16; k++) {
        int who, lap, place, fin, kind = G64PodRace(k, &who, &lap, &place, &fin);
        pods += kind != 0;
        players1 += kind == 1 && who == 1;
    }
    snprintf(text, sizeof text,
             "%s: the joiner is parked after %d frames (%d), has no pod (%d of %d pods) and watches the race (%d)", name,
             wait, G64ForgeParked(1), players1, pods, G64PodWatching(1));
    check(G64ForgeParked(1) && pods == 16 && players1 == 0 && !G64PodState(1, &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]) &&
              G64PodWatching(1) && !G64PodWatching(0),
          text);
    clean(name);
    stop(e, rom, romSize);
}

/* A race in a mode (the option MODE): it runs to its end, and each pod's result holds a place of its own. */
static void mode_race(Engine *e, const void *boot, int n, int bots, int mode, int laps, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, k, count = 0, seen[17], distinct = 1, overAt, most = -1, mostPlace = 0, first = -1, firstGaribs = -1;
    PodRecord r;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    g64_ihost_set_option(host, 0, laps);
    g64_ihost_set_option(host, 1, bots);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 4, 1);
    g64_ihost_set_option(host, 12, mode);
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    for (wait = 0; wait < 16000 && in_game(0) && !G64PodOver(); wait++)
        run(1);
    in_game(0);
    overAt = G64PodOver() ? wait : -1;
    memset(seen, 0, sizeof seen);
    for (k = 0; k < 16 && G64PodResult(k, &r); k++) {
        count++;
        if (r.place < 1 || r.place > 16 || seen[r.place]++)
            distinct = 0;
        if (r.garibs > most)
            most = r.garibs, mostPlace = r.place;
        else if (r.garibs == most && r.place < mostPlace)
            mostPlace = r.place;
        if (r.place == 1)
            first = k, firstGaribs = r.garibs;
    }
    snprintf(text, sizeof text, "%s: the mode is %d, the race is over after %d frames with %d results, each place "
             "its own", name, G64PodTestCount(20), overAt, count);
    check(G64PodTestCount(20) == mode && overAt > 0 && count == n + bots && distinct, text);
    if (mode == 1) {
        snprintf(text, sizeof text, "%s: %d garibs taken, the most %d, and the winner has %d", name,
                 G64PodTestCount(16), most, firstGaribs);
        check(G64PodTestCount(16) > 0 && most > 0 && firstGaribs == most && mostPlace == 1, text);
    } else if (mode == 2) {
        snprintf(text, sizeof text, "%s: %d balls dropped, %d taken back", name, G64PodTestCount(17),
                 G64PodTestCount(18));
        check(G64PodTestCount(17) > 0 && G64PodTestCount(18) > 0, text);
    } else if (mode == 3) {
        snprintf(text, sizeof text, "%s: %d pods out, and the last one left won (pod %d)", name, G64PodTestCount(19),
                 first);
        check(G64PodTestCount(19) == n + bots - 1 && first >= 0, text);
    }
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

/* Last Glove's end. With still 0 the autopilot drives the players against bots at ROOKIE: they are the last two in,
   and their duel takes the lap it needs. With still 1 the players stand still and go out first: the race ends soon
   after. */
static void last_race(Engine *e, const void *boot, int n, int bots, int still, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, k, count = 0, won = 0, botsIn = bots, playersIn = n, botsOut = -1, playersOut = -1, over = -1;
    PodRecord r;
    stillPlayers = still;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        stillPlayers = 0;
        return;
    }
    g64_ihost_set_option(host, 1, bots);
    g64_ihost_set_option(host, 2, still ? 4 : 1);
    g64_ihost_set_option(host, 4, 1);
    g64_ihost_set_option(host, 12, 3);
    g64_ihost_set_option(host, 14, still ? 0 : 4);
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    for (wait = 0; wait < 12000 && over < 0 && in_game(0); wait++) {
        g64_podwatch_race w;
        run(1);
        if (!in_game(0) || !G64PodWatchRace(&w))
            break;
        if (G64PodPhase() == PHASE_DONE)
            over = wait;
        for (k = 0, botsIn = playersIn = 0; k < w.count; k++) {
            playersIn += w.pod[k].kind == 1;
            botsIn += w.pod[k].kind == 2;
        }
        if (botsIn == 0 && botsOut < 0)
            botsOut = wait;
        if (playersIn == 0 && playersOut < 0)
            playersOut = wait;
    }
    in_game(0);
    for (k = 0; k < 16 && G64PodResult(k, &r); k++)
        count++, won += r.finished && r.place == 1;
    snprintf(text, sizeof text, "%s: the last bot out after %d frames, the last player after %d, the race over after %d "
             "with %d in, %d of %d pods out", name, botsOut, playersOut, over, botsIn + playersIn, G64PodTestCount(19),
             count);
    check(over > 0 && won == 1 && botsIn + playersIn == 1 && count == n + bots && G64PodTestCount(19) == count - 1 &&
              (still ? playersOut > 0 && over - playersOut < 100 : botsOut > 0 && over - botsOut > 600), text);
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
    stillPlayers = 0;
}

int G64PodEngines(int player, float heat[2], float wear[2], int *fire);

/* Round 10: the cheats and the mirror. n players race racer 1 (a glove pilot) with the cheats in bits and the track
   mirrored or not. Each player's engines stay cool and unhurt with the cheats on; the autopilot drives every player's
   pod to the finish; big heads double the pilot. The mirror turns the players' sticks over: the race differs from the
   same race without it. */
static unsigned mirrorHash[2];
/* A road's race (docs/podrace/redesign.md): one player on the autopilot and 15 of the best bots, 3 laps. The pass
   rule: pods spend at least 85% of the time above 80% of their top speed, come back under 1% of the time, never stand
   still, and the first pod takes 95 to 140 seconds. A wrecked pod is not counted while it lies there. POD_ROAD_TRACE=1 prints the first pods every 10 frames. */
#define ROAD_PODS 16
static void road_race(Engine *e, const void *boot, int level, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, k, raced = 0, samples = 0, fast = 0, back = 0, still = 0, stillNow[ROAD_PODS], stillWorst = 0, overAt;
    int wrecked = 0;
    int firstDone = 0;
    static int spotX[256], spotZ[256], spotN[256], spotV[256];
    int wasWrecked[ROAD_PODS] = {0};
    int spots = 0;
    PodRecord r;
    startLevel = level;
    if (!start(e, boot, 1, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        return;
    }
    g64_ihost_set_option(host, 0, 3);
    g64_ihost_set_option(host, 1, ROAD_PODS - 1);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 4, 1);
    g64_ihost_set_option(host, 14, 4);
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    memset(stillNow, 0, sizeof stillNow);
    for (wait = 0; wait < 6000 && in_game(0) && !G64PodOver(); wait++) {
        run(1);
        if (!in_game(0))
            break;
        if (G64PodPhase() != PHASE_RACE)
            continue;
        raced++;
        for (k = 0; !firstDone && k < ROAD_PODS && G64PodResult(k, &r); k++)
            if (r.finished)
                firstDone = raced;
        /* The first 5 seconds are the start: the pods come up to speed. */
        if (raced <= 100)
            continue;
        for (k = 0; k < ROAD_PODS; k++) {
            int id = k == 0 ? 0 : 100 + k - 1, st, lap, place, done = 0, player;
            float x, y, z, fx, fz, sp, top = G64PodTestTop(id);
            st = G64PodState(id, &x, &y, &z, &fx, &fz, &sp);
            if (getenv("POD_ROAD_SPOTS") && G64PodTestWrecked(id) && !wasWrecked[k])
                printf("     wreck f%d id%d at %.0f %.0f %.0f v%.1f\n", raced, id, x, y, z, sp);
            wasWrecked[k] = G64PodTestWrecked(id);
            if (getenv("POD_ROAD_WEAR") && raced % 50 == 0 && k == atoi(getenv("POD_ROAD_WEAR")))
                printf("     wear f%d id%d %d heat %d flags %d\n", raced, id, G64PodTestCount(60 + k), G64PodTestCount(80 + k), G64PodTestCount(40 + k));
            if (!st || !G64PodRace(k, &player, &lap, &place, &done) || top <= 0.0f)
                continue;
            if (getenv("POD_ROAD_TRACE") && raced % 10 == 0 && k < 4)
                printf("%s%d:%d %.0f %.0f %.0f v%.1f/%.0f", k ? "  " : "R ", id, st, x, y, z, sp, top);
            /* A wrecked pod lies where it is until it comes back: that is the race's damage, not the road's. */
            /* A pod that finished slows down and stops. */
            if (done)
                continue;
            if (G64PodTestWrecked(id)) {
                wrecked++;
                continue;
            }
            /* POD_ROAD_SPOTS=1: where pods are slow, falling or in the air, in squares of 1,000 units. */
            if (getenv("POD_ROAD_SPOTS") && (st == 2 || sp < 0.8f * top)) {
                int sx = (int)floorf(x / 1000.0f), sz = (int)floorf(z / 1000.0f), q;
                if (atoi(getenv("POD_ROAD_SPOTS")) > 1)
                    printf("slow f%d id%d st%d %.0f %.0f %.0f v%.1f/%.0f air%d\n", raced, id, st, x, y, z, sp, top,
                           G64PodTestCount(40 + k));
                for (q = 0; q < spots && !(spotX[q] == sx && spotZ[q] == sz); q++)
                    ;
                if (q < 256) {
                    if (q == spots)
                        spotX[q] = sx, spotZ[q] = sz, spotN[q] = 0, spotV[q] = 0, spots++;
                    spotN[q]++;
                    spotV[q] += (int)(sp * 100.0f / top);
                }
            }
            samples++;
            back += st == 2;
            fast += st == 1 && sp >= 0.8f * top;
            stillNow[k] = st == 1 && sp < 2.0f ? stillNow[k] + 1 : 0;
            still += stillNow[k] == 20;
            stillWorst = stillNow[k] > stillWorst ? stillNow[k] : stillWorst;
        }
        if (getenv("POD_ROAD_TRACE") && raced % 10 == 0)
            printf("\n");
    }
    if (getenv("POD_ROAD_SPOTS")) {
        int q;
        for (q = 0; q < spots; q++)
            if (spotN[q] >= 20)
                printf("     spot %d %d: %d slow samples, %d%% of top speed on average\n", spotX[q] * 1000 + 500,
                       spotZ[q] * 1000 + 500, spotN[q], spotV[q] / spotN[q]);
    }
    in_game(0);
    overAt = G64PodOver() ? raced : -1;
    printf("     %s: %d respawns, %d wrecks, %d samples of wrecked pods\n", name, G64PodTestCount(1), G64PodTestCount(6),
           wrecked);
    snprintf(text, sizeof text, "%s: a road, and %d road vertices made", name, G64PodTestCount(30));
    check(G64PodTestCount(30) > 0, text);
    snprintf(text, sizeof text, "%s: %d%% of the time above 80%% of top speed (85 or more)", name,
             samples ? fast * 100 / samples : 0);
    check(samples > 0 && fast * 100 >= samples * 85, text);
    snprintf(text, sizeof text, "%s: %d of %d samples falling or coming back (under 1%%)", name, back, samples);
    check(samples > 0 && back * 100 < samples, text);
    snprintf(text, sizeof text, "%s: %d pods stood still for a second, the longest stand %d frames", name, still,
             stillWorst);
    check(still == 0, text);
    snprintf(text, sizeof text, "%s: the first pod finished after %d frames (1900 to 2800), the race over after %d",
             name, firstDone, overAt);
    check(firstDone >= 1900 && firstDone <= 2800 && overAt > 0, text);
    hashed(name, level, 1);
    clean(name);
    stop(e, rom, romSize);
    startLevel = TRAINING;
}

/* A watched race (the option MODE at 4): 16 computer racers and no player's pod. Machine 0 runs the camera director
   on the game as it is and draws its views; the other machines run none. members of the n players start the race;
   the others join during it. */
static void watch_race(Engine *e, const void *boot, int n, int members, int level, int laps, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, k, p, raced = 0, pods = 0, bots = 0, done = 0, shots = 0, shown = 0, noPods = 1, parked = 1;
    float f[6];
    PodRecord r;
    startLevel = level;
    startMembers = (1u << members) - 1;
    stillPlayers = 1;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        startMembers = 0;
        stillPlayers = 0;
        return;
    }
    startMembers = 0;
    for (p = members; p < n; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_set_option(host, 0, laps);
    g64_ihost_set_option(host, 1, 3);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 12, 4);
    memset(&ws, 0, sizeof ws);
    ws.last = -1;
    g64_podwatch_reset(&watchDir, 0x5EED0000u + (uint32_t)level);
    watchOn = 1;
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    for (wait = 0; wait < 6000 && in_game(0) && !G64PodOver(); wait++) {
        run(1);
        if (in_game(0) && G64PodPhase() == PHASE_RACE)
            raced++;
        if (wait == 150 && members < n)
            for (p = members; p < n; p++) {
                uint32_t none[16][2];
                memset(none, 0, sizeof none);
                player[p] = g64_iclient_new_with(e, boot, n, (1u << members) - 1, none, p, startLevel, WINDOW, DEADLINE,
                                                 player_send, &ids[p]);
            }
    }
    watchOn = 0;
    in_game(0);
    for (k = 0; k < 16 && G64PodResult(k, &r); k++) {
        pods++;
        bots += r.kind == 2;
        done += r.finished != 0;
    }
    for (p = 0; p < n; p++) {
        noPods &= in_game(p) && !G64PodState(p, &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]);
        parked &= in_game(p) && G64ForgeParked(p);
    }
    in_game(0);
    for (k = 0; k < G64_PODWATCH_SAFE; k++)
        shots += (watchDir.kinds >> k) & 1;
    for (k = 0; k < 16; k++)
        shown += (ws.pods >> k) & 1;
    printf("     %s: %d views, %d cuts, %d changes of the pod, %d pods shown, shots %x, %d views under a floor of the "
           "level\n", name, ws.views, watchDir.cuts, ws.changes, shown, (unsigned)watchDir.kinds, ws.underLevel);
    snprintf(text, sizeof text, "%s: %d pods, %d of them bots', %d finished; the race over after %d frames; no player "
             "has a pod, and every glove is parked", name, pods, bots, done, G64PodOver() ? raced : -1);
    check(pods == 16 && bots == 16 && done >= 12 && G64PodOver() && noPods && parked, text);
    snprintf(text, sizeof text, "%s: a view in every frame (%d), %d from under the road or inside a wall or an arch (0)",
             name, ws.views, ws.never);
    check(ws.views >= raced && raced > 0 && ws.never == 0, text);
    snprintf(text, sizeof text, "%s: %d views from under a floor of the level where the pod is in the open (0)", name,
             ws.underLevelOpen);
    check(ws.underLevelOpen == 0, text);
    snprintf(text, sizeof text, "%s: %d views that point away from the pod, %d from over 3,500 units, %d of a pod that "
             "waits to come back (0 each)", name, ws.away, ws.far, ws.hidden);
    check(ws.away == 0 && ws.far == 0 && ws.hidden == 0, text);
    snprintf(text, sizeof text, "%s: %d views with something between the camera and the pod, at most %d in a row "
             "(under 3%%, at most 9)", name, ws.blocked, ws.blockedLongest);
    check(ws.blocked * 100 < ws.views * 3 && ws.blockedLongest <= 9, text);
    snprintf(text, sizeof text, "%s: the director showed %d pods with %d kinds of shot (5 or more each)", name, shown,
             shots);
    check(shown >= 5 && shots >= 5, text);
    hashed(name, level, 1);
    clean(name);
    stop(e, rom, romSize);
    startLevel = TRAINING;
    stillPlayers = 0;
}

/* The track after a level's in the session's order, as the pack's script works it out (next_road). */
static int next_road(uint32_t seed, int level) {
    static const int roads[22] = {0, 1, 8, 9, 10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 26, 27, 30, 31, 32, 35, 36, 37};
    int order[22], k;
    uint32_t x = seed & 0x7FFFFFFFu;
    memcpy(order, roads, sizeof order);
    for (k = 22; k >= 2; k--) {
        int j, t;
        x = (x * 1103515245u + 12345u) & 0x7FFFFFFFu;
        j = (int)((x >> 8) % (uint32_t)k);
        t = order[k - 1], order[k - 1] = order[j], order[j] = t;
    }
    for (k = 0; k < 22; k++)
        if (order[k] == level)
            return order[(k + 1) % 22];
    return order[0];
}

/* The next race by itself (the option AUTO NEXT at 5 seconds): after each race's end the results show for 5
   seconds, then every player is in the next track of the session's order, and the next race starts. With picked 1, the
   players of the first race step to racers of their own in the select; in each later select they press A alone, and
   drive the same racers again. */
static void auto_next(Engine *e, const void *boot, int n, int mode, int picked, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, race, level = TRAINING, ok = 1, p, racer[2] = {-1, -1}, top;
    stillPlayers = 1;
    pickRound = picked;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        stillPlayers = pickRound = 0;
        return;
    }
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, 3);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 4, picked ? 0 : 1);
    g64_ihost_set_option(host, 8, 5);
    g64_ihost_set_option(host, 12, mode);
    g64_ihost_set_option(host, 14, 4);
    for (race = 0; race < 3 && ok; race++) {
        int over, due = 0, want = next_road(0x600D5EEDu, level), all = 1;
        for (wait = 0; wait < 3000 && !(in_game(0) && G64Level() == level && G64PodPhase() == PHASE_RACE); wait++)
            run(1);
        ok &= in_game(0) && G64Level() == level && G64PodPhase() == PHASE_RACE;
        if (picked && ok) {
            pickRound = 0;
            for (p = 0; p < 2 && race == 0; p++)
                racer[p] = G64PodTestRacer(p, &top);
            snprintf(text, sizeof text, "%s: race %d has the players' racers %d and %d", name, race + 1,
                     G64PodTestRacer(0, &top), G64PodTestRacer(1, &top));
            check(racer[0] == 2 && racer[1] == 0 && G64PodTestRacer(0, &top) == racer[0] &&
                      G64PodTestRacer(1, &top) == racer[1], text);
        }
        for (over = 0; over < 6000 && in_game(0) && G64PodPhase() != PHASE_DONE; over++)
            run(1);
        for (wait = 0; wait < 600 && in_game(0) && G64Level() == level; wait++) {
            due += !G64PodNextDue();
            run(1);
        }
        for (wait = 0; wait < 3000 && !(in_game(0) && G64Level() == want && G64PodPhase() == PHASE_RACE); wait++)
            run(1);
        run(40);
        for (p = 0; p < n; p++) {
            int in = in_game(p);
            if (getenv("POD_NEXT_TRACE"))
                printf("     machine %d: in a game %d, level %d, phase %d, after %d frames\n", p, in, in ? G64Level() : -1,
                       in ? G64PodPhase() : -1, wait);
            all &= in && G64Level() == want && G64PodPhase() == PHASE_RACE;
        }
        in_game(0);
        snprintf(text, sizeof text, "%s: race %d in level %d ends after %d frames; the next is due %d frames later "
                 "(100), and every machine races in level %d, the next in the session's order", name, race + 1, level,
                 over, due, want);
        check(ok && over < 6000 && due == 100 && all && want != level, text);
        ok &= all;
        level = want;
    }
    hashed(name, level, 1);
    clean(name);
    stop(e, rom, romSize);
    stillPlayers = pickRound = 0;
}

static void cheats_race(Engine *e, const void *boot, int n, int bots, int bits, int mirror, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, k, overAt, hot = 0, burned = 0, players = 0, playersDone = 0, size = 0;
    float worst[MAXP][2];
    PodRecord r;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        return;
    }
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, bots);
    g64_ihost_set_option(host, 2, 4);
    g64_ihost_set_option(host, 4, 1);
    g64_ihost_set_option(host, 14, bits);
    g64_ihost_set_option(host, 15, mirror);
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    for (k = 0; k < MAXP; k++)
        worst[k][0] = worst[k][1] = -1.0f;
    for (wait = 0; wait < 16000 && in_game(0) && !G64PodOver(); wait++) {
        run(1);
        if (!in_game(0))
            break;
        for (k = 0; k < n; k++) {
            float heat[2], wear[2];
            int fire = 0;
            if (G64PodEngines(k, heat, wear, &fire)) {
                hot += heat[0] > 0.0f || heat[1] > 0.0f;
                /* An engine's wear may go down (a repair), never up. */
                burned += fire != 0 || (worst[k][0] >= 0.0f && (wear[0] > worst[k][0] || wear[1] > worst[k][1]));
                worst[k][0] = wear[0], worst[k][1] = wear[1];
            }
        }
        if (wait == 200)
            size = G64PodTestCount(27);
        if (wait == 400 && mirror == 0 && bits == 0)
            mirrorHash[0] = G64PodHash();
        if (wait == 400 && mirror == 1 && bits == 0)
            mirrorHash[1] = G64PodHash();
    }
    in_game(0);
    overAt = G64PodOver() ? wait : -1;
    for (k = 0; k < 16 && G64PodResult(k, &r); k++)
        if (r.kind == 1)
            players++, playersDone += r.finished;
    snprintf(text, sizeof text, "%s: cheats %d, mirror %d, %d frames of autopilot, the race over after %d frames, %d of "
             "%d players finished", name, G64PodTestCount(24), G64PodTestCount(25), G64PodTestCount(26), overAt,
             playersDone, players);
    check(G64PodTestCount(24) == bits && G64PodTestCount(25) == mirror && overAt > 0 && players == n, text);
    check(G64PodTestCount(29) == 0, "no hidden bag outside the tournament");
    if (bits & 1) {
        snprintf(text, sizeof text, "%s: the players' engines: %d frames hurt or burning", name, burned);
        check(burned == 0, text);
    }
    if (bits & 2) {
        snprintf(text, sizeof text, "%s: the players' engines: %d frames hot", name, hot);
        check(hot == 0, text);
    }
    if (bits & 4) {
        float least = 1.0e9f;
        for (k = 0; k < n; k++)
            least = G64PodTestDistance(k) < least ? G64PodTestDistance(k) : least;
        snprintf(text, sizeof text, "%s: the autopilot drove each player at least %.0f", name, least);
        check(G64PodTestCount(26) > 0 && least > 6000.0f, text);
    } else {
        check(G64PodTestCount(26) == 0, "no autopilot without its cheat");
    }
    snprintf(text, sizeof text, "%s: the pilot's scale %d", name, size);
    check(size == ((bits & 8) ? 440 : 220), text);
    if (mirror && bits == 0) {
        snprintf(text, sizeof text, "%s: the race differs from the race without the mirror", name);
        check(mirrorHash[0] != 0 && mirrorHash[1] != 0 && mirrorHash[0] != mirrorHash[1], text);
    }
    hashed(name, TRAINING, 1);
    clean(name);
    stop(e, rom, romSize);
}

/* The racer select's camera: the pod of every player, through a whole swing of the camera. Nothing of the road or the
   level is between the camera and the pod, and the camera is in no wall. */
static void select_views(Engine *e, const void *boot, int n, int level, int reverse) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int wait, p, views = 0, bad = 0, kinds = 0;
    startLevel = level;
    pickRound = 1;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        pickRound = 0;
        return;
    }
    g64_ihost_set_option(host, 3, reverse);
    for (wait = 0; wait < 1200 && views < n * 240; wait++) {
        run(1);
        if (!in_game(0) || G64PodPhase() != PHASE_PICK || wait < 60)
            continue;
        for (p = 0; p < n; p++) {
            float eye[3], look[3];
            int sight;
            if (!G64PodView(p, eye, look))
                continue;
            views++;
            sight = G64PodSight(eye, look);
            bad += sight != 0;
            if (sight && getenv("POD_SELECT_TRACE"))
                printf("     level %d, player %d: %x\n", level, p, sight);
            kinds |= sight;
        }
    }
    snprintf(text, sizeof text, "the select in level %d%s: %d views of %d pods, %d with something in the way (%x)", level,
             reverse ? ", reversed" : "", views, n, bad, (unsigned)kinds);
    check(views >= n * 240 && bad == 0, text);
    stop(e, rom, romSize);
    startLevel = TRAINING;
    pickRound = 0;
}

/* Round 11: the hidden garib bag. n players, player 0 drives to it; the others stand still. */
static void bag_race(Engine *e, const void *boot, int n, int level, const char *name) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240];
    int wait, k, took = -1;
    float bag[3];
    PodRecord r;
    startLevel = level;
    if (!start(e, boot, n, "packs-extra/glod/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        return;
    }
    g64_ihost_set_option(host, 0, 1);
    g64_ihost_set_option(host, 1, 0);
    g64_ihost_set_option(host, 4, 1);
    g64_ihost_set_option(host, 9, 1);
    stillPlayers = 1;
    seekBag = 1;
    for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
        run(1);
    snprintf(text, sizeof text, "%s: the race has a hidden bag beside the line's point %d", name,
             G64PodTestBag(bag) - 1);
    check(G64PodTestBag(bag) > 0, text);
    for (wait = 0; wait < 3000 && in_game(0) && G64PodPhase() == PHASE_RACE; wait++) {
        run(1);
        in_game(0);
        if (G64PodTestCount(28) > 1) {
            took = wait;
            break;
        }
    }
    snprintf(text, sizeof text, "%s: player 0 took it after %d frames", name, took);
    check(took >= 0, text);
    for (k = 0; k < 16 && G64PodResult(k, &r); k++)
        if (r.kind == 1 && r.player == 0)
            break;
    check(k < 16 && r.bag == 1, "its result has the bag");
    for (k = 0; k < 16 && G64PodResult(k, &r); k++)
        if (r.kind == 1 && r.player == 1)
            break;
    check(n < 2 || (k < 16 && r.bag == 0), "a player who stood still has no bag");
    seekBag = 0;
    stillPlayers = 0;
    hashed(name, level, 1);
    clean(name);
    stop(e, rom, romSize);
    startLevel = TRAINING;
}

static void mode_off(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    startLevel = ATLANTIS1;
    if (!start(e, boot, 2, "packs/flood/script.lua")) {
        check(0, "the session starts");
        startLevel = TRAINING;
        return;
    }
    run(300);
    hashed("the mode off with another pack's script", ATLANTIS1, 0);
    check(in_game(0) && G64PodPhase() == PHASE_OFF && !G64ForgeParked(0), "the mode off: no race, no glove parked");
    stop(e, rom, romSize);
    startLevel = TRAINING;
}

/* Every track of the pack: one player and three bots at WIZARD, one lap. A bot finishes the track. */
static void tracks(Engine *e, const void *boot, int only, int reverse) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[240], row[256];
    int levels[64], n = 0, i, strips = 0, pushes = 0, bare = 0, hazards = 0, scorches = 0, knocks = 0, cuts = 0, taken = 0;
    int pilots = 0, gloves = 0, drawn = 0, bags = 0;
    FILE *f = fopen("packs-extra/glod/script.lua", "r");
    if (!f) {
        check(0, "the pack's script is read");
        return;
    }
    while (fgets(row, sizeof row, f) && n < 64) {
        int level;
        if (sscanf(row, "  [%d] = {", &level) == 1)
            levels[n++] = level;
    }
    fclose(f);
    snprintf(text, sizeof text, "the pack has %d tracks", n);
    check(n >= 20, text);
    stillPlayers = 1;
    for (i = 0; i < n; i++) {
        int wait, frames, k, done = 0, who, lap, place, fin, finished = 0;
        if (only >= 0 && levels[i] != only)
            continue;
        startLevel = levels[i];
        if (!start(e, boot, 1, "packs-extra/glod/script.lua")) {
            check(0, "the session starts");
            continue;
        }
        g64_ihost_set_option(host, 0, 1);
        g64_ihost_set_option(host, 1, 3);
        g64_ihost_set_option(host, 2, 4);
        g64_ihost_set_option(host, 3, reverse);
        g64_ihost_set_option(host, 9, 1);
        for (wait = 0; wait < 6000 && !(in_game(0) && G64PodPhase() == PHASE_RACE); wait++)
            run(1);
        for (frames = 0; frames < TRACK_FRAMES && !done && in_game(0) && G64PodPhase() == PHASE_RACE; frames++) {
            run(1);
            in_game(0);
            /* POD_FALLS=1 prints where each bot starts to wait for a respawn. */
            if (getenv("POD_FALLS")) {
                static int was[3];
                float x, y, z, fx, fz, sp;
                for (k = 0; k < 3; k++) {
                    int st = G64PodState(100 + k, &x, &y, &z, &fx, &fz, &sp);
                    if (st == 2 && was[k] != 2)
                        printf("fall %d %.0f %.0f %.0f\n", k, x, y, z);
                    was[k] = st;
                }
            }
            for (k = 0; k < 16; k++)
                if (G64PodRace(k, &who, &lap, &place, &fin) == 2 && fin)
                    done = 1;
        }
        in_game(0);
        for (k = 0; k < 16; k++)
            if (G64PodRace(k, &who, &lap, &place, &fin) == 2 && fin)
                finished++;
        snprintf(text, sizeof text,
                 "track %d%s: %d of 3 bots finished after %d frames, %d respawns, %d of bots, %d boost strips, %d "
                 "pushes, %d hazards, %d frames in a flame, %d barrier hits, %d shortcuts, %d taken",
                 levels[i], reverse ? " reversed" : "", finished, frames, G64PodTestCount(1), G64PodTestCount(8),
                 G64PodTestCount(9), G64PodTestCount(10), G64PodTestCount(11), G64PodTestCount(12),
                 G64PodTestCount(13), G64PodTestCount(14), G64PodTestCount(15));
        check(finished > 0, text);
        strips += G64PodTestCount(9);
        pushes += G64PodTestCount(10);
        bare += G64PodTestCount(9) == 0;
        hazards += G64PodTestCount(11);
        scorches += G64PodTestCount(12);
        knocks += G64PodTestCount(13);
        cuts += G64PodTestCount(14);
        bags += G64PodTestCount(29);
        taken += G64PodTestCount(15);
        {
            char name[9];
            int k;
            for (k = 0; k < 16; k++) {
                int m = G64PodTestPilot(k, name);
                pilots += m == 1, gloves += m == 0, drawn += m == 2;
            }
        }
        clean(text);
        stop(e, rom, romSize);
    }
    if (only < 0) {
        snprintf(text, sizeof text, "%d boost strips on the tracks, %d tracks without one, %d pushes", strips, bare,
                 pushes);
        check(strips > n && bare < n / 4 && pushes > n, text);
        snprintf(text, sizeof text, "%d hazards on the tracks, %d frames in a flame, %d barrier hits", hazards,
                 scorches, knocks);
        /* The bots steer round the jets, and a road leaves them the room: no frame in a flame is the usual count.
           The unit tests cover a pod in a flame. */
        check(hazards > n && knocks > 0, text);
        snprintf(text, sizeof text, "%d of %d tracks have a hidden bag", bags, n);
        check(bags >= n * 3 / 4, text);
        snprintf(text, sizeof text, "%d shortcuts on the tracks, %d taken", cuts, taken);
        /* A road has walls on both sides and no shortcut. */
        check(cuts == 0 && taken == 0, text);
        snprintf(text, sizeof text, "%d pilots with their racer's model at the finish, %d drawn, %d as gloves", pilots,
                 drawn, gloves);
        check(pilots > 0 && drawn > 0 && gloves > 0, text);
    }
    stillPlayers = 0;
    startLevel = TRAINING;
}

/* ---- The line tool */

static float tool_ground(void *ctx, float x, float z, float top, int *water) {
    (void)ctx;
    return G64PodProbe(x, z, top, water);
}

static int tool_wall(void *ctx, const float a[3], const float b[3]) {
    (void)ctx;
    return G64PodWallBetween(a, b);
}

static void tool_decks(void *ctx, const float *d, int count) {
    (void)ctx;
    G64SetPodDecks(d, count);
}

/* Each level's sky shape, for a level whose track is in the sky: the eight that have one each get their own. */
static int sky_shape(int level) {
    static const int levels[] = {19, 22, 24, 25, 33, 34, 37, 39};
    static const int shapes[] = {PL_SKY_TREFOIL, PL_SKY_EIGHT, PL_SKY_PEANUT, PL_SKY_SQUARE,
                                 PL_SKY_HILL,    PL_SKY_EGG,   PL_SKY_CUSHION, PL_SKY_OVAL};
    int k;
    for (k = 0; k < 8; k++)
        if (levels[k] == level)
            return shapes[k];
    return level % PL_SKY_SHAPES;
}

/* podrace ROM heights LEVEL SX SY SZ FILE: the level's highest floor at each place of FILE (a line "x z" each), at the
   scale. It prints "x z y water" for each, with y -1000000000 where the level has no floor. The road maker uses it to
   keep a road clear of the level (packs-extra/glod/make_roads.py). */
static int level_heights(Engine *e, const void *boot, int level, int sx, int sy, int sz, const char *places) {
    char file[64];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f, *in = fopen(places, "r");
    float x, z;
    int wait;
    if (!in) {
        printf("FAIL %s\n", places);
        return 1;
    }
    snprintf(file, sizeof file, "build/tests/podheights-%d.lua", level);
    f = fopen(file, "wb");
    if (!f) {
        printf("FAIL %s\n", file);
        fclose(in);
        return 1;
    }
    fprintf(f, "function on_frame()\n  local x, y, z = game.scale()\n"
               "  if x ~= %d or y ~= %d or z ~= %d then game.set_scale(%d, %d, %d) end\nend\n",
            sx, sy, sz, sx, sy, sz);
    fclose(f);
    startLevel = level;
    if (!start(e, boot, 1, file)) {
        printf("FAIL the session starts\n");
        fclose(in);
        return 1;
    }
    for (wait = 0; wait < 6000; wait++) {
        run(1);
        if (in_game(0) && G64Level() == level && G64ScaleGet(0) == sx && G64ScaleGet(1) == sy && G64ScaleGet(2) == sz)
            break;
    }
    run(40);
    in_game(0);
    if (G64Level() != level || G64ScaleGet(0) != sx) {
        printf("FAIL the level did not start at the scale\n");
        fclose(in);
        stop(e, rom, romSize);
        return 1;
    }
    while (fscanf(in, "%f %f", &x, &z) == 2) {
        int water = 0;
        float y = G64PodProbe(x, z, 30000.0f, &water);
        printf("%.0f %.0f %.0f %d\n", x, z, y, water);
    }
    fclose(in);
    stop(e, rom, romSize);
    return 0;
}

static int make_line(Engine *e, const void *boot, int level, int sx, int sy, int sz, int loop, int sky) {
    static float out[256][4], decks[PL_DECKS][7], cuts[PL_CUTS * 3];
    int nDecks = 0, nCuts = 0;
    char file[64];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    float start0[3], gates[64 * 3], ways[65 * 3], exitAt[3];
    int nGates, exit = 0, nWays = 0, used[64], i, k, points, wait;
    char err[200];
    PLWorld w;
    FILE *f;
    /* A file for each level: the tool may run for several levels at once. */
    snprintf(file, sizeof file, "build/tests/podline-%d.lua", level);
    f = fopen(file, "wb");
    if (!f) {
        printf("FAIL %s\n", file);
        return 1;
    }
    /* A script that asks for the scale and does nothing else. */
    fprintf(f, "function on_frame()\n  local x, y, z = game.scale()\n"
               "  if x ~= %d or y ~= %d or z ~= %d then game.set_scale(%d, %d, %d) end\nend\n",
            sx, sy, sz, sx, sy, sz);
    fclose(f);
    startLevel = level;
    if (!start(e, boot, 1, file)) {
        printf("FAIL the session starts\n");
        return 1;
    }
    for (wait = 0; wait < 6000; wait++) {
        run(1);
        if (in_game(0) && G64Level() == level && G64ScaleGet(0) == sx && G64ScaleGet(1) == sy && G64ScaleGet(2) == sz)
            break;
    }
    /* The glove lands at its start. */
    run(40);
    in_game(0);
    if (G64Level() != level || G64ScaleGet(0) != sx) {
        printf("FAIL the level did not start at the scale (level %d, scale %d %d %d)\n", G64Level(), G64ScaleGet(0), G64ScaleGet(1), G64ScaleGet(2));
        stop(e, rom, romSize);
        return 1;
    }
    nGates = G64PodMarks(start0, gates, 64, exitAt, &exit);
    /* The waypoints: the gates, nearest first, then the exit for a line to the end. */
    memset(used, 0, sizeof used);
    {
        float at[3];
        memcpy(at, start0, sizeof at);
        for (i = 0; i < nGates; i++) {
            int best = -1;
            float bestD = 1.0e30f;
            for (k = 0; k < nGates; k++) {
                float dx = gates[k * 3] - at[0], dz = gates[k * 3 + 2] - at[2];
                if (!used[k] && dx * dx + dz * dz < bestD)
                    bestD = dx * dx + dz * dz, best = k;
            }
            used[best] = 1;
            memcpy(&ways[nWays * 3], &gates[best * 3], sizeof(float) * 3);
            memcpy(at, &gates[best * 3], sizeof at);
            nWays++;
        }
    }
    if (!loop && exit)
        memcpy(&ways[nWays++ * 3], exitAt, sizeof(float) * 3);
    /* A lap finds its own way round the level's floor (podline.h). */
    if (loop)
        nWays = 0;
    w.ground = tool_ground;
    w.wall = tool_wall;
    w.decks = tool_decks;
    w.ctx = NULL;
    /* A sky track: a shape of decks over the level, from the glove's start. */
    points = 0;
    if (sky) {
        float center[3];
        center[0] = start0[0], center[1] = start0[1] + 200.0f, center[2] = start0[2];
        points = pl_sky(&w, center, sky_shape(level), 3000.0f, 800.0f, 120.0f, out, 256, decks, &nDecks);
        if (!points)
            snprintf(err, sizeof err, "no height without walls for a sky track");
        loop = 1;
    }
    /* A lap first tries far places with decks when the floor round the start is small; then the floor it reaches. */
    if (loop && !sky) {
        G64SetPodDecks(NULL, 0);
        points = pl_make(&w, start0, ways, nWays, loop, 1, 40.0f, 6000.0f, 120.0f, out, 256, decks, &nDecks, err,
                         sizeof err);
    }
    if (!points && !sky) {
        G64SetPodDecks(NULL, 0);
        points = pl_make(&w, start0, ways, nWays, loop, 0, 40.0f, 6000.0f, 120.0f, out, 256, decks, &nDecks, err,
                         sizeof err);
    }
    /* The shortcuts, while the level is in the game. */
    if (points)
        nCuts = pl_cuts(&w, out, points, loop, decks, &nDecks, cuts);
    stop(e, rom, romSize);
    startLevel = TRAINING;
    if (!points) {
        printf("FAIL level %d: %s (start %.0f %.0f %.0f, %d gates, exit %d)\n", level, err, start0[0], start0[1],
               start0[2], nGates, exit);
        return 1;
    }
    printf("LINES[%d] = {loop = %s, scale = {%d, %d, %d}, points = {", level, loop ? "true" : "false", sx, sy, sz);
    for (i = 0; i < points; i++)
        printf("%s%.0f, %.0f, %.0f, %.0f", i ? ", " : "", out[i][0], out[i][1], out[i][2], out[i][3]);
    printf("}, decks = {");
    for (i = 0; i < nDecks; i++)
        printf("%s%.0f, %.0f, %.0f, %.0f, %.0f, %.0f, %.0f", i ? ", " : "", decks[i][0], decks[i][1], decks[i][2],
               decks[i][3], decks[i][4], decks[i][5], decks[i][6]);
    printf("}, cuts = {");
    for (i = 0; i < nCuts; i++)
        printf("%s%.0f, %.0f, %.0f", i ? ", " : "", cuts[i * 3], cuts[i * 3 + 1], cuts[i * 3 + 2]);
    printf("}}\n");
    fprintf(stderr, "level %d: %d points, %d decks, %d shortcuts, %d gates, exit %d\n", level, points, nDecks, nCuts,
            nGates, exit);
    return 0;
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    int which = argc > 2 && strcmp(argv[2], "line") != 0 ? atoi(argv[2]) : 0;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (podrace ROM)\n");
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
    viewState = malloc(engine_state_size(e));
    if (!boot || !viewState) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, boot);
    viewEngine = e;
    /* podrace ROM models LEVEL: the names of the objects the level loads, and its actors' models, scales and types,
       for the pilots' choice. */
    if (argc > 3 && strcmp(argv[2], "models") == 0) {
        char name[9];
        int k, bank;
        startLevel = atoi(argv[3]);
        if (start(e, boot, 1, "packs/flood/script.lua")) {
            run(60);
            in_game(0);
            for (k = 0; G64PodTestModel(k, name, &bank); k++)
                printf("%d %d %s\n", startLevel, bank, name);
            {
                float sc, ty;
                for (k = 0; G64PodTestActor(k, name, &sc, &ty); k++)
                    printf("A %d %s %g %g\n", startLevel, name, sc, ty);
            }
        }
        return 0;
    }
    if (argc > 7 && strcmp(argv[2], "heights") == 0) {
        int r = level_heights(e, boot, atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), argv[7]);
        free(boot);
        free(viewState);
        engine_free(e);
        return r;
    }
    if (argc > 7 && strcmp(argv[2], "line") == 0) {
        int r = make_line(e, boot, atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), atoi(argv[6]),
                          strcmp(argv[7], "lap") == 0, strcmp(argv[7], "sky") == 0);
        free(boot);
        free(viewState);
        engine_free(e);
        return r;
    }
    if (!which || which == 1)
        race(e, boot, 2, 1200, "two players");
    if (!which || which == 2)
        race(e, boot, 16, 400, "sixteen players");
    if (!which || which == 3)
        mode_off(e, boot);
    if (!which || which == 6)
        pick(e, boot);
    if (!which || which == 7) {
        tournament(e, boot, 2, 3, "a tournament race with two players");
        tournament(e, boot, 16, 0, "a tournament race with sixteen players");
    }
    if (!which || which == 8) {
        mode_race(e, boot, 2, 5, 1, 2, "Garib Dash with two players");
        mode_race(e, boot, 16, 0, 1, 1, "Garib Dash with sixteen players");
        mode_race(e, boot, 2, 5, 2, 2, "Ball Run with two players");
        mode_race(e, boot, 2, 5, 3, 1, "Last Glove with two players");
        last_race(e, boot, 2, 2, 0, "Last Glove's duel of two players");
        last_race(e, boot, 2, 5, 1, "Last Glove with every player out");
    }
    if (!which || which == 9) {
        online(e, boot, 2, 2, 5, "online picks with two players");
        online(e, boot, 16, 16, 0, "online picks with sixteen players");
        online(e, boot, 4, 3, 13, "online picks and a late joiner on a full grid");
        full_grid(e, boot, "a late joiner on a full grid whose bots have finished");
    }
    if (!which || which == 10) {
        cheats_race(e, boot, 2, 3, 31, 0, "every cheat with two players");
        cheats_race(e, boot, 16, 0, 31, 0, "every cheat with sixteen players");
        cheats_race(e, boot, 2, 3, 0, 0, "no cheats and no mirror with two players");
        cheats_race(e, boot, 2, 3, 0, 1, "the mirror with two players");
        cheats_race(e, boot, 16, 0, 1, 1, "the mirror and engines that take no damage with sixteen players");
    }
    if (!which || which == 11) {
        bag_race(e, boot, 2, TRAINING, "the hidden bag with two players");
        bag_race(e, boot, 16, TRAINING, "the hidden bag with sixteen players");
    }
    if (!which || which == 12) {
        static const struct { int level; const char *name; } roads[] = {
            { TRAINING, "the practice road" }, { 0, "Hub 1's road" }, { 1, "Hub 2's road" },
            { 8, "the crystal cave's road" }, { 10, "Atlantis 1's road" },
            { 11, "Atlantis 2's road" }, { 12, "Atlantis 3's road" },
            { 15, "Carnival 1's road" }, { 16, "Carnival 2's road" }, { 17, "Carnival 3's road" },
            { 20, "Pirates 1's road" }, { 21, "Pirates 2's road" }, { 22, "Pirates 3's road" },
            { 25, "Prehistoric 1's road" }, { 26, "Prehistoric 2's road" }, { 27, "Prehistoric 3's road" },
            { 30, "Fear 1's road" }, { 31, "Fear 2's road" }, { 32, "Fear 3's road" },
            { 35, "Space 1's road" }, { 36, "Space 2's road" }, { 37, "Space 3's road" },
        };
        int only = argc > 3 ? atoi(argv[3]) : -1;
        unsigned i;
        for (i = 0; i < sizeof roads / sizeof roads[0]; i++)
            if (only < 0 || only == roads[i].level)
                road_race(e, boot, roads[i].level, roads[i].name);
    }
    if (!which || which == 13) {
        /* Watched races: one of three laps with two players and a late joiner, then a lap on every road. */
        static const int roads[22] = {TRAINING, 0, 1, 8, 10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 26, 27, 30, 31, 32,
                                      35, 36, 37};
        int only = argc > 3 ? atoi(argv[3]) : -1;
        unsigned i;
        if (only < 0)
            watch_race(e, boot, 3, 2, TRAINING, 3, "a watched race with two players and a late joiner");
        for (i = 0; i < 22; i++)
            if (only < 0 || only == roads[i]) {
                char name[64];
                snprintf(name, sizeof name, "a watched lap in level %d", roads[i]);
                watch_race(e, boot, 1, 1, roads[i], 1, name);
            }
    }
    if (!which || which == 14) {
        auto_next(e, boot, 2, 4, 0, "the next race by itself, watched");
        auto_next(e, boot, 2, 0, 0, "the next race by itself, driven");
        auto_next(e, boot, 2, 0, 1, "the next race with the same racers");
    }
    if (!which || which == 15) {
        static const int roads[3] = {TRAINING, 26, 31};
        int k;
        for (k = 0; k < (argc > 3 ? 2 : 6); k++)
            select_views(e, boot, 4, argc > 3 ? atoi(argv[3]) : roads[k / 2], k & 1);
    }
    if (!which || which == 4)
        tracks(e, boot, argc > 3 ? atoi(argv[3]) : -1, 0);
    if (!which || which == 5)
        tracks(e, boot, argc > 3 ? atoi(argv[3]) : -1, 1);
    free(boot);
    free(viewState);
    engine_free(e);
    printf("%s\n", failed ? "FAIL" : "ok: all passed");
    return failed;
}
