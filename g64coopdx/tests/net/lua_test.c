/* The scripts' sandbox, without the game: each script here runs for some frames, and the test prints what the
   script logged, whether it still runs, and the counts of its memory. The Linux and the Windows program must print
   the same, byte for byte (make test-windows). */
#include "../../src/client/nametext.h"
#include "../../weemitt/src/port/g64hud.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int G64LuaLoad(const char *source, unsigned int size);
int G64LuaCompile(const char *source, unsigned int size, char *err, unsigned int errSize);
void G64LuaFrame(void);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
void G64LuaCounts(unsigned int out[4]);
void G64LuaReset(void);
void G64LuaEvent(int kind, int player);
void G64LuaEventValue(int kind, int player, int value);
int G64LuaBefore(const char *name, int a, int b, int n);
unsigned int G64LuaHash(void);
const char *G64LuaShown(int player);
const char *G64LuaBallText(int player);
void G64LuaSetSession(int key, unsigned value);
void G64SetScriptSession(const unsigned *values);
int G64LuaRequests(int out[][2], int max);
int G64LuaLoadList(const char *const *sources, const unsigned int *sizes, int n);
double G64LuaGlobalOf(int script, const char *name);

/* The game's side of the scripts' calls: one player at a place that the script can move. */
static int frames;
static float place[3];

int G64PlayerPosition(int p, float *x, float *y, float *z) {
    if (p != 0) {
        return 0;
    }
    *x = place[0];
    *y = place[1];
    *z = place[2];
    return 1;
}

void G64PlacePlayer(int p, float x, float y, float z) {
    if (p == 0) {
        place[0] = x;
        place[1] = y;
        place[2] = z;
    }
}

/* Player 0 is always there. Player 1 is in the level from frame 5 to frame 7. */
int G64PlayerInLevel(int p) {
    return p == 0 || (p == 1 && frames >= 5 && frames < 8);
}

int G64BallPosition(int p, float *x, float *y, float *z) {
    if (p != 0) {
        return 0;
    }
    *x = place[0] + 1;
    *y = place[1] + 2;
    *z = place[2] + 3;
    return 1;
}

/* Player 0's ball, which a test may change. */
static int ballKind = 2;

int G64PlayerBallType(int p) {
    return p == 0 ? ballKind : -1;
}

/* Three enemies: their state as G64EnemyState gives it (1 alive, 2 dying, 0 asleep or gone), which a test may
   change. */
static int enemyState[3] = {1, 0, 1};

/* Platforms, pick-ups and spawned enemies, as a stand-in game keeps them: 2 platforms, 1 pick-up. */
static int movedPlatform = -1, spawnedEnemies;

int G64ScriptPlatformTotal(void) {
    return 2;
}

int G64ScriptPlatform(int k, float *x, float *y, float *z, int *tag) {
    if (k < 0 || k >= 2) {
        return -1;
    }
    *x = k == movedPlatform ? 99.0f : (float)k;
    *y = 0;
    *z = 0;
    *tag = k + 1;
    return 1;
}

int G64ScriptPickupTotal(void) {
    return 1;
}

int G64ScriptPickupState(int k, float *x, float *y, float *z, int *kind) {
    if (k != 0) {
        return -1;
    }
    *x = *y = *z = 1;
    *kind = 5;
    return 1;
}

int G64ScriptSpawnEnemy(int kind, float x, float y, float z) {
    (void)x, (void)y, (void)z;
    return kind == 1 && spawnedEnemies < 2 ? 3 + spawnedEnemies++ : -1;
}

int G64ScriptMoveEnemy(int k, float x, float y, float z) {
    (void)x, (void)y, (void)z;
    return k >= 0 && k < 3;
}

int G64ScriptRemoveEnemy(int k) {
    return k == 0;
}

int G64ScriptMovePlatform(int k, float x, float y, float z) {
    (void)y, (void)z;
    if (k < 0 || k >= 2 || x != 99.0f) {
        return 0;
    }
    movedPlatform = k;
    return 1;
}

int G64ScriptRemovePickup(int k) {
    return k == 0;
}

int G64EnemyTotal(void) {
    return 3;
}

int G64EnemyState(int k, float *x, float *y, float *z, int *kind) {
    if (k < 0 || k >= 3) {
        return -1;
    }
    *x = (float)k;
    *y = 5;
    *z = -5;
    *kind = 10 + k;
    return enemyState[k];
}

int G64PlayerGaribs(int p) {
    return p == 0 ? frames / 10 : -1;
}

int G64LevelGaribs(void) {
    return 11;
}

/* The level's puzzle variables, as the stand-in game keeps them. */
static int puzzleVars[100];

int G64PuzzleVar(int n) {
    return n >= 0 && n < 100 ? puzzleVars[n] : -1;
}

void G64SetPuzzleVar(int n, int value) {
    if (n >= 0 && n < 100) {
        puzzleVars[n] = value;
    }
}

/* A hurt takes a point of the stand-in player's health; the health call sets it. */
static int health = 3;

void G64HurtPlayer(int p) {
    if (p == 0 && health > 0) {
        health--;
    }
}

void G64SetPlayerHealth(int p, int n) {
    if (p == 0) {
        health = n;
    }
}
/* The game's lives and pick-ups: the stand-in counts the calls. */
static int livesGiven, pickupsMade;
void G64GivePlayerLife(int p) {
    if (p == 0) {
        livesGiven++;
    }
}
int G64SpawnPickup(int kind, float x, float y, float z, int duration) {
    (void)x, (void)y, (void)z, (void)duration;
    if (kind == 7 || kind == 9) {
        return 0;
    }
    pickupsMade++;
    return 1;
}

/* The game modes' calls (weemitt's g64mods.c): the stand-in keeps what they set. Player 0's glove dies when it's
   killed and stays dying; its checkpoint is at (5, 6, 7). The level has four garibs, and the third is taken. */
static int dying, killed, toStart, exitLock, surfaceKind = -1, cloneAt[64][2];
static float surfaceY;
static unsigned garibTint[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
static int firstPerson = -1;
static int ballForms = -1, powerBall = -1;
int G64KillPlayer(int p) {
    if (p != 0 || dying) {
        return 0;
    }
    dying = 1;
    killed++;
    return 1;
}
int G64PlayerDying(int p) {
    return p == 0 && dying;
}
int G64RespawnPlace(int p, float *x, float *y, float *z) {
    if (p != 0) {
        return 0;
    }
    *x = 5;
    *y = 6;
    *z = 7;
    return 1;
}
int G64PlayerToStart(int p) {
    if (p != 0 || dying) {
        return 0;
    }
    toStart++;
    return 1;
}
int G64FindExit(int type, float *x, float *y, float *z) {
    if (type != 1) {
        return 0;
    }
    *x = 100;
    *y = 200;
    *z = 300;
    return 1;
}
void G64SetExitLock(int on) {
    exitLock = on;
}
void G64SetSurface(int kind, float y) {
    surfaceKind = kind;
    surfaceY = y;
}
void G64SetClone(int k, int p, int delay) {
    cloneAt[k][0] = p + 1;
    cloneAt[k][1] = delay;
}
void G64RemoveClone(int k) {
    cloneAt[k][0] = 0;
}
int G64ClonePosition(int k, float *x, float *y, float *z) {
    if (k < 0 || k >= 64 || cloneAt[k][0] == 0) {
        return 0;
    }
    *x = (float)cloneAt[k][1];
    *y = 0;
    *z = (float)k;
    return 1;
}
int G64GaribTotal(void) {
    return 4;
}
int G64GaribState(int k, float *x, float *y, float *z) {
    if (k < 0 || k >= 4) {
        return -1;
    }
    *x = (float)k * 10;
    *y = 1;
    *z = 2;
    return k != 2;
}
/* The extra game modes' calls (weemitt's g64chaos.c). */
unsigned G64ChaosSeed(void) {
    return 0x12345678u;
}
static int chaosScale[3] = {100, 100, 100};
void G64ChaosRequestScale(int x, int y, int z) {
    chaosScale[0] = x;
    chaosScale[1] = y;
    chaosScale[2] = z;
}
int G64ScaleGet(int axis) {
    return axis >= 0 && axis < 3 ? chaosScale[axis] : 100;
}
static int chaosEffects;
void G64ChaosLowGravity(int on) {
    chaosEffects = (chaosEffects & ~1) | (on != 0);
}
void G64ChaosReverseStick(int on) {
    chaosEffects = (chaosEffects & ~2) | (on != 0) << 1;
}
void G64ChaosSlippery(int on) {
    chaosEffects = (chaosEffects & ~4) | (on != 0) << 2;
}
void G64ChaosFastEnemies(int on) {
    chaosEffects = (chaosEffects & ~8) | (on != 0) << 3;
}
int G64ChaosBigGlove(int p, int frames) {
    return p == 0 && frames > 0;
}
int G64ChaosOnGround(int p) {
    return p == 0 ? 1 : -1;
}
/* The new effects: each call's last values, for the test's checks. */
static int chaosGravity = 100, chaosEnemies, chaosSpell[3] = {-1, -1, -1}, chaosMove[3], chaosNoHurt, chaosCheat[2],
           chaosInput, chaosView, chaosClears;
static unsigned chaosColor;
void G64ChaosGravity(int percent) {
    chaosGravity = percent;
}
void G64ChaosEnemySpeed(int kind) {
    chaosEnemies = kind;
}
int G64ChaosSpell(int p, int kind, int frames) {
    chaosSpell[0] = p;
    chaosSpell[1] = kind;
    chaosSpell[2] = frames;
    return p == 0 && frames > 0;
}
void G64ChaosMoveScale(int speed, int jump, int ball) {
    chaosMove[0] = speed;
    chaosMove[1] = jump;
    chaosMove[2] = ball;
}
void G64ChaosNoHurt(int on) {
    chaosNoHurt = on;
}
void G64ChaosCheat(int num, int on) {
    chaosCheat[0] = num;
    chaosCheat[1] = on;
}
void G64ChaosInput(int kind) {
    chaosInput = kind;
}
int G64ChaosRedLight(void) {
    return chaosInput == 23;
}
void G64ChaosSetView(int kind, unsigned rgb) {
    chaosView = kind;
    chaosColor = rgb;
}
void G64ChaosClear(void) {
    chaosClears++;
}
/* The custom options' texts (weemitt's g64custom.c): none here. */
int G64CustomOn(void) {
    return 0;
}
const char *G64CustomShown(int p) {
    (void)p;
    return "";
}
const char *G64CustomBallText(int p) {
    (void)p;
    return "";
}
void G64SetFirstPerson(int mode) {
    firstPerson = mode;
}
/* Player 1 has a view direction. The others have none. */
static int lookAsked;
int G64Look(int player, float *yaw, float *pitch) {
    lookAsked++;
    if (player != 1)
        return 0;
    *yaw = 1.5f;
    *pitch = -0.25f;
    return 1;
}
/* Players 0 and 1 are bots. botLast keeps the last controller a script gave one. */
static int botLast[6];
int G64IsBot(int player) {
    return player == 0 || player == 1;
}
int G64BotPress(int player, int buttons, int x, int y) {
    if (!G64IsBot(player))
        return 0;
    botLast[0] = player, botLast[1] = buttons, botLast[2] = x, botLast[3] = y;
    return 1;
}
int G64BotWalk(int player, float x, float z, int buttons) {
    if (!G64IsBot(player))
        return 0;
    botLast[0] = player, botLast[1] = buttons, botLast[2] = (int)x, botLast[3] = (int)z;
    return 1;
}
int G64BotAim(int player, int yaw, int pitch) {
    if (!G64IsBot(player))
        return 0;
    botLast[4] = yaw, botLast[5] = pitch;
    return 1;
}
void G64SetBallForms(int mask) {
    ballForms = mask;
}
void G64SetPowerBall(int on) {
    powerBall = on;
}
static int boostSet[16][3];
void G64SetBoost(int p, int speed, int jump, int ball) {
    boostSet[p][0] = speed;
    boostSet[p][1] = jump;
    boostSet[p][2] = ball;
}
int G64TintGarib(int k, unsigned rgb) {
    if (k < 0 || k >= 4) {
        return 0;
    }
    garibTint[k] = rgb;
    return 1;
}
/* The hunter's calls (weemitt's g64hunter.c). */
static float hunterAt[4][4];
static unsigned outPlayers;
int G64HunterGround(float x, float y, float z, float *groundY) {
    (void)x;
    (void)z;
    *groundY = y - 10.0f;
    return 1;
}
void G64SetHunter(int k, int difficulty, float x, float y, float z, int wait) {
    (void)wait;
    if (k < 0 || k >= 4) {
        return;
    }
    hunterAt[k][0] = (float)difficulty;
    hunterAt[k][1] = x;
    hunterAt[k][2] = y;
    hunterAt[k][3] = z;
}
int G64HunterPosition(int k, float *x, float *y, float *z) {
    if (k < 0 || k >= 4 || hunterAt[k][0] == 0) {
        return 0;
    }
    *x = hunterAt[k][1];
    *y = hunterAt[k][2];
    *z = hunterAt[k][3];
    return 1;
}
int G64HunterTarget(int k) {
    return k >= 0 && k < 4 && hunterAt[k][0] != 0 ? 0 : -1;
}
int G64HunterTouch(int k) {
    return k == 1 && hunterAt[k][0] != 0 ? 0 : -1;
}
void G64SetOut(int player, int out) {
    if (out) {
        outPlayers |= 1u << player;
    } else {
        outPlayers &= ~(1u << player);
    }
}
int G64PlayerOut(int player) {
    return (outPlayers >> player) & 1;
}
void G64SetHunterFog(int on, int fogStart, int fogEnd, unsigned int rgb) {
    (void)on;
    (void)fogStart;
    (void)fogEnd;
    (void)rgb;
}

/* Glod's calls (weemitt's g64pod.c): the stand-in keeps what game.pod set. */
static int podOn = -1, podLaps;
void G64SetPod(int on, int laps) {
    podOn = on;
    podLaps = laps;
}
int G64PodPhase(void) {
    return podOn == 1 ? 3 : 0;
}
static int podBots = -1, podSkill = -1, podPoints, podLoop = -1;
void G64SetPodBots(int bots, int skill) {
    podBots = bots;
    podSkill = skill;
}
void G64SetPodLine(const float *pts, int count, int loop) {
    (void)pts;
    podPoints = count;
    podLoop = loop;
}
static int podDecks = -1;
static float podDeckWidth;
void G64SetPodDecks(const float *d, int count) {
    podDecks = count;
    podDeckWidth = count > 0 ? d[(count - 1) * 7 + 6] : 0.0f;
}

void G64SetPodRoad(int on) {
    (void)on;
}
static int podPick = -1;
static unsigned int podOpen;
void G64SetPodPick(int seconds, unsigned int open) {
    podPick = seconds;
    podOpen = open;
}
static int podLast[16];
int G64PodLastPick(int player, int racer) {
    if (racer >= 0)
        podLast[player] = racer + 1;
    return podLast[player] - 1;
}
static int podRacer = -2, podBonusSum = -1;
void G64SetPodRacer(int player, int racer, const int *bonus) {
    int k;
    podRacer = player * 100 + racer;
    podBonusSum = 0;
    for (k = 0; k < 7; k++)
        podBonusSum += bonus[k];
}
static int podMode = -1;
void G64SetPodMode(int mode) {
    podMode = mode;
}
static int podAuto = -1, podNext = -1;
void G64SetPodAuto(int seconds) {
    podAuto = seconds;
}
int G64PodNextDue(void) {
    return 0;
}
void G64PodRequestNext(int level) {
    podNext = level;
}
static int podParts = -1;
void G64SetPodParts(int cap) {
    podParts = cap;
}
static int podCheats = -1, podMirror = -1;
void G64SetPodCheats(unsigned int bits) {
    podCheats = (int)bits;
}
void G64SetPodMirror(int on) {
    podMirror = on;
}
static int podBag = -1;
void G64SetPodBag(int on) {
    podBag = on;
}
static int podCuts = -1;
static float podCutEnd;
void G64SetPodCuts(const float *v, int count) {
    podCuts = count;
    podCutEnd = count > 0 ? v[(count - 1) * 3 + 1] : 0.0f;
}

/* The basketball calls (weemitt's g64hoops.c): the stand-in keeps what game.hoops set. RED has 12 points, BLUE 9.
   Player 0 is on RED and holds the ball. */
static int hoopsOn, hoopsSize, hoopsMinutes;
void G64SetHoops(int on, int teamSize, int minutes, int difficulty, int powerups) {
    (void)difficulty;
    (void)powerups;
    hoopsOn = on;
    hoopsSize = teamSize;
    hoopsMinutes = minutes;
}
int G64HoopsScore(int team) {
    return team == 0 ? 12 : 9;
}
int G64HoopsClock(void) {
    return hoopsMinutes * 1200;
}
int G64HoopsShotClock(void) {
    return 320;
}
int G64HoopsPhase(void) {
    return hoopsOn ? 2 : 0;
}
int G64HoopsTeam(int player) {
    return hoopsOn && player < hoopsSize ? player & 1 : -1;
}
int G64HoopsEvent(int *player, int *team, int *value, int *frame) {
    *player = 0;
    *team = 0;
    *value = 3;
    *frame = 40;
    return hoopsOn ? 2 : 0;
}
int G64HoopsHasBall(int player) {
    return hoopsOn && player == 0;
}
/* The sim variant: the style and fouls game.hoops set. The period is 2; RED has 3 fouls, BLUE 4. */
static int hoopsStyle = -1, hoopsFouls = -1;
void G64SetHoopsStyle(int style, int fouls) {
    hoopsStyle = style;
    hoopsFouls = fouls;
}
int G64HoopsPeriod(void) {
    return hoopsOn && hoopsStyle == 1 ? 2 : 0;
}
int G64HoopsFouls(int team) {
    return team == 0 ? 3 : 4;
}

/* The extra game modes' calls (weemitt's g64rules.c): the stand-in keeps what they set. Player 0 has its ball. */
static int ruleLine[16][3], ruleTint[16], ruleKeep = -1, ruleCheckpoints = -1, rulePushes, ruleLives, rulePause = 3;
static float rulePush[3];
void G64RulesSetLine(int k, int a, int b, unsigned rgb) {
    ruleLine[k][0] = a + 1;
    ruleLine[k][1] = b + 1;
    ruleLine[k][2] = (int)rgb;
}
void G64RulesRemoveLine(int k) {
    ruleLine[k][0] = ruleLine[k][1] = ruleLine[k][2] = 0;
}
void G64RulesTintBall(int p, unsigned rgb) {
    ruleTint[p] = (int)rgb;
}
void G64RulesKeepBall(int on) {
    ruleKeep = on;
}
void G64RulesCheckpoints(int on) {
    ruleCheckpoints = on;
}
void G64RulesPauseRow(int row, int on) {
    rulePause = on ? (rulePause | row) : (rulePause & ~row);
}
void G64RulesPush(int p, float x, float y, float z) {
    (void)p;
    rulePushes++;
    rulePush[0] = x, rulePush[1] = y, rulePush[2] = z;
}
int G64RulesHasBall(int p) {
    return p == 0;
}
/* The stand-in's free ball: player 0's. It keeps the last place and the sum of the pushes since then. */
static float ruleBall[3], ruleBallSpeed[3];
int G64RulesBallPlace(int p, float x, float y, float z) {
    if (p != 0) {
        return 0;
    }
    ruleBall[0] = x, ruleBall[1] = y, ruleBall[2] = z;
    ruleBallSpeed[0] = ruleBallSpeed[1] = ruleBallSpeed[2] = 0;
    return 1;
}
int G64RulesBallPush(int p, float x, float y, float z) {
    if (p != 0) {
        return 0;
    }
    ruleBallSpeed[0] += x, ruleBallSpeed[1] += y, ruleBallSpeed[2] += z;
    return 1;
}
int G64RulesBallSpeed(int p, float *x, float *y, float *z) {
    if (p != 0) {
        return 0;
    }
    *x = ruleBallSpeed[0], *y = ruleBallSpeed[1], *z = ruleBallSpeed[2];
    return 1;
}
static float ruleBallSize = 9;
float G64RulesBallSize(int p, int set, float radius) {
    if (p != 0) {
        return -1.0f;
    }
    if (set) {
        ruleBallSize = radius != 0 ? radius : 9;
    }
    return ruleBallSize;
}
int G64RulesTakeLife(int p) {
    if (p != 0) {
        return 0;
    }
    ruleLives++;
    return 1;
}
/* The hide-and-seek calls (weemitt's g64hide.c): the stand-in keeps what they set. The level has two props, "garib"
   and "crate". Player 0 holds A (0x8000). The session's seed is 0x12345678. */
static unsigned hideFrozen, hideBlind;
/* The calls of version 4 (weemitt's g64rules.c, g64hide.c and g64hunter.c): what the script set, and each value
   checked as the game may rely on it. */
static int tipsOn = 1, levelAsked = -1, effectsMade, effectKind = -1, soundsPlayed, soundWho = -2, soundKind = -1;
static int seesAsked;
static unsigned nameHidden;
static float effectAt[3], seesTo[3];
void G64RulesTips(int on) {
    tipsOn = on;
}
void G64RulesRequestLevel(int level) {
    levelAsked = level;
}
int G64RulesEffect(int kind, float x, float y, float z) {
    if (kind < 0 || kind >= 6) {
        abort();
    }
    effectsMade++;
    effectKind = kind;
    effectAt[0] = x, effectAt[1] = y, effectAt[2] = z;
    return kind != 2;
}
void G64RulesSound(int p, int kind) {
    if (p < -1 || p > 15 || kind < 0 || kind >= 10) {
        abort();
    }
    soundsPlayed++;
    soundWho = p;
    soundKind = kind;
}
struct Vec3;
int G64HunterClear(const struct Vec3 *a, const struct Vec3 *b) {
    const float *from = (const float *)a, *to = (const float *)b;
    seesAsked++;
    seesTo[0] = to[0], seesTo[1] = to[1], seesTo[2] = to[2];
    /* A wall at x = 0. */
    return (from[0] < 0.0f) == (to[0] < 0.0f);
}
int G64HunterClearWork(void) {
    return 5000;
}
void G64HideName(int p, int on) {
    nameHidden = on ? nameHidden | 1u << p : nameHidden & ~(1u << p);
}
int G64ScriptMovePickup(int k, float x, float y, float z) {
    (void)y, (void)z;
    return k == 0 && x == 99.0f;
}
static int hideNames, hideWatch[16], hideDisguise[16];
static char hideBoard[8][41];
void G64HideFreeze(int p, int on) {
    hideFrozen = on ? hideFrozen | 1u << p : hideFrozen & ~(1u << p);
}
void G64HideBlind(int p, int on) {
    hideBlind = on ? hideBlind | 1u << p : hideBlind & ~(1u << p);
}
void G64HideNames(int on) {
    hideNames = on;
}
void G64HideWatch(int p, int who) {
    hideWatch[p] = who + 1;
}
int G64HidePropCount(void) {
    return 2;
}
int G64HidePropName(int k, char *out, int size) {
    if (k < 0 || k > 1 || size < 6) {
        return 0;
    }
    memcpy(out, k == 0 ? "garib" : "crate", 6);
    return 1;
}
int G64HideDisguise(int p, int k) {
    if (k > 1) {
        return 0;
    }
    hideDisguise[p] = k + 1;
    return 1;
}
int G64HideButtons(int p) {
    return p == 0 ? 0x8000 : 0;
}
int G64HideStick(int p, int *x, int *y) {
    if (p != 0) {
        return 0;
    }
    *x = -40, *y = 80;
    return 1;
}
static float ruleCamera[6], ruleTurn;
static int ruleCameraOn, ruleCameraCalls, ruleTurns;
void G64RulesCameraSet(int p, int on, float x, float y, float z, float ax, float ay, float az) {
    ruleCameraCalls++;
    if (p != 0) {
        return;
    }
    ruleCameraOn = on;
    ruleCamera[0] = x, ruleCamera[1] = y, ruleCamera[2] = z;
    ruleCamera[3] = ax, ruleCamera[4] = ay, ruleCamera[5] = az;
}
int G64RulesTurn(int p, float angle) {
    if (p != 0) {
        return 0;
    }
    ruleTurns++;
    ruleTurn = angle;
    return 1;
}
void G64HideBoard(int line, const char *text) {
    size_t n = strlen(text);
    n = n < 40 ? n : 40;
    memcpy(hideBoard[line], text, n);
    hideBoard[line][n] = 0;
}
static char hideLegend[6][25];
static unsigned hideLegendShown;
void G64HideLegend(int line, const char *text) {
    size_t n = strlen(text);
    n = n < 24 ? n : 24;
    memcpy(hideLegend[line], text, n);
    hideLegend[line][n] = 0;
}
void G64HideLegendShow(int player, int on) {
    hideLegendShown = on ? hideLegendShown | 1u << player : hideLegendShown & ~(1u << player);
}
unsigned int G64HideSeed(void) {
    return 0x12345678;
}
static int hideCalls;
int G64HidePropPosition(int p, float *x, float *y, float *z) {
    if (p != 6) {
        return 0;
    }
    *x = 1;
    *y = 52;
    *z = 3;
    return 1;
}
void G64HideCallOut(int p) {
    hideCalls |= 1 << p;
}

int G64PlayerHealth(int p) {
    return p == 0 ? health : -100;
}

int G64PlayerLives(int p) {
    return p == 0 ? 5 : -100;
}

/* The game's sine and cosine take their constants from the ROM. These stand in for them here; the test with the
   real game compares the real ones between Linux and Windows (tests/rom/instances.c). */
float port_sinf(float x) {
    return x * 0.5f;
}

float port_cosf(float x) {
    return 1.0f - x * 0.25f;
}

int G64FramesRun(void) {
    return frames;
}

/* Non-stop's clock: the session's frame at this game's start, 1000 here, plus its frames. The timer never stops. */
unsigned int G64NonStopClock(void) {
    return 1000u + (unsigned)frames;
}

int G64NonStopStopClock(unsigned int *out) {
    (void)out;
    return 0;
}
int G64NonStopStopPlayer(void) {
    return -1;
}

int G64Level(void) {
    return 7;
}

void port_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("    ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

void port_dma(void *dst, unsigned int devAddr, unsigned int size) {
    (void)devAddr;
    memset(dst, 0, size);
}

static int failed;

/* Runs a script for a number of frames. want: 1 when the script must still run at the end, 0 when it must have
   been stopped. */
static void run(const char *name, const char *script, int count, int want) {
    unsigned int c[4];
    int loaded, active;
    printf("%s\n", name);
    frames = 0;
    place[0] = place[1] = place[2] = 0;
    loaded = G64LuaLoad(script, (unsigned int)strlen(script)) == 0;
    for (frames = 0; frames < count; frames++) {
        G64LuaFrame();
    }
    active = G64LuaActive();
    G64LuaCounts(c);
    printf("    loaded %d, runs %d, x %.3f, high mark %u, in use %u, allocations %u, frees %u\n", loaded, active,
           place[0], c[0], c[1], c[2], c[3]);
    if (active != want) {
        printf("FAIL %s: runs %d, expected %d\n", name, active, want);
        failed++;
    }
    G64LuaReset();
}

static const char *test_name(int p) {
    static char name[8];
    if (p == 13)
        return "A LONG NAME OF A PLAYER";
    snprintf(name, sizeof name, "P%d", p);
    return name;
}

/* MODS's CHECK compiles a script without running it. */
static void compile(const char *name, const char *source, int want) {
    char err[200] = "";
    int r = G64LuaCompile(source, (unsigned int)strlen(source), err, sizeof err);
    printf("%s: %d%s%s\n", name, r, err[0] ? ", " : "", err);
    if (r != want || (want != 0) != (err[0] != 0)) {
        printf("FAIL %s: %d, expected %d\n", name, r, want);
        failed++;
    }
}

int main(void) {
    compile("a script that compiles", "function on_frame() no_such_call() end\n", 0);
    compile("a script that doesn't", "function on_frame( this is broken\n", -1);
    compile("a script with a power Lua's reader refuses", "local x = 2 ^ 5000\n", -1);
    run("a script moves the glove",
        "function on_frame()\n"
        "  local x, y, z = game.pos(0)\n"
        "  if game.frame() % 10 == 0 then game.place(0, x + 1.5, y, z) end\n"
        "end\n",
        100, 1);

    run("numbers as text",
        "game.log(1 / 3 .. ' ' .. 0.1 + 0.2 .. ' ' .. 2 ^ 0.5 .. ' ' .. 1e300 * 10 .. ' ' .. -(0 / 0) .. ' ' .. 2 ^ 63)\n"
        "game.log(string.format('%.3f %g %5.1f %d %x %e %s %s', 2 / 3, 1e-7, 12.25, 42, 255, 12345.678, 7, 'text'))\n"
        "game.log(tonumber('0.1e-3') .. ' ' .. tonumber('0x10') .. ' ' .. math.sqrt(2) .. ' ' .. 7 // 2 .. ' ' .. 7.5 % 2)\n"
        "game.log((0x1.000000000000080000000001p0 == 1 and 'hex equal ' or 'hex above ') ..\n"
        "         (tonumber('0x1.000000000000080000000001p0') == 1 and 'equal ' or 'above ') .. 0x.8p1 .. ' ' .. 0xA)\n"
        "game.log(0x1p99999999999 .. ' ' .. 0x1p-99999999999 .. ' ' .. 0x1p8000000000 .. ' ' .. 1e99999999999)\n"
        "game.log(math.pi .. ' ' .. math.huge .. ' ' .. math.maxinteger .. ' ' .. 3 ^ 40 .. ' ' .. 2 ^ -3)\n",
        1, 1);

    run("the order of a table's keys",
        "local t, keys = {}, {}\n"
        "for i = 1, 40 do local k = {i}; keys[i] = k; t[k] = i end\n"
        "t[game.log] = 100; t[game.pos] = 200; t.name = 300; t[1.5] = 400; t[true] = 500\n"
        "local s = ''\n"
        "for k, v in pairs(t) do s = s .. v .. ' ' end\n"
        "game.log(s)\n"
        "local a = {}\n"
        "for i = 1, 200 do a[i] = (i * 7919) % 211 end\n"
        "local calls = 0\n"
        "table.sort(a, function(x, y) calls = calls + 1; return x < y end)\n"
        "game.log(a[1] .. ' ' .. a[100] .. ' ' .. a[200] .. ' ' .. calls)\n",
        1, 1);

    run("what the sandbox leaves out",
        "local function no(what, f, ...)\n"
        "  local ok, err = pcall(f, ...)\n"
        "  game.log(what .. ': ' .. (ok and 'ALLOWED' or 'refused'))\n"
        "end\n"
        "local gone = ''\n"
        "for _, n in ipairs({'print', 'tostring', 'load', 'loadfile', 'dofile', 'collectgarbage', 'warn', 'require',\n"
        "                    'io', 'os', 'debug', 'coroutine', 'utf8', 'package'}) do\n"
        "  if _G[n] ~= nil then gone = gone .. n .. ' ' end\n"
        "end\n"
        "for _, n in ipairs({'dump', 'pack', 'unpack', 'packsize', 'match', 'gmatch', 'gsub'}) do\n"
        "  if string[n] ~= nil then gone = gone .. 'string.' .. n .. ' ' end\n"
        "end\n"
        "for _, n in ipairs({'random', 'randomseed', 'tan', 'asin', 'acos', 'atan', 'exp', 'log'}) do\n"
        "  if math[n] ~= nil then gone = gone .. 'math.' .. n .. ' ' end\n"
        "end\n"
        "if table.move ~= nil then gone = gone .. 'table.move ' end\n"
        "game.log('still there: [' .. gone .. ']')\n"
        "no('%p', string.format, '%p', {})\n"
        "no('%a', string.format, '%a', 1.5)\n"
        "no('%q', string.format, '%q', 1.5)\n"
        "no('%s of a table', string.format, '%s', {})\n"
        "no('%5s of a function', string.format, 'a %% %5s', game.log)\n"
        "no('__gc', setmetatable, {}, {__gc = function() end})\n"
        "local third = 0.3\n"
        "no('a power with a fraction', function() return 2 ^ third end)\n"
        "no('insert with a metatable', table.insert, setmetatable({}, {__len = function() return 1e15 end}), 1, 1)\n"
        "local big = {__len = function() return 2 ^ 30 end, __index = rawlen, __newindex = rawlen}\n"
        "no('sort with a metatable', table.sort, setmetatable({}, big))\n"
        "no('concat with a metatable', table.concat, setmetatable({}, big))\n"
        "no('unpack with a metatable', table.unpack, setmetatable({}, big))\n"
        "no('remove with a metatable', table.remove, setmetatable({}, {__len = function() return 1e15 end}), 1)\n"
        "game.log('#' .. string.rep('', 1e15) .. '# ' .. string.rep('ab', 3, '-') .. ' ' .. ('x'):rep(3))\n"
        "game.log('find: ' .. string.find('a.b', '.') .. ' ' .. (string.find('abc', '%a') or 'none'))\n"
        "local t = {}; table.insert(t, 'x'); table.insert(t, 1, 'y'); game.log(table.concat(t, ',') .. table.remove(t))\n",
        1, 1);

    run("what a script reads",
        "local x, y, z = game.ball_pos(0)\n"
        "game.log(x .. ' ' .. y .. ' ' .. z .. ' ' .. game.ball_type(0) .. ' ' .. game.garibs(0) .. ' ' ..\n"
        "         game.health(0) .. ' ' .. game.lives(0) .. ' ' .. game.level())\n"
        "game.log((game.ball_pos(3) == nil and game.ball_type(3) == nil and game.garibs(3) == nil and\n"
        "          game.health(3) == nil and game.lives(3) == nil) and 'an absent player gives nothing' or 'WRONG')\n"
        "game.log(math.sin(1.5) .. ' ' .. math.cos(2) .. ' ' .. (pcall(math.sin, 1e7) and 'ALLOWED' or 'refused') ..\n"
        "         ' ' .. (pcall(math.cos, 0 / 0) and 'ALLOWED' or 'refused'))\n",
        1, 1);

    run("hurting and healing",
        "game.hurt(0); game.hurt(0); local a = game.health(0)\n"
        "game.set_health(0, 3); local b = game.health(0)\n"
        "game.hurt(7); game.set_health(7, 2)\n"
        "game.log(a .. ' ' .. b .. ' ' .. ((pcall(game.set_health, 0, 0) or pcall(game.set_health, 0, 4) or\n"
        "         pcall(game.set_health, 0, 1.5) or pcall(game.hurt, 16)) and 'ALLOWED' or 'refused'))\n",
        1, 1);

    livesGiven = pickupsMade = 0;
    run("lives and pick-ups",
        "game.add_life(0); game.add_life(7)\n"
        "local a = game.spawn_pickup(5, 10, 0, -20); local b = game.spawn_pickup(7, 0, 0, 0)\n"
        "local c = game.spawn_pickup(3, 1, 2, 3, 0)\n"
        "local function yes(v) return v and 'made' or 'not made' end\n"
        "game.log(yes(a) .. ', ' .. yes(b) .. ', ' .. yes(c) .. ', ' ..\n"
        "         ((pcall(game.spawn_pickup, 15, 0, 0, 0) or pcall(game.spawn_pickup, -1, 0, 0, 0) or\n"
        "           pcall(game.spawn_pickup, 5, 0, 0, 0, 30001) or pcall(game.spawn_pickup, 5, 0, 0) or\n"
        "           pcall(game.add_life, 16)) and 'ALLOWED' or 'refused'))\n",
        1, 1);
    if (livesGiven != 1 || pickupsMade != 2) {
        printf("FAIL lives and pick-ups: %d lives and %d pick-ups, expected 1 and 2\n", livesGiven, pickupsMade);
        failed++;
    }

    run("the level's puzzle variables",
        "local a = game.var(7)\n"
        "game.set_var(7, 12); game.set_var(99, -1000000); game.set_var(0, 1000000)\n"
        "game.log(a .. ' ' .. game.var(7) .. ' ' .. game.var(99) .. ' ' .. game.var(0) .. ' ' ..\n"
        "         ((pcall(game.var, 100) or pcall(game.var, -1) or pcall(game.set_var, 100, 1) or\n"
        "           pcall(game.set_var, 1, 1000001) or pcall(game.set_var, 1, 0.5)) and 'ALLOWED' or 'refused'))\n",
        1, 1);

    run("random numbers",
        "local s = ''\n"
        "for i = 1, 8 do s = s .. game.random(6) .. ' ' end\n"
        "for i = 1, 4 do s = s .. game.random(-3, 3) .. ' ' end\n"
        "game.log(s .. game.random() .. ' ' .. game.random(2147483647) .. ' ' .. game.random(5, 5))\n"
        "local low, high, sum = 1, 0, 0\n"
        "for i = 1, 1000 do local r = game.random(); sum = sum + r\n"
        "  if r < low then low = r end; if r > high then high = r end end\n"
        "game.log((low >= 0 and high < 1 and sum > 450 and sum < 550) and 'spread from 0 to 1' or 'WRONG')\n"
        "game.log((pcall(game.random, 0) or pcall(game.random, 3, 2) or pcall(game.random, 1.5) or\n"
        "          pcall(game.random, -2147483648, 0) or pcall(game.random, 1, 2147483648)) and 'ALLOWED' or 'refused')\n",
        1, 1);

    run("players who join and leave",
        "local s = ''\n"
        "function on_join(p) s = s .. 'join ' .. p .. ' at ' .. game.frame() .. ', ' end\n"
        "function on_leave(p) s = s .. 'leave ' .. p .. ' at ' .. game.frame() .. ', ' end\n"
        "function on_frame() if game.frame() == 11 then game.log(s) end end\n",
        12, 1);

    run("the session's clock and the timer's stop",
        "function on_frame() if game.frame() == 4 then\n"
        "  game.log((game.clock() == 1004 and game.clock_stop() == nil) and 'the clock counts on' or 'WRONG')\n"
        "end end\n",
        5, 1);

    run("an error in on_join ends the script", "function on_join(p) error('no ' .. p) end\n", 3, 0);

    run("the events of a frame share its work",
        "function on_join(p) for i = 1, 1500000 do end end\n"
        "function on_frame() for i = 1, 1500000 do end end\n",
        3, 0);

    run("on_frame behind a metatable is not called",
        "setmetatable(_G, {__index = function(t, k)\n"
        "  if k == 'on_frame' then return function() game.place(0, 99, 0, 0) end end\n"
        "end})\n",
        5, 1);

    run("a script without end is stopped", "function on_frame() while true do end end\n", 3, 0);

    run("a script that catches the stop is stopped",
        "function on_frame()\n"
        "  while true do pcall(function() while true do end end) end\n"
        "end\n",
        3, 0);

    run("a handler that does not end is stopped",
        "function on_frame()\n"
        "  while true do xpcall(function() while true do end end, function() while true do end end) end\n"
        "end\n",
        3, 0);

    run("a script that runs too long at its start does not start", "while true do end\n", 3, 0);

    run("text without end is stopped",
        "function on_frame()\n"
        "  local s = 'x'\n"
        "  while true do pcall(function() s = s .. s end) end\n"
        "end\n",
        3, 0);

    run("a search without end is stopped",
        "local s = string.rep('a', 500000)\n"
        "function on_frame()\n"
        "  for i = 1, 1000 do pcall(string.find, s, 'b') end\n"
        "end\n",
        3, 0);

    run("a script that keeps everything runs out of memory",
        "local all = {}\n"
        "function on_frame()\n"
        "  for i = 1, 2000 do all[#all + 1] = {i, i + 1, i + 2} end\n"
        "end\n",
        200, 0);

    run("blocks that grow reuse the memory",
        "local keep\n"
        "function on_frame()\n"
        "  local t = {}\n"
        "  for i = 1, 100 + game.frame() * 20 do t[i] = i end\n"
        "  keep = t\n"
        "end\n",
        400, 1);

    run("an error ends the script", "function on_frame() error('line one\\nline two \\200 ' .. game.frame()) end\n", 3, 0);

    run("a power in the text that has no exact answer", "local x = 2 ^ 0.3\n", 1, 0);

    run("an error in the text", "function on_frame( end\n", 3, 0);

    run("compiled code is not taken", "\033Lua", 1, 0);

    /* Events from the game's step: the script hears of them at the next frame, in their order. Events of an
       unknown kind or player are dropped, and so are those past the 64th of one step. */
    {
        static const char script[] =
            "local s, n = '', 0\n"
            "function on_garib(p) n = n + 1; if n <= 3 then s = s .. 'garib ' .. p .. ' at ' .. game.frame() .. ', ' end end\n"
            "function on_death(p) s = s .. 'death ' .. p .. ' at ' .. game.frame() .. ', ' end\n"
            "function on_frame() if game.frame() == 3 then game.log(s .. n .. ' garibs') end end\n";
        int i;
        printf("events from the game's step\n");
        frames = 0;
        G64LuaEvent(1, 0);
        G64LuaLoad(script, (unsigned int)strlen(script));
        G64LuaFrame();
        G64LuaEvent(1, 3);
        G64LuaEvent(2, 15);
        G64LuaEvent(0, 0);
        G64LuaEvent(4, 0);
        G64LuaEvent(1, 16);
        G64LuaEvent(1, -1);
        frames = 1;
        G64LuaFrame();
        for (i = 0; i < 100; i++) {
            G64LuaEvent(1, 2);
        }
        frames = 2;
        G64LuaFrame();
        frames = 3;
        G64LuaFrame();
        if (!G64LuaActive()) {
            printf("FAIL events from the game's step: the script stopped\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Phase 5's events. on_start runs once, at the first frame. on_exit, on_action and on_enemy_death come from the
       game's step; on_enemy_spawn, on_ball and on_puzzle from a look at the game at the start of each frame, as
       changes from the frame before. An action the game doesn't name is dropped. game.enemy reads an enemy. */
    {
        static const char script[] =
            "local s = ''\n"
            "local function add(t) s = s .. t .. ', ' end\n"
            "function on_start() add('start ' .. game.frame() .. ' ' .. game.enemy_count()) end\n"
            "function on_exit(p) add('exit ' .. p) end\n"
            "function on_action(p, a) add(a .. ' ' .. p) end\n"
            "function on_enemy_death(k, p) add('enemy death ' .. k .. ' by ' .. (p and ('' .. p) or 'none')) end\n"
            "function on_enemy_spawn(k) add('enemy spawn ' .. k) end\n"
            "function on_ball(p, kind) add('ball ' .. p .. ' ' .. kind) end\n"
            "function on_puzzle(n, v) add('puzzle ' .. n .. ' ' .. v) end\n"
            "function on_frame()\n"
            "  if game.frame() == 4 then\n"
            "    local x, y, z, kind, alive = game.enemy(1)\n"
            "    add('enemy 1 ' .. x .. ' ' .. y .. ' ' .. z .. ' ' .. kind .. ' ' .. (alive and 'alive' or 'not alive'))\n"
            "    add('enemy 3 ' .. (game.enemy(3) == nil and 'nothing' or 'SOMETHING'))\n"
            "    add('enemy -1 ' .. (pcall(game.enemy, -1) and 'ALLOWED' or 'refused'))\n"
            "    game.log(s)\n"
            "  end\n"
            "end\n";
        printf("events of phase 5\n");
        frames = 0;
        ballKind = 2;
        enemyState[0] = 1;
        enemyState[1] = 0;
        enemyState[2] = 1;
        memset(puzzleVars, 0, sizeof puzzleVars);
        puzzleVars[7] = 3;
        G64LuaLoad(script, (unsigned int)strlen(script));
        G64LuaFrame();
        G64LuaEventValue(7, 0, 1);
        G64LuaEventValue(7, 0, 2);
        G64LuaEventValue(7, 0, 99);
        G64LuaEventValue(8, 255, 2);
        G64LuaEventValue(8, 0, 0);
        G64LuaEventValue(8, 300, 0);
        G64LuaEvent(6, 0);
        enemyState[1] = 1;
        enemyState[2] = 2;
        ballKind = 8;
        puzzleVars[7] = -40;
        frames = 1;
        G64LuaFrame();
        frames = 2;
        G64LuaFrame();
        frames = 3;
        G64LuaFrame();
        frames = 4;
        G64LuaFrame();
        if (!G64LuaActive()) {
            printf("FAIL events of phase 5: the script stopped\n");
            failed++;
        }
        G64LuaReset();
        ballKind = 2;
    }

    /* Phase 5's hooks: the game asks before an action. A hook gives false to stop it, a whole number to change it,
       and nil or true to let it go on. In a hook, the calls that read or change a player are refused. A hook that
       runs too long stops the script. */
    {
        static const char script[] =
            "inHook = ''\n"
            "function before_hurt(p, d) if p == 1 then return false end if d == 2 then return 3 end end\n"
            "function before_pickup(p, kind)\n"
            "  inHook = (pcall(game.pos, 0) and 'pos ALLOWED' or 'pos refused') .. ', frame ' .. game.frame()\n"
            "  return kind ~= 5\n"
            "end\n"
            "function before_exit(p, t) return game.frame() > 2 end\n"
            "function before_death(p) return 2.5 end\n"
            "function on_frame() if game.frame() == 1 then game.log('in a hook: ' .. inHook) end end\n";
        static const char forever[] = "function before_hurt() while true do end end\n";
        int r[9];
        printf("hooks of phase 5\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        G64LuaFrame();
        r[0] = G64LuaBefore("before_hurt", 1, 1, 2);
        r[1] = G64LuaBefore("before_hurt", 0, 2, 2);
        r[2] = G64LuaBefore("before_hurt", 0, 1, 2);
        r[3] = G64LuaBefore("before_pickup", 0, 5, 2);
        r[4] = G64LuaBefore("before_pickup", 0, 4, 2);
        r[5] = G64LuaBefore("before_nothing", 0, 0, 1);
        r[6] = G64LuaBefore("before_exit", 0, 1, 2);
        frames = 1;
        G64LuaFrame();
        frames = 3;
        G64LuaFrame();
        r[7] = G64LuaBefore("before_exit", 0, 1, 2);
        r[8] = G64LuaBefore("before_death", 0, 0, 1);
        printf("    %d %d %d %d %d %d %d %d %d, runs %d\n", r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8],
               G64LuaActive());
        if (r[0] != 0 || r[1] != 3 || r[2] != -1 || r[3] != 0 || r[4] != -1 || r[5] != -1 || r[6] != 0 || r[7] != -1 ||
            r[8] != -1 || G64LuaActive()) {
            printf("FAIL hooks of phase 5\n");
            failed++;
        }
        G64LuaReset();
        G64LuaLoad(forever, (unsigned int)strlen(forever));
        G64LuaFrame();
        r[0] = G64LuaBefore("before_hurt", 0, 1, 2);
        printf("    a hook that runs too long: %d, runs %d\n", r[0], G64LuaActive());
        if (r[0] != -1 || G64LuaActive()) {
            printf("FAIL hooks of phase 5: a hook that runs too long\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Phase 5's HUD: texts and boxes for one player or every player, 96 at most, until game.hud_clear. They are in
       the game's hash. */
    {
        static const char script[] =
            "game.hud_box(-1, 160, 20, 120, 24, 0x102030, 200)\n"
            "game.hud_text(-1, 160, 16, 'Round 1', 0xFFD040, 2)\n"
            "game.hud_text(0, 40, 220, 'a text much longer than the forty characters it may have')\n"
            "game.hud_text(1, 280, 220, 'only player 1')\n"
            "local refused = 0\n"
            "for _, f in ipairs({function() game.hud_text(16, 0, 0, 'x') end, function() game.hud_text(0, 321, 0, 'x') end,\n"
            "                    function() game.hud_box(0, 0, 0, 0, 5) end, function() game.hud_text(0, 0, 0, 'x', 0x1000000) end,\n"
            "                    function() game.hud_text(0, 0, 0, 'x', 0, 4) end}) do\n"
            "  if not pcall(f) then refused = refused + 1 end\n"
            "end\n"
            "local full = 0\n"
            "for i = 1, 100 do if not game.hud_box(2, 10, 10, 5, 5) then full = full + 1 end end\n"
            "game.log('refused ' .. refused .. ', full ' .. full)\n"
            "function on_frame() if game.frame() == 1 then game.hud_clear(2) end if game.frame() == 2 then game.hud_clear() end end\n";
        G64HudItem items[G64_HUD_MAX];
        int n0, n1, n2, i;
        unsigned int h0, h1;
        printf("the HUD of phase 5\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        h0 = G64LuaHash();
        n0 = G64LuaHud(0, items, G64_HUD_MAX);
        for (i = 0; i < n0 && i < 3; i++) {
            printf("    player 0, item %d: kind %d, player %d, at %d %d, size %d by %d, color %06x, size %d, alpha %d, [%s]\n",
                   i, items[i].kind, items[i].player, items[i].x, items[i].y, items[i].w, items[i].h, items[i].color,
                   items[i].size, items[i].alpha, items[i].text);
        }
        n1 = G64LuaHud(1, items, G64_HUD_MAX);
        n2 = G64LuaHud(2, items, G64_HUD_MAX);
        printf("    items: player 0 %d, player 1 %d, player 2 %d\n", n0, n1, n2);
        G64LuaFrame();
        frames = 1;
        G64LuaFrame();
        h1 = G64LuaHash();
        printf("    after game.hud_clear(2): player 2 %d, hash changed %d\n", G64LuaHud(2, items, G64_HUD_MAX), h0 != h1);
        frames = 2;
        G64LuaFrame();
        printf("    after game.hud_clear(): player 0 %d\n", G64LuaHud(0, items, G64_HUD_MAX));
        if (n0 != 3 || n1 != 3 || n2 != 94 || !G64LuaActive()) {
            printf("FAIL the HUD of phase 5\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Phase 5's objects: spawn, move and remove enemies, read and move platforms, read and remove pick-ups. The game
       checks every number. */
    {
        static const char script[] =
            "local s = ''\n"
            "local function add(t) s = s .. t .. ', ' end\n"
            "add('spawn ' .. (game.spawn_enemy(1, 0, 0, 0) or 'none') .. ' ' .. (game.spawn_enemy(1, 0, 0, 0) or 'none') .. ' '\n"
            "    .. (game.spawn_enemy(1, 0, 0, 0) or 'none') .. ' ' .. (game.spawn_enemy(7, 0, 0, 0) or 'none'))\n"
            "add('move enemy ' .. (game.move_enemy(1, 5, 5, 5) and 'yes' or 'no') .. ' ' .. (game.move_enemy(9, 5, 5, 5) and 'yes' or 'no'))\n"
            "add('remove enemy ' .. (game.remove_enemy(0) and 'yes' or 'no') .. ' ' .. (game.remove_enemy(1) and 'yes' or 'no'))\n"
            "add('platforms ' .. game.platform_count())\n"
            "add('move platform ' .. (game.move_platform(1, 99, 0, 0) and 'yes' or 'no'))\n"
            "local x, y, z, tag = game.platform(1)\n"
            "add('platform 1 ' .. x .. ' ' .. tag .. ', platform 2 ' .. (game.platform(2) == nil and 'nothing' or 'SOMETHING'))\n"
            "local px, py, pz, kind, live = game.pickup(0)\n"
            "add('pickups ' .. game.pickup_count() .. ', pickup 0 kind ' .. kind .. ' ' .. (live and 'live' or 'not live'))\n"
            "add('remove pickup ' .. (game.remove_pickup(0) and 'yes' or 'no'))\n"
            "local refused = 0\n"
            "for _, f in ipairs({function() game.spawn_enemy(-1, 0, 0, 0) end, function() game.move_enemy(0, 1e9, 0, 0) end,\n"
            "                    function() game.platform(-1) end, function() game.remove_pickup(10000) end}) do\n"
            "  if not pcall(f) then refused = refused + 1 end\n"
            "end\n"
            "add('refused ' .. refused)\n"
            "game.log(s)\n";
        printf("objects of phase 5\n");
        frames = 0;
        spawnedEnemies = 0;
        movedPlatform = -1;
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive()) {
            printf("FAIL objects of phase 5: the script stopped\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Text on a player's screen: it shows for its frames and then goes; a new text takes the old one's place. */
    {
        static const char script[] =
            "game.show(0, 'for three frames', 3)\n"
            "game.show(2, 'a line that is much too long for the screen, so the game cuts it to sixty characters')\n"
            "game.show(3, 'tab\\there')\n"
            "function on_frame()\n"
            "  if game.frame() == 5 then game.show(0, 'second') end\n"
            "  if game.frame() == 6 then game.show(0, '') end\n"
            "  if game.frame() == 7 then\n"
            "    game.log((pcall(game.show, 16, 'x') or pcall(game.show, 0, 'x', 0) or pcall(game.show, 0, 'x', 1201)\n"
            "              or pcall(game.show, 0)) and 'ALLOWED' or 'refused')\n"
            "  end\n"
            "end\n";
        printf("text on a player's screen\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    [%s] [%s] [%s] [%s]\n", G64LuaShown(0), G64LuaShown(1), G64LuaShown(2), G64LuaShown(3));
        for (frames = 0; frames < 8; frames++) {
            G64LuaFrame();
            printf("    frame %d: [%s]\n", frames, G64LuaShown(0));
        }
        printf("    [%s] [%s]\n", G64LuaShown(-1), G64LuaShown(16));
        if (!G64LuaActive()) {
            printf("FAIL text on a player's screen: the script stopped\n");
            failed++;
        }
        G64LuaReset();
        printf("    after the script: [%s]\n", G64LuaShown(2));
    }

    /* Text over a player's ball: 10 frames by default, or the frames given; cut to 8 characters; an empty text
       takes it away. */
    {
        static const char script[] =
            "game.ball_text(0, '3')\n"
            "game.ball_text(1, 'much too long', 2)\n"
            "game.ball_text(2, 'a\\tb\\200c')\n"
            "game.ball_text(3, 'gone', 5); game.ball_text(3, '')\n"
            "function on_frame()\n"
            "  if game.frame() == 4 then game.ball_text(0, '2', 1) end\n"
            "  if game.frame() == 7 then\n"
            "    game.log((pcall(game.ball_text, 16, 'x') or pcall(game.ball_text, -1, 'x') or\n"
            "              pcall(game.ball_text, 0, 'x', 0) or pcall(game.ball_text, 0, 'x', 1201) or\n"
            "              pcall(game.ball_text, 0)) and 'ALLOWED' or 'refused')\n"
            "  end\n"
            "end\n";
        printf("text over a player's ball\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    [%s] [%s] [%s] [%s]\n", G64LuaBallText(0), G64LuaBallText(1), G64LuaBallText(2),
               G64LuaBallText(3));
        if (strcmp(G64LuaBallText(0), "3") != 0 || strcmp(G64LuaBallText(1), "much too") != 0 ||
            strcmp(G64LuaBallText(2), "a?b?c") != 0 || G64LuaBallText(3)[0] != 0) {
            printf("FAIL text over a player's ball: the texts\n");
            failed++;
        }
        for (frames = 0; frames < 12; frames++) {
            G64LuaFrame();
            printf("    frame %d: [%s] [%s]\n", frames, G64LuaBallText(0), G64LuaBallText(1));
        }
        printf("    [%s] [%s]\n", G64LuaBallText(-1), G64LuaBallText(16));
        if (!G64LuaActive()) {
            printf("FAIL text over a player's ball: the script stopped\n");
            failed++;
        }
        G64LuaReset();
        printf("    after the script: [%s]\n", G64LuaBallText(2));
    }

    /* The session's values: a script reads the values the game started with, asks for amounts to be added (8 in a
       frame), and hears of a value that comes in. The host's part, which adds, isn't here. */
    {
        static const char script[] =
            "local s = game.session(2) .. ' ' .. game.session(15) .. ' ' .. game.session(35)\n"
            "s = s .. (game.add_session(0, 1) and ', ASKED AT THE START' or ', no request at the start')\n"
            "function on_session(k) s = s .. ', heard ' .. k .. ' = ' .. game.session(k) end\n"
            "function on_frame()\n"
            "  if game.frame() == 0 then\n"
            "    local ok = 0\n"
            "    for i = 1, 10 do if game.add_session(i, i * 100) then ok = ok + 1 end end\n"
            "    s = s .. ', ' .. ok .. ' asked'\n"
            "  end\n"
            "  if game.frame() == 1 then game.add_session(0, -7) end\n"
            "  if game.frame() == 3 then\n"
            "    game.log(s .. ', ' .. ((pcall(game.session, 16) or pcall(game.session, 31) or pcall(game.session, 48) or\n"
            "             pcall(game.session, -1) or pcall(game.add_session, 16, 1) or\n"
            "             pcall(game.add_session, 32, 1) or pcall(game.add_session, 0, 2 ^ 40) or\n"
            "             pcall(game.add_session, 0, 1.5)) and 'ALLOWED' or 'refused'))\n"
            "  end\n"
            "end\n";
        unsigned values[144] = {0};
        int req[8][2], n, i;
        printf("the session's values\n");
        values[2] = 42;
        values[15] = 0xFFFFFFFFu;
        /* A player's value that only the host sets: player 3's. */
        values[35] = 7;
        G64SetScriptSession(values);
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        for (frames = 0; frames < 4; frames++) {
            G64LuaFrame();
            n = G64LuaRequests(req, 8);
            printf("    frame %d: %d requests:", frames, n);
            for (i = 0; i < n; i++) {
                printf(" %d+%d", req[i][0], req[i][1]);
            }
            printf("\n");
            if (frames == 1) {
                G64LuaSetSession(2, 50);
                G64LuaSetSession(16, 1);
                G64LuaSetSession(-1, 1);
            }
        }
        if (!G64LuaActive()) {
            printf("FAIL the session's values: the script stopped\n");
            failed++;
        }
        G64LuaReset();
        memset(values, 0, sizeof values);
        G64SetScriptSession(values);
        printf("    without a script: %d requests\n", G64LuaRequests(req, 8));
    }

    /* The pack's options: game.option gives the default until the host sets the option (the session's value 16 + n,
       as the value plus 1), then the value within the range and on the steps. A set option doesn't call on_session.
       Bad declarations are errors. */
    {
        static const char script[] =
            "local heard = ''\n"
            "function on_session(k) heard = heard .. ' heard ' .. k end\n"
            "function on_frame()\n"
            "  local bad = (pcall(game.option, 16, 'X', 1, 0, 2) or pcall(game.option, 0, 'X', 5, 0, 2) or\n"
            "               pcall(game.option, 0, 'X', 1, 2, 0) or pcall(game.option, 0, 'X', 1, 0, 2, 0) or\n"
            "               pcall(game.option, 0, 'X', 1, -2000000, 2)) and ' ALLOWED' or ''\n"
            "  game.show(0, game.option(0, 'EFFECT TIME', 30, 5, 120, 5, 'S') .. ' ' ..\n"
            "               game.option(1, 'LIVES', 3, 1, 9) .. bad .. heard)\n"
            "end\n";
        static const struct {
            int key;
            unsigned value;
            const char *want;
        } steps[] = {
            {-1, 0, "30 3"},       /* nothing set: the defaults */
            {16, 46, "45 3"},      /* option 0 set to 45 */
            {16, 48, "45 3"},      /* 47 is between two steps: 45 */
            {17, 100, "45 9"},     /* option 1 set to 99: kept at 9 */
            {16, 1, "5 9"},        /* option 0 set to 0: kept at 5 */
            {16, 0, "30 9"},       /* option 0 not set again: its default */
            {3, 7, "30 9 heard 3"} /* a script's own value is still heard */
        };
        unsigned values[144] = {0};
        size_t i;
        printf("the pack's options\n");
        G64SetScriptSession(values);
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        for (i = 0; i < sizeof steps / sizeof steps[0]; i++) {
            if (steps[i].key >= 0)
                G64LuaSetSession(steps[i].key, steps[i].value);
            G64LuaFrame();
            frames++;
            printf("    [%s]\n", G64LuaShown(0));
            if (strcmp(G64LuaShown(0), steps[i].want) != 0) {
                printf("FAIL the pack's options: [%s], expected [%s]\n", G64LuaShown(0), steps[i].want);
                failed++;
            }
        }
        G64LuaReset();
    }

    /* The game modes' calls: a kill, a glove that dies, its checkpoint, a new start, the exit and its lock, the
       surface, clones and garibs. The stand-in game keeps what the script set. */
    {
        static const char script[] =
            "local s = ''\n"
            "local function add(v) s = s .. tostring2(v) .. ' ' end\n"
            "function tostring2(v) if v == nil then return 'nil' elseif v == true then return 'yes'\n"
            "  elseif v == false then return 'no' else return '' .. v end end\n"
            "add(game.dying(0)); add(game.kill(0)); add(game.kill(0)); add(game.dying(0)); add(game.dying(3))\n"
            "add(game.kill(3)); add(game.to_start(0)); add(game.to_start(3))\n"
            "local x, y, z = game.checkpoint(0); add(x); add(y); add(z); add(game.checkpoint(3))\n"
            "x, y, z = game.exit_pos(); add(x); add(y); add(z)\n"
            "game.lock_exit(true)\n"
            "game.set_surface('lava', -250.5)\n"
            "game.clone(4, 0, 30); game.clone(63, 2, 599); game.clone(63)\n"
            "add(game.clone_pos(4)); add(game.clone_pos(63)); add(game.clone_pos(0))\n"
            "add(game.garib_count())\n"
            "for k = 0, 4 do local gx, gy, gz, here = game.garib(k); add(gx); add(here) end\n"
            "add(game.tint_garib(1, 0xC040FF)); add(game.tint_garib(9, 0))\n"
            "game.first_person('steady')\n"
            "game.ball_forms(66); game.power_ball(true)\n"
            "game.boost(2, 30, 15, 60); game.boost(3, 7); game.boost(3, 7); game.boost(4, 9); game.boost(4)\n"
            "game.log(s)\n"
            "game.log((pcall(game.first_person, 'x') or pcall(game.first_person) or pcall(game.kill, 16) or pcall(game.set_surface, 'mud', 0) or pcall(game.set_surface, 'water') or\n"
            "          pcall(game.set_surface, 'water', 1e6) or pcall(game.clone, 64, 0, 10) or\n"
            "          pcall(game.clone, 0, 0, 0) or pcall(game.clone, 0, 0, 600) or pcall(game.clone, 0, 16, 10) or\n"
            "          pcall(game.clone_pos, -1) or pcall(game.garib, -1) or pcall(game.garib, 10000) or\n"
            "          pcall(game.tint_garib, 0, 0x1000000) or pcall(game.tint_garib, 0, -1) or\n"
            "          pcall(game.lock_exit) or pcall(game.ball_forms, 256) or pcall(game.ball_forms, -1) or\n"
            "          pcall(game.power_ball) or pcall(game.boost, 16, 1) or pcall(game.boost, 0, 101) or\n"
            "          pcall(game.boost, 0, 0, -1) or pcall(game.boost, 0, 0, 0, 101)) and 'ALLOWED' or 'refused')\n";
        printf("calls for game modes\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    killed %d, to start %d, exit lock %d, surface %d at %.1f, clone 4: player %d after %d, "
               "clone 63: %d, garib 1's color %06X, first person %d, ball forms %d, power ball %d\n",
               killed, toStart, exitLock, surfaceKind, surfaceY, cloneAt[4][0] - 1, cloneAt[4][1], cloneAt[63][0],
               garibTint[1], firstPerson, ballForms, powerBall);
        printf("    boosts: player 2 %d %d %d, player 3 %d %d %d, player 4 %d %d %d\n", boostSet[2][0], boostSet[2][1],
               boostSet[2][2], boostSet[3][0], boostSet[3][1], boostSet[3][2], boostSet[4][0], boostSet[4][1],
               boostSet[4][2]);
        if (boostSet[2][0] != 30 || boostSet[2][1] != 15 || boostSet[2][2] != 60 || boostSet[3][0] != 7 ||
            boostSet[3][1] != 0 || boostSet[3][2] != 0 || boostSet[4][0] != 0 || boostSet[0][0] != 0) {
            printf("FAIL game.boost\n");
            failed++;
        }
        if (!G64LuaActive() || firstPerson != 2 || ballForms != 66 || powerBall != 1 || killed != 1 || toStart != 0 || exitLock != 1 || surfaceKind != 2 ||
            surfaceY != -250.5f || cloneAt[4][0] != 1 || cloneAt[4][1] != 30 || cloneAt[63][0] != 0 ||
            garibTint[1] != 0xC040FF) {
            printf("FAIL calls for game modes\n");
            failed++;
        }
        G64LuaReset();
    }

    /* The bots' calls: game.bot tells a bot, game.press, game.walk and game.aim give true for one and take their
       values, and each refuses a value out of range. */
    {
        static const char script[] =
            "local function n(v) return v and 1 or 0 end\n"
            "botSeen = n(game.bot(0)) + 2 * n(game.bot(2)) + 4 * n(game.press(1, 0x8000, -80, 80)) +\n"
            "          8 * n(game.press(2, 0x8000)) + 16 * n(game.walk(0, 100, -200, 0x4000)) + 32 * n(game.walk(5, 0, 0)) +\n"
            "          64 * n(game.aim(1, 3.14159265358979, -1.5707963267949)) + 128 * n(game.aim(3, 0, 0))\n"
            "botRefused = n(not (pcall(game.press, 0, 0x10000) or pcall(game.press, 0, 0, 81) or pcall(game.press, 16) or\n"
            "               pcall(game.walk, 0, 1e9, 0) or pcall(game.aim, 0, 4, 0) or pcall(game.aim, 0, 0, 2) or\n"
            "               pcall(game.bot)))\n";
        printf("the bots' calls\n");
        memset(botLast, 0, sizeof botLast);
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive() || G64LuaGlobal("botSeen") != 85 || G64LuaGlobal("botRefused") != 1 || botLast[0] != 0 ||
            botLast[1] != 0x4000 || botLast[2] != 100 || botLast[3] != -200 || botLast[4] != 32767 || botLast[5] != 1) {
            printf("FAIL the bots' calls: %.0f %.0f, %d %x %d %d, aim %d %d\n", G64LuaGlobal("botSeen"),
                   G64LuaGlobal("botRefused"), botLast[0], botLast[1], botLast[2], botLast[3], botLast[4], botLast[5]);
            failed++;
        }
        G64LuaReset();
    }

    /* The calls of version 4: each takes its values, refuses what it can't take, and gives what the game gave. */
    {
        static const char script[] =
            "local function n(v) return v and 1 or 0 end\n"
            "first = n(game.to_level(12)) + 2 * n(game.effect('splash', 1, 2, 3)) + 4 * n(game.effect('flash', 10, -20, 30.5)) +\n"
            "        8 * n(game.sees(-1, 0, 0, 1, 0, 0)) + 16 * n(game.sees(1, 0, 0, 5, 6, 7)) +\n"
            "        32 * n(game.move_pickup(0, 99, 0, 0)) + 64 * n(game.move_pickup(1, 99, 0, 0))\n"
            "game.tips(false); game.hide_name(3, true); game.hide_name(4, true); game.hide_name(4, false)\n"
            "game.sound(-1, 'garib'); game.sound(7, 'boom')\n"
            "allowed = 0\n"
            "for _, f in ipairs({function() game.tips() end, function() game.to_level(40) end, function() game.to_level(-1) end,\n"
            "    function() game.to_level(1.5) end, function() game.effect('fire', 0, 0, 0) end, function() game.effect('stars', 0, 0) end,\n"
            "    function() game.effect('stars', 0, 1e6, 0) end, function() game.effect(1, 0, 0, 0) end,\n"
            "    function() game.sound(16, 'garib') end, function() game.sound(-2, 'garib') end, function() game.sound(0, 'x') end,\n"
            "    function() game.sound(0) end, function() game.sees(0, 0, 0, 0, 0) end, function() game.sees(0, 0, 0, 0, 0, 0/0) end,\n"
            "    function() game.hide_name(16, true) end, function() game.hide_name(1) end,\n"
            "    function() game.move_pickup(-1, 0, 0, 0) end, function() game.move_pickup(0, 0, 0) end}) do\n"
            "  if pcall(f) then allowed = allowed + 1 end\n"
            "end\n"
            "looks, hooked = 0, 0\n"
            "function before_hurt() if not pcall(game.sees, 0, 0, 0, 0, 0, 0) then hooked = 1 end end\n"
            "function on_frame()\n"
            "  if game.frame() == 0 then moved = game.to_level(12) and 1 or 0 end\n"
            "  if game.frame() == 1 then while true do game.sees(0, 0, 0, 0, 0, 0); looks = looks + 1 end end\n"
            "end\n";
        int ok, asked;
        double looks;
        printf("the calls of version 4\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        ok = G64LuaActive() && G64LuaGlobal("first") == 4 + 16 + 32 && G64LuaGlobal("allowed") == 0 && tipsOn == 0 &&
             nameHidden == 1u << 3 && levelAsked == -1 && effectsMade == 2 && effectKind == 5 && effectAt[0] == 10.0f &&
             effectAt[1] == -20.0f && effectAt[2] == 30.5f && soundsPlayed == 2 && soundWho == 7 && soundKind == 9 &&
             seesAsked == 2 && seesTo[2] == 7.0f;
        G64LuaFrame();
        G64LuaBefore("before_hurt", 0, 1, 2);
        ok = ok && levelAsked == 12 && G64LuaGlobal("moved") == 1 && G64LuaGlobal("hooked") == 1;
        /* A look costs its work: a script that looks without end stops after about 100 looks of 5000 faces. */
        frames = 1;
        asked = seesAsked;
        looks = G64LuaGlobal("looks");
        G64LuaFrame();
        printf("    looks before the stop: %d\n", seesAsked - asked);
        ok = ok && looks == 0 && !G64LuaActive() && seesAsked - asked >= 90 && seesAsked - asked <= 101;
        if (!ok) {
            printf("FAIL the calls of version 4\n");
            failed++;
        }
        G64LuaReset();
    }

    /* {N} in a text of the screen's or the board's: player N's name. */
    {
        char out[41], small[8];
        g64_names_text("{0} BEATS {13}, {16} {x} {", out, sizeof out, test_name, 16);
        g64_names_text("ab{1}cd", small, sizeof small, test_name, 16);
        printf("names in texts: [%s] [%s]\n", out, small);
        if (strcmp(out, "P0 BEATS A LONG NAME , {16} {x} {") != 0 || strcmp(small, "abP1cd") != 0) {
            printf("FAIL names in texts\n");
            failed++;
        }
        g64_names_text("abcdef{13}", small, sizeof small, test_name, 16);
        if (strcmp(small, "abcdefA") != 0) {
            printf("FAIL a cut name in a text: [%s]\n", small);
            failed++;
        }
    }

    /* game.look: nothing for a player without a view direction, the yaw and the pitch for one who has it. */
    {
        static const char script[] =
            "local a, b = game.look(0)\n"
            "local yaw, pitch = game.look(1)\n"
            "game.log((a == nil and b == nil and 'nil nil' or 'SOMETHING') .. ' ' .. yaw * 100 // 1 .. ' ' .. pitch * 100 // 1 .. ' ' ..\n"
            "         ((pcall(game.look, 16) or pcall(game.look, -1) or pcall(game.look)) and 'ALLOWED' or 'refused'))\n";
        printf("game.look\n");
        lookAsked = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive() || lookAsked != 2) {
            printf("FAIL game.look\n");
            failed++;
        }
        G64LuaReset();
    }

    /* The extra game modes' calls: lines, a ball's color, the two rules, a push, the ball and a life. */
    {
        static const char script[] =
            "local s = ''\n"
            "local function add(v) if v == nil then s = s .. 'nil ' elseif v == true then s = s .. 'yes '\n"
            "  elseif v == false then s = s .. 'no ' else s = s .. v .. ' ' end end\n"
            "game.line(3, 0, 2, 0x112233); game.line(5, 1, 0); game.line(5)\n"
            "game.tint_ball(2, 0xFF0000); game.tint_ball(4, 0x00FF00); game.tint_ball(4)\n"
            "game.keep_ball(true); game.checkpoints(false); game.pause_row('checkpoint', false)\n"
            "game.push(0, 1.5, -200, 200); game.push(3, 1, 1, 1)\n"
            "add(game.has_ball(0)); add(game.has_ball(3)); add(game.take_life(0)); add(game.take_life(3))\n"
            "add(game.ball_place(0, 10, 20, 30)); add(game.ball_push(0, 1, 2, 3)); add(game.ball_push(0, 1, 2, 3))\n"
            "add(game.ball_place(3, 1, 1, 1)); add(game.ball_push(3, 1, 1, 1)); add(game.ball_speed(3))\n"
            "local bx, by, bz = game.ball_speed(0); add(bx + by + bz)\n"
            "add(game.ball_size(0)); add(game.ball_size(0, 6)); add(game.ball_size(3, 6)); add(game.ball_size(0, 0))\n"
            "game.camera(0, 1, 2, 3, 4, 5, 6); game.camera(2, 9, 9, 9, 9, 9, 9); game.camera(2)\n"
            "add(game.turn(0, 1.5)); add(game.turn(3, 1))\n"
            "local sx, sy = game.stick(0); add(sx); add(sy); add(game.stick(3))\n"
            "game.log(s)\n"
            "game.log((pcall(game.line, 16, 0, 1) or pcall(game.line, -1) or pcall(game.line, 0, 0, 16) or\n"
            "          pcall(game.line, 0, 0, 1, 0x1000000) or pcall(game.tint_ball, 16, 0) or\n"
            "          pcall(game.tint_ball, 0, -1) or pcall(game.keep_ball) or pcall(game.checkpoints) or\n"
            "          pcall(game.pause_row, 'exit', false) or pcall(game.pause_row) or\n"
            "          pcall(game.push, 0, 201, 0, 0) or pcall(game.push, 0, 0, 0) or pcall(game.has_ball, -1) or\n"
            "          pcall(game.ball_push, 0, 0, -201, 0) or pcall(game.ball_place, 0, 100001, 0, 0) or\n"
            "          pcall(game.ball_place, 16, 0, 0, 0) or pcall(game.ball_speed, -1) or\n"
            "          pcall(game.ball_size, 0, 1) or pcall(game.ball_size, 0, 31) or pcall(game.ball_size, 16) or\n"
            "          pcall(game.camera, 0, 1, 2, 3) or pcall(game.camera, 0, 100001, 0, 0, 0, 0, 0) or\n"
            "          pcall(game.camera, 16) or pcall(game.turn, 0) or pcall(game.turn, 0, 1001) or\n"
            "          pcall(game.stick, 16) or\n"
            "          pcall(game.take_life, 16)) and 'ALLOWED' or 'refused')\n";
        printf("calls for extra game modes\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    line 3: %d %d %06X, line 5: %d, ball 2's color %06X, ball 4's %06X, keep %d, checkpoints %d, "
               "%d pushes, last %.1f %.1f %.1f, %d lives taken, pause rows %d\n",
               ruleLine[3][0] - 1, ruleLine[3][1] - 1, ruleLine[3][2], ruleLine[5][0], ruleTint[2], ruleTint[4],
               ruleKeep, ruleCheckpoints, rulePushes, rulePush[0], rulePush[1], rulePush[2], ruleLives, rulePause);
        if (!G64LuaActive() || ruleLine[3][0] != 1 || ruleLine[3][1] != 3 || ruleLine[3][2] != 0x112233 ||
            ruleLine[5][0] != 0 || ruleTint[2] != 0xFF0000 || ruleTint[4] != 0 || ruleKeep != 1 ||
            ruleCheckpoints != 0 || rulePushes != 1 || rulePush[0] != 1.5f || rulePush[1] != -200.0f ||
            rulePush[2] != 200.0f || ruleLives != 1 || rulePause != 2 || ruleBall[0] != 10.0f ||
            ruleBall[1] != 20.0f || ruleBall[2] != 30.0f || ruleBallSpeed[0] != 2.0f || ruleBallSpeed[1] != 4.0f ||
            ruleBallSpeed[2] != 6.0f || ruleCameraOn != 1 || ruleCameraCalls != 3 || ruleCamera[0] != 1.0f ||
            ruleCamera[2] != 3.0f || ruleCamera[5] != 6.0f || ruleTurns != 1 || ruleTurn != 1.5f) {
            printf("FAIL calls for extra game modes\n");
            failed++;
        }
        G64LuaReset();
    }

    /* The hide-and-seek calls: the stand-in game keeps what the script set. */
    {
        static const char script[] =
            "local s = game.seed() .. ' ' .. game.props() .. ' ' .. game.prop_name(1) .. ' ' .. game.buttons(0)\n"
            "s = s .. ' ' .. (game.prop_name(5) == nil and 'none' or 'some')\n"
            "game.freeze(2, true); game.freeze(3, true); game.freeze(3, false)\n"
            "game.blind(1, true); game.hide_names(true); game.watch(4, 2); game.watch(5, 1); game.watch(5)\n"
            "s = s .. ' ' .. (game.disguise(6, 1) and 'yes' or 'no') .. ' ' .. (game.disguise(7, 15) and 'yes' or 'no')\n"
            "game.board(1, 'FOUND {2} AT 0 05'); game.board(8, string.rep('X', 50))\n"
            "game.legend(1, 'D-UP  NEXT PROP'); game.legend(4, string.rep('Y', 30)); game.legend_show(3, true)\n"
            "game.legend_show(5, true); game.legend_show(5, false); game.legend(6, 'C-UP  CALL')\n"
            "local px, py = game.prop_pos(6); s = s .. ' ' .. py .. ' ' .. (game.prop_pos(2) == nil and 'none' or 'some')\n"
            "game.call_out(6)\n"
            "game.log(s)\n"
            "game.log((pcall(game.board, 0, 'x') or pcall(game.board, 9, 'x') or pcall(game.freeze, 16, true) or\n"
            "          pcall(game.freeze, 0) or pcall(game.disguise, 0, 24) or pcall(game.prop_name, -1) or\n"
            "          pcall(game.watch, 0, 16) or pcall(game.blind, 0) or pcall(game.legend, 0, 'x') or\n"
            "          pcall(game.legend, 7, 'x') or pcall(game.legend_show, 16, true) or pcall(game.call_out, 16) or\n"
            "          pcall(game.prop_pos, -1)) and 'ALLOWED' or 'refused')\n";
        printf("calls for hide-and-seek modes\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    frozen %04X, blind %04X, names %d, watch 4: %d, watch 5: %d, disguise 6: %d, 7: %d, board [%s] [%s]\n",
               hideFrozen, hideBlind, hideNames, hideWatch[4] - 1, hideWatch[5] - 1, hideDisguise[6] - 1,
               hideDisguise[7] - 1, hideBoard[0], hideBoard[7]);
        if (!G64LuaActive() || hideFrozen != 4 || hideBlind != 2 || hideNames != 1 || hideWatch[4] != 3 ||
            hideWatch[5] != 0 || hideDisguise[6] != 2 || hideDisguise[7] != 0 ||
            strcmp(hideBoard[0], "FOUND {2} AT 0 05") != 0 || strlen(hideBoard[7]) != 40 ||
            strcmp(hideLegend[0], "D-UP  NEXT PROP") != 0 || strlen(hideLegend[3]) != 24 || hideLegendShown != 8 ||
            strcmp(hideLegend[5], "C-UP  CALL") != 0 || hideCalls != 0x40) {
            printf("FAIL calls for hide-and-seek modes\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Glod's calls: game.pod with its laps (3 without them), the phase, and laps out of 1 to 9 that stop the script. */
    {
        static const char script[] =
            "game.pod(true)\n"
            "if game.pod_phase() ~= 3 then error('wrong phase') end\n"
            "game.pod(true, 5, 7, 4)\n"
            "game.pod_line({0, 0, 0, 50, 100, 0, 0, 50, 100, 0, 100, 60}, false)\n"
            "game.pod_decks({0, 0, 0, 100, 10, 0, 40, 0, 0, 0, 0, 0, 100, 70})\n"
            "game.pod_cuts({2, 9, 45, 12, 20, 40.5})\n"
            "local picks = game.pod_pick(30, 0x900003, {24, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1})\n"
            "if #picks ~= 16 or picks[1] ~= 24 or picks[2] ~= 0 or picks[3] ~= 5 or picks[16] ~= 1 then error('picks') end\n"
            "game.pod_racer(1, 5, {0, 12, 24, 36, 48, 60, 0})\n"
            "game.pod_mode(2)\n"
            "game.pod_parts(4)\n"
            "game.pod_cheats(21)\n"
            "game.pod_mirror(true)\n"
            "game.pod_bag(true)\n"
            "game.pod_auto(20)\n"
            "if game.pod_over() then error('over') end\n"
            "if game.pod_next(5) then error('a next level in the first run') end\n"
            "if not pcall(game.pod_mode, 4) then error('the watch mode refused') end\n"
            "game.pod_mode(2)\n"
            "if pcall(game.pod_auto, -1) or pcall(game.pod_auto, 121) or pcall(game.pod_next, 40) or\n"
            "   pcall(game.pod_next, -1) or pcall(game.pod_next, 1.5) then error('allowed') end\n"
            "if pcall(game.pod, true, 0) or pcall(game.pod, true, 10) or pcall(game.pod, true, 3, 16) or\n"
            "   pcall(game.pod, true, 3, 2, 5) or pcall(game.pod_line, {1, 2, 3}) or pcall(game.pod_line, {1, 2, 3, 4}) or\n"
            "   pcall(game.pod_line, {0, 0, 0, 1, 2e6, 0, 0, 1}) or pcall(game.pod_decks, {1, 2, 3, 4, 5, 6}) or\n"
            "   pcall(game.pod_decks, {0, 0, 0, 1, 1, 1, 2e6}) or pcall(game.pod_cuts, {1, 2}) or\n"
            "   pcall(game.pod_cuts, {1.5, 9, 40}) or pcall(game.pod_cuts, {-1, 9, 40}) or\n"
            "   pcall(game.pod_cuts, {1, 9, 40, 1, 9, 40, 1, 9, 40, 1, 9, 40, 1, 9, 40, 1, 9, 40, 1, 9, 40, 1, 9, 40,\n"
            "                         1, 9, 40}) or pcall(game.pod_pick, -1) or pcall(game.pod_pick, 61) or\n"
            "   pcall(game.pod_pick, 10, 0, {1}) or pcall(game.pod_pick, 10, 0, 7) or\n"
            "   pcall(game.pod_pick, 10, 0, {25, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}) or\n"
            "   pcall(game.pod_pick, 10, 1 << 24) or pcall(game.pod_pick, 10, -1) or pcall(game.pod_pick, 2.5) or\n"
            "   pcall(game.pod_racer, 16, 0) or pcall(game.pod_racer, 0, 24) or pcall(game.pod_racer, 0, -2) or\n"
            "   pcall(game.pod_racer, 0, 1, {1, 2}) or pcall(game.pod_racer, 0, 1, {0, 0, 0, 0, 0, 0, 61}) or\n"
            "   pcall(game.pod_racer, 0, 1, {0, 0, 0, 0, 0, 0, -1}) or pcall(game.pod_racer, 0, 1, 7) or\n"
            "   pcall(game.pod_mode, 5) or pcall(game.pod_mode, -1) or pcall(game.pod_mode, 1.5) or\n"
            "   pcall(game.pod_parts, 0) or pcall(game.pod_parts, 7) or pcall(game.pod_parts, 2.5) or\n"
            "   pcall(game.pod_cheats, 32) or pcall(game.pod_cheats, -1) or pcall(game.pod_mirror, 1) or pcall(game.pod_bag, 0)\n"
            "   then error('allowed') end\n";
        printf("calls for Glod\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive() || podOn != 1 || podLaps != 5 || podBots != 7 || podSkill != 3 || podPoints != 3 ||
            podLoop != 0 || podDecks != 2 || podDeckWidth != 70.0f || podCuts != 2 || podCutEnd != 20.0f || podPick != 30 ||
            podOpen != 0x900003u || podRacer != 105 || podBonusSum != 180 || podMode != 2 ||
            podParts != 4 || podCheats != 21 || podMirror != 1 || podBag != 1 || podAuto != 20 || podNext != -1) {
            printf("FAIL calls for Glod\n");
            failed++;
        }
        G64LuaReset();
    }

    /* The basketball calls: the stand-in keeps game.hoops's settings and answers the others. A team of 5 is allowed,
       one of 6 is not. A wrong answer or a call that a script may not make stops the script. */
    {
        static const char script[] =
            "if not pcall(game.hoops, true, 5) then error('5 on 5 refused') end\n"
            "game.hoops(true, 2, 5, 3, false)\n"
            "local kind, p, team, value, at = game.hoops_event()\n"
            "local s = game.hoops_score(0) .. ' ' .. game.hoops_score(1) .. ' ' .. game.hoops_clock() .. ' ' ..\n"
            "  game.hoops_shot_clock() .. ' ' .. game.hoops_phase() .. ' ' .. game.hoops_team(1) .. ' ' ..\n"
            "  game.hoops_team(3) .. ' ' .. kind .. ' ' .. p .. ' ' .. team .. ' ' .. value .. ' ' .. at .. ' ' ..\n"
            "  (game.hoops_has_ball(0) and 'true' or 'false') .. ' ' .. (game.hoops_has_ball(1) and 'true' or 'false')\n"
            "game.log(s)\n"
            "if s ~= '12 9 6000 320 2 1 -1 2 0 0 3 40 true false' then error('wrong answers') end\n"
            "if pcall(game.hoops, true, 6) or pcall(game.hoops, true, 3, 11) or pcall(game.hoops, true, 3, 3, 4) or\n"
            "   pcall(game.hoops_score, 2) or pcall(game.hoops_team, 16) or pcall(game.hoops_has_ball, -1) then\n"
            "  error('allowed')\n"
            "end\n";
        printf("calls for basketball\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive() || hoopsOn != 1 || hoopsSize != 2 || hoopsMinutes != 5) {
            printf("FAIL calls for basketball\n");
            failed++;
        }
        G64LuaReset();
    }

    /* The sim variant's arguments and calls: a style, fouls off, the period and a team's fouls. A bad style and a
       quarter longer than 5 minutes stop the script. game.hoops with 5 arguments sets style 0. */
    {
        static const char script[] =
            "game.hoops(true, 3, 2, 2, false, 1, false)\n"
            "local s = game.hoops_period() .. ' ' .. game.hoops_fouls(0) .. ' ' .. game.hoops_fouls(1)\n"
            "game.log(s)\n"
            "if s ~= '2 3 4' then error('wrong answers') end\n"
            "if pcall(game.hoops, true, 3, 2, 2, false, 2) or pcall(game.hoops, true, 3, 2, 2, false, -1) or\n"
            "   pcall(game.hoops, true, 3, 2, 2, false, 'sim') or pcall(game.hoops, true, 3, 6, 2, false, 1) or\n"
            "   pcall(game.hoops_fouls, 2) then\n"
            "  error('allowed')\n"
            "end\n"
            "game.hoops(true, 3, 2, 2, false, 1)\n"
            "simFouls = 1\n";
        printf("calls for the basketball sim\n");
        frames = 0;
        hoopsStyle = hoopsFouls = -1;
        G64LuaLoad(script, (unsigned int)strlen(script));
        if (!G64LuaActive() || hoopsOn != 1 || hoopsStyle != 1 || hoopsFouls != 1 || hoopsMinutes != 2) {
            printf("FAIL calls for the basketball sim\n");
            failed++;
        }
        G64LuaReset();
        {
            static const char arcade[] = "game.hoops(true, 3, 3, 2, true)\n";
            G64LuaLoad(arcade, (unsigned int)strlen(arcade));
            if (!G64LuaActive() || hoopsStyle != 0) {
                printf("FAIL game.hoops with 5 arguments sets the arcade\n");
                failed++;
            }
            G64LuaReset();
        }
    }

    /* The extra game modes' calls: the seed, the scale and its request (refused in the first run), the effects,
       the big glove and the ground. */
    {
        static const char script[] =
            "first = game.set_scale(50) and 1 or 0\n"
            "seed, onground, offground = game.seed(), game.on_ground(0) and 1 or 0, game.on_ground(3) == nil and 1 or 0\n"
            "big, bigOther = game.big_glove(0, 100) and 1 or 0, game.big_glove(3, 100) and 1 or 0\n"
            "game.low_gravity(true); game.reverse_stick(true); game.slippery(true); game.fast_enemies(true)\n"
            "game.slippery(false)\n"
            "refused = (pcall(game.set_scale, 24) or pcall(game.set_scale, 100, 301) or pcall(game.big_glove, 0, 0) or\n"
            "           pcall(game.big_glove, 0, 30001) or pcall(game.on_ground, 16) or pcall(game.low_gravity)) and 0 or 1\n"
            "function on_frame()\n"
            "  later = game.set_scale(80, 90, 70) and 1 or 0\n"
            "  local x, y, z = game.scale()\n"
            "  scaled = x * 10000 + y * 100 + z\n"
            "end\n";
        printf("calls for the extra game modes\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        G64LuaFrame();
        printf("    seed %.0f, set_scale in the first run %.0f, later %.0f, scale %.0f, effects %d, big glove %.0f %.0f, "
               "on the ground %.0f %.0f, refused %.0f\n",
               G64LuaGlobal("seed"), G64LuaGlobal("first"), G64LuaGlobal("later"), G64LuaGlobal("scaled"),
               chaosEffects, G64LuaGlobal("big"), G64LuaGlobal("bigOther"), G64LuaGlobal("onground"),
               G64LuaGlobal("offground"), G64LuaGlobal("refused"));
        if (!G64LuaActive() || G64LuaGlobal("seed") != 0x12345678 || G64LuaGlobal("first") != 0 || G64LuaGlobal("later") != 1 ||
            G64LuaGlobal("scaled") != 809070 || chaosEffects != 11 || G64LuaGlobal("big") != 1 ||
            G64LuaGlobal("bigOther") != 0 || G64LuaGlobal("onground") != 1 || G64LuaGlobal("offground") != 1 ||
            G64LuaGlobal("refused") != 1) {
            printf("FAIL calls for the extra game modes\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Chaos's calls: each kind's number reaches the game in g64chaos.h's order; values out of range are refused; a
       stopped script clears the effects. */
    {
        static const char script[] =
            "game.gravity(25); game.enemy_speed('hyper'); game.move_scale(50, 200, 25); game.no_hurt(true)\n"
            "game.cheat_effect('mad_garibs', true); game.input('red_light'); game.view('tint', 0x123456)\n"
            "spell = game.spell(0, 'vanish', 40) and 1 or 0\n"
            "red = game.red_light() and 1 or 0\n"
            "refused = (pcall(game.gravity, 30) or pcall(game.gravity) or pcall(game.enemy_speed, 'warp') or\n"
            "           pcall(game.move_scale, 24) or pcall(game.move_scale, 100, 201) or pcall(game.spell, 0, 'frog', -1) or\n"
            "           pcall(game.spell, 0, 'frog', 30001) or pcall(game.spell, 16, 'frog', 5) or\n"
            "           pcall(game.spell, 0, 'death', 5) or pcall(game.cheat_effect, 'level_select', true) or\n"
            "           pcall(game.input, 'jump') or pcall(game.view, 'tint', 0x1000000) or pcall(game.view, 'x-ray') or\n"
            "           pcall(game.no_hurt)) and 0 or 1\n"
            "function on_frame()\n"
            "  game.view('wobbly'); game.input('none'); game.move_scale()\n"
            "  error('stop')\n"
            "end\n";
        int clears;
        printf("Chaos's calls\n");
        frames = 0;
        G64LuaLoad(script, (unsigned int)strlen(script));
        printf("    gravity %d, enemies %d, moves %d %d %d, no hurt %d, cheat %d %d, input %d, view %d %06x, spell %d %d "
               "%d (%.0f), red %.0f, refused %.0f\n",
               chaosGravity, chaosEnemies, chaosMove[0], chaosMove[1], chaosMove[2], chaosNoHurt, chaosCheat[0],
               chaosCheat[1], chaosInput, chaosView, chaosColor, chaosSpell[0], chaosSpell[1], chaosSpell[2],
               G64LuaGlobal("spell"), G64LuaGlobal("red"), G64LuaGlobal("refused"));
        if (!G64LuaActive() || chaosGravity != 25 || chaosEnemies != 4 || chaosMove[0] != 50 || chaosMove[1] != 200 ||
            chaosMove[2] != 25 || !chaosNoHurt || chaosCheat[0] != 13 || !chaosCheat[1] || chaosInput != 23 ||
            chaosView != 13 || chaosColor != 0x123456 || chaosSpell[0] != 0 || chaosSpell[1] != 4 ||
            chaosSpell[2] != 40 || G64LuaGlobal("spell") != 1 || G64LuaGlobal("red") != 1 ||
            G64LuaGlobal("refused") != 1) {
            printf("FAIL Chaos's calls\n");
            failed++;
        }
        clears = chaosClears;
        G64LuaFrame();
        printf("    after a frame: view %d, input %d, moves %d %d %d, the script stopped %d, clears %d\n", chaosView,
               chaosInput, chaosMove[0], chaosMove[1], chaosMove[2], !G64LuaActive(), chaosClears - clears);
        if (chaosView != 28 || chaosInput != 0 || chaosMove[0] != 100 || chaosMove[2] != 100 || G64LuaActive() ||
            chaosClears - clears != 1) {
            printf("FAIL Chaos's calls in a frame, and the stop\n");
            failed++;
        }
        G64LuaReset();
    }

    /* Several scripts at once (one for each pack of a session): each has its own variables, its own keys of the
       session's values and its own options, and they run in their order. A script that fails or runs too long stops
       alone. The block and the work are shared out equally. */
    {
        static const char first[] =
            "x = 1\n"
            "order = ''\n"
            "garibs = 0\n"
            "function on_garib(p) garibs = garibs + 1 end\n"
            "function on_session(k) heard = k end\n"
            "function before_hurt(p, d) asked = (asked or 0) + 1 if d == 5 then return 5 end end\n"
            "function on_frame()\n"
            "  x = x + 1\n"
            "  game.hud_clear() game.hud_text(-1, 10, 10, 'FIRST')\n"
            "  game.show(0, 'first')\n"
            "  if game.frame() == 0 then game.add_session(1, 5) end\n"
            "  mine = game.session(1)\n"
            "  option = game.option(0, 'A', 3, 0, 9)\n"
            "end\n";
        static const char second[] =
            "x = 100\n"
            "garibs = 0\n"
            "function on_garib(p) garibs = garibs + 1 end\n"
            "function on_session(k) heard = k end\n"
            "function before_hurt(p, d) asked = (asked or 0) + 1 if d == 7 then return false end end\n"
            "function on_frame()\n"
            "  x = x + 10\n"
            "  game.hud_clear() game.hud_text(-1, 10, 20, 'SECOND')\n"
            "  game.show(0, 'second')\n"
            "  if game.frame() == 0 then game.add_session(1, 7) end\n"
            "  mine = game.session(1)\n"
            "  option = game.option(0, 'A', 4, 0, 9)\n"
            "  if game.frame() == 6 then while true do end end\n"
            "end\n";
        const char *sources[2] = {first, second};
        unsigned sizes[2] = {sizeof first - 1, sizeof second - 1};
        unsigned values[144] = {0};
        int req[16][2], n, i, r[3], ok = 1;
        unsigned hash[2];
        G64HudItem items[8];
        printf("several scripts at once\n");
        G64SetScriptSession(values);
        frames = 0;
        n = G64LuaLoadList(sources, sizes, 2);
        G64LuaFrame();
        n = G64LuaRequests(req, 16);
        printf("    requests:");
        for (i = 0; i < n; i++) {
            printf(" %d+%d", req[i][0], req[i][1]);
        }
        printf("\n");
        ok &= n == 2 && req[0][0] == 1 && req[0][1] == 5 && req[1][0] == 49 && req[1][1] == 7;
        /* The host's sums come back: each script's own key 1, and the second script's option 0. */
        G64LuaSetSession(1, 5);
        G64LuaSetSession(49, 7);
        G64LuaSetSession(64, 6);
        G64LuaEvent(1, 0);
        frames = 1;
        G64LuaFrame();
        n = G64LuaHud(0, items, 8);
        printf("    x %.0f %.0f, own value %.0f %.0f, heard %.0f %.0f, option %.0f %.0f, garibs %.0f %.0f, shown [%s], HUD "
               "%d [%s] [%s]\n",
               G64LuaGlobalOf(0, "x"), G64LuaGlobalOf(1, "x"), G64LuaGlobalOf(0, "mine"), G64LuaGlobalOf(1, "mine"),
               G64LuaGlobalOf(0, "heard"), G64LuaGlobalOf(1, "heard"), G64LuaGlobalOf(0, "option"),
               G64LuaGlobalOf(1, "option"), G64LuaGlobalOf(0, "garibs"), G64LuaGlobalOf(1, "garibs"), G64LuaShown(0), n,
               n > 0 ? items[0].text : "", n > 1 ? items[1].text : "");
        ok &= G64LuaGlobalOf(0, "x") == 3 && G64LuaGlobalOf(1, "x") == 120 && G64LuaGlobalOf(0, "mine") == 5 &&
              G64LuaGlobalOf(1, "mine") == 7 && G64LuaGlobalOf(0, "heard") == 1 && G64LuaGlobalOf(1, "heard") == 1 &&
              G64LuaGlobalOf(0, "option") == 3 && G64LuaGlobalOf(1, "option") == 5 &&
              G64LuaGlobalOf(0, "garibs") == 1 && G64LuaGlobalOf(1, "garibs") == 1 &&
              strcmp(G64LuaShown(0), "first\nsecond") == 0 && n == 2 && strcmp(items[0].text, "FIRST") == 0 &&
              strcmp(items[1].text, "SECOND") == 0;
        /* Hooks in the scripts' order: the first that answers decides, and the ones after it aren't asked. */
        r[0] = G64LuaBefore("before_hurt", 0, 1, 2);
        r[1] = G64LuaBefore("before_hurt", 0, 5, 2);
        r[2] = G64LuaBefore("before_hurt", 0, 7, 2);
        printf("    hooks %d %d %d, asked %.0f %.0f\n", r[0], r[1], r[2], G64LuaGlobalOf(0, "asked"),
               G64LuaGlobalOf(1, "asked"));
        ok &= r[0] == -1 && r[1] == 5 && r[2] == 0 && G64LuaGlobalOf(0, "asked") == 3 &&
              G64LuaGlobalOf(1, "asked") == 2;
        hash[0] = G64LuaHash();
        /* The second script runs too long at frame 6 and stops alone. */
        for (frames = 2; frames < 8; frames++) {
            G64LuaFrame();
        }
        n = G64LuaHud(0, items, 8);
        printf("    after frame 7: running %d, x %.0f %.0f, HUD %d [%s]\n", G64LuaActive(), G64LuaGlobalOf(0, "x"),
               G64LuaGlobalOf(1, "x"), n, n > 0 ? items[0].text : "");
        ok &= G64LuaActive() && G64LuaGlobalOf(0, "x") == 9 && G64LuaGlobalOf(1, "x") == -1 && n == 1 &&
              strcmp(items[0].text, "FIRST") == 0;
        G64LuaReset();
        /* The same scripts again give the same hash. */
        frames = 0;
        G64LuaLoadList(sources, sizes, 2);
        G64LuaFrame();
        G64LuaSetSession(1, 5);
        G64LuaSetSession(49, 7);
        G64LuaSetSession(64, 6);
        G64LuaEvent(1, 0);
        frames = 1;
        G64LuaFrame();
        G64LuaBefore("before_hurt", 0, 1, 2);
        G64LuaBefore("before_hurt", 0, 5, 2);
        G64LuaBefore("before_hurt", 0, 7, 2);
        hash[1] = G64LuaHash();
        G64LuaReset();
        printf("    the same hash again %d\n", hash[0] == hash[1]);
        ok &= hash[0] == hash[1];
        if (!ok) {
            printf("FAIL several scripts at once\n");
            failed++;
        }
    }

    /* The shares: alone, a script may use the whole block and the whole frame's work. With three others, each gets a
       quarter, and a script that needs more than its quarter stops alone: one that keeps 800 KB of text, and one
       whose frame takes about a million steps. */
    {
        static const char big[] =
            "t = {}\n"
            "function on_frame()\n"
            "  t[#t + 1] = string.rep('x', 100000)\n"
            "  done = #t\n"
            "end\n";
        static const char busy[] =
            "function on_frame()\n"
            "  local s = 0\n"
            "  for i = 1, 400000 do s = s + i end\n"
            "  done = 1\n"
            "end\n";
        static const char small[] = "function on_frame() done = 1 end\n";
        const char *sources[4];
        unsigned sizes[4];
        int alone[2], shared[2], others, i;
        printf("shares of the block and the work\n");
        frames = 0;
        alone[0] = G64LuaLoad(big, sizeof big - 1) == 0;
        for (i = 0; i < 8; i++) {
            G64LuaFrame();
        }
        alone[0] &= G64LuaActive() && G64LuaGlobal("done") == 8;
        G64LuaReset();
        alone[1] = G64LuaLoad(busy, sizeof busy - 1) == 0;
        G64LuaFrame();
        alone[1] &= G64LuaActive();
        G64LuaReset();
        for (i = 0; i < 4; i++) {
            sources[i] = small;
            sizes[i] = sizeof small - 1;
        }
        sources[0] = big;
        sizes[0] = sizeof big - 1;
        G64LuaLoadList(sources, sizes, 4);
        for (i = 0; i < 8; i++) {
            G64LuaFrame();
        }
        shared[0] = G64LuaGlobalOf(0, "done") == 8;
        others = G64LuaGlobalOf(1, "done") == 1 && G64LuaGlobalOf(2, "done") == 1 && G64LuaGlobalOf(3, "done") == 1;
        G64LuaReset();
        sources[0] = small;
        sizes[0] = sizeof small - 1;
        sources[3] = busy;
        sizes[3] = sizeof busy - 1;
        G64LuaLoadList(sources, sizes, 4);
        G64LuaFrame();
        shared[1] = G64LuaGlobalOf(3, "done") == 1;
        others &= G64LuaGlobalOf(0, "done") == 1 && G64LuaGlobalOf(1, "done") == 1 && G64LuaGlobalOf(2, "done") == 1;
        G64LuaReset();
        printf("    alone: memory %d, work %d; one of four: memory %d, work %d; the others run %d\n", alone[0], alone[1],
               shared[0], shared[1], others);
        if (!alone[0] || !alone[1] || shared[0] || shared[1] || !others) {
            printf("FAIL shares of the block and the work\n");
            failed++;
        }
    }

    printf("%s: %d failures\n", failed ? "FAIL" : "ok", failed);
    return failed != 0;
}
