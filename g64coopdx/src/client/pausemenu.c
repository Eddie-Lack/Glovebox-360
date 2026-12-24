/* The pause menu's rows and the rules of its lists (pausemenu.h, docs/pause-menu.md). */
#include "pausemenu.h"

#include <stddef.h>

/* The table: each row's label and list. The order of the enum is the order of the menu. */
static const struct {
    const char *label;
    int list;
} table[G64_PAUSE_ROWS] = {
    [G64_PAUSE_ROW_CONTINUE] = {"Continue", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_CHECKPOINT] = {"Checkpoint", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_LEVELS] = {"Level select", G64_PAUSE_MAIN_LIST},
    /* Practice's tools. A mode with its own tools puts its row here, after the rows that move the player. */
    [G64_PAUSE_ROW_PRACTICE] = {"Practice", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_SETTINGS] = {"Settings", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_OPTIONS] = {"Mod options", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_CUSTOM] = {"Custom", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_MENU] = {"Menu", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_INVITE] = {"Invite", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_DELUXE] = {"Synergy Center", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_EXIT] = {"Exit", G64_PAUSE_MAIN_LIST},
    [G64_PAUSE_ROW_HUB] = {"Back to the hub", G64_PAUSE_EXIT_LIST},
    [G64_PAUSE_ROW_LOBBY] = {"Back to the lobby", G64_PAUSE_EXIT_LIST},
    [G64_PAUSE_ROW_LEAVE] = {"Leave", G64_PAUSE_EXIT_LIST},
};

/* When a row shows. Every mode's difference from the full menu is here. */
static int row_shows(const g64_pause_facts *f, int row) {
    if (row >= 0 && row < G64_PAUSE_ROWS && (f->hidden & G64_PAUSE_SCRIPT_ROWS & (1u << row)))
        return 0;
    /* A cup's race runs to its end or is left. */
    if (f->cup && (row == G64_PAUSE_ROW_LEVELS || row == G64_PAUSE_ROW_OPTIONS || row == G64_PAUSE_ROW_CUSTOM ||
                   row == G64_PAUSE_ROW_HUB))
        return 0;
    switch (row) {
    /* The canvas's level is the canvas: there is no other to select. */
    case G64_PAUSE_ROW_LEVELS: return !f->canvas;
    case G64_PAUSE_ROW_PRACTICE: return f->practice;
    case G64_PAUSE_ROW_OPTIONS: return f->options;
    /* The level editor has no custom options: it plays the level as it is. */
    case G64_PAUSE_ROW_CUSTOM: return f->custom && !f->editor;
    case G64_PAUSE_ROW_INVITE: return f->editor && f->host;
    case G64_PAUSE_ROW_DELUXE: return f->deluxe;
    /* The level editor would leave the level that is edited, and its unsaved changes. Where every exit moves all
       players, only the host ends the level for them, as with Back to the lobby. */
    case G64_PAUSE_ROW_HUB: return !f->editor && (f->host || !f->together);
    case G64_PAUSE_ROW_LOBBY: return f->lobby;
    default: return row >= 0 && row < G64_PAUSE_ROWS;
    }
}

int g64_pause_list(const g64_pause_facts *f, int list, int rows[G64_PAUSE_ROWS]) {
    int row, n = 0;
    if (list == G64_PAUSE_EXIT_LIST)
        rows[n++] = -1;
    for (row = 0; row < G64_PAUSE_ROWS; row++)
        if (table[row].list == list && row_shows(f, row))
            rows[n++] = row;
    return n;
}

int g64_pause_all(const g64_pause_facts *f, int rows[G64_PAUSE_ROWS]) {
    int row, n = 0;
    for (row = 0; row < G64_PAUSE_ROWS; row++) {
        /* These only move in the pane, or the Esc menu has them on its own. */
        if (row == G64_PAUSE_ROW_CONTINUE || row == G64_PAUSE_ROW_MENU || row == G64_PAUSE_ROW_EXIT || row == G64_PAUSE_ROW_DELUXE ||
            row == G64_PAUSE_ROW_OPTIONS || row == G64_PAUSE_ROW_CUSTOM)
            continue;
        if (row_shows(f, row))
            rows[n++] = row;
    }
    return n;
}

const char *g64_pause_label(int row) { return row >= 0 && row < G64_PAUSE_ROWS ? table[row].label : ""; }

int g64_pause_gray(const g64_pause_facts *f, int row) {
    return (row == G64_PAUSE_ROW_LEVELS && !f->levelsAllowed) || (row == G64_PAUSE_ROW_INVITE && !f->inviteReady);
}

int g64_pause_asks(const g64_pause_facts *f, int row) {
    return row == G64_PAUSE_ROW_LOBBY || row == G64_PAUSE_ROW_LEAVE || (row == G64_PAUSE_ROW_HUB && f->together);
}

static int is_gray(const g64_pause_list_rules *r, int row) { return r->gray != NULL && r->gray(r->ctx, row); }

int g64_pause_next(const g64_pause_list_rules *r, int row, int step) {
    int n;
    if (r->count <= 0)
        return 0;
    for (n = 0; n < r->count; n++) {
        row = (row + step + r->count) % r->count;
        if (!is_gray(r, row))
            break;
    }
    return row;
}

int g64_pause_repeat(int dir, int *last, int *frames) {
    if (dir != *last || dir == 0) {
        *last = dir;
        *frames = 0;
        return 0;
    }
    if (++*frames < G64_PAUSE_REPEAT_WAIT)
        return 0;
    if (*frames == G64_PAUSE_REPEAT_WAIT + G64_PAUSE_REPEAT_STEP)
        *frames = G64_PAUSE_REPEAT_WAIT;
    return *frames == G64_PAUSE_REPEAT_WAIT;
}

int g64_pause_step(const g64_pause_list_rules *r, int *selection, const g64_pause_keys *k, int *change) {
    int at = *selection;
    if (change)
        *change = 0;
    if (r->count <= 0)
        return k->start ? G64_PAUSE_CLOSE : k->b ? G64_PAUSE_BACK : G64_PAUSE_NOTHING;
    if (at >= r->count)
        at = r->count - 1;
    if (at < 0)
        at = 0;
    *selection = at;
    /* Start closes the menu from any list; B goes one list back. */
    if (k->start)
        return G64_PAUSE_CLOSE;
    if (k->b)
        return G64_PAUSE_BACK;
    if (k->up || k->down) {
        int to = g64_pause_next(r, at, k->up ? -1 : 1);
        if (k->repeat && (k->up ? to >= at : to <= at))
            return G64_PAUSE_NOTHING;
        *selection = to;
        return G64_PAUSE_MOVED;
    }
    if ((k->left || k->right) && r->sides == G64_PAUSE_PAGES && r->page > 0) {
        int to = k->left ? (at > r->page ? at - r->page : 0) : (at + r->page < r->count ? at + r->page : r->count - 1);
        if (to == at || k->repeat)
            return G64_PAUSE_NOTHING;
        *selection = to;
        return G64_PAUSE_MOVED;
    }
    if ((k->left || k->right) && r->sides == G64_PAUSE_VALUES) {
        int has = r->value != NULL ? r->value(r->ctx, at) : !(r->back && at == 0);
        if (!has || is_gray(r, at))
            return G64_PAUSE_NOTHING;
        if (change)
            *change = k->left ? -1 : 1;
        return G64_PAUSE_CHANGED;
    }
    if (!k->a)
        return G64_PAUSE_NOTHING;
    if (r->back && at == 0)
        return G64_PAUSE_BACK;
    if (is_gray(r, at))
        return G64_PAUSE_NOTHING;
    return G64_PAUSE_PICKED;
}
