/* Glod's race sound: this machine's pod's engines, the nearest other pod, the boost, a fire, the heat warning, the
 * countdown and explosions. It is made in code here, from tones and noise; nothing comes from the ROM. It plays only
 * on this machine and never reaches the game. soundout.c mixes it after the game's own sound. All its math is in
 * integers, so every machine makes the same samples. */
#ifndef G64_PODSOUND_H
#define G64_PODSOUND_H

#include <stdint.h>

/* What can start. */
enum {
    G64_PODSND_BEEP,   /* a countdown step */
    G64_PODSND_GO,     /* the start */
    G64_PODSND_BOOST,  /* a boost starts: a rising whoosh */
    G64_PODSND_BOOM,   /* an explosion */
    G64_PODSND_CLICK,  /* a checkpoint */
    G64_PODSND_CHIME,  /* a lap */
    G64_PODSND_KINDS
};

/* What plays all the time while the race runs, in thousandths. */
typedef struct {
    int running;  /* the race runs in the game this machine plays */
    int speed;    /* this machine's pod: its speed's share of top speed, 0 to 1200 */
    int boost;    /* 1000 while it boosts */
    int damage;   /* its worse engine's wear, 0 to 1000 */
    int fire;     /* 1000 while an engine burns */
    int heat;     /* 1000 while an engine is past the heat warning */
    int repair;   /* 1000 while it repairs */
    int nearGain; /* the nearest other pod's loudness, 0 to 1000 */
    int nearPitch;/* its pitch, 0 to 2000 (1000 is the pitch of a pod at rest) */
    int nearPan;  /* -1000 left to 1000 right */
} g64_podsnd_mix;

/* The generator's state. It lives with the audio device; only its thread touches it. */
typedef struct {
    int rate;
    uint32_t rng;
    g64_podsnd_mix want;
    int32_t gain;
    /* Glides toward want, Q16. */
    int32_t speed, boost, damage, fire, repair, nearGain, nearPitch, nearPan, level;
    int32_t coefGlide, coefQuick;
    /* The engine: two saws and a square an octave down, through a low-pass. */
    uint32_t ph1, ph2, ph3, phNear, phTone, phBeepGate;
    int32_t lpEngine, lpRasp, lpRoar, lpNear, lpBoom, lpBoomLow, lpWhoosh, lpHiss;
    /* The crackle of a fire: clicks with a fast decay. */
    int32_t crackle;
    /* The events' envelopes, Q16: a tone (beep, go, click, chime), the boom and the whoosh. */
    int32_t tone, toneLeft, toneFreq, toneDecay;
    int32_t chime2Freq;
    uint32_t phChime2;
    int32_t boom, whoosh, whooshAge;
    int32_t heatGate;
} g64_podsnd;

void g64_podsnd_init(g64_podsnd *s, int rate, uint32_t seed);
/* gain: the volume in thousandths (the player's effects volume times the game's own). */
void g64_podsnd_set(g64_podsnd *s, const g64_podsnd_mix *m, int gain);
void g64_podsnd_trigger(g64_podsnd *s, int kind);
/* 1 while it makes any sound. */
int g64_podsnd_active(const g64_podsnd *s);
/* Adds frames stereo frames to out (interleaved, 16-bit), with saturation. When it is quiet, out is not touched. */
void g64_podsnd_mix_into(g64_podsnd *s, int16_t *out, int frames);

/* What the last read of the race showed, for g64_podsnd_decide. Zero it when the race stops. */
typedef struct {
    int primed, step, boosting, wrecks, frame;
    int last[G64_PODSND_KINDS]; /* the race frame of the last start of each kind */
} g64_podsnd_read;

/* One read of the race, once per window frame. step is the countdown's step (3, 2, 1, then 0 at the start, -1 after);
   boosting is 1 while this machine's pod boosts; wrecks counts the explosions so far near this machine's pod; frame
   is the race's frame. It writes up to 4 starts in kinds and returns their count. The first read after a reset starts
   none. A start of the same kind within 10 race frames of the last one is skipped: a rollback played it again. */
int g64_podsnd_decide(g64_podsnd_read *r, int step, int boosting, int wrecks, int frame, int kinds[4]);

#endif
