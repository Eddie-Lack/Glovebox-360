/* The pause menu's styles (docs/playing-online.md, "The pause menu"): how the pane looks. A style only draws. Each
 * style has the same rows, the same choices and the same inputs; the menu's state is netplay.c's, and no style
 * reads or writes the game. The Glover style is the game's own pane, drawn by the game (G64PaneView, weemitt's
 * g64players.c). The others are drawn over the picture by the window (weemitt's src/port/g64pausestyles.cpp).
 *
 * The layout is in the game's 320 by 240 picture, as the mouse's points are (netplay_pause_mouse). Pure functions:
 * no game, no window. */
#ifndef G64_PAUSESTYLE_H
#define G64_PAUSESTYLE_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    G64_PAUSE_GLOVER,  /* the game's own green pane: the default */
    G64_PAUSE_PIXEL,   /* an 8-bit era style: blocky letters, a hard frame, four colors */
    G64_PAUSE_SIXTEEN, /* a 16-bit era style: a blue window with a bevel and a pointing hand */
    G64_PAUSE_POLYGON, /* a 3D-era style: a tilted slab with chrome edges and a spinning gem */
    G64_PAUSE_MODERN,  /* a modern clean style: a dark card, a thin accent and a pill for the choice */
    G64_PAUSE_FUTURE,  /* a future style: a glowing holographic grid with scan lines and brackets */
    G64_PAUSE_DELUXE,  /* the deluxe style: everything at once, and a hub of options that do nothing */
    G64_PAUSE_STYLES
};

/* The style's name, as the Appearance section shows it (in capitals). */
const char *g64_pause_style_name(int style);

/* Where a pane's rows are. The pane's box is x0, y0 to x1, y1. Row i's band (the part a click picks) is rowTop +
   i * rowStep to that plus rowStep, between x0 and x1; its text's middle is rowStep / 2 below the band's top. The
   title's middle is at titleY. */
typedef struct {
    float x0, y0, x1, y1;
    float rowTop, rowStep;
    float titleY;
} g64_pause_geom;

/* The layout of a pane with count rows (1 to 7), with a value on each row or not, in a style. The Glover style's is
   the game's own pane (G64PaneHeight, G64PaneWidth): 175 or 260 wide round 160, 110. */
void g64_pause_layout(int style, int count, int values, g64_pause_geom *g);
/* The row of the pane at the point x, y of the picture, or -1. */
int g64_pause_row(const g64_pause_geom *g, float x, float y);

#ifdef __cplusplus
}
#endif

#endif
