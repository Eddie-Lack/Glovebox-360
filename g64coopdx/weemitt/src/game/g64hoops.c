/* g64coopdx: the basketball mode (g64hoops.h). Two teams, RED and BLUE, play three against three on the canvas (level
   38 without its boss). Players and bots fill the teams. The players' own balls are parked out of the game; one match
   ball is the module's own. A side camera shows the court to everyone.

   The match runs once a frame before the game's frame, from the online game's input (G64HoopsInput, called by
   src/rollback/engine_game.c). It reads each player's controller, moves the bots and the ball, and gives the game
   only the stick and A of each player. The physics and the geometry are pure functions (g64hoopsphys.h).

   Everything here is game state, the same on every machine. The state is one block of 4-byte numbers (no padding)
   among the game's variables, in a savestate; G64HoopsHash hashes it word by word. The court's vertices, the bots'
   actors and the match ball's actor are on the game's heap. A draw only reads. */
PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "game.h"
#include "jalloc.h"
#include "hand.h"
#include "ball.h"
#include "maths.h"
#include "display.h"
#include "actor.h"
#include "camera.h"
#include "enums.h"
#include "g64players.h"
#include "g64hoops.h"
#include "g64hoopsphys.h"
#include "g64arena.h"
#include "g64hoopshud.h"

extern s32 frameCount;
extern u8 gamePaused;
extern Actor camera;
extern s16 farPlaneDist;
extern s16 fieldOfView;
extern s16 fieldOfViewAim;
extern s32 MAX_SFX_DIST;
void AddActor(Actor *actor);
void SubActor(Actor *actor);
Actor *G64PlayerGlove(s32 who);
u32 G64SessionSeed(void);
void CalcCameraRot(void);
f32 port_sinf(f32 x);
f32 port_cosf(f32 x);

/* Entities: players 0 to 15 by number, then bots: team t's bot k is BOT0 + t * BOTS_TEAM + k. */
#define HUMANS 16
#define BOTS_TEAM 4
#define BOT0 HUMANS
#define ENTS (HUMANS + 2 * BOTS_TEAM)
#define NOBODY (-1)

#define B_A 0x8000
#define B_B 0x4000
#define B_Z 0x2000
#define B_UP 0x0800
#define B_DOWN 0x0400
#define B_LEFT 0x0200
#define B_RIGHT 0x0100
#define B_L 0x0020
#define B_R 0x0010

/* A glove's middle is FOOT above its feet (hand.c). Its top is TOP above them. The ball is held HOLD_Y above the
   feet, over the glove. */
#define FOOT 13.0f
#define TOP 26.0f
#define HOLD_Y 37.0f
#define GLOVE_SCALE 0.058f
#define VIEW_SIZE 1.16f /* gloves are drawn this much larger than the game's: GLOVE_SCALE over the game's 0.05 */

/* Rules and reaches (section 5 to 10 of the design). */
#define SHOT_CLOCK 320
#define DEAD_TIME 30
#define TIPOFF_TIME 30
#define GAMEOVER_TIME 200
#define FIRST_TIP_WAIT 45 /* the level's first tip-off waits this much longer: the level's entry */
#define CHEER_EVERY 20    /* the winners jump this often after a game */
#define OVERTIME 600
#define CATCH_R 20.0f
#define CATCH_DY 26.0f
#define STEAL_PASS_R 13.0f
#define STEAL_PASS_DY 22.0f
#define MAGNET_PASS_R 30.0f
#define PICKUP_R 16.0f
#define PICKUP_UP 34.0f
#define MAGNET_PICKUP_R 40.0f
#define STEAL_R 20.0f
#define PLAYER_STEAL_R 26.0f
#define PLAYER_STEAL 0.45f
#define SHOVE_R 26.0f
#define BLOCK_R 15.0f
#define BLOCK_FRAMES 8
#define BLOCK_UP 40.0f /* how high over its feet a glove reaches to block */
#define DUNK_R 64.0f
#define FIRE_DUNK_R 90.0f
#define STALL 120
#define TURBO_MAX 100.0f
#define TURBO_AGAIN 25.0f
#define TURBO_FILL 1.0f
#define IDLE_AWAY 40 /* a player without input this long is away: no inbound and no pass goes to them */
#define FUMBLE_BAN 12
#define STEAL_AFTER 15 /* no steal by a bot in a holder's first frames */
#define PLAYER_STEAL_AFTER 8
#define HOLD_SPEED 0.88f  /* the holder's speed */
#define HOLD_TURBO 1.2f   /* turbo with the ball; without it, 1.35 */
#define WING_R 165.0f     /* a bot waits on the wing this far from the rim */
#define PULL_UP_OPEN 35.0f
#define PULL_UP 0.35f
#define THREE_FAR 215.0f /* a bot shoots a three from no farther */
#define DUNK_HANG 8
#define GEM_VIEW 140 /* a new power-up appears this near the camera, in x */
#define GEM_WAIT 60 /* bots go for a power-up after it has been out this long */
#define GEM_NEAR 100.0f
#define POWER_TIME 200
#define FREEZE_TIME 100
#define FIRE_TIME 300
#define GEM_LIFE 240
#define GEM_TAKE 16.0f
#define GEMS 2

enum { BS_HELD, BS_FLIGHT, BS_LOOSE, BS_DEAD };
enum { FLY_SHOT, FLY_PASS };

static const u32 teamColor[2] = {0xE03838, 0x3870F0};
static const u32 powerColor[6] = {0, 0xFF5010, 0xFFE020, 0x40E040, 0xB040FF, 0x40E0FF};

/* One entity: a player's glove or a bot. Every field is 4 bytes. Places are the feet: y 0 stands on the floor. */
typedef struct {
    s32 kind; /* 0 none, 1 a player, 2 a bot */
    s32 team;
    s32 inAir;
    s32 meterOn, meter, flash;
    s32 dunk;      /* frames into a dunk, 0 for none */
    s32 shove;     /* frames left of a push it takes */
    s32 power, powerTime, fireTime, streak;
    s32 stealCd, shoveCd, passCd, blockReact, cutTime, closeFrames, holdFrames;
    s32 called;    /* a player's call for a pass: frames left */
    s32 forceA;    /* a player: frames the game gets A from the mode */
    s32 jumpShot;  /* a bot: it jumps to shoot */
    s32 man;       /* the opponent it guards */
    s32 turboOn;
    s32 turboOut;  /* turbo ran out while held: it starts again at TURBO_AGAIN */
    s32 idle;      /* a player: frames without a button or the stick */
    s32 hang;      /* frames left on the rim in a dunk */
    s32 flashGood; /* the release's flash: 1 perfect, 0 not */
    f32 x, y, z, vx, vy, vz;
    f32 fx, fz;    /* the direction it faces, in x and z */
    f32 gx, gz;    /* a bot's goal */
    f32 shoveX, shoveZ;
    f32 turbo;
    f32 lastX, lastZ, lastY; /* a player's glove before the game's last frame */
    f32 hangY;               /* the feet's height on the rim in a dunk */
    s32 quiet;  /* a player: frames without A, B, Z, R or L */
    s32 dunkOk; /* a bot: it dunks in this possession (rolled at the catch) */
    s32 pullUp; /* a bot: it shoots a three from where it caught the ball (rolled at the catch) */
    f32 jumpOpen; /* a bot: the nearest opponent's distance when its jump shot started */
} Ent;

typedef struct {
    s32 used;   /* a script turned the mode on once */
    s32 on;
    s32 wantSize, wantMinutes, wantDiff, wantPower;
    s32 size, minutes, diff, power;
    s32 started; /* the match started in this level */
    s32 phase, overtime, phaseTimer;
    s32 clock, shotClock, possTeam;
    s32 score[2];
    s32 frame;
    G64HPRng rng;
    s32 roster; /* counts the roster's changes */
    s32 orphanTeam; /* a player who held the ball left: the team, or -1 */
    f32 orphanX, orphanZ;
    s32 leftTeam[2];
    f32 leftX[2], leftZ[2];
    /* The ball. */
    s32 state, holder, lastTouch, fly, shooter, shotTeam, points, live, flight, passTo, deadTime, loose, inbound;
    s32 dunker, heldTeam;
    G64HPBall ball;
    f32 passX, passZ;
    f32 camX;
    s32 freeze[2];
    s32 gemKind[GEMS], gemLife[GEMS];
    f32 gemX[GEMS], gemZ[GEMS];
    s32 gemTimer;
    s32 evKind, evPlayer, evTeam, evValue, evFrame;
    s32 counts[12];
    s32 banEnt, banTime; /* an entity that may not take the loose ball, for frames: a fumble's holder */
    s32 fumbleFrom;      /* the holder of a fumbled ball until someone takes it, or -1 */
    u32 blockTried;      /* the entities that tried to block this shot */
    s32 viewSaved, savedFar, savedFov, savedFovAim, savedSfx; /* the view's values before the mode raised them */
    s32 winner; /* the last game's winner */
    u32 prevButtons[HUMANS];
    u32 outButtons[HUMANS];
    s32 outX[HUMANS], outY[HUMANS];
    Ent ent[ENTS];
} HoopsState;

static HoopsState S;

/* On the heap: the court's vertices, the bots' actors and animations, and the match ball's actor. */
static PTR32(Vtx) courtVtx;
static s32 courtOpaque, courtQuads;
static PTR32(Actor) botActor[2 * BOTS_TEAM];
static PTR32(AnimState) botAnim[2 * BOTS_TEAM];
static PTR32(Actor) ballActor;

enum {
    COUNT_SHOTS, COUNT_PASSES, COUNT_MAKES, COUNT_STEALS, COUNT_BLOCKS, COUNT_CHANGES, COUNT_DUNKS, COUNT_POWERS,
    COUNT_PLAYER_SHOTS, COUNT_PLAYER_PASSES, COUNT_FUMBLES, COUNTS
};

static G64HPVec V(f32 x, f32 y, f32 z) {
    return g64hp_vec(x, y, z);
}

static G64HPVec ent_pos(const Ent *e) {
    return V(e->x, e->y, e->z);
}

static f32 sign(f32 v) {
    return v < 0.0f ? -1.0f : 1.0f;
}

/* ---- What a script sets and reads */

void G64SetHoops(s32 on, s32 teamSize, s32 minutes, s32 difficulty, s32 powerups) {
    if (!on) {
        S.on = 0;
        return;
    }
    if (teamSize < 1 || teamSize > 4 || minutes < 1 || minutes > 10 || difficulty < 1 || difficulty > 3)
        return;
    if (!S.used) {
        S.used = 1;
        S.size = teamSize;
        S.minutes = minutes;
        S.diff = difficulty;
        S.power = powerups != 0;
    }
    S.on = 1;
    S.wantSize = teamSize;
    S.wantMinutes = minutes;
    S.wantDiff = difficulty;
    S.wantPower = powerups != 0;
}

static s32 running(void) {
    return S.on && !gamePaused && gameInfo.level == SPACEBOSS1 && G64BossFree() && GameBeingPlayed();
}

static s32 away(s32 i) {
    return i >= 0 && i < HUMANS && S.ent[i].kind == 1 && S.ent[i].idle >= IDLE_AWAY;
}

s32 G64HoopsRunning(void) {
    return S.started && running();
}

/* The level's own landscape is not drawn while the match runs: the arena stands round the court (g64arena.c). The
   test reads only the match's state, which is the same on every machine. The landscape's collision stays. */
s32 G64HoopsHideActor(Actor *a) {
    return a->type == LANDSCAPE_ACTOR && G64HoopsRunning();
}

s32 G64HoopsScore(s32 team) {
    return team == 0 || team == 1 ? S.score[team] : 0;
}

s32 G64HoopsClock(void) {
    return S.clock;
}

s32 G64HoopsShotClock(void) {
    return S.shotClock;
}

s32 G64HoopsPhase(void) {
    if (!S.on || !S.started)
        return G64_HOOPS_OFF;
    if (S.phase == G64_HOOPS_PLAY && S.overtime)
        return 5;
    return S.phase;
}

s32 G64HoopsTeam(s32 player) {
    if (player < 0 || player >= HUMANS || !S.started || S.ent[player].kind != 1)
        return -1;
    return S.ent[player].team;
}

s32 G64HoopsEvent(s32 *player, s32 *team, s32 *value, s32 *frame) {
    *player = S.evPlayer;
    *team = S.evTeam;
    *value = S.evValue;
    *frame = S.evFrame;
    return S.evKind;
}

s32 G64HoopsHasBall(s32 player) {
    return S.started && player >= 0 && player < HUMANS && S.state == BS_HELD && S.holder == player;
}

s32 G64HoopsTestBall(s32 *holder, f32 *x, f32 *y, f32 *z) {
    *holder = S.state == BS_HELD ? S.holder : -1;
    *x = S.ball.pos.x;
    *y = S.ball.pos.y;
    *z = S.ball.pos.z;
    return S.state;
}

s32 G64HoopsTestCount(s32 which) {
    return which >= 0 && which < COUNTS ? S.counts[which] : 0;
}

s32 G64HoopsTestEntity(s32 i, s32 *team, f32 *x, f32 *z) {
    if (i < 0 || i >= ENTS || !S.started)
        return 0;
    *team = S.ent[i].team;
    *x = S.ent[i].x;
    *z = S.ent[i].z;
    return S.ent[i].kind;
}

static void event(s32 kind, s32 who, s32 team, s32 value) {
    S.evKind = kind;
    S.evPlayer = who >= 0 && who < HUMANS ? who : -1;
    S.evTeam = team;
    S.evValue = value;
    S.evFrame = S.frame;
}

/* ---- Entities */

static s32 is_bot(s32 i) {
    return i >= BOT0;
}

static f32 reach(const Ent *e) {
    return e->power == G64_HOOPS_BIG && e->powerTime > 0 ? 1.6f : 1.0f;
}

static s32 has_power(const Ent *e, s32 kind) {
    return e->power == kind && e->powerTime > 0;
}

static s32 on_fire(const Ent *e) {
    return has_power(e, G64_HOOPS_FIRE) || e->fireTime > 0;
}

/* The entities of a team (or of both with team -1), as a mask. */
static u32 team_mask(s32 team) {
    u32 m = 0;
    s32 i;
    for (i = 0; i < ENTS; i++)
        if (S.ent[i].kind && (team < 0 || S.ent[i].team == team))
            m |= 1u << i;
    return m;
}

static void positions(G64HPVec *pts) {
    s32 i;
    for (i = 0; i < ENTS; i++)
        pts[i] = ent_pos(&S.ent[i]);
}

/* Each team's spots for a tip-off, on its own half: the side it defends. A team has at most 8. */
static void formation(s32 team, s32 k, f32 *x, f32 *z) {
    static const f32 spot[8][2] = {{50.0f, 0.0f},    {120.0f, -90.0f}, {120.0f, 90.0f},  {210.0f, 0.0f},
                                   {180.0f, -130.0f}, {180.0f, 130.0f}, {250.0f, -70.0f}, {250.0f, 70.0f}};
    f32 s = team == 0 ? -1.0f : 1.0f;
    k &= 7;
    *x = s * spot[k][0];
    *z = G64HP_CENTER_Z + spot[k][1];
}

static void place_ent(s32 i, f32 x, f32 z) {
    Ent *e = &S.ent[i];
    e->x = x;
    e->z = z;
    e->y = 0.0f;
    e->vx = e->vy = e->vz = 0.0f;
    e->lastX = x;
    e->lastZ = z;
    e->inAir = 0;
    if (!is_bot(i))
        G64PlacePlayer(i, x, FOOT, z);
}

static void reset_ent(Ent *e, s32 kind, s32 team) {
    memset(e, 0, sizeof *e);
    e->kind = kind;
    e->team = team;
    e->man = NOBODY;
    e->turbo = TURBO_MAX;
    e->fx = team == 0 ? 1.0f : -1.0f;
    e->cutTime = 60 + (s32)(g64hp_rng_next(&S.rng) % 60u);
}

/* ---- The ball */

static u32 opponents(s32 team);

/* 1 at a bot's place for a three: beyond the arc, and at most THREE_FAR from the rim. */
static s32 three_spot(G64HPVec pos, s32 hoop) {
    return g64hp_beyond_arc(pos, hoop) && g64hp_dist_xz(pos, g64hp_rim(hoop)) <= THREE_FAR;
}

static void give_ball(s32 i) {
    Ent *e = &S.ent[i];
    /* A live shot that someone takes without a basket is a miss. */
    if (S.live && S.shooter >= 0)
        S.ent[S.shooter].streak = 0;
    S.live = 0;
    if (S.heldTeam != e->team)
        S.counts[COUNT_CHANGES]++;
    if (S.fumbleFrom >= 0 && S.fumbleFrom != i)
        S.counts[COUNT_FUMBLES]++;
    S.fumbleFrom = NOBODY;
    S.heldTeam = e->team;
    S.state = BS_HELD;
    S.holder = i;
    S.lastTouch = i;
    S.loose = 0;
    S.dunker = NOBODY;
    if (S.possTeam != e->team) {
        S.possTeam = e->team;
        S.shotClock = SHOT_CLOCK;
    }
    e->holdFrames = 0;
    e->passCd = 20;
    e->meterOn = 0;
    e->jumpShot = 0;
    e->hang = 0;
    if (S.phase == G64_HOOPS_TIPOFF)
        S.phase = G64_HOOPS_PLAY;
    /* A bot decides at the catch: a dunk in this possession, and a three from beyond the arc when it is open. */
    if (is_bot(i)) {
        static const f32 dunkChance[4] = {0.35f, 0.15f, 0.35f, 0.6f};
        G64HPVec pts[ENTS];
        s32 hoop = g64hp_target_hoop(e->team);
        e->dunkOk = g64hp_rng_chance(&S.rng, dunkChance[S.diff & 3]);
        positions(pts);
        e->pullUp = three_spot(ent_pos(e), hoop)
                    && g64hp_openness(ent_pos(e), pts, ENTS, opponents(e->team)) > PULL_UP_OPEN
                    && g64hp_rng_chance(&S.rng, PULL_UP);
    }
}

static void make_loose(f32 vx, f32 vy, f32 vz) {
    S.state = BS_LOOSE;
    S.holder = NOBODY;
    S.ball.vel = V(vx, vy, vz);
    S.loose = 0;
    S.dunker = NOBODY;
}

/* The ball's place with its holder: beside the feet as a dribble, or over the glove in the air, while shooting or
   dunking. */
static void held_place(void) {
    Ent *e = &S.ent[S.holder];
    if (e->inAir || e->meterOn || e->dunk || e->jumpShot) {
        S.ball.pos = V(e->x, e->y + HOLD_Y, e->z);
    } else {
        S.ball.pos = V(e->x + e->fx * 10.0f, g64hp_dribble_y((uint32_t)S.frame), e->z + e->fz * 10.0f);
    }
    S.ball.vel = V(0.0f, 0.0f, 0.0f);
}

/* The opponents of team as a mask. */
static u32 opponents(s32 team) {
    return team_mask(1 - team);
}

/* Bots near a shooter jump to block after their reaction time. A shot starts it: the jump, the meter or the
   release. A bot that waits already keeps its time. */
static void block_jumps(s32 i) {
    static const s32 react[4] = {6, 9, 6, 4};
    Ent *e = &S.ent[i];
    s32 k;
    for (k = BOT0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        if (o->kind && o->team != e->team && o->blockReact == 0 && !o->inAir
            && g64hp_dist_xz(ent_pos(o), ent_pos(e)) < 40.0f)
            o->blockReact = react[S.diff & 3];
    }
}

static void shoot(s32 i, f32 factor, s32 air, s32 perfect) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team), k;
    G64HPVec pts[ENTS], p0, rim = g64hp_rim(hoop), vel;
    f32 d, contest, chance;
    positions(pts);
    p0 = V(e->x, e->y + HOLD_Y, e->z);
    p0.y = g64hp_release_y(p0, hoop, p0.y);
    d = g64hp_dist_xz(p0, rim);
    contest = g64hp_openness(ent_pos(e), pts, ENTS, opponents(e->team));
    /* A bot's jump shot is contested as it was when the bot chose it. A late defender can still block it. */
    if (is_bot(i) && e->jumpShot)
        contest = e->jumpOpen;
    chance = g64hp_shot_chance(d, contest, air, factor, on_fire(e) ? G64HP_FIRE_BONUS : 0.0f, perfect);
    if (g64hp_rng_chance(&S.rng, chance))
        g64hp_shoot(p0, g64hp_make_target(hoop), &vel);
    else
        g64hp_miss_shot(&S.rng, p0, hoop, &vel);
    S.flight = 0;
    S.state = BS_FLIGHT;
    S.fly = FLY_SHOT;
    S.holder = NOBODY;
    S.shooter = i;
    S.lastTouch = i;
    S.shotTeam = e->team;
    S.points = g64hp_beyond_arc(ent_pos(e), hoop) ? 3 : 2;
    S.live = 1;
    S.ball.pos = p0;
    S.ball.vel = vel;
    e->meterOn = 0;
    e->jumpShot = 0;
    e->holdFrames = 0;
    S.blockTried = 0;
    S.counts[COUNT_SHOTS]++;
    if (!is_bot(i))
        S.counts[COUNT_PLAYER_SHOTS]++;
    block_jumps(i);
}

static void pass_to(s32 i, s32 r, s32 own) {
    Ent *e = &S.ent[i], *t = &S.ent[r];
    G64HPVec vel, target;
    g64hp_pass(S.ball.pos, ent_pos(t), V(t->vx, 0.0f, t->vz), 20.0f, &vel, &target);
    S.flight = 0;
    S.ball.vel = vel;
    S.state = BS_FLIGHT;
    S.fly = FLY_PASS;
    S.holder = NOBODY;
    S.passTo = r;
    S.passX = target.x;
    S.passZ = target.z;
    S.lastTouch = i;
    S.live = 0;
    e->holdFrames = 0;
    S.counts[COUNT_PASSES]++;
    if (!is_bot(i) && own)
        S.counts[COUNT_PLAYER_PASSES]++;
}

/* The teammate a pass goes to: the one most open (openness less a quarter of the distance to the hoop), or -1. */
static s32 best_teammate(s32 i, f32 *score) {
    Ent *e = &S.ent[i];
    G64HPVec pts[ENTS], rim = g64hp_rim(g64hp_target_hoop(e->team));
    u32 mates = team_mask(e->team) & ~(1u << i), opp = opponents(e->team);
    s32 k, best = -1;
    f32 bs = -1.0e9f;
    positions(pts);
    for (k = 0; k < ENTS; k++) {
        f32 sc;
        if (!(mates & (1u << k)))
            continue;
        sc = g64hp_openness(pts[k], pts, ENTS, opp) - g64hp_dist_xz(pts[k], rim) * 0.25f;
        /* An open teammate beyond the arc is worth a pass for a three. */
        if (three_spot(pts[k], g64hp_target_hoop(e->team))
            && g64hp_openness(pts[k], pts, ENTS, opp) > PULL_UP_OPEN)
            sc += 25.0f;
        if (away(k))
            sc -= 10000.0f;
        if (sc > bs) {
            bs = sc;
            best = k;
        }
    }
    if (score)
        *score = bs;
    return best;
}

/* 1 when no opponent stands within 12 of the line from i to r. */
static s32 lane_open(s32 i, s32 r) {
    G64HPVec a = ent_pos(&S.ent[i]), b = ent_pos(&S.ent[r]);
    s32 k;
    for (k = 0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        if (o->kind && o->team != S.ent[i].team && g64hp_in_front(a, b, ent_pos(o), 12.0f))
            return 0;
    }
    return 1;
}

/* The ball goes to team for an inbound: to its entity nearest the baseline it defends, 30 inside it. */
static void inbound(s32 team) {
    s32 hoop = g64hp_target_hoop(1 - team), k, best = -1;
    f32 sx = (hoop == 0 ? 1.0f : -1.0f) * (G64HP_COURT_X - 30.0f), bd = 0.0f;
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 d;
        if (!e->kind || e->team != team)
            continue;
        d = g64hp_dist2_xz(ent_pos(e), V(sx, 0.0f, G64HP_CENTER_Z)) + (away(k) ? 1.0e8f : 0.0f);
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    S.phase = G64_HOOPS_PLAY;
    if (best < 0) {
        S.ball.pos = V(sx, G64HP_BALL_R, G64HP_CENTER_Z);
        make_loose(0.0f, 0.0f, 0.0f);
        return;
    }
    place_ent(best, sx, G64HP_CENTER_Z);
    S.ent[best].fx = -sign(sx);
    S.ent[best].fz = 0.0f;
    S.possTeam = -1;
    give_ball(best);
    held_place();
}

static void dead_ball(s32 frames, s32 inboundTeam) {
    S.state = BS_DEAD;
    S.holder = NOBODY;
    S.deadTime = frames;
    S.inbound = inboundTeam;
    S.live = 0;
    S.dunker = NOBODY;
    S.fumbleFrom = NOBODY;
}

static void scored(s32 hoop) {
    s32 team = hoop == 0 ? 0 : 1, pts = 2, who = NOBODY;
    if (S.shotTeam == team && (S.live || S.dunker != NOBODY)) {
        pts = S.dunker != NOBODY ? 2 : S.points;
        who = S.dunker != NOBODY ? S.dunker : S.shooter;
    }
    S.score[team] += pts;
    S.counts[COUNT_MAKES]++;
    if (S.dunker != NOBODY) {
        S.counts[COUNT_DUNKS]++;
        event(G64_HOOPS_EV_DUNK, who, team, 2);
    } else {
        event(pts == 3 ? G64_HOOPS_EV_THREE : G64_HOOPS_EV_BASKET, who, team, pts);
    }
    if (who >= 0) {
        Ent *e = &S.ent[who];
        if (++e->streak == 3) {
            e->fireTime = FIRE_TIME;
            event(G64_HOOPS_EV_FIRE, who, team, 0);
        }
    }
    S.phase = G64_HOOPS_SCORED;
    dead_ball(DEAD_TIME, 1 - team);
}

/* ---- The roster */

static s32 humans_on(s32 team) {
    s32 p, n = 0;
    for (p = 0; p < HUMANS; p++)
        n += S.ent[p].kind == 1 && S.ent[p].team == team;
    return n;
}

static s32 bots_on(s32 team) {
    s32 k, n = 0;
    for (k = 0; k < BOTS_TEAM; k++)
        n += S.ent[BOT0 + team * BOTS_TEAM + k].kind != 0;
    return n;
}

static f32 dist_to_ball(s32 i) {
    return g64hp_dist2_xz(ent_pos(&S.ent[i]), S.ball.pos);
}

static void remove_bot(s32 team, s32 toHuman) {
    s32 k, worst = -1;
    f32 wd = -1.0f;
    for (k = BOT0 + team * BOTS_TEAM; k < BOT0 + (team + 1) * BOTS_TEAM; k++) {
        f32 d;
        if (!S.ent[k].kind)
            continue;
        d = dist_to_ball(k);
        if (d > wd) {
            wd = d;
            worst = k;
        }
    }
    if (worst < 0)
        return;
    if (S.state == BS_HELD && S.holder == worst) {
        if (toHuman >= 0)
            give_ball(toHuman);
        else
            make_loose(0.0f, 2.0f, 0.0f);
    }
    if (S.passTo == worst)
        S.passTo = NOBODY;
    S.ent[worst].kind = 0;
    S.roster++;
}

static void add_bot(s32 team) {
    s32 k, at = -1;
    f32 x, z;
    for (k = BOT0 + team * BOTS_TEAM; k < BOT0 + (team + 1) * BOTS_TEAM; k++)
        if (!S.ent[k].kind) {
            at = k;
            break;
        }
    if (at < 0)
        return;
    reset_ent(&S.ent[at], 2, team);
    if (S.leftTeam[team]) {
        /* In the place of a player who left. */
        x = S.leftX[team];
        z = S.leftZ[team];
        S.leftTeam[team] = 0;
    } else {
        formation(team, at - BOT0 - team * BOTS_TEAM + humans_on(team), &x, &z);
    }
    place_ent(at, x, z);
    if (S.orphanTeam == team) {
        S.orphanTeam = -1;
        if (S.state != BS_HELD)
            give_ball(at);
    }
    S.roster++;
}

/* Players come and go; bots fill each team up to its size, or up to the other team's players when they are more. */
static void roster(void) {
    s32 p, t;
    for (p = 0; p < HUMANS; p++) {
        Actor *g = G64PlayerGlove(p);
        Ent *e = &S.ent[p];
        if (g == NULL) {
            if (e->kind == 1) {
                t = e->team;
                S.leftTeam[t] = 1;
                S.leftX[t] = e->x;
                S.leftZ[t] = e->z;
                if (S.state == BS_HELD && S.holder == p) {
                    S.orphanTeam = t;
                    S.orphanX = e->x;
                    S.orphanZ = e->z;
                    S.ball.pos = V(e->x, G64HP_BALL_R, e->z);
                    make_loose(0.0f, 0.0f, 0.0f);
                }
                if (S.passTo == p)
                    S.passTo = NOBODY;
                e->kind = 0;
                S.roster++;
            }
            continue;
        }
        if (e->kind != 1) {
            f32 x, z;
            t = humans_on(1) < humans_on(0) ? 1 : 0;
            formation(t, humans_on(t), &x, &z);
            reset_ent(e, 1, t);
            e->kind = 0;
            /* A team full of bots gives one up: the one farthest from the ball. If it holds the ball, the player
               takes it. */
            if (bots_on(t) > g64hp_bots_wanted(S.size, humans_on(t) + 1, humans_on(1 - t), BOTS_TEAM))
                remove_bot(t, p);
            e->kind = 1;
            place_ent(p, x, z);
            S.roster++;
        }
        e->lastY = e->y;
        e->x = g->pos.x;
        e->y = g->pos.y - FOOT;
        e->z = g->pos.z;
        if (e->y < 0.0f)
            e->y = 0.0f;
        e->inAir = e->y > 2.0f;
    }
    for (t = 0; t < 2; t++) {
        s32 want = g64hp_bots_wanted(S.size, humans_on(t), humans_on(1 - t), BOTS_TEAM);
        while (bots_on(t) > want)
            remove_bot(t, -1);
        while (bots_on(t) < want)
            add_bot(t);
        S.leftTeam[t] = 0;
    }
    if (S.orphanTeam >= 0)
        S.orphanTeam = -1;
}

/* Man-to-man: each entity guards the nearest opponent nobody guards yet, in the order of the entities. */
static void assign_men(void) {
    s32 t, i, k;
    for (t = 0; t < 2; t++) {
        u32 taken = 0;
        for (i = 0; i < ENTS; i++) {
            Ent *e = &S.ent[i];
            s32 best = NOBODY;
            f32 bd = 0.0f;
            if (!e->kind || e->team != t)
                continue;
            for (k = 0; k < ENTS; k++) {
                Ent *o = &S.ent[k];
                f32 d;
                if (!o->kind || o->team == t || (taken & (1u << k)))
                    continue;
                d = g64hp_dist2_xz(ent_pos(e), ent_pos(o));
                if (best < 0 || d < bd) {
                    best = k;
                    bd = d;
                }
            }
            e->man = best;
            if (best >= 0)
                taken |= 1u << best;
        }
    }
}

/* ---- The match's start */

static void new_game(void) {
    s32 i, n[2] = {0, 0};
    S.size = S.wantSize;
    S.minutes = S.wantMinutes;
    S.diff = S.wantDiff;
    S.power = S.wantPower;
    S.phase = G64_HOOPS_TIPOFF;
    S.phaseTimer = TIPOFF_TIME;
    S.overtime = 0;
    S.score[0] = S.score[1] = 0;
    S.clock = S.minutes * 1200;
    S.shotClock = SHOT_CLOCK;
    S.possTeam = -1;
    S.heldTeam = -1;
    S.freeze[0] = S.freeze[1] = 0;
    for (i = 0; i < GEMS; i++)
        S.gemKind[i] = 0;
    S.gemTimer = 200;
    dead_ball(0, -1);
    S.ball.pos = V(0.0f, G64HP_BALL_R, G64HP_CENTER_Z);
    S.ball.vel = V(0.0f, 0.0f, 0.0f);
    for (i = 0; i < ENTS; i++) {
        Ent *e = &S.ent[i];
        f32 x, z;
        if (!e->kind)
            continue;
        formation(e->team, n[e->team]++, &x, &z);
        place_ent(i, x, z);
        e->fx = e->team == 0 ? 1.0f : -1.0f;
        e->fz = 0.0f;
        e->streak = e->fireTime = e->powerTime = e->meterOn = e->dunk = e->jumpShot = e->shove = 0;
        e->turbo = TURBO_MAX;
    }
    S.roster++;
    event(G64_HOOPS_EV_TIPOFF, -1, -1, 0);
}

static void start_match(void) {
    s32 i;
    G64HPRng seed;
    if (!S.started) {
        for (i = 0; i < ENTS; i++)
            S.ent[i].kind = 0;
        g64hp_rng_seed(&seed, G64SessionSeed() ^ 0x484F4F50u);
        S.rng.s = g64hp_rng_next(&seed) ^ (u32)gameInfo.level;
        S.orphanTeam = -1;
        S.fumbleFrom = NOBODY;
        S.passTo = NOBODY;
        S.holder = NOBODY;
        S.shooter = NOBODY;
        S.dunker = NOBODY;
        S.lastTouch = NOBODY;
        S.camX = 0.0f;
        S.started = 1;
        S.wantSize = S.wantSize ? S.wantSize : 3;
    }
}

/* ---- Players */

static void player_stick(u32 b, s32 sx, s32 sy, s32 *ox, s32 *oy) {
    if (sx > -12 && sx < 12 && sy > -12 && sy < 12 && (b & (B_UP | B_DOWN | B_LEFT | B_RIGHT))) {
        s32 x = ((b & B_RIGHT) ? 1 : 0) - ((b & B_LEFT) ? 1 : 0);
        s32 y = ((b & B_UP) ? 1 : 0) - ((b & B_DOWN) ? 1 : 0);
        s32 m = x && y ? 57 : 80;
        sx = x * m;
        sy = y * m;
    }
    *ox = sx;
    *oy = sy;
}

static s32 nearest_opponent(s32 i, f32 *dist) {
    G64HPVec pts[ENTS];
    positions(pts);
    return g64hp_nearest(ent_pos(&S.ent[i]), pts, ENTS, opponents(S.ent[i].team), dist);
}

/* A steal's try: within r of the holder, after the holder has held the ball for after frames. */
static void steal_try(s32 i, f32 chance, f32 r, s32 after) {
    Ent *e = &S.ent[i];
    s32 h = S.holder;
    if (S.state != BS_HELD || h < 0 || S.ent[h].team == e->team || e->stealCd > 0 || S.ent[h].holdFrames < after)
        return;
    if (g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[h])) > r * reach(e))
        return;
    e->stealCd = 30;
    if (has_power(e, G64_HOOPS_MAGNET) || g64hp_rng_chance(&S.rng, chance)) {
        give_ball(i);
        S.counts[COUNT_STEALS]++;
        event(G64_HOOPS_EV_STEAL, i, e->team, 0);
    }
}

static void shove_try(s32 i) {
    Ent *e = &S.ent[i];
    s32 o;
    f32 d;
    G64HPVec dir;
    if (e->shoveCd > 0)
        return;
    o = nearest_opponent(i, &d);
    if (o < 0 || d > SHOVE_R * reach(e))
        return;
    e->shoveCd = 24;
    dir = g64hp_dir_xz(ent_pos(e), ent_pos(&S.ent[o]));
    if (dir.x == 0.0f && dir.z == 0.0f)
        dir = V(e->fx, 0.0f, e->fz);
    S.ent[o].shove = 6;
    S.ent[o].shoveX = dir.x * (40.0f / 6.0f);
    S.ent[o].shoveZ = dir.z * (40.0f / 6.0f);
    if (S.state == BS_HELD && S.holder == o && g64hp_rng_chance(&S.rng, 0.5f)) {
        S.ball.pos = V(S.ent[o].x, 20.0f, S.ent[o].z);
        make_loose(dir.x * 3.0f, 4.0f, dir.z * 3.0f);
        S.lastTouch = o;
        /* The holder can't take it straight back. */
        S.banEnt = o;
        S.banTime = FUMBLE_BAN;
        S.fumbleFrom = o;
    }
}

static void start_dunk(s32 i) {
    Ent *e = &S.ent[i];
    e->dunk = 1;
    e->meterOn = 0;
    S.dunker = NOBODY;
    /* Each defender gets one try to block the dunk. Bots near the dunker jump for it. */
    S.blockTried = 0;
    block_jumps(i);
    if (is_bot(i)) {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team)), dir = g64hp_dir_xz(ent_pos(e), rim);
        f32 d = g64hp_dist_xz(ent_pos(e), rim), sp = d / 14.0f;
        e->vy = 11.0f;
        e->inAir = 1;
        e->vx = dir.x * sp;
        e->vz = dir.z * sp;
    } else {
        e->forceA = 6;
    }
}

static f32 dunk_range(const Ent *e) {
    return on_fire(e) ? FIRE_DUNK_R : DUNK_R;
}

/* A block's try against dunker i. Before the hang: each defender within 26 of the rim. At the dunk's end: each
   defender in the air at the rim. A defender tries once in a dunk. 1 when the dunk is blocked: the ball is loose. */
static s32 dunk_block(s32 i, s32 atEnd) {
    static const f32 chance[4] = {0.25f, 0.15f, 0.25f, 0.35f};
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
    s32 k;
    for (k = 0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        if (!o->kind || o->team == e->team || (S.blockTried & (1u << k)))
            continue;
        if (atEnd ? !(o->inAir && g64hp_dist_xz(ent_pos(o), rim) < 18.0f * reach(o) && o->y + TOP >= 50.0f)
                  : !(g64hp_dist_xz(ent_pos(o), rim) < 26.0f * reach(o)))
            continue;
        S.blockTried |= 1u << k;
        if (!g64hp_rng_chance(&S.rng, chance[S.diff & 3]))
            continue;
        e->dunk = 0;
        e->hang = 0;
        S.ball.pos = V(rim.x, 64.0f, rim.z);
        make_loose(-sign(rim.x) * 3.5f, 2.0f, 0.0f);
        S.lastTouch = k;
        S.counts[COUNT_BLOCKS]++;
        event(G64_HOOPS_EV_BLOCK, k, o->team, 0);
        return 1;
    }
    return 0;
}

/* A dunk's end: the ball goes down through the rim, unless a defender in the air at the rim blocks it. */
static void finish_dunk(s32 i) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team);
    G64HPVec rim = g64hp_rim(hoop);
    e->dunk = 0;
    if (dunk_block(i, 1))
        return;
    S.counts[COUNT_SHOTS]++;
    if (!is_bot(i))
        S.counts[COUNT_PLAYER_SHOTS]++;
    S.state = BS_FLIGHT;
    S.fly = FLY_SHOT;
    S.holder = NOBODY;
    S.shooter = i;
    S.shotTeam = e->team;
    S.points = 2;
    S.live = 1;
    S.flight = BLOCK_FRAMES;
    if (has_power(e, G64_HOOPS_BIG) || on_fire(e) || g64hp_rng_chance(&S.rng, 0.95f)) {
        S.dunker = i;
        S.ball.pos = V(rim.x, 60.0f, rim.z);
        S.ball.vel = V(0.0f, -6.0f, 0.0f);
    } else {
        /* It pops off the rim. */
        S.ball.pos = V(rim.x - sign(rim.x) * 16.0f, 64.0f, rim.z);
        S.ball.vel = V(-sign(rim.x) * 2.5f, 5.0f, 1.0f);
    }
}

/* Holds a dunker on the rim, in front of it, at the height it reached. */
static void hold_on_rim(s32 i) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
    e->x = rim.x - sign(rim.x) * 10.0f;
    e->z = rim.z;
    e->y = e->hangY;
    e->vx = e->vz = e->vy = 0.0f;
    if (!is_bot(i)) {
        Actor *g = G64PlayerGlove(i);
        if (g != NULL) {
            g->pos.x = e->x;
            g->pos.y = e->y + FOOT;
            g->pos.z = e->z;
            g->vel.x = g->vel.y = g->vel.z = 0.0f;
        }
        e->lastX = e->x;
        e->lastZ = e->z;
    }
}

/* Steps a dunk in the air: a player's glove is pulled toward the rim. Near the rim the dunker hangs on it for
   DUNK_HANG frames, then the ball goes down. On the way down without reaching the rim, the dunk ends there. */
static void dunk_step(s32 i, f32 prevY) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
    f32 d = g64hp_dist_xz(ent_pos(e), rim);
    e->dunk++;
    if (e->hang > 0) {
        hold_on_rim(i);
        if (--e->hang == 0)
            finish_dunk(i);
        return;
    }
    if (!is_bot(i) && !e->inAir) {
        /* A glove that doesn't leave the ground keeps the ball. */
        if (e->dunk > 8)
            e->dunk = 0;
        return;
    }
    if (!is_bot(i)) {
        Actor *g = G64PlayerGlove(i);
        if (g != NULL && d > 0.5f) {
            f32 step = d < 6.0f ? d : 6.0f;
            G64HPVec dir = g64hp_dir_xz(ent_pos(e), rim);
            g->pos.x += dir.x * step;
            g->pos.z += dir.z * step;
            g->vel.x = g->vel.z = 0.0f;
            e->x = g->pos.x;
            e->z = g->pos.z;
            d -= step;
        }
    }
    if (d < 16.0f && e->inAir) {
        if (dunk_block(i, 0))
            return;
        e->hangY = g64hp_clampf(e->y, 30.0f, 50.0f);
        e->hang = DUNK_HANG;
        hold_on_rim(i);
    } else if (d < 16.0f || (e->dunk > 4 && e->y < prevY) || e->dunk > 30 || !e->inAir) {
        finish_dunk(i);
    }
}

static void human_frame(s32 p, u32 b, s32 sx, s32 sy) {
    Ent *e = &S.ent[p];
    u32 pressed = b & ~S.prevButtons[p];
    s32 holds = S.state == BS_HELD && S.holder == p, ox, oy;
    f32 k = 1.0f, dx, dz;
    Actor *g = G64PlayerGlove(p);
    player_stick(b, sx, sy, &ox, &oy);
    S.outX[p] = ox;
    S.outY[p] = oy;
    /* Away: no button and the stick in its dead zone. */
    if (b == 0 && sx > -12 && sx < 12 && sy > -12 && sy < 12) {
        if (e->idle < 100000)
            e->idle++;
    } else {
        e->idle = 0;
    }
    /* Quiet: no button that plays, whatever the stick does. */
    if (!(b & (B_A | B_B | B_Z | B_R | B_L))) {
        if (e->quiet < 100000)
            e->quiet++;
    } else {
        e->quiet = 0;
    }
    if (g == NULL)
        return;
    /* Speed: turbo, SPEED and FREEZE scale the glove's last move. */
    e->turboOn = (b & (B_R | B_L)) && e->turbo > 0.0f && !e->turboOut;
    if (holds)
        k *= HOLD_SPEED;
    if (e->turboOn) {
        k *= holds ? HOLD_TURBO : 1.35f;
        if (!has_power(e, G64_HOOPS_SPEED))
            e->turbo -= 2.0f;
        if (e->turbo <= 0.0f) {
            e->turbo = 0.0f;
            e->turboOut = 1;
        }
    } else if (e->turbo < TURBO_MAX) {
        e->turbo += TURBO_FILL;
        if (e->turbo > TURBO_MAX)
            e->turbo = TURBO_MAX;
    }
    if (e->turboOut && e->turbo >= TURBO_AGAIN)
        e->turboOut = 0;
    if (has_power(e, G64_HOOPS_SPEED))
        k *= 1.3f;
    if (S.freeze[e->team] > 0)
        k *= 0.55f;
    dx = e->x - e->lastX;
    dz = e->z - e->lastZ;
    e->vx = dx;
    e->vz = dz;
    if (dx * dx + dz * dz > 0.01f && dx * dx + dz * dz < 900.0f) {
        f32 l = g64hp_sqrt(dx * dx + dz * dz);
        e->fx = dx / l;
        e->fz = dz / l;
        if (k != 1.0f) {
            e->x += dx * (k - 1.0f);
            e->z += dz * (k - 1.0f);
        }
    }
    if (e->shove > 0) {
        e->shove--;
        e->x += e->shoveX;
        e->z += e->shoveZ;
    }
    {
        G64HPVec pos = ent_pos(e), vel = V(g->vel.x, 0.0f, g->vel.z);
        g64hp_clamp_court(&pos, &vel);
        e->x = pos.x;
        e->z = pos.z;
        g->vel.x = vel.x;
        g->vel.z = vel.z;
    }
    g->pos.x = e->x;
    g->pos.z = e->z;
    e->lastX = e->x;
    e->lastZ = e->z;
    if (S.phase == G64_HOOPS_GAMEOVER)
        return;
    /* B: shoot, dunk, steal or call for the ball. */
    if (holds && e->dunk == 0) {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
        f32 d = g64hp_dist_xz(ent_pos(e), rim);
        if ((pressed & B_B) && !e->meterOn) {
            G64HPVec to = g64hp_dir_xz(ent_pos(e), rim);
            if (d < dunk_range(e) && (e->inAir || e->vx * to.x + e->vz * to.z > 1.0f)) {
                start_dunk(p);
            } else {
                e->meterOn = 1;
                block_jumps(p);
                e->meter = 0;
                if (!e->inAir)
                    e->forceA = 4;
            }
        } else if (e->meterOn) {
            e->meter++;
            if (!(b & B_B)) {
                e->flash = 8;
                e->flashGood = e->meter >= 6 && e->meter <= 9;
                shoot(p, g64hp_meter_factor(e->meter), e->inAir, e->flashGood);
            } else if (e->meter >= 16) {
                e->flash = 8;
                e->flashGood = 0;
                shoot(p, G64HP_METER_LATE, e->inAir, 0);
            }
        }
        /* Z: a pass toward the stick, or to the most open teammate. */
        if (S.state == BS_HELD && S.holder == p && !e->meterOn && (pressed & B_Z)) {
            s32 r;
            if (ox * ox + oy * oy > 400) {
                G64HPVec pts[ENTS];
                positions(pts);
                r = g64hp_pick_dir(ent_pos(e), V((f32)ox, 0.0f, (f32)-oy), pts, ENTS,
                                   team_mask(e->team) & ~(1u << p));
            } else {
                r = -1;
            }
            /* Nobody that way: the most open teammate. */
            if (r < 0)
                r = best_teammate(p, NULL);
            if (r >= 0)
                pass_to(p, r, 1);
        }
        /* A player away with the ball passes it to the most open teammate. So does a player who only moves the
           stick (g64hp_quiet_pass). */
        if (S.state == BS_HELD && S.holder == p && !e->meterOn && e->passCd == 0 && S.phase == G64_HOOPS_PLAY
            && g64hp_quiet_pass(e->idle, e->quiet, e->holdFrames)) {
            s32 r = best_teammate(p, NULL);
            if (r >= 0)
                pass_to(p, r, 0);
        }
    } else if (!holds) {
        e->meterOn = 0;
        if (pressed & B_B) {
            if (S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].team != e->team)
                steal_try(p, PLAYER_STEAL, PLAYER_STEAL_R, PLAYER_STEAL_AFTER);
            else if (S.state == BS_HELD && S.holder >= 0)
                e->called = 6;
        }
        if (pressed & B_Z)
            shove_try(p);
    }
}

/* ---- Bots */

static const f32 botSpeed[4] = {5.1f, 4.5f, 5.1f, 5.3f};
static const f32 botJump[4] = {9.0f, 8.0f, 9.0f, 10.0f};
static const f32 botSteal[4] = {0.2f, 0.12f, 0.2f, 0.28f};
static const f32 botFactor[4] = {G64HP_NORMAL, G64HP_EASY, G64HP_NORMAL, G64HP_HARD};

static void bot_jump(Ent *e, f32 v) {
    if (e->inAir)
        return;
    e->vy = v;
    e->inAir = 1;
}

/* The bot's goal while its team attacks with the ball elsewhere: spacing spots around the hoop, or a cut. */
static void offense_spot(s32 i, s32 carrier) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
    f32 s = sign(rim.x), side = 1.0f;
    s32 k, rank = 0;
    if (carrier >= 0 && S.ent[carrier].z > G64HP_CENTER_Z)
        side = -1.0f;
    /* Players choose their own places: only bots count. */
    for (k = BOT0; k < i; k++)
        if (S.ent[k].kind && S.ent[k].team == e->team && k != carrier)
            rank++;
    if (e->cutTime < 25 && rank != 0) {
        e->gx = rim.x - s * 25.0f;
        e->gz = rim.z;
        return;
    }
    switch (rank & 3) {
        case 0:
            /* The wing, beyond the arc: it waits there for a three. */
            e->gx = rim.x - s * 120.0f;
            e->gz = rim.z + side * g64hp_sqrt(WING_R * WING_R - 120.0f * 120.0f);
            break;
        case 1:
            e->gx = rim.x - s * 30.0f;
            e->gz = rim.z - side * 140.0f;
            break;
        case 2:
            e->gx = rim.x - s * 170.0f;
            e->gz = rim.z;
            break;
        default:
            e->gx = rim.x - s * 120.0f;
            e->gz = rim.z - side * 100.0f;
            break;
    }
}

/* A defender stands between its man and the hoop it defends. */
static void defense_spot(s32 i) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(1 - e->team)), at;
    s32 man = e->man;
    if (man < 0 || !S.ent[man].kind || S.ent[man].team == e->team) {
        e->gx = rim.x - sign(rim.x) * 80.0f;
        e->gz = rim.z + (f32)((i % 3) - 1) * 60.0f;
        return;
    }
    at = g64hp_between(ent_pos(&S.ent[man]), rim, S.state == BS_HELD && S.holder == man ? 14.0f : 22.0f);
    e->gx = at.x;
    e->gz = at.z;
}

/* The nearest two of each team go where a free ball will come down; 1 for i when it's one of them. */
static s32 chases(s32 i, G64HPVec where) {
    Ent *e = &S.ent[i];
    s32 k, nearer = 0;
    f32 d = g64hp_dist2_xz(ent_pos(e), where);
    for (k = 0; k < ENTS; k++) {
        f32 dk;
        if (k == i || !S.ent[k].kind || S.ent[k].team != e->team)
            continue;
        dk = g64hp_dist2_xz(ent_pos(&S.ent[k]), where);
        if (dk < d || (dk == d && k < i))
            nearer++;
    }
    return nearer < 2;
}

/* 1 when teammate r stands open beyond the arc, and the lane to it is open. */
static s32 kick_out(s32 i, s32 r) {
    G64HPVec pts[ENTS];
    positions(pts);
    return three_spot(pts[r], g64hp_target_hoop(S.ent[i].team))
           && g64hp_openness(pts[r], pts, ENTS, opponents(S.ent[i].team)) > PULL_UP_OPEN && lane_open(i, r);
}

static void carrier_decide(s32 i) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team), nd, mate;
    G64HPVec rim = g64hp_rim(hoop), front, aim;
    f32 d = g64hp_dist_xz(ent_pos(e), rim), open, mine, best;
    if (e->jumpShot || e->dunk)
        return;
    nd = nearest_opponent(i, &open);
    /* A dunk, a layup, a jump shot or a three. */
    if (d < dunk_range(e) && !e->inAir && e->dunkOk) {
        start_dunk(i);
        return;
    }
    /* A pull-up three where it caught the ball. */
    if (e->pullUp && !three_spot(ent_pos(e), hoop))
        e->pullUp = 0;
    if (e->pullUp && e->holdFrames >= 4 && !e->inAir) {
        e->pullUp = 0;
        e->jumpShot = 1;
        e->jumpOpen = open;
        block_jumps(i);
        bot_jump(e, botJump[S.diff & 3]);
        return;
    }
    /* Under the rim with a defender close: a pass out to an open teammate beyond the arc. */
    if (d < 40.0f && open < G64HP_CONTEST_CLOSE && e->passCd == 0 && S.shotClock >= 50) {
        mate = best_teammate(i, NULL);
        if (mate >= 0 && kick_out(i, mate)) {
            pass_to(i, mate, 1);
            return;
        }
    }
    if (d < 40.0f || S.shotClock < 50 || (d < 150.0f && open > G64HP_CONTEST_NEAR && e->holdFrames >= 10)
        || (three_spot(ent_pos(e), hoop) && open > 50.0f && e->holdFrames >= 10
            && g64hp_rng_chance(&S.rng, 0.5f))) {
        e->jumpShot = 1;
        e->jumpOpen = open;
        block_jumps(i);
        bot_jump(e, botJump[S.diff & 3]);
        return;
    }
    /* A pass: to a player who calls for it, to a teammate more open, or away from a defender in front. */
    if (e->passCd == 0) {
        s32 k;
        for (k = 0; k < HUMANS; k++)
            if (S.ent[k].kind == 1 && S.ent[k].team == e->team && S.ent[k].called > 0 && lane_open(i, k)) {
                pass_to(i, k, 1);
                return;
            }
        mate = best_teammate(i, &best);
        {
            G64HPVec pts[ENTS];
            positions(pts);
            mine = g64hp_openness(ent_pos(e), pts, ENTS, opponents(e->team)) - d * 0.25f;
        }
        if (mate >= 0 && (best > mine + 20.0f || e->closeFrames >= 8) && lane_open(i, mate)) {
            pass_to(i, mate, 1);
            return;
        }
    }
    /* The drive: at the front of the hoop, around the nearest defender. */
    front = V(rim.x - sign(rim.x) * 30.0f, 0.0f, rim.z);
    aim = front;
    if (nd >= 0)
        aim = g64hp_dodge(ent_pos(e), front, ent_pos(&S.ent[nd]), 30.0f);
    e->gx = aim.x;
    e->gz = aim.z;
    e->turboOn = open > 60.0f && d > 100.0f && e->turbo > 20.0f;
}

static void bot_decide(s32 i) {
    Ent *e = &S.ent[i];
    s32 holderTeam = S.state == BS_HELD && S.holder >= 0 ? S.ent[S.holder].team : -1, g;
    s32 guardsCarrier = S.state == BS_HELD && e->man == S.holder && holderTeam != e->team;
    e->turboOn = 0;
    if (S.phase == G64_HOOPS_GAMEOVER) {
        /* After a game: to the next tip-off's spot, in the camera's view. */
        s32 k, n = 0;
        for (k = 0; k < i; k++)
            n += S.ent[k].kind && S.ent[k].team == e->team;
        formation(e->team, n, &e->gx, &e->gz);
        return;
    }
    if (S.state == BS_HELD && S.holder == i) {
        carrier_decide(i);
        return;
    }
    if (S.state == BS_DEAD && S.phase == G64_HOOPS_TIPOFF) {
        e->gx = e->x;
        e->gz = e->z;
    } else if (S.state == BS_DEAD) {
        if (e->team == S.inbound)
            offense_spot(i, -1);
        else
            defense_spot(i);
    } else if (S.state == BS_HELD) {
        if (holderTeam == e->team) {
            offense_spot(i, S.holder);
        } else {
            defense_spot(i);
            if (guardsCarrier) {
                f32 d = g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[S.holder]));
                steal_try(i, botSteal[S.diff & 3], STEAL_R, STEAL_AFTER);
                if (S.diff == 3 && d < SHOVE_R && e->shoveCd == 0 && g64hp_rng_chance(&S.rng, 0.1f))
                    shove_try(i);
            }
        }
    } else if (S.state == BS_FLIGHT && S.fly == FLY_PASS && S.passTo >= 0) {
        if (S.passTo == i) {
            e->gx = S.passX;
            e->gz = S.passZ;
        } else if (S.ent[S.passTo].team == e->team) {
            offense_spot(i, S.passTo);
        } else {
            defense_spot(i);
        }
    } else {
        /* A free ball: where it comes down. */
        G64HPVec where;
        if (S.state == BS_LOOSE && S.ball.pos.y < 30.0f) {
            where = S.ball.pos;
        } else {
            g64hp_predict(&S.ball, 30.0f, 60, &where);
        }
        g64hp_clamp_court(&where, NULL);
        if (chases(i, where)) {
            e->gx = where.x;
            e->gz = where.z;
            e->turboOn = e->turbo > 30.0f;
        } else {
            defense_spot(i);
        }
    }
    /* A power-up near a bot without the ball: it's the nearest to it. */
    if (!guardsCarrier) {
        for (g = 0; g < GEMS; g++) {
            G64HPVec pts[ENTS], gem;
            s32 n;
            f32 d;
            if (!S.gemKind[g] || GEM_LIFE - S.gemLife[g] < GEM_WAIT)
                continue;
            gem = V(S.gemX[g], 0.0f, S.gemZ[g]);
            positions(pts);
            n = g64hp_nearest(gem, pts, ENTS, team_mask(-1), &d);
            if (n == i && d < GEM_NEAR) {
                e->gx = gem.x;
                e->gz = gem.z;
            }
        }
    }
}

static void bot_frame(s32 i) {
    Ent *e = &S.ent[i];
    f32 top = botSpeed[S.diff & 3], prevY = e->y;
    G64HPVec vel, want;
    if ((S.frame + i) % 4 == 0)
        bot_decide(i);
    /* A jump shot that finds the bot on the ground with the ball jumps again. */
    if (e->jumpShot && !e->inAir && S.state == BS_HELD && S.holder == i)
        bot_jump(e, botJump[S.diff & 3]);
    /* The carrier counts frames with a defender close in front. */
    if (S.state == BS_HELD && S.holder == i) {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
        s32 k, close = 0;
        for (k = 0; k < ENTS; k++)
            if (S.ent[k].kind && S.ent[k].team != e->team
                && g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[k])) < 18.0f
                && g64hp_in_front(ent_pos(e), rim, ent_pos(&S.ent[k]), 18.0f))
                close = 1;
        e->closeFrames = close ? e->closeFrames + 1 : 0;
    }
    if (S.state == BS_HELD && S.holder == i)
        top *= HOLD_SPEED;
    if (e->turboOn && e->turbo > 0.0f) {
        top *= S.state == BS_HELD && S.holder == i ? HOLD_TURBO : 1.35f;
        if (!has_power(e, G64_HOOPS_SPEED))
            e->turbo -= 2.0f;
    } else if (e->turbo < TURBO_MAX) {
        e->turbo += TURBO_FILL;
        if (e->turbo > TURBO_MAX)
            e->turbo = TURBO_MAX;
    }
    if (has_power(e, G64_HOOPS_SPEED))
        top *= 1.3f;
    if (S.freeze[e->team] > 0)
        top *= 0.55f;
    /* A block's jump after the reaction time. */
    if (e->blockReact > 0 && --e->blockReact == 0
        && ((S.state == BS_FLIGHT && S.fly == FLY_SHOT)
            || (S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].team != e->team)))
        bot_jump(e, botJump[S.diff & 3]);
    /* A rebound's jump. */
    if ((S.state == BS_LOOSE || (S.state == BS_FLIGHT && S.fly == FLY_SHOT && S.flight > BLOCK_FRAMES))
        && S.ball.vel.y <= 0.0f && g64hp_dist_xz(ent_pos(e), S.ball.pos) < 30.0f && S.ball.pos.y > e->y + PICKUP_UP
        && S.ball.pos.y < e->y + PICKUP_UP + 40.0f)
        bot_jump(e, botJump[S.diff & 3]);
    vel = V(e->vx, 0.0f, e->vz);
    if (e->dunk) {
        /* Its own flight. */
    } else {
        want = g64hp_want(ent_pos(e), V(e->gx, 0.0f, e->gz), top);
        if (g64hp_dist2_xz(ent_pos(e), V(e->gx, 0.0f, e->gz)) < 16.0f)
            want = V(0.0f, 0.0f, 0.0f);
        g64hp_approach(&vel, want, e->inAir ? 0.1f : 0.35f);
    }
    if (e->shove > 0) {
        e->shove--;
        e->x += e->shoveX;
        e->z += e->shoveZ;
    }
    e->x += vel.x;
    e->z += vel.z;
    if (e->inAir) {
        e->y += e->vy;
        e->vy -= 1.2f;
        if (e->y <= 0.0f) {
            e->y = 0.0f;
            e->vy = 0.0f;
            e->inAir = 0;
        }
    }
    {
        G64HPVec pos = ent_pos(e);
        g64hp_clamp_court(&pos, &vel);
        e->x = pos.x;
        e->z = pos.z;
    }
    e->vx = vel.x;
    e->vz = vel.z;
    if (vel.x * vel.x + vel.z * vel.z > 0.25f) {
        f32 l = g64hp_sqrt(vel.x * vel.x + vel.z * vel.z);
        e->fx = vel.x / l;
        e->fz = vel.z / l;
    }
    /* A jump shot or a layup leaves the hand at the jump's top. */
    if (e->jumpShot && S.state == BS_HELD && S.holder == i && e->inAir && e->vy <= 0.0f)
        shoot(i, botFactor[S.diff & 3], 1, 0);
    else if (e->jumpShot && !e->inAir && (S.state != BS_HELD || S.holder != i))
        e->jumpShot = 0;
    if (e->dunk && S.state == BS_HELD && S.holder == i)
        dunk_step(i, prevY);
    else if (e->dunk && (S.state != BS_HELD || S.holder != i))
        e->dunk = 0;
}

/* Bots apart: two bots nearer than 16 are pushed apart, half each. */
static void separate(void) {
    s32 a, b;
    for (a = BOT0; a < ENTS; a++)
        for (b = a + 1; b < ENTS; b++) {
            Ent *ea = &S.ent[a], *eb = &S.ent[b];
            f32 dx, dz, d;
            if (!ea->kind || !eb->kind)
                continue;
            dx = eb->x - ea->x;
            dz = eb->z - ea->z;
            d = g64hp_sqrt(dx * dx + dz * dz);
            if (d >= 16.0f)
                continue;
            if (d < 0.01f) {
                dx = 1.0f;
                dz = 0.0f;
                d = 1.0f;
            }
            d = (16.0f - d) * 0.5f / d;
            ea->x -= dx * d;
            ea->z -= dz * d;
            eb->x += dx * d;
            eb->z += dz * d;
        }
}

/* ---- The ball's frame */

static s32 first_within(f32 r0, f32 dy0, s32 sameTeamAs, s32 except, s32 magnetR) {
    s32 k, best = -1;
    f32 bd = 0.0f;
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 r = r0 * reach(e), d;
        if (!e->kind || k == except || (sameTeamAs >= 0 && e->team == sameTeamAs))
            continue;
        if (magnetR && has_power(e, G64_HOOPS_MAGNET))
            r = (f32)magnetR;
        d = g64hp_dist_xz(ent_pos(e), S.ball.pos);
        if (d >= r)
            continue;
        if (dy0 > 0.0f) {
            f32 dy = S.ball.pos.y - (e->y + FOOT);
            if (dy >= dy0 || dy <= -dy0)
                continue;
        } else if (S.ball.pos.y >= e->y + PICKUP_UP * (reach(e) > 1.0f ? 1.5f : 1.0f)) {
            continue;
        }
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    return best;
}

static void ball_frame(void) {
    s32 flags, k;
    if (S.state == BS_HELD) {
        if (S.holder < 0 || !S.ent[S.holder].kind) {
            make_loose(0.0f, 0.0f, 0.0f);
        } else {
            S.ent[S.holder].holdFrames++;
            held_place();
            return;
        }
    }
    S.flight++;
    /* A shot's first frames: an opponent who reaches the ball blocks it. */
    if (S.state == BS_FLIGHT && S.fly == FLY_SHOT && S.flight <= BLOCK_FRAMES && S.dunker == NOBODY) {
        for (k = 0; k < ENTS; k++) {
            Ent *e = &S.ent[k];
            static const f32 blockChance[4] = {0.7f, 0.5f, 0.7f, 0.85f};
            if (!e->kind || e->team == S.shotTeam || (S.blockTried & (1u << k)))
                continue;
            if (g64hp_dist_xz(ent_pos(e), S.ball.pos) < BLOCK_R * reach(e) && e->y + BLOCK_UP >= S.ball.pos.y - G64HP_BALL_R) {
                /* One try for each defender who reaches the ball. */
                S.blockTried |= 1u << k;
                if (!g64hp_rng_chance(&S.rng, blockChance[S.diff & 3]))
                    continue;
                {
                G64HPVec away = g64hp_dir_xz(g64hp_rim(g64hp_target_hoop(S.shotTeam)), S.ball.pos);
                make_loose(away.x * 3.5f, 2.0f, away.z * 3.5f);
                if (S.shooter >= 0)
                    S.ent[S.shooter].streak = 0;
                S.live = 0;
                S.lastTouch = k;
                S.counts[COUNT_BLOCKS]++;
                event(G64_HOOPS_EV_BLOCK, k, e->team, 0);
                }
                break;
            }
        }
    }
    if (S.phase == G64_HOOPS_GAMEOVER)
        return;
    flags = g64hp_ball_step(&S.ball);
    if (S.state == BS_DEAD) {
        if (--S.deadTime <= 0) {
            if (S.phase == G64_HOOPS_GAMEOVER)
                S.deadTime = 0;
            else if (S.inbound >= 0)
                inbound(S.inbound);
        }
        return;
    }
    if (flags & G64HP_MADE) {
        scored((flags & G64HP_MADE0) ? 0 : 1);
        return;
    }
    if (flags & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) {
        if (S.state == BS_FLIGHT && S.fly == FLY_SHOT) {
            S.state = BS_LOOSE;
            S.loose = 0;
        }
        /* A shot that touches the rim or the board starts a new shot clock; a pass off the board doesn't. */
        if (S.possTeam >= 0 && S.fly == FLY_SHOT && S.live) {
            S.possTeam = -1;
            S.shotClock = SHOT_CLOCK;
        }
    }
    if ((flags & G64HP_HIT_FLOOR) && S.state != BS_HELD) {
        if (S.live && S.shooter >= 0)
            S.ent[S.shooter].streak = 0;
        S.live = 0;
        if (S.state == BS_FLIGHT) {
            S.state = BS_LOOSE;
            S.loose = 0;
        }
    }
    if (S.state == BS_FLIGHT && S.fly == FLY_PASS) {
        s32 r = S.passTo, thief;
        if (r >= 0 && S.ent[r].kind) {
            Ent *e = &S.ent[r];
            if (g64hp_dist_xz(ent_pos(e), S.ball.pos) < CATCH_R * reach(e)
                && S.ball.pos.y - (e->y + FOOT) < CATCH_DY && S.ball.pos.y - (e->y + FOOT) > -CATCH_DY) {
                give_ball(r);
                held_place();
                return;
            }
        }
        thief = first_within(STEAL_PASS_R, STEAL_PASS_DY, S.ent[S.lastTouch >= 0 ? S.lastTouch : 0].team, -1,
                             (s32)MAGNET_PASS_R);
        if (thief >= 0) {
            give_ball(thief);
            held_place();
            S.counts[COUNT_STEALS]++;
            event(G64_HOOPS_EV_STEAL, thief, S.ent[thief].team, 0);
            return;
        }
        return;
    }
    if (S.state == BS_LOOSE) {
        s32 taker = first_within(PICKUP_R, 0.0f, -1, S.banTime > 0 ? S.banEnt : -1, (s32)MAGNET_PICKUP_R);
        if (taker >= 0) {
            give_ball(taker);
            held_place();
            return;
        }
        /* Never a stall: a ball nobody takes goes to the nearest of the team that didn't touch it last. */
        if (++S.loose >= STALL) {
            s32 last = S.lastTouch >= 0 && S.ent[S.lastTouch].kind ? S.ent[S.lastTouch].team : 1;
            G64HPVec pts[ENTS];
            s32 n;
            positions(pts);
            n = g64hp_nearest(S.ball.pos, pts, ENTS, team_mask(1 - last), NULL);
            if (n >= 0) {
                give_ball(n);
                held_place();
            }
        }
    }
}

/* ---- Power-ups */

static void powerups_frame(void) {
    s32 g, k, lo, hi;
    if (S.phase == G64_HOOPS_GAMEOVER)
        return;
    for (g = 0; g < GEMS; g++) {
        if (!S.gemKind[g])
            continue;
        if (--S.gemLife[g] <= 0) {
            S.gemKind[g] = 0;
            continue;
        }
        for (k = 0; k < ENTS; k++) {
            Ent *e = &S.ent[k];
            if (!e->kind || g64hp_dist_xz(ent_pos(e), V(S.gemX[g], 0.0f, S.gemZ[g])) >= GEM_TAKE)
                continue;
            if (S.gemKind[g] == G64_HOOPS_FREEZE) {
                S.freeze[1 - e->team] = FREEZE_TIME;
                e->power = G64_HOOPS_FREEZE;
                e->powerTime = FREEZE_TIME;
            } else {
                e->power = S.gemKind[g];
                e->powerTime = POWER_TIME;
            }
            S.counts[COUNT_POWERS]++;
            event(G64_HOOPS_EV_POWER, k, e->team, S.gemKind[g]);
            S.gemKind[g] = 0;
            break;
        }
    }
    if (!S.power || S.phase != G64_HOOPS_PLAY)
        return;
    if (--S.gemTimer > 0)
        return;
    S.gemTimer = g64hp_rng_range(&S.rng, 180, 280);
    for (g = 0; g < GEMS && S.gemKind[g]; g++)
        ;
    if (g == GEMS)
        return;
    /* In view: near the camera's x. */
    lo = (s32)S.camX - GEM_VIEW;
    hi = (s32)S.camX + GEM_VIEW;
    lo = lo < -280 ? -280 : lo;
    hi = hi > 280 ? 280 : hi;
    for (k = 0; k < 8; k++) {
        f32 x = (f32)g64hp_rng_range(&S.rng, lo, hi), z = (f32)g64hp_rng_range(&S.rng, 1160, 1440);
        G64HPVec at = V(x, 0.0f, z), pts[ENTS];
        f32 d;
        positions(pts);
        if (g64hp_dist_xz(at, g64hp_rim(0)) < 60.0f || g64hp_dist_xz(at, g64hp_rim(1)) < 60.0f)
            continue;
        g64hp_nearest(at, pts, ENTS, team_mask(-1), &d);
        if (d < 40.0f)
            continue;
        S.gemKind[g] = g64hp_rng_range(&S.rng, 1, 5);
        S.gemLife[g] = GEM_LIFE;
        S.gemX[g] = x;
        S.gemZ[g] = z;
        break;
    }
}

/* ---- The court's vertices */

/* The court is drawn from quads in world units times 4, with a matrix that scales by 0.25. The opaque quads come
   first, then the lines and keys, drawn as decals on the floor. The small shapes follow: a disc of 12 sides, a ring
   of 12 sides, an octahedron, a triangle and a square, in units times 100. */
#define COURT_MAX 240
#define DISC_N 12
#define SHAPE_DISC 0
#define SHAPE_RING (SHAPE_DISC + DISC_N + 1)
#define SHAPE_GEM (SHAPE_RING + 2 * DISC_N)
#define SHAPE_TRI (SHAPE_GEM + 6)
#define SHAPE_QUAD (SHAPE_TRI + 3)
#define SHAPES (SHAPE_QUAD + 4)
#define FLOOR_Y 1.0f

static void vtx(Vtx *v, f32 x, f32 y, f32 z, f32 k, u32 rgb) {
    v->v.ob[0] = (s16)(x * k + (x < 0.0f ? -0.5f : 0.5f));
    v->v.ob[1] = (s16)(y * k + (y < 0.0f ? -0.5f : 0.5f));
    v->v.ob[2] = (s16)(z * k + (z < 0.0f ? -0.5f : 0.5f));
    v->v.flag = 0;
    v->v.tc[0] = v->v.tc[1] = 0;
    v->v.cn[0] = (u8)(rgb >> 16);
    v->v.cn[1] = (u8)(rgb >> 8);
    v->v.cn[2] = (u8)rgb;
    v->v.cn[3] = 255;
}

static void quad(Vtx *v, s32 *n, const f32 *c, u32 rgb) {
    s32 j;
    if (*n >= COURT_MAX)
        return;
    for (j = 0; j < 4; j++)
        vtx(&v[*n * 4 + j], c[j * 3], c[j * 3 + 1], c[j * 3 + 2], 4.0f, rgb);
    (*n)++;
}

/* A flat quad on the floor from (x0, z0) to (x1, z1). */
static void floor_rect(Vtx *v, s32 *n, f32 x0, f32 z0, f32 x1, f32 z1, u32 rgb) {
    f32 c[12];
    c[0] = x0, c[1] = FLOOR_Y, c[2] = z0;
    c[3] = x1, c[4] = FLOOR_Y, c[5] = z0;
    c[6] = x1, c[7] = FLOOR_Y, c[8] = z1;
    c[9] = x0, c[10] = FLOOR_Y, c[11] = z1;
    quad(v, n, c, rgb);
}

/* A line on the floor from a to b, 3 wide. */
static void floor_line(Vtx *v, s32 *n, f32 ax, f32 az, f32 bx, f32 bz) {
    f32 dx = bx - ax, dz = bz - az, l = g64hp_sqrt(dx * dx + dz * dz), c[12];
    if (l < 0.01f)
        return;
    dx = dx / l * 1.5f;
    dz = dz / l * 1.5f;
    c[0] = ax + dz, c[1] = FLOOR_Y, c[2] = az - dx;
    c[3] = bx + dz, c[4] = FLOOR_Y, c[5] = bz - dx;
    c[6] = bx - dz, c[7] = FLOOR_Y, c[8] = bz + dx;
    c[9] = ax - dz, c[10] = FLOOR_Y, c[11] = az + dx;
    quad(v, n, c, 0xF4F4F0);
}

/* A box from lo to hi: its five faces but the bottom. */
static void box(Vtx *v, s32 *n, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, u32 rgb, u32 dark) {
    f32 c[12];
    c[0] = x0, c[1] = y1, c[2] = z0, c[3] = x1, c[4] = y1, c[5] = z0;
    c[6] = x1, c[7] = y1, c[8] = z1, c[9] = x0, c[10] = y1, c[11] = z1;
    quad(v, n, c, rgb);
    c[0] = x0, c[1] = y0, c[2] = z1, c[3] = x1, c[4] = y0, c[5] = z1;
    c[6] = x1, c[7] = y1, c[8] = z1, c[9] = x0, c[10] = y1, c[11] = z1;
    quad(v, n, c, rgb);
    c[0] = x0, c[1] = y0, c[2] = z0, c[3] = x1, c[4] = y0, c[5] = z0;
    c[6] = x1, c[7] = y1, c[8] = z0, c[9] = x0, c[10] = y1, c[11] = z0;
    quad(v, n, c, dark);
    c[0] = x0, c[1] = y0, c[2] = z0, c[3] = x0, c[4] = y0, c[5] = z1;
    c[6] = x0, c[7] = y1, c[8] = z1, c[9] = x0, c[10] = y1, c[11] = z0;
    quad(v, n, c, dark);
    c[0] = x1, c[1] = y0, c[2] = z0, c[3] = x1, c[4] = y0, c[5] = z1;
    c[6] = x1, c[7] = y1, c[8] = z1, c[9] = x1, c[10] = y1, c[11] = z0;
    quad(v, n, c, dark);
}

static u32 mix(u32 a, u32 b, s32 pctB) {
    u32 r = (((a >> 16) & 255) * (u32)(100 - pctB) + ((b >> 16) & 255) * (u32)pctB) / 100;
    u32 g = (((a >> 8) & 255) * (u32)(100 - pctB) + ((b >> 8) & 255) * (u32)pctB) / 100;
    u32 bl = ((a & 255) * (u32)(100 - pctB) + (b & 255) * (u32)pctB) / 100;
    return (r << 16) | (g << 8) | bl;
}

#define WOOD 0xC08850
#define WOOD2 0xB47C46
#define BORDER 0x6A4426
#define RIM 0xFF6020

static void make_court(void) {
    Vtx *v = (Vtx *)JallocAlloc(sizeof(Vtx) * (COURT_MAX * 4 + SHAPES), 1, (char *)"G64HoopsCourt");
    Vtx *sh;
    s32 n = 0, i, h;
    f32 c[12];
    if (v == NULL)
        return;
    /* The floor in planks across the court, and a darker border round it. */
    for (i = 0; i < 16; i++) {
        f32 x0 = -G64HP_COURT_X + i * 40.0f;
        floor_rect(v, &n, x0, G64HP_COURT_Z0, x0 + 40.0f, G64HP_COURT_Z1, (i & 1) ? WOOD2 : WOOD);
    }
    floor_rect(v, &n, -G64HP_COURT_X - 24.0f, G64HP_COURT_Z0 - 24.0f, G64HP_COURT_X + 24.0f, G64HP_COURT_Z0, BORDER);
    floor_rect(v, &n, -G64HP_COURT_X - 24.0f, G64HP_COURT_Z1, G64HP_COURT_X + 24.0f, G64HP_COURT_Z1 + 70.0f, BORDER);
    floor_rect(v, &n, -G64HP_COURT_X - 24.0f, G64HP_COURT_Z0, -G64HP_COURT_X, G64HP_COURT_Z1, BORDER);
    floor_rect(v, &n, G64HP_COURT_X, G64HP_COURT_Z0, G64HP_COURT_X + 24.0f, G64HP_COURT_Z1, BORDER);
    for (h = 0; h < 2; h++) {
        f32 s = h == 0 ? 1.0f : -1.0f, rx = s * G64HP_RIM_X, bx = s * G64HP_BOARD_X;
        /* The post outside the court, its arm to the board, and the board: white with an edge in the color of the
           team that attacks it. */
        box(v, &n, s * G64HP_POST_X - 4.0f, 0.0f, G64HP_RIM_Z - 4.0f, s * G64HP_POST_X + 4.0f, G64HP_POST_TOP,
            G64HP_RIM_Z + 4.0f, 0x9A9AA0, 0x6A6A70);
        box(v, &n, s < 0 ? s * G64HP_POST_X : bx + 2.0f, 76.0f, G64HP_RIM_Z - 2.0f, s < 0 ? bx - 2.0f : s * G64HP_POST_X,
            80.0f, G64HP_RIM_Z + 2.0f, 0x9A9AA0, 0x6A6A70);
        box(v, &n, s < 0 ? bx - 2.0f : bx, G64HP_BOARD_Y0, G64HP_BOARD_Z0, s < 0 ? bx : bx + 2.0f, G64HP_BOARD_Y1,
            G64HP_BOARD_Z1, 0xF8F8F8, 0xD8D8D8);
        {
            f32 fx = bx - s * 0.6f, e = 3.0f;
            f32 zs[2] = {G64HP_BOARD_Z0, G64HP_BOARD_Z1}, ys[2] = {G64HP_BOARD_Y0, G64HP_BOARD_Y1};
            for (i = 0; i < 2; i++) {
                c[0] = fx, c[1] = ys[i] - (i ? e : 0.0f), c[2] = G64HP_BOARD_Z0;
                c[3] = fx, c[4] = ys[i] - (i ? e : 0.0f), c[5] = G64HP_BOARD_Z1;
                c[6] = fx, c[7] = ys[i] + (i ? 0.0f : e), c[8] = G64HP_BOARD_Z1;
                c[9] = fx, c[10] = ys[i] + (i ? 0.0f : e), c[11] = G64HP_BOARD_Z0;
                quad(v, &n, c, teamColor[h]);
                c[0] = fx, c[1] = G64HP_BOARD_Y0, c[2] = zs[i] - (i ? e : 0.0f);
                c[3] = fx, c[4] = G64HP_BOARD_Y0, c[5] = zs[i] + (i ? 0.0f : e);
                c[6] = fx, c[7] = G64HP_BOARD_Y1, c[8] = zs[i] + (i ? 0.0f : e);
                c[9] = fx, c[10] = G64HP_BOARD_Y1, c[11] = zs[i] - (i ? e : 0.0f);
                quad(v, &n, c, teamColor[h]);
            }
            /* The small square over the rim. */
            c[0] = fx, c[1] = 58.0f, c[2] = 1290.0f, c[3] = fx, c[4] = 58.0f, c[5] = 1310.0f;
            c[6] = fx, c[7] = 60.0f, c[8] = 1310.0f, c[9] = fx, c[10] = 60.0f, c[11] = 1290.0f;
            quad(v, &n, c, 0x202020);
        }
        /* The rim: a flat ring and a band under it, and a few lines of net. */
        for (i = 0; i < 16; i++) {
            f32 a0 = 6.2831853f * (f32)i / 16.0f, a1 = 6.2831853f * (f32)(i + 1) / 16.0f;
            f32 c0 = port_cosf(a0), s0 = port_sinf(a0), c1 = port_cosf(a1), s1 = port_sinf(a1);
            f32 ri = G64HP_RIM_R - 0.5f, ro = G64HP_RIM_R + 2.5f, y = G64HP_RIM_Y;
            c[0] = rx + c0 * ri, c[1] = y, c[2] = G64HP_RIM_Z + s0 * ri;
            c[3] = rx + c1 * ri, c[4] = y, c[5] = G64HP_RIM_Z + s1 * ri;
            c[6] = rx + c1 * ro, c[7] = y, c[8] = G64HP_RIM_Z + s1 * ro;
            c[9] = rx + c0 * ro, c[10] = y, c[11] = G64HP_RIM_Z + s0 * ro;
            quad(v, &n, c, RIM);
            c[0] = rx + c0 * ro, c[1] = y - 2.0f, c[2] = G64HP_RIM_Z + s0 * ro;
            c[3] = rx + c1 * ro, c[4] = y - 2.0f, c[5] = G64HP_RIM_Z + s1 * ro;
            c[6] = rx + c1 * ro, c[7] = y, c[8] = G64HP_RIM_Z + s1 * ro;
            c[9] = rx + c0 * ro, c[10] = y, c[11] = G64HP_RIM_Z + s0 * ro;
            quad(v, &n, c, 0xC04010);
            if ((i & 1) == 0) {
                f32 ti = 0.7f;
                c[0] = rx + c0 * G64HP_RIM_R, c[1] = y, c[2] = G64HP_RIM_Z + s0 * G64HP_RIM_R;
                c[3] = rx + c0 * G64HP_RIM_R - s0 * ti, c[4] = y, c[5] = G64HP_RIM_Z + s0 * G64HP_RIM_R + c0 * ti;
                c[6] = rx + c0 * 8.0f - s0 * ti, c[7] = y - 16.0f, c[8] = G64HP_RIM_Z + s0 * 8.0f + c0 * ti;
                c[9] = rx + c0 * 8.0f, c[10] = y - 16.0f, c[11] = G64HP_RIM_Z + s0 * 8.0f;
                quad(v, &n, c, 0xF0F0F0);
            }
        }
    }
    courtOpaque = n;
    /* The keys in their team's color, toward the floor's; then the lines. */
    for (h = 0; h < 2; h++) {
        f32 s = h == 0 ? 1.0f : -1.0f, bx = s * G64HP_COURT_X, kx = s * (G64HP_COURT_X - G64HP_KEY_LEN);
        floor_rect(v, &n, s < 0 ? bx : kx, G64HP_CENTER_Z - G64HP_KEY_HALF, s < 0 ? kx : bx,
                   G64HP_CENTER_Z + G64HP_KEY_HALF, mix(teamColor[h], WOOD, 40));
    }
    floor_line(v, &n, -G64HP_COURT_X, G64HP_COURT_Z0, G64HP_COURT_X, G64HP_COURT_Z0);
    floor_line(v, &n, -G64HP_COURT_X, G64HP_COURT_Z1, G64HP_COURT_X, G64HP_COURT_Z1);
    floor_line(v, &n, -G64HP_COURT_X, G64HP_COURT_Z0, -G64HP_COURT_X, G64HP_COURT_Z1);
    floor_line(v, &n, G64HP_COURT_X, G64HP_COURT_Z0, G64HP_COURT_X, G64HP_COURT_Z1);
    floor_line(v, &n, 0.0f, G64HP_COURT_Z0, 0.0f, G64HP_COURT_Z1);
    for (i = 0; i < 16; i++) {
        f32 a0 = 6.2831853f * (f32)i / 16.0f, a1 = 6.2831853f * (f32)(i + 1) / 16.0f;
        floor_line(v, &n, port_cosf(a0) * G64HP_CIRCLE_R, G64HP_CENTER_Z + port_sinf(a0) * G64HP_CIRCLE_R,
                   port_cosf(a1) * G64HP_CIRCLE_R, G64HP_CENTER_Z + port_sinf(a1) * G64HP_CIRCLE_R);
    }
    for (h = 0; h < 2; h++) {
        f32 s = h == 0 ? 1.0f : -1.0f, bx = s * G64HP_COURT_X, kx = s * (G64HP_COURT_X - G64HP_KEY_LEN);
        f32 rx = s * G64HP_RIM_X, edge = 1.20253f; /* asin(140 / 150) */
        f32 cx = rx - s * g64hp_sqrt(G64HP_THREE_R * G64HP_THREE_R - G64HP_THREE_CORNER * G64HP_THREE_CORNER);
        floor_line(v, &n, bx, G64HP_CENTER_Z - G64HP_KEY_HALF, kx, G64HP_CENTER_Z - G64HP_KEY_HALF);
        floor_line(v, &n, bx, G64HP_CENTER_Z + G64HP_KEY_HALF, kx, G64HP_CENTER_Z + G64HP_KEY_HALF);
        floor_line(v, &n, kx, G64HP_CENTER_Z - G64HP_KEY_HALF, kx, G64HP_CENTER_Z + G64HP_KEY_HALF);
        floor_line(v, &n, bx, G64HP_CENTER_Z - G64HP_THREE_CORNER, cx, G64HP_CENTER_Z - G64HP_THREE_CORNER);
        floor_line(v, &n, bx, G64HP_CENTER_Z + G64HP_THREE_CORNER, cx, G64HP_CENTER_Z + G64HP_THREE_CORNER);
        for (i = 0; i < 12; i++) {
            f32 a0 = -edge + 2.0f * edge * (f32)i / 12.0f, a1 = -edge + 2.0f * edge * (f32)(i + 1) / 12.0f;
            floor_line(v, &n, rx - s * port_cosf(a0) * G64HP_THREE_R, G64HP_CENTER_Z + port_sinf(a0) * G64HP_THREE_R,
                       rx - s * port_cosf(a1) * G64HP_THREE_R, G64HP_CENTER_Z + port_sinf(a1) * G64HP_THREE_R);
        }
    }
    courtQuads = n;
    /* The shapes. */
    sh = &v[COURT_MAX * 4];
    vtx(&sh[SHAPE_DISC], 0.0f, 0.0f, 0.0f, 100.0f, 0xFFFFFF);
    for (i = 0; i < DISC_N; i++) {
        f32 a = 6.2831853f * (f32)i / (f32)DISC_N, cs = port_cosf(a), sn = port_sinf(a);
        vtx(&sh[SHAPE_DISC + 1 + i], cs, 0.0f, sn, 100.0f, 0xFFFFFF);
        vtx(&sh[SHAPE_RING + 2 * i], cs * 0.75f, 0.0f, sn * 0.75f, 100.0f, 0xFFFFFF);
        vtx(&sh[SHAPE_RING + 2 * i + 1], cs, 0.0f, sn, 100.0f, 0xFFFFFF);
    }
    vtx(&sh[SHAPE_GEM + 0], 0.0f, 1.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_GEM + 1], 1.0f, 0.0f, 0.0f, 100.0f, 0xC0C0C0);
    vtx(&sh[SHAPE_GEM + 2], 0.0f, 0.0f, 1.0f, 100.0f, 0xE0E0E0);
    vtx(&sh[SHAPE_GEM + 3], -1.0f, 0.0f, 0.0f, 100.0f, 0xA0A0A0);
    vtx(&sh[SHAPE_GEM + 4], 0.0f, 0.0f, -1.0f, 100.0f, 0xD0D0D0);
    vtx(&sh[SHAPE_GEM + 5], 0.0f, -1.0f, 0.0f, 100.0f, 0x707070);
    vtx(&sh[SHAPE_TRI + 0], -1.0f, 1.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_TRI + 1], 1.0f, 1.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_TRI + 2], 0.0f, -1.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_QUAD + 0], 0.0f, 0.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_QUAD + 1], 1.0f, 0.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_QUAD + 2], 1.0f, 1.0f, 0.0f, 100.0f, 0xFFFFFF);
    vtx(&sh[SHAPE_QUAD + 3], 0.0f, 1.0f, 0.0f, 100.0f, 0xFFFFFF);
    courtVtx = v;
}

/* ---- The match's frame */

/* 1 while a shot may still go in: in the air, on the rim, or in a dunk. The game clock waits for it at 0. */
static s32 shot_pending(void) {
    if (S.state == BS_FLIGHT && S.fly == FLY_SHOT)
        return 1;
    if (S.state == BS_LOOSE && S.live)
        return 1;
    return S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].dunk;
}

static void clock_out(void) {
    if (S.score[0] == S.score[1]) {
        S.overtime = 1;
        S.clock = OVERTIME;
        event(G64_HOOPS_EV_OVERTIME, -1, -1, 0);
    } else {
        s32 winner = S.score[1] > S.score[0], i;
        S.phase = G64_HOOPS_GAMEOVER;
        S.phaseTimer = GAMEOVER_TIME;
        S.winner = winner;
        dead_ball(GAMEOVER_TIME, -1);
        /* The ball lies still on the floor. The power-ups go, and every power ends. */
        S.ball.pos.y = G64HP_BALL_R;
        S.ball.vel = V(0.0f, 0.0f, 0.0f);
        for (i = 0; i < GEMS; i++)
            S.gemKind[i] = 0;
        S.freeze[0] = S.freeze[1] = 0;
        for (i = 0; i < ENTS; i++) {
            S.ent[i].power = S.ent[i].powerTime = S.ent[i].fireTime = 0;
            S.ent[i].meterOn = 0;
        }
        event(G64_HOOPS_EV_GAMEOVER, -1, winner, winner);
    }
}

/* Gives up the bots' actors and the match ball's actor. */
static void free_actors(void) {
    s32 k;
    for (k = 0; k < 2 * BOTS_TEAM; k++) {
        if (botActor[k] != NULL) {
            SubActor(botActor[k]);
            JallocFree(&botActor[k]);
        }
        if (botAnim[k] != NULL)
            JallocFree(&botAnim[k]);
    }
    if (ballActor != NULL) {
        SubActor(ballActor);
        JallocFree(&ballActor);
    }
}

/* A script stopped the match in the level: the level is given back as it was. The bots and the match ball go, every
   player's ball comes back beside the glove, and the view's values are the level's again. */
static void stop_match(void) {
    s32 i;
    free_actors();
    G64UnparkAllBalls();
    if (S.viewSaved) {
        farPlaneDist = (s16)S.savedFar;
        fieldOfView = (s16)S.savedFov;
        fieldOfViewAim = (s16)S.savedFovAim;
        MAX_SFX_DIST = S.savedSfx;
        S.viewSaved = 0;
    }
    S.started = 0;
    S.phase = G64_HOOPS_OFF;
    S.state = BS_DEAD;
    S.holder = NOBODY;
    for (i = 0; i < ENTS; i++)
        S.ent[i].kind = 0;
    for (i = 0; i < HUMANS; i++)
        S.outButtons[i] = S.outX[i] = S.outY[i] = 0;
}

static void step(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    s32 i, rosterWas;
    /* The view: far enough for the side camera, sound heard across the court, the normal field of view. The level's
       values are kept for a stop. */
    if (!S.viewSaved) {
        S.viewSaved = 1;
        S.savedFar = farPlaneDist;
        S.savedFov = fieldOfView;
        S.savedFovAim = fieldOfViewAim;
        S.savedSfx = MAX_SFX_DIST;
    }
    if (farPlaneDist < 2500)
        farPlaneDist = 2500;
    if (MAX_SFX_DIST < 1400)
        MAX_SFX_DIST = 1400;
    fieldOfView = 45;
    fieldOfViewAim = 45;
    G64ParkAllBalls();
    if (courtVtx == NULL)
        make_court();
    start_match();
    if (S.phase == G64_HOOPS_OFF) {
        /* The level's first game: the tip-off waits for the level's entry. */
        new_game();
        S.phaseTimer += FIRST_TIP_WAIT;
    }
    if (S.phase == G64_HOOPS_TIPOFF) {
        /* Before the ball goes up the settings may still change. */
        S.size = S.wantSize;
        S.minutes = S.wantMinutes;
        S.diff = S.wantDiff;
        S.power = S.wantPower;
        S.clock = S.minutes * 1200;
    }
    S.frame++;
    rosterWas = S.roster;
    roster();
    if (S.roster != rosterWas || S.frame % 40 == 0)
        assign_men();
    for (i = 0; i < ENTS; i++) {
        Ent *e = &S.ent[i];
        if (!e->kind)
            continue;
        if (e->stealCd > 0)
            e->stealCd--;
        if (e->shoveCd > 0)
            e->shoveCd--;
        if (e->passCd > 0)
            e->passCd--;
        if (e->called > 0)
            e->called--;
        if (e->flash > 0)
            e->flash--;
        if (e->forceA > 0)
            e->forceA--;
        if (e->powerTime > 0 && --e->powerTime == 0)
            e->power = 0;
        if (e->fireTime > 0)
            e->fireTime--;
        if (--e->cutTime <= 0)
            e->cutTime = 25 + g64hp_rng_range(&S.rng, 60, 100);
    }
    for (i = 0; i < 2; i++)
        if (S.freeze[i] > 0)
            S.freeze[i]--;
    if (S.banTime > 0)
        S.banTime--;
    /* Before the ball goes up the players stand on their spots. */
    if (S.phase == G64_HOOPS_TIPOFF && S.state == BS_DEAD) {
        s32 n[2] = {0, 0};
        for (i = 0; i < ENTS; i++) {
            Ent *e = &S.ent[i];
            f32 x, z;
            if (!e->kind)
                continue;
            formation(e->team, n[e->team]++, &x, &z);
            if (e->kind == 1) {
                place_ent(i, x, z);
                e->fx = e->team == 0 ? 1.0f : -1.0f;
                e->fz = 0.0f;
            }
        }
    }
    /* The phase. */
    if (S.phase == G64_HOOPS_TIPOFF && S.state == BS_DEAD) {
        if (--S.phaseTimer <= 0) {
            S.ball.pos = V(0.0f, 40.0f, G64HP_CENTER_Z);
            make_loose(0.0f, 9.0f, 0.0f);
            S.lastTouch = NOBODY;
        }
    } else if (S.phase == G64_HOOPS_GAMEOVER) {
        if (--S.phaseTimer <= 0) {
            new_game();
        } else if (S.phaseTimer % CHEER_EVERY == 0) {
            /* The winners jump. */
            for (i = 0; i < ENTS; i++) {
                Ent *e = &S.ent[i];
                if (!e->kind || e->team != S.winner)
                    continue;
                if (is_bot(i))
                    bot_jump(e, botJump[S.diff & 3]);
                else
                    e->forceA = 3;
            }
        }
    }
    /* Players, then bots, then the ball. */
    for (i = 0; i < HUMANS; i++) {
        if (S.ent[i].kind != 1) {
            S.outX[i] = S.outY[i] = 0;
            continue;
        }
        if (i < players)
            human_frame(i, buttons[i], stickX[i], stickY[i]);
        if (S.ent[i].dunk && S.state == BS_HELD && S.holder == i)
            dunk_step(i, S.ent[i].lastY);
        else if (S.ent[i].dunk && (S.state != BS_HELD || S.holder != i))
            S.ent[i].dunk = 0;
    }
    for (i = BOT0; i < ENTS; i++)
        if (S.ent[i].kind)
            bot_frame(i);
    separate();
    ball_frame();
    powerups_frame();
    /* The clocks: the game clock runs while the ball is live; the shot clock while a team has the ball. At 0 the game
       clock waits for a shot on its way: it counts when it goes in. */
    if (S.phase == G64_HOOPS_PLAY && S.state != BS_DEAD) {
        if (S.clock > 0)
            S.clock--;
        if (S.clock == 0 && !shot_pending())
            clock_out();
        if (S.phase == G64_HOOPS_PLAY && S.possTeam >= 0 && !(S.state == BS_FLIGHT && S.fly == FLY_SHOT)) {
            if (--S.shotClock <= 0) {
                s32 team = 1 - S.possTeam;
                event(G64_HOOPS_EV_SHOTCLOCK, -1, S.possTeam, 0);
                S.ball.pos = V(S.ball.pos.x, S.ball.pos.y > G64HP_BALL_R ? S.ball.pos.y : G64HP_BALL_R,
                               S.ball.pos.z);
                S.possTeam = -1;
                S.shotClock = SHOT_CLOCK;
                S.phase = G64_HOOPS_SCORED;
                dead_ball(20, team);
            }
        }
    }
    /* The shared camera follows the ball, a little ahead of the team that has it. */
    {
        s32 who = S.state == BS_HELD ? S.holder : S.state == BS_FLIGHT && S.fly == FLY_PASS ? S.lastTouch : NOBODY;
        f32 ahead = 0.0f;
        f32 to;
        if (who >= 0 && S.ent[who].kind)
            ahead = sign(g64hp_rim(g64hp_target_hoop(S.ent[who].team)).x) * 50.0f;
        /* After a game: the middle of the court. */
        to = S.phase == G64_HOOPS_GAMEOVER ? 0.0f : g64hp_clampf(S.ball.pos.x + ahead, -200.0f, 200.0f);
        S.camX += (to - S.camX) * (S.phase == G64_HOOPS_GAMEOVER ? 0.08f : 0.15f);
    }
    /* What the game gets of each player: the stick, and A (the player's, or the mode's for a jump). */
    for (i = 0; i < HUMANS; i++) {
        u32 b = i < players ? buttons[i] : 0;
        S.outButtons[i] = (b & B_A) | (S.ent[i].forceA > 0 ? B_A : 0);
        if (S.ent[i].kind != 1)
            player_stick(b, i < players ? stickX[i] : 0, i < players ? stickY[i] : 0, &S.outX[i], &S.outY[i]);
        S.prevButtons[i] = b;
    }
}

u32 G64HoopsInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    if (!running()) {
        /* Off in the level where it ran: once, the level comes back. */
        if (S.started && !S.on && gameInfo.level == SPACEBOSS1)
            stop_match();
        return 0;
    }
    step(buttons, stickX, stickY, players);
    return 1;
}

void G64HoopsGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY) {
    if (player < 0 || player >= HUMANS)
        return;
    *buttons = (u16)S.outButtons[player];
    *stickX = (s8)S.outX[player];
    *stickY = (s8)S.outY[player];
}

/* ---- The camera */

/* After MoveCam, for each player's camera: the side view, the same for everyone. */
void G64HoopsCamera(void) {
    if (!G64HoopsRunning())
        return;
    cameraInfo.actor.pos.x = S.camX;
    /* The camera looks at y 35, above the floor, from 390 in front of the court's middle. The stands' billboards show
       whole (g64arena.c), and the near sideline lies at about row 216 of 240, above the Bar scorebug
       (g64hoopshud.c). */
    cameraInfo.actor.pos.y = 35.0f;
    cameraInfo.actor.pos.z = G64HP_CENTER_Z + 20.0f;
    camera.pos.x = S.camX;
    camera.pos.y = 200.0f;
    camera.pos.z = G64HP_CENTER_Z + 390.0f;
    camera.vel.x = camera.vel.y = camera.vel.z = 0.0f;
    CalcCameraRot();
}

/* ---- The actors: bots and the match ball */

#define ACTOR_LINKS 0x18
#define ACTOR_CLEAR (8 | 0x400 | 0x800 | 0x100)

static Actor *model_glove(void) {
    s32 p;
    for (p = 0; p < HUMANS; p++) {
        Actor *g = G64PlayerGlove(p);
        if (g != NULL)
            return g;
    }
    return NULL;
}

static Actor *new_actor(const Actor *from) {
    Actor *a = (Actor *)JallocAlloc(sizeof(Actor), 1, (char *)"G64Hoops");
    if (a == NULL)
        return NULL;
    memcpy((u8 *)a + ACTOR_LINKS, (const u8 *)from + ACTOR_LINKS, sizeof(Actor) - ACTOR_LINKS);
    a->flags = (a->flags | 4) & ~ACTOR_CLEAR;
    a->link = NULL;
    AddActor(a);
    /* At the back of the list, as a clone (g64mods.c): the outro takes the first actor. */
    if (a->next && a->prev == &actorList.head) {
        a->prev->next = a->next;
        a->next->prev = a->prev;
        a->next = &actorList.head;
        a->prev = actorList.head.prev;
        actorList.head.prev->next = a;
        actorList.head.prev = a;
    }
    return a;
}

static void play_anim(AnimState *an, s32 which) {
    s32 i;
    if (which >= an->numAnims || an->current == which)
        return;
    an->current = (s16)which;
    an->time = an->anims[which].start;
    an->loop = 1;
    an->speed = 1.0f;
    an->finishedAnim = 0;
    an->queueLen = 0;
    for (i = 0; i < 5; i++)
        an->queue[i] = -1;
}

static void turn_actor(Actor *a, f32 rx, f32 ry) {
    Vec3 rot;
    rot.x = rx;
    rot.y = ry;
    rot.z = 0.0f;
    a->rot = rot;
    a->rotAim = rot;
    GetQuaternionFromXYZRot(&a->rotQuat, &rot);
}

void G64HoopsProxies(void) {
    s32 k;
    Actor *g;
    if (!G64HoopsRunning())
        return;
    g = model_glove();
    if (g == NULL)
        return;
    for (k = 0; k < 2 * BOTS_TEAM; k++) {
        Ent *e = &S.ent[BOT0 + k];
        Actor *a;
        AnimState *an;
        f32 size;
        if (!e->kind) {
            if (botActor[k] != NULL)
                ZERO_VECTOR(&((Actor *)botActor[k])->scale);
            continue;
        }
        if (botActor[k] == NULL) {
            botActor[k] = new_actor(g);
            if (botActor[k] == NULL)
                continue;
        }
        if (botAnim[k] == NULL && g->anim != NULL) {
            botAnim[k] = (AnimState *)JallocAlloc(sizeof(AnimState), 1, (char *)"G64HoopsAnim");
            if (botAnim[k] != NULL) {
                an = botAnim[k];
                *an = *(AnimState *)g->anim;
                an->current = -1;
                play_anim(an, HANDANIM_STAND);
            }
        }
        a = botActor[k];
        memcpy((u8 *)a + ACTOR_LINKS, (const u8 *)g + ACTOR_LINKS, sizeof(Actor) - ACTOR_LINKS);
        a->flags = (g->flags | 4) & ~ACTOR_CLEAR;
        a->link = NULL;
        size = has_power(e, G64_HOOPS_BIG) ? 1.5f : 1.0f;
        a->pos.x = e->x;
        a->pos.y = e->y + FOOT * size * VIEW_SIZE;
        a->pos.z = e->z;
        a->prevPos = a->pos;
        a->vel.x = a->vel.y = a->vel.z = 0.0f;
        turn_actor(a, 0.0f, atan2(e->fx, e->fz));
        a->scale.x = a->scale.y = a->scale.z = GLOVE_SCALE * size;
        a->alpha = 255;
        an = botAnim[k];
        if (an != NULL && g->anim != NULL) {
            an->anims = ((AnimState *)g->anim)->anims;
            an->numAnims = ((AnimState *)g->anim)->numAnims;
            /* Standing, never the idle that lies down. */
            play_anim(an, e->inAir ? HANDANIM_JUMP
                                   : e->vx * e->vx + e->vz * e->vz > 1.0f ? HANDANIM_RUN : HANDANIM_STAND);
            a->anim = an;
        } else {
            a->anim = NULL;
        }
    }
    if (ballActor == NULL) {
        ballActor = new_actor(&ball);
        if (ballActor != NULL) {
            Actor *b = ballActor;
            b->alpha = 255;
            if (b->scale.x <= 0.0f)
                b->scale.x = b->scale.y = b->scale.z = 1.0f;
        }
    }
    if (ballActor != NULL) {
        Actor *b = ballActor;
        b->flags = (b->flags | 4) & ~ACTOR_CLEAR;
        b->link = NULL;
        b->pos.x = S.ball.pos.x;
        b->pos.y = S.ball.pos.y;
        b->pos.z = S.ball.pos.z;
        b->prevPos = b->pos;
        b->vel.x = b->vel.y = b->vel.z = 0.0f;
        turn_actor(b, (f32)(S.frame % 63) * 0.1f, (f32)(S.frame % 31) * 0.2f);
    }
}

/* ---- Tints, models and sizes */

/* A glove keeps its team's color. A frozen team's gloves flash toward white; a power-up shows on the floor
   (G64HoopsDraw). */
static u32 ent_tint(const Ent *e) {
    u32 c = teamColor[e->team & 1];
    if (S.freeze[e->team & 1] > 0 && (S.frame / 4) % 2)
        c = mix(c, 0xFFFFFF, 50);
    return c;
}

/* The power-up an entity shows: its kind, FIRE for a hot streak, or 0. */
static s32 shown_power(const Ent *e) {
    if (e->powerTime > 0 && e->power > 0 && e->power <= 5)
        return e->power;
    return e->fireTime > 0 ? G64_HOOPS_FIRE : 0;
}

u32 G64HoopsTint(Actor *a) {
    s32 k, p, isBall;
    if (a == NULL || !G64HoopsRunning())
        return 0;
    if (ballActor != NULL && a == ballActor)
        return 0xFF7010;
    for (k = 0; k < 2 * BOTS_TEAM; k++)
        if (botActor[k] != NULL && a == botActor[k])
            return S.ent[BOT0 + k].kind ? ent_tint(&S.ent[BOT0 + k]) : 0;
    p = G64ActorOwner(a, &isBall);
    if (p >= 0 && p < HUMANS && !isBall && S.ent[p].kind == 1)
        return ent_tint(&S.ent[p]);
    return 0;
}

Object *G64HoopsModel(Actor *a, f32 *time, f32 *size) {
    s32 isBall;
    if (a == NULL || !G64HoopsRunning() || a->inst == NULL || a->inst->obj == NULL)
        return NULL;
    if (G64ActorOwner(a, &isBall) < 0 || !isBall)
        return NULL;
    *time = 0.0f;
    *size = 0.001f;
    return a->inst->obj;
}

f32 G64HoopsSize(Actor *a) {
    s32 p, isBall;
    if (a == NULL || !G64HoopsRunning())
        return 1.0f;
    p = G64ActorOwner(a, &isBall);
    if (p >= 0 && p < HUMANS && !isBall && S.ent[p].kind == 1)
        return has_power(&S.ent[p], G64_HOOPS_BIG) ? 1.5f * VIEW_SIZE : VIEW_SIZE;
    return 1.0f;
}

s32 G64HoopsActor(Actor *a) {
    s32 k;
    if (a == NULL || !G64HoopsRunning())
        return 0;
    if (ballActor != NULL && a == ballActor)
        return 1;
    for (k = 0; k < 2 * BOTS_TEAM; k++)
        if (botActor[k] != NULL && a == botActor[k])
            return 1;
    return 0;
}

/* ---- The drawing */

#define DECAL(c) (GBI_RM_Z_CMP | GBI_RM_CVG_FULL | GBI_RM_ALPHA_CVG | 0xC00 | GBI_BLEND_OPA(c))

/* The render state: opaque or a decal on the floor; colors from the vertices alone, or times a primitive color. A
   decal of 2 draws over everything, without the depth test. */
static void draw_mode(s32 decal, s32 prim) {
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING | G_TEXTURE_GEN | G_CULL_BOTH | G_FOG | G_ZBUFFER);
    if (decal == 2) {
        gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH);
        gDPSetRenderMode(glistp++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
        gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE);
        return;
    }
    gSPSetGeometryMode(glistp++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | (fog.on ? G_FOG : 0));
    if (fog.on) {
        gDPSetRenderMode(glistp++, G_RM_FOG_SHADE_A, decal ? DECAL(2) : G_RM_ZB_OPA_SURF2);
        if (prim) {
            gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        } else {
            gDPSetCombineLERP(glistp++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        }
    } else {
        gDPSetRenderMode(glistp++, decal ? DECAL(1) : G_RM_ZB_OPA_SURF, decal ? DECAL(2) : G_RM_ZB_OPA_SURF2);
        if (prim) {
            gDPSetCombineLERP(glistp++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, SHADE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0,
                              SHADE);
        } else {
            gDPSetCombineLERP(glistp++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
        }
    }
}

static void prim(u32 rgb) {
    gDPSetPrimColor(glistp++, 0, 0, (u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb, 255);
}

/* A matrix that scales by (sx, sy, sz), turns by yaw about y, and moves to (x, y, z). */
static void push_matrix(f32 x, f32 y, f32 z, f32 sx, f32 sy, f32 sz, f32 yaw) {
    Matrix m;
    Mtx *mtx;
    f32 c = 1.0f, s = 0.0f;
    if (yaw != 0.0f) {
        c = port_cosf(yaw);
        s = port_sinf(yaw);
    }
    m.m[0][0] = c * sx, m.m[0][1] = 0.0f, m.m[0][2] = -s * sx, m.m[0][3] = 0.0f;
    m.m[1][0] = 0.0f, m.m[1][1] = sy, m.m[1][2] = 0.0f, m.m[1][3] = 0.0f;
    m.m[2][0] = s * sz, m.m[2][1] = 0.0f, m.m[2][2] = c * sz, m.m[2][3] = 0.0f;
    m.m[3][0] = x, m.m[3][1] = y, m.m[3][2] = z, m.m[3][3] = 1.0f;
    mtx = NextObjectMtx();
    guMtxF2L(m.m, mtx);
    gSPMatrix(glistp++, OS_K0_TO_PHYSICAL(mtx), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
}

static void pop_matrix(void) {
    gSPPopMatrix(glistp++, G_MTX_MODELVIEW);
}

/* Quads from..to of the court, 4 at a time. */
static void draw_quads(Vtx *v, s32 from, s32 to) {
    s32 q, j;
    for (q = from; q < to; q += 4) {
        s32 n = to - q < 4 ? to - q : 4;
        gSPVertex(glistp++, &v[q * 4], n * 4, 0);
        for (j = 0; j < n; j++)
            gSP2Triangles(glistp++, j * 4, j * 4 + 1, j * 4 + 2, 0, j * 4, j * 4 + 2, j * 4 + 3, 0);
    }
}

static void disc(Vtx *sh, f32 x, f32 z, f32 r, u32 rgb) {
    s32 j;
    prim(rgb);
    push_matrix(x, FLOOR_Y, z, r / 100.0f, 1.0f, r / 100.0f, 0.0f);
    gSPVertex(glistp++, &sh[SHAPE_DISC], DISC_N + 1, 0);
    for (j = 0; j < DISC_N; j += 2)
        gSP2Triangles(glistp++, 0, 1 + j, 1 + (j + 1) % DISC_N, 0, 0, 1 + (j + 1) % DISC_N, 1 + (j + 2) % DISC_N, 0);
    pop_matrix();
}

static void ring(Vtx *sh, f32 x, f32 z, f32 r, u32 rgb) {
    s32 j;
    prim(rgb);
    push_matrix(x, FLOOR_Y, z, r / 100.0f, 1.0f, r / 100.0f, 0.0f);
    gSPVertex(glistp++, &sh[SHAPE_RING], 2 * DISC_N, 0);
    for (j = 0; j < DISC_N; j++) {
        s32 a = 2 * j, b = 2 * ((j + 1) % DISC_N);
        gSP2Triangles(glistp++, a, a + 1, b + 1, 0, a, b + 1, b, 0);
    }
    pop_matrix();
}

static void flat_quad(Vtx *sh, f32 x, f32 y, f32 z, f32 w, f32 h, u32 rgb) {
    prim(rgb);
    push_matrix(x, y, z, w / 100.0f, h / 100.0f, 1.0f, 0.0f);
    gSPVertex(glistp++, &sh[SHAPE_QUAD], 4, 0);
    gSP2Triangles(glistp++, 0, 1, 2, 0, 0, 2, 3, 0);
    pop_matrix();
}

static void triangle(Vtx *sh, f32 x, f32 y, f32 z, f32 r, u32 rgb) {
    prim(rgb);
    push_matrix(x, y, z, r / 100.0f, r / 100.0f, 1.0f, 0.0f);
    gSPVertex(glistp++, &sh[SHAPE_TRI], 3, 0);
    gSP1Triangle(glistp++, 0, 1, 2, 0);
    pop_matrix();
}

static void gem(Vtx *sh, f32 x, f32 y, f32 z, f32 r, f32 yaw, u32 rgb) {
    prim(rgb);
    push_matrix(x, y, z, r / 100.0f, r * 1.4f / 100.0f, r / 100.0f, yaw);
    gSPVertex(glistp++, &sh[SHAPE_GEM], 6, 0);
    gSP2Triangles(glistp++, 0, 1, 2, 0, 0, 2, 3, 0);
    gSP2Triangles(glistp++, 0, 3, 4, 0, 0, 4, 1, 0);
    gSP2Triangles(glistp++, 5, 2, 1, 0, 5, 3, 2, 0);
    gSP2Triangles(glistp++, 5, 4, 3, 0, 5, 1, 4, 0);
    pop_matrix();
}

/* The height of an entity's mark: over the glove, higher over a player who holds the ball. */
static f32 mark_top(s32 i) {
    const Ent *e = &S.ent[i];
    f32 big = has_power(e, G64_HOOPS_BIG) ? 15.0f : 0.0f;
    if (S.state == BS_HELD && S.holder == i)
        return e->y + FOOT + 55.0f + big;
    return e->y + FOOT + 30.0f + big;
}

void G64HoopsDraw(void) {
    Vtx *v, *sh;
    s32 i, viewer, isBall;
    if (!G64HoopsRunning() || courtVtx == NULL)
        return;
    v = courtVtx;
    sh = &v[COURT_MAX * 4];
    viewer = G64ActorOwner(&hand, &isBall);
    /* The court. */
    draw_mode(0, 0);
    push_matrix(0.0f, 0.0f, 0.0f, 0.25f, 0.25f, 0.25f, 0.0f);
    draw_quads(v, 0, courtOpaque);
    draw_mode(1, 0);
    draw_quads(v, courtOpaque, courtQuads);
    pop_matrix();
    /* The arena around the court: one call, built only in a view draw (g64arena.c). It follows a pop: the matrix
       before it is then not keyed by the call's address, which changes from view to view (gfx_interp.c). */
    {
        G64ArenaMatch m;
        m.frame = S.frame;
        m.phase = S.phase;
        m.score[0] = S.score[0];
        m.score[1] = S.score[1];
        m.evKind = S.evKind;
        m.evTeam = S.evTeam;
        m.evFrame = S.evFrame;
        G64ArenaCall(&m);
    }
    /* On the floor: the ring under the ball's holder, the power-ups' rings and the shadows. */
    draw_mode(1, 1);
    if (S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].kind)
        ring(sh, S.ent[S.holder].x, S.ent[S.holder].z, 16.0f, teamColor[S.ent[S.holder].team & 1]);
    for (i = 0; i < ENTS; i++) {
        s32 k = S.ent[i].kind ? shown_power(&S.ent[i]) : 0;
        /* FIRE pulses orange and white: its orange is near RED's. */
        if (k == G64_HOOPS_FIRE)
            ring(sh, S.ent[i].x, S.ent[i].z, 12.0f, (S.frame / 4) % 2 ? powerColor[k] : 0xFFFFFF);
        else if (k)
            ring(sh, S.ent[i].x, S.ent[i].z, 12.0f, (S.frame / 8) % 2 ? powerColor[k] : mix(powerColor[k], WOOD, 40));
    }
    for (i = BOT0; i < ENTS; i++)
        if (S.ent[i].kind)
            disc(sh, S.ent[i].x, S.ent[i].z, 10.0f - S.ent[i].y * 0.05f, 0x2A2018);
    if (S.ball.pos.y < 200.0f)
        disc(sh, S.ball.pos.x, S.ball.pos.z, 8.0f - S.ball.pos.y * 0.03f, 0x2A2018);
    for (i = 0; i < GEMS; i++)
        if (S.gemKind[i]) {
            ring(sh, S.gemX[i], S.gemZ[i], 14.0f, powerColor[S.gemKind[i]]);
            disc(sh, S.gemX[i], S.gemZ[i], 8.0f, 0x2A2018);
        }
    /* The power-ups, the players' marks and the power-up each entity has. */
    draw_mode(0, 1);
    for (i = 0; i < GEMS; i++)
        if (S.gemKind[i]) {
            f32 t = (f32)(S.frame % 126) * 0.05f;
            gem(sh, S.gemX[i], 22.0f + port_sinf(t * 2.0f) * 3.0f, S.gemZ[i], 10.0f, t * 3.0f,
                powerColor[S.gemKind[i]]);
        }
    for (i = 0; i < ENTS; i++) {
        Ent *e = &S.ent[i];
        f32 top = mark_top(i);
        s32 k;
        if (!e->kind)
            continue;
        if (e->kind == 1 && i != viewer)
            triangle(sh, e->x, top, e->z, 5.0f, teamColor[e->team & 1]);
        k = shown_power(e);
        if (k)
            gem(sh, e->x + (e->kind == 1 ? 9.0f : 0.0f), top + (e->kind == 1 ? 0.0f : 4.0f), e->z, 4.0f,
                (f32)(S.frame % 126) * 0.15f, powerColor[k]);
    }
    /* Over everything: this player's mark and turbo, and the shot meters. */
    draw_mode(2, 1);
    if (viewer >= 0 && viewer < HUMANS && S.ent[viewer].kind == 1) {
        Ent *e = &S.ent[viewer];
        f32 top = mark_top(viewer);
        triangle(sh, e->x, top + 1.0f, e->z - 0.5f, 9.0f, 0xFFFFFF);
        triangle(sh, e->x, top + 1.0f, e->z, 6.5f, teamColor[e->team & 1]);
        flat_quad(sh, e->x - 7.0f, top - 13.0f, e->z, 14.0f, 4.0f, 0x202020);
        flat_quad(sh, e->x - 6.0f, top - 12.0f, e->z + 0.1f, 12.0f, 2.0f, 0x606060);
        if (e->turbo > 0.0f)
            flat_quad(sh, e->x - 6.0f, top - 12.0f, e->z + 0.2f, 12.0f * e->turbo / TURBO_MAX, 2.0f,
                      e->turboOut ? 0xA0A0A0 : 0xFFFFFF);
    }
    for (i = 0; i < ENTS; i++) {
        Ent *e = &S.ent[i];
        f32 m, x = e->x + 14.0f, y = e->y + 14.0f, z = e->z + 6.0f;
        u32 c;
        if (!e->kind || !(e->meterOn || e->flash))
            continue;
        m = e->meterOn ? (f32)(e->meter > 16 ? 16 : e->meter) / 16.0f : 1.0f;
        c = e->flash ? (e->flashGood ? 0xFFFFFF : 0x808080)
                     : e->meter >= 6 && e->meter <= 9 ? 0x40FF40 : 0xFFD020;
        flat_quad(sh, x - 1.0f, y - 1.0f, z, 8.0f, 42.0f, 0x202020);
        /* The perfect release: meter 6 to 9 of 16. */
        flat_quad(sh, x - 1.0f, y + 40.0f * 6.0f / 16.0f, z + 0.1f, 8.0f, 40.0f * 4.0f / 16.0f, 0xF0F0F0);
        flat_quad(sh, x, y, z + 0.2f, 6.0f, 40.0f * m, c);
    }
    gDPPipeSync(glistp++);
}

/* ---- The level's end, and the hash */

void G64HoopsFree(void) {
    free_actors();
    /* The next level sets its own view. */
    S.viewSaved = 0;
    if (courtVtx != NULL)
        JallocFree(&courtVtx);
    /* The next level starts a new match: the settings stay. */
    if (S.started) {
        s32 i;
        S.started = 0;
        S.phase = G64_HOOPS_OFF;
        for (i = 0; i < ENTS; i++)
            S.ent[i].kind = 0;
    }
}

/* The scorebug (g64hoopshud.c): PrintOverlays (overlay.c) calls this in every step. It draws only in a view draw:
   this machine's scorebug, or with the scorebug off the plates under the board and the legend. It returns 1 when it
   drew. It only reads the match. */
s32 G64HoopsHud(void) {
    G64HudMatch m;
    s32 i, t, n[2] = {0, 0};
    if (!g64ViewDraw || !G64HoopsRunning())
        return 0;
    if (!G64HudOn())
        return G64HudPlates();
    m.frame = S.frame;
    m.phase = S.phase;
    m.overtime = S.overtime;
    m.clock = S.clock;
    m.shotClock = S.shotClock;
    m.score[0] = S.score[0];
    m.score[1] = S.score[1];
    m.holder = S.state == BS_HELD && (S.heldTeam == 0 || S.heldTeam == 1) ? S.heldTeam : -1;
    for (t = 0; t < 2; t++)
        for (i = 0; i < 4; i++)
            m.power[t][i] = 0;
    for (i = 0; i < ENTS; i++) {
        const Ent *e = &S.ent[i];
        if (e->kind && (e->team == 0 || e->team == 1) && n[e->team] < 4 && shown_power(e))
            m.power[e->team][n[e->team]++] = shown_power(e);
    }
    m.evKind = S.evKind;
    m.evPlayer = S.evPlayer;
    m.evTeam = S.evTeam;
    m.evValue = S.evValue;
    m.evFrame = S.evFrame;
    m.winner = S.winner;
    m.color[0] = teamColor[0];
    m.color[1] = teamColor[1];
    for (i = 0; i < 6; i++)
        m.powerColor[i] = powerColor[i];
    G64HudDraw(&m);
    return 1;
}

u32 G64HoopsHash(void) {
    u32 h = 2166136261u, w;
    const u8 *p = (const u8 *)&S;
    size_t i;
    if (!S.used)
        return 0;
    for (i = 0; i + 4 <= sizeof S; i += 4) {
        memcpy(&w, p + i, 4);
        h = (h ^ w) * 16777619u;
    }
    return h ? h : 1;
}

PORT_C_END
