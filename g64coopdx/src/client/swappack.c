/* Swap packs' files: swap.txt, swaps.txt and the pictures (swappack.h). */
#include "swappack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static void say(char *why, size_t size, const char *text) {
    if (why != NULL && size > 0)
        snprintf(why, size, "%s", text);
}

/* ---- swap.txt */

int g64_swap_info_parse(const uint8_t *text, size_t n, g64_swap_info *info, char *why, size_t whySize) {
    size_t at = 0;
    int lineNo = 0;

    memset(info, 0, sizeof *info);
    if (n > G64_SWAP_INFO_MAX) {
        say(why, whySize, "swap.txt is too long");
        return -1;
    }
    while (at < n) {
        char line[256], msg[96];
        size_t k = 0, len;
        const char *eq, *value;
        char *field = NULL;
        size_t fieldSize = 0;

        lineNo++;
        while (at < n && text[at] != '\n') {
            uint8_t c = text[at++];
            if (c == '\r')
                continue;
            if (c < 0x20 && c != '\t') {
                snprintf(msg, sizeof msg, "line %d has a control character", lineNo);
                say(why, whySize, msg);
                return -1;
            }
            if (k + 1 >= sizeof line) {
                snprintf(msg, sizeof msg, "line %d is too long", lineNo);
                say(why, whySize, msg);
                return -1;
            }
            line[k++] = (char)c;
        }
        if (at < n)
            at++;
        line[k] = 0;
        if (k == 0)
            continue;
        eq = strchr(line, '=');
        if (eq == NULL) {
            snprintf(msg, sizeof msg, "line %d isn't key=value", lineNo);
            say(why, whySize, msg);
            return -1;
        }
        len = (size_t)(eq - line);
        value = eq + 1;
        if (len == 4 && !memcmp(line, "name", 4)) {
            field = info->name;
            fieldSize = sizeof info->name;
        } else if (len == 6 && !memcmp(line, "author", 6)) {
            field = info->author;
            fieldSize = sizeof info->author;
        } else if (len == 7 && !memcmp(line, "version", 7)) {
            field = info->version;
            fieldSize = sizeof info->version;
        } else if (len == 11 && !memcmp(line, "description", 11)) {
            field = info->description;
            fieldSize = sizeof info->description;
        } else {
            snprintf(msg, sizeof msg, "line %d has a key that swap.txt doesn't use", lineNo);
            say(why, whySize, msg);
            return -1;
        }
        if (strlen(value) >= fieldSize) {
            snprintf(msg, sizeof msg, "line %d's value is too long", lineNo);
            say(why, whySize, msg);
            return -1;
        }
        memcpy(field, value, strlen(value) + 1);
    }
    if (info->name[0] == 0) {
        say(why, whySize, "swap.txt has no name");
        return -1;
    }
    return 0;
}

/* ---- File names */

static int hex_digit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

int g64_swap_key_from_name(const char *name, uint64_t *key) {
    uint64_t k = 0;
    size_t len = strlen(name), i;

    if (len < 20)
        return 0;
    for (i = 0; i < 16; i++) {
        int d = hex_digit(name[i]);
        if (d < 0)
            return 0;
        k = (k << 4) | (uint64_t)d;
    }
    if (len > 20 && !strchr("-_ .", name[16]))
        return 0;
    if (name[len - 4] != '.' || (name[len - 3] | 0x20) != 'p' || (name[len - 2] | 0x20) != 'n' ||
        (name[len - 1] | 0x20) != 'g')
        return 0;
    *key = k;
    return 1;
}

/* ---- swaps.txt */

static int folder_ok(const char *s) {
    size_t i, len = strlen(s);
    if (len == 0 || len >= G64_SWAP_FOLDER_MAX || !strcmp(s, ".") || !strcmp(s, ".."))
        return 0;
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == '/' || c == '\\' || c == ':')
            return 0;
    }
    return 1;
}

int g64_swap_list_parse(const uint8_t *text, size_t n, g64_swap_choice *out, int max) {
    size_t at = 0;
    int count = 0;

    if (n > G64_SWAP_LIST_MAX)
        n = G64_SWAP_LIST_MAX;
    while (at < n && count < max) {
        char line[G64_SWAP_FOLDER_MAX + 8];
        size_t k = 0;
        int too_long = 0, on, i, again = 0;
        const char *folder;

        while (at < n && text[at] != '\n') {
            char c = (char)text[at++];
            if (c == '\r')
                continue;
            if (k + 1 < sizeof line)
                line[k++] = c;
            else
                too_long = 1;
        }
        if (at < n)
            at++;
        line[k] = 0;
        if (too_long)
            continue;
        if (!strncmp(line, "on ", 3)) {
            on = 1;
            folder = line + 3;
        } else if (!strncmp(line, "off ", 4)) {
            on = 0;
            folder = line + 4;
        } else {
            continue;
        }
        if (!folder_ok(folder))
            continue;
        for (i = 0; i < count; i++)
            if (!strcmp(out[i].folder, folder))
                again = 1;
        if (again)
            continue;
        snprintf(out[count].folder, sizeof out[count].folder, "%.63s", folder);
        out[count].on = on;
        count++;
    }
    return count;
}

size_t g64_swap_list_write(const g64_swap_choice *c, int count, char *out, size_t size) {
    size_t at = 0;
    int i;

    if (size == 0)
        return 0;
    out[0] = 0;
    for (i = 0; i < count; i++) {
        int w;
        if (!folder_ok(c[i].folder))
            continue;
        w = snprintf(out + at, size - at, "%s %s\n", c[i].on ? "on" : "off", c[i].folder);
        if (w < 0 || (size_t)w >= size - at) {
            out[0] = 0;
            return 0;
        }
        at += (size_t)w;
    }
    return at;
}

/* ---- PNG */

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc)
        return a;
    return pb <= pc ? b : c;
}

int g64_swap_png_decode(const uint8_t *data, size_t n, uint8_t **rgba, int *w, int *h, char *why, size_t whySize) {
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    uint32_t width = 0, height = 0;
    int depth = 0, type = -1, channels = 0, haveIhdr = 0, haveIdat = 0, end = 0, palCount = 0;
    uint8_t pal[256][4];
    int trnsGray = -1, trnsR = -1, trnsG = -1, trnsB = -1;
    size_t at = 8, rowBytes = 0, rawSize = 0, got = 0;
    uint8_t *raw = NULL, *out = NULL;
    z_stream z;
    int zOpen = 0, zEnd = 0;
    uint32_t x, y;

    *rgba = NULL;
    *w = *h = 0;
    if (n < 8 || memcmp(data, sig, 8)) {
        say(why, whySize, "not a PNG file");
        return -1;
    }
    if (n > G64_SWAP_PNG_MAX) {
        say(why, whySize, "the file is too large");
        return -1;
    }
    memset(pal, 0, sizeof pal);
    memset(&z, 0, sizeof z);
    while (!end) {
        uint32_t len;
        const uint8_t *type4, *d;

        if (n - at < 12) {
            say(why, whySize, "the file ends inside a chunk");
            goto fail;
        }
        len = be32(data + at);
        if (len > n - at - 12) {
            say(why, whySize, "a chunk runs past the end of the file");
            goto fail;
        }
        type4 = data + at + 4;
        d = data + at + 8;
        if ((uint32_t)crc32(crc32(0L, Z_NULL, 0), type4, len + 4) != be32(d + len)) {
            say(why, whySize, "a chunk's checksum is wrong");
            goto fail;
        }
        at += 12 + (size_t)len;
        if (!memcmp(type4, "IHDR", 4)) {
            if (haveIhdr || len != 13) {
                say(why, whySize, "the header is wrong");
                goto fail;
            }
            width = be32(d);
            height = be32(d + 4);
            depth = d[8];
            type = d[9];
            if (width == 0 || height == 0 || width > G64_SWAP_SIDE_MAX || height > G64_SWAP_SIDE_MAX) {
                say(why, whySize, "the picture's size is out of range");
                goto fail;
            }
            if (d[10] != 0 || d[11] != 0) {
                say(why, whySize, "the header is wrong");
                goto fail;
            }
            if (d[12] != 0) {
                say(why, whySize, "interlaced pictures aren't read");
                goto fail;
            }
            switch (type) {
            case 0:
                channels = 1;
                if (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)
                    type = -1;
                break;
            case 2:
                channels = 3;
                if (depth != 8 && depth != 16)
                    type = -1;
                break;
            case 3:
                channels = 1;
                if (depth != 1 && depth != 2 && depth != 4 && depth != 8)
                    type = -1;
                break;
            case 4:
                channels = 2;
                if (depth != 8 && depth != 16)
                    type = -1;
                break;
            case 6:
                channels = 4;
                if (depth != 8 && depth != 16)
                    type = -1;
                break;
            default:
                type = -1;
            }
            if (type < 0) {
                say(why, whySize, "the color type or bit depth is wrong");
                goto fail;
            }
            haveIhdr = 1;
            rowBytes = ((size_t)width * (size_t)channels * (size_t)depth + 7) / 8;
            rawSize = (rowBytes + 1) * height;
            raw = malloc(rawSize);
            if (raw == NULL) {
                say(why, whySize, "no memory for the picture");
                goto fail;
            }
            if (inflateInit(&z) != Z_OK) {
                say(why, whySize, "no memory for the picture");
                goto fail;
            }
            zOpen = 1;
        } else if (!haveIhdr) {
            say(why, whySize, "the header isn't first");
            goto fail;
        } else if (!memcmp(type4, "PLTE", 4)) {
            uint32_t i;
            if (haveIdat || palCount || len == 0 || len % 3 != 0 || len / 3 > 256 ||
                (type == 3 && len / 3 > (1u << depth))) {
                say(why, whySize, "the palette is wrong");
                goto fail;
            }
            palCount = (int)(len / 3);
            for (i = 0; i < (uint32_t)palCount; i++) {
                pal[i][0] = d[i * 3];
                pal[i][1] = d[i * 3 + 1];
                pal[i][2] = d[i * 3 + 2];
                pal[i][3] = 255;
            }
        } else if (!memcmp(type4, "tRNS", 4)) {
            uint32_t i;
            if (haveIdat) {
                say(why, whySize, "the transparency comes after the picture");
                goto fail;
            }
            if (type == 3) {
                if (len > (uint32_t)palCount) {
                    say(why, whySize, "the transparency is wrong");
                    goto fail;
                }
                for (i = 0; i < len; i++)
                    pal[i][3] = d[i];
            } else if (type == 0 && len == 2) {
                trnsGray = (d[0] << 8) | d[1];
            } else if (type == 2 && len == 6) {
                trnsR = (d[0] << 8) | d[1];
                trnsG = (d[2] << 8) | d[3];
                trnsB = (d[4] << 8) | d[5];
            } else {
                say(why, whySize, "the transparency is wrong");
                goto fail;
            }
        } else if (!memcmp(type4, "IDAT", 4)) {
            if (type == 3 && palCount == 0) {
                say(why, whySize, "the palette is missing");
                goto fail;
            }
            haveIdat = 1;
            if (len > 0 && !zEnd) {
                int r;
                z.next_in = (Bytef *)d;
                z.avail_in = len;
                while (z.avail_in > 0 && !zEnd) {
                    if (got >= rawSize) {
                        say(why, whySize, "the picture's data is too long");
                        goto fail;
                    }
                    z.next_out = raw + got;
                    z.avail_out = (uInt)(rawSize - got);
                    r = inflate(&z, Z_NO_FLUSH);
                    got = rawSize - z.avail_out;
                    if (r == Z_STREAM_END) {
                        zEnd = 1;
                    } else if (r != Z_OK) {
                        say(why, whySize, "the picture's data is damaged");
                        goto fail;
                    }
                }
            }
        } else if (!memcmp(type4, "IEND", 4)) {
            end = 1;
        } else if (!(type4[0] & 0x20)) {
            say(why, whySize, "the file has a chunk that this reader needs and doesn't know");
            goto fail;
        }
    }
    if (!haveIdat || !zEnd || got != rawSize) {
        say(why, whySize, "the picture's data is too short");
        goto fail;
    }
    /* Undo the filters. */
    {
        size_t bpp = ((size_t)channels * (size_t)depth + 7) / 8;
        for (y = 0; y < height; y++) {
            uint8_t *row = raw + y * (rowBytes + 1);
            uint8_t *line = row + 1;
            const uint8_t *prev = y ? raw + (y - 1) * (rowBytes + 1) + 1 : NULL;
            size_t i;
            switch (row[0]) {
            case 0:
                break;
            case 1:
                for (i = bpp; i < rowBytes; i++)
                    line[i] = (uint8_t)(line[i] + line[i - bpp]);
                break;
            case 2:
                if (prev)
                    for (i = 0; i < rowBytes; i++)
                        line[i] = (uint8_t)(line[i] + prev[i]);
                break;
            case 3:
                for (i = 0; i < rowBytes; i++) {
                    int a = i >= bpp ? line[i - bpp] : 0, b = prev ? prev[i] : 0;
                    line[i] = (uint8_t)(line[i] + ((a + b) >> 1));
                }
                break;
            case 4:
                for (i = 0; i < rowBytes; i++) {
                    int a = i >= bpp ? line[i - bpp] : 0, b = prev ? prev[i] : 0;
                    int c = i >= bpp && prev ? prev[i - bpp] : 0;
                    line[i] = (uint8_t)(line[i] + paeth(a, b, c));
                }
                break;
            default:
                say(why, whySize, "a row has a filter that PNG doesn't have");
                goto fail;
            }
        }
    }
    out = malloc((size_t)width * height * 4);
    if (out == NULL) {
        say(why, whySize, "no memory for the picture");
        goto fail;
    }
    for (y = 0; y < height; y++) {
        const uint8_t *line = raw + y * (rowBytes + 1) + 1;
        uint8_t *o = out + (size_t)y * width * 4;
        for (x = 0; x < width; x++) {
            int s[4] = { 0, 0, 0, 0 }, c, raw16[4] = { 0, 0, 0, 0 };
            for (c = 0; c < channels; c++) {
                size_t bit = ((size_t)x * channels + c) * depth;
                int v;
                if (depth == 16) {
                    v = (line[bit / 8] << 8) | line[bit / 8 + 1];
                    raw16[c] = v;
                    v >>= 8;
                } else if (depth == 8) {
                    v = line[bit / 8];
                    raw16[c] = v;
                } else {
                    v = (line[bit / 8] >> (8 - depth - (int)(bit % 8))) & ((1 << depth) - 1);
                    raw16[c] = v;
                    if (type == 0)
                        v = v * 255 / ((1 << depth) - 1);
                }
                s[c] = v;
            }
            switch (type) {
            case 0:
                o[0] = o[1] = o[2] = (uint8_t)s[0];
                o[3] = raw16[0] == trnsGray ? 0 : 255;
                break;
            case 2:
                o[0] = (uint8_t)s[0];
                o[1] = (uint8_t)s[1];
                o[2] = (uint8_t)s[2];
                o[3] = raw16[0] == trnsR && raw16[1] == trnsG && raw16[2] == trnsB ? 0 : 255;
                break;
            case 3:
                if (s[0] >= palCount) {
                    say(why, whySize, "a pixel's color isn't in the palette");
                    goto fail;
                }
                memcpy(o, pal[s[0]], 4);
                break;
            case 4:
                o[0] = o[1] = o[2] = (uint8_t)s[0];
                o[3] = (uint8_t)s[1];
                break;
            default:
                o[0] = (uint8_t)s[0];
                o[1] = (uint8_t)s[1];
                o[2] = (uint8_t)s[2];
                o[3] = (uint8_t)s[3];
            }
            o += 4;
        }
    }
    if (zOpen)
        inflateEnd(&z);
    free(raw);
    *rgba = out;
    *w = (int)width;
    *h = (int)height;
    return 0;
fail:
    if (zOpen)
        inflateEnd(&z);
    free(raw);
    free(out);
    return -1;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static size_t chunk(uint8_t *out, const char *type, const uint8_t *d, uint32_t len) {
    uLong c;
    put32(out, len);
    memcpy(out + 4, type, 4);
    if (len)
        memcpy(out + 8, d, len);
    c = crc32(crc32(0L, Z_NULL, 0), out + 4, len + 4);
    put32(out + 8 + len, (uint32_t)c);
    return 12 + (size_t)len;
}

int g64_swap_png_encode(const uint8_t *rgba, int w, int h, uint8_t **out, size_t *n) {
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    size_t rowBytes = (size_t)w * 4, rawSize, at;
    uLongf zSize;
    uint8_t *raw, *z, *file, ihdr[13];
    int y;

    *out = NULL;
    *n = 0;
    if (w <= 0 || h <= 0 || w > G64_SWAP_SIDE_MAX || h > G64_SWAP_SIDE_MAX)
        return -1;
    rawSize = (rowBytes + 1) * (size_t)h;
    raw = malloc(rawSize);
    zSize = compressBound((uLong)rawSize);
    z = malloc(zSize);
    file = malloc(8 + 25 + 12 + zSize + 12);
    if (raw == NULL || z == NULL || file == NULL) {
        free(raw);
        free(z);
        free(file);
        return -1;
    }
    for (y = 0; y < h; y++) {
        raw[(size_t)y * (rowBytes + 1)] = 0;
        memcpy(raw + (size_t)y * (rowBytes + 1) + 1, rgba + (size_t)y * rowBytes, rowBytes);
    }
    if (compress2(z, &zSize, raw, (uLong)rawSize, 9) != Z_OK) {
        free(raw);
        free(z);
        free(file);
        return -1;
    }
    memcpy(file, sig, 8);
    at = 8;
    put32(ihdr, (uint32_t)w);
    put32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8;
    ihdr[9] = 6;
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    at += chunk(file + at, "IHDR", ihdr, 13);
    at += chunk(file + at, "IDAT", z, (uint32_t)zSize);
    at += chunk(file + at, "IEND", NULL, 0);
    free(raw);
    free(z);
    *out = file;
    *n = at;
    return 0;
}
