/* The Deluxe pause menu's slot machine sounds (pauseslots.h): the lever, the reels, coins, bells and a siren. They
 * are made in code here, from tones and noise; nothing comes from the ROM. They play only on this machine and never
 * reach the game. soundout.c mixes them after the game's own sound. All the math is in integers, so every machine
 * makes the same samples. */
#ifndef G64_SLOTSOUND_H
#define G64_SLOTSOUND_H

#include <stdint.h>

enum {
    G64_SLOTSND_TICK,    /* the choice moved */
    G64_SLOTSND_LEVER,   /* a pull */
    G64_SLOTSND_STOP,    /* a reel stopped: arg is the reel */
    G64_SLOTSND_COIN,    /* one coin */
    G64_SLOTSND_WIN,     /* a pair */
    G64_SLOTSND_BIG,     /* three alike */
    G64_SLOTSND_JACKPOT, /* three sevens */
    G64_SLOTSND_BACK,    /* one list back */
    G64_SLOTSND_CASHOUT, /* the menu closed */
    G64_SLOTSND_CANCEL,  /* everything fades quickly */
    G64_SLOTSND_KINDS
};

#define G64_SLOTSND_VOICES 640

typedef struct {
    uint32_t ph, inc;
    int32_t slide;        /* added to inc every sample */
    int32_t amp, decay;   /* Q16, and the fall's coefficient, Q24 */
    int32_t wait, left;   /* samples before it starts, and samples it lasts; left 0 is a free voice */
    int32_t wave, pan;    /* pan is -256 (left) to 256 (right) */
} g64_slotsnd_voice;

typedef struct {
    int rate;
    uint32_t rng;
    g64_slotsnd_voice v[G64_SLOTSND_VOICES];
    int32_t spin, click, clickEvery, clickLeft; /* the spinning reels' rattle */
    uint32_t humPh;
    int32_t humAmp;
    int32_t gain;
} g64_slotsnd;

void g64_slotsnd_init(g64_slotsnd *s, int rate, uint32_t seed);
/* spin: how many reels spin (0 to 3). gain: the volume in thousandths. */
void g64_slotsnd_set(g64_slotsnd *s, int spin, int gain);
void g64_slotsnd_trigger(g64_slotsnd *s, int kind, int arg);
/* 1 while it makes any sound. */
int g64_slotsnd_active(const g64_slotsnd *s);
/* Adds frames stereo frames to out (interleaved, 16-bit), with saturation. When it is quiet, out is not touched. */
void g64_slotsnd_mix(g64_slotsnd *s, int16_t *out, int frames);

#endif
