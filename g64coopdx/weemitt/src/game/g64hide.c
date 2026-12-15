/* g64coopdx: what a script may change for hide-and-seek game modes (g64hide.h): players held still, black screens,
   hidden name tags, watchers, hiders that look like an object of the level, the players' buttons, a score board and
   the session's seed. The packs in packs-extra/ of the repository around this copy of weemitt use them.

   Everything a script sets here is part of the game's state. The variables below are saved with the game's other
   variables, and G64HideHash puts them in the hash that machines compare. A prop is kept as its model's id, the same
   number on every machine. Only the drawing is local: a black screen, a prop in place of a glove, the board's text.
   Each follows from the state, and only a player's view draws it (G64ModelDrawn). */
PORT_C_BEGIN
#include "common.h"
#include "game.h"
#include "actor.h"
#include "banks.h"
#include "collect.h"
#include "overlay.h"
#include "enums.h"
#include "g64players.h"
#include "g64mods.h"
#include "g64hide.h"
#include "camera.h"

extern Actor camera;
#include "g64hunter.h"

extern Overlay tipOverlay2;
struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
void AddOverlay(Overlay *overlay);
int G64FontDraws(char c, s32 font);
u32 G64SessionSeed(void);
s32 G64HasPlayer(s32 player);
#include "sound.h"
#include "g64hoopshud.h"

/* used: a script has called one of these. Until then nothing here changes, and the hash is 0. */
static s32 used;
static u32 frozen, blind;
static s32 namesHidden;
static s8 watching[G64_MAX_PLAYERS]; /* whom each player watches, plus 1 */
static s8 disguise[G64_MAX_PLAYERS]; /* each player's prop, plus 1 */
static u16 rawButtons[G64_MAX_PLAYERS];
static char board[G64_HIDE_BOARD_LINES][G64_HIDE_BOARD_TEXT + 1];
static char legend[G64_HIDE_LEGEND_LINES][G64_HIDE_LEGEND_TEXT + 1];
static u32 legendShown;
/* Each prop's height above its glove, 0 to G64_HIDE_LIFT, and its turn: yaw, pitch and roll in 65536ths of a turn.
   Whole numbers: the hash holds them, and no machine rounds them differently. */
static s16 propLift[G64_MAX_PLAYERS];
static u16 propTurn[G64_MAX_PLAYERS][3];
/* The props whose stick the game doesn't get this frame: they hold Z. */
static u32 stickTaken;

/* The props: built once a level, when a script first asks. propId is the model's id in the object banks (0 for the
   garib), propScale the size its platform has. */
static s32 propsMade, propCount;
static u32 propId[G64_HIDE_PROPS];
static f32 propScale[G64_HIDE_PROPS];
/* The garib that a garib prop is drawn as: a copy of one of the level's garibs, taken when the props are built. */
static GameSprite garibLook;

static s32 player_ok(s32 p) {
    return p >= 0 && p < G64_MAX_PLAYERS;
}

void G64HideFreeze(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        frozen |= 1u << player;
    else
        frozen &= ~(1u << player);
}

void G64HideBlind(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        blind |= 1u << player;
    else
        blind &= ~(1u << player);
}

void G64HideNames(s32 on) {
    used = 1;
    namesHidden = on != 0;
}

void G64HideWatch(s32 player, s32 who) {
    if (!player_ok(player))
        return;
    used = 1;
    watching[player] = (s8)(player_ok(who) && who != player ? who + 1 : 0);
}

s32 G64HideButtons(s32 player) {
    used = 1;
    return player_ok(player) ? rawButtons[player] : 0;
}

void G64HideBoard(s32 line, const char *text) {
    s32 i;
    if (line < 0 || line >= G64_HIDE_BOARD_LINES)
        return;
    used = 1;
    for (i = 0; text != NULL && text[i] != 0 && i < G64_HIDE_BOARD_TEXT; i++)
        board[line][i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    board[line][i] = 0;
}

void G64HideLegend(s32 line, const char *text) {
    s32 i;
    if (line < 0 || line >= G64_HIDE_LEGEND_LINES)
        return;
    used = 1;
    for (i = 0; text != NULL && text[i] != 0 && i < G64_HIDE_LEGEND_TEXT; i++)
        legend[line][i] = text[i] >= 32 && text[i] < 127 ? text[i] : '?';
    legend[line][i] = 0;
}

void G64HideLegendShow(s32 player, s32 on) {
    if (!player_ok(player))
        return;
    used = 1;
    if (on)
        legendShown |= 1u << player;
    else
        legendShown &= ~(1u << player);
}

u32 G64HideSeed(void) {
    return G64SessionSeed();
}

/* ---- The props */

/* The bank entry of a loaded model, by its instance or by its id. Only reads, as find_loaded in g64models.c does. */
static ObjectBankEntry *entry_of(ObjectInstance *inst, u32 id) {
    s32 x, y;
    for (x = 0; x < 5; x++) {
        if (!objectBanks[x].data)
            continue;
        for (y = 0; y < objectBanks[x].count; y++) {
            ObjectBankEntry *e = &objectBanks[x].entries[y];
            if (inst ? (ObjectInstance *)e->inst == inst : e->crc == id)
                return e;
        }
    }
    return NULL;
}

/* The farthest corner of a model's mesh from its middle, or 0 without a mesh of faces. */
static f32 model_radius(const Object *obj) {
    const Mesh *mesh = NULL;
    const Vec3 *v = NULL;
    f32 far = 0.0f, d;
    s32 i;
    if (obj != NULL)
        mesh = obj->mesh;
    if (mesh != NULL)
        v = (const Vec3 *)mesh->verts;
    if (!v || mesh->numFaces < 1)
        return 0.0f;
    for (i = 0; i < mesh->numVerts; i++) {
        d = v[i].x * v[i].x + v[i].y * v[i].y + v[i].z * v[i].z;
        if (d > far)
            far = d;
    }
    return sqrtf(far);
}

static GameSprite *a_garib_sprite(void);

/* The basic props: models of object bank 1, which every level loads, and the size each is drawn at. By name: the same
   models on every machine. */
static const struct {
    const char *name;
    f32 scale;
} basicProps[] = { { "signpos", 1.0f }, { "glovebu", 1.0f }, { "ballbut", 1.0f }, { "lift", 1.0f }, { "Box02", 0.2f } };

/* A see-through model draws nothing as a prop: the hoop, the big box, the level's glass and light beams. Such a
   model has this flag and an alpha below 255. */
#define SEE_THROUGH 0x2

static s32 see_through(const Object *obj) {
    return (obj->flags & SEE_THROUGH) || obj->alpha[0] != 255;
}

static void add_prop(u32 id, f32 scale) {
    s32 i;
    for (i = 0; i < propCount && propId[i] != id; i++)
        ;
    if (i < propCount || propCount >= G64_HIDE_PROPS)
        return;
    propId[propCount] = id;
    propScale[propCount] = scale;
    propCount++;
}

static s32 same_name(const char *name, const char *want) {
    s32 i;
    for (i = 0; want[i] != 0; i++)
        if (name[i] != want[i])
            return 0;
    return name[i] == 0 || name[i] == '.' || i >= 8;
}

static void add_basic_props(void) {
    s32 b, x, y;
    for (b = 0; b < (s32)(sizeof basicProps / sizeof basicProps[0]); b++)
        for (x = 0; x < 5; x++) {
            if (!objectBanks[x].data)
                continue;
            for (y = 0; y < objectBanks[x].count; y++) {
                ObjectBankEntry *e = &objectBanks[x].entries[y];
                ObjectInstance *inst = (ObjectInstance *)e->inst;
                if (e->crc != 0 && inst != NULL && inst->obj != NULL && same_name(inst->obj->name, basicProps[b].name)
                    && !see_through(inst->obj) && model_radius(inst->obj) > 0.0f)
                    add_prop(e->crc, basicProps[b].scale);
            }
        }
}

/* The garib, when the level has one to copy, then the models of the level's platforms that are about a glove's size,
   each once, in the order of the actor list, then the basic props. The list is the same on every machine. */
static void make_props(void) {
    Actor *a;
    GameSprite *g;
    propsMade = 1;
    propCount = 0;
    /* A garib only when there's one to copy: a prop that has nothing to draw would be invisible. */
    g = a_garib_sprite();
    if (g != NULL) {
        garibLook = *g;
        garibLook.next = garibLook.prev = NULL;
        add_prop(0, 1.0f);
    }
    /* The level's own leave room for the basic props. */
    for (a = actorList.head.next;
         a != &actorList.head && a != NULL && propCount < G64_HIDE_PROPS - (s32)(sizeof basicProps / sizeof basicProps[0]);
         a = a->next) {
        ObjectInstance *inst = (ObjectInstance *)a->inst;
        ObjectBankEntry *e;
        f32 r, s;
        if (a->type != PLAT_ACTOR || inst == NULL || inst->obj == NULL || G64IsProxy(a) || a->alpha == 0)
            continue;
        s = a->scale.x;
        r = model_radius(inst->obj) * s;
        if (s <= 0.0f || r < 8.0f || r > 90.0f || see_through(inst->obj))
            continue;
        e = entry_of(inst, 0);
        if (e == NULL || e->crc == 0)
            continue;
        add_prop(e->crc, s);
    }
    add_basic_props();
}

s32 G64HidePropCount(void) {
    used = 1;
    if (!propsMade)
        make_props();
    return propCount;
}

s32 G64HidePropName(s32 k, char *out, s32 size) {
    ObjectBankEntry *e;
    s32 i;
    if (size < 1 || k < 0 || k >= G64HidePropCount())
        return 0;
    out[0] = 0;
    if (propId[k] == 0) {
        for (i = 0; i < size - 1 && "garib"[i]; i++)
            out[i] = "garib"[i];
        out[i] = 0;
        return 1;
    }
    e = entry_of(NULL, propId[k]);
    if (e == NULL || e->inst == NULL || ((ObjectInstance *)e->inst)->obj == NULL)
        return 0;
    for (i = 0; i < size - 1 && i < 8; i++) {
        char c = ((ObjectInstance *)e->inst)->obj->name[i];
        if (c == 0 || c == '.')
            break;
        out[i] = c >= 32 && c < 127 ? c : '?';
    }
    out[i] = 0;
    return 1;
}

s32 G64HideDisguise(s32 player, s32 k) {
    if (!player_ok(player) || k < -1 || k >= G64HidePropCount())
        return 0;
    disguise[player] = (s8)(k + 1);
    if (k < 0) {
        propLift[player] = 0;
        memset(propTurn[player], 0, sizeof propTurn[player]);
    }
    return 1;
}

s32 G64HidePropPosition(s32 player, f32 *x, f32 *y, f32 *z) {
    if (!player_ok(player) || disguise[player] == 0 || !G64PlayerPosition(player, x, y, z))
        return 0;
    *y += propLift[player];
    return 1;
}

void G64HideCallOut(s32 player) {
    Vec3 at;
    if (!G64HidePropPosition(player, &at.x, &at.y, &at.z))
        return;
    used = 1;
    PlaySample(249, &at, 110, 128);
}

/* ---- The online game's side */

#define B_A 0x8000
#define B_B 0x4000
#define B_Z 0x2000
#define B_DPAD 0x0F00
#define B_CUP 0x0008
#define B_CDOWN 0x0004
#define B_CLEFT 0x0002
#define B_CRIGHT 0x0001
/* A prop rises or sinks this much a frame. It stays this far below a ceiling. */
#define LIFT_STEP 3
#define LIFT_ROOM 12
/* A prop turns this much a frame for each step of the stick, and for a C button. */
#define TURN_STICK 16
#define TURN_C 1024

/* 1 when nothing lies between the glove and a prop lift units above it, with room above the prop. */
static s32 room_above(const Vec3 *glove, s32 lift) {
    Vec3 top = *glove;
    top.y += lift + LIFT_ROOM;
    return G64HunterClear(glove, &top);
}

/* A prop that isn't held rises with A and sinks with B; with Z held the stick and the C buttons turn it. Under a ceiling
   it sinks until there's room. */
static void move_prop(s32 p, u16 b, s32 sx, s32 sy) {
    Vec3 glove;
    s32 lift = propLift[p];
    if (!G64PlayerPosition(p, &glove.x, &glove.y, &glove.z))
        return;
    if ((b & B_A) && !(b & B_B) && lift < G64_HIDE_LIFT) {
        s32 up = lift + LIFT_STEP > G64_HIDE_LIFT ? G64_HIDE_LIFT : lift + LIFT_STEP;
        if (room_above(&glove, up))
            lift = up;
    } else if ((b & B_B) && !(b & B_A)) {
        lift = lift > LIFT_STEP ? lift - LIFT_STEP : 0;
    }
    if (lift > 0 && !room_above(&glove, lift))
        lift = lift > 2 * LIFT_STEP ? lift - 2 * LIFT_STEP : 0;
    propLift[p] = (s16)lift;
    if (b & B_Z) {
        propTurn[p][0] = (u16)(propTurn[p][0] + sx * TURN_STICK);
        propTurn[p][1] = (u16)(propTurn[p][1] - sy * TURN_STICK);
        if (b & B_CUP)
            propTurn[p][1] = (u16)(propTurn[p][1] - TURN_C);
        if (b & B_CDOWN)
            propTurn[p][1] = (u16)(propTurn[p][1] + TURN_C);
        if (b & B_CLEFT)
            propTurn[p][2] = (u16)(propTurn[p][2] + TURN_C);
        if (b & B_CRIGHT)
            propTurn[p][2] = (u16)(propTurn[p][2] - TURN_C);
    }
}

u32 G64HideInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players) {
    u32 held = 0;
    s32 p;
    stickTaken = 0;
    if (!used)
        return 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        rawButtons[p] = p < players ? buttons[p] : 0;
        if (((frozen >> p) & 1) || watching[p])
            held |= 1u << p;
        if (disguise[p] == 0 || p >= players)
            continue;
        if (rawButtons[p] & B_Z)
            stickTaken |= 1u << p;
        /* A settled prop stays as it is until it's let go. */
        if (!((held >> p) & 1))
            move_prop(p, rawButtons[p], stickX[p], stickY[p]);
    }
    return held;
}

u16 G64HideGameButtons(s32 player, u16 buttons) {
    if (!used || !player_ok(player) || disguise[player] == 0)
        return buttons;
    if (buttons & B_Z)
        return buttons & B_DPAD;
    return buttons & (B_DPAD | B_CDOWN | B_CLEFT | B_CRIGHT);
}

u32 G64HideStickTaken(void) {
    return used ? stickTaken : 0;
}

s32 G64HideNamesHidden(void) {
    return namesHidden;
}

s32 G64HideIsBlind(s32 player) {
    return player_ok(player) && ((blind >> player) & 1);
}

s32 G64HideWatching(s32 player) {
    if (!player_ok(player) || !watching[player] || !G64HasPlayer(watching[player] - 1))
        return -1;
    return watching[player] - 1;
}

const char *G64HideBoardLine(s32 line) {
    return line >= 0 && line < G64_HIDE_BOARD_LINES ? board[line] : "";
}

/* ---- The drawing, in a view */

/* The black screen: a pane of the game's own, black and as large as the picture. The game draws its counts and its
   text over it. Its own copy: the script's line and the pause menu use tipOverlay2 in the same picture. */
#define BLACK_PANES 4
static Overlay blackPane[BLACK_PANES];
/* A garib for each player who looks like one: a copy of one of the level's garibs at the glove's place. */
static GameSprite garibProp[G64_MAX_PLAYERS];

static GameSprite *a_garib_sprite(void) {
    GaribGroup *g;
    Garib *garib;
    for (g = garibGroupList.head.prev; g != &garibGroupList.head; g = g->prev)
        for (garib = g->garibs.head.prev; garib != &g->garibs.head; garib = garib->prev)
            if (garib->type == NORMAL_GARIB && garib->sprite.tex != NULL && garib->sprite.scaleX != 0)
                return &garib->sprite;
    return NULL;
}

s16 GetStringPixelLength(char *str, f32 sx, f32 sy);

s32 G64HoopsRunning(void);

/* The legend's button tokens and the N64 buttons' names, in the order of G64_HIDE_INPUTS. */
static const char *const inputToken[G64_HIDE_INPUTS] = {"A", "B", "Z", "S", "L", "R", "CU", "CD", "CL", "CR",
                                                         "DU", "DD", "DL", "DR"};
static const char *const inputN64[G64_HIDE_INPUTS] = {"A", "B", "Z", "START", "L", "R", "C-UP", "C-DOWN", "C-LEFT",
                                                       "C-RIGHT", "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT"};
static const char *(*inputLabel)(s32 input);

void G64SetInputLabels(const char *(*fn)(s32 input)) {
    inputLabel = fn;
}

/* The longest line the legend draws: its text with each token replaced by a name. */
#define LEGEND_ROW 64

/* A legend line as this machine draws it: each button token becomes the name of what the player presses, then the
   characters that the game's small font draws, in capitals; any other becomes a space. */
static void legend_row(char *row, const char *text) {
    s32 n = 0, k, j;
    while (*text != 0 && n < LEGEND_ROW - 1) {
        const char *put = NULL;
        if (*text == '[') {
            for (j = 0; j < G64_HIDE_INPUTS; j++) {
                s32 len = 0;
                while (inputToken[j][len] != 0 && text[1 + len] == inputToken[j][len])
                    len++;
                if (inputToken[j][len] == 0 && text[1 + len] == ']') {
                    put = inputLabel != NULL ? inputLabel(j) : NULL;
                    if (put == NULL || put[0] == 0)
                        put = inputN64[j];
                    text += len + 2;
                    break;
                }
            }
        }
        if (put == NULL) {
            row[n++] = *text++;
            continue;
        }
        for (k = 0; put[k] != 0 && n < LEGEND_ROW - 1; k++)
            row[n++] = put[k];
    }
    row[n] = 0;
    for (k = 0; k < n; k++) {
        char c = row[k] >= 'a' && row[k] <= 'z' ? row[k] - 'a' + 'A' : row[k];
        row[k] = G64FontDraws(c, 1) ? c : ' ';
    }
}

/* The controls' legend: its lines in the lower right corner, right-aligned, above the game's counts there. The
   basketball mode hides the counts: the legend goes down to the picture's foot. */
static void legend_view(void) {
    char row[LEGEND_ROW];
    s32 i, k, n = 0, y, y0;
    f32 widest = 0.0f;
    for (i = 0; i < G64_HIDE_LEGEND_LINES; i++)
        if (legend[i][0])
            n = i + 1;
    SetFont(1);
    y0 = (G64HoopsRunning() ? G64HudLegendBottom() : 192) - 11 * (n - 1);
    for (i = 0, y = y0; i < n; i++, y += 11) {
        legend_row(row, legend[i]);
        k = (s32)strlen(row);
        /* In the basketball mode the legend keeps to the right edge of a widened picture (g64hoopshud.c). */
        if (k > 0) {
            f32 w = GetStringPixelLength(row, 0.55f, 0.55f);
            struct Text *t = NEW_TEXT((s16)(306 - w), (s16)y, 255, 255, 200, 252, 0.55f, 0.55f, 1, row, 0);
            if (w > widest)
                widest = w;
            if (G64HoopsRunning())
                G64HudTextMark(t, 1, 0);
        }
    }
    SetFont(0);
    /* A dark plate under it over the arena (g64hoopshud.c). */
    if (n > 0 && widest > 0.0f)
        G64HudPlate(306 - widest - 5, y0 - 3, 312, y0 + 11 * (n - 1) + 11, 1);
}

void G64HideRaiseView(s32 player) {
    s32 lift;
    if (!used || !player_ok(player) || disguise[player] == 0)
        return;
    lift = propLift[player];
    if (lift <= 0)
        return;
    camera.pos.y += (f32)lift;
    camera.prevPos.y += (f32)lift;
    cameraInfo.actor.pos.y += (f32)lift;
    cameraInfo.actor.prevPos.y += (f32)lift;
}

void G64HideView(s32 player) {
    s32 p;
    if (!used)
        return;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        GameSprite *from;
        f32 x, y, z;
        if (disguise[p] == 0 || propId[disguise[p] - 1] != 0 || watching[p] || !G64HidePropPosition(p, &x, &y, &z))
            continue;
        /* The level's garib when one is left, else the copy taken when the props were built. */
        from = a_garib_sprite();
        if (from == NULL)
            from = &garibLook;
        if (from->tex == NULL)
            continue;
        garibProp[p] = *from;
        garibProp[p].next = garibProp[p].prev = NULL;
        garibProp[p].pos.x = x;
        garibProp[p].pos.y = y;
        garibProp[p].pos.z = z;
        garibProp[p].r = garibProp[p].g = garibProp[p].b = 255;
        garibProp[p].alpha = 255;
        garibProp[p].anim.def.type = 0;
        AddSprite(&garibProp[p], NULL);
    }
    if (player_ok(player) && ((legendShown >> player) & 1) && !G64HideIsBlind(player))
        legend_view();
    if (G64HideIsBlind(player) && tipOverlay2.tex != NULL) {
        /* The pane's picture lets a little of the level through. Four of them leave nothing to see. */
        for (p = 0; p < BLACK_PANES; p++) {
            Overlay *o = &blackPane[p];
            *o = tipOverlay2;
            o->next = o->prev = NULL;
            o->x = 160.0f;
            o->y = 120.0f;
            /* 32 for each point of the picture, with a margin: the pane's rounded corners lie outside it. */
            o->scaleX = 400 * 32;
            o->scaleY = 320 * 32;
            o->r = o->g = o->b = 0;
            o->alpha = 255;
            AddOverlay(o);
        }
    }
}

/* The board's lines on the left, under the game's counts. In the basketball mode, which hides the counts, they are
   centered at the top of the picture. */
void G64HideBoardView(const char *const *lines, s32 count) {
    char row[G64_HIDE_BOARD_TEXT + 1];
    s32 i, k, top = G64HoopsRunning(), y = top ? 10 : 64, shown = 0;
    f32 widest = 0.0f;
    if (count > G64_HIDE_BOARD_LINES)
        count = G64_HIDE_BOARD_LINES;
    /* This machine's scorebug shows the score and the events in place of the board (g64hoopshud.c). */
    if (G64HudOn())
        return;
    SetFont(1);
    for (i = 0; i < count; i++, y += 11) {
        /* The characters that the game's small font draws, in capitals; any other becomes a space. */
        for (k = 0; lines[i] != NULL && lines[i][k] != 0 && k < G64_HIDE_BOARD_TEXT; k++) {
            char c = lines[i][k] >= 'a' && lines[i][k] <= 'z' ? lines[i][k] - 'a' + 'A' : lines[i][k];
            row[k] = G64FontDraws(c, 1) ? c : ' ';
        }
        row[k] = 0;
        if (k > 0) {
            f32 w = GetStringPixelLength(row, 0.55f, 0.55f);
            NEW_TEXT((s16)(top ? 160 - w / 2 : 14), (s16)y, 255, 255, 200, 252, 0.55f, 0.55f, 1, row, 0);
            if (w > widest)
                widest = w;
            shown = i + 1;
        }
    }
    SetFont(0);
    /* In the basketball mode, a dark plate under it over the billboards (g64hoopshud.c). */
    if (top && shown > 0)
        G64HudPlate(160 - widest / 2 - 6, 7, 160 + widest / 2 + 6, 10 + 11 * (shown - 1) + 11, 0);
}

struct Object *G64HideModel(struct Actor *a, f32 *time, f32 *size) {
    s32 owner, isBall, k;
    ObjectBankEntry *e;
    if (!used || a == NULL || a->inst == NULL || a->inst->obj == NULL)
        return NULL;
    owner = G64ActorOwner(a, &isBall);
    if (owner < 0 || !G64ModelDrawn())
        return NULL;
    k = disguise[owner] - 1;
    /* A watcher's glove and ball, and a hider's ball, aren't drawn: drawn at a thousandth of their size. A garib is
       drawn as a sprite (G64HideView). */
    if (watching[owner] || (k >= 0 && (isBall || propId[k] == 0))) {
        *size = 0.001f;
        return a->inst->obj;
    }
    if (k < 0)
        return NULL;
    e = entry_of(NULL, propId[k]);
    if (e == NULL || e->inst == NULL || ((ObjectInstance *)e->inst)->obj == NULL)
        return NULL;
    *time = 0.0f;
    *size = a->scale.x > 0.0f ? propScale[k] / a->scale.x : propScale[k];
    return ((ObjectInstance *)e->inst)->obj;
}

s32 G64HidePose(struct Actor *a, Vec3 *pos, Quat *q) {
    s32 owner, isBall, k;
    f32 h[3], c[3], sn[3];
    s32 i;
    if (!used || a == NULL)
        return 0;
    owner = G64ActorOwner(a, &isBall);
    if (owner < 0 || isBall || watching[owner] || disguise[owner] == 0 || !G64ModelDrawn())
        return 0;
    k = disguise[owner] - 1;
    if (propId[k] == 0)
        return 0;
    if (pos != NULL) {
        *pos = a->pos;
        pos->y += propLift[owner];
    }
    if (q != NULL) {
        /* yaw about y, then pitch about x, then roll about z: q = qy * qx * qz. Only drawn, never kept. */
        for (i = 0; i < 3; i++) {
            h[i] = propTurn[owner][i] * (3.14159265f / 65536.0f);
            c[i] = cosf(h[i]);
            sn[i] = sinf(h[i]);
        }
        q->w = c[0] * c[1] * c[2] + sn[0] * sn[1] * sn[2];
        q->x = c[0] * sn[1] * c[2] + sn[0] * c[1] * sn[2];
        q->y = sn[0] * c[1] * c[2] - c[0] * sn[1] * sn[2];
        q->z = c[0] * c[1] * sn[2] - sn[0] * sn[1] * c[2];
    }
    return 1;
}

/* ---- The level's end, and the hash */

void G64HideFree(void) {
    used = 0;
    frozen = blind = 0;
    namesHidden = 0;
    propsMade = propCount = 0;
    memset(watching, 0, sizeof watching);
    memset(disguise, 0, sizeof disguise);
    memset(rawButtons, 0, sizeof rawButtons);
    memset(board, 0, sizeof board);
    memset(legend, 0, sizeof legend);
    legendShown = 0;
    memset(propId, 0, sizeof propId);
    memset(propScale, 0, sizeof propScale);
    memset(propLift, 0, sizeof propLift);
    memset(propTurn, 0, sizeof propTurn);
    memset(&garibLook, 0, sizeof garibLook);
    stickTaken = 0;
}

u32 G64HideHash(void) {
    u32 h = 2166136261u;
    s32 i, k;
    if (!used)
        return 0;
#define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(frozen);
    MIX(blind);
    MIX(namesHidden);
    MIX(propCount);
    for (i = 0; i < G64_MAX_PLAYERS; i++) {
        MIX(watching[i]);
        MIX(disguise[i]);
        MIX(rawButtons[i]);
        MIX(propLift[i]);
        MIX(propTurn[i][0] | (u32)propTurn[i][1] << 16);
        MIX(propTurn[i][2]);
    }
    for (i = 0; i < propCount; i++)
        MIX(propId[i]);
    for (i = 0; i < G64_HIDE_BOARD_LINES; i++)
        for (k = 0; k < G64_HIDE_BOARD_TEXT && board[i][k]; k++)
            MIX((u8)board[i][k]);
    /* The legend counts only once a script set it: the hash of a game without one stays as it was. */
    if (legendShown) {
        MIX(legendShown);
        for (i = 0; i < G64_HIDE_LEGEND_LINES; i++)
            for (k = 0; k < G64_HIDE_LEGEND_TEXT && legend[i][k]; k++)
                MIX((u8)legend[i][k]);
    }
#undef MIX
    return h ? h : 1;
}

PORT_C_END
