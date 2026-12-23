/* g64pack: makes and checks level packs (docs/discovery/level-pack.md). A pack is a folder with pack.txt, level.lev
 * and, if wanted, script.lua and models.bin. A pack of a script alone has pack.txt with no level and script.lua. The level file comes from Glovebox, the level editor: either the .lev
 * file that its ".lev" button saves, or a ROM that it built, from which this tool takes one level's file. models.bin
 * comes from Glovebox too (docs/discovery/model-banks.md).
 *
 *   g64pack make DIR --name NAME --level N (--lev FILE | --rom ROM) [--script FILE] [--models FILE]
 *   g64pack make DIR --name NAME --script FILE
 *   g64pack check DIR [--rom ROM]
 *   g64pack zip DIR FILE.zip
 *   g64pack levels
 *
 * Every file the tool reads is untrusted: sizes and offsets are checked before use. The pack it writes is read
 * back with the game's own pack reader (src/client/pack.c): a pack this tool accepts is one the game accepts.
 * The tool doesn't link the game: the retail bank numbers, the ROM's bank ranges and each level's object banks
 * come from the tables of src/client/bankranges.h. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0777)
#endif

#include "../src/client/bankranges.h"
#include "../src/client/levcheck.h"
#include "../src/client/pack.h"
#include "../src/client/packzip.h"
#include "../src/client/packrom.h"
#include "../src/client/rombanks.h"

/* The largest ROM the tool reads. The game's is 8 MB, and one that Glovebox built can be larger. */
#define ROM_MAX (64u << 20)

/* Lua's parser (tools/g64pack_lua.c): NULL when the script's text compiles as the game loads it, or Lua's message. */
const char *g64pack_compile(const char *text, size_t size, char *msg, size_t msgSize);

static int fail(const char *what, const char *detail) {
    /* What the tool printed comes first, also when both go to one pipe. */
    fflush(stdout);
    fprintf(stderr, "g64pack: %s%s%s\n", what, detail ? ": " : "", detail ? detail : "");
    return 1;
}

/* Reads a whole file of 1 to max bytes. The caller frees it. NULL when it can't be read or has another size. */
static unsigned char *read_file(const char *path, size_t max, size_t *size) {
    FILE *f = fopen(path, "rb");
    unsigned char *d;
    size_t n;
    if (f == NULL) {
        return NULL;
    }
    d = malloc(max + 1);
    if (d == NULL) {
        fclose(f);
        return NULL;
    }
    n = fread(d, 1, max + 1, f);
    fclose(f);
    if (n == 0 || n > max) {
        free(d);
        return NULL;
    }
    *size = n;
    return d;
}

static int write_file(const char *dir, const char *name, const unsigned char *d, size_t n) {
    char path[1024];
    FILE *f;
    int ok;
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) {
        return -1;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok ? 0 : -1;
}

static int file_exists(const char *dir, const char *name) {
    char path[1024];
    FILE *f;
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) {
        return 1;
    }
    f = fopen(path, "rb");
    if (f != NULL) {
        fclose(f);
    }
    return f != NULL;
}

static void print_models(const g64_pack *p) {
    const G64Models *m = &p->modelsInfo;
    int i;
    if (p->models == NULL) {
        printf("models: none\n");
        return;
    }
    printf("models: %lu bytes\n", (unsigned long)p->modelsSize);
    if (m->texSize) {
        printf("models' texture bank: %u bytes, textures: %u\n", m->texSize, m->numTextures);
        printf("models' object bank: %u bytes, entries: %u, objects: %u\n", m->objSize, m->numEntries, m->numObjects);
    } else {
        printf("models' own banks: none\n");
    }
    printf("retail texture banks:");
    for (i = 0; i < m->numTex; i++) {
        printf(" %u", m->tex[i]);
    }
    printf("%s\n", m->numTex ? "" : " none");
    printf("retail object banks:");
    for (i = 0; i < m->numObj; i++) {
        printf(" %u", m->obj[i]);
    }
    printf("%s\n", m->numObj ? "" : " none");
    if (m->flags & 1) {
        printf("retail textures: searched before the level's own\n");
    }
}

static void print_pack(const char *dir, const g64_pack *p) {
    int i;
    printf("pack: %s\n", dir);
    printf("name: %s\n", p->name);
    /* The lines that a pack.txt may leave out show only for a pack that has them. */
    if (p->author[0]) {
        printf("author: %s\n", p->author);
    }
    if (p->version[0]) {
        printf("version: %s\n", p->version);
    }
    if (p->description[0]) {
        printf("description: %s\n", p->description);
    }
    if (p->local) {
        printf("type: local, the pack stays on this machine\n");
    }
    if (p->api) {
        printf("script API: %d\n", p->api);
    }
    if (p->lev == NULL) {
        printf("level: none, a script for the game's own levels\n");
    } else {
        printf("level: %d (%s)\n", p->level, g64_level_name(p->level));
        printf("level file: %lu bytes\n", (unsigned long)p->levSize);
    }
    if (p->lev != NULL) {
        /* The structure check doesn't stop a pack yet: it has been compared with the game's parser on the game's
           own levels only. It tells the pack's maker what the game may read wrongly. */
        size_t at = 0;
        const char *why = g64_lev_check(p->lev, p->levSize, NULL, NULL, &at);
        if (why) {
            printf("level file's structure: WARNING, at byte %lu: %s\n", (unsigned long)at, why);
        } else {
            printf("level file's structure: as the game reads it\n");
        }
    }
    if (p->script != NULL) {
        printf("script: %lu bytes\n", (unsigned long)p->scriptSize);
    } else {
        printf("script: none\n");
    }
    print_models(p);
    printf("id: ");
    for (i = 0; i < G64_PACK_ID; i++) {
        printf("%02x", p->id[i]);
    }
    printf("\n");
}

/* The rule for the level file's object ids, as the online host runs it before it offers its pack (host_offer_pack in
 * src/client/netplay.c): every object the level names is in a bank the level will have. A level file whose structure
 * has a warning can't be read for its ids. */
static int check_objects(const g64_pack *p, const unsigned char *rom, size_t romSize) {
    size_t at = 0;
    int rule = 0;
    const char *why;
    if (g64_pack_check_strict(p, NULL) != NULL) {
        printf("the level's objects: not checked, the level file's structure has a warning\n");
        return 0;
    }
    why = g64_pack_check_ids_rom(p, rom, romSize, &rule, &at);
    if (why && !rule)
        return fail("the level's objects couldn't be checked", why);
    if (why && rule == 2) {
        printf("the models: object bank %lu: %s\n", (unsigned long)at, why);
        return fail("the models name a retail object bank that the game wouldn't load", NULL);
    }
    if (why) {
        printf("the level's objects: at byte %lu: %s\n", (unsigned long)at, why);
        return fail("the level names an object that the game wouldn't find", NULL);
    }
    printf("the level's objects: all in the level's banks, and the retail object banks have their sprites' "
           "textures\n");
    return 0;
}

/* Reads a pack as the game reads the player's own folder, and prints it. With a ROM, the pack is also held to the
 * rules that need the player's ROM: its level isn't one of the ROM's, its models hold none of the ROM's ids or
 * data, and every object its level names is in a bank the level will have. */
static int check(const char *dir, const char *romPath) {
    g64_pack p;
    g64_pack_banks banks;
    G64RomBanks *index = NULL;
    unsigned char *rom = NULL;
    size_t romSize = 0;
    char err[200];
    int r = 0;
    banks.exists = g64_bank_exists;
    banks.user = NULL;
    banks.rom = NULL;
    if (romPath != NULL) {
        G64RomImage img;
        G64RomBanksStats st;
        rom = read_file(romPath, ROM_MAX, &romSize);
        if (rom == NULL) {
            return fail("can't read the ROM", romPath);
        }
        img.rom = rom;
        img.size = romSize;
        index = g64_rombanks_build(rom, romSize, g64_bank_rom_range, &img);
        if (index == NULL) {
            free(rom);
            return fail("no memory for the index of the ROM's banks", NULL);
        }
        g64_rombanks_stats(index, &st);
        /* The same rule as the online program's (rom_index in src/client/netplay.c). */
        if (!g64_rombanks_complete(&st)) {
            g64_rombanks_free(index);
            free(rom);
            return fail("the ROM's banks couldn't all be read: its code doesn't say where they are, or a bank is "
                        "damaged",
                        romPath);
        }
        banks.rom = index;
    }
    if (g64_pack_load(dir, &banks, &p, err, sizeof err) != 0) {
        r = fail("the pack doesn't load", err);
    } else {
        int level = -1, objects = 0;
        print_pack(dir, &p);
        if (rom != NULL && p.lev != NULL) {
            level = g64_pack_rom_level(&p, rom, romSize);
            if (level >= 0) {
                printf("the ROM's rules: the level file is level %d of the ROM\n", level);
            } else {
                printf("the ROM's rules: passed\n");
            }
            objects = check_objects(&p, rom, romSize);
            r |= objects;
            /* A level file made from one of the ROM's levels, as the Forge saves one, is not sent either. */
            if (level < 0)
                level = g64_pack_rom_derived(&p, rom, romSize);
        }
        /* A pack whose level file fails the check for its structure isn't played at all (below). A host sends a
           pack to players who lack it only when it passes the check for packs from other players
           and the ROM's rules (g64_pack_may_send). Without a ROM the tool can't say the second: a host does not
           send a level file that is a copy of one of the ROM's levels, or models that fail the ROM's rules. With a
           ROM, a pack whose models fail those rules didn't load. A host whose pack fails the rule for the level's
           object ids, or the rule for the retail object banks' sprites, stops its session before the offer. */
        if (p.local) {
            printf("from the host: not sent, the pack stays on this machine (type=local)\n");
        } else if (p.lev == NULL) {
            printf("from the host: players can download this pack when they join\n");
        } else if (g64_pack_check_strict(&p, NULL) != NULL) {
            printf("from the host: not sent, the level file's structure has a warning\n");
        } else if (level >= 0) {
            printf("from the host: not sent, the level file is one of the ROM's; every player needs the folder\n");
        } else if (objects != 0) {
            printf("from the host: not sent, the host stops its session; the level's objects or the models' retail "
                   "banks didn't pass the check above\n");
        } else if (rom == NULL) {
            printf("from the host: players can download this pack when they join, if it also passes the ROM's "
                   "rules (check %s --rom ROM)\n",
                   dir);
        } else {
            printf("from the host: players can download this pack when they join\n");
        }
        if (level >= 0) {
            r = fail("the pack holds game data: its level file is one of the ROM's", NULL);
        }
        /* The game compiles the script when a level starts; a script that doesn't compile never runs. */
        if (p.script != NULL) {
            char msg[300];
            if (g64pack_compile((const char *)p.script, p.scriptSize, msg, sizeof msg) != NULL) {
                r = fail("the script doesn't compile", msg);
            }
        }
        /* The online program doesn't start with such a pack (netplay_set_pack). */
        if (p.lev != NULL && g64_pack_check_strict(&p, NULL) != NULL) {
            r = fail("the pack's level file doesn't pass the check", g64_pack_check_strict(&p, NULL));
        }
        g64_pack_free(&p);
    }
    g64_rombanks_free(index);
    free(rom);
    return r;
}

/* Adds the line "KEY=VALUE" to a manifest of *used bytes, and reads the whole manifest as the game does. Returns 0, or
 * -1 when the line doesn't fit or the game's reader refuses the manifest with it. key may hold lines that come
 * before its own. */
static int manifest_add(char *manifest, size_t size, size_t *used, const char *key, const char *value) {
    g64_pack parsed;
    size_t k = strlen(key), v = strlen(value);
    if (*used + k + v + 1 > size) {
        return -1;
    }
    /* A line feed in a value would start a line of its own, which the reader could take for another key. */
    if (memchr(value, '\n', v) != NULL) {
        return -1;
    }
    memcpy(manifest + *used, key, k);
    memcpy(manifest + *used + k, value, v);
    manifest[*used + k + v] = '\n';
    if (g64_pack_parse_manifest((const uint8_t *)manifest, *used + k + v + 1, &parsed) != 0) {
        return -1;
    }
    *used += k + v + 1;
    return 0;
}

static int make(int argc, char **argv) {
    const char *dir = NULL, *name = NULL, *levPath = NULL, *romPath = NULL, *scriptPath = NULL, *modelsPath = NULL;
    const char *author = NULL, *version = NULL, *description = NULL, *type = NULL, *api = NULL;
    const char *why = NULL;
    unsigned char *lev = NULL, *script = NULL, *rom = NULL, *models = NULL;
    size_t levSize = 0, scriptSize = 0, romSize = 0, modelsSize = 0, at = 0;
    char manifest[G64_PACK_MANIFEST_MAX];
    g64_pack parsed;
    int level = -1, i, n, r = 1, scriptOnly;
    size_t used = 0;
    for (i = 0; i < argc; i++) {
        const char *a = argv[i], **to = NULL;
        if (strcmp(a, "--name") == 0) {
            to = &name;
        } else if (strcmp(a, "--lev") == 0) {
            to = &levPath;
        } else if (strcmp(a, "--rom") == 0) {
            to = &romPath;
        } else if (strcmp(a, "--script") == 0) {
            to = &scriptPath;
        } else if (strcmp(a, "--models") == 0) {
            to = &modelsPath;
        } else if (strcmp(a, "--author") == 0) {
            to = &author;
        } else if (strcmp(a, "--version") == 0) {
            to = &version;
        } else if (strcmp(a, "--description") == 0) {
            to = &description;
        } else if (strcmp(a, "--type") == 0) {
            to = &type;
        } else if (strcmp(a, "--api") == 0) {
            to = &api;
        } else if (strcmp(a, "--level") == 0) {
            char *end = NULL;
            long v;
            if (i + 1 >= argc) {
                return fail("--level needs a number", NULL);
            }
            v = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != 0 || v < 0 || v >= G64_PACK_LEVELS) {
                return fail("--level takes a number from 0 to 47; 'g64pack levels' lists them", argv[i]);
            }
            level = (int)v;
            continue;
        } else if (a[0] == '-' || dir != NULL) {
            return fail("unknown argument", a);
        } else {
            dir = a;
            continue;
        }
        if (i + 1 >= argc) {
            return fail("this option needs a value", a);
        }
        *to = argv[++i];
    }
    /* A pack of a script alone: no level, no level file and no models. */
    scriptOnly = level < 0 && levPath == NULL && romPath == NULL && modelsPath == NULL && scriptPath != NULL;
    if (dir == NULL || name == NULL || (!scriptOnly && (level < 0 || (levPath == NULL) == (romPath == NULL)))) {
        return fail("usage: g64pack make DIR --name NAME --level N (--lev FILE | --rom ROM) [--script FILE] "
                    "[--models FILE] [--author TEXT] [--version TEXT] [--description TEXT] [--type shared|local] "
                    "[--api N], or g64pack make DIR --name NAME --script FILE with the same last five",
                    NULL);
    }
    /* The manifest goes through the game's own reader, which holds the rules for each value. It is read again after
       each line, so the tool can name the value that the reader refuses. A pack made without the last five options
       has the same pack.txt, and the same id, as before they came. */
    if (manifest_add(manifest, sizeof manifest, &used, "format=1\nname=", name) != 0) {
        return fail("a pack's name has 1 to 32 characters of plain ASCII", name);
    }
    if (!scriptOnly) {
        char number[16];
        snprintf(number, sizeof number, "%d", level);
        if (manifest_add(manifest, sizeof manifest, &used, "level=", number) != 0) {
            return fail("--level takes a number from 0 to 47; 'g64pack levels' lists them", number);
        }
    }
    if (author != NULL && manifest_add(manifest, sizeof manifest, &used, "author=", author) != 0) {
        return fail("--author takes 1 to 32 characters of plain ASCII", author);
    }
    if (version != NULL && manifest_add(manifest, sizeof manifest, &used, "version=", version) != 0) {
        return fail("--version takes 1 to 16 of the digits, the letters, '.', '+' and '-'", version);
    }
    if (description != NULL && manifest_add(manifest, sizeof manifest, &used, "description=", description) != 0) {
        return fail("--description takes 1 to 120 characters of plain ASCII", description);
    }
    if (type != NULL && manifest_add(manifest, sizeof manifest, &used, "type=", type) != 0) {
        return fail("--type takes shared or local", type);
    }
    if (api != NULL && manifest_add(manifest, sizeof manifest, &used, "api=", api) != 0) {
        return fail("--api takes the version of the scripts' calls, which is 1 in this game", api);
    }
    n = (int)used;
    if (g64_pack_parse_manifest((const uint8_t *)manifest, used, &parsed) != 0) {
        return fail("the pack's values don't make a pack.txt", NULL);
    }
    if (scriptOnly) {
        /* No level file. */
    } else if (levPath != NULL) {
        lev = read_file(levPath, G64_PACK_LEVEL_MAX, &levSize);
        if (lev == NULL) {
            return fail("can't read the level file, or it is empty or larger than 1 MB", levPath);
        }
    } else {
        /* The header's checksums of the retail Glover (USA). A ROM that Glovebox built has others: its checksums
           are made again. The retail ROM's levels are game data, which a pack must not hold. */
        static const unsigned char retailCrc[8] = {0x8e, 0x6e, 0x01, 0xff, 0xcc, 0xb4, 0xf9, 0x48};
        rom = read_file(romPath, ROM_MAX, &romSize);
        if (rom == NULL) {
            return fail("can't read the ROM", romPath);
        }
        if (romSize >= 0x18 && memcmp(rom + 0x10, retailCrc, sizeof retailCrc) == 0) {
            free(rom);
            return fail("the pack holds game data: its level file is one of the ROM's", romPath);
        }
        why = g64_pack_level_from_rom(rom, romSize, level, &at, &levSize);
        if (why == NULL) {
            lev = malloc(levSize);
            if (lev != NULL) {
                memcpy(lev, rom + at, levSize);
            } else {
                why = "no memory";
            }
        }
        free(rom);
        if (why != NULL) {
            return fail(why, romPath);
        }
    }
    if (!scriptOnly && g64_pack_check_level(lev, levSize) != 0) {
        fail("this isn't a level file: it doesn't start with its own size", levPath ? levPath : romPath);
        goto done;
    }
    if (scriptPath != NULL) {
        script = read_file(scriptPath, G64_PACK_SCRIPT_MAX, &scriptSize);
        if (script == NULL || g64_pack_check_script(script, scriptSize) != 0) {
            fail("the script must be Lua source text of at most 256 KB, with no zero byte", scriptPath);
            goto done;
        }
        {
            char msg[300];
            if (g64pack_compile((const char *)script, scriptSize, msg, sizeof msg) != NULL) {
                fail("the script doesn't compile", msg);
                goto done;
            }
        }
    }
    if (modelsPath != NULL) {
        /* The models are checked as the game checks them, before anything is written. */
        g64_pack_banks banks;
        char msg[200];
        banks.exists = g64_bank_exists;
        banks.user = NULL;
        banks.rom = NULL;
        models = read_file(modelsPath, G64_PACK_MODELS_MAX, &modelsSize);
        if (models == NULL) {
            fail("can't read the models, or the file is empty or larger than 4 MiB plus its header", modelsPath);
            goto done;
        }
        why = g64_pack_check_models(models, modelsSize, &banks, NULL, &at);
        if (why != NULL) {
            snprintf(msg, sizeof msg, "the models didn't pass the check: %s (at byte %lu)", why, (unsigned long)at);
            fail(msg, modelsPath);
            goto done;
        }
    }
    if (make_dir(dir) != 0 && errno != EEXIST) {
        fail("can't make the folder", dir);
        goto done;
    }
    /* A script.lua that's already in the folder would become part of the pack without being asked for. */
    if (scriptPath == NULL && file_exists(dir, "script.lua")) {
        fail("the folder already holds a script.lua: remove it, or name a script with --script", dir);
        goto done;
    }
    /* And a level.lev for a pack of a script alone. */
    if (scriptOnly && file_exists(dir, "level.lev")) {
        fail("the folder already holds a level.lev: remove it, or name the level with --level", dir);
        goto done;
    }
    /* The same for models.bin. */
    if (modelsPath == NULL && file_exists(dir, "models.bin")) {
        fail("the folder already holds a models.bin: remove it, or name the models with --models", dir);
        goto done;
    }
    if (write_file(dir, "pack.txt", (const unsigned char *)manifest, (size_t)n) != 0 ||
        (lev != NULL && write_file(dir, "level.lev", lev, levSize) != 0) ||
        (script != NULL && write_file(dir, "script.lua", script, scriptSize) != 0) ||
        (models != NULL && write_file(dir, "models.bin", models, modelsSize) != 0)) {
        fail("can't write the pack's files", dir);
        goto done;
    }
    r = check(dir, NULL);
done:
    free(lev);
    free(script);
    free(models);
    return r;
}

/* g64pack zip DIR FILE: the pack in folder DIR as one file, a ZIP archive (packzip.h), then read back. */
static int zip(const char *dir, const char *path) {
    g64_pack p;
    g64_pack_zip_files files;
    uint8_t *about, *z;
    size_t aboutSize = 0, size = 0;
    char err[256];
    FILE *f;
    int r;
    if (!g64_pack_is_zip(path))
        return fail("the archive's name must end with .zip", path);
    g64_pack_banks banks;
    banks.exists = g64_bank_exists;
    banks.user = NULL;
    banks.rom = NULL;
    if (g64_pack_load(dir, &banks, &p, err, sizeof err) != 0)
        return fail(err, dir);
    about = g64_pack_file(dir, "about.txt", G64_PACK_ABOUT_MAX, &aboutSize);
    memset(&files, 0, sizeof files);
    files.manifest = p.manifest;
    files.manifestSize = p.manifestSize;
    files.lev = p.lev;
    files.levSize = p.levSize;
    files.script = p.script;
    files.scriptSize = p.scriptSize;
    files.models = p.models;
    files.modelsSize = p.modelsSize;
    files.about = about;
    files.aboutSize = aboutSize;
    z = g64_pack_zip_write(&files, &size);
    g64_pack_free(&p);
    free(about);
    if (!z)
        return fail("the pack is too large for an archive", dir);
    f = fopen(path, "wb");
    r = !f || fwrite(z, 1, size, f) != size;
    if (f && fclose(f) != 0)
        r = 1;
    free(z);
    if (r)
        return fail("can't write the archive", path);
    return check(path, NULL);
}

int main(int argc, char **argv) {
    int i;
    if (argc == 4 && strcmp(argv[1], "zip") == 0) {
        return zip(argv[2], argv[3]);
    }
    if (argc >= 3 && strcmp(argv[1], "make") == 0) {
        return make(argc - 2, argv + 2);
    }
    if (argc >= 3 && strcmp(argv[1], "check") == 0) {
        /* The folder and --rom ROM, in either order. */
        const char *dir = NULL, *romPath = NULL;
        int bad = 0;
        for (i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--rom") == 0 && i + 1 < argc && romPath == NULL)
                romPath = argv[++i];
            else if (strcmp(argv[i], "--rom") == 0)
                return fail("this option needs a value", argv[i]);
            else if (argv[i][0] != '-' && dir == NULL)
                dir = argv[i];
            else
                bad = 1;
        }
        if (dir != NULL && !bad) {
            return check(dir, romPath);
        }
    }
    if (argc == 2 && strcmp(argv[1], "levels") == 0) {
        for (i = 0; i < G64_PACK_LEVELS; i++) {
            printf("%2d  %s\n", i, g64_level_name(i));
        }
        return 0;
    }
    /* Asked for, the usage is an answer: it goes to the standard output, and the tool ends with 0. */
    int asked = argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0 ||
                              strcmp(argv[1], "help") == 0);
    fprintf(asked ? stdout : stderr, "g64pack makes and checks level packs for g64coopdx.\n\n"
                    "  g64pack make DIR --name NAME --level N (--lev FILE | --rom ROM) [--script FILE] [--models FILE]\n"
                    "      writes a pack into the folder DIR. The level comes from a .lev file that Glovebox saved,\n"
                    "      or from level N of a ROM that Glovebox built. The models come from a models.bin that\n"
                    "      Glovebox wrote.\n"
                    "  g64pack make DIR --name NAME --script FILE\n"
                    "      writes a pack of a script alone, which plays in the game's own levels.\n"
                    "  Both forms of make also take [--author TEXT] [--version TEXT] [--description TEXT]\n"
                    "  [--type shared|local] [--api N]\n"
                    "      which write the pack's author, its own version, what it is, whether a host may send it\n"
                    "      (shared, the default) or it stays on this machine (local), and the version of the\n"
                    "      scripts' calls it was made for (1).\n"
                    "  g64pack check DIR [--rom ROM]\n"
                    "      reads a pack as the game does, and prints its name, level, models and id. With your ROM,\n"
                    "      it also checks that the pack holds none of the ROM's levels, models or pictures.\n"
                    "  g64pack zip DIR FILE.zip\n"
                    "      writes the pack in the folder DIR as one file. The game reads it as it reads the folder.\n"
                    "  g64pack levels\n"
                    "      lists the game's levels and their numbers.\n");
    return asked ? 0 : 2;
}
