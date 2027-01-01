/* g64coopdx: the start screen of the online program in the style of the game's title menu. The program
   (g64launcher.cpp) runs the game's own title screen behind it, and sets the game's state back to before the title
   when the player has chosen (platform.c, g64_title_end). While the start screen is on, the title menu's own words
   and its controller input are off: the title's bars carry the start screen's rows, and its glove shows the player's
   colors. The program describes the page before each frame with the G64Title functions below. */
PORT_C_BEGIN
#include "common.h"
#include "libc.h"
#include "maths.h"
#include "overlay.h"
#include "actor.h"
#include "camera.h"
#include "delta.h"
#include "enums.h"
#include "text.h"
#include "jalloc.h"
#include "g64title.h"
#include "display.h"

struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
s16 GetStringPixelLength(char *str, f32 sx, f32 sy);
void TitleScreenCameraSpin2(void);
void LoadObjectBank(s32 num);
void LoadTextureBank(s32 num);
void GetQuaternionFromXYZRot(Quat *q, Vec3 *rot);
void InitActorStructures(Actor *actor, s32 n);
void AnimateActor(Actor *actor, s32 animNum, s32 loop, s32 queue, f32 speed);
void initFGObject(char *NameString, f32 XPos, f32 YPos, f32 ZPos, f32 XRot, f32 YRot, f32 ZRot, f32 XSize, f32 YSize,
                  f32 ZSize, s32 TL);

extern PTR32(Actor) foregroundObjects[];
extern s32 numForegroundObjects;
extern Overlay ballPicOL;
extern Overlay gloverOL[6];
extern f32 animFloat;
extern s32 demoTimer;
extern s32 cameFromTitle;
extern s32 frameCount2;
extern s32 aimBallX;
extern s32 aimBallY;

/* The page: what the program asks for. */
typedef struct {
    char label[40];
    char value[40];
    char small[40]; /* with G64_TITLE_CASE: 1 for each of value's letters that the program gave as a small letter */
    s32 flags;
    s16 fill; /* a slider's fill in thousandths (G64TitleRowFill), or -1 for none */
} TitleRow;

#define NOTES 10

/* The panels at the right of the menu's layout (G64TitleLayout): a heading, large text such as a room code, and rows
   of small text, each with a tag at its right and a colored mark at its left. */
#define TITLE_PANELS 2
#define PANEL_ROWS 8
typedef struct {
    char text[32];
    char tag[24];
    u32 mark; /* 0, or G64_TITLE_COLOR_SET plus 0xRRGGBB */
} PanelRow;
#define PANEL_ABOUT 240
#define PANEL_LINES 8
typedef struct {
    char heading[40];
    char big[16];
    char about[PANEL_ABOUT]; /* a paragraph under the heading, wrapped to the panel's width when it is drawn */
    char lines[PANEL_LINES][64];
    s32 lineCount; /* -1 until the paragraph is wrapped */
    PanelRow rows[PANEL_ROWS];
    s32 count;
    s32 wrapGrid; /* 1 when the paragraph is wrapped for the panel along the bottom (the grid of tiles) */
} TitlePanel;

static struct {
    s32 on;
    char heading[40];
    TitleRow rows[G64_TITLE_ROWS_MAX];
    s32 count;
    s32 selected;
    char notes[NOTES][64];
    u32 noteColor[NOTES];
    s32 noteCount;
    char big[16];
    u32 glove;
    u32 ball;
    s32 menu; /* the menu's layout: the bars at the left, the panels at the right, over a level */
    TitlePanel panels[TITLE_PANELS];
    s32 panelCount;
    char tag[24]; /* the small tag at the top right: the name of the level behind the page */
    char version[24]; /* the small text at the bottom left: the program's version */
    s32 showGlove; /* the menu's layout shows the glove and the ball */
    s32 scrollUp, scrollDown; /* rows above and below the window (G64TitleScroll) */
    s32 first; /* the number of the window's first row among the page's rows (G64TitleScroll) */
} page;

/* The on-screen keyboard (G64TitleKeyboard): it takes the panels' place at the right. */
#define KEYS_MAX 64
static struct {
    s32 on;
    char heading[24];
    char text[40];
    char small[40]; /* as TitleRow's */
    s32 count;
    s32 row[KEYS_MAX];
    s32 flags[KEYS_MAX];
    char label[KEYS_MAX][8];
    s32 low[KEYS_MAX]; /* 1 for the key of "_" */
} keyboard;

/* The game draws text and pictures through one buffer of about 180 letters a frame (overlay_dl, font.c). The start
   screen has more text than that: while it's on, the game draws them through two larger buffers on the game's
   heap, one for each picture buffer. */
#define TEXT_GFX 12000
static Gfx *textGfx[2];

Gfx *G64TitleTextStart(s32 buffer) {
    return page.on && textGfx[0] != NULL ? textGfx[buffer ? 0 : 1] : NULL;
}

/* 1 when the buffer has no room left for n more letters or pictures. */
s32 G64TitleTextFull(Gfx *next, s32 n) {
    Gfx *start = textGfx[0] <= next && next < textGfx[0] + TEXT_GFX ? textGfx[0] : textGfx[1];
    return next + NUM_DL(n) > start + TEXT_GFX;
}

/* What the start screen keeps from frame to frame: the bars it added to the title's, each row's spin, and the row
   that was chosen before. */
static s32 barsMade;
static f32 jog[G64_TITLE_ROWS_MAX]; /* from 6.28 down to 0 after the row is chosen */
static s32 lastSelected = -1;
static s32 lastCount = -1;
static f32 gloveTurn;
/* A test: the glove and ball stand still at a set turn (G64TitleTurn). */
static s32 turnFixed;
static f32 turnAt;

/* Where each bar of the frame drawn last lies in the 320x240 picture, for the mouse (G64TitleHit): its top and
   bottom, and its ends. */
static struct {
    s32 count;
    f32 x0[G64_TITLE_ROWS_MAX], x1[G64_TITLE_ROWS_MAX], y0[G64_TITLE_ROWS_MAX], y1[G64_TITLE_ROWS_MAX];
} hits;
/* The mouse is the pointer: the glove beside the chosen bar stands at the mouse instead (G64TitlePointer). */
static s32 pointerOn;
static f32 pointerX, pointerY;

/* The glove stands, then shows one of these moves, then stands again, a few seconds each, as a character does on a
   fighting game's character screen. Each move plays at its own speed. A move that loops plays for SHOW_TIME; a move
   that doesn't plays once. The game's own queue starts the next move when the one before has ended (AnimateActor),
   as the title's glove does. None of them needs the ball. */
typedef struct {
    s32 anim;
    s32 loop;
} ShowMove;
static const ShowMove showMoves[] = {
    {HANDANIM_WAVE, 0},  {HANDANIM_TIPTOE, 1},    {HANDANIM_THUMBSUP, 0}, {HANDANIM_CARTWHEEL, 0},
    {HANDANIM_OKAY, 0},  {HANDANIM_DENIS, 1},     {HANDANIM_POINTCYCLE, 1}, {HANDANIM_RUN, 1},
};
#define SHOW_MOVES ((s32)(sizeof showMoves / sizeof showMoves[0]))
/* Original frames that the glove stands between two moves, and that a looping move lasts. */
#define SHOW_TIME 90
static s32 showMove;
static s32 showTime;
static s32 showing; /* 1 while a move plays, 0 while the glove stands */

/* The name at the left, where the title has its Glover logo: one letter above the other. */
static const char logoName[] = "G64COOPDX";

/* The title's four bars are foreground objects 0 to 3, and 4 is its logo. The start screen adds three more bars
   (5 to 7), the player's glove (8) and ball (9). The game's list holds 10 objects. */
#define PLAYER_GLOVE 8
#define PLAYER_BALL 9
/* The bars: the title's four and the three more. A page draws up to G64_TITLE_ROWS of them; the others are parked
   below the picture. */
#define TITLE_BARS 7
/* Where the bars stand, in the title screen's world: their middle is at x 185 (MID) of the picture. The player's
   glove and ball turn at the right of them. */
#define BAR_X -31.0f
#define MID 185
/* In the menu's layout (G64TitleLayout) the bars' middle is at x MENU_MID, at the left, and they are a little
   narrower. One point of the picture is BAR_STEP of the title's world at the bars' depth. */
#define MENU_MID 80
/* The pointer's place in the menu's layout: right of the bars. */
#define MENU_POINTER_X 151
/* The bars turn around a point left of their middle: in the menu's layout they move right by this much, and their
   middle meets the text's. */
#define MENU_BAR_SHIFT 9.0f
/* Where the pointer's ball meets the ground at the bottom of its bounce, from the pointer's place (ballPicOL). */
#define POINTER_TIP_X 3.0f
#define POINTER_TIP_Y 14.0f
/* The glove's place in the menu's layout, at the right above the panels. */
#define MENU_GLOVE_X -110.0f
#define MENU_GLOVE_Y 62.0f
#define MENU_BAR_SCALE 1.0f
/* The rows in the menu's layout, as row_layout gives them: the first row's place, the distance from one row's middle
   to the next, the bars' height and the letters' size. Five rows (G64_TITLE_ROWS) leave a clear gap between two bars
   and end above the notes. */
#define MENU_TOP 54.0f
#define MENU_STEP 31.0f
#define MENU_SIZE 0.62f
#define MENU_TEXT 0.66f
/* The first note's place below the last row's: the bar's lower half and a little room. */
#define MENU_NOTE_GAP 15.0f
#define BAR_STEP (1.0f / 0.687f)
/* The panels at the right: their left and right ends, and the bottom of the last one. */
/* With the grid of tiles (gridOn) the one panel lies along the bottom: its heading and paragraph at the left, its
   rows from PANEL_SPLIT on. */
static s32 gridOn;
#define PANEL_X0 (gridOn ? 14 : 166)
#define PANEL_X1 (gridOn ? 306 : 312)
#define PANEL_BOTTOM (gridOn ? 233 : 228)
#define PANEL_SPLIT 170
#define PANEL_ROWS_X0 (gridOn ? PANEL_SPLIT : PANEL_X0)
/* The bars' width: the red tile is TILE_WIDTH points wide at a scale of 1. A row's text keeps TILE_MARGIN from the
   tile's ends. A row with a minus and a plus has them on the tile's ends, ARROW_AT from them, and its text keeps
   ARROW_ROOM more from the ends. */
#define BAR_SCALE 1.1f
#define TILE_WIDTH 126.0f
/* The most that the page's name takes in the menu's layout, from x 14. */
#define HEADING_WIDTH 292.0f
#define TILE_MARGIN 8.0f
#define ARROW_AT 3.0f
#define ARROW_ROOM 5.0f
/* A click this near a tile's end is on its minus or its plus. */
#define ARROW_HIT 22.0f
/* The letters of the other styles' rows are never smaller than this part of their size, or than LEAST_LETTERS where
   that is smaller: a longer text is cut, with "...". BAR_LEAST is the same part for Glover's bars, whose letters are
   larger. */
#define LEAST_SIZE 0.6f
#define LEAST_LETTERS 0.255f
#define BAR_LEAST 0.45f
/* The large font has no plus. A row's value draws it from the small font, at this part of the value's size. */
#define PLUS_SIZE 1.1f
#define PLUS_DROP 1.0f
/* The tint of a row's value. The large font's own letters are yellow with a red edge: the tint makes them green. */
#define HERE_TINT 0xFFA01E
static Actor *bar(s32 i) {
    return foregroundObjects[i < 4 ? i : i + 1];
}

/* The characters of the game's two fonts (text.c): the large font (0) of the rows and the small font (1) of the
   notes. The game reads them from the ROM at power-on. */
extern char letters_index[];
extern char help_letters_index[];
char *my_strchr(char *s, char c);

/* 1 when the font draws c, a printable ASCII character that isn't the percent sign. The game draws a character
   that its font lacks with whatever picture was in that place before (text_sprite), so such a character must not
   reach the game. */
static s32 drawable(char c, s32 font) {
    char *index = font ? help_letters_index : letters_index;
    if (c < 32 || c >= 127 || c == '%')
        return 0;
    if (index[0] == 0)
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
    return my_strchr(index, c) != NULL;
}

int G64FontDraws(char c, s32 font) {
    return drawable(c, font);
}

int G64TitleDrawable(char c) {
    if (c >= 'a' && c <= 'z')
        c = c - 'a' + 'A';
    return drawable(c, 0) && drawable(c, 1);
}

/* Copies the program's text into the page, for the font that draws it. The game's fonts have capitals, digits and a
   few marks only. A character the font lacks becomes a space; the percent sign would be read as a format. The small
   font draws the controller's buttons for the bytes from 0xA3 up, which a name or a title that another player typed
   must not have. With squeeze, a space that such a character would make next to another space or at an end is left
   out: "FIRST PERSON (STEADY)" shows as "FIRST PERSON STEADY". With plus, the text keeps its plus signs, which
   only large_text and drawn_width know. */
static void copy_text_plus(char *out, s32 size, const char *text, s32 font, s32 squeeze, s32 plus) {
    s32 n = 0;
    for (; text != NULL && *text != 0 && n < size - 1; text++) {
        char c = *text;
        if (c >= 'a' && c <= 'z')
            c = c - 'a' + 'A';
        if (!drawable(c, font) && !(plus && c == '+' && drawable(c, 1))) {
            if (squeeze && (n == 0 || out[n - 1] == ' ' || text[1] == ' ' || text[1] == 0))
                continue;
            c = ' ';
        }
        out[n++] = c;
    }
    out[n] = 0;
}

static void copy_text_keep(char *out, s32 size, const char *text, s32 font, s32 squeeze) {
    copy_text_plus(out, size, text, font, squeeze, 0);
}

static void copy_text_in(char *out, s32 size, const char *text, s32 font) {
    copy_text_keep(out, size, text, font, 1);
}

static void copy_text(char *out, s32 size, const char *text) {
    copy_text_in(out, size, text, 0);
}

/* Marks a text in two cases for its drawing: 1 for a small letter, 2 for a "_". The fonts have no "_": it is drawn
   as a "-" on the line's foot. shown is the text as copied, one letter for each of text's. */
static void mark_case(char *small, char *shown, s32 size, const char *text, s32 font) {
    s32 n;
    memset(small, 0, size);
    for (n = 0; text != NULL && text[n] != 0 && n < size - 1; n++) {
        small[n] = text[n] >= 'a' && text[n] <= 'z';
        if (text[n] == '_' && drawable('-', font)) {
            shown[n] = '-';
            small[n] = 2;
        }
    }
}

void G64TitleOn(int on) {
    page.on = on;
}

void G64TitlePage(const char *heading) {
    copy_text(page.heading, sizeof page.heading, heading);
    page.count = 0;
    page.selected = 0;
    page.noteCount = 0;
    page.big[0] = 0;
    page.panelCount = 0;
    page.tag[0] = 0;
    page.version[0] = 0;
    page.showGlove = 0;
    page.scrollUp = page.scrollDown = page.first = 0;
    keyboard.on = 0;
}

void G64TitleKeyboard(const char *heading, const char *text, int flags) {
    s32 over = (s32)strlen(text) - (s32)sizeof keyboard.text + 1;
    copy_text(keyboard.heading, sizeof keyboard.heading, heading);
    /* The end of a long text is where the player types. The font draws what it has: an unknown character shows as a
       space. */
    if (over > 0)
        text += over;
    copy_text_keep(keyboard.text, sizeof keyboard.text, text, 0, 0);
    memset(keyboard.small, 0, sizeof keyboard.small);
    if (flags & G64_TITLE_CASE)
        mark_case(keyboard.small, keyboard.text, sizeof keyboard.small, text, 1);
    keyboard.count = 0;
    keyboard.on = 1;
}

void G64TitleKeyboardKey(int row, const char *label, int flags) {
    s32 i = keyboard.count;
    if (!keyboard.on || i >= KEYS_MAX)
        return;
    keyboard.row[i] = row;
    keyboard.flags[i] = flags;
    keyboard.low[i] = label[0] == '_';
    copy_text_keep(keyboard.label[i], sizeof keyboard.label[i], keyboard.low[i] ? "-" : label, 1, 0);
    keyboard.count++;
}

void G64TitleScroll(int up, int down, int first) {
    page.scrollUp = up != 0;
    page.scrollDown = down != 0;
    page.first = first > 0 ? first : 0;
}

void G64TitleGlove(int on) {
    page.showGlove = on;
}

void G64TitleLayout(int menu) {
    page.menu = menu;
}

void G64TitlePanel(const char *heading) {
    TitlePanel *p;
    if (page.panelCount >= TITLE_PANELS)
        return;
    p = &page.panels[page.panelCount++];
    memset(p, 0, sizeof *p);
    copy_text(p->heading, sizeof p->heading, heading);
    p->lineCount = -1;
}

void G64TitlePanelText(const char *text) {
    TitlePanel *p;
    if (page.panelCount == 0)
        return;
    p = &page.panels[page.panelCount - 1];
    copy_text_in(p->about, sizeof p->about, text, 1);
    p->lineCount = -1;
}

void G64TitlePanelBig(const char *text) {
    if (page.panelCount > 0)
        copy_text(page.panels[page.panelCount - 1].big, sizeof page.panels[0].big, text);
}

void G64TitlePanelRow(const char *text, const char *tag, unsigned mark) {
    TitlePanel *p;
    PanelRow *r;
    if (page.panelCount == 0)
        return;
    p = &page.panels[page.panelCount - 1];
    if (p->count >= PANEL_ROWS)
        return;
    r = &p->rows[p->count++];
    copy_text_in(r->text, sizeof r->text, text, 1);
    copy_text_in(r->tag, sizeof r->tag, tag, 1);
    r->mark = mark;
}

void G64TitleTag(const char *text) {
    copy_text_in(page.tag, sizeof page.tag, text, 1);
}

void G64TitleRow(const char *label, const char *value, int flags) {
    TitleRow *r;
    if (page.count >= G64_TITLE_ROWS_MAX)
        return;
    r = &page.rows[page.count++];
    copy_text(r->label, sizeof r->label, label);
    /* A value in two cases keeps a place for each letter: its small letters are marked by their places. */
    copy_text_plus(r->value, sizeof r->value, value, 0, !(flags & G64_TITLE_CASE), 1);
    memset(r->small, 0, sizeof r->small);
    if (flags & G64_TITLE_CASE)
        mark_case(r->small, r->value, sizeof r->small, value, 0);
    r->flags = flags;
    r->fill = -1;
}

void G64TitleRowFill(int permille) {
    if (page.count > 0)
        page.rows[page.count - 1].fill = (s16)(permille < 0 ? 0 : permille > 1000 ? 1000 : permille);
}

/* A slider's track on bar i: between the minus and the plus, a little below the text. */
static s32 rows_style(void);
static void style_track_at(s32 i, f32 *x0, f32 *x1, f32 *y);
static void fill_track(s32 i, f32 *x0, f32 *x1, f32 *y) {
    if (rows_style() != G64_TITLE_STYLE_GLOVER) {
        style_track_at(i, x0, x1, y);
        return;
    }
    *x0 = hits.x0[i] + ARROW_HIT;
    *x1 = hits.x1[i] - ARROW_HIT;
    *y = (hits.y0[i] + hits.y1[i]) / 2.0f + 8.0f;
}

int G64TitleFillAt(int row, float x) {
    f32 x0, x1, y;
    if (!page.on || !barsMade || row < 0 || row >= hits.count || row >= page.count || page.rows[row].fill < 0)
        return -1;
    fill_track(row, &x0, &x1, &y);
    if (x < x0 - 2.0f || x > x1 + 2.0f)
        return -1;
    x = x < x0 ? x0 : x > x1 ? x1 : x;
    return (int)((x - x0) * 1000.0f / (x1 - x0) + 0.5f);
}

void G64TitleSelect(int row) {
    page.selected = row;
}

void G64TitleNote(const char *text, unsigned rgb) {
    if (page.noteCount >= NOTES)
        return;
    copy_text_in(page.notes[page.noteCount], sizeof page.notes[0], text, 1);
    page.noteColor[page.noteCount++] = rgb;
}

void G64TitleBig(const char *text) {
    copy_text(page.big, sizeof page.big, text);
}

void G64TitleTurn(int on, float angle) {
    turnFixed = on;
    turnAt = angle;
}

void G64TitleColors(unsigned glove, unsigned ball) {
    page.glove = glove;
    page.ball = ball;
}

s32 G64TitleActive(void) {
    return page.on;
}

/* The start screen over a level that another state draws first (platform.c): the title keeps that picture, and draws
   no sky and no world of its own. */
static s32 over;
void G64TitleBackdrop(int on) {
    over = on;
}

s32 G64TitleOver(void) {
    return page.on && over;
}

/* 1 once the title menu runs with the start screen's page: the program runs the game fast up to there. */
static s32 ready;
int G64TitleReady(void) {
    return ready;
}

/* The tint of the player's glove and ball: the player's colors (0 keeps the game's own colors). */
u32 G64TitleTint(Actor *a) {
    u32 c;
    if (!page.on || a == NULL || !barsMade)
        return 0;
    if (a == foregroundObjects[PLAYER_GLOVE])
        c = page.glove;
    else if (a == foregroundObjects[PLAYER_BALL])
        c = page.ball;
    else
        return 0;
    if (!(c & G64_TITLE_COLOR_SET))
        return 0;
    c &= 0xFFFFFF;
    /* A very dark color is lifted to a dark gray in the preview: its shading stays visible on a dark backdrop. The
       game keeps the color as it is. */
    {
        u32 r = c >> 16, g = (c >> 8) & 0xFF, b = c & 0xFF, top = MAX(r, MAX(g, b));
        if (top < 0x40) {
            u32 add = 0x40 - top;
            c = ((r + add) << 16) | ((g + add) << 8) | (b + add);
        }
    }
    return c;
}

/* 1 for the first of the start screen's glove and ball: from it on, the foreground objects are drawn with the depth
   buffer (object.c). The glove's parts overlap, and without it each part covers the ones drawn before it. */
s32 G64TitleDepth(Actor *a) {
    return page.on && barsMade && a != NULL && a == foregroundObjects[PLAYER_GLOVE];
}

/* 1 for a bar of the start screen's menu: the renderer draws a black outline around it (object.c, gfx_dl.c). */
s32 G64TitleOutline(Actor *a) {
    s32 i;
    if (!page.on || a == NULL || !barsMade)
        return 0;
    for (i = 0; i < TITLE_BARS; i++)
        if (a == bar(i))
            return 1;
    return 0;
}

/* The player's chosen model for the glove or the ball on the start screen: their color word, which holds the
   model's number (g64models.h), or 0 for another actor. *kind says which. */
u32 G64TitleModelWord(Actor *a, s32 *kind) {
    if (!page.on || a == NULL || !barsMade)
        return 0;
    if (a == foregroundObjects[PLAYER_GLOVE]) {
        *kind = 0;
        return page.glove;
    }
    if (a == foregroundObjects[PLAYER_BALL]) {
        *kind = 1;
        return page.ball;
    }
    return 0;
}

/* The layout of the rows: up to four as large as the title's, more as smaller bars. step is the distance from one
   row's middle to the next. size is the bars' height: a bar is about 31 points high at size 1, with a tenth less for
   a row that isn't chosen. text is the letters' size, which leaves room in the bar above and below them. Five rows
   (G64_TITLE_ROWS) end above y 226, where the notes end. The menu's layout has its own (MENU_TOP). */
static void row_layout(s32 count, f32 *top, f32 *step, f32 *size, f32 *textSize) {
    if (count <= 4) {
        *top = 58.0f;
        *step = 40.0f;
        *size = 0.95f;
        *textSize = 0.85f;
    } else {
        *step = 176.0f / count;
        *top = 40.0f + *step / 2.0f;
        *size = *step / 40.0f;
        *textSize = 136.0f / count / 42.0f;
    }
}

/* The width that a text of the large font has on the screen at a scale. The font's space between letters is below
   0, and the sprite scales it with the letters (sprite.c), so the width is the width at scale 1 times the scale.
   GetStringPixelLength adds the space unscaled: it gives more than this at a scale below 1. */
static f32 drawn_width(char *s, f32 scale) {
    char run[96];
    f32 width = 0.0f;
    s32 n = 0, plus = 0;
    /* A plus has the small font's width (large_text), and the runs between two have the large font's. */
    for (;; s++) {
        if (*s != 0 && *s != '+' && n < (s32)sizeof run - 1) {
            run[n++] = *s;
            continue;
        }
        run[n] = 0;
        SetFont(0);
        width += GetStringPixelLength(run, 1.0f, 1.0f) * scale;
        n = 0;
        if (*s == 0)
            break;
        plus++;
    }
    if (plus) {
        SetFont(1);
        width += plus * GetStringPixelLength("+", 1.0f, 1.0f) * scale * PLUS_SIZE;
        SetFont(0);
    }
    return width;
}

/* Draws one line of the page's text, which copy_text has already made safe. The game keeps 63 characters of a
   text. */
static struct Text *text(s32 x, s32 y, u32 rgb, s32 alpha, f32 scale, s32 font, const char *s, s32 centre) {
    char line[64];
    s32 n;
    for (n = 0; s[n] != 0 && n < 63; n++)
        line[n] = s[n];
    line[n] = 0;
    SetFont(font);
    return NEW_TEXT(x, y, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, alpha, scale, scale, 1, line, centre);
}

#define FLAT_MAX 64
static struct Text *flat[FLAT_MAX];
static s32 flatCount;

/* A gray bar's letters are drawn in one flat gray: a tint times the large font's yellow and red letters can't make
   gray. ShowText asks for each text (sprite.c, g64SpriteFlat). */
s32 G64TitleTextFlat(struct Text *t) {
    s32 i;
    for (i = 0; page.on && i < flatCount; i++)
        if (flat[i] == t)
            return 1;
    return 0;
}

/* A text drawn in one flat color: a gray bar's letters, and the chosen bar's outline. */
static struct Text *flat_text(struct Text *t) {
    if (t != NULL && flatCount < FLAT_MAX)
        flat[flatCount++] = t;
    return t;
}

/* A row's text in the large font from its left end, each plus from the small font. */
static void large_text(s32 x, s32 y, u32 rgb, s32 alpha, f32 scale, const char *s, s32 gray) {
    f32 at = (f32)x;
    while (*s != 0) {
        char run[64];
        s32 n = 0, plus = *s == '+';
        struct Text *t;
        if (plus)
            run[n++] = *s++;
        while (!plus && *s != 0 && *s != '+' && n < 63)
            run[n++] = *s++;
        run[n] = 0;
        t = plus ? text((s32)at, y + (s32)(scale * PLUS_DROP), rgb, alpha, scale * PLUS_SIZE, 1, run, 0)
                 : text((s32)at, y, rgb, alpha, scale, 0, run, 0);
        if (gray)
            flat_text(t);
        at += drawn_width(run, scale);
    }
}

/* A bar's text in the large font with an outline: the text, then the outline's text one point to each side. The
   outline is black, or with glow (0xRRGGBB) that flat color. The game draws a text added later in a frame below the
   ones added before it (AddText). */
static void outlined(s32 x, s32 y, u32 rgb, s32 alpha, f32 scale, const char *s, s32 gray, u32 glow) {
    static const s8 side[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    s32 k;
    large_text(x, y, rgb, alpha, scale, s, gray);
    for (k = 0; k < 4; k++)
        large_text(x + side[k][0], y + side[k][1], glow ? glow : 0x000000, alpha, scale, s, glow != 0);
}

/* The chosen bar's outline: black that pulses to a light yellow. Its letters keep the font's own yellow and red. */
static u32 chosen_glow(f32 pulse) {
    f32 t = (pulse - 76.0f) / 180.0f;
    s32 c;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    c = (s32)(t * 0xF0);
    return c == 0 ? 0x010101 : (u32)(c << 16 | c << 8 | (c * 0x80 / 0xF0));
}

/* A bar's text: the label, a space and the value. With skip, the value shows from its letter skip on, after "...". */
static void bar_line(char *out, s32 size, const char *label, const char *value, s32 skip) {
    snprintf(out, size, "%s%s%s%s", label, label[0] && value[0] ? " " : "", skip > 0 ? "..." : "",
             value + (skip > 0 ? skip : 0));
}

/* With G64_TITLE_CASE: 1 or 2 when the value's letter at drawn as bar_line shows it was a small letter. */
static s32 small_at(const TitleRow *r, s32 at, s32 skip) {
    if (skip > 0) {
        if (at < 3)
            return 0;
        at += skip - 3;
    }
    return at >= 0 && at < (s32)sizeof r->small ? r->small[at] : 0;
}

/* The width of a text of either font at a scale (drawn_width). */
static f32 width_of(char *s, s32 font, f32 scale) {
    SetFont(font);
    return GetStringPixelLength(s, 1.0f, 1.0f) * scale;
}

/* BACK above the page's name in the menu's layout: shown on the frame drawn last, and its right edge. */
static s32 backOn;
static f32 backX1;

/* BACK takes a click a little around its letters. */
static s32 back_under(f32 x, f32 y) {
    return backOn && x >= 4.0f && x < backX1 + 6.0f && y >= 1.0f && y < 18.0f;
}

/* Where the panels stand: each one's top and bottom, stacked up from PANEL_BOTTOM. A panel has a heading, its large
   text and its rows. */
#define PANEL_GAP 6
#define PANEL_HEAD 15
#define PANEL_BIG 20
#define PANEL_ROW 14
#define PANEL_LINE 9
#define ABOUT_SCALE 0.4f
#define ABOUT_WIDTH (PANEL_ROWS_X0 == PANEL_X0 ? PANEL_X1 - PANEL_X0 - 16 : PANEL_SPLIT - PANEL_X0 - 16)

/* Breaks a panel's paragraph into lines that fit the panel, at spaces. A word wider than a line is cut. */
static void wrap_about(TitlePanel *p) {
    const char *s = p->about;
    if (p->lineCount >= 0)
        return;
    p->lineCount = 0;
    while (*s == ' ')
        s++;
    while (*s != 0 && p->lineCount < PANEL_LINES) {
        char *line = p->lines[p->lineCount++];
        s32 end = 0, fit = -1;
        /* Take whole words while the line still fits. The first word is taken whatever its width. */
        for (;;) {
            s32 e = end;
            while (s[e] != 0 && s[e] != ' ' && e < 63)
                e++;
            memcpy(line, s, e);
            line[e] = 0;
            if (fit >= 0 && width_of(line, 1, ABOUT_SCALE) > ABOUT_WIDTH)
                break;
            fit = e;
            if (s[e] == 0 || e >= 63)
                break;
            end = e + 1;
        }
        line[fit] = 0;
        s += fit;
        while (*s == ' ')
            s++;
    }
}

static s32 panel_height(TitlePanel *p) {
    wrap_about(p);
    if (gridOn) {
        s32 a = PANEL_HEAD + p->lineCount * PANEL_LINE + 4, b = p->count * PANEL_ROW + 6;
        return a > b ? a : b;
    }
    return PANEL_HEAD + (p->big[0] ? PANEL_BIG : 0) + p->lineCount * PANEL_LINE + (p->lineCount ? 4 : 0) +
           p->count * PANEL_ROW + 4;
}

static void panel_places(s32 top[TITLE_PANELS], s32 bottom[TITLE_PANELS]) {
    s32 i, y = PANEL_BOTTOM;
    for (i = page.panelCount - 1; i >= 0; i--) {
        s32 h = panel_height(&page.panels[i]);
        bottom[i] = y;
        top[i] = y - h;
        y = top[i] - PANEL_GAP;
    }
}

void G64TitleVersion(const char *text) {
    copy_text_in(page.version, sizeof page.version, text, 1);
}

/* The tag at the top right: its left end and its width. */
#define TAG_RIGHT 308
#define TAG_TOP 8
#define VERSION_LEFT 12
#define VERSION_TOP 222
#define TAG_H 11
static s32 tag_width(void) {
    return (s32)width_of(page.tag, 1, 0.42f) + 12;
}

/* Gfx for a rectangle filled with the primitive color, from (x0, y0) to (x1, y1), in quarter points. */
static void fill_quarters(s32 x0, s32 y0, s32 x1, s32 y1) {
    /* The command holds 12 bits for each: a place left of the picture would become one far to its right. */
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    if (x1 <= x0 || y1 <= y0)
        return;
    /* The renderer draws a 1-cycle rectangle to one point past its lower right corner (gfx_dl.c). */
    x1 -= 4;
    y1 -= 4;
    GBI_PUT(glistp++, GBI_OP(G_FILLRECT) | _SHIFTL(x1, 12, 12) | _SHIFTL(y1, 0, 12), _SHIFTL(x0, 12, 12) | _SHIFTL(y0, 0, 12));
}

/* A rectangle with round corners of radius r, in points: strips of a quarter point at the corners. */
static void round_rect(f32 x0, f32 y0, f32 x1, f32 y1, f32 r) {
    s32 q, rows = (s32)(r * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 dy = r - (q + 0.5f) / 4.0f;
        f32 in = r - sqrtf(r * r - dy * dy);
        s32 a = (s32)((x0 + in) * 4.0f), b = (s32)((x1 - in) * 4.0f);
        fill_quarters(a, (s32)(y0 * 4.0f) + q, b, (s32)(y0 * 4.0f) + q + 1);
        fill_quarters(a, (s32)(y1 * 4.0f) - q - 1, b, (s32)(y1 * 4.0f) - q);
    }
    fill_quarters((s32)(x0 * 4.0f), (s32)(y0 * 4.0f) + rows, (s32)(x1 * 4.0f), (s32)(y1 * 4.0f) - rows);
}

static void prim(u32 rgb, s32 alpha) {
    gDPPipeSync(glistp++);
    gDPSetPrimColor(glistp++, 0, 0, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, alpha);
}

/* A triangle with its tip at (x, tip), w wide and h high, pointing up (dir -1) or down (dir 1): strips of a quarter
   point. */
static void triangle(f32 x, f32 tip, f32 w, f32 h, s32 dir) {
    s32 q, rows = (s32)(h * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 half = w * 0.5f * (q + 0.5f) / rows;
        s32 y = (s32)(tip * 4.0f) + (dir < 0 ? q : -q - 1);
        fill_quarters((s32)((x - half) * 4.0f), y, (s32)((x + half) * 4.0f), y + 1);
    }
}

void G64ScrollArrows(float x, float upY, float downY, int up, int down, float w, float h, unsigned rgb, int alpha) {
    if (!up && !down)
        return;
    gDPPipeSync(glistp++);
    gDPSetCycleType(glistp++, G_CYC_1CYCLE);
    gDPSetRenderMode(glistp++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(glistp++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    /* A dark edge under each arrow, then the arrow: it shows on a light and on a dark background. */
    prim(0x000000, alpha * 3 / 4);
    if (up)
        triangle(x, upY - 1.5f, w + 4.0f, h + 2.5f, -1);
    if (down)
        triangle(x, downY + 1.5f, w + 4.0f, h + 2.5f, 1);
    prim(rgb, alpha);
    if (up)
        triangle(x, upY, w, h, -1);
    if (down)
        triangle(x, downY, w, h, 1);
    gDPPipeSync(glistp++);
}

/* The arrows of a page that scrolls, at the left of the bars: the up arrow beside the first bar's top, the down arrow
   beside the last bar's bottom. They pulse as the chosen row's text does. */
#define SCROLL_X 8.0f
#define SCROLL_W 9.0f
#define SCROLL_H 6.0f
static void scroll_arrows(void) {
    f32 pulse = sinf(animFloat * 0.65) * 60.0f + 195.0f;
    s32 last = page.count > 0 ? page.count - 1 : 0;
    G64ScrollArrows(SCROLL_X, MENU_TOP - MENU_STEP / 2.0f + 4.0f,
                    MENU_TOP + last * MENU_STEP + MENU_STEP / 2.0f - 6.0f, page.scrollUp, page.scrollDown, SCROLL_W,
                    SCROLL_H, 0xFFFF60, pulse > 255.0f ? 255 : (s32)pulse);
}

/* The notes' first line and the distance from one line to the next. The notes stand below the rows (top and step,
   as row_layout gives them). */
#define NOTE_STYLE_MID 239
#define NOTE_STYLE_TOP 46.0f
static void note_places(f32 top, f32 step, f32 *at, f32 *lineGap) {
    f32 y = page.count > 0 ? top + page.count * step - step / 2.0f + 8.0f : 60.0f;
    f32 gap = 9.0f;
    /* The menu's other styles fill the left side with rows: the notes stand at the right, above the panels. */
    if (rows_style() != G64_TITLE_STYLE_GLOVER) {
        s32 tops[TITLE_PANELS], bottoms[TITLE_PANELS];
        panel_places(tops, bottoms);
        y = NOTE_STYLE_TOP;
        /* Tall panels, as with many players: the notes stand higher, down from the tag. */
        if (page.panelCount > 0 && y + page.noteCount * gap + 4.0f > tops[0])
            y = tops[0] - page.noteCount * gap - 4.0f;
        if (y < TAG_TOP + TAG_H + 4.0f)
            y = TAG_TOP + TAG_H + 4.0f;
        *at = y;
        *lineGap = gap;
        return;
    }
    /* In the menu's layout the notes start just below the last bar. */
    if (page.menu && page.count > 0)
        y = top + (page.count - 1) * step + MENU_NOTE_GAP;
    if (page.big[0] && !page.menu)
        y += 30.0f;
    /* The lines close up when they don't fit below the rows (the small font at this size is 7 points high). Only
       when they still don't fit do they move up. */
    if (page.noteCount > 0 && page.noteCount * gap > 226.0f - y) {
        gap = (226.0f - y) / page.noteCount;
        if (gap < 7.0f) {
            gap = 7.0f;
        }
    }
    if (y > 226.0f - page.noteCount * gap) {
        y = 226.0f - page.noteCount * gap;
    }
    *at = y;
    *lineGap = gap;
}

/* The panels' and the tag's dark glass, drawn after the bars and before the text (object.c). */
/* The keyboard's places: its panel's top, each key's box. A row of letters has ten places; the last row's keys share
   its width. */
#define KEY_H 13
#define KEY_COLS 10
#define KEY_TEXT 18
static s32 keyboard_rows(void) {
    s32 i, rows = 0;
    for (i = 0; i < keyboard.count; i++)
        if (keyboard.row[i] + 1 > rows)
            rows = keyboard.row[i] + 1;
    return rows;
}

static s32 keyboard_top(void) {
    return PANEL_BOTTOM - (PANEL_HEAD + KEY_TEXT + keyboard_rows() * KEY_H + 6);
}

static void key_box(s32 i, f32 *x0, f32 *y0, f32 *x1, f32 *y1) {
    f32 left = PANEL_X0 + 5.0f, width = (f32)(PANEL_X1 - PANEL_X0 - 10);
    s32 k, at = 0, inRow = 0;
    for (k = 0; k < keyboard.count; k++) {
        if (keyboard.row[k] != keyboard.row[i])
            continue;
        if (k < i)
            at++;
        inRow++;
    }
    if (keyboard.flags[i] & G64_TITLE_KEY_WIDE) {
        *x0 = left + width * at / inRow;
        *x1 = left + width * (at + 1) / inRow;
    } else {
        *x0 = left + width * at / KEY_COLS;
        *x1 = left + width * (at + 1) / KEY_COLS;
    }
    *y0 = (f32)(keyboard_top() + PANEL_HEAD + KEY_TEXT + keyboard.row[i] * KEY_H);
    *y1 = *y0 + KEY_H - 2.0f;
    *x1 -= 1.5f;
}

static void keyboard_draw(void) {
    s32 i, top = keyboard_top();
    prim(0xFFFFFF, 40);
    round_rect(PANEL_X0, top, PANEL_X1, PANEL_BOTTOM, 5.0f);
    prim(0x080C20, 190);
    round_rect(PANEL_X0 + 0.5f, top + 0.5f, PANEL_X1 - 0.5f, PANEL_BOTTOM - 0.5f, 4.6f);
    /* The text's line, then the keys: the chosen key in the bars' red, the others on the panel's light glass. */
    prim(0xFFFFFF, 22);
    round_rect(PANEL_X0 + 5, top + PANEL_HEAD, PANEL_X1 - 5, top + PANEL_HEAD + KEY_TEXT - 3, 2.5f);
    for (i = 0; i < keyboard.count; i++) {
        f32 x0, y0, x1, y1;
        key_box(i, &x0, &y0, &x1, &y1);
        if (keyboard.flags[i] & G64_TITLE_KEY_CHOSEN)
            prim(0xC02818, 235);
        else
            prim(0xFFFFFF, 30);
        round_rect(x0, y0, x1, y1, 2.0f);
    }
}

static void keyboard_text(void) {
    s32 i, top = keyboard_top();
    char shown[40];
    const char *t = keyboard.text, *small = keyboard.small;
    f32 x = PANEL_X0 + 9, y = top + PANEL_HEAD + 3;
    text(PANEL_X0 + 7, top + 4, 0xFFFFFF, 255, 0.4f, 0, keyboard.heading, 0);
    /* The text's end shows when it is longer than the line. */
    snprintf(shown, sizeof shown, "%s", t);
    while (shown[0] && width_of(shown, 1, 0.5f) > PANEL_X1 - PANEL_X0 - 18) {
        memmove(shown, shown + 1, strlen(shown));
        small++;
    }
    /* In runs of one case, as a row's value. */
    for (i = 0; shown[i] != 0;) {
        char run[40];
        s32 n = 0, kind = small[i];
        f32 scale = kind == 1 ? 0.375f : 0.5f;
        while (shown[i] != 0 && small[i] == kind)
            run[n++] = shown[i++];
        run[n] = 0;
        text((s32)x, (s32)(y + (kind == 2 ? 4.0f : (0.5f - scale) * 17.0f)), 0xFFFFFF, 255, scale, 1, run, 0);
        x += width_of(run, 1, scale);
    }
    for (i = 0; i < keyboard.count; i++) {
        f32 x0, y0, x1, y1, scale = (keyboard.flags[i] & G64_TITLE_KEY_SMALL) ? 0.3f : 0.4f, w;
        key_box(i, &x0, &y0, &x1, &y1);
        w = width_of(keyboard.label[i], 1, scale);
        text((s32)((x0 + x1 - w) / 2.0f),
             (s32)(y0 + ((keyboard.flags[i] & G64_TITLE_KEY_SMALL) ? 4.0f : keyboard.low[i] ? 6.5f : 2.5f)),
             (keyboard.flags[i] & G64_TITLE_KEY_CHOSEN) ? 0xFFFF60 : 0xFFFFFF, 255, scale, 1, keyboard.label[i], 0);
    }
}

/* The menu's styles other than Glover's bars (G64TitleStyle). The rows are flat shapes and the large font: they
   stay readable at a small size, and a page shows more rows.

   LIST: a column of rows on dark glass. BANDS: slanted bands from the picture's left edge. TILES: a grid of tiles,
   five across, on a page that has room for it; such a page has names alone, no notes, no keyboard, no glove and at
   most one small panel, which lies along the bottom. Another page in the TILES style looks as LIST does. WHEEL: the
   chosen row large in the middle, the rows before and after smaller, above and below it. */
typedef struct {
    f32 x0, y0, x1, y1;
} RowBox;

#define LIST_X0 14.0f
#define LIST_X1 158.0f
#define LIST_TOP 46.0f
#define LIST_STEP 12.4f
#define BAND_TOP 46.0f
#define BAND_STEP 22.5f
#define BAND_LEAN 7.0f
#define BAND_END 132.0f
#define BAND_END_CHOSEN 150.0f
#define TILE_X0 12.0f
#define TILE_TOP 46.0f
#define TILE_W 56.0f
#define TILE_H 30.0f
#define TILE_STEP_X 60.0f
#define TILE_STEP_Y 33.0f
#define TILE_COLUMNS 5
#define WHEEL_MID 136.0f
#define WHEEL_X0 18.0f
#define WHEEL_X1 158.0f
#define NAVY 0x1A2678
#define GOLD 0xFFD21F
/* A gray row stays chosen after its own press made it gray: its edge and ground. */
#define OFF_EDGE 0x9A9A9A
#define OFF_FILL 0x23263A
/* A value's minus and plus stand at the row's right end in these styles. */
#define STYLE_ARROWS 22.0f
/* The middle of the large font's letters lies this far below a text's place, at a scale of 1. */
#define STYLE_TEXT_MID 9.0f

static s32 titleStyle;

void G64TitleStyle(int style) {
    titleStyle = style > 0 && style < G64_TITLE_STYLES ? style : G64_TITLE_STYLE_GLOVER;
}

/* The style the page is drawn in. The first start screen's layout has Glover's bars only. */
static s32 style_now(void) {
    return page.menu ? titleStyle : G64_TITLE_STYLE_GLOVER;
}

int G64TitleRowsShown(void) {
    switch (titleStyle) {
        case G64_TITLE_STYLE_LIST:
        case G64_TITLE_STYLE_TILES: return 15;
        case G64_TITLE_STYLE_BANDS: return 8;
        case G64_TITLE_STYLE_WHEEL: return 9;
        default: return G64_TITLE_ROWS;
    }
}

int G64TitleCentered(void) {
    return titleStyle == G64_TITLE_STYLE_WHEEL;
}

static void style_decide(void);
int G64TitleColumns(void) {
    if (!barsMade)
        return 1;
    style_decide();
    return gridOn ? TILE_COLUMNS : 1;
}

/* Decides whether the page shows the grid, and wraps the panels' paragraphs for the width they then have. */
static void style_decide(void) {
    s32 i, want = style_now() == G64_TITLE_STYLE_TILES && !keyboard.on && !page.showGlove && page.noteCount == 0 &&
                  page.panelCount <= 1;
    for (i = 0; want && i < page.count; i++)
        if ((page.rows[i].flags & (G64_TITLE_ARROWS | G64_TITLE_TEXT)) || page.rows[i].fill >= 0)
            want = 0;
    if (want && page.panelCount == 1 && (page.panels[0].big[0] || page.panels[0].count > 5))
        want = 0;
    for (;;) {
        gridOn = want;
        for (i = 0; i < page.panelCount; i++) {
            TitlePanel *p = &page.panels[i];
            if (p->lineCount < 0 || p->wrapGrid != gridOn) {
                p->lineCount = -1;
                p->wrapGrid = gridOn;
                wrap_about(p);
            }
        }
        /* A paragraph too long for the strip: the page shows the list. */
        if (!want || page.panelCount == 0 || page.panels[0].lineCount <= 7)
            break;
        want = 0;
    }
}

/* The style the rows are drawn in: TILES without its grid is LIST. */
static s32 rows_style(void) {
    s32 st = style_now();
    return st == G64_TITLE_STYLE_TILES && !gridOn ? G64_TITLE_STYLE_LIST : st;
}

/* The wheel's place for a row d rows from the chosen one: its middle and the size of its letters. */
static f32 wheel_y(s32 d) {
    s32 ad = d < 0 ? -d : d;
    return d == 0 ? WHEEL_MID : WHEEL_MID + (d > 0 ? 1.0f : -1.0f) * (11.0f + ad * 19.0f - ad * ad * 1.3f);
}

static f32 wheel_scale(s32 d) {
    s32 ad = d < 0 ? -d : d;
    return d == 0 ? 0.8f : 0.56f - ad * 0.05f;
}

static void row_box(s32 i, RowBox *b) {
    s32 sel = i == page.selected;
    switch (rows_style()) {
        case G64_TITLE_STYLE_BANDS:
            b->x0 = 0.0f;
            b->x1 = (sel ? BAND_END_CHOSEN : BAND_END) + BAND_LEAN;
            b->y0 = BAND_TOP + i * BAND_STEP;
            b->y1 = b->y0 + 19.0f;
            break;
        case G64_TITLE_STYLE_TILES:
            b->x0 = TILE_X0 + (i % TILE_COLUMNS) * TILE_STEP_X;
            b->y0 = TILE_TOP + (i / TILE_COLUMNS) * TILE_STEP_Y;
            b->x1 = b->x0 + TILE_W;
            b->y1 = b->y0 + TILE_H;
            break;
        case G64_TITLE_STYLE_WHEEL: {
            s32 d = i - page.selected, ad = d < 0 ? -d : d;
            f32 h = wheel_scale(d) * 21.0f;
            b->x0 = WHEEL_X0 + ad * ad * 4.5f;
            b->x1 = WHEEL_X1;
            b->y0 = wheel_y(d) - h / 2.0f;
            b->y1 = b->y0 + h;
            break;
        }
        default:
            b->x0 = LIST_X0;
            b->x1 = LIST_X1;
            b->y0 = LIST_TOP + i * LIST_STEP;
            b->y1 = b->y0 + 11.0f;
            break;
    }
}

/* A band: a rectangle whose right end leans, its top farther right. */
static void band(f32 x0, f32 y0, f32 x1, f32 y1, f32 lean) {
    s32 q, rows = (s32)((y1 - y0) * 4.0f);
    for (q = 0; q < rows; q++) {
        f32 off = lean * (1.0f - (q + 0.5f) / rows);
        fill_quarters((s32)(x0 * 4.0f), (s32)(y0 * 4.0f) + q, (s32)((x1 + off) * 4.0f), (s32)(y0 * 4.0f) + q + 1);
    }
}

/* A slider's track in these styles: along the row's foot. */
static void style_track(const RowBox *b, f32 *x0, f32 *x1, f32 *y) {
    *x0 = b->x0 + 6.0f;
    *x1 = b->x1 - STYLE_ARROWS - 6.0f;
    *y = b->y1 - 2.0f;
}

static void style_track_at(s32 i, f32 *x0, f32 *x1, f32 *y) {
    RowBox b;
    row_box(i, &b);
    style_track(&b, x0, x1, y);
}

/* The styles' shapes, under the text: called where the panels' glass is drawn. */
static void style_shapes(void) {
    static const u32 hues[8] = {0xFF5A5A, 0xFFA030, 0xFFE040, 0x70E050, 0x40D0C0, 0x50A0FF, 0x9A78FF, 0xE868D8};
    s32 st = rows_style(), i;
    RowBox b;
    if (st == G64_TITLE_STYLE_GLOVER || page.count == 0)
        return;
    if (st == G64_TITLE_STYLE_LIST) {
        f32 bottom = LIST_TOP + page.count * LIST_STEP + 1.5f;
        prim(0xFFFFFF, 40);
        round_rect(LIST_X0 - 4.0f, LIST_TOP - 3.0f, LIST_X1 + 4.0f, bottom, 5.0f);
        prim(0x080C20, 190);
        round_rect(LIST_X0 - 3.5f, LIST_TOP - 2.5f, LIST_X1 + 3.5f, bottom - 0.5f, 4.6f);
    } else if (st == G64_TITLE_STYLE_WHEEL) {
        prim(0xFFFFFF, 40);
        round_rect(3.0f, 43.0f, WHEEL_X1 + 2.0f, 233.0f, 5.0f);
        prim(0x080C20, 170);
        round_rect(3.5f, 43.5f, WHEEL_X1 + 1.5f, 232.5f, 4.6f);
        prim(GOLD, 255);
        round_rect(9.0f, WHEEL_MID - 12.0f, 12.0f, WHEEL_MID + 12.0f, 1.5f);
    }
    for (i = 0; i < page.count; i++) {
        s32 sel = i == page.selected, off = page.rows[i].flags & G64_TITLE_OFF;
        row_box(i, &b);
        if (st == G64_TITLE_STYLE_LIST) {
            if (sel) {
                prim(off ? OFF_EDGE : GOLD, 255);
                round_rect(b.x0 - 1.0f, b.y0 - 0.8f, b.x1 + 1.0f, b.y1 + 0.8f, 3.0f);
                prim(off ? OFF_FILL : NAVY, 255);
                round_rect(b.x0, b.y0 + 0.2f, b.x1, b.y1 - 0.2f, 2.4f);
            } else {
                prim(0xFFFFFF, 20);
                round_rect(b.x0, b.y0, b.x1, b.y1, 2.5f);
            }
        } else if (st == G64_TITLE_STYLE_BANDS) {
            f32 end = b.x1 - BAND_LEAN;
            if (sel) {
                prim(0x000000, 150);
                band(0.0f, b.y0 + 2.0f, end + 4.0f, b.y1 + 2.0f, BAND_LEAN);
                prim(off ? OFF_EDGE : GOLD, 255);
                band(0.0f, b.y0 - 0.8f, end, b.y1 + 0.8f, BAND_LEAN);
                prim(off ? OFF_FILL : NAVY, 255);
                band(0.0f, b.y0 + 0.6f, end - 8.0f, b.y1 - 0.6f, BAND_LEAN * 0.9f);
            } else {
                prim(0x10143A, off ? 130 : 215);
                band(0.0f, b.y0, end - 4.0f, b.y1, BAND_LEAN);
                prim(0xE02020, off ? 130 : 255);
                {
                    /* The band's red end, with the same lean. */
                    s32 q, rows = (s32)((b.y1 - b.y0) * 4.0f);
                    for (q = 0; q < rows; q++) {
                        f32 o = BAND_LEAN * (1.0f - (q + 0.5f) / rows);
                        fill_quarters((s32)((end - 4.0f + o) * 4.0f), (s32)(b.y0 * 4.0f) + q, (s32)((end + o) * 4.0f),
                                      (s32)(b.y0 * 4.0f) + q + 1);
                    }
                }
            }
        } else if (st == G64_TITLE_STYLE_TILES) {
            if (sel) {
                prim(off ? OFF_EDGE : GOLD, 255);
                round_rect(b.x0 - 2.5f, b.y0 - 2.5f, b.x1 + 2.5f, b.y1 + 2.5f, 7.0f);
            }
            prim(sel ? off ? OFF_FILL : NAVY : 0x0C1028, sel ? 255 : off ? 120 : 205);
            round_rect(b.x0, b.y0, b.x1, b.y1, 5.0f);
            prim(hues[(page.first + i) % 8], off ? 110 : 255);
            round_rect(b.x0 + 4.0f, b.y0 + 2.5f, b.x1 - 4.0f, b.y0 + 5.0f, 1.2f);
        }
        /* A slider: a dark track, and its fill up to the value. */
        if (page.rows[i].fill >= 0) {
            f32 x0, x1, y;
            style_track(&b, &x0, &x1, &y);
            if (st == G64_TITLE_STYLE_LIST) {
                /* A list's row has no room under its letters: the row's own ground is the slider. */
                prim(off ? 0x4A4A4A : 0x2F6FB0, 255);
                if (page.rows[i].fill > 0)
                    round_rect(x0, b.y0 + 0.2f, x0 + (x1 - x0) * page.rows[i].fill / 1000.0f, b.y1 - 0.2f, 1.0f);
                continue;
            }
            prim(0x080C20, 200);
            round_rect(x0 - 1.0f, y - 1.0f, x1 + 1.0f, y + 2.0f, 1.5f);
            prim(off ? 0x9A9A9A : GOLD, 255);
            if (page.rows[i].fill > 0)
                round_rect(x0, y - 0.3f, x0 + (x1 - x0) * page.rows[i].fill / 1000.0f, y + 1.2f, 0.75f);
        }
    }
    gDPPipeSync(glistp++);
}

/* A row's text in these styles: the label with a black outline and the value without one, as on a bar. It starts at
   x, or has its middle there (centre), with its letters' middle at height mid, and is at most room wide. base is
   the size of a row that isn't chosen; the chosen row's is big. Letters that don't fit get smaller, down to
   LEAST_SIZE of base, or LEAST_LETTERS; then the text is cut, with "...". */
static void style_line(s32 i, f32 x, f32 room, f32 mid, f32 base, f32 big, s32 centre, f32 pulse, s32 alphaAll) {
    TitleRow *r = &page.rows[i];
    s32 flags = r->flags, off = flags & G64_TITLE_OFF, sel = i == page.selected, skip = 0;
    char label[44], value[44], line[96];
    f32 scale, least = base * LEAST_SIZE < LEAST_LETTERS ? base * LEAST_SIZE : LEAST_LETTERS;
    s32 alpha = off ? 110 : alphaAll;
    u32 glow = sel && !off ? chosen_glow(pulse) : 0;
    u32 rgb = off ? 0x9A9A9A : sel ? 0xFFFFFF : 0xD2D2D2;
    snprintf(label, sizeof label, "%s", r->label);
    snprintf(value, sizeof value, "%s", r->value);
    if (flags & G64_TITLE_TEXT) {
        s32 n = strlen(value);
        if (n < (s32)sizeof value - 1) {
            value[n] = sel && (frameCount2 & 8) ? '-' : ' ';
            value[n + 1] = 0;
        }
    }
    bar_line(line, sizeof line, label, value, skip);
    scale = sel ? big : base;
    if (drawn_width(line, scale) > room)
        scale = room / drawn_width(line, 1.0f);
    if (scale < least) {
        scale = least;
        if ((flags & G64_TITLE_TEXT) && value[0]) {
            while (drawn_width(line, scale) > room && value[skip + 1] != 0) {
                skip++;
                bar_line(line, sizeof line, label, value, skip);
            }
        } else {
            /* The longer of the two loses its end: LEVEL and PACK keep their names whole, and a mod's ON or OFF
               stays. */
            char *cut = strlen(value) > strlen(label) && label[0] ? value : label, full[44];
            s32 n;
            snprintf(full, sizeof full, "%s", value[0] && label[0] ? cut : line);
            n = (s32)strlen(full);
            if (!(value[0] && label[0]))
                value[0] = 0;
            while (drawn_width(line, scale) > room && n > 1) {
                n--;
                snprintf(cut, sizeof value, "%.*s...", n, full);
                bar_line(line, sizeof line, label, value, skip);
            }
        }
    }
    {
        f32 width = drawn_width(line, scale);
        s32 x0 = (s32)(centre ? x - width / 2.0f : x), k = label[0] ? (s32)strlen(label) + 1 : 0;
        s32 ty = (s32)(mid - scale * STYLE_TEXT_MID);
        if (value[0] && label[0] && !off) {
            f32 vx = x0 + drawn_width(label, scale) + drawn_width(" ", scale);
            if (flags & G64_TITLE_CASE) {
                const char *v = line + k;
                s32 at = 0, len = (s32)strlen(v);
                while (at < len) {
                    char run[64];
                    s32 sm = small_at(r, at, skip), m = 0;
                    f32 rs = sm == 1 ? scale * 0.75f : scale;
                    f32 drop = sm == 2 ? scale * 9.0f : (scale - rs) * 17.0f;
                    while (at < len && m < 63 && small_at(r, at, skip) == sm)
                        run[m++] = v[at++];
                    run[m] = 0;
                    large_text((s32)vx, (s32)(ty + drop), rgb, alpha, rs, run, 0);
                    vx += drawn_width(run, rs);
                }
            } else {
                large_text((s32)vx, ty, (flags & G64_TITLE_HERE) ? HERE_TINT : rgb, alpha, scale, line + k, 0);
            }
            outlined(x0, ty, rgb, alpha, scale, label, 0, glow);
        } else {
            outlined(x0, ty, rgb, off ? 230 : alpha, scale, line, off, glow);
        }
    }
}

/* The rows of these styles: their text, their places for the mouse, and the pointer's place. */
static void style_rows(f32 pulse) {
    s32 st = rows_style(), i;
    RowBox b;
    for (i = 0; i < page.count; i++) {
        s32 sel = i == page.selected, flags = page.rows[i].flags;
        f32 mid, pad = flags & G64_TITLE_ARROWS ? STYLE_ARROWS : 0.0f;
        row_box(i, &b);
        mid = (b.y0 + b.y1) / 2.0f;
        if (st == G64_TITLE_STYLE_LIST) {
            style_line(i, b.x0 + 6.0f, b.x1 - b.x0 - 10.0f - pad, mid, 0.4f, 0.42f, 0, pulse, 255);
        } else if (st == G64_TITLE_STYLE_BANDS) {
            /* Only the chosen band, which is longer, has a minus and a plus. */
            style_line(i, sel ? 18.0f : 12.0f, b.x1 - BAND_LEAN - (sel ? 34.0f + pad : 22.0f), mid, 0.48f, 0.56f, 0,
                       pulse, 255);
        } else if (st == G64_TITLE_STYLE_WHEEL) {
            s32 d = i - page.selected, ad = d < 0 ? -d : d;
            if (ad > 4) {
                b.x0 = b.x1 = b.y0 = b.y1 = -100.0f;
            } else {
                /* Only the chosen row has a minus and a plus, and a little room between the minus and the value. */
                f32 s = wheel_scale(d), end = d == 0 && pad > 0.0f ? pad + 6.0f : 4.0f;
                style_line(i, b.x0, b.x1 - b.x0 - end, mid, s, s, 0, pulse, d == 0 ? 255 : 245 - ad * 30);
            }
        } else {
            /* A tile: a long name of two or more words in two lines, and the row's value small at the tile's foot. */
            TitleRow *r = &page.rows[i];
            s32 off = flags & G64_TITLE_OFF;
            u32 rgb = off ? 0x9A9A9A : sel ? 0xFFFFFF : 0xD2D2D2;
            u32 glow = sel && !off ? chosen_glow(pulse) : 0;
            char part[2][44];
            char *sp, *split = NULL;
            f32 cx = (b.x0 + b.x1) / 2.0f, at = mid + 2.5f;
            s32 lines, k, half = (s32)strlen(r->label) / 2;
            snprintf(part[0], sizeof part[0], "%s", r->label);
            part[1][0] = 0;
            if (drawn_width(part[0], 0.42f) > TILE_W - 6.0f)
                for (sp = strchr(part[0], ' '); sp != NULL; sp = strchr(sp + 1, ' '))
                    if (split == NULL || abs((s32)(sp - part[0]) - half) < abs((s32)(split - part[0]) - half))
                        split = sp;
            if (split != NULL) {
                snprintf(part[1], sizeof part[1], "%s", split + 1);
                *split = 0;
            }
            lines = part[1][0] ? 2 : 1;
            if (r->value[0])
                at -= lines == 2 ? 4.4f : 3.5f;
            for (k = 0; k < lines; k++) {
                char *s = part[k];
                /* Two lines above a value: smaller letters, between the tile's color and the value. */
                f32 scale = lines == 2 && r->value[0] ? 0.34f : 0.42f, w = drawn_width(s, 1.0f);
                if (w * scale > TILE_W - 6.0f)
                    scale = (TILE_W - 6.0f) / w;
                if (scale < 0.42f * LEAST_SIZE) {
                    char full[44];
                    s32 n;
                    scale = 0.42f * LEAST_SIZE;
                    snprintf(full, sizeof full, "%s", s);
                    for (n = (s32)strlen(full) - 1; n > 1 && drawn_width(s, scale) > TILE_W - 6.0f; n--)
                        snprintf(s, sizeof part[0], "%.*s...", n, full);
                }
                w = drawn_width(s, scale);
                outlined((s32)(cx - w / 2.0f),
                         (s32)(at + (k - (lines - 1) / 2.0f) * (r->value[0] ? 7.0f : 10.5f) - scale * STYLE_TEXT_MID),
                         rgb, off ? 230 : 255, scale, s, off, glow);
            }
            if (r->value[0]) {
                f32 w = width_of(r->value, 1, 0.36f);
                text((s32)(cx - w / 2.0f), (s32)(b.y1 - 9.5f), off ? 0x9A9A9A : GOLD, 255, 0.36f, 1, r->value, 0);
            }
        }
        /* A band's leaning end holds no minus or plus. */
        if (st == G64_TITLE_STYLE_BANDS)
            b.x1 -= BAND_LEAN + 10.0f;
        hits.x0[i] = b.x0;
        hits.x1[i] = b.x1;
        hits.y0[i] = b.y0;
        hits.y1[i] = b.y1;
        if (st == G64_TITLE_STYLE_LIST) {
            /* The rows of a list touch: no gap that the mouse falls through. */
            hits.y0[i] = b.y0 - (LIST_STEP - 11.0f) / 2.0f;
            hits.y1[i] = hits.y0[i] + LIST_STEP;
        }
        if (sel && (flags & G64_TITLE_ARROWS)) {
            text((s32)(b.x1 - 16.0f), (s32)(mid + 3.0f), 0xFFFF60, 255, 0.6f, 1, "-", 1);
            text((s32)(b.x1 - 6.0f), (s32)(mid + 3.0f), 0xFFFF60, 255, 0.6f, 1, "+", 1);
        }
    }
    /* No glove beside the chosen row: the row's own look shows it. The glove is the mouse's pointer only. */
    aimBallX = -60;
    aimBallY = 120;
    if (!pointerOn) {
        ballPicOL.x = -60.0f;
        ballPicOL.y = 120.0f;
    }
}

/* The arrows of a page that scrolls, in these styles. */
static void style_arrows(void) {
    f32 pulse = sinf(animFloat * 0.65) * 60.0f + 195.0f;
    s32 alpha = pulse > 255.0f ? 255 : (s32)pulse, st = rows_style();
    RowBox first, last;
    if (page.count == 0)
        return;
    row_box(0, &first);
    row_box(page.count - 1, &last);
    if (st == G64_TITLE_STYLE_BANDS) {
        G64ScrollArrows(BAND_END_CHOSEN + 9.0f, first.y0 + 3.0f, last.y1 - 3.0f, page.scrollUp, page.scrollDown,
                        SCROLL_W, SCROLL_H, 0xFFFF60, alpha);
    } else if (st == G64_TITLE_STYLE_WHEEL) {
        /* The wheel shows the rows before and after the chosen one: it needs no arrows. */
    } else {
        G64ScrollArrows(st == G64_TITLE_STYLE_TILES ? 6.0f : 5.0f, first.y0 + 3.0f, last.y1 - 3.0f, page.scrollUp,
                        page.scrollDown, st == G64_TITLE_STYLE_TILES ? SCROLL_W : 7.0f, SCROLL_H, 0xFFFF60, alpha);
    }
}

void G64TitlePanelsDraw(void) {
    s32 top[TITLE_PANELS], bottom[TITLE_PANELS], i, k;
    if (!page.on || !page.menu || !barsMade)
        return;
    gDPPipeSync(glistp++);
    gDPSetCycleType(glistp++, G_CYC_1CYCLE);
    gDPSetRenderMode(glistp++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(glistp++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    style_decide();
    style_shapes();
    panel_places(top, bottom);
    if (keyboard.on)
        keyboard_draw();
    for (i = 0; i < page.panelCount && !keyboard.on; i++) {
        TitlePanel *p = &page.panels[i];
        s32 y = top[i] + PANEL_HEAD + (p->big[0] ? PANEL_BIG : 0) + p->lineCount * PANEL_LINE + (p->lineCount ? 4 : 0);
        if (gridOn)
            y = top[i] + 3;
        /* A thin light edge, then the dark glass inside it. */
        prim(0xFFFFFF, 40);
        round_rect(PANEL_X0, top[i], PANEL_X1, bottom[i], 5.0f);
        prim(0x080C20, 190);
        round_rect(PANEL_X0 + 0.5f, top[i] + 0.5f, PANEL_X1 - 0.5f, bottom[i] - 0.5f, 4.6f);
        for (k = 0; k < p->count; k++, y += PANEL_ROW) {
            PanelRow *r = &p->rows[k];
            prim(0xFFFFFF, 22);
            round_rect(PANEL_ROWS_X0 + 5, y, PANEL_X1 - 5, y + PANEL_ROW - 2, 2.5f);
            if (r->tag[0]) {
                f32 w = width_of(r->tag, 1, 0.38f) + 8.0f;
                prim(0x3A3010, 200);
                round_rect(PANEL_X1 - 8 - w, y + 2, PANEL_X1 - 8, y + PANEL_ROW - 4, 3.5f);
            }
            if (r->mark & G64_TITLE_COLOR_SET) {
                prim(r->mark & 0xFFFFFF, 255);
                round_rect(PANEL_ROWS_X0 + 9, y + 3.5f, PANEL_ROWS_X0 + 14, y + PANEL_ROW - 5.5f, 2.5f);
            }
        }
    }
    if (page.tag[0]) {
        s32 w = tag_width();
        prim(0x080C20, 170);
        round_rect(TAG_RIGHT - w, TAG_TOP, TAG_RIGHT, TAG_TOP + TAG_H, 5.5f);
    }
    if (page.version[0]) {
        f32 w = width_of(page.version, 1, 0.36f) + 10.0f;
        prim(0x080C20, 170);
        round_rect(VERSION_LEFT, VERSION_TOP, VERSION_LEFT + w, VERSION_TOP + 10.0f, 5.0f);
    }
    /* The notes on the same dark glass as the tag: the backdrop moves behind them. */
    if (page.noteCount > 0) {
        f32 y, gap, w = 0.0f;
        f32 mid = rows_style() != G64_TITLE_STYLE_GLOVER ? NOTE_STYLE_MID : MENU_MID;
        note_places(MENU_TOP, MENU_STEP, &y, &gap);
        for (i = 0; i < page.noteCount; i++) {
            f32 n = width_of(page.notes[i], 1, 0.45f);
            if (n > w)
                w = n;
        }
        prim(0x080C20, 170);
        round_rect(mid - w / 2.0f - 6.0f, y - 2.0f, mid + w / 2.0f + 6.0f,
                   y + (page.noteCount - 1) * gap + 9.0f, 4.0f);
    }
    /* The sliders: a dark track, and its fill up to the value. */
    for (i = 0; i < hits.count && i < page.count && rows_style() == G64_TITLE_STYLE_GLOVER; i++) {
        f32 x0, x1, y;
        if (page.rows[i].fill < 0)
            continue;
        fill_track(i, &x0, &x1, &y);
        prim(0x080C20, 200);
        round_rect(x0 - 1.0f, y - 1.0f, x1 + 1.0f, y + 2.5f, 1.5f);
        prim((page.rows[i].flags & G64_TITLE_OFF) ? 0x9A9A9A : 0xFFD21F, 255);
        if (page.rows[i].fill > 0)
            round_rect(x0, y, x0 + (x1 - x0) * page.rows[i].fill / 1000.0f, y + 1.5f, 0.75f);
    }
    gDPPipeSync(glistp++);
    if (rows_style() != G64_TITLE_STYLE_GLOVER)
        style_arrows();
    else
        scroll_arrows();
}

/* The panels' and the tag's text, for the game to draw over the glass. */
static void panels_text(void) {
    s32 top[TITLE_PANELS], bottom[TITLE_PANELS], i, k;
    panel_places(top, bottom);
    if (keyboard.on)
        keyboard_text();
    for (i = 0; i < page.panelCount && !keyboard.on; i++) {
        TitlePanel *p = &page.panels[i];
        s32 y = top[i] + PANEL_HEAD;
        {
            char heading[48];
            s32 n = (s32)strlen(p->heading), room = (gridOn && p->count ? PANEL_SPLIT : PANEL_X1) - PANEL_X0 - 14;
            snprintf(heading, sizeof heading, "%s", p->heading);
            while (n > 1 && width_of(heading, 0, 0.4f) > room)
                snprintf(heading, sizeof heading, "%.*s...", --n, p->heading);
            text(PANEL_X0 + 7, top[i] + 4, 0xFFFFFF, 255, 0.4f, 0, heading, 0);
        }
        if (p->big[0]) {
            text(PANEL_X0 + 7, y + 1, 0xFFFFFF, 255, 0.75f, 0, p->big, 0);
            y += PANEL_BIG;
        }
        for (k = 0; k < p->lineCount; k++, y += PANEL_LINE)
            text(PANEL_X0 + 8, y + 1, 0xD8DCF0, 255, ABOUT_SCALE, 1, p->lines[k], 0);
        if (p->lineCount)
            y += 4;
        if (gridOn)
            y = top[i] + 3;
        for (k = 0; k < p->count; k++, y += PANEL_ROW) {
            PanelRow *r = &p->rows[k];
            s32 x = PANEL_ROWS_X0 + ((r->mark & G64_TITLE_COLOR_SET) ? 18 : 10);
            text(x, y + 3, 0xFFFFFF, 255, 0.42f, 1, r->text, 0);
            if (r->tag[0]) {
                f32 w = width_of(r->tag, 1, 0.38f);
                text(PANEL_X1 - 12 - (s32)w, y + 3, 0xFFD21F, 255, 0.38f, 1, r->tag, 0);
            }
        }
    }
    if (page.tag[0]) {
        text(TAG_RIGHT - tag_width() + 6, TAG_TOP + 2, 0xFFFFFF, 255, 0.42f, 1, page.tag, 0);
    }
    if (page.version[0]) {
        text(VERSION_LEFT + 5, VERSION_TOP + 2, 0xD8DCF0, 255, 0.36f, 1, page.version, 0);
    }
}

u32 G64TitleTint(Actor *a);
s32 G64TitleMenu(void);

/* The title screen's frame while the start screen is on. MainTitleWait calls this instead of its own menu. */
s32 G64TitleMenu(void) {
    s32 i;
    f32 top, step, size, textSize, spinDecay;
    s32 mid = page.menu ? MENU_MID : MID;
    f32 barScale = page.menu ? MENU_BAR_SCALE : BAR_SCALE;
    f32 pulse = sinf(animFloat * 0.65) * 90.0f + 128.0f + 38.0f;

    ready = 1;
    cameFromTitle = FALSE;
    /* No attract demo while the player reads the menu. */
    demoTimer = 600;
    for (i = 0; i < 6; i++) {
        if (gloverOL[i].x < 44.0f) {
            gloverOL[i].x += 2.0f * deltaTime;
        }
    }
    if (numForegroundObjects < 5) {
        return FALSE;
    }
    if (!barsMade && numForegroundObjects == 5) {
        for (i = 0; i < 3; i++) {
            initFGObject("newwave.ndo", -15.0f, 0.0f, 400.0f, 0.0f, 0.0f, 3.14f, 1.0f, 1.0f, 1.0f, 255);
            InitActorStructures(foregroundObjects[numForegroundObjects - 1], 4);
            AnimateActor(foregroundObjects[numForegroundObjects - 1], 0, 1, 1, 0.9f + i * 0.1f);
        }
        /* The player's glove and ball: the game's own models, from its generic banks, which the title screen doesn't
           load. The textures come first: the objects find theirs when they load. */
        LoadTextureBank(GENERIC_TEX_BANK);
        LoadObjectBank(1);
        initFGObject("goodglov.ndo", 5000.0f, 0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 255);
        InitActorStructures(foregroundObjects[PLAYER_GLOVE], 4);
        AnimateActor(foregroundObjects[PLAYER_GLOVE], HANDANIM_STAND, 1, 0, 0.0f);
        initFGObject("gball.ndo", 5000.0f, 0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 255);
        textGfx[0] = (Gfx *)JallocAlloc(TEXT_GFX * sizeof(Gfx), 0, "G64Text0");
        textGfx[1] = (Gfx *)JallocAlloc(TEXT_GFX * sizeof(Gfx), 0, "G64Text1");
        barsMade = 1;
    }
    if (!barsMade) {
        return FALSE;
    }
    style_decide();
    if (page.selected != lastSelected || page.count != lastCount) {
        if (page.selected >= 0 && page.selected < G64_TITLE_ROWS_MAX) {
            jog[page.selected] = 6.28f;
        }
        lastSelected = page.selected;
        lastCount = page.count;
    }
    /* The title's Glover logo gives way to the program's name, in the game's large letters. */
    foregroundObjects[4]->alpha = 0;
    if (page.menu) {
        /* The menu's layout: the game's name at the top left, small above the page's name, or large alone on the
           first page. The bars below it, the panels at the right. */
        if (page.heading[0]) {
            /* Above the page's name, BACK: a click on it goes back as B does. Yellow under the pointer. */
            backX1 = 14.0f + width_of("BACK", 0, 0.4f) + 4.0f;
            backOn = 1;
            text(14, 8, back_under(pointerX, pointerY) && pointerOn ? 0xFFFF60 : 0xFFFFFF, 255, 0.4f, 0, "BACK", 0);
            {
                /* A long name gets smaller letters, on the same foot, up to the picture's right margin. */
                f32 w = drawn_width(page.heading, 1.0f), scale = w * 0.8f > HEADING_WIDTH ? HEADING_WIDTH / w : 0.8f;
                text(14, 18 + (s32)((0.8f - scale) * 17.0f), 0xFFFFFF, 255, scale, 0, page.heading, 0);
            }
        } else {
            backOn = 0;
            text(14, 12, 0xFFFFFF, 255, 1.0f, 0, "GLOVER", 0);
        }
        panels_text();
        top = MENU_TOP;
        step = MENU_STEP;
        size = MENU_SIZE;
        textSize = MENU_TEXT;
    } else {
        for (i = 0; logoName[i] != 0; i++) {
            char letter[2] = {logoName[i], 0};
            text(40, 34 + i * 22, 0xFFFFFF, 255, 1.3f, 0, letter, 1);
        }
        row_layout(page.count, &top, &step, &size, &textSize);
        if (page.heading[0]) {
            text(MID, 24, 0xFFFFFF, 255, 0.8f, 0, page.heading, 1);
        }
    }
    flatCount = 0;
    for (i = 0; i < TITLE_BARS; i++) {
        Actor *b = bar(i);
        if (i >= page.count || i >= G64_TITLE_ROWS || rows_style() != G64_TITLE_STYLE_GLOVER) {
            b->pos.y = -1000.0f; /* below the picture */
            /* The start screen's own bars past the window aren't drawn at all, and none are in another style. */
            if (i >= G64_TITLE_ROWS || rows_style() != G64_TITLE_STYLE_GLOVER)
                b->alpha = 0;
            continue;
        }
        {
            f32 y = top + i * step;
            s32 sel = i == page.selected;
            s32 flags = page.rows[i].flags;
            s32 off = flags & G64_TITLE_OFF;
            /* The bar's letters: the label and the value apart. A value cut at its start shows from skip on, after
               "...". */
            char label[44], value[44], line[96];
            s32 skip = 0;
            /* Every bar's text is fitted once, at the size of a bar that isn't chosen and in the whole room between
               the tile's ends: the chosen bar's text is never smaller and never shorter. */
            f32 base = 0.75f * (textSize < 0.85f ? textSize / 0.85f : 1.0f);
            f32 room = TILE_WIDTH * barScale - 2.0f * TILE_MARGIN;
            f32 scale, width;
            s32 alpha = off ? 110 : 255;
            u32 glow = sel && !off ? chosen_glow(pulse) : 0;
            u32 rgb = off ? 0x9A9A9A : 0xFFFFFF;
            b->pos.x = BAR_X + (MID - mid - (page.menu ? MENU_BAR_SHIFT : 0.0f)) * BAR_STEP;
            /* A larger y is higher in the picture. The bar's middle stands 11 points above the text's place. */
            b->pos.y = (121.0f - y) / 0.77f;
            b->pos.z = 400.0f;
            b->scale.x = barScale;
            /* A newly chosen bar swells and settles. The title's bars spin instead, but these bars turn around a
               point far from their middle. */
            b->scale.y = size * (sel ? 1.0f : 0.9f) * (1.0f + jog[i] * 0.04f);
            b->scale.z = 1.0f;
            b->alpha = 255;
            b->rot.x = 0.0f;
            b->rot.y = sinf(animFloat * (0.1f + i * 0.03f)) * 0.1 + 3.14;
            b->rot.z = sinf(animFloat * 0.15) * 0.1;
            /* A row with a minus and a plus keeps a little room for them, chosen or not. */
            if (flags & G64_TITLE_ARROWS)
                room -= 2.0f * ARROW_ROOM;
            snprintf(label, sizeof label, "%s", page.rows[i].label);
            snprintf(value, sizeof value, "%s", page.rows[i].value);
            /* A row of typed text: the chosen one shows a blinking mark at its end. A space holds its place while
               it's off, and on the bars that aren't chosen: the row keeps its size. */
            if (flags & G64_TITLE_TEXT) {
                s32 n = strlen(value);
                if (n < (s32)sizeof value - 1) {
                    value[n] = sel && (frameCount2 & 8) ? '-' : ' ';
                    value[n + 1] = 0;
                }
            }
            bar_line(line, sizeof line, label, value, skip);
            /* A row that cuts its value: whole words go from the end until the rest and "..." fit. A bar of a
               name alone loses its last words. */
            if ((flags & G64_TITLE_CUT) && drawn_width(line, base) > room) {
                char *cut = value[0] ? value : label;
                char full[44];
                s32 n;
                snprintf(full, sizeof full, "%s", cut);
                n = (s32)strlen(full);
                while (n > 0 && drawn_width(line, base) > room) {
                    s32 k = n - 1;
                    while (k > 0 && full[k] != ' ')
                        k--;
                    n = k > 0 ? k : 0;
                    snprintf(cut, sizeof value, "%.*s...", n, full);
                    bar_line(line, sizeof line, label, value, skip);
                }
            }
            scale = base;
            if (drawn_width(line, scale) > room)
                scale = scale * room / drawn_width(line, scale);
            /* Letters smaller than this are hard to read: the text is cut instead, with "...". Typed text loses its
               start (the end is where the player types). Another row loses the end of its label, and its value
               stays whole. */
            if (scale < base * BAR_LEAST) {
                scale = base * BAR_LEAST;
                if ((flags & G64_TITLE_TEXT) && value[0]) {
                    while (drawn_width(line, scale) > room && value[skip + 1] != 0) {
                        skip++;
                        bar_line(line, sizeof line, label, value, skip);
                    }
                } else {
                    char full[44];
                    s32 n;
                    snprintf(full, sizeof full, "%s", value[0] && label[0] ? label : line);
                    n = (s32)strlen(full);
                    if (!(value[0] && label[0]))
                        value[0] = 0;
                    while (drawn_width(line, scale) > room && n > 1) {
                        n--;
                        snprintf(label, sizeof label, "%.*s...", n, full);
                        bar_line(line, sizeof line, label, value, skip);
                    }
                }
            }
            /* The chosen bar has larger letters, as far as the room allows. */
            if (sel) {
                f32 big = scale * 0.9f / 0.75f;
                if (drawn_width(line, big) > room)
                    big = room / drawn_width(line, 1.0f);
                scale = big > scale ? big : scale;
            }
            width = drawn_width(line, scale);
            /* The game centers a text by a width that is wrong for a scale below 1 (drawn_width), so the row is
               placed by its left end. The game moves a centered text up by 12 points at its scale. A row's label has
               a black outline and its value has none: the two are drawn apart. */
            {
                s32 x0 = mid - (s32)(width / 2.0f), k = label[0] ? (s32)strlen(label) + 1 : 0;
                s32 ty = (s32)(y - scale * 12.0f);
                if (value[0] && label[0] && !off) {
                    if (flags & G64_TITLE_CASE) {
                        /* The value in runs of one case: a run of small letters is drawn at 3/4 of the size, on the
                           same line as the capitals. */
                        const char *v = line + k;
                        f32 x = x0 + drawn_width(label, scale) + drawn_width(" ", scale);
                        s32 at = 0, len = (s32)strlen(v);
                        while (at < len) {
                            char run[64];
                            s32 sm = small_at(&page.rows[i], at, skip), m = 0;
                            f32 rs = sm == 1 ? scale * 0.75f : scale;
                            f32 drop = sm == 2 ? scale * 9.0f : (scale - rs) * 17.0f;
                            while (at < len && m < 63 && small_at(&page.rows[i], at, skip) == sm)
                                run[m++] = v[at++];
                            run[m] = 0;
                            large_text((s32)x, (s32)(ty + drop), rgb, alpha, rs, run, 0);
                            x += drawn_width(run, rs);
                        }
                    } else {
                        large_text(x0 + (s32)drawn_width(label, scale) + (s32)drawn_width(" ", scale), ty,
                                   (flags & G64_TITLE_HERE) ? HERE_TINT : rgb, alpha, scale, line + k, 0);
                    }
                    outlined(x0, ty, rgb, alpha, scale, label, 0, glow);
                } else {
                    outlined(x0, ty, rgb, off ? 230 : alpha, scale, line, off, glow);
                }
            }
            /* The bar's place, for the mouse. In the picture its middle is 2 points above the text's place. */
            hits.x0[i] = mid - TILE_WIDTH * barScale / 2.0f;
            hits.x1[i] = mid + TILE_WIDTH * barScale / 2.0f;
            hits.y0[i] = y - 2.0f - step / 2.0f;
            hits.y1[i] = y - 2.0f + step / 2.0f;
            /* A value that left and right change has a minus and a plus at the tile's ends (the large font has no
               plus). */
            if (sel && (flags & G64_TITLE_ARROWS)) {
                text((s32)(hits.x0[i] + ARROW_AT), (s32)y + 2, 0xFFFF60, 255, 0.8f, 1, "-", 1);
                text((s32)(hits.x1[i] - ARROW_AT), (s32)y + 2, 0xFFFF60, 255, 0.8f, 1, "+", 1);
            }
            if (sel) {
                aimBallX = mid - (s32)(width / 2.0f) - (flags & G64_TITLE_ARROWS ? 34 : 22);
                /* In the menu's layout the bars start at the picture's left edge: the pointer stands at the chosen
                   bar's right end. */
                if (page.menu)
                    aimBallX = MENU_POINTER_X;
                aimBallY = (s32)y - 10;
            }
        }
    }
    if (rows_style() != G64_TITLE_STYLE_GLOVER)
        style_rows(pulse);
    hits.count = page.count;
    /* The pointer glides to the chosen row, as in the game's menus. While the mouse is in use it stands at the
       mouse: the ball lands on the mouse's place. */
    if (pointerOn) {
        aimBallX = (s32)(pointerX - POINTER_TIP_X);
        aimBallY = (s32)(pointerY - POINTER_TIP_Y);
        ballPicOL.x = pointerX - POINTER_TIP_X;
        ballPicOL.y = pointerY - POINTER_TIP_Y;
    }
    ballPicOL.x -= (ballPicOL.x - aimBallX) / DeltaDiv(3.0f);
    ballPicOL.y -= (ballPicOL.y - aimBallY) / DeltaDiv(3.0f);
    spinDecay = DeltaPowD(0.9);
    for (i = 0; i < G64_TITLE_ROWS_MAX; i++) {
        jog[i] *= spinDecay;
    }
    /* The notes stand below the rows, across the picture: the game draws no text right of x 288. */
    {
        f32 y, gap;
        if (page.big[0] && !page.menu) {
            f32 at = page.count > 0 ? top + page.count * step - step / 2.0f + 8.0f : 60.0f;
            text(MID, (s32)at + 12, 0xFFFF60, 255, 1.3f, 0, page.big, 1);
        }
        note_places(top, step, &y, &gap);
        for (i = 0; i < page.noteCount; i++) {
            /* By its left end: the game centers a text by a wrong width, and moves it up (drawn_width). */
            f32 at = rows_style() != G64_TITLE_STYLE_GLOVER ? NOTE_STYLE_MID : page.menu ? mid : 160;
            text((s32)(at - width_of(page.notes[i], 1, 0.45f) / 2.0f), (s32)(y + i * gap), page.noteColor[i], 255,
                 0.45f, 1, page.notes[i], 0);
        }
    }
    /* The player's glove and ball turn slowly at the right, in the player's colors: the glove's middle at y 80 and the
       ball's at y 130. */
    {
        Actor *g = foregroundObjects[PLAYER_GLOVE];
        Actor *b = foregroundObjects[PLAYER_BALL];
        gloveTurn = turnFixed ? turnAt : gloveTurn + 0.02f * deltaTime;
        /* The next move, or standing again, starts at the end of the current one's cycle (the queue). The time
           counts from when the queue is empty: the move before has started. */
        if (g->anim != NULL && g->anim->queue[0] != -1) {
            showTime = 0;
        } else if (!turnFixed && deltaTick && ++showTime >= SHOW_TIME && g->anim != NULL) {
            showTime = 0;
            g->anim->loop = 0;
            if (!showing) {
                const ShowMove *m = &showMoves[showMove];
                showMove = (showMove + 1) % SHOW_MOVES;
                AnimateActor(g, m->anim, m->loop, 1, 0.0f);
                if (!m->loop) {
                    AnimateActor(g, HANDANIM_STAND, 1, 1, 0.0f);
                } else {
                    showing = 1;
                }
            } else {
                AnimateActor(g, HANDANIM_STAND, 1, 1, 0.0f);
                showing = 0;
            }
        }
        g->pos.x = -165.0f;
        g->pos.y = 51.0f;
        g->pos.z = 400.0f;
        g->scale.x = g->scale.y = g->scale.z = 0.15f;
        g->rot.x = 0.0f;
        g->rot.y = gloveTurn;
        g->rot.z = 0.0f;
        g->alpha = 255;
        b->pos.x = -165.0f;
        b->pos.y = -14.0f;
        b->pos.z = 400.0f;
        b->scale.x = b->scale.y = b->scale.z = 0.1f;
        b->rot.y = gloveTurn;
        b->alpha = 255;
        /* In the menu's layout the glove and the ball stand above the player's panel, on the pages that show it
           (G64TitleGlove). */
        if (page.menu) {
            g->pos.x = b->pos.x = page.showGlove ? MENU_GLOVE_X : 5000.0f;
            g->pos.y = MENU_GLOVE_Y;
            b->pos.y = MENU_GLOVE_Y - 65.0f;
        }
    }
    TitleScreenCameraSpin2();
    for (i = 0; i < numForegroundObjects; i++) {
        GetQuaternionFromXYZRot(&foregroundObjects[i]->rotQuat, &foregroundObjects[i]->rot);
    }
    return FALSE;
}

int G64TitleHit(float x, float y, int *part) {
    s32 i;
    *part = 0;
    if (!page.on || !barsMade)
        return -1;
    if (page.menu && back_under(x, y))
        return G64_TITLE_HIT_BACK;
    for (i = 0; i < hits.count && i < page.count; i++) {
        if (x < hits.x0[i] || x >= hits.x1[i] || y < hits.y0[i] || y >= hits.y1[i])
            continue;
        if ((page.rows[i].flags & G64_TITLE_ARROWS) && rows_style() != G64_TITLE_STYLE_GLOVER) {
            /* The minus and the plus stand side by side at the row's right end. */
            if (x >= hits.x1[i] - STYLE_ARROWS / 2.0f)
                *part = 1;
            else if (x >= hits.x1[i] - STYLE_ARROWS)
                *part = -1;
        } else if (page.rows[i].flags & G64_TITLE_ARROWS) {
            if (x < hits.x0[i] + ARROW_HIT)
                *part = -1;
            else if (x >= hits.x1[i] - ARROW_HIT)
                *part = 1;
        }
        return i;
    }
    return -1;
}

void G64TitlePointer(int on, float x, float y) {
    pointerOn = on != 0;
    pointerX = x < 0.0f ? 0.0f : x > 320.0f ? 320.0f : x;
    pointerY = y < 0.0f ? 0.0f : y > 240.0f ? 240.0f : y;
}

PORT_C_END
