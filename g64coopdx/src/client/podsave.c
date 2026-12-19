/* Glod's save file (podsave.h). */
#include "podsave.h"

#include <string.h>

/* A slot's bytes in version 2 (version 1 ends before the bags):
 *   0    used (1)            1    name (12)           13   money (u32)        17   open racers (u32)
 *   21   racer (1)           22   parts: grade and condition for each line (14)
 *   36   helpers (1)         37   best places: 4 difficulties of 8 circuits (32)
 *   69   difficulty, circuit, race, split (4)          73   points (24)        97   last places (24)
 *   121  junkyard seed (u32) 125  junkyard sold (1)   126  best times (43 x u16)
 *   212  best times' racers (43)                        255  codes (u32)        259  camera, units, map (3)
 *   262  the circuit's bags (1) */
#define START_MONEY 400

static uint32_t fnv(const uint8_t *d, size_t n) {
    uint32_t h = 2166136261u;
    size_t k;
    for (k = 0; k < n; k++)
        h = (h ^ d[k]) * 16777619u;
    return h;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int name_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
}

void g64_podsave_new(G64PodSlot *s, const char *name) {
    int k, n = 0;
    memset(s, 0, sizeof *s);
    s->used = 1;
    for (k = 0; name != NULL && name[k] && n < G64_PODSAVE_NAME; k++) {
        char c = name[k];
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        if (name_char(c))
            s->name[n++] = c;
    }
    s->name[n] = 0;
    s->money = START_MONEY;
    s->open = g64pr_open_mask();
    for (k = 0; k < G64PE_LINES; k++)
        s->parts[k].grade = 1, s->parts[k].cond = 100;
    s->split = G64PE_SHARE;
}

int g64_podsave_valid(const G64PodSlot *s) {
    int k, d;
    size_t n = strlen(s->name);
    if (!s->used)
        return 1;
    if (s->used != 1 || n > G64_PODSAVE_NAME)
        return 0;
    for (k = 0; k < (int)n; k++)
        if (!name_char(s->name[k]))
            return 0;
    if (s->money < 0 || s->money > G64_PODSAVE_MONEY_MAX || s->open >= (1u << G64PR_RACERS))
        return 0;
    if (s->racer < 0 || s->racer >= G64PR_RACERS || !(s->open & (1u << s->racer)))
        return 0;
    for (k = 0; k < G64PE_LINES; k++)
        if (s->parts[k].grade < 1 || s->parts[k].grade > G64PE_GRADES || s->parts[k].cond < 0 ||
            s->parts[k].cond > 100)
            return 0;
    if (s->helpers < 0 || s->helpers > G64PE_HELPERS)
        return 0;
    for (d = 0; d < G64PE_DIFFS; d++)
        for (k = 0; k < G64PE_CIRCUITS; k++)
            if (s->progress.best[d][k] < 0 || s->progress.best[d][k] > G64PE_RACERS)
                return 0;
    if (s->diff < 0 || s->diff >= G64PE_DIFFS || s->circuit < 0 || s->circuit >= G64PE_CIRCUITS || s->race < 0 ||
        s->race >= g64pe_races(s->circuit) || s->split < 0 || s->split >= G64PE_SPLITS)
        return 0;
    for (k = 0; k < G64PR_RACERS; k++)
        if (s->points[k] < 0 || s->points[k] > 200 || s->last[k] < 0 || s->last[k] > G64PE_RACERS)
            return 0;
    if (s->junkSold >= (1u << G64PE_JUNK))
        return 0;
    for (k = 0; k < G64PE_LEVELS; k++)
        if (s->best[k] < 0 || s->best[k] > G64_PODSAVE_TIME_MAX || s->bestRacer[k] < 0 ||
            s->bestRacer[k] >= G64PR_RACERS || (s->best[k] == 0 && s->bestRacer[k] != 0))
            return 0;
    if (s->camera < 0 || s->camera > 1 || s->units < 0 || s->units > 1 || s->map < 0 || s->map > 2)
        return 0;
    if (s->bags >= (1u << G64PE_RACES_MAX))
        return 0;
    return 1;
}

static void put_slot(const G64PodSlot *s, uint8_t *b) {
    int k, d;
    memset(b, 0, G64_PODSAVE_SLOT);
    if (!s->used || !g64_podsave_valid(s))
        return;
    b[0] = 1;
    memcpy(b + 1, s->name, strlen(s->name));
    put32(b + 13, (uint32_t)s->money);
    put32(b + 17, s->open);
    b[21] = (uint8_t)s->racer;
    for (k = 0; k < G64PE_LINES; k++)
        b[22 + k * 2] = (uint8_t)s->parts[k].grade, b[23 + k * 2] = (uint8_t)s->parts[k].cond;
    b[36] = (uint8_t)s->helpers;
    for (d = 0; d < G64PE_DIFFS; d++)
        for (k = 0; k < G64PE_CIRCUITS; k++)
            b[37 + d * G64PE_CIRCUITS + k] = (uint8_t)s->progress.best[d][k];
    b[69] = (uint8_t)s->diff, b[70] = (uint8_t)s->circuit, b[71] = (uint8_t)s->race, b[72] = (uint8_t)s->split;
    for (k = 0; k < G64PR_RACERS; k++)
        b[73 + k] = (uint8_t)s->points[k], b[97 + k] = (uint8_t)s->last[k];
    put32(b + 121, s->junkSeed);
    b[125] = (uint8_t)s->junkSold;
    for (k = 0; k < G64PE_LEVELS; k++) {
        b[126 + k * 2] = (uint8_t)s->best[k], b[127 + k * 2] = (uint8_t)(s->best[k] >> 8);
        b[212 + k] = (uint8_t)s->bestRacer[k];
    }
    put32(b + 255, s->codes);
    b[259] = (uint8_t)s->camera, b[260] = (uint8_t)s->units, b[261] = (uint8_t)s->map;
    b[262] = (uint8_t)s->bags;
}

/* A slot from its bytes. 0 when it is empty or any value is out of range. */
static int get_slot(const uint8_t *b, size_t len, G64PodSlot *s) {
    int k, d, ended = 0;
    memset(s, 0, sizeof *s);
    if (b[0] != 1)
        return 0;
    s->used = 1;
    for (k = 0; k < G64_PODSAVE_NAME; k++) {
        char c = (char)b[1 + k];
        if (c == 0)
            ended = 1;
        else if (ended)
            return 0; /* bytes after the name's end must be 0 */
        else
            s->name[k] = c;
    }
    s->money = (int32_t)(get32(b + 13) & 0x7FFFFFFFu);
    if (get32(b + 13) > G64_PODSAVE_MONEY_MAX)
        return 0;
    s->open = get32(b + 17);
    s->racer = b[21];
    for (k = 0; k < G64PE_LINES; k++)
        s->parts[k].grade = b[22 + k * 2], s->parts[k].cond = b[23 + k * 2];
    s->helpers = b[36];
    for (d = 0; d < G64PE_DIFFS; d++)
        for (k = 0; k < G64PE_CIRCUITS; k++)
            s->progress.best[d][k] = b[37 + d * G64PE_CIRCUITS + k];
    s->diff = b[69], s->circuit = b[70], s->race = b[71], s->split = b[72];
    for (k = 0; k < G64PR_RACERS; k++)
        s->points[k] = b[73 + k], s->last[k] = b[97 + k];
    s->junkSeed = get32(b + 121);
    s->junkSold = b[125];
    for (k = 0; k < G64PE_LEVELS; k++) {
        s->best[k] = b[126 + k * 2] | b[127 + k * 2] << 8;
        s->bestRacer[k] = b[212 + k];
    }
    s->codes = get32(b + 255);
    s->camera = b[259], s->units = b[260], s->map = b[261];
    s->bags = len > G64_PODSAVE_SLOT_V1 ? b[262] : 0;
    /* A file from before the circuits grew shorter may hold a race past its circuit's last. The circuit starts
       again: the money, the parts and the best places stay. */
    if (s->circuit >= 0 && s->circuit < G64PE_CIRCUITS && s->race >= g64pe_races(s->circuit) &&
        s->race < G64PE_RACES_MAX) {
        s->race = 0;
        s->bags = 0;
        for (k = 0; k < G64PR_RACERS; k++)
            s->points[k] = 0, s->last[k] = 0;
    }
    return g64_podsave_valid(s);
}

size_t g64_podsave_write(const G64PodSlot slots[G64_PODSAVE_SLOTS], uint8_t *out, size_t max) {
    int k;
    if (max < G64_PODSAVE_SIZE)
        return 0;
    memcpy(out, "GLOD", 4);
    out[4] = 2, out[5] = 0, out[6] = G64_PODSAVE_SLOTS, out[7] = 0;
    for (k = 0; k < G64_PODSAVE_SLOTS; k++) {
        uint8_t *p = out + 8 + k * (8 + G64_PODSAVE_SLOT);
        put_slot(&slots[k], p + 8);
        put32(p, G64_PODSAVE_SLOT);
        put32(p + 4, fnv(p + 8, G64_PODSAVE_SLOT));
    }
    return G64_PODSAVE_SIZE;
}

int g64_podsave_read(const uint8_t *data, size_t size, G64PodSlot slots[G64_PODSAVE_SLOTS]) {
    size_t at = 8;
    int k, used = 0, count, version;
    for (k = 0; k < G64_PODSAVE_SLOTS; k++)
        memset(&slots[k], 0, sizeof slots[k]);
    if (data == NULL || size < 8 || memcmp(data, "GLOD", 4) != 0 || data[4] < 1 || data[4] > 2 || data[5] != 0)
        return 0;
    version = data[4];
    count = data[6] | data[7] << 8;
    for (k = 0; k < count && k < G64_PODSAVE_SLOTS; k++) {
        uint32_t len, sum;
        if (size - at < 8)
            break;
        len = get32(data + at);
        sum = get32(data + at + 4);
        if (len > size - at - 8)
            break;
        if (len == (version == 1 ? G64_PODSAVE_SLOT_V1 : G64_PODSAVE_SLOT) && fnv(data + at + 8, len) == sum &&
            get_slot(data + at + 8, len, &slots[k]))
            used++;
        else
            memset(&slots[k], 0, sizeof slots[k]);
        at += 8 + len;
    }
    return used;
}
