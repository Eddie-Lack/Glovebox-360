/* Practice's tools with the real game (docs/console-faithful.md, milestone 8; src/client/practice.h, cheats.h's
 * practice ops, engine_game.h's slots), with the ROM.
 *
 * A one-player session as Singleplayer's tools run it: a host and its one player in one process, as netplay.c has
 * them. The test:
 *   - the quick actions: the stick held straight and a D-pad press make each action, and the game sees neither;
 *     a diagonal, a D-pad press alone and a stick alone make none;
 *   - a host without practice refuses a save;
 *   - save and load: after the load the game runs the same frames again as after the save, with the same hashes,
 *     also after the host's events that follow a load;
 *   - a slot doesn't load in another level, and the warp (a send to a level) works;
 *   - the reset: the level starts again in a new instance, with its counts at 0;
 *   - frame advance: no frame runs while paused, and each step runs one; slow motion runs one frame of every 2 and
 *     of every 4;
 *   - the in-game timer counts in a one-player session;
 *   - milestone 10: the lag counter's sums; the random number rule: a held seed, a seed for each level start that a
 *     reset and a warp take, one call, a host without practice that refuses, and a load that gets the session's rule
 *     back; the host's level ends for the best times, and a cheat's send that isn't one;
 *   - no desync, and every hash check of the host matches.
 *
 * Usage: practice ROM. Without a ROM file it prints that it was skipped and exits with 0. make practice runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/cheats.h"
#include "../../src/client/instances.h"
#include "../../src/client/practice.h"
#include "../../src/client/practicefile.h"
#include "../../weemitt/src/game/g64practice.h"

int G64Level(void);
/* weemitt's g64players.h: a test's exits at set frames. */
typedef struct {
    int level, frame, player, type;
} G64TestExit;
extern G64TestExit g64TestExits[8];
void G64PracticeHud(float glove[6], float ballPos[3], int counts[2]);

enum { ATLANTIS1 = 10, ATLANTIS2 = 11, PIRATES1 = 20 };
/* The frame of Atlantis 2 at which the test's exit takes the player out: a level's end. */
#define FINISH_FRAME 300

#define LATENCY 1
#define MAX_PACKETS 4096
#define DEADLINE 4
#define WINDOW 32
#define FRAMES 4000

typedef struct {
    uint32_t at;
    int to; /* 0: the player, -1: the host */
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count, failed, id0;
static uint32_t now;
static g64_ihost *host;
static g64_iclient *player;
static const rb_game_ops *ops;
/* The hash of each final frame of the player's game, by frame, and of the frames' instance. */
static uint64_t hashes[FRAMES];
static int hashInstance[FRAMES];

static void queue(int to, const uint8_t *data, size_t len) {
    packet *p;
    if (count >= MAX_PACKETS || len > sizeof p->data)
        return;
    p = &packets[count++];
    p->at = now + LATENCY;
    p->to = to;
    p->len = len;
    memcpy(p->data, data, len);
}

static void host_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user;
    (void)to;
    queue(0, data, len);
}

static void player_send(void *user, int to, const uint8_t *data, size_t len) {
    (void)user;
    (void)to;
    queue(-1, data, len);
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
            g64_ihost_receive(host, 0, p->data, p->len);
        else if (player)
            g64_iclient_receive(player, p->data, p->len);
    }
    count = kept;
}

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static void on_final(void *user, int instance, uint32_t frame, const void *state) {
    (void)user;
    if (frame < FRAMES) {
        hashes[frame] = ops->hash_state(state);
        hashInstance[frame] = instance;
    }
}

/* One frame of the window: the game runs one frame, with no input. */
static void frame(void) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    deliver();
    g64_ihost_tick(host);
    g64_iclient_step(player, in);
    now++;
}

/* One frame with the controller's buttons and stick. */
static void frame_in(unsigned buttons, int x, int y) {
    rb_input in;
    memset(&in, 0, sizeof in);
    in.present = 1;
    in.buttons = (uint16_t)buttons;
    in.x = (int8_t)x;
    in.y = (int8_t)y;
    deliver();
    g64_ihost_tick(host);
    g64_iclient_step(player, in);
    now++;
}

static void run(int frames) {
    while (frames-- > 0)
        frame();
}

/* Runs until the request is acknowledged and the player has a game, then 40 frames more. */
static void settle(void) {
    int n;
    for (n = 0; n < 2000 && (g64_iclient_cheat_busy(player) || g64_iclient_moving(player) || !g64_iclient_game(player));
         n++)
        frame();
    run(40);
}

static void start(Engine *e, const void *boot, int level, int practice) {
    uint32_t none[16][2];
    memset(none, 0, sizeof none);
    memset(hashes, 0, sizeof hashes);
    count = 0;
    now = 0;
    rb_engine_slots_clear();
    g64_instances_single(1);
    host = g64_ihost_new_with(e, boot, 1, 1u, none, level, DEADLINE, host_send, NULL);
    g64_ihost_set_practice(host, practice);
    player = g64_iclient_new_with(e, boot, 1, 1u, none, 0, level, WINDOW, DEADLINE, player_send, &id0);
    g64_iclient_on_final(player, on_final, NULL);
}

static void stop(void) {
    g64_iclient_free(player);
    player = NULL;
    g64_ihost_free(host);
    host = NULL;
    g64_instances_single(0);
}

static void clean(const char *what) {
    char text[200];
    snprintf(text, sizeof text, "%s: %u desyncs, %s hash checks, %u mismatches", what, g64_iclient_desyncs(player),
             g64_ihost_hash_matches(host) > 20 ? "many" : "few", g64_ihost_hash_mismatches(host));
    check(g64_iclient_desyncs(player) == 0 && g64_ihost_hash_matches(host) > 20 &&
              g64_ihost_hash_mismatches(host) == 0,
          text);
}

/* The game's player in the globals (weemitt's hand.h): lives is its s32 at 0x10. Its offset in RDRAM, and its value. */
/* player.lives (Player in hand.h) at N64 0x80290190: its offset in port_ram, which a poke names. */
#define LIVES_ADDRESS 0x290190u
extern unsigned char port_ram[];
static uint32_t lives_address(void) { return LIVES_ADDRESS; }
static int game_lives(void) {
    G64Inspect v;
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeInspect(&v);
    return v.glove.lives;
}

static void refused(Engine *e, const void *boot) {
    start(e, boot, ATLANTIS1, 0);
    run(200);
    g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 0, 0);
    settle();
    check(rb_engine_slot_level(0) == -1, "a host without practice refuses a save");
    {
        /* The practice menu's ops (milestone 11) too: values, and a save and a load at a frame. */
        uint32_t f = (g64_iclient_frame(player) + 6) & G64_PRACTICE_FRAME_MASK;
        unsigned saves = rb_engine_slot_saves(), loads = rb_engine_slot_loads();
        G64Inspect v;
        g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_LIVES, 7);
        g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_BALL, 1);
        g64_iclient_cheat(player, G64_CHEAT_SAVE_AT, 0, 1 | (int)(f >> 8) << 4, (int)(f & 0xFF));
        settle();
        g64_iclient_cheat(player, G64_CHEAT_LOAD_AT, 0, 1 | (int)(f >> 8) << 4, (int)(f & 0xFF));
        settle();
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeInspect(&v);
        check(v.glove.lives != 7 && G64PracticeHash() == 0 && rb_engine_slot_saves() == saves &&
                  rb_engine_slot_loads() == loads && rb_engine_slot_level(1) == -1,
              "a host without practice refuses the menu's values, its ball controls and saves and loads at a frame");
    }
    {
        /* Milestone 12's ops: every tool and a poke. */
        G64ToolsView t;
        uint32_t lives = lives_address();
        int k;
        for (k = G64_PRACTICE_MOON; k < G64_PRACTICE_WHATS; k++)
            g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, k,
                              k == G64_PRACTICE_ACTION || k == G64_PRACTICE_DIFFICULTY ? 2 : 1);
        settle();
        g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_WRITE, 4), 0, lives, 8);
        g64_iclient_poke(player, 0, G64_POKE_A(1, G64_POKE_FREEZE, 4), 0, lives, 8);
        settle();
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeTools(&t);
        check(G64PracticeHash() == 0 && t.moon == 0 && t.noclip == 0 && t.camera == 0 && t.chaos == 0 &&
                  t.setCount == 0 && t.pokeWrites == 0 && t.pokesRunning == 0 && game_lives() != 8 &&
                  t.difficulty != 2 && t.spawned == 0,
              "a host without practice refuses moon jump, noclip, the camera, chaos, set action, difficulty, spawn "
              "actor and pokes");
    }
    stop();
    /* The same with a host that takes cheats: the practice ops still need practice. */
    start(e, boot, ATLANTIS1, 0);
    g64_ihost_set_cheats(host, 1);
    run(200);
    {
        G64ToolsView t;
        g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_NOCLIP, 3);
        g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_WRITE, 4), 0, lives_address(), 8);
        settle();
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeTools(&t);
        check(t.noclip == 0 && t.pokeWrites == 0 && G64PracticeHash() == 0,
              "a host that takes cheats but not practice refuses noclip and a poke");
    }
    stop();
}

/* The first frame after from whose hash is h, or -1. */
static int find_hash(uint64_t h, int from, int to) {
    int f;
    for (f = from; f < to && f < FRAMES; f++)
        if (hashes[f] == h)
            return f;
    return -1;
}

static void save_load(Engine *e, const void *boot) {
    int saveAt, loadAt, loadFrame, s, k, same = 1, ok;
    unsigned loads;
    char text[200];
    start(e, boot, ATLANTIS1, 1);
    run(300);
    {
        /* The in-game timer counts. */
        float glove[6], ball[3];
        int counts[2];
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeHud(glove, ball, counts);
        check(counts[0] > 0 && counts[1] > 200, "the in-game timer and the level's frames count in a one-player session");
    }
    saveAt = (int)g64_iclient_frame(player);
    g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 1, 0);
    settle();
    check(rb_engine_slot_level(1) == ATLANTIS1 && rb_engine_slot_level(0) == -1, "a save fills its slot, tagged with the level");
    run(200);
    loads = rb_engine_slot_loads();
    loadAt = (int)g64_iclient_frame(player);
    g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 1, 0);
    settle();
    run(100);
    check(rb_engine_slot_loads() == loads + 1, "a load in the slot's level loads it");
    /* The frame the load ran: its hash is one of a frame just after the save. */
    loadFrame = -1;
    s = -1;
    for (k = loadAt; k < loadAt + 60 && s < 0; k++) {
        s = find_hash(hashes[k], saveAt, saveAt + 60);
        loadFrame = k;
    }
    ok = s >= 0;
    for (k = 0; ok && k < 80; k++)
        same &= hashes[loadFrame + k] == hashes[s + k] && hashes[s + k] != 0;
    snprintf(text, sizeof text, "after the load the game runs the frames after the save again, with the same hashes (%s)",
             ok ? "found" : "not found");
    check(ok && same, text);
    check(ok && s - saveAt == loadFrame - loadAt, "the save and the load each act the same number of frames after the request");
    clean("save and load");
    {
        /* Milestone 13: slot 1 through a savestate file into slot 5, then a load of slot 5. The put makes the
           pieces' versions new, as a state from another run has them: the load copies all of it. */
        size_t n = 0, size;
        const uint8_t *bytes = rb_engine_slot_bytes(1, &n);
        uint8_t *file;
        g64_statefile f;
        int put = -1;
        size = g64_statefile_size(n, 0);
        file = bytes && size ? malloc(size) : NULL;
        if (file && g64_statefile_write(G64_STATEFILE_STATE, ATLANTIS1, g64_practice_pack_hash(""), bytes, n, NULL, 0,
                                        file, size) == size &&
            g64_statefile_parse(file, size, &f) == 0)
            put = rb_engine_slot_put(5, f.level, file + f.stateOffset, f.stateSize);
        check(put == 0 && rb_engine_slot_level(5) == ATLANTIS1 && rb_engine_slot_put(6, 10, file, size) == -1,
              "a savestate file fills a slot; bytes that aren't a state don't");
        free(file);
        run(150);
        loads = rb_engine_slot_loads();
        loadAt = (int)g64_iclient_frame(player);
        g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 5, 0);
        settle();
        run(100);
        s = -1;
        for (k = loadAt; k < loadAt + 60 && s < 0; k++) {
            s = find_hash(hashes[k], saveAt, saveAt + 60);
            loadFrame = k;
        }
        ok = s >= 0 && rb_engine_slot_loads() == loads + 1;
        same = 1;
        for (k = 0; ok && k < 80; k++)
            same &= hashes[loadFrame + k] == hashes[s + k] && hashes[s + k] != 0;
        check(ok && same, "the slot from the file loads, and the game runs the frames after the save again");
        clean("a savestate file");
    }
    /* The warp, then a load in another level. */
    g64_iclient_cheat(player, G64_CHEAT_SEND, 0, PIRATES1, 0);
    settle();
    check(g64_iclient_level(player) == PIRATES1 && g64_ihost_level_of(host, 0) == PIRATES1, "the warp sends the player to Pirates 1");
    loads = rb_engine_slot_loads();
    g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 1, 0);
    settle();
    rb_engine_game_enter(g64_iclient_game(player));
    check(rb_engine_slot_loads() == loads && G64Level() == PIRATES1, "a slot doesn't load in another level");
    /* A save in Pirates 1 in slot 1 takes its place. */
    run(300);
    g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 1, 0);
    settle();
    check(rb_engine_slot_level(1) == PIRATES1, "a save replaces the slot's state");
    /* The reset. */
    {
        int before = g64_iclient_instance(player);
        float glove[6], ball[3];
        int counts[2], framesBefore;
        run(200);
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeHud(glove, ball, counts);
        framesBefore = counts[1];
        g64_iclient_cheat(player, G64_CHEAT_RESTART, 0, 0, 0);
        for (k = 0; k < 2000 && (g64_iclient_instance(player) == before || g64_iclient_moving(player) ||
                                 !g64_iclient_game(player));
             k++)
            frame();
        run(5);
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeHud(glove, ball, counts);
        snprintf(text, sizeof text, "the reset starts Pirates 1 again in a new instance (level frames %s)",
                 counts[1] < 20 ? "few" : "many");
        check(g64_iclient_instance(player) != before && g64_iclient_level(player) == PIRATES1 &&
                  G64Level() == PIRATES1 && framesBefore > 200 && counts[1] < 20 && g64_ihost_instances(host) == 1,
              text);
        settle();
        loads = rb_engine_slot_loads();
        g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 1, 0);
        settle();
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeHud(glove, ball, counts);
        check(rb_engine_slot_loads() == loads + 1 && counts[1] > 300, "a slot of the level loads after its reset");
    }
    run(100);
    clean("warp, reset and load");
    stop();
}

/* The window frames of the gate: the game runs a frame when the gate lets it. Returns the frames run. */
static int gated(g64_practice_gate *g, int windowFrames) {
    uint32_t before = g64_iclient_frame(player);
    int n;
    for (n = 0; n < windowFrames; n++) {
        if (g64_practice_gate_run(g))
            frame();
        else
            deliver();
    }
    return (int)(g64_iclient_frame(player) - before);
}

static void advance(Engine *e, const void *boot) {
    g64_practice_gate g;
    char text[200];
    int a, b, c, d, f;
    start(e, boot, ATLANTIS1, 1);
    run(200);
    g64_practice_gate_init(&g);
    a = gated(&g, 60);
    g64_practice_gate_step(&g); /* the first press pauses */
    b = gated(&g, 60);
    g64_practice_gate_step(&g);
    g64_practice_gate_step(&g);
    g64_practice_gate_step(&g);
    c = gated(&g, 60);
    g64_practice_gate_pause(&g, 0);
    g64_practice_gate_slower(&g);
    d = gated(&g, 100);
    g64_practice_gate_slower(&g);
    g64_practice_gate_slower(&g);
    f = gated(&g, 100);
    snprintf(text, sizeof text, "the gate runs %d frames free, %d paused, %d for 3 steps", a, b, c);
    check(a == 60 && b == 0 && c == 3, text);
    snprintf(text, sizeof text, "slow motion runs %d frames of 100 at 1/2 and %d at 1/4", d, f);
    check(d == 50 && f == 25 && g.slow == 4, text);
    g64_practice_gate_slower(&g);
    check(g.slow == 1 && gated(&g, 30) == 30, "slow motion goes round to off");
    run(60);
    clean("frame advance and slow motion");
    stop();
}

static void lag(void) {
    int n = 0, ok = 1;
    ok &= g64_practice_lag_window(&n, 1, 0) == 0 && n == 0;
    ok &= g64_practice_lag_window(&n, 0, 0) == 0 && n == 0;
    ok &= g64_practice_lag_window(&n, 3, 0) == 2 && n == 2;
    ok &= g64_practice_lag_window(&n, 5, 4) == 8 && n == 10;
    ok &= g64_practice_lag_window(&n, 1, 100000) == 1200 && n == 1210;
    n = 0x7FFFFFF0;
    g64_practice_lag_window(&n, 1, 100);
    ok &= n == 0x7FFFFFFF;
    check(ok, "the lag counter counts a frame run late and the frames let go, and stops at its top");
}

/* The game's random step (maths.c, Random), n times. */
static unsigned rng_steps(unsigned s, unsigned n) {
    while (n-- > 0) {
        s = s ^ (s << 1);
        if (!(s & 0x80000000u))
            s++;
        else if (s == 0x80000000u)
            s = 0;
    }
    return s;
}

static void read_rng(unsigned *seed, unsigned *calls, int *mode, unsigned *rule) {
    unsigned changes;
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeRng(seed, calls);
    G64PracticeRngRule(mode, rule, &changes);
}

/* Over frames frames: each frame's seed is the seed it started with, stepped by the frame's calls. With a held
   seed, each frame starts with the held seed; without, with the last frame's. Returns 1 when every frame agrees. */
static int frames_follow(int frames, int held, unsigned hold) {
    unsigned seed, calls, rule, lastSeed, lastCalls;
    int mode, ok = 1, moved = 0;
    read_rng(&lastSeed, &lastCalls, &mode, &rule);
    while (frames-- > 0) {
        frame();
        read_rng(&seed, &calls, &mode, &rule);
        ok &= seed == rng_steps(held ? hold : lastSeed, calls - lastCalls);
        moved |= calls != lastCalls;
        lastSeed = seed;
        lastCalls = calls;
    }
    return ok && moved;
}

static void rng(Engine *e, const void *boot) {
    unsigned seed, calls, rule, held;
    int mode, before;
    char text[200];
    start(e, boot, ATLANTIS1, 0);
    run(200);
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_LOCK, 0);
    settle();
    read_rng(&seed, &calls, &mode, &rule);
    check(mode == G64_RNG_NORMAL, "a host without practice refuses the random number tools");
    stop();

    start(e, boot, ATLANTIS1, 1);
    run(200);
    check(frames_follow(30, 0, 0), "the game's own numbers: each frame goes on from the last one's seed");
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_LOCK, 0);
    settle();
    read_rng(&seed, &calls, &mode, &held);
    check(mode == G64_RNG_LOCK && g64_ihost_practice_rng(host, &rule) == G64_RNG_LOCK && rule == held,
          "Hold: the game and the host's session have the held seed");
    check(frames_follow(40, 1, held), "with the seed held, each frame starts with it");
    /* One call moves the held seed by one step. */
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_STEP, 0);
    settle();
    read_rng(&seed, &calls, &mode, &rule);
    check(mode == G64_RNG_LOCK && rule == rng_steps(held, 1), "One call steps the held seed once");
    held = rule;
    /* A save with the seed held, the rule back to normal, then a load: the session's rule (normal) comes back. */
    g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 2, 0);
    settle();
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_NORMAL, 0);
    settle();
    g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 2, 0);
    settle();
    read_rng(&seed, &calls, &mode, &rule);
    check(mode == G64_RNG_NORMAL && g64_ihost_practice_rng(host, &rule) == G64_RNG_NORMAL,
          "a load keeps the session's random number rule");
    clean("hold, one call and the load");
    /* Level start: the seed now becomes the seed of each level start. A reset takes it. */
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_START, 0);
    settle();
    read_rng(&seed, &calls, &mode, &held);
    check(mode == G64_RNG_START && held != 0x6151Fu, "Level start keeps the seed of that frame");
    before = g64_iclient_instance(player);
    g64_iclient_cheat(player, G64_CHEAT_RESTART, 0, 0, 0);
    {
        int k;
        for (k = 0; k < 2000 && (g64_iclient_instance(player) == before || g64_iclient_moving(player) ||
                                 !g64_iclient_game(player));
             k++)
            frame();
    }
    read_rng(&seed, &calls, &mode, &rule);
    snprintf(text, sizeof text, "the reset's level starts from that seed (%s calls since)", calls > 0 ? "some" : "no");
    check(mode == G64_RNG_START && rule == held && seed == rng_steps(held, calls), text);
    g64_iclient_cheat(player, G64_CHEAT_SEND, 0, PIRATES1, 0);
    settle();
    read_rng(&seed, &calls, &mode, &rule);
    check(g64_iclient_level(player) == PIRATES1 && mode == G64_RNG_START && seed == rng_steps(held, calls),
          "a warp's level starts from that seed too");
    g64_iclient_cheat(player, G64_CHEAT_RNG, 0, G64_RNG_DO_NORMAL, 0);
    settle();
    g64_iclient_cheat(player, G64_CHEAT_RESTART, 0, 0, 0);
    before = g64_iclient_instance(player);
    {
        int k;
        for (k = 0; k < 2000 && (g64_iclient_instance(player) == before || g64_iclient_moving(player) ||
                                 !g64_iclient_game(player));
             k++)
            frame();
    }
    read_rng(&seed, &calls, &mode, &rule);
    check(mode == G64_RNG_NORMAL && seed == rng_steps(0x6151Fu, calls), "Normal: a level starts from the game's seed");
    run(60);
    clean("level start, reset and warp");
    stop();
}

static void finishes(Engine *e, const void *boot) {
    int instance, level, frames, first, k;
    char text[200];
    /* A cheat's send isn't a level's end. */
    start(e, boot, ATLANTIS2, 1);
    run(100);
    g64_iclient_cheat(player, G64_CHEAT_SEND, 0, PIRATES1, 0);
    settle();
    check(g64_ihost_practice_finish(host, &instance, &level, &frames) == 0, "a warp is no level's end");
    stop();
    start(e, boot, ATLANTIS2, 1);
    first = g64_iclient_instance(player);
    for (k = 0; k < FINISH_FRAME + 400 && g64_ihost_practice_finish(host, &instance, &level, &frames) == 0; k++)
        frame();
    snprintf(text, sizeof text, "the host sees Atlantis 2's end once, in its instance, with %s in-game time",
             frames > 0 && frames <= FINISH_FRAME ? "its" : "a wrong");
    check(g64_ihost_practice_finish(host, &instance, &level, &frames) == 1 && instance == first &&
              level == ATLANTIS2 && frames > 0 && frames <= FINISH_FRAME,
          text);
    settle();
    run(50);
    check(g64_ihost_practice_finish(host, &instance, &level, &frames) == 1, "the end counts once");
    stop();
}

enum { PAD_B = 0x4000, PAD_Z = 0x2000, PAD_L = 0x0020 };

static G64TrainerView read_trainers(void) {
    G64TrainerView v;
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeTrainers(&v);
    return v;
}

/* An L mash of presses every gap frames, with the stick held forward, from Atlantis 2's start (the glove holds the
   ball). Returns the run that the trainer saw. */
static G64MashRun mash(Engine *e, const void *boot, int gap, int presses, int *runs) {
    G64TrainerView v;
    int k;
    start(e, boot, ATLANTIS2, 1);
    settle();
    run(60);
    for (k = 0; k < gap * presses; k++)
        frame_in(k % gap == 0 ? PAD_L : 0, 0, 80);
    run(G64_MASH_END + 4);
    v = read_trainers();
    *runs = v.mashRuns;
    run(200);
    clean("the L mash");
    stop();
    return v.mashLast;
}

/* An MBZ-L from Atlantis 2's start: a walk with the ball, B held until the aim, Z on the frame after the aim's first
   frame, and L late frames after its target (a late below 0: no L). Returns the attempt that the trainer saw. */
static G64MbzTry mbz(Engine *e, const void *boot, int late, int *tries) {
    G64TrainerView v;
    int k, zAt = -1, lAt = -1;
    start(e, boot, ATLANTIS2, 1);
    settle();
    run(60);
    for (k = 0; k < 60; k++)
        frame_in(0, 0, 80);
    frame_in(PAD_B, 0, 80);
    /* Each choice reads the trainer after the frame before: the next frame is mbzFrame + 1. */
    for (k = 0; k < G64_MBZ_LONGEST + 10; k++) {
        unsigned b = 0;
        v = read_trainers();
        if (v.mbzOn && v.mbz.aim < 0)
            b |= PAD_B;
        if (v.mbzOn && v.mbz.aim >= 0 && zAt < 0)
            zAt = v.mbzFrame + 1;
        if (zAt >= 0 && v.mbzFrame + 1 == zAt)
            b |= PAD_Z;
        if (v.mbzOn && v.mbz.z >= 0 && lAt < 0 && late >= 0)
            lAt = v.mbz.z + 1 + late;
        if (lAt >= 0 && v.mbzOn && v.mbzFrame + 1 == lAt)
            b |= PAD_L;
        frame_in(b, 0, 80);
    }
    v = read_trainers();
    *tries = v.mbzTries;
    clean("the MBZ-L");
    stop();
    return v.mbzLast;
}

static void trainers(Engine *e, const void *boot) {
    G64MashRun good, slow;
    G64MbzTry t[4];
    int runs, tries[4], k, verdicts = 1;
    char text[200];
    good = mash(e, boot, 2, 15, &runs);
    snprintf(text, sizeof text, "L mash every 2 frames: one run of %d presses, %d on time, grade %d, peak %.2f",
             good.presses, good.onTime, G64MashGrade(&good), good.peak);
    check(runs == 1 && good.presses == 15 && good.onTime == 14 && G64MashGrade(&good) == 2 && good.peak > 10.0f, text);
    slow = mash(e, boot, 4, 8, &runs);
    snprintf(text, sizeof text, "L mash every 4 frames: %d presses, %d on time, grade %d, a lower peak (%.2f)",
             slow.presses, slow.onTime, G64MashGrade(&slow), slow.peak);
    check(runs == 1 && slow.presses == 8 && slow.onTime == 0 && G64MashGrade(&slow) == 0 && slow.peak < good.peak,
          text);
    for (k = 0; k < 4; k++)
        t[k] = mbz(e, boot, k - 1, &tries[k]);
    for (k = 0; k < 4; k++) {
        printf("     MBZ-L with L %s: start %c, aim %d, Z %d, L %d, verdict %d, speed %.2f to %.2f\n",
               k == 0 ? "never" : k == 1 ? "on time" : k == 2 ? "1 late" : "2 late", t[k].start, t[k].aim, t[k].z,
               t[k].l, G64MbzVerdict(&t[k]), t[k].before, t[k].peak);
        verdicts &= tries[k] == 1 && t[k].start == 'B' && t[k].aim >= 0 && t[k].z == t[k].aim + 1;
    }
    check(verdicts && G64MbzVerdict(&t[0]) == 102 && G64MbzVerdict(&t[1]) == 0 && G64MbzVerdict(&t[2]) == 1 &&
              G64MbzVerdict(&t[3]) == 2,
          "MBZ-L: each attempt is seen once, with its aim, its Z and L against its target");
    check(t[1].peak > t[1].before + 3.0f && t[1].peak > t[2].peak && t[1].peak > t[3].peak,
          "MBZ-L: L on time gives the fastest ball");
    {
        /* Line keeper (milestone 13): a walk with the stick held still latches a line, and its end counts. */
        G64TrainerView v;
        int live = 0;
        start(e, boot, ATLANTIS2, 1);
        settle();
        run(60);
        for (k = 0; k < 60; k++) {
            frame_in(0, 30, 70);
            v = read_trainers();
            live |= v.lineLive;
        }
        run(10);
        v = read_trainers();
        snprintf(text, sizeof text, "line keeper: a walk latches its line (%d) and counts once (%d walks, %d frames, "
                 "why %d)", live, v.lineWalks, v.lineLastFrames, v.lineWhy);
        check(live && v.lineWalks == 1 && v.lineLastFrames >= 20, text);
        run(200);
        clean("the line keeper");
        stop();
    }
}

/* The practice menu's tools (milestone 11) through the session: the ten slots, a save and a load at a frame (the
   recordings' way), a recording played back with the same hashes, the Game page's values and the ball controls. */
extern int easyBallControls;
static uint64_t recHashes[FRAMES];

static uint16_t rec_buttons(int k) { return (uint16_t)((k % 9 == 0 ? 0x8000 : 0) | (k % 13 < 4 ? 0x4000 : 0)); }
static int8_t rec_x(int k) { return (int8_t)(k % 40 < 20 ? 70 : -50); }

static void at(int op, int slot, uint32_t f) {
    f &= G64_PRACTICE_FRAME_MASK;
    g64_iclient_cheat(player, op, 0, slot | (int)(f >> 8) << 4, (int)(f & 0xFF));
}

static void menu_tools(Engine *e, const void *boot) {
    uint32_t T, L;
    unsigned saves, loads;
    int k, same = 1, n = 150;
    G64Inspect v;
    char text[160];
    start(e, boot, ATLANTIS1, 1);
    run(300);
    /* The ten slots and the recording's slot. */
    g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 9, 0);
    settle();
    check(rb_engine_slot_level(9) == ATLANTIS1, "slot 10 saves and keeps its level");
    /* A save at a frame: on that frame, and the recording's inputs from it. */
    saves = rb_engine_slot_saves();
    T = g64_iclient_frame(player) + 6;
    at(G64_CHEAT_SAVE_AT, 10, T);
    for (k = 0; g64_iclient_frame(player) < T; k++)
        frame();
    for (k = 0; k < n; k++)
        frame_in(rec_buttons(k), rec_x(k), 0);
    run(20);
    check(rb_engine_slot_saves() == saves + 1 && rb_engine_slot_level(10) == ATLANTIS1,
          "a save at a frame fills the recording's slot");
    memcpy(recHashes, hashes, sizeof hashes);
    run(100);
    /* The playback: a load at a frame, and the recorded inputs from it. */
    loads = rb_engine_slot_loads();
    L = g64_iclient_frame(player) + 6;
    at(G64_CHEAT_LOAD_AT, 10, L);
    while (g64_iclient_frame(player) < L)
        frame();
    for (k = 0; k < n; k++)
        frame_in(rec_buttons(k), rec_x(k), 0);
    run(20);
    check(rb_engine_slot_loads() == loads + 1, "a load at a frame loads the recording's slot");
    for (k = 1; k < n && L + k < FRAMES && T + k < FRAMES; k++)
        same &= hashes[L + k] == recHashes[T + k] && recHashes[T + k] != 0;
    check(same, "the recording plays back with the same hash on every frame as when it was recorded");
    /* A frame that has passed: the host drops the request. */
    saves = rb_engine_slot_saves();
    at(G64_CHEAT_SAVE_AT, 3, g64_iclient_frame(player) - 100);
    settle();
    check(rb_engine_slot_saves() == saves && rb_engine_slot_level(3) == -1, "a save at a frame that has passed is dropped");
    /* The Game page's values and Warp's. */
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_LIVES, 7);
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_GARIBS, 42);
    settle();
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_HEALTH, 2);
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_PICKUP, 9);
    settle();
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeInspect(&v);
    snprintf(text, sizeof text, "lives, garibs, health and a power-up go to the game (%d %d %d, ball %d)", v.glove.lives,
             v.glove.garibs, v.glove.health, v.ball.form);
    check(v.glove.lives == 7 && v.glove.garibs == 42 && v.glove.health == 2 && v.ball.form != 0, text);
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_BALL, 1);
    settle();
    rb_engine_game_enter(g64_iclient_game(player));
    check(easyBallControls == 0 && G64PracticeHash() != 0, "the ball controls change to Normal, and the hash knows it");
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_BALL, 0);
    settle();
    rb_engine_game_enter(g64_iclient_game(player));
    check(easyBallControls == 1, "the ball controls change back to Easy");
    run(100);
    clean("the practice menu's tools");
    stop();
}

/* Milestone 12: the poke's message and event, malformed in each field. */
static void poke_messages(void) {
    static const struct {
        int a, b;
        uint32_t address, value;
        int ok;
    } cases[] = {
        {G64_POKE_A(0, G64_POKE_WRITE, 4), 0, 0x1000, 0xDEADBEEF, 1},
        {G64_POKE_A(3, G64_POKE_FREEZE, 2), 0, 0x7FFFFE, 0xFFFF, 1},
        {G64_POKE_A(7, G64_POKE_RANDOM, 1), G64_POKE_B(8, 5), 0x7FFFFF, 0, 1},
        {G64_POKE_A(2, G64_POKE_FLIP, 4), G64_POKE_B(32, 0), 0x10, 1, 1},
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), 0, 0x7FFFF0, 16, 1},
        {G64_POKE_A(5, G64_POKE_CLEAR, 1), 0, 0, 0, 1},
        {G64_POKE_A(0, G64_POKE_CLEAR_ALL, 1), 0, 0, 0, 1},
        {G64_POKE_A(0, G64_POKE_WRITE, 4), 0, 0x800000, 1, 0},  /* outside RDRAM */
        {G64_POKE_A(0, G64_POKE_WRITE, 4), 0, 0x7FFFFE, 1, 0},  /* misaligned and past the end */
        {G64_POKE_A(0, G64_POKE_WRITE, 2), 0, 0x11, 1, 0},      /* misaligned */
        {G64_POKE_A(0, G64_POKE_WRITE, 1), 0, 0x10, 0x100, 0},  /* a value too large */
        {G64_POKE_A(1, G64_POKE_WRITE, 4), 0, 0x10, 1, 0},      /* a write has no slot */
        {G64_POKE_A(0, G64_POKE_FREEZE, 4), 1, 0x10, 1, 0},     /* a freeze has no bits */
        {G64_POKE_A(0, G64_POKE_RANDOM, 1), G64_POKE_B(9, 0), 0x10, 0, 0}, /* more bits than the size */
        {G64_POKE_A(0, G64_POKE_RANDOM, 4), G64_POKE_B(4, 6), 0x10, 0, 0}, /* no such period */
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), 0, 0x7FFFF0, 17, 0},         /* a range past the end */
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), 0, 0x10, 0, 0},              /* an empty range */
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), 0, 0x10, 65537, 0},          /* too long a range */
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_GLOVE, 0, 0, 1},
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_ACTORS, 0, 0, 1},
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_BALL, 0x10, 0, 0},   /* an actor's flip has no address */
        {G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_REGIONS, 0, 0, 0},  /* no such region */
        {G64_POKE_A(1, G64_POKE_CLEAR_ALL, 1), 0, 0, 0, 0},
        {G64_POKE_A(1, G64_POKE_CLEAR, 1), 0, 4, 0, 0},
        {G64_POKE_A(0, G64_POKE_MODES, 1), 0, 0, 0, 0},
        {0xC0 | (G64_POKE_WRITE << 3), 0, 0x10, 1, 0}, /* size code 3 */
    };
    unsigned i;
    int ok = 1;
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        g64_cheat_msg m, back;
        g64_cheat_event ev, evBack;
        uint8_t d[G64_CHEAT_POKE_MSG_SIZE + 2];
        size_t n;
        memset(&m, 0, sizeof m);
        m.number = 1;
        m.op = G64_CHEAT_POKE;
        m.a = (uint8_t)cases[i].a;
        m.b = (uint8_t)cases[i].b;
        m.address = cases[i].address;
        m.value = cases[i].value;
        n = g64_write_cheat(d, &m);
        ok &= n == G64_CHEAT_POKE_MSG_SIZE && (g64_parse_cheat(d, n, &back) == 0) == cases[i].ok;
        /* A poke in the short form, or with a byte more, never parses. */
        ok &= g64_parse_cheat(d, G64_CHEAT_MSG_SIZE, &back) != 0 && g64_parse_cheat(d, n + 1, &back) != 0;
        memset(&ev, 0, sizeof ev);
        ev.op = G64_CHEAT_POKE;
        ev.players = 1;
        ev.a = m.a;
        ev.b = m.b;
        ev.mask = m.value;
        ev.address = m.address;
        n = g64_write_cheat_event(d, &ev);
        ok &= n == G64_CHEAT_POKE_EVENT_SIZE && (g64_parse_cheat_event(d, n, &evBack) == 0) == cases[i].ok;
        ok &= g64_parse_cheat_event(d, G64_CHEAT_EVENT_SIZE, &evBack) != 0;
        ev.players = 3;
        n = g64_write_cheat_event(d, &ev);
        ok &= g64_parse_cheat_event(d, n, &evBack) != 0;
    }
    check(ok, "a poke's message and event parse with good fields, and never with a bad address, size, value, slot, "
              "bits, period or length");
    {
        /* The new values of the practice op, and one past each. */
        static const int high[] = {1, G64_PRACTICE_NOCLIP_SPEEDS, 2, 3, G64_PRACTICE_ACTIONS - 1, 2};
        int k;
        ok = !g64_practice_value_ok(G64_PRACTICE_WHATS, 0);
        for (k = 0; k < 6; k++)
            ok &= g64_practice_value_ok(G64_PRACTICE_MOON + k, high[k]) &&
                  !g64_practice_value_ok(G64_PRACTICE_MOON + k, high[k] + 1) &&
                  !g64_practice_value_ok(G64_PRACTICE_MOON + k, -1);
        check(ok, "the tools' values are checked against their ranges");
    }
}

static G64Inspect inspect_now(void) {
    G64Inspect v;
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeInspect(&v);
    return v;
}

static G64ToolsView tools_now(void) {
    G64ToolsView t;
    rb_engine_game_enter(g64_iclient_game(player));
    G64PracticeTools(&t);
    return t;
}

static void tool(int what, int value) {
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, what, value);
    settle();
}

/* Milestone 12's tools through the session: moon jump, noclip, the camera's speed, chaos, set action and pokes. */
static void tools(Engine *e, const void *boot) {
    G64Inspect a, b;
    G64ToolsView t;
    float flat;
    int k, lives;
    unsigned count;
    char text[200];
    start(e, boot, ATLANTIS1, 1);
    settle();
    run(200);
    /* Moon jump: L with the stick held up, or controller 2's L (the client's mark). */
    tool(G64_PRACTICE_MOON, 1);
    a = inspect_now();
    for (k = 0; k < 20; k++)
        frame_in(PAD_L, 0, 80);
    b = inspect_now();
    snprintf(text, sizeof text, "moon jump: L with the stick up lifts the glove (%.1f to %.1f)", a.glove.pos[1],
             b.glove.pos[1]);
    check(b.glove.pos[1] > a.glove.pos[1] + 60.0f, text);
    run(80);
    a = inspect_now();
    for (k = 0; k < 20; k++)
        frame_in(G64_PRACTICE_PAD2_L, 0, 0);
    b = inspect_now();
    snprintf(text, sizeof text, "moon jump: controller 2's L lifts the glove (%.1f to %.1f)", a.glove.pos[1],
             b.glove.pos[1]);
    check(b.glove.pos[1] > a.glove.pos[1] + 60.0f, text);
    tool(G64_PRACTICE_MOON, 0);
    run(80);
    a = inspect_now();
    for (k = 0; k < 20; k++)
        frame_in(G64_PRACTICE_PAD2_L, 0, 0);
    b = inspect_now();
    check(b.glove.pos[1] < a.glove.pos[1] + 1.0f, "moon jump off: controller 2's mark does nothing");
    /* Noclip at 8 units a frame: the stick flies forward, D-pad up rises, and the glove stays in the air. */
    tool(G64_PRACTICE_NOCLIP, 3);
    a = inspect_now();
    for (k = 0; k < 30; k++)
        frame_in(0x0800, 0, 80);
    b = inspect_now();
    flat = sqrtf((b.glove.pos[0] - a.glove.pos[0]) * (b.glove.pos[0] - a.glove.pos[0]) +
                 (b.glove.pos[2] - a.glove.pos[2]) * (b.glove.pos[2] - a.glove.pos[2]));
    snprintf(text, sizeof text, "noclip: the glove flies %.0f forward and %.0f up in 30 frames", flat,
             b.glove.pos[1] - a.glove.pos[1]);
    check(flat > 200.0f && b.glove.pos[1] - a.glove.pos[1] > 200.0f, text);
    run(30);
    a = inspect_now();
    check(a.glove.pos[1] > b.glove.pos[1] - 1.0f, "noclip: the glove stays where it flew to");
    tool(G64_PRACTICE_NOCLIP, 0);
    run(20);
    b = inspect_now();
    check(b.glove.pos[1] < a.glove.pos[1] - 10.0f, "noclip off: the glove falls again");
    run(150);
    /* The camera's speed: in the hash while on. */
    tool(G64_PRACTICE_CAMERA, 2);
    t = tools_now();
    check(t.camera == 2 && G64PracticeHash() != 0, "the camera's speed is set, and the hash knows it");
    for (k = 0; k < 60; k++)
        frame_in(0, 0, 80);
    tool(G64_PRACTICE_CAMERA, 0);
    /* Chaos inputs, often: changes come. */
    tool(G64_PRACTICE_CHAOS, 3);
    for (k = 0; k < 600; k++)
        frame_in(k % 10 == 0 ? 0x8000 : 0, k % 80 < 40 ? 60 : -60, 0);
    t = tools_now();
    snprintf(text, sizeof text, "chaos inputs: %u changes in 600 frames", t.chaosCount);
    check(t.chaos == 3 && t.chaosCount > 5, text);
    tool(G64_PRACTICE_CHAOS, 0);
    run(100);
    /* Set action: the jump (2 in the list), then the ball's burst. */
    count = tools_now().setCount;
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_ACTION, 2);
    for (k = 0; k < 200 && tools_now().setCount == count; k++)
        frame();
    a = inspect_now();
    check(tools_now().setCount == count + 1 && a.glove.action == 2, "set action: the glove jumps on the event's frame");
    settle();
    run(60);
    g64_iclient_cheat(player, G64_CHEAT_PRACTICE, 0, G64_PRACTICE_BALL_STATE, 0);
    settle();
    check(tools_now().setCount == count + 2, "set action: the ball's state is set");
    /* Difficulty: the file's, set and set back. */
    k = tools_now().difficulty;
    tool(G64_PRACTICE_DIFFICULTY, 2);
    t = tools_now();
    tool(G64_PRACTICE_DIFFICULTY, k);
    snprintf(text, sizeof text, "difficulty: hard is set (it was %d), and set back", k);
    check(t.difficulty == 2 && tools_now().difficulty == k, text);
    /* Spawn actor: a garib and a pick-up that the level has, and an enemy type the level's banks don't hold. */
    {
        unsigned char fits[G64_SPAWN_KINDS];
        static char names[G64_SPAWN_KINDS][20];
        int missing = -1;
        rb_engine_game_enter(g64_iclient_game(player));
        G64PracticeSpawnList(fits, names);
        for (k = G64_SPAWN_ENEMY; k < G64_SPAWN_KINDS && missing < 0; k++)
            if (!fits[k])
                missing = k;
        tool(G64_PRACTICE_SPAWN, 0);
        tool(G64_PRACTICE_SPAWN, 2);
        t = tools_now();
        snprintf(text, sizeof text, "spawn actor: a garib and an extra life are made (%u), garib fits %d", t.spawned,
                 fits[0]);
        check(fits[0] && fits[2] && t.spawned == 2, text);
        if (missing >= 0)
            tool(G64_PRACTICE_SPAWN, missing);
        snprintf(text, sizeof text, "spawn actor: an enemy the level hasn't (%d) is not made", missing);
        check(missing >= 0 && tools_now().spawned == 2, text);
        run(120);
        /* The first pick-up and the first enemy the level fits, played with input, then saved and loaded. */
        {
            int pick = -1, enemy = -1;
            for (k = G64_SPAWN_PICKUP; k < G64_SPAWN_ENEMY && pick < 0; k++)
                if (fits[k] && k != 2)
                    pick = k;
            for (k = G64_SPAWN_ENEMY; k < G64_SPAWN_KINDS && enemy < 0; k++)
                if (fits[k])
                    enemy = k;
            if (pick >= 0)
                tool(G64_PRACTICE_SPAWN, pick);
            if (enemy >= 0)
                tool(G64_PRACTICE_SPAWN, enemy);
            t = tools_now();
            snprintf(text, sizeof text, "spawn actor: a pick-up (%d, %s) and an enemy (%d, %s) are made (%u)", pick,
                     pick >= 0 ? names[pick] : "-", enemy, enemy >= 0 ? names[enemy] : "-", t.spawned);
            check(pick >= 0 && enemy >= 0 && t.spawned == 4, text);
            for (k = 0; k < 300; k++)
                frame_in(k % 40 < 20 ? 0x8000u : 0, (k / 50) % 2 ? 60 : -60, 30);
            g64_iclient_cheat(player, G64_CHEAT_SAVE_STATE, 0, 3, 0);
            settle();
            run(100);
            g64_iclient_cheat(player, G64_CHEAT_LOAD_STATE, 0, 3, 0);
            settle();
            run(100);
            clean("spawned actors played, saved and loaded");
        }
    }
    run(200);
    /* Pokes: a write, a freeze that holds against a change, its end, a flip and the end of all. */
    g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_WRITE, 4), 0, lives_address(), 8);
    settle();
    check(game_lives() == 8, "a poke writes the lives");
    g64_iclient_poke(player, 0, G64_POKE_A(1, G64_POKE_FREEZE, 4), 0, lives_address(), 3);
    settle();
    tool(G64_PRACTICE_LIVES, 7);
    lives = game_lives();
    t = tools_now();
    check(lives == 3 && t.pokesRunning == 1 && t.poke[1].count > 30, "a frozen poke holds the lives against a change");
    g64_iclient_poke(player, 0, G64_POKE_A(1, G64_POKE_CLEAR, 1), 0, 0, 0);
    settle();
    tool(G64_PRACTICE_LIVES, 7);
    check(game_lives() == 7 && tools_now().pokesRunning == 0, "the poke's end lets the lives change");
    g64_iclient_poke(player, 0, G64_POKE_A(2, G64_POKE_RANDOM, 4), G64_POKE_B(2, 1), lives_address(), 0);
    g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), 0, lives_address(), 1);
    settle();
    lives = game_lives();
    t = tools_now();
    check(lives >= 0 && lives <= 3 && t.flips == 1 && t.lastFlip == lives_address() && t.poke[2].count > 10,
          "a random poke sets the low bits, and a flip flips one bit in its range");
    g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_CLEAR_ALL, 1), 0, 0, 0);
    settle();
    check(tools_now().pokesRunning == 0, "Clear all pokes ends them");
    {
        /* A flip in the glove's actor and one in one of the level's actors: the game picks the byte. */
        extern unsigned char gameHand[] __asm__("hand");
        uint32_t handAt = (uint32_t)(gameHand - port_ram);
        g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_GLOVE, 0, 0);
        settle();
        t = tools_now();
        snprintf(text, sizeof text, "a flip in the glove's actor flips a bit inside it (%u flips, at +0x%X)", t.flips,
                 t.lastFlip - handAt);
        check(t.flips == 2 && t.lastFlip >= handAt && t.lastFlip < handAt + 0xE4 &&
                  !(t.lastFlip < handAt + 0x18 || (t.lastFlip >= handAt + 0x1C && t.lastFlip < handAt + 0x20) || (t.lastFlip >= handAt + 0x2C && t.lastFlip < handAt + 0x30) || t.lastFlip >= handAt + 0xC8),
              text);
        g64_iclient_poke(player, 0, G64_POKE_A(0, G64_POKE_FLIP_ONCE, 1), G64_FLIP_ACTORS, 0, 0);
        settle();
        check(tools_now().flips == 3, "a flip in one of the level's actors");
    }
    clean("practice's tools");
    /* A reset is a new game: the tools start off. */
    tool(G64_PRACTICE_NOCLIP, 2);
    g64_iclient_cheat(player, G64_CHEAT_RESTART, 0, 0, 0);
    settle();
    t = tools_now();
    check(t.noclip == 0 && t.moon == 0, "a reset starts the level with the tools off");
    stop();
}

/* The client's mark for controller 2's L (0x0040) in a session without practice: the game never sees it. */
static uint64_t markHashes[FRAMES];
static void forged_mark(Engine *e, const void *boot) {
    int k, same = 1;
    for (k = 0; k < 2; k++) {
        int f;
        start(e, boot, ATLANTIS1, 0);
        for (f = 0; f < 500; f++)
            frame_in((f % 7 < 3 ? 0x0040 * (unsigned)(k == 0) : 0) | (f % 50 < 5 ? PAD_L : 0), 0, f % 60 < 30 ? 80 : 0);
        run(20);
        if (k == 0)
            memcpy(markHashes, hashes, sizeof hashes);
        stop();
    }
    for (k = 60; k < 480; k++)
        same &= markHashes[k] == hashes[k] && hashes[k] != 0;
    check(same, "the controller 2 mark changes no hash in a session without practice");
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    lag();
    poke_messages();
    if (!rom) {
        printf("skipped: no ROM (practice ROM)\n");
        return failed;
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
    /* The test's level end: every game built from the boot state has it. */
    g64TestExits[0].level = ATLANTIS2;
    g64TestExits[0].frame = FINISH_FRAME;
    g64TestExits[0].player = 0;
    g64TestExits[0].type = 1;
    engine_save(e, boot);
    ops = rb_engine_ops(e);
    refused(e, boot);
    save_load(e, boot);
    advance(e, boot);
    rng(e, boot);
    finishes(e, boot);
    trainers(e, boot);
    menu_tools(e, boot);
    tools(e, boot);
    forged_mark(e, boot);
    rb_engine_slots_clear();
    printf("%s practice's tools keep the game the same on the player's machine and the host's\n", failed ? "FAIL" : "ok  ");
    free(boot);
    engine_free(e);
    return failed;
}
