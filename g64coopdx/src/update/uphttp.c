/* The updater's URLs, and the readers of an HTTP answer's head and chunked body (upcore.h). */
#include "upcore.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int same_start(const char *text, const char *prefix) {
    for (; *prefix; text++, prefix++)
        if (tolower((unsigned char)*text) != *prefix)
            return 0;
    return 1;
}

int up_url_parse(const char *url, int *scheme, char *host, size_t hostCap, int *port, char *path, size_t pathCap) {
    const char *p, *end;
    size_t n, k;
    if (strlen(url) >= UP_URL_MAX)
        return -1;
    if (same_start(url, "https://")) {
        *scheme = 2;
        *port = 443;
        p = url + 8;
    } else if (same_start(url, "http://")) {
        *scheme = 1;
        *port = 80;
        p = url + 7;
    } else {
        return -1;
    }
    end = p;
    while (*end && *end != '/' && *end != ':' && *end != '?' && *end != '#')
        end++;
    n = (size_t)(end - p);
    if (n == 0 || n >= hostCap)
        return -1;
    for (k = 0; k < n; k++)
        if (!isalnum((unsigned char)p[k]) && p[k] != '.' && p[k] != '-')
            return -1;
    memcpy(host, p, n);
    host[n] = 0;
    if (*end == ':') {
        long v = 0;
        int digits = 0;
        end++;
        while (isdigit((unsigned char)*end) && digits < 6) {
            v = v * 10 + (*end++ - '0');
            digits++;
        }
        if (digits == 0 || v <= 0 || v > 65535)
            return -1;
        *port = (int)v;
    }
    if (*end == '#')
        return -1;
    if (*end != '/' && *end != '?' && *end != 0)
        return -1;
    n = strlen(end);
    if (n + 2 > pathCap)
        return -1;
    /* The path goes into the request line: no space or control character. */
    for (k = 0; k < n; k++)
        if ((unsigned char)end[k] <= ' ' || end[k] == 127 || end[k] == '#')
            return -1;
    if (*end == '/')
        memcpy(path, end, n + 1);
    else {
        path[0] = '/';
        memcpy(path + 1, end, n + 1);
    }
    return 0;
}

int up_url_join(const char *base, const char *location, char *out, size_t cap) {
    int scheme, port;
    char host[UP_HOST_MAX], path[UP_URL_MAX];
    int n;
    if (same_start(location, "https://") || same_start(location, "http://")) {
        if (strlen(location) >= cap)
            return -1;
        strcpy(out, location);
        return up_url_parse(out, &scheme, host, sizeof host, &port, path, sizeof path);
    }
    if (location[0] != '/' || location[1] == '/')
        return -1;
    if (up_url_parse(base, &scheme, host, sizeof host, &port, path, sizeof path) != 0)
        return -1;
    n = snprintf(out, cap, "%s://%s:%d%s", scheme == 2 ? "https" : "http", host, port, location);
    if (n < 0 || (size_t)n >= cap)
        return -1;
    return up_url_parse(out, &scheme, host, sizeof host, &port, path, sizeof path);
}

/* A header's value, from after its colon, without spaces around it, into out. */
static void header_value(const char *v, size_t n, char *out, size_t cap) {
    while (n && (*v == ' ' || *v == '\t')) {
        v++;
        n--;
    }
    while (n && (v[n - 1] == ' ' || v[n - 1] == '\t'))
        n--;
    if (n >= cap)
        n = 0; /* too long: no value */
    memcpy(out, v, n);
    out[n] = 0;
}

int up_http_head(const char *buf, size_t len, UpHead *head) {
    size_t end = 0, at, lineNo = 0;
    if (len > UP_HEAD_MAX)
        len = UP_HEAD_MAX;
    /* The head ends at the first blank line. */
    for (end = 3; end < len; end++)
        if (buf[end - 3] == '\r' && buf[end - 2] == '\n' && buf[end - 1] == '\r' && buf[end] == '\n')
            break;
    if (end >= len)
        return len >= UP_HEAD_MAX ? -1 : 0;
    end++;
    head->status = 0;
    head->length = -1;
    head->chunked = 0;
    head->location[0] = 0;
    for (at = 0; at < end - 2; lineNo++) {
        size_t e = at, n;
        while (e + 1 < end && !(buf[e] == '\r' && buf[e + 1] == '\n'))
            e++;
        n = e - at;
        if (lineNo == 0) {
            /* HTTP/1.x NNN ... */
            if (n < 12 || memcmp(buf + at, "HTTP/1.", 7) != 0 || buf[at + 8] != ' ' || !isdigit((unsigned char)buf[at + 9])
                || !isdigit((unsigned char)buf[at + 10]) || !isdigit((unsigned char)buf[at + 11]))
                return -1;
            head->status = (buf[at + 9] - '0') * 100 + (buf[at + 10] - '0') * 10 + (buf[at + 11] - '0');
        } else {
            const char *colon = memchr(buf + at, ':', n);
            char value[UP_URL_MAX];
            size_t k;
            for (k = 0; k < n; k++)
                if (buf[at + k] == 0)
                    return -1;
            if (!colon)
                return -1;
            header_value(colon + 1, n - (size_t)(colon + 1 - (buf + at)), value, sizeof value);
            if ((size_t)(colon - (buf + at)) == 14 && same_start(buf + at, "content-length")) {
                long long v = 0;
                const char *p = value;
                if (!*p || head->length >= 0)
                    return -1;
                for (; *p; p++) {
                    if (!isdigit((unsigned char)*p) || v > (1ll << 40))
                        return -1;
                    v = v * 10 + (*p - '0');
                }
                head->length = v;
            } else if ((size_t)(colon - (buf + at)) == 17 && same_start(buf + at, "transfer-encoding")) {
                char low[UP_URL_MAX];
                for (k = 0; value[k]; k++)
                    low[k] = (char)tolower((unsigned char)value[k]);
                low[k] = 0;
                if (!strcmp(low, "chunked"))
                    head->chunked = 1;
                else if (strcmp(low, "identity") != 0)
                    return -1;
            } else if ((size_t)(colon - (buf + at)) == 8 && same_start(buf + at, "location")) {
                strcpy(head->location, value);
            }
        }
        at = e + 2;
    }
    if (head->chunked)
        head->length = -1;
    return (int)end;
}

enum { CH_SIZE, CH_EXT, CH_SIZE_LF, CH_DATA, CH_DATA_CR, CH_DATA_LF, CH_TRAILER, CH_TRAILER_LF, CH_TRAILER_LINE, CH_TRAILER_END };

void up_chunks_init(UpChunks *c) {
    memset(c, 0, sizeof *c);
}

int up_chunks_feed(UpChunks *c, const uint8_t *in, size_t len, UpData data, void *ctx) {
    size_t i = 0;
    if (c->done)
        return len ? -1 : 1;
    while (i < len) {
        uint8_t b = in[i];
        switch (c->state) {
        case CH_SIZE: {
            int v = isxdigit(b) ? (isdigit(b) ? b - '0' : (tolower(b) - 'a' + 10)) : -1;
            if (v >= 0) {
                if (++c->digits > 8)
                    return -1;
                c->left = c->left * 16 + (unsigned)v;
            } else if (c->digits == 0) {
                return -1;
            } else if (b == ';' || b == ' ' || b == '\t') {
                c->state = CH_EXT;
            } else if (b == '\r') {
                c->state = CH_SIZE_LF;
            } else {
                return -1;
            }
            i++;
            break;
        }
        case CH_EXT:
            if (b == '\r')
                c->state = CH_SIZE_LF;
            else if (b == '\n' || b < ' ')
                return -1;
            i++;
            break;
        case CH_SIZE_LF:
            if (b != '\n')
                return -1;
            i++;
            c->digits = 0;
            c->state = c->left ? CH_DATA : CH_TRAILER;
            break;
        case CH_DATA: {
            size_t n = len - i;
            if (n > c->left)
                n = (size_t)c->left;
            if (data(ctx, in + i, n) != 0)
                return -1;
            i += n;
            c->left -= n;
            if (c->left == 0)
                c->state = CH_DATA_CR;
            break;
        }
        case CH_DATA_CR:
            if (b != '\r')
                return -1;
            c->state = CH_DATA_LF;
            i++;
            break;
        case CH_DATA_LF:
            if (b != '\n')
                return -1;
            c->state = CH_SIZE;
            c->left = 0;
            i++;
            break;
        case CH_TRAILER:
            /* After the last chunk: a blank line ends the body, or a trailer line comes first. */
            if (b == '\r')
                c->state = CH_TRAILER_LF;
            else
                c->state = CH_TRAILER_LINE;
            i++;
            break;
        case CH_TRAILER_LINE:
            if (b == '\r')
                c->state = CH_TRAILER_END;
            i++;
            if (++c->left > 4096)
                return -1;
            break;
        case CH_TRAILER_END:
            if (b != '\n')
                return -1;
            c->state = CH_TRAILER;
            i++;
            break;
        case CH_TRAILER_LF:
            if (b != '\n')
                return -1;
            c->done = 1;
            i++;
            return i == len ? 1 : -1;
        default:
            return -1;
        }
    }
    return 0;
}
