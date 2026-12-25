/* g64coopdx: the online pause menu's styles other than the game's own (src/client/pausestyle.h). Each draws the
   pane that netplay.c fills (netplay_pause_pane) over the game's picture with ImGui's draw lists, on this machine
   only. Nothing here reads or writes the game. The rows stand where g64_pause_layout puts them: the mouse finds them
   there (netplay_pause_mouse). Each style is our own design after an era of games; none copies a real game's menu,
   font, logo or art. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "imgui.h"
#include "../gfx/gfx.h"
#include "g64launcher.h"
#include "../../../src/client/netplay.h"
#include "../../../src/client/pausestyle.h"
#include "../../../src/client/pausedeluxe.h"

namespace {

/* The game's 320 by 240 picture in the window. */
struct View {
    float ox, oy, sx, sy;
    ImVec2 at(float x, float y) const { return ImVec2(ox + x * sx, oy + y * sy); }
    float px(float v) const { return v * sy; }
};

ImU32 rgba(int r, int g, int b, float a) {
    int al = (int)(a * 255.0f + 0.5f);
    return IM_COL32(r, g, b, al < 0 ? 0 : al > 255 ? 255 : al);
}

/* The fade: how much of the box shows (0 to 1) and how much of the text (0 to 1), at the step of the game's own
   ramp (1 to 6 the box grows, 7 to 12 the text comes, 13 open, 101 to 106 the text goes, 107 to 112 the box goes). */
void fade(int ramp, float *box, float *text) {
    if (ramp >= 1 && ramp <= 6) {
        *box = ramp / 6.0f;
        *text = 0.0f;
    } else if (ramp >= 7 && ramp <= 12) {
        *box = 1.0f;
        *text = (ramp - 6) / 6.0f;
    } else if (ramp == 13) {
        *box = *text = 1.0f;
    } else if (ramp >= 101 && ramp <= 106) {
        *box = 1.0f;
        *text = 1.0f - (ramp - 100) / 6.0f;
    } else if (ramp >= 107 && ramp <= 112) {
        *box = 1.0f - (ramp - 106) / 6.0f;
        *text = 0.0f;
    } else {
        *box = *text = 0.0f;
    }
}

ImFont *big_font() {
    ImGuiIO &io = ImGui::GetIO();
    return io.Fonts->Fonts.Size > 1 ? io.Fonts->Fonts[1] : ImGui::GetFont();
}

/* Text in the big font, px high, at x (left, centered or right by align -1, 0, 1) with its middle at y. */
void text(ImDrawList *dl, float px, float x, float y, ImU32 col, const char *s, int align) {
    ImFont *f = big_font();
    ImVec2 size = f->CalcTextSizeA(px, 100000.0f, 0.0f, s);
    float left = align < 0 ? x : align == 0 ? x - size.x * 0.5f : x - size.x;
    dl->AddText(f, px, ImVec2(left, y - size.y * 0.5f), col, s);
}

float text_width(float px, const char *s) {
    return big_font()->CalcTextSizeA(px, 100000.0f, 0.0f, s).x;
}

/* Our own blocky font of 5 by 7 dots for the 8-bit style: capitals, digits and the marks the menu uses. Each row's
   bits go from left (16) to right (1). */
const char pixelChars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,'?!:-+/%()<>*=_";
const unsigned char pixelRows[][7] = {
    {0, 0, 0, 0, 0, 0, 0},
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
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
    {0, 0, 0, 0, 0, 0x0C, 0x0C}, {0, 0, 0, 0, 0x0C, 0x04, 0x08}, {0x04, 0x04, 0x08, 0, 0, 0, 0},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0, 0x04}, {0x04, 0x04, 0x04, 0x04, 0x04, 0, 0x04},
    {0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0}, {0, 0, 0, 0x1F, 0, 0, 0}, {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0},
    {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}, {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03},
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08},
    {0, 0x04, 0x15, 0x0E, 0x15, 0x04, 0}, {0, 0, 0x1F, 0, 0x1F, 0, 0}, {0, 0, 0, 0, 0, 0, 0x1F},
};

const unsigned char *pixel_glyph(char c) {
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    const char *at = strchr(pixelChars, c);
    if (c == 0 || at == NULL)
        at = strchr(pixelChars, '?');
    return pixelRows[at - pixelChars];
}

/* The width of a text in the dot font: 6 dots a letter, dot points of the picture each. */
float pixel_width(const char *s, float dot) { return (float)strlen(s) * 6.0f * dot - dot; }

/* A text in the dot font with its left at x and its middle at y, in the picture's points. */
void pixel_text(ImDrawList *dl, const View &v, float x, float y, float dot, ImU32 col, const char *s, int align) {
    float w = pixel_width(s, dot);
    float left = align < 0 ? x : align == 0 ? x - w * 0.5f : x - w;
    float top = y - 3.5f * dot;
    for (int i = 0; s[i]; i++) {
        const unsigned char *g = pixel_glyph(s[i]);
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (g[r] & (16 >> c)) {
                    float px = left + (i * 6 + c) * dot, py = top + r * dot;
                    dl->AddRectFilled(v.at(px, py), v.at(px + dot, py + dot), col);
                }
    }
}

/* A triangle that points up (dir -1) or down (1), its middle at x, y, size s in picture points. */
void arrow(ImDrawList *dl, const View &v, float x, float y, float s, int dir, ImU32 col) {
    if (dir < 0)
        dl->AddTriangleFilled(v.at(x - s, y + s * 0.5f), v.at(x + s, y + s * 0.5f), v.at(x, y - s * 0.6f), col);
    else
        dl->AddTriangleFilled(v.at(x - s, y - s * 0.5f), v.at(x, y + s * 0.6f), v.at(x + s, y - s * 0.5f), col);
}

/* Where row i's text has its middle. */
float row_y(const g64_pause_geom &g, int i) { return g.rowTop + g.rowStep * ((float)i + 0.5f); }

/* The text of a pane's title: PAUSED for the main list. */
const char *title_of(const netplay_pane &p) { return p.hasTitle ? p.title : "Paused"; }

void upper(char *out, size_t n, const char *s) {
    size_t i = 0;
    for (; s[i] && i + 1 < n; i++)
        out[i] = (s[i] >= 'a' && s[i] <= 'z') ? (char)(s[i] - 'a' + 'A') : s[i];
    out[i] = 0;
}

/* A value with marks round it when the row is chosen and left and right change it: < VALUE >. */
void value_text(char *out, size_t n, const netplay_pane &p, int i) {
    if (i == p.selected && ((p.arrows >> i) & 1))
        snprintf(out, n, "< %s >", p.values[i]);
    else
        snprintf(out, n, "%s", p.values[i]);
}

/* ---------------------------------------------------------------------------------------------------------- */
/* 8-BIT: a hard black box with a white double frame, blocky letters in four colors, a blinking arrow. The box opens
   in steps, as old machines drew one band at a time. */
void draw_pixel(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_PIXEL, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    /* The box shows in whole bands of 8 points from the top. */
    float h = g.y1 - g.y0, shown = floorf(h * box / 8.0f) * 8.0f;
    if (shown <= 0.0f)
        return;
    float y1 = g.y0 + shown;
    dl->AddRectFilled(v.at(g.x0 + 4, g.y0 + 4), v.at(g.x1 + 4, y1 + 4), rgba(0, 0, 0, 0.6f));
    dl->AddRectFilled(v.at(g.x0, g.y0), v.at(g.x1, y1), rgba(0, 0, 0, 1));
    dl->AddRect(v.at(g.x0 + 2, g.y0 + 2), v.at(g.x1 - 2, y1 - 2), rgba(252, 252, 252, 1), 0, 0, v.px(2));
    dl->AddRect(v.at(g.x0 + 6, g.y0 + 6), v.at(g.x1 - 6, y1 - 6), rgba(60, 188, 252, 1), 0, 0, v.px(1));
    /* Text appears all at once, in two steps, as palette swaps would. */
    if (tx < 0.34f)
        return;
    float a = tx < 0.67f ? 0.5f : 1.0f;
    char line[64];
    upper(line, sizeof line, title_of(p));
    pixel_text(dl, v, (g.x0 + g.x1) * 0.5f, g.titleY + 2, 1.4f, rgba(252, 216, 168, a), line, 0);
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        ImU32 col = gray ? rgba(124, 124, 124, a) : sel ? rgba(252, 252, 252, a) : rgba(60, 188, 252, a);
        upper(line, sizeof line, p.labels[i]);
        if (!p.hasValues) {
            pixel_text(dl, v, g.x0 + 30, y, 1.2f, col, line, -1);
        } else {
            char val[64], up[64];
            value_text(val, sizeof val, p, i);
            upper(up, sizeof up, val);
            float mid = (g.x0 + g.x1) * 0.5f + (g.x1 - g.x0) * 0.25f;
            /* A long name is drawn smaller where it would run into the value. */
            float room = mid - pixel_width(up, 1.0f) * 0.5f - 8.0f - (g.x0 + 26), w = pixel_width(line, 1.0f);
            pixel_text(dl, v, g.x0 + 26, y, up[0] && w > room ? room / w : 1.0f, col, line, -1);
            pixel_text(dl, v, mid, y, 1.0f,
                       sel ? rgba(252, 216, 168, a) : col, up, 0);
        }
        /* The cursor: a solid arrow that blinks. */
        if (sel && !p.blink) {
            float x = g.x0 + 16;
            dl->AddTriangleFilled(v.at(x - 4, y - 5), v.at(x - 4, y + 5), v.at(x + 3, y), rgba(252, 252, 252, a));
        }
    }
    if (p.more & 1)
        arrow(dl, v, g.x1 - 16, g.rowTop - 2, 4, -1, rgba(252, 216, 168, a));
    if (p.more & 2)
        arrow(dl, v, g.x1 - 16, g.rowTop + g.rowStep * p.count + 4, 4, 1, rgba(252, 216, 168, a));
}

/* ---------------------------------------------------------------------------------------------------------- */
/* 16-BIT: a window of deep blue that fades to dark, a bevel of light and shadow, round corners, and a white glove
   that points at the choice. The window unrolls from its middle line. */
void glove_pointer(ImDrawList *dl, const View &v, float x, float y, float a) {
    /* A small white glove that points right: palm, cuff and finger, outlined. */
    ImU32 ink = rgba(40, 24, 24, a), white = rgba(255, 255, 255, a);
    dl->AddRectFilled(v.at(x - 9, y - 4), v.at(x - 6, y + 4), ink, v.px(1));
    dl->AddRectFilled(v.at(x - 6, y - 4.5f), v.at(x + 1, y + 4.5f), ink, v.px(2.5f));
    dl->AddRectFilled(v.at(x, y - 3), v.at(x + 8, y), ink, v.px(1.5f));
    dl->AddRectFilled(v.at(x - 8.4f, y - 3.4f), v.at(x - 6.6f, y + 3.4f), rgba(200, 200, 220, a));
    dl->AddRectFilled(v.at(x - 5.4f, y - 3.9f), v.at(x + 0.6f, y + 3.9f), white, v.px(2));
    dl->AddRectFilled(v.at(x + 0.4f, y - 2.4f), v.at(x + 7.4f, y - 0.6f), white, v.px(1));
    dl->AddLine(v.at(x - 4, y + 1.5f), v.at(x, y + 1.5f), ink, v.px(0.6f));
}

void draw_sixteen(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_SIXTEEN, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    float mid = (g.y0 + g.y1) * 0.5f, half = (g.y1 - g.y0) * 0.5f * box;
    float y0 = mid - half, y1 = mid + half, r = v.px(5);
    dl->AddRectFilled(v.at(g.x0 + 3, y0 + 3), v.at(g.x1 + 3, y1 + 3), rgba(0, 0, 0, 0.45f), r);
    dl->AddRectFilled(v.at(g.x0, y0), v.at(g.x1, y1), rgba(232, 232, 240, 1), r);
    dl->AddRectFilledMultiColor(v.at(g.x0 + 3, y0 + 3), v.at(g.x1 - 3, y1 - 3), rgba(40, 72, 200, 1),
                                rgba(40, 72, 200, 1), rgba(8, 16, 72, 1), rgba(8, 16, 72, 1));
    dl->AddRect(v.at(g.x0 + 1.5f, y0 + 1.5f), v.at(g.x1 - 1.5f, y1 - 1.5f), rgba(120, 120, 150, 1), r, 0, v.px(1));
    if (tx <= 0.0f || box < 1.0f)
        return;
    /* The title on its own strip, with a line under it. */
    float a = tx;
    text(dl, v.px(12), v.at((g.x0 + g.x1) * 0.5f + 0.6f, g.titleY + 0.6f).x, v.at(0, g.titleY + 0.6f).y,
         rgba(0, 0, 40, a), title_of(p), 0);
    text(dl, v.px(12), v.at((g.x0 + g.x1) * 0.5f, 0).x, v.at(0, g.titleY).y, rgba(255, 240, 160, a), title_of(p), 0);
    dl->AddLine(v.at(g.x0 + 10, g.rowTop - 4), v.at(g.x1 - 10, g.rowTop - 4), rgba(160, 180, 255, a * 0.6f), v.px(1));
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        ImU32 col = gray ? rgba(120, 130, 170, a) : rgba(255, 255, 255, a);
        float tsz = v.px(p.hasValues ? 9.5f : 11);
        /* A drop shadow under each line, as old consoles' fonts had. */
        text(dl, tsz, v.at(g.x0 + 24.6f, 0).x, v.at(0, y + 0.6f).y, rgba(0, 0, 30, a), p.labels[i], -1);
        text(dl, tsz, v.at(g.x0 + 24, 0).x, v.at(0, y).y, col, p.labels[i], -1);
        if (p.hasValues && p.values[i][0]) {
            char val[64];
            value_text(val, sizeof val, p, i);
            float x = (g.x0 + g.x1) * 0.5f + (g.x1 - g.x0) * 0.25f;
            text(dl, tsz, v.at(x, 0).x, v.at(0, y).y, sel ? rgba(255, 240, 160, a) : col, val, 0);
        }
        if (sel)
            glove_pointer(dl, v, g.x0 + 15 + (p.blink ? 1.0f : 0.0f), y, a);
    }
    if (p.more & 1)
        arrow(dl, v, g.x1 - 12, g.rowTop - 1, 3.5f, -1, rgba(255, 240, 160, a));
    if (p.more & 2)
        arrow(dl, v, g.x1 - 12, g.rowTop + g.rowStep * p.count + 3, 3.5f, 1, rgba(255, 240, 160, a));
}

/* ---------------------------------------------------------------------------------------------------------- */
/* POLYGON: a slab in early 3D's way: a tilted box with flat-shaded faces, chrome edges in a gradient, a spinning
   gem at the choice, and a slab that swings in from the side. */
void gem(ImDrawList *dl, const View &v, float x, float y, float s, float turn, float a) {
    /* A diamond seen from the side, turning about its vertical axis: its width follows the cosine. */
    float w = fabsf(cosf(turn)) * s + 0.8f;
    ImVec2 top = v.at(x, y - s), bot = v.at(x, y + s), l = v.at(x - w, y), r = v.at(x + w, y);
    dl->AddTriangleFilled(top, l, r, rgba(120, 255, 200, a));
    dl->AddTriangleFilled(l, bot, r, rgba(20, 140, 100, a));
    dl->AddLine(l, r, rgba(255, 255, 255, a), v.px(0.6f));
}

void draw_polygon(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_POLYGON, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    /* The slab swings in: its far edge leans while it opens, by a shear that goes to 0. */
    float lean = (1.0f - box) * 40.0f, slope = 6.0f;
    ImVec2 q[4] = {v.at(g.x0 + lean, g.y0 - slope), v.at(g.x1 + lean * 0.3f, g.y0 + slope * 0.2f),
                   v.at(g.x1, g.y1 + slope * 0.2f), v.at(g.x0, g.y1 - slope)};
    float a = box;
    ImVec2 depth = ImVec2(v.px(5), v.px(5));
    ImVec2 back[4];
    for (int k = 0; k < 4; k++)
        back[k] = ImVec2(q[k].x + depth.x, q[k].y + depth.y);
    dl->AddQuadFilled(back[0], back[1], back[2], back[3], rgba(20, 10, 40, a * 0.8f));
    dl->AddQuadFilled(q[1], back[1], back[2], q[2], rgba(60, 30, 110, a));
    dl->AddQuadFilled(q[3], q[2], back[2], back[3], rgba(40, 20, 80, a));
    dl->AddQuadFilled(q[0], q[1], q[2], q[3], rgba(90, 50, 170, a * 0.92f));
    /* Chrome: a bright edge with a darker band under it. */
    for (int k = 0; k < 4; k++) {
        ImU32 c = k % 2 ? rgba(255, 255, 255, a) : rgba(170, 200, 255, a);
        dl->AddLine(q[k], q[(k + 1) % 4], c, v.px(2.2f));
    }
    if (tx <= 0.0f)
        return;
    float t = (float)ImGui::GetTime();
    text(dl, v.px(14), v.at((g.x0 + g.x1) * 0.5f + 1, 0).x, v.at(0, g.titleY + 1).y, rgba(20, 0, 50, tx),
         title_of(p), 0);
    text(dl, v.px(14), v.at((g.x0 + g.x1) * 0.5f, 0).x, v.at(0, g.titleY).y, rgba(255, 210, 60, tx), title_of(p), 0);
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        if (sel) {
            /* A band of light under the choice, brightest at its middle. */
            ImVec2 a0 = v.at(g.x0 + 8, y - g.rowStep * 0.45f), a1 = v.at(g.x1 - 8, y + g.rowStep * 0.45f);
            ImVec2 m = ImVec2((a0.x + a1.x) * 0.5f, a1.y);
            dl->AddRectFilledMultiColor(a0, ImVec2(m.x, a1.y), rgba(255, 210, 60, 0), rgba(255, 210, 60, tx * 0.45f),
                                        rgba(255, 210, 60, tx * 0.45f), rgba(255, 210, 60, 0));
            dl->AddRectFilledMultiColor(ImVec2(m.x, a0.y), a1, rgba(255, 210, 60, tx * 0.45f), rgba(255, 210, 60, 0),
                                        rgba(255, 210, 60, 0), rgba(255, 210, 60, tx * 0.45f));
            gem(dl, v, g.x0 + 16, y, 5, t * 3.0f, tx);
        }
        ImU32 col = gray ? rgba(140, 120, 170, tx) : sel ? rgba(255, 255, 255, tx) : rgba(210, 200, 255, tx);
        float tsz = v.px(p.hasValues ? 10 : 12);
        text(dl, tsz, v.at(g.x0 + 28, 0).x, v.at(0, y).y, col, p.labels[i], -1);
        if (p.hasValues && p.values[i][0]) {
            char val[64];
            value_text(val, sizeof val, p, i);
            text(dl, tsz, v.at((g.x0 + g.x1) * 0.5f + (g.x1 - g.x0) * 0.25f, 0).x, v.at(0, y).y,
                 sel ? rgba(255, 210, 60, tx) : col, val, 0);
        }
    }
    if (p.more & 1)
        arrow(dl, v, g.x1 - 14, g.rowTop - 1, 4, -1, rgba(255, 210, 60, tx));
    if (p.more & 2)
        arrow(dl, v, g.x1 - 14, g.rowTop + g.rowStep * p.count + 3, 4, 1, rgba(255, 210, 60, tx));
}

/* ---------------------------------------------------------------------------------------------------------- */
/* MODERN: the picture dims; a dark card at the left with a thin accent line, large clean type, a pill behind the
   choice and a slim scroll bar. The card slides in from the left. */
void draw_modern(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_MODERN, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    float ease = 1.0f - (1.0f - box) * (1.0f - box) * (1.0f - box);
    float shift = (1.0f - ease) * -60.0f;
    /* The dim over the picture. */
    dl->AddRectFilled(v.at(-200, -20), v.at(520, 260), rgba(0, 0, 0, 0.35f * ease));
    ImVec2 c0 = v.at(g.x0 + shift, g.y0), c1 = v.at(g.x1 + shift, g.y1);
    dl->AddRectFilled(c0, c1, rgba(18, 20, 26, 0.92f * ease), v.px(8));
    dl->AddRectFilled(v.at(g.x0 + shift + 14, g.y0 + 30), v.at(g.x0 + shift + 34, g.y0 + 31.2f),
                      rgba(80, 200, 255, ease));
    if (tx <= 0.0f)
        return;
    const char *title = title_of(p);
    text(dl, v.px(13), v.at(g.x0 + shift + 14, 0).x, v.at(0, g.titleY - 2).y, rgba(245, 247, 250, tx), title, -1);
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        if (sel)
            dl->AddRectFilled(v.at(g.x0 + shift + 8, y - g.rowStep * 0.42f),
                              v.at(g.x1 + shift - 8, y + g.rowStep * 0.42f), rgba(245, 247, 250, tx * 0.95f),
                              v.px(g.rowStep * 0.42f));
        ImU32 col = sel ? rgba(18, 20, 26, tx) : gray ? rgba(110, 115, 125, tx) : rgba(210, 214, 222, tx);
        float tsz = v.px(p.hasValues ? 9.5f : 10.5f);
        text(dl, tsz, v.at(g.x0 + shift + 16, 0).x, v.at(0, y).y, col, p.labels[i], -1);
        if (p.hasValues && p.values[i][0]) {
            char val[64];
            value_text(val, sizeof val, p, i);
            text(dl, tsz, v.at((g.x0 + g.x1) * 0.5f + (g.x1 - g.x0) * 0.25f + shift, 0).x, v.at(0, y).y,
                 sel ? rgba(0, 120, 200, tx) : rgba(140, 200, 240, tx), val, 0);
        }
    }
    /* The scroll bar: the shown part of the list on a thin track. */
    if (p.more && p.total > 0) {
        float top = g.rowTop, len = g.rowStep * p.count, x = g.x1 + shift - 4;
        dl->AddRectFilled(v.at(x - 1, top), v.at(x + 1, top + len), rgba(255, 255, 255, 0.15f * tx), v.px(1));
        float a0 = top + len * p.first / p.total, a1 = top + len * (p.first + p.count) / p.total;
        dl->AddRectFilled(v.at(x - 1, a0), v.at(x + 1, a1), rgba(80, 200, 255, tx), v.px(1));
        if (p.more & 1)
            arrow(dl, v, x, top - 5, 2.5f, -1, rgba(80, 200, 255, tx));
        if (p.more & 2)
            arrow(dl, v, x, top + len + 5, 2.5f, 1, rgba(80, 200, 255, tx));
    }
    /* The buttons at the card's foot, as icons: a ring for A and a cross for B. */
    float fy = g.y1 - 7, fx = g.x0 + shift + 16;
    dl->AddCircle(v.at(fx, fy), v.px(3), rgba(80, 200, 255, tx * 0.8f), 16, v.px(1));
    dl->AddLine(v.at(fx + 10, fy - 2.5f), v.at(fx + 15, fy + 2.5f), rgba(210, 214, 222, tx * 0.8f), v.px(1));
    dl->AddLine(v.at(fx + 15, fy - 2.5f), v.at(fx + 10, fy + 2.5f), rgba(210, 214, 222, tx * 0.8f), v.px(1));
}

/* ---------------------------------------------------------------------------------------------------------- */
/* FUTURE: a holographic panel: a cyan glow, a grid that drifts, scan lines, corner brackets, a bracket round the
   choice and a flicker as it comes and goes. */
void brackets(ImDrawList *dl, const View &v, float x0, float y0, float x1, float y1, float s, ImU32 c, float th) {
    dl->AddLine(v.at(x0, y0), v.at(x0 + s, y0), c, th);
    dl->AddLine(v.at(x0, y0), v.at(x0, y0 + s), c, th);
    dl->AddLine(v.at(x1, y0), v.at(x1 - s, y0), c, th);
    dl->AddLine(v.at(x1, y0), v.at(x1, y0 + s), c, th);
    dl->AddLine(v.at(x0, y1), v.at(x0 + s, y1), c, th);
    dl->AddLine(v.at(x0, y1), v.at(x0, y1 - s), c, th);
    dl->AddLine(v.at(x1, y1), v.at(x1 - s, y1), c, th);
    dl->AddLine(v.at(x1, y1), v.at(x1, y1 - s), c, th);
}

void draw_future(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_FUTURE, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    float t = (float)ImGui::GetTime();
    /* A flicker while it opens and closes: every other step is fainter. */
    float a = box * ((ramp % 2 && box < 1.0f) ? 0.5f : 1.0f);
    float w = (g.x1 - g.x0) * box, cx = (g.x0 + g.x1) * 0.5f, x0 = cx - w * 0.5f, x1 = cx + w * 0.5f;
    for (int k = 3; k >= 1; k--)
        dl->AddRect(v.at(x0 - k * 2, g.y0 - k * 2), v.at(x1 + k * 2, g.y1 + k * 2), rgba(0, 220, 255, a * 0.08f * k),
                    v.px(4), 0, v.px(2));
    dl->AddRectFilled(v.at(x0, g.y0), v.at(x1, g.y1), rgba(0, 18, 32, a * 0.8f), v.px(3));
    /* The grid drifts down, a point every few frames. */
    float drift = fmodf(t * 6.0f, 12.0f);
    for (float gy = g.y0 + drift; gy < g.y1; gy += 12.0f)
        dl->AddLine(v.at(x0, gy), v.at(x1, gy), rgba(0, 220, 255, a * 0.08f), v.px(0.5f));
    for (float gx = x0 + 6; gx < x1; gx += 12.0f)
        dl->AddLine(v.at(gx, g.y0), v.at(gx, g.y1), rgba(0, 220, 255, a * 0.06f), v.px(0.5f));
    /* Scan lines over all. */
    for (float sy = g.y0; sy < g.y1; sy += 2.0f)
        dl->AddLine(v.at(x0, sy), v.at(x1, sy), rgba(0, 0, 0, a * 0.18f), v.px(0.5f));
    brackets(dl, v, x0, g.y0, x1, g.y1, 10, rgba(0, 240, 255, a), v.px(1.5f));
    if (tx <= 0.0f || box < 1.0f)
        return;
    char line[64];
    upper(line, sizeof line, title_of(p));
    text(dl, v.px(12), v.at(cx, 0).x, v.at(0, g.titleY).y, rgba(0, 240, 255, tx), line, 0);
    dl->AddLine(v.at(x0 + 12, g.titleY + 8), v.at(x1 - 12, g.titleY + 8), rgba(255, 60, 200, tx * 0.7f), v.px(0.8f));
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        if (sel) {
            float glow = 0.6f + 0.4f * sinf(t * 6.0f);
            brackets(dl, v, x0 + 8, y - g.rowStep * 0.45f, x1 - 8, y + g.rowStep * 0.45f, 4,
                     rgba(255, 60, 200, tx * glow), v.px(1.2f));
            dl->AddRectFilled(v.at(x0 + 9, y - g.rowStep * 0.44f), v.at(x1 - 9, y + g.rowStep * 0.44f),
                              rgba(255, 60, 200, tx * 0.12f));
        }
        upper(line, sizeof line, p.labels[i]);
        ImU32 col = gray ? rgba(40, 100, 120, tx) : sel ? rgba(255, 255, 255, tx) : rgba(120, 230, 255, tx);
        float tsz = v.px(p.hasValues ? 9 : 10);
        text(dl, tsz, v.at(x0 + 18, 0).x, v.at(0, y).y, col, line, -1);
        if (p.hasValues && p.values[i][0]) {
            char val[64], up[64];
            value_text(val, sizeof val, p, i);
            upper(up, sizeof up, val);
            text(dl, tsz, v.at(cx + (x1 - x0) * 0.25f, 0).x, v.at(0, y).y,
                 sel ? rgba(255, 120, 220, tx) : col, up, 0);
        }
    }
    if (p.more & 1)
        arrow(dl, v, x1 - 12, g.rowTop - 1, 3, -1, rgba(0, 240, 255, tx));
    if (p.more & 2)
        arrow(dl, v, x1 - 12, g.rowTop + g.rowStep * p.count + 3, 3, 1, rgba(0, 240, 255, tx));
}

/* ---------------------------------------------------------------------------------------------------------- */
/* DELUXE: everything at once, in a slot machine. A gold cabinet with chasing bulbs, three reels that spin on every
   pick, a lever, beacons, a counter of coins, and a show of rays, fireworks and raining coins for a win. With them
   sparkles, a header with badges, a fake assistant box, meters that mean nothing, a badge on every hub row and a
   ticker of slogans. A show flashes the whole picture once, at its start. */
ImU32 rainbow(float h, float a) {
    float r = 0.5f + 0.5f * sinf(h), g = 0.5f + 0.5f * sinf(h + 2.094f), b = 0.5f + 0.5f * sinf(h + 4.189f);
    return rgba((int)(r * 255), (int)(g * 255), (int)(b * 255), a);
}

void sparkle(ImDrawList *dl, const View &v, float x, float y, float s, ImU32 c) {
    dl->AddLine(v.at(x - s, y), v.at(x + s, y), c, v.px(0.8f));
    dl->AddLine(v.at(x, y - s), v.at(x, y + s), c, v.px(0.8f));
    dl->AddLine(v.at(x - s * 0.5f, y - s * 0.5f), v.at(x + s * 0.5f, y + s * 0.5f), c, v.px(0.5f));
    dl->AddLine(v.at(x + s * 0.5f, y - s * 0.5f), v.at(x - s * 0.5f, y + s * 0.5f), c, v.px(0.5f));
}

void pill(ImDrawList *dl, const View &v, float x, float y, const char *s, ImU32 fill, ImU32 ink, float px) {
    float w = text_width(v.px(px), s) / v.sy + 6;
    dl->AddRectFilled(v.at(x, y - px * 0.65f), v.at(x + w, y + px * 0.65f), fill, v.px(px * 0.65f));
    text(dl, v.px(px), v.at(x + 3, 0).x, v.at(0, y).y, ink, s, -1);
}

/* A number from 0 to 1 that stays the same for the same n. */
float chance(unsigned n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return (float)(n & 0xFFFFu) / 65535.0f;
}

/* A coin that turns about its upright axis. */
void coin(ImDrawList *dl, const View &v, float x, float y, float r, float turn, float a) {
    float w = fabsf(cosf(turn)) * r + r * 0.12f;
    dl->AddEllipseFilled(v.at(x, y), v.px(w + 0.7f), v.px(r + 0.7f), rgba(120, 70, 0, a));
    dl->AddEllipseFilled(v.at(x, y), v.px(w), v.px(r), rgba(255, 200, 30, a));
    dl->AddEllipseFilled(v.at(x - w * 0.2f, y - r * 0.2f), v.px(w * 0.55f), v.px(r * 0.55f), rgba(255, 240, 150, a));
}

/* A reel's symbol (pauseslots.h) with its middle at x, y, s points from its middle to its edge. */
void slot_symbol(ImDrawList *dl, const View &v, int symbol, float x, float y, float s, float a) {
    switch (symbol) {
    case G64_SLOT_SEVEN:
        for (int pass = 0; pass < 2; pass++) {
            float o = pass ? 0.0f : 0.14f * s;
            ImU32 c = pass ? rgba(235, 20, 45, a) : rgba(60, 0, 10, a);
            dl->AddQuadFilled(v.at(x - 0.7f * s - o, y - 0.85f * s - o), v.at(x + 0.75f * s + o, y - 0.85f * s - o),
                              v.at(x + 0.75f * s + o, y - 0.4f * s + o), v.at(x - 0.7f * s - o, y - 0.4f * s + o), c);
            dl->AddQuadFilled(v.at(x + 0.75f * s + o, y - 0.6f * s), v.at(x + 0.1f * s + o, y + 0.88f * s + o),
                              v.at(x - 0.45f * s - o, y + 0.88f * s + o), v.at(x + 0.2f * s - o, y - 0.6f * s), c);
        }
        dl->AddLine(v.at(x - 0.55f * s, y - 0.7f * s), v.at(x + 0.55f * s, y - 0.7f * s), rgba(255, 170, 170, a),
                    v.px(0.1f * s));
        break;
    case G64_SLOT_CHERRY:
        dl->AddLine(v.at(x + 0.15f * s, y - 0.85f * s), v.at(x - 0.4f * s, y + 0.3f * s), rgba(40, 150, 40, a),
                    v.px(0.14f * s));
        dl->AddLine(v.at(x + 0.15f * s, y - 0.85f * s), v.at(x + 0.45f * s, y + 0.35f * s), rgba(40, 150, 40, a),
                    v.px(0.14f * s));
        dl->AddCircleFilled(v.at(x - 0.42f * s, y + 0.42f * s), v.px(0.44f * s), rgba(90, 0, 20, a), 16);
        dl->AddCircleFilled(v.at(x + 0.45f * s, y + 0.48f * s), v.px(0.44f * s), rgba(90, 0, 20, a), 16);
        dl->AddCircleFilled(v.at(x - 0.42f * s, y + 0.42f * s), v.px(0.36f * s), rgba(225, 20, 60, a), 16);
        dl->AddCircleFilled(v.at(x + 0.45f * s, y + 0.48f * s), v.px(0.36f * s), rgba(225, 20, 60, a), 16);
        dl->AddCircleFilled(v.at(x - 0.52f * s, y + 0.3f * s), v.px(0.1f * s), rgba(255, 220, 220, a), 8);
        dl->AddCircleFilled(v.at(x + 0.35f * s, y + 0.36f * s), v.px(0.1f * s), rgba(255, 220, 220, a), 8);
        break;
    case G64_SLOT_BELL:
        dl->AddCircleFilled(v.at(x, y - 0.8f * s), v.px(0.14f * s), rgba(150, 90, 0, a), 8);
        dl->AddCircleFilled(v.at(x, y + 0.66f * s), v.px(0.2f * s), rgba(150, 90, 0, a), 10);
        dl->AddCircleFilled(v.at(x, y - 0.22f * s), v.px(0.52f * s), rgba(250, 190, 20, a), 18);
        dl->AddQuadFilled(v.at(x - 0.52f * s, y - 0.22f * s), v.at(x + 0.52f * s, y - 0.22f * s),
                          v.at(x + 0.8f * s, y + 0.5f * s), v.at(x - 0.8f * s, y + 0.5f * s), rgba(250, 190, 20, a));
        dl->AddLine(v.at(x - 0.8f * s, y + 0.5f * s), v.at(x + 0.8f * s, y + 0.5f * s), rgba(150, 90, 0, a),
                    v.px(0.16f * s));
        dl->AddLine(v.at(x - 0.25f * s, y - 0.45f * s), v.at(x - 0.42f * s, y + 0.25f * s), rgba(255, 245, 180, a),
                    v.px(0.12f * s));
        break;
    case G64_SLOT_DIAMOND:
        dl->AddQuadFilled(v.at(x - 0.45f * s, y - 0.65f * s), v.at(x + 0.45f * s, y - 0.65f * s),
                          v.at(x + 0.85f * s, y - 0.15f * s), v.at(x - 0.85f * s, y - 0.15f * s), rgba(150, 240, 255, a));
        dl->AddTriangleFilled(v.at(x - 0.85f * s, y - 0.15f * s), v.at(x + 0.85f * s, y - 0.15f * s),
                              v.at(x, y + 0.85f * s), rgba(30, 150, 230, a));
        dl->AddTriangleFilled(v.at(x - 0.3f * s, y - 0.15f * s), v.at(x + 0.3f * s, y - 0.15f * s),
                              v.at(x, y + 0.85f * s), rgba(90, 200, 255, a));
        dl->AddLine(v.at(x - 0.85f * s, y - 0.15f * s), v.at(x + 0.85f * s, y - 0.15f * s), rgba(255, 255, 255, a),
                    v.px(0.07f * s));
        break;
    case G64_SLOT_STAR:
        for (int k = 0; k < 5; k++) {
            float a0 = -1.5708f + k * 1.25664f, a1 = a0 + 0.62832f, a2 = a0 - 0.62832f;
            ImVec2 tip = v.at(x + cosf(a0) * 0.92f * s, y + sinf(a0) * 0.92f * s);
            ImVec2 in1 = v.at(x + cosf(a1) * 0.4f * s, y + sinf(a1) * 0.4f * s);
            ImVec2 in2 = v.at(x + cosf(a2) * 0.4f * s, y + sinf(a2) * 0.4f * s);
            dl->AddTriangleFilled(tip, in1, v.at(x, y), rgba(255, 225, 40, a));
            dl->AddTriangleFilled(tip, v.at(x, y), in2, rgba(240, 150, 0, a));
        }
        break;
    default:
        dl->AddCircleFilled(v.at(x, y), v.px(0.8f * s), rgba(10, 30, 110, a), 20);
        dl->AddCircleFilled(v.at(x, y), v.px(0.72f * s), rgba(50, 120, 255, a), 20);
        dl->AddCircle(v.at(x, y), v.px(0.45f * s), rgba(255, 230, 60, a), 16, v.px(0.16f * s));
        dl->AddCircleFilled(v.at(x - 0.3f * s, y - 0.3f * s), v.px(0.18f * s), rgba(255, 255, 255, a), 8);
        break;
    }
}

/* A digit of seven bars, w wide and h high from x, y. */
void seven_bars(ImDrawList *dl, const View &v, float x, float y, float w, float h, int digit, ImU32 on, ImU32 off) {
    static const unsigned char bars[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    float m = y + h * 0.5f, th = v.px(h * 0.12f);
    const float seg[7][4] = {{x, y, x + w, y},     {x + w, y, x + w, m}, {x + w, m, x + w, y + h}, {x, y + h, x + w, y + h},
                             {x, m, x, y + h},     {x, y, x, m},         {x, m, x + w, m}};
    for (int k = 0; k < 7; k++)
        dl->AddLine(v.at(seg[k][0], seg[k][1]), v.at(seg[k][2], seg[k][3]), (bars[digit % 10] >> k) & 1 ? on : off, th);
}

/* A light bulb, lit or not. */
void bulb(ImDrawList *dl, const View &v, float x, float y, float r, bool lit, ImU32 color, float a) {
    if (lit) {
        dl->AddCircleFilled(v.at(x, y), v.px(r * 2.2f), (color & 0x00FFFFFFu) | ((ImU32)(a * 70.0f) << 24), 12);
        dl->AddCircleFilled(v.at(x, y), v.px(r), color, 10);
        dl->AddCircleFilled(v.at(x - r * 0.3f, y - r * 0.3f), v.px(r * 0.35f), rgba(255, 255, 255, a), 6);
    } else {
        dl->AddCircleFilled(v.at(x, y), v.px(r), rgba(90, 50, 10, a), 10);
    }
}

/* The three reels in their window, w wide and h high, with its middle at cx and its top at top. */
void slot_reels(ImDrawList *dl, const View &v, const g64_slots &s, float cx, float top, float t, float a) {
    const float rw = 34.0f, rh = 26.0f, gap = 4.0f, cell = 19.0f;
    float left = cx - (rw * 3 + gap * 2) * 0.5f, mid = top + rh * 0.5f;
    bool party = s.party > 0;
    dl->AddRectFilled(v.at(left - 4, top - 3), v.at(left + rw * 3 + gap * 2 + 4, top + rh + 3), rgba(40, 20, 0, a),
                      v.px(4));
    dl->AddRect(v.at(left - 4, top - 3), v.at(left + rw * 3 + gap * 2 + 4, top + rh + 3),
                party ? rainbow(t * 12, a) : rgba(255, 200, 40, a), v.px(4), 0, v.px(1.5f));
    for (int r = 0; r < G64_SLOT_REELS; r++) {
        float x0 = left + r * (rw + gap), x = x0 + rw * 0.5f;
        float f = (float)(s.pos[r] & 255) / 256.0f;
        int at = s.pos[r] >> 8;
        bool spin = s.left[r] > 0;
        float bounce = !spin && s.rest[r] < 7 ? sinf(s.rest[r] * 1.1f) * 3.0f * (1.0f - s.rest[r] / 7.0f) : 0.0f;
        dl->AddRectFilledMultiColor(v.at(x0, top), v.at(x0 + rw, mid), rgba(150, 150, 165, a), rgba(150, 150, 165, a),
                                    rgba(255, 255, 255, a), rgba(255, 255, 255, a));
        dl->AddRectFilledMultiColor(v.at(x0, mid), v.at(x0 + rw, top + rh), rgba(255, 255, 255, a),
                                    rgba(255, 255, 255, a), rgba(150, 150, 165, a), rgba(150, 150, 165, a));
        dl->PushClipRect(v.at(x0, top), v.at(x0 + rw, top + rh), true);
        for (int k = -1; k <= 2; k++) {
            float y = mid + (f - (float)k) * cell + bounce;
            int symbol = g64_slots_symbol(r, at + k);
            if (spin) {
                /* A spinning reel smears. */
                slot_symbol(dl, v, symbol, x, y - 5, 8.5f, a * 0.25f);
                slot_symbol(dl, v, symbol, x, y + 5, 8.5f, a * 0.25f);
                slot_symbol(dl, v, symbol, x, y, 8.5f, a * 0.5f);
            } else {
                float grow = party && k == 0 ? 1.0f + 0.12f * sinf(t * 14 + r) : 1.0f;
                slot_symbol(dl, v, symbol, x, y, 8.5f * grow, a);
            }
        }
        dl->PopClipRect();
        dl->AddRectFilledMultiColor(v.at(x0, top), v.at(x0 + rw, top + 6), rgba(0, 0, 0, a * 0.55f),
                                    rgba(0, 0, 0, a * 0.55f), rgba(0, 0, 0, 0), rgba(0, 0, 0, 0));
        dl->AddRectFilledMultiColor(v.at(x0, top + rh - 6), v.at(x0 + rw, top + rh), rgba(0, 0, 0, 0), rgba(0, 0, 0, 0),
                                    rgba(0, 0, 0, a * 0.55f), rgba(0, 0, 0, a * 0.55f));
        if (party)
            dl->AddRect(v.at(x0, top), v.at(x0 + rw, top + rh), rainbow(t * 10 + r * 2, a), 0, 0, v.px(1.5f));
    }
    /* The pay line, with a pointer at each end. */
    ImU32 line = party ? (((int)(t * 10) & 1) ? rgba(255, 255, 255, a) : rgba(255, 230, 0, a)) : rgba(230, 20, 40, a * 0.8f);
    float l0 = left - 3, l1 = left + rw * 3 + gap * 2 + 3;
    dl->AddLine(v.at(l0, mid), v.at(l1, mid), line, v.px(0.7f));
    dl->AddTriangleFilled(v.at(l0 - 4, mid - 3), v.at(l0 - 4, mid + 3), v.at(l0 + 1, mid), line);
    dl->AddTriangleFilled(v.at(l1 + 4, mid - 3), v.at(l1 + 4, mid + 3), v.at(l1 - 1, mid), line);
}

/* Coins thrown up from x, y: n of them over span frames, at age frames. Those with (i % of) == pick are drawn. */
void coin_fountain(ImDrawList *dl, const View &v, float x, float y, int n, int span, int age, int of, int pick,
                   float a) {
    for (int i = 0; i < n; i++) {
        if (i % of != pick)
            continue;
        float life = (float)age - (float)i * (float)span / (float)n;
        if (life < 0.0f || life > 70.0f)
            continue;
        float vx = (chance(i * 7u + 1u) - 0.5f) * 9.0f, vy = 5.0f + chance(i * 7u + 2u) * 4.5f;
        coin(dl, v, x + vx * life, y - vy * life + 0.2f * life * life, 3.2f + chance(i * 7u + 3u) * 1.6f,
             life * (0.3f + chance(i * 7u + 4u) * 0.4f), a);
    }
}

/* Coins that rain down the whole picture. */
void coin_rain(ImDrawList *dl, const View &v, int n, int age, int of, int pick, float a) {
    for (int i = 0; i < n; i++) {
        if (i % of != pick)
            continue;
        float fall = 3.0f + chance(i * 5u + 11u) * 4.0f;
        float y = fmodf((float)age * fall + chance(i * 5u + 12u) * 300.0f, 300.0f) - 30.0f;
        if ((float)age * fall + chance(i * 5u + 12u) * 300.0f < 300.0f * chance(i * 5u + 14u))
            continue;
        coin(dl, v, -40.0f + chance(i * 5u + 13u) * 400.0f, y, 3.5f + chance(i * 5u + 15u) * 2.5f,
             (float)age * (0.25f + chance(i * 5u + 16u) * 0.4f), a);
    }
}

void draw_deluxe(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_DELUXE, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    const g64_slots &s = p.slots;
    float t = (float)ImGui::GetTime();
    /* A bounce: the panel overshoots its size and settles. */
    float k = box >= 1.0f ? 1.0f : box * (1.0f + 0.35f * sinf(box * 3.14159f));
    float cx = (g.x0 + g.x1) * 0.5f, cy = (g.y0 + g.y1) * 0.5f;
    float hw = (g.x1 - g.x0) * 0.5f * k, hh = (g.y1 - g.y0) * 0.5f * k;
    float x0 = cx - hw, x1 = cx + hw, y0 = cy - hh, y1 = cy + hh;
    bool open = box >= 1.0f && tx > 0.0f;
    /* The win's show: 1 a pair, 2 three alike, 3 three sevens. */
    int show = open && s.party > 0 ? s.win : 0;
    float sa = show ? tx * (s.party < 20 ? s.party / 20.0f : 1.0f) : 0.0f;
    if (show >= G64_SLOT_THREE) {
        /* Behind the machine: the picture dims, rays turn, fireworks burst and coins rain. */
        dl->AddRectFilled(v.at(-200, -20), v.at(520, 260), rgba(10, 0, 30, sa * 0.45f));
        for (int r = 0; r < 14; r++) {
            float a0 = t * 0.9f + r * 0.4488f, a1 = a0 + 0.2244f;
            dl->AddTriangleFilled(v.at(cx, cy), v.at(cx + cosf(a0) * 420, cy + sinf(a0) * 420),
                                  v.at(cx + cosf(a1) * 420, cy + sinf(a1) * 420),
                                  show == G64_SLOT_SEVENS ? rainbow(t * 3 + r, sa * 0.42f) : rgba(255, 210, 60, sa * 0.32f));
        }
        if (show == G64_SLOT_SEVENS)
            for (int b = 0; b < 6; b++) {
                int cycle = (s.age + b * 9) / 36, at = (s.age + b * 9) % 36;
                float fx = chance(b * 31u + cycle * 7u) * 320.0f, fy = 20.0f + chance(b * 37u + cycle * 11u) * 200.0f;
                float rad = 6.0f + at * 1.6f, fa = sa * (1.0f - at / 36.0f);
                for (int q = 0; q < 14; q++) {
                    float an = q * 0.4488f + b;
                    dl->AddLine(v.at(fx + cosf(an) * rad * 0.55f, fy + sinf(an) * rad * 0.55f + at * at * 0.02f),
                                v.at(fx + cosf(an) * rad, fy + sinf(an) * rad + at * at * 0.02f),
                                rainbow(b * 1.3f + q * 0.2f, fa), v.px(1.4f));
                }
            }
        coin_rain(dl, v, show == G64_SLOT_SEVENS ? 90 : 36, s.age, 4, 0, sa);
        coin_rain(dl, v, show == G64_SLOT_SEVENS ? 90 : 36, s.age, 4, 1, sa);
        coin_rain(dl, v, show == G64_SLOT_SEVENS ? 90 : 36, s.age, 4, 2, sa);
    }
    /* Side panels that nobody asked for, where the picture has room for them. */
    bool sides = x0 >= 58.0f && p.count >= 4;
    if (box >= 1.0f && sides) {
        dl->AddRectFilled(v.at(x0 - 56, y0 + 10), v.at(x0 - 4, y0 + 92), rgba(30, 0, 60, 0.8f), v.px(6));
        dl->AddRect(v.at(x0 - 56, y0 + 10), v.at(x0 - 4, y0 + 92), rainbow(t * 2 + 1, 1), v.px(6), 0, v.px(1));
        dl->AddRectFilled(v.at(x1 + 4, y0 + 10), v.at(x1 + 56, y0 + 92), rgba(30, 0, 60, 0.8f), v.px(6));
        dl->AddRect(v.at(x1 + 4, y0 + 10), v.at(x1 + 56, y0 + 92), rainbow(t * 2 + 3, 1), v.px(6), 0, v.px(1));
    }
    /* The lever at the machine's right side: it comes down with a pull and swings back. */
    if (box >= 1.0f) {
        float pull = s.lever < 4 ? s.lever / 4.0f : s.lever < 16 ? 1.0f - (s.lever - 4) / 12.0f : 0.0f;
        float px = x1 + 8, py = y1 - 30, ang = pull * 2.3f, len = 34.0f;
        float kx = px + 2 + sinf(ang) * len * 0.3f, ky = py - cosf(ang) * len;
        dl->AddRectFilled(v.at(x1 + 3, y1 - 44), v.at(x1 + 13, y1 - 16), rgba(120, 80, 0, box), v.px(3));
        dl->AddRectFilled(v.at(x1 + 4, y1 - 43), v.at(x1 + 12, y1 - 17), rgba(255, 205, 50, box), v.px(3));
        dl->AddRectFilled(v.at(x1 + 6.5f, y1 - 40), v.at(x1 + 9.5f, y1 - 20), rgba(30, 10, 0, box), v.px(1.5f));
        dl->AddLine(v.at(px, py), v.at(kx, ky), rgba(70, 70, 80, box), v.px(3.4f));
        dl->AddLine(v.at(px - 0.5f, py), v.at(kx - 0.5f, ky), rgba(230, 230, 240, box), v.px(1.4f));
        dl->AddCircleFilled(v.at(kx, ky), v.px(5.2f), rgba(90, 0, 10, box), 16);
        dl->AddCircleFilled(v.at(kx, ky), v.px(4.4f), rgba(235, 25, 45, box), 16);
        dl->AddCircleFilled(v.at(kx - 1.4f, ky - 1.4f), v.px(1.3f), rgba(255, 200, 200, box), 8);
    }
    /* Two beacons on the machine's top. They turn during a show. */
    for (int b = 0; b < 2; b++) {
        float bx = b ? x1 - 26 : x0 + 26, by = y0 - 2;
        float lit = show ? 0.5f + 0.5f * sinf(t * 9 + b * 3.14159f) : 0.15f;
        if (show >= G64_SLOT_THREE) {
            float an = t * 5 + b * 3.14159f;
            for (int side = 0; side < 2; side++) {
                float a0 = an + side * 3.14159f;
                dl->AddTriangleFilled(v.at(bx, by - 3), v.at(bx + cosf(a0 - 0.22f) * 70, by - 3 + sinf(a0 - 0.22f) * 70),
                                      v.at(bx + cosf(a0 + 0.22f) * 70, by - 3 + sinf(a0 + 0.22f) * 70),
                                      rgba(255, 60, 40, sa * 0.3f));
            }
        }
        dl->PushClipRect(v.at(bx - 9, by - 12), v.at(bx + 9, by), true);
        dl->AddCircleFilled(v.at(bx, by), v.px(7.5f), rgba(90, 0, 0, box), 16);
        dl->AddCircleFilled(v.at(bx, by), v.px(6.5f), rgba(130 + (int)(125 * lit), (int)(60 * lit), (int)(40 * lit), box), 16);
        dl->AddCircleFilled(v.at(bx - 2, by - 3), v.px(1.5f), rgba(255, 230, 230, box * (0.3f + 0.7f * lit)), 8);
        dl->PopClipRect();
    }
    /* The cabinet: a glow, a gold frame, a dark body, sparkles and a ring of bulbs that chase each other. */
    for (int r = 4; r >= 1; r--)
        dl->AddRect(v.at(x0 - 3 - r * 1.5f, y0 - 3 - r * 1.5f), v.at(x1 + 3 + r * 1.5f, y1 + 3 + r * 1.5f),
                    rainbow(t * 3 + r, 0.25f), v.px(10), 0, v.px(1.5f));
    dl->AddRectFilled(v.at(x0 - 3, y0 - 3), v.at(x1 + 3, y1 + 3), rgba(110, 65, 0, 1), v.px(9));
    dl->AddRectFilledMultiColor(v.at(x0 - 1.5f, y0 - 1.5f), v.at(x1 + 1.5f, y1 + 1.5f), rgba(255, 235, 120, 1),
                                rgba(250, 190, 30, 1), rgba(170, 100, 0, 1), rgba(250, 190, 30, 1));
    dl->AddRectFilledMultiColor(v.at(x0 + 5, y0 + 5), v.at(x1 - 5, y1 - 5), rgba(70, 0, 40, 0.94f), rgba(40, 0, 70, 0.94f),
                                rgba(16, 6, 34, 0.94f), rgba(40, 0, 30, 0.94f));
    dl->AddRect(v.at(x0 + 5, y0 + 5), v.at(x1 - 5, y1 - 5), rainbow(t, 0.9f), 0, 0, v.px(0.8f));
    for (int q = 0; q < 14; q++) {
        float sx = x0 + fmodf(q * 37.0f + t * 9.0f * (1 + q % 3), x1 - x0);
        float sy = y0 + fmodf(q * 53.0f + t * 4.0f, y1 - y0);
        sparkle(dl, v, sx, sy, 1.5f + (q % 3), rainbow(t * 4 + q, 0.8f));
    }
    {
        float w = x1 - x0, h = y1 - y0, round = 2 * (w + h);
        int n = (int)(round / 9.0f), step = (int)(t * (show ? 22.0f : 7.0f));
        for (int i = 0; i < n; i++) {
            float d = round * (float)i / (float)n, bx, by;
            if (d < w) {
                bx = x0 + d;
                by = y0 + 1.8f;
            } else if (d < w + h) {
                bx = x1 - 1.8f;
                by = y0 + (d - w);
            } else if (d < 2 * w + h) {
                bx = x1 - (d - w - h);
                by = y1 - 1.8f;
            } else {
                bx = x0 + 1.8f;
                by = y1 - (d - 2 * w - h);
            }
            bool lit = show ? ((i + step) & 1) != 0 : (i + step) % 3 == 0;
            bulb(dl, v, bx, by, 1.6f, lit, show ? rainbow(i * 0.7f + t * 6, box) : rgba(255, 250, 170, box), box);
        }
    }
    if (tx <= 0.0f || box < 1.0f)
        return;
    /* Coins in front of the body and behind the text: a fountain from the reels on every win. */
    if (show) {
        int n = show == G64_SLOT_SEVENS ? 160 : show == G64_SLOT_THREE ? 70 : 10;
        coin_fountain(dl, v, cx, y0 + 38, n, show == G64_SLOT_PAIR ? 6 : s.party + s.age - 60, s.age, 1, 0, sa);
        if (show >= G64_SLOT_THREE)
            coin_rain(dl, v, show == G64_SLOT_SEVENS ? 90 : 36, s.age, 4, 3, sa);
    }
    /* The header: the title in rainbow letters that wave. Three sevens put their own word there, larger. */
    char head[64];
    snprintf(head, sizeof head, "%s",
             show == G64_SLOT_SEVENS ? "JACKPOT!" : p.list == NETPLAY_PANE_MAIN ? "Pause Ultra Deluxe+" : title_of(p));
    float hpx = show == G64_SLOT_SEVENS ? 14.0f + 2.0f * sinf(t * 12) : 11.0f;
    float hx = cx - text_width(v.px(hpx), head) / v.sy * 0.5f;
    for (int i = 0; head[i]; i++) {
        char one[2] = {head[i], 0};
        float wob = sinf(t * (show ? 14 : 5) + i * 0.6f) * (show ? 2.0f : 1.2f);
        text(dl, v.px(hpx), v.at(hx + 0.7f, 0).x, v.at(0, g.titleY + wob + 0.7f).y, rgba(0, 0, 0, tx), one, -1);
        text(dl, v.px(hpx), v.at(hx, 0).x, v.at(0, g.titleY + wob).y, rainbow(t * (show ? 9 : 2) + i * 0.4f, tx), one, -1);
        hx += text_width(v.px(hpx), one) / v.sy;
    }
    if (show != G64_SLOT_SEVENS) {
        pill(dl, v, x0 + 10, y0 + 12, "v9.9.9", rgba(255, 220, 0, tx), rgba(30, 0, 50, tx), 6);
        pill(dl, v, x1 - 40, y0 + 12, "PREMIUM", rgba(255, 60, 160, tx), rgba(255, 255, 255, tx), 6);
    }
    /* The reels, the counter of coins won at their left and a block of lamps at their right. */
    float rt = y0 + 23;
    slot_reels(dl, v, s, cx, rt, t, tx);
    {
        float px0 = x0 + 10, px1 = cx - 66, pm = (px0 + px1) * 0.5f;
        /* The narrow pane has less room between its frame and the reels' pointer than the counter's full width. */
        float narrow = fminf(1.0f, (px1 - px0) / 34.0f), half = 17 * narrow;
        unsigned n = s.shown % 100000u;
        dl->AddRectFilled(v.at(pm - half, rt + 9), v.at(pm + half, rt + 24), rgba(0, 0, 0, tx * 0.85f), v.px(2));
        dl->AddRect(v.at(pm - half, rt + 9), v.at(pm + half, rt + 24), rgba(255, 200, 40, tx), v.px(2), 0, v.px(0.8f));
        for (int d = 0; d < 5; d++) {
            int digit = (int)(n % 10u);
            seven_bars(dl, v, pm + (9.5f - d * 6.2f) * narrow, rt + 12, 4.0f * narrow, 9.0f, digit,
                       rgba(255, 60, 40, tx), rgba(70, 10, 10, tx));
            n /= 10u;
        }
        coin(dl, v, pm, rt + 3, 3.6f, t * 3, tx);
        float lm = (cx + 66 + x1 - 10) * 0.5f;
        for (int i = 0; i < 6; i++) {
            bool lit = show ? ((i + (int)(t * 16)) & 1) != 0 : g64_slots_spinning(&s) ? i == (int)(t * 14) % 6 : i < s.win * 2;
            static const int hue[3][3] = {{255, 80, 80}, {255, 230, 60}, {80, 255, 120}};
            bulb(dl, v, lm - 7 + (i % 2) * 14, rt + 4 + (i / 2) * 9, 3.0f, lit,
                 rgba(hue[i / 2][0], hue[i / 2][1], hue[i / 2][2], tx), tx);
        }
    }
    /* A meter that means nothing. */
    float meter = 0.5f + 0.5f * sinf(t * 1.7f);
    dl->AddRectFilled(v.at(x0 + 12, y0 + 55), v.at(x1 - 12, y0 + 58), rgba(255, 255, 255, tx * 0.15f));
    dl->AddRectFilledMultiColor(v.at(x0 + 12, y0 + 55), v.at(x0 + 12 + (x1 - x0 - 24) * meter, y0 + 58),
                                rgba(0, 255, 180, tx), rainbow(t, tx), rainbow(t, tx), rgba(0, 255, 180, tx));
    char conf[48];
    snprintf(conf, sizeof conf, "Pause confidence: %d%%", 90 + (int)(meter * 9.9f));
    text(dl, v.px(6), v.at(cx, 0).x, v.at(0, y0 + 63.5f).y, rgba(200, 255, 230, tx), conf, 0);
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        if (sel) {
            dl->AddRectFilledMultiColor(v.at(x0 + 8, y - g.rowStep * 0.45f), v.at(x1 - 8, y + g.rowStep * 0.45f),
                                        rainbow(t * 4, tx * 0.8f), rainbow(t * 4 + 2, tx * 0.8f),
                                        rainbow(t * 4 + 4, tx * 0.8f), rainbow(t * 4 + 6, tx * 0.8f));
            coin(dl, v, x0 + 15, y, 4.0f, t * 6, tx);
            coin(dl, v, x1 - 15, y, 4.0f, t * 6 + 1.5f, tx);
        }
        ImU32 col = gray ? rgba(120, 100, 140, tx) : sel ? rgba(255, 255, 255, tx) : rgba(230, 210, 255, tx);
        float tsz = v.px(p.hasValues ? 8.5f : 10);
        char label[64];
        /* Every row of the main list is "Smart" something. */
        if (p.list == NETPLAY_PANE_MAIN && strcmp(p.labels[i], "Synergy Center") != 0)
            snprintf(label, sizeof label, "Smart %s", p.labels[i]);
        else
            snprintf(label, sizeof label, "%s", p.labels[i]);
        text(dl, tsz, v.at(x0 + 24.6f, 0).x, v.at(0, y + 0.6f).y, rgba(0, 0, 0, tx * 0.8f), label, -1);
        text(dl, tsz, v.at(x0 + 24, 0).x, v.at(0, y).y, col, label, -1);
        if (p.list == NETPLAY_PANE_MAIN && strcmp(p.labels[i], "Synergy Center") == 0)
            pill(dl, v, x1 - 44, y, "NEW!", rgba(255, 220, 0, tx), rgba(40, 0, 60, tx), 6);
        if (p.hasValues && p.values[i][0]) {
            if (p.list == NETPLAY_PANE_DELUXE_HUB) {
                pill(dl, v, x1 - 44, y, p.values[i], rgba(255, 60, 160, tx), rgba(255, 255, 255, tx), 6);
            } else {
                char val[64];
                value_text(val, sizeof val, p, i);
                text(dl, tsz, v.at(cx + (x1 - x0) * 0.25f, 0).x, v.at(0, y).y, sel ? rgba(255, 255, 0, tx) : col, val,
                     0);
            }
        }
    }
    if (p.more & 1)
        arrow(dl, v, x1 - 12, g.rowTop - 1, 3.5f, -1, rainbow(t * 5, tx));
    if (p.more & 2)
        arrow(dl, v, x1 - 12, g.rowTop + g.rowStep * p.count + 3, 3.5f, 1, rainbow(t * 5, tx));
    /* The assistant's box and the ticker at the foot. */
    float fy = y1 - 19;
    dl->AddRectFilled(v.at(x0 + 10, fy - 6), v.at(x1 - 10, fy + 6), rgba(255, 255, 255, tx * 0.12f), v.px(6));
    text(dl, v.px(7), v.at(x0 + 16, 0).x, v.at(0, fy).y, rgba(220, 200, 255, tx * 0.8f),
         "Ask the Pause Assistant anything...", -1);
    sparkle(dl, v, x1 - 18, fy, 3, rainbow(t * 6, tx));
    text(dl, v.px(6.5f), v.at(cx, 0).x, v.at(0, y1 - 8).y, rgba(255, 230, 120, tx), p.ticker, 0);
    /* What a win paid, rising from the reels, and one flash of light at its start. */
    if (show && s.age < 40) {
        char pay[16];
        snprintf(pay, sizeof pay, "+%u", g64_slots_pay(s.win));
        float py = rt + 13 - s.age * 0.5f, pa = tx * (1.0f - s.age / 40.0f), size = show == G64_SLOT_PAIR ? 12.0f : 18.0f;
        text(dl, v.px(size), v.at(cx + 1, 0).x, v.at(0, py + 1).y, rgba(60, 20, 0, pa), pay, 0);
        text(dl, v.px(size), v.at(cx, 0).x, v.at(0, py).y, rgba(255, 240, 80, pa), pay, 0);
    }
    if (show >= G64_SLOT_THREE && s.age < 8)
        dl->AddRectFilled(v.at(-200, -20), v.at(520, 260), rgba(255, 255, 220, tx * 0.3f * (1.0f - s.age / 8.0f)));
    if (!sides)
        return;
    /* The side panels' words. */
    text(dl, v.px(6.5f), v.at(x0 - 30, 0).x, v.at(0, y0 + 20).y, rgba(255, 255, 255, tx), "Trending", 0);
    text(dl, v.px(6), v.at(x0 - 30, 0).x, v.at(0, y0 + 34).y, rgba(200, 180, 255, tx), "Resume", 0);
    text(dl, v.px(6), v.at(x0 - 30, 0).x, v.at(0, y0 + 46).y, rgba(200, 180, 255, tx), "Resume 2", 0);
    text(dl, v.px(6), v.at(x0 - 30, 0).x, v.at(0, y0 + 58).y, rgba(200, 180, 255, tx), "Un-pause", 0);
    text(dl, v.px(6.5f), v.at(x1 + 30, 0).x, v.at(0, y0 + 20).y, rgba(255, 255, 255, tx), "Pause Stats", 0);
    char stat[32];
    snprintf(stat, sizeof stat, "%u frames", p.ticks);
    text(dl, v.px(6), v.at(x1 + 30, 0).x, v.at(0, y0 + 34).y, rgba(200, 180, 255, tx), stat, 0);
    text(dl, v.px(6), v.at(x1 + 30, 0).x, v.at(0, y0 + 46).y, rgba(200, 180, 255, tx), "Vibes: 11/10", 0);
    text(dl, v.px(6), v.at(x1 + 30, 0).x, v.at(0, y0 + 58).y, rgba(200, 180, 255, tx), "Synergy: yes", 0);
    for (int b = 0; b < 8; b++) {
        float hgt = 4 + 10 * (0.5f + 0.5f * sinf(t * 3 + b));
        dl->AddRectFilled(v.at(x1 + 10 + b * 5.5f, y0 + 86 - hgt), v.at(x1 + 14 + b * 5.5f, y0 + 86),
                          rainbow(t + b, tx));
    }
}

} // namespace

/* The pane of the pause menu in a style other than the game's own, over the picture. Returns 0 when there's none. */
bool g64_pause_styles_draw() {
    netplay_pane p;
    int ramp;
    if (!netplay_active() || !netplay_pause_pane(&p, &ramp))
        return false;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    GfxSceneView sv;
    View v;
    if (gfx_scene_view(&sv) && sv.frameW > 0.0f && sv.frameH > 0.0f) {
        v.ox = sv.frameX * size.x;
        v.oy = sv.frameY * size.y;
        v.sx = sv.frameW * size.x / 320.0f;
        v.sy = sv.frameH * size.y / 240.0f;
    } else {
        /* No picture yet: a 4:3 frame in the middle of the window. */
        float h = size.y, w = h * 4.0f / 3.0f;
        v.ox = (size.x - w) * 0.5f;
        v.oy = 0.0f;
        v.sx = w / 320.0f;
        v.sy = h / 240.0f;
    }
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    switch (p.style) {
    case G64_PAUSE_PIXEL: draw_pixel(dl, v, p, ramp); break;
    case G64_PAUSE_SIXTEEN: draw_sixteen(dl, v, p, ramp); break;
    case G64_PAUSE_POLYGON: draw_polygon(dl, v, p, ramp); break;
    case G64_PAUSE_MODERN: draw_modern(dl, v, p, ramp); break;
    case G64_PAUSE_FUTURE: draw_future(dl, v, p, ramp); break;
    case G64_PAUSE_DELUXE: draw_deluxe(dl, v, p, ramp); break;
    default: break;
    }
    return true;
}

bool g64_pause_styles_wanted() {
    netplay_pane p;
    int ramp;
    return netplay_active() && netplay_pause_pane(&p, &ramp);
}
