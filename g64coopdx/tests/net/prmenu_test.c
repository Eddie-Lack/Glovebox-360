/* The practice menu without the game (milestone 11): src/client/prmenu.c, prbind.c and the pages in prmenus.c, with
 * stand-ins for the tools that netplay.c has. The four C buttons, the rows, a hold of A, the repeat, the menu's
 * place when it opens again, each quick action's default binding, a new binding, and the settings file. make test
 * runs it, also under Wine (make test-windows). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/prtools.h"

static int failed;
static unsigned actions;   /* the quick actions that ran, a bit each */
static int clears[2];      /* Clear this slot, Clear all slots */
static int switchesSent;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* The tools: stand-ins. */
const char *g64_level_name(int level) { return level == 10 ? "Atlantis 1" : "a level"; }
void prt_action(int action) { actions |= 1u << action; }
int prt_in_level(void) { return 1; }
int prt_paused(void) { return 0; }
const char *prt_button(int button) { return button == PR_B ? "X" : button == PR_A ? "C" : "?"; }
void prt_slow(void) {}
int prt_checkpoints(void) { return 3; }
void prt_slot_text(char *buf, int size, int slot) { snprintf(buf, (size_t)size, "slot %d", slot); }
void prt_pool_text(char *buf, int size) { snprintf(buf, (size_t)size, "0 of 10 used"); }
void prt_recording_text(char *buf, int size) { snprintf(buf, (size_t)size, "0 frames"); }
void prt_clear_slot(int all) { clears[all != 0]++; }
int prt_cheat_on(int cheat) { return cheat == 3; }
void prt_cheats_apply(void) {}
void prt_give_pickup(int choice) { (void)choice; }
void prt_set_lives(int lives) { (void)lives; }
void prt_set_health(int health) { (void)health; }
void prt_rng(int action) { (void)action; }
int prt_rng_mode(void) { return 0; }
unsigned prt_rng_seed(void) { return 0; }
void prt_switches(void) { switchesSent++; }
void prt_mute(int which) { (void)which; }
void prt_ghost_toggle(void) {}
int prt_ghost_on(void) { return 1; }
void prt_trainers_changed(void) {}
void prt_settings_action(int arg) { (void)arg; }
void prt_settings_status(char *buf, int size) { snprintf(buf, (size_t)size, "not saved"); }
void prt_clear_bests(void) {}
void prt_save_file(void) {}
void prt_version(char *buf, int size) { snprintf(buf, (size_t)size, "test"); }
/* Milestone 12's tools. */
static int toolsSent, actionsSet, pokesSent, pokesWritten, flips, pokesCleared;
static uint8_t testRam[64];
void prt_tool(int what, int value) {
    (void)what;
    (void)value;
    toolsSent++;
}
void prt_set_action(int ball) { actionsSet |= 1 << ball; }
void prt_free_cam(void) {}
void prt_game_timer(int action) { (void)action; }
void prt_game_timer_text(char *buf, int size) { snprintf(buf, (size_t)size, "stopped 0:00.00"); }
int prt_split_line(int line, char *buf, int size) {
    snprintf(buf, (size_t)size, "a level  0:0%d.00", line);
    return line < 2;
}
void prt_poke_send(int row) {
    (void)row;
    pokesSent++;
}
void prt_poke_write(int row) {
    (void)row;
    pokesWritten++;
}
void prt_poke_clear(int row) {
    pokesCleared++;
    if (row < 0)
        memset(pr_pokes, 0, sizeof pr_pokes);
    else
        memset(&pr_pokes[row], 0, sizeof pr_pokes[row]);
}
void prt_poke_once(uint32_t address, uint32_t value, int size) {
    (void)address;
    (void)value;
    (void)size;
    pokesWritten++;
}
unsigned prt_poke_count(int row) { return (unsigned)row; }
int prt_pokes_running(void) { return 0; }
void prt_pokes_text(char *buf, int size) { snprintf(buf, (size_t)size, "0 set, 0 running"); }
void prt_pokes_apply(void) {}
void prt_flip(void) { flips++; }
void prt_flip_text(char *buf, int size) { snprintf(buf, (size_t)size, "none yet"); }
/* The memory view reads 64 bytes from RDRAM offset 0x1E76C0: the bytes' own offsets. */
uint32_t prt_memory_read(uint32_t address, int size, int *ok) {
    uint32_t v = 0;
    *ok = address >= 0x1E76C0u && address + (uint32_t)size <= 0x1E76C0u + sizeof testRam;
    if (*ok)
        memcpy(&v, testRam + (address - 0x1E76C0u), (size_t)size);
    return v;
}

int prt_collision_faces(void) { return -1; }
static int frameLogCount;
int prt_frame_log_count(void) { return frameLogCount; }
int prt_frame_log(int age, pr_frame_entry *out) {
    if (age >= frameLogCount)
        return 0;
    memset(out, 0, sizeof *out);
    out->frame = (uint32_t)(100 - age);
    out->held = PR_A;
    out->reads = 1;
    return 1;
}
void prt_frame_log_clear(void) { frameLogCount = 0; }
const char *prt_action_name(int mode, char *number, int size) {
    snprintf(number, (size_t)size, "%d", mode);
    return number;
}
static int spawnWatch, spawnMade = -1;
void prt_spawn_watch(int on) { spawnWatch = on; }
int prt_spawn_list(uint8_t *kinds, int max) {
    /* A garib, the extra life and one enemy. */
    static const uint8_t made[] = {0, 2, 19 + 23};
    int i;
    for (i = 0; i < 3 && i < max; i++)
        kinds[i] = made[i];
    return spawnWatch ? 3 : -1;
}
const char *prt_spawn_name(int kind) { return kind == 0 ? "Garib" : kind == 2 ? "Garib: extra life" : "Denis"; }
void prt_spawn(int kind) { spawnMade = kind; }
void prt_state_file(int what) { (void)what; }
int prt_inspect_line(int page, int line, char *buf, int size) {
    (void)page;
    snprintf(buf, (size_t)size, "line %d", line);
    return line < 3;
}

/* One game frame of the controllers, as netplay.c runs it: the input layer, then the menu or the quick actions.
   Returns the buttons that the game gets. */
static uint16_t game_frame(uint16_t b1, int x, int y, uint16_t b2) {
    unsigned acts = 0;
    int8_t sx = (int8_t)x, sy = (int8_t)y;
    int kind = pr_input_frame(&pr_in, &pr_set, pr_menu_open, 1, &b1, &sx, &sy, b2, &acts), a;
    if (kind == PR_FRAME_TOGGLE) {
        if (pr_menu_open)
            pr_menu_close();
        else
            pr_menu_show();
    } else if (kind == PR_FRAME_MENU && pr_menu_open && pr_in.capturing < 0) {
        pr_menu_input(pr_in.pressed, pr_in.held);
    }
    for (a = 0; a < PR_ACTIONS; a++)
        if ((acts >> a) & 1)
            prt_action(a);
    return b1;
}

static void press(uint16_t b) {
    game_frame(b, 0, 0, 0);
    game_frame(0, 0, 0, 0);
}

/* The four C buttons, one after another as fingers press them, then let go. */
static void chord(void) {
    game_frame(PR_CUP, 0, 0, 0);
    game_frame(PR_CUP | PR_CDOWN, 0, 0, 0);
    game_frame(PR_CUP | PR_CDOWN | PR_CLEFT, 0, 0, 0);
    game_frame(PR_C_ALL, 0, 0, 0);
    game_frame(0, 0, 0, 0);
}

static void menu(void) {
    int i, down;
    chord();
    check(pr_menu_open && strcmp(pr_menu_title(), "Glover Practice") == 0 && strcmp(pr_menu_row(), "Warp") == 0,
          "the four C buttons open the menu on its first page");
    check(game_frame(PR_R, 0, 0, 0) == 0, "the game gets no button while the menu is open");
    game_frame(0, 0, 0, 0);
    press(PR_DOWN);
    check(strcmp(pr_menu_row(), "Savestate") == 0, "down selects the next row");
    press(PR_A);
    check(strcmp(pr_menu_title(), "Savestate") == 0 && pr_menu_depth() == 1, "A opens a page");
    press(PR_DOWN);
    press(PR_DOWN);
    check(strcmp(pr_menu_row(), "Load state") == 0, "the page's rows are the practice ROM's");
    chord();
    check(!pr_menu_open, "the four C buttons close the menu");
    chord();
    check(pr_menu_open && strcmp(pr_menu_title(), "Savestate") == 0 && strcmp(pr_menu_row(), "Load state") == 0,
          "the menu opens again where it was closed");
    actions = 0;
    press(PR_A);
    check(actions == 1u << PR_ACT_LOAD_STATE && !pr_menu_open, "A on Load state runs its quick action and closes the menu");
    /* Clear all slots needs A held. */
    chord();
    press(PR_UP);
    press(PR_UP);
    check(strcmp(pr_menu_row(), "Slot") == 0, "up selects the row before");
    for (i = 0; i < 13; i++)
        press(PR_DOWN);
    check(strcmp(pr_menu_row(), "Clear all slots") == 0, "Clear all slots is the last row");
    clears[1] = 0;
    press(PR_A);
    check(clears[1] == 0, "a short press of A on a hold row does nothing");
    for (i = 0; i < 40; i++)
        game_frame(PR_A, 0, 0, 0);
    game_frame(0, 0, 0, 0);
    check(clears[1] == 1, "A held on a hold row runs it once");
    press(PR_B);
    check(pr_menu_depth() == 0 && strcmp(pr_menu_row(), "Savestate") == 0, "B goes back to the page before");
    /* The repeat: down held moves on by itself. */
    for (down = 0; down < 30; down++)
        game_frame(PR_DOWN, 0, 0, 0);
    game_frame(0, 0, 0, 0);
    check(strcmp(pr_menu_row(), "Savestate") != 0 && strcmp(pr_menu_row(), "HUD") != 0, "down held repeats");
    while (pr_menu_depth() == 0 && strcmp(pr_menu_row(), "Ball controls") != 0)
        press(PR_UP);
    switchesSent = 0;
    press(PR_RIGHT);
    check(pr_set.ballNormal == 1 && switchesSent == 1, "Ball controls changes to Normal, and the game is told");
    press(PR_LEFT);
    chord();
}

static void bindings(void) {
    static const struct {
        int stick, x, y;
        uint16_t dpad;
        int action;
    } cases[] = {
        {1, 0, 80, PR_UP, PR_ACT_RESET},          {1, 0, 80, PR_RIGHT, PR_ACT_CHECKPOINT},
        {1, 0, 80, PR_DOWN, PR_ACT_WARP},         {1, 0, 80, PR_LEFT, PR_ACT_HUD},
        {2, 0, -80, PR_UP, PR_ACT_FRAME_ADVANCE}, {2, 0, -80, PR_RIGHT, PR_ACT_FRAME_STEP},
        {2, 0, -80, PR_LEFT, PR_ACT_SLOW_MOTION}, {3, -80, 0, PR_UP, PR_ACT_SAVE_STATE},
        {3, -80, 0, PR_DOWN, PR_ACT_LOAD_STATE},  {3, -80, 0, PR_LEFT, PR_ACT_RECORD},
        {3, -80, 0, PR_RIGHT, PR_ACT_PLAY},
    };
    unsigned i;
    int ok = 1, hidden = 1;
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint16_t b;
        actions = 0;
        game_frame(0, cases[i].x, cases[i].y, 0);
        b = game_frame(cases[i].dpad, cases[i].x, cases[i].y, 0);
        ok &= actions == 1u << cases[i].action;
        hidden &= b == 0;
        /* Held on, the press doesn't reach the game; let go, the game has the D-pad again. */
        hidden &= game_frame(cases[i].dpad, cases[i].x, cases[i].y, 0) == 0;
        game_frame(0, 0, 0, 0);
        hidden &= game_frame(cases[i].dpad, 0, 0, 0) == cases[i].dpad;
        game_frame(0, 0, 0, 0);
    }
    check(ok, "the stick and a D-pad press make each quick action of the practice ROM's defaults");
    check(hidden, "the game sees no press of a quick action until it is let go");
    actions = 0;
    game_frame(PR_UP, 0, 0, 0);
    game_frame(0, 0, 0, 0);
    game_frame(PR_UP, 30, 30, 0);
    game_frame(0, 0, 0, 0);
    check(actions == 0, "the D-pad alone, or with the stick between directions, makes no action");
    /* A new binding: Bindings, Reset level, then L and R on controller 2. */
    chord();
    while (strcmp(pr_menu_row(), "Bindings") != 0)
        press(PR_DOWN);
    press(PR_A);
    check(strcmp(pr_menu_title(), "Bindings") == 0 && strcmp(pr_menu_row(), "Reset level") == 0,
          "Bindings lists the quick actions");
    press(PR_A);
    for (i = 0; i < 4; i++)
        game_frame(0, 0, 0, 0);
    game_frame(0, 0, 0, PR_L);
    game_frame(0, 0, 0, PR_L | PR_R);
    game_frame(0, 0, 0, 0);
    check(pr_set.bindButtons[PR_ACT_RESET] == (PR_L | PR_R) && pr_set.bindWhere[PR_ACT_RESET] == PR_BIND_PORT2,
          "a new binding takes the buttons pressed together on controller 2");
    chord();
    actions = 0;
    game_frame(0, 0, 0, PR_L | PR_R);
    game_frame(0, 0, 0, 0);
    check(actions == 1u << PR_ACT_RESET, "controller 2's binding runs its action");
    actions = 0;
    game_frame(PR_UP, 0, 80, 0);
    game_frame(0, 0, 0, 0);
    check(actions == 0, "the old binding of the action is gone");
    pr_bindings_default(&pr_set);
}

static void settings(void) {
    char text[4096];
    pr_settings a, b;
    int n;
    pr_settings_default(&a);
    a.menuOpacity = 2;
    a.menuAcross = 3;
    a.hud[PR_HUD_LAG].on = 1;
    a.hud[PR_HUD_LAG].x = 140;
    a.bindButtons[PR_ACT_PLAY] = PR_L | PR_Z;
    a.bindWhere[PR_ACT_PLAY] = PR_BIND_PORT2;
    a.trainerHold = 4;
    a.hud[PR_HUD_LOG].x = 100;
    a.hud[PR_HUD_LOG].y = 30;
    n = pr_settings_write(&a, text, sizeof text);
    pr_settings_default(&b);
    check(n > 0 && pr_settings_parse(&b, text, (size_t)n) > 0 && pr_settings_equal(&a, &b),
          "the settings file reads back as it was written");
    pr_settings_default(&b);
    check(pr_settings_parse(&b, "menu_opacity 3\n", 15) == -1 && b.menuOpacity == 5,
          "a file without the first line is not a settings file");
    {
        static const char start[] = "g64coopdx practice settings 2\nbind hide_hud 4096 0\nbind warp 4096 2\n"
                                    "bind reset 4128 0\n";
        pr_settings_default(&b);
        pr_settings_default(&a);
        pr_settings_parse(&b, start, sizeof start - 1);
        check(b.bindButtons[PR_ACT_HUD] == a.bindButtons[PR_ACT_HUD] && b.bindButtons[PR_ACT_WARP] == PR_START &&
                  b.bindButtons[PR_ACT_RESET] == (PR_START | PR_L),
              "a file's binding of Start alone is left out, and Start with a stick or a button is kept");
    }
    {
        static const char bad[] = "g64coopdx practice settings 1\nmenu_opacity 9\nhud nothing 1 2 3\nbind 99 1 0\n"
                                  "menu_across 1\nhud timer 1 200 300\ntrainer_hold 0\ntrainer_hold 5\n"
                                  "hud trainer_log 1 161 20\n\x01\x02\n";
        pr_settings_default(&b);
        pr_settings_parse(&b, bad, sizeof bad - 1);
        check(b.menuOpacity == 5 && b.menuAcross == 1 && b.hud[PR_HUD_TIMER].x == 55 && b.trainerHold == 2 &&
                  b.hud[PR_HUD_LOG].x == 152 && b.hud[PR_HUD_LOG].y == 22,
              "values out of range are left out, and good lines are kept");
    }
    {
        /* A file saved before the timer was off at first, and the same lines in a file of today. */
        static const char old[] = "g64coopdx practice settings 1\nhud timer 1 60 100\nhud lag 1 152 44\n";
        static const char now[] = "g64coopdx practice settings 2\nhud timer 1 60 100\nhud lag 1 152 44\n";
        pr_settings_default(&b);
        check(!b.hud[PR_HUD_TIMER].on, "the timer is off at first");
        check(pr_settings_parse(&b, old, sizeof old - 1) == 2 && !b.hud[PR_HUD_TIMER].on && b.hud[PR_HUD_TIMER].x == 60 &&
                  b.hud[PR_HUD_LAG].on,
              "a settings file of version 1 reads with its timer off and the rest as saved");
        pr_settings_default(&b);
        check(pr_settings_parse(&b, now, sizeof now - 1) == 2 && b.hud[PR_HUD_TIMER].on,
              "a settings file of version 2 keeps its timer");
        check(pr_settings_parse(&b, "g64coopdx practice settings 3\n", 30) == -1, "another version is not a settings file");
    }
    {
        pr_look l1 = {1, 2, 2}, l6 = {6, 2, 2};
        check((pr_menu_panel_color(&l1, 0) & 0xFF) < (pr_menu_panel_color(&l6, 0) & 0xFF),
              "the menu's opacity changes the panel's alpha");
    }
}

static void draw(void) {
    static pr_draw d;
    pr_look l = {5, 2, 2};
    int i, text = 0, inside = 1;
    chord();
    pr_draw_clear(&d);
    pr_menu_draw(&d, &l);
    for (i = 0; i < d.count; i++) {
        text += d.item[i].text && strcmp(d.item[i].s, pr_menu_title()) == 0;
        inside &= d.item[i].x0 >= 0 && d.item[i].y0 >= 0 && d.item[i].x0 < 320 && d.item[i].y0 < 240;
    }
    if (!(d.count > 10 && text == 1 && inside))
        printf("     %d items, title %d, inside %d, open %d, %s\n", d.count, text, inside, pr_menu_open, pr_menu_title());
    check(d.count > 10 && text == 1 && inside, "the menu draws its title and rows on the 320 by 240 screen");
    chord();
}

/* Walks from the first page to a row: the pages' titles, then the row. */
static int go(const char *const *path, int n) {
    int i, k;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 40 && strcmp(pr_menu_row(), path[i]) != 0; k++)
            press(PR_DOWN);
        if (strcmp(pr_menu_row(), path[i]) != 0)
            return 0;
        if (i < n - 1)
            press(PR_A);
    }
    return 1;
}

static void back_out(void) {
    while (pr_menu_depth() > 0 || pr_menu_view)
        press(PR_B);
}

/* Milestone 12's rows: the game's tools, Set action, the full-game timer, the controller display, Memory and its
   pokes, and Memory corruption. */
static void tools(void) {
    static const char *const moon[] = {"Game", "Movement and camera", "Moon jump"};
    static const char *const glove[] = {"Game", "Set action", "Set glove action"};
    static const char *const chaos[] = {"Game", "Chaos inputs"};
    static const char *const timer[] = {"HUD", "Full-game timer", "Splits"};
    static const char *const pad[] = {"HUD", "Controller display"};
    static const char *const memory[] = {"Inspect", "Memory"};
    static const char *const flip[] = {"Inspect", "Memory corruption", "Flip one random bit"};
    static const char *const rows[] = {"Noclip", "Noclip speed", "Free camera", "Camera speed"};
    int i, ok = 1;
    unsigned v;
    chord();
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    check(go(moon, 3) && strcmp(pr_menu_title(), "Movement and camera") == 0, "Game has Movement and camera");
    check(strcmp(pr_menu_hint(), "Modified game! Hold L (port 2, or stick up + L)") == 0,
          "Moon jump shows the practice ROM's hint");
    press(PR_A);
    check(pr_state.moonJump == 1, "A turns moon jump on");
    for (i = 0; i < 4; i++) {
        press(PR_DOWN);
        ok &= strcmp(pr_menu_row(), rows[i]) == 0;
    }
    check(ok, "the page's rows are the practice ROM's: Noclip, Noclip speed, Free camera, Camera speed");
    press(PR_RIGHT);
    check(pr_state.cameraSpeed == 1, "Camera speed changes to fast");
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    check(go(glove, 3), "Game has Set action");
    actionsSet = 0;
    press(PR_A);
    check(actionsSet == 1, "Set glove action asks for the glove's action");
    press(PR_UP);
    press(PR_RIGHT);
    press(PR_RIGHT);
    check(pr_state.setGlove == 2, "Glove action's list starts idle, walk, jump");
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    check(go(chaos, 2), "Game has Chaos inputs");
    press(PR_RIGHT);
    check(pr_state.chaos == 1 && strcmp(pr_menu_hint(), "Modified game! Off while recording") == 0,
          "Chaos inputs changes to rare, with its hint");
    press(PR_LEFT);
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    check(go(timer, 3), "HUD has the full-game timer and its splits");
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    check(go(pad, 2), "HUD has the controller display");
    press(PR_RIGHT);
    check(pr_state.padDisplay == 1, "Controller display changes to controller 1");
    press(PR_LEFT);
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    for (i = 0; i < (int)sizeof testRam; i++)
        testRam[i] = (uint8_t)i;
    check(go(memory, 2), "Inspect has Memory");
    press(PR_A);
    check(pr_menu_view == &pr_memory_view, "A opens the memory view");
    press(PR_A);
    check(pr_watch[0] == 0x801E76D4u, "A watches the view's word");
    v = 0;
    {
        int got;
        v = prt_memory_read(0x1E76D4u, 4, &got);
    }
    pokesSent = 0;
    press(PR_Z);
    check(pr_pokes[0].address == 0x801E76D4u && pr_pokes[0].value == v && pr_pokes[0].mode == PR_POKE_FREEZE &&
              pokesSent == 1,
          "Z makes the word a poke that holds its value");
    pokesWritten = 0;
    press(PR_R);
    press(PR_UP);
    check(pokesWritten == 1, "an edit in place is a poke that writes once");
    press(PR_START);
    press(PR_RIGHT);
    check(pr_pokes[0].mode == PR_POKE_RANDOM && pokesSent == 2, "the pokes page changes a poke's mode and sends it");
    pokesCleared = 0;
    press(PR_Z);
    check(pr_pokes[0].address == 0 && pokesCleared == 1, "Z clears the poke");
    press(PR_B);
    press(PR_B);
    check(!pr_menu_view, "B leaves the pokes page, then the view");
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    flips = 0;
    check(go(flip, 3), "Inspect has Memory corruption");
    press(PR_A);
    check(flips == 1 && !pr_menu_open, "Flip one random bit asks for a flip and closes the menu");
    memset(pr_watch, 0, sizeof pr_watch);
}

/* Milestone 13's picture tools: Fog in Game, Hide objects in Inspect. */
static void view_tools(void) {
    static const char *const fog[] = {"Game", "Fog"};
    static const char *const hide[] = {"Inspect", "Hide objects", "Sky"};
    static const char *const all[] = {"Show everything"};
    chord();
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    pr_state.fogOff = 0;
    check(go(fog, 2), "Game has Fog");
    press(PR_RIGHT);
    check(pr_state.fogOff == 1, "Fog turns off");
    press(PR_LEFT);
    check(pr_state.fogOff == 0, "Fog is as the level again");
    back_out();
    while (strcmp(pr_menu_row(), "Warp") != 0)
        press(PR_UP);
    pr_state.hide = 0;
    check(go(hide, 3), "Inspect has Hide objects");
    press(PR_A);
    check(pr_state.hide == 1u << 9, "A hides the sky");
    press(PR_UP);
    press(PR_A);
    check(pr_state.hide == (1u << 9 | 1u << 8), "A hides the debris too");
    check(go(all, 1), "Hide objects has Show everything");
    press(PR_A);
    check(pr_state.hide == 0, "Show everything shows every kind");
    back_out();
    {
        static const char *const coll[] = {"Inspect", "Collision view", "Collision view"};
        static const char *const floors[] = {"Faces shown", "Floors"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.collMode = 0;
        pr_state.collHidden = 0;
        check(go(coll, 3), "Inspect has Collision view");
        press(PR_RIGHT);
        check(pr_state.collMode == 1, "the collision view turns on see-through");
        check(go(floors, 2), "Collision view has Faces shown");
        press(PR_A);
        check(pr_state.collHidden == 1, "A hides the floors");
        press(PR_A);
        check(pr_state.collHidden == 0, "A shows them again");
        pr_state.collMode = 0;
        back_out();
    }
    {
        static const char *const log[] = {"Inspect", "Frame log"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        frameLogCount = 3;
        pr_state.frameLog = 0;
        check(go(log, 2), "Inspect has Frame log");
        press(PR_A);
        check(pr_menu_view != NULL, "A opens the frame log");
        press(PR_L);
        check(pr_state.frameLog == 1, "L turns the frame log on");
        press(PR_Z);
        check(frameLogCount == 0, "Z clears the frame log");
        press(PR_B);
        check(pr_menu_view == NULL, "B leaves the frame log");
        pr_state.frameLog = 0;
        back_out();
    }
    {
        /* Start alone keeps the pause menu; with the stick held it can be bound. */
        static const char *const hide[] = {"Bindings", "Hide HUD"};
        uint16_t was = pr_set.bindButtons[PR_ACT_HUD];
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        check(go(hide, 2), "Bindings has Hide HUD");
        press(PR_A);
        game_frame(0, 0, 0, 0);
        game_frame(0, 0, 0, 0);
        press(PR_START);
        check(pr_in.capturing < 0 && pr_set.bindButtons[PR_ACT_HUD] == was, "Start alone leaves a binding as it was");
        back_out();
    }
    {
        /* All cheats off: the rows say off at once, a second press changes nothing, and a later pick comes on. */
        static const char *const all[] = {"Game", "Cheats", "All cheats off"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.cheatToggles = 1u << 3;
        check(go(all, 3), "Cheats has All cheats off");
        press(PR_A);
        press(PR_A);
        check(pr_state.cheatToggles == 1u << 22, "All cheats off drops what was chosen before, and stays chosen");
        pr_state.cheatToggles = 0;
        back_out();
    }
    {
        static const char *const spawn[] = {"Inspect", "Spawn actor"};
        static const char *const warp[] = {"Warp", "Difficulty"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        check(go(spawn, 2), "Inspect has Spawn actor");
        check(pr_menu_hint() && strcmp(pr_menu_hint(), "Modified game! May crash") == 0, "Spawn actor warns");
        press(PR_A);
        check(pr_menu_view != NULL && spawnWatch, "A opens Spawn actor, which asks for the game's list");
        press(PR_DOWN);
        press(PR_DOWN);
        press(PR_A);
        check(spawnMade == 19 + 23 && !pr_menu_open && !spawnWatch, "A makes the third kind and closes the menu");
        chord();
        back_out();
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.difficulty = 0;
        check(go(warp, 2), "Warp has Difficulty");
        press(PR_RIGHT);
        press(PR_RIGHT);
        check(pr_state.difficulty == 2, "Difficulty goes to Medium");
        pr_state.difficulty = 0;
        back_out();
    }
    {
        static const char *const line[] = {"Game", "Trainers", "Line keeper"};
        static const char *const log[] = {"Trainer log"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.trainers = 0;
        pr_state.trainerLog = 0;
        check(go(line, 3), "Trainers has Line keeper");
        press(PR_A);
        check(pr_state.trainers == 4, "A turns the line keeper on");
        check(go(log, 1), "Trainers has Trainer log");
        press(PR_RIGHT);
        check(pr_state.trainerLog == 1, "the trainers' log shows 5 lines");
        pr_state.trainers = pr_state.trainerLog = 0;
        back_out();
    }
    {
        /* Milestone 14's rows. */
        static const char *const moon[] = {"Game", "Trainers", "Moon Pound aim"};
        static const char *const boss[] = {"Boss windows"};
        static const char *const clip[] = {"Wall clip"};
        static const char *const holes[] = {"Inspect", "Collision view", "Collision view", "Moon Pound holes"};
        static const char *const hold[] = {"Settings", "Trainer result hold"};
        static const char *const place[] = {"HUD", "Layout", "Trainer log x"};
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.trainers = 0;
        check(go(moon, 3), "Trainers has Moon Pound aim");
        press(PR_A);
        check(go(boss, 1), "Trainers has Boss windows");
        press(PR_A);
        check(go(clip, 1), "Trainers has Wall clip");
        press(PR_A);
        check(pr_state.trainers == 8 + 16 + 32, "A turns each of the three on");
        pr_state.trainers = 0;
        back_out();
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        pr_state.collHoles = 0;
        check(go(holes, 4), "Collision view has Moon Pound holes");
        press(PR_A);
        check(pr_state.collHoles == 1, "A turns the Moon Pound holes on");
        pr_state.collHoles = 0;
        back_out();
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        check(go(hold, 2), "Settings has Trainer result hold");
        press(PR_RIGHT);
        check(pr_set.trainerHold == 3, "the result hold goes to 2 s");
        pr_set.trainerHold = 2;
        back_out();
        while (strcmp(pr_menu_row(), "Warp") != 0)
            press(PR_UP);
        check(go(place, 3), "HUD layout has the trainer log's place");
        press(PR_LEFT);
        check(pr_set.hud[PR_HUD_LOG].x == 151, "the trainer log's x moves");
        pr_set.hud[PR_HUD_LOG].x = 152;
        back_out();
    }
}

int main(void) {
    pr_menus_init();
    pr_settings_default(&pr_set);
    menu();
    bindings();
    settings();
    draw();
    tools();
    view_tools();
    printf("%s the practice menu\n", failed ? "FAIL" : "ok  ");
    return failed;
}
