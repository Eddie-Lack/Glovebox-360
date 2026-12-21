/* Cheats in the online game: the messages and the session events (cheats.h). */
#include "cheats.h"

#include <stdio.h>
#include <string.h>

static void put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}

static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return get16(p) | get16(p + 2) << 16; }

int g64_practice_value_ok(int what, int value) {
    static const int high[G64_PRACTICE_WHATS] = {9, 3, 99, 15, 1, 1, G64_PRACTICE_NOCLIP_SPEEDS, 2, 3,
                                                 G64_PRACTICE_ACTIONS - 1, 2, 2, 77, 7};
    if (what < 0 || what >= G64_PRACTICE_WHATS || value < 0 || value > high[what])
        return 0;
    return what != G64_PRACTICE_HEALTH || value >= 1;
}

int g64_poke_ok(int a, int b, uint32_t address, uint32_t value) {
    int mode = G64_POKE_MODE(a), slot = G64_POKE_SLOT(a), size;
    if (a < 0 || a > 255 || b < 0 || b > 255 || ((a >> 6) & 3) == 3)
        return 0;
    size = G64_POKE_SIZE(a);
    switch (mode) {
    case G64_POKE_CLEAR:
        return size == 1 && b == 0 && address == 0 && value == 0;
    case G64_POKE_CLEAR_ALL:
        return slot == 0 && size == 1 && b == 0 && address == 0 && value == 0;
    case G64_POKE_FLIP_ONCE:
        /* b is the region: a range from address (G64_FLIP_RANGE), or an actor that the game picks. */
        if (slot != 0 || size != 1 || b >= G64_FLIP_REGIONS)
            return 0;
        if (b != G64_FLIP_RANGE)
            return address == 0 && value == 0;
        return value >= 1 && value <= G64_POKE_RANGE && address < G64_POKE_RAM && value <= G64_POKE_RAM - address;
    case G64_POKE_WRITE:
    case G64_POKE_FREEZE:
    case G64_POKE_RANDOM:
    case G64_POKE_FLIP:
        if (address >= G64_POKE_RAM || address % (uint32_t)size != 0 || address > G64_POKE_RAM - (uint32_t)size)
            return 0;
        /* The value fits in the poke's size. */
        if (size < 4 && (value >> (size * 8)) != 0)
            return 0;
        if (mode == G64_POKE_WRITE)
            return slot == 0 && b == 0;
        if (mode == G64_POKE_FREEZE)
            return b == 0;
        return G64_POKE_BITS(b) <= size * 8 && G64_POKE_PERIOD(b) < G64_POKE_PERIODS;
    default:
        return 0;
    }
}

static int valid_msg(const g64_cheat_msg *m) {
    if (m->number == 0 || (m->target >= 16 && m->target != G64_CHEAT_EVERYONE))
        return 0;
    switch (m->op) {
    case G64_CHEAT_SET:
        return m->a < G64_CHEAT_COUNT && m->b <= 1;
    case G64_CHEAT_SEND:
        return (m->a < G64_CHEAT_LEVELS || m->a == G64_CHEAT_HUB) && m->b == 0;
    case G64_CHEAT_HEALTH:
    case G64_CHEAT_CHECKPOINT:
        return m->a == 0 && m->b == 0;
    case G64_CHEAT_OPEN:
        return m->a <= 1 && m->b == 0 && m->target == G64_CHEAT_EVERYONE;
    case G64_CHEAT_RESTART:
        return m->a == 0 && m->b == 0 && m->target != G64_CHEAT_EVERYONE;
    case G64_CHEAT_SAVE_STATE:
    case G64_CHEAT_LOAD_STATE:
        return m->a < G64_PRACTICE_SLOTS && m->b == 0 && m->target != G64_CHEAT_EVERYONE;
    case G64_CHEAT_RNG:
        return m->a < G64_RNG_ASK_ACTIONS && m->b == 0 && m->target != G64_CHEAT_EVERYONE;
    case G64_CHEAT_PRACTICE:
        return g64_practice_value_ok(m->a, m->b) && m->target != G64_CHEAT_EVERYONE;
    case G64_CHEAT_SAVE_AT:
    case G64_CHEAT_LOAD_AT:
        return (m->a & 15) < G64_PRACTICE_SLOTS && m->target != G64_CHEAT_EVERYONE;
    case G64_CHEAT_POKE:
        return g64_poke_ok(m->a, m->b, m->address, m->value) && m->target != G64_CHEAT_EVERYONE;
    default:
        return 0;
    }
}

int g64_parse_cheat(const uint8_t *d, size_t len, g64_cheat_msg *out) {
    g64_cheat_msg m;
    if (!d || len < G64_CHEAT_MSG_SIZE || d[0] != G64_IMSG_CHEAT)
        return -1;
    /* A poke has the longer message; every other op the short one. */
    if (len != (d[2] == G64_CHEAT_POKE ? G64_CHEAT_POKE_MSG_SIZE : G64_CHEAT_MSG_SIZE))
        return -1;
    m.number = d[1];
    m.op = d[2];
    m.target = d[3];
    m.a = d[4];
    m.b = d[5];
    m.address = m.op == G64_CHEAT_POKE ? get32(d + 6) : 0;
    m.value = m.op == G64_CHEAT_POKE ? get32(d + 10) : 0;
    if (!valid_msg(&m))
        return -1;
    *out = m;
    return 0;
}

size_t g64_write_cheat(uint8_t *d, const g64_cheat_msg *m) {
    d[0] = G64_IMSG_CHEAT;
    d[1] = m->number;
    d[2] = m->op;
    d[3] = m->target;
    d[4] = m->a;
    d[5] = m->b;
    if (m->op != G64_CHEAT_POKE)
        return G64_CHEAT_MSG_SIZE;
    put32(d + 6, m->address);
    put32(d + 10, m->value);
    return G64_CHEAT_POKE_MSG_SIZE;
}

int g64_parse_cheat_ack(const uint8_t *d, size_t len, uint8_t *number) {
    if (!d || len != G64_CHEAT_ACK_SIZE || d[0] != G64_IMSG_CHEATACK || d[1] == 0)
        return -1;
    *number = d[1];
    return 0;
}

size_t g64_write_cheat_ack(uint8_t *d, uint8_t number) {
    d[0] = G64_IMSG_CHEATACK;
    d[1] = number;
    return G64_CHEAT_ACK_SIZE;
}

static int valid_event(const g64_cheat_event *e) {
    switch (e->op) {
    case G64_CHEAT_STATE:
        return e->players == 0 && e->a <= 1 && e->b == 0 && (e->mask & ~G64_CHEAT_HELD) == 0;
    case G64_CHEAT_SET:
        return e->players != 0 && e->a < G64_CHEAT_COUNT && e->b <= 1 && e->mask == 0;
    case G64_CHEAT_SEND:
        /* Levels 0 to 47 and worlds 0 to 6, as a move may name them (imsg.h). */
        return e->players != 0 && e->a < 48 && e->b < 7 && e->mask == 0;
    case G64_CHEAT_HEALTH:
    case G64_CHEAT_CHECKPOINT:
        return e->players != 0 && e->a == 0 && e->b == 0 && e->mask == 0;
    case G64_CHEAT_SAVE_STATE:
    case G64_CHEAT_LOAD_STATE:
        /* One player. */
        return e->players != 0 && (e->players & (e->players - 1)) == 0 && e->a < G64_PRACTICE_SLOTS && e->b == 0 &&
               e->mask == 0;
    case G64_CHEAT_RNG:
        /* One player. A request's action has no seed; the host's rule has a mode and any seed. */
        if (e->players == 0 || (e->players & (e->players - 1)) != 0)
            return 0;
        if (e->a == G64_RNG_RULE_ACTION)
            return e->b < G64_RNG_RULE_MODES;
        return e->a < G64_RNG_ASK_ACTIONS && e->b == 0 && e->mask == 0;
    case G64_CHEAT_PRACTICE:
        return e->players != 0 && (e->players & (e->players - 1)) == 0 && g64_practice_value_ok(e->a, e->b) &&
               e->mask == 0;
    case G64_CHEAT_POKE:
        return e->players != 0 && (e->players & (e->players - 1)) == 0 &&
               g64_poke_ok(e->a, e->b, e->address, e->mask);
    default:
        return 0;
    }
}

int g64_parse_cheat_event(const uint8_t *d, size_t len, g64_cheat_event *out) {
    g64_cheat_event e;
    if (!d || len < G64_CHEAT_EVENT_SIZE || d[0] != G64_EVENT_CHEAT)
        return -1;
    if (len != (d[1] == G64_CHEAT_POKE ? G64_CHEAT_POKE_EVENT_SIZE : G64_CHEAT_EVENT_SIZE))
        return -1;
    e.op = d[1];
    e.players = (uint16_t)get16(d + 2);
    e.a = d[4];
    e.b = d[5];
    e.mask = get32(d + 6);
    e.address = e.op == G64_CHEAT_POKE ? get32(d + 10) : 0;
    if (!valid_event(&e))
        return -1;
    *out = e;
    return 0;
}

size_t g64_write_cheat_event(uint8_t *d, const g64_cheat_event *e) {
    d[0] = G64_EVENT_CHEAT;
    d[1] = e->op;
    put16(d + 2, e->players);
    d[4] = e->a;
    d[5] = e->b;
    put32(d + 6, e->mask);
    if (e->op != G64_CHEAT_POKE)
        return G64_CHEAT_EVENT_SIZE;
    put32(d + 10, e->address);
    return G64_CHEAT_POKE_EVENT_SIZE;
}

int g64_cheat_allowed(int from, int open, const g64_cheat_msg *m) {
    if (from == 0)
        return 1;
    return open && m->op != G64_CHEAT_OPEN;
}

int g64_cheat_queue_room(const g64_cheat_queue *q, int from) {
    int i, mine = 0;
    if (from < 0 || from >= 16 || q->count < 0 || q->count >= G64_CHEAT_QUEUE)
        return 0;
    for (i = 0; i < q->count; i++)
        mine += q->from[i] == from;
    return mine < G64_CHEAT_PER_PLAYER;
}

int g64_cheat_queue_push(g64_cheat_queue *q, int from, const g64_cheat_event *e) {
    if (!g64_cheat_queue_room(q, from))
        return -1;
    q->e[q->count] = *e;
    q->from[q->count++] = (uint8_t)from;
    return 0;
}

int g64_cheat_queue_pop(g64_cheat_queue *q, g64_cheat_event *out) {
    if (q->count <= 0)
        return -1;
    *out = q->e[0];
    q->count--;
    memmove(q->e, q->e + 1, sizeof q->e[0] * (size_t)q->count);
    memmove(q->from, q->from + 1, sizeof q->from[0] * (size_t)q->count);
    return 0;
}

/* The map scaler's limits (scale.h): every axis from 25 to 300 hundredths. */
#define NOTE_SCALE_LO 25
#define NOTE_SCALE_HI 300

static int valid_note(const g64_cheat_note *n) {
    if (n->player >= 16 || (n->target >= 16 && n->target != G64_CHEAT_EVERYONE))
        return 0;
    if (n->op != G64_CHEAT_NOTE_SCALE && (n->x || n->y || n->z))
        return 0;
    switch (n->op) {
    case G64_CHEAT_SET:
        return n->a < G64_CHEAT_COUNT && n->b <= 1;
    case G64_CHEAT_SEND:
        return n->a < G64_CHEAT_LEVELS && n->b == 0;
    case G64_CHEAT_HEALTH:
    case G64_CHEAT_CHECKPOINT:
        return n->a == 0 && n->b == 0;
    case G64_CHEAT_NOTE_SCALE:
        return n->target == G64_CHEAT_EVERYONE && n->a == 0 && n->b == 0 && n->x >= NOTE_SCALE_LO &&
               n->x <= NOTE_SCALE_HI && n->y >= NOTE_SCALE_LO && n->y <= NOTE_SCALE_HI && n->z >= NOTE_SCALE_LO &&
               n->z <= NOTE_SCALE_HI;
    default:
        return 0;
    }
}

int g64_parse_cheat_note(const uint8_t *d, size_t len, g64_cheat_note *out) {
    g64_cheat_note n;
    if (!d || len != G64_CHEAT_NOTE_SIZE || d[0] != G64_IMSG_CHEATNOTE)
        return -1;
    n.number = d[1];
    n.player = d[2];
    n.op = d[3];
    n.target = d[4];
    n.a = d[5];
    n.b = d[6];
    n.x = (uint16_t)get16(d + 7);
    n.y = (uint16_t)get16(d + 9);
    n.z = (uint16_t)get16(d + 11);
    if (!valid_note(&n))
        return -1;
    *out = n;
    return 0;
}

size_t g64_write_cheat_note(uint8_t *d, const g64_cheat_note *n) {
    d[0] = G64_IMSG_CHEATNOTE;
    d[1] = n->number;
    d[2] = n->player;
    d[3] = n->op;
    d[4] = n->target;
    d[5] = n->a;
    d[6] = n->b;
    put16(d + 7, n->x);
    put16(d + 9, n->y);
    put16(d + 11, n->z);
    return G64_CHEAT_NOTE_SIZE;
}

/* A name from a callback, or "" for none. */
static const char *name_of(g64_cheat_name_fn fn, int n) {
    const char *s = fn ? fn(n) : NULL;
    return s ? s : "";
}

/* Copies s into out in capitals. */
static void upper_copy(char *out, size_t size, const char *s) {
    size_t i;
    for (i = 0; i + 1 < size && s[i]; i++)
        out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 'a' + 'A') : s[i];
    if (size > 0)
        out[i] = 0;
}

int g64_cheat_note_text(char *out, size_t size, const g64_cheat_note *n, g64_cheat_name_fn player,
                        g64_cheat_name_fn cheat, g64_cheat_name_fn level) {
    char what[64], whom[40] = "";
    const char *off = "";
    int perPlayer = 0;
    if (!out || size == 0)
        return -1;
    out[0] = 0;
    if (!n || !valid_note(n))
        return -1;
    switch (n->op) {
    case G64_CHEAT_SET:
        /* The names of the Cheats window: its boxes at the top, then the game's list. */
        if (n->a == 6)
            snprintf(what, sizeof what, "INFINITE HEALTH");
        else if (n->a == G64_CHEAT_PORTALS || n->a == G64_CHEAT_LEVELS_OPEN)
            snprintf(what, sizeof what, "UNLOCK ALL LEVELS");
        else
            upper_copy(what, sizeof what, name_of(cheat, n->a));
        /* ALL CHEATS OFF! and the camera turns act once. The others are boxes, on or off. */
        if (n->a != G64_CHEAT_ALL_OFF && n->a != 11 && n->a != 12 && !n->b)
            off = " OFF";
        /* The spells and the camera turns are for the chosen player. */
        perPlayer = (n->a >= 14 && n->a <= 20) || n->a == 11 || n->a == 12;
        break;
    case G64_CHEAT_HEALTH:
        snprintf(what, sizeof what, "REFILL HEALTH");
        perPlayer = 1;
        break;
    case G64_CHEAT_CHECKPOINT:
        snprintf(what, sizeof what, "BACK TO CHECKPOINT");
        perPlayer = 1;
        break;
    case G64_CHEAT_SEND: {
        char lv[40];
        upper_copy(lv, sizeof lv, name_of(level, n->a));
        snprintf(what, sizeof what, "GO TO %s", lv[0] ? lv : "?");
        perPlayer = 1;
        break;
    }
    case G64_CHEAT_NOTE_SCALE:
        snprintf(what, sizeof what, "SCALE %u/%u/%u", (unsigned)n->x, (unsigned)n->y, (unsigned)n->z);
        break;
    default:
        return -1;
    }
    if (!what[0])
        return -1;
    if (perPlayer && n->target == G64_CHEAT_EVERYONE)
        snprintf(whom, sizeof whom, " (EVERYONE)");
    else if (perPlayer && n->target != n->player)
        snprintf(whom, sizeof whom, " (%.32s)", name_of(player, n->target));
    snprintf(out, size, "%.32s: %s%s%s", name_of(player, n->player), what, off, whom);
    return 0;
}
