/* The online mode of the window program (weemitt's studio build at 64 bits): the session, the instances, the
 * rollback core and the game, put together. weemitt/src/port/platform.c calls these functions.
 *
 * One player hosts; the others join by room code or by address. The game starts when everyone is in, or when the host
 * starts it with the players who are in (netplay_start_now, netplay_set_start_alone). A game hosted from the start
 * screen waits for netplay_start_now (netplay_set_wait_start). Others then join the running
 * game while it has places. Player 0 is the host, and each joiner controls the glove the host gave it. Each level
 * that has players in it is its own game, an instance (instances.h): a machine runs the one its player is in, and the
 * host runs a copy of every one. */
#ifndef G64_NETPLAY_H
#define G64_NETPLAY_H

#include "pauseslots.h"
#include "packopts.h"
#include "podghost.h"
#include <stddef.h>
#include <stdint.h>

#include "../net/udp.h"
#include "vrview.h"
#include "prmenu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The lobby's relay, which carries the game for players who join by room code. */
#define NET_RELAY_DEFAULT "g64coopdx-lobby.fly.dev:27065"
/* The letters and digits of a room code (src/net/udp.h's NET_ROOM_CODE). */
#define NETPLAY_ROOM_CODE 6

typedef struct Engine Engine;

/* Connects before the game starts and waits (printing progress on standard output) until it starts; then gives the
 * level and the number of players. Returns 0, or -1 with a message in err. The ways to connect:
 *   relay set, room NULL: host through the relay at relay (HOST[:PORT]); it prints the room's code
 *   relay set, room set: join the room with that code through the relay
 *   relay NULL, join NULL: host directly on UDP port hostPort (the host forwards that port)
 *   relay NULL, join set: join the host at join (HOST[:PORT]) directly
 * A host confirms each frame deadline frames after its own clock (0: 5 frames, 250 ms). While it waits it calls the
 * hook of netplay_set_wait_hook, if there is one: when that returns nonzero, it stops and returns NETPLAY_GAVE_UP. */
#define NETPLAY_GAVE_UP (-2)
void netplay_set_wait_hook(int (*hook)(void));
int netplay_connect(const char *join, int hostPort, const char *relay, const char *room, int players, int deadline,
                    const uint8_t *rom, size_t romSize, int *level, int *outPlayers, char *err, size_t errSize);
/* The same, one step at a time, for a window that keeps drawing while it waits: netplay_start, then netplay_poll
 * each frame until it returns 1 (the game starts: netplay_level and netplay_players say how) or -1 (netplay_error
 * says why). netplay_cancel stops at any point. Returns of netplay_start: 0, or -1 with a message in err. */
int netplay_start(const char *join, int hostPort, const char *relay, const char *room, int players, int deadline,
                  const uint8_t *rom, size_t romSize, char *err, size_t errSize);
int netplay_poll(void);
/* Stops connecting, or leaves the game. The other players are told at once (session.h, "bye"). */
void netplay_cancel(void);
/* Ends an online game that netplay_begin started, and everything it made: the session, the games, the states, the pack's
   ROM in the engine, the sound. The program goes back to the start screen after it, and the next game starts as the
   first one did. The player's own choices stay. */
void netplay_end(void);
/* Back to the lobby (session.h, "lobby"). netplay_lobby_requested is 1 after the host chose Back to the lobby in the
 * pause menu, or on a joiner once the host's lobby message came. netplay_lobby then ends the game and everything it
 * made, as netplay_end does, but keeps the session: the players, their connections, the room, the chat and the pack.
 * The host tells everyone. The program goes back to the start screen's waiting page, and netplay_poll waits for the
 * next start there as before the first one; the next game starts from power-on as the first one did.
 * netplay_in_lobby is 1 while the session waits there. */
int netplay_lobby_requested(void);
/* 1 (the default) when this program has a start screen to go back to: the window gives 0 for a game that its options
 * started. With 0 the host's pause menu has no Back to the lobby, and a joiner leaves the session when the host's
 * lobby message comes. */
void netplay_set_lobby_allowed(int on);
void netplay_lobby(void);
int netplay_in_lobby(void);
/* The host's choices while the session waits, before the first start and back in the lobby. netplay_lobby_host is 1
 * then (not for a game alone or the level editor). netplay_lobby_update gives the session the host's flags (BALL
 * CONTROLS, BALLS, WORLDS), the start level and the pack's name: the joiners see them on JOINING, and the start takes
 * them. netplay_lobby_custom sets the custom options for the next start (NULL: the defaults), and
 * netplay_lobby_custom_values reads them. netplay_lobby_set_pack changes the session's pack (NULL or "": none) with
 * the players in: each one who lacks it gets the offer. A pack that fails a check, or stays on this machine, is
 * refused with the reason in err, and the session keeps its pack. Away from the lobby it is
 * netplay_set_pack. netplay_lobby_lacking counts the players in the room who don't have the pack yet.
 * netplay_lobby_setup gives a joiner the host's choices from the room's list (session.h, "room"); 0 before one came.
 * Its custom values are G64C_COUNT options of g64customdef.h, then zeros. */
int netplay_lobby_host(void);
/* While the session waits: 1 holds the start of a full room (g64_session_hold_start). With netplay_set_wait_start(1)
 * the hold stays whatever on is. */
void netplay_lobby_hold(int on);
/* 1: a session that this program hosts from now on doesn't start when its room fills. It waits for
 * netplay_start_now. The start screen gives 1 for HOST GAME. The default is 0: a full room starts at once. */
void netplay_set_wait_start(int on);
void netplay_lobby_update(void);
void netplay_lobby_custom(const short *values);
int netplay_lobby_custom_values(short *out);
int netplay_lobby_set_pack(const char *dir, char *err, size_t errSize);
int netplay_lobby_lacking(void);
#define NETPLAY_SETUP_CUSTOM 32
typedef struct {
    int level, normalBall, anyBall, anyWorld;
    short custom[NETPLAY_SETUP_CUSTOM];
    char pack[40];
} netplay_setup;
int netplay_lobby_setup(netplay_setup *out);
/* While connecting: a line for the player, the room's code once the relay has given one ("" before), and how many
 * players are in (on the host). */
const char *netplay_wait_status(void);
/* The ping of open game i of the list (netplay_room): the host's round trip through the relay and this machine's,
 * in ms, or 0 before the relay has measured the host. */
int netplay_room_ping(int i);
const char *netplay_room_code(void);
int netplay_joined(void);
int netplay_is_host(void);
const char *netplay_error(void);
int netplay_level(void);
int netplay_players(void);
/* 1 once the game has started: netplay_poll has returned 1, also inside netplay_connect. netplay_cancel sets it back
 * to 0. */
int netplay_active(void);
/* The reason after a failure without the program's name, for the picture and the menu. */
const char *netplay_failure(void);
/* The host's option: the game's normal ball controls (1) or the easy ones (0, the default). Call it before
 * netplay_start. Every machine plays with the host's choice: netplay_normal_ball gives it after the start. */
void netplay_set_normal_ball(int on);
int netplay_normal_ball(void);
/* The host's option: a glove may take any free ball (1), or only its own (0, the default). A ball that is lost
 * kills its real owner either way. Call it before netplay_start; netplay_any_ball gives it after the start. */
void netplay_set_any_ball(int on);
/* SETTINGS' CHRISTMAS: with on not 0, every game this program hosts from now on has the custom option CHRISTMAS
 * (weemitt's g64xmas.c), whatever its other custom options are. A joiner's game has the host's. */
void netplay_set_christmas(int on);
/* The custom options (weemitt's g64customdef.h: G64C_COUNT values, each clamped) for the next start from this
 * machine only: netplay_start as the host, or netplay_start_single. NULL takes them back. Any other start, and every
 * start after that one, has the defaults. */
void netplay_set_custom(const short *values);
/* The custom options during a game. netplay_custom_shows: the game has them (an online game or Singleplayer's tools,
 * not the level editor). netplay_custom_may_change: this machine hosts it. netplay_custom_value: option i's value,
 * the host's latest choice on the host and the game's value on a joiner. netplay_set_custom_value: the host's change
 * of option i (clamped); every level has it a few frames later, and the next start after Back to the lobby too. */
int netplay_custom_shows(void);
int netplay_custom_may_change(void);
int netplay_custom_has(int i);
int netplay_custom_value(int i);
void netplay_set_custom_value(int i, int value);
/* The level pack for the session: a folder with a custom level that takes the place of one of the game's levels
 * (pack.h). Every player of a session must have the same pack. Call it
 * before netplay_start. An empty dir means no pack. Returns 0, or -1 with a message in err. */
int netplay_set_pack(const char *dir, char *err, size_t errSize);
/* The values of the pack's options (packopts.h) for the next game that this machine hosts: values[n] for each bit n
   of set. The host sets them at the game's start. */
void netplay_set_pack_options(const int values[16], unsigned set);
/* The add-ons: up to 3 packs of scripts alone that play with the level pack, in this order, each script with its
 * own state (docs/scripts.md, "Several scripts at once"). The session's list of packs is the level pack, then the
 * add-ons; without a level pack the first add-on takes its place. A host sends joiners the packs they lack. An empty
 * list means none. Call it before netplay_start, after netplay_set_pack. Returns 0, or -1 with a message in err
 * (a pack that doesn't load, one with a level, or packs that can't play together: g64_pack_list_conflict). */
int netplay_set_addons(const char *const *dirs, int n, char *err, size_t errSize);
int netplay_addon_count(void);
const char *netplay_addon_name(int i);
/* The next netplay_start_single plays without the add-ons. LEVEL SELECT and CHEATS always do. */
void netplay_set_no_addons(void);
/* The values of add-on i's options for the next game that this machine hosts, as netplay_set_pack_options. */
void netplay_set_addon_options(int i, const int values[16], unsigned set);
/* The values that the next game takes for the options of the pack (addon -1) or of add-on addon: the last ones set, by
   the functions above or during a game by netplay_set_option. Returns 0 when there is no such add-on. */
int netplay_next_options(int addon, int values[16]);
/* The scripts that the session's games run, one for each of its packs, and the name of the pack of script number script
   (0 and on). */
int netplay_scripts(void);
const char *netplay_script_name(int script);
/* During a game that this machine hosts: the options that a script declares (16, each with set), or NULL, and an
   option's value now. netplay_set_option changes one: every level has it a few frames later. netplay_has_options is 1
   when any script has options. */
const g64_pack_option *netplay_options(int script);
int netplay_has_options(void);
int netplay_option(int script, int n);
void netplay_set_option(int script, int n, int value);
const char *netplay_pack_name(void);
/* The folder of the player's own pack (netplay_set_pack), or "" without one. */
const char *netplay_pack_dir(void);
/* A joiner who lacks the host's pack can download it from the host (session.h). The host sends a pack only when its
 * level file passes the check (levcheck.h) and is not a level of the ROM, and its models.bin, if it has one, passes
 * the bank check and the rules that need the host's ROM (bankcheck.h). The joiner checks the same on its own ROM.
 * netplay_set_pack_cache names the folder that keeps downloaded packs (in DIR/packs). netplay_set_pack_policy says
 * what a joiner does with the host's offer: ask the player (ask 1), take it (yes 1), or end the session with a
 * message (both 0, the default). Call both before netplay_start.
 * While netplay_pack_asking is 1 during netplay_poll, the offer waits. These functions describe it: netplay_offer_name,
 * netplay_offer_size (bytes, all of the pack), netplay_offer_script (1 for a pack with a script) and
 * netplay_offer_models (the bytes of its models.bin, 0 for none). netplay_pack_kept is 1 when this machine has kept
 * that pack from an earlier download. netplay_pack_answer gives the player's answer. A downloaded pack is used only
 * when it reads as a pack, passes the check, and has the id the host named. */
void netplay_set_pack_cache(const char *dir);
/* The folder of the packs that came with the program. A joiner whose program has the host's pack there doesn't download
 * it. The player is asked all the same. */
void netplay_set_pack_folder(const char *dir);
void netplay_set_pack_policy(int ask, int yes);
int netplay_pack_asking(void);
int netplay_pack_kept(void);
/* One more for each offer that the player is asked about. */
unsigned netplay_pack_serial(void);
const char *netplay_offer_name(void);
/* The number of packs in the host's offer: netplay_offer_name gives their names, a comma between two, and the
 * other functions count the packs that this machine lacks. */
int netplay_offer_count(void);
size_t netplay_offer_size(void);
int netplay_offer_script(void);
size_t netplay_offer_models(void);
void netplay_pack_answer(int yes);
int netplay_pack_level(void);
/* The loaded pack's start= level (a pack of a script alone), or -1 for none. */
int netplay_pack_start(void);
/* 1 when the chosen pack is a Non-stop pack (nonstop=). */
int netplay_pack_nonstop(void);
/* 1 when the loaded pack's level is made from one of the ROM's own levels, as a Forge save of a level of the game
 * is. Such a pack holds game data: it plays on this machine and is never sent to another player. */
int netplay_pack_local(const unsigned char *rom, unsigned long romSize);
/* MODS's CHECK: the checks a host runs on its pack before it offers it, on the pack in dir, with the player's ROM:
 * the files and the bank check of models.bin, the script's text, the level file's structure, its object ids against
 * the level's banks, the retail banks' sprites, and the rules of models.bin that need the ROM. The chosen pack
 * doesn't change. Returns 0 with "OK" in what, or -1 with the failed check's short name in what (FILES, SCRIPT, LEVEL
 * FILE, OBJECTS, SPRITES, MODELS or ROM) and the reason in err. */
int netplay_check_pack(const char *dir, const unsigned char *rom, unsigned long romSize, char *what, size_t whatSize,
                       char *err, size_t errSize);
/* 1 when the pack in dir holds game data (a copy of a level of the ROM, or a level made from one), 0 when it doesn't,
 * -1 when it doesn't load. */
int netplay_pack_game_data(const char *dir, const unsigned char *rom, unsigned long romSize);
/* The host's choice that players may go to different worlds. Without it the session is in one world at a time: a
 * portal from the hub to another world is shut while players are in a world, and opens when everyone is in the
 * hub. Call it before netplay_start; netplay_any_world gives it after the start. */
void netplay_set_any_world(int on);
int netplay_any_world(void);
int netplay_host_any_world(void);
int netplay_any_ball(void);
int netplay_host_any_ball(void);
/* This player's glove and ball colors: G64_COLOR_SET (session.h) plus 0xRRGGBB, or 0 for the color of their player
 * number. Call it before netplay_start. After the start, netplay_apply_colors gives every player's colors to the game
 * (netplay_begin calls it after power-on). */
void netplay_set_colors(uint32_t glove, uint32_t ball);
void netplay_apply_colors(void);
/* The local player's input delay in frames (0 to 8; the default is 1): an input is for the frame that many frames
 * later and reaches the others sooner, so they predict less. Call it before netplay_begin. */
void netplay_set_input_delay(int frames);
/* The player's own sound volumes, in percent: the master volume, the songs and the effects (Settings). Call it each
 * window frame; only changes reach the sound player. */
void netplay_set_volumes(int master, int music, int effects);
/* Solo's sound, as an online game's: the reader follows solo's game as player 0. netplay_solo_sound_begin goes after
 * solo's power-on and before the game's first frame; from there the game records its sound. netplay_solo_sound_frame
 * goes once per window frame, with the player's volumes. netplay_end stops it. */
void netplay_solo_sound_begin(void);
void netplay_solo_sound_frame(int master, int music, int effects);
/* The studio's timeline uses solo's sound. netplay_studio_sound_pause goes once per window frame instead of
 * netplay_solo_sound_frame while the timeline is paused: every effect stops, and the song plays on. A step or a seek
 * while paused plays nothing. netplay_studio_sound_resume goes before the game's update of each window frame while
 * the timeline isn't paused: after a pause, the frame on show then counts as played, and the frames after it sound
 * from the first one on. */
void netplay_studio_sound_pause(void);
void netplay_studio_sound_resume(void);
int netplay_input_delay(void);
/* The host's own choice of ball controls before it hosts (netplay_set_normal_ball). */
int netplay_host_normal_ball(void);
/* After power-on (port_game_boot) with the engine attached: saves that state, from which every level is built, and
 * builds the first level. */
int netplay_begin(Engine *e, char *err, size_t errSize);
/* One game frame (20 a second in a level): sends the local controller, runs the host's instances and the local
 * game, and gives the display-list tasks of the local game's newest frame (weemitt's PortFrameTask), drawn from the
 * local player's view. Returns their count: 0 while the player moves to another level, -1 when the session failed.
 * The tasks point into the game's memory, and the game keeps that view's state until the next call, which puts the
 * game back first. The window can draw the tasks again until then. */
int netplay_frame(uint16_t buttons, int8_t stickX, int8_t stickY, void *tasks, int max);
/* Each player's own pause menu. It stops the game only in Singleplayer's one-player sessions (netplay_start_single):
 * there the game runs no frame while the menu is open. Start opens it in netplay_frame; netplay_pause_toggle
 * opens or closes it. The window draws it from these. netplay_pause_pick does what item i does without the menu (the
 * window's Esc menu offers the same choices to the mouse). netplay_quit_requested is 1 after the player chose to
 * leave the online game. */
void netplay_pause_toggle(void);
void netplay_pause_pick(int item);
void netplay_pause_close(void);
int netplay_pause_open(void);
/* 1 while this player's pause pane shows: open, or fading out. */
int netplay_pause_shown(void);
/* The mouse in the pause menu. x and y are a point of the game's 320 by 240 picture. NETPLAY_MOUSE_MOVE chooses the
 * row under the point, NETPLAY_MOUSE_PICK chooses it and picks it as A does, NETPLAY_MOUSE_BACK goes back as B does,
 * and NETPLAY_MOUSE_UP and NETPLAY_MOUSE_DOWN move the choice as the d-pad does. Returns 1 while the menu is open. */
enum { NETPLAY_MOUSE_MOVE, NETPLAY_MOUSE_PICK, NETPLAY_MOUSE_BACK, NETPLAY_MOUSE_UP, NETPLAY_MOUSE_DOWN };
int netplay_pause_mouse(float x, float y, int button);
/* 1 when this player's glove held the ball in the frame drawn last (the mouse's clicks, weemitt's mouselook.h). */
int netplay_holds_ball(void);
/* This player's camera zoom step in the frame drawn last, and the three steps from the nearest to the farthest.
   Returns 1 when C-down steps the zoom now (the mouse's wheel, weemitt's mouselook.h). */
int netplay_camera_zoom(int *step, int order[3]);
/* The pane of the pause menu as a style other than the game's own draws it (src/client/pausestyle.h): its title,
 * its rows (at most NETPLAY_PANE_ROWS of a list of total, from row first), a value for each row in a list with
 * values, the chosen row, the gray rows, the rows whose value left and right change now (arrows: the chosen one's
 * value has a mark on each side), and more (1: rows hidden above, 2: below). list says which list it is.
 * blink is 1 while the chosen row is dim, and ticks counts game frames. The Deluxe style has a line at the bottom
 * (ticker). netplay_pause_pane returns 1 and the step of the fade (pausestyle.h's ramp: 1 to 13 in, 101 to 112 out)
 * while such a pane shows; 0 while none does, and always for the Glover style, which the game draws. */
#define NETPLAY_PANE_ROWS 7
#define NETPLAY_PANE_TEXT 41
enum { NETPLAY_PANE_MAIN, NETPLAY_PANE_EXIT, NETPLAY_PANE_CHECKPOINT, NETPLAY_PANE_LEVELS, NETPLAY_PANE_SETTINGS,
       NETPLAY_PANE_ASK, NETPLAY_PANE_DELUXE_HUB, NETPLAY_PANE_DELUXE };
typedef struct {
    char title[NETPLAY_PANE_TEXT];
    int hasTitle;
    char labels[NETPLAY_PANE_ROWS][NETPLAY_PANE_TEXT];
    char values[NETPLAY_PANE_ROWS][NETPLAY_PANE_TEXT];
    int count, selected, hasValues;
    unsigned gray, arrows;
    int more, first, total, list, style, blink;
    unsigned ticks;
    char ticker[NETPLAY_PANE_TEXT];
    g64_slots slots; /* the Deluxe style's slot machine (pauseslots.h) */
} netplay_pane;
int netplay_pause_pane(netplay_pane *out, int *ramp);
/* The pause menu's style (G64_PAUSE_ in pausestyle.h), from settings.ini's pause_style. It changes only the draw. */
void netplay_set_pause_style(int style);
int netplay_pause_style(void);
/* The pause menu's Checkpoint: how many gates this player may go back to, and which of them is their checkpoint
 * now (-1: none); a gate's name ("Checkpoint 2"; an index out of the list names the level's start); and the choice,
 * which goes in this player's input (it is no cheat). The Esc menu's Online game menu lists them too. */
int netplay_checkpoints(int *current);
const char *netplay_checkpoint_name(int i);
void netplay_checkpoint_go(int i);
int netplay_pause_checkpoint_item(void);
int netplay_pause_selection(void);
/* The pause menu's rows for the Esc menu's Online game menu: how many, each one's label, and each one's row
 * (G64_PAUSE_ in pausemenu.h). They are every row that acts: not Continue, Menu, Exit or the Deluxe hub. */
int netplay_pause_items(void);
const char *netplay_pause_item(int i);
int netplay_pause_item_id(int i);
/* 1 when row i can't be picked now: it shows gray. */
int netplay_pause_item_gray(int i);
/* 1 when row i asks before it acts (g64_pause_asks). */
int netplay_pause_item_asks(int i);
/* The pause menu's Level select: the row's number in the menu (-1 on the canvas, which has none), whether this player
 * may use it now (the host, or everyone while the host lets everyone use cheats), and the request that sends this
 * player to a level (0 to NETPLAY_HOST_LEVELS - 1). The host makes the move a session event, as the Cheats window's
 * Go (netplay_cheat_send). netplay_pause_pick on the row opens the level list in the pause menu. */
int netplay_pause_levels_item(void);
int netplay_level_select_allowed(void);
void netplay_level_select(int level);
int netplay_quit_requested(void);
/* The pause menu's Back to the lobby: its row's number in the menu (-1 when the menu has none: on a joiner, in the
 * level editor, in singleplayer and in a game alone). */
int netplay_pause_lobby_item(void);
/* The pause menu's Settings: its row's number in the menu. */
int netplay_pause_settings_item(void);
/* The question of a row that asks before it acts (netplay_pause_item_asks), by the row's id. */
const char *netplay_row_question(int row);
/* 1 while the level editor's level has edits that no save has. */
int netplay_unsaved(void);
/* The question before leaving, the same for the host and the joiners. */
const char *netplay_leave_question(void);
/* The free camera of this machine (freecam.h): on or off, and the mouse's up and down the other way round. */
void netplay_set_free_camera(int on, int invertY);
/* Mouse motion for the free camera. Returns 1 when the free camera stood in for the game's in the last view and took
 * it: the mouse then presses no C button. */
int netplay_free_camera_motion(int dx, int dy, int sensitivity);
/* VR (vrview.h, docs/vr.md). On, this machine's view is the headset's: first person, built where the head looks.
   head is the head's pose for the next game frames, eyes the headset's eyes. Call it before netplay_frame. Off (0)
   turns it off; head and eyes may then be NULL. */
void netplay_set_vr(int on, const g64_vr_pose *head, const g64_vr_eye eyes[2]);
/* The head orientation the latest view was built with (the identity where the game's camera stayed), and the game's
   own field of view in degrees. Returns 1 while VR is on. */
int netplay_vr_built(g64_vr_quat *build, float *gameFov);
/* VR: how the latest view's wrapping backdrop scrolls (weemitt's G64VRSky): pixels of the game's screen for each
   radian, and its width in pixels. Both 0 when it has none. */
void netplay_vr_sky(float *perRad, float *period);
/* VR: turns this machine's first-person heading by radians, positive to the left (the right stick's turn,
   vrinput.h). Only the view and the stick's direction change; the game never sees the heading. */
void netplay_vr_turn(float radians);
/* The game frame the next netplay_frame runs (for tests that feed input by frame), or 0 without a game. */
unsigned netplay_game_frame(void);
/* 1 once after this machine's own camera cut to another shot (Glod's watched race): the drawn frames don't blend
   that game frame from the one before. */
int netplay_view_cut(void);

/* For tests: the file name of a picture of the window that G64_TEST_SHOTS asks for now, once, or NULL. */
const char *netplay_test_shot(void);
/* 1 while a test's picture waits; the blend its frame is drawn at (-1 for the latest game frame as it is). */
int netplay_test_shot_waiting(void);
/* Non-stop's portraits' flyovers (flyover.h): draws the pictures that the latest netplay_frame asked for into the
   renderer's insets. Call it after a netplay_frame that built lists, before the frame is drawn, with the GL context
   current. */
void netplay_flyovers(void);
/* An Archipelago run's wayroom portraits (docs/archipelago.md, "The portraits' flyovers"): solo, with the entrances
   moved. Call it once for each drawn frame, after the game's updates and before the frame is drawn, with the GL
   context current. beforeTitle is the state from before the start screen; allowed is 0 where the flyovers don't
   play (VR). The engine's state is the same after. netplay_end frees what it made. */
void netplay_solo_flyovers(Engine *e, const void *beforeTitle, int allowed);
float netplay_test_shot_t(void);
/* The tip that the local player reads, as of the last netplay_frame: the number of lines on its page (0 when the
 * player reads none), each line, and 1 when another page follows. The game holds the reader and takes their A. */
int netplay_tip_lines(void);
/* 1 when the mouse plays plain (weemitt's src/port/mouselook.c): while a tip is read, and during a basketball match. */
int netplay_mouse_plain(void);
const char *netplay_tip_line(int i);
int netplay_tip_more(void);
/* The host's choice, before netplay_start: put the room on the relay's list (1), with a title of up to 32
 * characters, for players of the same build to find; or keep it to the room code (0, the default). The room stays
 * on the list while it has a free place, also after the game starts. */
void netplay_set_public(int on, const char *title);
int netplay_public(void);
const char *netplay_public_title(void);
/* The relay's list of rooms, for the start screen. Call netplay_rooms_refresh every frame while the list shows: it
 * asks the relay at most once a second. netplay_rooms_count is -1 until the relay has answered. netplay_rooms_close
 * ends it. */
void netplay_rooms_refresh(const char *relay);
int netplay_rooms_count(void);
const net_room *netplay_room(int i);
void netplay_rooms_close(void);
/* 1 when the relay's list hasn't answered for a few seconds: no network, or no relay. */
int netplay_rooms_offline(void);
/* This player's name, up to 16 printable characters. Call netplay_set_name before netplay_start. */
void netplay_set_name(const char *name);
const char *netplay_name(void);
/* 1 once netplay_set_name was called (the --name option, or the start screen). */
int netplay_name_chosen(void);
/* The players of the session (netplay_players gives how many): this machine's number, each one's name ("" when not known: before the start
 * only the host knows the names), and on the host 1 for a player who is gone. netplay_kick removes player p (the
 * host only). */
int netplay_me(void);
const char *netplay_player_name(int p);
/* Player p's name as the program shows it: the name they typed, or "Player N" with their number (N from 1). */
const char *netplay_display_name(int p);
/* The other players of the last online game, by the names they had at its end (netplay_end): how many, and each one's
   name. Empty before the first game. */
int netplay_last_count(void);
const char *netplay_last_name(int i);
/* While a game waits for its players: the names of those who are in, the host first. A host knows every name; a
   joiner has them from the host's room message (session.h), and only its own until the first one comes. Returns how
   many it put in names. */
int netplay_wait_roster(const char **names, int max);
/* When the first name of netplay_wait_roster is the host's: the game's places. Otherwise 0. */
int netplay_wait_roster_host(void);
/* 1 when player p is in the game now. Places of the game that nobody has taken, and players who left, are not. */
int netplay_player_present(int p);
/* The host starts the game now, with the players who are in; others join the running game while it has places.
 * netplay_set_start_alone(1) does it as soon as the host's room is ready. */
void netplay_start_now(void);
void netplay_set_start_alone(int on);
/* The level editor (docs/playing-online.md, "Level editor"): a game on this machine with no network port and no
 * input delay, started at once with this player alone, with edit mode on (the host's flag G64_FLAG_EDIT). canvas 1
 * plays the canvas (canvas.h) and ignores level. With packDir, the game plays that pack in its level, and the
 * player's own pack comes back after the game. relay is where netplay_invite opens a room later. Then netplay_poll
 * as after netplay_start. Returns 0, or -1 with a message in err. */
int netplay_start_editor(int level, int canvas, const char *packDir, const char *relay, const unsigned char *rom,
                         size_t romSize, char *err, size_t errSize);
/* Singleplayer's tools: a game on this machine alone, as the level editor's (no network port, no input delay, nobody
 * else), without edit mode. A death takes no life and an exit has no end screen, as online.
 *   NETPLAY_SINGLE_LEVELS  LEVEL SELECT: save file slot's progress, at level. The Cheats window may be used.
 *   NETPLAY_SINGLE_CHEATS  CHEATS: the same, and the Cheats window opens at the start.
 *   NETPLAY_SINGLE_PACK    LOAD PACK and a pack's PLAY: the pack in packDir, at its level. A pack of a script alone starts at level
 *                          when it is 0 or more, or else at its start= level, or else at the LEVEL bar's. slot is not
 *                          used, and no save file is read or written.
 * practice 1 gives the game the practice tools: the start screen passes it for the games started from PRACTICE.
 * In the first two the session starts with the file's progress, and its progress goes back into the file after each
 * exit and at the game's end (soloslots.h). An empty file plays as a new game, and nothing goes back into it. Then netplay_poll as after netplay_start. Returns 0, or -1 with a message
 * in err. */
enum { NETPLAY_SINGLE_LEVELS = 1, NETPLAY_SINGLE_CHEATS, NETPLAY_SINGLE_PACK };

/* Glod's tournament (packs-extra/glod). A pod's result: kind 1 a player's, 2 a bot's; its racer, its place, whether it
   finished and its time in frames, the engines' wear it took, its explosions, its garibs and the hidden garib bag (weemitt's G64PodRecord). */
typedef struct {
    int kind, player, racer, place, finished, clock, hurt, blasts, garibs, bag;
} netplay_pod_record;
/* With on, the next session ends a while after its race does. It clears the results. */
void netplay_set_pod_end(int on);
/* With on, the next session is a race of the tournament: its track, options and rules stay as they are, and the pause
   menu and the Esc menu show no way to change them. */
void netplay_set_pod_cup(int on);
/* 1 when the player changed an option, a cheat, the scale or the level since the last session started. */
int netplay_pod_changed(void);
/* The last race's results, up to max pods, and the level it ran in; returns the count, 0 for a race left before its
   end. */
int netplay_pod_results(netplay_pod_record *out, int max, int *level);
/* A time trial's ghost: show (NULL for none) is drawn at the race's clock, and with record the run is kept. The
   caller keeps show until the session ends. */
void netplay_pod_ghost(const g64_podghost *show, int record);
/* The recorded run once its player has finished, its track left for the caller to fill; else NULL. */
const g64_podghost *netplay_pod_ghost_run(void);
/* Glod online (podpick.h): this machine's pick, from its Glod save: racer 0 to 23 (-1 for none) and each part's
   grade (1 to 6) and condition (0 to 100). It goes to the host once in each online game of the pack Glod. */
void netplay_set_pod_pick(int racer, const int grade[7], const int cond[7]);
int netplay_start_single(int mode, int practice, int slot, int level, const char *packDir, const unsigned char *rom,
                         size_t romSize, char *err, size_t errSize);
/* The mode of the game that runs or starts now, or 0. */
int netplay_single(void);
/* The Debug menu's Bots: the computer plays every player of the pack games that netplay_start_single starts from now
 * on, count of them (1 to 16; 0 for none, the default). Such a game runs on this machine alone. netplay_bots gives a
 * bit for each bot of the running game. netplay_leave ends the game for this player, as the pause menu's Leave
 * does. */
void netplay_set_bots(int count);
int netplay_bots(void);
void netplay_leave(void);
/* Practice (docs/console-faithful.md, milestone 8): the tools of Singleplayer's one-player sessions. netplay_practice
 * is 1 while they work: in a game started from PRACTICE. Plain solo never has them, and neither has a pack's PLAY
 * or CUSTOM's PLAY.
 *   save, load    practice's savestates in the chosen slot (0 to NETPLAY_PRACTICE_SLOTS - 1): each a session event
 *                 at a frame, as a cheat is (cheats.h). A slot loads only in the level it was saved in; can_load says
 *                 so. slot_level is a slot's level, or -1 while it is empty.
 *   reset         the level starts again, in a new instance.
 *   paused, step  frame advance: no game frame runs but the steps asked for.
 *   slow          slow motion: one game frame of every slow (1 to 4).
 *   hud           the HUD's values (netplay_practice_read) for the window to draw. */
#define NETPLAY_PRACTICE_SLOTS 10
int netplay_practice(void);
void netplay_practice_save(void);
void netplay_practice_load(void);
int netplay_practice_can_load(void);
int netplay_practice_slot(void);
void netplay_practice_set_slot(int slot);
int netplay_practice_slot_level(int slot);
void netplay_practice_reset(void);
int netplay_practice_paused(void);
void netplay_practice_set_paused(int on);
void netplay_practice_step(void);
int netplay_practice_slow(void);
void netplay_practice_set_slow(int slow);
int netplay_practice_hud(void);
void netplay_practice_set_hud(int on);
/* The HUD's values as of the frame drawn last: the glove's place and speed, the ball's place, the in-game timer
 * (game frames, 20 a second), the frames the level has run, and the controller that frame gave the game. Returns 0
 * when there are none. */
typedef struct {
    float pos[3], vel[3], ball[3];
    int levelFrames, framesRun;
    unsigned buttons;
    int stickX, stickY;
    int have;
    /* Milestone 10: the late frames since the try started (the lag counter), the random seed and the calls since the
       level started, the random number rule (weemitt's g64practice.h), the level's best time or -1, the last level
       end (its level or -1, its time, whether it was a new best and whether its try was modified), and whether this
       try is modified. */
    int lag;
    unsigned rngSeed, rngCalls;
    int rngMode;
    int best;
    int lastLevel, last, lastBest, lastModified;
    int modified;
} netplay_practice_info;
int netplay_practice_read(netplay_practice_info *out);
/* Practice's second pass (docs/console-faithful.md, milestone 10).
 *   window        the window's end of a window frame: dropped is the game frames it let go after a stall. The lag
 *                 counter counts the late ones (practice.h).
 *   rng           a random number action (weemitt's g64practice.h, G64_RNG_DO_NORMAL to G64_RNG_DO_STEP), as a
 *                 session event at a frame. rng_mode is the rule the game has now.
 *   ghost         the best run's glove, for the frame drawn last: its place, and 1 while it shows. ghost_on is the
 *                 switch, on at first.
 *   inspect       the game's state for the Inspect window, read while the window asks for it (inspect_off stops). */
void netplay_practice_window(int dropped);
void netplay_practice_rng(int action);
int netplay_practice_rng_mode(void);
int netplay_practice_ghost(float pos[3]);
int netplay_practice_ghost_on(void);
void netplay_practice_set_ghost(int on);
struct G64Inspect;
/* Practice's trainers (weemitt/src/game/g64practice.h): on or off for this machine, and what the view's game has.
   netplay_practice_trainers returns 0 while they are off. */
int netplay_practice_trainer_rows(void);
/* The trainers' log's newest lines (milestone 13), as many as practice's Trainer log setting shows, oldest first.
   Returns the count; 0 while the trainers are off. */
int netplay_practice_trainer_log(const char **lines, int *colors, int max);
/* The trainers' log's place (practice's HUD layout): 0 at the default place, under the trainers' panels. */
int netplay_practice_trainer_log_place(int *x, int *y);
int netplay_practice_trainers_on(void);
void netplay_practice_set_trainers(int on);
struct G64TrainerView;
int netplay_practice_trainers(struct G64TrainerView *out);
int netplay_practice_inspect(struct G64Inspect *out);
void netplay_practice_inspect_off(void);
/* The pause menu's Practice: its row's number in the menu, or -1 outside the one-player sessions. */
int netplay_pause_practice_item(void);
/* The practice menu (milestone 11, src/client/prtools.h). netplay_practice_draw fills d with what the window draws
 * over the game's picture once a window frame, in pixels of a 320 by 240 screen. netplay_practice_pad2 gives the
 * buttons of controller 2 for the bindings. netplay_practice_take_save_file is 1 once after Settings' Save file. */
int netplay_practice_draw(pr_draw *d);
/* Practice's collision view: hands the renderer its faces, and copies its lines (weemitt's PortDebugLine) to lines,
   at most max. Returns the count of lines; depth is set to 1 when they are drawn on surfaces. */
int netplay_practice_overlay(void *lines, int max, int *depth);
int netplay_practice_menu_open(void);
void netplay_practice_pad2(unsigned short buttons);
/* The window's taps of this frame that a console would miss: buttons pressed and let go since the last frame. Show
   missed taps counts them (milestone 13). */
void netplay_practice_taps(unsigned short missed);
/* Controller 2's stick, in the N64's range: practice's free camera (milestone 12). */
void netplay_practice_pad2_stick(int x, int y);
int netplay_practice_take_save_file(void);
/* 0 when nobody may use cheats in this game. Every game offers them: Single Player's modes too. */
int netplay_cheats_offered(void);
/* Solo's six save files, as Singleplayer's LEVEL SELECT lists them: whether each has a game, its name, and its
 * number of levels done (0 to 30). File 2 is CHOSIS, always. */
#define NETPLAY_SAVE_FILES 6
typedef struct {
    int used;
    char name[8];
    int levels;
} netplay_save_file;
int netplay_save_files(netplay_save_file out[NETPLAY_SAVE_FILES]);
/* Practice's save editor, in a practice session only. netplay_save_bits gives file slot's level and all-garib bits
 * (G64_SLOT_ALL_LEVELS: five a world, three levels, the boss and the bonus level), and 1 when the editor may write
 * the file (it has a game and isn't CHOSIS). netplay_save_put writes them into solo's save file: 1 when it did. */
int netplay_save_bits(int slot, unsigned *levels, unsigned *garibs);
int netplay_save_put(int slot, unsigned levels, unsigned garibs);
/* After the start: 1 in the level editor's game (edit mode may be used), and 1 on its canvas. */
int netplay_editor(void);
int netplay_canvas(void);
/* The level editor's invite: opens the game to friends through a room on the relay. netplay_can_invite says whether
 * it may (the host, alone so far, with a relay, and a pack that may travel). netplay_inviting: 0 not asked, 1 waiting
 * for the relay, 2 open (netplay_room_code has the code), -1 failed. */
int netplay_can_invite(void);
void netplay_invite(void);
int netplay_inviting(void);
int netplay_player_gone(int p);
void netplay_kick(int p);
/* Chat. netplay_chat_send sends a line (up to 80 characters) to every other player. The latest lines, oldest first,
 * each with its sender's name, and the milliseconds since it came. Notices (a player left) are lines too. */
void netplay_chat_send(const char *text);
/* The line of text that a level pack's script shows to this player now, or an empty text (docs/scripts.md). */
const char *netplay_script_line(void);
int netplay_chat_count(void);
const char *netplay_chat_line(int i);
unsigned netplay_chat_age(int i);
/* This program's build id: the commit it was built from, or "dev". Only players with the same build can play
 * together. */
const char *netplay_build(void);
/* A line for the window's title: the player number, the level, the frames ahead of the confirmed ones, desyncs. */
const char *netplay_status(void);
/* 1 when the session has failed (the player was removed, or the host is gone); netplay_status says why. The
 * picture then stays on the last frame, with the reason in it. */
int netplay_failed(void);
/* 1 on a joiner in a game when the host has sent nothing for 1.5 seconds: the picture may stand still. */
int netplay_host_silent(void);
/* The level player p is in (0 to 47), for the list of players, or -1 when it isn't known. */
int netplay_player_level(int p);
/* A level's name, as g64pack levels lists it ("" for another number). */
const char *netplay_level_name(int level);
/* Cheats (cheats.h). The host may use them. Others may when the host lets everyone. netplay_cheats gives what the
 * window shows, from the local game's newest frame: 1 for the host, 1 when this player may use cheats, 1 when the
 * host lets everyone, the cheats of the game's list that are on for this player (a bit for each), and the ones held
 * for the whole session. A spell is each player's own: player_on has each player's. netplay_cheat_name gives a cheat's name in the game's list (0 to NETPLAY_CHEATS - 1).
 * Each of the other functions asks the host. target is a player, or -1 for everyone. netplay_cheat_send takes a
 * level from 0 to 41, or -1 for the hub. */
#define NETPLAY_CHEATS 26
typedef struct {
    int host, allowed, open;
    unsigned on, held;
    /* The players in this player's game (a bit for each), the cheats that are on for each of them, and the cheats
     * that can go on for each of them now: the game refuses some in some levels, and a spell waits for the level's
     * opening. */
    unsigned here, player_on[16], player_usable[16];
} netplay_cheat_view;
const netplay_cheat_view *netplay_cheats(void);
const char *netplay_cheat_name(int num);
void netplay_cheat_set(int num, int on, int target);
void netplay_cheat_send(int target, int level);
void netplay_cheat_health(int target);
void netplay_cheat_checkpoint(int target);
void netplay_cheat_open(int on);
/* The player's choice: draw each other player's name over their glove (1, the default) or not. It changes only the
 * picture. */
void netplay_set_name_tags(int on);
/* The basketball scorebug's style on this machine: 0 Off, 1 Corner, 2 Bar, 3 Arcade, 4 Retro (weemitt's
   g64hoopshud.h). */
void netplay_set_scorebug(int style);
int netplay_scorebug(void);
int netplay_name_tags(void);
/* Where to draw player p's name over the picture, as of the last netplay_frame: 1 and the place over their glove,
 * in the game's world, when p is another player in this player's level. Only the picture uses it. */
int netplay_tag(int p, float *x, float *y, float *z);
/* The text a level pack's script shows over player p's ball (game.ball_text), as of the last netplay_frame: 1, the
 * text and the ball's place in the game's world, while there is one. It counts this player too. Only the picture
 * uses it. netplay_ball_texts gives 1 while any player has one. */
int netplay_ball_text(int p, float *x, float *y, float *z, char *text, int size);
int netplay_ball_texts(void);
/* Non-stop online: the white flash over a move between instances, its alpha (0 to 255). */
int netplay_flash(void);
/* The level the host starts one game in, before netplay_start (a pack's test, --try-pack). -1 takes it back: the
 * game then starts in the host's level. */
void netplay_set_start_level(int level);
/* The host's choice of the level the game starts in (HOST GAME's LEVEL bar, --start-level): one of the playable
 * levels, 0 to NETPLAY_HOST_LEVELS - 1. The default is 0, the hub's first stage. Every player starts there, and a
 * player who joins later comes into it. Call it before netplay_start. */
#define NETPLAY_HOST_LEVELS 42
void netplay_set_host_level(int level);
int netplay_host_level(void);

/* ---- The Forge's edit mode (forge.h, editcam.h, docs/playing-online.md, "Forge").
 *
 * netplay_forge_toggle switches this player between playing and editing. The window gives the edit mode's controls
 * with netplay_forge_input, as often as it likes: pressed buttons and the mouse's motion add up until the next
 * netplay_frame uses them. The panel reads netplay_forge_panel and acts through the netplay_forge_set functions. */
enum {
    NETPLAY_FORGE_PICK = 1 << 0,    /* pick the aimed object, or drop the picked one when none is aimed at */
    NETPLAY_FORGE_DROP = 1 << 1,
    NETPLAY_FORGE_SNAP = 1 << 2,    /* the picked object's next snap */
    NETPLAY_FORGE_RESET = 1 << 3,   /* the picked object's turn back to none */
    NETPLAY_FORGE_UNDO = 1 << 4,
    NETPLAY_FORGE_REDO = 1 << 5,
    NETPLAY_FORGE_SPEED = 1 << 6,   /* the next speed step */
    NETPLAY_FORGE_SLOWER = 1 << 7,
    NETPLAY_FORGE_LEFT = 1 << 8,    /* turn the picked object left, right: a step for each press with a snap */
    NETPLAY_FORGE_RIGHT = 1 << 9,
    NETPLAY_FORGE_PALETTE = 1 << 10, /* open or close the palette */
    NETPLAY_FORGE_ADD = 1 << 11,     /* add the palette's chosen thing: beside the picked object, or ahead */
    NETPLAY_FORGE_COPY = 1 << 12,    /* add a copy of the picked object beside it */
    NETPLAY_FORGE_DELETE = 1 << 13,  /* delete the picked object */
    NETPLAY_FORGE_LOCK = 1 << 14,    /* lock the picked object, or unlock it */
    NETPLAY_FORGE_SAVE = 1 << 15,    /* save the level as a pack */
    NETPLAY_FORGE_NEXT = 1 << 16,    /* the palette's next choice, and the one before */
    NETPLAY_FORGE_PREV = 1 << 17,
    NETPLAY_FORGE_KIND_NEXT = 1 << 18, /* the palette's next kind, and the one before */
    NETPLAY_FORGE_KIND_PREV = 1 << 19,
    NETPLAY_FORGE_CLOSE = 1 << 20,     /* close the palette */
    NETPLAY_FORGE_HOME = 1 << 21       /* the camera back behind the glove's place, with nothing picked */
};
typedef struct {
    float moveX, moveY;   /* the left stick or the keys: right and ahead, -1 to 1 */
    float lookX, lookY;   /* the right stick: right and up, -1 to 1 */
    float rise;           /* the fly camera up (1) or down (-1) */
    float lift;           /* the picked object up (1) or down (-1) */
    float zoom;           /* the orbit farther (1) or nearer (-1); the wheel adds whole steps */
    int mouseX, mouseY;   /* the mouse's motion while it turns the camera */
    unsigned pressed;     /* NETPLAY_FORGE_ buttons that went down */
    unsigned held;        /* NETPLAY_FORGE_LEFT and NETPLAY_FORGE_RIGHT while they are down */
    int aimMouse;         /* the pick aims at aimX, aimY (the mouse) and not at the picture's middle */
    float aimX, aimY;     /* as fractions of the window */
    float aspect;         /* the window's width over its height */
    int dragX, dragY;     /* the mouse's motion while the left button is held, in thousandths of the window's height */
    int sensitivity, invertY;
    float saveHold;       /* how far the pad's hold for Save has come, 0 to 1 */
} netplay_forge_controls;
/* A mark over each object that can be picked, near enough to the edit camera. */
#define NETPLAY_FORGE_MARKS 192
typedef struct {
    float at[3];
    float radius;
    unsigned char kind, locked;
    unsigned char padlock; /* a player locked it */
} netplay_forge_mark;
/* One thing the palette offers. */
#define NETPLAY_FORGE_CHOICES 512
typedef struct {
    char name[24];
    unsigned char fits; /* the game would add it now */
    unsigned char size; /* a platform's size class, 0 to 3 */
    unsigned char level; /* one of the level's own platforms uses the model */
} netplay_forge_choice;
/* The button that a refusal belongs to. */
enum { NETPLAY_FORGE_NO_BUTTON, NETPLAY_FORGE_AT_ADD, NETPLAY_FORGE_AT_COPY, NETPLAY_FORGE_AT_DELETE, NETPLAY_FORGE_AT_LOCK };
typedef struct {
    int active;         /* this player edits */
    int waiting;        /* this player wants to edit, and the game doesn't let them yet */
    int picked;         /* an object is picked */
    int locked;         /* it can't be moved */
    int turnable;
    int kind;           /* 0 platform, 1 enemy, 2 garib, 3 pick-up */
    char name[24];
    float pos[3];       /* its anchor, as the edits set it */
    float yaw;          /* in degrees, 0 to 360 */
    int snap;           /* in degrees; 0 is off */
    float speed;        /* the speed step's factor */
    int undo, redo;     /* steps that can be undone, and done again */
    int refused;        /* 1 for two seconds after an undo or redo that the host refused */
    int busy;           /* an edit waits for the host */
    int aimMouse;       /* the pick aims at the mouse, not at the picture's middle */
    int haveAim, havePicked; /* the rings: the aimed object's place and size, and the picked one's */
    float aim[3], aimRadius, pickedAt[3], pickedRadius;
    float pickedFront[3]; /* a point ahead of the picked object, in the way it faces, when it can turn */
    int haveFront;
    int haveRefused;     /* for two seconds after a refused undo or redo: the object's place and size */
    float refusedAt[3], refusedRadius;
    int missedPick;      /* for half a second after a pick that found nothing: where in the window, as fractions */
    float missX, missY;
    float right[3];      /* the edit camera's right, for the size of a ring in the picture */
    int padlock;         /* a player locked the picked object: nobody changes it until it is unlocked */
    int deletable;       /* the picked object can be deleted */
    int copyable;        /* a copy of it can be added now */
    int editRefused;     /* for two seconds after an add, a copy, a delete or a lock that wasn't carried out: its
                            button (NETPLAY_FORGE_AT_ADD and the others), else 0 */
    int palette;         /* the palette is open */
    int paletteKind;     /* the kind it shows: 0 platform, 1 enemy, 2 garib, 3 pick-up */
    int paletteChoice;   /* the chosen row */
    int paletteCount;
    const netplay_forge_choice *choices;
    int saved;           /* for two seconds after a save: 1 the pack was written, -1 it wasn't */
    char saveName[33];   /* the pack's name for the next save */
    int unsaved;         /* the level has edits since it began or since the last save */
    float saveHold;      /* how far the pad's hold for Save has come, 0 to 1 */
    int marks;
    netplay_forge_mark mark[NETPLAY_FORGE_MARKS];
} netplay_forge_view;
void netplay_forge_toggle(void);
int netplay_forge_active(void);
/* 1 while this player wants to edit and the game doesn't let them yet (the level's opening, a death). */
int netplay_forge_waiting(void);
void netplay_forge_input(const netplay_forge_controls *in);
const netplay_forge_view *netplay_forge_panel(void);
/* From the panel: the picked object to a place, to a turn in degrees, its snap in degrees. */
void netplay_forge_set_place(float x, float y, float z);
void netplay_forge_set_yaw(float degrees);
void netplay_forge_set_snap(int degrees);
/* A press of NETPLAY_FORGE_ buttons from the panel. */
void netplay_forge_press(unsigned buttons);
/* From the panel: the palette's kind and row, and the name of the pack that a save writes (1 to 32 printable ASCII
   characters; another name is not taken). */
void netplay_forge_palette_choose(int kind, int row);
/* The Forge's back sides: the panel's choice (on at first, kept while the program runs), and whether the frame drawn
   last is an edit view with it on. Only the picture changes: faces that the game culls from behind show see-through
   (weemitt's gfx_set_back_faces). Play mode never has them. */
void netplay_forge_set_back_sides(int on);
int netplay_forge_back_sides(void);
int netplay_forge_back_faces(void);
/* 1 while the view drawn last is of a mirrored Glod track: the picture is drawn flipped (gfx_set_mirror). */
int netplay_pod_mirror(void);
void netplay_forge_set_save_name(const char *name);

#ifdef __cplusplus
}
#endif

#endif
