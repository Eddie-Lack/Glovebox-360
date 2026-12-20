/* g64coopdx: the Archipelago mode's game side (g64ap.h, docs/archipelago.md).

   With the mode on:
   - A world's portal in the hub opens with the world's key. The hub's own rule, which shuts the portals while a
     crystal waits to be placed, is off.
   - With door keys, the wayroom's doors for level 2, level 3 and the boss open with their keys.
   - Crystals are items. The bosses and the first visit to the cave give none. The save's hubTarget follows the
     crystals received, and the cave places them as it always does.
   - A level's end, its every garib, and each single garib are locations.
   - A lost life is sent for DeathLink, and a received death takes a life at a safe frame.

   This state is the program's, outside port_ram. Solo play has no savestates. */
PORT_C_BEGIN
#include "common.h"
#include "libc.h"
#include "jalloc.h"
#include "enums.h"
#include "save.h"
#include "game.h"
#include "collect.h"
#include "platform.h"
#include "actor.h"
#include "hand.h"
#include "g64ap.h"
#include "g64forge.h"
#include "g64nonstop.h"
#include "g64players.h"
#include "puzzle.h"
#include "maths.h"
#include <math.h>

extern s32 numGaribs;
extern s32 easyBallControls;
extern s16 currentSaveSlot;
extern u8 gamePaused;
extern s32 deltaTick;
extern s32 cheatActivated;
s32 GameBeingPlayed(void);
s32 IsBonusLevel(void);
void KillHand(s16 type);
void G64PuzzleRunNow(Puzzle *puzzle);
void GainExtraLife(void);
s32 G64PlayerDying(s32 who);
Platform *TagToFirstPlatform(s32 tag);

#define QUEUE 64

static s32 on;
static G64ApMode mode;
static G64ApItems items;

static s32 gives[QUEUE];
static s32 giveHead, giveCount;
static G64ApEvent events[QUEUE];
static s32 eventHead, eventCount;

/* The bits already reported, and the goal. */
static u32 reportedEnd, reportedAll;
static s32 goalSent;
/* The in-level items: the level, the level file's puzzle that opens the way to the end, and the item's name. The
   puzzle numbers count from the first puzzle in the game's list, after the level has loaded. They come from the
   level files of the player's ROM (docs/archipelago.md, "In-level items"). */
static const struct {
    s16 level;
    s16 puzzle;
} gates[G64AP_GATES] = {
    {10, 4},  /* Atlantis 1 Door */
    {11, 9},  /* Atlantis 2 Door */
    {12, 18}, /* Atlantis 3 Whale */
    {15, 3},  /* Carnival 1 Rocket */
    {16, 2},  /* Carnival 2 Fan */
    {17, 2},  /* Carnival 3 Door */
    {20, 15}, /* Pirates 1 Plank */
    {21, 4},  /* Pirates 2 Door */
    {22, 12}, /* Pirates 3 Platform */
    {26, 9},  /* Prehistoric 2 Platforms */
    {27, 21}, /* Prehistoric 3 Lift */
    {30, 4},  /* Fear 1 Drawbridge */
    {31, 1},  /* Fear 2 Door */
    {32, 7},  /* Fear 3 Spikes */
    {35, 15}, /* Space 1 Door */
    {36, 10}, /* Space 2 Door */
    {37, 13}, /* Space 3 Gate */
};
/* The level's gate's puzzle met its conditions while its item was missing: it runs when the item arrives. */
static s32 gatePending;

/* The run's start (G64ApSetStart): keep the castle intro and Mr Tip's first tip. Off unless the player's settings
   keep them. G64ApSetMode leaves these as they are. */
static s32 keepIntro, keepTip;
/* A death that came from DeathLink: the life it takes is not sent back. */
static s32 linkDeath;

/* The level's garib numbers (G64ApLevelLoaded). fileNumber holds the number of each garib with a ref made at load,
   or -1 for an extra life. enemyNumber holds the number of each enemy's garib, by the enemy's place in the table. */
static s32 loadedLevel = -1;
static s32 fileGaribs;
static s16 fileNumber[G64AP_MAX_GARIBS * 2];
static s16 enemyNumber[30];
/* The garibs that enemies have dropped: the garib's ref and the enemy. */
static s16 droppedRef[30], droppedEnemy[30];
static s32 dropped;
/* The level bit of the entrance the glove came in by, while it plays the levels behind it. -1 outside them. */
static s32 entranceSlot = -1;
/* Kept garibs (mode.keepGaribs): the garibs taken in each level, by level bit and garib number. */
static u32 taken[G64AP_BITS][G64AP_MAX_GARIBS / 32];
/* The warps: each one's level. In a level they count in the order of its platforms. */
static const s8 warpLevel[G64AP_WARPS] = {12, 12, 16, 17, 22, 22, 22, 22, 32, 35, 35, 37};
/* The loaded level's warps: the platform, its warp's number and the arrival point the level file gave it. */
static Platform *warpPlat[4];
static s8 warpNumber[4];
static Vec3 warpPoint[4];
static s32 warpsHere;
/* A warp to another level in progress: the warp whose arrival point the glove goes to. -1 for none. leaving is
   set until the level changes, arriving until the glove stands at the point. */
static s32 warpLeaving = -1, warpArriving = -1;
static s32 entrances_moved(void);
static void take_kept_garibs(void);
static s32 slot_target(s32 b);
static s32 bit_done(s32 b);

void G64ApSetMode(const G64ApMode *m) {
    s32 i;
    on = m != NULL;
    memclear(&mode, sizeof mode);
    memclear(&items, sizeof items);
    if (m) {
        mode = *m;
        if (mode.crystalsNeeded < 1)
            mode.crystalsNeeded = 1;
        if (mode.crystalsNeeded > 7)
            mode.crystalsNeeded = 7;
        for (i = 0; i < G64AP_WORLDS; i++)
            if (mode.portalTo[i] < 0 || mode.portalTo[i] > G64AP_WORLDS)
                mode.portalTo[i] = 0;
        for (i = 0; i < G64AP_BITS; i++)
            if (mode.slotTo[i] < 0 || mode.slotTo[i] > G64AP_BITS)
                mode.slotTo[i] = 0;
        for (i = 0; i < G64AP_WARPS; i++)
            if (mode.warpTo[i] < 0 || mode.warpTo[i] > G64AP_WARPS)
                mode.warpTo[i] = 0;
    }
    warpLeaving = warpArriving = -1;
    warpsHere = 0;
    memclear(taken, sizeof taken);
    entranceSlot = -1;
    giveHead = giveCount = eventHead = eventCount = 0;
    reportedEnd = reportedAll = 0;
    goalSent = linkDeath = 0;
    loadedLevel = -1;
    dropped = 0;
}

s32 G64ApOn(void) {
    return on;
}

void G64ApSetItems(const G64ApItems *it) {
    items = *it;
    if (items.crystals < 0)
        items.crystals = 0;
    if (items.crystals > 7)
        items.crystals = 7;
}

s32 G64ApGive(s32 kind) {
    s32 i;
    if (!on || giveCount >= QUEUE || kind < G64AP_GIVE_LIFE || kind > G64AP_GIVE_DEATH)
        return 0;
    /* One death waits at most (docs/archipelago.md, "DeathLink"): a second one while the first waits is taken as
       given. */
    if (kind == G64AP_GIVE_DEATH)
        for (i = 0; i < giveCount; i++)
            if (gives[(giveHead + i) % QUEUE] == G64AP_GIVE_DEATH)
                return 1;
    gives[(giveHead + giveCount++) % QUEUE] = kind;
    return 1;
}

static void raise(s32 kind, s32 value) {
    if (eventCount >= QUEUE)
        return; /* the client takes the events every frame; a full queue loses none that it can't send again */
    events[(eventHead + eventCount) % QUEUE].kind = kind;
    events[(eventHead + eventCount) % QUEUE].value = value;
    eventCount++;
}

s32 G64ApTakeEvent(G64ApEvent *out) {
    if (eventCount == 0)
        return 0;
    *out = events[eventHead];
    eventHead = (eventHead + 1) % QUEUE;
    eventCount--;
    return 1;
}

s32 G64ApLevelBit(s32 level) {
    if (level >= 10 && level < 35)
        return level - 10;
    if (level >= 35 && level <= 37)
        return level - 10;
    if (level >= SPACEBOSS1 && level <= SPACEBOSS3)
        return 5 * 5 + G64AP_SLOT_BOSS;
    if (level == SPACEBONUS)
        return 5 * 5 + G64AP_SLOT_BONUS;
    return -1;
}

/* Slots 0 to 5 are the save's files. The level select uses slot 6, after them (port_game_start_level). */
static s32 slot_ok(void) {
    return currentSaveSlot >= 0 && currentSaveSlot <= 6;
}

/* A frame where a death or a trap may come: the glove is in play in a level, not paused and not dying. */
static s32 safe_frame(void) {
    return gameInfo.mode == 4 && GameBeingPlayed() && !gamePaused && gameInfo.level != CAVE
           && gameInfo.level != INTRO && gameInfo.level != OUTRO && !G64PlayerDying(0);
}

static void apply(s32 kind) {
    switch (kind) {
        case G64AP_GIVE_LIFE:
            GainExtraLife();
            break;
        case G64AP_GIVE_HEALTH:
            player.health = 3;
            break;
        case G64AP_GIVE_FROG:
            ActivateCollectable(FROGGY, 200);
            break;
        case G64AP_GIVE_STUN:
            ActivateCollectable(STUN, 100);
            break;
        case G64AP_GIVE_DEATH:
            linkDeath = 1;
            KillHand(HURT_GO_BACKWARDS);
            break;
    }
}

void G64ApFrame(void) {
    SaveSlot *s;
    u32 end, all;
    s32 bit;
    if (!on)
        return;
    /* A run plays at Normal with the easy difficulty's stick direction on the ball (the owner's choice). */
    easyBallControls = 1;
    if (!deltaTick || !slot_ok())
        return;
    s = &saveSlot[currentSaveSlot];
    /* The crystals: never fewer than the cave holds. */
    s->hubTarget = MAX(s->hubLevel, items.crystals);
    /* New level bits are new locations. A boss level has no garibs, and its garib bit means nothing. */
    end = (u32)s->levels & ((1u << G64AP_BITS) - 1);
    all = (u32)s->allGaribs & ((1u << G64AP_BITS) - 1);
    for (bit = 0; bit < G64AP_BITS; bit++)
        if (bit % 5 == G64AP_SLOT_BOSS)
            all &= ~(1u << bit);
    for (bit = 0; bit < G64AP_BITS; bit++) {
        if ((end >> bit & 1) && !(reportedEnd >> bit & 1))
            raise(G64AP_EVENT_LOCATION, G64AP_LOCATION(bit, G64AP_KIND_END));
        if ((all >> bit & 1) && !(reportedAll >> bit & 1))
            raise(G64AP_EVENT_LOCATION, G64AP_LOCATION(bit, G64AP_KIND_ALL_GARIBS));
    }
    reportedEnd = end;
    reportedAll = all;
    if (mode.keepGaribs && gameInfo.level == loadedLevel && gameInfo.mode == 4)
        take_kept_garibs();
    /* After a warp from another level: once the level's start has put the glove down, it goes to the arrival point. */
    if (warpArriving >= 0 && gameInfo.level == loadedLevel && gameInfo.mode == 4 && GameBeingPlayed()) {
        s32 k;
        if (warpLevel[warpArriving] != gameInfo.level) {
            warpArriving = -1;
        } else if (handControl.checkpoint == NULL || *G64RestartTimer(handControl.checkpoint) == 0) {
            for (k = 0; k < warpsHere; k++)
                if (warpNumber[k] == warpArriving)
                    G64ApArrive(warpPoint[k].x, warpPoint[k].y, warpPoint[k].z);
            warpArriving = -1;
        }
    }
    /* An in-level item that arrives after its puzzle's conditions held: the puzzle runs now. */
    if (gatePending && gameInfo.level == loadedLevel) {
        s32 puzzle, g = G64ApGateOf(gameInfo.level, &puzzle);
        if (g < 0 || !mode.levelGates) {
            gatePending = 0;
        } else if (items.gates >> g & 1) {
            Puzzle *z;
            s32 n = 0;
            gatePending = 0;
            for (z = puzzleList.head.next; z != &puzzleList.head && z != NULL; z = z->next, n++)
                if (n == puzzle) {
                    G64PuzzleRunNow(z);
                    break;
                }
        }
    }
    if (!goalSent && s->hubLevel >= mode.crystalsNeeded) {
        goalSent = 1;
        raise(G64AP_EVENT_GOAL, s->hubLevel);
    }
    /* Items that act once wait for a safe frame. A death in a bonus level would end it: it is dropped there. */
    while (giveCount > 0 && safe_frame()) {
        s32 kind = gives[giveHead];
        giveHead = (giveHead + 1) % QUEUE;
        giveCount--;
        if (kind == G64AP_GIVE_DEATH && IsBonusLevel())
            continue;
        apply(kind);
        if (kind == G64AP_GIVE_DEATH)
            break; /* the glove is dying: the rest wait */
    }
}

/* Numbers the level's garibs. The level file's come first, in the order the game made them, without extra lives.
   The enemies that drop a garib come next, in the order of the game's table. */
/* Finds the loaded level's warps and gives each linked one its new arrival point. A record without flags sends
   nobody anywhere (Carnival 3's mirror) and is no warp. */
static void find_warps(void) {
    Platform *p;
    s32 first = -1, i;
    warpsHere = 0;
    for (i = 0; i < G64AP_WARPS; i++)
        if (warpLevel[i] == gameInfo.level && first < 0)
            first = i;
    if (first < 0)
        return;
    for (p = platformList.head.next; p != &platformList.head && p != NULL && warpsHere < 4; p = p->next) {
        if (p->teleport == NULL || p->teleport->flags == 0)
            continue;
        if (first + warpsHere >= G64AP_WARPS || warpLevel[first + warpsHere] != gameInfo.level)
            break;
        warpPlat[warpsHere] = p;
        warpNumber[warpsHere] = (s8)(first + warpsHere);
        warpPoint[warpsHere] = p->teleport->pos;
        /* Space 1's far side: the platform at its warp's own arrival point is not there when the level starts. A
           linked warp arrives 270 units along it, on the platform where a test found the glove safe. */
        if (first + warpsHere == 10)
            warpPoint[warpsHere].x += 270.0f;
        warpsHere++;
    }
}

/* A linked warp takes the glove and the ball together, also when the game's own warp would take one of them: an
   arrival point may be in water, where the glove needs the ball. A ball that rolls in alone stays where it is. */
s32 G64ApWarpLeaves(Actor *actor, Platform *platform) {
    s32 k, i, to;
    if (!on || warpsHere == 0)
        return 0;
    for (k = 0; k < warpsHere; k++)
        if (warpPlat[k] == platform)
            break;
    if (k == warpsHere)
        return 0;
    to = mode.warpTo[(s32)warpNumber[k]] - 1;
    if (to < 0 || to == warpNumber[k])
        return 0;
    if (actor != &hand && !(actor == &ball && hand.state->mode == HAND_JOINED))
        return 1;
    if (warpLevel[to] == gameInfo.level) {
        for (i = 0; i < warpsHere; i++)
            if (warpNumber[i] == to) {
                PlaySample(318, &hand.pos, 100, 128);
                G64ApArrive(warpPoint[i].x, warpPoint[i].y, warpPoint[i].z);
            }
    } else if (warpLeaving < 0 && !(gameInfo.exitFlags & 1)) {
        warpLeaving = to;
        ExitLevel(SUB_LEVEL_EXIT, 1, 0);
    }
    return 1;
}

s32 G64ApWarpCount(void) {
    return warpsHere;
}

s32 G64ApWarpInfo(s32 k, s32 *warp, f32 *pad, f32 *arrival, s32 *flags) {
    if (k < 0 || k >= warpsHere)
        return 0;
    *warp = warpNumber[k];
    pad[0] = warpPlat[k]->actor.pos.x;
    pad[1] = warpPlat[k]->actor.pos.y;
    pad[2] = warpPlat[k]->actor.pos.z;
    arrival[0] = warpPoint[k].x;
    arrival[1] = warpPoint[k].y;
    arrival[2] = warpPoint[k].z;
    *flags = warpPlat[k]->teleport->flags;
    return 1;
}

/* The glove stands at a point and holds the ball, as after a warp taken with the ball. */
void G64ApArrive(f32 x, f32 y, f32 z) {
    hand.pos.x = ball.pos.x = x;
    hand.pos.z = ball.pos.z = z;
    hand.pos.y = y + hand.radius;
    ball.pos.y = y + ball.radius;
    hand.prevPos = hand.pos;
    ball.prevPos = ball.pos;
    ZERO_VECTOR(&hand.vel);
    ZERO_VECTOR(&ball.vel);
    ball.prevVel = ball.vel;
    if (hand.state->mode != HAND_JOINED)
        ApplyAction(HAND_JOINED);
}

/* For tests: where garib number n is. An enemy's garib is at the enemy. */
s32 G64ApGaribPlaceByNumber(s32 number, f32 *x, f32 *y, f32 *z) {
    GaribGroup *gg;
    Garib *b;
    s32 k;
    for (gg = garibGroupList.head.next; gg != &garibGroupList.head && gg != NULL; gg = gg->next)
        for (b = gg->garibs.head.next; b != &gg->garibs.head && b != NULL; b = b->next)
            if (G64ApGaribNumber(b) == number) {
                *x = b->sprite.pos.x;
                *y = b->sprite.pos.y;
                *z = b->sprite.pos.z;
                return 1;
            }
    for (k = 0; k < numberOfEnemies && k < 30; k++)
        if (enemyNumber[k] == number) {
            *x = enemies[k].actor.pos.x;
            *y = enemies[k].actor.pos.y;
            *z = enemies[k].actor.pos.z;
            return 1;
        }
    return 0;
}

void G64ApLevelLoaded(void) {
    s32 i, n = 0, made;
    if (!on)
        return;
    loadedLevel = gameInfo.level;
    dropped = 0;
    gatePending = 0;
    made = MIN(G64ForgeGaribsWithRef(), G64AP_MAX_GARIBS * 2);
    fileGaribs = made;
    for (i = 0; i < made; i++)
        fileNumber[i] = -1;
    {
        GaribGroup *g;
        Garib *b;
        for (g = garibGroupList.head.next; g != &garibGroupList.head && g != NULL; g = g->next)
            for (b = g->garibs.head.next; b != &g->garibs.head && b != NULL; b = b->next) {
                s32 ref = G64ForgeGaribIndex(b);
                if (ref >= 0 && ref < made && b->type != EXTRA_LIFE)
                    fileNumber[ref] = 0;
            }
    }
    for (i = 0; i < made; i++)
        if (fileNumber[i] == 0)
            fileNumber[i] = (s16)n++;
    for (i = 0; i < 30; i++) {
        enemyNumber[i] = -1;
        if (i < numberOfEnemies && (enemyStats[enemies[i].actor.type].flags & 0x40))
            enemyNumber[i] = (s16)n++;
    }
    find_warps();
}

void G64ApEnemyGarib(struct Garib *garib, s32 enemy) {
    s32 ref;
    if (!on || dropped >= 30 || enemy < 0 || enemy >= 30)
        return;
    ref = G64ForgeGaribIndex(garib);
    if (ref < 0)
        return;
    droppedRef[dropped] = (s16)ref;
    droppedEnemy[dropped] = (s16)enemy;
    dropped++;
}

s32 G64ApGaribNumber(struct Garib *garib) {
    s32 ref, i;
    if (loadedLevel != gameInfo.level)
        return -1;
    ref = G64ForgeGaribIndex(garib);
    if (ref < 0)
        return -1;
    if (ref < fileGaribs)
        return fileNumber[ref];
    for (i = 0; i < dropped; i++)
        if (droppedRef[i] == ref)
            return enemyNumber[droppedEnemy[i]];
    return -1;
}

void G64ApGaribTaken(struct Garib *garib) {
    s32 bit, number;
    if (!on || (!mode.garibsanity && !mode.keepGaribs))
        return;
    bit = G64ApLevelBit(gameInfo.level);
    number = G64ApGaribNumber(garib);
    if (bit < 0 || number < 0 || number >= G64AP_MAX_GARIBS)
        return;
    taken[bit][number / 32] |= 1u << (number % 32);
    /* Without Garibsanity the garib is no location, but the client keeps it in the run's save all the same. */
    raise(G64AP_EVENT_LOCATION, G64AP_LOCATION(bit, G64AP_KIND_GARIB + number));
}

void G64ApSetGaribTaken(s32 bit, s32 number) {
    if (on && bit >= 0 && bit < G64AP_BITS && number >= 0 && number < G64AP_MAX_GARIBS)
        taken[bit][number / 32] |= 1u << (number % 32);
}

s32 G64ApGaribIsTaken(s32 bit, s32 number) {
    return bit >= 0 && bit < G64AP_BITS && number >= 0 && number < G64AP_MAX_GARIBS
           && (taken[bit][number / 32] >> (number % 32) & 1);
}

s32 G64ApGaribsHeld(void) {
    return player.garibs;
}

/* Kept garibs: a garib of this level that an earlier visit took goes away as soon as it shows, without its sound or
   its score, and counts as collected. That covers garibs a puzzle drops later and the ones enemies drop. */
static void take_kept_garibs(void) {
    GaribGroup *gg;
    Garib *b;
    s32 bit = G64ApLevelBit(gameInfo.level);
    if (bit < 0)
        return;
    for (gg = garibGroupList.head.next; gg != &garibGroupList.head && gg != NULL; gg = gg->next)
        for (b = gg->garibs.head.next; b != &gg->garibs.head && b != NULL; b = b->next) {
            s32 number;
            if ((b->active != 1 && b->active != -1) || b->type == EXTRA_LIFE)
                continue;
            number = G64ApGaribNumber(b);
            if (G64ApGaribIsTaken(bit, number)) {
                b->active = 0;
                SubSprite(&b->sprite);
                player.garibs++;
            }
        }
}

/* Exit types 6 to 11 are the portals of worlds 1 to 6. With the mode on, a portal is shut without its key. */
s32 G64ApPortalShut(s32 exitType) {
    if (!on || exitType < 6 || exitType > 11)
        return 0;
    return !(items.worldKeys >> (exitType - 6) & 1);
}

/* The wayroom's door with tag 1, 2 or 3: level 2's, level 3's or the boss's. */
s32 G64ApDoorOpen(s32 tag, s32 gameOpens) {
    s32 world = gameInfo.world - 1;
    if (!on || tag < 1 || tag > 3 || world < 0 || world >= G64AP_WORLDS)
        return gameOpens;
    if (mode.doorKeys)
        return items.doorKeys >> (world * 3 + tag - 1) & 1;
    /* With entrances moved: as in the game, a door opens when the level behind the door before it, or its own, is
       done. */
    if (entrances_moved() && slot_ok())
        return (cheatActivated & 0x2000000) || bit_done(slot_target(world * 5 + tag - 1))
               || bit_done(slot_target(world * 5 + tag));
    return gameOpens;
}

void G64ApSetStart(s32 intro, s32 tip) {
    keepIntro = intro != 0;
    keepTip = tip != 0;
}

/* The first hub map starts cameo 0, the castle intro, each time it loads. A run stays there until it places a
   crystal. */
s32 G64ApSkipCameo(s32 tag) {
    return on && !keepIntro && gameInfo.level == HUB1 && tag == 0;
}

/* Mr Tip's tip that opens by itself in the first hub map, during the castle intro. */
s32 G64ApSkipFirstTip(void) {
    return on && !keepTip;
}

s32 G64ApGateOf(s32 level, s32 *puzzle) {
    s32 g;
    for (g = 0; g < G64AP_GATES; g++)
        if (gates[g].level == level) {
            *puzzle = gates[g].puzzle;
            return g;
        }
    *puzzle = -1;
    return -1;
}

s32 G64ApPuzzleNumber(Puzzle *puzzle) {
    Puzzle *z;
    s32 n = 0;
    for (z = puzzleList.head.next; z != &puzzleList.head && z != NULL; z = z->next, n++)
        if (z == puzzle)
            return n;
    return -1;
}

s32 G64ApGateHolds(Puzzle *puzzle) {
    s32 want, g;
    if (!on || !mode.levelGates)
        return 0;
    g = G64ApGateOf(gameInfo.level, &want);
    if (g < 0 || items.gates >> g & 1 || G64ApPuzzleNumber(puzzle) != want)
        return 0;
    gatePending = 1;
    return 1;
}

s32 G64ApGatePending(void) {
    return gatePending;
}

s32 G64ApSpell(void) {
    return on && items.locateSpell;
}

void G64ApLifeLost(void) {
    if (!on)
        return;
    if (linkDeath) {
        linkDeath = 0;
        return;
    }
    raise(G64AP_EVENT_DEATH, gameInfo.level);
}

/* ---- For tests. */

s32 G64ApGaribsInLevel(void) {
    return numGaribs;
}

u32 G64ApExitTypes(void) {
    Platform *p;
    u32 mask = 0;
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
        if (p->exitType > 0 && p->exitType < 32)
            mask |= 1u << p->exitType;
    return mask;
}

s32 G64ApGaribsMade(void) {
    GaribGroup *g;
    Garib *b;
    s32 n = 0;
    for (g = garibGroupList.head.next; g != &garibGroupList.head && g != NULL; g = g->next)
        for (b = g->garibs.head.next; b != &g->garibs.head && b != NULL; b = b->next)
            n += b->type != EXTRA_LIFE;
    return n;
}

/* The place of the first platform with this exit type. Returns 0 when the level has none. */
s32 G64ApExitPlace(s32 exitType, f32 *x, f32 *y, f32 *z) {
    Platform *p;
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
        if (p->exitType == exitType) {
            *x = p->actor.pos.x;
            *y = p->actor.pos.y;
            *z = p->actor.pos.z;
            return 1;
        }
    return 0;
}

/* 1 when the wayroom's door with this tag has sunk. */
s32 G64ApDoorSunk(s32 tag) {
    Platform *p = TagToFirstPlatform(tag);
    return p != NULL && p->actor.pos.y == -5000.0f;
}

static s32 move_of(s32 action) {
    switch (action) {
        case HAND_JUMP:
            return G64AP_MOVE_JUMP;
        case HAND_CARTWHEEL:
            return G64AP_MOVE_CARTWHEEL;
        case HAND_CRAWL:
            return G64AP_MOVE_CRAWL;
        case HAND_SLAM:
            return G64AP_MOVE_FIST_SLAM;
        case HAND_CLING:
            return G64AP_MOVE_CLIMB;
        case HAND_PUSH:
            return G64AP_MOVE_PUSH;
        case HAND_THROW:
        case HAND_THROWAIM:
        case HAND_LOB:
            return G64AP_MOVE_THROW;
        case HAND_BOUNCE:
            return G64AP_MOVE_BOUNCE;
        case HAND_PREWHACK:
        case HAND_WHACK:
        case HAND_AIRBOURNEWHACK:
            return G64AP_MOVE_SLAP;
        case HAND_BALLWALK:
            return G64AP_MOVE_ROLL;
        case HAND_CATCH:
            return G64AP_MOVE_CATCH;
    }
    return -1;
}

static s32 move_missing(s32 m) {
    return on && m >= 0 && (mode.moves >> m & 1) && !(items.moves >> m & 1);
}

/* Only the player's own starts come here. The game's own jumps (trampolines, catapults, a dismount, a quake) call
   ApplyAction directly and still happen. */
s32 G64ApMoveBlocks(s32 action) {
    return move_missing(move_of(action));
}

/* A block's push comes from the collision code for any actor with mass, not from the hand's action. */
s32 G64ApPushBlocked(void) {
    return move_missing(G64AP_MOVE_PUSH);
}

s32 G64ApDoubleJumpBlocked(void) {
    return move_missing(G64AP_MOVE_DOUBLE_JUMP);
}

/* The forms in R's order: Rubber, Bowling, Bearing, Crystal, then Power. */
#define BALL_ORDER 5
static const s8 ballOrder[BALL_ORDER] = {BALL_MODE_NORMAL, BALL_MODE_BOWLING, BALL_MODE_BEARING, BALL_MODE_CRYSTAL,
                                         BALL_MODE_POWER};

s32 G64ApNextBall(s32 form) {
    extern s16 nextBallState[];
    s32 i, at = -1;
    if (!on || !mode.ballForms)
        return (form >= 0 && form < 7) ? nextBallState[form] : -1;
    for (i = 0; i < BALL_ORDER; i++)
        if (ballOrder[i] == form)
            at = i;
    /* The beach ball and the snowball are not in the cycle: R gives the Rubber Ball, as in the game. */
    if (at < 0)
        return -1;
    for (i = at + 1; i < BALL_ORDER; i++) {
        s32 f = ballOrder[i];
        if (f == BALL_MODE_POWER && !mode.powerBall)
            continue;
        if (items.balls >> f & 1)
            return f + 6;
    }
    return -1;
}

/* The level behind level bit b in the game: a world's 3 levels, its boss and its bonus. */
s32 G64ApSlotLevel(s32 b) {
    if (b < 0 || b >= G64AP_BITS)
        return -1;
    if (b < 25)
        return 10 + b;
    if (b % 5 < 3)
        return 35 + b % 5;
    return b % 5 == G64AP_SLOT_BOSS ? SPACEBOSS1 : SPACEBONUS;
}

static s32 slot_target(s32 b) {
    return mode.slotTo[b] ? mode.slotTo[b] - 1 : b;
}

/* The world (1 to 6) behind hub portal p (0 to 5), and the portal in front of world w. */
static s32 portal_world(s32 p) {
    return mode.portalTo[p] ? mode.portalTo[p] : p + 1;
}

static s32 world_portal(s32 w) {
    s32 p;
    for (p = 0; p < G64AP_WORLDS; p++)
        if (portal_world(p) == w)
            return p;
    return w - 1;
}

static s32 entrances_moved(void) {
    s32 i;
    for (i = 0; i < G64AP_WORLDS; i++)
        if (mode.portalTo[i])
            return 1;
    for (i = 0; i < G64AP_BITS; i++)
        if (mode.slotTo[i])
            return 1;
    return 0;
}

/* A level bit done for the wayroom's doors: its end. For the bonus's door, its garibs; a boss has none, so its end. */
static s32 bit_done(s32 b) {
    return (u32)saveSlot[currentSaveSlot].levels >> b & 1;
}

static s32 bit_all(s32 b) {
    if (b % 5 == G64AP_SLOT_BOSS)
        return bit_done(b);
    return (u32)saveSlot[currentSaveSlot].allGaribs >> b & 1;
}

/* BonusOpen for the wayroom of world w (1 to 6), with the levels behind its doors. Answers only when entrances
   move. */
s32 G64ApBonusOpen(s32 w, s32 *open) {
    s32 b;
    if (!on || !entrances_moved() || w < 1 || w > G64AP_WORLDS || !slot_ok())
        return 0;
    b = (w - 1) * 5;
    *open = bit_done(slot_target(b + G64AP_SLOT_BONUS))
            || (bit_all(slot_target(b)) && bit_all(slot_target(b + 1)) && bit_all(slot_target(b + 2)));
    return 1;
}

/* The wayroom's portraits (docs/archipelago.md, "The portraits' flyovers"): plaque tags 11 to 15 over the doors to
   level 1, 2, 3, the boss and the bonus, or 21 to 25, the same plaques once a level's garibs are all found. Each
   gives the level its door leads to: the seed's with moved entrances, else the door's own. */
#define PORTRAIT_TAG 11
#define PORTRAIT_TAG_DONE 21

s32 G64ApPortraits(f32 (*pos)[3], s32 *level, u32 *image, s32 max) {
    s32 w = gameInfo.world, k, n = 0;
    if (!on || gameInfo.level != WAYROOM || w < 1 || w > G64AP_WORLDS)
        return 0;
    for (k = 0; k < 5 && n < max; k++) {
        if (!G64Plaque(PORTRAIT_TAG + k, PORTRAIT_TAG_DONE + k, pos[n], &image[n]))
            continue;
        level[n] = G64ApSlotLevel(slot_target((w - 1) * 5 + k));
        n++;
    }
    return n;
}

/* For tests: a run without a server (tests/rom/ap_window.py). The entrance at level bit k leads to the level of bit
   to[k]; a negative to[k] leaves it the game's. Every world key is held, and the next level's start has world w's
   progress, with no level done. */
void G64ApTestEntrances(s32 w, const s32 *to) {
    G64ApMode m;
    G64ApItems it;
    G64Save save;
    s32 k;
    memclear(&m, sizeof m);
    memclear(&it, sizeof it);
    memclear(&save, sizeof save);
    m.crystalsNeeded = 7;
    for (k = 0; k < G64AP_BITS; k++)
        m.slotTo[k] = (s8)(to[k] >= 0 && to[k] < G64AP_BITS ? to[k] + 1 : 0);
    it.worldKeys = (1u << G64AP_WORLDS) - 1;
    G64ApSetMode(&m);
    G64ApSetItems(&it);
    save.hubTarget = save.hubLevel = 1;
    G64SetStartRecord(w, &save);
}

/* For tests: the place of the first platform with a tag. */
s32 G64ApPlatformPlace(s32 tag, f32 *x, f32 *y, f32 *z) {
    Platform *p = TagToFirstPlatform(tag);
    if (p == NULL)
        return 0;
    *x = p->actor.pos.x;
    *y = p->actor.pos.y;
    *z = p->actor.pos.z;
    return 1;
}

s32 G64ApHudInfo(G64ApHud *out) {
    s32 p;
    if (!on || !slot_ok() || gameInfo.mode != 4)
        return 0;
    memclear(out, sizeof *out);
    out->worldKeys = items.worldKeys;
    out->doorKeys = items.doorKeys;
    out->doorKeysOn = mode.doorKeys;
    out->crystals = items.crystals;
    out->placed = saveSlot[currentSaveSlot].hubLevel;
    out->needed = mode.crystalsNeeded;
    out->locateSpell = items.locateSpell;
    out->paused = gamePaused != 0;
    out->inHub = gameInfo.world == HUB && gameInfo.level <= HUB8;
    for (p = 0; p < G64AP_WORLDS && out->inHub; p++) {
        out->portalThere[p] = G64ApExitPlace(ATLANTIS_EXIT + p, &out->portal[p][0], &out->portal[p][1],
                                             &out->portal[p][2]);
        out->portalShut[p] = G64ApPortalShut(ATLANTIS_EXIT + p);
    }
    return 1;
}

s32 G64ApWorld(void) {
    return gameInfo.world;
}

s32 G64ApEntranceSlot(void) {
    return entranceSlot;
}

static void to_hub_from(s32 w) {
    gameInfo.level = (cheatActivated & 0x1000000) ? HUB8 : saveSlot[currentSaveSlot].hubLevel;
    gameInfo.world = HUB;
    /* The hub puts the glove at the portal of gameInfo.prevWorld: the portal in front of the world. */
    gameInfo.prevWorld = world_portal(w) + 1;
}

/* With door keys, the key of door n + 1 of world w (1 to 6): the doors with tags 1 to 3 after level n. */
static s32 next_door_open(s32 w, s32 n) {
    return !mode.doorKeys || (items.doorKeys >> ((w - 1) * 3 + n) & 1);
}

/* The levels behind an entrance are done: the next entrance in the world, or back to the hub or the wayroom, as
   after the same place in the game's own order. A level lost (a bonus level failed) goes back to the wayroom, and so
   does a level whose next door's key is missing. */
static void finish_slot(s32 complete) {
    s32 b = entranceSlot, w = b / 5 + 1, n = b % 5, open;
    entranceSlot = -1;
    if (complete && n < G64AP_SLOT_BOSS && next_door_open(w, n)) {
        entranceSlot = b + 1;
        gameInfo.level = G64ApSlotLevel(slot_target(b + 1));
    } else if (!complete || n != G64AP_SLOT_BOSS || (G64ApBonusOpen(w, &open) && open)) {
        gameInfo.level = WAYROOM;
        gameInfo.world = w;
    } else {
        to_hub_from(w);
    }
}

void G64ApAfterExit(s32 type, s32 fromLevel, s32 fromWorld) {
    s32 bit;
    if (!on || !slot_ok())
        return;
    if (warpLeaving >= 0) {
        /* A warp to another level: the level of the arrival point, and the entrance that level sits behind. */
        s32 to = warpLeaving, s;
        warpLeaving = -1;
        if (type == SUB_LEVEL_EXIT) {
            gameInfo.level = warpLevel[to];
            warpArriving = to;
            bit = G64ApLevelBit(warpLevel[to]);
            entranceSlot = -1;
            for (s = 0; s < G64AP_BITS && entrances_moved(); s++)
                if (slot_target(s) == bit)
                    entranceSlot = s;
            return;
        }
    }
    if (!entrances_moved()) {
        /* With door keys, a level's end leads to the next level only with that level's door key. */
        bit = G64ApLevelBit(fromLevel);
        if (type == LEVEL_EXIT && bit >= 0 && bit % 5 < G64AP_SLOT_BOSS && fromLevel < SPACEBOSS1
            && !next_door_open(bit / 5 + 1, bit % 5)) {
            gameInfo.level = WAYROOM;
            gameInfo.world = bit / 5 + 1;
        }
        return;
    }
    switch (type) {
        case ATLANTIS_EXIT:
        case CARNIVAL_EXIT:
        case PIRATES_EXIT:
        case PREHISTORIC_EXIT:
        case FEAR_EXIT:
        case SPACE_EXIT:
            gameInfo.world = portal_world(type - ATLANTIS_EXIT);
            entranceSlot = -1;
            break;
        case LEVEL_1_EXIT:
        case LEVEL_2_EXIT:
        case LEVEL_3_EXIT:
        case LEVEL_BOSS_EXIT:
        case LEVEL_BONUS_EXIT:
            if (fromLevel == WAYROOM && fromWorld >= 1 && fromWorld <= G64AP_WORLDS) {
                entranceSlot = (fromWorld - 1) * 5 + type - LEVEL_1_EXIT;
                gameInfo.level = G64ApSlotLevel(slot_target(entranceSlot));
            }
            break;
        case LEVEL_EXIT:
        case WORLD_EXIT:
        case BONUS_DONE_EXIT:
            if (entranceSlot >= 0)
                finish_slot((gameInfo.exitFlags & 2) != 0);
            break;
        case HUB_EXIT:
            if (entranceSlot >= 0)
                to_hub_from(entranceSlot / 5 + 1);
            else if (fromWorld >= 1 && fromWorld <= G64AP_WORLDS)
                gameInfo.prevWorld = world_portal(fromWorld) + 1;
            entranceSlot = -1;
            break;
        case QUIT_EXIT:
        case CAVE_EXIT:
            entranceSlot = -1;
            break;
    }
}

/* For tests: R's cycle of ball forms (the game's nextBallState), as pick-up numbers, for forms 0 to 6. */
void G64ApBallCycle(s32 *out) {
    extern s16 nextBallState[];
    s32 i;
    for (i = 0; i < 7; i++)
        out[i] = nextBallState[i];
}

/* For tests: 1 while a cameo plays, and 1 while a tip is open. */
s32 G64ApCameoActive(void) {
    return gameInfo.cameoActive != 0;
}

s32 G64ApReadingTip(void) {
    extern s32 readingTip;
    return readingTip != 0;
}

s32 G64ApEasyBall(void) {
    return easyBallControls != 0;
}

s32 G64ApLives(void) {
    return player.lives;
}

s32 G64ApHubTarget(void) {
    return slot_ok() ? saveSlot[currentSaveSlot].hubTarget : -1;
}

s32 G64ApLevel(void) {
    return gameInfo.level;
}

/* Numbers every garib in the level's lists: a mask of the numbers seen, and the count of garibs with a number. */
s32 G64ApNumberAll(u32 *seen, s32 words) {
    GaribGroup *g;
    Garib *b;
    s32 n = 0, k;
    for (k = 0; k < words; k++)
        seen[k] = 0;
    for (g = garibGroupList.head.next; g != &garibGroupList.head && g != NULL; g = g->next)
        for (b = g->garibs.head.next; b != &g->garibs.head && b != NULL; b = b->next) {
            s32 number = G64ApGaribNumber(b);
            if (number >= 0 && number < words * 32) {
                seen[number / 32] |= 1u << (number % 32);
                n++;
            }
        }
    return n;
}

/* For tests and for the design of in-level items: the level's tagged platforms and exits, its puzzles, and the
   glove's place, as lines of text into out. Returns the length written. */
s32 G64ApDescribe(char *out, s32 size) {
    Platform *p;
    Puzzle *z;
    s32 at = 0, n = 0;
#define PUT(...) do { if (at < size) at += snprintf(out + at, (size_t)(size - at), __VA_ARGS__); } while (0)
    PUT("level %d world %d garibs %d\n", gameInfo.level, gameInfo.world, numGaribs);
    PUT("hand %.0f %.0f %.0f\n", hand.pos.x, hand.pos.y, hand.pos.z);
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next, n++) {
        const char *name = "";
        if (p->tag == 0 && p->exitType == 0)
            continue;
        if (p->actor.inst != NULL && ((ObjectInstance *)p->actor.inst)->obj != NULL)
            name = ((Object *)((ObjectInstance *)p->actor.inst)->obj)->name;
        PUT("plat %d tag %d exit %d at %.0f %.0f %.0f name %.8s path %d motion %d orbit %d\n", n, p->tag, p->exitType,
            p->actor.pos.x, p->actor.pos.y, p->actor.pos.z, name, p->path != NULL, p->motion != NULL,
            p->orbit != NULL);
    }
    {
        Collectable *k;
        for (k = collectableList.head.next; k != &collectableList.head && k != NULL; k = k->next)
            PUT("pickup type %d tag %d active %d duration %d at %.0f %.0f %.0f\n", k->type, k->tag, k->active,
                k->duration, k->actor.pos.x, k->actor.pos.y, k->actor.pos.z);
    }
    n = 0;
    for (z = puzzleList.head.next; z != &puzzleList.head && z != NULL; z = z->next, n++) {
        PuzzleCond *c;
        PuzzleAction *a;
        PUT("puzzle %d needs %d times %d\n", n, z->conds.requiredCount, z->conds.timesLeft);
        for (c = z->conds.head.next; c != &z->conds.head && c != NULL; c = c->next)
            PUT("  cond type %d tag %d value %d\n", c->type, c->tag, c->value);
        for (a = z->actions.head.next; a != &z->actions.head && a != NULL; a = a->next)
            PUT("  act type %d tag %d value %g delay %d data %d %d %d %d %d %d\n", a->type, a->tag, a->value, a->delay,
                a->data[0], a->data[1], a->data[2], a->data[3], a->data[4], a->data[5]);
    }
#undef PUT
    return at < size ? at : size;
}

static f32 dist3(const Vec3 *a, const Vec3 *b) {
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    return sqrtf(x * x + y * y + z * z);
}

/* For tests: the garibs past the level's gate. A garib counts as past it when it is no farther from the level's end
   exit than the gate's object is, plus a margin of 100 units. This is a test of distance, not of the paths in the
   level. An enemy's garib counts at the enemy's start. Returns the number past it, or -1 for a level without a gate,
   an end exit or the gate's object. */
s32 G64ApGaribsPastGate(u32 *past, s32 words) {
    s32 want, g, k, n = 0, found = 0;
    Puzzle *z;
    Platform *p, *exitPlat = NULL, *gatePlat = NULL;
    f32 reach;
    for (k = 0; k < words; k++)
        past[k] = 0;
    g = G64ApGateOf(gameInfo.level, &want);
    if (g < 0)
        return -1;
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
        if (p->exitType == 1 && exitPlat == NULL)
            exitPlat = p;
    for (z = puzzleList.head.next, k = 0; z != &puzzleList.head && z != NULL && !found; z = z->next, k++) {
        PuzzleAction *a;
        if (k != want)
            continue;
        for (a = z->actions.head.next; a != &z->actions.head && a != NULL && !found; a = a->next) {
            if (a->tag == 0 || (a->type != ACTION_START_MOVE && a->type != ACTION_START_SPIN
                                && a->type != ACTION_SET_EXISTANCE && a->type != ACTION_START_ORBIT))
                continue;
            for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
                if (p->tag == a->tag) {
                    gatePlat = p;
                    found = 1;
                    break;
                }
        }
    }
    if (exitPlat == NULL || gatePlat == NULL)
        return -1;
    reach = dist3(&gatePlat->actor.pos, &exitPlat->actor.pos) + 100.0f;
    {
        GaribGroup *gg;
        Garib *b;
        for (gg = garibGroupList.head.next; gg != &garibGroupList.head && gg != NULL; gg = gg->next)
            for (b = gg->garibs.head.next; b != &gg->garibs.head && b != NULL; b = b->next) {
                s32 number = G64ApGaribNumber(b);
                if (number >= 0 && number < words * 32 && dist3(&b->sprite.pos, &exitPlat->actor.pos) <= reach) {
                    past[number / 32] |= 1u << (number % 32);
                    n++;
                }
            }
        for (k = 0; k < numberOfEnemies && k < 30; k++) {
            s32 number = enemyNumber[k];
            if (number >= 0 && number < words * 32 && dist3(&enemies[k].actor.pos, &exitPlat->actor.pos) <= reach) {
                past[number / 32] |= 1u << (number % 32);
                n++;
            }
        }
    }
    return n;
}

/* For tests: the level's gate puzzle meets its conditions now, as RunPuzzle would see it. Returns what
   G64ApGateHolds says, or -1 for a level without a gate. */
s32 G64ApTestMeetGate(void) {
    s32 want, n = 0;
    Puzzle *z;
    if (G64ApGateOf(gameInfo.level, &want) < 0)
        return -1;
    for (z = puzzleList.head.next; z != &puzzleList.head && z != NULL; z = z->next, n++)
        if (n == want)
            return G64ApGateHolds(z);
    return -1;
}

/* For tests: a sum of the place and turn of every platform the gate's puzzle moves. It changes when the gate opens. */
f32 G64ApGateSum(void) {
    s32 want, n = 0;
    Puzzle *z;
    f32 sum = 0.0f;
    if (G64ApGateOf(gameInfo.level, &want) < 0)
        return 0.0f;
    for (z = puzzleList.head.next; z != &puzzleList.head && z != NULL; z = z->next, n++) {
        PuzzleAction *a;
        if (n != want)
            continue;
        for (a = z->actions.head.next; a != &z->actions.head && a != NULL; a = a->next) {
            Platform *p;
            if (a->tag == 0)
                continue;
            for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
                if (p->tag == a->tag)
                    sum += p->actor.pos.x + p->actor.pos.y + p->actor.pos.z + p->actor.rotQuat.x + p->actor.rotQuat.y
                           + p->actor.rotQuat.z + p->actor.rotQuat.w;
        }
    }
    return sum;
}

/* The enemies that drop a garib when they are beaten (enemyStats' flag 0x40, as parse.c counts them). */
s32 G64ApEnemyGaribs(void) {
    s32 i, n = 0;
    for (i = 0; i < numberOfEnemies && i < 30; i++)
        n += (enemyStats[enemies[i].actor.type].flags & 0x40) != 0;
    return n;
}
PORT_C_END
