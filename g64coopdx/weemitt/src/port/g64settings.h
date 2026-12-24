/* g64coopdx: the settings' rows that the start screen and the online pause menu share (g64launcher.cpp). A row has a
   label, a value and flags; the lists are read again every frame. It needs no SDL: src/client/netplay.c reads it. */
#ifndef G64SETTINGS_H
#define G64SETTINGS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The lists of rows: the pause menu's five sections, the start screen's four pages that hold settings (PLAYER,
   CAMERA, ONLINE, and SINGLEPLAYER's OPTIONS), and Appearance's two lists. */
enum {
    G64_SETTINGS_GRAPHICS,
    G64_SETTINGS_AUDIO,
    G64_SETTINGS_CONTROLS,
    G64_SETTINGS_PLAYER,
    G64_SETTINGS_APPEARANCE,
    G64_SETTINGS_SECTIONS,
    G64_SETTINGS_TITLE_PLAYER = G64_SETTINGS_SECTIONS,
    G64_SETTINGS_TITLE_CAMERA,
    G64_SETTINGS_TITLE_ONLINE,
    G64_SETTINGS_TITLE_SOLO,
    /* Appearance's own lists in the pause menu: the pause menu's style, and the glove's and the ball's models and
       colors. */
    G64_SETTINGS_APPEARANCE_PAUSE,
    G64_SETTINGS_APPEARANCE_LOOK,
    /* SINGLEPLAYER's OPTIONS in its two pages: GAME and CHEATS. Together they hold G64_SETTINGS_TITLE_SOLO's
       and G64_SETTINGS_TITLE_CONSOLE's rows. */
    G64_SETTINGS_TITLE_SOLO_GAME,
    G64_SETTINGS_TITLE_SOLO_CHEATS,
    /* Solo's console options (docs/console-faithful.md, milestone 2), the last rows of OPTIONS' GAME page. */
    G64_SETTINGS_TITLE_CONSOLE,
    /* The start screen's APPEARANCE: the menu's style and the pause menu's style. */
    G64_SETTINGS_TITLE_APPEARANCE,
};
#define G64_SETTINGS_APPEARANCE_FIRST G64_SETTINGS_APPEARANCE_PAUSE
#define G64_SETTINGS_APPEARANCE_LISTS 2
/* A row's flags. The first three are the start screen's (G64_TITLE_OFF, _ARROWS and _TEXT in g64title.h): the row is
   gray, left and right change it, or it takes typed text. A on a G64_SETTING_WINDOW row opens a window of the Esc
   menu. */
#define G64_SETTING_OFF 1
#define G64_SETTING_ARROWS 2
#define G64_SETTING_TEXT 4
#define G64_SETTING_WINDOW 0x100
#define G64_SETTING_ROWS 16

typedef struct {
    int id;            /* the start screen's row number (its R_ number) */
    const char *label; /* in capitals */
    char value[24];    /* in capitals, drawable by both of the game's fonts */
    int flags;
} G64SettingRow;

/* The name of a section of the pause menu's Settings, as the Esc menu names it. */
const char *g64_settings_label(int section);
/* The rows of one list. Returns how many (at most max). */
int g64_settings_rows(int list, G64SettingRow *rows, int max);
/* Left (-1) or right (+1) on a row, or A on a row with arrows (+1). The change is saved at once. */
void g64_setting_change(int id, int change);
/* 1 for a row with a number that stops at its ends. The other values go round. */
int g64_setting_counts(int id);
/* A on a G64_SETTING_WINDOW row: opens its window of the Esc menu. */
void g64_setting_open(int id);
/* The pause menu's Menu: opens the Esc menu, which the controller's D-pad and A then move in. */
void g64_menu_open_pad(void);

#ifdef __cplusplus
}
#endif

#endif
