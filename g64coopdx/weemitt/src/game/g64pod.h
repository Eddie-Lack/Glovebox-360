/* g64coopdx: Glod, a pod racing game mode (g64pod.c; the pack Glod in packs-extra/glod of the repository around this
   copy of weemitt). Each player drives a pod: a cockpit pulled by two engines on cables. The physics is in
   g64podphys.h. The design is docs/podrace/plan.md. */
#ifndef G64POD_H
#define G64POD_H

#define G64_POD_MAX 16

/* The race's phases, as a script reads them (game.pod_phase). */
enum {
    G64_POD_OFF,
    G64_POD_WAIT,  /* the gloves are being parked */
    G64_POD_GRID,  /* the countdown */
    G64_POD_RACE,
    G64_POD_DONE,
    G64_POD_PICK   /* the racer select, before the countdown */
};

/* The script's call. on 0 stops the race: the gloves come back where their pods are. laps is 1 to 9. */
void G64SetPod(s32 on, s32 laps);
/* The racer select before the next grid: seconds 0 for none (up to 60), and the racers open to pick as bits (0 for
   the roster's open racers; g64podroster.h). */
/* The tournament's parts: a stat may rise this much over the racer's own, to at most G64_POD_STAT_MAX. */
#define G64_POD_BONUS_MAX 60
#define G64_POD_STAT_MAX 200

/* Fixes player's racer (0 to 23, -1 for none) with each stat's bonus from its parts. The select skips that player. */
void G64SetPodRacer(s32 player, s32 racer, const s32 *bonus);

/* The racer at which player's select starts: racer 0 to 23 sets it, -1 only reads. Gives the racer of the player's last
   select, or -1. */
s32 G64PodLastPick(s32 player, s32 racer);

/* A pod's result (G64PodResult): a player's (kind 1) or a bot's (2), its racer and place, its finish time in frames (0
   if it didn't finish), the engines' wear it took, its explosions, its garibs (Garib Dash) and 1 when it took the
   track's hidden garib bag. */
typedef struct {
    s32 kind, player, racer, place, finished, clock, hurt, blasts, garibs, bag;
} G64PodRecord;

/* The race's mode (game.pod_mode), taken at the next grid. */
enum {
    G64_POD_RACE_MODE,  /* the race */
    G64_POD_GARIB_DASH, /* garibs along the line: the most garibs wins, the place breaks a tie */
    G64_POD_BALL_RUN,   /* each pod tows a ball; a pod that drops it waits, and comes back with it */
    G64_POD_LAST_GLOVE, /* the last pods at each lap's end are out; the last pod left wins */
    G64_POD_WATCH,      /* a race of 16 bots: the players have no pods, and watch */
    G64_POD_MODES
};
void G64SetPodMode(s32 mode);
/* A player's pick from the session (src/client/podpick.h): racer 0 to 23, or -1 for none, and each part's grade (1 to
   6) and condition (0 to 100). It holds from the next grid or select until another comes. A racer the script set
   (G64SetPodRacer) comes first. */
void G64SetPodNetPick(s32 player, s32 racer, const s32 *grade, const s32 *cond);
/* The highest grade a pick's part counts at, 1 to 6 (game.pod_parts): 1 makes every pick's parts stock. */
void G64SetPodParts(s32 cap);
/* The players' cheats (game.pod_cheats), as bits. */
#define G64_POD_CHEAT_INVINCIBLE 1 /* engines that take no wear and never burn */
#define G64_POD_CHEAT_BOOST 2      /* boost without heat */
#define G64_POD_CHEAT_AUTOPILOT 4  /* the pod drives itself */
#define G64_POD_CHEAT_HEADS 8      /* big pilots */
#define G64_POD_CHEAT_LINE 16      /* the racing line drawn ahead */
#define G64_POD_CHEATS_ALL 31
void G64SetPodCheats(u32 bits);
/* 1 mirrors the track (game.pod_mirror): each player's stick x and rolls turn over, and the view is drawn flipped. */
void G64SetPodMirror(s32 on);
/* 1 while a mirrored race runs in this level: the view draws flipped (gfx_set_mirror). */
s32 G64PodMirror(void);
/* 1 hides a garib bag off the line in the next race (game.pod_bag): the tournament's secret. */
void G64SetPodBag(s32 on);
/* A pod's pose for a ghost (src/client/podghost.h): x, y, z, fx, fz, pitch, roll, each engine's x, y, z. */
#define G64_POD_POSE 13
/* Player's pod's pose: 1, or 0 without a pod or while it waits to come back. */
s32 G64PodPose(s32 player, f32 *pose);
/* The race's clock in frames: 0 in the countdown, -1 before it or without a race. */
s32 G64PodRaceClock(void);
/* The ghost to draw in the view being drawn: its pose and racer, or NULL for none. In a view draw only. */
void G64PodGhostView(const f32 *pose, s32 racer);
/* Garib Dash's garibs on the line, at most. */
#define G64_POD_GARIBS 48

/* The next race (game.pod_auto, game.pod_over, game.pod_next). With seconds over 0, the results board counts them
   down from the race's end, and G64PodNextDue is 1 once they have passed. G64PodRequestNext is the script's request
   for the session's next level, which the host reads with G64PodNextRequest (-1 for none). */
void G64SetPodAuto(s32 seconds);
s32 G64PodNextDue(void);
void G64PodRequestNext(s32 level);
s32 G64PodNextRequest(void);

/* A watched race, for this machine's camera director (src/client/podwatch.h, which has the same structures). */
typedef struct {
    s32 kind, racer, place, lap, finished;
    s32 state; /* bits: 1 wrecked, 2 waits to come back, 4 boosts */
    s32 seg;
    f32 x, y, z, fx, fz, vx, vz;
} G64PodWatchPod;
typedef struct {
    s32 count, laps, phase, frame, points, loop;
    G64PodWatchPod pod[G64_POD_MAX];
} G64PodWatchInfo;
/* 1 when the player watches: the race is a watched one, past its wait, and the player has no pod; or the player is out
   of a Last Glove. */
s32 G64PodWatching(s32 player);
/* The race as the director reads it: 1, or 0 without a race. */
s32 G64PodWatchRace(G64PodWatchInfo *out);
/* The road's point k: x, y, z and half width. 0 past the last point, or without a road. */
s32 G64PodRoadPoint(s32 k, f32 out[4]);
/* The pod that this machine's view shows (its HUD, its sound, the road drawn near it), and the lens' field of view
   in degrees. Set before the view draw. */
void G64PodWatchSet(s32 pod, s32 fov);
/* What is wrong with a camera at eye that shows the point at, as bits; 0 for a good place. */
#define G64_POD_SIGHT_UNDER_ROAD 1  /* the camera is under the road */
#define G64_POD_SIGHT_UNDER_LEVEL 2 /* a floor of the level is over the camera, or the camera is in it */
#define G64_POD_SIGHT_LEVEL 4       /* a face of the level is between the two */
#define G64_POD_SIGHT_ROAD 8        /* the road or its wall is between the two */
#define G64_POD_SIGHT_IN_WALL 16    /* the camera is in the road's wall or in an arch */
s32 G64PodSight(const f32 eye[3], const f32 at[3]);

/* 1 a while after the race has ended. */
s32 G64PodOver(void);
/* Pod k's result, 0 past the last pod. */
s32 G64PodResult(s32 k, G64PodRecord *out);

void G64SetPodPick(s32 seconds, u32 open);
/* The computer racers of the next grid: 0 to 15, and their skill, 0 (ROOKIE) to 3 (WIZARD). */
void G64SetPodBots(s32 bots, s32 skill);
/* The racing line: count points of x, y, z and half width; loop 1 for a lap track. Taken only before the grid. */
void G64SetPodLine(const f32 *pts, s32 count, s32 loop);
/* The track's decks, bridges and ramps: count of them, 7 numbers each (both ends' x, y, z, then the half width). */
#define G64_POD_DECKS 48
#define G64_POD_DECK_LONG 5000.0f
void G64SetPodDecks(const f32 *d, s32 count);
/* The next line is a road: the race's floor and walls (docs/podrace/redesign.md). */
void G64SetPodRoad(s32 on);
/* The view's lens for this player's pod: the field of view, and on a road the far plane and the fog. For a view
   draw only. */
void G64PodLens(s32 player);
/* The track's shortcuts: count of them, 3 numbers each (the line's points where one leaves and comes back, from 0,
   then its half width). Taken after the line, before the grid. */
#define G64_POD_CUTS 8
void G64SetPodCuts(const f32 *v, s32 count);
s32 G64PodPhase(void);
/* 1 while the race runs in this level. */
s32 G64PodRunning(void);
/* A player's pod: 1 with its place, its facing (fx, fz), its speed and its state, else 0. */
s32 G64PodState(s32 player, f32 *x, f32 *y, f32 *z, f32 *fx, f32 *fz, f32 *speed);
/* A player's pod's engines: heat and wear of each (0 to 100), and 1 for each burning engine in *fire (bits). */
s32 G64PodEngines(s32 player, f32 heat[2], f32 wear[2], s32 *fire);

/* The online game's side, as for basketball (src/rollback/engine_game.c). */
u32 G64PodInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players);
void G64PodGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY);

/* The view of a player's pod: the chase camera's eye and the point it looks at, behind the pod while the player holds
   C-down. 1 when the player has a pod. It reads the race and changes nothing. */
s32 G64PodView(s32 player, f32 eye[3], f32 look[3]);

/* What this machine's race sound reads (src/client/podsound.h): the countdown's step (3, 2, 1, then 0 for a second
   after the start, else -1), 1 while the pod boosts, the explosions so far, the race's frame; then in thousandths the
   speed's share of top speed, the boost, the worse engine's wear, a fire, the heat warning, the repair, and the nearest
   other pod's loudness, pitch and side. 1 when the player has a pod. It reads the race and changes nothing. */
enum {
    G64_POD_SND_STEP,
    G64_POD_SND_BOOSTING,
    G64_POD_SND_WRECKS,
    G64_POD_SND_FRAME,
    G64_POD_SND_SPEED,
    G64_POD_SND_BOOST,
    G64_POD_SND_DAMAGE,
    G64_POD_SND_FIRE,
    G64_POD_SND_HEAT,
    G64_POD_SND_REPAIR,
    G64_POD_SND_NEAR_GAIN,
    G64_POD_SND_NEAR_PITCH,
    G64_POD_SND_NEAR_PAN,
    G64_POD_SND_WORDS
};
s32 G64PodSound(s32 player, s32 out[G64_POD_SND_WORDS]);

/* The HUD of a player's pod. G64PodHudView names the player before a view draw; PrintOverlays (overlay.c) calls
   G64PodHud in the view's draw, which returns 1 when it drew. */
void G64PodHudView(s32 player);
s32 G64PodHud(void);

/* The game's side: the pods in the world's drawing, the level's end, the hash (0 while no script used the mode). */
void G64PodDraw(void);
void G64PodFree(void);
/* The pilots: their actors posed after the players' proxies (g64mods.c), the model each is drawn with, and the test for
   one (object.c). */
void G64PodProxies(void);
struct Object *G64PodModel(struct Actor *a, f32 *time, f32 *size);
s32 G64PodActor(struct Actor *a);
s32 G64PodActorHidden(struct Actor *a);
u32 G64PodHash(void);

/* The race of pod number pod (0 up to the pods in the race): its player (100 and up for a bot), its laps done, its
   place now and its place at the finish (0 while it races). 1 for a player's pod, 2 for a bot's, 0 for none. */
s32 G64PodRace(s32 pod, s32 *player, s32 *lap, s32 *place, s32 *finished);

/* For tests: the frames raced (0), the respawns so far (1), the hardest wall hit seen (2), the boosts (3), the engines
   that caught fire (4), the fires put out (5), the explosions (6) and the hottest engine (7); a player's way driven. */
s32 G64PodTestCount(s32 which);
f32 G64PodTestDistance(s32 player);
s32 G64PodTestRacer(s32 player, s32 *top);
s32 G64PodTestModel(s32 k, char name[9], s32 *bank);

#endif
