/* Instances (instances.h). */
#include "instances.h"
#include "forge.h"
#include "cheats.h"
#include "scale.h"
#include "podpick.h"

#include <stdlib.h>
#include <string.h>

/* weemitt's side: src/game/g64players.h and src/port/frame.h, which use the game's types. */
typedef struct {
    uint32_t levels;
    uint32_t allGaribs;
    uint8_t hubTarget;
    uint8_t hubLevel;
    uint8_t worldComplete;
    uint8_t raisedBit;
} G64Save;
typedef struct {
    int32_t player, type, complete, level, world;
    G64Save save;
} G64ExitRecord;
extern int g64Online;
extern G64ExitRecord g64Exits[16];
extern int g64ExitCount;
void G64StartPlayers(unsigned present);
void G64SetStartRecord(int world, const G64Save *save);
void G64ApplyProgress(const G64Save *save);
void port_game_start_level(int level);
#include "../../weemitt/src/game/g64practice.h"
#include "../../weemitt/src/game/g64customdef.h"

/* enum ExitType and enum Level (weemitt/include/enums.h): the exits that end a level or lead to the hub, and the
   hub's last level. */
enum {
    LEVEL_EXIT = 1, SUB_LEVEL_EXIT = 2, WORLD_EXIT = 3, BONUS_DONE_EXIT = 5, ATLANTIS_EXIT = 6, SPACE_EXIT = 11, HUB_EXIT = 13,
    HUB8 = 7, CAVE = 8
};
/* weemitt's G64_CHEAT_EXIT (g64cheats.h): the exit of a player whom a cheat sends to a level. */
#define CHEAT_EXIT 100
/* The game's cheat OPEN PORTALS: with it the hub is at its last stage. */
#define OPEN_PORTALS (1u << 24)
/* weemitt's G64_RAISED_CAVE (g64players.h). */
#define RAISED_CAVE 0xFF


static void put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}

static size_t log_frame_size(int players) { return 2 + RB_INPUT_SIZE * (size_t)players; }

static void to_save(const g64_progress *p, G64Save *s) {
    memset(s, 0, sizeof *s);
    s->levels = p->levels;
    s->allGaribs = p->all_garibs;
    s->hubTarget = p->hub_target;
    s->hubLevel = p->hub_level;
    s->worldComplete = p->worlds_done;
}

static int same_progress(const g64_progress *a, const g64_progress *b) {
    return a->levels == b->levels && a->all_garibs == b->all_garibs && a->hub_target == b->hub_target &&
           a->hub_level == b->hub_level && a->worlds_done == b->worlds_done;
}

/* A session event, in the game that's about to run the event's frame (rb_engine_set_event_fn). The bytes come from
   the network: a malformed event changes nothing. */
extern unsigned g64PlayerColor[16][2];
void G64SetSessionWorld(int world);
/* The session's values for scripts (weemitt's g64lua.c): one value into a running game, all of them for a game
   that starts, and what a game's script asked for in its last frame. */
void G64LuaSetSession(int key, unsigned value);
void G64SetPodNetPick(int player, int racer, const int *grade, const int *cond);
void G64SetScriptSession(const unsigned *values);
/* The host's change of one custom option during a game (weemitt's g64custom.h). */
void G64CustomChange(int i, int v);
int G64LuaRequests(int out[][2], int max);

/* The Forge's edits in the game (weemitt's g64forge.h). */
int G64ForgePark(int player);
int G64ForgeUnpark(int player, float x, float y, float z);
int G64ForgeMove(int player, uint16_t ref, float x, float y, float z);
int G64ForgeTurn(int player, uint16_t ref, float qy, float qw, float yaw);
int G64ForgeAdd(int player, uint16_t what, float x, float y, float z);
int G64ForgeDelete(int player, uint16_t ref);
int G64ForgeRestore(int player, uint16_t ref);
int G64ForgeLock(int player, uint16_t ref, int on);
/* What the game did with the last Forge event: 1 done, 0 nothing, -1 before any. The host reads it right after the
   frame of an edit it placed ran on the instance's reference game (host_on_final). forgeMade is the ref of the
   object that an add made. */
static int forgeDone = -1;
static uint16_t forgeMade;

static void apply_forge(const g64_forge_edit *e) {
    switch (e->op) {
    case G64_FORGE_ENTER:
        forgeDone = G64ForgePark(e->player) != 0;
        break;
    case G64_FORGE_LEAVE:
        forgeDone = G64ForgeUnpark(e->player, e->v[0], e->v[1], e->v[2]) != 0;
        break;
    case G64_FORGE_MOVE:
        forgeDone = G64ForgeMove(e->player, e->ref, e->v[0], e->v[1], e->v[2]) != 0;
        break;
    case G64_FORGE_TURN:
        forgeDone = G64ForgeTurn(e->player, e->ref, e->v[0], e->v[1], e->v[2]) != 0;
        break;
    case G64_FORGE_ADD: {
        int made = G64ForgeAdd(e->player, e->ref, e->v[0], e->v[1], e->v[2]);
        forgeDone = made > 0;
        forgeMade = made > 0 ? (uint16_t)(made - 1) : 0;
        break;
    }
    case G64_FORGE_DELETE:
        forgeDone = G64ForgeDelete(e->player, e->ref) != 0;
        break;
    case G64_FORGE_RESTORE:
        forgeDone = G64ForgeRestore(e->player, e->ref) != 0;
        break;
    case G64_FORGE_LOCK:
    case G64_FORGE_UNLOCK:
        forgeDone = G64ForgeLock(e->player, e->ref, e->op == G64_FORGE_LOCK) != 0;
        break;
    default:
        forgeDone = 0;
    }
}

/* The map scaler in the game (weemitt's g64scale.h): the scale the next level start uses. */
void G64SetScale(int x, int y, int z);
/* The extra game modes (weemitt's g64chaos.h): the session's seed, and a script's request for the session's scale. */
void G64ChaosSetSeed(unsigned seed);
int G64ChaosScaleRequest(int out[3]);
int G64PodNextRequest(void);
int G64RulesLevelRequest(void);

/* The cheats in the game (weemitt's g64cheats.h). */
void G64CheatStart(unsigned held, int open);
void G64CheatState(unsigned held, int open);
void G64CheatSet(int num, int on, unsigned players);
void G64CheatHealth(unsigned players);
void G64CheatCheckpoint(unsigned players);
void G64CheatSend(unsigned players, int level, int world);
int G64Level(void);
void G64PracticeSet(int what, int value, unsigned players);
int G64PlayerInLevel(int player);
int G64PlayerThroughExit(int player);

/* Practice's save or load for the one player of e (engine_game.h's slots). Only while the player plays in the
   level: not on the frame they leave it. */
static void apply_slot(const g64_cheat_event *e) {
    int p;
    for (p = 0; p < 16 && !((e->players >> p) & 1); p++)
        ;
    if (p == 16 || !G64PlayerInLevel(p) || G64PlayerThroughExit(p))
        return;
    if (e->op == G64_CHEAT_SAVE_STATE)
        rb_engine_slot_save(e->a, G64Level());
    else
        rb_engine_slot_load(e->a, G64Level());
}

static void apply_cheat(const g64_cheat_event *e) {
    switch (e->op) {
    case G64_CHEAT_SAVE_STATE:
    case G64_CHEAT_LOAD_STATE:
        apply_slot(e);
        break;
    case G64_CHEAT_RNG:
        G64PracticeRngEvent(e->a, e->b, e->mask);
        break;
    case G64_CHEAT_PRACTICE:
        G64PracticeSet(e->a, e->b, e->players);
        break;
    case G64_CHEAT_POKE:
        G64PracticePoke(e->a, e->b, e->address, e->mask);
        break;
    case G64_CHEAT_STATE:
        G64CheatState(e->mask, e->a);
        break;
    case G64_CHEAT_SET:
        G64CheatSet(e->a, e->b, e->players);
        break;
    case G64_CHEAT_SEND:
        G64CheatSend(e->players, e->a, e->b);
        break;
    case G64_CHEAT_HEALTH:
        G64CheatHealth(e->players);
        break;
    case G64_CHEAT_CHECKPOINT:
        G64CheatCheckpoint(e->players);
        break;
    default:
        break;
    }
}

static void apply_event(const uint8_t *data, size_t len) {
    g64_progress p;
    G64Save s;
    int player;
    uint32_t glove, ball;
    g64_forge_edit edit;
    g64_cheat_event cheat;
    g64_scale_event scale;
    g64_podpick pick;
    if (g64_parse_cheat_event(data, len, &cheat) == 0) {
        apply_cheat(&cheat);
        return;
    }
    {
        /* The host changed its custom options: every machine changes them at this frame. */
        int opt[G64_EVENT_CUSTOM_MAX], val[G64_EVENT_CUSTOM_MAX], n = g64_parse_custom_event(data, len, opt, val), k;
        if (n > 0) {
            for (k = 0; k < n; k++)
                G64CustomChange(opt[k], val[k]);
            return;
        }
    }
    if (g64_parse_scale_event(data, len, &scale) == 0) {
        /* The map scaler: the players leave for the level, as by a cheat's send. Their new instance has the scale. */
        G64CheatSend(scale.players, scale.level, scale.world);
        return;
    }
    if (g64_parse_forge_event(data, len, &edit) == 0) {
        apply_forge(&edit);
        return;
    }
    if (g64_parse_podpick_event(data, len, &player, &pick) == 0) {
        /* Glod: a player's pick from their save, as the host checked it. */
        int grade[G64_PODPICK_PARTS], cond[G64_PODPICK_PARTS], k;
        for (k = 0; k < G64_PODPICK_PARTS; k++) {
            grade[k] = pick.grade[k];
            cond[k] = pick.cond[k];
        }
        G64SetPodNetPick(player, pick.racer == G64_PODPICK_NONE ? -1 : pick.racer, grade, cond);
        return;
    }
    if (g64_parse_script_event(data, len, &player, &glove) == 0) {
        G64LuaSetSession(player, glove);
        return;
    }
    if (g64_parse_world_event(data, len, &player) == 0) {
        G64SetSessionWorld(player);
        return;
    }
    if (g64_parse_colors_event(data, len, &player, &glove, &ball) == 0) {
        /* The colors are part of the game's state: every machine sets them at this frame. */
        g64PlayerColor[player][0] = glove;
        g64PlayerColor[player][1] = ball;
        return;
    }
    if (g64_parse_progress_event(data, len, &p) != 0)
        return;
    to_save(&p, &s);
    G64ApplyProgress(&s);
}

/* ---- Building an instance's game */

typedef struct {
    int level, world;
    unsigned members;
    g64_progress progress;
    uint32_t colors[16][2]; /* every player's colors at the start */
    int session_world;      /* the world the session is in at the start, or 0 */
    uint32_t values[G64_SCRIPT_KEYS]; /* the session's values for scripts at the start */
    uint32_t cheats;        /* the session's held cheats at the start */
    int cheats_open;        /* every player may use the cheats, at the start */
    uint16_t scale[3];      /* the session's scale at the start (scale.h) */
    uint32_t clock;         /* the host's clock at the start: the Non-stop mode's timer counts from it */
    int rng_mode;           /* practice's random number rule at the start (g64practice.h) */
    uint32_t rng_seed;
    short custom[G64C_COUNT]; /* the host's custom options at the start, each clamped */
} start_record;

/* The host's "any ball" rule (weemitt's g64players.c). Every game that is built starts with it. */
extern int g64AnyBall;
static int anyBallRule;
/* The host's "one world at a time" rule (weemitt's g64players.c). */
extern int g64OneWorld;
static int oneWorldRule;

void g64_instances_any_ball(int on) { anyBallRule = on != 0; }
/* The level editor's canvas and the session's seed (weemitt's g64forge.c, G64SetCanvas). */
void G64SetCanvas(int on, unsigned seed);
static int canvasRule;
static uint32_t canvasSeed;
void g64_instances_canvas(int on, uint32_t seed) {
    canvasRule = on != 0;
    canvasSeed = seed;
}
void g64_instances_one_world(int on) { oneWorldRule = on != 0; }
/* A session of Singleplayer's tools: the game's counter shows the lives (weemitt's g64players.c). */
extern int g64SingleSession;
static int singleRule;
void g64_instances_single(int on) { singleRule = on != 0; }
/* The players that the computer plays (weemitt's g64bots.c). */
void G64SetBots(unsigned players);
static unsigned botsRule;
void g64_instances_bots(unsigned players) { botsRule = players; }

/* The session's level pack (weemitt's g64players.c, G64SetPack). */
void G64SetPack(int level, unsigned rom, unsigned size);
void G64SetPackScripts(const unsigned *rom, const unsigned *size, int n);
void G64SetPackModels(unsigned texRom, unsigned texSize, unsigned objRom, unsigned objSize);
void G64SetPackRetail(int first, const unsigned *tex, int numTex, const unsigned *obj, int numObj);
void G64LuaStart(void);
static int packLevel = -1;
static unsigned packRom, packSize;
/* The packs' scripts in the session's order, and their sizes added up: not 0 when the session has a script. */
static unsigned packScriptRom[G64_SCRIPTS_MAX], packScriptSizes[G64_SCRIPTS_MAX], packScriptSize;
static int packScripts;
static unsigned packTexRom, packTexSize, packObjRom, packObjSize;
static unsigned packRetailTex[4], packRetailObj[4];
static int packNumRetailTex, packNumRetailObj, packRetailFirst;

/* The boss arenas without their bosses (bossfree.h; weemitt's G64SetBossFree): each level's file in the ROM buffer,
   or size 0. */
void G64SetBossFree(int level, unsigned rom, unsigned size);
/* weemitt's g64nonstop.c. */
void G64SetNonStop(int mode);
void G64SetNonStopClock(unsigned clock);
int G64NonStopFinished(unsigned *clock);
int G64PlayerDeaths(int player);
static unsigned bossFreeRom[G64_NUM_LEVELS], bossFreeSize[G64_NUM_LEVELS];

void g64_instances_boss_free(int level, unsigned rom, unsigned size) {
    if (level < 0) {
        memset(bossFreeRom, 0, sizeof bossFreeRom);
        memset(bossFreeSize, 0, sizeof bossFreeSize);
    } else if (level < G64_NUM_LEVELS) {
        bossFreeRom[level] = rom;
        bossFreeSize[level] = size;
    }
}

void g64_instances_pack(int level, unsigned rom, unsigned size) {
    packLevel = size ? level : -1;
    packRom = rom;
    packSize = size;
}

void g64_instances_pack_scripts(const unsigned *rom, const unsigned *size, int n) {
    int i;
    packScripts = 0;
    packScriptSize = 0;
    for (i = 0; i < n && packScripts < G64_SCRIPTS_MAX; i++) {
        if (size[i] == 0)
            continue;
        packScriptRom[packScripts] = rom[i];
        packScriptSizes[packScripts] = size[i];
        packScriptSize += size[i];
        packScripts++;
    }
}

void g64_instances_pack_script(unsigned rom, unsigned size) { g64_instances_pack_scripts(&rom, &size, 1); }

void g64_instances_pack_models(unsigned texRom, unsigned texSize, unsigned objRom, unsigned objSize) {
    packTexRom = texRom;
    packTexSize = texSize;
    packObjRom = objRom;
    packObjSize = objSize;
    packNumRetailTex = packNumRetailObj = packRetailFirst = 0;
}

void g64_instances_pack_retail(int first, const unsigned char *tex, int numTex, const unsigned char *obj, int numObj) {
    int i;
    packNumRetailTex = numTex < 0 ? 0 : numTex > 4 ? 4 : numTex;
    packNumRetailObj = numObj < 0 ? 0 : numObj > 4 ? 4 : numObj;
    for (i = 0; i < packNumRetailTex; i++)
        packRetailTex[i] = tex[i];
    for (i = 0; i < packNumRetailObj; i++)
        packRetailObj[i] = obj[i];
    packRetailFirst = first != 0;
}

/* The session's progress at its start, for every session from now on (g64_instances_start_progress), or none: then
   g64_start_progress works it out from the level. */
static int startProgressSet;
static g64_progress startProgress;
void g64_instances_start_progress(const g64_progress *p) {
    startProgressSet = p != NULL;
    if (p)
        startProgress = *p;
}

/* The host's custom options at the session's start (g64_instances_custom), each clamped: the first games take
   them. A later instance takes the host's options of its start, which the move carries. */
void G64CustomSet(const short *values);
static short customRule[G64C_COUNT];
static int customSet;
void g64_instances_custom(const short *values) {
    int i;
    for (i = 0; i < G64C_COUNT; i++)
        customRule[i] = (short)(values ? g64_custom_clamp(i, values[i]) : g64CustomDefs[i].def);
    customSet = 1;
}
/* The options of g64_instances_custom, or the defaults when it was never called. */
static const short *custom_rule(void) {
    if (!customSet)
        g64_instances_custom(NULL);
    return customRule;
}

/* The Non-stop mode for every session from now on (g64_instances_nonstop). */
static int nonstopRule;
void g64_instances_nonstop(int mode) { nonstopRule = mode; }

static void first_progress(int level, g64_progress *out) {
    if (startProgressSet)
        *out = startProgress;
    else
        g64_start_progress(level, out);
}

static void build_setup(void *ctx) {
    const start_record *r = ctx;
    G64Save s;
    int p;
    to_save(&r->progress, &s);
    g64Online = 1;
    g64AnyBall = anyBallRule;
    g64OneWorld = oneWorldRule;
    g64SingleSession = singleRule;
    G64SetBots(botsRule);
    G64SetCanvas(canvasRule, canvasSeed);
    /* The extra game modes: the session's seed for scripts (game.seed, weemitt's g64chaos.c). */
    G64ChaosSetSeed(canvasSeed);
    G64SetPack(packLevel, packRom, packSize);
    G64SetBossFree(-1, 0, 0);
    for (p = 0; p < G64_NUM_LEVELS; p++)
        if (bossFreeSize[p])
            G64SetBossFree(p, bossFreeRom[p], bossFreeSize[p]);
    G64SetPackScripts(packScriptRom, packScriptSizes, packScripts);
    G64SetPackModels(packTexRom, packTexSize, packObjRom, packObjSize);
    G64SetPackRetail(packRetailFirst, packRetailTex, packNumRetailTex, packRetailObj, packNumRetailObj);
    G64SetSessionWorld(r->session_world);
    {
        unsigned values[G64_SCRIPT_KEYS];
        for (p = 0; p < G64_SCRIPT_KEYS; p++)
            values[p] = r->values[p];
        G64SetScriptSession(values);
    }
    for (p = 0; p < 16; p++) {
        g64PlayerColor[p][0] = r->colors[p][0];
        g64PlayerColor[p][1] = r->colors[p][1];
    }
    G64StartPlayers(r->members);
    G64SetStartRecord(r->world, &s);
    /* The held cheats are on while the level loads. */
    G64CheatStart(r->cheats, r->cheats_open);
    /* The map scaler: the level file is read at the session's scale. */
    G64SetScale(r->scale[0], r->scale[1], r->scale[2]);
    /* The Non-stop mode, and the session's frame at the start for its timer. */
    G64SetNonStop(nonstopRule);
    G64SetNonStopClock(r->clock);
    /* Practice's random number rule: a level start may take its seed. */
    G64PracticeRngStart(r->rng_mode, r->rng_seed);
    /* The host's custom options, before the level loads. */
    G64CustomSet(r->custom);
    port_game_start_level(r->level);
    /* The pack's script starts with the game: its first run is before the first frame. */
    G64LuaStart();
}

static rb_engine_game *build(const void *boot, const start_record *r) {
    return rb_engine_game_build(boot, build_setup, (void *)r);
}

static unsigned all_players(int players) { return players >= 16 ? 0xFFFFu : (1u << players) - 1u; }

/* ---- The host */

/* The cheat events that may wait in one instance. One more is dropped. */

typedef struct inst {
    struct g64_ihost *h;
    int used;
    uint8_t id;
    start_record start;
    rb_engine_game *game;
    rb_host *host;
    rb_input *log; /* log[f * players + p] */
    rb_event *log_event; /* log_event[f]: each logged frame's session event */
    uint32_t log_len, log_cap;
    g64_progress sent; /* the progress the instance has: its start's, then the last progress event's */
    uint32_t colors[16][2]; /* the colors the instance has: its start's, then the colors events' */
    /* The frame the instance's last event went on, plus 1, or 0: one event fits on a frame. */
    uint32_t event_frame;
    int event_colors; /* that event set colors, the session's world or a script's value, which a progress event must
                         not replace */
    uint32_t values[G64_SCRIPT_KEYS]; /* the scripts' values the instance has: its start's, then the events' */
    int next_key;                     /* the key the next script event starts looking at */
    g64_forge_host *forge;            /* the Forge's waiting edits and versions, made at the first edit */
    int world;        /* the session's world as the instance has it */
    short custom[G64C_COUNT]; /* the host's custom options as the instance has them: its start's, then the events' */
    int next_custom;          /* the option the next custom event starts looking at */
    int custom_sent;          /* 1 once a custom event went to the instance */
    uint32_t cheats;  /* the session's cheat state as the instance has it */
    int cheats_open;
    /* The cheat events that wait for a frame of their own, the oldest first. */
    g64_cheat_queue cheat_queue;
    int cheat_rest; /* 1 after a cheat event: the next frame is first for the events of other kinds */
    uint32_t scale_next; /* the map scaler: the first confirmed frame for the instance's next restart event */
    /* Non-stop: each player's deaths in the instance's reference game that the host has counted. */
    int deaths_seen[16];
    /* Practice's random number rule as the instance has it (-1: to be sent again), and the count of the rule's
       changes in the reference game that the host has read. */
    int rng_mode;
    uint32_t rng_seed;
    unsigned rng_seen;
    int next_asked; /* Glod: the level this game's script asked for next, from 1, once every player was sent; else 0 */
    /* Glod: each player's pick as the instance has it (podpick.h). A racer of 0xFE is to be sent again. */
    g64_podpick pick[16];
} inst;

typedef struct {
    int active;
    int slot;
    uint8_t id;
    uint32_t join;
    uint32_t acked;
    int got_ack;
} move_state;

typedef struct {
    int slot;
    G64ExitRecord r;
} pending_exit;

#define MAX_PENDING 64
/* The map scaler: the confirmed frames between two restart events of one instance. */
#define SCALE_RETRY 40
/* Log chunks sent to one moving player per host frame, and frames between two sends of a move. */
#define CHUNKS_PER_TICK 8
#define MOVE_RESEND 8

/* The cheat notes that wait to be sent, and the host's frames between two sends of one note. */
#define NOTE_QUEUE 16
#define NOTE_GAP 6

struct g64_ihost {
    Engine *e;
    uint32_t values[G64_SCRIPT_KEYS]; /* the session's values for scripts: 0 at the session's start */
    const void *boot;
    const rb_game_ops *ops;
    int players;
    int level; /* the session's first level: a player who joins later starts there */
    uint32_t cheats;  /* the session's held cheats (cheats.h, G64_CHEAT_HELD) */
    int cheats_open;  /* every player may use the cheats */
    int edit;         /* players may use the Forge's edit mode (g64_ihost_set_edit) */
    int no_cheats;    /* nobody may use cheats, the host neither (g64_ihost_set_cheats) */
    int practice;     /* the host takes practice's reset and savestates (g64_ihost_set_practice) */
    int rng_mode;     /* practice's random number rule for the session (g64practice.h) */
    uint32_t rng_seed;
    /* Practice's level ends: their number, and the newest one's instance, level and in-game time. */
    int finishes, finish_instance, finish_level, finish_frames;
    uint8_t cheat_last[RB_MAX_PLAYERS]; /* the number of each player's last cheat request, or 0 */
    uint16_t scale[3];                  /* the session's scale (scale.h) */
    short custom[G64C_COUNT];           /* the host's custom options now (g64_ihost_set_custom) */
    uint8_t scale_last[RB_MAX_PLAYERS]; /* the number of each player's last scale request, or 0 */
    uint8_t scale_answer[RB_MAX_PLAYERS]; /* the host's answer to it */
    /* Glod: each player's pick as the host checked it (none until one comes), the number of their last pick
       message, and the host's answer to it. */
    g64_podpick pick[16];
    uint8_t pick_last[RB_MAX_PLAYERS];
    uint8_t pick_answer[RB_MAX_PLAYERS];
    /* The cheat notes that go to every player (cheats.h, cheatnote): each with the sends it has left and the clock
       of its next send. The number of the last note, and the last note made. */
    g64_cheat_note notes[NOTE_QUEUE];
    uint8_t note_sends[NOTE_QUEUE];
    uint32_t note_at[NOTE_QUEUE];
    int note_count;
    uint8_t note_number;
    g64_cheat_note note_last;
    int note_have;
    uint32_t colors[16][2]; /* every player's colors now */
    uint32_t deadline;
    g64_isend_fn send;
    void *user;
    inst inst[G64_MAX_INSTANCES];
    uint8_t next_id;
    int where[RB_MAX_PLAYERS]; /* each player's instance slot, or -1 */
    move_state move[RB_MAX_PLAYERS];
    g64_progress progress;
    /* Why the hub's target rose (G64Save.raisedBit): the levels whose first world exit raised it, and the first visit
       to the cave. */
    uint32_t raised;
    int raised_cave;
    /* A player who waits to come back into the instance they left (take_exit). */
    struct {
        int wait, level, world, type, from;
        int keep; /* 1: the way out of the cave to the stage the player came from, while that stage runs */
        int exact; /* 1: a cheat sent them to this level, also when it is an older stage of the hub */
        int id; /* the instance they wait for, or -1 for any */
        uint32_t frame;
    } back[RB_MAX_PLAYERS];
    /* The hub stage each player went into the crystal cave from, or -1: the cave's exit leads back there. */
    int caveFrom[RB_MAX_PLAYERS];
    /* Non-stop: the levels whose end each player took, bit level - G64_NONSTOP_FIRST_LEVEL (note_done). */
    uint32_t nonstop_done[RB_MAX_PLAYERS];
    pending_exit exits[MAX_PENDING];
    int exit_count;
    uint32_t clock;
    uint32_t matches, mismatches; /* of instances that have ended */
    g64_final_fn on_final;
    void *final_user;
    g64_move_fn on_move;
    void *move_user;
};

static void host_rb_send(void *user, int to, const uint8_t *data, size_t len) {
    inst *in = user;
    uint8_t m[2 + RB_MAX_MESSAGE];
    if (len > RB_MAX_MESSAGE)
        return;
    m[0] = G64_IMSG_RB;
    m[1] = in->id;
    memcpy(m + 2, data, len);
    in->h->send(in->h->user, to, m, len + 2);
}

static void host_on_confirm(void *user, uint32_t frame, const rb_input *in, int players, const rb_event *event) {
    inst *i = user;
    (void)frame;
    if (i->log_len >= G64_MAX_LOG)
        return;
    if (i->log_len == i->log_cap) {
        uint32_t cap = i->log_cap ? i->log_cap * 2 : 1024;
        rb_input *n = realloc(i->log, sizeof(rb_input) * (size_t)cap * (size_t)players);
        rb_event *e;
        if (!n)
            return;
        i->log = n;
        e = realloc(i->log_event, sizeof(rb_event) * (size_t)cap);
        if (!e)
            return;
        i->log_event = e;
        i->log_cap = cap;
    }
    memcpy(i->log + (size_t)i->log_len * (size_t)players, in, sizeof(rb_input) * (size_t)players);
    i->log_event[i->log_len] = *event;
    i->log_len++;
}

static int same_scale(const uint16_t a[3], const uint16_t b[3]) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2]; }

/* After each confirmed frame the engine still holds the instance's reference game: its exits are final. */
static int send_everyone(g64_ihost *h, int level);

static void host_on_final(void *user, uint32_t frame, const void *state) {
    inst *i = user;
    g64_ihost *h = i->h;
    int k;
    if (h->on_final)
        h->on_final(h->final_user, i->id, frame, state);
    if (i->forge) {
        /* A frame that carried a Forge edit: its player learns what the game did. The edit knows its frame. */
        g64_forge_reply reply;
        uint8_t d[G64_FORGE_ACK_SIZE];
        if (g64_forge_host_final(i->forge, frame, forgeDone == 1, forgeMade, &reply))
            h->send(h->user, reply.to, d, g64_write_forge_ack(d, &reply.ack));
    }
    for (k = 0; k < g64ExitCount && k < 16 && h->exit_count < MAX_PENDING; k++) {
        h->exits[h->exit_count].slot = (int)(i - h->inst);
        h->exits[h->exit_count].r = g64Exits[k];
        h->exit_count++;
    }
    if (h->practice) {
        /* Practice's best times: a level that the player completed in this frame, with the in-game timer then. The
           reference game is final here, so a frame that runs again never counts twice. */
        for (k = 0; k < g64ExitCount && k < 16; k++)
            if (g64Exits[k].complete && g64Exits[k].type != CHEAT_EXIT) {
                h->finishes++;
                h->finish_instance = i->id;
                h->finish_level = i->start.level;
                h->finish_frames = G64PracticeLevelTime();
            }
        {
            /* An event changed the random number rule in this frame: the session takes the rule as the game made
               it (a held seed is the game's seed at that frame). A load takes the count back, and changes nothing. */
            int mode;
            unsigned seed, changes;
            G64PracticeRngRule(&mode, &seed, &changes);
            if (changes > i->rng_seen) {
                h->rng_mode = i->rng_mode = mode;
                h->rng_seed = i->rng_seed = seed;
            }
            i->rng_seen = changes;
        }
    }
    {
        /* What the instance's scripts asked to add to the session's values in this frame. The sum is taken here, once
           for each confirmed frame, in whole numbers of 32 bits that wrap. */
        int req[8 * G64_SCRIPTS_MAX][2], n = G64LuaRequests(req, 8 * G64_SCRIPTS_MAX);
        for (k = 0; k < n; k++)
            if (G64_SCRIPT_KEY_OWN(req[k][0]))
                h->values[req[k][0]] += (uint32_t)req[k][1];
    }
    if (nonstopRule && packScriptSize > 0) {
        /* Non-stop with EACH PLAYER FINISHES: a player finished at the fountain, at most one in a frame. The game
           lets only a player of the value G64_NONSTOP_MAY_FINISH_KEY finish; the host checks it again. A player
           finishes once. */
        unsigned at;
        int p = G64NonStopFinished(&at);
        if (p >= 0 && p < 16 && ((h->values[G64_NONSTOP_MAY_FINISH_KEY] >> p) & 1) &&
            h->values[G64_NONSTOP_FINISH_KEY + p] == 0)
            h->values[G64_NONSTOP_FINISH_KEY + p] = at + 1;
        /* Each player's deaths since the run's start (value 0 is set), a byte each, at most 255. The game counts the
           deaths of each of its players. A count below the one seen means the instance's game was built again: its
           count starts from 0. */
        for (p = 0; p < 16; p++) {
            int n = G64PlayerDeaths(p), more;
            if (n < i->deaths_seen[p])
                i->deaths_seen[p] = 0;
            more = n - i->deaths_seen[p];
            if (more <= 0)
                continue;
            i->deaths_seen[p] = n;
            if (h->values[0] != 0) {
                uint32_t *v = &h->values[G64_NONSTOP_DEATHS_KEY + p / 4];
                int shift = 8 * (p % 4), now = (int)((*v >> shift) & 0xFF);
                int sum = now + more > 0xFF ? 0xFF : now + more;
                *v = (*v & ~(0xFFu << shift)) | ((uint32_t)sum << shift);
            }
        }
    }
    {
        /* The extra game modes: a script asked for the session's scale in this frame. The host takes it as a player's
           /scale that is allowed, except in the level editor. Every level restarts at it (g64_ihost_tick). */
        int s[3];
        if (G64ChaosScaleRequest(s) && !h->edit) {
            uint16_t want[3];
            for (k = 0; k < 3; k++)
                want[k] = g64_scale_clamp(s[k]);
            if (!same_scale(want, h->scale)) {
                memcpy(h->scale, want, sizeof h->scale);
                for (k = 0; k < G64_MAX_INSTANCES; k++)
                    h->inst[k].scale_next = 0;
            }
        }
    }
    {
        /* The game's script asked for the session's next level in this frame (game.to_level, or game.pod_next after a
           race). The host sends every player there, as the Level select does for one player. The request stays until
           the players move: the host takes a game's request for a level once. The level editor ignores it. */
        int level = G64RulesLevelRequest();
        if (level < 0)
            level = G64PodNextRequest();
        if (level >= 0 && level < G64_CHEAT_LEVELS && packScriptSize > 0 && !h->edit && i->next_asked != level + 1 &&
            send_everyone(h, level))
            i->next_asked = level + 1;
    }
}

/* The instance of a level and world. An instance at another scale than the session's is about to restart: nobody
   comes into it. */
static int find_instance(g64_ihost *h, int level, int world) {
    int i;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (h->inst[i].used && h->inst[i].start.level == level && h->inst[i].start.world == world &&
            same_scale(h->inst[i].start.scale, h->scale))
            return i;
    return -1;
}

static int members_of(const g64_ihost *h, int slot);

/* The world the session is in: the world of an instance that has players, or of one that's about to be made
   (starting), or 0 while every player is in the hub. */
static int session_world(const g64_ihost *h, int starting) {
    int i;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (h->inst[i].used && h->inst[i].start.world != 0 && members_of(h, i) > 0)
            return h->inst[i].start.world;
    return starting;
}

static int new_instance(g64_ihost *h, int level, int world, unsigned members) {
    int i, p;
    inst *in = NULL;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (!h->inst[i].used) {
            in = &h->inst[i];
            break;
        }
    if (!in)
        return -1;
    memset(in, 0, sizeof *in);
    in->h = h;
    in->id = h->next_id++;
    in->start.level = level;
    in->start.world = world;
    in->start.members = members;
    in->start.progress = h->progress;
    memcpy(in->start.colors, h->colors, sizeof in->start.colors);
    memcpy(in->colors, h->colors, sizeof in->colors);
    in->start.session_world = in->world = session_world(h, world);
    memcpy(in->start.values, h->values, sizeof in->start.values);
    memcpy(in->values, h->values, sizeof in->values);
    in->start.cheats = in->cheats = h->cheats;
    in->start.cheats_open = in->cheats_open = h->cheats_open;
    memcpy(in->start.scale, h->scale, sizeof in->start.scale);
    in->start.clock = h->clock;
    in->start.rng_mode = in->rng_mode = h->rng_mode;
    in->start.rng_seed = in->rng_seed = h->rng_seed;
    memcpy(in->start.custom, h->custom, sizeof in->start.custom);
    memcpy(in->custom, h->custom, sizeof in->custom);
    in->next_key = 0;
    for (p = 0; p < 16; p++)
        g64_podpick_none(&in->pick[p]);
    in->sent = h->progress;
    in->game = build(h->boot, &in->start);
    if (!in->game)
        return -1;
    /* The reference copy saves and loads practice's states in the host's own slots. */
    rb_engine_game_set_side(in->game, 1);
    in->host = rb_host_new(h->ops, in->game, h->players, h->deadline, host_rb_send, host_on_confirm, host_on_final,
                           in);
    if (!in->host) {
        rb_engine_game_free(in->game);
        return -1;
    }
    for (p = 0; p < h->players; p++)
        if (!(members & (1u << p)))
            rb_host_set_present(in->host, p, 0);
    in->used = 1;
    return i;
}

static void free_instance(g64_ihost *h, int i) {
    inst *in = &h->inst[i];
    if (!in->used)
        return;
    h->matches += rb_host_hash_matches(in->host);
    h->mismatches += rb_host_hash_mismatches(in->host);
    rb_host_free(in->host);
    rb_engine_game_free(in->game);
    g64_forge_host_free(in->forge);
    free(in->log);
    free(in->log_event);
    memset(in, 0, sizeof *in);
}

static void send_move(g64_ihost *h, int p) {
    const move_state *m = &h->move[p];
    const inst *in = &h->inst[m->slot];
    g64_move mv;
    uint8_t d[G64_MOVE_SIZE];
    mv.instance = in->id;
    mv.level = (uint8_t)in->start.level;
    mv.world = (uint8_t)in->start.world;
    mv.players = (uint8_t)h->players;
    mv.members = (uint16_t)in->start.members;
    mv.join = m->join;
    mv.progress = in->start.progress;
    mv.session_world = (uint8_t)in->start.session_world;
    memcpy(mv.colors, in->start.colors, sizeof mv.colors);
    memcpy(mv.values, in->start.values, sizeof mv.values);
    mv.cheats = in->start.cheats;
    mv.cheats_open = (uint8_t)in->start.cheats_open;
    memcpy(mv.scale, in->start.scale, sizeof mv.scale);
    mv.clock = in->start.clock;
    mv.rng_mode = (uint8_t)in->start.rng_mode;
    mv.rng_seed = in->start.rng_seed;
    memset(mv.custom, 0, sizeof mv.custom);
    memcpy(mv.custom, in->start.custom, sizeof in->start.custom);
    g64_write_move(d, &mv);
    h->send(h->user, p, d, sizeof d);
}

static void send_log(g64_ihost *h, int p) {
    const move_state *m = &h->move[p];
    const inst *in = &h->inst[m->slot];
    uint8_t d[G64_LOG_HEAD + 255 * (2 + RB_INPUT_SIZE * RB_MAX_PLAYERS) + 1 + 255 * (2 + RB_EVENT_MAX)];
    uint32_t first = m->acked;
    int chunk;
    for (chunk = 0; chunk < CHUNKS_PER_TICK && first < m->join; chunk++) {
        uint32_t count, f;
        size_t size = G64_LOG_HEAD + 1;
        int q;
        /* As many frames as fit in RB_MAX_WIRE bytes with their events, at most 255. */
        for (count = 0; count < 255 && first + count < m->join; count++) {
            const rb_event *e = &in->log_event[first + count];
            size_t more = log_frame_size(h->players) + (e->len ? 2u + e->len : 0u);
            if (count > 0 && size + more > RB_MAX_WIRE)
                break;
            size += more;
        }
        d[0] = G64_IMSG_LOG;
        d[1] = in->id;
        d[2] = (uint8_t)h->players;
        put32(d + 3, first);
        d[7] = (uint8_t)count;
        d[8] = 0;
        for (f = 0; f < count; f++) {
            uint8_t *o = d + G64_LOG_HEAD + (size_t)f * log_frame_size(h->players);
            const rb_input *src = in->log + (size_t)(first + f) * (size_t)h->players;
            uint32_t present = 0;
            for (q = 0; q < h->players; q++) {
                rb_input_write(o + 2 + RB_INPUT_SIZE * q, src[q]);
                present |= (uint32_t)(src[q].present & 1) << q;
            }
            put16(o, present);
        }
        size = G64_LOG_HEAD + (size_t)count * log_frame_size(h->players);
        size += rb_events_write(d + size, in->log_event + first, count);
        h->send(h->user, p, d, size);
        first += count;
    }
}

static int members_of(const g64_ihost *h, int slot) {
    int p, n = 0;
    for (p = 0; p < h->players; p++)
        n += h->where[p] == slot;
    return n;
}

/* Takes player p out of their instance; the instance ends when nobody is left in it. */
static void leave_instance(g64_ihost *h, int p) {
    int s = h->where[p];
    if (s < 0)
        return;
    rb_host_set_present(h->inst[s].host, p, 0);
    g64_forge_host_drop(h->inst[s].forge, p);
    h->where[p] = -1;
    if (members_of(h, s) == 0)
        free_instance(h, s);
}

static int bits_set(uint32_t v) {
    int n = 0;
    for (; v; v &= v - 1)
        n++;
    return n;
}

static void merge_progress(g64_ihost *h, const G64Save *s) {
    g64_progress *a = &h->progress;
    a->levels |= s->levels;
    a->all_garibs |= s->allGaribs;
    if (s->hubTarget > a->hub_target)
        a->hub_target = s->hubTarget;
    /* Each level's first world exit raises the target once, wherever it was taken. Two levels finished in two
       instances before either heard of the other each report the same raised value: the count of levels is right. */
    if (s->raisedBit >= 1 && s->raisedBit <= 32)
        h->raised |= 1u << (s->raisedBit - 1);
    else if (s->raisedBit == RAISED_CAVE)
        h->raised_cave = 1;
    if (bits_set(h->raised) + h->raised_cave > a->hub_target)
        a->hub_target = (uint8_t)(bits_set(h->raised) + h->raised_cave);
    if (a->hub_target > G64_MAX_HUB)
        a->hub_target = G64_MAX_HUB;
    if (s->hubLevel > a->hub_level)
        a->hub_level = s->hubLevel;
    a->worlds_done |= (uint8_t)(s->worldComplete & 0x7F);
}

/* The hub's newest stage: where an exit to the hub leads. With OPEN PORTALS held it is the last stage, as in the
   game. */
static int newest_hub(const g64_ihost *h) {
    if (h->cheats & OPEN_PORTALS)
        return HUB8;
    return h->progress.hub_level <= HUB8 ? h->progress.hub_level : HUB8;
}

static int valid_exit(const g64_ihost *h, const pending_exit *e) {
    int p = e->r.player;
    return p >= 0 && p < h->players && h->where[p] == e->slot && e->r.level >= 0 && e->r.level < G64_NUM_LEVELS &&
           e->r.world >= 0 && e->r.world < G64_NUM_WORLDS;
}

/* Puts player p, who is in no instance, into the instance of level and world, or into a new one, and sends them
   the move. type and from are for the log (on_move): the exit they took and the level they left, or -1 for a player
   who joins the session. Returns 0, or -1 when there's no room. */
static int enter(g64_ihost *h, int p, int level, int world, int type, int from) {
    int t = find_instance(h, level, world);
    memset(&h->move[p], 0, sizeof h->move[p]);
    if (t < 0) {
        t = new_instance(h, level, world, 1u << p);
        if (t < 0)
            return -1;
        h->move[p].join = 0;
    } else {
        h->move[p].join = rb_host_confirmed(h->inst[t].host);
        if (h->move[p].join > G64_MAX_LOG)
            return -1;
        rb_host_set_present(h->inst[t].host, p, 1);
    }
    h->where[p] = t;
    h->move[p].active = 1;
    h->move[p].slot = t;
    h->move[p].id = h->inst[t].id;
    if (h->on_move)
        h->on_move(h->move_user, p, type, from, level, world, h->move[p].join, &h->progress);
    send_move(h, p);
    return 0;
}

/* Moves the player of an exit. The exits' progress is already merged (g64_ihost_tick). */
static void take_exit(g64_ihost *h, const pending_exit *e) {
    int p = e->r.player, s = e->slot, from, level = e->r.level;
    if (!valid_exit(h, e))
        return;
    /* An exit to the hub leads to its newest stage. The level the player leaves may not have heard yet of a crystal
       put in the fountain elsewhere. */
    if ((e->r.type == WORLD_EXIT || e->r.type == HUB_EXIT) && level <= HUB8)
        level = newest_hub(h);
    from = h->inst[s].start.level;
    /* The way out of the crystal cave leads back to the hub stage the player came from, where the friends they left
       still are. The game's own exit would take the newest stage: the first visit to the cave counts as a crystal.
       With nobody left in that stage, its instance has ended. A new one would start the stage from its beginning:
       the first stage would play its opening again and have the first ball in its place. The player then goes to
       the newest stage, as in the game. */
    if (level == CAVE && from <= HUB8)
        h->caveFrom[p] = from;
    if (e->r.type != CHEAT_EXIT && from == CAVE && level <= HUB8 && e->r.world == 0 && h->caveFrom[p] >= 0) {
        if (find_instance(h, h->caveFrom[p], 0) >= 0)
            level = h->caveFrom[p];
        h->caveFrom[p] = -1;
    }
    leave_instance(h, p);
    {
        /* One world at a time: the game shuts the hub's portals to other worlds, but two players may walk into
           two portals before either's game has heard of the other. The second one comes out in the hub again. */
        int world = e->r.world, now = session_world(h, 0);
        if (oneWorldRule && e->r.type >= ATLANTIS_EXIT && e->r.type <= SPACE_EXIT && now != 0 && now != world) {
            level = newest_hub(h);
            world = 0;
        }
        /* An exit that leads back into the instance the player has just left: in that game they're gone from
           the next confirmed frame, and must be absent for a frame before they come again. They enter once the
           instance has confirmed that frame (g64_ihost_tick). */
        h->back[p].level = level;
        h->back[p].world = world;
        h->back[p].type = e->r.type;
        h->back[p].from = from;
        h->back[p].keep = e->r.type != CHEAT_EXIT && from == CAVE && level != newest_hub(h);
        h->back[p].exact = e->r.type == CHEAT_EXIT;
        if (h->inst[s].used && find_instance(h, level, world) == s) {
            h->back[p].wait = 1;
            h->back[p].id = h->inst[s].id;
            h->back[p].frame = rb_host_confirmed(h->inst[s].host) + 1;
            return;
        }
        /* No room for the player now (every instance is in use, or the level's log is full): the host tries again
           on its next frames. */
        if (enter(h, p, level, world, e->r.type, from) != 0) {
            h->back[p].wait = 1;
            h->back[p].id = -1;
        }
    }
}

/* Non-stop: the player of an exit at a level's end wins the level, once a session (G64_NONSTOP_WINS_KEY). The host
   takes the exits of a frame in their order, and the first one moves every other player along (bring_along): their
   own exits are no longer valid. */
static void count_win(g64_ihost *h, const pending_exit *e) {
    int p = e->r.player, from = h->inst[e->slot].start.level, shift = 8 * (p % 4);
    uint32_t *wins;
    if (!nonstopRule || !packScriptSize || p < 0 || p >= 16 ||
        (e->r.type != LEVEL_EXIT && e->r.type != WORLD_EXIT && e->r.type != BONUS_DONE_EXIT) ||
        from < G64_NONSTOP_FIRST_LEVEL || from > G64_NONSTOP_LAST_LEVEL)
        return;
    /* The last boss beaten, also one that was beaten before: after the run, the script leads to the world after it. */
    if (e->r.type == WORLD_EXIT) {
        h->values[G64_NONSTOP_WORLD_KEY] = (uint32_t)g64_level_world(from);
        h->values[G64_NONSTOP_WORLD_CLOCK_KEY] = h->clock + 1;
    }
    if ((h->values[G64_NONSTOP_WON_KEY] >> (from - G64_NONSTOP_FIRST_LEVEL)) & 1)
        return;
    h->values[G64_NONSTOP_WON_KEY] |= 1u << (from - G64_NONSTOP_FIRST_LEVEL);
    wins = &h->values[G64_NONSTOP_WINS_KEY + p / 4];
    if (((*wins >> shift) & 0xFF) < 0xFF)
        *wins += 1u << shift;
}

/* Non-stop's option EACH PLAYER FINISHES is on (imsg.h). */
static int nonstop_alone(const g64_ihost *h) {
    return nonstopRule && packScriptSize > 0 && h->values[G64_NONSTOP_ALONE_KEY] == 2;
}

/* Non-stop: the player of an exit took the end of the level it leaves. A player with the end of every level the run
   needs may finish at the fountain (G64_NONSTOP_MAY_FINISH_KEY). Levels a player was brought along through count
   too: they count for a player while the option is off. */
static void note_done(g64_ihost *h, const pending_exit *e) {
    int p = e->r.player, from = h->inst[e->slot].start.level;
    if (!nonstopRule || !packScriptSize || p < 0 || p >= 16 ||
        (e->r.type != LEVEL_EXIT && e->r.type != WORLD_EXIT && e->r.type != SUB_LEVEL_EXIT) ||
        from < G64_NONSTOP_FIRST_LEVEL || from > G64_NONSTOP_LAST_LEVEL)
        return;
    h->nonstop_done[p] |= 1u << (from - G64_NONSTOP_FIRST_LEVEL);
    if ((h->nonstop_done[p] & G64_NONSTOP_NEEDED) == G64_NONSTOP_NEEDED)
        h->values[G64_NONSTOP_MAY_FINISH_KEY] |= 1u << p;
}

void g64_ihost_nonstop_levels(g64_ihost *h, int p, uint32_t levels) {
    if (p < 0 || p >= 16)
        return;
    h->nonstop_done[p] = levels;
    if ((levels & G64_NONSTOP_NEEDED) == G64_NONSTOP_NEEDED)
        h->values[G64_NONSTOP_MAY_FINISH_KEY] |= 1u << p;
    else
        h->values[G64_NONSTOP_MAY_FINISH_KEY] &= ~(1u << p);
}

/* In a game with a pack's script (a mod), the players stay together: an exit that one player takes moves every other
   player too, from wherever they are. A player who is in the level the exit leads to already stays. */
static void bring_along(g64_ihost *h, const pending_exit *e) {
    int q, level = e->r.level;
    if ((e->r.type == WORLD_EXIT || e->r.type == HUB_EXIT) && level <= HUB8)
        level = newest_hub(h);
    for (q = 0; q < h->players; q++) {
        pending_exit c;
        int s = h->where[q];
        if (q == e->r.player || s < 0 || h->back[q].wait || !h->inst[s].used)
            continue;
        if (h->inst[s].start.level == level && h->inst[s].start.world == e->r.world)
            continue;
        c = *e;
        c.r.player = q;
        c.slot = s;
        note_done(h, &c);
        take_exit(h, &c);
    }
}

void g64_ihost_set_colors(g64_ihost *h, int p, uint32_t glove, uint32_t ball) {
    if (p < 0 || p >= h->players || !g64_valid_color(glove) || !g64_valid_color(ball))
        return;
    h->colors[p][0] = glove;
    h->colors[p][1] = ball;
}

int g64_ihost_add(g64_ihost *h, int p) {
    int level = h->level, q;
    if (p < 0 || p >= h->players)
        return -1;
    if (h->where[p] >= 0)
        return 0;
    /* Non-stop with EACH PLAYER FINISHES: a player who comes later plays every level. They start in the
       super-wayroom, in the part of the world of the first level they haven't finished, or on the bridge when they
       have finished them all. A player who comes back keeps what they finished. */
    if (nonstop_alone(h)) {
        int k, world = 0;
        for (k = 0; k < 32; k++)
            if (((G64_NONSTOP_NEEDED >> k) & 1) && !((h->nonstop_done[p] >> k) & 1)) {
                world = g64_level_world(G64_NONSTOP_FIRST_LEVEL + k);
                break;
            }
        return enter(h, p, CAVE, world, -1, -1);
    }
    /* In a mod and in the level editor, a player who comes later joins the others where they are. */
    for (q = 0; q < h->players && (packScriptSize > 0 || h->edit); q++)
        if (q != p && h->where[q] >= 0 && h->inst[h->where[q]].used) {
            int s = h->where[q];
            return enter(h, p, h->inst[s].start.level, h->inst[s].start.world, -1, -1);
        }
    /* A first level in the hub: the hub's stage where the others are, the host's first. Else its newest stage, as
       an exit to the hub does. */
    if (level <= HUB8) {
        for (q = 0; q < h->players; q++)
            if (q != p && h->where[q] >= 0 && h->inst[h->where[q]].used && h->inst[h->where[q]].start.level <= HUB8) {
                int s = h->where[q];
                return enter(h, p, h->inst[s].start.level, h->inst[s].start.world, -1, -1);
            }
        level = newest_hub(h);
    }
    return enter(h, p, level, g64_level_world(level), -1, -1);
}

g64_ihost *g64_ihost_new(Engine *e, const void *boot, int players, int level, uint32_t deadline, g64_isend_fn send,
                         void *user) {
    return g64_ihost_new_with(e, boot, players, all_players(players), NULL, level, deadline, send, user);
}

g64_ihost *g64_ihost_new_with(Engine *e, const void *boot, int players, unsigned members,
                              const uint32_t colors[16][2], int level, uint32_t deadline, g64_isend_fn send,
                              void *user) {
    g64_ihost *h;
    int p, s;
    if (!e || !boot || players < 1 || players > RB_MAX_PLAYERS || level < 0 || level >= G64_NUM_LEVELS || !send ||
        members == 0 || (members & ~all_players(players)) != 0)
        return NULL;
    h = calloc(1, sizeof *h);
    if (!h)
        return NULL;
    h->e = e;
    h->boot = boot;
    h->ops = rb_engine_ops(e);
    rb_engine_set_event_fn(apply_event);
    h->players = players;
    h->level = level;
    h->deadline = deadline;
    h->send = send;
    h->user = user;
    /* Without a table, the colors are the ones the game has now. */
    for (p = 0; p < 16; p++) {
        h->colors[p][0] = colors ? colors[p][0] : g64PlayerColor[p][0];
        h->colors[p][1] = colors ? colors[p][1] : g64PlayerColor[p][1];
    }
    for (p = 0; p < RB_MAX_PLAYERS; p++)
        h->where[p] = h->caveFrom[p] = -1;
    h->scale[0] = h->scale[1] = h->scale[2] = G64_SCALE_ONE;
    memcpy(h->custom, custom_rule(), sizeof h->custom);
    for (p = 0; p < 16; p++)
        g64_podpick_none(&h->pick[p]);
    first_progress(level, &h->progress);
    s = new_instance(h, level, g64_level_world(level), members);
    if (s < 0) {
        free(h);
        return NULL;
    }
    for (p = 0; p < players; p++)
        if (members & (1u << p))
            h->where[p] = s;
    return h;
}

void g64_ihost_free(g64_ihost *h) {
    int i;
    if (!h)
        return;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        free_instance(h, i);
    free(h);
}

static void send_notes(g64_ihost *h);
static void resend_after_load(const g64_ihost *h, inst *in);
void g64_ihost_tick(g64_ihost *h) {
    int i, p;
    h->clock++;
    h->exit_count = 0;
    send_notes(h);
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (h->inst[i].used) {
            forgeDone = -1;
            rb_host_tick(h->inst[i].host);
        }
    /* The progress of every exit of this frame first: an exit to the hub then goes to the newest stage, even when the
       exit that made it comes later in the list. */
    for (i = 0; i < h->exit_count; i++)
        if (valid_exit(h, &h->exits[i]))
            merge_progress(h, &h->exits[i].r.save);
    for (i = 0; i < h->exit_count; i++) {
        int moved = valid_exit(h, &h->exits[i]);
        if (moved) {
            count_win(h, &h->exits[i]);
            note_done(h, &h->exits[i]);
        }
        take_exit(h, &h->exits[i]);
        /* Non-stop with EACH PLAYER FINISHES: only the exit's own player moves. */
        if (moved && packScriptSize > 0 && !nonstop_alone(h))
            bring_along(h, &h->exits[i]);
    }
    for (p = 0; p < h->players; p++) {
        int t;
        if (!h->back[p].wait)
            continue;
        /* The hub's newest stage, as it is now. The way out of the cave keeps its stage while friends are in it. */
        if (h->back[p].keep && find_instance(h, h->back[p].level, 0) < 0)
            h->back[p].keep = 0;
        if (h->back[p].world == 0 && h->back[p].level <= HUB8 && !h->back[p].keep && !h->back[p].exact)
            h->back[p].level = newest_hub(h);
        t = find_instance(h, h->back[p].level, h->back[p].world);
        /* They wait only for the instance they left. If it has ended, another one of the level is new to them. */
        if (t >= 0 && h->inst[t].id == h->back[p].id && rb_host_confirmed(h->inst[t].host) <= h->back[p].frame)
            continue;
        if (h->where[p] >= 0 ||
            enter(h, p, h->back[p].level, h->back[p].world, h->back[p].type, h->back[p].from) == 0)
            h->back[p].wait = 0;
        else
            h->back[p].id = -1;
    }
    /* Progress made in one instance goes to every other, at its next confirmed frame: the whole progress, so a newer
       event may replace one not yet confirmed. */
    for (i = 0; i < G64_MAX_INSTANCES; i++) {
        inst *in = &h->inst[i];
        uint8_t ev[RB_EVENT_MAX];
        uint32_t next;
        if (!in->used)
            continue;
        next = rb_host_confirmed(in->host);
        /* Practice's save or load at a frame (cheats.h): on its frame before anything else, or dropped once the
           frame has passed. Other cheat events wait behind it. */
        if (in->cheat_queue.count > 0 &&
            (in->cheat_queue.e[0].op == G64_CHEAT_SAVE_AT || in->cheat_queue.e[0].op == G64_CHEAT_LOAD_AT)) {
            uint32_t d = (in->cheat_queue.e[0].mask - next) & G64_PRACTICE_FRAME_MASK;
            g64_cheat_event done;
            if (d == 0 && !(in->event_frame == next + 1 && in->event_colors)) {
                g64_cheat_event e = in->cheat_queue.e[0];
                e.op = e.op == G64_CHEAT_SAVE_AT ? G64_CHEAT_SAVE_STATE : G64_CHEAT_LOAD_STATE;
                e.mask = 0;
                if (rb_host_set_event(in->host, ev, g64_write_cheat_event(ev, &e)) == 0) {
                    g64_cheat_queue_pop(&in->cheat_queue, &done);
                    if (e.op == G64_CHEAT_LOAD_STATE)
                        resend_after_load(h, in);
                    in->cheat_rest = 1;
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                    continue;
                }
            } else if (d == 0 || d > G64_PRACTICE_FRAME_MASK / 2) {
                g64_cheat_queue_pop(&in->cheat_queue, &done);
            }
        }
        if (!same_progress(&in->sent, &h->progress)) {
            /* The whole progress: it may replace a progress event that isn't confirmed yet, but not a colors
               event, which waits for a frame of its own. */
            if (in->event_frame == next + 1 && in->event_colors)
                continue;
            if (rb_host_set_event(in->host, ev, g64_write_progress_event(ev, &h->progress)) == 0) {
                in->sent = h->progress;
                in->event_frame = next + 1;
                in->event_colors = 0;
            }
            continue;
        }
        /* The session's world, then a player's new colors: one of them on a frame. */
        if (in->event_frame == next + 1)
            continue;
        if (in->world != session_world(h, 0)) {
            if (rb_host_set_event(in->host, ev, g64_write_world_event(ev, session_world(h, 0))) == 0) {
                in->world = session_world(h, 0);
                in->event_frame = next + 1;
                in->event_colors = 1;
            }
            continue;
        }
        for (p = 0; p < h->players; p++)
            if (in->colors[p][0] != h->colors[p][0] || in->colors[p][1] != h->colors[p][1]) {
                if (rb_host_set_event(in->host, ev,
                                      g64_write_colors_event(ev, p, h->colors[p][0], h->colors[p][1])) == 0) {
                    in->colors[p][0] = h->colors[p][0];
                    in->colors[p][1] = h->colors[p][1];
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                }
                break;
            }
        if (p < h->players)
            continue;
        /* Glod: a player's new pick, one on a frame. */
        for (p = 0; p < h->players && p < 16; p++)
            if (!g64_podpick_same(&in->pick[p], &h->pick[p])) {
                if (rb_host_set_event(in->host, ev, g64_write_podpick_event(ev, p, &h->pick[p])) == 0) {
                    in->pick[p] = h->pick[p];
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                }
                break;
            }
        if (p < h->players && p < 16)
            continue;
        /* The map scaler: an instance at another scale than the session's sends its players to the same level. Their
           new instance has the session's scale. A player whom the event missed (they had only just come) gets the next
           one, SCALE_RETRY frames later. */
        if (!same_scale(in->start.scale, h->scale) && next >= in->scale_next) {
            g64_scale_event e;
            unsigned players = 0;
            for (p = 0; p < h->players; p++)
                if (h->where[p] == i)
                    players |= 1u << p;
            if (players) {
                e.players = (uint16_t)players;
                e.level = (uint8_t)in->start.level;
                e.world = (uint8_t)in->start.world;
                memcpy(e.s, h->scale, sizeof e.s);
                if (rb_host_set_event(in->host, ev, g64_write_scale_event(ev, &e)) == 0) {
                    in->scale_next = next + SCALE_RETRY;
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                }
                continue;
            }
        }
        /* Practice's random number rule after a load: the session's rule goes back in. */
        if (in->rng_mode != h->rng_mode || in->rng_seed != h->rng_seed) {
            g64_cheat_event e = {G64_CHEAT_RNG, G64_RNG_RULE_ACTION, (uint8_t)h->rng_mode, 1, h->rng_seed, 0};
            if (rb_host_set_event(in->host, ev, g64_write_cheat_event(ev, &e)) == 0) {
                in->rng_mode = h->rng_mode;
                in->rng_seed = h->rng_seed;
                in->event_frame = next + 1;
                in->event_colors = 1;
            }
            continue;
        }
        /* The session's cheat state, then a cheat that waits: the oldest one goes on this frame. */
        if (in->cheats != h->cheats || in->cheats_open != h->cheats_open) {
            g64_cheat_event e = {G64_CHEAT_STATE, (uint8_t)h->cheats_open, 0, 0, h->cheats, 0};
            if (rb_host_set_event(in->host, ev, g64_write_cheat_event(ev, &e)) == 0) {
                in->cheats = h->cheats;
                in->cheats_open = h->cheats_open;
                in->event_frame = next + 1;
                in->event_colors = 1;
            }
            continue;
        }
        /* A cheat event takes every other frame at most: Forge edits and scripts' values keep their turn while
           cheat events wait. */
        if (in->cheat_queue.count > 0 && !in->cheat_rest && in->cheat_queue.e[0].op != G64_CHEAT_SAVE_AT &&
            in->cheat_queue.e[0].op != G64_CHEAT_LOAD_AT) {
            if (rb_host_set_event(in->host, ev, g64_write_cheat_event(ev, &in->cheat_queue.e[0])) == 0) {
                g64_cheat_event done;
                g64_cheat_queue_pop(&in->cheat_queue, &done);
                if (done.op == G64_CHEAT_LOAD_STATE)
                    resend_after_load(h, in);
                in->cheat_rest = 1;
                in->event_frame = next + 1;
                in->event_colors = 1;
            }
            continue;
        }
        in->cheat_rest = 0;
        {
            /* A Forge edit that waits: the one that came first goes on this frame. A progress event doesn't
               replace it. */
            g64_forge_edit edit;
            if (in->forge && g64_forge_host_next(in->forge, &edit)) {
                if (rb_host_set_event(in->host, ev, g64_write_forge_event(ev, &edit)) == 0) {
                    g64_forge_host_placed(in->forge, next);
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                }
                continue;
            }
        }
        {
            /* The host's custom options that the instance doesn't have yet: up to G64_EVENT_CUSTOM_MAX on a frame,
               from the option after the last one sent. */
            int opt[G64_EVENT_CUSTOM_MAX], val[G64_EVENT_CUSTOM_MAX], n = 0, k;
            for (k = 0; k < G64C_COUNT && n < G64_EVENT_CUSTOM_MAX; k++) {
                int o = (in->next_custom + k) % G64C_COUNT;
                if (in->custom[o] != h->custom[o]) {
                    opt[n] = o;
                    val[n++] = h->custom[o];
                }
            }
            if (n > 0) {
                if (rb_host_set_event(in->host, ev, g64_write_custom_event(ev, opt, val, n)) == 0) {
                    for (k = 0; k < n; k++)
                        in->custom[opt[k]] = (short)val[k];
                    in->next_custom = (opt[n - 1] + 1) % G64C_COUNT;
                    in->custom_sent = 1;
                    in->event_frame = next + 1;
                    in->event_colors = 1;
                }
                continue;
            }
        }
        /* A script's value that the instance doesn't have yet: one on a frame, the keys in turn. A key that changes
           often doesn't hold the others back. The event carries the value as it is now. */
        for (p = 0; p < G64_SCRIPT_KEYS; p++) {
            int k = (in->next_key + p) % G64_SCRIPT_KEYS;
            if (in->values[k] == h->values[k])
                continue;
            if (rb_host_set_event(in->host, ev, g64_write_script_event(ev, k, h->values[k])) == 0) {
                in->values[k] = h->values[k];
                in->next_key = (k + 1) % G64_SCRIPT_KEYS;
                in->event_frame = next + 1;
                in->event_colors = 1;
            }
            break;
        }
    }
    for (p = 0; p < h->players; p++) {
        move_state *m = &h->move[p];
        if (!m->active)
            continue;
        if (!h->inst[m->slot].used || h->where[p] != m->slot) {
            m->active = 0;
            continue;
        }
        if (!m->got_ack) {
            if ((h->clock + (uint32_t)p) % MOVE_RESEND == 0)
                send_move(h, p);
        } else if (m->acked < m->join) {
            send_log(h, p);
        } else {
            m->active = 0;
        }
    }
}

/* After practice's load the game holds what it had at the save: the session's progress, cheat state, world, colors
   and values as they were then. The host sends each of them again, as events on the next frames. */
static void resend_after_load(const g64_ihost *h, inst *in) {
    int p, k;
    in->sent.levels = ~h->progress.levels;
    in->cheats = ~h->cheats;
    in->world = -1;
    for (p = 0; p < h->players && p < 16; p++) {
        in->colors[p][0] = ~h->colors[p][0];
        in->pick[p].racer = 0xFE;
    }
    for (k = 0; k < G64_SCRIPT_KEYS; k++)
        in->values[k] = ~h->values[k];
    /* No option has this value: each one goes again. An instance that never had a custom event has its start's
       options in every saved state: nothing goes again. */
    if (in->custom_sent)
        for (k = 0; k < G64C_COUNT; k++)
            in->custom[k] = -32768;
    in->rng_mode = -1;
}

static void queue_cheat(inst *in, int from, uint8_t op, unsigned players, int a, int b) {
    g64_cheat_event e;
    if (!in->used || players == 0)
        return;
    e.op = op;
    e.players = (uint16_t)players;
    e.a = (uint8_t)a;
    e.b = (uint8_t)b;
    e.mask = 0;
    e.address = 0;
    g64_cheat_queue_push(&in->cheat_queue, from, &e);
}

/* The ops that practice's tools send: a host takes them only with practice on, and only for the sender. */
static int practice_op(int op) {
    return op == G64_CHEAT_RESTART || op == G64_CHEAT_SAVE_STATE || op == G64_CHEAT_LOAD_STATE ||
           op == G64_CHEAT_RNG || op == G64_CHEAT_PRACTICE || op == G64_CHEAT_SAVE_AT || op == G64_CHEAT_LOAD_AT ||
           op == G64_CHEAT_POKE;
}

/* The players of instance i whom a send to the level concerns. from is the player who asked, or -1 for a script. When
   the instance is that level's already, its players stay, but for a player who chose their own level for themselves: they
   leave and come to the level's start. The level is built again when nobody stays in it. In a mod the players stay
   together, and it starts again for all of them. The level editor's level keeps its edits: nobody leaves it for itself. */
static unsigned send_players(const g64_ihost *h, int from, int i, const g64_cheat_msg *m, int level, int world) {
    const inst *in = &h->inst[i];
    unsigned players = 0;
    int p, all = m->target == G64_CHEAT_EVERYONE;
    if (!in->used)
        return 0;
    if (in->start.level == level && in->start.world == world) {
        if (from < 0 || m->target != from || m->a == G64_CHEAT_HUB || h->where[from] != i || h->edit)
            return 0;
        all = packScriptSize > 0 && !nonstop_alone(h);
    }
    for (p = 0; p < h->players; p++)
        if (h->where[p] == i && (all || m->target == p))
            players |= 1u << p;
    return players;
}

/* Sends every player to a level, for a script's request (Glod's next race). No cheat is counted and no note goes
   out. Returns 0 while a game's queue has no room: nothing was sent. */
static int send_everyone(g64_ihost *h, int level) {
    g64_cheat_msg m;
    int world = g64_level_world(level), i, p;
    memset(&m, 0, sizeof m);
    m.op = G64_CHEAT_SEND;
    m.target = G64_CHEAT_EVERYONE;
    m.a = (uint8_t)level;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (send_players(h, -1, i, &m, level, world) && !g64_cheat_queue_room(&h->inst[i].cheat_queue, 0))
            return 0;
    /* A player who waits for an instance goes to this level when their turn comes. */
    for (p = 0; p < h->players; p++)
        if (h->back[p].wait) {
            h->back[p].level = level;
            h->back[p].world = world;
            h->back[p].keep = 0;
            h->back[p].exact = 1;
            h->back[p].id = -1;
        }
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        queue_cheat(&h->inst[i], 0, G64_CHEAT_SEND, send_players(h, -1, i, &m, level, world), level, world);
    return 1;
}

/* A cheat the host took: the count that a pack's script reads (G64_SCRIPT_CHEATS_KEY). Only with a script. Level
   select (G64_CHEAT_SEND) doesn't count. */
static void count_cheat(g64_ihost *h) {
    if (packScriptSize)
        h->values[G64_SCRIPT_CHEATS_KEY]++;
}

/* A cheat note for every player (cheats.h). A note just like the last one is dropped: Unlock all levels sends two
   cheats, and the chat shows one line. A full queue drops the oldest note. */
static void add_note(g64_ihost *h, g64_cheat_note n) {
    n.number = h->note_number;
    if (h->note_have && n.player == h->note_last.player && n.op == G64_CHEAT_SET && h->note_last.op == G64_CHEAT_SET &&
        n.a == G64_CHEAT_LEVELS_OPEN && h->note_last.a == G64_CHEAT_PORTALS && n.b == h->note_last.b &&
        n.target == h->note_last.target)
        return;
    h->note_last = n;
    h->note_have = 1;
    h->note_number++;
    if (h->note_count == NOTE_QUEUE) {
        memmove(h->notes, h->notes + 1, sizeof h->notes[0] * (NOTE_QUEUE - 1));
        memmove(h->note_sends, h->note_sends + 1, NOTE_QUEUE - 1);
        memmove(h->note_at, h->note_at + 1, sizeof h->note_at[0] * (NOTE_QUEUE - 1));
        h->note_count--;
    }
    h->notes[h->note_count] = n;
    h->note_sends[h->note_count] = G64_CHEAT_NOTE_SENDS;
    h->note_at[h->note_count] = h->clock;
    h->note_count++;
}

/* The note of a cheat request the host took. A player who sends only themselves to a level (the pause menu's Level
   select) and Cheats for everyone have none: the chat says those already. Practice's reset and savestates have
   none either. */
static void note_cheat(g64_ihost *h, int from, const g64_cheat_msg *m) {
    g64_cheat_note n;
    memset(&n, 0, sizeof n);
    n.player = (uint8_t)from;
    n.op = m->op;
    n.target = m->target;
    n.a = m->a;
    n.b = m->b;
    if (m->op == G64_CHEAT_OPEN || (m->op == G64_CHEAT_SEND && m->target == from) || practice_op(m->op))
        return;
    if (m->op == G64_CHEAT_SEND && m->a == G64_CHEAT_HUB)
        n.a = (uint8_t)newest_hub(h);
    add_note(h, n);
}

/* Sends the notes that are due to every player, the host's own too. */
static void send_notes(g64_ihost *h) {
    int i, p;
    for (i = 0; i < h->note_count; i++) {
        uint8_t d[G64_CHEAT_NOTE_SIZE];
        if ((int32_t)(h->clock - h->note_at[i]) < 0)
            continue;
        g64_write_cheat_note(d, &h->notes[i]);
        for (p = 0; p < h->players; p++)
            h->send(h->user, p, d, sizeof d);
        h->note_at[i] = h->clock + NOTE_GAP;
        if (--h->note_sends[i] == 0) {
            memmove(h->notes + i, h->notes + i + 1, sizeof h->notes[0] * (size_t)(h->note_count - i - 1));
            memmove(h->note_sends + i, h->note_sends + i + 1, (size_t)(h->note_count - i - 1));
            memmove(h->note_at + i, h->note_at + i + 1, sizeof h->note_at[0] * (size_t)(h->note_count - i - 1));
            h->note_count--;
            i--;
        }
    }
}

int g64_ihost_cheat(g64_ihost *h, int from, const g64_cheat_msg *m) {
    int slot, p, i;
    unsigned players;
    if (from < 0 || from >= h->players || !g64_cheat_allowed(from, h->cheats_open, m))
        return -1;
    /* Without cheats (g64_ihost_set_cheats), a player may still send themselves to a level: the pause menu's
       Level select. Nothing else is taken. */
    if (practice_op(m->op)) {
        /* Practice: for the sender alone, in the game they are in. A player who is between levels has none. */
        if (!h->practice || m->target != from)
            return -1;
        slot = h->where[from];
        if (slot < 0)
            return 0;
        if (!g64_cheat_queue_room(&h->inst[slot].cheat_queue, from))
            return 1;
        /* A reset is a send to the level: the player leaves the instance, which ends with nobody in it, and comes
           into a new one built from the start. */
        if (m->op == G64_CHEAT_RESTART)
            queue_cheat(&h->inst[slot], from, G64_CHEAT_SEND, 1u << from, h->inst[slot].start.level,
                        h->inst[slot].start.world);
        else if (m->op == G64_CHEAT_PRACTICE)
            queue_cheat(&h->inst[slot], from, m->op, 1u << from, m->a, m->b);
        else if (m->op == G64_CHEAT_POKE) {
            g64_cheat_queue *q = &h->inst[slot].cheat_queue;
            queue_cheat(&h->inst[slot], from, m->op, 1u << from, m->a, m->b);
            if (q->count > 0) {
                q->e[q->count - 1].mask = m->value;
                q->e[q->count - 1].address = m->address;
            }
        }
        else if (m->op == G64_CHEAT_SAVE_AT || m->op == G64_CHEAT_LOAD_AT) {
            g64_cheat_queue *q = &h->inst[slot].cheat_queue;
            queue_cheat(&h->inst[slot], from, m->op, 1u << from, m->a & 15, 0);
            if (q->count > 0)
                q->e[q->count - 1].mask = (uint32_t)(m->a >> 4) << 8 | m->b;
        } else
            queue_cheat(&h->inst[slot], from, m->op, 1u << from, m->a, 0);
        /* A load goes back in time: a script that marks a run with cheats (Non-stop) counts it. */
        if (m->op == G64_CHEAT_LOAD_STATE || m->op == G64_CHEAT_LOAD_AT)
            count_cheat(h);
        return 0;
    }
    if (h->no_cheats && !(m->op == G64_CHEAT_SEND && m->target == from))
        return -1;
    if (m->target != G64_CHEAT_EVERYONE && m->target >= h->players)
        return -1;
    switch (m->op) {
    case G64_CHEAT_OPEN:
        h->cheats_open = m->a != 0;
        return 0;
    case G64_CHEAT_SEND: {
        int level = m->a == G64_CHEAT_HUB ? newest_hub(h) : m->a, world = g64_level_world(level);
        if (level < 0 || level >= G64_CHEAT_LEVELS)
            return -1;
        /* Every game it concerns must have room for the event: all of the request happens, or none of it yet. */
        for (i = 0; i < G64_MAX_INSTANCES; i++)
            if (send_players(h, from, i, m, level, world) && !g64_cheat_queue_room(&h->inst[i].cheat_queue, from))
                return 1;
        for (p = 0; p < h->players; p++) {
            if (m->target != G64_CHEAT_EVERYONE && m->target != p)
                continue;
            /* A player who waits for an instance goes to this level when their turn comes. */
            if (h->back[p].wait) {
                h->back[p].level = level;
                h->back[p].world = world;
                h->back[p].keep = 0;
                h->back[p].exact = 1;
                h->back[p].id = -1;
            }
        }
        /* One event for each game: its players who are to go (send_players). */
        for (i = 0; i < G64_MAX_INSTANCES; i++)
            queue_cheat(&h->inst[i], from, G64_CHEAT_SEND, send_players(h, from, i, m, level, world), level, world);
        return 0;
    }
    case G64_CHEAT_SET:
        if (m->a != G64_CHEAT_ALL_OFF && ((G64_CHEAT_HELD >> m->a) & 1)) {
            /* A cheat of the session: every game gets the new state at its next frame (g64_ihost_tick). */
            h->cheats = m->b ? h->cheats | 1u << m->a : h->cheats & ~(1u << m->a);
            if (m->b)
                count_cheat(h);
            return 0;
        }
        /* fall through */
    case G64_CHEAT_HEALTH:
    case G64_CHEAT_CHECKPOINT:
        /* For the game the target is in: the sender's own for everyone. */
        slot = h->where[m->target == G64_CHEAT_EVERYONE ? from : m->target];
        if (slot >= 0 && !g64_cheat_queue_room(&h->inst[slot].cheat_queue, from))
            return 1;
        /* ALL CHEATS OFF! also ends the cheats of the session. */
        if (m->op == G64_CHEAT_SET && m->a == G64_CHEAT_ALL_OFF)
            h->cheats = 0;
        else if (m->op != G64_CHEAT_SET || m->b)
            count_cheat(h);
        if (slot < 0)
            return 0;
        players = m->target == G64_CHEAT_EVERYONE ? 0xFFFFu : 1u << m->target;
        queue_cheat(&h->inst[slot], from, m->op, players, m->a, m->b);
        return 0;
    default:
        return -1;
    }
}

int g64_ihost_scale(g64_ihost *h, int from, const uint16_t s[3]) {
    uint16_t want[3];
    int k;
    /* The rule of the cheats. The level editor's Forge works on the level as its file has it: no scale there. */
    if (h->no_cheats || h->edit || from < 0 || from >= h->players || !g64_scale_allowed(from, h->cheats_open))
        return G64_SCALE_REFUSED;
    for (k = 0; k < 3; k++)
        want[k] = g64_scale_clamp(s[k]);
    if (same_scale(want, h->scale))
        return G64_SCALE_SAME;
    memcpy(h->scale, want, sizeof h->scale);
    /* Every instance restarts at its next free frame (g64_ihost_tick). */
    for (k = 0; k < G64_MAX_INSTANCES; k++)
        h->inst[k].scale_next = 0;
    return G64_SCALE_DONE;
}

void g64_ihost_scale_get(const g64_ihost *h, uint16_t out[3]) { memcpy(out, h->scale, sizeof h->scale); }

unsigned g64_ihost_cheats(const g64_ihost *h) { return h->cheats; }
void g64_ihost_set_edit(g64_ihost *h, int on) { h->edit = on != 0; }
int g64_ihost_edit(const g64_ihost *h) { return h->edit; }
void g64_ihost_set_cheats(g64_ihost *h, int on) { h->no_cheats = !on; }
void g64_ihost_set_practice(g64_ihost *h, int on) { h->practice = on != 0; }
int g64_ihost_practice_finish(const g64_ihost *h, int *instance, int *level, int *frames) {
    *instance = h->finish_instance;
    *level = h->finish_level;
    *frames = h->finish_frames;
    return h->finishes;
}
int g64_ihost_practice_rng(const g64_ihost *h, unsigned *seed) {
    *seed = h->rng_seed;
    return h->rng_mode;
}

void g64_ihost_set_custom(g64_ihost *h, const short *values) {
    int i;
    for (i = 0; i < G64C_COUNT; i++)
        h->custom[i] = (short)(values ? g64_custom_clamp(i, values[i]) : g64CustomDefs[i].def);
}
void g64_ihost_custom(const g64_ihost *h, short *out) { memcpy(out, h->custom, sizeof h->custom); }

void g64_ihost_set_script_option(g64_ihost *h, int script, int n, int value) {
    if (script < 0 || script >= G64_SCRIPTS_MAX || n < 0 || n >= G64_SCRIPT_OPTIONS ||
        value < -G64_OPTION_VALUE_MAX || value > G64_OPTION_VALUE_MAX)
        return;
    h->values[G64_SCRIPT_BASE(script) + G64_SCRIPT_OWN_KEYS + n] = (uint32_t)(value + 1);
}
void g64_ihost_set_option(g64_ihost *h, int n, int value) { g64_ihost_set_script_option(h, 0, n, value); }
const g64_progress *g64_ihost_progress(const g64_ihost *h) { return &h->progress; }
int g64_ihost_cheats_open(const g64_ihost *h) { return h->cheats_open; }

int g64_ihost_receive(g64_ihost *h, int from, const uint8_t *data, size_t len) {
    int s;
    /* A player who is in the session and in no instance asks for one. */
    if (data && len == G64_READY_SIZE && data[0] == G64_IMSG_READY && from >= 0 && from < h->players) {
        if (h->where[from] < 0 && !h->back[from].wait)
            g64_ihost_add(h, from);
        return 0;
    }
    if (!data || len < 2 || from < 0 || from >= h->players)
        return -1;
    switch (data[0]) {
    case G64_IMSG_RB:
        s = h->where[from];
        /* A message for an instance the player has left (they were moved) is old: it is dropped. */
        if (s < 0 || h->inst[s].id != data[1])
            return 0;
        return rb_host_receive(h->inst[s].host, from, data + 2, len - 2);
    case G64_IMSG_FORGE: {
        g64_forge_msg m;
        g64_forge_reply reply;
        uint8_t d[G64_FORGE_ACK_SIZE];
        inst *in;
        if (g64_parse_forge(data, len, &m) != 0)
            return -1;
        s = h->where[from];
        /* An edit for an instance the player has left is old: it is dropped. */
        if (s < 0 || h->inst[s].id != m.instance)
            return 0;
        in = &h->inst[s];
        /* Only the level editor's game has edit mode: elsewhere every edit, the enter too, is refused here, and
           nothing of it reaches a game. */
        if (!h->edit) {
            g64_forge_ack a;
            memset(&a, 0, sizeof a);
            a.instance = m.instance;
            a.seq = m.seq;
            a.result = G64_FORGE_REFUSED;
            h->send(h->user, from, d, g64_write_forge_ack(d, &a));
            return 0;
        }
        if (!in->forge)
            in->forge = g64_forge_host_new(in->id);
        if (in->forge && g64_forge_host_receive(in->forge, from, &m, &reply))
            h->send(h->user, reply.to, d, g64_write_forge_ack(d, &reply.ack));
        return 0;
    }
    case G64_IMSG_CHEAT: {
        g64_cheat_msg m;
        uint8_t d[G64_CHEAT_ACK_SIZE];
        if (g64_parse_cheat(data, len, &m) != 0)
            return -1;
        /* The sender is the player the session says it is: from. The request is taken once. One that isn't allowed
           is acknowledged too, and does nothing. One that finds no room in a game's queue is not acknowledged: the
           player's program sends it again. */
        if (m.number != h->cheat_last[from]) {
            int r = g64_ihost_cheat(h, from, &m);
            if (r == 1)
                return 0;
            if (r == 0)
                note_cheat(h, from, &m);
            h->cheat_last[from] = m.number;
        }
        h->send(h->user, from, d, g64_write_cheat_ack(d, m.number));
        return 0;
    }
    case G64_IMSG_SCALE: {
        g64_scale_msg m;
        uint8_t d[G64_SCALE_ACK_SIZE];
        if (g64_parse_scale(data, len, &m) != 0)
            return -1;
        /* The sender is the player the session says it is: from. The request is taken once, and a resent one gets
           the same answer. */
        if (m.number != h->scale_last[from]) {
            h->scale_answer[from] = (uint8_t)g64_ihost_scale(h, from, m.s);
            h->scale_last[from] = m.number;
            /* A new scale: every player's chat says who chose it. */
            if (h->scale_answer[from] == G64_SCALE_DONE) {
                g64_cheat_note n;
                memset(&n, 0, sizeof n);
                n.player = (uint8_t)from;
                n.op = G64_CHEAT_NOTE_SCALE;
                n.target = G64_CHEAT_EVERYONE;
                n.x = h->scale[0], n.y = h->scale[1], n.z = h->scale[2];
                add_note(h, n);
            }
        }
        h->send(h->user, from, d, g64_write_scale_ack(d, m.number, h->scale_answer[from]));
        return 0;
    }
    case G64_IMSG_PODPICK: {
        g64_podpick_msg m;
        uint8_t d[G64_PODPICK_ACK_SIZE];
        if (g64_parse_podpick(data, len, &m) != 0 || from >= 16)
            return -1;
        /* The sender is the player the session says it is: from. A pick is taken once, and a resent one gets the
           same answer. A pick with a value the host can't use becomes the stock pick. */
        if (m.number != h->pick_last[from]) {
            h->pick_answer[from] = (uint8_t)g64_podpick_check(&m.pick);
            h->pick[from] = m.pick;
            h->pick_last[from] = m.number;
        }
        h->send(h->user, from, d, g64_write_podpick_ack(d, m.number, h->pick_answer[from]));
        return 0;
    }
    case G64_IMSG_LOGACK: {
        uint8_t id;
        uint32_t join, have;
        move_state *m = &h->move[from];
        if (g64_parse_logack(data, len, &id, &join, &have) != 0)
            return -1;
        if (m->active && id == m->id && join == m->join) {
            m->got_ack = 1;
            if (have > m->acked)
                m->acked = have;
        }
        return 0;
    }
    default:
        return -1;
    }
}

void g64_ihost_drop(g64_ihost *h, int p) {
    if (p >= 0 && p < h->players) {
        h->back[p].wait = 0;
        h->move[p].active = 0;
        h->caveFrom[p] = -1;
        h->cheat_last[p] = 0;
        h->scale_last[p] = 0;
        h->pick_last[p] = 0;
        if (p < 16)
            g64_podpick_none(&h->pick[p]);
        leave_instance(h, p);
    }
}

void g64_ihost_on_move(g64_ihost *h, g64_move_fn fn, void *user) {
    h->on_move = fn;
    h->move_user = user;
}

void g64_ihost_on_final(g64_ihost *h, g64_final_fn fn, void *user) {
    h->on_final = fn;
    h->final_user = user;
}

int g64_ihost_instances(const g64_ihost *h) {
    int i, n = 0;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        n += h->inst[i].used;
    return n;
}

int g64_ihost_world(const g64_ihost *h) { return session_world(h, 0); }

int g64_ihost_level_of(const g64_ihost *h, int p) {
    if (p < 0 || p >= h->players || h->where[p] < 0)
        return -1;
    return h->inst[h->where[p]].start.level;
}

uint32_t g64_ihost_hash_matches(const g64_ihost *h) {
    uint32_t n = h->matches;
    int i;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (h->inst[i].used)
            n += rb_host_hash_matches(h->inst[i].host);
    return n;
}

uint32_t g64_ihost_hash_mismatches(const g64_ihost *h) {
    uint32_t n = h->mismatches;
    int i;
    for (i = 0; i < G64_MAX_INSTANCES; i++)
        if (h->inst[i].used)
            n += rb_host_hash_mismatches(h->inst[i].host);
    return n;
}

/* ---- The player */

/* The cheat requests one player may have on the way, and the steps between two sends of one. */
#define CHEAT_REQUESTS 16
#define CHEAT_RESEND 5

struct g64_iclient {
    Engine *e;
    const void *boot;
    const rb_game_ops *ops;
    int players, me, window, input_delay;
    uint32_t deadline;
    g64_isend_fn send;
    void *user;
    uint8_t id;
    int level;
    rb_engine_game *game;
    rb_client *rb;
    int moving;
    uint32_t asked;
    g64_move mv;
    rb_input *log;
    rb_event *log_event;
    uint32_t have;
    uint32_t desyncs;
    uint64_t rollback_frames;
    g64_final_fn on_final;
    void *final_user;
    g64_forge_ack_fn on_forge_ack;
    void *forge_user;
    /* The cheat requests that the host hasn't acknowledged yet, the oldest first, the number of the last one made,
       and the steps since the oldest was sent. */
    g64_cheat_msg cheat_queue[CHEAT_REQUESTS];
    int cheat_count;
    uint8_t cheat_number;
    uint32_t cheat_wait;
    /* The map scaler's request that waits for the host's answer (scale_waiting), the steps since it was sent, and the
       last answer that wasn't read yet, or -1. */
    g64_scale_msg scale_req;
    int scale_waiting;
    uint32_t scale_wait;
    int scale_result;
    /* Glod: the pick that waits for the host's answer (pick_waiting), the steps since it was sent, and the last
       answer, or -1 before one. */
    g64_podpick_msg pick_req;
    int pick_waiting;
    uint32_t pick_wait;
    int pick_result;
    /* The cheat notes that came and weren't taken yet (g64_iclient_take_note), and the numbers had: a bit for each.
       A number's bit is cleared when the number 128 ahead of it comes. */
    g64_cheat_note notes[8];
    int note_count;
    uint8_t note_seen[32];
};

int g64_iclient_take_note(g64_iclient *c, g64_cheat_note *out) {
    if (!c || c->note_count == 0)
        return -1;
    *out = c->notes[0];
    c->note_count--;
    memmove(c->notes, c->notes + 1, sizeof c->notes[0] * (size_t)c->note_count);
    return 0;
}

int g64_iclient_scale(g64_iclient *c, const uint16_t s[3]) {
    int k;
    c->scale_req.number = (uint8_t)(c->scale_req.number >= 255 ? 1 : c->scale_req.number + 1);
    for (k = 0; k < 3; k++)
        c->scale_req.s[k] = g64_scale_clamp(s[k]);
    c->scale_waiting = 1;
    c->scale_wait = 0;
    return 0;
}

int g64_iclient_scale_result(g64_iclient *c) {
    int r = c->scale_result;
    c->scale_result = -1;
    return r;
}

int g64_iclient_podpick(g64_iclient *c, const g64_podpick *pick) {
    c->pick_req.number = (uint8_t)(c->pick_req.number >= 255 ? 1 : c->pick_req.number + 1);
    c->pick_req.pick = *pick;
    c->pick_waiting = 1;
    c->pick_wait = 0;
    return 0;
}

int g64_iclient_podpick_result(const g64_iclient *c) { return c->pick_result; }

/* Sends the pick, now and every CHEAT_RESEND steps until the host's answer comes. */
static void send_podpick(g64_iclient *c) {
    uint8_t d[G64_PODPICK_MSG_SIZE];
    if (c->pick_waiting && c->pick_wait++ % CHEAT_RESEND == 0)
        c->send(c->user, 0, d, g64_write_podpick(d, &c->pick_req));
}

/* Sends the scale request, now and every CHEAT_RESEND steps until the host's answer comes. */
static void send_scale(g64_iclient *c) {
    uint8_t d[G64_SCALE_MSG_SIZE];
    if (c->scale_waiting && c->scale_wait++ % CHEAT_RESEND == 0)
        c->send(c->user, 0, d, g64_write_scale(d, &c->scale_req));
}

static int client_request(g64_iclient *c, int op, int target, int a, int b, uint32_t address, uint32_t value) {
    g64_cheat_msg m, check;
    uint8_t d[G64_CHEAT_POKE_MSG_SIZE];
    if (c->cheat_count >= CHEAT_REQUESTS)
        return -1;
    m.number = (uint8_t)(c->cheat_number == 255 ? 1 : c->cheat_number + 1);
    m.op = (uint8_t)op;
    m.target = (uint8_t)(target < 0 ? G64_CHEAT_EVERYONE : target);
    m.a = (uint8_t)a;
    m.b = (uint8_t)b;
    m.address = address;
    m.value = value;
    if (target >= c->players || g64_parse_cheat(d, g64_write_cheat(d, &m), &check) != 0)
        return -1;
    c->cheat_number = m.number;
    if (c->cheat_count == 0)
        c->cheat_wait = 0;
    c->cheat_queue[c->cheat_count++] = m;
    return 0;
}

int g64_iclient_cheat(g64_iclient *c, int op, int target, int a, int b) {
    if (op == G64_CHEAT_POKE)
        return -1;
    return client_request(c, op, target, a, b, 0, 0);
}

int g64_iclient_poke(g64_iclient *c, int target, int a, int b, uint32_t address, uint32_t value) {
    g64_cheat_msg *last = c->cheat_count > 0 ? &c->cheat_queue[c->cheat_count - 1] : NULL;
    if (last && (c->cheat_count > 1 || c->cheat_wait == 0) && last->op == G64_CHEAT_POKE && last->target == target &&
        last->a == a && last->b == b && last->address == address && G64_POKE_MODE(a) == G64_POKE_WRITE &&
        g64_poke_ok(a, b, address, value)) {
        last->value = value;
        return 0;
    }
    return client_request(c, G64_CHEAT_POKE, target, a, b, address, value);
}

int g64_iclient_cheat_room(const g64_iclient *c) { return CHEAT_REQUESTS - c->cheat_count; }

int g64_iclient_cheat_busy(const g64_iclient *c) { return c->cheat_count > 0; }

int g64_iclient_cheat_waiting(const g64_iclient *c, int i, g64_cheat_msg *out) {
    if (i < 0 || i >= c->cheat_count)
        return -1;
    *out = c->cheat_queue[i];
    return 0;
}

/* Sends the oldest request, now and every CHEAT_RESEND steps until its acknowledgment comes. */
static void send_cheats(g64_iclient *c) {
    uint8_t d[G64_CHEAT_POKE_MSG_SIZE];
    if (c->cheat_count > 0 && c->cheat_wait++ % CHEAT_RESEND == 0)
        c->send(c->user, 0, d, g64_write_cheat(d, &c->cheat_queue[0]));
}

static void client_final(void *user, uint32_t frame, const void *state) {
    g64_iclient *c = user;
    if (c->on_final)
        c->on_final(c->final_user, c->id, frame, state);
}

static void client_rb_send(void *user, int to, const uint8_t *data, size_t len) {
    g64_iclient *c = user;
    uint8_t m[2 + RB_MAX_MESSAGE];
    (void)to;
    if (len > RB_MAX_MESSAGE)
        return;
    m[0] = G64_IMSG_RB;
    m[1] = c->id;
    memcpy(m + 2, data, len);
    c->send(c->user, 0, m, len + 2);
}

static void send_ack(g64_iclient *c) {
    uint8_t d[G64_LOGACK_SIZE];
    d[0] = G64_IMSG_LOGACK;
    d[1] = c->mv.instance;
    put32(d + 2, c->mv.join);
    put32(d + 6, c->have);
    c->send(c->user, 0, d, sizeof d);
}

static void drop_game(g64_iclient *c) {
    if (c->rb) {
        c->desyncs += rb_client_desyncs(c->rb);
        c->rollback_frames += rb_client_rollback_frames(c->rb);
        rb_client_free(c->rb);
        c->rb = NULL;
    }
    if (c->game) {
        rb_engine_game_free(c->game);
        c->game = NULL;
    }
}

/* The move's log is complete: build the instance, run its log, and start at the join frame. */
static int finish_move(g64_iclient *c) {
    start_record r;
    rb_input last[RB_MAX_PLAYERS];
    uint32_t f;
    int p;
    r.level = c->mv.level;
    r.world = c->mv.world;
    r.members = c->mv.members;
    r.progress = c->mv.progress;
    r.session_world = c->mv.session_world;
    memcpy(r.colors, c->mv.colors, sizeof r.colors);
    memcpy(r.values, c->mv.values, sizeof r.values);
    r.cheats = c->mv.cheats;
    r.cheats_open = c->mv.cheats_open;
    memcpy(r.scale, c->mv.scale, sizeof r.scale);
    r.clock = c->mv.clock;
    r.rng_mode = c->mv.rng_mode;
    r.rng_seed = c->mv.rng_seed;
    memcpy(r.custom, c->mv.custom, sizeof r.custom);
    c->game = build(c->boot, &r);
    if (!c->game)
        return -1;
    for (f = 0; f < c->mv.join; f++) {
        const rb_event *e = &c->log_event[f];
        if (e->len && c->ops->event)
            c->ops->event(c->game, e->data, e->len);
        c->ops->step(c->game, c->log + (size_t)f * (size_t)c->players, c->players);
    }
    if (c->mv.join > 0) {
        memcpy(last, c->log + (size_t)(c->mv.join - 1) * (size_t)c->players, sizeof(rb_input) * (size_t)c->players);
    } else {
        memset(last, 0, sizeof last);
        for (p = 0; p < c->players; p++)
            last[p].present = (uint8_t)((r.members >> p) & 1);
    }
    c->rb = rb_client_new_at(c->ops, c->game, c->players, c->me, c->window, c->mv.join, last, client_rb_send,
                             client_final, c);
    if (!c->rb)
        return -1;
    rb_client_set_input_delay(c->rb, c->input_delay);
    c->id = c->mv.instance;
    c->level = c->mv.level;
    c->moving = 0;
    free(c->log);
    free(c->log_event);
    c->log = NULL;
    c->log_event = NULL;
    return 0;
}

g64_iclient *g64_iclient_new(Engine *e, const void *boot, int players, int me, int level, int window,
                             uint32_t deadline, g64_isend_fn send, void *user) {
    return g64_iclient_new_with(e, boot, players, all_players(players), NULL, me, level, window, deadline, send, user);
}

g64_iclient *g64_iclient_new_with(Engine *e, const void *boot, int players, unsigned members,
                                  const uint32_t colors[16][2], int me, int level, int window, uint32_t deadline,
                                  g64_isend_fn send, void *user) {
    g64_iclient *c;
    start_record r;
    int p;
    if (!e || !boot || players < 1 || players > RB_MAX_PLAYERS || me < 0 || me >= players || level < 0 ||
        level >= G64_NUM_LEVELS || !send || (members & ~all_players(players)) != 0)
        return NULL;
    c = calloc(1, sizeof *c);
    if (!c)
        return NULL;
    c->e = e;
    c->boot = boot;
    c->ops = rb_engine_ops(e);
    rb_engine_set_event_fn(apply_event);
    c->players = players;
    c->me = me;
    c->window = window;
    c->deadline = deadline;
    c->send = send;
    c->user = user;
    c->level = level;
    c->scale_result = -1;
    c->pick_result = -1;
    /* A player who isn't there at the start has no game yet: they ask the host for one (g64_iclient_step). */
    if (!(members & (1u << me)))
        return c;
    memset(&r, 0, sizeof r);
    r.level = level;
    r.world = r.session_world = g64_level_world(level);
    first_progress(level, &r.progress);
    r.members = members;
    /* A session starts with no cheats, at the normal scale, with the host's custom options of the start. */
    r.scale[0] = r.scale[1] = r.scale[2] = G64_SCALE_ONE;
    memcpy(r.custom, custom_rule(), sizeof r.custom);
    for (p = 0; p < 16; p++) {
        r.colors[p][0] = colors ? colors[p][0] : g64PlayerColor[p][0];
        r.colors[p][1] = colors ? colors[p][1] : g64PlayerColor[p][1];
    }
    c->game = build(boot, &r);
    if (c->game) {
        rb_input first[RB_MAX_PLAYERS];
        memset(first, 0, sizeof first);
        for (p = 0; p < players; p++)
            first[p].present = (uint8_t)((members >> p) & 1);
        c->rb = rb_client_new_at(c->ops, c->game, players, me, window, 0, first, client_rb_send, client_final, c);
    }
    if (!c->rb) {
        drop_game(c);
        free(c);
        return NULL;
    }
    return c;
}

void g64_iclient_free(g64_iclient *c) {
    if (!c)
        return;
    drop_game(c);
    free(c->log);
    free(c->log_event);
    free(c);
}

int g64_iclient_receive(g64_iclient *c, const uint8_t *data, size_t len) {
    if (!data || len < 2)
        return -1;
    switch (data[0]) {
    case G64_IMSG_RB:
        if (c->moving || !c->rb || data[1] != c->id)
            return 0;
        return rb_client_receive(c->rb, data + 2, len - 2);
    case G64_IMSG_CHEATACK: {
        uint8_t number;
        if (g64_parse_cheat_ack(data, len, &number) != 0)
            return -1;
        if (c->cheat_count > 0 && c->cheat_queue[0].number == number) {
            c->cheat_count--;
            memmove(c->cheat_queue, c->cheat_queue + 1, sizeof c->cheat_queue[0] * (size_t)c->cheat_count);
            c->cheat_wait = 0;
        }
        return 0;
    }
    case G64_IMSG_CHEATNOTE: {
        g64_cheat_note n;
        uint8_t later;
        if (g64_parse_cheat_note(data, len, &n) != 0)
            return -1;
        if (c->note_seen[n.number >> 3] & (1u << (n.number & 7)))
            return 0;
        c->note_seen[n.number >> 3] |= (uint8_t)(1u << (n.number & 7));
        later = (uint8_t)(n.number + 128);
        c->note_seen[later >> 3] &= (uint8_t)~(1u << (later & 7));
        if (c->note_count == 8) {
            memmove(c->notes, c->notes + 1, sizeof c->notes[0] * 7);
            c->note_count--;
        }
        c->notes[c->note_count++] = n;
        return 0;
    }
    case G64_IMSG_PODPICKACK: {
        uint8_t number, result;
        if (g64_parse_podpick_ack(data, len, &number, &result) != 0)
            return -1;
        if (c->pick_waiting && c->pick_req.number == number) {
            c->pick_waiting = 0;
            c->pick_result = result;
        }
        return 0;
    }
    case G64_IMSG_SCALEACK: {
        uint8_t number, result;
        if (g64_parse_scale_ack(data, len, &number, &result) != 0)
            return -1;
        if (c->scale_waiting && c->scale_req.number == number) {
            c->scale_waiting = 0;
            c->scale_result = result;
        }
        return 0;
    }
    case G64_IMSG_FORGEACK: {
        g64_forge_ack a;
        if (g64_parse_forge_ack(data, len, &a) != 0)
            return -1;
        if (!c->moving && c->rb && a.instance == c->id && c->on_forge_ack)
            c->on_forge_ack(c->forge_user, &a);
        return 0;
    }
    case G64_IMSG_MOVE: {
        g64_move mv;
        if (g64_parse_move(data, len, &mv) != 0 || mv.players != c->players)
            return -1;
        if (c->moving && mv.instance == c->mv.instance && mv.join == c->mv.join) {
            send_ack(c); /* the host didn't get the ack */
            return 0;
        }
        if (!c->moving && c->rb && mv.instance == c->id && mv.join == c->mv.join) {
            send_ack(c); /* a resent move that was already done: the host didn't get the last ack */
            return 0;
        }
        drop_game(c);
        free(c->log);
        free(c->log_event);
        c->log = NULL;
        c->log_event = NULL;
        c->mv = mv;
        c->have = 0;
        c->moving = 1;
        if (mv.join > 0) {
            c->log = calloc((size_t)mv.join * (size_t)c->players, sizeof(rb_input));
            c->log_event = calloc((size_t)mv.join, sizeof(rb_event));
            if (!c->log || !c->log_event) {
                /* No room for the log: the move isn't taken. The host sends it again. */
                free(c->log);
                free(c->log_event);
                c->log = NULL;
                c->log_event = NULL;
                c->moving = 0;
                return -1;
            }
        }
        send_ack(c);
        if (mv.join == 0)
            return finish_move(c);
        return 0;
    }
    case G64_IMSG_LOG: {
        g64_log_chunk ch;
        uint32_t i;
        if (g64_parse_log(data, len, &ch) != 0 || ch.players != c->players)
            return -1;
        if (!c->moving || ch.instance != c->mv.instance)
            return 0;
        if (ch.first == c->have) {
            for (i = 0; i < ch.count && c->have < c->mv.join; i++, c->have++) {
                g64_log_frame(&ch, (int)i, c->log + (size_t)c->have * (size_t)c->players);
                c->log_event[c->have] = ch.events[i];
            }
        }
        send_ack(c);
        if (c->have == c->mv.join)
            return finish_move(c);
        return 0;
    }
    default:
        return -1;
    }
}

/* Extra frames a player runs in one step while it's behind the host's clock (after it joined a running instance). */
#define CATCH_UP 8

int g64_iclient_step(g64_iclient *c, rb_input local) {
    int n;
    send_cheats(c);
    send_scale(c);
    send_podpick(c);
    if (!c->moving && !c->rb) {
        /* In the session and in no instance: ask the host for one, a few times a second, until its move comes. */
        if (c->asked++ % 8 == 0) {
            uint8_t m[G64_READY_SIZE] = {G64_IMSG_READY, 0};
            c->send(c->user, 0, m, sizeof m);
        }
        return 0;
    }
    if (c->moving || !c->rb)
        return 0;
    if (!rb_client_step(c->rb, local)) {
        rb_client_idle(c->rb);
        return 0;
    }
    /* A player behind the host's clock (after it joined a running instance) runs more frames now, with the same input,
       up to the frame the client aims for (rb_client_target). */
    for (n = 0; n < CATCH_UP && rb_client_frame(c->rb) < rb_client_target(c->rb); n++)
        if (!rb_client_step(c->rb, local))
            break;
    return 1;
}

int g64_iclient_set_input_delay(g64_iclient *c, int frames) {
    if (c->rb && rb_client_set_input_delay(c->rb, frames) != 0)
        return -1;
    c->input_delay = frames;
    return 0;
}

void g64_iclient_on_final(g64_iclient *c, g64_final_fn fn, void *user) {
    c->on_final = fn;
    c->final_user = user;
}

void g64_iclient_on_forge_ack(g64_iclient *c, g64_forge_ack_fn fn, void *user) {
    c->on_forge_ack = fn;
    c->forge_user = user;
}

int g64_iclient_forge_send(g64_iclient *c, const uint8_t *data, size_t len) {
    g64_forge_msg m;
    if (c->moving || !c->rb || g64_parse_forge(data, len, &m) != 0 || m.instance != c->id)
        return -1;
    c->send(c->user, 0, data, len);
    return 0;
}

int g64_iclient_instance(const g64_iclient *c) { return c->id; }
int g64_iclient_moving(const g64_iclient *c) { return c->moving; }
rb_engine_game *g64_iclient_game(g64_iclient *c) { return c->moving ? NULL : c->game; }
int g64_iclient_level(const g64_iclient *c) { return c->level; }
uint32_t g64_iclient_frame(const g64_iclient *c) { return c->rb ? rb_client_frame(c->rb) : 0; }
uint32_t g64_iclient_confirmed(const g64_iclient *c) { return c->rb ? rb_client_confirmed(c->rb) : 0; }
uint32_t g64_iclient_desyncs(const g64_iclient *c) { return c->desyncs + (c->rb ? rb_client_desyncs(c->rb) : 0); }
uint64_t g64_iclient_rollback_frames(const g64_iclient *c) {
    return c->rollback_frames + (c->rb ? rb_client_rollback_frames(c->rb) : 0);
}
