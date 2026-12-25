/* The practice menu of Singleplayer's practice sessions (docs/console-faithful.md, milestone 11): the practice ROM's
 * menu, ported from its practice/src/menu.c, text.c and font.c. No game, no network, no window.
 *
 * The menu moves with the N64's buttons, once a game frame, as on the console. It draws into a list of rectangles
 * and lines of text on the N64's 320 by 240 screen (pr_draw). The window draws that list over the game's picture
 * with the practice ROM's 5 by 7 font (weemitt/src/port/menu.cpp). The pages themselves are in prmenus.c. */
#ifndef G64_PRMENU_H
#define G64_PRMENU_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The N64's buttons, as the game's controller has them. */
#define PR_A 0x8000
#define PR_B 0x4000
#define PR_Z 0x2000
#define PR_START 0x1000
#define PR_UP 0x0800
#define PR_DOWN 0x0400
#define PR_LEFT 0x0200
#define PR_RIGHT 0x0100
#define PR_L 0x0020
#define PR_R 0x0010
#define PR_CUP 0x0008
#define PR_CDOWN 0x0004
#define PR_CLEFT 0x0002
#define PR_CRIGHT 0x0001
#define PR_C_ALL (PR_CUP | PR_CDOWN | PR_CLEFT | PR_CRIGHT)

/* The font: the characters 0x20 to 0x7F, 5 by 7 pixels and a row for descenders. Bit 4 of a row is its left
 * pixel. A character is 6 pixels wide with its gap. */
#define PR_FONT_FIRST 0x20
#define PR_FONT_COUNT 96
#define PR_FONT_HEIGHT 8
#define PR_TEXT_ADVANCE 6
extern const uint8_t pr_font[PR_FONT_COUNT][PR_FONT_HEIGHT];
/* The width of a line of text in pixels. */
int pr_text_width(const char *s);

/* What the menu draws: rectangles and lines of text, in pixels of the 320 by 240 screen. A color is 0xRRGGBBAA.
 * Text has a shadow one pixel right and below in black with the text's alpha, when shadow is 1. */
#define PR_DRAW_MAX 768
#define PR_DRAW_TEXT 48
typedef struct {
    uint8_t text; /* 0 a rectangle from x0, y0 to x1, y1 (not included); 1 text at x0, y0 */
    uint8_t shadow;
    int16_t x0, y0, x1, y1;
    uint32_t rgba;
    char s[PR_DRAW_TEXT];
} pr_draw_item;
typedef struct {
    int count;
    int shadow; /* the shadow of the text added next */
    pr_draw_item item[PR_DRAW_MAX];
} pr_draw;
void pr_draw_clear(pr_draw *d);
void pr_draw_rect(pr_draw *d, int x0, int y0, int x1, int y1, uint32_t rgba);
void pr_draw_text(pr_draw *d, int x, int y, uint32_t rgba, const char *s);

/* The kinds of rows, as in the practice ROM. */
enum {
    PR_ITEM_SUBMENU, /* opens another menu */
    PR_ITEM_TOGGLE,  /* a uint8_t that is 0 or 1 */
    PR_ITEM_CHOICE,  /* a uint8_t that picks one of several names */
    PR_ITEM_NUMBER,  /* a uint8_t between min and max */
    PR_ITEM_ACTION,  /* calls a function with arg; info, if set, gives its value text */
    PR_ITEM_INFO,    /* shows a line of text from a function */
    PR_ITEM_BIND,    /* the binding of action arg: A waits for a new one, L clears it */
    PR_ITEM_VIEW,    /* opens a tool with its own drawing and input */
    PR_ITEM_QUICK,   /* an action whose binding shows next to it */
};

/* A tool that takes the menu's panel. input returns 0 when the view closes. */
typedef struct pr_view {
    void (*open)(void);
    int (*input)(uint16_t pressed, uint16_t held);
    void (*draw)(pr_draw *d);
} pr_view;

struct pr_menu;
typedef struct pr_item {
    const char *label;
    uint8_t kind;
    uint8_t min, max;
    int8_t arg; /* ACTION, QUICK, BIND: passed on; CHOICE: 1 lets Z with left or right jump to the next group */
    uint8_t *value;                 /* TOGGLE, CHOICE, NUMBER; INFO of a repeated row: the number of rows */
    const struct pr_menu *submenu;  /* SUBMENU */
    const pr_view *view;            /* VIEW */
    void (*action)(int arg);        /* ACTION, QUICK; CHOICE, NUMBER: called after the value changed */
    const char *const *names;       /* CHOICE: max + 1 names */
    void (*info)(char *buf, int size, int arg); /* INFO; ACTION and VIEW: their value text */
    const char *hint; /* shown in place of the key help while the row is selected, or NULL */
} pr_item;

/* A menu with repeat set has one item, which stands for a row count that its value points to. compact: the panel
 * shows only its title, the selected row and the help line. */
typedef struct pr_menu {
    const char *title;
    const pr_item *items;
    uint8_t count;
    uint8_t repeat;
    uint8_t compact;
} pr_menu;

/* An ACTION with min set to PR_HOLD runs once A is held for a moment: the selection bar fills meanwhile. */
#define PR_HOLD 1

/* The look of the panel, from the Settings page. opacity 1 to 6 (clear to solid), across and down 1 to 3. */
typedef struct {
    uint8_t opacity, across, down;
} pr_look;

/* What a binding row shows and does (prbind.c). The menu calls them through these pointers. */
typedef struct {
    void (*text)(int action, char *buf, int size);
    void (*capture)(int action);
    void (*clear)(int action);
    void (*message)(const char *text); /* the HUD's message line; "" clears it */
    const char *(*button)(int button); /* the name of what this player presses for a PR_ button */
} pr_menu_hooks;

extern uint8_t pr_menu_open;
extern const pr_view *pr_menu_view;

void pr_menu_init(const pr_menu *root, const pr_menu_hooks *hooks);
/* Opens the menu where it was closed: the same page, row and view. */
void pr_menu_show(void);
void pr_menu_close(void);
/* Gives the panel to a view without its open function. */
void pr_menu_set_view(const pr_view *v);
/* One game frame of controller 1 while the menu is open. */
void pr_menu_input(uint16_t pressed, uint16_t held);
void pr_menu_draw(pr_draw *d, const pr_look *look);
/* The color of the panel (bar 0) or its title bar (bar 1). */
uint32_t pr_menu_panel_color(const pr_look *look, int bar);
/* For tests and logs: the open page's title, the selected row's label, and the menu's depth. */
const char *pr_menu_title(void);
const char *pr_menu_row(void);
const char *pr_menu_hint(void);
int pr_menu_depth(void);
/* 1 while A is held on a hold row. */
int pr_menu_holding(void);

/* A line of text in a few bytes, as snprintf but never longer than size. */
int pr_format(char *buf, int size, const char *fmt, ...)
#ifdef __GNUC__
    __attribute__((format(printf, 3, 4)))
#endif
    ;

#ifdef __cplusplus
}
#endif

#endif
