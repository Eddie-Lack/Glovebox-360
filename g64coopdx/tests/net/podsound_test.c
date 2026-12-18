/* Glod's race sound without the game or a sound device (src/client/podsound.h). The samples are integers: each check
   prints a hash of them, and Linux and Windows must print the same. */
#include "../../src/client/podsound.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define RATE 48000
#define BLOCK 512

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

/* The root mean square of n stereo frames of a fresh run, and a hash of them. */
static double play(g64_podsnd *s, int frames, unsigned *hash) {
    static int16_t out[BLOCK * 2];
    double sum = 0.0;
    int done = 0, i;
    while (done < frames) {
        int n = frames - done < BLOCK ? frames - done : BLOCK;
        memset(out, 0, sizeof out);
        g64_podsnd_mix_into(s, out, n);
        for (i = 0; i < n * 2; i++) {
            sum += (double)out[i] * out[i];
            *hash = (*hash ^ (unsigned)(uint16_t)out[i]) * 16777619u;
        }
        done += n;
    }
    return sqrt(sum / (frames * 2.0));
}

static g64_podsnd_mix mix(int running, int speed) {
    g64_podsnd_mix m;
    memset(&m, 0, sizeof m);
    m.running = running;
    m.speed = speed;
    m.nearPitch = 1000;
    return m;
}

int main(void) {
    g64_podsnd s;
    g64_podsnd_mix m;
    g64_podsnd_read r;
    unsigned h = 2166136261u, h2;
    double slow, fast, quiet, boom, worn;
    int kinds[4], n;
    char text[160];

    /* Nothing plays before the race. */
    g64_podsnd_init(&s, RATE, 1);
    m = mix(0, 0);
    g64_podsnd_set(&s, &m, 1000);
    quiet = play(&s, RATE / 4, &h);
    check(quiet == 0.0 && !g64_podsnd_active(&s), "silent while no race runs");

    /* The engine is louder at speed. */
    g64_podsnd_init(&s, RATE, 1);
    m = mix(1, 100);
    g64_podsnd_set(&s, &m, 1000);
    play(&s, RATE / 2, &h);
    slow = play(&s, RATE / 2, &h);
    m = mix(1, 1000);
    g64_podsnd_set(&s, &m, 1000);
    play(&s, RATE / 2, &h);
    fast = play(&s, RATE / 2, &h);
    snprintf(text, sizeof text, "the engine at a tenth of top speed (RMS %.0f) is quieter than at top speed (RMS %.0f)", slow,
             fast);
    check(slow > 200.0 && fast > slow, text);

    /* A worn engine rasps: more sound at the same speed. */
    m.damage = 1000;
    g64_podsnd_set(&s, &m, 1000);
    play(&s, RATE / 4, &h);
    worn = play(&s, RATE / 2, &h);
    snprintf(text, sizeof text, "a worn engine (RMS %.0f) is louder than a sound one (RMS %.0f)", worn, fast);
    check(worn > fast, text);

    /* The volume: at 0 nothing is heard. */
    g64_podsnd_set(&s, &m, 0);
    play(&s, RATE / 4, &h);
    quiet = play(&s, RATE / 4, &h);
    check(quiet == 0.0, "the volume at 0 is silent");

    /* An explosion is loud and fades; the race's end fades the rest. */
    g64_podsnd_init(&s, RATE, 2);
    m = mix(0, 0);
    g64_podsnd_set(&s, &m, 1000);
    g64_podsnd_trigger(&s, G64_PODSND_BOOM);
    boom = play(&s, RATE / 10, &h);
    play(&s, RATE * 3, &h);
    snprintf(text, sizeof text, "an explosion is heard (RMS %.0f), then it ends", boom);
    check(boom > 1000.0 && !g64_podsnd_active(&s), text);

    /* Every kind makes sound. */
    for (n = 0; n < G64_PODSND_KINDS; n++) {
        double v;
        g64_podsnd_init(&s, RATE, 3);
        g64_podsnd_set(&s, &m, 1000);
        g64_podsnd_trigger(&s, n);
        v = play(&s, RATE / 20, &h);
        snprintf(text, sizeof text, "start %d is heard (RMS %.0f)", n, v);
        check(v > 100.0, text);
    }

    /* The same settings give the same samples. */
    g64_podsnd_init(&s, RATE, 7);
    m = mix(1, 700);
    m.boost = 1000;
    m.fire = 1000;
    m.heat = 1000;
    m.nearGain = 800;
    m.nearPitch = 1300;
    m.nearPan = -600;
    g64_podsnd_set(&s, &m, 800);
    h2 = 2166136261u;
    play(&s, RATE, &h2);
    {
        unsigned h3 = 2166136261u;
        g64_podsnd_init(&s, RATE, 7);
        g64_podsnd_set(&s, &m, 800);
        play(&s, RATE, &h3);
        check(h2 == h3, "the same settings give the same samples");
    }

    /* The reads of the race: the first starts nothing, then the countdown, the start, a boost and an explosion. */
    memset(&r, 0, sizeof r);
    n = g64_podsnd_decide(&r, 3, 0, 0, 10, kinds);
    check(n == 0, "the first read starts nothing");
    n = g64_podsnd_decide(&r, 2, 0, 0, 30, kinds);
    check(n == 1 && kinds[0] == G64_PODSND_BEEP, "a countdown step beeps");
    n = g64_podsnd_decide(&r, 2, 0, 0, 31, kinds);
    check(n == 0, "the same step does not beep again");
    n = g64_podsnd_decide(&r, 1, 0, 0, 50, kinds);
    check(n == 1 && kinds[0] == G64_PODSND_BEEP, "the next step beeps");
    n = g64_podsnd_decide(&r, 0, 0, 0, 70, kinds);
    check(n == 1 && kinds[0] == G64_PODSND_GO, "the start sounds");
    n = g64_podsnd_decide(&r, -1, 1, 1, 120, kinds);
    check(n == 2 && kinds[0] == G64_PODSND_BOOST && kinds[1] == G64_PODSND_BOOM, "a boost and an explosion sound");
    /* A rollback takes the boost back and plays it again 2 frames later: one whoosh. */
    n = g64_podsnd_decide(&r, -1, 0, 1, 119, kinds);
    n += g64_podsnd_decide(&r, -1, 1, 1, 122, kinds);
    check(n == 0, "a boost played again by a rollback sounds once");

    printf("hash %08x %08x\n", h, h2);
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
