/* The messages that move players between instances (instances.h gives their layouts). Pure functions: no game, no
 * network. The fuzz target (tests/fuzz/instances_fuzz.c) feeds them random bytes. */
#ifndef G64_IMSG_H
#define G64_IMSG_H

#include <stddef.h>
#include <stdint.h>

#include "../rollback/rollback.h"

/* The levels and worlds a move may name (weemitt's enum Level and enum World). */
#define G64_NUM_LEVELS 48
#define G64_NUM_WORLDS 7

#define G64_IMSG_RB 0x01
#define G64_IMSG_MOVE 0x02
#define G64_IMSG_LOG 0x03
#define G64_IMSG_LOGACK 0x04
#define G64_IMSG_READY 0x05

/* The session's values for scripts: G64_SCRIPT_KEYS whole numbers of 32 bits (docs/scripts.md). The scripts' own
   are the first G64_SCRIPT_OWN_KEYS. The next G64_SCRIPT_OPTIONS are the pack's options that the host sets
   (packopts.h): option n is key G64_SCRIPT_OWN_KEYS + n, as its value plus 1, and 0 while the host hasn't set it. The
   last 16, from G64_SCRIPT_PLAYER_KEYS, hold one value for each player that only the host sets: a script reads them
   and can't ask to add to them. */
#define G64_SCRIPT_OWN_KEYS 16
#define G64_SCRIPT_OPTIONS 16
#define G64_SCRIPT_PLAYER_KEYS (G64_SCRIPT_OWN_KEYS + G64_SCRIPT_OPTIONS)
/* Those 48 are the first script's. A session runs up to G64_SCRIPTS_MAX scripts, one for each of its packs, and
   each later script has G64_SCRIPT_PLAYER_KEYS more keys from G64_SCRIPT_BASE(i): its own values, then its pack's
   options. A script names its own keys and options as the first does (weemitt's g64lua.c). */
#define G64_SCRIPTS_MAX 4
#define G64_SCRIPT_FIRST_KEYS (G64_SCRIPT_PLAYER_KEYS + 16)
#define G64_SCRIPT_BASE(i) ((i) == 0 ? 0 : G64_SCRIPT_FIRST_KEYS + ((i) - 1) * G64_SCRIPT_PLAYER_KEYS)
#define G64_SCRIPT_KEYS (G64_SCRIPT_FIRST_KEYS + (G64_SCRIPTS_MAX - 1) * G64_SCRIPT_PLAYER_KEYS)
/* 1 when key k of the session's values is a script's own value, one that its script may ask to add to. */
#define G64_SCRIPT_KEY_OWN(k) \
    ((k) >= 0 && (k) < G64_SCRIPT_KEYS && \
     ((k) < G64_SCRIPT_FIRST_KEYS ? (k) < G64_SCRIPT_OWN_KEYS \
                                  : ((k) - G64_SCRIPT_FIRST_KEYS) % G64_SCRIPT_PLAYER_KEYS < G64_SCRIPT_OWN_KEYS))
/* With a pack's script, the host adds 1 to this value for each cheat it takes (g64_ihost_cheat): Checkpoint, Health,
   or a cheat of the list turned on. Level select (a send to a level) doesn't count. A script may read it, and a mode
   with a timer can mark a run with cheats. */
#define G64_SCRIPT_CHEATS_KEY 15
/* In Non-stop the host keeps the run's level wins in the session's values (g64_ihost_tick). A level's win goes to
   the player whose exit at its end the host takes first: a level's end (LEVEL_EXIT), a boss's end (WORLD_EXIT) or a
   bonus level's end (BONUS_DONE_EXIT), from a level of the worlds, 10 to 41. Each level counts once in a session.
   Values 2 to 5 hold a byte for each player: player p's wins are bits 8 * (p % 4) of value 2 + p / 4, at most 255.
   Value 6 holds the levels won, bit level - 10. A boss's end, each time, also sets value 7 to its world (1 to 6)
   and value 8 to the host's clock then, plus 1. */
#define G64_NONSTOP_WINS_KEY 2
#define G64_NONSTOP_WON_KEY 6
#define G64_NONSTOP_WORLD_KEY 7
#define G64_NONSTOP_WORLD_CLOCK_KEY 8
#define G64_NONSTOP_FIRST_LEVEL 10
#define G64_NONSTOP_LAST_LEVEL 41
/* Non-stop's option EACH PLAYER FINISHES: option 5 of the packs' script. At 1 an exit moves only its own player
   (bring_along), and each player has a finish of their own. The host keeps a bit for each player who has taken the
   end of every level the run needs in value 9 (G64_NONSTOP_MAY_FINISH_KEY): levels 1 to 3 and the boss of each world,
   and Space's three boss levels (G64_NONSTOP_NEEDED, bit level - 10). Only such a player's crystals fly at the
   fountain. Value G64_SCRIPT_PLAYER_KEYS + p holds the host's clock at player p's finish, plus 1. */
#define G64_NONSTOP_ALONE_OPTION 5
#define G64_NONSTOP_ALONE_KEY (G64_SCRIPT_OWN_KEYS + G64_NONSTOP_ALONE_OPTION)
#define G64_NONSTOP_MAY_FINISH_KEY 9
#define G64_NONSTOP_FINISH_KEY G64_SCRIPT_PLAYER_KEYS
#define G64_NONSTOP_NEEDED 0x7EF7BDEFu
/* Non-stop has no lives: the host counts each player's deaths from the run's start (value 0 set) in values 10 to 13,
   a byte for each player: player p's deaths are bits 8 * (p % 4) of value 10 + p / 4, at most 255. The game shows a
   player's count where it shows the lives. */
#define G64_NONSTOP_DEATHS_KEY 10
/* A move's bytes before the colors, and with them: two colors (u32) for each of 16 players, then the scripts'
   values (u32 each), then the session's cheats: the held ones (u32) and whether everyone may use them (u8). */
#define G64_MOVE_HEAD 23
#define G64_MOVE_VALUES (G64_MOVE_HEAD + 16 * 8)
#define G64_MOVE_CHEATS (G64_MOVE_VALUES + G64_SCRIPT_KEYS * 4)
/* Then the session's scale for the map scaler: x, y and z in hundredths (u16 each, scale.h). */
#define G64_MOVE_SCALE (G64_MOVE_CHEATS + 5)
/* Then the host's clock at the instance's start (u32): the session's frame, for the Non-stop mode's timer. */
#define G64_MOVE_CLOCK (G64_MOVE_SCALE + 6)
/* Then practice's random number rule at the instance's start: its mode (u8, 0 to 2) and its seed (u32). */
#define G64_MOVE_RNG (G64_MOVE_CLOCK + 4)
/* Then the host's custom options at the instance's start: G64_MOVE_CUSTOMS values (s16 each, weemitt's
   g64customdef.h). A reader clamps each to its option's range; the slots after the last option are 0. */
#define G64_MOVE_CUSTOM (G64_MOVE_RNG + 5)
#define G64_MOVE_CUSTOMS 32
#define G64_MOVE_SIZE (G64_MOVE_CUSTOM + 2 * G64_MOVE_CUSTOMS)
#define G64_READY_SIZE 2
#define G64_LOG_HEAD 9
#define G64_LOGACK_SIZE 10
/* The most frames a log may hold: 4 hours at 20 frames a second. A longer instance can't take a new player. */
#define G64_MAX_LOG (20 * 3600 * 4)
/* The most instances at once: one per player. */
#define G64_MAX_INSTANCES 16

/* The session's progress (weemitt's G64Save). */
typedef struct {
    uint32_t levels;
    uint32_t all_garibs;
    uint8_t hub_target;
    uint8_t hub_level;
    uint8_t worlds_done;
} g64_progress;

/* A move, as the host sends it and a player reads it. */
typedef struct {
    uint8_t instance;
    uint8_t level, world, players;
    uint16_t members; /* the instance's players at its start */
    uint32_t join;    /* the frame the player joins at: they run the log's frames before it */
    g64_progress progress;
    /* The world the session is in at the instance's start, or 0 (G64_EVENT_WORLD). */
    uint8_t session_world;
    /* Every player's glove and ball color at the instance's start (session.h, G64_COLOR_SET). */
    uint32_t colors[16][2];
    /* The session's values for scripts at the instance's start (G64_EVENT_SCRIPT). */
    uint32_t values[G64_SCRIPT_KEYS];
    /* The session's cheat state at the instance's start (cheats.h, G64_CHEAT_STATE). */
    uint32_t cheats;
    uint8_t cheats_open;
    /* The session's scale at the instance's start (scale.h): each axis G64_SCALE_LO to G64_SCALE_HI. */
    uint16_t scale[3];
    /* The host's clock at the instance's start. Any 32 bits. */
    uint32_t clock;
    /* Practice's random number rule at the instance's start (weemitt's g64practice.h): a mode, 0 to 2, and a seed. */
    uint8_t rng_mode;
    uint32_t rng_seed;
    /* The host's custom options at the instance's start, each within its option's range. */
    short custom[G64_MOVE_CUSTOMS];
} g64_move;

/* The world a level belongs to (weemitt's enum World): 0, the hub's, for the levels 0 to 9 and for the scenes from
   42 on; 1 to 6 for the levels of Atlantis to Space. An instance that starts in a level has this world, as the
   instance that a door of the world leads to has. */
int g64_level_world(int level);
/* The session's progress at its start, for a game that starts in level: none, or for a later stage of the hub
   (levels 1 to 7) a hub that has come that far. Every machine works it out the same. */
void g64_start_progress(int level, g64_progress *out);

/* The parsers (also the fuzz targets' way in). Each returns 0, or -1 for a malformed message. */
int g64_parse_move(const uint8_t *d, size_t len, g64_move *out);
size_t g64_write_move(uint8_t *d, const g64_move *m);
/* A log chunk: frames first .. first + count - 1 of an instance with players players. frames points into d. events
 * holds each frame's session event (len 0: none). */
typedef struct {
    uint8_t instance, players, count;
    uint32_t first;
    const uint8_t *frames;
    rb_event events[255];
} g64_log_chunk;
int g64_parse_log(const uint8_t *d, size_t len, g64_log_chunk *out);
/* One frame of a chunk, as confirmed inputs. */
void g64_log_frame(const g64_log_chunk *c, int i, rb_input *out);
int g64_parse_logack(const uint8_t *d, size_t len, uint8_t *instance, uint32_t *join, uint32_t *have);

/* The session events an instance's confirmed frames carry (rb_event): type (u8), then its fields.
 *   progress  0x01, levels (u32), all garibs (u32), hub target (u8), hub level (u8), worlds done (u8): the session's
 *             progress, which the game joins with its own (weemitt's G64ApplyProgress) */
#define G64_EVENT_PROGRESS 0x01
#define G64_EVENT_PROGRESS_SIZE 12
/* The hub counts a progress may hold: HUB1 .. HUB8 are levels 0 .. 7. */
#define G64_MAX_HUB 7
/*   colors    0x02, player (u8), glove color (u32), ball color (u32): the colors of a player who joined the session
 *             after the instance started, or joined it again (weemitt's g64PlayerColor) */
#define G64_EVENT_COLORS 0x02
#define G64_EVENT_COLORS_SIZE 10
/*   world     0x03, world (u8): the world the session is in (weemitt's enum World), or 0 while every player is in
 *             the hub (weemitt's G64SetSessionWorld) */
#define G64_EVENT_WORLD 0x03
#define G64_EVENT_WORLD_SIZE 2
/*   script    0x04, key (u8, below G64_SCRIPT_KEYS), value (u32): one of the session's values for scripts, as it is
 *             now (weemitt's G64LuaSetSession) */
#define G64_EVENT_SCRIPT 0x04
#define G64_EVENT_SCRIPT_SIZE 6
size_t g64_write_script_event(uint8_t *d, int key, uint32_t value);
int g64_parse_script_event(const uint8_t *d, size_t len, int *key, uint32_t *value);
size_t g64_write_world_event(uint8_t *d, int world);
int g64_parse_world_event(const uint8_t *d, size_t len, int *world);
size_t g64_write_colors_event(uint8_t *d, int player, uint32_t glove, uint32_t ball);
int g64_parse_colors_event(const uint8_t *d, size_t len, int *player, uint32_t *glove, uint32_t *ball);
/* 1 for a color a player may have: 0, or the chosen bit and 24 bits of color, with a model's number below G64_MODELS
   in bits 25 to 28 (session.h). */
int g64_valid_color(uint32_t c);
/*   custom    0x09, then 1 to G64_EVENT_CUSTOM_MAX changes: option (u8, below weemitt's G64C_COUNT), value (s16).
 *             The host's change of its custom options during the game (weemitt's G64CustomChange). A reader clamps
 *             each value to its option's range. */
#define G64_EVENT_CUSTOM 0x09
#define G64_EVENT_CUSTOM_MAX 5
size_t g64_write_custom_event(uint8_t *d, const int *options, const int *values, int count);
/* Returns the count of changes (1 to G64_EVENT_CUSTOM_MAX), or -1 for a malformed event. */
int g64_parse_custom_event(const uint8_t *d, size_t len, int *options, int *values);
size_t g64_write_progress_event(uint8_t *d, const g64_progress *p);
int g64_parse_progress_event(const uint8_t *d, size_t len, g64_progress *out);

#endif
