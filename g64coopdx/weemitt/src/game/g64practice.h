/* g64coopdx: practice's game side (g64practice.c; docs/console-faithful.md, milestone 10). The random number rule
   of Singleplayer's one-player sessions, the time of a level's end, and the reads of practice's Inspect window and
   trainers. Only plain C types: src/client/netplay.c and instances.c include this file too. */
#ifndef G64PRACTICE_H
#define G64PRACTICE_H

#include "g64moonaim.h"
#include "g64bosswin.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The random number rule. The game's numbers come from one seed (maths.c, Random), which each level start sets to
   0x6151F (SeedRandom).
     G64_RNG_NORMAL  the game's own numbers.
     G64_RNG_LOCK    the seed is held: each frame starts with the held seed.
     G64_RNG_START   each level start sets the seed to the rule's seed in place of 0x6151F.
   An event (src/client/cheats.h, G64_CHEAT_RNG) changes the rule at a frame. Its actions: */
#define G64_RNG_NORMAL 0
#define G64_RNG_LOCK 1
#define G64_RNG_START 2
#define G64_RNG_MODES 3
#define G64_RNG_DO_NORMAL 0 /* back to the game's own numbers */
#define G64_RNG_DO_LOCK 1   /* hold the seed as it is now */
#define G64_RNG_DO_START 2  /* each level start gets the seed as it is now */
#define G64_RNG_DO_STEP 3   /* one call of Random now; a held seed moves with it */
#define G64_RNG_DO_RULE 4   /* the rule is mode and seed (the host's copy, after a load) */
#define G64_RNG_ACTIONS 5

/* The rule of a game that is about to start its level (the instance's start). */
void G64PracticeRngStart(int mode, unsigned seed);
/* An event's action. mode and seed count only for G64_RNG_DO_RULE. */
void G64PracticeRngEvent(int action, int mode, unsigned seed);
/* The rule now, and the number of events that changed it in this game. */
void G64PracticeRngRule(int *mode, unsigned *seed, unsigned *changes);
/* At the start of each frame's update: a held seed goes back in. */
void G64PracticeFrame(void);
/* From SeedRandom: the seed of a level's start, in place of the game's own. */
void G64PracticeSeed(void);
/* The seed now, and the calls of Random since the level started. */
void G64PracticeRng(unsigned *seed, unsigned *calls);
/* The rule's part of the state hash (src/rollback/engine_game.c): 0 while the rule is normal. */
unsigned G64PracticeHash(void);
/* Practice's ball controls for this game: 1 Normal (reversed on Medium and Hard), 0 Easy. */
void G64PracticeBall(int normal);

/* The in-game timer of the player in the globals, in game frames (20 a second). */
int G64PracticeLevelTime(void);

/* What Inspect shows (G64PracticeInspect): the glove, the ball, the camera, the random numbers, and the level's
   actors nearest the glove. Reading it changes nothing. */
#define G64_INSPECT_ACTORS 8
typedef struct {
    float pos[3], vel[3];
    int action, actionTime, lock, onGround;
    int health, lives, garibs;
} G64InspectGlove;
typedef struct {
    float pos[3], vel[3];
    int form, onGround, held;
} G64InspectBall;
typedef struct {
    int type, mode, hits;
    float pos[3], distance;
} G64InspectActor;
typedef struct G64Inspect {
    G64InspectGlove glove;
    G64InspectBall ball;
    float camera[3], focus[3], cameraAngle;
    unsigned seed, calls;
    int rngMode;
    unsigned rngSeed;
    int level, levelFrames, framesRun;
    int actors, actorCount; /* the level's actors, and how many are in actor[] */
    G64InspectActor actor[G64_INSPECT_ACTORS];
} G64Inspect;
void G64PracticeInspect(G64Inspect *out);

/* The trainers: two drills that read the game after each frame's update (G64PracticeTrainerStep) and change
   nothing in it. A frame is one update of the game, as on the console.
   L mash: L pressed again and again while the glove holds the ball or stands on it. A press is on time when it comes
     2 frames after the one before. A run of 3 or more presses ends 12 frames after its last press.
   MBZ-L: B pressed while the glove holds the ball or bounces it, or A while it holds it, starts an attempt (its
     frame 0). The aim (the throw's aim or the slap's windup) comes, Z cancels it, and L belongs on the frame after
     the first frame with Z down from the aim. The attempt ends 6 frames after L, or 40 frames after its start. */
#define G64_MASH_GAP 2
#define G64_MASH_END 12
#define G64_MASH_MIN 3
#define G64_MBZ_AFTER 6
#define G64_MBZ_LONGEST 40
#define G64_LINE_STRIP 40
enum { G64_LINE_OK, G64_LINE_CAMERA, G64_LINE_SLOW, G64_LINE_NO_STICK, G64_LINE_LATCHING, G64_LINE_JUMPED };
typedef struct {
    int presses, onTime; /* in this run; the first press has no gap */
    int gap;             /* frames between the last two presses */
    float speed, peak;   /* the ball's speed across the ground now, and the run's highest */
} G64MashRun;
typedef struct {
    int start;      /* 'A' or 'B' */
    int aim, z, l;  /* frames of the attempt, -1 when they didn't come */
    float before;   /* the ball's speed at the aim */
    float peak;     /* the ball's highest speed from L to G64_MBZ_AFTER frames after it; 0 without L */
} G64MbzTry;
typedef struct G64TrainerView {
    int mashing;      /* 1 while an L mash run is under way */
    G64MashRun mash;  /* the run under way */
    int mashRuns;     /* finished runs of 3 or more presses */
    G64MashRun mashLast;
    int mbzOn;        /* 1 while an MBZ-L attempt is under way */
    int mbzFrame;
    G64MbzTry mbz;
    int mbzTries;     /* finished attempts */
    G64MbzTry mbzLast;
    /* Line keeper (milestone 13), the practice ROM's: while the glove walks or rolls the ball with the stick held
       still and the camera behind it, which C button keeps the walk on its line. err is the view's turn off the
       line (radians, less than 0 to the right), cross the walk's drift sideways (units, less than 0 to the left).
       strip holds the last 40 frames' C taps: 0 none, 1 left, 2 right. */
    int lineLive, lineAdvice, lineWhy; /* advice: 0 none, 1 C-right, 2 C-left; why: G64_LINE_ */
    float lineErr, lineCross;
    unsigned char lineStrip[G64_LINE_STRIP];
    int lineShare;     /* frames with a C tap in the last 20 */
    int lineWalks;     /* finished walks of 20 frames or more */
    int lineLastFrames;
    float lineLastCross;
    /* Milestone 14, the practice ROM's last three trainers. bits: the trainers that run in the game
       (G64_TRAINER_MOON, G64_TRAINER_BOSS, G64_TRAINER_CLIP), which the client sets with G64_TOOL_TRAINERS. */
    int bits;
    int held; /* the client's: the parts that show a held result (bit 0 L mash to bit 5 wall clip) */
    /* Moon Pound aim (g64moonaim.h): the view of this frame, and each slam's result. moonSlams counts the slams;
       moonSlam is the view of the frame before the slam's Z, and moonSlamCell its cell 0. */
    G64MoonView moon;
    int moonSlams, moonSlamCell;
    G64MoonView moonSlam;
    /* Boss windows (g64bosswin.h). */
    G64BossView boss;
    /* Wall clip: the ball bearing held against a wall. The live part reads the wall in front of the ball now; the
       result part is the last cancel (Z with the glove's aim held), watched for 8 frames. clipWhy: G64_CLIP_; the
       verdicts: G64_CV_; the outcome: G64_CO_. clipResults counts the finished cancels. */
    int clipLive, clipWhy, clipVerdict, clipGround, clipAngled;
    float clipDist, clipSpeed, clipLo, clipHi, clipMin;
    int clipHas, clipRVerdict, clipOutcome, clipRAt, clipAge, clipResults;
    float clipRDist, clipRSpeed, clipRHi, clipBehind;
} G64TrainerView;
/* G64TrainerView.bits and G64_TOOL_TRAINERS's value. */
#define G64_TRAINER_MOON 1
#define G64_TRAINER_BOSS 2
#define G64_TRAINER_CLIP 4
enum { G64_CLIP_OK, G64_CLIP_NOT_HOLDING, G64_CLIP_NOT_BEARING, G64_CLIP_NO_WALL };
enum { G64_CV_IN, G64_CV_FAR, G64_CV_NEAR, G64_CV_SLOW };
enum { G64_CO_PENDING, G64_CO_CLIPPED, G64_CO_NO_CLIP };
/* After each update's game logic (weemitt/src/port/frame.c). */
void G64PracticeTrainerStep(void);
void G64PracticeTrainers(G64TrainerView *out);
/* G64_TOOL_TRAINERS: the trainers that run in the game (G64_TRAINER_ bits), and the bits now. */
void G64PracticeSetTrainers(int bits);
int G64PracticeTrainerBits(void);
/* The L press's place against its target: 0 on time, less than 0 early, more than 0 late. 100 when the attempt had
   no aim, 101 no Z, 102 no L. */
int G64MbzVerdict(const G64MbzTry *t);
/* An L mash run's grade: 2 for 90 percent of its gaps on time or more, 1 for 70, else 0. */
int G64MashGrade(const G64MashRun *r);

/* Milestone 12: the tools that change the game (g64prtools.c). An event sets each one (src/client/cheats.h,
   G64_CHEAT_PRACTICE's values from G64_PRACTICE_MOON). G64PracticeTool's what: */
#define G64_TOOL_MOON 0       /* moon jump: 0 off, 1 on */
#define G64_TOOL_NOCLIP 1     /* 0 off, 1 to 6: 2 to 64 units a frame */
#define G64_TOOL_CAMERA 2     /* the camera's speed: 0 normal, 1 fast, 2 faster */
#define G64_TOOL_CHAOS 3      /* chaos inputs: 0 off, 1 rare, 2 sometimes, 3 often */
#define G64_TOOL_ACTION 4     /* set the glove's action now: an index in the list of 41 actions */
#define G64_TOOL_BALL_STATE 5 /* set the ball's state now: 0 burst, 1 release, 2 normal */
#define G64_TOOL_DIFFICULTY 6 /* the save file's difficulty: 0 easy, 1 medium, 2 hard */
#define G64_TOOL_SPAWN 7      /* make an actor in front of the glove: G64_SPAWN_ numbers */
#define G64_TOOL_TRAINERS 8   /* the trainers that run in the game: G64_TRAINER_ bits, 0 to 7 */
/* Spawn actor's numbers: a garib's type (0 to 3), a pick-up (4 + 0 to 14), an enemy's type (19 + 0 to 58). */
#define G64_SPAWN_PICKUP 4
#define G64_SPAWN_ENEMY 19
#define G64_SPAWN_KINDS 78
#define G64_PRACTICE_ACTION_COUNT 41
#define G64_PRACTICE_POKES 8
/* The client's mark in the player's buttons for controller 2's L (moon jump). The game never gets it. */
#define G64_PRACTICE_PAD2_L 0x0040
void G64PracticeTool(int what, int value);
/* A poke's event (cheats.h, G64_CHEAT_POKE): a and b as there, an offset in RDRAM and a value. */
void G64PracticePoke(int a, int b, unsigned address, unsigned value);
/* The input of the player in the globals, before the game gets it (src/rollback/engine_game.c). Takes out the
   controller 2 mark, and the buttons that moon jump, noclip and chaos take. */
void G64PracticeGameInput(unsigned short *buttons, signed char *stickX, signed char *stickY);
/* At the start of each frame, with G64PracticeFrame: noclip's flight, moon jump's rise, chaos and running pokes. */
void G64PracticeToolsFrame(void);
/* After MoveCam (main.c): the camera's speed. */
void G64PracticeCamera(void);
/* The tools' part of G64PracticeHash: 0 while every tool is off. */
unsigned G64PracticeToolsHash(void);
typedef struct {
    unsigned address, value, count;
    int mode, size, bits, period;
} G64PokeView;
typedef struct {
    int moon, noclip, camera, chaos, difficulty;
    int trainers; /* G64_TRAINER_ bits */
    unsigned spawned; /* actors that Spawn actor made in this game */
    unsigned chaosCount, setCount, pokeWrites, flips, lastFlip;
    int lastFlipBit, pokesRunning;
    G64PokeView poke[G64_PRACTICE_POKES];
} G64ToolsView;
int G64PracticeCrystals(void);
void G64PracticeTools(G64ToolsView *out);
/* Spawn actor's list: which numbers an add would make now (1 each in fits), and their names. It only reads. */
void G64PracticeSpawnList(unsigned char fits[G64_SPAWN_KINDS], char names[G64_SPAWN_KINDS][20]);

#ifdef __cplusplus
}
#endif

#endif
