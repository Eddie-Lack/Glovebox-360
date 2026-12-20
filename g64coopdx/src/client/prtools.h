/* The practice menu's pages (prmenus.c) and the tools behind them (docs/console-faithful.md, milestone 11).
 *
 * The pages are the practice ROM's, from its practice/src/menus.c. A row reads and changes the state here, and asks
 * the tools for what needs the game or the session. netplay.c has the tools; tests/net/prmenu_test.c has stand-ins.
 * A tool that changes the game sends a session event, as every other practice tool does. */
#ifndef G64_PRTOOLS_H
#define G64_PRTOOLS_H

#include <stdint.h>

#include "prbind.h"
#include "prmenu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The practice state that Save settings doesn't keep. */
#define PR_SLOTS 10
#define PR_WARP_LEVELS 42
#define PR_PICKUPS 16 /* the rubber ball, then the game's 15 pick-ups */
typedef struct {
    uint8_t warpLevel; /* Warp's choices */
    uint8_t checkpoint;
    uint8_t warpLives;  /* 0 as is, n: n - 1 lives */
    uint8_t warpGaribs;
    uint8_t warpPower;  /* 0 none, n: power-up n - 1 */
    uint8_t slot;       /* Savestate's slot, 0 to PR_SLOTS - 1 */
    uint8_t slowMotion; /* 0 off, 1 1/2, 2 1/3, 3 1/4 */
    uint8_t hudHidden;
    uint32_t cheatToggles; /* the cheats chosen in this visit of the menu, one bit each */
    uint8_t pickup;        /* Power-ups' choice */
    uint8_t lives, health; /* Game's rows, read from the game while the menu doesn't change them */
    uint8_t moonJump, noclip, noclipSpeed, cameraSpeed;
    uint8_t musicMuted, sfxMuted;
    uint8_t trainers; /* bit 0 L mash timing, bit 1 MBZ-L timing */
} pr_run;

extern pr_run pr_state;
extern pr_settings pr_set;
extern pr_input pr_in;
extern const pr_menu pr_root_menu;

/* Sets up the menu with the pages, and the run's state at its start. */
void pr_menus_init(void);
/* The HUD's message line: shown for two seconds at 20 game frames a second. */
void pr_message(const char *text);
extern char pr_message_text[64];
extern int pr_message_frames;

/* The tools (netplay.c). */
void prt_action(int action);                   /* a quick action, from a row or a binding */
int prt_in_level(void);                        /* 1 while a level runs */
int prt_paused(void);                          /* 1 while frame advance holds the game */
void prt_slow(void);                           /* pr_state.slowMotion changed */
int prt_checkpoints(void);                     /* the level's checkpoints with its start, or 0 */
void prt_slot_text(char *buf, int size, int slot);
void prt_pool_text(char *buf, int size);
void prt_recording_text(char *buf, int size);
void prt_clear_slot(int all);
int prt_cheat_on(int cheat);                   /* the cheat in the game now */
void prt_cheats_apply(void);                   /* the menu closed: the chosen cheats go to the game */
void prt_give_pickup(int choice);
void prt_set_lives(int lives);
void prt_set_health(int health);
void prt_rng(int action);                      /* weemitt's g64practice.h, G64_RNG_DO_ */
int prt_rng_mode(void);
unsigned prt_rng_seed(void);
void prt_switches(void);                       /* moon jump, noclip, camera speed or ball controls changed */
void prt_mute(int which);                      /* 0 music, 1 sound effects */
void prt_ghost_toggle(void);
int prt_ghost_on(void);
void prt_trainers_changed(void);
void prt_settings_action(int arg);             /* 0 save, 1 load, 2 defaults */
void prt_settings_status(char *buf, int size);
void prt_clear_bests(void);
void prt_save_file(void);                      /* opens the save editor */
void prt_version(char *buf, int size);
/* The game's values for Inspect's pages: lines of text, one call per line, until it returns 0. */
int prt_inspect_line(int page, int line, char *buf, int size);

#ifdef __cplusplus
}
#endif

#endif
