/* g64coopdx: practice's tools that change only this machine's picture (g64prview.c; docs/console-faithful.md,
   milestone 13): Hide objects and Fog. They are ports of the practice ROM's hide.c and its fog switch. They act only
   in a view draw (g64ViewDraw), whose writes to the game's memory are thrown away. The switches are plain globals
   outside the game's memory: no savestate and no hash holds them. Only plain C types: src/client/netplay.c includes
   this file too. */
#ifndef G64PRVIEW_H
#define G64PRVIEW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The kinds of objects that Hide objects can leave out of the picture: bits of G64PracticeViewSet's hide. */
enum {
    G64_HIDE_LANDSCAPE, /* landscape actors that collide (actor flags without 4) */
    G64_HIDE_SCENERY,   /* landscape that does not collide (flag 4), and cameos */
    G64_HIDE_WATER,
    G64_HIDE_PLATFORMS,
    G64_HIDE_GLOVE,
    G64_HIDE_BALL, /* the ball, its three copies and its plasters */
    G64_HIDE_ENEMIES, /* enemies and the shots of the bullet list */
    G64_HIDE_COLLECT, /* pick-ups, the power-up that orbits the glove or ball, garibs */
    G64_HIDE_DEBRIS,  /* debris and particles */
    G64_HIDE_SKY,     /* the backdrops */
    G64_HIDE_HUD,     /* the game's counters (PrintStats) */
    G64_HIDE_SHADOWS,
    G64_HIDE_FOOTPRINTS, /* footprints and blast rings */
    G64_HIDE_TRAILS,     /* blurs */
    G64_HIDE_LIGHTNING,
    G64_HIDE_KINDS
};

/* This machine's switches for the next view draw: hide, a G64_HIDE_ bit for each kind; fogOff 1 draws the level
   without its fog. Call it just before the view draw: the load of the game's state after it sets them back. */
void G64PracticeViewSet(unsigned hide, int fogOff);

/* What the view draw that just ended hid: actors, sprites and display list commands turned into no-ops. Read it
   before the game's state is loaded again. */
typedef struct {
    int actors, sprites, commands, fogOff;
} G64HideStats;
void G64PracticeHideStats(G64HideStats *out);

/* The game's counters for the timing strip: frameCount2, frameCount, dispFrameCount, gameInfo's mode and level, and
   desiredFrameRate. It only reads. */
void G64PracticeCounters(int out[6]);

/* For the frame log: controller 1 as the game read it on the last frame (held, pressed and latched buttons as CONT_
   bits), and the glove's action, action time, action lock and no-control timer. It only reads. */
void G64PracticePadState(int out[7]);

#ifdef __cplusplus
}
#endif

#ifdef G64PRVIEW_GAME
/* The game's side (object.c, overlay.c, main.c and src/port/frame.c). from is glistp before the game's call. */
struct Actor;
struct GameSprite;
struct Object;
/* The start of a view draw: a new count, and the fog switch. */
void G64PracticeViewBegin(void);
/* After DrawActor's TransformAndDrawObject. */
void G64PracticeHideActor(struct Actor *actor, struct Object *obj, Gfx *from);
/* After PrintSprite. */
void G64PracticeHideSprite(struct GameSprite *sprite, Gfx *from);
/* After the backdrops, shadows, footprints, lightning or blurs: kind is their G64_HIDE_ kind. */
void G64PracticeHideCall(int kind, Gfx *from);
/* After PrintStats. */
void G64PracticeHideStatsDrawn(Gfx *from);
#endif

#endif
