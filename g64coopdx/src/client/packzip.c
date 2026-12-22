/* A level pack as one file: a ZIP archive of stored files (packzip.h). The format is PKWARE's APPNOTE: a local header
 * before each file's bytes, a central directory that lists the files, and an end record that says where the
 * directory is. */
#include "packzip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOCAL = 0x04034b50u, CENTRAL = 0x02014b50u, END = 0x06054b50u };
enum { LOCAL_SIZE = 30, CENTRAL_SIZE = 46, END_SIZE = 22, FILES = 5 };

static const char *const names[FILES] = {"pack.txt", "level.lev", "script.lua", "models.bin", "about.txt"};

static unsigned get16(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put16(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

uint32_t g64_pack_zip_crc(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    int k;
    for (i = 0; i < n; i++) {
        c ^= d[i];
        for (k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* The file's number in names, or -1. */
static int name_number(const uint8_t *name, size_t len) {
    int i;
    for (i = 0; i < FILES; i++)
        if (strlen(names[i]) == len && memcmp(names[i], name, len) == 0)
            return i;
    return -1;
}

static int fail(char *err, size_t errSize, const char *why) {
    snprintf(err, errSize, "the pack's archive %s", why);
    return -1;
}

int g64_pack_zip_read(const uint8_t *zip, size_t n, g64_pack_zip_files *out, char *err, size_t errSize) {
    const uint8_t *data[FILES] = {NULL, NULL, NULL, NULL, NULL};
    size_t size[FILES] = {0, 0, 0, 0, 0};
    size_t end = 0, lowest, at, cdAt, cdSize, cdEnd;
    unsigned count, k;
    int found = 0;
    memset(out, 0, sizeof *out);
    if (!zip || n < END_SIZE || n > G64_PACK_ZIP_MAX)
        return fail(err, errSize, "is empty or too large");
    /* The end record is the last thing in the archive. Its comment, of up to 65535 bytes, ends the file. */
    lowest = n - END_SIZE > 65535 ? n - END_SIZE - 65535 : 0;
    for (at = n - END_SIZE + 1; at-- > lowest;) {
        if (get32(zip + at) == END && at + END_SIZE + get16(zip + at + 20) == n) {
            end = at;
            found = 1;
            break;
        }
    }
    if (!found)
        return fail(err, errSize, "has no end record");
    count = get16(zip + end + 10);
    cdSize = get32(zip + end + 12);
    cdAt = get32(zip + end + 16);
    /* One disk, the same count twice, 1 to 5 files, and the directory before the end record. */
    if (get16(zip + end + 4) != 0 || get16(zip + end + 6) != 0 || get16(zip + end + 8) != count || count < 1 ||
        count > FILES || cdAt > end || cdSize > end - cdAt)
        return fail(err, errSize, "is split, holds too many files, or its directory is out of place");
    cdEnd = cdAt + cdSize;
    at = cdAt;
    for (k = 0; k < count; k++) {
        size_t nameLen, extraLen, commentLen, local, localName, start, length;
        uint32_t crc;
        unsigned flags;
        int which;
        if (at > cdEnd || cdEnd - at < CENTRAL_SIZE || get32(zip + at) != CENTRAL)
            return fail(err, errSize, "has a broken directory");
        flags = get16(zip + at + 8);
        nameLen = get16(zip + at + 28);
        extraLen = get16(zip + at + 30);
        commentLen = get16(zip + at + 32);
        if (nameLen + extraLen + commentLen > cdEnd - at - CENTRAL_SIZE)
            return fail(err, errSize, "has a broken directory");
        /* Bit 0 and bit 6 mark encryption. Method 0 is stored. A stored file's two sizes are equal. 0xFFFFFFFF is
           ZIP64's mark. */
        crc = get32(zip + at + 16);
        length = get32(zip + at + 20);
        if ((flags & 0x41) || get16(zip + at + 10) != 0 || length != get32(zip + at + 24) || length == 0xFFFFFFFFu ||
            get16(zip + at + 34) != 0)
            return fail(err, errSize, "holds a file that is compressed, encrypted or in ZIP64's form");
        which = name_number(zip + at + CENTRAL_SIZE, nameLen);
        if (which < 0 || data[which] != NULL)
            return fail(err, errSize, "holds a file with another name, or a name twice");
        local = get32(zip + at + 42);
        if (local > cdAt || cdAt - local < LOCAL_SIZE || get32(zip + local) != LOCAL ||
            get16(zip + local + 8) != 0 || (get16(zip + local + 6) & 0x41))
            return fail(err, errSize, "has a broken file header");
        localName = get16(zip + local + 26);
        start = local + LOCAL_SIZE;
        if (localName != nameLen || localName + get16(zip + local + 28) > cdAt - start ||
            memcmp(zip + start, zip + at + CENTRAL_SIZE, nameLen) != 0)
            return fail(err, errSize, "has a broken file header");
        start += localName + get16(zip + local + 28);
        /* The file's bytes lie before the directory. */
        if (length > cdAt - start)
            return fail(err, errSize, "has a file that runs past its place");
        if (g64_pack_zip_crc(zip + start, length) != crc)
            return fail(err, errSize, "has a file whose CRC-32 is wrong");
        data[which] = zip + start;
        size[which] = length;
        at += CENTRAL_SIZE + nameLen + extraLen + commentLen;
    }
    if (!data[0])
        return fail(err, errSize, "has no pack.txt");
    out->manifest = data[0];
    out->manifestSize = size[0];
    out->lev = data[1];
    out->levSize = size[1];
    out->script = data[2];
    out->scriptSize = size[2];
    out->models = data[3];
    out->modelsSize = size[3];
    out->about = data[4];
    out->aboutSize = size[4];
    return 0;
}

uint8_t *g64_pack_zip_write(const g64_pack_zip_files *files, size_t *size) {
    const uint8_t *data[FILES] = {files->manifest, files->lev, files->script, files->models, files->about};
    size_t len[FILES] = {files->manifestSize, files->levSize, files->scriptSize, files->modelsSize, files->aboutSize};
    size_t offset[FILES], total = END_SIZE, at = 0, cdAt;
    unsigned count = 0;
    uint8_t *z;
    int i;
    for (i = 0; i < FILES; i++) {
        if (!data[i])
            continue;
        if (len[i] > G64_PACK_ZIP_MAX)
            return NULL;
        total += LOCAL_SIZE + CENTRAL_SIZE + 2 * strlen(names[i]) + len[i];
        count++;
    }
    if (total > G64_PACK_ZIP_MAX || count == 0)
        return NULL;
    z = calloc(1, total);
    if (!z)
        return NULL;
    for (i = 0; i < FILES; i++) {
        size_t nl = strlen(names[i]);
        if (!data[i])
            continue;
        offset[i] = at;
        put32(z + at, LOCAL);
        put16(z + at + 4, 10);
        /* The date is 1 January 1980, the earliest: the archive's bytes depend only on the files. */
        put16(z + at + 12, 0x21);
        put32(z + at + 14, g64_pack_zip_crc(data[i], len[i]));
        put32(z + at + 18, (uint32_t)len[i]);
        put32(z + at + 22, (uint32_t)len[i]);
        put16(z + at + 26, (unsigned)nl);
        memcpy(z + at + LOCAL_SIZE, names[i], nl);
        if (len[i])
            memcpy(z + at + LOCAL_SIZE + nl, data[i], len[i]);
        at += LOCAL_SIZE + nl + len[i];
    }
    cdAt = at;
    for (i = 0; i < FILES; i++) {
        size_t nl = strlen(names[i]);
        if (!data[i])
            continue;
        put32(z + at, CENTRAL);
        put16(z + at + 4, 10);
        put16(z + at + 6, 10);
        put16(z + at + 14, 0x21);
        put32(z + at + 16, g64_pack_zip_crc(data[i], len[i]));
        put32(z + at + 20, (uint32_t)len[i]);
        put32(z + at + 24, (uint32_t)len[i]);
        put16(z + at + 28, (unsigned)nl);
        put32(z + at + 42, (uint32_t)offset[i]);
        memcpy(z + at + CENTRAL_SIZE, names[i], nl);
        at += CENTRAL_SIZE + nl;
    }
    put32(z + at, END);
    put16(z + at + 8, count);
    put16(z + at + 10, count);
    put32(z + at + 12, (uint32_t)(at - cdAt));
    put32(z + at + 16, (uint32_t)cdAt);
    *size = total;
    return z;
}
