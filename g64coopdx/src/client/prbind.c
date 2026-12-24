/* The practice menu's settings, bindings and input layer (prbind.h). Ported from the practice ROM's bindings.c,
 * input.c and settings.c, the owner's own code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prbind.h"
#include "prmenu.h"

const char *const pr_action_names[PR_ACTIONS] = {
    "Reset level", "Warp", "Frame advance", "Frame step", "Slow motion", "Hide HUD",
    "Last checkpoint", "Go to checkpoint", "Save state", "Load state", "Record input", "Play recording",
};

/* The names of the actions in the settings file. */
static const char *const actionKeys[PR_ACTIONS] = {
    "reset", "warp", "frame_advance", "frame_step", "slow_motion", "hide_hud",
    "last_checkpoint", "goto_checkpoint", "save_state", "load_state", "record", "play",
};
static const char *const hudKeys[PR_HUD_COUNT] = {
    "timer", "input", "glove", "ball", "action", "frames", "lag", "rng", "last", "game_timer", "watch_list",
    "controller", "trainer_log",
};

/* The practice ROM's places, clear of the game's own HUD and of the HUD's notes. */
static const pr_hud_place defaultHud[PR_HUD_COUNT] = {
    [PR_HUD_TIMER] = {0, 55, 102}, [PR_HUD_INPUT] = {0, 8, 93},   [PR_HUD_GLOVE] = {0, 8, 63},
    [PR_HUD_BALL] = {0, 8, 68},    [PR_HUD_ACTION] = {0, 8, 73},  [PR_HUD_FRAMES] = {0, 152, 39},
    [PR_HUD_LAG] = {0, 152, 44},   [PR_HUD_RNG] = {0, 152, 49},   [PR_HUD_LAST] = {0, 55, 107},
    [PR_HUD_GAME] = {0, 152, 54},  [PR_HUD_WATCH] = {0, 8, 34},   [PR_HUD_PAD] = {1, 128, 96},
    [PR_HUD_LOG] = {1, 152, 22},
};

static void set_binding(pr_settings *s, int action, uint16_t buttons, int where) {
    s->bindButtons[action] = buttons;
    s->bindWhere[action] = (uint8_t)where;
}

static void bind(pr_settings *s, int stick, uint16_t buttons, int action) {
    set_binding(s, action, buttons, stick << PR_BIND_STICK_SHIFT);
}

/* The practice ROM's defaults: the stick held up, down or left, with a D-pad press. */
void pr_bindings_default(pr_settings *s) {
    int i;
    for (i = 0; i < PR_ACTIONS; i++)
        set_binding(s, i, 0, 0);
    bind(s, PR_STICK_UP, PR_UP, PR_ACT_RESET);
    bind(s, PR_STICK_UP, PR_RIGHT, PR_ACT_CHECKPOINT);
    bind(s, PR_STICK_UP, PR_DOWN, PR_ACT_WARP);
    bind(s, PR_STICK_UP, PR_LEFT, PR_ACT_HUD);
    bind(s, PR_STICK_DOWN, PR_UP, PR_ACT_FRAME_ADVANCE);
    bind(s, PR_STICK_DOWN, PR_RIGHT, PR_ACT_FRAME_STEP);
    bind(s, PR_STICK_DOWN, PR_LEFT, PR_ACT_SLOW_MOTION);
    bind(s, PR_STICK_LEFT, PR_UP, PR_ACT_SAVE_STATE);
    bind(s, PR_STICK_LEFT, PR_DOWN, PR_ACT_LOAD_STATE);
    bind(s, PR_STICK_LEFT, PR_LEFT, PR_ACT_RECORD);
    bind(s, PR_STICK_LEFT, PR_RIGHT, PR_ACT_PLAY);
}

void pr_settings_default(pr_settings *s) {
    memset(s, 0, sizeof *s);
    s->menuPauses = 1;
    s->hudShadow = 1;
    s->timerFrames = 1;
    memcpy(s->hud, defaultHud, sizeof s->hud);
    s->menuOpacity = 5;
    s->menuAcross = 2;
    s->menuDown = 2;
    s->trainerHold = 2;
    pr_bindings_default(s);
}

int pr_settings_equal(const pr_settings *a, const pr_settings *b) {
    int i;
    if (a->ballNormal != b->ballNormal || a->menuPauses != b->menuPauses || a->hudShadow != b->hudShadow ||
        a->timerFrames != b->timerFrames || a->inputHistory != b->inputHistory || a->menuOpacity != b->menuOpacity ||
        a->menuAcross != b->menuAcross || a->menuDown != b->menuDown || a->splitByCrystal != b->splitByCrystal ||
        a->timingStrip != b->timingStrip || a->trainerHold != b->trainerHold)
        return 0;
    for (i = 0; i < PR_ACTIONS; i++)
        if (a->bindButtons[i] != b->bindButtons[i] || a->bindWhere[i] != b->bindWhere[i])
            return 0;
    for (i = 0; i < PR_HUD_COUNT; i++)
        if (a->hud[i].on != b->hud[i].on || a->hud[i].x != b->hud[i].x || a->hud[i].y != b->hud[i].y)
            return 0;
    return 1;
}

/* A file of version 1 was saved while the timer was on at first. Its timer reads as off. */
#define FILE_FIRST "g64coopdx practice settings 2"
#define FILE_FIRST_OLD "g64coopdx practice settings 1"

int pr_settings_write(const pr_settings *s, char *out, size_t size) {
    size_t n = 0;
    int i, k;
#define PUT(...)                                                                                                     \
    do {                                                                                                             \
        k = snprintf(out + n, size - n, __VA_ARGS__);                                                                \
        if (k < 0 || (size_t)k >= size - n)                                                                          \
            return -1;                                                                                               \
        n += (size_t)k;                                                                                              \
    } while (0)
    if (size == 0)
        return -1;
    PUT("%s\n", FILE_FIRST);
    PUT("ball_normal %d\n", s->ballNormal);
    PUT("pause_in_menu %d\n", s->menuPauses);
    PUT("text_shadow %d\n", s->hudShadow);
    PUT("timer_frames %d\n", s->timerFrames);
    PUT("input_history %d\n", s->inputHistory);
    PUT("menu_opacity %d\n", s->menuOpacity);
    PUT("menu_across %d\n", s->menuAcross);
    PUT("menu_down %d\n", s->menuDown);
    PUT("split_by_crystal %d\n", s->splitByCrystal);
    PUT("timing_strip %d\n", s->timingStrip);
    PUT("trainer_hold %d\n", s->trainerHold);
    for (i = 0; i < PR_HUD_COUNT; i++)
        PUT("hud %s %d %d %d\n", hudKeys[i], s->hud[i].on, s->hud[i].x, s->hud[i].y);
    for (i = 0; i < PR_ACTIONS; i++)
        PUT("bind %s %u %u\n", actionKeys[i], (unsigned)s->bindButtons[i], (unsigned)s->bindWhere[i]);
#undef PUT
    return (int)n;
}

/* Reads a whole number of at most 5 digits from *p. Returns 0 or -1. */
static int read_number(const char **p, const char *end, unsigned *out) {
    unsigned v = 0;
    int digits = 0;
    while (*p < end && **p == ' ')
        (*p)++;
    while (*p < end && **p >= '0' && **p <= '9') {
        if (++digits > 5)
            return -1;
        v = v * 10 + (unsigned)(**p - '0');
        (*p)++;
    }
    if (digits == 0)
        return -1;
    *out = v;
    return 0;
}

/* Reads a word of letters and underscores into word (at most size - 1). Returns 0 or -1. */
static int read_word(const char **p, const char *end, char *word, size_t size) {
    size_t n = 0;
    while (*p < end && **p == ' ')
        (*p)++;
    while (*p < end && ((**p >= 'a' && **p <= 'z') || **p == '_')) {
        if (n + 1 >= size)
            return -1;
        word[n++] = **p;
        (*p)++;
    }
    word[n] = '\0';
    return n > 0 ? 0 : -1;
}

static int find_key(const char *const *keys, int count, const char *word) {
    int i;
    for (i = 0; i < count; i++)
        if (strcmp(keys[i], word) == 0)
            return i;
    return -1;
}

/* The buttons that a binding may have: every button of the controller. */
#define ALL_BUTTONS 0xFF3F

/* Start alone on controller 1 opens the pause menu, the controller's only way to it. */
static int start_alone(unsigned buttons, unsigned where) { return buttons == PR_START && where == 0; }

static int parse_line(pr_settings *s, const char *p, const char *end) {
    char key[24], name[24];
    unsigned a, b, c;
    int i;
    if (read_word(&p, end, key, sizeof key) != 0)
        return 0;
    if (strcmp(key, "hud") == 0) {
        if (read_word(&p, end, name, sizeof name) != 0 || (i = find_key(hudKeys, PR_HUD_COUNT, name)) < 0 ||
            read_number(&p, end, &a) != 0 || read_number(&p, end, &b) != 0 || read_number(&p, end, &c) != 0 ||
            a > 1 || b > 160 || c > 120)
            return 0;
        s->hud[i].on = (uint8_t)a;
        s->hud[i].x = (uint8_t)b;
        s->hud[i].y = (uint8_t)c;
        return 1;
    }
    if (strcmp(key, "bind") == 0) {
        if (read_word(&p, end, name, sizeof name) != 0 || (i = find_key(actionKeys, PR_ACTIONS, name)) < 0 ||
            read_number(&p, end, &a) != 0 || read_number(&p, end, &b) != 0 || (a & ~(unsigned)ALL_BUTTONS) != 0 ||
            b > (PR_STICK_RIGHT << PR_BIND_STICK_SHIFT) || ((b & PR_BIND_PORT2) && b != PR_BIND_PORT2) ||
            start_alone(a, b))
            return 0;
        set_binding(s, i, (uint16_t)a, (int)b);
        return 1;
    }
    if (read_number(&p, end, &a) != 0)
        return 0;
    if (strcmp(key, "ball_normal") == 0 && a <= 1)
        s->ballNormal = (uint8_t)a;
    else if (strcmp(key, "pause_in_menu") == 0 && a <= 1)
        s->menuPauses = (uint8_t)a;
    else if (strcmp(key, "text_shadow") == 0 && a <= 1)
        s->hudShadow = (uint8_t)a;
    else if (strcmp(key, "timer_frames") == 0 && a <= 1)
        s->timerFrames = (uint8_t)a;
    else if (strcmp(key, "input_history") == 0 && a <= 1)
        s->inputHistory = (uint8_t)a;
    else if (strcmp(key, "menu_opacity") == 0 && a >= 1 && a <= PR_OPACITY_STEPS)
        s->menuOpacity = (uint8_t)a;
    else if (strcmp(key, "menu_across") == 0 && a >= 1 && a <= 3)
        s->menuAcross = (uint8_t)a;
    else if (strcmp(key, "menu_down") == 0 && a >= 1 && a <= 3)
        s->menuDown = (uint8_t)a;
    else if (strcmp(key, "split_by_crystal") == 0 && a <= 1)
        s->splitByCrystal = (uint8_t)a;
    else if (strcmp(key, "timing_strip") == 0 && a <= 1)
        s->timingStrip = (uint8_t)a;
    else if (strcmp(key, "trainer_hold") == 0 && a >= 1 && a <= PR_HOLD_STEPS)
        s->trainerHold = (uint8_t)a;
    else
        return 0;
    return 1;
}

int pr_settings_parse(pr_settings *s, const char *text, size_t len) {
    const char *p = text, *end = text + len;
    size_t first = strlen(FILE_FIRST);
    int lines = 0, old;
    if (len < first || (len > first && text[first] != '\n' && text[first] != '\r'))
        return -1;
    old = memcmp(text, FILE_FIRST_OLD, first) == 0;
    if (!old && memcmp(text, FILE_FIRST, first) != 0)
        return -1;
    p += first;
    while (p < end) {
        const char *eol = p;
        while (eol < end && *eol != '\n')
            eol++;
        {
            const char *stop = eol > p && eol[-1] == '\r' ? eol - 1 : eol;
            lines += parse_line(s, p, stop);
        }
        p = eol < end ? eol + 1 : end;
    }
    if (old)
        s->hud[PR_HUD_TIMER].on = 0;
    return lines;
}

/* A stick counts as held in a direction past STICK_FULL with the other axis under STICK_SIDE: a diagonal is no
 * direction. */
#define STICK_FULL 60
#define STICK_SIDE 40
#define STICK_CENTER 16
#define CAPTURE_FRAMES 100
#define STEP_REPEAT_DELAY 8

int pr_stick_dir(int x, int y) {
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ay >= STICK_FULL && ax < STICK_SIDE)
        return y > 0 ? PR_STICK_UP : PR_STICK_DOWN;
    if (ax >= STICK_FULL && ay < STICK_SIDE)
        return x < 0 ? PR_STICK_LEFT : PR_STICK_RIGHT;
    return PR_STICK_NONE;
}

int pr_bind_stick(const pr_settings *s, int action) {
    uint8_t where;
    if (action < 0 || action >= PR_ACTIONS)
        return PR_STICK_NONE;
    where = s->bindWhere[action];
    return (where & PR_BIND_PORT2) ? PR_STICK_NONE : where >> PR_BIND_STICK_SHIFT;
}

static void bindings_check(pr_input *in, const pr_settings *s, unsigned *acts) {
    int stick = pr_stick_dir(in->stickX, in->stickY), a;
    for (a = 0; a < PR_ACTIONS; a++) {
        uint16_t mask = s->bindButtons[a];
        uint8_t where = s->bindWhere[a];
        int port2 = where & PR_BIND_PORT2;
        uint16_t held = port2 ? in->held2 : in->held;
        uint16_t pressed = port2 ? in->pressed2 : in->pressed;
        if (mask == 0 || (held & mask) != mask) {
            if (a == PR_ACT_FRAME_STEP)
                in->stepHeld = 0;
            continue;
        }
        if (!port2 && (where >> PR_BIND_STICK_SHIFT) != PR_STICK_NONE && (where >> PR_BIND_STICK_SHIFT) != stick)
            continue;
        if (!(pressed & mask)) {
            /* A held frame step repeats: after a wait, on every second game frame. */
            if (a != PR_ACT_FRAME_STEP || in->stepHeld == 255 || ++in->stepHeld < STEP_REPEAT_DELAY ||
                (in->stepHeld - STEP_REPEAT_DELAY) % 2 != 0)
                continue;
        } else if (a == PR_ACT_FRAME_STEP) {
            in->stepHeld = 0;
        }
        *acts |= 1u << a;
        if (!port2) {
            in->hidden |= mask;
            if ((where >> PR_BIND_STICK_SHIFT) != PR_STICK_NONE)
                in->stickHidden = 1;
        }
    }
}

/* One game frame of a binding's capture. */
static void bindings_capturing(pr_input *in, pr_settings *s) {
    uint16_t held = (uint16_t)(in->held | in->held2);
    if (++in->captureFrames > CAPTURE_FRAMES && !in->captureStarted) {
        in->capturing = -1;
        return;
    }
    if (!in->captureStarted) {
        /* A press after everything is let go: the A that chose the row is not part of it. */
        if (held == 0)
            in->captureArmed = 1;
        if ((in->pressed | in->pressed2) && in->captureFrames > 2 && in->captureArmed) {
            in->captureStarted = 1;
            in->captureButtons = 0;
            in->captureWhere = (uint8_t)(in->held ? pr_stick_dir(in->stickX, in->stickY) << PR_BIND_STICK_SHIFT
                                                  : PR_BIND_PORT2);
        }
    }
    if (in->captureStarted) {
        in->captureButtons |= (in->captureWhere & PR_BIND_PORT2) ? in->held2 : in->held;
        if (held == 0) {
            /* B alone on controller 1 is "back", Start alone is the pause menu's, and the menu's own four C buttons
             * never bind: each leaves the binding as it was. */
            if (!(in->captureButtons == PR_B && in->captureWhere == 0) &&
                !start_alone(in->captureButtons, in->captureWhere) &&
                !((in->captureButtons & PR_C_ALL) == PR_C_ALL && !(in->captureWhere & PR_BIND_PORT2))) {
                int a;
                for (a = 0; a < PR_ACTIONS; a++)
                    if (a != in->capturing && s->bindButtons[a] == in->captureButtons &&
                        s->bindWhere[a] == in->captureWhere)
                        set_binding(s, a, 0, 0);
                set_binding(s, in->capturing, in->captureButtons, in->captureWhere);
            }
            in->capturing = -1;
            in->hidden |= in->held;
        }
    }
    in->hidden |= in->held;
}

void pr_input_init(pr_input *in) {
    memset(in, 0, sizeof *in);
    in->capturing = -1;
}

void pr_input_hide_held(pr_input *in) { in->hidden |= in->held; }

void pr_bind_capture(pr_input *in, int action) {
    if (action < 0 || action >= PR_ACTIONS)
        return;
    in->capturing = (int8_t)action;
    in->captureFrames = 0;
    in->captureStarted = 0;
    in->captureArmed = 0;
}

void pr_bind_clear(pr_settings *s, int action) {
    if (action >= 0 && action < PR_ACTIONS)
        set_binding(s, action, 0, 0);
}

static const struct {
    uint16_t bit;
    char name[3];
} buttonNames[] = {
    {PR_A, "A"},      {PR_B, "B"},       {PR_Z, "Z"},        {PR_START, "S"},   {PR_L, "L"},
    {PR_R, "R"},      {PR_UP, "D^"},     {PR_DOWN, "Dv"},    {PR_LEFT, "D<"},   {PR_RIGHT, "D>"},
    {PR_CUP, "C^"},   {PR_CDOWN, "Cv"},  {PR_CLEFT, "C<"},   {PR_CRIGHT, "C>"},
};

void pr_bind_text(const pr_settings *s, const pr_input *in, int action, char *buf, int size) {
    static const char *const sticks[] = {"", "St^ ", "Stv ", "St< ", "St> "};
    uint16_t mask;
    uint8_t where;
    int n = 0;
    size_t i;
    if (size <= 0)
        return;
    buf[0] = '\0';
    if (action < 0 || action >= PR_ACTIONS)
        return;
    mask = s->bindButtons[action];
    where = s->bindWhere[action];
    if (in && in->capturing == action) {
        pr_format(buf, size, in->captureStarted ? "..." : "press");
        return;
    }
    if (mask == 0) {
        pr_format(buf, size, "-");
        return;
    }
    n += pr_format(buf + n, size - n, "%s", (where & PR_BIND_PORT2) ? "P2 " : sticks[(where >> PR_BIND_STICK_SHIFT) % 5]);
    for (i = 0; i < sizeof buttonNames / sizeof buttonNames[0] && n < size - 1; i++)
        if (mask & buttonNames[i].bit)
            n += pr_format(buf + n, size - n, "%s%s", n > 0 && buf[n - 1] != ' ' ? "+" : "", buttonNames[i].name);
}

int pr_input_frame(pr_input *in, pr_settings *s, int menuOpen, int bindingsOn, uint16_t *b1, int8_t *x1, int8_t *y1,
                   uint16_t b2, unsigned *acts) {
    int kind;
    *acts = 0;
    in->pressed = (uint16_t)(*b1 & ~in->held);
    in->held = *b1;
    in->stickX = *x1;
    in->stickY = *y1;
    in->pressed2 = (uint16_t)(b2 & ~in->held2);
    in->held2 = b2;
    in->hidden &= in->held;
    if (in->capturing >= 0) {
        /* A new binding is being chosen: nothing reaches the menu or the game. */
        bindings_capturing(in, s);
        kind = PR_FRAME_MENU;
    } else if ((in->held & PR_C_ALL) == PR_C_ALL && (in->pressed & PR_C_ALL)) {
        /* All four C buttons open and close the menu. The speedrun never holds them together. */
        in->hidden |= in->held;
        kind = PR_FRAME_TOGGLE;
    } else if (menuOpen) {
        kind = PR_FRAME_MENU;
    } else {
        if (bindingsOn)
            bindings_check(in, s, acts);
        kind = PR_FRAME_PLAY;
    }
    if (kind != PR_FRAME_PLAY) {
        *b1 = 0;
        *x1 = *y1 = 0;
        return kind;
    }
    *b1 &= (uint16_t)~in->hidden;
    if (in->stickHidden) {
        /* A stick binding fired: the game does not walk on it until the stick is let go. */
        if (in->stickX > -STICK_CENTER && in->stickX < STICK_CENTER && in->stickY > -STICK_CENTER &&
            in->stickY < STICK_CENTER)
            in->stickHidden = 0;
        else
            *x1 = *y1 = 0;
    }
    return kind;
}
