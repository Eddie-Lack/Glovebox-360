/* The updater's archive readers (upcore.h): zip for Windows's downloads, tar.gz for Linux's. Both are bounded. They
 * refuse any path that could reach outside the folder they unpack into, any link, any entry kind they don't know,
 * and any size or count past the limits. */
#include "upcore.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

/* ---- Paths ---- */

static int device_name(const char *part, size_t n) {
    static const char *const names[] = {"con", "prn", "aux", "nul", "com", "lpt"};
    char low[8];
    size_t k, stem = 0;
    /* The name before its first dot. */
    while (stem < n && part[stem] != '.')
        stem++;
    if (stem < 3 || stem > 4)
        return 0;
    for (k = 0; k < stem; k++)
        low[k] = (char)tolower((unsigned char)part[k]);
    low[stem] = 0;
    for (k = 0; k < 6; k++) {
        if (stem == 3 && k < 4 && !memcmp(low, names[k], 3))
            return 1;
        if (stem == 4 && k >= 4 && !memcmp(low, names[k], 3) && low[3] >= '0' && low[3] <= '9')
            return 1;
    }
    return 0;
}

int up_path_ok(const char *path) {
    size_t len = strlen(path), at = 0, parts = 0;
    if (len == 0 || len > UP_PATH_MAX || path[0] == '/')
        return 0;
    if (path[len - 1] == '/')
        len--;
    if (len == 0)
        return 0;
    while (at < len) {
        size_t e = at, k;
        while (e < len && path[e] != '/')
            e++;
        if (e == at || ++parts > 16)
            return 0;
        for (k = at; k < e; k++) {
            unsigned char c = (unsigned char)path[k];
            if (c < ' ' || c == 127 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<'
                || c == '>' || c == '|')
                return 0;
        }
        if ((e - at == 1 && path[at] == '.') || (e - at == 2 && path[at] == '.' && path[at + 1] == '.'))
            return 0;
        if (path[e - 1] == '.' || path[e - 1] == ' ' || device_name(path + at, e - at))
            return 0;
        at = e + 1;
    }
    return 1;
}

/* The paths seen so far: two entries may not name the same path, in any case of its letters. */
typedef struct Names {
    char **list;
    int count;
    unsigned long long total;
} Names;

static int same_path(const char *a, const char *b) {
    size_t n = strlen(a), m = strlen(b);
    if (n && a[n - 1] == '/')
        n--;
    if (m && b[m - 1] == '/')
        m--;
    if (n != m)
        return 0;
    while (n--) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return 1;
}

static int names_add(Names *s, const char *path) {
    int k;
    if (!up_path_ok(path) || s->count >= UP_ENTRIES_MAX)
        return -1;
    for (k = 0; k < s->count; k++)
        if (same_path(s->list[k], path))
            return -1;
    if (!s->list) {
        s->list = calloc(UP_ENTRIES_MAX, sizeof *s->list);
        if (!s->list)
            return -1;
    }
    s->list[s->count] = malloc(strlen(path) + 1);
    if (!s->list[s->count])
        return -1;
    strcpy(s->list[s->count++], path);
    return 0;
}

static void names_free(Names *s) {
    int k;
    for (k = 0; k < s->count; k++)
        free(s->list[k]);
    free(s->list);
    memset(s, 0, sizeof *s);
}

/* ---- Sources ---- */

typedef struct Memory {
    const uint8_t *data;
    size_t len;
} Memory;

static int memory_read(void *ctx, unsigned long long at, uint8_t *buf, size_t len) {
    Memory *m = ctx;
    if (at > m->len || len > m->len - at)
        return -1;
    memcpy(buf, m->data + at, len);
    return 0;
}

void up_source_memory(UpSource *src, const uint8_t *data, size_t len) {
    /* The source keeps its own copy of the pointer and length. */
    static Memory m;
    m.data = data;
    m.len = len;
    src->ctx = &m;
    src->size = len;
    src->read_at = memory_read;
}

static unsigned get16(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static unsigned long get32(const uint8_t *p) {
    return (unsigned long)p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24;
}

#define CHUNK 65536

/* ---- Zip ---- */

/* Hands on one entry's data: stored or deflated, with its sizes and CRC checked. */
static int zip_data(const UpSource *src, const UpSink *sink, unsigned long long at, unsigned long csize,
                    unsigned long usize, unsigned long crc, int method, uint8_t *in, uint8_t *out) {
    unsigned long long left = csize, made = 0;
    unsigned long sum = crc32(0L, Z_NULL, 0);
    z_stream z;
    int r = Z_OK, ended = 0;
    if (method == 0) {
        if (csize != usize)
            return -1;
        while (left) {
            size_t n = left > CHUNK ? CHUNK : (size_t)left;
            if (src->read_at(src->ctx, at, in, n) != 0)
                return -1;
            sum = crc32(sum, in, (uInt)n);
            if (sink->data(sink->ctx, in, n) != 0)
                return -1;
            at += n;
            left -= n;
        }
        return sum == crc ? 0 : -1;
    }
    memset(&z, 0, sizeof z);
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK)
        return -1;
    while (!ended) {
        if (z.avail_in == 0) {
            size_t n = left > CHUNK ? CHUNK : (size_t)left;
            if (n == 0)
                break;
            if (src->read_at(src->ctx, at, in, n) != 0)
                goto fail;
            at += n;
            left -= n;
            z.next_in = in;
            z.avail_in = (uInt)n;
        }
        z.next_out = out;
        z.avail_out = CHUNK;
        r = inflate(&z, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END)
            goto fail;
        {
            size_t n = CHUNK - z.avail_out;
            made += n;
            if (made > usize)
                goto fail;
            sum = crc32(sum, out, (uInt)n);
            if (n && sink->data(sink->ctx, out, n) != 0)
                goto fail;
        }
        if (r == Z_STREAM_END)
            ended = 1;
        else if (z.avail_in == 0 && left == 0 && z.avail_out != 0)
            break;
    }
    inflateEnd(&z);
    return ended && left == 0 && z.avail_in == 0 && made == usize && sum == crc ? 0 : -1;
fail:
    inflateEnd(&z);
    return -1;
}

int up_zip_read(const UpSource *src, const UpSink *sink) {
    uint8_t *tail = NULL, *in = NULL, *out = NULL, head[46], local[30];
    char name[UP_PATH_MAX + 2];
    unsigned long long size = src->size, scan, eocd = 0, cdAt, cdSize, nextData = 0;
    unsigned count, k;
    size_t tailLen;
    Names names = {0};
    int found = 0, result = -1;
    if (size < 22 || size > UP_ARCHIVE_MAX)
        return -1;
    /* The end record: its signature in the last 22 + 65535 bytes. */
    tailLen = size > 22 + 65535 ? 22 + 65535 : (size_t)size;
    tail = malloc(tailLen);
    in = malloc(CHUNK);
    out = malloc(CHUNK);
    if (!tail || !in || !out || src->read_at(src->ctx, size - tailLen, tail, tailLen) != 0)
        goto done;
    for (scan = tailLen - 22 + 1; scan-- > 0;) {
        const uint8_t *e = tail + scan;
        if (get32(e) == 0x06054b50 && scan + 22 + get16(e + 20) == tailLen) {
            eocd = size - tailLen + scan;
            found = 1;
            break;
        }
    }
    if (!found)
        goto done;
    {
        const uint8_t *e = tail + (eocd - (size - tailLen));
        count = get16(e + 10);
        cdSize = get32(e + 12);
        cdAt = get32(e + 16);
        /* One disk, and no zip64: the 16- and 32-bit fields hold no markers. */
        if (get16(e + 4) != 0 || get16(e + 6) != 0 || get16(e + 8) != count || count == 0xFFFF
            || cdSize == 0xFFFFFFFFul || cdAt == 0xFFFFFFFFul || count > UP_ENTRIES_MAX || cdAt + cdSize != eocd)
            goto done;
    }
    for (k = 0, scan = cdAt; k < count; k++) {
        unsigned flags, method, nameLen, extraLen, commentLen, made;
        unsigned long crc, csize, usize, attr, offset;
        unsigned long long dataAt;
        int folder, executable = 0;
        if (scan + 46 > eocd || src->read_at(src->ctx, scan, head, 46) != 0 || get32(head) != 0x02014b50)
            goto done;
        made = get16(head + 4) >> 8;
        flags = get16(head + 8);
        method = get16(head + 10);
        crc = get32(head + 16);
        csize = get32(head + 20);
        usize = get32(head + 24);
        nameLen = get16(head + 28);
        extraLen = get16(head + 30);
        commentLen = get16(head + 32);
        attr = get32(head + 38);
        offset = get32(head + 42);
        if (get16(head + 34) != 0 || (flags & 1) || (method != 0 && method != 8) || nameLen == 0
            || nameLen > UP_PATH_MAX || csize == 0xFFFFFFFFul || usize == 0xFFFFFFFFul || offset == 0xFFFFFFFFul
            || usize > UP_FILE_MAX)
            goto done;
        if (scan + 46 + nameLen > eocd || src->read_at(src->ctx, scan + 46, (uint8_t *)name, nameLen) != 0)
            goto done;
        name[nameLen] = 0;
        if (strlen(name) != nameLen)
            goto done;
        folder = name[nameLen - 1] == '/';
        if (made == 3) {
            /* Made on Unix: the mode's kind is a file or a folder. A link or a device is refused. */
            unsigned long mode = attr >> 16, kind = mode & 0170000;
            if (kind != 0 && kind != 0100000 && kind != 0040000)
                goto done;
            if ((kind == 0040000) != folder && kind != 0)
                goto done;
            executable = (mode & 0111) != 0;
        } else if (made != 0 && made != 11 && made != 19 && made != 10) {
            /* MS-DOS (0), NTFS (11), OS X (19) and Windows NT (10) only. */
            goto done;
        }
        if (folder && (usize != 0 || csize > 2))
            goto done;
        scan += 46 + (unsigned long long)nameLen + extraLen + commentLen;
        if (scan > eocd || names_add(&names, name) != 0)
            goto done;
        names.total += usize;
        if (names.total > UP_TOTAL_MAX)
            goto done;
        /* The local header names the same file, and the entries' data come one after another, in order, before
           the central directory: no entry's data overlaps another's. */
        if (offset < nextData || (unsigned long long)offset + 30 > cdAt
            || src->read_at(src->ctx, offset, local, 30) != 0 || get32(local) != 0x04034b50
            || get16(local + 26) != nameLen || (get16(local + 6) & 1) || get16(local + 8) != method)
            goto done;
        {
            char localName[UP_PATH_MAX + 2];
            dataAt = (unsigned long long)offset + 30 + nameLen + get16(local + 28);
            if (src->read_at(src->ctx, (unsigned long long)offset + 30, (uint8_t *)localName, nameLen) != 0
                || memcmp(localName, name, nameLen) != 0)
                goto done;
        }
        if (dataAt + csize > cdAt)
            goto done;
        nextData = dataAt + csize;
        if (sink->begin(sink->ctx, name, folder, executable) != 0)
            goto done;
        if (!folder && zip_data(src, sink, dataAt, csize, usize, crc, (int)method, in, out) != 0)
            goto done;
        if (sink->end(sink->ctx) != 0)
            goto done;
    }
    result = scan == eocd ? 0 : -1;
done:
    names_free(&names);
    free(tail);
    free(in);
    free(out);
    return result;
}

/* ---- tar.gz ---- */

typedef struct Gz {
    const UpSource *src;
    unsigned long long at;
    z_stream z;
    uint8_t *in;
    int ended;
    unsigned long long total; /* bytes made */
} Gz;

/* Reads exactly len bytes of the tar stream. Returns 0, or -1 at its end or on an error. */
static int gz_read(Gz *g, uint8_t *buf, size_t len) {
    g->z.next_out = buf;
    g->z.avail_out = (uInt)len;
    while (g->z.avail_out) {
        int r;
        if (g->ended)
            return -1;
        if (g->z.avail_in == 0) {
            unsigned long long left = g->src->size - g->at;
            size_t n = left > CHUNK ? CHUNK : (size_t)left;
            if (n == 0 || g->src->read_at(g->src->ctx, g->at, g->in, n) != 0)
                return -1;
            g->at += n;
            g->z.next_in = g->in;
            g->z.avail_in = (uInt)n;
        }
        r = inflate(&g->z, Z_NO_FLUSH);
        if (r == Z_STREAM_END)
            g->ended = 1;
        else if (r != Z_OK)
            return -1;
    }
    g->total += len;
    return g->total > UP_TOTAL_MAX + (64u << 20) ? -1 : 0;
}

static int octal(const uint8_t *p, size_t n, unsigned long long *out) {
    unsigned long long v = 0;
    size_t k = 0;
    int digits = 0;
    while (k < n && p[k] == ' ')
        k++;
    for (; k < n && p[k] >= '0' && p[k] <= '7'; k++) {
        if (++digits > 12)
            return -1;
        v = v * 8 + (unsigned)(p[k] - '0');
    }
    for (; k < n; k++)
        if (p[k] != ' ' && p[k] != 0)
            return -1;
    *out = v;
    return 0;
}

static int all_zero(const uint8_t *p, size_t n) {
    while (n--)
        if (*p++)
            return 0;
    return 1;
}

/* A pax header's path record, if it has one. Returns 0 (path is empty without one), or -1 when it isn't pax. */
static int pax_path(const char *text, size_t len, char *path, size_t cap) {
    size_t at = 0;
    path[0] = 0;
    while (at < len) {
        size_t n = 0, k = at, keyEnd;
        while (k < len && text[k] >= '0' && text[k] <= '9' && n < 100000)
            n = n * 10 + (size_t)(text[k++] - '0');
        if (k == at || k >= len || text[k] != ' ' || n < 5 || n > len - at || text[at + n - 1] != '\n')
            return -1;
        k++;
        keyEnd = k;
        while (keyEnd < at + n - 1 && text[keyEnd] != '=')
            keyEnd++;
        if (keyEnd >= at + n - 1)
            return -1;
        if (keyEnd - k == 4 && !memcmp(text + k, "path", 4)) {
            size_t vn = at + n - 1 - (keyEnd + 1);
            if (vn == 0 || vn >= cap || memchr(text + keyEnd + 1, 0, vn))
                return -1;
            memcpy(path, text + keyEnd + 1, vn);
            path[vn] = 0;
        }
        at += n;
    }
    return 0;
}

int up_targz_read(const UpSource *src, const UpSink *sink) {
    Gz g;
    uint8_t block[512];
    char longName[UP_PATH_MAX + 2], name[UP_PATH_MAX + 2];
    Names names = {0};
    int result = -1, zeros = 0;
    longName[0] = 0;
    if (src->size < 18 || src->size > UP_ARCHIVE_MAX)
        return -1;
    memset(&g, 0, sizeof g);
    g.src = src;
    g.in = malloc(CHUNK);
    if (!g.in)
        return -1;
    /* 16 + MAX_WBITS: a gzip stream, with its header and CRC checked by zlib. */
    if (inflateInit2(&g.z, 16 + MAX_WBITS) != Z_OK) {
        free(g.in);
        return -1;
    }
    for (;;) {
        unsigned long long size, mode, sum, check = 0;
        uint8_t type;
        size_t k;
        int folder;
        if (gz_read(&g, block, 512) != 0)
            goto done;
        if (all_zero(block, 512)) {
            if (++zeros == 2)
                break;
            continue;
        }
        if (zeros)
            goto done;
        /* The checksum: the header's bytes with its own field read as spaces. */
        for (k = 0; k < 512; k++)
            check += k >= 148 && k < 156 ? ' ' : block[k];
        if (octal(block + 148, 8, &sum) != 0 || sum != check || octal(block + 124, 12, &size) != 0
            || octal(block + 100, 8, &mode) != 0)
            goto done;
        type = block[156];
        if (type == 'L' || type == 'x' || type == 'g') {
            /* A long name (GNU), or a pax header: its data comes in blocks, and names the next entry. */
            size_t blocks = (size_t)((size + 511) / 512);
            char *text;
            if (size > 65536 || longName[0])
                goto done;
            text = malloc(blocks * 512 + 1);
            if (!text)
                goto done;
            if (gz_read(&g, (uint8_t *)text, blocks * 512) != 0) {
                free(text);
                goto done;
            }
            if (type == 'L') {
                size_t n = strnlen(text, (size_t)size);
                if (n == 0 || n > UP_PATH_MAX || (n < size && !all_zero((uint8_t *)text + n, (size_t)size - n))) {
                    free(text);
                    goto done;
                }
                memcpy(longName, text, n);
                longName[n] = 0;
            } else if (pax_path(text, (size_t)size, type == 'x' ? longName : name,
                                type == 'x' ? sizeof longName : sizeof name) != 0) {
                free(text);
                goto done;
            }
            free(text);
            continue;
        }
        if (type != '0' && type != 0 && type != '7' && type != '5')
            goto done; /* links, devices and the kinds this reader doesn't know */
        if (longName[0]) {
            strcpy(name, longName);
            longName[0] = 0;
        } else {
            char prefix[156], base[101];
            memcpy(base, block, 100);
            base[100] = 0;
            prefix[0] = 0;
            if (!memcmp(block + 257, "ustar", 5)) {
                memcpy(prefix, block + 345, 155);
                prefix[155] = 0;
            }
            if (strlen(prefix) + strlen(base) + 2 > sizeof name)
                goto done;
            strcpy(name, prefix);
            if (prefix[0])
                strcat(name, "/");
            strcat(name, base);
        }
        folder = type == '5';
        if (folder) {
            size_t n = strlen(name);
            if (size != 0)
                goto done;
            if (n && name[n - 1] != '/') {
                if (n + 1 >= sizeof name)
                    goto done;
                strcat(name, "/");
            }
        } else if (name[0] && name[strlen(name) - 1] == '/') {
            goto done;
        }
        if (size > UP_FILE_MAX || names_add(&names, name) != 0)
            goto done;
        names.total += size;
        if (names.total > UP_TOTAL_MAX)
            goto done;
        if (sink->begin(sink->ctx, name, folder, (mode & 0111) != 0) != 0)
            goto done;
        while (size) {
            size_t n = size > 512 ? 512 : (size_t)size;
            if (gz_read(&g, block, 512) != 0 || sink->data(sink->ctx, block, n) != 0)
                goto done;
            size -= n;
        }
        if (sink->end(sink->ctx) != 0)
            goto done;
    }
    /* After the two zero blocks: only zeros up to the stream's end (tar fills its last record), then nothing. */
    while (!g.ended) {
        uint8_t pad[512];
        g.z.next_out = pad;
        g.z.avail_out = sizeof pad;
        if (g.z.avail_in == 0) {
            unsigned long long left = src->size - g.at;
            size_t n = left > CHUNK ? CHUNK : (size_t)left;
            if (n == 0 || src->read_at(src->ctx, g.at, g.in, n) != 0)
                goto done;
            g.at += n;
            g.z.next_in = g.in;
            g.z.avail_in = (uInt)n;
        }
        {
            int r = inflate(&g.z, Z_NO_FLUSH);
            if (r == Z_STREAM_END)
                g.ended = 1;
            else if (r != Z_OK)
                goto done;
        }
        if (!all_zero(pad, sizeof pad - g.z.avail_out))
            goto done;
        g.total += sizeof pad - g.z.avail_out;
        if (g.total > UP_TOTAL_MAX + (64u << 20))
            goto done;
    }
    result = g.z.avail_in == 0 && g.at == src->size ? 0 : -1;
done:
    inflateEnd(&g.z);
    free(g.in);
    names_free(&names);
    return result;
}
