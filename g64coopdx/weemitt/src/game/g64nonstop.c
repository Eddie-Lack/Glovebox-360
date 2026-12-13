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

/* The mode, set by the client. */
static s32 mode;
/* The session's frame at the level's start. */
static u32 startClock;
/* The start record's world. */
static s32 arrival;
/* The part whose song plays: 1 to 6 for a world, 7 for the cave. */
static s32 part;
/* The release: the frame of the level it started at (-1 for none), its first and last crystal, and where it began. */
static s32 releaseAt = -1, releaseFirst, releaseLast;
static f32 releaseX, releaseY, releaseZ;
/* Each pedestal's place, taken when the release starts: its flight moves it. */
static f32 homeX[8], homeZ[8];
/* The level's frame at which the last crystal started, or -1. */
static s32 stopAt = -1;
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

s32 G64NonStopHall(void) {
    return mode != G64_NONSTOP_OFF && gameInfo.level == HALL;
}

void G64NonStopArrive(s32 world) {
    if (mode == G64_NONSTOP_OFF)
        return;
    arrival = world;
    part = 0;
    releaseAt = -1;
    stopAt = -1;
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

void G64NonStopLevelLoaded(void) {
    if (!G64NonStopHall())
        return;
    /* The first crystal is due from the start: the game gives it in the intro, before the cave. */
    if (saveSlot[currentSaveSlot].hubTarget == 0)
        saveSlot[currentSaveSlot].hubTarget = 1;
    OpenDoors();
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

/* Each part's song, by where the first present player's glove is. A part takes over only 100 units inside it. */
static void Songs(void) {
    f32 x, y, z, d;
    s32 k;
    if (!FirstGlove(&x, &y, &z))
        return;
    k = (s32)((-x + 700.0f) / 1400.0f);
    k = WORLDS + 1 - (k < 0 ? 0 : k > WORLDS ? WORLDS : k);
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

/* The crystals the players hold fly from the glove to their pedestals, a new one every STAGGER frames. */
static void Fountain(void) {
    Platform *fountain = TagToFirstPlatform(10), *platform;
    s32 now = G64FramesRun(), j, t, p;
    f32 x, y, z, dx, dz, k;
    Vec3 from;
    if (fountain == NULL)
        return;
    if (releaseAt < 0) {
        if (saveSlot[currentSaveSlot].hubLevel >= saveSlot[currentSaveSlot].hubTarget)
            return;
        for (p = 0; p < G64_MAX_PLAYERS; p++) {
            if (!G64PlayerPosition(p, &x, &y, &z))
                continue;
            dx = x - fountain->actor.pos.x;
            dz = z - fountain->actor.pos.z;
            if (dx * dx + dz * dz < FOUNTAIN_NEAR * FOUNTAIN_NEAR)
                break;
        }
        if (p == G64_MAX_PLAYERS)
            return;
        releaseAt = now;
        releaseFirst = saveSlot[currentSaveSlot].hubLevel + 1;
        releaseLast = MIN(saveSlot[currentSaveSlot].hubTarget, 7);
        releaseX = x;
        releaseY = y + 20.0f;
        releaseZ = z;
        for (j = releaseFirst; j <= releaseLast; j++)
            if ((platform = TagToFirstPlatform(j)) != NULL) {
                homeX[j] = platform->actor.pos.x;
                homeZ[j] = platform->actor.pos.z;
            }
    }
    for (j = releaseFirst; j <= releaseLast; j++) {
        t = now - releaseAt - STAGGER * (j - releaseFirst);
        if (t < 0 || t > FLIGHT || (platform = TagToFirstPlatform(j)) == NULL)
            continue;
        if (t == 0 && j == 7) {
            /* The last crystal: the timer stops, and the players are held. */
            stopAt = now;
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
        if (saveSlot[currentSaveSlot].hubLevel < saveSlot[currentSaveSlot].hubTarget)
            saveSlot[currentSaveSlot].hubLevel++;
        numBalls++;
        InitPlanes(platform->actor.inst->obj->mesh, &platform->actor.pos, platform->actor.faces,
                   &platform->actor.scale, &platform->actor.rotQuat, 1);
        PlaySample(97, &platform->actor.pos, 100, 128);
        Zap(&fountain->actor.pos, &platform->actor.pos);
    }
    if (now - releaseAt >= STAGGER * (releaseLast - releaseFirst) + FLIGHT)
        releaseAt = -1;
}

void G64NonStopTick(void) {
    if (!G64NonStopHall() || !deltaTick)
        return;
    Songs();
    Fountain();
    if (G64NonStopHold())
        DisableControl(2);
}

s32 G64NonStopHold(void) {
    return G64NonStopHall() && stopAt >= 0;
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
