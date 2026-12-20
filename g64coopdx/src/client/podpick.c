/* Glod online: a player's pick, its messages and the session event (podpick.h). */
#include "podpick.h"

#include <string.h>

void g64_podpick_none(g64_podpick *p) {
    int k;
    p->racer = G64_PODPICK_NONE;
    for (k = 0; k < G64_PODPICK_PARTS; k++) {
        p->grade[k] = 1;
        p->cond[k] = 100;
    }
}

void g64_podpick_stock(g64_podpick *p) {
    g64_podpick_none(p);
    p->racer = 0;
}

static int valid(const g64_podpick *p) {
    int k;
    if (p->racer >= G64_PODPICK_RACERS)
        return 0;
    for (k = 0; k < G64_PODPICK_PARTS; k++)
        if (p->grade[k] < 1 || p->grade[k] > G64_PODPICK_GRADES || p->cond[k] > 100)
            return 0;
    return 1;
}

int g64_podpick_check(g64_podpick *p) {
    if (valid(p))
        return G64_PODPICK_TAKEN;
    g64_podpick_stock(p);
    return G64_PODPICK_STOCK;
}

int g64_podpick_same(const g64_podpick *a, const g64_podpick *b) {
    return a->racer == b->racer && memcmp(a->grade, b->grade, sizeof a->grade) == 0 &&
           memcmp(a->cond, b->cond, sizeof a->cond) == 0;
}

int g64_parse_podpick(const uint8_t *d, size_t len, g64_podpick_msg *out) {
    g64_podpick_msg m;
    if (!d || len != G64_PODPICK_MSG_SIZE || d[0] != G64_IMSG_PODPICK || d[1] == 0)
        return -1;
    m.number = d[1];
    m.pick.racer = d[2];
    memcpy(m.pick.grade, d + 3, G64_PODPICK_PARTS);
    memcpy(m.pick.cond, d + 3 + G64_PODPICK_PARTS, G64_PODPICK_PARTS);
    *out = m;
    return 0;
}

size_t g64_write_podpick(uint8_t *d, const g64_podpick_msg *m) {
    d[0] = G64_IMSG_PODPICK;
    d[1] = m->number;
    d[2] = m->pick.racer;
    memcpy(d + 3, m->pick.grade, G64_PODPICK_PARTS);
    memcpy(d + 3 + G64_PODPICK_PARTS, m->pick.cond, G64_PODPICK_PARTS);
    return G64_PODPICK_MSG_SIZE;
}

int g64_parse_podpick_ack(const uint8_t *d, size_t len, uint8_t *number, uint8_t *result) {
    if (!d || len != G64_PODPICK_ACK_SIZE || d[0] != G64_IMSG_PODPICKACK || d[1] == 0 || d[2] > G64_PODPICK_STOCK)
        return -1;
    *number = d[1];
    *result = d[2];
    return 0;
}

size_t g64_write_podpick_ack(uint8_t *d, uint8_t number, uint8_t result) {
    d[0] = G64_IMSG_PODPICKACK;
    d[1] = number;
    d[2] = result;
    return G64_PODPICK_ACK_SIZE;
}

/* The parts' 70 bits in 9 bytes, each byte's lowest bit first. */
static void put_bits(uint8_t *out, unsigned at, unsigned v, unsigned n) {
    unsigned i;
    for (i = 0; i < n; i++, at++)
        if ((v >> i) & 1u)
            out[at / 8] |= (uint8_t)(1u << (at % 8));
}

static unsigned get_bits(const uint8_t *in, unsigned at, unsigned n) {
    unsigned i, v = 0;
    for (i = 0; i < n; i++, at++)
        v |= (unsigned)((in[at / 8] >> (at % 8)) & 1u) << i;
    return v;
}

int g64_parse_podpick_event(const uint8_t *d, size_t len, int *player, g64_podpick *out) {
    g64_podpick p;
    int k;
    if (!d || len != G64_PODPICK_EVENT_SIZE || d[0] != G64_EVENT_PODPICK || d[1] >= 16)
        return -1;
    /* The last byte's two high bits are past the parts: they must be 0. */
    if (d[11] & 0xC0)
        return -1;
    p.racer = d[2];
    for (k = 0; k < G64_PODPICK_PARTS; k++) {
        p.grade[k] = (uint8_t)get_bits(d + 3, (unsigned)k * 10, 3);
        p.cond[k] = (uint8_t)get_bits(d + 3, (unsigned)k * 10 + 3, 7);
    }
    if (p.racer != G64_PODPICK_NONE && !valid(&p))
        return -1;
    if (p.racer == G64_PODPICK_NONE) {
        g64_podpick none;
        g64_podpick_none(&none);
        if (!g64_podpick_same(&p, &none))
            return -1;
    }
    *player = d[1];
    *out = p;
    return 0;
}

size_t g64_write_podpick_event(uint8_t *d, int player, const g64_podpick *p) {
    int k;
    d[0] = G64_EVENT_PODPICK;
    d[1] = (uint8_t)player;
    d[2] = p->racer;
    memset(d + 3, 0, 9);
    for (k = 0; k < G64_PODPICK_PARTS; k++) {
        put_bits(d + 3, (unsigned)k * 10, p->grade[k] & 7u, 3);
        put_bits(d + 3, (unsigned)k * 10 + 3, p->cond[k] & 127u, 7);
    }
    return G64_PODPICK_EVENT_SIZE;
}
