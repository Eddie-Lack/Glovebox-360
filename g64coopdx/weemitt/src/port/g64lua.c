/* g64coopdx: scripts. A Lua state for each of the game's scripts (up to 4, one for each pack of the session), on a
   block of memory that is part of the game's own data: a savestate holds the block, and a rollback takes the
   scripts back with the game. The block holds addresses, so its bytes differ between machines. The state hash that
   machines compare covers the game's memory (port_ram) and not this block; G64LuaHash gives a number that is the
   same on every machine for the same scripts and inputs, and the online game adds it to the hash it compares
   (src/rollback/engine_game.c)
   (docs/discovery/lua-trial.md in the repository around this copy of weemitt).

   This file is C, as Lua is, and is built with Lua's options (g64lua_conf.h). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "g64lua_conf.h"
#include "g64hud.h"
#include "../../third_party/lua/lua.h"
#include "../../third_party/lua/lauxlib.h"
#include "../../third_party/lua/lualib.h"

unsigned char g64LuaArena[G64_LUA_ARENA] __attribute__((aligned(16)));

/* The allocator: blocks with their size in front, a free list in the order of addresses, first fit. Its whole
   state is here and in the block. The same calls give the same places on every machine. */
typedef struct Block {
    size_t size;
    struct Block *next;
} Block;
#define HEAD 16
/* What happened inside the game's step since the script last ran (G64LuaEvent): the kind, the player (255 for
   none) and a value. The script hears of it at the start of the next frame. A step that makes more than EVENT_MAX
   events loses the later ones, the same on every machine. */
#define EVENT_MAX 64
/* What a script may ask to add to the session's values in one frame (game.add_session). */
#define REQUEST_MAX 8

/* A game runs up to G64_LUA_SCRIPTS scripts, one after another in the order of the session's packs, each with a
   state of its own: its own variables, its own part of the block, its own random numbers and events, and its own
   values of the session. Script 0 is the first pack's. */
#define G64_LUA_SCRIPTS 4
typedef struct Script {
    lua_State *state;
    /* Its part of the block: from base, cap bytes. The allocator's top and its free list are in that part. */
    size_t base, cap, top;
    Block *free;
    /* Bytes in use, and the allocations and frees so far. */
    unsigned int live, allocs, frees;
    /* The state of the script's random numbers (game.random), and the players the script has been told about
       (on_join, on_leave), one bit each. */
    unsigned long long random;
    unsigned int seen;
    unsigned char events[EVENT_MAX][3];
    unsigned int eventCount;
    /* What the script was last told about, for the events found by looking at the game at the start of a frame:
       started is 1 once on_start has run; enemyLive has a bit for each enemy that was alive; ball is each player's
       ball (255 before the player's first frame here); puzzle is the level's puzzle variables. */
    unsigned int started, enemyLive;
    unsigned char ball[16];
    int puzzle[100];
    /* What the script draws on the screens (game.hud_text, game.hud_box), in the order it made them. */
    G64HudItem hud[G64_HUD_MAX];
    unsigned int hudCount;
    /* The work left to the frame's hooks. */
    long long hookWork;
    /* What the script asked to add to the session's values in its last frame: its own key and the amount. */
    int requests[REQUEST_MAX][2];
    int requestCount;
    /* The first of its keys of the session's values: its own values and its pack's options (G64_SCRIPT_BASE). */
    int keyBase;
    /* For tests: the most work that one frame's call used since the script started, and the most that one frame's
       hooks used (G64LuaWorkPeak). */
    long long framePeak, hookPeak;
} Script;
/* The scripts, and how many the game has: the shares of the block and of the work are counted from it. All of it
   is part of the game's saved state. S is the script that runs now, or that the code below works on. */
static Script luaScripts[G64_LUA_SCRIPTS];
static int luaScriptCount;
static Script *S = &luaScripts[0];
/* The code below names the fields of the current script with these. A function that works on another script
   names its own S (lua_alloc). */
#define luaState (S->state)
#define arenaTop (S->top)
#define arenaFree (S->free)
#define luaLive (S->live)
#define luaAllocs (S->allocs)
#define luaFrees (S->frees)
#define luaRandom (S->random)
#define luaSeen (S->seen)
#define luaEvents (S->events)
#define luaEventCount (S->eventCount)
#define luaStarted (S->started)
#define luaEnemyLive (S->enemyLive)
#define luaBall (S->ball)
#define luaPuzzle (S->puzzle)
#define luaHud (S->hud)
#define luaHudCount (S->hudCount)
#define luaHookWork (S->hookWork)
#define luaRequests (S->requests)
#define luaRequestCount (S->requestCount)
#define luaFramePeak (S->framePeak)
#define luaHookPeak (S->hookPeak)
/* The hooks (G64LuaBefore). luaCalling is 1 while a script runs: a hook doesn't run for what a script itself does
   through a call. luaInHook is 1 while a hook runs: most of game's calls refuse to run then. */
static int luaCalling, luaInHook;
/* The session's values for scripts: SESSION_KEYS whole numbers of 32 bits that every level's script reads, and that
   last from level to level. luaSession is this game's copy. A script doesn't write it: it asks for an amount to be
   added (luaRequests, the key and the amount), the host adds it to the session's value, and the new value comes
   back to every game of the session as a session event at a frame (G64LuaSetSession). startSession is what a game
   starts with: the client sets it the same on every machine before the game is built, and nothing resets it.
   The script's own values are the first OWN_KEYS. The next OPTION_KEYS are the pack's options, which the host sets
   (game.option): option n is OWN_KEYS + n, as its value plus 1, and 0 while it isn't set. The last 16, from
   PLAYER_KEYS, hold a value for each player that only the host sets (Non-stop's finishes): a script reads them with
   game.session and can't ask to add to them. Those 48 are the first script's. Each later script has 32 more of
   its own, from key 48: its own values, then its pack's options. A script names its keys as the first does, 0 to
   47, and the players' values are the same for all. The numbers are src/client/imsg.h's. */
#define OWN_KEYS 16
#define OPTION_KEYS 16
#define PLAYER_KEYS (OWN_KEYS + OPTION_KEYS)
#define FIRST_KEYS (PLAYER_KEYS + 16)
#define SESSION_KEYS (FIRST_KEYS + (G64_LUA_SCRIPTS - 1) * PLAYER_KEYS)
static unsigned int luaSession[SESSION_KEYS];
static unsigned int startSession[SESSION_KEYS];
/* 1 while the script's text runs for the first time. A request made then would never reach the host, which reads
   requests after a frame's step. */
static int luaLoading;
#define SHOW_TEXT 60
#define SHOW_FRAMES_MAX 1200
/* The line of text that each script shows to each player (game.show), and the frame at which it goes away. It's
   part of the game's saved state: after a rollback the screen shows what the script of the corrected frames set. A
   script's text never takes the place of another script's: the lines stand under each other, in the scripts' order. */
static char luaShown[G64_LUA_SCRIPTS][16][SHOW_TEXT + 1];
static int luaShownUntil[G64_LUA_SCRIPTS][16];
/* The short text over each player's ball (game.ball_text), and the frame at which it goes away. It's part of the
   game's saved state, as luaShown is. */
#define BALL_TEXT 8
#define BALL_TEXT_FRAMES 10
static char luaBallText[16][BALL_TEXT + 1];
static int luaBallTextUntil[16];

/* The work that is left to the call into the script that runs now: one for each step of Lua and for each byte the
   script asks for. At 0 the script is stopped (spent, below).
   CALL_BUDGET is the work of one call. The script's first run also compiles its text and builds Lua's libraries,
   so it gets LOAD_BUDGET. The hook runs every HOOK_EVERY steps of Lua, and at every call (CALL_COST). */
#define HOOK_EVERY 1000
#define CALL_COST 50
#define HOOK_BUDGET 1000000
#define CALL_BUDGET 2000000
#define LOAD_BUDGET 50000000
static long long luaBudget;
static void spent(void);

/* A script's share of an amount of work: each of the game's scripts gets the same. */
static long long work_share(long long total) {
    return luaScriptCount > 1 ? total / luaScriptCount : total;
}

/* The key of the session's values that the current script names k: its own values and options are in its own part,
   and the players' values are the same for every script. */
static int session_key(int k) {
    return k < PLAYER_KEYS ? S->keyBase + k : k;
}

static void *arena_alloc(Script *S, size_t n) {
    Block **p, *b;
    if (n > S->cap) {
        return NULL;
    }
    n = (n + 15) & ~(size_t)15;
    for (p = &arenaFree; (b = *p) != NULL; p = &b->next) {
        if (b->size >= n) {
            if (b->size >= n + 2 * HEAD) {
                Block *rest = (Block *)((unsigned char *)b + HEAD + n);
                rest->size = b->size - n - HEAD;
                rest->next = b->next;
                b->size = n;
                *p = rest;
            } else {
                *p = b->next;
            }
            return (unsigned char *)b + HEAD;
        }
    }
    if (arenaTop + HEAD + n > S->cap) {
        return NULL;
    }
    b = (Block *)(g64LuaArena + S->base + arenaTop);
    b->size = n;
    arenaTop += HEAD + n;
    return (unsigned char *)b + HEAD;
}

/* 1 when block b ends where block c starts. */
static int touches(const Block *b, const Block *c) {
    return (const unsigned char *)b + HEAD + b->size == (const unsigned char *)c;
}

/* Puts a block on the free list and joins it with a free block right after it and right before it. Without the
   joining, a script that asks for ever larger blocks fills its part with small free ones. */
static void arena_free(Script *S, void *q) {
    Block *b = (Block *)((unsigned char *)q - HEAD), *prev = NULL, *next;
    for (next = arenaFree; next != NULL && next < b; next = next->next) {
        prev = next;
    }
    if (next != NULL && touches(b, next)) {
        b->size += HEAD + next->size;
        next = next->next;
    }
    b->next = next;
    if (prev == NULL) {
        arenaFree = b;
    } else if (touches(prev, b)) {
        prev->size += HEAD + b->size;
        prev->next = next;
    } else {
        prev->next = b;
    }
}

/* Lua's allocator (lua_Alloc). A request the block can't meet gives NULL, and Lua ends the script's call with a
   memory error: at the same point on every machine. Each new byte also counts as work. A function of Lua's
   libraries that builds a large text then can't run past the limit. */
static void *lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    Script *const S = ud;
    void *n;
    if (nsize == 0) {
        if (ptr != NULL) {
            arena_free(S, ptr);
            luaFrees++;
            luaLive -= (unsigned int)osize;
        }
        return NULL;
    }
    if (ptr != NULL) {
        /* A block that already has the room stays where it is. Lua relies on this for a block that shrinks: that
           must not fail. The part that is no longer used goes back to the free list. */
        Block *b = (Block *)((unsigned char *)ptr - HEAD);
        size_t want = (nsize + 15) & ~(size_t)15;
        if (nsize <= S->cap && want <= b->size) {
            if (b->size >= want + 2 * HEAD) {
                Block *rest = (Block *)((unsigned char *)ptr + want);
                rest->size = b->size - want - HEAD;
                b->size = want;
                arena_free(S, (unsigned char *)rest + HEAD);
            }
            luaLive = luaLive - (unsigned int)osize + (unsigned int)nsize;
            return ptr;
        }
    }
    if (luaBudget <= 0) {
        return NULL;
    }
    luaBudget -= (long long)nsize;
    if (luaBudget <= 0) {
        spent();
        return NULL;
    }
    n = arena_alloc(S, nsize);
    if (n == NULL) {
        return NULL;
    }
    luaAllocs++;
    if (ptr != NULL) {
        memcpy(n, ptr, osize < nsize ? osize : nsize);
        arena_free(S, ptr);
        luaLive -= (unsigned int)osize;
    }
    luaLive += (unsigned int)nsize;
    return n;
}

void G64ChaosClear(void);

/* Empties one script's state: its part of the block is free again. */
static void script_clear(Script *S) {
    size_t base = S->base, cap = S->cap;
    int keyBase = S->keyBase;
    memset(S, 0, sizeof *S);
    S->base = base;
    S->cap = cap;
    S->keyBase = keyBase;
    memset(luaBall, 255, sizeof luaBall);
}

/* What the scripts share: what they show, and the session's values. */
static void shared_clear(void) {
    memset(luaShown, 0, sizeof luaShown);
    memset(luaShownUntil, 0, sizeof luaShownUntil);
    memset(luaBallText, 0, sizeof luaBallText);
    memset(luaBallTextUntil, 0, sizeof luaBallTextUntil);
    memset(luaSession, 0, sizeof luaSession);
}

/* Ends the scripts: the block is empty again. */
void G64LuaReset(void) {
    int i;
    /* An extra game mode's effects end with the script that set them (g64chaos.c). */
    G64ChaosClear();
    for (i = 0; i < G64_LUA_SCRIPTS; i++) {
        memset(&luaScripts[i], 0, sizeof luaScripts[i]);
        S = &luaScripts[i];
        script_clear(S);
    }
    S = &luaScripts[0];
    luaScriptCount = 0;
    luaBudget = 0;
    luaCalling = luaInHook = 0;
    shared_clear();
}

/* 1 when a script is loaded. */
int G64LuaActive(void) {
    int i;
    for (i = 0; i < luaScriptCount; i++) {
        if (luaScripts[i].state != NULL) {
            return 1;
        }
    }
    return 0;
}

/* Ends the current script after an error. The others go on. When it was the last one, the game is as it was
   before any script started: an extra game mode's effects end, and so does what the scripts showed. */
static void script_stop(void) {
    script_clear(S);
    if (!G64LuaActive()) {
        G64ChaosClear();
        shared_clear();
    }
}

/* Numbers that are the same on every machine for the same scripts and inputs, added up over the scripts: the
   high marks in the block, the bytes in use, and the allocations and frees so far. */
void G64LuaCounts(unsigned int out[4]) {
    int i;
    out[0] = out[1] = out[2] = out[3] = 0;
    for (i = 0; i < luaScriptCount || i == 0; i++) {
        out[0] += (unsigned int)luaScripts[i].top;
        out[1] += luaScripts[i].live;
        out[2] += luaScripts[i].allocs;
        out[3] += luaScripts[i].frees;
    }
}

/* The part of the hash below that is the current script's own: its counts, its random numbers, the players it has
   seen, the events that wait for it, what it draws, and what it was told of the enemies. */
static unsigned int script_hash(unsigned int k) {
    unsigned int c[7];
    int i, b;
    c[0] = (unsigned int)arenaTop;
    c[1] = luaLive;
    c[2] = luaAllocs;
    c[3] = luaFrees;
    c[4] = (unsigned int)luaRandom;
    c[5] = (unsigned int)(luaRandom >> 32);
    c[6] = luaSeen;
    for (i = 0; i < 7; i++) {
        for (b = 0; b < 32; b += 8) {
            k = (k ^ ((c[i] >> b) & 0xFF)) * 16777619u;
        }
    }
    for (i = 0; i < (int)luaEventCount; i++) {
        k = (k ^ luaEvents[i][0]) * 16777619u;
        k = (k ^ luaEvents[i][1]) * 16777619u;
        k = (k ^ luaEvents[i][2]) * 16777619u;
    }
    /* What the script draws, once it draws something. */
    for (i = 0; i < (int)luaHudCount; i++) {
        const unsigned char *bytes = (const unsigned char *)&luaHud[i];
        for (b = 0; b < (int)sizeof luaHud[i]; b++) {
            k = (k ^ bytes[b]) * 16777619u;
        }
    }
    /* What the script has been told about the enemies. A script that never ran a frame has the hash it had before. */
    if (luaStarted) {
        for (b = 0; b < 32; b += 8) {
            k = (k ^ ((luaEnemyLive >> b) & 0xFF)) * 16777619u;
        }
    }
    return k;
}

static unsigned int requests_hash(unsigned int k) {
    int i;
    for (i = 0; i < luaRequestCount; i++) {
        k = (k ^ (unsigned int)luaRequests[i][0]) * 16777619u;
        k = (k ^ (unsigned int)luaRequests[i][1]) * 16777619u;
    }
    return k;
}

/* One number for the comparison between machines: for each script, a hash of the counts above, of the state of its
   random numbers, of the players it has seen, of the events that wait for it, of what it draws and of what it asked
   to add to the session's values; and of the session's values and the text the scripts show. The block itself
   holds addresses and can't be compared. With one script it is the number that the game had before it could run
   more than one. */
unsigned int G64LuaHash(void) {
    Script *was = S;
    unsigned int k = 2166136261u;
    int i, b, n;
    S = &luaScripts[0];
    k = script_hash(k);
    for (i = 0; i < OWN_KEYS; i++) {
        for (b = 0; b < 32; b += 8) {
            k = (k ^ ((luaSession[i] >> b) & 0xFF)) * 16777619u;
        }
    }
    /* An option or a player's value counts once it is set. A game whose host set none has the hash it had before
       they were made. */
    for (; i < SESSION_KEYS; i++) {
        if (luaSession[i] != 0) {
            k = (k ^ (unsigned int)i) * 16777619u;
            for (b = 0; b < 32; b += 8) {
                k = (k ^ ((luaSession[i] >> b) & 0xFF)) * 16777619u;
            }
        }
    }
    k = requests_hash(k);
    for (i = 0; i < G64_LUA_SCRIPTS * 16; i++) {
        const char *t = luaShown[i / 16][i % 16];
        if (t[0] != 0) {
            k = (k ^ (unsigned int)i) * 16777619u;
            k = (k ^ (unsigned int)luaShownUntil[i / 16][i % 16]) * 16777619u;
            for (; *t != 0; t++) {
                k = (k ^ (unsigned char)*t) * 16777619u;
            }
        }
    }
    for (i = 0; i < 16; i++) {
        const char *t = luaBallText[i];
        if (t[0] != 0) {
            k = (k ^ (unsigned int)luaBallTextUntil[i]) * 16777619u;
            for (; *t != 0; t++) {
                k = (k ^ (unsigned char)*t) * 16777619u;
            }
        }
    }
    for (n = 1; n < luaScriptCount; n++) {
        S = &luaScripts[n];
        k = (k ^ (unsigned int)n) * 16777619u;
        if (luaState != NULL) {
            k = requests_hash(script_hash(k));
        }
    }
    S = was;
    return k;
}

/* A new, empty state for the current script, in its part of the block. NULL when its part has no room. */
static lua_State *new_state(void) {
    /* The session's values as they are when this game starts: the script's first run reads them. */
    if (!G64LuaActive()) {
        memcpy(luaSession, startSession, sizeof luaSession);
    }
    luaBudget = work_share(LOAD_BUDGET);
    luaState = lua_newstate(lua_alloc, S);
    return luaState;
}

/* Gets the block and the keys ready for n scripts, and makes script 0 the current one. Each script gets the same
   part of the block. */
static void scripts_begin(int n) {
    size_t share;
    int i;
    G64LuaReset();
    luaScriptCount = n;
    share = (G64_LUA_ARENA / (size_t)n) & ~(size_t)15;
    for (i = 0; i < n; i++) {
        luaScripts[i].base = share * (size_t)i;
        luaScripts[i].cap = share;
        luaScripts[i].keyBase = i == 0 ? 0 : FIRST_KEYS + (i - 1) * PLAYER_KEYS;
    }
    S = &luaScripts[0];
}

/* A new, empty state on the whole block, for the code that loads one script. NULL when the block has no room. */
lua_State *G64LuaNewState(void) {
    scripts_begin(1);
    return new_state();
}

lua_State *G64LuaState(void) {
    return luaState;
}

/* ---- The power operator */

double g64_lua_pow(lua_State *L, double a, double b) {
    double r = 1.0, x = a;
    long long n;
    if (b == 0.5) {
        return sqrt(a);
    }
    /* A whole exponent of a moderate size: by squaring. Anything else has no exact answer that every system's C
       library agrees on, and is an error in a script. */
    if (!(b >= -1024.0 && b <= 1024.0) || b != (double)(long long)b) {
        if (L != NULL) {
            luaL_error(L, "the power operator takes a whole exponent from -1024 to 1024, or 0.5");
        }
        return 0.0;
    }
    n = (long long)b;
    if (n < 0) {
        n = -n;
        x = 1.0 / x;
    }
    while (n > 0) {
        if (n & 1) {
            r *= x;
        }
        x *= x;
        n >>= 1;
    }
    return r;
}

/* ---- What a script may call */

int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
int G64PlayerBallType(int p);
int G64PlayerGaribs(int p);
int G64LevelGaribs(void);
int G64PlayerHealth(int p);
int G64PlayerLives(int p);
void G64HurtPlayer(int p);
void G64SetPlayerHealth(int p, int health);
void G64GivePlayerLife(int p);
int G64SpawnPickup(int kind, float x, float y, float z, int duration);
int G64PuzzleVar(int n);
int G64EnemyTotal(void);
int G64ScriptPlatformTotal(void);
int G64ScriptPlatform(int k, float *x, float *y, float *z, int *tag);
int G64ScriptPickupTotal(void);
int G64ScriptPickupState(int k, float *x, float *y, float *z, int *kind);
int G64ScriptSpawnEnemy(int kind, float x, float y, float z);
int G64ScriptMoveEnemy(int k, float x, float y, float z);
int G64ScriptRemoveEnemy(int k);
int G64ScriptMovePlatform(int k, float x, float y, float z);
int G64ScriptRemovePickup(int k);
int G64ScriptMovePickup(int k, float x, float y, float z);
int G64EnemyState(int k, float *x, float *y, float *z, int *kind);
void G64SetPuzzleVar(int n, int value);
float port_sinf(float x);
float port_cosf(float x);
void G64PlacePlayer(int p, float x, float y, float z);
int G64PlayerInLevel(int p);
int G64FramesRun(void);
int G64Level(void);
void port_log(const char *fmt, ...);
void port_dma(void *dst, unsigned int devAddr, unsigned int size);
/* For game modes (weemitt's g64players.c and g64mods.c). */
int G64KillPlayer(int p);
int G64PlayerDying(int p);
int G64RespawnPlace(int p, float *x, float *y, float *z);
int G64PlayerToStart(int p);
int G64FindExit(int type, float *x, float *y, float *z);
void G64SetExitLock(int on);
void G64SetSurface(int kind, float y);
void G64SetClone(int k, int player, int delay);
void G64RemoveClone(int k);
int G64ClonePosition(int k, float *x, float *y, float *z);
int G64GaribTotal(void);
int G64GaribState(int k, float *x, float *y, float *z);
int G64TintGarib(int k, unsigned int rgb);
void G64SetFirstPerson(int mode);
void G64SetBallForms(int mask);
void G64SetPowerBall(int on);
void G64SetBoost(int player, int speed, int jump, int ball);
/* The most a boost may be, in percent (G64_BOOST_MAX in g64mods.h). */
#define G64_BOOST_MAX 100

/* A player's number from a script: 0 to 15. */
static int player_arg(lua_State *L, int i) {
    lua_Integer p = luaL_checkinteger(L, i);
    luaL_argcheck(L, p >= 0 && p < 16, i, "a player's number is 0 to 15");
    return (int)p;
}

/* A coordinate from a script: a finite number the level can hold. */
static float coord_arg(lua_State *L, int i) {
    lua_Number v = luaL_checknumber(L, i);
    luaL_argcheck(L, v >= -100000.0 && v <= 100000.0, i, "a coordinate is from -100000 to 100000");
    return (float)v;
}

/* game.frame(): the number of frames this game has run. */
static int api_frame(lua_State *L) {
    lua_pushinteger(L, G64FramesRun());
    return 1;
}

/* Non-stop's clock (weemitt's g64nonstop.c): the session's frame, the same in every level of the session. */
unsigned int G64NonStopClock(void);
int G64NonStopStopClock(unsigned int *out);
int G64NonStopStopPlayer(void);
/* game.custom(): true when the host's custom options (weemitt's g64custom.c) change the game. */
int G64CustomOn(void);
static int api_custom(lua_State *L) {
    lua_pushboolean(L, G64CustomOn() != 0);
    return 1;
}

/* game.clock(): the session's clock: the host's frame when this game started, plus the frames it has run. It counts
   on through moves between levels, and is the same on every machine. */
static int api_clock(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)G64NonStopClock());
    return 1;
}

/* game.clock_stop(): the session's frame at which the timer stopped in this level, and with Non-stop's EACH PLAYER
   FINISHES the player whose finish it was. Nothing while it runs. */
static int api_clock_stop(lua_State *L) {
    unsigned int at;
    int who;
    if (!G64NonStopStopClock(&at))
        return 0;
    lua_pushinteger(L, (lua_Integer)at);
    who = G64NonStopStopPlayer();
    if (who < 0)
        return 1;
    lua_pushinteger(L, who);
    return 2;
}

/* game.level(): the level's number, 0 to 47, as g64pack levels lists them. */
static int api_level(lua_State *L) {
    lua_pushinteger(L, G64Level());
    return 1;
}

/* game.has_player(p): true when player p is in this level. Players are numbered 0 to 15, the same on every machine;
   the host is 0. The window's title and the list of players count from 1. */
static int api_has_player(lua_State *L) {
    lua_pushboolean(L, G64PlayerInLevel(player_arg(L, 1)));
    return 1;
}

/* game.pos(p): the place of player p's glove: three numbers x, y, z. Nothing when the player isn't in this level. */
static int api_pos(lua_State *L) {
    float x = 0, y = 0, z = 0;
    if (!G64PlayerPosition(player_arg(L, 1), &x, &y, &z)) {
        return 0;
    }
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    lua_pushnumber(L, z);
    return 3;
}

/* game.ball_pos(p): the place of player p's ball: three numbers x, y, z. Nothing when the player isn't in this
   level. */
static int api_ball_pos(lua_State *L) {
    float x = 0, y = 0, z = 0;
    if (!G64BallPosition(player_arg(L, 1), &x, &y, &z)) {
        return 0;
    }
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    lua_pushnumber(L, z);
    return 3;
}

/* A count of a player's: nothing when the player isn't in this level. */
static int count_result(lua_State *L, int p, int v) {
    if (!G64PlayerInLevel(p)) {
        return 0;
    }
    lua_pushinteger(L, v);
    return 1;
}

/* game.ball_type(p): the kind of player p's ball, as the game numbers it: 1 rubber, 2 bowling, 8 bearing, 64
   crystal and the others. Nothing when the player isn't in this level. */
static int api_ball_type(lua_State *L) {
    int p = player_arg(L, 1);
    return count_result(L, p, G64PlayerBallType(p));
}

/* game.garibs(p): player p's garibs. Nothing when the player isn't in this level. */
static int api_garibs(lua_State *L) {
    int p = player_arg(L, 1);
    return count_result(L, p, G64PlayerGaribs(p));
}

/* game.level_garibs(): the garibs that the level holds, as the game's own count shows them after the slash. A Forge
   edit that adds or deletes a garib changes it. */
static int api_level_garibs(lua_State *L) {
    lua_pushinteger(L, G64LevelGaribs());
    return 1;
}

/* game.health(p): player p's health. Nothing when the player isn't in this level. */
static int api_health(lua_State *L) {
    int p = player_arg(L, 1);
    return count_result(L, p, G64PlayerHealth(p));
}

/* game.lives(p): player p's lives. Nothing when the player isn't in this level. */
static int api_lives(lua_State *L) {
    int p = player_arg(L, 1);
    return count_result(L, p, G64PlayerLives(p));
}

/* game.hurt(p): one point of harm to the player's glove, by the game's own rules. A glove at its last point dies,
   and on_death follows at the next frame. */
static int api_hurt(lua_State *L) {
    int p = player_arg(L, 1);
    if (G64PlayerInLevel(p)) {
        G64HurtPlayer(p);
    }
    return 0;
}

/* game.set_health(p, n): the player's health, 1 to 3. */
static int api_set_health(lua_State *L) {
    int p = player_arg(L, 1);
    lua_Integer n = luaL_checkinteger(L, 2);
    luaL_argcheck(L, n >= 1 && n <= 3, 2, "health is 1 to 3");
    if (G64PlayerInLevel(p)) {
        G64SetPlayerHealth(p, (int)n);
    }
    return 0;
}

/* game.add_life(p): one more life for the player, as an extra life gives it. A player keeps at most 99. */
static int api_add_life(lua_State *L) {
    int p = player_arg(L, 1);
    if (G64PlayerInLevel(p)) {
        G64GivePlayerLife(p);
    }
    return 0;
}

/* game.spawn_pickup(kind, x, y, z [, frames]): one of the game's pick-ups at a place. Gives true when it's there:
   false for a kind the level's banks lack, and when the level holds 128 pick-ups. */
static int api_spawn_pickup(lua_State *L) {
    lua_Integer kind = luaL_checkinteger(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    lua_Integer frames = luaL_optinteger(L, 5, 600);
    luaL_argcheck(L, kind >= 0 && kind <= 14, 1, "a pick-up's kind is 0 to 14");
    luaL_argcheck(L, frames >= 0 && frames <= 30000, 5, "a pick-up lasts 0 to 30000 frames");
    lua_pushboolean(L, G64SpawnPickup((int)kind, x, y, z, (int)frames));
    return 1;
}

/* game.show(p, text): a line of text on player p's screen for three seconds. game.show(p, text, frames): for that
   many frames, 1 to 1200. An empty text takes the line away. The text is cut to 60 characters, and a character
   that is not plain printable ASCII becomes a question mark. */
static int api_show(lua_State *L) {
    int p = player_arg(L, 1), k = (int)(S - luaScripts);
    size_t n = 0, i;
    const char *s = luaL_checklstring(L, 2, &n);
    lua_Integer frames = luaL_optinteger(L, 3, 60);
    luaL_argcheck(L, frames >= 1 && frames <= SHOW_FRAMES_MAX, 3, "a text shows for 1 to 1200 frames");
    for (i = 0; i < n && i < SHOW_TEXT; i++) {
        luaShown[k][p][i] = (s[i] >= 32 && s[i] < 127) || s[i] == '\n' ? s[i] : '?';
    }
    luaShown[k][p][i] = 0;
    luaShownUntil[k][p] = G64FramesRun() + (int)frames;
    return 0;
}

/* The player of a HUD call: -1 for every player, or 0 to 15. */
static int hud_player_arg(lua_State *L, int i) {
    lua_Integer p = luaL_checkinteger(L, i);
    luaL_argcheck(L, p >= -1 && p < 16, i, "a player's number is 0 to 15, or -1 for every player");
    return (int)p;
}

/* A whole number of the screen's points, from lo to hi. */
static short hud_point_arg(lua_State *L, int i, int lo, int hi) {
    lua_Integer v = luaL_checkinteger(L, i);
    luaL_argcheck(L, v >= lo && v <= hi, i, "outside the screen's points");
    return (short)v;
}

static unsigned int hud_color_arg(lua_State *L, int i) {
    lua_Integer c = luaL_optinteger(L, i, 0xFFFFFF);
    luaL_argcheck(L, c >= 0 && c <= 0xFFFFFF, i, "a color is 0 to 0xFFFFFF");
    return (unsigned int)c;
}

/* A new item at the end of the list, or NULL when the list is full. Its fields are zero. */
static G64HudItem *hud_item(void) {
    G64HudItem *h;
    if (luaHudCount >= G64_HUD_MAX) {
        return NULL;
    }
    h = &luaHud[luaHudCount++];
    memset(h, 0, sizeof *h);
    return h;
}

/* game.hud_text(p, x, y, text, color, size, left): a line of text on player p's screen, or every player's with -1. x and y
   are its middle, in the screen's 320 by 240 points. With left true, x is its left end and y its top, and its letters
   are as large as the board's (game.board): line k of the board is at 14, 53 + 11 * k. The color is 0xRRGGBB, white by
   default, and the size 1 to 3, 1 by default. The text is cut to 40 characters of plain ASCII. {N} in it shows player
   N's name, as in game.board. It stays until game.hud_clear. Gives false when the screens already hold 96 items. */
static int api_hud_text(lua_State *L) {
    int p = hud_player_arg(L, 1);
    short x = hud_point_arg(L, 2, 0, 320), y = hud_point_arg(L, 3, 0, 240);
    size_t n = 0, i;
    const char *s = luaL_checklstring(L, 4, &n);
    unsigned int color = hud_color_arg(L, 5);
    lua_Integer size = luaL_optinteger(L, 6, 1);
    G64HudItem *h;
    luaL_argcheck(L, size >= 1 && size <= 3, 6, "a text's size is 1 to 3");
    h = hud_item();
    if (h == NULL) {
        lua_pushboolean(L, 0);
        return 1;
    }
    h->player = (signed char)p;
    h->kind = lua_toboolean(L, 7) ? 3 : 1;
    h->size = (unsigned char)size;
    h->x = x;
    h->y = y;
    h->color = color;
    for (i = 0; i < n && i < G64_HUD_TEXT; i++) {
        h->text[i] = s[i] >= 32 && s[i] < 127 ? s[i] : '?';
    }
    lua_pushboolean(L, 1);
    return 1;
}

/* game.hud_box(p, x, y, w, h, color, alpha): a box on player p's screen, or every player's with -1, with its middle
   at x, y and its size w by h, in the screen's points. The color is 0xRRGGBB, black by default, and alpha 0 to 255,
   160 by default. It stays until game.hud_clear. Gives false when the screens already hold 96 items. */
static int api_hud_box(lua_State *L) {
    int p = hud_player_arg(L, 1);
    short x = hud_point_arg(L, 2, 0, 320), y = hud_point_arg(L, 3, 0, 240);
    short w = hud_point_arg(L, 4, 1, 320), hh = hud_point_arg(L, 5, 1, 240);
    lua_Integer color = luaL_optinteger(L, 6, 0);
    lua_Integer alpha = luaL_optinteger(L, 7, 160);
    G64HudItem *h;
    luaL_argcheck(L, color >= 0 && color <= 0xFFFFFF, 6, "a color is 0 to 0xFFFFFF");
    luaL_argcheck(L, alpha >= 0 && alpha <= 255, 7, "alpha is 0 to 255");
    h = hud_item();
    if (h == NULL) {
        lua_pushboolean(L, 0);
        return 1;
    }
    h->player = (signed char)p;
    h->kind = 2;
    h->alpha = (unsigned char)alpha;
    h->x = x;
    h->y = y;
    h->w = w;
    h->h = hh;
    h->color = (unsigned int)color;
    lua_pushboolean(L, 1);
    return 1;
}

/* game.hud_clear(): takes every item away. game.hud_clear(p): only those for player p's screen alone. */
static int api_hud_clear(lua_State *L) {
    unsigned int i, kept = 0;
    int p = lua_isnoneornil(L, 1) ? -2 : player_arg(L, 1);
    for (i = 0; i < luaHudCount; i++) {
        if (p != -2 && luaHud[i].player != p) {
            luaHud[kept++] = luaHud[i];
        }
    }
    memset(&luaHud[kept], 0, sizeof luaHud[0] * (G64_HUD_MAX - kept));
    luaHudCount = kept;
    return 0;
}

/* For the program that draws the picture: the items for that player's screen, the first script's first. */
int G64LuaHud(int player, G64HudItem *out, int max) {
    unsigned int i;
    int n = 0, k;
    for (k = 0; k < luaScriptCount; k++) {
        const Script *c = &luaScripts[k];
        if (c->state == NULL) {
            continue;
        }
        for (i = 0; i < c->hudCount && n < max; i++) {
            if (c->hud[i].player == -1 || c->hud[i].player == player) {
                out[n++] = c->hud[i];
            }
        }
    }
    return n;
}

/* game.ball_text(p, text): a short text over player p's ball, for every player in the level to see, for 10 frames.
   game.ball_text(p, text, frames): for that many frames, 1 to 1200. An empty text takes it away. The text is cut to
   8 characters, and a character that is not plain printable ASCII becomes a question mark. */
static int api_ball_text(lua_State *L) {
    int p = player_arg(L, 1);
    size_t n = 0, i;
    const char *s = luaL_checklstring(L, 2, &n);
    lua_Integer frames = luaL_optinteger(L, 3, BALL_TEXT_FRAMES);
    luaL_argcheck(L, frames >= 1 && frames <= SHOW_FRAMES_MAX, 3, "a ball's text shows for 1 to 1200 frames");
    for (i = 0; i < n && i < BALL_TEXT; i++) {
        luaBallText[p][i] = s[i] >= 32 && s[i] < 127 ? s[i] : '?';
    }
    luaBallText[p][i] = 0;
    luaBallTextUntil[p] = i > 0 ? G64FramesRun() + (int)frames : 0;
    return 0;
}

/* A number of one of the level's puzzle variables from a script: 0 to 99. */
static int var_arg(lua_State *L, int i) {
    lua_Integer n = luaL_checkinteger(L, i);
    luaL_argcheck(L, n >= 0 && n < 100, i, "a puzzle variable's number is 0 to 99");
    return (int)n;
}

/* game.var(n): the level's puzzle variable number n. */
static int api_var(lua_State *L) {
    lua_pushinteger(L, G64PuzzleVar(var_arg(L, 1)));
    return 1;
}

/* game.set_var(n, v): sets it. The level's puzzles see the new value in this frame's step. */
static int api_set_var(lua_State *L) {
    int n = var_arg(L, 1);
    lua_Integer v = luaL_checkinteger(L, 2);
    luaL_argcheck(L, v >= -1000000 && v <= 1000000, 2, "a puzzle variable is from -1000000 to 1000000");
    G64SetPuzzleVar(n, (int)v);
    return 0;
}

/* A key of the session's values from a script: 0 to 15. */
static int key_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < OWN_KEYS, i, "a key of the session's values is 0 to 15");
    return (int)k;
}

/* game.session(k): the session's value number k, as this game has it: 0 to 15, or one of the players' values, 32 to
   47. */
static int api_session(lua_State *L) {
    lua_Integer k = luaL_checkinteger(L, 1);
    luaL_argcheck(L, (k >= 0 && k < OWN_KEYS) || (k >= PLAYER_KEYS && k < FIRST_KEYS), 1,
                  "a key of the session's values is 0 to 15, or 32 to 47");
    lua_pushinteger(L, (lua_Integer)(int)luaSession[session_key((int)k)]);
    return 1;
}

/* game.add_session(k, n): asks for n to be added to the session's value number k. The value changes a few frames
   later, in every level of the session, and on_session tells of it. Returns false when the frame's 8 requests are
   used up, and in the script's first run, before the game's first frame. */
static int api_add_session(lua_State *L) {
    int k = key_arg(L, 1);
    lua_Integer n = luaL_checkinteger(L, 2);
    luaL_argcheck(L, n >= -2147483647 && n <= 2147483647, 2, "an amount is within 31 bits");
    if (luaRequestCount >= REQUEST_MAX || luaLoading) {
        lua_pushboolean(L, 0);
        return 1;
    }
    luaRequests[luaRequestCount][0] = k;
    luaRequests[luaRequestCount][1] = (int)n;
    luaRequestCount++;
    lua_pushboolean(L, 1);
    return 1;
}

/* For the host of a session: what this game's scripts asked to add in their last frame, as pairs of the session's
   key and the amount, the first script's first. Returns their count, max at most. */
int G64LuaRequests(int out[][2], int max) {
    int i, k, n = 0;
    for (k = 0; k < luaScriptCount; k++) {
        const Script *c = &luaScripts[k];
        if (c->state == NULL) {
            continue;
        }
        for (i = 0; i < c->requestCount && n < max; i++) {
            out[n][0] = c->keyBase + c->requests[i][0];
            out[n][1] = c->requests[i][1];
            n++;
        }
    }
    return n;
}

/* game.option(n, label, default, min, max[, step[, unit]]): the value of the pack's option n, 0 to 15, as the host set
   it, or default while it isn't set. The menu reads the label, the range, the step and the unit from the script's
   text (packopts.c), and the value comes from the network: it is kept within min and max, and on the steps from min,
   as the menu keeps it. */
static int api_option(lua_State *L) {
    lua_Integer n = luaL_checkinteger(L, 1), def, lo, hi, step = 1, v;
    unsigned int raw;
    luaL_argcheck(L, n >= 0 && n < OPTION_KEYS, 1, "an option's number is 0 to 15");
    luaL_checkstring(L, 2);
    def = luaL_checkinteger(L, 3);
    lo = luaL_checkinteger(L, 4);
    hi = luaL_checkinteger(L, 5);
    if (!lua_isnoneornil(L, 6)) {
        step = luaL_checkinteger(L, 6);
    }
    if (!lua_isnoneornil(L, 7)) {
        luaL_checkstring(L, 7);
    }
    luaL_argcheck(L, lo >= -1000000 && hi <= 1000000 && lo <= hi, 4, "an option's range is within -1000000 to 1000000");
    luaL_argcheck(L, def >= lo && def <= hi, 3, "an option's default is within its range");
    luaL_argcheck(L, step >= 1 && step <= 1000000, 6, "an option's step is 1 to 1000000");
    raw = luaSession[session_key(OWN_KEYS + (int)n)];
    if (raw == 0) {
        lua_pushinteger(L, def);
        return 1;
    }
    v = (lua_Integer)(int)(raw - 1);
    if (v < lo) {
        v = lo;
    }
    if (v > hi) {
        v = hi;
    }
    v = lo + (v - lo) / step * step;
    lua_pushinteger(L, v);
    return 1;
}

/* The values a game starts with. The client sets them before it builds a game, the same on every machine. */
void G64SetScriptSession(const unsigned int *values) {
    memcpy(startSession, values, sizeof startSession);
}

const char *G64CustomShown(int player);
const char *G64CustomBallText(int player);

/* For the program that draws the picture: the texts the scripts show to a player now, a line for each script that shows
   one, or an empty text. Without one, the custom options' text (g64custom.c). */
const char *G64LuaShown(int player) {
    static char text[G64_LUA_SCRIPTS * (SHOW_TEXT + 2)];
    size_t n = 0;
    int k, any = 0;
    text[0] = 0;
    if (!G64LuaActive() || player < 0 || player > 15) {
        return G64CustomShown(player);
    }
    for (k = 0; k < G64_LUA_SCRIPTS; k++) {
        if (G64FramesRun() >= luaShownUntil[k][player]) {
            continue;
        }
        any = 1;
        if (luaShown[k][player][0] != 0) {
            n += (size_t)snprintf(text + n, sizeof text - n, "%s%s", n > 0 ? "\n" : "", luaShown[k][player]);
        }
    }
    return any ? text : G64CustomShown(player);
}

/* For the program that draws the picture: the text over a player's ball now, or an empty text. */
const char *G64LuaBallText(int player) {
    if (!G64LuaActive() || player < 0 || player > 15 || G64FramesRun() >= luaBallTextUntil[player]) {
        return G64CustomBallText(player);
    }
    return luaBallText[player];
}

/* The next random number: 64 bits (splitmix64). The state starts from the script's text and the level
   (G64LuaLoad). Every machine draws the same numbers from it. The game's own random numbers aren't touched. */
static unsigned long long random_next(void) {
    unsigned long long z = (luaRandom += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

/* game.random(): a number from 0 up to, not including, 1. game.random(n): a whole number from 1 to n.
   game.random(a, b): a whole number from a to b. Both ends are within 31 bits. */
static int api_random(lua_State *L) {
    lua_Integer lo = 1, hi;
    unsigned long long r = random_next();
    if (lua_gettop(L) == 0) {
        /* 53 bits, as many as a number holds exactly. */
        lua_pushnumber(L, (lua_Number)(r >> 11) * (1.0 / 9007199254740992.0));
        return 1;
    }
    if (lua_gettop(L) == 1) {
        hi = luaL_checkinteger(L, 1);
    } else {
        lo = luaL_checkinteger(L, 1);
        hi = luaL_checkinteger(L, 2);
    }
    luaL_argcheck(L, lo >= -2147483647 && hi <= 2147483647 && lo <= hi, 1,
                  "a range goes from a lower to a higher whole number, both within 31 bits");
    lua_pushinteger(L, lo + (lua_Integer)(r % (unsigned long long)(hi - lo + 1)));
    return 1;
}

/* math.sin and math.cos: the game's own, which every machine computes to the same bits. They work in single
   precision, as the game does. */
static float angle_arg(lua_State *L) {
    lua_Number v = luaL_checknumber(L, 1);
    luaL_argcheck(L, v >= -1000000.0 && v <= 1000000.0, 1, "an angle is from -1000000 to 1000000");
    return (float)v;
}

static int api_sin(lua_State *L) {
    lua_pushnumber(L, port_sinf(angle_arg(L)));
    return 1;
}

static int api_cos(lua_State *L) {
    lua_pushnumber(L, port_cosf(angle_arg(L)));
    return 1;
}

/* game.place(p, x, y, z): puts player p's glove at a place. Each coordinate is from -100000 to 100000. */
static int api_place(lua_State *L) {
    int p = player_arg(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    if (G64PlayerInLevel(p)) {
        G64PlacePlayer(p, x, y, z);
    }
    return 0;
}

/* ---- Calls for game modes (docs/scripts.md, "Game modes") */

static int push_place(lua_State *L, int ok, float x, float y, float z) {
    if (!ok) {
        return 0;
    }
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    lua_pushnumber(L, z);
    return 3;
}

/* game.kill(p): the player's glove dies now, by the game's own death. Gives true when it died: false for a glove
   that is dying or coming back already, or that the game holds out of play (edit mode, a cameo, a tip). */
static int api_kill(lua_State *L) {
    int p = player_arg(L, 1);
    lua_pushboolean(L, G64PlayerInLevel(p) && G64KillPlayer(p));
    return 1;
}

/* game.dying(p): true while the player's glove dies or comes back at its checkpoint. */
static int api_dying(lua_State *L) {
    int p = player_arg(L, 1);
    if (!G64PlayerInLevel(p)) {
        return 0;
    }
    lua_pushboolean(L, G64PlayerDying(p));
    return 1;
}

/* game.checkpoint(p): where the player's glove comes back after a death. */
static int api_checkpoint(lua_State *L) {
    int p = player_arg(L, 1);
    float x = 0, y = 0, z = 0;
    int ok = G64PlayerInLevel(p) && G64RespawnPlace(p, &x, &y, &z);
    return push_place(L, ok, x, y, z);
}

/* game.to_start(p): the player starts the level again: back to its first checkpoint, with the later ones new again. */
static int api_to_start(lua_State *L) {
    int p = player_arg(L, 1);
    lua_pushboolean(L, G64PlayerInLevel(p) && G64PlayerToStart(p));
    return 1;
}

/* game.exit_pos(): where the level's exit is, the one that finishes the level. Nothing for a level without one. */
static int api_exit_pos(lua_State *L) {
    float x = 0, y = 0, z = 0;
    int ok = G64FindExit(1, &x, &y, &z);
    return push_place(L, ok, x, y, z);
}

/* game.lock_exit(on): while on, the level's exits take no player. */
static int api_lock_exit(lua_State *L) {
    luaL_checkany(L, 1);
    G64SetExitLock(lua_toboolean(L, 1));
    return 0;
}

/* game.set_surface(kind, y): a flat surface over the whole level at height y: "water", "lava", or "none". */
static int api_set_surface(lua_State *L) {
    static const char *const kinds[] = {"none", "water", "lava", NULL};
    int kind = luaL_checkoption(L, 1, NULL, kinds);
    float y = kind ? coord_arg(L, 2) : 0.0f;
    G64SetSurface(kind, y);
    return 0;
}

/* A clone's number from a script: 0 to 63. */
static int clone_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < 64, i, "a clone's number is 0 to 63");
    return (int)k;
}

/* game.clone(k, p, frames): clone k follows player p's path from now on, that many frames behind, 1 to 599: it shows
   once p has gone on for that long. game.clone(k) takes the clone away. */
static int api_clone(lua_State *L) {
    int k = clone_arg(L, 1);
    int p;
    lua_Integer d;
    if (lua_isnoneornil(L, 2)) {
        G64RemoveClone(k);
        return 0;
    }
    p = player_arg(L, 2);
    d = luaL_checkinteger(L, 3);
    luaL_argcheck(L, d >= 1 && d < 600, 3, "a clone is 1 to 599 frames late");
    G64SetClone(k, p, (int)d);
    return 0;
}

/* game.clone_pos(k): where clone k is, while it shows. */
static int api_clone_pos(lua_State *L) {
    int k = clone_arg(L, 1);
    float x = 0, y = 0, z = 0;
    int ok = G64ClonePosition(k, &x, &y, &z);
    return push_place(L, ok, x, y, z);
}

/* game.garib_count(): the level's ordinary garibs, the taken ones too. */
static int api_garib_count(lua_State *L) {
    lua_pushinteger(L, G64GaribTotal());
    return 1;
}

/* A garib's number from a script: 0 to 9999. A number with no garib gives nothing. */
static int garib_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < 10000, i, "a garib's number is 0 to 9999");
    return (int)k;
}

/* game.garib(k): garib k's place and whether it can be taken now: x, y, z, true or false. */
static int api_garib(lua_State *L) {
    float x = 0, y = 0, z = 0;
    int state = G64GaribState(garib_arg(L, 1), &x, &y, &z);
    if (state < 0) {
        return 0;
    }
    push_place(L, 1, x, y, z);
    lua_pushboolean(L, state);
    return 4;
}

/* game.enemy_count(): the number of the level's enemies, alive or not. */
static int api_enemy_count(lua_State *L) {
    lua_pushinteger(L, G64EnemyTotal());
    return 1;
}

/* game.enemy(k): enemy k's place, its kind and whether it is alive: x, y, z, kind, true or false. Nothing for no
   enemy k. The game checks k on every call. */
static int api_enemy(lua_State *L) {
    float x = 0, y = 0, z = 0;
    int kind = 0, state;
    lua_Integer k = luaL_checkinteger(L, 1);
    luaL_argcheck(L, k >= 0 && k < 10000, 1, "an enemy's number is 0 to 9999");
    state = G64EnemyState((int)k, &x, &y, &z, &kind);
    if (state < 0) {
        return 0;
    }
    push_place(L, 1, x, y, z);
    lua_pushinteger(L, kind);
    lua_pushboolean(L, state == 1);
    return 5;
}

/* An object's number from a script: 0 to 9999. The game checks it on every call. */
static int object_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < 10000, i, "an object's number is 0 to 9999");
    return (int)k;
}

/* game.spawn_enemy(kind, x, y, z): a new enemy of that kind, as game.enemy gives kinds. Gives its number, or nothing
   when the level can't take it. */
static int api_spawn_enemy(lua_State *L) {
    lua_Integer kind = luaL_checkinteger(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    int k;
    luaL_argcheck(L, kind >= 0 && kind < 1000, 1, "an enemy's kind is 0 to 999");
    k = G64ScriptSpawnEnemy((int)kind, x, y, z);
    if (k < 0) {
        return 0;
    }
    lua_pushinteger(L, k);
    return 1;
}

/* game.move_enemy(k, x, y, z): moves enemy k, its path and the box it keeps to. Gives true when it did. */
static int api_move_enemy(lua_State *L) {
    int k = object_arg(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    lua_pushboolean(L, G64ScriptMoveEnemy(k, x, y, z));
    return 1;
}

/* game.remove_enemy(k): takes enemy k out of the level, with no death. Gives true when it did. */
static int api_remove_enemy(lua_State *L) {
    lua_pushboolean(L, G64ScriptRemoveEnemy(object_arg(L, 1)));
    return 1;
}

/* game.platform_count(): the number of the level's platforms, in the order the level made them. */
static int api_platform_count(lua_State *L) {
    lua_pushinteger(L, G64ScriptPlatformTotal());
    return 1;
}

/* game.platform(k): platform k's place and tag: x, y, z, tag. Nothing when it is gone or there is no platform k. */
static int api_platform(lua_State *L) {
    float x = 0, y = 0, z = 0;
    int tag = 0;
    if (G64ScriptPlatform(object_arg(L, 1), &x, &y, &z, &tag) != 1) {
        return 0;
    }
    push_place(L, 1, x, y, z);
    lua_pushinteger(L, tag);
    return 4;
}

/* game.move_platform(k, x, y, z): moves platform k, with its path. Gives true when it did. */
static int api_move_platform(lua_State *L) {
    int k = object_arg(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    lua_pushboolean(L, G64ScriptMovePlatform(k, x, y, z));
    return 1;
}

/* game.pickup_count(): the number of the level's pick-ups, those that a script or the Forge made too. */
static int api_pickup_count(lua_State *L) {
    lua_pushinteger(L, G64ScriptPickupTotal());
    return 1;
}

/* game.pickup(k): pick-up k's place, its kind and whether a glove can take it now: x, y, z, kind, true or false.
   Nothing when there is no pick-up k. */
static int api_pickup(lua_State *L) {
    float x = 0, y = 0, z = 0;
    int kind = 0, state = G64ScriptPickupState(object_arg(L, 1), &x, &y, &z, &kind);
    if (state < 0) {
        return 0;
    }
    push_place(L, 1, x, y, z);
    lua_pushinteger(L, kind);
    lua_pushboolean(L, state == 1);
    return 5;
}

/* game.remove_pickup(k): takes pick-up k out of the level. Gives true when it did. */
static int api_remove_pickup(lua_State *L) {
    lua_pushboolean(L, G64ScriptRemovePickup(object_arg(L, 1)));
    return 1;
}

/* game.move_pickup(k, x, y, z): moves pick-up k to a place, as the Forge does. Gives true when it did: false for one
   that was taken. A pick-up moved far away is hidden, and a move back shows it again. */
static int api_move_pickup(lua_State *L) {
    int k = object_arg(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    lua_pushboolean(L, G64ScriptMovePickup(k, x, y, z));
    return 1;
}

/* game.tint_garib(k, color): garib k's color as 0xRRGGBB. 0xFFFFFF is its own. */
static int api_tint_garib(lua_State *L) {
    int k = garib_arg(L, 1);
    lua_Integer c = luaL_checkinteger(L, 2);
    luaL_argcheck(L, c >= 0 && c <= 0xFFFFFF, 2, "a color is 0 to 0xFFFFFF");
    lua_pushboolean(L, G64TintGarib(k, (unsigned int)c));
    return 1;
}

/* game.first_person(kind): every player sees their own view from their glove's eyes: "always" turns it with the
   glove, "steady" with the way the glove goes, "off" gives the game's camera back. */
static int api_first_person(lua_State *L) {
    static const char *const kinds[] = {"off", "always", "steady", NULL};
    G64SetFirstPerson(luaL_checkoption(L, 1, NULL, kinds));
    return 0;
}

int G64Look(int player, float *yaw, float *pitch);

/* game.look(p): the direction of player p's first-person view: the yaw and the pitch in radians. Nothing while the
   game has none for p. From the first call, each machine sends its view's direction with its input. */
static int api_look(lua_State *L) {
    float yaw = 0, pitch = 0;
    if (!G64Look(player_arg(L, 1), &yaw, &pitch))
        return 0;
    lua_pushnumber(L, yaw);
    lua_pushnumber(L, pitch);
    return 2;
}

/* game.ball_forms(mask): the forms R's change may give, a bit for each kind as game.ball_type numbers them: 1 rubber,
   2 bowling, 8 bearing, 64 crystal. game.ball_forms() gives the game's own rule back. The other bits are left out. */
static int api_ball_forms(lua_State *L) {
    lua_Integer m = luaL_optinteger(L, 1, 0x4B);
    luaL_argcheck(L, m >= 0 && m <= 0xFF, 1, "a mask of the ball's forms is 0 to 255");
    G64SetBallForms((int)m);
    return 0;
}

/* game.power_ball(on): with true, the game's cheat POWERBALL is on, without its flash and message. */
static int api_power_ball(lua_State *L) {
    luaL_checkany(L, 1);
    G64SetPowerBall(lua_toboolean(L, 1));
    return 0;
}

/* game.boost(p, speed, jump, ball): player p's boosts, each a percent above the game's own, 0 to 100: a faster glove
   (walking, running, rolling), a higher jump, and more power in the ball (throws, slaps, bounces). game.boost(p) takes
   them away. */
static int api_boost(lua_State *L) {
    int p = player_arg(L, 1), k;
    lua_Integer v[3];
    for (k = 0; k < 3; k++) {
        v[k] = luaL_optinteger(L, 2 + k, 0);
        luaL_argcheck(L, v[k] >= 0 && v[k] <= G64_BOOST_MAX, 2 + k, "a boost is 0 to 100");
    }
    G64SetBoost(p, (int)v[0], (int)v[1], (int)v[2]);
    return 0;
}

/* ---- Calls for extra game modes (docs/scripts.md, "Calls for extra game modes"; weemitt's g64rules.c) */

void G64RulesSetLine(int k, int a, int b, unsigned int rgb);
void G64RulesRemoveLine(int k);
void G64RulesTintBall(int p, unsigned int rgb);
void G64RulesKeepBall(int on);
void G64RulesCheckpoints(int on);
void G64RulesPauseRow(int row, int on);
void G64RulesPush(int p, float x, float y, float z);
int G64RulesHasBall(int p);
int G64RulesTakeLife(int p);

static unsigned int color_arg(lua_State *L, int i, lua_Integer def) {
    lua_Integer c = luaL_optinteger(L, i, def);
    luaL_argcheck(L, c >= 0 && c <= 0xFFFFFF, i, "a color is 0 to 0xFFFFFF");
    return (unsigned int)c;
}

/* game.line(k, p, q [, color]): line k, 0 to 15, between player p's and player q's gloves. game.line(k) takes it
   away. */
static int api_line(lua_State *L) {
    lua_Integer k = luaL_checkinteger(L, 1);
    int p, q;
    luaL_argcheck(L, k >= 0 && k < 16, 1, "a line's number is 0 to 15");
    if (lua_isnoneornil(L, 2)) {
        G64RulesRemoveLine((int)k);
        return 0;
    }
    p = player_arg(L, 2);
    q = player_arg(L, 3);
    G64RulesSetLine((int)k, p, q, color_arg(L, 4, 0xFFFFFF));
    return 0;
}

/* game.tint_ball(p, color): player p's ball pulses in a color. game.tint_ball(p) takes the color away. */
static int api_tint_ball(lua_State *L) {
    int p = player_arg(L, 1);
    G64RulesTintBall(p, color_arg(L, 2, 0));
    return 0;
}

/* game.keep_ball(on): while on, no glove lets go of its ball by its own move. */
static int api_keep_ball(lua_State *L) {
    luaL_checkany(L, 1);
    G64RulesKeepBall(lua_toboolean(L, 1));
    return 0;
}

/* game.checkpoints(on): with false, the level's checkpoints take no touch. */
static int api_checkpoints(lua_State *L) {
    luaL_checkany(L, 1);
    G64RulesCheckpoints(lua_toboolean(L, 1));
    return 0;
}

/* game.pause_row(name, on): with false, every player's pause menu hides the row "checkpoint" (Checkpoint) or "hub"
   (Back to the hub), and the game takes no such choice. */
static int api_pause_row(lua_State *L) {
    static const char *const names[] = {"checkpoint", "hub", NULL};
    int which = luaL_checkoption(L, 1, NULL, names);
    luaL_checkany(L, 2);
    G64RulesPauseRow(which == 0 ? 1 : 2, lua_toboolean(L, 2));
    return 0;
}

/* game.push(p, x, y, z): adds a speed to player p's glove, each part from -200 to 200. */
static int api_push(lua_State *L) {
    int p = player_arg(L, 1);
    float v[3];
    int i;
    for (i = 0; i < 3; i++) {
        lua_Number n = luaL_checknumber(L, 2 + i);
        luaL_argcheck(L, n >= -200.0 && n <= 200.0, 2 + i, "a push is from -200 to 200");
        v[i] = (float)n;
    }
    if (G64PlayerInLevel(p)) {
        G64RulesPush(p, v[0], v[1], v[2]);
    }
    return 0;
}

int G64RulesBallPlace(int p, float x, float y, float z);
int G64RulesBallPush(int p, float x, float y, float z);
int G64RulesBallSpeed(int p, float *x, float *y, float *z);

/* game.ball_place(p, x, y, z): puts player p's free ball at a place, at rest. Each coordinate is from -100000 to
   100000. Gives true when it did: false for a ball that a glove holds or walks on, and for one the game holds out of
   play. */
static int api_ball_place(lua_State *L) {
    int p = player_arg(L, 1);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    lua_pushboolean(L, G64PlayerInLevel(p) && G64RulesBallPlace(p, x, y, z));
    return 1;
}

/* game.ball_push(p, x, y, z): adds a speed to player p's free ball, each part from -200 to 200. Gives true when it
   did: false for a ball that a glove holds or walks on, and for one the game holds out of play. */
static int api_ball_push(lua_State *L) {
    int p = player_arg(L, 1);
    float v[3];
    int i;
    for (i = 0; i < 3; i++) {
        lua_Number n = luaL_checknumber(L, 2 + i);
        luaL_argcheck(L, n >= -200.0 && n <= 200.0, 2 + i, "a push is from -200 to 200");
        v[i] = (float)n;
    }
    lua_pushboolean(L, G64PlayerInLevel(p) && G64RulesBallPush(p, v[0], v[1], v[2]));
    return 1;
}

/* game.ball_speed(p): the speed of player p's ball: three numbers x, y, z, in the game's units a frame. Nothing when
   the player isn't in this level. */
static int api_ball_speed(lua_State *L) {
    int p = player_arg(L, 1);
    float x = 0, y = 0, z = 0;
    int ok = G64PlayerInLevel(p) && G64RulesBallSpeed(p, &x, &y, &z);
    return push_place(L, ok, x, y, z);
}

float G64RulesBallSize(int p, int set, float radius);

/* game.ball_size(p, radius): player p's ball grows or shrinks to this radius, from 2 to 30, and stays so until the
   level ends. The game's ball has the radius 9, and its ball bearing 6. game.ball_size(p, 0) gives the game's own
   size back. game.ball_size(p) changes nothing. Each gives the ball's radius now, or nothing when the player isn't in
   this level. */
static int api_ball_size(lua_State *L) {
    int p = player_arg(L, 1), set = !lua_isnoneornil(L, 2);
    float radius = 0, now;
    if (set) {
        lua_Number n = luaL_checknumber(L, 2);
        luaL_argcheck(L, n == 0.0 || (n >= 2.0 && n <= 30.0), 2, "a ball's radius is 0, or from 2 to 30");
        radius = (float)n;
    }
    now = G64PlayerInLevel(p) ? G64RulesBallSize(p, set, radius) : -1.0f;
    if (now < 0)
        return 0;
    lua_pushnumber(L, now);
    return 1;
}

void G64RulesCameraSet(int p, int on, float x, float y, float z, float ax, float ay, float az);
int G64RulesTurn(int p, float angle);

/* game.camera(p, x, y, z, ax, ay, az): player p's camera is at the place x, y, z and looks at the place ax, ay, az,
   until the script moves it or lets go. game.camera(p) gives the game's own camera back. Each coordinate is from
   -100000 to 100000. */
static int api_camera(lua_State *L) {
    int p = player_arg(L, 1);
    if (lua_isnoneornil(L, 2)) {
        G64RulesCameraSet(p, 0, 0, 0, 0, 0, 0, 0);
        return 0;
    }
    {
        float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
        float ax = coord_arg(L, 5), ay = coord_arg(L, 6), az = coord_arg(L, 7);
        G64RulesCameraSet(p, 1, x, y, z, ax, ay, az);
    }
    return 0;
}

/* game.turn(p, angle): turns player p's glove to an angle around the upright axis, in radians, from -1000 to 1000.
   At 0 the glove faces along z, and the angle grows toward x. Gives true when it did. */
static int api_turn(lua_State *L) {
    int p = player_arg(L, 1);
    lua_Number a = luaL_checknumber(L, 2);
    luaL_argcheck(L, a >= -1000.0 && a <= 1000.0, 2, "an angle is from -1000 to 1000");
    lua_pushboolean(L, G64PlayerInLevel(p) && G64RulesTurn(p, (float)a));
    return 1;
}

int G64IsBot(int player);
int G64BotPress(int player, int buttons, int x, int y);
int G64BotWalk(int player, float x, float z, int buttons);
int G64BotAim(int player, int yaw, int pitch);

/* game.bot(p): true when the computer plays player p. The Debug menu's Bots starts a game where it plays everyone. */
static int api_bot(lua_State *L) {
    lua_pushboolean(L, G64IsBot(player_arg(L, 1)));
    return 1;
}

/* game.press(p, buttons, x, y): the controller of bot p in the next frame: the buttons as game.buttons gives them,
   and the stick, each part from -80 to 80 (0 without them). A bot with no controller from a script in a frame wanders
   by itself. Gives true when p is a bot. */
static int api_press(lua_State *L) {
    int p = player_arg(L, 1);
    lua_Integer buttons = luaL_optinteger(L, 2, 0), x = luaL_optinteger(L, 3, 0), y = luaL_optinteger(L, 4, 0);
    luaL_argcheck(L, buttons >= 0 && buttons <= 0xFFFF, 2, "the buttons are a number from 0 to 65535");
    luaL_argcheck(L, x >= -80 && x <= 80, 3, "a stick's part is from -80 to 80");
    luaL_argcheck(L, y >= -80 && y <= 80, 4, "a stick's part is from -80 to 80");
    lua_pushboolean(L, G64BotPress(p, (int)buttons, (int)x, (int)y));
    return 1;
}

/* game.walk(p, x, z, buttons): the controller of bot p in the next frame: the stick pushed toward the place x, z of
   the level, and the buttons (0 without them). Gives true when p is a bot. */
static int api_walk(lua_State *L) {
    int p = player_arg(L, 1);
    float x = coord_arg(L, 2), z = coord_arg(L, 3);
    lua_Integer buttons = luaL_optinteger(L, 4, 0);
    luaL_argcheck(L, buttons >= 0 && buttons <= 0xFFFF, 4, "the buttons are a number from 0 to 65535");
    lua_pushboolean(L, G64BotWalk(p, x, z, (int)buttons));
    return 1;
}

/* game.aim(p, yaw, pitch): the direction of bot p's first-person view from now on, as game.look gives it: the yaw
   from -3.14 to 3.14 and the pitch from -1.57 to 1.57, in radians. Gives true when p is a bot. */
static int api_aim(lua_State *L) {
    int p = player_arg(L, 1);
    lua_Number yaw = luaL_checknumber(L, 2), pitch = luaL_checknumber(L, 3);
    luaL_argcheck(L, yaw >= -3.15 && yaw <= 3.15, 2, "the yaw is from -3.14 to 3.14");
    luaL_argcheck(L, pitch >= -1.58 && pitch <= 1.58, 3, "the pitch is from -1.57 to 1.57");
    /* Whole numbers, as an input carries them (G64Look). The pitch is never 0: 0 means no direction. */
    {
        double ys = yaw * (32768.0 / 3.14159265358979), qs = pitch * (32767.0 / 1.57079632679490);
        int y = (int)(ys < 0 ? ys - 0.5 : ys + 0.5), q = (int)(qs < 0 ? qs - 0.5 : qs + 0.5) + 32768;
        y = y < -32768 ? -32768 : y > 32767 ? 32767 : y;
        q = q < 1 ? 1 : q > 65535 ? 65535 : q;
        lua_pushboolean(L, G64BotAim(p, y & 0xFFFF, q));
    }
    return 1;
}

/* game.has_ball(p): true while player p's glove holds its ball, bounces it or walks on it. */
static int api_has_ball(lua_State *L) {
    int p = player_arg(L, 1);
    int has = G64PlayerInLevel(p) ? G64RulesHasBall(p) : -1;
    if (has < 0) {
        return 0;
    }
    lua_pushboolean(L, has);
    return 1;
}

/* game.take_life(p): one life fewer for player p, down to 0. Gives true when a life was taken. */
static int api_take_life(lua_State *L) {
    int p = player_arg(L, 1);
    lua_pushboolean(L, G64PlayerInLevel(p) && G64RulesTakeLife(p));
    return 1;
}

void G64RulesTips(int on);
void G64RulesRequestLevel(int level);
int G64RulesEffect(int kind, float x, float y, float z);
void G64RulesSound(int p, int kind);
struct Vec3;
int G64HunterClear(const struct Vec3 *a, const struct Vec3 *b);
int G64HunterClearWork(void);
static void spend(lua_State *L, unsigned long long cost);
/* The work of a sound or an effect. It keeps a script to about 200 of them a frame: the table of the sounds holds
   1024. */
#define SOUND_COST 10000
/* The work of a look at one collision face (game.sees). */
#define FACE_COST 4

/* game.tips(on): with false, Mr Tip's hats are out of the level: nobody sees them, no tip opens and an open one
   closes. With true they are back. */
static int api_tips(lua_State *L) {
    luaL_checkany(L, 1);
    G64RulesTips(lua_toboolean(L, 1));
    return 0;
}

/* game.to_level(level): asks the host to send every player to the level, 0 to 39. The players move a few frames
   later. Gives false in the script's first run. The level editor ignores it. */
static int api_to_level(lua_State *L) {
    lua_Integer level = luaL_checkinteger(L, 1);
    luaL_argcheck(L, level >= 0 && level <= 39, 1, "a level from 0 to 39");
    if (!luaLoading) {
        G64RulesRequestLevel((int)level);
    }
    lua_pushboolean(L, !luaLoading);
    return 1;
}

/* game.effect(kind, x, y, z): a short burst of the game's own at a place, with its sound where it has one. The kinds
   are "explosion", "stars", "splash", "sparkles" (no sound), "burst" and "flash" (no sound). It harms nothing. Gives
   true when it is there: false while the level isn't played, for a kind whose pictures the level lacks, and while
   the game's 120 bits of debris are all in use. */
static int api_effect(lua_State *L) {
    static const char *const kinds[] = {"explosion", "stars", "splash", "sparkles", "burst", "flash", NULL};
    int kind = luaL_checkoption(L, 1, NULL, kinds);
    float x = coord_arg(L, 2), y = coord_arg(L, 3), z = coord_arg(L, 4);
    spend(L, SOUND_COST);
    lua_pushboolean(L, G64RulesEffect(kind, x, y, z));
    return 1;
}

/* game.sound(p, kind): a short sound of the game's own for player p, or for everyone with -1. The kinds are "garib",
   "pickup", "good", "bad", "tick", "select", "start", "checkpoint", "life" and "boom". */
static int api_sound(lua_State *L) {
    static const char *const kinds[] = {"garib",  "pickup", "good",       "bad",  "tick",
                                        "select", "start",  "checkpoint", "life", "boom", NULL};
    int p = hud_player_arg(L, 1), kind = luaL_checkoption(L, 2, NULL, kinds);
    spend(L, SOUND_COST);
    G64RulesSound(p, kind);
    return 0;
}

/* game.sees(x1, y1, z1, x2, y2, z2): true when no wall, ground or platform of the level lies between the two places.
   Each look costs work for the collision faces it reads. False while the level isn't played. */
static int api_sees(lua_State *L) {
    float at[6];
    int i, clear;
    for (i = 0; i < 6; i++) {
        at[i] = coord_arg(L, 1 + i);
    }
    clear = G64HunterClear((const struct Vec3 *)&at[0], (const struct Vec3 *)&at[3]);
    spend(L, (unsigned long long)G64HunterClearWork() * FACE_COST);
    lua_pushboolean(L, clear);
    return 1;
}

static const luaL_Reg rules_api[] = {{"tips", api_tips},           {"to_level", api_to_level},
                                     {"effect", api_effect},       {"sound", api_sound},
                                     {"sees", api_sees},
                                     {"line", api_line},           {"tint_ball", api_tint_ball},
                                     {"keep_ball", api_keep_ball}, {"checkpoints", api_checkpoints},
                                     {"pause_row", api_pause_row},
                                     {"push", api_push},           {"has_ball", api_has_ball},
                                     {"take_life", api_take_life}, {"ball_text", api_ball_text},
                                     {"ball_place", api_ball_place}, {"ball_push", api_ball_push},
                                     {"ball_speed", api_ball_speed}, {"camera", api_camera},
                                     {"turn", api_turn},             {"ball_size", api_ball_size},
                                     {NULL, NULL}};
/* ---- Calls for hide-and-seek game modes (weemitt's g64hide.c; docs/scripts.md, "Calls for hide-and-seek modes").
   Their own table, put into game after the others (hide_api). */
void G64HideFreeze(int p, int on);
void G64HideBlind(int p, int on);
void G64HideNames(int on);
void G64HideName(int p, int on);
void G64HideWatch(int p, int who);
int G64HidePropCount(void);
int G64HidePropName(int k, char *out, int size);
int G64HideDisguise(int p, int k);
int G64HideButtons(int p);
void G64HideBoard(int line, const char *text);
void G64HideLegend(int line, const char *text);
void G64HideLegendShow(int player, int on);
unsigned int G64HideSeed(void);
int G64HidePropPosition(int player, float *x, float *y, float *z);
void G64HideCallOut(int player);

/* game.seed(): the session's seed, a whole number from 0 to 4294967295, the same on every machine. */
static int api_seed(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)G64HideSeed());
    return 1;
}

/* game.freeze(p, on): while on, player p's stick and buttons do nothing in the game. */
static int api_freeze(lua_State *L) {
    int p = player_arg(L, 1);
    luaL_checkany(L, 2);
    G64HideFreeze(p, lua_toboolean(L, 2));
    return 0;
}

/* game.blind(p, on): while on, player p's screen is black. */
static int api_blind(lua_State *L) {
    int p = player_arg(L, 1);
    luaL_checkany(L, 2);
    G64HideBlind(p, lua_toboolean(L, 2));
    return 0;
}

/* game.hide_names(on): while on, no machine shows the name tags or the levels of the player list. */
static int api_hide_names(lua_State *L) {
    luaL_checkany(L, 1);
    G64HideNames(lua_toboolean(L, 1));
    return 0;
}

/* game.hide_name(p, on): while on, no other player sees player p's name tag. */
static int api_hide_name(lua_State *L) {
    int p = player_arg(L, 1);
    luaL_checkany(L, 2);
    G64HideName(p, lua_toboolean(L, 2));
    return 0;
}

/* game.watch(p, q): player p watches player q. game.watch(p) ends it. */
static int api_watch(lua_State *L) {
    int p = player_arg(L, 1);
    G64HideWatch(p, lua_isnoneornil(L, 2) ? -1 : player_arg(L, 2));
    return 0;
}

/* game.props(): how many objects a hider may look like in this level. */
static int api_props(lua_State *L) {
    lua_pushinteger(L, G64HidePropCount());
    return 1;
}

/* A prop's number from a script: 0 to 23. */
static int prop_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < 24, i, "a prop's number is 0 to 23");
    return (int)k;
}

/* game.prop_name(k): prop k's name, or nothing when there's no prop k. */
static int api_prop_name(lua_State *L) {
    char name[16];
    if (!G64HidePropName(prop_arg(L, 1), name, (int)sizeof name)) {
        return 0;
    }
    lua_pushstring(L, name);
    return 1;
}

/* game.disguise(p, k): player p looks like prop k. game.disguise(p) gives them their own look back. */
static int api_disguise(lua_State *L) {
    int p = player_arg(L, 1);
    int k = lua_isnoneornil(L, 2) ? -1 : prop_arg(L, 2);
    lua_pushboolean(L, G64HideDisguise(p, k));
    return 1;
}

/* game.buttons(p): the buttons player p held in the frame before this one, as a number with a bit for each. */
static int api_buttons(lua_State *L) {
    lua_pushinteger(L, G64HideButtons(player_arg(L, 1)));
    return 1;
}

int G64HideStick(int p, int *x, int *y);

/* game.stick(p): the stick player p held in the frame before this one: two whole numbers x and y, each from -80 to
   80. Right and up are positive. A frozen player's stick counts here. Nothing when the player isn't in this level. */
static int api_stick(lua_State *L) {
    int p = player_arg(L, 1);
    int x = 0, y = 0;
    if (!G64PlayerInLevel(p) || !G64HideStick(p, &x, &y)) {
        return 0;
    }
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    return 2;
}

/* game.board(line, text): line 1 to 8 of the score board that every player of the level sees. The text is cut to 40
   characters. An empty text takes the line away. */
static int api_board(lua_State *L) {
    lua_Integer line = luaL_checkinteger(L, 1);
    const char *s = luaL_checkstring(L, 2);
    luaL_argcheck(L, line >= 1 && line <= 8, 1, "a board's line is 1 to 8");
    G64HideBoard((int)line - 1, s);
    return 0;
}

/* game.prop_pos(p): where player p's prop is, while p looks like a prop: the glove's place raised by the prop's
   height. */
static int api_prop_pos(lua_State *L) {
    float x = 0, y = 0, z = 0;
    if (!G64HidePropPosition(player_arg(L, 1), &x, &y, &z)) {
        return 0;
    }
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    lua_pushnumber(L, z);
    return 3;
}

/* game.call_out(p): player p's prop calls out with Glover's voice, heard near the prop. */
static int api_call_out(lua_State *L) {
    G64HideCallOut(player_arg(L, 1));
    return 0;
}

/* game.legend(line, text): line 1 to 6 of a legend of controls, in the lower right corner of the players who see it.
   The text is cut to 24 characters. An empty text takes the line away. */
static int api_legend(lua_State *L) {
    lua_Integer line = luaL_checkinteger(L, 1);
    const char *s = luaL_checkstring(L, 2);
    luaL_argcheck(L, line >= 1 && line <= 6, 1, "a legend's line is 1 to 6");
    G64HideLegend((int)line - 1, s);
    return 0;
}

/* game.legend_show(p, on): shows the legend to player p, or takes it away. */
static int api_legend_show(lua_State *L) {
    int p = player_arg(L, 1);
    G64HideLegendShow(p, lua_toboolean(L, 2));
    return 0;
}

static const luaL_Reg hide_api[] = {{"seed", api_seed},           {"freeze", api_freeze},
                                    {"blind", api_blind},         {"hide_names", api_hide_names},
                                    {"hide_name", api_hide_name},
                                    {"watch", api_watch},         {"props", api_props},
                                    {"prop_name", api_prop_name}, {"disguise", api_disguise},
                                    {"buttons", api_buttons},     {"stick", api_stick},
                                    {"board", api_board},
                                    {"legend", api_legend},       {"legend_show", api_legend_show},
                                    {"prop_pos", api_prop_pos},   {"call_out", api_call_out},
                                    {NULL, NULL}};
/* ---- Calls for the hunter (docs/scripts.md, "Calls for the hunter"; weemitt's g64hunter.c) */

void G64SetHunter(int k, int difficulty, float x, float y, float z, int wait);
int G64HunterGround(float x, float y, float z, float *groundY);
int G64HunterPosition(int k, float *x, float *y, float *z);
int G64HunterTarget(int k);
int G64HunterTouch(int k);
void G64SetOut(int player, int out);
int G64PlayerOut(int player);
void G64SetHunterFog(int on, int fogStart, int fogEnd, unsigned int rgb);

/* A hunter's number from a script: 0 to 3. */
static int hunter_arg(lua_State *L, int i) {
    lua_Integer k = luaL_checkinteger(L, i);
    luaL_argcheck(L, k >= 0 && k < 4, i, "a hunter's number is 0 to 3");
    return (int)k;
}

/* game.hunter(k, difficulty, x, y, z, wait): hunter k, with a difficulty from 1 to 6, starts at a place and waits
   there for wait frames, 0 (the default) to 1200. game.hunter(k) takes it away. */
static int api_hunter(lua_State *L) {
    int k = hunter_arg(L, 1);
    lua_Integer d, wait;
    float x, y, z;
    if (lua_isnoneornil(L, 2)) {
        G64SetHunter(k, 0, 0, 0, 0, 0);
        return 0;
    }
    d = luaL_checkinteger(L, 2);
    luaL_argcheck(L, d >= 1 && d <= 6, 2, "a hunter's difficulty is 1 to 6");
    x = coord_arg(L, 3);
    y = coord_arg(L, 4);
    z = coord_arg(L, 5);
    wait = luaL_optinteger(L, 6, 0);
    luaL_argcheck(L, wait >= 0 && wait <= 1200, 6, "a hunter waits 0 to 1200 frames");
    G64SetHunter(k, (int)d, x, y, z, (int)wait);
    return 0;
}

/* game.ground(x, y, z): the height of the ground under a place, or nothing with no ground under it. */
static int api_ground(lua_State *L) {
    float x = coord_arg(L, 1), y = coord_arg(L, 2), z = coord_arg(L, 3), gy = 0;
    if (!G64HunterGround(x, y, z, &gy)) {
        return 0;
    }
    lua_pushnumber(L, gy);
    return 1;
}

/* game.hunter_pos(k): where hunter k is, while it is there. */
static int api_hunter_pos(lua_State *L) {
    int k = hunter_arg(L, 1);
    float x = 0, y = 0, z = 0;
    int ok = G64HunterPosition(k, &x, &y, &z);
    return push_place(L, ok, x, y, z);
}

static int push_player(lua_State *L, int p) {
    if (p < 0) {
        return 0;
    }
    lua_pushinteger(L, p);
    return 1;
}

/* game.hunter_target(k): the player hunter k chases. */
static int api_hunter_target(lua_State *L) {
    return push_player(L, G64HunterTarget(hunter_arg(L, 1)));
}

/* game.hunter_touch(k): the player in play whose glove touches hunter k now. */
static int api_hunter_touch(lua_State *L) {
    return push_player(L, G64HunterTouch(hunter_arg(L, 1)));
}

/* game.set_out(p, out): with true, player p is out: the game takes no input from them, the hunters don't chase
   them, and their glove is gray. */
static int api_set_out(lua_State *L) {
    int p = player_arg(L, 1);
    luaL_checkany(L, 2);
    G64SetOut(p, lua_toboolean(L, 2));
    return 0;
}

/* game.out(p): true while player p is out. */
static int api_out(lua_State *L) {
    lua_pushboolean(L, G64PlayerOut(player_arg(L, 1)));
    return 1;
}

/* game.set_fog(near, far, color): fog from near to far, 0 to 1000 as the game counts them, in a color 0xRRGGBB.
   game.set_fog() gives the level its own fog back. */
static int api_set_fog(lua_State *L) {
    lua_Integer n, f, c;
    if (lua_isnoneornil(L, 1)) {
        G64SetHunterFog(0, 0, 0, 0);
        return 0;
    }
    n = luaL_checkinteger(L, 1);
    f = luaL_checkinteger(L, 2);
    c = luaL_optinteger(L, 3, 0);
    luaL_argcheck(L, n >= 0 && n < f && f <= 1000, 2, "fog goes from a near to a farther number, 0 to 1000");
    luaL_argcheck(L, c >= 0 && c <= 0xFFFFFF, 3, "a color is 0 to 0xFFFFFF");
    G64SetHunterFog(1, (int)n, (int)f, (unsigned int)c);
    return 0;
}

static const luaL_Reg hunterApi[] = {{"hunter", api_hunter},         {"hunter_pos", api_hunter_pos},
                                     {"hunter_target", api_hunter_target}, {"hunter_touch", api_hunter_touch},
                                     {"set_out", api_set_out},       {"out", api_out},
                                     {"set_fog", api_set_fog},       {"ground", api_ground},
                                     {NULL, NULL}};

/* ---- Calls for basketball (docs/scripts.md, "Calls for basketball"; weemitt's g64hoops.c) */

void G64SetHoops(int on, int teamSize, int minutes, int difficulty, int powerups);
int G64HoopsScore(int team);
int G64HoopsClock(void);
int G64HoopsShotClock(void);
int G64HoopsPhase(void);
int G64HoopsTeam(int player);
int G64HoopsEvent(int *player, int *team, int *value, int *frame);
int G64HoopsHasBall(int player);
void G64SetHoopsStyle(int style, int fouls);
int G64HoopsPeriod(void);
int G64HoopsFouls(int team);

/* game.hoops(on, teamSize, minutes, difficulty, powerups, style, fouls): with true, the match runs in the canvas with
   these settings: 1 to 4 places a team (3), a game of 1 to 10 minutes (3), bots 1 easy to 3 hard (2), power-ups on or
   off (on), the style 0 arcade or 1 sim (0), and the sim's fouls on or off (on). In the sim, minutes is a quarter's
   length, 1 to 5, and there are no power-ups. The same values every frame change nothing. With false the match
   stops. */
static int api_hoops(lua_State *L) {
    lua_Integer size, minutes, difficulty, style;
    int powerups, fouls;
    luaL_checkany(L, 1);
    if (!lua_toboolean(L, 1)) {
        G64SetHoops(0, 3, 3, 2, 1);
        return 0;
    }
    size = luaL_optinteger(L, 2, 3);
    luaL_argcheck(L, size >= 1 && size <= 5, 2, "a team has 1 to 5 places");
    minutes = luaL_optinteger(L, 3, 3);
    luaL_argcheck(L, minutes >= 1 && minutes <= 10, 3, "a game lasts 1 to 10 minutes");
    difficulty = luaL_optinteger(L, 4, 2);
    luaL_argcheck(L, difficulty >= 1 && difficulty <= 3, 4, "the bots' difficulty is 1 to 3");
    powerups = lua_isnoneornil(L, 5) ? 1 : lua_isboolean(L, 5) ? lua_toboolean(L, 5) : luaL_checkinteger(L, 5) != 0;
    style = luaL_optinteger(L, 6, 0);
    luaL_argcheck(L, style == 0 || style == 1, 6, "the style is 0 (arcade) or 1 (sim)");
    luaL_argcheck(L, style == 0 || minutes <= 5, 3, "a quarter lasts 1 to 5 minutes");
    fouls = lua_isnoneornil(L, 7) ? 1 : lua_isboolean(L, 7) ? lua_toboolean(L, 7) : luaL_checkinteger(L, 7) != 0;
    G64SetHoops(1, (int)size, (int)minutes, (int)difficulty, powerups);
    G64SetHoopsStyle((int)style, fouls);
    return 0;
}

/* A team from a script: 0 RED or 1 BLUE. */
static int team_arg(lua_State *L, int i) {
    lua_Integer t = luaL_checkinteger(L, i);
    luaL_argcheck(L, t == 0 || t == 1, i, "a team is 0 (RED) or 1 (BLUE)");
    return (int)t;
}

/* game.hoops_score(team): the team's points. */
static int api_hoops_score(lua_State *L) {
    lua_pushinteger(L, G64HoopsScore(team_arg(L, 1)));
    return 1;
}

/* game.hoops_clock(): the frames left in the game. */
static int api_hoops_clock(lua_State *L) {
    lua_pushinteger(L, G64HoopsClock());
    return 1;
}

/* game.hoops_shot_clock(): the frames left on the shot clock. */
static int api_hoops_shot_clock(lua_State *L) {
    lua_pushinteger(L, G64HoopsShotClock());
    return 1;
}

/* game.hoops_phase(): 0 off, 1 tip-off, 2 play, 3 after a basket, 4 game over, 5 play in overtime, 6 free throws and
   7 a break between periods (the sim). */
static int api_hoops_phase(lua_State *L) {
    lua_pushinteger(L, G64HoopsPhase());
    return 1;
}

/* game.hoops_team(p): player p's team, 0 or 1, or -1 for a player on no team. */
static int api_hoops_team(lua_State *L) {
    lua_pushinteger(L, G64HoopsTeam(player_arg(L, 1)));
    return 1;
}

/* game.hoops_event(): the latest event's kind, player (-1 for a bot), team, value and frame. Kind 0 is none. */
static int api_hoops_event(lua_State *L) {
    int player = -1, team = -1, value = 0, frame = 0;
    int kind = G64HoopsEvent(&player, &team, &value, &frame);
    lua_pushinteger(L, kind);
    lua_pushinteger(L, player);
    lua_pushinteger(L, team);
    lua_pushinteger(L, value);
    lua_pushinteger(L, frame);
    return 5;
}

/* game.hoops_period(): the sim's period, 1 to 4, then 5 and up for the overtimes; 0 in the arcade or off. */
static int api_hoops_period(lua_State *L) {
    lua_pushinteger(L, G64HoopsPeriod());
    return 1;
}

/* game.hoops_fouls(team): the team's fouls in this period (the sim). */
static int api_hoops_fouls(lua_State *L) {
    lua_pushinteger(L, G64HoopsFouls(team_arg(L, 1)));
    return 1;
}

/* game.hoops_has_ball(p): true while player p holds the match ball. */
static int api_hoops_has_ball(lua_State *L) {
    lua_pushboolean(L, G64HoopsHasBall(player_arg(L, 1)));
    return 1;
}

static const luaL_Reg hoopsApi[] = {{"hoops", api_hoops},
                                    {"hoops_score", api_hoops_score},
                                    {"hoops_clock", api_hoops_clock},
                                    {"hoops_shot_clock", api_hoops_shot_clock},
                                    {"hoops_phase", api_hoops_phase},
                                    {"hoops_team", api_hoops_team},
                                    {"hoops_event", api_hoops_event},
                                    {"hoops_has_ball", api_hoops_has_ball},
                                    {"hoops_period", api_hoops_period},
                                    {"hoops_fouls", api_hoops_fouls},
                                    {NULL, NULL}};

/* ---- Calls for Glod (docs/scripts.md, "Calls for Glod"; weemitt's g64pod.c) */

void G64SetPod(int on, int laps);
void G64SetPodBots(int bots, int skill);
void G64SetPodLine(const float *pts, int count, int loop);
void G64SetPodDecks(const float *d, int count);
void G64SetPodRoad(int on);
void G64SetPodCuts(const float *v, int count);
void G64SetPodPick(int seconds, unsigned int open);
void G64SetPodRacer(int player, int racer, const int *bonus);
int G64PodLastPick(int player, int racer);
void G64SetPodMode(int mode);
void G64SetPodParts(int cap);
void G64SetPodCheats(unsigned int bits);
void G64SetPodMirror(int on);
void G64SetPodBag(int on);
int G64PodPhase(void);
void G64SetPodAuto(int seconds);
int G64PodNextDue(void);
void G64PodRequestNext(int level);

/* game.pod(on, laps, bots, difficulty): with true, the race runs in this level, with 1 to 9 laps (3), 0 to 15
   computer racers (0) of difficulty 1 to 4 (2). With false it stops, and the gloves come back where their pods are. */
static int api_pod(lua_State *L) {
    lua_Integer laps, bots, skill;
    luaL_checkany(L, 1);
    if (!lua_toboolean(L, 1)) {
        G64SetPod(0, 3);
        return 0;
    }
    laps = luaL_optinteger(L, 2, 3);
    luaL_argcheck(L, laps >= 1 && laps <= 9, 2, "a race has 1 to 9 laps");
    bots = luaL_optinteger(L, 3, 0);
    luaL_argcheck(L, bots >= 0 && bots <= 15, 3, "0 to 15 computer racers");
    skill = luaL_optinteger(L, 4, 2);
    luaL_argcheck(L, skill >= 1 && skill <= 4, 4, "a difficulty from 1 to 4");
    G64SetPodBots((int)bots, (int)skill - 1);
    G64SetPod(1, (int)laps);
    return 0;
}

/* game.pod_line(points, loop): the racing line, as x, y, z and half width for each point, 2 to 256 points. loop is
   true for a lap track (the default). A race takes the line before its grid; later calls change nothing. */
static int api_pod_line(lua_State *L) {
    static float pts[256 * 4];
    lua_Integer n, k;
    luaL_checktype(L, 1, LUA_TTABLE);
    n = (lua_Integer)lua_rawlen(L, 1);
    luaL_argcheck(L, n % 4 == 0 && n >= 8 && n <= 256 * 4, 1, "4 numbers a point, 2 to 256 points");
    for (k = 0; k < n; k++) {
        lua_Number v;
        lua_rawgeti(L, 1, k + 1);
        v = luaL_checknumber(L, -1);
        lua_pop(L, 1);
        luaL_argcheck(L, v > -1.0e6 && v < 1.0e6, 1, "a number from -1000000 to 1000000");
        pts[k] = (float)v;
    }
    G64SetPodLine(pts, (int)(n / 4), lua_isnoneornil(L, 2) ? 1 : lua_toboolean(L, 2));
    return 0;
}

/* game.pod_road(on): the next racing line is a road. The race's floor and walls are the line's, not the level's. A
   line is a road only when each point is within 30000 of 0 on each axis and has a half width of 60 to 1000. Call it
   before game.pod_line. */
static int api_pod_road(lua_State *L) {
    G64SetPodRoad(lua_toboolean(L, 1));
    return 0;
}

/* game.pod_decks(decks): the track's bridges and ramps, 7 numbers each: both ends' x, y, z, then the half width. 0 to
   48 decks. A race takes them before its grid; later calls change nothing. */
static int api_pod_decks(lua_State *L) {
    static float d[48 * 7];
    lua_Integer n, k;
    luaL_checktype(L, 1, LUA_TTABLE);
    n = (lua_Integer)lua_rawlen(L, 1);
    luaL_argcheck(L, n % 7 == 0 && n <= 48 * 7, 1, "7 numbers a deck, 0 to 48 decks");
    for (k = 0; k < n; k++) {
        lua_Number v;
        lua_rawgeti(L, 1, k + 1);
        v = luaL_checknumber(L, -1);
        lua_pop(L, 1);
        luaL_argcheck(L, v > -1.0e6 && v < 1.0e6, 1, "a number from -1000000 to 1000000");
        d[k] = (float)v;
    }
    G64SetPodDecks(d, (int)(n / 7));
    return 0;
}

/* game.pod_cuts(cuts): the track's shortcuts, 3 numbers each: the line's point where one leaves the line and the
   point where it comes back (counted from 0, whole numbers), then its half width. 0 to 8 shortcuts. A race takes them
   after the line and before its grid; later calls change nothing. */
static int api_pod_cuts(lua_State *L) {
    static float v[8 * 3];
    lua_Integer n, k;
    luaL_checktype(L, 1, LUA_TTABLE);
    n = (lua_Integer)lua_rawlen(L, 1);
    luaL_argcheck(L, n % 3 == 0 && n <= 8 * 3, 1, "3 numbers a shortcut, 0 to 8 shortcuts");
    for (k = 0; k < n; k++) {
        lua_Number x;
        lua_rawgeti(L, 1, k + 1);
        x = luaL_checknumber(L, -1);
        lua_pop(L, 1);
        luaL_argcheck(L, x >= 0 && x <= 1000, 1, "a number from 0 to 1000");
        luaL_argcheck(L, k % 3 == 2 || x == (lua_Number)(lua_Integer)x, 1, "a point's number is whole");
        v[k] = (float)x;
    }
    G64SetPodCuts(v, (int)(n / 3));
    return 0;
}

/* game.pod_pick(seconds, open, start): the racer select before the next grid, 0 to 60 seconds (0 for none). open is the
   racers that may be picked, as bits of the roster's 24 (0 or left out for the roster's open racers). start is left out
   or a table of 16 numbers, the racer at which each player's select starts: 1 to 24, or 0 for the one it has. Gives such
   a table with the racer of each player's last select in this level. */
static int api_pod_pick(lua_State *L) {
    lua_Integer seconds = luaL_checkinteger(L, 1), open = luaL_optinteger(L, 2, 0), v;
    int start[16], k, more = !lua_isnoneornil(L, 3);
    luaL_argcheck(L, seconds >= 0 && seconds <= 60, 1, "0 to 60 seconds");
    luaL_argcheck(L, open >= 0 && open < (1 << 24), 2, "bits of 24 racers");
    if (more) {
        luaL_checktype(L, 3, LUA_TTABLE);
        luaL_argcheck(L, lua_rawlen(L, 3) == 16, 3, "16 numbers");
    }
    for (k = 0; k < 16; k++) {
        start[k] = -1;
        if (more) {
            lua_rawgeti(L, 3, k + 1);
            v = luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            luaL_argcheck(L, v >= 0 && v <= 24, 3, "each from 0 to 24");
            start[k] = (int)v - 1;
        }
    }
    G64SetPodPick((int)seconds, (unsigned int)open);
    lua_createtable(L, 16, 0);
    for (k = 0; k < 16; k++) {
        lua_pushinteger(L, G64PodLastPick(k, start[k]) + 1);
        lua_rawseti(L, -2, k + 1);
    }
    return 1;
}

/* game.pod_racer(player, racer, bonus): fixes a player's racer (0 to 23, or -1 for none) for the next grid. bonus is
   left out or a table of 7 numbers, each stat's bonus from the parts, 0 to 60 (the roster's order: top speed,
   acceleration, turning, traction, air brake, cooling, repair). The racer select skips that player. */
static int api_pod_racer(lua_State *L) {
    lua_Integer player = luaL_checkinteger(L, 1), racer = luaL_checkinteger(L, 2), k;
    int bonus[7] = {0, 0, 0, 0, 0, 0, 0};
    luaL_argcheck(L, player >= 0 && player < 16, 1, "a player from 0 to 15");
    luaL_argcheck(L, racer >= -1 && racer < 24, 2, "a racer from 0 to 23, or -1");
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        luaL_argcheck(L, lua_rawlen(L, 3) == 7, 3, "7 numbers");
        for (k = 0; k < 7; k++) {
            lua_Integer v;
            lua_rawgeti(L, 3, k + 1);
            v = luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            luaL_argcheck(L, v >= 0 && v <= 60, 3, "each from 0 to 60");
            bonus[k] = (int)v;
        }
    }
    G64SetPodRacer((int)player, (int)racer, bonus);
    return 0;
}

/* game.pod_mode(mode): the next race's mode: 0 the race, 1 Garib Dash, 2 Ball Run, 3 Last Glove, 4 a watched race
   of 16 computer racers. */
static int api_pod_mode(lua_State *L) {
    lua_Integer mode = luaL_checkinteger(L, 1);
    luaL_argcheck(L, mode >= 0 && mode <= 4, 1, "a mode from 0 to 4");
    G64SetPodMode((int)mode);
    return 0;
}

/* game.pod_parts(cap): the highest grade, 1 to 6, at which a part of a player's pick from the session counts. 1
   makes every pick's parts stock; 6 counts them as they are. */
static int api_pod_parts(lua_State *L) {
    lua_Integer cap = luaL_checkinteger(L, 1);
    luaL_argcheck(L, cap >= 1 && cap <= 6, 1, "a grade from 1 to 6");
    G64SetPodParts((int)cap);
    return 0;
}

/* game.pod_cheats(bits): the players' cheats, 0 to 31. 1 engines that take no wear, 2 boost without heat, 4 the
   autopilot, 8 big pilots, 16 the racing line drawn ahead. */
static int api_pod_cheats(lua_State *L) {
    lua_Integer bits = luaL_checkinteger(L, 1);
    luaL_argcheck(L, bits >= 0 && bits <= 31, 1, "bits from 0 to 31");
    G64SetPodCheats((unsigned int)bits);
    return 0;
}

/* game.pod_bag(on): true hides a garib bag off the line in the next race. */
static int api_pod_bag(lua_State *L) {
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    G64SetPodBag(lua_toboolean(L, 1));
    return 0;
}

/* game.pod_mirror(on): true mirrors the track. */
static int api_pod_mirror(lua_State *L) {
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    G64SetPodMirror(lua_toboolean(L, 1));
    return 0;
}

/* game.pod_phase(): 0 off, 1 the gloves are parked, 2 the countdown, 3 the race, 4 its end, 5 the racer select. */
static int api_pod_phase(lua_State *L) {
    lua_pushinteger(L, G64PodPhase());
    return 1;
}

/* game.pod_auto(seconds): the results board counts this many seconds down from the race's end, 0 to 120; 0 for no
   count. */
static int api_pod_auto(lua_State *L) {
    lua_Integer n = luaL_checkinteger(L, 1);
    luaL_argcheck(L, n >= 0 && n <= 120, 1, "seconds from 0 to 120");
    G64SetPodAuto((int)n);
    return 0;
}

/* game.pod_over(): true once the seconds of game.pod_auto have passed since the race's end. */
static int api_pod_over(lua_State *L) {
    lua_pushboolean(L, G64PodNextDue());
    return 1;
}

/* game.pod_next(level): asks the host to send every player to the level, 0 to 39. The players move a few frames
   later. Gives false in the script's first run. */
static int api_pod_next(lua_State *L) {
    lua_Integer level = luaL_checkinteger(L, 1);
    luaL_argcheck(L, level >= 0 && level <= 39, 1, "a level from 0 to 39");
    if (luaLoading) {
        lua_pushboolean(L, 0);
        return 1;
    }
    G64PodRequestNext((int)level);
    lua_pushboolean(L, 1);
    return 1;
}

static const luaL_Reg podApi[] = {{"pod_auto", api_pod_auto}, {"pod_over", api_pod_over}, {"pod_next", api_pod_next},
                                     {"pod", api_pod}, {"pod_phase", api_pod_phase}, {"pod_line", api_pod_line}, {"pod_decks", api_pod_decks}, {"pod_road", api_pod_road},
                                     {"pod_cuts", api_pod_cuts}, {"pod_pick", api_pod_pick},
                                     {"pod_racer", api_pod_racer}, {"pod_mode", api_pod_mode},
                                     {"pod_parts", api_pod_parts}, {"pod_cheats", api_pod_cheats},
                                     {"pod_mirror", api_pod_mirror}, {"pod_bag", api_pod_bag}, {NULL, NULL}};

static int api_log(lua_State *L);

static const luaL_Reg api[] = {{"frame", api_frame}, {"custom", api_custom}, {"clock", api_clock}, {"clock_stop", api_clock_stop},         {"level", api_level},   {"has_player", api_has_player},
                               {"pos", api_pos},             {"place", api_place},   {"log", api_log},
                               {"ball_pos", api_ball_pos},   {"ball_type", api_ball_type},
                               {"garibs", api_garibs},       {"health", api_health}, {"lives", api_lives},
                               {"level_garibs", api_level_garibs},
                               {"enemy_count", api_enemy_count}, {"enemy", api_enemy},
                               {"hud_text", api_hud_text},   {"hud_box", api_hud_box}, {"hud_clear", api_hud_clear},
                               {"spawn_enemy", api_spawn_enemy}, {"move_enemy", api_move_enemy},
                               {"remove_enemy", api_remove_enemy}, {"platform_count", api_platform_count},
                               {"platform", api_platform},   {"move_platform", api_move_platform},
                               {"pickup_count", api_pickup_count}, {"pickup", api_pickup},
                               {"remove_pickup", api_remove_pickup}, {"move_pickup", api_move_pickup},
                               {"random", api_random},       {"hurt", api_hurt},
                               {"set_health", api_set_health}, {"show", api_show},
                               {"add_life", api_add_life},   {"spawn_pickup", api_spawn_pickup},
                               {"session", api_session},     {"add_session", api_add_session},
                               {"option", api_option},
                               {"var", api_var},             {"set_var", api_set_var},
                               {"kill", api_kill},           {"dying", api_dying},
                               {"checkpoint", api_checkpoint}, {"to_start", api_to_start},
                               {"exit_pos", api_exit_pos},   {"lock_exit", api_lock_exit},
                               {"set_surface", api_set_surface},
                               {"clone", api_clone},         {"clone_pos", api_clone_pos},
                               {"garib_count", api_garib_count}, {"garib", api_garib},
                               {"tint_garib", api_tint_garib},
                               {"first_person", api_first_person}, {"look", api_look},
                               {"bot", api_bot},             {"press", api_press},
                               {"walk", api_walk},           {"aim", api_aim},
                               {"ball_forms", api_ball_forms}, {"power_ball", api_power_ball},
                               {"boost", api_boost},
                               {NULL, NULL}};

/* ---- Calls for the extra game modes (docs/scripts.md, "Calls for the extra game modes"): Lava Waves, Hot Floor,
   Shrinking World and Chaos in packs-extra/. The game's side is weemitt's g64chaos.c. */

void G64ChaosRequestScale(int x, int y, int z);
int G64ScaleGet(int axis);
void G64ChaosLowGravity(int on);
void G64ChaosReverseStick(int on);
void G64ChaosSlippery(int on);
void G64ChaosFastEnemies(int on);
int G64ChaosBigGlove(int p, int frames);
int G64ChaosOnGround(int p);
void G64ChaosGravity(int percent);
void G64ChaosEnemySpeed(int kind);
int G64ChaosSpell(int p, int kind, int frames);
void G64ChaosMoveScale(int speed, int jump, int ball);
void G64ChaosNoHurt(int on);
void G64ChaosCheat(int num, int on);
void G64ChaosInput(int kind);
int G64ChaosRedLight(void);
void G64ChaosSetView(int kind, unsigned int rgb);

/* game.scale(): the level's scale in hundredths, as the map scaler has it: three whole numbers x, y, z. */
static int api_scale(lua_State *L) {
    lua_pushinteger(L, G64ScaleGet(0));
    lua_pushinteger(L, G64ScaleGet(1));
    lua_pushinteger(L, G64ScaleGet(2));
    return 3;
}

/* A factor of a scale from a script: 25 to 300 hundredths. */
static int scale_arg(lua_State *L, int i, lua_Integer def) {
    lua_Integer v = luaL_optinteger(L, i, def);
    luaL_argcheck(L, v >= 25 && v <= 300, i, "a scale is 25 to 300 hundredths");
    return (int)v;
}

/* game.set_scale(s) or game.set_scale(x, y, z): asks the host for the session's scale, in hundredths. Every level of
   the session starts again at it, as the map scaler's /scale does. Gives false in the script's first run. */
static int api_set_scale(lua_State *L) {
    int x = scale_arg(L, 1, 100);
    int y = scale_arg(L, 2, x), z = scale_arg(L, 3, x);
    if (luaLoading) {
        lua_pushboolean(L, 0);
        return 1;
    }
    G64ChaosRequestScale(x, y, z);
    lua_pushboolean(L, 1);
    return 1;
}

/* game.on_ground(p): true while player p's glove stands on something. */
static int api_on_ground(lua_State *L) {
    int r = G64ChaosOnGround(player_arg(L, 1));
    if (r < 0) {
        return 0;
    }
    lua_pushboolean(L, r);
    return 1;
}

/* game.low_gravity(on), game.reverse_stick(on), game.slippery(on), game.fast_enemies(on): an effect for the whole
   level, on or off. */
static int api_low_gravity(lua_State *L) {
    luaL_checkany(L, 1);
    G64ChaosLowGravity(lua_toboolean(L, 1));
    return 0;
}

/* game.reverse_stick(on): with true, every player's stick and d-pad point the other way. */
static int api_reverse_stick(lua_State *L) {
    luaL_checkany(L, 1);
    G64ChaosReverseStick(lua_toboolean(L, 1));
    return 0;
}

/* game.slippery(on): with true, every ground is as slippery as the game's ice. Water, ground that kills and ground
   that hurts stay as they are. false gives every ground its own slip back. */
static int api_slippery(lua_State *L) {
    luaL_checkany(L, 1);
    G64ChaosSlippery(lua_toboolean(L, 1));
    return 0;
}

/* game.fast_enemies(on): with true, the enemies run twice in each frame: they move, turn and attack faster. */
static int api_fast_enemies(lua_State *L) {
    luaL_checkany(L, 1);
    G64ChaosFastEnemies(lua_toboolean(L, 1));
    return 0;
}

/* game.big_glove(p, frames): the game's Hercules spell for player p, 1 to 30000 frames. Gives true when it began. */
static int api_big_glove(lua_State *L) {
    int p = player_arg(L, 1);
    lua_Integer frames = luaL_checkinteger(L, 2);
    luaL_argcheck(L, frames >= 1 && frames <= 30000, 2, "a spell lasts 1 to 30000 frames");
    lua_pushboolean(L, G64PlayerInLevel(p) && G64ChaosBigGlove(p, (int)frames));
    return 1;
}

/* game.gravity(percent): the level's gravity in percent of its own: 25, 50, 100, 200 or 400. */
static int api_gravity(lua_State *L) {
    lua_Integer v = luaL_checkinteger(L, 1);
    luaL_argcheck(L, v == 25 || v == 50 || v == 100 || v == 200 || v == 400, 1,
                  "the gravity is 25, 50, 100, 200 or 400 percent");
    G64ChaosGravity((int)v);
    return 0;
}

/* game.enemy_speed(kind): how often the enemies run in each frame. The names are in g64chaos.h's order. */
static int api_enemy_speed(lua_State *L) {
    static const char *const kinds[] = {"normal", "frozen", "slow", "fast", "hyper", NULL};
    G64ChaosEnemySpeed(luaL_checkoption(L, 1, NULL, kinds));
    return 0;
}

/* game.spell(p, kind, frames): one of the game's spells for player p, 1 to 30000 frames, or 0 to end it now. Gives
   true when it began now. */
static int api_spell(lua_State *L) {
    static const char *const kinds[] = {"hercules", "speed", "frog", "boomerang", "vanish", NULL};
    int p = player_arg(L, 1);
    int kind = luaL_checkoption(L, 2, NULL, kinds);
    lua_Integer frames = luaL_checkinteger(L, 3);
    luaL_argcheck(L, frames >= 0 && frames <= 30000, 3, "a spell lasts 0 to 30000 frames");
    lua_pushboolean(L, G64PlayerInLevel(p) && G64ChaosSpell(p, kind, (int)frames));
    return 1;
}

/* A percent of a glove's moves: 25 to 200. */
static int move_arg(lua_State *L, int i) {
    lua_Integer v = luaL_optinteger(L, i, 100);
    luaL_argcheck(L, v >= 25 && v <= 200, i, "a move's percent is 25 to 200");
    return (int)v;
}

/* game.move_scale(speed, jump, ball): every glove's moves in percent of the game's own. game.move_scale() gives
   them back. */
static int api_move_scale(lua_State *L) {
    int speed = move_arg(L, 1), jump = move_arg(L, 2), ball = move_arg(L, 3);
    G64ChaosMoveScale(speed, jump, ball);
    return 0;
}

/* game.no_hurt(on): while on, nothing hurts a glove. A fall still kills it. */
static int api_no_hurt(lua_State *L) {
    luaL_checkany(L, 1);
    G64ChaosNoHurt(lua_toboolean(L, 1));
    return 0;
}

/* game.cheat_effect(kind, on): BIG BALL, FISH EYE or MAD GARIBS of the game's cheats, for everyone, quietly. Off
   turns it off only when this call turned it on. */
static int api_cheat_effect(lua_State *L) {
    static const char *const kinds[] = {"big_ball", "fish_eye", "mad_garibs", NULL};
    static const int nums[] = {9, 10, 13};
    int kind = luaL_checkoption(L, 1, NULL, kinds);
    luaL_checkany(L, 2);
    G64ChaosCheat(nums[kind], lua_toboolean(L, 2));
    return 0;
}

/* game.input(kind): how every player's controller reaches the game. The names are in g64chaos.h's order. */
static int api_input(lua_State *L) {
    static const char *const kinds[] = {"none",     "swap_ab", "swap_bz",   "invert_x",  "invert_y", "sideways",
                                        "drift",    "lag",     "ghost",     "no_a",      "no_b",     "hiccups",
                                        "tiptoe",   "full",    "dpad",      "no_c",      "spin",     "auto_run",
                                        "sticky",   "shuffle", "stutter",   "bunny",     "eight",    "red_light",
                                        "no_z",     NULL};
    G64ChaosInput(luaL_checkoption(L, 1, NULL, kinds));
    return 0;
}

/* game.red_light(): true while Red Light's light is red. */
static int api_red_light(lua_State *L) {
    lua_pushboolean(L, G64ChaosRedLight());
    return 1;
}

/* game.view(kind), game.view("tint", color): what every machine draws. The names are in g64chaos.h's order. */
static int api_view(lua_State *L) {
    static const char *const kinds[] = {"none",        "mirror",      "upside_down", "roll",         "tilt",
                                        "zoom",        "far",         "close",       "bird",         "worm",
                                        "spin",        "shake",       "sway",        "tint",         "no_hud",
                                        "sleepy",      "lights_out",  "tiny_gloves", "huge_gloves",  "flat_gloves",
                                        "long_gloves", "tiny_balls",  "no_gloves",   "giant_enemies", "tiny_enemies",
                                        "no_enemies",  "flat_enemies", "rainbow",    "wobbly",       NULL};
    int kind = luaL_checkoption(L, 1, NULL, kinds);
    unsigned int rgb = 0;
    if (strcmp(kinds[kind], "tint") == 0)
        rgb = color_arg(L, 2, 0xFF0000);
    G64ChaosSetView(kind, rgb);
    return 0;
}

static const luaL_Reg chaosApi[] = {{"scale", api_scale},
                                    {"gravity", api_gravity},
                                    {"enemy_speed", api_enemy_speed},
                                    {"spell", api_spell},
                                    {"move_scale", api_move_scale},
                                    {"no_hurt", api_no_hurt},
                                    {"cheat_effect", api_cheat_effect},
                                    {"input", api_input},
                                    {"red_light", api_red_light},
                                    {"view", api_view},
                                    {"set_scale", api_set_scale},
                                    {"on_ground", api_on_ground},
                                    {"low_gravity", api_low_gravity},
                                    {"reverse_stick", api_reverse_stick},
                                    {"slippery", api_slippery},
                                    {"fast_enemies", api_fast_enemies},
                                    {"big_glove", api_big_glove},
                                    {NULL, NULL}};

/* ---- The sandbox */

/* What a script must not reach: files, other code, the collector's controls, and anything whose result depends on
   the machine (the C library's transcendental functions, random numbers, the text of an address). */
static void remove_field(lua_State *L, const char *table, const char *name) {
    if (table != NULL) {
        lua_getglobal(L, table);
    } else {
        lua_pushglobaltable(L);
    }
    lua_pushnil(L);
    lua_setfield(L, -2, name);
    lua_pop(L, 1);
}

static void count_hook(lua_State *L, lua_Debug *ar);

/* The work is used up. From here the hook runs at every step of Lua and raises an error each time, and nothing
   new is allocated. A script that catches the error with pcall gets it again at its next step, so the call ends. */
static void spent(void) {
    luaBudget = 0;
    if (luaState != NULL) {
        lua_sethook(luaState, count_hook, LUA_MASKCOUNT | LUA_MASKCALL, 1);
    }
}

static void count_hook(lua_State *L, lua_Debug *ar) {
    /* A call costs CALL_COST units, whether the function is Lua or C. Some calls do much more than one step of Lua:
       a pcall whose function fails builds an error text each time. */
    int cost = ar->event == LUA_HOOKCOUNT ? HOOK_EVERY : CALL_COST;
    if (luaBudget > cost) {
        luaBudget -= cost;
        return;
    }
    spent();
    luaL_error(L, "the script ran too long");
}

/* Work that a function of this file does outside Lua's steps. */
static void spend(lua_State *L, unsigned long long cost) {
    if (luaBudget <= 0 || cost >= (unsigned long long)luaBudget) {
        spent();
        luaL_error(L, "the script ran too long");
    }
    luaBudget -= (long long)cost;
}

/* How many times a script of this game has stopped, and the log's line of the last stop. The online program shows
   that line to the player (G64LuaStops). A new game starts with none. Nothing in the game reads them. */
static unsigned int luaStops;
static char luaStopLine[200];

unsigned int G64LuaStops(void) {
    return luaStops;
}

const char *G64LuaStopLine(void) {
    return luaStopLine;
}

/* A text for the log from a script: its printable characters, cut to one line. */
static void log_text(const char *what, const char *s, size_t n) {
    char line[200];
    size_t i;
    for (i = 0; i < n && i + 1 < sizeof line; i++) {
        line[i] = s[i] >= 32 && s[i] < 127 ? s[i] : '?';
    }
    line[i] = 0;
    if (luaScriptCount > 1) {
        port_log("script %d: %s%s", (int)(S - luaScripts) + 1, what, line);
        snprintf(luaStopLine, sizeof luaStopLine, "script %d: %.60s%.120s", (int)(S - luaScripts) + 1, what, line);
    } else {
        port_log("script: %s%s", what, line);
        snprintf(luaStopLine, sizeof luaStopLine, "script: %.60s%.120s", what, line);
    }
}

/* game.log(text): a line for the program's log, cut to one line of printable characters. It's for the eyes only:
   nothing in the game reads it. */
static int api_log(lua_State *L) {
    size_t n = 0;
    const char *s = luaL_checklstring(L, 1, &n);
    log_text("", s, n);
    return 0;
}

/* Calls the wrapped function of Lua's library (this function's first upvalue) with the arguments on the stack. */
static int call_wrapped(lua_State *L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    return lua_gettop(L);
}

/* string.format without the conversions whose text differs between machines: %p gives an address, %a and %q
   write a number in a form that the Windows and Linux C libraries spell differently, and %s of a table or a
   function gives its address. */
static int safe_format(lua_State *L) {
    size_t n = 0, i;
    const char *f = luaL_checklstring(L, 1, &n);
    int arg = 1;
    for (i = 0; i < n; i++) {
        if (f[i] != '%') {
            continue;
        }
        i++;
        if (i < n && f[i] == '%') {
            continue;
        }
        while (i < n && f[i] != 0 && strchr("-+ #0123456789.", f[i]) != NULL) {
            i++;
        }
        if (i >= n) {
            break;
        }
        arg++;
        if (f[i] == 'p' || f[i] == 'a' || f[i] == 'A' || f[i] == 'q') {
            return luaL_error(L, "string.format has no %%%c here", f[i]);
        }
        if (f[i] == 's' && lua_type(L, arg) != LUA_TSTRING && lua_type(L, arg) != LUA_TNUMBER) {
            return luaL_argerror(L, arg, "%s takes a text or a number");
        }
    }
    return call_wrapped(L);
}

/* string.find for plain text only. Lua's patterns can take a time that grows without limit in one call, which the
   count of steps doesn't see. The search counts as work. */
static int safe_find(lua_State *L) {
    size_t ls = 0, lp = 0;
    lua_Integer init = luaL_optinteger(L, 3, 1);
    luaL_checklstring(L, 1, &ls);
    luaL_checklstring(L, 2, &lp);
    spend(L, (unsigned long long)ls * (1 + lp / 64));
    lua_settop(L, 2);
    lua_pushinteger(L, init);
    lua_pushboolean(L, 1);
    return call_wrapped(L);
}

/* string.rep. Lua's own loops once for each copy even when the text and the separator are both empty. */
static int safe_rep(lua_State *L) {
    size_t l = 0, lsep = 0;
    luaL_checklstring(L, 1, &l);
    luaL_checkinteger(L, 2);
    luaL_optlstring(L, 3, "", &lsep);
    if (l + lsep == 0) {
        lua_pushliteral(L, "");
        return 1;
    }
    return call_wrapped(L);
}

/* The table library for plain tables only. With a metatable, a table can claim any length and answer every read
   from a C function, and Lua's own then loops that many times in one call, which the count of steps doesn't see. */
static int safe_table(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    if (lua_getmetatable(L, 1)) {
        return luaL_argerror(L, 1, "a table with a metatable can't be used here");
    }
    return call_wrapped(L);
}

/* setmetatable without __gc. Lua runs such a function when it frees the object, with the count of steps off. */
static int safe_setmetatable(lua_State *L) {
    if (lua_type(L, 2) == LUA_TTABLE) {
        lua_pushliteral(L, "__gc");
        if (lua_rawget(L, 2) != LUA_TNIL) {
            return luaL_argerror(L, 2, "a metatable can't have __gc");
        }
        lua_pop(L, 1);
    }
    return call_wrapped(L);
}

/* Puts a function of this file around table.name (the global table when table is NULL). */
static void wrap_field(lua_State *L, const char *table, const char *name, lua_CFunction with) {
    if (table != NULL) {
        lua_getglobal(L, table);
    } else {
        lua_pushglobaltable(L);
    }
    lua_getfield(L, -1, name);
    lua_pushcclosure(L, with, 1);
    lua_setfield(L, -2, name);
    lua_pop(L, 1);
}

/* The part of the script that runs now, for the log. */
static const char *luaWhat;

/* Calls the function on the stack with no arguments, with the given work to spend. An error ends the current
   script for this game: on every machine at the same point, since they all run the same scripts on the same game.
   So does a call that used up its work, also when the script caught that error itself. The other scripts go on. */
static int call_script(lua_State *L, const char *what, long long budget) {
    int failed;
    luaBudget = budget;
    luaWhat = what;
    luaCalling = 1;
    failed = lua_pcall(L, 0, 0, 0) != LUA_OK;
    luaCalling = 0;
    if (luaBudget <= 0) {
        const char *why = "the script ran too long";
        char head[64];
        snprintf(head, sizeof head, "%s failed: ", luaWhat);
        log_text(head, why, strlen(why));
    } else if (failed) {
        size_t n = 0;
        const char *why = lua_tolstring(L, -1, &n);
        char head[64];
        snprintf(head, sizeof head, "%s failed: ", luaWhat);
        if (why == NULL) {
            why = "(no message)";
            n = strlen(why);
        }
        log_text(head, why, n);
    } else {
        return 0;
    }
    luaStops++;
    script_stop();
    return -1;
}

/* The calls that a hook may make. The others read or change a player, and inside the game's step one player's state
   is in the game's variables: such a call could read or change the wrong copy. */
static const char *const hookCalls[] = {"frame", "level", "clock", "random", "var", "session", "option", "log", NULL};

/* A call of the game table: the call itself is upvalue 1, 1 when a hook may make it is upvalue 2, and its name is
   upvalue 3. */
static int guarded_call(lua_State *L) {
    if (luaInHook && !lua_toboolean(L, lua_upvalueindex(2))) {
        return luaL_error(L, "game.%s can't be called in a hook", lua_tostring(L, lua_upvalueindex(3)));
    }
    return lua_tocfunction(L, lua_upvalueindex(1))(L);
}

/* Puts each function of the table on the stack's top behind guarded_call. */
static void guard_calls(lua_State *L) {
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_iscfunction(L, -1) && lua_type(L, -2) == LUA_TSTRING) {
            const char *name = lua_tostring(L, -2);
            int i, allowed = 0;
            for (i = 0; hookCalls[i] != NULL; i++) {
                allowed |= strcmp(hookCalls[i], name) == 0;
            }
            lua_pushvalue(L, -1);
            lua_pushboolean(L, allowed);
            lua_pushvalue(L, -4);
            lua_pushcclosure(L, guarded_call, 3);
            lua_pushvalue(L, -3);
            lua_insert(L, -2);
            lua_rawset(L, -5);
        }
        lua_pop(L, 1);
    }
}

/* What G64LuaBefore asks: the hook's name and its arguments, and what the hook gave. */
static const char *hookName;
static int hookArgs[2], hookArgCount, hookResult;

/* Calls the hook, under call_script. A hook gives false to stop the action, or a whole number to change it. */
static int hook_call(lua_State *L) {
    int i;
    hookResult = -1;
    lua_pushglobaltable(L);
    lua_pushstring(L, hookName);
    if (lua_rawget(L, -2) != LUA_TFUNCTION) {
        return 0;
    }
    for (i = 0; i < hookArgCount; i++) {
        lua_pushinteger(L, hookArgs[i]);
    }
    lua_call(L, hookArgCount, 1);
    if (lua_type(L, -1) == LUA_TBOOLEAN && !lua_toboolean(L, -1)) {
        hookResult = 0;
    } else if (lua_type(L, -1) == LUA_TNUMBER) {
        int isInt = 0;
        lua_Integer v = lua_tointegerx(L, -1, &isInt);
        if (!isInt) {
            return luaL_error(L, "%s gives false, true, nil or a whole number", hookName);
        }
        hookResult = v < 0 ? 0 : v > 1000 ? 1000 : (int)v;
    }
    return 0;
}

/* From the game, inside its step, before an action: calls the script's hook of that name with n numbers, a and b.
   Returns -1 when the action goes on as it is (no script, no such hook, a hook that gave nil or true, or a script
   that stopped in it), 0 when the hook stopped it, and otherwise the whole number the hook gave, from 1 to 1000.
   A hook doesn't run for what the script itself does through a call, such as game.hurt. The frame's hooks of a
   script share its part of HOOK_BUDGET: a hook that uses up the rest stops the script. With more than one script,
   the hooks run in the scripts' order, and the first that answers (stops or changes the action) decides: the
   scripts after it aren't asked. */
int G64LuaBefore(const char *name, int a, int b, int n) {
    int k, result = -1;
    if (luaCalling || luaInHook) {
        return -1;
    }
    for (k = 0; k < luaScriptCount && result == -1; k++) {
        lua_State *L;
        S = &luaScripts[k];
        L = luaState;
        if (L == NULL) {
            continue;
        }
        hookName = name;
        hookArgs[0] = a;
        hookArgs[1] = b;
        hookArgCount = n;
        luaInHook = 1;
        lua_pushcfunction(L, hook_call);
        if (call_script(L, name, luaHookWork > 0 ? luaHookWork : 1) == 0) {
            luaHookWork = luaBudget;
            result = hookResult;
        }
        luaInHook = 0;
    }
    S = &luaScripts[0];
    return result;
}

/* The script's source for load_script. */
static const char *loadSource;
static unsigned int loadSize;

/* Builds the sandbox, then compiles and runs the script's text. It runs under call_script: an error anywhere in
   it, a memory error too, ends there. */
static int load_script(lua_State *L) {
    static const char *const base_out[] = {"collectgarbage", "dofile", "load",  "loadfile",
                                           "print",          "tostring", "warn", NULL};
    static const char *const math_out[] = {"random", "randomseed", "sin",  "cos", "tan", "asin",
                                           "acos",   "atan",       "exp",  "log", NULL};
    /* dump gives compiled code. pack, unpack and packsize depend on the sizes of the machine's C types. match,
       gmatch and gsub take patterns (safe_find). */
    static const char *const string_out[] = {"dump", "pack", "unpack", "packsize", "match", "gmatch", "gsub", NULL};
    int i;
    luaL_requiref(L, "_G", luaopen_base, 1);
    luaL_requiref(L, "table", luaopen_table, 1);
    luaL_requiref(L, "string", luaopen_string, 1);
    luaL_requiref(L, "math", luaopen_math, 1);
    lua_pop(L, 4);
    for (i = 0; base_out[i] != NULL; i++) {
        remove_field(L, NULL, base_out[i]);
    }
    for (i = 0; math_out[i] != NULL; i++) {
        remove_field(L, "math", math_out[i]);
    }
    for (i = 0; string_out[i] != NULL; i++) {
        remove_field(L, "string", string_out[i]);
    }
    /* table.move walks a range of any size in one call. */
    remove_field(L, "table", "move");
    wrap_field(L, "string", "format", safe_format);
    wrap_field(L, "string", "find", safe_find);
    wrap_field(L, "string", "rep", safe_rep);
    {
        static const char *const plain[] = {"insert", "remove", "sort", "concat", "unpack", NULL};
        for (i = 0; plain[i] != NULL; i++) {
            wrap_field(L, "table", plain[i], safe_table);
        }
    }
    wrap_field(L, NULL, "setmetatable", safe_setmetatable);
    luaL_newlib(L, api);
    /* The extra game modes' calls (above). */
    luaL_setfuncs(L, rules_api, 0);
    /* The hide-and-seek calls (hide_api). */
    luaL_setfuncs(L, hide_api, 0);
    /* The calls for the extra game modes go into the same table. */
    luaL_setfuncs(L, chaosApi, 0);
    luaL_setfuncs(L, hunterApi, 0);
    luaL_setfuncs(L, hoopsApi, 0);
    luaL_setfuncs(L, podApi, 0);
    guard_calls(L);
    lua_setglobal(L, "game");
    lua_getglobal(L, "math");
    lua_pushcfunction(L, api_sin);
    lua_setfield(L, -2, "sin");
    lua_pushcfunction(L, api_cos);
    lua_setfield(L, -2, "cos");
    lua_pop(L, 1);
    /* Source only: a script's compiled form is never taken. */
    /* The name in the messages: an error says script.lua and the line, as g64pack check does. */
    if (luaL_loadbufferx(L, loadSource, loadSize, "=script.lua", "t") != LUA_OK) {
        return lua_error(L);
    }
    lua_call(L, 0, 0);
    return 0;
}

/* Loads and runs a script's source as the current script. Returns 0, or -1 when it doesn't load or its first run
   fails. */
static int load_one(const char *source, unsigned int size) {
    lua_State *L;
    unsigned int i;
    int r;
    L = new_state();
    if (L == NULL) {
        script_stop();
        return -1;
    }
    lua_sethook(L, count_hook, LUA_MASKCOUNT | LUA_MASKCALL, HOOK_EVERY);
    /* The random numbers start from the script's text and the level. */
    luaRandom = 14695981039346656037ull;
    for (i = 0; i < size; i++) {
        luaRandom = (luaRandom ^ (unsigned char)source[i]) * 1099511628211ull;
    }
    luaRandom ^= (unsigned long long)(unsigned int)G64Level() << 32;
    loadSource = source;
    loadSize = size;
    lua_pushcfunction(L, load_script);
    luaLoading = 1;
    r = call_script(L, "the script's start", work_share(LOAD_BUDGET));
    luaLoading = 0;
    loadSource = NULL;
    loadSize = 0;
    return r;
}

/* Compiles a script's text as load_script does, for MODS's CHECK. Nothing of it runs, and its state has
   memory of its own: the game's block isn't touched. Returns 0, or -1 with Lua's message in err. */
int G64LuaCompile(const char *source, unsigned int size, char *err, unsigned int errSize) {
    lua_State *L = luaL_newstate();
    int r = -1;
    if (L == NULL) {
        snprintf(err, errSize, "no memory for the script");
        return -1;
    }
    if (luaL_loadbufferx(L, source, size, "=script.lua", "t") == LUA_OK) {
        r = 0;
    } else {
        const char *why = lua_tostring(L, -1);
        snprintf(err, errSize, "%s", why != NULL ? why : "the script doesn't compile");
    }
    lua_close(L);
    return r;
}

/* Loads and runs a script's source, as the game's only script. Returns 0, or -1 when it doesn't load or its first
   run fails. */
int G64LuaLoad(const char *source, unsigned int size) {
    scripts_begin(1);
    return load_one(source, size);
}

/* Loads and runs n scripts, in their order. Each has its own state, its own part of the block and its own keys of
   the session's values. Returns how many loaded and ran their first run. A script that fails stops alone. */
int G64LuaLoadList(const char *const *sources, const unsigned int *sizes, int n) {
    int i, ok = 0;
    if (n < 1) {
        G64LuaReset();
        return 0;
    }
    if (n > G64_LUA_SCRIPTS) {
        n = G64_LUA_SCRIPTS;
    }
    scripts_begin(n);
    for (i = 0; i < n; i++) {
        S = &luaScripts[i];
        ok += load_one(sources[i], sizes[i]) == 0;
    }
    S = &luaScripts[0];
    return ok;
}

/* Calls the script's global function of that name with a player's number, if the script has it. The name is
   looked up without metamethods. */
static void call_event(lua_State *L, const char *name, int p) {
    lua_pushglobaltable(L);
    lua_pushstring(L, name);
    if (lua_rawget(L, -2) == LUA_TFUNCTION) {
        luaWhat = name;
        if (p >= 0) {
            lua_pushinteger(L, p);
        }
        lua_call(L, p >= 0 ? 1 : 0, 0);
    }
    lua_settop(L, 0);
}

/* The script's functions for the events of the game's step, by kind (G64LuaEvent). Kind 0 is unused. Kind 3 is a
   session event, and carries a key in the place of a player. */
static const char *const eventName[] = {NULL,        "on_garib",  "on_death",      "on_session", "on_checkpoint",
                                        "on_pickup", "on_exit",   "on_action",     "on_enemy_death"};
#define EVENT_KINDS ((int)(sizeof eventName / sizeof eventName[0]))

/* From the game, inside its step: something happened to a player. The script must not run here, since one
   player's state is in the game's variables at this point. The event waits for the next frame. */
static void add_event(Script *c, int kind, int player, int value) {
    if (c->state == NULL || c->eventCount >= EVENT_MAX) {
        return;
    }
    c->events[c->eventCount][0] = (unsigned char)kind;
    c->events[c->eventCount][1] = (unsigned char)player;
    c->events[c->eventCount][2] = (unsigned char)value;
    c->eventCount++;
}

void G64LuaEventValue(int kind, int player, int value) {
    int k;
    if (kind < 1 || kind >= EVENT_KINDS || player < 0 || (player > 15 && player != 255) || value < 0 || value > 255) {
        return;
    }
    for (k = 0; k < luaScriptCount; k++) {
        add_event(&luaScripts[k], kind, player, value);
    }
}

void G64LuaEvent(int kind, int player) {
    if (player != 255) {
        G64LuaEventValue(kind, player, 0);
    }
}

/* The session's value number key as this game has it now, or 0 (weemitt's g64nonstop.c reads the run's wins). */
unsigned int G64LuaSessionValue(int key) {
    return key >= 0 && key < SESSION_KEYS ? luaSession[key] : 0;
}

/* A session event, before a frame's step: the session's value number key is now value. The script hears of it in
   this frame, through on_session with the key. */
void G64LuaSetSession(int key, unsigned int value) {
    int k;
    if (key < 0 || key >= SESSION_KEYS || !G64LuaActive()) {
        return;
    }
    luaSession[key] = value;
    /* A script hears of its own values, by the key it names them with. An option is read with game.option when the
       script needs it. */
    for (k = 0; k < luaScriptCount; k++) {
        int own = key - luaScripts[k].keyBase;
        if (own >= 0 && own < OWN_KEYS && (k == 0 || key >= FIRST_KEYS)) {
            add_event(&luaScripts[k], 3, own, 0);
        }
    }
}

/* The glove's actions that a script hears of, by their number from G64ScriptAction (weemitt's g64players.c). */
static const char *const actionName[] = {NULL,    "jump", "double_jump", "throw",     "slap",  "air_slap", "bounce",
                                         "slam",  "lob",  "catch",       "cartwheel", "climb", "spell",    "frog_jump"};

/* Calls the script's global function of that name with two values: the whole number a, then b, or nil when
   hasB is 0. */
static void call_numbers(lua_State *L, const char *name, int a, int b, int hasB) {
    lua_pushglobaltable(L);
    lua_pushstring(L, name);
    if (lua_rawget(L, -2) == LUA_TFUNCTION) {
        luaWhat = name;
        lua_pushinteger(L, a);
        if (hasB) {
            lua_pushinteger(L, b);
        } else {
            lua_pushnil(L);
        }
        lua_call(L, 2, 0);
    }
    lua_settop(L, 0);
}

/* on_action(p, name). */
static void call_action(lua_State *L, int p, int action) {
    if (action < 1 || action >= (int)(sizeof actionName / sizeof actionName[0])) {
        return;
    }
    lua_pushglobaltable(L);
    lua_pushstring(L, "on_action");
    if (lua_rawget(L, -2) == LUA_TFUNCTION) {
        luaWhat = "on_action";
        lua_pushinteger(L, p);
        lua_pushstring(L, actionName[action]);
        lua_call(L, 2, 0);
    }
    lua_settop(L, 0);
}

/* The bits of the enemies that are alive now. */
static unsigned int enemies_alive(void) {
    unsigned int live = 0;
    int k, n = G64EnemyTotal(), kind;
    float x, y, z;
    for (k = 0; k < n && k < 32; k++) {
        if (G64EnemyState(k, &x, &y, &z, &kind) == 1) {
            live |= 1u << k;
        }
    }
    return live;
}

/* At the first frame: what the level holds now, so that the events that follow are changes from it. */
static void first_look(void) {
    int n;
    luaStarted = 1;
    luaEnemyLive = enemies_alive();
    for (n = 0; n < 100; n++) {
        luaPuzzle[n] = G64PuzzleVar(n);
    }
}

/* The events found by looking at the game: on_enemy_spawn(k) for each enemy that is alive now and wasn't, on_ball(p,
   kind) for each player whose ball changed its kind, and on_puzzle(n, value) for each puzzle variable that changed.
   A player's ball counts from the player's first frame here. now has a bit for each player in the level. */
static void look_at_game(lua_State *L, unsigned int now) {
    unsigned int live = enemies_alive(), born = live & ~luaEnemyLive;
    int k, p, v;
    luaEnemyLive = live;
    for (k = 0; k < 32; k++) {
        if (born & (1u << k)) {
            call_numbers(L, "on_enemy_spawn", k, 0, 0);
        }
    }
    for (p = 0; p < 16; p++) {
        if (!(now & (1u << p))) {
            luaBall[p] = 255;
            continue;
        }
        v = G64PlayerBallType(p);
        if (v < 0 || v > 254) {
            continue;
        }
        if (luaBall[p] != 255 && luaBall[p] != v) {
            luaBall[p] = (unsigned char)v;
            call_numbers(L, "on_ball", p, v, 1);
        }
        luaBall[p] = (unsigned char)v;
    }
    for (k = 0; k < 100; k++) {
        v = G64PuzzleVar(k);
        if (v != luaPuzzle[k]) {
            luaPuzzle[k] = v;
            call_numbers(L, "on_puzzle", k, v, 1);
        }
    }
}

/* One frame of the script: on_leave for each player who is gone since the last frame, on_join for each who is
   new, the events of the last step in their order, then on_frame. All of it runs under one call_script, and so
   within one frame's work. */
static int frame_call(lua_State *L) {
    unsigned int now = 0;
    int p;
    if (!luaStarted) {
        first_look();
        call_event(L, "on_start", -1);
    }
    for (p = 0; p < 16; p++) {
        if (G64PlayerInLevel(p)) {
            now |= 1u << p;
        }
    }
    for (p = 0; p < 16; p++) {
        if ((luaSeen & ~now) & (1u << p)) {
            luaSeen &= ~(1u << p);
            call_event(L, "on_leave", p);
        }
    }
    for (p = 0; p < 16; p++) {
        if ((now & ~luaSeen) & (1u << p)) {
            luaSeen |= 1u << p;
            call_event(L, "on_join", p);
        }
    }
    /* The list is emptied first: the events are the last step's, whatever the script does with them. */
    {
        unsigned char events[EVENT_MAX][3];
        unsigned int n = luaEventCount, i;
        memcpy(events, luaEvents, sizeof events);
        luaEventCount = 0;
        for (i = 0; i < n; i++) {
            if (events[i][0] == 7) {
                call_action(L, events[i][1], events[i][2]);
            } else if (events[i][0] == 8) {
                call_numbers(L, "on_enemy_death", events[i][2], events[i][1], events[i][1] != 255);
            } else {
                call_event(L, eventName[events[i][0]], events[i][1]);
            }
        }
    }
    look_at_game(L, now);
    call_event(L, "on_frame", -1);
    return 0;
}

/* Once a frame, before the game's own step: each script in its order, with its share of CALL_BUDGET. */
void G64LuaFrame(void) {
    long long hooks = work_share(HOOK_BUDGET), call = work_share(CALL_BUDGET);
    int k;
    for (k = 0; k < luaScriptCount; k++) {
        lua_State *L;
        S = &luaScripts[k];
        L = luaState;
        if (L == NULL) {
            continue;
        }
        /* The last frame's requests have been read by now (the host reads them after each confirmed frame). */
        luaRequestCount = 0;
        if (luaStarted && hooks - luaHookWork > luaHookPeak) {
            luaHookPeak = hooks - luaHookWork;
        }
        luaHookWork = hooks;
        lua_pushcfunction(L, frame_call);
        if (call_script(L, "on_frame", call) == 0 && call - luaBudget > luaFramePeak) {
            luaFramePeak = call - luaBudget;
        }
    }
    S = &luaScripts[0];
}

/* For tests: the most work of one frame's call, and of one frame's hooks, of any script since it started. The limits
   are each script's share of CALL_BUDGET and HOOK_BUDGET. */
void G64LuaWorkPeak(long long *frame, long long *hooks) {
    int k;
    *frame = *hooks = 0;
    for (k = 0; k < luaScriptCount; k++) {
        if (luaScripts[k].framePeak > *frame) {
            *frame = luaScripts[k].framePeak;
        }
        if (luaScripts[k].hookPeak > *hooks) {
            *hooks = luaScripts[k].hookPeak;
        }
    }
}

/* For tests: the number in that script's global variable of that name, or -1 when there's none. It walks the
   global table and compares the names, which asks Lua for no memory: the script's state and its counts stay as
   they are. */
double G64LuaGlobalOf(int script, const char *name) {
    lua_State *L = script >= 0 && script < G64_LUA_SCRIPTS ? luaScripts[script].state : NULL;
    double v = -1;
    if (L == NULL || !lua_checkstack(L, 4)) {
        return v;
    }
    lua_pushglobaltable(L);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING && lua_type(L, -1) == LUA_TNUMBER &&
            strcmp(lua_tostring(L, -2), name) == 0) {
            v = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return v;
}

/* For tests: as G64LuaGlobalOf, in the first script that has a number of that name. */
double G64LuaGlobal(const char *name) {
    int k;
    for (k = 0; k < luaScriptCount; k++) {
        double v = G64LuaGlobalOf(k, name);
        if (v != -1) {
            return v;
        }
    }
    return -1;
}

/* For tests: the text in the script's global variable of that name, or "" when there's none. As G64LuaGlobal, it asks
   Lua for no memory. The text is copied: it lasts until the next call. */
const char *G64LuaGlobalText(const char *name) {
    static char text[128];
    lua_State *L = luaScripts[0].state;
    text[0] = 0;
    if (L == NULL || !lua_checkstack(L, 4)) {
        return text;
    }
    lua_pushglobaltable(L);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING && lua_type(L, -1) == LUA_TSTRING &&
            strcmp(lua_tostring(L, -2), name) == 0) {
            snprintf(text, sizeof text, "%s", lua_tostring(L, -1));
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return text;
}

/* ---- A level pack's script */

/* Where the packs' scripts are in the ROM buffer, after the ROM's own bytes, and their sizes, in the order of the
   session's packs. The client sets them the same on every machine (G64SetPackScripts). */
static unsigned int packScriptRom[G64_LUA_SCRIPTS], packScriptSize[G64_LUA_SCRIPTS];
static int packScripts;

void G64SetPackScripts(const unsigned int *rom, const unsigned int *size, int n) {
    int i;
    packScripts = 0;
    for (i = 0; i < n && packScripts < G64_LUA_SCRIPTS; i++) {
        if (size[i] != 0) {
            packScriptRom[packScripts] = rom[i];
            packScriptSize[packScripts] = size[i];
            packScripts++;
        }
    }
}

/* One pack's script, or none with size 0. */
void G64SetPackScript(unsigned int rom, unsigned int size) {
    G64SetPackScripts(&rom, &size, 1);
}

/* At the start of a game: the packs' scripts, in their order. A script that is too large is left out. */
void G64LuaStart(void) {
    const char *sources[G64_LUA_SCRIPTS];
    unsigned int sizes[G64_LUA_SCRIPTS];
    char *texts[G64_LUA_SCRIPTS];
    int i, n = 0;
    G64LuaReset();
    for (i = 0; i < packScripts; i++) {
        if (packScriptSize[i] > (256u << 10) || (texts[n] = malloc(packScriptSize[i])) == NULL) {
            continue;
        }
        port_dma(texts[n], packScriptRom[i], packScriptSize[i]);
        sources[n] = texts[n];
        sizes[n] = packScriptSize[i];
        n++;
    }
    if (n > 0) {
        G64LuaLoadList(sources, sizes, n);
    }
    for (i = 0; i < n; i++) {
        free(texts[i]);
    }
}
