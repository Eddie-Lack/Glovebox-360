/* The on-screen keyboard: a grid of letters for the controller. The D-pad or the stick moves on the grid, A presses
   a key, B takes the last letter away and Start finishes. It holds the grid, the chosen key and the text; the start
   screen (g64title.c) and the game (menu.cpp) draw it. It has no other parts of the program in it. */
#ifndef G64_OSK_H
#define G64_OSK_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The most letters a text holds, the most characters a set has, and the grid's width. */
#define G64_OSK_TEXT 128
#define G64_OSK_CHARS 96
#define G64_OSK_COLS 10
/* The controller's buttons, as g64_osk_press takes them: each bit is a press in this frame. */
#define G64_OSK_UP 1
#define G64_OSK_DOWN 2
#define G64_OSK_LEFT 4
#define G64_OSK_RIGHT 8
#define G64_OSK_A 16
#define G64_OSK_B 32
#define G64_OSK_START 64
/* The kinds of key. The last row has the keys that aren't letters: SPACE (when the set has a space), the case key
   (when the set has capitals and small letters), DEL and OK. */
enum { G64_OSK_KEY_CHAR, G64_OSK_KEY_SPACE, G64_OSK_KEY_CASE, G64_OSK_KEY_DEL, G64_OSK_KEY_OK };

typedef struct {
    char text[G64_OSK_TEXT];
    int len;
    int limit;   /* the most letters, below G64_OSK_TEXT */
    char chars[G64_OSK_CHARS]; /* the characters the text takes */
    int cases;   /* 1 when the set has capitals and small letters: the grid shows one case at a time */
    int small;   /* the grid shows the small letters */
    int mask;    /* the text shows as stars (a password) */
    int row, col;
    int done;    /* 1 once Start or OK finished the text */
} g64_osk;

/* Opens the keyboard on a text, which keeps only the set's characters and at most limit of them. */
void g64_osk_open(g64_osk *k, const char *text, int limit, const char *chars, int mask);
/* The grid: its rows, the keys in a row, and a key's kind and label. A letter's label is the letter. */
int g64_osk_rows(const g64_osk *k);
int g64_osk_cols(const g64_osk *k, int row);
int g64_osk_key(const g64_osk *k, int row, int col, char *label, size_t size);
/* The controller's presses in this frame. Returns 1 when the text changed. */
int g64_osk_press(g64_osk *k, int pressed);
/* Types a letter, as A on its key does, or takes the last one away (c 8). Returns 1 when the text changed. */
int g64_osk_type(g64_osk *k, int c);
/* The text as the keyboard shows it: stars for a password. */
void g64_osk_shown(const g64_osk *k, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
