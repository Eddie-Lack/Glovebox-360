/* A libFuzzer target for the session's message parsers (g64_session_receive and, behind the seal,
 * g64_session_test_inner). The first byte of each input picks the receiver (a host or a joiner), one of four
 * senders, and whether the rest is a raw datagram or an opened message. The host has a level pack to send; one of
 * its players lacks it, and a second joiner is in the middle of a download. Both sessions live across
 * inputs and are polled now and then. As a result, messages meet every state. A third host, for two players, has
 * started: the messages that count only in a running game (a joiner's profile) meet it. It is a level editor's host:
 * its start message holds the edit and canvas flags, a seed and custom options out of every range, which it clamps.
 * A joiner never takes a flag that no build knows. The fourth joiner's start holds wild custom options too: every
 * value it takes is in its option's range.
 * A fourth joiner is in a running game: the messages of a game and of the lobby (game numbers) meet it. The running
 * host goes back to the lobby and starts again now and then. The waiting joiners meet the room message: their
 * list of the room's players stays within the game's places, with printable names, and the host's setup in it has
 * a level of the game, known flags, options in their ranges and a printable pack name. The waiting host changes its
 * packs now and then (g64_session_lobby_packs), to one pack, none, or a list of two: its offers, pieces with the
 * list's id and want, and the joiners' answers meet every state.
 *
 * Build and run: make fuzz (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../src/net/udp.h"
#include "../../src/session/session.h"
#include "../../weemitt/src/game/g64customdef.h"

static void game(void *user, int from, const uint8_t *data, size_t len) {
    (void)user, (void)from, (void)data, (void)len;
}

static void chat(void *user, int from, const char *text) {
    (void)user, (void)from;
    /* The line must be a string of printable characters. */
    for (; *text; text++)
        if (*text < 32 || *text > 126)
            __builtin_trap();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static g64_session *host, *join, *load, *to, *run, *play;
    static uint8_t packBytes[3000];
    static const uint8_t packId[G64_PACK_ID_SIZE] = {5, 6, 7};
    static net_socket *sock;
    static net_addr senders[4];
    static uint32_t now = 1;
    int i;
    if (!sock) {
        char err[64];
        net_init();
        sock = net_open(0, err, sizeof err);
        for (i = 0; i < 4; i++) {
            memset(&senders[i], 0, sizeof senders[i]);
            senders[i].family = 4;
            senders[i].ip[0] = 127, senders[i].ip[3] = (uint8_t)(10 + i);
            senders[i].port = (uint16_t)(5000 + i);
        }
    }
    /* The sessions are made again whenever the joiner has failed or a host has lost a player: the fuzzer can't
       make a datagram that opens, so nothing it sends keeps a player alive, and a kick ends the joiner. */
    if (!host || !g64_session_name(host, 1)[0] || !g64_session_name(host, 2)[0] || g64_session_me(join) != 1 ||
        g64_session_poll(join, now, game, NULL) == G64_SESSION_FAILED ||
        g64_session_poll(load, now, game, NULL) == G64_SESSION_FAILED || g64_session_gone(run, 1) ||
        g64_session_poll(play, now, game, NULL) == G64_SESSION_FAILED) {
        /* Two players join the host, and the joiner is welcomed: the messages behind the seal need players
           to come from. The public keys are any bytes that give a secret. */
        uint8_t hello[69 + 4] = {0x40, 'G', '6', '4', G64_PROTOCOL, 0xcd, 0xab, 0x34, 0x12};
        uint8_t welcome[35] = {0x41, 1, 4};
        /* The host has a level pack that it may send. Player 1 has it; player 2 lacks it and holds a place. */
        uint8_t offer[49 + 4] = {0x49, 5, 6, 7};
        g64_pack_offer info;
        memset(&info, 0, sizeof info);
        memcpy(info.name, "fuzz", 4);
        info.manifestSize = 40, info.levSize = 2000, info.modelsSize = 20;
        info.scriptSize = sizeof packBytes - 2060;
        /* The start of game 0 for two players, which makes the fourth joiner's game run. */
        uint8_t start[14 + 25 * 2 + 2 * G64_SESSION_CUSTOM] = {0x43, 2, 0, 3, 0, 3, 0, 3, 0};
        /* The custom options after the players: values out of every range, which the joiner clamps. */
        short wild[G64_SESSION_CUSTOM];
        int c;
        for (c = 0; c < G64_SESSION_CUSTOM; c++) {
            start[14 + 25 * 2 + 2 * c] = (uint8_t)(c * 37);
            start[14 + 25 * 2 + 2 * c + 1] = (uint8_t)(c & 1 ? 0x80 : 0x7F);
            wild[c] = (short)(c & 1 ? -32768 + c : 32767 - c);
        }
        if (host)
            g64_session_free(host), g64_session_free(join), g64_session_free(load), g64_session_free(run),
                g64_session_free(play);
        host = g64_session_host(sock, 4, 0x1234abcdu, 0, 3);
        g64_session_set_pack(host, packId);
        g64_session_send_pack(host, &info, packBytes);
        join = g64_session_join(sock, &senders[0], 0x1234abcdu, "fuzz");
        g64_session_on_chat(host, chat, NULL);
        g64_session_on_chat(join, chat, NULL);
        memset(hello + 21, 9, 32);
        memcpy(hello + 53, packId, sizeof packId);
        memcpy(hello + 69, "fuzz", 4);
        memset(welcome + 3, 7, 32);
        g64_session_receive(host, &senders[1], hello, sizeof hello, now, game, NULL);
        hello[21] = 10;
        memset(hello + 53, 0, G64_PACK_ID_SIZE);
        g64_session_receive(host, &senders[2], hello, sizeof hello, now, game, NULL);
        g64_session_poll(join, now, game, NULL);
        g64_session_receive(join, &senders[0], welcome, sizeof welcome, now, game, NULL);
        /* A second joiner is in the middle of a download: it has the host's offer and its player said yes. */
        load = g64_session_join(sock, &senders[0], 0x1234abcdu, "load");
        g64_session_poll(load, now, game, NULL);
        welcome[1] = 2;
        g64_session_receive(load, &senders[0], welcome, sizeof welcome, now, game, NULL);
        /* The host's offer: a manifest of 40 bytes, a level file of 2000, a script of 940 and a models.bin of 20. */
        offer[17] = 1;
        memcpy(offer + 18, packId, G64_PACK_ID_SIZE);
        offer[34] = 40, offer[36] = 0xD0, offer[37] = 7, offer[40] = 0xAC, offer[41] = 3, offer[44] = 20;
        offer[48] = 4;
        memcpy(offer + 49, "fuzz", 4);
        g64_session_test_inner(load, 0, offer, sizeof offer, now, game, NULL);
        /* The joiner in a running game: welcomed as player 1 of 2, then the start. */
        play = g64_session_join(sock, &senders[0], 0x1234abcdu, "play");
        g64_session_poll(play, now, game, NULL);
        welcome[1] = 1, welcome[2] = 2;
        g64_session_receive(play, &senders[0], welcome, sizeof welcome, now, game, NULL);
        g64_session_test_inner(play, 0, start, sizeof start, now, game, NULL);
        /* The running host: one joiner's hello is enough for two players, and the poll starts the game. */
        run = g64_session_host(sock, 2, 0x1234abcdu, 0, 3);
        g64_session_set_flags(run, G64_FLAG_EDIT | G64_FLAG_CANVAS);
        g64_session_set_seed(run, 0x5eed1234u);
        g64_session_set_custom(run, wild);
        hello[21] = 11;
        g64_session_receive(run, &senders[3], hello, sizeof hello, now, game, NULL);
        g64_session_poll(run, now, game, NULL);
        if (g64_session_joined(host) != 2 || g64_session_me(join) != 1 || g64_session_pack_accept(load) != 0 ||
            g64_session_poll(run, now, game, NULL) != G64_SESSION_STARTED ||
            g64_session_flags(run) != (G64_FLAG_EDIT | G64_FLAG_CANVAS) || g64_session_seed(run) != 0x5eed1234u ||
            g64_session_poll(play, now, game, NULL) != G64_SESSION_STARTED)
            __builtin_trap();
        for (c = 0; c < G64_SESSION_CUSTOM; c++) {
            int v = g64_session_custom(play)[c], w = g64_session_custom(run)[c];
            if (c < G64C_COUNT ? v != g64_custom_clamp(c, v) || w != g64_custom_clamp(c, w) : v != 0 || w != 0)
                __builtin_trap();
        }
    }
    if (size < 1)
        return 0;
    now += 7;
    /* Half of the inputs are raw datagrams: hellos, welcomes, refusals, and sealed datagrams that don't open.
       The other half are messages as they are after the seal is opened: no fuzzer can make a datagram that opens,
       and the parser behind the seal must still meet every input. */
    to = !(data[0] & 0x80) ? (data[0] & 0x10 ? run : host) : data[0] & 0x20 ? load : data[0] & 0x10 ? play : join;
    if (data[0] & 0x40)
        g64_session_test_inner(to, 1 + (data[0] & 3), data + 1, size - 1, now, game, NULL);
    else
        g64_session_receive(to, &senders[data[0] & 3], data + 1, size - 1, now, game, NULL);
    /* Now and then a joiner's player says yes to the offer, or its program says it has the pack. */
    if (size > 2 && data[1] == 0xEC && to != host)
        g64_session_pack_accept(to);
    if (size > 2 && data[1] == 0xEB && to != host)
        g64_session_pack_ready(to);
    /* A joiner never has more bytes than the offer names, and the offer stays within the pack's limits. */
    for (i = 0; i < 2; i++) {
        const g64_session *j = i ? load : join;
        const g64_pack_offer *o = g64_session_pack_offer(j);
        size_t total = o->manifestSize + o->levSize + o->scriptSize + o->modelsSize;
        const char *c;
        if (o->manifestSize > G64_PACK_MANIFEST_LIMIT || o->levSize > G64_PACK_LEVEL_LIMIT ||
            o->scriptSize > G64_PACK_SCRIPT_LIMIT || o->modelsSize > G64_PACK_MODELS_LIMIT ||
            (o->modelsSize != 0 && o->modelsSize < G64_PACK_MODELS_MIN) || g64_session_pack_have(j) > total ||
            (g64_session_pack_bytes(j) != NULL) != (g64_session_pack_state(j) == G64_PACK_LOADED) ||
            (g64_session_pack_state(j) == G64_PACK_LOADED && g64_session_pack_have(j) != total))
            __builtin_trap();
        for (c = o->name; *c; c++)
            if (*c < 32 || *c > 126)
                __builtin_trap();
    }
    if ((g64_session_flags(join) & ~G64_FLAGS_KNOWN) != 0 || (g64_session_flags(load) & ~G64_FLAGS_KNOWN) != 0)
        __builtin_trap();
    /* The running host's player 1 has valid colors and a printable name, whatever came. */
    {
        uint32_t glove, ball;
        const char *c;
        g64_session_colors(run, 1, &glove, &ball);
        if ((glove >> 29) != 0 || ((glove >> 25) & 0xFu) >= G64_MODELS || (ball >> 29) != 0 ||
            ((ball >> 25) & 0xFu) >= G64_MODELS)
            __builtin_trap();
        for (c = g64_session_name(run, 1); *c; c++)
            if (*c < 32 || *c > 126)
                __builtin_trap();
    }
    /* A waiting joiner's room (the room message) holds only places of the game, with the host in it, and printable
       names. */
    for (i = 0; i < 2; i++) {
        const g64_session *j = i ? load : join;
        unsigned room = g64_session_room(j);
        int p, places = g64_session_players(j);
        const char *c;
        if (room != 0 && (!(room & 1) || (places < 16 && (room >> places) != 0)))
            __builtin_trap();
        for (p = 0; p < places; p++)
            for (c = g64_session_name(j, p); *c; c++)
                if (*c < 32 || *c > 126)
                    __builtin_trap();
        {
            int level, flags, k;
            short custom[G64_SESSION_CUSTOM];
            char name[G64_PACK_NAME_MAX + 1];
            if (g64_session_room_setup(j, &level, &flags, custom, name, sizeof name)) {
                if (level < 0 || level >= G64_SESSION_LEVELS || (flags & ~G64_FLAGS_KNOWN) != 0)
                    __builtin_trap();
                for (k = 0; k < G64_SESSION_CUSTOM; k++)
                    if (k < G64C_COUNT ? custom[k] != g64_custom_clamp(k, custom[k]) : custom[k] != 0)
                        __builtin_trap();
                for (c = name; *c; c++)
                    if (*c < 32 || *c > 126)
                        __builtin_trap();
            }
        }
    }
    /* Now and then the waiting host changes its pack: another one, none, or the first again. */
    if (size > 2 && data[1] == 0xE8) {
        static const uint8_t otherId[G64_PACK_ID_SIZE] = {8, 8};
        g64_pack_offer info;
        memset(&info, 0, sizeof info);
        memcpy(info.name, "next", 4);
        info.manifestSize = 40, info.levSize = 2000, info.modelsSize = 20;
        info.scriptSize = sizeof packBytes - 2060;
        if (data[2] % 4 == 0) {
            g64_session_lobby_pack(host, otherId, &info, packBytes, now);
        } else if (data[2] % 4 == 1) {
            g64_session_lobby_pack(host, NULL, NULL, NULL, now);
        } else if (data[2] % 4 == 2) {
            g64_session_lobby_pack(host, packId, &info, packBytes, now);
        } else {
            /* A list of two: the first pack and an add-on of a script alone. A piece names the packs wanted. */
            static const uint8_t listId[G64_PACK_ID_SIZE] = {9, 9, 1};
            const uint8_t *bytes[2] = {packBytes, packBytes};
            g64_pack_list l;
            memset(&l, 0, sizeof l);
            l.count = 2;
            l.packs[0] = info;
            memcpy(l.packs[0].id, packId, G64_PACK_ID_SIZE);
            memcpy(l.packs[1].id, otherId, G64_PACK_ID_SIZE);
            memcpy(l.packs[1].name, "mode", 4);
            l.packs[1].manifestSize = 40, l.packs[1].scriptSize = 900;
            g64_session_lobby_packs(host, listId, &l, bytes, now);
        }
        g64_session_set_pack_name(host, (const char *)data + 2 < (const char *)data + size ? "next\x01" : "");
    }
    /* Now and then the host removes a player, or someone says something. */
    if (size > 2 && data[1] == 0xEE)
        g64_session_kick(host, 1 + (data[2] & 3));
    if (size > 2 && data[1] == 0xED)
        g64_session_chat(data[0] & 0x80 ? join : host, "a line");
    /* Now and then the running host goes back to the lobby, or starts the next game. Its game number goes up by one
       for each lobby, and only in a running game. */
    if (size > 2 && (data[1] == 0xEA || data[1] == 0xE9)) {
        int before = g64_session_game(run), wasRunning = g64_session_poll(run, now, game, NULL) == G64_SESSION_STARTED;
        if (data[1] == 0xEA) {
            if (g64_session_lobby(run) != wasRunning ||
                g64_session_game(run) != (wasRunning ? (before + 1) & 0xFF : before))
                __builtin_trap();
        } else {
            g64_session_begin(run);
        }
    }
    if (now % 64 == 0) {
        g64_session_poll(host, now, game, NULL);
        g64_session_poll(join, now, game, NULL);
        g64_session_poll(load, now, game, NULL);
        g64_session_poll(run, now, game, NULL);
        g64_session_poll(play, now, game, NULL);
    }
    return 0;
}
