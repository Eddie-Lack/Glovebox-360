/* g64coopdx: the basketball mode (g64hoops.h). Two teams, RED and BLUE, play three against three on the canvas (level
   38 without its boss). Players and bots fill the teams. The players' own balls are parked out of the game; one match
   ball is the module's own. A side camera follows the ball; each player's own keeps their glove in view too.

   The match runs once a frame before the game's frame, from the online game's input (G64HoopsInput, called by
   src/rollback/engine_game.c). It reads each player's controller, moves the bots and the ball, and gives the game
   only the stick and A of each player. The physics and the geometry are pure functions (g64hoopsphys.h).

   Everything here is game state, the same on every machine. The state is one block of 4-byte numbers (no padding)
   among the game's variables, in a savestate; G64HoopsHash hashes it word by word. The court's vertices, the bots'
   actors and the match ball's actor are on the game's heap. A draw only reads. */
#include <stddef.h>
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
/* The hoops' heights in the physics follow the variant: its row's rise (hoopsTune below). */
static f32 hoops_rise(void);
#define G64HP_RISE hoops_rise()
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

/* Entities: players 0 to 15 by number, then bots: team t's bot k is BOT0 + t * BOTS_TEAM + k for k 0 to 3. A team's
   fifth bot (k 4, in 5 on 5) comes after them all: FIFTH0 + t. bot_ent gives each. OLD_ENTS is the count before 5 on
   5: G64HoopsHash leaves the fifth bots out while they are all 0. */
#define HUMANS 16
#define BOTS_TEAM 4
#define BOTS_MAX 5
#define BOT0 HUMANS
#define OLD_ENTS (HUMANS + 2 * BOTS_TEAM)
#define FIFTH0 OLD_ENTS
#define ENTS (OLD_ENTS + 2)
#define BOTS (ENTS - BOT0)
#define SIZE_MAX_TEAM 5
#define FIVE_STEAL 0.6f /* the arcade's bots' steal chance in 5 on 5, times the tuning's */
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
#define B_CU 0x0008
#define B_CD 0x0004
#define B_CL 0x0002
#define B_CR 0x0001

/* A glove's middle is FOOT above its feet (hand.c). Its top is TOP above them. The ball is held the tuning's holdY above
   the feet, over the glove. */
#define FOOT 13.0f
#define TOP 26.0f
#define GLOVE_SCALE 0.058f
#define VIEW_SIZE 1.16f /* gloves are drawn this much larger than the game's: GLOVE_SCALE over the game's 0.05 */

/* Rules and reaches (section 5 to 10 of the design). */
#define TIPOFF_TIME 30
#define GAMEOVER_TIME 200
#define FIRST_TIP_WAIT 45 /* the level's first tip-off waits this much longer: the level's entry */
#define CHEER_EVERY 20    /* the winners jump this often after a game */
#define CATCH_R 20.0f
#define STEAL_PASS_R 13.0f
#define STEAL_PASS_DY 22.0f
#define MAGNET_PASS_R 30.0f
#define PICKUP_R 16.0f
#define MAGNET_PICKUP_R 40.0f
#define STEAL_R 20.0f
#define PLAYER_STEAL_R 26.0f
#define SHOVE_R 26.0f
#define BLOCK_R 15.0f
#define BLOCK_FRAMES 8
#define SIM_CAROM 0.65f /* the sim: a miss's speed along the floor after the rim or the board */
#define FIRE_DUNK_R 90.0f
#define STALL 120
#define INBOUND_RUN 30      /* who inbounds next runs to the spot in at most this many frames before it */
#define OVERTIME_WAIT 30    /* the arcade: from 0:00 to the overtime's line-up */
#define PLAYERS_APART 16.0f /* two players stand at least this far apart */
#define BOT_APART 13.0f     /* a player and a bot: less than the 14 at which a bot guards the ball */
#define INBOUND_CAM 170.0f  /* the sim's camera goes this far to the side for an inbound */
#define VIEW_MARGIN 30.0f   /* a player's own camera keeps the glove and the ball this far inside the view */
#define MARK_RELEASE 14     /* a shooter's mark stays high for this many frames of the shot */
#define TURBO_MAX 100.0f
#define IDLE_AWAY 40 /* a player without input this long is away: no inbound and no pass goes to them */
#define FUMBLE_BAN 12
#define STEAL_AFTER 15 /* no steal by a bot in a holder's first frames */
#define PLAYER_STEAL_AFTER 8
#define WING_R 165.0f     /* a bot waits on the wing this far from the rim */
#define PULL_UP_OPEN 35.0f
#define PULL_UP 0.35f
#define THREE_FAR 215.0f /* a bot shoots a three from no farther */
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
    s32 turboOut;  /* turbo ran out while held: it starts again at the tuning's turboAgain */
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
    s32 protect;  /* a player: R held with the ball, in the last frame */
    s32 jumpB;    /* a player: B went down without the ball. The game gets A while B stays down */
} Ent;

/* An entity's sim state, beside its Ent. */
typedef struct {
    s32 handsUp;      /* frames with Z held without the ball; a bot's stance: 1 with hands up */
    s32 boxOut;       /* a bot: 1 while it boxes out its man */
    s32 screenFrames; /* a bot on defense: frames a screen has held it */
    s32 slot;         /* a bot on offense: its spot, a SLOT_ number times 2, plus 1 on the side of larger z */
    s32 drift;        /* a bot on offense: frames at its spot, and from 60 at the spot next to it */
} SimEnt;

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
    s32 bkKind, bkTeam, bkFrame; /* the latest basket: its event's kind (0 for none yet), its team and its frame */
    f32 camOwn[HUMANS]; /* each player's camera: the shared one, moved to keep the player's own glove in view */
    s32 inbRun; /* the entity that runs to the next inbound's spot while the ball is dead, or -1 */
    u32 prevButtons[HUMANS];
    u32 outButtons[HUMANS];
    s32 outX[HUMANS], outY[HUMANS];
    Ent ent[ENTS];
    /* The sim variant (Basketball Sim). Everything from wantStyle on is 0 in the arcade game: G64HoopsHash leaves it
       out there, and the arcade's hash is the one it was before the variant. new_game clears it from period on. */
    s32 wantStyle, style, wantFouls, fouls;
    s32 period;       /* 1 to 4, then 5 and up for the overtimes */
    s32 teamFouls[2]; /* in this period */
    s32 tipWinner;    /* the team that took the opening tip, or -1 */
    s32 inbHold;      /* frames the inbounder has held the ball; -1 while its pass flies; 0 with no inbound */
    s32 inbEnt, inbWait;
    f32 inbX, inbZ;   /* the next inbound's spot */
    s32 ftLeft, ftShooter, ftTeam, ftTimer, ftShot, ftMade, ftAgain;
    s32 andOne;       /* a shooting foul on the shot on its way: the free throws for a miss (2 or 3) */
    s32 andOneMade;   /* that shot goes in: it gives 1 free throw when it does */
    u32 passTried;    /* the defenders who tried to take this pass */
    s32 passFrames;   /* the pass's flight */
    s32 simCounts[16];
    /* The bots' offense (the sim design's section 13): the play, its step, the frame the step started, the play's
       two entities (playA the screener, the wing or the post; playB the handler) and the team that runs it. play is
       -1 when this possession's play is over. */
    s32 play, playStep, playFrame, playA, playB, playTeam;
    s32 manTeam, manDead; /* the team with the ball and the dead ball when the men were last assigned */
    s32 helpFrame;        /* the frame of the last help */
    s32 shotBand;         /* the shot on its way: its band (SB_) for the counts */
    s32 rebWait;          /* a missed shot: 1 plus the shooting team until someone takes the ball */
    s32 shotMade;         /* the shot on its way: 1 when it was drawn to go in */
    s32 stats[2][20];     /* each team's counts for tests (SS_) */
    s32 foulBy, foulTeam; /* the latest shooting foul's fouler and their team */
    SimEnt sim[ENTS];
} HoopsState;

static HoopsState S;
/* G64HoopsHash takes sim as S's last words. */
typedef char g64hoops_sim_last[offsetof(HoopsState, sim) + ENTS * sizeof(SimEnt) == sizeof(HoopsState) ? 1 : -1];

/* The variants' tunings: row 0 the arcade's, row 1 the sim's (the sim design's section 3). Each use keeps the
   expression's shape and order. runK scales a player's glove: 1.3 times the game's speed in the arcade, 1.12 times in
   the sim. botSpeed keeps the bots level with the players. */
typedef struct {
    s32 shotClock, shotShowUnder, overtime, periods, breakTime, halfTime, deadTime;
    f32 runK, holdSpeed, turboK, holdTurbo, turboDrain, turboFill, turboAgain;
    f32 botSpeed[4], botJump[4], botSteal[4];
    f32 playerSteal;
    s32 stealCd;
    f32 blockChance[4], dunkBlock[4];
    f32 dunkR, dunkSpeed;
    f32 dunkChance[4];
    f32 dunkMake;
    s32 dunkHang;
    f32 reachK, holdY, catchDY, blockUp, pickupUp, markLift;
    s32 legPct, armPct, handPct;
    s32 powerups, hot, shove, meterDrawn;
    f32 camY, camZ, lookY, lookZ, camAhead, camClamp, camEase;
    f32 shootOver[4], simFactor[4], helpSag[4], ftBot[4];
    f32 foulReachPlayer, foulReachBot, foulShoot, foulDunk;
    s32 bonusAt;
    f32 ftBase;
    f32 shotHop; /* the sim: a player's glove leaves the floor at this speed when B goes down for a shot */
    /* The sim's taller players and higher hoops: the rise of the hoops, and of the ball's heights that the code
       measures from the floor or from a glove's middle (a pass's start and end, a catch's and an interception's
       window, a loose ball's, a block's and a dunk's). The tuning's heights above (holdY, blockUp, pickupUp,
       markLift) already hold it. catchDY is a half window, and the rise goes on the window's middle. 0 in the
       arcade. The gloves' tops rise by as much: their legs are drawn longer by that much (object.c). */
    f32 rise;
} HoopsTune;

static const HoopsTune hoopsTune[2] = {
    {320, 0, 600, 1, 0, 0, 30,
     1.3f, 0.88f, 1.4f, 1.25f, 2.0f, 1.0f, 25.0f,
     {6.6f, 5.85f, 6.6f, 6.9f}, {9.0f, 8.0f, 9.0f, 10.0f}, {0.2f, 0.12f, 0.2f, 0.28f},
     0.45f,
     30,
     {0.7f, 0.5f, 0.7f, 0.85f}, {0.25f, 0.15f, 0.25f, 0.35f},
     64.0f, 1.0f,
     {0.35f, 0.15f, 0.35f, 0.6f},
     0.95f,
     8,
     1.0f, 37.0f, 26.0f, 40.0f, 34.0f, 0.0f,
     100, 100, 100,
     1, 1, 1, 1,
     200.0f, 390.0f, 35.0f, 20.0f, 50.0f, 200.0f, 0.15f,
     {0.0f, 0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
     {0.0f, 0.0f, 0.0f, 0.0f},
     0.0f, 0.0f, 0.0f, 0.0f,
     0,
     0.0f,
     0.0f,
     0.0f},
    {400, 401, 1200, 4, 60, 120, 30,
     1.12f, 0.85f, 1.2f, 1.12f, 1.5f, 0.5f, 30.0f,
     {5.7f, 5.05f, 5.7f, 6.1f}, {9.0f, 8.0f, 9.0f, 10.0f}, {0.015f, 0.01f, 0.015f, 0.025f},
     0.10f,
     40,
     {0.15f, 0.10f, 0.15f, 0.20f}, {0.15f, 0.10f, 0.15f, 0.20f},
     36.0f, 1.5f,
     {0.20f, 0.10f, 0.20f, 0.30f},
     0.92f,
     4,
     1.4f, 55.0f, 30.0f, 62.0f, 54.0f, 18.0f,
     270, 290, 115,
     0, 0, 0, 0,
     160.0f, 350.0f, 20.0f, 10.0f, 90.0f, 130.0f, 0.08f,
     {0.42f, 0.36f, 0.42f, 0.46f}, {1.25f, 1.1f, 1.25f, 1.35f}, {0.25f, 0.15f, 0.25f, 0.35f},
     {1.08f, 1.0f, 1.08f, 1.14f},
     0.22f, 0.06f, 0.3f, 0.25f,
     4,
     0.70f,
     7.0f,
     14.0f}};
#define T (&hoopsTune[S.style & 1])

static f32 hoops_rise(void) {
    return T->rise;
}

/* On the heap: the court's vertices, the bots' actors and animations, and the match ball's actor. */
static PTR32(Vtx) courtVtx;
static s32 courtOpaque, courtQuads;
/* Each hoop's quads in courtVtx: its post's first, the rest of the hoop's first, and its end. The court is built at the
   hoops' base heights. A draw raises the hoops by the variant's rise. */
static s32 courtHoop[2][3];
/* Bot i's actor is botActor[i - BOT0]. */
static PTR32(Actor) botActor[BOTS];
static PTR32(AnimState) botAnim[BOTS];
static PTR32(Actor) ballActor;

enum {
    COUNT_SHOTS, COUNT_PASSES, COUNT_MAKES, COUNT_STEALS, COUNT_BLOCKS, COUNT_CHANGES, COUNT_DUNKS, COUNT_POWERS,
    COUNT_PLAYER_SHOTS, COUNT_PLAYER_PASSES, COUNT_FUMBLES, COUNTS
};
/* The players' switches to a bot: in counts' last word, after COUNTS. G64HoopsTestSwitches reads it. */
#define COUNT_SWITCHES COUNTS
typedef char g64hoops_switches_fit[COUNT_SWITCHES < 12 ? 1 : -1];
/* The sim's counts, in simCounts; G64HoopsTestCount gives them from SIM_COUNT0 on. */
enum {
    SC_OUT, SC_FOULS, SC_FTS, SC_FT_MADE, SC_PERIODS, SC_BREAKS, SC_INBOUNDS, SC_PICKS, SC_SHOT_MAX, SC_TIPS,
    SC_PNR, SC_GIVEGO, SC_POST, SC_ISO, SC_HELPS, SC_SWITCHES, SIM_COUNTS
};
/* Each team's counts in the sim, in stats: shots and makes by band, free throws, rebounds, turnovers, possessions,
   fouls, and the sums of the bots' shot chances at the choice and at the release (in thousandths). */
enum { SB_DUNK, SB_INSIDE, SB_SHORT, SB_LONG, SB_THREE, SB_COUNT };
enum {
    SS_FGA = 0, SS_FGM = SB_COUNT, SS_FTA = 2 * SB_COUNT, SS_FTM, SS_OREB, SS_DREB, SS_TOV, SS_POSS, SS_FOULS,
    SS_CHOSE, SS_RELEASE, SS_DRAWN, SS_COUNT
};
typedef char g64hoops_stats_fit[SS_COUNT <= 20 && SIM_COUNTS <= 16 ? 1 : -1];
/* The bots' plays. */
enum { PLAY_NONE, PLAY_PNR, PLAY_GIVEGO, PLAY_POST, PLAY_ISO };
/* The offense's spots. */
enum { SLOT_TOP, SLOT_WING, SLOT_CORNER, SLOT_POST };
typedef char g64hoops_slots[SLOT_POST == G64HP_SPOT_POST && SLOT_CORNER == G64HP_SPOT_CORNER ? 1 : -1];
#define SIM_COUNT0 11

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
    if (teamSize < 1 || teamSize > SIZE_MAX_TEAM || minutes < 1 || minutes > 10 || difficulty < 1 || difficulty > 3)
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

void G64SetHoopsStyle(s32 style, s32 fouls) {
    if (style != 0 && style != 1)
        return;
    S.wantStyle = style;
    /* The arcade keeps the whole sim block at 0. */
    S.wantFouls = style && fouls != 0;
    if (!S.started) {
        S.style = S.wantStyle;
        S.fouls = S.wantFouls;
    }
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

s32 G64HoopsStyle(void) {
    return G64HoopsRunning() ? S.style : 0;
}

s32 G64HoopsPeriod(void) {
    return S.on && S.started && S.style ? S.period : 0;
}

s32 G64HoopsFouls(s32 team) {
    return S.style && (team == 0 || team == 1) ? S.teamFouls[team] : 0;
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

s32 G64HoopsTestSwitches(void) {
    return S.counts[COUNT_SWITCHES];
}

s32 G64HoopsTestFouled(void) {
    return S.style && (S.andOne || S.phase == G64_HOOPS_FREETHROW) ? S.ftShooter : -1;
}

s32 G64HoopsTestCount(s32 which) {
    if (which >= SIM_COUNT0 && which < SIM_COUNT0 + SIM_COUNTS)
        return S.simCounts[which - SIM_COUNT0];
    return which >= 0 && which < COUNTS ? S.counts[which] : 0;
}

/* For tests: 1 when every word of the sim's state from period on is 0, as in the arcade game. */
s32 G64HoopsTestSimClear(void) {
    const u8 *p = (const u8 *)&S.period, *end = (const u8 *)&S + sizeof S;
    for (; p < end; p++)
        if (*p)
            return 0;
    return 1;
}

/* For tests: team's count k of the sim (SS_). */
s32 G64HoopsTestStat(s32 team, s32 k) {
    return team >= 0 && team < 2 && k >= 0 && k < SS_COUNT ? S.stats[team][k] : 0;
}

/* For tests only: with bench set, the match leaves every player out, and bots fill both teams. It is in the game's
   state, as the module's other variables: a test sets it again after each load. No program but a test sets it. */
static s32 bench;
void G64HoopsTestBench(s32 on) {
    bench = on;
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

/* The sim's longer arms reach farther: its reachK. The arcade's reach has no multiply. */
static f32 reach(const Ent *e) {
    f32 r = e->power == G64_HOOPS_BIG && e->powerTime > 0 ? 1.6f : 1.0f;
    return S.style ? r * T->reachK : r;
}

/* The sim variant's rules (the section "The sim variant" below). */
static void play_anim(AnimState *an, s32 which);
static void overtime_tip(void);
static void dunk_foul(s32 dunker, s32 k);
static void sim_inbound(s32 team);
static void sim_clock_out(void);
static void clock_out(void);
static void sim_carrier(s32 i);
static void next_period(void);
static s32 period_team(s32 period);
static void sim_frame(void);
static void out_spot(f32 x, f32 z);
static void ft_setup(void);
static void ft_award(s32 shooter, s32 n);
static s32 sim_thief(void);
static void ft_human(s32 p, u32 b, u32 pressed);
static s32 sim_ball(s32 flags);
static s32 sim_taker(s32 except);
static f32 sim_chance(s32 i, G64HPVec p0, f32 d, s32 air, f32 factor);
static void sim_shooting_foul(s32 i, s32 made);
static void reach_in(s32 i, s32 h);
static void foul_try(s32 i);
static void sim_taken(s32 i);
static void sim_offense_spot(s32 i, s32 carrier);
static void sim_defense_spot(s32 i);
static s32 sim_box_out(s32 i);
static void sim_team_frame(s32 rosterChanged);
static s32 sim_new_men(void);
static s32 sim_set(s32 k);
static s32 sim_can_block(s32 k);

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

/* A placed player stands. The game's skid after a run lasts about 20 frames, and with the sim's long legs the glove
   lies on the floor in it. A skid's end is its animation's number and 1 (hand.c). */
static void end_skid(s32 i) {
    Actor *g = G64PlayerGlove(i);
    if (g != NULL && g->anim != NULL && ((AnimState *)g->anim)->current == HANDANIM_SKID) {
        play_anim((AnimState *)g->anim, HANDANIM_STAND);
        ((AnimState *)g->anim)->finishedAnim = HANDANIM_SKID + 1;
    }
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
    if (!is_bot(i)) {
        G64PlacePlayer(i, x, FOOT, z);
        end_skid(i);
    }
}

/* Moves an entity on the floor. A player's glove goes with it, and the move is not a speed of the player's. */
static void shift_ent(s32 i, f32 x, f32 z) {
    Ent *e = &S.ent[i];
    Actor *g;
    e->x = x;
    e->z = z;
    if (is_bot(i))
        return;
    e->lastX = x;
    e->lastZ = z;
    g = G64PlayerGlove(i);
    if (g != NULL) {
        g->pos.x = x;
        g->pos.z = z;
    }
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
    if (S.style)
        sim_taken(i);
    S.fumbleFrom = NOBODY;
    S.heldTeam = e->team;
    S.state = BS_HELD;
    S.holder = i;
    S.lastTouch = i;
    S.loose = 0;
    S.dunker = NOBODY;
    if (S.possTeam != e->team) {
        S.possTeam = e->team;
        S.shotClock = T->shotClock;
    }
    e->holdFrames = 0;
    e->passCd = 20;
    e->meterOn = 0;
    e->jumpShot = 0;
    e->hang = 0;
    if (S.phase == G64_HOOPS_TIPOFF) {
        S.phase = G64_HOOPS_PLAY;
        if (S.style)
            S.tipWinner = e->team;
    }
    /* A bot decides at the catch: a dunk in this possession, and a three from beyond the arc when it is open. */
    if (is_bot(i)) {
        G64HPVec pts[ENTS];
        s32 hoop = g64hp_target_hoop(e->team);
        e->dunkOk = g64hp_rng_chance(&S.rng, T->dunkChance[S.diff & 3]);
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
        S.ball.pos = V(e->x, e->y + T->holdY, e->z);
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
    p0 = V(e->x, e->y + T->holdY, e->z);
    p0.y = g64hp_release_y(p0, hoop, p0.y);
    d = g64hp_dist_xz(p0, rim);
    if (S.style) {
        /* The sim: distance, contest, balance and the release's timing (g64hp_sim_chance). */
        f32 c = sim_chance(i, p0, d, air, factor);
        s32 made = g64hp_rng_chance(&S.rng, c);
        S.shotBand = d < 40.0f ? SB_INSIDE : d < 100.0f ? SB_SHORT : g64hp_beyond_arc(ent_pos(e), hoop) ? SB_THREE
                                                                                                    : SB_LONG;
        S.stats[e->team & 1][SS_FGA + S.shotBand]++;
        if (is_bot(i))
            S.stats[e->team & 1][SS_RELEASE] += (s32)(c * 1000.0f);
        S.stats[e->team & 1][SS_DRAWN] += made;
        S.rebWait = 1 + e->team;
        if (S.play > 0)
            S.play = -1;
        S.shotMade = made;
        if (made)
            g64hp_shoot(p0, g64hp_make_target(hoop), &vel);
        else
            g64hp_sim_miss(&S.rng, p0, hoop, &vel);
        if (S.fouls)
            sim_shooting_foul(i, made);
    } else {
    contest = g64hp_openness(ent_pos(e), pts, ENTS, opponents(e->team));
    /* A bot's jump shot is contested as it was when the bot chose it. A late defender can still block it. */
    if (is_bot(i) && e->jumpShot)
        contest = e->jumpOpen;
    chance = g64hp_shot_chance(d, contest, air, factor, on_fire(e) ? G64HP_FIRE_BONUS : 0.0f, perfect);
    if (g64hp_rng_chance(&S.rng, chance))
        g64hp_shoot(p0, g64hp_make_target(hoop), &vel);
    else
        g64hp_miss_shot(&S.rng, p0, hoop, &vel);
    }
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
    /* The sim: a pass to a player goes where the player is. A player who turns lost a lead pass. */
    G64HPVec lead = S.style && r < HUMANS && t->kind == 1 ? V(0.0f, 0.0f, 0.0f) : V(t->vx, 0.0f, t->vz);
    /* The sim's taller players: a pass from the dribble leaves the hands higher by the rise, and every pass arrives at
       the chest higher by the rise. A ball over the glove in the air is at holdY, which already holds the rise. */
    f32 up = e->inAir || e->meterOn || e->dunk || e->jumpShot ? 0.0f : T->rise;
    G64HPVec from = V(S.ball.pos.x, S.ball.pos.y + up, S.ball.pos.z);
    s32 n = g64hp_pass(from, ent_pos(t), lead, 20.0f + T->rise, &vel, &target);
    if (S.style) {
        S.passFrames = n;
        S.passTried = 0;
        /* The inbound pass flies: the inbound ends when it lands. */
        if (S.inbHold > 0 && i == S.inbEnt)
            S.inbHold = -1;
    }
    S.flight = 0;
    S.ball.pos = from;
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

/* The next inbound's spot for team: in the arcade 30 inside the baseline it defends, in the sim where the ball went
   dead (inbX, inbZ). */
static void inbound_spot(s32 team, f32 *x, f32 *z) {
    if (S.style) {
        *x = S.inbX;
        *z = S.inbZ;
    } else {
        *x = (g64hp_target_hoop(1 - team) == 0 ? 1.0f : -1.0f) * (G64HP_COURT_X - 30.0f);
        *z = G64HP_CENTER_Z;
    }
}

/* Who inbounds for team: the entity that ran to the spot, or else the one nearest to it. -1 with nobody. */
static s32 inbound_taker(s32 team) {
    s32 k, best = -1;
    f32 bd = 0.0f, x, z;
    if (S.inbRun >= 0 && S.ent[S.inbRun].kind && S.ent[S.inbRun].team == team)
        return S.inbRun;
    inbound_spot(team, &x, &z);
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 d;
        if (!e->kind || e->team != team)
            continue;
        d = g64hp_dist2_xz(ent_pos(e), V(x, 0.0f, z)) + (away(k) ? 1.0e8f : 0.0f);
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    return best;
}

/* The ball goes to team for an inbound (the arcade's): its taker stands at the spot with it. */
static void inbound(s32 team) {
    s32 best = inbound_taker(team);
    f32 sx, sz;
    inbound_spot(team, &sx, &sz);
    S.inbRun = NOBODY;
    S.phase = G64_HOOPS_PLAY;
    if (best < 0) {
        S.ball.pos = V(sx, G64HP_BALL_R, sz);
        make_loose(0.0f, 0.0f, 0.0f);
        return;
    }
    place_ent(best, sx, sz);
    S.ent[best].fx = -sign(sx);
    S.ent[best].fz = 0.0f;
    S.possTeam = -1;
    give_ball(best);
    held_place();
}

/* The team that inbounds when this dead ball ends, or -1. left gets the frames until then. */
static s32 inbound_due(s32 *left) {
    if (S.style && S.phase == G64_HOOPS_BREAK) {
        *left = S.phaseTimer;
        return period_team(S.period + 1);
    }
    *left = S.deadTime;
    if (S.state != BS_DEAD || S.inbound < 0 || (S.style && (S.clock == 0 || (S.ftLeft > 0 && S.ftAgain))))
        return -1;
    return S.inbound;
}

/* While the ball is dead, who inbounds next runs to the spot: each frame an equal part of the way that is left. */
static void inbound_run(void) {
    s32 left, team = inbound_due(&left);
    f32 x, z;
    if (team < 0 || left > INBOUND_RUN || left < 1) {
        S.inbRun = NOBODY;
        return;
    }
    S.inbRun = inbound_taker(team);
    if (S.inbRun < 0)
        return;
    inbound_spot(team, &x, &z);
    shift_ent(S.inbRun, S.ent[S.inbRun].x + (x - S.ent[S.inbRun].x) / (f32)left,
              S.ent[S.inbRun].z + (z - S.ent[S.inbRun].z) / (f32)left);
}

static void dead_ball(s32 frames, s32 inboundTeam) {
    if (S.style) {
        S.rebWait = 0;
        if (S.play > 0)
            S.play = -1;
    }
    S.state = BS_DEAD;
    S.holder = NOBODY;
    S.deadTime = frames;
    S.inbound = inboundTeam;
    S.live = 0;
    S.dunker = NOBODY;
    S.fumbleFrom = NOBODY;
    S.inbRun = NOBODY;
}

static void scored(s32 hoop) {
    s32 team = hoop == 0 ? 0 : 1, pts = 2, who = NOBODY;
    if (S.shotTeam == team && (S.live || S.dunker != NOBODY)) {
        pts = S.dunker != NOBODY ? 2 : S.points;
        who = S.dunker != NOBODY ? S.dunker : S.shooter;
    }
    S.score[team] += pts;
    S.counts[COUNT_MAKES]++;
    if (S.style && who >= 0)
        S.stats[team][SS_FGM + S.shotBand]++;
    if (S.dunker != NOBODY) {
        S.counts[COUNT_DUNKS]++;
        event(G64_HOOPS_EV_DUNK, who, team, 2);
    } else {
        event(pts == 3 ? G64_HOOPS_EV_THREE : G64_HOOPS_EV_BASKET, who, team, pts);
    }
    S.bkKind = S.evKind;
    S.bkTeam = team;
    S.bkFrame = S.frame;
    if (who >= 0 && T->hot) {
        Ent *e = &S.ent[who];
        if (++e->streak == 3) {
            e->fireTime = FIRE_TIME;
            event(G64_HOOPS_EV_FIRE, who, team, 0);
        }
    }
    S.phase = G64_HOOPS_SCORED;
    dead_ball(T->deadTime, 1 - team);
    if (S.style) {
        /* The sim: the other team inbounds beside the hoop it defends, past the board's edge. An and-one goes first. */
        G64HPVec rim = g64hp_rim(hoop);
        S.inbX = sign(rim.x) * 310.0f;
        S.inbZ = G64HP_CENTER_Z + 60.0f;
        if (S.andOne && S.ftShooter >= 0 && S.ent[S.ftShooter].kind && S.ent[S.ftShooter].team == team) {
            S.andOne = 0;
            ft_award(S.ftShooter, 1);
            /* The board shows the foul in the basket's place. */
            event(G64_HOOPS_EV_FOUL, S.foulBy, S.foulTeam, 1);
        }
        S.andOne = 0;
    }
}

/* ---- The roster */

static s32 humans_on(s32 team) {
    s32 p, n = 0;
    for (p = 0; p < HUMANS; p++)
        n += S.ent[p].kind == 1 && S.ent[p].team == team;
    return n;
}

/* Team's bot k: 0 to 3 in their block, the fifth after every other entity. */
static s32 bot_ent(s32 team, s32 k) {
    return k < BOTS_TEAM ? BOT0 + team * BOTS_TEAM + k : FIFTH0 + team;
}

/* 5 on 5. */
static s32 five(void) {
    return S.size == 5;
}

/* The most bots a team may have: 4, or 5 in 5 on 5. */
static s32 bots_max(void) {
    return five() ? BOTS_MAX : BOTS_TEAM;
}

/* 5 on 5: entity i's place (G64HP_PG to G64HP_C), from its order in its team. */
static s32 five_pos(s32 i) {
    s32 k, n = 0;
    for (k = 0; k < i; k++)
        n += S.ent[k].kind && S.ent[k].team == S.ent[i].team;
    return g64hp_five_pos(n);
}

static s32 bots_on(s32 team) {
    s32 k, n = 0;
    for (k = 0; k < BOTS_MAX; k++)
        n += S.ent[bot_ent(team, k)].kind != 0;
    return n;
}

static f32 dist_to_ball(s32 i) {
    return g64hp_dist2_xz(ent_pos(&S.ent[i]), S.ball.pos);
}

static void remove_bot(s32 team, s32 toHuman) {
    s32 j, k, worst = -1;
    f32 wd = -1.0f;
    for (j = 0; j < BOTS_MAX; j++) {
        f32 d;
        k = bot_ent(team, j);
        if (!S.ent[k].kind)
            continue;
        d = dist_to_ball(k);
        if (d > wd) {
            wd = d;
            worst = k;
        }
    }
    /* Out of 5 on 5 a team's fifth bot goes first. */
    if (!five() && S.ent[bot_ent(team, BOTS_TEAM)].kind)
        worst = bot_ent(team, BOTS_TEAM);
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
    s32 k, at = -1, slot = 0;
    f32 x, z;
    for (k = 0; k < bots_max(); k++)
        if (!S.ent[bot_ent(team, k)].kind) {
            at = bot_ent(team, k);
            slot = k;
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
        formation(team, slot + humans_on(team), &x, &z);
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
        Actor *g = bench ? NULL : G64PlayerGlove(p);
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
            if (bots_on(t) > g64hp_bots_wanted(S.size, humans_on(t) + 1, humans_on(1 - t), bots_max()))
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
        s32 want = g64hp_bots_wanted(S.size, humans_on(t), humans_on(1 - t), bots_max());
        /* Out of 5 on 5 no fifth bot stays: a bot in one of the first four slots takes its place. */
        if (!five() && S.ent[bot_ent(t, BOTS_TEAM)].kind)
            remove_bot(t, -1);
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
            /* 5 on 5: each guards the opponent in its own place when nobody guards them yet. */
            if (five())
                for (k = 0; k < ENTS && best < 0; k++)
                    if (S.ent[k].kind && S.ent[k].team != t && !(taken & (1u << k)) && five_pos(k) == five_pos(i))
                        best = k;
            for (k = 0; k < ENTS && !(five() && best >= 0); k++) {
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

/* The dead ball in the middle, and everyone on their spot for a tip-off. */
static void tip_places(void) {
    s32 i, n[2] = {0, 0};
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
    }
}

static void new_game(void) {
    s32 i;
    /* The variant first: the rest reads its row. A new game clears the sim's state. */
    S.style = S.wantStyle;
    S.fouls = S.wantFouls;
    memset(&S.period, 0, sizeof S - offsetof(HoopsState, period));
    if (S.style) {
        S.period = 1;
        S.tipWinner = -1;
        S.inbEnt = S.ftShooter = S.ftTeam = NOBODY;
    }
    S.size = S.wantSize;
    S.minutes = S.wantMinutes;
    S.diff = S.wantDiff;
    S.power = T->powerups ? S.wantPower : 0;
    S.phase = G64_HOOPS_TIPOFF;
    S.phaseTimer = TIPOFF_TIME;
    S.overtime = 0;
    S.score[0] = S.score[1] = 0;
    S.clock = S.minutes * 1200;
    S.shotClock = T->shotClock;
    S.possTeam = -1;
    S.heldTeam = -1;
    S.freeze[0] = S.freeze[1] = 0;
    for (i = 0; i < GEMS; i++)
        S.gemKind[i] = 0;
    S.gemTimer = 200;
    S.bkKind = 0;
    tip_places();
    for (i = 0; i < ENTS; i++) {
        Ent *e = &S.ent[i];
        if (!e->kind)
            continue;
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
        S.inbRun = NOBODY;
        S.holder = NOBODY;
        S.shooter = NOBODY;
        S.dunker = NOBODY;
        S.lastTouch = NOBODY;
        S.camX = 0.0f;
        for (i = 0; i < HUMANS; i++)
            S.camOwn[i] = 0.0f;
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
    /* The sim: no steal from an inbounder, nor in a free throw. */
    if (S.style && (S.inbHold != 0 || S.phase != G64_HOOPS_PLAY))
        return;
    if (g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[h])) > r * reach(e))
        return;
    e->stealCd = T->stealCd;
    /* The sim: a reach from behind the holder never takes the ball. It can still be a reach-in. */
    if (S.style && (e->x - S.ent[h].x) * S.ent[h].fx + (e->z - S.ent[h].z) * S.ent[h].fz
                       < -0.4f * g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[h])))
        chance = 0.0f;
    /* A player who protects the ball (R) loses it half as often. */
    if (h < HUMANS && S.ent[h].protect)
        chance *= 0.5f;
    if (has_power(e, G64_HOOPS_MAGNET) || g64hp_rng_chance(&S.rng, chance)) {
        if (S.style)
            S.stats[S.ent[h].team & 1][SS_TOV]++;
        give_ball(i);
        S.counts[COUNT_STEALS]++;
        event(G64_HOOPS_EV_STEAL, i, e->team, 0);
    } else if (S.style && S.fouls) {
        reach_in(i, h);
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
    if (S.state == BS_HELD && S.holder == o && g64hp_rng_chance(&S.rng, S.ent[o].protect ? 0.25f : 0.5f)) {
        S.ball.pos = V(S.ent[o].x, 20.0f + T->rise, S.ent[o].z);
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
    if (S.style) {
        S.shotBand = SB_DUNK;
        S.stats[e->team & 1][SS_FGA + SB_DUNK]++;
        S.rebWait = 1 + e->team;
        if (S.play > 0)
            S.play = -1;
    }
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
    return on_fire(e) ? FIRE_DUNK_R : T->dunkR;
}

/* A block's try against dunker i. Before the hang: each defender within 26 of the rim. At the dunk's end: each
   defender in the air at the rim. A defender tries once in a dunk. 1 when the dunk is blocked: the ball is loose. */
static s32 dunk_block(s32 i, s32 atEnd) {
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
        if (!g64hp_rng_chance(&S.rng, T->dunkBlock[S.diff & 3])) {
            if (S.style)
                dunk_foul(i, k);
            continue;
        }
        e->dunk = 0;
        e->hang = 0;
        S.ball.pos = V(rim.x, 64.0f + T->rise, rim.z);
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
    if (has_power(e, G64_HOOPS_BIG) || on_fire(e) || g64hp_rng_chance(&S.rng, T->dunkMake)) {
        S.dunker = i;
        S.ball.pos = V(rim.x, 60.0f + T->rise, rim.z);
        S.ball.vel = V(0.0f, -6.0f, 0.0f);
    } else {
        /* It pops off the rim. */
        S.ball.pos = V(rim.x - sign(rim.x) * 16.0f, 64.0f + T->rise, rim.z);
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
   the tuning's dunkHang frames, then the ball goes down. On the way down without reaching the rim, the dunk ends there. */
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
        e->hang = T->dunkHang;
        hold_on_rim(i);
    } else if (d < 16.0f || (e->dunk > 4 && e->y < prevY) || e->dunk > 30 || !e->inAir) {
        finish_dunk(i);
    }
}

/* ---- A player switches to a bot teammate */

/* Entity i may change places now: on the floor, and not in a dunk, a shot, a jump shot or a shove. A switch also
   waits for play or a dead ball after a basket, with no inbound held (human_frame): no inbounder and no free throw
   shooter changes places. */
static s32 can_switch(s32 i) {
    const Ent *e = &S.ent[i];
    return !(e->inAir || e->dunk || e->hang || e->meterOn || e->jumpShot || e->shove > 0);
}

/* The bot of player p's team nearest to the ball (toHoop 0), or to the hoop nearer the ball (toHoop 1). NOBODY when
   p is nearer than every bot, or when the nearest bot may not change places now. Another player is never a target. */
static s32 switch_target(s32 p, s32 toHoop) {
    G64HPVec at = S.ball.pos;
    s32 k, best = NOBODY;
    f32 bd = 0.0f;
    if (toHoop) {
        G64HPVec r0 = g64hp_rim(0), r1 = g64hp_rim(1);
        at = g64hp_dist2_xz(S.ball.pos, r0) <= g64hp_dist2_xz(S.ball.pos, r1) ? r0 : r1;
    }
    for (k = BOT0; k < ENTS; k++) {
        f32 d;
        if (S.ent[k].kind != 2 || S.ent[k].team != S.ent[p].team)
            continue;
        d = g64hp_dist2_xz(ent_pos(&S.ent[k]), at);
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    if (best < 0 || g64hp_dist2_xz(ent_pos(&S.ent[p]), at) <= bd || !can_switch(best))
        return NOBODY;
    return best;
}

static void relabel(s32 *v, s32 a, s32 b) {
    if (*v == a)
        *v = b;
    else if (*v == b)
        *v = a;
}

static u32 relabel_bits(u32 m, s32 a, s32 b) {
    u32 ba = (m >> a) & 1u, bb = (m >> b) & 1u;
    m &= ~((1u << a) | (1u << b));
    return m | (ba << b) | (bb << a);
}

#define KEEP(f)          \
    do {                 \
        t = *e;          \
        e->f = o->f;     \
        o->f = t.f;      \
    } while (0)

/* Player p and bot k change places. The entities keep their numbers: p's entity takes the bot's place on the court with
   everything that goes with the place (the ball, the man it guards, a sim slot or play, turbo), and the bot takes p's.
   Every number that named one as a place now names the other. What belongs to the player stays: the input's counters,
   the power-ups and the streak, and a shot or dunk on its way (shooter, dunker) still counts as theirs, with the free
   throws of a foul on it (ftShooter). The player's glove goes to its new place. The arcade leaves the sim's block
   alone: it stays all 0. */
static void switch_places(s32 p, s32 k) {
    Ent *e = &S.ent[p], *o = &S.ent[k], t = *e;
    s32 i;
    *e = *o;
    *o = t;
    if (S.style) {
        SimEnt st = S.sim[p];
        S.sim[p] = S.sim[k];
        S.sim[k] = st;
        S.sim[k].handsUp = 0;
    }
    KEEP(kind);
    KEEP(idle);
    KEEP(quiet);
    KEEP(called);
    KEEP(forceA);
    KEEP(protect);
    KEEP(jumpB);
    KEEP(power);
    KEEP(powerTime);
    KEEP(fireTime);
    KEEP(streak);
    relabel(&S.holder, p, k);
    relabel(&S.lastTouch, p, k);
    relabel(&S.passTo, p, k);
    relabel(&S.banEnt, p, k);
    relabel(&S.fumbleFrom, p, k);
    relabel(&S.inbRun, p, k);
    S.blockTried = relabel_bits(S.blockTried, p, k);
    if (S.style) {
        relabel(&S.playA, p, k);
        relabel(&S.playB, p, k);
        relabel(&S.inbEnt, p, k);
        S.passTried = relabel_bits(S.passTried, p, k);
    }
    for (i = 0; i < ENTS; i++)
        relabel(&S.ent[i].man, p, k);
    /* The bot starts from its own place: its goal comes with its next decision. */
    o->gx = o->x;
    o->gz = o->z;
    e->lastX = e->x;
    e->lastZ = e->z;
    e->lastY = e->y;
    G64PlacePlayer(p, e->x, e->y + FOOT, e->z);
    {
        Actor *g = G64PlayerGlove(p);
        if (g != NULL)
            g->vel.x = g->vel.y = g->vel.z = 0.0f;
    }
    S.counts[COUNT_SWITCHES]++;
}
#undef KEEP

/* A pass to the teammate nearest the hoop that i's team attacks, or -1. Away players get none. */
static s32 inside_mate(s32 i) {
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(S.ent[i].team));
    s32 k, best = NOBODY;
    f32 bd = 0.0f;
    for (k = 0; k < ENTS; k++) {
        f32 d;
        if (k == i || !S.ent[k].kind || S.ent[k].team != S.ent[i].team || away(k))
            continue;
        d = g64hp_dist2_xz(ent_pos(&S.ent[k]), rim);
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    return best;
}

/* A player's frame. The buttons: A passes with the ball, and steals or calls for a pass without it. B shoots or dunks
   with the ball, and jumps without it. Z is turbo. R protects the ball, and in the sim puts the hands up without it.
   C-down switches to the bot teammate nearest the ball, C-up to the one nearest the hoop by the ball; C-up with the
   ball passes to the teammate nearest the hoop. C-right shoves (the arcade) or fouls the ball handler (the sim). */
static void human_frame(s32 p, u32 b, s32 sx, s32 sy) {
    Ent *e = &S.ent[p];
    u32 pressed = b & ~S.prevButtons[p];
    s32 holds, ox, oy;
    f32 k = T->runK, dx, dz;
    Actor *g = G64PlayerGlove(p);
    /* A switch first: the rest of the frame plays from the new place. */
    if ((pressed & (B_CU | B_CD)) && g != NULL && !(S.state == BS_HELD && S.holder == p)
        && (S.phase == G64_HOOPS_PLAY || S.phase == G64_HOOPS_SCORED) && S.inbHold == 0 && can_switch(p)) {
        s32 to = switch_target(p, (pressed & B_CD) ? 0 : 1);
        if (to >= 0) {
            switch_places(p, to);
            /* The press is spent: C-up doesn't also pass the ball the switch gave. */
            pressed &= ~(u32)(B_CU | B_CD);
        }
    }
    holds = S.state == BS_HELD && S.holder == p;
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
    if (!(b & (B_A | B_B | B_Z | B_R | B_CU | B_CD | B_CL | B_CR))) {
        if (e->quiet < 100000)
            e->quiet++;
    } else {
        e->quiet = 0;
    }
    /* B down without the ball is a jump: the game gets A until B goes up. */
    if (!(b & B_B))
        e->jumpB = 0;
    else if ((pressed & B_B) && !holds)
        e->jumpB = 1;
    e->protect = holds && (b & B_R) ? 1 : 0;
    if (g == NULL)
        return;
    /* The sim: R held without the ball is hands up. */
    if (S.style)
        S.sim[p].handsUp = (b & B_R) && !holds ? S.sim[p].handsUp + 1 : 0;
    /* Speed: turbo, SPEED and FREEZE scale the glove's last move. */
    e->turboOn = (b & B_Z) && e->turbo > 0.0f && !e->turboOut;
    if (holds)
        k *= T->holdSpeed;
    if (e->protect)
        k *= 0.8f;
    if (S.style && S.sim[p].handsUp > 0)
        k *= 0.75f;
    if (e->turboOn) {
        k *= holds ? T->holdTurbo : T->turboK;
        if (!has_power(e, G64_HOOPS_SPEED))
            e->turbo -= T->turboDrain;
        if (e->turbo <= 0.0f) {
            e->turbo = 0.0f;
            e->turboOut = 1;
        }
    } else if (e->turbo < TURBO_MAX) {
        e->turbo += T->turboFill;
        if (e->turbo > TURBO_MAX)
            e->turbo = TURBO_MAX;
    }
    if (e->turboOut && e->turbo >= T->turboAgain)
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
    /* The sim's free throws and breaks: only the shooter's B counts. */
    if (S.style && (S.phase == G64_HOOPS_FREETHROW || S.phase == G64_HOOPS_BREAK)) {
        if (S.phase == G64_HOOPS_FREETHROW && holds && p == S.ftShooter)
            ft_human(p, b, pressed);
        return;
    }
    /* B: shoot, dunk, steal or call for the ball. */
    if (holds && e->dunk == 0) {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
        f32 d = g64hp_dist_xz(ent_pos(e), rim);
        if ((pressed & B_B) && !e->meterOn && S.inbHold == 0) {
            G64HPVec to = g64hp_dir_xz(ent_pos(e), rim);
            if (d < dunk_range(e) && (e->inAir || e->vx * to.x + e->vz * to.z > T->dunkSpeed)) {
                start_dunk(p);
            } else {
                e->meterOn = 1;
                block_jumps(p);
                e->meter = 0;
                if (!e->inAir) {
                    e->forceA = 4;
                    /* The sim: the mode lifts the glove at once, as it does a bot's. After a stop the game's own jump
                       can wait 8 frames, past the 4 frames of A. The hop's top comes at about the 6th frame. */
                    if (S.style) {
                        g->pos.y += 1.0f;
                        g->vel.y = T->shotHop;
                    }
                }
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
        /* C-up: a pass to the teammate nearest the hoop. */
        if (S.state == BS_HELD && S.holder == p && !e->meterOn && (pressed & B_CU)) {
            s32 r = inside_mate(p);
            if (r >= 0)
                pass_to(p, r, 1);
        }
        /* A: a pass toward the stick, or to the most open teammate. */
        if (S.state == BS_HELD && S.holder == p && !e->meterOn && (pressed & B_A)) {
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
            && S.inbHold == 0 && g64hp_quiet_pass(e->idle, e->quiet, e->holdFrames)) {
            s32 r = best_teammate(p, NULL);
            if (r >= 0)
                pass_to(p, r, 0);
        }
    } else if (!holds) {
        e->meterOn = 0;
        if (pressed & B_A) {
            if (S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].team != e->team)
                steal_try(p, T->playerSteal, PLAYER_STEAL_R, PLAYER_STEAL_AFTER);
            else if (S.state == BS_HELD && S.holder >= 0)
                e->called = 6;
        }
        if ((pressed & B_CR) && T->shove)
            shove_try(p);
        else if ((pressed & B_CR) && S.style)
            foul_try(p);
    }
}

/* ---- Bots */

#define botSpeed (T->botSpeed)
#define botJump (T->botJump)
#define botSteal (T->botSteal)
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
    if (S.style) {
        sim_offense_spot(i, carrier);
        return;
    }
    if (carrier >= 0 && S.ent[carrier].z > G64HP_CENTER_Z)
        side = -1.0f;
    if (five()) {
        /* 5 on 5: the place's spot (g64hp_five_slot), on the far side from the ball for a slot's side 1. The forwards
           and the center cut. */
        s32 pos = five_pos(i), slot = g64hp_five_slot(pos);
        f32 z = (slot & 1) ? side : -side;
        if (e->cutTime < 25 && pos >= G64HP_SF) {
            e->gx = rim.x - s * 25.0f;
            e->gz = rim.z;
            return;
        }
        switch (slot >> 1) {
            case SLOT_WING:
                e->gx = rim.x - s * 120.0f;
                e->gz = rim.z + z * g64hp_sqrt(WING_R * WING_R - 120.0f * 120.0f);
                break;
            case SLOT_CORNER:
                e->gx = rim.x - s * 30.0f;
                e->gz = rim.z + z * 140.0f;
                break;
            default:
                e->gx = rim.x - s * 35.0f;
                e->gz = rim.z + z * 48.0f;
                break;
        }
        return;
    }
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
    if (S.style) {
        sim_defense_spot(i);
        return;
    }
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

/* The sim's rebound after a missed shot. While the shot rises the defenders box out. When the ball comes down the
   defenders' nearest two go for it. The shooting team's nearest but the shooter goes for it at once from within 150,
   or else when it comes down. The others get back. The defenders keep boxing out until someone has the ball. */
static s32 sim_chases(s32 i, G64HPVec where) {
    Ent *e = &S.ent[i];
    s32 k, nearer = 0, down = S.state == BS_LOOSE || S.ball.vel.y <= 0.0f;
    f32 d;
    if (!S.rebWait)
        return chases(i, where);
    if (e->team != S.shotTeam) {
        S.sim[i].handsUp = 1;
        S.sim[i].boxOut = 1;
        return down && chases(i, where);
    }
    /* The shooter gets back. */
    if (i == S.shooter)
        return 0;
    d = g64hp_dist2_xz(ent_pos(e), where);
    if (!down && d > 150.0f * 150.0f)
        return 0;
    for (k = 0; k < ENTS; k++)
        if (k != i && k != S.shooter && S.ent[k].kind && S.ent[k].team == e->team
            && (g64hp_dist2_xz(ent_pos(&S.ent[k]), where) < d
                || (g64hp_dist2_xz(ent_pos(&S.ent[k]), where) == d && k < i)))
            nearer++;
    return nearer < 1;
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
    if (S.style) {
        sim_carrier(i);
        return;
    }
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
    if (S.style)
        S.sim[i].handsUp = S.sim[i].boxOut = 0;
    if (S.inbRun == i) {
        inbound_spot(e->team, &e->gx, &e->gz);
        return;
    }
    if (S.phase == G64_HOOPS_GAMEOVER || (!S.style && S.overtime && S.state == BS_DEAD && S.inbound < 0)) {
        /* After a game, and before the arcade's overtime: to the next tip-off's spot, in the camera's view. */
        s32 k, n = 0;
        for (k = 0; k < i; k++)
            n += S.ent[k].kind && S.ent[k].team == e->team;
        formation(e->team, n, &e->gx, &e->gz);
        return;
    }
    /* The sim's free throws and inbounds: the mode places the players. */
    if (S.style && (S.phase == G64_HOOPS_FREETHROW || (S.inbHold > 0 && S.holder == i))) {
        e->gx = e->x;
        e->gz = e->z;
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
                /* The arcade's 5 on 5 steals less: a crowded court gives more steals and fewer shots. */
                steal_try(i, five() && !S.style ? botSteal[S.diff & 3] * FIVE_STEAL : botSteal[S.diff & 3], STEAL_R,
                          STEAL_AFTER);
                if (T->shove && S.diff == 3 && d < SHOVE_R && e->shoveCd == 0 && g64hp_rng_chance(&S.rng, 0.1f))
                    shove_try(i);
            }
        }
    } else if (S.style && S.state == BS_FLIGHT && S.fly == FLY_SHOT && sim_box_out(i)) {
        /* The sim: defenders box out on a shot. */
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
        if (S.state == BS_LOOSE && S.ball.pos.y < 30.0f + T->rise) {
            where = S.ball.pos;
        } else {
            g64hp_predict(&S.ball, 30.0f + T->rise, 60, &where);
        }
        g64hp_clamp_court(&where, NULL);
        if (S.style ? sim_chases(i, where) : chases(i, where)) {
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
        top *= T->holdSpeed;
    if (S.style) {
        /* The sim: hands up slows a bot, and a post up backs down at 1 a frame. */
        if (S.sim[i].handsUp)
            top *= 0.75f;
        if (S.play == PLAY_POST && S.playStep == 2 && S.state == BS_HELD && S.holder == i && top > 1.0f)
            top = 1.0f;
    }
    if (e->turboOn && e->turbo > 0.0f) {
        top *= S.state == BS_HELD && S.holder == i ? T->holdTurbo : T->turboK;
        if (!has_power(e, G64_HOOPS_SPEED))
            e->turbo -= T->turboDrain;
    } else if (e->turbo < TURBO_MAX) {
        e->turbo += T->turboFill;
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
        && S.ball.vel.y <= 0.0f && g64hp_dist_xz(ent_pos(e), S.ball.pos) < 30.0f && S.ball.pos.y > e->y + T->pickupUp
        && S.ball.pos.y < e->y + T->pickupUp + 40.0f)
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

/* 1 for a player who stands in others' way: on the floor, and not placed by the mode (the sim's inbounder). */
static s32 solid(s32 i) {
    const Ent *e = &S.ent[i];
    return !(e->inAir || e->dunk || e->hang || (S.style && S.inbHold > 0 && i == S.inbEnt));
}

/* Player a and entity b on the floor are pushed apart, inside the court: two players half each. A bot gives way to a
   player alone: a player's run and place stay their own. */
static void push_apart(s32 a, s32 b) {
    G64HPVec pa = ent_pos(&S.ent[a]), pb = ent_pos(&S.ent[b]);
    f32 dx = pb.x - pa.x, dz = pb.z - pa.z, d = g64hp_sqrt(dx * dx + dz * dz);
    f32 r = is_bot(b) ? BOT_APART : PLAYERS_APART;
    if (d >= r || !solid(a) || !solid(b))
        return;
    if (d < 0.01f) {
        dx = 1.0f;
        dz = 0.0f;
        d = 1.0f;
    }
    dx = dx / d * r;
    dz = dz / d * r;
    d = is_bot(b) ? 0.0f : (r - d) * 0.5f / r;
    pb = V(pa.x + dx * (1.0f - d), pb.y, pa.z + dz * (1.0f - d));
    g64hp_clamp_court(&pb, NULL);
    if (!is_bot(b)) {
        /* At the court's edge the one who has room moves farther. */
        pa.x = pb.x - dx;
        pa.z = pb.z - dz;
        if (g64hp_clamp_court(&pa, NULL)) {
            pb.x = pa.x + dx;
            pb.z = pa.z + dz;
            g64hp_clamp_court(&pb, NULL);
        }
        shift_ent(a, pa.x, pa.z);
    }
    shift_ent(b, pb.x, pb.z);
}

/* Entities apart: players from each other and bots from players, and two bots nearer than 16, half each. */
static void separate(void) {
    s32 a, b;
    for (a = 0; a < HUMANS; a++)
        for (b = a + 1; S.ent[a].kind == 1 && b < ENTS; b++)
            if (S.ent[b].kind)
                push_apart(a, b);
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
            if (S.style) {
                /* The sim: a bot that boxes out or screens holds its ground. It moves a quarter of the overlap. */
                f32 ka = 0.5f, kb = 0.5f;
                if (sim_set(a) && !sim_set(b)) {
                    ka = 0.25f;
                    kb = 0.75f;
                } else if (sim_set(b) && !sim_set(a)) {
                    ka = 0.75f;
                    kb = 0.25f;
                }
                d = (16.0f - d) / d;
                ea->x -= dx * d * ka;
                ea->z -= dz * d * ka;
                eb->x += dx * d * kb;
                eb->z += dz * d * kb;
                continue;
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
            f32 dy = S.ball.pos.y - (e->y + (FOOT + T->rise));
            if (dy >= dy0 || dy <= -dy0)
                continue;
        } else if (S.ball.pos.y >= e->y + T->pickupUp * (reach(e) > T->reachK ? 1.5f : 1.0f)) {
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
            /* The sim: a shooting foul's shot caught before it came down gives its free throws now. */
            if (S.style && S.andOne && !S.ftShot && !S.ent[S.holder].dunk)
                sim_ball(0);
            return;
        }
    }
    S.flight++;
    /* A shot's first frames: an opponent who reaches the ball blocks it. */
    if (S.state == BS_FLIGHT && S.fly == FLY_SHOT && S.flight <= BLOCK_FRAMES && S.dunker == NOBODY && !S.ftShot) {
        for (k = 0; k < ENTS; k++) {
            Ent *e = &S.ent[k];
            if (!e->kind || e->team == S.shotTeam || (S.blockTried & (1u << k)))
                continue;
            if (g64hp_dist_xz(ent_pos(e), S.ball.pos) < BLOCK_R * reach(e) && e->y + T->blockUp >= S.ball.pos.y - G64HP_BALL_R
                && (!S.style || sim_can_block(k))) {
                /* One try for each defender who reaches the ball. */
                S.blockTried |= 1u << k;
                if (!g64hp_rng_chance(&S.rng, T->blockChance[S.diff & 3]))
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
            else if (S.style && S.ftLeft > 0 && S.ftAgain)
                ft_setup();
            /* The sim: a dead ball at 0:00 (a basket, a last free throw made, out of bounds) ends the period, with
               no inbound. */
            else if (S.style && S.inbound >= 0 && S.clock == 0)
                clock_out();
            else if (S.style && S.inbound >= 0)
                sim_inbound(S.inbound);
            else if (S.inbound >= 0)
                inbound(S.inbound);
            else if (!S.style && S.overtime && S.phase == G64_HOOPS_SCORED)
                overtime_tip();
        }
        return;
    }
    if (S.style && sim_ball(flags))
        return;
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
            S.shotClock = T->shotClock;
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
                && S.ball.pos.y - (e->y + (FOOT + T->rise)) < T->catchDY
                && S.ball.pos.y - (e->y + (FOOT + T->rise)) > -T->catchDY) {
                give_ball(r);
                held_place();
                return;
            }
        }
        if (S.style)
            thief = sim_thief();
        else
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
        s32 taker = S.style ? sim_taker(S.banTime > 0 ? S.banEnt : -1)
                            : first_within(PICKUP_R, 0.0f, -1, S.banTime > 0 ? S.banEnt : -1, (s32)MAGNET_PICKUP_R);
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
        courtHoop[h][0] = n;
        box(v, &n, s * G64HP_POST_X - 4.0f, 0.0f, G64HP_RIM_Z - 4.0f, s * G64HP_POST_X + 4.0f, G64HP_POST_TOP0,
            G64HP_RIM_Z + 4.0f, 0x9A9AA0, 0x6A6A70);
        courtHoop[h][1] = n;
        box(v, &n, s < 0 ? s * G64HP_POST_X : bx + 2.0f, 76.0f, G64HP_RIM_Z - 2.0f, s < 0 ? bx - 2.0f : s * G64HP_POST_X,
            80.0f, G64HP_RIM_Z + 2.0f, 0x9A9AA0, 0x6A6A70);
        box(v, &n, s < 0 ? bx - 2.0f : bx, G64HP_BOARD_BASE0, G64HP_BOARD_Z0, s < 0 ? bx : bx + 2.0f,
            G64HP_BOARD_BASE1, G64HP_BOARD_Z1, 0xF8F8F8, 0xD8D8D8);
        {
            f32 fx = bx - s * 0.6f, e = 3.0f;
            f32 zs[2] = {G64HP_BOARD_Z0, G64HP_BOARD_Z1}, ys[2] = {G64HP_BOARD_BASE0, G64HP_BOARD_BASE1};
            for (i = 0; i < 2; i++) {
                c[0] = fx, c[1] = ys[i] - (i ? e : 0.0f), c[2] = G64HP_BOARD_Z0;
                c[3] = fx, c[4] = ys[i] - (i ? e : 0.0f), c[5] = G64HP_BOARD_Z1;
                c[6] = fx, c[7] = ys[i] + (i ? 0.0f : e), c[8] = G64HP_BOARD_Z1;
                c[9] = fx, c[10] = ys[i] + (i ? 0.0f : e), c[11] = G64HP_BOARD_Z0;
                quad(v, &n, c, teamColor[h]);
                c[0] = fx, c[1] = G64HP_BOARD_BASE0, c[2] = zs[i] - (i ? e : 0.0f);
                c[3] = fx, c[4] = G64HP_BOARD_BASE0, c[5] = zs[i] + (i ? 0.0f : e);
                c[6] = fx, c[7] = G64HP_BOARD_BASE1, c[8] = zs[i] + (i ? 0.0f : e);
                c[9] = fx, c[10] = G64HP_BOARD_BASE1, c[11] = zs[i] - (i ? e : 0.0f);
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
            f32 ri = G64HP_RIM_R - 0.5f, ro = G64HP_RIM_R + 2.5f, y = G64HP_RIM_Y0;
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
        courtHoop[h][2] = n;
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

static void game_over(void);

static void clock_out(void) {
    if (S.style) {
        sim_clock_out();
        return;
    }
    if (S.score[0] == S.score[1]) {
        S.overtime = 1;
        S.clock = T->overtime;
        S.shotClock = T->shotClock;
        S.possTeam = -1;
        S.phase = G64_HOOPS_SCORED;
        dead_ball(OVERTIME_WAIT, -1);
        S.ball.pos.y = G64HP_BALL_R;
        S.ball.vel = V(0.0f, 0.0f, 0.0f);
        event(G64_HOOPS_EV_OVERTIME, -1, -1, 0);
    } else {
        game_over();
    }
}

/* The arcade's overtime starts with a tip-off, as a game does. The score and the power-ups stay. */
static void overtime_tip(void) {
    s32 i;
    S.phase = G64_HOOPS_TIPOFF;
    S.phaseTimer = TIPOFF_TIME;
    tip_places();
    for (i = 0; i < ENTS; i++)
        S.ent[i].meterOn = S.ent[i].dunk = S.ent[i].hang = S.ent[i].jumpShot = S.ent[i].shove = 0;
}

static void game_over(void) {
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

/* ---- The sim variant (Basketball Sim; the sim design's sections 6 to 10)

   Nothing here runs in the arcade game: every call stands behind S.style. Its state is the sim block of S. */

/* The team of entity i, or -1. */
static s32 team_of(s32 i) {
    return i >= 0 && i < ENTS && S.ent[i].kind ? S.ent[i].team : -1;
}

/* The next inbound's spot for a ball at (x, z) that went dead: the nearest sideline, or the baseline when the ball is
   past it. A baseline spot keeps away from behind the board. */
static void out_spot(f32 x, f32 z) {
    if (x > G64HP_COURT_X || x < -G64HP_COURT_X) {
        S.inbX = sign(x) * 310.0f;
        S.inbZ = g64hp_clampf(z, 1150.0f, 1450.0f);
        if (S.inbZ > G64HP_BOARD_Z0 - 8.0f && S.inbZ < G64HP_BOARD_Z1 + 8.0f)
            S.inbZ = z < G64HP_CENTER_Z ? G64HP_BOARD_Z0 - 30.0f : G64HP_BOARD_Z1 + 30.0f;
    } else {
        S.inbX = g64hp_clampf(x, -300.0f, 300.0f);
        S.inbZ = z < G64HP_CENTER_Z ? 1140.0f : 1460.0f;
    }
}

/* The ball goes to team at the inbound spot: its taker (inbound_taker) stands there with the ball. With a teammate
   to pass to it holds the ball (inbHold) until it passes. The clocks wait for the pass's end. */
static void sim_inbound(s32 team) {
    s32 k, best = inbound_taker(team), mates = 0;
    f32 fx, fz, l;
    for (k = 0; k < ENTS; k++)
        mates += S.ent[k].kind && S.ent[k].team == team;
    S.inbRun = NOBODY;
    S.phase = G64_HOOPS_PLAY;
    S.inbHold = 0;
    S.simCounts[SC_INBOUNDS]++;
    if (best < 0) {
        S.ball.pos = V(S.inbX, G64HP_BALL_R, S.inbZ);
        make_loose(0.0f, 0.0f, 0.0f);
        return;
    }
    place_ent(best, S.inbX, S.inbZ);
    /* It faces the court's middle. */
    fx = -S.inbX;
    fz = G64HP_CENTER_Z - S.inbZ;
    l = g64hp_sqrt(fx * fx + fz * fz);
    S.ent[best].fx = l > 0.0f ? fx / l : 1.0f;
    S.ent[best].fz = l > 0.0f ? fz / l : 0.0f;
    S.possTeam = -1;
    give_ball(best);
    held_place();
    if (mates > 1) {
        S.inbHold = 1;
        S.inbEnt = best;
        S.inbWait = is_bot(best) ? g64hp_rng_range(&S.rng, 12, 24) : 100;
    }
}

/* A ball at its spot stays out of the inbound's way: bots of the other team keep 20 from the inbounder. */
static void inbound_frame(void) {
    s32 k, wait;
    Ent *e;
    if (S.inbHold == -1 && !(S.state == BS_FLIGHT && S.fly == FLY_PASS))
        S.inbHold = 0;
    if (S.inbHold <= 0)
        return;
    if (S.state != BS_HELD || S.holder != S.inbEnt || !S.ent[S.inbEnt].kind) {
        S.inbHold = 0;
        return;
    }
    e = &S.ent[S.inbEnt];
    S.inbHold++;
    {
        f32 fx = e->fx, fz = e->fz;
        place_ent(S.inbEnt, S.inbX, S.inbZ);
        e->fx = fx;
        e->fz = fz;
    }
    held_place();
    for (k = BOT0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        f32 dx, dz, d;
        if (!o->kind || o->team == e->team)
            continue;
        dx = o->x - e->x;
        dz = o->z - e->z;
        d = g64hp_sqrt(dx * dx + dz * dz);
        if (d >= 20.0f)
            continue;
        if (d < 0.01f) {
            dx = -e->fx;
            dz = -e->fz;
            d = 1.0f;
        }
        o->x = e->x + dx / d * 20.0f;
        o->z = e->z + dz / d * 20.0f;
        {
            G64HPVec pos = ent_pos(o);
            g64hp_clamp_court(&pos, NULL);
            o->x = pos.x;
            o->z = pos.z;
        }
    }
    wait = is_bot(S.inbEnt) ? S.inbWait : away(S.inbEnt) ? 40 : 100;
    if (S.inbHold > wait) {
        s32 r = best_teammate(S.inbEnt, NULL);
        if (r >= 0)
            pass_to(S.inbEnt, r, 0);
        else
            S.inbHold = 0;
    }
}

/* Free throws for shooter: n of them, after a dead ball. */
static void ft_award(s32 shooter, s32 n) {
    S.ftLeft = n;
    S.ftShooter = shooter;
    S.ftTeam = team_of(shooter);
    S.ftShot = 0;
    S.andOne = 0;
    S.inbHold = 0;
    S.phase = G64_HOOPS_FREETHROW;
    dead_ball(30, -1);
    S.ftAgain = 1;
    /* The old ball lies still on the floor until the shooter takes it at the line. */
    S.ball.pos.y = G64HP_BALL_R;
    S.ball.vel = V(0.0f, 0.0f, 0.0f);
}

/* Everyone on the line or the lane: the shooter at the free-throw line, two of the defense on the lane next to the
   rim, two of the offense farther up, the others behind the arc. */
static void ft_place(void) {
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(S.ftTeam));
    f32 s = sign(rim.x);
    s32 k, nd = 0, no = 0, nx = 0;
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 x, z;
        if (!e->kind)
            continue;
        if (k == S.ftShooter) {
            x = rim.x - s * 72.0f;
            z = G64HP_CENTER_Z;
        } else if (e->team != S.ftTeam && nd < 2) {
            x = rim.x - s * 20.0f;
            z = G64HP_CENTER_Z + (nd++ ? 52.0f : -52.0f);
        } else if (five() && e->team != S.ftTeam && nd < 3) {
            /* 5 on 5: a third defender on the lane, above the shooting team's. */
            x = rim.x - s * 90.0f;
            z = G64HP_CENTER_Z - 52.0f;
            nd++;
        } else if (e->team == S.ftTeam && no < 2) {
            x = rim.x - s * 55.0f;
            z = G64HP_CENTER_Z + (no++ ? 52.0f : -52.0f);
        } else {
            x = rim.x - s * (175.0f + 15.0f * (f32)(nx / 2));
            z = G64HP_CENTER_Z + ((nx & 1) ? 95.0f : -95.0f);
            nx++;
        }
        if (k == S.ftShooter && S.state == BS_FLIGHT)
            continue;
        place_ent(k, x, z);
        e->fx = s;
        e->fz = 0.0f;
        e->jumpShot = e->dunk = e->hang = 0;
    }
}

/* The shooter goes to the line with the ball. A shooter who left gives the free throws to a teammate; a team with
   nobody left gives the ball to the other team. */
static void ft_setup(void) {
    s32 sh = S.ftShooter, k;
    Ent *e;
    S.ftAgain = 0;
    if (team_of(sh) != S.ftTeam) {
        sh = -1;
        for (k = 0; k < ENTS && sh < 0; k++)
            if (S.ent[k].kind && S.ent[k].team == S.ftTeam)
                sh = k;
        S.ftShooter = sh;
    }
    if (sh < 0) {
        S.ftLeft = 0;
        S.phase = G64_HOOPS_SCORED;
        out_spot(S.ball.pos.x, S.ball.pos.z);
        dead_ball(30, 1 - (S.ftTeam & 1));
        return;
    }
    e = &S.ent[sh];
    S.phase = G64_HOOPS_FREETHROW;
    S.state = BS_HELD;
    S.holder = sh;
    S.lastTouch = sh;
    S.loose = 0;
    S.ftTimer = 0;
    e->holdFrames = 0;
    e->meterOn = 0;
    ft_place();
    held_place();
}

/* A free throw by i: the chance is the base times the release's timing (a player) or the bots' factor. */
static void ft_shoot(s32 i, f32 factor) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team);
    f32 chance = T->ftBase * factor;
    G64HPVec p0 = V(e->x, e->y + T->holdY, e->z), vel;
    S.ftMade = g64hp_rng_chance(&S.rng, chance > 0.92f ? 0.92f : chance);
    if (S.ftMade)
        g64hp_shoot(p0, g64hp_make_target(hoop), &vel);
    else
        g64hp_sim_miss(&S.rng, p0, hoop, &vel);
    S.flight = 0;
    S.state = BS_FLIGHT;
    S.fly = FLY_SHOT;
    S.holder = NOBODY;
    S.shooter = i;
    S.lastTouch = i;
    S.shotTeam = e->team;
    S.points = 1;
    S.live = 0;
    S.ball.pos = p0;
    S.ball.vel = vel;
    S.ftShot = 1;
    S.ftLeft--;
    e->meterOn = 0;
    e->holdFrames = 0;
    S.simCounts[SC_FTS]++;
    S.stats[e->team & 1][SS_FTA]++;
    S.rebWait = 1 + e->team;
}

/* A player at the line: B held and let go shoots; the hold's length is the timing. */
static void ft_human(s32 p, u32 b, u32 pressed) {
    Ent *e = &S.ent[p];
    if (!e->meterOn) {
        if (pressed & B_B) {
            e->meterOn = 1;
            e->meter = 0;
        }
        return;
    }
    e->meter++;
    if (!(b & B_B) || e->meter >= 16) {
        e->flash = 8;
        e->flashGood = e->meter >= 6 && e->meter <= 9;
        ft_shoot(p, g64hp_sim_timing(e->meter));
    }
}

/* After a free throw: the next, the other team's inbound after the last made, or a live rebound after the last
   missed. */
static s32 ft_next(s32 made) {
    if (S.ftLeft > 0) {
        dead_ball(30, -1);
        S.ftAgain = 1;
        return 1;
    }
    if (made) {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(S.ftTeam));
        S.phase = G64_HOOPS_SCORED;
        S.inbX = sign(rim.x) * 310.0f;
        S.inbZ = G64HP_CENTER_Z + 60.0f;
        dead_ball(T->deadTime, 1 - (S.ftTeam & 1));
        return 1;
    }
    S.phase = G64_HOOPS_PLAY;
    S.state = BS_LOOSE;
    S.loose = 0;
    S.live = 0;
    S.possTeam = -1;
    S.shotClock = T->shotClock;
    return 0;
}

/* Entity i takes the ball in the sim (from give_ball, before the ball is its): the counts of possessions, rebounds
   and loose balls lost. */
static void sim_taken(s32 i) {
    s32 t = S.ent[i].team & 1;
    if (S.rebWait) {
        S.stats[t][S.rebWait - 1 == t ? SS_OREB : SS_DREB]++;
        S.rebWait = 0;
    } else if (S.state == BS_LOOSE && S.heldTeam >= 0 && S.heldTeam != t) {
        S.stats[S.heldTeam & 1][SS_TOV]++;
    }
    if (S.heldTeam != t)
        S.stats[t][SS_POSS]++;
}

/* The sim's frame before the ball's: the inbound, and the free throws' places and timers. */
static void sim_frame(void) {
    s32 k;
    inbound_frame();
    for (k = 0; k < ENTS; k++)
        if (S.sim[k].handsUp && (k < HUMANS ? S.ent[k].kind != 1 : !S.ent[k].kind))
            S.sim[k].handsUp = 0;
    if (S.phase != G64_HOOPS_FREETHROW)
        return;
    if (S.state == BS_HELD && team_of(S.ftShooter) != S.ftTeam) {
        /* The shooter left at the line. */
        S.ftAgain = 1;
        dead_ball(10, -1);
        return;
    }
    ft_place();
    if (S.state == BS_HELD && S.holder == S.ftShooter) {
        Ent *e = &S.ent[S.ftShooter];
        S.ftTimer++;
        held_place();
        if (is_bot(S.ftShooter)) {
            if (S.ftTimer >= 30)
                ft_shoot(S.ftShooter, T->ftBot[S.diff & 3]);
        } else if (!e->meterOn && S.ftTimer >= (away(S.ftShooter) ? 40 : 100)) {
            ft_shoot(S.ftShooter, 1.0f);
        }
    }
}

/* The ball's frame in the sim, after its step. 1 when it took the frame. */
static s32 sim_ball(s32 flags) {
    /* A shot drawn to miss comes off the rim or the board softer than in the arcade, at its first touch. Long
       caroms went out of bounds. */
    if ((flags & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) && !(flags & G64HP_MADE) && S.state == BS_FLIGHT
        && S.fly == FLY_SHOT && !(S.ftShot ? S.ftMade : S.shotMade)) {
        S.ball.vel.x *= SIM_CAROM;
        S.ball.vel.z *= SIM_CAROM;
    }
    if (S.ftShot) {
        if (flags & G64HP_MADE) {
            S.ftShot = 0;
            S.score[S.ftTeam & 1] += 1;
            S.simCounts[SC_FT_MADE]++;
            S.stats[S.ftTeam & 1][SS_FTM]++;
            event(G64_HOOPS_EV_FREETHROW, S.shooter, S.ftTeam, 1);
            return ft_next(1);
        }
        if ((!S.ftMade && (flags & (G64HP_HIT_RIM | G64HP_HIT_BOARD | G64HP_HIT_FLOOR))) || S.flight > 90) {
            S.ftShot = 0;
            event(G64_HOOPS_EV_FREETHROW, S.shooter, S.ftTeam, 0);
            return ft_next(0);
        }
        return 1;
    }
    /* A shooting foul's shot that missed: free throws. A made one goes through scored. */
    if (S.andOne && !(flags & G64HP_MADE)) {
        s32 over = 0, h = S.holder;
        if (S.state == BS_LOOSE && !S.live)
            over = 1;
        else if (!S.andOneMade && S.state == BS_FLIGHT && S.fly == FLY_SHOT
                 && (flags & (G64HP_HIT_RIM | G64HP_HIT_BOARD | G64HP_HIT_FLOOR)))
            over = 1;
        else if (S.state == BS_LOOSE && (flags & G64HP_HIT_FLOOR))
            over = 1;
        else if (S.state == BS_HELD && !(h >= 0 && S.ent[h].dunk))
            over = 1;
        else if (S.state == BS_FLIGHT && S.fly == FLY_PASS)
            over = 1;
        if (over) {
            s32 n = S.andOne;
            S.andOne = 0;
            if (team_of(S.ftShooter) >= 0) {
                ft_award(S.ftShooter, n);
                return 1;
            }
        }
    }
    /* Out of bounds: the other team than the last to touch it inbounds. */
    if ((S.state == BS_LOOSE || (S.state == BS_FLIGHT && S.fly == FLY_PASS))
        && (g64hp_out(S.ball.pos) || (flags & G64HP_HIT_WALL))) {
        s32 last = team_of(S.lastTouch), team = last >= 0 ? 1 - last : S.heldTeam >= 0 ? 1 - S.heldTeam : 0;
        event(G64_HOOPS_EV_OUT, -1, team, 0);
        S.simCounts[SC_OUT]++;
        if (!S.rebWait && last >= 0 && last == S.heldTeam)
            S.stats[last & 1][SS_TOV]++;
        out_spot(S.ball.pos.x, S.ball.pos.z);
        S.ball.pos.y = G64HP_BALL_R;
        S.ball.vel = V(0.0f, 0.0f, 0.0f);
        S.andOne = 0;
        S.inbHold = 0;
        dead_ball(30, team);
        return 1;
    }
    return 0;
}

/* A pass's thief in the sim: a defender takes it only in a key or on a long pass, low, with hands up (a player) or
   facing the ball (a bot). Each defender who meets that has one try in a pass. A try that fails may tip the ball: it
   goes loose, and -2 comes back. */
static s32 sim_thief(void) {
    s32 passer = team_of(S.lastTouch), k, h, inKey = 0, longPass = S.passFrames >= 14;
    for (h = 0; h < 2; h++) {
        G64HPVec rim = g64hp_rim(h);
        f32 dx = S.ball.pos.x - rim.x, dz = S.ball.pos.z - G64HP_CENTER_Z;
        if (dx < 110.0f && dx > -110.0f && dz < 45.0f && dz > -45.0f)
            inKey = 1;
    }
    if ((!inKey && !longPass) || S.ball.pos.y >= 30.0f + T->rise)
        return -1;
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 dy;
        if (!e->kind || e->team == passer || (S.passTried & (1u << k)))
            continue;
        if (g64hp_dist_xz(ent_pos(e), S.ball.pos) >= STEAL_PASS_R * reach(e))
            continue;
        dy = S.ball.pos.y - (e->y + (FOOT + T->rise));
        if (dy >= STEAL_PASS_DY || dy <= -STEAL_PASS_DY)
            continue;
        if (is_bot(k) ? e->fx * (S.ball.pos.x - e->x) + e->fz * (S.ball.pos.z - e->z) <= 0.0f : S.sim[k].handsUp == 0)
            continue;
        S.passTried |= 1u << k;
        if (g64hp_rng_chance(&S.rng, 0.5f)) {
            S.simCounts[SC_PICKS]++;
            if (passer >= 0)
                S.stats[passer & 1][SS_TOV]++;
            return k;
        }
        if (g64hp_rng_chance(&S.rng, 0.35f)) {
            S.simCounts[SC_TIPS]++;
            make_loose(S.ball.vel.x * 0.5f + e->fx * 2.0f, 3.0f, S.ball.vel.z * 0.5f + e->fz * 2.0f);
            S.lastTouch = k;
            return -2;
        }
    }
    return -1;
}

/* Who takes a loose ball in the sim: of those in reach, the nearest. A bot that boxes out counts 10 nearer, a player
   with hands up 6 nearer, and one that faces the ball 2 nearer. */
static s32 sim_taker(s32 except) {
    s32 k, best = -1;
    f32 bs = 0.0f;
    /* Nobody takes a ball on or over a rim: it may still go in. */
    for (k = 0; k < 2; k++)
        if (g64hp_dist_xz(S.ball.pos, g64hp_rim(k)) < G64HP_RIM_R + G64HP_BALL_R && S.ball.pos.y > G64HP_RIM_Y - 4.0f)
            return -1;
    for (k = 0; k < ENTS; k++) {
        Ent *e = &S.ent[k];
        f32 d, sc;
        if (!e->kind || k == except)
            continue;
        d = g64hp_dist_xz(ent_pos(e), S.ball.pos);
        if (d >= PICKUP_R * reach(e) || S.ball.pos.y >= e->y + T->pickupUp)
            continue;
        sc = d;
        if (S.sim[k].boxOut)
            sc -= 10.0f;
        else if (S.sim[k].handsUp > 0)
            sc -= 6.0f;
        if (e->fx * (S.ball.pos.x - e->x) + e->fz * (S.ball.pos.z - e->z) > 0.0f)
            sc -= 2.0f;
        if (best < 0 || sc < bs) {
            best = k;
            bs = sc;
        }
    }
    return best;
}

/* A shot's chance in the sim for shooter i from p0, d from the rim. factor: a player's meter frames are read here;
   a bot's difficulty. */
/* The contest on shooter i: the nearest defender's distance over his reach, doubled behind the shooter and shortened
   by 1.2 with hands up. */
static f32 sim_gap(s32 i) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team));
    f32 gap = G64HP_NOBODY;
    s32 k;
    for (k = 0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        f32 g;
        if (!o->kind || o->team == e->team)
            continue;
        g = g64hp_dist_xz(ent_pos(o), ent_pos(e)) / reach(o);
        /* Behind the shooter, on the far side from the rim: half as close. */
        if ((o->x - e->x) * (rim.x - e->x) + (o->z - e->z) * (rim.z - e->z) <= 0.0f)
            g *= 2.0f;
        if (S.sim[k].handsUp > 0)
            g /= 1.2f;
        if (g < gap)
            gap = g;
    }
    return gap;
}

static f32 sim_chance(s32 i, G64HPVec p0, f32 d, s32 air, f32 factor) {
    Ent *e = &S.ent[i];
    f32 timing = 1.0f;
    (void)p0;
    if (is_bot(i)) {
        factor = T->simFactor[S.diff & 3];
    } else {
        timing = g64hp_sim_timing(e->meter);
        factor = 1.0f;
    }
    return g64hp_sim_chance(d, sim_gap(i), g64hp_sqrt(e->vx * e->vx + e->vz * e->vz), air, timing, factor);
}

/* ---- The sim's bots (the sim design's section 13)

   On offense each bot has a spot (a slot) for the possession: the handler at the top, the others on a wing, in a
   corner or at the post. Off the ball they drift between their spot and the one next to it. Near the rim the handler
   starts a play: a pick and roll, a give and go, a post up or an isolation. A bot shoots when its chance from where
   it stands passes the bar for its difficulty.

   On defense each bot guards its man: between him and the rim, closer when he has the ball, and pulled toward the
   lane when he hasn't. A bot helps on a handler who beat his defender, and two bots switch men on a screen. On a
   shot each defender boxes out its man. */

/* The place of a slot (a SLOT_ number times 2, plus 1 on the side of larger z) for team's offense. */
static G64HPVec slot_spot(s32 team, s32 slot) {
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(team));
    f32 s = sign(rim.x), side = (slot & 1) ? 1.0f : -1.0f;
    switch (slot >> 1) {
        case SLOT_TOP:
            return V(rim.x - s * 185.0f, 0.0f, rim.z);
        case SLOT_WING:
            return V(rim.x - s * 120.0f, 0.0f, rim.z + side * 105.0f);
        case SLOT_CORNER:
            return V(rim.x - s * 20.0f, 0.0f, rim.z + side * 145.0f);
        default:
            return V(rim.x - s * 35.0f, 0.0f, rim.z + side * 48.0f);
    }
}

/* The slot next to a slot, where a bot drifts: a wing and the corner below it, the post and its wing, and the top a
   step to its side. */
static G64HPVec drift_spot(s32 team, s32 slot) {
    s32 side = slot & 1;
    switch (slot >> 1) {
        case SLOT_TOP: {
            G64HPVec p = slot_spot(team, slot);
            p.z += side ? 40.0f : -40.0f;
            return p;
        }
        case SLOT_WING:
            return slot_spot(team, SLOT_CORNER * 2 + side);
        case SLOT_CORNER:
            return slot_spot(team, SLOT_WING * 2 + side);
        default:
            return slot_spot(team, SLOT_WING * 2 + side);
    }
}

/* 1 for a valid entity of team. */
static s32 on_team(s32 k, s32 team) {
    return k >= 0 && k < ENTS && S.ent[k].kind && S.ent[k].team == team;
}

/* The entity that guards k (the lowest index), or -1. */
static s32 guard_of(s32 k) {
    s32 j;
    if (k < 0 || !S.ent[k].kind)
        return NOBODY;
    for (j = 0; j < ENTS; j++)
        if (S.ent[j].kind && S.ent[j].team != S.ent[k].team && S.ent[j].man == k)
            return j;
    return NOBODY;
}

/* The distance from p to the nearest opponent of team. */
static f32 open_at(G64HPVec p, s32 team) {
    G64HPVec pts[ENTS];
    positions(pts);
    return g64hp_openness(p, pts, ENTS, opponents(team));
}

/* A new possession of team (or a roster change): the play is cleared and the bots get their slots. The holder takes
   the top; the others a wing, then a corner or the post (drawn), then the other wing, then the other corner. */
static void new_possession(s32 team, s32 holder) {
    s32 k, rank = 0, low = 0;
    S.play = PLAY_NONE;
    S.playStep = 0;
    S.playA = S.playB = NOBODY;
    S.playTeam = team;
    if (team < 0)
        return;
    if (g64hp_rng_chance(&S.rng, 0.5f))
        low = 1;
    for (k = BOT0; k < ENTS; k++) {
        if (!on_team(k, team))
            continue;
        S.sim[k].drift = (k * 16) % 60;
        if (k == holder) {
            S.sim[k].slot = SLOT_TOP * 2;
            continue;
        }
        if (five()) {
            /* 5 on 5: by place (g64hp_five_slot). */
            S.sim[k].slot = g64hp_five_slot(five_pos(k));
            continue;
        }
        switch (rank++ & 3) {
            case 0:
                S.sim[k].slot = SLOT_WING * 2 + 1;
                break;
            case 1:
                S.sim[k].slot = (low ? SLOT_POST : SLOT_CORNER) * 2;
                break;
            case 2:
                S.sim[k].slot = SLOT_WING * 2;
                break;
            default:
                S.sim[k].slot = SLOT_CORNER * 2 + 1;
                break;
        }
    }
}

/* In the sim the men change only with the ball's team, at a dead ball and with the roster: help and switches keep
   theirs in between. 1 when assign_men must run now. */
static s32 sim_new_men(void) {
    s32 dead = S.state == BS_DEAD, r = S.heldTeam != S.manTeam || (dead && !S.manDead);
    S.manTeam = S.heldTeam;
    S.manDead = dead;
    return r;
}

/* 1 for a bot that holds its ground against another bot: it boxes out, or it sets the play's screen. */
static s32 sim_set(s32 k) {
    return S.sim[k].boxOut || (S.play == PLAY_PNR && S.playStep <= 2 && k == S.playA);
}

/* A sim block needs a defender in the air, in front of the shooter: on the rim's side of him. */
static s32 sim_can_block(s32 k) {
    Ent *e = &S.ent[k], *sh;
    G64HPVec rim;
    /* A shot with a shooting foul on it is not blocked: the whistle came first. */
    if (S.andOne || !e->inAir || S.shooter < 0 || !S.ent[S.shooter].kind)
        return 0;
    sh = &S.ent[S.shooter];
    rim = g64hp_rim(g64hp_target_hoop(sh->team));
    return (e->x - sh->x) * (rim.x - sh->x) + (e->z - sh->z) * (rim.z - sh->z) > 0.0f;
}

/* Two men change places: a guards b's man and b guards a's. */
static void swap_men(s32 a, s32 b) {
    s32 m = S.ent[a].man;
    S.ent[a].man = S.ent[b].man;
    S.ent[b].man = m;
}

/* The sim's team work, once a frame before the bots: a new possession's slots, a play that lost its entities, and
   on defense the help and the switches. */
static void sim_team_frame(s32 rosterChanged) {
    s32 h = S.state == BS_HELD ? S.holder : NOBODY;
    if (h >= 0 && (S.ent[h].team != S.playTeam || rosterChanged))
        new_possession(S.ent[h].team, h);
    else if (rosterChanged)
        new_possession(-1, NOBODY);
    if (S.play > 0 && (!on_team(S.playB, S.playTeam) || (S.play != PLAY_ISO && !on_team(S.playA, S.playTeam))))
        S.play = -1;
    if (h < 0 || S.phase != G64_HOOPS_PLAY || S.inbHold != 0 || S.frame % 4 != 0)
        return;
    /* Help: a handler near the rim who beat his defender gets the nearest other defender, and the beaten one takes
       the helper's man. */
    {
        G64HPVec rim = g64hp_rim(g64hp_target_hoop(S.ent[h].team)), hp = ent_pos(&S.ent[h]);
        f32 dh = g64hp_dist_xz(hp, rim);
        s32 g = guard_of(h), k, best = NOBODY;
        f32 bd = 0.0f;
        if (dh < 80.0f && S.frame - S.helpFrame > 30
            && (g < 0 || g64hp_dist_xz(ent_pos(&S.ent[g]), rim) > dh + 10.0f)) {
            for (k = BOT0; k < ENTS; k++) {
                f32 d;
                if (k == g || !S.ent[k].kind || S.ent[k].team == S.ent[h].team)
                    continue;
                d = g64hp_dist_xz(ent_pos(&S.ent[k]), hp);
                if (best < 0 || d < bd) {
                    best = k;
                    bd = d;
                }
            }
            if (best >= 0 && bd < 90.0f) {
                if (g >= 0)
                    swap_men(best, g);
                else
                    S.ent[best].man = h;
                S.helpFrame = S.frame;
                S.simCounts[SC_HELPS]++;
            }
        }
    }
    /* A switch: the handler's defender held by the screener for 6 frames swaps men with the screener's defender. The
       roll starts. */
    if (S.play == PLAY_PNR && S.playStep == 2 && h == S.playB) {
        s32 g = guard_of(h), gs = guard_of(S.playA);
        if (g >= BOT0 && g64hp_dist_xz(ent_pos(&S.ent[g]), ent_pos(&S.ent[S.playA])) < 16.0f) {
            S.sim[g].screenFrames += 4;
            if (S.sim[g].screenFrames >= 6 && gs >= 0) {
                swap_men(g, gs);
                S.sim[g].screenFrames = 0;
                S.simCounts[SC_SWITCHES]++;
                S.playStep = 3;
                S.playFrame = S.frame;
            }
        } else if (g >= 0) {
            S.sim[g].screenFrames = 0;
        }
    }
}

/* An off-ball bot's goal on offense: its part in the play, or its slot (or the slot next to it while it drifts). */
static void sim_offense_spot(s32 i, s32 carrier) {
    Ent *e = &S.ent[i];
    s32 team = e->team;
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(team)), p;
    f32 s = sign(rim.x);
    if (S.play > 0 && S.playTeam == team && carrier >= 0) {
        if (S.play == PLAY_PNR && i == S.playA) {
            if (S.playStep <= 2) {
                /* The screen: beside the handler's defender, on the side toward the court's middle. */
                s32 g = guard_of(S.playB);
                G64HPVec hp = ent_pos(&S.ent[S.playB]), gp = g >= 0 ? ent_pos(&S.ent[g]) : g64hp_between(hp, rim, 20.0f);
                f32 side = hp.z > rim.z ? -1.0f : 1.0f;
                e->gx = gp.x - s * 4.0f;
                e->gz = gp.z + side * 12.0f;
            } else {
                e->gx = rim.x - s * 30.0f;
                e->gz = rim.z;
            }
            return;
        }
        if (S.play == PLAY_GIVEGO && i == S.playB && S.playStep == 2) {
            e->gx = rim.x - s * 25.0f;
            e->gz = rim.z + (e->z > rim.z ? 12.0f : -12.0f);
            return;
        }
        if (S.play == PLAY_POST && i == S.playA && S.playStep == 1) {
            p = slot_spot(team, SLOT_POST * 2 + (e->z > rim.z ? 1 : 0));
            e->gx = p.x;
            e->gz = p.z;
            return;
        }
        if (S.play == PLAY_ISO) {
            /* The others clear to the corners, away from the handler's side first. */
            s32 k, n = 0;
            for (k = BOT0; k < i; k++)
                n += on_team(k, team) && k != carrier;
            if (five()) {
                /* 5 on 5: the far corner, the far wing, the near corner, the far post. */
                static const s32 spot[4] = {SLOT_CORNER, SLOT_WING, SLOT_CORNER, SLOT_POST};
                s32 far = S.ent[carrier].z > rim.z ? 0 : 1;
                p = slot_spot(team, spot[n & 3] * 2 + ((n & 3) == 2 ? 1 - far : far));
                e->gx = p.x;
                e->gz = p.z;
                return;
            }
            p = slot_spot(team, (n & 1 ? SLOT_WING : SLOT_CORNER) * 2 + ((n & 1) ^ (S.ent[carrier].z > rim.z ? 0 : 1)));
            e->gx = p.x;
            e->gz = p.z;
            return;
        }
    }
    S.sim[i].drift += 4;
    if (S.sim[i].drift >= 120)
        S.sim[i].drift = 0;
    p = S.sim[i].drift >= 60 ? drift_spot(team, S.sim[i].slot) : slot_spot(team, S.sim[i].slot);
    e->gx = p.x;
    e->gz = p.z;
}

/* A defender's goal: between its man and the rim, 18 from a handler near the rim and 26 farther out; 30 from a man
   without the ball, pulled toward the lane by the help's sag. Hands up on a handler within 160. */
static void sim_defense_spot(s32 i) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(1 - e->team)), mp, at;
    f32 s = sign(rim.x), dm;
    s32 man = e->man;
    if (man < 0 || !S.ent[man].kind || S.ent[man].team == e->team) {
        e->gx = rim.x - s * 80.0f;
        e->gz = rim.z + (f32)((i % 3) - 1) * 60.0f;
        return;
    }
    mp = ent_pos(&S.ent[man]);
    dm = g64hp_dist_xz(mp, rim);
    if (S.state == BS_HELD && S.holder == man) {
        at = g64hp_between(mp, rim, dm < 120.0f ? 18.0f : 26.0f);
        S.sim[i].handsUp = dm < 160.0f;
    } else {
        G64HPVec lane = V(rim.x - s * 60.0f, 0.0f, rim.z);
        f32 k = T->helpSag[S.diff & 3];
        at = g64hp_between(mp, rim, 30.0f);
        at.x += (lane.x - at.x) * k;
        at.z += (lane.z - at.z) * k;
    }
    e->gx = at.x;
    e->gz = at.z;
}

/* A shot on its way up: defenders box out their men, 10 in front of them toward the rim, hands up. 1 when bot i did. */
static s32 sim_box_out(s32 i) {
    Ent *e = &S.ent[i];
    G64HPVec rim, at;
    s32 man = e->man;
    if (e->team == S.shotTeam || man < 0 || !S.ent[man].kind || S.ent[man].team == e->team || S.ball.vel.y <= 0.0f)
        return 0;
    rim = g64hp_rim(g64hp_target_hoop(1 - e->team));
    at = g64hp_between(ent_pos(&S.ent[man]), rim, 10.0f);
    e->gx = at.x;
    e->gz = at.z;
    S.sim[i].boxOut = 1;
    S.sim[i].handsUp = 1;
    return 1;
}

/* The play the handler starts near the rim: pick and roll 40, give and go 30, post up 20, isolation 10 (easy bots:
   isolation 50). A play that needs a bot teammate and finds none is an isolation. */
static void start_play(s32 i) {
    Ent *e = &S.ent[i];
    static const s32 weights[2][4] = {{40, 30, 20, 10}, {22, 17, 11, 50}};
    const s32 *w = weights[S.diff == 1];
    s32 r = g64hp_rng_range(&S.rng, 0, 99), play = PLAY_ISO, k, best = NOBODY, pass;
    f32 bd = 0.0f;
    G64HPVec to;
    if (r < w[0])
        play = PLAY_PNR;
    else if (r < w[0] + w[1])
        play = PLAY_GIVEGO;
    else if (r < w[0] + w[1] + w[2])
        play = PLAY_POST;
    /* Its partner: the bot teammate nearest the handler (pick and roll), a wing (give and go) or the post. */
    to = play == PLAY_PNR    ? ent_pos(e)
         : play == PLAY_POST ? slot_spot(e->team, SLOT_POST * 2 + (e->z > G64HP_CENTER_Z ? 1 : 0))
                             : slot_spot(e->team, SLOT_WING * 2 + (e->z > G64HP_CENTER_Z ? 1 : 0));
    /* 5 on 5 looks first among the places that suit the play (g64hp_five_partner), then among all. */
    for (pass = five() ? 0 : 1; pass < 2 && best < 0; pass++)
        for (k = BOT0; k < ENTS; k++) {
            f32 d;
            if (k == i || !on_team(k, e->team)
                || (pass == 0 && !g64hp_five_partner(play == PLAY_GIVEGO, five_pos(k))))
                continue;
            d = g64hp_dist2_xz(ent_pos(&S.ent[k]), to);
            if (best < 0 || d < bd) {
                best = k;
                bd = d;
            }
        }
    if (best < 0)
        play = PLAY_ISO;
    S.play = play;
    S.playStep = 1;
    S.playFrame = S.frame;
    S.playA = play == PLAY_ISO ? NOBODY : best;
    S.playB = i;
    S.playTeam = e->team;
    S.simCounts[SC_PNR + play - PLAY_PNR]++;
}

/* The bot's jump shot (or a hook): it stops, and jumps. */
static void sim_jump_shot(s32 i, f32 open) {
    Ent *e = &S.ent[i];
    e->jumpShot = 1;
    e->jumpOpen = open;
    e->vx *= 0.25f;
    e->vz *= 0.25f;
    e->gx = e->x;
    e->gz = e->z;
    block_jumps(i);
    bot_jump(e, botJump[S.diff & 3]);
}

/* The handler's way to the rim: in front of the rim, around the nearest defender. */
static void sim_drive(s32 i, s32 nd, f32 side) {
    Ent *e = &S.ent[i];
    G64HPVec rim = g64hp_rim(g64hp_target_hoop(e->team)), front, aim;
    front = V(rim.x - sign(rim.x) * 30.0f, 0.0f, rim.z + side * 14.0f);
    aim = front;
    if (nd >= 0)
        aim = g64hp_dodge(ent_pos(e), front, ent_pos(&S.ent[nd]), 30.0f);
    e->gx = aim.x;
    e->gz = aim.z;
}

/* A bot with the ball in the sim. */
static void sim_carrier(s32 i) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team), nd, mate, k, since = S.frame - S.playFrame;
    G64HPVec rim = g64hp_rim(hoop), tp;
    f32 d = g64hp_dist_xz(ent_pos(e), rim), open, need, chance, best, mine, s = sign(rim.x);
    S.sim[i].handsUp = S.sim[i].boxOut = 0;
    e->turboOn = 0;
    if (e->jumpShot || e->dunk)
        return;
    nd = nearest_opponent(i, &open);
    if (d < T->dunkR && !e->inAir && e->dunkOk) {
        start_dunk(i);
        return;
    }
    /* Behind the board no shot goes in: the bot comes out in front of the rim first. */
    if (!(S.inbHold > 0 && i == S.inbEnt) && (e->x - rim.x) * s > 6.0f) {
        sim_drive(i, nd, 0.0f);
        return;
    }
    /* The backcourt: the ball goes up the court at a walk to the top, or fast to the rim when more teammates than
       defenders are ahead of it. */
    if ((e->x - rim.x) * s < -282.0f) {
        s32 mates = 0, defs = 0;
        f32 at = (e->x - rim.x) * s;
        for (k = 0; k < ENTS; k++) {
            if (k == i || !S.ent[k].kind || (S.ent[k].x - rim.x) * s < at + 20.0f)
                continue;
            if (S.ent[k].team == e->team)
                mates++;
            else
                defs++;
        }
        if (mates > defs) {
            sim_drive(i, nd, 0.0f);
            e->turboOn = e->turbo > 20.0f;
        } else {
            tp = slot_spot(e->team, SLOT_TOP * 2);
            e->gx = tp.x;
            e->gz = tp.z;
        }
        return;
    }
    /* The shot: its chance from here passes the bar (lower for a three, and late in the shot clock). */
    /* The gap a defender will close during the jump: a fifth of it. */
    chance = g64hp_sim_chance(d, sim_gap(i) * 0.8f, 0.0f, 1, 1.0f, T->simFactor[S.diff & 3]);
    need = T->shootOver[S.diff & 3] * (g64hp_beyond_arc(ent_pos(e), hoop) ? 0.75f : 1.0f);
    if (S.shotClock < 80)
        need = 0.0f;
    else if (S.shotClock < 160 && need > 0.3f)
        need = 0.3f;
    if (e->holdFrames >= 6 && chance > need && d < 215.0f) {
        S.stats[e->team & 1][SS_CHOSE] += (s32)(chance * 1000.0f);
        sim_jump_shot(i, open);
        return;
    }
    /* A player who calls for the ball gets it. */
    if (e->passCd == 0)
        for (k = 0; k < HUMANS; k++)
            if (S.ent[k].kind == 1 && S.ent[k].team == e->team && S.ent[k].called > 0 && lane_open(i, k)) {
                pass_to(i, k, 1);
                return;
            }
    /* The play. */
    if (S.play == PLAY_NONE && S.playTeam == e->team && d < 200.0f) {
        start_play(i);
        since = 0;
    }
    if (S.play > 0 && S.playTeam == e->team) {
        s32 a = S.playA;
        switch (S.play) {
            case PLAY_PNR:
                if (i != S.playB)
                    break;
                if (S.playStep == 1) {
                    /* It waits at the top for the screen. */
                    e->gx = e->x;
                    e->gz = e->z;
                    if (since > 40 || g64hp_dist_xz(ent_pos(&S.ent[a]), V(S.ent[a].gx, 0.0f, S.ent[a].gz)) < 8.0f) {
                        S.playStep = 2;
                        S.playFrame = S.frame;
                    }
                    return;
                }
                if (S.playStep == 2) {
                    /* Around the screen's side. */
                    sim_drive(i, nd, S.ent[a].z > e->z ? 1.0f : -1.0f);
                    if (since > 20) {
                        S.playStep = 3;
                        S.playFrame = S.frame;
                    }
                    return;
                }
                /* The read: the roller when he is open, else a pull-up when open, else the drive. */
                if (e->passCd == 0 && open_at(ent_pos(&S.ent[a]), e->team) > 35.0f && lane_open(i, a)) {
                    S.play = -1;
                    pass_to(i, a, 1);
                    return;
                }
                if (open > 40.0f && d < 150.0f && chance > 0.25f) {
                    S.stats[e->team & 1][SS_CHOSE] += (s32)(chance * 1000.0f);
                    S.play = -1;
                    sim_jump_shot(i, open);
                    return;
                }
                if (since > 40)
                    S.play = -1;
                sim_drive(i, nd, 0.0f);
                return;
            case PLAY_GIVEGO:
                if (S.playStep == 1 && i == S.playB) {
                    if (e->passCd == 0 && lane_open(i, a)) {
                        S.playStep = 2;
                        S.playFrame = S.frame;
                        pass_to(i, a, 1);
                    } else if (since > 40) {
                        S.play = -1;
                    }
                    return;
                }
                if (S.playStep == 2 && i == a) {
                    if (e->passCd == 0 && open_at(ent_pos(&S.ent[S.playB]), e->team) > 30.0f
                        && lane_open(i, S.playB)) {
                        S.play = -1;
                        pass_to(i, S.playB, 1);
                    } else if (since > 25) {
                        S.play = -1;
                    }
                    return;
                }
                break;
            case PLAY_POST:
                if (S.playStep == 1 && i == S.playB) {
                    G64HPVec ps = slot_spot(e->team, SLOT_POST * 2 + (S.ent[a].z > rim.z ? 1 : 0));
                    if (e->passCd == 0 && g64hp_dist_xz(ent_pos(&S.ent[a]), ps) < 20.0f && lane_open(i, a)) {
                        S.playStep = 2;
                        S.playFrame = S.frame;
                        pass_to(i, a, 1);
                    } else if (since > 60) {
                        S.play = -1;
                    }
                    return;
                }
                if (S.playStep == 2 && i == a) {
                    /* The back down: toward the rim; a hook under 50; out to a shooter when two defenders come. */
                    s32 near = 0;
                    for (k = 0; k < ENTS; k++)
                        near += S.ent[k].kind && S.ent[k].team != e->team
                                && g64hp_dist_xz(ent_pos(&S.ent[k]), ent_pos(e)) < 30.0f;
                    if (near >= 2 && e->passCd == 0) {
                        mate = best_teammate(i, NULL);
                        if (mate >= 0 && lane_open(i, mate)) {
                            S.play = -1;
                            pass_to(i, mate, 1);
                            return;
                        }
                    }
                    if (d < 50.0f || (since > 40 && chance > 0.25f)) {
                        S.stats[e->team & 1][SS_CHOSE] += (s32)(chance * 1000.0f);
                        S.play = -1;
                        sim_jump_shot(i, open);
                        return;
                    }
                    if (since > 40)
                        S.play = -1;
                    e->gx = rim.x - s * 30.0f;
                    e->gz = rim.z;
                    return;
                }
                break;
            default:
                if (since > 80)
                    S.play = -1;
                sim_drive(i, nd, 0.0f);
                return;
        }
    }
    /* No play: a pass to a teammate more open, or away from a defender in front; else the drive. */
    if (e->passCd == 0) {
        mate = best_teammate(i, &best);
        mine = open - d * 0.25f;
        if (mate >= 0 && (best > mine + 20.0f || e->closeFrames >= 8 || e->holdFrames > 60) && lane_open(i, mate)) {
            pass_to(i, mate, 1);
            return;
        }
    }
    sim_drive(i, nd, 0.0f);
}

/* At a jump shot's release: a defender in front within 16 times his reach, in the air or closing faster than 1 a
   frame, fouls with the row's chance. A made shot gives 1 free throw; a miss 2, or 3 for a three. */
static void sim_shooting_foul(s32 i, s32 made) {
    Ent *e = &S.ent[i];
    s32 hoop = g64hp_target_hoop(e->team), k, best = -1;
    G64HPVec rim = g64hp_rim(hoop);
    f32 bd = 0.0f;
    if (S.andOne)
        return;
    for (k = 0; k < ENTS; k++) {
        Ent *o = &S.ent[k];
        f32 dx, dz, d, closing;
        if (!o->kind || o->team == e->team)
            continue;
        dx = e->x - o->x;
        dz = e->z - o->z;
        d = g64hp_sqrt(dx * dx + dz * dz);
        if (d >= 16.0f * reach(o) || d < 0.01f)
            continue;
        if ((o->x - e->x) * (rim.x - e->x) + (o->z - e->z) * (rim.z - e->z) <= 0.0f)
            continue;
        closing = (o->vx * dx + o->vz * dz) / d;
        if (closing <= 1.0f && !o->inAir)
            continue;
        if (best < 0 || d < bd) {
            best = k;
            bd = d;
        }
    }
    if (best < 0 || !g64hp_rng_chance(&S.rng, T->foulShoot))
        return;
    {
        s32 pts = g64hp_beyond_arc(ent_pos(e), hoop) ? 3 : 2, t = S.ent[best].team;
        S.andOne = pts;
        S.andOneMade = made;
        S.ftShooter = i;
        S.teamFouls[t]++;
        S.stats[t & 1][SS_FOULS]++;
        S.simCounts[SC_FOULS]++;
        /* The event doesn't tell yet that the shot goes in: scored gives an and-one's. */
        event(G64_HOOPS_EV_FOUL, best, t, pts);
        S.foulBy = best;
        S.foulTeam = t;
    }
}

/* A failed steal by i on holder h may be a reach-in (foul_on). */
static void foul_on(s32 i, s32 h);
static void reach_in(s32 i, s32 h) {
    if (!g64hp_rng_chance(&S.rng, is_bot(i) ? T->foulReachBot : T->foulReachPlayer))
        return;
    foul_on(i, h);
}

/* A player's foul on purpose (C-right): on the other team's ball handler within a steal's reach, in play, with fouls
   on. It counts as a reach-in that always happens. */
static void foul_try(s32 i) {
    Ent *e = &S.ent[i];
    s32 h = S.holder;
    if (!S.fouls || S.state != BS_HELD || h < 0 || S.ent[h].team == e->team || S.inbHold != 0 || S.andOne
        || S.phase != G64_HOOPS_PLAY || g64hp_dist_xz(ent_pos(e), ent_pos(&S.ent[h])) > PLAYER_STEAL_R * reach(e))
        return;
    foul_on(i, h);
}

/* Entity i's foul on holder h: a team foul. In the bonus it gives h two free throws, else an inbound. */
static void foul_on(s32 i, s32 h) {
    s32 t = S.ent[i].team;
    S.teamFouls[t]++;
    S.stats[t & 1][SS_FOULS]++;
    S.simCounts[SC_FOULS]++;
    if (S.teamFouls[t] >= T->bonusAt) {
        event(G64_HOOPS_EV_FOUL, i, t, 2);
        ft_award(h, 2);
    } else {
        event(G64_HOOPS_EV_FOUL, i, t, 0);
        out_spot(S.ent[h].x, S.ent[h].z);
        S.ball.pos = V(S.ent[h].x, G64HP_BALL_R, S.ent[h].z);
        S.ball.vel = V(0.0f, 0.0f, 0.0f);
        dead_ball(30, 1 - t);
    }
}

/* A failed block of a dunk by k may be a foul on dunker: 2 free throws, or 1 when the dunk goes in. */
static void dunk_foul(s32 dunker, s32 k) {
    s32 t = S.ent[k].team;
    if (!S.fouls || S.andOne || !g64hp_rng_chance(&S.rng, T->foulDunk))
        return;
    S.andOne = 2;
    S.andOneMade = 0;
    S.ftShooter = dunker;
    S.teamFouls[t]++;
    S.stats[t & 1][SS_FOULS]++;
    S.simCounts[SC_FOULS]++;
    event(G64_HOOPS_EV_FOUL, k, t, 2);
    S.foulBy = k;
    S.foulTeam = t;
}

/* The game clock ran out in the sim: a break after quarters 1 to 3 (halftime after the second), an overtime of 1
   minute after a tie, or the game's end. */
static void sim_clock_out(void) {
    if (S.period < T->periods || S.score[0] == S.score[1]) {
        if (S.period >= T->periods) {
            S.overtime = 1;
            event(G64_HOOPS_EV_OVERTIME, -1, -1, 0);
        } else {
            event(G64_HOOPS_EV_PERIOD, -1, -1, S.period);
        }
        S.simCounts[SC_PERIODS]++;
        S.simCounts[SC_BREAKS]++;
        S.phase = G64_HOOPS_BREAK;
        S.phaseTimer = S.period == 2 ? T->halfTime : T->breakTime;
        /* The next period's inbound: at midcourt. */
        S.inbX = 0.0f;
        S.inbZ = 1460.0f;
        S.ftLeft = S.ftShot = S.andOne = S.inbHold = 0;
        dead_ball(100000, -1);
        S.ball.pos.y = G64HP_BALL_R;
        S.ball.vel = V(0.0f, 0.0f, 0.0f);
        return;
    }
    S.simCounts[SC_PERIODS]++;
    game_over();
}

/* The team that inbounds at period's start. The team that lost the opening tip inbounds the second and third
   quarters and the overtimes; the winner the fourth. */
static s32 period_team(s32 period) {
    s32 lost = S.tipWinner == 1 ? 0 : 1;
    return period == 4 ? 1 - lost : lost;
}

/* A break's end: the next period starts with an inbound at midcourt (sim_clock_out sets the spot). */
static void next_period(void) {
    S.period++;
    S.teamFouls[0] = S.teamFouls[1] = 0;
    S.clock = S.period > T->periods ? T->overtime : S.minutes * 1200;
    S.possTeam = -1;
    S.shotClock = T->shotClock;
    sim_inbound(period_team(S.period));
}

/* Gives up the bots' actors and the match ball's actor. */
static void free_actors(void) {
    s32 k;
    for (k = 0; k < BOTS; k++) {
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

/* The camera's height and distance in front of the court's middle: the variant's, a little farther back in 5 on 5. */
#define FIVE_CAM 1.15f
static f32 cam_y(void) {
    return five() ? T->camY * FIVE_CAM : T->camY;
}

static f32 cam_z(void) {
    return five() ? T->camZ * FIVE_CAM : T->camZ;
}

/* Half the width that a 4:3 view shows at height y and depth z. The depth is along the camera's look, from its place to
   the point it looks at. */
static f32 view_half(f32 y, f32 z) {
    f32 ly = T->lookY - cam_y(), lz = T->lookZ - cam_z(), l = g64hp_sqrt(ly * ly + lz * lz);
    return ((y - cam_y()) * ly + (z - G64HP_CENTER_Z - cam_z()) * lz) / l * 0.5523f;
}

/* Each player's own camera goes with the shared one (to is where that goes), and aside as far as the player's glove
   needs to be in view, and no farther than the ball stays in view. */
static void own_cameras(f32 to, f32 ease) {
    s32 i, follow = S.phase == G64_HOOPS_PLAY || S.phase == G64_HOOPS_SCORED || S.phase == G64_HOOPS_TIPOFF;
    f32 ballHalf = view_half(S.ball.pos.y, S.ball.pos.z) - VIEW_MARGIN;
    for (i = 0; i < HUMANS; i++) {
        const Ent *e = &S.ent[i];
        f32 x = to;
        if (e->kind != 1) {
            S.camOwn[i] = S.camX;
            continue;
        }
        if (follow) {
            f32 half = view_half(e->y + FOOT, e->z) - VIEW_MARGIN;
            x = g64hp_clampf(x, e->x - half, e->x + half);
            x = g64hp_clampf(x, S.ball.pos.x - ballHalf, S.ball.pos.x + ballHalf);
        }
        S.camOwn[i] += (x - S.camOwn[i]) * ease;
    }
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
    if (S.phase == G64_HOOPS_TIPOFF && !S.overtime) {
        /* Before a game's ball goes up the settings may still change. */
        if (S.style != S.wantStyle || S.fouls != S.wantFouls) {
            S.style = S.wantStyle;
            S.fouls = S.wantFouls;
            memset(&S.period, 0, sizeof S - offsetof(HoopsState, period));
            S.period = S.style ? 1 : 0;
            S.tipWinner = S.inbEnt = S.ftShooter = S.ftTeam = S.style ? NOBODY : 0;
            S.shotClock = T->shotClock;
        }
        S.size = S.wantSize;
        S.minutes = S.wantMinutes;
        S.diff = S.wantDiff;
        S.power = T->powerups ? S.wantPower : 0;
        S.clock = S.minutes * 1200;
    }
    S.frame++;
    rosterWas = S.roster;
    roster();
    if (S.style ? S.roster != rosterWas || sim_new_men() : S.roster != rosterWas || S.frame % 40 == 0)
        assign_men();
    if (S.style)
        sim_team_frame(S.roster != rosterWas);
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
            S.ball.pos = V(0.0f, 40.0f + T->rise, G64HP_CENTER_Z);
            make_loose(0.0f, 9.0f, 0.0f);
            S.lastTouch = NOBODY;
        }
    } else if (S.phase == G64_HOOPS_BREAK) {
        if (--S.phaseTimer <= 0)
            next_period();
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
    inbound_run();
    if (S.style)
        sim_frame();
    ball_frame();
    powerups_frame();
    /* The clocks: the game clock runs while the ball is live; the shot clock while a team has the ball. At 0 the game
       clock waits for a shot on its way: it counts when it goes in. */
    if (S.phase == G64_HOOPS_PLAY && S.state != BS_DEAD && S.inbHold == 0) {
        /* The sim: a shooting foul stops the game clock while its shot flies (andOne is 0 in the arcade). */
        if (S.clock > 0 && !S.andOne)
            S.clock--;
        if (S.clock == 0 && !shot_pending())
            clock_out();
        if (S.phase == G64_HOOPS_PLAY && S.possTeam >= 0 && !(S.state == BS_FLIGHT && S.fly == FLY_SHOT)) {
            if (--S.shotClock <= 0) {
                s32 team = 1 - S.possTeam;
                event(G64_HOOPS_EV_SHOTCLOCK, -1, S.possTeam, 0);
                if (S.style)
                    S.stats[S.possTeam & 1][SS_TOV]++;
                S.ball.pos = V(S.ball.pos.x, S.ball.pos.y > G64HP_BALL_R ? S.ball.pos.y : G64HP_BALL_R,
                               S.ball.pos.z);
                S.possTeam = -1;
                S.shotClock = T->shotClock;
                S.phase = G64_HOOPS_SCORED;
                dead_ball(20, team);
                if (S.style)
                    out_spot(S.ball.pos.x, S.ball.pos.z);
            }
        }
    }
    if (S.style && S.shotClock > S.simCounts[SC_SHOT_MAX])
        S.simCounts[SC_SHOT_MAX] = S.shotClock;
    /* The shared camera follows the ball, a little ahead of the team that has it. */
    {
        s32 who = S.state == BS_HELD ? S.holder : S.state == BS_FLIGHT && S.fly == FLY_PASS ? S.lastTouch : NOBODY;
        f32 ahead = 0.0f;
        f32 to;
        if (S.style) {
            /* The sim: ahead of the team that holds the ball, which changes only on a turnover. At free throws the
               camera frames the line; between periods and after a game, the middle. */
            if (S.heldTeam == 0 || S.heldTeam == 1)
                ahead = sign(g64hp_rim(g64hp_target_hoop(S.heldTeam)).x) * T->camAhead;
            if (S.phase == G64_HOOPS_FREETHROW && S.ftShooter >= 0)
                to = 0.55f * g64hp_rim(g64hp_target_hoop(S.ftTeam)).x;
            else if (S.phase == G64_HOOPS_GAMEOVER || S.phase == G64_HOOPS_BREAK)
                to = 0.0f;
            else if (S.inbHold > 0 || S.inbRun >= 0)
                /* An inbound: the spot and the court in front of it. */
                to = g64hp_clampf(S.inbX, -INBOUND_CAM, INBOUND_CAM);
            else
                to = g64hp_clampf(S.ball.pos.x + ahead, -T->camClamp, T->camClamp);
            S.camX += (to - S.camX) * T->camEase;
            own_cameras(to, T->camEase);
        } else {
        if (who >= 0 && S.ent[who].kind)
            ahead = sign(g64hp_rim(g64hp_target_hoop(S.ent[who].team)).x) * T->camAhead;
        /* After a game: the middle of the court. */
        to = S.phase == G64_HOOPS_GAMEOVER ? 0.0f : g64hp_clampf(S.ball.pos.x + ahead, -T->camClamp, T->camClamp);
        S.camX += (to - S.camX) * (S.phase == G64_HOOPS_GAMEOVER ? 0.08f : T->camEase);
        own_cameras(to, S.phase == G64_HOOPS_GAMEOVER ? 0.08f : T->camEase);
        }
    }
    /* What the game gets of each player: the stick, and A (the player's, or the mode's for a jump). */
    for (i = 0; i < HUMANS; i++) {
        u32 b = i < players ? buttons[i] : 0;
        /* A player in the match jumps with B (jumpB); the player's A is the mode's. */
        if (S.ent[i].kind == 1)
            S.outButtons[i] = (S.ent[i].jumpB && (b & B_B) ? B_A : 0) | (S.ent[i].forceA > 0 ? B_A : 0);
        else
            S.outButtons[i] = b & B_A;
        if (S.ent[i].kind != 1)
            player_stick(b, i < players ? stickX[i] : 0, i < players ? stickY[i] : 0, &S.outX[i], &S.outY[i]);
        /* The sim's free throws, and its inbounder: the mode places them, and the game gets no stick and no A. */
        if (S.style && S.ent[i].kind == 1 && (S.phase == G64_HOOPS_FREETHROW || (S.inbHold > 0 && i == S.inbEnt)))
            S.outButtons[i] = S.outX[i] = S.outY[i] = 0;
        /* Who runs to an inbound: the stick points at the spot. */
        if (S.ent[i].kind == 1 && i == S.inbRun) {
            f32 x, z;
            G64HPVec dir;
            inbound_spot(S.ent[i].team, &x, &z);
            dir = g64hp_dir_xz(ent_pos(&S.ent[i]), V(x, 0.0f, z));
            S.outButtons[i] = 0;
            S.outX[i] = (s32)(dir.x * 80.0f);
            S.outY[i] = (s32)(dir.z * -80.0f);
        }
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

/* The x of player p's camera: their own (own_cameras), or the shared one for who has no team. */
static f32 cam_x(s32 p) {
    return p >= 0 && p < HUMANS && S.ent[p].kind == 1 ? S.camOwn[p] : S.camX;
}

/* After MoveCam, for each player's camera: the side view. */
void G64HoopsCamera(void) {
    s32 isBall;
    f32 x;
    if (!G64HoopsRunning())
        return;
    x = cam_x(G64ActorOwner(&hand, &isBall));
    cameraInfo.actor.pos.x = x;
    /* The camera looks at y 35, above the floor, from 390 in front of the court's middle. The stands' billboards show
       whole (g64arena.c), and the near sideline lies at about row 216 of 240, above the Bar scorebug
       (g64hoopshud.c). The sim's camera is lower and closer (its row of the tuning). */
    cameraInfo.actor.pos.y = T->lookY;
    cameraInfo.actor.pos.z = G64HP_CENTER_Z + T->lookZ;
    camera.pos.x = x;
    camera.pos.y = cam_y();
    camera.pos.z = G64HP_CENTER_Z + cam_z();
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
    for (k = 0; k < BOTS; k++) {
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
    for (k = 0; k < BOTS; k++)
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

/* The sim's longer arms and legs, in a view draw only: the leg, arm and hand lengths from the variant's row for a
   glove of the match drawn with the game's own model, and the feet's height above the floor. Every machine draws them
   the same: the row comes from the hashed variant. */
s32 G64HoopsLimbs(Actor *a, f32 *leg, f32 *arm, f32 *hand, f32 *air) {
    s32 k, p, isBall, glove = -1;
    if (!g64ViewDraw || a == NULL || !G64HoopsRunning() || !S.style)
        return 0;
    for (k = 0; k < BOTS; k++)
        if (botActor[k] != NULL && a == botActor[k] && S.ent[BOT0 + k].kind)
            glove = BOT0 + k;
    if (glove < 0) {
        p = G64ActorOwner(a, &isBall);
        if (p >= 0 && p < HUMANS && !isBall && S.ent[p].kind == 1)
            glove = p;
    }
    if (glove < 0)
        return 0;
    /* The feet's height above the floor, in the model's units. */
    *air = S.ent[glove].y / (GLOVE_SCALE * (has_power(&S.ent[glove], G64_HOOPS_BIG) ? 1.5f : 1.0f));
    *leg = (f32)T->legPct / 100.0f;
    *arm = (f32)T->armPct / 100.0f;
    *hand = (f32)T->handPct / 100.0f;
    return 1;
}

s32 G64HoopsActor(Actor *a) {
    s32 k;
    if (a == NULL || !G64HoopsRunning())
        return 0;
    if (ballActor != NULL && a == ballActor)
        return 1;
    for (k = 0; k < BOTS; k++)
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
    /* The sim's longer gloves: its marks are higher. */
    big += T->markLift;
    /* A shooter's mark stays high while the shot leaves the glove. */
    if (S.state == BS_FLIGHT && S.fly == FLY_SHOT && S.shooter == i && S.flight < MARK_RELEASE)
        return e->y + FOOT + 55.0f + big;
    /* The sim's inbounder stands off the court: its mark stays low. */
    if (S.state == BS_HELD && S.holder == i && !(S.style && S.inbHold > 0 && i == S.inbEnt))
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
    if (T->rise == 0.0f) {
        draw_quads(v, 0, courtOpaque);
    } else {
        /* The sim's higher hoops: the posts grow from the floor, and the rest of each hoop goes up by the rise. */
        s32 h, from = 0;
        for (h = 0; h < 2; h++) {
            draw_quads(v, from, courtHoop[h][0]);
            pop_matrix();
            push_matrix(0.0f, 0.0f, 0.0f, 0.25f, 0.25f * (G64HP_POST_TOP0 + T->rise) / G64HP_POST_TOP0, 0.25f, 0.0f);
            draw_quads(v, courtHoop[h][0], courtHoop[h][1]);
            pop_matrix();
            push_matrix(0.0f, T->rise, 0.0f, 0.25f, 0.25f, 0.25f, 0.0f);
            draw_quads(v, courtHoop[h][1], courtHoop[h][2]);
            pop_matrix();
            push_matrix(0.0f, 0.0f, 0.0f, 0.25f, 0.25f, 0.25f, 0.0f);
            from = courtHoop[h][2];
        }
        draw_quads(v, from, courtOpaque);
    }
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
        /* A foul's event in a basket's frame doesn't hide the basket from the crowd. */
        s32 basket = S.evKind == G64_HOOPS_EV_FOUL && S.bkKind && S.bkFrame == S.evFrame;
        m.evKind = basket ? S.bkKind : S.evKind;
        m.evTeam = basket ? S.bkTeam : S.evTeam;
        m.evFrame = S.evFrame;
        G64ArenaCall(&m);
    }
    /* On the floor: the ring under the ball's holder, the power-ups' rings and the shadows. */
    draw_mode(1, 1);
    if (S.state == BS_HELD && S.holder >= 0 && S.ent[S.holder].kind)
        ring(sh, S.ent[S.holder].x, S.ent[S.holder].z, 16.0f, teamColor[S.ent[S.holder].team & 1]);
    /* The sim's free throws: a white ring round the shooter. */
    if (S.style && S.phase == G64_HOOPS_FREETHROW && S.ftShooter >= 0 && S.ent[S.ftShooter].kind) {
        const Ent *f = &S.ent[S.ftShooter];
        ring(sh, f->x, f->z, 21.0f, 0xFFFFFF);
        /* While B is held, a gold ring closes on the shooter. It is white in the best release, held 6 to 9
           frames. */
        if (f->meterOn)
            ring(sh, f->x, f->z, 19.0f - (f32)(f->meter > 14 ? 14 : f->meter),
                 f->meter >= 6 && f->meter <= 9 ? 0xFFFFFF : 0xF0C020);
    }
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
        /* The camera follows the ball and can lose this player's glove at a side: its mark waits at that side's edge,
           at the glove's height and depth. The edge is the view's: 4:3, or wider in a widened window (G64ArenaWide). */
        if (g64ViewDraw) {
            f32 half = view_half(top, e->z) * G64ArenaWide() - 10.0f, dx = e->x - cam_x(viewer);
            if (half > 20.0f && (dx > half || dx < -half)) {
                f32 x = cam_x(viewer) + (dx > 0.0f ? half : -half);
                triangle(sh, x, top + 1.0f, e->z - 0.5f, 9.0f, 0xFFFFFF);
                triangle(sh, x, top + 1.0f, e->z, 6.5f, teamColor[e->team & 1]);
            }
        }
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
        /* The sim draws no meter: only the release's flash, a small square. */
        if (!T->meterDrawn) {
            if (e->flash)
                flat_quad(sh, x - 1.0f, y + 30.0f + T->markLift, z, 8.0f, 8.0f, e->flashGood ? 0xFFFFFF : 0x808080);
            continue;
        }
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
        for (i = 0; i < 5; i++)
            m.power[t][i] = 0;
    for (i = 0; i < ENTS; i++) {
        const Ent *e = &S.ent[i];
        if (e->kind && (e->team == 0 || e->team == 1) && n[e->team] < (five() ? 5 : 4) && shown_power(e))
            m.power[e->team][n[e->team]++] = shown_power(e);
    }
    m.evKind = S.evKind;
    m.evPlayer = S.evPlayer;
    m.evTeam = S.evTeam;
    m.evValue = S.evValue;
    m.evFrame = S.evFrame;
    m.bkKind = S.bkKind;
    m.bkTeam = S.bkTeam;
    m.bkFrame = S.bkFrame;
    m.winner = S.winner;
    m.color[0] = teamColor[0];
    m.color[1] = teamColor[1];
    for (i = 0; i < 6; i++)
        m.powerColor[i] = powerColor[i];
    m.style = S.style;
    m.period = S.period;
    for (t = 0; t < 2; t++)
        m.bonus[t] = S.style && S.fouls && S.teamFouls[1 - t] >= T->bonusAt;
    m.shotShowUnder = T->shotShowUnder;
    G64HudDraw(&m);
    return 1;
}

static u32 hash_words(u32 h, size_t from, size_t to) {
    const u8 *p = (const u8 *)&S;
    u32 w;
    size_t i;
    for (i = from; i + 4 <= to; i += 4) {
        memcpy(&w, p + i, 4);
        h = (h ^ w) * 16777619u;
    }
    return h;
}

/* 1 when the bytes of S from from to to are all 0. */
static s32 all_zero(size_t from, size_t to) {
    const u8 *p = (const u8 *)&S;
    size_t i;
    for (i = from; i < to; i++)
        if (p[i])
            return 0;
    return 1;
}

u32 G64HoopsHash(void) {
    u32 h = 2166136261u;
    size_t end = offsetof(HoopsState, wantStyle), ent4 = offsetof(HoopsState, ent) + OLD_ENTS * sizeof(Ent),
           ent5 = offsetof(HoopsState, ent) + ENTS * sizeof(Ent),
           sim4 = offsetof(HoopsState, sim) + OLD_ENTS * sizeof(SimEnt),
           sim5 = offsetof(HoopsState, sim) + ENTS * sizeof(SimEnt);
    if (!S.used)
        return 0;
    /* The arcade's hash covers what S held before the sim variant. The sim block counts only in the sim. Both walk S
       as it was before 5 on 5, without the fifth bots. The fifth bots come last, once one of their words is not 0:
       until a game of 5 on 5, the hash is the one it was before. */
    if (S.style || S.wantStyle)
        end = sizeof S;
    h = hash_words(h, 0, ent4);
    h = hash_words(h, ent5, end < sim4 ? end : sim4);
    if (end > sim5)
        h = hash_words(h, sim5, end);
    if (!all_zero(ent4, ent5))
        h = hash_words(h, ent4, ent5);
    if (end > sim4 && !all_zero(sim4, sim5))
        h = hash_words(h, sim4, sim5);
    return h ? h : 1;
}

PORT_C_END
