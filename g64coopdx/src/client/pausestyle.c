#include "pausestyle.h"

#include <math.h>

const char *g64_pause_style_name(int style) {
    static const char *const names[G64_PAUSE_STYLES] = {"GLOVER", "8-BIT", "16-BIT", "POLYGON", "MODERN", "FUTURE",
                                                        "DELUXE"};
    return style >= 0 && style < G64_PAUSE_STYLES ? names[style] : names[0];
}

void g64_pause_layout(int style, int count, int values, g64_pause_geom *g) {
    float h, w, top;
    if (count < 1)
        count = 1;
    if (count > 7)
        count = 7;
    switch (style) {
    case G64_PAUSE_PIXEL:
        /* Blocky rows of 16, a title bar of 24 and a margin of 12. */
        w = values ? 272.0f : 192.0f;
        h = 24.0f + 16.0f * (float)count + 20.0f;
        top = 116.0f - h / 2.0f;
        g->rowStep = 16.0f;
        g->rowTop = top + 30.0f;
        g->titleY = top + 14.0f;
        break;
    case G64_PAUSE_SIXTEEN:
        /* A window of rows of 18 under a title of its own; room at the left for the hand. */
        w = values ? 276.0f : 200.0f;
        h = 30.0f + 18.0f * (float)count + 14.0f;
        top = 112.0f - h / 2.0f;
        g->rowStep = 18.0f;
        g->rowTop = top + 32.0f;
        g->titleY = top + 15.0f;
        break;
    case G64_PAUSE_POLYGON:
        w = values ? 270.0f : 196.0f;
        h = 36.0f + 19.0f * (float)count + 16.0f;
        top = 114.0f - h / 2.0f;
        g->rowStep = 19.0f;
        g->rowTop = top + 38.0f;
        g->titleY = top + 18.0f;
        break;
    case G64_PAUSE_MODERN:
        /* A card at the left third, as modern menus put it beside the picture. */
        w = values ? 250.0f : 150.0f;
        h = 40.0f + 20.0f * (float)count + 14.0f;
        top = 120.0f - h / 2.0f;
        g->rowStep = 20.0f;
        g->rowTop = top + 42.0f;
        g->titleY = top + 20.0f;
        g->x0 = values ? 35.0f : 24.0f;
        g->x1 = g->x0 + w;
        g->y0 = top;
        g->y1 = top + h;
        return;
    case G64_PAUSE_FUTURE:
        w = values ? 280.0f : 210.0f;
        h = 34.0f + 19.0f * (float)count + 16.0f;
        top = 116.0f - h / 2.0f;
        g->rowStep = 19.0f;
        g->rowTop = top + 36.0f;
        g->titleY = top + 17.0f;
        break;
    case G64_PAUSE_DELUXE:
        /* A slot machine's cabinet: the reels' window stands between the title and the rows. */
        w = values ? 284.0f : 200.0f;
        h = 70.0f + 18.0f * (float)count + 30.0f;
        top = 120.0f - h / 2.0f;
        g->rowStep = 18.0f;
        g->rowTop = top + 70.0f;
        g->titleY = top + 12.0f;
        break;
    default: {
        /* The game's own pane (G64PaneHeight, G64PaneWidth): count * 16 + 64 high up to 6 rows, count * 20 + 44 for
           7, round 160, 110. Its first row's text stands 54 below its top and each row 20 below the one before; a
           row's text is drawn above the point it's given, so a row's band starts 14 above it. */
        w = values ? 260.0f : 175.0f;
        h = count <= 6 ? (float)count * 16.0f + 64.0f : (float)count * 20.0f + 44.0f;
        top = 110.0f - h / 2.0f;
        g->rowStep = 20.0f;
        g->rowTop = top + 54.0f - 14.0f;
        g->titleY = top + 24.0f;
        break;
    }
    }
    g->x0 = 160.0f - w / 2.0f;
    g->x1 = 160.0f + w / 2.0f;
    g->y0 = top;
    g->y1 = top + h;
}

int g64_pause_row(const g64_pause_geom *g, float x, float y) {
    int row;
    if (x < g->x0 || x > g->x1 || y < g->rowTop)
        return -1;
    row = (int)floorf((y - g->rowTop) / g->rowStep);
    return row >= 0 && row < 7 ? row : -1;
}
