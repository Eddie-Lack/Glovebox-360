/* Fuzz target for swap packs' files (src/client/swappack.c). The first byte picks the reader: the PNG reader,
   swap.txt, swaps.txt, or a picture's file name; the rest is its input. The readers must refuse or give values
   inside their limits. A picture that reads is written and must read back the same. The corpus starts with the
   files of tests/net/swappng.py. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/swappack.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t kind;
    if (size == 0)
        return 0;
    kind = data[0] & 3;
    data++;
    size--;
    if (kind == 0) {
        uint8_t *rgba = NULL, *png = NULL, *back = NULL;
        int w, h, w2, h2;
        size_t n;
        char why[96];
        why[0] = 0;
        if (g64_swap_png_decode(data, size, &rgba, &w, &h, why, sizeof why) == 0) {
            if (w < 1 || h < 1 || w > G64_SWAP_SIDE_MAX || h > G64_SWAP_SIDE_MAX || rgba == NULL)
                abort();
            if (g64_swap_png_encode(rgba, w, h, &png, &n) != 0 ||
                g64_swap_png_decode(png, n, &back, &w2, &h2, why, sizeof why) != 0 || w2 != w || h2 != h ||
                memcmp(back, rgba, (size_t)w * h * 4) != 0)
                abort();
        } else if (rgba != NULL || why[0] == 0) {
            abort();
        }
        free(rgba);
        free(png);
        free(back);
    } else if (kind == 1) {
        g64_swap_info info;
        char why[96];
        if (g64_swap_info_parse(data, size, &info, why, sizeof why) == 0) {
            if (!info.name[0] || strlen(info.name) > 32 || strlen(info.author) > 32 || strlen(info.version) > 16 ||
                strlen(info.description) > 160)
                abort();
        }
    } else if (kind == 2) {
        g64_swap_choice c[G64_SWAP_PACKS];
        char out[G64_SWAP_LIST_MAX];
        int n = g64_swap_list_parse(data, size, c, G64_SWAP_PACKS), i, j;
        if (n < 0 || n > G64_SWAP_PACKS)
            abort();
        for (i = 0; i < n; i++) {
            if (!c[i].folder[0] || strchr(c[i].folder, '/') || strchr(c[i].folder, '\\') || !strcmp(c[i].folder, ".."))
                abort();
            for (j = 0; j < i; j++)
                if (!strcmp(c[i].folder, c[j].folder))
                    abort();
        }
        /* What was read writes a list that reads back the same. */
        if (n > 0) {
            g64_swap_choice again[G64_SWAP_PACKS];
            size_t len = g64_swap_list_write(c, n, out, sizeof out);
            if (len == 0 || g64_swap_list_parse((const uint8_t *)out, len, again, G64_SWAP_PACKS) != n)
                abort();
            for (i = 0; i < n; i++)
                if (strcmp(again[i].folder, c[i].folder) || again[i].on != c[i].on)
                    abort();
        }
    } else {
        char name[300];
        uint64_t key;
        size_t n = size < sizeof name - 1 ? size : sizeof name - 1;
        memcpy(name, data, n);
        name[n] = 0;
        g64_swap_key_from_name(name, &key);
    }
    return 0;
}
