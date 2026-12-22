/* g64coopdx: texture swaps (gfx.h, docs/swap-packs.md). The renderer decodes a texture as gfx_tex.c always has,
   hashes the decoded texels, and draws the swap's picture in its place when one has that key. A swap's picture
   goes to OpenGL the first time a texture with its key is drawn. */
#include "gfx_host.h"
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
