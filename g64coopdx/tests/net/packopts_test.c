/* The reader of a pack's options (src/client/packopts.c): calls it takes, calls it skips, and the packs' own scripts.
 * Every game.option call in a script of packs/ and packs-extra/ must be one the menu can read, and the same number
 * must not be declared twice in different ways.
 *
 * Arguments: script files to check. Prints "ok: 0 failures" at the end. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/packopts.h"

static int failed;

static void expect(const char *name, const char *script, int count, int n, const char *label, int def, int min,
                   int max, int step, const char *unit) {
    g64_pack_option o[G64_PACK_OPTIONS];
    int got = g64_pack_options(script, strlen(script), o);
    if (got != count) {
        printf("FAIL %s: %d options, expected %d\n", name, got, count);
        failed++;
        return;
    }
    if (n < 0)
        return;
    if (!o[n].set || strcmp(o[n].label, label) != 0 || o[n].def != def || o[n].min != min || o[n].max != max ||
        o[n].step != step || strcmp(o[n].unit, unit) != 0) {
        printf("FAIL %s: option %d is [%s] %d %d..%d step %d [%s]\n", name, n, o[n].label, o[n].def, o[n].min, o[n].max,
               o[n].step, o[n].unit);
        failed++;
    }
}

/* The game.option calls of a script that the reader doesn't take: each one's number must be declared by another. */
static void check_script(const char *path) {
    static char buf[256 * 1024];
    g64_pack_option o[G64_PACK_OPTIONS];
    FILE *f = fopen(path, "rb");
    size_t size;
    const char *p;
    int calls = 0;
    if (!f) {
        printf("FAIL %s: can't read it\n", path);
        failed++;
        return;
    }
    size = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[size] = 0;
    g64_pack_options(buf, size, o);
    for (p = strstr(buf, "game.option("); p; p = strstr(p + 1, "game.option(")) {
        /* The call's own declaration, read alone, must match the first one of its number. */
        g64_pack_option one[G64_PACK_OPTIONS];
        const char *end = strchr(p, ')');
        int k;
        calls++;
        if (!end || g64_pack_options(p, (size_t)(end - p) + 1, one) != 1) {
            printf("FAIL %s: a game.option call the menu can't read: %.60s\n", path, p);
            failed++;
            continue;
        }
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (one[k].set && (strcmp(one[k].label, o[k].label) != 0 || one[k].def != o[k].def ||
                               one[k].min != o[k].min || one[k].max != o[k].max || one[k].step != o[k].step ||
                               strcmp(one[k].unit, o[k].unit) != 0 || strcmp(one[k].names, o[k].names) != 0)) {
                printf("FAIL %s: option %d is declared in two ways\n", path, k);
                failed++;
            }
    }
    if (calls)
        printf("    %s: %d calls\n", path, calls);
}

int main(int argc, char **argv) {
    int i;
    printf("the reader\n");
    expect("one option", "local t = game.option(0, \"EFFECT TIME\", 30, 5, 120, 5, \"S\") * 20", 1, 0,
           "EFFECT TIME", 30, 5, 120, 5, "S");
    expect("no step", "game.option( 3 , 'LIVES' , 3 , 1 , 9 )", 1, 3, "LIVES", 3, 1, 9, 1, "");
    expect("a step, no unit", "game.option(15, \"A\", -4, -10, 10, 2)", 1, 15, "A", -4, -10, 10, 2, "");
    expect("default kept in range", "game.option(1, \"B\", 99, 0, 10)", 1, 1, "B", 10, 0, 10, 1, "");
    expect("the first of a number counts", "game.option(2,'X',1,0,5) game.option(2,'Y',2,0,5)", 1, 2, "X", 1, 0, 5,
           1, "");
    expect("a name", "game.option(0, 'X', DEFAULT, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("a fraction", "game.option(0, 'X', 1.5, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("number 16", "game.option(16, 'X', 1, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("min above max", "game.option(0, 'X', 1, 5, 0)", 0, -1, "", 0, 0, 0, 0, "");
    expect("too large", "game.option(0, 'X', 1, 0, 1000001)", 0, -1, "", 0, 0, 0, 0, "");
    expect("step 0", "game.option(0, 'X', 1, 0, 5, 0)", 0, -1, "", 0, 0, 0, 0, "");
    expect("an empty label", "game.option(0, '', 1, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("a long label", "game.option(0, 'ABCDEFGHIJKLMNOPQRSTUVWXYZ', 1, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("an escape", "game.option(0, 'A\\\\nB', 1, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("a percent sign", "game.option(0, 'A%dB', 1, 0, 5)", 0, -1, "", 0, 0, 0, 0, "");
    expect("a percent unit", "game.option(0, 'A', 1, 0, 5, 1, '%n')", 0, -1, "", 0, 0, 0, 0, "");
    expect("a long unit", "game.option(0, 'A', 1, 0, 5, 1, 'SECONDSS')", 0, -1, "", 0, 0, 0, 0, "");
    expect("cut short", "game.option(0, 'A', 1, 0", 0, -1, "", 0, 0, 0, 0, "");
    expect("no close", "game.option(0, 'A', 1, 0, 5 x", 0, -1, "", 0, 0, 0, 0, "");
    expect("names", "game.option(6, \"CATCH-UP\", 0, 0, 3, 1, \"OFF|LOW|MEDIUM|HIGH\")", 1, 6, "CATCH-UP", 0, 0, 3, 1,
           "");
    expect("names on steps", "game.option(1, 'A', 2, 0, 4, 2, 'X|Y|Z')", 1, 1, "A", 2, 0, 4, 2, "");
    expect("a name too few", "game.option(6, 'A', 0, 0, 3, 1, 'OFF|LOW|HIGH')", 0, -1, "", 0, 0, 0, 0, "");
    expect("a name too many", "game.option(6, 'A', 0, 0, 1, 1, 'OFF|ON|MORE')", 0, -1, "", 0, 0, 0, 0, "");
    expect("an empty name", "game.option(6, 'A', 0, 0, 1, 1, 'OFF|')", 0, -1, "", 0, 0, 0, 0, "");
    expect("a long name", "game.option(6, 'A', 0, 0, 1, 1, 'OFF|ABCDEFGHIJKLMNOP')", 0, -1, "", 0, 0, 0, 0, "");
    expect("names off the steps", "game.option(6, 'A', 0, 0, 3, 2, 'X|Y')", 0, -1, "", 0, 0, 0, 0, "");
    expect("too many values to name", "game.option(6, 'A', 0, 0, 16, 1, 'A|B|C|D|E|F|G|H|I|J|K|L|M|N|O|P|Q')", 0, -1,
           "", 0, 0, 0, 0, "");
    expect("flags", "game.option(14, 'CHEATS', 0, 0, 7, 1, 'FAST+BIG HEADS+LOUD')", 1, 14, "CHEATS", 0, 0, 7, 1, "");
    expect("flags with another range", "game.option(14, 'A', 0, 0, 6, 1, 'X+Y+Z')", 0, -1, "", 0, 0, 0, 0, "");
    expect("flags from 1", "game.option(14, 'A', 1, 1, 7, 1, 'X+Y+Z')", 0, -1, "", 0, 0, 0, 0, "");
    expect("flags on steps", "game.option(14, 'A', 0, 0, 3, 3, 'X+Y')", 0, -1, "", 0, 0, 0, 0, "");
    expect("an empty flag", "game.option(14, 'A', 0, 0, 3, 1, 'X+')", 0, -1, "", 0, 0, 0, 0, "");
    expect("a long flag", "game.option(14, 'A', 0, 0, 3, 1, 'X+ABCDEFGHIJKLMNOP')", 0, -1, "", 0, 0, 0, 0, "");
    {
        g64_pack_option o[G64_PACK_OPTIONS];
        char t[32], u[32], v[32];
        const char *s = "game.option(14, 'CHEATS', 5, 0, 7, 1, 'FAST+BIG HEADS+LOUD') game.option(1, 'A', 0, 0, 1) "
                        "game.option(2, 'B', 0, 0, 2) game.option(3, 'C', 1, 0, 1, 1, 'OFF|ON')";
        g64_pack_options(s, strlen(s), o);
        g64_pack_option_text(&o[14], 5, t, sizeof t);
        if (o[14].flags != 3 || !g64_pack_option_flag(&o[14], 0, u, sizeof u) || strcmp(u, "FAST") != 0 ||
            !g64_pack_option_flag(&o[14], 1, u, sizeof u) || strcmp(u, "BIG HEADS") != 0 ||
            !g64_pack_option_flag(&o[14], 2, v, sizeof v) || strcmp(v, "LOUD") != 0 ||
            g64_pack_option_flag(&o[14], 3, v, sizeof v) || g64_pack_option_flag(&o[14], -1, v, sizeof v) ||
            g64_pack_option_flag(&o[1], 0, v, sizeof v) || strcmp(t, "2/3") != 0) {
            printf("FAIL the flags' names: %d [%s] [%s]\n", o[14].flags, u, t);
            failed++;
        }
        {
            g64_pack_option h[G64_PACK_OPTIONS];
            const char *hs = "game.option(4, '_RACER', 0, 0, 24) game.option(5, 'R_', 0, 0, 24)";
            g64_pack_options(hs, strlen(hs), h);
            if (!h[4].set || !h[4].hidden || !h[5].set || h[5].hidden) {
                printf("FAIL which options are hidden\n");
                failed++;
            }
        }
        if (!g64_pack_option_switch(&o[1]) || g64_pack_option_switch(&o[2]) || !g64_pack_option_switch(&o[3]) ||
            g64_pack_option_switch(&o[14]) || g64_pack_option_switch(&o[0])) {
            printf("FAIL which options are switches\n");
            failed++;
        }
    }
    {
        g64_pack_option o[G64_PACK_OPTIONS];
        char t[32], u[32], v[32], w[32];
        const char *s = "game.option(6, 'CATCH-UP', 0, 0, 3, 1, 'OFF|LOW|MEDIUM|HIGH') game.option(0, 'T', 30, 5, "
                        "120, 5, 'S')";
        g64_pack_options(s, strlen(s), o);
        g64_pack_option_text(&o[6], 0, t, sizeof t);
        g64_pack_option_text(&o[6], 3, u, sizeof u);
        g64_pack_option_text(&o[6], 2, v, 4);
        g64_pack_option_text(&o[0], 45, w, sizeof w);
        if (strcmp(t, "OFF") != 0 || strcmp(u, "HIGH") != 0 || strcmp(v, "MED") != 0 || strcmp(w, "45 S") != 0) {
            printf("FAIL the shown values: [%s] [%s] [%s] [%s]\n", t, u, v, w);
            failed++;
        }
    }
    {
        g64_pack_option o = {1, "A", "", 0, 5, 120, 5, "", 0, 0};
        if (g64_pack_option_clamp(&o, 47) != 45 || g64_pack_option_clamp(&o, 0) != 5 ||
            g64_pack_option_clamp(&o, 999) != 120 || g64_pack_option_clamp(&o, 7) != 5) {
            printf("FAIL the clamp\n");
            failed++;
        }
    }
    printf("the packs' scripts\n");
    for (i = 1; i < argc; i++)
        check_script(argv[i]);
    printf("ok: %d failures\n", failed);
    return failed != 0;
}
