/* Fuzz target for swap packs' sounds (src/client/soundswap.c). The first byte picks the reader: the WAV reader or a
   sound's file name; the rest is its input. A sound that reads goes through the mixer, at its own pitch and an octave
   up and down, as an effect and as a song, and must stay inside its samples. The corpus starts with small WAV files
   of each kind the reader takes. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/soundswap.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0)
        return 0;
    if ((data[0] & 1) == 0) {
        int16_t *pcm = NULL, out[512 * 2];
        int frames, rate;
        char why[96];
        why[0] = 0;
        if (g64_wav_decode(data + 1, size - 1, &pcm, &frames, &rate, why, sizeof why) == 0) {
            g64_snd_clip clip;
            g64_sndmix m;
            int pitch;
            if (pcm == NULL || frames < 1 || rate < G64_WAV_RATE_MIN || rate > G64_WAV_RATE_MAX)
                abort();
            clip.pcm = pcm;
            clip.frames = frames;
            clip.rate = rate;
            clip.loop = data[0] & 2;
            g64_sndmix_init(&m, 22050);
            for (pitch = 8; pitch <= 248; pitch += 120)
                g64_sndmix_start(&m, &clip, 255, data[0], pitch);
            g64_sndmix_song(&m, &clip);
            memset(out, 0, sizeof out);
            g64_sndmix_mix(&m, out, 512, 1000, 1000);
            g64_sndmix_mix(&m, out, 512, 1000, 1000);
            free(pcm);
        } else if (pcm != NULL || why[0] == 0) {
            abort();
        }
    } else {
        char name[300];
        int number, loop;
        size_t n = size - 1 < sizeof name - 1 ? size - 1 : sizeof name - 1;
        memcpy(name, data + 1, n);
        name[n] = 0;
        if (g64_sound_name(name, &number, &loop) && (number < 0 || number > G64_SOUND_NUMBER_MAX))
            abort();
    }
    return 0;
}
