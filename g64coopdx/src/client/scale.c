/* The map scaler: the chat command, the messages and the session event (scale.h). */
#include "scale.h"

#include <stdio.h>
#include <string.h>

static void put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

uint16_t g64_scale_clamp(long v) {
    return (uint16_t)(v < G64_SCALE_LO ? G64_SCALE_LO : v > G64_SCALE_HI ? G64_SCALE_HI : v);
}

static int in_range(uint16_t v) { return v >= G64_SCALE_LO && v <= G64_SCALE_HI; }

/* One value of the command at *p: digits, then at most two decimals. Returns hundredths, or -1. */
static long read_value(const char **p) {
    const char *s = *p;
    long v = 0;
    int digits = 0, decimals = 0;
    while (*s >= '0' && *s <= '9') {
        if (++digits > 4)
            return -1;
        v = v * 10 + (*s++ - '0');
    }
    v *= 100;
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') {
            if (++decimals > 2)
                return -1;
            v += (*s++ - '0') * (decimals == 1 ? 10 : 1);
        }
    }
    if (digits == 0 && decimals == 0)
        return -1;
    *p = s;
    return v;
}

int g64_scale_command(const char *line, uint16_t out[3]) {
    static const char word[] = "/scale";
    const char *p = line;
    long v[3];
    int n = 0, i;
    if (!line)
        return 0;
    for (i = 0; word[i]; i++)
        if ((p[i] | 0x20) != word[i] && p[i] != word[i])
            return 0;
    p += i;
    if (*p != 0 && *p != ' ')
        return 0;
    while (*p == ' ')
        p++;
    if ((p[0] == 'r' || p[0] == 'R') && (p[1] == 0 || p[1] == ' ')) {
        p++;
        v[0] = v[1] = v[2] = G64_SCALE_ONE;
        n = 3;
    } else {
        for (;;) {
            if ((v[n] = read_value(&p)) < 0)
                return -1;
            n++;
            if (*p != '/' || n == 3)
                break;
            p++;
        }
        if (n == 1)
            v[1] = v[2] = v[0];
        else if (n != 3)
            return -1;
    }
    while (*p == ' ')
        p++;
    if (*p != 0)
        return -1;
    for (i = 0; i < 3; i++)
        out[i] = g64_scale_clamp(v[i]);
    return 1;
}

size_t g64_scale_format(char *out, size_t size, const uint16_t s[3]) {
    size_t used = 0;
    int i;
    if (!out || size == 0)
        return 0;
    out[0] = 0;
    for (i = 0; i < 3; i++) {
        char part[16];
        unsigned whole = s[i] / 100u, frac = s[i] % 100u;
        int n;
        if (frac == 0)
            n = snprintf(part, sizeof part, "%s%u", i ? "/" : "", whole);
        else if (frac % 10 == 0)
            n = snprintf(part, sizeof part, "%s%u.%u", i ? "/" : "", whole, frac / 10);
        else
            n = snprintf(part, sizeof part, "%s%u.%02u", i ? "/" : "", whole, frac);
        if (n < 0 || used + (size_t)n >= size)
            break;
        memcpy(out + used, part, (size_t)n + 1);
        used += (size_t)n;
    }
    return used;
}

int g64_scale_allowed(int from, int open) { return from == 0 || (from > 0 && open); }

int g64_parse_scale(const uint8_t *d, size_t len, g64_scale_msg *out) {
    g64_scale_msg m;
    int i;
    if (!d || len != G64_SCALE_MSG_SIZE || d[0] != G64_IMSG_SCALE || d[1] == 0)
        return -1;
    m.number = d[1];
    /* The values come from a player: each is clamped to what the game takes. */
    for (i = 0; i < 3; i++)
        m.s[i] = g64_scale_clamp(get16(d + 2 + 2 * i));
    *out = m;
    return 0;
}

size_t g64_write_scale(uint8_t *d, const g64_scale_msg *m) {
    int i;
    d[0] = G64_IMSG_SCALE;
    d[1] = m->number;
    for (i = 0; i < 3; i++)
        put16(d + 2 + 2 * i, m->s[i]);
    return G64_SCALE_MSG_SIZE;
}

int g64_parse_scale_ack(const uint8_t *d, size_t len, uint8_t *number, uint8_t *result) {
    if (!d || len != G64_SCALE_ACK_SIZE || d[0] != G64_IMSG_SCALEACK || d[1] == 0 || d[2] > G64_SCALE_REFUSED)
        return -1;
    *number = d[1];
    *result = d[2];
    return 0;
}

size_t g64_write_scale_ack(uint8_t *d, uint8_t number, uint8_t result) {
    d[0] = G64_IMSG_SCALEACK;
    d[1] = number;
    d[2] = result;
    return G64_SCALE_ACK_SIZE;
}

int g64_parse_scale_event(const uint8_t *d, size_t len, g64_scale_event *out) {
    g64_scale_event e;
    int i;
    if (!d || len != G64_SCALE_EVENT_SIZE || d[0] != G64_EVENT_SCALE)
        return -1;
    e.players = get16(d + 1);
    e.level = d[3];
    e.world = d[4];
    /* Levels 0 to 47 and worlds 0 to 6, as a move may name them (imsg.h). */
    if (e.players == 0 || e.level >= 48 || e.world >= 7)
        return -1;
    for (i = 0; i < 3; i++) {
        e.s[i] = get16(d + 5 + 2 * i);
        if (!in_range(e.s[i]))
            return -1;
    }
    *out = e;
    return 0;
}

size_t g64_write_scale_event(uint8_t *d, const g64_scale_event *e) {
    int i;
    d[0] = G64_EVENT_SCALE;
    put16(d + 1, e->players);
    d[3] = e->level;
    d[4] = e->world;
    for (i = 0; i < 3; i++)
        put16(d + 5 + 2 * i, e->s[i]);
    return G64_SCALE_EVENT_SIZE;
}
