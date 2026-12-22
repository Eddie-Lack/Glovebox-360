/* Swap packs' glove and ball models (modelswap.h). */
#include "modelswap.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void say(char *why, size_t size, const char *text) {
    if (why != NULL && size > 0)
        snprintf(why, size, "%s", text);
}

/* A number as OBJ writes it: a sign, digits, a point and digits, an exponent. The C library's reader follows the
   locale, which may take a comma for the point. Returns the characters read, or 0. */
static size_t read_number(const char *s, size_t n, double *out) {
    size_t i = 0, digits = 0;
    double v = 0.0, scale = 1.0;
    int neg = 0, exp = 0, expNeg = 0, expDigits = 0;

    if (i < n && (s[i] == '-' || s[i] == '+'))
        neg = s[i++] == '-';
    while (i < n && s[i] >= '0' && s[i] <= '9') {
        v = v * 10.0 + (s[i++] - '0');
        digits++;
    }
    if (i < n && s[i] == '.') {
        i++;
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            scale /= 10.0;
            v += (s[i++] - '0') * scale;
            digits++;
        }
    }
    if (digits == 0)
        return 0;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        size_t j = i + 1;
        if (j < n && (s[j] == '-' || s[j] == '+'))
            expNeg = s[j++] == '-';
        while (j < n && s[j] >= '0' && s[j] <= '9') {
            if (exp < 400)
                exp = exp * 10 + (s[j] - '0');
            j++;
            expDigits++;
        }
        if (expDigits > 0) {
            i = j;
            v *= pow(10.0, expNeg ? -exp : exp);
        }
    }
    *out = neg ? -v : v;
    return i;
}

typedef struct {
    float *v;
    int count, cap, width;
} points;

static int add_point(points *p, const double *x) {
    int k;
    if (p->count == G64_OBJ_POINTS)
        return -1;
    if (p->count == p->cap) {
        int cap = p->cap ? p->cap * 2 : 256;
        float *more = realloc(p->v, (size_t)cap * (size_t)p->width * sizeof(float));
        if (more == NULL)
            return -1;
        p->v = more;
        p->cap = cap;
    }
    for (k = 0; k < p->width; k++)
        p->v[(size_t)p->count * (size_t)p->width + (size_t)k] = (float)x[k];
    p->count++;
    return 0;
}

/* A face's corner: its indices into v, vt and vn (from 0), -1 for none. */
typedef struct {
    int v, t, n;
} corner;

/* An index of OBJ: 1 is the first, -1 the last read so far. Returns the index from 0, or -2 when it is wrong. */
static int index_of(double x, int count) {
    if (x != floor(x) || x == 0.0)
        return -2;
    if (x > 0.0)
        return x <= count ? (int)x - 1 : -2;
    return -x <= count ? count + (int)x : -2;
}

static int is_space(char c) {
    return c == ' ' || c == '\t';
}

int g64_obj_parse(const char *text, size_t n, float **tris, int *count, char *why, size_t whySize) {
    points pv = {NULL, 0, 0, 3}, pt = {NULL, 0, 0, 2}, pn = {NULL, 0, 0, 3};
    float *out = NULL;
    int tri = 0, cap = 0, lineNo = 0;
    size_t at = 0;
    char msg[96];

    *tris = NULL;
    *count = 0;
    if (n > G64_OBJ_MAX) {
        say(why, whySize, "the file is too large");
        return -1;
    }
    while (at < n) {
        size_t end = at, i;
        corner c[64];
        int nc = 0, k;

        lineNo++;
        while (end < n && text[end] != '\n')
            end++;
        i = at;
        while (i < end && is_space(text[i]))
            i++;
        if (i + 1 < end && (text[i] == 'v' || text[i] == 'f')) {
            char kind = text[i + 1] == 't' || text[i + 1] == 'n' ? text[i + 1] : ' ';
            int vertex = text[i] == 'v';
            i += vertex && kind != ' ' ? 2 : 1;
            if (i < end && !is_space(text[i]) && text[i] != '\r') {
                at = end + 1;
                continue; /* another kind of line, such as vp */
            }
            if (vertex) {
                double x[3] = {0.0, 0.0, 0.0};
                int want = kind == 't' ? 2 : 3, got = 0;
                points *p = kind == 't' ? &pt : kind == 'n' ? &pn : &pv;
                while (got < 3) {
                    size_t len;
                    while (i < end && is_space(text[i]))
                        i++;
                    if (i >= end || text[i] == '\r')
                        break;
                    len = read_number(text + i, end - i, &x[got]);
                    if (len == 0)
                        break;
                    if (!(x[got] >= -1e30 && x[got] <= 1e30))
                        break;
                    i += len;
                    got++;
                }
                if (got < want) {
                    snprintf(msg, sizeof msg, "line %d has too few numbers", lineNo);
                    say(why, whySize, msg);
                    goto fail;
                }
                if (p == &pv && (fabs(x[0]) > G64_OBJ_REACH || fabs(x[1]) > G64_OBJ_REACH ||
                                 fabs(x[2]) > G64_OBJ_REACH)) {
                    snprintf(msg, sizeof msg, "line %d is too far from 0", lineNo);
                    say(why, whySize, msg);
                    goto fail;
                }
                if (add_point(p, x) != 0) {
                    say(why, whySize, "the file has too many points");
                    goto fail;
                }
            } else {
                while (nc < 64) {
                    double x;
                    size_t len;
                    int part;
                    while (i < end && is_space(text[i]))
                        i++;
                    if (i >= end || text[i] == '\r')
                        break;
                    c[nc].v = c[nc].t = c[nc].n = -1;
                    for (part = 0; part < 3; part++) {
                        int *slot = part == 0 ? &c[nc].v : part == 1 ? &c[nc].t : &c[nc].n;
                        int total = part == 0 ? pv.count : part == 1 ? pt.count : pn.count;
                        if (part > 0) {
                            if (i >= end || text[i] != '/')
                                break;
                            i++;
                            if (i < end && text[i] == '/')
                                continue; /* v//vn: no texture place */
                        }
                        len = read_number(text + i, end - i, &x);
                        if (len == 0) {
                            if (part == 0)
                                goto bad_face;
                            continue;
                        }
                        i += len;
                        *slot = index_of(x, total);
                        if (*slot == -2)
                            goto bad_face;
                    }
                    if (i < end && !is_space(text[i]) && text[i] != '\r')
                        goto bad_face;
                    nc++;
                }
                if (nc < 3)
                    goto bad_face;
                for (k = 1; k + 1 < nc; k++) {
                    const corner *f[3];
                    float fn[3], e1[3], e2[3], len;
                    int q, a;
                    f[0] = &c[0];
                    f[1] = &c[k];
                    f[2] = &c[k + 1];
                    if (tri == G64_OBJ_TRIANGLES) {
                        say(why, whySize, "the model has too many triangles");
                        goto fail;
                    }
                    if (tri == cap) {
                        float *more;
                        cap = cap ? cap * 2 : 256;
                        if (cap > G64_OBJ_TRIANGLES)
                            cap = G64_OBJ_TRIANGLES;
                        more = realloc(out, (size_t)cap * 24 * sizeof(float));
                        if (more == NULL) {
                            say(why, whySize, "no memory for the model");
                            goto fail;
                        }
                        out = more;
                    }
                    /* The face's normal, for corners without their own. */
                    for (a = 0; a < 3; a++) {
                        e1[a] = pv.v[f[1]->v * 3 + a] - pv.v[f[0]->v * 3 + a];
                        e2[a] = pv.v[f[2]->v * 3 + a] - pv.v[f[0]->v * 3 + a];
                    }
                    fn[0] = e1[1] * e2[2] - e1[2] * e2[1];
                    fn[1] = e1[2] * e2[0] - e1[0] * e2[2];
                    fn[2] = e1[0] * e2[1] - e1[1] * e2[0];
                    len = sqrtf(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
                    for (a = 0; a < 3; a++)
                        fn[a] = len > 0.0f ? fn[a] / len : 0.0f;
                    for (q = 0; q < 3; q++) {
                        float *o = out + (size_t)tri * 24 + (size_t)q * 8;
                        for (a = 0; a < 3; a++)
                            o[a] = pv.v[f[q]->v * 3 + a];
                        o[3] = f[q]->t >= 0 ? pt.v[f[q]->t * 2] : 0.0f;
                        o[4] = f[q]->t >= 0 ? pt.v[f[q]->t * 2 + 1] : 0.0f;
                        for (a = 0; a < 3; a++)
                            o[5 + a] = f[q]->n >= 0 ? pn.v[f[q]->n * 3 + a] : fn[a];
                    }
                    tri++;
                }
            }
        }
        at = end + 1;
        continue;
    bad_face:
        snprintf(msg, sizeof msg, "line %d isn't a face this reader takes", lineNo);
        say(why, whySize, msg);
        goto fail;
    }
    if (tri == 0) {
        say(why, whySize, "the model has no faces");
        goto fail;
    }
    free(pv.v);
    free(pt.v);
    free(pn.v);
    *tris = out;
    *count = tri;
    return 0;
fail:
    free(pv.v);
    free(pt.v);
    free(pn.v);
    free(out);
    return -1;
}
