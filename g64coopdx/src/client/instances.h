/* Instances: one game per level that has players in it (docs/discovery/netcode.md, "Instances").
 *
 * The host runs a reference copy of every instance on confirmed inputs, keeps each instance's log of confirmed
 * inputs, and moves players between instances. A player who takes an exit leaves their instance (the game records
 * where the exit leads, g64players.c). The host then puts them in the instance of that level, or starts a new one, and
 * sends them a move. Every machine builds every instance the same way: from the state saved right after power-on, the
 * start record (the level, its world, the members at the start and the session's progress), and the instance's log
 * up to the frame the player joins at. Only inputs and these records cross the network; no game data does.
 *
 * The host part (g64_ihost) and the player part (g64_iclient) talk only through send functions. A test can run a
 * host and several players in one process. The host's own player is a g64_iclient too.
 *
 * Messages (the payload of a session game message), all numbers little-endian:
 *   rb      0x01, instance (u8), one rollback message (src/rollback/rollback.h)       both ways
 *   move    0x02, instance (u8), level (u8), world (u8), players (u8), start members (u16), join frame (u32),
 *           progress: levels (u32), all garibs (u32), hub target (u8), hub level (u8), worlds done (u8), the
 *           world the session is in at the instance's start (u8); then every player's colors at the instance's
 *           start: 16 times glove (u32), ball (u32)
 *                                                                                      host to player
 *   log     0x03, instance (u8), players (u8), first frame (u32), count (u8), unused (u8), count frames: present
 *           (u16, a bit per player), players inputs (buttons u16, x s8, y s8); then the frames' session events
 *           (rb_events_write)                                                          host to player
 *   logack  0x04, instance (u8), join frame (u32), frames received (u32)              player to host
 *   ready   0x05, unused (u8): a player who's in the session and in no instance asks for one. The host puts
 *           them in the instance of the session's first level and answers with a move.   player to host
 *   forge   0x06 and forgeack 0x07: the Forge's edits and the host's answers (forge.h)
 *   cheat   0x08 and cheatack 0x09: a player's cheat request and the host's acknowledgment (cheats.h)
 *   scale   0x0A and scaleack 0x0B: the map scaler's request and the host's answer (scale.h). A move also
 *           carries the session's scale (imsg.h, G64_MOVE_SCALE).
 * Every message is checked before use: lengths, counts, players, instance numbers, frames.
 *
 * Progress made in one instance reaches the others as a session event (imsg.h, G64_EVENT_PROGRESS) on a confirmed
 * frame: the host sends the session's whole progress to every instance whose progress is older, after the frame's
 * exits. The instance's log keeps each frame's event, so a player who joins later runs it at the same frame. */
#ifndef G64_INSTANCES_H
#define G64_INSTANCES_H

#include <stddef.h>
#include <stdint.h>

#include "../rollback/engine_game.h"
#include "../rollback/rollback.h"

#include "imsg.h"
#include "forge.h"
#include "cheats.h"
#include "podpick.h"

/* Sends one message: the host to player to; a player to the host (to is 0). */
typedef void (*g64_isend_fn)(void *user, int to, const uint8_t *data, size_t len);

typedef struct g64_ihost g64_ihost;
typedef struct g64_iclient g64_iclient;

/* The host for players players. boot is the state right after power-on (engine_save); it must stay valid. Every
 * player starts in one instance of level, in world 0, with a new save. */
g64_ihost *g64_ihost_new(Engine *e, const void *boot, int players, int level, uint32_t deadline, g64_isend_fn send,
                         void *user);
/* The host's "any ball" rule for every game that is built from now on: a glove may take any free ball (1), or only
 * its own (0, the default). Every machine of a session must set the same before its first game is built. */
void g64_instances_any_ball(int on);
/* The host's "one world at a time" rule for every game that is built from now on: a portal from the hub to another
 * world is shut while players are in a world (1), or players may go to different worlds (0, the default here).
 * Every machine of a session must set the same before its first game is built. The host tells every instance which
 * world the session is in, as an event on a confirmed frame. */
void g64_instances_one_world(int on);
/* The host's custom options at the session's start (weemitt's g64customdef.h: G64C_COUNT values), or NULL for the
 * defaults. Each value is clamped to its option's range. Every machine of a session must set the same before its
 * first game is built. The first games take them; the host's ihost starts with them (g64_ihost_set_custom changes
 * them later), and a later instance takes the options of its start from the move. */
void g64_instances_custom(const short *values);
/* A session of Singleplayer's tools (1) for every game that is built from now on: the game's counter of lives shows
 * the lives, which no death takes, in place of the player's deaths. Off by default. */
void g64_instances_single(int on);
/* The players that the computer plays in every game that is built from now on, a bit each (weemitt's g64bots.c). 0
 * by default. It never crosses the network: such a session runs on one machine. */
void g64_instances_bots(unsigned players);
/* The level editor's canvas for every game that is built from now on (canvas.h): level 38 plays another level's
 * song, chosen by seed, the session's (session.h). Its level file comes as a pack's (g64_instances_pack). Every
 * machine of a session must set the same before its first game is built. */
void g64_instances_canvas(int on, uint32_t seed);
/* The session's progress at its start, for every session from now on: a save file's (Singleplayer's LEVEL SELECT
 * and CHEATS), or NULL for the progress that g64_start_progress works out from the first level. The host and the
 * player's own part both read it when they are made. It never crosses the network: such a session has one player.
 * Every machine of a session must set the same. */
void g64_instances_start_progress(const g64_progress *p);
/* The session's level pack for every game that is built from now on: its level file takes the place of level's,
 * and is size bytes at offset rom of the ROM buffer, after the ROM's own bytes (engine_set_rom). A size of 0 means
 * no pack. Every machine of a session must set the same before its first game is built. */
void g64_instances_pack(int level, unsigned rom, unsigned size);
/* A boss arena without its boss for every game that is built from now on (bossfree.h): its file takes the place of
 * level's, and is size bytes at offset rom of the ROM buffer. A level below 0 clears every arena. The pack's own level
 * wins over an arena. Every machine of a session must set the same before its first game is built. */
void g64_instances_boss_free(int level, unsigned rom, unsigned size);
/* The Non-stop mode for the sessions from now on: 0 (off), or a pack's nonstop= (pack.h). The super-wayroom itself is
   the pack's level in level 8 (g64_instances_pack). */
void g64_instances_nonstop(int mode);
/* The pack's script for every game that is built from now on: size bytes of Lua source at offset rom of the ROM
 * buffer. A size of 0 means no script. Each game runs it at its start, and its on_frame function once a frame
 * (weemitt/src/port/g64lua.c). */
void g64_instances_pack_script(unsigned rom, unsigned size);
/* The scripts of the session's packs, in their order: up to G64_SCRIPTS_MAX (imsg.h). A size of 0 is left out. Each
 * game runs them at its start, one after another, each with its own state, and their on_frame functions once a frame
 * in the same order. */
void g64_instances_pack_scripts(const unsigned *rom, const unsigned *size, int n);
/* The pack's own models for every game that is built from now on: its texture bank and its object bank, at offsets
 * texRom and objRom of the ROM buffer. Both sizes 0 means none. The banks must have passed the bank check
 * (bankcheck.h). The game loads them in the pack's level (weemitt's g64packbanks.c). */
void g64_instances_pack_models(unsigned texRom, unsigned texSize, unsigned objRom, unsigned objSize);
/* The retail banks the pack's models.bin names by number, after g64_instances_pack_models, which clears them: numTex
 * texture banks and numObj object banks, at most 4 of each. first is the header's flag: the retail texture banks are
 * searched before the level's own. Each machine loads them from its own ROM in the pack's level (weemitt's
 * g64packbanks.c). */
void g64_instances_pack_retail(int first, const unsigned char *tex, int numTex, const unsigned char *obj, int numObj);
/* The same for a session that players may join later: members has a bit for each player who is there at the start
 * (at least one), and colors has every player's colors (NULL: the game's own now). */
g64_ihost *g64_ihost_new_with(Engine *e, const void *boot, int players, unsigned members,
                              const uint32_t colors[16][2], int level, uint32_t deadline, g64_isend_fn send,
                              void *user);
/* The level editor's rule: players may use the Forge's edit mode (1), or not (0, the default). The host's
 * session flag G64_FLAG_EDIT sets it. Without it the host refuses every Forge message, the enter too: a joiner can't
 * turn edit mode on. */
void g64_ihost_set_edit(g64_ihost *h, int on);
int g64_ihost_edit(const g64_ihost *h);
/* Whether the host takes cheat requests (1, the default), or refuses them, its own player's too (0). The client
 * offers cheats in every game today; tests/rom/cheats.c still runs a host with 0. With 0, a player who may use cheats can still send themselves to a level (G64_CHEAT_SEND with the
 * sender as the target): the pause menu's Level select. */
void g64_ihost_set_cheats(g64_ihost *h, int on);
/* Practice (docs/console-faithful.md, milestone 8): the host takes its reset and savestates (cheats.h's
 * G64_CHEAT_RESTART, G64_CHEAT_SAVE_STATE and G64_CHEAT_LOAD_STATE), each for the sender alone (1); or refuses them
 * (0, the default). Singleplayer's one-player sessions have it on. */
void g64_ihost_set_practice(g64_ihost *h, int on);
/* Practice's best times (milestone 10): the number of level ends the host has seen in a practice session, and the
 * newest one's instance, level and in-game time (game frames, 20 a second). A level end is an exit that completes
 * the level, final on the host's reference game. A cheat's send isn't one. */
int g64_ihost_practice_finish(const g64_ihost *h, int *instance, int *level, int *frames);
/* Practice's random number rule for the session (weemitt's g64practice.h): its mode, and its seed in seed. A new
 * instance starts with it, and a load gets it again. */
int g64_ihost_practice_rng(const g64_ihost *h, unsigned *seed);
/* Sets the pack's option n (0 to 15) to value, from -G64_OPTION_VALUE_MAX to G64_OPTION_VALUE_MAX: the session's
 * value G64_SCRIPT_OWN_KEYS + n (imsg.h). It reaches every level as a session event at a frame, as a script's value
 * does, and a level that starts later starts with it. The script reads it with game.option (docs/scripts.md). */
#define G64_OPTION_VALUE_MAX 1000000
/* The host's custom options during the game (weemitt's g64customdef.h: G64C_COUNT values, each clamped; NULL: the
   defaults). Every instance changes them a few frames later, with session events at frames (event 0x09). An instance
   that starts later takes them at its start. */
void g64_ihost_set_custom(g64_ihost *h, const short *values);
void g64_ihost_custom(const g64_ihost *h, short *out);
void g64_ihost_set_option(g64_ihost *h, int n, int value);
/* The same for the option of the session's script number script (0 to G64_SCRIPTS_MAX - 1, in the packs' order):
 * the value G64_SCRIPT_BASE(script) + G64_SCRIPT_OWN_KEYS + n. */
void g64_ihost_set_script_option(g64_ihost *h, int script, int n, int value);
/* Non-stop: sets the levels player p has taken the end of (bit level - G64_NONSTOP_FIRST_LEVEL, imsg.h), as the
 * host's own count of their exits does. With every level the run needs, the player may finish (value
 * G64_NONSTOP_MAY_FINISH_KEY); without, they may not. For tests. */
void g64_ihost_nonstop_levels(g64_ihost *h, int p, uint32_t levels);
/* The session's progress as the host has it now: the start's, with every exit's progress joined in. */
const g64_progress *g64_ihost_progress(const g64_ihost *h);
/* Player p's colors from now on. Every running instance gets them as an event on a confirmed frame, and every new
 * instance starts with them. */
void g64_ihost_set_colors(g64_ihost *h, int p, uint32_t glove, uint32_t ball);
/* Puts player p, who is in no instance, into the instance of the session's first level. A player's ready message
 * does the same. Returns 0, or -1 when there's no room. */
int g64_ihost_add(g64_ihost *h, int p);
void g64_ihost_free(g64_ihost *h);
/* One host frame: ticks every instance, moves the players who took an exit, and sends what's due. */
void g64_ihost_tick(g64_ihost *h);
/* A message from player from. Returns 0, or -1 when it's malformed (it's then ignored). */
int g64_ihost_receive(g64_ihost *h, int from, const uint8_t *data, size_t len);
/* Player p left the session: they leave their instance. */
void g64_ihost_drop(g64_ihost *h, int p);
/* Cheats (cheats.h). g64_ihost_cheat carries out player from's request m, whose fields g64_parse_cheat has checked:
 * it changes the session's cheat state, or puts events for the games it concerns in line. Returns 0, -1 when the
 * player may not make it, or 1 when a game's line has no room for the player now: nothing has happened then, and the
 * request is to come again. A request that comes as a message goes through it too. g64_ihost_cheats gives the held
 * cheats and g64_ihost_cheats_open whether every player may use the cheats. */
int g64_ihost_cheat(g64_ihost *h, int from, const g64_cheat_msg *m);
unsigned g64_ihost_cheats(const g64_ihost *h);
int g64_ihost_cheats_open(const g64_ihost *h);
/* The map scaler (scale.h). g64_ihost_scale carries out player from's request for scale s (each axis clamped): it
 * sets the session's scale, and every instance with another scale restarts its level at it. Returns G64_SCALE_DONE,
 * G64_SCALE_SAME when the session has that scale already, or G64_SCALE_REFUSED when the player may not ask, in the
 * level editor and where the host has no cheats. g64_ihost_scale_get gives the session's scale. */
int g64_ihost_scale(g64_ihost *h, int from, const uint16_t s[3]);
void g64_ihost_scale_get(const g64_ihost *h, uint16_t out[3]);
/* For checks: fn is called with each confirmed frame's final state of the reference copy of every instance, with
 * the instance's number. The state is valid only during the call. */
typedef void (*g64_final_fn)(void *user, int instance, uint32_t frame, const void *state);
void g64_ihost_on_final(g64_ihost *h, g64_final_fn fn, void *user);
/* For logs: fn is called for each move, with the player, the exit type (weemitt's enum ExitType), the level they
 * left, the level and world they go to, the frame they join at, and the session's progress after the exit. */
typedef void (*g64_move_fn)(void *user, int player, int exit_type, int from_level, int level, int world,
                            uint32_t join, const g64_progress *progress);
void g64_ihost_on_move(g64_ihost *h, g64_move_fn fn, void *user);
/* For status lines and tests. */
int g64_ihost_instances(const g64_ihost *h);
int g64_ihost_level_of(const g64_ihost *h, int p);
/* The world the session is in (weemitt's enum World), or 0 while every player is in the hub. */
int g64_ihost_world(const g64_ihost *h);
uint32_t g64_ihost_hash_matches(const g64_ihost *h);
uint32_t g64_ihost_hash_mismatches(const g64_ihost *h);

/* Player me of players. Builds its first game from the same start as the host's first instance. window is the
 * client's savestate window; deadline is the host's (a player who has fallen behind the host's clock catches up). */
g64_iclient *g64_iclient_new(Engine *e, const void *boot, int players, int me, int level, int window,
                             uint32_t deadline, g64_isend_fn send, void *user);
/* The same with the start's members and colors (g64_ihost_new_with). A player who isn't a member has no game at
 * first: g64_iclient_step asks the host for one, and the host's move brings it. */
g64_iclient *g64_iclient_new_with(Engine *e, const void *boot, int players, unsigned members,
                                  const uint32_t colors[16][2], int me, int level, int window, uint32_t deadline,
                                  g64_isend_fn send, void *user);
void g64_iclient_free(g64_iclient *c);
/* A message from the host. Returns 0, or -1 when it's malformed (it's then ignored). */
int g64_iclient_receive(g64_iclient *c, const uint8_t *data, size_t len);
/* One frame with the local controller. Returns 1 when the local game ran a frame (its display lists are the
 * engine's latest), 0 when it waits (for the host, or while it moves to another instance). */
int g64_iclient_step(g64_iclient *c, rb_input local);
/* Input delay for this player's games, now and after every move (rb_client_set_input_delay). Returns 0, or -1. */
int g64_iclient_set_input_delay(g64_iclient *c, int frames);
/* For checks: fn is called with each final frame of the local game (confirmed and run on confirmed inputs). */
void g64_iclient_on_final(g64_iclient *c, g64_final_fn fn, void *user);
/* The Forge (forge.h): sends one forge message of the local player to the host, and gives the host's
 * acknowledgments to fn. g64_iclient_forge_send returns 0, or -1 while the player has no game, or for a message that
 * isn't one for the player's instance. */
typedef void (*g64_forge_ack_fn)(void *user, const g64_forge_ack *ack);
void g64_iclient_on_forge_ack(g64_iclient *c, g64_forge_ack_fn fn, void *user);
int g64_iclient_forge_send(g64_iclient *c, const uint8_t *data, size_t len);
/* Cheats (cheats.h): asks the host for one. op is a G64_CHEAT_ request op, target a player or -1 for everyone, and
 * a and b the op's values. The request is sent until the host acknowledges it. Returns 0, or -1 for a request that
 * isn't valid or when too many wait. */
int g64_iclient_cheat(g64_iclient *c, int op, int target, int a, int b);
/* Practice's poke (G64_CHEAT_POKE), with its address and value. g64_iclient_cheat refuses that op. A write takes the place
 * of the newest request when that one writes the same bytes and hasn't been sent. */
int g64_iclient_poke(g64_iclient *c, int target, int a, int b, uint32_t address, uint32_t value);
/* How many more requests the queue takes now. */
int g64_iclient_cheat_room(const g64_iclient *c);
/* 1 while a request waits for the host's acknowledgment. */
int g64_iclient_cheat_busy(const g64_iclient *c);
/* The request number i (0 the oldest) of those that wait for the host's acknowledgment. Returns 0, or -1 past the last. */
int g64_iclient_cheat_waiting(const g64_iclient *c, int i, g64_cheat_msg *out);
/* The host's cheat notes (cheats.h, cheatnote), oldest first: each one once. Returns 0, or -1 when none waits. */
int g64_iclient_take_note(g64_iclient *c, g64_cheat_note *out);
/* The map scaler (scale.h): asks the host for scale s (each axis clamped). A newer request replaces one that waits.
 * The request is sent until the host answers. g64_iclient_scale_result gives the host's answer once (G64_SCALE_DONE,
 * _SAME or _REFUSED), or -1 while there's none. */
int g64_iclient_scale(g64_iclient *c, const uint16_t s[3]);
int g64_iclient_scale_result(g64_iclient *c);
/* Glod (podpick.h): sends the host this player's pick, until the host answers. A newer pick replaces one that waits.
 * g64_iclient_podpick_result gives the host's last answer (G64_PODPICK_TAKEN or G64_PODPICK_STOCK), or -1 before
 * one. */
int g64_iclient_podpick(g64_iclient *c, const g64_podpick *pick);
int g64_iclient_podpick_result(const g64_iclient *c);
/* The local player's instance number. */
int g64_iclient_instance(const g64_iclient *c);
/* 1 while the player moves to another instance (the game is being built). */
int g64_iclient_moving(const g64_iclient *c);
/* The local game (for drawing the local player's view), or NULL while moving. */
rb_engine_game *g64_iclient_game(g64_iclient *c);
int g64_iclient_level(const g64_iclient *c);
uint32_t g64_iclient_frame(const g64_iclient *c);
uint32_t g64_iclient_confirmed(const g64_iclient *c);
uint32_t g64_iclient_desyncs(const g64_iclient *c);
uint64_t g64_iclient_rollback_frames(const g64_iclient *c);

#endif
