/* g64coopdx: a pack's options, read from its script's text (packopts.h). */
#include "packopts.h"

#include <stdio.h>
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

/* The names of an option's values, with a bar between two (packopts.h). Each name is 1 to G64_OPTION_NAME - 1
   characters, and there is one for each value of the option. */
static int names_ok(const g64_pack_option *o, const char *names) {
    int count = 1, len = 0;
    const char *p;
    if ((o->max - o->min) % o->step != 0 || (o->max - o->min) / o->step + 1 > G64_OPTION_MAX_NAMES)
        return 0;
    for (p = names; *p; p++) {
        if (*p == '|') {
            if (len == 0)
                return 0;
            count++;
            len = 0;
        } else if (++len >= G64_OPTION_NAME) {
            return 0;
        }
    }
    return len > 0 && count == (o->max - o->min) / o->step + 1;
}

/* The names of an option's flags, with a plus sign between two (packopts.h): 2 to G64_OPTION_MAX_NAMES names of 1
   to G64_OPTION_NAME - 1 characters. The option's values are then every set of the flags: 0 to 2^count - 1 in steps
   of 1. Returns the count, or 0. */
static int flags_ok(const g64_pack_option *o, const char *names) {
    int count = 1, len = 0;
    const char *p;
    for (p = names; *p; p++) {
        if (*p == '+') {
            if (len == 0)
                return 0;
            count++;
            len = 0;
        } else if (++len >= G64_OPTION_NAME) {
            return 0;
        }
    }
    if (len == 0 || count < 2 || count > G64_OPTION_MAX_NAMES || o->min != 0 || o->step != 1 ||
        o->max != (1 << count) - 1)
        return 0;
    return count;
}

int g64_pack_option_flag(const g64_pack_option *o, int k, char *out, size_t size) {
    const char *p = o->names, *end;
    size_t n;
    if (size == 0)
        return 0;
    out[0] = 0;
    if (k < 0 || k >= o->flags)
        return 0;
    while (k > 0 && (p = strchr(p, '+')) != NULL) {
        p++;
        k--;
    }
    if (!p)
        return 0;
    end = strchr(p, '+');
    n = end ? (size_t)(end - p) : strlen(p);
    if (n >= size)
        n = size - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return 1;
}

int g64_pack_option_switch(const g64_pack_option *o) {
    return o->set && !o->flags && o->min == 0 && o->max == 1 && o->step == 1;
}

void g64_pack_option_text(const g64_pack_option *o, int value, char *out, size_t size) {
    if (size == 0)
        return;
    if (o->flags) {
        /* An option with flags: how many are on. */
        int on = 0, k;
        for (k = 0; k < o->flags; k++)
            on += (value >> k) & 1;
        snprintf(out, size, "%d/%d", on, o->flags);
        return;
    }
    if (o->names[0] && o->step >= 1 && value >= o->min && value <= o->max && (value - o->min) % o->step == 0) {
        int k = (value - o->min) / o->step;
        const char *p = o->names, *end;
        size_t n;
        while (k > 0 && (p = strchr(p, '|')) != NULL) {
            p++;
            k--;
        }
        if (p) {
            end = strchr(p, '|');
            n = end ? (size_t)(end - p) : strlen(p);
            if (n >= size)
                n = size - 1;
            memcpy(out, p, n);
            out[n] = 0;
            return;
        }
    }
    snprintf(out, size, "%d%s%s", value, o->unit[0] ? " " : "", o->unit);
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
        if (take(c, ',')) {
            /* A unit, or the values' names when the text has a bar. */
            char last[G64_OPTION_NAMES];
            if (!text(c, last, sizeof last))
                return 0;
            if (strchr(last, '|')) {
                if (!names_ok(o, last))
                    return 0;
                memcpy(o->names, last, strlen(last) + 1);
            } else if (strchr(last, '+')) {
                /* The flags' names. */
                if ((o->flags = flags_ok(o, last)) == 0)
                    return 0;
                memcpy(o->names, last, strlen(last) + 1);
            } else {
                if (strlen(last) >= sizeof o->unit)
                    return 0;
                memcpy(o->unit, last, strlen(last) + 1);
            }
        }
    }
    if (!take(c, ')'))
        return 0;
    o->def = g64_pack_option_clamp(o, o->def);
    o->hidden = o->label[0] == '_';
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
