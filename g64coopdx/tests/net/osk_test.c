/* Tests of the on-screen keyboard (src/client/osk.c), without the game: the grid, the moves, the keys and the text.
 *
 * Usage: osk_test. Exits with 1 if a test fails. */
#include <stdio.h>
#include <string.h>

#include "../../src/client/osk.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

/* The key's label at the chosen place. */
static const char *at(const g64_osk *k) {
    static char label[8];
    g64_osk_key(k, k->row, k->col, label, sizeof label);
    return label;
}

int main(void) {
    static const char code[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static const char text[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!'*,-./:? ";
    static const char ap[] = "AaBbCcDdEeFfGgHhIiJjKkLlMmNnOoPpQqRrSsTtUuVvWwXxYyZz0123456789_!'*,-./:? ";
    char label[8], shown[16];
    g64_osk k;
    int i;

    /* A room code: 32 letters on 4 rows, then DEL and OK. No space and no case key. */
    g64_osk_open(&k, "AB1C", 6, code, 0);
    check(strcmp(k.text, "ABC") == 0, "a text keeps only the set's letters");
    check(g64_osk_rows(&k) == 5 && g64_osk_cols(&k, 3) == 2 && g64_osk_cols(&k, 4) == 2,
          "a room code's grid: 4 rows of letters, the last with 2, then DEL and OK");
    check(g64_osk_key(&k, 4, 0, label, sizeof label) == G64_OSK_KEY_DEL && strcmp(label, "DEL") == 0 &&
              g64_osk_key(&k, 4, 1, label, sizeof label) == G64_OSK_KEY_OK,
          "its last row has DEL and OK");
    check(g64_osk_key(&k, 5, 0, label, sizeof label) < 0 && g64_osk_key(&k, 0, 10, label, sizeof label) < 0,
          "no key outside the grid");

    /* Moves: right, down, wrap at the ends, a short row takes its last key. */
    g64_osk_press(&k, G64_OSK_RIGHT);
    check(strcmp(at(&k), "B") == 0, "right moves one key");
    g64_osk_press(&k, G64_OSK_LEFT);
    g64_osk_press(&k, G64_OSK_LEFT);
    check(k.col == 9 && strcmp(at(&k), "K") == 0, "left at the start goes round to the row's end");
    g64_osk_press(&k, G64_OSK_UP);
    check(k.row == 4 && k.col == 1 && strcmp(at(&k), "OK") == 0, "up at the top goes round to the last row's end");
    g64_osk_press(&k, G64_OSK_DOWN);
    check(k.row == 0 && k.col == 1, "down at the bottom goes round to the top");

    /* Typing: A types, the limit holds, B and DEL take a letter away. */
    check(g64_osk_press(&k, G64_OSK_A) && strcmp(k.text, "ABCB") == 0, "A types the chosen letter");
    g64_osk_press(&k, G64_OSK_A);
    g64_osk_press(&k, G64_OSK_A);
    check(!g64_osk_press(&k, G64_OSK_A) && k.len == 6, "the text stops at its limit");
    check(g64_osk_press(&k, G64_OSK_B) && k.len == 5, "B takes the last letter away");
    k.row = 4, k.col = 0;
    check(g64_osk_press(&k, G64_OSK_A) && k.len == 4, "A on DEL takes the last letter away");
    for (i = 0; i < 10; i++)
        g64_osk_press(&k, G64_OSK_B);
    check(k.len == 0 && k.text[0] == 0 && !g64_osk_press(&k, G64_OSK_B), "B on an empty text does nothing");
    check(!k.done, "the keyboard is still open");
    g64_osk_press(&k, G64_OSK_START);
    check(k.done, "Start finishes");
    check(!g64_osk_press(&k, G64_OSK_A), "a finished keyboard takes nothing");
    g64_osk_open(&k, "", 6, code, 0);
    k.row = 4, k.col = 1;
    g64_osk_press(&k, G64_OSK_A);
    check(k.done, "A on OK finishes");

    /* A name: the space key, no case key. */
    g64_osk_open(&k, "AB", 16, text, 0);
    check(g64_osk_rows(&k) == 6 && g64_osk_cols(&k, 5) == 3 &&
              g64_osk_key(&k, 5, 0, label, sizeof label) == G64_OSK_KEY_SPACE,
          "a name's grid: 45 letters, then SPACE, DEL and OK");
    k.row = 5, k.col = 0;
    g64_osk_press(&k, G64_OSK_A);
    check(strcmp(k.text, "AB ") == 0, "SPACE types a space");
    check(g64_osk_type(&k, 'Z') && !g64_osk_type(&k, 'z') && !g64_osk_type(&k, '#') && strcmp(k.text, "AB Z") == 0,
          "a typed letter outside the set is refused");

    g64_osk_open(&k, "Fraser 7", 16, text, 0);
    check(strcmp(k.text, "FRASER 7") == 0, "a name with small letters opens whole, in capitals");

    /* Archipelago's fields: both cases, one at a time, with the case key. */
    g64_osk_open(&k, "Slot_1", 16, ap, 0);
    check(strcmp(k.text, "Slot_1") == 0 && k.cases, "a set with both cases keeps the text's case");
    check(g64_osk_rows(&k) == 6 && g64_osk_cols(&k, 0) == 10 && strcmp(at(&k), "A") == 0,
          "the capitals first: 46 keys, then SPACE, the case key, DEL and OK");
    check(g64_osk_key(&k, 5, 1, label, sizeof label) == G64_OSK_KEY_CASE && strcmp(label, "abc") == 0,
          "the case key shows the small letters");
    k.row = 5, k.col = 1;
    g64_osk_press(&k, G64_OSK_A);
    check(k.small && g64_osk_key(&k, 0, 0, label, sizeof label) == G64_OSK_KEY_CHAR && strcmp(label, "a") == 0,
          "A on it shows the small letters");
    check(g64_osk_key(&k, 5, 1, label, sizeof label) == G64_OSK_KEY_CASE && strcmp(label, "ABC") == 0,
          "and it shows the capitals next");
    k.row = 0, k.col = 0;
    g64_osk_press(&k, G64_OSK_A);
    check(strcmp(k.text, "Slot_1a") == 0, "a small letter is typed as a small letter");

    /* A password shows as stars. */
    g64_osk_open(&k, "secret", 16, ap, 1);
    g64_osk_shown(&k, shown, sizeof shown);
    check(strcmp(shown, "******") == 0, "a password shows as stars");
    g64_osk_shown(&k, shown, 4);
    check(strcmp(shown, "***") == 0, "the shown text stays inside its buffer");

    /* A limit above the buffer is cut to it, and a very long text stops there. */
    {
        char longText[300];
        memset(longText, 'A', sizeof longText - 1);
        longText[sizeof longText - 1] = 0;
        g64_osk_open(&k, longText, 1000, text, 0);
        check(k.len == G64_OSK_TEXT - 1 && k.text[G64_OSK_TEXT - 1] == 0, "a long text stops at the buffer's end");
    }

    printf("osk_test: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
