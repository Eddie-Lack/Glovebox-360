/* g64coopdx: the basketball arena's drawing (g64arena.c). */
#ifndef G64ARENA_H
#define G64ARENA_H

#include "common.h"

/* 1 while port_game_draw_view (src/port/frame.c) draws a view. Its writes to the game's memory are thrown away after
   it. A simulated step and a frame run again leave it at 0. */
extern s32 g64ViewDraw;

/* What the arena shows of the match. The crowd and the boards follow these alone. */
typedef struct G64ArenaMatch {
    s32 frame;              /* the match's frame */
    s32 phase;              /* G64_HOOPS_TIPOFF to G64_HOOPS_GAMEOVER (g64hoops.h) */
    s32 score[2];
    s32 evKind, evTeam, evFrame; /* the last event (G64HoopsEvent) */
} G64ArenaMatch;

/* Puts the arena's one call in the game's display list. The basketball mode's draw calls it in every step while the
   match runs. In a view draw the call goes to a list built just now; in any other step it goes to a list that does
   nothing. */
void G64ArenaCall(const G64ArenaMatch *m);

/* What this machine's view draws: 0 nothing, 1 the arena, 2 the arena without its crowd. It is read only in a view
   draw. */
void G64ArenaSetShow(s32 show);

/* This machine's scorebug style, G64_HUD_OFF to G64_HUD_RETRO (g64hoopshud.h); G64_HUD_CORNER until it is set.
   It lives with the arena's lists, outside the game's memory and its saved states. It is read only in a view draw. */
void G64ArenaSetHud(s32 style);
s32 G64ArenaHud(void);
/* How much wider than 4:3 this machine's window draws the view (1 for 4:3, the default). It lives with the arena's
   lists, outside the game's memory and its saved states. It is read only in a view draw. */
void G64ArenaSetWide(f32 wide);
f32 G64ArenaWide(void);
/* The scorebug's draws: counted in each view that drew one. G64ArenaHudViews is for tests. */
void G64ArenaHudDrawn(void);
s32 G64ArenaHudViews(void);

/* For tests: the lists built in view draws, and the calls made from other steps. */
void G64ArenaTestCounts(s32 *views, s32 *steps);

#endif
