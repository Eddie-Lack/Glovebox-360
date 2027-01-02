/* g64coopdx: the custom options in the game (g64custom.c; the table in g64customdef.h). The host's options for a
   session: the client sets them before it builds each game (src/client/instances.c), the same on every machine.
   Every variable here is game state: the engine's savestates hold the game's statics, and G64CustomHash goes into the
   hash that machines compare. With every option at its default, nothing here changes the game, and the hash is 0. */
#ifndef G64CUSTOM_H
#define G64CUSTOM_H

#include "g64customdef.h"

/* Sets every option, each clamped to its range. NULL sets the defaults. The state of the rules that the options run
   (One Hit's hits, Keep ball's count) starts again. */
void G64CustomSet(const s16 *values);
/* A change of option i to v (clamped) during a game, the same on every machine at a frame. Unlike G64CustomSet it
   keeps the rules' state, but for the options that run them (DAMAGE, KEEP BALL, BALL TIME). */
void G64CustomChange(s32 i, s32 v);
/* Option i's value now. */
s32 G64CustomGet(s32 i);
/* 1 when an option is not at its default. */
s32 G64CustomOn(void);

/* What the game's hooks ask. Each gives the game's own answer with the option at its default. */
/* A percent of the game's own for the moves (g64chaos.h's kinds: 0 speed, 1 jump, 2 ball). */
s32 G64CustomMovePercent(s32 kind);
/* The ball's own speed and acceleration, and the glove's acceleration, in percent. */
s32 G64CustomBallSpeed(void);
s32 G64CustomBallAccel(void);
s32 G64CustomAccel(void);
s32 G64CustomGravity(void);
/* The enemies' speed as one of g64chaos.h's kinds (G64_CHAOS_ENEMIES_NORMAL without a change). */
s32 G64CustomEnemyKind(void);
s32 G64CustomNoHurt(void);
s32 G64CustomNoCheckpoints(void);
s32 G64CustomKeepBall(void);
s32 G64CustomSlippery(void);
s32 G64CustomReversed(void);
/* The controller's change as one of g64chaos.h's input kinds, or 0. */
s32 G64CustomInputKind(void);
/* The view's change as one of g64chaos.h's view kinds that the client draws, or 0. */
s32 G64CustomViewKind(void);
s32 G64CustomMirror(void);
/* The draw's changes to gloves and balls, and to enemies, as g64chaos.h's view kinds, or 0. */
s32 G64CustomGloveLook(void);
s32 G64CustomEnemyLook(void);
/* The ball's forms that R's change may give (g64mods.h's mask) and the Power Ball. */
s32 G64CustomBallForms(void);
s32 G64CustomPowerBall(void);
s32 G64CustomFirstPerson(void);
s32 G64CustomChristmas(void);

/* Once a frame, after the script's frame (g64players.c): One Hit, Keep ball, the cheats and the spell. */
void G64CustomFrame(void);
/* A player's glove died (G64ScriptEvent in g64players.c). */
void G64CustomDeath(s32 player);
/* The text that the options show to a player now, and the text over a player's ball, or "" (g64lua.c's
   G64LuaShown and G64LuaBallText give them when the script shows none). */
const char *G64CustomShown(s32 player);
const char *G64CustomBallText(s32 player);
/* A number for the comparison between machines: 0 with every option at its default. */
u32 G64CustomHash(void);

#endif
