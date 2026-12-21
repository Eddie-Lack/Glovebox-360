/* g64coopdx: practice's boss window trainer (g64bosswin.c). A port of the practice ROM's bosswin.c. In the Atlantis
   boss, the Prehistoric boss and the last Space fight it shows when a hit counts, how late each hit came, the
   touches that were wasted and why, and the boss's own timers. It reads the game and writes nothing to it.

   A pass is one run of MainGameLoop; pass N is the one in which frameCount is N. The trainer runs after a frame
   (weemitt/src/port/frame.c), when frameCount already counts the next pass: it sees what pass N - 1 left, as the
   console's hook does at the start of pass N. */
#ifndef G64BOSSWIN_H
#define G64BOSSWIN_H

#ifdef __cplusplus
extern "C" {
#endif

enum { G64_BOSS_NONE, G64_BOSS_ATLANTIS, G64_BOSS_PREHIST, G64_BOSS_SPACE };
/* The parts that have a window of their own. */
enum { G64_BCH_WHALE, G64_BCH_CRAB, G64_BCH_FISH, G64_BCH_PREHIST, G64_BCH_LEFT, G64_BCH_RIGHT, G64_BCH_HEAD,
       G64_BCH_COUNT };
enum {
    G64_BEK_NONE,
    G64_BEK_HIT,   /* a hit: the passes since the part's last hit, and how late against its window */
    G64_BEK_SPLIT, /* the whale's third hit, which splits it */
    G64_BEK_KILL,  /* the crab or the fish dies */
    G64_BEK_EARLY, /* a touch before the window opened; nothing was lost (the whale) */
    G64_BEK_LOST   /* a touch that the boss did not count, and the shot or snowball is gone */
};
/* Why a touch was wasted. */
enum { G64_BWY_NONE, G64_BWY_EARLY, G64_BWY_HURT, G64_BWY_SLOW, G64_BWY_SMALL, G64_BWY_UNKNOWN };
/* A part's window. */
enum {
    G64_BWS_NONE,   /* the part cannot be hit now */
    G64_BWS_READY,  /* it can be hit and no hit has been seen yet */
    G64_BWS_CLOSED, /* n passes until a touch counts */
    G64_BWS_OPEN    /* a touch counts, and has counted for n passes */
};
#define G64_BOSS_EVENTS 8
/* G64BossView.flags */
#define G64_BWF_SNOW_READY 0x01   /* Prehistoric: the ball is a snowball and fast enough */
#define G64_BWF_TOUCH_GROUND 0x02 /* Atlantis: the ball touches the whale but is on the ground or held */
#define G64_BWF_TOUCH_NOW 0x04    /* Atlantis: the ball touches the whale now */
#define G64_BWF_LEAVE 0x08        /* Space: the boss leaves after its next laser */

typedef struct G64BossEvent {
    int kind, chan, why;
    int late; /* passes after the window opened (HIT); -1: there was no window to judge against */
    int gap;  /* passes since the part's last hit (0: none seen) */
    int n;    /* passes early (EARLY, LOST) or passes of the window left (HURT) */
} G64BossEvent;

typedef struct G64BossWin {
    int state, n;
} G64BossWin;

typedef struct G64BossView {
    int live, boss, hits, maxHits;
    int part[3]; /* Space: the left shoulder's, the right shoulder's and the head's health */
    int nEvents; /* entries of events, newest first */
    unsigned total; /* events since the trainer began: a change is a new event */
    int flags, phase, shots, nWin;
    unsigned frame2, lastFrame2; /* frameCount2 of this view, and of events[0] */
    G64BossWin win[3];
    int lasers, away, reload, crab, fish;
    float ballRadius, ballSpeed;
    G64BossEvent events[G64_BOSS_EVENTS];
} G64BossView;

/* After a frame: reads the fight and works out the windows. Returns 1 while a fight is on. */
int G64BossStep(G64BossView *out);
/* Forgets everything (a level start, a load, the trainer turned on). */
void G64BossReset(void);
/* An event's long text. Returns its color: 0 white, 1 green, 2 yellow, 3 red, 4 dim. */
int G64BossEventText(char *buf, int size, const G64BossEvent *e);
/* An event's short token for the history row. Returns its color as above. */
int G64BossEventToken(char *buf, int size, const G64BossEvent *e);
/* A window's text ("IN 12", "OPEN +3", "OPEN" or "-"). Returns its color as above. */
int G64BossWindowText(char *buf, int size, const G64BossWin *w);
/* The part's letter: W, C, F, P, L, R or H. */
char G64BossLetter(int chan);

#ifdef __cplusplus
}
#endif

#endif
