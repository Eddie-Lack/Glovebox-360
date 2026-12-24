/* g64coopdx: the start screen of the online program, drawn by the game's title screen (g64title.c). */
#ifndef G64TITLE_H
#define G64TITLE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The rows that Glover's bars show at once. A page with more rows shows a window of them, which the launcher moves
   (g64launcher.cpp). The menu's other styles show more: G64TitleRowsShown gives the number for the style that is
   set, G64_TITLE_ROWS_MAX at most. */
#define G64_TITLE_ROWS 5
#define G64_TITLE_ROWS_MAX 15
/* The menu's styles: Glover's bars, a list on dark glass, slanted bands, a grid of tiles, and a wheel with the chosen
   row large in its middle. A style changes the look of the menu's layout only (G64TitleLayout). */
enum {
    G64_TITLE_STYLE_GLOVER,
    G64_TITLE_STYLE_LIST,
    G64_TITLE_STYLE_BANDS,
    G64_TITLE_STYLE_TILES,
    G64_TITLE_STYLE_WHEEL,
    G64_TITLE_STYLES
};
void G64TitleStyle(int style);
/* The rows a page shows at once in the style that is set. */
int G64TitleRowsShown(void);
/* The columns the page's rows stand in: more than 1 when the page shows the grid of tiles. Up and down then move a
   whole line of tiles, and left and right move to the tile beside. Ask after the page's rows and panels are set. */
int G64TitleColumns(void);
/* 1 when the style keeps the chosen row in the middle of the rows it shows (the wheel). */
int G64TitleCentered(void);
/* A row's flags: grayed out, a value that left and right change, and a value that the player types (the chosen
   one shows a blinking mark). */
#define G64_TITLE_OFF 1
#define G64_TITLE_ARROWS 2
#define G64_TITLE_TEXT 4
/* A value that doesn't fit is cut at a word, with "..." after it, and the row keeps its letters' size. A row without a
   value loses its last words. */
#define G64_TITLE_CUT 8
/* A value in the Forge's orange: a level pack that stays on this machine. */
#define G64_TITLE_HERE 16
/* The value keeps its letters' case: the font has capitals only, so a small letter is drawn as a smaller capital. */
#define G64_TITLE_CASE 64
/* A color that the player chose: this bit plus 0xRRGGBB (the session's G64_COLOR_SET). */
#define G64_TITLE_COLOR_SET 0x1000000u

/* Turns the start screen on or off. While it's on, the title screen shows the page and ignores the controller. */
void G64TitleOn(int on);
/* 1 once the title screen shows the start screen's page. */
int G64TitleReady(void);
/* Starts a new page with a heading (empty for none). The rows, notes and big text that follow belong to it. */
void G64TitlePage(const char *heading);
void G64TitleRow(const char *label, const char *value, int flags);
/* The last row is a slider: a track under its value, filled to permille (0 to 1000). */
void G64TitleRowFill(int permille);
/* The fill that a click at x on row's slider asks for (0 to 1000), or -1 when the row has none or x is off its
   track. */
int G64TitleFillAt(int row, float x);
void G64TitleSelect(int row);
/* A line of small text below the rows, in the color 0xRRGGBB. */
void G64TitleNote(const char *text, unsigned rgb);
/* Large text below the rows, such as a room code. */
void G64TitleBig(const char *text);
/* The menu's layout (1): the page's name at the top left, the bars below it at the left, panels at the right and a
   tag at the top right, over a level that the program draws first. 0 is the first start screen's layout. */
void G64TitleLayout(int menu);
/* A panel at the right, with a heading. The large text and the rows that follow belong to it. A row has a text, a tag
   at its right ("" for none) and a mark: 0, or G64_TITLE_COLOR_SET plus 0xRRGGBB for a colored mark at its left.
   G64TitlePage takes the panels away. */
void G64TitlePanel(const char *heading);
void G64TitlePanelBig(const char *text);
/* A paragraph under the last panel's heading, wrapped to the panel's width. */
void G64TitlePanelText(const char *text);
void G64TitlePanelRow(const char *text, const char *tag, unsigned mark);
/* The menu's layout shows the glove and the ball at the right (1), or not (0). G64TitlePage hides them. */
void G64TitleGlove(int on);
/* The small tag at the top right: the name of the level behind the page. */
void G64TitleTag(const char *text);
/* The small text at the bottom left: the program's version. An empty text shows none. */
void G64TitleVersion(const char *text);
/* The mouse. G64TitleHit gives the row whose bar is at (x, y) in the 320x240 picture, as the frame drawn last showed
   it, or -1. On a row whose value left and right change, *part is -1 near the tile's left end (the minus), 1 near
   its right end (the plus), and 0 between them. It gives G64_TITLE_HIT_BACK on BACK, above the page's name. G64TitlePointer makes the pointer (the glove beside the chosen bar) stand at (x, y), or
   (on 0) glide back to the chosen bar. */
#define G64_TITLE_HIT_BACK (-2)
int G64TitleHit(float x, float y, int *part);
void G64TitlePointer(int on, float x, float y);
/* A test: on, the glove and the ball stand still, turned by angle (radians); 0 at the start. */
void G64TitleTurn(int on, float angle);
/* The page has rows above the window (up 1) or below it (down 1), which the player reaches by scrolling. The menu's
   layout then shows a small arrow at the left of the first or the last bar. first is the number of rows above the
   window: a tile keeps its color while the page scrolls. G64TitlePage takes them away. */
void G64TitleScroll(int up, int down, int first);
/* Draws the arrows of a list that scrolls, in the 320x240 picture: an arrow that points up with its tip at (x, upY)
   when up is 1, and one that points down with its tip at (x, downY) when down is 1. Each is w points wide and h
   high, in the color 0xRRGGBB at alpha. It sets its own render mode and puts the Gfx at the game's glistp: call it
   where the game builds its display list, after the 3D parts (as G64TitlePanelsDraw is). */
void G64ScrollArrows(float x, float upY, float downY, int up, int down, float w, float h, unsigned rgb, int alpha);
/* The on-screen keyboard (src/client/osk.h) at the right, in place of the panels, until the next G64TitlePage: a
   heading, the text and the keys. G64_TITLE_CASE in the heading's flags draws the text's small letters small. Each
   key has its row, its label and flags: the chosen key, a small letter, and a key of the last row, whose keys share
   its width. */
#define G64_TITLE_KEY_CHOSEN 1
#define G64_TITLE_KEY_SMALL 2
#define G64_TITLE_KEY_WIDE 4
void G64TitleKeyboard(const char *heading, const char *text, int flags);
void G64TitleKeyboardKey(int row, const char *label, int flags);
/* The player's glove and ball colors (0, or G64_TITLE_COLOR_SET plus 0xRRGGBB), each with the number of the model
   the player chose for it (g64models.h). */
void G64TitleColors(unsigned glove, unsigned ball);
/* 1 when both of the game's fonts draw the character (a lowercase letter counts as its capital). The start screen
   takes only these in a name or a title: other players see them in the large and the small font. */
int G64TitleDrawable(char c);

#ifdef __cplusplus
}
#endif

#endif
