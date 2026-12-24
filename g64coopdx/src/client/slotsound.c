#include "slotsound.h"

#include <string.h>

enum { SQUARE, TRIANGLE, SINE, NOISE };

static uint32_t next(g64_slotsnd *s) {
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static uint32_t inc_of(g64_slotsnd *s, int hz) { return (uint32_t)(((uint64_t)hz << 32) / (uint32_t)s->rate); }

static int32_t samples(g64_slotsnd *s, int ms) { return (int32_t)((int64_t)ms * s->rate / 1000); }

/* A note: it starts after wait ms, lasts ms, glides from hz to hz2 and falls to about a third of amp (in
   thousandths) by its end, or keeps its level with hold. */
static void note(g64_slotsnd *s, int wait, int ms, int wave, int hz, int hz2, int amp, int pan, int hold) {
    int i;
    g64_slotsnd_voice *v = NULL;
    for (i = 0; i < G64_SLOTSND_VOICES; i++)
        if (s->v[i].left == 0) {
            v = &s->v[i];
            break;
        }
    if (v == NULL || ms <= 0)
        return;
    v->ph = next(s);
    v->inc = inc_of(s, hz);
    v->left = samples(s, ms);
    if (v->left < 1)
        v->left = 1;
    v->slide = (int32_t)(((int64_t)inc_of(s, hz2) - (int64_t)v->inc) / v->left);
    v->amp = amp * 65536 / 1000;
    v->decay = hold ? 0 : (int32_t)(((int64_t)1 << 24) * 1100 / ((int64_t)ms * s->rate));
    v->wait = samples(s, wait);
    v->wave = wave;
    v->pan = pan;
}

/* A coin on metal: two high tones that ring out. */
static void coin(g64_slotsnd *s, int wait, int amp) {
    int tune = 2400 + (int)(next(s) % 500), pan = (int)(next(s) % 400) - 200;
    note(s, wait, 30, SINE, tune, tune, amp, pan, 0);
    note(s, wait + 28, 220, SINE, tune * 4 / 3, tune * 4 / 3, amp, pan, 0);
    note(s, wait, 12, NOISE, 9000, 9000, amp / 2, pan, 0);
}

/* A bell that rings n times from wait ms, every gap ms. */
static void bell(g64_slotsnd *s, int wait, int n, int gap, int hz, int amp) {
    int i;
    for (i = 0; i < n; i++) {
        note(s, wait + i * gap, gap * 2, SINE, hz, hz, amp, i % 2 ? 160 : -160, 0);
        note(s, wait + i * gap, gap, SINE, hz * 27 / 10, hz * 27 / 10, amp / 3, i % 2 ? 160 : -160, 0);
    }
}

/* The notes of a rising run, as steps of a major scale from C6 in hertz. */
static const int scale[] = {1047, 1175, 1319, 1568, 1760, 2093, 2349, 2637, 3136, 3520, 4186};

static void fade_all(g64_slotsnd *s) {
    int i, cut = samples(s, 40);
    for (i = 0; i < G64_SLOTSND_VOICES; i++) {
        g64_slotsnd_voice *v = &s->v[i];
        if (v->left == 0)
            continue;
        if (v->wait > 0) {
            v->left = 0;
            continue;
        }
        if (v->left > cut)
            v->left = cut;
        v->decay = (int32_t)(((int64_t)1 << 24) * 4000 / ((int64_t)40 * s->rate));
    }
}

void g64_slotsnd_init(g64_slotsnd *s, int rate, uint32_t seed) {
    memset(s, 0, sizeof *s);
    s->rate = rate < 8000 ? 8000 : rate;
    s->rng = seed ? seed : 0x1F123BB5u;
    s->gain = 1000;
}

void g64_slotsnd_set(g64_slotsnd *s, int spin, int gain) {
    s->spin = spin < 0 ? 0 : spin > 3 ? 3 : spin;
    s->gain = gain < 0 ? 0 : gain > 1000 ? 1000 : gain;
}

void g64_slotsnd_trigger(g64_slotsnd *s, int kind, int arg) {
    int i;
    switch (kind) {
    case G64_SLOTSND_TICK:
        note(s, 0, 28, SQUARE, 1320, 1320, 220, 0, 0);
        note(s, 0, 8, NOISE, 8000, 8000, 160, 0, 0);
        break;
    case G64_SLOTSND_LEVER:
        fade_all(s);
        note(s, 0, 140, TRIANGLE, 110, 55, 420, 180, 0);
        note(s, 0, 50, NOISE, 3000, 1500, 260, 180, 0);
        for (i = 0; i < 7; i++)
            note(s, 60 + i * 26, 10, NOISE, 6000, 6000, 170, 180, 0);
        note(s, 250, 90, TRIANGLE, 80, 140, 300, 180, 0);
        break;
    case G64_SLOTSND_STOP:
        if (arg < 0 || arg > 2)
            arg = 0;
        note(s, 0, 90, TRIANGLE, 150, 70, 420, (arg - 1) * 180, 0);
        note(s, 0, 16, NOISE, 5000, 5000, 240, (arg - 1) * 180, 0);
        note(s, 0, 260, SINE, 1319 + arg * 330, 1319 + arg * 330, 150, (arg - 1) * 180, 0);
        break;
    case G64_SLOTSND_COIN:
        coin(s, 0, 170);
        break;
    case G64_SLOTSND_WIN:
        for (i = 0; i < 6; i++)
            note(s, i * 70, 110, SQUARE, scale[i * 2 > 10 ? 10 : i * 2], scale[i * 2 > 10 ? 10 : i * 2], 150, 0, 0);
        bell(s, 0, 4, 90, 2093, 200);
        break;
    case G64_SLOTSND_BIG:
        /* A run up and down twice, a bell that keeps ringing, and a chord at the end. */
        for (i = 0; i < 40; i++) {
            int k = i % 20 < 11 ? i % 20 : 20 - i % 20;
            note(s, i * 60, 90, SQUARE, scale[k], scale[k], 150, i % 2 ? 120 : -120, 0);
            note(s, i * 60, 90, TRIANGLE, scale[k] / 2, scale[k] / 2, 150, 0, 0);
        }
        bell(s, 0, 40, 60, 2637, 190);
        note(s, 2400, 900, SQUARE, 1047, 1047, 130, -100, 0);
        note(s, 2400, 900, SQUARE, 1319, 1319, 130, 100, 0);
        note(s, 2400, 900, SQUARE, 1568, 1568, 130, 0, 0);
        note(s, 2400, 900, TRIANGLE, 262, 262, 300, 0, 0);
        break;
    case G64_SLOTSND_JACKPOT:
        /* Ten seconds: a siren that sweeps, an alarm bell, a tune that climbs by a step each bar, and coins. */
        for (i = 0; i < 20; i++) {
            note(s, i * 500, 250, SQUARE, 620, 1240, 120, -200, 1);
            note(s, i * 500 + 250, 250, SQUARE, 1240, 620, 120, 200, 1);
        }
        bell(s, 0, 100, 100, 3136, 170);
        for (i = 0; i < 125; i++) {
            static const int run[8] = {0, 2, 3, 5, 3, 2, 3, 5};
            int k = run[i % 8] + (i / 16) % 5;
            note(s, i * 80, 100, SQUARE, scale[k], scale[k], 140, i % 2 ? 90 : -90, 0);
            if (i % 4 == 0)
                note(s, i * 80, 300, TRIANGLE, scale[k] / 4, scale[k] / 4, 260, 0, 0);
            if (i % 2 == 0)
                note(s, i * 80, 24, NOISE, 7000, 7000, 110, 0, 0);
        }
        for (i = 0; i < 30; i++)
            coin(s, 400 + i * 310 + (int)(next(s) % 120), 120);
        break;
    case G64_SLOTSND_BACK:
        note(s, 0, 110, SQUARE, 740, 370, 260, 0, 0);
        break;
    case G64_SLOTSND_CASHOUT:
        fade_all(s);
        for (i = 0; i < 12; i++)
            coin(s, i * 38 + (int)(next(s) % 20), 150);
        note(s, 0, 420, TRIANGLE, 880, 220, 160, 0, 0);
        break;
    case G64_SLOTSND_CANCEL:
        fade_all(s);
        break;
    default:
        break;
    }
}

int g64_slotsnd_active(const g64_slotsnd *s) {
    int i;
    if (s->spin || s->humAmp > 16 || s->clickLeft > 0)
        return 1;
    for (i = 0; i < G64_SLOTSND_VOICES; i++)
        if (s->v[i].left)
            return 1;
    return 0;
}

/* A voice's sample, -32768 to 32767, at its phase. */
static int32_t wave_at(g64_slotsnd *s, const g64_slotsnd_voice *v) {
    int32_t x = (int32_t)(v->ph >> 16) - 32768;
    switch (v->wave) {
    case SQUARE:
        return x < 0 ? -22000 : 22000;
    case TRIANGLE:
        return (x < 0 ? -x : x) * 2 - 32768;
    case SINE:
        return (int32_t)(((int64_t)x * (32768 - (x < 0 ? -x : x))) >> 13);
    default:
        return (int32_t)(next(s) >> 16) - 32768;
    }
}

#define BLOCK 256

void g64_slotsnd_mix(g64_slotsnd *s, int16_t *out, int frames) {
    int32_t acc[BLOCK * 2];
    while (frames > 0) {
        int n = frames < BLOCK ? frames : BLOCK, i, k, any = 0;
        memset(acc, 0, sizeof(int32_t) * 2 * (size_t)n);
        for (k = 0; k < G64_SLOTSND_VOICES; k++) {
            g64_slotsnd_voice *v = &s->v[k];
            if (v->left == 0)
                continue;
            any = 1;
            for (i = 0; i < n && v->left > 0; i++) {
                int32_t x;
                if (v->wait > 0) {
                    v->wait--;
                    continue;
                }
                x = (int32_t)(((int64_t)wave_at(s, v) * v->amp) >> 16);
                if (v->left < 64)
                    x = x * v->left >> 6;
                acc[i * 2] += x * (256 - v->pan) >> 8;
                acc[i * 2 + 1] += x * (256 + v->pan) >> 8;
                v->ph += v->inc;
                v->inc += (uint32_t)v->slide;
                v->amp -= (int32_t)(((int64_t)v->amp * v->decay) >> 24);
                v->left--;
            }
        }
        /* The reels: a low hum and a rattle of clicks, faster with more reels. */
        if (s->spin || s->humAmp > 16 || s->clickLeft > 0) {
            int32_t to = s->spin * 2600, humInc = (int32_t)inc_of(s, 70 + s->spin * 22);
            any = 1;
            for (i = 0; i < n; i++) {
                int32_t x, h = (int32_t)(s->humPh >> 16) - 32768;
                s->humAmp += (to - s->humAmp) >> 8;
                s->humPh += (uint32_t)humInc;
                x = ((h < 0 ? -h : h) * 2 - 32768) * (s->humAmp >> 4) >> 12;
                if (s->spin && ++s->click >= s->clickEvery) {
                    s->click = 0;
                    s->clickEvery = s->rate / (14 * s->spin) + (int32_t)(next(s) % 200);
                    s->clickLeft = s->rate / 400;
                }
                if (s->clickLeft > 0) {
                    s->clickLeft--;
                    x += ((int32_t)(next(s) >> 16) - 32768) * 5 >> 5;
                }
                acc[i * 2] += x;
                acc[i * 2 + 1] += x;
            }
        }
        if (any)
            for (i = 0; i < n * 2; i++) {
                /* Full volume is six tenths of full scale: the jackpot is loud, and the game's own sound still fits. */
                int32_t x = (int32_t)(((int64_t)acc[i] * s->gain * 6) / 10000);
                /* A soft knee above three quarters of full scale. */
                if (x > 24576)
                    x = 24576 + (x - 24576) / 4;
                else if (x < -24576)
                    x = -24576 + (x + 24576) / 4;
                x += out[i];
                out[i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
            }
        out += n * 2;
        frames -= n;
    }
}
