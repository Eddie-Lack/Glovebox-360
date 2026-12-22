/* The updater's files (upcore.h): the unpack into the staging folder, its root, the removal of a folder, and the
 * install into the program's folder with its undo. Paths are UTF-8 (u8file.h). */
#ifdef _WIN32
#include <windows.h>
#endif
#include "upcore.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../../weemitt/src/port/u8file.h"

#define MARKER "g64-build.txt"
#define JOURNAL "g64-update-old.txt"

int up_install_fail_at = -1;

/* ---- Small helpers ---- */

static int is_folder(const char *path) {
    u8_dir d;
#ifndef _WIN32
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISDIR(st.st_mode))
        return 0;
#endif
    if (u8_opendir(&d, path) != 0)
        return 0;
    u8_closedir(&d);
    return 1;
}

static int is_file(const char *path) {
#ifdef _WIN32
    wchar_t w[U8_WIDE_MAX];
    DWORD a;
    if (!u8_wide(path, w, U8_WIDE_MAX))
        return 0;
    a = GetFileAttributesW(w);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return lstat(path, &st) == 0 && (S_ISREG(st.st_mode) || S_ISLNK(st.st_mode));
#endif
}

/* path's parent folders below base (which exists), made when they're missing. made, when not NULL, collects the
   folders made here (up to max), deepest last. Returns 0, or -1. */
static int make_parents(const char *base, const char *rel, char (*made)[UP_DIR_MAX], int *madeCount, int max) {
    char path[UP_DIR_MAX];
    size_t baseLen = strlen(base), k;
    if (baseLen + strlen(rel) + 8 >= sizeof path)
        return -1;
    memcpy(path, base, baseLen);
    for (k = 0; rel[k]; k++) {
        if (rel[k] == '/') {
            path[baseLen + k] = 0;
            if (!is_folder(path)) {
                if (u8_mkdir(path) != 0)
                    return -1;
                if (made) {
                    if (*madeCount >= max)
                        return -1;
                    strcpy(made[(*madeCount)++], path);
                }
            }
        }
        path[baseLen + k] = rel[k];
    }
    return 0;
}

static int copy_file(const char *from, const char *to) {
    FILE *a = u8_fopen(from, "rb"), *b;
    char buf[65536];
    size_t n;
    int ok = 1;
    if (!a)
        return -1;
    b = u8_fopen(to, "wb");
    if (!b) {
        fclose(a);
        return -1;
    }
    while ((n = fread(buf, 1, sizeof buf, a)) > 0)
        if (fwrite(buf, 1, n, b) != n) {
            ok = 0;
            break;
        }
    if (ferror(a))
        ok = 0;
    fclose(a);
    if (fclose(b) != 0)
        ok = 0;
#ifndef _WIN32
    {
        struct stat st;
        if (ok && (stat(from, &st) != 0 || chmod(to, st.st_mode & 0777) != 0))
            ok = 0;
    }
#endif
    if (!ok)
        u8_remove(to);
    return ok ? 0 : -1;
}

/* ---- The unpack ---- */

typedef struct FileSource {
    FILE *f;
} FileSource;

static int file_read(void *ctx, unsigned long long at, uint8_t *buf, size_t len) {
    FileSource *s = ctx;
#ifdef _WIN32
    if (_fseeki64(s->f, (long long)at, SEEK_SET) != 0)
#else
    if (fseeko(s->f, (off_t)at, SEEK_SET) != 0)
#endif
        return -1;
    return fread(buf, 1, len, s->f) == len ? 0 : -1;
}

typedef struct Unpack {
    const char *dir;
    FILE *out;
    char path[UP_DIR_MAX];
    int executable;
    unsigned long long written;
} Unpack;

static int unpack_begin(void *ctx, const char *path, int folder, int executable) {
    Unpack *u = ctx;
    size_t n = strlen(u->dir);
    if (!up_path_ok(path) || n + strlen(path) + 2 >= sizeof u->path)
        return -1;
    snprintf(u->path, sizeof u->path, "%s%s", u->dir, path);
    if (make_parents(u->dir, path, NULL, NULL, 0) != 0)
        return -1;
    u->written = 0;
    u->executable = executable;
    if (folder) {
        size_t m = strlen(u->path);
        if (m && u->path[m - 1] == '/')
            u->path[m - 1] = 0;
        return is_folder(u->path) || u8_mkdir(u->path) == 0 ? 0 : -1;
    }
    /* The staging folder starts empty, and the readers refuse two entries of one name: a file that is already
       there is one the archive shouldn't make. */
    if (is_file(u->path) || is_folder(u->path))
        return -1;
    u->out = u8_fopen(u->path, "wb");
    return u->out ? 0 : -1;
}

static int unpack_data(void *ctx, const uint8_t *data, size_t len) {
    Unpack *u = ctx;
    if (!u->out)
        return -1;
    u->written += len;
    return fwrite(data, 1, len, u->out) == len ? 0 : -1;
}

static int unpack_end(void *ctx) {
    Unpack *u = ctx;
    int r = 0;
    if (u->out) {
        r = fclose(u->out) == 0 ? 0 : -1;
        u->out = NULL;
#ifndef _WIN32
        if (r == 0 && chmod(u->path, u->executable ? 0755 : 0644) != 0)
            r = -1;
#endif
    }
    return r;
}

int up_unpack(const char *archive, const char *dir, int zip) {
    FileSource fs;
    UpSource src;
    UpSink sink;
    Unpack u;
    long long size;
    int r;
    fs.f = u8_fopen(archive, "rb");
    if (!fs.f)
        return -1;
#ifdef _WIN32
    _fseeki64(fs.f, 0, SEEK_END);
    size = _ftelli64(fs.f);
#else
    fseeko(fs.f, 0, SEEK_END);
    size = (long long)ftello(fs.f);
#endif
    if (size <= 0) {
        fclose(fs.f);
        return -1;
    }
    memset(&u, 0, sizeof u);
    u.dir = dir;
    src.ctx = &fs;
    src.size = (unsigned long long)size;
    src.read_at = file_read;
    sink.ctx = &u;
    sink.begin = unpack_begin;
    sink.data = unpack_data;
    sink.end = unpack_end;
    r = zip ? up_zip_read(&src, &sink) : up_targz_read(&src, &sink);
    if (u.out)
        fclose(u.out);
    fclose(fs.f);
    return r;
}

int up_unpacked_root(const char *dir, char *root, size_t cap) {
    char path[UP_DIR_MAX], only[UP_DIR_MAX];
    u8_dir d;
    const char *e;
    int entries = 0;
    snprintf(path, sizeof path, "%s%s", dir, MARKER);
    if (is_file(path)) {
        if (strlen(dir) >= cap)
            return -1;
        strcpy(root, dir);
        return 0;
    }
    if (u8_opendir(&d, dir) != 0)
        return -1;
    only[0] = 0;
    while ((e = u8_readdir(&d)) != NULL) {
        if (!strcmp(e, ".") || !strcmp(e, ".."))
            continue;
        entries++;
        snprintf(only, sizeof only, "%s%s/", dir, e);
    }
    u8_closedir(&d);
    if (entries != 1)
        return -1;
    snprintf(path, sizeof path, "%s%s", only, MARKER);
    if (!is_file(path) || strlen(only) >= cap)
        return -1;
    strcpy(root, only);
    return 0;
}

int up_remove_tree(const char *dir) {
    u8_dir d;
    const char *e;
    int r = 0;
    char path[UP_DIR_MAX];
#ifndef _WIN32
    struct stat st;
    if (lstat(dir, &st) != 0)
        return errno == ENOENT ? 0 : -1;
    if (!S_ISDIR(st.st_mode))
        return remove(dir);
#else
    {
        wchar_t w[U8_WIDE_MAX];
        DWORD a;
        if (!u8_wide(dir, w, U8_WIDE_MAX))
            return -1;
        a = GetFileAttributesW(w);
        if (a == INVALID_FILE_ATTRIBUTES)
            return 0;
        /* A link or a junction is removed, never followed. */
        if (a & FILE_ATTRIBUTE_REPARSE_POINT)
            return (a & FILE_ATTRIBUTE_DIRECTORY) ? (RemoveDirectoryW(w) ? 0 : -1) : (DeleteFileW(w) ? 0 : -1);
        if (!(a & FILE_ATTRIBUTE_DIRECTORY))
            return DeleteFileW(w) ? 0 : -1;
    }
#endif
    if (u8_opendir(&d, dir) != 0)
        return -1;
    while ((e = u8_readdir(&d)) != NULL) {
        if (!strcmp(e, ".") || !strcmp(e, ".."))
            continue;
        if (snprintf(path, sizeof path, "%s/%s", dir, e) >= (int)sizeof path) {
            r = -1;
            continue;
        }
        if (up_remove_tree(path) != 0)
            r = -1;
    }
    u8_closedir(&d);
    if (u8_rmdir(dir) != 0)
        r = -1;
    return r;
}

/* ---- The install ---- */

#define FILES_MAX UP_ENTRIES_MAX

typedef struct Plan {
    char (*rel)[UP_PATH_MAX + 1];
    int count;
    char (*made)[UP_DIR_MAX];
    int madeCount;
    unsigned char *state; /* 0 nothing, 1 .new written, 2 old moved to .old, 3 new in place */
    unsigned char *hadOld;
} Plan;

/* Lists the files below from, with paths relative to it. */
static int collect(const char *from, const char *rel, Plan *p, int depth) {
    char path[UP_DIR_MAX], sub[UP_PATH_MAX + 2];
    u8_dir d;
    const char *e;
    int r = 0;
    if (depth > 16 || snprintf(path, sizeof path, "%s%s", from, rel) >= (int)sizeof path)
        return -1;
    if (u8_opendir(&d, path) != 0)
        return -1;
    while (r == 0 && (e = u8_readdir(&d)) != NULL) {
        char full[UP_DIR_MAX];
        if (!strcmp(e, ".") || !strcmp(e, ".."))
            continue;
        if (snprintf(sub, sizeof sub, "%s%s", rel, e) >= (int)sizeof sub || !up_path_ok(sub)
            || snprintf(full, sizeof full, "%s%s", from, sub) >= (int)sizeof full) {
            r = -1;
            break;
        }
        if (is_folder(full)) {
            strcat(sub, "/");
            r = collect(from, sub, p, depth + 1);
        } else if (is_file(full) && p->count < FILES_MAX) {
            strcpy(p->rel[p->count++], sub);
        } else {
            r = -1;
        }
    }
    u8_closedir(&d);
    return r;
}

static void target(char *out, size_t cap, const char *to, const char *rel, const char *suffix) {
    snprintf(out, cap, "%s%s%s", to, rel, suffix);
}

/* Undoes every step that was made, last first. */
static void undo(const char *to, Plan *p) {
    int k;
    char now[UP_DIR_MAX], old[UP_DIR_MAX], fresh[UP_DIR_MAX];
    for (k = p->count - 1; k >= 0; k--) {
        target(now, sizeof now, to, p->rel[k], "");
        target(old, sizeof old, to, p->rel[k], ".old");
        target(fresh, sizeof fresh, to, p->rel[k], ".new");
        if (p->state[k] == 3) {
            /* The new file goes back to .new, and the old one back in place. */
            u8_replace(now, fresh);
            p->state[k] = p->hadOld[k] ? 2 : 1;
        }
        if (p->state[k] == 2) {
            u8_replace(old, now);
            p->state[k] = 1;
        }
        if (p->state[k] == 1)
            u8_remove(fresh);
        p->state[k] = 0;
    }
    for (k = p->madeCount - 1; k >= 0; k--)
        u8_rmdir(p->made[k]);
}

static int writable(const char *to) {
    char probe[UP_DIR_MAX];
    FILE *f;
    snprintf(probe, sizeof probe, "%sg64-update-probe.tmp", to);
    f = u8_fopen(probe, "wb");
    if (!f)
        return 0;
    fclose(f);
    u8_remove(probe);
    return 1;
}

int up_install(const char *from, const char *to) {
    Plan p;
    int k, result = UP_INSTALL_FAILED;
    char a[UP_DIR_MAX], b[UP_DIR_MAX], c[UP_DIR_MAX];
    memset(&p, 0, sizeof p);
    if (!writable(to))
        return UP_INSTALL_NO_ACCESS;
    p.rel = calloc(FILES_MAX, sizeof *p.rel);
    p.made = calloc(256, sizeof *p.made);
    p.state = calloc(FILES_MAX, 1);
    p.hadOld = calloc(FILES_MAX, 1);
    if (!p.rel || !p.made || !p.state || !p.hadOld || collect(from, "", &p, 0) != 0 || p.count == 0)
        goto done;
    /* Each new file next to its place, as NAME.new: the staging folder may be on another drive. */
    for (k = 0; k < p.count; k++) {
        target(a, sizeof a, from, p.rel[k], "");
        target(b, sizeof b, to, p.rel[k], ".new");
        if (strlen(to) + strlen(p.rel[k]) + 5 >= UP_DIR_MAX)
            goto fail;
        if (make_parents(to, p.rel[k], p.made, &p.madeCount, 256) != 0) {
            result = UP_INSTALL_NO_ACCESS;
            goto fail;
        }
        target(c, sizeof c, to, p.rel[k], "");
        if (is_folder(c))
            goto fail;
        u8_remove(b);
        if (copy_file(a, b) != 0) {
            result = errno == EACCES || errno == EPERM || errno == EROFS ? UP_INSTALL_NO_ACCESS : UP_INSTALL_FAILED;
            goto fail;
        }
        p.state[k] = 1;
    }
    /* Then each old file to NAME.old, and the new one in its place. A running program may be renamed on Windows
       too; it can't be written over. */
    for (k = 0; k < p.count; k++) {
        target(a, sizeof a, to, p.rel[k], "");
        target(b, sizeof b, to, p.rel[k], ".new");
        target(c, sizeof c, to, p.rel[k], ".old");
        if (k == up_install_fail_at)
            goto fail;
        if (is_file(a)) {
            u8_remove(c);
            if (u8_rename(a, c) != 0)
                goto fail;
            p.hadOld[k] = 1;
            p.state[k] = 2;
        }
        if (u8_replace(b, a) != 0)
            goto fail;
        p.state[k] = 3;
    }
    /* Done. The old files go: at once on Linux, where a running program's file may be removed, and at the next
       start on Windows. */
#ifdef _WIN32
    {
        FILE *f;
        target(a, sizeof a, to, JOURNAL, "");
        f = u8_fopen(a, "ab");
        for (k = 0; f && k < p.count; k++)
            if (p.hadOld[k])
                fprintf(f, "%s.old\n", p.rel[k]);
        if (f)
            fclose(f);
        /* Without the list the old files stay: harmless. */
    }
#else
    for (k = 0; k < p.count; k++)
        if (p.hadOld[k]) {
            target(c, sizeof c, to, p.rel[k], ".old");
            u8_remove(c);
        }
#endif
    result = UP_INSTALL_OK;
    goto done;
fail:
    undo(to, &p);
done:
    free(p.rel);
    free(p.made);
    free(p.state);
    free(p.hadOld);
    return result;
}

void up_cleanup(const char *dir) {
    char path[UP_DIR_MAX], line[UP_PATH_MAX + 8], keep[8192];
    FILE *f;
    size_t keepLen = 0;
    snprintf(path, sizeof path, "%s%s", dir, JOURNAL);
    f = u8_fopen(path, "rb");
    if (!f)
        return;
    keep[0] = 0;
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        char old[UP_DIR_MAX];
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        /* Only a .old file that the updater named, inside this folder. */
        if (n < 5 || strcmp(line + n - 4, ".old") != 0 || !up_path_ok(line))
            continue;
        snprintf(old, sizeof old, "%s%s", dir, line);
        if (is_file(old) && u8_remove(old) != 0 && keepLen + n + 2 < sizeof keep) {
            memcpy(keep + keepLen, line, n);
            keepLen += n;
            keep[keepLen++] = '\n';
        }
    }
    fclose(f);
    if (keepLen == 0) {
        u8_remove(path);
        return;
    }
    f = u8_fopen(path, "wb");
    if (f) {
        fwrite(keep, 1, keepLen, f);
        fclose(f);
    }
}
