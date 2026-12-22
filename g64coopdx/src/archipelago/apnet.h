/* The Archipelago client's connection: TCP, TLS (mbedTLS) and the WebSocket (apws.h), on a thread of its own. The
 * game's thread sends and takes whole text messages through two queues and never waits on the network.
 *
 * An address is "host", "host:port", "ws://host:port" or "wss://host:port". Without a port it is 38281. Without
 * "ws://" or "wss://", the connection tries a plain WebSocket first and then TLS, as Archipelago's own client does.
 * TLS checks the server's certificate against the system's: on Windows its store of roots, on Linux its bundle.
 * G64_AP_CA_FILE names one more file of roots (for tests with a local server). */
#ifndef APNET_H
#define APNET_H

#include <stddef.h>

#define AP_NET_CONNECTING 0
#define AP_NET_OPEN 1
#define AP_NET_CLOSED 2 /* the connection ended, or never opened: see ap_net_error */

#define AP_NET_ERR_NONE 0
#define AP_NET_ERR_ADDRESS 1 /* the address is not one */
#define AP_NET_ERR_CONNECT 2 /* no TCP connection */
#define AP_NET_ERR_TLS 3     /* the TLS handshake or the certificate failed */
#define AP_NET_ERR_UPGRADE 4 /* the server refused the WebSocket */
#define AP_NET_ERR_STREAM 5  /* the server broke the WebSocket, or closed it */

#define AP_NET_HOST_MAX 256

typedef struct ApNet ApNet;

/* Parses an address. scheme is 0 for none, 1 for ws and 2 for wss. Returns 0, or -1 when it is not an address. */
int ap_net_parse(const char *address, char *host, size_t hostCap, int *port, int *scheme);
/* Starts a connection. Returns NULL without memory or a thread. */
ApNet *ap_net_start(const char *address);
int ap_net_state(ApNet *n);
int ap_net_error(ApNet *n);
/* Queues a text message. Returns 0, or -1 when the connection is closed or the queue is full. */
int ap_net_send(ApNet *n, const char *text);
/* Takes the oldest message received, which the caller frees, and its length. NULL when there is none. */
char *ap_net_receive(ApNet *n, size_t *len);
/* Closes the connection and waits for its thread. */
void ap_net_stop(ApNet *n);

/* Loads the system's roots of trust for TLS into roots (an mbedtls_x509_crt that mbedtls_x509_crt_init made), and the
   file G64_AP_CA_FILE names. Returns how many sources gave roots. */
struct mbedtls_x509_crt;
int ap_tls_roots(struct mbedtls_x509_crt *roots);

#endif
