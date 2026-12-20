/* Glod online (docs/podrace/plan.md, section 12): a player's pick, its messages and the session event. Pure
 * functions: no game, no network. The fuzz target (tests/fuzz/podpick_fuzz.c) feeds them random bytes.
 *
 * Each player's program sends the host a pick from the player's save slot: their racer and their seven parts, each
 * as a grade and a condition. The host decides by the sender's player number, which the session gives. It checks
 * the pick: a racer from 0 to 23, each grade from 1 to 6 and each condition from 0 to 100. A pick with any other
 * value becomes the stock pick: Glover with stock parts. The host keeps each player's pick and puts it into every
 * game as a session event on a confirmed frame. A game that starts later gets it the same way, and so does a
 * player who joins later. The pack's option TOP GRADE (game.pod_parts) cuts every grade in the game, not here.
 *
 * Messages (the payload of a session game message):
 *   podpick     0x0D, number (u8, 1 to 255), racer (u8), grade (7 x u8), condition (7 x u8)     player to host
 *   podpickack  0x0E, number (u8), result (u8: G64_PODPICK_TAKEN or G64_PODPICK_STOCK)        host to player
 * A player sends a pick again until its acknowledgment comes. The host takes a pick once: one whose number is the
 * player's last is only acknowledged again, with the same result.
 *
 * The session event (rb_event): 0x08, player (u8, 0 to 15), racer (u8, 0 to 23, or 0xFF for none), then the seven
 * parts in 9 bytes: part k's grade (3 bits) and condition (7 bits) are bits 10k to 10k + 9, the grade first, each
 * byte's lowest bit first. A racer of 0xFF takes the player's pick away: the player left. Every field is checked
 * before use. */
#ifndef G64_PODPICK_H
#define G64_PODPICK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_IMSG_PODPICK 0x0D
#define G64_IMSG_PODPICKACK 0x0E
#define G64_EVENT_PODPICK 0x08

#define G64_PODPICK_PARTS 7
#define G64_PODPICK_RACERS 24
#define G64_PODPICK_GRADES 6
#define G64_PODPICK_NONE 0xFF

#define G64_PODPICK_TAKEN 0
#define G64_PODPICK_STOCK 1

#define G64_PODPICK_MSG_SIZE 17
#define G64_PODPICK_ACK_SIZE 3
#define G64_PODPICK_EVENT_SIZE 12

typedef struct {
    uint8_t racer;                       /* 0 to 23, or G64_PODPICK_NONE */
    uint8_t grade[G64_PODPICK_PARTS];    /* 1 to 6 */
    uint8_t cond[G64_PODPICK_PARTS];     /* 0 to 100 */
} g64_podpick;

typedef struct {
    uint8_t number;
    g64_podpick pick;
} g64_podpick_msg;

/* No pick: racer G64_PODPICK_NONE, stock parts. */
void g64_podpick_none(g64_podpick *p);
/* The stock pick: Glover (racer 0), every part grade 1 at full condition. */
void g64_podpick_stock(g64_podpick *p);
/* The host's check. Returns G64_PODPICK_TAKEN for a pick it can use as it is, or G64_PODPICK_STOCK after it made p
   the stock pick. */
int g64_podpick_check(g64_podpick *p);
int g64_podpick_same(const g64_podpick *a, const g64_podpick *b);

/* Each parser returns 0, or -1 for a malformed message. A pick's values are left as they came: the host checks them
   with g64_podpick_check. A writer returns the bytes written. */
int g64_parse_podpick(const uint8_t *d, size_t len, g64_podpick_msg *out);
size_t g64_write_podpick(uint8_t *d, const g64_podpick_msg *m);
int g64_parse_podpick_ack(const uint8_t *d, size_t len, uint8_t *number, uint8_t *result);
size_t g64_write_podpick_ack(uint8_t *d, uint8_t number, uint8_t result);
/* The event's pick is either none or one that g64_podpick_check takes. */
int g64_parse_podpick_event(const uint8_t *d, size_t len, int *player, g64_podpick *out);
size_t g64_write_podpick_event(uint8_t *d, int player, const g64_podpick *p);

#ifdef __cplusplus
}
#endif

#endif
