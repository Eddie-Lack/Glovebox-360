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
    uint8_t difficulty; /* 0 as the file has it, n: difficulty n - 1 (easy, medium, hard) */
    uint8_t slot;       /* Savestate's slot, 0 to PR_SLOTS - 1 */
    uint8_t slowMotion; /* 0 off, 1 1/2, 2 1/3, 3 1/4 */
    uint8_t hudHidden;
    uint32_t cheatToggles; /* the cheats chosen in this visit of the menu, one bit each */
    uint8_t pickup;        /* Power-ups' choice */
    uint8_t lives, health; /* Game's rows, read from the game while the menu doesn't change them */
    uint8_t musicMuted, sfxMuted;
    uint8_t trainers; /* bit 0 L mash timing, bit 1 MBZ-L timing, bit 2 line keeper, bit 3 Moon Pound aim, bit 4 boss
                         windows, bit 5 wall clip: each row its own switch */
    uint8_t trainerLog; /* the trainers' log: 0 off, or 5, 6, 8 or 10 lines (choices 1 to 4) */
    /* Movement and camera (milestone 12). The game's tools go to the game as practice values; the free camera is
       this machine's view. */
    uint8_t moonJump, noclip, noclipSpeed; /* noclipSpeed 0 to 5: 2, 4, 8, 16, 32 or 64 units a frame */
    uint8_t freeCam;                       /* 0 off, n: 2 << (n - 1) units a frame */
    uint8_t cameraSpeed;                   /* 0 normal, 1 fast, 2 faster */
    uint8_t chaos;                         /* 0 off, 1 rare, 2 sometimes, 3 often */
    uint8_t setGlove, setBall;             /* Set action's choices */
    uint8_t padDisplay, padSize;           /* the controller display: 0 off, 1 controller 1, 2 controller 2 */
    uint8_t flipRegion, flipRange;         /* Memory corruption's flip */
    /* Milestone 13: this machine's picture. */
    uint8_t fogOff;  /* 1: the level without its fog */
    uint16_t hide;   /* Hide objects: one bit for each kind (weemitt's g64prview.h, G64_HIDE_) */
    /* The collision view (weemitt's g64prcoll.h): mode off, see-through or on surfaces; the radius's index; the
       colors, back faces and wireframe choices; the faces hidden (G64_COLL_ bits); and the switches. */
    uint8_t collMode, collRadius, collColors, collBack, collWire, collInfo, collSpheres, collEnemies, collEdges;
    uint8_t collHoles, collHidden;
    uint8_t missedTaps; /* Show missed taps */
    uint8_t frameLog;   /* Frame log records */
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
const char *prt_button(int button);            /* the name of what this player presses for A, B, Z, Start, L or R */
void prt_slow(void);                           /* pr_state.slowMotion changed */
int prt_checkpoints(void);                     /* the level's checkpoints with its start, or 0 */
void prt_slot_text(char *buf, int size, int slot);
void prt_pool_text(char *buf, int size);
void prt_recording_text(char *buf, int size);
void prt_clear_slot(int all);
/* Savestate and recording files (milestone 13): 0 writes the chosen slot to its file, 1 reads it back into the
   slot, 2 writes the recording, 3 reads it back. */
void prt_state_file(int what);
int prt_cheat_on(int cheat);                   /* the cheat in the game now, or after All cheats off once that is chosen */
void prt_cheats_apply(void);                   /* the menu closed: the chosen cheats go to the game */
void prt_give_pickup(int choice);
void prt_set_lives(int lives);
void prt_set_health(int health);
void prt_rng(int action);                      /* weemitt's g64practice.h, G64_RNG_DO_ */
int prt_rng_mode(void);
unsigned prt_rng_seed(void);
void prt_switches(void);                       /* the ball controls changed */
void prt_mute(int which);                      /* 0 music, 1 sound effects */
void prt_ghost_toggle(void);
int prt_ghost_on(void);
void prt_trainers_changed(void);
void prt_settings_action(int arg);             /* 0 save, 1 load, 2 defaults */
void prt_settings_status(char *buf, int size);
void prt_clear_bests(void);
void prt_save_file(void);                      /* opens the save editor */
void prt_version(char *buf, int size);
/* Milestone 12. */
void prt_tool(int what, int value);            /* a practice value of the game's tools (cheats.h, G64_PRACTICE_MOON on) */
void prt_set_action(int ball);                 /* Set action: the glove's action (0) or the ball's state (1) */
void prt_free_cam(void);                       /* pr_state.freeCam changed */
void prt_game_timer(int action);               /* 0 start now, 1 stop and clear */
void prt_game_timer_text(char *buf, int size);
int prt_split_line(int line, char *buf, int size); /* the full-game timer's splits, one a line, until 0 */
/* The pokes (prmemview.c): the table that the Pokes page shows. A row's address is the N64's (0x80000000 and on);
   0 for a free row. mode: off, once, freeze, random or flip. */
#define PR_POKES 8
enum { PR_POKE_OFF, PR_POKE_ONCE, PR_POKE_FREEZE, PR_POKE_RANDOM, PR_POKE_FLIP, PR_POKE_MODES };
typedef struct {
    uint32_t address, value;
    uint8_t size, mode, bits, period;
} pr_poke;
extern pr_poke pr_pokes[PR_POKES];
void prt_poke_send(int row);                   /* the row's mode, sent to the game (once and off end its poke) */
void prt_poke_write(int row);                  /* the row's value written once, now */
void prt_poke_clear(int row);                  /* the row's poke ends and the row is free; -1: every row */
void prt_poke_once(uint32_t address, uint32_t value, int size); /* a word changed in the memory view */
unsigned prt_poke_count(int row);              /* the game's writes of the row's poke */
int prt_pokes_running(void);
void prt_pokes_text(char *buf, int size);
void prt_pokes_apply(void);                    /* Apply once pokes: each row's value written once */
void prt_flip(void);                           /* Flip one random bit in pr_state.flipRegion */
void prt_flip_text(char *buf, int size);
/* The memory view's read of the game: size bytes at offset address of RDRAM, in the game's byte order. */
uint32_t prt_memory_read(uint32_t address, int size, int *ok);
#define PR_WATCHES 8
extern uint32_t pr_watch[PR_WATCHES]; /* the N64's addresses; 0 for none */
extern uint8_t pr_watch_size[PR_WATCHES];
extern uint32_t pr_memory_address;
extern const pr_view pr_memory_view, pr_poke_view;
void pr_watch_draw(pr_draw *d, int x, int y);
/* The game's values for Inspect's pages: lines of text, one call per line, until it returns 0. */
int prt_inspect_line(int page, int line, char *buf, int size);
/* The frame log (milestone 13): for each game frame, what the game read from controller 1 and the glove's state at
   the start of that frame. prt_frame_log gives the entry age entries before the newest; it returns 0 past the
   oldest. */
#define PR_FRAME_LOG 256
typedef struct {
    uint32_t frame;
    uint16_t held, pressed, latched;
    int16_t mode, actionTime, actionLock, noControl;
    uint8_t reads; /* game frames run since the entry before: 1, unless the window fell behind */
} pr_frame_entry;
int prt_frame_log_count(void);
int prt_frame_log(int age, pr_frame_entry *out);
void prt_frame_log_clear(void);
const char *prt_action_name(int mode, char *number, int size);

/* Spawn actor (milestone 13): the kinds an add would make now, read from the game while the view asks for them.
   prt_spawn_watch(1) asks; prt_spawn_list fills kinds with the numbers (G64_SPAWN_ in g64practice.h, 0 to
   PR_SPAWN_KINDS - 1) and returns their count, or -1 while the game's list isn't read yet or no level runs.
   prt_spawn asks the host to make one in front of the glove. */
#define PR_SPAWN_KINDS 78
void prt_spawn_watch(int on);
int prt_spawn_list(uint8_t *kinds, int max);
const char *prt_spawn_name(int kind);
void prt_spawn(int kind);
/* The collision view's count of faces drawn, or -1 when it draws none. */
int prt_collision_faces(void);

#ifdef __cplusplus
}
#endif

#endif
