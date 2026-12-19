/* The host's "any ball" rule (weemitt's g64players.c, "Any ball"), online, with the ROM.
 * With the rule a glove may take any free ball. The two players' balls then change places in the game: the glove's
 * player has the ball it touched, and the other player has the ball that was left. Every ball keeps its real
 * owner, and a ball that is lost kills its real owner, whoever has it.
 * Two players let go of their balls. Player 0's ball is put far from both gloves, and player 1's glove on it.
 *   A. Without the rule nothing changes: each player keeps their own ball.
 *   B. With the rule player 1 has player 0's ball, where it lay, and player 0 has player 1's.
 *   C. Then the ball that player 1 has is lost. Its real owner, player 0, dies: their respawn counts down. Player 1
 *      doesn't die, their glove stays where it is, and they get the ball back whole.
 * A flip caught by the other glove: player 0 holds their ball and flips it up (A tapped), then walks off. Player 1 has
 * let go of their own ball and stands under player 0's as it falls.
 *   D. Without the rule player 1's glove doesn't catch it: the balls stay their owners'.
 *   E. With the rule player 1 catches it in the air and holds it. Player 0 has player 1's ball, where it lay. Player 1
 *      then throws it (B held and let go): it flies off. Then it is lost: player 0, its owner, dies, and player 1
 *      doesn't.
 *   F. With the rule, a glove that holds its own ball doesn't take the falling one: one ball for each glove.
 * It prints what it checks and a memory hash per case: make twoplayers runs it on Linux and under Wine and compares
 * the outputs.
 *
 * Usage: anyball ROM. Without a ROM file it prints that it was skipped and exits with 0. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/bruteforce/engine/engine.h"

typedef struct {
    unsigned levels, allGaribs;
    unsigned char hubTarget, hubLevel, worldComplete, raisedBit;
} G64Save;
extern int g64Online, g64AnyBall;
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
void G64StartPlayers(unsigned present);
void G64SetPresent(unsigned present);
void G64SetStartRecord(int world, const G64Save *s);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
void G64PlacePlayer(int p, float x, float y, float z);
void G64PlaceBall(int p, float x, float y, float z);
int G64BallOwner(int player);
void G64TestLoseBall(int player);
int G64PlayerRestarting(int player);
int G64PlayerHoldsBall(int who);
void port_game_start_level(int level);
unsigned int port_hash_ram(void);

enum { READY = 400, A = 0x8000, B = 0x4000, Z = 0x2000, LEVEL = 10 };

static Engine *engine;
static void *boot, *ready;
static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* One frame with buttons b0 for player 0 and b1 for player 1. */
static void frame2(unsigned short b0, unsigned short b1) {
    EngineInput in;
    G64SetPresent(0x3);
    memset(g64Buttons, 0, sizeof g64Buttons);
    memset(g64StickX, 0, sizeof g64StickX);
    memset(g64StickY, 0, sizeof g64StickY);
    g64Buttons[0] = b0;
    g64Buttons[1] = b1;
    memset(&in, 0, sizeof in);
    in.buttons = b0;
    engine_step(engine, &in);
}

static void frame(unsigned short b) {
    frame2(b, b);
}

static float dist(const float *a, const float *b) {
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

static float spot[3], other[3], glove1[3];

/* Both let go of their balls. Player 0's ball goes to a spot away from both gloves, and player 1's glove onto it. */
static void set_up(int rule) {
    float g0[3], b0[3], b1[3];
    int f;
    engine_load(engine, ready);
    g64AnyBall = rule;
    for (f = 0; f < 60; f++)
        frame(f < 20 ? Z : 0);
    G64PlayerPosition(0, &g0[0], &g0[1], &g0[2]);
    G64BallPosition(1, &b1[0], &b1[1], &b1[2]);
    spot[0] = g0[0] + 120.0f;
    spot[1] = g0[1] + 10.0f;
    spot[2] = g0[2];
    G64PlaceBall(0, spot[0], spot[1], spot[2]);
    G64PlacePlayer(1, spot[0], spot[1], spot[2] + 12.0f);
    for (f = 0; f < 4; f++)
        frame(0);
    G64BallPosition(0, &b0[0], &b0[1], &b0[2]);
    memcpy(other, b1, sizeof other);
    G64PlayerPosition(1, &glove1[0], &glove1[1], &glove1[2]);
}

static void case_a(void) {
    float b0[3], b1[3];
    set_up(0);
    G64BallPosition(0, &b0[0], &b0[1], &b0[2]);
    G64BallPosition(1, &b1[0], &b1[1], &b1[2]);
    check(G64BallOwner(0) == 0 && G64BallOwner(1) == 1, "A: without the rule each player has their own ball");
    check(dist(b0, spot) < 40.0f, "A: player 0's ball is still player 0's, at the spot");
    printf("A: ball 0 is %.0f from the spot, hash %08x\n", dist(b0, spot), port_hash_ram());
}

static void case_b_c(void) {
    float b0[3], b1[3], g1[3], g1after[3];
    int f, before0, before1, dying0, dying1;
    set_up(1);
    G64BallPosition(0, &b0[0], &b0[1], &b0[2]);
    G64BallPosition(1, &b1[0], &b1[1], &b1[2]);
    check(G64BallOwner(1) == 0 && G64BallOwner(0) == 1, "B: with the rule player 1 has player 0's ball, and player 0 has player 1's");
    check(dist(b1, spot) < 40.0f, "B: player 1's ball is the one at the spot");
    check(dist(b0, other) < 40.0f, "B: player 0's ball is the one that player 1 left");
    printf("B: ball of player 1 is %.0f from the spot, ball of player 0 is %.0f from the other ball's place, hash %08x\n",
           dist(b1, spot), dist(b0, other), port_hash_ram());
    G64PlayerPosition(1, &g1[0], &g1[1], &g1[2]);
    before0 = G64PlayerRestarting(0);
    before1 = G64PlayerRestarting(1);
    G64TestLoseBall(1);
    for (f = 0; f < 5; f++)
        frame(0);
    dying0 = G64PlayerRestarting(0);
    dying1 = G64PlayerRestarting(1);
    check(G64BallOwner(1) == 0 && G64BallOwner(0) == 1, "C: the ball stays with the player who had it");
    check(before0 == 0 && before1 == 0 && dying0 > 0, "C: the ball's real owner died: their respawn counts down");
    check(dying1 == 0, "C: the player who had the ball did not die");
    for (f = 0; f < 200; f++)
        frame(0);
    G64PlayerPosition(1, &g1after[0], &g1after[1], &g1after[2]);
    check(dist(g1, g1after) < 40.0f, "C: their glove stays where it was");
    printf("C: respawn countdowns %d and %d, player 1 moved %.0f, hash %08x\n", dying0, dying1, dist(g1, g1after),
           port_hash_ram());
}

/* Player 0 holds their ball and flips it, and goes to where player 1 stood. Player 1 has let go of their ball and
   keeps under player 0's. With oneEach, player 1 holds their ball and stays, and player 0's ball is put 60 over player
   1's glove after the flip. Returns the frames until player 1 holds a ball that is player 0's, or -1. */
static int flip_and_catch(int rule, int oneEach, float *lay) {
    float g0[3], g1[3], b1[3], top = -100000.0f;
    int f, k, caught = -1;
    engine_load(engine, ready);
    g64AnyBall = rule;
    /* Both gloves take their balls back: each ball onto its glove. */
    for (k = 0; k < 2; k++) {
        G64PlayerPosition(k, &g0[0], &g0[1], &g0[2]);
        G64PlaceBall(k, g0[0], g0[1] + 20.0f, g0[2] + 15.0f);
    }
    for (f = 0; f < 40; f++)
        frame(0);
    if (!G64PlayerHoldsBall(0) || !G64PlayerHoldsBall(1))
        return -2;
    /* Player 1 lets go of their ball, and it goes 200 away. */
    if (!oneEach) {
        for (f = 0; f < 20; f++)
            frame2(0, f < 10 ? Z : 0);
        G64PlayerPosition(1, &g1[0], &g1[1], &g1[2]);
        G64PlaceBall(1, g1[0] + 200.0f, g1[1] + 10.0f, g1[2]);
        for (f = 0; f < 20; f++)
            frame(0);
    }
    G64BallPosition(1, &b1[0], &b1[1], &b1[2]);
    if (lay)
        memcpy(lay, b1, sizeof b1);
    G64PlayerPosition(1, &g1[0], &g1[1], &g1[2]);
    G64PlayerPosition(0, &g0[0], &g0[1], &g0[2]);
    /* The flip: A tapped. Player 0 goes to where player 1 stood once the ball is up. Player 1 keeps under the flipped ball,
       as a player steers under it, until they hold it. */
    for (f = 0; f < 120; f++) {
        float flip[3], at[3];
        frame2(f < 2 ? A : 0, 0);
        if (f == 8)
            G64PlacePlayer(0, g1[0], g1[1], g1[2]);
        if (G64BallOwner(1) == 0 && G64PlayerHoldsBall(1)) {
            caught = f;
            break;
        }
        G64BallPosition(G64BallOwner(1) == 0 ? 1 : 0, &flip[0], &flip[1], &flip[2]);
        if (flip[1] > top)
            top = flip[1];
        G64PlayerPosition(1, &at[0], &at[1], &at[2]);
        if (oneEach && f == 12)
            G64PlaceBall(0, at[0], at[1] + 60.0f, at[2]);
        if (!oneEach && f >= 6 && ((flip[0] - at[0]) * (flip[0] - at[0]) + (flip[2] - at[2]) * (flip[2] - at[2])) > 64.0f)
            G64PlacePlayer(1, flip[0], at[1], flip[2]);
    }
    printf("%s: the flip rose %.0f above the glove\n", rule ? (oneEach ? "F" : "E") : "D", top - g0[1]);
    return caught;
}

static void case_d_e_f(void) {
    float b1[3], start[3], lay[3], b0[3], step = 0.0f;
    int f, caught, dying0, dying1;
    caught = flip_and_catch(0, 0, NULL);
    check(caught == -1 && G64BallOwner(0) == 0 && G64BallOwner(1) == 1,
          "D: without the rule player 1 doesn't catch player 0's flip");
    printf("D: hash %08x\n", port_hash_ram());
    caught = flip_and_catch(1, 0, lay);
    check(caught >= 0, "E: with the rule player 1 catches player 0's flip in the air and holds it");
    G64BallPosition(0, &b0[0], &b0[1], &b0[2]);
    check(G64BallOwner(0) == 1 && dist(b0, lay) < 40.0f, "E: player 0 has player 1's ball, where it lay");
    printf("E: caught after %d frames, player 0's ball is %.0f from where player 1's lay, hash %08x\n", caught,
           dist(b0, lay), port_hash_ram());
    G64BallPosition(1, &start[0], &start[1], &start[2]);
    /* The throw: B held, then let go. The ball's longest step in a frame after it. */
    memcpy(b1, start, sizeof b1);
    for (f = 0; f < 30; f++) {
        float at[3];
        frame2(0, f < 10 ? B : 0);
        G64BallPosition(1, &at[0], &at[1], &at[2]);
        if (dist(at, b1) > step)
            step = dist(at, b1);
        memcpy(b1, at, sizeof b1);
    }
    check(!G64PlayerHoldsBall(1) && step > 3.0f && dist(b1, start) > 20.0f && G64BallOwner(1) == 0,
          "E: player 1 throws the ball they caught");
    printf("E: the throw took the ball %.0f away, %.1f in a frame at most, hash %08x\n", dist(b1, start), step,
           port_hash_ram());
    G64TestLoseBall(1);
    for (f = 0; f < 5; f++)
        frame(0);
    dying0 = G64PlayerRestarting(0);
    dying1 = G64PlayerRestarting(1);
    check(dying0 > 0 && dying1 == 0, "E: the caught ball is lost: its owner, player 0, dies, and player 1 doesn't");
    printf("E: respawn countdowns %d and %d, hash %08x\n", dying0, dying1, port_hash_ram());
    caught = flip_and_catch(1, 1, NULL);
    check(caught == -1 && G64BallOwner(0) == 0 && G64BallOwner(1) == 1 && G64PlayerHoldsBall(1),
          "F: a glove that holds its ball doesn't take the falling one");
    printf("F: hash %08x\n", port_hash_ram());
}

int main(int argc, char **argv) {
    EngineOptions opt;
    char err[256];
    G64Save s;
    unsigned f;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (anyball ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    engine = engine_create(argv[1], &opt, err, sizeof err);
    if (!engine) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(engine));
    ready = malloc(engine_state_size(engine));
    if (!boot || !ready)
        return 1;
    engine_save(engine, boot);
    g64Online = 1;
    G64StartPlayers(0x3);
    memset(&s, 0, sizeof s);
    s.levels = 1;
    G64SetStartRecord(0, &s);
    port_game_start_level(LEVEL);
    for (f = 0; f < READY; f++)
        frame(f < 300 && f % 30 == 0 ? A : 0);
    engine_save(engine, ready);
    case_a();
    case_b_c();
    case_d_e_f();
    printf("%s a glove takes any free ball when the host allows it, and catches one in the air\n",
           failed ? "FAIL" : "ok  ");
    free(ready);
    free(boot);
    engine_free(engine);
    return failed;
}
