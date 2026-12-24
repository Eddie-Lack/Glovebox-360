/* g64coopdx: the hunter, a dark glove that chases the players for a game mode (g64hunter.c; the packs Hunter 1 to 6
   and Horror in packs-extra/ of the repository around this copy of weemitt; docs/scripts.md, "Calls for the hunter"). */
#ifndef G64HUNTER_H
#define G64HUNTER_H

struct Actor;

/* Up to G64_HUNTERS hunters. Hunter k with a difficulty from 1 to 6 starts at a place, and waits there for wait
   frames, 0 to G64_HUNTER_MAX_WAIT. Difficulty 0 removes it. */
#define G64_HUNTERS 4
#define G64_HUNTER_MAX_WAIT 1200
void G64SetHunter(s32 k, s32 difficulty, f32 x, f32 y, f32 z, s32 wait);
/* The ground's height under a place: 1 and the height, or 0 with no ground under it. */
s32 G64HunterGround(f32 x, f32 y, f32 z, f32 *groundY);
/* 1 when no collision face of the level or of a platform lies between a and b. */
struct Vec3;
s32 G64HunterClear(const struct Vec3 *a, const struct Vec3 *b);
/* The collision faces that the last such look read, and the objects it passed by. */
s32 G64HunterClearWork(void);
/* 1 and the hunter's place while hunter k is there. */
s32 G64HunterPosition(s32 k, f32 *x, f32 *y, f32 *z);
/* The player hunter k chases, or -1. */
s32 G64HunterTarget(s32 k);
/* The player in play whose glove touches hunter k now, or -1. The target first. */
s32 G64HunterTouch(s32 k);
/* A player who is out: the game takes no input from them, the hunters don't chase them, and their glove is gray.
   G64HunterOutBits gives them, a bit each (src/rollback/engine_game.c reads it). */
void G64SetOut(s32 player, s32 out);
s32 G64PlayerOut(s32 player);
u32 G64HunterOutBits(void);
/* The fog that a script sets: it starts at fogStart and is whole at fogEnd, both 0 to 1000 as the game's fog, in a color
   0xRRGGBB. on 0 gives the level's own fog back. */
void G64SetHunterFog(s32 on, s32 fogStart, s32 fogEnd, u32 rgb);

/* The game's side, called from g64mods.c: the step before the script runs, the actors after the players' proxies, the
   eyes in the world's drawing, the level's end, the tint of the hunter's and the out players' gloves (0 for another
   actor), and the hunter's part of the hash (0 while no script used it). */
void G64HunterFrame(void);
void G64HunterProxies(void);
void G64HunterDraw(void);
void G64HunterFree(void);
u32 G64HunterTint(struct Actor *a);
u32 G64HunterHash(void);

#endif
