/* g64coopdx: players that the computer plays (g64bots.c). */
#ifndef G64BOTS_H
#define G64BOTS_H

/* The players the computer plays in every game from now on, a bit each. The program sets it before a game is built,
   the same on every machine. */
void G64SetBots(u32 players);
s32 G64IsBot(s32 player);
/* A script's controller for a bot in the next frame: the buttons and the stick, each part from -80 to 80. Gives 1
   for a bot. */
s32 G64BotPress(s32 player, s32 buttons, s32 x, s32 y);
/* The same, with the stick toward a place of the level. */
s32 G64BotWalk(s32 player, f32 x, f32 z, s32 buttons);
/* The direction of a bot's first-person view from now on, as an input carries it (rollback.h). */
s32 G64BotAim(s32 player, s32 yaw, s32 pitch);
/* 1 and that direction once a script has aimed the bot: the client draws its first-person view there. */
s32 G64BotAimed(s32 player, u16 *yaw, u16 *pitch);
/* Once a frame, before the game reads the controllers: puts each bot's controller in place of the player's own. */
void G64BotsInput(u16 *buttons, s8 *x, s8 *y, u16 *yaw, u16 *pitch, s32 players);
u32 G64BotsHash(void);

#endif
