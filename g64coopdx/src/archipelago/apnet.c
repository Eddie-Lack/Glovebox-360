/* The Archipelago client's connection (apnet.h). */
#include "apnet.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#else
#include <pthread.h>
#endif

#include <mbedtls/base64.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include "apws.h"

#define DEFAULT_PORT 38281
#define QUEUE 256
#define READ_CHUNK 16384
/* The most bytes waiting to be read into messages: a whole message and a frame's head. */
#define READ_MAX (AP_WS_MAX_MESSAGE + 64)

#ifdef _WIN32
typedef CRITICAL_SECTION Lock;
static void lock_init(Lock *l) { InitializeCriticalSection(l); }
static void lock_free(Lock *l) { DeleteCriticalSection(l); }
static void lock(Lock *l) { EnterCriticalSection(l); }
static void unlock(Lock *l) { LeaveCriticalSection(l); }
#else
typedef pthread_mutex_t Lock;
static void lock_init(Lock *l) { pthread_mutex_init(l, NULL); }
static void lock_free(Lock *l) { pthread_mutex_destroy(l); }
static void lock(Lock *l) { pthread_mutex_lock(l); }
static void unlock(Lock *l) { pthread_mutex_unlock(l); }
#endif

typedef struct Message {
    char *text;
    size_t len;
} Message;

struct ApNet {
    char host[AP_NET_HOST_MAX];
    int port, scheme;
    Lock lock;
    int state, error, stop;
    int finished; /* the thread has ended */
    int orphan;   /* ap_net_stop has left: the thread frees the connection when it ends */
    int threaded; /* a thread runs the connection (not for an address that didn't parse) */
    Message in[QUEUE], out[QUEUE];
    int inCount, outCount;
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
#endif
    /* The thread's own. */
    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_x509_crt roots;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    int tls;
    ApWs ws;
    uint8_t *rbuf;
    size_t rlen;
};

/* 1 when text starts with a prefix, without regard to the case of its letters. */
static int same_start(const char *text, const char *prefix) {
    for (; *prefix; text++, prefix++)
        if (tolower((unsigned char)*text) != *prefix)
            return 0;
    return 1;
}

int ap_net_parse(const char *address, char *host, size_t hostCap, int *port, int *scheme) {
    const char *p = address, *colon;
    size_t n;
    *scheme = 0;
    *port = DEFAULT_PORT;
    while (*p == ' ')
        p++;
    /* A scheme counts in any case: a controller types capitals. */
    if (same_start(p, "ws://")) {
        *scheme = 1;
        p += 5;
    } else if (same_start(p, "wss://")) {
        *scheme = 2;
        p += 6;
    } else if (same_start(p, "archipelago://")) {
        p += 14;
    }
    colon = strchr(p, ':');
    n = colon ? (size_t)(colon - p) : strlen(p);
    while (!colon && n && (p[n - 1] == ' ' || p[n - 1] == '/'))
        n--;
    if (n == 0 || n >= hostCap)
        return -1;
    memcpy(host, p, n);
    host[n] = 0;
    for (n = 0; host[n]; n++)
        if (!isalnum((unsigned char)host[n]) && host[n] != '.' && host[n] != '-' && host[n] != '_')
            return -1;
    if (colon) {
        char *end;
        long v = strtol(colon + 1, &end, 10);
        while (*end == '/' || *end == ' ')
            end++;
        if (end == colon + 1 || *end || v <= 0 || v > 65535)
            return -1;
        *port = (int)v;
    }
    return 0;
}

static void set_state(ApNet *n, int state, int error) {
    lock(&n->lock);
    n->state = state;
    if (error)
        n->error = error;
    unlock(&n->lock);
}

static int stopping(ApNet *n) {
    int s;
    lock(&n->lock);
    s = n->stop;
    unlock(&n->lock);
    return s;
}

/* The system's roots (apnet.h). The updater (src/update) uses them too. */
int ap_tls_roots(struct mbedtls_x509_crt *roots) {
    int loaded = 0;
    const char *extra = getenv("G64_AP_CA_FILE");
#ifdef _WIN32
    HCERTSTORE store = CertOpenSystemStoreW(0, L"ROOT");
    if (store) {
        PCCERT_CONTEXT c = NULL;
        while ((c = CertEnumCertificatesInStore(store, c)) != NULL)
            if (mbedtls_x509_crt_parse_der(roots, c->pbCertEncoded, c->cbCertEncoded) == 0)
                loaded++;
        CertCloseStore(store, 0);
    }
#else
    static const char *const files[] = {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
                                        "/etc/ssl/ca-bundle.pem", "/etc/pki/tls/cacert.pem", "/etc/ssl/cert.pem"};
    size_t k;
    for (k = 0; k < sizeof files / sizeof files[0] && !loaded; k++)
        if (mbedtls_x509_crt_parse_file(roots, files[k]) >= 0 && roots->version)
            loaded = 1;
#endif
    if (extra && *extra && mbedtls_x509_crt_parse_file(roots, extra) >= 0)
        loaded++;
    return loaded;
}

static int raw_send(ApNet *n, const uint8_t *buf, size_t len) {
    size_t at = 0;
    while (at < len) {
        int r = n->tls ? mbedtls_ssl_write(&n->ssl, buf + at, len - at)
                       : mbedtls_net_send(&n->net, buf + at, len - at);
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)
            continue;
        if (r <= 0)
            return -1;
        at += (size_t)r;
    }
    return 0;
}

/* Reads what has come, waiting up to ms. Returns the bytes read, 0 on a time-out, -1 when the stream ended. */
static int raw_recv(ApNet *n, uint8_t *buf, size_t cap, uint32_t ms) {
    int r;
    if (n->tls) {
        mbedtls_ssl_conf_read_timeout(&n->conf, ms);
        r = mbedtls_ssl_read(&n->ssl, buf, cap);
        if (r == MBEDTLS_ERR_SSL_TIMEOUT || r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE
            || r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET)
            return 0;
    } else {
        r = mbedtls_net_recv_timeout(&n->net, buf, cap, ms);
        if (r == MBEDTLS_ERR_SSL_TIMEOUT || r == MBEDTLS_ERR_SSL_WANT_READ)
            return 0;
    }
    return r > 0 ? r : -1;
}

static void close_link(ApNet *n) {
    if (n->tls) {
        mbedtls_ssl_close_notify(&n->ssl);
        mbedtls_ssl_free(&n->ssl);
        mbedtls_ssl_config_free(&n->conf);
        n->tls = 0;
    }
    mbedtls_net_free(&n->net);
    ap_ws_free(&n->ws);
    n->rlen = 0;
}

/* TCP, TLS when asked, and the WebSocket's upgrade. Returns 0, or an error. */
static int open_link(ApNet *n, int tls) {
    char port[8], key[AP_WS_KEY_LEN + 1], req[1024];
    unsigned char raw[16];
    size_t klen;
    int r, total = 0, waited = 0;
    mbedtls_net_init(&n->net);
    ap_ws_init(&n->ws);
    snprintf(port, sizeof port, "%d", n->port);
    if (mbedtls_net_connect(&n->net, n->host, port, MBEDTLS_NET_PROTO_TCP) != 0)
        return AP_NET_ERR_CONNECT;
    if (tls) {
        mbedtls_ssl_init(&n->ssl);
        mbedtls_ssl_config_init(&n->conf);
        n->tls = 1;
        if (mbedtls_ssl_config_defaults(&n->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) != 0)
            return AP_NET_ERR_TLS;
        mbedtls_ssl_conf_authmode(&n->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&n->conf, &n->roots, NULL);
        mbedtls_ssl_conf_rng(&n->conf, mbedtls_ctr_drbg_random, &n->drbg);
        if (mbedtls_ssl_setup(&n->ssl, &n->conf) != 0 || mbedtls_ssl_set_hostname(&n->ssl, n->host) != 0)
            return AP_NET_ERR_TLS;
        mbedtls_ssl_set_bio(&n->ssl, &n->net, mbedtls_net_send, mbedtls_net_recv, mbedtls_net_recv_timeout);
        mbedtls_ssl_conf_read_timeout(&n->conf, 10000);
        while ((r = mbedtls_ssl_handshake(&n->ssl)) != 0)
            if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE)
                return AP_NET_ERR_TLS;
    }
    if (mbedtls_ctr_drbg_random(&n->drbg, raw, sizeof raw) != 0
        || mbedtls_base64_encode((unsigned char *)key, sizeof key, &klen, raw, sizeof raw) != 0
        || ap_ws_request(req, sizeof req, n->host, n->port, "/", key) < 0)
        return AP_NET_ERR_UPGRADE;
    if (raw_send(n, (const uint8_t *)req, strlen(req)) < 0)
        return AP_NET_ERR_CONNECT;
    /* The answer's head, then perhaps the first frames after it. */
    for (;;) {
        int got = raw_recv(n, n->rbuf + total, 8192 - (size_t)total, 200);
        if (got < 0)
            return AP_NET_ERR_UPGRADE;
        if (got == 0) {
            if ((waited += 200) > 10000 || stopping(n))
                return AP_NET_ERR_UPGRADE;
            continue;
        }
        total += got;
        r = ap_ws_answer(&n->ws, (const char *)n->rbuf, (size_t)total, key);
        if (r < 0)
            return AP_NET_ERR_UPGRADE;
        if (r > 0) {
            memmove(n->rbuf, n->rbuf + r, (size_t)(total - r));
            n->rlen = (size_t)(total - r);
            return 0;
        }
        if (total >= 8192)
            return AP_NET_ERR_UPGRADE;
    }
}

static int send_frame(ApNet *n, int opcode, const uint8_t *data, size_t len) {
    uint8_t mask[4];
    uint8_t *frame = malloc(len + 16);
    int k, r;
    if (!frame)
        return -1;
    if (mbedtls_ctr_drbg_random(&n->drbg, mask, 4) != 0) {
        free(frame);
        return -1;
    }
    k = ap_ws_frame(opcode, data, len, mask, frame, len + 16);
    r = k < 0 ? -1 : raw_send(n, frame, (size_t)k);
    free(frame);
    return r;
}

/* Sends what waits in the queue. Returns -1 when the stream failed. */
static int flush_out(ApNet *n) {
    for (;;) {
        Message m;
        lock(&n->lock);
        if (n->outCount == 0) {
            unlock(&n->lock);
            return 0;
        }
        m = n->out[0];
        memmove(n->out, n->out + 1, sizeof(Message) * (size_t)(n->outCount - 1));
        n->outCount--;
        unlock(&n->lock);
        if (send_frame(n, AP_WS_TEXT, (const uint8_t *)m.text, m.len) < 0) {
            free(m.text);
            return -1;
        }
        free(m.text);
    }
}

static int deliver(ApNet *n, const uint8_t *data, size_t len) {
    char *t = malloc(len + 1);
    int ok;
    if (!t)
        return -1;
    memcpy(t, data, len);
    t[len] = 0;
    lock(&n->lock);
    ok = n->inCount < QUEUE;
    if (ok) {
        n->in[n->inCount].text = t;
        n->in[n->inCount].len = len;
        n->inCount++;
    }
    unlock(&n->lock);
    if (!ok)
        free(t);
    return ok ? 0 : -1;
}

/* Reads and hands on messages until the stream ends or the client stops. Returns an error, or 0 on a stop. */
static int pump(ApNet *n) {
    for (;;) {
        size_t used;
        ApWsMessage m;
        int r, got;
        if (stopping(n))
            return 0;
        if (flush_out(n) < 0)
            return AP_NET_ERR_STREAM;
        /* Whole messages already read. */
        while ((r = ap_ws_next(&n->ws, n->rbuf, n->rlen, &used, &m)) == 1) {
            if (m.opcode == AP_WS_TEXT && deliver(n, m.data, m.len) < 0)
                return AP_NET_ERR_STREAM;
            if (m.opcode == AP_WS_PING && send_frame(n, AP_WS_PONG, m.data, m.len) < 0)
                return AP_NET_ERR_STREAM;
            if (m.opcode == AP_WS_CLOSE) {
                send_frame(n, AP_WS_CLOSE, NULL, 0);
                return AP_NET_ERR_STREAM;
            }
            memmove(n->rbuf, n->rbuf + used, n->rlen - used);
            n->rlen -= used;
        }
        if (r < 0)
            return AP_NET_ERR_STREAM;
        memmove(n->rbuf, n->rbuf + used, n->rlen - used);
        n->rlen -= used;
        if (n->rlen + READ_CHUNK > READ_MAX)
            return AP_NET_ERR_STREAM;
        got = raw_recv(n, n->rbuf + n->rlen, READ_CHUNK, 20);
        if (got < 0)
            return AP_NET_ERR_STREAM;
        n->rlen += (size_t)got;
    }
}

static void free_net(ApNet *n) {
    int k;
    for (k = 0; k < n->inCount; k++)
        free(n->in[k].text);
    for (k = 0; k < n->outCount; k++)
        free(n->out[k].text);
    lock_free(&n->lock);
    free(n->rbuf);
    free(n);
}

#ifdef _WIN32
static DWORD WINAPI run(LPVOID arg)
#else
static void *run(void *arg)
#endif
{
    ApNet *n = arg;
    int err, tries[2], k, count = 0;
    static const char pers[] = "g64coopdx archipelago";
    mbedtls_x509_crt_init(&n->roots);
    mbedtls_entropy_init(&n->entropy);
    mbedtls_ctr_drbg_init(&n->drbg);
    if (psa_crypto_init() != PSA_SUCCESS
        || mbedtls_ctr_drbg_seed(&n->drbg, mbedtls_entropy_func, &n->entropy, (const unsigned char *)pers,
                                 sizeof pers - 1) != 0) {
        set_state(n, AP_NET_CLOSED, AP_NET_ERR_TLS);
        goto done;
    }
    ap_tls_roots(&n->roots);
    if (n->scheme == 1)
        tries[count++] = 0;
    else if (n->scheme == 2)
        tries[count++] = 1;
    else {
        tries[count++] = 0;
        tries[count++] = 1;
    }
    err = AP_NET_ERR_CONNECT;
    for (k = 0; k < count; k++) {
        err = open_link(n, tries[k]);
        if (err == 0)
            break;
        close_link(n);
        if (stopping(n))
            break;
    }
    if (err) {
        set_state(n, AP_NET_CLOSED, err);
        goto done;
    }
    set_state(n, AP_NET_OPEN, 0);
    err = pump(n);
    close_link(n);
    set_state(n, AP_NET_CLOSED, err);
done:
    mbedtls_x509_crt_free(&n->roots);
    mbedtls_ctr_drbg_free(&n->drbg);
    mbedtls_entropy_free(&n->entropy);
    {
        int orphan;
        lock(&n->lock);
        n->finished = 1;
        orphan = n->orphan;
        unlock(&n->lock);
        if (orphan)
            free_net(n);
    }
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

ApNet *ap_net_start(const char *address) {
    ApNet *n = calloc(1, sizeof *n);
    if (!n)
        return NULL;
    n->rbuf = malloc(READ_MAX);
    if (!n->rbuf) {
        free(n);
        return NULL;
    }
    lock_init(&n->lock);
    if (ap_net_parse(address, n->host, sizeof n->host, &n->port, &n->scheme) < 0) {
        n->state = AP_NET_CLOSED;
        n->error = AP_NET_ERR_ADDRESS;
        return n;
    }
#ifdef _WIN32
    n->thread = CreateThread(NULL, 0, run, n, 0, NULL);
    if (!n->thread) {
#else
    if (pthread_create(&n->thread, NULL, run, n) != 0) {
#endif
        lock_free(&n->lock);
        free(n->rbuf);
        free(n);
        return NULL;
    }
    n->threaded = 1;
    return n;
}

int ap_net_state(ApNet *n) {
    int s;
    lock(&n->lock);
    s = n->state;
    unlock(&n->lock);
    return s;
}

int ap_net_error(ApNet *n) {
    int e;
    lock(&n->lock);
    e = n->error;
    unlock(&n->lock);
    return e;
}

int ap_net_send(ApNet *n, const char *text) {
    size_t len = strlen(text);
    char *t;
    int ok;
    if (len > AP_WS_MAX_MESSAGE)
        return -1;
    t = malloc(len + 1);
    if (!t)
        return -1;
    memcpy(t, text, len + 1);
    lock(&n->lock);
    ok = n->state != AP_NET_CLOSED && n->outCount < QUEUE;
    if (ok) {
        n->out[n->outCount].text = t;
        n->out[n->outCount].len = len;
        n->outCount++;
    }
    unlock(&n->lock);
    if (!ok)
        free(t);
    return ok ? 0 : -1;
}

char *ap_net_receive(ApNet *n, size_t *len) {
    char *t = NULL;
    lock(&n->lock);
    if (n->inCount > 0) {
        t = n->in[0].text;
        *len = n->in[0].len;
        memmove(n->in, n->in + 1, sizeof(Message) * (size_t)(n->inCount - 1));
        n->inCount--;
    }
    unlock(&n->lock);
    return t;
}

/* Stops the connection. A thread that ends within a moment is waited for. One that is stuck, such as in a TCP connect
   to a host that never answers, is left to end on its own and free the connection then: the caller never waits for
   the network. */
void ap_net_stop(ApNet *n) {
    int started, tries, finished = 0;
    if (!n)
        return;
    lock(&n->lock);
    n->stop = 1;
    started = n->threaded;
    unlock(&n->lock);
    if (!started) {
        free_net(n);
        return;
    }
    for (tries = 0; tries < 25 && !finished; tries++) {
        lock(&n->lock);
        finished = n->finished;
        unlock(&n->lock);
        if (!finished) {
#ifdef _WIN32
            Sleep(10);
#else
            struct timespec t = {0, 10000000};
            nanosleep(&t, NULL);
#endif
        }
    }
    if (finished) {
#ifdef _WIN32
        WaitForSingleObject(n->thread, INFINITE);
        CloseHandle(n->thread);
#else
        pthread_join(n->thread, NULL);
#endif
        free_net(n);
        return;
    }
    lock(&n->lock);
    finished = n->finished;
    if (!finished)
        n->orphan = 1;
    unlock(&n->lock);
#ifdef _WIN32
    CloseHandle(n->thread);
#else
    pthread_detach(n->thread);
#endif
    if (finished)
        free_net(n);
}
