/* g64coopdx: the library's sound player driven from outside the game (glover.h, glover_sound). The online program's
   own game runs with the stand-in sound player, which plays nothing; this library's real player plays what that game
   asks for. Its game doesn't run: only its sound player does, on the clock that glover_sound_advance gives it. */
#include <math.h>
#include <string.h>

#include "lib.h"
#include "ptr32.h"

/* The sound player (src/audio/mus) and the game's song loader (src/game/sound.c), C linkage. */
int MusStartEffect2(int number, int volume, int pan, int restartflag, int priority);
int MusHandleStop(int handle, int speed);
int MusHandleSetVolume(int handle, int volume);
int MusHandleSetPan(int handle, int pan);
int MusHandleSetFreqOffset(int handle, float offset);
int MusHandleSetTempo(int handle, int tempo);
int MusHandleSetReverb(int handle, int reverb);
void MusStop(int flags, int speed);
void MusSetMasterVolume(int flags, int volume);
void PrepareSong(unsigned char song);
void musAudioAdvance(float retraces);
void musSetGroupGain(int song, int effect);

/* The game's song state (include/sound.h, AudioBanks): its words in port_ram. ptr is word 0, song word 4, handle
   word 5 and current word 6. */
extern uint32_t audioCtrl[8];
/* The second frame buffer, 153600 bytes. This library's game never draws, so it holds the second song of a
   crossfade. Every song fits the room the first buffer gives it, 110528 bytes at most. */
extern unsigned char cfb_16_b[];

/* The crossfade (GLOVER_SOUND_SONG_FADE). The new song starts in the song buffer the old one doesn't use, and the
   old one keeps playing. Over fadeLength retraces the new one rises to the game's volume 80 and the old one falls
   to 0, then stops. fadeOld is the old song's handle, 0 when no fade runs. */
static int32_t fadeOld;
static float fadeAt, fadeLength;
static uint32_t songOff;

static void fade_end(void) {
    if (fadeOld != 0)
        MusHandleStop(fadeOld, 1);
    fadeOld = 0;
}

static void song_fade(int song, int retraces) {
    unsigned char *other;
    uint32_t ptr = audioCtrl[0], off;
    int32_t old;
    fade_end();
    if (song <= 0 || song > 255 || retraces <= 0 || (int)audioCtrl[6] <= 0 || (int)audioCtrl[6] == song ||
        audioCtrl[5] == 0) {
        PrepareSong((unsigned char)(song < 0 || song > 255 ? 0 : song));
        return;
    }
    /* PrepareSong loads the song at ptr plus the second bank's size (songOff, the same for every song). Moving ptr
       for the call moves the song. */
    if (audioCtrl[4] != PORT_P2W(cfb_16_b))
        songOff = audioCtrl[4] - ptr;
    if (songOff == 0) {
        PrepareSong((unsigned char)song);
        return;
    }
    other = audioCtrl[4] == PORT_P2W(cfb_16_b) ? PORT_W2P(unsigned char, ptr + songOff) : cfb_16_b;
    off = songOff;
    old = (int32_t)audioCtrl[5];
    audioCtrl[5] = 0; /* PrepareSong stops this handle: there's none to stop */
    audioCtrl[0] = PORT_P2W(other) - off;
    PrepareSong((unsigned char)song);
    audioCtrl[0] = ptr;
    if (audioCtrl[5] == 0) {
        /* No song started: the old one plays on. */
        audioCtrl[5] = (uint32_t)old;
        return;
    }
    fadeOld = old;
    fadeAt = 0;
    fadeLength = (float)retraces;
    MusHandleSetVolume((int)audioCtrl[5], 0);
}

static void fade_step(float retraces) {
    float t;
    if (fadeOld == 0)
        return;
    fadeAt += retraces;
    t = fadeAt >= fadeLength ? 1.0f : fadeAt / fadeLength;
    /* Equal power: the two songs together sound as loud as one all through the fade. */
    MusHandleSetVolume((int)audioCtrl[5], (int)(80 * sqrtf(t)));
    MusHandleSetVolume(fadeOld, (int)(80 * sqrtf(1.0f - t)));
    if (t >= 1.0f)
        fade_end();
}

typedef struct {
    const GloverSoundCmd *cmds;
    uint32_t count;
    int32_t *handles;
} SoundCall;

static void call_sound(void *arg) {
    SoundCall *s = (SoundCall *)arg;
    uint32_t i;
    for (i = 0; i < s->count; i++) {
        const GloverSoundCmd *c = &s->cmds[i];
        int32_t handle = 0;
        switch (c->op) {
        case GLOVER_SOUND_SONG:
            if (c->a >= 0 && c->a < 256) {
                fade_end();
                PrepareSong((unsigned char)c->a);
            }
            break;
        case GLOVER_SOUND_SONG_FADE:
            song_fade(c->a, c->b > 600 ? 600 : c->b);
            break;
        case GLOVER_SOUND_EFFECT:
            handle = MusStartEffect2(c->a, c->b, c->c, 0, -1);
            if (handle != 0) {
                MusHandleSetFreqOffset(handle, c->freq);
                MusHandleSetTempo(handle, c->e);
                if (c->f)
                    MusHandleSetReverb(handle, c->f);
            }
            break;
        case GLOVER_SOUND_STOP:
            if (c->a != 0)
                MusHandleStop(c->a, c->b);
            break;
        case GLOVER_SOUND_SET:
            if (c->a != 0) {
                MusHandleSetVolume(c->a, c->b);
                MusHandleSetPan(c->a, c->c);
                MusHandleSetFreqOffset(c->a, c->freq);
                MusHandleSetTempo(c->a, c->e);
                MusHandleSetReverb(c->a, c->f);
            }
            break;
        case GLOVER_SOUND_STOP_ALL:
            if (c->a & 2)
                fade_end();
            MusStop(c->a, c->b);
            break;
        case GLOVER_SOUND_MASTER:
            MusSetMasterVolume(c->a, c->b);
            break;
        case GLOVER_SOUND_GAIN:
            /* Only the real sound player has the groups' gain; the stand-in plays nothing anyway. */
#ifdef PORT_AUDIO_MUS
            musSetGroupGain(c->a < 0 ? 0 : c->a > 100 ? 100 : c->a, c->b < 0 ? 0 : c->b > 100 ? 100 : c->b);
#endif
            break;
        default:
            break;
        }
        if (s->handles != NULL)
            s->handles[i] = handle;
    }
}

GLOVER_API int32_t glover_sound(Glover *g, const GloverSoundCmd *cmds, uint32_t count, int32_t *handles) {
    SoundCall s;
    if (g == NULL || g != lib_game || (cmds == NULL && count > 0))
        return GLOVER_ERR_ARG;
    s.cmds = cmds;
    s.count = count;
    s.handles = handles;
    return enter(g, call_sound, &s);
}

static void call_advance(void *arg) {
    musAudioAdvance(*(float *)arg);
    fade_step(*(float *)arg);
}

GLOVER_API int32_t glover_sound_advance(Glover *g, float retraces) {
    if (g == NULL || g != lib_game || !(retraces >= 0.0f) || retraces > 600.0f)
        return GLOVER_ERR_ARG;
    return enter(g, call_advance, &retraces);
}
