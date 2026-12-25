/* g64coopdx: the basketball mode's scorebug (g64hoopshud.h).

   Each machine chooses its own style (the Esc menu's Player window, options.txt). The state hash covers the game's
   display list and its text list, so a style may only draw in a view draw (g64ViewDraw, src/port/frame.c). The view's
   writes to the game's memory are thrown away after it. The style itself lives in g64Arena (g64arena.c), outside the
   game's memory and its saved states.

   The parts are filled rectangles in the primitive color (G_FILLRECT, as the start screen's panels in g64title.c) and
   the game's two fonts. Font 0's digits are drawn one character at a time: in the flat look (prim color times the
   font's alpha) a glyph's outline joins the next glyph. Places are in the game's 320 by 240 points. Each part has a
   side of the screen (G64HudSide, overlay.c): in a widened picture it moves to that edge.

   The side camera's picture (g64hoops.c, target y 35): the billboards fill rows 8 to 32, the stands rows 32 to 97,
   the far sideline is at row 97 and the near sideline at row 216. Below it lies only the apron. The styles keep off
   the court: Corner, Arcade and Retro sit at the top, over the billboards, and Bar sits under the near sideline. */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "display.h"
#include "text.h"
#include "g64hoops.h"
#include "g64arena.h"
#include "g64hoopshud.h"

struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
s16 GetStringPixelLength(char *str, f32 sx, f32 sy);
int G64FontDraws(char c, s32 font);
void G64HudSide(s32 side);

/* An event shows this long, in match frames (20 a second). */
#define TICKER_FRAMES 80
/* A basket's flash and its "+2". */
#define FLASH_FRAMES 12
#define PLUS_FRAMES 40
#define POP_FRAMES 8
#define MARKS 64
#define PLATES 4

/* The texts of this view with a side or the flat look. They are written in a view only, and go back with the view's
   saved state. */
static struct Text *markText[MARKS];
static s8 markSide[MARKS], markFlat[MARKS];
static s32 marks;
/* Dark plates under other texts of this view (the board, the legend). Written in a view only, as the marks. */
static f32 plateBox[PLATES][4];
static s8 plateSide[PLATES];
static s32 plates;
static char eventName[16];

static const char *const teamName[2] = {"RED", "BLUE"};
static const char *const powerName[6] = {"", "HOT", "SPEED", "BIG", "MAGNET", "FREEZE"};

void G64HudTextMark(struct Text *t, s32 side, s32 flat) {
    if (t == NULL || marks >= MARKS)
        return;
    markText[marks] = t;
    markSide[marks] = (s8)side;
    markFlat[marks++] = (s8)flat;
}

s32 G64HudTextSide(struct Text *t) {
    s32 i;
    for (i = 0; g64ViewDraw && i < marks; i++)
        if (markText[i] == t)
            return markSide[i];
    return 9;
}

s32 G64HudTextFlat(struct Text *t) {
    s32 i;
    for (i = 0; g64ViewDraw && i < marks; i++)
        if (markText[i] == t)
            return markFlat[i];
    return 0;
}

void G64HudTextsDone(void) {
    marks = 0;
}

void G64HudName(const char *name) {
    s32 i;
    for (i = 0; name != NULL && name[i] != 0 && i < (s32)sizeof eventName - 1; i++)
        eventName[i] = name[i];
    eventName[i] = 0;
}

void G64HudPlate(f32 x0, f32 y0, f32 x1, f32 y1, s32 side) {
    if (!G64HoopsRunning() || plates >= PLATES)
        return;
    plateBox[plates][0] = x0;
    plateBox[plates][1] = y0;
    plateBox[plates][2] = x1;
    plateBox[plates][3] = y1;
    plateSide[plates++] = (s8)side;
}

s32 G64HudOn(void) {
    return G64HoopsRunning() && G64ArenaHud() != G64_HUD_OFF;
}

s32 G64HudLegendBottom(void) {
    return G64HudOn() && G64ArenaHud() == G64_HUD_BAR ? 200 : 222;
}

/* ---- Strings */

static void put(char *out, s32 *at, s32 size, const char *s) {
    while (*s && *at < size - 1)
        out[(*at)++] = *s++;
    out[*at] = 0;
}

static void put_num(char *out, s32 *at, s32 size, s32 v) {
    char d[12];
    s32 n = 0;
    if (v < 0)
        v = 0;
    do {
        d[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0 && n < 11);
    while (n > 0 && *at < size - 1)
        out[(*at)++] = d[--n];
    out[*at] = 0;
}

static void num_text(char *out, s32 v) {
    s32 at = 0;
    put_num(out, &at, 12, v);
}

static void clock_text(char *out, s32 frames) {
    s32 s = (frames + 19) / 20, at = 0;
    put_num(out, &at, 12, s / 60);
    put(out, &at, 12, ":");
    if (s % 60 < 10)
        put(out, &at, 12, "0");
    put_num(out, &at, 12, s % 60);
}

static const char *period(const G64HudMatch *m) {
    static char buf[8];
    s32 at = 0;
    if (m->phase == G64_HOOPS_TIPOFF)
        return "TIP";
    if (m->phase == G64_HOOPS_GAMEOVER)
        return "FINAL";
    if (!m->style)
        return m->overtime ? "OT" : "";
    /* The sim: Q1 to Q4, then OT, OT2 and on. */
    if (m->period <= 4) {
        put(buf, &at, sizeof buf, "Q");
        put_num(buf, &at, sizeof buf, m->period < 1 ? 1 : m->period);
    } else {
        put(buf, &at, sizeof buf, "OT");
        if (m->period > 5)
            put_num(buf, &at, sizeof buf, m->period - 4);
    }
    return buf;
}

/* The shot clock shows in play, while it is shorter than the game's clock. A style may show it only near its end
   (shotShowUnder; the sim's is longer than its shot clock). */
static s32 shot_shown(const G64HudMatch *m) {
    return m->phase == G64_HOOPS_PLAY && (m->shotClock + 19) / 20 < (m->clock + 19) / 20
           && (!m->style || m->shotClock < m->shotShowUnder);
}


static s32 since(const G64HudMatch *m) {
    return m->frame - m->evFrame;
}

/* The scoring team while a basket's flash lasts, or -1. */
static s32 basket_team(const G64HudMatch *m, s32 frames) {
    s32 dt = m->frame - m->bkFrame;
    return m->bkKind && dt >= 0 && dt < frames ? m->bkTeam : -1;
}

/* The ticker's text for the latest event, and its team (or -1). Returns 0 when no event shows. The game's end stays. */
static s32 ticker(const G64HudMatch *m, char *out, s32 size, s32 *team) {
    s32 at = 0, dt = since(m), k = m->evKind;
    const char *who;
    out[0] = 0;
    *team = m->evTeam == 0 || m->evTeam == 1 ? m->evTeam : -1;
    if (m->phase == G64_HOOPS_GAMEOVER) {
        *team = m->winner == 0 || m->winner == 1 ? m->winner : -1;
        if (*team < 0)
            return 0;
        put(out, &at, size, teamName[*team]);
        put(out, &at, size, " WINS");
        return 1;
    }
    /* The sim's break keeps its label (END OF Q1, HALFTIME, OVERTIME) until the next period starts. */
    if (k == G64_HOOPS_EV_NONE || dt < 0
        || (dt >= TICKER_FRAMES
            && !(m->phase == G64_HOOPS_BREAK && (k == G64_HOOPS_EV_PERIOD || k == G64_HOOPS_EV_OVERTIME))))
        return 0;
    who = m->evPlayer >= 0 && eventName[0] ? eventName : *team >= 0 ? teamName[*team] : "";
    switch (k) {
        case G64_HOOPS_EV_SHOTCLOCK:
            put(out, &at, size, "SHOT CLOCK");
            return 1;
        case G64_HOOPS_EV_OVERTIME:
            *team = -1;
            put(out, &at, size, "OVERTIME");
            return 1;
        case G64_HOOPS_EV_TIPOFF:
            *team = -1;
            put(out, &at, size, "TIP-OFF");
            return 1;
        case G64_HOOPS_EV_GAMEOVER:
            return 0;
        case G64_HOOPS_EV_OUT:
            put(out, &at, size, "OUT OF BOUNDS");
            return 1;
        case G64_HOOPS_EV_FOUL:
            /* A foul on a basket that counts: the fouled team's free throw. */
            if (m->evValue != 1 || *team < 0)
                break;
            *team = 1 - *team;
            put(out, &at, size, teamName[*team]);
            put(out, &at, size, "  AND ONE");
            return 1;
        case G64_HOOPS_EV_PERIOD:
            *team = -1;
            if (m->evValue == 2) {
                put(out, &at, size, "HALFTIME");
            } else {
                put(out, &at, size, "END OF Q");
                put_num(out, &at, size, m->evValue);
            }
            return 1;
        default:
            break;
    }
    put(out, &at, size, who);
    put(out, &at, size, "  ");
    if (k == G64_HOOPS_EV_BASKET)
        put(out, &at, size, "2 PTS");
    else if (k == G64_HOOPS_EV_THREE)
        put(out, &at, size, "THREE");
    else if (k == G64_HOOPS_EV_DUNK)
        put(out, &at, size, "SLAM DUNK");
    else if (k == G64_HOOPS_EV_BLOCK)
        put(out, &at, size, "BLOCK");
    else if (k == G64_HOOPS_EV_STEAL)
        put(out, &at, size, "STEAL");
    else if (k == G64_HOOPS_EV_POWER)
        put(out, &at, size, m->evValue >= 1 && m->evValue <= 5 ? powerName[m->evValue] : "");
    else if (k == G64_HOOPS_EV_FIRE)
        put(out, &at, size, "ON FIRE");
    else if (k == G64_HOOPS_EV_FOUL)
        put(out, &at, size, "FOUL");
    else if (k == G64_HOOPS_EV_FREETHROW)
        put(out, &at, size, m->evValue ? "FREE THROW" : "MISSED FREE THROW");
    else
        return 0;
    return 1;
}

/* ---- Drawing */

static u32 mix(u32 a, u32 b, s32 pctB) {
    u32 r = (((a >> 16) & 255) * (u32)(100 - pctB) + ((b >> 16) & 255) * (u32)pctB) / 100;
    u32 g = (((a >> 8) & 255) * (u32)(100 - pctB) + ((b >> 8) & 255) * (u32)pctB) / 100;
    u32 bl = ((a & 255) * (u32)(100 - pctB) + (b & 255) * (u32)pctB) / 100;
    return (r << 16) | (g << 8) | bl;
}

/* A rectangle in quarter points, filled with the primitive color. The renderer draws a 1-cycle rectangle to one point
   past its lower right corner (gfx_dl.c). */
static void quad(s32 x0, s32 y0, s32 x1, s32 y1) {
    if (x1 <= x0 || y1 <= y0)
        return;
    x1 -= 4;
    y1 -= 4;
    if (x1 < x0)
        x1 = x0;
    if (y1 < y0)
        y1 = y0;
    GBI_PUT(glistp++, GBI_OP(G_FILLRECT) | _SHIFTL(x1, 12, 12) | _SHIFTL(y1, 0, 12), _SHIFTL(x0, 12, 12) | _SHIFTL(y0, 0, 12));
}

static void color(u32 rgb, s32 a) {
    gDPPipeSync(glistp++);
    gDPSetPrimColor(glistp++, 0, 0, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a);
}

static void rect(f32 x0, f32 y0, f32 x1, f32 y1) {
    quad((s32)(x0 * 4.0f), (s32)(y0 * 4.0f), (s32)(x1 * 4.0f), (s32)(y1 * 4.0f));
}

/* Round corners of radius r: strips of a quarter point at the corners. */
static void round_rect(f32 x0, f32 y0, f32 x1, f32 y1, f32 r) {
    s32 q, rows = (s32)(r * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 dy = r - (q + 0.5f) / 4.0f;
        f32 in = r - sqrtf(r * r - dy * dy);
        s32 a = (s32)((x0 + in) * 4.0f), b = (s32)((x1 - in) * 4.0f);
        quad(a, (s32)(y0 * 4.0f) + q, b, (s32)(y0 * 4.0f) + q + 1);
        quad(a, (s32)(y1 * 4.0f) - q - 1, b, (s32)(y1 * 4.0f) - q);
    }
    quad((s32)(x0 * 4.0f), (s32)(y0 * 4.0f) + rows, (s32)(x1 * 4.0f), (s32)(y1 * 4.0f) - rows);
}

/* A slab with a slanted end: lean > 0 slants the right end (its top lies lean points farther right), lean < 0 the
   left end (its top lies -lean points farther left). One strip per quarter row. */
static void slant(f32 x0, f32 y0, f32 x1, f32 y1, f32 lean) {
    s32 q, rows = (s32)((y1 - y0) * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 k = 1.0f - (q + 0.5f) / rows;
        if (lean > 0.0f)
            quad((s32)(x0 * 4.0f), (s32)(y0 * 4.0f) + q, (s32)((x1 + lean * k) * 4.0f), (s32)(y0 * 4.0f) + q + 1);
        else
            quad((s32)((x0 + lean * k) * 4.0f), (s32)(y0 * 4.0f) + q, (s32)(x1 * 4.0f), (s32)(y0 * 4.0f) + q + 1);
    }
}

/* A vertical gradient from top to bottom in n strips. */
static void grad(f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom, s32 a, s32 n) {
    s32 i;
    for (i = 0; i < n; i++) {
        color(mix(top, bottom, i * 100 / (n - 1)), a);
        rect(x0, y0 + (y1 - y0) * i / n, x1, y0 + (y1 - y0) * (i + 1) / n);
    }
}

/* A triangle h high, centered on (x, y), its tip to the left (dir -1) or to the right (dir 1). */
static void arrow(f32 x, f32 y, f32 h, s32 dir) {
    s32 q, rows = (s32)(h * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 k = 1.0f - fabsf((q + 0.5f) / rows * 2.0f - 1.0f);
        f32 w = k * h * 0.6f;
        f32 a = dir > 0 ? x - h * 0.3f : x + h * 0.3f - w;
        quad((s32)(a * 4.0f), (s32)((y - h / 2) * 4.0f) + q, (s32)((a + w) * 4.0f), (s32)((y - h / 2) * 4.0f) + q + 1);
    }
}

/* The number of power-ups the team holds. */
static s32 pip_count(const G64HudMatch *m, s32 team) {
    s32 i, n = 0;
    for (i = 0; i < 5; i++)
        n += m->power[team][i] >= 1 && m->power[team][i] <= 5;
    return n;
}

/* The power-ups as round marks in the power's color with a white ring, from x to the right (dir 1) or to the left
   (dir -1). y is their top. Five marks (5v5) are smaller: together they take the width of four. room is the width
   they may take beside the team's name (0: no limit). Five marks that do not fit shrink a little, or go on two rows:
   three, then two. */
static void pips(const G64HudMatch *m, s32 team, f32 x, f32 y, f32 size, s32 dir, f32 room) {
    s32 i, k = 0, per = 5, n = pip_count(m, team);
    f32 gap = 1.5f, down = 0;
    if (n == 5) {
        y += size * 0.1f;
        size *= 0.8f;
        gap = 1.0f;
        if (room > 0 && 5 * size + 4 * gap > room) {
            f32 f = room / (5 * size + 4 * gap);
            if (f >= 0.75f) {
                size *= f;
                gap *= f;
            } else {
                f32 mid = y + size / 2;
                gap = 0.8f;
                size = (room - 2 * gap) / 3;
                size = size < 2.5f ? 2.5f : size > 4.0f ? 4.0f : size;
                per = 3;
                down = size + 0.6f;
                y = mid - (2 * size + 0.6f) / 2;
            }
        }
    }
    for (i = 0; i < 5; i++) {
        s32 p = m->power[team][i];
        f32 at = x + dir * (k % per) * (size + gap), top = y + (k / per) * down;
        f32 a = dir > 0 ? at : at - size;
        if (p < 1 || p > 5)
            continue;
        k++;
        color(0xFFFFFF, 240);
        round_rect(a, top, a + size, top + size, size / 2);
        color(m->powerColor[p], 255);
        round_rect(a + 0.75f, top + 0.75f, a + size - 0.75f, top + size - 0.75f, size / 2 - 0.75f);
    }
}

static void begin_rects(void) {
    gDPPipeSync(glistp++);
    gDPSetCycleType(glistp++, G_CYC_1CYCLE);
    gDPSetRenderMode(glistp++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(glistp++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
}

/* The characters of s that the font draws, in capitals; any other becomes a space. */
static void clean(char *out, const char *s, s32 font) {
    s32 k;
    for (k = 0; s[k] && k < 40; k++) {
        char c = s[k] >= 'a' && s[k] <= 'z' ? s[k] - 'a' + 'A' : s[k];
        out[k] = G64FontDraws(c, font) ? c : ' ';
    }
    out[k] = 0;
}

static f32 width(const char *s, s32 font, f32 sc) {
    char row[48];
    f32 w;
    clean(row, s, font);
    SetFont(font);
    w = GetStringPixelLength(row, sc, sc);
    SetFont(0);
    return w;
}

/* A text: align 0 left, 1 center, 2 right at x; y is its top. A text added later is drawn below the ones before it
   (AddText). */
static void text(f32 x, f32 y, u32 rgb, s32 a, s32 font, f32 sc, const char *s, s32 align, s32 side, s32 flat) {
    char row[48];
    f32 w;
    clean(row, s, font);
    if (row[0] == 0)
        return;
    SetFont(font);
    w = GetStringPixelLength(row, sc, sc);
    G64HudTextMark(NEW_TEXT((s16)(align == 1 ? x - w / 2 : align == 2 ? x - w : x), (s16)y, (rgb >> 16) & 255,
                            (rgb >> 8) & 255, rgb & 255, (u8)a, sc, sc, 1, row, 0),
                   side, flat);
    SetFont(0);
}

/* A number in font 0, one character at a time in cells of the width of an 8 (a colon and a 1 in narrower cells): flat in
   rgb with a dark copy a point lower right, or (gold) in the font's own gold. A number wider than fit (0 for any
   width) is drawn smaller, about the same middle. */
static void digits(f32 x, f32 y, u32 rgb, f32 sc, const char *s, s32 align, s32 side, s32 gold, f32 fit) {
    f32 cell = width("8", 0, sc) + sc * 1.5f, colon = cell * 0.55f, one_w = cell * 0.6f, w = 0.0f, at;
    s32 i;
    char one[2];
    for (i = 0; s[i]; i++)
        w += s[i] == ':' ? colon : s[i] == '1' ? one_w : cell;
    if (fit > 0.0f && w > fit) {
        f32 k = fit / w;
        y += 7.0f * sc * (1.0f - k);
        sc *= k;
        cell *= k;
        colon *= k;
        one_w *= k;
        w = fit;
    }
    at = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
    one[1] = 0;
    for (i = 0; s[i]; i++) {
        f32 c = s[i] == ':' ? colon : s[i] == '1' ? one_w : cell;
        one[0] = s[i];
        if (one[0] != ' ') {
            f32 cx = at + c / 2;
            if (gold) {
                text(cx, y, 0xFFFFFF, 252, 0, sc, one, 1, side, 0);
            } else {
                text(cx, y, rgb, 252, 0, sc, one, 1, side, 1);
                text(cx + 1, y + 1, 0x000000, 150, 0, sc, one, 1, side, 1);
            }
        }
        at += c;
    }
}

/* A score that pops after a basket: larger for a few frames. */
static f32 pop(const G64HudMatch *m, s32 team) {
    s32 dt = m->frame - m->bkFrame;
    if (basket_team(m, POP_FRAMES) != team)
        return 1.0f;
    return 1.0f + 0.15f * (1.0f - dt / (f32)POP_FRAMES);
}

/* A team's slab color. After its basket it starts half white and fades back to the team's color. At the game's end
   the winner's is brighter and the loser's darker. */
static u32 slab(const G64HudMatch *m, s32 team) {
    u32 c = m->color[team];
    s32 dt = m->frame - m->bkFrame;
    if (m->phase == G64_HOOPS_GAMEOVER && (m->winner == 0 || m->winner == 1))
        return m->winner == team ? mix(c, 0xFFFFFF, 25) : mix(c, 0x000000, 60);
    if (basket_team(m, FLASH_FRAMES) != team)
        return c;
    return mix(c, 0xFFFFFF, 50 * (FLASH_FRAMES - dt) / FLASH_FRAMES);
}

/* "+2" or "+3" after a basket at (x, y), beside the score; it fades out. Returns 1 while it shows. */
static s32 plus(const G64HudMatch *m, s32 team, f32 x, f32 y, s32 align, s32 side) {
    s32 dt = m->frame - m->bkFrame;
    if (basket_team(m, PLUS_FRAMES) != team)
        return 0;
    text(x, y, 0xFFE070, dt < 30 ? 252 : 252 - (dt - 30) * 24, 1, 0.45f, m->bkKind == G64_HOOPS_EV_THREE ? "+3" : "+2",
         align, side, 0);
    return 1;
}

/* The ticker fades in over its first frames. The game's end shows at once. */
static s32 fade_in(const G64HudMatch *m, s32 a) {
    s32 dt = since(m);
    if (m->phase == G64_HOOPS_GAMEOVER || dt < 0 || dt >= 3)
        return a;
    return a * (dt + 1) / 4;
}

/* The sim's BONUS beside a team in the bonus, in a style's place for it. */
static void bonus(const G64HudMatch *m, s32 team, f32 x, f32 y, s32 align, s32 side) {
    if (m->style && m->bonus[team])
        text(x, y, 0xFFD840, 252, 1, 0.4f, "BONUS", align, side, 0);
}

/* ---- Corner: a box in the upper left. Two team rows with their color, name and score; the clock, the period and
   the shot clock at its right; the event under it. */
#define C_X 8.0f
#define C_Y 6.0f
#define C_ROW 13.0f
#define C_W 124.0f
static void corner(const G64HudMatch *m) {
    char s[40];
    s32 t, team, show, plusShown[2];
    f32 x1 = C_X + C_W, y1 = C_Y + 2 * C_ROW + 2;
    show = ticker(m, s, sizeof s, &team);
    G64HudSide(-1);
    begin_rects();
    color(0xFFFFFF, 210);
    rect(C_X - 1, C_Y - 1, x1 + 1, y1 + 1);
    color(0x10141C, 240);
    rect(C_X, C_Y, x1, y1);
    for (t = 0; t < 2; t++) {
        f32 ry = C_Y + 1 + t * C_ROW;
        u32 c = slab(m, t);
        grad(C_X + 1, ry, C_X + 48, ry + C_ROW - 1, c, mix(c, 0x000000, 55), 255, 5);
        color(0x000000, 110);
        rect(C_X + 48, ry, C_X + 70, ry + C_ROW - 1);
        pips(m, t, C_X + 46, ry + 1.5f, 5.0f, -1, 46 - (5 + width(teamName[t], 1, 0.5f) + 3));
    }
    /* The right column: a thin line, then the shot clock's badge. */
    color(0x3A4458, 255);
    rect(C_X + 80, C_Y + 2, C_X + 81, y1 - 2);
    if (shot_shown(m)) {
        color(m->shotClock < 100 ? 0xD02828 : 0x2C3446, 255);
        round_rect(x1 - 20, C_Y + 15, x1 - 3, y1 - 3, 2.0f);
    }
    if (show) {
        /* The event's strip under the box. */
        f32 w = width(s, 1, 0.5f) + 14;
        color(0x10141C, fade_in(m, 235));
        rect(C_X - 1, y1 + 2, C_X - 1 + w, y1 + 13);
        color(team >= 0 ? m->color[team] : 0xF0C020, fade_in(m, 255));
        rect(C_X - 1, y1 + 2, C_X + 2, y1 + 13);
    }
    gDPPipeSync(glistp++);
    G64HudSide(0);
    for (t = 0; t < 2; t++) {
        f32 ry = C_Y + 1 + t * C_ROW, sc = 0.6f * pop(m, t);
        text(C_X + 5, ry + 3.5f, 0xFFFFFF, 252, 1, 0.5f, teamName[t], 0, -1, 0);
        bonus(m, t, C_X + 47, ry + 4.0f, 2, -1);
        num_text(s + 20, m->score[t]);
        digits(C_X + 59, ry + 6.0f - 7.0f * sc, 0xFFFFFF, sc, s + 20, 1, -1, 0, 20.0f);
        plusShown[t] = plus(m, t, C_X + 72, ry + 3.5f, 0, -1);
    }
    clock_text(s + 20, m->clock);
    digits(C_X + 103, C_Y + 1.5f, 0xFFFFFF, 0.52f, s + 20, 1, -1, 0, 37.0f);
    text(C_X + 85, C_Y + 19, 0xB8C2D8, 252, 1, 0.45f, period(m), 0, -1, 0);
    if (shot_shown(m)) {
        num_text(s + 20, (m->shotClock + 19) / 20);
        text(x1 - 11.5f, C_Y + 18.5f, m->shotClock < 100 ? 0xFFFFFF : 0xF0C020, 252, 1, 0.5f, s + 20, 1, -1, 0);
    }
    if (show) {
        ticker(m, s, sizeof s, &team);
        text(C_X + 6, y1 + 4.5f, 0xFFFFFF, fade_in(m, 252), 1, 0.5f, s, 0, -1, 0);
    }
    /* The possession arrow, unless a "+2" stands in its place. */
    G64HudSide(-1);
    begin_rects();
    for (t = 0; t < 2; t++)
        if (m->holder == t && !plusShown[t]) {
            color(0xFFD840, 255);
            arrow(C_X + 75, C_Y + 1 + t * C_ROW + C_ROW / 2 - 0.5f, 6.0f, -1);
        }
    gDPPipeSync(glistp++);
    G64HudSide(0);
}

/* ---- Bar: a thin bar across the foot of the picture, a little above its edge. The team slabs keep to their edges;
   the clock, the period and the shot clock sit in the middle; an event shows over the middle. */
#define B_Y 224.0f
#define B_H 12.0f
static void bar(const G64HudMatch *m) {
    char s[40];
    s32 t, team, show, plusShown[2];
    f32 y1 = B_Y + B_H;
    show = ticker(m, s, sizeof s, &team);
    begin_rects();
    if (show) {
        f32 w = width(s, 1, 0.5f) + 18;
        color(0x0A0C12, fade_in(m, 225));
        round_rect(160 - w / 2, B_Y - 12, 160 + w / 2, B_Y - 1, 2.5f);
        color(team >= 0 ? m->color[team] : 0xF0C020, fade_in(m, 255));
        rect(160 - w / 2 + 2, B_Y - 2.5f, 160 + w / 2 - 2, B_Y - 1.25f);
    }
    /* 0 to 320 stretches over a widened picture (gfx_dl.c, stretch_to_frame). */
    grad(0, B_Y, 320, y1, 0x2A2F3A, 0x0A0C12, 240, 6);
    color(0xE0E4F0, 255);
    rect(0, B_Y, 320, B_Y + 0.75f);
    for (t = 0; t < 2; t++) {
        G64HudSide(t ? 1 : -1);
        color(slab(m, t), 255);
        if (t == 0)
            slant(0, B_Y + 0.75f, 88, y1, 6);
        else
            slant(232, B_Y + 0.75f, 320, y1, -6);
        color(0x000000, 110);
        rect(t ? 234 : 62, B_Y + 2, t ? 258 : 86, y1 - 1.5f);
        pips(m, t, t ? 262 : 58, B_Y + 3.5f, 5.0f, t ? 1 : -1, 0);
    }
    G64HudSide(0);
    if (shot_shown(m)) {
        color(m->shotClock < 100 ? 0xC02020 : 0x303848, 255);
        round_rect(190, B_Y + 2, 208, y1 - 1.5f, 2.0f);
    }
    gDPPipeSync(glistp++);
    for (t = 0; t < 2; t++) {
        f32 sc = 0.5f * pop(m, t);
        text(t ? 314 : 6, B_Y + 3.5f, 0xFFFFFF, 252, 1, 0.5f, teamName[t], t ? 2 : 0, t ? 1 : -1, 0);
        bonus(m, t, t ? 262 : 58, B_Y + 4.0f, t ? 0 : 2, t ? 1 : -1);
        num_text(s + 20, m->score[t]);
        digits(t ? 246 : 74, B_Y + 5.5f - 8.0f * sc, 0xFFFFFF, sc, s + 20, 1, t ? 1 : -1, 0, 23.0f);
        plusShown[t] = plus(m, t, t ? 230 : 90, B_Y + 3.5f, t ? 2 : 0, t ? 1 : -1);
    }
    clock_text(s + 20, m->clock);
    digits(145, B_Y + 1.5f, 0xFFFFFF, 0.48f, s + 20, 1, 0, 0, 0.0f);
    text(169, B_Y + 4, 0x9AA4B8, 252, 1, 0.45f, period(m), 0, 0, 0);
    if (shot_shown(m)) {
        num_text(s + 20, (m->shotClock + 19) / 20);
        text(199, B_Y + 3.5f, 0xFFFFFF, 252, 1, 0.5f, s + 20, 1, 0, 0);
    }
    if (show) {
        ticker(m, s, sizeof s, &team);
        text(160, B_Y - 9.5f, 0xFFFFFF, fade_in(m, 252), 1, 0.5f, s, 1, 0, 0);
    }
    /* The possession arrows, unless a "+2" stands in their place. */
    begin_rects();
    for (t = 0; t < 2; t++)
        if (m->holder == t && !plusShown[t]) {
            G64HudSide(t ? 1 : -1);
            color(0xFFD840, 255);
            arrow(t ? 224 : 96, B_Y + B_H / 2 + 0.4f, 7.0f, t ? -1 : 1);
        }
    gDPPipeSync(glistp++);
    G64HudSide(0);
}

/* ---- Arcade: a block in each top corner with the team's score in the game's gold numbers, the clock between them,
   and the event in large gold letters under the clock. It covers the outer billboards' upper parts. */
static void arcade(const G64HudMatch *m) {
    char s[40];
    s32 t, team, show, dt = since(m);
    show = ticker(m, s, sizeof s, &team);
    begin_rects();
    for (t = 0; t < 2; t++) {
        f32 x0 = t ? 250 : 10, x1 = t ? 310 : 70;
        G64HudSide(t ? 1 : -1);
        color(0x000000, 255);
        round_rect(x0 - 1, 4, x1 + 1, 32, 6);
        color(slab(m, t), 255);
        round_rect(x0, 5, x1, 31, 5);
        color(0x000000, 70);
        round_rect(x0 + 3, 14, x1 - 3, 28, 3);
        pips(m, t, t ? x1 - 4 : x0 + 4, 6.5f, 5.0f, t ? -1 : 1, 0);
        if (m->holder == t) {
            color(0xFFFFFF, 240);
            round_rect(x0 + 6, 34, x1 - 6, 37, 1.5f);
        }
    }
    G64HudSide(0);
    color(0x000000, 255);
    round_rect(128, 5, 192, 31, 5);
    if (show) {
        f32 w = width(s, 0, 0.55f) + 16;
        color(0x000000, fade_in(m, 170));
        round_rect(160 - w / 2, 36, 160 + w / 2, 52, 5);
    }
    gDPPipeSync(glistp++);
    for (t = 0; t < 2; t++) {
        f32 mid = t ? 280 : 40, sc = 0.75f * pop(m, t);
        f32 nameX = mid;
        if (pip_count(m, t) == 5) {
            /* Five marks take 24 from the plate's edge: the name moves past them. */
            f32 half = width(teamName[t], 1, 0.5f) / 2;
            nameX = t ? (nameX < 279 - half ? nameX : 279 - half) : (nameX > 41 + half ? nameX : 41 + half);
        }
        text(nameX, 6.5f, 0xFFFFFF, 252, 1, 0.5f, teamName[t], 1, t ? 1 : -1, 0);
        bonus(m, t, mid, 38.5f, 1, t ? 1 : -1);
        num_text(s + 20, m->score[t]);
        digits(mid, 21 - 7.0f * sc, 0, sc, s + 20, 1, t ? 1 : -1, 1, 52.0f);
    }
    clock_text(s + 20, m->clock);
    digits(160, 7, 0, 0.6f, s + 20, 1, 0, 1, 58.0f);
    if (shot_shown(m)) {
        num_text(s + 20, (m->shotClock + 19) / 20);
        text(173, 20, m->shotClock < 100 ? 0xFF6060 : 0xFFE070, 252, 1, 0.5f, s + 20, 1, 0, 0);
        text(147, 20, 0xC0C8D8, 252, 1, 0.45f, period(m), 1, 0, 0);
    } else {
        text(160, 20, 0xC0C8D8, 252, 1, 0.45f, period(m), 1, 0, 0);
    }
    if (show) {
        /* The event's letters grow in, then stay. */
        f32 sc = 0.55f * (m->phase != G64_HOOPS_GAMEOVER && dt < 6 ? 0.6f + 0.4f * dt / 6.0f : 1.0f);
        ticker(m, s, sizeof s, &team);
        text(160, 44 - 7.0f * sc, 0xFFFFFF, fade_in(m, 252), 0, sc, s, 1, 0, 0);
    }
}

/* ---- Retro: a small gray box in the upper left with a raised edge, as an N64 game's menu. Solid colors, the small
   font for the names and the gold numbers for the scores and the clock. The event shows under it. */
static void retro(const G64HudMatch *m) {
    char s[40];
    s32 t, team, show;
    const f32 x0 = 8, y0 = 6, x1 = 134, y1 = 36;
    show = ticker(m, s, sizeof s, &team);
    G64HudSide(-1);
    begin_rects();
    color(0xE8E8F0, 255);
    rect(x0, y0, x1, y1);
    color(0x40404C, 255);
    rect(x0 + 1.5f, y0 + 1.5f, x1, y1);
    color(0x9090A0, 255);
    rect(x0 + 1.5f, y0 + 1.5f, x1 - 1.5f, y1 - 1.5f);
    color(0x202028, 255);
    rect(x0 + 3, y0 + 3, x1 - 3, y1 - 3);
    for (t = 0; t < 2; t++) {
        f32 ry = y0 + 4.5f + t * 12;
        color(slab(m, t), 255);
        rect(x0 + 5, ry + 1, x0 + 11, ry + 8);
        pips(m, t, x0 + 46, ry + 2, 5.0f, -1, 46 - (14 + width(teamName[t], 1, 0.5f) + 3));
        if (m->style && m->bonus[t]) {
            /* The sim's BONUS beside the box, on a plate of its own. */
            color(0x202028, 235);
            rect(x1 + 1.5f, ry + 0.5f, x1 + 4 + width("BONUS", 1, 0.4f) + 2.5f, ry + 9);
        }
        if (m->holder == t) {
            color(0xFFD840, 255);
            arrow(x0 + 50, ry + 4.5f, 6.0f, -1);
        }
    }
    color(0x9090A0, 255);
    rect(x0 + 79, y0 + 4, x0 + 80, y1 - 4);
    if (show) {
        f32 w = width(s, 1, 0.5f) + 10;
        color(0x202028, fade_in(m, 235));
        rect(x0, y1 + 2, x0 + w, y1 + 12);
        color(team >= 0 ? m->color[team] : 0xF0C020, fade_in(m, 255));
        rect(x0, y1 + 11, x0 + w, y1 + 12);
    }
    gDPPipeSync(glistp++);
    G64HudSide(0);
    for (t = 0; t < 2; t++) {
        f32 ry = y0 + 4.5f + t * 12;
        text(x0 + 14, ry + 2, 0xFFFFFF, 252, 1, 0.5f, teamName[t], 0, -1, 0);
        bonus(m, t, x1 + 4, ry + 2.5f, 0, -1);
        num_text(s + 20, m->score[t]);
        digits(x0 + 76, ry + 0.5f, 0, 0.5f, s + 20, 2, -1, 1, 22.0f);
    }
    clock_text(s + 20, m->clock);
    digits(x0 + 102, y0 + 5, 0, 0.45f, s + 20, 1, -1, 1, 40.0f);
    if (shot_shown(m)) {
        num_text(s + 20, (m->shotClock + 19) / 20);
        text(x0 + 102, y0 + 18, m->shotClock < 100 ? 0xFF6060 : 0xFFFFFF, 252, 1, 0.5f, s + 20, 1, -1, 0);
    } else {
        text(x0 + 102, y0 + 18, 0xC0C0D0, 252, 1, 0.45f, period(m), 1, -1, 0);
    }
    if (show) {
        ticker(m, s, sizeof s, &team);
        text(x0 + 5, y1 + 4, 0xFFFFFF, fade_in(m, 252), 1, 0.5f, s, 0, -1, 0);
    }
}

/* The plates under the board and the legend, then none until the next view. Returns 1 if it drew any. */
s32 G64HudPlates(void) {
    s32 i, n = plates;
    if (!g64ViewDraw || n == 0)
        return 0;
    begin_rects();
    for (i = 0; i < n; i++) {
        G64HudSide(plateSide[i]);
        color(0x000000, 235);
        round_rect(plateBox[i][0], plateBox[i][1], plateBox[i][2], plateBox[i][3], 3.0f);
    }
    gDPPipeSync(glistp++);
    G64HudSide(0);
    plates = 0;
    return 1;
}

void G64HudDraw(const G64HudMatch *m) {
    s32 style = G64ArenaHud();
    if (!g64ViewDraw || style == G64_HUD_OFF)
        return;
    G64HudPlates();
    /* The rectangles before a style's first side keep to the middle. */
    G64HudSide(0);
    if (style == G64_HUD_BAR)
        bar(m);
    else if (style == G64_HUD_ARCADE)
        arcade(m);
    else if (style == G64_HUD_RETRO)
        retro(m);
    else
        corner(m);
    G64HudSide(0);
    G64ArenaHudDrawn();
}

PORT_C_END
