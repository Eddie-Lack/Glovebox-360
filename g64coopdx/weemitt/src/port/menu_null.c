/* The menu for builds without a window (make headless): nothing to open, nothing to draw. */
#include "menu.h"

void menu_init(SDL_Window *window, SDL_GLContext gl, Settings *st) {}
void menu_shutdown(void) {}
int menu_handle_event(const SDL_Event *e) { return 0; }
int menu_is_open(void) { return 0; }
int menu_takes_keys(void) { return 0; }
void menu_open(void) {}
void menu_set_open(int open) {}
void menu_close_windows(void) {}
void menu_open_window(int which) {}
void menu_offer_leave(int on) {}
int menu_take_leave(void) { return 0; }
void menu_draw(SDL_Window *window) {}
int menu_rebinding(void) { return 0; }
int menu_rebinding_pad(void) { return 0; }
int menu_osk_open(void) { return 0; }
int menu_question_close(void) { return 0; }
int menu_pad_window(void) { return 0; }
void menu_notice(const char *text) {}
void menu_settings_changed(void) {}
