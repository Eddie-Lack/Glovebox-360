/* Practice's files: the best times and the ghosts (practicefile.h). */
#include "practicefile.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int g64_practice_pack_ok(const char *pack) {
    size_t n;
    if (!pack)
        return 0;
    for (n = 0; pack[n]; n++)
        if (n >= G64_PRACTICE_PACK - 1 || (unsigned char)pack[n] < 0x20 || (unsigned char)pack[n] > 0x7E)
            return 0;
    return 1;
}

static int frames_ok(int frames) { return frames > 0 && frames <= G64_PRACTICE_MAX_FRAMES; }

/* One decimal number of at most 7 digits at *p, which moves past it. -1 when there is none. */
static long number(const char **p, const char *end) {
    long v = 0;
    int digits = 0;
    while (*p < end && **p >= '0' && **p <= '9') {
        if (++digits > 7)
            return -1;
        v = v * 10 + (**p - '0');
        (*p)++;
    }
    return digits ? v : -1;
}

int g64_bests_parse(const char *text, size_t len, g64_bests *out) {
    const char *p = text, *end = text ? text + len : NULL;
    memset(out, 0, sizeof *out);
    while (p && p < end) {
        const char *line = p, *eol = memchr(p, '\n', (size_t)(end - p));
        long level, frames;
        char pack[G64_PRACTICE_PACK];
        size_t n;
        if (!eol)
            eol = end;
        p = eol + 1;
        if (eol > line && eol[-1] == '\r')
            eol--;
        if (line < eol && *line == '#')
            continue;
        level = number(&line, eol);
        if (level < 0 || line >= eol || *line != ' ')
            continue;
        line++;
        frames = number(&line, eol);
        if (frames < 0 || (line < eol && *line != ' '))
            continue;
        if (line < eol)
            line++;
        n = (size_t)(eol - line);
        if (n >= sizeof pack)
            continue;
        memcpy(pack, line, n);
        pack[n] = 0;
        /* A NUL in the line ends the name early: the name must be the whole rest. */
        if (strlen(pack) != n || level >= G64_PRACTICE_LEVELS || !frames_ok((int)frames) ||
            !g64_practice_pack_ok(pack))
            continue;
        /* A level that comes twice keeps its faster time. */
        g64_bests_offer(out, (int)level, pack, (int)frames);
    }
    return out->count;
}

size_t g64_bests_write(const g64_bests *b, char *out, size_t size) {
    size_t used = 0;
    int i, n;
    if (size > 0)
        out[0] = 0;
    n = snprintf(out, size, "# g64coopdx practice best times: level, frames (20 a second), pack\n");
    used += n > 0 ? (size_t)n : 0;
    for (i = 0; i < b->count && i < G64_BESTS_MAX; i++) {
        n = snprintf(used < size ? out + used : NULL, used < size ? size - used : 0, "%d %d %s\n", b->e[i].level,
                     b->e[i].frames, b->e[i].pack);
        used += n > 0 ? (size_t)n : 0;
    }
    return used;
}

static int find(const g64_bests *b, int level, const char *pack) {
    int i;
    for (i = 0; i < b->count && i < G64_BESTS_MAX; i++)
        if (b->e[i].level == level && strcmp(b->e[i].pack, pack) == 0)
            return i;
    return -1;
}

int g64_bests_get(const g64_bests *b, int level, const char *pack) {
    int i = pack ? find(b, level, pack) : -1;
    return i >= 0 ? b->e[i].frames : -1;
}

int g64_bests_offer(g64_bests *b, int level, const char *pack, int frames) {
    int i;
    if (level < 0 || level >= G64_PRACTICE_LEVELS || !frames_ok(frames) || !g64_practice_pack_ok(pack))
        return -1;
    i = find(b, level, pack);
    if (i >= 0) {
        if (frames >= b->e[i].frames)
            return 0;
        b->e[i].frames = frames;
        return 1;
    }
    if (b->count >= G64_BESTS_MAX)
        return -1;
    i = b->count++;
    b->e[i].level = level;
    b->e[i].frames = frames;
    snprintf(b->e[i].pack, sizeof b->e[i].pack, "%s", pack);
    return 1;
}

/* ---- Ghosts */

static const char magic[8] = {'G', '6', '4', 'G', 'H', 'O', 'S', 'T'};

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static int ghost_ok(const g64_ghost *g) {
    return g->level >= 0 && g->level < G64_PRACTICE_LEVELS && frames_ok(g->frames) && g->count > 0 &&
           g->count <= G64_PRACTICE_MAX_FRAMES && g64_practice_pack_ok(g->pack);
}

int g64_ghost_parse(const uint8_t *d, size_t len, g64_ghost *out) {
    uint32_t level, frames, count, packLen, k;
    size_t need;
    out->count = 0;
    if (!d || len < G64_GHOST_HEAD || memcmp(d, magic, 8) != 0 || get32(d + 8) != 1)
        return -1;
    level = get32(d + 12);
    frames = get32(d + 16);
    count = get32(d + 20);
    packLen = d[24];
    if (level >= G64_PRACTICE_LEVELS || frames == 0 || frames > G64_PRACTICE_MAX_FRAMES || count == 0 ||
        count > G64_PRACTICE_MAX_FRAMES || packLen >= G64_PRACTICE_PACK)
        return -1;
    need = G64_GHOST_HEAD + packLen + (size_t)count * 12;
    if (len != need)
        return -1;
    memcpy(out->pack, d + G64_GHOST_HEAD, packLen);
    out->pack[packLen] = 0;
    if (strlen(out->pack) != packLen || !g64_practice_pack_ok(out->pack))
        return -1;
    d += G64_GHOST_HEAD + packLen;
    for (k = 0; k < count * 3; k++) {
        uint32_t bits = get32(d + 4 * k);
        float f;
        memcpy(&f, &bits, sizeof f);
        /* A place far outside any level is as wrong as a NaN. */
        if (!isfinite(f) || fabsf(f) > 1.0e6f)
            return -1;
        out->pos[k / 3][k % 3] = f;
    }
    out->level = (int)level;
    out->frames = (int)frames;
    out->count = (int)count;
    return 0;
}

size_t g64_ghost_size(const g64_ghost *g) {
    if (!ghost_ok(g))
        return 0;
    return G64_GHOST_HEAD + strlen(g->pack) + (size_t)g->count * 12;
}

size_t g64_ghost_write(const g64_ghost *g, uint8_t *out, size_t size) {
    size_t need = g64_ghost_size(g), packLen;
    int k;
    if (need == 0 || size < need)
        return 0;
    for (k = 0; k < g->count * 3; k++)
        if (!isfinite(g->pos[k / 3][k % 3]) || fabsf(g->pos[k / 3][k % 3]) > 1.0e6f)
            return 0;
    packLen = strlen(g->pack);
    memcpy(out, magic, 8);
    put32(out + 8, 1);
    put32(out + 12, (uint32_t)g->level);
    put32(out + 16, (uint32_t)g->frames);
    put32(out + 20, (uint32_t)g->count);
    out[24] = (uint8_t)packLen;
    memcpy(out + G64_GHOST_HEAD, g->pack, packLen);
    out += G64_GHOST_HEAD + packLen;
    for (k = 0; k < g->count * 3; k++) {
        uint32_t bits;
        memcpy(&bits, &g->pos[k / 3][k % 3], sizeof bits);
        put32(out + 4 * k, bits);
    }
    return need;
}

uint32_t g64_practice_pack_hash(const char *pack) {
    uint32_t h = 2166136261u;
    for (; pack && *pack; pack++)
        h = (h ^ (unsigned char)*pack) * 16777619u;
    return h;
}

void g64_ghost_name(char *out, size_t size, int level, const char *pack) {
    snprintf(out, size, "practice-ghost-%02d-%08x.bin", level, (unsigned)g64_practice_pack_hash(pack));
}

/* Savestate and recording files. */
static uint32_t crc32_of(const uint8_t *d, size_t n) {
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

static int statefile_values_ok(int kind, int level, size_t stateSize, int count) {
    if (kind != G64_STATEFILE_STATE && kind != G64_STATEFILE_RECORDING)
        return 0;
    if (level < 0 || level >= G64_PRACTICE_LEVELS || stateSize == 0 || stateSize > G64_STATEFILE_MAX_STATE)
        return 0;
    if (kind == G64_STATEFILE_STATE)
        return count == 0;
    return count >= 1 && count <= G64_STATEFILE_INPUTS;
}

size_t g64_statefile_size(size_t stateSize, int count) {
    if (stateSize > G64_STATEFILE_MAX_STATE || count < 0 || count > G64_STATEFILE_INPUTS)
        return 0;
    return G64_STATEFILE_HEAD + stateSize + 4 * (size_t)count;
}

int g64_statefile_parse(const uint8_t *d, size_t len, g64_statefile *out) {
    static const uint8_t magic[8] = {'G', '6', '4', 'P', 'S', 'T', 'A', 'T'};
    uint32_t stateSize, count;
    memset(out, 0, sizeof *out);
    if (len < G64_STATEFILE_HEAD || memcmp(d, magic, 8) != 0 || get32(d + 8) != 1)
        return -1;
    stateSize = get32(d + 20);
    count = get32(d + 24);
    if (get32(d + 12) > 2 || get32(d + 16) >= G64_PRACTICE_LEVELS || count > G64_STATEFILE_INPUTS ||
        !statefile_values_ok((int)get32(d + 12), (int)get32(d + 16), stateSize, (int)count) ||
        len != g64_statefile_size(stateSize, (int)count) ||
        crc32_of(d + G64_STATEFILE_HEAD, len - G64_STATEFILE_HEAD) != get32(d + 32))
        return -1;
    out->kind = (int)get32(d + 12);
    out->level = (int)get32(d + 16);
    out->pack = get32(d + 28);
    out->stateOffset = G64_STATEFILE_HEAD;
    out->stateSize = stateSize;
    out->inputs = (int)count;
    out->inputOffset = G64_STATEFILE_HEAD + stateSize;
    return 0;
}

void g64_statefile_input(const uint8_t *d, const g64_statefile *f, int n, uint16_t *buttons, int8_t *x, int8_t *y) {
    const uint8_t *p;
    if (n < 0 || n >= f->inputs) {
        *buttons = 0;
        *x = *y = 0;
        return;
    }
    p = d + f->inputOffset + 4 * (size_t)n;
    *buttons = (uint16_t)((p[0] | p[1] << 8) & G64_STATEFILE_BUTTONS);
    *x = (int8_t)p[2];
    *y = (int8_t)p[3];
}

size_t g64_statefile_write(int kind, int level, uint32_t pack, const uint8_t *state, size_t stateSize,
                           const uint8_t *inputs, int count, uint8_t *out, size_t size) {
    size_t need;
    if (!statefile_values_ok(kind, level, stateSize, count) || !state || (count > 0 && !inputs))
        return 0;
    need = g64_statefile_size(stateSize, count);
    if (need == 0 || size < need)
        return 0;
    memcpy(out, "G64PSTAT", 8);
    put32(out + 8, 1);
    put32(out + 12, (uint32_t)kind);
    put32(out + 16, (uint32_t)level);
    put32(out + 20, (uint32_t)stateSize);
    put32(out + 24, (uint32_t)count);
    put32(out + 28, pack);
    memcpy(out + G64_STATEFILE_HEAD, state, stateSize);
    if (count > 0)
        memcpy(out + G64_STATEFILE_HEAD + stateSize, inputs, 4 * (size_t)count);
    put32(out + 32, crc32_of(out + G64_STATEFILE_HEAD, need - G64_STATEFILE_HEAD));
    return need;
}
