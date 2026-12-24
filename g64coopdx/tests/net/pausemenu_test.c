/* The pause menu's table and the keys of its lists (src/client/pausemenu.h), without the game: the rows of each kind
   of game, the Esc menu's rows, the gray rows, the rows a script hides, and the same keys in every list. */
#include <stdio.h>
#include <string.h>

#include "../../src/client/pausemenu.h"

static int failures, checks;

static void check(int ok, const char *what) {
    checks++;
    if (!ok) {
        failures++;
        printf("FAILED: %s\n", what);
    }
}

/* The labels of a list, joined by commas. */
static const char *labels(const g64_pause_facts *f, int list) {
    static char text[512];
    int rows[G64_PAUSE_ROWS], i, n = g64_pause_list(f, list, rows), at = 0;
    text[0] = 0;
    for (i = 0; i < n; i++)
        at += snprintf(text + at, sizeof text - (size_t)at, "%s%s", i ? ", " : "",
                       rows[i] < 0 ? "Back" : g64_pause_label(rows[i]));
    return text;
}

static void expect(const g64_pause_facts *f, int list, const char *want, const char *what) {
    const char *got = labels(f, list);
    char line[700];
    snprintf(line, sizeof line, "%s: %s (got %s)", what, want, got);
    check(strcmp(got, want) == 0, line);
}

static void groups(void) {
    g64_pause_facts f;
    int rows[G64_PAUSE_ROWS], n, i, leaveLast;

    /* An online joiner: Level select is there, gray until the host lets everyone use cheats. */
    memset(&f, 0, sizeof f);
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Menu, Exit", "a joiner's menu");
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Back to the hub, Leave", "a joiner's ways out");
    check(g64_pause_gray(&f, G64_PAUSE_ROW_LEVELS), "a joiner's Level select is gray");
    f.levelsAllowed = 1;
    check(!g64_pause_gray(&f, G64_PAUSE_ROW_LEVELS), "Level select is not gray once allowed");

    /* The host of an online game with other players. */
    memset(&f, 0, sizeof f);
    f.host = f.lobby = f.levelsAllowed = 1;
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Back to the hub, Back to the lobby, Leave", "a host's ways out");
    check(g64_pause_asks(&f, G64_PAUSE_ROW_LOBBY) && g64_pause_asks(&f, G64_PAUSE_ROW_LEAVE) &&
              !g64_pause_asks(&f, G64_PAUSE_ROW_HUB),
          "Back to the lobby and Leave ask first");

    /* A pack's script moves everyone with each exit: only the host has Back to the hub, and it asks. */
    f.together = 1;
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Back to the hub, Back to the lobby, Leave",
           "a host's ways out where players stay together");
    check(g64_pause_asks(&f, G64_PAUSE_ROW_HUB), "Back to the hub asks first where it moves every player");
    f.host = f.lobby = 0;
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Leave", "a joiner's ways out where players stay together");
    f.together = 0;
    f.host = f.lobby = 1;

    /* The host of a pack with options. */
    f.options = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Mod options, Menu, Exit",
           "a host's menu with a pack's options");

    /* Custom: the host and the joiners of an online game, after Mod options. */
    f.custom = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Mod options, Custom, Menu, Exit",
           "a host's menu with Custom");
    f.host = f.lobby = f.options = 0;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Custom, Menu, Exit",
           "a joiner's menu with Custom");

    /* The level editor: Invite, no Back to the hub. */
    memset(&f, 0, sizeof f);
    f.editor = f.host = f.custom = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Menu, Invite, Exit",
           "the level editor's menu");
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Leave", "the level editor's ways out");
    check(g64_pause_gray(&f, G64_PAUSE_ROW_INVITE), "Invite is gray while the room can't open");
    f.canvas = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Settings, Menu, Invite, Exit", "the canvas has no Level select");
    /* A joiner of the level editor has no Invite. */
    f.host = f.canvas = 0;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Menu, Exit",
           "a joiner of the level editor");

    /* Singleplayer's tools with practice. */
    memset(&f, 0, sizeof f);
    f.host = f.practice = f.levelsAllowed = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Practice, Settings, Menu, Exit", "practice's menu");

    /* The Deluxe style's hub. */
    memset(&f, 0, sizeof f);
    f.deluxe = 1;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Checkpoint, Level select, Settings, Menu, Synergy Center, Exit",
           "the Deluxe style");

    /* A script hides Checkpoint and Back to the hub; it can't hide another row. */
    memset(&f, 0, sizeof f);
    f.hidden = (1u << G64_PAUSE_ROW_CHECKPOINT) | (1u << G64_PAUSE_ROW_HUB) | (1u << G64_PAUSE_ROW_SETTINGS) |
               (1u << G64_PAUSE_ROW_LEAVE);
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Level select, Settings, Menu, Exit", "a script hid Checkpoint");
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Leave", "a script hid Back to the hub, and Leave stays");

    /* A race of Glod's tournament: its track and its rules stay as they are. */
    memset(&f, 0, sizeof f);
    f.host = f.options = f.custom = f.levelsAllowed = f.cup = 1;
    f.hidden = 1u << G64_PAUSE_ROW_CHECKPOINT;
    expect(&f, G64_PAUSE_MAIN_LIST, "Continue, Settings, Menu, Exit", "a race of a cup");
    expect(&f, G64_PAUSE_EXIT_LIST, "Back, Leave", "a race of a cup is run or left");

    /* The Esc menu's rows: every row that acts, Leave last; no Continue, Menu, Exit, Synergy Center, Mod options or
       Custom. */
    memset(&f, 0, sizeof f);
    f.host = f.lobby = f.practice = f.options = f.deluxe = f.custom = 1;
    n = g64_pause_all(&f, rows);
    leaveLast = n > 0 && rows[n - 1] == G64_PAUSE_ROW_LEAVE;
    check(leaveLast, "the Esc menu's last row is Leave");
    for (i = 0; i < n; i++)
        check(rows[i] != G64_PAUSE_ROW_CONTINUE && rows[i] != G64_PAUSE_ROW_MENU && rows[i] != G64_PAUSE_ROW_EXIT &&
                  rows[i] != G64_PAUSE_ROW_DELUXE && rows[i] != G64_PAUSE_ROW_OPTIONS &&
                  rows[i] != G64_PAUSE_ROW_CUSTOM,
              "the Esc menu has only rows that act");
    check(n == 7, "the Esc menu of a host with practice has 7 rows");
}

static int grayOdd(void *ctx, int row) {
    (void)ctx;
    return row % 2 == 1;
}

static void keys(void) {
    g64_pause_list_rules flat = {4, 1, G64_PAUSE_FLAT, 0, NULL, NULL, NULL};
    g64_pause_list_rules pages = {40, 1, G64_PAUSE_PAGES, 6, NULL, NULL, NULL};
    g64_pause_list_rules values = {5, 1, G64_PAUSE_VALUES, 0, grayOdd, NULL, NULL};
    g64_pause_keys k;
    int sel, change, what;

    /* Up from the first row goes round to the last. */
    memset(&k, 0, sizeof k);
    k.up = 1;
    sel = 0;
    what = g64_pause_step(&flat, &sel, &k, NULL);
    check(what == G64_PAUSE_MOVED && sel == 3, "up from the top goes round to the bottom");
    /* Start closes from any list, B goes back. */
    memset(&k, 0, sizeof k);
    k.start = 1;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_CLOSE, "Start closes");
    memset(&k, 0, sizeof k);
    k.b = 1;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_BACK, "B goes back");
    /* A on Back goes back; A on another row picks it. */
    memset(&k, 0, sizeof k);
    k.a = 1;
    sel = 0;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_BACK, "A on Back goes back");
    sel = 2;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_PICKED, "A picks a row");
    /* Left and right do nothing in a flat list. */
    memset(&k, 0, sizeof k);
    k.right = 1;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_NOTHING && sel == 2, "right does nothing in a flat list");
    /* A long list goes a page at a time, and stops at its ends. */
    sel = 1;
    check(g64_pause_step(&pages, &sel, &k, NULL) == G64_PAUSE_MOVED && sel == 7, "right goes a page down");
    sel = 37;
    g64_pause_step(&pages, &sel, &k, NULL);
    check(sel == 39, "a page down stops at the last row");
    memset(&k, 0, sizeof k);
    k.left = 1;
    sel = 3;
    g64_pause_step(&pages, &sel, &k, NULL);
    check(sel == 0, "a page up stops at Back");
    /* Up and down pass the gray rows; values change only on a row that can be chosen. */
    memset(&k, 0, sizeof k);
    k.down = 1;
    sel = 0;
    g64_pause_step(&values, &sel, &k, NULL);
    check(sel == 2, "down passes a gray row");
    memset(&k, 0, sizeof k);
    k.left = 1;
    what = g64_pause_step(&values, &sel, &k, &change);
    check(what == G64_PAUSE_CHANGED && change == -1, "left changes a value by -1");
    sel = 0;
    check(g64_pause_step(&values, &sel, &k, &change) == G64_PAUSE_NOTHING, "left on Back does nothing");
    memset(&k, 0, sizeof k);
    k.a = 1;
    sel = 3;
    check(g64_pause_step(&values, &sel, &k, NULL) == G64_PAUSE_NOTHING, "A on a gray row does nothing");
    /* A choice past the list's end comes back into it. */
    sel = 9;
    memset(&k, 0, sizeof k);
    g64_pause_step(&flat, &sel, &k, NULL);
    check(sel == 3, "a choice past the end comes back to the last row");
}

/* A held key: it moves the choice again after a wait, and stops at the ends. */
static void repeats(void) {
    g64_pause_list_rules flat = {4, 1, G64_PAUSE_FLAT, 0, NULL, NULL, NULL};
    g64_pause_list_rules pages = {40, 1, G64_PAUSE_PAGES, 6, NULL, NULL, NULL};
    g64_pause_list_rules values = {5, 1, G64_PAUSE_VALUES, 0, grayOdd, NULL, NULL};
    g64_pause_keys k;
    int sel, change, last = 0, frames = 0, f, first = 0, count = 0;

    /* Frame 0 is the press. */
    for (f = 0; f < G64_PAUSE_REPEAT_WAIT + 5 * G64_PAUSE_REPEAT_STEP; f++)
        if (g64_pause_repeat(1, &last, &frames)) {
            first = first ? first : f;
            count++;
        }
    check(first == G64_PAUSE_REPEAT_WAIT && count == 5, "a held key repeats after the wait, on every second frame");
    check(!g64_pause_repeat(2, &last, &frames) && frames == 0, "another direction starts the wait again");
    check(!g64_pause_repeat(0, &last, &frames) && !g64_pause_repeat(0, &last, &frames) && frames == 0,
          "no direction never repeats");

    memset(&k, 0, sizeof k);
    k.down = k.repeat = 1;
    sel = 2;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_MOVED && sel == 3, "a repeat moves the choice");
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_NOTHING && sel == 3, "it stops at the last row");
    sel = 4;
    check(g64_pause_step(&values, &sel, &k, NULL) == G64_PAUSE_NOTHING && sel == 4, "also in a list with gray rows");
    memset(&k, 0, sizeof k);
    k.up = k.repeat = 1;
    sel = 0;
    check(g64_pause_step(&flat, &sel, &k, NULL) == G64_PAUSE_NOTHING && sel == 0, "it stops at the first row");
    memset(&k, 0, sizeof k);
    k.right = k.repeat = 1;
    sel = 1;
    check(g64_pause_step(&pages, &sel, &k, NULL) == G64_PAUSE_NOTHING && sel == 1, "a repeat turns no page");
    sel = 2;
    check(g64_pause_step(&values, &sel, &k, &change) == G64_PAUSE_CHANGED && change == 1, "a repeat changes a value");
}

int main(void) {
    groups();
    keys();
    repeats();
    printf("pause menu: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
