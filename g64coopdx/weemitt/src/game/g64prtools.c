/* g64coopdx: practice's tools that change the game (g64practice.h; docs/console-faithful.md, milestone 12): moon
   jump, noclip, the camera's speed, chaos inputs, set action and pokes. They are ports of the practice ROM's
   noclip.c, camspeed.c, chaos.c, setaction.c and corrupt.c.

   A session event sets each tool (src/client/cheats.h, G64_CHEAT_PRACTICE and G64_CHEAT_POKE). The controls come
   only from the player's confirmed input, through G64PracticeGameInput. Every variable here is part of the game's
   state: the engine's savestates hold the game's statics, and G64PracticeToolsHash puts them in the hash that
   machines compare. With every tool off, nothing here changes the game, and the hash's part is 0. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "ball.h"
#include "hand.h"
#include "camera.h"
#include "controller.h"
#include "game.h"
#include "jalloc.h"
#include "libc.h"
#include "save.h"
#include "g64practice.h"
#include "g64forge.h"

extern s16 currentSaveSlot;

extern u8 gamePaused;
extern f32 levelHandScale;
extern u32 rseed;
extern u8 port_ram[];
s32 GameBeingPlayed(void);
s32 G64FramesRun(void);

/* The N64's buttons, as the game's controller has them. */
#define PAD_A 0x8000
#define PAD_B 0x4000
#define PAD_Z 0x2000
#define PAD_START 0x1000
#define PAD_UP 0x0800
#define PAD_DOWN 0x0400
#define PAD_LEFT 0x0200
#define PAD_RIGHT 0x0100
#define PAD_L 0x0020
#define PAD_R 0x0010
#define PAD_C_ALL 0x000F

/* ---- The tools' state */

static s32 moonOn;
static s32 noclipSpeed; /* 0 off, 1 to 6: 2 to 64 units a frame */
static s32 cameraSpeed; /* 0 normal, 1 fast, 2 faster */
static s32 chaosLevel;  /* 0 off, 1 rare, 2 sometimes, 3 often */

/* This frame's input of the player in the globals, as G64PracticeGameInput saw it. */
static u16 inHeld, inPrev;
static s8 inX, inY;
static s32 moonHeld;

/* ---- Moon jump and noclip (the practice ROM's noclip.c) */

/* Actor.flags: 0x01 the actor falls under gravity, 0x10 it collides with the landscape. */
#define FLAG_GRAVITY 0x01
#define FLAG_LANDSCAPE 0x10
#define FLAGS_OFF (FLAG_GRAVITY | FLAG_LANDSCAPE)
/* The moon jump's rise in units a frame. UpdateActor limits the glove's vertical speed to 15. */
#define MOON_SPEED 8.0f
#define STICK_FULL 60
#define STICK_DEAD 8
#define STICK_MAX 80.0f
/* The glove stays inside the range where the game's own maths stay safe. */
#define LIMIT 20000.0f
#define FAST 4.0f
/* The buttons that the game does not see in noclip: every one but Start and the C buttons. */
#define NOCLIP_HIDDEN (PAD_A | PAD_B | PAD_Z | PAD_L | PAD_R | PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)

static s32 flying;     /* noclip has taken the flags away */
static s32 flyLevel;   /* the level in which it did */
static s32 savedFlags; /* the bits of FLAGS_OFF that the glove had */

static s32 playing(void) {
    return gameInfo.mode == 4 && GameBeingPlayed() && !gamePaused && hand.obj != NULL && hand.state != NULL;
}

static f32 axis(s32 stick) {
    f32 v;
    if (stick > -STICK_DEAD && stick < STICK_DEAD) {
        return 0.0f;
    }
    v = stick / STICK_MAX;
    return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}

static f32 limit(f32 v) {
    return v > LIMIT ? LIMIT : v < -LIMIT ? -LIMIT : v;
}

/* Moves the glove one step. The velocity is zero when UpdateActor adds it to the position: the game's own movement
   adds nothing. The faces that the glove touched are forgotten: with no landscape collision the game does not
   refresh them, and its friction step reads them. */
static void fly(void) {
    f32 speed, s, c, forward, right, up = 0.0f;
    s32 i;
    if (!flying) {
        flying = 1;
        flyLevel = gameInfo.level;
        savedFlags = 0;
    }
    savedFlags |= hand.flags & FLAGS_OFF;
    hand.flags &= ~FLAGS_OFF;
    for (i = 0; i < 4; i++) {
        hand.obj->planes[i] = NULL;
    }
    hand.vel.x = hand.vel.y = hand.vel.z = 0.0f;
    speed = (f32)(2 << (noclipSpeed - 1));
    s = __sinf(camera.rot.y);
    c = __cosf(camera.rot.y);
    forward = axis(inY);
    right = axis(inX);
    if (inHeld & PAD_R) {
        speed *= FAST;
    }
    if (inHeld & PAD_UP) {
        up += 1.0f;
    }
    if (inHeld & PAD_DOWN) {
        up -= 1.0f;
    }
    /* Forward is (sin, cos) of the camera's angle and right is (-cos, sin): the game's ProcessInput. */
    hand.pos.x = limit(hand.pos.x + speed * (s * forward - c * right));
    hand.pos.y = limit(hand.pos.y + speed * up);
    hand.pos.z = limit(hand.pos.z + speed * (c * forward + s * right));
}

static void noclip_frame(void) {
    if (flying && flyLevel != gameInfo.level) {
        /* The saved bits belong to the glove of the old level. */
        flying = 0;
    }
    if (noclipSpeed) {
        if (playing()) {
            fly();
        }
    } else if (flying) {
        /* Off: the glove has its flags again and falls from where it is. */
        if (gameInfo.mode == 4) {
            hand.flags |= savedFlags;
        }
        flying = 0;
    }
    if (moonOn && !noclipSpeed && moonHeld && playing()) {
        hand.vel.y = MOON_SPEED;
    }
}

/* ---- The camera's speed (the practice ROM's camspeed.c) */

#define FOLLOW_MAX 20.0f /* followSpeed's top */
#define BODY_PULL 10.0f  /* the most that MoveCam adds to the camera's speed toward the target in a frame */
#define BODY_SPEED 20.0f /* the camera's top speed (phys->maxSpeed is twice the pull) */

static s32 cameraTouched;  /* 1 while this changed the camera's top speed */
static f32 cameraMaxSpeed; /* the top speed as the game had it */

void G64PracticeCamera(void) {
    ActorPhysics *phys = camera.phys;
    f32 g, dx, dz, len, want, pull, extra, speed;
    if (cameraSpeed == 0) {
        if (cameraTouched && phys != NULL) {
            phys->maxSpeed = cameraMaxSpeed;
        }
        cameraTouched = 0;
        return;
    }
    if (cameraInfo.mode != 1 || cameraInfo.overrideTimer != 0 || cameraInfo.destActive != 0 || phys == NULL) {
        return;
    }
    g = (f32)(cameraSpeed + 1);
    /* The point that the camera looks at. The game sets followSpeed to 0 and followTimer to 1 each time the glove takes
       the ball, and the point then follows the ball at 0 to 2 units a frame. The setting keeps followSpeed at its
       top, and raises the top. */
    cameraInfo.followTimer = 0;
    cameraInfo.followSpeed = FOLLOW_MAX * g;
    if (!cameraTouched) {
        cameraTouched = 1;
        cameraMaxSpeed = phys->maxSpeed;
    }
    /* The body: MoveCam added pull = min(excess / 2, 10) toward the point, where excess is the distance beyond the
       wanted one. Add what g times that allows, and let the next UpdateActor keep the larger speed. */
    phys->maxSpeed = 2.0f * BODY_PULL * g;
    dx = camera.pos.x - cameraInfo.actor.pos.x;
    dz = camera.pos.z - cameraInfo.actor.pos.z;
    len = sqrtf(dx * dx + dz * dz);
    want = cameraInfo.distance + levelHandScale * 10.0f / 0.05f;
    if (len <= want || len < 1.0f) {
        return;
    }
    pull = (len - want) / 2.0f;
    extra = (pull * g < BODY_PULL * g ? pull * g : BODY_PULL * g) - (pull < BODY_PULL ? pull : BODY_PULL);
    camera.vel.x -= extra * dx / len;
    camera.vel.z -= extra * dz / len;
    speed = sqrtf(camera.vel.x * camera.vel.x + camera.vel.z * camera.vel.z);
    if (speed > BODY_SPEED * g) {
        camera.vel.x *= BODY_SPEED * g / speed;
        camera.vel.z *= BODY_SPEED * g / speed;
    }
}

/* ---- Chaos inputs (the practice ROM's chaos.c) */

/* Changes in 1000 frames for rare, sometimes and often. */
static const u16 chaosRates[4] = {0, 5, 17, 50};
/* The buttons that a press can be added for: not Start (it pauses) and not the D-pad (it steers). */
static const u16 chaosAddable[9] = {PAD_A, PAD_B, PAD_Z, PAD_L, PAD_R, 0x0008, 0x0004, 0x0002, 0x0001};
#define SIDE 6.0f
#define UP 3.0f
#define NUDGE_SPEED 2.5f
#define SPEED_LIMIT 60.0f

static u32 chaosRng;
static u16 chaosAdd;   /* a press to add on the next frame */
static s32 chaosDrop;  /* 1: the next fresh press is taken away */
static u32 chaosCount; /* changes made */

/* xorshift32. */
static u32 chaos_next(void) {
    u32 x = chaosRng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return chaosRng = x;
}

/* A number from -1 to 1. */
static f32 spread(void) {
    return (s32)(chaos_next() % 2001) / 1000.0f - 1.0f;
}

static f32 limit_speed(f32 v) {
    return v > SPEED_LIMIT ? SPEED_LIMIT : v < -SPEED_LIMIT ? -SPEED_LIMIT : v;
}

static s32 chaos_active(void) {
    return chaosLevel && !noclipSpeed && playing();
}

static void nudge(void) {
    if (chaos_next() & 1) {
        /* Only up and sideways: a nudge down could push the glove into the floor. */
        hand.pos.x = limit(hand.pos.x + SIDE * spread());
        hand.pos.y = limit(hand.pos.y + UP * (spread() + 1.0f) / 2.0f);
        hand.pos.z = limit(hand.pos.z + SIDE * spread());
        hand.prevPos = hand.pos;
    } else {
        hand.vel.x = limit_speed(hand.vel.x + NUDGE_SPEED * spread());
        hand.vel.y = limit_speed(hand.vel.y + NUDGE_SPEED * (spread() + 1.0f) / 2.0f);
        hand.vel.z = limit_speed(hand.vel.z + NUDGE_SPEED * spread());
    }
}

static void chaos_frame(void) {
    if (!chaos_active()) {
        chaosAdd = 0;
        chaosDrop = 0;
        return;
    }
    if (chaos_next() % 1000 >= chaosRates[chaosLevel & 3]) {
        return;
    }
    chaosCount++;
    switch (chaos_next() % 3) {
        case 0:
            chaosAdd = chaosAddable[chaos_next() % 9];
            break;
        case 1:
            chaosDrop = 1;
            break;
        default:
            nudge();
            break;
    }
}

static void chaos_input(u16 *buttons, u16 pressed) {
    if (!chaos_active()) {
        return;
    }
    if (chaosDrop) {
        /* The lowest button pressed in this frame, but not Start. */
        u16 fresh = pressed & ~PAD_START;
        if (fresh) {
            *buttons &= ~(u16)(fresh & -fresh);
            chaosDrop = 0;
        }
    }
    if (chaosAdd) {
        /* A button the player holds already would make no new press. */
        if (!(*buttons & chaosAdd)) {
            *buttons |= chaosAdd;
        }
        chaosAdd = 0;
    }
}

/* ---- Set action (the practice ROM's setaction.c) */

static const u8 actionModes[G64_PRACTICE_ACTION_COUNT] = {
    HAND_IDLE,     HAND_WALK,      HAND_JUMP,       HAND_JOINED,    HAND_THROW,      HAND_PREWHACK,  HAND_WHACK,
    HAND_SKIDDING, HAND_DUCK,      HAND_RELEASE,    HAND_GETUP,     HAND_THROWAIM,   HAND_THROW2CUP, HAND_FALLING,
    HAND_BOUNCE,   HAND_BOUNCE2CUP, HAND_AIRBOURNEWHACK, HAND_THROW2LAND, HAND_SLAM, HAND_SLAM2ST,   HAND_BALLWALK,
    HAND_CRAWL,    HAND_CARTWHEEL, HAND_CLIMBUP,    HAND_CLIMBDOWN, HAND_CLING,      HAND_CLINGUP,   HAND_DROPDOWN,
    HAND_HURT,     HAND_PUSH,      HAND_LOB,        HAND_CATCH,     HAND_ROTOR,      HAND_SNATCH,    HAND_SLIDING,
    HAND_FROG_IDLE, HAND_FROG_JUMP, HAND_FROG_WALK, HAND_SWISH,     HAND_LOCATE,     HAND_SPIN,
};

static s32 setCount; /* actions and ball states set */

/* The pointers that ApplyAction and the ball's functions follow. A level that is not running or a pause leaves some
   of them empty. */
static s32 set_ready(void) {
    return playing() && hand.phys != NULL && hand.anim != NULL && ball.obj != NULL && ball.phys != NULL &&
           ball.state != NULL;
}

static void set_action(s32 index) {
    /* ApplyAction does nothing while an action lock and a cameo hold the glove. */
    if (!set_ready() || index < 0 || index >= G64_PRACTICE_ACTION_COUNT ||
        (handControl.actionLock && gameInfo.cameoActive)) {
        return;
    }
    ApplyAction(actionModes[index]);
    setCount++;
}

static void set_ball(s32 state) {
    if (!set_ready()) {
        return;
    }
    switch (state) {
        case 0:
            BurstBall();
            break;
        case 1:
            ReleaseBall();
            break;
        default:
            DropBall(0);
            break;
    }
    setCount++;
}

/* ---- Pokes (the practice ROM's corrupt.c) */

typedef struct {
    u32 address; /* an offset in RDRAM */
    u32 value;
    u32 count;   /* writes made */
    u8 mode, size, bits, period;
} PracticePoke;

/* The modes, as src/client/cheats.h's G64_POKE_ numbers them. */
enum { POKE_CLEAR, POKE_WRITE, POKE_FREEZE, POKE_RANDOM, POKE_FLIP, POKE_FLIP_ONCE, POKE_CLEAR_ALL };

static const u8 pokePeriods[6] = {1, 2, 5, 10, 30, 60};
static PracticePoke pokes[G64_PRACTICE_POKES];
static u32 pokeRng = 0x2545F491u;
static u32 pokeFrames, pokeWrites, flips, lastFlip;
static s32 lastFlipBit;

static u32 poke_next(void) {
    u32 x = pokeRng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return pokeRng = x;
}

/* The memory of RDRAM offset a, as the game holds it: a value of 1, 2 or 4 bytes in the game's own byte order. */
static u32 ram_read(u32 a, s32 size) {
    u8 *p = port_ram + a;
    if (size == 4) {
        u32 v;
        memcpy(&v, p, 4);
        return v;
    }
    if (size == 2) {
        u16 v;
        memcpy(&v, p, 2);
        return v;
    }
    return *p;
}

static void ram_write(u32 a, u32 v, s32 size) {
    u8 *p = port_ram + a;
    if (size == 4) {
        memcpy(p, &v, 4);
    } else if (size == 2) {
        u16 h = (u16)v;
        memcpy(p, &h, 2);
    } else {
        *p = (u8)v;
    }
    pokeWrites++;
}

static u32 bits_mask(s32 bits) {
    return bits >= 32 ? 0xFFFFFFFFu : (1u << bits) - 1u;
}

static void poke_apply(PracticePoke *p) {
    u32 v = p->value;
    if (p->mode == POKE_RANDOM) {
        u32 mask = bits_mask(p->bits);
        v = (p->value & ~mask) | (poke_next() & mask);
    } else if (p->mode == POKE_FLIP) {
        v = ram_read(p->address, p->size) ^ (1u << (poke_next() % p->bits));
    }
    ram_write(p->address, v, p->size);
    p->count++;
}

static void pokes_frame(void) {
    s32 i, any = 0;
    for (i = 0; i < G64_PRACTICE_POKES; i++) {
        any |= pokes[i].mode != 0;
    }
    if (!any) {
        return;
    }
    pokeFrames++;
    for (i = 0; i < G64_PRACTICE_POKES; i++) {
        PracticePoke *p = &pokes[i];
        if (p->mode == 0) {
            continue;
        }
        if (p->mode != POKE_FREEZE && pokeFrames % pokePeriods[p->period % 6] != 0) {
            continue;
        }
        poke_apply(p);
    }
}

/* A flip's actor (G64_FLIP_GLOVE, BALL or ACTORS in cheats.h). The practice ROM's corrupt.c flips any byte of the
   actor but the 12 at 0x10 that its drawing follows. Here the flip keeps off every pointer of the actor: on the PC a
   pointer that points outside the game's memory stops the program, where the console's game would only go wrong.
   These are the actor's bytes that hold no pointer (Actor in actor.h). */
static const struct {
    u8 first, count;
} flipActorBytes[] = {{0x18, 4}, {0x20, 12}, {0x30, 0x98}};
#define FLIP_ACTOR_BYTES (4 + 12 + 0x98)
#define FLIP_MAX_ACTORS 400
static s32 flip_region(s32 region, u32 *address, u32 *length) {
    Actor *a = NULL;
    u32 base, pick;
    if (region == 1) {
        a = &hand;
    } else if (region == 2) {
        a = &ball;
    } else {
        s32 count = 0;
        Actor *it;
        for (it = actorList.head.next; it != NULL && it != &actorList.head && count < FLIP_MAX_ACTORS; it = it->next) {
            count++;
        }
        if (count == 0) {
            return 0;
        }
        pick = poke_next() % (u32)count;
        for (it = actorList.head.next; pick > 0 && it != NULL && it != &actorList.head; it = it->next) {
            pick--;
        }
        if (it == NULL || it == &actorList.head) {
            return 0;
        }
        a = it;
    }
    base = (u32)((u8 *)a - port_ram);
    pick = poke_next() % FLIP_ACTOR_BYTES;
    {
        u32 k;
        for (k = 0; k < sizeof(flipActorBytes) / sizeof(flipActorBytes[0]); k++) {
            if (pick < flipActorBytes[k].count) {
                pick += flipActorBytes[k].first;
                break;
            }
            pick -= flipActorBytes[k].count;
        }
    }
    *address = base + pick;
    *length = 1;
    return 1;
}

/* A poke's event: a and b as cheats.h's G64_CHEAT_POKE has them, already checked by the host and the parser. */
void G64PracticePoke(int a, int b, unsigned address, unsigned value) {
    s32 mode = (a >> 3) & 7, slot = a & 7, size = 1 << ((a >> 6) & 3);
    PracticePoke *p = &pokes[slot];
    switch (mode) {
        case POKE_CLEAR:
            memclear(p, sizeof(*p));
            break;
        case POKE_CLEAR_ALL:
            memclear(pokes, sizeof(pokes));
            break;
        case POKE_WRITE:
            ram_write(address, value, size);
            break;
        case POKE_FLIP_ONCE: {
            u32 at, length = value;
            s32 bit;
            if (b != 0 && !flip_region(b, &address, &length)) {
                break;
            }
            at = address + poke_next() % length;
            bit = (s32)(poke_next() % 8);
            port_ram[at] ^= (u8)(1u << bit);
            flips++;
            lastFlip = at;
            lastFlipBit = bit;
            pokeWrites++;
            break;
        }
        case POKE_FREEZE:
        case POKE_RANDOM:
        case POKE_FLIP:
            p->address = address;
            p->value = value;
            p->count = 0;
            p->mode = (u8)mode;
            p->size = (u8)size;
            p->bits = (u8)((b & 31) + 1);
            p->period = (u8)(b >> 5);
            /* A frozen value is written at once too. */
            if (mode == POKE_FREEZE) {
                poke_apply(p);
            }
            break;
        default:
            break;
    }
}

/* ---- The events and the frame */

/* Spawn actor: the Forge's add (g64forge.c) of one object, 70 units in front of the glove and 25 above it, as
   the practice ROM places it. The Forge's checks decide whether the level has the object and the heap has room. */
static u32 spawned;

static u16 spawn_what(s32 value) {
    if (value >= 0 && value < G64_SPAWN_PICKUP)
        return G64_FORGE_WHAT(G64_FORGE_GARIB, value);
    if (value >= G64_SPAWN_PICKUP && value < G64_SPAWN_ENEMY)
        return G64_FORGE_WHAT(G64_FORGE_PICKUP, value - G64_SPAWN_PICKUP);
    if (value >= G64_SPAWN_ENEMY && value < G64_SPAWN_KINDS)
        return G64_FORGE_WHAT(G64_FORGE_ENEMY, value - G64_SPAWN_ENEMY);
    return 0xFFFF;
}

static void spawn(s32 value) {
    u16 what = spawn_what(value);
    f32 yaw = hand.rot.y;
    if (what == 0xFFFF || !G64ForgeCanAdd(what))
        return;
    if (G64ForgePracticeAdd(what, hand.pos.x + 70.0f * __sinf(yaw), hand.pos.y + 25.0f,
                            hand.pos.z + 70.0f * __cosf(yaw)))
        spawned++;
}

void G64PracticeSpawnList(unsigned char fits[G64_SPAWN_KINDS], char names[G64_SPAWN_KINDS][20]) {
    static const char *const garibs[4] = {"Garib", "Bang", "Garib: extra life", "Mad garib"};
    static const char *const pickups[15] = {"Stun", "Death", "Frog", "Suction", "Hercules", "Speed up",
                                            "Rotor blades", "Bowling ball", "Power ball", "Ball bearing",
                                            "Beach ball", "Snowball", "Crystal ball", "Boomerang ball",
                                            "Vanish ball"};
    G64ForgeChoice c[64];
    s32 i, k, n;
    memclear(fits, G64_SPAWN_KINDS);
    memclear(names, G64_SPAWN_KINDS * 20);
    for (i = 0; i < G64_SPAWN_ENEMY; i++) {
        const char *s = i < G64_SPAWN_PICKUP ? garibs[i] : pickups[i - G64_SPAWN_PICKUP];
        for (k = 0; k < 19 && s[k]; k++)
            names[i][k] = s[k];
        fits[i] = (u8)G64ForgeCanAdd(spawn_what(i));
    }
    n = G64ForgePalette(G64_FORGE_ENEMY, c, 64);
    for (i = 0; i < n; i++) {
        s32 type = c[i].what & 0xFFF;
        if (type >= G64_SPAWN_KINDS - G64_SPAWN_ENEMY)
            continue;
        for (k = 0; k < 19 && c[i].name[k]; k++)
            names[G64_SPAWN_ENEMY + type][k] = c[i].name[k];
        fits[G64_SPAWN_ENEMY + type] = c[i].fits;
    }
}

/* Moon jump or noclip on: the trainers that read the glove's moves stay quiet. */
int G64PracticeToolsBusy(void) { return moonOn || noclipSpeed; }
int G64PracticeNoclipOn(void) { return noclipSpeed != 0; }

void G64PracticeTool(int what, int value) {
    switch (what) {
        case G64_TOOL_MOON:
            moonOn = value != 0;
            break;
        case G64_TOOL_NOCLIP:
            noclipSpeed = value >= 0 && value <= 6 ? value : 0;
            break;
        case G64_TOOL_CAMERA:
            cameraSpeed = value >= 0 && value <= 2 ? value : 0;
            break;
        case G64_TOOL_CHAOS:
            chaosLevel = value >= 0 && value <= 3 ? value : 0;
            /* The seed comes from the game's own state at the event's frame: the same on every machine. */
            chaosRng = (rseed * 0x9E3779B1u) ^ (u32)G64FramesRun() ^ 0x6D2B79F5u;
            if (chaosRng == 0) {
                chaosRng = 1;
            }
            chaosAdd = 0;
            chaosDrop = 0;
            break;
        case G64_TOOL_ACTION:
            set_action(value);
            break;
        case G64_TOOL_BALL_STATE:
            set_ball(value);
            break;
        case G64_TOOL_SPAWN:
            spawn(value);
            break;
        case G64_TOOL_TRAINERS:
            G64PracticeSetTrainers(value);
            break;
        case G64_TOOL_DIFFICULTY:
            /* The file in play's difficulty, as the title's choice gives it. The save on the machine is not
               written. */
            if (value >= DIFFICULTY_EASY && value <= DIFFICULTY_HARD) {
                saveSlot[currentSaveSlot].difficultyLevel = value;
            }
            break;
        default:
            break;
    }
}

void G64PracticeGameInput(u16 *buttons, s8 *stickX, s8 *stickY) {
    u16 b = *buttons, pressed;
    s32 port2 = (b & G64_PRACTICE_PAD2_L) != 0;
    /* The client's mark for controller 2's L: never a button of the game's. */
    b &= ~(u16)G64_PRACTICE_PAD2_L;
    pressed = b & ~inPrev;
    inPrev = b;
    inHeld = b;
    inX = *stickX;
    inY = *stickY;
    moonHeld = 0;
    if (moonOn) {
        s32 port1 = (b & PAD_L) && *stickY >= STICK_FULL;
        moonHeld = port1 || port2;
        /* Stick up with L is the moon jump's: the game doesn't get that L. */
        if (port1) {
            b &= ~(u16)PAD_L;
        }
    }
    if (noclipSpeed && playing()) {
        b &= ~(u16)NOCLIP_HIDDEN;
        *stickX = 0;
        *stickY = 0;
    }
    chaos_input(&b, pressed);
    *buttons = b;
}

void G64PracticeToolsFrame(void) {
    noclip_frame();
    chaos_frame();
    pokes_frame();
}

void G64PracticeTools(G64ToolsView *out) {
    s32 i;
    memclear(out, sizeof(*out));
    out->moon = moonOn;
    out->noclip = noclipSpeed;
    out->camera = cameraSpeed;
    out->chaos = chaosLevel;
    out->difficulty = saveSlot[currentSaveSlot].difficultyLevel;
    out->trainers = G64PracticeTrainerBits();
    out->spawned = spawned;
    out->chaosCount = chaosCount;
    out->setCount = setCount;
    out->pokeWrites = pokeWrites;
    out->flips = flips;
    out->lastFlip = lastFlip;
    out->lastFlipBit = lastFlipBit;
    for (i = 0; i < G64_PRACTICE_POKES; i++) {
        out->poke[i].address = pokes[i].address;
        out->poke[i].value = pokes[i].value;
        out->poke[i].count = pokes[i].count;
        out->poke[i].mode = pokes[i].mode;
        out->poke[i].size = pokes[i].size;
        out->poke[i].bits = pokes[i].bits;
        out->poke[i].period = pokes[i].period;
        out->pokesRunning += pokes[i].mode != 0;
    }
}

static u32 mix(u32 h, u32 v) {
    h ^= v + 0x9E3779B9u + (h << 6) + (h >> 2);
    return h;
}

u32 G64PracticeToolsHash(void) {
    u32 h = 0, f;
    s32 i;
    if (moonOn | noclipSpeed | cameraSpeed | chaosLevel | flying | cameraTouched) {
        h = mix(h, (u32)moonOn | (u32)noclipSpeed << 1 | (u32)cameraSpeed << 4 | (u32)chaosLevel << 6 |
                       (u32)flying << 8 | (u32)cameraTouched << 9);
        h = mix(h, chaosRng);
        h = mix(h, (u32)chaosAdd | (u32)chaosDrop << 16);
        h = mix(h, (u32)savedFlags);
        memcpy(&f, &cameraMaxSpeed, 4);
        h = mix(h, f);
    }
    for (i = 0; i < G64_PRACTICE_POKES; i++) {
        if (pokes[i].mode != 0) {
            h = mix(h, pokes[i].address);
            h = mix(h, pokes[i].value);
            h = mix(h, (u32)pokes[i].mode | (u32)pokes[i].size << 8 | (u32)pokes[i].bits << 16 |
                           (u32)pokes[i].period << 24);
        }
    }
    if (pokeWrites | flips) {
        h = mix(h, pokeRng);
        h = mix(h, pokeFrames);
    }
    return h;
}

PORT_C_END
