/* The practice menu's settings, its quick actions and their bindings, and its input layer (docs/console-faithful.md,
 * milestone 11). Ported from the practice ROM's bindings.c, input.c and settings.c. No game, no network.
 *
 * The input layer runs once a game frame on controller 1 and controller 2 before the session gets the input
 * (pr_input_frame): all four C buttons open and close the menu, the menu takes controller 1 while it is open, and a
 * binding's buttons and stick are kept from the game. What the game is left with is the player's input for the
 * frame: the session confirms it, and every replay of the frame has it. */
#ifndef G64_PRBIND_H
#define G64_PRBIND_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The quick actions, in the practice ROM's order. */
enum {
    PR_ACT_RESET,         /* start the level again */
    PR_ACT_WARP,          /* start the level chosen in the Warp menu */
    PR_ACT_FRAME_ADVANCE, /* stop or go on */
    PR_ACT_FRAME_STEP,    /* while stopped: one game frame */
    PR_ACT_SLOW_MOTION,   /* full speed, 1/2, 1/3, 1/4 */
    PR_ACT_HUD,           /* hide or show the HUD */
    PR_ACT_CHECKPOINT,    /* back to the last checkpoint */
    PR_ACT_GOTO_CHECKPOINT, /* to the checkpoint chosen in the menu */
    PR_ACT_SAVE_STATE,
    PR_ACT_LOAD_STATE,
    PR_ACT_RECORD,        /* save a state and record the input, or stop */
    PR_ACT_PLAY,          /* load the recording's state and play the input back */
    PR_ACTIONS
};
extern const char *const pr_action_names[PR_ACTIONS];

/* The HUD's items. */
enum {
    PR_HUD_TIMER,  /* the in-game timer */
    PR_HUD_INPUT,  /* the input display */
    PR_HUD_GLOVE,  /* the glove's position and speed */
    PR_HUD_BALL,   /* the ball's position and speed */
    PR_HUD_ACTION, /* the glove's action */
    PR_HUD_FRAMES, /* the frame counter */
    PR_HUD_LAG,    /* the lag counter */
    PR_HUD_RNG,    /* the random number seed */
    PR_HUD_LAST,   /* the last level time */
    PR_HUD_GAME,   /* the full-game timer */
    PR_HUD_WATCH,  /* the memory view's watch list */
    PR_HUD_PAD,    /* the controller display's place; pr_run's padDisplay turns it on */
    PR_HUD_LOG,    /* the trainers' log's place: x is its right edge; at the default it goes under the trainers */
    PR_HUD_COUNT
};
typedef struct {
    uint8_t on;
    uint8_t x, y; /* in units of 2 pixels: x up to 160, y up to 120 */
} pr_hud_place;

/* A binding's place: bit 0 controller 2, bits 1 to 3 the stick direction of controller 1. */
#define PR_BIND_PORT2 1
#define PR_BIND_STICK_SHIFT 1
enum { PR_STICK_NONE, PR_STICK_UP, PR_STICK_DOWN, PR_STICK_LEFT, PR_STICK_RIGHT };

/* The settings that Save settings keeps (practice-settings.txt in the user folder). */
#define PR_OPACITY_STEPS 6
typedef struct {
    uint8_t ballNormal;   /* 1: the game's own ball controls, reversed on Medium and Hard */
    uint8_t menuPauses;   /* 1: the game stops while the practice menu is open */
    uint8_t hudShadow;    /* 1: the HUD's text has a shadow */
    uint8_t timerFrames;  /* 1: the timer also shows game frames */
    uint8_t inputHistory; /* 1: the input display also lists the last presses */
    uint16_t bindButtons[PR_ACTIONS];
    uint8_t bindWhere[PR_ACTIONS];
    pr_hud_place hud[PR_HUD_COUNT];
    uint8_t menuOpacity; /* 1 to 6: clear, 25%, 50%, 75%, 85%, solid */
    uint8_t menuAcross;  /* 1 to 3: left, center, right */
    uint8_t menuDown;    /* 1 to 3: top, middle, low */
    uint8_t splitByCrystal; /* the full-game timer's splits: 0 each level, 1 each crystal */
    uint8_t timingStrip;    /* 1: the timing strip at the picture's bottom edge */
    uint8_t trainerHold;    /* 1 to 4: a trainer's result stays off, 1 s, 2 s or 3 s */
} pr_settings;
#define PR_HOLD_STEPS 4

void pr_settings_default(pr_settings *s);
void pr_bindings_default(pr_settings *s);
/* The settings as text, at most size bytes. Returns the length, or -1 when they don't fit. */
int pr_settings_write(const pr_settings *s, char *out, size_t size);
/* Reads the text of a settings file over s, which holds the defaults or the settings before. Lines that it doesn't
 * know, and values out of range, are left out. Returns the lines it took, or -1 for text that isn't a settings file
 * (no first line). */
int pr_settings_parse(pr_settings *s, const char *text, size_t len);
/* 1 when two settings are equal. */
int pr_settings_equal(const pr_settings *a, const pr_settings *b);

/* The controllers as the input layer sees them. */
typedef struct {
    uint16_t held, pressed;   /* controller 1 */
    int8_t stickX, stickY;
    uint16_t held2, pressed2; /* controller 2 */
    uint16_t hidden;          /* buttons of controller 1 kept from the game until they are released */
    uint8_t stickHidden;      /* 1: the stick is kept from the game until it is back near the center */
    /* A new binding being chosen (pr_bind_capture): its action or -1, and its state. */
    int8_t capturing;
    uint8_t captureFrames, captureStarted, captureWhere, captureArmed;
    uint16_t captureButtons;
    uint8_t stepHeld; /* game frames that the frame step binding has been held */
} pr_input;

/* The layer before its first frame: nothing held, no capture. */
void pr_input_init(pr_input *in);
/* Keeps the buttons held now from the game until each is let go: after the menu closes. */
void pr_input_hide_held(pr_input *in);

/* The stick's straight direction, or PR_STICK_NONE between directions. */
int pr_stick_dir(int x, int y);
/* The stick direction of an action's binding, or PR_STICK_NONE. */
int pr_bind_stick(const pr_settings *s, int action);
void pr_bind_text(const pr_settings *s, const pr_input *in, int action, char *buf, int size);
void pr_bind_capture(pr_input *in, int action);
void pr_bind_clear(pr_settings *s, int action);

/* One game frame of the controllers: b1, x1, y1 from controller 1 and b2 from controller 2, as read. Fills acts
 * with the quick actions of the frame (a bit for each) and returns what the frame is: PR_FRAME_PLAY (the game gets
 * *b1, *x1, *y1 as they are left), PR_FRAME_TOGGLE (the four C buttons open or close the menu now) or
 * PR_FRAME_MENU (the menu takes controller 1: menu_open says it is open; the game gets nothing). While a binding is
 * captured the frame is PR_FRAME_MENU too. bindingsOn 0 leaves the bindings out (noclip). */
enum { PR_FRAME_PLAY, PR_FRAME_TOGGLE, PR_FRAME_MENU };
int pr_input_frame(pr_input *in, pr_settings *s, int menuOpen, int bindingsOn, uint16_t *b1, int8_t *x1, int8_t *y1,
                   uint16_t b2, unsigned *acts);

#ifdef __cplusplus
}
#endif

#endif
