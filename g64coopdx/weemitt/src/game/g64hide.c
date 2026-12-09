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

extern Overlay tipOverlay2;
struct Text *NEW_TEXT(s16 x, s16 y, u8 r, u8 g, u8 b, u8 a, f32 sx, f32 sy, u8 oneShot, char *str, u8 centre);
void SetFont(u8 type);
void AddOverlay(Overlay *overlay);
int G64FontDraws(char c, s32 font);
u32 G64SessionSeed(void);
s32 G64HasPlayer(s32 player);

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

/* The props: built once a level, when a script first asks. propId is the model's id in the object banks (0 for the
   garib), propScale the size its platform has. */
static s32 propsMade, propCount;
static u32 propId[G64_HIDE_PROPS];
static f32 propScale[G64_HIDE_PROPS];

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

/* The garib, when the level has one, then the models of the level's platforms that are about a glove's size, each
   once, in the order of the actor list. The list is the same on every machine. */
static void make_props(void) {
    Actor *a;
    s32 i;
    propsMade = 1;
    propCount = 0;
    if (G64GaribTotal() > 0) {
        propId[0] = 0;
        propScale[0] = 1.0f;
        propCount = 1;
    }
    for (a = actorList.head.next; a != &actorList.head && a != NULL && propCount < G64_HIDE_PROPS; a = a->next) {
        ObjectInstance *inst = (ObjectInstance *)a->inst;
        ObjectBankEntry *e;
        f32 r, s;
        if (a->type != PLAT_ACTOR || inst == NULL || inst->obj == NULL || G64IsProxy(a))
            continue;
        s = a->scale.x;
        r = model_radius(inst->obj) * s;
        if (s <= 0.0f || r < 8.0f || r > 90.0f)
            continue;
        e = entry_of(inst, 0);
        if (e == NULL || e->crc == 0)
            continue;
        for (i = 0; i < propCount && propId[i] != e->crc; i++)
            ;
        if (i < propCount)
            continue;
        propId[propCount] = e->crc;
        propScale[propCount] = s;
        propCount++;
    }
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
    return 1;
}

/* ---- The online game's side */

u32 G64HideInput(const u16 *buttons, s32 players) {
    u32 held = 0;
    s32 p;
    if (!used)
        return 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        rawButtons[p] = p < players ? buttons[p] : 0;
        if (((frozen >> p) & 1) || watching[p])
            held |= 1u << p;
    }
    return held;
}

u32 G64HideButtonless(void) {
    u32 bare = 0;
    s32 p;
    if (!used)
        return 0;
    for (p = 0; p < G64_MAX_PLAYERS; p++)
        if (disguise[p] != 0)
            bare |= 1u << p;
    return bare;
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

/* The controls' legend: its lines in the lower right corner, right-aligned, above the game's counts there. */
static void legend_view(void) {
    char row[G64_HIDE_LEGEND_TEXT + 1];
    s32 i, k, n = 0, y;
    for (i = 0; i < G64_HIDE_LEGEND_LINES; i++)
        if (legend[i][0])
            n = i + 1;
    SetFont(1);
    for (i = 0, y = 192 - 11 * (n - 1); i < n; i++, y += 11) {
        /* The characters that the game's small font draws, in capitals; any other becomes a space. */
        for (k = 0; legend[i][k] != 0; k++) {
            char c = legend[i][k] >= 'a' && legend[i][k] <= 'z' ? legend[i][k] - 'a' + 'A' : legend[i][k];
            row[k] = G64FontDraws(c, 1) ? c : ' ';
        }
        row[k] = 0;
        if (k > 0)
            NEW_TEXT((s16)(306 - GetStringPixelLength(row, 0.55f, 0.55f)), (s16)y, 255, 255, 200, 252, 0.55f, 0.55f,
                     1, row, 0);
    }
    SetFont(0);
}

void G64HideView(s32 player) {
    s32 p;
    if (!used)
        return;
    for (p = 0; p < G64_MAX_PLAYERS; p++) {
        GameSprite *from;
        f32 x, y, z;
        if (disguise[p] == 0 || propId[disguise[p] - 1] != 0 || watching[p] || !G64PlayerPosition(p, &x, &y, &z))
            continue;
        from = a_garib_sprite();
        if (from == NULL)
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

void G64HideBoardView(const char *const *lines, s32 count) {
    char row[G64_HIDE_BOARD_TEXT + 1];
    s32 i, k, y = 64;
    if (count > G64_HIDE_BOARD_LINES)
        count = G64_HIDE_BOARD_LINES;
    SetFont(1);
    for (i = 0; i < count; i++, y += 11) {
        /* The characters that the game's small font draws, in capitals; any other becomes a space. */
        for (k = 0; lines[i] != NULL && lines[i][k] != 0 && k < G64_HIDE_BOARD_TEXT; k++) {
            char c = lines[i][k] >= 'a' && lines[i][k] <= 'z' ? lines[i][k] - 'a' + 'A' : lines[i][k];
            row[k] = G64FontDraws(c, 1) ? c : ' ';
        }
        row[k] = 0;
        if (k > 0)
            NEW_TEXT(14, (s16)y, 255, 255, 200, 252, 0.55f, 0.55f, 1, row, 0);
    }
    SetFont(0);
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
