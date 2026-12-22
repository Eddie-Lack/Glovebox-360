/* The updater's HTTP GET over TLS (upnet.c). It needs mbedTLS. */
#ifndef G64_UPNET_H
#define G64_UPNET_H

#include "upcore.h"

typedef struct UpGet {
    UpData data;              /* takes the body's bytes; returns 0 to go on */
    void *ctx;
    unsigned long long max;   /* the most bytes the body may have */
    const char *accept;       /* the Accept header, or NULL for any */
    int allowHttp;            /* plain http:// too (tests only) */
    volatile int *cancel;     /* when not NULL and set, the GET stops */
    unsigned long long got;   /* the body's bytes so far */
    long long total;          /* its length, or -1 when the server didn't give it */
} UpGet;

/* GETs url, following up to 5 redirects. Only https:// unless allowHttp. Returns 0 when the whole body came, or -1. */
int up_get(const char *url, UpGet *g);

#endif
