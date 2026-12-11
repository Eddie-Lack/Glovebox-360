/* g64coopdx: the basketball arena's drawing (g64arena.h).

   The match runs in every simulated step, and the game draws in every step too (src/port/frame.c). The state hash
   covers the game's whole memory, its display list included. Machines may draw the arena differently. The arena's
   lists are therefore built only in a view draw (g64ViewDraw), whose writes to the game's memory are thrown away
   after it.

   The lists live in g64Arena, a block in port_win (gen/ram.S) after the game's memory. The renderer reads it, but
   the hash and the savestates do not hold it. The game's display list gets exactly one word that points into it:
   - in a view draw, a call to the list built just now, in one of two buffers in turn;
   - in any other step, a call to a list that only ends (the idle list), at the same address on every machine.
   The renderer may draw the latest view's list again until the next view (frame interpolation), so a view never
   builds into the buffer that the view before it used.

   Everything that changes here is in g64Arena: the textures, the boards' texts, the crowd's cheer and the counters.
   The game's own variables go back with a savestate after each view. Nothing here writes to the game's memory
   except the one word in the display list.

   The arena (world units, floor at y 0, the court x -320..320 and z 1130..1470, the side camera at z 1690):
   - the far stands: 6 rows along the far side, x -780..780, with 7 aisles; the billboards on top of the last row;
   - an end stand behind each baseline, from |x| 430 out;
   - the apron round the court, the courtside LED boards, the scorer's table and the two benches;
   - the crowd: sprites that face the camera, one quad each, drawn with an atlas made in code (make_atlas). Three in
     four are little Glovers as the game shows him: upside down, with the cuff on top, two eyes, two arms and two
     legs. The cuff is in the team's color or a neutral one. The others are balls (3 in 20) and frogs (1 in 10). The
     benches' players are Glovers tinted in the team's color. A seat's hash picks all of it. Texels with alpha 0 are
     cut out (G_RM_AA_ZB_TEX_EDGE).
   The vertices are in world units, with no matrix: a matrix in a list whose address changes from view to view
   would not pair with the frame before it in frame interpolation (gfx_interp.c). */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "display.h"
#include "port_win.h"
#include "g64hoops.h"
#include "g64arena.h"
#include "g64hoopshud.h"

extern u8 UseTextureMode;

s32 g64ViewDraw;

#define ARENA_GFX 12288
#define ARENA_VTX 30720
#define ARENA_MAGIC 0x41524E42u
/* Room kept at a list's end for the state's restore and the end. */
#define GFX_TAIL 24

/* The textures, RGBA 5551. A billboard is 192 by 48; an LED strip that scrolls is 512 by 16; the event text is 256
   by 16; the scorer's table's score is 192 by 16. */
#define SPONSORS 9
#define BOARD_W 192
#define BOARD_H 48
#define STRIPS 3
#define STRIP_W 512
#define LED_H 16
#define EVENT_W 256
#define SCORE_W 192

/* The atlas: cells of 20 by 28 texels. Rows 0 to 3 are Glovers in 4 poses, one column per cuff color. Row 4 holds a
   frog sitting, a frog hopping, a red and yellow ball and a gray ball that the vertex color tints. */
#define CELL_W 20
#define CELL_H 28
#define CUFFS 7
#define POSES 4
#define ATLAS_W (CELL_W * CUFFS)
#define ATLAS_H (CELL_H * (POSES + 1))

typedef struct G64Arena {
    Gfx list[2][ARENA_GFX];
    Vtx vtx[2][ARENA_VTX];
    Gfx idle[2];
    u16 board[SPONSORS][BOARD_H * BOARD_W];
    u16 strip[STRIPS][LED_H * STRIP_W];
    u16 event[LED_H * EVENT_W];
    u16 score[LED_H * SCORE_W];
    u16 crowd[ATLAS_H * ATLAS_W]; /* the crowd's sprites */
    char eventShown[16], scoreShown[24];
    s32 cheerKind, cheerTeam, cheerFrame; /* the last event that the crowd cheers */
    s32 cheerStart[2];                    /* the frame each side's cheer began, or -1 */
    u32 magic;
    s32 parity, show, views, steps;
    s32 hud, hudViews; /* this machine's scorebug style (g64hoopshud.h), and the views that drew it */
    f32 wide;          /* how much wider than 4:3 this machine's window draws the view */
} G64Arena;

extern G64Arena g64Arena;
typedef char G64ArenaFits[sizeof(G64Arena) <= PORT_WIN_SIZE_g64Arena ? 1 : -1];

/* ---- Colors */

static u32 shade(u32 c, s32 pct) {
    u32 r = ((c >> 16) & 255) * (u32)pct / 100, g = ((c >> 8) & 255) * (u32)pct / 100, b = (c & 255) * (u32)pct / 100;
    return ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
}

/* RGBA 5551 in the host's byte order, as the renderer reads a 16-bit texel (gfx_tex.c). */
static u16 texel(u32 rgb) {
    return (u16)((((rgb >> 19) & 31) << 11) | (((rgb >> 11) & 31) << 6) | (((rgb >> 3) & 31) << 1) | 1);
}

/* ---- A 5 by 7 font of our own: one byte per row, bit 4 the leftmost pixel. */
static const char fontChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!-.' *";
static const u8 font[][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}, {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x04, 0x0E, 0x1F, 0x0E, 0x04, 0x00},
};

static s32 glyph(char c) {
    s32 i;
    for (i = 0; fontChars[i]; i++)
        if (fontChars[i] == c)
            return i;
    return 40; /* a space */
}

/* A texture w by h to draw in. */
typedef struct {
    u16 *t;
    s32 w, h;
} Tex;

static void pixel(const Tex *t, s32 x, s32 y, u32 rgb) {
    if (x >= 0 && x < t->w && y >= 0 && y < t->h)
        t->t[y * t->w + x] = texel(rgb);
}

static void rect(const Tex *t, s32 x0, s32 y0, s32 x1, s32 y1, u32 rgb) {
    s32 x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            pixel(t, x, y, rgb);
}

/* Text at (x, y), each font pixel s by s texels. At 3 times and more the strokes are one texel wider. Returns the x
   after it. */
static s32 text(const Tex *t, s32 x, s32 y, s32 s, const char *str, u32 rgb) {
    for (; *str; str++, x += 6 * s) {
        s32 g = glyph(*str), r, c;
        for (r = 0; r < 7; r++)
            for (c = 0; c < 5; c++)
                if (font[g][r] & (0x10 >> c))
                    rect(t, x + c * s, y + r * s, x + c * s + s + (s >= 3), y + r * s + s, rgb);
    }
    return x;
}

static s32 text_w(const char *s, s32 scale) {
    s32 n = 0;
    while (s[n])
        n++;
    return n ? n * 6 * scale - scale : 0;
}

/* Text with a dark edge round it. */
static void text_edged(const Tex *t, s32 x, s32 y, s32 s, const char *str, u32 rgb, u32 edge) {
    s32 dx, dy;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++)
            if (dx || dy)
                text(t, x + dx, y + dy, s, str, edge);
    text(t, x + 1, y + 2, s, str, edge);
    text(t, x, y, s, str, rgb);
}

static s32 inside_circle(s32 x, s32 y, s32 cx, s32 cy, s32 r) {
    return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}

/* 1 when (px, py) is inside the 5-pointed star at (cx, cy) with the outer radius r. The points are a fixed table in
   units of r / 100: no sine at run time. */
static s32 inside_star(s32 px, s32 py, s32 cx, s32 cy, s32 r) {
    static const s32 pt[10][2] = {{0, -100}, {22, -31}, {95, -31}, {36, 12}, {59, 81},
                                  {0, 38},   {-59, 81}, {-36, 12}, {-95, -31}, {-22, -31}};
    s32 i, j, in = 0;
    s32 x = (px - cx) * 100, y = (py - cy) * 100;
    for (i = 0, j = 9; i < 10; j = i++) {
        s32 xi = pt[i][0] * r, yi = pt[i][1] * r, xj = pt[j][0] * r, yj = pt[j][1] * r;
        if ((yi > y) != (yj > y) && x < (s32)((s64)(xj - xi) * (y - yi) / (yj - yi)) + xi)
            in = !in;
    }
    return in;
}

/* ---- The sponsors: invented names on Glover's world. Each was searched for on the web as a brand: none was
   found. */
enum { ICON_STAR, ICON_BALL, ICON_COIN, ICON_GEM, ICON_DOTS };
static const struct {
    const char *top, *bottom;
    u32 bg, fg, accent;
    s32 icon;
} sponsor[SPONSORS] = {
    {"GARIB", "COLA", 0xC8201E, 0xFFFFFF, 0xFFD040, ICON_STAR},
    {"FROG", "FRIES", 0x1E8C32, 0xFFF080, 0xF0C020, ICON_DOTS},
    {"WAND", "BANK", 0x1C3A96, 0xFFFFFF, 0x80C8FF, ICON_COIN},
    {"MITT", "MINTS", 0x18A0A0, 0xFFFFFF, 0xC0FFF0, ICON_STAR},
    {"GARIB", "JUICE", 0xF0C020, 0xC01818, 0xFFFFFF, ICON_GEM},
    {"KNUCKLE", "NUTS", 0x8A4A1C, 0xFFE0A0, 0xF0A040, ICON_DOTS},
    {"PALM", "PUFFS", 0xE060A0, 0xFFFFFF, 0xFFE040, ICON_BALL},
    {"SPACE", "SPUDS", 0x281C60, 0xFFE040, 0xB080FF, ICON_GEM},
    {"FIST", "FIZZ", 0xF06018, 0xFFFFFF, 0xFFF080, ICON_BALL},
};

static void icon(const Tex *t, s32 kind, s32 cx, s32 cy, u32 accent) {
    s32 x, y;
    for (y = cy - 20; y <= cy + 20; y++)
        for (x = cx - 20; x <= cx + 20; x++) {
            if (!inside_circle(x, y, cx, cy, 19))
                continue;
            if (!inside_circle(x, y, cx, cy, 17)) {
                pixel(t, x, y, 0xFFFFFF);
                continue;
            }
            switch (kind) {
                case ICON_STAR:
                    pixel(t, x, y, inside_star(x, y, cx, cy + 1, 15) ? accent : 0x202020);
                    break;
                case ICON_BALL: {
                    /* A ball with its seams: a cross and two curves. */
                    s32 dx = x - cx, dy = y - cy, seam = dx == 0 || dy == 0;
                    s32 c1 = (dx + 22) * (dx + 22) + dy * dy, c2 = (dx - 22) * (dx - 22) + dy * dy;
                    if ((c1 >= 15 * 15 && c1 <= 16 * 16 + 8) || (c2 >= 15 * 15 && c2 <= 16 * 16 + 8))
                        seam = 1;
                    pixel(t, x, y, seam ? 0x201008 : 0xF07020);
                    break;
                }
                case ICON_COIN:
                    pixel(t, x, y, inside_circle(x, y, cx, cy, 13) ? (inside_circle(x, y, cx, cy, 9) ? accent : 0xF0C020)
                                                                    : 0x202020);
                    break;
                case ICON_GEM: {
                    s32 d = (x > cx ? x - cx : cx - x) + (y > cy ? y - cy : cy - y);
                    pixel(t, x, y, d <= 14 ? (x < cx ? accent : shade(accent, 70)) : 0x202020);
                    break;
                }
                default:
                    pixel(t, x, y, ((x / 6 + y / 6) & 1) ? accent : 0x202020);
                    break;
            }
        }
}

static void make_board(G64Arena *a, s32 i) {
    Tex t;
    s32 x, y, s = 3, w1, w2, x0 = 48, room = BOARD_W - 50;
    t.t = a->board[i];
    t.w = BOARD_W;
    t.h = BOARD_H;
    /* The background with slanted stripes, and an edge in the accent color at the top and the bottom. */
    for (y = 0; y < BOARD_H; y++)
        for (x = 0; x < BOARD_W; x++)
            pixel(&t, x, y, ((x + y) / 10) & 1 ? sponsor[i].bg : shade(sponsor[i].bg, 112));
    rect(&t, 0, 0, BOARD_W, 2, sponsor[i].accent);
    rect(&t, 0, BOARD_H - 2, BOARD_W, BOARD_H, sponsor[i].accent);
    icon(&t, sponsor[i].icon, 24, 24, sponsor[i].accent);
    w1 = text_w(sponsor[i].top, s);
    w2 = text_w(sponsor[i].bottom, s);
    if (w1 > room || w2 > room)
        s = 2;
    w1 = text_w(sponsor[i].top, s);
    w2 = text_w(sponsor[i].bottom, s);
    if (sponsor[i].bottom[0]) {
        text_edged(&t, x0 + (room - w1) / 2, 3, s, sponsor[i].top, sponsor[i].fg, 0x101010);
        text_edged(&t, x0 + (room - w2) / 2, 25, s, sponsor[i].bottom, sponsor[i].fg, 0x101010);
    } else {
        text_edged(&t, x0 + (room - w1) / 2, 14, s, sponsor[i].top, sponsor[i].fg, 0x101010);
    }
}

/* An LED texture: a dark board with a grid of unlit dots. */
static void led_clear(const Tex *t) {
    s32 x, y;
    for (y = 0; y < t->h; y++)
        for (x = 0; x < t->w; x++)
            pixel(t, x, y, (x & 1) || (y & 1) ? 0x080808 : 0x1C1C20);
}

/* The scrolling strips: the sponsors' names in their colors, at twice the font's size. */
static void make_strip(G64Arena *a, s32 k) {
    Tex t;
    s32 i, x, used = 0, gap;
    t.t = a->strip[k];
    t.w = STRIP_W;
    t.h = LED_H;
    led_clear(&t);
    /* Three names and three stars, spaced evenly: the strip wraps round without a seam. */
    for (i = k * 3; i < k * 3 + 3; i++)
        used += text_w(sponsor[i].top, 2) + (sponsor[i].bottom[0] ? 12 + text_w(sponsor[i].bottom, 2) : 0) + 10;
    gap = (STRIP_W - used) / 6;
    x = gap;
    for (i = k * 3; i < k * 3 + 3; i++) {
        u32 c = shade(sponsor[i].bg == 0x281C60 ? 0xB080FF : sponsor[i].bg, 130);
        x = text(&t, x, 1, 2, sponsor[i].top, c);
        if (sponsor[i].bottom[0])
            x = text(&t, x + 10, 1, 2, sponsor[i].bottom, c);
        x = text(&t, x - 2 + gap, 1, 2, "*", 0xFFD040) - 2 + gap;
    }
}

static s32 same(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static void copy(char *to, const char *from, s32 size) {
    s32 i;
    for (i = 0; i < size - 1 && from[i]; i++)
        to[i] = from[i];
    to[i] = 0;
}

/* The event text on the LED boards: written again only when it changes. The renderer sees new texels by itself
   (gfx_tex.c). */
static void set_event(G64Arena *a, const char *s) {
    Tex t;
    if (same(a->eventShown, s))
        return;
    copy(a->eventShown, s, sizeof a->eventShown);
    t.t = a->event;
    t.w = EVENT_W;
    t.h = LED_H;
    led_clear(&t);
    text(&t, (EVENT_W - text_w(s, 2)) / 2, 1, 2, s, 0xFFD040);
}

static s32 put_num(char *p, s32 n) {
    char d[12];
    s32 k = 0, i;
    if (n < 0)
        n = 0;
    do {
        d[k++] = (char)('0' + n % 10);
        n /= 10;
    } while (n && k < 11);
    for (i = 0; i < k; i++)
        p[i] = d[k - 1 - i];
    p[k] = 0;
    return k;
}

/* The scorer's table's face: RED and BLUE with their scores. */
static void set_score(G64Arena *a, s32 red, s32 blue) {
    char key[24], r[12], b[12];
    s32 n, x;
    Tex t;
    put_num(r, red);
    put_num(b, blue);
    n = put_num(key, red);
    key[n] = ':';
    put_num(key + n + 1, blue);
    if (same(a->scoreShown, key))
        return;
    copy(a->scoreShown, key, sizeof a->scoreShown);
    t.t = a->score;
    t.w = SCORE_W;
    t.h = LED_H;
    led_clear(&t);
    x = (SCORE_W - (text_w("RED", 2) + text_w(r, 2) + text_w("BLUE", 2) + text_w(b, 2) + 12 * 3 + 12)) / 2;
    x = text(&t, x, 1, 2, "RED", 0xFF4040);
    x = text(&t, x + 6, 1, 2, r, 0xFFD040);
    x = text(&t, x + 18, 1, 2, "BLUE", 0x5088FF);
    text(&t, x + 6, 1, 2, b, 0xFFD040);
}

/* ---- The crowd's sprites, drawn here in code: little Glovers, frogs and balls */

enum { POSE_IDLE, POSE_UP, POSE_ONE, POSE_JUMP };
enum { CELL_FROG = 0, CELL_HOP, CELL_RUBBER, CELL_GRAY };
/* Red, blue, then the neutral cuffs: gray, black, yellow, green, purple. */
static const u32 cuffColor[CUFFS] = {0xE03030, 0x3468E8, 0x8890A8, 0x2E2E38, 0xF0C030, 0x40A050, 0x8050C0};

/* What a texel of a cell shows, before the outline. */
enum { L_NONE, L_BODY, L_SHADE, L_CUFF, L_CUFF_TOP, L_HOLE, L_EYE, L_FROG, L_FROG_DARK, L_BELLY, L_WHITE, L_BALL };

typedef struct {
    u8 l[CELL_H][CELL_W];
} Cell;

static void clear_cell(Cell *c) {
    s32 x, y;
    for (y = 0; y < CELL_H; y++)
        for (x = 0; x < CELL_W; x++)
            c->l[y][x] = L_NONE;
}

static s32 in_ellipse(s32 x, s32 y, f32 cx, f32 cy, f32 rx, f32 ry) {
    f32 dx = ((f32)x + 0.5f - cx) / rx, dy = ((f32)y + 0.5f - cy) / ry;
    return dx * dx + dy * dy <= 1.0f;
}

/* 1 when the texel's center is within r of the segment from (ax, ay) to (bx, by). */
static s32 in_capsule(s32 x, s32 y, f32 ax, f32 ay, f32 bx, f32 by, f32 r) {
    f32 px = (f32)x + 0.5f - ax, py = (f32)y + 0.5f - ay, dx = bx - ax, dy = by - ay;
    f32 t = (px * dx + py * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    px -= t * dx;
    py -= t * dy;
    return px * px + py * py <= r * r;
}

static void fill_ellipse(Cell *c, f32 cx, f32 cy, f32 rx, f32 ry, u8 l) {
    s32 x, y;
    for (y = 0; y < CELL_H; y++)
        for (x = 0; x < CELL_W; x++)
            if (in_ellipse(x, y, cx, cy, rx, ry))
                c->l[y][x] = l;
}

static void fill_capsule(Cell *c, f32 ax, f32 ay, f32 bx, f32 by, f32 r, u8 l) {
    s32 x, y;
    for (y = 0; y < CELL_H; y++)
        for (x = 0; x < CELL_W; x++)
            if (in_capsule(x, y, ax, ay, bx, by, r))
                c->l[y][x] = l;
}

/* A little Glover as the game shows him: upside down, the cuff on top as a short tube with its opening, two eyes on
   the back of the hand, two arms and two legs. */
static void draw_glover(Cell *c, s32 pose) {
    s32 x, y, jump = pose == POSE_JUMP;
    f32 legX = jump ? 2.6f : 0.4f, legY = jump ? 23.4f : 24.6f;
    fill_capsule(c, 7.6f, 19.0f, 7.4f - legX, legY, 2.0f, L_BODY);
    fill_capsule(c, 12.4f, 19.0f, 12.6f + legX, legY, 2.0f, L_BODY);
    /* The arms: down at the sides, or up. */
    if (pose == POSE_IDLE)
        fill_capsule(c, 5.4f, 12.5f, 3.0f, 17.4f, 1.55f, L_BODY);
    else
        fill_capsule(c, 5.4f, 12.0f, 2.6f, 5.0f, 1.55f, L_BODY);
    if (pose == POSE_IDLE || pose == POSE_ONE)
        fill_capsule(c, 14.6f, 12.5f, 17.0f, 17.4f, 1.55f, L_BODY);
    else
        fill_capsule(c, 14.6f, 12.0f, 17.4f, 5.0f, 1.55f, L_BODY);
    fill_ellipse(c, 10.0f, 14.6f, 5.4f, 6.0f, L_BODY);
    /* A darker rim on the right and at the bottom gives the body some roundness. */
    for (y = 8; y < 22; y++)
        for (x = 3; x < 17; x++)
            if (c->l[y][x] == L_BODY && in_ellipse(x, y, 10.0f, 14.6f, 5.4f, 6.0f) &&
                !in_ellipse(x, y, 9.2f, 13.9f, 5.0f, 5.8f))
                c->l[y][x] = L_SHADE;
    /* The cuff: a tube as wide as the body in the cuff's color, a light rim, and the dark opening on top. */
    fill_ellipse(c, 10.0f, 7.0f, 5.3f, 3.6f, L_CUFF);
    fill_ellipse(c, 10.0f, 4.6f, 5.0f, 1.6f, L_CUFF_TOP);
    fill_ellipse(c, 10.0f, 4.6f, 3.8f, 1.2f, L_HOLE);
    /* The eyes. */
    fill_ellipse(c, 8.0f, 13.6f, 1.25f, 2.1f, L_EYE);
    fill_ellipse(c, 12.0f, 13.6f, 1.25f, 2.1f, L_EYE);
}

/* A green frog with big eyes on top. Hopping, it is higher and its legs hang down. */
static void draw_frog(Cell *c, s32 hop) {
    f32 up = hop ? 4.0f : 0.0f;
    if (hop) {
        fill_capsule(c, 6.0f, 21.0f - up, 4.6f, 25.2f, 1.5f, L_FROG_DARK);
        fill_capsule(c, 14.0f, 21.0f - up, 15.4f, 25.2f, 1.5f, L_FROG_DARK);
    } else {
        fill_ellipse(c, 4.4f, 23.6f, 2.6f, 2.0f, L_FROG_DARK);
        fill_ellipse(c, 15.6f, 23.6f, 2.6f, 2.0f, L_FROG_DARK);
    }
    fill_ellipse(c, 10.0f, 20.6f - up, 7.0f, 5.0f, L_FROG);
    fill_ellipse(c, 10.0f, 22.4f - up, 4.2f, 2.6f, L_BELLY);
    fill_ellipse(c, 6.6f, 15.4f - up, 2.6f, 2.6f, L_FROG);
    fill_ellipse(c, 13.4f, 15.4f - up, 2.6f, 2.6f, L_FROG);
    fill_ellipse(c, 6.6f, 15.2f - up, 1.7f, 1.7f, L_WHITE);
    fill_ellipse(c, 13.4f, 15.2f - up, 1.7f, 1.7f, L_WHITE);
    fill_ellipse(c, 6.9f, 15.4f - up, 0.9f, 1.0f, L_EYE);
    fill_ellipse(c, 13.1f, 15.4f - up, 0.9f, 1.0f, L_EYE);
    fill_capsule(c, 7.0f, 19.4f - up, 13.0f, 19.4f - up, 0.45f, L_FROG_DARK);
}

/* A ball: a disc. Its colors come from ball_color. */
static void draw_ball(Cell *c) {
    s32 x, y;
    for (y = 0; y < CELL_H; y++)
        for (x = 0; x < CELL_W; x++)
            if (in_ellipse(x, y, 10.0f, 19.0f, 7.2f, 7.2f))
                c->l[y][x] = L_BALL;
}

/* The color of a ball's texel at (x, y): shading from the top left, a light spot, and for the rubber ball a yellow
   band. */
static u32 ball_color(s32 x, s32 y, s32 rubber) {
    f32 dx = ((f32)x + 0.5f - 10.0f) / 7.2f, dy = ((f32)y + 0.5f - 19.0f) / 7.2f;
    f32 lit = 1.0f - 0.45f * ((dx + dy) * 0.5f + 0.5f);
    u32 base;
    if (in_ellipse(x, y, 7.4f, 16.2f, 1.8f, 1.5f))
        return 0xFFFFFF;
    if (rubber)
        base = (dy > -0.25f && dy < 0.25f) ? 0xFFD030 : (dy < 0 ? 0xF03020 : 0xE85010);
    else
        base = 0xE8E8EC;
    return shade(base, (s32)(lit * 100.0f));
}

/* Writes one cell at column cx, row cy of the atlas. Texels left clear keep the outline's color: a filtered edge
   then fades to the outline's color. The cells touch, so the texels on a cell's border are always clear: a filter at
   a sprite's edge then reads no color from the next cell. */
static void put_cell(u16 *atlas, const Cell *c, s32 cx, s32 cy, u32 cuff, s32 kind) {
    static const s32 nx[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, ny[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    const u32 line = 0x24242C;
    s32 x, y, k;
    for (y = 0; y < CELL_H; y++)
        for (x = 0; x < CELL_W; x++) {
            u16 *t = &atlas[(cy * CELL_H + y) * ATLAS_W + cx * CELL_W + x];
            u32 rgb = 0;
            switch (c->l[y][x]) {
                case L_NONE: {
                    s32 edge = 0;
                    for (k = 0; k < 8; k++) {
                        s32 xx = x + nx[k], yy = y + ny[k];
                        if (xx >= 0 && xx < CELL_W && yy >= 0 && yy < CELL_H && c->l[yy][xx] != L_NONE)
                            edge = 1;
                    }
                    *t = (u16)(texel(line) & ~1u);
                    if (edge)
                        *t = texel(line);
                    break;
                }
                case L_BODY:
                    rgb = 0xD8D6D0;
                    break;
                case L_SHADE:
                    rgb = 0xA4A6B2;
                    break;
                case L_CUFF:
                    rgb = cuff;
                    break;
                case L_CUFF_TOP:
                    rgb = shade(cuff, 135) | 0x101010;
                    break;
                case L_HOLE:
                    rgb = 0x2A1A1A;
                    break;
                case L_EYE:
                    rgb = 0x14141C;
                    break;
                case L_FROG:
                    rgb = 0x4CB834;
                    break;
                case L_FROG_DARK:
                    rgb = 0x2E8424;
                    break;
                case L_BELLY:
                    rgb = 0xD8E870;
                    break;
                case L_WHITE:
                    rgb = 0xFFFFFF;
                    break;
                case L_BALL:
                    rgb = ball_color(x, y, kind == CELL_RUBBER);
                    break;
            }
            if (c->l[y][x] != L_NONE)
                *t = texel(rgb);
            if (x == 0 || x == CELL_W - 1 || y == 0 || y == CELL_H - 1)
                *t &= (u16)~1u;
        }
}

static void make_atlas(u16 *atlas) {
    s32 p, k;
    Cell c;
    for (p = 0; p < POSES; p++)
        for (k = 0; k < CUFFS; k++) {
            clear_cell(&c);
            draw_glover(&c, p);
            put_cell(atlas, &c, k, p, cuffColor[k], -1);
        }
    for (k = 0; k < CUFFS; k++) {
        clear_cell(&c);
        if (k == CELL_FROG || k == CELL_HOP)
            draw_frog(&c, k == CELL_HOP);
        else if (k == CELL_RUBBER || k == CELL_GRAY)
            draw_ball(&c);
        put_cell(atlas, &c, k, POSES, 0, k);
    }
}

/* A zeroed list is not an ended list: both buffers and the idle list end before the first call. */
static G64Arena *arena(void) {
    G64Arena *a = &g64Arena;
    if (a->magic != ARENA_MAGIC) {
        s32 i;
        Gfx *g = a->idle;
        gSPEndDisplayList(g++);
        g = a->list[0];
        gSPEndDisplayList(g++);
        g = a->list[1];
        gSPEndDisplayList(g++);
        for (i = 0; i < SPONSORS; i++)
            make_board(a, i);
        for (i = 0; i < STRIPS; i++)
            make_strip(a, i);
        make_atlas(a->crowd);
        a->eventShown[0] = 1;
        a->eventShown[1] = 0;
        set_event(a, "");
        a->scoreShown[0] = 0;
        set_score(a, 0, 0);
        a->cheerKind = a->cheerTeam = 0;
        a->cheerFrame = -1;
        a->cheerStart[0] = a->cheerStart[1] = -1;
        a->parity = 0;
        a->show = 1;
        a->hud = G64_HUD_CORNER;
        a->hudViews = 0;
        a->wide = 1.0f;
        a->views = 0;
        a->steps = 0;
        a->magic = ARENA_MAGIC;
    }
    return a;
}

void G64ArenaSetShow(s32 show) {
    arena()->show = show >= 0 && show <= 2 ? show : 1;
}

void G64ArenaSetHud(s32 style) {
    arena()->hud = style >= 0 && style < G64_HUD_STYLES ? style : G64_HUD_CORNER;
}

s32 G64ArenaHud(void) {
    return arena()->hud;
}

void G64ArenaSetWide(f32 wide) {
    arena()->wide = wide >= 1.0f && wide <= 8.0f ? wide : 1.0f;
}

f32 G64ArenaWide(void) {
    return arena()->wide;
}

void G64ArenaHudDrawn(void) {
    arena()->hudViews++;
}

s32 G64ArenaHudViews(void) {
    return arena()->hudViews;
}

void G64ArenaTestCounts(s32 *views, s32 *steps) {
    G64Arena *a = arena();
    *views = a->views;
    *steps = a->steps;
}

/* ---- Building a list */

typedef struct {
    Vtx *v;
    s32 nv;
    Gfx *g, *gEnd;
    s32 pending; /* vertices loaded and not drawn yet */
    s32 full;    /* quads dropped for want of room */
} Out;

/* Draws the quads whose vertices wait, 8 at a time (32 vertices, as F3DEX holds). */
static void flush(Out *o) {
    s32 j, q = o->pending / 4;
    if (!o->pending)
        return;
    gSPVertex(o->g++, &o->v[o->nv - o->pending], o->pending, 0);
    for (j = 0; j < q; j++)
        gSP2Triangles(o->g++, j * 4, j * 4 + 1, j * 4 + 2, 0, j * 4, j * 4 + 2, j * 4 + 3, 0);
    o->pending = 0;
}

/* A quad from its corners in world units (x, y, z for each), with texture coordinates in texels or none. */
static void quad(Out *o, const s32 *c, const s32 *st, u32 rgb) {
    s32 j;
    if (o->pending + 4 > 32)
        flush(o);
    /* A flush takes one command for the vertices and one for each quad. */
    if (o->nv + 4 > ARENA_VTX || o->g + o->pending / 4 + 2 > o->gEnd) {
        o->full++;
        return;
    }
    for (j = 0; j < 4; j++) {
        Vtx *p = &o->v[o->nv++];
        p->v.ob[0] = (s16)c[j * 3];
        p->v.ob[1] = (s16)c[j * 3 + 1];
        p->v.ob[2] = (s16)c[j * 3 + 2];
        p->v.flag = 0;
        p->v.tc[0] = (s16)(st ? st[j * 2] * 32 : 0);
        p->v.tc[1] = (s16)(st ? st[j * 2 + 1] * 32 : 0);
        p->v.cn[0] = (u8)(rgb >> 16);
        p->v.cn[1] = (u8)(rgb >> 8);
        p->v.cn[2] = (u8)rgb;
        p->v.cn[3] = 255;
    }
    o->pending += 4;
}

/* An axis-aligned face of the box x0..x1, y0..y1, z0..z1: 0 front (+z), 1 top, 2 the -x side, 3 the +x side,
   4 back (-z). */
static void face(Out *o, s32 f, s32 x0, s32 y0, s32 z0, s32 x1, s32 y1, s32 z1, u32 rgb) {
    s32 c[12];
    switch (f) {
        case 0:
            c[0] = x0, c[1] = y0, c[2] = z1, c[3] = x1, c[4] = y0, c[5] = z1;
            c[6] = x1, c[7] = y1, c[8] = z1, c[9] = x0, c[10] = y1, c[11] = z1;
            break;
        case 1:
            c[0] = x0, c[1] = y1, c[2] = z1, c[3] = x1, c[4] = y1, c[5] = z1;
            c[6] = x1, c[7] = y1, c[8] = z0, c[9] = x0, c[10] = y1, c[11] = z0;
            break;
        case 2:
            c[0] = x0, c[1] = y0, c[2] = z0, c[3] = x0, c[4] = y0, c[5] = z1;
            c[6] = x0, c[7] = y1, c[8] = z1, c[9] = x0, c[10] = y1, c[11] = z0;
            break;
        case 3:
            c[0] = x1, c[1] = y0, c[2] = z1, c[3] = x1, c[4] = y0, c[5] = z0;
            c[6] = x1, c[7] = y1, c[8] = z0, c[9] = x1, c[10] = y1, c[11] = z1;
            break;
        default:
            c[0] = x1, c[1] = y0, c[2] = z0, c[3] = x0, c[4] = y0, c[5] = z0;
            c[6] = x0, c[7] = y1, c[8] = z0, c[9] = x1, c[10] = y1, c[11] = z0;
            break;
    }
    quad(o, c, NULL, rgb);
}

/* A flat quad on the floor. */
static void floor_quad(Out *o, s32 x0, s32 z0, s32 x1, s32 z1, s32 y, u32 rgb) {
    face(o, 1, x0, y - 1, z0, x1, y, z1, rgb);
}

/* A textured quad that faces +z (or -x, +x), u0..u1 and v0..v1 in texels. */
static void panel(Out *o, s32 x0, s32 x1, s32 y0, s32 y1, s32 z, s32 u0, s32 u1, s32 v0, s32 v1, u32 rgb) {
    s32 c[12], st[8];
    c[0] = x0, c[1] = y0, c[2] = z, c[3] = x1, c[4] = y0, c[5] = z;
    c[6] = x1, c[7] = y1, c[8] = z, c[9] = x0, c[10] = y1, c[11] = z;
    st[0] = u0, st[1] = v1, st[2] = u1, st[3] = v1, st[4] = u1, st[5] = v0, st[6] = u0, st[7] = v0;
    quad(o, c, st, rgb);
}

/* The same along z at x: the text reads from z0 to z1. */
static void panel_z(Out *o, s32 x, s32 z0, s32 z1, s32 y0, s32 y1, s32 u0, s32 u1, s32 v0, s32 v1, u32 rgb) {
    s32 c[12], st[8];
    c[0] = x, c[1] = y0, c[2] = z0, c[3] = x, c[4] = y0, c[5] = z1;
    c[6] = x, c[7] = y1, c[8] = z1, c[9] = x, c[10] = y1, c[11] = z0;
    st[0] = u0, st[1] = v1, st[2] = u1, st[3] = v1, st[4] = u1, st[5] = v0, st[6] = u0, st[7] = v0;
    quad(o, c, st, rgb);
}

/* ---- The layout */

#define ROWS 6
#define ROW_D 28
#define ROW_H 14
#define FAR_Z 1050
#define FAR_X 780
#define AISLES 7
#define AISLE_HALF 3
#define END_X 430
#define END_STEPS 6
#define END_Z0 1060
#define END_Z1 1500
#define BILL_Y0 98
#define BILL_Y1 158
#define BILL_Z 876

static s32 row_top(s32 k) {
    return 12 + ROW_H * k;
}

static s32 row_front(s32 k) {
    return FAR_Z - ROW_D * k;
}

static s32 aisle_x(s32 i) {
    return -FAR_X + (2 * FAR_X) * (i + 1) / (AISLES + 1);
}

#define DECK 0x343A4C
#define DECK2 0x2E3445
#define RISER 0x1E2230
#define STEP 0x5A6072
#define APRON 0x262B3A

/* The far stands: each row a riser and a deck, cut by the aisles' steps. */
static void stands(Out *o) {
    s32 k, i;
    for (k = 0; k < ROWS; k++) {
        s32 zf = row_front(k), zb = zf - ROW_D, y = row_top(k), y0 = k ? row_top(k - 1) : 0;
        s32 x = -FAR_X;
        for (i = 0; i <= AISLES; i++) {
            s32 xe = i < AISLES ? aisle_x(i) - AISLE_HALF : FAR_X;
            face(o, 0, x, y0, zb, xe, y, zf, RISER);
            face(o, 1, x, y0, zb, xe, y, zf, (k & 1) ? DECK2 : DECK);
            if (i < AISLES) {
                face(o, 0, xe, y0, zb, xe + 2 * AISLE_HALF, y, zf, shade(STEP, 70));
                face(o, 1, xe, y0, zb, xe + 2 * AISLE_HALF, y, zf, STEP);
                x = xe + 2 * AISLE_HALF;
            }
        }
    }
    /* The stands' ends at x +-780 face the court's sides. */
    face(o, 2, -FAR_X - 4, 0, row_front(ROWS - 1) - ROW_D, -FAR_X, row_top(ROWS - 1), FAR_Z, RISER);
    face(o, 3, FAR_X, 0, row_front(ROWS - 1) - ROW_D, FAR_X + 4, row_top(ROWS - 1), FAR_Z, RISER);
    /* The end stands: steps that rise away from the court, from |x| 430. */
    for (k = 0; k < END_STEPS; k++) {
        s32 xi = END_X + ROW_D * k, y = row_top(k), y0 = k ? row_top(k - 1) : 0;
        u32 deck = (k & 1) ? DECK2 : DECK;
        face(o, 2, xi, y0, END_Z0, xi + ROW_D, y, END_Z1, RISER);
        face(o, 1, xi, y0, END_Z0, xi + ROW_D, y, END_Z1, deck);
        face(o, 0, xi, 0, END_Z0, xi + ROW_D, y, END_Z1, shade(RISER, 80));
        face(o, 3, -xi - ROW_D, y0, END_Z0, -xi, y, END_Z1, RISER);
        face(o, 1, -xi - ROW_D, y0, END_Z0, -xi, y, END_Z1, deck);
        face(o, 0, -xi - ROW_D, 0, END_Z0, -xi, y, END_Z1, shade(RISER, 80));
    }
    /* The wall behind the billboards, down to the floor: beside the stands' ends it fills the picture's top corners. */
    face(o, 0, -FAR_X - 120, 0, BILL_Z - 8, FAR_X + 120, 330, BILL_Z - 6, 0x14161E);
}

/* The apron: a dark floor round the court's border (x +-344, z 1106..1540), not under it. */
static void apron(Out *o) {
    floor_quad(o, -FAR_X - 120, FAR_Z, FAR_X + 120, 1106, 0, APRON);
    floor_quad(o, -FAR_X - 120, 1540, FAR_X + 120, 1700, 0, APRON);
    floor_quad(o, -FAR_X - 120, 1106, -344, 1540, 0, APRON);
    floor_quad(o, 344, 1106, FAR_X + 120, 1540, 0, APRON);
    /* A band in each team's color along the far side, behind its bench. */
    floor_quad(o, -330, 1100, -10, 1104, 1, shade(0xE03838, 70));
    floor_quad(o, 10, 1100, 330, 1104, 1, shade(0x3870F0, 70));
}

/* The scorer's table and the benches' bodies (their faces and people come later). */
static void furniture(Out *o) {
    face(o, 0, -90, 0, 1072, 90, 22, 1094, 0x181A22);
    face(o, 1, -90, 0, 1072, 90, 22, 1094, 0x50586A);
    face(o, 2, -90, 0, 1072, 90, 22, 1094, 0x101218);
    face(o, 3, -90, 0, 1072, 90, 22, 1094, 0x101218);
    /* Benches: a seat and a back in the team's color. */
    face(o, 0, -290, 0, 1084, -140, 8, 1094, shade(0xE03838, 60));
    face(o, 1, -290, 0, 1084, -140, 8, 1094, 0xC03030);
    face(o, 0, -290, 8, 1080, -140, 13, 1083, 0xB02828);
    face(o, 0, 140, 0, 1084, 290, 8, 1094, shade(0x3870F0, 60));
    face(o, 1, 140, 0, 1084, 290, 8, 1094, 0x3060D0);
    face(o, 0, 140, 8, 1080, 290, 13, 1083, 0x2850B8);
    /* The courtside LED boards' frames: the far side, and the baselines. */
    face(o, 1, -FAR_X, 0, 1058, FAR_X, 17, 1064, 0x101014);
    face(o, 1, -383, 0, 1140, -377, 17, 1465, 0x101014);
    face(o, 1, 377, 0, 1140, 383, 17, 1465, 0x101014);
    /* The billboards' frames. */
    {
        s32 i;
        for (i = 0; i < SPONSORS; i++) {
            s32 cx = -800 + 200 * i;
            face(o, 0, cx - 97, row_top(ROWS - 1), BILL_Z - 4, cx + 97, BILL_Y1 + 3, BILL_Z - 1, 0x0C0C10);
            face(o, 1, cx - 97, row_top(ROWS - 1), BILL_Z - 4, cx + 97, BILL_Y1 + 3, BILL_Z - 1, 0x30323A);
        }
    }
}

/* ---- The crowd */

static u32 hash32(u32 x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* The match as the crowd sees it: each side's cheer (0 calm, 1 cheer, 2 a big cheer), the frames since that side's
   cheer began, and the wave's front (0 none). */
typedef struct {
    s32 frame;
    s32 cheer[2];
    s32 since[2];
    s32 wave, waveX;
} Mood;

static s32 cheer_kind(s32 k) {
    return k == G64_HOOPS_EV_BASKET || k == G64_HOOPS_EV_THREE || k == G64_HOOPS_EV_DUNK || k == G64_HOOPS_EV_FIRE ||
           k == G64_HOOPS_EV_BLOCK || k == G64_HOOPS_EV_STEAL || k == G64_HOOPS_EV_OVERTIME;
}

/* How long a cheer lasts, in frames; and how big it is. */
static s32 cheer_len(s32 k) {
    switch (k) {
        case G64_HOOPS_EV_BASKET:
            return 90;
        case G64_HOOPS_EV_THREE:
        case G64_HOOPS_EV_DUNK:
        case G64_HOOPS_EV_FIRE:
        case G64_HOOPS_EV_OVERTIME:
            return 130;
        case G64_HOOPS_EV_BLOCK:
        case G64_HOOPS_EV_STEAL:
            return 40;
    }
    return 0;
}

/* The crowd's cheer follows the last cheered event. A later event that is not cheered (a power-up) does not cut a
   cheer short. A frame before the cheered one (a new match, or a frame run again) clears it. At the game's end only
   the winners' fans cheer. A side's cheer begins when it goes from calm to cheering; an event in a cheer does not
   start it again. */
static void mood(G64Arena *a, const G64ArenaMatch *m, Mood *md) {
    s32 since, len, k, s;
    if (m->frame < a->cheerFrame || m->evFrame < a->cheerFrame) {
        a->cheerKind = 0;
        a->cheerFrame = -1;
    }
    if (cheer_kind(m->evKind) && m->evFrame >= a->cheerFrame) {
        a->cheerKind = m->evKind;
        a->cheerTeam = m->evTeam;
        a->cheerFrame = m->evFrame;
    }
    md->frame = m->frame;
    md->cheer[0] = md->cheer[1] = 0;
    md->wave = 0;
    md->waveX = 0;
    k = a->cheerKind;
    since = m->frame - a->cheerFrame;
    len = cheer_len(k);
    if (m->phase == G64_HOOPS_GAMEOVER) {
        if (m->score[0] != m->score[1])
            md->cheer[m->score[1] > m->score[0]] = 2;
    } else if (a->cheerFrame >= 0 && since >= 0 && since < len) {
        s32 big = k == G64_HOOPS_EV_THREE || k == G64_HOOPS_EV_DUNK || k == G64_HOOPS_EV_FIRE ? 2 : 1;
        if (k == G64_HOOPS_EV_OVERTIME)
            md->cheer[0] = md->cheer[1] = 1;
        else if (a->cheerTeam == 0 || a->cheerTeam == 1)
            md->cheer[a->cheerTeam] = big;
    }
    for (s = 0; s < 2; s++) {
        if (!md->cheer[s])
            a->cheerStart[s] = -1;
        else if (a->cheerStart[s] < 0 || m->frame < a->cheerStart[s])
            a->cheerStart[s] = m->frame;
        md->since[s] = md->cheer[s] ? m->frame - a->cheerStart[s] : 0;
    }
    /* The wave: now and then in calm play, a band that runs along the far stands in 240 frames. */
    if (!md->cheer[0] && !md->cheer[1] && m->phase == G64_HOOPS_PLAY) {
        s32 t = m->frame % 1500;
        if (t >= 600 && t < 840) {
            md->wave = 1;
            md->waveX = -FAR_X - 60 + (t - 600) * (2 * FAR_X + 120) / 240;
        }
    }
}

/* A triangle wave 0..n..0 with period 2n. */
static s32 tri(s32 t, s32 n) {
    t %= 2 * n;
    return t < n ? t : 2 * n - t;
}

/* How spectator h (its seat's hash) on side `side` at x moves. stand is how far it rises from its seat, hop the jump
   on top of that, and arms 0 down, 1 both up or 2 one waving. A cheer comes in over its first 14 frames: the height
   grows by one unit every two frames, and the arms go up after 2 to 5 frames. */
static void pose(const Mood *md, u32 h, s32 side, s32 x, s32 farStand, s32 *stand, s32 *hop, s32 *arms) {
    s32 ph = (s32)(h >> 24), f = md->frame, c = md->cheer[side & 1];
    *stand = 0;
    *hop = 0;
    *arms = 0;
    if (c) {
        /* Up on their feet, with jumps of 2 or 4, each at their own time. */
        s32 n = c == 2 ? 4 : 2, rate = 8 + (ph & 3), since = md->since[side & 1], cap = since / 2;
        *stand = cap < 3 ? cap : 3;
        *hop = tri(f + ph, rate) * n / rate;
        if (*hop > cap - *stand)
            *hop = cap - *stand;
        if (since >= 2 + (ph & 3))
            *arms = (ph % 5) == 0 ? 2 : 1;
        return;
    }
    if (md->wave && farStand) {
        s32 d = x - md->waveX;
        if (d > -70 && d < 70) {
            d = d < 0 ? -d : d;
            *stand = (70 - d) / 10;
            *arms = d < 50;
            return;
        }
    }
    /* Calm: a few wave an arm, some move a little now and then. */
    if (ph < 10)
        *arms = 2;
    else if (ph < 90 && ((f + ph * 5) / 30) % 4 == 0)
        *stand = 1;
}

/* An empty seat: a low back in the deck's color, with a thin top edge in the side's color. It faces +z. */
static void seat(Out *o, s32 x, s32 y, s32 z, s32 side) {
    face(o, 0, x - 3, y, z - 1, x + 3, y + 3, z, shade(DECK, 120));
    face(o, 0, x - 3, y + 3, z - 1, x + 3, y + 4, z, side ? 0x24408A : 0x8A2424);
}

#define SEAT_W 14

/* A spectator's own place in the seat: up to 2 to either side, and a point lower or higher. */
static s32 jitter(u32 h) {
    return (s32)((h >> 8) & 7) % 5 - 2;
}

static s32 tall(u32 h) {
    s32 k = (s32)((h >> 18) & 3);
    return k == 0 ? -1 : k == 3 ? 1 : 0;
}

/* A sprite of the atlas: a quad that faces +z, w by h world units, its bottom's middle at (x, y, z). Its top leans
   by `lean` units to the side. (u, v) is the cell's top left texel; flip mirrors the cell. */
static void sprite(Out *o, s32 x, s32 y, s32 z, s32 w, s32 h, s32 lean, s32 u, s32 v, s32 flip, u32 rgb) {
    s32 c[12], st[8], x0 = x - w / 2, x1 = x0 + w, u0 = flip ? u + CELL_W : u, u1 = flip ? u : u + CELL_W;
    c[0] = x0, c[1] = y, c[2] = z, c[3] = x1, c[4] = y, c[5] = z;
    c[6] = x1 + lean, c[7] = y + h, c[8] = z, c[9] = x0 + lean, c[10] = y + h, c[11] = z;
    st[0] = u0, st[1] = v + CELL_H, st[2] = u1, st[3] = v + CELL_H, st[4] = u1, st[5] = v, st[6] = u0, st[7] = v;
    quad(o, c, st, rgb);
}

/* The sprites' sizes: the far stands', the end stands' and the benches'. */
#define SPRITE_W 14
#define SPRITE_H 20
#define END_SPRITE_W 12
#define END_SPRITE_H 18
#define BENCH_SPRITE_W 12
#define BENCH_SPRITE_H 17

/* The cuff columns of the neutral fans: mostly gray and black. */
static const u8 neutralCuff[8] = {2, 2, 3, 3, 4, 5, 6, 2};
/* The tints of the gray ball: pale blue, purple and steel gray. */
static const u32 ballTint[3] = {0xA8E8FF, 0x7860D0, 0xC8CCD8};

/* One spectator from its seat's hash h: a little Glover (3 in 4), a ball (3 in 20) or a frog (1 in 10). row is the
   far stands' row, or -1 in an end stand; the far rows are a little darker. The sprite is w by ht. The cells' feet
   sit a texel and a half above the cell's foot. The sprite starts a unit below the seat. */
static void spectator(Out *o, const Mood *md, u32 h, s32 side, s32 x, s32 y, s32 z, s32 row, s32 w, s32 ht) {
    u32 kh = hash32(h ^ 0xA511E9B3u);
    s32 kind = (s32)(kh % 20), flip = (s32)((kh >> 8) & 1), ph = (s32)(h >> 24), f = md->frame;
    s32 cheer = md->cheer[side & 1], dim = row > 0 ? row * 2 : 0;
    s32 stand, hop, arms, lean = 0, cell;
    pose(md, h, side, x, row >= 0, &stand, &hop, &arms);
    y -= 1;
    if (kind < 15) {
        s32 r = (s32)((h >> 4) & 15), col = r < 10 ? side : neutralCuff[(h >> 12) & 7];
        /* In a cheer, half of the Glovers stand still with their arms up. The others jump. */
        s32 still = cheer && ((h >> 20) & 1), lift = stand + (still ? 0 : hop);
        u32 light = 80 + (kh >> 12) % 9 - (u32)dim;
        /* The top row stays below the billboards' frame. */
        if (row == ROWS - 1 && lift > 2)
            lift = 2;
        if (arms == 1) {
            /* Arms up. The jumpers sway slowly while low; high in a jump, their legs spread. */
            cell = lift >= 6 ? POSE_JUMP : POSE_UP;
            if (cheer && !still && lift < 5)
                lean = tri(f / 4 + ph, 3) - 1;
        } else if (arms == 2) {
            /* One arm waves: the body rocks with it. */
            cell = POSE_ONE;
            lean = tri(f / 3 + ph, 4) - 2;
        } else {
            /* Calm: a slow sway. */
            cell = POSE_IDLE;
            lean = tri((f + ph * 7) / 24, 2) - 1;
        }
        sprite(o, x, y + lift, z, w, ht, lean, col * CELL_W, cell * CELL_H, flip, shade(0xFFFFFF, (s32)light));
    } else if (kind < 18) {
        /* A ball bounces higher than a Glover jumps. It is not mirrored: its light spot stays at the top left. */
        s32 t = (s32)((kh >> 12) & 3), up = cheer ? hop * 2 : stand * 3 / 2;
        sprite(o, x, y + up, z, w, ht, 0, (t ? CELL_GRAY : CELL_RUBBER) * CELL_W, POSES * CELL_H, 0,
               shade(t ? ballTint[t - 1] : 0xFFFFFF, 80 - dim));
    } else {
        s32 up = cheer ? hop : stand;
        sprite(o, x, y + up, z, w, ht, 0, ((cheer ? hop > 0 : stand > 1) ? CELL_HOP : CELL_FROG) * CELL_W,
               POSES * CELL_H, flip, shade(0xFFFFFF, 80 - dim));
    }
}

/* The crowd. Pass 0 draws the empty seats (no texture), pass 1 the spectators and the benches (the atlas). Both
   passes walk the same seats. */
static s32 crowd(Out *o, const Mood *md, s32 pass) {
    s32 k, n = 0, i;
    /* The far stands. Rows are offset by half a seat. Seats stay clear of the aisles. One seat in 16 is empty. */
    for (k = 0; k < ROWS; k++) {
        s32 y = row_top(k), z = row_front(k) - 16, x;
        for (x = -FAR_X + 8 + (k & 1) * (SEAT_W / 2); x <= FAR_X - 8; x += SEAT_W) {
            u32 h = hash32((u32)(k * 4099 + x + 5000) * 2654435761u);
            s32 side = x < 0 ? 0 : 1, near = 0;
            for (i = 0; i < AISLES; i++)
                if (x - aisle_x(i) < 8 && aisle_x(i) - x < 8)
                    near = 1;
            if (near)
                continue;
            if ((h & 15) == 0) {
                if (pass == 0)
                    seat(o, x, y, z, side);
                continue;
            }
            if (pass == 1)
                spectator(o, md, h, side, x + jitter(h), y + tall(h), z, k, SPRITE_W, SPRITE_H);
            n++;
        }
    }
    /* The end stands' front three steps. The sprites face the camera, as in the far stands, and stand a little apart
       across the step. They are smaller and further apart than in the far stands, and one seat in 8 is empty: seen
       from the court, a step's sprites stand one behind the other. */
    for (k = 0; k < 3; k++) {
        s32 y = row_top(k), xo = END_X + ROW_D * k + 14, z, e;
        for (z = END_Z0 + 12 + (k & 1) * 8; z <= END_Z1 - 8; z += 16)
            for (e = 0; e < 2; e++) {
                u32 h = hash32((u32)(k * 7919 + z * 3 + e + 90000) * 2654435761u);
                s32 side = e, x = e ? xo : -xo;
                if ((h & 7) == 0) {
                    if (pass == 0)
                        seat(o, x, y, z, side);
                    continue;
                }
                if (pass == 1)
                    spectator(o, md, h, side, x + jitter(h) * 2, y + tall(h), z + jitter(h), -1, END_SPRITE_W,
                              END_SPRITE_H);
                n++;
            }
    }
    /* Each bench: three players, Glovers in the team's color like the players on the court. They sit low, below the
       LED boards' text. */
    if (pass == 1)
        for (k = 0; k < 6; k++) {
            s32 side = k / 3, x = (side ? 165 : -265) + (k % 3) * 50, stand, hop, arms, lift;
            u32 h = hash32((u32)k * 2246822519u + 7u);
            pose(md, h, side, x, 0, &stand, &hop, &arms);
            lift = stand + hop;
            sprite(o, x, 4 + (lift ? lift + 2 : 0), 1089, BENCH_SPRITE_W, BENCH_SPRITE_H, 0, 2 * CELL_W,
                   (arms ? POSE_UP : POSE_IDLE) * CELL_H, k & 1, cuffColor[side]);
        }
    return n;
}

/* ---- The textured parts: billboards, LED boards and the table's face */

static void load(Out *o, u16 *tex, s32 w, s32 h, s32 wrapS, s32 maskS) {
    flush(o);
    if (o->g + 12 > o->gEnd)
        return;
    gDPPipeSync(o->g++);
    gDPLoadTextureBlock(o->g++, tex, G_IM_FMT_RGBA, G_IM_SIZ_16b, w, h, 0, wrapS ? G_TX_WRAP : G_TX_CLAMP, G_TX_CLAMP,
                        maskS, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
}

/* The LED boards' text for a while after an event, or NULL: then the sponsors scroll. */
static const char *event_text(const G64Arena *a, const G64ArenaMatch *m) {
    s32 since = m->frame - a->cheerFrame;
    if (m->phase == G64_HOOPS_GAMEOVER)
        return "FINAL";
    if (a->cheerFrame < 0 || since < 0 || since >= 120)
        return NULL;
    switch (a->cheerKind) {
        case G64_HOOPS_EV_BASKET:
            return "SCORE!";
        case G64_HOOPS_EV_THREE:
            return "THREE!";
        case G64_HOOPS_EV_DUNK:
            return "SLAM DUNK!";
        case G64_HOOPS_EV_FIRE:
            return "ON FIRE!";
        case G64_HOOPS_EV_BLOCK:
        case G64_HOOPS_EV_STEAL:
            return since < 60 ? "DEFENSE!" : NULL;
        case G64_HOOPS_EV_OVERTIME:
            return "OVERTIME!";
    }
    return NULL;
}

static void textured(Out *o, G64Arena *a, const G64ArenaMatch *m) {
    s32 i, f = m->frame, scroll = (f / 2) % STRIP_W;
    const char *ev = event_text(a, m);
    u32 flash = ev && (f / 8) % 2 ? 0x909090 : 0xFFFFFF;
    /* The billboards. */
    for (i = 0; i < SPONSORS; i++) {
        s32 cx = -800 + 200 * i;
        load(o, a->board[i], BOARD_W, BOARD_H, 0, G_TX_NOMASK);
        panel(o, cx - 94, cx + 94, BILL_Y0, BILL_Y1, BILL_Z, 0, BOARD_W, 0, BOARD_H, 0xFFFFFF);
        flush(o);
    }
    /* The LED boards: 8 along the far sideline and 3 along each baseline. */
    if (ev) {
        set_event(a, ev);
        load(o, a->event, EVENT_W, LED_H, 0, G_TX_NOMASK);
        for (i = 0; i < 8; i++) {
            s32 x0 = -FAR_X + 195 * i;
            panel(o, x0 + 1, x0 + 194, 1, 16, 1064, 0, EVENT_W, 0, LED_H, flash);
        }
        for (i = 0; i < 3; i++) {
            s32 z0 = 1142 + 107 * i;
            /* The text reads from the far end to the near end on the +x board, which faces -x. */
            panel_z(o, -376, z0 + 105, z0 + 1, 1, 16, 0, EVENT_W, 0, LED_H, flash);
            panel_z(o, 376, z0 + 1, z0 + 105, 1, 16, 0, EVENT_W, 0, LED_H, flash);
        }
        flush(o);
    } else {
        for (i = 0; i < 8; i++) {
            s32 x0 = -FAR_X + 195 * i, u = (scroll + 160 * i) % STRIP_W;
            load(o, a->strip[i % STRIPS], STRIP_W, LED_H, 1, 9);
            panel(o, x0 + 1, x0 + 194, 1, 16, 1064, u, u + 256, 0, LED_H, 0xFFFFFF);
            flush(o);
        }
        for (i = 0; i < 6; i++) {
            s32 z0 = 1142 + 107 * (i % 3), u = (scroll + 90 * i) % STRIP_W;
            load(o, a->strip[i % STRIPS], STRIP_W, LED_H, 1, 9);
            if (i < 3)
                panel_z(o, -376, z0 + 105, z0 + 1, 1, 16, u, u + 140, 0, LED_H, 0xFFFFFF);
            else
                panel_z(o, 376, z0 + 1, z0 + 105, 1, 16, u, u + 140, 0, LED_H, 0xFFFFFF);
            flush(o);
        }
    }
    /* The scorer's table's face: the event's text while it shows, whole (the table and the benches stand in front of
       the far boards), else the score. The text lies in the middle of its texture. */
    if (ev) {
        load(o, a->event, EVENT_W, LED_H, 0, G_TX_NOMASK);
        panel(o, -86, 86, 4, 19, 1095, (EVENT_W - SCORE_W) / 2, (EVENT_W + SCORE_W) / 2, 0, LED_H, flash);
    } else {
        set_score(a, m->score[0], m->score[1]);
        load(o, a->score, SCORE_W, LED_H, 0, G_TX_NOMASK);
        panel(o, -86, 86, 4, 19, 1095, 0, SCORE_W, 0, LED_H, 0xFFFFFF);
    }
    flush(o);
}

static void untextured_mode(Gfx **g) {
    gDPPipeSync((*g)++);
    gSPTexture((*g)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode((*g)++, G_LIGHTING | G_TEXTURE_GEN | G_CULL_BOTH | G_FOG | G_ZBUFFER);
    gSPSetGeometryMode((*g)++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | (fog.on ? G_FOG : 0));
    if (fog.on) {
        gDPSetRenderMode((*g)++, G_RM_FOG_SHADE_A, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP((*g)++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode((*g)++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP((*g)++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
    }
}

static void textured_mode(Gfx **g) {
    gDPPipeSync((*g)++);
    gSPTexture((*g)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTextureLOD((*g)++, G_TL_TILE);
    gDPSetTexturePersp((*g)++, G_TP_PERSP);
    gDPSetTextureFilter((*g)++, G_TF_BILERP);
    gDPSetTextureLUT((*g)++, G_TT_NONE);
    if (fog.on) {
        gDPSetRenderMode((*g)++, G_RM_FOG_SHADE_A, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP((*g)++, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode((*g)++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
        gDPSetCombineLERP((*g)++, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE);
    }
}

/* The crowd's sprites: texels with alpha 0 are cut out. */
static void cutout_mode(Gfx **g) {
    gDPPipeSync((*g)++);
    if (fog.on) {
        gDPSetRenderMode((*g)++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_TEX_EDGE2);
        gDPSetCombineLERP((*g)++, TEXEL0, 0, SHADE, 0, 0, 0, 0, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetRenderMode((*g)++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
        gDPSetCombineLERP((*g)++, TEXEL0, 0, SHADE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, SHADE, 0, 0, 0, 0, TEXEL0);
    }
}

/* Puts back what the list changed that the game's next draws may read: the texture's state as InitDisplayLists
   (main.c) sets it for the frame. The render mode, the combiner and the geometry mode are set by the basketball
   draw right after the call. Tiles 0 and 7 hold this list's last texture: the game loads a texture before each
   use. */
static void restore(Gfx **g) {
    gDPPipeSync((*g)++);
    if (UseTextureMode == 2) {
        gSPTexture((*g)++, 0xFFFF, 0xFFFF, 5, G_TX_RENDERTILE, G_ON);
        gDPSetTextureLOD((*g)++, G_TL_LOD);
    } else {
        if (UseTextureMode) {
            gSPTexture((*g)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
        } else {
            gSPTexture((*g)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        }
        gDPSetTextureLOD((*g)++, G_TL_TILE);
    }
    gDPSetTexturePersp((*g)++, G_TP_PERSP);
    gDPSetTextureFilter((*g)++, G_TF_BILERP);
    gDPSetTextureLUT((*g)++, G_TT_NONE);
}

/* Builds list k. */
static void build(G64Arena *a, s32 k, const G64ArenaMatch *m) {
    Out o;
    Mood md;
    o.v = a->vtx[k];
    o.nv = 0;
    o.g = a->list[k];
    o.gEnd = a->list[k] + ARENA_GFX - GFX_TAIL;
    o.pending = 0;
    o.full = 0;
    if (a->show == 0) {
        gSPEndDisplayList(o.g++);
        return;
    }
    mood(a, m, &md);
    untextured_mode(&o.g);
    apron(&o);
    stands(&o);
    furniture(&o);
    if (a->show == 1)
        crowd(&o, &md, 0);
    flush(&o);
    textured_mode(&o.g);
    textured(&o, a, m);
    flush(&o);
    if (a->show == 1) {
        cutout_mode(&o.g);
        load(&o, a->crowd, ATLAS_W, ATLAS_H, 0, G_TX_NOMASK);
        crowd(&o, &md, 1);
        flush(&o);
    }
    o.gEnd += GFX_TAIL;
    restore(&o.g);
    gSPEndDisplayList(o.g++);
}

void G64ArenaCall(const G64ArenaMatch *m) {
    G64Arena *a = arena();
    Gfx *target;
    if (g64ViewDraw) {
        a->parity ^= 1;
        build(a, a->parity, m);
        target = a->list[a->parity];
        a->views++;
    } else {
        target = a->idle;
        a->steps++;
    }
    gSPDisplayList(glistp++, target);
}

PORT_C_END
