/* The level packs the player owns, and their removal (packdir.h). */
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
/* lstat and S_ISLNK. */
#define _DEFAULT_SOURCE
#endif

#include "packdir.h"

#include <stdio.h>
#include <string.h>

#include "../../weemitt/src/port/u8file.h"

#ifdef _WIN32
#ifndef _WINDOWS_
__declspec(dllimport) unsigned long __stdcall GetFileAttributesW(const wchar_t *path);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *path);
#endif
#endif

/* What a path names, without following a link. */
enum { KIND_NONE, KIND_FILE, KIND_FOLDER, KIND_OTHER };

static int kind_of(const char *path) {
#ifdef _WIN32
    /* 0xFFFFFFFF is INVALID_FILE_ATTRIBUTES, 0x10 FILE_ATTRIBUTE_DIRECTORY, 0x400 FILE_ATTRIBUTE_REPARSE_POINT: a
       symbolic link or a junction. A device's name gives other attributes; it isn't a file of the pack. */
    wchar_t w[U8_WIDE_MAX];
    unsigned long a = u8_wide(path, w, U8_WIDE_MAX) ? GetFileAttributesW(w) : GetFileAttributesA(path);
    if (a == 0xFFFFFFFFul)
        return KIND_NONE;
    if (a & 0x400ul)
        return KIND_OTHER;
    if (a & 0x10ul)
        return KIND_FOLDER;
    if (a & 0x40ul) /* FILE_ATTRIBUTE_DEVICE */
        return KIND_OTHER;
    return KIND_FILE;
#else
    struct stat st;
    if (lstat(path, &st) != 0)
        return KIND_NONE;
    if (S_ISLNK(st.st_mode))
        return KIND_OTHER;
    if (S_ISDIR(st.st_mode))
        return KIND_FOLDER;
    if (S_ISREG(st.st_mode))
        return KIND_FILE;
    return KIND_OTHER;
#endif
}

int g64_pack_folder_name_ok(const char *name) {
    size_t i;
    if (!name || !name[0] || !strcmp(name, ".") || !strcmp(name, ".."))
        return 0;
    for (i = 0; name[i]; i++)
        if (name[i] == '/' || name[i] == '\\' || name[i] == ':' || (unsigned char)name[i] < 0x20)
            return 0;
    /* Windows drops dots and spaces at a name's end: "..." or ". " would name the folder above. */
    if (name[i - 1] == '.' || name[i - 1] == ' ')
        return 0;
    return i < 256;
}

const char *g64_pack_owned_name(const char *packs, const char *dir) {
    size_t n;
    if (!packs || !dir || !packs[0])
        return NULL;
    n = strlen(packs);
    if (strncmp(dir, packs, n) != 0 || (dir[n] != '/' && dir[n] != '\\'))
        return NULL;
    return g64_pack_folder_name_ok(dir + n + 1) ? dir + n + 1 : NULL;
}

#define PATH_MAX_U8 1100

int g64_pack_delete(const char *packs, const char *name, char *err, size_t errSize) {
    char dir[PATH_MAX_U8], path[PATH_MAX_U8];
    u8_dir d;
    const char *e;
    size_t n;
    int pass;
    if (!packs || !packs[0] || !g64_pack_folder_name_ok(name)) {
        snprintf(err, errSize, "the pack's folder isn't one of the packs folder's");
        return -1;
    }
    if (snprintf(dir, sizeof dir, "%s/%s", packs, name) >= (int)sizeof dir) {
        snprintf(err, errSize, "the pack's path is too long");
        return -1;
    }
    if (kind_of(packs) != KIND_FOLDER) {
        snprintf(err, errSize, "the packs folder isn't a folder");
        return -1;
    }
    /* A pack as one archive: the file itself, when it isn't a link. */
    n = strlen(name);
    if (n > 4 && name[n - 4] == '.' && (name[n - 3] | 32) == 'z' && (name[n - 2] | 32) == 'i' &&
        (name[n - 1] | 32) == 'p' && kind_of(dir) == KIND_FILE) {
        if (u8_remove(dir) != 0) {
            snprintf(err, errSize, "the pack's file couldn't be removed");
            return -1;
        }
        return 0;
    }
    if (kind_of(dir) != KIND_FOLDER) {
        snprintf(err, errSize, "the pack's folder isn't a folder");
        return -1;
    }
    /* The first pass only looks: a folder with anything but files in it is left as it is. The second removes. */
    for (pass = 0; pass < 2; pass++) {
        if (u8_opendir(&d, dir) != 0) {
            snprintf(err, errSize, "the pack's folder couldn't be read");
            return -1;
        }
        while ((e = u8_readdir(&d)) != NULL) {
            if (!strcmp(e, ".") || !strcmp(e, ".."))
                continue;
            if (!g64_pack_folder_name_ok(e) ||
                snprintf(path, sizeof path, "%s/%s", dir, e) >= (int)sizeof path || kind_of(path) != KIND_FILE) {
                u8_closedir(&d);
                snprintf(err, errSize, "the pack's folder holds more than files");
                return -1;
            }
            if (pass == 1 && u8_remove(path) != 0) {
                u8_closedir(&d);
                snprintf(err, errSize, "a file of the pack couldn't be removed");
                return -1;
            }
        }
        u8_closedir(&d);
    }
    if (u8_rmdir(dir) != 0) {
        snprintf(err, errSize, "the pack's folder couldn't be removed");
        return -1;
    }
    return 0;
}

/* 1 when name is a download's folder name: 32 digits of 0 to 9 and a to f. */
static int download_name(const char *name) {
    size_t i;
    for (i = 0; name[i]; i++)
        if (!((name[i] >= '0' && name[i] <= '9') || (name[i] >= 'a' && name[i] <= 'f')))
            return 0;
    return i == 32;
}

/* The value of the line "key=..." in a pack.txt of n bytes, and its length in len. NULL when no line has the key. */
static const char *manifest_value(const unsigned char *d, size_t n, const char *key, size_t *len) {
    size_t at = 0, k = strlen(key);
    while (at < n) {
        size_t end = at;
        while (end < n && d[end] != '\n')
            end++;
        if (end - at > k && memcmp(d + at, key, k) == 0 && d[at + k] == '=') {
            *len = end - at - k - 1;
            return (const char *)d + at + k + 1;
        }
        at = end + 1;
    }
    *len = 0;
    return NULL;
}

/* 1 when the two pack.txt files have the same value for the key, or both have none. */
static int same_value(const unsigned char *a, size_t an, const unsigned char *b, size_t bn, const char *key) {
    size_t al, bl;
    const char *av = manifest_value(a, an, key, &al), *bv = manifest_value(b, bn, key, &bl);
    if (!av || !bv)
        return !av && !bv;
    return al == bl && memcmp(av, bv, al) == 0;
}

#define REPLACE_MAX 64
#define REPLACE_MANIFEST_MAX 1024

int g64_pack_replace_downloads(const char *packs, const unsigned char *manifest, size_t manifestSize,
                               const char *const *keep, int keepCount) {
    static char old[REPLACE_MAX][33];
    char path[1100], err[120];
    size_t len;
    u8_dir d;
    const char *e;
    int n = 0, i, removed = 0;
    if (!packs || !packs[0] || !manifest || !manifest_value(manifest, manifestSize, "name", &len) ||
        kind_of(packs) != KIND_FOLDER || u8_opendir(&d, packs) != 0)
        return 0;
    /* The folders are listed first and removed after the folder is closed. */
    while (n < REPLACE_MAX && (e = u8_readdir(&d)) != NULL) {
        unsigned char text[REPLACE_MANIFEST_MAX + 1];
        size_t got;
        FILE *f;
        int kept = 0;
        if (!download_name(e))
            continue;
        for (i = 0; i < keepCount && !kept; i++)
            kept = keep[i] && !strcmp(keep[i], e);
        if (kept || snprintf(path, sizeof path, "%s/%s", packs, e) >= (int)sizeof path || kind_of(path) != KIND_FOLDER ||
            snprintf(path, sizeof path, "%s/%s/pack.txt", packs, e) >= (int)sizeof path || kind_of(path) != KIND_FILE)
            continue;
        f = u8_fopen(path, "rb");
        if (!f)
            continue;
        got = fread(text, 1, sizeof text, f);
        fclose(f);
        /* A pack.txt longer than a pack's may be is no pack's. */
        if (got == 0 || got > REPLACE_MANIFEST_MAX)
            continue;
        if (same_value(text, got, manifest, manifestSize, "name") &&
            same_value(text, got, manifest, manifestSize, "author") &&
            same_value(text, got, manifest, manifestSize, "level"))
            memcpy(old[n++], e, 33);
    }
    u8_closedir(&d);
    for (i = 0; i < n; i++)
        removed += g64_pack_delete(packs, old[i], err, sizeof err) == 0;
    return removed;
}
