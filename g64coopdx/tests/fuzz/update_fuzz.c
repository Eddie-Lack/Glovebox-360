/* The updater's readers under libFuzzer (src/update/upcore.h). One file makes five targets; UPDATE_FUZZ picks the
 * reader:
 *   1 the release list (JSON)
 *   2 SHA256SUMS after its signature, and the marker file
 *   3 URLs, a redirect's Location, an HTTP answer's head and a chunked body
 *   4 a zip archive
 *   5 a tar.gz archive
 * The archive readers' sink checks each path the reader hands on, and every byte count. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/update/upcore.h"

static unsigned long long bytes;
static int open_entry;

static int sink_begin(void *ctx, const char *path, int folder, int executable) {
    (void)ctx;
    (void)folder;
    (void)executable;
    if (!up_path_ok(path) || open_entry)
        abort();
    open_entry = 1;
    return 0;
}

static int sink_data(void *ctx, const uint8_t *data, size_t len) {
    (void)ctx;
    (void)data;
    if (!open_entry)
        abort();
    bytes += len;
    if (bytes > UP_TOTAL_MAX)
        abort();
    return 0;
}

static int sink_end(void *ctx) {
    (void)ctx;
    if (!open_entry)
        abort();
    open_entry = 0;
    return 0;
}

static int discard(void *ctx, const uint8_t *data, size_t len) {
    (void)ctx;
    (void)data;
    bytes += len;
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
#if UPDATE_FUZZ == 1
    char tag[UP_TAG_MAX];
    if (up_release_parse((const char *)data, size, tag, sizeof tag) == 0) {
        int v[3];
        if (up_version_parse(tag, v) != 0)
            abort();
    }
#elif UPDATE_FUZZ == 2
    uint8_t hash[32];
    char asset[UP_ASSET_MAX];
    up_sums_find((const char *)data, size, "v0.18.2", "glover-forge-windows.zip", hash);
    if (up_marker_parse((const char *)data, size, asset, sizeof asset) == 0 && strlen(asset) >= UP_ASSET_MAX)
        abort();
#elif UPDATE_FUZZ == 3
    char text[UP_HEAD_MAX + 1], host[UP_HOST_MAX], path[UP_URL_MAX], out[UP_URL_MAX];
    int scheme, port;
    size_t n = size < UP_HEAD_MAX ? size : UP_HEAD_MAX;
    UpHead head;
    UpChunks c;
    memcpy(text, data, n);
    text[n] = 0;
    if (up_url_parse(text, &scheme, host, sizeof host, &port, path, sizeof path) == 0 && path[0] != '/')
        abort();
    up_url_join("https://github.com/a/b", text, out, sizeof out);
    if (up_http_head(text, n, &head) > 0 && strlen(head.location) >= UP_URL_MAX)
        abort();
    up_chunks_init(&c);
    bytes = 0;
    up_chunks_feed(&c, data, size, discard, NULL);
    if (bytes > size)
        abort();
#else
    UpSource src;
    UpSink sink = {NULL, sink_begin, sink_data, sink_end};
    bytes = 0;
    open_entry = 0;
    up_source_memory(&src, data, size);
#if UPDATE_FUZZ == 4
    up_zip_read(&src, &sink);
#else
    up_targz_read(&src, &sink);
#endif
#endif
    return 0;
}
