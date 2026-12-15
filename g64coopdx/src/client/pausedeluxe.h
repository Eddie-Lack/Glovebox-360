/* The Deluxe pause menu's own lists (pausestyle.h, G64_PAUSE_DELUXE): a hub of sub-menus full of switches and
 * numbers that do nothing at all. They are a joke on menus with too many options. Their state is this machine's
 * own, it is never saved, and nothing here reads or writes the game, the session or a setting. Pure functions. */
#ifndef G64_PAUSEDELUXE_H
#define G64_PAUSEDELUXE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The hub's title, and the sub-menus' count. */
const char *g64_deluxe_hub_title(void);
int g64_deluxe_menus(void);
/* Sub-menu m's name (0 to g64_deluxe_menus() - 1), and its count of rows. */
const char *g64_deluxe_menu(int m);
int g64_deluxe_rows(int m);
/* Row r of sub-menu m: its label and its value now. */
const char *g64_deluxe_label(int m, int r);
const char *g64_deluxe_value(int m, int r);
/* Left (-1) or right (+1), or A (+1), on row r of sub-menu m. */
void g64_deluxe_change(int m, int r, int change);
/* A badge for row r of the hub (such as "NEW"), or "". */
const char *g64_deluxe_badge(int m);
/* The pane's line at the bottom: a new one every few seconds, by a count that the caller steps. */
const char *g64_deluxe_ticker(unsigned step);

#ifdef __cplusplus
}
#endif

#endif
