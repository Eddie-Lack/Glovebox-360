/* The map scaler (docs/map-scaler.md): the chat command, the messages and the session event. Pure functions: no game,
 * no network. The fuzz target (tests/fuzz/scale_fuzz.c) feeds them random bytes.
 *
 * A player types /scale X/Y/Z in the chat. Their program reads it into three whole numbers, the scale of each axis
 * in hundredths, and asks the host with a request. Text never crosses the network. The host decides by the sender's
 * player number, which the session gives, by the rule of the cheats: the host itself may always, the others while
 * the host lets everyone use the cheats. Nobody may in the level editor, or where the host has no cheats. The host
 * keeps the session's scale. Every instance that has another scale gets a session event on a confirmed frame: its
 * players leave for the same level, as a cheat's send does. Their new instance is built at the session's scale, and
 * so is every instance from then on. A move carries the scale (imsg.h, G64_MOVE_SCALE).
 *
 * Messages (the payload of a session game message), all numbers little-endian:
 *   scale     0x0A, number (u8, 1 to 255), x (u16), y (u16), z (u16)            player to host
 *   scaleack  0x0B, number (u8), result (u8: G64_SCALE_DONE, _SAME or _REFUSED)   host to player
 * A player sends a request again until its acknowledgment comes. The host takes a request once: one whose number is
 * the player's last is only acknowledged again, with the same result.
 *
 * The session event (rb_event): 0x07, players (u16: a bit for each player it is for), level (u8), world (u8), x
 * (u16), y (u16), z (u16). The players leave for that level of that world. The scale is the one their new instance
 * will have. Every field is checked before use. */
#ifndef G64_SCALE_H
#define G64_SCALE_H

#include <stddef.h>
#include <stdint.h>

#define G64_IMSG_SCALE 0x0A
#define G64_IMSG_SCALEACK 0x0B
#define G64_EVENT_SCALE 0x07

/* The smallest, the largest and the normal scale of an axis, in hundredths (weemitt's g64scale.h). */
#define G64_SCALE_LO 25
#define G64_SCALE_HI 300
#define G64_SCALE_ONE 100

#define G64_SCALE_DONE 0
#define G64_SCALE_SAME 1
#define G64_SCALE_REFUSED 2

#define G64_SCALE_MSG_SIZE 8
#define G64_SCALE_ACK_SIZE 3
#define G64_SCALE_EVENT_SIZE 11

typedef struct {
    uint8_t number;
    uint16_t s[3];
} g64_scale_msg;

typedef struct {
    uint16_t players;
    uint8_t level, world;
    uint16_t s[3];
} g64_scale_event;

/* A value clamped to G64_SCALE_LO .. G64_SCALE_HI. */
uint16_t g64_scale_clamp(long v);
/* Reads a chat line. Returns 0 for a line that isn't the command, 1 for the command with its scale in out (each
   axis clamped), or -1 for the command with a value that can't be read. The command is "/scale X/Y/Z", "/scale X"
   (every axis) or "/scale r" (100/100/100). A value is a number with at most two decimals, such as 2, 0.5 or 1.25. */
int g64_scale_command(const char *line, uint16_t out[3]);
/* Writes a scale as the command takes it, such as "2/1/2" or "1.5/1/0.25". Returns the bytes written. */
size_t g64_scale_format(char *out, size_t size, const uint16_t s[3]);
/* 1 when player from may ask: the host (player 0) always, another player while open is 1. */
int g64_scale_allowed(int from, int open);

/* Each parser returns 0, or -1 for a malformed message. A request's values are clamped. A writer returns the bytes
   written. */
int g64_parse_scale(const uint8_t *d, size_t len, g64_scale_msg *out);
size_t g64_write_scale(uint8_t *d, const g64_scale_msg *m);
int g64_parse_scale_ack(const uint8_t *d, size_t len, uint8_t *number, uint8_t *result);
size_t g64_write_scale_ack(uint8_t *d, uint8_t number, uint8_t result);
int g64_parse_scale_event(const uint8_t *d, size_t len, g64_scale_event *out);
size_t g64_write_scale_event(uint8_t *d, const g64_scale_event *e);

#endif
