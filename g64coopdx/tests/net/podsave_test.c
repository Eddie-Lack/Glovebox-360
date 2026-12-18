/* Glod's save file without the game (src/client/podsave.c). make pod-unit runs it; make test does too. */
#include <stdio.h>
#include <string.h>

#include "../../src/client/podsave.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static G64PodSlot slots[G64_PODSAVE_SLOTS], back[G64_PODSAVE_SLOTS];
static uint8_t file[G64_PODSAVE_SIZE], again[G64_PODSAVE_SIZE];

int main(void) {
    size_t n;
    int k;
    memset(slots, 0, sizeof slots);
    g64_podsave_new(&slots[0], "Glo-ver 99!");
    check(slots[0].used && !strcmp(slots[0].name, "GLOVER 99") && slots[0].money == 400 && slots[0].racer == 0 &&
              slots[0].open == 0xFFFFu && g64_podsave_valid(&slots[0]),
          "a new slot: its name in capitals, letters and digits, 400 garibs, the 16 open racers");
    g64_podsave_new(&slots[2], "ACE");
    slots[2].money = 123456;
    slots[2].open |= 1u << 22;
    slots[2].racer = 22;
    slots[2].parts[3].grade = 5, slots[2].parts[3].cond = 47;
    slots[2].helpers = 3;
    slots[2].progress.best[1][6] = 2;
    slots[2].diff = 1, slots[2].circuit = 6, slots[2].race = 5, slots[2].split = G64PE_WINNER;
    slots[2].points[22] = 48, slots[2].last[22] = 1;
    slots[2].junkSeed = 0xDEADBEEFu, slots[2].junkSold = 5;
    slots[2].best[40] = 2345, slots[2].bestRacer[40] = 22;
    slots[2].codes = 0x81u;
    slots[2].map = 2;
    slots[2].bags = 0x15u;
    n = g64_podsave_write(slots, file, sizeof file);
    check(n == G64_PODSAVE_SIZE && g64_podsave_read(file, n, back) == 2, "two slots written and read");
    check(!memcmp(&back[0], &slots[0], sizeof back[0]) && !memcmp(&back[2], &slots[2], sizeof back[2]) &&
              !back[1].used && !back[3].used,
          "every value comes back");
    check(g64_podsave_write(back, again, sizeof again) == n && !memcmp(file, again, n), "and writes the same bytes");
    file[8 + 2 * (8 + G64_PODSAVE_SLOT) + 8 + 40] ^= 1;
    check(g64_podsave_read(file, n, back) == 1 && back[0].used && !back[2].used, "a damaged slot reads as empty");
    g64_podsave_write(slots, file, sizeof file);
    check(g64_podsave_read(file, n - 1, back) == 2 && back[0].used && back[2].used, "a cut file keeps its whole slots");
    check(g64_podsave_read(file, 8 + 2 * (8 + G64_PODSAVE_SLOT) + 100, back) == 1 && back[0].used && !back[2].used,
          "a slot cut short reads as empty");
    check(g64_podsave_read(file, 7, back) == 0 && g64_podsave_read(NULL, 0, back) == 0, "a file too short is empty");
    {
        /* A version 1 file: each slot one byte shorter, without the bags. */
        static uint8_t old[G64_PODSAVE_SIZE];
        size_t at = 8, from = 8;
        memcpy(old, file, 8);
        old[4] = 1;
        for (k = 0; k < G64_PODSAVE_SLOTS; k++) {
            uint32_t h = 2166136261u;
            size_t j;
            memcpy(old + at + 8, file + from + 8, G64_PODSAVE_SLOT_V1);
            for (j = 0; j < G64_PODSAVE_SLOT_V1; j++)
                h = (h ^ old[at + 8 + j]) * 16777619u;
            old[at] = G64_PODSAVE_SLOT_V1 & 255, old[at + 1] = G64_PODSAVE_SLOT_V1 >> 8, old[at + 2] = old[at + 3] = 0;
            old[at + 4] = (uint8_t)h, old[at + 5] = (uint8_t)(h >> 8), old[at + 6] = (uint8_t)(h >> 16),
            old[at + 7] = (uint8_t)(h >> 24);
            at += 8 + G64_PODSAVE_SLOT_V1, from += 8 + G64_PODSAVE_SLOT;
        }
        check(g64_podsave_read(old, at, back) == 2 && back[2].used && back[2].bags == 0 && back[2].money == 123456,
              "a version 1 file reads, with no bags");
        old[4] = 3;
        check(g64_podsave_read(old, at, back) == 0, "a version 3 file is empty");
    }
    slots[2].bags = 1u << 8;
    check(!g64_podsave_valid(&slots[2]), "a bag past the circuit's races is refused");
    slots[2].bags = 0;
    slots[0].racer = 20;
    check(!g64_podsave_valid(&slots[0]), "a locked racer is refused");
    slots[0].racer = 0;
    slots[0].parts[1].grade = 7;
    check(!g64_podsave_valid(&slots[0]), "a grade 7 is refused");
    slots[0].parts[1].grade = 1;
    slots[0].race = 4;
    check(!g64_podsave_valid(&slots[0]), "a race past the circuit's last is refused");
    slots[0].race = 0;
    slots[0].money = G64_PODSAVE_MONEY_MAX + 1;
    g64_podsave_write(slots, file, sizeof file);
    g64_podsave_read(file, n, back);
    check(!back[0].used, "a slot that is not valid is written empty");
    for (k = 0; k < 8; k++)
        file[k] = 0;
    check(g64_podsave_read(file, n, back) == 0, "a file without the magic word is empty");
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
