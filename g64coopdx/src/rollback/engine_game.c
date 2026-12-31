/* Glover behind rb_game_ops (engine_game.h). */
#include "engine_game.h"
#include "push.h"

#include <stdlib.h>
#include <string.h>

/* weemitt's memory hash (weemitt/src/port/statehash.c): it counts pointers into the game's memory as offsets and
 * pointers to the program as one value. The Linux and Windows programs then give the same hash for the same state.
 * The engine's own hash also covers variables that hold program addresses, which differ between the two. */
unsigned int port_hash_ram(void);
int G64LuaActive(void);
unsigned int G64LuaHash(void);
unsigned int G64ForgeHash(void);
unsigned int G64CheatHash(void);
unsigned int G64ModsHash(void);
unsigned int G64ScaleHash(void);
unsigned int G64RulesHash(void);
unsigned int G64HideHash(void);
unsigned int G64BotsHash(void);
int G64IsBot(int player);
void G64BotsInput(unsigned short *buttons, signed char *x, signed char *y, unsigned short *yaw,
                  unsigned short *pitch, int players);
void G64SetLooks(const unsigned short *yaw, const unsigned short *pitch, int players);
unsigned int G64HideInput(const unsigned short *buttons, const signed char *stickX, const signed char *stickY,
                          int players);
unsigned short G64HideGameButtons(int player, unsigned short buttons);
unsigned int G64HideStickTaken(void);
unsigned int G64ChaosHash(void);
unsigned int G64NonStopHash(void);
unsigned G64PracticeHash(void);
unsigned int G64CustomHash(void);
unsigned int G64HunterOutBits(void);
unsigned int G64HoopsInput(const unsigned short *buttons, const signed char *stickX, const signed char *stickY,
                           int players);
void G64HoopsGameInput(int player, unsigned short *buttons, signed char *stickX, signed char *stickY);
unsigned int G64PodInput(const unsigned short *buttons, const signed char *stickX, const signed char *stickY,
                         int players);
void G64PodGameInput(int player, unsigned short *buttons, signed char *stickX, signed char *stickY);
int G64ChaosInputBegin(void);
void G64PracticeGameInput(unsigned short *buttons, signed char *stickX, signed char *stickY);
void G64ChaosGameInput(int player, unsigned short *buttons, signed char *stickX, signed char *stickY);

/* The hash that machines compare: the game's memory in the low half. With a script, the high half is the script's
   own number (weemitt's g64lua.c, G64LuaHash): its memory counts, its random numbers' state and the players it has
   seen. The scripts' block itself holds addresses and can't be compared, but two machines whose scripts ran
   differently soon differ in that number. The top bit is set: a machine whose script was stopped differs from one
   whose script runs. Without a script the hash is the game's memory alone. */
static uint64_t game_hash(void) {
    uint64_t h = port_hash_ram();
    if (G64LuaActive()) {
        h |= (uint64_t)(G64LuaHash() | 0x80000000u) << 32;
    }
    /* The Forge's own state, which lies outside the game's memory: who is parked, and each object's state. It is 0
       while no edit has been made, and the hash is then as it was without the Forge. */
    h ^= (uint64_t)(G64ForgeHash() & 0x7FFFFFFFu) << 32;
    /* The session's cheat state, which lies outside the game's memory too: the held cheats and who may use them.
       It is 0 in a session without cheats. */
    h ^= (uint64_t)G64CheatHash() * 0x9E3779B1u << 32;
    /* What a game mode's script set in the game (weemitt's g64mods.c): its surface, the exits' lock and the clones.
       It is 0 while no script has used them. */
    h ^= (uint64_t)G64ModsHash() * 0x85EBCA77u << 32;
    /* The map scaler's scale (weemitt's g64scale.c). It is 0 at the normal scale. */
    h ^= (uint64_t)G64ScaleHash() * 0xC2B2AE3Du << 32;
    /* What an extra game mode's script set in the game (weemitt's g64rules.c): lines, balls' colors and its two rules.
       It is 0 while no script has used them. */
    h ^= (uint64_t)G64RulesHash() * 0x27D4EB2Fu << 32;
    /* What a hide-and-seek script set (weemitt's g64hide.c). It is 0 while no script has used it. */
    h ^= (uint64_t)G64HideHash() * 0x27D4EB2Fu << 32;
    /* What an extra game mode's script set (weemitt's g64chaos.c). It is 0 while no script has used it. */
    h ^= (uint64_t)G64ChaosHash() * 0x27D4EB2Fu << 32;
    /* The Non-stop mode's state (weemitt's g64nonstop.c). It is 0 with the mode off. */
    h ^= (uint64_t)G64NonStopHash() * 0x165667B1u << 32;
    /* Practice's random number rule (weemitt's g64practice.c). It is 0 while the rule is the game's own. */
    h ^= (uint64_t)G64PracticeHash() * 0x2545F491u << 32;
    /* The host's custom options and the rules they run (weemitt's g64custom.c). It is 0 with every option at its
       default. */
    h ^= (uint64_t)G64CustomHash() * 0x9FB21C65u << 32;
    /* The players that the computer plays (weemitt's g64bots.c). It is 0 in a session without them. */
    h ^= (uint64_t)G64BotsHash() * 0x7FEB352Du << 32;
    return h;
}

/* The game's side (weemitt's src/port/frame.h and src/game/g64players.h, which use the game's types). */
typedef struct {
    unsigned int addr;
    unsigned int size;
    int sprite2d;
} PortFrameTask;
extern unsigned short port_buttons;
extern signed char port_stick_x, port_stick_y;
extern unsigned short g64Buttons[16];
extern int g64Member[16];
void G64SetPresent(unsigned present);
void G64PlayerActionAt(int player, int action, int arg);
/* weemitt's G64_ACTION_BUTTON (g64players.h): a choice from a player's pause menu, the action in the stick's x and
   its argument (the pause menu's Checkpoint's gate) in the stick's y. */
#define ACTION_BUTTON 0x0080
extern signed char g64StickX[16], g64StickY[16];
extern unsigned char g64Push[16];
extern int g64PushNow;
int port_game_frame(PortFrameTask *tasks, int max);
unsigned int port_fpu_enter(void);
void port_fpu_leave(unsigned int saved);

/* The display lists of the latest frame that a step ran. */
static PortFrameTask lastTasks[RB_ENGINE_MAX_TASKS];
static int lastCount;

struct rb_engine_game {
    uint8_t *state; /* the game's state, unless the engine holds a newer one (live) */
    int live;
    int side; /* the slots' side (rb_engine_game_set_side) */
};

static Engine *engine;
static rb_engine_game *owner; /* the game whose state the engine holds, or NULL */
static rb_game_ops ops;
static rb_engine_event_fn event_fn;

/* Puts game g in the engine: saves the game the engine held, if it changed, and loads g. */
static void enter(rb_engine_game *g) {
    if (owner == g)
        return;
    if (owner && owner->live) {
        engine_save(engine, owner->state);
        owner->live = 0;
    }
    engine_load(engine, g->state);
    owner = g;
}

/* The engine holds a state that belongs to no game. */
static void leave(void) {
    if (owner && owner->live) {
        engine_save(engine, owner->state);
        owner->live = 0;
    }
    owner = NULL;
}

static void step_game(void *game, const rb_input *given, int players) {
    rb_engine_game *g = game;
    int p, q;
    unsigned present = 0, acted = 0, noStick;
    unsigned short raw[16];
    signed char sx[16], sy[16];
    signed char pushX[16], pushY[16];
    rb_input in[16];
    enter(g);
    memset(pushX, 0, sizeof pushX);
    memset(pushY, 0, sizeof pushY);
    /* A player that the computer plays gets its controller from the game (weemitt's g64bots.c), whatever its machine
       sent. */
    memset(in, 0, sizeof in);
    {
        unsigned short yaw[16], pitch[16];
        for (p = 0; p < players && p < 16; p++) {
            in[p] = given[p];
            /* The modes and scripts below see a push (push.h) as a stick. */
            if (in[p].present && !(in[p].buttons & ACTION_BUTTON) && rb_push_is(in[p].buttons, in[p].x, in[p].y)) {
                pushX[p] = in[p].x, pushY[p] = in[p].y;
                in[p].buttons &= (uint16_t)~RB_PUSH_BUTTONS;
                in[p].x = rb_push_stick(pushX[p]), in[p].y = rb_push_stick(pushY[p]);
            }
            raw[p] = in[p].buttons, sx[p] = in[p].x, sy[p] = in[p].y;
            yaw[p] = in[p].look_yaw, pitch[p] = in[p].look_pitch;
        }
        G64BotsInput(raw, sx, sy, yaw, pitch, players < 16 ? players : 16);
        for (p = 0; p < players && p < 16; p++)
            if (in[p].present && G64IsBot(p) && !(in[p].buttons & ACTION_BUTTON)) {
                in[p].buttons = raw[p], in[p].x = sx[p], in[p].y = sy[p];
                in[p].look_yaw = yaw[p], in[p].look_pitch = pitch[p];
            }
    }
    /* Who is in the game: a player arrives or leaves when their bit changes (g64players.c). */
    for (p = 0; p < players && p < 16; p++)
        present |= (unsigned)(in[p].present & 1) << p;
    G64SetPresent(present);
    /* A choice from a player's own pause menu, carried in their input: it acts for them, with no controller input. */
    for (p = 0; p < players && p < 16; p++)
        if (in[p].present && (in[p].buttons & ACTION_BUTTON)) {
            G64PlayerActionAt(p, in[p].x, in[p].y);
            acted |= 1u << p;
        }
    /* A hide-and-seek script may hold players still (weemitt's g64hide.c): their stick and buttons do nothing in the
       game. It gets the buttons and sticks first, as the controllers gave them, and moves the props with them. */
    {
        unsigned held;
        memset(raw, 0, sizeof raw);
        memset(sx, 0, sizeof sx);
        memset(sy, 0, sizeof sy);
        for (p = 0; p < players && p < 16; p++)
            if (in[p].present && !((acted >> p) & 1)) {
                raw[p] = in[p].buttons;
                sx[p] = in[p].x;
                sy[p] = in[p].y;
            }
        held = G64HideInput(raw, sx, sy, players < 16 ? players : 16);
        acted |= held;
    }
    /* The direction of each player's view, for a script's game.look (weemitt's g64mods.c). A player whose pause
       menu's choice fills this input has none. */
    {
        unsigned short yaw[16], pitch[16];
        memset(yaw, 0, sizeof yaw);
        memset(pitch, 0, sizeof pitch);
        for (p = 0; p < players && p < 16; p++)
            if (in[p].present && !(in[p].buttons & ACTION_BUTTON)) {
                yaw[p] = in[p].look_yaw;
                pitch[p] = in[p].look_pitch;
            }
        G64SetLooks(yaw, pitch, players < 16 ? players : 16);
    }
    /* A player who looks like a prop walks with the stick and the D-pad. The game gets few of their buttons, and no
       stick while they turn the prop with Z. */
    noStick = G64HideStickTaken() & 0xFFFFu;
    /* A player whom a game mode's hunter caught is out (weemitt's g64hunter.c): the game takes no input from them. */
    acted |= G64HunterOutBits() & 0xFFFFu;
    /* Inputs come by player number. The player in the globals (g64Member[0]) reads the game's own controller; the
       others read g64players.c's, by number. */
    q = g64Member[0] >= 0 && g64Member[0] < players ? g64Member[0] : 0;
    port_buttons = (acted >> q) & 1 ? 0 : G64HideGameButtons(q, in[q].buttons);
    port_stick_x = ((acted | noStick) >> q) & 1 ? 0 : in[q].x;
    port_stick_y = ((acted | noStick) >> q) & 1 ? 0 : in[q].y;
    for (p = 0; p < players && p < 16; p++) {
        int quiet = (acted >> p) & 1;
        int still = ((acted | noStick) >> p) & 1;
        g64Buttons[p] = quiet ? 0 : G64HideGameButtons(p, in[p].buttons);
        g64StickX[p] = still ? 0 : in[p].x;
        g64StickY[p] = still ? 0 : in[p].y;
    }
    /* The basketball mode (weemitt's g64hoops.c) runs its match's frame with the controllers' buttons and sticks.
       The game then gets only the stick (or the D-pad as a stick) and A of each player, as the mode gives them. A
       player the game holds still this frame (a pause menu's choice, a hide-and-seek or hunter mode) stays still. */
    if (G64HoopsInput(raw, sx, sy, players < 16 ? players : 16)) {
        for (p = 0; p < players && p < 16; p++) {
            unsigned short b = g64Buttons[p];
            signed char x = g64StickX[p], y = g64StickY[p];
            if ((acted >> p) & 1)
                continue;
            G64HoopsGameInput(p, &b, &x, &y);
            g64Buttons[p] = b;
            g64StickX[p] = x;
            g64StickY[p] = y;
        }
        port_buttons = g64Buttons[q];
        port_stick_x = g64StickX[q];
        port_stick_y = g64StickY[q];
    }
    /* Glod (weemitt's g64pod.c) runs its race's frame with the controllers' buttons and sticks. The game gets none of
       a racer's input: the gloves are parked. */
    if (G64PodInput(raw, sx, sy, players < 16 ? players : 16)) {
        for (p = 0; p < players && p < 16; p++) {
            unsigned short b = g64Buttons[p];
            signed char x = g64StickX[p], y = g64StickY[p];
            if ((acted >> p) & 1)
                continue;
            G64PodGameInput(p, &b, &x, &y);
            g64Buttons[p] = b;
            g64StickX[p] = x;
            g64StickY[p] = y;
        }
        port_buttons = g64Buttons[q];
        port_stick_x = g64StickX[q];
        port_stick_y = g64StickY[q];
    }
    /* An extra game mode's input effect (weemitt's g64chaos.c) changes what the game gets of each player's buttons
       and stick: buttons swapped, a stick turned, input late, and the like. Start and a pause menu's choice stay as
       they are. A player the game holds still this frame stays still. */
    if (G64ChaosInputBegin()) {
        for (p = 0; p < players && p < 16; p++) {
            unsigned short b = g64Buttons[p];
            signed char x = g64StickX[p], y = g64StickY[p];
            if ((acted >> p) & 1)
                continue;
            G64ChaosGameInput(p, &b, &x, &y);
            g64Buttons[p] = b;
            g64StickX[p] = x;
            g64StickY[p] = y;
        }
        port_buttons = g64Buttons[q];
        port_stick_x = g64StickX[q];
        port_stick_y = g64StickY[q];
    }
    /* Practice's tools (weemitt's g64prtools.c) take their buttons from the player in the globals: moon jump's L,
       noclip's stick and buttons, chaos's added and dropped presses. With every tool off they only take out the
       controller 2 mark (0x0040), which no controller of the game's has. */
    {
        unsigned short b = port_buttons;
        signed char x = port_stick_x, y = port_stick_y;
        G64PracticeGameInput(&b, &x, &y);
        port_buttons = g64Buttons[q] = b;
        port_stick_x = g64StickX[q] = x;
        port_stick_y = g64StickY[q] = y;
        for (p = 0; p < players && p < 16; p++)
            g64Buttons[p] &= (unsigned short)~0x0040u;
    }
    /* A push reaches the game whole when no mode above changed its stick, or only turned an axis round. */
    for (p = 0; p < players && p < 16; p++) {
        int x = g64StickX[p], y = g64StickY[p];
        if ((!pushX[p] && !pushY[p]) || G64IsBot(p) || abs(x) != abs(rb_push_stick(pushX[p])) ||
            abs(y) != abs(rb_push_stick(pushY[p])))
            continue;
        g64StickX[p] = (signed char)(x < 0 ? -abs(pushX[p]) : abs(pushX[p]));
        g64StickY[p] = (signed char)(y < 0 ? -abs(pushY[p]) : abs(pushY[p]));
        g64Push[p] = 1;
    }
    g64PushNow = g64Push[q];
    if (g64PushNow) {
        port_stick_x = g64StickX[q];
        port_stick_y = g64StickY[q];
    }
    lastCount = port_game_frame(lastTasks, RB_ENGINE_MAX_TASKS);
    memset(g64Push, 0, sizeof g64Push);
    g64PushNow = 0;
    engine_count_logic(engine);
    g->live = 1;
}

/* The input's game-mode calls run the game's code too: they get the game's flush mode (weemitt's frame.c). */
static void step(void *game, const rb_input *in, int players) {
    unsigned int csr = port_fpu_enter();

    step_game(game, in, players);
    port_fpu_leave(csr);
}

int rb_engine_last_tasks(void *tasks, int max) {
    int n = lastCount < max ? lastCount : max;
    if (n > 0)
        memcpy(tasks, lastTasks, sizeof(PortFrameTask) * (size_t)n);
    return lastCount < 0 ? -1 : n;
}

static void event(void *game, const uint8_t *data, size_t len) {
    rb_engine_game *g = game;
    unsigned int csr;
    enter(g);
    csr = port_fpu_enter();
    if (event_fn)
        event_fn(data, len);
    port_fpu_leave(csr);
    g->live = 1;
}

void rb_engine_set_event_fn(rb_engine_event_fn fn) { event_fn = fn; }

static void save(void *game, void *state) {
    rb_engine_game *g = game;
    if (owner == g)
        engine_save(engine, state);
    else
        memcpy(state, g->state, engine_state_used(g->state));
}

static void load(void *game, const void *state) {
    rb_engine_game *g = game;
    leave();
    engine_load(engine, state);
    owner = g;
    g->live = 1;
}

static uint64_t hash_state(const void *state) {
    leave();
    engine_load(engine, state);
    return game_hash();
}

const rb_game_ops *rb_engine_ops(Engine *e) {
    engine = e;
    ops.state_size = engine_state_size(e);
    ops.step = step;
    ops.save = save;
    ops.load = load;
    ops.hash_state = hash_state;
    ops.event = event;
    return &ops;
}

rb_engine_game *rb_engine_game_new(void) {
    rb_engine_game *g = calloc(1, sizeof *g);
    if (!g)
        return NULL;
    /* A buffer for the largest state; only the bytes a save uses are touched. */
    g->state = malloc(ops.state_size);
    if (!g->state) {
        free(g);
        return NULL;
    }
    if (owner == NULL) {
        engine_save(engine, g->state);
    } else {
        /* The engine holds another game's state: copy that game's. */
        if (owner->live) {
            engine_save(engine, owner->state);
            owner->live = 0;
        }
        memcpy(g->state, owner->state, engine_state_used(owner->state));
    }
    return g;
}

rb_engine_game *rb_engine_game_build(const void *state, rb_engine_setup_fn setup, void *ctx) {
    rb_engine_game *g = calloc(1, sizeof *g);
    if (!g)
        return NULL;
    g->state = malloc(ops.state_size);
    if (!g->state) {
        free(g);
        return NULL;
    }
    leave();
    engine_load(engine, state);
    if (setup) {
        /* The setup starts the level and the pack's script: the game's code, with the game's flush mode. */
        unsigned int csr = port_fpu_enter();
        setup(ctx);
        port_fpu_leave(csr);
    }
    engine_save(engine, g->state);
    owner = g;
    return g;
}

void rb_engine_game_free(rb_engine_game *g) {
    if (!g)
        return;
    if (owner == g)
        owner = NULL;
    free(g->state);
    free(g);
}

void rb_engine_release(void) { leave(); }

void rb_engine_game_enter(rb_engine_game *g) {
    enter(g);
    /* The caller may draw, which writes the game's memory: the state is saved again when another game enters. */
    g->live = 1;
}

uint64_t rb_engine_game_hash(rb_engine_game *g) {
    enter(g);
    return game_hash();
}

/* Practice's slots: a state of engine_state_used bytes, and its level. */
static struct {
    uint8_t *state;
    int level;
} slots[2][RB_ENGINE_SLOTS];
static unsigned slotLoads, slotSaves;

void rb_engine_game_set_side(rb_engine_game *g, int side) {
    if (g)
        g->side = side != 0;
}

int rb_engine_slot_save(int slot, int level) {
    uint8_t *buf;
    size_t used;
    int side;
    if (!owner || slot < 0 || slot >= RB_ENGINE_SLOTS)
        return -1;
    side = owner->side;
    buf = malloc(ops.state_size);
    if (!buf)
        return -1;
    used = engine_save(engine, buf);
    /* The bytes the state uses: the heap's unused part isn't kept. */
    {
        uint8_t *small = realloc(buf, used);
        if (small)
            buf = small;
    }
    free(slots[side][slot].state);
    slots[side][slot].state = buf;
    slots[side][slot].level = level;
    if (side == 0)
        slotSaves++;
    return 0;
}

int rb_engine_slot_load(int slot, int level) {
    int side;
    if (!owner || slot < 0 || slot >= RB_ENGINE_SLOTS)
        return -1;
    side = owner->side;
    if (!slots[side][slot].state || slots[side][slot].level != level)
        return -1;
    if (engine_load(engine, slots[side][slot].state) != 0)
        return -1;
    owner->live = 1;
    if (side == 0)
        slotLoads++;
    return 0;
}

int rb_engine_slot_level(int slot) {
    if (slot < 0 || slot >= RB_ENGINE_SLOTS || !slots[0][slot].state)
        return -1;
    return slots[0][slot].level;
}

unsigned rb_engine_slot_loads(void) { return slotLoads; }
unsigned rb_engine_slot_saves(void) { return slotSaves; }

void rb_engine_slot_clear(int slot) {
    int side;
    if (slot < 0 || slot >= RB_ENGINE_SLOTS)
        return;
    for (side = 0; side < 2; side++) {
        free(slots[side][slot].state);
        slots[side][slot].state = NULL;
        slots[side][slot].level = -1;
    }
}

const uint8_t *rb_engine_slot_bytes(int slot, size_t *size) {
    if (slot < 0 || slot >= RB_ENGINE_SLOTS || !slots[0][slot].state)
        return NULL;
    *size = engine_state_used(slots[0][slot].state);
    return *size ? slots[0][slot].state : NULL;
}

int rb_engine_slot_put(int slot, int level, const uint8_t *state, size_t size) {
    static uint64_t puts;
    uint8_t *copy[2];
    size_t at, data;
    int side;
    if (slot < 0 || slot >= RB_ENGINE_SLOTS || size < ENGINE_STATE_HEADER || engine_state_used(state) != size ||
        size > ops.state_size)
        return -1;
    data = engine_state_data(state);
    if (data < ENGINE_STATE_HEADER || data > size)
        return -1;
    copy[0] = malloc(size);
    copy[1] = malloc(size);
    if (!copy[0] || !copy[1]) {
        free(copy[0]);
        free(copy[1]);
        return -1;
    }
    memcpy(copy[0], state, size);
    /* The versions of the pieces, 8 bytes each between the header and the data. A live version is a count that
       starts at 0 in each run; the top bit set never meets one. */
    puts++;
    for (at = ENGINE_STATE_HEADER; at + 8 <= data; at += 8) {
        uint64_t v = (1ull << 63) | puts;
        memcpy(copy[0] + at, &v, 8);
    }
    memcpy(copy[1], copy[0], size);
    for (side = 0; side < 2; side++) {
        free(slots[side][slot].state);
        slots[side][slot].state = copy[side];
        slots[side][slot].level = level;
    }
    return 0;
}

void rb_engine_slots_clear(void) {
    int side, slot;
    for (side = 0; side < 2; side++)
        for (slot = 0; slot < RB_ENGINE_SLOTS; slot++) {
            free(slots[side][slot].state);
            slots[side][slot].state = NULL;
            slots[side][slot].level = -1;
        }
}
