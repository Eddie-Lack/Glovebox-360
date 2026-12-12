/* A bounded JSON reader and writer (apjson.h). */
#include "apjson.h"

#include <string.h>

typedef struct Parser {
    ApJson *doc;
    size_t at;
    int depth;
} Parser;

static void skip_space(Parser *p) {
    while (p->at < p->doc->len) {
        char c = p->doc->text[p->at];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
            break;
        p->at++;
    }
}

static int32_t new_node(Parser *p, uint8_t type) {
    ApJsonNode *n;
    if (p->doc->used >= p->doc->max)
        return -1;
    n = &p->doc->nodes[p->doc->used];
    n->type = type;
    n->start = (uint32_t)p->at;
    n->len = 0;
    n->next = -1;
    n->child = -1;
    n->count = 0;
    return p->doc->used++;
}

static int hex(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* A string from p->at, which is at its opening quote. */
static int32_t parse_string(Parser *p) {
    const char *t = p->doc->text;
    int32_t n;
    size_t start;
    if (p->at >= p->doc->len || t[p->at] != '"')
        return -1;
    p->at++;
    n = new_node(p, AP_JSON_STRING);
    if (n < 0)
        return -1;
    start = p->at;
    while (p->at < p->doc->len) {
        unsigned char c = (unsigned char)t[p->at];
        if (c == '"') {
            p->doc->nodes[n].start = (uint32_t)start;
            p->doc->nodes[n].len = (uint32_t)(p->at - start);
            p->at++;
            return n;
        }
        if (c < 0x20)
            return -1;
        if (c == '\\') {
            char e;
            if (p->at + 1 >= p->doc->len)
                return -1;
            e = t[p->at + 1];
            if (e == 'u') {
                int k;
                if (p->at + 6 > p->doc->len)
                    return -1;
                for (k = 2; k < 6; k++)
                    if (hex(t[p->at + k]) < 0)
                        return -1;
                p->at += 6;
                continue;
            }
            if (!strchr("\"\\/bfnrt", e) || e == 0)
                return -1;
            p->at += 2;
            continue;
        }
        p->at++;
    }
    return -1;
}

static int32_t parse_number(Parser *p) {
    const char *t = p->doc->text;
    size_t start = p->at;
    int32_t n = new_node(p, AP_JSON_NUMBER);
    int digits = 0;
    if (n < 0)
        return -1;
    if (p->at < p->doc->len && t[p->at] == '-')
        p->at++;
    while (p->at < p->doc->len && t[p->at] >= '0' && t[p->at] <= '9') {
        p->at++;
        digits++;
    }
    if (digits == 0)
        return -1;
    if (p->at < p->doc->len && t[p->at] == '.') {
        p->at++;
        digits = 0;
        while (p->at < p->doc->len && t[p->at] >= '0' && t[p->at] <= '9') {
            p->at++;
            digits++;
        }
        if (digits == 0)
            return -1;
    }
    if (p->at < p->doc->len && (t[p->at] == 'e' || t[p->at] == 'E')) {
        p->at++;
        if (p->at < p->doc->len && (t[p->at] == '+' || t[p->at] == '-'))
            p->at++;
        digits = 0;
        while (p->at < p->doc->len && t[p->at] >= '0' && t[p->at] <= '9') {
            p->at++;
            digits++;
        }
        if (digits == 0)
            return -1;
    }
    p->doc->nodes[n].start = (uint32_t)start;
    p->doc->nodes[n].len = (uint32_t)(p->at - start);
    return n;
}

static int32_t parse_value(Parser *p);

static int literal(Parser *p, const char *word) {
    size_t k = strlen(word);
    if (p->doc->len - p->at < k || memcmp(p->doc->text + p->at, word, k) != 0)
        return 0;
    p->at += k;
    return 1;
}

/* An array or an object from p->at, which is at its opening bracket. */
static int32_t parse_container(Parser *p, int object) {
    int32_t n, last = -1;
    char close = object ? '}' : ']';
    if (++p->depth > AP_JSON_MAX_DEPTH)
        return -1;
    n = new_node(p, object ? AP_JSON_OBJECT : AP_JSON_ARRAY);
    if (n < 0)
        return -1;
    p->at++;
    skip_space(p);
    if (p->at < p->doc->len && p->doc->text[p->at] == close) {
        p->at++;
        p->depth--;
        return n;
    }
    for (;;) {
        int32_t key = -1, value;
        skip_space(p);
        if (object) {
            key = parse_string(p);
            if (key < 0)
                return -1;
            skip_space(p);
            if (p->at >= p->doc->len || p->doc->text[p->at] != ':')
                return -1;
            p->at++;
            skip_space(p);
        }
        value = parse_value(p);
        if (value < 0)
            return -1;
        if (object) {
            p->doc->nodes[key].next = value;
            if (last < 0)
                p->doc->nodes[n].child = key;
            else
                p->doc->nodes[last].next = key;
        } else if (last < 0) {
            p->doc->nodes[n].child = value;
        } else {
            p->doc->nodes[last].next = value;
        }
        last = value;
        p->doc->nodes[n].count++;
        skip_space(p);
        if (p->at >= p->doc->len)
            return -1;
        if (p->doc->text[p->at] == ',') {
            p->at++;
            continue;
        }
        if (p->doc->text[p->at] != close)
            return -1;
        p->at++;
        p->depth--;
        return n;
    }
}

static int32_t parse_value(Parser *p) {
    int32_t n;
    char c;
    skip_space(p);
    if (p->at >= p->doc->len)
        return -1;
    c = p->doc->text[p->at];
    switch (c) {
        case '{':
            return parse_container(p, 1);
        case '[':
            return parse_container(p, 0);
        case '"':
            return parse_string(p);
        case 't':
            n = new_node(p, AP_JSON_TRUE);
            return n >= 0 && literal(p, "true") ? n : -1;
        case 'f':
            n = new_node(p, AP_JSON_FALSE);
            return n >= 0 && literal(p, "false") ? n : -1;
        case 'n':
            n = new_node(p, AP_JSON_NULL);
            return n >= 0 && literal(p, "null") ? n : -1;
        default:
            if (c == '-' || (c >= '0' && c <= '9'))
                return parse_number(p);
            return -1;
    }
}

int ap_json_parse(ApJson *doc, const char *text, size_t len, ApJsonNode *nodes, int32_t max) {
    Parser p;
    doc->text = text;
    doc->len = len;
    doc->nodes = nodes;
    doc->max = max;
    doc->used = 0;
    if (!text || !nodes || max <= 0 || len > 0x7FFFFFFF)
        return -1;
    p.doc = doc;
    p.at = 0;
    p.depth = 0;
    if (parse_value(&p) != 0)
        return -1;
    skip_space(&p);
    return p.at == len ? 0 : -1;
}

static int valid(const ApJson *doc, int32_t node) {
    return node >= 0 && node < doc->used;
}

int ap_json_is(const ApJson *doc, int32_t node, int type) {
    return valid(doc, node) && doc->nodes[node].type == type;
}

/* Compares a string node's raw text with s. Keys in the protocol are plain, so escapes are not unescaped here: a key
   written with escapes doesn't match. */
static int raw_equal(const ApJson *doc, int32_t node, const char *s) {
    size_t k = strlen(s);
    return doc->nodes[node].len == k && memcmp(doc->text + doc->nodes[node].start, s, k) == 0;
}

int32_t ap_json_get(const ApJson *doc, int32_t object, const char *key) {
    int32_t k;
    int32_t guard = 0;
    if (!ap_json_is(doc, object, AP_JSON_OBJECT))
        return -1;
    for (k = doc->nodes[object].child; valid(doc, k) && guard < doc->used; guard++) {
        int32_t value = doc->nodes[k].next;
        if (!valid(doc, value))
            return -1;
        if (raw_equal(doc, k, key))
            return value;
        k = doc->nodes[value].next;
    }
    return -1;
}

int32_t ap_json_at(const ApJson *doc, int32_t array, int32_t index) {
    int32_t k, i;
    if (!ap_json_is(doc, array, AP_JSON_ARRAY) || index < 0 || index >= doc->nodes[array].count)
        return -1;
    k = doc->nodes[array].child;
    for (i = 0; i < index && valid(doc, k); i++)
        k = doc->nodes[k].next;
    return valid(doc, k) ? k : -1;
}

int ap_json_int(const ApJson *doc, int32_t node, int64_t *out) {
    const char *t;
    uint32_t i, len;
    int neg = 0;
    uint64_t v = 0;
    if (!ap_json_is(doc, node, AP_JSON_NUMBER))
        return -1;
    t = doc->text + doc->nodes[node].start;
    len = doc->nodes[node].len;
    i = 0;
    if (i < len && t[i] == '-') {
        neg = 1;
        i++;
    }
    if (i >= len)
        return -1;
    for (; i < len; i++) {
        if (t[i] < '0' || t[i] > '9') {
            /* A whole number written with a fraction of zeros (such as 5.0) is still whole. */
            if (t[i] == '.') {
                uint32_t k;
                for (k = i + 1; k < len && t[k] == '0'; k++) {
                }
                if (k == len && k > i + 1)
                    break;
            }
            return -1;
        }
        v = v * 10 + (uint64_t)(t[i] - '0');
        if (v > 9007199254740991ull)
            return -1;
    }
    *out = neg ? -(int64_t)v : (int64_t)v;
    return 0;
}

static int put_utf8(char *out, size_t cap, size_t *n, uint32_t cp) {
    unsigned char b[4];
    int k, len;
    if (cp < 0x80) {
        b[0] = (unsigned char)cp;
        len = 1;
    } else if (cp < 0x800) {
        b[0] = (unsigned char)(0xC0 | cp >> 6);
        b[1] = (unsigned char)(0x80 | (cp & 0x3F));
        len = 2;
    } else if (cp < 0x10000) {
        b[0] = (unsigned char)(0xE0 | cp >> 12);
        b[1] = (unsigned char)(0x80 | (cp >> 6 & 0x3F));
        b[2] = (unsigned char)(0x80 | (cp & 0x3F));
        len = 3;
    } else {
        b[0] = (unsigned char)(0xF0 | cp >> 18);
        b[1] = (unsigned char)(0x80 | (cp >> 12 & 0x3F));
        b[2] = (unsigned char)(0x80 | (cp >> 6 & 0x3F));
        b[3] = (unsigned char)(0x80 | (cp & 0x3F));
        len = 4;
    }
    if (*n + (size_t)len >= cap)
        return -1;
    for (k = 0; k < len; k++)
        out[(*n)++] = (char)b[k];
    return 0;
}

static uint32_t hex4(const char *t) {
    return (uint32_t)(hex(t[0]) << 12 | hex(t[1]) << 8 | hex(t[2]) << 4 | hex(t[3]));
}

int ap_json_string(const ApJson *doc, int32_t node, char *out, size_t cap) {
    const char *t;
    uint32_t i, len;
    size_t n = 0;
    if (!ap_json_is(doc, node, AP_JSON_STRING) || cap == 0)
        return -1;
    t = doc->text + doc->nodes[node].start;
    len = doc->nodes[node].len;
    for (i = 0; i < len;) {
        char c = t[i];
        if (c != '\\') {
            if (c == 0 || n + 1 >= cap)
                return -1;
            out[n++] = c;
            i++;
            continue;
        }
        /* The parser checked every escape and its length. */
        c = t[i + 1];
        if (c == 'u') {
            uint32_t cp = hex4(t + i + 2);
            i += 6;
            if (cp >= 0xD800 && cp < 0xDC00) {
                uint32_t lo;
                if (i + 6 > len || t[i] != '\\' || t[i + 1] != 'u')
                    return -1;
                lo = hex4(t + i + 2);
                if (lo < 0xDC00 || lo > 0xDFFF)
                    return -1;
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                i += 6;
            } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                return -1;
            }
            if (cp == 0 || put_utf8(out, cap, &n, cp) < 0)
                return -1;
            continue;
        }
        switch (c) {
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            default: break; /* " \ / */
        }
        if (n + 1 >= cap)
            return -1;
        out[n++] = c;
        i += 2;
    }
    out[n] = 0;
    return (int)n;
}

int ap_json_string_is(const ApJson *doc, int32_t node, const char *s) {
    char buf[64];
    int n = ap_json_string(doc, node, buf, sizeof buf);
    return n >= 0 && strcmp(buf, s) == 0;
}

void ap_out_init(ApOut *o, char *buf, size_t cap) {
    o->buf = buf;
    o->cap = cap;
    o->len = 0;
    o->failed = cap == 0;
}

static void put(ApOut *o, const char *s, size_t k) {
    if (o->failed)
        return;
    if (o->len + k + 1 > o->cap) {
        o->failed = 1;
        return;
    }
    memcpy(o->buf + o->len, s, k);
    o->len += k;
}

void ap_out_raw(ApOut *o, const char *s) {
    put(o, s, strlen(s));
}

void ap_out_string(ApOut *o, const char *s) {
    static const char digits[] = "0123456789abcdef";
    put(o, "\"", 1);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            char e[2] = {'\\', (char)c};
            put(o, e, 2);
        } else if (c < 0x20) {
            char e[6] = {'\\', 'u', '0', '0', digits[c >> 4], digits[c & 15]};
            put(o, e, 6);
        } else {
            put(o, (const char *)&c, 1);
        }
    }
    put(o, "\"", 1);
}

void ap_out_int(ApOut *o, int64_t v) {
    char b[24];
    int k = 0;
    uint64_t u = v < 0 ? (uint64_t)(-(v + 1)) + 1 : (uint64_t)v;
    char r[24];
    int n = 0;
    do {
        r[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    if (v < 0)
        b[k++] = '-';
    while (n)
        b[k++] = r[--n];
    put(o, b, (size_t)k);
}

int ap_out_end(ApOut *o) {
    if (o->failed)
        return -1;
    o->buf[o->len] = 0;
    return (int)o->len;
}
