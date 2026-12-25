/* The game-mode pack Basketball (packs-extra/basketball) with the real game, with the ROM.
 *
 * A host and two or three players run in one process over a simulated network that delays and loses messages, as in
 * hunter.c. The session starts in level 38 without its boss (the canvas), as a pack with bosses=off does. The test
 * adds a few lines to the end of the pack's script: they record the match's events in global variables that the test
 * reads. Every machine runs the same lines.
 *   1. Two players who stand still, on different teams, with bots: a whole game of 3 minutes. The level's first
 *      tip-off waits for the level's start. Both teams score, the ball changes hands at least 6 times, shots and
 *      passes happen, a loose ball never lies longer than 120 frames, and the game ends with a winner. After the end
 *      the ball lies still on the floor.
 *   2. Player 0 plays: a held and released B shoots, A passes. A third player joins during the game and takes a bot's
 *      place on the team with fewer players. Player 1 leaves, and a bot takes their place where their glove was.
 *      Player 0's shoves knock the ball loose, and another than its holder takes it.
 *   3. The mode off: the script in a level other than 38, and another pack's script in level 38. The mode's part of
 *      the hash stays 0.
 *   4. A script stops the match in level 38 and starts it again. While it is off, the bots are gone and every player's
 *      ball is back in the level. The match starts again with its bots.
 *   5. The pack Basketball Sim (packs-extra/basketball-sim): a whole game of four quarters with a late joiner and a
 *      player who leaves during free throws (or after 2000 frames without one). Player 0 plays as in run 2, from a spot
 *      near a sideline, and is off the floor at each release of a held shot. Its C-right beside the other team's ball
 *      handler is a foul. The bots run plays. Each basket's ball is
 *      above the arcade's rim (56) and at most the sim's (70).
 *   6. A Basketball Sim game, then the arcade game in the same session: the script stops the match and starts it with
 *      the arcade's call. The arcade game has the arcade's rules: the sim's state is all 0, no sim event or phase,
 *      the arcade's clocks, and power-ups.
 *   7. Basketball in 5 on 5: player 0 alone with 9 bots (BLUE's fifth among them), two late joiners who take bots'
 *      places, a player who leaves, and a whole game of 3 minutes. While a team holds the ball its entities stand
 *      apart.
 *   8. Basketball Sim in 5 on 5, the same way, with quarters of 1 minute: the plays, fouls, free throws and inbounds.
 *   9. Switching in the arcade: players 0 and 2 on RED with a bot, player 1 on BLUE with two. Player 0 presses C-down
 *      (and once C-up) while RED's bot holds the ball, and takes its place and the ball; the bot takes player 0's
 *      place. The sim's state stays all 0. On defense a
 *      switch brings player 0 nearer the ball. While player 2 holds the ball, player 0's C-down leaves player 2 with the
 *      ball in their place.
 *  10. The same in the sim, and player 0's C-right beside BLUE's ball handler is a foul.
 *  11. The arcade's overtime: two players who stand, one on each team without bots, tie at 0. At 0:00 both go to
 *      their tip-off spots, the ball goes up in the middle, and the clocks start with it. The players' gloves then meet:
 *      player 0 walks at player 1, and they stay 10 or more apart.
 *  12. The sim's free throws after a switch: player 0 is fouled on a shot and presses C-down while the ball flies. They
 *      change places with a bot, and player 0 shoots the free throws.
 *   In runs 1, 2 and 4 to 11 no machine is told of a desync, every hash check of the host matches, frames were run
 *   again, and the mode's part of the hash is set on every machine.
 *   In every run the machines draw views as the window program does, each its own way: machine 0 after every frame,
 *   machine 1 after every third frame, machine 2 never. Each view takes an arena in turn (none, the whole arena, the
 *   arena without its crowd), at another pace on each machine, and another arena is set before each machine's step.
 *   The views' lists differ. The host's hash checks compare each machine's port_hash_ram (and the script's hash), and
 *   they still match. Each view checked (every eighth) leaves port_hash_ram as it found it. The arena's list is built
 *   in each view that drew the match and in no other step; with the mode off nothing calls it.
 *   The machines' scorebugs differ too: each view takes a style in turn (Corner, Bar, Arcade, Retro, Off), at another
 *   pace on each machine, and another style is set before each machine's step. A scorebug is drawn in each view that
 *   drew the match with a style other than Off, and in no other. Machines 0 and 1 each draw the match with every
 *   style and every arena.
 *
 * Usage: hoops ROM. Without a ROM file it prints that it was skipped and exits with 0. make hoops runs it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/bossfree.h"
#include "../../src/client/instances.h"

int G64Level(void);
int G64LuaActive(void);
double G64LuaGlobal(const char *name);
const char *G64HideBoardLine(int line);
int G64PlayerPosition(int p, float *x, float *y, float *z);
int G64BallPosition(int p, float *x, float *y, float *z);
unsigned int G64HoopsHash(void);
int G64HoopsHasBall(int player);
int G64HoopsTeam(int player);
int G64HoopsScore(int team);
int G64HoopsPhase(void);
int G64HoopsTestBall(int *holder, float *x, float *y, float *z);
int G64HoopsTestCount(int which);
int G64HoopsTestSwitches(void);
int G64HoopsTestFouled(void);
int G64HoopsTestEntity(int i, int *team, float *x, float *z);
int G64HoopsRunning(void);
int G64HoopsStyle(void);
int G64HoopsTestSimClear(void);
int G64HoopsClock(void);
int G64HoopsPeriod(void);
int G64HoopsShotClock(void);
void G64SwapPlayer(int player);
int port_game_draw_view(void *tasks, int max);
void G64ArenaSetShow(int show);
void G64ArenaTestCounts(int *views, int *steps);
void G64ArenaSetHud(int style);
int G64ArenaHudViews(void);
void G64HudName(const char *name);
void G64HideView(int player);
unsigned int port_hash_ram(void);

enum { ATLANTIS1 = 10, CANVAS = 38 };
/* G64HoopsTestCount's counts (g64hoops.h). */
enum { SHOTS, PASSES, MAKES, STEALS, BLOCKS, CHANGES, DUNKS, POWERS, PLAYER_SHOTS, PLAYER_PASSES, FUMBLES, COUNTS };
/* The sim's counts, from 11 on. */
enum {
    SIM_OUT = 11, SIM_FOULS, SIM_FTS, SIM_FT_MADE, SIM_PERIODS, SIM_BREAKS, SIM_INBOUNDS, SIM_PICKS, SIM_SHOT_MAX,
    SIM_TIPS, SIM_PNR, SIM_GIVEGO, SIM_POST, SIM_ISO, SIM_HELPS, SIM_SWITCHES
};
/* G64HoopsTestStat's counts for each team (g64hoops.c): shots and makes by band (dunk, under 40, 40 to 100, a longer
   two, a three), free throws, rebounds, turnovers, possessions, fouls, and the bots' chances in thousandths. */
enum { BANDS = 5 };
enum { ST_FGA = 0, ST_FGM = BANDS, ST_FTA = 2 * BANDS, ST_FTM, ST_OREB, ST_DREB, ST_TOV, ST_POSS, ST_FOULS, ST_CHOSE,
       ST_RELEASE, ST_DRAWN, ST_COUNT };
int G64HoopsTestStat(int team, int k);
void G64HoopsTestBench(int on);
/* The ball's states, and the module's entities: players 0 to 15, then each team's 4 bots, then each team's fifth bot
   (5 on 5). */
enum { HELD, FLIGHT, LOOSE, DEAD };
#define BOT0 16
#define BOTS_TEAM 4
#define FIFTH0 24
#define ENTS 26
#define STALL 120

#define PLAYERS 3
#define LATENCY 2
#define LOSS 30 /* per 1000 messages */
#define MAX_PACKETS 8192
#define DEADLINE 4
#define WINDOW 32
#define SEED 0x5EED1234u
static uint32_t seed = SEED;
static int noViews, benched;

typedef struct {
    uint32_t at;
    int to; /* a player, or -1 for the host */
    int from;
    size_t len;
    uint8_t data[1400];
} packet;

static packet packets[MAX_PACKETS];
static int count;
static uint32_t now, rng = 24680;
static g64_ihost *host;
static g64_iclient *player[PLAYERS];
static int ids[PLAYERS];
static int failed;
/* The level every game starts in, and whether the boss arenas are without their bosses (a pack with bosses=off). */
static int startLevel = CANVAS, bossesOff = 1;
/* With playing set, player 0 plays (run 2). Otherwise every player stands. */
static int playing;
/* Run 9: buttons a player presses in their next frame (press), and player 2 who presses A every 20 frames (calling):
   a call for a pass from a teammate. */
static unsigned press[PLAYERS];
static int calling;
/* Run 11: player 0 walks at player 1. */
static int walkInto;
/* Run 12: player 0 shoots from 80 to 170 in front of the rim, where the defenders stand. */
static int closeShots;
/* What machine 0's game showed, frame by frame: the longest time a loose ball lay, in frames. */
static int looseNow, looseMax;
/* The sim's baskets in machine 0's game: how many, and the ball's lowest and highest place in the frame of each (it
   has just gone down through the rim). Only a rise of 2 or more counts, which leaves out a free throw's point. */
static int basketScore = -1, baskets, andOnes;
static float basketLow, basketHigh;

static int in_game(int p);

/* The views each machine draws, as the window program does after its frames (netplay.c): machine 0 after every
   frame, machine 1 after every third frame, machine 2 never. Each machine's arena changes from view to view, through
   none, the whole arena and the arena without its crowd. A view's draw goes back afterwards. Its lists differ from
   machine to machine; the hash must not. viewsBuilt counts the views that drew the match, which each build the
   arena's list. viewsDrawn counts all views. Every eighth view is checked (viewsChecked), and viewsKept counts those
   after which port_hash_ram was as before the view. */
static Engine *viewEngine;
static void *viewState;
static int viewsBuilt, arenaViews0, arenaSteps0, viewsDrawn, viewsChecked, viewsKept;
/* The scorebug (g64hoopshud.c): each machine's style changes from view to view, through Corner, Bar, Arcade, Retro
   and Off, and another style is set before each machine's step. hudWanted counts the views that drew the match with a
   scorebug; G64ArenaHudViews counts the views that drew one. */
static int hudWanted, hudViews0;
/* For machines 0 and 1: the styles (a bit per style) and the arenas (a bit per arena) of their views that drew the
   match. */
static int stylesSeen[2], showsSeen[2];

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

/* Player 0 when it plays: with the ball it passes at once on every other possession. On the others it runs to a spot
   115 in front of the rim it attacks (outside the dunk's reach), then holds B for 8 frames and lets go: a shot from
   the meter. In the sim the spot is 60 in front of the rim and 135 toward a sideline. Without the ball it runs to the ball and taps B while another holds it: a steal, or a call for the pass.
   A held shot is one that the players' count of shots shows within 4 frames after B is let go. */
static int simReleases, simAirReleases, releasedAir;
static int hadBall, possessions, bHeld, shotsAtHold, releasedAt = -1, heldShots;

static rb_input play(uint32_t f) {
    rb_input in;
    float x = 0, y = 0, z = 0, bx = 0, by = 0, bz = 0, tx, tz, dx, dz, d, rimX;
    int holder = -1, have, team;
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (!in_game(0) || !G64PlayerPosition(0, &x, &y, &z) || (team = G64HoopsTeam(0)) < 0)
        return in;
    G64HoopsTestBall(&holder, &bx, &by, &bz);
    have = G64HoopsHasBall(0);
    if (have && !hadBall) {
        possessions++;
        bHeld = 0;
    }
    hadBall = have;
    if (releasedAt >= 0 && (int)f - releasedAt <= 4 && G64HoopsTestCount(PLAYER_SHOTS) > shotsAtHold) {
        heldShots++;
        /* The sim: a release that shot (an inbounder's B shoots nothing). releasedAir is 1 or 0 for the glove off the
           floor at the release, -1 for no count. */
        if (releasedAir >= 0) {
            simReleases++;
            simAirReleases += releasedAir;
        }
        releasedAt = -1;
    } else if (releasedAt >= 0 && (int)f - releasedAt > 4) {
        releasedAt = -1;
    }
    if (getenv("HOOPS_DEBUG") && f % 25 == 0)
        printf("  f%u p0 %.0f %.0f %.0f team %d ball %d holder %d at %.0f %.0f %.0f phase %d\n", f, x, y, z, team,
               G64HoopsTestBall(&holder, &bx, &by, &bz), holder, bx, by, bz, G64HoopsPhase());
    rimX = team == 0 ? 282.0f : -282.0f;
    if (have) {
        tx = rimX - (team == 0 ? 115.0f : -115.0f);
        tz = 1300.0f;
        /* The sim: the spot is near the sideline, and long misses there go out of bounds. */
        if (G64HoopsStyle() == 1) {
            tx = rimX - (team == 0 ? 60.0f : -60.0f);
            tz = 1300.0f + 150.0f;
        }
        if (closeShots) {
            tx = rimX - (team == 0 ? 1.0f : -1.0f) * (80.0f + 30.0f * (float)(possessions / 2 % 4));
            tz = 1300.0f;
        }
    } else {
        tx = bx;
        tz = bz;
    }
    dx = tx - x;
    dz = tz - z;
    d = dx * dx + dz * dz;
    if (d > 16.0f && !(have && bHeld)) {
        float l = sqrtf(d);
        in.x = (signed char)(dx / l * 70.0f);
        in.y = (signed char)(-dz / l * 70.0f);
    }
    if (have) {
        if (possessions % 2 == 1) {
            if (f % 10 == 5)
                in.buttons |= 0x8000; /* A: a pass */
        } else {
            float rx = rimX - x, rz = 1300.0f - z;
            if (bHeld || (d < 400.0f && rx * rx + rz * rz > (closeShots ? 40.0f * 40.0f : 100.0f * 100.0f))) {
                if (bHeld == 0)
                    shotsAtHold = G64HoopsTestCount(PLAYER_SHOTS);
                if (bHeld < 8)
                    in.buttons |= 0x4000; /* B held: the meter */
                else if (bHeld == 8)
                    releasedAt = (int)f;
                /* The sim: the glove is off the floor when B is let go (the glove stands at 13). */
                if (bHeld == 8)
                    releasedAir = G64HoopsStyle() == 1 && G64HoopsPhase() != 6 ? y > 15.0f : -1;
                bHeld++;
            }
        }
    } else if (holder >= 0 && f % 12 == 0) {
        in.buttons |= 0x8000; /* A: a steal from an opponent, or a call for a teammate's pass */
    } else if (holder >= 0 && f % 12 == 6) {
        int ht;
        float hx, hz;
        /* C-right beside an opponent who holds the ball: a shove, or in the sim a foul. */
        if (G64HoopsTestEntity(holder, &ht, &hx, &hz) && ht != team && (hx - x) * (hx - x) + (hz - z) * (hz - z) < 24.0f * 24.0f)
            in.buttons |= 0x0001;
    }
    return in;
}

/* A player who stands. Player 1's stick moves a little inside the game's dead zone: the glove stays still, but the
   other machines' guesses about it are sometimes wrong, and the games go back and run frames again. */
static rb_input controller(int p, uint32_t f) {
    rb_input in;
    if (playing && p == 0) {
        in = play(f);
        in.buttons |= (uint16_t)press[0];
        press[0] = 0;
        return in;
    }
    memset(&in, 0, sizeof in);
    in.present = 1;
    if (walkInto && p == 0) {
        float x0, y0, z0, x1, y1, z1, d;
        if (in_game(0) && G64PlayerPosition(0, &x0, &y0, &z0) && G64PlayerPosition(1, &x1, &y1, &z1)) {
            d = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
            if (d > 1.0f) {
                in.x = (signed char)((x1 - x0) / d * 70.0f);
                in.y = (signed char)(-(z1 - z0) / d * 70.0f);
            }
        }
    }
    if (p == 1)
        in.x = (int8_t)((f / 13) % 2 ? 3 : -3);
    if (calling && p == 2 && f % 20 == 0)
        in.buttons |= 0x8000;
    in.buttons |= (uint16_t)press[p];
    press[p] = 0;
    return in;
}

/* After each frame: how long the ball has been loose in machine 0's game. */
static void watch(void) {
    int holder;
    float x, y, z;
    if (!in_game(0))
        return;
    /* HOOPS_TRACE=1 prints machine 0's match after each frame: the mode's hash, the ball and every entity. Two builds
       compare their traces. */
    if (getenv("HOOPS_TRACE")) {
        int k, t, kind;
        float ex, ez;
        kind = G64HoopsTestBall(&holder, &x, &y, &z);
        printf("T %u %08x %d %d %a %a %a", now, G64HoopsHash(), kind, holder, x, y, z);
        for (k = 0; k < ENTS; k++)
            if ((kind = G64HoopsTestEntity(k, &t, &ex, &ez)) != 0)
                printf(" %d:%d:%d:%a:%a", k, kind, t, ex, ez);
        printf("\n");
    }
    if (G64HoopsStyle() == 1) {
        int sum = G64HoopsScore(0) + G64HoopsScore(1);
        if (basketScore >= 0 && sum >= basketScore + 2) {
            G64HoopsTestBall(&holder, &x, &y, &z);
            /* An and-one's free throw puts the ball on the floor in the frame of the basket. */
            if (y < 10.0f) {
                andOnes++;
            } else {
                if (baskets++ == 0 || y < basketLow)
                    basketLow = y;
                if (baskets == 1 || y > basketHigh)
                    basketHigh = y;
            }
        }
        basketScore = sum;
    } else {
        basketScore = -1;
    }
    if (G64HoopsTestBall(&holder, &x, &y, &z) == LOOSE && G64HoopsPhase() >= 1) {
        if (++looseNow > looseMax)
            looseMax = looseNow;
    } else {
        looseNow = 0;
    }
}

static void run(int frames) {
    int p;
    while (frames-- > 0) {
        deliver();
        /* The bench lives in the game's state: each machine's loaded state gets it again. */
        if (benched)
            G64HoopsTestBench(1);
        g64_ihost_tick(host);
        for (p = 0; p < PLAYERS; p++)
            if (player[p]) {
                /* A step never reads the style or the arena: a different one on each machine changes nothing. */
                G64ArenaSetHud((p * 3 + now) % 5);
                G64ArenaSetShow((p + now) % 3);
                if (benched)
                    G64HoopsTestBench(1);
                g64_iclient_step(player[p], controller(p, g64_iclient_frame(player[p])));
            }
        now++;
        watch();
        for (p = 0; p < 2; p++)
            if (viewState && !noViews && (p == 0 || now % 3 == 0) && in_game(p)) {
                static uint64_t tasks[16 * 4];
                int style = p == 0 ? (now / 7) % 5 : (now / 11 + 2) % 5;
                int show = p == 0 ? (now / 5 + 1) % 3 : (now / 13 + 2) % 3;
                /* The hash of all memory is slow: every eighth view checks it. */
                int checked = viewsDrawn % 8 == 0;
                unsigned before = checked ? port_hash_ram() : 0;
                engine_save(viewEngine, viewState);
                viewsBuilt += G64HoopsRunning() != 0;
                hudWanted += G64HoopsRunning() != 0 && style != 0;
                if (G64HoopsRunning()) {
                    stylesSeen[p] |= 1 << style;
                    showsSeen[p] |= 1 << show;
                }
                G64SwapPlayer(p);
                G64ArenaSetShow(show);
                /* As netplay.c does before a view: the style, the event's name, and the legend. */
                G64ArenaSetHud(style);
                G64HudName(p == 0 ? "HOSTY" : "JOINER");
                G64HideView(p);
                port_game_draw_view(tasks, 16);
                engine_load(viewEngine, viewState);
                viewsDrawn++;
                viewsChecked += checked;
                viewsKept += checked && port_hash_ram() == before;
            }
        /* The game that the checks after run read is machine 0's, as watch left it. */
        in_game(0);
    }
}

/* The arena's lists since the run's start: built in the views that drew the match (all but at most 1) and in no
   other draw, and the other steps' calls go to the list that does nothing (on is 1). With the mode off there are no
   calls at all. */
static void arena_counted(const char *what, int on) {
    char text[240];
    int views, steps;
    G64ArenaTestCounts(&views, &steps);
    views -= arenaViews0;
    steps -= arenaSteps0;
    snprintf(text, sizeof text, "%s: the arena's list is built in %d of the %d views that drew the match, and %s", what,
             views, viewsBuilt, on ? (steps > 0 ? "the steps call the empty list" : "no step calls it")
             : (steps == 0 ? "no step calls it" : "steps call it"));
    /* In each run one view draws the match but builds no list: the first, in the match's first frame. */
    check(views <= viewsBuilt && views + 1 >= viewsBuilt
              && (on ? viewsBuilt > 0 && steps > 0 : viewsBuilt == 0 && steps == 0), text);
    snprintf(text, sizeof text, "%s: port_hash_ram is as before the view after %d of the %d views checked", what,
             viewsKept, viewsChecked);
    check(viewsKept == viewsChecked && viewsChecked > 0, text);
}

/* The scorebugs since the run's start: drawn in each view that drew the match with a style other than Off (all but
   at most 1, as the arena's list), and in no other. */
static void hud_counted(const char *what, int on) {
    char text[240];
    int views = G64ArenaHudViews() - hudViews0;
    snprintf(text, sizeof text, "%s: a scorebug is drawn in %d of the %d views that drew the match with one", what,
             views, hudWanted);
    check(views <= hudWanted && views + 1 >= hudWanted && (on ? hudWanted > 0 : hudWanted == 0 && views == 0), text);
    if (on) {
        snprintf(text, sizeof text, "%s: machines 0 and 1 drew the match with every style and every arena", what);
        check(stylesSeen[0] == 31 && stylesSeen[1] == 31 && showsSeen[0] == 7 && showsSeen[1] == 7, text);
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
    g64_instances_canvas(0, seed);
    memset(none, 0, sizeof none);
    count = 0;
    now = 0;
    viewsBuilt = 0;
    viewsDrawn = viewsChecked = viewsKept = 0;
    hudWanted = 0;
    stylesSeen[0] = stylesSeen[1] = showsSeen[0] = showsSeen[1] = 0;
    hudViews0 = G64ArenaHudViews();
    G64ArenaTestCounts(&arenaViews0, &arenaSteps0);
    looseNow = looseMax = 0;
    hadBall = possessions = bHeld = heldShots = 0;
    releasedAt = -1;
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
    check(desyncs == 0 && g64_ihost_hash_matches(host) > 20 && g64_ihost_hash_mismatches(host) == 0 && again > 0,
          text);
    arena_counted(what, 1);
    hud_counted(what, 1);
}

/* Every machine's game: in the canvas, with the mode's part of the hash set (set 1) or 0 (set 0). */
static void hashed(const char *name, int level, int set) {
    char text[240], hashes[64] = "";
    int p, ok = 1, n = 0;
    for (p = 0; p < PLAYERS; p++) {
        unsigned h;
        if (!player[p])
            continue;
        ok &= in_game(p) && G64LuaActive() && G64Level() == level;
        h = ok ? G64HoopsHash() : 1;
        ok &= set ? h != 0 : h == 0;
        n += snprintf(hashes + n, sizeof hashes - (size_t)n, "%s%08x", n ? " " : "", h);
    }
    snprintf(text, sizeof text, "%s: every game is in level %d and holds the mode's part of the hash %s (%s)", name,
             level, set ? "set" : "at 0", hashes);
    check(ok, text);
}

/* The number of bots of a team in machine 0's game. */
static int bots(int team) {
    int k, n = 0, t;
    float x, z;
    for (k = BOT0 + team * BOTS_TEAM; k < BOT0 + (team + 1) * BOTS_TEAM; k++)
        n += G64HoopsTestEntity(k, &t, &x, &z) == 2;
    n += G64HoopsTestEntity(FIFTH0 + team, &t, &x, &z) == 2;
    return n;
}

/* The test's lines: the events the script sees, the phase and the players' teams. */
static const char testLines[] =
    "\ntestKinds, testEvents, testLastAt, testOver, testPhase = 0, 0, -1, 0, 0\n"
    "testTeam0, testTeam1, testTeam2 = -1, -1, -1\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local k, p, t, v, at = game.hoops_event()\n"
    "  if k ~= 0 and at ~= testLastAt then\n"
    "    testLastAt = at\n"
    "    testEvents = testEvents + 1\n"
    "    testKinds = testKinds | (1 << k)\n"
    "    if k == 9 then testOver = testOver + 1 end\n"
    "  end\n"
    "  testPhase = game.hoops_phase()\n"
    "  testTeam0, testTeam1, testTeam2 = game.hoops_team(0), game.hoops_team(1), game.hoops_team(2)\n"
    "end\n";

static const char script[] = "packs-extra/basketball/script.lua";

/* Run 1: two players who stand, and bots, for a whole game. */
static void idle_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, c[COUNTS], k;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    run(60);
    {
        int holder;
        float x, y, z;
        in_game(0);
        snprintf(text, sizeof text, "the level's first tip-off waits for the level's start: the phase is %d at frame 60",
                 G64HoopsPhase());
        check(G64HoopsPhase() == 1 && G64HoopsTestBall(&holder, &x, &y, &z) == DEAD, text);
    }
    run(40);
    in_game(0);
    snprintf(text, sizeof text,
             "two players stand: player 0 is on team %.0f and player 1 on team %.0f; RED has %d bots and BLUE %d; "
             "the phase is %.0f",
             G64LuaGlobal("testTeam0"), G64LuaGlobal("testTeam1"), bots(0), bots(1), G64LuaGlobal("testPhase"));
    check(G64LuaGlobal("testTeam0") == 0 && G64LuaGlobal("testTeam1") == 1 && bots(0) == 2 && bots(1) == 2 &&
              G64LuaGlobal("testPhase") >= 1,
          text);
    for (frames = 100; frames < 9000 && !(in_game(0) && G64LuaGlobal("testOver") >= 1); frames += 10)
        run(10);
    run(10);
    in_game(0);
    for (k = 0; k < COUNTS; k++)
        c[k] = G64HoopsTestCount(k);
    snprintf(text, sizeof text,
             "a game of 3 minutes ends after %d frames: RED %d, BLUE %d; %d shots, %d passes, %d makes, %d dunks, "
             "%d steals, %d blocks, %d power-ups, %d changes of hands; a loose ball lay at most %d frames; events "
             "%.0f (kinds %04x); board [%s] [%s]",
             frames, G64HoopsScore(0), G64HoopsScore(1), c[SHOTS], c[PASSES], c[MAKES], c[DUNKS], c[STEALS],
             c[BLOCKS], c[POWERS], c[CHANGES], looseMax, G64LuaGlobal("testEvents"),
             (unsigned)G64LuaGlobal("testKinds"), G64HideBoardLine(0), G64HideBoardLine(1));
    check(G64LuaGlobal("testOver") >= 1 && G64HoopsScore(0) > 0 && G64HoopsScore(1) > 0 && c[SHOTS] > 0 &&
              c[PASSES] > 0 && c[MAKES] > 0 && c[CHANGES] >= 6 && looseMax <= STALL &&
              ((unsigned)G64LuaGlobal("testKinds") & (1u << 9)) && strncmp(G64HideBoardLine(0), "RED ", 4) == 0 &&
              strstr(G64HideBoardLine(1), " WINS") != NULL &&
              c[PLAYER_SHOTS] == 0 && c[PLAYER_PASSES] == 0,
          text);
    {
        /* After the end: the ball lies still on the floor. */
        int holder, state, phase;
        float x0, y0, z0, x1, y1, z1;
        in_game(0);
        phase = G64HoopsPhase();
        G64HoopsTestBall(&holder, &x0, &y0, &z0);
        run(20);
        in_game(0);
        state = G64HoopsTestBall(&holder, &x1, &y1, &z1);
        snprintf(text, sizeof text,
                 "after the game's end the ball lies still: phase %d, state %d, at %.1f %.1f %.1f, then %.1f %.1f %.1f",
                 phase, state, x0, y0, z0, x1, y1, z1);
        check(phase == 4 && G64HoopsPhase() == 4 && state == DEAD && y0 == 9.0f && x0 == x1 && y0 == y1 && z0 == z1,
              text);
    }
    hashed("two players who stand", CANVAS, 1);
    clean("Basketball with two players who stand");
    stop(e, rom, romSize);
}

/* Run 2: player 0 shoots and passes; player 2 joins; player 1 leaves. */
static void players_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, team2, redBots, blueBots, k, t, near = 0;
    float lx = 0, lz = 0, x, z, best = 1e9f;
    playing = 1;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    for (frames = 0; frames < 3000 && !(in_game(0) && heldShots >= 1 && G64HoopsTestCount(PLAYER_PASSES) >= 1);
         frames += 10)
        run(10);
    in_game(0);
    snprintf(text, sizeof text,
             "player 0 plays: after %d frames, %d possessions, %d shots from a held and released B, %d passes with A",
             frames, possessions, heldShots, G64HoopsTestCount(PLAYER_PASSES));
    check(heldShots >= 1 && G64HoopsTestCount(PLAYER_PASSES) >= 1, text);
    /* Player 2 joins: the teams have one player each, so player 2 goes to RED in a bot's place. */
    join(e, boot, 2, 3u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(2) >= 0); frames += 10)
        run(10);
    run(60);
    in_game(0);
    team2 = G64HoopsTeam(2);
    redBots = bots(0);
    blueBots = bots(1);
    snprintf(text, sizeof text,
             "player 2 joins on team %d (script: %.0f) after %d frames and takes a bot's place: RED has %d bots, BLUE "
             "%d",
             team2, G64LuaGlobal("testTeam2"), frames, redBots, blueBots);
    check(team2 == 0 && G64LuaGlobal("testTeam2") == 0 && redBots == 1 && blueBots == 2, text);
    run(300);
    /* Player 1 leaves: a bot comes in their place. */
    in_game(0);
    G64HoopsTestEntity(1, &t, &lx, &lz);
    g64_ihost_drop(host, 1);
    g64_iclient_free(player[1]);
    player[1] = NULL;
    for (frames = 0; frames < 400 && !(in_game(0) && bots(1) == 3); frames++)
        run(1);
    in_game(0);
    for (k = BOT0 + BOTS_TEAM; k < BOT0 + 2 * BOTS_TEAM; k++) {
        int tt;
        if (G64HoopsTestEntity(k, &tt, &x, &z) == 2) {
            float d = (x - lx) * (x - lx) + (z - lz) * (z - lz);
            if (d < best)
                best = d;
        }
    }
    near = best < 80.0f * 80.0f;
    snprintf(text, sizeof text,
             "player 1 leaves: after %d frames BLUE has %d bots and player 1 no team (%d); a bot is %.0f from where "
             "player 1's glove stood",
             frames, bots(1), G64HoopsTeam(1), sqrtf(best));
    check(bots(1) == 3 && G64HoopsTeam(1) == -1 && near, text);
    run(600);
    in_game(0);
    snprintf(text, sizeof text,
             "the game goes on: RED %d, BLUE %d; %d shots, %d passes, %d changes of hands; player 0's own shots %d "
             "(%d held) and passes %d; a loose ball lay at most %d frames",
             G64HoopsScore(0), G64HoopsScore(1), G64HoopsTestCount(SHOTS), G64HoopsTestCount(PASSES),
             G64HoopsTestCount(CHANGES), G64HoopsTestCount(PLAYER_SHOTS), heldShots, G64HoopsTestCount(PLAYER_PASSES),
             looseMax);
    check(G64HoopsScore(0) + G64HoopsScore(1) > 0 && looseMax <= STALL, text);
    snprintf(text, sizeof text, "player 0's shoves: %d balls knocked loose went to another than their holder",
             G64HoopsTestCount(FUMBLES));
    check(G64HoopsTestCount(FUMBLES) >= 1, text);
    hashed("player 0 plays, a player joins and one leaves", CANVAS, 1);
    clean("Basketball with a player who plays, a late joiner and a player who leaves");
    playing = 0;
    stop(e, rom, romSize);
}

/* Run 3: the mode off. */
static void mode_off(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    playing = 0;
    /* The pack's script in Atlantis 1: it turns the mode off. */
    bossesOff = 0;
    startLevel = ATLANTIS1;
    if (!start(e, boot, PLAYERS, 3u, script, testLines))
        return;
    run(300);
    in_game(0);
    check(G64LuaGlobal("testPhase") == 0 && G64HoopsPhase() == 0,
          "the basketball script in Atlantis 1: the match is off");
    hashed("the basketball script in Atlantis 1", ATLANTIS1, 0);
    arena_counted("the basketball script in Atlantis 1", 0);
    hud_counted("the basketball script in Atlantis 1", 0);
    stop(e, rom, romSize);
    /* Another pack's script in the canvas. */
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, "packs-extra/hunter-1/script.lua", ""))
        return;
    run(300);
    hashed("the script of Hunter 1 in the canvas", CANVAS, 0);
    arena_counted("the script of Hunter 1 in the canvas", 0);
    hud_counted("the script of Hunter 1 in the canvas", 0);
    stop(e, rom, romSize);
}

/* Run 4: the script stops the match in level 38 for a while, then starts it again. */
static const char stopLines[] =
    "\nlocal stopFrame = on_frame\n"
    "function on_frame()\n"
    "  stopFrame()\n"
    "  local f = game.frame()\n"
    "  if f >= 400 and f < 700 then game.hoops(false) end\n"
    "end\n";

static void stop_start(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int p, ballsBack = 1, bots0, phase;
    float x, y, z, bx, by, bz;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, stopLines))
        return;
    run(300);
    in_game(0);
    bots0 = bots(0) + bots(1);
    hashed("the match before a stop", CANVAS, 1);
    run(250);
    in_game(0);
    phase = G64HoopsPhase();
    for (p = 0; p < 2; p++)
        ballsBack &= G64BallPosition(p, &bx, &by, &bz) && G64PlayerPosition(p, &x, &y, &z) && by > -1000.0f &&
                     (bx - x) * (bx - x) + (bz - z) * (bz - z) < 80.0f * 80.0f;
    snprintf(text, sizeof text,
             "the script stops the match: %d bots before, %d after; the phase is %d; both players' balls are back "
             "beside their gloves: %d",
             bots0, bots(0) + bots(1), phase, ballsBack);
    check(bots0 == 4 && bots(0) + bots(1) == 0 && phase == 0 && ballsBack, text);
    run(300);
    in_game(0);
    snprintf(text, sizeof text, "the script starts the match again: the phase is %d, with %d bots",
             G64HoopsPhase(), bots(0) + bots(1));
    check(G64HoopsPhase() >= 1 && bots(0) + bots(1) == 4, text);
    hashed("the match started again", CANVAS, 1);
    clean("Basketball stopped and started again");
    stop(e, rom, romSize);
}

/* Run 5: the Basketball Sim pack. Quarters of 1 minute (the test's lines answer the option QUARTER LENGTH with 1),
   fouls on. Two players stand, bots fill the teams, and a third player joins at frame 1500. The game goes to its
   end within 20000 frames: four periods and three breaks, a shot clock of at most 400, no power-ups, no hot streak,
   no shove. At least 20 shots (the players who stand take none), with a quarter to 70 percent made. Balls go out of
   bounds, fouls are called and free throws are shot. The late joiner's first frame has the sim's style. */
static const char simScript[] = "packs-extra/basketball-sim/script.lua";
static const char simLines[] =
    "\ntestKinds, testEvents, testLastAt, testOver, testPhase = 0, 0, -1, 0, 0\n"
    "testMaxPeriod, testFtFrames, testBreaks, testLastPhase, testMaxShot = 0, 0, 0, 0, 0\n"
    "local testOption = game.option\n"
    "game.option = function(i, ...)\n"
    "  if i == 0 then return 1 end\n"
    "  return testOption(i, ...)\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrame()\n"
    "  local k, p, t, v, at = game.hoops_event()\n"
    "  if k ~= 0 and at ~= testLastAt then\n"
    "    testLastAt = at\n"
    "    testEvents = testEvents + 1\n"
    "    testKinds = testKinds | (1 << k)\n"
    "    if k == 9 then testOver = testOver + 1 end\n"
    "  end\n"
    "  local ph = game.hoops_phase()\n"
    "  if ph == 6 then testFtFrames = testFtFrames + 1 end\n"
    "  if ph == 7 and testLastPhase ~= 7 then testBreaks = testBreaks + 1 end\n"
    "  testLastPhase = ph\n"
    "  testPhase = ph\n"
    "  if game.hoops_period() > testMaxPeriod then testMaxPeriod = game.hoops_period() end\n"
    "  if game.hoops_shot_clock() > testMaxShot then testMaxShot = game.hoops_shot_clock() end\n"
    "end\n";

static void sim_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[600];
    int frames, c[COUNTS], k, joinStyle = -1, joinPeriod = -1, leftAt, plays;
    playing = 1;
    simReleases = simAirReleases = 0;
    basketScore = -1;
    baskets = 0;
    andOnes = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, simScript, simLines))
        return;
    run(100);
    in_game(0);
    snprintf(text, sizeof text, "the sim: the style is %d and the period %d at frame 100, with %d and %d bots",
             G64HoopsStyle(), G64HoopsPeriod(), bots(0), bots(1));
    check(G64HoopsStyle() == 1 && G64HoopsPeriod() == 1 && bots(0) == 2 && bots(1) == 2, text);
    run(1400);
    join(e, boot, 2, 3u);
    for (frames = 0; frames < 600 && !in_game(2); frames++)
        run(1);
    if (in_game(2)) {
        joinStyle = G64HoopsStyle();
        joinPeriod = G64HoopsPeriod();
    }
    snprintf(text, sizeof text, "the sim: player 2 joins after %d frames, and its game's first frame has style %d in "
             "period %d", frames, joinStyle, joinPeriod);
    check(joinStyle == 1 && joinPeriod >= 1, text);
    /* Player 1 leaves at the line during free throws, when one comes within 2000 frames. */
    for (k = 0; k < 2000 && !(in_game(0) && G64HoopsPhase() == 6); k++)
        run(1);
    in_game(0);
    leftAt = G64HoopsPhase();
    g64_ihost_drop(host, 1);
    g64_iclient_free(player[1]);
    player[1] = NULL;
    for (frames = 0; frames < 400 && !(in_game(0) && bots(1) == 3); frames++)
        run(1);
    in_game(0);
    snprintf(text, sizeof text, "the sim: player 1 leaves in phase %d, and after %d frames BLUE has %d bots", leftAt,
             frames, bots(1));
    check(bots(1) == 3 && G64HoopsTeam(1) == -1, text);
    for (frames = 1500; frames < 20000 && !(in_game(0) && G64LuaGlobal("testOver") >= 1); frames += 10)
        run(10);
    run(10);
    in_game(0);
    for (k = 0; k < COUNTS; k++)
        c[k] = G64HoopsTestCount(k);
    snprintf(text, sizeof text,
             "the sim goes to its end after %d frames: RED %d, BLUE %d; %d shots, %d makes (%.2f), %d dunks, %d "
             "passes, %d steals, %d blocks, %d interceptions; %d out of bounds, %d fouls, %d free throws (%d made), "
             "%d inbounds; periods %.0f, breaks %.0f, free-throw frames %.0f; the shot clock showed at most %d "
             "(script %.0f); power-ups %d, fumbles %d; events %.0f (kinds %04x); a loose ball lay at most %d; board "
             "[%s] [%s]",
             frames, G64HoopsScore(0), G64HoopsScore(1), c[SHOTS], c[MAKES],
             c[SHOTS] ? (double)c[MAKES] / c[SHOTS] : 0.0, c[DUNKS], c[PASSES], c[STEALS], c[BLOCKS],
             G64HoopsTestCount(SIM_PICKS), G64HoopsTestCount(SIM_OUT), G64HoopsTestCount(SIM_FOULS),
             G64HoopsTestCount(SIM_FTS), G64HoopsTestCount(SIM_FT_MADE), G64HoopsTestCount(SIM_INBOUNDS),
             G64LuaGlobal("testMaxPeriod"), G64LuaGlobal("testBreaks"), G64LuaGlobal("testFtFrames"),
             G64HoopsTestCount(SIM_SHOT_MAX), G64LuaGlobal("testMaxShot"), c[POWERS], c[FUMBLES],
             G64LuaGlobal("testEvents"), (unsigned)G64LuaGlobal("testKinds"), looseMax, G64HideBoardLine(0),
             G64HideBoardLine(1));
    check(G64LuaGlobal("testOver") >= 1 && frames < 20000 && G64LuaGlobal("testMaxPeriod") >= 4 &&
              G64LuaGlobal("testBreaks") >= 3 && G64HoopsTestCount(SIM_SHOT_MAX) <= 400 &&
              G64LuaGlobal("testMaxShot") <= 400 && c[POWERS] == 0 && c[FUMBLES] == 0 &&
              !((unsigned)G64LuaGlobal("testKinds") & ((1u << 6) | (1u << 7))) && c[SHOTS] >= 20 &&
              c[MAKES] * 100 >= c[SHOTS] * 25 && c[MAKES] * 100 <= c[SHOTS] * 70 && looseMax <= STALL &&
              G64HoopsTestCount(SIM_INBOUNDS) > 0 && strncmp(G64HideBoardLine(0), "RED ", 4) == 0 &&
              strstr(G64HideBoardLine(1), " WINS") != NULL,
          text);
    plays = G64HoopsTestCount(SIM_PNR) + G64HoopsTestCount(SIM_GIVEGO) + G64HoopsTestCount(SIM_POST) +
            G64HoopsTestCount(SIM_ISO);
    snprintf(text, sizeof text,
             "the sim's bots play: %d plays (%d pick and roll, %d give and go, %d post up, %d isolation), %d helps, %d "
             "switches",
             plays, G64HoopsTestCount(SIM_PNR), G64HoopsTestCount(SIM_GIVEGO), G64HoopsTestCount(SIM_POST),
             G64HoopsTestCount(SIM_ISO), G64HoopsTestCount(SIM_HELPS), G64HoopsTestCount(SIM_SWITCHES));
    check(plays >= 4 && G64HoopsTestCount(SIM_PNR) >= 1 && G64HoopsTestCount(SIM_HELPS) >= 1, text);
    snprintf(text, sizeof text,
             "the sim's rules happened: out of bounds %d, fouls %d, free throws %d (%d made, %.0f frames at the line)",
             G64HoopsTestCount(SIM_OUT), G64HoopsTestCount(SIM_FOULS), G64HoopsTestCount(SIM_FTS),
             G64HoopsTestCount(SIM_FT_MADE), G64LuaGlobal("testFtFrames"));
    check(G64HoopsTestCount(SIM_OUT) >= 1 && G64HoopsTestCount(SIM_FOULS) >= 1 && G64HoopsTestCount(SIM_FTS) >= 1 &&
              G64LuaGlobal("testFtFrames") > 0,
          text);
    /* The sim's rim is at 70, the arcade's at 56: a basket's ball has just gone down through 70. */
    snprintf(text, sizeof text, "the sim's higher hoops: %d baskets, the ball from %.1f to %.1f high in their frames; "
             "%d and-ones", baskets, basketLow, basketHigh, andOnes);
    check(baskets >= 5 && basketLow > 56.0f && basketHigh <= 70.0f, text);
    snprintf(text, sizeof text, "the sim: player 0's held shots left the floor before B was let go: %d of %d",
             simAirReleases, simReleases);
    check(simReleases >= 1 && simAirReleases == simReleases, text);
    hashed("the sim", CANVAS, 1);
    clean("Basketball Sim with a late joiner and a player who leaves");
    stop(e, rom, romSize);
}

/* Run 6: a sim game, then the arcade game in the same session. The test's lines stop the match at the sim's frame 800
   and start it 40 frames later with the arcade's call: game.hoops with five numbers, power-ups on. The last event
   stays after a stop, so the lines count only events newer than it. */
static const char switchLines[] =
    "\ntestFrames, testArcade, testSimKinds, testSimPhase, testLastAt = 0, 0, 0, 0, -1\n"
    "local testOption = game.option\n"
    "game.option = function(i, ...)\n"
    "  if i == 0 then return 1 end\n"
    "  return testOption(i, ...)\n"
    "end\n"
    "local testFrame = on_frame\n"
    "function on_frame()\n"
    "  testFrames = testFrames + 1\n"
    "  if testFrames < 800 then testFrame() return end\n"
    "  if testFrames < 840 then\n"
    "    game.hoops(false)\n"
    "    local k, p, t, v, at = game.hoops_event()\n"
    "    testLastAt = at\n"
    "    return\n"
    "  end\n"
    "  testArcade = testArcade + 1\n"
    "  game.hoops(true, 3, 2, 2, true)\n"
    "  local k, p, t, v, at = game.hoops_event()\n"
    "  if k ~= 0 and at ~= testLastAt then\n"
    "    testLastAt = at\n"
    "    if k >= 12 then testSimKinds = testSimKinds + 1 end\n"
    "  end\n"
    "  local ph = game.hoops_phase()\n"
    "  if ph == 6 or ph == 7 then testSimPhase = testSimPhase + 1 end\n"
    "end\n";

static void sim_then_arcade(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, simStyle, clockAt = -1, shotAt = -1, clear = 0, style = -1, period = -1;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, simScript, switchLines))
        return;
    run(400);
    in_game(0);
    simStyle = G64HoopsStyle();
    /* The arcade's first frame: its tip-off. */
    for (frames = 0; frames < 800 && !(in_game(0) && G64LuaGlobal("testArcade") >= 1 && G64HoopsRunning()); frames++)
        run(1);
    in_game(0);
    style = G64HoopsStyle();
    period = G64HoopsPeriod();
    clear = G64HoopsTestSimClear();
    clockAt = G64HoopsClock();
    shotAt = G64HoopsShotClock();
    snprintf(text, sizeof text,
             "sim, then arcade: style %d in the sim; at the arcade's tip-off style %d, period %d, the sim's state %s, "
             "game clock %d, shot clock %d",
             simStyle, style, period, clear ? "all 0" : "NOT 0", clockAt, shotAt);
    check(simStyle == 1 && style == 0 && period == 0 && clear && clockAt == 2 * 1200 && shotAt == 320, text);
    for (frames = 0; frames < 2500 && !(in_game(0) && G64HoopsTestCount(POWERS) >= 1); frames += 10)
        run(10);
    run(200);
    in_game(0);
    snprintf(text, sizeof text,
             "sim, then arcade: after %d frames %d power-ups taken; sim events %.0f, sim phases %.0f; the sim's state "
             "%s; RED %d, BLUE %d",
             frames, G64HoopsTestCount(POWERS), G64LuaGlobal("testSimKinds"), G64LuaGlobal("testSimPhase"),
             G64HoopsTestSimClear() ? "all 0" : "NOT 0", G64HoopsScore(0), G64HoopsScore(1));
    check(G64HoopsTestCount(POWERS) >= 1 && G64LuaGlobal("testSimKinds") == 0 && G64LuaGlobal("testSimPhase") == 0 &&
              G64HoopsTestSimClear() && G64HoopsStyle() == 0,
          text);
    hashed("sim, then arcade", CANVAS, 1);
    clean("a Basketball Sim game, then the arcade game");
    stop(e, rom, romSize);
}

/* Runs 7 and 8: 5 on 5 in each pack. The test's lines set TEAM SIZE to 5, and the game's length to 3 minutes (the
   arcade) or the quarter's to 1 minute (the sim). Player 0 starts alone and plays: the match has 9 bots, BLUE's fifth
   bot among them. Player 1 joins and takes a bot's place on BLUE; player 2 joins and takes one on RED. Player 1
   leaves, and BLUE has 5 bots again. The game goes to its end. While a team holds the ball, its entities stand apart:
   the mean of the nearest two teammates' distance is measured. In the arcade the host then sets TEAM SIZE 3 for one
   game of 1 minute, and 5 again: no fifth bot stays in 3 on 3, and BLUE's comes back. */
static const char fiveLines[] =
    "local fiveSwitch = %d\n"
    "local fiveOption = game.option\n"
    "game.option = function(i, ...)\n"
    "  if i == 1 then return (fiveSwitch == 1 and testOver == 1) and 3 or 5 end\n"
    "  if i == 0 then return (fiveSwitch == 1 and testOver >= 1) and 1 or %d end\n"
    "  return fiveOption(i, ...)\n"
    "end\n";

/* The entities of team in machine 0's game. */
static int team_count(int team) {
    int k, n = 0, t;
    float x, z;
    for (k = 0; k < ENTS; k++)
        n += G64HoopsTestEntity(k, &t, &x, &z) != 0 && t == team;
    return n;
}

/* While a team holds the ball: the distance of its nearest two entities, summed, and the frames counted. */
static double spaceSum;
static int spaceFrames;

static void spacing(void) {
    int holder, a, b, ta, tb, team;
    float x, y, z, ax, az, bx, bz, best = 1e9f;
    if (G64HoopsTestBall(&holder, &x, &y, &z) != HELD || holder < 0 || G64HoopsPhase() != 2 ||
        !G64HoopsTestEntity(holder, &team, &x, &z))
        return;
    for (a = 0; a < ENTS; a++) {
        if (!G64HoopsTestEntity(a, &ta, &ax, &az) || ta != team)
            continue;
        for (b = a + 1; b < ENTS; b++) {
            float d;
            if (!G64HoopsTestEntity(b, &tb, &bx, &bz) || tb != team)
                continue;
            d = sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz));
            if (d < best)
                best = d;
        }
    }
    spaceSum += best;
    spaceFrames++;
}

static void five_game(Engine *e, const void *boot, int sim) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const char *name = sim ? "5 on 5 in the sim" : "5 on 5 in the arcade";
    char text[600], lines[2400];
    int frames, k, t, red, blue, fifths, c[COUNTS];
    float x, z;
    playing = 1;
    bossesOff = 1;
    startLevel = CANVAS;
    looseMax = looseNow = 0;
    spaceSum = 0;
    spaceFrames = 0;
    snprintf(lines, sizeof lines, "%s", sim ? simLines : testLines);
    snprintf(lines + strlen(lines), sizeof lines - strlen(lines), fiveLines, !sim, sim ? 1 : 3);
    if (!start(e, boot, PLAYERS, 1u, sim ? simScript : script, lines))
        return;
    run(100);
    in_game(0);
    fifths = G64HoopsTestEntity(FIFTH0 + 1, &t, &x, &z) == 2 && t == 1;
    snprintf(text, sizeof text,
             "%s: player 0 alone is on team %d; RED has %d bots and BLUE %d, BLUE's fifth bot among them %d; %d and %d "
             "a team; the style is %d",
             name, G64HoopsTeam(0), bots(0), bots(1), fifths, team_count(0), team_count(1), G64HoopsStyle());
    check(G64HoopsTeam(0) == 0 && bots(0) == 4 && bots(1) == 5 && fifths == 1 && team_count(0) == 5 &&
              team_count(1) == 5 && G64HoopsStyle() == sim,
          text);
    for (frames = 0; frames < 800; frames += 10) {
        run(10);
        spacing();
    }
    /* Player 1 joins: BLUE has no player, so player 1 takes one of its bots' places. */
    join(e, boot, 1, 1u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(1) >= 0); frames += 10)
        run(10);
    run(40);
    in_game(0);
    snprintf(text, sizeof text, "%s: player 1 joins on team %d after %d frames: RED has %d bots and BLUE %d; %d and %d "
             "a team", name, G64HoopsTeam(1), frames, bots(0), bots(1), team_count(0), team_count(1));
    check(G64HoopsTeam(1) == 1 && bots(0) == 4 && bots(1) == 4 && team_count(0) == 5 && team_count(1) == 5, text);
    for (frames = 0; frames < 600; frames += 10) {
        run(10);
        spacing();
    }
    /* Player 2 joins: the teams have one player each, so player 2 goes to RED in a bot's place. */
    join(e, boot, 2, 1u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(2) >= 0); frames += 10)
        run(10);
    run(40);
    in_game(0);
    snprintf(text, sizeof text, "%s: player 2 joins on team %d after %d frames: RED has %d bots and BLUE %d", name,
             G64HoopsTeam(2), frames, bots(0), bots(1));
    check(G64HoopsTeam(2) == 0 && bots(0) == 3 && bots(1) == 4, text);
    for (frames = 0; frames < 600; frames += 10) {
        run(10);
        spacing();
    }
    /* Player 1 leaves: BLUE fills up to 5 bots again. */
    g64_ihost_drop(host, 1);
    g64_iclient_free(player[1]);
    player[1] = NULL;
    for (frames = 0; frames < 400 && !(in_game(0) && bots(1) == 5); frames++)
        run(1);
    in_game(0);
    red = team_count(0);
    blue = team_count(1);
    snprintf(text, sizeof text, "%s: player 1 leaves: after %d frames BLUE has %d bots; %d and %d a team", name, frames,
             bots(1), red, blue);
    check(bots(1) == 5 && G64HoopsTeam(1) == -1 && red == 5 && blue == 5, text);
    for (frames = 0; frames < 20000 && !(in_game(0) && G64LuaGlobal("testOver") >= 1); frames += 10) {
        run(10);
        spacing();
    }
    run(10);
    in_game(0);
    for (k = 0; k < COUNTS; k++)
        c[k] = G64HoopsTestCount(k);
    snprintf(text, sizeof text,
             "%s goes to its end after %d more frames: RED %d, BLUE %d; %d shots, %d makes, %d passes, %d steals, %d "
             "changes of hands; a loose ball lay at most %d; board [%s] [%s]",
             name, frames, G64HoopsScore(0), G64HoopsScore(1), c[SHOTS], c[MAKES], c[PASSES], c[STEALS], c[CHANGES],
             looseMax, G64HideBoardLine(0), G64HideBoardLine(1));
    check(G64LuaGlobal("testOver") >= 1 && G64HoopsScore(0) > 0 && G64HoopsScore(1) > 0 && c[SHOTS] >= 10 &&
              c[MAKES] > 0 && c[PASSES] > 0 && c[CHANGES] >= 6 && looseMax <= STALL &&
              strncmp(G64HideBoardLine(0), "RED ", 4) == 0 && strstr(G64HideBoardLine(1), " WINS") != NULL,
          text);
    snprintf(text, sizeof text, "%s: with the ball, a team's nearest two stood %.1f apart on average, over %d checks",
             name, spaceFrames ? spaceSum / spaceFrames : 0.0, spaceFrames);
    check(spaceFrames >= 100 && spaceSum / spaceFrames >= 30.0, text);
    if (sim) {
        int plays = G64HoopsTestCount(SIM_PNR) + G64HoopsTestCount(SIM_GIVEGO) + G64HoopsTestCount(SIM_POST) +
                    G64HoopsTestCount(SIM_ISO);
        snprintf(text, sizeof text,
                 "%s: periods %.0f, the shot clock showed at most %d; %d plays (%d pick and roll, %d give and go, %d "
                 "post up, %d isolation), %d helps; out of bounds %d, fouls %d, free throws %d (%d made), inbounds %d",
                 name, G64LuaGlobal("testMaxPeriod"), G64HoopsTestCount(SIM_SHOT_MAX), plays,
                 G64HoopsTestCount(SIM_PNR), G64HoopsTestCount(SIM_GIVEGO), G64HoopsTestCount(SIM_POST), G64HoopsTestCount(SIM_ISO),
                 G64HoopsTestCount(SIM_HELPS), G64HoopsTestCount(SIM_OUT), G64HoopsTestCount(SIM_FOULS),
                 G64HoopsTestCount(SIM_FTS), G64HoopsTestCount(SIM_FT_MADE), G64HoopsTestCount(SIM_INBOUNDS));
        check(G64LuaGlobal("testMaxPeriod") >= 4 && G64HoopsTestCount(SIM_SHOT_MAX) <= 400 && plays >= 4 &&
                  G64HoopsTestCount(SIM_PNR) >= 1 && G64HoopsTestCount(SIM_FOULS) >= 1 &&
                  G64HoopsTestCount(SIM_FTS) >= 1 && G64HoopsTestCount(SIM_INBOUNDS) > 0,
              text);
    } else {
        int sizeAt = -1, sawFifth = 0, red3 = -1, blue3 = -1;
        /* The next game is 3 on 3. */
        for (frames = 0; frames < 3000 && !(in_game(0) && G64HoopsPhase() == 2); frames += 10)
            run(10);
        for (frames = 0; frames < 4000 && !(in_game(0) && G64LuaGlobal("testOver") >= 2); frames += 10) {
            run(10);
            in_game(0);
            sawFifth |= G64HoopsTestEntity(FIFTH0, &t, &x, &z) != 0 || G64HoopsTestEntity(FIFTH0 + 1, &t, &x, &z) != 0;
            if (red3 < 0) {
                red3 = bots(0);
                blue3 = bots(1);
                sizeAt = team_count(1);
            }
        }
        snprintf(text, sizeof text, "%s: the host sets TEAM SIZE 3: RED has %d bots and BLUE %d (%d a team), a fifth "
                 "bot seen %d; the game ends after %d frames", name, red3, blue3, sizeAt, sawFifth, frames);
        check(red3 == 1 && blue3 == 3 && sizeAt == 3 && !sawFifth && G64LuaGlobal("testOver") >= 2, text);
        /* Then 5 on 5 again. */
        for (frames = 0; frames < 3000 && !(in_game(0) && G64HoopsPhase() == 2); frames += 10)
            run(10);
        run(40);
        in_game(0);
        fifths = G64HoopsTestEntity(FIFTH0 + 1, &t, &x, &z) == 2 && t == 1;
        snprintf(text, sizeof text, "%s: TEAM SIZE 5 again: RED has %d bots and BLUE %d, BLUE's fifth %d", name,
                 bots(0), bots(1), fifths);
        check(bots(0) == 3 && bots(1) == 5 && fifths == 1, text);
    }
    hashed(name, CANVAS, 1);
    clean(name);
    playing = 0;
    stop(e, rom, romSize);
}

/* Run 9 and 10: the lines that count player 0's fouls (the sim's event 12 with player 0). */
static const char placeLines[] =
    "testFouls0, testFoulAt = 0, -1\n"
    "local testSwitchFrame = on_frame\n"
    "function on_frame()\n"
    "  testSwitchFrame()\n"
    "  local k, p, t, v, at = game.hoops_event()\n"
    "  if k == 12 and p == 0 and at ~= testFoulAt then\n"
    "    testFoulAt = at\n"
    "    testFouls0 = testFouls0 + 1\n"
    "  end\n"
    "end\n";

static int near_to(float ax, float az, float bx, float bz, float r) {
    return (ax - bx) * (ax - bx) + (az - bz) * (az - bz) <= r * r;
}

/* Run 9 (the arcade) and 10 (the sim): players switch to bots. Player 0 stands, players 1 and 2 join: RED has players 0
   and 2 and a bot, BLUE player 1 and two bots. Player 2 calls for passes. Player 0 presses C-down while RED's bot holds
   the ball: player 0 takes the bot's place and the ball, and the bot takes player 0's place. Player 0 presses C-down
   while BLUE holds the ball: player 0 takes the place of the bot nearer the ball. Player 0 presses C-down while player
   2 holds the ball: player 2 keeps the ball and their place. In the sim, player 0 presses C-right beside BLUE's ball
   handler: a foul. */
static void switch_game(Engine *e, const void *boot, int sim) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    const char *name = sim ? "switching in the sim" : "switching in the arcade";
    char text[600], lines[2400];
    int frames, t, k, holder, pending = 0, waitFor = 0, swAt = 0, at = -1;
    int tries = 0, took = 0, upTook = 0, defTries = 0, defended = 0, keptTries = 0, kept = 0, foulTries = 0, up = 0;
    float x, z, bx, by, bz, px = 0, pz = 0, hx = 0, hz = 0, dBefore = 0;
    playing = 0;
    calling = 1;
    bossesOff = 1;
    startLevel = CANVAS;
    snprintf(lines, sizeof lines, "%s%s", sim ? simLines : testLines, placeLines);
    if (!start(e, boot, PLAYERS, 1u, sim ? simScript : script, lines))
        return;
    run(100);
    join(e, boot, 1, 1u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(1) >= 0); frames += 10)
        run(10);
    join(e, boot, 2, 1u);
    for (frames = 0; frames < 600 && !(in_game(0) && G64HoopsTeam(2) >= 0); frames += 10)
        run(10);
    run(40);
    in_game(0);
    snprintf(text, sizeof text, "%s: players 0 and 2 on team %d and %d with %d bots, player 1 on team %d with %d bots",
             name, G64HoopsTeam(0), G64HoopsTeam(2), bots(0), G64HoopsTeam(1), bots(1));
    check(G64HoopsTeam(0) == 0 && G64HoopsTeam(2) == 0 && G64HoopsTeam(1) == 1 && bots(0) == 1 && bots(1) == 2, text);
    for (frames = 0; frames < 6000; frames++) {
        int sw, phase;
        if (tries >= 3 && defTries >= 2 && keptTries >= 1 && (!sim || G64LuaGlobal("testFouls0") >= 1))
            break;
        in_game(0);
        sw = G64HoopsTestSwitches();
        phase = G64HoopsPhase();
        G64HoopsTestBall(&holder, &bx, &by, &bz);
        G64HoopsTestEntity(0, &t, &x, &z);
        if (pending == 1) {
            /* The bot that held the ball and player 0 changed places: each stands where the other stood a frame
               before, give or take a frame's run. */
            if (sw > swAt) {
                float kx, kz;
                G64HoopsTestEntity(at, &t, &kx, &kz);
                tries++;
                if (G64HoopsHasBall(0) && near_to(x, z, hx, hz, 12.0f) && near_to(kx, kz, px, pz, 12.0f)) {
                    took++;
                    upTook += up;
                }
                pending = 0;
            } else if (++waitFor > 10) {
                pending = 0;
            } else {
                G64HoopsTestEntity(at, &t, &hx, &hz);
                px = x;
                pz = z;
            }
        } else if (pending == 3) {
            /* A switch on defense: player 0 stands nearer the ball than before. */
            if (sw > swAt) {
                defTries++;
                defended += (x - bx) * (x - bx) + (z - bz) * (z - bz) < dBefore;
                pending = 0;
            } else if (++waitFor > 10) {
                pending = 0;
            }
        } else if (pending == 2) {
            /* Player 2 held the ball: they keep it where they stood, and player 0 never takes it. */
            if (++waitFor >= 6) {
                float qx, qz;
                G64HoopsTestEntity(2, &t, &qx, &qz);
                keptTries++;
                kept += !G64HoopsHasBall(0) && (!G64HoopsHasBall(2) || near_to(qx, qz, hx, hz, 4.0f));
                pending = 0;
            }
        } else if (pending == 4) {
            if (++waitFor > 4)
                pending = 0;
        } else if ((phase == 2 || phase == 5) && holder >= 0 && frames % 7 == 0) {
            int kind = G64HoopsTestEntity(holder, &t, &hx, &hz);
            swAt = sw;
            waitFor = 0;
            if (holder == 2) {
                pending = 2;
                press[0] = 0x0004;
            } else if (kind == 2 && t == 0 && tries < 3) {
                /* The third take is C-up's: RED's only bot is the one nearest the hoop when it's nearer than player 0.
                   The press only switches: player 0 keeps the ball, with no pass to the hoop. */
                pending = 1;
                at = holder;
                px = x;
                pz = z;
                up = tries == 2;
                press[0] = up ? 0x0008 : 0x0004;
            } else if (kind != 0 && t == 1 && sim && near_to(x, z, hx, hz, 30.0f) && foulTries < 6) {
                pending = 4;
                foulTries++;
                press[0] = 0x0001;
            } else if (kind != 0 && t == 1 && (defTries < 2 || sim)) {
                pending = 3;
                dBefore = (x - bx) * (x - bx) + (z - bz) * (z - bz);
                press[0] = 0x0004;
            }
        }
        run(1);
    }
    in_game(0);
    snprintf(text, sizeof text,
             "%s: player 0 took the ball from RED's bot in %d of %d switches (%d with C-up); on defense came nearer the "
             "ball in %d of %d; player 2 kept the ball in %d of %d tries; %d switches in all",
             name, took, tries, upTook, defended, defTries, kept, keptTries, G64HoopsTestSwitches());
    check(tries >= 3 && took == tries && upTook == 1 && defTries >= 2 && defended == defTries && keptTries >= 1 &&
              kept == keptTries,
          text);
    if (!sim) {
        snprintf(text, sizeof text, "%s: the sim's state is all 0 after the switches: %d", name, G64HoopsTestSimClear());
        check(G64HoopsTestSimClear(), text);
    }
    for (k = 0; k < 3; k++)
        if (k != 1) {
            snprintf(text, sizeof text, "%s: player %d is still on team 0", name, k);
            check(G64HoopsTeam(k) == 0, text);
        }
    if (sim) {
        snprintf(text, sizeof text, "%s: player 0's fouls on purpose: %.0f in %d tries", name,
                 G64LuaGlobal("testFouls0"), foulTries);
        check(G64LuaGlobal("testFouls0") >= 1, text);
    }
    hashed(name, CANVAS, 1);
    clean(name);
    calling = 0;
    stop(e, rom, romSize);
}

/* Run 11: the arcade's overtime starts with a tip-off, and players stand apart. */
static const char tieLines[] =
    "\nlocal tieOption = game.option\n"
    "game.option = function(i, ...)\n"
    "  if i <= 1 then return 1 end\n"
    "  return tieOption(i, ...)\n"
    "end\n";

static void overtime_game(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, k, t, holder, state, clockAtTip, tip = 0, away = 0;
    float x[2], z[2], bx, by, bz, d, near = 1e9f;
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, PLAYERS, 3u, script, tieLines))
        return;
    for (frames = 0; frames < 3000 && !(in_game(0) && G64HoopsPhase() == 2); frames++)
        run(1);
    for (frames = 0; frames < 3000; frames++) {
        run(1);
        in_game(0);
        if (G64HoopsPhase() == 1) {
            tip = 1;
            break;
        }
        away |= G64HoopsPhase() == 5;
    }
    run(20);
    in_game(0);
    state = G64HoopsTestBall(&holder, &bx, &by, &bz);
    for (k = 0; k < 2; k++)
        G64HoopsTestEntity(k, &t, &x[k], &z[k]);
    clockAtTip = G64HoopsClock();
    /* Nobody jumps: the loose ball goes to a player after STALL frames, and the clocks start. */
    run(STALL + 60);
    in_game(0);
    snprintf(text, sizeof text,
             "overtime at %d : %d after %d frames: a tip-off %d (no play before it: %d), the ball in the middle %d, players "
             "at %.0f and %.0f, the clock %d; then phase %d and the clock %d",
             G64HoopsScore(0), G64HoopsScore(1), frames, tip, !away, state == DEAD && bx == 0.0f && bz == 1300.0f, x[0],
             x[1], clockAtTip, G64HoopsPhase(), G64HoopsClock());
    check(tip && !away && G64HoopsScore(0) == G64HoopsScore(1) && state == DEAD && bx == 0.0f && bz == 1300.0f &&
              x[0] == -50.0f && x[1] == 50.0f && clockAtTip == 600 && G64HoopsPhase() == 5 && G64HoopsClock() < 600,
          text);
    walkInto = 1;
    for (frames = 0; frames < 300; frames++) {
        run(1);
        in_game(0);
        for (k = 0; k < 2; k++)
            G64HoopsTestEntity(k, &t, &x[k], &z[k]);
        d = sqrtf((x[0] - x[1]) * (x[0] - x[1]) + (z[0] - z[1]) * (z[0] - z[1]));
        if (d < near)
            near = d;
    }
    walkInto = 0;
    snprintf(text, sizeof text, "player 0 walks at player 1 for 300 frames: they were at least %.1f apart", near);
    check(near >= 10.0f && near < 20.0f, text);
    hashed("the arcade's overtime", CANVAS, 1);
    clean("the arcade's overtime");
    stop(e, rom, romSize);
}

/* Run 12: a fouled shooter who switches keeps the free throws. One machine, without views. */
static void fouled_switch(Engine *e, const void *boot) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char text[400];
    int frames, sw = -1, fouled = 0, switched = 0, kept = 0, holder;
    float x, y, z;
    playing = closeShots = 1;
    noViews = 1;
    bossesOff = 1;
    startLevel = CANVAS;
    if (!start(e, boot, 1, 1u, simScript, simLines))
        return;
    for (frames = 0; frames < 40000 && switched < 1; frames++) {
        run(1);
        in_game(0);
        if (G64HoopsPhase() == 2 && G64HoopsTestFouled() >= 0 && G64HoopsTestBall(&holder, &x, &y, &z) == FLIGHT) {
            if (sw < 0 && G64HoopsTestFouled() == 0) {
                fouled++;
                sw = G64HoopsTestSwitches();
            }
            /* C-down, then C-up, until one of them switches. */
            if (sw >= 0 && G64HoopsTestSwitches() == sw)
                press[0] = (frames & 1) == 0 ? 0 : (frames & 2) ? 0x0004 : 0x0008;
        } else if (G64HoopsPhase() == 6 && sw >= 0) {
            if (G64HoopsTestBall(&holder, &x, &y, &z) != HELD)
                continue;
            if (G64HoopsTestSwitches() > sw) {
                switched++;
                kept += holder == 0;
            }
            sw = -1;
        }
    }
    snprintf(text, sizeof text,
             "player 0 was fouled on %d shots in %d frames and switched to a bot after %d; they shot the free throws of %d",
             fouled, frames, switched, kept);
    check(switched >= 1 && kept == switched, text);
    playing = closeShots = 0;
    noViews = 0;
    stop(e, rom, romSize);
}

/* hoops ROM stats SEED [BOTS [MINUTES [SIZE [arcade]]]]: one game of the Basketball Sim pack (or with arcade, of the
   Basketball pack) with bots alone (the match leaves the player out), on one machine with no views, from session seed
   SEED. SIZE is the team size (3 unless given). It prints each team's counts for tuning and checks nothing. make hoops
   doesn't run it. */
static void stats_game(Engine *e, const void *boot, unsigned s, int diff, int minutes, int size, int arcade) {
    unsigned long romSize = 0;
    const uint8_t *rom = engine_rom(e, &romSize);
    char lines[1200];
    int frames, t, k;
    static const char *band[BANDS] = {"dunk", "in", "short", "long", "three"};
    playing = 0;
    bossesOff = 1;
    startLevel = CANVAS;
    seed = s;
    noViews = 1;
    snprintf(lines, sizeof lines,
             "\ntestOver = 0\ntestLastAt = -1\n"
             "local testOption = game.option\n"
             "game.option = function(i, ...)\n"
             "  if i == 0 then return %d end\n"
             "  if i == 1 then return %d end\n"
             "  if i == 2 then return %d end\n"
             "  return testOption(i, ...)\n"
             "end\n"
             "local testFrame = on_frame\n"
             "function on_frame()\n"
             "  testFrame()\n"
             "  local k, p, t, v, at = game.hoops_event()\n"
             "  if k == 9 and at ~= testLastAt then testOver = testOver + 1 end\n"
             "  if k ~= 0 then testLastAt = at end\n"
             "end\n",
             minutes, size, diff);
    benched = 1;
    if (!start(e, boot, 1, 1u, arcade ? script : simScript, lines))
        return;
    for (frames = 0; frames < 60000 && !(in_game(0) && G64LuaGlobal("testOver") >= 1); frames += 20)
        run(20);
    in_game(0);
    printf("seed %08x %s size %d bots %d minutes %d frames %d periods %d score %d %d\n", s, arcade ? "arcade" : "sim",
           size, diff, minutes, frames, G64HoopsPeriod(), G64HoopsScore(0), G64HoopsScore(1));
    for (t = 0; t < 2; t++) {
        printf("team %d pts %d", t, G64HoopsScore(t));
        for (k = 0; k < BANDS; k++)
            printf(" %s %d/%d", band[k], G64HoopsTestStat(t, ST_FGM + k), G64HoopsTestStat(t, ST_FGA + k));
        printf(" ft %d/%d oreb %d dreb %d tov %d poss %d fouls %d chose %d release %d drawn %d\n", G64HoopsTestStat(t, ST_FTM),
               G64HoopsTestStat(t, ST_FTA), G64HoopsTestStat(t, ST_OREB), G64HoopsTestStat(t, ST_DREB),
               G64HoopsTestStat(t, ST_TOV), G64HoopsTestStat(t, ST_POSS), G64HoopsTestStat(t, ST_FOULS),
               G64HoopsTestStat(t, ST_CHOSE), G64HoopsTestStat(t, ST_RELEASE), G64HoopsTestStat(t, ST_DRAWN));
    }
    printf("counts shots %d passes %d steals %d blocks %d picks %d tips %d out %d inbounds %d pnr %d givego %d post %d "
           "iso %d helps %d switches %d\n",
           G64HoopsTestCount(SHOTS), G64HoopsTestCount(PASSES), G64HoopsTestCount(STEALS), G64HoopsTestCount(BLOCKS),
           G64HoopsTestCount(SIM_PICKS), G64HoopsTestCount(SIM_TIPS), G64HoopsTestCount(SIM_OUT),
           G64HoopsTestCount(SIM_INBOUNDS), G64HoopsTestCount(SIM_PNR), G64HoopsTestCount(SIM_GIVEGO),
           G64HoopsTestCount(SIM_POST), G64HoopsTestCount(SIM_ISO), G64HoopsTestCount(SIM_HELPS),
           G64HoopsTestCount(SIM_SWITCHES));
    benched = 0;
    G64HoopsTestBench(0);
    noViews = 0;
    seed = SEED;
    stop(e, rom, romSize);
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256];
    void *boot;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (hoops ROM)\n");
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
    engine_save(e, boot);
    viewEngine = e;
    viewState = malloc(engine_state_size(e));
    if (argc > 3 && strcmp(argv[2], "stats") == 0) {
        stats_game(e, boot, (unsigned)strtoul(argv[3], NULL, 0), argc > 4 ? atoi(argv[4]) : 2,
                   argc > 5 ? atoi(argv[5]) : 2, argc > 6 ? atoi(argv[6]) : 3,
                   argc > 7 && strcmp(argv[7], "arcade") == 0);
        free(boot);
        free(viewState);
        engine_free(e);
        return 0;
    }
    /* hoops ROM N runs run N alone. */
    if (argc <= 2 || atoi(argv[2]) == 1)
        idle_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 2)
        players_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 3)
        mode_off(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 4)
        stop_start(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 5)
        sim_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 6)
        sim_then_arcade(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 7)
        five_game(e, boot, 0);
    if (argc <= 2 || atoi(argv[2]) == 8)
        five_game(e, boot, 1);
    if (argc <= 2 || atoi(argv[2]) == 9)
        switch_game(e, boot, 0);
    if (argc <= 2 || atoi(argv[2]) == 10)
        switch_game(e, boot, 1);
    if (argc <= 2 || atoi(argv[2]) == 11)
        overtime_game(e, boot);
    if (argc <= 2 || atoi(argv[2]) == 12)
        fouled_switch(e, boot);
    printf("%s the basketball pack plays its match and keeps the game the same on every machine\n",
           failed ? "FAIL" : "ok  ");
    free(boot);
    free(viewState);
    engine_free(e);
    return failed;
}
