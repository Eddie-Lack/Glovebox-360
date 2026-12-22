/* The updater's versions, release list, marker file and SHA256SUMS (upcore.h). */
#include "upcore.h"

#include <stdlib.h>
#include <string.h>

#include "../archipelago/apjson.h"
#include "../../third_party/monocypher/monocypher.h"

int up_version_parse(const char *tag, int out[3]) {
    const char *p = tag;
    int k;
    if (!tag || *p++ != 'v')
        return -1;
    for (k = 0; k < 3; k++) {
        int n = 0, digits = 0;
        while (*p >= '0' && *p <= '9' && digits < 6) {
            n = n * 10 + (*p++ - '0');
            digits++;
        }
        if (digits == 0 || digits > 5)
            return -1;
        out[k] = n;
        if (k < 2 && *p++ != '.')
            return -1;
    }
    return *p ? -1 : 0;
}

int up_version_newer(const char *tag, const char *current) {
    int a[3], b[3], k;
    if (up_version_parse(tag, a) != 0 || up_version_parse(current, b) != 0)
        return -1;
    for (k = 0; k < 3; k++)
        if (a[k] != b[k])
            return a[k] > b[k];
    return 0;
}

#define NODES 16384

int up_release_parse(const char *json, size_t len, char *tag, size_t cap) {
    ApJson doc;
    ApJsonNode *nodes;
    int32_t i, n;
    int v[3], result = -1;
    if (len > UP_JSON_MAX || cap < 2)
        return -1;
    nodes = malloc(sizeof *nodes * NODES);
    if (!nodes)
        return -1;
    if (ap_json_parse(&doc, json, len, nodes, NODES) != 0 || !ap_json_is(&doc, 0, AP_JSON_ARRAY))
        goto done;
    n = doc.nodes[0].count;
    for (i = 0; i < n; i++) {
        int32_t rel = ap_json_at(&doc, 0, i), t;
        char text[UP_TAG_MAX];
        if (!ap_json_is(&doc, rel, AP_JSON_OBJECT))
            goto done;
        if (ap_json_is(&doc, ap_json_get(&doc, rel, "draft"), AP_JSON_TRUE))
            continue;
        t = ap_json_get(&doc, rel, "tag_name");
        if (ap_json_string(&doc, t, text, sizeof text) < 0 || up_version_parse(text, v) != 0 || strlen(text) >= cap)
            goto done;
        strcpy(tag, text);
        result = 0;
        break;
    }
done:
    free(nodes);
    return result;
}

static int ends_with(const char *s, const char *end) {
    size_t a = strlen(s), b = strlen(end);
    return a >= b && !strcmp(s + a - b, end);
}

int up_marker_parse(const char *text, size_t len, char *asset, size_t cap) {
    size_t n = 0, k;
    while (n < len && text[n] != '\n' && text[n] != '\r')
        n++;
    /* Only line ends may follow the name. */
    for (k = n; k < len; k++)
        if (text[k] != '\n' && text[k] != '\r')
            return -1;
    if (n == 0 || n >= cap || n >= UP_ASSET_MAX)
        return -1;
    for (k = 0; k < n; k++) {
        char c = text[k];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'
              || c == '_'))
            return -1;
    }
    if (text[0] == '.' || text[0] == '-')
        return -1;
    memcpy(asset, text, n);
    asset[n] = 0;
    return ends_with(asset, ".zip") || ends_with(asset, ".tar.gz") ? 0 : -1;
}

int up_asset_native(const char *asset) {
#ifdef _WIN32
    return ends_with(asset, ".zip");
#else
    return ends_with(asset, ".tar.gz");
#endif
}

static int hex_value(int c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static int from_hex(const char *hex, uint8_t *out, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        int a = hex_value((unsigned char)hex[2 * i]), b = a < 0 ? -1 : hex_value((unsigned char)hex[2 * i + 1]);
        if (a < 0 || b < 0)
            return -1;
        out[i] = (uint8_t)(a << 4 | b);
    }
    return 0;
}

int up_hex32(const char *hex, uint8_t out[32]) {
    return from_hex(hex, out, 32);
}

int up_sums_find(const char *sums, size_t len, const char *tag, const char *asset, uint8_t hash[32]) {
    size_t at;
    int found = 0;
    char want[UP_TAG_MAX + 16];
    /* The signed text names its release: an older release's list can't stand in for a newer one. */
    if (len > UP_SUMS_MAX || strlen(tag) >= UP_TAG_MAX)
        return -1;
    strcpy(want, "version ");
    strcat(want, tag);
    for (at = 0; at < len;) {
        size_t end = at, n;
        while (end < len && sums[end] != '\n')
            end++;
        n = end - at;
        if (n && sums[at + n - 1] == '\r')
            n--;
        if (at == 0) {
            if (n != strlen(want) || memcmp(sums, want, n) != 0)
                return -1;
        } else if (n > 0) {
            uint8_t h[32];
            size_t nameLen = n > 66 ? n - 66 : 0;
            if (n < 67 || from_hex(sums + at, h, 32) != 0 || sums[at + 64] != ' ' || sums[at + 65] != ' ')
                return -1;
            if (nameLen == strlen(asset) && !memcmp(sums + at + 66, asset, nameLen)) {
                if (found)
                    return -1;
                memcpy(hash, h, 32);
                found = 1;
            }
        }
        at = end + 1;
    }
    return found ? 0 : -1;
}

int up_sums_check(const char *sums, size_t len, const char *sig, size_t sigLen, const uint8_t publicKey[32],
                  const char *tag, const char *asset, uint8_t hash[32]) {
    uint8_t signature[64];
    size_t k;
    if (len > UP_SUMS_MAX || sigLen < 128 || sigLen > 132 || from_hex(sig, signature, 64) != 0)
        return -1;
    for (k = 128; k < sigLen; k++)
        if (sig[k] != '\n' && sig[k] != '\r')
            return -1;
    if (crypto_eddsa_check(signature, publicKey, (const uint8_t *)sums, len) != 0)
        return -1;
    return up_sums_find(sums, len, tag, asset, hash);
}
