/* g64coopdx: what the extra game-mode packs' scripts may change in the game (g64rules.c, docs/scripts.md in the
   repository around this copy of weemitt, "Calls for extra game modes"). */
#ifndef G64RULES_H
#define G64RULES_H

struct Actor;

/* Lines: up to G64_RULE_LINES lines, each between two players' gloves, in a color 0xRRGGBB. */
#define G64_RULE_LINES 16
void G64RulesSetLine(s32 k, s32 a, s32 b, u32 rgb);
void G64RulesRemoveLine(s32 k);
/* A color for player p's ball, 0xRRGGBB, that pulses. 0 takes it away. */
void G64RulesTintBall(s32 p, u32 rgb);
/* While on, no glove lets go of its ball by its own move: the release, the throw and the whack do nothing. */
void G64RulesKeepBall(s32 on);
/* While off, the level's checkpoints take no touch. */
void G64RulesCheckpoints(s32 on);
/* The pause menu's rows that move a player: while hidden, no player's pause menu shows the row, and the game takes
   no such choice from any player's input (G64PlayerActionAt). */
#define G64_RULE_PAUSE_CHECKPOINT 1
#define G64_RULE_PAUSE_HUB 2
void G64RulesPauseRow(s32 row, s32 on);
/* The rows hidden now: G64_RULE_PAUSE_ bits. */
u32 G64RulesPauseHidden(void);
/* While off, Mr Tip's hats aren't in the level: nothing draws them, nothing opens a tip, and an open one closes. */
void G64RulesTips(s32 on);
s32 G64RulesNoTips(void);
/* The level that a script asked for the whole session (game.to_level), or -1. The host reads it after each final
   frame. */
void G64RulesRequestLevel(s32 level);
s32 G64RulesLevelRequest(void);
/* A short burst of the game's own at a place, with its sound. 1 when at least a part of it is there: 0 for a kind
   whose pictures the level lacks, and while the game's 120 bits of debris are all in use. */
#define G64_EFFECT_EXPLOSION 0
#define G64_EFFECT_STARS 1
#define G64_EFFECT_SPLASH 2
#define G64_EFFECT_SPARKLES 3
#define G64_EFFECT_BURST 4
#define G64_EFFECT_FLASH 5
#define G64_EFFECTS 6
s32 G64RulesEffect(s32 kind, f32 x, f32 y, f32 z);
/* A short sound of the game's own, without a place, for player p alone or for everyone with -1. kind is a line of
   the table in g64rules.c. The sound table keeps it, as it keeps the game's own sounds. */
#define G64_SCRIPT_SOUNDS 10
void G64RulesSound(s32 p, s32 kind);
/* Adds a speed to player p's glove, and to its ball when the glove has it. */
void G64RulesPush(s32 p, f32 x, f32 y, f32 z);
/* Player p's free ball: one that no glove holds or walks on, and that isn't parked. G64RulesBallPlace puts it at a
   place, at rest. G64RulesBallPush adds a speed to it. Each gives 1 when it did. G64RulesBallSpeed gives the ball's
   speed, free or not, and 0 for a player who isn't here. */
s32 G64RulesBallPlace(s32 p, f32 x, f32 y, f32 z);
s32 G64RulesBallPush(s32 p, f32 x, f32 y, f32 z);
s32 G64RulesBallSpeed(s32 p, f32 *x, f32 *y, f32 *z);
/* A script's camera for player p: at a place, looking at a place, until on is 0. G64RulesCamera puts it in the
   globals' camera after MoveCam, for the player in the globals. */
void G64RulesCameraSet(s32 p, s32 on, f32 x, f32 y, f32 z, f32 ax, f32 ay, f32 az);
void G64RulesCamera(void);
/* 1 while a script holds the camera of the player in the globals. */
s32 G64RulesCameraOn(void);
f32 G64RulesBallSize(s32 p, s32 set, f32 radius);
f32 G64RulesBallSizeNow(void);
/* Turns player p's glove to an angle around the y axis, in radians. 1 when it did. */
s32 G64RulesTurn(s32 p, f32 angle);
/* 1 when player p's glove has its ball: holds it, bounces it, or walks on it. -1 for a player who isn't here. */
s32 G64RulesHasBall(s32 p);
/* One life fewer for player p, down to 0. 1 when a life was taken. */
s32 G64RulesTakeLife(s32 p);

/* The game's side. G64RulesBlocks: 1 when the hand must not start this action now (ConditionsMet in hand.c).
   G64RulesNoCheckpoints: 1 while the checkpoints take no touch (CheckRestartGate in platform.c). G64RulesProxies:
   once a frame after the players' proxies (main.c, GraphicsStep): the lines' ends. G64RulesDraw: in the world's
   drawing, after a script's surface. G64RulesTint: a ball's color for DrawActor, or 0. G64RulesFree: the level's
   memory is freed. */
s32 G64RulesBlocks(s32 action);
s32 G64RulesNoCheckpoints(void);
void G64RulesProxies(void);
void G64RulesDraw(void);
u32 G64RulesTint(struct Actor *a);
void G64RulesFree(void);
/* A number for the comparison between machines. 0 while no script has used these calls. */
u32 G64RulesHash(void);

#endif
