/* The on-screen keyboard (osk.h). */
#include "osk.h"

#include <stdio.h>
#include <string.h>

static int is_upper(int c) { return c >= 'A' && c <= 'Z'; }
static int is_lower(int c) { return c >= 'a' && c <= 'z'; }

/* The letters on the grid: the set without the space, and with both cases only the case the grid shows. Returns
   their count. */
static int grid_chars(const g64_osk *k, char *out) {
    int n = 0;
    const char *c;
    for (c = k->chars; *c; c++) {
        if (*c == ' ')
            continue;
        if (k->cases && (k->small ? is_upper(*c) : is_lower(*c)))
            continue;
        out[n++] = *c;
    }
    out[n] = 0;
    return n;
}

/* The last row's keys, in order. Returns their count. */
static int special_keys(const g64_osk *k, int *kinds) {
    int n = 0;
    if (strchr(k->chars, ' ') != NULL)
        kinds[n++] = G64_OSK_KEY_SPACE;
    if (k->cases)
        kinds[n++] = G64_OSK_KEY_CASE;
    kinds[n++] = G64_OSK_KEY_DEL;
    kinds[n++] = G64_OSK_KEY_OK;
    return n;
}

void g64_osk_open(g64_osk *k, const char *text, int limit, const char *chars, int mask) {
    int upper = 0, lower = 0;
    const char *c;
    memset(k, 0, sizeof *k);
    snprintf(k->chars, sizeof k->chars, "%s", chars ? chars : "");
    for (c = k->chars; *c; c++) {
        upper |= is_upper(*c);
        lower |= is_lower(*c);
    }
    k->cases = upper && lower;
    k->mask = mask != 0;
    k->limit = limit < 0 ? 0 : limit > G64_OSK_TEXT - 1 ? G64_OSK_TEXT - 1 : limit;
    for (c = text ? text : ""; *c && k->len < k->limit; c++) {
        /* A set of capitals alone takes a small letter as its capital. */
        char ch = is_lower(*c) && !lower ? (char)(*c - 'a' + 'A') : *c;
        if (strchr(k->chars, ch) != NULL)
            k->text[k->len++] = ch;
    }
    k->text[k->len] = 0;
}

int g64_osk_rows(const g64_osk *k) {
    char g[G64_OSK_CHARS];
    int n = grid_chars(k, g);
    return (n + G64_OSK_COLS - 1) / G64_OSK_COLS + 1;
}

int g64_osk_cols(const g64_osk *k, int row) {
    char g[G64_OSK_CHARS];
    int kinds[4], n = grid_chars(k, g), rows = (n + G64_OSK_COLS - 1) / G64_OSK_COLS;
    if (row < 0 || row > rows)
        return 0;
    if (row == rows)
        return special_keys(k, kinds);
    return n - row * G64_OSK_COLS < G64_OSK_COLS ? n - row * G64_OSK_COLS : G64_OSK_COLS;
}

int g64_osk_key(const g64_osk *k, int row, int col, char *label, size_t size) {
    char g[G64_OSK_CHARS];
    int kinds[4], n = grid_chars(k, g), rows = (n + G64_OSK_COLS - 1) / G64_OSK_COLS;
    if (size > 0)
        label[0] = 0;
    if (col < 0 || col >= g64_osk_cols(k, row))
        return -1;
    if (row < rows) {
        if (size > 1) {
            label[0] = g[row * G64_OSK_COLS + col];
            label[1] = 0;
        }
        return G64_OSK_KEY_CHAR;
    }
    special_keys(k, kinds);
    switch (kinds[col]) {
    case G64_OSK_KEY_SPACE: snprintf(label, size, "SPACE"); break;
    case G64_OSK_KEY_CASE: snprintf(label, size, "%s", k->small ? "ABC" : "abc"); break;
    case G64_OSK_KEY_DEL: snprintf(label, size, "DEL"); break;
    default: snprintf(label, size, "OK"); break;
    }
    return kinds[col];
}

int g64_osk_type(g64_osk *k, int c) {
    if (c == 8) {
        if (k->len == 0)
            return 0;
        k->text[--k->len] = 0;
        return 1;
    }
    if (c <= 0 || c > 126 || strchr(k->chars, c) == NULL || k->len >= k->limit)
        return 0;
    k->text[k->len++] = (char)c;
    k->text[k->len] = 0;
    return 1;
}

/* The chosen key stays on the grid: a shorter row takes its last key, and a grid with fewer rows its last row. */
static void keep_col(g64_osk *k) {
    int rows = g64_osk_rows(k), cols;
    if (k->row >= rows)
        k->row = rows - 1;
    cols = g64_osk_cols(k, k->row);
    if (k->col >= cols)
        k->col = cols - 1;
    if (k->col < 0)
        k->col = 0;
}

int g64_osk_press(g64_osk *k, int pressed) {
    int rows = g64_osk_rows(k), changed = 0;
    if (k->done)
        return 0;
    if (pressed & G64_OSK_UP)
        k->row = (k->row + rows - 1) % rows;
    if (pressed & G64_OSK_DOWN)
        k->row = (k->row + 1) % rows;
    keep_col(k);
    if (pressed & (G64_OSK_LEFT | G64_OSK_RIGHT)) {
        int cols = g64_osk_cols(k, k->row);
        if (cols > 0)
            k->col = (k->col + ((pressed & G64_OSK_LEFT) ? cols - 1 : 1)) % cols;
    }
    if (pressed & G64_OSK_A) {
        char label[8];
        switch (g64_osk_key(k, k->row, k->col, label, sizeof label)) {
        case G64_OSK_KEY_CHAR: changed |= g64_osk_type(k, (unsigned char)label[0]); break;
        case G64_OSK_KEY_SPACE: changed |= g64_osk_type(k, ' '); break;
        case G64_OSK_KEY_CASE:
            k->small = !k->small;
            keep_col(k);
            break;
        case G64_OSK_KEY_DEL: changed |= g64_osk_type(k, 8); break;
        case G64_OSK_KEY_OK: k->done = 1; break;
        default: break;
        }
    }
    if (pressed & G64_OSK_B)
        changed |= g64_osk_type(k, 8);
    if (pressed & G64_OSK_START)
        k->done = 1;
    return changed;
}

void g64_osk_shown(const g64_osk *k, char *out, size_t size) {
    size_t i;
    if (size == 0)
        return;
    for (i = 0; i < (size_t)k->len && i + 1 < size; i++)
        out[i] = k->mask ? '*' : k->text[i];
    out[i] = 0;
}
