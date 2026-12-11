/* Tests of the basketball mode's arena sound (src/client/crowdsound.c), without the game or a sound device: silence
 * when the match does not run, the levels of the murmur, the cheers and the horn, the volume, a cancel, and the same
 * samples from the same seed.
 *
 * Usage: crowdsound_test [WAV]. With WAV, it also prints the measured levels and writes a 24-second sample of a match's sounds there, at the
 * game's rate: the murmur, a basket at 3 s, a block at 7 s, a three at 9 s, the shot clock's horn at 14 s, the game's
 * end with its horn and roar at 16 s, and the match stopped at 22 s. Exits with 1 if a test fails. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/crowdsound.h"

/* The game's sound player runs at 22050 Hz, which the N64's audio interface makes 22047 Hz. */
#define RATE 22047

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

static int16_t buf[RATE * 2 * 30];

/* The RMS level of n frames, in dB below full scale. */
static double rms_db(const int16_t *s, int n) {
    double sum = 0.0;
    int i;
    for (i = 0; i < n * 2; i++)
        sum += (double)s[i] * s[i];
    sum = sqrt(sum / (n * 2));
    return sum > 0.0 ? 20.0 * log10(sum / 32768.0) : -200.0;
}

static int peak(const int16_t *s, int n) {
    int i, p = 0;
    for (i = 0; i < n * 2; i++)
        if (abs(s[i]) > p)
            p = abs(s[i]);
    return p;
}

/* Renders secs seconds from frame at, in blocks of 1024 frames as the device asks. */
static void render(g64_crowd *c, int at, double secs) {
    int n = (int)(secs * RATE), done = 0;
    while (done < n) {
        int k = n - done < 1024 ? n - done : 1024;
        g64_crowd_mix(c, buf + (size_t)(at + done) * 2, k);
        done += k;
    }
}

static void put16(FILE *f, unsigned v) {
    fputc((int)(v & 255), f);
    fputc((int)(v >> 8 & 255), f);
}

static void put32(FILE *f, unsigned v) {
    put16(f, v & 0xFFFF);
    put16(f, v >> 16);
}

static int write_wav(const char *path, const int16_t *s, int frames) {
    FILE *f = fopen(path, "wb");
    int i;
    if (!f)
        return -1;
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + (unsigned)frames * 4);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, RATE);
    put32(f, RATE * 4);
    put16(f, 4);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, (unsigned)frames * 4);
    for (i = 0; i < frames * 2; i++)
        put16(f, (unsigned)(uint16_t)s[i]);
    return fclose(f);
}

static g64_crowd c, d;
static int verbose;

/* One read of the match; the starts it gives as a string of letters (o ooh, c cheer, b big, r roar, s short horn,
   h horn, l long horn, x cancel), with each side as -, + or 0. */
static const char *decide_value(g64_crowd_read *r, int phase, int kind, int team, int value, int frame, int winner) {
    static char text[32];
    int kinds[4], sides[4], n, i, k = 0;
    n = g64_crowd_decide(r, phase, kind, team, value, frame, winner, kinds, sides);
    for (i = 0; i < n; i++) {
        text[k++] = "ocbrshlx"[kinds[i]];
        text[k++] = sides[i] < 0 ? '-' : sides[i] > 0 ? '+' : '0';
    }
    text[k] = 0;
    return text;
}

static const char *decide(g64_crowd_read *r, int phase, int kind, int team, int frame, int winner) {
    return decide_value(r, phase, kind, team, 0, frame, winner);
}

static void decisions(void) {
    g64_crowd_read r;
    int i;
    memset(&r, 0, sizeof r);
    /* A late join: the basket that was the latest event makes no sound. */
    check(!strcmp(decide(&r, G64_CROWD_PH_SCORED, G64_CROWD_EV_BASKET, 0, 500, 0), ""), "the first read: no sound");
    check(!strcmp(decide(&r, G64_CROWD_PH_SCORED, G64_CROWD_EV_BASKET, 0, 500, 0), ""), "the same event: no sound");
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BASKET, 0, 500, 0), ""), "a new phase alone: no sound");
    check(!strcmp(decide(&r, G64_CROWD_PH_SCORED, G64_CROWD_EV_BASKET, 1, 700, 0), "c+"), "a basket: BLUE's fans cheer");
    for (i = 0; i < 40; i++)
        decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BASKET, 1, 700, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_THREE, 0, 900, 0), "b-"), "a three: a big cheer");
    /* A rollback moves the three a few frames, earlier or later: one cheer. */
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_THREE, 0, 896, 0), ""), "the three moved earlier: no sound");
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_THREE, 0, 903, 0), ""), "the three moved later: no sound");
    /* A rollback takes the three back: the older basket is the latest again. */
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BASKET, 1, 700, 0), "x0"), "the three taken back: a cancel");
    for (i = 0; i < 40; i++)
        decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BASKET, 1, 700, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_STEAL, 1, 1000, 0), "o+"), "a steal: an ooh");
    check(!strcmp(decide(&r, G64_CROWD_PH_SCORED, G64_CROWD_EV_SHOTCLOCK, 1, 1100, 0), "s0o-"),
          "the shot clock: a short horn, and the other side's fans");
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_DUNK, 0, 1200, 0), "b-"), "a dunk: a big cheer");
    check(!strcmp(decide(&r, G64_CROWD_PH_OVERTIME, G64_CROWD_EV_OVERTIME, -1, 1300, 0), "h0r0"),
          "an overtime: the horn and a roar");
    /* A tying basket at the buzzer: SCORED, then the overtime's event in the same read. */
    memset(&r, 0, sizeof r);
    decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_STEAL, 0, 100, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_SCORED, G64_CROWD_EV_OVERTIME, -1, 140, 0), "h0r0"),
          "a basket and the overtime in one read: the horn");
    /* The game's end by its phase, and a basket at the buzzer that hides its event. */
    for (i = 0; i < 40; i++)
        decide(&r, G64_CROWD_PH_OVERTIME, G64_CROWD_EV_OVERTIME, -1, 140, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_GAMEOVER, G64_CROWD_EV_BASKET, 1, 2000, 1), "l0r+c+"),
          "the game's end with a basket: the long horn, a roar for the winners and the basket's cheer");
    check(!strcmp(decide(&r, G64_CROWD_PH_GAMEOVER, G64_CROWD_EV_GAMEOVER, 1, 2001, 1), ""),
          "the game's end's own event: no second horn");
    /* A rollback takes the game's end back. */
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_OVERTIME, -1, 140, 0), "x0"),
          "the game's end taken back: a cancel");
    /* The next game's tip-off after the end: no cancel. */
    memset(&r, 0, sizeof r);
    decide(&r, G64_CROWD_PH_PLAY, 0, -1, 0, 0);
    decide(&r, G64_CROWD_PH_GAMEOVER, G64_CROWD_EV_GAMEOVER, 0, 50, -1);
    check(!strcmp(decide(&r, G64_CROWD_PH_TIPOFF, G64_CROWD_EV_TIPOFF, -1, 0, 0), ""), "the next game's tip-off: no sound, no cancel");
    /* An old event that comes back long after its start is not a cancel. */
    for (i = 0; i < 40; i++)
        decide(&r, G64_CROWD_PH_TIPOFF, G64_CROWD_EV_TIPOFF, -1, 0, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BLOCK, 0, 30, 0), "o-"), "a block: an ooh");
    for (i = 0; i < 40; i++)
        decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_BLOCK, 0, 30, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_STEAL, 1, 10, 0), ""), "an old event much later: no cancel");
    check(g64_crowd_murmur_level(G64_CROWD_PH_SCORED) > g64_crowd_murmur_level(G64_CROWD_PH_PLAY),
          "the murmur is louder after a score");

    /* The sim variant's events. */
    memset(&r, 0, sizeof r);
    decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_TIPOFF, -1, 0, 0);
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_FOUL, 0, 200, 0), "o-"), "a foul: an ooh");
    check(!strcmp(decide_value(&r, G64_CROWD_PH_FREETHROW, G64_CROWD_EV_FREETHROW, 1, 1, 300, 0), "c+"),
          "a free throw in: a cheer");
    check(!strcmp(decide_value(&r, G64_CROWD_PH_FREETHROW, G64_CROWD_EV_FREETHROW, 1, 0, 400, 0), ""),
          "a free throw missed: no sound");
    check(!strcmp(decide(&r, G64_CROWD_PH_PLAY, G64_CROWD_EV_OUT, 1, 500, 0), ""), "out of bounds: no sound");
    check(!strcmp(decide_value(&r, G64_CROWD_PH_BREAK, G64_CROWD_EV_PERIOD, -1, 1, 600, 0), "s0"),
          "a period's end: the short horn");
    check(g64_crowd_murmur_level(G64_CROWD_PH_FREETHROW) < g64_crowd_murmur_level(G64_CROWD_PH_PLAY),
          "the murmur is quiet at a free throw");
    check(g64_crowd_murmur_level(G64_CROWD_PH_BREAK) == g64_crowd_murmur_level(G64_CROWD_PH_PLAY)
              && g64_crowd_murmur_level(G64_CROWD_PH_BREAK) < g64_crowd_murmur_level(G64_CROWD_PH_GAMEOVER),
          "the murmur at a break is as at play, under the game's end");
}

int main(int argc, char **argv) {
    int i, n, same;
    double murmur, basket, big, roar, ooh, horn, after;
    verbose = argc > 1;
    decisions();

    /* Off: the device's samples are not touched. */
    g64_crowd_init(&c, RATE, 1);
    for (i = 0; i < RATE * 2; i++)
        buf[i] = (int16_t)(i * 37 % 2001 - 1000);
    render(&c, 0, 1.0);
    same = 1;
    for (i = 0; i < RATE * 2; i++)
        same &= buf[i] == (int16_t)(i * 37 % 2001 - 1000);
    check(same, "a match that never ran: the game's samples are as they came");
    g64_crowd_trigger(&c, G64_CROWD_CHEER_BIG, 0);
    g64_crowd_trigger(&c, G64_CROWD_HORN_LONG, 0);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 1.0);
    check(peak(buf, RATE) == 0, "a cheer and a horn with the match off: silence");

    /* The murmur alone, at the level of play. */
    g64_crowd_init(&c, RATE, 1);
    g64_crowd_set(&c, 1, 450, 1000);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 4.0);
    murmur = rms_db(buf + RATE * 2 * 2, RATE * 2);
    if (verbose)
        printf("     murmur %.1f dBFS RMS\n", murmur);
    check(murmur > -50.0 && murmur < -36.0, "the murmur is soft: from -50 to -36 dBFS RMS");

    /* The cheers, each in its first second after the murmur. */
    g64_crowd_trigger(&c, G64_CROWD_OOH, -1);
    render(&c, RATE * 4, 1.0);
    ooh = rms_db(buf + RATE * 2 * 4, RATE);
    render(&c, RATE * 5, 4.0);
    g64_crowd_trigger(&c, G64_CROWD_CHEER, -1);
    render(&c, RATE * 9, 1.0);
    basket = rms_db(buf + RATE * 2 * 9, RATE);
    render(&c, RATE * 10, 5.0);
    g64_crowd_trigger(&c, G64_CROWD_CHEER_BIG, 1);
    render(&c, RATE * 15, 1.0);
    big = rms_db(buf + RATE * 2 * 15, RATE);
    render(&c, RATE * 16, 8.0);
    after = rms_db(buf + RATE * 2 * 23, RATE);
    if (verbose)
        printf("     block %.1f, basket %.1f, three %.1f, 8 s later %.1f dBFS RMS\n", ooh, basket, big, after);
    check(ooh > murmur + 1.0 && basket > ooh + 2.0 && big > basket + 1.0, "louder cheers for bigger plays");
    check(big < -20.0, "a big cheer stays under -20 dBFS RMS");
    check(after < murmur + 2.5 && c.cheer < (1 << 28) / 50, "8 s after a cheer only the murmur is left");

    /* The horn and the roar together, the loudest it gets: no clipping. */
    g64_crowd_trigger(&c, G64_CROWD_ROAR, 0);
    g64_crowd_trigger(&c, G64_CROWD_HORN_LONG, 0);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 2.0);
    roar = rms_db(buf + RATE * 2 / 2, RATE);
    n = peak(buf, RATE * 2);
    if (verbose)
        printf("     roar with the horn %.1f dBFS RMS, peak %d\n", roar, n);
    check(n < 32000, "the horn with a roar does not clip");

    /* The horn alone: a tone near its two notes. */
    g64_crowd_init(&c, RATE, 1);
    g64_crowd_set(&c, 1, 0, 1000);
    g64_crowd_trigger(&c, G64_CROWD_HORN, 0);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 1.0);
    horn = rms_db(buf + RATE * 2 / 5, RATE / 2);
    if (verbose)
        printf("     horn %.1f dBFS RMS, peak %d\n", horn, peak(buf, RATE));
    check(horn > -30.0 && horn < -14.0, "the horn: from -30 to -14 dBFS RMS");
    render(&c, RATE, 1.0);
    check(peak(buf + RATE * 2 + RATE, RATE / 2) < 8, "the horn ends: nearly silent 0.4 s after its 1.1 s");

    /* The volume: at 0, nothing is added; at half, about 6 dB less. */
    g64_crowd_init(&c, RATE, 7);
    g64_crowd_init(&d, RATE, 7);
    g64_crowd_set(&c, 1, 450, 0);
    g64_crowd_set(&d, 1, 450, 500);
    g64_crowd_trigger(&c, G64_CROWD_CHEER_BIG, 0);
    g64_crowd_trigger(&d, G64_CROWD_CHEER_BIG, 0);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 2.0);
    check(peak(buf, RATE * 2) == 0, "volume 0: silence");
    render(&d, 0, 2.0);
    big = rms_db(buf, RATE * 2);
    g64_crowd_init(&d, RATE, 7);
    g64_crowd_set(&d, 1, 450, 1000);
    g64_crowd_trigger(&d, G64_CROWD_CHEER_BIG, 0);
    render(&d, RATE * 2, 2.0);
    basket = rms_db(buf + RATE * 2 * 2, RATE * 2);
    check(fabs(basket - big - 6.0) < 0.5, "volume 500: 6 dB below volume 1000");

    /* A cancel: the cheer falls in a quarter second to the murmur. */
    g64_crowd_init(&c, RATE, 3);
    g64_crowd_set(&c, 1, 450, 1000);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 3.0);
    murmur = rms_db(buf + RATE * 2 * 2, RATE);
    g64_crowd_trigger(&c, G64_CROWD_CHEER_BIG, 1);
    g64_crowd_trigger(&c, G64_CROWD_HORN, 0);
    render(&c, RATE * 3, 0.5);
    g64_crowd_trigger(&c, G64_CROWD_CANCEL, 0);
    render(&c, RATE * 3 + RATE / 2, 1.0);
    after = rms_db(buf + (RATE * 3 + RATE / 2 + RATE / 4) * 2, RATE / 2);
    if (verbose)
        printf("     murmur %.1f, 250 ms after a cancel %.1f dBFS RMS\n", murmur, after);
    check(after < murmur + 2.5 && c.cheer < (1 << 28) / 200 && c.horn < (1 << 28) / 200,
          "a cancel: only the murmur is left after 250 ms");

    /* The match stops: silence after 0.5 s, and the samples then are not touched. */
    g64_crowd_set(&c, 0, 450, 1000);
    render(&c, RATE * 5, 0.5);
    check(!g64_crowd_active(&c), "the match stopped: quiet after 0.5 s");
    for (i = 0; i < RATE * 2; i++)
        buf[i] = 1234;
    render(&c, 0, 1.0);
    same = 1;
    for (i = 0; i < RATE * 2; i++)
        same &= buf[i] == 1234;
    check(same, "the match stopped: the game's samples are as they came");

    /* The same seed and calls make the same samples, whatever the device's block size. */
    g64_crowd_init(&c, RATE, 11);
    g64_crowd_init(&d, RATE, 11);
    g64_crowd_set(&c, 1, 600, 800);
    g64_crowd_set(&d, 1, 600, 800);
    g64_crowd_trigger(&c, G64_CROWD_CHEER, 1);
    g64_crowd_trigger(&d, G64_CROWD_CHEER, 1);
    memset(buf, 0, sizeof buf);
    render(&c, 0, 2.0);
    for (i = 0; i < RATE * 2; i += 333)
        g64_crowd_mix(&d, buf + (size_t)(RATE * 2 + i) * 2, i + 333 <= RATE * 2 ? 333 : RATE * 2 - i);
    check(memcmp(buf, buf + RATE * 2 * 2, (size_t)RATE * 2 * 4) == 0, "the same seed: the same samples");

    if (argc > 1) {
        /* The sample: 24 s of a match. */
        g64_crowd_init(&c, RATE, 2026);
        g64_crowd_set(&c, 1, 450, 1000);
        memset(buf, 0, sizeof buf);
        render(&c, 0, 3.0);
        g64_crowd_set(&c, 1, 600, 1000); /* the phase after a score */
        g64_crowd_trigger(&c, G64_CROWD_CHEER, -1);
        render(&c, RATE * 3, 2.0);
        g64_crowd_set(&c, 1, 450, 1000);
        render(&c, RATE * 5, 2.0);
        g64_crowd_trigger(&c, G64_CROWD_OOH, 1);
        render(&c, RATE * 7, 2.0);
        g64_crowd_set(&c, 1, 600, 1000);
        g64_crowd_trigger(&c, G64_CROWD_CHEER_BIG, 1);
        render(&c, RATE * 9, 2.0);
        g64_crowd_set(&c, 1, 450, 1000);
        render(&c, RATE * 11, 3.0);
        g64_crowd_trigger(&c, G64_CROWD_HORN_SHORT, 0);
        render(&c, RATE * 14, 2.0);
        g64_crowd_set(&c, 1, 500, 1000); /* the game's end */
        g64_crowd_trigger(&c, G64_CROWD_HORN_LONG, 0);
        g64_crowd_trigger(&c, G64_CROWD_ROAR, -1);
        render(&c, RATE * 16, 6.0);
        g64_crowd_set(&c, 0, 0, 1000);
        render(&c, RATE * 22, 2.0);
        check(write_wav(argv[1], buf, RATE * 24) == 0, "the sample is written");
    }

    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures ? 1 : 0;
}
