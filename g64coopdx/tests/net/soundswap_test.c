/* Swap packs' sounds (src/client/soundswap.h): the WAV reader, the sounds' names, the table and the mixer, and the
   sounds of a swaps folder (src/client/swapload.h). Usage: soundswap_test WORK. WORK is a folder for the test's own
   files, which it makes, and may hold a run before's. Each line it prints is the same on Linux and Windows. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/soundswap.h"
#include "../../src/client/swapload.h"
#include "../../weemitt/src/port/u8file.h"

static int fails;

static void check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
}

/* A WAV file in buf: fmt's kind, channels, rate and bits, then the data's bytes. extra goes between the two chunks.
   Returns its length. */
static size_t wav(uint8_t *buf, int kind, int channels, int rate, int bits, const void *data, size_t n,
                  const void *extra, size_t extraN) {
    size_t at = 12, fmtSize = kind == 0xFFFE ? 40 : 16;
    uint8_t *f;
    memcpy(buf, "RIFF", 4);
    memcpy(buf + 8, "WAVE", 4);
    memcpy(buf + at, "fmt ", 4);
    buf[at + 4] = (uint8_t)fmtSize;
    buf[at + 5] = buf[at + 6] = buf[at + 7] = 0;
    f = buf + at + 8;
    memset(f, 0, fmtSize);
    f[0] = (uint8_t)kind;
    f[1] = (uint8_t)(kind >> 8);
    f[2] = (uint8_t)channels;
    f[4] = (uint8_t)rate;
    f[5] = (uint8_t)(rate >> 8);
    f[6] = (uint8_t)(rate >> 16);
    f[12] = (uint8_t)(channels * bits / 8);
    f[14] = (uint8_t)bits;
    if (kind == 0xFFFE) {
        f[16] = 22;
        f[24] = 1;
    }
    at += 8 + fmtSize;
    if (extraN > 0)
        memcpy(buf + at, extra, extraN);
    at += extraN;
    memcpy(buf + at, "data", 4);
    buf[at + 4] = (uint8_t)n;
    buf[at + 5] = (uint8_t)(n >> 8);
    buf[at + 6] = buf[at + 7] = 0;
    memcpy(buf + at + 8, data, n);
    at += 8 + n;
    buf[4] = (uint8_t)(at - 8);
    buf[5] = (uint8_t)((at - 8) >> 8);
    buf[6] = buf[7] = 0;
    return at;
}

static int decode(const uint8_t *buf, size_t n, int16_t **pcm, int *frames, int *rate, char *why) {
    return g64_wav_decode(buf, n, pcm, frames, rate, why, 96);
}

static void wav_cases(void) {
    uint8_t buf[512];
    const uint8_t u8[3] = {0, 128, 255};
    const int16_t s16[4] = {-32768, 1000, 32767, -2};
    const uint8_t s24[6] = {0x11, 0x34, 0x12, 0x22, 0xCC, 0xED};
    const uint8_t odd[3] = {'a', 'b', 'c'};
    uint8_t junk[12] = {'L', 'I', 'S', 'T', 3, 0, 0, 0, 1, 2, 3, 0};
    int16_t *pcm;
    int frames, rate;
    char why[96];
    size_t n;

    n = wav(buf, 1, 1, 8000, 8, u8, 3, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) == 0 && frames == 3 && rate == 8000 && pcm[0] == -32768 &&
              pcm[1] == -32768 && pcm[2] == 0 && pcm[3] == 0 && pcm[4] == 32512 && pcm[5] == 32512,
          "8 bits, one channel: both sides");
    free(pcm);
    n = wav(buf, 1, 2, 44100, 16, s16, 8, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) == 0 && frames == 2 && rate == 44100 && pcm[0] == -32768 &&
              pcm[1] == 1000 && pcm[2] == 32767 && pcm[3] == -2,
          "16 bits, two channels");
    free(pcm);
    n = wav(buf, 0xFFFE, 1, 48000, 24, s24, 6, junk, sizeof junk);
    check(decode(buf, n, &pcm, &frames, &rate, why) == 0 && frames == 2 && pcm[0] == 0x1234 && pcm[2] == (int16_t)0xEDCC,
          "24 bits, the extensible format, a chunk it skips");
    free(pcm);
    /* A chunk of odd size takes a byte of padding. */
    {
        uint8_t pad[12] = {'L', 'I', 'S', 'T', 3, 0, 0, 0, 'x', 'y', 'z', 0};
        n = wav(buf, 1, 1, 8000, 16, s16, 8, pad, sizeof pad);
        check(decode(buf, n, &pcm, &frames, &rate, why) == 0 && frames == 4, "a chunk of odd size and its padding");
        free(pcm);
    }
    /* A data chunk that says more than the file holds keeps the whole frames there are. */
    n = wav(buf, 1, 2, 8000, 16, s16, 8, NULL, 0);
    buf[n - 8 - 4] = 200;
    check(decode(buf, n - 2, &pcm, &frames, &rate, why) == 0 && frames == 1, "a data chunk cut short keeps its frames");
    free(pcm);
    /* An odd byte at the end of the samples is no frame. */
    n = wav(buf, 1, 1, 8000, 16, odd, 3, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) == 0 && frames == 1, "half a frame at the end is left out");
    free(pcm);

    n = wav(buf, 3, 1, 8000, 32, s16, 8, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0 && pcm == NULL && strstr(why, "PCM"), "floats: refused");
    n = wav(buf, 1, 3, 8000, 16, s16, 6, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0, "three channels: refused");
    n = wav(buf, 1, 1, 8000, 12, s16, 6, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0, "12 bits: refused");
    n = wav(buf, 1, 1, 3000, 16, s16, 6, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0, "3000 Hz: refused");
    n = wav(buf, 1, 1, 8000, 16, s16, 0, NULL, 0);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0 && strstr(why, "no samples"), "no samples: refused");
    n = wav(buf, 1, 1, 8000, 16, s16, 8, NULL, 0);
    memcpy(buf + 8, "AVI ", 4);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0 && strstr(why, "not a WAV"), "another RIFF file: refused");
    n = wav(buf, 1, 1, 8000, 16, s16, 8, NULL, 0);
    memcpy(buf + 12, "junk", 4);
    check(decode(buf, n, &pcm, &frames, &rate, why) != 0 && strstr(why, "no format"), "no fmt chunk: refused");
    check(decode(buf, 7, &pcm, &frames, &rate, why) != 0, "7 bytes: refused");
}

static void name_cases(void) {
    int number = -1, loop = -1;
    check(g64_sound_name("12.wav", &number, &loop) && number == 12 && !loop, "12.wav");
    check(g64_sound_name("0007-jump.WAV", &number, &loop) && number == 7 && !loop, "0007-jump.WAV");
    check(g64_sound_name("300-engine-loop.wav", &number, &loop) && number == 300 && loop, "300-engine-loop.wav loops");
    check(g64_sound_name("5-LOOP.wav", &number, &loop) && number == 5 && loop, "5-LOOP.wav loops");
    check(g64_sound_name("5-sloop.wav", &number, &loop) && !loop, "5-sloop.wav doesn't");
    check(g64_sound_name("1023.wav", &number, &loop) && number == 1023, "1023, the highest");
    check(!g64_sound_name("1024.wav", &number, &loop), "1024: too high");
    check(!g64_sound_name("12345.wav", &number, &loop), "five digits");
    check(!g64_sound_name("12x.wav", &number, &loop), "a letter after the number");
    check(!g64_sound_name("jump.wav", &number, &loop), "no number");
    check(!g64_sound_name("12.mp3", &number, &loop), "another kind of file");
}

static g64_snd_clip clip_of(int16_t value, int frames, int rate, int loop) {
    g64_snd_clip c;
    int i;
    c.pcm = malloc((size_t)frames * 4);
    for (i = 0; i < frames * 2; i++)
        c.pcm[i] = value;
    c.frames = frames;
    c.rate = rate;
    c.loop = loop;
    return c;
}

static void mixer_cases(void) {
    g64_sndmix m;
    g64_snd_clip a = clip_of(1000, 100, 8000, 0), l = clip_of(-500, 10, 8000, 1);
    int16_t out[400];
    int h, h2, i, k, all = 1;

    g64_sndmix_init(&m, 8000);
    h = g64_sndmix_start(&m, &a, 128, 128, 128);
    check(g64_sndmix_owns(h) && !g64_sndmix_owns(5) && !g64_sndmix_owns(0), "a mixer's handle has its tag");
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 60, 1000, 1000);
    check(out[0] == 1000 && out[1] == 1000 && out[118] == 1000, "volume 128, the middle, full gain: the sound as it is");
    g64_sndmix_mix(&m, out + 120, 60, 1000, 1000);
    check(out[2 * 99] == 1000 && out[2 * 100] == 0 && m.voice[h & 31].clip == NULL,
          "a sound that doesn't loop ends, and its voice is free");
    h = g64_sndmix_start(&m, &a, 64, 0, 128);
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 4, 500, 1000);
    check(out[0] == 250 && out[1] == 0, "half the volume, half the gain, all left");
    g64_sndmix_set(&m, h, 128, 255, 128);
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 4, 1000, 1000);
    check(out[0] == 0 && out[1] == 1000, "set: all right");
    g64_sndmix_stop(&m, h);
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 4, 1000, 1000);
    check(out[0] == 0 && out[1] == 0, "stop");
    h2 = g64_sndmix_start(&m, &l, 128, 128, 248);
    check(h2 != h, "a new start gets a new handle on the same voice");
    g64_sndmix_stop(&m, h);
    check(m.voice[h2 & 31].clip == &l, "the old handle stops nothing");
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 200, 1000, 1000);
    for (i = 0; i < 400; i++)
        all &= out[i] == -500;
    check(all && m.voice[h2 & 31].clip == &l, "a loop plays on, an octave up");
    g64_sndmix_stop_all(&m);
    for (k = 0; k < G64_SNDMIX_VOICES + 1; k++)
        h = g64_sndmix_start(&m, k == 3 ? &a : &l, 128, 128, 128);
    check(m.voice[3].clip == &l, "with every voice busy, the one nearest its end makes room, not a loop");
    g64_sndmix_stop_all(&m);
    g64_sndmix_song(&m, &l);
    memset(out, 0, sizeof out);
    g64_sndmix_mix(&m, out, 4, 1000, 200);
    check(out[0] == -100 && out[1] == -100, "a song at the music's gain");
    /* Two sounds add up and stop at the edge. */
    g64_sndmix_stop_all(&m);
    {
        g64_snd_clip loud = clip_of(30000, 50, 8000, 0);
        g64_sndmix_start(&m, &loud, 128, 128, 128);
        g64_sndmix_start(&m, &loud, 128, 128, 128);
        memset(out, 0, sizeof out);
        g64_sndmix_mix(&m, out, 4, 1000, 1000);
        check(out[0] == 32767, "two loud sounds stop at the edge");
        free(loud.pcm);
    }
    free(a.pcm);
    free(l.pcm);
}

static void table_cases(void) {
    g64_snd_swaps *t = calloc(1, sizeof *t);
    int16_t *p = malloc(8), *q = malloc(8);
    check(g64_snd_swaps_add(t, 0, 12, p, 2, 8000, 0) == 1 && g64_snd_swaps_find(t, 0, 12) != NULL &&
              g64_snd_swaps_find(t, 1, 12) == NULL,
          "an effect, and no song of the same number");
    check(g64_snd_swaps_add(t, 0, 12, q, 2, 8000, 0) == 0, "a second effect of one number isn't kept");
    q = malloc(8);
    check(g64_snd_swaps_add(t, 1, 12, q, 2, 8000, 0) == 1 && g64_snd_swaps_find(t, 1, 12)->loop, "a song loops");
    q = malloc(8);
    check(g64_snd_swaps_add(t, 0, 1024, q, 2, 8000, 0) == -1, "1024 is refused");
    check(t->bytes == 16, "the table counts its bytes");
    g64_snd_swaps_clear(t);
    check(g64_snd_swaps_find(t, 0, 12) == NULL && t->bytes == 0, "clear");
    free(t);
}

static void spit(const char *path, const void *d, size_t n) {
    FILE *f = u8_fopen(path, "wb");
    if (f) {
        fwrite(d, 1, n, f);
        fclose(f);
    }
}

static void folder_cases(const char *work) {
    char swaps[1024], list[1024], p[1200];
    g64_swap_pack packs[4];
    g64_snd_swaps *t = calloc(1, sizeof *t);
    uint8_t buf[256];
    const int16_t s16[4] = {1, 2, 3, 4};
    size_t n;
    int count, added;
    const char *folders[] = {"a", "a/sounds", "a/music", "b", "b/sounds"};
    int i;

    u8_mkdir(work);
    snprintf(swaps, sizeof swaps, "%s/swaps", work);
    snprintf(list, sizeof list, "%s/swaps.txt", work);
    u8_mkdir(swaps);
    u8_remove(list);
    for (i = 0; i < 5; i++) {
        snprintf(p, sizeof p, "%s/%s", swaps, folders[i]);
        u8_mkdir(p);
    }
    snprintf(p, sizeof p, "%s/a/swap.txt", swaps);
    spit(p, "name=A\n", 7);
    snprintf(p, sizeof p, "%s/b/swap.txt", swaps);
    spit(p, "name=B\n", 7);
    n = wav(buf, 1, 2, 8000, 16, s16, 8, NULL, 0);
    snprintf(p, sizeof p, "%s/a/sounds/12-jump.wav", swaps);
    spit(p, buf, n);
    snprintf(p, sizeof p, "%s/a/sounds/12.wav", swaps);
    spit(p, buf, n - 4);
    snprintf(p, sizeof p, "%s/a/sounds/13.wav", swaps);
    spit(p, "RIFF", 4);
    snprintf(p, sizeof p, "%s/a/sounds/notes.txt", swaps);
    spit(p, "x", 1);
    snprintf(p, sizeof p, "%s/a/music/60-title.wav", swaps);
    spit(p, buf, n);
    snprintf(p, sizeof p, "%s/b/sounds/12.wav", swaps);
    spit(p, buf, n);
    count = g64_swaps_scan(swaps, list, packs, 4);
    added = g64_swaps_apply_sounds(swaps, packs, count, t);
    check(count == 2 && added == 2 && packs[0].sounds == 4 && packs[0].soundsUsed == 2 && packs[0].refused == 1 &&
              packs[0].why[0] && packs[1].sounds == 1 && packs[1].soundsUsed == 0,
          "a's effect and song in use, its broken file refused, b's effect of the same number not used");
    check(g64_snd_swaps_find(t, 0, 12) && g64_snd_swaps_find(t, 0, 12)->frames == 2 && g64_snd_swaps_find(t, 1, 60),
          "of a's two files for effect 12, the first by name: 12-jump.wav before 12.wav");
    g64_snd_swaps_clear(t);
    packs[0].on = 0;
    added = g64_swaps_apply_sounds(swaps, packs, count, t);
    check(added == 1 && packs[1].soundsUsed == 1 && !g64_snd_swaps_find(t, 1, 60), "with a off, b's effect is used");
    g64_snd_swaps_clear(t);
    free(t);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: soundswap_test WORK\n");
        return 2;
    }
    wav_cases();
    name_cases();
    mixer_cases();
    table_cases();
    folder_cases(argv[1]);
    printf("%s\n", fails ? "FAILED" : "ok   every case");
    return fails ? 1 : 0;
}
