/* The WebSocket part of the Archipelago client (apws.h). */
#include "apws.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mbedtls/base64.h>
#include <mbedtls/sha1.h>
#include <zlib.h>

#define GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
/* The longest head of an answer that is read. */
#define MAX_HEAD 8192

void ap_ws_init(ApWs *ws) {
    memset(ws, 0, sizeof *ws);
}

void ap_ws_free(ApWs *ws) {
    if (ws->inflater) {
        inflateEnd((z_stream *)ws->inflater);
        free(ws->inflater);
    }
    free(ws->msg);
    free(ws->out);
    memset(ws, 0, sizeof *ws);
}

static int clean(const char *s, int path) {
    if (!*s)
        return 0;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c <= 0x20 || c >= 0x7F)
            return 0;
        if (!path && (c == '/' || c == '?' || c == '#' || c == '@'))
            return 0;
    }
    return 1;
}

int ap_ws_request(char *out, size_t cap, const char *host, int port, const char *path, const char *key) {
    int n;
    if (!clean(host, 0) || !clean(path, 1) || path[0] != '/' || strlen(key) != AP_WS_KEY_LEN || port <= 0
        || port > 65535)
        return -1;
    n = snprintf(out, cap,
                 "GET %s HTTP/1.1\r\n"
                 "Host: %s:%d\r\n"
                 "Upgrade: websocket\r\n"
                 "Connection: Upgrade\r\n"
                 "Sec-WebSocket-Key: %s\r\n"
                 "Sec-WebSocket-Version: 13\r\n"
                 "Sec-WebSocket-Extensions: permessage-deflate\r\n"
                 "\r\n",
                 path, host, port, key);
    return n > 0 && (size_t)n < cap ? n : -1;
}

/* Compares a header's name, ignoring case. */
static int name_is(const char *line, size_t len, const char *name) {
    size_t k = strlen(name), i;
    if (len <= k || line[k] != ':')
        return 0;
    for (i = 0; i < k; i++)
        if (tolower((unsigned char)line[i]) != tolower((unsigned char)name[i]))
            return 0;
    return 1;
}

/* A header's value without the spaces around it, into out. */
static void value_of(const char *line, size_t len, size_t nameLen, char *out, size_t cap) {
    size_t a = nameLen + 1, b = len, n;
    while (a < b && (line[a] == ' ' || line[a] == '\t'))
        a++;
    while (b > a && (line[b - 1] == ' ' || line[b - 1] == '\t'))
        b--;
    n = b - a < cap - 1 ? b - a : cap - 1;
    memcpy(out, line + a, n);
    out[n] = 0;
}

/* 1 when a comma list holds word, ignoring case. */
static int has_token(const char *list, const char *word) {
    size_t k = strlen(word);
    const char *p = list;
    while (*p) {
        const char *e;
        size_t n, i;
        while (*p == ' ' || *p == ',')
            p++;
        e = p;
        while (*e && *e != ',')
            e++;
        n = (size_t)(e - p);
        while (n && p[n - 1] == ' ')
            n--;
        if (n == k) {
            for (i = 0; i < k && tolower((unsigned char)p[i]) == tolower((unsigned char)word[i]); i++) {
            }
            if (i == k)
                return 1;
        }
        p = e;
    }
    return 0;
}

static int start_inflater(ApWs *ws) {
    z_stream *z = calloc(1, sizeof *z);
    if (!z)
        return -1;
    if (inflateInit2(z, -15) != Z_OK) {
        free(z);
        return -1;
    }
    ws->inflater = z;
    return 0;
}

int ap_ws_answer(ApWs *ws, const char *buf, size_t len, const char *key) {
    size_t end = 0, at, lineStart;
    unsigned char digest[20];
    unsigned char accept[64];
    size_t acceptLen = 0;
    char concat[AP_WS_KEY_LEN + sizeof GUID];
    int upgrade = 0, connection = 0, accepted = 0, deflate = 0;
    size_t i;
    /* The head ends at the first empty line. */
    for (i = 3; i < len && i < MAX_HEAD; i++)
        if (buf[i - 3] == '\r' && buf[i - 2] == '\n' && buf[i - 1] == '\r' && buf[i] == '\n') {
            end = i + 1;
            break;
        }
    if (!end)
        return len >= MAX_HEAD ? -1 : 0;
    /* The status line. */
    if (end < 12 || memcmp(buf, "HTTP/1.1 101", 12) != 0)
        return -1;
    if (strlen(key) != AP_WS_KEY_LEN)
        return -1;
    memcpy(concat, key, AP_WS_KEY_LEN);
    memcpy(concat + AP_WS_KEY_LEN, GUID, sizeof GUID - 1);
    if (mbedtls_sha1((const unsigned char *)concat, AP_WS_KEY_LEN + sizeof GUID - 1, digest) != 0
        || mbedtls_base64_encode(accept, sizeof accept, &acceptLen, digest, 20) != 0)
        return -1;
    for (at = 0; at < end && buf[at] != '\n'; at++) {
    }
    lineStart = at + 1;
    while (lineStart + 2 <= end) {
        const char *line = buf + lineStart;
        size_t n = 0;
        char v[512];
        while (lineStart + n < end && line[n] != '\r')
            n++;
        if (n == 0)
            break;
        if (name_is(line, n, "Upgrade")) {
            value_of(line, n, 7, v, sizeof v);
            upgrade = has_token(v, "websocket");
        } else if (name_is(line, n, "Connection")) {
            value_of(line, n, 10, v, sizeof v);
            connection = has_token(v, "upgrade");
        } else if (name_is(line, n, "Sec-WebSocket-Accept")) {
            value_of(line, n, 20, v, sizeof v);
            accepted = strlen(v) == acceptLen && memcmp(v, accept, acceptLen) == 0;
        } else if (name_is(line, n, "Sec-WebSocket-Extensions")) {
            value_of(line, n, 24, v, sizeof v);
            /* Only permessage-deflate was asked for. Its parameters about the server's window and context need
               nothing from a client that only inflates; client_max_window_bits and client_no_context_takeover need
               nothing from a client that never compresses. */
            if (strncmp(v, "permessage-deflate", 18) != 0 || (v[18] != 0 && v[18] != ';' && v[18] != ' '))
                return -1;
            deflate = 1;
        }
        lineStart += n + 2;
    }
    if (!upgrade || !connection || !accepted)
        return -1;
    ws->deflate = deflate;
    if (deflate && !ws->inflater && start_inflater(ws) < 0)
        return -1;
    return (int)end;
}

static int grow(uint8_t **buf, size_t *cap, size_t need) {
    size_t c = *cap ? *cap : 4096;
    uint8_t *b;
    if (need <= *cap)
        return 0;
    if (need > AP_WS_MAX_MESSAGE + 16)
        return -1;
    while (c < need)
        c *= 2;
    if (c > AP_WS_MAX_MESSAGE + 16)
        c = AP_WS_MAX_MESSAGE + 16;
    b = realloc(*buf, c);
    if (!b)
        return -1;
    *buf = b;
    *cap = c;
    return 0;
}

/* Inflates the message in ws->msg into ws->out. Returns its length, or -1. */
static long inflate_message(ApWs *ws) {
    z_stream *z = (z_stream *)ws->inflater;
    static const uint8_t tail[4] = {0x00, 0x00, 0xFF, 0xFF};
    size_t outLen = 0;
    int r, rounds = 0;
    if (!z || grow(&ws->msg, &ws->msgCap, ws->msgLen + 4) < 0)
        return -1;
    memcpy(ws->msg + ws->msgLen, tail, 4);
    z->next_in = ws->msg;
    z->avail_in = (uInt)(ws->msgLen + 4);
    for (;;) {
        if (outLen + 1 >= ws->outCap && grow(&ws->out, &ws->outCap, ws->outCap ? ws->outCap * 2 : 8192) < 0)
            return -1;
        z->next_out = ws->out + outLen;
        z->avail_out = (uInt)(ws->outCap - outLen - 1);
        r = inflate(z, Z_SYNC_FLUSH);
        outLen = (size_t)(z->next_out - ws->out);
        /* A last block (BFINAL) ends the stream: the next message starts a new one. */
        if (r == Z_STREAM_END) {
            if (inflateReset(z) != Z_OK)
                return -1;
            r = Z_OK;
        }
        if (r != Z_OK && r != Z_BUF_ERROR)
            return -1;
        if (++rounds > 4096)
            return -1;
        if (outLen > AP_WS_MAX_MESSAGE)
            return -1;
        if (z->avail_in == 0 && z->avail_out > 0)
            break;
        if (r == Z_BUF_ERROR && z->avail_in > 0 && z->avail_out > 0)
            return -1;
    }
    return (long)outLen;
}

int ap_ws_next(ApWs *ws, const uint8_t *buf, size_t len, size_t *used, ApWsMessage *out) {
    size_t at = 0;
    *used = 0;
    for (;;) {
        uint64_t plen;
        size_t head;
        int fin, rsv1, opcode;
        if (len - at < 2)
            return 0;
        fin = buf[at] >> 7 & 1;
        rsv1 = buf[at] >> 6 & 1;
        opcode = buf[at] & 15;
        if (buf[at] & 0x30)
            return -1; /* RSV2 and RSV3 */
        if (buf[at + 1] & 0x80)
            return -1; /* a server never masks */
        plen = buf[at + 1] & 0x7F;
        head = 2;
        if (plen == 126) {
            if (len - at < 4)
                return 0;
            plen = (uint64_t)buf[at + 2] << 8 | buf[at + 3];
            if (plen < 126)
                return -1;
            head = 4;
        } else if (plen == 127) {
            int k;
            if (len - at < 10)
                return 0;
            plen = 0;
            for (k = 0; k < 8; k++)
                plen = plen << 8 | buf[at + 2 + k];
            if (plen < 65536 || plen > AP_WS_MAX_MESSAGE)
                return -1;
            head = 10;
        }
        if (plen > AP_WS_MAX_MESSAGE)
            return -1;
        if ((uint64_t)(len - at - head) < plen)
            return 0;
        if (opcode >= 8) {
            /* A control frame: whole, short, never compressed. It may come between a message's fragments. */
            if (!fin || plen > 125 || rsv1 || (opcode != AP_WS_CLOSE && opcode != AP_WS_PING && opcode != AP_WS_PONG))
                return -1;
            out->opcode = opcode;
            out->data = buf + at + head;
            out->len = (size_t)plen;
            *used = at + head + (size_t)plen;
            return 1;
        }
        if (opcode == 0) {
            if (!ws->inMessage || rsv1)
                return -1;
        } else {
            if (ws->inMessage || (opcode != AP_WS_TEXT && opcode != AP_WS_BINARY))
                return -1;
            if (rsv1 && !ws->deflate)
                return -1;
            ws->inMessage = 1;
            ws->msgOpcode = opcode;
            ws->msgCompressed = rsv1;
            ws->msgLen = 0;
        }
        if (ws->msgLen + plen > AP_WS_MAX_MESSAGE || grow(&ws->msg, &ws->msgCap, ws->msgLen + (size_t)plen + 4) < 0)
            return -1;
        memcpy(ws->msg + ws->msgLen, buf + at + head, (size_t)plen);
        ws->msgLen += (size_t)plen;
        at += head + (size_t)plen;
        *used = at;
        if (!fin)
            continue;
        ws->inMessage = 0;
        out->opcode = ws->msgOpcode;
        if (ws->msgCompressed) {
            long n = inflate_message(ws);
            if (n < 0)
                return -1;
            out->data = ws->out;
            out->len = (size_t)n;
        } else {
            out->data = ws->msg;
            out->len = ws->msgLen;
        }
        return 1;
    }
}

int ap_ws_frame(int opcode, const uint8_t *payload, size_t len, const uint8_t mask[4], uint8_t *out, size_t cap) {
    size_t head, i;
    if (len > AP_WS_MAX_MESSAGE)
        return -1;
    head = len < 126 ? 6 : len < 65536 ? 8 : 14;
    if (cap < head + len)
        return -1;
    out[0] = (uint8_t)(0x80 | (opcode & 15));
    if (len < 126) {
        out[1] = (uint8_t)(0x80 | len);
    } else if (len < 65536) {
        out[1] = 0x80 | 126;
        out[2] = (uint8_t)(len >> 8);
        out[3] = (uint8_t)len;
    } else {
        int k;
        out[1] = 0x80 | 127;
        for (k = 0; k < 8; k++)
            out[2 + k] = (uint8_t)((uint64_t)len >> (56 - 8 * k));
    }
    memcpy(out + head - 4, mask, 4);
    for (i = 0; i < len; i++)
        out[head + i] = payload[i] ^ mask[i & 3];
    return (int)(head + len);
}
