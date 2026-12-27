/* The extra game-mode packs Hide and Seek, Prop Hunt and Tag (packs-extra/hide-and-seek, packs-extra/prop-hunt,
 * packs-extra/tag) with the real game, with the ROM.
 *
 * A host and three players run in one process over a simulated network that delays and loses messages, as in
 * mods.c and cheats.c. A fourth player joins later. Each pack is a script alone, played in Atlantis 1. The test adds
 * lines to the end of the pack's script: they keep the times' defaults in global variables, shorten the times,
 * copy the script's state into global variables that the test reads, and move gloves where a rule must act. Every
 * machine runs the same lines. Every player's stick pushes all the time, so a glove that isn't held moves.
 *   - Hide and Seek: the first seeker comes from the session's seed, then the next by number. During the hiding time
 *     the seeker's glove stays still (also when the seeker is the player in the game's globals), the seeker's screen
 *     is black and the names are hidden, on every machine. A hider moved onto a seeker is found and seeks. A round
 *     where all are found ends early; a round without finds ends when its time runs out; the next round starts. The
 *     late joiner hides.
 *   - Hide and Seek, "classic": a found hider watches the seeker who found them, and stays still.
 *   - Hide and Seek with one player: a line asks for 2 players, and no round starts.
 *   - Prop Hunt: the level has props; every hider looks like one; a prop's A and B don't reach the game, but A raises
 *     the prop and its D-pad does reach the game; with Z held the game gets no stick from it; L sets a hider, whose
 *     glove then stays still; a find; the next round.
 *   - A glove that looks like an object from its level's first frames walks, and its camera's point follows it: in
 *     Atlantis 1, and in a boss arena without its boss, where the level's opening still holds the glove's control.
 *     From the script's frame 200 in Atlantis 1, player 1 falls into a pit when it turns into an object: it comes
 *     back at its checkpoint and walks.
 *   - Tag: a touch passes "it"; the player who passed it can't get it back for 2 seconds, and can after; the ball of
 *     the player who is it comes to their glove; the round ends with the longest time as the loser; the next round
 *     starts with the next player.
 *   - In a mod the players stay together: a player sent to a level takes the others along, and a late joiner joins
 *     them there.
 *   - A pack with bosses=off (Prop Hunt's): every boss arena of bossfree.h, from the start level and through the level
 *     select, with three players and a late joiner, has no boss enemy and plays no cameo. Without it, the arena has
 *     its boss and its scene.
 *   - Every level a player can be in has the 5 basic props.
 *   - No machine is told of a desync, and every hash check of the host matches.
 *
 * Usage: hide ROM. Without a ROM file it prints that it was skipped and exits with 0. make hide runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/bossfree.h"
#include "../../src/client/cheats.h"
#include "../../src/client/instances.h"
#include "../../src/client/pack.h"
#include "../../weemitt/src/port/soundtable.h"

int G64Level(void);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64LuaShown(int player);
unsigned int G64HideHash(void);
int G64HidePropPosition(int player, float *x, float *y, float *z);
extern unsigned short g64Buttons[16];
extern signed char g64StickX[16], g64StickY[16];
int G64HideIsBlind(int player);
int G64HideNamesHidden(void);
int G64HideWatching(int player);
int G64HidePropName(int k, char *out, int size);
const char *G64HideBoardLine(int line);
int G64FontDraws(char c, int font);

enum { ATLANTIS1 = 10 };

#define PLAYERS 4
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define SEED 0x5EED1234u

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 97531;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static int ids[PLAYERS];
static int failed, settlePresses, aPresses, bHeld, lookPlayer = -1;
/* The level every game starts in, and whether the boss arenas are without their bosses (a pack with bosses=off). */
static int startLevel = ATLANTIS1, bossesOff;

static uint32_t rnd(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void queue(int from, int to, const uint8_t *data, size_t len) {
    packet *p;
    if ((int)(rnd() % 1000) < LOSS || count >= MAX_PACKETS || len > sizeof p->data)
        return;
    p = &packets[count++];
    p->at = now + LATENCY;
    p->to = to;
    p->from = from;
    p->len = len;
    memcpy(p->data, data, len);
}

static void host_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user;
    queue(-1, to, data, len);
}

static void player_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)to;
    queue(*(int *)user, -1, data, len);
}

static void deliver(void) {
    int i, kept = 0;
    for (i = 0; i < count; i++) {
        packet *p = &packets[i];
        if (p->at > now) {
            packets[kept++] = *p;
            continue;
        }
        if (p->to < 0)
            g64_ihost_receive(host, p->from, p->data, p->len);
        else if (player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* Every player walks in a square that changes every 40 frames. With settlePresses set, everyone presses Z for 4
   frames of every 100. With aPresses set, everyone holds A for 40 frames of every 100 (with D-Up for 4 of them), then
   presses Z for 8 frames and C-up for 2. The player lookPlayer presses C-up for 2 frames of every 30. */
static rb_input controller(int p, uint32_t f) {
    static const signed char dirs[4][2] = {{0, 60}, {60, 0}, {0, -60}, {-60, 0}};
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    in.x = dirs[(f / 40 + (uint32_t)p) % 4][0];
    in.y = dirs[(f / 40 + (uint32_t)p) % 4][1];
    if (settlePresses && f % 100 >= 50 && f % 100 < 54)
        in.buttons = 0x2000;
    if (aPresses && f % 100 < 40)
        in.buttons = f % 100 >= 10 && f % 100 < 14 ? 0x8800 : 0x8000;
    if (aPresses && f % 100 >= 50 && f % 100 < 58)
        in.buttons = 0x2000;
    if (aPresses && f % 100 >= 60 && f % 100 < 62)
        in.buttons = 0x0008;
    if (bHeld)
        in.buttons = 0x4000;
    if ((int)p == lookPlayer && f % 30 < 2)
        in.buttons = 0x0008;
    return in;
}

static void run(int frames) {
    int p;
    while (frames-- > 0) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < PLAYERS; p++)
            if (player[p])
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
        now++;
    }
}

/* The pack's script with the test's lines after it, as the game reads a pack's script: after the ROM's bytes. */
static uint8_t *withScript;

static int start(Engine *e, const void *boot, int players, unsigned members, const char *file, const char *extra) {
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    FILE *f = fopen(file, "rb");
    long n;
    size_t extraSize = strlen(extra);
    int p, ok = 1;
    if (!f) {
        check(0, file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    {
        /* With bosses=off the boss arenas go after the script, as the client puts them (netplay.c). */
        g64_boss_free arenas;
        size_t end = romSize + (size_t)n + extraSize, at = (end + 7) & ~(size_t)7;
        memset(&arenas, 0, sizeof arenas);
        if (bossesOff && g64_boss_free_make(rom, romSize, -1, &arenas) != NULL) {
            fclose(f);
            check(0, "the boss arenas are made");
            return 0;
        }
        withScript = calloc(1, arenas.count ? at + arenas.dataSize : end);
        if (!withScript || fread(withScript + romSize, 1, (size_t)n, f) != (size_t)n) {
            fclose(f);
            g64_boss_free_release(&arenas);
            check(0, "the pack's script is read");
            return 0;
        }
        fclose(f);
        memcpy(withScript, rom, romSize);
        memcpy(withScript + romSize + n, extra, extraSize);
        g64_instances_boss_free(-1, 0, 0);
        for (p = 0; p < arenas.count; p++)
            g64_instances_boss_free(arenas.level[p], (unsigned)(at + arenas.at[p]), (unsigned)arenas.size[p]);
        if (arenas.count) {
            memcpy(withScript + at, arenas.data, arenas.dataSize);
            end = at + arenas.dataSize;
        }
        g64_boss_free_release(&arenas);
        engine_set_rom(e, withScript, end);
    }
    g64_instances_pack_script((unsigned)romSize, (unsigned)((size_t)n + extraSize));
    /* The session's seed, as the client gives it to every game (netplay.c). */
    g64_instances_canvas(0, SEED);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    host = g64_ihost_new_with(e, boot, players, members, none, startLevel, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        ids[p] = p;
        player[p] = NULL;
        if (p < players && ((members >> p) & 1)) {
            player[p] = g64_iclient_new_with(e, boot, players, members, none, p, startLevel, WINDOW, DEADLINE,
                                             player_send, &ids[p]);
            ok &= player[p] != NULL;
        }
    }
    return host && ok;
}

/* Player p comes into the running session. */
static void join(Engine *e, const void *boot, int p, unsigned members) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    player[p] = g64_iclient_new_with(e, boot, PLAYERS, members, none, p, startLevel, WINDOW, DEADLINE, player_send,
                                     &ids[p]);
}

static void stop(Engine *e, const uint8_t *rom, unsigned long romSize) {
    int p;
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        player[p] = NULL;
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    g64_instances_boss_free(-1, 0, 0);
    g64_instances_canvas(0, 0);
    engine_set_rom(e, rom, romSize);
    free(withScript);
    withScript = NULL;
}

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

static double global(int p, const char *name) {
    return in_game(p) ? G64LuaGlobal(name) : -1;
}

/* 1 when every machine with a game has the same value of the script's global. */
static int same_global(const char *name) {
    int p, first = -1, ok = 1;
    for (p = 0; p < PLAYERS; p++) {
        if (!in_game(p))
            continue;
        if (first < 0)
            first = p;
        else
            ok &= global(p, name) == global(first, name);
    }
    return ok && first >= 0;
}

static void clean(const char *what) {
    char text[240];
    unsigned desyncs = 0;
    unsigned long long again = 0;
    int p;
    for (p = 0; p < PLAYERS; p++)
        if (player[p]) {
            desyncs += g64_iclient_desyncs(player[p]);
            again += g64_iclient_rollback_frames(player[p]);
        }
    snprintf(text, sizeof text, "%s: %u desyncs, %u hash checks, %u mismatches, %llu frames run again", what, desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
}

/* Runs until the script's global reaches the value on machine 0, at most limit frames. */
static int run_until(const char *name, double value, int limit) {
    while (limit-- > 0) {
        run(1);
        if (global(0, name) == value)
            return 1;
    }
    return 0;
}

/* ---- Hide and Seek and Prop Hunt */

/* The test's lines: the defaults kept, the times shortened, the state copied out every frame. In the hiding time
   the seeker's and the first hider's gloves are measured at its frames 40 and 3 before its end. A seeker who dies in
   between isn't measured. Nor is one whose ball has rolled off the ground with it in between: a ball on a slope rolls. In each round but the
   second, the seek moves a hider onto a seeker every 20 frames. In the second nobody is found: a seeker who walks into
   a hider by chance doesn't find them. The seekers' balls stay out of the gloves' reach over them: a held ball rolls. */
static const char hideExtra[] =
    "\ntestHideDefault, testSeekDefault, testEndDefault = hide_frames(), seek_frames(), END_FRAMES\n"
    "hide_frames = function() return 100 end\n"
    "seek_frames = function() return 360 end\n"
    "END_FRAMES = 60\n"
    "BALL_UP = 300\n"
    "testDriftMax, testMovedMin, testSeekers, testInfected, testProps, testDisguised, testSettled = 0, 1e9, 0, 0, 0, 0, 0\n"
    "testSettledDrift, testEndAll, testEndTime, testRole3, testFirstSeeker = 0, 0, 0, -1, -1\n"
    "local testA, testB, testS, testValid, testG\n"
    "local function testDist(a, b) local dx, dy, dz = a[1] - b[1], a[2] - b[2], a[3] - b[3]; return math.sqrt(dx * dx + dy * dy + dz * dz) end\n"
    "local testFrame = on_frame\n"
    "local testPhaseWas = 'wait'\n"
    "local testFind = find\n"
    "find = function(h, s) if round ~= 2 then testFind(h, s) end end\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local f, t = game.frame(), game.frame() - phaseFrom\n"
    "  testRound, testFound, testSeeker = round, #found, lastSeeker or -1\n"
    "  if testFirstSeeker < 0 and lastSeeker then testFirstSeeker = lastSeeker end\n"
    "  testPhase = phase == 'wait' and 0 or phase == 'hide' and 1 or phase == 'seek' and 2 or 3\n"
    "  testRole3 = role[3] == 'hider' and 1 or role[3] == 'seeker' and 2 or role[3] == 'watcher' and 3 or -1\n"
    "  if phase == 'end' and testPhaseWas ~= 'end' then\n"
    "    if hiders_left() == 0 then testEndAll = testEndAll + 1 else testEndTime = testEndTime + 1 end\n"
    "    if round == 1 then testFoundEnd = #found end\n"
    "  end\n"
    "  testPhaseWas = phase\n"
    "  if phase == 'hide' and lastSeeker and here[lastSeeker] then\n"
    "    local h\n"
    "    for p = 0, 15 do if here[p] and role[p] == 'hider' then h = h or p end end\n"
    "    if t == 5 then\n"
    "      local n = 0\n"
    "      for p = 0, 15 do if here[p] and role[p] == 'hider' and prop[p] then n = n + 1 end end\n"
    "      testDisguised, testProps = n, game.props()\n"
    "    end\n"
    "    if t == 40 then testA = {game.pos(lastSeeker)}; testB = h and {game.pos(h)}; testValid = true; testG = game.on_ground(lastSeeker) end\n"
    "    if testA and game.dying(lastSeeker) then testValid = false end\n"
    "    if t == hide_frames() - 3 and testA then\n"
    "      if testValid and (game.on_ground(lastSeeker) == testG or not game.has_ball(lastSeeker)) then\n"
    "        testDriftMax = math.max(testDriftMax, testDist(testA, {game.pos(lastSeeker)}))\n"
    "        testSeekers = testSeekers | (1 << lastSeeker)\n"
    "      end\n"
    "      if testB and not settled[h] then testMovedMin = math.min(testMovedMin, testDist(testB, {game.pos(h)})) end\n"
    "      testA = nil\n"
    "    end\n"
    "  end\n"
    "  if PROPS and phase == 'hide' then\n"
    "    testS = testS or {}\n"
    "    for p = 0, 15 do\n"
    "      if settled[p] and not game.dying(p) then\n"
    "        local m = testS[p]\n"
    "        if not m then testS[p] = {at = f, h = game.health(p)}; testSettled = testSettled + 1\n"
    "        elseif game.health(p) ~= m.h then m.pos = nil; m.h = game.health(p); m.at = f\n"
    "        elseif f - m.at == 20 then m.pos = {game.pos(p)}\n"
    "        elseif m.pos then local x, y, z = game.pos(p); testSettledDrift = math.max(testSettledDrift, testDist(m.pos, {x, m.pos[2], z})) end\n"
    "      elseif testS[p] then testS[p].pos = nil end\n"
    "    end\n"
    "  end\n"
    "  if phase == 'end' then testS = nil end\n"
    "  if phase == 'seek' then\n"
    "    local n = 0\n"
    "    for p = 0, 15 do if here[p] and role[p] == 'seeker' and p ~= lastSeeker then n = n + 1 end end\n"
    "    testInfected = math.max(testInfected, n)\n"
    "    if round ~= 2 and t % 20 == 10 then\n"
    "      local s = any_seeker()\n"
    "      for h = 0, 15 do\n"
    "        if s and here[h] and role[h] == 'hider' and not game.dying(s) then\n"
    "          local x, y, z = game.pos(s)\n"
    "          game.place(h, x, y, z)\n"
    "          break\n"
    "        end\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "end\n";

static void hide_and_seek(Engine *e, const void *boot, const char *file, const char *name, int props) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int p, ok, blind, names, first;
    /* The props are set with L only after the check of their buttons: a set prop doesn't move. */
    settlePresses = 0;
    if (!start(e, boot, PLAYERS, 7u, file, hideExtra))
        return;
    run(60);
    snprintf(text, sizeof text, "%s: the defaults: hiding %.0f frames, seeking %.0f frames", name,
             global(0, "testHideDefault"), global(0, "testSeekDefault"));
    check(global(0, "testHideDefault") == 30 * 20 && global(0, "testSeekDefault") == 4 * 60 * 20, text);
    ok = run_until("testPhase", 1, 1500);
    run(30);
    first = (int)global(0, "testSeeker");
    blind = names = 1;
    for (p = 0; p < 3; p++) {
        names &= in_game(p) && G64HideNamesHidden();
        blind &= in_game(p) && G64HideIsBlind(first);
        for (int q = 0; q < 3; q++)
            if (q != first)
                blind &= !G64HideIsBlind(q);
    }
    /* The seed picks among the players who are in when the first round starts, by number. */
    snprintf(text, sizeof text,
             "%s: round 1 starts; the seeker is player %d (seed %% players: %u or %u); black screen %d, names hidden "
             "%d on every machine; text [%s]",
             name, first, SEED % 2u, SEED % 3u, blind, names, in_game(first) ? G64LuaShown(first) : "");
    check(ok && (first == (int)(SEED % 2u) || first == (int)(SEED % 3u)) && blind && names &&
              strncmp(G64LuaShown(first), "SEEKER", 6) == 0,
          text);
    {
        /* The board, and whether the game's small font draws the colon of the times. */
        char line[48];
        in_game(0);
        snprintf(line, sizeof line, "%s", G64HideBoardLine(0));
        snprintf(text, sizeof text, "%s: the board's first line [%s]; the small font draws ':' %d", name, line,
                 G64FontDraws(':', 1));
        check(strncmp(line, "ROUND 1", 7) == 0, text);
    }
    if (props) {
        char propName[16];
        int k, n = (int)global(0, "testProps");
        text[0] = 0;
        in_game(0);
        for (k = 0; k < n; k++)
            if (G64HidePropName(k, propName, (int)sizeof propName))
                snprintf(text + strlen(text), sizeof text - strlen(text), " %s", propName);
        printf("     props in Atlantis 1:%s\n", text);
        snprintf(text, sizeof text, "%s: %d props; %.0f hiders look like one", name, n, global(0, "testDisguised"));
        check(n >= 2 && global(0, "testDisguised") >= 1, text);
        /* A prop walks, but the game gets few of its buttons: the A that every player holds doesn't reach it, and
           raises the prop up to 95. The D-pad reaches the game. With Z held the game gets no stick. C-up calls out:
           Glover's voice in the game's sound table. Each machine's own player is read in its own game, where its input
           is never a guess. */
        {
            int f, q, k, props = 0, pressed = 0, dpad = 0, stickWithZ = 0, zFrames = 0, calls = 0;
            float lift = 0;
            aPresses = 1;
            for (f = 0; f < 100; f++) {
                run(1);
                for (q = 0; q < PLAYERS; q++) {
                    float x, y, z, px, py, pz;
                    if (!in_game(q) || !G64HidePropPosition(q, &px, &py, &pz) || !G64PlayerPosition(q, &x, &y, &z))
                        continue;
                    props++;
                    pressed |= (g64Buttons[q] & 0xC000) != 0;
                    dpad |= (g64Buttons[q] & 0x0800) != 0;
                    if (py - y > lift)
                        lift = py - y;
                    if (g64Buttons[q] == 0 && (g64StickX[q] | g64StickY[q]) == 0)
                        zFrames++;
                    if (g64Buttons[q] & 0x2000)
                        stickWithZ = 1;
                }
            }
            aPresses = 0;
            for (q = 0; q < PLAYERS; q++) {
                const SoundTable *t;
                if (!in_game(q) || (t = soundtable_get()) == NULL)
                    continue;
                for (k = 0; k < SOUNDTABLE_EVENTS; k++)
                    /* Glover's voice from no player's own update: the jump's comes from the glove's. */
                    calls += t->events[k].id == 249 && t->events[k].pitch == 128 && t->events[k].owner == -1;
            }
            snprintf(text, sizeof text,
                     "%s: a prop's A doesn't reach the game (%d prop frames, %s), its D-Up does (%s), A raises it to %.0f, "
                     "Z takes its stick (%d frames, Z %s), C-up calls out (%d calls in the games' sound)",
                     name, props, pressed ? "PRESSED" : "none", dpad ? "yes" : "NO", lift, zFrames,
                     stickWithZ ? "REACHED" : "kept", calls);
            check(props > 0 && !pressed && dpad && lift >= 90 && lift <= 95 && zFrames > 0 && !stickWithZ && calls > 0,
                  text);
        }
        /* B brings the props down again. */
        bHeld = 1;
        run(40);
        bHeld = 0;
        settlePresses = 1;
    }
    ok = run_until("testRound", 2, 1500);
    snprintf(text, sizeof text,
             "%s: round 1 ends when all are found (%.0f), after %.0f finds; a found hider seeks (%.0f more seekers); "
             "round 2 starts",
             name, global(0, "testEndAll"), global(0, "testFoundEnd"), global(0, "testInfected"));
    check(ok && global(0, "testEndAll") == 1 && global(0, "testFoundEnd") >= 1 && global(0, "testInfected") >= 1, text);
    /* Player 3 joins during round 2. */
    run(40);
    join(e, boot, 3, 7u);
    ok = run_until("testRound", 3, 2000);
    run(20);
    snprintf(text, sizeof text,
             "%s: round 2 has no finds and ends when its time runs out (%.0f); the next seeker by number seeks in round "
             "3 (%d, %d); the late joiner is in it (role %.0f)",
             name, global(0, "testEndTime"), first, (int)global(0, "testSeeker"), global(0, "testRole3"));
    check(ok && global(0, "testEndTime") == 1 && (int)global(0, "testSeeker") != first &&
              global(0, "testRole3") >= 1 && same_global("testRole3"),
          text);
    /* A seeker who holds their ball isn't always measured: two rounds for each player. */
    run_until("testRound", 9, 6000);
    snprintf(text, sizeof text,
             "%s: in the hiding times the seekers' gloves move at most %.2f (seekers %02x: the player in the globals "
             "and another); a free hider's glove moves at least %.1f",
             name, global(0, "testDriftMax"), (unsigned)global(0, "testSeekers"), global(0, "testMovedMin"));
    check(global(0, "testDriftMax") < 2.0 && ((int)global(0, "testSeekers") & 1) &&
              ((int)global(0, "testSeekers") & ~1) && (props || global(0, "testMovedMin") > 20.0),
          text);
    if (props) {
        snprintf(text, sizeof text, "%s: L sets hiders (%.0f), whose gloves then move at most %.2f along the ground", name,
                 global(0, "testSettled"), global(0, "testSettledDrift"));
        check(global(0, "testSettled") >= 2 && global(0, "testSettledDrift") < 10.0, text);
    }
    ok = same_global("testRound") && same_global("testFound") && same_global("testSeeker");
    check(ok, "every machine has the same round, finds and seeker");
    snprintf(text, sizeof text, "%s with three players and a late joiner", name);
    clean(text);
    stop(e, rom, romSize);
}

/* "classic": the test's lines set the mode, and record the first find's hider and seeker. */
static const char classicExtra[] =
    "\nMODE, END_FRAMES = 'classic', 60\n"
    "hide_frames = function() return 100 end\n"
    "seek_frames = function() return 600 end\n"
    "testHider, testBy = -1, -1\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local t = game.frame() - phaseFrom\n"
    "  if phase == 'seek' and t == 30 and testHider < 0 then\n"
    "    for h = 0, 15 do\n"
    "      if here[h] and role[h] == 'hider' then\n"
    "        local x, y, z = game.pos(lastSeeker)\n"
    "        game.place(h, x, y, z)\n"
    "        testHider, testBy = h, lastSeeker\n"
    "        break\n"
    "      end\n"
    "    end\n"
    "  end\n"
    "  testWatcher = testHider >= 0 and role[testHider] == 'watcher' and 1 or 0\n"
    "end\n";

static void classic(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int p, h, by, watching = 1;
    float x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
    settlePresses = 0;
    if (!start(e, boot, PLAYERS, 7u, "packs-extra/hide-and-seek/script.lua", classicExtra))
        return;
    run_until("testWatcher", 1, 2500);
    run(10);
    h = (int)global(0, "testHider");
    by = (int)global(0, "testBy");
    for (p = 0; p < 3; p++)
        watching &= in_game(p) && G64HideWatching(h) == by;
    if (in_game(0))
        G64PlayerPosition(h, &x0, &y0, &z0);
    run(60);
    if (in_game(0))
        G64PlayerPosition(h, &x1, &y1, &z1);
    snprintf(text, sizeof text,
             "Hide and Seek, classic: found player %d watches player %d on every machine (%d), and stays still "
             "(moved %.2f)",
             h, by, watching, sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0)));
    check(h >= 0 && by >= 0 && watching && global(0, "testWatcher") == 1 &&
              fabs(x1 - x0) + fabs(y1 - y0) + fabs(z1 - z0) < 2.0,
          text);
    clean("Hide and Seek, classic");
    stop(e, rom, romSize);
}

static void alone(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[200];
    settlePresses = 0;
    if (!start(e, boot, 1, 1u, "packs-extra/hide-and-seek/script.lua", ""))
        return;
    run(400);
    in_game(0);
    snprintf(text, sizeof text, "Hide and Seek alone: text [%s], nothing set (hash %08x)", G64LuaShown(0),
             G64HideHash());
    check(G64LuaActive() && strstr(G64LuaShown(0), "2 PLAYERS") != NULL && G64HideHash() == 0, text);
    stop(e, rom, romSize);
}

/* ---- Tag */

/* The test's lines: a round of 500 frames. At its frame 5 the script reads the next player's place as that of
   "it"; at 15, within the immunity, the place of the one who passed it; at 55, after it, again. A glove that holds its
   ball can't be placed, so no glove moves. */
static const char tagExtra[] =
    "\ntestRoundDefault, testImmuneDefault = round_frames(), IMMUNE_FRAMES\n"
    "round_frames = function() return 500 end\n"
    "END_FRAMES = 60\n"
    "testCarried = 0\n"
    "local testPos, testAt = game.pos\n"
    "game.pos = function(p) return testPos(testAt == p and it or p) end\n"
    "testPasses, testBackEarly, testBackLate, testLoserOk, testSumOk, testFirst1, testFirst2 = 0, 0, 0, 0, 0, -1, -1\n"
    "local testIt, testOld\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  local wasPhase = phase\n"
    "  testFrame()\n"
    "  testAt = nil\n"
    "  local t = game.frame() - phaseFrom\n"
    "  testRound = round\n"
    "  if round == 1 and testFirst1 < 0 then testFirst1 = firstIt end\n"
    "  if round == 2 and testFirst2 < 0 then testFirst2 = firstIt end\n"
    "  if phase == 'play' then\n"
    "    if testIt and it ~= testIt then\n"
    "      testPasses = testPasses + 1\n"
    "      if it == testOld and t < 45 then testBackEarly = testBackEarly + 1 end\n"
    "      if it == testOld and t >= 55 then testBackLate = testBackLate + 1 end\n"
    "      testOld = testIt\n"
    "    end\n"
    "    testIt = it\n"
    "    local x, y, z = testPos(it)\n"
    "    local bx, by, bz = game.ball_pos(it)\n"
    "    if (x - bx) ^ 2 + (y - by) ^ 2 + (z - bz) ^ 2 < 60 ^ 2 then testCarried = testCarried + 1 end\n"
    "    if round == 1 then\n"
    "      local target\n"
    "      if t == 5 then target = next_player(it) end\n"
    "      if (t == 15 or t == 55) and passedBy then target = passedBy end\n"
    "      if target and target ~= it then testAt = target end\n"
    "    end\n"
    "  end\n"
    "  if wasPhase == 'play' and phase == 'end' and round == 1 then\n"
    "    local sum, most = 0, 0\n"
    "    for p = 0, 15 do if here[p] then sum = sum + (itTime[p] or 0); most = math.max(most, itTime[p] or 0) end end\n"
    "    testSumOk = sum == round_frames() and 1 or 0\n"
    "    testLoserOk = loser and itTime[loser] == most and 1 or 0\n"
    "  end\n"
    "end\n";

static void tag(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400], board[3][48];
    int ok, k, marks = 0;
    settlePresses = 0;
    if (!start(e, boot, PLAYERS, 7u, "packs-extra/tag/script.lua", tagExtra))
        return;
    run(60);
    snprintf(text, sizeof text, "Tag: the defaults: a round of %.0f frames, %.0f frames safe",
             global(0, "testRoundDefault"), global(0, "testImmuneDefault"));
    check(global(0, "testRoundDefault") == 3 * 60 * 20 && global(0, "testImmuneDefault") == 2 * 20, text);
    ok = run_until("testRound", 1, 1500);
    /* The round's first 80 frames count no touch. */
    run(240);
    in_game(0);
    snprintf(text, sizeof text, "Tag: the ball of the player who is it is at their glove for %.0f frames",
             G64LuaGlobal("testCarried"));
    check(G64LuaGlobal("testCarried") > 60, text);
    for (k = 0; k < 3; k++)
        snprintf(board[k], sizeof board[k], "%s", G64HideBoardLine(k));
    for (k = 1; k < 8; k++)
        marks += strncmp(G64HideBoardLine(k), "IT {", 4) == 0;
    snprintf(text, sizeof text,
             "Tag: round 1 (first it: player %.0f): passes %.0f; passed back within 2 seconds %.0f, after them %.0f; "
             "board [%s] [%s] [%s], %d line marked IT",
             global(0, "testFirst1"), global(0, "testPasses"), global(0, "testBackEarly"), global(0, "testBackLate"),
             board[0], board[1], board[2], marks);
    check(ok && global(0, "testPasses") >= 2 && global(0, "testBackEarly") == 0 && global(0, "testBackLate") == 1 &&
              strncmp(board[0], "TAG", 3) == 0 && strchr(board[1], '{') != NULL && marks == 1,
          text);
    join(e, boot, 3, 7u);
    ok = run_until("testRound", 2, 1500);
    run(40);
    snprintf(text, sizeof text,
             "Tag: round 1 ends: the times add up to the round (%.0f), the loser has the longest (%.0f); round 2 starts "
             "with the next player (%.0f, then %.0f)",
             global(0, "testSumOk"), global(0, "testLoserOk"), global(0, "testFirst1"), global(0, "testFirst2"));
    check(ok && global(0, "testSumOk") == 1 && global(0, "testLoserOk") == 1 &&
              global(0, "testFirst2") != global(0, "testFirst1") && same_global("testFirst2"),
          text);
    run(300);
    check(same_global("testPasses") && same_global("testRound"), "Tag: every machine has the same passes and round");
    clean("Tag with three players and a late joiner");
    stop(e, rom, romSize);
}

/* In a mod the players stay together: the level select sends player 0 to Pirates 1, and the others go too. A player
   who comes later joins them there. */
static void together(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    int n, p, busy;
    enum { PIRATES1 = 20 };
    settlePresses = 0;
    if (!start(e, boot, PLAYERS, 7u, "packs-extra/tag/script.lua", ""))
        return;
    run(100);
    if (g64_iclient_cheat(player[0], G64_CHEAT_SEND, 0, PIRATES1, 0) != 0)
        check(0, "together: the level select's request is taken");
    for (n = 0, busy = 1; n < 2000 && busy; n++) {
        run(1);
        busy = 0;
        for (p = 0; p < PLAYERS; p++)
            busy |= player[p] && (g64_iclient_cheat_busy(player[p]) || g64_iclient_moving(player[p]) ||
                                  !g64_iclient_game(player[p]));
    }
    run(100);
    snprintf(text, sizeof text, "together: player 0 sent to Pirates 1 takes the others along (levels %d %d %d, %d game)",
             g64_ihost_level_of(host, 0), g64_ihost_level_of(host, 1), g64_ihost_level_of(host, 2),
             g64_ihost_instances(host));
    check(g64_ihost_level_of(host, 0) == PIRATES1 && g64_ihost_level_of(host, 1) == PIRATES1 &&
              g64_ihost_level_of(host, 2) == PIRATES1 && g64_ihost_instances(host) == 1,
          text);
    join(e, boot, 3, 7u);
    run(300);
    snprintf(text, sizeof text, "together: a player who comes later joins them (level %d)", g64_ihost_level_of(host, 3));
    check(g64_ihost_level_of(host, 3) == PIRATES1 && g64_ihost_instances(host) == 1, text);
    clean("together");
    stop(e, rom, romSize);
}

/* ---- Boss arenas without their bosses (bossfree.h) */

int G64EnemyInfo(int i, float *x, float *y, float *z);
int G64CameoPlayer(void);

/* The active enemies of the bosses' types (32 to 42 and 56) in machine p's game, or -1 without a game. */
static int boss_enemies(int p) {
    int i, t, n = 0;
    float x, y, z;
    if (!in_game(p))
        return -1;
    for (i = 0; i < 64; i++) {
        t = G64EnemyInfo(i, &x, &y, &z) - 1;
        n += (t >= 32 && t <= 42) || t == 56;
    }
    return n;
}

/* Runs frames frames. Returns the most boss enemies any machine had, and adds the frames where a cameo played on any
   machine to *cameo. */
static int run_watched(int frames, int *cameo) {
    int p, most = 0, n, played;
    while (frames-- > 0) {
        run(1);
        for (p = played = 0; p < PLAYERS; p++) {
            if (!player[p] || (p > 0 && now % 10 != 0))
                continue;
            n = boss_enemies(p);
            most = n > most ? n : most;
            played |= n >= 0 && G64CameoPlayer() >= 0;
        }
        *cameo += played;
    }
    return most;
}

/* Sends player 0 to a level through the level select. The others go along. Returns 1 when every player is there. */
static int send_all(int level) {
    int n, p, busy;
    if (g64_iclient_cheat(player[0], G64_CHEAT_SEND, 0, level, 0) != 0)
        return 0;
    for (n = 0, busy = 1; n < 2000 && busy; n++) {
        run(1);
        busy = 0;
        for (p = 0; p < PLAYERS; p++)
            busy |= player[p] && (g64_iclient_cheat_busy(player[p]) || g64_iclient_moving(player[p]) ||
                                  !g64_iclient_game(player[p]));
    }
    for (p = 0; p < PLAYERS; p++)
        if (player[p] && g64_ihost_level_of(host, p) != level)
            return 0;
    return !busy;
}

/* Prop Hunt's pack.txt has bosses=off. Three players start in the Atlantis boss's arena, the level select takes them
   through the other arenas, and a fourth player joins in the last. In each arena no boss enemy is there, no cameo
   plays, and the game runs 500 frames. Then Tag's script without bosses=off starts in the same arena: its boss is
   there. */
static void bosses(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    uint8_t manifest[256];
    g64_pack pack;
    size_t n;
    int i, cameo, most, sent, level;
    FILE *f = fopen("packs-extra/prop-hunt/pack.txt", "rb");
    memset(&pack, 0, sizeof pack);
    n = f ? fread(manifest, 1, sizeof manifest, f) : 0;
    if (f)
        fclose(f);
    check(g64_pack_parse_manifest(manifest, n, &pack) == 0 && pack.bossesOff == 1, "Prop Hunt's pack has bosses=off");
    settlePresses = aPresses = bHeld = 0;
    bossesOff = 1;
    startLevel = g64_boss_arenas[0];
    if (!start(e, boot, PLAYERS, 7u, "packs-extra/prop-hunt/script.lua", "")) {
        bossesOff = 0;
        startLevel = ATLANTIS1;
        return;
    }
    for (i = 0; i < G64_BOSS_ARENAS; i++) {
        sent = i == 0 || send_all(g64_boss_arenas[i]);
        if (i == G64_BOSS_ARENAS - 1)
            join(e, boot, 3, 7u);
        cameo = 0;
        most = run_watched(500, &cameo);
        snprintf(text, sizeof text,
                 "bosses=off: level %d with %d players (levels %d %d %d %d): %d boss enemies, %d frames of a cameo",
                 g64_boss_arenas[i], i == G64_BOSS_ARENAS - 1 ? 4 : 3, g64_ihost_level_of(host, 0),
                 g64_ihost_level_of(host, 1), g64_ihost_level_of(host, 2),
                 i == G64_BOSS_ARENAS - 1 ? g64_ihost_level_of(host, 3) : -1, most, cameo);
        level = g64_boss_arenas[i];
        check(sent && most == 0 && cameo == 0 && g64_ihost_level_of(host, 0) == level &&
                  g64_ihost_level_of(host, 1) == level && g64_ihost_level_of(host, 2) == level &&
                  (i < G64_BOSS_ARENAS - 1 || g64_ihost_level_of(host, 3) == level),
              text);
    }
    clean("bosses=off in the boss arenas");
    stop(e, rom, romSize);
    bossesOff = 0;
    if (!start(e, boot, PLAYERS, 7u, "packs-extra/tag/script.lua", "")) {
        startLevel = ATLANTIS1;
        return;
    }
    cameo = 0;
    most = run_watched(500, &cameo);
    snprintf(text, sizeof text, "without bosses=off level %d keeps its boss: %d boss enemies, %d frames of a cameo",
             g64_boss_arenas[0], most, cameo);
    check(most > 0 && cameo > 0, text);
    clean("without bosses=off");
    stop(e, rom, romSize);
    startLevel = ATLANTIS1;
}

/* Every level a player can be in has the basic props, also a level without garibs or small platforms (the bosses). The
   level is started from the power-on state and run a little, as an instance starts. */
int G64HidePropCount(void);
void port_game_start_level(int level);
static void props_everywhere(Engine *e, const void *boot) {
    static const char *const basic[] = {"signpos", "glovebu", "ballbut", "lift", "Box02"};
    char text[400], name[16];
    int level, k, b, fewest = 99, fewestLevel = -1, missing = 0;
    for (level = 0; level < 43; level++) {
        int n, found = 0;
        EngineInput in;
        memset(&in, 0, sizeof in);
        engine_load(e, boot);
        port_game_start_level(level);
        for (k = 0; k < 30; k++)
            engine_step(e, &in);
        n = G64HidePropCount();
        for (b = 0; b < (int)(sizeof basic / sizeof basic[0]); b++)
            for (k = 0; k < n; k++)
                if (G64HidePropName(k, name, (int)sizeof name) && strcmp(name, basic[b]) == 0) {
                    found++;
                    break;
                }
        if (found < (int)(sizeof basic / sizeof basic[0])) {
            printf("     level %d: %d of the basic props\n", level, found);
            missing++;
        }
        if (n < fewest) {
            fewest = n;
            fewestLevel = level;
        }
    }
    snprintf(text, sizeof text, "every level has the 5 basic props (%d without); the fewest props: %d, in level %d",
             missing, fewest, fewestLevel);
    check(missing == 0 && fewest >= 5, text);
}


/* ---- A prop's glove out of play */

/* The test's lines for Prop Hunt with two players: a long hiding time, then in the first round the first hider is hurt
   and killed by the script in the level's opening, before its glove is out of the start gate. Once the gloves are out,
   it is held still over a pit of Atlantis 1 (where a free glove falls out of the level), hurt and killed by the
   script, put under the water's surface, put in a zone that a puzzle of the level tests (ZONE), and held where an
   enemy walks. Its health, its deaths and its height are copied out. Then it looks like a glove for 90 frames, in
   which the test puts it in the look-around mode, and becomes a prop again. In the seek it's put onto the seeker, who
   finds it. The balls of seekers stay where they are: a held ball changes a glove's flags. The frames after the find are
   measured, and the glove is put in the zone again. */
/* The middle of the box that Atlantis 1's only puzzle zone on the glove's place tests (G64PuzzleTestZone). */
#define ZONE "-3, 99, -205"

static const char ghostExtra[] =
    "\nhide_frames = function() return 900 end\n"
    "mark_seekers = function() end\n"
    "seek_frames = function() return 600 end\n"
    "END_FRAMES = 200\n"
    "testStage, testH, testHurt, testDied, testKilled, testPitFall, testPitGround, testWaterLow = 0, -1, 0, 0, 0, 0, -1, 1e9\n"
    "testFound, testAfterMoved, testAfterDied, testAfterGround = -1, 0, 0, 0\n"
    "testEarly, testEarlyHurt, testEarlyKilled, testZone, testWaterGround = 0, 0, 0, 0, 1e9\n"
    "local h0, pitY, afterAt, e0\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local t = game.frame() - phaseFrom\n"
    "  if round ~= 1 then return end\n"
    "  if phase == 'hide' then\n"
    "    if testH < 0 then for p = 0, 15 do if here[p] and role[p] == 'hider' then testH = p break end end end\n"
    "    local h = testH\n"
    "    if h < 0 then return end\n"
    "    if t == 2 then e0 = game.health(h) end\n"
    "    if t == 20 then testEarly = 1 game.hurt(h) end\n"
    "    if t == 22 and game.kill(h) then testEarlyKilled = testEarlyKilled + 1 end\n"
    "    if e0 and t > 2 and t < 70 and game.health(h) ~= e0 then testEarlyHurt = testEarlyHurt + 1 end\n"
    "    if t == 70 then h0 = game.health(h) end\n"
    "    if h0 and t > 70 and t < 700 then\n"
    "      if game.health(h) ~= h0 then testHurt = testHurt + 1 end\n"
    "      if game.dying(h) then testDied = testDied + 1 end\n"
    "    end\n"
    "    if t == 80 then game.place(h, -950, -5, 420) game.freeze(h, true) testStage = 1 end\n"
    "    if t == 82 then local x, y, z = game.pos(h) pitY = y testPitGround = game.ground(x, y + 300, z) and 1 or 0 end\n"
    "    if t > 82 and t < 180 then local x, y, z = game.pos(h) testPitFall = math.max(testPitFall, pitY - y) end\n"
    "    if t == 100 then game.hurt(h) end\n"
    "    if t == 110 and game.kill(h) then testKilled = testKilled + 1 end\n"
    "    if t == 180 then game.freeze(h, false) game.place(h, 65, -40, 350) testStage = 2 end\n"
    "    if t > 182 and t < 260 then local x, y, z = game.pos(h) if y < testWaterLow then testWaterLow, testWaterGround = y, game.ground(x, y + 5, z) or 1e9 end end\n"
    "    if t == 260 then game.place(h, " ZONE ") testZone = 1 end\n"
    "    if t == 300 then testZone = 0 end\n"
    "    if t >= 330 and t < 700 and t % 10 == 0 then game.place(h, 40, 60, -130) testStage = 3 end\n"
    "    if t == 700 then testStage = 4 end\n"
    "    if t == 710 then game.disguise(h) testStage = 5 end\n"
    "    if t == 800 then disguise(h) testStage = 6 end\n"
    "  elseif phase == 'seek' and testH >= 0 then\n"
    "    local s = any_seeker()\n"
    "    if t == 10 and s then local x, y, z = game.pos(s) game.place(testH, x, y, z) end\n"
    "  end\n"
    "  if testH >= 0 and testFound < 0 and #found > 0 then testFound = game.frame() afterAt = {game.pos(testH)} end\n"
    "  if testFound >= 0 and game.frame() - testFound <= 120 then\n"
    "    local d = game.frame() - testFound\n"
    "    if game.dying(testH) then testAfterDied = testAfterDied + 1 end\n"
    "    if game.on_ground(testH) then testAfterGround = testAfterGround + 1 end\n"
    "    if d == 120 then local x, y, z = game.pos(testH) local dx, dz = x - afterAt[1], z - afterAt[3] testAfterMoved = math.sqrt(dx * dx + dz * dz) end\n"
    "  end\n"
    "  if testFound >= 0 then\n"
    "    local d = game.frame() - testFound\n"
    "    if d == 125 then game.place(testH, " ZONE ") testZone = 2 end\n"
    "    if d == 160 then testZone = 0 end\n"
    "    testHolds = game.has_ball(testH) and 1 or 0\n"
    "  end\n"
    "end\n";

int G64HideTestGhost(int player);
int G64PuzzleTestZone(int k, float *x, float *y, float *z);
int G64PuzzleTestHeld(int player);
int G64HideSafe(int player);

/* With flip, the seed is one more: the other player seeks, and the hider is the player in the game's variables. */
static const char ghostFlip[] = "local testSeed = game.seed\ngame.seed = function() return testSeed() + 1 end\n";

static void ghosts(Engine *e, const void *boot, int flip) {
    char extra[sizeof ghostExtra + sizeof ghostFlip];
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int h, stage, n, frames = 0, wrong = 0, unseen = 0, bits = 0, after = -1, inGlobals = 0, looked = 0, back = -1, again = -1;
    int earlyBits = -1, earlySafe = -1, zoneGhost = -1, zoneGlove = -1, zoneFrames = 0;
    float enemyNear = 1e9f;
    settlePresses = aPresses = bHeld = 0;
    snprintf(extra, sizeof extra, "%s%s", ghostExtra, flip ? ghostFlip : "");
    if (!start(e, boot, PLAYERS, 3u, "packs-extra/prop-hunt/script.lua", extra))
        return;
    /* In the level's opening the hider's glove is not a ghost yet, and is safe already. */
    for (n = 0; n < 1500 && global(0, "testStage") != 1; n++) {
        run(1);
        if (earlyBits < 0 && global(0, "testEarly") == 1) {
            earlyBits = G64HideTestGhost((int)global(0, "testH")) & 1;
            earlySafe = G64HideSafe((int)global(0, "testH"));
        }
    }
    if (global(0, "testStage") != 1) {
        check(0, "a prop's glove: the hiding time starts");
        stop(e, rom, romSize);
        return;
    }
    {
        float zx = 0, zy = 0, zz = 0;
        int k = 0;
        in_game(0);
        while (G64PuzzleTestZone(k, &zx, &zy, &zz))
            k++;
        G64PuzzleTestZone(0, &zx, &zy, &zz);
        snprintf(text, sizeof text, "Atlantis 1 has %d zone on the glove's place, at %.0f %.0f %.0f", k, zx, zy, zz);
        check(k == 1 && (int)lroundf(zx) == -3 && (int)lroundf(zy) == 99 && (int)lroundf(zz) == -205, text);
    }
    snprintf(text, sizeof text,
             "a prop's glove in the level's opening (a ghost: %d) is safe (%d); hurt and killed by the script: %.0f "
             "frames with other health, %.0f deaths",
             earlyBits, earlySafe, global(0, "testEarlyHurt"), global(0, "testEarlyKilled"));
    check(earlyBits == 0 && earlySafe == 1 && global(0, "testEarlyHurt") == 0 && global(0, "testEarlyKilled") == 0,
          text);
    h = (int)global(0, "testH");
    /* While it's a prop: a ghost, without its shadow and its collisions, its ball parked, and drawn as its prop. In the
       enemy's part, the nearest the enemy that walks there came to it. */
    for (n = 0; n < 1200; n++) {
        float x, y, z, ex, ey, ez;
        int i;
        run(1);
        if (!in_game(0))
            continue;
        stage = (int)G64LuaGlobal("testStage");
        if (stage >= 4)
            break;
        if (G64LuaGlobal("testZone") == 1 && ++zoneFrames > 2) {
            int held = G64PuzzleTestHeld(h);
            if (held > zoneGhost)
                zoneGhost = held;
        }
        frames++;
        bits = G64HideTestGhost(h);
        inGlobals = (bits & 32) != 0;
        bits &= ~32;
        wrong += bits != (1 | 8);
        unseen += !G64HidePropPosition(h, &x, &y, &z);
        if (stage == 3 && G64PlayerPosition(h, &x, &y, &z))
            for (i = 0; i < 64; i++)
                if (G64EnemyInfo(i, &ex, &ey, &ez)) {
                    float d = sqrtf((ex - x) * (ex - x) + (ey - y) * (ey - y) + (ez - z) * (ez - z));
                    if (d < enemyNear)
                        enemyNear = d;
                }
    }
    snprintf(text, sizeof text,
             "a prop's glove is out of play for %d frames: %d frames otherwise (bits %d); %d frames not drawn as its prop",
             frames, wrong, bits, unseen);
    check(frames > 550 && wrong == 0 && unseen == 0, text);
    snprintf(text, sizeof text,
             "a prop's glove over a pit (ground under it %.0f) falls %.2f; in water it stands at %.1f on the ground "
             "at %.1f, below the surface at -20, as a glove does",
             global(0, "testPitGround"), global(0, "testPitFall"), global(0, "testWaterLow"), global(0, "testWaterGround"));
    check(global(0, "testPitGround") == 0 && global(0, "testPitFall") < 0.01 && global(0, "testWaterGround") < -20.0 &&
              global(0, "testWaterLow") < global(0, "testWaterGround") + 20.0,
          text);
    snprintf(text, sizeof text,
             "a prop's glove with an enemy %.1f away, hurt and killed by the script: %.0f frames with other health, %.0f "
             "dying, %.0f deaths",
             enemyNear, global(0, "testHurt"), global(0, "testDied"), global(0, "testKilled"));
    check(enemyNear < 40.0f && global(0, "testHurt") == 0 && global(0, "testDied") == 0 &&
              global(0, "testKilled") == 0,
          text);
    /* A glove in the look-around mode when it becomes a prop: the mode ends, and the glove is a ghost at once. */
    for (n = 0; n < 400; n++) {
        run(1);
        if (!in_game(0))
            continue;
        stage = (int)G64LuaGlobal("testStage");
        bits = G64HideTestGhost(h) & ~32;
        if (stage == 5) {
            looked |= (bits & 16) != 0;
            lookPlayer = looked ? -1 : h;
        } else if (stage >= 6) {
            lookPlayer = -1;
            if (again < 0)
                again = n;
            if (bits == (1 | 8)) {
                back = n - again;
                break;
            }
        }
    }
    lookPlayer = -1;
    snprintf(text, sizeof text,
             "a glove in the look-around mode (%d) that becomes a prop is a ghost after %d frames (bits %d); the player "
             "is %s",
             looked, back, bits, inGlobals ? "in the game's variables" : "in another slot");
    check(looked && back >= 0 && back <= 2 && bits == (1 | 8) && inGlobals == flip, text);
    /* The seeker finds it, and the glove plays again. */
    for (n = 0; n < 1500 && after < 0; n++) {
        run(1);
        if (global(0, "testFound") >= 0 && global(0, "testAfterMoved") > 0)
            after = n;
    }
    /* The glove, a glove again, in the zone where it was a ghost. A glove that holds its ball has no collisions of its
       own. */
    zoneFrames = 0;
    for (n = 0; n < 80; n++) {
        run(1);
        if (in_game(0) && G64LuaGlobal("testZone") == 2) {
            int held = G64PuzzleTestHeld(h);
            zoneFrames++;
            if (held > zoneGlove)
                zoneGlove = held;
        } else if (zoneFrames > 0) {
            break;
        }
    }
    snprintf(text, sizeof text,
             "a puzzle's zone: the prop's glove in it meets %d of the level's conditions on the glove's place, a glove "
             "at the same place %d",
             zoneGhost, zoneGlove);
    check(zoneGhost == 0 && zoneGlove > 0, text);
    in_game(0);
    bits = G64HideTestGhost(h) & ~32;
    snprintf(text, sizeof text,
             "the seeker finds the prop (frame %.0f); the glove then plays: it walks %.1f, stands on the ground %.0f "
             "frames, dies %.0f frames, has its shadow and collisions back and its ball (bits %d)",
             global(0, "testFound"), global(0, "testAfterMoved"), global(0, "testAfterGround"),
             global(0, "testAfterDied"), bits);
    check(after >= 0 && global(0, "testAfterMoved") > 20.0 && global(0, "testAfterGround") > 20 &&
              global(0, "testAfterDied") == 0 &&
              (bits == (2 | 4) || (bits == 2 && global(0, "testHolds") == 1)) && same_global("testFound"),
          text);
    clean("a prop's glove out of play");
    stop(e, rom, romSize);
}

/* ---- A glove that looks like an object walks, and its camera follows it */

int G64CameraTarget(int player, float *x, float *y, float *z);

/* tests/rom/disguise.lua turns every player into an object in the script's frame at. Every stick pushes all the time.
   300 frames later each glove is out of play. In the next 120 frames each glove walks, and the point that its
   player's camera follows stays near it. Player 0 is the player in the game's variables; player 1 is not. */
static void walks(Engine *e, const void *boot, int level, int noBosses, int players, int at) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400], extra[80];
    float c[3], g[3], far[2] = {0, 0};
    int n, p, stage = 0, ghost = 0, ok;
    settlePresses = aPresses = bHeld = 0;
    startLevel = level;
    bossesOff = noBosses;
    snprintf(extra, sizeof extra, "\ntestPlayers, testAt = %d, %d\n", players, at);
    ok = start(e, boot, players, (1u << players) - 1, "tests/rom/disguise.lua", extra);
    startLevel = ATLANTIS1;
    bossesOff = 0;
    if (!ok)
        return;
    for (n = 0; n < 2500 && stage < 2; n++) {
        run(1);
        stage = (int)global(0, "testStage");
        if (stage < 1)
            continue;
        ghost = 0;
        for (p = 0; p < players; p++) {
            float d;
            ghost += G64HideTestGhost(p) & 1;
            G64CameraTarget(p, &c[0], &c[1], &c[2]);
            G64PlayerPosition(p, &g[0], &g[1], &g[2]);
            d = sqrtf((c[0] - g[0]) * (c[0] - g[0]) + (c[2] - g[2]) * (c[2] - g[2]));
            if (d > far[p])
                far[p] = d;
        }
    }
    snprintf(text, sizeof text,
             "level %d%s, %d players, objects from the script's frame %d (%.0f): %d out of play; in 120 frames player 0 "
             "walks %.0f with its camera's point at most %.0f away, player 1 walks %.0f with its camera's point at "
             "most %.0f away",
             level, noBosses ? " without its boss" : "", players, at, global(0, "testOk"), ghost,
             global(0, "testWalk0"), far[0], global(0, "testWalk1"), far[1]);
    check(stage == 2 && ghost == players && global(0, "testWalk0") > 200 && far[0] < 100 &&
              (players < 2 || (global(0, "testWalk1") > 200 && far[1] < 100)),
          text);
    clean("gloves that look like an object walk");
    stop(e, rom, romSize);
}

/* ---- The start places of a level whose start area is narrower than the players' row */

int G64HunterClear(const float *a, const float *b);

/* Carnival 1's start area has a wall 60 units from the start spot. Each of 4 players who start with the level has no
   wall between its place and the first player's, and no two players share a place. */
static void start_places(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[300];
    float at[PLAYERS][3];
    int n, p, q, ok, got = 0, clear = 0, apart = 1;
    settlePresses = aPresses = bHeld = 0;
    startLevel = 15;
    ok = start(e, boot, PLAYERS, (1u << PLAYERS) - 1, "tests/rom/disguise.lua", "\ntestPlayers, testAt = 4, 100000\n");
    startLevel = ATLANTIS1;
    if (!ok)
        return;
    for (n = 0; n < 400 && !got; n++) {
        run(1);
        got = in_game(0) && G64PlayerPosition(PLAYERS - 1, &at[0][0], &at[0][1], &at[0][2]);
    }
    for (p = 0; got && p < PLAYERS; p++) {
        G64PlayerPosition(p, &at[p][0], &at[p][1], &at[p][2]);
        at[p][1] += 20.0f;
    }
    run(200);
    clean("the start places");
    /* The look for a wall may update a platform's faces, so it comes after the hashes. */
    in_game(0);
    for (p = 1; got && p < PLAYERS; p++) {
        clear += G64HunterClear(at[0], at[p]);
        for (q = 0; q < p; q++)
            apart &= fabsf(at[p][0] - at[q][0]) + fabsf(at[p][2] - at[q][2]) > 30.0f;
    }
    snprintf(text, sizeof text,
             "Carnival 1 with %d players: %d of %d start with no wall between them and the first player, each at a "
             "place of its own",
             PLAYERS, clear, PLAYERS - 1);
    check(got && clear == PLAYERS - 1 && apart, text);
    stop(e, rom, romSize);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (hide ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    e = engine_create(argv[1], &opt, err, sizeof err);
    if (!e) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    boot = malloc(engine_state_size(e));
    if (!boot) {
        printf("FAIL out of memory\n");
        return 1;
    }
    /* The sound table records what the games play: the props' calls are read from it. It lives in the saved state. */
    soundtable_enable(1);
    engine_save(e, boot);
    hide_and_seek(e, boot, "packs-extra/hide-and-seek/script.lua", "Hide and Seek", 0);
    classic(e, boot);
    alone(e, boot);
    hide_and_seek(e, boot, "packs-extra/prop-hunt/script.lua", "Prop Hunt", 1);
    ghosts(e, boot, 0);
    ghosts(e, boot, 1);
    walks(e, boot, ATLANTIS1, 0, 2, 1);
    walks(e, boot, 38, 1, 2, 1);
    walks(e, boot, ATLANTIS1, 0, 2, 200);
    tag(e, boot);
    together(e, boot);
    bosses(e, boot);
    props_everywhere(e, boot);
    start_places(e, boot);
    printf("%s the extra game-mode packs keep their rules and the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
