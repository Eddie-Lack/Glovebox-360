/* The studio's sound (weemitt/docs/studio.md, "Sound") changes nothing in the game (needs the ROM). The studio's
 * timeline records the sound table (weemitt's src/port/soundtable.h) and plays it through the reader
 * (src/client/sound.c). A route recorded with sound must play the same in the brute forcer, which has no sound.
 *
 * The test, for one level:
 *   - the engine starts the level, as `glover play --level LEVEL` does, and plays generated input twice from that
 *     start: once with the table off, once with it on and a reader following it. Every frame's state trace and the
 *     game's memory hash must be the same in both runs;
 *   - the run with the table on must record one-shots, and its reader must play some;
 *   - the studio's pause: the reader's reset stops every effect and leaves the song alone. A seek back to the middle
 *     of the run, then playing forward again, plays the one-shots of those frames again, each once;
 *   - it writes the input in the brute forcer's text format and the trace of the run with the table on, as
 *     `glover play --trace` prints it. The Makefile's target plays the input in the brute forcer and compares.
 *
 * Usage: studio_sound ROM LEVEL FRAMES INPUT_OUT TRACE_OUT. Without a ROM file it prints that it was skipped and
 * exits with 0. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/sound.h"
#include "../../weemitt/bruteforce/engine/engine.h"
#include "../../weemitt/src/port/soundtable.h"

#define MAX_FRAMES 4000
#define MAX_KEYS 8192
#define TRACE_LEN 512

static EngineInput input[MAX_FRAMES];
static char traceOff[MAX_FRAMES + 1][TRACE_LEN];
static uint64_t hashOff[MAX_FRAMES + 1];
static uint32_t rng = 1234;

static uint32_t rnd(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

/* Input that moves the glove about: a new direction every so often, with jumps, slaps and the ball's buttons. No
   Start: the pause menu would hold the game. */
static void make_input(long frames) {
    long f;
    int x = 0, y = 0, hold = 0;
    uint16_t held = 0;
    for (f = 0; f < frames; f++) {
        if (rnd() % 24 == 0) {
            x = (int)(rnd() % 161) - 80;
            y = (int)(rnd() % 161) - 80;
        }
        if (hold > 0) {
            hold--;
        } else {
            uint32_t r = rnd() % 60;
            held = r < 4 ? BTN_A : r < 7 ? BTN_B : r < 8 ? BTN_Z : r < 9 ? BTN_R : 0;
            hold = held ? 1 + (int)(rnd() % 6) : 0;
        }
        input[f].buttons = held;
        input[f].x = (int8_t)x;
        input[f].y = (int8_t)y;
    }
}

static void write_input(const char *path, long frames) {
    static const struct {
        uint16_t bit;
        const char *name;
    } names[] = {{BTN_A, "A"}, {BTN_B, "B"}, {BTN_Z, "Z"}, {BTN_R, "R"}};
    FILE *f = fopen(path, "w");
    long i;
    unsigned b;
    if (!f) {
        printf("FAIL %s does not open\n", path);
        exit(1);
    }
    fprintf(f, "# Glover inputs: one line per game frame: frame: stick X, stick Y, buttons held\n");
    for (i = 0; i < frames; i++) {
        fprintf(f, "%ld: %d %d", i, input[i].x, input[i].y);
        for (b = 0; b < sizeof names / sizeof names[0]; b++)
            if (input[i].buttons & names[b].bit)
                fprintf(f, " %s", names[b].name);
        fputc('\n', f);
    }
    fclose(f);
}

/* The reader's backend: it counts what the reader asks for, and keeps each one-shot it played. */
typedef struct {
    unsigned step, nth;
    int owner, id;
} key;

typedef struct {
    int starts, stops, songs, lastSong;
    int nkeys;
    key keys[MAX_KEYS];
} trace;

static trace tr;

static int tr_start(void *user, int id, int vol, int pan, int pitch, int reverb) {
    trace *t = user;
    (void)id, (void)vol, (void)pan, (void)pitch, (void)reverb;
    return ++t->starts;
}
static void tr_set(void *user, int h, int vol, int pan, int pitch, int reverb) {
    (void)user, (void)h, (void)vol, (void)pan, (void)pitch, (void)reverb;
}
static void tr_stop(void *user, int h) {
    trace *t = user;
    (void)h;
    t->stops++;
}
static void tr_song(void *user, int song) {
    trace *t = user;
    t->songs++;
    t->lastSong = song;
}
static void tr_master(void *user, int music, int effects) { (void)user, (void)music, (void)effects; }
static void tr_trace(void *user, int what, unsigned step, unsigned nth, int owner, int id) {
    trace *t = user;
    if (what == 1 && t->nkeys < MAX_KEYS)
        t->keys[t->nkeys++] = (key){step, nth, owner, id};
}

/* The one-shots in a from step `after` on, each counted in b as often as in a. */
static int same_shots(const key *a, int na, const key *b, int nb, unsigned after) {
    int i, j, n = 0;
    for (i = 0; i < na; i++) {
        int ca = 0, cb = 0;
        if (a[i].step <= after)
            continue;
        n++;
        for (j = 0; j < na; j++)
            ca += !memcmp(&a[i], &a[j], sizeof a[i]);
        for (j = 0; j < nb; j++)
            cb += !memcmp(&a[i], &b[j], sizeof a[i]);
        if (ca != cb)
            return -1;
    }
    return n == nb ? n : -1;
}

int main(int argc, char **argv) {
    EngineOptions opt;
    Engine *e;
    char err[256], line[TRACE_LEN];
    void *start, *half;
    long frames, f, mid;
    int level, failed = 0, voices, sources, firstKeys, songsBefore, stopsBefore, replayed;
    unsigned midStep;
    static key firstRun[MAX_KEYS];
    g64_sound_backend b = {&tr, tr_start, tr_set, tr_stop, tr_song, tr_master, tr_trace};
    g64_sound *reader;
    FILE *out;
    FILE *rom = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!rom) {
        printf("skipped: no ROM (studio_sound ROM LEVEL FRAMES INPUT_OUT TRACE_OUT)\n");
        return 0;
    }
    fclose(rom);
    if (argc != 6) {
        printf("usage: studio_sound ROM LEVEL FRAMES INPUT_OUT TRACE_OUT\n");
        return 2;
    }
    level = atoi(argv[2]);
    frames = atol(argv[3]);
    if (frames < 10 || frames > MAX_FRAMES)
        frames = MAX_FRAMES;
    mid = frames / 2;
    rng += (uint32_t)level * 7919u;
    make_input(frames);
    write_input(argv[4], frames);

    engine_default_options(&opt);
    opt.startLevel = level;
    e = engine_create(argv[1], &opt, err, sizeof err);
    if (!e) {
        printf("FAIL the engine did not start: %s\n", err);
        return 1;
    }
    start = malloc(engine_state_size(e));
    half = malloc(engine_state_size(e));
    if (!start || !half) {
        printf("FAIL out of memory\n");
        return 1;
    }
    engine_save(e, start);

    /* The run without sound, as the brute forcer plays it. */
    engine_trace(e, traceOff[0], TRACE_LEN);
    hashOff[0] = engine_check_hash(e);
    for (f = 0; f < frames; f++) {
        engine_step(e, &input[f]);
        engine_trace(e, traceOff[f + 1], TRACE_LEN);
        hashOff[f + 1] = engine_check_hash(e);
    }

    /* The run with the table on and the reader following it, as the studio plays the timeline. */
    if (engine_load(e, start) != 0) {
        printf("FAIL the start does not load\n");
        return 1;
    }
    soundtable_enable(1);
    reader = g64_sound_new(&b);
    g64_sound_test_all_audible(reader, 1);
    out = fopen(argv[5], "w");
    if (!out) {
        printf("FAIL %s does not open\n", argv[5]);
        return 1;
    }
    midStep = 0;
    for (f = 0; f <= frames; f++) {
        if (f > 0) {
            engine_step(e, &input[f - 1]);
            g64_sound_update(reader, 0);
        }
        engine_trace(e, line, sizeof line);
        fprintf(out, "%ld:%s\n", f, line);
        if (strcmp(line, traceOff[f]) != 0 || engine_check_hash(e) != hashOff[f]) {
            if (!failed)
                printf("FAIL frame %ld differs with the sound table on\n  off: %s\n  on:  %s\n", f, traceOff[f], line);
            failed = 1;
        }
        if (f == mid) {
            engine_save(e, half);
            midStep = soundtable_get()->step;
        }
    }
    fclose(out);
    printf("level %d: %ld frames, the same with the sound table on and off\n", level, frames);
    printf("  one-shots recorded: %u, played by the reader: %d\n", soundtable_get()->seq, tr.nkeys);
    if (soundtable_get()->seq == 0 || tr.nkeys == 0) {
        printf("FAIL the table recorded no sound\n");
        failed = 1;
    }

    /* The studio's pause: every effect stops, and the song plays on. */
    songsBefore = tr.songs;
    stopsBefore = tr.stops;
    g64_sound_reset(reader);
    g64_sound_active(reader, &voices, &sources);
    printf("  pause: %d effects stopped, %d still playing, song calls %d\n", tr.stops - stopsBefore,
           voices + sources, tr.songs - songsBefore);
    if (voices || sources || tr.songs != songsBefore) {
        printf("FAIL the pause left effects playing or changed the song\n");
        failed = 1;
    }

    /* A seek back to the middle, then play again: as the studio does it, the paused frame counts as played
       (netplay_studio_sound_resume), then each frame after it sounds. */
    firstKeys = tr.nkeys;
    memcpy(firstRun, tr.keys, sizeof(key) * (size_t)firstKeys);
    tr.nkeys = 0;
    if (engine_load(e, half) != 0) {
        printf("FAIL the middle does not load\n");
        return 1;
    }
    g64_sound_update(reader, 0);
    for (f = mid; f < frames; f++) {
        engine_step(e, &input[f]);
        g64_sound_update(reader, 0);
        engine_trace(e, line, sizeof line);
        if (strcmp(line, traceOff[f + 1]) != 0) {
            printf("FAIL frame %ld differs after the seek\n", f + 1);
            failed = 1;
            break;
        }
    }
    replayed = same_shots(firstRun, firstKeys, tr.keys, tr.nkeys, midStep);
    printf("  seek back to frame %ld and play: %d one-shots again, as in the first run\n", mid, replayed);
    if (replayed < 0) {
        printf("FAIL the one-shots after the seek differ from the first run's\n");
        failed = 1;
    }
    g64_sound_free(reader);
    printf(failed ? "FAIL\n" : "ok\n");
    return failed;
}
