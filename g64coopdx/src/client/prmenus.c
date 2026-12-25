/* The practice menu's pages (prtools.h), as the practice ROM's practice/src/menus.c has them. Rows of tools that
 * g64coopdx doesn't have are left out (docs/console-faithful.md, milestones 11 and 12). */
#include <string.h>

#include "pack.h"
#include "prtools.h"

pr_run pr_state;
pr_settings pr_set;
pr_input pr_in;
char pr_message_text[64];
int pr_message_frames;

#define COUNT(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))
#define ITEM(l, k, lo, hi, a, fn, ...) {.label = l, .kind = k, .min = lo, .max = hi, .arg = a, .action = fn, __VA_ARGS__}
#define TOGGLE(label, ptr) ITEM(label, PR_ITEM_TOGGLE, 0, 1, 0, NULL, .value = ptr)
#define TOGGLE_FN(label, ptr, fn) ITEM(label, PR_ITEM_TOGGLE, 0, 1, 0, fn, .value = ptr)
#define NUMBER(label, ptr, lo, hi) ITEM(label, PR_ITEM_NUMBER, lo, hi, 0, NULL, .value = ptr)
#define NUMBER_FN(label, ptr, lo, hi, fn) ITEM(label, PR_ITEM_NUMBER, lo, hi, 0, fn, .value = ptr)
#define CHOICE(label, ptr, nm, n) ITEM(label, PR_ITEM_CHOICE, 0, (n) - 1, 0, NULL, .value = ptr, .names = nm)
#define CHOICE_FN(label, ptr, lo, hi, nm, fn) ITEM(label, PR_ITEM_CHOICE, lo, hi, 0, fn, .value = ptr, .names = nm)
#define SUBMENU(label, menu) ITEM(label, PR_ITEM_SUBMENU, 0, 0, 0, NULL, .submenu = &menu)
#define ACTION(label, fn, a) ITEM(label, PR_ITEM_ACTION, 0, 0, a, fn)
#define QUICK(label, a) ITEM(label, PR_ITEM_QUICK, 0, 0, a, request)
#define STATE(label, fn, inf, a) ITEM(label, PR_ITEM_ACTION, 0, 0, a, fn, .info = inf)
#define INFO(label, fn) ITEM(label, PR_ITEM_INFO, 0, 0, 0, NULL, .info = fn)
#define BIND(label, a) ITEM(label, PR_ITEM_BIND, 0, 0, a, NULL)
#define VIEW(label, v) ITEM(label, PR_ITEM_VIEW, 0, 0, 0, NULL, .view = &v)
#define WARN_ACTION(label, fn, a, h) ITEM(label, PR_ITEM_ACTION, 0, 0, a, fn, .hint = h)
#define HOLD_ACTION(label, fn, a, h) ITEM(label, PR_ITEM_ACTION, PR_HOLD, 0, a, fn, .hint = h)
#define MENU(name, title, items) const pr_menu name = {title, items, COUNT(items), 0, 0}

void pr_message(const char *text) {
    pr_format(pr_message_text, sizeof pr_message_text, "%s", text);
    pr_message_frames = text[0] ? 40 : 0;
}

/* The actions that change the level act once the menu is closed. */
static void request(int action) {
    prt_action(action);
    if (action == PR_ACT_RESET || action == PR_ACT_WARP || action == PR_ACT_CHECKPOINT ||
        action == PR_ACT_GOTO_CHECKPOINT || action == PR_ACT_SAVE_STATE || action == PR_ACT_LOAD_STATE ||
        action == PR_ACT_RECORD || action == PR_ACT_PLAY)
        pr_menu_close();
}

static void on_off(char *buf, int size, int on) { pr_format(buf, size, "%s", on ? "on" : "off"); }

/* HUD: places in units of 2 pixels, x up to 160, y up to 120. */
#define PLACE(label, item) NUMBER(label " x", &pr_set.hud[item].x, 0, 160), NUMBER(label " y", &pr_set.hud[item].y, 0, 120)
static const pr_item layoutItems[] = {
    PLACE("Timer", PR_HUD_TIMER),         PLACE("Input display", PR_HUD_INPUT), PLACE("Glove", PR_HUD_GLOVE),
    PLACE("Ball", PR_HUD_BALL),           PLACE("Action", PR_HUD_ACTION),       PLACE("Frame counter", PR_HUD_FRAMES),
    PLACE("Lag counter", PR_HUD_LAG),     PLACE("Random seed", PR_HUD_RNG),     PLACE("Last level time", PR_HUD_LAST),
    PLACE("Full-game timer", PR_HUD_GAME), PLACE("Watch list", PR_HUD_WATCH),
    NUMBER("Controller display x", &pr_set.hud[PR_HUD_PAD].x, 0, 160),
    NUMBER("Controller display y", &pr_set.hud[PR_HUD_PAD].y, 0, 120),
    PLACE("Trainer log", PR_HUD_LOG),
};
static const pr_menu layoutMenu = {"HUD layout", layoutItems, COUNT(layoutItems), 0, 1};

static const pr_item counterItems[] = {
    TOGGLE("Frame counter", &pr_set.hud[PR_HUD_FRAMES].on),
    TOGGLE("Lag counter", &pr_set.hud[PR_HUD_LAG].on),
    TOGGLE("Random seed", &pr_set.hud[PR_HUD_RNG].on),
    TOGGLE("Last level time", &pr_set.hud[PR_HUD_LAST].on),
};
static MENU(counterMenu, "Counters", counterItems);

/* The full-game timer and its splits. */
static const char *const splitNames[] = {"each level", "each crystal"};
static void game_timer_action(int arg) { prt_game_timer(arg); }
static void game_timer_text(char *buf, int size, int arg) {
    (void)arg;
    prt_game_timer_text(buf, size);
}
static uint8_t splitRows = 64;
static void split_text(char *buf, int size, int arg) {
    if (!prt_split_line(arg, buf, size))
        buf[0] = '\0';
}
static const pr_item splitItems[] = {
    ITEM("", PR_ITEM_INFO, 0, 0, 0, NULL, .info = split_text, .value = &splitRows),
};
static const pr_menu splitMenu = {"Splits", splitItems, 0, 1, 0};

static const pr_item gameTimerItems[] = {
    TOGGLE("Show the full-game timer", &pr_set.hud[PR_HUD_GAME].on),
    CHOICE("Splits", &pr_set.splitByCrystal, splitNames, 2),
    ACTION("Start now", game_timer_action, 0),
    ACTION("Stop and clear", game_timer_action, 1),
    INFO("Time", game_timer_text),
    SUBMENU("Splits", splitMenu),
};
static MENU(gameTimerMenu, "Full-game timer", gameTimerItems);

static const char *const padDisplayNames[] = {"off", "controller 1", "controller 2"};
static const char *const padSizeNames[] = {"50%", "75%", "100%", "125%", "150%", "200%"};

static void hud_hidden_text(char *buf, int size, int arg) {
    (void)arg;
    on_off(buf, size, pr_state.hudHidden);
}

static const pr_item hudItems[] = {
    TOGGLE("Timer", &pr_set.hud[PR_HUD_TIMER].on),
    TOGGLE("Timer in frames too", &pr_set.timerFrames),
    TOGGLE("Input display", &pr_set.hud[PR_HUD_INPUT].on),
    TOGGLE("Input history", &pr_set.inputHistory),
    CHOICE("Controller display", &pr_state.padDisplay, padDisplayNames, 3),
    CHOICE("Controller display size", &pr_state.padSize, padSizeNames, 6),
    TOGGLE("Glove position and speed", &pr_set.hud[PR_HUD_GLOVE].on),
    TOGGLE("Ball position and speed", &pr_set.hud[PR_HUD_BALL].on),
    TOGGLE("Glove action", &pr_set.hud[PR_HUD_ACTION].on),
    SUBMENU("Counters", counterMenu),
    SUBMENU("Full-game timer", gameTimerMenu),
    TOGGLE("Text shadow", &pr_set.hudShadow),
    SUBMENU("Layout", layoutMenu),
    STATE("Hide HUD", request, hud_hidden_text, PR_ACT_HUD),
};
static MENU(hudMenu, "HUD", hudItems);

/* Warp. */
static const char *levelNames[PR_WARP_LEVELS];

static void checkpoint_changed(int arg) {
    int count = prt_checkpoints();
    (void)arg;
    if (prt_in_level() && count > 0 && pr_state.checkpoint > count - 1)
        pr_state.checkpoint = (uint8_t)(count - 1);
}

static void checkpoint_text(char *buf, int size, int arg) {
    (void)arg;
    if (!prt_in_level())
        pr_format(buf, size, "not in a level");
    else
        pr_format(buf, size, "%d of %d", pr_state.checkpoint, prt_checkpoints() - 1);
}

static const char *const warpLivesNames[] = {"as is", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
static const char *const warpPowerNames[PR_PICKUPS + 1] = {
    "none",       "Rubber ball", "Stun",         "Death",          "Frog",       "Suction",
    "Hercules",   "Speed up",    "Rotor blades", "Bowling ball",   "Power ball", "Ball bearing",
    "Beach ball", "Snow ball",   "Crystal ball", "Boomerang ball", "Vanish ball",
};

static const char *const difficultyNames[] = {"as the file", "Easy", "Medium", "Hard"};
static const pr_item warpItems[] = {
    ITEM("Level", PR_ITEM_CHOICE, 0, PR_WARP_LEVELS - 1, 1, NULL, .value = &pr_state.warpLevel, .names = levelNames),
    QUICK("Go", PR_ACT_WARP),
    QUICK("Reset level", PR_ACT_RESET),
    QUICK("Last checkpoint", PR_ACT_CHECKPOINT),
    NUMBER_FN("Checkpoint", &pr_state.checkpoint, 0, 40, checkpoint_changed),
    INFO("Checkpoints", checkpoint_text),
    QUICK("Go to checkpoint", PR_ACT_GOTO_CHECKPOINT),
    CHOICE("Lives", &pr_state.warpLives, warpLivesNames, 11),
    NUMBER("Garibs", &pr_state.warpGaribs, 0, 99),
    CHOICE("Power-up", &pr_state.warpPower, warpPowerNames, PR_PICKUPS + 1),
    CHOICE("Difficulty", &pr_state.difficulty, difficultyNames, 4),
};
static MENU(warpMenu, "Warp", warpItems);

/* Frame advance. */
static const char *const slowNames[] = {"off", "1/2", "1/3", "1/4"};

static void frame_advance_text(char *buf, int size, int arg) {
    (void)arg;
    on_off(buf, size, prt_paused());
}

static void slow_changed(int arg) {
    (void)arg;
    prt_slow();
}

static const pr_item timeItems[] = {
    STATE("Frame advance", request, frame_advance_text, PR_ACT_FRAME_ADVANCE),
    QUICK("Frame step", PR_ACT_FRAME_STEP),
    CHOICE_FN("Slow motion", &pr_state.slowMotion, 0, 3, slowNames, slow_changed),
};
static MENU(timeMenu, "Frame advance", timeItems);

/* Savestate. */
static void recording_text(char *buf, int size, int arg) {
    (void)arg;
    prt_recording_text(buf, size);
}

static const char *const slotNames[PR_SLOTS] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};

static void slot_text(char *buf, int size, int arg) {
    (void)arg;
    prt_slot_text(buf, size, pr_state.slot);
}

static void pool_text(char *buf, int size, int arg) {
    (void)arg;
    prt_pool_text(buf, size);
}

static void clear_slot(int arg) { prt_clear_slot(arg); }
static void state_file(int arg) { prt_state_file(arg); }

static const pr_item stateItems[] = {
    CHOICE("Slot", &pr_state.slot, slotNames, PR_SLOTS),
    QUICK("Save state", PR_ACT_SAVE_STATE),
    QUICK("Load state", PR_ACT_LOAD_STATE),
    QUICK("Record input", PR_ACT_RECORD),
    QUICK("Play recording", PR_ACT_PLAY),
    INFO("Recording", recording_text),
    INFO("This slot", slot_text),
    INFO("Pool", pool_text),
    ACTION("Write slot to file", state_file, 0),
    ACTION("Read slot from file", state_file, 1),
    ACTION("Write recording to file", state_file, 2),
    ACTION("Read recording from file", state_file, 3),
    ITEM("Clear this slot", PR_ITEM_ACTION, PR_HOLD, 0, 0, clear_slot),
    HOLD_ACTION("Clear all slots", clear_slot, 1, "Forgets every saved state"),
};
static MENU(stateMenu, "Savestate", stateItems);

static const pr_item bindItems[] = {
    BIND("Reset level", PR_ACT_RESET),
    BIND("Warp", PR_ACT_WARP),
    BIND("Last checkpoint", PR_ACT_CHECKPOINT),
    BIND("Go to checkpoint", PR_ACT_GOTO_CHECKPOINT),
    BIND("Frame advance", PR_ACT_FRAME_ADVANCE),
    BIND("Frame step", PR_ACT_FRAME_STEP),
    BIND("Slow motion", PR_ACT_SLOW_MOTION),
    BIND("Hide HUD", PR_ACT_HUD),
    BIND("Save state", PR_ACT_SAVE_STATE),
    BIND("Load state", PR_ACT_LOAD_STATE),
    BIND("Record input", PR_ACT_RECORD),
    BIND("Play recording", PR_ACT_PLAY),
};
static MENU(bindMenu, "Bindings", bindItems);

/* The game's cheats, in the game's order. */
static const char *const cheatNames[] = {
    "Locate garibs",   "Call ball",       "Checkpoints",  "Infinite lives", "Power ball",  "Control ball",
    "Infinite energy", "Enemy ball",      "Low gravity",  "Big ball",       "Fish eye",    "Camera rotate R",
    "Camera rotate L", "Mad garibs",      "Death spell",  "Frog spell",     "Hercules",    "Speed up",
    "Boomerang ball",  "Vanish ball",     "Froggy",       "Secret cheat",   "All cheats off", "Level select",
    "Open portals",    "Open levels",
};

/* A cheat chosen in this visit shows the value it will have once the menu closes. */
static void cheat_text(char *buf, int size, int arg) {
    if (arg == 11 || arg == 12 || arg == 22)
        buf[0] = '\0';
    else
        on_off(buf, size, prt_cheat_on(arg) ^ ((pr_state.cheatToggles >> arg) & 1));
}

/* All cheats off takes the place of what was chosen before it. */
static void toggle_cheat(int arg) {
    if (arg == 22)
        pr_state.cheatToggles = 1u << 22;
    else
        pr_state.cheatToggles ^= 1u << arg;
}

#define CHEAT(n) STATE(cheatNames[n], toggle_cheat, cheat_text, n)
static const pr_item cheatItems[] = {
    CHEAT(0),  CHEAT(1),  CHEAT(2),  CHEAT(3),  CHEAT(4),  CHEAT(5),  CHEAT(6),  CHEAT(7),  CHEAT(8),
    CHEAT(9),  CHEAT(10), CHEAT(11), CHEAT(12), CHEAT(13), CHEAT(14), CHEAT(15), CHEAT(16), CHEAT(17),
    CHEAT(18), CHEAT(19), CHEAT(20), CHEAT(21), CHEAT(22), CHEAT(23), CHEAT(24), CHEAT(25),
};
static MENU(cheatMenu, "Cheats", cheatItems);

static void mute_text(char *buf, int size, int arg) { on_off(buf, size, arg == 0 ? pr_state.musicMuted : pr_state.sfxMuted); }
static void mute(int arg) { prt_mute(arg); }

static void give_pickup(int arg) {
    (void)arg;
    prt_give_pickup(pr_state.pickup);
}

static const pr_item pickupItems[] = {
    CHOICE("Power-up", &pr_state.pickup, warpPowerNames + 1, PR_PICKUPS),
    ACTION("Give", give_pickup, 0),
};
static MENU(pickupMenu, "Power-ups", pickupItems);

static void rng_text(char *buf, int size, int arg) {
    (void)arg;
    if (prt_rng_mode() == 1)
        pr_format(buf, size, "frozen %08X", prt_rng_seed());
    else
        pr_format(buf, size, "off");
}

/* The rule's actions (weemitt's g64practice.h): 1 hold the seed, 0 back to normal, 3 one call, 2 the seed of a
 * level's start for each level start. */
static void freeze_rng(int arg) {
    (void)arg;
    prt_rng(prt_rng_mode() == 1 ? 0 : 1);
}
static void rng_action(int arg) { prt_rng(arg); }

static const pr_item rngItems[] = {
    STATE("Freeze random numbers", freeze_rng, rng_text, 0),
    ACTION("Random numbers: one call", rng_action, 3),
    ACTION("Random numbers: level start", rng_action, 2),
};
static MENU(rngMenu, "Random numbers", rngItems);

static void switches(int arg) {
    (void)arg;
    prt_switches();
}

static void lives_changed(int arg) {
    (void)arg;
    prt_set_lives(pr_state.lives);
}
static void health_changed(int arg) {
    (void)arg;
    prt_set_health(pr_state.health);
}

static void ghost_text(char *buf, int size, int arg) {
    (void)arg;
    on_off(buf, size, prt_ghost_on());
}
static void ghost_toggle(int arg) {
    (void)arg;
    prt_ghost_toggle();
}

static void trainer_text(char *buf, int size, int arg) { on_off(buf, size, (pr_state.trainers >> arg) & 1); }
static void trainer_toggle(int arg) {
    pr_state.trainers ^= (uint8_t)(1u << arg);
    prt_trainers_changed();
}

static const char *const trainerLogNames[] = {"off", "5", "6", "8", "10"};
static const pr_item trainerItems[] = {
    STATE("L mash timing", trainer_toggle, trainer_text, 0),
    STATE("MBZ-L timing", trainer_toggle, trainer_text, 1),
    STATE("Line keeper", trainer_toggle, trainer_text, 2),
    STATE("Moon Pound aim", trainer_toggle, trainer_text, 3),
    STATE("Boss windows", trainer_toggle, trainer_text, 4),
    STATE("Wall clip", trainer_toggle, trainer_text, 5),
    CHOICE("Trainer log", &pr_state.trainerLog, trainerLogNames, 5),
};
static MENU(trainerMenu, "Trainers", trainerItems);

/* Set action (milestone 12): the practice ROM's list of the glove's actions and the ball's states. */
static const char *const setGloveNames[] = {
    "idle",       "walk",      "jump",      "joined",    "throw",      "prewhack",  "whack",    "skidding",
    "duck",       "release",   "getup",     "throwaim",  "throw2cup",  "falling",   "bounce",   "bounce2cup",
    "airwhack",   "throw2land", "slam",     "slam2st",   "ballwalk",   "crawl",     "cartwheel", "climbup",
    "climbdown",  "cling",     "clingup",   "dropdown",  "hurt",       "push",      "lob",      "catch",
    "rotor",      "snatch",    "sliding",   "frog idle", "frog jump",  "frog walk", "swish",    "locate",
    "spin",
};
static const char *const setBallNames[] = {"burst", "release", "normal"};
static void set_action(int arg) { prt_set_action(arg); }

static const pr_item setActionItems[] = {
    CHOICE("Glove action", &pr_state.setGlove, setGloveNames, COUNT(setGloveNames)),
    WARN_ACTION("Set glove action", set_action, 0, "Modified game! May crash"),
    CHOICE("Ball state", &pr_state.setBall, setBallNames, 3),
    WARN_ACTION("Set ball state", set_action, 1, "Modified game! May crash"),
};
static MENU(setActionMenu, "Set action", setActionItems);

/* Movement and camera (milestone 12). The game gets them once a frame (netplay.c, pr_tools_frame). */
static const char *const chaosNames[] = {"off", "rare", "sometimes", "often"};
static const char *const noclipSpeedNames[] = {"2", "4", "8", "16", "32", "64"};
static const char *const freeCamNames[] = {"off", "2", "4", "8", "16", "32"};
static const char *const cameraSpeedNames[] = {"normal", "fast", "faster"};
static void free_cam(int arg) {
    (void)arg;
    prt_free_cam();
}

#define WARN(label, ptr, h) ITEM(label, PR_ITEM_TOGGLE, 0, 1, 0, NULL, .value = ptr, .hint = h)
static const pr_item moveItems[] = {
    WARN("Moon jump", &pr_state.moonJump, "Modified game! Hold L (port 2, or stick up + L)"),
    WARN("Noclip", &pr_state.noclip, "Modified game! Stick, D-pad up/down, R fast"),
    CHOICE("Noclip speed", &pr_state.noclipSpeed, noclipSpeedNames, 6),
    CHOICE_FN("Free camera", &pr_state.freeCam, 0, 5, freeCamNames, free_cam),
    ITEM("Camera speed", PR_ITEM_CHOICE, 0, 2, 0, NULL, .value = &pr_state.cameraSpeed, .names = cameraSpeedNames,
         .hint = "Modified game! The camera turns the stick"),
};
static MENU(moveMenu, "Movement and camera", moveItems);

/* Fog and Hide objects change only this machine's picture (milestone 13). */
static const char *const fogNames[] = {"as the level", "off"};

static void hide_toggle(int kind) { pr_state.hide ^= (uint16_t)(1u << kind); }
static void hide_text(char *buf, int size, int kind) {
    pr_format(buf, size, "%s", pr_state.hide & (1u << kind) ? "hidden" : "shown");
}
static void hide_show_all(int arg) {
    (void)arg;
    pr_state.hide = 0;
}
#define HIDE(label, kind) STATE(label, hide_toggle, hide_text, kind)
static const pr_item hideItems[] = {
    HIDE("Landscape", 0),  HIDE("Scenery", 1),  HIDE("Water", 2),       HIDE("Platforms", 3),
    HIDE("Glove", 4),      HIDE("Ball", 5),     HIDE("Enemies and shots", 6), HIDE("Pick-ups and garibs", 7),
    HIDE("Debris", 8),     HIDE("Sky", 9),      HIDE("HUD", 10),        HIDE("Shadows", 11),
    HIDE("Footprints", 12), HIDE("Trails", 13), HIDE("Lightning", 14),  ACTION("Show everything", hide_show_all, 0),
};
static MENU(hideMenu, "Hide objects", hideItems);

static const pr_item gameItems[] = {
    SUBMENU("Cheats", cheatMenu),
    SUBMENU("Power-ups", pickupMenu),
    NUMBER_FN("Lives", &pr_state.lives, 0, 9, lives_changed),
    NUMBER_FN("Health", &pr_state.health, 1, 3, health_changed),
    SUBMENU("Random numbers", rngMenu),
    STATE("Mute music", mute, mute_text, 0),
    STATE("Mute sound effects", mute, mute_text, 1),
    CHOICE("Fog", &pr_state.fogOff, fogNames, 2),
    SUBMENU("Movement and camera", moveMenu),
    SUBMENU("Set action", setActionMenu),
    ITEM("Chaos inputs", PR_ITEM_CHOICE, 0, 3, 0, NULL, .value = &pr_state.chaos, .names = chaosNames,
         .hint = "Modified game! Off while recording"),
    STATE("Ghost", ghost_toggle, ghost_text, 0),
    SUBMENU("Trainers", trainerMenu),
};
static MENU(gameMenu, "Game", gameItems);

/* Inspect's pages: lines from the game, in the menu's panel. B or A goes back; up and down scroll. */
#define VIEW_ROWS 16
static int viewPage, viewScroll;

static int view_input(uint16_t pressed, uint16_t held) {
    (void)held;
    if (pressed & (PR_A | PR_B))
        return 0;
    if ((pressed & PR_UP) && viewScroll > 0)
        viewScroll--;
    if (pressed & PR_DOWN) {
        char line[4];
        if (prt_inspect_line(viewPage, viewScroll + VIEW_ROWS, line, sizeof line))
            viewScroll++;
    }
    return 1;
}

static void view_draw(pr_draw *d) {
    static const char *const titles[] = {"Glove and ball", "Actors"};
    pr_look look = {pr_set.menuOpacity, pr_set.menuAcross, pr_set.menuDown};
    int x = 32, y = 12, w = 256, h = (VIEW_ROWS + 3) * 11 + 2, i;
    char line[PR_DRAW_TEXT];
    pr_draw_rect(d, x, y, x + w, y + h, pr_menu_panel_color(&look, 0));
    pr_draw_rect(d, x, y, x + w, y + 15, pr_menu_panel_color(&look, 1));
    pr_draw_text(d, x + 6, y + 3, 0xFFE070FFu, titles[viewPage]);
    for (i = 0; i < VIEW_ROWS; i++) {
        if (!prt_inspect_line(viewPage, viewScroll + i, line, sizeof line))
            break;
        pr_draw_text(d, x + 8, y + 19 + i * 11, 0xFFFFFFFFu, line);
    }
    pr_format(line, sizeof line, "%s back", prt_button(PR_B));
    pr_draw_text(d, x + 8, y + h - 11, 0x8090A8FFu, line);
}

static void glove_open(void) {
    viewPage = 0;
    viewScroll = 0;
}
static void actors_open(void) {
    viewPage = 1;
    viewScroll = 0;
}
static const pr_view gloveView = {glove_open, view_input, view_draw};
static const pr_view actorView = {actors_open, view_input, view_draw};

/* The frame log (milestone 13): the last game frames of the glove, newest at the bottom. Up and down scroll by one
   entry, left and right by a page. L turns the log on or off, Z clears it, B goes back. */
#define LOG_ROWS 16
static int logBack;
static void log_open(void) { logBack = 0; }
static int log_input(uint16_t pressed, uint16_t held) {
    int kept = prt_frame_log_count(), most = kept > LOG_ROWS ? kept - LOG_ROWS : 0, back = logBack;
    (void)held;
    if (pressed & PR_B)
        return 0;
    if (pressed & PR_Z) {
        prt_frame_log_clear();
        logBack = 0;
        return 1;
    }
    if (pressed & PR_UP)
        back++;
    if (pressed & PR_LEFT)
        back += LOG_ROWS;
    if (pressed & PR_DOWN)
        back = back > 0 ? back - 1 : 0;
    if (pressed & PR_RIGHT)
        back = back > LOG_ROWS ? back - LOG_ROWS : 0;
    logBack = back < most ? back : most;
    if (pressed & PR_L)
        pr_state.frameLog ^= 1;
    return 1;
}

static void log_buttons(char *buf, uint16_t bits) {
    static const struct {
        uint16_t bit;
        char c;
    } columns[] = {
        {PR_A, 'A'},    {PR_B, 'B'},       {PR_Z, 'Z'},       {PR_START, 'S'}, {PR_L, 'L'},
        {PR_R, 'R'},    {PR_UP, '^'},      {PR_DOWN, 'v'},    {PR_LEFT, '<'},  {PR_RIGHT, '>'},
        {PR_CUP, '^'},  {PR_CDOWN, 'v'},   {PR_CLEFT, '<'},   {PR_CRIGHT, '>'},
    };
    int i;
    for (i = 0; i < 14; i++)
        buf[i] = (bits & columns[i].bit) ? columns[i].c : ' ';
    buf[14] = '\0';
}

static void log_draw(pr_draw *d) {
    pr_look look = {pr_set.menuOpacity, pr_set.menuAcross, pr_set.menuDown};
    int x0 = 10, y0 = 24, w = 300, row = 10, kept = prt_frame_log_count(), r;
    int bx = x0 + 6 + 6 * PR_TEXT_ADVANCE, shown = kept < LOG_ROWS ? kept : LOG_ROWS;
    char buf[PR_DRAW_TEXT], number[8];
    pr_draw_rect(d, x0, y0, x0 + w, y0 + 16 + (LOG_ROWS + 3) * row, pr_menu_panel_color(&look, 0));
    pr_draw_rect(d, x0, y0, x0 + w, y0 + 13, pr_menu_panel_color(&look, 1));
    pr_format(buf, sizeof buf, "Frame log  %s", pr_state.frameLog ? "recording" : "off");
    pr_draw_text(d, x0 + 6, y0 + 3, 0xFFE070FFu, buf);
    pr_draw_text(d, x0 + 6, y0 + 16, 0x8090A8FFu, "frame");
    pr_draw_text(d, bx, y0 + 16, 0x8090A8FFu, "ABZSLR^v<>^v<>");
    pr_draw_text(d, bx + 15 * PR_TEXT_ADVANCE, y0 + 16, 0x8090A8FFu, "action      time");
    for (r = 0; r < shown; r++) {
        pr_frame_entry e;
        int y = y0 + 16 + (r + 1) * row, n;
        uint32_t dim;
        if (!prt_frame_log(shown - 1 - r + logBack, &e))
            continue;
        dim = e.noControl ? 0x707888FFu : 0xFFFFFFFFu;
        pr_format(buf, sizeof buf, "%5u", (unsigned)e.frame);
        pr_draw_text(d, x0 + 6, y, 0xB0B8C8FFu, buf);
        /* Held buttons, then the presses in yellow and the latched ones in gray over them. */
        log_buttons(buf, (uint16_t)(e.held & ~e.latched));
        pr_draw_text(d, bx, y, dim, buf);
        log_buttons(buf, e.pressed);
        pr_draw_text(d, bx, y, 0xFFE070FFu, buf);
        log_buttons(buf, e.latched);
        pr_draw_text(d, bx, y, 0x707888FFu, buf);
        n = pr_format(buf, sizeof buf, "%-11s%3d", prt_action_name(e.mode, number, sizeof number), e.actionTime);
        if (e.actionLock && n < (int)sizeof buf)
            n += pr_format(buf + n, (int)sizeof buf - n, " lock%d", e.actionLock);
        if (e.noControl && n < (int)sizeof buf)
            n += pr_format(buf + n, (int)sizeof buf - n, " nc%d", e.noControl);
        if (e.reads != 1 && n < (int)sizeof buf)
            pr_format(buf + n, (int)sizeof buf - n, " r%d", e.reads);
        pr_draw_text(d, bx + 15 * PR_TEXT_ADVANCE, y, dim, buf);
    }
    pr_format(buf, sizeof buf, "^v scroll  %s on/off  %s clear  %s back", prt_button(PR_L), prt_button(PR_Z),
              prt_button(PR_B));
    pr_draw_text(d, x0 + 6, y0 + 16 + (LOG_ROWS + 2) * row - 4, 0x8090A8FFu, buf);
}
static const pr_view frameLogView = {log_open, log_input, log_draw};

/* Spawn actor (milestone 13): up and down choose a kind, A makes it in front of the glove. The list is the game's:
   the garibs, the pick-ups and the enemies that the level's banks hold and the heap has room for. */
#define SPAWN_ROWS 13
static int spawnSelected, spawnTop;
static void spawn_open(void) {
    spawnSelected = spawnTop = 0;
    prt_spawn_watch(1);
}
static int spawn_input(uint16_t pressed, uint16_t held) {
    uint8_t kinds[PR_SPAWN_KINDS];
    int n = prt_spawn_list(kinds, PR_SPAWN_KINDS);
    (void)held;
    if (pressed & PR_B) {
        prt_spawn_watch(0);
        return 0;
    }
    if ((pressed & PR_A) && n > 0 && spawnSelected < n) {
        prt_spawn(kinds[spawnSelected]);
        prt_spawn_watch(0);
        pr_menu_close();
        return 0;
    }
    if (pressed & PR_UP)
        spawnSelected--;
    if (pressed & PR_DOWN)
        spawnSelected++;
    spawnSelected = n > 0 ? (spawnSelected + n) % n : 0;
    if (spawnSelected < spawnTop)
        spawnTop = spawnSelected;
    if (spawnSelected >= spawnTop + SPAWN_ROWS)
        spawnTop = spawnSelected - SPAWN_ROWS + 1;
    return 1;
}
static void spawn_draw(pr_draw *d) {
    pr_look look = {pr_set.menuOpacity, pr_set.menuAcross, pr_set.menuDown};
    uint8_t kinds[PR_SPAWN_KINDS];
    int x0 = 16, y0 = 28, w = 288, row = 10, n = prt_spawn_list(kinds, PR_SPAWN_KINDS), r;
    char buf[PR_DRAW_TEXT];
    pr_draw_rect(d, x0, y0, x0 + w, y0 + 20 + (SPAWN_ROWS + 2) * row + 14, pr_menu_panel_color(&look, 0));
    pr_draw_rect(d, x0, y0, x0 + w, y0 + 13, pr_menu_panel_color(&look, 1));
    pr_format(buf, sizeof buf, "Spawn actor  %d/%d", n > 0 ? spawnSelected + 1 : 0, n > 0 ? n : 0);
    pr_draw_text(d, x0 + 6, y0 + 3, 0xFFE070FFu, buf);
    if (n < 0)
        pr_draw_text(d, x0 + 6, y0 + 16, 0xFF9060FFu, "Only while a level runs");
    for (r = 0; r < SPAWN_ROWS && spawnTop + r < n; r++) {
        int k = kinds[spawnTop + r];
        pr_format(buf, sizeof buf, "%-18s %s", prt_spawn_name(k),
                  k >= 19 ? "enemy" : k >= 4 ? "power-up" : "garib");
        pr_draw_text(d, x0 + 6, y0 + 16 + r * row, spawnTop + r == spawnSelected ? 0xFFE070FFu : 0xFFFFFFFFu, buf);
    }
    pr_draw_text(d, x0 + 6, y0 + 16 + SPAWN_ROWS * row, 0xFF9060FFu, "Modified game! May crash");
    pr_draw_text(d, x0 + 6, y0 + 16 + (SPAWN_ROWS + 1) * row, 0x8090A8FFu, "Enemies: the types this level has");
    pr_format(buf, sizeof buf, "%s make it at Glover  %s back", prt_button(PR_A), prt_button(PR_B));
    pr_draw_text(d, x0 + 6, y0 + 16 + (SPAWN_ROWS + 2) * row, 0x8090A8FFu, buf);
}
static const pr_view spawnView = {spawn_open, spawn_input, spawn_draw};

/* Memory corruption (milestone 12): the pokes and the flips, as requests to the session. */
static const char *const regionNames[] = {"Glove actor", "Ball actor", "Level's actors", "Memory view range"};
static const char *const rangeNames[] = {"16 bytes", "256 bytes", "4096 bytes", "65536 bytes"};
static void pokes_text(char *buf, int size, int arg) {
    (void)arg;
    prt_pokes_text(buf, size);
}
static void flip_text(char *buf, int size, int arg) {
    (void)arg;
    prt_flip_text(buf, size);
}
static void corrupt_action(int arg) {
    if (arg == 0)
        prt_pokes_apply();
    else
        prt_flip();
    pr_menu_close();
}
static void pokes_clear(int arg) {
    (void)arg;
    prt_poke_clear(-1);
}

static const pr_item corruptItems[] = {
    ITEM("Pokes", PR_ITEM_VIEW, 0, 0, 0, NULL, .view = &pr_poke_view, .info = pokes_text,
         .hint = "Modified game! May crash. Memory view: Z marks"),
    WARN_ACTION("Apply once pokes", corrupt_action, 0, "Modified game! May crash"),
    CHOICE("Flip region", &pr_state.flipRegion, regionNames, 4),
    CHOICE("Range size", &pr_state.flipRange, rangeNames, 4),
    WARN_ACTION("Flip one random bit", corrupt_action, 1, "Modified game! May crash"),
    INFO("Last flip", flip_text),
    ACTION("Clear all pokes", pokes_clear, 0),
};
static MENU(corruptMenu, "Memory corruption", corruptItems);

/* The collision view: this machine's picture only (weemitt's g64prcoll.c). */
static const char *const collViewNames[] = {"off", "see-through", "on surfaces"};
static const char *const collRadiusNames[] = {"whole level", "1000", "500", "250"};
static const char *const collColorNames[] = {"by terrain", "by kind", "by object"};
static const char *const collBackNames[] = {"faint", "hide", "same"};
static const char *const collWireNames[] = {"off", "over faces", "alone"};
static void coll_face_toggle(int bit) { pr_state.collHidden ^= (uint8_t)(1u << bit); }
static void coll_face_text(char *buf, int size, int bit) {
    pr_format(buf, size, "%s", pr_state.collHidden & (1u << bit) ? "hidden" : "shown");
}
static void coll_faces_text(char *buf, int size, int arg) {
    int n = prt_collision_faces();
    (void)arg;
    if (n < 0)
        buf[0] = '\0';
    else
        pr_format(buf, size, "%d", n);
}
#define COLL_FACE(label, bit) STATE(label, coll_face_toggle, coll_face_text, bit)
static const pr_item collFaceItems[] = {
    COLL_FACE("Floors", 0),   COLL_FACE("Walls", 1),       COLL_FACE("Ceilings", 2),  COLL_FACE("Water", 3),
    COLL_FACE("Slippery", 4), COLL_FACE("Low gravity", 5), COLL_FACE("Landscape", 6), COLL_FACE("Platforms", 7),
};
static MENU(collFaceMenu, "Faces shown", collFaceItems);

static const pr_item collItems[] = {
    CHOICE("Collision view", &pr_state.collMode, collViewNames, 3),
    CHOICE("Radius", &pr_state.collRadius, collRadiusNames, 4),
    CHOICE("Colors", &pr_state.collColors, collColorNames, 3),
    CHOICE("Back faces", &pr_state.collBack, collBackNames, 3),
    SUBMENU("Faces shown", collFaceMenu),
    CHOICE("Wireframe", &pr_state.collWire, collWireNames, 3),
    TOGGLE("Face info", &pr_state.collInfo),
    INFO("Faces drawn", coll_faces_text),
    TOGGLE("Collision spheres", &pr_state.collSpheres),
    TOGGLE("Enemy collision spheres", &pr_state.collEnemies),
    TOGGLE("Open collision edges", &pr_state.collEdges),
    TOGGLE("Moon Pound holes", &pr_state.collHoles),
};
static MENU(collMenu, "Collision view", collItems);

static const pr_item inspectItems[] = {
    VIEW("Actors", actorView),
    VIEW("Memory", pr_memory_view),
    VIEW("Glove and ball", gloveView),
    VIEW("Frame log", frameLogView),
    TOGGLE("Frame log records", &pr_state.frameLog),
    TOGGLE("Show the watch list", &pr_set.hud[PR_HUD_WATCH].on),
    SUBMENU("Collision view", collMenu),
    SUBMENU("Hide objects", hideMenu),
    ITEM("Spawn actor", PR_ITEM_VIEW, 0, 0, 0, NULL, .view = &spawnView, .hint = "Modified game! May crash"),
    ITEM("Show missed taps", PR_ITEM_TOGGLE, 0, 1, 0, NULL, .value = &pr_state.missedTaps,
         .hint = "Needs the input display"),
    ITEM("Timing strip", PR_ITEM_TOGGLE, 0, 1, 0, NULL, .value = &pr_set.timingStrip,
         .hint = "For video captures. Save settings keeps it"),
    SUBMENU("Memory corruption", corruptMenu),
};
static MENU(inspectMenu, "Inspect", inspectItems);

/* Settings. */
static void settings_status(char *buf, int size, int arg) {
    (void)arg;
    prt_settings_status(buf, size);
}
static void settings_action(int arg) { prt_settings_action(arg); }
static void bests_action(int arg) {
    (void)arg;
    prt_clear_bests();
}
static void save_file(int arg) {
    (void)arg;
    prt_save_file();
}

static const char *const opacityNames[] = {"", "clear", "25%", "50%", "75%", "85%", "solid"};
static const char *const acrossNames[] = {"", "left", "center", "right"};
static const char *const downNames[] = {"", "top", "middle", "low"};

static const char *const trainerHoldNames[] = {"", "off", "1 s", "2 s", "3 s"};

static const pr_item settingsItems[] = {
    ACTION("Save settings", settings_action, 0),
    ACTION("Load settings", settings_action, 1),
    ITEM("Default settings", PR_ITEM_ACTION, PR_HOLD, 0, 2, settings_action),
    INFO("Status", settings_status),
    TOGGLE("Pause game in this menu", &pr_set.menuPauses),
    CHOICE_FN("Menu opacity", &pr_set.menuOpacity, 1, PR_OPACITY_STEPS, opacityNames, NULL),
    CHOICE_FN("Menu position across", &pr_set.menuAcross, 1, 3, acrossNames, NULL),
    CHOICE_FN("Menu position down", &pr_set.menuDown, 1, 3, downNames, NULL),
    CHOICE_FN("Trainer result hold", &pr_set.trainerHold, 1, PR_HOLD_STEPS, trainerHoldNames, NULL),
    HOLD_ACTION("Clear practice best times", bests_action, 0, "Forgets every practice best time"),
    WARN_ACTION("Save file", save_file, 0, "Edits your real save!"),
};
static MENU(settingsMenu, "Settings", settingsItems);

static const char *const ballNames[] = {"Easy", "Normal"};

static void version_text(char *buf, int size, int arg) {
    (void)arg;
    prt_version(buf, size);
}

static const pr_item rootItems[] = {
    SUBMENU("Warp", warpMenu),
    SUBMENU("Savestate", stateMenu),
    SUBMENU("HUD", hudMenu),
    SUBMENU("Frame advance", timeMenu),
    SUBMENU("Game", gameMenu),
    SUBMENU("Inspect", inspectMenu),
    CHOICE_FN("Ball controls", &pr_set.ballNormal, 0, 1, ballNames, switches),
    SUBMENU("Bindings", bindMenu),
    SUBMENU("Settings", settingsMenu),
    INFO("Version", version_text),
};
MENU(pr_root_menu, "Glover Practice", rootItems);

static void bind_text(int action, char *buf, int size) { pr_bind_text(&pr_set, &pr_in, action, buf, size); }
static void bind_capture(int action) { pr_bind_capture(&pr_in, action); }
static void bind_clear(int action) { pr_bind_clear(&pr_set, action); }

void pr_menus_init(void) {
    static const pr_menu_hooks hooks = {bind_text, bind_capture, bind_clear, pr_message, prt_button};
    int i;
    for (i = 0; i < PR_WARP_LEVELS; i++)
        levelNames[i] = g64_level_name(i);
    memset(&pr_state, 0, sizeof pr_state);
    pr_state.warpLevel = 10; /* Atlantis 1 */
    pr_state.health = 3;
    pr_state.padSize = 2; /* 100% */
    pr_state.noclipSpeed = 2; /* 8 units a frame */
    pr_input_init(&pr_in);
    pr_message("");
    pr_menu_init(&pr_root_menu, &hooks);
}
