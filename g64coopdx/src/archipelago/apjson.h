/* A bounded JSON reader and a small writer for the Archipelago client (docs/archipelago.md).
 *
 * The reader parses a whole text into a table of nodes. It never reads outside the text and never writes outside
 * the table. It refuses a text that is too deep, has too many nodes, or is not JSON. Strings stay in the text: a
 * caller copies one out with ap_json_string, which unescapes it into a buffer of a given size.
 *
 * The server's messages are untrusted. Every count and index that comes from them is checked here or by the caller. */
#ifndef APJSON_H
#define APJSON_H

#include <stddef.h>
#include <stdint.h>

#define AP_JSON_NULL 0
#define AP_JSON_FALSE 1
#define AP_JSON_TRUE 2
#define AP_JSON_NUMBER 3
#define AP_JSON_STRING 4
#define AP_JSON_ARRAY 5
#define AP_JSON_OBJECT 6

#define AP_JSON_MAX_DEPTH 32

typedef struct ApJsonNode {
    uint8_t type;
    uint32_t start, len; /* the node's text: a string's without its quotes */
    int32_t next;        /* the next node in the same array or object, or -1 */
    int32_t child;       /* an array's or object's first node, or -1; an object's nodes come in key, value pairs */
    int32_t count;       /* an array's items or an object's pairs */
} ApJsonNode;

typedef struct ApJson {
    const char *text;
    size_t len;
    ApJsonNode *nodes;
    int32_t max, used;
} ApJson;

/* Parses text (len bytes) into nodes (max of them). Returns 0 on success, -1 otherwise. Node 0 is the root. */
int ap_json_parse(ApJson *doc, const char *text, size_t len, ApJsonNode *nodes, int32_t max);

/* An object's value for a key, or -1. */
int32_t ap_json_get(const ApJson *doc, int32_t object, const char *key);
/* An array's item, or -1. */
int32_t ap_json_at(const ApJson *doc, int32_t array, int32_t index);
/* 1 when the node is of this type. A node of -1 is of no type. */
int ap_json_is(const ApJson *doc, int32_t node, int type);
/* A number that is a whole number in [-(2^53 - 1), 2^53 - 1]. Returns 0 on success. */
int ap_json_int(const ApJson *doc, int32_t node, int64_t *out);
/* A string, unescaped and ended with a 0, into out (cap bytes). Returns its length, or -1 when it is not a string,
   holds a 0, or doesn't fit. */
int ap_json_string(const ApJson *doc, int32_t node, char *out, size_t cap);
/* 1 when the node is a string equal to s. */
int ap_json_string_is(const ApJson *doc, int32_t node, const char *s);

/* The writer: text into a buffer of fixed size. An overflow sets failed and writes no more. */
typedef struct ApOut {
    char *buf;
    size_t cap, len;
    int failed;
} ApOut;

void ap_out_init(ApOut *o, char *buf, size_t cap);
void ap_out_raw(ApOut *o, const char *s);
void ap_out_string(ApOut *o, const char *s); /* a JSON string, quoted and escaped */
void ap_out_int(ApOut *o, int64_t v);
/* Ends the text with a 0. Returns its length, or -1 on an overflow. */
int ap_out_end(ApOut *o);

#endif
