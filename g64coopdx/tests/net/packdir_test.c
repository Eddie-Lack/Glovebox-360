/* The removal of a pack the player owns (src/client/packdir.h): the names it takes, and that it never leaves the
 * packs folder, follows a link, or removes a folder that holds more than files. argv[1] is a scratch folder, which
 * must not exist yet. */
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE
#endif

#include "../../src/client/packdir.h"
#include "../../weemitt/src/port/u8file.h"

#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

static int failures;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #c);                \
            failures++;                                                  \
        }                                                                \
    } while (0)

static char base[900];

static const char *at(const char *rel) {
    static char out[4][1100];
    static int n;
    char *o = out[n++ & 3];
    snprintf(o, sizeof out[0], "%s/%s", base, rel);
    return o;
}

static void put(const char *rel) {
    FILE *f = u8_fopen(at(rel), "wb");
    if (f) {
        fputs("x\n", f);
        fclose(f);
    }
}

static int exists(const char *rel) {
    FILE *f = u8_fopen(at(rel), "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

static int folder(const char *rel) {
    u8_dir d;
    if (u8_opendir(&d, at(rel)) != 0)
        return 0;
    u8_closedir(&d);
    return 1;
}

/* A pack's folder with its files. */
static void pack(const char *rel) {
    char p[300];
    u8_mkdir(at(rel));
    snprintf(p, sizeof p, "%s/pack.txt", rel);
    put(p);
    snprintf(p, sizeof p, "%s/level.lev", rel);
    put(p);
}

/* A pack's folder whose pack.txt holds the text. */
static void text_pack(const char *rel, const char *text) {
    char p[300];
    FILE *f;
    u8_mkdir(at(rel));
    snprintf(p, sizeof p, "%s/pack.txt", rel);
    f = u8_fopen(at(p), "wb");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

int main(int argc, char **argv) {
    char err[200], packs[1100];
    if (argc < 2) {
        printf("usage: packdir_test SCRATCH\n");
        return 2;
    }
    snprintf(base, sizeof base, "%s", argv[1]);
    if (u8_mkdir(base) != 0) {
        printf("packdir_test: the scratch folder %s couldn't be made\n", base);
        return 2;
    }
    snprintf(packs, sizeof packs, "%s", at("packs"));
    u8_mkdir(packs);
    u8_mkdir(at("outside"));
    put("outside/keep.txt");

    /* The names. */
    CHECK(g64_pack_folder_name_ok("forge-mine"));
    CHECK(g64_pack_folder_name_ok("0123456789abcdef0123456789abcdef"));
    CHECK(!g64_pack_folder_name_ok(""));
    CHECK(!g64_pack_folder_name_ok(NULL));
    CHECK(!g64_pack_folder_name_ok("."));
    CHECK(!g64_pack_folder_name_ok(".."));
    CHECK(!g64_pack_folder_name_ok("..."));
    CHECK(!g64_pack_folder_name_ok("a "));
    CHECK(!g64_pack_folder_name_ok("../outside"));
    CHECK(!g64_pack_folder_name_ok("a/b"));
    CHECK(!g64_pack_folder_name_ok("a\\b"));
    CHECK(!g64_pack_folder_name_ok("C:x"));
    CHECK(!g64_pack_folder_name_ok("a\nb"));

    /* Owned: directly in the packs folder, by the text only. */
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs/forge-a") != NULL &&
          !strcmp(g64_pack_owned_name("/p/packs", "/p/packs/forge-a"), "forge-a"));
    CHECK(g64_pack_owned_name("C:\\p\\packs", "C:\\p\\packs/forge-a") != NULL);
    CHECK(g64_pack_owned_name("C:\\p\\packs", "C:\\p\\packs\\forge-a") != NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packsX/forge-a") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs/") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs/..") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs/../outside") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "/p/packs/a/b") == NULL);
    CHECK(g64_pack_owned_name("/p/packs", "packs/garib-island") == NULL);
    CHECK(g64_pack_owned_name("", "/forge-a") == NULL);

    /* A save of the Forge is removed, with its files. */
    pack("packs/forge-mine");
    put("packs/forge-mine/canvas.txt");
    CHECK(g64_pack_delete(packs, "forge-mine", err, sizeof err) == 0);
    CHECK(!folder("packs/forge-mine"));
    CHECK(!exists("packs/forge-mine/pack.txt"));

    /* Names that leave the folder are refused, and nothing outside goes. */
    CHECK(g64_pack_delete(packs, "..", err, sizeof err) != 0);
    CHECK(g64_pack_delete(packs, "../outside", err, sizeof err) != 0);
    CHECK(g64_pack_delete(packs, "", err, sizeof err) != 0);
    CHECK(g64_pack_delete(packs, "nothing-here", err, sizeof err) != 0);
    CHECK(exists("outside/keep.txt"));

    /* A file in the packs folder is no pack's folder. */
    put("packs/a-file");
    CHECK(g64_pack_delete(packs, "a-file", err, sizeof err) != 0);
    CHECK(exists("packs/a-file"));

    /* A pack as one archive is removed. A folder whose name ends in .zip goes by the folder's rules. */
    put("packs/forge-one.zip");
    CHECK(g64_pack_delete(packs, "forge-one.zip", err, sizeof err) == 0);
    CHECK(!exists("packs/forge-one.zip"));
    pack("packs/folder.zip");
    CHECK(g64_pack_delete(packs, "folder.zip", err, sizeof err) == 0);
    CHECK(!folder("packs/folder.zip"));

    /* A folder with a folder in it stays as it is. */
    pack("packs/deep");
    u8_mkdir(at("packs/deep/inner"));
    put("packs/deep/inner/x.txt");
    CHECK(g64_pack_delete(packs, "deep", err, sizeof err) != 0);
    CHECK(exists("packs/deep/pack.txt") && exists("packs/deep/inner/x.txt"));

#ifndef _WIN32
    /* A link to a folder outside: refused, and the folder it points to stays. */
    CHECK(symlink(at("outside"), at("packs/forge-link")) == 0);
    CHECK(g64_pack_delete(packs, "forge-link", err, sizeof err) != 0);
    CHECK(exists("outside/keep.txt"));
    /* A pack whose folder holds a link: nothing of it is removed, and the link's target stays. */
    pack("packs/forge-holds-link");
    CHECK(symlink(at("outside/keep.txt"), at("packs/forge-holds-link/models.bin")) == 0);
    CHECK(g64_pack_delete(packs, "forge-holds-link", err, sizeof err) != 0);
    CHECK(exists("packs/forge-holds-link/pack.txt"));
    CHECK(exists("outside/keep.txt"));
    /* A link named like an archive is refused, and its target stays. */
    CHECK(symlink(at("outside/keep.txt"), at("packs/link.zip")) == 0);
    CHECK(g64_pack_delete(packs, "link.zip", err, sizeof err) != 0);
    CHECK(exists("outside/keep.txt"));
    /* A packs folder that is itself a link is refused. */
    CHECK(symlink(packs, at("packs-link")) == 0);
    pack("packs/forge-via");
    CHECK(g64_pack_delete(at("packs-link"), "forge-via", err, sizeof err) != 0);
    CHECK(exists("packs/forge-via/pack.txt"));
#endif

    /* A download, named by its id, is removed. */
    pack("packs/0123456789abcdef0123456789abcdef");
    CHECK(g64_pack_delete(packs, "0123456789abcdef0123456789abcdef", err, sizeof err) == 0);
    CHECK(!folder("packs/0123456789abcdef0123456789abcdef"));
    CHECK(folder("packs") && exists("outside/keep.txt"));

    /* A new download takes the place of the older downloads of the same pack, and of nothing else. */
    {
        static const char mine[] = "format=1\nname=Flick Fight\nstart=13\nauthor=A\nversion=2\n";
        static const char older[] = "format=1\nname=Flick Fight\nstart=13\nauthor=A\nversion=1\n";
        static const char other[] = "format=1\nname=Flick Fight\nstart=13\nauthor=B\n";
        static const char none[] = "format=1\nname=Flick Fight\nstart=13\n";
        static const char level[] = "format=1\nname=Flick Fight\nlevel=13\nauthor=A\n";
        static const char named[] = "format=1\nname=Flick Fight 2\nauthor=A\n";
        const char *keep[2] = {"00000000000000000000000000000001", "00000000000000000000000000000002"};
        const unsigned char *m = (const unsigned char *)mine;
        text_pack("packs/00000000000000000000000000000001", mine);  /* the new download */
        text_pack("packs/00000000000000000000000000000002", older); /* in use */
        text_pack("packs/00000000000000000000000000000003", older);
        text_pack("packs/00000000000000000000000000000004", older);
        text_pack("packs/00000000000000000000000000000005", other);
        text_pack("packs/00000000000000000000000000000006", none);
        text_pack("packs/00000000000000000000000000000007", level);
        text_pack("packs/00000000000000000000000000000008", named);
        text_pack("packs/forge-flick-fight", older);
        text_pack("packs/flick-fight", older);
        text_pack("packs/0000000000000000000000000000000A", older);
        text_pack("packs/000000000000000000000000000000090", older);
        text_pack("packs/00000000000000000000000000000009", older);
        u8_mkdir(at("packs/00000000000000000000000000000009/inner"));
        text_pack("outside/00000000000000000000000000000003", older);
        CHECK(g64_pack_replace_downloads(packs, m, sizeof mine - 1, keep, 2) == 2);
        CHECK(!folder("packs/00000000000000000000000000000003") && !folder("packs/00000000000000000000000000000004"));
        CHECK(exists("packs/00000000000000000000000000000001/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000002/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000005/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000006/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000007/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000008/pack.txt"));
        CHECK(exists("packs/00000000000000000000000000000009/pack.txt"));
        CHECK(exists("packs/forge-flick-fight/pack.txt") && exists("packs/flick-fight/pack.txt"));
        CHECK(exists("packs/0000000000000000000000000000000A/pack.txt"));
        CHECK(exists("packs/000000000000000000000000000000090/pack.txt"));
        CHECK(exists("outside/00000000000000000000000000000003/pack.txt"));
        /* Packs without an author are the same pack by their names. */
        text_pack("packs/0000000000000000000000000000000b", none);
        CHECK(g64_pack_replace_downloads(packs, (const unsigned char *)none, sizeof none - 1, NULL, 0) == 2);
        CHECK(!folder("packs/00000000000000000000000000000006") && !folder("packs/0000000000000000000000000000000b"));
        /* Nothing goes without a name, a manifest or a packs folder. */
        CHECK(g64_pack_replace_downloads(packs, (const unsigned char *)"format=1\n", 9, NULL, 0) == 0);
        CHECK(g64_pack_replace_downloads(packs, NULL, 0, NULL, 0) == 0);
        CHECK(g64_pack_replace_downloads("", m, sizeof mine - 1, NULL, 0) == 0);
        CHECK(g64_pack_replace_downloads(at("nothing-here"), m, sizeof mine - 1, NULL, 0) == 0);
        CHECK(exists("packs/00000000000000000000000000000001/pack.txt"));
#ifndef _WIN32
        /* A download that is a link stays, and so does what it points to. */
        CHECK(symlink(at("outside/00000000000000000000000000000003"), at("packs/0000000000000000000000000000000c")) == 0);
        CHECK(g64_pack_replace_downloads(packs, m, sizeof mine - 1, keep, 2) == 0);
        CHECK(exists("outside/00000000000000000000000000000003/pack.txt"));
#endif
    }

    printf("packdir: %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
