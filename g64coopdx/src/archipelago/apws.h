/* The WebSocket part of the Archipelago client (RFC 6455, with permessage-deflate of RFC 7692), over any stream of
 * bytes. It holds no socket: apnet.c reads and writes the bytes.
 *
 * The client sends its messages uncompressed, which the extension allows. It inflates the server's compressed
 * messages, up to AP_WS_MAX_MESSAGE bytes. Everything from the server is checked: the answer to the upgrade, each
 * frame's header and length, the order of fragments, control frames, and the size of an inflated message. */
#ifndef APWS_H
#define APWS_H

#include <stddef.h>
#include <stdint.h>

#define AP_WS_MAX_MESSAGE (4u << 20)
#define AP_WS_KEY_LEN 24 /* a base64 key of 16 bytes */

#define AP_WS_TEXT 1
#define AP_WS_BINARY 2
#define AP_WS_CLOSE 8
#define AP_WS_PING 9
#define AP_WS_PONG 10

typedef struct ApWs {
    int deflate; /* the server agreed to permessage-deflate */
    void *inflater;
    uint8_t *msg; /* the message being put together, compressed or not */
    size_t msgLen, msgCap;
    int msgOpcode, msgCompressed, inMessage;
    uint8_t *out; /* the last message given back */
    size_t outCap;
} ApWs;

typedef struct ApWsMessage {
    int opcode;           /* AP_WS_TEXT, AP_WS_BINARY, AP_WS_CLOSE, AP_WS_PING or AP_WS_PONG */
    const uint8_t *data;  /* valid until the next call */
    size_t len;
} ApWsMessage;

void ap_ws_init(ApWs *ws);
void ap_ws_free(ApWs *ws);

/* The upgrade request for host:port and path, with the key (AP_WS_KEY_LEN characters made from 16 random bytes).
   Returns its length, or -1 when it doesn't fit or the host or path holds a character it may not. */
int ap_ws_request(char *out, size_t cap, const char *host, int port, const char *path, const char *key);
/* Checks the server's answer to the upgrade, from its first byte. Returns the length of the answer's head when it
   is complete and good, 0 when more bytes are needed, and -1 when it is refused or broken. */
int ap_ws_answer(ApWs *ws, const char *buf, size_t len, const char *key);
/* Reads the next whole message from buf. Returns 1 with a message, 0 when more bytes are needed, -1 on a broken
   stream. *used is the bytes taken from buf in every case but -1. */
int ap_ws_next(ApWs *ws, const uint8_t *buf, size_t len, size_t *used, ApWsMessage *out);
/* One frame of a whole message from the client, masked with mask. Returns its length, or -1 when it doesn't fit. */
int ap_ws_frame(int opcode, const uint8_t *payload, size_t len, const uint8_t mask[4], uint8_t *out, size_t cap);

#endif
