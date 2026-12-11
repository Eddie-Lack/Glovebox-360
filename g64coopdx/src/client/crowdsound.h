/* The basketball mode's arena sound: a crowd's murmur, its cheers and the horn. It is made in code here, from noise
 * and two tones; nothing comes from the ROM. It plays only on this machine and never reaches the game. soundout.c
 * mixes it after the game's own sound. All its math is in integers, so every machine makes the same samples. */
#ifndef G64_CROWDSOUND_H
#define G64_CROWDSOUND_H

#include <stdint.h>

/* What can start. A cheer comes from the fans of one side (g64_crowd_trigger's side). CANCEL quickly fades the
   cheers and the horn: the event that started them was taken back by a rollback. */
enum {
    G64_CROWD_OOH,        /* a block or a steal */
    G64_CROWD_CHEER,      /* a basket */
    G64_CROWD_CHEER_BIG,  /* a three, a dunk, a hot streak */
    G64_CROWD_ROAR,       /* the game's end, an overtime */
    G64_CROWD_HORN_SHORT, /* the shot clock */
    G64_CROWD_HORN,       /* the end of the game's time, before an overtime */
    G64_CROWD_HORN_LONG,  /* the game's end */
    G64_CROWD_CANCEL,
    G64_CROWD_KINDS
};

#define G64_CROWD_CLAPS 24

typedef struct {
    int32_t amp, pan, lp; /* amp is Q16; 0 is a free voice */
} g64_crowd_clap;

/* The generator's state. It lives with the audio device; only its thread touches it. Levels are Q16 (65536 is 1). */
typedef struct {
    int rate;
    uint32_t rng;
    /* The murmur: noise in two bands for each ear. Each band swells and falls as talkers would. */
    int32_t lpLow[2], lpMid[2], lpHigh[2], talk[2][2], talkTo[2][2];
    int32_t talkCount, talkEvery;
    int32_t coefLow, coefMid, coefHigh, coefTalk, coefGlide, coefQuick;
    int32_t murSmooth[2], coefMurSmooth;
    int32_t murmur, murmurTo;
    /* The cheer: a wider band of noise, louder on the scoring side, and claps. */
    int32_t chLow[2], chHigh[2], chSmooth[2], coefChLow, coefChHigh, coefChSmooth;
    int32_t cheer, cheerPeak, cheerHold, cheerDecay, cheerPan, coefAttack;
    g64_crowd_clap claps[G64_CROWD_CLAPS];
    int32_t clapDecay, coefClap;
    /* The horn: two sawtooth tones through a filter and a soft clip. */
    uint32_t ph1, ph2, inc1, inc2;
    int32_t horn, hornLeft, hornLp[2], coefHorn, coefHornOn, coefHornOff;
    int32_t fading; /* after CANCEL, or with the match stopped: the cheer and the horn fade quickly */
    int32_t gain;
    int32_t running;
} g64_crowd;

/* The match as the client reads it from the game, with g64hoops.h's values: the phase (G64HoopsPhase) and the
   latest event's kind (G64HoopsEvent). */
enum {
    G64_CROWD_PH_TIPOFF = 1,
    G64_CROWD_PH_PLAY,
    G64_CROWD_PH_SCORED,
    G64_CROWD_PH_GAMEOVER,
    G64_CROWD_PH_OVERTIME,
    G64_CROWD_PH_FREETHROW, /* the sim variant's phases */
    G64_CROWD_PH_BREAK
};
enum {
    G64_CROWD_EV_BASKET = 1,
    G64_CROWD_EV_THREE,
    G64_CROWD_EV_DUNK,
    G64_CROWD_EV_BLOCK,
    G64_CROWD_EV_STEAL,
    G64_CROWD_EV_POWER,
    G64_CROWD_EV_FIRE,
    G64_CROWD_EV_SHOTCLOCK,
    G64_CROWD_EV_GAMEOVER,
    G64_CROWD_EV_OVERTIME,
    G64_CROWD_EV_TIPOFF,
    G64_CROWD_EV_FOUL, /* the sim variant's events */
    G64_CROWD_EV_FREETHROW,
    G64_CROWD_EV_OUT,
    G64_CROWD_EV_PERIOD
};

/* What the last read of the match showed. Zero it when the match stops or another game is read. */
typedef struct {
    int primed, kind, frame, phase, reads, started;
} g64_crowd_read;

/* One read of the match, once per window frame. It writes up to 4 starts (G64_CROWD_* and a side) in the order they
   must play, and returns their count. A new event or the game's end starts sounds. The first read after a reset starts
   none. The same event at a frame up to 20 away is one event that a rollback moved. An older event or phase that comes
   back within 30 reads of a start cancels it: a rollback took it back. team is the event's team (0 RED, 1 BLUE);
   value is the event's value (a free throw's is 1 when it went in); winner is the side of the team ahead (-1 RED,
   1 BLUE). */
int g64_crowd_decide(g64_crowd_read *r, int phase, int kind, int team, int value, int frame, int winner, int kinds[4],
                     int sides[4]);
/* The murmur's level for a phase, in thousandths. */
int g64_crowd_murmur_level(int phase);

/* rate is the device's sample rate. seed starts the noise. */
void g64_crowd_init(g64_crowd *c, int rate, uint32_t seed);
/* running: the match runs in the game this machine plays. level: the murmur's level in thousandths (0 to 1000).
   gain: the volume in thousandths (the player's effects volume times the game's own). The murmur glides to its new
   level; with running 0 everything fades out in about 50 ms. */
void g64_crowd_set(g64_crowd *c, int running, int level, int gain);
/* side: -1 the left (RED's fans), 1 the right (BLUE's fans), 0 both. */
void g64_crowd_trigger(g64_crowd *c, int kind, int side);
/* 1 while it makes any sound. */
int g64_crowd_active(const g64_crowd *c);
/* Adds frames stereo frames to out (interleaved, 16-bit), with saturation. When it is quiet, out is not touched. */
void g64_crowd_mix(g64_crowd *c, int16_t *out, int frames);

#endif
