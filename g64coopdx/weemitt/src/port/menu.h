/* The in-game menu (Dear ImGui), opened with Escape. The platform layer calls these from its window loop.
   The interface is plain C. Headless builds link menu_null.c, which does nothing. */
#ifndef PORT_MENU_H
#define PORT_MENU_H

#include <SDL2/SDL.h>
#include "settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The input device in use, which the platform layer provides. The name is copied into name (empty for none). */
enum { PORT_DEVICE_NONE, PORT_DEVICE_CONTROLLER, PORT_DEVICE_JOYSTICK };
int port_input_device(char *name, int size);
void port_rescan_devices(void);
/* The same for the second device, which the debug pad uses when it is set to the second controller. */
int port_debug_device(char *name, int size);

/* The menu edits st, which the platform layer reads, and saves it to settings.ini. */
void menu_init(SDL_Window *window, SDL_GLContext gl, Settings *st);
void menu_shutdown(void);
/* Gives the menu an event. Returns 1 when the menu used it and the platform layer should ignore it. */
int menu_handle_event(const SDL_Event *e);
/* True while the menu is open. The game goes on, and its controls keep working. */
int menu_is_open(void);
/* True while the menu takes the keyboard: a text field has it, or a key is being given to an input. The game then
   gets no keys. Escape still closes the menu. */
int menu_takes_keys(void);
/* Opens the menu, as Escape does. */
void menu_open(void);
/* g64coopdx: opens (1) or closes (0) the menu. menu_close_windows closes its windows. */
void menu_set_open(int open);
void menu_close_windows(void);
/* g64coopdx: true while the Controls window waits for a key or a button to give an input. menu_rebinding_pad is
   true only while it waits for a controller's button: the controller's B is then the button it takes. */
int menu_rebinding(void);
int menu_rebinding_pad(void);
/* g64coopdx: closes the question that is open in the menu's windows, as its Cancel does. Returns 0 when there is none.
   Escape and the controller's B ask this first. */
int menu_question_close(void);
/* g64coopdx: the window's close button in the level editor with unsaved edits: opens the menu with the pause menu's
   question. Returns 0 when it is open already: the program then ends. */
int menu_ask_quit(void);
/* g64coopdx: 1 while a window that a controller's menu opened (menu_open_window, menu_open_controls) is open. The
   controller's B closes it, also after the pause menu has closed. */
int menu_pad_window(void);
/* g64coopdx: 1 while the on-screen keyboard is open on a text field of the menu's windows. It has the controller:
   Start and B don't close the menu. */
int menu_osk_open(void);
/* g64coopdx: opens the menu with one of its windows: MENU_WINDOW_ below. */
enum { MENU_WINDOW_GRAPHICS, MENU_WINDOW_AUDIO, MENU_WINDOW_CONTROLS, MENU_WINDOW_PLAYER, MENU_WINDOW_CHEATS,
       MENU_WINDOW_SAVE_FILE };
void menu_open_window(int which);
/* g64coopdx: opens the menu with the Controls window on its Keyboard (0) or Controller (1) tab. */
void menu_open_controls(int tab);
/* g64coopdx: on (1) while solo or STUDIO runs, the menu offers Leave; menu_take_leave is 1 once after the player chose it. */
void menu_offer_leave(int on);
int menu_take_leave(void);
/* Puts the window in full screen (1) or back (0), and keeps the choice in the settings (platform.c). */
void port_set_fullscreen(int on);
int port_fullscreen(void);
/* g64coopdx: 1 when the developer tools (except the log) are off, and the tooltips and hint lines with them. The
   menu doesn't show them, and their keys and environment variables do nothing. The studio's tools follow
   menu_studio. The rollback engine under the online game doesn't
   depend on them. Weemitt's own builds return 0. */
int menu_tools_hidden(void);
/* g64coopdx: 1 while SINGLEPLAYER's STUDIO runs (menu_set_studio), or a window run started from --load-state. Only
   then are the studio's tools on: its bar, its windows (Points and search, Input, Start a level, States), the Esc
   bar's Studio menu, the pause chord and the timeline's keys. Solo, the one-player sessions, Archipelago and online
   games have none of them. */
int menu_studio(void);
void menu_set_studio(int on);
/* A test: opens the Esc menu with every studio window asked for. */
void menu_test_studio_windows(void);
void menu_test_inspect(void);
void menu_test_save_edit(int file, unsigned levels, unsigned garibs);
/* Draws the menu over the finished game frame. Call it before the buffer swap. */
void menu_draw(SDL_Window *window);
/* Shows a line of text at the top of the window for a few seconds, also while the menu is closed. */
void menu_notice(const char *text);
/* The settings changed outside the menu (the window's size and place, full screen): save them with the menu's. */
void menu_settings_changed(void);
/* Why there is no sound, for the Audio window (empty when the sound works or was turned off). The platform layer
   provides it. */
const char *port_sound_problem(void);
/* Full screen: on or off, and the choice is kept in the settings. The platform layer provides them. */
int port_fullscreen(void);
void port_set_fullscreen(int on);

#ifdef __cplusplus
}
#endif

#endif
