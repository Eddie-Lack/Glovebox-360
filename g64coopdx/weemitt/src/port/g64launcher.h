/* g64coopdx: the start screen of the online program (g64launcher.cpp). */
#ifndef G64LAUNCHER_H
#define G64LAUNCHER_H

#include <SDL2/SDL.h>
#include "g64settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Shows the start screen until the player chooses. Returns 1 when an online game starts (level and players say how),
   0 to play alone, -1 when the window is closed. relay is the relay's address. *players on the way in is the number of
   players that HOST GAME starts with (--players), or 0 for the one chosen last time. The menu must be set up
   (menu_init): Escape on the first page opens it, with the player's settings. */
int g64_launcher(SDL_Window *window, const unsigned char *rom, unsigned long romSize, const char *relay, int *level,
                 int *players);
/* Draws the player's own pause menu in the online game, when it's open (netplay_pause_open). Call it after the game's
   frame is drawn and before the window's buffers are swapped. */
void g64_pause_draw(SDL_Window *window);
/* The game's own title screen behind the start screen (platform.c): runs its frames for the time that has passed
   and draws the newest one into the window. */
void g64_title_frame(SDL_Window *window);
/* The level that the start screen shows behind its page (platform.c), or -1 for the title's own scene. */
void g64_backdrop(int level);
/* The controller's d-pad (or stick), A (or Start) and B as the game reads them: the G64_PAD bits that are held. */
int g64_title_pad(void);
#define G64_PAD_UP 1
#define G64_PAD_DOWN 2
#define G64_PAD_LEFT 4
#define G64_PAD_RIGHT 8
#define G64_PAD_A 16
#define G64_PAD_B 32
#define G64_PAD_Z 64
/* Start: the start screen takes it as A too, and the on-screen keyboard as its finish. */
#define G64_PAD_START 128
/* The controller alone (no keys) as G64_PAD bits: the D-pad or the stick, A and B (platform.c). */
int port_pad_nav(void);
/* The buttons that are down now give the game nothing until each is let go. */
void port_hold_buttons(void);
/* The start screen gives each of its events to port_note_device, as the game's own loop does. port_pad_last is 1 when
   the player last pressed something on a controller or a joystick, and not on the keyboard (platform.c). */
void port_note_device(const SDL_Event *e);
int port_pad_last(void);
/* Opens the Esc menu from the pause menu's Menu: the controller's D-pad and A move in it (menu.cpp). */
void menu_open_pad(void);
/* After the start screen, when the player chose to play alone: the console's boot or the file select at once
   (G64SoloStart, G64SoloBoot), and SINGLEPLAYER's OPTIONS for the boot, the glove and ball models and CHOSIS. Call it after the state from before the start
   screen is back (g64_title_end). */
void g64_launcher_solo(void);
/* 1 when the solo game that starts now is an Archipelago run (src/archipelago/apclient.h). */
int g64_launcher_ap(void);
void g64_launcher_ap_done(void);
/* 1 when the game alone that starts now is SINGLEPLAYER's STUDIO: the game at power-on with the studio's tools
   (menu_studio). Solo's save file and options don't take part. */
int g64_launcher_studio(void);
/* The Debug menu's Bots: bots play each pack of MODS in turn, each for minutes, and round again. g64_bots is 1 while
   the run is on. g64_bots_frame ends a game whose time is up. */
int g64_bots(void);
void g64_set_bots(int on, int minutes, int players);
void g64_bots_frame(void);
/* Once a frame of a game: Glod's races that go on by themselves (AUTO NEXT) keep each race's results. */
void g64_glod_frame(void);
/* The reason a game from the start screen didn't start. The next start screen shows it on its first page. */
void g64_launcher_error(const char *text);
/* The save file that solo or a Singleplayer tool plays now (0 to 5): it is kept in solo-last.txt in the program's
   folder, and CONTINUE goes on with it. */
void g64_solo_file_played(int slot);
/* The mouse's camera sensitivity (mouselook.h), kept in settings.ini with the other settings (platform.c). The new
   value is kept in range and saved at once. */
int port_mouse_sensitivity(void);
void port_set_mouse_sensitivity(int s);
/* The free camera (src/client/freecam.h) and its Y the other way round, 0 or 1, kept in settings.ini too. */
int port_free_camera(void);
void port_set_free_camera(int on);
int port_invert_y(void);
/* The start screen's music (src/client/soundout.h: 1 the original, 2 off), kept in settings.ini. */
int port_menu_music(void);
void port_set_menu_music(int mode);
/* 0 when the start screen has no sound (headless, --no-sound); the master and the music volume in percent. */
int port_menu_sound(int *master, int *music);
void port_set_invert_y(int on);
/* VR (g64coopdx's docs/vr.md), kept in settings.ini: VR in a headset in each game (0 or 1, as --vr), the right
   stick's turn (0 a snap, 1 smooth) and the world's scale (0 small, 1 human, 2 tall). */
int port_vr(void);
void port_set_vr(int on);
int port_vr_turn(void);
void port_set_vr_turn(int smooth);
int port_vr_scale(void);
void port_set_vr_scale(int scale);
/* g64coopdx: settings of settings.ini that the pause menu changes (platform.c). port_set_setting keeps the value in
   its range and saves the file at once. PORT_SET_MAX_FPS is 0 for no limit. */
enum { PORT_SET_VSYNC, PORT_SET_MAX_FPS, PORT_SET_RENDER_SCALE, PORT_SET_MSAA, PORT_SET_TEX_FILTER,
       PORT_SET_WIDESCREEN, PORT_SET_VOLUME, PORT_SET_MUSIC_VOLUME, PORT_SET_EFFECTS_VOLUME, PORT_SET_MUTE_UNFOCUSED,
       PORT_SET_STICK_DEAD, PORT_SET_STICK_RANGE,
       /* Solo's own settings (settings.ini's [solo]): 0 or 1, and the camera's follow speed in percent (100 to 300). */
       PORT_SET_SOLO_EASY_BALL, PORT_SET_SOLO_BALLWORLD, PORT_SET_SOLO_CAMERA_FOLLOW, PORT_SET_SOLO_INFINITE_LIVES,
       PORT_SET_SOLO_INFINITE_HEALTH, PORT_SET_SOLO_UNLOCK_ALL, PORT_SET_SOLO_LEVEL_SELECT, PORT_SET_SOLO_PAUSE_CHEATS,
       PORT_SET_SOLO_RECORD_INPUT, PORT_SET_SOLO_CHOSIS, PORT_SET_SOLO_MODELS, PORT_SET_SOLO_FREE_CAMERA,
       /* The online pause menu's style (src/client/pausestyle.h). */
       PORT_SET_PAUSE_STYLE,
       /* Solo starts at the file select, with no boot (settings.ini's solo_skip_boot): 0 or 1. */
       PORT_SET_SOLO_SKIP_BOOT,
       /* Solo's console options (docs/console-faithful.md, milestone 2), 0 or 1: short taps, the round stick, the
          blended frames, the long sound delay; and the console picture, in any game. */
       PORT_SET_SOLO_SHORT_TAPS, PORT_SET_SOLO_ROUND_STICK, PORT_SET_SOLO_BLEND, PORT_SET_SOLO_LONG_SOUND,
       PORT_SET_CONSOLE_PICTURE,
       /* The updater's check at the start (src/update/update.h), 0 or 1. */
       PORT_SET_UPDATE_CHECK,
       /* The start screen's menu style (G64_TITLE_STYLE_ in src/game/g64title.h), 0 to 4. */
       PORT_SET_MENU_STYLE,
       /* SETTINGS' CHRISTMAS (settings.ini's christmas): every game that starts here has the custom option, 0 or 1. */
       PORT_SET_CHRISTMAS };
int port_setting(int which);
void port_set_setting(int which, int value);
/* Reads the player's saved name (name.txt in the program's folder) unless a name was already given. */
void g64_load_name(void);
/* Saves a name that was given on the command line (--name) as the player's name for the next time. */
void g64_save_name(void);
/* Reads the player's saved choices (options.txt in the program's folder): the input delay, and with host 1 also the
   host's choices on HOST GAME. Options on the command line come after it and win. */
void g64_load_options(int host);
/* The start screen's OPTIONS for the Esc menu's Player window, during a game too. Each change is saved at once, as on
   the start screen (colors.txt, name.txt, options.txt), and an online game sends it to the others (netplay.h). kind is
   G64_MODEL_GLOVE or G64_MODEL_BALL. A palette past the last one is CUSTOM. */
int g64_palette_count(void);
const char *g64_palette_name(int i);
int g64_palette(void);
void g64_set_palette(int i);
int g64_model(int kind);
void g64_set_model(int kind, int i);
unsigned g64_custom_color(int kind);
void g64_set_custom_color(int kind, unsigned rgb);
/* The custom colors a player steps through (GLOVE COLOR and BALL COLOR), by name. g64_shade_of gives -1 for a color
   that is none of them, whose name is SAVED. */
int g64_shade_count(void);
const char *g64_shade_name(int i);
unsigned g64_shade_rgb(int i);
int g64_shade_of(unsigned rgb);
void g64_set_name_tags(int on);
/* The basketball scorebug's style on this machine (netplay_set_scorebug), kept in options.txt. */
void g64_set_scorebug(int style);
void g64_set_player_name(const char *name);

#ifdef __cplusplus
}
#endif

#endif
