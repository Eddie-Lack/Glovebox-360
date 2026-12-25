/* The practice menu's memory view and its pokes page (prtools.h), ported from the practice ROM's memview.c.
 *
 * The view shows the game's memory as the N64's addresses (0x80000000 and on). A word changed in place, a poke and a
 * flip are requests to the session (prt_poke_set and the others): the game changes them at a frame, as every other
 * practice tool does. The view only reads (prt_memory_read). */
#include <string.h>

#include "prtools.h"

#define VIEW_X 16
#define VIEW_Y 28
#define VIEW_W 288
#define ROWS 12
#define ROW_H 10
#define RAM_FIRST 0x80000000u
#define RAM_END 0x80800000u
#define YELLOW 0xFFE070FFu
#define GREEN 0x80D080FFu
#define ORANGE 0xFF9060FFu
#define HELP 0x8090A8FFu
#define WHITE 0xFFFFFFFFu

uint32_t pr_watch[PR_WATCHES];
uint8_t pr_watch_size[PR_WATCHES];
uint32_t pr_memory_address = 0x801E76D4u; /* timer321: a first example, as on the console */
pr_poke pr_pokes[PR_POKES];

static uint8_t size = 4;      /* bytes of the value at the address: 4, 2 or 1 */
static uint8_t addressDigit;  /* 0: the highest of the address's 8 digits */
static uint8_t valueDigit = 7; /* 0: the highest of the value's 2 * size digits */
static uint8_t editValue;     /* 1: up and down change the value at the address */
static uint8_t page;          /* 0: the words; 1: the pokes */
static uint8_t pokesOnly;     /* 1: the pokes page was opened from its row, so B closes the view */
static uint8_t selected;      /* the poke chosen on the pokes page */
static uint16_t cLast, cCandidate;

static const char *const pokeModeNames[PR_POKE_MODES] = {"off", "once", "freeze", "random", "flip"};
static const int pokePeriods[6] = {1, 2, 5, 10, 30, 60};

/* An address that a value of the view's size may stand at: inside RDRAM and aligned. */
static uint32_t clamp(uint32_t a) {
    a &= ~(uint32_t)(size - 1);
    if (a < RAM_FIRST)
        a = RAM_FIRST;
    if (a > RAM_END - size)
        a = RAM_END - size;
    return a;
}

static uint32_t read_at(uint32_t a, int bytes) {
    int ok = 0;
    uint32_t v = prt_memory_read(a - RAM_FIRST, bytes, &ok);
    return ok ? v : 0;
}

/* The value with one of its hex digits (0 the highest of digits) stepped up or down, wrapping in the digit. */
static uint32_t step_digit(uint32_t v, int digits, int d, int step) {
    int shift = (digits - 1 - d) * 4;
    uint32_t nib = (v >> shift) & 15;
    nib = (nib + (uint32_t)(step + 16)) & 15;
    v = (v & ~(15u << shift)) | nib << shift;
    return digits < 8 ? v & ((1u << (digits * 4)) - 1) : v;
}

/* A C button pressed alone: the views take single C presses, and the four together close the menu. */
static uint16_t c_taps(uint16_t held) {
    uint16_t c = held & PR_C_ALL, taps = 0;
    if (c != 0 && (c & (c - 1)) == 0 && cLast == 0)
        cCandidate = c;
    else if (c != 0 && c != cCandidate)
        cCandidate = 0;
    if (c == 0 && cLast != 0 && cCandidate != 0) {
        taps = cCandidate;
        cCandidate = 0;
    }
    cLast = c;
    return taps;
}

static int watched(uint32_t a) {
    int i;
    for (i = 0; i < PR_WATCHES; i++)
        if (pr_watch[i] != 0 && pr_watch[i] == a)
            return 1;
    return 0;
}

static int poked(uint32_t a) {
    int i;
    for (i = 0; i < PR_POKES; i++)
        if (pr_pokes[i].address != 0 && (pr_pokes[i].address & ~3u) == a)
            return 1;
    return 0;
}

static void watch(uint32_t a) {
    int i;
    for (i = 0; i < PR_WATCHES; i++)
        if (pr_watch[i] == a)
            return;
    for (i = 0; i < PR_WATCHES; i++)
        if (pr_watch[i] == 0) {
            pr_watch[i] = a;
            pr_watch_size[i] = size;
            return;
        }
    memmove(pr_watch, pr_watch + 1, sizeof pr_watch - sizeof pr_watch[0]);
    memmove(pr_watch_size, pr_watch_size + 1, sizeof pr_watch_size - sizeof pr_watch_size[0]);
    pr_watch[PR_WATCHES - 1] = a;
    pr_watch_size[PR_WATCHES - 1] = size;
}

/* Z on a word: it becomes a poke that holds its value now, in the first free row. */
static void mark(uint32_t a, uint32_t value) {
    int i;
    for (i = 0; i < PR_POKES; i++)
        if (pr_pokes[i].address == 0) {
            pr_pokes[i].address = a;
            pr_pokes[i].value = value;
            pr_pokes[i].size = size;
            pr_pokes[i].bits = (uint8_t)(size * 8);
            pr_pokes[i].mode = PR_POKE_FREEZE;
            pr_pokes[i].period = 0;
            prt_poke_send(i);
            selected = (uint8_t)i;
            pr_message("Poked");
            return;
        }
    pr_message("No free poke");
}

static void open_words(void) {
    page = 0;
    pokesOnly = 0;
    cLast = 0xFFFF;
    cCandidate = 0;
}

static void open_pokes(void) {
    page = 1;
    pokesOnly = 1;
    cLast = 0xFFFF;
    cCandidate = 0;
}

static int poke_input(uint16_t pressed, uint16_t taps) {
    pr_poke *p = &pr_pokes[selected];
    pr_poke before = *p;
    if (pressed & PR_B) {
        if (pokesOnly)
            return 0;
        page = 0;
        return 1;
    }
    if (pressed & PR_UP)
        selected = (uint8_t)((selected + PR_POKES - 1) % PR_POKES);
    if (pressed & PR_DOWN)
        selected = (uint8_t)((selected + 1) % PR_POKES);
    if (pressed & (PR_UP | PR_DOWN) || p->address == 0)
        return 1;
    if (pressed & PR_LEFT)
        p->mode = (uint8_t)((p->mode + PR_POKE_MODES - 1) % PR_POKE_MODES);
    if (pressed & PR_RIGHT)
        p->mode = (uint8_t)((p->mode + 1) % PR_POKE_MODES);
    if (taps & PR_CRIGHT) {
        p->size = (uint8_t)(p->size == 4 ? 1 : p->size * 2);
        p->bits = (uint8_t)(p->size * 8);
    }
    if (taps & PR_CLEFT) {
        p->size = (uint8_t)(p->size == 1 ? 4 : p->size / 2);
        p->bits = (uint8_t)(p->size * 8);
    }
    if (taps & PR_CUP)
        p->bits = (uint8_t)(p->bits * 2 > p->size * 8 ? 1 : p->bits * 2);
    if (taps & PR_CDOWN)
        p->bits = (uint8_t)(p->bits <= 1 ? p->size * 8 : (p->bits + 1) / 2);
    if (pressed & PR_R)
        p->period = (uint8_t)((p->period + 1) % 6);
    if (pressed & PR_L)
        p->period = (uint8_t)((p->period + 5) % 6);
    if (pressed & PR_Z) {
        prt_poke_clear(selected);
        return 1;
    }
    /* A smaller size keeps the address aligned and the value in its bytes. */
    p->address &= ~(uint32_t)(p->size - 1);
    if (p->size < 4)
        p->value &= (1u << (p->size * 8)) - 1;
    if (pressed & PR_A)
        prt_poke_write(selected);
    else if (memcmp(&before, p, sizeof before) != 0)
        prt_poke_send(selected);
    if (pressed & PR_START) {
        size = p->size;
        pr_memory_address = clamp(p->address);
        valueDigit = (uint8_t)(size * 2 - 1);
        editValue = 0;
        page = 0;
    }
    return 1;
}

static int input(uint16_t pressed, uint16_t held) {
    uint16_t taps = c_taps(held);
    int digits = size * 2, step = 0;
    if (page == 1)
        return poke_input(pressed, taps);
    if (pressed & PR_B)
        return 0;
    if (pressed & PR_Z)
        mark(pr_memory_address, read_at(pr_memory_address, size));
    if (pressed & PR_START) {
        page = 1;
        pokesOnly = 0;
        return 1;
    }
    if (taps & (PR_CLEFT | PR_CRIGHT)) {
        if (taps & PR_CRIGHT)
            size = (uint8_t)(size == 1 ? 4 : size / 2);
        else
            size = (uint8_t)(size == 4 ? 1 : size * 2);
        pr_memory_address = clamp(pr_memory_address);
        digits = size * 2;
        valueDigit = (uint8_t)(digits - 1);
    }
    if (pressed & PR_R)
        editValue ^= 1;
    if (pressed & PR_A)
        watch(pr_memory_address);
    if (pressed & PR_L)
        memset(pr_watch, 0, sizeof pr_watch);
    if (pressed & PR_LEFT) {
        if (editValue)
            valueDigit = (uint8_t)((valueDigit + digits - 1) % digits);
        else
            addressDigit = (uint8_t)((addressDigit + 7) % 8);
    }
    if (pressed & PR_RIGHT) {
        if (editValue)
            valueDigit = (uint8_t)((valueDigit + 1) % digits);
        else
            addressDigit = (uint8_t)((addressDigit + 1) % 8);
    }
    if (pressed & PR_UP)
        step = 1;
    if (pressed & PR_DOWN)
        step = -1;
    if (step != 0) {
        if (editValue) {
            /* An edit in place is a poke that writes once. */
            uint32_t v = step_digit(read_at(pr_memory_address, size), digits, valueDigit % digits, step);
            prt_poke_once(pr_memory_address, v, size);
        } else {
            pr_memory_address = clamp(step_digit(pr_memory_address, 8, addressDigit, step));
        }
    }
    return 1;
}

static void panel(pr_draw *d, int rows, const char *title) {
    pr_look look = {pr_set.menuOpacity, pr_set.menuAcross, pr_set.menuDown};
    pr_draw_rect(d, VIEW_X, VIEW_Y, VIEW_X + VIEW_W, VIEW_Y + 20 + rows * ROW_H, pr_menu_panel_color(&look, 0));
    pr_draw_rect(d, VIEW_X, VIEW_Y, VIEW_X + VIEW_W, VIEW_Y + 13, pr_menu_panel_color(&look, 1));
    pr_draw_text(d, VIEW_X + 6, VIEW_Y + 3, YELLOW, title);
}

static void digit_mark(pr_draw *d, int x, int y, int column, int digit) {
    pr_draw_rect(d, x + (column + digit) * 6 - 1, y + 9, x + (column + digit) * 6 + 5, y + 10, YELLOW);
}

static void pokes_draw(pr_draw *d) {
    char buf[64], value[9];
    int x = VIEW_X + 6, y = VIEW_Y + 16, i;
    panel(d, ROWS + 4, "Pokes");
    pr_draw_text(d, x, y, HELP, "# address  value    mode   bits every writes");
    for (i = 0; i < PR_POKES; i++) {
        const pr_poke *p = &pr_pokes[i];
        int row = y + (i + 1) * ROW_H + 2;
        if (i == selected)
            pr_draw_rect(d, VIEW_X + 2, row - 1, VIEW_X + VIEW_W - 2, row + ROW_H - 2, 0x5070D060u);
        if (p->address == 0) {
            pr_format(buf, sizeof buf, "%d -", i + 1);
            pr_draw_text(d, x, row, HELP, buf);
            continue;
        }
        pr_format(value, sizeof value, p->size == 1 ? "%02X" : p->size == 2 ? "%04X" : "%08X", p->value);
        pr_format(buf, sizeof buf, "%d %08X %-8s %-6s %-4d /%-3d  %u", i + 1, p->address, value,
                  pokeModeNames[p->mode % PR_POKE_MODES], p->bits, pokePeriods[p->period % 6], prt_poke_count(i));
        pr_draw_text(d, x, row, i == selected ? YELLOW : WHITE, buf);
    }
    y += (PR_POKES + 2) * ROW_H;
    pr_format(buf, sizeof buf, "</> mode  C</> size  C^v bits  %s %s every", prt_button(PR_L), prt_button(PR_R));
    pr_draw_text(d, x, y, HELP, buf);
    pr_format(buf, sizeof buf, "%s write now  %s clear  %s words  %s back", prt_button(PR_A), prt_button(PR_Z),
              prt_button(PR_START), prt_button(PR_B));
    pr_draw_text(d, x, y + ROW_H, HELP, buf);
    pr_draw_text(d, x, y + 2 * ROW_H, prt_pokes_running() ? ORANGE : HELP,
                 prt_pokes_running() ? "Modified game! Writes only to RDRAM" : "Writes only to RDRAM");
}

static void draw(pr_draw *d) {
    uint32_t first = (pr_memory_address & ~0xFu) - (ROWS / 2) * 16, value = read_at(pr_memory_address, size);
    char buf[64];
    int x = VIEW_X + 6, y = VIEW_Y + 16, digits = size * 2, r, w;
    if (page == 1) {
        pokes_draw(d);
        return;
    }
    panel(d, ROWS + 4, "Memory");
    pr_format(buf, sizeof buf, size == 1 ? "%08X: %02X" : size == 2 ? "%08X: %04X" : "%08X: %08X", pr_memory_address,
              value);
    pr_draw_text(d, x, y, WHITE, buf);
    digit_mark(d, x, y, editValue ? 10 : 0, editValue ? valueDigit % digits : addressDigit);
    if (size == 4) {
        float f;
        memcpy(&f, &value, sizeof f);
        if (f == f && f < 1e9f && f > -1e9f)
            pr_format(buf, sizeof buf, "%d  %.4f", (int32_t)value, (double)f);
        else
            pr_format(buf, sizeof buf, "%d", (int32_t)value);
    } else {
        pr_format(buf, sizeof buf, "%d", size == 1 ? (int)(int8_t)value : (int)(int16_t)value);
    }
    pr_draw_text(d, x + 120, y, 0xB0B8C8FFu, buf);
    for (r = 0; r < ROWS; r++) {
        uint32_t a = first + (uint32_t)r * 16;
        int row = y + (r + 2) * ROW_H;
        if (a < RAM_FIRST || a >= RAM_END)
            continue;
        pr_format(buf, sizeof buf, "%08X", a);
        pr_draw_text(d, x, row, HELP, buf);
        for (w = 0; w < 4; w++) {
            uint32_t p = a + (uint32_t)w * 4;
            uint32_t color = p == (pr_memory_address & ~3u) ? YELLOW : poked(p) ? ORANGE : watched(p) ? GREEN : WHITE;
            pr_format(buf, sizeof buf, "%08X", read_at(p, 4));
            pr_draw_text(d, x + 54 + w * 54, row, color, buf);
        }
    }
    if (editValue)
        pr_format(buf, sizeof buf, "^v change the word  %s address  %s back", prt_button(PR_R), prt_button(PR_B));
    else
        pr_format(buf, sizeof buf, "^v</> address  %s edit  %s watch  %s clear", prt_button(PR_R), prt_button(PR_A),
                  prt_button(PR_L));
    pr_draw_text(d, x, y + (ROWS + 2) * ROW_H, HELP, buf);
    pr_format(buf, sizeof buf, "%s poke this word  %s pokes", prt_button(PR_Z), prt_button(PR_START));
    pr_draw_text(d, x, y + (ROWS + 3) * ROW_H, HELP, buf);
}

/* The watch list on the HUD: each watched word and its value now. */
void pr_watch_draw(pr_draw *d, int x, int y) {
    char buf[32];
    int i;
    for (i = 0; i < PR_WATCHES; i++)
        if (pr_watch[i] != 0) {
            uint32_t v = read_at(pr_watch[i], pr_watch_size[i] ? pr_watch_size[i] : 4);
            pr_format(buf, sizeof buf, "%08X %08X", pr_watch[i], v);
            pr_draw_text(d, x, y, WHITE, buf);
            y += 10;
        }
}

const pr_view pr_memory_view = {open_words, input, draw};
const pr_view pr_poke_view = {open_pokes, input, draw};
