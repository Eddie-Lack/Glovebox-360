/* Swap packs' sounds: a player's own WAV files in place of the game's sound effects and songs, on this machine only
 * (docs/swap-packs.md).
 *
 * In a swap pack's folder (swappack.h):
 *   sounds/NUMBER[-WORDS].wav   in place of the game's effect NUMBER
 *   music/NUMBER[-WORDS].wav    in place of the game's song NUMBER
 * A sound plays once. A sound whose name ends in "-loop.wav" plays again from its start until the game stops it. A
 * song always plays again from its start.
 *
 * The mixer plays them next to the sound player (soundout.c), on the device's thread. It never reaches the game:
 * the game asks for the same effects and songs whatever plays them.
 *
 * The readers take bytes that anyone may have written, and never read or write outside them
 * (tests/fuzz/soundswap_fuzz.c). */
#ifndef G64_SOUNDSWAP_H
#define G64_SOUNDSWAP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_WAV_MAX (64u << 20)      /* the largest WAV file */
#define G64_WAV_RATE_MIN 4000        /* the lowest and highest sample rates */
#define G64_WAV_RATE_MAX 96000
#define G64_SOUND_NUMBER_MAX 1023    /* the highest effect or song number */

/* Decodes a WAV file of PCM samples: 8, 16 or 24 bits, 1 or 2 channels, G64_WAV_RATE_MIN to G64_WAV_RATE_MAX. The
   samples come out as 16 bits, two channels, left first. Returns 0 with *pcm from malloc, or -1 with the reason in
   why. */
int g64_wav_decode(const uint8_t *data, size_t n, int16_t **pcm, int *frames, int *rate, char *why, size_t whySize);

/* The number that a sound's file name gives: 1 to 4 digits, 0 to G64_SOUND_NUMBER_MAX, then nothing or "-" and
   more, and the name ends in ".wav" (in any case). *loop is 1 when the name ends in "-loop.wav" (in any case).
   Returns 1, or 0. */
int g64_sound_name(const char *name, int *number, int *loop);

/* A sound read from a file: 16 bits, two channels. */
typedef struct {
    int16_t *pcm;
    int frames, rate, loop;
} g64_snd_clip;

/* The sounds of the swap packs that are on: an effect's and a song's by number, the first one added kept. */
typedef struct {
    g64_snd_clip effect[G64_SOUND_NUMBER_MAX + 1], song[G64_SOUND_NUMBER_MAX + 1];
    uint64_t bytes;
} g64_snd_swaps;

/* Adds a sound; the table takes pcm. Returns 1, 0 when the number had one (pcm is freed), or -1 when the table's
   sounds would hold more than G64_SND_SWAPS_MAX bytes together (pcm is freed). */
#define G64_SND_SWAPS_MAX (512ull << 20)
int g64_snd_swaps_add(g64_snd_swaps *t, int song, int number, int16_t *pcm, int frames, int rate, int loop);
void g64_snd_swaps_clear(g64_snd_swaps *t);
/* The swap for an effect or a song, or NULL. */
const g64_snd_clip *g64_snd_swaps_find(const g64_snd_swaps *t, int song, int number);

/* The mixer: up to G64_SNDMIX_VOICES effects and one song. A voice's handle has the bits of G64_SNDMIX_TAG, which
   the sound player's own handles don't reach. vol is the game's, 0 to 255: 128 plays the sound at its own volume.
   pan is 0 (left) to 255 (right), 128 the middle. pitch 128 is the sound's own, and each 10 more or less is a
   semitone. */
#define G64_SNDMIX_VOICES 32
#define G64_SNDMIX_TAG 0x7E000000
typedef struct {
    const g64_snd_clip *clip;
    double pos, step;
    int vol, pan, handle;
} g64_snd_voice;
typedef struct {
    int rate;
    unsigned serial;
    g64_snd_voice voice[G64_SNDMIX_VOICES];
    g64_snd_voice song;
} g64_sndmix;

void g64_sndmix_init(g64_sndmix *m, int rate);
/* Starts an effect's clip. Returns its handle; with every voice busy, the one nearest its end makes room. */
int g64_sndmix_start(g64_sndmix *m, const g64_snd_clip *clip, int vol, int pan, int pitch);
/* 1 when handle is one of the mixer's (playing or not). */
int g64_sndmix_owns(int handle);
void g64_sndmix_set(g64_sndmix *m, int handle, int vol, int pan, int pitch);
void g64_sndmix_stop(g64_sndmix *m, int handle);
void g64_sndmix_stop_all(g64_sndmix *m);
/* The song's clip, NULL for none. The same clip again goes on where it is. */
void g64_sndmix_song(g64_sndmix *m, const g64_snd_clip *clip);
/* Adds the voices to frames of 16-bit stereo, at the gains in thousandths (1000 is full). */
void g64_sndmix_mix(g64_sndmix *m, int16_t *out, int frames, int effectsGain, int musicGain);

#ifdef __cplusplus
}
#endif

#endif
