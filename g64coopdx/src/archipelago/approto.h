/* The Archipelago protocol for Glover PC (docs/archipelago.md): the state of one connection, without any I/O.
 *
 * ap_proto_receive takes one message from the server (a JSON array of commands) and changes the state. The client's
 * own messages go to an outbox that the caller sends. The ids follow the APWorld's formula
 * (archipelago/glover_pc/data.py): a location is AP_BASE_ID + bit * 1000 + kind, an item AP_BASE_ID + its number.
 *
 * Every count, index and id from the server is checked. A message that breaks the protocol is dropped; one that
 * would make the state wrong ends the connection (AP_PROTO_BROKEN). */
#ifndef APPROTO_H
#define APPROTO_H

#include <stddef.h>
#include <stdint.h>

#define AP_BASE_ID 7270000
#define AP_GAME "Glover PC"
#define AP_LOCATIONS 30000 /* bit * 1000 + kind, for 30 bits */
#define AP_MAX_ITEMS 65536 /* the most items one slot may receive */
#define AP_NAME_MAX 64
#define AP_PLAYERS_MAX 1024 /* the most player names kept */
#define AP_SHOWN_NAME 33    /* a name as the game shows it: at most 32 printable characters */
#define AP_OUTBOX 64
#define AP_OUT_MAX 262144

/* Item numbers (id - AP_BASE_ID). */
#define AP_ITEM_KEY_FIRST 1 /* 1 to 6: the worlds' keys */
#define AP_ITEM_DOOR_FIRST 10 /* 10 to 27: world * 3 + n */
#define AP_ITEM_CRYSTAL 30
#define AP_ITEM_SPELL 31
#define AP_ITEM_LIFE 40
#define AP_ITEM_HEALTH 41
#define AP_ITEM_FROG 50
#define AP_ITEM_STUN 51
#define AP_ITEM_GATE_FIRST 60 /* 60 to 76: the in-level items, in the game's gate table's order */
#define AP_GATES 17
#define AP_ITEM_MOVE_FIRST 80 /* 80 to 91: the moves, in the game's G64AP_MOVE_ order */
#define AP_MOVES 12
#define AP_ITEM_BALL_FIRST 100 /* 100 to 103: Bowling Ball, Ball Bearing, Crystal Ball, Power Ball */
#define AP_BALLS 4

#define AP_PROTO_WAIT_ROOM 0      /* waiting for RoomInfo */
#define AP_PROTO_WAIT_CONNECTED 1 /* Connect sent */
#define AP_PROTO_READY 2          /* Connected */
#define AP_PROTO_REFUSED 3        /* ConnectionRefused: see refusal */
#define AP_PROTO_BROKEN 4         /* the server broke the protocol */
#define AP_PROTO_WRONG_SEED 5     /* the room's seed is not the save's */

/* Refusals, as bits. */
#define AP_REFUSED_SLOT 1
#define AP_REFUSED_GAME 2
#define AP_REFUSED_VERSION 4
#define AP_REFUSED_PASSWORD 8
#define AP_REFUSED_ITEMS 16
#define AP_REFUSED_OTHER 32

typedef struct ApSlotData {
    int crystalsNeeded, doorKeys, garibsanity, deathLink, startingWorld, levelGates;
    int moves, ballForms, powerBall; /* moves: bit m for each move that is an item */
    /* Entrances, or -1 for the game's own: the world (0 to 5) behind each hub portal, and the level bit (0 to 29)
       whose level each level bit's entrance leads to. */
    signed char portals[6], entrances[30];
    /* Warps, or -1 for the game's own: the warp (0 to 11) whose arrival point each warp leads to. */
    signed char warps[12];
} ApSlotData;

typedef struct ApProto {
    int state;
    int refusal;
    char slot[AP_NAME_MAX];
    char password[AP_NAME_MAX];
    char uuid[40];
    char seed[AP_NAME_MAX]; /* the room's seed, from RoomInfo */
    char expectSeed[AP_NAME_MAX]; /* the save's seed, or empty for a new save */
    int team, slotNumber;
    ApSlotData slotData;
    /* Items: the ids received in order, and the slot of the player whose world held each. */
    int32_t *items;
    int32_t *senders;
    int32_t itemCount;
    /* The players' names, by slot: from Connected's and RoomUpdate's players. */
    struct {
        int32_t slot;
        char name[AP_SHOWN_NAME];
    } *players;
    int32_t playerCount;
    /* Locations checked, here or on the server: a bit for each location number. */
    uint8_t checked[AP_LOCATIONS / 8];
    int goal;
    /* DeathLink: deaths received and not yet taken, and the time of the last one sent. */
    int deathsIn;
    char lastDeathTime[32];
    /* The outbox. */
    char *out[AP_OUTBOX];
    int outCount;
} ApProto;

/* Starts a connection's state. seed is the save's seed, or "" for a new save. Returns 0, or -1 without memory. */
int ap_proto_init(ApProto *p, const char *slot, const char *password, const char *uuid, const char *seed);
void ap_proto_free(ApProto *p);
/* Takes one message from the server. Returns 0, or -1 when the message was dropped. */
int ap_proto_receive(ApProto *p, const char *text, size_t len);
/* A location checked in the game (its number). It goes to the server once the connection is ready. */
void ap_proto_check(ApProto *p, int32_t location);
/* Marks a location checked without sending it, and sends every checked location in one message. */
void ap_proto_mark(ApProto *p, int32_t location);
void ap_proto_send_checks(ApProto *p);
/* The goal reached. */
void ap_proto_goal(ApProto *p);
/* A death here, for DeathLink. now is the time in seconds since 1970. */
void ap_proto_death(ApProto *p, double now);
/* Takes the oldest message to send, which the caller frees. NULL when there is none. */
char *ap_proto_take(ApProto *p);
/* The number of items of one kind received (an item number). */
int32_t ap_proto_count(const ApProto *p, int32_t item);
/* A player's name for a slot, or NULL. */
const char *ap_proto_player(const ApProto *p, int32_t slot);
/* An item number's name in the APWorld (data.py), or NULL. */
const char *ap_item_name(int32_t item);
/* 1 when a location number is checked. */
int ap_proto_checked(const ApProto *p, int32_t location);

#endif
