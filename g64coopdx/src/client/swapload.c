/* The swap packs on this machine (swapload.h). */
#include "swapload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../weemitt/src/port/u8file.h"

/* Reads a whole file of at most max bytes. NULL when it can't, or when it is larger. */
static uint8_t *read_file(const char *path, size_t max, size_t *n) {
    FILE *f = u8_fopen(path, "rb");
    uint8_t *d;
    size_t cap = 4096, len = 0;

    *n = 0;
    if (f == NULL)
        return NULL;
    d = malloc(cap);
    while (d != NULL) {
        size_t got;
        if (len == cap) {
            uint8_t *bigger;
            if (cap > max) {
                free(d);
                d = NULL;
                break;
            }
            cap *= 2;
            bigger = realloc(d, cap);
            if (bigger == NULL) {
                free(d);
                d = NULL;
                break;
            }
            d = bigger;
        }
        got = fread(d + len, 1, cap - len, f);
        len += got;
        if (got == 0)
            break;
    }
    fclose(f);
    if (d != NULL && len > max) {
        free(d);
        return NULL;
    }
    *n = len;
    return d;
}

static int is_folder(const char *path) {
    u8_dir d;
    if (u8_opendir(&d, path) != 0)
        return 0;
    u8_closedir(&d);
    return 1;
}

static int by_folder(const void *a, const void *b) {
    return strcmp(((const g64_swap_pack *)a)->folder, ((const g64_swap_pack *)b)->folder);
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void read_info(const char *swapsDir, g64_swap_pack *p) {
    char path[1200];
    size_t n;
    uint8_t *text;

    p->ok = 0;
    p->why[0] = 0;
    snprintf(path, sizeof path, "%.1000s/%.63s/swap.txt", swapsDir, p->folder);
    text = read_file(path, G64_SWAP_INFO_MAX, &n);
    if (text == NULL) {
        snprintf(p->why, sizeof p->why, "no swap.txt, or it is too long");
        return;
    }
    p->ok = g64_swap_info_parse(text, n, &p->info, p->why, sizeof p->why) == 0;
    free(text);
}

int g64_swaps_scan(const char *swapsDir, const char *listPath, g64_swap_pack *out, int max) {
    g64_swap_choice listed[G64_SWAP_PACKS];
    int nListed = 0, count = 0, firstNew, i;
    size_t n;
    uint8_t *text = read_file(listPath, G64_SWAP_LIST_MAX, &n);
    u8_dir d;
    const char *name;

    if (text != NULL) {
        nListed = g64_swap_list_parse(text, n, listed, G64_SWAP_PACKS);
        free(text);
    }
    for (i = 0; i < nListed && count < max; i++) {
        char path[1200];
        snprintf(path, sizeof path, "%.1000s/%.63s", swapsDir, listed[i].folder);
        if (!is_folder(path))
            continue;
        memset(&out[count], 0, sizeof out[count]);
        snprintf(out[count].folder, sizeof out[count].folder, "%.63s", listed[i].folder);
        out[count].on = listed[i].on;
        count++;
    }
    firstNew = count;
    if (u8_opendir(&d, swapsDir) == 0) {
        while ((name = u8_readdir(&d)) != NULL && count < max) {
            char path[1200];
            g64_swap_choice probe;
            uint8_t line[G64_SWAP_FOLDER_MAX + 8];
            int known = 0, len;

            /* The same rules for a folder's name as the list's. */
            len = snprintf((char *)line, sizeof line, "on %s", name);
            if (len < 0 || len >= (int)sizeof line || g64_swap_list_parse(line, (size_t)len, &probe, 1) != 1)
                continue;
            for (i = 0; i < count; i++)
                if (!strcmp(out[i].folder, name))
                    known = 1;
            snprintf(path, sizeof path, "%.1000s/%.63s", swapsDir, name);
            if (known || !is_folder(path))
                continue;
            memset(&out[count], 0, sizeof out[count]);
            snprintf(out[count].folder, sizeof out[count].folder, "%.63s", name);
            out[count].on = 1;
            count++;
        }
        u8_closedir(&d);
    }
    qsort(out + firstNew, (size_t)(count - firstNew), sizeof *out, by_folder);
    for (i = 0; i < count; i++)
        read_info(swapsDir, &out[i]);
    return count;
}

int g64_swaps_save(const char *listPath, const g64_swap_pack *p, int count) {
    g64_swap_choice c[G64_SWAP_PACKS] = { { { 0 }, 0 } };
    char text[G64_SWAP_LIST_MAX];
    char tmp[1200];
    size_t len;
    FILE *f;
    int i;

    if (count > G64_SWAP_PACKS)
        count = G64_SWAP_PACKS;
    for (i = 0; i < count; i++) {
        snprintf(c[i].folder, sizeof c[i].folder, "%.63s", p[i].folder);
        c[i].on = p[i].on;
    }
    len = g64_swap_list_write(c, count, text, sizeof text);
    if (len == 0 && count > 0)
        return -1;
    snprintf(tmp, sizeof tmp, "%.1100s.new", listPath);
    f = u8_fopen(tmp, "wb");
    if (f == NULL)
        return -1;
    if (fwrite(text, 1, len, f) != len) {
        fclose(f);
        u8_remove(tmp);
        return -1;
    }
    if (fclose(f) != 0) {
        u8_remove(tmp);
        return -1;
    }
    return u8_replace(tmp, listPath);
}

int g64_swaps_apply(const char *swapsDir, g64_swap_pack *p, int count,
                    int (*add)(uint64_t key, const uint8_t *rgba, int w, int h)) {
    int added = 0, i;

    for (i = 0; i < count; i++) {
        char dir[1200];
        u8_dir d;
        const char *name;
        char **names;
        size_t nNames, capNames, k;

        p[i].pictures = p[i].used = p[i].refused = 0;
        if (!p[i].on || !p[i].ok)
            continue;
        snprintf(dir, sizeof dir, "%.1000s/%.63s/textures", swapsDir, p[i].folder);
        if (u8_opendir(&d, dir) != 0)
            continue;
        /* The pictures by name: of two with one key, the first by name is used, on every system. */
        names = NULL;
        nNames = capNames = 0;
        while ((name = u8_readdir(&d)) != NULL) {
            uint64_t key;
            if (!g64_swap_key_from_name(name, &key) || strlen(name) > 255)
                continue;
            if (nNames == capNames) {
                char **more;
                capNames = capNames ? capNames * 2 : 64;
                more = realloc(names, capNames * sizeof *names);
                if (more == NULL)
                    break;
                names = more;
            }
            names[nNames] = malloc(strlen(name) + 1);
            if (names[nNames] == NULL)
                break;
            memcpy(names[nNames], name, strlen(name) + 1);
            nNames++;
        }
        u8_closedir(&d);
        if (nNames > 0)
            qsort(names, nNames, sizeof *names, by_name);
        for (k = 0; k < nNames; k++) {
            char path[1500], why[96];
            uint64_t key;
            uint8_t *file, *rgba;
            size_t n;
            int w, h, r;

            name = names[k];
            g64_swap_key_from_name(name, &key);
            p[i].pictures++;
            snprintf(path, sizeof path, "%.1200s/%.255s", dir, name);
            file = read_file(path, G64_SWAP_PNG_MAX, &n);
            if (file == NULL) {
                p[i].refused++;
                if (!p[i].why[0])
                    snprintf(p[i].why, sizeof p[i].why, "%.40s: can't be read, or is too large", name);
                continue;
            }
            r = g64_swap_png_decode(file, n, &rgba, &w, &h, why, sizeof why);
            free(file);
            if (r != 0) {
                p[i].refused++;
                if (!p[i].why[0])
                    snprintf(p[i].why, sizeof p[i].why, "%.40s: %.80s", name, why);
                continue;
            }
            r = add(key, rgba, w, h);
            free(rgba);
            if (r > 0) {
                p[i].used++;
                added++;
            } else if (r < 0) {
                p[i].refused++;
                if (!p[i].why[0])
                    snprintf(p[i].why, sizeof p[i].why, "%.40s: too large, or no memory left for it", name);
            }
        }
        for (k = 0; k < nNames; k++)
            free(names[k]);
        free(names);
    }
    return added;
}

int g64_swaps_dump(const char *dir, uint64_t key, const uint8_t *rgba, int w, int h) {
    char path[1200];
    FILE *f;
    uint8_t *png;
    size_t n;
    int ok;

    snprintf(path, sizeof path, "%.1100s/%016llx.png", dir, (unsigned long long)key);
    f = u8_fopen(path, "rb");
    if (f != NULL) {
        fclose(f);
        return 0;
    }
    if (g64_swap_png_encode(rgba, w, h, &png, &n) != 0)
        return -1;
    f = u8_fopen(path, "wb");
    ok = f != NULL && fwrite(png, 1, n, f) == n;
    if (f != NULL && fclose(f) != 0)
        ok = 0;
    free(png);
    return ok ? 0 : -1;
}
