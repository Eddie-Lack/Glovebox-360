/* Swap packs' files (src/client/swappack.h, src/client/swapload.h): the PNG reader against the files of
   tests/net/swappng.py, the writer, swap.txt, the pictures' names, swaps.txt, and a swaps folder read from disk.
   Usage: swappack_test PNGS WORK. PNGS is the folder that swappng.py wrote; WORK is a folder for the test's own
   files, which it makes, and may hold a run before's. Each line it prints is the same on Linux and Windows. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/modelswap.h"
#include "../../src/client/swapload.h"
#include "../../src/client/swappack.h"
#include "../../weemitt/src/port/u8file.h"

static int fails;

static void check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
}

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = u8_fopen(path, "rb");
    uint8_t *d;
    long len;
    *n = 0;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = malloc(len > 0 ? (size_t)len : 1);
    if (d && fread(d, 1, (size_t)len, f) != (size_t)len) {
        free(d);
        d = NULL;
    }
    fclose(f);
    *n = (size_t)len;
    return d;
}

static void spit(const char *path, const void *d, size_t n) {
    FILE *f = u8_fopen(path, "wb");
    if (f) {
        fwrite(d, 1, n, f);
        fclose(f);
    }
}

static void png_cases(const char *dir) {
    char path[1024], line[128];
    FILE *list;
    int count = 0;

    snprintf(path, sizeof path, "%s/cases.txt", dir);
    list = u8_fopen(path, "r");
    check(list != NULL, "swappng.py's list of cases");
    if (!list)
        return;
    while (fgets(line, sizeof line, list)) {
        char name[64], kind[8], what[200], why[96];
        uint8_t *file, *want, *rgba = NULL;
        size_t n, wn;
        int w, h, r;
        if (sscanf(line, "%63s %7s", name, kind) != 2)
            continue;
        snprintf(path, sizeof path, "%s/%s.png", dir, name);
        file = slurp(path, &n);
        why[0] = 0;
        r = file ? g64_swap_png_decode(file, n, &rgba, &w, &h, why, sizeof why) : -1;
        if (!strcmp(kind, "ok")) {
            int same = 0;
            snprintf(path, sizeof path, "%s/%s.rgba", dir, name);
            want = slurp(path, &wn);
            if (r == 0 && want && wn >= 8) {
                int ww = want[0] | want[1] << 8 | want[2] << 16 | want[3] << 24;
                int wh = want[4] | want[5] << 8 | want[6] << 16 | want[7] << 24;
                same = ww == w && wh == h && wn == 8 + (size_t)w * h * 4 && !memcmp(want + 8, rgba, wn - 8);
            }
            snprintf(what, sizeof what, "%s: reads to the pixels it holds", name);
            check(same, what);
            free(want);
        } else {
            snprintf(what, sizeof what, "%s: refused (%s)", name, why);
            check(r != 0 && rgba == NULL && why[0], what);
        }
        free(rgba);
        free(file);
        count++;
    }
    fclose(list);
    check(count >= 25, "every case was read");
}

static void png_round_trip(void) {
    uint8_t px[37 * 5 * 4], *png, *back;
    size_t n;
    int i, w, h, ok;
    char why[96];
    for (i = 0; i < (int)sizeof px; i++)
        px[i] = (uint8_t)(i * 131 + 7);
    ok = g64_swap_png_encode(px, 37, 5, &png, &n) == 0;
    ok = ok && g64_swap_png_decode(png, n, &back, &w, &h, why, sizeof why) == 0;
    check(ok && w == 37 && h == 5 && !memcmp(px, back, sizeof px), "the writer's file reads back the same pixels");
    if (ok)
        free(back);
    free(png);
    check(g64_swap_png_encode(px, 0, 5, &png, &n) != 0, "the writer refuses a picture of no width");
    check(g64_swap_png_encode(px, 4097, 1, &png, &n) != 0, "the writer refuses a picture over 4096 wide");
}

static int info(const char *text, g64_swap_info *i, char *why) {
    return g64_swap_info_parse((const uint8_t *)text, strlen(text), i, why, 96);
}

static void info_cases(void) {
    g64_swap_info i;
    char why[96], big[5000];
    check(info("name=Shiny\r\nauthor=Ana\nversion=2\ndescription=A brighter glove.\n\n", &i, why) == 0 &&
              !strcmp(i.name, "Shiny") && !strcmp(i.author, "Ana") && !strcmp(i.version, "2") &&
              !strcmp(i.description, "A brighter glove."),
          "swap.txt: every key, with CR LF and an empty line");
    check(info("author=Ana\n", &i, why) != 0 && strstr(why, "no name"), "swap.txt: no name");
    check(info("name=A\nlevel=3\n", &i, why) != 0 && strstr(why, "line 2"), "swap.txt: a key it doesn't use");
    check(info("name=A\njust text\n", &i, why) != 0, "swap.txt: a line without =");
    check(info("name=123456789012345678901234567890123\n", &i, why) != 0, "swap.txt: a name of 33 characters");
    check(info("name=12345678901234567890123456789012\n", &i, why) == 0, "swap.txt: a name of 32 characters");
    check(info("name=A\x01\n", &i, why) != 0, "swap.txt: a control character");
    memset(big, 'a', sizeof big - 1);
    big[sizeof big - 1] = 0;
    memcpy(big, "name=", 5);
    check(info(big, &i, why) != 0, "swap.txt: over 4096 bytes");
}

static void name_cases(void) {
    uint64_t k = 0;
    check(g64_swap_key_from_name("0123456789abcdef.png", &k) && k == 0x0123456789ABCDEFull, "a name of the key");
    check(g64_swap_key_from_name("0123456789ABCDEF-glove.PNG", &k) && k == 0x0123456789ABCDEFull,
          "a name of the key and a word, in capitals");
    check(g64_swap_key_from_name("0123456789abcdef_x.png", &k) && g64_swap_key_from_name("0123456789abcdef x.png", &k),
          "_ and a space after the key");
    check(!g64_swap_key_from_name("0123456789abcdefx.png", &k), "a letter right after the key");
    check(!g64_swap_key_from_name("0123456789abcde.png", &k), "15 digits");
    check(!g64_swap_key_from_name("0123456789abcdeg.png", &k), "a letter that isn't a digit");
    check(!g64_swap_key_from_name("0123456789abcdef.bmp", &k), "another kind of file");
    check(!g64_swap_key_from_name("0123456789abcdef.png.txt", &k), "a name that ends otherwise");
}

static void list_cases(void) {
    g64_swap_choice c[4];
    const char *text = "on blue\r\noff red\n# a note\non ../up\non blue\nmaybe green\non \non green\non more\n";
    char out[256];
    int n = g64_swap_list_parse((const uint8_t *)text, strlen(text), c, 4);
    check(n == 4 && !strcmp(c[0].folder, "blue") && c[0].on && !strcmp(c[1].folder, "red") && !c[1].on &&
              !strcmp(c[2].folder, "green") && !strcmp(c[3].folder, "more"),
          "swaps.txt: kept in order; a path, a name again, an empty name and other lines left out; at most 4");
    check(g64_swap_list_write(c, 2, out, sizeof out) > 0 && !strcmp(out, "on blue\noff red\n"),
          "swaps.txt written back");
    check(g64_swap_list_write(c, 4, out, 10) == 0, "swaps.txt that doesn't fit");
}

static int obj(const char *text, float **t, int *n, char *why) {
    return g64_obj_parse(text, strlen(text), t, n, why, 96);
}

static void obj_cases(void) {
    float *t = NULL;
    int n = 0;
    char why[96];
    check(obj("# a quad\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n"
              "f 1/1/1 2/2/1 3/3/1 4/4/1\n", &t, &n, why) == 0 && n == 2 &&
              t[8] == 1.0f && t[11] == 1.0f && t[16 + 0] == 1.0f && t[16 + 1] == 1.0f && t[16 + 7] == 1.0f &&
              t[24 + 8] == 1.0f && t[24 + 16] == 0.0f && t[24 + 17] == 1.0f,
          "OBJ: a quad cut in two from its first corner, with its texture places and normals");
    free(t);
    check(obj("v 0 0 0\r\nv 2 0 0\r\nv 0 2 0\r\nf -3 -2 -1\r\n", &t, &n, why) == 0 && n == 1 && t[7] == 1.0f &&
              t[3] == 0.0f,
          "OBJ: CR LF, indices from the end, no texture place, the face's own normal");
    free(t);
    check(obj("v 0 0 0\nv 1e1 0 0\nv 0 +1.5E+1 0\nvn 1 0 0\nf 1//1 2//1 3//1\n", &t, &n, why) == 0 && n == 1 &&
              t[8] == 10.0f && t[17] == 15.0f && t[5] == 1.0f,
          "OBJ: exponents and v//vn");
    free(t);
    check(obj("o box\ng side\nusemtl red\ns off\nvp 1 2\nv 0 0 0\nv 1 0 0\nv 0 1 0\nl 1 2\nf 1 2 3\n", &t, &n, why) == 0 &&
              n == 1,
          "OBJ: the other lines are left out");
    free(t);
    check(obj("v 0 0 0\nv 1 0 0\nf 1 2 3\n", &t, &n, why) != 0 && strstr(why, "line 3"), "OBJ: a corner past the points");
    check(obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n", &t, &n, why) != 0, "OBJ: a face of two corners");
    check(obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n", &t, &n, why) != 0, "OBJ: index 0");
    check(obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1.5 2 3\n", &t, &n, why) != 0, "OBJ: an index with a point");
    check(obj("v 0 0\n", &t, &n, why) != 0 && strstr(why, "too few"), "OBJ: a point of two numbers");
    check(obj("v 40000 0 0\n", &t, &n, why) != 0 && strstr(why, "too far"), "OBJ: a point too far from 0");
    check(obj("v 0 0 0\n", &t, &n, why) != 0 && strstr(why, "no faces"), "OBJ: no faces");
    check(obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3x\n", &t, &n, why) != 0, "OBJ: a letter after an index");
}

static int modelTris[2] = {-1, -1};
/* As gfx_swap_model: a picture's side is 32 times a power of two. */
static int add_model(int kind, const float *tris, int n, const uint8_t *rgba, int w, int h) {
    (void)tris;
    if (rgba != NULL && (w % 32 || h % 32))
        return -1;
    modelTris[kind] = n;
    return 0;
}

static int adds;
static uint64_t addedKeys[16];
static int addedW[16];
static int add(uint64_t key, const uint8_t *rgba, int w, int h) {
    int i;
    (void)rgba;
    for (i = 0; i < adds; i++)
        if (addedKeys[i] == key)
            return 0;
    if (w > 64 || h > 64 || adds == 16)
        return -1;
    addedW[adds] = w;
    addedKeys[adds++] = key;
    return 1;
}

static void folder_cases(const char *work) {
    char swaps[1024], list[1024], p[1200];
    g64_swap_pack packs[8];
    uint8_t px[4 * 4 * 4] = {0}, big[128 * 4 * 4] = {0}, *png;
    size_t n;
    int count, added, i;

    u8_mkdir(work);
    snprintf(swaps, sizeof swaps, "%s/swaps", work);
    snprintf(list, sizeof list, "%s/swaps.txt", work);
    u8_mkdir(swaps);
    /* The files that a run before may have left. */
    u8_remove(list);
    snprintf(p, sizeof p, "%s/dump/0000000000000abc.png", work);
    u8_remove(p);
    /* Three packs: b and a, each with a picture of one key, and c with a broken swap.txt. */
    {
        const char *names[] = {"a", "b", "c", "d-file"};
        for (i = 0; i < 3; i++) {
            snprintf(p, sizeof p, "%s/%s", swaps, names[i]);
            u8_mkdir(p);
            snprintf(p, sizeof p, "%s/%s/textures", swaps, names[i]);
            u8_mkdir(p);
        }
        snprintf(p, sizeof p, "%s/%s", swaps, names[3]);
        spit(p, "x", 1);
    }
    snprintf(p, sizeof p, "%s/a/swap.txt", swaps);
    spit(p, "name=Pack A\n", 12);
    snprintf(p, sizeof p, "%s/b/swap.txt", swaps);
    spit(p, "name=Pack B\n", 12);
    snprintf(p, sizeof p, "%s/c/swap.txt", swaps);
    spit(p, "title=C\n", 8);
    g64_swap_png_encode(px, 4, 4, &png, &n);
    snprintf(p, sizeof p, "%s/a/textures/00000000000000aa.png", swaps);
    spit(p, png, n);
    snprintf(p, sizeof p, "%s/b/textures/00000000000000aa-same.png", swaps);
    spit(p, png, n);
    snprintf(p, sizeof p, "%s/b/textures/00000000000000bb.png", swaps);
    spit(p, png, n);
    snprintf(p, sizeof p, "%s/b/textures/notes.txt", swaps);
    spit(p, "x", 1);
    snprintf(p, sizeof p, "%s/b/textures/00000000000000cc.png", swaps);
    spit(p, "not a picture", 13);
    free(png);
    g64_swap_png_encode(big, 8, 8, &png, &n);
    snprintf(p, sizeof p, "%s/b/textures/00000000000000bb-z.png", swaps);
    spit(p, png, n);
    free(png);
    g64_swap_png_encode(big, 128, 4, &png, &n);
    snprintf(p, sizeof p, "%s/b/textures/00000000000000dd.png", swaps);
    spit(p, png, n);
    free(png);

    count = g64_swaps_scan(swaps, list, packs, 8);
    check(count == 3 && !strcmp(packs[0].folder, "a") && !strcmp(packs[1].folder, "b") && !strcmp(packs[2].folder, "c")
              && packs[0].on && packs[1].on && packs[2].on,
          "without a list: every folder, by name, on (a file is no pack)");
    check(packs[0].ok && !strcmp(packs[0].info.name, "Pack A") && !packs[2].ok && packs[2].why[0],
          "each pack's swap.txt, and why c's was refused");
    /* B first. */
    snprintf(p, sizeof p, "on b\noff gone\non a\n");
    spit(list, p, strlen(p));
    count = g64_swaps_scan(swaps, list, packs, 8);
    check(count == 3 && !strcmp(packs[0].folder, "b") && !strcmp(packs[1].folder, "a") && !strcmp(packs[2].folder, "c"),
          "with a list: its order, a folder that is gone left out, a new folder last");
    adds = 0;
    added = g64_swaps_apply(swaps, packs, count, add);
    check(added == 2 && packs[0].pictures == 5 && packs[0].used == 2 && packs[0].refused == 2 && packs[0].why[0],
          "b first: two of its pictures in use, two refused, with the first reason");
    check(adds == 2 && addedKeys[1] == 0xBB && addedW[1] == 8, "of two pictures for one key, the first by name: ...bb-z.png before ...bb.png");
    check(packs[1].pictures == 1 && packs[1].used == 0 && packs[1].refused == 0,
          "a's picture for the same key isn't used: b is higher on the list");
    packs[0].on = 0;
    check(g64_swaps_save(list, packs, count) == 0, "the list saved");
    count = g64_swaps_scan(swaps, list, packs, 8);
    adds = 0;
    added = g64_swaps_apply(swaps, packs, count, add);
    check(count == 3 && !packs[0].on && added == 1 && packs[1].used == 1 && packs[0].used == 0,
          "with b off, a's picture is used");
    {
        size_t len;
        uint8_t *text = slurp(list, &len);
        check(text && len == strlen("off b\non a\non c\n") && !memcmp(text, "off b\non a\non c\n", len),
              "swaps.txt as saved");
        free(text);
    }
    {
        /* Models: b has a glove, a has a glove and a ball with a picture of a wrong size. b is first: its glove, a's
           ball. */
        char m[1200];
        uint8_t *png2;
        size_t n2;
        g64_swap_pack mp[8];
        int mc, used;
        snprintf(m, sizeof m, "%s/a/models", swaps);
        u8_mkdir(m);
        snprintf(m, sizeof m, "%s/b/models", swaps);
        u8_mkdir(m);
        snprintf(m, sizeof m, "%s/b/models/glove.obj", swaps);
        spit(m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", 31);
        snprintf(m, sizeof m, "%s/a/models/glove.obj", swaps);
        spit(m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nf 1 2 3 4\n", 39);
        snprintf(m, sizeof m, "%s/a/models/ball.obj", swaps);
        spit(m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", 31);
        g64_swap_png_encode(big, 8, 8, &png2, &n2);
        snprintf(m, sizeof m, "%s/a/models/ball.png", swaps);
        spit(m, png2, n2);
        free(png2);
        snprintf(m, sizeof m, "on b\non a\n");
        spit(list, m, strlen(m));
        mc = g64_swaps_scan(swaps, list, mp, 8);
        g64_swaps_apply(swaps, mp, mc, add);
        used = g64_swaps_apply_models(swaps, mp, mc, add_model);
        check(used == 1 && mp[0].models == 1 && mp[0].modelsUsed == 1 && mp[1].models == 2 && mp[1].modelsUsed == 0 &&
                  modelTris[0] == 1 && modelTris[1] == -1 && strstr(mp[1].why, "ball.png"),
              "models: b's glove first; a's ball refused for its picture's size, and the reason given");
    }
    snprintf(p, sizeof p, "%s/dump", work);
    u8_mkdir(p);
    check(g64_swaps_dump(p, 0xABCull, px, 4, 4) == 0, "a texture dumped");
    snprintf(p, sizeof p, "%s/dump/0000000000000abc.png", work);
    {
        uint8_t *file = slurp(p, &n), *back;
        int w, h;
        char why[96];
        check(file && g64_swap_png_decode(file, n, &back, &w, &h, why, sizeof why) == 0 && w == 4 && h == 4,
              "the dump is named by the key and reads back");
        if (file && w == 4)
            free(back);
        free(file);
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: swappack_test PNGS WORK\n");
        return 2;
    }
    png_cases(argv[1]);
    png_round_trip();
    obj_cases();
    info_cases();
    name_cases();
    list_cases();
    folder_cases(argv[2]);
    printf("%s\n", fails ? "FAILED" : "ok   every case");
    return fails ? 1 : 0;
}
