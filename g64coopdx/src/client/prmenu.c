/* The practice menu's engine, font and drawing (prmenu.h). Ported from the practice ROM's practice/src/menu.c,
 * text.c and font.c, the owner's own code. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "prmenu.h"

/* The practice ROM's 5 by 7 font. */
const uint8_t pr_font[PR_FONT_COUNT][PR_FONT_HEIGHT] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* space */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04, 0x00 }, /* ! */
    { 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* " */
    { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A, 0x00 }, /* # */
    { 0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04, 0x00 }, /* $ */
    { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03, 0x00 }, /* % */
    { 0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D, 0x00 }, /* & */
    { 0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* ' */
    { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02, 0x00 }, /* ( */
    { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08, 0x00 }, /* ) */
    { 0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00, 0x00 }, /* * */
    { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00, 0x00 }, /* + */
    { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08, 0x00 }, /* , */
    { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00, 0x00 }, /* - */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x00 }, /* . */
    { 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00 }, /* / */
    { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E, 0x00 }, /* 0 */
    { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E, 0x00 }, /* 1 */
    { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F, 0x00 }, /* 2 */
    { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E, 0x00 }, /* 3 */
    { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02, 0x00 }, /* 4 */
    { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E, 0x00 }, /* 5 */
    { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E, 0x00 }, /* 6 */
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08, 0x00 }, /* 7 */
    { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E, 0x00 }, /* 8 */
    { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C, 0x00 }, /* 9 */
    { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00, 0x00 }, /* : */
    { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08, 0x00 }, /* ; */
    { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02, 0x00 }, /* < */
    { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00, 0x00 }, /* = */
    { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08, 0x00 }, /* > */
    { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04, 0x00 }, /* ? */
    { 0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E, 0x00 }, /* @ */
    { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11, 0x00 }, /* A */
    { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E, 0x00 }, /* B */
    { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E, 0x00 }, /* C */
    { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C, 0x00 }, /* D */
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F, 0x00 }, /* E */
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10, 0x00 }, /* F */
    { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F, 0x00 }, /* G */
    { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11, 0x00 }, /* H */
    { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E, 0x00 }, /* I */
    { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C, 0x00 }, /* J */
    { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11, 0x00 }, /* K */
    { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F, 0x00 }, /* L */
    { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11, 0x00 }, /* M */
    { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x00 }, /* N */
    { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E, 0x00 }, /* O */
    { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10, 0x00 }, /* P */
    { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D, 0x00 }, /* Q */
    { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11, 0x00 }, /* R */
    { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E, 0x00 }, /* S */
    { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00 }, /* T */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E, 0x00 }, /* U */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04, 0x00 }, /* V */
    { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A, 0x00 }, /* W */
    { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11, 0x00 }, /* X */
    { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x00 }, /* Y */
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F, 0x00 }, /* Z */
    { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E, 0x00 }, /* [ */
    { 0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00, 0x00 }, /* backslash */
    { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E, 0x00 }, /* ] */
    { 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* ^ */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x00 }, /* _ */
    { 0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* ` */
    { 0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F, 0x00 }, /* a */
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E, 0x00 }, /* b */
    { 0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E, 0x00 }, /* c */
    { 0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F, 0x00 }, /* d */
    { 0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E, 0x00 }, /* e */
    { 0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08, 0x00 }, /* f */
    { 0x00, 0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E }, /* g */
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11, 0x00 }, /* h */
    { 0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E, 0x00 }, /* i */
    { 0x02, 0x00, 0x06, 0x02, 0x02, 0x02, 0x12, 0x0C }, /* j */
    { 0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12, 0x00 }, /* k */
    { 0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E, 0x00 }, /* l */
    { 0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11, 0x00 }, /* m */
    { 0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11, 0x00 }, /* n */
    { 0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E, 0x00 }, /* o */
    { 0x00, 0x00, 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10 }, /* p */
    { 0x00, 0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x01 }, /* q */
    { 0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10, 0x00 }, /* r */
    { 0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E, 0x00 }, /* s */
    { 0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06, 0x00 }, /* t */
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D, 0x00 }, /* u */
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04, 0x00 }, /* v */
    { 0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A, 0x00 }, /* w */
    { 0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x00 }, /* x */
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x0F, 0x01, 0x0E }, /* y */
    { 0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F, 0x00 }, /* z */
    { 0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02, 0x00 }, /* { */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00 }, /* | */
    { 0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08, 0x00 }, /* } */
    { 0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00, 0x00 }, /* ~ */
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x00 }, /* block */
};

int pr_format(char *buf, int size, const char *fmt, ...) {
    va_list args;
    int n;
    if (size <= 0)
        return 0;
    va_start(args, fmt);
    n = vsnprintf(buf, (size_t)size, fmt, args);
    va_end(args);
    if (n < 0) {
        buf[0] = '\0';
        return 0;
    }
    return n >= size ? size - 1 : n;
}

int pr_text_width(const char *s) {
    int n = (int)strlen(s);
    return n > 0 ? n * PR_TEXT_ADVANCE - 1 : 0;
}

void pr_draw_clear(pr_draw *d) {
    d->count = 0;
    d->shadow = 1;
}

void pr_draw_rect(pr_draw *d, int x0, int y0, int x1, int y1, uint32_t rgba) {
    pr_draw_item *it;
    if (d->count >= PR_DRAW_MAX)
        return;
    it = &d->item[d->count++];
    it->text = 0;
    it->shadow = 0;
    it->x0 = (int16_t)x0;
    it->y0 = (int16_t)y0;
    it->x1 = (int16_t)x1;
    it->y1 = (int16_t)y1;
    it->rgba = rgba;
    it->s[0] = '\0';
}

void pr_draw_text(pr_draw *d, int x, int y, uint32_t rgba, const char *s) {
    pr_draw_item *it;
    if (d->count >= PR_DRAW_MAX || !s[0])
        return;
    it = &d->item[d->count++];
    it->text = 1;
    it->shadow = (uint8_t)(d->shadow != 0);
    it->x0 = (int16_t)x;
    it->y0 = (int16_t)y;
    it->x1 = (int16_t)(x + pr_text_width(s));
    it->y1 = (int16_t)(y + 8);
    it->rgba = rgba;
    snprintf(it->s, sizeof it->s, "%s", s);
}

/* The menu, as the practice ROM's menu.c has it. */
#define MENU_DEPTH 6
#define MENU_W 256
/* At most 14 rows: with the title row and the hint line the panel is 189 pixels high. A longer menu scrolls. */
#define MENU_ROWS 14
#define ROW_H 11
/* A held direction repeats after REPEAT_DELAY game frames, first on every second frame (REPEAT_SLOW repeats), then
 * on every frame. A held repeat stops at the first and the last row or value; a new press wraps. */
#define REPEAT_DELAY 6
#define REPEAT_SLOW 8
#define DIRECTIONS (PR_UP | PR_DOWN | PR_LEFT | PR_RIGHT)
/* Game frames that A must be held on a PR_HOLD row. */
#define HOLD_READS 10
#define MENU_BOTTOM 228

uint8_t pr_menu_open;
const pr_view *pr_menu_view;

static const pr_menu *root;
static pr_menu_hooks hooks;
static const uint8_t menuXs[3] = {12, 32, 52};
static const uint8_t menuYs[3] = {12, 28, 36};
static const uint8_t menuAlphas[6] = {0, 0x40, 0x80, 0xC0, 0xD8, 0xFF};

static const pr_menu *stack[MENU_DEPTH];
static uint8_t cursor[MENU_DEPTH];
static uint8_t scroll[MENU_DEPTH];
static int depth;
static uint8_t holdFrames;
static uint16_t holdDirs;
static uint16_t blockedDirs;
static uint8_t confirmReads;

void pr_menu_init(const pr_menu *r, const pr_menu_hooks *h) {
    root = r;
    hooks = *h;
    memset(stack, 0, sizeof stack);
    memset(cursor, 0, sizeof cursor);
    memset(scroll, 0, sizeof scroll);
    depth = 0;
    pr_menu_open = 0;
    pr_menu_view = NULL;
    holdFrames = 0;
    holdDirs = blockedDirs = 0;
    confirmReads = 0;
}

uint32_t pr_menu_panel_color(const pr_look *look, int bar) {
    int step = look->opacity >= 1 && look->opacity <= 6 ? look->opacity : 5;
    uint32_t a = menuAlphas[step - 1];
    if (bar) {
        a = a + 16 > 255 ? 255 : a + 16;
        return 0x3048A000u | a;
    }
    return 0x10183000u | a;
}

void pr_menu_show(void) {
    if (stack[0] == NULL) {
        stack[0] = root;
        depth = 0;
    }
    blockedDirs = DIRECTIONS;
    holdFrames = 0;
    confirmReads = 0;
    pr_menu_open = 1;
}

void pr_menu_set_view(const pr_view *v) { pr_menu_view = v; }

void pr_menu_close(void) { pr_menu_open = 0; }

static int menu_count(const pr_menu *menu) { return menu->repeat ? *menu->items[0].value : menu->count; }

static const pr_item *menu_row(const pr_menu *menu, int i) { return &menu->items[menu->repeat ? 0 : i]; }

static void fit_cursor(const pr_menu *menu) {
    int count = menu_count(menu);
    int last = count > MENU_ROWS ? count - MENU_ROWS : 0;
    if (cursor[depth] >= count)
        cursor[depth] = (uint8_t)(count > 0 ? count - 1 : 0);
    if (scroll[depth] > last)
        scroll[depth] = (uint8_t)last;
}

/* The first word of a name, for the groups of a CHOICE with arg 1. */
static int same_group(const char *a, const char *b) {
    while (*a != '\0' && *a != ' ' && *a == *b) {
        a++;
        b++;
    }
    return (*a == '\0' || *a == ' ') && (*b == '\0' || *b == ' ');
}

static int prev_value(const pr_item *item, int v) { return v == item->min ? item->max : v - 1; }

static int group_start(const pr_item *item, int v) {
    int k;
    for (k = item->min; k < item->max && same_group(item->names[prev_value(item, v)], item->names[v]); k++)
        v = prev_value(item, v);
    return v;
}

static int group_step(const pr_item *item, int v, int dir) {
    int i = v, k;
    if (dir > 0) {
        for (k = item->min; k <= item->max && same_group(item->names[i], item->names[v]); k++)
            i = i >= item->max ? item->min : i + 1;
        return i;
    }
    i = group_start(item, v);
    return i != v ? i : group_start(item, prev_value(item, v));
}

static void change(const pr_item *item, int step, int repeat, int group) {
    int v;
    uint8_t old;
    if (item->kind != PR_ITEM_TOGGLE && item->kind != PR_ITEM_CHOICE && item->kind != PR_ITEM_NUMBER)
        return;
    old = *item->value;
    if (item->kind == PR_ITEM_TOGGLE) {
        *item->value ^= 1;
    } else if (group && item->kind == PR_ITEM_CHOICE && item->arg == 1) {
        *item->value = (uint8_t)group_step(item, *item->value, step);
    } else {
        v = *item->value + step;
        if (v > item->max)
            v = item->kind == PR_ITEM_CHOICE && !repeat ? item->min : item->max;
        else if (v < item->min)
            v = item->kind == PR_ITEM_CHOICE && !repeat ? item->max : item->min;
        *item->value = (uint8_t)v;
    }
    /* A row with an action is told when its value changed: a toggle too. */
    if (item->action != NULL && *item->value != old)
        item->action(item->arg);
}

static uint16_t repeat_dirs(uint16_t pressed, uint16_t held, int *repeat) {
    uint16_t dirs = held & DIRECTIONS;
    *repeat = 0;
    blockedDirs &= held;
    dirs &= (uint16_t)~blockedDirs;
    pressed &= (uint16_t)~blockedDirs;
    if (dirs != holdDirs) {
        holdDirs = dirs;
        holdFrames = 0;
        return pressed & DIRECTIONS;
    }
    if (dirs == 0) {
        holdFrames = 0;
        return 0;
    }
    if (holdFrames < 255)
        holdFrames++;
    if (pressed & DIRECTIONS)
        return pressed & DIRECTIONS;
    if (holdFrames > REPEAT_DELAY &&
        (holdFrames > REPEAT_DELAY + 2 * REPEAT_SLOW || (holdFrames - REPEAT_DELAY) % 2 == 0)) {
        *repeat = 1;
        return dirs;
    }
    return 0;
}

void pr_menu_input(uint16_t pressed, uint16_t held) {
    const pr_menu *menu;
    const pr_item *item;
    int move = 0, count, repeat;
    uint16_t dirs;
    if (!pr_menu_open || stack[depth] == NULL)
        return;
    menu = stack[depth];
    dirs = repeat_dirs(pressed, held, &repeat);
    pressed = (uint16_t)((pressed & ~DIRECTIONS) | dirs);
    if (pr_menu_view != NULL) {
        if (!pr_menu_view->input(pressed, (uint16_t)(held & ~blockedDirs)))
            pr_menu_view = NULL;
        return;
    }
    fit_cursor(menu);
    count = menu_count(menu);
    item = menu_row(menu, cursor[depth]);
    if (item->kind == PR_ITEM_ACTION && item->min == PR_HOLD && (held & PR_A) && confirmReads > 0) {
        if (++confirmReads >= HOLD_READS) {
            confirmReads = 0;
            item->action(item->arg);
        }
        return;
    }
    if (!(held & PR_A))
        confirmReads = 0;
    if (pressed & PR_UP)
        move = -1;
    if (pressed & PR_DOWN)
        move = 1;
    if (move != 0) {
        if (count == 0)
            return;
        confirmReads = 0;
        if (repeat && (cursor[depth] + move < 0 || cursor[depth] + move >= count))
            return;
        cursor[depth] = (uint8_t)((cursor[depth] + count + move) % count);
        if (cursor[depth] < scroll[depth])
            scroll[depth] = cursor[depth];
        if (cursor[depth] >= scroll[depth] + MENU_ROWS)
            scroll[depth] = (uint8_t)(cursor[depth] - MENU_ROWS + 1);
        return;
    }
    if (pressed & (PR_LEFT | PR_RIGHT)) {
        int step = (held & PR_Z) && item->kind == PR_ITEM_NUMBER ? 10 : 1;
        if (item->kind == PR_ITEM_ACTION && item->info != NULL && item->min != PR_HOLD && !repeat) {
            /* A row that shows its own state (on, off, shown, hidden) switches with left and right too. */
            item->action(item->arg);
            return;
        }
        change(item, (pressed & PR_LEFT) ? -step : step, repeat, (held & PR_Z) != 0);
        return;
    }
    if ((pressed & PR_A) && item->kind == PR_ITEM_ACTION && item->min == PR_HOLD) {
        confirmReads = 1;
        return;
    }
    if (pressed & PR_A) {
        switch (item->kind) {
        case PR_ITEM_SUBMENU:
            if (depth + 1 < MENU_DEPTH) {
                depth++;
                stack[depth] = item->submenu;
                cursor[depth] = 0;
                scroll[depth] = 0;
            }
            break;
        case PR_ITEM_ACTION:
        case PR_ITEM_QUICK:
            if (item->action != NULL)
                item->action(item->arg);
            break;
        case PR_ITEM_BIND:
            if (hooks.capture)
                hooks.capture(item->arg);
            break;
        case PR_ITEM_VIEW:
            if (hooks.message)
                hooks.message("");
            pr_menu_view = item->view;
            /* A direction held since the list doesn't run on in the page. */
            blockedDirs = DIRECTIONS;
            if (pr_menu_view->open != NULL)
                pr_menu_view->open();
            break;
        case PR_ITEM_INFO:
            break;
        default:
            change(item, 1, 0, 0);
            break;
        }
        return;
    }
    if ((pressed & PR_L) && item->kind == PR_ITEM_BIND) {
        if (hooks.clear)
            hooks.clear(item->arg);
        return;
    }
    if (pressed & PR_B) {
        if (depth > 0)
            depth--;
        else
            pr_menu_close();
    }
}

static void value_text(const pr_item *item, int arg, char *buf, int size) {
    buf[0] = '\0';
    switch (item->kind) {
    case PR_ITEM_SUBMENU:
        pr_format(buf, size, ">");
        break;
    case PR_ITEM_VIEW:
        if (item->info != NULL)
            item->info(buf, size, arg);
        else
            pr_format(buf, size, ">");
        break;
    case PR_ITEM_TOGGLE:
        pr_format(buf, size, "%s", *item->value ? "on" : "off");
        break;
    case PR_ITEM_CHOICE:
        pr_format(buf, size, "%s", item->names[*item->value]);
        break;
    case PR_ITEM_NUMBER:
        pr_format(buf, size, "%d", *item->value);
        break;
    case PR_ITEM_INFO:
    case PR_ITEM_ACTION:
        if (item->info != NULL)
            item->info(buf, size, arg);
        break;
    case PR_ITEM_QUICK:
    case PR_ITEM_BIND:
        if (hooks.text)
            hooks.text(item->arg, buf, size);
        break;
    default:
        break;
    }
}

static void button_name(char *buf, int size, int button, const char *name) {
    const char *own = hooks.button ? hooks.button(button) : NULL;
    pr_format(buf, size, "%s", own != NULL && own[0] != '\0' ? own : name);
}

/* The line names the buttons as the player's device has them: A and B are rows of the Controls window. */
static const char *key_help(const pr_item *item, int count) {
    static char line[96];
    char a[24], b[24], l[24];
    const char *more = "";
    button_name(a, sizeof a, PR_A, "A");
    button_name(b, sizeof b, PR_B, "B");
    button_name(l, sizeof l, PR_L, "L");
    if (count == 0 || item->kind == PR_ITEM_INFO) {
        pr_format(line, sizeof line, "%s back", b);
        return line;
    }
    if (item->kind == PR_ITEM_BIND) {
        pr_format(line, sizeof line, "%s new binding  %s clear  %s back", a, l, b);
        return line;
    }
    if (item->kind == PR_ITEM_TOGGLE || item->kind == PR_ITEM_CHOICE || item->kind == PR_ITEM_NUMBER ||
        (item->kind == PR_ITEM_ACTION && item->info != NULL && item->min != PR_HOLD))
        more = "  </> change";
    pr_format(line, sizeof line, "%s choose  %s back%s", a, b, more);
    return line;
}

/* Splits TEXT at the last space that keeps the first part within WIDTH pixels. */
static const char *wrap(const char *text, int width, char *line, int size) {
    int n = 0, cut = -1;
    line[0] = '\0';
    while (text[n] != '\0' && n < size - 1) {
        line[n] = text[n];
        line[n + 1] = '\0';
        if (pr_text_width(line) > width)
            break;
        if (text[n] == ' ')
            cut = n;
        n++;
    }
    if (text[n] == '\0')
        return NULL;
    if (cut < 0)
        cut = n;
    line[cut] = '\0';
    return text[cut] == ' ' ? text + cut + 1 : text + cut;
}

void pr_menu_draw(pr_draw *d, const pr_look *look) {
    const pr_menu *menu = stack[depth];
    const pr_item *sel;
    int count, rows, first, h, r;
    int across = look->across >= 1 && look->across <= 3 ? look->across : 2;
    int down = look->down >= 1 && look->down <= 3 ? look->down : 2;
    int mx = menuXs[across - 1], my = menuYs[down - 1];
    char value[48], number[8], line[48];
    const char *help, *rest;
    uint32_t helpColor;
    if (pr_menu_view != NULL) {
        pr_menu_view->draw(d);
        return;
    }
    if (menu == NULL)
        return;
    fit_cursor(menu);
    count = menu_count(menu);
    sel = menu_row(menu, cursor[depth]);
    help = sel->hint != NULL ? sel->hint : key_help(sel, count);
    helpColor = sel->hint != NULL ? 0xFF9060FFu : 0x8090A8FFu;
    rest = wrap(help, MENU_W - 16, line, sizeof line);
    rows = menu->compact ? 1 : count < MENU_ROWS ? count : MENU_ROWS;
    first = menu->compact ? cursor[depth] : scroll[depth];
    h = (rows + 3 + (rest != NULL)) * ROW_H + 2;
    if (my + h > MENU_BOTTOM)
        my = MENU_BOTTOM - h;
    pr_draw_rect(d, mx, my, mx + MENU_W, my + h, pr_menu_panel_color(look, 0));
    pr_draw_rect(d, mx, my, mx + MENU_W, my + ROW_H + 4, pr_menu_panel_color(look, 1));
    pr_draw_text(d, mx + 6, my + 3, 0xFFE070FFu, menu->title);
    for (r = 0; r < rows && count > 0; r++) {
        int i = first + r;
        const pr_item *item = menu_row(menu, i);
        const char *label = item->label;
        int y = my + (r + 1) * ROW_H + 8;
        int selected = i == cursor[depth];
        uint32_t color = selected ? 0xFFFFFFFFu : 0xB0B8C8FFu;
        if (selected) {
            pr_draw_rect(d, mx + 2, y - 2, mx + MENU_W - 2, y + ROW_H - 2, 0x5070D0B0u);
            if (confirmReads > 0)
                pr_draw_rect(d, mx + 2, y - 2, mx + 2 + (MENU_W - 4) * confirmReads / HOLD_READS, y + ROW_H - 2,
                             0xFF9060B0u);
        }
        if (menu->repeat) {
            pr_format(number, sizeof number, "%d", i + 1);
            label = number;
        }
        pr_draw_text(d, mx + 8, y, color, label);
        value_text(item, menu->repeat ? i : item->arg, value, sizeof value);
        if (value[0] != '\0')
            pr_draw_text(d, mx + MENU_W - 8 - pr_text_width(value), y, selected ? 0xFFE070FFu : 0xC0A860FFu, value);
    }
    if (count > MENU_ROWS || (menu->compact && count > 1)) {
        pr_format(value, sizeof value, "%d/%d", cursor[depth] + 1, count);
        pr_draw_text(d, mx + MENU_W - 8 - pr_text_width(value), my + 3, 0xB0B8C8FFu, value);
    }
    pr_draw_text(d, mx + 8, my + h - ROW_H * (rest != NULL ? 2 : 1), helpColor, line);
    if (rest != NULL)
        pr_draw_text(d, mx + 8, my + h - ROW_H, helpColor, rest);
}

const char *pr_menu_title(void) { return stack[depth] ? stack[depth]->title : ""; }

const char *pr_menu_row(void) {
    const pr_menu *menu = stack[depth];
    if (!menu || menu_count(menu) == 0)
        return "";
    fit_cursor(menu);
    return menu->repeat ? "" : menu_row(menu, cursor[depth])->label;
}

/* The selected row's hint, or "" when it has none. */
const char *pr_menu_hint(void) {
    const pr_menu *menu = stack[depth];
    if (!menu || menu_count(menu) == 0 || menu->repeat)
        return "";
    fit_cursor(menu);
    return menu_row(menu, cursor[depth])->hint ? menu_row(menu, cursor[depth])->hint : "";
}

int pr_menu_depth(void) { return depth; }

int pr_menu_holding(void) { return confirmReads > 0; }
