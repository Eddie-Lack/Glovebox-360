/* The updater's HTTP GET (upnet.h): HTTPS through mbedTLS with the system's roots (the Archipelago client's), a few
 * redirects, a fixed most for the body, and a time-out on every read. It runs on the updater's thread only. */
#include "upnet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include "../archipelago/apnet.h"

#define READ_MS 20000
#define REDIRECTS 5

typedef struct Link {
    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_x509_crt roots;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    int tls, tlsMade;
} Link;

static void link_close(Link *l) {
    if (l->tls)
        mbedtls_ssl_close_notify(&l->ssl);
    if (l->tlsMade) {
        mbedtls_ssl_free(&l->ssl);
        mbedtls_ssl_config_free(&l->conf);
        mbedtls_x509_crt_free(&l->roots);
        mbedtls_ctr_drbg_free(&l->drbg);
        mbedtls_entropy_free(&l->entropy);
    }
    mbedtls_net_free(&l->net);
    memset(l, 0, sizeof *l);
}

static int link_open(Link *l, const char *host, int port, int tls) {
    char portText[8];
    static const char pers[] = "g64coopdx update";
    memset(l, 0, sizeof *l);
    mbedtls_net_init(&l->net);
    snprintf(portText, sizeof portText, "%d", port);
    if (mbedtls_net_connect(&l->net, host, portText, MBEDTLS_NET_PROTO_TCP) != 0)
        return -1;
    if (!tls)
        return 0;
    mbedtls_ssl_init(&l->ssl);
    mbedtls_ssl_config_init(&l->conf);
    mbedtls_x509_crt_init(&l->roots);
    mbedtls_entropy_init(&l->entropy);
    mbedtls_ctr_drbg_init(&l->drbg);
    l->tlsMade = 1;
    if (psa_crypto_init() != PSA_SUCCESS
        || mbedtls_ctr_drbg_seed(&l->drbg, mbedtls_entropy_func, &l->entropy, (const unsigned char *)pers,
                                 sizeof pers - 1) != 0
        || ap_tls_roots(&l->roots) == 0
        || mbedtls_ssl_config_defaults(&l->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                       MBEDTLS_SSL_PRESET_DEFAULT) != 0)
        return -1;
    mbedtls_ssl_conf_authmode(&l->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&l->conf, &l->roots, NULL);
    mbedtls_ssl_conf_rng(&l->conf, mbedtls_ctr_drbg_random, &l->drbg);
    mbedtls_ssl_conf_read_timeout(&l->conf, READ_MS);
    if (mbedtls_ssl_setup(&l->ssl, &l->conf) != 0 || mbedtls_ssl_set_hostname(&l->ssl, host) != 0)
        return -1;
    mbedtls_ssl_set_bio(&l->ssl, &l->net, mbedtls_net_send, mbedtls_net_recv, mbedtls_net_recv_timeout);
    l->tls = 1;
    for (;;) {
        int r = mbedtls_ssl_handshake(&l->ssl);
        if (r == 0)
            return 0;
        if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE) {
            l->tls = 0;
            return -1;
        }
    }
}

static int link_send(Link *l, const char *buf, size_t len) {
    size_t at = 0;
    while (at < len) {
        int r = l->tls ? mbedtls_ssl_write(&l->ssl, (const unsigned char *)buf + at, len - at)
                       : mbedtls_net_send(&l->net, (const unsigned char *)buf + at, len - at);
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)
            continue;
        if (r <= 0)
            return -1;
        at += (size_t)r;
    }
    return 0;
}

/* Returns the bytes read, 0 at the stream's end, or -1 on an error or a time-out. */
static int link_recv(Link *l, uint8_t *buf, size_t cap) {
    for (;;) {
        int r = l->tls ? mbedtls_ssl_read(&l->ssl, buf, cap) : mbedtls_net_recv_timeout(&l->net, buf, cap, READ_MS);
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE
            || r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET)
            continue;
        if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
            return 0;
        return r >= 0 ? r : -1;
    }
}

/* The body's bytes go through here: counted, held to the most, and handed on. */
static int body(void *ctx, const uint8_t *data, size_t len) {
    UpGet *g = ctx;
    if (g->cancel && *g->cancel)
        return -1;
    if (len > g->max - g->got)
        return -1;
    g->got += len;
    return len ? g->data(g->ctx, data, len) : 0;
}

/* One request. Returns 0 when the body came whole, 1 with a redirect in next, or -1. */
static int get_once(const char *url, UpGet *g, char *next, size_t nextCap) {
    int scheme, port, r = -1, headLen = 0;
    char host[UP_HOST_MAX], path[UP_URL_MAX], req[UP_URL_MAX + 512];
    uint8_t *buf = malloc(UP_HEAD_MAX + 1);
    size_t have = 0;
    UpHead head;
    Link l;
    if (!buf)
        return -1;
    memset(&l, 0, sizeof l);
    if (up_url_parse(url, &scheme, host, sizeof host, &port, path, sizeof path) != 0
        || (scheme == 1 && !g->allowHttp))
        goto done;
    if (link_open(&l, host, port, scheme == 2) != 0)
        goto done;
    /* Nothing that names the player: a generic agent and the request's own facts. */
    if (port == (scheme == 2 ? 443 : 80))
        snprintf(req, sizeof req, "GET %s HTTP/1.1\r\nHost: %s\r\n", path, host);
    else
        snprintf(req, sizeof req, "GET %s HTTP/1.1\r\nHost: %s:%d\r\n", path, host, port);
    snprintf(req + strlen(req), sizeof req - strlen(req),
             "User-Agent: g64coopdx-update\r\nAccept: %s\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
             g->accept ? g->accept : "*/*");
    if (link_send(&l, req, strlen(req)) != 0)
        goto done;
    while (headLen == 0) {
        int n;
        if (have >= UP_HEAD_MAX || (g->cancel && *g->cancel))
            goto done;
        n = link_recv(&l, buf + have, UP_HEAD_MAX - have);
        if (n <= 0)
            goto done;
        have += (size_t)n;
        headLen = up_http_head((const char *)buf, have, &head);
        if (headLen < 0)
            goto done;
    }
    if (head.status == 301 || head.status == 302 || head.status == 303 || head.status == 307
        || head.status == 308) {
        r = up_url_join(url, head.location, next, nextCap) == 0 ? 1 : -1;
        goto done;
    }
    if (head.status != 200 || (head.length >= 0 && (unsigned long long)head.length > g->max))
        goto done;
    g->got = 0;
    g->total = head.length;
    {
        UpChunks ch;
        size_t rest = have - (size_t)headLen;
        int ended = 0;
        uint8_t *at = buf + headLen;
        up_chunks_init(&ch);
        for (;;) {
            int n;
            if (rest) {
                if (head.chunked) {
                    int c = up_chunks_feed(&ch, at, rest, body, g);
                    if (c < 0)
                        goto done;
                    ended = c == 1;
                } else {
                    if (head.length >= 0 && rest > (unsigned long long)head.length - g->got)
                        goto done;
                    if (body(g, at, rest) != 0)
                        goto done;
                    ended = head.length >= 0 && g->got == (unsigned long long)head.length;
                }
            }
            if (ended || (!head.chunked && head.length == 0))
                break;
            n = link_recv(&l, buf, UP_HEAD_MAX);
            if (n < 0)
                goto done;
            if (n == 0) {
                /* The stream's end ends the body only when it gave no length. */
                ended = !head.chunked && head.length < 0;
                break;
            }
            at = buf;
            rest = (size_t)n;
        }
        r = ended || (!head.chunked && head.length == 0) ? 0 : -1;
    }
done:
    link_close(&l);
    free(buf);
    return r;
}

int up_get(const char *url, UpGet *g) {
    char now[UP_URL_MAX], next[UP_URL_MAX];
    int k;
    if (strlen(url) >= sizeof now)
        return -1;
    strcpy(now, url);
    for (k = 0; k <= REDIRECTS; k++) {
        int r;
        g->got = 0;
        g->total = -1;
        r = get_once(now, g, next, sizeof next);
        if (r <= 0)
            return r;
        strcpy(now, next);
    }
    return -1;
}
