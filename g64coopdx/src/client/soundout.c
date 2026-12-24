/* The online game's audible sound (soundout.h). */
#include "soundout.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/src/lib/glover.h"
#include "crowdsound.h"
#include "slotsound.h"
#include "podsound.h"
#include "soundswap.h"

void plog_printf(const char *fmt, ...);

#ifdef _WIN32
#define SOUND_LIB "g64coopdx-sound.dll"
#else
#define SOUND_LIB "g64coopdx-sound.so"
#endif

/* The device's buffer, in samples. */
#define DEVICE_SAMPLES 256
/* The samples the player keeps ready ahead of the device. The player makes them in whole frames of the sound
   library: 1104 samples (50 ms), as the console's. Just after a frame the player is the lead ahead; just before the
   next, a frame less. The long delay is the online game's: with the device's buffer, about 200 ms. It has been the
   same since the device's buffer was 1024 samples and the lead 3300. The short delay is solo's
   (docs/console-faithful.md, G10): one frame and the device's buffer, 62 ms. The sound then comes 12 to 62 ms after
   the game asked for it, and the device's buffer adds 12 ms. The console's own delay is not known yet **[measure]**. */
#define LEAD_LONG (3300 + 1024 - DEVICE_SAMPLES)
#define LEAD_SHORT_MS 62
/* The retraces of one of the library's frames, and a little more: a refill by the device's thread runs the player
   this much past what it misses, and so makes at least one frame. */
#define REFILL_RETRACES 3.05

static void *lib;
static Glover *game;
/* Why the last open found no sound, for the Audio window (soundout_problem). Empty once it worked. */
static char problem[160];
static SDL_AudioDeviceID device;
static int rate;
static double advanced;         /* retraces given to the player */
static Uint64 taken;            /* samples the device has taken from the player (not the silence it played when the
                                   player was behind), under the device's lock */
static SDL_atomic_t volume;     /* the master volume, percent */
static g64_sound_backend backend;
static int leadShort;           /* the short delay (soundout_short) */
static int lead;                /* the samples the player keeps ready: LEAD_LONG or the short delay's */
static int deviceSamples;       /* the device's own buffer, as it opened */
/* The device's calls that found no sample ready after the player was run for them (an underrun), and the samples
   it took, both counted from the first sample the player gave. Under the device's lock. */
static unsigned underruns;
/* The device's calls that ran the player themselves: the game's thread had not kept the lead (a refill). */
static unsigned refills;
static Uint64 playedSince;
static int playing;

/* The basketball mode's arena sound (crowdsound.h), mixed after the game's. The game's thread sets what it should
   play through these atomics; the generator itself belongs to the device's thread. crowdCount[kind] counts the
   starts of each kind; crowdStamp[kind] is the number of the latest in the order of all starts, and crowdSide[kind] its
   side. */
static g64_crowd crowd;
static SDL_atomic_t crowdOn, crowdLevel, crowdSeq, crowdCount[G64_CROWD_KINDS], crowdStamp[G64_CROWD_KINDS],
    crowdSide[G64_CROWD_KINDS];
static SDL_atomic_t effectsGain = {100}; /* the player's effects volume, percent */
static SDL_atomic_t effectsMaster; /* the game's own effects volume (MusSetMasterVolume), 0 to 0x7FFF */
static int crowdSeen[G64_CROWD_KINDS];

/* Glod's race sound (podsound.h), mixed after the crowd's in the same way. podWant holds the fields of a
   g64_podsnd_mix in its order; podCount[kind] counts the starts of each kind. */
#define POD_WORDS ((int)(sizeof(g64_podsnd_mix) / sizeof(int)))
static g64_podsnd podsnd;
static SDL_atomic_t podWant[POD_WORDS], podCount[G64_PODSND_KINDS];
static int podSeen[G64_PODSND_KINDS];

/* Swap packs' sounds (soundswap.h), mixed after the pod's. The mixer belongs to the device's thread; the game's
   thread changes it only under the device's lock. songNow is the song the game asks for, and songSwapped whether a
   swap plays it in place of the sound player. */
static g64_snd_swaps *sndSwaps;
static g64_sndmix sndMix;
static int songNow, songSwapped;
static SDL_atomic_t musicGain = {100};       /* the player's music volume, percent */
static SDL_atomic_t musicMaster = {0x7FFF}; /* the game's own music volume, 0 to 0x7FFF */
/* GLOVER_SOUND_LOG: each effect and song number once, as the game first asks for it, for making a swap pack. */
static int soundLog = -1;
static unsigned char loggedEffect[G64_SOUND_NUMBER_MAX + 1], loggedSong[G64_SOUND_NUMBER_MAX + 1];

static void log_number(int song, int number) {
    unsigned char *seen = song ? loggedSong : loggedEffect;
    if (soundLog < 0)
        soundLog = SDL_getenv("GLOVER_SOUND_LOG") != NULL;
    if (!soundLog || number < 0 || number > G64_SOUND_NUMBER_MAX || seen[number])
        return;
    seen[number] = 1;
    printf("sound: %s %d\n", song ? "song" : "effect", number);
    fflush(stdout);
}

static int32_t (*f_default)(GloverConfig *);
static int32_t (*f_create)(const GloverConfig *, Glover **, char *, uint32_t);
static int32_t (*f_destroy)(Glover *);
static int32_t (*f_sound)(Glover *, const GloverSoundCmd *, uint32_t, int32_t *);
static int32_t (*f_advance)(Glover *, float);
static int32_t (*f_read)(Glover *, int16_t *, int32_t);
static int32_t (*f_rate)(Glover *);


static void crowd_mix(int16_t *out, int frames) {
    int k, i, n = 0, order[G64_CROWD_KINDS], stamp[G64_CROWD_KINDS];
    /* The crowd's volume: the player's effects volume times the game's own, in thousandths. */
    int gain = (int)((long long)SDL_AtomicGet(&effectsGain) * 10 * SDL_AtomicGet(&effectsMaster) / 0x7FFF);
    g64_crowd_set(&crowd, SDL_AtomicGet(&crowdOn), SDL_AtomicGet(&crowdLevel), gain);
    /* The kinds started since the last call, in the order they were started: a cancel and a start in one call play
       as they came. */
    for (k = 0; k < G64_CROWD_KINDS; k++) {
        int c = SDL_AtomicGet(&crowdCount[k]);
        if (c == crowdSeen[k])
            continue;
        crowdSeen[k] = c;
        stamp[k] = SDL_AtomicGet(&crowdStamp[k]);
        for (i = n; i > 0 && stamp[order[i - 1]] - stamp[k] > 0; i--)
            order[i] = order[i - 1];
        order[i] = k;
        n++;
    }
    for (i = 0; i < n; i++)
        g64_crowd_trigger(&crowd, order[i], SDL_AtomicGet(&crowdSide[order[i]]));
    g64_crowd_mix(&crowd, out, frames);
}

/* The Deluxe pause menu's slot machine (slotsound.h), mixed in the same way. It follows the player's effects volume
   alone. */
static g64_slotsnd slotsnd;
static SDL_atomic_t slotSpin, slotCount[G64_SLOTSND_KINDS], slotArg[G64_SLOTSND_KINDS];
static int slotSeen[G64_SLOTSND_KINDS];

static void slots_mix(int16_t *out, int frames) {
    int k;
    g64_slotsnd_set(&slotsnd, SDL_AtomicGet(&slotSpin), SDL_AtomicGet(&effectsGain) * 10);
    for (k = 0; k < G64_SLOTSND_KINDS; k++) {
        int c = SDL_AtomicGet(&slotCount[k]);
        if (c == slotSeen[k])
            continue;
        slotSeen[k] = c;
        g64_slotsnd_trigger(&slotsnd, k, SDL_AtomicGet(&slotArg[k]));
    }
    if (g64_slotsnd_active(&slotsnd))
        g64_slotsnd_mix(&slotsnd, out, frames);
}

static void pod_mix(int16_t *out, int frames) {
    g64_podsnd_mix m;
    int *w = (int *)&m, k;
    int gain = (int)((long long)SDL_AtomicGet(&effectsGain) * 10 * SDL_AtomicGet(&effectsMaster) / 0x7FFF);
    for (k = 0; k < POD_WORDS; k++)
        w[k] = SDL_AtomicGet(&podWant[k]);
    g64_podsnd_set(&podsnd, &m, gain);
    for (k = 0; k < G64_PODSND_KINDS; k++) {
        int c = SDL_AtomicGet(&podCount[k]);
        if (c == podSeen[k])
            continue;
        podSeen[k] = c;
        g64_podsnd_trigger(&podsnd, k);
    }
    g64_podsnd_mix_into(&podsnd, out, frames);
}

static void SDLCALL callback(void *user, Uint8 *stream, int len) {
    int16_t *out = (int16_t *)stream;
    int frames = len / 4, got = 0, v = SDL_AtomicGet(&volume), i;
    int tries;
    (void)user;
    /* The device holds its lock here: the game's thread runs the player only under it (locked). When the game's
       thread has fallen behind (a long frame, a load), the player runs on here for the samples missing: the sound
       then goes on, and the game's next sounds come as late as the frame was long. */
    for (tries = 0; got < frames && tries < 3; tries++) {
        while (got < frames) {
            int n = f_read(game, out + got * 2, frames - got);
            if (n <= 0)
                break;
            got += n;
        }
        if (got < frames && playing) {
            double r = (double)(frames - got) * 60.0 / rate + REFILL_RETRACES;
            if (tries == 0)
                refills++;
            if (f_advance(game, (float)r) == 0)
                advanced += r;
        }
    }
    if (got > 0)
        playing = 1;
    if (playing) {
        playedSince += (Uint64)frames;
        if (got < frames)
            underruns++;
    }
    /* The player has fallen behind: silence, not old samples. Only what it gave counts, so the lead stays the same
       after a stall. */
    memset(out + got * 2, 0, (size_t)(frames - got) * 4);
    crowd_mix(out, frames);
    pod_mix(out, frames);
    slots_mix(out, frames);
    g64_sndmix_mix(&sndMix, out, frames,
                   (int)((long long)SDL_AtomicGet(&effectsGain) * 10 * SDL_AtomicGet(&effectsMaster) / 0x7FFF),
                   (int)((long long)SDL_AtomicGet(&musicGain) * 10 * SDL_AtomicGet(&musicMaster) / 0x7FFF));
    if (v < 100)
        for (i = 0; i < frames * 2; i++)
            out[i] = (int16_t)(out[i] * v / 100);
    taken += (Uint64)got;
}

/* The device's thread runs the player too (callback): the game's thread calls it under the device's lock. */
static void locked(int on) {
    if (device)
        on ? SDL_LockAudioDevice(device) : SDL_UnlockAudioDevice(device);
}

static void run(GloverSoundCmd *c, int32_t *handle) {
    int32_t h = 0;
    int r;
    if (!game)
        return;
    locked(1);
    r = f_sound(game, c, 1, &h);
    locked(0);
    if (r == 0 && handle)
        *handle = h;
}

static int b_start(void *user, int id, int vol, int pan, int pitch, int reverb) {
    GloverSoundCmd c;
    int32_t h = 0;
    const g64_snd_clip *clip = sndSwaps ? g64_snd_swaps_find(sndSwaps, 0, id) : NULL;
    (void)user;
    log_number(0, id);
    if (clip) {
        locked(1);
        h = g64_sndmix_start(&sndMix, clip, vol, pan, pitch);
        locked(0);
        return h;
    }
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_EFFECT;
    c.a = id;
    c.b = vol;
    c.c = pan;
    c.e = pitch;
    c.f = reverb;
    c.freq = (float)(pitch - 128) / 10.0f;
    run(&c, &h);
    return h;
}

static void b_set(void *user, int handle, int vol, int pan, int pitch, int reverb) {
    GloverSoundCmd c;
    (void)user;
    if (g64_sndmix_owns(handle)) {
        locked(1);
        g64_sndmix_set(&sndMix, handle, vol, pan, pitch);
        locked(0);
        return;
    }
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_SET;
    c.a = handle;
    c.b = vol;
    c.c = pan;
    c.e = pitch;
    c.f = reverb;
    c.freq = (float)(pitch - 128) / 10.0f;
    run(&c, NULL);
}

static void b_stop(void *user, int handle) {
    GloverSoundCmd c;
    (void)user;
    if (g64_sndmix_owns(handle)) {
        locked(1);
        g64_sndmix_stop(&sndMix, handle);
        locked(0);
        return;
    }
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_STOP;
    c.a = handle;
    run(&c, NULL);
}

/* With the crossfade on, a new song rises over FADE_RETRACES while the old one falls (GLOVER_SOUND_SONG_FADE). */
#define FADE_RETRACES 90
static int crossfade;

/* Plays the game's song number song: a swap's, or the sound player's. */
static void play_song(int song) {
    GloverSoundCmd c;
    const g64_snd_clip *clip = song > 0 && sndSwaps ? g64_snd_swaps_find(sndSwaps, 1, song) : NULL;
    songNow = song;
    if (clip) {
        /* The sound player's song stops, and the swap's plays. */
        memset(&c, 0, sizeof c);
        c.op = GLOVER_SOUND_SONG;
        c.a = 0;
        run(&c, NULL);
        locked(1);
        g64_sndmix_song(&sndMix, clip);
        locked(0);
        songSwapped = 1;
        return;
    }
    if (songSwapped) {
        locked(1);
        g64_sndmix_song(&sndMix, NULL);
        locked(0);
        songSwapped = 0;
    }
    memset(&c, 0, sizeof c);
    c.op = crossfade && song > 0 ? GLOVER_SOUND_SONG_FADE : GLOVER_SOUND_SONG;
    c.a = song;
    c.b = FADE_RETRACES;
    run(&c, NULL);
}

static void b_song(void *user, int song) {
    (void)user;
    /* A move builds the local game again, and its first frames have no song yet. With the crossfade on, the song
       that plays goes on until the new game's song comes. */
    if (crossfade && song <= 0)
        return;
    if (song > 0)
        log_number(1, song);
    play_song(song);
}

void soundout_crossfade(int on) { crossfade = on != 0; }

static void b_master(void *user, int music, int effects) {
    GloverSoundCmd c;
    (void)user;
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_MASTER;
    if (music >= 0) {
        c.a = 2;
        c.b = music;
        run(&c, NULL);
        SDL_AtomicSet(&musicMaster, music > 0x7FFF ? 0x7FFF : music);
    }
    if (effects >= 0) {
        c.a = 1;
        c.b = effects;
        run(&c, NULL);
        SDL_AtomicSet(&effectsMaster, effects > 0x7FFF ? 0x7FFF : effects);
    }
}

static void *load(const char *path) { return SDL_LoadObject(path); }

static void *sym(const char *name) { return SDL_LoadFunction(lib, name); }

int soundout_open(const unsigned char *rom, unsigned long romSize) {
    char path[1024], err[256];
    /* The start screen opens it first; the online game after it finds it open. */
    if (game && device)
        return 0;
    const char *env = SDL_getenv("G64_SOUND_LIB");
    char *base = SDL_GetBasePath();
    GloverConfig c;
    SDL_AudioSpec want, have;
    GloverSoundCmd stop;
    snprintf(path, sizeof path, "%s%s", env ? "" : (base ? base : ""), env ? env : SOUND_LIB);
    SDL_free(base);
    lib = load(path);
    if (!lib) {
        plog_printf("g64coopdx: no sound: can't load %s", path);
        snprintf(problem, sizeof problem, "No sound: %s is missing.", SOUND_LIB);
        return -1;
    }
    f_default = (int32_t (*)(GloverConfig *))sym("glover_default_config");
    f_create = (int32_t (*)(const GloverConfig *, Glover **, char *, uint32_t))sym("glover_create");
    f_destroy = (int32_t (*)(Glover *))sym("glover_destroy");
    f_sound = (int32_t (*)(Glover *, const GloverSoundCmd *, uint32_t, int32_t *))sym("glover_sound");
    f_advance = (int32_t (*)(Glover *, float))sym("glover_sound_advance");
    f_read = (int32_t (*)(Glover *, int16_t *, int32_t))sym("glover_audio_read");
    f_rate = (int32_t (*)(Glover *))sym("glover_audio_rate");
    if (!f_default || !f_create || !f_destroy || !f_sound || !f_advance || !f_read || !f_rate) {
        plog_printf("g64coopdx: no sound: %s has no sound functions", path);
        snprintf(problem, sizeof problem, "No sound: %s is damaged.", SOUND_LIB);
        return -1;
    }
    f_default(&c);
    c.rom = rom;
    c.romSize = (uint32_t)romSize;
    c.startLevel = -1;
    if (f_create(&c, &game, err, sizeof err) != 0) {
        plog_printf("g64coopdx: no sound: %s", err);
        snprintf(problem, sizeof problem, "No sound: %s", err);
        game = NULL;
        return -1;
    }
    /* The library's game started as at power-on (startLevel -1). None of its own sound plays: this stops every
       effect and song (flags 3). */
    memset(&stop, 0, sizeof stop);
    stop.op = GLOVER_SOUND_STOP_ALL;
    stop.a = 3;
    run(&stop, NULL);
    rate = f_rate(game);
    if (rate <= 0 || SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        plog_printf("g64coopdx: no sound device: %s", SDL_GetError());
        snprintf(problem, sizeof problem, "No sound device.");
        soundout_close();
        return -1;
    }
    SDL_zero(want);
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = DEVICE_SAMPLES;
    want.callback = callback;
    SDL_AtomicSet(&volume, 100);
    SDL_AtomicSet(&effectsMaster, 0x7FFF);
    SDL_AtomicSet(&crowdOn, 0);
    g64_crowd_init(&crowd, rate, 0x6A09E667u);
    for (int k = 0; k < G64_CROWD_KINDS; k++)
        crowdSeen[k] = SDL_AtomicGet(&crowdCount[k]);
    SDL_AtomicSet(&podWant[0], 0);
    g64_podsnd_init(&podsnd, rate, 0x9B05688Cu);
    SDL_AtomicSet(&slotSpin, 0);
    g64_slotsnd_init(&slotsnd, rate, 0x3C6EF372u);
    for (int k = 0; k < G64_SLOTSND_KINDS; k++)
        slotSeen[k] = SDL_AtomicGet(&slotCount[k]);
    g64_sndmix_init(&sndMix, rate);
    songNow = songSwapped = 0;
    for (int k = 0; k < G64_PODSND_KINDS; k++)
        podSeen[k] = SDL_AtomicGet(&podCount[k]);
    taken = 0;
    advanced = 0;
    underruns = 0;
    refills = 0;
    playedSince = 0;
    playing = 0;
    device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (device == 0) {
        plog_printf("g64coopdx: no sound device: %s", SDL_GetError());
        snprintf(problem, sizeof problem, "No sound device.");
        soundout_close();
        return -1;
    }
    deviceSamples = have.samples > 0 ? have.samples : DEVICE_SAMPLES;
    soundout_short(leadShort);
    backend.start = b_start;
    backend.set = b_set;
    backend.stop = b_stop;
    backend.song = b_song;
    backend.master = b_master;
    soundout_tick();
    SDL_PauseAudioDevice(device, 0);
    plog_printf("g64coopdx: sound from %s at %d Hz, a buffer of %d samples", path, rate, deviceSamples);
    problem[0] = 0;
    return 0;
}

const char *soundout_problem(void) {
    return problem;
}

void soundout_close(void) {
    if (device) {
        plog_printf("g64coopdx: sound: %u underruns and %u refills in %.0f seconds", underruns, refills,
                    rate > 0 ? (double)playedSince / rate : 0.0);
        SDL_CloseAudioDevice(device);
        device = 0;
    }
    if (game) {
        f_destroy(game);
        game = NULL;
    }
    memset(&backend, 0, sizeof backend);
}

const g64_sound_backend *soundout_backend(void) { return game && device ? &backend : NULL; }

void soundout_tick(void) {
    double made, want;
    static Uint64 reported;
    if (!game || !device)
        return;
    locked(1);
    /* The player makes rate / 60 samples per retrace. It stays the lead ahead of what the device took. */
    made = advanced * rate / 60.0;
    want = (double)taken + lead;
    if (made < want) {
        double r = (want - made) * 60.0 / rate;
        if (r > 60.0)
            r = 60.0;
        if (f_advance(game, (float)r) == 0)
            advanced += r;
    }
    /* A test: G64_TEST_SOUND_LOG=1 logs the underruns once a minute of sound (tests/rom/console.py). */
    if (playedSince >= reported + (Uint64)rate * 60 && SDL_getenv("G64_TEST_SOUND_LOG")) {
        reported = playedSince;
        /* The delay is measured: the samples made and not yet taken, and the device's buffer. */
        plog_printf("sound test: %.0f seconds played, %u underruns, %u refills, delay %d ms",
                    (double)playedSince / rate, underruns, refills,
                    (int)((advanced * rate / 60.0 - (double)taken + deviceSamples) * 1000.0 / rate));
    }
    locked(0);
}

void soundout_short(int on) {
    leadShort = on != 0;
    if (rate <= 0)
        return;
    locked(1);
    lead = leadShort ? rate * LEAD_SHORT_MS / 1000 : LEAD_LONG;
    locked(0);
}

int soundout_delay_ms(void) {
    return rate > 0 ? (lead + deviceSamples) * 1000 / rate : 0;
}

unsigned soundout_underruns(void) {
    unsigned n;
    locked(1);
    n = underruns;
    locked(0);
    return n;
}

void soundout_menu_music(int mode) {
    GloverSoundCmd c;
    if (!game)
        return;
    /* The song starts again from its start: the song before stops first. */
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_SONG;
    c.a = 0;
    run(&c, NULL);
    locked(1);
    g64_sndmix_song(&sndMix, NULL);
    locked(0);
    songSwapped = 0;
    play_song(mode == G64_MENU_OFF ? 0 : G64_MENU_SONG);
}

void soundout_swaps(g64_snd_swaps *t) {
    g64_snd_swaps *old = sndSwaps;
    /* Every swap's voice stops: its sound goes with the table. The song plays again from the new table. */
    locked(1);
    g64_sndmix_stop_all(&sndMix);
    sndSwaps = t;
    locked(0);
    if (old) {
        g64_snd_swaps_clear(old);
        free(old);
    }
    if (game && (songSwapped || (songNow > 0 && t && g64_snd_swaps_find(t, 1, songNow)))) {
        songSwapped = 1;
        play_song(songNow);
    }
}

void soundout_stop_all(void) {
    GloverSoundCmd stop;
    memset(&stop, 0, sizeof stop);
    stop.op = GLOVER_SOUND_STOP_ALL;
    stop.a = 3;
    run(&stop, NULL);
    locked(1);
    g64_sndmix_stop_all(&sndMix);
    locked(0);
    songNow = songSwapped = 0;
    SDL_AtomicSet(&musicMaster, 0x7FFF);
    SDL_AtomicSet(&crowdOn, 0);
    SDL_AtomicSet(&podWant[0], 0);
    SDL_AtomicSet(&effectsMaster, 0x7FFF);
    /* The game's master volumes went to the player with its songs (b_master). A game that ended during a fade, or
       with its pause menu open, left them low. They go back to the sound player's own start (MusInitialize). */
    memset(&stop, 0, sizeof stop);
    stop.op = GLOVER_SOUND_MASTER;
    stop.a = 3;
    stop.b = 0x7FFF;
    run(&stop, NULL);
}

void soundout_volumes(int master, int music, int effects) {
    GloverSoundCmd c;
    SDL_AtomicSet(&volume, master < 0 ? 0 : master > 100 ? 100 : master);
    SDL_AtomicSet(&effectsGain, effects < 0 ? 0 : effects > 100 ? 100 : effects);
    SDL_AtomicSet(&musicGain, music < 0 ? 0 : music > 100 ? 100 : music);
    memset(&c, 0, sizeof c);
    c.op = GLOVER_SOUND_GAIN;
    c.a = music;
    c.b = effects;
    run(&c, NULL);
}

void soundout_crowd(int running, int level) {
    SDL_AtomicSet(&crowdLevel, level);
    SDL_AtomicSet(&crowdOn, running != 0);
}

void soundout_pod(const g64_podsnd_mix *m) {
    const int *w = (const int *)m;
    int k;
    /* running is the first word: it is set last. */
    for (k = POD_WORDS - 1; k >= 0; k--)
        SDL_AtomicSet(&podWant[k], w[k]);
}

void soundout_pod_event(int kind) {
    if (kind < 0 || kind >= G64_PODSND_KINDS)
        return;
    SDL_AtomicIncRef(&podCount[kind]);
}

void soundout_slots(int spin) { SDL_AtomicSet(&slotSpin, spin); }

void soundout_slots_event(int kind, int arg) {
    if (kind < 0 || kind >= G64_SLOTSND_KINDS)
        return;
    SDL_AtomicSet(&slotArg[kind], arg);
    SDL_AtomicIncRef(&slotCount[kind]);
}

void soundout_crowd_event(int kind, int side) {
    if (kind < 0 || kind >= G64_CROWD_KINDS)
        return;
    SDL_AtomicSet(&crowdSide[kind], side);
    SDL_AtomicSet(&crowdStamp[kind], SDL_AtomicIncRef(&crowdSeq) + 1);
    SDL_AtomicIncRef(&crowdCount[kind]);
}
