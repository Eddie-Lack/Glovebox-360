/* g64coopdx: players that the computer plays (g64bots.h). The Debug menu's Bots starts a session where every player
   is one. A bot's controller comes from the pack's script (game.press, game.walk). A bot that the script gave no
   controller in a frame wanders: it walks one way for a while and presses a button now and then.

   Everything here is game state, the same on every machine. The variables below are saved with the game's other
   variables, and G64BotsHash puts them in the hash that machines compare. The hash is 0 in a session without bots. */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "maths.h"
#include "g64players.h"
#include "g64bots.h"

u32 G64SessionSeed(void);
f32 port_sinf(f32 x);
f32 port_cosf(f32 x);

/* The buttons a bot may hold: every button but Start, and never the marks the program puts in an input (0x0080,
   0x0040). */
#define BOT_BUTTONS 0xEF3Fu
#define STICK_MAX 80
/* A wandering bot keeps its way for WALK frames and a button for HOLD frames. */
#define WALK 24
#define HOLD 6

static u32 bots;
static u32 pressed; /* the bots whose controller a script set for the next frame */
static u16 nextButtons[G64_MAX_PLAYERS];
static s8 nextStick[G64_MAX_PLAYERS][2];
static u16 aim[G64_MAX_PLAYERS][2];
static u32 frames;
static u32 scripted; /* the bots whose buttons this frame came from the script */

void G64SetBots(u32 players) {
    bots = players & 0xFFFFu;
}

s32 G64IsBot(s32 player) {
    return player >= 0 && player < G64_MAX_PLAYERS && ((bots >> player) & 1);
}

s32 G64BotScripted(s32 player) {
    return G64IsBot(player) && ((scripted >> player) & 1);
}

static s32 clamp_stick(s32 v) {
    return v < -STICK_MAX ? -STICK_MAX : v > STICK_MAX ? STICK_MAX : v;
}

s32 G64BotPress(s32 player, s32 buttons, s32 x, s32 y) {
    if (!G64IsBot(player))
        return 0;
    pressed |= 1u << player;
    nextButtons[player] = (u16)(buttons & BOT_BUTTONS);
    nextStick[player][0] = (s8)clamp_stick(x);
    nextStick[player][1] = (s8)clamp_stick(y);
    return 1;
}

s32 G64BotWalk(s32 player, f32 x, f32 z, s32 buttons) {
    f32 px, py, pz, yaw, a;
    if (!G64IsBot(player))
        return 0;
    if (!G64PlayerPosition(player, &px, &py, &pz) || !G64PlayerCameraYaw(player, &yaw))
        return G64BotPress(player, buttons, 0, 0);
    if (x == px && z == pz)
        return G64BotPress(player, buttons, 0, 0);
    /* The glove walks toward the camera's angle less the stick's (controller.c). */
    a = yaw - atan2(x - px, z - pz);
    return G64BotPress(player, buttons, (s32)(port_sinf(a) * (f32)STICK_MAX), (s32)(port_cosf(a) * (f32)STICK_MAX));
}

s32 G64BotAim(s32 player, s32 yaw, s32 pitch) {
    if (!G64IsBot(player))
        return 0;
    aim[player][0] = (u16)yaw;
    aim[player][1] = (u16)pitch;
    return 1;
}

s32 G64BotAimed(s32 player, u16 *yaw, u16 *pitch) {
    if (!G64IsBot(player) || aim[player][1] == 0)
        return 0;
    *yaw = aim[player][0];
    *pitch = aim[player][1];
    return 1;
}

static u32 roll(s32 player, u32 n) {
    u32 x = G64SessionSeed() * 2654435761u ^ ((u32)player + 1u) * 0x9E3779B9u ^ n * 0x85EBCA6Bu;
    x ^= x >> 15;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

/* A wandering bot's controller in this frame: one of eight ways or a rest, and at times A, B or Z. */
static void wander(s32 player, u16 *buttons, s8 *x, s8 *y) {
    static const s8 ways[9][2] = {{0, 80}, {56, 56}, {80, 0}, {56, -56}, {0, -80}, {-56, -56}, {-80, 0}, {-56, 56}, {0, 0}};
    u32 way = roll(player, frames / WALK) % 9u;
    u32 press = roll(player, 0x40000000u + frames / HOLD) % 16u;
    *x = ways[way][0];
    *y = ways[way][1];
    *buttons = press == 0 || press == 1 ? 0x8000 : press == 2 ? 0x4000 : press == 3 ? 0x2000 : 0;
}

void G64BotsInput(u16 *buttons, s8 *x, s8 *y, u16 *yaw, u16 *pitch, s32 players) {
    s32 p;
    if (!bots)
        return;
    for (p = 0; p < players && p < G64_MAX_PLAYERS; p++) {
        if (!((bots >> p) & 1))
            continue;
        if ((pressed >> p) & 1) {
            buttons[p] = nextButtons[p];
            x[p] = nextStick[p][0];
            y[p] = nextStick[p][1];
        } else {
            wander(p, &buttons[p], &x[p], &y[p]);
        }
        yaw[p] = aim[p][0];
        pitch[p] = aim[p][1];
    }
    scripted = pressed;
    pressed = 0;
    frames++;
}

u32 G64BotsHash(void) {
    u32 h = 2166136261u;
    s32 i;
    if (!bots)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(bots);
    MIX(pressed);
    MIX(frames);
    for (i = 0; i < G64_MAX_PLAYERS; i++) {
        MIX(nextButtons[i]);
        MIX((u8)nextStick[i][0] | (u32)(u8)nextStick[i][1] << 8);
        MIX(aim[i][0] | (u32)aim[i][1] << 16);
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
