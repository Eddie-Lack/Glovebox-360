/* The script calls of version 4 (weemitt's g64rules.c, g64hide.c, g64hunter.c and g64forge.c) with the real game,
 * with the ROM.
 *
 * A host and three players run in one process over a simulated network that delays and loses messages, as in
 * botplay.c, from Atlantis 1 on. The test's script makes the calls:
 *   - game.tips: with the hats off, a B at Mr Tip's place opens no tip. With them on it does, and switching them off
 *     again closes it.
 *   - game.effect: every kind is there. game.move_pickup: a pick-up goes and comes back, and the count stays.
 *   - game.sees: open air is clear, the ground isn't.
 *   - game.hide_name: one player's tag. game.hud_text and game.hud_box: 96 items, and the next is refused.
 *   - game.sound: each machine's sound plays each one once through rollbacks (src/client/sound.c), a player's own on
 *     that player's machine alone, and takes back the ones that a wrong prediction started.
 *   - game.to_level takes everyone to Carnival 1. game.pod_next with a race turned on for it alone, as older packs
 *     do it, takes everyone to Pirates 1. No pod race runs on any machine in any frame.
 *   - No machine is told of a desync, and every hash check of the host matches.
 * Then each kind of effect in every level: which levels have its pictures.
 *
 * Usage: calls ROM. Without a ROM file it prints that it was skipped and exits with 0. make calls runs it on Linux
 * and under Wine and compares the outputs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/instances.h"
#include "../../src/client/sound.h"
#include "../../weemitt/src/port/g64hud.h"
#include "../../weemitt/src/port/soundtable.h"

double G64LuaGlobal(const char *name);
int G64LuaActive(void);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64TipPlace(int k, float *x, float *y, float *z);
int G64TipPage(int player, const char **lines, int max, int *more);
int G64HideNameHidden(int player);
int G64PodRunning(void);
int G64RulesEffect(int kind, float x, float y, float z);
void port_game_start_level(int level);
void G64StartPlayers(unsigned mask);
extern int g64Online;

enum { ATLANTIS1 = 10, CARNIVAL1 = 15, PIRATES1 = 20, B = 0x4000, A = 0x8000 };

#define PLAYERS 3
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define FRAMES 760
/* The frames of the level in which the test's player 0 presses B, with the hats off and with them on. */
#define ASK_OFF 306
#define ASK_ON 330

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 13579;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static int ids[PLAYERS];
static int failed;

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
        else if (p->to < PLAYERS && player[p->to])
            g64_iclient_receive(player[p->to], p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

/* Player 0 asks for the tip twice. Player 2 holds A for a frame or a few, at frames that the others
   can't predict. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (p == 0 && (f == ASK_OFF || f == ASK_ON))
        in.buttons = B;
    if (p == 2 && f >= 420 && f < 480 && (f * 2654435761u >> 28) < 8)
        in.buttons = A;
    return in;
}

/* The script. Its two numbers are the tip's place, x and z, and its height. */
static const char scriptText[] =
    "local TX, TY, TZ = %.1f, %.1f, %.1f\n"
    "testEffects, testUp, testBack, testCount, testSees, testItems, testRefused, testPresses = 0, 0, 0, 0, 0, 0, 0, 0\n"
    "local kinds = {'explosion', 'stars', 'splash', 'sparkles', 'burst', 'flash'}\n"
    "local pick, px, py, pz, was\nlocal held = 0\n"
    "local function atlantis(f)\n"
    "  if f == 300 then game.tips(false) end\n"
    "  if f >= 302 and f <= 306 then game.place(0, TX, TY, TZ) end\n"
    "  if f == 320 then game.tips(true) end\n"
    "  if f >= 326 and f <= 330 then game.place(0, TX, TY, TZ) end\n"
    "  if f == 345 then game.tips(false) end\n"
    "  local x, y, z = game.pos(1)\n"
    "  if f >= 350 and f < 380 and f %% 5 == 0 then\n"
    "    local k = (f - 350) // 5 + 1\n"
    "    if game.effect(kinds[k], x, y + 30, z) then testEffects = testEffects + 2 ^ (k - 1) end\n"
    "  end\n"
    "  if f == 380 then\n"
    "    was = game.pickup_count()\n"
    "    if was == 0 then game.spawn_pickup(0, x + 60, y, z); was = game.pickup_count() end\n"
    "    for k = was - 1, 0, -1 do\n"
    "      local a, b, c, kind, here = game.pickup(k)\n"
    "      if here then pick, px, py, pz = k, a, b, c end\n"
    "    end\n"
    "    if pick then game.move_pickup(pick, px, py + 5000, pz) end\n"
    "  end\n"
    "  if f == 390 and pick then\n"
    "    local a, b, c, kind, here = game.pickup(pick)\n"
    "    if here and b > py + 4000 then testUp = 1 end\n"
    "    game.move_pickup(pick, px, py, pz)\n"
    "    a, b, c, kind, here = game.pickup(pick)\n"
    "    if here and b == py then testBack = 1 end\n"
    "    if game.pickup_count() == was then testCount = 1 end\n"
    "  end\n"
    "  if f == 400 then\n"
    "    testSees = (game.sees(x, y + 10, z, x, y + 40, z) and 1 or 0) + (game.sees(x, y + 40, z, x, y - 400, z) and 2 or 0)\n"
    "    game.hide_name(1, true)\n"
    "    for i = 1, 48 do\n"
    "      if game.hud_text(1, 160, 100, 'x{1}') then testItems = testItems + 1 end\n"
    "      if game.hud_box(-1, 160, 100, 10, 10) then testItems = testItems + 1 end\n"
    "    end\n"
    "    if not game.hud_text(-1, 0, 0, 'y') then testRefused = 1 end\n"
    "  end\n"
    "  if f == 410 or f == 440 or f == 470 then game.sound(-1, 'good'); game.sound(1, 'select') end\n"
    "  if f >= 415 and f < 485 then\n"
    "    local down = game.buttons(2) ~= 0\n"
    "    held = down and held + 1 or 0\n"
    "    if held == 2 then game.sound(-1, 'life'); testPresses = testPresses + 1 end\n"
    "  end\n"
    "  if f == 500 then game.to_level(15) end\n"
    "end\n"
    "function on_frame()\n"
    "  local f, level = game.frame(), game.level()\n"
    "  if level == 10 then atlantis(f)\n"
    "  elseif level == 15 and f >= 60 then game.pod(true, 1, 0); game.pod_next(20) end\n"
    "end\n";

/* ---- The sound of each machine: what its reader started, and what it took back */

#define SOUND_GOOD 142
#define SOUND_SELECT 216
#define SOUND_LIFE 143
typedef struct {
    int started[400], back[400];
} heard;
static heard ears[PLAYERS];
static g64_sound *readers[PLAYERS];

static void tr_trace(void *user, int what, unsigned step, unsigned nth, int owner, int id) {
    heard *h = user;
    (void)nth, (void)owner;
    /* The levels' own sounds at their start are not the script's. */
    if (id < 0 || id >= 400 || step < 300)
        return;
    if (what == 1)
        h->started[id]++;
    else
        h->back[id]++;
}
static int tr_start(void *user, int id, int vol, int pan, int pitch, int reverb) {
    (void)user, (void)id, (void)vol, (void)pan, (void)pitch, (void)reverb;
    return 1;
}
static void tr_set(void *user, int h, int vol, int pan, int pitch, int reverb) {
    (void)user, (void)h, (void)vol, (void)pan, (void)pitch, (void)reverb;
}
static void tr_stop(void *user, int h) { (void)user, (void)h; }
static void tr_song(void *user, int song) { (void)user, (void)song; }
static void tr_master(void *user, int music, int effects) { (void)user, (void)music, (void)effects; }

/* Puts machine p's game in the engine. 0 when it has none. */
static int in_game(int p) {
    rb_engine_game *g = player[p] ? g64_iclient_game(player[p]) : NULL;
    if (!g)
        return 0;
    rb_engine_game_enter(g);
    return 1;
}

static int reads(int p) {
    const char *lines[8];
    return G64TipPage(p, lines, 8, NULL) > 0;
}

/* A level alone with one player, from the state right after power-on. */
static void alone(Engine *e, const void *boot, int level, int frames) {
    EngineInput in;
    int f;
    memset(&in, 0, sizeof in);
    engine_load(e, boot);
    g64Online = 1;
    G64StartPlayers(1);
    port_game_start_level(level);
    for (f = 0; f < frames; f++)
        engine_step(e, &in);
}

int main(int argc, char **argv) {
    static const char *const kinds[6] = {"explosion", "stars", "splash", "sparkles", "burst", "flash"};
    EngineOptions opt;
    Engine *e;
    char err[256], text[300], *script;
    void *boot;
    uint32_t none[16][2];
    unsigned long romSize = 0;
    const uint8_t *baseRom;
    uint8_t *withScript;
    unsigned desyncs = 0, scriptSize;
    unsigned long long again = 0;
    float tx = 0, ty = 0, tz = 0;
    int p, f, k, ok = 1, pods = 0, takenBack = 0, tipOff[PLAYERS], tipOn[PLAYERS], tipShut[PLAYERS], seen[PLAYERS][3];
    static double got[PLAYERS][8];
    static int items[PLAYERS], names[PLAYERS], active[PLAYERS];
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (calls ROM)\n");
        return 0;
    }
    fclose(rom);
    engine_default_options(&opt);
    e = engine_create(argv[1], &opt, err, sizeof err);
    if (!e) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    /* Every game records its sounds, from its start on. */
    soundtable_enable(1);
    boot = malloc(engine_state_size(e));
    baseRom = engine_rom(e, &romSize);
    script = malloc(sizeof scriptText + 100);
    withScript = malloc(romSize + sizeof scriptText + 100);
    if (!boot || !withScript || !script) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, boot);
    alone(e, boot, ATLANTIS1, 60);
    check(G64TipPlace(0, &tx, &ty, &tz) != 0, "Atlantis 1 has a tip");
    snprintf(script, sizeof scriptText + 100, scriptText, (double)tx, (double)ty + 5.0, (double)tz);
    scriptSize = (unsigned)strlen(script);
    engine_load(e, boot);
    memcpy(withScript, baseRom, romSize);
    memcpy(withScript + romSize, script, scriptSize);
    engine_set_rom(e, withScript, romSize + scriptSize);
    g64_instances_pack_script((unsigned)romSize, scriptSize);
    memset(none, 0, sizeof none);
    memset(tipOff, 0, sizeof tipOff);
    memset(tipOn, 0, sizeof tipOn);
    memset(tipShut, 0, sizeof tipShut);
    memset(seen, 0, sizeof seen);
    host = g64_ihost_new_with(e, boot, PLAYERS, (1u << PLAYERS) - 1, none, ATLANTIS1, DEADLINE, host_send, NULL);
    for (p = 0; p < PLAYERS; p++) {
        g64_sound_backend b = {&ears[p], tr_start, tr_set, tr_stop, tr_song, tr_master, tr_trace};
        ids[p] = p;
        player[p] = g64_iclient_new_with(e, boot, PLAYERS, (1u << PLAYERS) - 1, none, p, ATLANTIS1, WINDOW, DEADLINE,
                                         player_send, &ids[p]);
        readers[p] = g64_sound_new(&b);
        ok &= player[p] != NULL && readers[p] != NULL;
    }
    if (!host || !ok) {
        printf("FAIL the game did not start\n");
        return 1;
    }
    for (f = 0; f < FRAMES; f++) {
        deliver();
        g64_ihost_tick(host);
        for (p = 0; p < PLAYERS; p++) {
            int level;
            uint32_t at;
            g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
            if (!in_game(p)) {
                g64_sound_reset(readers[p]);
                continue;
            }
            g64_sound_update(readers[p], p);
            level = g64_iclient_level(player[p]);
            at = g64_iclient_frame(player[p]);
            pods += G64PodRunning();
            seen[p][0] |= level == ATLANTIS1;
            seen[p][1] |= level == CARNIVAL1;
            seen[p][2] |= level == PIRATES1;
            if (level != ATLANTIS1)
                continue;
            if (at > 300 && at < 320)
                tipOff[p] |= reads(0);
            if (at >= 338 && at < 344)
                tipOn[p] |= reads(0);
            if (at >= 352)
                tipShut[p] |= reads(0);
            if (at == 495) {
                static const char *const globals[8] = {"testEffects", "testUp",    "testBack",    "testCount",
                                                       "testSees",    "testItems", "testRefused", "testPresses"};
                static G64HudItem list[G64_HUD_MAX];
                for (k = 0; k < 8; k++)
                    got[p][k] = G64LuaGlobal(globals[k]);
                items[p] = G64LuaHud(p, list, G64_HUD_MAX);
                names[p] = G64HideNameHidden(0) + 2 * G64HideNameHidden(1) + 4 * G64HideNameHidden(2);
                active[p] = G64LuaActive();
            }
        }
        now++;
    }
    for (p = 0; p < PLAYERS; p++) {
        const heard *h = &ears[p];
        snprintf(text, sizeof text, "machine %d: a tip opens with the hats off: %d, on: %d, off again: %d", p, tipOff[p],
                 tipOn[p], tipShut[p]);
        check(!tipOff[p] && tipOn[p] && !tipShut[p], text);
        snprintf(text, sizeof text,
                 "machine %d: effects %.0f, a pick-up up %.0f and back %.0f, the count stays %.0f, sees %.0f, %.0f items "
                 "and one refused %.0f, %d on this screen, names hidden %d, the script runs %d",
                 p, got[p][0], got[p][1], got[p][2], got[p][3], got[p][4], got[p][5], got[p][6], items[p], names[p],
                 active[p]);
        check(got[p][0] == 63 && got[p][1] == 1 && got[p][2] == 1 && got[p][3] == 1 && got[p][4] == 1 &&
                  got[p][5] == 96 && got[p][6] == 1 && items[p] == (p == 1 ? 96 : 48) && names[p] == 2 && active[p],
              text);
        /* The sounds that stay are as many as the script counted. */
        snprintf(text, sizeof text, "machine %d: sounds for everyone %d, for player 1 %d, at %.0f holds %d",
                 p, h->started[SOUND_GOOD] - h->back[SOUND_GOOD], h->started[SOUND_SELECT] - h->back[SOUND_SELECT],
                 got[p][7], h->started[SOUND_LIFE] - h->back[SOUND_LIFE]);
        takenBack += h->back[SOUND_LIFE];
        check(h->started[SOUND_GOOD] - h->back[SOUND_GOOD] == 3 &&
                  h->started[SOUND_SELECT] - h->back[SOUND_SELECT] == (p == 1 ? 3 : 0) && got[p][7] >= 5 &&
                  h->started[SOUND_LIFE] - h->back[SOUND_LIFE] == (int)got[p][7],
              text);
        snprintf(text, sizeof text, "machine %d: in Atlantis 1 %d, in Carnival 1 %d, in Pirates 1 %d, at the end in level %d",
                 p, seen[p][0], seen[p][1], seen[p][2], g64_iclient_level(player[p]));
        check(seen[p][0] && seen[p][1] && seen[p][2] && g64_iclient_level(player[p]) == PIRATES1, text);
    }
    snprintf(text, sizeof text, "sounds of wrong predictions, taken back: %d", takenBack);
    check(takenBack > 0, text);
    snprintf(text, sizeof text, "frames with a pod race: %d", pods);
    check(pods == 0, text);
    for (p = 0; p < PLAYERS; p++) {
        desyncs += g64_iclient_desyncs(player[p]);
        again += g64_iclient_rollback_frames(player[p]);
    }
    snprintf(text, sizeof text, "%u desyncs, %u hash checks, %u mismatches, %llu frames run again", desyncs,
             g64_ihost_hash_matches(host), g64_ihost_hash_mismatches(host), again);
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0, text);
    for (p = 0; p < PLAYERS; p++) {
        g64_iclient_free(player[p]);
        g64_sound_free(readers[p]);
    }
    g64_ihost_free(host);
    g64_instances_pack_script(0, 0);
    engine_set_rom(e, baseRom, romSize);

    /* Each kind of effect in every level, all of them at once, and 60 frames after. */
    {
        unsigned lacks[6][2];
        int level, played = 0;
        memset(lacks, 0, sizeof lacks);
        for (level = 0; level < 40; level++) {
            EngineInput in;
            float x, y, z;
            memset(&in, 0, sizeof in);
            alone(e, boot, level, 200);
            if (!G64PlayerPosition(0, &x, &y, &z))
                continue;
            played++;
            for (k = 0; k < 6; k++)
                if (!G64RulesEffect(k, x, y + 20.0f, z))
                    lacks[k][level / 32] |= 1u << level % 32;
            for (f = 0; f < 60; f++)
                engine_step(e, &in);
        }
        for (k = 0; k < 6; k++) {
            snprintf(text, sizeof text, "%s: the levels without it, as bits: %08x %02x", kinds[k], lacks[k][0],
                     lacks[k][1]);
            check(lacks[k][0] == 0 && lacks[k][1] == 0, text);
        }
        snprintf(text, sizeof text, "%d levels", played);
        check(played == 40, text);
    }
    printf("%s the calls of version 4 on every machine\n", failed ? "FAIL" : "ok  ");
    free(script);
    free(withScript);
    free(boot);
    engine_free(e);
    return failed;
}
