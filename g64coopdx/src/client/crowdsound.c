/* The basketball mode's arena sound (crowdsound.h). Every level and envelope is an int32 in Q28 (1 << 28 is 1). The
   filters are one-pole low-passes on samples with 8 more bits. A band is the difference of two low-passes. */
#include "crowdsound.h"

#include <string.h>

#define ONE (1 << 28)
#define Q16(x) ((int32_t)((x) * 65536.0 + 0.5))

/* The loudness of each part at level 1, Q16. They were set by measuring the rendered sound (tests/net/crowdsound_test.c)
   at full volume: the murmur near -44 dBFS RMS, a big cheer near -27 dBFS RMS, the horn near -20 dBFS RMS. The game's
   whole sound output, music included, measured near -33 dBFS RMS with peaks near -15 dBFS in one 30 s run of level 1.
   The game's start volume plays the crowd about 3 dB lower than full. */
#define MURMUR_SCALE Q16(0.20)
#define CHEER_SCALE Q16(0.30)
#define CLAP_SCALE Q16(0.18)
#define HORN_SCALE Q16(0.15)

/* The horn's two tones, in Hz. Together they make a hard, buzzing chord. */
#define HORN_F1 220
#define HORN_F2 277

static uint32_t next(g64_crowd *c) {
    uint32_t x = c->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rng = x;
    return x;
}

/* White noise from -32768 to 32767. */
static int32_t noise(g64_crowd *c) { return (int32_t)(next(c) >> 16) - 32768; }

/* The coefficient of a one-pole low-pass at f Hz, Q16: w / (1 + w) with w = 2 pi f / rate. */
static int32_t lp_coef(int f, int rate) {
    int64_t w = (int64_t)411775 * f / rate;
    return (int32_t)(w * 65536 / (65536 + w));
}

/* The coefficient of a glide with the time constant ms, Q24. */
static int32_t tau_coef(int ms, int rate) {
    int64_t k = ((int64_t)1 << 24) * 1000 / ((int64_t)ms * rate);
    return (int32_t)(k < 1 ? 1 : k > (1 << 24) - 1 ? (1 << 24) - 1 : k);
}

static int32_t lp(int32_t *y, int32_t x, int32_t coef) {
    *y += (int32_t)(((int64_t)(x * 256) - *y) * coef >> 16);
    return *y;
}

static void glide(int32_t *y, int32_t to, int32_t coef) { *y += (int32_t)((int64_t)(to - *y) * coef >> 24); }

static void decay(int32_t *y, int32_t coef) { *y -= (int32_t)((int64_t)*y * coef >> 24); }

/* x (a sample) times a Q28 level. */
static int32_t scale28(int32_t x, int32_t level) { return (int32_t)((int64_t)x * level >> 28); }

static int32_t scale16(int32_t x, int32_t q16) { return (int32_t)((int64_t)x * q16 >> 16); }

void g64_crowd_init(g64_crowd *c, int rate, uint32_t seed) {
    int ch, k;
    memset(c, 0, sizeof *c);
    if (rate < 8000)
        rate = 8000;
    c->rate = rate;
    c->rng = seed ? seed : 0x9E3779B9u;
    c->coefLow = lp_coef(250, rate);
    c->coefMid = lp_coef(650, rate);
    c->coefHigh = lp_coef(1800, rate);
    c->coefChLow = lp_coef(450, rate);
    c->coefChHigh = lp_coef(3200, rate);
    c->coefMurSmooth = lp_coef(1400, rate);
    c->coefChSmooth = lp_coef(2800, rate);
    c->coefClap = lp_coef(1200, rate);
    c->coefHorn = lp_coef(2400, rate);
    c->coefTalk = tau_coef(60, rate);
    c->coefGlide = tau_coef(600, rate);
    c->coefQuick = tau_coef(40, rate);
    c->coefAttack = tau_coef(120, rate);
    c->clapDecay = tau_coef(6, rate);
    c->coefHornOn = tau_coef(8, rate);
    c->coefHornOff = tau_coef(45, rate);
    c->talkEvery = rate / 6;
    c->inc1 = (uint32_t)(((uint64_t)HORN_F1 << 32) / (uint64_t)rate);
    c->inc2 = (uint32_t)(((uint64_t)HORN_F2 << 32) / (uint64_t)rate);
    for (ch = 0; ch < 2; ch++)
        for (k = 0; k < 2; k++)
            c->talk[ch][k] = c->talkTo[ch][k] = ONE / 2;
    c->gain = 65536;
}

void g64_crowd_set(g64_crowd *c, int running, int level, int gain) {
    level = level < 0 ? 0 : level > 1000 ? 1000 : level;
    gain = gain < 0 ? 0 : gain > 1000 ? 1000 : gain;
    c->running = running != 0;
    c->murmurTo = c->running ? (int32_t)((int64_t)ONE * level / 1000) : 0;
    c->gain = (int32_t)((int64_t)65536 * gain / 1000);
    if (!c->running) {
        c->fading = 1;
        c->cheerHold = 0;
        c->hornLeft = 0;
    }
}

void g64_crowd_trigger(g64_crowd *c, int kind, int side) {
    /* Each cheer: its peak (in percent), its hold and its fall (in ms). */
    static const int cheers[4][3] = {{35, 250, 700}, {70, 600, 1300}, {100, 1000, 1800}, {100, 2500, 2500}};
    static const int horns[3] = {500, 1100, 1800};
    if (!c->running)
        return;
    if (kind == G64_CROWD_CANCEL) {
        c->fading = 1;
        c->cheerHold = 0;
        c->hornLeft = 0;
        return;
    }
    c->fading = 0;
    if (kind >= G64_CROWD_OOH && kind <= G64_CROWD_ROAR) {
        const int *k = cheers[kind - G64_CROWD_OOH];
        int32_t peak = (int32_t)((int64_t)ONE * k[0] / 100);
        /* A smaller cheer does not cut a bigger one short. */
        if (c->cheerHold > 0 && c->cheerPeak > peak)
            return;
        c->cheerPeak = peak;
        c->cheerHold = (int32_t)((int64_t)c->rate * k[1] / 1000);
        c->cheerDecay = tau_coef(k[2], c->rate);
        c->cheerPan = side < 0 ? -Q16(0.6) : side > 0 ? Q16(0.6) : 0;
    } else if (kind >= G64_CROWD_HORN_SHORT && kind <= G64_CROWD_HORN_LONG) {
        int32_t left = (int32_t)((int64_t)c->rate * horns[kind - G64_CROWD_HORN_SHORT] / 1000);
        if (left > c->hornLeft)
            c->hornLeft = left;
    }
}

int g64_crowd_active(const g64_crowd *c) {
    int i;
    if (c->murmurTo > 0 || c->murmur > (1 << 14) || c->cheer > (1 << 14) || c->horn > (1 << 14) || c->cheerHold > 0 ||
        c->hornLeft > 0)
        return 1;
    for (i = 0; i < G64_CROWD_CLAPS; i++)
        if (c->claps[i].amp)
            return 1;
    return 0;
}

static void new_clap(g64_crowd *c) {
    int i;
    for (i = 0; i < G64_CROWD_CLAPS; i++) {
        g64_crowd_clap *k = &c->claps[i];
        if (k->amp)
            continue;
        /* From 0.3 to 1 loud, times 0.4 + 0.6 of the cheer's level; placed round the cheer's side. */
        k->amp = ONE / 10 * 3 + (int32_t)((uint64_t)(next(c) >> 4) * 7 / 10);
        k->amp = scale28(k->amp, ONE / 5 * 2 + scale28(c->cheer, ONE / 5 * 3));
        k->pan = c->cheerPan / 2 + (int32_t)(next(c) >> 16) - 32768;
        k->lp = 0;
        return;
    }
}

void g64_crowd_mix(g64_crowd *c, int16_t *out, int frames) {
    int i, ch, j;
    if (frames <= 0)
        return;
    if (!g64_crowd_active(c)) {
        /* Quiet: the levels rest at 0 and the device's samples stay as they are. */
        c->murmur = c->cheer = c->horn = 0;
        return;
    }
    for (i = 0; i < frames; i++) {
        int32_t mix[2] = {0, 0}, h, hornS, cheerQ;
        uint64_t p;
        /* The levels. */
        glide(&c->murmur, c->murmurTo, c->running ? c->coefGlide : c->coefQuick);
        if (c->fading) {
            decay(&c->cheer, c->coefQuick);
            decay(&c->horn, c->coefQuick);
        } else {
            if (c->cheerHold > 0) {
                glide(&c->cheer, c->cheerPeak, c->coefAttack);
                c->cheerHold--;
            } else {
                decay(&c->cheer, c->cheerDecay);
            }
            if (c->hornLeft > 0) {
                glide(&c->horn, ONE, c->coefHornOn);
                c->hornLeft--;
            } else {
                decay(&c->horn, c->coefHornOff);
            }
        }
        if (--c->talkCount <= 0) {
            c->talkCount = c->talkEvery;
            for (ch = 0; ch < 2; ch++)
                for (j = 0; j < 2; j++)
                    c->talkTo[ch][j] = ONE / 4 + (int32_t)((uint64_t)(next(c) >> 4) * 3 / 4);
        }
        for (ch = 0; ch < 2; ch++)
            for (j = 0; j < 2; j++)
                glide(&c->talk[ch][j], c->talkTo[ch][j], c->coefTalk);
        /* The murmur and the cheer, each ear from its own noise. */
        for (ch = 0; ch < 2; ch++) {
            int32_t x = noise(c), low, high, m, band, side;
            lp(&c->lpLow[ch], x, c->coefLow);
            lp(&c->lpMid[ch], x, c->coefMid);
            lp(&c->lpHigh[ch], x, c->coefHigh);
            low = (c->lpMid[ch] - c->lpLow[ch]) >> 8;
            high = (c->lpHigh[ch] - c->lpMid[ch]) >> 8;
            m = scale28(low, c->talk[ch][0]) + scale28(high, c->talk[ch][1]) * 3 / 4;
            /* A second pole: voices through a hall, not hiss. */
            m = lp(&c->murSmooth[ch], m, c->coefMurSmooth) >> 8;
            mix[ch] += scale16(scale28(m, c->murmur), MURMUR_SCALE);
            if (c->cheer > (1 << 14)) {
                x = noise(c);
                lp(&c->chLow[ch], x, c->coefChLow);
                lp(&c->chHigh[ch], x, c->coefChHigh);
                band = (c->chHigh[ch] - c->chLow[ch]) >> 8;
                band = lp(&c->chSmooth[ch], band, c->coefChSmooth) >> 8;
                /* Louder on the scoring side: 1 - pan/2 on the left, 1 + pan/2 on the right. */
                side = 65536 + (ch ? c->cheerPan : -c->cheerPan) / 2;
                band = scale28(band, ONE / 5 * 3 + c->talk[ch][1] / 5 * 2);
                mix[ch] += scale16(scale16(scale28(band, c->cheer), side), CHEER_SCALE);
            }
        }
        /* Claps: about 45 a second at a full cheer. */
        cheerQ = c->cheer >> 12;
        p = (uint64_t)cheerQ * 45 * 65536 / (uint64_t)c->rate;
        if (!c->fading && cheerQ > 0 && (uint64_t)next(c) < p)
            new_clap(c);
        for (j = 0; j < G64_CROWD_CLAPS; j++) {
            g64_crowd_clap *k = &c->claps[j];
            int32_t x, s;
            if (!k->amp)
                continue;
            x = noise(c);
            lp(&k->lp, x, c->coefClap);
            s = scale28(x - (k->lp >> 8), k->amp);
            s = scale16(s, CLAP_SCALE);
            mix[0] += scale16(s, 65536 - k->pan);
            mix[1] += scale16(s, 65536 + k->pan);
            decay(&k->amp, c->fading ? c->coefQuick : c->clapDecay);
            if (k->amp < (1 << 16))
                k->amp = 0;
        }
        /* The horn. */
        c->ph1 += c->inc1;
        c->ph2 += c->inc2;
        if (c->horn > (1 << 14) || c->hornLeft > 0) {
            h = (((int32_t)(c->ph1 >> 16) - 32768) + ((int32_t)(c->ph2 >> 16) - 32768)) / 2;
            lp(&c->hornLp[0], h, c->coefHorn);
            h = lp(&c->hornLp[1], c->hornLp[0] >> 8, c->coefHorn) >> 8;
            /* A soft clip of the tone pushed 1.6 times over: (3y - y^3) / 2 on -1..1. */
            h = h * 8 / 5;
            h = h > 32767 ? 32767 : h < -32767 ? -32767 : h;
            hornS = (int32_t)((3 * (int64_t)h - (int64_t)h * h / 32768 * h / 32768) / 2);
            hornS = scale16(scale28(hornS, c->horn), HORN_SCALE);
            mix[0] += hornS;
            mix[1] += hornS;
        }
        for (ch = 0; ch < 2; ch++) {
            int32_t v = out[i * 2 + ch] + scale16(mix[ch], c->gain);
            out[i * 2 + ch] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    if (!c->running && !g64_crowd_active(c))
        c->murmur = c->cheer = c->horn = 0;
}

int g64_crowd_murmur_level(int phase) {
    /* Louder at the tip-off, after a score, at the game's end and in an overtime. Quiet at a free throw. A break
       between periods is as loud as play. */
    return phase == G64_CROWD_PH_SCORED      ? 600
           : phase == G64_CROWD_PH_PLAY      ? 450
           : phase == G64_CROWD_PH_TIPOFF    ? 500
           : phase == G64_CROWD_PH_FREETHROW ? 380
           : phase == G64_CROWD_PH_BREAK     ? 450
                                             : 550;
}

static int put(g64_crowd_read *r, int *n, int kinds[4], int sides[4], int kind, int side) {
    int i;
    if (*n >= 4)
        return 0;
    for (i = 0; i < *n; i++)
        if (kind == G64_CROWD_CANCEL && kinds[i] == G64_CROWD_CANCEL)
            return 0;
    kinds[*n] = kind;
    sides[*n] = side;
    (*n)++;
    if (kind != G64_CROWD_CANCEL)
        r->started = r->reads;
    return 1;
}

int g64_crowd_decide(g64_crowd_read *r, int phase, int kind, int team, int value, int frame, int winner, int kinds[4],
                     int sides[4]) {
    int n = 0, recent, side, moved;
    r->reads++;
    if (!r->primed) {
        /* What already happened (a match that runs when this machine joins or comes into the level) makes no sound. */
        r->primed = 1;
        r->kind = kind;
        r->frame = frame;
        r->phase = phase;
        r->started = r->reads - 1000;
        return 0;
    }
    recent = r->reads - r->started < 30;
    if (phase != r->phase) {
        if (phase == G64_CROWD_PH_GAMEOVER) {
            put(r, &n, kinds, sides, G64_CROWD_HORN_LONG, 0);
            put(r, &n, kinds, sides, G64_CROWD_ROAR, winner < 0 ? -1 : winner > 0 ? 1 : 0);
        } else if (recent && r->phase == G64_CROWD_PH_GAMEOVER && phase != G64_CROWD_PH_TIPOFF) {
            /* The game's end was a prediction. */
            put(r, &n, kinds, sides, G64_CROWD_CANCEL, 0);
        }
        r->phase = phase;
    }
    if (kind == r->kind && frame == r->frame)
        return n;
    moved = kind == r->kind && (frame - r->frame <= 20 && r->frame - frame <= 20);
    if (moved) {
        /* It already made its sound. */
    } else if (frame < r->frame) {
        /* An older event is the latest again. A new game's tip-off starts the match's frames again. */
        if (recent && kind != G64_CROWD_EV_TIPOFF)
            put(r, &n, kinds, sides, G64_CROWD_CANCEL, 0);
    } else {
        side = team == 0 ? -1 : team == 1 ? 1 : 0;
        switch (kind) {
        case G64_CROWD_EV_BASKET:
            put(r, &n, kinds, sides, G64_CROWD_CHEER, side);
            break;
        case G64_CROWD_EV_THREE:
        case G64_CROWD_EV_DUNK:
        case G64_CROWD_EV_FIRE:
            put(r, &n, kinds, sides, G64_CROWD_CHEER_BIG, side);
            break;
        case G64_CROWD_EV_BLOCK:
        case G64_CROWD_EV_STEAL:
        case G64_CROWD_EV_FOUL:
            put(r, &n, kinds, sides, G64_CROWD_OOH, side);
            break;
        case G64_CROWD_EV_FREETHROW:
            if (value)
                put(r, &n, kinds, sides, G64_CROWD_CHEER, side);
            break;
        case G64_CROWD_EV_PERIOD:
            put(r, &n, kinds, sides, G64_CROWD_HORN_SHORT, 0);
            break;
        case G64_CROWD_EV_SHOTCLOCK:
            /* team ran out of time: the other side's fans cheer. */
            put(r, &n, kinds, sides, G64_CROWD_HORN_SHORT, 0);
            put(r, &n, kinds, sides, G64_CROWD_OOH, -side);
            break;
        case G64_CROWD_EV_OVERTIME:
            put(r, &n, kinds, sides, G64_CROWD_HORN, 0);
            put(r, &n, kinds, sides, G64_CROWD_ROAR, 0);
            break;
        default:
            /* The game's end goes by its phase: a basket at the buzzer can hide its event. */
            break;
        }
    }
    r->kind = kind;
    r->frame = frame;
    return n;
}
