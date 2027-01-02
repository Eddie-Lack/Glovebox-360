/* g64coopdx: the custom options in the game (g64custom.h).
   Every variable here is part of the game's state: the engine's savestates hold the game's statics. G64CustomHash
   puts them in the hash that machines compare.

   Most options change a value that a hook already reads for the extra game modes (g64chaos.c, g64mods.c, g64rules.c):
   the hook joins the option with what a script set. The rules below are the options that were packs of their own:
   One Hit (DAMAGE's ONE HIT) and Best Friends (KEEP BALL with BALL TIME). They run as the packs' scripts ran. */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "g64players.h"
#include "g64chaos.h"
#include "g64cheats.h"
#include "g64mods.h"
#include "g64rules.h"
#include "g64custom.h"

s32 G64PlayerInLevel(s32 player);
s32 G64PlayerDying(s32 who);
void G64ModsPowerCheck(void);
s32 G64PlayerToStart(s32 who);
s32 G64KillPlayer(s32 who);
s32 G64FramesRun(void);
extern u8 gamePaused;

static s16 value[G64C_COUNT];
static s32 valuesSet; /* 0 until the first G64CustomSet: every value is then its default */
static s32 changed;   /* an option is not at its default */
/* What a change during a game turned off, for the next frame (G64CustomChange). */
static u8 offCheats;   /* BIG BALL, FISH EYE, MAD GARIBS that went off: bits 0 to 2 */
static u8 endSpell;    /* the spell that went off or changed, plus 1, or 0 */
static u8 powerCheck;  /* the power ball may have gone off */

/* One Hit: each player's health last frame, whether the glove goes back to the start once it can, and the hits.
   seen: 1 while the player is in the level. */
static s8 lastHealth[G64_MAX_PLAYERS];
static u8 goBack[G64_MAX_PLAYERS], seen[G64_MAX_PLAYERS];
static u8 hits[G64_MAX_PLAYERS];
/* Keep ball: frames without the ball. Below 0 while a glove has time before the count starts, or NOT_YET. */
static s16 without[G64_MAX_PLAYERS];

/* The texts the options show: to a player, and over a player's ball, each until a frame. */
#define SHOWN 24
#define BALL_SHOWN 8
static char shown[G64_MAX_PLAYERS][SHOWN];
static s32 shownUntil[G64_MAX_PLAYERS];
static char ballShown[G64_MAX_PLAYERS][BALL_SHOWN];
static s32 ballUntil[G64_MAX_PLAYERS];

/* Keep ball's count for a glove that hasn't had its ball yet: in some levels the ball lies far away, is frozen or is
   out of play at the start. A glove that comes back after a death has BACK frames before the count starts. */
#define NOT_YET (-32000)
#define BACK 40

static s32 get(s32 i) {
    return valuesSet ? value[i] : g64CustomDefs[i].def;
}

u32 G64SessionSeed(void);

/* The randomizer's roll for the level now: the same on every machine, and the same on each visit of a level. */
static u32 level_roll(void) {
    u32 x = G64SessionSeed() * 2654435761u ^ ((u32)gameInfo.level + 1u) * 0x9E3779B9u;
    x ^= x >> 15;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

static void forget_rules(void) {
    memset(lastHealth, 0, sizeof lastHealth);
    memset(goBack, 0, sizeof goBack);
    memset(seen, 0, sizeof seen);
    memset(hits, 0, sizeof hits);
    memset(without, 0, sizeof without);
    memset(shown, 0, sizeof shown);
    memset(shownUntil, 0, sizeof shownUntil);
    memset(ballShown, 0, sizeof ballShown);
    memset(ballUntil, 0, sizeof ballUntil);
}

void G64CustomSet(const s16 *values) {
    s32 i;
    changed = 0;
    for (i = 0; i < G64C_COUNT; i++) {
        value[i] = (s16)(values ? g64_custom_clamp(i, values[i]) : g64CustomDefs[i].def);
        changed |= value[i] != g64CustomDefs[i].def;
    }
    valuesSet = 1;
    offCheats = endSpell = powerCheck = 0;
    forget_rules();
}

/* A change of one option during a game (the host's event, src/client/instances.c). What an option turned on outside
   the values (a cheat, a spell, the power ball) is turned off at the next frame (G64CustomFrame). The rules of One
   Hit and Keep ball start again when their options change: Keep ball's count and One Hit's health start from now. */
void G64CustomChange(s32 i, s32 v) {
    s32 k, old;
    if (i < 0 || i >= G64C_COUNT)
        return;
    if (!valuesSet) {
        for (k = 0; k < G64C_COUNT; k++)
            value[k] = g64CustomDefs[k].def;
        valuesSet = 1;
    }
    old = value[i];
    value[i] = (s16)g64_custom_clamp(i, v);
    changed = 0;
    for (k = 0; k < G64C_COUNT; k++)
        changed |= value[k] != g64CustomDefs[k].def;
    if (old == value[i])
        return;
    switch (i) {
        case G64C_DAMAGE:
        case G64C_KEEP_BALL:
        case G64C_BALL_TIME:
            forget_rules();
            break;
        case G64C_BIG_BALL:
            offCheats |= value[i] ? 0 : 1;
            break;
        case G64C_FISH_EYE:
            offCheats |= value[i] ? 0 : 2;
            break;
        case G64C_MAD_GARIBS:
            offCheats |= value[i] ? 0 : 4;
            break;
        case G64C_SPELL:
            if (old)
                endSpell = (u8)old;
            break;
        case G64C_POWER_BALL:
        case G64C_RANDOM_BALLS:
            powerCheck = 1;
            break;
    }
}

s32 G64CustomGet(s32 i) {
    return i >= 0 && i < G64C_COUNT ? get(i) : 0;
}

s32 G64CustomOn(void) {
    return changed;
}

s32 G64CustomMovePercent(s32 kind) {
    if (!changed)
        return 100;
    switch (kind) {
        case 0:
            return get(G64C_GLOVE_SPEED);
        case 1:
            return get(G64C_JUMP);
        case 2:
            return get(G64C_THROW);
    }
    return 100;
}

s32 G64CustomBallSpeed(void) {
    return get(G64C_BALL_SPEED);
}

s32 G64CustomBallAccel(void) {
    return get(G64C_BALL_ACCEL);
}

s32 G64CustomAccel(void) {
    return get(G64C_ACCEL);
}

s32 G64CustomGravity(void) {
    return get(G64C_GRAVITY);
}

s32 G64CustomEnemyKind(void) {
    static const s8 kinds[5] = {G64_CHAOS_ENEMIES_FROZEN, G64_CHAOS_ENEMIES_SLOW, G64_CHAOS_ENEMIES_NORMAL,
                                G64_CHAOS_ENEMIES_FAST, G64_CHAOS_ENEMIES_HYPER};
    /* RANDOM ENEMIES: SLOW to HYPER in each level. Never FROZEN: a boss must still move. */
    if (get(G64C_RANDOM_ENEMIES))
        return kinds[1 + level_roll() % 4];
    return kinds[get(G64C_ENEMIES)];
}

s32 G64CustomNoHurt(void) {
    return get(G64C_DAMAGE) == G64C_DAMAGE_NONE;
}

s32 G64CustomNoCheckpoints(void) {
    return get(G64C_CHECKPOINTS) == 0 || get(G64C_DAMAGE) == G64C_DAMAGE_ONE_HIT;
}

s32 G64CustomKeepBall(void) {
    return get(G64C_KEEP_BALL);
}

s32 G64CustomSlippery(void) {
    return get(G64C_SLIPPERY);
}

s32 G64CustomReversed(void) {
    return get(G64C_CONTROLS) == 1;
}

s32 G64CustomInputKind(void) {
    /* CONTROLS from its third value on: the extra game modes' changes that keep no state of their own. */
    static const s8 kinds[13] = {0,
                                 0,
                                 G64_CHAOS_INPUT_SWAP_AB,
                                 G64_CHAOS_INPUT_SWAP_BZ,
                                 G64_CHAOS_INPUT_INVERT_X,
                                 G64_CHAOS_INPUT_INVERT_Y,
                                 G64_CHAOS_INPUT_SIDEWAYS,
                                 G64_CHAOS_INPUT_NO_C,
                                 G64_CHAOS_INPUT_TIPTOE,
                                 G64_CHAOS_INPUT_FULL,
                                 G64_CHAOS_INPUT_EIGHT,
                                 G64_CHAOS_INPUT_AUTO_RUN,
                                 G64_CHAOS_INPUT_DPAD};
    return kinds[get(G64C_CONTROLS)];
}

s32 G64CustomViewKind(void) {
    static const s8 kinds[12] = {0,
                                 G64_CHAOS_VIEW_UPSIDE_DOWN,
                                 G64_CHAOS_VIEW_TILT,
                                 G64_CHAOS_VIEW_SWAY,
                                 G64_CHAOS_VIEW_ZOOM,
                                 G64_CHAOS_VIEW_FAR,
                                 G64_CHAOS_VIEW_CLOSE,
                                 G64_CHAOS_VIEW_BIRD,
                                 G64_CHAOS_VIEW_WORM,
                                 G64_CHAOS_VIEW_SPIN,
                                 G64_CHAOS_VIEW_SHAKE,
                                 G64_CHAOS_VIEW_NO_HUD};
    return kinds[get(G64C_CAMERA)];
}

s32 G64CustomMirror(void) {
    return get(G64C_MIRROR);
}

s32 G64CustomChristmas(void) {
    return get(G64C_CHRISTMAS);
}

s32 G64CustomGloveLook(void) {
    static const s8 kinds[8] = {0,
                                G64_CHAOS_VIEW_TINY_GLOVES,
                                G64_CHAOS_VIEW_HUGE_GLOVES,
                                G64_CHAOS_VIEW_FLAT_GLOVES,
                                G64_CHAOS_VIEW_LONG_GLOVES,
                                G64_CHAOS_VIEW_NO_GLOVES,
                                G64_CHAOS_VIEW_RAINBOW,
                                G64_CHAOS_VIEW_WOBBLY};
    return kinds[get(G64C_GLOVE_LOOK)];
}

s32 G64CustomEnemyLook(void) {
    static const s8 kinds[5] = {0, G64_CHAOS_VIEW_GIANT_ENEMIES, G64_CHAOS_VIEW_TINY_ENEMIES,
                                G64_CHAOS_VIEW_FLAT_ENEMIES, G64_CHAOS_VIEW_NO_ENEMIES};
    /* RANDOM ENEMIES: NORMAL, GIANT, TINY or FLAT in each level. Never HIDDEN. */
    if (get(G64C_RANDOM_ENEMIES))
        return kinds[(level_roll() >> 8) % 4];
    return kinds[get(G64C_ENEMY_LOOK)];
}

s32 G64CustomBallForms(void) {
    /* The forms' bits as g64mods.h has them: rubber 0, bowling 1, bearing 3, crystal 6. */
    s32 forms = (get(G64C_RUBBER) ? 1 << 0 : 0) | (get(G64C_BOWLING) ? 1 << 1 : 0) | (get(G64C_BEARING) ? 1 << 3 : 0) |
                (get(G64C_CRYSTAL) ? 1 << 6 : 0);
    /* RANDOM BALLS: each of the chosen forms stays in a level with a chance of one half. */
    if (get(G64C_RANDOM_BALLS)) {
        u32 r = level_roll() >> 16;
        forms &= (r & 1 ? 1 << 0 : 0) | (r & 2 ? 1 << 1 : 0) | (r & 4 ? 1 << 3 : 0) | (r & 8 ? 1 << 6 : 0);
    }
    return forms;
}

s32 G64CustomPowerBall(void) {
    /* RANDOM BALLS: the power ball in one level of four. */
    if (get(G64C_RANDOM_BALLS) && ((level_roll() >> 24) & 3) == 0)
        return 1;
    return get(G64C_POWER_BALL);
}

s32 G64CustomFirstPerson(void) {
    return get(G64C_FIRST_PERSON);
}

/* ---- The rules that run each frame */

static void show(s32 p, const char *text, s32 frames) {
    s32 i;
    for (i = 0; text[i] && i < SHOWN - 1; i++)
        shown[p][i] = text[i];
    shown[p][i] = 0;
    shownUntil[p] = G64FramesRun() + frames;
}

static void ball_text(s32 p, s32 seconds) {
    if (seconds < 0) {
        ballShown[p][0] = 0;
        ballUntil[p] = 0;
        return;
    }
    if (seconds > 99)
        seconds = 99;
    if (seconds >= 10) {
        ballShown[p][0] = (char)('0' + seconds / 10);
        ballShown[p][1] = (char)('0' + seconds % 10);
        ballShown[p][2] = 0;
    } else {
        ballShown[p][0] = (char)('0' + seconds);
        ballShown[p][1] = 0;
    }
    ballUntil[p] = G64FramesRun() + 2;
}

/* A number after a text: "LABEL N". */
static void with_number(char *out, s32 size, const char *label, s32 n) {
    s32 i = 0, len = 0;
    char digits[8];
    while (label[i] && i < size - 1) {
        out[i] = label[i];
        i++;
    }
    if (n < 0)
        n = 0;
    do {
        digits[len++] = (char)('0' + n % 10);
        n /= 10;
    } while (n && len < 7);
    while (len > 0 && i < size - 1)
        out[i++] = digits[--len];
    out[i] = 0;
}

/* One Hit, as the pack's script had it: any hurt sends the glove back to the level's start with full health. A death
   counts as a hit too. The checkpoints take no touch (G64CustomNoCheckpoints), so a glove that dies comes back at the
   start. */
static void one_hit(s32 p) {
    s32 h = G64PlayerHealth(p), dying = G64PlayerDying(p) != 0;
    char text[SHOWN];
    if (!seen[p]) {
        seen[p] = 1;
        lastHealth[p] = (s8)h;
        goBack[p] = 0;
        hits[p] = 0;
    }
    if (h < lastHealth[p] && h > 0 && !dying) {
        if (hits[p] < 255)
            hits[p]++;
        goBack[p] = 1;
    }
    if (goBack[p] && !dying && G64PlayerToStart(p)) {
        goBack[p] = 0;
        G64SetPlayerHealth(p, 3);
        h = 3;
    }
    lastHealth[p] = (s8)h;
    if (G64FramesRun() % 20 == 0) {
        with_number(text, sizeof text, "One Hit   Hits ", hits[p]);
        show(p, text, 40);
    }
}

/* Keep ball, as Best Friends had it: no glove lets go of its ball by its own move (G64CustomKeepBall in g64rules.c's
   G64RulesBlocks). A glove without its ball for BALL TIME gives up a life and dies. The count starts once the glove has
   had the ball, and starts anew after the game itself held the ball or kept it out of play. */
static void keep_ball(s32 p) {
    s32 limit = get(G64C_BALL_TIME) * 20;
    char text[SHOWN];
    if (G64BallHeld(p) > 0) {
        without[p] = NOT_YET;
    } else if (G64PlayerDying(p)) {
        if (without[p] != NOT_YET)
            without[p] = -BACK;
    } else if (G64RulesHasBall(p) > 0) {
        without[p] = 0;
    } else if (without[p] != NOT_YET) {
        if (without[p] < 32000)
            without[p]++;
        if (without[p] >= limit && G64KillPlayer(p)) {
            G64RulesTakeLife(p);
            without[p] = 0;
        }
    }
    if (without[p] > 0) {
        s32 left = (limit - without[p] + 19) / 20;
        with_number(text, sizeof text, "No ball ", left);
        show(p, text, 10);
        ball_text(p, left < 0 ? 0 : left);
    } else {
        ball_text(p, -1);
        if (G64FramesRun() % 20 == 0 && get(G64C_DAMAGE) != G64C_DAMAGE_ONE_HIT) {
            with_number(text, sizeof text, "Keep Ball   Lives ", G64PlayerLives(p));
            show(p, text, 40);
        }
    }
}

/* The game's cheats that options keep on: BIG BALL (9), FISH EYE (10) and MAD GARIBS (13), through the extra game
   modes' quiet cheats (G64ChaosCheat). A cheat that goes off is asked for again on the next frame. */
static void cheats(void) {
    static const s8 nums[3] = {9, 10, 13};
    static const s8 opts[3] = {G64C_BIG_BALL, G64C_FISH_EYE, G64C_MAD_GARIBS};
    s32 k;
    for (k = 0; k < 3; k++)
        if (get(opts[k]))
            G64ChaosCheat(nums[k], 1);
}

/* What a change during the game turned off: once the game plays. */
static void after_change(void) {
    static const s8 nums[3] = {9, 10, 13};
    s32 k, p;
    for (k = 0; k < 3; k++)
        if (offCheats & (1 << k))
            G64ChaosCheat(nums[k], 0);
    offCheats = 0;
    if (endSpell) {
        if (G64PlayersReady())
            for (p = 0; p < G64_MAX_PLAYERS; p++)
                if (G64PlayerInLevel(p))
                    G64ChaosSpell(p, endSpell - 1, 0);
        endSpell = 0;
    }
    if (powerCheck)
        G64ModsPowerCheck();
    powerCheck = 0;
}

void G64CustomFrame(void) {
    s32 p, oneHit, keep, spell;
    if ((offCheats || endSpell || powerCheck) && !gamePaused && GameBeingPlayed())
        after_change();
    if (!changed || gamePaused || !GameBeingPlayed())
        return;
    oneHit = get(G64C_DAMAGE) == G64C_DAMAGE_ONE_HIT;
    keep = get(G64C_KEEP_BALL);
    spell = get(G64C_SPELL);
    if (G64PlayersReady())
        cheats();
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        if (!G64PlayerInLevel(p)) {
            seen[p] = 0;
            continue;
        }
        /* Keep ball starts anew for a player who comes into the level. One Hit sets seen too. */
        if (keep && !seen[p])
            without[p] = NOT_YET;
        if (oneHit)
            one_hit(p);
        seen[p] = 1;
        if (keep)
            keep_ball(p);
        /* A spell that ends begins again: the spell holds for the whole game. */
        if (spell && G64FramesRun() % 10 == 0)
            G64ChaosSpell(p, spell - 1, 600);
    }
}

/* A player's glove died (G64ScriptEvent): One Hit counts it as a hit. */
void G64CustomDeath(s32 p) {
    if (get(G64C_DAMAGE) == G64C_DAMAGE_ONE_HIT && p >= 0 && p < G64_MAX_PLAYERS && seen[p] && hits[p] < 255)
        hits[p]++;
}

const char *G64CustomShown(s32 p) {
    if (p < 0 || p >= G64_MAX_PLAYERS || G64FramesRun() >= shownUntil[p])
        return "";
    return shown[p];
}

const char *G64CustomBallText(s32 p) {
    if (p < 0 || p >= G64_MAX_PLAYERS || G64FramesRun() >= ballUntil[p])
        return "";
    return ballShown[p];
}

/* For tests: the game's cheats that are on now (a bit for each). */
extern s32 cheatActivated;
u32 G64CustomTestCheats(void) {
    return (u32)cheatActivated;
}

/* For tests: the game's gravity now. */
extern f32 gravity;
f32 G64CustomTestGravity(void) {
    return gravity;
}

u32 G64CustomHash(void) {
    u32 h = 2166136261u;
    s32 i, p;
    if (!changed && !offCheats && !endSpell && !powerCheck)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    for (i = 0; i < G64C_COUNT; i++)
        MIX((u16)value[i] | (u32)i << 16);
    MIX(offCheats | endSpell << 8 | powerCheck << 16);
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        MIX((u8)lastHealth[p] | goBack[p] << 8 | seen[p] << 9 | (u32)hits[p] << 16);
        MIX((u16)without[p]);
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
