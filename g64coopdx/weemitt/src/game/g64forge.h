/* g64coopdx: the Forge, an editor inside the running game (docs/forge.md of the Forge's repository).
 *
 * Edit mode: a player who edits is parked. Their glove, ball and cameras stand G64_FORGE_PARK_LIFT above the level,
 * and the game runs no part of the frame for them (g64players.c). They come back at a place the edit names.
 *
 * Objects: a platform, an enemy, a garib or a pick-up that the game made from the level file. A ref names one: its
 * kind in the top 4 bits and its place in the game's list of that kind in the low 12. Every machine has the same
 * lists at the same frame, so a ref names the same object everywhere.
 *
 * Every function that changes the game is called from a session event at a confirmed frame (src/client/instances.c),
 * or on a view's copy of the state that is loaded again after the draw. They use no library math: every machine
 * computes the same bits. */
#ifndef G64FORGE_H
#define G64FORGE_H

#define G64_FORGE_PARK_LIFT 1000000.0f
/* The farthest place an edit may name, on each axis. */
#define G64_FORGE_MAX_COORD 100000.0f

#define G64_FORGE_PLATFORM 0
#define G64_FORGE_ENEMY 1
#define G64_FORGE_GARIB 2
#define G64_FORGE_PICKUP 3
#define G64_FORGE_KINDS 4
#define G64_FORGE_MAX_INDEX 4096
#define G64_FORGE_REF(kind, index) ((u16)(((kind) << 12) | (index)))

#define G64_FORGE_MOVABLE 1
#define G64_FORGE_TURNABLE 2
#define G64_FORGE_PATH 4   /* a platform that follows a path: its anchor is the first path point */
#define G64_FORGE_STATIC 8 /* a platform whose collision faces the game built once */

typedef struct G64ForgeObject {
    u16 ref;
    u8 kind;
    u8 flags;      /* G64_FORGE_MOVABLE and the others */
    s32 type;      /* the actor's type (enum ActorType), a garib's or a pick-up's type */
    f32 anchor[3]; /* the place a move sets: one that the object's own motion doesn't change */
    f32 draw[3];   /* where the object is now */
    f32 radius;
    f32 qy, qw;    /* a platform's turn about the vertical axis, as a quaternion's y and w */
    f32 yaw;       /* an enemy's turn, in radians */
    char name[20];
} G64ForgeObject;

/* Parks a player, by number. Returns 0, and changes nothing, for a player who isn't in play: not in this game,
   parked already, dying, held, in a cameo, or before the level's opening has ended. */
s32 G64ForgePark(s32 player);
/* 1 when G64ForgePark would park the player now. It only reads. */
s32 G64ForgeCanPark(s32 player);
/* Brings a parked player back with the glove at a place. Returns 0 for a player who isn't parked. */
s32 G64ForgeUnpark(s32 player, f32 x, f32 y, f32 z);
s32 G64ForgeParked(s32 player);
/* 1 when the player in the game's own variables is parked (main.c). */
s32 G64ForgeGlobalsParked(void);
/* Moves an object's anchor to a place, for a parked player. Returns 0, and changes nothing, for a ref that names
   no movable object, a place out of range, or a player who isn't parked. */
s32 G64ForgeMove(s32 player, u16 ref, f32 x, f32 y, f32 z);
/* Turns an object about the vertical axis: a platform to the quaternion (0, qy, 0, qw), an enemy to yaw. */
s32 G64ForgeTurn(s32 player, u16 ref, f32 qy, f32 qw, f32 yaw);
/* The level's objects, for picking and the panel. They only read. */
s32 G64ForgeObjects(G64ForgeObject *out, s32 max);
s32 G64ForgeFind(u16 ref, G64ForgeObject *out);

#endif
