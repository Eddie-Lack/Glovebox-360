/* The Archipelago client against a real Archipelago server (tests/net/ap_live.sh starts one with a seed of two
 * Glover PC slots, Alpha and Beta, each with DeathLink). It uses the client's connection (apnet.c) and protocol
 * (approto.c), without the game:
 *   both slots connect and get their slot data;
 *   each checks all 54 of its locations and receives its 54 items, its starting key and its starting gate;
 *   Alpha connects again and gets the whole list and its checked locations back;
 *   Alpha's death reaches Beta, and Alpha doesn't take its own;
 *   a slot name that the room doesn't have is refused;
 *   with a second address, the same over TLS;
 *   a stop while a server takes the connection and never answers returns at once.
 *
 * Usage: ap_live ws://localhost:PORT [wss://localhost:PORT2]. It prints one line per check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void nap(void) { Sleep(20); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static void nap(void) { usleep(20000); }
#endif

#include "../../src/archipelago/apnet.h"
#include "../../src/archipelago/approto.h"

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    fflush(stdout);
    failed |= !ok;
}

typedef struct Client {
    ApNet *net;
    ApProto proto;
} Client;

/* Moves messages both ways for a while: until done() is true, or about ms milliseconds. */
static int pump(Client **cs, int n, int ms, int (*done)(Client **, int)) {
    int t, k;
    for (t = 0; t < ms / 20; t++) {
        for (k = 0; k < n; k++) {
            char *m;
            size_t len;
            while ((m = ap_net_receive(cs[k]->net, &len)) != NULL) {
                ap_proto_receive(&cs[k]->proto, m, len);
                free(m);
            }
            while ((m = ap_proto_take(&cs[k]->proto)) != NULL) {
                ap_net_send(cs[k]->net, m);
                free(m);
            }
        }
        if (done && done(cs, n))
            return 1;
        nap();
    }
    return done ? done(cs, n) : 1;
}

static int all_settled(Client **cs, int n) {
    int k;
    for (k = 0; k < n; k++)
        if (cs[k]->proto.state < AP_PROTO_READY && ap_net_state(cs[k]->net) != AP_NET_CLOSED)
            return 0;
    return 1;
}

static int all_items(Client **cs, int n) {
    int k;
    for (k = 0; k < n; k++)
        if (cs[k]->proto.itemCount < 56)
            return 0;
    return 1;
}

static int got_death(Client **cs, int n) {
    (void)n;
    return cs[1]->proto.deathsIn > 0;
}

static void open_client(Client *c, const char *address, const char *slot) {
    ap_proto_init(&c->proto, slot, "", "11111111-2222-4333-8444-555555555555", "");
    c->net = ap_net_start(address);
}

static void close_client(Client *c) {
    ap_net_stop(c->net);
    ap_proto_free(&c->proto);
}

/* The 54 locations: for each world, levels 1 to 3 and the bonus have an end and every garib, and the boss an end. */
static void check_all(Client *c) {
    int w, s;
    for (w = 0; w < 6; w++)
        for (s = 0; s < 5; s++) {
            int bit = w * 5 + s;
            ap_proto_check(&c->proto, bit * 1000);
            if (s != 3)
                ap_proto_check(&c->proto, bit * 1000 + 1);
        }
}

static int count_checked(const Client *c) {
    int i, n = 0;
    for (i = 0; i < AP_LOCATIONS; i++)
        n += ap_proto_checked(&c->proto, i);
    return n;
}

static void run(const char *address, const char *label) {
    Client a, b, x;
    Client *both[2] = {&a, &b}, *one[1];
    char what[200];
    int keys, gates;
    open_client(&a, address, "Alpha");
    open_client(&b, address, "Beta");
    pump(both, 2, 15000, all_settled);
    snprintf(what, sizeof what, "%s: Alpha and Beta connect and get their slot data", label);
    check(a.proto.state == AP_PROTO_READY && b.proto.state == AP_PROTO_READY && a.proto.slotData.deathLink == 1
              && a.proto.slotData.crystalsNeeded == 5 && a.proto.slotData.levelGates == 1,
          what);
    if (a.proto.state != AP_PROTO_READY || b.proto.state != AP_PROTO_READY) {
        close_client(&a);
        close_client(&b);
        return;
    }
    check_all(&a);
    check_all(&b);
    pump(both, 2, 15000, all_items);
    keys = 0;
    for (int w = 0; w < 6; w++)
        keys += ap_proto_count(&a.proto, AP_ITEM_KEY_FIRST + w) > 0;
    gates = 0;
    for (int g = 0; g < AP_GATES; g++)
        gates += ap_proto_count(&a.proto, AP_ITEM_GATE_FIRST + g) > 0;
    snprintf(what, sizeof what, "%s: each slot receives 56 items (Alpha %d, Beta %d), Alpha's 6 keys, 7 crystals and 17 gates",
             label, (int)a.proto.itemCount, (int)b.proto.itemCount);
    check(a.proto.itemCount == 56 && b.proto.itemCount == 56 && keys == 6 && gates == 17
              && ap_proto_count(&a.proto, AP_ITEM_CRYSTAL) == 7,
          what);
    /* DeathLink. */
    ap_proto_death(&a.proto, 1700000123.5);
    pump(both, 2, 5000, got_death);
    snprintf(what, sizeof what, "%s: Alpha's death reaches Beta, and Alpha doesn't take its own", label);
    check(b.proto.deathsIn == 1 && a.proto.deathsIn == 0, what);
    /* Alpha connects again. */
    close_client(&a);
    open_client(&a, address, "Alpha");
    one[0] = &a;
    pump(one, 1, 15000, all_settled);
    pump(one, 1, 1500, NULL);
    snprintf(what, sizeof what, "%s: Alpha connects again and gets its 56 items and 54 checked locations back",
             label);
    check(a.proto.state == AP_PROTO_READY && a.proto.itemCount == 56 && count_checked(&a) == 54, what);
    /* A slot the room doesn't have. */
    open_client(&x, address, "Nobody");
    one[0] = &x;
    pump(one, 1, 15000, all_settled);
    snprintf(what, sizeof what, "%s: an unknown slot is refused", label);
    check(x.proto.state == AP_PROTO_REFUSED && (x.proto.refusal & AP_REFUSED_SLOT), what);
    close_client(&x);
    close_client(&a);
    close_client(&b);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: ap_live ws://HOST:PORT [wss://HOST:PORT]\n");
        return 2;
    }
    run(argv[1], "plain");
    if (argc > 2)
        run(argv[2], "TLS");
    {
        ApNet *n = ap_net_start("wss://localhost:1");
        while (ap_net_state(n) != AP_NET_CLOSED)
            nap();
        check(ap_net_error(n) == AP_NET_ERR_CONNECT, "a port where no server listens fails to connect");
        ap_net_stop(n);
    }
#ifndef _WIN32
    {
        /* A port that takes the TCP connection and never answers: the upgrade waits, and a stop must not. */
        int fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
        struct sockaddr_in a;
        struct timespec t0, t1;
        ApNet *n;
        double ms;
        memset(&a, 0, sizeof a);
        a.sin_family = AF_INET;
        a.sin_port = htons(38293);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        if (bind(fd, (struct sockaddr *)&a, sizeof a) == 0 && listen(fd, 4) == 0) {
            n = ap_net_start("ws://localhost:38293");
            usleep(300000);
            clock_gettime(CLOCK_MONOTONIC, &t0);
            ap_net_stop(n);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
            check(ms < 500, "a stop while the server never answers returns at once");
        } else {
            check(0, "the silent test port opens");
        }
        close(fd);
    }
#endif
    printf("%s the client against a local Archipelago server\n", failed ? "FAIL" : "ok  ");
    return failed;
}
