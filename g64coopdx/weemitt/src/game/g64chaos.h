/* g64coopdx: what the extra game modes' scripts may change in the game (g64chaos.c): Lava Waves, Hot Floor, Shrinking
   World and Chaos, in packs-extra/ of the repository around this copy of weemitt (docs/scripts.md there, "Calls for
   the extra game modes"). Everything here is game state: the statics are in the savestate, and G64ChaosHash goes
   into the hash that machines compare. With no script that uses them, nothing changes. */
#ifndef G64CHAOS_H
#define G64CHAOS_H

/* The session's seed: a number that the host picks for a game, the same on every machine. The client sets it before
   the level starts (src/client/instances.c). 0 without a session. */
void G64ChaosSetSeed(u32 seed);
u32 G64ChaosSeed(void);

/* A script's request for the session's scale, in hundredths, each clamped to the map scaler's range (g64scale.h).
   It lasts for the frame in which the script made it. The host reads it after each confirmed frame and restarts
   every level at that scale, as the map scaler does. G64ChaosScaleRequest gives 1 and the scale when there is one. */
void G64ChaosRequestScale(s32 x, s32 y, s32 z);
s32 G64ChaosScaleRequest(s32 out[3]);

/* Low gravity: while on, the level's gravity is half. */
void G64ChaosLowGravity(s32 on);
/* A reversed stick: while on, every player's stick and d-pad point the other way (ReadController, controller.c). */
void G64ChaosReverseStick(s32 on);
s32 G64ChaosReversed(void);
/* A slippery floor: while on, every ground is as slippery as ice. Water, death and harm keep their terrain. */
void G64ChaosSlippery(s32 on);
/* Fast enemies: while on, the enemies run twice in each frame (main.c). */
void G64ChaosFastEnemies(s32 on);
s32 G64ChaosEnemiesTwice(void);
/* A big glove: the game's own Hercules spell for player p, for that many frames. 1 when it began now. */
s32 G64ChaosBigGlove(s32 player, s32 frames);
/* 1 when player p's glove stands on something, 0 when not, -1 when the player has no glove here. */
s32 G64ChaosOnGround(s32 player);

/* Once a frame, before the script runs: the last frame's scale request ends. */
void G64ChaosFrame(void);
/* A number for the comparison between machines: 0 while no script has used these calls. */
u32 G64ChaosHash(void);

#endif
