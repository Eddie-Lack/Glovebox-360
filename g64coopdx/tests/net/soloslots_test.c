/* Solo's save files read and written from outside the game (src/client/soloslots.h), without the game. */
#include "../../src/client/soloslots.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #c);                \
            failures++;                                                  \
        }                                                                \
    } while (0)

static const char cart[4] = {'G', 'L', 'V', 'R'};

/* The game's own table-driven checksum (crc.c), written again here as the game writes it. */
static uint32_t game_crc(const uint8_t *d, size_t n) {
    static uint32_t table[256];
    uint32_t crc = 0;
    size_t i;
    if (!table[1]) {
        int k, j;
        for (k = 0; k < 256; k++) {
            uint32_t a = (uint32_t)k << 24;
            for (j = 7; j >= 0; j--)
                a = (a & 0x80000000u) ? (a << 1) ^ 0x04C11DB7u : a << 1;
            table[k] = a;
        }
    }
    for (i = 0; i < n; i++)
        crc = (crc << 8) ^ table[(crc >> 24) ^ d[i]];
    return crc;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint8_t *slot(uint8_t *d, int i) { return d + 0xF8 + 0x1C * i; }

static void seal(uint8_t *d, int i) { put32(d + 0x1A0 + 4 * i, game_crc(slot(d, i), 0x1C)); }

/* A save file with the cartridge id, every file empty, and right checksums. */
static void blank(uint8_t *d) {
    int i;
    memset(d, 0, G64_SLOTS_SIZE);
    memcpy(d, cart, 4);
    for (i = 0; i < G64_SLOTS; i++) {
        slot(d, i)[0] = 13;
        seal(d, i);
    }
}

static void game(uint8_t *d, int i, const char *name, uint32_t levels, uint32_t garibs, int target, int level) {
    uint8_t *s = slot(d, i);
    memset(s, 0, 0x1C);
    memcpy(s, name, 3);
    put32(s + 4, levels);
    put32(s + 8, garibs);
    put32(s + 12, 12345);
    s[0x10] = 5;
    s[0x11] = 1;
    s[0x12] = (uint8_t)target;
    s[0x13] = (uint8_t)level;
    s[0x18] = 0x40;
    seal(d, i);
}

int main(void) {
    uint8_t d[G64_SLOTS_SIZE], before[G64_SLOTS_SIZE];
    g64_slot_info info[G64_SLOTS];
    g64_progress p;
    int i;
    unsigned char seq[300];

    for (i = 0; i < (int)sizeof seq; i++)
        seq[i] = (unsigned char)(i * 37 + 11);
    CHECK(g64_slots_crc(seq, sizeof seq) == game_crc(seq, sizeof seq));
    CHECK(g64_slots_crc(seq, 0) == 0);

    /* No file and the CHOSIS option off: no file has a game. */
    CHECK(g64_slots_read(NULL, 0, cart, 0, info) == 0 && !info[G64_SLOT_CHOSIS].used);
    /* No file: only CHOSIS. */
    CHECK(g64_slots_read(NULL, 0, cart, 1, info) == 1);
    CHECK(info[G64_SLOT_CHOSIS].used && !strcmp(info[G64_SLOT_CHOSIS].name, "CHOSIS"));
    CHECK(info[G64_SLOT_CHOSIS].levels_done == 30 && info[G64_SLOT_CHOSIS].progress.worlds_done == 0x7E);
    CHECK(!info[0].used && !info[5].used);

    blank(d);
    game(d, 0, "ABC", 0x0000000F, 0x00000003, 2, 2);
    game(d, 3, "xy!", 0xFFFFFFFF, 0, 200, 9);
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 3);
    CHECK(info[0].used && !strcmp(info[0].name, "ABC") && info[0].levels_done == 4);
    CHECK(info[0].progress.levels == 0xF && info[0].progress.all_garibs == 3 && info[0].progress.hub_level == 2);
    /* The boss of world 1 is bit 3. */
    CHECK(info[0].progress.worlds_done == 0x02);
    /* A damaged file's numbers are kept in range, and its name only holds what the font draws. */
    CHECK(!strcmp(info[3].name, "XY!") && info[3].progress.levels == G64_SLOT_ALL_LEVELS);
    CHECK(info[3].progress.hub_target == G64_MAX_HUB && info[3].progress.hub_level == G64_MAX_HUB);
    CHECK(!info[1 + 1].used && !info[4].used);
    /* A short name ends where its letters do, and a name of nothing still has one. */
    game(d, 2, "C\0\0", 1, 0, 0, 0);
    game(d, 4, "\0\0\0", 1, 0, 0, 0);
    game(d, 5, "A B", 1, 0, 0, 0);
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 6);
    CHECK(!strcmp(info[2].name, "C") && !strcmp(info[4].name, "---") && !strcmp(info[5].name, "A B"));
    /* The signs of the game's name screen stay. A byte that it doesn't have shows as "-". */
    game(d, 2, "?:'", 1, 0, 0, 0);
    game(d, 4, ".-,", 1, 0, 0, 0);
    game(d, 5, "%_\xFF", 1, 0, 0, 0);
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 6);
    CHECK(!strcmp(info[2].name, "?:'") && !strcmp(info[4].name, ".-,") && !strcmp(info[5].name, "---"));
    blank(d);
    game(d, 0, "ABC", 0x0000000F, 0x00000003, 2, 2);
    game(d, 3, "xy!", 0xFFFFFFFF, 0, 200, 9);

    /* Another cartridge id or a short file: every file is empty. */
    d[0] ^= 1;
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 1 && !info[0].used);
    d[0] ^= 1;
    CHECK(g64_slots_read(d, 0x1A0, cart, 1, info) == 1);

    /* A merge adds bits and raises the hub, and the game's checksum then holds. */
    memcpy(before, d, sizeof d);
    memset(&p, 0, sizeof p);
    p.levels = 0x30;
    p.all_garibs = 0x10;
    p.hub_target = 3;
    p.hub_level = 1;
    CHECK(g64_slots_merge(d, cart, 0, &p) == 1);
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 3);
    CHECK(info[0].progress.levels == 0x3F && info[0].progress.all_garibs == 0x13);
    CHECK(info[0].progress.hub_target == 3 && info[0].progress.hub_level == 2);
    CHECK(game_crc(slot(d, 0), 0x1C) == (uint32_t)(d[0x1A0] | d[0x1A1] << 8 | d[0x1A2] << 16 | (uint32_t)d[0x1A3] << 24));
    /* Nothing else changed: the name, the score, the lives, the sound, the other files and checksums. */
    for (i = 0; i < G64_SLOTS_SIZE; i++) {
        int inSlot0 = i >= 0xF8 + 4 && i < 0xF8 + 12;
        int hub = i == 0xF8 + 0x12 || i == 0xF8 + 0x13;
        int crc0 = i >= 0x1A0 && i < 0x1A4;
        if (!inSlot0 && !hub && !crc0 && d[i] != before[i]) {
            printf("FAILED: byte %03x changed\n", i);
            failures++;
            break;
        }
    }
    /* The same progress again changes nothing. */
    memcpy(before, d, sizeof d);
    CHECK(g64_slots_merge(d, cart, 0, &p) == 0 && !memcmp(before, d, sizeof d));
    /* CHOSIS, an empty file, a damaged file and a file out of range are never written. */
    p.levels = G64_SLOT_ALL_LEVELS;
    CHECK(g64_slots_merge(d, cart, G64_SLOT_CHOSIS, &p) == 0);
    CHECK(g64_slots_merge(d, cart, 2, &p) == 0);
    CHECK(g64_slots_merge(d, cart, -1, &p) == 0 && g64_slots_merge(d, cart, 6, &p) == 0);
    slot(d, 0)[12] ^= 0x55;
    CHECK(g64_slots_merge(d, cart, 0, &p) == 0);
    slot(d, 0)[12] ^= 0x55;
    /* File 2 with the player's own game is a file like the others, whatever the CHOSIS option. */
    memcpy(before, d, sizeof d);
    game(d, G64_SLOT_CHOSIS, "DEF", 0x3, 0x1, 1, 1);
    CHECK(g64_slots_read(d, sizeof d, cart, 1, info) == 3 && !strcmp(info[G64_SLOT_CHOSIS].name, "DEF"));
    CHECK(g64_slots_read(d, sizeof d, cart, 0, info) == 3 && info[G64_SLOT_CHOSIS].progress.levels == 0x3);
    p.levels = 0x4;
    CHECK(g64_slots_merge(d, cart, G64_SLOT_CHOSIS, &p) == 1);
    CHECK(g64_slots_read(d, sizeof d, cart, 0, info) == 3 && info[G64_SLOT_CHOSIS].progress.levels == 0x7);
    /* CHOSIS on the disk reads as CHOSIS with the option off too, and is never written. */
    game(d, G64_SLOT_CHOSIS, "CHO", G64_SLOT_ALL_LEVELS, G64_SLOT_ALL_LEVELS, 7, 7);
    CHECK(g64_slots_read(d, sizeof d, cart, 0, info) == 3 && !strcmp(info[G64_SLOT_CHOSIS].name, "CHOSIS"));
    p.hub_target = 8;
    CHECK(g64_slots_merge(d, cart, G64_SLOT_CHOSIS, &p) == 0);
    memcpy(d, before, sizeof d);
    p.levels = G64_SLOT_ALL_LEVELS;
    p.hub_target = 3;
    /* A progress with numbers out of range adds only what fits. */
    p.levels = 0xC0000000u;
    p.all_garibs = 0;
    p.hub_target = 200;
    p.hub_level = 200;
    CHECK(g64_slots_merge(d, cart, 0, &p) == 0);
    /* The save editor sets a file's level and garib bits: it can take bits away. Only those words and the checksum
       change. */
    memcpy(d, before, sizeof d);
    game(d, 0, "ABC", 0xF, 0x3, 2, 2);
    memcpy(before, d, sizeof d);
    CHECK(g64_slots_set(d, cart, 0, 0x21, 0xC0000001u) == 1);
    CHECK(g64_slots_read(d, sizeof d, cart, 0, info) >= 1 && info[0].progress.levels == 0x21 &&
          info[0].progress.all_garibs == 0x1 && info[0].levels_done == 2 && info[0].progress.worlds_done == 0);
    for (i = 0; i < G64_SLOTS_SIZE; i++) {
        int words = i >= 0xF8 + 4 && i < 0xF8 + 12;
        int crc0 = i >= 0x1A0 && i < 0x1A4;
        if (!words && !crc0 && d[i] != before[i]) {
            printf("FAILED: byte %03x changed by the editor\n", i);
            failures++;
            break;
        }
    }
    memcpy(before, d, sizeof d);
    CHECK(g64_slots_set(d, cart, 0, 0x21, 0x1) == 0 && !memcmp(before, d, sizeof d));
    CHECK(g64_slots_set(d, cart, 2, 0x1, 0) == 0 && g64_slots_set(d, cart, 6, 0x1, 0) == 0);
    game(d, G64_SLOT_CHOSIS, "CHO", G64_SLOT_ALL_LEVELS, G64_SLOT_ALL_LEVELS, 7, 7);
    CHECK(g64_slots_set(d, cart, G64_SLOT_CHOSIS, 0, 0) == 0);
    if (failures) {
        printf("soloslots_test: %d failures\n", failures);
        return 1;
    }
    printf("soloslots_test: all checks passed\n");
    return 0;
}
