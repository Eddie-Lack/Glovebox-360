/* Fuzz target for the scripts' sandbox: the input is a script's text. The script loads and runs for a few frames.
   It must end within the limit on work, whatever it does, and must not reach memory outside the scripts' block. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int G64LuaLoad(const char *source, unsigned int size);
void G64LuaFrame(void);
void G64LuaReset(void);
void G64LuaEvent(int kind, int player);
int G64LuaLoadList(const char *const *sources, const unsigned int *sizes, int n);
void G64LuaSetSession(int key, unsigned int value);
int G64LuaBefore(const char *name, int a, int b, int n);
unsigned int G64LuaHash(void);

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

int G64PlayerInLevel(int p) {
    return p == 0 || (p == 1 && frames == 1);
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

int G64PlayerBallType(int p) {
    return p == 0 ? 2 : -1;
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
void G64SetBoost(int p, int speed, int jump, int ball) {
    if (p < 0 || p >= 16 || speed < 0 || speed > 100 || jump < 0 || jump > 100 || ball < 0 || ball > 100) {
        abort();
    }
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
    return k == 1 ? 2 : 1;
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
void G64RulesSetLine(int k, int a, int b, unsigned rgb) {
    (void)k, (void)a, (void)b, (void)rgb;
}
void G64RulesRemoveLine(int k) {
    (void)k;
}
void G64RulesTintBall(int p, unsigned rgb) {
    (void)p, (void)rgb;
}
void G64RulesKeepBall(int on) {
    (void)on;
}
void G64RulesCheckpoints(int on) {
    (void)on;
}
void G64RulesPush(int p, float x, float y, float z) {
    (void)p, (void)x, (void)y, (void)z;
}
int G64RulesHasBall(int p) {
    return p == 0;
}
int G64RulesBallPlace(int p, float x, float y, float z) {
    (void)x, (void)y, (void)z;
    return p == 0;
}
int G64RulesBallPush(int p, float x, float y, float z) {
    (void)x, (void)y, (void)z;
    return p == 0;
}
int G64RulesBallSpeed(int p, float *x, float *y, float *z) {
    *x = *y = *z = 0;
    return p == 0;
}
float G64RulesBallSize(int p, int set, float radius) {
    (void)set;
    return p == 0 ? radius : -1.0f;
}
int G64RulesTakeLife(int p) {
    return p == 0;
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
void G64ChaosGravity(int percent) {
    (void)percent;
}
void G64ChaosEnemySpeed(int kind) {
    (void)kind;
}
int G64ChaosSpell(int p, int kind, int frames) {
    (void)kind;
    return p == 0 && frames > 0;
}
void G64ChaosMoveScale(int speed, int jump, int ball) {
    (void)speed;
    (void)jump;
    (void)ball;
}
void G64ChaosNoHurt(int on) {
    (void)on;
}
void G64ChaosCheat(int num, int on) {
    (void)num;
    (void)on;
}
void G64ChaosInput(int kind) {
    (void)kind;
}
int G64ChaosRedLight(void) {
    return 0;
}
void G64ChaosSetView(int kind, unsigned rgb) {
    (void)kind;
    (void)rgb;
}
void G64ChaosClear(void) {}
/* The custom options' texts (g64custom.c): none here. */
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
void G64RulesPauseRow(int row, int on) {
    (void)row;
    (void)on;
}
void G64SetFirstPerson(int mode) {
    (void)mode;
}
int G64IsBot(int player) {
    return player & 1;
}
int G64BotPress(int player, int buttons, int x, int y) {
    (void)buttons, (void)x, (void)y;
    return player & 1;
}
int G64BotWalk(int player, float x, float z, int buttons) {
    (void)x, (void)z, (void)buttons;
    return player & 1;
}
int G64BotAim(int player, int yaw, int pitch) {
    (void)yaw, (void)pitch;
    return player & 1;
}
int G64Look(int player, float *yaw, float *pitch) {
    /* Half of the players have a view direction. */
    if (player & 1)
        return 0;
    *yaw = (float)player * 0.4f - 3.0f;
    *pitch = (float)player * 0.1f - 0.7f;
    return 1;
}
/* Non-stop's clock (g64nonstop.c): 0, and no stop. */
unsigned int G64NonStopClock(void) {
    return 0;
}
int G64NonStopStopClock(unsigned int *out) {
    (void)out;
    return 0;
}
int G64NonStopStopPlayer(void) {
    return -1;
}
void G64SetBallForms(int mask) {
    (void)mask;
}
void G64SetPowerBall(int on) {
    (void)on;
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

/* The hide-and-seek calls (weemitt's g64hide.c): the stand-in keeps what they set. The level has two props, "garib"
   and "crate". Player 0 holds A (0x8000). The session's seed is 1234. */
static unsigned hideFrozen, hideBlind;
static int hideNames, hideWatch[16], hideDisguise[16];
static char hideBoard[8][41];
void G64HideFreeze(int p, int on) {
    hideFrozen = on ? hideFrozen | 1u << p : hideFrozen & ~(1u << p);
}
void G64HideBlind(int p, int on) {
    hideBlind = on ? hideBlind | 1u << p : hideBlind & ~(1u << p);
}
void G64RulesTips(int on) {
    (void)on;
}
void G64RulesRequestLevel(int level) {
    if (level < 0 || level > 39) {
        abort();
    }
}
/* A place from a script is a number that a level can hold. */
static void place_ok(float x, float y, float z) {
    if (!(x >= -100000.0f && x <= 100000.0f && y >= -100000.0f && y <= 100000.0f && z >= -100000.0f &&
          z <= 100000.0f)) {
        abort();
    }
}
int G64RulesEffect(int kind, float x, float y, float z) {
    if (kind < 0 || kind >= 6) {
        abort();
    }
    place_ok(x, y, z);
    return kind & 1;
}
void G64RulesSound(int p, int kind) {
    if (p < -1 || p > 15 || kind < 0 || kind >= 10) {
        abort();
    }
}
struct Vec3;
static int clearWork;
int G64HunterClear(const struct Vec3 *a, const struct Vec3 *b) {
    const float *from = (const float *)a, *to = (const float *)b;
    place_ok(from[0], from[1], from[2]);
    place_ok(to[0], to[1], to[2]);
    clearWork = to[0] > 1000.0f ? 1000000 : 100;
    return from[0] < to[0];
}
int G64HunterClearWork(void) {
    return clearWork;
}
void G64HideName(int p, int on) {
    (void)on;
    if (p < 0 || p > 15) {
        abort();
    }
}
int G64ScriptMovePickup(int k, float x, float y, float z) {
    place_ok(x, y, z);
    return k == 0;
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
    *x = *y = 0;
    return p == 0;
}
void G64RulesCameraSet(int p, int on, float x, float y, float z, float ax, float ay, float az) {
    (void)p, (void)on, (void)x, (void)y, (void)z, (void)ax, (void)ay, (void)az;
}
int G64RulesTurn(int p, float angle) {
    (void)angle;
    return p == 0;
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
    return 1234;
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

int G64Level(void) {
    return 7;
}

void port_log(const char *fmt, ...) {
    (void)fmt;
}

void port_dma(void *dst, unsigned int devAddr, unsigned int size) {
    (void)devAddr;
    memset(dst, 0, size);
}

/* Glod's calls (weemitt's g64pod.c): the stand-ins read what the sandbox passes, and the phase follows game.pod. */
static int podOn;
static float podSum;
void G64SetPod(int on, int laps) {
    podOn = on;
    (void)laps;
}
void G64SetPodBots(int bots, int skill) {
    (void)bots;
    (void)skill;
}
static void pod_read(const float *v, int count) {
    int k;
    for (k = 0; k < count; k++)
        podSum += v[k];
}
void G64SetPodLine(const float *pts, int count, int loop) {
    pod_read(pts, count * 4);
    (void)loop;
}
void G64SetPodDecks(const float *d, int count) {
    pod_read(d, count * 7);
}

void G64SetPodRoad(int on) {
    (void)on;
}
void G64SetPodCuts(const float *v, int count) {
    pod_read(v, count * 3);
}
void G64SetPodPick(int seconds, unsigned int open) {
    podSum += (float)seconds + (float)open;
}
int G64PodLastPick(int player, int racer) {
    podSum += (float)player + (float)racer;
    return racer;
}
void G64SetPodRacer(int player, int racer, const int *bonus) {
    podSum += (float)player + (float)racer + (float)bonus[0] + (float)bonus[6];
}
void G64SetPodMode(int mode) {
    podSum += (float)mode;
}
void G64SetPodParts(int cap) {
    podSum += (float)cap;
}
void G64SetPodAuto(int seconds) {
    podSum += (float)seconds;
}
int G64PodNextDue(void) {
    return podOn != 0;
}
void G64PodRequestNext(int level) {
    podSum += (float)level;
}
void G64SetPodCheats(unsigned int bits) {
    podSum += (float)bits;
}
void G64SetPodMirror(int on) {
    podSum += (float)on;
}
void G64SetPodBag(int on) {
    podSum += (float)on * 2.0f;
}
int G64PodPhase(void) {
    return podOn ? 3 : 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    place[0] = place[1] = place[2] = 0;
    frames = 0;
    if (size == 0 || memchr(data, 0, size) != NULL) {
        return 0;
    }
    /* A text with a line of "--next" in it is two scripts of one game, as two packs of a session give. */
    {
        const char *cut = NULL, *p;
        for (p = (const char *)data; p + 7 <= (const char *)data + size; p++) {
            if (memcmp(p, "\n--next", 7) == 0) {
                cut = p + 1;
                break;
            }
        }
        if (cut != NULL) {
            const char *sources[2] = {(const char *)data, cut};
            unsigned int sizes[2] = {(unsigned int)(cut - (const char *)data),
                                     (unsigned int)((const char *)data + size - cut)};
            G64LuaLoadList(sources, sizes, 2);
        } else {
            G64LuaLoad((const char *)data, (unsigned int)size);
        }
    }
    for (frames = 0; frames < 3; frames++) {
        G64LuaFrame();
        G64LuaEvent(1 + frames % 2, frames % 2);
        G64LuaSetSession(48 + frames, (unsigned int)frames);
        G64LuaBefore("before_hurt", 0, 1, 2);
    }
    G64LuaHash();
    G64LuaReset();
    return 0;
}
