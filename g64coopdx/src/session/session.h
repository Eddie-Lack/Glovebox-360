/* The session in the direct mode: a host waits on a UDP port, players join by its address, and the host starts the
 * game when everyone is in (docs/discovery/netcode.md, "The handshake"). After the start the session carries the
 * rollback core's messages between the host and each client.
 *
 * Messages, all numbers little-endian. The first byte is the type; the rollback core's own types are 1 to 5.
 * The first three travel in the clear:
 *   hello    0x40, "G64", protocol (u8), rom (u32: a hash of the player's ROM), build (u32: a hash of the program's
 *            build id), glove color (u32), ball color (u32), the joiner's public key (32 bytes), the id of the
 *            joiner's packs (16 bytes, zeros for none: g64_pack_list_id), name (up to 16 bytes). A joiner's repeats of its hello have the same bytes.
 *   welcome  0x41, player (u8), players (u8), the host's public key for this player (32 bytes)
 *   refuse   0x42, reason (u8)
 * The hello and the welcome give the two ends a key (seal.h). Every later message travels sealed with it:
 *   sealed   0x48, counter (u64), the message below encrypted, check (16 bytes)
 * Nobody on the path, the relay included, can read a sealed message, and nobody without the key can forge one,
 * change one or play one back. A message in the clear after the welcome is dropped. The players have no
 * identities: someone who can change packets on the path during the hello could sit in the middle
 * (docs/discovery/netcode.md, "Encryption").
 *   start    0x43, players (u8: the game's places), level (u8), deadline (u8), flags (u8: the host's options,
 *            G64_FLAG_), present (u16: a bit for each player who is in now), start members (u16: a bit for each
 *            player who was in at the start), seed (u32: the host's random number for the game; the canvas's
 *            song comes from it), game (u8: the game's number, see lobby), and for each place: glove color (u32), ball color (u32), name (16
 *            bytes, padded with zeros), level (u8: the level the player is in, 0 to 47, or 255 when unknown; it's for
 *            the list of players only, and never enters a game), then the custom options
 *            (G64_SESSION_CUSTOM values, s16 each: weemitt's g64customdef.h; a joiner clamps each to its range, and
 *            the slots after the last option are 0). After the start the host sends it again every second as the list of
 *            players: a player may join a game that has started, and takes a free place or the place of a player
 *            who is gone.
 * A color is G64_COLOR_SET plus 0xRRGGBB when the player chose it, or 0 for the color of their player number.
 * Bits 25 to 28 of a color hold the number of the model the player chose for the glove or the ball (weemitt's
 * g64models.h), less than G64_MODELS. 0 is the game's own model. The model only changes what's drawn.
 *   ping     0x44 (either way; keeps the connection and a router's mapping open)
 *   game     0x45, game (u8: the game's number), then one rollback message. A message whose number isn't the
 *            running game's is dropped: it's from an earlier game and came late.
 *   chat     0x46, from (u8: the sender's player number; the host fills it in from the address), line number (u8),
 *            text (up to G64_CHAT_MAX bytes). A joiner sends its lines to the host, which passes them on. A sender
 *            repeats a line a few times; a receiver drops a line whose number is that player's last one.
 *   kick     0x47 (host to a player it removed)
 *   bye      0x4D (either way: this end leaves the session; its user is told at once, as after a timeout)
 *   profile  0x4E, number (u8), glove color (u32), ball color (u32), name (up to 16 bytes). A joiner to the host after
 *            the start: the player changed their colors, models or name. It's sent again until the list of players
 *            has them. The host drops a message whose number isn't newer than the last one's. The colors reach every
 *            game through a session event at a frame (src/client/instances.c).
 *   lobby    0x4F, game (u8). Host to a player in the game: the host ended the game for everyone, and the players
 *            wait for its next start (g64_session_lobby). The number is the next game's: 0 for the first game, one
 *            more after each lobby, round from 255 to 0. It goes again every RESEND ms until the player answers
 *            with the same bytes. A joiner goes back to the waiting room only for a number newer than its own;
 *            it answers every lobby message while it waits for that game. A player who doesn't answer within
 *            TIMEOUT ms loses the place. The joiners keep their places, their keys and their names. A start or a
 *            game message with an older number is dropped. A start with a newer number during a game means the
 *            lobby message was lost: the joiner goes back to the waiting room, and the lobby message follows.
 *   room     0x50, players (u8: the game's places), in (u16: a bit for each player in the waiting room; bit 0, the
 *            host, is always set), and for each place a name (16 bytes, padded with zeros; zeros for a place that
 *            is empty), then the setup of the next game: level (u8, below G64_SESSION_LEVELS), flags (u8, G64_FLAG_),
 *            the custom options (G64_SESSION_CUSTOM values, s16 each, clamped by the joiner), the length of the
 *            pack's name (u8, 0 to G64_PACK_NAME_MAX; 0 for no pack) and the name. Host to each player while it waits
 *            for the start, every second and at once when the list or the setup changes. A player who is downloading
 *            the pack gets it too. The JOINING page lists these names and shows the setup. A joiner takes it only
 *            while it waits; a start ends its use. The game takes its values from the start alone.
 * The level packs (src/client/pack.h): an ordered list of up to G64_SESSION_PACKS packs, with the id of the list
 * (g64_pack_list_id: the pack's own id for a list of one). A joiner whose hello names another list than the
 * host's, or none, is welcomed all the same when the host may send its packs, and isn't in the game until it has
 * them:
 *   offer    0x49, the list's id (16 bytes), the number of packs (u8, 0 to G64_SESSION_PACKS), then for each pack
 *            in the list's order: its id (16 bytes), the sizes of its manifest (u16), level file (u32), script (u32,
 *            0 for none) and models.bin (u32, 0 for none), the length of its name (u8) and its name (1 to 32
 *            bytes). Host to a joiner who lacks the list, until the joiner answers. An id of zeros and no packs mean
 *            that the host plays without a pack. While the session waits the host may change its list
 *            (g64_session_lobby_packs): each joiner who lacks the new one, or was still downloading the last one,
 *            gets the new offer. A new offer ends a joiner's download of the last one; a joiner who has the offered
 *            list answers ready at once.
 *   want     0x4A, the list's id, the packs the joiner lacks (u8: bit i for the list's pack i), offset (u32). The
 *            joiner asks for the bytes of those packs from that offset: each pack's four files one after another,
 *            and the packs one after another in the list's order. The host answers with a few pieces.
 *   piece    0x4B, the list's id (16 bytes), the packs wanted (u8, as in the want), offset (u32), 1 to 1024 bytes.
 *            A joiner takes pieces of the open offer's list and of its own want in order only, and only after its
 *            player said yes to the offer.
 *   ready    0x4C, the list's id. The joiner has the host's packs (or dropped its own for an offer of none). The
 *            host counts the player in from here and answers with the same message.
 * The session moves the bytes and no more. Its user checks them against the id before it says ready
 * (g64_session_pack_ready).
 * Names and chat lines are text from the network: every byte outside printable ASCII becomes '?'. They never enter
 * the game's state.
 * Every message from the network is untrusted: lengths, counts and player numbers are checked before use. */
#ifndef G64_SESSION_H
#define G64_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "../net/udp.h"

/* 38: the custom option CHRISTMAS (weemitt/src/game/g64xmas.h). 37: an input can carry the D-pad's push (src/rollback/push.h). 36: an input carries the direction of the player's view (rb_input's look_yaw and look_pitch, src/rollback/rollback.h):
   an input is 8 bytes in the input and hint messages and in the log chunks, and a confirm message has the frames' looks after the frames. 35: the host's custom options in the move, and their event 0x09 during a game; the list's id and the want in a
   piece, a new offer while the session waits, and the setup in the room message. 34: the level packs as an ordered list of up to four in the offer, the want and the ready. 33: the scripts' values of up to four scripts in the move and the script event (src/client/imsg.h). 32: practice's value 13 (the trainers that run in the game). 31: practice's values 11 and 12 (Difficulty and Spawn actor). 30: practice's tools of milestone 12 (moon jump, noclip, the camera's speed, chaos, set action) as practice values,
   and the poke: cheat op 15, a longer request and event with an address and a value (src/client/cheats.h). 29: the
   host's custom options at the end of the start. 28: practice's cheat ops 12 to 14 and its eleven slots
   (src/client/cheats.h). 27 added practice's random number rule in the move, and cheat op 11. 26 added the room
   message and the cheat notices of the online game. */
#define G64_PROTOCOL 38
/* The game's levels (0 to 47), for the list of players. */
#define G64_SESSION_LEVELS 48
#define G64_DEFAULT_PORT 27064
#define G64_SESSION_MAX_PLAYERS 16
/* The custom options' slots in the start: more than weemitt's G64C_COUNT, for options to come. */
#define G64_SESSION_CUSTOM 32
/* The host's options, which every machine must share (they change the game's logic). */
#define G64_FLAG_NORMAL_BALL 0x01 /* the game's normal ball controls; without it, the easy ball controls */
#define G64_FLAG_ANY_BALL 0x02    /* a glove may take any free ball; without it, only its own */
#define G64_FLAG_ANY_WORLD 0x04   /* players may go to different worlds; without it, one world at a time */
#define G64_FLAG_EDIT 0x08        /* the level editor's game: players may use the Forge's edit mode */
#define G64_FLAG_CANVAS 0x10      /* the level editor's canvas: level 38 without its boss (src/client/canvas.h) */
#define G64_FLAG_CANVAS_SONG 0x20 /* a save of the canvas: level 38 plays the canvas's song, chosen by the seed */
#define G64_FLAGS_KNOWN 0x3F
#define G64_COLOR_SET 0x1000000u
#define G64_MODELS 8
#define G64_NAME_MAX 16
#define G64_CHAT_MAX 80
/* The bytes of a level pack's id (src/client/pack.h). */
#define G64_PACK_ID_SIZE 16

enum {
    G64_REFUSE_FULL = 1,     /* every player slot is taken */
    G64_REFUSE_ROM = 2,      /* another ROM */
    G64_REFUSE_PROTOCOL = 3, /* another version of g64coopdx: another protocol or another build */
    G64_REFUSE_STARTED = 4,  /* the game has started (not sent any more: a started game takes new players) */
    G64_REFUSE_REMOVED = 5,  /* the host removed a player at this address from the game */
    G64_REFUSE_PACK = 6,     /* the host plays with a level pack that it may not send, and the joiner lacks it */
};

typedef enum {
    G64_SESSION_WAITING,  /* the host waits for players; a joiner waits for the welcome or the start */
    G64_SESSION_STARTED,  /* the game runs */
    G64_SESSION_FAILED,   /* see g64_session_error */
} g64_session_state;

typedef struct g64_session g64_session;

/* Called for each rollback message that arrives after the start. from is the sender's player number on the host,
 * and 0 on a client. */
typedef void (*g64_game_fn)(void *user, int from, const uint8_t *data, size_t len);

/* A host for players players (2 to G64_SESSION_MAX_PLAYERS) on socket s. The host is player 0. s may be NULL: the
 * session then sends and reads nothing until g64_session_set_socket. */
g64_session *g64_session_host(net_socket *s, int players, uint32_t rom, int level, int deadline);
/* A player who joins the host at address to. */
g64_session *g64_session_join(net_socket *s, const net_addr *to, uint32_t rom, const char *name);
void g64_session_free(g64_session *g);

/* Reads every waiting datagram and sends what is due: hellos, welcomes, starts, pings. now is a time in milliseconds
 * from any start. Returns the state. */
g64_session_state g64_session_poll(g64_session *g, uint32_t now, g64_game_fn on_game, void *user);
/* Handles one datagram (g64_session_poll calls it for each one it reads; the fuzz target calls it directly). */
void g64_session_receive(g64_session *g, const net_addr *from, const uint8_t *data, size_t len, uint32_t now,
                         g64_game_fn on_game, void *user);
/* For tests and the fuzz target: handles data as a message that came sealed and was opened. On the host it comes
 * from player from; on a joiner, from the host. A fuzzer can't make a sealed datagram that opens, so this is its
 * way to the code behind the seal. */
void g64_session_test_inner(g64_session *g, int from, const uint8_t *data, size_t len, uint32_t now,
                            g64_game_fn on_game, void *user);
/* After the start: this machine's player number, the number of players, the level and the host's deadline. */
int g64_session_me(const g64_session *g);
int g64_session_players(const g64_session *g);
int g64_session_level(const g64_session *g);
int g64_session_deadline(const g64_session *g);
/* This program's build: a hash of its build id. Every build of the game's code plays another game, so a host
 * refuses a joiner whose build differs (G64_REFUSE_PROTOCOL). Set it on both sides before the first poll. It's 0
 * until set. */
void g64_session_set_build(g64_session *g, uint32_t build);
/* This machine's level pack, by its id (G64_PACK_ID_SIZE bytes; NULL or zeros: none). A pack changes the game, so
 * every machine must have the host's. A joiner whose pack differs gets the host's offer (g64_session_send_pack),
 * or a refusal (G64_REFUSE_PACK). Set it on both sides before the first poll. */
void g64_session_set_pack(g64_session *g, const uint8_t *id);
/* The limits of a pack's parts, which pack.h has too (G64_PACK_MANIFEST_MAX and the others). */
#define G64_PACK_NAME_MAX 32
#define G64_PACK_MANIFEST_LIMIT 1024
#define G64_PACK_LEVEL_LIMIT (1024 * 1024)
#define G64_PACK_SCRIPT_LIMIT (256 * 1024)
/* models.bin: at most 4 MiB of banks and a header of 24 bytes (G64_PACK_MODELS_MAX). The smallest file names one
   retail bank and has no banks of its own: a header of 16 bytes. */
#define G64_PACK_MODELS_LIMIT (4 * 1024 * 1024 + 24)
#define G64_PACK_MODELS_MIN 16
typedef struct {
    uint8_t id[G64_PACK_ID_SIZE];
    char name[G64_PACK_NAME_MAX + 1];
    size_t manifestSize, levSize, scriptSize, modelsSize; /* the pack's bytes: the four files one after another */
} g64_pack_offer;
typedef enum {
    G64_PACK_NONE,    /* the host has made no offer: this machine has the host's pack, or the offer is still to come */
    G64_PACK_OFFERED, /* the host offered its pack: the player decides (g64_session_pack_offer) */
    G64_PACK_LOADING, /* the player said yes, and the pieces come */
    G64_PACK_LOADED,  /* every byte is here: check them, then say ready */
    G64_PACK_READY,   /* this machine has the pack and tells the host */
    G64_PACK_DONE,    /* the host counts this player in */
} g64_pack_state;
/* The most packs of a session: one for each script a game runs (src/client/imsg.h, G64_SCRIPTS_MAX). */
#define G64_SESSION_PACKS 4
/* The session's packs, in their order, and the list's id. */
typedef struct {
    uint8_t id[G64_PACK_ID_SIZE];
    int count;
    g64_pack_offer packs[G64_SESSION_PACKS];
} g64_pack_list;
/* On the host, after g64_session_set_pack and before the first poll: the host may send its packs to a joiner who
 * lacks them. list has their ids, names and sizes, and bytes[i] the four files of pack i one after another; the
 * bytes stay the caller's and must live as long as the session. The list's id is the one g64_session_set_pack set.
 * With no pack, call it with NULL, NULL: a joiner who came with packs then plays without them. Without this call
 * the host refuses a joiner whose list differs. A list with a pack outside the limits below sends nothing. */
void g64_session_send_packs(g64_session *g, const g64_pack_list *list, const uint8_t *const *bytes);
/* The same for a list of one pack, info, whose id is the one g64_session_set_pack set. */
void g64_session_send_pack(g64_session *g, const g64_pack_offer *info, const uint8_t *bytes);
/* On the host, while the session waits (before the first start, or after g64_session_lobby): the session's list of
 * packs changes to id (NULL: none) and list, as g64_session_set_pack and g64_session_send_packs would set them. Each
 * joiner who lacks it gets the offer, and isn't in the next game until they have it. now is the session's clock.
 * Returns 0, or -1 when the session doesn't wait. g64_session_lobby_pack does the same for a list of one pack, info
 * (NULL: none), whose id is id. */
int g64_session_lobby_packs(g64_session *g, const uint8_t *id, const g64_pack_list *list, const uint8_t *const *bytes,
                            uint32_t now);
int g64_session_lobby_pack(g64_session *g, const uint8_t *id, const g64_pack_offer *info, const uint8_t *bytes,
                           uint32_t now);
/* On the host: 1 while player p is in the room and doesn't have the session's packs yet. */
int g64_session_pack_needed(const g64_session *g, int p);
/* The packs' name in the waiting room's setup (room): the host's, or "" for none. Printable ASCII is kept. */
void g64_session_set_pack_name(g64_session *g, const char *name);
/* On a joiner: the host's setup of the next game from the waiting room's list, for the JOINING page only. Returns 0
 * before a list with a setup came. custom gets G64_SESSION_CUSTOM values, pack the packs' name ("" for none). */
int g64_session_room_setup(const g64_session *g, int *level, int *flags, short *custom, char *pack, size_t packSize);
/* On a joiner: one more for each new offer from the host. A change means the offer that the player answers is
 * another one. */
unsigned g64_session_pack_serial(const g64_session *g);
/* On a joiner: where the packs stand, and the host's offer once the state is G64_PACK_OFFERED or later. Every
 * field of the offer is from the network: the names are printable ASCII, the sizes are within the limits above,
 * and an offer of no pack has an id of zeros and no packs. g64_session_pack_offer gives the list's first pack (all
 * zeros for none). */
g64_pack_state g64_session_pack_state(const g64_session *g);
const g64_pack_list *g64_session_pack_list(const g64_session *g);
const g64_pack_offer *g64_session_pack_offer(const g64_session *g);
/* The player said yes to the download of the packs of want (bit i for the list's pack i: those this machine
 * lacks). Returns 0, or -1 (no offer, an offer of no pack, a want of none or of packs outside the list, or no
 * memory). To say no, end the session. g64_session_pack_accept wants every pack of the list. */
int g64_session_pack_accept_some(g64_session *g, unsigned want);
int g64_session_pack_accept(g64_session *g);
/* The bytes that have come so far, and all of them once the state is G64_PACK_LOADED (NULL before): the wanted
   packs' bytes one after another, in the list's order. */
size_t g64_session_pack_have(const g64_session *g);
const uint8_t *g64_session_pack_bytes(const g64_session *g);
/* This machine has the packs of the host's offer now: from the download (after the caller checked the bytes
 * against the offer's ids), from copies it had kept, or, for an offer of no pack, by playing without its own. The
 * session's list becomes the offer's and the host is told. */
void g64_session_pack_ready(g64_session *g);
/* The host's options (G64_FLAG_): the host sets them before the start; a joiner gets them with the start. */
int g64_session_flags(const g64_session *g);
void g64_session_set_flags(g64_session *g, int flags);
/* The host's random number for the game: the host sets it before the start; a joiner gets it with the start. */
uint32_t g64_session_seed(const g64_session *g);
void g64_session_set_seed(g64_session *g, uint32_t seed);
/* The host's custom options (G64_SESSION_CUSTOM values; weemitt's g64customdef.h names the first G64C_COUNT): the host
 * sets them before the start, each clamped, or the defaults with NULL; a joiner gets them with the start, clamped. */
const short *g64_session_custom(const g64_session *g);
void g64_session_set_custom(g64_session *g, const short *values);
/* On the host: the socket that the session sends on and reads from from now on. A session made with no socket
 * (NULL) plays alone, with no network port; this call opens it to joiners later (the level editor's invite). */
void g64_session_set_socket(g64_session *g, net_socket *s);
/* This machine's player's glove and ball colors, before the start (0, or G64_COLOR_SET plus 0xRRGGBB). After the
 * start, every player's, by player number; the host has them as the joiners sent them. */
void g64_session_set_colors(g64_session *g, uint32_t glove, uint32_t ball);
/* This machine's player's colors and name, also after the start: a joiner then sends them to the host (profile). A
 * color that isn't valid changes nothing. */
void g64_session_set_profile(g64_session *g, uint32_t glove, uint32_t ball, const char *name);
void g64_session_colors(const g64_session *g, int p, uint32_t *glove, uint32_t *ball);
/* This machine's player's name (up to G64_NAME_MAX characters), before the first poll. A joiner's name given to
 * g64_session_join stays unless this is called. After the start g64_session_name gives every player's name, by
 * player number; the host has the names as the joiners sent them, also before the start. */
void g64_session_set_name(g64_session *g, const char *name);
const char *g64_session_name(const g64_session *g, int p);
/* Chat. g64_session_chat sends one line (up to G64_CHAT_MAX characters) to every other player. fn is called once for
 * each line that arrives, with its sender's player number; the text lives only for the call. */
typedef void (*g64_chat_fn)(void *user, int from, const char *text);
void g64_session_on_chat(g64_session *g, g64_chat_fn fn, void *user);
void g64_session_chat(g64_session *g, const char *text);
/* On the host: the address player p sends from (through the relay: their place in the room), or NULL. */
const net_addr *g64_session_peer_addr(const g64_session *g, int p);
/* On the host: removes player p. Before the start their place is free again. After it they count as gone
 * (g64_session_gone). Their program is told, and told again if it goes on sending. */
/* It gives 1 when it removed the player, 0 when there was no one to remove (an empty place, or one already removed). */
int g64_session_kick(g64_session *g, int p);
/* This end leaves the session: the host tells every player, a joiner tells the host (the bye message). Call it
 * before g64_session_free. The other end then acts as on a timeout, at once. */
void g64_session_bye(g64_session *g);
/* The level each player is in, for the list of players (the start's level byte). The host sets it; it reaches the
 * joiners with the list. g64_session_player_level gives it, or -1 when it isn't known. */
void g64_session_set_level(g64_session *g, int p, int level);
int g64_session_player_level(const g64_session *g, int p);
/* On the host: starts the game now, with the players who are in. Others may still join, while there are places.
 * Without it the game starts when every place is taken. */
void g64_session_begin(g64_session *g);
/* On the host after the start: ends the game for everyone and goes back to the waiting room with the same players
 * (the lobby message). The state is G64_SESSION_WAITING again, and the next game starts only at
 * g64_session_begin, also when every place is taken. A player who left during the game frees the place. Returns 1
 * when the session went back, 0 when it wasn't the host of a running game. */
int g64_session_lobby(g64_session *g);
/* On the host while it waits: 1 holds the start of a full room until g64_session_begin or a 0 here. A game hosted
 * from the start screen holds it until the host presses START NOW. */
void g64_session_hold_start(g64_session *g, int on);
/* The game's number (the lobby message): 0 for the first game, one more after each lobby, round from 255 to 0. */
int g64_session_game(const g64_session *g);
/* On the host before the start: the level the game starts in (0 to 255; the start's level byte). In the waiting
 * room after a lobby the host may choose another level. */
void g64_session_set_start_level(g64_session *g, int level);
/* After the start: a bit for each player who was in at the start. A player whose bit isn't set joined later. */
unsigned g64_session_start_members(const g64_session *g);
/* Player p's colors at the start, or 0 for a player who wasn't in at the start. Every machine builds the first
 * game with these. */
void g64_session_start_colors(const g64_session *g, int p, uint32_t *glove, uint32_t *ball);
/* After the start: 1 when player p is in the game now. A joiner knows it from the host's list of players. */
int g64_session_present(const g64_session *g, int p);
/* On the host: a number that changes each time place p gets a new player. */
uint32_t g64_session_epoch(const g64_session *g, int p);
/* Before the start: a bit for each player in the waiting room, the host included. The host knows it; a joiner has
 * it from the host's room message, and 0 until the first one comes. After the start, 0. g64_session_name gives the
 * names of the room's players. */
unsigned g64_session_room(const g64_session *g);
/* Players who have joined so far, the host included (the host's count; a joiner knows only itself). */
int g64_session_joined(const g64_session *g);
/* 1 when place p holds one of the players g64_session_joined counts. A joiner knows only the host and itself. */
int g64_session_member(const g64_session *g, int p);
/* On the host after the start: 1 when player p stopped answering. The game goes on without them. */
int g64_session_gone(const g64_session *g, int p);
/* On a joiner: the milliseconds since a message that only the host could have made last came. 0 on the host. */
uint32_t g64_session_host_silent(const g64_session *g, uint32_t now);
/* Why the session failed, in words. */
const char *g64_session_error(const g64_session *g);

/* Sends one rollback message: a client sends to the host (to is ignored), the host to player to. */
void g64_session_send_game(g64_session *g, int to, const uint8_t *data, size_t len);

/* A hash of a ROM's bytes (FNV-1a), for the hello. */
uint32_t g64_rom_hash(const uint8_t *rom, size_t size);

#endif
