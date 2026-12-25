/* The pause menu's rows and the rules of its lists (docs/pause-menu.md). Every game the session runs has this one
 * pause menu: online games, the level editor and its canvas, Singleplayer's tools, packs and their game modes, VR.
 *
 * One table holds every row: its label, its list (the main list or Exit's) and its place. A row shows when the facts
 * of the game allow it (g64_pause_facts). A mode adds a row with one line in the table and one test in
 * pausemenu.c's row_shows; it hides a row the same way. A pack's script hides a row with game.pause_row
 * (docs/scripts.md), which comes here as the facts' hidden rows.
 *
 * Every list of the menu follows the same keys (g64_pause_step): up and down choose, round the ends and past the gray
 * rows; left and right change a value or turn a page; A picks; B goes one list back; Start closes the menu.
 *
 * Plain C, without the game. netplay.c gives the facts, draws the lists and does what a row does. Nothing here
 * enters the game's state. */
#ifndef G64_PAUSEMENU_H
#define G64_PAUSEMENU_H

#ifdef __cplusplus
extern "C" {
#endif

/* The rows, in the order the menu shows them. The first ones are the main list's, then Exit's. */
enum {
    G64_PAUSE_ROW_CONTINUE,   /* closes the menu */
    G64_PAUSE_ROW_CHECKPOINT, /* the list of the checkpoints this player reached */
    G64_PAUSE_ROW_LEVELS,     /* Level select: the list of levels */
    G64_PAUSE_ROW_PRACTICE,   /* Singleplayer's tools: practice's own list (netplay.c, practice_menu) */
    G64_PAUSE_ROW_SETTINGS,   /* the lists of settings */
    G64_PAUSE_ROW_OPTIONS,    /* Mod options: the host's window of the pack's options */
    G64_PAUSE_ROW_CUSTOM,     /* Custom: the session's custom options, which the host changes */
    G64_PAUSE_ROW_MENU,       /* the Esc menu, for the controller */
    G64_PAUSE_ROW_INVITE,     /* the level editor's room */
    G64_PAUSE_ROW_DELUXE, /* the Deluxe style's hub of options that do nothing */
    G64_PAUSE_ROW_EXIT,       /* the list of the ways out */
    G64_PAUSE_ROW_HUB,        /* Exit's: back to the hub */
    G64_PAUSE_ROW_LOBBY,      /* Exit's: the host takes everyone back to the waiting room */
    G64_PAUSE_ROW_LEAVE,      /* Exit's: this player leaves the game */
    G64_PAUSE_ROWS
};

/* The two lists the table's rows are in. */
enum { G64_PAUSE_MAIN_LIST, G64_PAUSE_EXIT_LIST };

/* The rows a pack's script may hide (game.pause_row): a bit for each, 1 << the row. */
#define G64_PAUSE_SCRIPT_ROWS ((1u << G64_PAUSE_ROW_CHECKPOINT) | (1u << G64_PAUSE_ROW_HUB))

/* What decides which rows show and which are gray: the game this player is in, as netplay.c sees it. */
typedef struct {
    int editor;        /* the level editor */
    int canvas;        /* the level editor's canvas: its level is the canvas */
    int practice;      /* Singleplayer's tools with practice */
    int host;          /* this machine hosts the session */
    int lobby;         /* Back to the lobby is possible: the host of an online game with other players */
    int levelsAllowed; /* this player may use Level select now */
    int inviteReady;   /* the level editor's room can open, or is open */
    int options;       /* the host of a pack with options */
    int custom;        /* the custom options show: an online game or Singleplayer's tools, not the level editor */
    int deluxe;        /* the Deluxe style */
    int together;      /* an exit that one player takes moves the others too: a pack's script and more than one player */
    int cup;           /* a race of Glod's tournament: its track and its rules are fixed */
    unsigned hidden;   /* rows a pack's script hid, 1 << the row (G64_PAUSE_SCRIPT_ROWS only) */
} g64_pause_facts;

/* The rows of a list that show now, in order, into rows (G64_PAUSE_ROWS at most). Exit's list has Back first, as -1.
   Returns how many. */
int g64_pause_list(const g64_pause_facts *f, int list, int rows[G64_PAUSE_ROWS]);
/* Every row that does something, in the main list's order with Exit's rows in Exit's place: the Esc menu's Online
   game menu offers these. Continue, Menu, Exit, the Deluxe hub, Mod options and Custom are not in it: the Esc menu
   has its own windows for the last two. Returns how many. */
int g64_pause_all(const g64_pause_facts *f, int rows[G64_PAUSE_ROWS]);
/* A row's label. Invite's label is the room's once it is open: netplay.c names it. */
const char *g64_pause_label(int row);
/* 1 when a row shows but can't be picked now. */
int g64_pause_gray(const g64_pause_facts *f, int row);
/* 1 for a row that asks before it acts: Back to the lobby, Leave, and Back to the hub where it moves every player. */
int g64_pause_asks(const g64_pause_facts *f, int row);

/* The presses of one frame, as the menu reads them. Each is 1 for one frame per press. repeat is 1 when the
   direction comes from a key that is held (g64_pause_repeat) and not from a new press. */
typedef struct {
    int up, down, left, right, a, b, start;
    int repeat;
} g64_pause_keys;

/* A held direction repeats after G64_PAUSE_REPEAT_WAIT frames, on every G64_PAUSE_REPEAT_STEP-th frame. dir is the
   direction that is held in this frame, any number above 0, or 0 for none or more than one. *last and *frames are
   the caller's, 0 at first. Returns 1 in a frame that repeats it. */
#define G64_PAUSE_REPEAT_WAIT 12
#define G64_PAUSE_REPEAT_STEP 2
int g64_pause_repeat(int dir, int *last, int *frames);

/* What a list does with a frame's presses (g64_pause_step). */
enum {
    G64_PAUSE_NOTHING,
    G64_PAUSE_MOVED,  /* the choice moved */
    G64_PAUSE_PICKED, /* A on a row that isn't Back */
    G64_PAUSE_CHANGED, /* left or right on a row with a value: *change is -1 or 1 */
    G64_PAUSE_BACK,   /* B, or A on Back: one list back */
    G64_PAUSE_CLOSE   /* Start: the menu closes */
};

/* How a list takes left and right. */
enum {
    G64_PAUSE_FLAT,  /* they do nothing */
    G64_PAUSE_PAGES, /* they go a page of rows up or down */
    G64_PAUSE_VALUES /* they change the value of the chosen row, when it has one */
};

typedef struct {
    int count;  /* rows in the list */
    int back;   /* 1 when row 0 is Back */
    int sides;  /* G64_PAUSE_FLAT, _PAGES or _VALUES */
    int page;   /* rows in a page, for G64_PAUSE_PAGES */
    /* 1 for a row that can't be chosen. NULL: none. */
    int (*gray)(void *ctx, int row);
    /* 1 for a row whose value left and right change. NULL: every row but Back. */
    int (*value)(void *ctx, int row);
    void *ctx;
} g64_pause_list_rules;

/* One frame of a list: moves *selection by the keys and says what happened. A pick on a gray row does nothing. A
   repeat stops at the list's ends and turns no page. The caller keeps a repeat from going round a value's ends. */
int g64_pause_step(const g64_pause_list_rules *r, int *selection, const g64_pause_keys *k, int *change);
/* The row from row by step (1 or -1), round the ends, past the gray rows. */
int g64_pause_next(const g64_pause_list_rules *r, int row, int step);

#ifdef __cplusplus
}
#endif

#endif
