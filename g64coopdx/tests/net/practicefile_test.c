/* Practice's files without the game (src/client/practicefile.c): the best times file and the ghost file, written,
 * read back, and refused when they break a rule. make test runs it, also under Wine (make test-windows). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/practicefile.h"

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static g64_ghost ghost, back;
static uint8_t file[G64_GHOST_HEAD + G64_PRACTICE_PACK + G64_PRACTICE_MAX_FRAMES * 12];

static void bests(void) {
    static g64_bests b, r;
    static char text[64 * 1024];
    static const char messy[] = "# note\n10 600 \n10 500\n11 700 Garib Island\r\n"
                                "48 100 \n12 0 \n13 99999999 \n14 x \n15 100 \x01" "bad\n16 200\n17";
    memset(&b, 0, sizeof b);
    check(g64_bests_offer(&b, 10, "", 600) == 1 && g64_bests_offer(&b, 10, "", 700) == 0 &&
              g64_bests_offer(&b, 10, "", 550) == 1 && g64_bests_get(&b, 10, "") == 550,
          "a time is kept only when it beats the level's best");
    check(g64_bests_offer(&b, 10, "Garib Island", 900) == 1 && g64_bests_get(&b, 10, "") == 550 &&
              g64_bests_get(&b, 10, "Garib Island") == 900 && g64_bests_get(&b, 11, "") == -1,
          "a pack's level keeps its own time");
    check(g64_bests_offer(&b, 48, "", 10) == -1 && g64_bests_offer(&b, 1, "", 0) == -1 &&
              g64_bests_offer(&b, 1, "", G64_PRACTICE_MAX_FRAMES + 1) == -1 && g64_bests_offer(&b, 1, "a\nb", 5) == -1,
          "a bad level, time or pack is refused");
    g64_bests_write(&b, text, sizeof text);
    check(g64_bests_parse(text, strlen(text), &r) == 2 && g64_bests_get(&r, 10, "") == 550 &&
              g64_bests_get(&r, 10, "Garib Island") == 900,
          "the file reads back as it was written");
    check(g64_bests_parse(messy, sizeof messy - 1, &r) == 3 && g64_bests_get(&r, 10, "") == 500 &&
              g64_bests_get(&r, 11, "Garib Island") == 700 && g64_bests_get(&r, 16, "") == 200,
          "a damaged file keeps its good lines, and a level twice keeps the faster time");
    check(g64_bests_parse(NULL, 0, &r) == 0, "no file has no times");
    {
        int i, ok = 1;
        memset(&b, 0, sizeof b);
        for (i = 0; i < G64_BESTS_MAX; i++) {
            char pack[16];
            snprintf(pack, sizeof pack, "p%d", i);
            ok &= g64_bests_offer(&b, i % G64_PRACTICE_LEVELS, pack, 100) == 1;
        }
        ok &= g64_bests_offer(&b, 1, "one more", 100) == -1;
        check(ok, "the table holds 256 times, and refuses one more");
    }
    {
        size_t need = g64_bests_write(&b, text, 8);
        check(need > 8 && strlen(text) == 7, "a short buffer gets the start, and the length it needs");
    }
}

static void ghosts(void) {
    size_t n;
    int k, same = 1;
    char name[64];
    memset(&ghost, 0, sizeof ghost);
    ghost.level = 10;
    ghost.frames = 1234;
    ghost.count = 300;
    snprintf(ghost.pack, sizeof ghost.pack, "Garib Island");
    for (k = 0; k < ghost.count; k++) {
        ghost.pos[k][0] = (float)k * 1.5f;
        ghost.pos[k][1] = -20.25f;
        ghost.pos[k][2] = 1000.0f - (float)k;
    }
    n = g64_ghost_write(&ghost, file, sizeof file);
    check(n == g64_ghost_size(&ghost) && n == G64_GHOST_HEAD + 12 + 300 * 12, "a ghost writes its places");
    check(g64_ghost_parse(file, n, &back) == 0 && back.level == 10 && back.frames == 1234 && back.count == 300 &&
              strcmp(back.pack, "Garib Island") == 0,
          "it reads back with its level, time and pack");
    for (k = 0; k < 300; k++)
        same &= memcmp(back.pos[k], ghost.pos[k], sizeof back.pos[k]) == 0;
    check(same, "every place reads back the same");
    check(g64_ghost_parse(file, n - 1, &back) != 0 && back.count == 0 && g64_ghost_parse(file, n + 1, &back) != 0,
          "a ghost of the wrong length is refused");
    file[8] = 2;
    check(g64_ghost_parse(file, n, &back) != 0, "another version is refused");
    file[8] = 1;
    {
        /* A NaN in the places. */
        uint8_t keep[4];
        memcpy(keep, file + G64_GHOST_HEAD + 12 + 40, 4);
        memcpy(file + G64_GHOST_HEAD + 12 + 40, "\x00\x00\xc0\x7f", 4);
        check(g64_ghost_parse(file, n, &back) != 0, "a place that isn't a number is refused");
        memcpy(file + G64_GHOST_HEAD + 12 + 40, keep, 4);
    }
    file[12] = 48;
    check(g64_ghost_parse(file, n, &back) != 0, "a level out of range is refused");
    file[12] = 10;
    check(g64_ghost_parse(file, n, &back) == 0, "the mended file reads again");
    ghost.count = 0;
    check(g64_ghost_write(&ghost, file, sizeof file) == 0, "a ghost without places isn't written");
    g64_ghost_name(name, sizeof name, 10, "");
    check(strncmp(name, "practice-ghost-10-", 18) == 0 && strstr(name, ".bin") != NULL, "a ghost's file name");
    {
        char other[64];
        g64_ghost_name(other, sizeof other, 10, "Garib Island");
        check(strcmp(name, other) != 0, "a pack's ghost has its own file");
    }
}

int main(void) {
    bests();
    ghosts();
    printf("%s practice's files\n", failed ? "FAIL" : "ok  ");
    return failed;
}
