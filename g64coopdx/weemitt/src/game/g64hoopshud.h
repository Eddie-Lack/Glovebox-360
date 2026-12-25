/* g64coopdx: the basketball mode's scorebug (g64hoopshud.c). Each machine draws its own style, in its view draws
   only (g64arena.h, g64ViewDraw). Its writes to the game's memory are thrown away after the view. */
#ifndef G64HOOPSHUD_H
#define G64HOOPSHUD_H

#include "common.h"

struct Text;

/* The styles, as options.txt keeps them. The Player window lists them from Corner to Off. */
enum { G64_HUD_OFF, G64_HUD_CORNER, G64_HUD_BAR, G64_HUD_ARCADE, G64_HUD_RETRO, G64_HUD_STYLES };

/* What the scorebug shows of the match. g64hoops.c fills it from the match's state. */
typedef struct G64HudMatch {
    s32 frame;
    s32 phase;    /* G64_HOOPS_TIPOFF to G64_HOOPS_GAMEOVER (g64hoops.h) */
    s32 overtime; /* 1 in the overtime */
    s32 clock, shotClock; /* frames left, 20 a second */
    s32 score[2];
    s32 holder;   /* the team that holds the ball, or -1 */
    s32 power[2][5]; /* the power-ups that each team's entities show, 0 for none, at most 5 (4 but in 5 on 5) */
    s32 evKind, evPlayer, evTeam, evValue, evFrame; /* the latest event (G64HoopsEvent) */
    s32 bkKind, bkTeam, bkFrame; /* the latest basket: its event's kind (0 for none), its team and its frame */
    s32 winner;
    u32 color[2]; /* the teams' colors, 0xRRGGBB */
    u32 powerColor[6];
    s32 style;         /* 0 the arcade game, 1 the sim (g64hoops.c, G64SetHoopsStyle) */
    s32 period;        /* the sim's period: 1 to 4, then the overtimes */
    s32 bonus[2];      /* the sim: 1 while the other team's fouls give this team free throws */
    s32 shotShowUnder; /* the sim: the shot clock shows under this many frames */
} G64HudMatch;

/* Draws this machine's scorebug. PrintOverlays (overlay.c) calls it through G64HoopsHud (g64hoops.c), in a view draw
   only. It does nothing for G64_HUD_OFF. */
void G64HudDraw(const G64HudMatch *m);

/* 1 when this machine shows a scorebug and the match runs. The board's text then isn't drawn (g64hide.c). */
s32 G64HudOn(void);

/* The name of the latest event's player, as the client knows it (netplay.c), before a view's draw. "" for none:
   the scorebug then names the team. */
void G64HudName(const char *name);

/* Texts made for a view with a side of the screen (-1 left, 0 middle, 1 right) and the flat look (prim color times the
   font's alpha). text.c asks for each text in a view draw; 9 means none. G64HudTextsDone forgets them at the view's
   end. */
void G64HudTextMark(struct Text *t, s32 side, s32 flat);
s32 G64HudTextSide(struct Text *t);
s32 G64HudTextFlat(struct Text *t);
void G64HudTextsDone(void);

/* The legend's lowest line (g64hide.c): it moves up over the Bar style. */
s32 G64HudLegendBottom(void);

/* A dark plate in the game's 320 by 240 points under a text of this view, with its side of the screen (as above).
   g64hide.c gives one for the board and one for the legend while the match runs. G64HudPlates draws them in the
   view's draw, under the scorebug, and forgets them; it returns 1 if it drew any. */
void G64HudPlate(f32 x0, f32 y0, f32 x1, f32 y1, s32 side);
s32 G64HudPlates(void);

#endif
