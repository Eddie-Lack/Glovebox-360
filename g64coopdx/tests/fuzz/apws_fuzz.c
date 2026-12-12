/* A libFuzzer target for the Archipelago client's WebSocket (src/archipelago/apws.c): the answer to the upgrade, and
 * the server's frames with permessage-deflate on, read in chunks whose size the input's first byte sets. Nothing may
 * read outside the input, and a message must stay within the limit.
 *
 * Build and run: make fuzz-apws (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/archipelago/apws.h"

static const char KEY[] = "dGhlIHNhbXBsZSBub25jZQ==";
static const char ANSWER[] = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                             "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"
                             "Sec-WebSocket-Extensions: permessage-deflate\r\n\r\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ApWs ws;
    uint8_t *buf;
    size_t have = 0, at = 1, chunk;
    if (size < 1)
        return 0;
    ap_ws_init(&ws);
    if (data[0] & 0x80) {
        int r = ap_ws_answer(&ws, (const char *)data + 1, size - 1, KEY);
        if (r > (int)(size - 1))
            abort();
        ap_ws_free(&ws);
        return 0;
    }
    if (ap_ws_answer(&ws, ANSWER, sizeof ANSWER - 1, KEY) <= 0)
        abort();
    chunk = (size_t)(data[0] & 0x7F) + 1;
    buf = malloc(size);
    if (!buf)
        return 0;
    while (at < size || have) {
        size_t take = size - at < chunk ? size - at : chunk, used;
        ApWsMessage m;
        int r;
        memcpy(buf + have, data + at, take);
        have += take;
        at += take;
        r = ap_ws_next(&ws, buf, have, &used, &m);
        if (r < 0)
            break;
        if (used > have || (r == 1 && m.len > AP_WS_MAX_MESSAGE))
            abort();
        memmove(buf, buf + used, have - used);
        have -= used;
        if (r == 0 && take == 0)
            break;
    }
    free(buf);
    ap_ws_free(&ws);
    return 0;
}
