/* g64coopdx: the Non-stop mode's game side (g64nonstop.h). */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "save.h"
#include "actor.h"
#include "hand.h"
#include "platform.h"
#include "collision.h"
#include "sound.h"
#include "light.h"
#include "maths.h"
#include "g64players.h"
#include "delta.h"
#include "overlay.h"
#include "text.h"
#include "camera.h"
#include "g64nonstop.h"

extern s16 currentSaveSlot;
extern s32 numBalls;
extern s32 frameCount;
extern s16 musVol;
extern s16 sfxVol;
extern s32 curSoundMUSVol;
extern s32 curSoundFXVol;
extern s32 cheatActivated;
Platform *TagToFirstPlatform(s32 tag);
void DisableControl(s16 time);
void PrepareSong(u8 song);
s32 G64FramesRun(void);
s32 G64PlayerInLevel(s32 player);
void G64PlayerTakesExit(s32 player, s32 type);
unsigned int G64LuaSessionValue(int key);

/* game.c's type of the game's table of worlds. */
typedef struct WorldInfo {
    /* 0x00 */ s8 objBank;
    /* 0x01 */ s8 texBank;
    /* 0x02 */ s8 firstLevel;
    /* 0x03 */ u8 secondLevel;
    /* 0x04 */ s8 lastLevel;
    /* 0x05 */ u8 extraLevels[0x3];
    /* 0x08 */ char backdrop[0x10];
} WorldInfo; /* size = 0x18 */
extern WorldInfo worldInfo[];

/* The level the super-wayroom takes the place of, and its layout (src/client/nonstop.h). */
#define HALL CAVE
#define WORLDS 6
#define TAG(world, tag) (100 + 30 * (world) + (tag))
#define COPY_X(world) (-1400.0f * (f32)(WORLDS + 1 - (world)))
/* The fountain: a glove this near it starts the crystals' release. */
#define FOUNTAIN_NEAR 600.0f
/* A crystal's flight, and the frames between two crystals' starts. */
#define FLIGHT 40
#define STAGGER 10
/* With EACH PLAYER FINISHES: the frames from a player's arrival at the fountain to their finish. A player who is there
   alone finishes when their last crystal starts. */
#define FINISH_AFTER (6 * STAGGER)
/* With EACH PLAYER FINISHES: the frames from a player's finish to their exit to the outro. The game's own ending
   takes about as long. */
#define FINISH_LEAVE 160

/* The mode, set by the client. */
static s32 mode;
/* The session's frame at the level's start. */
static u32 startClock;
/* The start record's world. */
static s32 arrival;
/* The part whose song plays: 1 to 6 for a world, 7 for the cave. */
static s32 part;
/* The release: the frame of the level it started at (-1 for none), its first and last crystal, its player with EACH
   PLAYER FINISHES (or -1), and where it began. With EACH PLAYER FINISHES it is a picture only: one plays at a time, and
   the finishes don't wait for it. */
static s32 releaseAt = -1, releaseFirst, releaseLast, releasePlayer = -1;
static f32 releaseX, releaseY, releaseZ;
/* Each pedestal's place, taken when the release starts: its flight moves it. */
static f32 homeX[8], homeZ[8];
/* The level's frame at which the timer stopped, or -1: the last crystal's start, or the latest finish. */
static s32 stopAt = -1;
/* With EACH PLAYER FINISHES: the players who finished in this level, the player of the last finish (or -1), 1 in
   the frame of a finish (the host reads it), 1 when the stop is such a finish, 1 once the pedestals' places are taken,
   the level's frame at which each player came to the fountain (or -1), and the one at which each finished player leaves
   for the outro (or -1). */
static u32 finishedHere;
static s32 finishPlayer = -1, finishReport, soloStop, homeSet;
static s32 nearAt[G64_MAX_PLAYERS], leaveAt[G64_MAX_PLAYERS];
/* While a bank of the super-wayroom loads, its world. Set and cleared within one call of G64LoadPackBanks. */
static s32 loadWorld;
s32 g64NonStopRemapped, g64NonStopKept;

void G64SetNonStop(s32 m) {
    mode = m == G64_NONSTOP_WAYROOM || m == G64_NONSTOP_STRAIGHT ? m : G64_NONSTOP_OFF;
}

void G64SetNonStopClock(u32 clock) {
    startClock = clock;
}

u32 G64NonStopClock(void) {
    return startClock + (u32)G64FramesRun();
}

s32 G64NonStop(void) {
    return mode;
}

s32 G64NonStopDeaths(s32 player) {
    if (mode == G64_NONSTOP_OFF || player < 0 || player >= G64_MAX_PLAYERS)
        return 0;
    return (s32)((G64LuaSessionValue(G64_NONSTOP_DEATHS_KEY + player / 4) >> (8 * (player % 4))) & 0xFF);
}

s32 G64NonStopHall(void) {
    return mode != G64_NONSTOP_OFF && gameInfo.level == HALL;
}

void G64NonStopArrive(s32 world) {
    s32 p;
    if (mode == G64_NONSTOP_OFF)
        return;
    arrival = world;
    part = 0;
    releaseAt = -1;
    stopAt = -1;
    finishedHere = 0;
    finishPlayer = -1;
    finishReport = soloStop = homeSet = 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++)
        nearAt[p] = leaveAt[p] = -1;
}

/* The option EACH PLAYER FINISHES is on: the session's value of the packs' option 5 is its value plus 1. */
static s32 Alone(void) {
    return mode != G64_NONSTOP_OFF && G64LuaSessionValue(G64_NONSTOP_ALONE_KEY) == 2;
}

/* With EACH PLAYER FINISHES: player p has finished, here or in another level. */
static s32 Finished(s32 p) {
    return ((finishedHere >> p) & 1) || G64LuaSessionValue(G64_NONSTOP_FINISH_KEY + p) != 0;
}

/* With EACH PLAYER FINISHES: player p has taken the end of every level the run needs (the host's count). */
static s32 MayFinish(s32 p) {
    return (G64LuaSessionValue(G64_NONSTOP_MAY_FINISH_KEY) >> p) & 1;
}

/* The gate where the players arrive: gate w in world w's part, gate 7 at the bridge. The hall reached from a level of
   the hub's world (the session's start) has gate 1 until the last world is done. */
static s32 ArrivalGate(void) {
    if (arrival >= 1 && arrival <= WORLDS)
        return arrival;
    return gameInfo.worldComplete[WORLDS] ? WORLDS + 1 : 1;
}

s32 G64NonStopFirstGate(s32 n) {
    if (!G64NonStopHall())
        return n == 1;
    return n == ArrivalGate();
}

s32 G64NonStopDoor(s32 type) {
    return G64NonStopHall() && type >= G64_NONSTOP_EXIT_FIRST && type <= G64_NONSTOP_EXIT_LAST;
}

s32 G64NonStopExit(s32 type, s32 *level, s32 *world) {
    s32 w = gameInfo.world;
    if (mode == G64_NONSTOP_OFF)
        return 0;
    if (G64NonStopDoor(type)) {
        w = (type - G64_NONSTOP_EXIT_FIRST) / 5 + 1;
        *level = (&worldInfo[w].firstLevel)[(type - G64_NONSTOP_EXIT_FIRST) % 5];
        *world = w;
        return 1;
    }
    switch (type) {
        case WORLD_EXIT:
            /* A boss's end. After the last world, the bridge to the fountain. */
            if (w >= WORLDS || w < 1) {
                *level = HALL;
                *world = HUB;
            } else if (mode == G64_NONSTOP_STRAIGHT) {
                *level = worldInfo[w + 1].firstLevel;
                *world = w + 1;
            } else {
                *level = HALL;
                *world = w + 1;
            }
            return 1;
        case BONUS_DONE_EXIT:
        case HUB_EXIT:
        case QUIT_EXIT:
            *level = HALL;
            *world = gameInfo.level == HALL ? arrival : w;
            return 1;
        case GAME_WON_EXIT:
            /* With EACH PLAYER FINISHES a finish may come from any world's part: every finished player goes to the
               same outro. */
            if (!Alone())
                return 0;
            *level = OUTRO;
            *world = HUB;
            return 1;
        default:
            return 0;
    }
}

void G64NonStopExitSave(s32 type, s32 *complete) {
    if (G64NonStopDoor(type))
        *complete = 0;
}

/* Door tag (1 to 4) of world w is open: the game's rule for the way room (StartNewLevel, BonusOpen). */
static s32 DoorOpen(s32 w, s32 tag) {
    s32 levels = saveSlot[currentSaveSlot].levels, garibs = saveSlot[currentSaveSlot].allGaribs, b = (w - 1) * 5;
    if (tag == 4)
        return ((levels >> (b + 4)) & 1) || (((garibs >> b) & 1) && ((garibs >> (b + 1)) & 1) && ((garibs >> (b + 2)) & 1));
    return (cheatActivated & 0x2000000) || ((levels >> (b + tag - 1)) & 1) || ((levels >> (b + tag)) & 1);
}

static void OpenDoors(void) {
    s32 w, tag;
    Platform *platform;
    for (w = 1; w <= WORLDS; w++)
        for (tag = 1; tag <= 4; tag++) {
            if (!DoorOpen(w, tag) || (platform = TagToFirstPlatform(TAG(w, tag))) == NULL ||
                platform->actor.pos.y == -5000.0f)
                continue;
            platform->actor.pos.y = -5000.0f;
            InitPlanes(platform->actor.inst->obj->mesh, &platform->actor.pos, platform->actor.faces,
                       &platform->actor.scale, &platform->actor.rotQuat, 1);
        }
}

/* The walk's band (src/client/nonstop.c, WALK_Z and WALK_HALF), and how far from a doorway's middle its end lies. */
#define WALK_NEAR 880.0f
#define WALK_FAR 1080.0f
#define DOORWAY_HALF 120.0f
/* The faces that OpenWalk took out of the collisions in this level. */
static s32 walkOpened;

/* 1 when a face of the landscape closes the end of a doorway on the walk: a wall that faces into the doorway (-z),
   with its three corners at one z in the walk's band, within DOORWAY_HALF of the middle of a world's doorway or of
   the cave's way in, at x 0. */
static s32 DoorwayEnd(const CollFace *f) {
    f32 z = f->edgeStart[0].z, x = f->edgeStart[0].x, d;
    s32 c, w;
    if (f->plane.z > -0.99f || z < WALK_NEAR || z > WALK_FAR)
        return 0;
    for (c = 1; c < 3; c++)
        if (f->edgeStart[c].z - z > 1.0f || z - f->edgeStart[c].z > 1.0f)
            return 0;
    for (w = 1; w <= WORLDS + 1; w++) {
        d = x - (w <= WORLDS ? COPY_X(w) : 0.0f);
        if (d > -DOORWAY_HALF && d < DOORWAY_HALF)
            return 1;
    }
    return 0;
}

/* The end of each world's doorway (z 902) and of the cave's way in (z 988) is a wall that faces into the doorway. In
   the game a player goes through an exit before it. Here the walk lies behind it: a glove could come in from the walk,
   but not go out. OpenWalk takes these faces out of the collisions: CollideActorWithPlane passes over a face without
   its projection. Their picture stays. */
static void OpenWalk(void) {
    Actor *a;
    u32 k;
    walkOpened = 0;
    for (a = collisionList.head.collNext; a != &collisionList.head; a = a->collNext) {
        if (a->inst == NULL || a->inst->obj == NULL || a->inst->obj->mesh == NULL || a->faces == NULL)
            continue;
        for (k = 0; k < a->inst->obj->mesh->numFaces; k++) {
            CollFace *f = &a->faces[k];
            if (!DoorwayEnd(f))
                continue;
            f->proj[0] = f->proj[1] = f->proj[2] = f->proj[3] = 0.0f;
            walkOpened++;
        }
    }
}

s32 G64NonStopWalkOpened(void) {
    return walkOpened;
}

void G64NonStopLevelLoaded(void) {
    walkOpened = 0;
    if (!G64NonStopHall())
        return;
    /* The first crystal is due from the start: the game gives it in the intro, before the cave. */
    if (saveSlot[currentSaveSlot].hubTarget == 0)
        saveSlot[currentSaveSlot].hubTarget = 1;
    OpenDoors();
    OpenWalk();
}

void G64NonStopDoorsAgain(void) {
    if (G64NonStopHall())
        OpenDoors();
}

void G64NonStopNoFade(void) {
    if (mode == G64_NONSTOP_OFF)
        return;
    gameInfo.fade = 0;
    gameInfo.fade2 = 0;
    gameInfo.starZ = 0;
    gameInfo.starZTarget = 0;
    /* StartNewLevel set the music and the effects to 0, and the frame's code raises them by a tenth of what is left
       each frame. Here they start where that ends: the songs' crossfade then plays at the player's volume. */
    musVol = (s16)((curSoundMUSVol * 0x7FFF) / 160);
    sfxVol = (s16)((curSoundFXVol * 0x7FFF) / 160);
}

s32 G64NonStopSkipCountdown(void) {
    /* Only the level's opening: a death's respawn keeps its countdown. */
    return mode != G64_NONSTOP_OFF && frameCount <= 2;
}

/* The first present player's glove, or 0. */
static s32 FirstGlove(f32 *x, f32 *y, f32 *z) {
    s32 p;
    for (p = 0; p < G64_MAX_PLAYERS; p++)
        if (G64PlayerPosition(p, x, y, z))
            return 1;
    return 0;
}

static u8 PartSong(s32 k) {
    return k >= 1 && k <= WORLDS ? levelInfo[(s32)worldInfo[k].firstLevel].song : levelInfo[HALL].song;
}

/* The part of the super-wayroom at x: 0 for the cave, 1 for the world next to it (COPY_X), and so on. */
static s32 part_at(f32 x) {
    s32 k = (s32)((-x + 700.0f) / 1400.0f);
    return k < 0 ? 0 : k > WORLDS ? WORLDS : k;
}

/* Each part's song, by where the first present player's glove is. A part takes over only 100 units inside it. */
static void Songs(void) {
    f32 x, y, z, d;
    s32 k;
    if (!FirstGlove(&x, &y, &z))
        return;
    k = WORLDS + 1 - part_at(x);
    d = x - (k <= WORLDS ? COPY_X(k) : 0.0f);
    if (part != 0 && k != part && (d < -600.0f || d > 600.0f))
        return;
    if (k != part) {
        part = k;
        PrepareSong(PartSong(k));
    }
}

static void Zap(Vec3 *from, Vec3 *to) {
    s32 r = Random(160) + 40, g = Random(60) + 195, b = Random(160) + 40;
    AddLightning(from, to, (u8)r, (u8)g, (u8)b, 8, 1, 6, 0.5f, 1.0f);
}

/* 1 when player p is in the level and near the fountain, with their place in *at. */
static s32 NearFountain(Platform *fountain, s32 p, Vec3 *at) {
    f32 dx, dz;
    if (!G64PlayerPosition(p, &at->x, &at->y, &at->z))
        return 0;
    dx = at->x - fountain->actor.pos.x;
    dz = at->z - fountain->actor.pos.z;
    return dx * dx + dz * dz < FOUNTAIN_NEAR * FOUNTAIN_NEAR;
}

/* With EACH PLAYER FINISHES: each player's finish comes FINISH_AFTER frames after they came to the fountain, whoever's
   crystals fly. The host reads one finish a frame. Of players who came in the same frame, the next one's finish is
   told a frame later, with the same time. */
static void Finishes(Platform *fountain) {
    s32 now = G64FramesRun(), p, next = -1;
    Vec3 at;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        if (nearAt[p] < 0 && MayFinish(p) && !Finished(p) && NearFountain(fountain, p, &at))
            nearAt[p] = now;
        if (nearAt[p] >= 0 && !Finished(p) && now - nearAt[p] >= FINISH_AFTER && (next < 0 || nearAt[p] < nearAt[next]))
            next = p;
    }
    if (next < 0)
        return;
    stopAt = nearAt[next] + FINISH_AFTER;
    soloStop = 1;
    finishedHere |= 1u << next;
    finishPlayer = next;
    finishReport = 1;
    leaveAt[next] = stopAt + FINISH_LEAVE;
    /* A player whose own crystals didn't fly gets the last crystal's lightning and sound. */
    if (next != releasePlayer && G64PlayerPosition(next, &at.x, &at.y, &at.z)) {
        at.y += 20.0f;
        Zap(&fountain->actor.pos, &at);
        PlaySample(60, &at, 100, 128 + 8 * 6);
    }
}

/* The crystals the players hold fly from the glove to their pedestals, a new one every STAGGER frames. */
static void Fountain(void) {
    Platform *fountain = TagToFirstPlatform(10), *platform;
    s32 now = G64FramesRun(), j, t, p, first = -1;
    f32 k;
    Vec3 from;
    s32 alone = Alone();
    if (fountain == NULL)
        return;
    /* Not while everybody's crystals fly: the option may change then. */
    if (alone && (releaseAt < 0 || releasePlayer >= 0))
        Finishes(fountain);
    if (releaseAt < 0) {
        /* With EACH PLAYER FINISHES the crystals are each player's own: all 7 fly for a player who may finish and
           hasn't. The hub's count of crystals stays as it is. */
        if (!alone && saveSlot[currentSaveSlot].hubLevel >= saveSlot[currentSaveSlot].hubTarget)
            return;
        /* The walk and the cave are open from the start (OpenWalk). The crystals wait until all 7 are due: every
           world is done. */
        if (!alone && saveSlot[currentSaveSlot].hubTarget < 7)
            return;
        for (p = 0; p < G64_MAX_PLAYERS && (alone || first < 0); p++) {
            if ((alone && (nearAt[p] < 0 || Finished(p) || (first >= 0 && nearAt[p] >= nearAt[first]))) ||
                !NearFountain(fountain, p, &from))
                continue;
            first = p;
            releaseX = from.x;
            releaseY = from.y + 20.0f;
            releaseZ = from.z;
        }
        if (first < 0)
            return;
        releaseAt = now;
        releaseFirst = alone ? 1 : saveSlot[currentSaveSlot].hubLevel + 1;
        releaseLast = alone ? 7 : MIN(saveSlot[currentSaveSlot].hubTarget, 7);
        releasePlayer = alone ? first : -1;
        /* A crystal that flew before sits on its pedestal, at its place: alone, the places are taken once. */
        for (j = releaseFirst; j <= releaseLast && !(alone && homeSet); j++)
            if ((platform = TagToFirstPlatform(j)) != NULL) {
                homeX[j] = platform->actor.pos.x;
                homeZ[j] = platform->actor.pos.z;
            }
        homeSet = alone;
    }
    for (j = releaseFirst; j <= releaseLast; j++) {
        t = now - releaseAt - STAGGER * (j - releaseFirst);
        if (t < 0 || t > FLIGHT || (platform = TagToFirstPlatform(j)) == NULL)
            continue;
        if (t == 0 && j == 7 && releasePlayer < 0) {
            /* The last crystal: the timer stops, and the players are held. */
            stopAt = now;
            soloStop = 0;
        }
        if (t == 0) {
            from.x = releaseX;
            from.y = releaseY;
            from.z = releaseZ;
            Zap(&fountain->actor.pos, &from);
            PlaySample(60, &from, 100, 128 + 8 * (j - releaseFirst));
        }
        if (t < FLIGHT) {
            /* A straight line with an arc over it. */
            k = (f32)t / FLIGHT;
            platform->actor.pos.x = releaseX + (homeX[j] - releaseX) * k;
            platform->actor.pos.z = releaseZ + (homeZ[j] - releaseZ) * k;
            platform->actor.pos.y = releaseY + (-30.0f - releaseY) * k + 120.0f * k * (1.0f - k);
            platform->actor.alpha = 255;
            continue;
        }
        platform->actor.pos.x = homeX[j];
        platform->actor.pos.z = homeZ[j];
        platform->actor.pos.y = -30.0f;
        if (releasePlayer < 0) {
            if (saveSlot[currentSaveSlot].hubLevel < saveSlot[currentSaveSlot].hubTarget)
                saveSlot[currentSaveSlot].hubLevel++;
            numBalls++;
        } else if (numBalls < 7) {
            /* The pedestals' glow (DoCaveStuff) counts the crystals in, 7 at most. */
            numBalls++;
        }
        InitPlanes(platform->actor.inst->obj->mesh, &platform->actor.pos, platform->actor.faces,
                   &platform->actor.scale, &platform->actor.rotQuat, 1);
        PlaySample(97, &platform->actor.pos, 100, 128);
        Zap(&fountain->actor.pos, &platform->actor.pos);
    }
    if (now - releaseAt >= STAGGER * (releaseLast - releaseFirst) + FLIGHT)
        releaseAt = -1;
}

/* With EACH PLAYER FINISHES: a player who finished here leaves for the outro, alone, FINISH_LEAVE frames later. */
static void Leave(void) {
    s32 p, now = G64FramesRun();
    for (p = 0; p < G64_MAX_PLAYERS; p++)
        if (leaveAt[p] >= 0 && now >= leaveAt[p]) {
            leaveAt[p] = -1;
            if (G64PlayerInLevel(p))
                G64PlayerTakesExit(p, GAME_WON_EXIT);
        }
}

void G64NonStopTick(void) {
    if (!G64NonStopHall() || !deltaTick)
        return;
    finishReport = 0;
    Songs();
    Fountain();
    Leave();
    if (G64NonStopHold())
        DisableControl(2);
}

s32 G64NonStopHold(void) {
    return G64NonStopHall() && stopAt >= 0 && !soloStop;
}

s32 G64NonStopFinished(u32 *clock) {
    if (mode == G64_NONSTOP_OFF || !finishReport || finishPlayer < 0)
        return -1;
    *clock = startClock + (u32)stopAt;
    return finishPlayer;
}

s32 G64NonStopStopPlayer(void) {
    return mode != G64_NONSTOP_OFF && soloStop ? finishPlayer : -1;
}

s32 G64NonStopStopFrame(void) {
    return mode != G64_NONSTOP_OFF ? stopAt : -1;
}

s32 G64NonStopStopClock(u32 *out) {
    if (G64NonStopStopFrame() < 0)
        return 0;
    *out = startClock + (u32)stopAt;
    return 1;
}

s32 G64NonStopLoadWorld(void) {
    return loadWorld;
}

void G64NonStopSetLoadWorld(s32 world) {
    loadWorld = world;
}

/* For tests: the fade, the stars, the frames without control of the player in the globals, the hub's crystals in
   (hubLevel) and due (hubTarget). */
void G64NonStopTestState(s32 out[5]) {
    out[0] = gameInfo.fade;
    out[1] = gameInfo.starZ;
    out[2] = handControl.noControlTimer;
    out[3] = saveSlot[currentSaveSlot].hubLevel;
    out[4] = saveSlot[currentSaveSlot].hubTarget;
}

/* ---- The medal ceremony */

extern Overlay tipOverlay2;
struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
void AddOverlay(Overlay *overlay);
int G64FontDraws(char c, s32 font);
/* The session's values of the run (src/client/imsg.h and the packs' script.lua): the timer's stop, plus 1, and the
   first of the four values of the wins. */
#define STOP_KEY 1
#define WINS_KEY 2
/* Frames between two medals' arrival. */
#define MEDAL_STEP 15

s32 G64NonStopMedalsOf(const u32 wins[4], u32 present, s32 player[16], s32 count[16], s32 medal[16]) {
    s32 p, q, n = 0, taking = 0, w[16], order[16], rank;
    for (p = 0; p < 16; p++) {
        w[p] = (s32)((wins[p / 4] >> (8 * (p % 4))) & 0xFF);
        if (w[p] > 0 || ((present >> p) & 1))
            order[taking++] = p;
    }
    if (taking < 2)
        return 0;
    /* The most wins first; on a tie the lower number. An insertion sort: 16 at most. */
    for (p = 1; p < taking; p++)
        for (q = p; q > 0 && w[order[q]] > w[order[q - 1]]; q--) {
            s32 t = order[q];
            order[q] = order[q - 1];
            order[q - 1] = t;
        }
    for (p = 0; p < taking; p++) {
        for (rank = 1, q = 0; q < taking; q++)
            rank += w[order[q]] > w[order[p]];
        if (rank > 3 || w[order[p]] == 0)
            break;
        player[n] = order[p];
        count[n] = w[order[p]];
        medal[n] = rank;
        n++;
    }
    return n;
}

/* With EACH PLAYER FINISHES: the finish that the ceremony counts from, on the session's clock. In the outro it is the
   first finish of a player here: the ceremony shows once, whoever comes later. In other levels it is the first one
   whose ceremony isn't over: a finish close behind another doesn't start it again. 0 without one. The packs' script
   has the same rule (ceremony in script.lua). */
static s32 CeremonyStart(u32 *start) {
    u32 v, clock = G64NonStopClock();
    s32 p, any = 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        if (!G64PlayerInLevel(p) || !Finished(p))
            continue;
        /* The host's value of a finish comes some frames later. */
        v = (finishedHere >> p) & 1 ? startClock + (u32)(nearAt[p] + FINISH_AFTER)
                                    : G64LuaSessionValue(G64_NONSTOP_FINISH_KEY + p) - 1;
        if (gameInfo.level != OUTRO &&
            (s32)(clock - v) >= G64_NONSTOP_CEREMONY_FROM + G64_NONSTOP_CEREMONY_FRAMES)
            continue;
        if (!any || v < *start) {
            *start = v;
            any = 1;
        }
    }
    return any;
}

s32 G64NonStopCeremonyTime(void) {
    u32 stop = 0, v;
    s32 t;
    if (mode == G64_NONSTOP_OFF)
        return -1;
    if (Alone() && !G64NonStopHold()) {
        if (!CeremonyStart(&stop))
            return -1;
    } else if (!G64NonStopStopClock(&stop)) {
        /* In a level after the super-wayroom: the stop that the script keeps in the session's value 1. */
        v = G64LuaSessionValue(STOP_KEY);
        if (v == 0)
            return -1;
        stop = v - 1;
    }
    t = (s32)(G64NonStopClock() - stop) - G64_NONSTOP_CEREMONY_FROM;
    return t >= 0 && t < G64_NONSTOP_CEREMONY_FRAMES ? t : -1;
}

s32 G64NonStopMedals(s32 player[16], s32 count[16], s32 medal[16]) {
    u32 wins[4], present = 0;
    s32 k;
    if (G64NonStopCeremonyTime() < 0)
        return 0;
    for (k = 0; k < 4; k++)
        wins[k] = G64LuaSessionValue(WINS_KEY + k);
    for (k = 0; k < 16; k++)
        if (G64PlayerInLevel(k))
            present |= 1u << k;
    return G64NonStopMedalsOf(wins, present, player, count, medal);
}

/* A text with the characters the font draws, in capitals; any other becomes a space. */
static char *font_text(char *out, s32 size, const char *text, s32 font) {
    s32 n = 0;
    for (; text != NULL && *text != 0 && n < size - 1; text++) {
        char c = *text >= 'a' && *text <= 'z' ? *text - 'a' + 'A' : *text;
        out[n++] = G64FontDraws(c, font) ? c : ' ';
    }
    out[n] = 0;
    return out;
}

/* ---- The doors' names (G64NonStopDoorView) */

extern Actor camera;
extern s16 fieldOfView;
/* A name is this high over its door's exit, which lies on the floor of the doorway. */
#define DOOR_NAME_HEIGHT 95.0f
/* Names show for the doors this near the camera, at most DOOR_NAMES of them, the nearest. They fade out over the last
   DOOR_NAME_FADE units. */
#define DOOR_NAME_FAR 1100.0f
#define DOOR_NAME_FADE 300.0f
#define DOOR_NAMES 4

s32 G64NonStopDoorPlaces(f32 (*pos)[3], s32 *level, s32 max) {
    Platform *platform;
    s32 n = 0, l, w;
    if (!G64NonStopHall())
        return 0;
    for (platform = platformList.head.next; platform != &platformList.head && platform != NULL && n < max;
         platform = platform->next) {
        if (!G64NonStopDoor(platform->exitType) || !G64NonStopExit(platform->exitType, &l, &w))
            continue;
        pos[n][0] = platform->actor.pos.x;
        pos[n][1] = platform->actor.pos.y + DOOR_NAME_HEIGHT;
        pos[n][2] = platform->actor.pos.z;
        level[n] = l;
        n++;
    }
    return n;
}

/* Where a place of the level is in the 320 by 240 picture, from the camera in the globals as the game sets up its
   view (SetupViewing in main.c), and how far in front of the camera. 0 when it's behind the camera or off the
   picture. */
static s32 door_screen(const f32 at[3], f32 *sx, f32 *sy, f32 *depth) {
    f32 f[3], s[3], u[3], d[3], len, x, y, z, focal;
    s32 k;
    for (k = 0; k < 3; k++)
        f[k] = (&cameraInfo.actor.pos.x)[k] - (&camera.pos.x)[k];
    len = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (len < 0.001f || fieldOfView <= 0 || fieldOfView >= 180)
        return 0;
    for (k = 0; k < 3; k++)
        f[k] /= len;
    /* Right is forward across up (0, 1, 0); the view's up is right across forward. */
    s[0] = -f[2];
    s[1] = 0.0f;
    s[2] = f[0];
    len = sqrtf(s[0] * s[0] + s[2] * s[2]);
    if (len < 0.001f)
        return 0;
    s[0] /= len;
    s[2] /= len;
    u[0] = s[1] * f[2] - s[2] * f[1];
    u[1] = s[2] * f[0] - s[0] * f[2];
    u[2] = s[0] * f[1] - s[1] * f[0];
    for (k = 0; k < 3; k++)
        d[k] = at[k] - (&camera.pos.x)[k];
    x = d[0] * s[0] + d[1] * s[1] + d[2] * s[2];
    y = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
    z = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    if (z < 20.0f)
        return 0;
    /* The picture is 4 by 3, and fieldOfView is its height in degrees. */
    focal = 120.0f / tanf((f32)fieldOfView * 3.14159265f / 360.0f);
    *sx = 160.0f + x / z * focal;
    *sy = 120.0f - y / z * focal;
    *depth = z;
    return *sx > 0.0f && *sx < 320.0f && *sy > 16.0f && *sy < 224.0f;
}

void G64NonStopTestCamera(const f32 eye[3], const f32 at[3]) {
    camera.pos.x = eye[0];
    camera.pos.y = eye[1];
    camera.pos.z = eye[2];
    cameraInfo.actor.pos.x = at[0];
    cameraInfo.actor.pos.y = at[1];
    cameraInfo.actor.pos.z = at[2];
}

s32 G64NonStopDoorView(const char *const *levelNames, s32 count) {
    f32 pos[30][3], sx[DOOR_NAMES], sy[DOOR_NAMES], far[DOOR_NAMES], x, y, depth;
    s32 level[30], pick[DOOR_NAMES], n = G64NonStopDoorPlaces(pos, level, 30), shown = 0, i, k;
    char text[32];
    if (levelNames == NULL)
        return 0;
    /* The nearest few that are in the picture, of the part of the room that the camera is in: the doors of the part
       next to it are behind a wall. */
    for (i = 0; i < n; i++) {
        if (part_at(pos[i][0]) != part_at(camera.pos.x))
            continue;
        if (level[i] < 0 || level[i] >= count || !door_screen(pos[i], &x, &y, &depth) || depth > DOOR_NAME_FAR)
            continue;
        for (k = shown; k > 0 && far[k - 1] > depth; k--) {
            if (k < DOOR_NAMES) {
                pick[k] = pick[k - 1];
                sx[k] = sx[k - 1];
                sy[k] = sy[k - 1];
                far[k] = far[k - 1];
            }
        }
        if (k < DOOR_NAMES) {
            pick[k] = i;
            sx[k] = x;
            sy[k] = y;
            far[k] = depth;
            if (shown < DOOR_NAMES)
                shown++;
        }
    }
    SetFont(1);
    for (i = k = 0; k < shown; k++) {
        f32 fade = (DOOR_NAME_FAR - far[k]) / DOOR_NAME_FADE;
        u8 alpha = (u8)(fade >= 1.0f ? 252 : 252 * fade);
        /* The font at 0.7 is about 6.2 units of the picture's 320 a letter (measured). A name that would run off the
           picture's side doesn't show. */
        f32 half = 3.1f * (f32)strlen(font_text(text, (s32)sizeof text, levelNames[level[pick[k]]], 1)) + 2.0f;
        if (sx[k] - half < 4.0f || sx[k] + half > 316.0f)
            continue;
        NEW_TEXT((s16)sx[k], (s16)sy[k], 255, 255, 255, alpha, 0.7f, 0.7f, 1, text, 1);
        i++;
    }
    SetFont(0);
    return i;
}

/* ---- The portraits' flyovers (G64NonStopPortraits)

   Each door of a world's part has a portrait over it: plaque tags 11 to 15 of the wayroom, in the order of the
   doors. Tags 21 to 25 are the same plaques for a level whose garibs are all found: DoWayRoom (boss.c) trades the two
   places, so the one that is higher shows. Each plaque is one quad with one picture: the display list loads the
   picture with a G_SETTIMG and a G_LOADBLOCK. */
#define PORTRAIT_TAG 11
#define PORTRAIT_TAG_DONE 21
#define PORTRAIT_COMMANDS 64
#define CMD_ENDDL 0xB8
#define CMD_SETTIMG 0xFD
#define CMD_LOADTLUT 0xF0
#define CMD_LOADBLOCK 0xF3
#define CMD_LOADTILE 0xF4

/* The plaque of the two with tags a and b that shows: the higher one. NULL when neither has a model. */
static Platform *ShownPlaque(s32 a, s32 b) {
    Platform *pa = TagToFirstPlatform(a), *pb = TagToFirstPlatform(b);
    if (pa == NULL || (pb != NULL && pb->actor.pos.y > pa->actor.pos.y))
        pa = pb;
    if (pa == NULL || pa->actor.inst == NULL || pa->actor.inst->obj == NULL)
        return NULL;
    return pa;
}

/* The plaque of portrait i (world i / 5 + 1, door i % 5) that shows, or NULL. */
static Platform *Portrait(s32 i) {
    s32 w = i / 5 + 1, k = i % 5;
    return ShownPlaque(TAG(w, PORTRAIT_TAG + k), TAG(w, PORTRAIT_TAG_DONE + k));
}

/* The middle of a plaque's quad: the plaque's place is above it. */
static void PlaqueMiddle(Platform *platform, f32 pos[3]) {
    Mesh *mesh = (Mesh *)platform->actor.inst->obj->mesh;
    s32 k;
    pos[0] = platform->actor.pos.x;
    pos[1] = platform->actor.pos.y;
    pos[2] = platform->actor.pos.z;
    if (mesh != NULL && mesh->numVerts > 0 && mesh->verts != NULL) {
        f32 sum[3] = {0.0f, 0.0f, 0.0f};
        Vec3 *v = (Vec3 *)mesh->verts;
        for (k = 0; k < mesh->numVerts; k++) {
            sum[0] += v[k].x;
            sum[1] += v[k].y;
            sum[2] += v[k].z;
        }
        for (k = 0; k < 3; k++)
            pos[k] += sum[k] / (f32)mesh->numVerts;
    }
}

s32 G64NonStopPortraits(f32 (*pos)[3], s32 *level, s32 max) {
    s32 i, n = 0, w;
    Platform *platform;
    if (!G64NonStopHall())
        return 0;
    for (i = 0; i < G64_NONSTOP_PORTRAITS && i < max; i++, n++) {
        level[i] = -1;
        if ((platform = Portrait(i)) == NULL)
            continue;
        if (!G64NonStopExit(G64_NONSTOP_EXIT_FIRST + i, &level[i], &w))
            level[i] = -1;
        PlaqueMiddle(platform, pos[i]);
    }
    return n;
}

/* The display list's word that gives the address of the plaque's picture (the second word of the G_SETTIMG that a
   G_LOADBLOCK or G_LOADTILE follows), or NULL. The palette's G_SETTIMG is followed by a G_LOADTLUT. */
static u32 *PictureWord(Platform *platform) {
    u32 *dl = (u32 *)(u8 *)platform->actor.inst->obj->displayList, *image = NULL;
    s32 k;
    for (k = 0; dl != NULL && k < PORTRAIT_COMMANDS; k++) {
        u32 op = dl[2 * k] >> 24;
        if (op == CMD_ENDDL)
            break;
        if (op == CMD_SETTIMG)
            image = &dl[2 * k + 1];
        else if (op == CMD_LOADTLUT)
            image = NULL;
        else if ((op == CMD_LOADBLOCK || op == CMD_LOADTILE) && image != NULL)
            return image;
    }
    return NULL;
}

s32 G64NonStopPortraitShow(s32 i, u32 image) {
    Platform *platform;
    u32 *word;
    if (!G64NonStopHall() || i < 0 || i >= G64_NONSTOP_PORTRAITS || (platform = Portrait(i)) == NULL ||
        (word = PictureWord(platform)) == NULL)
        return 0;
    *word = image;
    return 1;
}

s32 G64Plaque(s32 tag, s32 doneTag, f32 pos[3], u32 *image) {
    Platform *platform = ShownPlaque(tag, doneTag);
    u32 *word;
    if (platform == NULL || (word = PictureWord(platform)) == NULL)
        return 0;
    PlaqueMiddle(platform, pos);
    *image = *word;
    return 1;
}

s32 G64NonStopPortraitSeen(const f32 pos[3], f32 *depth) {
    f32 x, y;
    return door_screen(pos, &x, &y, depth);
}

s32 G64LevelPoints(f32 (*pos)[3], s32 max) {
    Platform *platform;
    s32 n = 0;
    if (max <= 0)
        return 0;
    pos[n][0] = hand.pos.x;
    pos[n][1] = hand.pos.y;
    pos[n][2] = hand.pos.z;
    n++;
    for (platform = platformList.head.next; platform != &platformList.head && platform != NULL && n < max;
         platform = platform->next) {
        if (platform->restartGate == NULL && platform->exitType == 0)
            continue;
        /* A platform far below the level (a door moved away, a hidden exit) isn't part of the way. */
        if (platform->actor.pos.y < -2000.0f)
            continue;
        pos[n][0] = platform->actor.pos.x;
        pos[n][1] = platform->actor.pos.y;
        pos[n][2] = platform->actor.pos.z;
        n++;
    }
    return n;
}

void G64NonStopView(const char *const *names) {
    static const char *const medalName[4] = {"", "GOLD", "SILVER", "BRONZE"};
    static const u8 medalColor[4][3] = {{0, 0, 0}, {255, 208, 40}, {200, 212, 230}, {214, 128, 64}};
    s32 player[16], count[16], medal[16], n = G64NonStopMedals(player, count, medal), t = G64NonStopCeremonyTime();
    s32 i, top, alpha;
    char text[16];
    if (n == 0 || t < 0)
        return;
    if (n > 5)
        n = 5;
    /* In 6 frames, and out in the last 6. */
    alpha = t < 6 ? 42 * (t + 1) : G64_NONSTOP_CEREMONY_FRAMES - t <= 6 ? 42 * (G64_NONSTOP_CEREMONY_FRAMES - t) : 252;
    top = 110 - (34 + 18 * n) / 2;
    tipOverlay2.x = 160.0f;
    tipOverlay2.y = 110.0f;
    tipOverlay2.scaleX = 200 * 32;
    tipOverlay2.scaleY = (34 + 18 * n) * 32;
    tipOverlay2.alpha = (u8)(alpha * 200 / 252);
    tipOverlay2.r = 255;
    tipOverlay2.g = 200;
    tipOverlay2.b = 255;
    AddOverlay(&tipOverlay2);
    SetFont(0);
    NEW_TEXT(160, (s16)(top + 16), 255, 255, 255, (u8)alpha, 0.7f, 0.7f, 1, (char *)"MEDALS", 1);
    SetFont(1);
    for (i = 0; i < n; i++) {
        s32 y = top + 38 + 18 * i, k = medal[i];
        const u8 *c = medalColor[k];
        /* The bronze comes first, then the silver, then the gold. */
        if (t < MEDAL_STEP * (3 - k))
            continue;
        NEW_TEXT(88, (s16)y, c[0], c[1], c[2], (u8)alpha, 0.8f, 0.8f, 1, (char *)medalName[k], 1);
        NEW_TEXT(174, (s16)y, 255, 255, 255, (u8)alpha, 0.7f, 0.7f, 1,
                 font_text(text, 13, names != NULL ? names[player[i]] : "", 1), 1);
        sprintf(text, "%d", (int)count[i]);
        NEW_TEXT(248, (s16)y, c[0], c[1], c[2], (u8)alpha, 0.8f, 0.8f, 1, text, 1);
    }
    SetFont(0);
}

void G64NonStopCounts(void) {
    static const s32 counts[2] = {GARIB_STATS, LIVES_STATS};
    s32 i;
    for (i = 0; i < 2; i++) {
        Text *text = stats[counts[i]].text, *first = textList.head.next;
        if (mode == G64_NONSTOP_OFF || text == NULL || text->next == NULL || text == first)
            continue;
        text->prev->next = text->next;
        text->next->prev = text->prev;
        text->prev = &textList.head;
        text->next = first;
        first->prev = text;
        textList.head.next = text;
    }
}

u32 G64NonStopHash(void) {
    u32 h = 2166136261u, bits;
    s32 j;
    if (mode == G64_NONSTOP_OFF)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(mode);
    MIX(startClock);
    MIX(arrival);
    MIX(part);
    MIX(releaseAt);
    MIX(releaseFirst);
    MIX(releaseLast);
    memcpy(&bits, &releaseX, 4);
    MIX(bits);
    memcpy(&bits, &releaseY, 4);
    MIX(bits);
    memcpy(&bits, &releaseZ, 4);
    MIX(bits);
    MIX(stopAt);
    MIX(releasePlayer);
    MIX(finishedHere);
    MIX(finishPlayer);
    MIX(finishReport);
    MIX(soloStop);
    MIX(homeSet);
    for (j = 0; j < G64_MAX_PLAYERS; j++) {
        MIX(nearAt[j]);
        MIX(leaveAt[j]);
    }
    for (j = 0; j < 8; j++) {
        memcpy(&bits, &homeX[j], 4);
        MIX(bits);
        memcpy(&bits, &homeZ[j], 4);
        MIX(bits);
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
