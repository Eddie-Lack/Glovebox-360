/* Tests of the Deluxe pause menu's slot machine, without the game or a sound device: the reels (src/client/
 * pauseslots.c) and their sounds (src/client/slotsound.c). The reels stop in order on the chosen end, pay what the end
 * pays and count the coins up; random pulls give every end. The sounds are silent until something starts, each kind
 * sounds and ends, the volume scales them, a cancel fades them, and the same seed gives the same samples.
 *
 * Usage: slots_test [WAV]. With WAV, it also writes a 16-second sample there, at the game's rate: a pull that ends in
 * a pair, moves, a pull that ends in three alike, a pull that ends in three sevens, and the menu's close. Exits with 1
 * if a test fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/pauseslots.h"
#include "../../src/client/slotsound.h"

#define RATE 22047
#define FPS 30

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

static int16_t buf[RATE * 2 * 20];

static int peak(const int16_t *s, int n) {
    int i, p = 0;
    for (i = 0; i < n * 2; i++)
        if (abs(s[i]) > p)
            p = abs(s[i]);
    return p;
}

static uint32_t hash(const int16_t *s, int n) {
    uint32_t h = 2166136261u;
    int i;
    for (i = 0; i < n * 2; i++) {
        h = (h ^ (uint16_t)s[i]) * 16777619u;
    }
    return h;
}

static void render(g64_slotsnd *c, int at, int n) {
    int done = 0;
    while (done < n) {
        int k = n - done < 1024 ? n - done : 1024;
        g64_slotsnd_mix(c, buf + (size_t)(at + done) * 2, k);
        done += k;
    }
}

/* One pull to its end. Returns the win, and checks the order of the stops. */
static int play(g64_slots *s, int win, int forced, unsigned *coins, int *frames) {
    unsigned ev, seen = 0;
    int f, order = 1;
    if (forced)
        g64_slots_pull_as(s, win);
    else
        g64_slots_pull(s);
    *coins = 0;
    for (f = 0; f < 600; f++) {
        ev = g64_slots_step(s);
        if ((ev & (G64_SLOT_EV_STOP << 1)) && !(seen & G64_SLOT_EV_STOP))
            order = 0;
        if ((ev & (G64_SLOT_EV_STOP << 2)) && !(seen & (G64_SLOT_EV_STOP << 1)))
            order = 0;
        if ((ev & G64_SLOT_EV_WIN) && !(ev & (G64_SLOT_EV_STOP << 2)))
            order = 0;
        seen |= ev;
        *coins += (ev & G64_SLOT_EV_COIN) != 0;
        if (!g64_slots_spinning(s) && s->party == 0 && s->shown == s->credits)
            break;
    }
    *frames = f;
    return order && (seen & 7u) == 7u ? s->win : -1;
}

static void reels(void) {
    g64_slots s, t;
    unsigned coins, before;
    int frames, win, i, ends[4] = {0, 0, 0, 0}, same = 1;
    char line[96];
    g64_slots_init(&s, 1);
    check(g64_slots_spinning(&s) == 0 && g64_slots_step(&s) == 0, "a new machine stands still");
    for (win = G64_SLOT_NOTHING; win <= G64_SLOT_SEVENS; win++) {
        int a, b, c, got;
        before = s.credits;
        got = play(&s, win, 1, &coins, &frames);
        a = g64_slots_symbol(0, s.pos[0] / 256);
        b = g64_slots_symbol(1, s.pos[1] / 256);
        c = g64_slots_symbol(2, s.pos[2] / 256);
        snprintf(line, sizeof line, "a pull with end %d stops the reels in order on it, at whole symbols (%d %d %d)", win,
                 a, b, c);
        check(got == win && (s.pos[0] | s.pos[1] | s.pos[2]) % 256 == 0, line);
        snprintf(line, sizeof line, "and pays %u, counted up coin by coin (%u coins in %d frames)", g64_slots_pay(win),
                 coins, frames);
        check(s.credits - before == g64_slots_pay(win) && s.shown == s.credits && (coins > 0) == (win != 0) &&
                  frames < 600,
              line);
        if (win == G64_SLOT_SEVENS)
            check(a == G64_SLOT_SEVEN && b == G64_SLOT_SEVEN && c == G64_SLOT_SEVEN, "three sevens show three sevens");
    }
    g64_slots_pull_as(&s, G64_SLOT_SEVENS);
    for (i = 0; i < 10; i++)
        g64_slots_step(&s);
    g64_slots_pull_as(&s, G64_SLOT_NOTHING);
    check(play(&s, G64_SLOT_NOTHING, 1, &coins, &frames) == G64_SLOT_NOTHING, "a pull during a spin starts the spin again");
    g64_slots_init(&s, 77);
    g64_slots_init(&t, 77);
    for (i = 0; i < 400; i++) {
        int w = play(&s, 0, 0, &coins, &frames);
        if (w >= 0 && w < 4)
            ends[w]++;
        if (play(&t, 0, 0, &coins, &frames) != w || memcmp(&s, &t, sizeof s) != 0)
            same = 0;
    }
    snprintf(line, sizeof line, "400 random pulls give every end (%d nothing, %d pairs, %d threes, %d sevens)", ends[0],
             ends[1], ends[2], ends[3]);
    check(ends[0] > 60 && ends[1] > 60 && ends[2] > 30 && ends[3] > 8 && ends[0] + ends[1] + ends[2] + ends[3] == 400,
          line);
    check(same, "the same seed gives the same pulls");
}

static void sounds(void) {
    static g64_slotsnd c, d;
    static const char *const names[G64_SLOTSND_KINDS] = {"tick", "lever", "stop", "coin", "win", "big", "jackpot",
                                                         "back", "cashout", "cancel"};
    int k, n, p, quiet;
    char line[96];
    g64_slotsnd_init(&c, RATE, 5);
    g64_slotsnd_set(&c, 0, 1000);
    memset(buf, 0, sizeof buf);
    render(&c, 0, RATE);
    check(!g64_slotsnd_active(&c) && peak(buf, RATE) == 0, "silent until something starts");
    for (k = 0; k < G64_SLOTSND_CANCEL; k++) {
        g64_slotsnd_init(&c, RATE, 5);
        g64_slotsnd_set(&c, 0, 1000);
        memset(buf, 0, sizeof buf);
        g64_slotsnd_trigger(&c, k, 1);
        for (n = 0; n < RATE * 18 && g64_slotsnd_active(&c); n += 1024)
            render(&c, n, 1024);
        p = peak(buf, n);
        snprintf(line, sizeof line, "%s sounds and ends (peak %d, %d ms, hash %08x)", names[k], p,
                 (int)((long long)n * 1000 / RATE), (unsigned)hash(buf, n));
        check(p > 1500 && p < 32767 && !g64_slotsnd_active(&c), line);
    }
    g64_slotsnd_init(&c, RATE, 5);
    g64_slotsnd_set(&c, 3, 1000);
    memset(buf, 0, sizeof buf);
    render(&c, 0, RATE);
    p = peak(buf + RATE, RATE / 2);
    g64_slotsnd_set(&c, 0, 1000);
    render(&c, RATE, RATE);
    quiet = peak(buf + RATE * 3, RATE / 4);
    snprintf(line, sizeof line, "spinning reels rattle and stop (peak %d, then %d)", p, quiet);
    check(p > 1500 && quiet < 30 && !g64_slotsnd_active(&c), line);
    g64_slotsnd_init(&c, RATE, 5);
    g64_slotsnd_set(&c, 0, 1000);
    memset(buf, 0, sizeof buf);
    g64_slotsnd_trigger(&c, G64_SLOTSND_JACKPOT, 0);
    render(&c, 0, RATE);
    p = peak(buf, RATE);
    g64_slotsnd_trigger(&c, G64_SLOTSND_CANCEL, 0);
    render(&c, RATE, RATE);
    snprintf(line, sizeof line, "a cancel fades a jackpot within 100 ms (peak %d before, %d after)", p,
             peak(buf + (RATE + RATE / 10) * 2, RATE / 2));
    check(p > 3000 && peak(buf + (RATE + RATE / 10) * 2, RATE / 2) == 0 && !g64_slotsnd_active(&c), line);
    g64_slotsnd_init(&c, RATE, 5);
    g64_slotsnd_init(&d, RATE, 5);
    g64_slotsnd_set(&c, 0, 1000);
    g64_slotsnd_set(&d, 0, 250);
    memset(buf, 0, sizeof buf);
    g64_slotsnd_trigger(&c, G64_SLOTSND_BIG, 0);
    g64_slotsnd_trigger(&d, G64_SLOTSND_BIG, 0);
    render(&c, 0, RATE);
    render(&d, RATE, RATE);
    snprintf(line, sizeof line, "a quarter of the volume is about a quarter as loud (peak %d and %d)", peak(buf, RATE),
             peak(buf + RATE * 2, RATE));
    check(peak(buf + RATE * 2, RATE) * 3 < peak(buf, RATE) && peak(buf + RATE * 2, RATE) * 6 > peak(buf, RATE), line);
    g64_slotsnd_set(&c, 0, 0);
    memset(buf, 0, sizeof buf);
    g64_slotsnd_trigger(&c, G64_SLOTSND_JACKPOT, 0);
    render(&c, 0, RATE);
    check(peak(buf, RATE) == 0, "no volume, no sound");
}

static void put16(FILE *f, unsigned v) {
    fputc((int)(v & 255), f);
    fputc((int)(v >> 8 & 255), f);
}

static void put32(FILE *f, unsigned v) {
    put16(f, v & 65535u);
    put16(f, v >> 16);
}

/* The sample: the machine and its sounds run as the client runs them, a game frame at a time. */
static int sample(const char *path) {
    static g64_slotsnd c;
    g64_slots s;
    FILE *f;
    int frame, at = 0, total = 16 * FPS, n = RATE * 16, r;
    g64_slots_init(&s, 9);
    g64_slotsnd_init(&c, RATE, 5);
    memset(buf, 0, sizeof buf);
    for (frame = 0; frame < total; frame++) {
        unsigned ev;
        int to = (int)((long long)(frame + 1) * RATE / FPS), win = -1;
        if (frame == 15)
            win = G64_SLOT_PAIR;
        if (frame == 4 * FPS)
            win = G64_SLOT_THREE;
        if (frame == 9 * FPS - 20)
            win = G64_SLOT_SEVENS;
        if (frame == 90 || frame == 98 || frame == 106)
            g64_slotsnd_trigger(&c, G64_SLOTSND_TICK, 0);
        if (frame == 15 * FPS)
            g64_slotsnd_trigger(&c, G64_SLOTSND_CASHOUT, 0);
        if (win >= 0) {
            g64_slots_pull_as(&s, win);
            g64_slotsnd_trigger(&c, G64_SLOTSND_LEVER, 0);
        }
        ev = g64_slots_step(&s);
        for (r = 0; r < G64_SLOT_REELS; r++)
            if (ev & ((unsigned)G64_SLOT_EV_STOP << r))
                g64_slotsnd_trigger(&c, G64_SLOTSND_STOP, r);
        if (ev & G64_SLOT_EV_WIN)
            g64_slotsnd_trigger(&c, s.win == G64_SLOT_SEVENS ? G64_SLOTSND_JACKPOT
                                    : s.win == G64_SLOT_THREE ? G64_SLOTSND_BIG : G64_SLOTSND_WIN, 0);
        if (ev & G64_SLOT_EV_COIN)
            g64_slotsnd_trigger(&c, G64_SLOTSND_COIN, 0);
        g64_slotsnd_set(&c, frame < 15 * FPS ? g64_slots_spinning(&s) : 0, 1000);
        g64_slotsnd_mix(&c, buf + (size_t)at * 2, to - at);
        at = to;
    }
    f = fopen(path, "wb");
    if (f == NULL)
        return 1;
    fwrite("RIFF", 1, 4, f);
    put32(f, 36u + (unsigned)n * 4u);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, RATE);
    put32(f, RATE * 4);
    put16(f, 4);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, (unsigned)n * 4u);
    for (r = 0; r < n * 2; r++)
        put16(f, (unsigned)(uint16_t)buf[r]);
    fclose(f);
    printf("wrote %s (peak %d)\n", path, peak(buf, n));
    return 0;
}

int main(int argc, char **argv) {
    reels();
    sounds();
    if (argc > 1 && sample(argv[1]))
        failures++;
    printf("%s\n", failures ? "slots_test: FAILED" : "slots_test: all passed");
    return failures != 0;
}
