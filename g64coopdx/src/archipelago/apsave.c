/* The Archipelago save (apsave.h). */
#include "apsave.h"

#include <stdio.h>
#include <string.h>

#include <zlib.h>

static const uint8_t MAGIC[8] = {'G', '6', '4', 'A', 'P', 'S', 'V', '1'};

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ap_save_write(const ApSave *s, uint8_t *out, size_t cap) {
    const char *texts[3] = {s->seed, s->slot, s->server};
    size_t at = 0;
    int k;
    if (cap < AP_SAVE_MAX)
        return -1;
    memcpy(out, MAGIC, 8);
    put32(out + 8, 1);
    at = 12;
    for (k = 0; k < 3; k++) {
        size_t n = strnlen(texts[k], AP_SAVE_TEXT + 1);
        if (n > AP_SAVE_TEXT)
            return -1;
        out[at] = (uint8_t)n;
        out[at + 1] = (uint8_t)(n >> 8);
        memcpy(out + at + 2, texts[k], n);
        at += 2 + n;
    }
    put32(out + at, s->itemsApplied);
    at += 4;
    out[at++] = s->goal ? 1 : 0;
    memcpy(out + at, s->checked, sizeof s->checked);
    at += sizeof s->checked;
    put32(out + at, (uint32_t)crc32(0L, out, (uInt)at));
    return (int)(at + 4);
}

int ap_save_read(ApSave *s, const uint8_t *in, size_t len) {
    char *texts[3];
    size_t at;
    int k;
    memset(s, 0, sizeof *s);
    texts[0] = s->seed;
    texts[1] = s->slot;
    texts[2] = s->server;
    if (len < 12 + 3 * 2 + 4 + 1 + sizeof s->checked + 4 || len > AP_SAVE_MAX)
        return -1;
    if (memcmp(in, MAGIC, 8) != 0 || get32(in + 8) != 1)
        return -1;
    if (get32(in + len - 4) != (uint32_t)crc32(0L, in, (uInt)(len - 4)))
        return -1;
    at = 12;
    for (k = 0; k < 3; k++) {
        size_t n, i;
        if (len - 4 - at < 2)
            return -1;
        n = (size_t)in[at] | (size_t)in[at + 1] << 8;
        if (n > AP_SAVE_TEXT || len - 4 - at - 2 < n)
            return -1;
        for (i = 0; i < n; i++)
            if (in[at + 2 + i] == 0)
                return -1;
        memcpy(texts[k], in + at + 2, n);
        texts[k][n] = 0;
        at += 2 + n;
    }
    if (len - 4 - at != 4 + 1 + sizeof s->checked)
        return -1;
    s->itemsApplied = get32(in + at);
    if (s->itemsApplied > AP_MAX_ITEMS)
        return -1;
    at += 4;
    if (in[at] > 1)
        return -1;
    s->goal = in[at++];
    memcpy(s->checked, in + at, sizeof s->checked);
    return 0;
}

int ap_save_name(const char *seed, const char *slot, char *out, size_t cap) {
    char clean[33];
    size_t n = 0;
    uint32_t h = 2166136261u;
    const char *p;
    int w;
    for (p = seed; *p && n < 32; p++)
        if ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))
            clean[n++] = *p;
    clean[n] = 0;
    for (p = seed; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    h = (h ^ 0xFF) * 16777619u;
    for (p = slot; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    w = snprintf(out, cap, "%s-%08x", clean, h);
    return w > 0 && (size_t)w < cap ? 0 : -1;
}
