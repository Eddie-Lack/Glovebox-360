/* Glod's race sound (podsound.h). Levels and envelopes are Q16 (65536 is 1). Oscillators are 32-bit phases. The
   filters are one-pole low-passes on samples with 8 more bits. */
#include "podsound.h"

#include <string.h>

#define Q16(x) ((int32_t)((x) * 65536.0 + 0.5))
#define ONE 65536

/* The loudness of each part at full level. */
#define ENGINE_SCALE Q16(0.16)
#define RASP_SCALE Q16(0.10)
#define ROAR_SCALE Q16(0.16)
#define NEAR_SCALE Q16(0.10)
#define CRACKLE_SCALE Q16(0.20)
#define HEAT_SCALE Q16(0.05)
#define TONE_SCALE Q16(0.10)
#define BOOM_SCALE Q16(0.45)
#define WHOOSH_SCALE Q16(0.18)
#define REPAIR_SCALE Q16(0.04)

/* The engine's pitch, in Hz: at rest, and what full speed adds. A boost adds more. */
#define ENGINE_HZ 55
#define ENGINE_SPEED_HZ 170
#define ENGINE_BOOST_HZ 45
/* The heat warning's tone and the countdown's tones, in Hz. */
#define HEAT_HZ 1400
#define BEEP_HZ 880
#define GO_HZ 1320
#define CLICK_HZ 2200
#define CHIME_HZ 1047
#define CHIME2_HZ 1568

static uint32_t next(g64_podsnd *s) {
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

/* White noise from -32768 to 32767. */
static int32_t noise(g64_podsnd *s) { return (int32_t)(next(s) >> 16) - 32768; }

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

/* Returns the filtered sample with 8 more bits. */
static int32_t lp(int32_t *y, int32_t x, int32_t coef) {
    *y += (int32_t)(((int64_t)x * 256 - *y) * coef >> 16);
    return *y;
}

static void glide(int32_t *y, int32_t to, int32_t coef) { *y += (int32_t)((int64_t)(to - *y) * coef >> 24); }

static int32_t mul16(int32_t x, int32_t q16) { return (int32_t)((int64_t)x * q16 >> 16); }

/* A phase step for f Hz, f in Q16: the step is f / rate of the whole 32-bit circle. */
static uint32_t inc(int64_t f, int rate) { return (uint32_t)((f << 16) / rate); }

/* A saw from -32768 to 32767, and a square. */
static int32_t saw(uint32_t ph) { return (int32_t)(ph >> 16) - 32768; }
static int32_t square(uint32_t ph) { return ph < 0x80000000u ? 24000 : -24000; }

/* A thousandth value as Q16. */
static int32_t milli(int v) {
    if (v < 0)
        v = 0;
    if (v > 2000)
        v = 2000;
    return (int32_t)((int64_t)v * ONE / 1000);
}

void g64_podsnd_init(g64_podsnd *s, int rate, uint32_t seed) {
    memset(s, 0, sizeof *s);
    if (rate < 8000)
        rate = 8000;
    s->rate = rate;
    s->rng = seed ? seed : 0x510E527Fu;
    s->coefGlide = tau_coef(60, rate);
    s->coefQuick = tau_coef(15, rate);
    s->nearPitch = ONE;
}

void g64_podsnd_set(g64_podsnd *s, const g64_podsnd_mix *m, int gain) {
    s->want = *m;
    if (gain < 0)
        gain = 0;
    if (gain > 1000)
        gain = 1000;
    s->gain = milli(gain);
}

void g64_podsnd_trigger(g64_podsnd *s, int kind) {
    switch (kind) {
    case G64_PODSND_BEEP:
    case G64_PODSND_GO:
    case G64_PODSND_CLICK:
    case G64_PODSND_CHIME:
        s->tone = ONE;
        s->toneFreq = kind == G64_PODSND_BEEP ? BEEP_HZ : kind == G64_PODSND_GO ? GO_HZ
                      : kind == G64_PODSND_CLICK ? CLICK_HZ : CHIME_HZ;
        /* The tone holds this many samples, then decays. */
        s->toneLeft = s->rate / (kind == G64_PODSND_GO ? 3 : kind == G64_PODSND_CLICK ? 60 : kind == G64_PODSND_CHIME ? 8 : 7);
        s->toneDecay = tau_coef(kind == G64_PODSND_CHIME ? 250 : 30, s->rate);
        s->chime2Freq = kind == G64_PODSND_CHIME ? CHIME2_HZ : 0;
        break;
    case G64_PODSND_BOOST:
        s->whoosh = ONE;
        s->whooshAge = 0;
        break;
    case G64_PODSND_BOOM:
        s->boom = ONE;
        break;
    default:
        break;
    }
}

int g64_podsnd_active(const g64_podsnd *s) {
    return s->want.running || s->level > 64 || s->tone > 64 || s->boom > 64 || s->whoosh > 64 || s->crackle > 64;
}

static int16_t clip(int32_t v) { return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

void g64_podsnd_mix_into(g64_podsnd *s, int16_t *out, int frames) {
    const g64_podsnd_mix *m = &s->want;
    int32_t coefEngine, coefRoar = lp_coef(900, s->rate), coefRasp = lp_coef(3000, s->rate);
    int32_t coefNear = lp_coef(700, s->rate), coefBoom = lp_coef(500, s->rate), coefBoomLow = lp_coef(120, s->rate);
    int32_t coefHiss = lp_coef(5000, s->rate), boomDecay = tau_coef(700, s->rate), whooshDecay = tau_coef(350, s->rate);
    int32_t crackleDecay = tau_coef(3, s->rate);
    int i;
    if (!g64_podsnd_active(s))
        return;
    /* The engine's filter opens with speed: once a call is often enough. */
    coefEngine = lp_coef(350 + (int)((int64_t)s->speed * 1400 >> 16), s->rate);
    for (i = 0; i < frames; i++) {
        int32_t engine, rasp, roar, nearS, l, r, x, n;
        int64_t hz;
        /* The glides toward what the race shows. */
        glide(&s->level, m->running ? ONE : 0, s->coefGlide);
        glide(&s->speed, milli(m->speed), s->coefGlide);
        glide(&s->boost, milli(m->boost), s->coefGlide);
        glide(&s->damage, milli(m->damage), s->coefGlide);
        glide(&s->fire, milli(m->fire), s->coefGlide);
        glide(&s->repair, milli(m->repair), s->coefGlide);
        glide(&s->nearGain, milli(m->nearGain), s->coefGlide);
        glide(&s->nearPitch, milli(m->nearPitch), s->coefGlide);
        glide(&s->nearPan, (int32_t)((int64_t)(m->nearPan < -1000 ? -1000 : m->nearPan > 1000 ? 1000 : m->nearPan) * ONE / 1000),
              s->coefGlide);
        /* This machine's engines. */
        hz = ENGINE_HZ * (int64_t)ONE + (int64_t)ENGINE_SPEED_HZ * s->speed + (int64_t)ENGINE_BOOST_HZ * s->boost;
        s->ph1 += inc(hz, s->rate);
        s->ph2 += inc(hz + hz / 140, s->rate);
        s->ph3 += inc(hz / 2, s->rate);
        /* The second saw is quieter: its slow beat against the first stays shallow. */
        engine = lp(&s->lpEngine, (saw(s->ph1) * 2 + saw(s->ph2)) / 3 + square(s->ph3) / 3, coefEngine) >> 8;
        engine = mul16(engine, ENGINE_SCALE / 2 + mul16(ENGINE_SCALE, s->speed) / 2);
        /* A worn engine rasps: noise in time with the engine's wave. */
        n = noise(s);
        rasp = lp(&s->lpRasp, s->ph1 < 0x60000000u ? n : n / 5, coefRasp) >> 8;
        rasp = mul16(mul16(rasp, RASP_SCALE), s->damage);
        /* The boost's roar, and a soft hiss while it repairs. */
        roar = mul16(mul16(lp(&s->lpRoar, noise(s), coefRoar) >> 8, ROAR_SCALE), s->boost);
        roar += mul16(mul16(lp(&s->lpHiss, noise(s), coefHiss) >> 8, REPAIR_SCALE), s->repair);
        /* The nearest other pod. */
        s->phNear += inc((ENGINE_HZ * (int64_t)ONE + (int64_t)ENGINE_SPEED_HZ * ONE / 2) * (s->nearPitch >> 4) >> 12, s->rate);
        nearS = mul16(mul16(lp(&s->lpNear, saw(s->phNear), coefNear) >> 8, NEAR_SCALE), s->nearGain);
        x = mul16(engine + rasp + roar, s->level);
        l = x, r = x;
        {
            int32_t panR = (ONE + s->nearPan) / 2, panL = ONE - panR;
            l += mul16(mul16(nearS, s->level), panL);
            r += mul16(mul16(nearS, s->level), panR);
        }
        /* A fire's crackle: about 40 clicks a second. */
        if (s->fire > 1000 && (next(s) & 0xFFFF) < (uint32_t)(40 * 65536 / s->rate))
            s->crackle = ONE / 2 + (int32_t)(next(s) & 0x7FFF);
        if (s->crackle > 0) {
            int32_t c = mul16(mul16(noise(s), CRACKLE_SCALE), s->crackle);
            l += c, r += c;
            s->crackle -= (int32_t)((int64_t)s->crackle * crackleDecay >> 24) + 1;
            if (s->crackle < 0)
                s->crackle = 0;
        }
        /* The heat warning: a tone, on a fifth of a second and off as long. */
        if (m->heat > 0 && m->running) {
            s->phBeepGate += inc(5 * (int64_t)ONE / 2, s->rate);
            if (s->phBeepGate < 0x80000000u) {
                s->phTone += inc((int64_t)HEAT_HZ * ONE, s->rate);
                x = mul16(square(s->phTone), HEAT_SCALE);
                l += x, r += x;
            }
        }
        /* An event's tone. */
        if (s->tone > 0) {
            s->phTone += inc((int64_t)s->toneFreq * ONE, s->rate);
            x = mul16(mul16(square(s->phTone) / 2 + saw(s->phTone) / 2, TONE_SCALE), s->tone);
            if (s->chime2Freq) {
                s->phChime2 += inc((int64_t)s->chime2Freq * ONE, s->rate);
                x += mul16(mul16(saw(s->phChime2), TONE_SCALE / 2), s->tone);
            }
            l += x, r += x;
            if (s->toneLeft > 0)
                s->toneLeft--;
            else
                s->tone -= (int32_t)((int64_t)s->tone * s->toneDecay >> 24) + 1;
            if (s->tone < 0)
                s->tone = 0;
        }
        /* An explosion: a burst of noise and a low rumble. */
        if (s->boom > 0) {
            n = noise(s);
            x = (lp(&s->lpBoom, n, coefBoom) >> 8) + (lp(&s->lpBoomLow, n, coefBoomLow) >> 6);
            x = mul16(mul16(x, BOOM_SCALE), s->boom);
            l += x, r += x;
            s->boom -= (int32_t)((int64_t)s->boom * boomDecay >> 24) + 1;
            if (s->boom < 0)
                s->boom = 0;
        }
        /* The boost's whoosh: noise through a filter that opens as it goes. */
        if (s->whoosh > 0) {
            int32_t open = 200 + (s->whooshAge < s->rate ? s->whooshAge * 3000 / s->rate : 3000);
            x = mul16(mul16(lp(&s->lpWhoosh, noise(s), lp_coef(open, s->rate)) >> 8, WHOOSH_SCALE), s->whoosh);
            l += x, r += x;
            s->whooshAge++;
            s->whoosh -= (int32_t)((int64_t)s->whoosh * whooshDecay >> 24) + 1;
            if (s->whoosh < 0)
                s->whoosh = 0;
        }
        l = mul16(l, s->gain);
        r = mul16(r, s->gain);
        out[i * 2] = clip(out[i * 2] + l);
        out[i * 2 + 1] = clip(out[i * 2 + 1] + r);
    }
}

int g64_podsnd_decide(g64_podsnd_read *r, int step, int boosting, int wrecks, int frame, int kinds[4]) {
    int n = 0, k;
    if (!r->primed) {
        r->primed = 1;
        r->step = step;
        r->boosting = boosting;
        r->wrecks = wrecks;
        r->frame = frame;
        for (k = 0; k < G64_PODSND_KINDS; k++)
            r->last[k] = -1000;
        return 0;
    }
#define START(kind)                                                                                                   \
    do {                                                                                                              \
        int d_ = frame - r->last[kind];                                                                               \
        if ((d_ < 0 ? -d_ : d_) > 10 && n < 4) {                                                                      \
            kinds[n++] = kind;                                                                                        \
            r->last[kind] = frame;                                                                                    \
        }                                                                                                             \
    } while (0)
    if (step != r->step && step >= 1 && step <= 3)
        START(G64_PODSND_BEEP);
    if (step == 0 && r->step != 0)
        START(G64_PODSND_GO);
    if (boosting && !r->boosting)
        START(G64_PODSND_BOOST);
    if (wrecks > r->wrecks)
        START(G64_PODSND_BOOM);
#undef START
    r->step = step;
    r->boosting = boosting;
    r->wrecks = wrecks;
    r->frame = frame;
    return n;
}
