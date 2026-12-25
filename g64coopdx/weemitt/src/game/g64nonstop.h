/* g64coopdx: the Non-stop mode's game side (g64nonstop.c; the repository's docs/non-stop.md). The client makes the
   super-wayroom from the player's own ROM (src/client/nonstop.c) and puts it in the crystal cave's place (level 8) as a
   pack's level. This file makes the game play it: where the players arrive, where each exit leads, the doors in order,
   the opening without its loading screen, each part's song, and the crystals that fly to the fountain one after another.

   Every static here is game state: it is in the savestate, and G64NonStopHash goes into the hash that machines compare.
   With the mode off nothing here changes the game. */
#ifndef G64NONSTOP_H
#define G64NONSTOP_H

/* The modes: off, back to the super-wayroom after a boss, or straight to the next world. */
#define G64_NONSTOP_OFF 0
#define G64_NONSTOP_WAYROOM 1
#define G64_NONSTOP_STRAIGHT 2

/* The session's values of the option EACH PLAYER FINISHES (src/client/imsg.h): the option's value plus 1, a bit for
   each player who may finish (the host's count of their exits), and each player's finish: the session's frame then,
   plus 1. */
#define G64_NONSTOP_ALONE_KEY 21
#define G64_NONSTOP_MAY_FINISH_KEY 9
#define G64_NONSTOP_FINISH_KEY 32
/* Each player's deaths in the run, a byte each from value 10 (src/client/imsg.h). */
#define G64_NONSTOP_DEATHS_KEY 10

/* The exit types of the super-wayroom's doors: 40 + 5 * (world - 1) + slot (src/client/nonstop.h). */
#define G64_NONSTOP_EXIT_FIRST 40
#define G64_NONSTOP_EXIT_LAST 69

/* The client sets the mode before every level start, and the session's frame at the level's start (the host's clock
   in the start record). */
void G64SetNonStop(s32 mode);
void G64SetNonStopClock(u32 clock);
/* The session's frame now: the level's start plus the frames it has run. */
u32 G64NonStopClock(void);
s32 G64NonStop(void);
/* Player's deaths since the run's start, as the host counted them: the counter shows them in place of the lives. */
s32 G64NonStopDeaths(s32 player);
/* 1 in the super-wayroom: Non-stop on and level 8. */
s32 G64NonStopHall(void);

/* The start record's world (G64ApplyStartRecord): the world of the exit that led here. In the super-wayroom it picks
   the gate where the players arrive. */
void G64NonStopArrive(s32 world);
/* 1 when restart gate number n (1 for the first in the file) is the level's first checkpoint (parse.c). */
s32 G64NonStopFirstGate(s32 n);

/* The level and world an exit leads to in Non-stop. Returns 1 when Non-stop decides it. */
s32 G64NonStopExit(s32 type, s32 *level, s32 *world);
/* 1 for a door of the super-wayroom. */
s32 G64NonStopDoor(s32 type);
/* The progress an exit reports: a door of the super-wayroom completes nothing, and the first crystal is due from
   the start. */
void G64NonStopExitSave(s32 type, s32 *complete);

/* The level has loaded (StartNewLevel): the doors of the super-wayroom that the progress opens move away, and the ends
   of the doorways on the walk open. For tests: the faces that the walk's opening took out of the collisions. */
void G64NonStopLevelLoaded(void);
s32 G64NonStopWalkOpened(void);
/* The progress or the cheats changed: open the doors they open now. */
void G64NonStopDoorsAgain(void);
/* The end of StartNewLevel: the fade in and the stars are skipped. */
void G64NonStopNoFade(void);
/* The opening respawn's countdown (RestartPlayer): 1 when it skips the wait with nothing to see. */
s32 G64NonStopSkipCountdown(void);

/* Once a frame in the super-wayroom (DoCaveStuff): each part's song and the fountain. With EACH PLAYER FINISHES a
   player who may finish and hasn't finishes a fixed time after they come to the fountain, and leaves for the outro
   alone some frames later. All 7 crystals fly for them, unless another player's fly then. The hub's count of crystals
   stays, and the game's own ending doesn't play. */
void G64NonStopTick(void);
/* 1 while the players are held: from the last crystal's start. Not after a finish of EACH PLAYER FINISHES. */
s32 G64NonStopHold(void);
/* With EACH PLAYER FINISHES, in the frame of a player's finish: the player, with the session's frame then in *clock.
   -1 in every other frame. The host reads it after each confirmed frame. */
s32 G64NonStopFinished(u32 *clock);
/* The player whose finish stopped the timer here with EACH PLAYER FINISHES, or -1. */
s32 G64NonStopStopPlayer(void);
/* The level's frame at which the timer stopped (the last crystal's start, or the latest finish), or -1. */
s32 G64NonStopStopFrame(void);
/* 1 with the session's frame at which the timer stopped in *out, or 0 while it runs. */
s32 G64NonStopStopClock(u32 *out);

/* The super-wayroom's banks (g64packbanks.c): while one of them loads, the world it belongs to, or 0. */
s32 G64NonStopLoadWorld(void);
void G64NonStopSetLoadWorld(s32 world);
/* For tests: the textures of bank 67's copies that took a texture of their world, and those that kept their own. */
extern s32 g64NonStopRemapped, g64NonStopKept;

/* The medals at the run's end: the players ranked by their level wins (the session's values 2 to 5,
   src/client/imsg.h), most first, and by number on a tie. present has a bit for each player in the game. A player
   takes part with a win or when present. Each player with a win and a rank of 1 to 3 gets a medal: 1 gold, 2 silver,
   3 bronze. Equal wins share a rank: 1, 1, 3. Gives how many players have a medal, in player, wins and medal, in
   rank order. 0 when fewer than 2 players take part: with one player there is no ceremony. */
s32 G64NonStopMedalsOf(const u32 wins[4], u32 present, s32 player[16], s32 count[16], s32 medal[16]);
/* The frames since the medal ceremony began, or -1 while it doesn't show. It shows from G64_NONSTOP_CEREMONY_FROM
   frames after the timer's stop, for G64_NONSTOP_CEREMONY_FRAMES, in the super-wayroom and in the levels after it.
   With EACH PLAYER FINISHES the stop is a finish of a player in the level: in the outro the first one, in other levels
   the first one whose ceremony isn't over. */
#define G64_NONSTOP_CEREMONY_FROM 10
#define G64_NONSTOP_CEREMONY_FRAMES 200
s32 G64NonStopCeremonyTime(void);
/* The medals of this game now, as G64NonStopMedalsOf gives them. 0 while the ceremony doesn't show. */
s32 G64NonStopMedals(s32 player[16], s32 count[16], s32 medal[16]);
/* The client draws the ceremony over the picture, in the game's pane and fonts: the bronze first, then the silver,
   then the gold. names holds each player's name. It only draws: the game's state doesn't change. */
void G64NonStopView(const char *const *names);
/* In a view: the game's counts of garibs and deaths are drawn before the other texts. The game draws about 180 letters
   a frame and drops the rest: without it the counts go when the chat and a board are up. */
void G64NonStopCounts(void);
/* The super-wayroom's doors: where each door's name goes (over its exit) and the level it leads to. Returns how many,
   at most max. The game's state only. */
s32 G64NonStopDoorPlaces(f32 (*pos)[3], s32 *level, s32 max);
/* Each near door's name over it, in the game's font, in the view of the player in the globals: levelNames[level] for
   count levels. It changes nothing in the game's state. Returns how many names it drew. */
s32 G64NonStopDoorView(const char *const *levelNames, s32 count);
/* The portraits over the super-wayroom's doors (docs/non-stop.md, "The portraits' flyovers"). Portrait i is world
   i / 5 + 1's door i % 5: level 1, 2, 3, the boss, the bonus level. G64NonStopPortraits gives each one's middle and
   the level its door leads to (-1 when it has none). Returns how many, at most max: G64_NONSTOP_PORTRAITS in the
   super-wayroom, else 0. The game's state only. */
#define G64_NONSTOP_PORTRAITS 30
s32 G64NonStopPortraits(f32 (*pos)[3], s32 *level, s32 max);
/* 1 when a place is in the picture of the view's camera (as G64NonStopDoorView finds it), with its depth in front of
   the camera. */
s32 G64NonStopPortraitSeen(const f32 pos[3], f32 *depth);
/* Portrait i's plaque reads its picture at image from now on: the address in its display list changes. For the
   view's copy of the state only. Returns 1 when it changed. */
s32 G64NonStopPortraitShow(s32 i, u32 image);
/* In any level: of the two plaques with tags tag and doneTag, the one that shows (the higher): the middle of its
   quad in pos, and the address its display list reads its picture from in image. Returns 0 without one. The game's
   state only (the Archipelago mode's portraits, g64ap.c). */
s32 G64Plaque(s32 tag, s32 doneTag, f32 pos[3], u32 *image);
/* In any level: the glove's place first, then the place of each gate and each exit, at most max. The client's
   flyover tours them. The game's state only. */
s32 G64LevelPoints(f32 (*pos)[3], s32 max);
/* Tests: puts the camera at eye, looking at at. */
void G64NonStopTestCamera(const f32 eye[3], const f32 at[3]);

u32 G64NonStopHash(void);

#endif
