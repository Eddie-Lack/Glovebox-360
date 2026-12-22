/* g64coopdx: texture swaps (gfx.h, docs/swap-packs.md). The renderer decodes a texture as gfx_tex.c always has,
   hashes the decoded texels, and draws the swap's picture in its place when one has that key. A swap's picture
   goes to OpenGL the first time a texture with its key is drawn. */
#include "gfx_host.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "gfx_internal.h"

#define SWAP_MAX_SIDE 4096                       /* the longest side of a swap's picture */
#define SWAP_MAX_BYTES (512ull * 1024 * 1024)    /* the pictures of every swap together */

typedef struct Swap {
    unsigned long long key;
    int w, h;
    u8 *rgba;
    GLuint tex;
} Swap;

#define MODEL_TILE 32

typedef struct Model {
    u8 *bytes;
    u32 size;
    u8 *rgba; /* the picture, or a white one */
    int w, h;
    GLuint tex;
} Model;

static Model models[2];

/* An open table, a power of two in size, at most half full. A key of 0 marks an empty slot: a texture whose key is
   0 has no swap. */
static Swap *table;
static u32 tableSize;
static int swapCount;
static unsigned long long swapBytes;
static void (*dumpFn)(unsigned long long key, const unsigned char *rgba, int w, int h);
static unsigned long long *dumped; /* the keys passed to dumpFn, the same kind of table */
static u32 dumpedSize, dumpedCount;
u32 gfxSwapGen;

unsigned long long gfx_swap_key(const unsigned char *rgba, int w, int h) {
    unsigned long long k = 0xCBF29CE484222325ull;
    unsigned char size[8];
    size_t i, n = (size_t)w * (size_t)h * 4;

    for (i = 0; i < 4; i++) {
        size[i] = (unsigned char)((unsigned)w >> (8 * i));
        size[4 + i] = (unsigned char)((unsigned)h >> (8 * i));
    }
    for (i = 0; i < 8; i++) {
        k = (k ^ size[i]) * 0x100000001B3ull;
    }
    for (i = 0; i < n; i++) {
        k = (k ^ rgba[i]) * 0x100000001B3ull;
    }
    return k;
}

static u32 slot_of(unsigned long long key, u32 size) {
    return (u32)(key ^ (key >> 32)) & (size - 1);
}

static Swap *find(unsigned long long key) {
    u32 i;

    if (tableSize == 0 || key == 0) {
        return NULL;
    }
    for (i = slot_of(key, tableSize);; i = (i + 1) & (tableSize - 1)) {
        if (table[i].key == key) {
            return &table[i];
        }
        if (table[i].key == 0) {
            return NULL;
        }
    }
}

static int grow(void) {
    u32 size = tableSize ? tableSize * 2 : 256, i;
    Swap *t = calloc(size, sizeof(Swap));

    if (t == NULL) {
        return 0;
    }
    for (i = 0; i < tableSize; i++) {
        if (table[i].key != 0) {
            u32 j = slot_of(table[i].key, size);
            while (t[j].key != 0) {
                j = (j + 1) & (size - 1);
            }
            t[j] = table[i];
        }
    }
    free(table);
    table = t;
    tableSize = size;
    return 1;
}

int gfx_swap_add(unsigned long long key, const unsigned char *rgba, int w, int h) {
    unsigned long long bytes;
    u32 i;

    if (key == 0 || rgba == NULL || w <= 0 || h <= 0 || w > SWAP_MAX_SIDE || h > SWAP_MAX_SIDE) {
        return -1;
    }
    if (find(key) != NULL) {
        return 0;
    }
    bytes = (unsigned long long)w * (unsigned long long)h * 4;
    if (swapBytes + bytes > SWAP_MAX_BYTES) {
        return -1;
    }
    if ((u32)(swapCount + 1) * 2 > tableSize && !grow()) {
        return -1;
    }
    for (i = slot_of(key, tableSize); table[i].key != 0; i = (i + 1) & (tableSize - 1)) {
    }
    table[i].rgba = malloc((size_t)bytes);
    if (table[i].rgba == NULL) {
        return -1;
    }
    memcpy(table[i].rgba, rgba, (size_t)bytes);
    table[i].key = key;
    table[i].w = w;
    table[i].h = h;
    table[i].tex = 0;
    swapCount++;
    swapBytes += bytes;
    gfxSwapGen++;
    return 1;
}

void gfx_swap_clear(void) {
    u32 i;

    for (i = 0; i < tableSize; i++) {
        if (table[i].tex != 0) {
            glDeleteTextures(1, &table[i].tex);
        }
        free(table[i].rgba);
    }
    free(table);
    table = NULL;
    tableSize = 0;
    swapCount = 0;
    swapBytes = 0;
    gfxSwapGen++;
}

void gfx_swap_shutdown(void) {
    u32 i;

    for (i = 0; i < tableSize; i++) {
        if (table[i].tex != 0) {
            glDeleteTextures(1, &table[i].tex);
            table[i].tex = 0;
        }
    }
    for (i = 0; i < 2; i++) {
        if (models[i].tex != 0) {
            glDeleteTextures(1, &models[i].tex);
            models[i].tex = 0;
        }
    }
    gfxSwapGen++;
}

void gfx_swap_stats(int *count, unsigned long long *bytes) {
    *count = swapCount;
    *bytes = swapBytes;
}

static int power_of_two(int k) {
    return k > 0 && (k & (k - 1)) == 0;
}

GLuint gfx_swap_find(unsigned long long key, int w, int h, int *kx, int *ky) {
    Swap *s = find(key);

    *kx = *ky = 1;
    if (s == NULL || w <= 0 || h <= 0 || s->w % w != 0 || s->h % h != 0 || !power_of_two(s->w / w) ||
        !power_of_two(s->h / h)) {
        return 0;
    }
    if (s->tex == 0) {
        glGenTextures(1, &s->tex);
        glBindTexture(GL_TEXTURE_2D, s->tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s->w, s->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s->rgba);
        gfxStats.textureUploads++;
    }
    *kx = s->w / w;
    *ky = s->h / h;
    return s->tex;
}

void gfx_swap_set_dump(void (*dump)(unsigned long long key, const unsigned char *rgba, int w, int h)) {
    dumpFn = dump;
}

void gfx_swap_dumped(unsigned long long key, const u32 *rgba, int w, int h) {
    u32 i;

    if (dumpFn == NULL || key == 0) {
        return;
    }
    if ((dumpedCount + 1) * 2 > dumpedSize) {
        u32 size = dumpedSize ? dumpedSize * 2 : 1024, j;
        unsigned long long *t = calloc(size, sizeof(*t));
        if (t == NULL) {
            return;
        }
        for (j = 0; j < dumpedSize; j++) {
            if (dumped[j] != 0) {
                u32 k = slot_of(dumped[j], size);
                while (t[k] != 0) {
                    k = (k + 1) & (size - 1);
                }
                t[k] = dumped[j];
            }
        }
        free(dumped);
        dumped = t;
        dumpedSize = size;
    }
    for (i = slot_of(key, dumpedSize); dumped[i] != 0; i = (i + 1) & (dumpedSize - 1)) {
        if (dumped[i] == key) {
            return;
        }
    }
    dumped[i] = key;
    dumpedCount++;
    dumpFn(key, (const unsigned char *)rgba, w, h);
}

/* ---- Model swaps (gfx.h). A model is a display list in the game's own microcode, built here: the state that the
   model needs, then its vertices in batches of 15 and five triangles to a batch. The list and the vertices lie in
   one buffer that gfx_mem gives at GFX_MODEL_LIST(kind). Its picture is a texture of 32 x 32 texels, which the
   renderer draws with the model's own picture in its place, as for an inset. */


static void put32(u8 *p, u32 v) {
    memcpy(p, &v, 4);
}

static void put16(u8 *p, s16 v) {
    memcpy(p, &v, 2);
}

static s16 clamp16(float v) {
    v = v < 0.0f ? v - 0.5f : v + 0.5f;
    return (s16)(v < -32768.0f ? -32768 : v > 32767.0f ? 32767 : (int)v);
}

static s8 clamp8(float v) {
    v = v * 127.0f;
    v = v < 0.0f ? v - 0.5f : v + 0.5f;
    return (s8)(v < -127.0f ? -127 : v > 127.0f ? 127 : (int)v);
}

static void free_model(Model *m) {
    if (m->tex != 0) {
        glDeleteTextures(1, &m->tex);
    }
    free(m->bytes);
    free(m->rgba);
    memset(m, 0, sizeof(*m));
}

int gfx_swap_model(int kind, const float *tris, int count, const unsigned char *rgba, int w, int h) {
    /* The list's start: 14 commands; each batch: one G_VTX, five G_TRI1; the end: one. */
    static const u32 head[][2] = {
        {0xE7000000u, 0},           /* G_RDPPIPESYNC */
        {0xBA001402u, 0},           /* G_SETOTHERMODE_H: the cycle type, one cycle */
        {0xBA000C02u, 0x2000u},     /* the texture filter, bilinear */
        {0xBA001301u, 0x80000u},    /* the texture perspective on */
        {0xBA000E02u, 0},           /* no palette */
        {0xBA000903u, 0xC00u},      /* the texture filter of the color converter */
        {0xB900031Du, 0x00552078u}, /* G_SETOTHERMODE_L: G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2 */
        {0xB9000002u, 0},           /* no alpha compare */
        {0xFC121824u, 0xFF33FFFFu}, /* G_SETCOMBINE: texel times shade, both cycles */
        {0xBB000001u, 0xFFFFFFFFu}, /* G_TEXTURE: on, tile 0, the whole scale */
        {0xB6000000u, 0x000C1000u}, /* G_CLEARGEOMETRYMODE: texture generation, front faces culled */
        {0xB7000000u, 0x00022205u}, /* G_SETGEOMETRYMODE: Z buffer, shade, smooth, lighting, back faces culled */
    };
    int batches, i, k, j;
    u32 listWords, listBytes, vtxBytes, at;
    u8 *b;
    u32 base = GFX_MODEL_LIST(kind);
    Model m;

    if (kind < 0 || kind > 1 || tris == NULL || count <= 0 || count > GFX_MODEL_MAX_TRIANGLES) {
        return -1;
    }
    if (rgba != NULL) {
        int kx = w / MODEL_TILE, ky = h / MODEL_TILE;
        if (w < MODEL_TILE || h < MODEL_TILE || w > SWAP_MAX_SIDE || h > SWAP_MAX_SIDE || w % MODEL_TILE ||
            h % MODEL_TILE || !power_of_two(kx) || !power_of_two(ky)) {
            return -1;
        }
    }
    memset(&m, 0, sizeof(m));
    m.w = rgba ? w : MODEL_TILE;
    m.h = rgba ? h : MODEL_TILE;
    m.rgba = malloc((size_t)m.w * m.h * 4);
    if (m.rgba == NULL) {
        return -1;
    }
    if (rgba) {
        memcpy(m.rgba, rgba, (size_t)m.w * m.h * 4);
    } else {
        memset(m.rgba, 0xFF, (size_t)m.w * m.h * 4);
    }
    batches = (count + 4) / 5;
    /* head, the 5 commands of the texture's load, the batches, the end. */
    listWords = (u32)(sizeof(head) / sizeof(head[0])) + 5 + (u32)batches * 6 + 1;
    listBytes = listWords * 8;
    vtxBytes = (u32)count * 3 * 16;
    m.size = listBytes + vtxBytes;
    m.bytes = calloc(1, m.size);
    if (m.bytes == NULL) {
        free(m.rgba);
        return -1;
    }
    b = m.bytes;
    at = 0;
    for (i = 0; i < (int)(sizeof(head) / sizeof(head[0])); i++, at += 8) {
        put32(b + at, head[i][0]);
        put32(b + at + 4, head[i][1]);
    }
    /* The picture: RGBA 16 bits, 32 x 32 texels, wrapped, loaded as a block. */
    put32(b + at, 0xFD100000u);                      /* G_SETTIMG: RGBA, 16 bits, width 1 */
    put32(b + at + 4, GFX_MODEL_PICTURE(kind));
    at += 8;
    put32(b + at, 0xF5100000u);                      /* G_SETTILE: the load tile */
    put32(b + at + 4, 0x07000000u);
    at += 8;
    put32(b + at, 0xF3000000u);                      /* G_LOADBLOCK: 1024 texels, dxt 256 */
    put32(b + at + 4, 0x073FF100u);
    at += 8;
    put32(b + at, 0xF5101000u);                      /* G_SETTILE: tile 0, a line of 8 words, wrapped, masks 5 */
    put32(b + at + 4, 0x00014050u);
    at += 8;
    put32(b + at, 0xF2000000u);                      /* G_SETTILESIZE: tile 0, 32 x 32 */
    put32(b + at + 4, 0x0007C07Cu);
    at += 8;
    for (k = 0; k < batches; k++) {
        int n = count - k * 5 > 5 ? 5 : count - k * 5;
        u32 vtx = base + listBytes + (u32)k * 15 * 16;
        put32(b + at, 0x04000000u | (u32)(n * 3) << 10 | (u32)(n * 3 * 16 - 1));
        put32(b + at + 4, vtx);
        at += 8;
        for (j = 0; j < 5; j++, at += 8) {
            if (j < n) {
                put32(b + at, 0xBF000000u);
                put32(b + at + 4, (u32)(j * 3 * 2) << 16 | (u32)((j * 3 + 1) * 2) << 8 | (u32)((j * 3 + 2) * 2));
            } else {
                put32(b + at, 0x00000000u); /* G_SPNOOP */
                put32(b + at + 4, 0);
            }
        }
    }
    put32(b + at, 0xB8000000u); /* G_ENDDL */
    put32(b + at + 4, 0);
    at += 8;
    for (i = 0; i < count * 3; i++) {
        const float *c = tris + (size_t)i * 8;
        u8 *v = b + listBytes + (u32)i * 16;
        float len = sqrtf(c[5] * c[5] + c[6] * c[6] + c[7] * c[7]);
        float nk = len > 0.0f ? 1.0f / len : 0.0f;
        put16(v, clamp16(c[0]));
        put16(v + 2, clamp16(c[1]));
        put16(v + 4, clamp16(c[2]));
        put16(v + 8, clamp16(c[3] * MODEL_TILE * 32.0f));
        put16(v + 10, clamp16((1.0f - c[4]) * MODEL_TILE * 32.0f));
        v[12] = (u8)clamp8(c[5] * nk);
        v[13] = (u8)clamp8(c[6] * nk);
        v[14] = (u8)clamp8(c[7] * nk);
        v[15] = 0xFF;
    }
    free_model(&models[kind]);
    models[kind] = m;
    return 0;
}

void gfx_swap_model_clear(void) {
    free_model(&models[0]);
    free_model(&models[1]);
}

int gfx_swap_model_has(int kind) {
    return kind >= 0 && kind <= 1 && models[kind].bytes != NULL;
}

const u8 *gfx_swap_model_mem(u32 addr, u32 size) {
    int kind = (int)((addr - GFX_MODEL_FIRST) >> 24);
    u32 off;
    if (kind < 0 || kind > 1 || models[kind].bytes == NULL) {
        return NULL;
    }
    off = addr - GFX_MODEL_LIST(kind);
    if (off > models[kind].size || size > models[kind].size - off) {
        return NULL;
    }
    return models[kind].bytes + off;
}

unsigned int gfx_swap_model_picture(u32 addr, int *w, int *h) {
    int kind = (int)((addr - GFX_MODEL_PICTURE_FIRST) >> 16);
    Model *m;
    if (addr < GFX_MODEL_PICTURE_FIRST || kind < 0 || kind > 1 || models[kind].bytes == NULL) {
        return 0;
    }
    m = &models[kind];
    if (m->tex == 0) {
        glGenTextures(1, &m->tex);
        glBindTexture(GL_TEXTURE_2D, m->tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m->w, m->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, m->rgba);
    }
    *w = m->w;
    *h = m->h;
    return m->tex;
}
