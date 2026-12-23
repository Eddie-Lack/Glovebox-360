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

/* The level's gravity in percent of its own: 25, 50, 100, 200 or 400. 100 gives the level its own back, to the bit.
   A puzzle that sets the gravity while it is changed sets the level's own: the percent applies to the new value. */
void G64ChaosGravity(s32 percent);
/* Low gravity: G64ChaosGravity(50) or (100). */
void G64ChaosLowGravity(s32 on);
/* A reversed stick: while on, every player's stick and d-pad point the other way (ReadController, controller.c). */
void G64ChaosReverseStick(s32 on);
s32 G64ChaosReversed(void);
/* A slippery floor: while on, every ground is as slippery as ice. Water, death and harm keep their terrain. */
void G64ChaosSlippery(s32 on);
/* The enemies' updates in each frame (main.c): G64_CHAOS_ENEMIES_NORMAL is the game's one. */
enum {
    G64_CHAOS_ENEMIES_NORMAL,
    G64_CHAOS_ENEMIES_FROZEN, /* none */
    G64_CHAOS_ENEMIES_SLOW,   /* one in every second frame */
    G64_CHAOS_ENEMIES_FAST,   /* two */
    G64_CHAOS_ENEMIES_HYPER,  /* three */
    G64_CHAOS_ENEMIES_KINDS
};
void G64ChaosEnemySpeed(s32 kind);
/* Fast enemies: G64ChaosEnemySpeed(FAST) or (NORMAL). */
void G64ChaosFastEnemies(s32 on);
s32 G64ChaosEnemiesTwice(void);
/* How many times UpdateEnemies runs in this frame: 1 without a change. */
s32 G64ChaosEnemyRuns(void);
/* A spell of the game's for player p, for that many frames: G64_CHAOS_SPELL_HERCULES and the others below. 1 when it
   began now. With 0 frames, a spell that player has ends now. */
enum {
    G64_CHAOS_SPELL_HERCULES,
    G64_CHAOS_SPELL_SPEED,
    G64_CHAOS_SPELL_FROG,
    G64_CHAOS_SPELL_BOOMERANG,
    G64_CHAOS_SPELL_VANISH,
    G64_CHAOS_SPELLS
};
s32 G64ChaosSpell(s32 player, s32 kind, s32 frames);
/* The Hercules spell: G64ChaosSpell(p, G64_CHAOS_SPELL_HERCULES, frames). */
s32 G64ChaosBigGlove(s32 player, s32 frames);
/* 1 when player p's glove stands on something, 0 when not, -1 when the player has no glove here. */
s32 G64ChaosOnGround(s32 player);

/* Every glove's moves in percent of the game's own, 25 to 200 each: speed (walking, running, rolling), jump and ball
   (throws, slaps, bounces). 100 is the game's own. They multiply a player's boosts (g64mods.c, G64BoostScale). */
void G64ChaosMoveScale(s32 speed, s32 jump, s32 ball);
s32 G64ChaosMovePercent(s32 kind);
/* While on, nothing hurts a glove (HurtHand in hand.c). A fall still kills it. */
void G64ChaosNoHurt(s32 on);
s32 G64ChaosNoHurtNow(void);
/* A cheat of the game's list for everyone, without its flash and message (g64cheats.c, G64CheatQuiet): BIG BALL (9),
   FISH EYE (10) and MAD GARIBS (13). Off turns it off only when this turned it on. */
void G64ChaosCheat(s32 num, s32 on);

/* The players' controllers, as the game gets them. G64ChaosInputBegin runs once before each frame's inputs and
   gives 1 when an input effect is on; G64ChaosGameInput then changes one player's buttons and stick. The kinds: */
enum {
    G64_CHAOS_INPUT_NONE,
    G64_CHAOS_INPUT_SWAP_AB,
    G64_CHAOS_INPUT_SWAP_BZ,
    G64_CHAOS_INPUT_INVERT_X,
    G64_CHAOS_INPUT_INVERT_Y,
    G64_CHAOS_INPUT_SIDEWAYS,
    G64_CHAOS_INPUT_DRIFT,
    G64_CHAOS_INPUT_LAG,
    G64_CHAOS_INPUT_GHOST,
    G64_CHAOS_INPUT_NO_A,
    G64_CHAOS_INPUT_NO_B,
    G64_CHAOS_INPUT_HICCUPS,
    G64_CHAOS_INPUT_TIPTOE,
    G64_CHAOS_INPUT_FULL,
    G64_CHAOS_INPUT_DPAD,
    G64_CHAOS_INPUT_NO_C,
    G64_CHAOS_INPUT_SPIN,
    G64_CHAOS_INPUT_AUTO_RUN,
    G64_CHAOS_INPUT_STICKY,
    G64_CHAOS_INPUT_SHUFFLE,
    G64_CHAOS_INPUT_STUTTER,
    G64_CHAOS_INPUT_BUNNY,
    G64_CHAOS_INPUT_EIGHT,
    G64_CHAOS_INPUT_RED_LIGHT,
    G64_CHAOS_INPUT_NO_Z,
    G64_CHAOS_INPUT_KINDS
};
void G64ChaosInput(s32 kind);
s32 G64ChaosInputKind(void);
s32 G64ChaosInputBegin(void);
void G64ChaosGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY);
/* Red Light: 1 while the light is red (the stick and buttons do nothing), 0 while green or with another kind. */
s32 G64ChaosRedLight(void);

/* What every machine draws. The kinds up to G64_CHAOS_VIEW_DRAWN change only the view of a player that the client
   draws (G64ChaosView, g64camera.c), on a copy of the state that it loads again after the draw. The others change
   how the game draws gloves, balls and enemies (DrawActor in object.c): G64ChaosDrawScale and G64ChaosTint. */
enum {
    G64_CHAOS_VIEW_NONE,
    G64_CHAOS_VIEW_MIRROR,
    G64_CHAOS_VIEW_UPSIDE_DOWN,
    G64_CHAOS_VIEW_ROLL,
    G64_CHAOS_VIEW_TILT,
    G64_CHAOS_VIEW_ZOOM,
    G64_CHAOS_VIEW_FAR,
    G64_CHAOS_VIEW_CLOSE,
    G64_CHAOS_VIEW_BIRD,
    G64_CHAOS_VIEW_WORM,
    G64_CHAOS_VIEW_SPIN,
    G64_CHAOS_VIEW_SHAKE,
    G64_CHAOS_VIEW_SWAY,
    G64_CHAOS_VIEW_TINT,
    G64_CHAOS_VIEW_NO_HUD,
    G64_CHAOS_VIEW_SLEEPY,
    G64_CHAOS_VIEW_LIGHTS_OUT,
    G64_CHAOS_VIEW_DRAWN, /* the first kind that the game's draw does */
    G64_CHAOS_VIEW_TINY_GLOVES = G64_CHAOS_VIEW_DRAWN,
    G64_CHAOS_VIEW_HUGE_GLOVES,
    G64_CHAOS_VIEW_FLAT_GLOVES,
    G64_CHAOS_VIEW_LONG_GLOVES,
    G64_CHAOS_VIEW_TINY_BALLS,
    G64_CHAOS_VIEW_NO_GLOVES,
    G64_CHAOS_VIEW_GIANT_ENEMIES,
    G64_CHAOS_VIEW_TINY_ENEMIES,
    G64_CHAOS_VIEW_NO_ENEMIES,
    G64_CHAOS_VIEW_FLAT_ENEMIES,
    G64_CHAOS_VIEW_RAINBOW,
    G64_CHAOS_VIEW_WOBBLY,
    G64_CHAOS_VIEW_KINDS
};
void G64ChaosSetView(s32 kind, u32 rgb);
s32 G64ChaosViewKind(void);
u32 G64ChaosViewColor(void);
/* 1 while the view is drawn mirrored (gfx_set_mirror). */
s32 G64ChaosMirror(void);
/* 1 when the game's draw changes the sizes of gloves, balls or enemies (G64ChaosDrawScale). */
s32 G64ChaosDrawsActors(void);
/* An actor's size in the draw, on each axis: 1 without a change. */
void G64ChaosDrawScale(struct Actor *actor, f32 *x, f32 *y, f32 *z);
/* A glove's or ball's color in the draw, 0xRRGGBB, or 0 for none. */
u32 G64ChaosTint(struct Actor *actor);

/* Once a frame, before the script runs: the last frame's scale request ends, and a changed gravity follows a puzzle. */
void G64ChaosFrame(void);
/* Every effect ends, and the values it changed come back: the script that set them has stopped. The seed and a scale
   request stay. A level that starts again in the same game keeps the effects: its script goes on and ends them. */
void G64ChaosClear(void);
/* A number for the comparison between machines: 0 while no script has used these calls. */
u32 G64ChaosHash(void);

#endif
