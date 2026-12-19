/* g64coopdx: the Archipelago mode's game side (docs/archipelago.md).
 *
 * The mode is off unless G64ApSetMode turns it on. With it off, every hook returns the game's own answer and changes
 * nothing.
 *
 * The game side never touches the network. The client (src/archipelago) sets the items the player holds, queues the
 * items that act once, and takes the events the game raises: a location checked, a life lost, the goal. G64ApFrame
 * runs at the start of each game update and does the work between frames. */
#ifndef G64AP_H
#define G64AP_H

struct Garib;
struct Puzzle;

#define G64AP_WORLDS 6
#define G64AP_BITS 30           /* 5 level bits for each world: 3 levels, the boss and the bonus */
#define G64AP_SLOT_BOSS 3
#define G64AP_SLOT_BONUS 4
#define G64AP_MAX_GARIBS 128    /* the most garibs a level may number: 80 is the most in the game */

/* A location's number: bit * 1000 + kind. The APWorld's id is its BASE_ID plus this number (data.py). */
#define G64AP_KIND_END 0
#define G64AP_KIND_ALL_GARIBS 1
#define G64AP_KIND_GARIB 100
#define G64AP_LOCATION(bit, kind) ((bit) * 1000 + (kind))

/* Items that act once (G64ApGive). */
#define G64AP_GIVE_LIFE 1
#define G64AP_GIVE_HEALTH 2
#define G64AP_GIVE_FROG 3
#define G64AP_GIVE_STUN 4
#define G64AP_GIVE_DEATH 5  /* a DeathLink death from another player */

/* Events the game raises (G64ApTakeEvent). */
#define G64AP_EVENT_LOCATION 1 /* value: the location's number */
#define G64AP_EVENT_DEATH 2    /* a life lost here, for DeathLink */
#define G64AP_EVENT_GOAL 3     /* value: the crystals placed */

typedef struct G64ApEvent {
    s32 kind;
    s32 value;
} G64ApEvent;

/* Moves that may be items (Move options). */
#define G64AP_MOVE_JUMP 0
#define G64AP_MOVE_DOUBLE_JUMP 1
#define G64AP_MOVE_CARTWHEEL 2
#define G64AP_MOVE_CRAWL 3
#define G64AP_MOVE_FIST_SLAM 4
#define G64AP_MOVE_CLIMB 5
#define G64AP_MOVE_PUSH 6
#define G64AP_MOVE_THROW 7
#define G64AP_MOVE_BOUNCE 8
#define G64AP_MOVE_SLAP 9
#define G64AP_MOVE_ROLL 10
#define G64AP_MOVE_CATCH 11
#define G64AP_MOVES 12

/* The game's warps (platforms with a teleport), without Fear Bonus's four edges. */
#define G64AP_WARPS 12

/* In-level items (Level Gates): a puzzle near a level's end that waits for its item. */
#define G64AP_GATES 17

typedef struct G64ApMode {
    s32 doorKeys;       /* the wayroom's doors open with keys */
    s32 garibsanity;    /* single garibs are locations */
    s32 crystalsNeeded; /* 1 to 7 */
    s32 levelGates;     /* in-level items hold their puzzles back */
    u32 moves;          /* bit m (G64AP_MOVE_): the move is an item, and missing until it arrives */
    s32 ballForms;      /* the ball's forms are items: R's cycle skips a form not held */
    s32 powerBall;      /* with ballForms: the Power Ball follows the Crystal Ball once it is held */
    /* Entrances. 0 keeps the game's own. portalTo[p]: 1 + the world (0 Atlantis to 5 Space) behind hub portal p.
       slotTo[b]: 1 + the level bit whose level the entrance at level bit b leads to. The entrance at a bit is the
       wayroom's door for it, and the end of the level before it in its world. */
    s8 portalTo[G64AP_WORLDS];
    s8 slotTo[G64AP_BITS];
    /* Warps. warpTo[i]: 0 keeps warp i's own arrival point; else 1 + the warp whose arrival point it leads to, in
       the same level or another (g64ap.c's warp table). */
    s8 warpTo[G64AP_WARPS];
    s32 keepGaribs;     /* a garib taken stays taken: on a later visit it is gone and counts toward the level's total */
} G64ApMode;

typedef struct G64ApItems {
    u32 worldKeys; /* bit w for world w, 0 (Atlantis) to 5 (Space) */
    u32 doorKeys;  /* bit w * 3 + n: n is 0 for level 2's door, 1 for level 3's, 2 for the boss's */
    s32 crystals;
    s32 locateSpell;
    u32 gates;     /* bit g for in-level item g (g64ap.c's gate table) */
    u32 moves;     /* bit m for move m (G64AP_MOVE_) */
    u32 balls;     /* bit f for ball form f (the game's BallMode): Bowling 1, Power 2, Bearing 3, Crystal 6 */
} G64ApItems;

/* The mode, and the items held. G64ApSetMode with NULL turns the mode off and empties the queues. */
void G64ApSetMode(const G64ApMode *mode);
s32 G64ApOn(void);
void G64ApSetItems(const G64ApItems *items);
/* Queues an item that acts once. Returns 0 when the queue is full. */
s32 G64ApGive(s32 kind);
/* Takes the oldest event. Returns 0 when there is none. */
s32 G64ApTakeEvent(G64ApEvent *out);
/* The level bit of a level (enum Level), or -1 for a level that has none. */
s32 G64ApLevelBit(s32 level);

/* Hooks in the game's code. */
void G64ApFrame(void);
void G64ApLevelLoaded(void);
s32 G64ApPortalShut(s32 exitType);
s32 G64ApDoorOpen(s32 tag, s32 gameOpens);
s32 G64ApSpell(void);
/* Moves: 1 when the mode holds back the hand's action (enum HandAction) or the double jump. */
s32 G64ApMoveBlocks(s32 action);
s32 G64ApDoubleJumpBlocked(void);
s32 G64ApPushBlocked(void);
/* R's next ball form for the ball's form, as a pick-up number, or -1 for the Rubber Ball. With the mode or its ball
   forms off, the game's own table. */
s32 G64ApNextBall(s32 form);
void G64ApBallCycle(s32 *out);
/* Entrances: after the game picks the level an exit leads to, the mode may change it (CheckForExits). */
void G64ApAfterExit(s32 type, s32 fromLevel, s32 fromWorld);
s32 G64ApBonusOpen(s32 world, s32 *open);
s32 G64ApSlotLevel(s32 bit);
/* What the window shows of a run, as icons and numbers (weemitt/src/port/menu.cpp): the keys held, the crystals
   held, placed and needed, the spell, and in the hub each portal's place and whether it is shut. */
typedef struct G64ApHud {
    u32 worldKeys;
    u32 doorKeys;
    s32 doorKeysOn;
    s32 crystals, placed, needed;
    s32 locateSpell;
    s32 paused;        /* the game's pause menu is open */
    s32 inHub;
    s32 portalThere[G64AP_WORLDS];
    s32 portalShut[G64AP_WORLDS];
    f32 portal[G64AP_WORLDS][3];
} G64ApHud;
/* Fills out and returns 1 with the mode on, in a level or the hub. */
s32 G64ApHudInfo(G64ApHud *out);
s32 G64ApEntranceSlot(void);
/* With entrances moved, in a wayroom: its portraits over the doors, in the doors' order (level 1, 2, 3, the boss, the
   bonus). For each, the middle of its plaque, the level its door leads to in the seed, and the address its plaque
   reads its picture from. Returns how many, at most max (5); 0 with the mode off, with entrances that stay, or
   outside a wayroom. The game's state only (the client's flyovers, docs/archipelago.md). */
s32 G64ApPortraits(f32 (*pos)[3], s32 *level, u32 *image, s32 max);
/* Warps: 1 when the warp on a platform leads to another level. The glove then leaves the level; a ball alone stays. */
struct Actor;
struct Platform;
s32 G64ApWarpLeaves(struct Actor *actor, struct Platform *platform);
/* For tests: the level's warps, their places and arrival points; the glove and ball put at a point. */
s32 G64ApWarpCount(void);
s32 G64ApWarpInfo(s32 k, s32 *warp, f32 *pad, f32 *arrival, s32 *flags);
void G64ApArrive(f32 x, f32 y, f32 z);
/* Kept garibs: the client tells the game which garibs an earlier play took (after G64ApSetMode). */
void G64ApSetGaribTaken(s32 bit, s32 number);
s32 G64ApGaribIsTaken(s32 bit, s32 number);
s32 G64ApGaribsHeld(void);
s32 G64ApGaribPlaceByNumber(s32 number, f32 *x, f32 *y, f32 *z);
s32 G64ApWorld(void);
s32 G64ApPlatformPlace(s32 tag, f32 *x, f32 *y, f32 *z);
/* The level file's puzzle number of a puzzle, counted from the first in the game's list, or -1. */
s32 G64ApPuzzleNumber(struct Puzzle *puzzle);
/* RunPuzzle, when a puzzle's conditions hold: 1 when an in-level item holds it back. The game then runs it when the
   item arrives in this level. */
s32 G64ApGateHolds(struct Puzzle *puzzle);
/* For tests: the gate of a level (its item number, or -1), its puzzle, and whether it waits to run now. */
s32 G64ApGateOf(s32 level, s32 *puzzle);
s32 G64ApGatePending(void);
s32 G64ApGaribsPastGate(u32 *past, s32 words);
s32 G64ApTestMeetGate(void);
f32 G64ApGateSum(void);
/* The run's start: 1 keeps the castle intro, 1 keeps Mr Tip's first tip. */
void G64ApSetStart(s32 keepIntro, s32 keepTip);
s32 G64ApSkipCameo(s32 tag);
s32 G64ApSkipFirstTip(void);
void G64ApGaribTaken(struct Garib *garib);
void G64ApEnemyGarib(struct Garib *garib, s32 enemy);
void G64ApLifeLost(void);

/* For tests: the level's garib count, the garibs the level file made, the enemies that drop one, the exit types. */
s32 G64ApGaribsInLevel(void);
s32 G64ApGaribsMade(void);
s32 G64ApEnemyGaribs(void);
u32 G64ApExitTypes(void);
/* For tests: a garib's number in the level, or -1. */
s32 G64ApGaribNumber(struct Garib *garib);
s32 G64ApExitPlace(s32 exitType, f32 *x, f32 *y, f32 *z);
s32 G64ApDoorSunk(s32 tag);
s32 G64ApCameoActive(void);
s32 G64ApReadingTip(void);
s32 G64ApEasyBall(void);
s32 G64ApLives(void);
s32 G64ApHubTarget(void);
s32 G64ApLevel(void);
s32 G64ApNumberAll(u32 *seen, s32 words);
s32 G64ApDescribe(char *out, s32 size);

#endif
