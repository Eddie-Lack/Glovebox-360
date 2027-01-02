/* g64coopdx: the custom option CHRISTMAS (g64xmas.c; the option is in g64customdef.h). Every level looks and plays as
   the game's own Prehistoric 1: snow lies on the ground, the game's snow falls, and ice covers the water. The option
   counts when a level loads: a change during a level shows in the next level. With the option off nothing here
   changes the game. */
#ifndef G64XMAS_H
#define G64XMAS_H

#include "common.h"
#include "actor.h"
#include "water.h"

/* The level that loads now takes the option (G64LoadPackBanks in g64packbanks.c calls it first). Returns 1 when the
   level needs the Prehistoric world's banks for the snow: the option is on and the level isn't of that world. */
s32 G64XmasLoad(s32 num);
/* 1 while the level has the option. */
s32 G64Xmas(void);
/* The level's file has been read and the planes are made (parse.c). */
void G64XmasParsed(void);
/* The level starts: the game's snowfall (game.c, after its own weather). */
void G64XmasWeather(void);

/* Ice covers the water. The water's actor keeps its faces, and those that point up are the ice: an actor stands on
   it as on the ground, and one that comes from below passes, as through any face of the game. A thin section lies
   above each platform, pick-up and garib under the ice. It breaks as Prehistoric 1's ice does, under a slam of the
   glove or of the ball, and leaves a hole to the water. */
/* 1 when the actor's faces are made for collisions (parse.c). */
s32 G64XmasIce(Actor *actor);
/* Takes a water's actor with its faces made. Returns 0 when the faces aren't needed. */
s32 G64XmasIceAdd(Actor *actor);
/* 1 when the water doesn't touch the actor: it is above the ice, away from a hole (water.c). */
s32 G64XmasIced(Water *water, Actor *actor);
/* The water's level went down by this much (water.c). */
void G64XmasIceMoved(Water *water, f32 down);
/* 1 when the contact at this point of the face is in a hole (collision.c). */
s32 G64XmasIceHole(CollFace *face, Vec3 *at);
/* An actor touched the face at this point (collision.c). */
void G64XmasIceHit(Actor *actor, CollFace *face, Vec3 *at);
/* Thin section k: x, y, z and the radius, negative when broken, or 0 when the section isn't of this water's actor
   (NULL: any). Returns 0 past the last. */
s32 G64XmasThin(Actor *actor, s32 k, f32 *out);
/* For tests: how many waters have ice. */
s32 G64XmasIceCount(void);

/* The renderer's marks around an actor's draw (object.c): 0 none, 1 snow, 2 ice. */
s32 G64XmasDrawKind(Actor *actor);

#endif
