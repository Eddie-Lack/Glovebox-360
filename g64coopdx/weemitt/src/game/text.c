PORT_C_BEGIN
#include "common.h"
#include "ident.h"
#include "text.h"
#include "font.h"
#include "jalloc.h"
#include "overlay.h"
#include "porthooks.h"
#include "g64hoopshud.h"
#include "g64hide.h"
#include "g64players.h"
#include "g64arena.h"

extern s32 frameCount;
extern s32 frameCount2;
extern PTR32(Texture) fontTex;
extern PTR32(Texture) helpFontTex;
extern s16 dontClearText;
extern char letters_index[];
extern char help_letters_index[];
extern u16 letters_offset[];
extern u16 help_letters_offset[];
extern Bitmap letters_bitmaps[];
extern Bitmap help_letters_bitmaps[];

u32 UpdateCRC(char *ptr);
s32 G64TitleTextFlat(struct Text *t);
extern s32 g64SpriteFlat;
void LoadTextureBank(s32 num);

extern PTR32(Gfx) glistp;

void SetFont(u8 type) {
    if (type == 0) {
        currentFont = &letters_font;
    } else {
        currentFont = &help_letters_font;
    }
}

void LoadFont(void) {
    s32 len;
    s32 i;

    frameCount2 = 0;
    frameCount = 0;
    LoadTextureBank(FONT_TEX_BANK);
    FindTexture(&fontTex, UpdateCRC("bigfinal.bmp"), 0);
    FindTexture(&helpFontTex, UpdateCRC("helpfnt3.bmp"), 0);
    letters_font.tex = fontTex;
    help_letters_font.tex = helpFontTex;
    len = strlen(letters_index);
    for (i = 0; i < len; i++) {
        letters_bitmaps[i].buf = PORT_W2P(void, letters_offset[i] + (u32)fontTex->data);
    }
    letters_font.data = fontTex->data;
    len = strlen(help_letters_index);
    for (i = 0; i < len; i++) {
        help_letters_bitmaps[i].buf = PORT_W2P(void, help_letters_offset[i] + (u32)helpFontTex->data);
    }
    help_letters_font.data = helpFontTex->data;
    currentFont = &letters_font;
}

void InitTextList(void) {
    textList.head.next = textList.head.prev = &textList.head;
    textList.count = 0;
}

s16 GetStringPixelLength(char *str, f32 sx, f32 sy) {
    s16 len;
    s16 i;
    f32 width = 0.0f;
    char *c;

    len = strlen(str);
    for (i = 0; i < len; i++) {
        c = my_strchr(currentFont->index, str[i]);
        if (c == NULL) {
            c = currentFont->index;
        }
        width += currentFont->bitmaps[c - currentFont->index].width;
    }
    width *= sx;
    if (len >= 2) {
        width += len * currentFont->spacing;
    }
    return width;
}

s16 GetStringPixelLengthChar(char *str, s16 idx, f32 sx, f32 sy) {
    f32 width;
    char *c;

    c = my_strchr(currentFont->index, str[idx]);
    if (c == NULL) {
        c = currentFont->index;
    }
    width = currentFont->bitmaps[c - currentFont->index].width;
    width *= sx;
    return width;
}

void AddText(Text *text, s32 centre) {
    Text *ptr;
    f32 width = 0.0f;

    text->font = currentFont;
    if (centre) {
        width = GetStringPixelLength(text->str, text->scaleX, text->scaleY);
        text->x -= width / 2.0f;
        text->y -= text->scaleY * 12.0f;
    }
    dontClearText = TRUE;
    ptr = textList.head.next;
    text->prev = ptr;
    text->next = ptr->next;
    ptr->next->prev = text;
    ptr->next = text;
    dontClearText = FALSE;
    textList.count++;
}

void SubText(Text *text) {
    if (text != NULL && text->next != NULL) {
        text->prev->next = text->next;
        text->next->prev = text->prev;
        textList.count--;
        text->next = NULL;
        JallocFree(&text);
    }
}

void ClearText(void) {
    Text *text;
    Text *text2;

    if (dontClearText) {
        return;
    }
    for (text = textList.head.next; text != &textList.head; text = text2) {
        text2 = text->next;
        if (text->oneShot == 2) {
            SubText(text);
        }
    }
}

void ClearAllText(void) {
    Text *text;
    Text *text2;

    for (text = textList.head.next; text != &textList.head; text = text2) {
        text2 = text->next;
        SubText(text);
    }
}

/* g64coopdx: the online pause menu's pane (g64players.c, G64PaneView) covers the texts that reach into its box, from
   x0, y0 to x1, y1. The pane is see-through, and the list draws a new text before the older ones: they would stand over
   its rows. The HUD's counts stay: they only touch its corner. In a view only, which gives the game its texts back. */
void G64TextsCover(s32 x0, s32 y0, s32 x1, s32 y1) {
    Font *was = currentFont;
    Text *text;
    s32 i;

    for (text = textList.head.next; text != &textList.head; text = text->next) {
        for (i = 0; i < MAX_STATS && stats[i].text != text; i++) {
        }
        currentFont = text->font;
        if (i == MAX_STATS && text->x < x1 && text->y < y1 && text->y + text->scaleY * 12.0f > y0
            && text->x + GetStringPixelLength(text->str, 1.0f, 1.0f) * text->scaleX > x0) {
            text->oneShot = 2;
        }
    }
    currentFont = was;
}

/* g64coopdx: the HUD's counts keep their side of the screen in a widened picture (overlay.c, G64HudSide). */
static s32 HudTextSide(Text *text) {
    extern s32 g64HudStats;
    s32 i, hud = G64HudTextSide(text);

    /* The scorebug's and the basketball legend's texts in a view draw (g64hoopshud.c). */
    if (hud != 9) {
        return hud;
    }

    for (i = 0; g64HudStats && i < MAX_STATS; i++) {
        if (stats[i].text == text) {
            return text->x < 160 ? -1 : 1;
        }
    }
    return 0;
}

void ShowText(void) {
    Text *text;

    font_init(PORT_OUT(Gfx, &glistp));
    for (text = textList.head.next; text != &textList.head; text = text->next) {
        if (text->oneShot != 2) {
            font_set_pos(text->x - 1, text->y - 1);
            font_set_color(text->r, text->g, text->b, text->a);
            font_set_scale(text->scaleX, text->scaleY);
            /* g64coopdx: the start screen's gray bars (g64title.c). */
            g64SpriteFlat = G64TitleTextFlat(text) || G64HudTextFlat(text);
            if (port_hud_side_hook != NULL) {
                G64HudSide(HudTextSide(text));
            }
            {
                /* g64coopdx: a tip's button pictures as the player's own keys (G64TipLabels). Online, only a view
                   draw shows them: its writes to the game's memory are thrown away after it (g64arena.h). A centred
                   line stays centred. */
                char shown[sizeof text->str];
                if (text->font == &help_letters_font && (!g64Online || g64ViewDraw)
                    && G64TipLabels(text->str, shown, sizeof shown)) {
                    Font *was = currentFont;
                    f32 before, after;
                    currentFont = text->font;
                    before = GetStringPixelLength(text->str, text->scaleX, text->scaleY);
                    after = GetStringPixelLength(shown, text->scaleX, text->scaleY);
                    currentFont = was;
                    if (text->x + before / 2.0f > 158.0f && text->x + before / 2.0f < 162.0f) {
                        font_set_pos(text->x - 1 - (s32)((after - before) / 2.0f), text->y - 1);
                    } else if (after > before && text->x + after > 304.0f) {
                        /* A long key name at the picture's right edge: the line moves left by what would be cut. */
                        f32 cut = text->x + after - 304.0f;
                        font_set_pos(text->x - 1 - (s32)(cut < after - before ? cut : after - before), text->y - 1);
                    }
                    font_show_string(PORT_OUT(Gfx, &glistp), shown, text->font);
                } else {
                    font_show_string(PORT_OUT(Gfx, &glistp), text->str, text->font);
                }
            }
            g64SpriteFlat = 0;
            if (text->oneShot == 1) {
                text->oneShot = 2;
            }
        }
    }
    if (port_hud_side_hook != NULL) {
        G64HudSide(0);
    }
    font_finish(PORT_OUT(Gfx, &glistp));
}

void text_sprite(Sprite *txt, char *str, Font *fnt, s32 xlen, s32 ylen) {
    s32 i;
    s32 ci;
    s32 x;
    s32 y;
    char *indx;
    Bitmap *bm;

    txt->width = xlen * 16;
    txt->height = ylen * 16;
    bm = txt->bitmap;
    i = 0;
    ci = 0;
    for (y = 0; y < ylen; y++) {
        for (x = 0; x < xlen; x++, i++, ci++) {
            if (str[ci] == '\0') {
                bm[i] = fnt->bitmaps[0];
                bm[i].width = -1;
                txt->nbitmaps = i;
                return;
            }
            if (str[ci] == '\n') {
                bm[i] = fnt->bitmaps[0];
                bm[i].buf = NULL;
                ci--;
            } else {
                indx = my_strchr(fnt->index, str[ci]);
                if (indx != NULL) {
                    bm[i] = fnt->bitmaps[indx - fnt->index];
                }
            }
        }
        if (str[ci] == '\n') {
            ci++;
        }
    }
    txt->nbitmaps = i;
}

char *my_strchr(char *s, char c) {
    while (*s != '\0' && *s != c) {
        s++;
    }
    if (*s != '\0') {
        return s;
    }
    return NULL;
}

PORT_C_END
