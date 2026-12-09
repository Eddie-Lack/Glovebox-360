/* The boss arenas without their bosses (bossfree.h). */
#include "bossfree.h"

#include <stdlib.h>
#include <string.h>

#include "canvas.h"
#include "pack.h"

const int g64_boss_arenas[G64_BOSS_ARENAS] = {13, 18, 23, 28, 33, G64_CANVAS_LEVEL};

void g64_boss_free_release(g64_boss_free *b) {
    free(b->data);
    memset(b, 0, sizeof *b);
}

const char *g64_boss_free_make(const uint8_t *rom, size_t romSize, int skip, g64_boss_free *out) {
    uint8_t *file[G64_BOSS_ARENAS];
    size_t i, k, end = 0;
    const char *why = NULL;
    memset(out, 0, sizeof *out);
    memset(file, 0, sizeof file);
    if (!rom)
        return "there's no ROM";
    for (i = 0; i < G64_BOSS_ARENAS && !why; i++) {
        int level = g64_boss_arenas[i];
        size_t at = 0, n = 0;
        if (level == skip)
            continue;
        k = (size_t)out->count;
        why = g64_pack_level_from_rom(rom, romSize, level, &at, &n);
        if (!why)
            why = level == G64_CANVAS_LEVEL ? g64_canvas_strip(rom + at, n, &file[k], &out->size[k], NULL)
                                            : g64_boss_strip(rom + at, n, &file[k], &out->size[k], NULL);
        if (!why) {
            out->level[k] = level;
            out->at[k] = (end + 7) & ~(size_t)7;
            end = out->at[k] + out->size[k];
            out->count++;
        }
    }
    if (!why && out->count) {
        out->data = calloc(1, end);
        if (!out->data)
            why = "out of memory";
    }
    for (k = 0; k < (size_t)out->count; k++) {
        if (!why)
            memcpy(out->data + out->at[k], file[k], out->size[k]);
        free(file[k]);
    }
    if (why) {
        free(out->data);
        memset(out, 0, sizeof *out);
        return why;
    }
    out->dataSize = end;
    return NULL;
}
