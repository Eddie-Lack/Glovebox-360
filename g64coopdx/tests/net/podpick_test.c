/* Glod online's pick (src/client/podpick.c): the messages, the host's check and the session event, without the game
 * or a network. make pod-unit runs it. */
#include <stdio.h>
#include <string.h>

#include "../../src/client/podpick.h"
#include "../../weemitt/src/game/g64podroster.h"

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok)
        failed++;
}

static g64_podpick sample(void) {
    g64_podpick p;
    int k;
    p.racer = 17;
    for (k = 0; k < G64_PODPICK_PARTS; k++) {
        p.grade[k] = (uint8_t)(1 + k % 6);
        p.cond[k] = (uint8_t)(100 - k * 13);
    }
    return p;
}

int main(void) {
    uint8_t d[64];
    g64_podpick p = sample(), q, none, stock;
    g64_podpick_msg m, m2;
    uint8_t number, result;
    int player, k, ok;

    /* The message is written and read back. */
    m.number = 7;
    m.pick = p;
    check(g64_write_podpick(d, &m) == G64_PODPICK_MSG_SIZE && g64_parse_podpick(d, G64_PODPICK_MSG_SIZE, &m2) == 0 &&
              m2.number == 7 && g64_podpick_same(&m2.pick, &p),
          "a pick is written and read back");
    check(g64_parse_podpick(d, G64_PODPICK_MSG_SIZE - 1, &m2) != 0 && g64_parse_podpick(d, G64_PODPICK_MSG_SIZE + 1, &m2) != 0,
          "a pick of another length is malformed");
    d[1] = 0;
    check(g64_parse_podpick(d, G64_PODPICK_MSG_SIZE, &m2) != 0, "a pick with number 0 is malformed");
    d[1] = 7;
    d[0] = G64_IMSG_PODPICKACK;
    check(g64_parse_podpick(d, G64_PODPICK_MSG_SIZE, &m2) != 0, "a message of another kind is not a pick");

    /* The host's check: a good pick is taken; any value out of range gives the stock pick. */
    q = p;
    check(g64_podpick_check(&q) == G64_PODPICK_TAKEN && g64_podpick_same(&q, &p), "a good pick is taken as it is");
    g64_podpick_stock(&stock);
    check(stock.racer == 0, "the stock pick is Glover");
    ok = 1;
    for (k = 0; k < 4; k++) {
        q = p;
        if (k == 0)
            q.racer = 24;
        else if (k == 1)
            q.grade[3] = 0;
        else if (k == 2)
            q.grade[6] = 7;
        else
            q.cond[2] = 101;
        ok &= g64_podpick_check(&q) == G64_PODPICK_STOCK && g64_podpick_same(&q, &stock);
    }
    check(ok, "a racer of 24, a grade of 0 or 7 and a condition of 101 each give the stock pick");
    q = p;
    q.racer = G64_PODPICK_NONE;
    check(g64_podpick_check(&q) == G64_PODPICK_STOCK, "a pick of no racer gives the stock pick");

    /* The acknowledgment. */
    check(g64_write_podpick_ack(d, 9, G64_PODPICK_STOCK) == G64_PODPICK_ACK_SIZE &&
              g64_parse_podpick_ack(d, G64_PODPICK_ACK_SIZE, &number, &result) == 0 && number == 9 &&
              result == G64_PODPICK_STOCK,
          "an acknowledgment is written and read back");
    d[2] = 2;
    check(g64_parse_podpick_ack(d, G64_PODPICK_ACK_SIZE, &number, &result) != 0, "an answer of 2 is malformed");

    /* The event packs the parts in 9 bytes and reads back the same. */
    check(g64_write_podpick_event(d, 11, &p) == G64_PODPICK_EVENT_SIZE && G64_PODPICK_EVENT_SIZE <= 16 &&
              g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) == 0 && player == 11 &&
              g64_podpick_same(&q, &p),
          "an event is written and read back, and fits the rollback core's 16 bytes");
    ok = 1;
    for (k = 0; k <= 100; k++) {
        q = p;
        q.cond[k % 7] = (uint8_t)k;
        q.grade[(k + 3) % 7] = (uint8_t)(1 + k % 6);
        g64_write_podpick_event(d, 15, &q);
        ok &= g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &m2.pick) == 0 && player == 15 &&
              g64_podpick_same(&m2.pick, &q);
    }
    check(ok, "every condition and grade reads back from an event");
    g64_podpick_none(&none);
    check(g64_write_podpick_event(d, 3, &none) == G64_PODPICK_EVENT_SIZE &&
              g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) == 0 && q.racer == G64_PODPICK_NONE,
          "an event of no pick is read");
    g64_write_podpick_event(d, 16, &p);
    check(g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) != 0, "an event for player 16 is malformed");
    g64_write_podpick_event(d, 1, &p);
    d[11] |= 0x80;
    check(g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) != 0, "an event with a bit past the parts is malformed");
    g64_write_podpick_event(d, 1, &p);
    d[2] = 30;
    check(g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) != 0, "an event with racer 30 is malformed");
    g64_write_podpick_event(d, 1, &p);
    d[3] &= (uint8_t)~7u; /* part 0's grade 0 */
    check(g64_parse_podpick_event(d, G64_PODPICK_EVENT_SIZE, &player, &q) != 0, "an event with grade 0 is malformed");

    /* The bonus a part gives, as the game counts it with the pack's TOP GRADE. */
    check(g64pr_part_bonus(6, 100, 6) == 60 && g64pr_part_bonus(6, 50, 6) == 30 && g64pr_part_bonus(6, 100, 1) == 0 &&
              g64pr_part_bonus(4, 100, 3) == 24 && g64pr_part_bonus(1, 100, 6) == 0 && g64pr_part_bonus(9, 200, 9) == 60,
          "a part's bonus: 12 a grade at full condition, cut to the top grade");

    printf("%s\n", failed ? "FAIL" : "ok: podpick");
    return failed != 0;
}
