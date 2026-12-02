/* The Forge's edits with the real game (src/client/forge.h, weemitt's g64forge.h), with the ROM.
 *
 * A host and its players run in one process over a simulated network that delays and loses messages, as in
 * instances.c. Players 0 and 1 start in Pirates 3. The test:
 *   - player 1 goes into edit mode: their glove is far above the level in every machine's game, and player 0 plays on;
 *   - player 1 moves a static platform, a path platform, an enemy, a garib and a pick-up, and turns the static
 *     platform a quarter. Every machine has each object at the same place;
 *   - player 0 goes into edit mode and moves the static platform. Player 1's undo of their turn of it is refused;
 *   - player 1 undoes the next step, the pick-up's move: it is back at its first place, to the bit. A redo puts it
 *     at the moved place again;
 *   - both leave edit mode at a place: their gloves are there;
 *   - player 2 joins the running game. They run its log, with the edits in it;
 *   - no machine is told of a desync, and every hash check of the host matches.
 * A second run has a player alone: parked in the game's own variables, while a path platform keeps moving.
 * A third run is stage 2's: two players add an object of each kind from the palette, lock, delete, restore and
 * undo, a glove stands on an added platform, a third player joins late, and the Forge's own hash changes with
 * each kind of edit.
 * A fourth run is the saved level's: every level of the ROM, written without edits, comes back with the same bytes,
 * and each object's token in the file holds the object's place. Then Pirates 3 is edited, saved and played again
 * from the saved file: the objects are where the edits left them.
 *
 * Usage: forge ROM. Without a ROM file it prints that it was skipped and exits with 0. make forge runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/forge.h"
#include "../../src/client/forgegame.h"
#include "../../src/client/forgelev.h"
#include "../../src/client/instances.h"
#include "../../src/client/levcheck.h"
#include "../../src/client/pack.h"
#include "../../src/client/packrom.h"

int G64PlayerPosition(int player, float *x, float *y, float *z);
int G64LevelUnplayable(void);

/* A level with every kind of object: enum Level's PIRATES3 (weemitt/include/enums.h). */
enum { LEVEL = 22 };

#define PLAYERS 3
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define MAX_OBJECTS 2048

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 97531;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static g64_forge_client forge[PLAYERS];
static int editing[PLAYERS];
static int ids[PLAYERS];
static int failed;
static G64ForgeObject objects[MAX_OBJECTS];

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

static void on_ack(void *user, const g64_forge_ack *a) { g64_forge_client_ack(&forge[*(int *)user], a); }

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

/* A player's controller: A presses at first, then a walk that changes every 40 frames. A player in edit mode sends
   an input at rest, as netplay.c does. */
static rb_input controller(int p, uint32_t f) {
    static const signed char dirs[4][2] = {{0, 60}, {60, 0}, {0, -60}, {-60, 0}};
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (editing[p])
        return in;
    if (f < 200) {
        in.buttons = f % 30 == 0 ? 0x8000 : 0;
    } else {
        in.x = dirs[(f / 40 + (uint32_t)p) % 4][0];
        in.y = dirs[(f / 40 + (uint32_t)p) % 4][1];
    }
    return in;
}

/* One frame of every machine. */
static void frame(void) {
    int p;
    deliver();
    g64_ihost_tick(host);
    for (p = 0; p < PLAYERS; p++) {
        uint8_t m[G64_FORGE_MSG_MAX];
        size_t n;
        if (!player[p])
            continue;
        if (!g64_iclient_moving(player[p]) && g64_iclient_game(player[p])) {
            n = g64_forge_client_tick(&forge[p], (uint8_t)g64_iclient_instance(player[p]), m);
            if (n)
                g64_iclient_forge_send(player[p], m, n);
        }
        g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
    }
    now++;
}

static void run(int frames) {
    while (frames-- > 0)
        frame();
}

/* Runs until player p's edits are all answered, then until every machine has confirmed those frames. */
static int settle(int p) {
    int n;
    for (n = 0; n < 400 && g64_forge_client_busy(&forge[p]); n++)
        frame();
    run(30);
    return n < 400;
}

static int find(int p, uint16_t ref, G64ForgeObject *o) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return G64ForgeFind(ref, o);
}

static int parked(int in, int who, float pos[3]) {
    rb_engine_game *g = g64_iclient_game(player[in]);
    if (!g)
        return -1;
    rb_engine_game_enter(g);
    G64PlayerPosition(who, &pos[0], &pos[1], &pos[2]);
    return G64ForgeParked(who);
}

/* 1 when every machine of players 0 .. n - 1 has the object's anchor at the place, to the bit. */
static int all_at(int n, uint16_t ref, const float at[3]) {
    int p, ok = 1;
    for (p = 0; p < n; p++) {
        G64ForgeObject o;
        ok &= find(p, ref, &o) && memcmp(o.anchor, at, sizeof o.anchor) == 0;
    }
    return ok;
}

/* The first object of player p's game with all of the flags want, none of the flags lack, and the kind. */
static int pick(int p, int kind, int want, int lack, G64ForgeObject *out) {
    rb_engine_game *g = g64_iclient_game(player[p]);
    int n, i;
    rb_engine_game_enter(g);
    n = G64ForgeObjects(objects, MAX_OBJECTS);
    for (i = 0; i < n; i++)
        if (objects[i].kind == kind && (objects[i].flags & want) == want && !(objects[i].flags & lack)) {
            *out = objects[i];
            return 1;
        }
    return 0;
}

static int enter_edit(int p) {
    int tries;
    for (tries = 0; tries < 10; tries++) {
        forge[p].enterResult = -1;
        g64_forge_client_enter(&forge[p]);
        settle(p);
        if (forge[p].enterResult == G64_FORGE_DONE) {
            editing[p] = 1;
            return 1;
        }
        run(50);
    }
    return 0;
}

static void start(Engine *e, const void *boot, int players, unsigned members, int level) {
    uint32_t none[16][2];
    int p;
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    host = g64_ihost_new_with(e, boot, players, members, none, level, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        editing[p] = 0;
        g64_forge_client_reset(&forge[p]);
        player[p] = NULL;
        if (p < players && (members >> p) & 1) {
            player[p] = g64_iclient_new_with(e, boot, players, members, none, p, level, WINDOW, DEADLINE, player_send,
                                             &ids[p]);
            g64_iclient_on_forge_ack(player[p], on_ack, &ids[p]);
        }
    }
}

static void stop(void) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
}

static void two_players(Engine *e, const void *boot) {
    static const char *const kinds[5] = {"static platform", "path platform", "living enemy", "garib", "pick-up"};
    G64ForgeObject obj[5], o;
    float to[5][3], pos[3], back[3];
    char what[240];
    int have[5], i, p, k;
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    start(e, boot, PLAYERS, 3u, LEVEL);
    check(host && player[0] && player[1], "two players start in Pirates 3");
    if (!host || !player[0] || !player[1])
        return;
    run(300);
    check(enter_edit(1), "player 1 goes into edit mode");
    {
        int ok = 1;
        for (p = 0; p < 2; p++) {
            ok &= parked(p, 1, pos) == 1 && pos[1] > G64_FORGE_PARK_LIFT / 2;
            ok &= parked(p, 0, pos) == 0 && pos[1] < G64_FORGE_PARK_LIFT / 2;
        }
        check(ok, "in both games player 1's glove is far above the level, and player 0's is in play");
    }
    have[0] = pick(1, G64_FORGE_PLATFORM, G64_FORGE_MOVABLE | G64_FORGE_TURNABLE | G64_FORGE_STATIC, G64_FORGE_PATH,
                   &obj[0]);
    have[1] = pick(1, G64_FORGE_PLATFORM, G64_FORGE_MOVABLE | G64_FORGE_PATH, 0, &obj[1]);
    have[2] = pick(1, G64_FORGE_ENEMY, G64_FORGE_MOVABLE, 0, &obj[2]);
    have[3] = pick(1, G64_FORGE_GARIB, G64_FORGE_MOVABLE, 0, &obj[3]);
    have[4] = pick(1, G64_FORGE_PICKUP, G64_FORGE_MOVABLE, 0, &obj[4]);
    for (i = 0; i < 5; i++) {
        snprintf(what, sizeof what, "the level has a %s", kinds[i]);
        check(have[i], what);
        if (!have[i])
            goto done;
    }
    /* A move that isn't from edit mode does nothing: player 0 still plays. */
    {
        float there[3] = {obj[0].anchor[0] + 5, obj[0].anchor[1], obj[0].anchor[2]};
        g64_forge_client_edit(&forge[0], G64_FORGE_MOVE, obj[0].ref, obj[0].anchor, there);
        g64_forge_client_close(&forge[0]);
        settle(0);
        check(all_at(2, obj[0].ref, obj[0].anchor) && forge[0].undoCount == 0,
              "a move from a player who isn't in edit mode changes nothing");
    }
    for (i = 0; i < 5; i++) {
        for (k = 0; k < 3; k++)
            to[i][k] = obj[i].anchor[k] + (k == 0 ? 50.0f : k == 1 ? 20.0f : -30.0f);
        /* A drag: three moves of one step, the last at the place. */
        for (k = 2; k >= 0; k--) {
            float mid[3] = {to[i][0] - 3.0f * k, to[i][1], to[i][2]};
            g64_forge_client_edit(&forge[1], G64_FORGE_MOVE, obj[i].ref, obj[i].anchor, mid);
            run(2);
        }
        g64_forge_client_close(&forge[1]);
        settle(1);
        snprintf(what, sizeof what, "the %s moved from %.1f %.1f %.1f to %.1f %.1f %.1f in both games", kinds[i],
                 obj[i].anchor[0], obj[i].anchor[1], obj[i].anchor[2], to[i][0], to[i][1], to[i][2]);
        check(all_at(2, obj[i].ref, to[i]), what);
    }
    check(forge[1].undoCount == 5, "player 1's history has one step for each drag");
    {
        /* A quarter turn of the static platform, from the turn it has. */
        float before[3] = {obj[0].qy, obj[0].qw, 0}, after[3], half = 0.78539816f;
        float sy = sinf(half), cy = cosf(half);
        int ok = 1;
        after[0] = before[1] * sy + before[0] * cy;
        after[1] = before[1] * cy - before[0] * sy;
        after[2] = 0;
        g64_forge_client_edit(&forge[1], G64_FORGE_TURN, obj[0].ref, before, after);
        g64_forge_client_close(&forge[1]);
        settle(1);
        for (p = 0; p < 2; p++)
            ok &= find(p, obj[0].ref, &o) && o.qy == after[0] && o.qw == after[1];
        check(ok && forge[1].undoCount == 6, "the static platform turned a quarter in both games");
    }
    /* Player 0 changes the static platform: player 1's turn of it can't be undone any more. */
    check(enter_edit(0), "player 0 goes into edit mode");
    {
        float there[3] = {to[0][0], to[0][1] + 40.0f, to[0][2]};
        g64_forge_client_edit(&forge[0], G64_FORGE_MOVE, obj[0].ref, to[0], there);
        g64_forge_client_close(&forge[0]);
        settle(0);
        check(all_at(2, obj[0].ref, there), "player 0 moved the static platform");
        forge[1].undoResult = -1;
        check(g64_forge_client_undo(&forge[1]), "player 1 asks to undo their turn of it");
        settle(1);
        snprintf(what, sizeof what, "the undo is refused: the object was changed since (result %d)",
                 forge[1].undoResult);
        check(forge[1].undoResult == G64_FORGE_CHANGED && all_at(2, obj[0].ref, there) && forge[1].undoCount == 5,
              what);
    }
    forge[1].undoResult = -1;
    g64_forge_client_undo(&forge[1]);
    settle(1);
    check(forge[1].undoResult == G64_FORGE_DONE && all_at(2, obj[4].ref, obj[4].anchor) && forge[1].redoCount == 1,
          "player 1's undo puts the pick-up back where it was, to the bit");
    forge[1].undoResult = -1;
    g64_forge_client_redo(&forge[1]);
    settle(1);
    check(forge[1].undoResult == G64_FORGE_DONE && all_at(2, obj[4].ref, to[4]) && forge[1].undoCount == 5,
          "player 1's redo moves it again");
    /* An undo of the path platform: its first path point is back. */
    forge[1].undoResult = -1;
    g64_forge_client_undo(&forge[1]); /* the pick-up again */
    settle(1);
    g64_forge_client_undo(&forge[1]); /* the garib */
    settle(1);
    g64_forge_client_undo(&forge[1]); /* the enemy */
    settle(1);
    g64_forge_client_undo(&forge[1]); /* the path platform */
    settle(1);
    check(all_at(2, obj[1].ref, obj[1].anchor) && all_at(2, obj[2].ref, obj[2].anchor),
          "four undos put the path platform's first point and the enemy's home back, to the bit");
    /* Both drag at once, each their own object, a new place every frame: every edit is answered, and each object
       ends where its player put it. */
    {
        float a0[3], a1[3], b0[3], b1[3];
        memcpy(a0, obj[3].anchor, sizeof a0);
        memcpy(b0, obj[4].anchor, sizeof b0);
        for (i = 1; i <= 60; i++) {
            a1[0] = a0[0] + (float)i, a1[1] = a0[1], a1[2] = a0[2] + (float)i * 0.5f;
            b1[0] = b0[0], b1[1] = b0[1] + (float)i * 0.25f, b1[2] = b0[2] - (float)i;
            g64_forge_client_edit(&forge[0], G64_FORGE_MOVE, obj[3].ref, a0, a1);
            g64_forge_client_edit(&forge[1], G64_FORGE_MOVE, obj[4].ref, b0, b1);
            frame();
        }
        g64_forge_client_close(&forge[0]);
        g64_forge_client_close(&forge[1]);
        k = settle(0) & settle(1);
        check(k && !g64_forge_client_busy(&forge[0]) && !g64_forge_client_busy(&forge[1]) &&
                  all_at(2, obj[3].ref, a1) && all_at(2, obj[4].ref, b1),
              "both players drag at once: every edit is answered, and both objects are where they were put");
    }
    /* Both come back into play at a place: the first glove's place at the level's start. */
    parked(0, 0, back);
    back[1] -= G64_FORGE_PARK_LIFT;
    for (p = 0; p < 2; p++) {
        float at[3] = {back[0] + 30.0f * p, back[1] + 40.0f, back[2]};
        forge[p].leaveResult = -1;
        g64_forge_client_leave(&forge[p], at);
        for (i = 0; i < 400 && g64_forge_client_busy(&forge[p]); i++)
            frame();
        editing[p] = 0;
        run(3);
        k = parked(0, p, pos);
        snprintf(what, sizeof what, "player %d is back in play near %.0f %.0f %.0f: at %.0f %.0f %.0f", p, at[0], at[1],
                 at[2], pos[0], pos[1], pos[2]);
        check(forge[p].leaveResult == G64_FORGE_DONE && k == 0 && fabsf(pos[0] - at[0]) < 80 &&
                  fabsf(pos[1] - at[1]) < 200 && fabsf(pos[2] - at[2]) < 80,
              what);
    }
    /* The player in the game's own variables edits again: the other player's glove still walks. */
    check(enter_edit(0), "player 0 goes into edit mode again");
    {
        float from[3], at[3], far = 0.0f;
        parked(0, 1, from);
        for (i = 0; i < 8; i++) {
            float dx, dz;
            run(20);
            k = parked(0, 1, at);
            dx = at[0] - from[0], dz = at[2] - from[2];
            if (dx * dx + dz * dz > far)
                far = dx * dx + dz * dz;
        }
        snprintf(what, sizeof what, "player 1 walks while player 0 edits: up to %.0f units from where they stood",
                 sqrtf(far));
        check(k == 0 && far > 30.0f * 30.0f && parked(0, 0, at) == 1, what);
        /* A third player joins while player 0 edits: they run the log, with every edit in it. */
        player[2] = g64_iclient_new_with(e, boot, PLAYERS, 3u, none, 2, LEVEL, WINDOW, DEADLINE, player_send, &ids[2]);
        check(player[2] != NULL, "player 2 joins the running game while player 0 edits");
        if (!player[2])
            goto done;
        g64_iclient_on_forge_ack(player[2], on_ack, &ids[2]);
        run(600);
        {
            float p2[3], p0[3];
            int in2 = parked(2, 2, p2), in0 = parked(2, 0, p0);
            snprintf(what, sizeof what,
                     "in player 2's game their own glove is in play at height %.0f, and player 0's is parked", p2[1]);
            check(g64_iclient_game(player[2]) && !g64_iclient_moving(player[2]) && in2 == 0 && in0 == 1 &&
                      fabsf(p2[1]) < 10000.0f && p0[1] > 500000.0f,
                  what);
        }
        /* Player 0 comes back over the static platform, which was moved and turned: its faces hold the glove. */
        {
            G64ForgeObject o;
            float y1, y2;
            find(0, obj[0].ref, &o);
            at[0] = o.draw[0], at[1] = o.draw[1] + 80.0f, at[2] = o.draw[2];
            forge[0].leaveResult = -1;
            g64_forge_client_leave(&forge[0], at);
            for (i = 0; i < 400 && g64_forge_client_busy(&forge[0]); i++)
                frame();
            check(forge[0].leaveResult == G64_FORGE_DONE && parked(0, 0, from) == 0, "player 0 is back in play again");
            /* Their stick stays at rest while they are there. */
            y1 = 1e9f, y2 = -1e9f;
            for (i = 0; i < 30; i++) {
                run(10);
                parked(0, 0, from);
                if (from[1] < y1)
                    y1 = from[1];
                if (from[1] > y2)
                    y2 = from[1];
            }
            /* Pirates 3's first static platform is springy: a glove on it bounces and never comes to rest. */
            snprintf(what, sizeof what,
                     "the moved and turned platform at height %.0f holds player 0's glove: between %.0f and %.0f",
                     o.draw[1], y1, y2);
            check(y1 > o.draw[1] && y2 < o.draw[1] + 200.0f && fabsf(from[0] - at[0]) < 5.0f &&
                      fabsf(from[2] - at[2]) < 5.0f,
                  what);
            editing[0] = 0;
        }
    }
    run(100);
    {
        G64ForgeObject a, b;
        int same = find(0, obj[0].ref, &a) && find(2, obj[0].ref, &b) && memcmp(&a, &b, sizeof a) == 0;
        check(same && g64_iclient_game(player[2]) && !g64_iclient_moving(player[2]),
              "player 2's game has the static platform where the edits left it");
    }
    for (p = 0; p < PLAYERS; p++) {
        snprintf(what, sizeof what, "player %d: %u frames confirmed, %u desyncs", p, g64_iclient_confirmed(player[p]),
                 g64_iclient_desyncs(player[p]));
        check(g64_iclient_desyncs(player[p]) == 0 && g64_iclient_confirmed(player[p]) > 200, what);
    }
    snprintf(what, sizeof what, "%u hash checks, %u mismatches", g64_ihost_hash_matches(host),
             g64_ihost_hash_mismatches(host));
    check(g64_ihost_hash_matches(host) > 50 && g64_ihost_hash_mismatches(host) == 0, what);
done:
    stop();
}

static void alone(Engine *e, const void *boot) {
    G64ForgeObject o;
    float pos[3], at[3];
    char what[200];
    int i, moved = 0;
    start(e, boot, 1, 1u, LEVEL);
    check(host && player[0], "a player alone starts in Pirates 3");
    if (!host || !player[0])
        return;
    run(300);
    parked(0, 0, at);
    check(enter_edit(0), "the player alone goes into edit mode");
    check(parked(0, 0, pos) == 1 && pos[1] > G64_FORGE_PARK_LIFT / 2, "their glove is far above the level");
    {
        /* Every path platform's place now, and after 300 frames. */
        static G64ForgeObject then[MAX_OBJECTS];
        int n;
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n = G64ForgeObjects(then, MAX_OBJECTS);
        run(300);
        for (i = 0; i < n; i++)
            if ((then[i].flags & G64_FORGE_PATH) && find(0, then[i].ref, &o) &&
                memcmp(o.draw, then[i].draw, sizeof o.draw) != 0)
                moved++;
        snprintf(what, sizeof what, "%d path platforms keep moving while the only player edits", moved);
        check(moved > 0, what);
    }
    forge[0].leaveResult = -1;
    g64_forge_client_leave(&forge[0], at);
    settle(0);
    editing[0] = 0;
    i = parked(0, 0, pos);
    snprintf(what, sizeof what, "the player is back in play: at %.0f %.0f %.0f", pos[0], pos[1], pos[2]);
    check(forge[0].leaveResult == G64_FORGE_DONE && i == 0 && pos[1] < G64_FORGE_PARK_LIFT / 2, what);
    run(200);
    snprintf(what, sizeof what, "alone: %u desyncs, %u hash checks, %u mismatches", g64_iclient_desyncs(player[0]),
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host));
    check(g64_iclient_desyncs(player[0]) == 0 && g64_ihost_hash_matches(host) > 20 &&
              g64_ihost_hash_mismatches(host) == 0,
          what);
    stop();
}

/* 1 when the object is among those an edit may pick, in player p's game. */
static int listed(int p, uint16_t ref) {
    rb_engine_game *g = g64_iclient_game(player[p]);
    int n, i;
    rb_engine_game_enter(g);
    n = G64ForgeObjects(objects, MAX_OBJECTS);
    for (i = 0; i < n; i++)
        if (objects[i].ref == ref)
            return 1;
    return 0;
}

/* Player p's edit, sent and answered. Returns the result. */
static int edit_result(int p) {
    settle(p);
    return forge[p].editResult;
}

/* 1 when both games have the object in the same state, with all bits of want and none of lack. */
static int both_state(uint16_t ref, int want, int lack) {
    G64ForgeObject a, b;
    return find(0, ref, &a) && find(1, ref, &b) && memcmp(&a, &b, sizeof a) == 0 && (a.state & want) == want &&
           !(a.state & lack);
}

static void adds_and_deletes(Engine *e, const void *boot) {
    static const char *const kinds[4] = {"platform", "enemy", "garib", "pick-up"};
    static G64ForgeChoice choices[4096];
    G64ForgeObject base, garib, o;
    uint16_t added[4], what[4];
    float at[4][3], pos[3];
    char text[260];
    int k, i, n, p, ok;
    uint32_t none[16][2];
    unsigned h0, h1;
    memset(none, 0, sizeof none);
    start(e, boot, PLAYERS, 3u, LEVEL);
    check(host && player[0] && player[1], "stage 2: two players start in Pirates 3");
    if (!host || !player[0] || !player[1])
        return;
    run(300);
    rb_engine_game_enter(g64_iclient_game(player[1]));
    h0 = G64ForgeHash();
    check(h0 == 0, "the Forge's hash is 0 before any edit");
    check(enter_edit(1), "player 1 goes into edit mode");
    rb_engine_game_enter(g64_iclient_game(player[1]));
    h1 = G64ForgeHash();
    check(h1 != 0, "the Forge's hash is not 0 once a player is parked");
    if (!pick(1, G64_FORGE_PLATFORM, G64_FORGE_MOVABLE | G64_FORGE_STATIC, G64_FORGE_PATH, &base) ||
        !pick(1, G64_FORGE_GARIB, G64_FORGE_MOVABLE | G64_FORGE_DELETABLE, 0, &garib)) {
        check(0, "the level has a static platform and a garib");
        goto done;
    }
    /* The palette: what the level's banks hold. */
    rb_engine_game_enter(g64_iclient_game(player[1]));
    for (k = 0; k < 4; k++) {
        int fits = 0;
        n = G64ForgePalette(k, choices, 4096);
        what[k] = 0xFFFF;
        for (i = 0; i < n; i++) {
            fits += choices[i].fits;
            /* The static platform's own model as the new platform; the first choice that fits of the others. */
            if (choices[i].fits && (what[k] == 0xFFFF || (k == G64_FORGE_PLATFORM && choices[i].what == base.what)))
                what[k] = choices[i].what;
        }
        snprintf(text, sizeof text, "the palette offers %d %s choices, %d of which fit", n, kinds[k], fits);
        check(n > 0 && fits > 0 && what[k] != 0xFFFF, text);
        if (what[k] == 0xFFFF)
            goto done;
    }
    /* An add from a player who isn't in edit mode, and adds of things the game doesn't have. */
    {
        float there[3] = {base.anchor[0], base.anchor[1] + 100.0f, base.anchor[2]};
        int before, after;
        rb_engine_game_enter(g64_iclient_game(player[1]));
        before = G64ForgeAll(objects, MAX_OBJECTS);
        forge[0].editResult = -1;
        g64_forge_client_add(&forge[0], what[0], there);
        ok = edit_result(0) == G64_FORGE_REFUSED && forge[0].undoCount == 0;
        forge[1].editResult = -1;
        g64_forge_client_add(&forge[1], G64_FORGE_WHAT(G64_FORGE_PLATFORM, 0xFFE), there);
        ok &= edit_result(1) == G64_FORGE_NOTHING;
        forge[1].editResult = -1;
        g64_forge_client_add(&forge[1], G64_FORGE_WHAT(G64_FORGE_ENEMY, 200), there);
        ok &= edit_result(1) == G64_FORGE_NOTHING;
        forge[1].editResult = -1;
        g64_forge_client_add(&forge[1], G64_FORGE_WHAT(G64_FORGE_PICKUP, 7), there);
        ok &= edit_result(1) == G64_FORGE_NOTHING && forge[1].undoCount == 0;
        rb_engine_game_enter(g64_iclient_game(player[1]));
        after = G64ForgeAll(objects, MAX_OBJECTS);
        snprintf(text, sizeof text,
                 "an add from play is refused, and adds of what the game lacks do nothing: %d objects before, %d after",
                 before, after);
        check(ok && before == after, text);
    }
    /* One of each kind. */
    for (k = 0; k < 4; k++) {
        at[k][0] = base.anchor[0] + 120.0f * (float)(k + 1);
        at[k][1] = base.anchor[1] + 60.0f;
        at[k][2] = base.anchor[2] + 40.0f;
        forge[1].editResult = -1;
        g64_forge_client_add(&forge[1], what[k], at[k]);
        ok = edit_result(1) == G64_FORGE_DONE && forge[1].editOp == G64_FORGE_ADD;
        added[k] = forge[1].editRef;
        ok &= (added[k] >> 12) == k && both_state(added[k], G64_FORGE_ADDED, G64_FORGE_DELETED) &&
              find(0, added[k], &o) && memcmp(o.anchor, at[k], sizeof o.anchor) == 0 && o.what == what[k] &&
              o.fileAt == 0 && listed(0, added[k]) && listed(1, added[k]);
        snprintf(text, sizeof text, "player 1 adds a %s (%s): ref %04x at %.0f %.0f %.0f in both games", kinds[k],
                 o.name[0] ? o.name : "-", added[k], o.anchor[0], o.anchor[1], o.anchor[2]);
        check(ok, text);
        if (!ok)
            goto done;
    }
    check(forge[1].undoCount == 4, "player 1's history has a step for each add");
    /* The added platform moves and turns as the level's own do. */
    {
        float to[3] = {at[0][0], at[0][1] + 25.0f, at[0][2] - 60.0f}, q0[3] = {0, 1, 0};
        float q1[3] = {0.70710678f, 0.70710678f, 0};
        g64_forge_client_edit(&forge[1], G64_FORGE_MOVE, added[0], at[0], to);
        g64_forge_client_close(&forge[1]);
        settle(1);
        g64_forge_client_edit(&forge[1], G64_FORGE_TURN, added[0], q0, q1);
        g64_forge_client_close(&forge[1]);
        settle(1);
        ok = all_at(2, added[0], to) && find(0, added[0], &o) && o.qy == q1[0] && o.qw == q1[1] &&
             both_state(added[0], G64_FORGE_ADDED | G64_FORGE_EDITED, 0);
        check(ok, "the added platform moved and turned a quarter in both games");
        memcpy(at[0], to, sizeof to);
    }
    /* Locks: player 0 locks the added platform. Nobody changes it until player 1 unlocks it. */
    check(enter_edit(0), "player 0 goes into edit mode");
    {
        float to[3] = {at[0][0] + 10.0f, at[0][1], at[0][2]};
        forge[0].editResult = -1;
        g64_forge_client_lock(&forge[0], added[0], 1);
        ok = edit_result(0) == G64_FORGE_DONE && both_state(added[0], G64_FORGE_LOCKED, 0);
        check(ok, "player 0 locks the added platform: it is locked in both games");
        g64_forge_client_edit(&forge[1], G64_FORGE_MOVE, added[0], at[0], to);
        g64_forge_client_close(&forge[1]);
        settle(1);
        forge[1].editResult = -1;
        g64_forge_client_delete(&forge[1], added[0]);
        ok = edit_result(1) == G64_FORGE_NOTHING && all_at(2, added[0], at[0]) && listed(0, added[0]) &&
             forge[1].undoCount == 6;
        g64_forge_client_edit(&forge[0], G64_FORGE_MOVE, added[0], at[0], to);
        g64_forge_client_close(&forge[0]);
        settle(0);
        ok &= all_at(2, added[0], at[0]) && forge[0].undoCount == 0;
        check(ok, "a locked platform is not moved or deleted, by the other player or by the one who locked it");
        forge[0].editResult = -1;
        g64_forge_client_lock(&forge[0], added[0], 1);
        check(edit_result(0) == G64_FORGE_NOTHING, "a second lock of it does nothing");
        forge[1].editResult = -1;
        g64_forge_client_lock(&forge[1], added[0], 0);
        ok = edit_result(1) == G64_FORGE_DONE && both_state(added[0], 0, G64_FORGE_LOCKED);
        g64_forge_client_edit(&forge[1], G64_FORGE_MOVE, added[0], at[0], to);
        g64_forge_client_close(&forge[1]);
        settle(1);
        ok &= all_at(2, added[0], to);
        check(ok, "player 1 unlocks it and moves it");
        memcpy(at[0], to, sizeof to);
    }
    /* Deleting one of the level's own garibs, and its undo and redo. */
    {
        forge[1].editResult = -1;
        g64_forge_client_delete(&forge[1], garib.ref);
        ok = edit_result(1) == G64_FORGE_DONE && both_state(garib.ref, G64_FORGE_DELETED, 0) &&
             !listed(0, garib.ref) && !listed(1, garib.ref);
        check(ok, "player 1 deletes one of the level's garibs: it is gone from both games");
        forge[1].editResult = -1;
        g64_forge_client_delete(&forge[1], garib.ref);
        check(edit_result(1) == G64_FORGE_NOTHING, "a deleted garib is not deleted twice");
        forge[1].undoResult = -1;
        ok = g64_forge_client_undo(&forge[1]);
        settle(1);
        ok &= forge[1].undoResult == G64_FORGE_DONE && both_state(garib.ref, 0, G64_FORGE_DELETED) &&
              listed(0, garib.ref) && all_at(2, garib.ref, garib.anchor);
        check(ok, "the undo brings the same garib back at its place");
        forge[1].undoResult = -1;
        ok = g64_forge_client_redo(&forge[1]);
        settle(1);
        ok &= forge[1].undoResult == G64_FORGE_DONE && both_state(garib.ref, G64_FORGE_DELETED, 0);
        check(ok, "the redo deletes it again");
    }
    /* Each added object is deleted and restored: the undo of a delete brings the same ref back. */
    for (k = 1; k < 4; k++) {
        forge[0].editResult = -1;
        g64_forge_client_delete(&forge[0], added[k]);
        ok = edit_result(0) == G64_FORGE_DONE && both_state(added[k], G64_FORGE_DELETED | G64_FORGE_ADDED, 0) &&
             !listed(1, added[k]);
        forge[0].undoResult = -1;
        ok &= g64_forge_client_undo(&forge[0]);
        settle(0);
        ok &= forge[0].undoResult == G64_FORGE_DONE && both_state(added[k], G64_FORGE_ADDED, G64_FORGE_DELETED) &&
              listed(1, added[k]);
        snprintf(text, sizeof text, "player 0 deletes the added %s and undoes it: it is back in both games", kinds[k]);
        check(ok, text);
    }
    /* Player 0 has changed the added enemy, garib and pick-up since: player 1's undos of those adds are refused.
       Player 1's history, newest first: the garib's delete, the platform's last move, its refused... */
    {
        int refusedCount = 0, undone = 0;
        for (i = 0; i < 12 && forge[1].undoCount > 0; i++) {
            forge[1].undoResult = -1;
            if (!g64_forge_client_undo(&forge[1]))
                break;
            settle(1);
            if (forge[1].undoResult == G64_FORGE_CHANGED)
                refusedCount++;
            else if (forge[1].undoResult == G64_FORGE_DONE)
                undone++;
        }
        snprintf(text, sizeof text,
                 "player 1 undoes everything: %d steps undone, %d refused for the three objects player 0 changed",
                 undone, refusedCount);
        ok = refusedCount == 3 && forge[1].undoCount == 0 && both_state(added[0], G64_FORGE_DELETED, 0) &&
             both_state(added[1], G64_FORGE_ADDED, G64_FORGE_DELETED) && both_state(garib.ref, 0, G64_FORGE_DELETED);
        check(ok, text);
        check(!listed(0, added[0]) && !listed(1, added[0]), "the undo of the platform's add took it out of both games");
        /* Redo: the same platform comes back, where it was moved to. */
        for (i = 0; i < 12 && forge[1].redoCount > 0; i++) {
            forge[1].undoResult = -1;
            if (!g64_forge_client_redo(&forge[1]))
                break;
            settle(1);
        }
        ok = both_state(added[0], G64_FORGE_ADDED, G64_FORGE_DELETED) && listed(0, added[0]) &&
             all_at(2, added[0], at[0]) && both_state(garib.ref, G64_FORGE_DELETED, 0);
        check(ok, "player 1's redos bring the same platform back where it was, and delete the garib again");
    }
    /* Player 0 comes back into play over the added platform: its faces hold the glove. */
    {
        float y1 = 1e9f, y2 = -1e9f, land[3];
        find(0, added[0], &o);
        land[0] = o.draw[0], land[1] = o.draw[1] + 80.0f, land[2] = o.draw[2];
        forge[0].leaveResult = -1;
        g64_forge_client_leave(&forge[0], land);
        for (i = 0; i < 400 && g64_forge_client_busy(&forge[0]); i++)
            frame();
        ok = forge[0].leaveResult == G64_FORGE_DONE && parked(0, 0, pos) == 0;
        for (i = 0; i < 20; i++) {
            run(10);
            parked(0, 0, pos);
            if (pos[1] < y1)
                y1 = pos[1];
            if (pos[1] > y2)
                y2 = pos[1];
        }
        snprintf(text, sizeof text, "the added platform at height %.0f holds player 0's glove: between %.0f and %.0f",
                 o.draw[1], y1, y2);
        check(ok && y1 > o.draw[1] - 5.0f && y2 < o.draw[1] + 250.0f && fabsf(pos[0] - land[0]) < 10.0f &&
                  fabsf(pos[2] - land[2]) < 10.0f,
              text);
        /* The platform is deleted under the glove: the glove falls. */
        forge[1].editResult = -1;
        g64_forge_client_delete(&forge[1], added[0]);
        ok = edit_result(1) == G64_FORGE_DONE;
        run(60);
        parked(0, 0, pos);
        snprintf(text, sizeof text, "player 1 deletes the platform under the glove: the glove is at height %.0f", pos[1]);
        check(ok && pos[1] < o.draw[1] - 5.0f, text);
        forge[1].undoResult = -1;
        g64_forge_client_undo(&forge[1]);
        settle(1);
        check(forge[1].undoResult == G64_FORGE_DONE && listed(0, added[0]), "and brings it back");
        editing[0] = 0;
    }
    /* A third player joins: they run the log, with every add, delete and lock in it. */
    forge[1].editResult = -1;
    g64_forge_client_lock(&forge[1], added[1], 1);
    edit_result(1);
    player[2] = g64_iclient_new_with(e, boot, PLAYERS, 3u, none, 2, LEVEL, WINDOW, DEADLINE, player_send, &ids[2]);
    check(player[2] != NULL, "player 2 joins the running game");
    if (!player[2])
        goto done;
    g64_iclient_on_forge_ack(player[2], on_ack, &ids[2]);
    run(700);
    {
        static G64ForgeObject mine[MAX_OBJECTS], theirs[MAX_OBJECTS];
        int n0, n2, same = 1, deleted = 0, addedCount = 0, locked = 0;
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n0 = G64ForgeAll(mine, MAX_OBJECTS);
        h0 = G64ForgeHash();
        rb_engine_game_enter(g64_iclient_game(player[2]));
        n2 = G64ForgeAll(theirs, MAX_OBJECTS);
        h1 = G64ForgeHash();
        for (i = 0; i < n0 && i < n2; i++) {
            /* The states and the anchors are equal. The two games stand some frames apart, so what moves by itself
               may be drawn at another place. */
            same &= mine[i].ref == theirs[i].ref && mine[i].state == theirs[i].state && mine[i].what == theirs[i].what &&
                    memcmp(mine[i].anchor, theirs[i].anchor, sizeof mine[i].anchor) == 0;
            deleted += (mine[i].state & G64_FORGE_DELETED) != 0;
            addedCount += (mine[i].state & G64_FORGE_ADDED) != 0;
            locked += (mine[i].state & G64_FORGE_LOCKED) != 0;
        }
        snprintf(text, sizeof text,
                 "player 2's game has the same %d objects in the same states: %d added, %d deleted, %d locked", n2,
                 addedCount, deleted, locked);
        check(g64_iclient_game(player[2]) && !g64_iclient_moving(player[2]) && n0 == n2 && same && addedCount == 4 &&
                  deleted == 1 && locked == 1,
              text);
    }
    for (p = 0; p < PLAYERS; p++) {
        snprintf(text, sizeof text, "player %d: %u frames confirmed, %u desyncs", p, g64_iclient_confirmed(player[p]),
                 g64_iclient_desyncs(player[p]));
        check(g64_iclient_desyncs(player[p]) == 0 && g64_iclient_confirmed(player[p]) > 200, text);
    }
    snprintf(text, sizeof text, "%u hash checks, %u mismatches", g64_ihost_hash_matches(host),
             g64_ihost_hash_mismatches(host));
    check(g64_ihost_hash_matches(host) > 50 && g64_ihost_hash_mismatches(host) == 0, text);
    /* The Forge's hash, which the compared hash holds, changes with each kind of edit. These calls change one
       machine's game alone, at the test's end. */
    {
        unsigned h[5];
        float there[3] = {at[1][0], at[1][1] + 3.0f, at[1][2]};
        rb_engine_game_enter(g64_iclient_game(player[1]));
        h[0] = G64ForgeHash();
        ok = G64ForgeLock(1, garib.ref, 1) == 0; /* deleted: no lock */
        ok &= G64ForgeHash() == h[0];
        ok &= G64ForgeLock(1, added[2], 1);
        h[1] = G64ForgeHash();
        ok &= G64ForgeDelete(1, added[3]);
        h[2] = G64ForgeHash();
        ok &= G64ForgeRestore(1, garib.ref);
        h[3] = G64ForgeHash();
        ok &= G64ForgeAdd(1, what[2], there[0], there[1], there[2]) > 0;
        h[4] = G64ForgeHash();
        for (i = 0; i < 5; i++)
            for (k = i + 1; k < 5; k++)
                ok &= h[i] != h[k];
        check(ok, "a lock, a delete, a restore and an add each change the Forge's hash");
    }
done:
    stop();
}

static float be_float(const uint8_t *p) {
    uint32_t v = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    float f;
    memcpy(&f, &v, 4);
    return f;
}

static int be_token(const uint8_t *p) { return p[0] << 8 | p[1]; }

/* Player p's one edit, answered. */
static void did(int p) {
    g64_forge_client_close(&forge[p]);
    settle(p);
}

/* The object of a kind in a list whose anchor is at a place, on the axes of mask (bit 0 x, 1 y, 2 z). */
static const G64ForgeObject *at_place(const G64ForgeObject *list, int n, int kind, const float at[3], int mask) {
    int i, k;
    for (i = 0; i < n; i++) {
        int same = list[i].kind == kind && !(list[i].state & G64_FORGE_DELETED);
        for (k = 0; k < 3; k++)
            if ((mask >> k) & 1)
                same &= list[i].anchor[k] == at[k];
        if (same)
            return &list[i];
    }
    return NULL;
}

static void saving(Engine *e, const void *boot) {
    static G64ForgeObject all[MAX_OBJECTS], again[MAX_OBJECTS];
    static const int makers[4] = {98, 131, 134, 135};
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int level, i, n, k;
    int same = 0, tokens = 0, wrongToken = 0, wrongPlace = 0, objectsSeen = 0, levels = 0, flyThrough = 0;
    /* Every level: no edits, the same bytes; and each object knows its token. */
    for (level = 0; level < 48; level++) {
        size_t at = 0, size = 0, outSize = 0;
        uint8_t *out = NULL;
        const uint8_t *lev;
        int changes = -1;
        if (g64_pack_level_from_rom(rom, romSize, level, &at, &size) != NULL)
            continue;
        lev = rom + at;
        start(e, boot, 1, 1u, level);
        if (!host || !player[0])
            continue;
        run(40);
        if (!g64_iclient_game(player[0])) {
            stop();
            continue;
        }
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n = G64ForgeAll(all, MAX_OBJECTS);
        levels++;
        if (g64_forge_level_write(lev, size, all, n, G64ForgeTokens, &out, &outSize, &changes) == NULL &&
            outSize == size && memcmp(out, lev, size) == 0 && changes == 0)
            same++;
        else
            printf("     level %d does not come back the same\n", level);
        free(out);
        for (i = 0; i < n; i++) {
            const G64ForgeObject *o = &all[i];
            const uint8_t *t;
            int token;
            if (!o->fileAt)
                continue;
            objectsSeen++;
            if (o->fileAt - 1 + 2 > size) {
                if (level >= 44)
                    flyThrough++;
                else
                    wrongToken++;
                continue;
            }
            t = lev + o->fileAt - 1;
            token = be_token(t);
            /* A bridge's token makes many platforms, and a DUMMY makes one without a model. */
            if (o->kind == G64_FORGE_PLATFORM && token != 98) {
                if (!(token == 93 || token == 141 || token == 143 || token == 144)) {
                    if (level >= 44)
                        flyThrough++;
                    else
                        wrongToken++;
                }
                continue;
            }
            if (token != makers[o->kind]) {
                /* The fly-throughs, the intro and the outro (levels 44 to 47) show another file than their own. A
                   save there is refused: an edited object names no token of its kind. */
                if (level >= 44)
                    flyThrough++;
                else
                    wrongToken++;
                continue;
            }
            tokens++;
            if (o->kind == G64_FORGE_ENEMY)
                wrongPlace += be_float(t + 6) != o->anchor[0] || be_float(t + 10) != o->anchor[1] ||
                              be_float(t + 14) != o->anchor[2];
            else if (o->kind == G64_FORGE_GARIB)
                /* A garib falls from its place. */
                wrongPlace += be_float(t + 2) != o->anchor[0] || be_float(t + 10) != o->anchor[2];
            else if (o->kind == G64_FORGE_PICKUP)
                wrongPlace += be_float(t + 8) != o->anchor[0] || be_float(t + 12) != o->anchor[1] ||
                              be_float(t + 16) != o->anchor[2];
            else if ((o->flags & G64_FORGE_STATIC) && (o->flags & G64_FORGE_MOVABLE) && be_token(t + 14) == 166)
                /* A platform that stands still, with its POS right after its PLATFORM token. */
                wrongPlace += be_float(t + 16) != o->anchor[0] || be_float(t + 20) != o->anchor[1] ||
                              be_float(t + 24) != o->anchor[2];
        }
        stop();
    }
    snprintf(text, sizeof text, "%d of %d levels, written without edits, come back with the same bytes", same, levels);
    check(same == levels && levels >= 40, text);
    snprintf(text, sizeof text,
             "%d objects of the level files: %d name their own token, %d name another token, %d are at another place "
             "than their token says; %d objects of the fly-throughs, the intro and the outro name no token of their own file",
             objectsSeen, tokens, wrongToken, wrongPlace, flyThrough);
    check(tokens > 2000 && wrongToken == 0 && wrongPlace == 0, text);

    /* Pirates 3, edited, saved and played from the saved file. */
    {
        G64ForgeObject plat, plat2, path, enemy, garib, garib2, pickup, o;
        float to[5][3], addAt[4][3], q1[3] = {0.70710678f, 0.70710678f, 0}, q0[3] = {0, 1, 0};
        uint16_t what[4], added[4];
        static G64ForgeChoice choices[4096];
        size_t at = 0, size = 0, outSize = 0, out2Size = 0, levAt;
        uint8_t *out = NULL, *out2 = NULL, *with;
        const char *why;
        g64_pack pk;
        char err[200];
        int changes = 0, ok, m, rule = 0;
        size_t ruleAt = 0;
        start(e, boot, 1, 1u, LEVEL);
        run(300);
        check(enter_edit(0), "saving: a player alone goes into edit mode in Pirates 3");
        ok = pick(0, G64_FORGE_PLATFORM, G64_FORGE_MOVABLE | G64_FORGE_TURNABLE | G64_FORGE_STATIC, G64_FORGE_PATH, &plat);
        ok &= pick(0, G64_FORGE_PLATFORM, G64_FORGE_MOVABLE | G64_FORGE_PATH, 0, &path);
        ok &= pick(0, G64_FORGE_ENEMY, G64_FORGE_MOVABLE | G64_FORGE_DELETABLE, 0, &enemy);
        ok &= pick(0, G64_FORGE_GARIB, G64_FORGE_MOVABLE, 0, &garib);
        ok &= pick(0, G64_FORGE_PICKUP, G64_FORGE_MOVABLE, 0, &pickup);
        /* A second static platform that can be deleted, and a second garib. */
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n = G64ForgeObjects(objects, MAX_OBJECTS);
        memset(&plat2, 0, sizeof plat2);
        memset(&garib2, 0, sizeof garib2);
        for (i = 0; i < n; i++) {
            if (objects[i].kind == G64_FORGE_PLATFORM && objects[i].ref != plat.ref &&
                (objects[i].flags & (G64_FORGE_STATIC | G64_FORGE_DELETABLE | G64_FORGE_PATH)) ==
                    (G64_FORGE_STATIC | G64_FORGE_DELETABLE) && !plat2.flags)
                plat2 = objects[i];
            if (objects[i].kind == G64_FORGE_GARIB && objects[i].ref != garib.ref && !garib2.flags)
                garib2 = objects[i];
        }
        for (k = 0; k < 4; k++) {
            m = G64ForgePalette(k, choices, 4096);
            what[k] = 0xFFFF;
            for (i = 0; i < m; i++)
                if (choices[i].fits && (what[k] == 0xFFFF || (k == 0 && choices[i].what == plat.what)))
                    what[k] = choices[i].what;
            ok &= what[k] != 0xFFFF;
        }
        check(ok && plat2.flags && garib2.flags, "the level has what the test edits");
        if (!ok || !plat2.flags || !garib2.flags) {
            stop();
            return;
        }
        {
            const G64ForgeObject *src[5] = {&plat, &path, &enemy, &garib, &pickup};
            for (i = 0; i < 5; i++) {
                for (k = 0; k < 3; k++)
                    to[i][k] = src[i]->anchor[k] + (k == 0 ? 35.0f : k == 1 ? 12.0f : -22.0f);
                g64_forge_client_edit(&forge[0], G64_FORGE_MOVE, src[i]->ref, src[i]->anchor, to[i]);
                did(0);
            }
        }
        g64_forge_client_edit(&forge[0], G64_FORGE_TURN, plat.ref, q0, q1);
        did(0);
        {
            float yaw0[3] = {0, 1, enemy.yaw}, yaw1[3] = {0, 1, 2.0f};
            g64_forge_client_edit(&forge[0], G64_FORGE_TURN, enemy.ref, yaw0, yaw1);
            did(0);
        }
        g64_forge_client_delete(&forge[0], plat2.ref);
        did(0);
        g64_forge_client_delete(&forge[0], garib2.ref);
        did(0);
        for (k = 0; k < 4; k++) {
            addAt[k][0] = plat.anchor[0] + 90.0f * (float)(k + 1);
            addAt[k][1] = plat.anchor[1] + 150.0f;
            addAt[k][2] = plat.anchor[2] - 75.0f;
            forge[0].editResult = -1;
            g64_forge_client_add(&forge[0], what[k], addAt[k]);
            did(0);
            added[k] = forge[0].editRef;
            ok &= forge[0].editResult == G64_FORGE_DONE;
        }
        g64_forge_client_edit(&forge[0], G64_FORGE_TURN, added[0], q0, q1);
        did(0);
        /* One more add, deleted again: the saved level doesn't hold it. */
        {
            float gone[3] = {plat.anchor[0], plat.anchor[1] + 300.0f, plat.anchor[2]};
            forge[0].editResult = -1;
            g64_forge_client_add(&forge[0], what[3], gone);
            did(0);
            g64_forge_client_undo(&forge[0]);
            did(0);
        }
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n = G64ForgeAll(all, MAX_OBJECTS);
        ok &= g64_pack_level_from_rom(rom, romSize, LEVEL, &at, &size) == NULL;
        why = ok ? g64_forge_level_write(rom + at, size, all, n, G64ForgeTokens, &out, &outSize, &changes) : "no level";
        snprintf(text, sizeof text, "the edited level is written: %d changes, %u bytes from %u (%s)", changes,
                 (unsigned)outSize, (unsigned)size, why ? why : "it passes the structure check");
        /* 5 moved (the platform and the enemy also turned), 2 deleted, 4 added. */
        check(ok && !why && changes == 11, text);
        stop();
        if (why)
            return;
        /* For a look at the file with other tools: FORGE_SAVE_TO names a file for it. It holds the ROM's level. */
        if (getenv("FORGE_SAVE_TO")) {
            FILE *f = fopen(getenv("FORGE_SAVE_TO"), "wb");
            if (f) {
                fwrite(out, 1, outSize, f);
                fclose(f);
            }
        }
        memset(&pk, 0, sizeof pk);
        ok = g64_pack_make("Forge test", LEVEL, out, outSize, NULL, 0, NULL, 0, NULL, &pk, err, sizeof err) == 0;
        check(ok && g64_pack_check_strict(&pk, NULL) == NULL && pk.level == LEVEL,
              "the saved level is a pack that passes the check for packs from a host");
        if (ok) {
            why = g64_pack_check_ids_rom(&pk, rom, romSize, &rule, &ruleAt);
            check(why == NULL, "every object the saved level names is in the level's banks");
            check(g64_pack_rom_level(&pk, rom, romSize) < 0 && g64_pack_rom_derived(&pk, rom, romSize) == LEVEL &&
                      g64_pack_may_send(&pk, rom, romSize, NULL, err, sizeof err) != 0,
                  "the saved level is made from the ROM's Pirates 3: the host does not send it to other players");
            g64_pack_free(&pk);
        }
        /* The saved file takes the level's place, after the ROM's bytes. */
        levAt = (romSize + 15) & ~(size_t)15;
        with = malloc(levAt + outSize);
        if (!with) {
            free(out);
            return;
        }
        memcpy(with, rom, romSize);
        memset(with + romSize, 0, levAt - romSize);
        memcpy(with + levAt, out, outSize);
        engine_load(e, boot);
        engine_set_rom(e, with, (unsigned long)(levAt + outSize));
        g64_instances_pack(LEVEL, (unsigned)levAt, (unsigned)outSize);
        start(e, boot, 1, 1u, LEVEL);
        run(150);
        rb_engine_game_enter(g64_iclient_game(player[0]));
        check(!G64LevelUnplayable(), "the saved level plays");
        m = G64ForgeAll(again, MAX_OBJECTS);
        {
            const G64ForgeObject *f;
            int cOld[4] = {0, 0, 0, 0}, cNew[4] = {0, 0, 0, 0};
            for (i = 0; i < n; i++)
                if (all[i].fileAt || (all[i].state & G64_FORGE_ADDED))
                    cOld[all[i].kind] += !(all[i].state & G64_FORGE_DELETED);
            for (i = 0; i < m; i++)
                cNew[again[i].kind] += again[i].fileAt != 0;
            snprintf(text, sizeof text,
                     "it makes the objects the edited game had: %d platforms, %d enemies, %d garibs, %d pick-ups", cNew[0],
                     cNew[1], cNew[2], cNew[3]);
            check(cOld[0] == cNew[0] && cOld[1] == cNew[1] && cOld[2] == cNew[2] && cOld[3] == cNew[3], text);
            f = at_place(again, m, G64_FORGE_PLATFORM, to[0], 7);
            ok = f && fabsf(f->qy - q1[0]) < 1e-4f && fabsf(f->qw - q1[1]) < 1e-4f && (f->flags & G64_FORGE_STATIC);
            check(ok, "the moved and turned platform is at its new place, a quarter turned, and stands still");
            f = at_place(again, m, G64_FORGE_PLATFORM, to[1], 7);
            check(f && (f->flags & G64_FORGE_PATH), "the path platform's first point is at its new place");
            f = at_place(again, m, G64_FORGE_ENEMY, to[2], 7);
            check(f && f->type == enemy.type && (enemy.startYaw == -1.0f ? f->startYaw == -1.0f : f->startYaw == 2.0f),
                  "the enemy's home is at its new place, with its new turn");
            check(at_place(again, m, G64_FORGE_GARIB, to[3], 5) && at_place(again, m, G64_FORGE_PICKUP, to[4], 7),
                  "the garib and the pick-up are at their new places");
            check(!at_place(again, m, G64_FORGE_PLATFORM, plat2.anchor, 7) &&
                      !at_place(again, m, G64_FORGE_GARIB, garib2.anchor, 5) &&
                      !at_place(again, m, G64_FORGE_PLATFORM, plat.anchor, 7),
                  "the deleted platform and garib are not there, and nothing is at the moved platform's old place");
            ok = 1;
            for (k = 0; k < 4; k++) {
                f = at_place(again, m, k, addAt[k], k == G64_FORGE_GARIB ? 5 : 7);
                ok &= f && f->what == what[k] && f->fileAt != 0;
            }
            f = at_place(again, m, G64_FORGE_PLATFORM, addAt[0], 7);
            ok &= f && fabsf(f->qy - q1[0]) < 1e-4f;
            check(ok, "the four added objects are there, of the same kinds, and the added platform is turned");
        }
        /* Saved again without edits: the same bytes. */
        why = g64_forge_level_write(out, outSize, again, m, G64ForgeTokens, &out2, &out2Size, &changes);
        check(!why && changes == 0 && out2Size == outSize && memcmp(out, out2, outSize) == 0,
              "the saved level, written again without edits, has the same bytes");
        /* One more edit of the saved level: the added platform turns back. Its LANDROT is written in place. */
        check(enter_edit(0), "the player edits the saved level");
        if (at_place(again, m, G64_FORGE_PLATFORM, addAt[0], 7)) {
            o = *at_place(again, m, G64_FORGE_PLATFORM, addAt[0], 7);
            g64_forge_client_edit(&forge[0], G64_FORGE_TURN, o.ref, q1, q0);
            did(0);
            rb_engine_game_enter(g64_iclient_game(player[0]));
            m = G64ForgeAll(again, MAX_OBJECTS);
            free(out2);
            out2 = NULL;
            why = g64_forge_level_write(out, outSize, again, m, G64ForgeTokens, &out2, &out2Size, &changes);
            check(!why && changes == 1 && out2Size == outSize, "a turn of the saved level's platform is written into its token");
        }
        snprintf(text, sizeof text, "saving: %u desyncs, %u hash mismatches", g64_iclient_desyncs(player[0]),
                 g64_ihost_hash_mismatches(host));
        check(g64_iclient_desyncs(player[0]) == 0 && g64_ihost_hash_mismatches(host) == 0, text);
        stop();
        g64_instances_pack(-1, 0, 0);
        engine_set_rom(e, rom, romSize);
        free(with);
        free(out);
        free(out2);
    }
}

/* For the test's author: forge ROM survey prints what each level has. */
static void survey(Engine *e, const void *boot) {
    int level, i, n;
    for (level = 0; level < 48; level++) {
        int c[6] = {0, 0, 0, 0, 0, 0}, moving = 0;
        static G64ForgeObject first[MAX_OBJECTS];
        start(e, boot, 1, 1u, level);
        run(250);
        rb_engine_game_enter(g64_iclient_game(player[0]));
        n = G64ForgeObjects(first, MAX_OBJECTS);
        run(100);
        rb_engine_game_enter(g64_iclient_game(player[0]));
        G64ForgeObjects(objects, MAX_OBJECTS);
        for (i = 0; i < n; i++) {
            const G64ForgeObject *o = &objects[i];
            if (!(o->flags & G64_FORGE_MOVABLE))
                c[5]++;
            else if (o->kind == G64_FORGE_PLATFORM && (o->flags & G64_FORGE_PATH)) {
                c[1]++;
                moving += memcmp(o->draw, first[i].draw, sizeof o->draw) != 0;
            } else if (o->kind == G64_FORGE_PLATFORM)
                c[0] += (o->flags & (G64_FORGE_STATIC | G64_FORGE_TURNABLE)) == (G64_FORGE_STATIC | G64_FORGE_TURNABLE);
            else
                c[o->kind + 1]++;
        }
        printf("level %d: %d static, %d path (%d moving), %d enemies, %d garibs, %d pick-ups, %d locked\n", level, c[0],
               c[1], moving, c[2], c[3], c[4], c[5]);
        stop();
    }
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (forge ROM)\n");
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
    if (argc > 2 && !strcmp(argv[2], "survey")) {
        survey(e, boot);
        return 0;
    }
    two_players(e, boot);
    alone(e, boot);
    adds_and_deletes(e, boot);
    saving(e, boot);
    printf("%s the Forge's edits keep the game the same on every machine\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
