/* g64coopdx: a pack's options, read from its script's text (packopts.h). */
#include "packopts.h"

#include <string.h>

typedef struct {
    const char *p, *end;
} cursor;

static void skip_space(cursor *c) {
    while (c->p < c->end && (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r'))
        c->p++;
}

static int take(cursor *c, char ch) {
    skip_space(c);
    if (c->p < c->end && *c->p == ch) {
        c->p++;
        return 1;
    }
    return 0;
}

/* A whole number with an optional minus sign, within G64_OPTION_LIMIT. */
static int number(cursor *c, int *out) {
    long v = 0;
    int neg = 0, digits = 0;
    skip_space(c);
    if (c->p < c->end && *c->p == '-') {
        neg = 1;
        c->p++;
    }
    while (c->p < c->end && *c->p >= '0' && *c->p <= '9') {
        v = v * 10 + (*c->p - '0');
        if (v > G64_OPTION_LIMIT)
            return 0;
        c->p++;
        digits++;
    }
    /* A dot or a letter after the digits is a number of another kind, or a name: not a plain number. */
    if (digits == 0 || (c->p < c->end && (*c->p == '.' || *c->p == '_' || (*c->p >= 'a' && *c->p <= 'z') ||
                                          (*c->p >= 'A' && *c->p <= 'Z'))))
        return 0;
    *out = (int)(neg ? -v : v);
    return 1;
}

/* A text in single or double quotes, of printable ASCII without a backslash, 1 to size - 1 characters. */
static int text(cursor *c, char *out, size_t size) {
    char q;
    size_t n = 0;
    skip_space(c);
    if (c->p >= c->end || (*c->p != '"' && *c->p != '\''))
        return 0;
    q = *c->p++;
    while (c->p < c->end && *c->p != q) {
        char ch = *c->p++;
        /* A percent sign would reach the slider as a format. */
        if (ch < 32 || ch > 126 || ch == '\\' || ch == '%' || n + 1 >= size)
            return 0;
        out[n++] = ch;
    }
    if (c->p >= c->end || n == 0)
        return 0;
    c->p++;
    out[n] = 0;
    return 1;
}

int g64_pack_option_clamp(const g64_pack_option *o, int value) {
    if (value < o->min)
        value = o->min;
    if (value > o->max)
        value = o->max;
    if (o->step > 1)
        value = o->min + (value - o->min) / o->step * o->step;
    return value;
}

/* One call's arguments, after "game.option(". */
static int one_call(cursor *c, g64_pack_option *o, int *n) {
    memset(o, 0, sizeof *o);
    o->step = 1;
    if (!number(c, n) || *n < 0 || *n >= G64_PACK_OPTIONS || !take(c, ',') || !text(c, o->label, sizeof o->label) ||
        !take(c, ',') || !number(c, &o->def) || !take(c, ',') || !number(c, &o->min) || !take(c, ',') ||
        !number(c, &o->max) || o->min > o->max)
        return 0;
    if (take(c, ',')) {
        if (!number(c, &o->step) || o->step < 1)
            return 0;
        if (take(c, ',') && !text(c, o->unit, sizeof o->unit))
            return 0;
    }
    if (!take(c, ')'))
        return 0;
    o->def = g64_pack_option_clamp(o, o->def);
    o->set = 1;
    return 1;
}

int g64_pack_options(const char *script, size_t size, g64_pack_option out[G64_PACK_OPTIONS]) {
    static const char call[] = "game.option(";
    const size_t len = sizeof call - 1;
    const char *end = script ? script + size : NULL;
    const char *p = script;
    int found = 0;
    memset(out, 0, sizeof(g64_pack_option) * G64_PACK_OPTIONS);
    if (!script)
        return 0;
    while ((size_t)(end - p) >= len) {
        g64_pack_option o;
        cursor c;
        int n;
        if (memcmp(p, call, len) != 0) {
            p++;
            continue;
        }
        c.p = p + len;
        c.end = end;
        if (one_call(&c, &o, &n) && !out[n].set) {
            out[n] = o;
            found++;
        }
        p += len;
    }
    return found;
}
