/* The online mode of the window program (netplay.h). */
#include "netplay.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
static uint32_t now_ms(void) { return (uint32_t)GetTickCount(); }
#else
#include <time.h>
static void sleep_ms(int ms) {
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
}
static uint32_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
#endif

#include "../net/udp.h"
#include "../rollback/engine_game.h"
#include "../rollback/rollback.h"
#include "../session/session.h"
#include "bankranges.h"
#include "bossfree.h"
#include "canvas.h"
#include "nonstop.h"
#include "flyover.h"
#include "cheats.h"
#include "scale.h"
#include "freecam.h"
#include "podwatch.h"
#include "firstperson.h"
#include "nametext.h"
#include "vrview.h"
#include "instances.h"
#include "pack.h"
#include "packdir.h"
#include "packrom.h"
#include "soloslots.h"
#include "sound.h"
#include "soundout.h"
#include "crowdsound.h"
#include "slotsound.h"
#include "pausestyle.h"
#include "pausedeluxe.h"
#include "pausemenu.h"
#include "practice.h"
#include "practicefile.h"
#include "prmenu.h"
#include "prbind.h"
#include "prtools.h"
#include "../rollback/push.h"
#include "../../weemitt/src/game/g64practice.h"
#include "../../weemitt/src/game/g64prview.h"
#include "../../weemitt/src/game/g64customdef.h"
#include "../../weemitt/src/port/g64hud.h"
#include "../../weemitt/src/port/u8file.h"
#include "../../weemitt/src/port/soundtable.h"
#include "../../weemitt/src/port/g64settings.h"

/* weemitt's src/port/frame.h: the player's ROM. */
extern unsigned char *port_rom;
extern unsigned int port_rom_size;

/* weemitt's src/game/g64players.c and src/port/frame.c. */
int G64PlayerPosition(int p, float *x, float *y, float *z);
void G64SwapPlayer(int p);
void G64TipView(int p);
const char *G64LuaShown(int player);
const char *G64LuaBallText(int player);
int G64BallPosition(int p, float *x, float *y, float *z);
unsigned G64LuaStops(void);
const char *G64LuaStopLine(void);
int G64LuaCompile(const char *source, unsigned int size, char *err, unsigned int errSize);
int G64LevelUnplayable(void);
/* The pause menu, a script's line and the chat's newest lines, drawn by the game in its own style (weemitt's
   g64players.c). */
void G64MenuView(const char *const *items, int count, int selected);
void G64MenuListView(const char *title, const char *const *items, int count, int selected, unsigned gray);
void G64PaneView(const char *title, const char *const *labels, const char *const *values, int count, int selected,
                 unsigned gray, unsigned arrows, int ramp, int more, int blink);
int G64PlayerGates(int player, int *gates, int max, int *current);
int G64PaneHeight(int count);
int G64PaneWidth(int values);
int G64FontDropped(int reset);
unsigned int port_hash_ram(void);
void G64LineView(const char *text, int top);
void G64ChatView(const char *const *lines, int count);
void G64CannonView(int p);
int G64ViewCamera(float pos[3], float target[3]);
void G64SetViewCamera(const float pos[3]);
/* The first-person view (firstperson.h, weemitt's g64camera.c and g64mods.c). */
int G64FirstPerson(void);
int G64LookWanted(void);
int G64BotAimed(int player, unsigned short *yaw, unsigned short *pitch);
int G64FirstPersonGlove(float pos[3], float *standY, float *facing, int *onBall, int *reversed);
int G64FirstPersonPose(float m[4][4]);
void G64SetFirstPersonView(const float eye[3], const float look[3], const float up[3]);
int G64PodView(int player, float eye[3], float look[3]);
void G64PodLens(int player);
void G64PodHudView(int player);
int G64PodRaceClock(void);
int G64PodPose(int player, float *pose);
void G64PodGhostView(const float *pose, int racer);
int G64PodRunning(void);
int G64PodMirror(void);
int G64ChaosMirror(void);
void G64ChaosView(void);
int G64PodSound(int player, int out[13]);
int G64PodOver(void);
int G64PodWatching(int player);
int G64PodWatchRace(g64_podwatch_race *out);
int G64PodRoadPoint(int k, float out[4]);
void G64PodWatchSet(int pod, int fov);
int G64PodSight(const float eye[3], const float at[3]);
int G64PodResult(int k, netplay_pod_record *out);
/* VR (vrview.h, weemitt's g64camera.c). */
int G64SetVRView(int fov);
int G64VRSky(float *perRad, float *period);
int port_game_retraces(void);
int G64PortalShut(int player);
int G64PlayerHoldsBall(int player);
int G64PlayerThroughExit(int player);
unsigned int G64LuaSessionValue(int key);
int G64PlayerInLevel(int player);
int G64PlayerCameraZoom(int player, int *step, int order[3]);
void G64NudgePlayer(int p, float dx, float dy, float dz);
int port_game_draw_view(void *tasks, int max);
/* Hide-and-seek game modes (weemitt's g64hide.c): names hidden, a black screen, a watcher's view, the score board. The
   game's state holds them; this machine reads them from the game it draws (hideNames below). */
int G64HideNamesHidden(void);
int G64HideNameHidden(int player);
int G64HideWatching(int player);
void G64HideRaiseView(int player);
const char *G64HideBoardLine(int line);
void G64HideView(int player);
void G64HideBoardView(const char *const *lines, int count);
void G64NonStopView(const char *const *names);
int G64NonStopDoorView(const char *const *levelNames, int count);
void G64NonStopCounts(void);
int G64NonStopPortraits(float (*pos)[3], int *level, int max);
int G64NonStopPortraitSeen(const float pos[3], float *depth);
int G64NonStopPortraitShow(int i, unsigned int image);
void G64SetViewCameraAt(const float pos[3], const float target[3]);
/* weemitt's insets (src/gfx/gfx.h): a picture drawn into a texture, which a display list names by the address
   GFX_INSET_IMAGE(slot). */
int gfx_inset_draw(int slot, const void *tasks, int count, int w, int h, float wide);
void gfx_insets_free(void);
void gfx_inset_alias(const unsigned int *addr, const int *slot, int count);
/* The Archipelago mode's wayroom portraits (weemitt's g64ap.c). */
int G64ApPortraits(float (*pos)[3], int *level, unsigned int *image, int max);
int G64ApLevelBit(int level);
void port_game_boot(void);
int port_game_frame_count(void);
#define INSET_IMAGE(slot) (0xF0000000u + ((unsigned int)(slot) << 16))
void G64ArenaSetHud(int style);
void G64HudName(const char *name);
int G64HoopsEvent(int *player, int *team, int *value, int *frame);
int G64HoopsRunning(void);
unsigned G64RulesPauseHidden(void);
void G64PaneOver(int on);
int G64HoopsPhase(void);
int G64HoopsScore(int team);
static int hideNames;
/* weemitt's log (src/port/log.c): the online program has no console on Windows, so its lines go to a file too. */
void plog_printf(const char *fmt, ...);
typedef struct {
    int level, frame, player, type;
} G64TestExit;
#define TEST_EXITS 8 /* weemitt's G64_TEST_EXITS */
extern G64TestExit g64TestExits[TEST_EXITS];

/* The game starts at the first hub level. Levels 0 to HUB_LAST are the hub's stages. */
#define START_LEVEL 0
#define HUB_LAST 7
/* The host confirms a frame this many frames after its own clock: 5 frames are 250 ms. */
#define DEADLINE 5
/* A client keeps 32 savestates and predicts at most that far. */
#define WINDOW 32
/* How long a joiner waits for a place in the room. A joiner in the room waits for the start as long as the host
   answers, and a host waits for its players as long as it's on the page. */
#define CONNECT_TIMEOUT_MS (10 * 60 * 1000)

static net_socket *sock;
static g64_session *session;
static int active, failed, me, players;
/* The instances (instances.c): the host's part on the host, and every machine's own player. */
static g64_ihost *ihost;
/* The pack's options: the values for the next game this machine hosts (netplay_set_pack_options), and during it,
   the options that each of its scripts declares and their values. */
static int optionValues[G64_PACK_OPTIONS];
static unsigned optionsSet;
static g64_pack_option sessionOptions[G64_SCRIPTS_MAX][G64_PACK_OPTIONS];
static int sessionValues[G64_SCRIPTS_MAX][G64_PACK_OPTIONS];

/* Glod's races from its own pages. podCup: a race of the tournament, whose track, rules and options stay as they are.
   podChanged: the player changed an option, a cheat, the scale or the level since the game started. */
static int podCup, podChanged;
void netplay_set_pod_cup(int on) { podCup = on != 0; }
int netplay_pod_changed(void) { return podChanged; }

void netplay_set_pack_options(const int values[16], unsigned set) {
    int n;
    for (n = 0; n < G64_PACK_OPTIONS; n++)
        optionValues[n] = values[n];
    optionsSet = set;
}

const g64_pack_option *netplay_options(int script) {
    int n;
    if (!ihost || script < 0 || script >= G64_SCRIPTS_MAX)
        return NULL;
    for (n = 0; n < G64_PACK_OPTIONS; n++)
        if (sessionOptions[script][n].set)
            return sessionOptions[script];
    return NULL;
}

int netplay_has_options(void) {
    int s;
    if (podCup)
        return 0;
    for (s = 0; s < G64_SCRIPTS_MAX; s++)
        if (netplay_options(s))
            return 1;
    return 0;
}

int netplay_option(int script, int n) {
    return script >= 0 && script < G64_SCRIPTS_MAX && n >= 0 && n < G64_PACK_OPTIONS ? sessionValues[script][n] : 0;
}

static void keep_option(int script, int n);

void netplay_set_option(int script, int n, int value) {
    const g64_pack_option *o = netplay_options(script);
    if (!o || n < 0 || n >= G64_PACK_OPTIONS || !o[n].set)
        return;
    podChanged = 1;
    sessionValues[script][n] = g64_pack_option_clamp(&o[n], value);
    keep_option(script, n);
    g64_ihost_set_script_option(ihost, script, n, sessionValues[script][n]);
    if (script == 0)
        plog_printf("g64coopdx: option %s is %d", o[n].label, sessionValues[script][n]);
    else
        plog_printf("g64coopdx: option %s of \"%s\" is %d", o[n].label, netplay_script_name(script),
                    sessionValues[script][n]);
}

/* As the host's game starts: the options that script number script declares, with the values set for them. A joiner's
   game starts without them, so every game gets each value as a change, a few frames later. */
static void session_options(int script, const char *source, size_t size, const int *values, unsigned set) {
    int n;
    if (script >= G64_SCRIPTS_MAX)
        return;
    g64_pack_options(source, size, sessionOptions[script]);
    for (n = 0; n < G64_PACK_OPTIONS; n++) {
        sessionValues[script][n] = sessionOptions[script][n].def;
        if (set >> n & 1)
            netplay_set_option(script, n, values[n]);
    }
}
static g64_iclient *iclient;

/* The custom options during a game: the pause menu's Custom and the Esc menu's Custom window. The host changes them
   (g64_ihost_set_custom); every machine shows the values its own game has, read before the view. */
int G64CustomGet(int i);
static short customShown[G64C_COUNT];

int netplay_custom_shows(void) { return (ihost || iclient) && !netplay_editor() && !podCup; }
int netplay_custom_may_change(void) { return ihost != NULL && !netplay_editor(); }
/* The custom options that the Non-stop pack has an option of the same name for, as for the balls: the pack's counts, and
   the custom option does nothing. The CUSTOM page leaves them out too (g64custompage.h, custom_pack_has). */
static unsigned char customByPack[G64C_COUNT];
/* CHRISTMAS is SETTINGS' toggle alone. */
int netplay_custom_has(int i) { return i >= 0 && i < G64C_COUNT && i != G64C_CHRISTMAS && !customByPack[i]; }
int netplay_custom_value(int i) {
    short now[G64C_COUNT];
    if (i < 0 || i >= G64C_COUNT)
        return 0;
    /* The host's choice shows at once; the game has it a few frames later. */
    if (ihost) {
        g64_ihost_custom(ihost, now);
        return now[i];
    }
    return customShown[i];
}
void netplay_set_custom_value(int i, int value) {
    short now[G64C_COUNT];
    char text[40];
    if (!netplay_custom_may_change() || i < 0 || i >= G64C_COUNT)
        return;
    g64_ihost_custom(ihost, now);
    value = g64_custom_clamp(i, value);
    if (now[i] == value)
        return;
    podChanged = 1;
    now[i] = (short)value;
    g64_ihost_set_custom(ihost, now);
    g64_custom_text(i, value, text, sizeof text);
    plog_printf("g64coopdx: custom option %s is %s", g64CustomDefs[i].label, text);
}

static void *boot; /* the state right after power-on: every level is built from it */
static char status[160];
/* The local player's view: it's drawn from the local game with that player swapped into the globals, from a saved
 * state that is loaded again at the next frame. */
static Engine *engine;
/* The Debug menu's Bots (netplay_set_bots): the computer plays every player of a session on this machine alone.
   botMask has a bit for each of them. The players after the first are players of this program's own, as the host's
   own player is: botClient holds them. */
static int botWanted;
static unsigned botMask;
static g64_iclient *botClient[G64_SESSION_MAX_PLAYERS];
static int botId[G64_SESSION_MAX_PLAYERS];

void netplay_set_bots(int count) {
    botWanted = count < 0 ? 0 : count > G64_SESSION_MAX_PLAYERS ? G64_SESSION_MAX_PLAYERS : count;
}

static void *viewState;
static int viewPending;
static uint32_t lastPrinted;
static int dropped[G64_SESSION_MAX_PLAYERS];

int netplay_active(void) { return active; }
int netplay_failed(void) { return failed; }
/* The status after a failure starts with the program's name and a colon (netplay_frame). */
const char *netplay_failure(void) { return failed && !strncmp(status, "g64coopdx: ", 11) ? status + 11 : status; }

/* Connecting, step by step (netplay_start, then netplay_poll until it isn't 0). */
enum { C_IDLE, C_RELAY, C_SESSION, C_STARTED, C_FAILED };
static int cstate = C_IDLE;
static int chost; /* this machine hosts */
/* Back to the lobby (netplay_lobby): inLobby is 1 while the session waits in the waiting room after a game, and
   lobbySession is 1 once this session has been back to the lobby. gameNumber is the session's game number that the
   running game began with (g64_session_game). */
static int inLobby, lobbySession, gameNumber;
/* netplay_set_wait_start: the host's session holds the start of a full room until netplay_start_now. */
static int waitStart;
/* Back to the lobby during a game: the host chose it (pauseLobby), or on a joiner the host's lobby message came
   (lobbyCame). */
static int pauseLobby, lobbyCame;
static char cerror[320], cstatus[160];
static uint32_t cstart, romHash;
static int cwanted, cdeadline, chostPort, cjoined;
static char croom[NET_ROOM_CODE + 1], crelay[256], cjoin[256];
static int clevel;

/* Measured right after the frame reads the network (netplay_frame): a frame of this machine's own that took long
   doesn't count as the host's silence. */
static int hostSilent;
int netplay_host_silent(void) { return active && !failed && hostSilent; }
static void watch_host(void) {
    int now = !chost && session && iclient && !pauseLobby && g64_session_host_silent(session, now_ms()) >= 1500u;
    if (now != hostSilent)
        plog_printf("g64coopdx: the host is %s", now ? "silent" : "heard again");
    hostSilent = now;
}

static int fail_connect(const char *why) {
    snprintf(cerror, sizeof cerror, "%s", why);
    cstate = C_FAILED;
    return -1;
}

/* The host's options for the session (session.h, G64_FLAG_), set before it hosts. */
static int hostFlags;
/* The level editor's game (netplay_start_editor): its flags (G64_FLAG_EDIT, and G64_FLAG_CANVAS for the canvas), and
   1 while the session has no socket yet. The relay that its invite opens a room on, and how the invite goes: 0 not
   asked, 1 waiting for the relay, 2 open, -1 failed. */
static int editorFlags, localOnly, inviteState;
/* Non-stop online: a move to another instance waits for the host's answer. A white flash covers it on this machine:
   it fades in from the frame this machine's game shows a player gone through the exit (flashGone), stays while
   the move waits, then fades out over about ten frames (g64_nonstop_flash_step). flashLevel is the level of the last
   frame (-2: none). */
static int nonstopFlash, flashAlpha, flashLevel = -2, flashGone;

static void flash_frame(void) {
    int level, moving, cover;
    if (!nonstopFlash || !iclient) {
        flashAlpha = 0;
        return;
    }
    level = g64_iclient_level(iclient);
    moving = g64_iclient_moving(iclient);
    cover = moving || flashGone || (flashLevel != -2 && level != flashLevel);
    if (cover && flashAlpha == 0)
        plog_printf("g64coopdx: Non-stop's flash at frame %u, level %d%s", (unsigned)g64_iclient_frame(iclient), level,
                    flashGone ? ", the player gone through the exit" : "");
    flashAlpha = g64_nonstop_flash_step(flashAlpha, cover);
    flashLevel = level;
}

int netplay_flash(void) { return active && !failed ? flashAlpha : 0; }
static char inviteRelay[256];
/* The player's own pack before EDIT PACK chose another, which comes back at the game's end. */
static char editorOwnPack[1024];
static int editorPackChanged;
/* The session's pack, as the host made the session: it may stay on this machine (host_offer_pack). */
static int sessionPack;
/* Singleplayer's tools (netplay_start_single): the mode (NETPLAY_SINGLE_), the save file the session started from
   (-1 for none), and that file's progress, which is the session's at its start. singlePractice: the game was started
   from PRACTICE and has the practice tools. */
static int singleMode, singlePractice, singleSlot = -1;
static g64_progress singleProgress;
/* 1 for a game of netplay_start_single that plays without the add-ons, and for the next one (netplay_set_no_addons). */
static int singleBare, singleBareNext;

void netplay_set_normal_ball(int on) { hostFlags = on ? hostFlags | G64_FLAG_NORMAL_BALL : hostFlags & ~G64_FLAG_NORMAL_BALL; }

int netplay_normal_ball(void) { return session && (g64_session_flags(session) & G64_FLAG_NORMAL_BALL) != 0; }

void netplay_set_any_ball(int on) { hostFlags = on ? hostFlags | G64_FLAG_ANY_BALL : hostFlags & ~G64_FLAG_ANY_BALL; }

/* The custom options for the next start only (netplay_set_custom). Each start takes them (custom_take); every other
   start, and a joiner's, has the defaults on its own side and the host's from the session. */
static short customArmed[G64C_COUNT];
static int customArm, customUse;

void netplay_set_custom(const short *values) {
    int i;
    customArm = values != NULL;
    for (i = 0; i < G64C_COUNT; i++)
        customArmed[i] = (short)(values ? g64_custom_clamp(i, values[i]) : g64CustomDefs[i].def);
}

static void custom_take(void) {
    customUse = customArm;
    customArm = 0;
}

/* SETTINGS' CHRISTMAS (netplay_set_christmas), and a start's custom options with it: the armed ones or the defaults. */
static int christmas;
void netplay_set_christmas(int on) { christmas = on != 0; }
static const short *custom_with_christmas(const short *values) {
    static short v[G64_SESSION_CUSTOM];
    int i;
    memset(v, 0, sizeof v);
    for (i = 0; i < G64C_COUNT; i++)
        v[i] = (short)(values ? g64_custom_clamp(i, values[i]) : g64CustomDefs[i].def);
    v[G64C_CHRISTMAS] = (short)christmas;
    return v;
}

void G64CustomSet(const short *values);

/* The level pack for the session (pack.h), the ROM this program was started with, and the buffer that holds that
   ROM with the pack's level file after it, which the game reads from once the session has begun. */
static g64_pack pack = {.level = -1, .start = -1};

static void custom_by_pack(void) {
    g64_pack_option o[G64_PACK_OPTIONS];
    int i, k;
    memset(customByPack, 0, sizeof customByPack);
    if (!pack.manifest || !pack.nonstop || !pack.script)
        return;
    g64_pack_options((const char *)pack.script, pack.scriptSize, o);
    for (i = 0; i < G64C_COUNT; i++)
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (o[k].set && strcmp(o[k].label, g64CustomDefs[i].label) == 0)
                customByPack[i] = 1;
}
static const uint8_t *baseRom;
static size_t baseRomSize;
static uint8_t *packRom;
/* On the host: the pack's four files one after another, as joiners download them (g64_pack_blob). */
static uint8_t *packBlob;
/* The folder that keeps downloaded packs, and what this joiner does with the host's offer: PACK_ASK waits for the
   player's answer (netplay_pack_answer), PACK_YES takes every offer (the --accept-pack option), PACK_NO refuses. */
static char packCache[900];
enum { PACK_NO, PACK_ASK, PACK_YES };
static int packPolicy = PACK_NO;
/* The offer that waits for the player's answer: 1 while it waits, and whether this machine has kept that pack. */
static int packAsking, packKept;
/* On a joiner: the session's count of offers that the question above is about (g64_session_pack_serial). */
static unsigned offerSeen;
/* The count of offers that this program asked its player about, in every session. */
static unsigned packQuestions;
unsigned netplay_pack_serial(void) { return packQuestions; }
/* The add-ons: packs of scripts alone that play with the level pack, in their order (netplay_set_addons). The
   session's list of packs is the level pack, then the add-ons (session_list). A session with add-ons and no level
   pack takes the first add-on as its pack (list_begin). On a joiner that took the host's list, the add-ons are the
   host's (addonsTaken), and the player's own come back after the game. */
#define ADDONS_MAX (G64_PACK_LIST_MAX - 1)
static g64_pack addons[ADDONS_MAX];
static int addonCount, addonsTaken;
static char addonDirs[ADDONS_MAX][1024];
static int addonDirCount;
/* On the host: each add-on's four files one after another, as joiners download them. */
static uint8_t *addonBlob[ADDONS_MAX];
/* The values of the add-ons' options for the next game this machine hosts (netplay_set_addon_options). */
static int addonOptionValues[ADDONS_MAX][G64_PACK_OPTIONS];
static unsigned addonOptionsSet[ADDONS_MAX];
/* 1 while the first add-on is the session's pack: the pack's options are then the first add-on's, and those of
   addons[i] are add-on i + 1's. */
static int addonFirst;
/* On a joiner: the packs of the host's offer that this machine has kept from an earlier download or has itself,
   bit i of keptMask for the list's pack i, and the packs it lacks. */
static g64_pack keptList[G64_PACK_LIST_MAX];
static unsigned keptMask, wantMask;
/* What the check of a pack's models.bin asks the game: the retail bank numbers its bank switch has. The rules that
   need the ROM's index run before the game is built (check_pack_ids_and_models). */
static const g64_pack_banks gameBanks = {.exists = g64_rombanks_game_range};

void netplay_set_pack_cache(const char *dir) { snprintf(packCache, sizeof packCache, "%s", dir ? dir : ""); }
void netplay_set_pack_policy(int ask, int yes) { packPolicy = yes ? PACK_YES : ask ? PACK_ASK : PACK_NO; }
int netplay_pack_asking(void) { return packAsking; }
int netplay_pack_kept(void) { return packKept; }
/* The host's offer: the names of its packs, a comma between two, and of the packs this machine lacks, their bytes,
   whether one has a script, and the bytes of their models. While nothing is wanted yet, every pack counts. */
const char *netplay_offer_name(void) {
    static char names[G64_PACK_LIST_MAX * (G64_PACK_NAME + 2) + 1];
    const g64_pack_list *l;
    size_t at = 0;
    int i;
    names[0] = 0;
    if (!session)
        return names;
    l = g64_session_pack_list(session);
    for (i = 0; i < l->count; i++)
        at += (size_t)snprintf(names + at, sizeof names - at, "%s%s", i ? ", " : "", l->packs[i].name);
    return names;
}
int netplay_offer_count(void) { return session ? g64_session_pack_list(session)->count : 0; }
static unsigned offer_wanted(const g64_pack_list *l) { return wantMask ? wantMask : (1u << l->count) - 1u; }
size_t netplay_offer_size(void) {
    const g64_pack_list *l;
    size_t total = 0;
    int i;
    if (!session)
        return 0;
    l = g64_session_pack_list(session);
    for (i = 0; i < l->count; i++)
        if (offer_wanted(l) >> i & 1)
            total += l->packs[i].manifestSize + l->packs[i].levSize + l->packs[i].scriptSize + l->packs[i].modelsSize;
    return total;
}
int netplay_offer_script(void) {
    const g64_pack_list *l;
    int i, any = 0;
    if (!session)
        return 0;
    l = g64_session_pack_list(session);
    for (i = 0; i < l->count; i++)
        any |= (offer_wanted(l) >> i & 1) && l->packs[i].scriptSize > 0;
    return any;
}
size_t netplay_offer_models(void) {
    const g64_pack_list *l;
    size_t total = 0;
    int i;
    if (!session)
        return 0;
    l = g64_session_pack_list(session);
    for (i = 0; i < l->count; i++)
        if (offer_wanted(l) >> i & 1)
            total += l->packs[i].modelsSize;
    return total;
}

/* The session's copy of the limit on models.bin must be the pack's. */
typedef char models_limit_matches[G64_PACK_MODELS_LIMIT == G64_PACK_MODELS_MAX ? 1 : -1];

/* The folder of the player's own pack (netplay_set_pack), and 1 when the session's pack is no longer that one: a
   joiner took the host's pack, or dropped its own for a host without one. The next session starts with the player's
   own pack again. */
static char ownPackDir[1024];
static int packTaken;

/* Loads the player's own pack from ownPackDir. Its level file must pass the check of its structure, as a download
 * must: the game's parser trusts the file, and a file that fails the check can crash the game. A folder may come
 * from another player too. */
static int load_pack_dir(const char *dir, g64_pack *p, char *err, size_t errSize) {
    const char *why;
    if (g64_pack_load(dir, &gameBanks, p, err, errSize) != 0)
        return -1;
    /* A pack of a script alone has no level file. */
    why = p->lev ? g64_pack_check_strict(p, NULL) : NULL;
    if (why) {
        snprintf(err, errSize, "the pack's level file doesn't pass the check (%s)", why);
        g64_pack_free(p);
        return -1;
    }
    return 0;
}

static int load_own_pack(char *err, size_t errSize) { return load_pack_dir(ownPackDir, &pack, err, errSize); }

int netplay_set_pack(const char *dir, char *err, size_t errSize) {
    g64_pack_free(&pack);
    packTaken = 0;
    ownPackDir[0] = 0;
    if (!dir || !dir[0])
        return 0;
    if (strlen(dir) >= sizeof ownPackDir) {
        snprintf(err, errSize, "the level pack's path is too long");
        return -1;
    }
    snprintf(ownPackDir, sizeof ownPackDir, "%s", dir);
    return load_own_pack(err, errSize);
}

static void free_addons(void) {
    int i;
    for (i = 0; i < addonCount; i++)
        g64_pack_free(&addons[i]);
    addonCount = 0;
}

static void free_kept(void) {
    int i;
    for (i = 0; i < G64_PACK_LIST_MAX; i++)
        g64_pack_free(&keptList[i]);
    keptMask = wantMask = 0;
}

/* The add-ons that play: none in the level editor's games, in a save file's levels, and in a game that asked for none
   (netplay_set_no_addons). */
static int addons_playing(void) {
    if (editorFlags || singleBare || singleMode == NETPLAY_SINGLE_LEVELS || singleMode == NETPLAY_SINGLE_CHEATS)
        return 0;
    return addonCount;
}

/* The session's packs in their order: the level pack, then the add-ons. Returns how many. */
static int session_list(const g64_pack **out) {
    int n = 0, i;
    if (pack.manifest)
        out[n++] = &pack;
    for (i = 0; i < addons_playing() && n < G64_PACK_LIST_MAX; i++)
        out[n++] = &addons[i];
    return n;
}

static void session_list_id(uint8_t id[G64_PACK_ID]) {
    const g64_pack *l[G64_PACK_LIST_MAX];
    uint8_t ids[G64_PACK_LIST_MAX][G64_PACK_ID];
    int n = session_list(l), i;
    for (i = 0; i < n; i++)
        memcpy(ids[i], l[i]->id, G64_PACK_ID);
    g64_pack_list_id((const uint8_t(*)[G64_PACK_ID])ids, n, id);
}

/* What is wrong with the session's list (g64_pack_list_conflict), or NULL. */
static const char *list_conflict(void) {
    const g64_pack *l[G64_PACK_LIST_MAX];
    return g64_pack_list_conflict(l, session_list(l));
}

/* Loads the player's own add-ons from addonDirs. Each must be a pack of a script alone. */
static int load_addons(char *err, size_t errSize) {
    int i;
    free_addons();
    for (i = 0; i < addonDirCount; i++) {
        char perr[200];
        if (g64_pack_load(addonDirs[i], &gameBanks, &addons[addonCount], perr, sizeof perr) != 0) {
            snprintf(err, errSize, "the add-on %s: %s", addonDirs[i], perr);
            free_addons();
            return -1;
        }
        addonCount++;
        if (addons[addonCount - 1].lev) {
            snprintf(err, errSize, "the add-on \"%s\" has a level: an add-on is a pack of a script alone",
                     addons[addonCount - 1].name);
            free_addons();
            return -1;
        }
    }
    return 0;
}

int netplay_set_addons(const char *const *dirs, int n, char *err, size_t errSize) {
    const g64_pack *l[G64_PACK_LIST_MAX];
    const char *why;
    int i, k = 0;
    free_addons();
    addonsTaken = 0;
    addonDirCount = 0;
    memset(addonOptionsSet, 0, sizeof addonOptionsSet);
    if (n > ADDONS_MAX) {
        snprintf(err, errSize, "a session plays at most %d add-ons", ADDONS_MAX);
        return -1;
    }
    for (i = 0; i < n; i++) {
        if (!dirs[i] || !dirs[i][0])
            continue;
        if (strlen(dirs[i]) >= sizeof addonDirs[0]) {
            snprintf(err, errSize, "an add-on's path is too long");
            addonDirCount = 0;
            return -1;
        }
        snprintf(addonDirs[addonDirCount++], sizeof addonDirs[0], "%s", dirs[i]);
    }
    if (load_addons(err, errSize) != 0) {
        addonDirCount = 0;
        return -1;
    }
    /* The whole list must play together, also after a game that played without the add-ons. Each start looks again
       (make_session). */
    if (pack.manifest)
        l[k++] = &pack;
    for (i = 0; i < addonCount; i++)
        l[k++] = &addons[i];
    why = g64_pack_list_conflict(l, k);
    if (why) {
        snprintf(err, errSize, "the packs can't play together: %s", why);
        free_addons();
        addonDirCount = 0;
        return -1;
    }
    return 0;
}

void netplay_set_no_addons(void) { singleBareNext = 1; }

int netplay_addon_count(void) { return addonCount; }
const char *netplay_addon_name(int i) { return i >= 0 && i < addonCount ? addons[i].name : ""; }

void netplay_set_addon_options(int i, const int values[16], unsigned set) {
    int n;
    if (i < 0 || i >= ADDONS_MAX)
        return;
    for (n = 0; n < G64_PACK_OPTIONS; n++)
        addonOptionValues[i][n] = values[n];
    addonOptionsSet[i] = set;
}

/* An option that the host changed during the game: the session's next game has the value too. The pack's script, if it
   has one, is script 0, and the add-ons' scripts come after it. */
static void keep_option(int script, int n) {
    int i = script - (pack.script != NULL) + addonFirst;
    if (i >= ADDONS_MAX)
        return;
    (i < 0 ? optionValues : addonOptionValues[i])[n] = sessionValues[script][n];
    *(i < 0 ? &optionsSet : &addonOptionsSet[i]) |= 1u << n;
}

int netplay_next_options(int addon, int values[16]) {
    if (addon >= ADDONS_MAX)
        return 0;
    memcpy(values, addon < 0 ? optionValues : addonOptionValues[addon], sizeof optionValues);
    return 1;
}

/* The bytes of packRom that the game reads (netplay_begin, reload_chat). */
static size_t packRomSize;

/* The names of the packs whose scripts the session's games run, in the scripts' order (netplay_begin). */
static char scriptNames[G64_PACK_LIST_MAX][G64_PACK_NAME + 1];
static int scriptNameCount;

int netplay_scripts(void) { return scriptNameCount; }
const char *netplay_script_name(int script) { return script >= 0 && script < scriptNameCount ? scriptNames[script] : ""; }

/* A script's stop line for the chat: the log's "script: " or "script N: " becomes the name of the pack whose script
   stopped. */
static const char *stop_line(const char *line) {
    static char out[300];
    int k = 0, n = 0;
    if (!strncmp(line, "script: ", 8)) {
        k = 1;
        n = 8;
    } else if (sscanf(line, "script %d: %n", &k, &n) != 1 || n == 0) {
        return line;
    }
    if (k < 1 || k > scriptNameCount)
        return line;
    snprintf(out, sizeof out, "%s: %s", scriptNames[k - 1], line + n);
    return out;
}

/* At a session's start: with add-ons and no level pack, the first add-on is the session's pack, on every machine.
   The player's own packs come back after the session. */
static void list_begin(void) {
    int i;
    addonFirst = 0;
    if (pack.manifest || addons_playing() == 0)
        return;
    pack = addons[0];
    for (i = 1; i < addonCount; i++)
        addons[i - 1] = addons[i];
    addonCount--;
    memset(&addons[addonCount], 0, sizeof addons[0]);
    packTaken = addonsTaken = addonFirst = 1;
}

/* The end of the session's pack: the host's copy for joiners goes, and the player's own pack comes back (after the
   canvas, after EDIT PACK chose another, or on a joiner who took the host's pack). */
static void session_pack_end(void) {
    int i;
    free(packBlob);
    packBlob = NULL;
    for (i = 0; i < ADDONS_MAX; i++) {
        free(addonBlob[i]);
        addonBlob[i] = NULL;
    }
    addonFirst = 0;
    if (editorPackChanged) {
        char why[200];
        netplay_set_pack(editorOwnPack, why, sizeof why);
        editorPackChanged = 0;
    } else if (packTaken) {
        char why[200];
        g64_pack_free(&pack);
        packTaken = 0;
        if (ownPackDir[0])
            load_own_pack(why, sizeof why);
    }
    if (addonsTaken) {
        char why[200];
        addonsTaken = 0;
        load_addons(why, sizeof why);
    }
}

int netplay_pack_local(const unsigned char *rom, unsigned long romSize) {
    /* The answer for the pack that is loaded now: the look through the ROM's 48 levels is done once. */
    static char known[sizeof ownPackDir];
    static size_t knownSize;
    static int local;
    if (!pack.lev || !rom)
        return 0;
    if (strcmp(known, ownPackDir) != 0 || knownSize != pack.levSize) {
        snprintf(known, sizeof known, "%s", ownPackDir);
        knownSize = pack.levSize;
        local = g64_pack_rom_level(&pack, rom, romSize) >= 0 || g64_pack_rom_derived(&pack, rom, romSize) >= 0;
    }
    return local;
}

const char *netplay_pack_name(void) { return pack.manifest ? pack.name : ""; }
const char *netplay_pack_dir(void) { return pack.manifest ? ownPackDir : ""; }
int netplay_pack_level(void) { return pack.lev ? pack.level : -1; }
int netplay_pack_start(void) { return pack.manifest && !pack.lev ? pack.start : -1; }
int netplay_pack_nonstop(void) { return pack.manifest && pack.nonstop; }

/* A level that the Forge saved from the canvas: its folder holds canvas.txt (forge_save). It plays a song chosen by the
   session's seed, as the canvas does. Such a pack holds game data and never leaves this machine, so no other machine
   has to know. */
#define CANVAS_MARK "canvas.txt"
static int canvas_pack(void) {
    char path[sizeof ownPackDir + 16];
    FILE *f;
    if (!pack.lev || packTaken || pack.level != G64_CANVAS_LEVEL || !ownPackDir[0])
        return 0;
    snprintf(path, sizeof path, "%s/%s", ownPackDir, CANVAS_MARK);
    f = u8_fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

void netplay_set_any_world(int on) { hostFlags = on ? hostFlags | G64_FLAG_ANY_WORLD : hostFlags & ~G64_FLAG_ANY_WORLD; }
int netplay_host_any_world(void) { return (hostFlags & G64_FLAG_ANY_WORLD) != 0; }
int netplay_any_world(void) { return session && (g64_session_flags(session) & G64_FLAG_ANY_WORLD) != 0; }
int netplay_any_ball(void) { return session && (g64_session_flags(session) & G64_FLAG_ANY_BALL) != 0; }
int netplay_editor(void) { return session && (g64_session_flags(session) & G64_FLAG_EDIT) != 0; }
int netplay_canvas(void) { return session && (g64_session_flags(session) & G64_FLAG_CANVAS) != 0; }
/* A save of the canvas plays the canvas's song: the host's flag, the same on every machine. */
static int canvas_song(void) { return session && (g64_session_flags(session) & G64_FLAG_CANVAS_SONG) != 0; }

/* This player's colors (netplay_set_colors), and weemitt's table of every player's (g64players.c). */
/* The free camera of this machine (freecam.h). */
static g64_freecam freecam = {1, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f};
/* This machine's first-person view, while a game mode turns it on (firstperson.h). */
static g64_firstperson firstPerson;
/* The direction of the last first-person view, as an input carries it, and whether a script of the game asked for it
   (game.look; weemitt's g64mods.h). The pitch is 0 while there is none to send. */
static uint16_t lookYaw, lookPitch;

/* VR (vrview.h, docs/vr.md): on, the head's latest pose and the eyes, and what the latest view was built with. */
static int vrOn;
static g64_vr_pose vrHead;
static g64_vr_eye vrEyes[2];
static g64_vr_quat vrBuilt;
static float vrGameFov = 45.0f;

void netplay_set_vr(int on, const g64_vr_pose *head, const g64_vr_eye eyes[2]) {
    vrOn = on && head != NULL && eyes != NULL;
    firstPerson.vr = vrOn;
    if (vrOn) {
        vrHead = *head;
        vrEyes[0] = eyes[0];
        vrEyes[1] = eyes[1];
    }
}

int netplay_vr_built(g64_vr_quat *build, float *gameFov) {
    *build = vrBuilt;
    *gameFov = vrGameFov;
    return vrOn;
}

static float vrSkyPerRad, vrSkyPeriod;

void netplay_vr_sky(float *perRad, float *period) {
    *perRad = vrSkyPerRad;
    *period = vrSkyPeriod;
}

void netplay_vr_turn(float radians) {
    g64_fp_turn(&firstPerson, radians);
}
/* The Forge's edit mode (below, before netplay_frame). */
static void forge_ack(void *user, const g64_forge_ack *a);
static void forge_reset(void);
static void forge_start_editing(int on);
static int forgeInstance;

void netplay_set_free_camera(int on, int invertY) {
    if (freecam.on != (on != 0))
        g64_freecam_reset(&freecam);
    freecam.on = on != 0;
    freecam.invertY = invertY != 0;
}

int netplay_free_camera_motion(int dx, int dy, int sensitivity) {
    /* In first person the mouse turns the heading and tilts the view. */
    if (firstPerson.active) {
        g64_fp_motion(&firstPerson, dx, dy, sensitivity, freecam.invertY);
        return 1;
    }
    /* While the game's camera stays (a scene, the look-around mode), the mouse turns it with the C buttons. */
    if (!freecam.on || !freecam.active)
        return 0;
    g64_freecam_motion(&freecam, dx, dy, sensitivity);
    return 1;
}

static uint32_t myGlove, myBall;
static char myName[G64_NAME_MAX + 1]; /* below, with the chat */
extern unsigned g64PlayerColor[16][2];

void netplay_set_colors(uint32_t glove, uint32_t ball) {
    myGlove = glove & 0x1FFFFFFFu;
    myBall = ball & 0x1FFFFFFFu;
    /* A model past the lists is the game's own. */
    if (((myGlove >> 25) & 0xFu) >= G64_MODELS)
        myGlove &= 0x1FFFFFFu;
    if (((myBall >> 25) & 0xFu) >= G64_MODELS)
        myBall &= 0x1FFFFFFu;
    /* During a game the change goes to the others (session.h, profile). */
    if (session && active)
        g64_session_set_profile(session, myGlove, myBall, myName);
}

void netplay_apply_colors(void) {
    int p;
    for (p = 0; p < 16; p++)
        g64PlayerColor[p][0] = g64PlayerColor[p][1] = 0;
    for (p = 0; session && p < players && p < 16; p++) {
        uint32_t g, b;
        g64_session_colors(session, p, &g, &b);
        g64PlayerColor[p][0] = g;
        g64PlayerColor[p][1] = b;
    }
}

/* The level the host starts the game in: the host's choice (netplay_set_host_level; the hub's first stage unless
   chosen), the level of netplay_set_start_level for one game (a pack's test), or G64_START_LEVEL for tests. */
static int startLevel = -1, hostLevel = START_LEVEL;
void netplay_set_start_level(int level) { startLevel = level >= 0 && level < G64_NUM_LEVELS ? level : -1; }
void netplay_set_host_level(int level) {
    hostLevel = level >= 0 && level < NETPLAY_HOST_LEVELS ? level : START_LEVEL;
}
int netplay_host_level(void) { return hostLevel; }

static int start_level(void) {
    const char *v = getenv("G64_START_LEVEL");
    int level = v ? atoi(v) : startLevel >= 0 ? startLevel : hostLevel;
    return level >= 0 && level < G64_NUM_LEVELS ? level : START_LEVEL;
}

/* The host's choice to put its room on the relay's list, with a title (netplay_set_public), and when the room was
 * last announced. The list of rooms that the start screen shows comes from a socket of its own (netplay_rooms_). */
static int publicRoom;
static char publicTitle[NET_ROOM_TITLE + 1];
static uint32_t announced;
static net_socket *listSock;
static net_addr listRelays[NET_RELAY_ADDRS];
static int listRelayCount, listCount = -1;
static net_room listRooms[12];
static uint32_t listAsked, listRtt;
/* The list's first try since it opened, and its relay's last answer (0: none yet). */
static uint32_t listFirst, listHeard;

/* This player's name (netplay_set_name), and the chat's latest lines with the time each came. Names and chat are
 * the players' own words: they stay out of the game's state and out of its inputs. */
static char myName[G64_NAME_MAX + 1];
/* 1 after netplay_set_name: the start screen then keeps the given name and doesn't read the saved one. */
static int nameChosen;
/* The players whose removal the chat has already said (netplay_kick). */
static int kickNoted[G64_SESSION_MAX_PLAYERS];
/* On the host: each place's number of players so far as last seen (g64_session_epoch), and whether its player's
   coming was handled. On a joiner: the players who were in at the last look. */
static uint32_t seenEpoch[G64_SESSION_MAX_PLAYERS];
static int inNoted[G64_SESSION_MAX_PLAYERS];
static unsigned seenPresent;
static int startAlone;
/* 1 for a game that this machine plays alone and nobody can join: Singleplayer's sessions, and SOLO on HOST GAME, whose
   session has a socket but gives out no port and no room. The level editor can still open its room. */
static int soloGame;
static int banPeer, banSends;
static uint32_t banTime, listTried;
static void send_ban(void);
#define CHAT_LINES 32
/* A line: a player's name, ": " and their words (at most G64_CHAT_MAX), or "* " and the program's own note. The longest
   note is a script's stop line (G64LuaStopLine, up to 199 characters). */
#define CHAT_NOTE_MAX 199
#define CHAT_TEXT (CHAT_NOTE_MAX + 3)
typedef char chat_text_holds_a_line[CHAT_TEXT >= G64_NAME_MAX + G64_CHAT_MAX + 4 ? 1 : -1];
/* The longest note with a world's name, which a test reads whole from the picture (tests/rom/instances.c). */
typedef char chat_text_holds_the_shut_note[CHAT_TEXT >= sizeof("* That way is shut: players are in Out of This World. "
                                                                  "It opens when everyone is in the hub.") ? 1 : -1];
static char chatLines[CHAT_LINES][CHAT_TEXT];
static uint32_t chatTimes[CHAT_LINES];
static int chatCount;

/* A name or a title without the spaces at its ends, in printable ASCII: at most max characters into out. */
static void trimmed(char *out, size_t max, const char *text) {
    size_t i;
    while (text && *text == ' ')
        text++;
    for (i = 0; i < max && text && text[i]; i++)
        out[i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    while (i > 0 && out[i - 1] == ' ')
        i--;
    out[i] = 0;
}

/* Player p's name from the session, or "" for a name that the game's fonts draw as nothing. It is another player's
   text. */
static const char *session_name(int p) {
    const char *name = session ? g64_session_name(session, p) : "", *c;
    for (c = name; *c; c++)
        if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') ||
            strchr("!'*,-./:?", *c))
            return name;
    return "";
}

void netplay_set_name(const char *name) {
    trimmed(myName, G64_NAME_MAX, name);
    nameChosen = 1;
    if (session && active)
        g64_session_set_profile(session, myGlove, myBall, myName);
}

int netplay_name_chosen(void) { return nameChosen; }

/* Player p's name as the program shows it: the name they typed, or "Player N" with their number. It stays valid until
   as many further calls as a session has players: a view may hold every player's name at once. */
const char *netplay_display_name(int p) {
    static char shown[G64_SESSION_MAX_PLAYERS][G64_NAME_MAX + 12];
    static int next;
    const char *name = session_name(p);
    char *out = shown[next++ % G64_SESSION_MAX_PLAYERS];
    if (name[0])
        snprintf(out, sizeof shown[0], "%s", name);
    else
        snprintf(out, sizeof shown[0], "Player %d", p + 1);
    return out;
}

const char *netplay_name(void) { return myName; }

/* The other players of the last online game (netplay_end). */
#define LAST_PLAYERS 8
static char lastNames[LAST_PLAYERS][G64_NAME_MAX + 12];
static int lastCount;
int netplay_last_count(void) { return lastCount; }
const char *netplay_last_name(int i) { return i >= 0 && i < lastCount ? lastNames[i] : ""; }

static int rosterHost;
int netplay_wait_roster_host(void) { return rosterHost; }
int netplay_wait_roster(const char **names, int max) {
    static char kept[G64_SESSION_MAX_PLAYERS][G64_NAME_MAX + 1];
    int p, n = 0;
    unsigned room = session && cstate == C_SESSION && !chost ? g64_session_room(session) : 0;
    rosterHost = 0;
    if (room) {
        /* A joiner: the host's list of the room, by place. This player's own name is as this machine has it. */
        int me = g64_session_me(session);
        for (p = 0; p < g64_session_players(session) && p < G64_SESSION_MAX_PLAYERS && n < max; p++) {
            const char *name = p == me && myName[0] ? myName : session_name(p);
            if (!((room >> p) & 1))
                continue;
            if (name && name[0])
                snprintf(kept[n], sizeof kept[0], "%s", name);
            else
                snprintf(kept[n], sizeof kept[0], "PLAYER %u", (unsigned)(p + 1) % 100u);
            names[n] = kept[n];
            n++;
        }
        rosterHost = g64_session_players(session);
        return n;
    }
    if (!session || cstate != C_SESSION || !chost) {
        if (max > 0 && session) {
            /* A joiner with no name yet is "Player N" once the host has given it a place. */
            if (myName[0] || g64_session_me(session) < 1)
                snprintf(kept[0], sizeof kept[0], "%s", myName);
            else
                snprintf(kept[0], sizeof kept[0], "PLAYER %u", (unsigned)(g64_session_me(session) + 1) % 100u);
            names[n++] = kept[0];
        }
        return n;
    }
    for (p = 0; p < cwanted && p < G64_SESSION_MAX_PLAYERS && n < max; p++) {
        const char *name = p == 0 ? myName : session_name(p);
        if (!g64_session_member(session, p))
            continue;
        /* A player with no name yet is "Player N", as in the game. */
        if (name && name[0])
            snprintf(kept[n], sizeof kept[0], "%s", name);
        else
            snprintf(kept[n], sizeof kept[0], "PLAYER %u", (unsigned)(p + 1) % 100u);
        names[n] = kept[n];
        n++;
    }
    rosterHost = n > 0 ? cwanted : 0;
    return n;
}

/* The names of a cheat note's line (g64_cheat_note_text). */
static const char *note_player(int p) { return netplay_display_name(p); }
static const char *note_level(int level) { return g64_level_name(level); }

/* Adds a line to the chat's list: a player's words with their name, or a notice (from < 0). */
static void chat_add(int from, const char *text) {
    char *line;
    if (chatCount == CHAT_LINES) {
        memmove(chatLines[0], chatLines[1], sizeof chatLines[0] * (CHAT_LINES - 1));
        memmove(&chatTimes[0], &chatTimes[1], sizeof chatTimes[0] * (CHAT_LINES - 1));
        chatCount--;
    }
    line = chatLines[chatCount];
    if (from < 0) {
        snprintf(line, CHAT_TEXT, "* %s", text);
    } else {
        const char *name = session_name(from);
        if (name[0])
            snprintf(line, CHAT_TEXT, "%s: %s", name, text);
        else
            snprintf(line, CHAT_TEXT, "Player %d: %s", from + 1, text);
    }
    chatTimes[chatCount++] = now_ms();
    plog_printf("g64coopdx: chat: %s", line);
}

static void on_chat(void *user, int from, const char *text) {
    (void)user;
    chat_add(from, text);
}

/* The map scaler's chat command (below). */
static int scale_chat(const char *text);
/* The chat command /reload (below). */
static int reload_chat(const char *text);

void netplay_chat_send(const char *text) {
    char line[G64_CHAT_MAX + 1];
    size_t i;
    if (!session || failed || !text || !text[0] || g64_session_me(session) < 0)
        return;
    if (scale_chat(text) || reload_chat(text))
        return;
    /* The player sees their own line as the others will: with the same characters replaced. */
    for (i = 0; i < G64_CHAT_MAX && text[i]; i++)
        line[i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    line[i] = 0;
    g64_session_chat(session, line);
    chat_add(g64_session_me(session), line);
}

/* The script's line for this player, as of the last picture. */
static char scriptLine[256];
/* What the script draws on this player's screen (g64hud.h), read with scriptLine. */
static G64HudItem scriptHud[G64_HUD_MAX];
static int scriptHudCount;
const char *netplay_script_line(void) { return scriptLine; }

int netplay_chat_count(void) { return chatCount; }
const char *netplay_chat_line(int i) { return i >= 0 && i < chatCount ? chatLines[i] : ""; }
unsigned netplay_chat_age(int i) { return i >= 0 && i < chatCount ? now_ms() - chatTimes[i] : 0xFFFFFFFFu; }

static uint32_t build_hash(void);

void netplay_set_public(int on, const char *title) {
    publicRoom = on != 0;
    trimmed(publicTitle, NET_ROOM_TITLE, title);
}

int netplay_public(void) { return publicRoom; }
const char *netplay_public_title(void) { return publicTitle; }

/* The host tells the relay about its room. While the room has free places, before and after the game starts, the
   host announces it every two seconds. The level editor's room is never listed: friends come with its code. */
static int announcedOpen;
static void announce_room(int open) {
    uint32_t t = now_ms();
    if (!publicRoom || !sock || !session || !chost || !crelay[0] || (g64_session_flags(session) & G64_FLAG_EDIT))
        return;
    /* An open room is announced every two seconds. A full room is taken off the list once. */
    if (open ? announced && announcedOpen && t - announced < 2000 : announced && !announcedOpen)
        return;
    announced = t ? t : 1;
    announcedOpen = open;
    /* The list marks a room whose game has started. */
    net_relay_announce(sock, build_hash(), cwanted, g64_session_joined(session),
                       g64_session_flags(session) | (active ? NET_ROOM_STARTED : 0), open,
                       publicTitle[0] ? publicTitle : myName[0] ? myName : "Player 1");
}

/* The list of rooms for the start screen. netplay_rooms_refresh asks the relay again (at most once a second) and
   reads what has come; netplay_rooms_count is -1 until the relay has answered. */
void netplay_rooms_refresh(const char *relay) {
    uint8_t d[NET_MAX_DATAGRAM];
    net_addr from;
    char err[160];
    uint32_t t = now_ms();
    int n;
    if (!relay || !relay[0])
        return;
    if (!listFirst)
        listFirst = t ? t : 1;
    if (!listSock) {
        /* A failed try (no network, an unknown name) is made again after three seconds. */
        if (listTried && t - listTried < 3000)
            return;
        listTried = t ? t : 1;
        if (net_init() != 0)
            return;
        listSock = net_open(0, err, sizeof err);
        listRelayCount = listSock ? net_resolve_all(relay, 27065, listRelays, NET_RELAY_ADDRS, err, sizeof err) : -1;
        if (listSock && listRelayCount < 1) {
            net_close(listSock);
            listSock = NULL;
        }
    }
    if (!listSock)
        return;
    while ((n = net_recv(listSock, &from, d, sizeof d)) >= 0) {
        int i, known = 0;
        /* Only the relay's own answer counts. */
        for (i = 0; i < listRelayCount; i++)
            known |= net_addr_equal(&from, &listRelays[i]);
        if (known) {
            /* A list that doesn't parse leaves the last good one as it was. */
            net_room fresh[sizeof listRooms / sizeof listRooms[0]];
            int got = net_rooms_parse(d, n, fresh, (int)(sizeof fresh / sizeof fresh[0]));
            if (got >= 0) {
                memcpy(listRooms, fresh, sizeof listRooms);
                listCount = got;
                listHeard = t ? t : 1;
                /* This machine's own round trip to the relay: the list answers the last question. */
                if (listAsked && t - listAsked < 1000)
                    listRtt = t - listAsked;
            }
        }
    }
    if (listAsked == 0 || t - listAsked >= 1000) {
        listAsked = t ? t : 1;
        net_rooms_ask(listSock, listRelays, listRelayCount, build_hash());
    }
}

int netplay_rooms_count(void) { return listCount; }
/* A room's ping for the list: the host's round trip to the relay, which the relay measures, and this machine's own. 0
 * when the relay hasn't measured the host yet. */
int netplay_room_ping(int i) {
    const net_room *r = netplay_room(i);
    return r && r->ping ? (int)r->ping + (int)listRtt : 0;
}
const net_room *netplay_room(int i) { return i >= 0 && i < listCount ? &listRooms[i] : NULL; }

void netplay_rooms_close(void) {
    if (listSock)
        net_close(listSock);
    listSock = NULL;
    listCount = -1;
    listAsked = 0;
    listTried = 0;
    listFirst = listHeard = 0;
}

/* The relay hasn't answered for 4 seconds (or never, 4 seconds after the first try). */
int netplay_rooms_offline(void) {
    uint32_t t = now_ms();
    if (!listFirst)
        return 0;
    return t - (listHeard ? listHeard : listFirst) >= 4000;
}

/* The players of the session, for the list in the menu. Before the start only the host knows them. */
int netplay_me(void) { return session ? g64_session_me(session) : -1; }
const char *netplay_player_name(int p) { return session_name(p); }
void netplay_set_start_alone(int on) { startAlone = on != 0; }
void netplay_start_now(void) {
    if (session && chost) {
        /* The host's latest choices go with the start. Each game after the first gets a new seed. */
        netplay_lobby_update();
        if (lobbySession)
            g64_session_set_seed(session, now_ms() * 2654435761u ^ (uint32_t)g64_session_game(session));
        g64_session_begin(session);
    }
}

static int player_in(int p) {
    return g64_session_present(session, p) || (p >= 0 && p < G64_SESSION_MAX_PLAYERS && ((botMask >> p) & 1));
}

int netplay_player_present(int p) { return session && player_in(p); }

int netplay_bots(void) { return active ? (int)botMask : 0; }
const char *netplay_level_name(int level) { return g64_level_name(level); }

/* Cheats (netplay.h). The view and the names are read while the local game is in the engine (netplay_frame). */
unsigned G64CheatOn(int player);
unsigned G64CheatUsable(int player);
unsigned G64CheatHeld(void);
int G64CheatOpen(void);
int G64HasPlayer(int player);
const char *G64CheatName(int num);
static netplay_cheat_view cheatView;
static char cheatNames[NETPLAY_CHEATS][24];
static void read_cheats(void) {
    int i;
    cheatView.host = me == 0;
    cheatView.open = G64CheatOpen() != 0;
    cheatView.allowed = (cheatView.host || cheatView.open) && netplay_cheats_offered();
    cheatView.held = G64CheatHeld();
    cheatView.here = 0;
    for (i = 0; i < 16; i++) {
        int in = i < players && G64HasPlayer(i);
        cheatView.player_on[i] = in ? G64CheatOn(i) : 0;
        cheatView.player_usable[i] = in ? G64CheatUsable(i) : 0;
        cheatView.here |= in ? 1u << i : 0;
    }
    cheatView.on = cheatView.player_on[me & 15];
    for (i = 0; i < NETPLAY_CHEATS; i++)
        snprintf(cheatNames[i], sizeof cheatNames[i], "%s", G64CheatName(i));
    /* A test: G64_TEST_CHEATS makes the log say each change of what the window shows. */
    {
        static int logOn = -1;
        static netplay_cheat_view last;
        if (logOn < 0)
            logOn = getenv("G64_TEST_CHEATS") != NULL;
        if (logOn > 0 && (logOn == 1 || memcmp(&last, &cheatView, sizeof last) != 0)) {
            logOn = 2;
            last = cheatView;
            plog_printf("g64coopdx: cheats: on %08x held %08x everyone %d allowed %d", cheatView.on, cheatView.held,
                        cheatView.open, cheatView.allowed);
        }
    }
}
const netplay_cheat_view *netplay_cheats(void) { return &cheatView; }
const char *netplay_cheat_name(int num) { return num >= 0 && num < NETPLAY_CHEATS ? cheatNames[num] : ""; }
static void practice_mark(const char *why);
static void cheat_ask(int op, int target, int a, int b) {
    if (iclient && active && cheatView.allowed) {
        podChanged = 1;
        g64_iclient_cheat(iclient, op, target, a, b);
        /* A cheat makes the try a modified one; a level select starts a new try anyway. */
        if (op != G64_CHEAT_SEND)
            practice_mark("cheat");
    }
}
void netplay_cheat_set(int num, int on, int target) { cheat_ask(G64_CHEAT_SET, target, num, on != 0); }
void netplay_cheat_send(int target, int level) {
    cheat_ask(G64_CHEAT_SEND, target, level < 0 ? G64_CHEAT_HUB : level, 0);
}
void netplay_cheat_health(int target) { cheat_ask(G64_CHEAT_HEALTH, target, 0, 0); }
void netplay_cheat_checkpoint(int target) { cheat_ask(G64_CHEAT_CHECKPOINT, target, 0, 0); }
void netplay_cheat_open(int on) {
    if (me == 0)
        cheat_ask(G64_CHEAT_OPEN, -1, on != 0, 0);
}

/* The map scaler (scale.h): the chat's /scale command, the host's answer, and the scale of the game shown. */
int G64ScaleGet(int axis);
static uint16_t scaleShown[3] = {G64_SCALE_ONE, G64_SCALE_ONE, G64_SCALE_ONE};
/* The scale that a pack's script asked for last, or 0. The level starts again with it, and its game has no request then. */
int G64ChaosScaleRequest(int out[3]);
static uint16_t scaleAsked[3];
/* Returns 1 when the chat line was the command: it goes to the host as a request, never as chat. */
static int scale_chat(const char *text) {
    uint16_t s[3];
    int r = g64_scale_command(text, s);
    if (r == 0)
        return 0;
    if (r < 0) {
        chat_add(-1, "Scale invalid");
    } else if (!iclient || !active) {
        chat_add(-1, "Scale refused");
    } else {
        podChanged = 1;
        g64_iclient_scale(iclient, s);
    }
    return 1;
}
/* /reload: in a game that only this machine plays, from Singleplayer or from a pack's PLAY, the packs' scripts are
   read again from their folders, and this player's level starts again with them (practice's reset). Nothing else of
   the packs changes.
   The new scripts go after the ROM buffer's bytes, and every game built from now on runs them. Returns 1 when the
   chat line was the command. */
static int reload_chat(const char *text) {
    char dirs[G64_PACK_LIST_MAX][1024], why[240];
    g64_pack fresh[G64_PACK_LIST_MAX];
    unsigned at[G64_PACK_LIST_MAX], size[G64_PACK_LIST_MAX];
    size_t total = packRomSize;
    uint8_t *grown;
    int n = 0, i, k;
    if (strcmp(text, "/reload") != 0)
        return 0;
    if (!active || !iclient || me != 0 || !localOnly || !singleMode || failed || !packRom || scriptNameCount == 0 ||
        g64_iclient_moving(iclient)) {
        chat_add(-1, "Reload refused");
        return 1;
    }
    /* The folders of the scripts, in the scripts' order: the pack's, then the add-ons'. A pack that didn't come from
       a folder of this machine's own has none. */
    if (pack.script) {
        if (packTaken || !ownPackDir[0]) {
            chat_add(-1, "Reload refused");
            return 1;
        }
        snprintf(dirs[n++], sizeof dirs[0], "%s", ownPackDir);
    }
    for (i = 0; i < addons_playing(); i++) {
        if (addonsTaken) {
            chat_add(-1, "Reload refused");
            return 1;
        }
        snprintf(dirs[n++], sizeof dirs[0], "%s", addonDirs[i]);
    }
    memset(fresh, 0, sizeof fresh);
    for (i = 0; i < n; i++) {
        if (g64_pack_load(dirs[i], &gameBanks, &fresh[i], why, sizeof why) != 0 || !fresh[i].script) {
            plog_printf("g64coopdx: /reload: %s: %s", dirs[i], fresh[i].script || why[0] ? why : "the pack has no script");
            for (k = 0; k <= i; k++)
                g64_pack_free(&fresh[k]);
            chat_add(-1, "Reload failed");
            return 1;
        }
        at[i] = (unsigned)total;
        size[i] = (unsigned)fresh[i].scriptSize;
        total += fresh[i].scriptSize;
    }
    grown = realloc(packRom, total);
    if (!grown) {
        for (i = 0; i < n; i++)
            g64_pack_free(&fresh[i]);
        chat_add(-1, "Reload failed");
        return 1;
    }
    packRom = grown;
    for (i = 0; i < n; i++)
        memcpy(packRom + at[i], fresh[i].script, fresh[i].scriptSize);
    engine_set_rom(engine, packRom, (unsigned long)total);
    packRomSize = total;
    g64_instances_pack_scripts(at, size, n);
    for (i = 0; i < n; i++)
        g64_pack_free(&fresh[i]);
    g64_iclient_cheat(iclient, G64_CHEAT_RESTART, me, 0, 0);
    plog_printf("g64coopdx: /reload: %d scripts read again; the level starts again", n);
    chat_add(-1, "Scripts reloaded");
    return 1;
}

/* After each frame: the host's answer, and a notice when the game shown has a new scale that no script asked for. */
static void read_scale(void) {
    uint16_t now[3];
    int ask[3], k, r = iclient ? g64_iclient_scale_result(iclient) : -1;
    if (r == G64_SCALE_REFUSED)
        chat_add(-1, "Scale refused");
    else if (r == G64_SCALE_SAME)
        chat_add(-1, "Scale unchanged");
    for (k = 0; k < 3; k++)
        now[k] = (uint16_t)G64ScaleGet(k);
    if (G64ChaosScaleRequest(ask))
        for (k = 0; k < 3; k++)
            scaleAsked[k] = g64_scale_clamp(ask[k]);
    if (memcmp(now, scaleAsked, sizeof now) == 0)
        memcpy(scaleShown, now, sizeof now);
    if (memcmp(now, scaleShown, sizeof now) != 0) {
        char line[40], value[24];
        g64_scale_format(value, sizeof value, now);
        snprintf(line, sizeof line, "Scale %s", value);
        chat_add(-1, line);
        memcpy(scaleShown, now, sizeof now);
        memset(scaleAsked, 0, sizeof scaleAsked);
    }
}

/* The basketball scorebug's style on this machine (netplay_set_scorebug): G64_HUD_OFF to G64_HUD_RETRO
   (weemitt's g64hoopshud.h), 1 Corner by default. */
static int scorebug = 1;
void netplay_set_scorebug(int style) { scorebug = style >= 0 && style <= 4 ? style : 1; }
int netplay_scorebug(void) { return scorebug; }

/* Before a view's draw: this machine's scorebug style, and the name of the player in the match's latest event. Both
   are read only in the view. */
static void hud_view(void) {
    int p, t, v, f;
    G64ArenaSetHud(scorebug);
    G64HoopsEvent(&p, &t, &v, &f);
    G64HudName(p >= 0 && p < G64_SESSION_MAX_PLAYERS ? netplay_display_name(p) : "");
}

/* The names over the other gloves (netplay_set_name_tags). */
static int nameTags = 1;
void netplay_set_name_tags(int on) { nameTags = on != 0; }
int netplay_name_tags(void) { return nameTags; }

/* The level player p is in, for the list of players: the host knows it, a joiner has it from the host's list. -1
 * when it isn't known. */
int netplay_player_level(int p) {
    if (!session || !active)
        return -1;
    /* A hide-and-seek round hides where the other players are. */
    if (hideNames && p != g64_session_me(session))
        return -1;
    if (ihost)
        return g64_ihost_level_of(ihost, p);
    return g64_session_player_level(session, p);
}
int netplay_player_gone(int p) {
    return session && g64_session_me(session) == 0 && p > 0 && g64_session_gone(session, p);
}

/* The ban goes to the relay five times, half a second apart: one lost packet doesn't lose it. The relay holds the
   banned player's place for ten seconds. The repeats can't reach a newcomer. */
static void send_ban(void) {
    uint32_t t = now_ms();
    if (!banSends || !sock || (banTime && t - banTime < 500))
        return;
    banTime = t ? t : 1;
    banSends--;
    net_relay_ban(sock, banPeer);
}

/* The host removes a player: their program is told, and the game goes on without them. */
void netplay_kick(int p) {
    char note[64];
    const net_addr *a;
    int place = 0;
    if (!session || g64_session_me(session) != 0 || p < 1 || p >= g64_session_players(session))
        return;
    snprintf(note, sizeof note, "%s was removed by the host",
             netplay_display_name(p));
    a = g64_session_peer_addr(session, p);
    if (a && a->family == NET_FAMILY_RELAY)
        place = a->ip[0];
    /* A second removal of the same place does nothing: it would reach whoever holds the place next. */
    if (!g64_session_kick(session, p))
        return;
    /* Through the relay the removal is also a ban: the relay refuses that player's address for this room. Only
       the relay sees addresses. The kick message went first; the relay still passes it on. */
    if (place && sock) {
        banPeer = place;
        banSends = 5;
        banTime = 0;
        send_ban();
    }
    kickNoted[p] = 1;
    chat_add(-1, note);
}

/* This program's build id: the commit it was built from (weemitt/studio.mk writes g64build.h), or "dev" for a build
 * without one. Every change to the game's code makes another game, so players of different builds can't play
 * together: the host refuses a joiner whose build differs. The Windows and Linux programs of one commit have the same
 * id. */
#ifdef G64_BUILD_HEADER
#include "g64build.h"
#endif
#ifndef G64_BUILD_ID
#define G64_BUILD_ID "dev"
#endif

const char *netplay_build(void) { return G64_BUILD_ID; }

static uint32_t build_hash(void) { return g64_rom_hash((const uint8_t *)G64_BUILD_ID, strlen(G64_BUILD_ID)); }

/* The index of the ROM's banks, for the rules that need the ROM: those of models.bin (g64_models_check_rom) and the
 * rule for the level file's object ids. With game 1 the banks' ranges come from the game, which reads them from the
 * ROM's code at power-on (port_set_rom_symbols). Before the game is built they come from the table of bankranges.h,
 * which reads the same code: the host offers its pack and a joiner checks a download before then, and from the
 * command line the game isn't even powered on. make rombanks shows that the two give the same ranges. An index
 * without banks, or one that skipped a bank, is refused (g64_rombanks_complete). Returns NULL with a message in err. */
static G64RomBanks *rom_index_of(const uint8_t *rom, size_t romSize, int game, char *err, size_t errSize) {
    G64RomImage img;
    G64RomBanks *index;
    G64RomBanksStats st;
    if (!rom) {
        snprintf(err, errSize, "there's no ROM to check the level pack with");
        return NULL;
    }
    img.rom = rom;
    img.size = romSize;
    index = game ? g64_rombanks_build_game(rom, romSize)
                 : g64_rombanks_build(rom, romSize, g64_bank_rom_range, &img);
    if (!index) {
        snprintf(err, errSize, "out of memory");
        return NULL;
    }
    g64_rombanks_stats(index, &st);
    if (!g64_rombanks_complete(&st)) {
        g64_rombanks_free(index);
        snprintf(err, errSize, "the ROM's banks couldn't be read to check the level pack");
        return NULL;
    }
    return index;
}

static G64RomBanks *rom_index(int game, char *err, size_t errSize) {
    return rom_index_of(baseRom, baseRomSize, game, err, errSize);
}

/* On the host: 0 when pack p may travel to joiners who lack it (g64_pack_may_send), 1 when it may not, and -1 with
 * the message in err when the session stops here. A pack whose level is a level of the ROM holds game data and never travels. A pack that doesn't
 * pass the checks a joiner makes isn't offered either: a joiner would download it and then refuse it. Joiners
 * of such a pack need its folder. The log says why a pack isn't offered. A pack whose level isn't the ROM's, whose
 * level file passes the strict check, and whose level names an object that no bank of the level has stops the session
 * here, before anyone downloads it. Returns 0, or -1 with the message in err. */
static int offer_check(const g64_pack *p, char *err, size_t errSize) {
    g64_pack_banks banks = gameBanks;
    G64RomBanks *index = NULL;
    size_t at = 0;
    char why[240];
    const char *idWhy;
    int bad, rule = 0;
    /* The rule for the level file's object ids runs first, as soon as the pack's level isn't one of the ROM's and its
       level file passes the strict check: on any other file it would give the structure's message as a refused id.
       A failure stops the session even when the models rules below would refuse the pack too. The game's own tables
       aren't read yet: the ROM's code is read at power-on, after this. The rule runs here with the committed tables
       (packrom.h), which make levcheck compares with the game's. check_pack_ids_and_models runs it again with the
       game's tables when the game starts. */
    if (p->lev && g64_pack_rom_level(p, baseRom, baseRomSize) < 0 && g64_pack_check_strict(p, NULL) == NULL) {
        idWhy = baseRom ? g64_pack_check_ids_rom(p, baseRom, baseRomSize, &rule, &at) : "there's no ROM";
        if (idWhy && rule == 2) {
            snprintf(err, errSize, "the level pack's models were refused: %s (object bank %u)", idWhy, (unsigned)at);
            return -1;
        }
        if (idWhy && rule) {
            snprintf(err, errSize,
                     "the level pack's level file didn't pass the check of its objects: %s (at byte %u)", idWhy,
                     (unsigned)at);
            return -1;
        }
        if (idWhy) {
            snprintf(err, errSize, "the level pack's objects couldn't be checked: %s", idWhy);
            return -1;
        }
    }
    if (p->models) {
        index = rom_index(0, why, sizeof why);
        if (!index) {
            plog_printf("g64coopdx: %s: the pack \"%s\" isn't sent to other players", why, p->name);
            return 1;
        }
        banks.rom = index;
    }
    bad = g64_pack_may_send(p, baseRom, baseRomSize, &banks, why, sizeof why);
    g64_rombanks_free(index);
    if (bad) {
        plog_printf("g64coopdx: %s: the pack \"%s\" isn't sent to other players", why, p->name);
        return 1;
    }
    return 0;
}

/* The offer of the n packs of l, in their order: list gets the list's id and each pack's id, name and sizes, blobs
   each pack's four files one after another (the caller's to free), and total their bytes in all. Returns 0, 1 when
   a pack may not travel (offer_check; no blobs then), or -1 with the message in err. */
static int build_offer(const g64_pack *const *l, int n, g64_pack_list *list, uint8_t **blobs, size_t *total,
                       char *err, size_t errSize) {
    uint8_t ids[G64_PACK_LIST_MAX][G64_PACK_ID];
    int i, r;
    memset(list, 0, sizeof *list);
    *total = 0;
    for (i = 0; i < n; i++)
        blobs[i] = NULL;
    for (i = 0; i < n; i++) {
        r = offer_check(l[i], err, errSize);
        if (r != 0)
            return r;
    }
    for (i = 0; i < n; i++) {
        size_t blobSize;
        g64_pack_offer *o = &list->packs[i];
        blobs[i] = g64_pack_blob(l[i], &blobSize);
        if (!blobs[i]) {
            while (i-- > 0) {
                free(blobs[i]);
                blobs[i] = NULL;
            }
            return 1;
        }
        memcpy(o->id, l[i]->id, G64_PACK_ID);
        memcpy(ids[i], l[i]->id, G64_PACK_ID);
        snprintf(o->name, sizeof o->name, "%s", l[i]->name);
        o->manifestSize = l[i]->manifestSize;
        o->levSize = l[i]->levSize;
        o->scriptSize = l[i]->scriptSize;
        o->modelsSize = l[i]->modelsSize;
        *total += blobSize;
    }
    list->count = n;
    g64_pack_list_id((const uint8_t(*)[G64_PACK_ID])ids, n, list->id);
    return 0;
}

/* The host's copies for joiners: the first pack's in packBlob, the add-ons' in addonBlob. */
static void set_blobs(uint8_t **blobs, int n) {
    int i;
    free(packBlob);
    packBlob = NULL;
    for (i = 0; i < ADDONS_MAX; i++) {
        free(addonBlob[i]);
        addonBlob[i] = NULL;
    }
    for (i = 0; i < n; i++) {
        if (i == 0)
            packBlob = blobs[i];
        else
            addonBlob[i - 1] = blobs[i];
    }
}

static void log_offer(const g64_pack *const *l, int n, size_t total) {
    if (n == 1)
        plog_printf("g64coopdx: players without the level pack \"%s\" can download it from this host (%u KB)",
                    l[0]->name, (unsigned)((total + 1023) / 1024));
    else
        plog_printf("g64coopdx: players without the %d packs \"%s\" and the others can download them from this host "
                    "(%u KB)",
                    n, l[0]->name, (unsigned)((total + 1023) / 1024));
}

/* On the host: lets the session send its packs, the level pack and the add-ons in their order, when every one of
   them may travel (offer_check). Without one of them, joiners need the packs' folders. Returns 0, or -1 with the
   message in err. */
static int host_offer_pack(char *err, size_t errSize) {
    const g64_pack *l[G64_PACK_LIST_MAX];
    uint8_t *blobs[G64_PACK_LIST_MAX];
    g64_pack_list list;
    size_t total;
    int n = session_list(l), r;
    set_blobs(NULL, 0);
    if (n == 0) {
        g64_session_send_packs(session, NULL, NULL);
        return 0;
    }
    r = build_offer(l, n, &list, blobs, &total, err, errSize);
    if (r != 0)
        return r < 0 ? -1 : 0;
    set_blobs(blobs, n);
    g64_session_send_packs(session, &list, (const uint8_t *const *)blobs);
    log_offer(l, n, total);
    return 0;
}

/* The host's choices while the session waits (netplay.h). */
void netplay_lobby_hold(int on) {
    if (session && chost)
        g64_session_hold_start(session, on || waitStart);
}
void netplay_set_wait_start(int on) { waitStart = on != 0; }
int netplay_lobby_host(void) {
    return session && chost && cstate == C_SESSION && !startAlone && !editorFlags && !singleMode && !localOnly;
}

void netplay_lobby_update(void) {
    const g64_pack *l[G64_PACK_LIST_MAX];
    char name[G64_PACK_NAME + 8];
    int n;
    if (!netplay_lobby_host())
        return;
    g64_session_set_flags(session, hostFlags | editorFlags | (canvas_pack() ? G64_FLAG_CANVAS_SONG : 0));
    g64_session_set_start_level(session, start_level());
    /* The first pack's name, and how many add-ons play with it. */
    n = session_list(l);
    if (n > 1)
        snprintf(name, sizeof name, "%s +%d", l[0]->name, n - 1);
    else
        snprintf(name, sizeof name, "%s", n ? l[0]->name : "");
    g64_session_set_pack_name(session, name);
}

void netplay_lobby_custom(const short *values) {
    if (netplay_lobby_host())
        g64_session_set_custom(session, custom_with_christmas(values));
}

int netplay_lobby_custom_values(short *out) {
    int i;
    if (!netplay_lobby_host())
        return 0;
    for (i = 0; i < G64C_COUNT; i++)
        out[i] = (short)g64_custom_clamp(i, g64_session_custom(session)[i]);
    return 1;
}

int netplay_lobby_set_pack(const char *dir, char *err, size_t errSize) {
    g64_pack next = {.level = -1, .start = -1};
    /* The add-ons, read again from their folders: the list starts anew from the new pack and the add-ons. */
    g64_pack fresh[ADDONS_MAX];
    const g64_pack *l[G64_PACK_LIST_MAX];
    uint8_t *blobs[G64_PACK_LIST_MAX];
    uint8_t listId[G64_PACK_ID];
    g64_pack_list list;
    size_t total = 0;
    const char *why;
    int i, n = 0, k = 0, r = 0;
    if (!netplay_lobby_host())
        return netplay_set_pack(dir, err, errSize);
    memset(fresh, 0, sizeof fresh);
    if (dir && dir[0]) {
        if (strlen(dir) >= sizeof ownPackDir) {
            snprintf(err, errSize, "the level pack's path is too long");
            return -1;
        }
        if (load_pack_dir(dir, &next, err, errSize) != 0)
            return -1;
        l[n++] = &next;
    }
    for (k = 0; k < addonDirCount && k < ADDONS_MAX; k++) {
        char perr[200];
        if (g64_pack_load(addonDirs[k], &gameBanks, &fresh[k], perr, sizeof perr) != 0) {
            snprintf(err, errSize, "the add-on %s: %s", addonDirs[k], perr);
            r = -1;
            break;
        }
        l[n++] = &fresh[k];
    }
    if (r == 0 && (why = g64_pack_list_conflict(l, n)) != NULL) {
        snprintf(err, errSize, "the packs can't play together: %s", why);
        r = -1;
    }
    if (r == 0 && n > 0) {
        r = build_offer(l, n, &list, blobs, &total, err, errSize);
        /* A pack that stays on this machine can't reach the players who are in, or who come. */
        if (r > 0) {
            snprintf(err, errSize, "this pack stays on this machine");
            r = -1;
        }
    }
    if (r != 0) {
        g64_pack_free(&next);
        for (i = 0; i < k && i < ADDONS_MAX; i++)
            g64_pack_free(&fresh[i]);
        return -1;
    }
    /* The session takes the new packs' bytes before the old ones go. */
    if (n > 0)
        memcpy(listId, list.id, G64_PACK_ID);
    g64_session_lobby_packs(session, n > 0 ? listId : NULL, n > 0 ? &list : NULL,
                            n > 0 ? (const uint8_t *const *)blobs : NULL, now_ms());
    set_blobs(blobs, n);
    g64_pack_free(&pack);
    free_addons();
    addonFirst = 0;
    if (next.manifest) {
        pack = next;
        packTaken = addonsTaken = 0;
        for (i = 0; i < k; i++)
            addons[addonCount++] = fresh[i];
    } else if (k > 0) {
        /* No level pack: the first add-on is the session's pack, as at the start (list_begin). */
        pack = fresh[0];
        for (i = 1; i < k; i++)
            addons[addonCount++] = fresh[i];
        packTaken = addonsTaken = addonFirst = 1;
    } else {
        memset(&pack, 0, sizeof pack);
        pack.level = pack.start = -1;
        packTaken = addonsTaken = 0;
    }
    snprintf(ownPackDir, sizeof ownPackDir, "%s", next.manifest ? dir : "");
    sessionPack = pack.manifest != NULL;
    netplay_lobby_update();
    if (n > 0)
        log_offer(l, n, total);
    plog_printf("g64coopdx: the next game's level pack is %s%s%s", next.manifest ? "\"" : "",
                next.manifest ? next.name : "none", next.manifest ? "\"" : "");
    return 0;
}

int netplay_lobby_lacking(void) {
    int p, n = 0;
    if (!netplay_lobby_host())
        return 0;
    for (p = 1; p < g64_session_players(session); p++)
        n += g64_session_pack_needed(session, p);
    return n;
}

typedef char setup_fits[NETPLAY_SETUP_CUSTOM == G64_SESSION_CUSTOM && G64C_COUNT <= G64_SESSION_CUSTOM ? 1 : -1];

int netplay_lobby_setup(netplay_setup *out) {
    int flags = 0;
    if (!session || chost || cstate != C_SESSION ||
        !g64_session_room_setup(session, &out->level, &flags, out->custom, out->pack, sizeof out->pack))
        return 0;
    out->normalBall = (flags & G64_FLAG_NORMAL_BALL) != 0;
    out->anyBall = (flags & G64_FLAG_ANY_BALL) != 0;
    out->anyWorld = (flags & G64_FLAG_ANY_WORLD) != 0;
    return 1;
}

/* On a joiner: takes the n packs of list as the session's, in their order, in place of the ones this program
   started with: the first is the session's pack and the others its add-ons. */
static void take_list(g64_pack *list, int n) {
    int i;
    g64_pack_free(&pack);
    free_addons();
    packTaken = addonsTaken = 1;
    if (n > 0)
        pack = list[0];
    else {
        memset(&pack, 0, sizeof pack);
        pack.level = pack.start = -1;
    }
    for (i = 1; i < n; i++)
        addons[addonCount++] = list[i];
    for (i = 0; i < n; i++) {
        memset(&list[i], 0, sizeof list[i]);
        list[i].level = -1;
    }
    g64_session_pack_ready(session);
}

void netplay_pack_answer(int yes) {
    if (!packAsking || !session)
        return;
    packAsking = 0;
    if (!yes) {
        fail_connect("you didn't take the host's level pack");
        return;
    }
    if (!wantMask)
        take_list(keptList, g64_session_pack_list(session)->count);
    else if (g64_session_pack_accept_some(session, wantMask) != 0)
        fail_connect("no memory for the host's level pack");
}

/* The packs that came with the program (netplay_set_pack_folder). */
static char packFolder[1024];
void netplay_set_pack_folder(const char *dir) { snprintf(packFolder, sizeof packFolder, "%s", dir ? dir : ""); }

/* The program's own pack with that id. Only packs with the offer's name are read in full. 0, or -1 when it has none. */
static int program_copy(const g64_pack_offer *o, g64_pack *out, char *err, size_t errSize) {
    u8_dir d;
    const char *e;
    int found = 0;
    if (!packFolder[0] || u8_opendir(&d, packFolder) != 0)
        return -1;
    while (!found && (e = u8_readdir(&d)) != NULL) {
        char dir[1024];
        g64_pack head;
        uint8_t *text;
        size_t n = 0;
        int same;
        if (e[0] == '.' || snprintf(dir, sizeof dir, "%s/%s", packFolder, e) >= (int)sizeof dir)
            continue;
        text = g64_pack_file(dir, "pack.txt", G64_PACK_MANIFEST_MAX, &n);
        if (!text)
            continue;
        memset(&head, 0, sizeof head);
        same = g64_pack_parse_manifest(text, n, &head) == 0 && strcmp(head.name, o->name) == 0;
        free(text);
        if (!same || load_pack_dir(dir, out, err, errSize) != 0)
            continue;
        found = memcmp(out->id, o->id, G64_PACK_ID) == 0;
        if (!found)
            g64_pack_free(out);
    }
    u8_closedir(&d);
    return found ? 0 : -1;
}

/* A copy of a pack of this machine's own with the offer's id: its pack, an add-on, or one that came with the program.
   0, or -1 when it has none. */
static int own_copy(const g64_pack_offer *o, g64_pack *out, char *err, size_t errSize) {
    const uint8_t *id = o->id;
    int i;
    if (pack.manifest && !packTaken && ownPackDir[0] && memcmp(pack.id, id, G64_PACK_ID) == 0) {
        if (g64_pack_load(ownPackDir, &gameBanks, out, err, errSize) != 0)
            return -1;
        if (out->lev && g64_pack_check_strict(out, NULL) != NULL) {
            g64_pack_free(out);
            return -1;
        }
        return 0;
    }
    for (i = 0; i < addonCount && !addonsTaken; i++)
        if (memcmp(addons[i].id, id, G64_PACK_ID) == 0)
            return g64_pack_load(addonDirs[i], &gameBanks, out, err, errSize);
    return program_copy(o, out, err, errSize);
}

/* The bytes of one pack of a download: the pack as the offer names it, checked as joiner_pack says. Returns 0, or
   -1 with the message in err. */
static int read_download(const uint8_t *d, const g64_pack_offer *o, g64_pack *got, char *err, size_t errSize) {
    g64_pack_banks banks = gameBanks;
    G64RomBanks *index = NULL;
    char why[200];
    int bad;
    if (o->modelsSize) {
        index = rom_index(0, why, sizeof why);
        if (!index) {
            snprintf(err, errSize, "the host's level pack was refused: %s", why);
            return -1;
        }
        banks.rom = index;
    }
    bad = g64_pack_from_download(d, o->manifestSize + o->levSize + o->scriptSize + o->modelsSize, o->manifestSize,
                                 o->levSize, o->scriptSize, o->modelsSize, o->id, o->name, &banks, got, why,
                                 sizeof why);
    g64_rombanks_free(index);
    if (bad) {
        snprintf(err, errSize, "the host's level pack was refused: %s", why);
        return -1;
    }
    /* The rule for the level file's object ids, on this machine's ROM with the committed tables, as the host ran
       it before its offer. The download passed the strict check above. */
    {
        const char *idWhy;
        size_t at = 0;
        int rule = 0;
        /* A pack of a script alone has no level file, and so no object ids. */
        idWhy = got->lev == NULL ? NULL
                : baseRom       ? g64_pack_check_ids_rom(got, baseRom, baseRomSize, &rule, &at)
                                : "there's no ROM";
        if (idWhy) {
            g64_pack_free(got);
            if (rule == 2)
                snprintf(err, errSize, "the host's level pack was refused: %s (object bank %u)", idWhy, (unsigned)at);
            else if (rule)
                snprintf(err, errSize,
                         "the host's level pack was refused: its level file didn't pass the check of its "
                         "objects: %s (at byte %u)",
                         idWhy, (unsigned)at);
            else
                snprintf(err, errSize, "the host's level pack was refused: its objects couldn't be checked: %s",
                         idWhy);
            return -1;
        }
    }
    return 0;
}

/* The last part of a path: a folder's own name. */
static const char *last_part(const char *path) {
    const char *p = path, *at;
    for (at = path; *at; at++)
        if (*at == '/' || *at == '\\')
            p = at + 1;
    return p;
}

/* A new download takes the place of the older downloads of the same pack (packdir.h). The downloads of the host's
   list stay. So do the folders with the names of this machine's own pack's and add-ons' folders: its own choice
   comes back after the session, and it may be a download. */
static void replace_downloads(const g64_pack *fresh, const g64_pack_list *l) {
    char packs[sizeof packCache + 8], ids[G64_PACK_LIST_MAX][1024];
    const char *keep[G64_PACK_LIST_MAX + 1 + ADDONS_MAX];
    int n = 0, i;
    snprintf(packs, sizeof packs, "%s/packs", packCache);
    for (i = 0; i < l->count; i++)
        if (g64_pack_cache_dir(packCache, l->packs[i].id, ids[i], sizeof ids[i]) == 0)
            keep[n++] = last_part(ids[i]);
    if (ownPackDir[0])
        keep[n++] = last_part(ownPackDir);
    for (i = 0; i < addonDirCount; i++)
        keep[n++] = last_part(addonDirs[i]);
    g64_pack_replace_downloads(packs, fresh->manifest, fresh->manifestSize, keep, n);
}

/* On a joiner, while it waits for the start: the host's offer of its level packs, and the download of the packs
 * that this machine lacks. A pack it has kept from an earlier download, or has itself, is read from its folder and
 * checked in full again. Returns -1 when the session ends here. */
static int joiner_pack(void) {
    const g64_pack_list *l = g64_session_pack_list(session);
    g64_pack_state st = g64_session_pack_state(session);
    char err[260];
    int i;
    /* The host changed its packs while the session waits: the question about the last offer goes. */
    if (g64_session_pack_serial(session) != offerSeen) {
        offerSeen = g64_session_pack_serial(session);
        packAsking = packKept = 0;
        free_kept();
    }
    if (st == G64_PACK_OFFERED && !packAsking) {
        uint8_t ids[G64_PACK_LIST_MAX][G64_PACK_ID], id[G64_PACK_ID];
        if (l->count == 0) {
            /* The host plays without a pack: so does this machine. */
            plog_printf("g64coopdx: the host plays without a level pack; this game does too");
            take_list(NULL, 0);
            return 0;
        }
        /* The list's id must be the one its packs' ids give: the ids are what this machine checks. */
        for (i = 0; i < l->count; i++)
            memcpy(ids[i], l->packs[i].id, G64_PACK_ID);
        g64_pack_list_id((const uint8_t(*)[G64_PACK_ID])ids, l->count, id);
        if (memcmp(id, l->id, G64_PACK_ID) != 0)
            return fail_connect("the host's list of level packs doesn't match its id");
        if (baseRomSize >= 0x0F000000u)
            return fail_connect("the ROM is too large to play the host's level pack with");
        /* The player is asked all the same: the packs change the game. */
        free_kept();
        for (i = 0; i < l->count; i++) {
            const g64_pack_offer *o = &l->packs[i];
            if ((own_copy(o, &keptList[i], err, sizeof err) == 0 ||
                 (packCache[0] && g64_pack_cache_load(packCache, o->id, &gameBanks, &keptList[i], err, sizeof err) == 0)) &&
                strcmp(keptList[i].name, o->name) == 0 && memcmp(keptList[i].id, o->id, G64_PACK_ID) == 0)
                keptMask |= 1u << i;
            else
                g64_pack_free(&keptList[i]);
        }
        wantMask = ((1u << l->count) - 1u) & ~keptMask;
        packKept = wantMask == 0;
        if (packPolicy == PACK_NO) {
            free_kept();
            packKept = 0;
            snprintf(err, sizeof err, "the host plays the level pack \"%s\". Start with --pack and its folder, or with "
                                      "--accept-pack to download it from the host",
                     netplay_offer_name());
            return fail_connect(err);
        }
        packAsking = 1;
        packQuestions++;
        if (packPolicy == PACK_YES)
            netplay_pack_answer(1);
        return cstate == C_FAILED ? -1 : 0;
    }
    if (st == G64_PACK_LOADED) {
        /* Every byte is here, and every byte is untrusted: each pack must read as one, pass the check of its level
           file and the bank check of its models.bin, and be the pack the host named. Its models and the level file's
           object ids must also pass the rules that need this machine's own ROM. */
        const uint8_t *d = g64_session_pack_bytes(session);
        size_t at = 0;
        for (i = 0; i < l->count; i++) {
            const g64_pack_offer *o = &l->packs[i];
            if (!(wantMask >> i & 1))
                continue;
            if (read_download(d + at, o, &keptList[i], err, sizeof err) != 0) {
                free_kept();
                return fail_connect(err);
            }
            at += o->manifestSize + o->levSize + o->scriptSize + o->modelsSize;
        }
        for (i = 0; i < l->count; i++) {
            char why[200];
            if (!(wantMask >> i & 1))
                continue;
            if (!packCache[0] || g64_pack_cache_save(packCache, &keptList[i], why, sizeof why) != 0)
                plog_printf("g64coopdx: the level pack \"%s\" wasn't kept for the next time", keptList[i].name);
            else
                replace_downloads(&keptList[i], l);
            plog_printf("g64coopdx: downloaded the level pack \"%s\" from the host", keptList[i].name);
        }
        take_list(keptList, l->count);
        keptMask = wantMask = 0;
    }
    return 0;
}

/* The rules that need the ROM, on the session's pack before the game is built. models.bin must pass
 * g64_models_check_rom: the pack's models must not hold the ROM's own ids or data. Every object the level file names
 * must be in a bank the level will have (g64_pack_check_level_ids). The retail object banks that models.bin names
 * must have their sprites' textures (g64_pack_check_retail_sprites). The host checked these before it offered the
 * pack, and a joiner checked a download, with the table of bankranges.h. Here the banks' ranges and the level's banks
 * are the game's own, read at power-on (rom_index). The index is built for the check and freed after it. Returns 0
 * when the pack passes. */
static int check_pack_ids_and_models(char *err, size_t errSize) {
    G64RomBanks *index;
    const char *why;
    size_t at = 0;
    g64_level_banks banks;
    int n;
    /* The rule for the level file's object ids needs a level file whose structure passes the check. Every pack
       does: a folder's pack is refused at its load otherwise (load_own_pack), and so is a download. */
    int ids = g64_pack_check_strict(&pack, NULL) == NULL;
    if (!pack.models && !ids)
        return 0;
    index = rom_index(1, err, errSize);
    if (!index)
        return -1;
    why = pack.models ? g64_models_check_rom(pack.models, pack.modelsSize, index, &at) : NULL;
    if (why) {
        g64_rombanks_free(index);
        snprintf(err, errSize, "the level pack's models.bin didn't pass the check: %s (at byte %u)", why,
                 (unsigned)at);
        return -1;
    }
    if (pack.models) {
        unsigned bank;
        why = g64_pack_check_retail_sprites(pack.level, &pack.modelsInfo, index, &bank);
        if (why) {
            g64_rombanks_free(index);
            snprintf(err, errSize, "the level pack's models were refused: %s (object bank %u)", why, bank);
            return -1;
        }
    }
    if (!ids) {
        g64_rombanks_free(index);
        return 0;
    }
    /* The level's banks from the game's own tables, which power-on has read from the ROM. */
    n = g64_level_object_banks_game(pack.level, banks.num, G64_LEVEL_BANKS_MAX);
    if (n < 1 || n > G64_LEVEL_BANKS_MAX) {
        g64_rombanks_free(index);
        snprintf(err, errSize, "the banks of the level pack's level couldn't be read from the game");
        return -1;
    }
    banks.count = (unsigned)n;
    why = g64_pack_check_level_ids(&pack, &banks, g64_rombanks_bank_has, index, &at);
    g64_rombanks_free(index);
    if (why) {
        snprintf(err, errSize, "the level pack's level file didn't pass the check of its objects: %s (at byte %u)",
                 why, (unsigned)at);
        return -1;
    }
    return 0;
}

/* The checks a host runs on its pack before it offers it (host_offer_pack and check_pack_ids_and_models), on the pack
 * in dir, for MODS's CHECK. The pack is read into a copy of its own: the chosen pack stays as it is. A pack made from
 * one of the ROM's levels is checked too: it plays on this machine, and the game reads it all the same. */
int netplay_check_pack(const char *dir, const unsigned char *rom, unsigned long romSize, char *what, size_t whatSize,
                       char *err, size_t errSize) {
    g64_pack p;
    G64RomBanks *index;
    const char *why;
    size_t at = 0;
    int rule = 0;
    memset(&p, 0, sizeof p);
    p.level = -1;
    snprintf(what, whatSize, "OK");
    err[0] = 0;
    /* The files, with the bank check of models.bin. */
    if (g64_pack_load(dir, &gameBanks, &p, err, errSize) != 0) {
        snprintf(what, whatSize, "%s", strstr(err, "models.bin") ? "MODELS" : strstr(err, "level.lev") ? "LEVEL FILE"
                                        : strstr(err, "script")    ? "SCRIPT" : "FILES");
        return -1;
    }
    /* The script's text, as the game reads it at the start. */
    if (p.script && G64LuaCompile((const char *)p.script, (unsigned)p.scriptSize, err, (unsigned)errSize) != 0) {
        snprintf(what, whatSize, "SCRIPT");
        g64_pack_free(&p);
        return -1;
    }
    /* A pack of a script alone has no level file. */
    if (!p.lev) {
        g64_pack_free(&p);
        return 0;
    }
    /* The level file's structure. */
    why = g64_pack_check_strict(&p, &at);
    if (why) {
        snprintf(what, whatSize, "LEVEL FILE");
        snprintf(err, errSize, "the pack's level file doesn't pass the check (%s, at byte %u)", why, (unsigned)at);
        g64_pack_free(&p);
        return -1;
    }
    /* The level file's object ids against the level's banks, then the retail banks' sprites. A copy of a level of the
       ROM has the ROM's own ids. */
    if (g64_pack_rom_level(&p, rom, romSize) < 0) {
        why = rom ? g64_pack_check_ids_rom(&p, rom, romSize, &rule, &at) : "there's no ROM";
        if (why) {
            snprintf(what, whatSize, "%s", rule == 2 ? "SPRITES" : rule ? "OBJECTS" : "ROM");
            if (rule == 2)
                snprintf(err, errSize, "the level pack's models were refused: %s (object bank %u)", why, (unsigned)at);
            else if (rule)
                snprintf(err, errSize, "the level pack's level file didn't pass the check of its objects: %s (at byte %u)",
                         why, (unsigned)at);
            else
                snprintf(err, errSize, "the level pack's objects couldn't be checked: %s", why);
            g64_pack_free(&p);
            return -1;
        }
    }
    /* The rules of models.bin that need the ROM. */
    if (p.models) {
        index = rom_index_of(rom, romSize, 0, err, errSize);
        if (!index) {
            snprintf(what, whatSize, "ROM");
            g64_pack_free(&p);
            return -1;
        }
        why = g64_models_check_rom(p.models, p.modelsSize, index, &at);
        g64_rombanks_free(index);
        if (why) {
            snprintf(what, whatSize, "MODELS");
            snprintf(err, errSize, "the level pack's models.bin didn't pass the check: %s (at byte %u)", why,
                     (unsigned)at);
            g64_pack_free(&p);
            return -1;
        }
    }
    g64_pack_free(&p);
    return 0;
}

int netplay_pack_game_data(const char *dir, const unsigned char *rom, unsigned long romSize) {
    g64_pack p;
    char err[200];
    int r;
    memset(&p, 0, sizeof p);
    p.level = -1;
    if (!rom || g64_pack_load(dir, &gameBanks, &p, err, sizeof err) != 0)
        return -1;
    r = g64_pack_rom_level(&p, rom, romSize) >= 0 || g64_pack_rom_derived(&p, rom, romSize) >= 0;
    g64_pack_free(&p);
    return r;
}

/* Makes the session once the socket is ready: at once in the direct mode, after the relay's answer through it. */
static int make_session(void) {
    if (crelay[0] && !chost) {
        net_addr hostAddr = net_relay_player(0);
        session = g64_session_join(sock, &hostAddr, romHash, myName);
    } else if (crelay[0]) {
        session = g64_session_host(sock, cwanted, romHash, start_level(), cdeadline > 0 ? cdeadline : DEADLINE);
    } else if (cjoin[0]) {
        net_addr to;
        char err[160];
        if (net_resolve(cjoin, G64_DEFAULT_PORT, &to, err, sizeof err) != 0)
            return fail_connect(err);
        session = g64_session_join(sock, &to, romHash, myName);
    } else {
        session = g64_session_host(sock, cwanted, romHash, start_level(), cdeadline > 0 ? cdeadline : DEADLINE);
    }
    if (session) {
        /* The host alone decides whether a save of the canvas plays the canvas's song: canvas.txt is in its folder,
           not in the pack. Every machine then plays the same song. */
        g64_session_set_flags(session, hostFlags | editorFlags | (chost && canvas_pack() ? G64_FLAG_CANVAS_SONG : 0));
        /* The game's seed: any number, the same on every machine from the start on. */
        g64_session_set_seed(session, now_ms() * 2654435761u ^ (uint32_t)(size_t)&hostFlags);
        /* The host's custom options go with the start. A joiner's session takes the host's. */
        g64_session_set_custom(session, chost ? custom_with_christmas(customUse ? customArmed : NULL) : NULL);
        /* A game hosted from the start screen waits for START NOW, also when its room is full. */
        if (chost)
            g64_session_hold_start(session, waitStart);
        uint8_t listId[G64_PACK_ID];
        const char *why;
        list_begin();
        why = list_conflict();
        if (why) {
            char err[200];
            snprintf(err, sizeof err, "the packs can't play together: %s", why);
            return fail_connect(err);
        }
        sessionPack = pack.manifest != NULL;
        g64_session_set_colors(session, myGlove, myBall);
        g64_session_set_build(session, build_hash());
        session_list_id(listId);
        g64_session_set_pack(session, pack.manifest ? listId : NULL);
        if (chost) {
            char err[320];
            if (host_offer_pack(err, sizeof err) != 0)
                return fail_connect(err);
        }
        g64_session_set_name(session, myName);
        g64_session_on_chat(session, on_chat, NULL);
    }
    if (!session) {
        char why[96];
        snprintf(why, sizeof why, "can't start the session (2 to %d players)", G64_SESSION_MAX_PLAYERS);
        return fail_connect(why);
    }
    cstate = C_SESSION;
    cstart = now_ms();
    return 0;
}

static int start_session(const char *join, int hostPort, const char *relay, const char *room, int wanted,
                         int deadline, const uint8_t *rom, size_t romSize, char *err, size_t errSize);

int netplay_start(const char *join, int hostPort, const char *relay, const char *room, int wanted, int deadline,
                  const uint8_t *rom, size_t romSize, char *err, size_t errSize) {
    netplay_cancel();
    custom_take();
    editorFlags = localOnly = inviteState = singleMode = singleBare = singleBareNext = 0;
    singleSlot = -1;
    inviteRelay[0] = 0;
    botMask = 0;
    return start_session(join, hostPort, relay, room, wanted, deadline, rom, romSize, err, errSize);
}

/* The level editor's game has room for this many players: the host and friends who come with the invite. */
#define EDITOR_PLACES 8

int netplay_start_editor(int level, int canvas, const char *packDir, const char *relay, const uint8_t *rom,
                         size_t romSize, char *err, size_t errSize) {
    netplay_cancel();
    waitStart = 0;
    /* The level editor plays with the game's own rules. */
    customArm = 0;
    custom_take();
    if (packDir && packDir[0]) {
        snprintf(editorOwnPack, sizeof editorOwnPack, "%s", ownPackDir);
        editorPackChanged = 1;
        if (netplay_set_pack(packDir, err, errSize) != 0) {
            char why[200];
            netplay_set_pack(editorOwnPack, why, sizeof why);
            editorPackChanged = 0;
            return fail_connect(err);
        }
        if (!pack.lev) {
            char why[200];
            snprintf(err, errSize, "a pack of a script alone has no level to edit");
            netplay_set_pack(editorOwnPack, why, sizeof why);
            editorPackChanged = 0;
            return fail_connect(err);
        }
        level = pack.level;
    } else if (!canvas && pack.manifest) {
        /* EDIT LEVEL edits the game's own level: the player's own pack plays no part, as in LEVEL SELECT. It comes
           back after the game. */
        snprintf(editorOwnPack, sizeof editorOwnPack, "%s", ownPackDir);
        editorPackChanged = 1;
        netplay_set_pack(NULL, err, errSize);
    }
    editorFlags = G64_FLAG_EDIT | (canvas ? G64_FLAG_CANVAS : 0);
    botMask = 0;
    singleMode = singleBare = singleBareNext = 0;
    singleSlot = -1;
    localOnly = 1;
    inviteState = 0;
    snprintf(inviteRelay, sizeof inviteRelay, "%s", relay ? relay : "");
    startAlone = 1;
    netplay_set_start_level(canvas ? G64_CANVAS_LEVEL : level);
    if (start_session(NULL, 0, NULL, NULL, EDITOR_PLACES, 0, rom, romSize, err, errSize) != 0)
        return -1;
    return 0;
}

/* Solo's save file and the game's cartridge id (weemitt's platform.c and g64solo.c). */
int port_solo_save_read(unsigned char *out);
int port_solo_save_reread(unsigned char *out);
void port_solo_save_write(const unsigned char *data);
void port_solo_save_backup(void);
int port_solo_chosis(void);
void G64SoloCartId(char out[4]);

int netplay_save_files(netplay_save_file out[NETPLAY_SAVE_FILES]) {
    unsigned char data[G64_SLOTS_SIZE];
    g64_slot_info info[G64_SLOTS];
    char cart[4];
    int n, i;
    memset(data, 0, sizeof data);
    n = port_solo_save_read(data);
    G64SoloCartId(cart);
    g64_slots_read(data, n > 0 ? (size_t)n : 0, cart, port_solo_chosis(), info);
    for (i = 0; i < NETPLAY_SAVE_FILES; i++) {
        out[i].used = info[i].used;
        snprintf(out[i].name, sizeof out[i].name, "%s", info[i].name);
        out[i].levels = info[i].levels_done;
    }
    return 0;
}

int netplay_save_bits(int slot, unsigned *levels, unsigned *garibs) {
    unsigned char data[G64_SLOTS_SIZE];
    g64_slot_info info[G64_SLOTS];
    char cart[4];
    int n;
    *levels = *garibs = 0;
    if (!netplay_practice() || slot < 0 || slot >= G64_SLOTS)
        return 0;
    memset(data, 0, sizeof data);
    n = port_solo_save_read(data);
    G64SoloCartId(cart);
    g64_slots_read(data, n > 0 ? (size_t)n : 0, cart, port_solo_chosis(), info);
    if (!info[slot].used)
        return 0;
    *levels = info[slot].progress.levels;
    *garibs = info[slot].progress.all_garibs;
    /* A set of the same bits tells whether the file may be written: CHOSIS and a damaged file may not. */
    return n == G64_SLOTS_SIZE && strcmp(info[slot].name, "CHOSIS") != 0;
}

int netplay_save_put(int slot, unsigned levels, unsigned garibs) {
    unsigned char data[G64_SLOTS_SIZE];
    char cart[4];
    if (!netplay_practice())
        return 0;
    memset(data, 0, sizeof data);
    if (port_solo_save_read(data) != G64_SLOTS_SIZE)
        return 0;
    G64SoloCartId(cart);
    if (!g64_slots_set(data, cart, slot, levels, garibs))
        return 0;
    /* The first write since the session's start keeps the file as it was (port_solo_save_backup). */
    port_solo_save_write(data);
    plog_printf("practice: save file %d: levels %08x, all garibs %08x", slot + 1, levels, garibs);
    return 1;
}

int netplay_start_single(int mode, int practice, int slot, int level, const char *packDir, const uint8_t *rom,
                         size_t romSize, char *err, size_t errSize) {
    g64_slot_info info[G64_SLOTS];
    netplay_cancel();
    waitStart = 0;
    custom_take();
    singleMode = 0;
    singleBare = singleBareNext;
    singleBareNext = 0;
    singleSlot = -1;
    if (mode == NETPLAY_SINGLE_PACK) {
        if (!packDir || !packDir[0]) {
            snprintf(err, errSize, "there's no level pack");
            return fail_connect(err);
        }
        snprintf(editorOwnPack, sizeof editorOwnPack, "%s", ownPackDir);
        editorPackChanged = 1;
        if (netplay_set_pack(packDir, err, errSize) != 0) {
            char why[200];
            netplay_set_pack(editorOwnPack, why, sizeof why);
            editorPackChanged = 0;
            return fail_connect(err);
        }
        /* A pack with its own level plays there. A pack of a script alone plays in the game's own levels: at the
           level asked for (the start screen's level page), or else at its start= level, or else at the level that
           HOST GAME's LEVEL bar names. */
        level = pack.lev ? pack.level : level >= 0 ? level : pack.start >= 0 ? pack.start : start_level();
    } else if (mode == NETPLAY_SINGLE_LEVELS || mode == NETPLAY_SINGLE_CHEATS) {
        /* The save file's progress, read now: the session starts with it, and its progress goes back into it. */
        unsigned char data[G64_SLOTS_SIZE];
        char cart[4];
        int n;
        memset(data, 0, sizeof data);
        n = port_solo_save_read(data);
        G64SoloCartId(cart);
        g64_slots_read(data, n > 0 ? (size_t)n : 0, cart, port_solo_chosis(), info);
        if (slot < 0 || slot >= G64_SLOTS) {
            snprintf(err, errSize, "there's no such save file");
            return fail_connect(err);
        }
        /* An empty file plays as a new game: the level gives the progress (g64_start_progress), and nothing is written
           into the file. */
        if (info[slot].used) {
            singleProgress = info[slot].progress;
            singleSlot = slot;
            port_solo_save_backup();
        }
        /* The player's own pack plays no part: the game's own levels are played. */
        if (pack.manifest) {
            snprintf(editorOwnPack, sizeof editorOwnPack, "%s", ownPackDir);
            editorPackChanged = 1;
            netplay_set_pack(NULL, err, errSize);
        }
    } else {
        snprintf(err, errSize, "no such mode");
        return fail_connect(err);
    }
    if (level < 0 || level >= G64_NUM_LEVELS) {
        snprintf(err, errSize, "no such level");
        if (editorPackChanged) {
            char why[200];
            netplay_set_pack(editorOwnPack, why, sizeof why);
            editorPackChanged = 0;
        }
        singleSlot = -1;
        return fail_connect(err);
    }
    singleMode = mode;
    singlePractice = practice != 0;
    editorFlags = 0;
    localOnly = 1;
    inviteState = 0;
    inviteRelay[0] = 0;
    startAlone = 1;
    netplay_set_start_level(level);
    /* Bots play a pack's game only, without the practice tools. */
    botMask = mode == NETPLAY_SINGLE_PACK && !practice && botWanted > 0 ? (1u << botWanted) - 1u : 0;
    if (start_session(NULL, 0, NULL, NULL, botMask && botWanted > 2 ? botWanted : 2, 0, rom, romSize, err, errSize) != 0)
        return -1;
    return 0;
}

int netplay_single(void) { return active || cstate != C_IDLE ? singleMode : 0; }

/* Every game may use cheats, Singleplayer's LEVEL SELECT too, with its cheats off at the start. Only a race of Glod's
   tournament has none. */
int netplay_cheats_offered(void) { return !podCup; }

/* The session's progress goes back into the save file it started from: the level bits and the all-garib bits are
   joined, and the hub's target and level take the larger value (g64_slots_merge). The file is read again first: it
   is the player's, and nothing else of it changes. */
static void single_write_back(const g64_progress *p) {
    g64_progress gained;
    unsigned char data[G64_SLOTS_SIZE];
    char cart[4];
    int n;
    if ((singleMode != NETPLAY_SINGLE_LEVELS && singleMode != NETPLAY_SINGLE_CHEATS) || singleSlot < 0 || !p)
        return;
    /* Only what the session gained: bits that the save editor took from the file in the meantime stay out. */
    gained = *p;
    gained.levels &= ~singleProgress.levels;
    gained.all_garibs &= ~singleProgress.all_garibs;
    memset(data, 0, sizeof data);
    n = port_solo_save_reread(data);
    G64SoloCartId(cart);
    if (n != G64_SLOTS_SIZE || !g64_slots_merge(data, cart, singleSlot, &gained))
        return;
    port_solo_save_write(data);
    plog_printf("g64coopdx: save file %d: progress written: levels %08x, all garibs %08x, hub target %u, hub level %u",
                singleSlot + 1, p->levels, p->all_garibs, p->hub_target, p->hub_level);
}

static int start_session(const char *join, int hostPort, const char *relay, const char *room, int wanted,
                         int deadline, const uint8_t *rom, size_t romSize, char *err, size_t errSize) {
    cerror[0] = 0;
    packAsking = packKept = 0;
    offerSeen = 0;
    if (packTaken) {
        /* The last session's pack was the host's. This session starts with the player's own, or with none. */
        char why[200];
        g64_pack_free(&pack);
        packTaken = 0;
        if (ownPackDir[0] && load_own_pack(why, sizeof why) != 0) {
            snprintf(err, errSize, "%s", why);
            return fail_connect(err);
        }
    }
    if (addonsTaken) {
        char why[200];
        addonsTaken = 0;
        if (load_addons(why, sizeof why) != 0) {
            snprintf(err, errSize, "%s", why);
            return fail_connect(err);
        }
    }
    /* The canvas is no pack of the session's: every machine makes it from its own ROM at the start. The player's own
       pack comes back after the game. */
    if ((editorFlags & G64_FLAG_CANVAS) && pack.manifest) {
        g64_pack_free(&pack);
        packTaken = 1;
    }
    cjoined = 0;
    cstatus[0] = 0;
    chatCount = 0;
    memset(kickNoted, 0, sizeof kickNoted);
    announced = 0;
    netplay_rooms_close();
    romHash = g64_rom_hash(rom, romSize);
    baseRom = rom;
    baseRomSize = romSize;
    cwanted = wanted;
    cdeadline = deadline;
    chost = !join && !room;
    chostPort = hostPort;
    snprintf(crelay, sizeof crelay, "%s", relay ? relay : "");
    snprintf(cjoin, sizeof cjoin, "%s", join ? join : "");
    snprintf(croom, sizeof croom, "%s", room ? room : "");
    soloGame = startAlone && !editorFlags && !join && !relay && hostPort == 0;
    /* The level editor's game opens no network port: its invite does that later (netplay_invite). */
    if (!localOnly && net_init() != 0) {
        snprintf(err, errSize, "the network didn't start");
        return fail_connect(err);
    }
    sock = localOnly ? NULL : net_open(join || relay ? 0 : (uint16_t)hostPort, err, errSize);
    if (!sock && !localOnly)
        return fail_connect(err);
    cstart = now_ms();
    if (relay) {
        net_addr relays[NET_RELAY_ADDRS];
        int count = net_resolve_all(relay, 27065, relays, NET_RELAY_ADDRS, err, errSize);
        if (count < 0)
            return fail_connect(err);
        if (room ? net_relay_join(sock, relays, count, room) : net_relay_host(sock, relays, count)) {
            snprintf(err, errSize, "a room code has %d letters and digits", NET_ROOM_CODE);
            return fail_connect(err);
        }
        cstate = C_RELAY;
        return 0;
    }
    if (make_session() != 0) {
        snprintf(err, errSize, "%s", cerror);
        return -1;
    }
    return 0;
}

int netplay_poll(void) {
    uint32_t t = now_ms();
    if (cstate == C_FAILED)
        return -1;
    if (cstate == C_STARTED)
        return 1;
    if (cstate == C_IDLE)
        return fail_connect("not connecting");
    if (sock)
        net_relay_tick(sock, t);
    if (cstate == C_RELAY) {
        uint8_t d[NET_MAX_DATAGRAM];
        net_addr from;
        /* The relay's own answers are handled inside net_recv; nothing else comes before the room is ready. */
        while (net_recv(sock, &from, d, sizeof d) >= 0) {
        }
        if (net_relay_state(sock) < 0)
            return fail_connect(net_relay_refusal(sock) == 2   ? "that room is full"
                                : net_relay_refusal(sock) == 3 ? "the host has removed you from that room"
                                : net_relay_refusal(sock) == 4 ? "your address has 4 open games"
                                                               : "there's no room with that code");
        if (net_relay_state(sock) == 0) {
            if ((int32_t)(t - cstart) > 15000) {
                char why[300];
                snprintf(why, sizeof why, "no answer from the relay at %s", crelay);
                return fail_connect(why);
            }
            snprintf(cstatus, sizeof cstatus, "Connecting to the relay...");
            return 0;
        }
        if (!croom[0])
            snprintf(croom, sizeof croom, "%s", net_relay_code(sock));
        if (make_session() != 0)
            return -1;
    }
    {
        g64_session_state st = g64_session_poll(session, t, NULL, NULL);
        if (st == G64_SESSION_FAILED)
            return fail_connect(g64_session_error(session));
        /* The relay's word of a ban, for a joiner whose kick message was lost. The relay's word isn't sealed, so
           it counts only once the host has also been silent for three seconds. */
        if (!chost && crelay[0] && net_relay_state(sock) < 0 && g64_session_host_silent(session, t) > 3000)
            return fail_connect("the host has removed you from that room");
        send_ban();
        /* A host that asked for it starts alone; the others join the running game. */
        if (chost && startAlone && st == G64_SESSION_WAITING) {
            g64_session_begin(session);
            st = g64_session_poll(session, t, NULL, NULL);
        }
        announce_room(g64_session_joined(session) < cwanted);
        if (st == G64_SESSION_STARTED) {
            me = g64_session_me(session);
            players = g64_session_players(session);
            clevel = g64_session_level(session);
            cstate = C_STARTED;
            active = 1;
            inLobby = 0;
            return 1;
        }
        /* The session can be made in this same call, a moment after t was read: the difference is signed. */
        if (!chost && !lobbySession && g64_session_me(session) < 1 &&
            (int32_t)(t - cstart) > CONNECT_TIMEOUT_MS)
            return fail_connect("nobody came");
        cjoined = g64_session_joined(session);
        if (!chost && joiner_pack() != 0)
            return -1;
        if (chost && netplay_lobby_lacking() > 0)
            snprintf(cstatus, sizeof cstatus, "%d of %d players are in. %d getting the level pack", cjoined, cwanted,
                     netplay_lobby_lacking());
        else if (chost)
            snprintf(cstatus, sizeof cstatus, "%d of %d players are in", cjoined, cwanted);
        else if (packAsking)
            snprintf(cstatus, sizeof cstatus, "The host plays a level pack.");
        else if (g64_session_pack_state(session) == G64_PACK_LOADING)
            snprintf(cstatus, sizeof cstatus, "Downloading the level pack: %u of %u KB",
                     (unsigned)(g64_session_pack_have(session) / 1024), (unsigned)((netplay_offer_size() + 1023) / 1024));
        else
            snprintf(cstatus, sizeof cstatus, "Waiting for the host to start...");
    }
    return 0;
}

static void keep_last_names(void) {
    /* Who played: the start screen shows them as friends. */
    if (session && players > 0) {
        int p;
        lastCount = 0;
        for (p = 0; p < players && lastCount < LAST_PLAYERS; p++)
            if (p != me && (g64_session_present(session, p) || ((g64_session_start_members(session) >> p) & 1)) &&
                session_name(p)[0])
                snprintf(lastNames[lastCount++], sizeof lastNames[0], "%s", session_name(p));
    }
}

void netplay_cancel(void) {
    keep_last_names();
    /* A host that gives up takes its room off the list. */
    if (session && sock && chost && publicRoom && crelay[0] && cstate != C_STARTED)
        net_relay_announce(sock, build_hash(), cwanted, 0, 0, 0, publicTitle[0] ? publicTitle : myName);
    netplay_rooms_close();
    packAsking = packKept = 0;
    offerSeen = 0;
    free_kept();
    /* The others learn at once that this player has gone, and a host's room closes at the relay at once. */
    if (session && !failed)
        g64_session_bye(session);
    if (sock && chost && crelay[0])
        net_relay_close(sock);
    if (session) {
        g64_session_free(session);
        session = NULL;
    }
    if (sock) {
        net_close(sock);
        sock = NULL;
    }
    /* A player who leaves the waiting room after a game: the session's pack goes, as at a game's end
       (netplay_end). */
    if (inLobby)
        session_pack_end();
    inLobby = lobbySession = 0;
    cstate = C_IDLE;
    active = 0;
}

const char *netplay_wait_status(void) { return cstatus; }
const char *netplay_error(void) { return cerror; }
const char *netplay_room_code(void) { return cstate >= C_SESSION && crelay[0] ? croom : ""; }
int netplay_joined(void) { return cjoined; }
int netplay_level(void) { return clevel; }
int netplay_players(void) { return players; }
int netplay_is_host(void) { return chost; }
int netplay_in_lobby(void) { return inLobby && session && cstate == C_SESSION; }

/* The level editor's invite: the game, which runs alone with no socket, gets one now and a room on the relay. Players
 * then join the running game by the room's code, as any started game takes them. Nothing in the game changes. */
int netplay_can_invite(void) {
    /* A pack that stays on this machine can't go to joiners: the host would refuse them all. */
    return active && !failed && chost && localOnly && inviteState <= 0 && inviteRelay[0] &&
           (!sessionPack || packBlob != NULL);
}

void netplay_invite(void) {
    net_addr relays[NET_RELAY_ADDRS];
    char err[200];
    int count;
    if (!netplay_can_invite())
        return;
    if (net_init() != 0) {
        chat_add(-1, "The network didn't start.");
        inviteState = -1;
        return;
    }
    count = net_resolve_all(inviteRelay, 27065, relays, NET_RELAY_ADDRS, err, sizeof err);
    if (count >= 0 && !sock)
        sock = net_open(0, err, sizeof err);
    if (count < 0 || !sock || net_relay_host(sock, relays, count) != 0) {
        chat_add(-1, count < 0 || !sock ? err : "The relay didn't answer.");
        if (sock) {
            net_close(sock);
            sock = NULL;
        }
        inviteState = -1;
        return;
    }
    cstart = now_ms();
    inviteState = 1;
    plog_printf("g64coopdx: invite: asking the relay at %s for a room", inviteRelay);
}

/* Once a frame: the relay's answer to the invite. */
static void invite_poll(void) {
    uint8_t d[NET_MAX_DATAGRAM];
    net_addr from;
    if (inviteState != 1 || !sock)
        return;
    net_relay_tick(sock, now_ms());
    /* Nothing but the relay's own answers comes before the room is ready. */
    while (net_recv(sock, &from, d, sizeof d) >= 0) {
    }
    if (net_relay_state(sock) == 0 && (int32_t)(now_ms() - cstart) <= 15000)
        return;
    if (net_relay_state(sock) <= 0) {
        chat_add(-1, "The relay didn't answer.");
        net_close(sock);
        sock = NULL;
        inviteState = -1;
        return;
    }
    snprintf(croom, sizeof croom, "%s", net_relay_code(sock));
    snprintf(crelay, sizeof crelay, "%s", inviteRelay);
    g64_session_set_socket(session, sock);
    localOnly = 0;
    inviteState = 2;
    {
        char note[64];
        snprintf(note, sizeof note, "Room code: %s", croom);
        chat_add(-1, note);
    }
    printf("g64coopdx: Room code: %s\n", croom);
    fflush(stdout);
    plog_printf("g64coopdx: invite: room %s is open", croom);
}

int netplay_inviting(void) { return inviteState; }

static int (*waitHook)(void);
void netplay_set_wait_hook(int (*hook)(void)) { waitHook = hook; }

int netplay_connect(const char *join, int hostPort, const char *relay, const char *room, int wanted, int deadline,
                    const uint8_t *rom, size_t romSize, int *level, int *outPlayers, char *err, size_t errSize) {
    int r, lastJoined = 0, shownCode = 0;
    if (relay)
        printf("g64coopdx: connecting to the relay at %s\n", relay);
    else if (join)
        printf("g64coopdx: joining %s\n", join);
    else
        printf("g64coopdx: hosting on UDP port %d for %d players\n", hostPort, wanted);
    fflush(stdout);
    if (netplay_start(join, hostPort, relay, room, wanted, deadline, rom, romSize, err, errSize) != 0)
        return -1;
    while ((r = netplay_poll()) == 0) {
        if (relay && !room && !shownCode && netplay_room_code()[0]) {
            shownCode = 1;
            printf("g64coopdx: hosting for %d players. Room code: %s\n", wanted, netplay_room_code());
            printf("g64coopdx: the others join with --online-join %s\n", netplay_room_code());
            fflush(stdout);
        }
        if (!join && !room && netplay_joined() != lastJoined) {
            lastJoined = netplay_joined();
            printf("g64coopdx: %d of %d players\n", lastJoined, wanted);
            fflush(stdout);
        }
        if (waitHook && waitHook()) {
            netplay_cancel();
            err[0] = 0;
            return NETPLAY_GAVE_UP;
        }
        sleep_ms(10);
    }
    if (r < 0) {
        snprintf(err, errSize, "%s", netplay_error());
        return -1;
    }
    *level = netplay_level();
    *outPlayers = players;
    if (room)
        printf("g64coopdx: joined room %s\n", room);
    printf("g64coopdx: the game starts; you're player %d of %d\n", me + 1, players);
    fflush(stdout);
    return 0;
}

/* On the host, its own player and the host's part talk through a queue, in this program: each message waits until
 * the next netplay_frame. */
#define LOCAL_QUEUE 1024
typedef struct {
    int to_host;
    int player; /* whose message: 0 for the host's own player, or a bot */
    size_t len;
    uint8_t data[1200];
} local_message;
static local_message localQueue[LOCAL_QUEUE];
static int localCount;

static void queue_local(int to_host, int player, const uint8_t *data, size_t len) {
    if (localCount >= LOCAL_QUEUE || len > sizeof localQueue[0].data)
        return;
    localQueue[localCount].to_host = to_host;
    localQueue[localCount].player = player;
    localQueue[localCount].len = len;
    memcpy(localQueue[localCount].data, data, len);
    localCount++;
}

static void flush_local(void) {
    static local_message batch[LOCAL_QUEUE];
    int i, n = localCount;
    /* Handling a message can queue new ones: they wait for the next flush. */
    memcpy(batch, localQueue, sizeof(local_message) * (size_t)n);
    localCount = 0;
    for (i = 0; i < n; i++) {
        int p = batch[i].player;
        if (batch[i].to_host)
            g64_ihost_receive(ihost, p, batch[i].data, batch[i].len);
        else if (p == 0)
            g64_iclient_receive(iclient, batch[i].data, batch[i].len);
        else if (p > 0 && p < G64_SESSION_MAX_PLAYERS && botClient[p])
            g64_iclient_receive(botClient[p], batch[i].data, batch[i].len);
    }
}

/* The session's game messages go to the instances. */
static void on_game(void *user, int from, const uint8_t *data, size_t len) {
    (void)user;
    if (ihost)
        g64_ihost_receive(ihost, from, data, len);
    else if (iclient)
        g64_iclient_receive(iclient, data, len);
}

static void host_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user;
    if (to == 0 || (to > 0 && to < G64_SESSION_MAX_PLAYERS && botClient[to]))
        queue_local(0, to, data, len);
    else
        g64_session_send_game(session, to, data, len);
}

static void bot_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)to;
    queue_local(1, *(const int *)user, data, len);
}

static void client_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user, (void)to;
    if (ihost)
        queue_local(1, 0, data, len);
    else
        g64_session_send_game(session, 0, data, len);
}

/* For tests of the whole program: G64_TEST_EXITS="level:frame:player:type,..." gives weemitt's g64TestExits. Every
 * machine of the session must have the same value. */
static void read_test_exits(void) {
    const char *v = getenv("G64_TEST_EXITS");
    int i = 0;
    while (v && *v && i < TEST_EXITS) {
        G64TestExit t;
        if (sscanf(v, "%d:%d:%d:%d", &t.level, &t.frame, &t.player, &t.type) != 4)
            break;
        g64TestExits[i++] = t;
        v = strchr(v, ',');
        if (v)
            v++;
    }
}

/* The host's self-check. On the host, its own player's game and the host's reference copy of the same instance run
 * in one process. Every 10th confirmed frame, their states must be equal. When they aren't, the log lists where the
 * game's memory differs, as N64 addresses (no contents): the place to look for what isn't deterministic. */
#define CHECK_EVERY 10
#define CHECK_KEEP 4
#define CHECK_REPORTS 5
#define RAM_BYTES 0x1800000u
typedef struct {
    int used, instance;
    uint32_t frame;
    void *state;
} kept_state;
static kept_state kept[CHECK_KEEP];
static unsigned char *ramCopy;
static int reports;

static void on_reference_final(void *user, int instance, uint32_t frame, const void *state) {
    kept_state *k = &kept[(frame / CHECK_EVERY) % CHECK_KEEP];
    (void)user;
    if (frame % CHECK_EVERY != 0 || instance != g64_iclient_instance(iclient) || !k->state)
        return;
    memcpy(k->state, state, engine_state_used(state));
    k->used = 1;
    k->instance = instance;
    k->frame = frame;
}

/* Lists the ranges of the game's memory where two states differ (at most 40, merged across gaps under 16 bytes). */
static void report_difference(const void *reference, const void *local, int instance, uint32_t frame) {
    const unsigned char *ram = engine_ram(engine);
    uint32_t i, start = 0, end = 0, total = 0;
    int ranges = 0, open = 0;
    char line[1024];
    size_t n;
    rb_engine_release();
    engine_load(engine, reference);
    memcpy(ramCopy, ram, RAM_BYTES);
    engine_load(engine, local);
    n = (size_t)snprintf(line, sizeof line, "g64coopdx: self-check: level %d (instance %d), frame %u differs at",
                         g64_iclient_level(iclient), instance, frame);
    for (i = 0; i < RAM_BYTES; i++) {
        if (ram[i] == ramCopy[i])
            continue;
        total++;
        if (open && i - end < 16) {
            end = i + 1;
            continue;
        }
        if (open && ranges < 40 && n < sizeof line - 40)
            n += (size_t)snprintf(line + n, sizeof line - n, " %08x+%u", 0x80000000u + start, end - start);
        if (open)
            ranges++;
        open = 1;
        start = i;
        end = i + 1;
    }
    if (open && ranges < 40 && n < sizeof line - 40)
        n += (size_t)snprintf(line + n, sizeof line - n, " %08x+%u", 0x80000000u + start, end - start);
    if (open)
        ranges++;
    plog_printf("%s; %u bytes in %d ranges", line, total, ranges);
}

static void on_move(void *user, int player, int exit_type, int from_level, int level, int world, uint32_t join,
                    const g64_progress *g) {
    (void)user;
    plog_printf(exit_type < 0 ? "g64coopdx: player %d came into the game (%d): from level %d to level %d (world %d), "
                                "joining at frame %u; progress: levels %08x, all garibs %08x, hub target %u, "
                                "hub level %u, worlds done %02x"
                              : "g64coopdx: player %d took exit type %d: level %d to level %d (world %d), joining at "
                                "frame %u; "
                "progress: levels %08x, all garibs %08x, hub target %u, hub level %u, worlds done %02x",
                player + 1, exit_type, from_level, level, world, join, g->levels, g->all_garibs, g->hub_target,
                g->hub_level, g->worlds_done);
    single_write_back(g);
}

/* A test: G64_TEST_HASH=N prints the hash of the local game's state at its confirmed frame N, in the first game of
   each online game (tests/rom/menu.py). */
static long testHashAt = -2;
static int testHashDone;

static void on_local_final(void *user, int instance, uint32_t frame, const void *state) {
    kept_state *k = &kept[(frame / CHECK_EVERY) % CHECK_KEEP];
    const rb_game_ops *ops = rb_engine_ops(engine);
    (void)user;
    if (testHashAt == -2)
        testHashAt = getenv("G64_TEST_HASH") ? atol(getenv("G64_TEST_HASH")) : -1;
    if (testHashAt >= 0 && !testHashDone && frame == (uint32_t)testHashAt) {
        testHashDone = 1;
        printf("g64coopdx: test hash: %s frame %u: %016llx\n", ihost ? "host" : "join", frame,
               (unsigned long long)ops->hash_state(state));
        fflush(stdout);
    }
    if (!ihost)
        return;
    if (frame % CHECK_EVERY != 0 || reports >= CHECK_REPORTS || !k->used || k->instance != instance ||
        k->frame != frame || !ramCopy)
        return;
    k->used = 0;
    if (ops->hash_state(k->state) == ops->hash_state(state))
        return;
    reports++;
    report_difference(k->state, state, instance, frame);
}

/* The local player's input delay (netplay_set_input_delay). */
#define INPUT_DELAY 1
static int inputDelay = INPUT_DELAY;

void netplay_set_input_delay(int frames) { inputDelay = frames < 0 ? 0 : frames > 8 ? 8 : frames; }
int netplay_input_delay(void) { return inputDelay; }
int netplay_host_normal_ball(void) { return (hostFlags & G64_FLAG_NORMAL_BALL) != 0; }
int netplay_host_any_ball(void) { return (hostFlags & G64_FLAG_ANY_BALL) != 0; }

/* The sound (sound.h, soundout.h): the reader of the local game's sound table, and the game it last read. */
static g64_sound *sound;
static int soundInstance = -1, soundMoved;
static int soundVolumes[3] = {-1, -1, -1};
/* 1 while the sound is quieter for a stopped game (duck_sound). */
static int soundDucked;
static int prSoundKey = -1; /* the practice menu's mutes as last applied */
static int pr_sound_mutes(void);

/* The basketball mode's arena sound (soundout_crowd, crowdsound.h): what the last read of the match showed. */
static g64_crowd_read crowdRead;

/* Once per window frame, with the local game's newest frame in the globals. on is 0 when there's no game to read. */
static void crowd_frame(int on) {
    int phase, kind, p, team, value, frame, n, i, kinds[4], sides[4];
    if (!on || !G64HoopsRunning()) {
        soundout_crowd(0, 0);
        memset(&crowdRead, 0, sizeof crowdRead);
        return;
    }
    phase = G64HoopsPhase();
    kind = G64HoopsEvent(&p, &team, &value, &frame);
    soundout_crowd(1, g64_crowd_murmur_level(phase));
    n = g64_crowd_decide(&crowdRead, phase, kind, team, value, frame, G64HoopsScore(1) > G64HoopsScore(0) ? 1 : -1, kinds,
                         sides);
    for (i = 0; i < n; i++)
        soundout_crowd_event(kinds[i], sides[i]);
}

/* Glod's race sound (soundout_pod, podsound.h): what the last read of the race showed. */
static g64_podsnd_read podRead;
/* A watched race (podwatch.h): 1 while this machine's director runs, and the pod and the lens of its last view. */
static int podWatchOn, podWatchFocus = -1, podWatchFov = 60;
void G64PodWatchSet(int pod, int fov);

/* Once per window frame, with the local game's newest frame in the globals. on is 0 when there's no game to read. */
static void pod_sound_frame(int on, int player) {
    int w[13], kinds[4], n, i;
    g64_podsnd_mix m;
    memset(&m, 0, sizeof m);
    /* A watcher hears the pod of the last view. The view's load took the game's note of it away. */
    if (on && podWatchOn)
        G64PodWatchSet(podWatchFocus, podWatchFov);
    if (!on || !G64PodSound(player, w)) {
        soundout_pod(&m);
        memset(&podRead, 0, sizeof podRead);
        return;
    }
    m.running = 1;
    m.speed = w[4];
    m.boost = w[5];
    m.damage = w[6];
    m.fire = w[7];
    m.heat = w[8];
    m.repair = w[9];
    m.nearGain = w[10];
    m.nearPitch = w[11];
    m.nearPan = w[12];
    soundout_pod(&m);
    n = g64_podsnd_decide(&podRead, w[0], w[1], w[2], w[3], kinds);
    for (i = 0; i < n; i++)
        soundout_pod_event(kinds[i]);
}

void netplay_set_volumes(int master, int music, int effects) {
    if (master == soundVolumes[0] && music == soundVolumes[1] && effects == soundVolumes[2])
        return;
    soundVolumes[0] = master;
    soundVolumes[1] = music;
    soundVolumes[2] = effects;
    soundDucked = 0;
    prSoundKey = -1;
    soundout_volumes(master, music, effects);
}

/* Solo's sound. Solo's game runs in this program, without the engine's instances: it is the local game, and its
   player is player 0. The start screen set the volumes behind netplay_set_volumes's back. */
void netplay_solo_sound_begin(void) {
    soundtable_enable(1);
    soundVolumes[0] = soundVolumes[1] = soundVolumes[2] = -1;
    if (!sound && soundout_open(port_rom, port_rom_size) == 0)
        sound = g64_sound_new(soundout_backend());
    g64_sound_game_mix(sound, 1);
}

/* 1 while the studio's timeline is paused and its effects are stopped (netplay_studio_sound_pause). */
static int soundPaused;

void netplay_solo_sound_frame(int master, int music, int effects) {
    if (!sound || active)
        return;
    soundPaused = 0;
    netplay_set_volumes(master, music, effects);
    g64_sound_update(sound, 0);
    soundout_tick();
}

void netplay_studio_sound_pause(void) {
    if (!sound || active)
        return;
    if (!soundPaused) {
        /* The reader forgets what played: a seek can take the table back, and the frames played again then sound
           again. The song isn't an effect, so it goes on. */
        g64_sound_reset(sound);
        soundPaused = 1;
    }
    soundout_tick();
}

void netplay_studio_sound_resume(void) {
    if (!sound || active || !soundPaused)
        return;
    /* The reader takes the paused frame's table as played, with no one-shot. The loops and the voices of that frame
       start again: the game goes on with them. The next frame's one-shots then play. */
    g64_sound_update(sound, 0);
    soundPaused = 0;
}

static void practice_start(void);
int netplay_begin(Engine *e, char *err, size_t errSize) {
    uint32_t deadline = (uint32_t)g64_session_deadline(session);
    engine = e;
    gameNumber = g64_session_game(session);
    pauseLobby = lobbyCame = 0;
    read_test_exits();
    boot = malloc(engine_state_size(e));
    viewState = malloc(engine_state_size(e));
    if (!boot || !viewState) {
        snprintf(err, errSize, "out of memory");
        return -1;
    }
    /* The engine holds the state right after power-on (platform.c calls port_game_boot when online). Power-on sets the
       game's variables, so every player's colors go in after it, and the saved state holds them. */
    netplay_apply_colors();
    /* The game records its sound in its sound table from the start: every game built from this state does. */
    soundtable_enable(1);
    engine_save(e, boot);
    if (soundout_open(port_rom, port_rom_size) == 0)
        sound = g64_sound_new(soundout_backend());
    g64_sound_game_mix(sound, 0);
    /* The host's rule for the ball, before any game is built. */
    g64_instances_any_ball(netplay_any_ball());
    g64_instances_one_world(!netplay_any_world());
    g64_instances_single(singleMode != 0);
    g64_instances_bots(botMask);
    /* The host's custom options, from the start message on a joiner. */
    g64_instances_custom(g64_session_custom(session));
    memcpy(customShown, g64_session_custom(session), sizeof customShown);
    practice_start();
    /* The pack's level file, script and models go after the ROM's bytes in a buffer of this program's own, and the
       game reads its ROM from there: the level's loader then finds the file as it finds the ROM's. The host has
       checked that every player has the same pack. */
    g64_instances_pack(-1, 0, 0);
    g64_instances_boss_free(-1, 0, 0);
    g64_instances_nonstop(0);
    soundout_crossfade(0);
    nonstopFlash = flashAlpha = flashGone = 0;
    flashLevel = -2;
    g64_instances_pack_script(0, 0);
    scriptNameCount = 0;
    g64_instances_pack_models(0, 0, 0, 0);
    g64_instances_canvas(netplay_canvas() || canvas_song(), g64_session_seed(session));
    if (canvas_song())
        plog_printf("g64coopdx: a save of the canvas: the canvas's song, song seed %08x",
                    (unsigned)g64_session_seed(session));
    /* Singleplayer's LEVEL SELECT and CHEATS start with the save file's progress. */
    g64_instances_start_progress(singleSlot >= 0 ? &singleProgress : NULL);
    if (netplay_canvas()) {
        /* The level editor's canvas: level 38 without its boss, from this machine's own ROM. It takes level 38's
           place as a pack's level does. No machine sends it: every machine makes the same from the same ROM. */
        uint8_t *lev = NULL;
        size_t levSize = 0;
        const char *why = g64_canvas_level(baseRom, baseRomSize, &lev, &levSize);
        char perr[200];
        g64_pack_free(&pack);
        packTaken = 1;
        if (why || g64_pack_make(G64_CANVAS_NAME, G64_CANVAS_LEVEL, lev, levSize, NULL, 0, NULL, 0, &gameBanks, &pack,
                                 perr, sizeof perr) != 0) {
            snprintf(err, errSize, "the canvas couldn't be made: %s", why ? why : perr);
            free(lev);
            return -1;
        }
        free(lev);
        plog_printf("g64coopdx: the canvas: level %d without its boss, %u bytes, song seed %08x", G64_CANVAS_LEVEL,
                    (unsigned)pack.levSize, (unsigned)g64_session_seed(session));
    }
    if (pack.manifest && (!baseRom || baseRomSize >= 0x0F000000u)) {
        /* The other machines play the pack: this one must not start without it. */
        snprintf(err, errSize, "the ROM is too large to play a level pack with");
        return -1;
    }
    if (pack.lev && check_pack_ids_and_models(err, errSize) != 0)
        return -1;
    if (pack.manifest) {
        g64_pack_layout l;
        g64_boss_free arenas;
        size_t arenasAt, hallAt = 0, addonsSize = 0;
        uint8_t *hall = NULL;
        size_t hallSize = 0;
        unsigned scriptAt[G64_PACK_LIST_MAX], scriptSize[G64_PACK_LIST_MAX];
        int i, scripts = 0;
        g64_pack_layout_of(&pack, baseRomSize, &l);
        memset(&arenas, 0, sizeof arenas);
        if (pack.bossesOff) {
            /* bosses=off: the boss arenas without their bosses, from this machine's own ROM, after the pack's parts.
               No machine sends them: every machine makes the same from the same ROM. */
            const char *why = g64_boss_free_make(baseRom, baseRomSize, pack.lev ? pack.level : -1, &arenas);
            if (why) {
                snprintf(err, errSize, "the boss arenas couldn't be made: %s", why);
                return -1;
            }
        }
        if (pack.nonstop) {
            /* nonstop=: the super-wayroom, made from this machine's own ROM, takes level 8's place. No machine sends
               it: every machine makes the same from the same ROM. */
            char ierr[200];
            G64RomBanks *index = rom_index_of(baseRom, baseRomSize, 1, ierr, sizeof ierr);
            const char *why = index ? g64_nonstop_level(baseRom, baseRomSize, g64_rombanks_bank_has, index, &hall,
                                                        &hallSize)
                                    : ierr;
            g64_rombanks_free(index);
            if (why) {
                g64_boss_free_release(&arenas);
                snprintf(err, errSize, "the super-wayroom couldn't be made: %s", why);
                return -1;
            }
        }
        arenasAt = (l.size + 7) & ~(size_t)7;
        hallAt = arenas.count ? (arenasAt + arenas.dataSize + 7) & ~(size_t)7 : arenasAt;
        for (i = 0; i < addons_playing(); i++)
            addonsSize += addons[i].scriptSize;
        free(packRom);
        packRom = malloc((hall ? hallAt + hallSize : arenas.count ? arenasAt + arenas.dataSize : l.size) + addonsSize);
        if (!packRom) {
            free(hall);
            g64_boss_free_release(&arenas);
            snprintf(err, errSize, "out of memory");
            return -1;
        }
        memcpy(packRom, baseRom, baseRomSize);
        g64_pack_layout_fill(&pack, &l, packRom);
        if (arenas.count) {
            memset(packRom + l.size, 0, arenasAt - l.size);
            memcpy(packRom + arenasAt, arenas.data, arenas.dataSize);
            for (i = 0; i < arenas.count; i++)
                g64_instances_boss_free(arenas.level[i], (unsigned)(arenasAt + arenas.at[i]),
                                        (unsigned)arenas.size[i]);
            plog_printf("g64coopdx: the level pack has bosses=off: %d boss arenas without their bosses",
                        arenas.count);
            l.size = arenasAt + arenas.dataSize;
            g64_boss_free_release(&arenas);
        }
        if (hall) {
            memset(packRom + l.size, 0, hallAt - l.size);
            memcpy(packRom + hallAt, hall, hallSize);
            g64_instances_pack(G64_NONSTOP_LEVEL, (unsigned)hallAt, (unsigned)hallSize);
            g64_instances_nonstop(pack.nonstop);
            soundout_crossfade(1);
            nonstopFlash = !localOnly;
            plog_printf("g64coopdx: the level pack plays Non-stop (%s): the super-wayroom of %u bytes takes the place "
                        "of level %d",
                        pack.nonstop == G64_PACK_NONSTOP_STRAIGHT ? "straight" : "wayroom", (unsigned)hallSize,
                        G64_NONSTOP_LEVEL);
            l.size = hallAt + hallSize;
            free(hall);
        }
        if (l.texSize) {
            /* The game loads the pack's own banks in the pack's level (weemitt's g64packbanks.c). */
            g64_instances_pack_models((unsigned)l.texAt, (unsigned)l.texSize, (unsigned)l.objAt, (unsigned)l.objSize);
            plog_printf("g64coopdx: the level pack has models: a texture bank of %u bytes and an object bank of %u "
                        "bytes",
                        (unsigned)l.texSize, (unsigned)l.objSize);
        }
        if (pack.models && (pack.modelsInfo.numTex || pack.modelsInfo.numObj)) {
            /* The retail banks it names: each machine loads them from its own ROM, which the hello showed is the
               host's. */
            g64_instances_pack_retail(pack.modelsInfo.flags & 1, pack.modelsInfo.tex, pack.modelsInfo.numTex,
                                      pack.modelsInfo.obj, pack.modelsInfo.numObj);
            plog_printf("g64coopdx: the level pack names %u retail texture banks and %u retail object banks",
                        (unsigned)pack.modelsInfo.numTex, (unsigned)pack.modelsInfo.numObj);
        }
        /* The pack's script, after the level file, then the add-ons' scripts at the buffer's end. Every game runs
           them from its start, in this order. */
        if (pack.script) {
            scriptAt[scripts] = (unsigned)l.scriptAt;
            scriptSize[scripts++] = (unsigned)pack.scriptSize;
            plog_printf("g64coopdx: the level pack has a script of %u bytes", (unsigned)pack.scriptSize);
        }
        for (i = 0; i < addons_playing(); i++) {
            memcpy(packRom + l.size, addons[i].script, addons[i].scriptSize);
            scriptAt[scripts] = (unsigned)l.size;
            scriptSize[scripts++] = (unsigned)addons[i].scriptSize;
            l.size += addons[i].scriptSize;
            plog_printf("g64coopdx: the add-on \"%s\" has a script of %u bytes", addons[i].name,
                        (unsigned)addons[i].scriptSize);
        }
        g64_instances_pack_scripts(scriptAt, scriptSize, scripts);
        /* The packs' names in the scripts' order, for the chat's line when a script stops (stop_line). */
        scriptNameCount = 0;
        if (pack.script)
            snprintf(scriptNames[scriptNameCount++], sizeof scriptNames[0], "%s", pack.name);
        for (i = 0; i < addons_playing(); i++)
            snprintf(scriptNames[scriptNameCount++], sizeof scriptNames[0], "%s", addons[i].name);
        engine_set_rom(e, packRom, (unsigned long)l.size);
        packRomSize = l.size;
        /* A pack of a script alone takes no level's place: its script plays in the game's own levels. */
        if (pack.lev)
            g64_instances_pack(pack.level, (unsigned)baseRomSize, (unsigned)pack.levSize);
        if (pack.lev)
            plog_printf("g64coopdx: level pack \"%s\" takes the place of level %d", pack.name, pack.level);
        else
            plog_printf("g64coopdx: level pack \"%s\" is a script for the game's own levels", pack.name);
    }
    custom_by_pack();
    /* Non-stop in Single Player: the session runs on this machine alone, and a level change waits 2 frames. With
       no input delay, the host confirms a frame in the same pass in which this machine sends its input for that
       frame, and the host ticks first. A deadline of 1 frame confirms every frame without the player's input. */
    if (localOnly && pack.manifest && pack.nonstop)
        deadline = 2;
    {
        /* The first game has the players who were in at the start, with their colors. A player who comes later
           has no game at first: the host's move brings it. */
        uint32_t colors[16][2];
        unsigned members = g64_session_start_members(session);
        int p;
        memset(colors, 0, sizeof colors);
        for (p = 0; p < players && p < 16; p++)
            g64_session_start_colors(session, p, &colors[p][0], &colors[p][1]);
        /* The bots are in from the start. */
        members |= botMask & ((1u << players) - 1u);
        if (me == 0) {
            ihost = g64_ihost_new_with(e, boot, players, members, colors, clevel, deadline, host_send, NULL);
            if (!ihost) {
                snprintf(err, errSize, "can't start the host's instances");
                return -1;
            }
            /* Only the level editor's game has edit mode. The host enforces it for every player. */
            g64_ihost_set_edit(ihost, netplay_editor());
            /* A host that offers no cheats refuses them, its own too. */
            g64_ihost_set_cheats(ihost, netplay_cheats_offered());
            /* Practice's reset and savestates: Singleplayer's one-player sessions only. A game without the practice
               tools keeps the reset for /reload. */
            g64_ihost_set_practice(ihost, singleMode != 0);
            /* The options of the pack's script, then those of each add-on's: the pack's script, if it has one, is script
               0. The scripts read them each frame. */
            memset(sessionOptions, 0, sizeof sessionOptions);
            memset(sessionValues, 0, sizeof sessionValues);
            session_options(0, (const char *)pack.script, pack.script ? pack.scriptSize : 0,
                            addonFirst ? addonOptionValues[0] : optionValues,
                            addonFirst ? addonOptionsSet[0] : optionsSet);
            for (p = 0; p < addons_playing(); p++)
                session_options(p + (pack.script ? 1 : 0), (const char *)addons[p].script, addons[p].scriptSize,
                                addonOptionValues[p + addonFirst], addonOptionsSet[p + addonFirst]);
            podChanged = 0;
            for (p = 0; p < players && p < G64_SESSION_MAX_PLAYERS; p++) {
                seenEpoch[p] = g64_session_epoch(session, p);
                inNoted[p] = (int)((members >> p) & 1);
                dropped[p] = 0;
            }
        }
        /* Who is in now: a player who comes later isn't told of everyone who came before. */
        seenPresent = 0;
        for (p = 0; p < players; p++)
            seenPresent |= (unsigned)g64_session_present(session, p) << p;
        iclient = g64_iclient_new_with(e, boot, players, members, colors, me, clevel, WINDOW, deadline, client_send,
                                       NULL);
        if (iclient)
            g64_iclient_on_forge_ack(iclient, forge_ack, NULL);
        for (p = 1; iclient && ihost && p < players && p < G64_SESSION_MAX_PLAYERS; p++)
            if ((botMask >> p) & 1) {
                botId[p] = p;
                botClient[p] = g64_iclient_new_with(e, boot, players, members, colors, p, clevel, WINDOW, deadline,
                                                    bot_send, &botId[p]);
            }
        forge_reset();
        forgeInstance = -1;
        /* The level editor starts in edit mode. The enter waits until the game lets the player edit. */
        forge_start_editing(netplay_editor());
    }
    {
        /* A test: G64_TEST_NO_START=1 makes the program's first game fail to start here, after the host's instances
           are made (tests/rom/menu.py). */
        static int failedOnce;
        if (iclient && !failedOnce && getenv("G64_TEST_NO_START")) {
            failedOnce = 1;
            g64_iclient_free(iclient);
            iclient = NULL;
        }
    }
    if (!iclient) {
        snprintf(err, errSize, "can't start the game");
        return -1;
    }
    /* The level editor alone has no input delay: nobody else's input can come late. */
    g64_iclient_set_input_delay(iclient, localOnly ? 0 : inputDelay);
    if (ihost) {
        int i;
        ramCopy = malloc(RAM_BYTES);
        for (i = 0; i < CHECK_KEEP && ramCopy; i++)
            kept[i].state = malloc(engine_state_size(e));
        g64_ihost_on_final(ihost, on_reference_final, NULL);
        g64_ihost_on_move(ihost, on_move, NULL);
    }
    g64_iclient_on_final(iclient, on_local_final, NULL);
    testHashDone = 0;
    plog_printf("g64coopdx: build %s", netplay_build());
    {
        static const char *const singleNames[] = {"", ", singleplayer: level select", ", singleplayer: cheats",
                                                  ", singleplayer: level pack"};
        char single[64] = "";
        if (singleMode > 0 && singleMode <= NETPLAY_SINGLE_PACK)
            snprintf(single, sizeof single, "%s%s", singleNames[singleMode], singleSlot >= 0 ? ", save file " : "");
        if (singleSlot >= 0)
            snprintf(single + strlen(single), sizeof single - strlen(single), "%d", singleSlot + 1);
        plog_printf("g64coopdx: player %d of %d, level %d, deadline %u, input delay %d%s%s", me + 1, players, clevel,
                    deadline, localOnly ? 0 : inputDelay, netplay_editor() ? ", level editor" : "", single);
    }
    {
        /* The custom options that differ from their defaults, as custom.txt names them. */
        const short *cv = g64_session_custom(session);
        char line[600] = "";
        int i;
        for (i = 0; cv && i < G64C_COUNT; i++)
            if (cv[i] != g64CustomDefs[i].def)
                snprintf(line + strlen(line), sizeof line - strlen(line), " %s=%d", g64CustomDefs[i].key, cv[i]);
        plog_printf("g64coopdx: custom options:%s", line[0] ? line : " default");
    }
    {
        int p;
        for (p = 0; p < players && p < 16; p++)
            plog_printf("g64coopdx: player %d's colors: glove %07x, ball %07x", p + 1, g64PlayerColor[p][0],
                        g64PlayerColor[p][1]);
    }
    return 0;
}

/* Counts the online games that netplay_end has ended. */
static int levelGeneration;

/* Smoothing of the other gloves. A correction after a wrong prediction moves another glove at once. The drawn glove
 * keeps the old place, and the gap closes over a few frames: offset is the gap still to close, per player. Only the
 * drawn picture changes, never the game. */
#define SMOOTH_KEEP 0.7f    /* the part of the gap that remains after each game frame */
#define SMOOTH_LIMIT 400.0f /* a larger jump is a real move (a respawn): it isn't smoothed */
static float before[G64_SESSION_MAX_PLAYERS][3], offset[G64_SESSION_MAX_PLAYERS][3];
static int haveBefore[G64_SESSION_MAX_PLAYERS];
static float corrected; /* the distance corrections moved other gloves since the last status line */
static rb_engine_game *smoothGame;

/* Where each other player's glove is in the local game's newest frame. */
static void read_positions(rb_engine_game *game, float pos[][3], int *have) {
    int p;
    rb_engine_game_enter(game);
    for (p = 0; p < players && p < G64_SESSION_MAX_PLAYERS; p++)
        have[p] = p != me && G64PlayerPosition(p, &pos[p][0], &pos[p][1], &pos[p][2]);
}

/* After the messages: the newest frame again. A glove that moved since before was moved by a correction. */
static void measure_corrections(void) {
    rb_engine_game *game = g64_iclient_game(iclient);
    float after[G64_SESSION_MAX_PLAYERS][3];
    int have[G64_SESSION_MAX_PLAYERS], p, k;
    if (!game || game != smoothGame) {
        memset(offset, 0, sizeof offset);
        memset(haveBefore, 0, sizeof haveBefore);
        smoothGame = game;
        return;
    }
    read_positions(game, after, have);
    for (p = 0; p < players && p < G64_SESSION_MAX_PLAYERS; p++) {
        float d[3], len2 = 0;
        if (!have[p] || !haveBefore[p]) {
            memset(offset[p], 0, sizeof offset[p]);
            continue;
        }
        for (k = 0; k < 3; k++) {
            d[k] = before[p][k] - after[p][k];
            len2 += d[k] * d[k];
        }
        if (len2 > SMOOTH_LIMIT * SMOOTH_LIMIT) {
            memset(offset[p], 0, sizeof offset[p]);
            continue;
        }
        for (k = 0; k < 3; k++)
            offset[p][k] += d[k];
        corrected += sqrtf(len2);
    }
}

/* A test: G64_TEST_VIEW_HASH=FROM-TO prints port_hash_ram() for each game frame in the range, right after the view's
   state is saved and again right after it is loaded back (tests/rom/pause_window.py). The two must be equal: the load
   puts back everything that the view's draw wrote (the pane, the overlays' list, the text). It does not show that the
   draw writes nothing. The pause menu's own state (pauseRamp, the lists' choices) is in statics outside port_ram.
   The second line also gives how many strings the game's text buffer dropped in the view's draw. */
static int viewHashFrame = -1;
static int view_hash_wanted(uint32_t frame) {
    const char *v = getenv("G64_TEST_VIEW_HASH");
    unsigned from, to;
    return v && sscanf(v, "%u-%u", &from, &to) == 2 && frame >= from && frame <= to;
}

/* Puts the game back from the local player's view (netplay_frame) to the state the local game left. */
static void restore_view(void) {
    if (viewPending) {
        /* The count of dropped strings is in the game's data: it is read before the load puts it back. */
        int dropped = viewHashFrame >= 0 ? G64FontDropped(0) : 0;
        engine_load(engine, viewState);
        viewPending = 0;
        if (viewHashFrame >= 0) {
            printf("g64coopdx: view hash after frame %d: %08x, dropped %d\n", viewHashFrame, port_hash_ram(), dropped);
            fflush(stdout);
            viewHashFrame = -1;
        }
    }
}

/* ---- Practice (docs/console-faithful.md, milestone 8): the tools of Singleplayer's one-player sessions. Plain
   solo (CONTINUE, NEW GAME) doesn't run through here: no tool reaches it. */
static g64_practice_gate practiceGate;
/* The frame log (milestone 13; prtools.h). Each drawn view that shows a new game frame adds an entry: the controller
   as the game read it on that frame, and the glove's state from the view before, which is the state at the frame's
   start. */
static struct {
    pr_frame_entry entries[PR_FRAME_LOG];
    uint32_t count;
    int lastFrame, have, glove[4];
    uint16_t msgs;
} prLog;
/* The timing strip's counts (milestone 13): frames drawn, game frames run, drawn frames with a new game frame, a
   game frame since the last draw, the game's counters (G64PracticeCounters) and the level starts. */
static struct {
    uint16_t draws, msgs, swaps;
    int ran, counters[6];
    uint8_t levelStarts;
} prStrip;
/* The practice menu (milestone 11), after the pause menu's code. */
static G64Inspect prInspect;
static int prInspectHave, prHold;
static void pr_session_start(void);
static void pr_menu_values(void);
static void pr_input_step(uint16_t *buttons, int8_t *stickX, int8_t *stickY, int *ownPress);
static void pr_record_step(rb_input *in, int ownPress);
static void pr_record_check(void);
static void pr_level_frame(void);
static void pr_timer_frame(int ran);
static void pr_tools_frame(void);
static int prSpawnWatch, prSpawnHave;
static unsigned char prSpawnFits[G64_SPAWN_KINDS];
static char prSpawnNames[G64_SPAWN_KINDS][20];
static void pr_view_set(void);
static void pr_view_told(void);
static void pr_coll_info_draw(pr_draw *d);
static void prf_tick(void);
static void pr_memory_snapshot(void);
static G64ToolsView prTools;
static int prToolsHave;
static int prLivesWant, prHealthWant;
static void pr_test_log(void);
static int practiceHeld, practiceMenuStop, practiceSlot, practiceHud;

/* What a practice request waits for: a save, a load, or a new game of a level (a reset, a warp, Level select). Each is
   a session event that the host puts on a later frame. With frame advance on, the gate lets frames run until it has
   happened, or for PR_WAIT_FRAMES at most. text is the message to show then. */
enum { PR_WAIT_NONE, PR_WAIT_SAVE, PR_WAIT_LOAD, PR_WAIT_LEVEL };
#define PR_WAIT_FRAMES 10
static struct {
    int what, frames, instance;
    unsigned count; /* the slots' saves or loads when it has happened */
    char text[32];
} prWait;
static void pr_wait_for(int what);
static netplay_practice_info practiceInfo;
static int practiceTold = -1;

/* ---- Practice's second pass (docs/console-faithful.md, milestone 10): the lag counter, the tries and their best
   times, the ghost, the random numbers, Inspect and the trainers. They only read the local game's view, or ask the
   host for a session event. */

/* A try: the play of a level from its start in one instance. It is modified when a load, a cheat, a checkpoint,
   frame advance, slow motion, the random number tools or a scale other than the normal one touch it: then its time
   doesn't count. The host learns of a level's end later than this machine plays it, so the last few tries are kept.
   Each keeps the glove's place on each frame for the ghost. */
#define TRIES 3
typedef struct {
    int used, instance, level, modified;
    char why[16];
    g64_ghost *path;
} practice_try;
static practice_try tries[TRIES];
static int tryNow = -1;
static int practiceLag, practiceStepped, finishSeen;
static g64_bests bests;
static g64_ghost *ghost; /* the best run's ghost of the level played now, or count 0 */
static int ghostOn = 1, ghostShows;
static float ghostPos[3];
static int lastLevel = -1, lastFrames, lastBest, lastModified;
static G64Inspect inspectNow;
static int inspectOn, inspectHave;

int settings_folder(char *out, int size);
static int game_stopped(void);
static void practice_log(const char *what);
int G64Level(void);

/* The pack's name for the best times and ghosts: "" for the game's own levels. */
static const char *practice_pack(void) {
    const char *name = netplay_pack_name();
    return g64_practice_pack_ok(name) ? name : "";
}

static void practice_file(char *out, size_t size, const char *name) {
    char folder[1024];
    if (settings_folder(folder, sizeof folder) != 0)
        folder[0] = 0;
    snprintf(out, size, "%s%s", folder, name);
}

/* The whole file into a new buffer, with a 0 after it, or NULL. */
static unsigned char *read_whole(const char *path, size_t max, size_t *len) {
    FILE *f = u8_fopen(path, "rb");
    unsigned char *d;
    long n;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || (size_t)n > max || fseek(f, 0, SEEK_SET) != 0 ||
        !(d = malloc((size_t)n + 1))) {
        fclose(f);
        return NULL;
    }
    *len = fread(d, 1, (size_t)n, f);
    d[*len] = 0;
    fclose(f);
    return d;
}

/* Writes a file through a new file and a rename: a crash leaves the old one. */
static int write_whole(const char *path, const void *d, size_t len) {
    char tmp[1100];
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.new", path);
    f = u8_fopen(tmp, "wb");
    if (!f)
        return -1;
    if (fwrite(d, 1, len, f) != len) {
        fclose(f);
        return -1;
    }
    if (fclose(f) != 0)
        return -1;
    return u8_replace(tmp, path) == 0 ? 0 : -1;
}

static void bests_load(void) {
    char path[1100];
    size_t len = 0;
    unsigned char *d;
    practice_file(path, sizeof path, "practice-times.txt");
    d = read_whole(path, 1 << 20, &len);
    g64_bests_parse((const char *)d, d ? len : 0, &bests);
    free(d);
}

static void bests_save(void) {
    static char text[G64_BESTS_MAX * 96 + 128];
    char path[1100];
    size_t n = g64_bests_write(&bests, text, sizeof text);
    practice_file(path, sizeof path, "practice-times.txt");
    if (n < sizeof text)
        write_whole(path, text, n);
}

/* The ghost of a level, from its file. */
static void ghost_load(int level) {
    char name[64], path[1100];
    size_t len = 0;
    unsigned char *d;
    if (!ghost)
        return;
    ghost->count = 0;
    g64_ghost_name(name, sizeof name, level, practice_pack());
    practice_file(path, sizeof path, name);
    d = read_whole(path, G64_GHOST_HEAD + G64_PRACTICE_PACK + (size_t)G64_PRACTICE_MAX_FRAMES * 12, &len);
    if (d && (g64_ghost_parse(d, len, ghost) != 0 || ghost->level != level || strcmp(ghost->pack, practice_pack())))
        ghost->count = 0;
    free(d);
}

static void ghost_save(const g64_ghost *g) {
    char name[64], path[1100];
    size_t n = g64_ghost_size(g);
    unsigned char *d = n ? malloc(n) : NULL;
    if (!d)
        return;
    g64_ghost_name(name, sizeof name, g->level, g->pack);
    practice_file(path, sizeof path, name);
    if (g64_ghost_write(g, d, n) == n)
        write_whole(path, d, n);
    free(d);
}

/* The trainers (G64PracticeTrainers): whether they show, what the view's game had, and the counts of finished runs
   and attempts that were logged. */
static int trainersOn, trainerHave, trainerRuns, trainerTries;
static G64TrainerView trainerNow;
static int trainerWalks;
/* Milestone 14: the counts of the Moon Pound aim's slams, the boss windows' events and the wall clip's cancels
   that were logged; the views of the trainers whose result holds, and the frame at which each hold ends. */
static int trainerSlams, trainerClips;
static unsigned trainerBossTotal;
static G64TrainerView trainerHeld;
static uint32_t trainerHoldUntil[6];
static void trainer_log_clear(void);
static void trainer_log_add(const char *text);
static void trainer_log_color(const char *text, int color);
static void trainer_hold(int bit);
static void trainer_results(void);

static void practice_second_start(void) {
    int i;
    for (i = 0; i < TRIES; i++) {
        if (!tries[i].path)
            tries[i].path = malloc(sizeof *tries[i].path);
        tries[i].used = 0;
        if (tries[i].path)
            tries[i].path->count = 0;
    }
    if (!ghost)
        ghost = malloc(sizeof *ghost);
    if (ghost)
        ghost->count = 0;
    tryNow = -1;
    practiceLag = practiceStepped = finishSeen = 0;
    ghostShows = 0;
    lastLevel = -1;
    lastFrames = lastBest = lastModified = 0;
    inspectHave = 0;
    trainerHave = 0;
    trainerRuns = trainerTries = trainerWalks = 0;
    trainerSlams = trainerClips = 0;
    trainerBossTotal = 0;
    memset(trainerHoldUntil, 0, sizeof trainerHoldUntil);
    trainer_log_clear();
    trainersOn = getenv("G64_TEST_TRAINERS") != NULL;
    bests_load();
}

/* This try no longer counts for a best time. */
static void practice_mark(const char *why) {
    if (!netplay_practice() || tryNow < 0 || tries[tryNow].modified)
        return;
    tries[tryNow].modified = 1;
    snprintf(tries[tryNow].why, sizeof tries[tryNow].why, "%s", why);
    if (getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: this try is modified (%s)", why);
}

/* A new instance is a new try. */
static void practice_new_try(int instance, int level) {
    prStrip.levelStarts++;
    practice_try *t;
    tryNow = (tryNow + 1) % TRIES;
    t = &tries[tryNow];
    t->used = 1;
    t->instance = instance;
    t->level = level;
    t->modified = 0;
    t->why[0] = 0;
    if (t->path) {
        t->path->count = 0;
        t->path->level = level;
        snprintf(t->path->pack, sizeof t->path->pack, "%s", practice_pack());
    }
    practiceLag = 0;
    if (!ghost || ghost->count == 0 || ghost->level != level)
        ghost_load(level);
    if (getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: a new try of level %d, %s ghost", level, ghost && ghost->count ? "with a" : "without a");
}

/* A level's end that the host saw: a best time when its try wasn't modified. */
static void practice_finish(int instance, int level, int frames) {
    int i, best;
    practice_try *t = NULL;
    for (i = 0; i < TRIES; i++)
        if (tries[i].used && tries[i].instance == instance)
            t = &tries[i];
    lastLevel = level;
    lastFrames = frames;
    lastBest = 0;
    lastModified = !t || t->modified;
    if (!lastModified) {
        best = g64_bests_offer(&bests, level, practice_pack(), frames);
        if (best == 1) {
            lastBest = 1;
            bests_save();
            if (t->path && t->path->count > 0) {
                t->path->level = level;
                t->path->frames = frames;
                ghost_save(t->path);
                if (ghost)
                    memcpy(ghost, t->path, sizeof *ghost);
            }
        }
    }
    if (getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: level %d ends at %d frames%s%s", level, frames, lastModified ? ", modified" : "",
                    lastBest ? ", a new best" : "");
}

/* What practice reads from the view, once per window frame after the game ran: the try, the ghost's place, the
   random numbers and Inspect. */
static void pr_frame_log_step(void) {
    int pad[7], frame = prStrip.counters[1];
    G64PracticePadState(pad);
    if (pr_state.frameLog && prLog.have && frame != prLog.lastFrame) {
        pr_frame_entry *e = &prLog.entries[prLog.count % PR_FRAME_LOG];
        int reads = (uint16_t)(prStrip.msgs - prLog.msgs);
        e->frame = (uint32_t)frame;
        e->held = (uint16_t)pad[0];
        e->pressed = (uint16_t)pad[1];
        e->latched = (uint16_t)pad[2];
        e->mode = (int16_t)prLog.glove[0];
        e->actionTime = (int16_t)prLog.glove[1];
        e->actionLock = (int16_t)prLog.glove[2];
        e->noControl = (int16_t)prLog.glove[3];
        e->reads = (uint8_t)(reads > 255 ? 255 : reads);
        prLog.count++;
        if (getenv("G64_TEST_PRACTICE_LOG") && prLog.count % 50 == 1)
            plog_printf("practice: the frame log has %u entries, the last at frame %d", (unsigned)prLog.count, frame);
    }
    if (frame != prLog.lastFrame || !prLog.have) {
        prLog.msgs = prStrip.msgs;
        prLog.lastFrame = frame;
        memcpy(prLog.glove, pad + 3, sizeof prLog.glove);
        prLog.have = 1;
    }
}

int prt_frame_log_count(void) { return prLog.count < PR_FRAME_LOG ? (int)prLog.count : PR_FRAME_LOG; }

int prt_frame_log(int age, pr_frame_entry *out) {
    if (age < 0 || age >= prt_frame_log_count())
        return 0;
    *out = prLog.entries[(prLog.count - 1 - (uint32_t)age) % PR_FRAME_LOG];
    return 1;
}

void prt_frame_log_clear(void) { prLog.count = 0; }

/* A game that stands under a menu or under frame advance takes no request. The menus then show what this player has asked
   for, and count on from it. Gives the request number i of those that wait, or 0 past the last and while the game
   runs. */
static int asked(int i, g64_cheat_msg *m) {
    return (game_stopped() || prHold || practiceHeld) && g64_iclient_cheat_waiting(iclient, i, m) == 0;
}
static void asked_cheats(void) {
    g64_cheat_msg m;
    int i, p;
    for (i = 0; asked(i, &m); i++) {
        if (m.op != G64_CHEAT_SET)
            continue;
        for (p = 0; p < 16; p++) {
            unsigned *on = &cheatView.player_on[p];
            if (m.a == G64_CHEAT_ALL_OFF)
                *on = 0;
            else if (m.a != 11 && m.a != 12 && /* Camera rotate has no state. */
                     (m.target == G64_CHEAT_EVERYONE || m.target == p))
                *on = m.b ? *on | 1u << m.a : *on & ~(1u << m.a);
        }
        if (m.a == G64_CHEAT_ALL_OFF)
            cheatView.held = 0;
        else if ((G64_CHEAT_HELD >> m.a) & 1)
            cheatView.held = m.b ? cheatView.held | 1u << m.a : cheatView.held & ~(1u << m.a);
    }
    cheatView.on = cheatView.player_on[me & 15];
}
/* The bytes that waiting writes give the n bytes of the game's memory at first, whose copy is in to. */
static void asked_memory(void *to, uint32_t first, uint32_t n) {
    g64_cheat_msg m;
    int i;
    uint32_t k;
    for (i = 0; asked(i, &m); i++)
        for (k = 0; m.op == G64_CHEAT_POKE && G64_POKE_MODE(m.a) == G64_POKE_WRITE && k < G64_POKE_SIZE(m.a); k++)
            if (m.address + k >= first && m.address + k - first < n)
                ((uint8_t *)to)[m.address + k - first] = ((const uint8_t *)&m.value)[k];
}

static void practice_view(void) {
    int instance = g64_iclient_instance(iclient), framesRun = practiceInfo.framesRun, i;
    unsigned seed, calls;
    g64_cheat_msg m;
    G64PracticeCounters(prStrip.counters);
    pr_frame_log_step();
    if (tryNow < 0 || tries[tryNow].instance != instance)
        practice_new_try(instance, G64Level());
    {
        practice_try *t = &tries[tryNow];
        /* Held cheats, the random number rule and the scale make a try modified as soon as they show. */
        int mode;
        unsigned rs, changes;
        G64PracticeRngRule(&mode, &rs, &changes);
        practiceInfo.rngMode = mode;
        /* The spell pick-ups set their own bits: a level's own pick-up is no cheat. */
        if (cheatView.held || (cheatView.on & ~G64_CHEAT_SPELLS))
            practice_mark("cheat");
        if (mode != G64_RNG_NORMAL)
            practice_mark("random");
        for (i = 0; asked(i, &m); i++)
            if (m.op == G64_CHEAT_RNG && m.a <= G64_RNG_DO_START)
                practiceInfo.rngMode = m.a;
        for (i = 0; i < 3; i++)
            if (G64ScaleGet(i) != G64_SCALE_ONE)
                practice_mark("scale");
        /* So do custom options away from their defaults. */
        if (session && g64_session_custom(session) && !g64_custom_all_default(g64_session_custom(session)))
            practice_mark("custom");
        /* The glove's place on each frame of the try. A frame that the window didn't show takes the place shown. */
        if (t->path && !t->modified && framesRun >= 0 && framesRun < G64_PRACTICE_MAX_FRAMES)
            for (i = t->path->count; i <= framesRun; i++) {
                memcpy(t->path->pos[i], practiceInfo.pos, sizeof practiceInfo.pos);
                t->path->count = i + 1;
            }
    }
    ghostShows = 0;
    if (ghostOn && ghost && ghost->count > 0 && ghost->level == G64Level() && framesRun >= 0) {
        int k = framesRun < ghost->count ? framesRun : ghost->count - 1;
        memcpy(ghostPos, ghost->pos[k], sizeof ghostPos);
        /* The ghost waits at its end for 40 frames. */
        ghostShows = framesRun < ghost->count + 40;
        if (getenv("G64_TEST_PRACTICE_LOG") && ghostShows && framesRun % 100 == 0)
            plog_printf("practice: the ghost shows at frame %d", framesRun);
    }
    G64PracticeRng(&seed, &calls);
    practiceInfo.rngSeed = seed;
    practiceInfo.rngCalls = calls;
    practiceInfo.lag = practiceLag;
    practiceInfo.best = g64_bests_get(&bests, G64Level(), practice_pack());
    practiceInfo.last = lastFrames;
    practiceInfo.lastLevel = lastLevel;
    practiceInfo.lastBest = lastBest;
    practiceInfo.lastModified = lastModified;
    practiceInfo.modified = tries[tryNow].modified;
    if (inspectOn) {
        G64PracticeInspect(&inspectNow);
        inspectHave = 1;
    }
    /* In every frame: the practice menu shows the lives and the health as it opens, and holds the game from then on. */
    G64PracticeInspect(&prInspect);
    prInspectHave = 1;
    G64PracticeTrainers(&trainerNow);
    trainerHave = 1;
    /* Milestone 12: the game's tools, the memory view's copy and the full-game timer. */
    {
        /* A test: G64_TEST_PRACTICE_LOG=1 writes each change of the game's tools. */
        G64ToolsView was = prTools;
        G64PracticeTools(&prTools);
        if (getenv("G64_TEST_PRACTICE_LOG") &&
            (!prToolsHave || was.moon != prTools.moon || was.noclip != prTools.noclip ||
             was.camera != prTools.camera || was.chaos != prTools.chaos || was.pokesRunning != prTools.pokesRunning))
            plog_printf("practice: the game's tools: moon jump %d, noclip %d, camera %d, chaos %d, pokes %d",
                        prTools.moon, prTools.noclip, prTools.camera, prTools.chaos, prTools.pokesRunning);
    }
    prToolsHave = 1;
    if (pr_menu_open || pr_set.hud[PR_HUD_WATCH].on)
        pr_memory_snapshot();
    if (pr_menu_open && prSpawnWatch) {
        G64PracticeSpawnList(prSpawnFits, prSpawnNames);
        prSpawnHave = 1;
    }
    {
        static int lastRun = -1, lastInstance = -1;
        pr_timer_frame(instance == lastInstance && lastRun >= 0 && framesRun > lastRun && framesRun - lastRun < 200
                           ? framesRun - lastRun
                           : (instance != lastInstance && framesRun > 0 && framesRun < 200 ? framesRun : 0));
        lastRun = framesRun;
        lastInstance = instance;
    }
    /* A new instance starts its counts again, and a load takes them back: what they count then was logged before. */
    if (trainerNow.mashRuns < trainerRuns)
        trainerRuns = trainerNow.mashRuns;
    if (trainerNow.mbzTries < trainerTries)
        trainerTries = trainerNow.mbzTries;
    if (trainerNow.lineWalks < trainerWalks)
        trainerWalks = trainerNow.lineWalks;
    if (trainerNow.mashRuns != trainerRuns) {
        char text[48];
        trainerRuns = trainerNow.mashRuns;
        if (getenv("G64_TEST_PRACTICE_LOG"))
            plog_printf("practice: L mash of %d presses, %d on time, peak %.2f", trainerNow.mashLast.presses,
                        trainerNow.mashLast.onTime, trainerNow.mashLast.peak);
        snprintf(text, sizeof text, "L MASH %d %d %.1f", trainerNow.mashLast.presses, trainerNow.mashLast.onTime,
                 trainerNow.mashLast.peak);
        if ((pr_state.trainers & 1) || getenv("G64_TEST_TRAINERS"))
            trainer_log_add(text);
        trainer_hold(0);
    }
    if (trainerNow.mbzTries != trainerTries) {
        char text[48];
        int d = G64MbzVerdict(&trainerNow.mbzLast);
        trainerTries = trainerNow.mbzTries;
        if (getenv("G64_TEST_PRACTICE_LOG"))
            plog_printf("practice: MBZ-L %c, verdict %d, %.2f to %.2f", trainerNow.mbzLast.start, d,
                        trainerNow.mbzLast.before, trainerNow.mbzLast.peak);
        snprintf(text, sizeof text, "MBZ-L %c %s", trainerNow.mbzLast.start,
                 d == 100   ? "NO AIM"
                 : d == 101 ? "NO Z"
                 : d == 102 ? "NO L"
                 : d == 0   ? "ON TIME"
                 : d < 0    ? "EARLY"
                            : "LATE");
        if ((pr_state.trainers & 2) || getenv("G64_TEST_TRAINERS"))
            trainer_log_add(text);
        trainer_hold(1);
    }
    if (trainerNow.lineWalks != trainerWalks) {
        char text[48];
        float off = trainerNow.lineLastCross < 0 ? -trainerNow.lineLastCross : trainerNow.lineLastCross;
        trainerWalks = trainerNow.lineWalks;
        snprintf(text, sizeof text, "%dF OFF %.1f %s", trainerNow.lineLastFrames, off,
                 trainerNow.lineLastCross < 0 ? "L" : "R");
        if ((pr_state.trainers & 4) || getenv("G64_TEST_TRAINERS"))
            trainer_log_add(text);
        trainer_hold(2);
    }
    trainer_results();
}

/* Milestone 14's results: each Moon Pound slam, each boss window event and each wall clip cancel goes to the log,
   with the practice ROM's tags (MP, BW, WC) and colors. */
static void trainer_results(void) {
    static const char *const cells[] = {"NOT CHECKED", "LAND", "CLIP", "NO Z", "VOID"};
    static const char *const verdicts[] = {"IN", "TOO FAR", "TOO CLOSE", "TOO SLOW"};
    static int holdInstance = -1;
    int shows = getenv("G64_TEST_TRAINERS") != NULL, instance = g64_iclient_instance(iclient);
    char text[48];
    /* A held result belongs to its instance: a reset or a move to another level ends it. */
    if (instance != holdInstance) {
        holdInstance = instance;
        memset(trainerHoldUntil, 0, sizeof trainerHoldUntil);
    }
    if (trainerNow.moonSlams < trainerSlams)
        trainerSlams = trainerNow.moonSlams;
    if (trainerNow.clipResults < trainerClips)
        trainerClips = trainerNow.clipResults;
    if (trainerNow.boss.total < trainerBossTotal)
        trainerBossTotal = trainerNow.boss.total;
    if (trainerNow.moonSlams != trainerSlams) {
        const G64MoonView *m = &trainerNow.moonSlam;
        int c = trainerNow.moonSlamCell;
        trainerSlams = trainerNow.moonSlams;
        if (c == G64_MC_LAND && m->hasTarget)
            snprintf(text, sizeof text, "MP LAND %.1f FROM A HOLE", m->dist);
        else
            snprintf(text, sizeof text, "MP %s", cells[c >= 0 && c < 5 ? c : 0]);
        if ((pr_state.trainers & 8) || shows)
            trainer_log_color(text, c == G64_MC_CLIP ? 1 : c == G64_MC_LAND ? 3 : 4);
        trainer_hold(3);
    }
    if (trainerNow.boss.total != trainerBossTotal) {
        unsigned fresh = trainerNow.boss.total - trainerBossTotal;
        int i = (int)(fresh < (unsigned)trainerNow.boss.nEvents ? fresh : (unsigned)trainerNow.boss.nEvents);
        trainerBossTotal = trainerNow.boss.total;
        /* The oldest new event first: the log's newest line is the boss's newest event. */
        while (--i >= 0) {
            char e[32];
            int color = G64BossEventText(e, sizeof e, &trainerNow.boss.events[i]);
            snprintf(text, sizeof text, "BW %c %s", G64BossLetter(trainerNow.boss.events[i].chan), e);
            if ((pr_state.trainers & 16) || shows)
                trainer_log_color(text, color);
        }
        trainer_hold(4);
    }
    if (trainerNow.clipResults != trainerClips) {
        char r[16];
        trainerClips = trainerNow.clipResults;
        if (trainerNow.clipRAt < 0)
            snprintf(r, sizeof r, "NO R");
        else
            snprintf(r, sizeof r, "R+%d", trainerNow.clipRAt);
        snprintf(text, sizeof text, "WC %s %.1f %s %s", verdicts[trainerNow.clipRVerdict & 3], trainerNow.clipRDist, r,
                 trainerNow.clipOutcome == G64_CO_CLIPPED ? "CLIPPED" : "NO CLIP");
        if ((pr_state.trainers & 32) || shows)
            trainer_log_color(text, trainerNow.clipOutcome == G64_CO_CLIPPED ? 1 : 3);
        trainer_hold(5);
    }
}

/* The host's level ends, after its tick. */
static void practice_after_tick(void) {
    int instance, level, frames, n;
    if (!ihost || !netplay_practice())
        return;
    n = g64_ihost_practice_finish(ihost, &instance, &level, &frames);
    if (n != finishSeen) {
        finishSeen = n;
        practice_finish(instance, level, frames);
    }
}

void netplay_practice_window(int dropped) {
    int add;
    if (!netplay_practice()) {
        practiceStepped = 0;
        return;
    }
    add = g64_practice_lag_window(&practiceLag, practiceStepped, game_stopped() || practiceGate.paused ||
                                                                         practiceGate.slow > 1 ? 0 : dropped);
    if (add > 0 && getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: lag %d", practiceLag);
    practiceStepped = 0;
}

void netplay_practice_rng(int action) {
    static const char *const names[] = {"normal", "hold", "level start", "one call"};
    char what[40];
    if (!netplay_practice() || action < 0 || action >= G64_RNG_ASK_ACTIONS || g64_iclient_moving(iclient))
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_RNG, me, action, 0);
    if (action != G64_RNG_DO_NORMAL)
        practice_mark("random");
    snprintf(what, sizeof what, "random numbers %s", names[action]);
    practice_log(what);
}
int netplay_practice_rng_mode(void) { return netplay_practice() ? practiceInfo.rngMode : 0; }
int netplay_practice_trainers_on(void) { return trainersOn; }
/* The trainers' rows that show: bit 0 L mash timing, bit 1 MBZ-L timing. A test's G64_TEST_TRAINERS shows both. */
int netplay_practice_trainer_rows(void) { return getenv("G64_TEST_TRAINERS") ? 7 : pr_state.trainers; }

/* The trainers' log (milestone 13): each finished L mash run, MBZ-L attempt and line keeper walk, newest last. From
   milestone 14 also each Moon Pound slam, boss window event and wall clip cancel, with a color: 0 white, 1 green,
   2 yellow, 3 red, 4 dim. */
#define TRAINER_LOG 10
static char trainerLog[TRAINER_LOG][48];
static int trainerLogColor[TRAINER_LOG];
static int trainerLogCount;
static void trainer_log_clear(void) { trainerLogCount = 0; }
static void trainer_log_color(const char *text, int color) {
    int i;
    if (trainerLogCount == TRAINER_LOG) {
        for (i = 1; i < TRAINER_LOG; i++) {
            memcpy(trainerLog[i - 1], trainerLog[i], sizeof trainerLog[0]);
            trainerLogColor[i - 1] = trainerLogColor[i];
        }
        trainerLogCount--;
    }
    trainerLogColor[trainerLogCount] = color;
    snprintf(trainerLog[trainerLogCount++], sizeof trainerLog[0], "%s", text);
    if (getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: the trainers' log: %s", text);
}
static void trainer_log_add(const char *text) { trainer_log_color(text, 0); }

int netplay_practice_trainer_log(const char **lines, int *colors, int max) {
    static const int lengths[] = {0, 5, 6, 8, 10};
    int want = lengths[pr_state.trainerLog % 5], n = trainerLogCount < want ? trainerLogCount : want, i;
    if (!netplay_practice() || !trainersOn)
        return 0;
    n = n < max ? n : max;
    for (i = 0; i < n; i++) {
        lines[i] = trainerLog[trainerLogCount - n + i];
        if (colors)
            colors[i] = trainerLogColor[trainerLogCount - n + i];
    }
    return n;
}

/* The log's place (HUD layout's Trainer log): x its right edge and y its top, in units of 2 pixels of a 320 by 240
   picture. Returns 0 at the default place, which is under the trainers' panels. */
int netplay_practice_trainer_log_place(int *x, int *y) {
    const pr_hud_place *p = &pr_set.hud[PR_HUD_LOG];
    *x = p->x;
    *y = p->y;
    return !(p->x == 152 && p->y == 22);
}

void netplay_practice_set_trainers(int on) {
    trainersOn = on != 0;
    /* The Esc menu's Trainers turns every row on or off; the practice menu's rows keep their own. */
    if (!trainersOn)
        pr_state.trainers = 0;
    else if (pr_state.trainers == 0)
        pr_state.trainers = 3;
    practice_log(trainersOn ? "trainers on" : "trainers off");
}

/* The result hold (Settings' Trainer result hold): a trainer whose attempt ended shows its result for 1 to 3 seconds
   of game frames (20 a second, as on the console), even when a new attempt starts. bit: 0 L mash, 1 MBZ-L, 2 line
   keeper, 3 Moon Pound aim, 4 boss windows, 5 wall clip. */
static void trainer_copy(G64TrainerView *d, const G64TrainerView *src, int bit) {
    switch (bit) {
    case 0:
        d->mashing = src->mashing;
        d->mash = src->mash;
        d->mashRuns = src->mashRuns;
        d->mashLast = src->mashLast;
        break;
    case 1:
        d->mbzOn = src->mbzOn;
        d->mbzFrame = src->mbzFrame;
        d->mbz = src->mbz;
        d->mbzTries = src->mbzTries;
        d->mbzLast = src->mbzLast;
        break;
    case 2:
        d->lineLive = src->lineLive;
        d->lineAdvice = src->lineAdvice;
        d->lineWhy = src->lineWhy;
        d->lineErr = src->lineErr;
        d->lineCross = src->lineCross;
        memcpy(d->lineStrip, src->lineStrip, sizeof d->lineStrip);
        d->lineShare = src->lineShare;
        d->lineWalks = src->lineWalks;
        d->lineLastFrames = src->lineLastFrames;
        d->lineLastCross = src->lineLastCross;
        break;
    case 3:
        d->moon = src->moon;
        break;
    case 4:
        d->boss = src->boss;
        break;
    default:
        d->clipHas = src->clipHas;
        d->clipRVerdict = src->clipRVerdict;
        d->clipOutcome = src->clipOutcome;
        d->clipRAt = src->clipRAt;
        d->clipAge = src->clipAge;
        d->clipRDist = src->clipRDist;
        d->clipRSpeed = src->clipRSpeed;
        d->clipRHi = src->clipRHi;
        d->clipBehind = src->clipBehind;
        d->clipLive = src->clipLive;
        d->clipWhy = src->clipWhy;
        d->clipVerdict = src->clipVerdict;
        d->clipGround = src->clipGround;
        d->clipAngled = src->clipAngled;
        d->clipDist = src->clipDist;
        d->clipSpeed = src->clipSpeed;
        d->clipLo = src->clipLo;
        d->clipHi = src->clipHi;
        d->clipMin = src->clipMin;
        break;
    }
}

static void trainer_hold(int bit) {
    int frames = pr_set.trainerHold > 1 ? (pr_set.trainerHold - 1) * 20 : 0;
    if (bit < 0 || bit >= 6)
        return;
    trainerHoldUntil[bit] = 0;
    if (frames == 0)
        return;
    if (bit == 3) {
        /* The slam's own view: the frame before its Z. */
        trainerHeld.moon = trainerNow.moonSlam;
        trainerHeld.moon.live = 1;
    } else {
        trainer_copy(&trainerHeld, &trainerNow, bit);
    }
    if (bit == 0)
        trainerHeld.mashing = 0;
    else if (bit == 1)
        trainerHeld.mbzOn = 0;
    else if (bit == 2)
        trainerHeld.lineLive = 0;
    trainerHoldUntil[bit] = g64_iclient_frame(iclient) + (uint32_t)frames;
    if (trainerHoldUntil[bit] == 0)
        trainerHoldUntil[bit] = 1;
}

int netplay_practice_trainers(G64TrainerView *out) {
    uint32_t frame;
    int bit;
    if (!netplay_practice() || !trainersOn || !trainerHave)
        return 0;
    *out = trainerNow;
    frame = g64_iclient_frame(iclient);
    out->held = 0;
    for (bit = 0; bit < 6; bit++)
        if (trainerHoldUntil[bit] && (int32_t)(trainerHoldUntil[bit] - frame) > 0) {
            trainer_copy(out, &trainerHeld, bit);
            out->held |= 1 << bit;
            if (bit == 4)
                out->boss.frame2 = out->boss.lastFrame2; /* the newest event stays bright */
        } else {
            trainerHoldUntil[bit] = 0;
        }
    return 1;
}
int netplay_practice_ghost_on(void) { return ghostOn; }
void netplay_practice_set_ghost(int on) {
    ghostOn = on != 0;
    practice_log(ghostOn ? "ghost on" : "ghost off");
}
int netplay_practice_ghost(float pos[3]) {
    if (!netplay_practice() || !ghostShows || !g64_iclient_game(iclient))
        return 0;
    memcpy(pos, ghostPos, sizeof ghostPos);
    return 1;
}
int netplay_practice_inspect(G64Inspect *out) {
    inspectOn = 1;
    if (!netplay_practice() || !inspectHave)
        return 0;
    *out = inspectNow;
    return 1;
}
void netplay_practice_inspect_off(void) { inspectOn = 0; }

static void practice_log(const char *what) {
    if (getenv("G64_TEST_MENU_LOG") || getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: %s at frame %u", what, iclient ? (unsigned)g64_iclient_frame(iclient) : 0u);
}

/* A new session: the gate runs every frame, the slots are empty, slot 1 is chosen and the HUD is off. */
static void practice_start(void) {
    g64_practice_gate_init(&practiceGate);
    pr_session_start();
    practiceHeld = practiceMenuStop = practiceHud = 0;
    practiceSlot = 0;
    rb_engine_slots_clear();
    practice_second_start();
}

int netplay_practice(void) { return active && iclient && singleMode != 0 && singlePractice && !failed; }

void netplay_practice_save(void) {
    char what[32];
    if (!netplay_practice())
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_SAVE_STATE, me, practiceSlot, 0);
    pr_wait_for(PR_WAIT_SAVE);
    snprintf(what, sizeof what, "save slot %d", practiceSlot + 1);
    practice_log(what);
}
int netplay_practice_can_load(void) {
    return netplay_practice() && rb_engine_slot_level(practiceSlot) >= 0 &&
           rb_engine_slot_level(practiceSlot) == g64_iclient_level(iclient) && !g64_iclient_moving(iclient);
}
void netplay_practice_load(void) {
    char what[32];
    if (!netplay_practice_can_load())
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_LOAD_STATE, me, practiceSlot, 0);
    pr_wait_for(PR_WAIT_LOAD);
    practice_mark("load");
    snprintf(what, sizeof what, "load slot %d", practiceSlot + 1);
    practice_log(what);
}
int netplay_practice_slot(void) { return practiceSlot; }
void netplay_practice_set_slot(int slot) {
    char what[32];
    practiceSlot = (slot % NETPLAY_PRACTICE_SLOTS + NETPLAY_PRACTICE_SLOTS) % NETPLAY_PRACTICE_SLOTS;
    pr_state.slot = (uint8_t)practiceSlot;
    snprintf(what, sizeof what, "slot %d", practiceSlot + 1);
    practice_log(what);
}
int netplay_practice_slot_level(int slot) { return rb_engine_slot_level(slot); }
void netplay_practice_reset(void) {
    if (!netplay_practice() || g64_iclient_moving(iclient))
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_RESTART, me, 0, 0);
    pr_wait_for(PR_WAIT_LEVEL);
    practice_log("reset");
}
int netplay_practice_paused(void) { return practiceGate.paused; }
void netplay_practice_set_paused(int on) {
    g64_practice_gate_pause(&practiceGate, on);
    if (on)
        practice_mark("frame advance");
    practice_log(on ? "frame advance on" : "frame advance off");
}
void netplay_practice_step(void) {
    g64_practice_gate_step(&practiceGate);
    practice_mark("frame advance");
    practice_log("step");
}
int netplay_practice_slow(void) { return practiceGate.slow; }
void netplay_practice_set_slow(int slow) {
    char what[32];
    practiceGate.slow = slow >= 1 && slow <= G64_PRACTICE_SLOW_MAX ? slow : 1;
    practiceGate.count = 0;
    if (practiceGate.slow > 1)
        practice_mark("slow motion");
    snprintf(what, sizeof what, "slow motion 1/%d", practiceGate.slow);
    practice_log(what);
}
int netplay_practice_hud(void) { return practiceHud; }
void netplay_practice_set_hud(int on) {
    practiceHud = on != 0;
    practice_log(practiceHud ? "HUD on" : "HUD off");
}
int netplay_practice_read(netplay_practice_info *out) {
    if (!netplay_practice() || !practiceInfo.have)
        return 0;
    *out = practiceInfo;
    return 1;
}

/* The game's side of the HUD (weemitt's g64players.c). */
void G64PracticeHud(float glove[6], float ballPos[3], int counts[2]);

/* The HUD's values from the local game's newest frame, which the engine holds now, and the input given to it. */
static void practice_read(const rb_input *in) {
    float glove[6], ballPos[3];
    int counts[2];
    G64PracticeHud(glove, ballPos, counts);
    memcpy(practiceInfo.pos, glove, sizeof practiceInfo.pos);
    memcpy(practiceInfo.vel, glove + 3, sizeof practiceInfo.vel);
    memcpy(practiceInfo.ball, ballPos, sizeof practiceInfo.ball);
    practiceInfo.levelFrames = counts[0];
    practiceInfo.framesRun = counts[1];
    practiceInfo.buttons = in->buttons;
    if (rb_push_is(in->buttons, in->x, in->y))
        practiceInfo.buttons = (uint16_t)(in->buttons & ~RB_PUSH_BUTTONS);
    practiceInfo.stickX = rb_push_stick(in->x);
    practiceInfo.stickY = rb_push_stick(in->y);
    practiceInfo.have = 1;
    /* A test: G64_TEST_PRACTICE_LOG=1 writes the HUD's counts when the in-game timer passes each second. */
    if (getenv("G64_TEST_PRACTICE_LOG") && counts[0] / 20 != practiceTold) {
        practiceTold = counts[0] / 20;
        plog_printf("practice: HUD timer %d frames, level frames %d", counts[0], counts[1]);
    }
}

/* Each player's own pause menu. It doesn't stop the game: while it's open the player's glove gets no input. A
 * choice that acts in the game goes in the player's input (weemitt's G64_ACTION_BUTTON, g64players.h) for a few frames.
 * The host confirms it even if one input is lost. Doing it twice does nothing more.
 *
 * Its rows and the keys of its lists are pausemenu.h's: one table for every mode (docs/pause-menu.md). This part
 * gives that table the facts of the game (pause_facts), keeps the lists' state, and does what a row does. */
#define ACTION_BUTTON 0x0080
/* A player who came into a running level runs a little behind the host's clock, and on a slow connection their
   first inputs after a pause may come too late for the host: the choice is held for 8 frames. */
#define ACTION_FRAMES 8
/* Back to the lobby: the host of an online game with other players (not the level editor, not singleplayer, not a
   game alone such as a pack's SOLO) ends the game for everyone and takes them back to the waiting room. Only a game
   that the start screen started has it (netplay_set_lobby_allowed). */
static int lobbyWindow = 1;
void netplay_set_lobby_allowed(int on) { lobbyWindow = on != 0; }
static int lobby_allowed(void) {
    return lobbyWindow && active && chost && session && sock && !netplay_editor() && !singleMode && !localOnly &&
           !startAlone;
}
/* The level editor's host always has Invite. It is gray when the room can't open: the pack stays on this machine,
   or no relay is known. */
static int invite_ready(void) { return inviteState > 0 || netplay_can_invite(); }
static int level_select_allowed(void);
static int opts_count(void);
static int pauseStyle;
/* The rows that the pack's script hid in the local game (game.pause_row) or that do nothing in it now, read before each
   view. */
static unsigned pauseHidden;
/* 1 while an exit that one player takes moves every player (bring_along in instances.c), read before each view. */
static int exitMovesAll;

/* Another player is in the game. The bots don't count. */
static int others_in(void) {
    int p;
    for (p = 0; p < players; p++)
        if (p != me && g64_session_present(session, p))
            return 1;
    return 0;
}

/* The facts that decide the menu's rows now. */
static void pause_facts(g64_pause_facts *f) {
    memset(f, 0, sizeof *f);
    f->editor = netplay_editor() != 0;
    f->canvas = netplay_canvas() != 0;
    f->practice = netplay_practice() != 0;
    f->host = chost != 0;
    f->lobby = lobby_allowed();
    f->levelsAllowed = level_select_allowed();
    f->inviteReady = invite_ready();
    f->options = opts_count() > 1;
    f->custom = netplay_custom_shows();
    f->deluxe = pauseStyle == G64_PAUSE_DELUXE;
    f->hidden = pauseHidden;
    f->together = exitMovesAll && others_in();
    f->cup = podCup;
}

/* The rows of a list (G64_PAUSE_MAIN_LIST or G64_PAUSE_EXIT_LIST), and the Esc menu's rows. */
static int pause_list(int list, int rows[G64_PAUSE_ROWS]) {
    g64_pause_facts f;
    pause_facts(&f);
    return g64_pause_list(&f, list, rows);
}
static int pause_all(int rows[G64_PAUSE_ROWS]) {
    g64_pause_facts f;
    pause_facts(&f);
    return g64_pause_all(&f, rows);
}
static int row_gray(int row) {
    g64_pause_facts f;
    pause_facts(&f);
    return g64_pause_gray(&f, row);
}
static int row_asks(int row) {
    g64_pause_facts f;
    pause_facts(&f);
    return g64_pause_asks(&f, row);
}
/* A row's label. Invite's row shows the room's code once the room is open. */
static const char *row_label(int row) {
    static char room[24];
    if (row == G64_PAUSE_ROW_INVITE && inviteState == 2) {
        snprintf(room, sizeof room, "Room %s", croom);
        return room;
    }
    return row < 0 ? "Back" : g64_pause_label(row);
}
static int main_count(void) {
    int rows[G64_PAUSE_ROWS];
    return pause_list(G64_PAUSE_MAIN_LIST, rows);
}
static int main_kind(int i) {
    int rows[G64_PAUSE_ROWS], n = pause_list(G64_PAUSE_MAIN_LIST, rows);
    return i >= 0 && i < n ? rows[i] : -1;
}
static int main_gray(int i) { return row_gray(main_kind(i)); }
static int main_index(int kind) {
    int rows[G64_PAUSE_ROWS], i, n = pause_list(G64_PAUSE_MAIN_LIST, rows);
    for (i = 0; i < n; i++)
        if (rows[i] == kind)
            return i;
    return 0;
}
/* The Esc menu's rows (netplay_pause_items): every row that acts. */
static int all_kind(int i) {
    int rows[G64_PAUSE_ROWS], n = pause_all(rows);
    return i >= 0 && i < n ? rows[i] : -1;
}
static int all_index(int kind) {
    int rows[G64_PAUSE_ROWS], i, n = pause_all(rows);
    for (i = 0; i < n; i++)
        if (rows[i] == kind)
            return i;
    return -1;
}
static int pauseOpen, pauseSelection, pauseQuit, actionFrames, action, actionArg;
/* Leave asks once more: the menu then holds Yes and No (leaveAsk), with No chosen at first. The other rows that ask
   (g64_pause_asks) do it the same way, each with its own question. askRow is the row that asks. */
enum { LEAVE_YES, LEAVE_NO, LEAVE_ITEMS };
static const char *const leaveItems[LEAVE_ITEMS] = {"Yes", "No"};
static int leaveAsk, leaveSelection, askRow;
/* The level that Level select asks about: another level than the one with unsaved edits. */
static int askLevel;
/* Exit's list: open or not, and its chosen row. */
static int exitOpen, exitSelection;
/* Level select's list: open or not, and its chosen row. Row 0 is Back; row 1 + L is level L. The pane shows
   LEVEL_ROWS rows at a time, and scrolls with the choice. */
#define LEVEL_ROWS 6
#define LEVEL_LIST (NETPLAY_HOST_LEVELS + 1)
static int levelsOpen, levelsSelection;
/* Checkpoint's list: row 0 is Back, then the gates this player reached in the level's order (G64PlayerGates), read
   from the local game before each view. A level without gates has one row, the level's start. */
#define CP_GATES 16
static int cpOpen, cpSelection, cpCount, cpCurrent, cpGates[CP_GATES];
static int cp_list(void) { return 1 + (cpCount > 0 ? cpCount : 1); }
/* The Deluxe style's own lists (pausedeluxe.h): 0 closed, 1 its hub, 2 a sub-menu. */
static int deluxeOpen, deluxeMenu, deluxeSelection;
static unsigned deluxeTicks;
/* The Deluxe style's slot machine (pauseslots.h), and the keys the open menu took in this frame. */
static g64_slots slots;
static int slotsOn;
static g64_pause_keys paneKeys;
/* Practice's list: open or not, and its chosen row. Row 0 is Back. */
static void practice_open(void);
/* Mod options' list: open or not, and its chosen row. Row 0 is Back, then each option that the packs' scripts declare, in
   the order of the scripts and of the options' numbers. */
static int optsOpen, optsSelection;
/* Custom's list: open or not, its chosen row, and ADVANCED on or off (this machine's own). Row 0 is Back, then the
   basic options, ADVANCED, and the advanced options while it is on. */
static int customOpen, customSelection, customAdvanced;

/* The pane's animation, as the game's own pause menu draws it (UpdatePause): 12 game frames in, 12 out. 1 to 12
   while it opens, RAMP_OPEN while it is open, 101 to 112 while it closes, 0 with no pane. It is this machine's own:
   it is never in the game's memory, the engine's states or the hash. Two things differ from the game on purpose.
   On the way out the glove gets its input back at once: the game would hold Glover for 12 more frames. In an online
   game the sound's volume doesn't drop while the menu is open: the other players still play. */
#define RAMP_OPEN 13
#define RAMP_CLOSE 100
static int pauseRamp;
/* What the pane shows: its title (none for "PAUSED"), its rows, and a value for each row in a list of settings. The
   draw fills one each frame (pane_fill). The copy in pauseShown is what the pane showed when it began to close: it
   fades with those rows while the menu itself is already closed. */
#define PANE_ROWS NETPLAY_PANE_ROWS
#define PANE_TEXT NETPLAY_PANE_TEXT
typedef netplay_pane pane_t;
static pane_t pauseShown;
/* The blink of the chosen row: this machine's own count of game frames, which runs on while a game alone stops. */
static unsigned paneBlink;

/* Settings in the pause menu: 0 closed, 1 the sections' list (Graphics, Audio, Controls, Player, Appearance), 2 a
   section's rows. Appearance has two lists of its own (G64_SETTINGS_APPEARANCE_*): setOpen 3 is its list of them, 4
   one of them. The rows are the start screen's (g64settings.h), read again each frame. Row 0 of each list is Back.
   A list with values shows SET_ROWS rows at a time, and scrolls with the choice. */
#define SET_ROWS 5
static int setOpen, setSection, setSelection, setSub;

static int forge_unsaved(void);
int netplay_unsaved(void) { return netplay_editor() && forge_unsaved(); }
const char *netplay_leave_question(void) {
    /* The level editor's level has edits that no save has: they end with the game. */
    return netplay_unsaved() ? "Leave without saving?" : "Leave?";
}
const char *netplay_row_question(int row) {
    return row == G64_PAUSE_ROW_LOBBY ? "Back to the lobby?" : row == G64_PAUSE_ROW_HUB ? "Back to the hub?"
                                                                                       : netplay_leave_question();
}
/* The game the choice was made in: it isn't repeated in the next one. */
static int actionInstance;
static uint16_t lastButtons;
/* A list opens on a row that acts, or on one with a value. For PAUSE_QUIET frames it takes no A and no click: the second
   press of a quick double press would act there. */
#define PAUSE_QUIET 6
static int pauseQuiet;
/* The buttons held when the menu opened or closed. The game gets none of them until each is released: the press that
   closes the menu must not also jump or grab. */
static uint16_t heldBack;
static int8_t lastStickY;
/* Buttons that the mouse pressed in the pause menu (netplay_pause_mouse), taken by the next pause_menu. */
static uint16_t mousePressed;

/* The first shown row of a list that the mouse chose a row of, or -1: the list then stays where it is. The keys and
   the wheel let it follow the choice again. */
static int mouseFirst = -1;

static void pane_fill(pane_t *p);
static void ramp_log(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: pause ramp %d at frame %u", pauseRamp, iclient ? (unsigned)g64_iclient_frame(iclient) : 0u);
}

static void lists_close(void) {
    leaveAsk = askRow = 0;
    levelsOpen = 0;
    setOpen = 0;
    exitOpen = 0;
    cpOpen = 0;
    deluxeOpen = 0;
    optsOpen = 0;
    customOpen = 0;
    pauseQuiet = 0;
    mouseFirst = -1;
}

/* A test: the main list's rows, once each time the menu opens (tests/rom/pause_window.py, round rows). */
static void rows_log(void) {
    char line[256];
    int rows[G64_PAUSE_ROWS], i, n, at = 0;
    if (!getenv("G64_TEST_MENU_LOG"))
        return;
    n = pause_list(G64_PAUSE_MAIN_LIST, rows);
    for (i = 0; i < n && at < (int)sizeof line - 1; i++)
        at += snprintf(line + at, sizeof line - (size_t)at, "%s%s%s", i ? ", " : "", row_label(rows[i]),
                       row_gray(rows[i]) ? " (gray)" : "");
    plog_printf("menu test: the pause menu's rows: %s", line);
    n = pause_list(G64_PAUSE_EXIT_LIST, rows);
    for (i = 1, at = 0; i < n && at < (int)sizeof line - 1; i++)
        at += snprintf(line + at, sizeof line - (size_t)at, "%s%s", i > 1 ? ", " : "", row_label(rows[i]));
    plog_printf("menu test: the pause menu's ways out: %s", line);
}

void netplay_pause_toggle(void) {
    /* The pane fades out with what it showed. */
    if (pauseOpen) {
        pane_fill(&pauseShown);
        pauseRamp = RAMP_CLOSE + 1;
    } else {
        pauseRamp = 1;
    }
    pauseOpen = !pauseOpen;
    /* A test: G64_TEST_MENU_LOG=1 says in the log when the pause menu opens and closes (tests/rom/startscreen.py). */
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu is %s", pauseOpen ? "open" : "closed");
    if (pauseOpen)
        rows_log();
    ramp_log();
    pauseSelection = 0;
    lists_close();
    mousePressed = 0;
    heldBack = lastButtons;
}

/* Level select: this player may send themselves to a level when they may use the cheats' level select (the host,
   or everyone while the host lets them). The request is the Cheats window's (cheats.h, G64_CHEAT_SEND), with this
   player as the target. A host without cheats still takes this one request. A
   player in the Forge's edit mode stays where they are when sent: there the row is gray. */
static int level_select_allowed(void) {
    return active && iclient && !podCup && !netplay_canvas() && !netplay_forge_active() && !netplay_forge_waiting() &&
           (me == 0 || cheatView.open);
}
int netplay_level_select_allowed(void) { return level_select_allowed(); }
void netplay_level_select(int level) {
    if (!level_select_allowed() || level < 0 || level >= NETPLAY_HOST_LEVELS)
        return;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: level select sends this player to level %d", level);
    if (level != netplay_player_level(me))
        podChanged = 1;
    g64_iclient_cheat(iclient, G64_CHEAT_SEND, me, level, 0);
    pr_wait_for(PR_WAIT_LEVEL);
}

/* The pause menu's Checkpoint: the gates this player may go back to. The choice goes in their input for a few frames
   (G64_ACTION_CHECKPOINT with the gate in the stick's y, weemitt's g64players.h). Every player may: it is no cheat,
   as the game's own pause menu offers it. Gates the player hasn't reached aren't offered. */
int netplay_checkpoints(int *current) {
    *current = cpCurrent;
    return cpCount;
}
const char *netplay_checkpoint_name(int i) {
    static char name[24];
    if (i < 0 || i >= cpCount)
        return "Level start";
    snprintf(name, sizeof name, "Checkpoint %d", cpGates[i] + 1);
    return name;
}
void netplay_checkpoint_go(int i) {
    /* A script that hid the row sends nothing: the game refuses it too. */
    if (pauseHidden & (1u << G64_PAUSE_ROW_CHECKPOINT))
        return;
    action = 1;
    actionArg = i >= 0 && i < cpCount ? cpGates[i] + 1 : 0;
    actionFrames = ACTION_FRAMES;
    actionInstance = iclient ? g64_iclient_instance(iclient) : -1;
    practice_mark("checkpoint");
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: checkpoint sends this player to %s", netplay_checkpoint_name(i));
}

/* The list's place of a row in the Esc menu's rows, or -1. */
int netplay_pause_checkpoint_item(void) { return all_index(G64_PAUSE_ROW_CHECKPOINT); }
int netplay_pause_levels_item(void) { return all_index(G64_PAUSE_ROW_LEVELS); }

/* Opens Level select's list on the level this player is in. */
static void levels_open(void) {
    int here = netplay_player_level(me);
    levelsOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    levelsSelection = here >= 0 && here < NETPLAY_HOST_LEVELS ? here + 1 : 1;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the level list is open at row %d", levelsSelection);
}

static void cp_log(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu is at %s", cpSelection == 0 ? "Back" : netplay_checkpoint_name(cpSelection - 1));
}

/* Opens Checkpoint's list on this player's checkpoint. */
static void checkpoint_open(void) {
    cpOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    cpSelection = 1 + (cpCurrent >= 0 ? cpCurrent : 0);
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu shows Checkpoint, %d gates", cpCount);
    cp_log();
}

/* Exit's list: Back, then the ways out. */
static int exit_kinds(int rows[G64_PAUSE_ROWS]) { return pause_list(G64_PAUSE_EXIT_LIST, rows); }
static int exit_kind(int i) {
    int rows[G64_PAUSE_ROWS], n = exit_kinds(rows);
    return i >= 0 && i < n ? rows[i] : -2;
}

static void exit_log(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu is at %s", row_label(exit_kind(exitSelection)));
}

static void exit_open(int at) {
    exitOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    exitSelection = at;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu shows Exit");
    exit_log();
}

/* The list of Settings that shows (setOpen): Back, then the sections, a section's rows, Appearance's lists, or one of
   them. Returns how many. */
static int set_list(G64SettingRow rows[G64_SETTING_ROWS + 1]) {
    int i;
    memset(&rows[0], 0, sizeof rows[0]);
    rows[0].id = -1;
    rows[0].label = "Back";
    if (setOpen == 1 || setOpen == 3) {
        int first = setOpen == 1 ? 0 : G64_SETTINGS_APPEARANCE_FIRST;
        int count = setOpen == 1 ? G64_SETTINGS_SECTIONS : G64_SETTINGS_APPEARANCE_LISTS;
        for (i = 0; i < count; i++) {
            memset(&rows[1 + i], 0, sizeof rows[1 + i]);
            rows[1 + i].id = -1;
            rows[1 + i].label = g64_settings_label(first + i);
        }
        return 1 + count;
    }
    return 1 + g64_settings_rows(setOpen == 4 ? setSub : setSection, rows + 1, G64_SETTING_ROWS);
}

/* The first row that a pane of rows rows shows of a list of count: the choice is third from the top where the list
   allows. After the mouse chose a row the list stays, or its rows would run away from the pointer. */
static int list_first(int selection, int count, int rows) {
    int first = selection - 2;
    if (mouseFirst >= 0 && mouseFirst <= count - rows && selection >= mouseFirst && selection < mouseFirst + rows)
        return mouseFirst;
    if (first > count - rows)
        first = count - rows;
    return first < 0 ? 0 : first;
}

static void settings_log(void) {
    G64SettingRow rows[G64_SETTING_ROWS + 1];
    int count = set_list(rows);
    if (!getenv("G64_TEST_MENU_LOG") || setSelection < 0 || setSelection >= count)
        return;
    plog_printf("menu test: the pause menu is at %s%s%s%s", rows[setSelection].label, rows[setSelection].value[0] ? " " : "",
                rows[setSelection].value, (rows[setSelection].flags & G64_SETTING_OFF) ? " (gray)" : "");
}

static const char *settings_title(void) {
    return setOpen == 2 ? g64_settings_label(setSection)
           : setOpen == 3 ? g64_settings_label(G64_SETTINGS_APPEARANCE)
           : setOpen == 4 ? g64_settings_label(setSub)
                          : "Settings";
}

static void settings_shows(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu shows %s", setOpen ? settings_title() : "the menu");
}

/* Opens Settings' list of sections in the pause menu, at its first section. */
static void settings_open(void) {
    setOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    setSelection = 1;
    settings_shows();
    settings_log();
}

/* B, or A on Back: one list up. The main list is still at Settings. */
static void settings_back(void) {
    if (setOpen == 4) {
        setOpen = 3;
        setSelection = 1 + setSub - G64_SETTINGS_APPEARANCE_FIRST;
    } else if (setOpen == 2 || setOpen == 3) {
        setSelection = 1 + (setOpen == 3 ? G64_SETTINGS_APPEARANCE : setSection);
        setOpen = 1;
    } else {
        setOpen = 0;
    }
    settings_shows();
    if (setOpen)
        settings_log();
}

/* Mod options: the options of the packs' scripts (packopts.h) for the host, as the Esc menu's Mod options window has
   them. Row 0 is Back; then each option has a row, script by script, and an option with flags has one for each flag. */
static int opts_rows(const g64_pack_option *o) { return !o->set || o->hidden ? 0 : o->flags ? o->flags : 1; }
static int opts_count(void) {
    int s, n, count = 1;
    for (s = 0; s < G64_SCRIPTS_MAX; s++) {
        const g64_pack_option *o = netplay_options(s);
        for (n = 0; o && n < G64_PACK_OPTIONS; n++)
            count += opts_rows(&o[n]);
    }
    return count;
}
/* The option of row (1 and on), or -1. *script is its script, and *flag the row's flag, or -1 for an option without
   flags. */
static int opts_option(int row, int *script, int *flag) {
    int s, n;
    *flag = -1;
    *script = 0;
    for (s = 0; s < G64_SCRIPTS_MAX && row > 0; s++) {
        const g64_pack_option *o = netplay_options(s);
        for (n = 0; o && n < G64_PACK_OPTIONS; n++) {
            if (row <= opts_rows(&o[n])) {
                if (o[n].flags)
                    *flag = row - 1;
                *script = s;
                return n;
            }
            row -= opts_rows(&o[n]);
        }
    }
    return -1;
}
/* The label that a row's script gives it. */
static const char *opts_own_label(int row, int *script, char name[G64_OPTION_LABEL]) {
    int flag, n = opts_option(row, script, &flag);
    const g64_pack_option *o = netplay_options(*script);
    if (!o || n < 0)
        return "Back";
    if (flag < 0)
        snprintf(name, G64_OPTION_LABEL, "%s", o[n].label);
    else
        g64_pack_option_flag(&o[n], flag, name, G64_OPTION_LABEL);
    return name;
}
/* A label that two scripts use has its pack's name before it. The name is cut where the two would run into the value. */
#define OPTS_LABEL 22
static const char *opts_label(int row) {
    static char label[G64_OPTION_LABEL + OPTS_LABEL];
    char own[G64_OPTION_LABEL], other[G64_OPTION_LABEL];
    int script, i, at, room, count = opts_count();
    const char *text = opts_own_label(row, &script, own);
    snprintf(label, sizeof label, "%s", text);
    room = OPTS_LABEL - 1 - (int)strlen(text);
    for (i = 1; row > 0 && room > 0 && i < count; i++)
        if (strcmp(opts_own_label(i, &at, other), text) == 0 && at != script) {
            snprintf(label, sizeof label, "%.*s %s", room, netplay_script_name(script), text);
            break;
        }
    return label;
}
static const char *opts_value(int row) {
    static char text[NETPLAY_PANE_TEXT];
    int script, flag, n = opts_option(row, &script, &flag);
    const g64_pack_option *o = netplay_options(script);
    if (!o || n < 0)
        return "";
    if (flag >= 0)
        return (netplay_option(script, n) >> flag) & 1 ? "ON" : "OFF";
    g64_pack_option_text(&o[n], netplay_option(script, n), text, sizeof text);
    return text;
}
static void opts_log(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu is at %s%s%s", opts_label(optsSelection), optsSelection > 0 ? " " : "",
                    opts_value(optsSelection));
}
static void opts_open(void) {
    optsOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    optsSelection = opts_count() > 1 ? 1 : 0;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu shows Mod options");
    opts_log();
}
/* One step of an option, as on the start screen's page of the options: past either end it goes round to the other. A
   flag turns on or off. A held key's repeat steps only a number, and stops at its ends. */
static void opts_change(int row, int change, int repeat) {
    int script, flag, v, n = opts_option(row, &script, &flag);
    const g64_pack_option *o = netplay_options(script);
    if (!o || n < 0 || (repeat && (flag >= 0 || o[n].names[0] || g64_pack_option_switch(&o[n]))))
        return;
    if (flag >= 0) {
        v = netplay_option(script, n) ^ (1 << flag);
    } else {
        v = netplay_option(script, n) + change * (o[n].step > 0 ? o[n].step : 1);
        if (repeat && (v > o[n].max || v < o[n].min))
            return;
        v = v > o[n].max ? o[n].min : v < o[n].min ? g64_pack_option_clamp(&o[n], o[n].max) : v;
    }
    netplay_set_option(script, n, v);
    opts_log();
}

/* Custom: the option of a row (0 and on), CUSTOM_BACK for Back, CUSTOM_ADVANCED for the ADVANCED row, or -3 past
   the end. */
#define CUSTOM_BACK (-1)
#define CUSTOM_ADVANCED (-2)
static int custom_option(int row) {
    int i, at = 1;
    if (row == 0)
        return CUSTOM_BACK;
    for (i = 0; i < G64C_COUNT; i++)
        if (!g64CustomDefs[i].advanced && netplay_custom_has(i) && at++ == row)
            return i;
    if (at++ == row)
        return CUSTOM_ADVANCED;
    for (i = 0; customAdvanced && i < G64C_COUNT; i++)
        if (g64CustomDefs[i].advanced && netplay_custom_has(i) && at++ == row)
            return i;
    return -3;
}
static int custom_count(void) {
    int i, n = 2;
    for (i = 0; i < G64C_COUNT; i++)
        n += netplay_custom_has(i) && (!g64CustomDefs[i].advanced || customAdvanced);
    return n;
}
static const char *custom_label(int row) {
    int i = custom_option(row);
    return i >= 0 ? g64CustomDefs[i].label : i == CUSTOM_ADVANCED ? "ADVANCED" : "Back";
}
static const char *custom_value(int row) {
    static char text[NETPLAY_PANE_TEXT];
    int i = custom_option(row);
    text[0] = 0;
    if (i >= 0)
        g64_custom_text(i, netplay_custom_value(i), text, sizeof text);
    else if (i == CUSTOM_ADVANCED)
        snprintf(text, sizeof text, "%s", customAdvanced ? "ON" : "OFF");
    return text;
}
static void custom_log(void) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu is at %s%s%s", custom_label(customSelection),
                    custom_option(customSelection) == CUSTOM_BACK ? "" : " ", custom_value(customSelection));
}
static void custom_open(void) {
    customOpen = 1;
    pauseQuiet = PAUSE_QUIET;
    customSelection = 1;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu shows Custom");
    custom_log();
}
/* One step of a row's value. ADVANCED changes for anyone; an option only for the host. A held key's repeat steps only
   a number. */
static void custom_change(int row, int change, int repeat) {
    int i = custom_option(row);
    if (repeat && (i < 0 || g64CustomDefs[i].names))
        return;
    if (i == CUSTOM_ADVANCED) {
        customAdvanced = !customAdvanced;
    } else if (i >= 0 && netplay_custom_may_change()) {
        const g64_custom_def *d = &g64CustomDefs[i];
        int v = netplay_custom_value(i) + change * d->step;
        /* A press past an end of a list of names goes round; a number stops at its end. */
        if (d->names && v > d->max)
            v = d->min;
        else if (d->names && v < d->min)
            v = d->max;
        netplay_set_custom_value(i, v);
    } else {
        return;
    }
    custom_log();
}

static void deluxe_log(void) {
    if (!getenv("G64_TEST_MENU_LOG"))
        return;
    if (deluxeSelection == 0)
        plog_printf("menu test: the pause menu is at Back");
    else if (deluxeOpen == 1)
        plog_printf("menu test: the pause menu is at %s", g64_deluxe_menu(deluxeSelection - 1));
    else
        plog_printf("menu test: the pause menu is at %s %s", g64_deluxe_label(deluxeMenu, deluxeSelection - 1),
                    g64_deluxe_value(deluxeMenu, deluxeSelection - 1));
}

static int deluxe_count(void) { return 1 + (deluxeOpen == 1 ? g64_deluxe_menus() : g64_deluxe_rows(deluxeMenu)); }

int netplay_pause_open(void) { return pauseOpen; }
int netplay_pause_shown(void) { return active && (pauseOpen || pauseRamp > RAMP_CLOSE); }
int netplay_pause_selection(void) { return pauseSelection; }
int netplay_pause_items(void) {
    int rows[G64_PAUSE_ROWS];
    return pause_all(rows);
}
int netplay_pause_item_id(int i) { return all_kind(i); }
const char *netplay_pause_item(int i) { return all_kind(i) >= 0 ? row_label(all_kind(i)) : ""; }
int netplay_pause_item_gray(int i) { return row_gray(all_kind(i)); }
int netplay_pause_item_asks(int i) { return row_asks(all_kind(i)); }
int netplay_quit_requested(void) { return pauseQuit; }

void netplay_leave(void) { pauseQuit = 1; }
int netplay_lobby_requested(void) { return pauseLobby || lobbyCame; }
int netplay_pause_lobby_item(void) { return all_index(G64_PAUSE_ROW_LOBBY); }
int netplay_pause_practice_item(void) { return all_index(G64_PAUSE_ROW_PRACTICE); }
int netplay_pause_settings_item(void) { return all_index(G64_PAUSE_ROW_SETTINGS); }

/* Does what a row does without the pane's lists. */
static void kind_pick(int kind) {
    switch (kind) {
    case G64_PAUSE_ROW_INVITE:
        netplay_invite();
        break;
    case G64_PAUSE_ROW_CHECKPOINT:
        netplay_checkpoint_go(cpCurrent);
        break;
    case G64_PAUSE_ROW_HUB:
        if (pauseHidden & (1u << G64_PAUSE_ROW_HUB))
            break;
        action = 2;
        actionArg = 0;
        actionFrames = ACTION_FRAMES;
        actionInstance = iclient ? g64_iclient_instance(iclient) : -1;
        break;
    case G64_PAUSE_ROW_LOBBY:
        if (lobby_allowed()) {
            pauseLobby = 1;
            plog_printf("g64coopdx: the host takes everyone back to the lobby");
        }
        break;
    case G64_PAUSE_ROW_LEAVE:
        pauseQuit = 1;
        break;
    default:
        break;
    }
}

/* A list of the pane opens in place of any other, with the menu at its row. */
static void list_open(int kind) {
    if (!pauseOpen)
        netplay_pause_toggle();
    lists_close();
    pauseSelection = main_index(kind);
}

void netplay_pause_close(void) {
    if (pauseOpen)
        netplay_pause_toggle();
}

/* The Esc menu's choice of row i (netplay_pause_items). Rows with lists open them in the pane. */
void netplay_pause_pick(int item) {
    int kind = all_kind(item);
    if (kind < 0 || row_gray(kind))
        return;
    switch (kind) {
    case G64_PAUSE_ROW_LEVELS:
        list_open(kind);
        levels_open();
        break;
    case G64_PAUSE_ROW_PRACTICE:
        list_open(kind);
        practice_open();
        break;
    case G64_PAUSE_ROW_SETTINGS:
        list_open(kind);
        settings_open();
        break;
    default:
        kind_pick(kind);
        /* The pane's own rows close it too. A stopped game takes the choice only when it goes on. */
        if (kind == G64_PAUSE_ROW_HUB || kind == G64_PAUSE_ROW_CHECKPOINT)
            netplay_pause_close();
        break;
    }
}

/* The menu, driven by the local controller: Start opens it; up and down choose; A picks; B goes one list back; Start
 * closes it from any list. One press moves one row: after a move, the next one waits until the d-pad's up and down
 * and the stick are at rest. A key that drives both, or a press that two frames see, then can't move two rows. A
 * direction that is held on repeats (g64_pause_repeat). */
static int moveHeld;
static int repeatDir, repeatFrames;
static int8_t lastStickX;

/* The rules of each list for g64_pause_step. */
static int gray_main(void *ctx, int row) {
    (void)ctx;
    return main_gray(row);
}
static int gray_settings(void *ctx, int row) {
    G64SettingRow *rows = (G64SettingRow *)ctx;
    return (rows[row].flags & G64_SETTING_OFF) != 0;
}
static int value_settings(void *ctx, int row) {
    G64SettingRow *rows = (G64SettingRow *)ctx;
    return row > 0 && (setOpen == 2 || setOpen == 4) && (rows[row].flags & G64_SETTING_ARROWS) != 0;
}
static int value_deluxe(void *ctx, int row) {
    (void)ctx;
    return row > 0 && deluxeOpen == 2;
}
static int value_opts(void *ctx, int row) {
    int script, flag;
    (void)ctx;
    return opts_option(row, &script, &flag) >= 0;
}
/* A joiner's options show their values without arrows: only the host changes them. */
static int value_custom(void *ctx, int row) {
    int i = custom_option(row);
    (void)ctx;
    return i == CUSTOM_ADVANCED || (i >= 0 && netplay_custom_may_change());
}

/* Opens the question of a row, with No chosen. */
static void ask_open(int row) {
    leaveAsk = 1;
    askRow = row;
    leaveSelection = LEAVE_NO;
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu asks %s", netplay_row_question(askRow));
}

/* Level select's list: up and down choose, left and right go a pane's rows at a time, A sends this player there. */
static void levels_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {LEVEL_LIST, 1, G64_PAUSE_PAGES, LEVEL_ROWS, NULL, NULL, NULL};
    int what;
    /* The host may stop letting everyone while the list is open: it closes. */
    if (!level_select_allowed()) {
        levelsOpen = 0;
        return;
    }
    what = g64_pause_step(&r, &levelsSelection, k, NULL);
    if (what == G64_PAUSE_MOVED && getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the level list is at row %d", levelsSelection);
    if (what == G64_PAUSE_CLOSE)
        netplay_pause_toggle();
    else if (what == G64_PAUSE_BACK)
        levelsOpen = 0;
    else if (what == G64_PAUSE_PICKED && netplay_unsaved() && levelsSelection - 1 != netplay_player_level(me)) {
        askLevel = levelsSelection - 1;
        ask_open(G64_PAUSE_ROW_LEVELS);
    } else if (what == G64_PAUSE_PICKED) {
        netplay_level_select(levelsSelection - 1);
        netplay_pause_toggle();
    }
}
/* Checkpoint's list: as Level select's. A on a gate sends this player there and closes the menu. */
static void checkpoint_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {cp_list(), 1, G64_PAUSE_PAGES, LEVEL_ROWS, NULL, NULL, NULL};
    int what = g64_pause_step(&r, &cpSelection, k, NULL);
    if (what == G64_PAUSE_MOVED)
        cp_log();
    if (what == G64_PAUSE_CLOSE)
        netplay_pause_toggle();
    else if (what == G64_PAUSE_BACK)
        cpOpen = 0;
    else if (what == G64_PAUSE_PICKED) {
        netplay_checkpoint_go(cpSelection - 1);
        netplay_pause_toggle();
    }
}
/* Exit's list: a row acts at once, or asks first (g64_pause_asks). */
static void exit_menu(const g64_pause_keys *k) {
    int rows[G64_PAUSE_ROWS], count = exit_kinds(rows), kind;
    g64_pause_list_rules r = {count, 1, G64_PAUSE_FLAT, 0, NULL, NULL, NULL};
    int what = g64_pause_step(&r, &exitSelection, k, NULL);
    if (what == G64_PAUSE_MOVED)
        exit_log();
    if (what == G64_PAUSE_CLOSE) {
        netplay_pause_toggle();
        return;
    }
    if (what == G64_PAUSE_BACK) {
        exitOpen = 0;
        settings_shows();
        return;
    }
    if (what != G64_PAUSE_PICKED)
        return;
    kind = rows[exitSelection];
    if (row_asks(kind)) {
        ask_open(kind);
        return;
    }
    kind_pick(kind);
    netplay_pause_toggle();
}
/* The question of a row of Exit's list: Yes acts, No and B go back to the list at the row that asked. */
static void ask_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {LEAVE_ITEMS, 0, G64_PAUSE_FLAT, 0, NULL, NULL, NULL};
    int what = g64_pause_step(&r, &leaveSelection, k, NULL);
    if (what == G64_PAUSE_CLOSE) {
        netplay_pause_toggle();
        return;
    }
    if (what == G64_PAUSE_BACK || (what == G64_PAUSE_PICKED && leaveSelection == LEAVE_NO)) {
        leaveAsk = askRow = 0;
        return;
    }
    if (what == G64_PAUSE_PICKED) {
        int row = askRow;
        if (row == G64_PAUSE_ROW_LEVELS)
            netplay_level_select(askLevel);
        else
            kind_pick(row);
        leaveAsk = askRow = 0;
        /* The other rows end the game. */
        if (row == G64_PAUSE_ROW_HUB || row == G64_PAUSE_ROW_LEVELS)
            netplay_pause_toggle();
    }
}
/* The Deluxe style's lists: as Settings' lists, with values that change nothing. */
static void deluxe_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {deluxe_count(), 1, G64_PAUSE_VALUES, 0, NULL, value_deluxe, NULL};
    int change, what = g64_pause_step(&r, &deluxeSelection, k, &change);
    if (what == G64_PAUSE_CLOSE) {
        netplay_pause_toggle();
        return;
    }
    if (what == G64_PAUSE_BACK) {
        if (deluxeOpen == 2) {
            deluxeOpen = 1;
            deluxeSelection = 1 + deluxeMenu;
        } else {
            deluxeOpen = 0;
        }
        if (deluxeOpen)
            deluxe_log();
        return;
    }
    if (what == G64_PAUSE_MOVED) {
        deluxe_log();
        return;
    }
    if (deluxeOpen == 2 && what == G64_PAUSE_CHANGED && k->repeat)
        return;
    if (deluxeOpen == 2 && (what == G64_PAUSE_CHANGED || what == G64_PAUSE_PICKED)) {
        g64_deluxe_change(deluxeMenu, deluxeSelection - 1, what == G64_PAUSE_CHANGED ? change : 1);
        deluxe_log();
        return;
    }
    if (deluxeOpen == 1 && what == G64_PAUSE_PICKED) {
        deluxeMenu = deluxeSelection - 1;
        deluxeOpen = 2;
        pauseQuiet = PAUSE_QUIET;
        deluxeSelection = 1;
        if (getenv("G64_TEST_MENU_LOG"))
            plog_printf("menu test: the pause menu shows %s", g64_deluxe_menu(deluxeMenu));
        deluxe_log();
    }
}
/* Mod options' list: left and right change an option by its step, A steps it on. */
static void opts_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {opts_count(), 1, G64_PAUSE_VALUES, 0, NULL, value_opts, NULL};
    int change, what;
    /* The host's options are gone (the game ended for the pack): the list closes. */
    if (!netplay_has_options()) {
        optsOpen = 0;
        return;
    }
    what = g64_pause_step(&r, &optsSelection, k, &change);
    if (what == G64_PAUSE_MOVED)
        opts_log();
    else if (what == G64_PAUSE_CLOSE)
        netplay_pause_toggle();
    else if (what == G64_PAUSE_BACK)
        optsOpen = 0;
    else if (what == G64_PAUSE_CHANGED)
        opts_change(optsSelection, change, k->repeat);
    else if (what == G64_PAUSE_PICKED)
        opts_change(optsSelection, 1, 0);
}
/* Custom's list: left and right change a value by its step, A steps it on. */
static void custom_menu(const g64_pause_keys *k) {
    g64_pause_list_rules r = {custom_count(), 1, G64_PAUSE_VALUES, 0, NULL, value_custom, NULL};
    int change, what;
    if (!netplay_custom_shows()) {
        customOpen = 0;
        return;
    }
    what = g64_pause_step(&r, &customSelection, k, &change);
    if (what == G64_PAUSE_MOVED)
        custom_log();
    else if (what == G64_PAUSE_CLOSE)
        netplay_pause_toggle();
    else if (what == G64_PAUSE_BACK)
        customOpen = 0;
    else if (what == G64_PAUSE_CHANGED)
        custom_change(customSelection, change, k->repeat);
    else if (what == G64_PAUSE_PICKED && value_custom(NULL, customSelection))
        custom_change(customSelection, 1, 0);
}
/* Settings' lists: up and down choose (past the gray rows), left and right change a row's value, A opens a section,
   changes a value, or opens the window that a row names, B goes one list up. */
static void settings_menu(const g64_pause_keys *k) {
    G64SettingRow rows[G64_SETTING_ROWS + 1];
    int count = set_list(rows), change, what;
    g64_pause_list_rules r = {count, 1, G64_PAUSE_VALUES, 0, gray_settings, value_settings, rows};
    G64SettingRow *row;
    what = g64_pause_step(&r, &setSelection, k, &change);
    if (what == G64_PAUSE_CLOSE) {
        netplay_pause_toggle();
        return;
    }
    if (what == G64_PAUSE_BACK) {
        settings_back();
        return;
    }
    if (what == G64_PAUSE_MOVED) {
        settings_log();
        return;
    }
    row = &rows[setSelection];
    if (what == G64_PAUSE_CHANGED) {
        if (k->repeat && !g64_setting_counts(row->id))
            return;
        g64_setting_change(row->id, change);
        settings_log();
        return;
    }
    if (what != G64_PAUSE_PICKED)
        return;
    if (setOpen == 1 && setSelection - 1 == G64_SETTINGS_APPEARANCE) {
        setOpen = 3;
        pauseQuiet = PAUSE_QUIET;
        setSelection = 1;
        settings_shows();
        settings_log();
    } else if (setOpen == 1 || setOpen == 3) {
        if (setOpen == 1)
            setSection = setSelection - 1;
        else
            setSub = G64_SETTINGS_APPEARANCE_FIRST + setSelection - 1;
        setOpen = setOpen == 1 ? 2 : 4;
        pauseQuiet = PAUSE_QUIET;
        setSelection = 1;
        settings_shows();
        settings_log();
    } else if (row->flags & G64_SETTING_WINDOW) {
        g64_setting_open(row->id);
    } else if (row->flags & G64_SETTING_ARROWS) {
        g64_setting_change(row->id, 1);
        settings_log();
    }
}

int menu_is_open(void);

/* One game frame of the pane's animation. */
static void pause_ramp_step(void) {
    paneBlink++;
    if (pauseOpen && pauseStyle == G64_PAUSE_DELUXE)
        deluxeTicks++;
    if (pauseRamp >= 1 && pauseRamp < RAMP_OPEN)
        pauseRamp++;
    else if (pauseRamp > RAMP_CLOSE && pauseRamp < RAMP_CLOSE + 12)
        pauseRamp++;
    else if (pauseRamp >= RAMP_CLOSE + 12)
        pauseRamp = 0;
    else
        return;
    ramp_log();
    if (pauseRamp == RAMP_OPEN && getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu takes input");
}
static void practice_open(void) {
    /* Milestone 11: the pause menu's Practice opens the practice ROM's menu (the four C buttons') in place of its
       own list. */
    if (pauseOpen)
        netplay_pause_toggle();
    pr_menu_values();
    pr_menu_show();
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu opens the practice menu");
}
/* ---- The practice menu (docs/console-faithful.md, milestone 11): the practice ROM's menu, its quick actions and
   bindings, its HUD and its recordings, in practice's sessions. The menu and the HUD are this machine's own drawing.
   What changes the game goes to the host as a cheat request (cheats.h), and comes back as a session event at a
   confirmed frame. A recording plays back through the player's own input, which the session confirms. */

/* The recording's own slot, after the player's ten. */
#define PR_RECORD_SLOT PR_SLOTS
/* 30 minutes of game frames at 30 a second. */
#define PR_RECORD_MAX (30 * 60 * 30)
/* A save or load at a frame goes this many frames after the frame the player's game runs now. */
#define PR_AT_MARGIN 6

typedef struct {
    uint16_t b;
    int8_t x, y;
} pr_rec_input;
static pr_rec_input *prRec;
static int prRecCount, prRecFrame, prRecording, prPlaying;
static uint32_t prRecStart;      /* the frame of the recording's save, or of its playback's load */
static int prRecCheck;           /* 1: the save at prRecStart is not yet seen; 2: the load */
static unsigned prRecCounter;    /* the saves or loads before it */
static int prRecInstance = -1;
static int prInstance = -1;      /* the instance this machine plays in, as last seen */
static int prInstanceFrames;     /* window frames in it */
static int prWarpGive;           /* 1: Warp's lives, garibs and power-up go to the next level */
static int prLoadLevel = -1;     /* a load that waits for its slot's level, or -1 */
static int prLoadFrom;           /* the instance it was asked in */
static int prLoadSlot;
static int prSettingsStatus;     /* 0 none, 1 saved, 2 loaded, 3 defaults, 4 failed */
static int prLivesWant = -1, prHealthWant = -1;
static int prWantSaveFile;
static uint16_t prPad2;

static void pr_settings_file(char *out, size_t size) { practice_file(out, size, "practice-settings.txt"); }

static int pr_settings_load(void) {
    char path[1100];
    size_t len = 0;
    unsigned char *d;
    pr_settings s;
    pr_settings_default(&s);
    pr_settings_file(path, sizeof path);
    d = read_whole(path, 1 << 16, &len);
    if (!d)
        return -1;
    if (pr_settings_parse(&s, (const char *)d, len) < 0) {
        free(d);
        return -1;
    }
    free(d);
    pr_set = s;
    return 0;
}

static int pr_settings_save(void) {
    char text[4096], path[1100];
    int n = pr_settings_write(&pr_set, text, sizeof text);
    if (n < 0)
        return -1;
    pr_settings_file(path, sizeof path);
    write_whole(path, text, (size_t)n);
    return 0;
}

static void pr_ball_send(void) {
    if (netplay_practice() && pr_set.ballNormal != netplay_normal_ball())
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_BALL, pr_set.ballNormal);
}

static void pr_session_start(void) {
    if (!prRec)
        prRec = malloc(sizeof *prRec * PR_RECORD_MAX);
    pr_menus_init();
    pr_settings_default(&pr_set);
    prSettingsStatus = pr_settings_load() == 0 ? 2 : 0;
    prRecCount = prRecFrame = prRecording = prPlaying = prRecCheck = 0;
    prRecInstance = prInstance = -1;
    prInstanceFrames = prWarpGive = 0;
    prLoadLevel = -1;
    prLivesWant = prHealthWant = -1;
    memset(&prWait, 0, sizeof prWait);
    prSoundKey = -1;
    prWantSaveFile = 0;
    prPad2 = 0;
    prInspectHave = 0;
}

void netplay_practice_pad2(unsigned short buttons) { prPad2 = buttons; }

/* Show missed taps (milestone 13). The console reads the controller once a game frame: a tap that starts and ends
   between two reads never reaches the game. The window keeps such a tap until the next frame, so the game gets it.
   The tool counts the taps that the console would have missed, and the input display shows their buttons in orange
   for two seconds. A press, a release and a press again within one frame count as nothing: the window does not keep
   them apart. */
#define PR_TAP_BUTTONS 14
#define PR_TAP_SHOW 40 /* game frames: two seconds */
static const uint16_t prTapBits[PR_TAP_BUTTONS] = {PR_A,  PR_B,    PR_Z,    PR_START, PR_L,   PR_R,     PR_UP,
                                                   PR_DOWN, PR_LEFT, PR_RIGHT, PR_CUP, PR_CDOWN, PR_CLEFT, PR_CRIGHT};
static struct {
    uint32_t total, count[PR_TAP_BUTTONS];
    uint16_t last, pending;
    uint8_t show[PR_TAP_BUTTONS];
} prTaps;

void netplay_practice_taps(unsigned short missed) { prTaps.pending |= missed; }

/* Once a game frame. */
static void pr_taps_step(void) {
    uint16_t missed = pr_state.missedTaps ? prTaps.pending : 0;
    int i;
    prTaps.pending = 0;
    if (!pr_state.missedTaps)
        return;
    for (i = 0; i < PR_TAP_BUTTONS; i++) {
        if (prTaps.show[i] > 0)
            prTaps.show[i]--;
        if (missed & prTapBits[i]) {
            prTaps.count[i]++;
            prTaps.total++;
            prTaps.show[i] = PR_TAP_SHOW;
        }
    }
    if (missed) {
        prTaps.last = missed;
        if (getenv("G64_TEST_PRACTICE_LOG"))
            plog_printf("practice: missed taps %u, the last %04x", (unsigned)prTaps.total, (unsigned)missed);
    }
}

static int pr_tap_shown(uint16_t bit) {
    int i;
    for (i = 0; i < PR_TAP_BUTTONS; i++)
        if (prTapBits[i] == bit)
            return pr_state.missedTaps && prTaps.show[i] > 0;
    return 0;
}

/* The timing strip (milestone 13): the practice ROM's band of black and white blocks at the picture's bottom edge,
   drawn on every frame that the window draws. tools/stripdecode.py reads it from a video capture. The band and the
   CRC are the console's; docs/console-faithful.md says what each value is on the PC. */
#define STRIP_X 16
#define STRIP_Y 204
#define STRIP_BLOCK_W 8
#define STRIP_BLOCK_H 4
#define STRIP_COLS 36
#define STRIP_DATA_ROWS 6
#define STRIP_PAYLOAD 24
#define STRIP_VERSION 1

static uint16_t pr_crc16(const uint8_t *p, int n) {
    uint16_t crc = 0xFFFF;
    int i, b;
    for (i = 0; i < n; i++) {
        crc ^= (uint16_t)(p[i] << 8);
        for (b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

static void pr_put16(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

/* The values of this drawn frame. Fields that have no meaning on the PC are 0. */
static void pr_strip_payload(uint8_t *p, int text) {
    uint8_t flags = 0;
    int ran = prStrip.ran;
    prStrip.ran = 0;
    prStrip.draws++;
    if (ran)
        prStrip.swaps++;
    flags |= ran ? 0x01 : 0;
    flags |= practiceGate.paused ? 0x40 : 0;
    flags |= pr_menu_open ? 0x80 : 0;
    p[0] = STRIP_VERSION;
    p[1] = flags;
    pr_put16(p + 2, prStrip.draws);
    pr_put16(p + 4, 0);
    pr_put16(p + 6, prStrip.msgs);
    pr_put16(p + 8, prStrip.msgs);
    pr_put16(p + 10, (unsigned)prStrip.counters[0]);
    pr_put16(p + 12, (unsigned)prStrip.counters[1]);
    pr_put16(p + 14, (unsigned)prStrip.counters[2]);
    pr_put16(p + 16, prStrip.swaps);
    p[18] = (uint8_t)prStrip.counters[2];
    p[19] = (uint8_t)prStrip.counters[4];
    p[20] = (uint8_t)((prStrip.counters[3] & 15) | (ran ? 1 : 0) << 4);
    p[21] = prStrip.levelStarts;
    p[22] = 0;
    p[23] = (uint8_t)((prStrip.counters[5] & 3) | (text ? 4 : 0));
    pr_put16(p + STRIP_PAYLOAD, pr_crc16(p, STRIP_PAYLOAD));
}

/* A black band, then the white blocks: runs of white in a row are one rectangle. Row 0 is the ruler. */
static void pr_strip_draw(pr_draw *d) {
    uint8_t p[STRIP_PAYLOAD + 2];
    int row, col, i;
    if (!pr_set.timingStrip)
        return;
    pr_strip_payload(p, d->count > 0);
    pr_draw_rect(d, STRIP_X, STRIP_Y, STRIP_X + STRIP_COLS * STRIP_BLOCK_W,
                 STRIP_Y + (STRIP_DATA_ROWS + 1) * STRIP_BLOCK_H, 0x000000FFu);
    for (row = 0; row <= STRIP_DATA_ROWS; row++)
        for (col = 0; col < STRIP_COLS; col = i) {
            int bit = (row - 1) * STRIP_COLS + col;
            int white = row == 0 ? !(col & 1) : bit < (int)sizeof p * 8 && (p[bit / 8] << (bit % 8) & 0x80);
            for (i = col + 1; i < STRIP_COLS && row > 0; i++) {
                int b2 = (row - 1) * STRIP_COLS + i;
                int w2 = b2 < (int)sizeof p * 8 && (p[b2 / 8] << (b2 % 8) & 0x80);
                if (w2 != white)
                    break;
            }
            if (white)
                pr_draw_rect(d, STRIP_X + col * STRIP_BLOCK_W, STRIP_Y + row * STRIP_BLOCK_H,
                             STRIP_X + i * STRIP_BLOCK_W, STRIP_Y + (row + 1) * STRIP_BLOCK_H, 0xFFFFFFFFu);
        }
}
int netplay_practice_take_save_file(void) {
    int r = prWantSaveFile;
    prWantSaveFile = 0;
    return r;
}
int netplay_practice_menu_open(void) { return netplay_practice() && pr_menu_open; }

static void pr_load_level(int slot, int level);

static void pr_record_stop(const char *why) {
    if (prRecording) {
        /* TrimChord: the stick of the binding that stopped it is no part of the run. */
        int stick = pr_bind_stick(&pr_set, PR_ACT_RECORD), n;
        for (n = 0; n < 12 && prRecCount > 0 && stick != PR_STICK_NONE; n++) {
            const pr_rec_input *r = &prRec[prRecCount - 1];
            if (r->b != 0 || pr_stick_dir(r->x, r->y) != stick)
                break;
            prRecCount--;
        }
    }
    prRecording = 0;
    if (why)
        pr_message(why);
}

static uint32_t pr_at_frame(void) {
    uint32_t frame = g64_iclient_frame(iclient), confirmed = g64_iclient_confirmed(iclient);
    uint32_t lead = frame > confirmed ? frame - confirmed : 0;
    return frame + (lead + 3 > PR_AT_MARGIN ? lead + 3 : PR_AT_MARGIN);
}

static int pr_at_send(int op, int slot, uint32_t frame) {
    uint32_t f = frame & G64_PRACTICE_FRAME_MASK;
    return g64_iclient_cheat(iclient, op, me, slot | (int)(f >> 8) << 4, (int)(f & 0xFF));
}

static void pr_record_toggle(void) {
    if (prRecording) {
        pr_record_stop("recording stopped");
        return;
    }
    if (practiceGate.paused || practiceGate.slow > 1 || !prRec) {
        pr_message("recording stopped");
        return;
    }
    if (!prt_in_level() || g64_iclient_moving(iclient))
        return;
    prPlaying = 0;
    prRecStart = pr_at_frame();
    prRecCounter = rb_engine_slot_saves();
    if (pr_at_send(G64_CHEAT_SAVE_AT, PR_RECORD_SLOT, prRecStart) != 0)
        return;
    prRecCheck = 1;
    prRecCount = 0;
    prRecording = 1;
    prRecInstance = g64_iclient_instance(iclient);
    practice_log("record");
    pr_message("recording");
}

static void pr_play(void) {
    int level = rb_engine_slot_level(PR_RECORD_SLOT);
    prRecording = 0;
    if (prRecCount == 0) {
        pr_message("nothing recorded");
        return;
    }
    if (practiceGate.paused || practiceGate.slow > 1 || g64_iclient_moving(iclient) || level < 0) {
        pr_message("playback stopped");
        return;
    }
    if (level != g64_iclient_level(iclient)) {
        pr_load_level(PR_RECORD_SLOT, level);
        return;
    }
    prRecStart = pr_at_frame();
    prRecCounter = rb_engine_slot_loads();
    if (pr_at_send(G64_CHEAT_LOAD_AT, PR_RECORD_SLOT, prRecStart) != 0)
        return;
    prRecCheck = 2;
    prRecFrame = 0;
    prPlaying = 1;
    prRecInstance = g64_iclient_instance(iclient);
    practice_mark("load");
    practice_log("play");
    pr_message("playing");
}

/* One step of the player's input into the recording, or out of it. frame is the frame the step runs. */
static void pr_record_step(rb_input *in, int ownPress) {
    uint32_t frame = g64_iclient_frame(iclient);
    if ((prRecording || prPlaying) && g64_iclient_instance(iclient) != prRecInstance) {
        prRecording = prPlaying = prRecCheck = 0;
        return;
    }
    if (prPlaying && frame >= prRecStart) {
        if (pr_menu_open || practiceGate.paused || practiceGate.slow > 1 || ownPress) {
            /* A press of the player's own takes the controls back. */
            prPlaying = 0;
            pr_message("playback stopped");
            return;
        }
        prRecFrame = (int)(frame - prRecStart);
        if (prRecFrame >= prRecCount) {
            prPlaying = 0;
            pr_message("playback done");
            return;
        }
        in->buttons = prRec[prRecFrame].b;
        /* A recording from a file may hold any stick: it plays back as far as a controller's stick goes. */
        in->x = prRec[prRecFrame].x;
        in->y = prRec[prRecFrame].y;
        if (!rb_push_is(in->buttons, in->x, in->y)) {
            in->x = rb_push_stick(in->x);
            in->y = rb_push_stick(in->y);
        }
        prRecFrame++;
    } else if (prRecording && frame >= prRecStart) {
        if (practiceGate.paused || practiceGate.slow > 1) {
            pr_record_stop("recording stopped");
            return;
        }
        if (prRecCount >= PR_RECORD_MAX) {
            pr_record_stop("recording stopped: 30 minutes is the limit");
            return;
        }
        if (frame - prRecStart == (uint32_t)prRecCount) {
            prRec[prRecCount].b = in->buttons;
            prRec[prRecCount].x = in->x;
            prRec[prRecCount].y = in->y;
            prRecCount++;
        }
    }
}

/* The save or load of a recording is seen once its frame is confirmed: the host put it on that frame, or dropped it. */
static void pr_record_check(void) {
    if (!prRecCheck || g64_iclient_confirmed(iclient) <= prRecStart)
        return;
    if (prRecCheck == 1 && rb_engine_slot_saves() == prRecCounter) {
        prRecording = 0;
        prRecCount = 0;
        pr_message("nothing recorded");
    } else if (prRecCheck == 2 && rb_engine_slot_loads() == prRecCounter) {
        prPlaying = 0;
        pr_message("playback stopped");
    }
    prRecCheck = 0;
}

static void pr_wait_for(int what) {
    unsigned now = what == PR_WAIT_SAVE ? rb_engine_slot_saves() : rb_engine_slot_loads();
    /* Two of a kind: the wait is for the second one. */
    prWait.count = (what == prWait.what ? prWait.count : now) + 1;
    prWait.what = what;
    prWait.frames = PR_WAIT_FRAMES;
    prWait.instance = g64_iclient_instance(iclient);
    prWait.text[0] = 0;
}

/* 1 while the gate of frame advance lets frames run: for a request, for a load that waited for its level, for a choice
   in the player's input (Checkpoint), and on the way to another level, where there is no frame to hold. The game draws
   nothing in a level's first frame, not even the pause menu: the second one is the first that can be held. */
static int pr_wait_runs(void) {
    return prWait.what != PR_WAIT_NONE || (prLoadLevel >= 0 && g64_iclient_instance(iclient) != prLoadFrom) ||
           actionFrames > 0 || g64_iclient_moving(iclient) || g64_iclient_frame(iclient) <= 1;
}

/* After each frame of the local game: whether what the request asked for has happened. */
static void pr_wait_check(void) {
    int done = prWait.what == PR_WAIT_SAVE   ? (int)(rb_engine_slot_saves() - prWait.count) >= 0
               : prWait.what == PR_WAIT_LOAD ? (int)(rb_engine_slot_loads() - prWait.count) >= 0
                                             : g64_iclient_instance(iclient) != prWait.instance;
    if (prWait.what == PR_WAIT_NONE)
        return;
    if (done && prWait.text[0])
        pr_message(prWait.text);
    else if (!done && prWait.frames <= 0 && prWait.what == PR_WAIT_LEVEL)
        prLoadLevel = -1; /* the level never came: no load waits for it */
    if (done || prWait.frames <= 0)
        prWait.what = PR_WAIT_NONE;
}

static void pr_save(void) {
    if (!netplay_practice() || g64_iclient_moving(iclient))
        return;
    netplay_practice_set_slot(pr_state.slot);
    netplay_practice_save();
    snprintf(prWait.text, sizeof prWait.text, "saved state %d", pr_state.slot + 1);
}

/* Loads the chosen slot, whose level this player is in. */
static void pr_load_slot(void) {
    if (!netplay_practice_can_load())
        return;
    netplay_practice_load();
    snprintf(prWait.text, sizeof prWait.text, "loaded state %d", practiceSlot + 1);
}

/* The level of a slot first: its load, or the recording's playback, waits for it. */
static void pr_load_level(int slot, int level) {
    prLoadLevel = level;
    prLoadSlot = slot;
    prLoadFrom = g64_iclient_instance(iclient);
    g64_iclient_cheat(iclient, G64_CHEAT_SEND, me, level, 0);
    pr_wait_for(PR_WAIT_LEVEL);
}

static void pr_load(void) {
    int level = rb_engine_slot_level(pr_state.slot);
    if (!netplay_practice() || g64_iclient_moving(iclient))
        return;
    if (level < 0) {
        pr_message("slot is empty");
        return;
    }
    netplay_practice_set_slot(pr_state.slot);
    if (level != g64_iclient_level(iclient)) {
        pr_load_level(pr_state.slot, level);
    } else {
        pr_load_slot();
    }
}

static void pr_slow_set(void) {
    netplay_practice_set_slow(pr_state.slowMotion + 1);
    if (prRecording)
        pr_record_stop("recording stopped");
}

void prt_slow(void) { pr_slow_set(); }

void prt_action(int action) {
    if (!netplay_practice())
        return;
    switch (action) {
    case PR_ACT_RESET:
        netplay_practice_reset();
        break;
    case PR_ACT_WARP:
        if (pr_state.warpLevel < PR_WARP_LEVELS) {
            g64_iclient_cheat(iclient, G64_CHEAT_SEND, me, pr_state.warpLevel, 0);
            pr_wait_for(PR_WAIT_LEVEL);
            prWarpGive = pr_state.warpLives || pr_state.warpGaribs || pr_state.warpPower;
            practice_log("warp");
        }
        break;
    case PR_ACT_FRAME_ADVANCE:
        netplay_practice_set_paused(!practiceGate.paused);
        if (practiceGate.paused && prRecording)
            pr_record_stop("recording stopped");
        break;
    case PR_ACT_FRAME_STEP:
        netplay_practice_step();
        break;
    case PR_ACT_SLOW_MOTION:
        pr_state.slowMotion = (uint8_t)(practiceGate.slow % 4);
        pr_slow_set();
        break;
    case PR_ACT_HUD:
        pr_state.hudHidden ^= 1;
        practice_log(pr_state.hudHidden ? "HUD hidden" : "HUD shown");
        break;
    case PR_ACT_CHECKPOINT:
        netplay_checkpoint_go(cpCurrent);
        break;
    case PR_ACT_GOTO_CHECKPOINT:
        /* 0 is the level's start; n is the n-th checkpoint reached. */
        if (pr_state.checkpoint == 0)
            netplay_practice_reset();
        else if (pr_state.checkpoint <= cpCount)
            netplay_checkpoint_go(pr_state.checkpoint - 1);
        break;
    case PR_ACT_SAVE_STATE:
        pr_save();
        break;
    case PR_ACT_LOAD_STATE:
        pr_load();
        break;
    case PR_ACT_RECORD:
        pr_record_toggle();
        break;
    case PR_ACT_PLAY:
        pr_play();
        break;
    default:
        break;
    }
}

const char *G64InputLabel(int input);
const char *prt_button(int button) {
    /* The inputs' order is g64hide.c's. */
    static const struct {
        int button;
        const char *n64;
    } inputs[] = {{PR_A, "A"}, {PR_B, "B"}, {PR_Z, "Z"}, {PR_START, "Start"}, {PR_L, "L"}, {PR_R, "R"}};
    /* The next call of G64InputLabel writes over its name: each button's name is kept here. */
    static char names[sizeof inputs / sizeof inputs[0]][16];
    int i;
    for (i = 0; i < (int)(sizeof inputs / sizeof inputs[0]); i++)
        if (inputs[i].button == button) {
            const char *own = G64InputLabel(i);
            snprintf(names[i], sizeof names[i], "%s", own && own[0] ? own : inputs[i].n64);
            return names[i];
        }
    return "";
}

int prt_in_level(void) { return netplay_practice() && !g64_iclient_moving(iclient) && G64PlayerInLevel(me); }
int prt_paused(void) { return practiceGate.paused; }
int prt_checkpoints(void) { return prt_in_level() ? cpCount + 1 : 0; }

void prt_slot_text(char *buf, int size, int slot) {
    int level = rb_engine_slot_level(slot);
    if (level < 0)
        snprintf(buf, (size_t)size, "empty");
    else
        snprintf(buf, (size_t)size, "%s", g64_level_name(level));
}

void prt_pool_text(char *buf, int size) {
    int i, n = 0;
    for (i = 0; i < PR_SLOTS; i++)
        n += rb_engine_slot_level(i) >= 0;
    snprintf(buf, (size_t)size, "%d of %d used", n, PR_SLOTS);
}

void prt_recording_text(char *buf, int size) {
    if (prRecording)
        snprintf(buf, (size_t)size, "recording %d", prRecCount);
    else if (prPlaying)
        snprintf(buf, (size_t)size, "playing %d/%d", prRecFrame, prRecCount);
    else
        snprintf(buf, (size_t)size, "%d frames", prRecCount);
}

/* Savestate and recording files (milestone 13), in the settings folder: practice-state-N.bin for slot N and
   practice-recording.bin. A file fills a slot; a load of the slot is a session event as always. */
static void pr_state_file_name(char *path, size_t size, int recording) {
    char name[40];
    if (recording)
        snprintf(name, sizeof name, "practice-recording.bin");
    else
        snprintf(name, sizeof name, "practice-state-%d.bin", pr_state.slot + 1);
    practice_file(path, size, name);
}

static void pr_file_log(const char *what) {
    if (getenv("G64_TEST_PRACTICE_LOG"))
        plog_printf("practice: file: %s", what);
    pr_message(what);
}

static void pr_file_write(int recording) {
    int slot = recording ? PR_RECORD_SLOT : pr_state.slot, level = rb_engine_slot_level(slot), k;
    size_t stateSize = 0, size, n;
    const uint8_t *state = rb_engine_slot_bytes(slot, &stateSize);
    uint8_t *file, *inputs = NULL;
    char path[1100];
    if (!state || level < 0 || (recording && (prRecCount <= 0 || prRecording))) {
        pr_file_log(recording ? "nothing recorded" : "the slot is empty");
        return;
    }
    size = g64_statefile_size(stateSize, recording ? prRecCount : 0);
    file = size ? malloc(size) : NULL;
    if (recording && file) {
        inputs = malloc(4 * (size_t)prRecCount);
        for (k = 0; inputs && k < prRecCount; k++) {
            inputs[4 * k] = (uint8_t)(prRec[k].b & 0xFF);
            inputs[4 * k + 1] = (uint8_t)(prRec[k].b >> 8);
            inputs[4 * k + 2] = (uint8_t)prRec[k].x;
            inputs[4 * k + 3] = (uint8_t)prRec[k].y;
        }
    }
    n = file && (!recording || inputs)
            ? g64_statefile_write(recording ? G64_STATEFILE_RECORDING : G64_STATEFILE_STATE, level,
                                  g64_practice_pack_hash(practice_pack()), state, stateSize, inputs,
                                  recording ? prRecCount : 0, file, size)
            : 0;
    pr_state_file_name(path, sizeof path, recording);
    if (n == size && n > 0 && write_whole(path, file, n) == 0)
        pr_file_log(recording ? "recording written to file" : "slot written to file");
    else
        pr_file_log("file not written");
    free(file);
    free(inputs);
}

static void pr_file_read(int recording) {
    int slot = recording ? PR_RECORD_SLOT : pr_state.slot, k;
    char path[1100];
    size_t len = 0;
    unsigned char *d;
    g64_statefile f;
    /* A request still on its way could load this slot at a frame. The two sides must load the same bytes. */
    if (prRecording || prPlaying || !iclient || g64_iclient_cheat_busy(iclient)) {
        pr_file_log("file not read");
        return;
    }
    pr_state_file_name(path, sizeof path, recording);
    d = read_whole(path, G64_STATEFILE_HEAD + G64_STATEFILE_MAX_STATE + 4 * (size_t)G64_STATEFILE_INPUTS, &len);
    if (!d) {
        pr_file_log("no file");
        return;
    }
    if (g64_statefile_parse(d, len, &f) != 0 ||
        f.kind != (recording ? G64_STATEFILE_RECORDING : G64_STATEFILE_STATE) ||
        f.pack != g64_practice_pack_hash(practice_pack()) || (recording && (!prRec || f.inputs > PR_RECORD_MAX)) ||
        rb_engine_slot_put(slot, f.level, d + f.stateOffset, f.stateSize) != 0) {
        free(d);
        pr_file_log("file not read");
        return;
    }
    if (recording) {
        for (k = 0; k < f.inputs; k++) {
            uint16_t b;
            int8_t x, y;
            g64_statefile_input(d, &f, k, &b, &x, &y);
            prRec[k].b = b;
            prRec[k].x = x;
            prRec[k].y = y;
        }
        prRecCount = f.inputs;
    }
    free(d);
    pr_file_log(recording ? "recording read from file" : "slot read from file");
}

void prt_state_file(int what) {
    if (!netplay_practice())
        return;
    if (what & 1)
        pr_file_read(what >= 2);
    else
        pr_file_write(what >= 2);
}

void prt_clear_slot(int all) {
    int i;
    if (all) {
        for (i = 0; i < PR_SLOTS; i++)
            rb_engine_slot_clear(i);
        pr_message("all slots cleared");
    } else {
        rb_engine_slot_clear(pr_state.slot);
        pr_message("slot cleared");
    }
}

int prt_cheat_on(int cheat) {
    unsigned on = (pr_state.cheatToggles >> G64_CHEAT_ALL_OFF) & 1 ? 0 : cheatView.on | cheatView.held;
    return cheat >= 0 && cheat < 32 && (on >> cheat) & 1;
}

void prt_cheats_apply(void) {
    int i;
    /* The cheats chosen after All cheats off come after it. */
    if ((pr_state.cheatToggles >> G64_CHEAT_ALL_OFF) & 1)
        g64_iclient_cheat(iclient, G64_CHEAT_SET, me, G64_CHEAT_ALL_OFF, 1);
    for (i = 0; i < NETPLAY_CHEATS; i++)
        if (i != G64_CHEAT_ALL_OFF && (pr_state.cheatToggles >> i) & 1) {
            /* Camera rotate acts each time it is sent. */
            int on = i == 11 || i == 12 ? 1 : !prt_cheat_on(i);
            g64_iclient_cheat(iclient, G64_CHEAT_SET, me, i, on);
        }
    if (pr_state.cheatToggles)
        practice_mark("cheat");
    pr_state.cheatToggles = 0;
}

void prt_give_pickup(int choice) {
    if (netplay_practice() && prt_in_level() && g64_practice_value_ok(G64_PRACTICE_PICKUP, choice)) {
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_PICKUP, choice);
        practice_mark("cheat");
    }
}
/* Lives and health change the game at once, as on the console: pr_tools_frame asks for them. */
void prt_set_lives(int lives) { prLivesWant = lives; }
void prt_set_health(int health) { prHealthWant = health; }
void prt_rng(int action) { netplay_practice_rng(action); }
int prt_rng_mode(void) { return practiceInfo.rngMode; }
unsigned prt_rng_seed(void) { return practiceInfo.rngSeed; }
void prt_switches(void) {
    if (!netplay_practice())
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_BALL, pr_set.ballNormal);
}
void prt_mute(int which) {
    if (which == 0)
        pr_state.musicMuted ^= 1;
    else
        pr_state.sfxMuted ^= 1;
}
void prt_ghost_toggle(void) { netplay_practice_set_ghost(!ghostOn); }
int prt_ghost_on(void) { return ghostOn; }
void prt_trainers_changed(void) { netplay_practice_set_trainers(pr_state.trainers != 0); }

void prt_settings_action(int arg) {
    switch (arg) {
    case 0:
        prSettingsStatus = pr_settings_save() == 0 ? 1 : 4;
        pr_message(prSettingsStatus == 1 ? "settings saved" : "settings not saved");
        break;
    case 1:
        prSettingsStatus = pr_settings_load() == 0 ? 2 : 4;
        pr_message(prSettingsStatus == 2 ? "settings loaded" : "no settings saved");
        pr_ball_send();
        break;
    default:
        pr_settings_default(&pr_set);
        prSettingsStatus = 3;
        pr_message("default settings");
        pr_ball_send();
        break;
    }
}

void prt_settings_status(char *buf, int size) {
    static const char *const text[] = {"not saved", "saved", "loaded", "defaults", "failed"};
    snprintf(buf, (size_t)size, "%s", text[prSettingsStatus >= 0 && prSettingsStatus < 5 ? prSettingsStatus : 0]);
}

void prt_clear_bests(void) {
    memset(&bests, 0, sizeof bests);
    bests_save();
    pr_message("best times cleared");
}

void prt_save_file(void) {
    prWantSaveFile = 1;
    pr_menu_close();
}

void prt_version(char *buf, int size) { snprintf(buf, (size_t)size, "%s", G64_BUILD_ID); }

/* The glove's actions, by the game's number (the practice ROM's hud.c). */
static const char *const prActionNames[] = {
    "idle", "walk", "jump", "joined", "throw", "prewhack", "whack", "skidding", "duck", "release", "getup",
    "throwaim", "throw2cup", "falling", "bounce", "bounce2cup", "airwhack", "throw2land", "slam", "slam2st",
    "ballwalk", "crawl", "cartwheel", "climbup", "climbdown", "cling", "clingup", "dropdown", "hurt", "push",
    "lob", "catch", "castspell", "rotor", "snatch", "sliding", "hopping", "frog idle", "frog jump",
    "frog walk", "swish", "nothing", "locate", "spin", "frog tongue",
};
static const char *const prBallNames[] = {"rubber", "bowling", "power", "bearing", "beach", "snow", "crystal"};

static const char *pr_action_name(int mode, char *number, int size) {
    if (mode >= 0 && mode < (int)(sizeof prActionNames / sizeof prActionNames[0]))
        return prActionNames[mode];
    snprintf(number, (size_t)size, "%d", mode);
    return number;
}

const char *prt_action_name(int mode, char *number, int size) { return pr_action_name(mode, number, size); }

int prt_inspect_line(int page, int line, char *buf, int size) {
    const G64Inspect *v = &prInspect;
    char number[12];
    if (!prInspectHave)
        return line == 0 ? (snprintf(buf, (size_t)size, "not in a level"), 1) : 0;
    if (page == 0) {
        switch (line) {
        case 0: snprintf(buf, (size_t)size, "G%8.1f%8.1f%8.1f", v->glove.pos[0], v->glove.pos[1], v->glove.pos[2]); return 1;
        case 1: snprintf(buf, (size_t)size, "  v%7.2f%7.2f%7.2f", v->glove.vel[0], v->glove.vel[1], v->glove.vel[2]); return 1;
        case 2:
            snprintf(buf, (size_t)size, "%s %d  %s  lock %d", pr_action_name(v->glove.action, number, sizeof number),
                     v->glove.actionTime, v->glove.onGround ? "ground" : "air", v->glove.lock);
            return 1;
        case 3: snprintf(buf, (size_t)size, "lives %d  health %d  garibs %d", v->glove.lives, v->glove.health, v->glove.garibs); return 1;
        case 4: snprintf(buf, (size_t)size, "B%8.1f%8.1f%8.1f", v->ball.pos[0], v->ball.pos[1], v->ball.pos[2]); return 1;
        case 5: snprintf(buf, (size_t)size, "  v%7.2f%7.2f%7.2f", v->ball.vel[0], v->ball.vel[1], v->ball.vel[2]); return 1;
        case 6:
            snprintf(buf, (size_t)size, "ball %s  %s%s",
                     v->ball.form >= 0 && v->ball.form < 7 ? prBallNames[v->ball.form] : "?",
                     v->ball.onGround ? "ground" : "air", v->ball.held ? "  held" : "");
            return 1;
        case 7: snprintf(buf, (size_t)size, "C%8.1f%8.1f%8.1f", v->camera[0], v->camera[1], v->camera[2]); return 1;
        case 8: snprintf(buf, (size_t)size, "rng %08X #%u", v->seed, v->calls); return 1;
        case 9: snprintf(buf, (size_t)size, "level %d  timer %d  frames %d", v->level, v->levelFrames, v->framesRun); return 1;
        default: return 0;
        }
    }
    if (line == 0) {
        snprintf(buf, (size_t)size, "%d actors", v->actors);
        return 1;
    }
    if (line - 1 >= v->actorCount)
        return 0;
    {
        const G64InspectActor *a = &v->actor[line - 1];
        snprintf(buf, (size_t)size, "%3d %3d %8.1f %7.1f hits %d", a->type, a->mode, a->pos[1], a->distance, a->hits);
    }
    return 1;
}

/* Sends what the menu changed once it closes: the cheats, as on the console. Lives and health went at once. */
static void pr_menu_closed(void) {
    prt_cheats_apply();
    pr_input_hide_held(&pr_in);
}

/* The menu's rows show the game's lives and health while the menu doesn't change them. */
static void pr_menu_values(void) {
    /* The level may have changed since the number was chosen. */
    if (prt_in_level() && pr_state.checkpoint > cpCount)
        pr_state.checkpoint = (uint8_t)cpCount;
    pr_state.slowMotion = (uint8_t)(practiceGate.slow > 1 ? practiceGate.slow - 1 : 0);
    if (!prInspectHave)
        return;
    if (prLivesWant < 0)
        pr_state.lives = (uint8_t)(prInspect.glove.lives < 0 ? 0 : prInspect.glove.lives > 9 ? 9 : prInspect.glove.lives);
    if (prHealthWant < 0)
        pr_state.health = (uint8_t)(prInspect.glove.health < 1 ? 1 : prInspect.glove.health > 3 ? 3 : prInspect.glove.health);
}

/* Once a window frame, before the input goes to the session: the controllers through the input layer (prbind.h),
   the menu, and the quick actions. */
/* The input history: the last button sets of controller 1, newest first, with how many frames each was held. */
#define PR_HISTORY 6
static uint16_t prHistButtons[PR_HISTORY];
static int prHistFrames[PR_HISTORY], prHistCount;

static void pr_history_step(uint16_t held) {
    if (prHistCount > 0 && prHistButtons[0] == held) {
        if (prHistFrames[0] < 9999)
            prHistFrames[0]++;
        return;
    }
    memmove(prHistButtons + 1, prHistButtons, sizeof prHistButtons - sizeof prHistButtons[0]);
    memmove(prHistFrames + 1, prHistFrames, sizeof prHistFrames - sizeof prHistFrames[0]);
    prHistButtons[0] = held;
    prHistFrames[0] = 1;
    if (prHistCount < PR_HISTORY)
        prHistCount++;
}

/* The stick in the practice menu: a push is the D-pad's direction, as in the pause menu. Returns that D-pad bit, or 0.
   A push from before the menu took it (a binding's capture) counts once the stick has been let go or turned. */
static uint16_t pr_menu_stick(int takes) {
    static uint16_t old;
    int x = pr_in.stickX, y = pr_in.stickY, ax = abs(x), ay = abs(y);
    uint16_t dir = ax <= 40 && ay <= 40 ? 0 : ay >= ax ? (y > 0 ? PR_UP : PR_DOWN) : x < 0 ? PR_LEFT : PR_RIGHT;
    if (!takes)
        old = dir;
    else if (dir != old)
        old = 0;
    return dir == old ? 0 : dir;
}

static void pr_input_step(uint16_t *buttons, int8_t *stickX, int8_t *stickY, int *ownPress) {
    static uint16_t stickWas;
    uint16_t stick;
    unsigned acts = 0;
    int kind, a;
    /* Noclip takes the D-pad and R: the bindings are off while it is on, as on the console. */
    kind = pr_input_frame(&pr_in, &pr_set, pr_menu_open, !pr_state.noclip, buttons, stickX, stickY, prPad2, &acts);
    stick = pr_menu_stick(pr_menu_open && pr_in.capturing < 0);
    pr_history_step(pr_in.held);
    pr_taps_step();
    prStrip.msgs++;
    prStrip.ran = 1;
    *ownPress = kind == PR_FRAME_PLAY && (*buttons & pr_in.pressed) != 0;
    if (kind == PR_FRAME_TOGGLE) {
        if (pr_menu_open) {
            pr_menu_close();
            pr_menu_closed();
            practice_log("menu closed");
        } else {
            pr_menu_values();
            pr_menu_show();
            practice_log("menu open");
        }
        return;
    }
    if (kind == PR_FRAME_MENU && pr_menu_open && pr_in.capturing < 0) {
        pr_menu_input((uint16_t)(pr_in.pressed | (stick & ~stickWas)), (uint16_t)(pr_in.held | stick));
        if (!pr_menu_open) {
            pr_menu_closed();
            practice_log("menu closed");
        }
    }
    stickWas = stick;
    for (a = 0; a < PR_ACTIONS; a++)
        if ((acts >> a) & 1)
            prt_action(a);
}

/* What waits for a level: a load from another level's slot, and Warp's lives, garibs and power-up. */
static void pr_level_frame(void) {
    int instance = g64_iclient_instance(iclient);
    if (g64_iclient_moving(iclient))
        return;
    if (instance != prInstance) {
        prInstance = instance;
        prInstanceFrames = 0;
        /* A new game starts with the session's ball controls. */
        pr_ball_send();
    }
    prInstanceFrames++;
    prf_tick();
    if (!G64PlayerInLevel(me))
        return;
    pr_tools_frame();
    /* The cheats chosen in the menu go once the game runs again, as on the console: at once while the menu doesn't
       hold the game, else when it closes. */
    if (pr_state.cheatToggles && !(pr_menu_open && pr_set.menuPauses))
        prt_cheats_apply();
    if (prLoadLevel >= 0 && instance != prLoadFrom && prInstanceFrames > 2) {
        int here = g64_iclient_level(iclient) == prLoadLevel;
        prLoadLevel = -1;
        if (here && prLoadSlot == PR_RECORD_SLOT)
            pr_play();
        else if (here)
            pr_load_slot();
    }
    /* The ball takes a power-up only once the level's opening is over: the in-game timer runs, or 150 frames
       passed. */
    if (prWarpGive && g64_iclient_level(iclient) == pr_state.warpLevel &&
        (practiceInfo.levelFrames > 0 || prInstanceFrames >= 150)) {
        prWarpGive = 0;
        if (pr_state.warpLives)
            g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_LIVES, pr_state.warpLives - 1);
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_GARIBS, pr_state.warpGaribs);
        if (pr_state.warpPower)
            g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_PICKUP, pr_state.warpPower - 1);
        practice_mark("cheat");
    }
}

/* Milestone 12: the practice ROM's game tools, its memory view and pokes, the free camera, the full-game timer and
   the controller display.

   The game's tools (moon jump, noclip, the camera's speed, chaos) are modes in the game's data (weemitt's
   g64prtools.c). The menu holds what the player chose. Once a frame the client compares that with what the game has
   (G64PracticeTools, read in practice_view) and asks for the difference. A new instance, a reset or a load of a state
   made without them brings them back the same way. */
extern unsigned char port_ram[];
static G64ToolsView prTools;
static int prToolsHave;

/* The memory view's copy of the game's memory, taken in practice_view: the rows around the view's address and the
   watched words. */
#define PR_MEM_SNAP 224
static uint32_t prMemBase;
static uint8_t prMem[PR_MEM_SNAP];
static int prMemHave;
static uint32_t prWatchValue[PR_WATCHES];

static void pr_memory_snapshot(void) {
    uint32_t base = ((pr_memory_address & ~0xFu) - 0x80000000u) - 6 * 16 - 16;
    int i;
    if (base > G64_POKE_RAM - PR_MEM_SNAP)
        base = base > 0x80000000u ? 0 : G64_POKE_RAM - PR_MEM_SNAP;
    prMemBase = base;
    memcpy(prMem, port_ram + base, PR_MEM_SNAP);
    asked_memory(prMem, base, PR_MEM_SNAP);
    for (i = 0; i < PR_WATCHES; i++) {
        uint32_t a = pr_watch[i] - 0x80000000u;
        int n = pr_watch_size[i] ? pr_watch_size[i] : 4;
        prWatchValue[i] = 0;
        if (pr_watch[i] != 0 && a <= G64_POKE_RAM - (uint32_t)n) {
            memcpy(&prWatchValue[i], port_ram + a, (size_t)n);
            asked_memory(&prWatchValue[i], a, (uint32_t)n);
        }
    }
    prMemHave = 1;
}

uint32_t prt_memory_read(uint32_t address, int size, int *ok) {
    uint32_t v = 0;
    int i;
    *ok = 0;
    if (!prMemHave || (size != 1 && size != 2 && size != 4))
        return 0;
    if (address >= prMemBase && address - prMemBase <= PR_MEM_SNAP - (uint32_t)size) {
        memcpy(&v, prMem + (address - prMemBase), (size_t)size);
        *ok = 1;
        return v;
    }
    for (i = 0; i < PR_WATCHES; i++)
        if (pr_watch[i] != 0 && pr_watch[i] - 0x80000000u == address) {
            *ok = 1;
            v = prWatchValue[i];
            return size == 4 ? v : v & ((1u << (size * 8)) - 1);
        }
    return 0;
}

/* The value the game should have for each tool, as the menu's rows say. */
static int pr_tool_want(int tool) {
    switch (tool) {
    case G64_TOOL_MOON:
        return pr_state.moonJump;
    case G64_TOOL_NOCLIP:
        return pr_state.noclip ? pr_state.noclipSpeed + 1 : 0;
    case G64_TOOL_CAMERA:
        return pr_state.cameraSpeed;
    case G64_TOOL_CHAOS:
        /* Off while recording, as on the console. */
        return prRecording ? 0 : pr_state.chaos;
    default:
        return 0;
    }
}

static int pr_tool_have(int tool) {
    switch (tool) {
    case G64_TOOL_MOON:
        return prTools.moon;
    case G64_TOOL_NOCLIP:
        return prTools.noclip;
    case G64_TOOL_CAMERA:
        return prTools.camera;
    case G64_TOOL_CHAOS:
        return prTools.chaos;
    default:
        return 0;
    }
}

/* The game's poke of a row as the row wants it: the game's mode (G64_POKE_ in cheats.h, 0 for none) and its fields. */
static int pr_poke_game_mode(const pr_poke *p) {
    static const int modes[PR_POKE_MODES] = {0, 0, G64_POKE_FREEZE, G64_POKE_RANDOM, G64_POKE_FLIP};
    return p->address != 0 ? modes[p->mode % PR_POKE_MODES] : 0;
}

static int pr_poke_matches(int row) {
    const pr_poke *p = &pr_pokes[row];
    const G64PokeView *g = &prTools.poke[row];
    int mode = pr_poke_game_mode(p);
    if (mode == 0)
        return g->mode == 0;
    if (g->mode != mode || g->address != p->address - 0x80000000u || g->size != p->size)
        return 0;
    if (mode == G64_POKE_FREEZE)
        return g->value == p->value;
    return g->bits == (p->bits ? p->bits : p->size * 8) && g->period == p->period;
}

static int pr_poke_ask(int a, int b, uint32_t address, uint32_t value);

/* Once a frame in a level: what differs from the game is asked for, one ask at a time. The modes, the pokes, lives
   and health are compared with the game, so a reset, a new instance or a load gets them again. The next ask waits
   until the host has the last one and 10 game frames ran: while frame advance or the menu holds the game, nothing
   piles up. */
static uint32_t prAskFrame;
static int prAsked;
static void pr_tools_frame(void) {
    uint32_t frame = g64_iclient_frame(iclient);
    int tool, row;
    if (!prToolsHave || g64_iclient_cheat_busy(iclient))
        return;
    /* Lives and health are one change each: once the game has them and the menu is closed, the game's own count
       goes on. */
    if (!pr_menu_open && prInspectHave) {
        if (prLivesWant >= 0 && prInspect.glove.lives == prLivesWant)
            prLivesWant = -1;
        if (prHealthWant >= 0 && prInspect.glove.health == prHealthWant)
            prHealthWant = -1;
    }
    if (prAsked && frame - prAskFrame < 10)
        return;
    prAsked = 0;
    for (tool = G64_TOOL_MOON; tool <= G64_TOOL_CHAOS; tool++) {
        int want = pr_tool_want(tool);
        if (want != pr_tool_have(tool)) {
            g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_MOON + tool, want);
            if (want)
                practice_mark("tool");
            prAsked = 1;
        }
    }
    for (row = 0; row < PR_POKES; row++)
        if (!pr_poke_matches(row)) {
            const pr_poke *p = &pr_pokes[row];
            int mode = pr_poke_game_mode(p), bits = p->bits ? p->bits : p->size * 8;
            int a = mode == 0 ? G64_POKE_A(row, G64_POKE_CLEAR, 1) : G64_POKE_A(row, mode, p->size);
            int b = mode == 0 || mode == G64_POKE_FREEZE ? 0 : G64_POKE_B(bits, p->period);
            uint32_t address = mode == 0 ? 0 : p->address - 0x80000000u, value = mode == 0 ? 0 : p->value;
            /* A row the host would refuse is never asked for: it would be asked again every 10 frames. */
            if (!g64_poke_ok(a, b, address, value))
                continue;
            pr_poke_ask(a, b, address, value);
            prAsked = 1;
        }
    /* The trainers that run in the game (milestone 14) stand like a tool too. */
    {
        int want = trainersOn ? (pr_state.trainers >> 3) & 7 : 0;
        if (getenv("G64_TEST_TRAINERS") && trainersOn)
            want = 7;
        if (prTools.trainers != want) {
            g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_TRAINERS, want);
            prAsked = 1;
        }
    }
    /* Difficulty stands like a tool: every instance and every load gets it again. */
    if (pr_state.difficulty && prTools.difficulty != pr_state.difficulty - 1) {
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_DIFFICULTY, pr_state.difficulty - 1);
        practice_mark("cheat");
        prAsked = 1;
    }
    if (prInspectHave && prLivesWant >= 0 && prInspect.glove.lives != prLivesWant) {
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_LIVES, prLivesWant);
        practice_mark("cheat");
        prAsked = 1;
    }
    if (prInspectHave && prHealthWant >= 1 && prInspect.glove.health != prHealthWant) {
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_HEALTH, prHealthWant);
        practice_mark("cheat");
        prAsked = 1;
    }
    if (prAsked)
        prAskFrame = frame;
}

/* Spawn actor (milestone 13). */
void prt_spawn_watch(int on) {
    prSpawnWatch = on;
    if (on)
        prSpawnHave = 0;
}

int prt_spawn_list(uint8_t *kinds, int max) {
    int k, n = 0;
    if (!prSpawnHave || !prt_in_level())
        return -1;
    for (k = 0; k < G64_SPAWN_KINDS && n < max; k++)
        if (prSpawnFits[k])
            kinds[n++] = (uint8_t)k;
    return n;
}

const char *prt_spawn_name(int kind) {
    return kind >= 0 && kind < G64_SPAWN_KINDS ? prSpawnNames[kind] : "";
}

void prt_spawn(int kind) {
    if (!prt_in_level() || !g64_practice_value_ok(G64_PRACTICE_SPAWN, kind))
        return;
    g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, G64_PRACTICE_SPAWN, kind);
    practice_mark("spawn");
    practice_log("spawn");
}

void prt_tool(int what, int value) {
    if (netplay_practice() && prt_in_level() && g64_practice_value_ok(what, value)) {
        g64_iclient_cheat(iclient, G64_CHEAT_PRACTICE, me, what, value);
        practice_mark("tool");
    }
}

void prt_set_action(int ball) {
    if (!prt_in_level()) {
        pr_message("Not in a level");
        return;
    }
    if (ball)
        prt_tool(G64_PRACTICE_BALL_STATE, pr_state.setBall);
    else
        prt_tool(G64_PRACTICE_ACTION, pr_state.setGlove);
}

/* The pokes. A row's poke is a request to the session, with the row's slot (cheats.h, G64_CHEAT_POKE). */
static int pr_poke_ask(int a, int b, uint32_t address, uint32_t value) {
    if (!netplay_practice() || !g64_poke_ok(a, b, address, value))
        return -1;
    if (!prt_in_level() || g64_iclient_cheat_room(iclient) < 2) {
        pr_message(prt_in_level() ? "Too many requests" : "Not in a level");
        return -1;
    }
    g64_iclient_poke(iclient, me, a, b, address, value);
    practice_mark("poke");
    return 0;
}

/* A row's change: pr_tools_frame asks the game for it. */
void prt_poke_send(int row) { (void)row; }

void prt_poke_write(int row) {
    const pr_poke *p = &pr_pokes[row];
    if (row >= 0 && row < PR_POKES && p->address != 0)
        pr_poke_ask(G64_POKE_A(0, G64_POKE_WRITE, p->size), 0, p->address - 0x80000000u, p->value);
}

void prt_poke_once(uint32_t address, uint32_t value, int size) {
    pr_poke_ask(G64_POKE_A(0, G64_POKE_WRITE, size), 0, address - 0x80000000u, value);
}

void prt_poke_clear(int row) {
    if (row < 0)
        memset(pr_pokes, 0, sizeof pr_pokes);
    else if (row < PR_POKES)
        memset(&pr_pokes[row], 0, sizeof pr_pokes[row]);
}

unsigned prt_poke_count(int row) {
    return prToolsHave && row >= 0 && row < PR_POKES && pr_poke_game_mode(&pr_pokes[row]) ? prTools.poke[row].count : 0;
}

int prt_pokes_running(void) { return prToolsHave && prTools.pokesRunning > 0; }

void prt_pokes_text(char *buf, int size) {
    int used = 0, i;
    for (i = 0; i < PR_POKES; i++)
        used += pr_pokes[i].address != 0;
    snprintf(buf, (size_t)size, "%d set, %d running", used, prToolsHave ? prTools.pokesRunning : 0);
}

void prt_pokes_apply(void) {
    int i;
    for (i = 0; i < PR_POKES; i++)
        if (pr_pokes[i].address != 0 && pr_pokes[i].mode == PR_POKE_ONCE)
            prt_poke_write(i);
}

/* The flip's range sizes, as Memory corruption's Range size names them. */
static const uint32_t prFlipRanges[4] = {16, 256, 4096, 65536};

void prt_flip(void) {
    int region = pr_state.flipRegion;
    if (region == 3) {
        uint32_t n = prFlipRanges[pr_state.flipRange & 3];
        uint32_t at = ((pr_memory_address - 0x80000000u) & ~(n - 1));
        pr_poke_ask(G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_RANGE, at, n);
    } else {
        /* The menu's regions are the glove, the ball and the level's actors, in G64_FLIP_GLOVE's order. */
        pr_poke_ask(G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_GLOVE + region, 0, 0);
    }
}

void prt_flip_text(char *buf, int size) {
    if (!prToolsHave || prTools.flips == 0)
        snprintf(buf, (size_t)size, "none yet");
    else
        snprintf(buf, (size_t)size, "%08X bit %d (%u)", 0x80000000u + prTools.lastFlip, prTools.lastFlipBit,
                 prTools.flips);
}

/* The free camera: this machine's view, flown with controller 2, as the practice ROM's freecam.c flies it. The game
   never sees it. */
#define PRF_DEAD 8
#define PRF_STICK 80.0f
#define PRF_LIMIT 100000.0f
#define PRF_FAST 4.0f
#define PRF_TURN 0.08f
#define PRF_MIN_FLAT 0.05f
static struct {
    int active, instance;
    float pos[3], dir[3];
} prFree;
static int8_t prPad2X, prPad2Y;

void netplay_practice_pad2_stick(int x, int y) {
    prPad2X = (int8_t)(x < -128 ? -128 : x > 127 ? 127 : x);
    prPad2Y = (int8_t)(y < -128 ? -128 : y > 127 ? 127 : y);
}

static float prf_axis(int v) {
    float f;
    if (v > -PRF_DEAD && v < PRF_DEAD)
        return 0.0f;
    f = (float)v / PRF_STICK;
    return f > 1.0f ? 1.0f : f < -1.0f ? -1.0f : f;
}

static float prf_limit(float v) { return v > PRF_LIMIT ? PRF_LIMIT : v < -PRF_LIMIT ? -PRF_LIMIT : v; }

static void prf_keep_flat(float *d) {
    float flat = sqrtf(d[0] * d[0] + d[2] * d[2]);
    if (flat >= PRF_MIN_FLAT)
        return;
    if (flat >= 1e-3f) {
        d[0] *= PRF_MIN_FLAT / flat;
        d[2] *= PRF_MIN_FLAT / flat;
    } else {
        d[0] = 0.0f;
        d[2] = PRF_MIN_FLAT;
    }
    d[1] = (d[1] < 0.0f ? -1.0f : 1.0f) * sqrtf(1.0f - PRF_MIN_FLAT * PRF_MIN_FLAT);
}

static void prf_normalize(float *d) {
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len > 0.5f && len < 2.0f) {
        d[0] /= len;
        d[1] /= len;
        d[2] /= len;
        prf_keep_flat(d);
    } else {
        d[0] = d[1] = 0.0f;
        d[2] = 1.0f;
    }
}

/* One read of controller 2: it moves and turns the camera. prf_tick runs it 20 times a second, as the game reads
   its controllers. */
static void prf_step(void) {
    uint16_t held = prPad2;
    float speed, turn = PRF_TURN, forward, right, up = 0.0f, yaw = 0.0f, pitch = 0.0f, h;
    if (!prFree.active)
        return;
    speed = (float)(1 << pr_state.freeCam);
    forward = prf_axis(prPad2Y);
    right = prf_axis(prPad2X);
    if (held & PR_R)
        speed *= PRF_FAST;
    if (held & PR_Z) {
        speed /= PRF_FAST;
        turn /= PRF_FAST;
    }
    if (held & PR_UP)
        up += 1.0f;
    if (held & PR_DOWN)
        up -= 1.0f;
    if (held & (PR_CRIGHT | PR_RIGHT))
        yaw += turn;
    if (held & (PR_CLEFT | PR_LEFT))
        yaw -= turn;
    if (held & PR_CUP)
        pitch += turn;
    if (held & PR_CDOWN)
        pitch -= turn;
    if (yaw != 0.0f) {
        float s = sinf(yaw), c = cosf(yaw), dx = prFree.dir[0] * c - prFree.dir[2] * s;
        float dz = prFree.dir[2] * c + prFree.dir[0] * s;
        prFree.dir[0] = dx;
        prFree.dir[2] = dz;
    }
    if (pitch != 0.0f) {
        float hh = sqrtf(prFree.dir[0] * prFree.dir[0] + prFree.dir[2] * prFree.dir[2]);
        float s = sinf(pitch), c = cosf(pitch), nh = hh * c - prFree.dir[1] * s, ny = prFree.dir[1] * c + hh * s;
        if (nh >= PRF_MIN_FLAT && hh > 0.0f) {
            float len = sqrtf(nh * nh + ny * ny), k = nh / hh / len;
            prFree.dir[0] *= k;
            prFree.dir[2] *= k;
            prFree.dir[1] = ny / len;
        }
    }
    prf_normalize(prFree.dir);
    h = sqrtf(prFree.dir[0] * prFree.dir[0] + prFree.dir[2] * prFree.dir[2]);
    if (h > 1e-3f) {
        /* The view's right is (-dz, dx) over the flat length, as the game's own convention has it. */
        float rx = -prFree.dir[2] / h, rz = prFree.dir[0] / h;
        prFree.pos[0] = prf_limit(prFree.pos[0] + speed * (forward * prFree.dir[0] + right * rx));
        prFree.pos[1] = prf_limit(prFree.pos[1] + speed * (forward * prFree.dir[1] + up));
        prFree.pos[2] = prf_limit(prFree.pos[2] + speed * (forward * prFree.dir[2] + right * rz));
    }
}

static void prf_tick(void) {
    static uint32_t last;
    uint32_t now = now_ms(), n;
    if (!prFree.active) {
        last = now;
        return;
    }
    n = (now - last) / 50;
    if (n > 5)
        n = 5;
    last += n * 50;
    if (now - last > 250)
        last = now;
    while (n-- > 0)
        prf_step();
}

void prt_free_cam(void) {
    if (!pr_state.freeCam)
        prFree.active = 0;
}

/* The view's free camera: placed at the game's camera when it starts or the instance changes. Returns 1 with the
   eye and a point to look at while it holds the view. */
static int pr_free_view(const float game[3], const float target[3], float eye[3], float look[3]) {
    int instance = g64_iclient_instance(iclient), i;
    if (!netplay_practice() || !pr_state.freeCam || !prt_in_level()) {
        prFree.active = 0;
        return 0;
    }
    if (!prFree.active || prFree.instance != instance) {
        float d[3], len;
        for (i = 0; i < 3; i++) {
            prFree.pos[i] = game[i];
            d[i] = target[i] - game[i];
        }
        len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (!(len > 1.0f)) {
            d[0] = d[1] = 0.0f;
            d[2] = len = 1.0f;
        }
        for (i = 0; i < 3; i++)
            prFree.dir[i] = d[i] / len;
        prf_keep_flat(prFree.dir);
        prFree.active = 1;
        prFree.instance = instance;
        if (getenv("G64_TEST_PRACTICE_LOG"))
            plog_printf("practice: the free camera starts at %.0f %.0f %.0f", prFree.pos[0], prFree.pos[1],
                        prFree.pos[2]);
    }
    for (i = 0; i < 3; i++) {
        eye[i] = prFree.pos[i];
        look[i] = prFree.pos[i] + prFree.dir[i] * 100.0f;
    }
    return 1;
}

/* Fog and Hide objects (milestone 13): this machine's picture only. The switches go to the game just before each
   view draw; the load of the state after the draw sets them back to 0. */
static void pr_view_set(void) {
    int on = netplay_practice();
    G64PracticeViewSet(on ? pr_state.hide : 0, on && pr_state.fogOff);
}

/* For tests: what the view draw that just ended hid, when that changes. */
static void pr_view_told(void) {
    static G64HideStats told;
    G64HideStats now;
    if (!getenv("G64_TEST_PRACTICE_LOG"))
        return;
    G64PracticeHideStats(&now);
    if ((now.actors > 0) != (told.actors > 0) || now.fogOff != told.fogOff || (now.commands > 0) != (told.commands > 0)) {
        plog_printf("practice: the view hides %d actors, %d sprites, %d commands, fog %s", now.actors, now.sprites,
                    now.commands, now.fogOff ? "off" : "as the level");
        told = now;
    }
}

/* The full-game timer: from Start now, the game's retraces of each frame that runs, with a split at each new level
   or each crystal. */
#define PR_SPLITS 64
static struct {
    int running, done, count, lastLevel, lastCrystals;
    uint32_t elapsed, splits[PR_SPLITS];
    int8_t level[PR_SPLITS];
} prTimer;

static uint32_t pr_hundredths(uint32_t retraces) { return (uint32_t)((uint64_t)retraces * 1001 / 600); }

static void pr_timer_split(int level) {
    if (prTimer.count < PR_SPLITS) {
        prTimer.splits[prTimer.count] = prTimer.elapsed;
        prTimer.level[prTimer.count] = (int8_t)level;
        prTimer.count++;
    }
}

/* In practice_view: ran is the game frames that ran since the last view. */
static void pr_timer_frame(int ran) {
    int level = g64_iclient_moving(iclient) ? -1 : g64_iclient_level(iclient), crystals = G64PracticeCrystals();
    if (!prTimer.running || ran <= 0)
        return;
    prTimer.elapsed += (uint32_t)(ran * port_game_retraces());
    if (pr_set.splitByCrystal) {
        if (crystals > prTimer.lastCrystals && prTimer.lastCrystals >= 0)
            pr_timer_split(level);
    } else if (level != prTimer.lastLevel && prTimer.lastLevel >= 0 && prTimer.lastLevel < PR_WARP_LEVELS) {
        pr_timer_split(prTimer.lastLevel);
    }
    if (level >= 0)
        prTimer.lastLevel = level;
    prTimer.lastCrystals = crystals;
}

void prt_game_timer(int action) {
    memset(&prTimer, 0, sizeof prTimer);
    prTimer.lastLevel = -1;
    prTimer.lastCrystals = -1;
    if (action == 0) {
        prTimer.running = 1;
        prTimer.lastLevel = g64_iclient_level(iclient);
        prTimer.lastCrystals = G64PracticeCrystals();
    }
}

static void pr_time_text(char *buf, int size, const char *label, uint32_t retraces) {
    uint32_t h = pr_hundredths(retraces);
    if (h >= 360000)
        snprintf(buf, (size_t)size, "%s%u:%02u:%02u.%02u", label, h / 360000, h / 6000 % 60, h / 100 % 60, h % 100);
    else
        snprintf(buf, (size_t)size, "%s%u:%02u.%02u", label, h / 6000, h / 100 % 60, h % 100);
}

void prt_game_timer_text(char *buf, int size) {
    char t[24];
    pr_time_text(t, sizeof t, "", prTimer.elapsed);
    snprintf(buf, (size_t)size, "%s %s", prTimer.done ? "done" : prTimer.running ? "running" : "stopped", t);
}

int prt_split_line(int line, char *buf, int size) {
    int level;
    char t[24];
    if (line < 0 || line >= prTimer.count)
        return 0;
    level = prTimer.level[line];
    pr_time_text(t, sizeof t, "", prTimer.splits[line] - (line > 0 ? prTimer.splits[line - 1] : 0));
    snprintf(buf, (size_t)size, "%s  %s", level >= 0 && level < PR_WARP_LEVELS ? g64_level_name(level) : "?", t);
    return 1;
}

/* The menu's look from the settings. */
static pr_look pr_look_now(void) {
    pr_look l;
    l.opacity = pr_set.menuOpacity;
    l.across = pr_set.menuAcross;
    l.down = pr_set.menuDown;
    return l;
}

/* The HUD, in the practice ROM's places and look (its hud.c). */
#define PRH_SAFE 16
#define PRH_RIGHT (320 - PRH_SAFE)
#define PRH_TEXT_H 8
#define PRH_ROW 10
#define PRH_WHITE 0xFFFFFFFFu
#define PRH_UNLIT 0x60687890u
#define PRH_HELD_BOX 0x2850D0E0u
#define PRH_RED 0xFF5050FFu
#define PRH_YELLOW 0xFFE070FFu

static int prh_fit(int v, int size, int lo, int hi) {
    if (v + size > hi)
        v = hi - size;
    if (v < lo)
        v = lo;
    return v;
}

static void prh_put(pr_draw *d, int x, int y, uint32_t color, const char *text) {
    int w = pr_text_width(text);
    x = prh_fit(x, w + 1, PRH_SAFE, PRH_RIGHT);
    y = prh_fit(y, PRH_TEXT_H, PRH_SAFE, 240 - PRH_SAFE);
    pr_draw_text(d, x, y, color, text);
}

static void prh_time(pr_draw *d, int x, int y, const char *label, int frames) {
    char buf[48];
    int h = frames * 5;
    if (pr_set.timerFrames)
        snprintf(buf, sizeof buf, "%s%d:%02d.%02d %5df", label, h / 6000, h / 100 % 60, h % 100, frames);
    else
        snprintf(buf, sizeof buf, "%s%d:%02d.%02d", label, h / 6000, h / 100 % 60, h % 100);
    prh_put(d, x, y, PRH_WHITE, buf);
}

static void prh_input(pr_draw *d, int x, int y, unsigned held, int sx, int sy) {
    static const struct {
        uint16_t bit;
        const char *text;
        int dx;
    } labels[] = {
        {PR_A, "A", 8},     {PR_B, "B", 8},      {PR_Z, "Z", 8},    {PR_START, "S", 8}, {PR_L, "L", 8},
        {PR_R, "R", 10},    {PR_UP, "^", 6},     {PR_DOWN, "v", 6}, {PR_LEFT, "<", 6},  {PR_RIGHT, ">", 10},
        {0, "c", 6},        {PR_CUP, "^", 6},    {PR_CDOWN, "v", 6}, {PR_CLEFT, "<", 6}, {PR_CRIGHT, ">", 10},
    };
    char stick[16];
    int bx, i, w = 112 + 9 * PR_TEXT_ADVANCE - 1;
    x = prh_fit(x, w + 1, PRH_SAFE, PRH_RIGHT);
    y = prh_fit(y, PRH_TEXT_H, PRH_SAFE, 240 - PRH_SAFE);
    bx = x;
    for (i = 0; i < (int)(sizeof labels / sizeof labels[0]); i++) {
        int on = labels[i].bit != 0 && (held & labels[i].bit);
        if (on)
            pr_draw_rect(d, bx - 1, y - 1, bx + 6, y + 8, PRH_HELD_BOX);
        /* A button of a tap that the console would have missed lately shows in orange. */
        pr_draw_text(d, bx, y, labels[i].bit && pr_tap_shown(labels[i].bit) ? 0xFFA020FFu : on ? PRH_WHITE : PRH_UNLIT,
                     labels[i].text);
        bx += labels[i].dx;
    }
    snprintf(stick, sizeof stick, "%+4d %+4d", sx, sy);
    pr_draw_text(d, bx, y, (sx | sy) ? PRH_WHITE : PRH_UNLIT, stick);
    if (pr_state.missedTaps) {
        char missed[32];
        snprintf(missed, sizeof missed, "missed taps %u", (unsigned)prTaps.total);
        pr_draw_text(d, x, y > 20 ? y - 10 : y + 10, prTaps.last ? 0xFFA020FFu : 0x707888FFu, missed);
    }
}

/* The input history under the input display: each line is a button set and its frames, newest first. Lines go
   up when the display is low on the screen. */
static void prh_history(pr_draw *d, int x, int y) {
    static const struct {
        uint16_t bit;
        const char *text;
    } names[] = {
        {PR_A, "A"},     {PR_B, "B"},       {PR_Z, "Z"},      {PR_START, "S"},  {PR_L, "L"},       {PR_R, "R"},
        {PR_UP, "D^"},   {PR_DOWN, "Dv"},   {PR_LEFT, "D<"},  {PR_RIGHT, "D>"}, {PR_CUP, "C^"},   {PR_CDOWN, "Cv"},
        {PR_CLEFT, "C<"}, {PR_CRIGHT, "C>"},
    };
    int i, k, step = PRH_TEXT_H + 2;
    y = prh_fit(y, PRH_TEXT_H, PRH_SAFE, 240 - PRH_SAFE);
    if (y + step * (PR_HISTORY + 1) > 240 - PRH_SAFE)
        step = -step;
    for (i = 0; i < prHistCount; i++) {
        char buf[64];
        int n = snprintf(buf, sizeof buf, "%4d ", prHistFrames[i]);
        if (prHistButtons[i] == 0)
            n += snprintf(buf + n, sizeof buf - (size_t)n, "-");
        for (k = 0; k < (int)(sizeof names / sizeof names[0]) && n < (int)sizeof buf - 4; k++)
            if (prHistButtons[i] & names[k].bit)
                n += snprintf(buf + n, sizeof buf - (size_t)n, "%s ", names[k].text);
        prh_put(d, x, y + step * (i + 1), i == 0 ? PRH_WHITE : PRH_UNLIT, buf);
    }
}

static void prh_actor(pr_draw *d, int x, int y, const char *name, const float pos[3], const float vel[3]) {
    char buf[64];
    float h = sqrtf(vel[0] * vel[0] + vel[2] * vel[2]);
    snprintf(buf, sizeof buf, "%s%8.1f%8.1f%8.1f h%6.2f v%7.2f", name, pos[0], pos[1], pos[2], h, vel[1]);
    prh_put(d, x, y, PRH_WHITE, buf);
}

static void prh_game_timer(pr_draw *d, int x, int y) {
    char buf[40], split[40];
    int n = prTimer.count;
    pr_time_text(buf, sizeof buf, prTimer.done ? "done " : "game ", prTimer.elapsed);
    y = prh_fit(y, n > 0 ? 18 : 8, PRH_SAFE, 240 - PRH_SAFE);
    prh_put(d, x, y, prTimer.running || prTimer.done ? PRH_WHITE : 0x707888FFu, buf);
    if (n > 0) {
        char label[16];
        snprintf(label, sizeof label, "%d  ", n);
        pr_time_text(split, sizeof split, label, prTimer.splits[n - 1] - (n > 1 ? prTimer.splits[n - 2] : 0));
        prh_put(d, x, y + 10, 0xC0D0FFFFu, split);
    }
}

/* The controller display: the N64 controller's buttons and stick, lit while held, at the size chosen. */
static void prh_pad(pr_draw *d, int x, int y, unsigned held, int sx, int sy) {
    static const int scales[6] = {50, 75, 100, 125, 150, 200};
    static const struct {
        uint16_t bit;
        int x, y, w, h;
        uint32_t color;
    } parts[] = {
        {PR_L, 0, 0, 14, 4, 0xC0C0C0FFu},       {PR_R, 50, 0, 14, 4, 0xC0C0C0FFu},
        {PR_Z, 29, 24, 6, 8, 0xC0C0C0FFu},      {PR_START, 29, 10, 6, 5, 0xE04040FFu},
        {PR_UP, 7, 8, 4, 4, 0xC0C0C0FFu},       {PR_DOWN, 7, 16, 4, 4, 0xC0C0C0FFu},
        {PR_LEFT, 3, 12, 4, 4, 0xC0C0C0FFu},    {PR_RIGHT, 11, 12, 4, 4, 0xC0C0C0FFu},
        {PR_A, 45, 17, 6, 6, 0x4070FFFFu},      {PR_B, 39, 12, 6, 6, 0x40C040FFu},
        {PR_CUP, 53, 6, 4, 4, 0xF0D020FFu},     {PR_CDOWN, 53, 14, 4, 4, 0xF0D020FFu},
        {PR_CLEFT, 49, 10, 4, 4, 0xF0D020FFu},  {PR_CRIGHT, 57, 10, 4, 4, 0xF0D020FFu},
    };
    int k = scales[pr_state.padSize < 6 ? pr_state.padSize : 2], i, cx, cy;
    int w = 64 * k / 100, h = 36 * k / 100;
    x = prh_fit(x, w, PRH_SAFE, PRH_RIGHT);
    y = prh_fit(y, h, PRH_SAFE, 240 - PRH_SAFE);
    pr_draw_rect(d, x, y + 4 * k / 100, x + w, y + h, 0x20242C90u);
    for (i = 0; i < (int)(sizeof parts / sizeof parts[0]); i++) {
        int on = (held & parts[i].bit) != 0;
        int x0 = x + parts[i].x * k / 100, y0 = y + parts[i].y * k / 100;
        int x1 = x0 + (parts[i].w * k / 100 > 1 ? parts[i].w * k / 100 : 1);
        int y1 = y0 + (parts[i].h * k / 100 > 1 ? parts[i].h * k / 100 : 1);
        pr_draw_rect(d, x0, y0, x1, y1, on ? parts[i].color : PRH_UNLIT);
    }
    /* The stick: its gate and its place. */
    cx = x + 32 * k / 100;
    cy = y + 30 * k / 100;
    pr_draw_rect(d, cx - 5 * k / 100, cy - 5 * k / 100, cx + 5 * k / 100 + 1, cy + 5 * k / 100 + 1, PRH_UNLIT);
    cx += sx * 5 * k / 100 / 80;
    cy -= sy * 5 * k / 100 / 80;
    pr_draw_rect(d, cx - 1, cy - 1, cx + 2, cy + 2, (sx | sy) ? PRH_WHITE : 0xA0A8B8FFu);
}

static void pr_hud(pr_draw *d) {
    netplay_practice_info *v = &practiceInfo;
    int i, inLevel = prt_in_level() && v->have;
    char buf[64];
    if (pr_state.hudHidden)
        return;
    for (i = 0; i < PR_HUD_COUNT; i++) {
        const pr_hud_place *p = &pr_set.hud[i];
        int x = p->x * 2, y = p->y * 2;
        if (!p->on)
            continue;
        switch (i) {
        case PR_HUD_TIMER:
            if (inLevel)
                prh_time(d, x, y, "", v->levelFrames);
            break;
        case PR_HUD_INPUT:
            prh_input(d, x, y, pr_in.held, pr_in.stickX, pr_in.stickY);
            if (pr_set.inputHistory)
                prh_history(d, x, y);
            break;
        case PR_HUD_GLOVE:
            if (inLevel)
                prh_actor(d, x, y, "G", v->pos, v->vel);
            break;
        case PR_HUD_BALL:
            if (inLevel && prInspectHave)
                prh_actor(d, x, y, "B", prInspect.ball.pos, prInspect.ball.vel);
            break;
        case PR_HUD_ACTION:
            if (inLevel && prInspectHave) {
                char number[12];
                int form = prInspect.ball.form;
                snprintf(buf, sizeof buf, "%s %d  %s  lock %d  ball %s",
                         pr_action_name(prInspect.glove.action, number, sizeof number), prInspect.glove.actionTime,
                         prInspect.glove.onGround ? "ground" : "air", prInspect.glove.lock,
                         form >= 0 && form < 7 ? prBallNames[form] : "?");
                prh_put(d, x, y, PRH_WHITE, buf);
            }
            break;
        case PR_HUD_FRAMES:
            snprintf(buf, sizeof buf, "frame %d", v->framesRun);
            prh_put(d, x, y, PRH_WHITE, buf);
            break;
        case PR_HUD_LAG:
            snprintf(buf, sizeof buf, "lag %d", v->lag);
            prh_put(d, x, y, PRH_WHITE, buf);
            break;
        case PR_HUD_RNG:
            snprintf(buf, sizeof buf, "rng %08X #%u", v->rngSeed, v->rngCalls);
            prh_put(d, x, y, PRH_WHITE, buf);
            break;
        case PR_HUD_LAST:
            if (v->lastLevel >= 0)
                prh_time(d, x, y, "last ", v->last);
            break;
        case PR_HUD_GAME:
            prh_game_timer(d, x, y);
            break;
        case PR_HUD_WATCH:
            pr_watch_draw(d, prh_fit(x, 104, PRH_SAFE, PRH_RIGHT), prh_fit(y, 8, PRH_SAFE, 240 - PRH_SAFE));
            break;
        case PR_HUD_PAD:
            if (pr_state.padDisplay == 1)
                prh_pad(d, x, y, pr_in.held, pr_in.stickX, pr_in.stickY);
            else if (pr_state.padDisplay == 2)
                prh_pad(d, x, y, prPad2, prPad2X, prPad2Y);
            break;
        default:
            break;
        }
    }
}

static void pr_status(pr_draw *d) {
    static const char *const slow[] = {"", "1/2", "1/3", "1/4"};
    char buf[48];
    if (practiceInfo.modified) {
        /* An actor that Spawn actor made names itself until the level starts again. */
        const char *text = prToolsHave && prTools.spawned ? "MODIFIED actors" : "MODIFIED";
        prh_put(d, PRH_RIGHT - pr_text_width(text) - 1, 58, PRH_RED, text);
    }
    if (practiceGate.paused) {
        prh_put(d, PRH_RIGHT - pr_text_width("frame advance") - 1, 44, PRH_YELLOW, "frame advance");
    } else if (practiceGate.slow > 1) {
        snprintf(buf, sizeof buf, "slow %s", slow[(practiceGate.slow - 1) % 4]);
        prh_put(d, PRH_RIGHT - pr_text_width(buf) - 1, 44, PRH_YELLOW, buf);
    }
    if (prRecording || prPlaying) {
        int x;
        prt_recording_text(buf, sizeof buf);
        x = PRH_RIGHT - 1 - pr_text_width(buf) - 9;
        pr_draw_rect(d, x, 69, x + 6, 75, prRecording ? PRH_RED : 0x60E060FFu);
        pr_draw_text(d, x + 9, 68, PRH_WHITE, buf);
    }
}

static void pr_message_draw(pr_draw *d) {
    int w, x, y = 156;
    if (pr_message_frames <= 0 || !pr_message_text[0])
        return;
    w = pr_text_width(pr_message_text);
    x = prh_fit(160 - w / 2, w + 1, PRH_SAFE, PRH_RIGHT);
    if (pr_menu_open) {
        pr_look l = pr_look_now();
        pr_draw_rect(d, x - 4, y - 3, x + w + 5, y + PRH_TEXT_H + 2, (pr_menu_panel_color(&l, 1) & ~0xFFu) | 0xFF);
    }
    pr_draw_text(d, x, y, PRH_WHITE, pr_message_text);
}

/* What the window draws over the game's picture, in pixels of a 320 by 240 screen: the HUD, its notes, the menu and
   the message line. Called once a window frame; the message counts down here. Returns 0 outside practice. */
int netplay_practice_draw(pr_draw *d) {
    pr_look l;
    pr_draw_clear(d);
    if (!netplay_practice())
        return 0;
    /* A tool that has the menu's panel shows nothing under it, and neither does the pause menu's pane. */
    if (!(pr_menu_open && pr_menu_view) && !netplay_pause_shown()) {
        d->shadow = pr_set.hudShadow;
        pr_hud(d);
        pr_status(d);
    }
    if (!(pr_menu_open && pr_menu_view))
        pr_coll_info_draw(d);
    l = pr_look_now();
    d->shadow = 1;
    if (pr_menu_open)
        pr_menu_draw(d, &l);
    pr_message_draw(d);
    pr_strip_draw(d);
    if (pr_message_frames > 0)
        pr_message_frames--;
    return 1;
}

/* For tests: the menu's place and the HUD's message. */
static void pr_test_log(void) {
    static char last[200];
    char now[200];
    if (!getenv("G64_TEST_PRACTICE_LOG"))
        return;
    snprintf(now, sizeof now, "%s|%s|%s", pr_menu_open ? pr_menu_title() : "-", pr_menu_open ? pr_menu_row() : "-",
             pr_message_frames > 0 ? pr_message_text : "");
    if (strcmp(now, last) != 0) {
        snprintf(last, sizeof last, "%s", now);
        plog_printf("practice menu: %s", now);
    }
}

/* The sound's mutes, on this machine only. */
static int pr_sound_mutes(void) { return netplay_practice() ? pr_state.musicMuted | pr_state.sfxMuted << 1 : 0; }

/* 1 while a list with left and right is open: they then count, and the stick's sideways push too. */
static int sideways_list(void) {
    return pauseOpen && (levelsOpen || cpOpen || setOpen == 2 || setOpen == 4 || deluxeOpen == 2 || optsOpen ||
                         customOpen);
}

/* The one direction that the d-pad or the stick holds: its d-pad bit, or 0 for none or more than one. */
static int held_dir(uint16_t buttons, int8_t stickX, int8_t stickY) {
    int dir = buttons & 0x0F00;
    dir |= stickY > 40 ? 0x0800 : stickY < -40 ? 0x0400 : 0;
    dir |= stickX > 40 ? 0x0100 : stickX < -40 ? 0x0200 : 0;
    return dir & (dir - 1) ? 0 : dir;
}

static void pause_menu(uint16_t buttons, int8_t stickX, int8_t stickY) {
    uint16_t pressed;
    g64_pause_keys k;
    int again;
    pause_ramp_step();
    pressed = (uint16_t)((buttons & ~lastButtons) | mousePressed);
    mousePressed = 0;
    int up = (pressed & 0x0800) || (stickY > 40 && lastStickY <= 40);
    int down = (pressed & 0x0400) || (stickY < -40 && lastStickY >= -40);
    /* Left and right count only in the lists that scroll or hold values, and not in a frame where up or down
       moved. */
    int sideways = sideways_list();
    int left = sideways && !up && !down && ((pressed & 0x0200) || (stickX < -40 && lastStickX >= -40));
    int right = sideways && !up && !down && ((pressed & 0x0100) || (stickX > 40 && lastStickX <= 40));
    int rest = !(buttons & (sideways ? 0x0F00 : 0x0C00)) && stickY >= -40 && stickY <= 40 &&
               (!sideways || (stickX >= -40 && stickX <= 40));
    lastButtons = buttons;
    lastStickY = stickY;
    lastStickX = stickX;
    if (pauseQuiet > 0)
        pauseQuiet--;
    if (moveHeld && !rest)
        up = down = left = right = 0;
    moveHeld = (moveHeld || up || down || left || right) && !rest;
    /* No repeat builds up while the menu is closed or takes no press. */
    again = g64_pause_repeat(!pauseOpen || pauseRamp < RAMP_OPEN || menu_is_open() ? 0 : held_dir(buttons, stickX, stickY),
                             &repeatDir, &repeatFrames) && !pressed;
    if (again) {
        up = repeatDir == 0x0800;
        down = repeatDir == 0x0400;
        left = sideways && repeatDir == 0x0200;
        right = sideways && repeatDir == 0x0100;
    }
    /* While the pane opens it takes no press, as the game's own menu takes none before its count reaches 13. A
       button held through the opening is in lastButtons, and doesn't act when it ends. Start while the pane closes
       opens the menu again: the pane grows again from its first step. */
    if (pauseOpen && pauseRamp >= 1 && pauseRamp < RAMP_OPEN)
        return;
    /* While the Esc menu is open (a window that Settings opened, say), the keyboard and the mouse are its: the pane
       takes no press, and Start doesn't open it under the Esc menu. The button that closes the Esc menu is already
       held when it closes. */
    if (menu_is_open())
        return;
    if (!pauseOpen) {
        if (pressed & 0x1000)
            netplay_pause_toggle();
        return;
    }
    k.up = up;
    k.down = down;
    k.left = left;
    k.right = right;
    k.a = (pressed & 0x8000) != 0 && pauseQuiet == 0;
    k.b = (pressed & 0x4000) != 0;
    k.start = (pressed & 0x1000) != 0;
    k.repeat = again;
    paneKeys = k;
    /* Each list follows the same keys (pausemenu.h). The question comes before the list that asked. */
    if (leaveAsk) {
        ask_menu(&k);
        return;
    }
    if (levelsOpen) {
        levels_menu(&k);
        return;
    }
    if (cpOpen) {
        checkpoint_menu(&k);
        return;
    }
    if (exitOpen) {
        exit_menu(&k);
        return;
    }
    if (deluxeOpen) {
        deluxe_menu(&k);
        return;
    }
    if (optsOpen) {
        opts_menu(&k);
        return;
    }
    if (customOpen) {
        custom_menu(&k);
        return;
    }
    if (setOpen) {
        settings_menu(&k);
        return;
    }
    {
        /* The main list: B closes it, as Start does. */
        g64_pause_list_rules r = {main_count(), 0, G64_PAUSE_FLAT, 0, gray_main, NULL, NULL};
        int what = g64_pause_step(&r, &pauseSelection, &k, NULL);
        if (what == G64_PAUSE_CLOSE || what == G64_PAUSE_BACK) {
            netplay_pause_toggle();
            return;
        }
        if (what == G64_PAUSE_MOVED && getenv("G64_TEST_MENU_LOG"))
            plog_printf("menu test: the pause menu is at %s%s", row_label(main_kind(pauseSelection)),
                        main_gray(pauseSelection) ? " (gray)" : "");
        if (what != G64_PAUSE_PICKED)
            return;
    }
    switch (main_kind(pauseSelection)) {
    case G64_PAUSE_ROW_CONTINUE:
        netplay_pause_toggle();
        return;
    case G64_PAUSE_ROW_CHECKPOINT:
        checkpoint_open();
        return;
    case G64_PAUSE_ROW_LEVELS:
        levels_open();
        return;
    case G64_PAUSE_ROW_SETTINGS:
        settings_open();
        return;
    case G64_PAUSE_ROW_PRACTICE:
        practice_open();
        return;
    case G64_PAUSE_ROW_OPTIONS:
        opts_open();
        return;
    case G64_PAUSE_ROW_CUSTOM:
        custom_open();
        return;
    case G64_PAUSE_ROW_MENU:
        /* The Esc menu over the pause menu, with the controller's D-pad and A on its bar. */
        if (getenv("G64_TEST_MENU_LOG"))
            plog_printf("menu test: the pause menu opens the Esc menu");
        g64_menu_open_pad();
        return;
    case G64_PAUSE_ROW_EXIT:
        exit_open(1);
        return;
    case G64_PAUSE_ROW_DELUXE:
        deluxeOpen = 1;
        pauseQuiet = PAUSE_QUIET;
        deluxeSelection = 1;
        if (getenv("G64_TEST_MENU_LOG"))
            plog_printf("menu test: the pause menu shows %s", g64_deluxe_hub_title());
        deluxe_log();
        return;
    default:
        /* Invite acts and the menu stays open: the row shows the room's code once it is open. */
        kind_pick(main_kind(pauseSelection));
        return;
    }
}

/* Fills a pane's rows from row first of a list of total rows, with the pane showing at most rows of them; marks
   whether rows are hidden above or below. Returns the first. */
static int pane_window(pane_t *p, int selection, int total, int rows) {
    int first = total > rows ? list_first(selection, total, rows) : 0;
    p->count = total < rows ? total : rows;
    p->selected = selection - first;
    p->more = (first > 0 ? 1 : 0) | (first + p->count < total ? 2 : 0);
    p->first = first;
    p->total = total;
    return first;
}

static int shown_arrows(int at);

/* What the pane shows now: the main list, one of the other lists, or the question before Leave. */
static void pane_fill(pane_t *p) {
    int i;
    memset(p, 0, sizeof *p);
    p->style = pauseStyle;
    p->blink = (paneBlink & 4) != 0;
    p->ticks = paneBlink;
    if (leaveAsk) {
        snprintf(p->title, sizeof p->title, "%s", netplay_row_question(askRow));
        p->hasTitle = 1;
        p->list = NETPLAY_PANE_ASK;
        pane_window(p, leaveSelection, LEAVE_ITEMS, LEAVE_ITEMS);
        for (i = 0; i < LEAVE_ITEMS; i++)
            snprintf(p->labels[i], sizeof p->labels[i], "%s", leaveItems[i]);
    } else if (levelsOpen) {
        /* The rows round the choice, with the choice third from the top where the list allows. */
        int first = pane_window(p, levelsSelection, LEVEL_LIST, LEVEL_ROWS);
        snprintf(p->title, sizeof p->title, "%s", g64_pause_label(G64_PAUSE_ROW_LEVELS));
        p->hasTitle = 1;
        p->list = NETPLAY_PANE_LEVELS;
        for (i = 0; i < p->count; i++)
            snprintf(p->labels[i], sizeof p->labels[i], "%s", first + i == 0 ? "Back" : netplay_level_name(first + i - 1));
    } else if (cpOpen) {
        int first = pane_window(p, cpSelection, cp_list(), LEVEL_ROWS);
        snprintf(p->title, sizeof p->title, "%s", g64_pause_label(G64_PAUSE_ROW_CHECKPOINT));
        p->hasTitle = 1;
        p->list = NETPLAY_PANE_CHECKPOINT;
        for (i = 0; i < p->count; i++)
            snprintf(p->labels[i], sizeof p->labels[i], "%s",
                     first + i == 0 ? "Back" : netplay_checkpoint_name(cpCount > 0 ? first + i - 1 : -1));
    } else if (exitOpen) {
        int rows[G64_PAUSE_ROWS], n = exit_kinds(rows);
        snprintf(p->title, sizeof p->title, "%s", g64_pause_label(G64_PAUSE_ROW_EXIT));
        p->hasTitle = 1;
        p->list = NETPLAY_PANE_EXIT;
        pane_window(p, exitSelection < n ? exitSelection : n - 1, n, n);
        for (i = 0; i < n; i++)
            snprintf(p->labels[i], sizeof p->labels[i], "%s", row_label(rows[i]));
    } else if (deluxeOpen) {
        int first = pane_window(p, deluxeSelection, deluxe_count(), PANE_ROWS);
        snprintf(p->title, sizeof p->title, "%s", deluxeOpen == 1 ? g64_deluxe_hub_title() : g64_deluxe_menu(deluxeMenu));
        p->hasTitle = 1;
        p->hasValues = 1;
        p->list = deluxeOpen == 1 ? NETPLAY_PANE_DELUXE_HUB : NETPLAY_PANE_DELUXE;
        for (i = 0; i < p->count; i++) {
            int r = first + i - 1;
            snprintf(p->labels[i], sizeof p->labels[i], "%s",
                     r < 0 ? "Back" : deluxeOpen == 1 ? g64_deluxe_menu(r) : g64_deluxe_label(deluxeMenu, r));
            snprintf(p->values[i], sizeof p->values[i], "%s",
                     r < 0 ? "" : deluxeOpen == 1 ? g64_deluxe_badge(r) : g64_deluxe_value(deluxeMenu, r));
        }
    } else if (optsOpen) {
        int first = pane_window(p, optsSelection, opts_count(), SET_ROWS);
        snprintf(p->title, sizeof p->title, "%s", g64_pause_label(G64_PAUSE_ROW_OPTIONS));
        p->hasTitle = 1;
        p->hasValues = 1;
        p->list = NETPLAY_PANE_SETTINGS;
        for (i = 0; i < p->count; i++) {
            snprintf(p->labels[i], sizeof p->labels[i], "%s", opts_label(first + i));
            snprintf(p->values[i], sizeof p->values[i], "%s", opts_value(first + i));
        }
    } else if (customOpen) {
        int first = pane_window(p, customSelection, custom_count(), SET_ROWS);
        snprintf(p->title, sizeof p->title, "%s", g64_pause_label(G64_PAUSE_ROW_CUSTOM));
        p->hasTitle = 1;
        p->hasValues = 1;
        p->list = NETPLAY_PANE_SETTINGS;
        for (i = 0; i < p->count; i++) {
            snprintf(p->labels[i], sizeof p->labels[i], "%s", custom_label(first + i));
            snprintf(p->values[i], sizeof p->values[i], "%s", custom_value(first + i));
        }
    } else if (setOpen) {
        G64SettingRow rows[G64_SETTING_ROWS + 1];
        int count = set_list(rows), first;
        int values = setOpen == 2 || setOpen == 4;
        snprintf(p->title, sizeof p->title, "%s", settings_title());
        p->hasTitle = 1;
        p->list = NETPLAY_PANE_SETTINGS;
        p->hasValues = values;
        first = pane_window(p, setSelection, count, values ? SET_ROWS : PANE_ROWS);
        for (i = 0; i < p->count; i++) {
            snprintf(p->labels[i], sizeof p->labels[i], "%s", rows[first + i].label);
            snprintf(p->values[i], sizeof p->values[i], "%s", rows[first + i].value);
            p->gray |= (rows[first + i].flags & G64_SETTING_OFF) ? 1u << i : 0;
        }
    } else {
        int first = pane_window(p, pauseSelection, main_count(), PANE_ROWS);
        p->list = NETPLAY_PANE_MAIN;
        for (i = 0; i < p->count; i++) {
            snprintf(p->labels[i], sizeof p->labels[i], "%s", row_label(main_kind(first + i)));
            p->gray |= main_gray(first + i) ? 1u << i : 0;
        }
    }
    for (i = 0; i < p->count; i++)
        p->arrows |= !((p->gray >> i) & 1) && shown_arrows(p->first + i) ? 1u << i : 0;
    if (pauseStyle == G64_PAUSE_DELUXE)
        snprintf(p->ticker, sizeof p->ticker, "%s", g64_deluxe_ticker(deluxeTicks / 90u));
}

/* The style that the pane is drawn in now. The game draws the Glover style, and every style while VR draws the
   picture: the headset shows only the game's own picture. */
static int pane_style(void) { return vrOn ? G64_PAUSE_GLOVER : pauseStyle; }

/* Draws a pane at a step of its animation, in the game, for the Glover style. The window draws the other styles
   over the picture (netplay_pause_pane). */
static void pane_draw(const pane_t *p, int ramp) {
    const char *labels[PANE_ROWS], *values[PANE_ROWS];
    int i;
    if (pane_style() != G64_PAUSE_GLOVER)
        return;
    for (i = 0; i < p->count; i++) {
        labels[i] = p->labels[i];
        values[i] = p->values[i];
    }
    G64PaneView(p->hasTitle ? p->title : NULL, labels, p->hasValues ? values : NULL, p->count, p->selected, p->gray,
                p->arrows, ramp, p->more, p->blink);
}

void netplay_set_pause_style(int style) {
    style = style >= 0 && style < G64_PAUSE_STYLES ? style : G64_PAUSE_GLOVER;
    if (style != pauseStyle && getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the pause menu's style is %s", g64_pause_style_name(style));
    pauseStyle = style;
    /* The Deluxe hub's row goes with its style. */
    if (pauseStyle != G64_PAUSE_DELUXE)
        deluxeOpen = 0;
}
int netplay_pause_style(void) { return pauseStyle; }

int netplay_pause_pane(netplay_pane *out, int *ramp) {
    if (!active || pane_style() == G64_PAUSE_GLOVER)
        return 0;
    if (pauseOpen) {
        pane_fill(out);
        out->slots = slots;
        *ramp = pauseRamp >= 1 && pauseRamp <= RAMP_OPEN ? pauseRamp : RAMP_OPEN;
        return 1;
    }
    if (pauseRamp > RAMP_CLOSE) {
        *out = pauseShown;
        out->slots = slots;
        out->blink = (paneBlink & 4) != 0;
        out->ticks = paneBlink;
        *ramp = pauseRamp;
        return 1;
    }
    return 0;
}

/* The chosen row of the list that shows now: the mouse moves it. */
static int *shown_selection(void) {
    if (leaveAsk)
        return &leaveSelection;
    if (levelsOpen)
        return &levelsSelection;
    if (cpOpen)
        return &cpSelection;
    if (exitOpen)
        return &exitSelection;
    if (deluxeOpen)
        return &deluxeSelection;
    if (optsOpen)
        return &optsSelection;
    if (customOpen)
        return &customSelection;
    if (setOpen)
        return &setSelection;
    return &pauseSelection;
}

/* One frame of the pause menu, and of the Deluxe style's slot machine: the lever is pulled when the menu opens and on
   every pick, and each thing the menu does has its sound. The machine is this machine's own and reads no game. */
static void pause_frame(uint16_t buttons, int8_t stickX, int8_t stickY) {
    int wasOpen = pauseOpen, *wasList = shown_selection(), wasAt = *wasList;
    int wasSub = setOpen * 64 + deluxeOpen * 16 + deluxeMenu, sub, pull = 0;
    unsigned ev;
    memset(&paneKeys, 0, sizeof paneKeys);
    pause_menu(buttons, stickX, stickY);
    sub = setOpen * 64 + deluxeOpen * 16 + deluxeMenu;
    if (shown_selection() != wasList || sub != wasSub || *wasList != wasAt)
        mouseFirst = -1;
    if (pane_style() != G64_PAUSE_DELUXE) {
        if (slotsOn) {
            slotsOn = 0;
            soundout_slots(0);
            soundout_slots_event(G64_SLOTSND_CANCEL, 0);
        }
        return;
    }
    if (!slotsOn) {
        if (!pauseOpen)
            return;
        g64_slots_init(&slots, 0x51ED270Bu + paneBlink * 2654435761u);
        slotsOn = 1;
    }
    if (!wasOpen && pauseOpen) {
        pull = 1;
    } else if (wasOpen && !pauseOpen) {
        soundout_slots_event(G64_SLOTSND_CASHOUT, 0);
    } else if (pauseOpen) {
        if (shown_selection() != wasList || sub != wasSub) {
            if (paneKeys.a)
                pull = 1;
            else
                soundout_slots_event(G64_SLOTSND_BACK, 0);
        } else if (*wasList != wasAt) {
            soundout_slots_event(G64_SLOTSND_TICK, 0);
        } else if (paneKeys.a) {
            pull = 1;
        } else if (paneKeys.left || paneKeys.right) {
            soundout_slots_event(G64_SLOTSND_COIN, 0);
        }
    }
    if (pull) {
        /* A test: G64_TEST_SLOT_WIN chooses the pulls' ends, a digit for each pull in turn (tests/rom/
           pause_window.py). */
        const char *win = getenv("G64_TEST_SLOT_WIN");
        if (win && win[0])
            g64_slots_pull_as(&slots, win[slots.pulls % strlen(win)] - '0');
        else
            g64_slots_pull(&slots);
        if (getenv("G64_TEST_MENU_LOG"))
            plog_printf("menu test: the slot machine's lever is pulled");
        soundout_slots_event(G64_SLOTSND_LEVER, 0);
    }
    if (!pauseOpen && pauseRamp == 0) {
        soundout_slots(0);
        return;
    }
    ev = g64_slots_step(&slots);
    for (int r = 0; r < G64_SLOT_REELS; r++)
        if (ev & ((unsigned)G64_SLOT_EV_STOP << r))
            soundout_slots_event(G64_SLOTSND_STOP, r);
    if ((ev & G64_SLOT_EV_WIN) && getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: the slot machine pays %u", g64_slots_pay(slots.win));
    if (ev & G64_SLOT_EV_WIN)
        soundout_slots_event(slots.win == G64_SLOT_SEVENS ? G64_SLOTSND_JACKPOT
                             : slots.win == G64_SLOT_THREE ? G64_SLOTSND_BIG : G64_SLOTSND_WIN, 0);
    if (ev & G64_SLOT_EV_COIN)
        soundout_slots_event(G64_SLOTSND_COIN, 0);
    soundout_slots(g64_slots_spinning(&slots));
}

/* 1 when the row at of the list that shows has a value that left and right change. */
static int shown_arrows(int at) {
    G64SettingRow rows[G64_SETTING_ROWS + 1];
    if (at <= 0)
        return 0;
    if (deluxeOpen)
        return deluxeOpen == 2;
    if (optsOpen)
        return value_opts(NULL, at);
    if (customOpen)
        return value_custom(NULL, at);
    if (setOpen)
        return set_list(rows) > at && (rows[at].flags & G64_SETTING_ARROWS) != 0;
    return 0;
}

int netplay_pause_mouse(float x, float y, int button) {
    int row, shown;
    pane_t p;
    g64_pause_geom g;
    if (!active || !pauseOpen)
        return 0;
    /* While the pane opens, the mouse belongs to it but does nothing. */
    if (pauseRamp >= 1 && pauseRamp < RAMP_OPEN)
        return 1;
    if (button == NETPLAY_MOUSE_BACK) {
        mousePressed |= 0x4000;
        return 1;
    }
    if (button == NETPLAY_MOUSE_UP || button == NETPLAY_MOUSE_DOWN) {
        /* The wheel moves the choice as the d-pad does. */
        mousePressed |= button == NETPLAY_MOUSE_UP ? 0x0800 : 0x0400;
        return 1;
    }
    /* The pane as it shows now, in the style it is drawn in. */
    pane_fill(&p);
    g64_pause_layout(pane_style(), p.count, p.hasValues, &g);
    if (button == NETPLAY_MOUSE_PICK) {
        static float lastX, lastY;
        /* A click at another place than the last one is no double click. */
        if (x - lastX > 8 || lastX - x > 8 || y - lastY > 8 || lastY - y > 8)
            pauseQuiet = 0;
        lastX = x;
        lastY = y;
    }
    shown = p.count;
    row = g64_pause_row(&g, x, y);
    if (row >= shown || (row >= 0 && ((p.gray >> row) & 1)))
        row = -1;
    if (row >= 0) {
        int at = p.first + row;
        *shown_selection() = at;
        mouseFirst = p.first;
        /* In a list with values, a click on the value's left half is left, on its right half right. A click on the
           label of a row with a value only chooses the row. A click on Back, or on a row that opens a window, is
           A. */
        if (button == NETPLAY_MOUSE_PICK && p.hasValues && shown_arrows(at)) {
            float mid = (g.x0 + g.x1) / 2.0f, quarter = (g.x1 - g.x0) / 4.0f;
            if (x >= mid && pauseQuiet == 0)
                mousePressed |= x < mid + quarter ? 0x0200 : 0x0100;
            return 1;
        }
    }
    if (button == NETPLAY_MOUSE_PICK && row >= 0)
        mousePressed |= 0x8000;
    return 1;
}

/* The tip that the local player reads (weemitt's g64players.c, "Tips"): the page's lines, copied from the local
 * game's memory while the engine holds it. The game holds the reader's glove and takes their A; the window only
 * draws the box. The text never leaves this machine. */
#define TIP_LINES 8
#define TIP_CHARS 96
int G64TipPage(int player, const char **lines, int max, int *more);
static char tipText[TIP_LINES][TIP_CHARS];
static int tipLines, tipMore;

/* The game's font has signs for the controller's buttons above the ASCII range (the tips name them): the window's
   font has none, so the box names the button in words. Any other sign becomes a space. */
static const char *tip_sign(unsigned char c) {
    switch (c) {
    case 0xA3: return "A";
    case 0xA4: return "B";
    case 0xA5: return "Z";
    case 0xA6: return "THE STICK";
    case 0xA9: return "R";
    case 0xAA: return "C-LEFT";
    case 0xAB: return "C-RIGHT";
    default: return " ";
    }
}

static void read_tip(void) {
    const char *lines[TIP_LINES];
    int i, k, n;
    tipMore = 0;
    tipLines = G64TipPage(me, lines, TIP_LINES, &tipMore);
    for (i = 0; i < tipLines; i++) {
        n = 0;
        for (k = 0; lines[i] && lines[i][k]; k++) {
            unsigned char c = (unsigned char)lines[i][k];
            const char *word = tip_sign(c);
            if (c >= 0x20 && c < 0x7F) {
                if (n < TIP_CHARS - 1)
                    tipText[i][n++] = (char)c;
                continue;
            }
            while (*word && n < TIP_CHARS - 1)
                tipText[i][n++] = *word++;
        }
        tipText[i][n] = 0;
    }
}

int netplay_tip_lines(void) { return tipLines; }

/* Whether the mouse plays plain in the frame drawn last: while a tip is read, and while the basketball mode runs. Its
   clicks are then A and B, and it turns no camera and zooms nothing: the match reads the C buttons itself. */
static int hoopsOn;
int netplay_mouse_plain(void) { return tipLines > 0 || hoopsOn; }

/* Whether this player's glove holds the ball in the frame drawn last: the mouse's clicks take A or B by it (weemitt's
   src/port/mouselook.c). It's read from the game the player is in, and only chooses which button the player's own
   input holds. */
static int holdsBall;
int netplay_holds_ball(void) { return holdsBall; }
/* This player's camera zoom in the frame drawn last: its step, the steps from the nearest to the farthest, and
   whether C-down steps it now. The mouse's wheel presses C-down by it (weemitt's src/port/mouselook.c). */
static int zoomStep = 1, zoomOrder[3] = {0, 1, 2}, zoomUsable;
int netplay_camera_zoom(int *step, int order[3]) {
    *step = zoomStep;
    memcpy(order, zoomOrder, sizeof zoomOrder);
    return zoomUsable;
}
const char *netplay_tip_line(int i) { return i >= 0 && i < tipLines ? tipText[i] : ""; }
int netplay_tip_more(void) { return tipMore; }

/* After the game has ended, Start leaves it: a controller has no Esc menu. A Start that was down when the game ended
   counts only once it has been let go. */
static int failStartUp;

/* The game has ended for this player: the reason goes to the log and into the picture. */
static void fail_game(const char *why) {
    failed = 1;
    failStartUp = 0;
    tipLines = 0;
    pauseOpen = 0;
    pauseRamp = 0;
    lists_close();
    snprintf(status, sizeof status, "g64coopdx: %s", why);
    plog_printf("%s", status);
}

/* After a failure: the last frame of the local game, drawn again with the reason over it. Returns the count of
 * tasks, or -1 when there's no game to draw. */
static int draw_failed(void *tasks, int max) {
    rb_engine_game *game = g64_iclient_game(iclient);
    if (!game)
        return -1;
    rb_engine_game_enter(game);
    engine_save(engine, viewState);
    viewPending = 1;
    G64LineView(netplay_failure(), 50);
    G64SwapPlayer(me);
    hud_view();
    return port_game_draw_view(tasks, max);
}

/* The name tags' places (netplay_tag). */
static float tagPos[G64_SESSION_MAX_PLAYERS][3];
static int tagHave[G64_SESSION_MAX_PLAYERS];

int netplay_tag(int p, float *x, float *y, float *z) {
    if (p < 0 || p >= G64_SESSION_MAX_PLAYERS || !tagHave[p] || failed)
        return 0;
    *x = tagPos[p][0];
    *y = tagPos[p][1];
    *z = tagPos[p][2];
    return 1;
}

/* The texts over the balls and the balls' places (netplay_ball_text). An empty text: none. */
static float ballTextPos[G64_SESSION_MAX_PLAYERS][3];
static char ballText[G64_SESSION_MAX_PLAYERS][12];
static int ballTextCount;

int netplay_ball_text(int p, float *x, float *y, float *z, char *text, int size) {
    if (p < 0 || p >= G64_SESSION_MAX_PLAYERS || ballText[p][0] == 0 || failed || size <= 0)
        return 0;
    *x = ballTextPos[p][0];
    *y = ballTextPos[p][1];
    *z = ballTextPos[p][2];
    snprintf(text, (size_t)size, "%s", ballText[p]);
    return 1;
}

int netplay_ball_texts(void) { return ballTextCount > 0 && !failed; }

/* ---- The Forge's edit mode. The player's machine keeps the mode it wants, the edit camera, the picked object and
 * where the player has dragged it. The game's state holds the truth: whether the player is parked, and where each
 * object is. Edits go to the host through forgeOut; the picture shows the picked object at the dragged place at
 * once, on the view's copy of the state. */
#include "editcam.h"
#include "forge.h"
#include "forgegame.h"
#include "forgelev.h"

void G64SetViewCameraAt(const float pos[3], const float target[3]);
void G64ForgeViewFog(void);
/* weemitt's gfx.h: the latest drawn picture's camera, and a point's place in the window. */
typedef struct {
    int valid;
    float vp[16];
    float vpScale[2], vpTrans[2];
    float frameX, frameY, frameW, frameH;
} GfxSceneView;
int gfx_scene_view(GfxSceneView *v);
int gfx_scene_project(const GfxSceneView *v, float x, float y, float z, float *sx, float *sy, float *depth);

/* ---- Practice's collision view (milestone 13, weemitt's g64prcoll.c): this machine's picture only. It reads the
 * game's state as the view left it, and the renderer draws its faces and lines over the next picture. */
#include "../../weemitt/src/game/g64prcoll.h"
void gfx_debug_tris(const G64CollTri *tris, int count, int depth);

#define PR_COLL_TRIS 65536
#define PR_COLL_LINES 32768
static G64CollScratch prCollScratch;
static G64CollTri prCollTris[PR_COLL_TRIS];
static G64CollLine prCollLines[PR_COLL_LINES];
static G64CollOut prColl = {&prCollScratch, prCollTris, PR_COLL_TRIS, 0, prCollLines, PR_COLL_LINES, 0, -1, {0}, {0}};
static int prCollShown;

/* The inverse of a 4x4 matrix (Gauss-Jordan). Returns 0 when it has none. */
static int invert4(const float *m, float *out) {
    float a[4][8];
    int i, j, k;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 8; j++)
            a[i][j] = j < 4 ? m[i * 4 + j] : (j - 4 == i ? 1.0f : 0.0f);
    for (i = 0; i < 4; i++) {
        int best = i;
        for (j = i + 1; j < 4; j++)
            if (fabsf(a[j][i]) > fabsf(a[best][i]))
                best = j;
        if (fabsf(a[best][i]) < 1e-12f)
            return 0;
        for (k = 0; k < 8; k++) {
            float t = a[i][k];
            a[i][k] = a[best][k];
            a[best][k] = t;
        }
        for (j = 0; j < 4; j++)
            if (j != i) {
                float f = a[j][i] / a[i][i];
                for (k = 0; k < 8; k++)
                    a[j][k] -= f * a[i][k];
            }
    }
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            out[i * 4 + j] = a[i][j + 4] / a[i][i];
    return 1;
}

/* The camera of the latest picture: its place, and the direction of the screen's center. The matrix takes the row
   vector (x, y, z, 1) to clip space; the camera is the point that clip space has at (0, 0, 1, 0). */
static int pr_coll_camera(float eye[3], float dir[3]) {
    GfxSceneView v;
    float inv[16], e[4], p[2][4], d[2], len;
    int i, k;
    if (!gfx_scene_view(&v) || !v.valid || !invert4(v.vp, inv))
        return 0;
    for (i = 0; i < 4; i++) {
        e[i] = inv[2 * 4 + i];                     /* (0, 0, 1, 0) */
        p[0][i] = inv[3 * 4 + i] - inv[2 * 4 + i]; /* (0, 0, -1, 1) */
        p[1][i] = inv[3 * 4 + i] + inv[2 * 4 + i]; /* (0, 0, 1, 1) */
    }
    if (fabsf(e[3]) < 1e-9f || fabsf(p[0][3]) < 1e-9f || fabsf(p[1][3]) < 1e-9f)
        return 0;
    for (i = 0; i < 3; i++)
        eye[i] = e[i] / e[3];
    /* The screen's center is the line through the two planes' centers. It points away from the eye. */
    for (k = 0; k < 2; k++) {
        d[k] = 0.0f;
        for (i = 0; i < 3; i++) {
            p[k][i] /= p[k][3];
            d[k] += (p[k][i] - eye[i]) * (p[k][i] - eye[i]);
        }
    }
    k = d[1] > d[0];
    for (i = 0; i < 3; i++)
        dir[i] = p[k][i] - p[!k][i];
    len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(len > 1e-6f))
        return 0;
    for (i = 0; i < 3; i++)
        dir[i] /= len;
    return 1;
}

int netplay_practice_overlay(void *lines, int max, int *depth) {
    static const float radii[4] = {0.0f, 1000.0f, 500.0f, 250.0f};
    G64CollSet set;
    float eye[3], dir[3];
    int have, n;
    prCollShown = 0;
    if (!active || !netplay_practice() || pr_state.collMode == G64_COLL_OFF) {
        gfx_debug_tris(NULL, 0, 0);
        prColl.faces = -1;
        return 0;
    }
    memset(&set, 0, sizeof set);
    set.colors = pr_state.collColors;
    set.back = pr_state.collBack;
    set.wire = pr_state.collWire;
    set.info = pr_state.collInfo;
    set.spheres = pr_state.collSpheres;
    set.enemySpheres = pr_state.collEnemies;
    set.edges = pr_state.collEdges;
    set.holes = pr_state.collHoles;
    set.hidden = pr_state.collHidden;
    set.radius = radii[pr_state.collRadius & 3];
    have = pr_coll_camera(eye, dir);
    if (!G64PracticeCollision(&set, eye, have ? dir : NULL, 100000.0f, &prColl)) {
        gfx_debug_tris(NULL, 0, 0);
        prColl.faces = -1;
        return 0;
    }
    prCollShown = 1;
    *depth = pr_state.collMode == G64_COLL_ON_SURFACES;
    gfx_debug_tris(prCollTris, prColl.triCount, *depth);
    n = prColl.lineCount < max ? prColl.lineCount : max;
    if (n > 0)
        memcpy(lines, prCollLines, (size_t)n * sizeof prCollLines[0]);
    if (getenv("G64_TEST_PRACTICE_LOG")) {
        static int told = -1;
        int now = (prColl.faces > 0) * 2 + (prColl.center.state == 1);
        if (now != told) {
            told = now;
            plog_printf("practice: the collision view draws %d faces, %d triangles, %d lines; the center's face %s",
                        prColl.faces, prColl.triCount, prColl.lineCount, prColl.center.state == 1 ? "is found" : "is none");
        }
    }
    return n;
}

int prt_collision_faces(void) { return prColl.faces; }

static float pr_atan_degrees(float y, float x) { return atan2f(y, x) * 57.29578f; }

/* Face info's lines for one face, as the practice ROM's InfoLines. */
static void pr_coll_info_lines(pr_draw *d, int x, int y, const char *title, const G64CollFaceInfo *f, int center) {
    static const char *const kinds[G64_COLL_KINDS] = {"flat floor", "steep floor", "wall", "ceiling"};
    char buf[64];
    uint32_t color = f->state == 1 ? 0xFFFFFFFFu : 0xA0A8B8FFu;
    float side, slope;
    int n;
    if (f->state == 0) {
        snprintf(buf, sizeof buf, "%s: none", title);
        pr_draw_text(d, x, y, color, buf);
        return;
    }
    side = sqrtf(f->normal[0] * f->normal[0] + f->normal[2] * f->normal[2]);
    slope = pr_atan_degrees(side, f->normal[1]);
    n = snprintf(buf, sizeof buf, "%s: %s %.1f deg", title, kinds[f->kind % G64_COLL_KINDS], (double)slope);
    if (f->back && n > 0 && n < (int)sizeof buf)
        snprintf(buf + n, sizeof buf - (size_t)n, " (back)");
    pr_draw_text(d, x, y, color, buf);
    n = snprintf(buf, sizeof buf, "  terrain %d %s", f->terrain, G64PracticeTerrainName(f->terrain));
    if (center && n > 0 && n < (int)sizeof buf)
        snprintf(buf + n, sizeof buf - (size_t)n, ", %d away", (int)f->distance);
    pr_draw_text(d, x, y + 9, color, buf);
    if (!f->found)
        snprintf(buf, sizeof buf, "  no actor found");
    else
        snprintf(buf, sizeof buf, "  %s %s, face %d", f->platform ? "platform" : "landscape", f->model, f->number);
    pr_draw_text(d, x, y + 18, color, buf);
}

/* The face info panel under the game's counters, and the cross at the screen's center where the ray goes. */
static void pr_coll_info_draw(pr_draw *d) {
    pr_look look = pr_look_now();
    if (!prCollShown || !pr_state.collInfo || pr_menu_open)
        return;
    pr_draw_rect(d, 91, 41, 307, 41 + 6 * 9 + 7, pr_menu_panel_color(&look, 0));
    pr_coll_info_lines(d, 94, 44, "Glove", &prColl.glove, 0);
    pr_coll_info_lines(d, 94, 44 + 3 * 9 + 1, "Center", &prColl.center, 1);
    pr_draw_rect(d, 156, 120, 165, 121, 0xFFFFFFC0u);
    pr_draw_rect(d, 160, 116, 161, 125, 0xFFFFFFC0u);
}

#define FORGE_OBJECTS 2048
/* Frames between two moves of a drag. */
#define FORGE_DRAG_EVERY 3
/* The farthest an object can be picked from, and the farthest that gets a mark. */
#define FORGE_PICK_FAR 4000.0f
#define FORGE_MARK_FAR 3000.0f
static const int forgeSnaps[4] = {0, 15, 45, 90};

static g64_forge_client forgeOut;
static g64_editcam forgeCam;
static netplay_forge_controls forgeIn;
static netplay_forge_view forgeView;
static G64ForgeObject forgeObjects[FORGE_OBJECTS];
static int forgeCount;
static int forgeWant;          /* the mode this player wants: 1 editing */
static int forgeLogParked;     /* the log said the game parked this player */
static int forgeWaitEnter;     /* the player wants to edit, and the game doesn't let them yet: the enter waits */
static int forgeParked;        /* the game has this player parked, in the view drawn last */
static int forgeGrace;         /* frames in which the wanted mode may differ from the game's */
static int forgeInstance = -1; /* the instance all of this belongs to */
static int forgeCamSet;        /* the edit camera has a place */
/* The Forge's back sides: this machine's choice (on at first), and whether the view drawn last was the edit view.
   They change only the picture (gfx_set_back_faces). */
static int forgeBackSides = 1;
static int podGame;   /* 1 once a script ran a pod race in this session: a race moves everyone to the next track */
static int podMirror; /* the view drawn last is of a mirrored Glod track */
static int forgeEditDrawn;
static float forgeGameEye[3], forgeGameLook[3]; /* the game's camera while the player played */
static float forgeGlove[3];   /* the glove's place while the player played */
static int forgeGloveSet;
static int forgePicked;        /* an object is picked: forgeRef */
static uint16_t forgeRef;
static float forgePlace[3], forgeTurn[3]; /* where the player has put the picked object: its anchor, and qy, qw, yaw */
static float forgeFrom[3], forgeTurnFrom[3]; /* where it was when the drag began */
static int forgeDragging, forgeTurning, forgeDragFrames;
static int forgeSettle;        /* frames since the last edit: the place then follows the game again */
static int forgeUndoKept;      /* 1 an undo, 2 a redo: the game did nothing, and its step is still in the history */
static uint8_t forgeSnap[2][4096]; /* each platform's and enemy's snap: an index into forgeSnaps */
static uint32_t forgeRefusedAt;
static uint16_t forgeRefusedRef; /* the object of the refused undo or redo */
static uint32_t forgeMissAt;     /* when a pick last found nothing */
static float forgeMissX, forgeMissY;
static int forgeTurnHeld;        /* game frames a smooth turn has been held */
static int forgeAimed = -1;    /* the object under the aim, an index into forgeObjects, or -1 */
/* The palette: what the level's banks hold, by kind, and the chosen row of each kind. */
static int forgePalette, forgePalKind, forgePalRow[4];
static G64ForgeChoice forgeChoices[NETPLAY_FORGE_CHOICES];
static netplay_forge_choice forgeChoiceRows[NETPLAY_FORGE_CHOICES];
static int forgeChoiceCount;
static int forgeAdding;          /* an add is on its way: its object is picked when the host answers */
static int forgeCopyTurn;        /* that add is a copy: the new object takes forgeCopy's turn */
static float forgeCopy[3];
static int forgePickNew = -1;    /* the ref of an added object to pick once the game lists it, or -1 */
static uint32_t forgeEditRefusedAt; /* when an add, a delete or a lock was last refused */
static int forgeEditRefusedButton;  /* the button it belongs to (NETPLAY_FORGE_AT_ADD and the others) */
static int forgeAddIsCopy;          /* the add on its way is a copy */
/* The level's edits at its start or at the last save, and whether it has had more since (the Leave question). */
static uint32_t forgeSavedEdits;
static int forgeUnsaved;
uint32_t G64ForgeEditCount(void);
static int forge_unsaved(void) { return forgeUnsaved; }
static char forgeSaveName[33];
/* The name of the next save, which the panel shows, and when it was last looked up. */
static char forgeNextName[33];
static uint32_t forgeSaveLooked;
/* The only level that a save may write over: the one that the editor opened, or the last save. Its folder and its
   number (-1: none). */
static char forgeOwnDir[1100];
static int forgeOwnLevel = -1;
static uint32_t forgeSavedAt;
static int forgeSaveOk;
/* Room for every object that has a ref: three kinds of G64_FORGE_SLOTS, and the enemies. */
static G64ForgeObject forgeAll[G64_FORGE_SLOTS * 3 + 64];

/* A red cross beside a button for two seconds. */
static void forge_refuse(int button) {
    forgeEditRefusedAt = now_ms() ? now_ms() : 1;
    forgeEditRefusedButton = button;
}

static void forge_ack(void *user, const g64_forge_ack *a) {
    (void)user;
    g64_forge_client_ack(&forgeOut, a);
}

static void forge_reset(void) {
    g64_forge_client_reset(&forgeOut);
    memset(&forgeIn, 0, sizeof forgeIn);
    memset(&forgeView, 0, sizeof forgeView);
    memset(forgeSnap, 0, sizeof forgeSnap);
    forgeWant = forgeParked = forgeGrace = forgeCamSet = forgePicked = forgeDragging = forgeTurning = 0;
    forgeEditDrawn = 0;
    forgeWaitEnter = forgeLogParked = 0;
    forgeAimed = -1;
    forgeCount = 0;
    forgeCam.speed = 2;
    forgePalette = forgeAdding = forgeCopyTurn = forgeAddIsCopy = 0;
    forgePickNew = -1;
    forgeSaveName[0] = forgeNextName[0] = 0;
    forgeSaveLooked = 0;
    snprintf(forgeOwnDir, sizeof forgeOwnDir, "%s", packTaken ? "" : netplay_pack_dir());
    forgeOwnLevel = pack.lev ? pack.level : -1;
    forgeSavedEdits = 0;
    forgeUnsaved = 0;
    forgeGloveSet = 0;
}

/* The level editor's start: edit mode is asked for as soon as the player is in the level's instance, and begins
   when the game lets the player edit. */
static int forgeAutoEnter;
static void forge_start_editing(int on) { forgeAutoEnter = on; }

int netplay_forge_active(void) { return active && !failed && forgeWant && !forgeWaitEnter; }
int netplay_forge_waiting(void) { return active && !failed && forgeWant && forgeWaitEnter; }
const netplay_forge_view *netplay_forge_panel(void) { return &forgeView; }

void netplay_forge_set_back_sides(int on) { forgeBackSides = on != 0; }
int netplay_forge_back_sides(void) { return forgeBackSides; }
/* Glod's mirrored track in the view drawn last (gfx_set_mirror). */
int netplay_pod_mirror(void) { return podMirror && !netplay_failed(); }

int netplay_forge_back_faces(void) { return forgeBackSides && forgeEditDrawn && !netplay_failed(); }

void netplay_forge_input(const netplay_forge_controls *in) {
    unsigned pressed = forgeIn.pressed | in->pressed;
    int mx = forgeIn.mouseX + in->mouseX, my = forgeIn.mouseY + in->mouseY;
    int dx = forgeIn.dragX + in->dragX, dy = forgeIn.dragY + in->dragY;
    float zoom = in->zoom;
    /* Wheel steps add up; a held zoom is a level. */
    if (forgeIn.zoom > 1.0f || forgeIn.zoom < -1.0f)
        zoom += forgeIn.zoom;
    forgeIn = *in;
    forgeIn.pressed = pressed;
    forgeIn.mouseX = mx;
    forgeIn.mouseY = my;
    forgeIn.dragX = dx;
    forgeIn.dragY = dy;
    forgeIn.zoom = zoom;
}

static float forge_clamp(float v) {
    return v < -G64_FORGE_COORD ? -G64_FORGE_COORD : v > G64_FORGE_COORD ? G64_FORGE_COORD : v;
}

void netplay_forge_toggle(void) {
    if (!active || failed || !iclient || g64_iclient_moving(iclient) || pauseOpen || !netplay_editor())
        return;
    if (forgeWant && forgeWaitEnter) {
        /* A second press while the enter waits takes the wish back. */
        forgeWant = forgeWaitEnter = 0;
        plog_printf("g64coopdx: forge: edit off before it began");
        return;
    }
    if (!forgeWant) {
        /* The enter goes out once the game would park the player (forge_view). */
        forgeWant = forgeWaitEnter = 1;
        plog_printf("g64coopdx: forge: edit on");
        return;
    } else {
        float eye[3], look[3];
        int k;
        g64_editcam_view(&forgeCam, eye, look);
        for (k = 0; k < 3; k++)
            eye[k] = forge_clamp(eye[k]);
        if (!g64_forge_client_leave(&forgeOut, eye))
            return;
        forgeOut.leaveResult = -1;
        forgeWant = 0;
        forgePicked = forgeDragging = forgeTurning = 0;
        plog_printf("g64coopdx: forge: edit off at %.0f %.0f %.0f", (double)eye[0], (double)eye[1], (double)eye[2]);
    }
    forgeGrace = 40;
}

/* The picked object in the list of the view drawn last, or NULL when it is gone. */
static const G64ForgeObject *forge_picked(void) {
    int i;
    if (!forgePicked)
        return NULL;
    for (i = 0; i < forgeCount; i++)
        if (forgeObjects[i].ref == forgeRef)
            return &forgeObjects[i];
    return NULL;
}

/* An object's turn as an edit carries it: a platform's quaternion (qy, qw) with yaw 0, an enemy's yaw. */
static void forge_turn_of(const G64ForgeObject *o, float out[3]) {
    if (o->kind == G64_FORGE_ENEMY) {
        out[0] = 0.0f;
        out[1] = 1.0f;
        out[2] = fmodf(o->yaw, 6.2831853f);
    } else {
        out[0] = o->qy;
        out[1] = o->qw;
        out[2] = 0.0f;
    }
}

static float forge_degrees(const float turn[3], int kind) {
    float d = (kind == G64_FORGE_ENEMY ? turn[2] : 2.0f * atan2f(turn[0], turn[1])) * 57.29578f;
    d = fmodf(d, 360.0f);
    if (d < 0)
        d += 360.0f;
    /* -0 and a hair under a full turn read as 0. */
    return d >= 359.995f || d < 0.005f ? 0.0f : d;
}

static void forge_turn_to(int kind, float degrees, float out[3]) {
    float r;
    degrees = fmodf(degrees, 360.0f);
    if (degrees < 0)
        degrees += 360.0f;
    r = degrees * 0.0174532925f;
    if (kind == G64_FORGE_ENEMY) {
        out[0] = 0.0f;
        out[1] = 1.0f;
        out[2] = r;
    } else {
        out[0] = sinf(r * 0.5f);
        out[1] = cosf(r * 0.5f);
        out[2] = 0.0f;
    }
}

static void forge_take(const G64ForgeObject *o);
static void forge_new_place(const G64ForgeObject *o, int kind, float at[3]);

static uint8_t *forge_snap_of(uint16_t ref) {
    static uint8_t none;
    none = 0;
    return (ref >> 12) < 2 ? &forgeSnap[ref >> 12][ref & 0xFFF] : &none;
}

static void forge_send_move(int last) {
    if (g64_forge_client_edit(&forgeOut, G64_FORGE_MOVE, forgeRef, forgeFrom, forgePlace) && last)
        plog_printf("g64coopdx: forge: moved %04x to %.1f %.1f %.1f", forgeRef, (double)forgePlace[0],
                    (double)forgePlace[1], (double)forgePlace[2]);
    if (last)
        g64_forge_client_close(&forgeOut);
    forgeSettle = 0;
}

static void forge_send_turn(int kind) {
    if (g64_forge_client_edit(&forgeOut, G64_FORGE_TURN, forgeRef, forgeTurnFrom, forgeTurn))
        plog_printf("g64coopdx: forge: turned %04x to %.1f", forgeRef, (double)forge_degrees(forgeTurn, kind));
    forgeSettle = 0;
}

static void forge_drop(void) {
    if (forgeDragging)
        forge_send_move(1);
    g64_forge_client_close(&forgeOut);
    forgePicked = forgeDragging = forgeTurning = 0;
    g64_editcam_drop(&forgeCam);
}

/* Picks an object: the camera orbits it from now on. */
static void forge_take(const G64ForgeObject *o) {
    forgePicked = 1;
    forgeRef = o->ref;
    memcpy(forgePlace, o->anchor, sizeof forgePlace);
    forge_turn_of(o, forgeTurn);
    forgeSettle = 0;
    g64_editcam_pick(&forgeCam, o->draw);
    {
        /* The orbit comes near enough to see the object, and stays outside it. */
        float r = o->radius > 5.0f ? o->radius : 5.0f;
        float want = r * 3.0f + 150.0f, least = r * 1.5f + 40.0f;
        /* Nearer than the model's own size the camera would stand inside it: the orbit backs out. */
        g64_editcam_approach(&forgeCam, forgeCam.dist < least ? least : forgeCam.dist < want ? forgeCam.dist : want,
                             r * 1.2f);
    }
    plog_printf("g64coopdx: forge: picked %04x %s", forgeRef, o->name);
}

/* The way's end moved back to FORGE_WALL_GAP before the first face of the level on it (G64ForgeSight): a new
   object doesn't go into a wall or a rock. */
#define FORGE_WALL_GAP 40.0f
static int forge_before_wall(const float from[3], float to[3]) {
    float hit[3], d[3], len;
    int k;
    if (!G64ForgeSight(from, to, hit))
        return 0;
    for (k = 0; k < 3; k++)
        d[k] = hit[k] - from[k];
    len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (k = 0; k < 3; k++)
        to[k] = len > FORGE_WALL_GAP ? hit[k] - d[k] / len * FORGE_WALL_GAP : from[k];
    return 1;
}

/* A place moved back from a wall that met no floor on the way: onto a floor up to 300 units below it, if there is
   one. */
static void forge_wall_floor(float lift, float at[3]) {
    float top[3] = {at[0], at[1], at[2]}, low[3] = {at[0], at[1] - 300.0f, at[2]}, out[3];
    if (G64ForgeGround(top, low, lift, out))
        memcpy(at, out, sizeof out);
}

/* Where the edit camera starts, and where Home takes it: the game's camera, moved out to at least FORGE_HOME_BACK
   from the glove's place and FORGE_HOME_UP above it, looking at the glove. A game camera that is far enough already
   stays as it was. A wall on that side brings the camera nearer: then the other sides are tried, an eighth of a turn
   at a time, and the side with the most room is taken. Without the glove's place: the game's camera. */
#define FORGE_HOME_BACK 300.0f
#define FORGE_HOME_UP 150.0f
static void forge_home_view(float eye[3], float look[3]) {
    float d[2], len, from[3], best = -1.0f;
    int k, turn;
    memcpy(eye, forgeGameEye, sizeof forgeGameEye);
    memcpy(look, forgeGameLook, sizeof forgeGameLook);
    if (!forgeGloveSet)
        return;
    d[0] = forgeGameEye[0] - forgeGlove[0];
    d[1] = forgeGameEye[2] - forgeGlove[2];
    len = sqrtf(d[0] * d[0] + d[1] * d[1]);
    if (len >= FORGE_HOME_BACK && forgeGameEye[1] >= forgeGlove[1] + FORGE_HOME_UP)
        return;
    if (len < 1.0f) {
        d[0] = 0.0f, d[1] = 1.0f, len = 1.0f;
    }
    d[0] /= len, d[1] /= len;
    for (k = 0; k < 3; k++)
        from[k] = look[k] = forgeGlove[k];
    from[1] += 30.0f;
    for (turn = 0; turn < 8 && best < FORGE_HOME_BACK; turn++) {
        /* The sides in turn: the game camera's, then an eighth of a turn each way, and so on. */
        float a = (float)((turn + 1) / 2) * (turn % 2 ? 0.78539816f : -0.78539816f);
        float x = d[0] * cosf(a) - d[1] * sinf(a), z = d[0] * sinf(a) + d[1] * cosf(a), at[3], room;
        at[0] = forge_clamp(forgeGlove[0] + x * FORGE_HOME_BACK);
        at[1] = forge_clamp(forgeGlove[1] + FORGE_HOME_UP);
        at[2] = forge_clamp(forgeGlove[2] + z * FORGE_HOME_BACK);
        forge_before_wall(from, at);
        room = sqrtf((at[0] - from[0]) * (at[0] - from[0]) + (at[2] - from[2]) * (at[2] - from[2]));
        if (room > best + 1.0f) {
            best = room;
            memcpy(eye, at, sizeof at);
        }
    }
}

/* The place on a way: where it goes down through a floor, or its end (G64ForgeGround). A wall before that place
   moves it back in front of the wall, onto a floor below if one is near. Returns 1 when the way met a floor or a
   wall. */
static int forge_way(const float from[3], const float to[3], float lift, float at[3]) {
    float end[3];
    int hit = G64ForgeGround(from, to, lift, at);
    memcpy(end, at, sizeof end);
    if (!forge_before_wall(from, end))
        return hit;
    if (!G64ForgeGround(from, end, lift, at)) {
        memcpy(at, end, sizeof end);
        forge_wall_floor(lift, at);
    }
    return 1;
}

/* Where an added object goes. With an object picked: beside it, to the camera's right. With nothing picked: where
   the middle of the view meets the ground, within 1,500 units, else 300 units ahead of the camera. Either way stops
   in front of a wall (forge_way). The game's own look for a floor keeps it out of the ground and over the water
   (G64ForgeGround). */
static void forge_new_place(const G64ForgeObject *o, int kind, float at[3]) {
    float eye[3], look[3], d[3], from[3], to[3], len, lift = kind == G64_FORGE_PLATFORM ? 0.0f : 20.0f;
    int k;
    if (o) {
        float r = o->radius > 5.0f ? o->radius : 5.0f;
        g64_editcam_ground(&forgeCam, 1.0f, 0.0f, d);
        len = r * 2.0f + 30.0f;
        /* The way starts at the picked object's edge, a little above its place: the object's own faces are a
           floor too, and the new object must not come to stand on the picked one. */
        for (k = 0; k < 3; k++) {
            from[k] = forgePlace[k] + d[k] * r;
            to[k] = forge_clamp(forgePlace[k] + d[k] * len);
        }
        from[1] += 10.0f;
        forge_way(from, to, lift, at);
    } else {
        g64_editcam_view(&forgeCam, eye, look);
        for (k = 0; k < 3; k++)
            d[k] = look[k] - eye[k];
        len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len < 0.001f)
            len = 1.0f;
        for (k = 0; k < 3; k++)
            to[k] = forge_clamp(eye[k] + d[k] / len * 1500.0f);
        if (!forge_way(eye, to, lift, at)) {
            for (k = 0; k < 3; k++)
                to[k] = forge_clamp(eye[k] + d[k] / len * 300.0f);
            /* A view down at nothing, such as a sea that is only drawn: the object stays near the camera's
               height, where the player sees it. */
            if (to[1] < eye[1] - 60.0f)
                to[1] = eye[1] - 60.0f;
            forge_way(eye, to, lift, at);
        }
    }
    for (k = 0; k < 3; k++)
        at[k] = forge_clamp(at[k]);
}

void netplay_forge_set_place(float x, float y, float z) {
    const G64ForgeObject *o = forge_picked();
    if (!netplay_forge_active() || !o || !(o->flags & G64_FORGE_MOVABLE) || (o->state & G64_FORGE_LOCKED) ||
        !(x == x) || !(y == y) || !(z == z))
        return;
    if (!forgeDragging)
        memcpy(forgeFrom, forgePlace, sizeof forgeFrom);
    forgePlace[0] = forge_clamp(x);
    forgePlace[1] = forge_clamp(y);
    forgePlace[2] = forge_clamp(z);
    forgeDragging = 0;
    g64_forge_client_close(&forgeOut);
    forge_send_move(1);
}

void netplay_forge_set_yaw(float degrees) {
    const G64ForgeObject *o = forge_picked();
    if (!netplay_forge_active() || !o || !(o->flags & G64_FORGE_TURNABLE) || (o->state & G64_FORGE_LOCKED) ||
        !(degrees > -100000.0f && degrees < 100000.0f))
        return;
    memcpy(forgeTurnFrom, forgeTurn, sizeof forgeTurnFrom);
    forge_turn_to(o->kind, degrees, forgeTurn);
    g64_forge_client_close(&forgeOut);
    forge_send_turn(o->kind);
    g64_forge_client_close(&forgeOut);
}

void netplay_forge_press(unsigned buttons) { forgeIn.pressed |= buttons; }

void netplay_forge_palette_choose(int kind, int row) {
    if (kind < 0 || kind > 3)
        return;
    forgePalKind = kind;
    if (row >= 0 && row < NETPLAY_FORGE_CHOICES)
        forgePalRow[kind] = row;
}

static int forge_free_name(char name[33]);

void netplay_forge_set_save_name(const char *name) {
    size_t n = name ? strlen(name) : 0, i;
    /* A name of spaces alone is no name, as an empty one. */
    if (n < 1 || n > 32 || strspn(name, " ") == n)
        return;
    for (i = 0; i < n; i++)
        if (name[i] < 0x20 || name[i] > 0x7E)
            return;
    /* The panel's own name, not a typed one. */
    if (strcmp(name, forgeNextName) == 0)
        return;
    memcpy(forgeSaveName, name, n + 1);
    forge_free_name(forgeSaveName);
    forgeSaveLooked = 0;
}

/* The names of the garibs' and the pick-ups' types, which the game has no text for. */
static const char *forge_type_name(int kind, int type) {
    static const char *const garibs[4] = {"Garib", "Bang", "Extra life", "Mad garib"};
    static const char *const pickups[15] = {"Stun",         "Death",        "Frog",        "Suction",       "Hercules",
                                            "Speed up",     "Rotor blades", "Bowling ball", "Power ball",   "Ball bearing",
                                            "Beach ball",   "Snowball",     "Crystal ball", "Boomerang ball", "Vanish ball"};
    if (kind == G64_FORGE_GARIB && type >= 0 && type < 4)
        return garibs[type];
    if (kind == G64_FORGE_PICKUP && type >= 0 && type < 15)
        return pickups[type];
    return "";
}

/* The folder of a saved pack with a name: packs/forge-NAME in the program's folder for settings. The folder's name
   starts with forge-, once. Returns 0 when there is no such folder. */
static int forge_save_dir(const char *name, char *dir, size_t dirSize) {
    char folder[40];
    g64_forge_folder_name(name, folder, sizeof folder);
    return packCache[0] && snprintf(dir, dirSize, "%s/packs/%s%s", packCache,
                                    strncmp(folder, "forge-", 6) == 0 ? "" : "forge-", folder) < (int)dirSize;
}

/* A save writes over no level that this session neither opened nor wrote last: the name gets the first number that is
   free. Returns 0 when none is. */
static int forge_free_name(char name[33]) {
    char dir[1100], path[1120], base[33];
    int n;
    snprintf(base, sizeof base, "%s", name);
    for (n = 1; n < 1000; n++) {
        char end[8] = "";
        FILE *f;
        if (n > 1)
            snprintf(end, sizeof end, " %d", n);
        snprintf(name, 33, "%.*s%s", (int)(32 - strlen(end)), base, end);
        /* With no folder there is nothing to write over. The save says so. */
        if (!forge_save_dir(name, dir, sizeof dir) || (forgeOwnLevel == G64Level() && strcmp(dir, forgeOwnDir) == 0))
            return 1;
        snprintf(path, sizeof path, "%s/pack.txt", dir);
        f = u8_fopen(path, "rb");
        if (!f)
            return 1;
        fclose(f);
    }
    return 0;
}

/* 1 when the level is one that this session opened from the player's own saves, or saved. */
static int forge_own_save(int level) {
    const char *name = forgeOwnDir, *p;
    for (p = forgeOwnDir; *p; p++)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return forgeOwnLevel == level && strncmp(name, "forge-", 6) == 0;
}

/* The save's name until the player types one. The player's own save keeps its name: it saves over itself. Another
   pack's level gets "Forge" before its name. One of the ROM's levels, and the
   canvas, get "Forge" and the level's name. */
static void forge_default_name(char *out, size_t size) {
    int level = G64Level();
    if (pack.name[0] && pack.lev && pack.level == level) {
        if (strncmp(pack.name, "Forge ", 6) == 0 || forge_own_save(level))
            snprintf(out, size, "%.32s", pack.name);
        else
            snprintf(out, size, "Forge %.26s", pack.name);
    } else {
        snprintf(out, size, "Forge %.20s", netplay_canvas() ? G64_CANVAS_NAME : g64_level_name(level));
    }
}

/* Saves the level as a pack, from the view's copy of the state: the level's own file with what the edits changed
   (forgelev.h). The pack's folder is one of those the start screen's PACK bar lists. A pack made from one of the
   ROM's levels plays on this machine and is never sent to another (g64_pack_may_send). */
static void forge_save(void) {
    /* The level that the game runs. A bonus level's game goes on to another level by itself. */
    int level = G64Level(), n, changes = 0, rule = 0;
    const uint8_t *lev = NULL;
    size_t levSize = 0, at = 0, outSize = 0;
    uint8_t *out = NULL;
    const char *why = NULL;
    char err[240], dir[1100];
    int own = pack.lev && pack.level == level;
    g64_pack made;
    memset(&made, 0, sizeof made);
    err[0] = 0;
    forgeSavedAt = now_ms() ? now_ms() : 1;
    forgeSaveOk = 0;
    if (own) {
        lev = pack.lev;
        levSize = pack.levSize;
    } else if (!baseRom || (why = g64_pack_level_from_rom(baseRom, baseRomSize, level, &at, &levSize)) != NULL) {
        why = why ? why : "there's no ROM";
    } else {
        lev = baseRom + at;
    }
    if (!why) {
        n = G64ForgeAll(forgeAll, (int)(sizeof forgeAll / sizeof forgeAll[0]));
        if (n >= (int)(sizeof forgeAll / sizeof forgeAll[0]))
            why = "the level has more objects than a save holds";
    }
    /* The parser stops a level file that takes too many of the game's memory blocks. */
    if (!why && !G64ForgeSaveFits())
        why = "the level is larger than the game loads";
    if (!why) {
        why = g64_forge_level_write(lev, levSize, forgeAll, n, G64ForgeTokens, &out, &outSize, &changes);
    }
    /* One of the ROM's levels without a change is no pack: a pack's level is never the ROM's own. */
    if (!why && !own && changes == 0)
        why = "nothing was changed";
    if (!why && !forgeSaveName[0])
        forge_default_name(forgeSaveName, sizeof forgeSaveName);
    if (!why && !forge_free_name(forgeSaveName))
        why = "every number for the name is taken";
    /* The session's script and models go with the level: the level may use the pack's models. */
    if (!why && g64_pack_make(forgeSaveName, level, out, outSize, pack.script, pack.scriptSize, pack.models,
                              pack.modelsSize, &gameBanks, &made, err, sizeof err) != 0)
        why = err;
    if (!why && baseRom) {
        why = g64_pack_check_ids_rom(&made, baseRom, baseRomSize, &rule, &at);
    }
    if (!why) {
        if (!forge_save_dir(forgeSaveName, dir, sizeof dir))
            why = "there's no folder to keep the level pack in";
        else if (g64_pack_save(dir, &made, err, sizeof err) != 0)
            why = err;
    }
    if (!why && level == G64_CANVAS_LEVEL && (netplay_canvas() || canvas_song())) {
        /* A save of the canvas keeps the canvas's song: the folder gets canvas.txt. */
        char mark[sizeof dir + 16];
        FILE *f;
        snprintf(mark, sizeof mark, "%s/%s", dir, CANVAS_MARK);
        f = u8_fopen(mark, "wb");
        if (f) {
            fputs("The level editor's canvas: the song comes from the session's seed.\n", f);
            fclose(f);
        }
    }
    if (why) {
        plog_printf("g64coopdx: forge: not saved: %s", why);
    } else {
        forgeSaveOk = 1;
        snprintf(forgeOwnDir, sizeof forgeOwnDir, "%s", dir);
        forgeOwnLevel = level;
        forgeSaveLooked = 0;
        forgeSavedEdits = G64ForgeEditCount();
        plog_printf("g64coopdx: forge: saved \"%s\" to %s (%d changes, %u bytes)", forgeSaveName, dir, changes,
                    (unsigned)outSize);
    }
    g64_pack_free(&made);
    free(out);
}

void netplay_forge_set_snap(int degrees) {
    int i;
    if (!forgePicked)
        return;
    for (i = 0; i < 4; i++)
        if (forgeSnaps[i] == degrees)
            *forge_snap_of(forgeRef) = (uint8_t)i;
}

static float forge_aspect(void) { return forgeIn.aspect > 0.1f && forgeIn.aspect < 10.0f ? forgeIn.aspect : 4.0f / 3.0f; }

/* A place's spot in the window (fractions) and an object's size there, in picture heights: how far the point at its
   radius to the camera's right lies from its middle. It is the same seen from any side. Returns 0 behind the camera. */
static int forge_on_screen(const GfxSceneView *view, const float at[3], float radius, const float right[3], float *sx,
                           float *sy, float *size) {
    float tx, ty, depth, dx, dy;
    if (!gfx_scene_project(view, at[0], at[1], at[2], sx, sy, &depth))
        return 0;
    *size = 0.0f;
    if (gfx_scene_project(view, at[0] + right[0] * radius, at[1] + right[1] * radius, at[2] + right[2] * radius, &tx,
                          &ty, &depth)) {
        dx = (tx - *sx) * forge_aspect();
        dy = ty - *sy;
        *size = sqrtf(dx * dx + dy * dy) / view->frameH;
    }
    return 1;
}

/* The object under the aim: the nearest to it in the picture, within its own size there. Something too small to
   see, or farther than FORGE_PICK_FAR, can't be picked. Returns its index, or -1. */
static int forge_aim(void) {
    GfxSceneView view;
    float ax = forgeIn.aimMouse ? forgeIn.aimX : 0.5f, ay = forgeIn.aimMouse ? forgeIn.aimY : 0.5f;
    float best = 0, eye[3], look[3], right[3];
    int i, found = -1;
    if (!gfx_scene_view(&view) || !view.valid || view.frameW <= 0 || view.frameH <= 0)
        return -1;
    if (!forgeIn.aimMouse) {
        ax = view.frameX + view.frameW * 0.5f;
        ay = view.frameY + view.frameH * 0.5f;
    }
    g64_editcam_view(&forgeCam, eye, look);
    g64_editcam_ground(&forgeCam, 1.0f, 0.0f, right);
    for (i = 0; i < forgeCount; i++) {
        const G64ForgeObject *o = &forgeObjects[i];
        float sx, sy, size, d, reach, dx, dy, dz, away;
        dx = o->draw[0] - eye[0], dy = o->draw[1] - eye[1], dz = o->draw[2] - eye[2];
        away = sqrtf(dx * dx + dy * dy + dz * dz);
        if (away > FORGE_PICK_FAR || !forge_on_screen(&view, o->draw, o->radius, right, &sx, &sy, &size))
            continue;
        if (size < 0.004f)
            continue;
        /* Distances in the picture count in picture heights. */
        dx = (sx - ax) * forge_aspect();
        dy = sy - ay;
        d = sqrtf(dx * dx + dy * dy) / view.frameH;
        reach = size < (away < 1500.0f ? 0.03f : 0.015f) ? (away < 1500.0f ? 0.03f : 0.015f) : size > 0.4f ? 0.4f : size;
        if (d > reach)
            continue;
        /* Small things in front of a large one win: the distance counts against the reach. */
        d = d / reach + away * 0.00002f;
        if (found < 0 || d < best) {
            found = i;
            best = d;
        }
    }
    return found;
}

/* Before the frame's input goes out: the edits to send, and what the mode does to the controller. Returns 1 while
   the player edits: their glove then gets no input. */
static int forge_before_step(void) {
    uint8_t m[G64_FORGE_MSG_MAX];
    size_t n;
    if (g64_iclient_moving(iclient) || !g64_iclient_game(iclient)) {
        if (forgeWant || forgeInstance != -1)
            forge_reset();
        forgeInstance = -1;
        return 0;
    }
    if (g64_iclient_instance(iclient) != forgeInstance) {
        forge_reset();
        forgeInstance = g64_iclient_instance(iclient);
        if (forgeAutoEnter) {
            forgeAutoEnter = 0;
            forgeWant = forgeWaitEnter = 1;
            plog_printf("g64coopdx: forge: edit on");
        }
    }
    n = g64_forge_client_tick(&forgeOut, (uint8_t)forgeInstance, m);
    /* A message that can't go out counts as refused: the edits behind it don't wait for it. */
    if (n && g64_iclient_forge_send(iclient, m, n) < 0)
        g64_forge_client_fail(&forgeOut);
    /* The game didn't park the player (a cameo began, a death): the enter waits until it can. The host's refusal
       ends the wish. */
    if (forgeOut.enterResult == G64_FORGE_NOTHING && forgeWant) {
        plog_printf("g64coopdx: forge: edit waits");
        forgeOut.enterResult = -1;
        forgeWaitEnter = 1;
    } else if (forgeOut.enterResult > G64_FORGE_DONE) {
        plog_printf("g64coopdx: forge: edit refused (%d)", forgeOut.enterResult);
        forgeOut.enterResult = -1;
        forgeWant = forgeWaitEnter = 0;
    }
    if (forgeOut.editResult >= 0) {
        static const char *const ops[5] = {"add", "delete", "restore", "lock", "unlock"};
        int op = forgeOut.editOp >= G64_FORGE_ADD && forgeOut.editOp <= G64_FORGE_UNLOCK ? forgeOut.editOp - G64_FORGE_ADD : 0;
        if (forgeOut.editResult != G64_FORGE_DONE) {
            forge_refuse(forgeOut.editOp == G64_FORGE_ADD      ? (forgeAddIsCopy ? NETPLAY_FORGE_AT_COPY : NETPLAY_FORGE_AT_ADD)
                         : forgeOut.editOp == G64_FORGE_DELETE ? NETPLAY_FORGE_AT_DELETE
                                                               : NETPLAY_FORGE_AT_LOCK);
            plog_printf("g64coopdx: forge: %s refused (%d)", ops[op], forgeOut.editResult);
        } else if (forgeOut.editOp == G64_FORGE_ADD) {
            plog_printf("g64coopdx: forge: added %04x", forgeOut.editRef);
            forgePickNew = forgeOut.editRef;
        } else {
            plog_printf("g64coopdx: forge: %s %04x done", ops[op], forgeOut.editRef);
        }
        if (forgeOut.editOp == G64_FORGE_ADD)
            forgeAdding = 0;
        forgeOut.editResult = -1;
        forgeSettle = 0;
    }
    if (forgeOut.undoResult >= 0) {
        if (forgeOut.undoResult != G64_FORGE_DONE) {
            forgeRefusedAt = now_ms() ? now_ms() : 1;
            /* The game did nothing. A lock is the one cause that passes: the step then stays in the history.
               Anything else (the object is gone) ends the step. forge_view reads the lock. */
            if (forgeOut.undoResult == G64_FORGE_NOTHING)
                forgeUndoKept = forgeOut.undoKind;
            plog_printf("g64coopdx: forge: undo refused (%d)", forgeOut.undoResult);
        } else {
            /* The object names each line: the log folds lines that repeat. */
            plog_printf("g64coopdx: forge: %s %04x", forgeOut.undoKind == 2 ? "done again" : "undone", forgeOut.undoRef);
        }
        forgeRefusedRef = forgeOut.undoRef;
        forgeOut.undoResult = -1;
        forgeSettle = 0;
    }
    return forgeWant && !forgeWaitEnter;
}

/* In the view's copy of the state, with this player in the game's variables, before the draw: the camera, the pick,
   the drag, and the panel's numbers. */
static void forge_view(void) {
    const G64ForgeObject *o;
    netplay_forge_controls in = forgeIn;
    float eye[3], look[3];
    int k, busy = g64_forge_client_busy(&forgeOut);
    forgeEditDrawn = 0;
    forgeIn.pressed = 0;
    forgeIn.mouseX = forgeIn.mouseY = 0;
    forgeIn.dragX = forgeIn.dragY = 0;
    forgeIn.zoom = forgeIn.zoom > 1.0f || forgeIn.zoom < -1.0f ? 0.0f : forgeIn.zoom;
    /* A pod race parks the players too: that is no edit mode. */
    forgeParked = G64ForgeParked(me) && !G64PodRunning();
    /* Edits that no save has: the game's own count, before the picture shows the picked object where it is
       dragged. */
    if (forgeUnsaved != (G64ForgeEditCount() != forgeSavedEdits))
        plog_printf("g64coopdx: forge: unsaved edits: %s", forgeUnsaved ? "no" : "yes");
    forgeUnsaved = G64ForgeEditCount() != forgeSavedEdits;
    /* A waiting enter goes out as soon as the game would park the player. */
    if (forgeWant && forgeWaitEnter && !busy && !forgeParked && G64ForgeCanPark(me) &&
        g64_forge_client_enter(&forgeOut)) {
        forgeOut.enterResult = -1;
        forgeWaitEnter = 0;
        forgeGrace = 40;
        busy = 1;
    }
    /* The wanted mode follows the game once the toggle's edit is answered. */
    if (forgeGrace > 0)
        forgeGrace--;
    else if (!busy && !forgeWaitEnter && forgeWant != forgeParked) {
        forgeWant = forgeParked;
    }
    if (forgeParked && !forgeLogParked) {
        plog_printf("g64coopdx: forge: parked");
    }
    forgeLogParked = forgeParked;
    memset(&forgeView, 0, sizeof forgeView);
    forgeView.waiting = forgeWant && forgeWaitEnter;
    if (!forgeWant || forgeWaitEnter) {
        /* The edit camera starts where the game's camera was while the player played. */
        if (!forgeParked) {
            G64ViewCamera(forgeGameEye, forgeGameLook);
            forgeGloveSet = G64PlayerPosition(me, &forgeGlove[0], &forgeGlove[1], &forgeGlove[2]);
            forgeCamSet = 0;
        }
        forgePicked = 0;
        forgeAimed = -1;
        if (!forgeParked)
            return;
    }
    if (!forgeCamSet) {
        float homeEye[3], homeLook[3];
        forge_home_view(homeEye, homeLook);
        g64_editcam_start(&forgeCam, homeEye, homeLook);
        forgeCamSet = 1;
        {
            /* For tests: G64_TEST_EDITCAM=X,Y,Z,YAW,PITCH starts the edit camera there (tests/rom/forge_window.py). */
            const char *v = getenv("G64_TEST_EDITCAM");
            float e[3], yaw, pitch;
            if (v && sscanf(v, "%f,%f,%f,%f,%f", &e[0], &e[1], &e[2], &yaw, &pitch) == 5) {
                memcpy(forgeCam.eye, e, sizeof e);
                forgeCam.yaw = yaw;
                forgeCam.pitch = pitch;
            }
        }
    }
    if (pauseOpen) {
        /* The pause menu takes the controls. The panel keeps the glyphs of what was used last. */
        int aim = in.aimMouse;
        memset(&in, 0, sizeof in);
        in.aimMouse = aim;
    }
    /* The camera: the right stick and the mouse turn it. */
    {
        float sens = (float)(in.sensitivity < 1 ? 10 : in.sensitivity > 40 ? 40 : in.sensitivity) * (3.14159265f / 18000.0f);
        float pitch = in.lookY * G64_EC_TURN - (float)(in.invertY ? -in.mouseY : in.mouseY) * sens;
        g64_editcam_turn(&forgeCam, -in.lookX * G64_EC_TURN - (float)in.mouseX * sens,
                         pitch);
    }
    if (in.pressed & NETPLAY_FORGE_SPEED)
        g64_editcam_next_speed(&forgeCam, 1);
    if (in.pressed & NETPLAY_FORGE_SLOWER)
        g64_editcam_next_speed(&forgeCam, -1);
    /* The save reads the game's own state: before the picked object is shown where the player drags it, which
       changes the view's copy. A drag under way is saved where the host last put it. */
    if ((in.pressed & NETPLAY_FORGE_SAVE) && forgeParked)
        forge_save();
    forgeCount = forgeParked ? G64ForgeObjects(forgeObjects, FORGE_OBJECTS) : 0;
    o = forge_picked();
    if (forgePicked && !o)
        forge_drop();
    if (o && forgeParked) {
        float step[3], rate = g64_editcam_speed(&forgeCam) * (forgeCam.dist < 200.0f ? 200.0f : forgeCam.dist) * 0.012f;
        int dragged = in.dragX != 0 || in.dragY != 0;
        /* A locked object stays as it is: the game would refuse the edit. */
        int free = !(o->state & G64_FORGE_LOCKED);
        int moving = (in.moveX != 0 || in.moveY != 0 || in.lift != 0 || dragged) && (o->flags & G64_FORGE_MOVABLE) && free;
        uint8_t *snap = forge_snap_of(forgeRef);
        /* With no edit under way the place is the game's. */
        if (!forgeDragging && !busy && ++forgeSettle > 4) {
            memcpy(forgePlace, o->anchor, sizeof forgePlace);
            forge_turn_of(o, forgeTurn);
        }
        if (moving) {
            if (!forgeDragging) {
                memcpy(forgeFrom, forgePlace, sizeof forgeFrom);
                forgeDragging = 1;
                forgeDragFrames = 0;
            }
            g64_editcam_ground(&forgeCam, in.moveX, in.moveY, step);
            forgePlace[0] = forge_clamp(forgePlace[0] + step[0] * rate);
            forgePlace[1] = forge_clamp(forgePlace[1] + in.lift * rate);
            forgePlace[2] = forge_clamp(forgePlace[2] + step[2] * rate);
            if (dragged) {
                /* The mouse drags the object on the ground plane: a window's height of motion is about the
                   picture's height at the object's distance. The mouse up is away from the camera. */
                float per = forgeCam.dist * 1.4f / 1000.0f;
                g64_editcam_ground(&forgeCam, (float)in.dragX * per, -(float)in.dragY * per, step);
                forgePlace[0] = forge_clamp(forgePlace[0] + step[0]);
                forgePlace[2] = forge_clamp(forgePlace[2] + step[2]);
            }
            if (++forgeDragFrames % FORGE_DRAG_EVERY == 0)
                forge_send_move(0);
        } else if (forgeDragging) {
            forgeDragging = 0;
            forge_send_move(1);
        }
        if ((in.pressed & NETPLAY_FORGE_SNAP) && (o->flags & G64_FORGE_TURNABLE))
            *snap = (uint8_t)((*snap + 1) % 4);
        /* The palette may be open: an object just added is picked, and turning it is the next step. */
        if ((o->flags & G64_FORGE_TURNABLE) && free) {
            int dir = 0, degrees = forgeSnaps[*snap % 4];
            float now = forge_degrees(forgeTurn, o->kind), to = now;
            if (degrees) {
                /* A step for each press, onto the snap's own angles. */
                dir = (in.pressed & NETPLAY_FORGE_RIGHT ? 1 : 0) - (in.pressed & NETPLAY_FORGE_LEFT ? 1 : 0);
                if (dir > 0)
                    to = floorf(now / (float)degrees + 1.001f) * (float)degrees;
                else if (dir < 0)
                    to = ceilf(now / (float)degrees - 1.001f) * (float)degrees;
            } else {
                /* Slow at first, for fine angles, then faster. */
                dir = (in.held & NETPLAY_FORGE_RIGHT ? 1 : 0) - (in.held & NETPLAY_FORGE_LEFT ? 1 : 0);
                forgeTurnHeld = dir ? forgeTurnHeld + 1 : 0;
                to = now + (forgeTurnHeld > 10 ? 3.0f : 0.5f) * (float)dir;
            }
            if (in.pressed & NETPLAY_FORGE_RESET) {
                dir = 1;
                to = 0.0f;
            }
            if (dir) {
                if (!forgeTurning || degrees || (in.pressed & NETPLAY_FORGE_RESET)) {
                    g64_forge_client_close(&forgeOut);
                    memcpy(forgeTurnFrom, forgeTurn, sizeof forgeTurnFrom);
                }
                forge_turn_to(o->kind, to, forgeTurn);
                forgeTurning = !degrees && !(in.pressed & NETPLAY_FORGE_RESET);
                forge_send_turn(o->kind);
                if (!forgeTurning)
                    g64_forge_client_close(&forgeOut);
            } else if (forgeTurning) {
                forgeTurning = 0;
                g64_forge_client_close(&forgeOut);
            }
        }
        /* The picture shows the object where the player has put it, before the host's frame brings it there. */
        if (o->flags & G64_FORGE_MOVABLE)
            G64ForgeMove(me, forgeRef, forgePlace[0], forgePlace[1], forgePlace[2]);
        if (o->flags & G64_FORGE_TURNABLE)
            G64ForgeTurn(me, forgeRef, forgeTurn[0], forgeTurn[1], forgeTurn[2]);
        forgeCount = G64ForgeObjects(forgeObjects, FORGE_OBJECTS);
        o = forge_picked();
    }
    /* An undo or a redo that the game didn't carry out left its step in the history. It stays there when the
       object is locked, and goes when it is not: the object is gone, and no later try would do more. */
    if (forgeUndoKept) {
        G64ForgeObject kept;
        if (!G64ForgeFind(forgeRefusedRef, &kept) || !(kept.state & G64_FORGE_LOCKED))
            g64_forge_client_forget(&forgeOut, forgeUndoKept);
        forgeUndoKept = 0;
    }
    /* An undo or a redo of a locked object's step is not sent: the game would refuse it. The step stays. */
    for (k = 1; k <= 2; k++) {
        const g64_forge_step *step = k == 1 ? (forgeOut.undoCount ? &forgeOut.undo[forgeOut.undoCount - 1] : NULL)
                                            : (forgeOut.redoCount ? &forgeOut.redo[forgeOut.redoCount - 1] : NULL);
        G64ForgeObject of;
        if (!(in.pressed & (k == 1 ? NETPLAY_FORGE_UNDO : NETPLAY_FORGE_REDO)))
            continue;
        /* A press while another undo or redo is on its way waits for it (forge.c): the step it will meet isn't
           known yet. */
        if (step && !g64_forge_client_busy(&forgeOut) && (step->ref >> 12) < G64_FORGE_KINDS &&
            G64ForgeFind(step->ref, &of) && (of.state & G64_FORGE_LOCKED)) {
            forgeRefusedAt = now_ms() ? now_ms() : 1;
            forgeRefusedRef = step->ref;
            plog_printf("g64coopdx: forge: %s refused here: %04x is locked", k == 1 ? "undo" : "redo", step->ref);
        } else if (k == 1) {
            g64_forge_client_undo(&forgeOut);
        } else {
            g64_forge_client_redo(&forgeOut);
        }
    }
    /* An added object is picked as soon as the game lists it. A copy then takes its model's turn. */
    if (forgePickNew >= 0) {
        for (k = 0; k < forgeCount; k++)
            if (forgeObjects[k].ref == forgePickNew) {
                forge_drop();
                forge_take(&forgeObjects[k]);
                o = &forgeObjects[k];
                if (forgeCopyTurn && (o->flags & G64_FORGE_TURNABLE)) {
                    memcpy(forgeTurnFrom, forgeTurn, sizeof forgeTurnFrom);
                    memcpy(forgeTurn, forgeCopy, sizeof forgeTurn);
                    forge_send_turn(o->kind);
                    g64_forge_client_close(&forgeOut);
                }
                forgeCopyTurn = 0;
                forgePickNew = -1;
                break;
            }
    }
    /* The palette: what the level's banks hold of the chosen kind, and whether each would fit now. */
    if ((in.pressed & NETPLAY_FORGE_PALETTE) || (forgePalette && (in.pressed & NETPLAY_FORGE_CLOSE))) {
        forgePalette = !forgePalette;
        plog_printf("g64coopdx: forge: palette %s", forgePalette ? "open" : "closed");
    }
    if (forgePalette) {
        int *row;
        if (in.pressed & NETPLAY_FORGE_KIND_NEXT)
            forgePalKind = (forgePalKind + 1) % 4;
        if (in.pressed & NETPLAY_FORGE_KIND_PREV)
            forgePalKind = (forgePalKind + 3) % 4;
        forgeChoiceCount = G64ForgePalette(forgePalKind, forgeChoices, NETPLAY_FORGE_CHOICES);
        row = &forgePalRow[forgePalKind];
        if (in.pressed & NETPLAY_FORGE_NEXT)
            (*row)++;
        if (in.pressed & NETPLAY_FORGE_PREV)
            (*row)--;
        if (*row >= forgeChoiceCount)
            *row = forgeChoiceCount - 1;
        if (*row < 0)
            *row = 0;
        for (k = 0; k < forgeChoiceCount; k++) {
            const G64ForgeChoice *c = &forgeChoices[k];
            const char *name = c->name[0] ? c->name : forge_type_name(forgePalKind, c->what & 0xFFF);
            int same = 1, j;
            /* Two models of one name: the second is "NAME 2". */
            for (j = 0; j < k; j++)
                same += forgeChoices[j].name[0] && strcmp(forgeChoices[j].name, c->name) == 0;
            if (c->name[0] && same > 1)
                snprintf(forgeChoiceRows[k].name, sizeof forgeChoiceRows[k].name, "%.8s %d", name, same);
            else
                snprintf(forgeChoiceRows[k].name, sizeof forgeChoiceRows[k].name, "%s", name);
            forgeChoiceRows[k].fits = c->fits;
            forgeChoiceRows[k].size = c->size & 3;
            forgeChoiceRows[k].level = (c->size & G64_FORGE_CHOICE_LEVEL) != 0;
        }
    }
    if ((in.pressed & NETPLAY_FORGE_ADD) && forgePalette && !forgeAdding) {
        const G64ForgeChoice *c = forgeChoiceCount > 0 ? &forgeChoices[forgePalRow[forgePalKind]] : NULL;
        float at[3];
        forge_new_place(o, forgePalKind, at);
        /* The palette stays open: the next add needs no second press. */
        if (c && c->fits && g64_forge_client_add(&forgeOut, c->what, at)) {
            forgeAdding = 1;
            forgeCopyTurn = forgeAddIsCopy = 0;
            plog_printf("g64coopdx: forge: add %04x at %.0f %.0f %.0f", c->what, (double)at[0], (double)at[1],
                        (double)at[2]);
        } else {
            /* It doesn't fit: the banks lack it, or the heap or one of the game's lists is full. */
            forge_refuse(NETPLAY_FORGE_AT_ADD);
            plog_printf("g64coopdx: forge: add refused here");
        }
    }
    if ((in.pressed & NETPLAY_FORGE_COPY) && o && !forgeAdding) {
        float at[3];
        forge_new_place(o, o->kind, at);
        if ((o->what & 0xFFF) != G64_FORGE_NO_WHAT && G64ForgeCanAdd(o->what) &&
            g64_forge_client_add(&forgeOut, o->what, at)) {
            forgeAdding = 1;
            forgeCopyTurn = forgeAddIsCopy = 1;
            memcpy(forgeCopy, forgeTurn, sizeof forgeCopy);
            plog_printf("g64coopdx: forge: copy %04x at %.0f %.0f %.0f", forgeRef, (double)at[0], (double)at[1],
                        (double)at[2]);
        } else {
            forge_refuse(NETPLAY_FORGE_AT_COPY);
            plog_printf("g64coopdx: forge: copy refused here");
        }
    }
    if ((in.pressed & NETPLAY_FORGE_LOCK) && o && !g64_forge_client_lock(&forgeOut, forgeRef, !(o->state & G64_FORGE_LOCKED)))
        forge_refuse(NETPLAY_FORGE_AT_LOCK);
    if ((in.pressed & NETPLAY_FORGE_DELETE) && o) {
        /* A delete that can't be done leaves the object picked. One that is done takes the object out of the
           list, and the pick ends with it. */
        int can = (o->flags & G64_FORGE_DELETABLE) && !(o->state & G64_FORGE_LOCKED);
        if (can && forgeDragging) {
            forgeDragging = 0;
            forge_send_move(1);
        }
        if (!can || !g64_forge_client_delete(&forgeOut, forgeRef)) {
            forge_refuse(NETPLAY_FORGE_AT_DELETE);
            plog_printf("g64coopdx: forge: delete refused here");
        } else {
            plog_printf("g64coopdx: forge: delete %04x", forgeRef);
        }
    }
    /* The camera's place: it orbits the picked object, or flies. */
    if (o) {
        g64_editcam_orbit(&forgeCam, o->draw, in.zoom);
    } else {
        g64_editcam_fly(&forgeCam, in.moveX, in.moveY, in.rise);
    }
    forgeAimed = forgeParked ? forge_aim() : -1;
    {
        /* For tests: G64_TEST_FORGE_PICK=REF (four hex digits) makes a pick with nothing under the aim take that
           object. */
        static int testRef = -2;
        if (testRef == -2) {
            const char *v = getenv("G64_TEST_FORGE_PICK");
            testRef = v ? (int)strtol(v, NULL, 16) : -1;
        }
        if (testRef >= 0 && forgeAimed < 0 && (in.pressed & NETPLAY_FORGE_PICK)) {
            int i;
            for (i = 0; i < forgeCount; i++)
                if (forgeObjects[i].ref == testRef)
                    forgeAimed = i;
        }
    }
    if (in.pressed & NETPLAY_FORGE_HOME) {
        float homeEye[3], homeLook[3];
        forge_drop();
        o = NULL;
        forge_home_view(homeEye, homeLook);
        g64_editcam_start(&forgeCam, homeEye, homeLook);
        plog_printf("g64coopdx: forge: camera home at %.0f %.0f %.0f", homeEye[0], homeEye[1], homeEye[2]);
    } else if (in.pressed & NETPLAY_FORGE_DROP) {
        forge_drop();
        o = NULL;
    } else if (in.pressed & NETPLAY_FORGE_PICK) {
        if (forgeAimed >= 0 && (!forgePicked || forgeObjects[forgeAimed].ref != forgeRef)) {
            forge_drop();
            o = &forgeObjects[forgeAimed];
            forge_take(o);
        } else if (forgeAimed < 0) {
            forge_drop();
            o = NULL;
            forgeMissAt = now_ms() ? now_ms() : 1;
            forgeMissX = in.aimMouse ? in.aimX : -1.0f;
            forgeMissY = in.aimMouse ? in.aimY : -1.0f;
        }
    }
    g64_editcam_view(&forgeCam, eye, look);
    G64SetViewCameraAt(eye, look);
    forgeEditDrawn = 1;
    /* The edit view sees the whole level: the fog stands at the far end, in the view's copy only. */
    G64ForgeViewFog();
    /* The panel's numbers. */
    forgeView.active = 1;
    forgeView.aimMouse = in.aimMouse;
    forgeView.speed = g64_editcam_speed(&forgeCam);
    forgeView.undo = forgeOut.undoCount;
    forgeView.redo = forgeOut.redoCount;
    forgeView.busy = g64_forge_client_busy(&forgeOut);
    forgeView.refused = forgeRefusedAt != 0 && now_ms() - forgeRefusedAt < 2000u;
    forgeView.editRefused = forgeEditRefusedAt != 0 && now_ms() - forgeEditRefusedAt < 2000u ? forgeEditRefusedButton : 0;
    forgeView.saveHold = in.saveHold;
    forgeView.palette = forgePalette;
    forgeView.paletteKind = forgePalKind;
    forgeView.paletteChoice = forgePalRow[forgePalKind];
    forgeView.paletteCount = forgePalette ? forgeChoiceCount : 0;
    forgeView.choices = forgeChoiceRows;
    forgeView.unsaved = forgeUnsaved;
    forgeView.saved = forgeSavedAt != 0 && now_ms() - forgeSavedAt < 2000u ? (forgeSaveOk ? 1 : -1) : 0;
    /* The name of the next save. Looked up twice a second. */
    if (forgeSaveLooked == 0 || now_ms() - forgeSaveLooked > 500u) {
        if (forgeSaveName[0])
            snprintf(forgeNextName, sizeof forgeNextName, "%s", forgeSaveName);
        else
            forge_default_name(forgeNextName, sizeof forgeNextName);
        forge_free_name(forgeNextName);
        forgeSaveLooked = now_ms() ? now_ms() : 1;
    }
    snprintf(forgeView.saveName, sizeof forgeView.saveName, "%s", forgeNextName);
    g64_editcam_ground(&forgeCam, 1.0f, 0.0f, forgeView.right);
    if (forgeView.refused) {
        for (k = 0; k < forgeCount; k++)
            if (forgeObjects[k].ref == forgeRefusedRef) {
                forgeView.haveRefused = 1;
                memcpy(forgeView.refusedAt, forgeObjects[k].draw, sizeof forgeView.refusedAt);
                forgeView.refusedRadius = forgeObjects[k].radius;
            }
    }
    if (forgeMissAt != 0 && now_ms() - forgeMissAt < 500u) {
        forgeView.missedPick = 1;
        forgeView.missX = forgeMissX;
        forgeView.missY = forgeMissY;
    }
    /* A mark on each object that can be picked, near enough. */
    for (k = 0; k < forgeCount && forgeView.marks < NETPLAY_FORGE_MARKS; k++) {
        const G64ForgeObject *m = &forgeObjects[k];
        float dx = m->draw[0] - eye[0], dy = m->draw[1] - eye[1], dz = m->draw[2] - eye[2];
        netplay_forge_mark *mk;
        if ((o && m->ref == o->ref) || dx * dx + dy * dy + dz * dz > FORGE_MARK_FAR * FORGE_MARK_FAR)
            continue;
        mk = &forgeView.mark[forgeView.marks++];
        memcpy(mk->at, m->draw, sizeof mk->at);
        mk->radius = m->radius;
        mk->kind = m->kind;
        mk->locked = !(m->flags & G64_FORGE_MOVABLE);
        mk->padlock = (m->state & G64_FORGE_LOCKED) != 0;
    }
    if (forgeAimed >= 0 && (!o || forgeObjects[forgeAimed].ref != o->ref)) {
        forgeView.haveAim = 1;
        memcpy(forgeView.aim, forgeObjects[forgeAimed].draw, sizeof forgeView.aim);
        forgeView.aimRadius = forgeObjects[forgeAimed].radius;
    }
    if (o) {
        static const char *const kinds[4] = {"Platform", "Enemy", "Garib", "Pick-up"};
        const char *type = forge_type_name(o->kind, o->type);
        forgeView.picked = 1;
        forgeView.kind = o->kind;
        forgeView.padlock = (o->state & G64_FORGE_LOCKED) != 0;
        forgeView.locked = !(o->flags & G64_FORGE_MOVABLE) || forgeView.padlock;
        forgeView.turnable = (o->flags & G64_FORGE_TURNABLE) != 0 && !forgeView.padlock;
        forgeView.deletable = (o->flags & G64_FORGE_DELETABLE) != 0 && !forgeView.padlock;
        forgeView.copyable = (o->what & 0xFFF) != G64_FORGE_NO_WHAT && G64ForgeCanAdd(o->what);
        snprintf(forgeView.name, sizeof forgeView.name, "%s", o->name[0] ? o->name : type[0] ? type : kinds[o->kind & 3]);
        for (k = 0; k < 3; k++)
            forgeView.pos[k] = forgeView.locked ? o->anchor[k] : forgePlace[k];
        forgeView.yaw = forgeView.turnable ? forge_degrees(forgeTurn, o->kind) : 0.0f;
        forgeView.snap = forgeSnaps[*forge_snap_of(forgeRef) % 4];
        forgeView.havePicked = 1;
        memcpy(forgeView.pickedAt, o->draw, sizeof forgeView.pickedAt);
        forgeView.pickedRadius = o->radius;
        if (forgeView.turnable) {
            /* A turn by a about the vertical axis takes the object's front (+z) to (sin a, 0, cos a). */
            float a = forgeView.yaw * 0.0174532925f, r = o->radius > 20.0f ? o->radius : 20.0f;
            forgeView.haveFront = 1;
            forgeView.pickedFront[0] = o->draw[0] + sinf(a) * r;
            forgeView.pickedFront[1] = o->draw[1];
            forgeView.pickedFront[2] = o->draw[2] + cosf(a) * r;
        }
    }
}

/* For tests of the first-person view (tests/rom/firstperson_window.py). G64_TEST_INPUT="FROM-TO:BUTTONS:X:Y;..."
   gives the controller for the game frames FROM to TO (BUTTONS in hex). G64_TEST_SHOTS="PREFIX:FRAME,FRAME,..." asks
   for a picture of the window at each frame: netplay_test_shot names it. */
static char testShot[600];

static void test_input(uint16_t *buttons, int8_t *stickX, int8_t *stickY) {
    const char *v = getenv("G64_TEST_INPUT"), *shots = getenv("G64_TEST_SHOTS");
    uint32_t f = g64_iclient_frame(iclient);
    static uint32_t shotDone = 0xFFFFFFFFu;
    while (v && *v) {
        unsigned from, to, b;
        int x, y;
        if (sscanf(v, "%u-%u:%x:%d:%d", &from, &to, &b, &x, &y) == 5 && f >= from && f <= to) {
            *buttons = (uint16_t)b;
            *stickX = (int8_t)(x < -80 ? -80 : x > 80 ? 80 : x);
            *stickY = (int8_t)(y < -80 ? -80 : y > 80 ? 80 : y);
        }
        v = strchr(v, ';');
        v = v ? v + 1 : NULL;
    }
    if (shots && !testShot[0]) {
        const char *at = strchr(shots, ':');
        while (at) {
            uint32_t want;
            at++;
            want = (uint32_t)strtoul(at, NULL, 10);
            /* A window frame can run more than one game frame: a frame that was passed over is taken at the next. */
            if (want <= f && (shotDone == 0xFFFFFFFFu || want > shotDone)) {
                snprintf(testShot, sizeof testShot, "%.*s%05u.png", (int)(strchr(shots, ':') - shots), shots,
                         (unsigned)want);
                shotDone = want;
                break;
            }
            at = strchr(at, ',');
        }
    }
}

/* ---- Non-stop's portraits' flyovers (flyover.h, docs/non-stop.md). The view picks the portraits that play and shows
   the pictures this machine has; netplay_flyovers draws them before the frame. Nothing of it is in the game's state.

   A portrait's picture is FLY_W x FLY_H: a power of two times the plaque's 32 by 32 picture, and wider than high, as
   the plaque is (about 66 by 40 units). The 4:3 view widens by FLY_WIDE to that shape. */
#define FLY_W 256
#define FLY_H 128
#define FLY_WIDE 1.24f
static g64_flyover *flyover;
/* The portraits that play now (their numbers and levels), and the ones with a picture. */
static int flyLive[G64_FLYOVER_LIVE], flyLevel[G64_FLYOVER_LIVE], flyLiveCount;
static unsigned char flyHave[G64_NONSTOP_PORTRAITS];
static uint32_t flyStart;
static unsigned flyTurn;
/* The pictures drawn in a game frame, and the live portraits drawn now (indexes into flyLive) with their levels. */
#define FLY_TURN 2
static int flyJob[FLY_TURN], flyJobLevel[FLY_TURN];
static int flyOff = -1;

/* In the view, with the view's camera set: the portraits in the picture, the nearest of them to play, and the
   pictures this machine has in place of the plaques' own. The plaques' lists change in the view's copy of the state
   only. */
static void flyover_view(void) {
    float pos[G64_NONSTOP_PORTRAITS][3], depth[G64_NONSTOP_PORTRAITS];
    int level[G64_NONSTOP_PORTRAITS], seen[G64_NONSTOP_PORTRAITS], pick[G64_FLYOVER_LIVE], n, i;
    flyLiveCount = 0;
    {
        /* For tests: G64_TEST_VIEW_AT="X,Y,Z,TX,TY,TZ" puts the view's camera at X, Y, Z, looking at TX, TY, TZ
           (tests/rom/nonstop_window.py). */
        const char *v = getenv("G64_TEST_VIEW_AT");
        float eye[3], at[3];
        if (v && sscanf(v, "%f,%f,%f,%f,%f,%f", &eye[0], &eye[1], &eye[2], &at[0], &at[1], &at[2]) == 6)
            G64SetViewCameraAt(eye, at);
    }
    /* For tests: G64_TEST_NO_FLYOVERS leaves the plaques as the game draws them. */
    if (flyOff < 0)
        flyOff = getenv("G64_TEST_NO_FLYOVERS") != NULL;
    if (!pack.nonstop || vrOn || forgeWant || flyOff ||
        (n = G64NonStopPortraits(pos, level, G64_NONSTOP_PORTRAITS)) <= 0)
        return;
    for (i = 0; i < n; i++)
        seen[i] = level[i] >= 0 && G64NonStopPortraitSeen(pos[i], &depth[i]);
    n = g64_flyover_pick(seen, depth, n, G64_FLYOVER_LIVE, pick);
    for (i = 0; i < n; i++) {
        flyLive[i] = pick[i];
        flyLevel[i] = level[pick[i]];
    }
    flyLiveCount = n;
    for (i = 0; i < G64_NONSTOP_PORTRAITS; i++)
        if (flyHave[i])
            G64NonStopPortraitShow(i, INSET_IMAGE(i));
}

static void flyover_draw(void *ctx, int job, const void *tasks, int count) {
    (void)ctx;
    if (gfx_inset_draw(flyLive[flyJob[job]], tasks, count, FLY_W, FLY_H, FLY_WIDE))
        flyHave[flyLive[flyJob[job]]] = 1;
}

/* Draws the live portraits' pictures, with levels built from the state from. */
static void flyover_jobs(Engine *e, const void *from) {
    if (!flyover && (flyover = g64_flyover_new(e, from)) == NULL) {
        flyLiveCount = 0;
        return;
    }
    if (flyStart == 0)
        flyStart = now_ms() ? now_ms() : 1;
    /* FLY_TURN portraits' pictures are drawn in a game frame, in turn, and one level is built at most
       (docs/non-stop.md, "The portraits' flyovers"). Portraits without a picture yet come first. */
    {
        unsigned long bytes;
        int before, after, n = 0, k;
        uint32_t t0 = now_ms();
        for (k = 0; k < flyLiveCount && n < FLY_TURN; k++)
            if (!flyHave[flyLive[k]])
                flyJob[n++] = k;
        for (k = 0; k < flyLiveCount && n < FLY_TURN && n < flyLiveCount; k++) {
            int j = (int)(flyTurn++ % (unsigned)flyLiveCount), m;
            for (m = 0; m < n && flyJob[m] != j; m++)
                ;
            if (m == n)
                flyJob[n++] = j;
        }
        for (k = 0; k < n; k++)
            flyJobLevel[k] = flyLevel[flyJob[k]];
        g64_flyover_states(flyover, &bytes, &before);
        g64_flyover_render(flyover, flyJobLevel, n, (double)(uint32_t)(t0 - flyStart) / 1000.0, 1, flyover_draw,
                           NULL);
        if (g64_flyover_states(flyover, &bytes, &after) >= 0 && after != before)
            plog_printf("g64coopdx: a portrait's flyover: a level built in %u ms; %lu KB for the levels kept",
                        (unsigned)(now_ms() - t0), bytes / 1024);
    }
    flyLiveCount = 0;
}

void netplay_flyovers(void) {
    if (!active || flyLiveCount == 0 || !boot)
        return;
    flyover_jobs(engine, boot);
}

/* ---- An Archipelago run's wayroom portraits (docs/archipelago.md, "The portraits' flyovers"). The run is solo: the
   game's own state is drawn, with no view copy. So the plaques keep their lists, and the renderer reads each picture
   in place of its plaque's own (gfx_inset_alias). A level's picture is in the inset slot of its level bit. Solo has
   no boot state: soloBoot is made once, from the state before the start screen and power-on, as the start screen's
   backgrounds are. */
#define AP_PORTRAITS 5
static void *soloBoot;
static int soloFrame = -1;
static int soloShown[AP_PORTRAITS], soloShownCount;

/* Makes soloBoot. The engine's state is saved first and loaded again after. */
static int solo_boot(Engine *e, const void *beforeTitle) {
    size_t size = engine_state_size(e);
    unsigned char *live;
    int ok = 0;
    if (soloBoot)
        return 1;
    soloBoot = malloc(size);
    live = malloc(size);
    if (soloBoot && live) {
        /* Buffers that never held a state: engine_save copies all of it. */
        memset(soloBoot, 0, ENGINE_STATE_HEADER);
        memset(live, 0, ENGINE_STATE_HEADER);
        engine_save(e, live);
        if (engine_load(e, beforeTitle) == 0) {
            port_game_boot();
            engine_save(e, soloBoot);
            ok = 1;
        }
        engine_load(e, live);
    }
    free(live);
    if (!ok) {
        free(soloBoot);
        soloBoot = NULL;
    }
    return ok;
}

void netplay_solo_flyovers(Engine *e, const void *beforeTitle, int allowed) {
    float pos[AP_PORTRAITS][3], depth[AP_PORTRAITS];
    int level[AP_PORTRAITS], seen[AP_PORTRAITS], slot[AP_PORTRAITS], pick[G64_FLYOVER_LIVE], aliasSlot[AP_PORTRAITS];
    unsigned int image[AP_PORTRAITS], aliasAddr[AP_PORTRAITS];
    int n = 0, i, k, aliases = 0, frame;
    if (flyOff < 0)
        flyOff = getenv("G64_TEST_NO_FLYOVERS") != NULL;
    flyLiveCount = 0;
    if (!active && allowed && !flyOff && e && beforeTitle)
        n = G64ApPortraits(pos, level, image, AP_PORTRAITS);
    if (n <= 0) {
        gfx_inset_alias(NULL, NULL, 0);
        soloShownCount = 0;
        return;
    }
    /* The log names the levels behind the doors once for each visit (tests/rom/ap_window.py). */
    for (i = 0; i < n && n == soloShownCount && soloShown[i] == level[i]; i++)
        ;
    if (i < n || n != soloShownCount) {
        char text[80];
        int at = 0;
        for (i = 0; i < n; i++) {
            soloShown[i] = level[i];
            at += snprintf(text + at, sizeof text - (size_t)at, " %d", level[i]);
        }
        soloShownCount = n;
        plog_printf("g64coopdx: archipelago: the wayroom's portraits show levels%s", text);
    }
    for (i = 0; i < n; i++) {
        slot[i] = G64ApLevelBit(level[i]);
        seen[i] = slot[i] >= 0 && slot[i] < G64_NONSTOP_PORTRAITS && G64NonStopPortraitSeen(pos[i], &depth[i]);
    }
    k = g64_flyover_pick(seen, depth, n, G64_FLYOVER_LIVE, pick);
    for (i = 0; i < k; i++) {
        flyLive[i] = slot[pick[i]];
        flyLevel[i] = level[pick[i]];
    }
    flyLiveCount = k;
    /* The pictures are drawn once for each game frame, as online: a drawn frame that ran no game frame draws none. */
    frame = port_game_frame_count();
    if (k > 0 && frame != soloFrame && solo_boot(e, beforeTitle)) {
        soloFrame = frame;
        flyover_jobs(e, soloBoot);
    }
    flyLiveCount = 0;
    for (i = 0; i < n; i++)
        if (slot[i] >= 0 && slot[i] < G64_NONSTOP_PORTRAITS && flyHave[slot[i]]) {
            aliasAddr[aliases] = image[i];
            aliasSlot[aliases++] = slot[i];
        }
    gfx_inset_alias(aliasAddr, aliasSlot, aliases);
}

static void flyover_end(void) {
    g64_flyover_free(flyover);
    flyover = NULL;
    flyLiveCount = 0;
    memset(flyHave, 0, sizeof flyHave);
    flyStart = 0;
    free(soloBoot);
    soloBoot = NULL;
    soloFrame = -1;
    soloShownCount = 0;
    gfx_inset_alias(NULL, NULL, 0);
    gfx_insets_free();
}

unsigned netplay_game_frame(void) {
    return active && iclient ? (unsigned)g64_iclient_frame(iclient) : 0u;
}

/* 1 while a test's picture waits for the next drawn frame. The drawn frame is then the latest game frame as it is, or
   G64_TEST_SHOT_T's blend of the two latest (tests/rom/pause_window.py): the picture doesn't depend on the timing. */
int netplay_test_shot_waiting(void) {
    return testShot[0] != 0;
}

float netplay_test_shot_t(void) {
    const char *t = getenv("G64_TEST_SHOT_T");
    return t ? (float)atof(t) : -1.0f;
}

const char *netplay_test_shot(void) {
    static char name[sizeof testShot];
    if (!testShot[0])
        return NULL;
    memcpy(name, testShot, sizeof name);
    testShot[0] = 0;
    return name;
}

/* 1 while the game stops for the pause menu: in the games that this machine plays alone (soloGame).
   The pane's fade still runs, and the game goes on when the pane begins to close. The music and the effects are
   quieter meanwhile, as in the game's own pause. */
static int game_stopped(void) {
    return soloGame && players <= 2 && pauseOpen;
}
static void duck_sound(void) {
    int want = game_stopped(), mutes = pr_sound_mutes();
    if ((want == soundDucked && mutes == prSoundKey) || soundVolumes[0] < 0)
        return;
    soundDucked = want;
    prSoundKey = mutes;
    /* Practice's Mute music and Mute sound effects (milestone 11) are this machine's own. */
    soundout_volumes(soundVolumes[0], (mutes & 1) ? 0 : want ? soundVolumes[1] / 4 : soundVolumes[1],
                     want || (mutes & 2) ? 0 : soundVolumes[2]);
}

/* Glod's tournament: the race's results, kept each frame while it runs. With podEnd set, the session ends a while
   after the race does. A race left before its end has no results. */
static int podEnd, podCount, podOver, podLevel;
static netplay_pod_record podRecords[16];

void netplay_set_pod_end(int on) {
    podEnd = on;
    podCount = 0;
    podOver = 0;
}

int netplay_pod_results(netplay_pod_record *out, int max, int *level) {
    int k;
    *level = podLevel;
    if (!podOver)
        return 0;
    for (k = 0; k < podCount && k < max; k++)
        out[k] = podRecords[k];
    return k < podCount ? k : podCount;
}

/* A time trial's ghost: the one to show, and the run this machine records. */
static const g64_podghost *ghostShow;
static g64_podghost *ghostRun;
static int ghostTold;

void netplay_pod_ghost(const g64_podghost *show, int record) {
    ghostShow = show;
    ghostTold = 0;
    if (record && ghostRun == NULL)
        ghostRun = (g64_podghost *)malloc(sizeof *ghostRun);
    if (!record) {
        free(ghostRun);
        ghostRun = NULL;
    }
    if (ghostRun != NULL) {
        ghostRun->frames = 0;
        ghostRun->time = 0;
    }
}

/* Glod online (podpick.h): this machine's pick from its Glod save. It goes to the host once in each online game
   of the Glod pack, never in a Singleplayer session. */
static g64_podpick podPick;
static int podPickOn, podPickSent, podPickTold;

void netplay_set_pod_pick(int racer, const int grade[7], const int cond[7]) {
    int k;
    podPickOn = racer >= 0 && racer < G64_PODPICK_RACERS && grade && cond;
    if (!podPickOn)
        return;
    podPick.racer = (uint8_t)racer;
    for (k = 0; k < G64_PODPICK_PARTS; k++) {
        podPick.grade[k] = (uint8_t)(grade[k] < 1 ? 1 : grade[k] > G64_PODPICK_GRADES ? G64_PODPICK_GRADES : grade[k]);
        podPick.cond[k] = (uint8_t)(cond[k] < 0 ? 0 : cond[k] > 100 ? 100 : cond[k]);
    }
}

/* After each frame: the pick goes out once, and the host's answer is logged once. */
static void pod_pick_frame(void) {
    int r;
    if (!iclient || !active || singleMode || strcmp(netplay_pack_name(), "Glod") != 0)
        return;
    if (podPickOn && !podPickSent) {
        g64_iclient_podpick(iclient, &podPick);
        podPickSent = 1;
        plog_printf("g64coopdx: Glod: sent the pick of racer %d", podPick.racer);
    }
    r = g64_iclient_podpick_result(iclient);
    if (podPickSent && !podPickTold && r >= 0) {
        podPickTold = 1;
        plog_printf("g64coopdx: Glod: the host %s", r == G64_PODPICK_TAKEN ? "took the pick" : "gave the stock pick");
    }
}

const g64_podghost *netplay_pod_ghost_run(void) {
    return ghostRun != NULL && ghostRun->time > 0 ? ghostRun : NULL;
}

/* The run's pose at each frame of the race's clock. A frame without one (the pod waits to come back) keeps the pose
   before it. A frame run again after a rollback writes its pose again. */
static void ghost_record(void) {
    int me = netplay_me(), clock = G64PodRaceClock(), k;
    float pose[G64_PODGHOST_WORDS];
    netplay_pod_record r;
    if (ghostRun == NULL || me < 0 || clock < 1 || clock > G64_PODGHOST_FRAMES || ghostRun->time > 0)
        return;
    if (!G64PodPose(me, pose)) {
        if (ghostRun->frames == 0)
            return;
        memcpy(pose, ghostRun->pose[ghostRun->frames - 1], sizeof pose);
    }
    if (!g64_podghost_pose_ok(pose))
        return;
    while ((int)ghostRun->frames < clock - 1 && ghostRun->frames > 0) {
        memcpy(ghostRun->pose[ghostRun->frames], ghostRun->pose[ghostRun->frames - 1], sizeof pose);
        ghostRun->frames++;
    }
    if ((int)ghostRun->frames < clock - 1)
        return;
    memcpy(ghostRun->pose[clock - 1], pose, sizeof pose);
    if ((int)ghostRun->frames < clock)
        ghostRun->frames = (uint32_t)clock;
    for (k = 0; k < 16 && G64PodResult(k, &r); k++)
        if (r.kind == 1 && r.player == me && r.finished && r.clock >= 1 && (uint32_t)r.clock <= ghostRun->frames) {
            ghostRun->time = (uint32_t)r.clock;
            ghostRun->racer = r.racer;
        }
}

/* A watched race (podwatch.h): this machine's camera director. It runs after the view's state is saved: it reads
   the race and the level, and what it sets in the game (the pod that this machine's view shows) goes when the view's
   state is loaded back. A, B and Z pick the next pod, the next shot, and the director's own choices again. */
static g64_podwatch podWatch;
static int podWatchTold;
static uint16_t podWatchWas;

static int watch_sight(void *ctx, const float eye[3], const float at[3]) {
    (void)ctx;
    return G64PodSight(eye, at);
}

static int watch_point(void *ctx, int k, float out[4]) {
    (void)ctx;
    return G64PodRoadPoint(k, out);
}

static int podWatchCuts, podWatchCut;

int netplay_view_cut(void) {
    int cut = podWatchCut;
    podWatchCut = 0;
    return cut;
}

static int pod_watch_view(int me, uint16_t buttons, float eye[3], float look[3]) {
    static const g64_podwatch_world world = {watch_sight, watch_point, NULL};
    g64_podwatch_race race;
    g64_podwatch_view v;
    unsigned pressed = 0;
    uint16_t down;
    if (!G64PodWatching(me) || !G64PodWatchRace(&race)) {
        podWatchOn = 0;
        return 0;
    }
    if (!podWatchOn) {
        g64_podwatch_reset(&podWatch, (uint32_t)now_ms() | 1u);
        podWatchOn = 1;
        podWatchWas = buttons;
        if (!podWatchTold)
            plog_printf("g64coopdx: Glod: watching the race");
        podWatchTold = 1;
    }
    down = (uint16_t)(buttons & ~podWatchWas);
    podWatchWas = buttons;
    if (!netplay_pause_shown()) {
        pressed |= (down & 0x8000) ? G64_PODWATCH_NEXT_POD : 0;
        pressed |= (down & 0x4000) ? G64_PODWATCH_NEXT_SHOT : 0;
        pressed |= (down & 0x2000) ? G64_PODWATCH_AUTO : 0;
    }
    if (!g64_podwatch_frame(&podWatch, &race, &world, pressed, &v))
        return 0;
    /* A cut to another shot: the drawn frames don't blend it from the frame before. */
    if (podWatch.cuts != podWatchCuts)
        podWatchCut = 1;
    podWatchCuts = podWatch.cuts;
    G64PodWatchSet(v.focus, v.fov);
    podWatchFocus = v.focus;
    podWatchFov = v.fov;
    memcpy(eye, v.eye, sizeof v.eye);
    memcpy(look, v.look, sizeof v.look);
    return 1;
}

static void pod_results(void) {
    int k, n = 0;
    if (!G64PodRunning())
        return;
    podGame = 1;
    if (ghostShow != NULL && !ghostTold) {
        plog_printf("g64coopdx: a ghost of %u frames, %u to the finish", (unsigned)ghostShow->frames,
                    (unsigned)ghostShow->time);
        ghostTold = 1;
    }
    ghost_record();
    for (k = 0; k < 16 && G64PodResult(k, &podRecords[n]); k++)
        n++;
    podCount = n;
    podLevel = g64_iclient_level(iclient);
    /* A next race after this one (the option AUTO NEXT) starts without results. */
    podOver = G64PodOver() ? 1 : podEnd ? podOver : 0;
    if (podEnd && podOver && !pauseQuit) {
        plog_printf("g64coopdx: the race is over");
        podEnd = 0;
        pauseQuit = 1;
    }
}

int netplay_frame(uint16_t buttons, int8_t stickX, int8_t stickY, void *tasks, int max) {
    int prOwnPress = 0;
    rb_input in = {0};
    rb_engine_game *game;
    g64_session_state sessionState;
    if (!active)
        return -1;
    restore_view();
    if (iclient && (getenv("G64_TEST_INPUT") || getenv("G64_TEST_SHOTS")))
        test_input(&buttons, &stickX, &stickY);
    {
        /* For tests: G64_TEST_LEAVE=FRAME leaves the game at that frame, or once it has failed, as Leave does
           (tests/rom/menu.py). */
        const char *leave = getenv("G64_TEST_LEAVE");
        if (leave && (failed || g64_iclient_frame(iclient) >= (uint32_t)atoi(leave)))
            pauseQuit = 1;
    }
    if (failed) {
        if (!(buttons & 0x1000))
            failStartUp = 1;
        else if (failStartUp && !pauseQuit) {
            plog_printf("g64coopdx: Start leaves the game that ended");
            pauseQuit = 1;
        }
        return draw_failed(tasks, max);
    }
    flash_frame();
    pod_results();
    if (g64_iclient_game(iclient) && g64_iclient_game(iclient) == smoothGame)
        read_positions(smoothGame, before, haveBefore);
    else
        memset(haveBefore, 0, sizeof haveBefore);
    {
        /* For tests: G64_TEST_INVITE=FRAME presses the level editor's Invite at that frame (tests/rom/forge_window.py). */
        const char *invite = getenv("G64_TEST_INVITE");
        if (invite && inviteState == 0 && g64_iclient_frame(iclient) >= (uint32_t)atoi(invite))
            netplay_invite();
    }
    {
        /* For tests: G64_TEST_OPEN_CHEATS=FILE makes the host let everyone use cheats once the file exists
           (tests/rom/cheats_window.py). */
        static int opened;
        const char *path = getenv("G64_TEST_OPEN_CHEATS");
        FILE *f;
        if (path && !opened && me == 0 && cheatView.allowed && (f = fopen(path, "rb")) != NULL) {
            fclose(f);
            opened = 1;
            netplay_cheat_open(1);
            plog_printf("menu test: the host lets everyone use cheats");
        }
    }
    invite_poll();
    if (sock)
        net_relay_tick(sock, now_ms());
    send_ban();
    sessionState = g64_session_poll(session, now_ms(), on_game, NULL);
    watch_host();
    if (sessionState == G64_SESSION_FAILED) {
        fail_game(g64_session_error(session));
        return draw_failed(tasks, max);
    }
    /* On a joiner: the host took everyone back to the lobby. The game ends here, and the window goes back to the
       waiting room (netplay_lobby). A session that has started the next game already is caught by its number. */
    if (!chost && (sessionState != G64_SESSION_STARTED || g64_session_game(session) != gameNumber)) {
        if (!lobbyCame)
            plog_printf("g64coopdx: the host takes everyone back to the lobby");
        lobbyCame = 1;
        return 0;
    }
    if (pauseLobby)
        return 0;
    /* Practice's frame advance and slow motion: this window frame runs no game frame. The pause menu stops the game
       on its own, and takes no step from the gate. */
    practiceHeld = netplay_practice() && !game_stopped() && !g64_practice_gate_run(&practiceGate) &&
                   !(practiceGate.paused && pr_wait_runs());
    /* With frame advance on, a pause menu that closes in this window frame runs no frame: a step picked there waits
       for the gate in the next one, where the host's tick and the local step run together. */
    practiceMenuStop = netplay_practice() && game_stopped() && practiceGate.paused;
    /* The practice menu's Pause game in this menu: no frame runs while it is open, but for the ones that frame
       advance lets through (the menu's Frame step). */
    prHold = netplay_practice() && pr_menu_open && pr_set.menuPauses &&
             !(practiceGate.paused && !practiceHeld && !game_stopped());
    /* The relay's word of a ban, for a joiner whose kick message was lost. The relay's word isn't sealed, so it
       counts only once the host has also been silent for three seconds. */
    if (!chost && crelay[0] && net_relay_state(sock) < 0 && g64_session_host_silent(session, now_ms()) > 3000) {
        fail_game("the host removed you from the game");
        return draw_failed(tasks, max);
    }
    if (ihost) {
        int p;
        for (p = 1; p < players; p++) {
            /* A new player took this place: what the place's last player left ends first. */
            if (g64_session_epoch(session, p) != seenEpoch[p]) {
                seenEpoch[p] = g64_session_epoch(session, p);
                g64_ihost_drop(ihost, p);
                dropped[p] = 0;
                kickNoted[p] = 0;
                inNoted[p] = 0;
            }
            /* A player is in: their colors go to every game. Their program asks for a game by itself. */
            if (g64_session_present(session, p) && !inNoted[p]) {
                char note[64];
                uint32_t glove, ball;
                inNoted[p] = 1;
                g64_session_colors(session, p, &glove, &ball);
                g64_ihost_set_colors(ihost, p, glove, ball);
                snprintf(note, sizeof note, "%s joined the game",
                         netplay_display_name(p));
                chat_add(-1, note);
                plog_printf("g64coopdx: player %d joined the running game", p + 1);
            }
        }
        for (p = 1; p < players; p++)
            if (g64_session_gone(session, p) && !dropped[p]) {
                dropped[p] = 1;
                g64_ihost_drop(ihost, p);
                /* A place that only a hello took, with no sealed message after it, had no player. */
                if (!inNoted[p])
                    continue;
                plog_printf(kickNoted[p] ? "g64coopdx: player %d was removed; the game goes on without them"
                                         : "g64coopdx: player %d stopped answering; the game goes on without them",
                            p + 1);
                if (!kickNoted[p]) {
                    char note[64];
                    snprintf(note, sizeof note, "%s left the game",
                             netplay_display_name(p));
                    chat_add(-1, note);
                }
            }
        /* A player's new colors or models during the game (the profile message, or the host's own): every game gets
           them through a colors event at a frame. Colors that the games have already change nothing. */
        for (p = 0; p < players; p++)
            if (inNoted[p] || p == 0) {
                static uint32_t shown[G64_SESSION_MAX_PLAYERS][2];
                uint32_t glove, ball;
                g64_session_colors(session, p, &glove, &ball);
                g64_ihost_set_colors(ihost, p, glove, ball);
                if (p < G64_SESSION_MAX_PLAYERS && (shown[p][0] != glove || shown[p][1] != ball)) {
                    shown[p][0] = glove;
                    shown[p][1] = ball;
                    plog_printf("g64coopdx: player %d's colors and models are %08x %08x", p + 1, glove, ball);
                }
            }
        if (!game_stopped() && !practiceHeld && !prHold) {
            flush_local();
            g64_ihost_tick(ihost);
            flush_local();
            practice_after_tick();
        }
        /* Each player's level goes to the joiners with the list of players. It's for the list only. */
        for (p = 0; p < players; p++)
            g64_session_set_level(session, p, player_in(p) ? g64_ihost_level_of(ihost, p) : -1);
        /* The room stays on the list while it has free places. */
        announce_room(g64_session_joined(session) < players);
    } else {
        /* A joiner learns who comes and goes from the host's list of players. */
        unsigned now = 0;
        int p;
        for (p = 0; p < players; p++)
            now |= (unsigned)g64_session_present(session, p) << p;
        for (p = 1; p < players; p++)
            if (p != me && ((now ^ seenPresent) >> p) & 1) {
                char note[64];
                snprintf(note, sizeof note, "%s %s the game",
                         netplay_display_name(p),
                         (now >> p) & 1 ? "joined" : "left");
                chat_add(-1, note);
            }
        seenPresent = now;
    }
    {
        /* Another player who goes to another level: the chat says where, by the level names of g64pack levels. The
           host knows at once; a joiner learns it with the list of players. In a pod race's session it says nothing. */
        static int levelSeen[G64_SESSION_MAX_PLAYERS];
        static int levelsFor = -1;
        int p;
        if (levelsFor != levelGeneration) {
            levelsFor = levelGeneration;
            for (p = 0; p < G64_SESSION_MAX_PLAYERS; p++)
                levelSeen[p] = -1;
        }
        for (p = 0; p < players && p < G64_SESSION_MAX_PLAYERS; p++) {
            int level = p != me && player_in(p) ? netplay_player_level(p) : -1;
            if (level >= 0 && levelSeen[p] >= 0 && level != levelSeen[p] && !podGame) {
                char note[80];
                /* In Non-stop, level 8 is the super-wayroom: the chat gives it the wayroom's name (level 42). */
                snprintf(note, sizeof note, "%s went to %s", netplay_display_name(p),
                         g64_level_name(pack.nonstop && level == 8 ? 42 : level));
                chat_add(-1, note);
            }
            if (level >= 0 || p == me || !player_in(p))
                levelSeen[p] = level;
        }
    }
    {
        /* The host's switch Cheats for everyone: the chat says when it changes. Only the host can change it. A new
           level's game starts the watch again. */
        static int openSeen = -1, openFor = -1;
        int open = G64CheatOpen() != 0;
        if (openFor != levelGeneration) {
            openFor = levelGeneration;
            openSeen = open;
        }
        if (open != openSeen && netplay_cheats_offered()) {
            char note[80];
            snprintf(note, sizeof note, "%s: Cheats for everyone %s", netplay_display_name(0), open ? "on" : "off");
            chat_add(-1, note);
        }
        openSeen = open;
    }
    {
        /* The host's cheat notes: every player's chat says which player used which cheat, by the Cheats window's
           names (cheats.h, g64_cheat_note_text). */
        g64_cheat_note n;
        while (iclient && g64_iclient_take_note(iclient, &n) == 0) {
            char line[CHAT_TEXT];
            if (g64_cheat_note_text(line, sizeof line, &n, note_player, netplay_cheat_name, note_level) == 0) {
                chat_add(-1, line);
                plog_printf("g64coopdx: cheat note: %s", line);
            }
        }
    }
    {
        /* For tests: G64_TEST_KICK=FRAME makes the host remove player 2 at that frame. */
        static int kicked;
        const char *kick = kicked ? NULL : getenv("G64_TEST_KICK");
        if (kick && ihost && g64_iclient_frame(iclient) >= (uint32_t)atoi(kick)) {
            kicked = 1;
            netplay_kick(1);
        }
    }
    measure_corrections();
    memset(&in, 0, sizeof in);
    /* The menu's own button never comes from the controller. */
    buttons = (uint16_t)(buttons & ~ACTION_BUTTON);
    /* In the Forge's edit mode the glove gets no input. Start still opens this player's pause menu, and the menu
       reads the controller while it is open. */
    if (forge_before_step() && !pauseOpen) {
        buttons &= 0x1000;
        stickX = stickY = 0;
    }
    /* Practice's menu and quick actions (milestone 11): the four C buttons and the bindings, while the pause menu is
       closed. */
    if (netplay_practice() && !pauseOpen)
        pr_input_step(&buttons, &stickX, &stickY, &prOwnPress);
    else
        prOwnPress = 0;
    /* The buttons that the pause menu takes are no new presses for the practice menu once it closes: the A that picks
       Practice would pick a row there too. */
    if (netplay_practice() && pauseOpen) {
        pr_in.held = buttons;
        pr_in.held2 = prPad2;
        pr_input_hide_held(&pr_in);
    }
    pause_frame(buttons, stickX, stickY);
    duck_sound();
    {
        /* A test: G64_TEST_PAUSE_HOLD=N closes the menu of a stopped game after N window frames, with no input: the
           test's inputs go by game frames, which don't run then (tests/rom/pause_window.py). */
        static int held;
        const char *hold = getenv("G64_TEST_PAUSE_HOLD");
        held = game_stopped() && pauseRamp == RAMP_OPEN ? held + 1 : 0;
        if (hold && held > atoi(hold)) {
            plog_printf("menu test: the stopped game waited %d frames at frame %u", held - 1,
                        (unsigned)g64_iclient_frame(iclient));
            held = 0;
            netplay_pause_toggle();
        }
    }
    heldBack &= buttons;
    /* A choice ends with the game it was made in: "Back to the hub" must not act again in the hub it led to. */
    if (actionFrames > 0 && (g64_iclient_moving(iclient) || g64_iclient_instance(iclient) != actionInstance))
        actionFrames = 0;
    /* A choice made from the Esc menu while a stopped game's pause menu is open waits for the game to go on. */
    if (actionFrames > 0 && !game_stopped()) {
        actionFrames--;
        in.buttons = ACTION_BUTTON;
        in.x = (int8_t)action;
        in.y = (int8_t)actionArg;
    } else if (!pauseOpen) {
        /* Start opens the menu; the game never sees it. */
        in.buttons = (uint16_t)(buttons & ~0x1000 & ~heldBack);
        in.x = stickX;
        in.y = stickY;
        /* The free camera turns the stick by its angle, and takes C-left and C-right (freecam.h). In first person
           the stick works from the view's heading instead (firstperson.h). */
        if (firstPerson.active) {
            g64_fp_input(&firstPerson, &in.buttons, &in.x, &in.y);
            /* A script that asked for the view's direction gets it with the input. */
            in.look_yaw = lookYaw;
            in.look_pitch = lookPitch;
        } else if (!prFree.active)
            g64_freecam_input(&freecam, &in.buttons, &in.x, &in.y);
        /* Practice's moon jump: controller 2's L, as a mark the game takes out (weemitt's g64practice.h). */
        if (netplay_practice() && pr_state.moonJump && (prPad2 & PR_L) && !pr_menu_open)
            in.buttons |= G64_PRACTICE_PAD2_L;
    }
    if (forgeWant && actionFrames == 0) {
        in.buttons = 0;
        in.x = in.y = 0;
    }
    /* The host decides who is present; the core fills it in. */
    in.present = 1;
    /* Singleplayer's sessions stop while the pause menu is open, as the game's own pause does: no frame runs, and
       the host's game waits with the local one. Nothing else can reach such a session. */
    if (!game_stopped() && !practiceHeld && !practiceMenuStop && !prHold) {
        /* The practice menu's recording takes the input, or plays it back. */
        if (netplay_practice())
            pr_record_step(&in, prOwnPress);
        /* The bots' own games run first: the picture comes from this player's game. The game makes a bot's
           controller (weemitt's g64bots.c), so each sends an empty one. */
        {
            rb_input none;
            int p;
            memset(&none, 0, sizeof none);
            none.present = 1;
            for (p = 1; p < G64_SESSION_MAX_PLAYERS; p++)
                if (botClient[p])
                    g64_iclient_step(botClient[p], none);
        }
        g64_iclient_step(iclient, in);
        practiceStepped++;
        if (prWait.frames > 0 && !g64_iclient_moving(iclient))
            prWait.frames--;
    }
    if (g64_iclient_moving(iclient)) {
        snprintf(status, sizeof status, "g64coopdx - player %d of %d - going to level %d...", me + 1, players,
                 g64_iclient_level(iclient));
    } else {
        snprintf(status, sizeof status, "g64coopdx - player %d of %d - level %d - %u frames ahead - %u desyncs",
                 me + 1, players, g64_iclient_level(iclient),
                 g64_iclient_frame(iclient) - g64_iclient_confirmed(iclient), g64_iclient_desyncs(iclient));
    }
    if (g64_iclient_frame(iclient) % 100 == 0 && g64_iclient_frame(iclient) != lastPrinted) {
        lastPrinted = g64_iclient_frame(iclient);
        char line[256];
        int n = snprintf(line, sizeof line, "g64coopdx: level %d, frame %u, %u confirmed, %llu frames run again, %u desyncs",
                         g64_iclient_level(iclient), g64_iclient_frame(iclient), g64_iclient_confirmed(iclient),
                         (unsigned long long)g64_iclient_rollback_frames(iclient), g64_iclient_desyncs(iclient));
        if (n > 0 && (size_t)n < sizeof line)
            n += snprintf(line + n, sizeof line - (size_t)n, ", corrections moved others by %.0f", (double)corrected);
        corrected = 0;
        if (ihost && n > 0 && (size_t)n < sizeof line)
            snprintf(line + n, sizeof line - (size_t)n, ", %d instances, %u hash checks, %u mismatches",
                     g64_ihost_instances(ihost), g64_ihost_hash_matches(ihost), g64_ihost_hash_mismatches(ihost));
        plog_printf("%s", line);
    }
    /* While the player moves to another level, nothing is drawn. */
    game = g64_iclient_game(iclient);
    if (!game) {
        memset(tagHave, 0, sizeof tagHave);
        ballTextCount = 0;
        memset(ballText, 0, sizeof ballText);
        soundMoved = 1;
        if (sound) {
            crowd_frame(0);
            pod_sound_frame(0, 0);
        }
        tipLines = 0;
        holdsBall = 0;
        hoopsOn = 0;
        zoomUsable = 0;
        forgeEditDrawn = 0;
        return 0;
    }
    /* The engine may hold another game (the host's instances): the local game's newest frame goes back in, and is
       drawn with this player swapped into the globals. */
    rb_engine_game_enter(game);
    holdsBall = G64PlayerHoldsBall(me) != 0;
    hoopsOn = G64HoopsRunning() != 0;
    /* The pause menu's rows that the pack's script hid (game.pause_row, weemitt's g64rules.h) or that do nothing now. */
    {
        unsigned hid = G64RulesPauseHidden();
        pauseHidden = ((hid & 1u) ? 1u << G64_PAUSE_ROW_CHECKPOINT : 0) | ((hid & 2u) ? 1u << G64_PAUSE_ROW_HUB : 0);
        /* A basketball match and a pod race move their players themselves, and a glove that the Forge parked stays where
           it is. */
        if (hoopsOn || G64PodRunning() || G64ForgeParked(me))
            pauseHidden |= 1u << G64_PAUSE_ROW_CHECKPOINT;
        /* A pod race has no hub. */
        if (G64PodRunning())
            pauseHidden |= 1u << G64_PAUSE_ROW_HUB;
    }
    for (int i = 0; i < G64C_COUNT; i++)
        customShown[i] = (short)G64CustomGet(i);
    /* The game removes a player one frame after their exit. In Non-stop every player moves with the first one through
       an exit (bring_along in instances.c): any player's exit starts the flash. With EACH PLAYER FINISHES only this
       player's own exit does. */
    if (nonstopFlash) {
        unsigned inLevel = 0, through = 0;
        for (int p = 0; p < G64_SESSION_MAX_PLAYERS && p < 32; p++) {
            if (G64PlayerInLevel(p))
                inLevel |= 1u << p;
            if (G64PlayerThroughExit(p))
                through |= 1u << p;
        }
        flashGone = g64_nonstop_flash_gone(G64LuaSessionValue(G64_NONSTOP_ALONE_KEY) == 2, me, inLevel, through);
    } else {
        flashGone = 0;
    }
    /* A pack's script keeps the players together, but not in Non-stop with EACH PLAYER FINISHES. */
    exitMovesAll = scriptNameCount > 0 && !(nonstopFlash && G64LuaSessionValue(G64_NONSTOP_ALONE_KEY) == 2);
    zoomUsable = G64PlayerCameraZoom(me, &zoomStep, zoomOrder) != 0;
    if (netplay_practice())
        practice_read(&in);
    read_cheats();
    asked_cheats();
    read_scale();
    pod_pick_frame();
    if (netplay_practice()) {
        practice_view();
        pr_record_check();
        pr_wait_check();
        pr_level_frame();
        pr_test_log();
    }
    /* The gates this player may go back to, for the pause menu's Checkpoint. Reading them changes nothing. */
    cpCount = G64PlayerGates(me, cpGates, CP_GATES, &cpCurrent);
    engine_save(engine, viewState);
    viewPending = 1;
    if (view_hash_wanted(g64_iclient_frame(iclient))) {
        viewHashFrame = (int)g64_iclient_frame(iclient);
        printf("g64coopdx: view hash before frame %d: %08x\n", viewHashFrame, port_hash_ram());
        fflush(stdout);
        G64FontDropped(1);
    }
    read_tip();
    /* The sound of the local game's newest frame, before this player is swapped into the globals. A new game (after a
       move) starts the reader afresh. */
    if (sound) {
        if (soundMoved || g64_iclient_instance(iclient) != soundInstance) {
            g64_sound_reset(sound);
            soundInstance = g64_iclient_instance(iclient);
            soundMoved = 0;
            memset(&crowdRead, 0, sizeof crowdRead);
        }
        /* In the Forge's edit mode the player hears from the edit camera: the game's camera is far above the level. */
        if (forgeWant && forgeCamSet) {
            float eye[3], look[3];
            g64_editcam_view(&forgeCam, eye, look);
            g64_sound_set_listener(sound, eye, atan2f(look[0] - eye[0], look[2] - eye[2]));
        } else {
            g64_sound_set_listener(sound, NULL, 0.0f);
        }
        g64_sound_update(sound, me);
        crowd_frame(1);
        pod_sound_frame(1, me);
        soundout_tick();
    }
    {
        /* The shifts go by player number, so they come before the swap, which moves this player into the globals. */
        int p, k;
        for (p = 0; p < players && p < G64_SESSION_MAX_PLAYERS; p++) {
            if (p == me)
                continue;
            G64NudgePlayer(p, offset[p][0], offset[p][1], offset[p][2]);
            for (k = 0; k < 3; k++) {
                offset[p][k] *= SMOOTH_KEEP;
                if (offset[p][k] > -0.05f && offset[p][k] < 0.05f)
                    offset[p][k] = 0;
            }
        }
    }
    /* The other gloves' places as they're drawn, for the name tags over the picture. Reading them changes nothing. */
    {
        int p;
        for (p = 0; p < G64_SESSION_MAX_PLAYERS; p++)
            tagHave[p] = p < players && p != me && !G64HideNameHidden(p) &&
                         G64PlayerPosition(p, &tagPos[p][0], &tagPos[p][1], &tagPos[p][2]);
        hideNames = G64HideNamesHidden();
        /* The texts that a level pack's script shows over the balls, this player's own too. The hide-and-seek
           modes' hidden names don't hide them: the script chose to show them. */
        ballTextCount = 0;
        for (p = 0; p < G64_SESSION_MAX_PLAYERS; p++) {
            const char *t = p < players ? G64LuaBallText(p) : "";
            ballText[p][0] = 0;
            if (t[0] != 0 && G64BallPosition(p, &ballTextPos[p][0], &ballTextPos[p][1], &ballTextPos[p][2])) {
                snprintf(ballText[p], sizeof ballText[p], "%s", t);
                ballTextCount++;
            }
        }
    }
    {
        /* A portal to another world was shut for this player: they are told why, at most every five seconds. */
        static const char *const worlds[] = {"", "Atlantis", "Carnival", "Pirates", "Prehistoric", "Fortress of Fear",
                                             "Out of This World"};
        static uint32_t told;
        int w = G64PortalShut(me);
        if (w >= 1 && w <= 6 && (told == 0 || now_ms() - told > 5000)) {
            char note[120];
            told = now_ms() ? now_ms() : 1;
            snprintf(note, sizeof note, "That way is shut: players are in %s. It opens when everyone is in the hub.",
                     worlds[w]);
            chat_add(-1, note);
        }
    }
    {
        /* The level this player is in can't be played (a level pack's level names something the game doesn't
           have): they are told once, and the game sends them back to the hub. */
        static uint32_t told;
        /* Back to the hub can't help when the hub itself is the level that can't be loaded: the game ends here. */
        if (G64LevelUnplayable() && g64_iclient_level(iclient) <= HUB_LAST) {
            fail_game("This level couldn't be loaded.");
            return draw_failed(tasks, max);
        }
        if (G64LevelUnplayable() && (told == 0 || now_ms() - told > 5000)) {
            told = now_ms() ? now_ms() : 1;
            chat_add(-1, "This level couldn't be loaded. You go back to the hub.");
        }
    }
    {
        /* A level pack's script stopped in this game: the log's line goes to the chat too, once. Each game counts
           its own stops from 0. */
        static unsigned stopsSeen;
        static int stopsInstance = -1;
        unsigned stops = G64LuaStops();
        if (g64_iclient_instance(iclient) != stopsInstance) {
            stopsInstance = g64_iclient_instance(iclient);
            stopsSeen = 0;
        }
        if (stops > stopsSeen) {
            stopsSeen = stops;
            chat_add(-1, stop_line(G64LuaStopLine()));
        }
    }
    /* The line of text that a level pack's script shows to this player, if any (weemitt's g64lua.c). It is read from
       the game that is about to be drawn, so it follows rollbacks. */
    snprintf(scriptLine, sizeof scriptLine, "%s", G64LuaShown(me));
    scriptHudCount = G64LuaHud(me, scriptHud, G64_HUD_MAX);
    for (int i = 0; i < scriptHudCount; i++) {
        /* {N} stands for player N's name here too. */
        char line[sizeof scriptHud[0].text];
        if ((scriptHud[i].kind != 1 && scriptHud[i].kind != 3) || strchr(scriptHud[i].text, '{') == NULL)
            continue;
        g64_names_text(scriptHud[i].text, line, sizeof line, netplay_display_name, G64_SESSION_MAX_PLAYERS);
        memcpy(scriptHud[i].text, line, sizeof line);
    }
    static char boardText[8][64];
    const char *boardLines[8];
    int boardCount = 0;
    {
        /* A hide-and-seek mode's black screen, and its score board, where {N} stands for player N's name. Both come
           before the other text: the text goes over the black screen. */
        int line;
        hud_view();
        G64HideView(me);
        for (line = 0; line < 8; line++) {
            g64_names_text(G64HideBoardLine(line), boardText[line], sizeof boardText[line], netplay_display_name,
                           G64_SESSION_MAX_PLAYERS);
            boardLines[line] = boardText[line];
            if (boardText[line][0])
                boardCount = line + 1;
        }
        if (boardCount > 0 && !pack.nonstop)
            G64HideBoardView(boardLines, boardCount);
    }
    /* Non-stop's medal ceremony at the run's end, in the game's pane: it waits behind the pause menu's, which is the
       same pane. */
    if (pack.nonstop && !pauseOpen && pauseRamp == 0) {
        const char *names[16];
        int p;
        for (p = 0; p < 16; p++)
            names[p] = p < G64_SESSION_MAX_PLAYERS ? netplay_display_name(p) : "";
        G64NonStopView(names);
    }
    /* This program's own text goes into the picture in the game's style: the chat's newest lines, each for a few
       seconds, the script's line, and the pause menu over them. */
    {
        const char *lines[6];
        int n = 0, i;
        for (i = chatCount - 1; i >= 0 && n < 6 && now_ms() - chatTimes[i] <= 8000u; i--)
            n++;
        for (i = 0; i < n; i++)
            lines[i] = chatLines[chatCount - n + i];
        /* A chat line starts left of the game's own pane and would go on across its rows, and a list of settings fills
           the game's text buffer: the chat's lines wait until the pane goes. They are still in the Chat window and the
           log. The other styles have room for them beside their pane. */
        if (n > 0 && !(netplay_pause_shown() && pane_style() == G64_PAUSE_GLOVER))
            G64ChatView(lines, n);
        /* The game drops the texts that were made first when its buffer for them is full: Non-stop's timer and boards
           come after the chat's lines. */
        if (boardCount > 0 && pack.nonstop)
            G64HideBoardView(boardLines, boardCount);
        /* The pause menu covers the middle of the picture, also while it fades in and out: the script's line waits
           behind it. Both use the same pane of the game's. The question before Leave is a list with its title, as
           Level select and Settings are. */
        if (pauseOpen) {
            pane_t p;
            pane_fill(&p);
            pane_draw(&p, pauseRamp >= 1 && pauseRamp <= RAMP_OPEN ? pauseRamp : RAMP_OPEN);
        } else if (pauseRamp > RAMP_CLOSE) {
            pane_draw(&pauseShown, pauseRamp);
        } else if (pauseRamp == 0) {
            /* The script's boxes and texts, then its line over them. */
            if (scriptHudCount > 0)
                G64HudView(scriptHud, scriptHudCount);
            if (scriptLine[0] != 0)
                G64LineView(scriptLine, tipLines > 0 ? 22 : 50); /* above an open tip's box */
        }
    }
    /* The tip that this player reads, in the game's own box. None in the Forge's edit mode. While the pause menu's
       pane shows, the tip waits behind it: both use the same pane of the game's. */
    if ((!forgeWant || forgeWaitEnter) && !netplay_pause_shown())
        G64TipView(me);
    if (pack.nonstop)
        G64NonStopCounts();
    /* In the Carnival bonus level the cannon points where this player aims. */
    G64CannonView(me);
    /* Glod's HUD shows this player's pod (weemitt's g64pod.c), and a time trial's ghost is drawn at the race's clock. */
    G64PodHudView(me);
    G64PaneOver(!netplay_pause_shown() ? 0 : game_stopped() && pane_style() == G64_PAUSE_GLOVER ? 2 : 1);
    podMirror = G64PodMirror();
    /* An extra game mode's mirrored view (weemitt's g64chaos.c). Not in VR. */
    if (G64ChaosMirror() && !vrOn)
        podMirror = 1;
    {
        int clock = G64PodRaceClock();
        if (ghostShow != NULL && ghostShow->frames > 0 && clock >= 0) {
            uint32_t at = clock < 1 ? 0 : (uint32_t)clock - 1;
            G64PodGhostView(ghostShow->pose[at < ghostShow->frames ? at : ghostShow->frames - 1], ghostShow->racer);
        } else {
            G64PodGhostView(NULL, 0);
        }
    }
    /* A watcher of a hide-and-seek mode sees another player's view (weemitt's g64hide.c). */
    G64SwapPlayer(G64HideWatching(me) >= 0 ? G64HideWatching(me) : me);
    {
        /* The free camera stands in for this player's camera in the picture only: the state is loaded again after
           the view. */
        float game[3], target[3], at[3];
        int allowed = G64ViewCamera(game, target);
        int fpMode = !forgeWant && !G64ForgeParked(me) ? G64FirstPerson() : 0;
        float podEye[3], podLook[3];
        lookYaw = lookPitch = 0;
        vrBuilt = g64_vr_quat_identity();
        /* Glod's chase camera behind this player's pod (weemitt's g64pod.c). */
        if (!forgeWant && (G64PodView(me, podEye, podLook) || pod_watch_view(me, buttons, podEye, podLook))) {
            static const float up[3] = {0.0f, 1.0f, 0.0f};
            G64SetFirstPersonView(podEye, podLook, up);
            G64PodLens(me);
            fpMode = 0;
            goto viewDone;
        }
        if (vrOn && !forgeWant && !G64ForgeParked(me)) {
            /* VR always shows this player's view in first person, Steady: it never rolls or tips with the glove. The
               view looks where the head looks now. */
            fpMode = G64_FP_STEADY;
            firstPerson.stepSeconds = (float)port_game_retraces() / 60.0f;
            g64_vr_yaw_pitch(vrHead.orientation, &firstPerson.headYaw, &firstPerson.headPitch);
            if (firstPerson.headPitch > G64_FP_VR_PITCH_MAX)
                firstPerson.headPitch = G64_FP_VR_PITCH_MAX;
            if (firstPerson.headPitch < -G64_FP_VR_PITCH_MAX)
                firstPerson.headPitch = -G64_FP_VR_PITCH_MAX;
        }
        {
            /* Practice's free camera (milestone 12), flown with controller 2. */
            float eye[3], look[3];
            if (!forgeWant && !vrOn && pr_free_view(game, target, eye, look)) {
                /* The glove stays drawn: the free camera looks at it from outside. */
                G64SetViewCameraAt(eye, look);
                goto viewDone;
            }
        }
        if (fpMode) {
            /* A game mode's first-person view stands in for the free camera (firstperson.h). */
            g64_fp_glove glove;
            float eye[3], look[3], up[3];
            memset(&glove, 0, sizeof glove);
            memcpy(glove.game, game, sizeof game);
            memcpy(glove.target, target, sizeof target);
            allowed = G64FirstPersonGlove(glove.pos, &glove.standY, &glove.facing, &glove.onBall, &glove.reversed);
            if (!G64FirstPersonPose(glove.pose))
                glove.pose[3][3] = 0.0f;
            /* The free camera's turn of the stick stops while first person holds the view. */
            g64_freecam_view(&freecam, game, target, 0, g64_iclient_instance(iclient), at);
            if (g64_fp_view(&firstPerson, fpMode, allowed, g64_iclient_instance(iclient), g64_iclient_frame(iclient),
                            &glove, eye, look, up)) {
                {
                    /* A player that the computer plays looks where the script aims it (game.aim). */
                    unsigned short yaw, pitch;
                    if (!vrOn && G64BotAimed(me, &yaw, &pitch)) {
                        g64_fp_look_at(eye, yaw, pitch, look);
                        up[0] = up[2] = 0.0f;
                        up[1] = 1.0f;
                    }
                }
                G64SetFirstPersonView(eye, look, up);
                if (G64LookWanted())
                    g64_fp_look_code(eye, look, &lookYaw, &lookPitch);
                /* A wider view than the game's (G64_FP_FOV). It never narrows a view the game made wider (a cheat's
                   wide view). In VR the eyes' own view stands below. */
                if (!vrOn) {
                    int own = G64SetVRView(G64_FP_FOV);
                    if (own > G64_FP_FOV)
                        G64SetVRView(own);
                }
                if (vrOn)
                    vrBuilt = g64_vr_quat_yaw_pitch(firstPerson.headYaw, firstPerson.headPitch);
            }
        } else {
            firstPerson.active = 0;
            firstPerson.mode = 0;
            if (!forgeWant && !G64ForgeParked(me) &&
                g64_freecam_view(&freecam, game, target, allowed, g64_iclient_instance(iclient), at))
                G64SetViewCamera(at);
        }
    viewDone:;
    }
    /* An extra game mode's view effect (weemitt's g64camera.c, G64ChaosView): a turned, moved or tinted view, on the
       view's copy of the state. Not in VR, and not in the Forge's edit mode. */
    if (!vrOn && !forgeWant && !G64ForgeParked(me))
        G64ChaosView();
    /* A hider who looks like a prop that has risen sees it: the view rises with it (weemitt's g64hide.c). */
    if (!forgeWant)
        G64HideRaiseView(G64HideWatching(me) >= 0 ? G64HideWatching(me) : me);
    /* The Forge's edit mode: its camera, its pick and its drag, on the view's copy of the state. */
    forge_view();
    /* VR: the view covers both eyes. Where the game's camera stayed (a scene, the look-around mode), vrBuilt is the
       identity: the eyes then turn with the whole head from the game's camera. */
    if (vrOn) {
        vrGameFov = (float)G64SetVRView(g64_vr_cover_fov(vrEyes));
        float perRad = vrSkyPerRad, period = vrSkyPeriod;
        G64VRSky(&vrSkyPerRad, &vrSkyPeriod);
        if (perRad != vrSkyPerRad || period != vrSkyPeriod)
            plog_printf("g64coopdx: vr: sky: %s (%.1f pixels a radian, %.0f pixels wide)",
                        vrSkyPerRad > 0.0f ? "a backdrop round the head" : "no wrapping backdrop", vrSkyPerRad,
                        vrSkyPeriod);
    }
    flyover_view();
    /* Non-stop's doors in the super-wayroom: each near door's level name over it, on this machine only. They lie
       where the view's camera sees the doors. Not in VR, whose eyes don't see the game's camera. */
    if (pack.nonstop && !pauseOpen && pauseRamp == 0 && !vrOn) {
        const char *levels[G64_PACK_LEVELS];
        int l;
        for (l = 0; l < G64_PACK_LEVELS; l++)
            levels[l] = g64_level_name(l);
        G64NonStopDoorView(levels, G64_PACK_LEVELS);
    }
    pr_view_set();
    int count = port_game_draw_view(tasks, max);
    pr_view_told();
    return count;
}

const char *netplay_status(void) { return status; }

/* The end of a game. Everything netplay_begin made goes: the instances, the states, the pack's ROM, the sound reader
   and the checks' copies. The engine reads the player's own ROM again. The choices that come from the player (name,
   colors, input delay, the host's options, the pack) stay. With lobby, the session stays as it is (netplay_lobby):
   its players, its pack, its chat and the level editor's or singleplayer's mode, which a lobby never has. */
static void game_end(int lobby) {
    int i;
    podPickSent = podPickTold = podMirror = podGame = 0;
    rb_engine_release();
    if (iclient) {
        g64_iclient_free(iclient);
        iclient = NULL;
    }
    for (i = 0; i < G64_SESSION_MAX_PLAYERS; i++)
        if (botClient[i]) {
            g64_iclient_free(botClient[i]);
            botClient[i] = NULL;
        }
    botMask = 0;
    if (ihost) {
        /* The progress of a save file's session goes back into the file, also when no exit wrote it yet. */
        single_write_back(g64_ihost_progress(ihost));
        g64_ihost_free(ihost);
        ihost = NULL;
    }
    rb_engine_release();
    if (engine && baseRom)
        engine_set_rom(engine, baseRom, (unsigned long)baseRomSize);
    free(packRom);
    packRom = NULL;
    /* The flyovers' states come from boot. */
    flyover_end();
    free(boot);
    boot = NULL;
    free(viewState);
    viewState = NULL;
    viewPending = 0;
    /* Practice's random number rule lives in the game's data, which solo and STUDIO use next: it ends here. */
    G64PracticeRngStart(G64_RNG_NORMAL, 0);
    free(ramCopy);
    ramCopy = NULL;
    for (i = 0; i < CHECK_KEEP; i++) {
        free(kept[i].state);
        memset(&kept[i], 0, sizeof kept[i]);
    }
    reports = 0;
    if (sound) {
        g64_sound_free(sound);
        sound = NULL;
    }
    soundout_stop_all();
    memset(&crowdRead, 0, sizeof crowdRead);
    soundInstance = -1;
    soundMoved = 0;
    soundVolumes[0] = soundVolumes[1] = soundVolumes[2] = -1;
    g64_instances_pack(-1, 0, 0);
    g64_instances_boss_free(-1, 0, 0);
    g64_instances_nonstop(0);
    soundout_crossfade(0);
    nonstopFlash = flashAlpha = flashGone = 0;
    flashLevel = -2;
    g64_instances_pack_script(0, 0);
    g64_instances_pack_models(0, 0, 0, 0);
    g64_instances_any_ball(0);
    g64_instances_one_world(0);
    g64_instances_single(0);
    g64_instances_bots(0);
    g64_instances_custom(NULL);
    /* The game's statics outlive the session: solo after it plays with the defaults. */
    G64CustomSet(NULL);
    practice_start();
    g64_instances_canvas(0, 0);
    g64_instances_start_progress(NULL);
    if (!lobby) {
        singleMode = singleBare = 0;
        singleSlot = -1;
        session_pack_end();
        editorFlags = localOnly = inviteState = sessionPack = 0;
        inviteRelay[0] = 0;
    }
    forge_reset();
    forgeInstance = -1;
    g64_fp_reset(&firstPerson);
    failed = 0;
    status[0] = 0;
    if (!lobby)
        me = players = 0;
    lastPrinted = 0;
    memset(dropped, 0, sizeof dropped);
    memset(seenEpoch, 0, sizeof seenEpoch);
    memset(inNoted, 0, sizeof inNoted);
    memset(kickNoted, 0, sizeof kickNoted);
    seenPresent = 0;
    localCount = 0;
    if (!lobby)
        chatCount = 0;
    scriptLine[0] = 0;
    pauseOpen = pauseSelection = pauseQuit = actionFrames = action = actionArg = 0;
    pauseRamp = 0;
    lists_close();
    exitMovesAll = 0;
    cpCount = 0;
    cpCurrent = -1;
    setOpen = setSection = setSelection = 0;
    leaveAsk = leaveSelection = askRow = 0;
    pauseLobby = lobbyCame = 0;
    levelsOpen = levelsSelection = 0;
    actionInstance = -1;
    lastButtons = heldBack = 0;
    lastStickY = lastStickX = 0;
    moveHeld = 0;
    tipLines = tipMore = 0;
    holdsBall = 0;
    zoomUsable = 0;
    memset(tagHave, 0, sizeof tagHave);
    ballTextCount = 0;
    memset(ballText, 0, sizeof ballText);
    memset(before, 0, sizeof before);
    memset(offset, 0, sizeof offset);
    memset(haveBefore, 0, sizeof haveBefore);
    corrected = 0;
    smoothGame = NULL;
    memset(&cheatView, 0, sizeof cheatView);
    scaleShown[0] = scaleShown[1] = scaleShown[2] = G64_SCALE_ONE;
    memset(scaleAsked, 0, sizeof scaleAsked);
    startLevel = -1;
    startAlone = 0;
    testHashDone = 0;
    levelGeneration++;
    engine = NULL;
}

/* The end of an online game, back to the start screen: the game and the session. */
void netplay_end(void) {
    netplay_cancel();
    game_end(0);
}

/* Back to the lobby: the game ends, and the session goes back to its waiting room with the same players. The host
   tells everyone (g64_session_lobby). netplay_poll then waits for the next start, as before the first one. */
void netplay_lobby(void) {
    if (!session || cstate != C_STARTED)
        return;
    if (chost && g64_session_lobby(session) && ihost) {
        /* The custom options as the host left them in the game: the next start takes them. */
        short now[G64C_COUNT];
        g64_ihost_custom(ihost, now);
        g64_session_set_custom(session, now);
    }
    game_end(1);
    cstate = C_SESSION;
    active = 0;
    announced = 0;
    cstart = now_ms();
    inLobby = lobbySession = 1;
    cstatus[0] = 0;
    plog_printf("g64coopdx: back to the lobby: the session waits for the next start");
}
