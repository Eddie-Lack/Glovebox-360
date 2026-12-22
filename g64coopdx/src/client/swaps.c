/* The swap packs in the program (swaps.h). */
#include "swaps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "soundout.h"
#include "../../weemitt/src/gfx/gfx.h"
#include "../../weemitt/src/port/u8file.h"

static g64_swap_pack packs[G64_SWAP_PACKS];
static int packCount;
static char swapsDir[1100], listPath[1100], dumpDir[1100];

static void paths(void) {
    char *pref;
    if (swapsDir[0])
        return;
    pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(swapsDir, sizeof swapsDir, "%.1000sswaps", pref ? pref : "");
    snprintf(listPath, sizeof listPath, "%.1000sswaps.txt", pref ? pref : "");
    snprintf(dumpDir, sizeof dumpDir, "%.1000stexture-dump", pref ? pref : "");
    SDL_free(pref);
    u8_mkdir(swapsDir);
}

static int add(uint64_t key, const uint8_t *rgba, int w, int h) {
    return gfx_swap_add(key, rgba, w, h);
}

static int add_model(int kind, const float *tris, int n, const uint8_t *rgba, int w, int h) {
    return gfx_swap_model(kind, tris, n, rgba, w, h);
}

static void dump(unsigned long long key, const unsigned char *rgba, int w, int h) {
    g64_swaps_dump(dumpDir, key, rgba, w, h);
}

void g64_swaps_load(void) {
    const char *env = getenv("GLOVER_TEXTURE_DUMP");
    int added, i;

    paths();
    gfx_swap_clear();
    gfx_swap_model_clear();
    packCount = g64_swaps_scan(swapsDir, listPath, packs, G64_SWAP_PACKS);
    added = g64_swaps_apply(swapsDir, packs, packCount, add);
    {
        int models = g64_swaps_apply_models(swapsDir, packs, packCount, add_model);
        if (packCount > 0)
            printf("swap packs: %d models in use\n", models);
    }
    {
        /* The sounds go to the sound output, which frees the table before. */
        g64_snd_swaps *t = calloc(1, sizeof *t);
        int sounds = t ? g64_swaps_apply_sounds(swapsDir, packs, packCount, t) : 0;
        if (packCount > 0)
            printf("swap packs: %d sounds in use\n", sounds);
        soundout_swaps(t);
    }
    for (i = 0; i < packCount; i++)
        if (packs[i].on && (!packs[i].ok || packs[i].refused))
            printf("swap pack %s: %s\n", packs[i].folder, packs[i].why);
    if (packCount > 0)
        printf("swap packs: %d, %d pictures in use\n", packCount, added);
    fflush(stdout);
    if (env != NULL && env[0]) {
        u8_mkdir(dumpDir);
        gfx_swap_set_dump(dump);
    } else {
        gfx_swap_set_dump(NULL);
    }
}

int g64_swaps_list(const g64_swap_pack **out) {
    *out = packs;
    return packCount;
}

void g64_swaps_set_on(int i, int on) {
    if (i < 0 || i >= packCount)
        return;
    packs[i].on = on != 0;
    g64_swaps_save(listPath, packs, packCount);
    g64_swaps_load();
}

void g64_swaps_move(int i, int step) {
    g64_swap_pack t;
    int j = i + step;
    if (i < 0 || i >= packCount || j < 0 || j >= packCount)
        return;
    t = packs[i];
    packs[i] = packs[j];
    packs[j] = t;
    g64_swaps_save(listPath, packs, packCount);
    g64_swaps_load();
}

const char *g64_swaps_folder(void) {
    static char withSlash[1104];
    paths();
    snprintf(withSlash, sizeof withSlash, "%s/", swapsDir);
    return withSlash;
}
