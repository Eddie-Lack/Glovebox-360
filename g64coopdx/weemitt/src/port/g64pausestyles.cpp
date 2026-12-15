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

/* A value with marks round it when the row is chosen: < VALUE >. */
void value_text(char *out, size_t n, const netplay_pane &p, int i) {
    if (i == p.selected && !((p.gray >> i) & 1) && p.list != NETPLAY_PANE_DELUXE_HUB)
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
            pixel_text(dl, v, g.x0 + 26, y, 1.0f, col, line, -1);
            char val[64], up[64];
            value_text(val, sizeof val, p, i);
            upper(up, sizeof up, val);
            pixel_text(dl, v, (g.x0 + g.x1) * 0.5f + (g.x1 - g.x0) * 0.25f, y, 1.0f,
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
/* DELUXE: everything at once. A rainbow frame that turns, a gradient that won't sit still, sparkles, a header with
   badges, a fake assistant box, meters that mean nothing, a badge on every hub row and a ticker of slogans. */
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

void draw_deluxe(ImDrawList *dl, const View &v, const netplay_pane &p, int ramp) {
    g64_pause_geom g;
    float box, tx;
    g64_pause_layout(G64_PAUSE_DELUXE, p.count, p.hasValues, &g);
    fade(ramp, &box, &tx);
    if (box <= 0.0f)
        return;
    float t = (float)ImGui::GetTime();
    /* A bounce: the panel overshoots its size and settles. */
    float k = box >= 1.0f ? 1.0f : box * (1.0f + 0.35f * sinf(box * 3.14159f));
    float cx = (g.x0 + g.x1) * 0.5f, cy = (g.y0 + g.y1) * 0.5f;
    float hw = (g.x1 - g.x0) * 0.5f * k, hh = (g.y1 - g.y0) * 0.5f * k;
    float x0 = cx - hw, x1 = cx + hw, y0 = cy - hh, y1 = cy + hh;
    /* Side panels that nobody asked for, where the picture has room for them. */
    bool sides = x0 >= 58.0f;
    if (box >= 1.0f && sides) {
        dl->AddRectFilled(v.at(x0 - 56, y0 + 10), v.at(x0 - 4, y0 + 92), rgba(30, 0, 60, 0.8f), v.px(6));
        dl->AddRect(v.at(x0 - 56, y0 + 10), v.at(x0 - 4, y0 + 92), rainbow(t * 2 + 1, 1), v.px(6), 0, v.px(1));
        dl->AddRectFilled(v.at(x1 + 4, y0 + 10), v.at(x1 + 56, y0 + 92), rgba(30, 0, 60, 0.8f), v.px(6));
        dl->AddRect(v.at(x1 + 4, y0 + 10), v.at(x1 + 56, y0 + 92), rainbow(t * 2 + 3, 1), v.px(6), 0, v.px(1));
    }
    for (int r = 4; r >= 1; r--)
        dl->AddRect(v.at(x0 - r * 1.5f, y0 - r * 1.5f), v.at(x1 + r * 1.5f, y1 + r * 1.5f), rainbow(t * 3 + r, 0.25f),
                    v.px(10), 0, v.px(1.5f));
    dl->AddRectFilledMultiColor(v.at(x0, y0), v.at(x1, y1), rainbow(t, 0.9f), rainbow(t + 1.5f, 0.9f),
                                rainbow(t + 3, 0.9f), rainbow(t + 4.5f, 0.9f));
    dl->AddRectFilled(v.at(x0 + 4, y0 + 4), v.at(x1 - 4, y1 - 4), rgba(16, 6, 34, 0.88f), v.px(8));
    for (int s = 0; s < 14; s++) {
        float sx = x0 + fmodf(s * 37.0f + t * 9.0f * (1 + s % 3), x1 - x0);
        float sy = y0 + fmodf(s * 53.0f + t * 4.0f, y1 - y0);
        sparkle(dl, v, sx, sy, 1.5f + (s % 3), rainbow(t * 4 + s, 0.8f));
    }
    if (tx <= 0.0f || box < 1.0f)
        return;
    /* The header: the title in rainbow letters, a wave under it, badges. */
    char head[64];
    snprintf(head, sizeof head, "%s", p.list == NETPLAY_PANE_MAIN ? "Pause Ultra Deluxe+" : title_of(p));
    float hx = cx - text_width(v.px(11), head) / v.sy * 0.5f;
    for (int i = 0; head[i]; i++) {
        char one[2] = {head[i], 0};
        float wob = sinf(t * 5 + i * 0.6f) * 1.2f;
        text(dl, v.px(11), v.at(hx, 0).x, v.at(0, g.titleY - 6 + wob).y, rainbow(t * 2 + i * 0.4f, tx), one, -1);
        hx += text_width(v.px(11), one) / v.sy;
    }
    pill(dl, v, x0 + 8, y0 + 9, "v9.9.9", rgba(255, 220, 0, tx), rgba(30, 0, 50, tx), 6);
    pill(dl, v, x1 - 36, y0 + 9, "PREMIUM", rgba(255, 60, 160, tx), rgba(255, 255, 255, tx), 6);
    /* A meter that means nothing. */
    float meter = 0.5f + 0.5f * sinf(t * 1.7f);
    dl->AddRectFilled(v.at(x0 + 12, g.titleY + 5), v.at(x1 - 12, g.titleY + 8), rgba(255, 255, 255, tx * 0.15f));
    dl->AddRectFilledMultiColor(v.at(x0 + 12, g.titleY + 5), v.at(x0 + 12 + (x1 - x0 - 24) * meter, g.titleY + 8),
                                rgba(0, 255, 180, tx), rainbow(t, tx), rainbow(t, tx), rgba(0, 255, 180, tx));
    char conf[48];
    snprintf(conf, sizeof conf, "Pause confidence: %d%%", 90 + (int)(meter * 9.9f));
    text(dl, v.px(6), v.at(cx, 0).x, v.at(0, g.titleY + 12).y, rgba(200, 255, 230, tx), conf, 0);
    for (int i = 0; i < p.count; i++) {
        float y = row_y(g, i);
        bool gray = (p.gray >> i) & 1, sel = i == p.selected;
        if (sel) {
            dl->AddRectFilledMultiColor(v.at(x0 + 8, y - g.rowStep * 0.45f), v.at(x1 - 8, y + g.rowStep * 0.45f),
                                        rainbow(t * 4, tx * 0.8f), rainbow(t * 4 + 2, tx * 0.8f),
                                        rainbow(t * 4 + 4, tx * 0.8f), rainbow(t * 4 + 6, tx * 0.8f));
            sparkle(dl, v, x0 + 14, y, 3 + sinf(t * 8), rgba(255, 255, 255, tx));
            sparkle(dl, v, x1 - 14, y, 3 + cosf(t * 8), rgba(255, 255, 255, tx));
        }
        ImU32 col = gray ? rgba(120, 100, 140, tx) : sel ? rgba(255, 255, 255, tx) : rgba(230, 210, 255, tx);
        float tsz = v.px(p.hasValues ? 8.5f : 10);
        char label[64];
        /* Every row of the main list is "Smart" something. */
        if (p.list == NETPLAY_PANE_MAIN && strcmp(p.labels[i], "Synergy Center") != 0)
            snprintf(label, sizeof label, "Smart %s", p.labels[i]);
        else
            snprintf(label, sizeof label, "%s", p.labels[i]);
        text(dl, tsz, v.at(x0 + 24, 0).x, v.at(0, y).y, col, label, -1);
        if (p.list == NETPLAY_PANE_MAIN && strcmp(p.labels[i], "Synergy Center") == 0)
            pill(dl, v, x1 - 34, y, "NEW!", rgba(255, 220, 0, tx), rgba(40, 0, 60, tx), 6);
        if (p.hasValues && p.values[i][0]) {
            if (p.list == NETPLAY_PANE_DELUXE_HUB) {
                pill(dl, v, x1 - 34, y, p.values[i], rgba(255, 60, 160, tx), rgba(255, 255, 255, tx), 6);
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
    float fy = y1 - 18;
    dl->AddRectFilled(v.at(x0 + 10, fy - 6), v.at(x1 - 10, fy + 6), rgba(255, 255, 255, tx * 0.12f), v.px(6));
    text(dl, v.px(7), v.at(x0 + 16, 0).x, v.at(0, fy).y, rgba(220, 200, 255, tx * 0.8f),
         "Ask the Pause Assistant anything...", -1);
    sparkle(dl, v, x1 - 18, fy, 3, rainbow(t * 6, tx));
    text(dl, v.px(6.5f), v.at(cx, 0).x, v.at(0, y1 - 6).y, rgba(255, 230, 120, tx), p.ticker, 0);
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
