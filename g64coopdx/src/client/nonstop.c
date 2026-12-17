/* The Non-stop mode's super-wayroom (nonstop.h). Token numbers are weemitt's enum Token (include/enums.h), as in
   levcheck.c and canvas.c. */
#include "nonstop.h"

#include <stdlib.h>
#include <string.h>

#include "bankranges.h"
#include "fla2.h"
#include "levcheck.h"

enum {
    T_PUZZLE = 4, T_HEADSTART = 92, T_DUMMY = 93, T_PLATFORM = 98, T_RESTART = 99, T_TERRAIN = 106, T_TAG = 111,
    T_ROPEBRIDGE = 141, T_ORBITBRIDGE = 143, T_SINEBRIDGE = 144, T_BACKGROUND = 145, T_LANDSCAPE = 146,
    T_LANDROT = 147, T_LANDSCALE = 148, T_VENT = 162, T_POS = 166, T_EXITDOOR = 168, T_MODGE = 179, T_SPARKLY = 180,
    T_NOCAMCOLLIDE = 185, T_CAMEO_OBJ = 188, T_END = 0x7D00
};

#define LEVEL_MAX (1024 * 1024)
#define OUT_MAX (256 * 1024)
/* The exit types of the wayroom's doors (enum ExitType's LEVEL_1_EXIT to LEVEL_BONUS_EXIT), and its way back to the
   hub (HUB_EXIT). */
#define EXIT_LEVEL_1 16
#define EXIT_BONUS 20
#define EXIT_HUB 13

/* The parser's "last thing made" switch (parse.c), as canvas.c follows it. */
enum { MODE_NONE, MODE_PLATFORM, MODE_VENT, MODE_LAND };

typedef struct {
    size_t at, size;
    int token;
    uint8_t mode;
} tok;

typedef struct {
    tok *t;
    size_t count, room;
    int failed;
} toks;

static void note_token(void *user, size_t offset, int token) {
    toks *w = user;
    if (w->failed)
        return;
    if (w->count == w->room) {
        size_t room = w->room ? w->room * 2 : 256;
        tok *t = realloc(w->t, room * sizeof *t);
        if (!t) {
            w->failed = 1;
            return;
        }
        w->t = t;
        w->room = room;
    }
    memset(&w->t[w->count], 0, sizeof w->t[0]);
    w->t[w->count].at = offset;
    w->t[w->count].token = token;
    w->count++;
}

static int makes_platform(int token) {
    return token == T_PLATFORM || token == T_DUMMY || token == T_ROPEBRIDGE || token == T_ORBITBRIDGE ||
           token == T_SINEBRIDGE;
}

static int makes_land(int token) { return token == T_BACKGROUND || token == T_LANDSCAPE || token == T_CAMEO_OBJ; }

static int by_mode(int token) {
    return token == T_HEADSTART || token == T_TERRAIN || token == T_MODGE || token == T_SPARKLY ||
           token == T_NOCAMCOLLIDE || token == T_LANDROT;
}

/* A token that changes the platform made last (parse.c, TokenAllowed), as in canvas.c. */
static int platforms_own(int token, int mode) {
    if (by_mode(token))
        return mode == MODE_PLATFORM;
    return (token >= 88 && token <= 91) || (token >= 94 && token <= 97) || (token >= 99 && token <= 105) ||
           (token >= 107 && token <= 130) || (token >= 137 && token <= 139) || token == 142 ||
           (token >= 157 && token <= 159) || token == 164 || (token >= 166 && token <= 168) || token == 184 ||
           (token >= 192 && token <= 200);
}

/* A token that changes the landscape piece made last. */
static int lands_own(int token, int mode) {
    if (by_mode(token))
        return mode == MODE_LAND;
    return token == T_LANDSCALE;
}

static int next_mode(int mode, int token) {
    if (token == T_PLATFORM)
        return MODE_PLATFORM;
    if (token == T_VENT)
        return MODE_VENT;
    if (makes_land(token))
        return MODE_LAND;
    return mode;
}

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int be16s(const uint8_t *p) { return (int16_t)(uint16_t)(p[0] << 8 | p[1]); }

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void put16(uint8_t *p, int v) {
    p[0] = (uint8_t)((unsigned)v >> 8);
    p[1] = (uint8_t)v;
}

static float getf(const uint8_t *p) {
    uint32_t v = be32(p);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

static void putf(uint8_t *p, float f) {
    uint32_t v;
    memcpy(&v, &f, 4);
    put32(p, v);
}

/* A walked file: its tokens with their sizes and modes, and its end token's offset. */
typedef struct {
    const uint8_t *d;
    size_t n;
    toks w;
    size_t first, end;
} level;

static const char *walk(level *l, const uint8_t *d, size_t n) {
    size_t i, at;
    int mode = MODE_NONE;
    const char *why;
    memset(l, 0, sizeof *l);
    l->d = d;
    l->n = n;
    if (!d || n > LEVEL_MAX)
        return "a level file is too large";
    why = g64_lev_check(d, n, note_token, &l->w, &at);
    if (!why && l->w.failed)
        why = "out of memory";
    if (!why && (l->w.count == 0 || l->w.t[l->w.count - 1].token != T_END))
        why = "a level file has no end token";
    if (why)
        return why;
    for (i = 0; i + 1 < l->w.count; i++) {
        l->w.t[i].size = l->w.t[i + 1].at - l->w.t[i].at;
        l->w.t[i].mode = (uint8_t)mode;
        mode = next_mode(mode, l->w.t[i].token);
    }
    l->first = l->w.t[0].at;
    l->end = l->w.t[l->w.count - 1].at;
    return NULL;
}

/* The end of the group that starts at token i: a platform or a landscape piece with the tokens that change it, or a
   token alone. */
static size_t group_end(const level *l, size_t i) {
    size_t j = i + 1;
    int t = l->w.t[i].token;
    if (makes_platform(t)) {
        while (j + 1 < l->w.count && !makes_platform(l->w.t[j].token) && !makes_land(l->w.t[j].token) &&
               platforms_own(l->w.t[j].token, l->w.t[j].mode))
            j++;
    } else if (makes_land(t)) {
        while (j + 1 < l->w.count && lands_own(l->w.t[j].token, l->w.t[j].mode))
            j++;
    }
    return j;
}

/* The data of token k of a group, or NULL when the token is shorter than need bytes of data. */
static const uint8_t *data_of(const level *l, size_t k, size_t need) {
    return l->w.t[k].size >= 2 + need ? l->d + l->w.t[k].at + 2 : NULL;
}

/* The output, with room for OUT_MAX bytes. */
typedef struct {
    uint8_t *o;
    size_t n;
    int full;
} out_buf;

static uint8_t *put(out_buf *b, const void *d, size_t n) {
    uint8_t *at;
    if (b->full || n > OUT_MAX - b->n) {
        b->full = 1;
        return NULL;
    }
    at = b->o + b->n;
    memcpy(at, d, n);
    b->n += n;
    return at;
}

/* What a copied group gets: a shift, a world for its tags, its exits and its ids (0: none), and the group's start in
   the output. */
typedef struct {
    float dx, dy, dz;
    int world;
    const g64_nonstop_parts *parts;
} move;

/* Copies the group of tokens i to j - 1, moved. Returns 0 when the output is full. */
static int copy_group(out_buf *b, const level *l, size_t i, size_t j, const move *m) {
    size_t k;
    for (k = i; k < j; k++) {
        const tok *t = &l->w.t[k];
        uint8_t *p = put(b, l->d + t->at, t->size);
        if (!p)
            return 0;
        p += 2;
        if ((t->token == T_PLATFORM && t->size >= 6) || (makes_land(t->token) && t->size >= 6)) {
            uint32_t id = be32(p);
            if (m->world && m->parts->way_bank && m->parts->way_bank(m->parts->user, id))
                put32(p, G64_NONSTOP_ID(m->world, id));
        }
        if (makes_land(t->token) && t->size >= 26) {
            putf(p + 12, getf(p + 12) + m->dx);
            putf(p + 16, getf(p + 16) + m->dy);
            putf(p + 20, getf(p + 20) + m->dz);
        } else if (t->token == T_POS && t->size >= 14) {
            putf(p, getf(p) + m->dx);
            putf(p + 4, getf(p + 4) + m->dy);
            putf(p + 8, getf(p + 8) + m->dz);
        } else if (t->token == T_TAG && t->size >= 4 && m->world) {
            int tag = be16s(p);
            if (tag > 0 && tag < 30)
                put16(p, G64_NONSTOP_TAG(m->world, tag));
        } else if (t->token == T_EXITDOOR && t->size >= 4 && m->world) {
            int type = be16s(p);
            if (type >= EXIT_LEVEL_1 && type <= EXIT_BONUS)
                put16(p, G64_NONSTOP_EXIT(m->world, type - EXIT_LEVEL_1));
        }
    }
    return 1;
}

/* What the group of tokens i to j - 1 holds. */
typedef struct {
    int gate;    /* a restart gate */
    int hubExit; /* the way back to the hub */
    int tag;     /* its tag, or 0 */
    float x, y, z;
    float yaw;
} group_info;

static void read_group(const level *l, size_t i, size_t j, group_info *g) {
    size_t k;
    const uint8_t *p;
    memset(g, 0, sizeof *g);
    if (makes_land(l->w.t[i].token) && (p = data_of(l, i, 24)) != NULL) {
        g->x = getf(p + 12);
        g->y = getf(p + 16);
        g->z = getf(p + 20);
    }
    for (k = i; k < j; k++) {
        int t = l->w.t[k].token;
        if (t == T_RESTART) {
            g->gate = 1;
            if ((p = data_of(l, k, 6)) != NULL)
                g->yaw = getf(p + 2);
        } else if (t == T_EXITDOOR && (p = data_of(l, k, 2)) != NULL && be16s(p) == EXIT_HUB) {
            g->hubExit = 1;
        } else if (t == T_TAG && (p = data_of(l, k, 2)) != NULL) {
            g->tag = be16s(p);
        } else if (t == T_POS && (p = data_of(l, k, 12)) != NULL) {
            g->x = getf(p);
            g->y = getf(p + 4);
            g->z = getf(p + 8);
        }
    }
}

/* A gate: the cave's gate group (gi to gj - 1) put at x, y, z and turned to yaw. */
static int put_gate(out_buf *b, const level *c, size_t gi, size_t gj, float x, float y, float z, float yaw) {
    size_t k;
    for (k = gi; k < gj; k++) {
        const tok *t = &c->w.t[k];
        uint8_t *p = put(b, c->d + t->at, t->size);
        if (!p)
            return 0;
        if (t->token == T_POS && t->size >= 14) {
            putf(p + 2, x);
            putf(p + 6, y);
            putf(p + 10, z);
        } else if (t->token == T_RESTART && t->size >= 8) {
            putf(p + 4, yaw);
        }
    }
    return 1;
}

/* A landscape piece with a scale: LANDSCAPE (id, a name of 8 bytes, x, y, z) and LANDSCALE (x, y, z). */
static int put_land(out_buf *b, uint32_t id, float x, float y, float z, float sx, float sy, float sz) {
    uint8_t d[26 + 14];
    memset(d, 0, sizeof d);
    put16(d, T_LANDSCAPE);
    put32(d + 2, id);
    putf(d + 14, x);
    putf(d + 18, y);
    putf(d + 22, z);
    put16(d + 26, T_LANDSCALE);
    putf(d + 28, sx);
    putf(d + 32, sy);
    putf(d + 36, sz);
    return put(b, d, sizeof d) != NULL;
}

/* Each prop's place in a copy, from the copy's centre, and the size it is made to fit. */
static const float propPlace[G64_NONSTOP_PROPS][2] = {{-330.0f, 300.0f}, {330.0f, 300.0f}, {-330.0f, -120.0f},
                                                       {330.0f, -120.0f}};
#define PROP_RADIUS 70.0f

/* The walk and the bridge: the gate's pad (object bank 1, which every level loads), a flat regular octagon 160 units
   across with its corners on the axes, stretched along x. The pieces stand WALK_STEP apart, one at each copy's
   doorway, one between two copies and one at the cave's way in. Where two pieces meet, each is WALK_HALF wide.
   They lie at the floor of the copies' doorways, y 0, along z = WALK_Z. The doorways end at z 875; the cave's way
   in runs from z 504 to 988. */
#define WALK_ID 0x70210547u
#define WALK_STEP 700.0f
#define WALK_Z 980.0f
#define WALK_HALF 100.0f
#define WALK_PIECES 13
/* The pad's own size: its corner on x at 80, and its half width 62.9 at x 40, where the pieces meet. */
#define PAD_MEET 40.0f
#define PAD_WIDTH 62.9f

const char *g64_nonstop_build(const g64_nonstop_parts *parts, uint8_t **out, size_t *outSize) {
    level c, w;
    out_buf b;
    const char *why;
    size_t i, j, gi = 0, gj = 0, at;
    group_info g, start;
    int world, k, haveStart = 0;
    *out = NULL;
    *outSize = 0;
    memset(&b, 0, sizeof b);
    memset(&w, 0, sizeof w);
    memset(&start, 0, sizeof start);
    if (!parts)
        return "there's nothing to build from";
    why = walk(&c, parts->cave, parts->caveSize);
    if (!why)
        why = walk(&w, parts->way, parts->waySize);
    /* The cave's first gate: the gates are copies of it. */
    for (i = 0; !why && i + 1 < c.w.count; i = j) {
        j = group_end(&c, i);
        read_group(&c, i, j, &g);
        if (g.gate && makes_platform(c.w.t[i].token)) {
            gi = i;
            gj = j;
            break;
        }
    }
    if (!why && gj == 0)
        why = "the cave has no gate";
    /* The wayroom's gate: where its players arrive, and how they face. */
    for (i = 0; !why && i + 1 < w.w.count; i = j) {
        j = group_end(&w, i);
        read_group(&w, i, j, &g);
        if (g.gate && !haveStart) {
            start = g;
            haveStart = 1;
        }
    }
    if (!why && !haveStart)
        why = "the wayroom has no gate";
    if (!why && c.first > 64)
        why = "the cave's name is too long";
    if (!why && !(b.o = malloc(OUT_MAX)))
        why = "out of memory";
    if (why) {
        free(c.w.t);
        free(w.w.t);
        return why;
    }
    /* The name. */
    put(&b, c.d, c.first);
    /* The gates first: the game makes gate number G64NonStopArrival() the players' first (parse.c). */
    for (world = 1; world <= G64_NONSTOP_WORLDS; world++)
        put_gate(&b, &c, gi, gj, start.x + G64_NONSTOP_COPY_X(world), start.y, start.z + G64_NONSTOP_COPY_Z,
                 start.yaw);
    put_gate(&b, &c, gi, gj, G64_NONSTOP_BRIDGE_X, 60.0f, G64_NONSTOP_BRIDGE_Z, 3.1415927f);
    /* The cave, without its gate and its way out. */
    for (i = 0; i + 1 < c.w.count; i = j) {
        j = group_end(&c, i);
        read_group(&c, i, j, &g);
        if (i == gi || (g.hubExit && makes_platform(c.w.t[i].token)))
            continue;
        for (k = 0; (size_t)k < j - i; k++)
            put(&b, c.d + c.w.t[i + k].at, c.w.t[i + k].size);
    }
    /* The six copies of the wayroom. */
    for (world = 1; world <= G64_NONSTOP_WORLDS; world++) {
        move m;
        memset(&m, 0, sizeof m);
        m.dx = G64_NONSTOP_COPY_X(world);
        m.dz = G64_NONSTOP_COPY_Z;
        m.world = world;
        m.parts = parts;
        for (i = 0; i + 1 < w.w.count; i = j) {
            int t = w.w.t[i].token;
            j = group_end(&w, i);
            if (!makes_platform(t) && !makes_land(t))
                continue;
            read_group(&w, i, j, &g);
            if (g.gate || g.hubExit)
                continue;
            copy_group(&b, &w, i, j, &m);
        }
        /* The props, made to fit PROP_RADIUS. */
        for (k = 0; k < parts->numProps[world - 1] && k < G64_NONSTOP_PROPS; k++) {
            const g64_nonstop_prop *p = &parts->props[world - 1][k];
            float s = p->radius > PROP_RADIUS ? PROP_RADIUS / p->radius : 1.0f;
            put_land(&b, p->id, m.dx + propPlace[k][0], start.y - 40.0f, m.dz + propPlace[k][1], s, s, s);
        }
    }
    /* The walk along the copies' doorways, and the bridge to the cave. */
    for (k = 0; k < WALK_PIECES; k++)
        put_land(&b, WALK_ID, G64_NONSTOP_COPY_X(1) + WALK_STEP * (float)k, 0.0f, WALK_Z,
                 WALK_STEP * 0.5f / PAD_MEET, 1.0f, WALK_HALF / PAD_WIDTH);
    /* The end, and the file's size. */
    put(&b, c.d + c.end, c.n - c.end);
    while (b.n % 8)
        put(&b, "", 1);
    free(c.w.t);
    free(w.w.t);
    if (b.full) {
        free(b.o);
        return "the super-wayroom is too large";
    }
    put32(b.o, (uint32_t)b.n);
    why = g64_lev_check(b.o, b.n, NULL, NULL, &at);
    if (why) {
        free(b.o);
        return why;
    }
    *out = b.o;
    *outSize = b.n;
    return NULL;
}

/* ---- The parts from a ROM */

typedef struct {
    g64_bank_has_fn has;
    void *user;
} banks;

/* An id of bank 67's own, and of no bank that the cave's level loads before it. */
static int way_bank(void *user, uint32_t id) {
    const banks *k = user;
    unsigned list[8];
    int n = g64_level_object_banks(G64_NONSTOP_LEVEL, list, 8), i;
    if (!k->has(k->user, G64_NONSTOP_WAY_BANK, id))
        return 0;
    for (i = 0; i < n && i < 8; i++)
        if (k->has(k->user, list[i], id))
            return 0;
    return 1;
}

/* The radius of an object's own mesh in object bank num, as the game's CalcRadius gives it: the farthest vertex from
   the object's origin. 0 when the bank or the object can't be read, or the mesh has no faces. */
static float object_radius(const uint8_t *rom, size_t romSize, unsigned num, uint32_t id) {
    G64RomImage img;
    uint32_t start, end;
    const uint8_t *d;
    uint8_t *buf = NULL;
    size_t n, e, size;
    float r = 0.0f;
    img.rom = rom;
    img.size = romSize;
    if (!g64_bank_rom_range(&img, 1, num, &start, &end) || start >= end || end > romSize)
        return 0.0f;
    d = rom + start;
    n = end - start;
    if (g64_fla2_is(d, n)) {
        if (g64_fla2_size(d, n, 4u << 20, &size) != NULL || !(buf = malloc(size ? size : 1)))
            return 0.0f;
        if (g64_fla2_decompress(d, n, buf, size) != NULL) {
            free(buf);
            return 0.0f;
        }
        d = buf;
        n = size;
    }
    for (e = 0; e + 8 <= n; e += 8) {
        uint32_t inst = be32(d + e + 4) & 0xFFFFFF, obj, mesh, verts;
        int numVerts, numFaces, v;
        if (be32(d + e + 4) == 0)
            break;
        if (be32(d + e) != id)
            continue;
        if (inst + 16 > n || (obj = be32(d + inst + 12) & 0xFFFFFF) + 0x18 > n || be32(d + obj + 0x14) == 0)
            break;
        mesh = be32(d + obj + 0x14) & 0xFFFFFF;
        if (mesh + 8 > n)
            break;
        numFaces = be16s(d + mesh);
        numVerts = be16s(d + mesh + 2);
        verts = be32(d + mesh + 4) & 0xFFFFFF;
        if (numFaces <= 0 || numVerts <= 0 || verts > n || (size_t)numVerts * 12 > n - verts)
            break;
        for (v = 0; v < numVerts; v++) {
            const uint8_t *p = d + verts + (size_t)v * 12;
            float x = getf(p), y = getf(p + 4), z = getf(p + 8), q = x * x + y * y + z * z;
            if (q > r)
                r = q;
        }
        break;
    }
    free(buf);
    /* A square root by halving: the same digits on every machine. */
    if (r > 0.0f) {
        float lo = 0.0f, hi = r > 1.0f ? r : 1.0f;
        int v;
        for (v = 0; v < 64; v++) {
            float mid = (lo + hi) * 0.5f;
            if (mid * mid > r)
                hi = mid;
            else
                lo = mid;
        }
        return lo;
    }
    return 0.0f;
}

/* The worlds' first levels and their own object banks (levelInfo and worldInfo in weemitt's game.c). */
static const int firstLevel[G64_NONSTOP_WORLDS] = {10, 15, 20, 25, 30, 35};

/* A world's props: the landscape pieces of its first level whose object is in that level's own bank and has a
   radius from 25 to 400, the ones the level uses most first. */
static void world_props(const uint8_t *rom, size_t romSize, g64_bank_has_fn has, void *user, int world,
                        g64_nonstop_parts *parts) {
    size_t at, n, i;
    level l;
    unsigned list[8];
    uint32_t ids[64];
    int counts[64], used = 0, k, best, nb;
    if (g64_pack_level_from_rom(rom, romSize, firstLevel[world - 1], &at, &n) != NULL)
        return;
    nb = g64_level_object_banks(firstLevel[world - 1], list, 8);
    if (nb < 4)
        return;
    if (walk(&l, rom + at, n) != NULL) {
        free(l.w.t);
        return;
    }
    for (i = 0; i + 1 < l.w.count; i++) {
        const uint8_t *p = l.w.t[i].token == T_LANDSCAPE ? data_of(&l, i, 4) : NULL;
        uint32_t id;
        if (!p)
            continue;
        id = be32(p);
        if (!has(user, list[3], id))
            continue;
        for (k = 0; k < used && ids[k] != id; k++)
            ;
        if (k == used && used < 64) {
            ids[used] = id;
            counts[used++] = 0;
        }
        if (k < used)
            counts[k]++;
    }
    free(l.w.t);
    while (parts->numProps[world - 1] < G64_NONSTOP_PROPS) {
        float r = 0.0f;
        best = -1;
        for (k = 0; k < used; k++)
            if (counts[k] > 0 && (best < 0 || counts[k] > counts[best]))
                best = k;
        if (best < 0)
            break;
        counts[best] = 0;
        r = object_radius(rom, romSize, list[3], ids[best]);
        if (r >= 25.0f && r <= 400.0f) {
            g64_nonstop_prop *p = &parts->props[world - 1][parts->numProps[world - 1]++];
            p->id = ids[best];
            p->radius = r;
        }
    }
}

const char *g64_nonstop_level(const uint8_t *rom, size_t romSize, g64_bank_has_fn has, void *user, uint8_t **out,
                              size_t *outSize) {
    g64_nonstop_parts parts;
    banks k;
    size_t at, n;
    const char *why;
    int world;
    *out = NULL;
    *outSize = 0;
    if (!rom || !has)
        return "there's no ROM";
    memset(&parts, 0, sizeof parts);
    why = g64_pack_level_from_rom(rom, romSize, G64_NONSTOP_LEVEL, &at, &n);
    if (why)
        return why;
    parts.cave = rom + at;
    parts.caveSize = n;
    why = g64_pack_level_from_rom(rom, romSize, 42, &at, &n);
    if (why)
        return why;
    parts.way = rom + at;
    parts.waySize = n;
    k.has = has;
    k.user = user;
    parts.way_bank = way_bank;
    parts.user = &k;
    for (world = 1; world <= G64_NONSTOP_WORLDS; world++)
        world_props(rom, romSize, has, user, world, &parts);
    return g64_nonstop_build(&parts, out, outSize);
}

int g64_nonstop_flash_gone(int alone, int me, unsigned inLevel, unsigned through) {
    if (me < 0 || me >= 32 || !((inLevel >> me) & 1))
        return 1;
    return alone ? (int)((through >> me) & 1) : (inLevel & through) != 0;
}

int g64_nonstop_flash_step(int alpha, int cover) {
    if (cover)
        return alpha + G64_NONSTOP_FLASH_IN < G64_NONSTOP_FLASH_PEAK ? alpha + G64_NONSTOP_FLASH_IN
                                                                     : G64_NONSTOP_FLASH_PEAK;
    return alpha > G64_NONSTOP_FLASH_OUT ? alpha - G64_NONSTOP_FLASH_OUT : 0;
}
