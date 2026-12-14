/* The Archipelago client's parts without a server (src/archipelago): the JSON reader and writer, the WebSocket's
 * upgrade, frames and compression, the protocol through a whole connection, the save file, and addresses.
 * It prints one line per check and exits with 1 when one fails. make ap-test runs it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

#include "../../src/archipelago/apjson.h"
#include "../../src/archipelago/apnet.h"
#include "../../src/archipelago/approto.h"
#include "../../src/archipelago/apsave.h"
#include "../../src/archipelago/apws.h"

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed |= !ok;
}

static int parses(const char *text) {
    ApJsonNode nodes[256];
    ApJson d;
    return ap_json_parse(&d, text, strlen(text), nodes, 256) == 0;
}

static void json_tests(void) {
    ApJsonNode nodes[64];
    ApJson d;
    char s[64];
    int64_t v;
    const char *t = "[{\"cmd\":\"X\",\"n\":9007199254740991,\"f\":5.0,\"s\":\"a\\u00e9\\ud83d\\ude00\\n\",\"e\":[]}]";
    check(ap_json_parse(&d, t, strlen(t), nodes, 64) == 0, "json: a message parses");
    check(ap_json_int(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "n"), &v) == 0 && v == 9007199254740991LL,
          "json: the largest whole number");
    check(ap_json_int(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "f"), &v) == 0 && v == 5, "json: 5.0 is whole");
    check(ap_json_string(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "s"), s, sizeof s) == 8
              && memcmp(s, "a\xc3\xa9\xf0\x9f\x98\x80\n", 8) == 0,
          "json: escapes and a surrogate pair become UTF-8");
    check(ap_json_string(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "s"), s, 4) < 0, "json: a string too long for "
          "its buffer is refused");
    check(ap_json_at(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "e"), 0) == -1, "json: an empty array has no item");
    check(!parses("[1,]") && !parses("{\"a\"}") && !parses("[\"\\x\"]") && !parses("[01x]") && !parses("[1] 2")
              && !parses("[\"a") && !parses("") && !parses("[\"\x01\"]") && !parses("[-]") && !parses("[1.]"),
          "json: broken texts are refused");
    {
        char deep[80];
        memset(deep, '[', 40);
        memset(deep + 40, ']', 40);
        check(ap_json_parse(&d, deep, 66, nodes, 64) < 0 && !parses("[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]"
                                                                    "]]]]]]]]]]]]]]]]]]"),
              "json: a text deeper than 32 is refused");
    }
    check(ap_json_parse(&d, "[1,2,3]", 7, nodes, 3) < 0, "json: a text with more nodes than the table is refused");
    {
        const char *big = "[{\"n\":9007199254740992}]";
        ap_json_parse(&d, big, strlen(big), nodes, 64);
        check(ap_json_int(&d, ap_json_get(&d, ap_json_at(&d, 0, 0), "n"), &v) < 0, "json: 2^53 is refused");
    }
    {
        char buf[64];
        ApOut o;
        ap_out_init(&o, buf, sizeof buf);
        ap_out_string(&o, "a\"b\\c\n");
        ap_out_raw(&o, ",");
        ap_out_int(&o, -9007199254740991LL);
        check(ap_out_end(&o) > 0 && strcmp(buf, "\"a\\\"b\\\\c\\u000a\",-9007199254740991") == 0,
              "json: the writer escapes and writes numbers");
        ap_out_init(&o, buf, 4);
        ap_out_raw(&o, "abcd");
        check(ap_out_end(&o) < 0, "json: the writer stops at its buffer's end");
    }
}

/* Compresses a message as a server does with permessage-deflate. */
static size_t deflate_message(const char *text, uint8_t *out, size_t cap) {
    z_stream z;
    size_t n;
    memset(&z, 0, sizeof z);
    deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
    z.next_in = (Bytef *)text;
    z.avail_in = (uInt)strlen(text);
    z.next_out = out;
    z.avail_out = (uInt)cap;
    deflate(&z, Z_SYNC_FLUSH);
    n = cap - z.avail_out;
    deflateEnd(&z);
    return n - 4; /* without 00 00 FF FF */
}

/* A frame from the server: not masked. */
static size_t server_frame(int fin, int rsv1, int opcode, const uint8_t *p, size_t len, uint8_t *out) {
    size_t h = 2;
    out[0] = (uint8_t)(fin << 7 | rsv1 << 6 | opcode);
    if (len < 126) {
        out[1] = (uint8_t)len;
    } else {
        out[1] = 126;
        out[2] = (uint8_t)(len >> 8);
        out[3] = (uint8_t)len;
        h = 4;
    }
    memcpy(out + h, p, len);
    return h + len;
}

static void ws_tests(void) {
    /* The example of RFC 6455, section 1.3. */
    const char *key = "dGhlIHNhbXBsZSBub25jZQ==";
    const char *answer = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                         "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"
                         "Sec-WebSocket-Extensions: permessage-deflate; server_max_window_bits=12\r\n\r\nrest";
    const char *bad = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      "Sec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n";
    char req[512];
    ApWs ws;
    ApWsMessage m;
    uint8_t buf[70000], comp[1024];
    size_t used, n, k;
    int r;
    check(ap_ws_request(req, sizeof req, "localhost", 38281, "/", key) > 0 && strstr(req, "Sec-WebSocket-Key: " "dGhl"),
          "ws: the upgrade request");
    check(ap_ws_request(req, sizeof req, "bad host", 38281, "/", key) < 0
              && ap_ws_request(req, sizeof req, "h\r\nX", 1, "/", key) < 0,
          "ws: a host with a space or a line break is refused");
    ap_ws_init(&ws);
    r = ap_ws_answer(&ws, answer, strlen(answer), key);
    check(r == (int)strlen(answer) - 4 && ws.deflate, "ws: the RFC's answer is accepted, with permessage-deflate");
    check(ap_ws_answer(&ws, answer, 20, key) == 0, "ws: half an answer needs more");
    {
        ApWs w2;
        ap_ws_init(&w2);
        check(ap_ws_answer(&w2, bad, strlen(bad), key) < 0, "ws: a wrong Sec-WebSocket-Accept is refused");
        check(ap_ws_answer(&w2, "HTTP/1.1 200 OK\r\n\r\n", 19, key) < 0, "ws: a refused upgrade is refused");
        ap_ws_free(&w2);
    }
    /* A text frame, and a message in two fragments with a ping between them. */
    n = server_frame(1, 0, AP_WS_TEXT, (const uint8_t *)"[1]", 3, buf);
    check(ap_ws_next(&ws, buf, n, &used, &m) == 1 && m.opcode == AP_WS_TEXT && m.len == 3 && used == n,
          "ws: a text frame");
    n = server_frame(0, 0, AP_WS_TEXT, (const uint8_t *)"[1,", 3, buf);
    n += server_frame(1, 0, AP_WS_PING, (const uint8_t *)"p", 1, buf + n);
    k = n;
    n += server_frame(1, 0, 0, (const uint8_t *)"2]", 2, buf + n);
    r = ap_ws_next(&ws, buf, n, &used, &m);
    check(r == 1 && m.opcode == AP_WS_PING && used == k, "ws: a ping between fragments");
    r = ap_ws_next(&ws, buf + used, n - used, &used, &m);
    check(r == 1 && m.opcode == AP_WS_TEXT && m.len == 5 && memcmp(m.data, "[1,2]", 5) == 0,
          "ws: fragments make one message");
    /* Compressed messages, twice: the second uses the first's window. */
    {
        z_stream z;
        size_t c1, c2;
        const char *t1 = "[{\"cmd\":\"RoomInfo\"},{\"cmd\":\"RoomInfo\"}]";
        memset(&z, 0, sizeof z);
        deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
        z.next_in = (Bytef *)t1;
        z.avail_in = (uInt)strlen(t1);
        z.next_out = comp;
        z.avail_out = sizeof comp;
        deflate(&z, Z_SYNC_FLUSH);
        c1 = sizeof comp - z.avail_out - 4;
        n = server_frame(1, 1, AP_WS_TEXT, comp, c1, buf);
        r = ap_ws_next(&ws, buf, n, &used, &m);
        check(r == 1 && m.len == strlen(t1) && memcmp(m.data, t1, m.len) == 0, "ws: a compressed message");
        z.next_in = (Bytef *)t1;
        z.avail_in = (uInt)strlen(t1);
        z.next_out = comp;
        z.avail_out = sizeof comp;
        deflate(&z, Z_SYNC_FLUSH);
        c2 = sizeof comp - z.avail_out - 4;
        deflateEnd(&z);
        n = server_frame(1, 1, AP_WS_TEXT, comp, c2, buf);
        r = ap_ws_next(&ws, buf, n, &used, &m);
        check(r == 1 && c2 < c1 && m.len == strlen(t1) && memcmp(m.data, t1, m.len) == 0,
              "ws: a second compressed message that refers to the first");
    }
    (void)deflate_message;
    /* Broken frames. */
    buf[0] = 0x81;
    buf[1] = 0x81; /* masked */
    check(ap_ws_next(&ws, buf, 7, &used, &m) < 0, "ws: a masked frame from the server is refused");
    buf[0] = 0x80; /* a continuation outside a message */
    buf[1] = 0;
    check(ap_ws_next(&ws, buf, 2, &used, &m) < 0, "ws: a continuation without a message is refused");
    buf[0] = 0x89; /* a ping of 126 bytes */
    buf[1] = 126;
    buf[2] = 0;
    buf[3] = 126;
    check(ap_ws_next(&ws, buf, 4 + 126, &used, &m) < 0, "ws: a control frame longer than 125 is refused");
    buf[0] = 0x81;
    buf[1] = 127;
    memset(buf + 2, 0, 8);
    buf[3] = 1; /* 2^48 bytes */
    check(ap_ws_next(&ws, buf, 10, &used, &m) < 0, "ws: a frame longer than the limit is refused");
    buf[0] = 0xA1; /* RSV2 */
    buf[1] = 0;
    check(ap_ws_next(&ws, buf, 2, &used, &m) < 0, "ws: a frame with RSV2 is refused");
    /* A compressed message that inflates past the limit. */
    {
        size_t big = AP_WS_MAX_MESSAGE + 4096, c;
        char *zeros = calloc(1, big + 1);
        uint8_t *out = malloc(big);
        uint8_t *frame = malloc(big);
        z_stream z;
        ApWs w3;
        memset(zeros, 'a', big);
        memset(&z, 0, sizeof z);
        deflateInit2(&z, Z_BEST_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
        z.next_in = (Bytef *)zeros;
        z.avail_in = (uInt)big;
        z.next_out = out;
        z.avail_out = (uInt)big;
        deflate(&z, Z_SYNC_FLUSH);
        c = big - z.avail_out - 4;
        deflateEnd(&z);
        ap_ws_init(&w3);
        r = ap_ws_answer(&w3, answer, strlen(answer), key);
        frame[0] = 0xC1;
        frame[1] = 126;
        frame[2] = (uint8_t)(c >> 8);
        frame[3] = (uint8_t)c;
        memcpy(frame + 4, out, c);
        check(c < 65536 && ap_ws_next(&w3, frame, 4 + c, &used, &m) < 0, "ws: a message that inflates past 4 MB "
              "is refused");
        ap_ws_free(&w3);
        free(zeros);
        free(out);
        free(frame);
    }
    /* The client's frame is masked and reads back. */
    {
        const uint8_t mask[4] = {1, 2, 3, 4};
        uint8_t f[64];
        int len = ap_ws_frame(AP_WS_TEXT, (const uint8_t *)"hello", 5, mask, f, sizeof f);
        int ok = len == 11 && f[0] == 0x81 && f[1] == (0x80 | 5) && memcmp(f + 2, mask, 4) == 0;
        for (k = 0; ok && k < 5; k++)
            ok = (f[6 + k] ^ mask[k & 3]) == "hello"[k];
        check(ok, "ws: the client's frame is masked");
        check(ap_ws_frame(AP_WS_TEXT, (const uint8_t *)"hello", 5, mask, f, 10) < 0, "ws: a frame too big for its "
              "buffer is refused");
    }
    ap_ws_free(&ws);
}

/* Sends a message to the protocol and returns the next message it sends, which the caller frees. */
static char *feed(ApProto *p, const char *msg) {
    ap_proto_receive(p, msg, strlen(msg));
    return ap_proto_take(p);
}

static void proto_tests(void) {
    ApProto p;
    char *out, msg[2048];
    ap_proto_init(&p, "Glove", "pw", "00000000-0000-4000-8000-000000000000", "");
    out = feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\",\"password\":true,\"version\":{}}]");
    check(out && strstr(out, "\"cmd\":\"Connect\"") && strstr(out, "\"game\":\"Glover PC\"")
              && strstr(out, "\"name\":\"Glove\"") && strstr(out, "\"items_handling\":7") && p.state == 1,
          "proto: RoomInfo brings Connect");
    free(out);
    /* A check before the connection is ready waits. */
    ap_proto_check(&p, 5000);
    check(ap_proto_take(&p) == NULL, "proto: a check waits for the connection");
    out = feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"players\":[],\"missing_locations\":[],"
                   "\"checked_locations\":[7270000,123,7270001],\"slot_data\":{\"crystals_needed\":5,\"door_keys\":1,"
                   "\"garibsanity\":0,\"death_link\":1,\"starting_world\":2,\"slot_data_version\":1}}]");
    check(p.state == AP_PROTO_READY && p.slotData.crystalsNeeded == 5 && p.slotData.doorKeys == 1
              && p.slotData.deathLink == 1 && p.slotData.startingWorld == 2,
          "proto: Connected and its slot data");
    check(out && strstr(out, "ConnectUpdate") && strstr(out, "DeathLink"), "proto: DeathLink's tag is added");
    free(out);
    out = ap_proto_take(&p);
    check(out && strstr(out, "LocationChecks") && strstr(out, "7270000,7270001,7275000"),
          "proto: the checks so far are sent, with the server's own");
    free(out);
    check(ap_proto_checked(&p, 0) && ap_proto_checked(&p, 1) && !ap_proto_checked(&p, 123),
          "proto: the server's checked locations are kept, and ids outside the game's are not");
    /* Items in order. */
    out = feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":0,\"items\":[{\"item\":7270003,\"location\":5,\"player\":1,"
                   "\"flags\":1},{\"item\":7270030,\"location\":6,\"player\":2,\"flags\":1},{\"item\":42,"
                   "\"location\":7,\"player\":2,\"flags\":0}]}]");
    check(out == NULL && p.itemCount == 3 && ap_proto_count(&p, 3) == 1 && ap_proto_count(&p, 30) == 1,
          "proto: the whole list of items");
    out = feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":3,\"items\":[{\"item\":7270030,\"location\":8,"
                   "\"player\":2,\"flags\":1}]}]");
    check(out == NULL && p.itemCount == 4 && ap_proto_count(&p, 30) == 2, "proto: an item at the list's end");
    out = feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":9,\"items\":[{\"item\":7270030,\"location\":8,"
                   "\"player\":2,\"flags\":1}]}]");
    check(out && strstr(out, "\"Sync\"") && p.itemCount == 4, "proto: an index past the list's end asks for Sync");
    free(out);
    free(ap_proto_take(&p));
    out = feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":0,\"items\":[{\"item\":7270001}]}]");
    check(p.itemCount == 1 && ap_proto_count(&p, 30) == 0, "proto: index 0 starts the list again");
    free(out);
    out = feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":1,\"items\":[{\"item\":\"x\"}]}]");
    check(p.state == AP_PROTO_BROKEN, "proto: an item that is not a number breaks the connection");
    free(out);
    ap_proto_free(&p);

    /* A new connection: checks, the goal and DeathLink. */
    ap_proto_init(&p, "Glove", "", "u", "S1");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"slot_data\":"
                  "{\"crystals_needed\":7,\"door_keys\":0,\"garibsanity\":1,\"death_link\":1,\"starting_world\":0}}]"));
    free(ap_proto_take(&p));
    ap_proto_check(&p, 101);
    out = ap_proto_take(&p);
    check(out && strcmp(out, "[{\"cmd\":\"LocationChecks\",\"locations\":[7270101]}]") == 0, "proto: a check is sent");
    free(out);
    ap_proto_check(&p, 101);
    check(ap_proto_take(&p) == NULL, "proto: a check is sent once");
    ap_proto_goal(&p);
    out = ap_proto_take(&p);
    check(out && strstr(out, "\"status\":30"), "proto: the goal");
    free(out);
    ap_proto_death(&p, 1700000000.25);
    out = ap_proto_take(&p);
    check(out && strstr(out, "\"Bounce\"") && strstr(out, "\"time\":1700000000.250") && strstr(out, "\"source\":"
          "\"Glove\""), "proto: a death is bounced");
    free(out);
    free(feed(&p, "[{\"cmd\":\"Bounced\",\"tags\":[\"DeathLink\"],\"data\":{\"time\":1700000000.25,\"source\":"
                  "\"Glove\"}}]"));
    check(p.deathsIn == 0, "proto: this client's own death is not taken");
    free(feed(&p, "[{\"cmd\":\"Bounced\",\"tags\":[\"DeathLink\"],\"data\":{\"time\":1700000005.5,\"source\":"
                  "\"Other\"}}]"));
    free(feed(&p, "[{\"cmd\":\"Bounced\",\"tags\":[\"Other\"],\"data\":{\"time\":1700000006.5}}]"));
    check(p.deathsIn == 1, "proto: another player's death is taken, and other bounces are not");
    free(feed(&p, "[{\"cmd\":\"Bounced\",\"tags\":[\"DeathLink\"],\"data\":{\"time\":1700000009.5,\"source\":"
                  "\"Another\"}}]"));
    check(p.deathsIn == 1, "proto: a second death while one waits is not kept");
    free(feed(&p, "[{\"cmd\":\"RoomUpdate\",\"checked_locations\":[7270200]}]"));
    check(ap_proto_checked(&p, 200), "proto: RoomUpdate's checked locations");
    ap_proto_free(&p);

    /* Refusals and a seed that is not the save's. */
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"ConnectionRefused\",\"errors\":[\"InvalidSlot\",\"InvalidPassword\"]}]"));
    check(p.state == AP_PROTO_REFUSED && p.refusal == (AP_REFUSED_SLOT | AP_REFUSED_PASSWORD),
          "proto: a refusal and its reasons");
    ap_proto_free(&p);
    ap_proto_init(&p, "Glove", "", "u", "S2");
    out = feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]");
    check(out == NULL && p.state == AP_PROTO_WRONG_SEED, "proto: a room with another seed is not joined");
    ap_proto_free(&p);
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"slot_data\":"
                  "{\"crystals_needed\":9,\"door_keys\":0,\"garibsanity\":0,\"death_link\":0,\"starting_world\":0}}]"));
    check(p.state == AP_PROTO_BROKEN, "proto: slot data out of range breaks the connection");
    ap_proto_free(&p);
    snprintf(msg, sizeof msg, "not json");
    ap_proto_init(&p, "Glove", "", "u", "");
    check(ap_proto_receive(&p, msg, strlen(msg)) < 0 && p.state == AP_PROTO_WAIT_ROOM, "proto: a broken message is "
          "dropped");
    ap_proto_free(&p);
}

static void names_tests(void) {
    ApProto p;
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"players\":["
                  "{\"team\":0,\"slot\":1,\"alias\":\"Glove\",\"name\":\"Glove\"},"
                  "{\"team\":0,\"slot\":2,\"alias\":\"\",\"name\":\"Al\\u00e9x\\nX\"},"
                  "{\"team\":0,\"slot\":3,\"alias\":\"An alias that is much longer than thirty-two letters\",\"name\":\"B\"}],"
                  "\"slot_data\":{\"crystals_needed\":7,\"door_keys\":0,\"garibsanity\":0,\"death_link\":0,"
                  "\"starting_world\":0,\"level_gates\":1,\"moves\":4095,\"ball_forms\":1,\"power_ball\":0}}]"));
    check(p.state == AP_PROTO_READY && p.slotData.levelGates == 1, "names: level_gates in the slot data");
    check(p.slotData.moves == 4095 && p.slotData.ballForms == 1 && p.slotData.powerBall == 0,
          "names: moves, ball_forms and power_ball in the slot data");
    check(ap_item_name(80) && strcmp(ap_item_name(80), "Jump") == 0 && ap_item_name(103)
              && strcmp(ap_item_name(103), "Power Ball") == 0 && ap_item_name(92) == NULL && ap_item_name(104) == NULL,
          "names: the move and ball items' names");
    check(ap_proto_player(&p, 2) && strcmp(ap_proto_player(&p, 2), "Al?x?X") == 0,
          "names: a name falls back from an empty alias, and keeps printable characters only");
    check(ap_proto_player(&p, 3) && strlen(ap_proto_player(&p, 3)) == 32, "names: a name is cut at 32 characters");
    check(ap_proto_player(&p, 9) == NULL, "names: an unknown slot has no name");
    free(feed(&p, "[{\"cmd\":\"ReceivedItems\",\"index\":0,\"items\":[{\"item\":7270071,\"location\":5,"
                  "\"player\":2,\"flags\":1},{\"item\":7270030,\"location\":6,\"player\":1,\"flags\":1}]}]"));
    check(p.itemCount == 2 && p.senders[0] == 2 && p.senders[1] == 1, "names: each item keeps its sender");
    free(feed(&p, "[{\"cmd\":\"RoomUpdate\",\"players\":[{\"team\":0,\"slot\":2,\"alias\":\"Bo\",\"name\":\"Al\"}]}]"));
    check(strcmp(ap_proto_player(&p, 2), "Bo") == 0, "names: RoomUpdate changes an alias");
    ap_proto_free(&p);
    check(strcmp(ap_item_name(71), "Fear 1 Drawbridge") == 0 && strcmp(ap_item_name(13), "Carnival 2") == 0
              && strcmp(ap_item_name(1), "Atlantis Key") == 0 && strcmp(ap_item_name(27), "Space Boss") == 0
              && strcmp(ap_item_name(63), "Carnival 1 Rocket") == 0 && ap_item_name(99) == NULL,
          "names: the items' names match the APWorld's");
}

/* A moves mask past the 12 moves breaks the connection. */
static void moves_range_test(void) {
    ApProto p;
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"players\":[],"
                  "\"slot_data\":{\"crystals_needed\":7,\"door_keys\":0,\"garibsanity\":0,\"death_link\":0,"
                  "\"starting_world\":0,\"moves\":4096}}]"));
    check(p.state == AP_PROTO_BROKEN, "slot data: a moves mask past the 12 moves is refused");
    ap_proto_free(&p);
}

static void entrances_test(const char *lists, int ok, const char *what) {
    ApProto p;
    char msg[1024];
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    snprintf(msg, sizeof msg,
             "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"players\":[],"
             "\"slot_data\":{\"crystals_needed\":7,\"door_keys\":0,\"garibsanity\":0,\"death_link\":0,"
             "\"starting_world\":0%s}}]",
             lists);
    free(feed(&p, msg));
    check(ok ? p.state == AP_PROTO_READY : p.state == AP_PROTO_BROKEN, what);
    ap_proto_free(&p);
}

static void entrances_tests(void) {
    ApProto p;
    entrances_test(",\"portals\":[2,1,0,3,4,5],\"entrances\":[7,15,2,3,9,5,6,0,8,4,10,11,12,13,14,1,16,17,18,19,"
                   "20,21,22,23,24,25,26,27,28,29]",
                   1, "slot data: portals and entrances are read");
    entrances_test(",\"portals\":[2,1,0,3,4]", 0, "slot data: portals with 5 worlds are refused");
    entrances_test(",\"portals\":[2,1,0,3,4,6]", 0, "slot data: a portal to a 7th world is refused");
    entrances_test(",\"entrances\":[0,1]", 0, "slot data: entrances with 2 bits are refused");
    entrances_test(",\"portals\":[0,0,1,2,3,4]", 0, "slot data: two portals to one world are refused");
    entrances_test(",\"warps\":[8,0,2,3,4,5,6,7,1,9,10,11]", 1, "slot data: warps are read");
    entrances_test(",\"warps\":[8,0,2,3,4,5,6,7,1,9,10,12]", 0, "slot data: a 13th warp is refused");
    entrances_test(",\"warps\":[8,8,2,3,4,5,6,7,1,9,10,11]", 0, "slot data: two warps to one arrival point are refused");
    entrances_test(",\"portals\":{\"a\":1}", 0, "slot data: portals that are not a list are refused");
    ap_proto_init(&p, "Glove", "", "u", "");
    free(feed(&p, "[{\"cmd\":\"RoomInfo\",\"seed_name\":\"S1\"}]"));
    free(feed(&p, "[{\"cmd\":\"Connected\",\"team\":0,\"slot\":1,\"checked_locations\":[],\"players\":[],"
                  "\"slot_data\":{\"crystals_needed\":7,\"door_keys\":0,\"garibsanity\":0,\"death_link\":0,"
                  "\"starting_world\":0,\"portals\":[2,1,0,3,4,5]}}]"));
    check(p.slotData.portals[0] == 2 && p.slotData.portals[2] == 0 && p.slotData.entrances[0] == -1
              && p.slotData.entrances[29] == -1 && p.slotData.warps[0] == -1 && p.slotData.warps[11] == -1,
          "slot data: the portals' worlds, and no entrances when the list is missing");
    ap_proto_free(&p);
}

static void save_tests(void) {
    ApSave s, r;
    uint8_t buf[AP_SAVE_MAX];
    char name[96];
    int n, k, all = 1;
    memset(&s, 0, sizeof s);
    strcpy(s.seed, "S1");
    strcpy(s.slot, "Glove");
    strcpy(s.server, "localhost:38281");
    s.itemsApplied = 12;
    s.goal = 1;
    s.checked[0] = 0x81;
    s.checked[sizeof s.checked - 1] = 0x40;
    n = ap_save_write(&s, buf, sizeof buf);
    check(n > 0 && ap_save_read(&r, buf, (size_t)n) == 0 && memcmp(&r, &s, sizeof s) == 0,
          "save: written and read back");
    for (k = 0; k < n; k++) {
        buf[k] ^= 0x10;
        if (ap_save_read(&r, buf, (size_t)n) == 0)
            all = 0;
        buf[k] ^= 0x10;
    }
    check(all, "save: a change to any byte is refused");
    check(ap_save_read(&r, buf, (size_t)n - 1) < 0 && ap_save_read(&r, buf, 10) < 0, "save: a short file is refused");
    check(ap_save_name("AP 123/..\\x", "Glove", name, sizeof name) == 0 && strspn(name, "0123456789abcdefABCDEFGHIJKL"
          "MNOPQRSTUVWXYZghijklmnopqrstuvwxyz-") == strlen(name), "save: a file name holds no path");
}

static void address_tests(void) {
    char host[AP_NET_HOST_MAX];
    int port, scheme;
    check(ap_net_parse("archipelago.gg:38281", host, sizeof host, &port, &scheme) == 0
              && strcmp(host, "archipelago.gg") == 0 && port == 38281 && scheme == 0,
          "address: host and port");
    check(ap_net_parse("wss://localhost", host, sizeof host, &port, &scheme) == 0 && port == 38281 && scheme == 2,
          "address: wss and the default port");
    check(ap_net_parse("WSS://HOST:1234", host, sizeof host, &port, &scheme) == 0 && port == 1234 && scheme == 2
              && ap_net_parse("Ws://h", host, sizeof host, &port, &scheme) == 0 && scheme == 1,
          "address: a scheme in capitals");
    check(ap_net_parse("archipelago.gg:", host, sizeof host, &port, &scheme) < 0, "address: a colon without a port");
    check(ap_net_parse("ws://h:0", host, sizeof host, &port, &scheme) < 0
              && ap_net_parse("h:70000", host, sizeof host, &port, &scheme) < 0
              && ap_net_parse("h:12x", host, sizeof host, &port, &scheme) < 0
              && ap_net_parse("a b", host, sizeof host, &port, &scheme) < 0
              && ap_net_parse("", host, sizeof host, &port, &scheme) < 0,
          "address: bad ports and hosts are refused");
}

int main(void) {
    json_tests();
    ws_tests();
    proto_tests();
    names_tests();
    moves_range_test();
    entrances_tests();
    save_tests();
    address_tests();
    printf("%s the Archipelago client's parts\n", failed ? "FAIL" : "ok  ");
    return failed;
}
