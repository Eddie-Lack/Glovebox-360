/* g64coopdx: practice's game side (g64practice.c; docs/console-faithful.md, milestone 10). The random number rule
   of Singleplayer's one-player sessions, the time of a level's end, and the reads of practice's Inspect window and
   trainers. Only plain C types: src/client/netplay.c and instances.c include this file too. */
#ifndef G64PRACTICE_H
#define G64PRACTICE_H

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

/* What the trainers read each frame (G64PracticeTrainer): the controller the game read, the glove's action and its
   ground, whether the glove holds the ball or stands on it, and the ball's speed across the ground. */
typedef struct {
    unsigned buttons;
    int action, onGround, holds, onBall;
    float ballSpeed, gloveSpeed, gloveY, gloveVelY;
    int framesRun;
} G64Trainer;
void G64PracticeTrainer(G64Trainer *out);

#endif
