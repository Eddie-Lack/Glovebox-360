/* Cheats in the online game (docs/playing-online.md, "Cheats"): the messages and the session events. Pure functions:
 * no game, no network. The fuzz target (tests/fuzz/cheats_fuzz.c) feeds them random bytes.
 *
 * A player asks the host for a cheat with a request. The host decides by the sender's player number, which the
 * session gives (never by a field of the message): the host itself may always, the others while the host lets
 * everyone. The host then puts the change into each game it concerns as a session event on a confirmed frame
 * (instances.c). Every machine makes it in the same frame, and a player who joins later runs it from the log.
 *
 * Messages (the payload of a session game message), all numbers little-endian:
 *   cheat     0x08, number (u8, 1 to 255), op (u8), target (u8: a player, or 0xFF for everyone), a (u8), b (u8)
 *                                                                                      player to host
 *   cheatack  0x09, number (u8): the host has the request with that number             host to player
 *   cheatnote 0x0C, number (u8), player (u8), op (u8), target (u8), a (u8), b (u8), x (u16), y (u16), z (u16)
 *                                                                                      host to every player
 * A player sends a request again until its acknowledgment comes, and then the next one. The host takes a request
 * once: one whose number is the player's last is only acknowledged again.
 *
 * A cheat note tells every player which player used which cheat. Each machine writes the chat's line itself, with
 * the names of the Cheats window (g64_cheat_note_text): no text crosses the network. The host sends each note
 * G64_CHEAT_NOTE_SENDS times, a few frames apart, with a number that goes up by one for each note. A receiver drops
 * a number it has had. The op is a request's op, with its target, a and b as the host took them, or
 * G64_CHEAT_NOTE_SCALE for the map scaler (scale.h), with the scale of each axis in x, y and z. A level select's a
 * is the level the host chose (the hub's newest stage for G64_CHEAT_HUB). There is no note for a player who sends
 * only themselves to a level (the pause menu's Level select: the chat says where they went) or for Cheats for
 * everyone (the chat says it already).
 *
 * A request's op, and its a and b:
 *   G64_CHEAT_SET         a cheat of the game's list (a, 0 to 25) on or off (b, 0 or 1). INFINITE LIVES, INFINITE
 *                         ENERGY, OPEN PORTALS and OPEN LEVELS hold for the whole session. ALL CHEATS OFF! also ends
 *                         those. The others are for the game the target is in: the sender's own game for everyone.
 *   G64_CHEAT_SEND        the target goes to a level (a, 0 to 41, or G64_CHEAT_HUB for the hub's newest stage).
 *                         Everyone means every player of the session. The pause menu's Level select sends this,
 *                         with the sender as the target. A host that takes no cheats (g64_ihost_set_cheats) still
 *                         takes that one.
 *   G64_CHEAT_HEALTH      full health for the target. Everyone means everyone in the sender's game.
 *   G64_CHEAT_CHECKPOINT  the target goes back to their last checkpoint. Everyone as for the health.
 *   G64_CHEAT_OPEN        every player may use the cheats (a, 0 or 1). Only the host may send it.
 *   G64_CHEAT_RESTART     practice: the sender's level starts again (a and b 0). The target is the sender.
 *   G64_CHEAT_SAVE_STATE  practice: the sender's game is saved in slot a (0 to G64_PRACTICE_SLOTS - 1).
 *   G64_CHEAT_LOAD_STATE  practice: the sender's game is loaded from slot a.
 *   G64_CHEAT_RNG         practice: the random number rule (a, an action: 0 normal, 1 hold the seed, 2 the seed for
 *                         each level start, 3 one call; weemitt's g64practice.h). The target is the sender.
 *   G64_CHEAT_PRACTICE    practice: a value of the sender's game (a, G64_PRACTICE_LIVES to G64_PRACTICE_BALL) set to
 *                         b (g64_practice_value_ok).
 *   G64_CHEAT_SAVE_AT, G64_CHEAT_LOAD_AT   practice: a save or load of slot (a & 15) at the frame of the sender's game
 *                         whose low 12 bits are (a >> 4) << 8 | b. The host puts it on that frame, or drops it when
 *                         the frame has passed. The event is a G64_CHEAT_SAVE_STATE or G64_CHEAT_LOAD_STATE.
 *   G64_CHEAT_POKE        practice (milestone 12): a write to the game's memory, or a poke that runs every frame. Its
 *                         message is longer: number, op, target, a, b, then the address (u32) and the value (u32). The
 *                         address is an offset in the N64's RDRAM (0 to G64_POKE_RAM - 1). a holds the poke's slot
 *                         (bits 0 to 2), its mode (bits 3 to 5, G64_POKE_) and its size (bits 6 and 7: 1, 2 or 4
 *                         bytes). b holds, for a random or a flip poke, the bits that change less one (bits 0 to 4)
 *                         and the period (bits 5 to 7, an index in the game's list of periods). g64_poke_ok checks
 *                         them all.
 *                         A host takes the practice ops only while it has practice on (g64_ihost_set_practice).
 *
 * The session event (rb_event): 0x06, op (u8), players (u16: a bit for each player it is for), a (u8), b (u8),
 * mask (u32).
 *   G64_CHEAT_STATE       the session's state: the held cheats (mask) and whether everyone may use the cheats (a)
 *   G64_CHEAT_SET         cheat a to b, for the players
 *   G64_CHEAT_SEND        the players leave for level a of world b
 *   G64_CHEAT_HEALTH, G64_CHEAT_CHECKPOINT   for the players
 *   G64_CHEAT_SAVE_STATE, G64_CHEAT_LOAD_STATE   slot a, for one player. A reset is a G64_CHEAT_SEND to the level.
 *   G64_CHEAT_RNG         action a (0 to 3, mask 0, b 0) for one player's request; or action 4, the host's own,
 *                         which sets the rule to mode b (0 to 2) and seed mask.
 *   G64_CHEAT_PRACTICE    value a set to b for one player (mask 0).
 *   G64_CHEAT_POKE        a poke for one player's game: a and b as in the request, the value in mask, then the address
 *                         (u32). This event is G64_CHEAT_POKE_EVENT_SIZE bytes; the others are G64_CHEAT_EVENT_SIZE.
 * Every field is checked before use. */
#ifndef G64_CHEATS_H
#define G64_CHEATS_H

#include <stddef.h>
#include <stdint.h>

#define G64_IMSG_CHEAT 0x08
#define G64_IMSG_CHEATACK 0x09
#define G64_IMSG_CHEATNOTE 0x0C
#define G64_EVENT_CHEAT 0x06

#define G64_CHEAT_STATE 1
#define G64_CHEAT_SET 2
#define G64_CHEAT_SEND 3
#define G64_CHEAT_HEALTH 4
#define G64_CHEAT_CHECKPOINT 5
#define G64_CHEAT_OPEN 6
/* A cheat note's op for the map scaler. */
#define G64_CHEAT_NOTE_SCALE 7
/* Practice (docs/console-faithful.md, milestone 8): a reset and the savestates' slots. */
#define G64_CHEAT_RESTART 8
#define G64_CHEAT_SAVE_STATE 9
#define G64_CHEAT_LOAD_STATE 10
/* Ten slots for the player, and the recording's own (docs/console-faithful.md, milestone 11). */
#define G64_PRACTICE_SLOTS 11
/* Practice (milestone 10): the random number rule. Its actions a player may ask for, and the host's own. */
#define G64_CHEAT_RNG 11
#define G64_RNG_ASK_ACTIONS 4
#define G64_RNG_RULE_ACTION 4
#define G64_RNG_RULE_MODES 3
/* Practice (milestone 11): a value of the game set for one player, and a save or load at a frame. */
#define G64_CHEAT_PRACTICE 12
#define G64_CHEAT_SAVE_AT 13
#define G64_CHEAT_LOAD_AT 14
/* Practice (milestone 12): a write to the game's memory. */
#define G64_CHEAT_POKE 15
enum { G64_PRACTICE_LIVES, G64_PRACTICE_HEALTH, G64_PRACTICE_GARIBS, G64_PRACTICE_PICKUP, G64_PRACTICE_BALL,
       /* Milestone 12: the tools that need the game's hooks (weemitt's g64practice.h). */
       G64_PRACTICE_MOON,       /* moon jump: 0 off, 1 on */
       G64_PRACTICE_NOCLIP,     /* 0 off, 1 to 6 on at a speed of 2, 4, 8, 16, 32 or 64 */
       G64_PRACTICE_CAMERA,     /* the camera's speed: 0 normal, 1 fast, 2 faster */
       G64_PRACTICE_CHAOS,      /* chaos inputs: 0 off, 1 rare, 2 sometimes, 3 often */
       G64_PRACTICE_ACTION,     /* set the glove's action: an index in the list (G64_PRACTICE_ACTIONS) */
       G64_PRACTICE_BALL_STATE, /* set the ball's state: 0 burst, 1 release, 2 normal */
       G64_PRACTICE_DIFFICULTY, /* the file's difficulty: 0 easy, 1 medium, 2 hard (milestone 13) */
       G64_PRACTICE_SPAWN,      /* Spawn actor: a garib, a pick-up or an enemy (G64_SPAWN_ in g64practice.h, 0 to 77) */
       G64_PRACTICE_TRAINERS,   /* the trainers that run in the game: G64_TRAINER_ bits, 0 to 7 (milestone 14) */
       G64_PRACTICE_WHATS };
/* The glove actions that Set action offers, and the noclip speeds. */
#define G64_PRACTICE_ACTIONS 41
#define G64_PRACTICE_NOCLIP_SPEEDS 6
/* The highest value of each: lives 9, health 1 to 3, garibs 99, a pick-up's choice 0 to 15 (0 the rubber ball), the
   ball controls 0 (Easy) or 1 (Normal), moon jump 1, noclip 6, the camera's speed 2, chaos 3, an action 40 and the
   ball's state 2. */
int g64_practice_value_ok(int what, int value);

/* A poke's modes (G64_CHEAT_POKE's a, bits 3 to 5). */
enum {
    G64_POKE_CLEAR,     /* the slot's poke ends: address, value and b 0 */
    G64_POKE_WRITE,     /* the value is written once, now: slot 0 */
    G64_POKE_FREEZE,    /* the value is written at the start of every frame */
    G64_POKE_RANDOM,    /* every period, the low bits get random bits; the others keep the value's */
    G64_POKE_FLIP,      /* every period, one random bit of the low bits flips */
    G64_POKE_FLIP_ONCE, /* one random bit of the range from the address flips, now: the value is the range's length
                           (1 to G64_POKE_RANGE), size 1, slot 0 */
    G64_POKE_CLEAR_ALL, /* every poke ends: slot, address and value 0 */
    G64_POKE_MODES
};
/* A flip's region (G64_POKE_FLIP_ONCE's b): the range at the address, the glove's or the ball's actor, or one of the
   level's actors that the game picks. */
enum { G64_FLIP_RANGE, G64_FLIP_GLOVE, G64_FLIP_BALL, G64_FLIP_ACTORS, G64_FLIP_REGIONS };
#define G64_POKE_SLOTS 8
#define G64_POKE_PERIODS 6
/* The N64's RDRAM: 8 MB with the Expansion Pak. Pokes reach only this part of the game's memory. */
#define G64_POKE_RAM 0x800000u
#define G64_POKE_RANGE 65536u
/* a and b from their parts. */
#define G64_POKE_A(slot, mode, size) ((slot) | (mode) << 3 | ((size) == 4 ? 2 : (size) == 2 ? 1 : 0) << 6)
#define G64_POKE_B(bits, period) (((bits) - 1) | (period) << 5)
#define G64_POKE_SLOT(a) ((a) & 7)
#define G64_POKE_MODE(a) (((a) >> 3) & 7)
#define G64_POKE_SIZE(a) (1 << (((a) >> 6) & 3))
#define G64_POKE_BITS(b) (((b) & 31) + 1)
#define G64_POKE_PERIOD(b) ((b) >> 5)
/* 1 when a poke's a, b, address and value keep the rules above. */
int g64_poke_ok(int a, int b, uint32_t address, uint32_t value);
/* A frame of a save or load at a frame: its low 12 bits. */
#define G64_PRACTICE_FRAME_MASK 0xFFFu

/* The cheats of the game's list, and the ones that hold for the session (weemitt's g64cheats.h). */
#define G64_CHEAT_COUNT 26
#define G64_CHEAT_HELD ((1u << 3) | (1u << 6) | (1u << 24) | (1u << 25))
#define G64_CHEAT_ALL_OFF 22
/* The spells. A spell pick-up sets the same bits (SPELLS in g64cheats.c). */
#define G64_CHEAT_SPELLS (0x7Fu << 14)
/* The levels a player may be sent to: 0 to 41. */
#define G64_CHEAT_LEVELS 42
#define G64_CHEAT_HUB 0xFE
#define G64_CHEAT_EVERYONE 0xFF

#define G64_CHEAT_MSG_SIZE 6
#define G64_CHEAT_POKE_MSG_SIZE 14
#define G64_CHEAT_ACK_SIZE 2
#define G64_CHEAT_EVENT_SIZE 10
#define G64_CHEAT_POKE_EVENT_SIZE 14
#define G64_CHEAT_NOTE_SIZE 13
#define G64_CHEAT_NOTE_SENDS 3
/* The cheats of Unlock all levels: the Cheats window sends both, and the chat shows one note. */
#define G64_CHEAT_PORTALS 24
#define G64_CHEAT_LEVELS_OPEN 25

/* address and value: G64_CHEAT_POKE's, 0 for every other op. */
typedef struct {
    uint8_t number, op, target, a, b;
    uint32_t address, value;
} g64_cheat_msg;

/* address: G64_CHEAT_POKE's (its value is in mask), 0 for every other op. */
typedef struct {
    uint8_t op, a, b;
    uint16_t players;
    uint32_t mask;
    uint32_t address;
} g64_cheat_event;

typedef struct {
    uint8_t number, player, op, target, a, b;
    uint16_t x, y, z;
} g64_cheat_note;

/* Each parser returns 0, or -1 for a malformed message. A writer returns the bytes written: a request or an event
   of G64_CHEAT_POKE needs G64_CHEAT_POKE_MSG_SIZE or G64_CHEAT_POKE_EVENT_SIZE bytes. */
int g64_parse_cheat(const uint8_t *d, size_t len, g64_cheat_msg *out);
size_t g64_write_cheat(uint8_t *d, const g64_cheat_msg *m);
int g64_parse_cheat_ack(const uint8_t *d, size_t len, uint8_t *number);
size_t g64_write_cheat_ack(uint8_t *d, uint8_t number);
int g64_parse_cheat_event(const uint8_t *d, size_t len, g64_cheat_event *out);
size_t g64_write_cheat_event(uint8_t *d, const g64_cheat_event *e);
int g64_parse_cheat_note(const uint8_t *d, size_t len, g64_cheat_note *out);
size_t g64_write_cheat_note(uint8_t *d, const g64_cheat_note *n);
/* The chat's line for a note, such as "NAME: INFINITE HEALTH", in out (always ended with a 0 when size > 0). The
   names come from the callbacks: a player's name, a cheat of the game's list by its number, and a level's name. A
   callback may give NULL. Returns 0, or -1 when the note has no line (out is then ""). */
typedef const char *(*g64_cheat_name_fn)(int n);
int g64_cheat_note_text(char *out, size_t size, const g64_cheat_note *n, g64_cheat_name_fn player,
                        g64_cheat_name_fn cheat, g64_cheat_name_fn level);

/* 1 when player from may make the request: the host (player 0) always; another player while open is 1, except for
   G64_CHEAT_OPEN. */
int g64_cheat_allowed(int from, int open, const g64_cheat_msg *m);

/* The cheat events that wait for a frame of one game, oldest first, each with the player who asked for it. A player
   has at most G64_CHEAT_PER_PLAYER events in it at a time: one player's requests leave room for everyone else's.
   The host doesn't acknowledge a request that finds no room, and the player's program sends it again. */
#define G64_CHEAT_QUEUE 32
#define G64_CHEAT_PER_PLAYER 2
typedef struct {
    g64_cheat_event e[G64_CHEAT_QUEUE];
    uint8_t from[G64_CHEAT_QUEUE];
    int count;
} g64_cheat_queue;
/* 1 when player from (0 to 15) may add an event now. */
int g64_cheat_queue_room(const g64_cheat_queue *q, int from);
/* Adds an event of player from. Returns 0, or -1 when there is no room for it. */
int g64_cheat_queue_push(g64_cheat_queue *q, int from, const g64_cheat_event *e);
/* Takes the oldest event out. Returns 0, or -1 when the queue is empty. */
int g64_cheat_queue_pop(g64_cheat_queue *q, g64_cheat_event *out);

#endif
