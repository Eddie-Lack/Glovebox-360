/* Swap packs' sounds (soundswap.h). */
#include "soundswap.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void say(char *why, size_t size, const char *text) {
    if (why != NULL && size > 0)
        snprintf(why, size, "%s", text);
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* ---- WAV */

int g64_wav_decode(const uint8_t *data, size_t n, int16_t **pcm, int *frames, int *rate, char *why, size_t whySize) {
    size_t at = 12;
    const uint8_t *fmt = NULL, *body = NULL;
    uint32_t fmtSize = 0, bodySize = 0;
    int channels, bits, bytes, i, c;
    uint32_t sampleRate, count;
    int16_t *out;

    *pcm = NULL;
    *frames = *rate = 0;
    if (n > G64_WAV_MAX) {
        say(why, whySize, "the file is too large");
        return -1;
    }
    if (n < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4)) {
        say(why, whySize, "not a WAV file");
        return -1;
    }
    while (n - at >= 8) {
        uint32_t size = le32(data + at + 4);
        const uint8_t *d = data + at + 8;
        if (size > n - at - 8) {
            /* A data chunk cut short keeps what is there, as players do with a file that was cut. */
            if (!memcmp(data + at, "data", 4) && fmt != NULL) {
                body = d;
                bodySize = (uint32_t)(n - at - 8);
                break;
            }
            say(why, whySize, "a chunk runs past the end of the file");
            return -1;
        }
        if (!memcmp(data + at, "fmt ", 4) && fmt == NULL) {
            fmt = d;
            fmtSize = size;
        } else if (!memcmp(data + at, "data", 4) && body == NULL) {
            body = d;
            bodySize = size;
        }
        at += 8 + (size_t)size + (size & 1);
        if (at > n)
            break;
    }
    if (fmt == NULL || fmtSize < 16) {
        say(why, whySize, "the file has no format");
        return -1;
    }
    if (body == NULL) {
        say(why, whySize, "the file has no samples");
        return -1;
    }
    channels = le16(fmt + 2);
    sampleRate = le32(fmt + 4);
    bits = le16(fmt + 14);
    if (le16(fmt) == 0xFFFE) {
        /* WAVE_FORMAT_EXTENSIBLE: the kind is the first two bytes of its subformat. */
        if (fmtSize < 26 || le16(fmt + 24) != 1) {
            say(why, whySize, "the samples aren't PCM");
            return -1;
        }
    } else if (le16(fmt) != 1) {
        say(why, whySize, "the samples aren't PCM");
        return -1;
    }
    if (channels != 1 && channels != 2) {
        say(why, whySize, "a sound has 1 or 2 channels");
        return -1;
    }
    if (bits != 8 && bits != 16 && bits != 24) {
        say(why, whySize, "a sample has 8, 16 or 24 bits");
        return -1;
    }
    if (sampleRate < G64_WAV_RATE_MIN || sampleRate > G64_WAV_RATE_MAX) {
        say(why, whySize, "the sample rate is out of range");
        return -1;
    }
    bytes = bits / 8 * channels;
    count = bodySize / (uint32_t)bytes;
    if (count == 0) {
        say(why, whySize, "the file has no samples");
        return -1;
    }
    out = malloc((size_t)count * 4);
    if (out == NULL) {
        say(why, whySize, "no memory for the sound");
        return -1;
    }
    for (i = 0; i < (int)count; i++) {
        const uint8_t *f = body + (size_t)i * (size_t)bytes;
        int v[2];
        for (c = 0; c < channels; c++) {
            const uint8_t *s = f + c * (bits / 8);
            /* The 16 bits at the top of each sample, signed. */
            if (bits == 8)
                v[c] = ((int)s[0] - 128) * 256;
            else
                v[c] = (int)le16(bits == 16 ? s : s + 1) - ((s[bits / 8 - 1] & 0x80) ? 65536 : 0);
        }
        out[i * 2] = (int16_t)v[0];
        out[i * 2 + 1] = (int16_t)v[channels - 1];
    }
    *pcm = out;
    *frames = (int)count;
    *rate = (int)sampleRate;
    return 0;
}

/* ---- File names */

int g64_sound_name(const char *name, int *number, int *loop) {
    size_t len = strlen(name), i = 0;
    int v = 0;

    while (i < len && i < 5 && name[i] >= '0' && name[i] <= '9')
        v = v * 10 + (name[i++] - '0');
    if (i == 0 || i > 4 || v > G64_SOUND_NUMBER_MAX)
        return 0;
    if (len < i + 4)
        return 0;
    if (len > i + 4 && name[i] != '-')
        return 0;
    if (name[len - 4] != '.' || (name[len - 3] | 0x20) != 'w' || (name[len - 2] | 0x20) != 'a' ||
        (name[len - 1] | 0x20) != 'v')
        return 0;
    *number = v;
    *loop = len >= i + 9 && name[len - 9] == '-' && (name[len - 8] | 0x20) == 'l' && (name[len - 7] | 0x20) == 'o' &&
            (name[len - 6] | 0x20) == 'o' && (name[len - 5] | 0x20) == 'p';
    return 1;
}

/* ---- The table */

int g64_snd_swaps_add(g64_snd_swaps *t, int song, int number, int16_t *pcm, int frames, int rate, int loop) {
    g64_snd_clip *c;
    uint64_t bytes = (uint64_t)frames * 4;
    if (number < 0 || number > G64_SOUND_NUMBER_MAX || pcm == NULL || frames <= 0 || rate <= 0) {
        free(pcm);
        return -1;
    }
    c = song ? &t->song[number] : &t->effect[number];
    if (c->pcm != NULL) {
        free(pcm);
        return 0;
    }
    if (t->bytes + bytes > G64_SND_SWAPS_MAX) {
        free(pcm);
        return -1;
    }
    c->pcm = pcm;
    c->frames = frames;
    c->rate = rate;
    c->loop = loop || song;
    t->bytes += bytes;
    return 1;
}

void g64_snd_swaps_clear(g64_snd_swaps *t) {
    int i;
    for (i = 0; i <= G64_SOUND_NUMBER_MAX; i++) {
        free(t->effect[i].pcm);
        free(t->song[i].pcm);
    }
    memset(t, 0, sizeof *t);
}

const g64_snd_clip *g64_snd_swaps_find(const g64_snd_swaps *t, int song, int number) {
    const g64_snd_clip *c;
    if (number < 0 || number > G64_SOUND_NUMBER_MAX)
        return NULL;
    c = song ? &t->song[number] : &t->effect[number];
    return c->pcm ? c : NULL;
}

/* ---- The mixer */

void g64_sndmix_init(g64_sndmix *m, int rate) {
    memset(m, 0, sizeof *m);
    m->rate = rate > 0 ? rate : 22050;
}

static double step_of(const g64_sndmix *m, const g64_snd_clip *clip, int pitch) {
    return (double)clip->rate / (double)m->rate * pow(2.0, (pitch - 128) / 120.0);
}

static int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

int g64_sndmix_owns(int handle) {
    return (handle & 0x7F000000) == G64_SNDMIX_TAG;
}

int g64_sndmix_start(g64_sndmix *m, const g64_snd_clip *clip, int vol, int pan, int pitch) {
    int i, pick = -1;
    double left = 0.0;
    g64_snd_voice *v;

    if (clip == NULL)
        return 0;
    for (i = 0; i < G64_SNDMIX_VOICES; i++) {
        if (m->voice[i].clip == NULL) {
            pick = i;
            break;
        }
    }
    if (pick < 0) {
        /* The voice nearest its end makes room: a loop has no end, and goes last. */
        for (i = 0; i < G64_SNDMIX_VOICES; i++) {
            const g64_snd_voice *o = &m->voice[i];
            double r = o->clip->loop ? 1e300 : (o->clip->frames - o->pos) / o->step;
            if (pick < 0 || r < left) {
                pick = i;
                left = r;
            }
        }
    }
    v = &m->voice[pick];
    m->serial = (m->serial + 1) & 0x3FFFF;
    v->clip = clip;
    v->pos = 0.0;
    v->step = step_of(m, clip, pitch);
    v->vol = clamp(vol, 0, 255);
    v->pan = clamp(pan, 0, 255);
    v->handle = G64_SNDMIX_TAG | (int)(m->serial << 5) | pick;
    return v->handle;
}

static g64_snd_voice *voice_of(g64_sndmix *m, int handle) {
    g64_snd_voice *v;
    if (!g64_sndmix_owns(handle))
        return NULL;
    v = &m->voice[handle & (G64_SNDMIX_VOICES - 1)];
    return v->clip != NULL && v->handle == handle ? v : NULL;
}

void g64_sndmix_set(g64_sndmix *m, int handle, int vol, int pan, int pitch) {
    g64_snd_voice *v = voice_of(m, handle);
    if (v == NULL)
        return;
    v->vol = clamp(vol, 0, 255);
    v->pan = clamp(pan, 0, 255);
    v->step = step_of(m, v->clip, pitch);
}

void g64_sndmix_stop(g64_sndmix *m, int handle) {
    g64_snd_voice *v = voice_of(m, handle);
    if (v != NULL)
        v->clip = NULL;
}

void g64_sndmix_stop_all(g64_sndmix *m) {
    int i;
    for (i = 0; i < G64_SNDMIX_VOICES; i++)
        m->voice[i].clip = NULL;
    m->song.clip = NULL;
}

void g64_sndmix_song(g64_sndmix *m, const g64_snd_clip *clip) {
    if (clip == m->song.clip)
        return;
    m->song.clip = clip;
    m->song.pos = 0.0;
    m->song.step = clip ? step_of(m, clip, 128) : 0.0;
    m->song.vol = 128;
    m->song.pan = 128;
}

/* Adds one voice: each output frame takes the clip's frame at the voice's place, with the next one weighed in. */
static void mix_voice(g64_snd_voice *v, int *acc, int frames, int gain) {
    const g64_snd_clip *c = v->clip;
    /* The pan as the sound player's: full on both sides in the middle, the far side falling off at the edges. */
    int gl = (int)((long long)gain * v->vol / 128 * (v->pan <= 128 ? 128 : 255 - v->pan) / 128);
    int gr = (int)((long long)gain * v->vol / 128 * (v->pan >= 128 ? 128 : v->pan) / 128);
    int i;
    for (i = 0; i < frames; i++) {
        int k = (int)v->pos, k2;
        double f;
        if (k >= c->frames) {
            if (!c->loop) {
                v->clip = NULL;
                return;
            }
            v->pos -= c->frames * (double)(int)(v->pos / c->frames);
            k = (int)v->pos;
            if (k >= c->frames)
                k = 0;
        }
        k2 = k + 1 < c->frames ? k + 1 : c->loop ? 0 : k;
        f = v->pos - k;
        acc[i * 2] += (int)((c->pcm[k * 2] * (1.0 - f) + c->pcm[k2 * 2] * f) * gl / 1000);
        acc[i * 2 + 1] += (int)((c->pcm[k * 2 + 1] * (1.0 - f) + c->pcm[k2 * 2 + 1] * f) * gr / 1000);
        v->pos += v->step;
    }
}

void g64_sndmix_mix(g64_sndmix *m, int16_t *out, int frames, int effectsGain, int musicGain) {
    int acc[512 * 2];
    int done = 0, i, any = m->song.clip != NULL;

    for (i = 0; i < G64_SNDMIX_VOICES && !any; i++)
        any = m->voice[i].clip != NULL;
    if (!any)
        return;
    while (done < frames) {
        int n = frames - done > 512 ? 512 : frames - done;
        memset(acc, 0, sizeof(int) * 2 * (size_t)n);
        for (i = 0; i < G64_SNDMIX_VOICES; i++)
            if (m->voice[i].clip != NULL)
                mix_voice(&m->voice[i], acc, n, effectsGain);
        if (m->song.clip != NULL)
            mix_voice(&m->song, acc, n, musicGain);
        for (i = 0; i < n * 2; i++)
            out[(done * 2) + i] = (int16_t)clamp(out[(done * 2) + i] + acc[i], -32768, 32767);
        done += n;
    }
}
