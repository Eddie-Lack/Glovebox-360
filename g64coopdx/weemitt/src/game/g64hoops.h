/* g64coopdx: the basketball mode, three against three on the canvas (g64hoops.c; the pack Basketball in
   packs-extra/basketball of the repository around this copy of weemitt). Teams RED and BLUE of players and bots, one
   match ball, a side camera, a shot meter, power-ups. The physics and the geometry are in g64hoopsphys.h. */
#ifndef G64HOOPS_H
#define G64HOOPS_H

struct Actor;
struct Object;

/* The match's phases, as a script reads them (game.hoops_phase). */
enum {
    G64_HOOPS_OFF,
    G64_HOOPS_TIPOFF,
    G64_HOOPS_PLAY,
    G64_HOOPS_SCORED,
    G64_HOOPS_GAMEOVER
};

/* The latest event's kind (game.hoops_event). */
enum {
    G64_HOOPS_EV_NONE,
    G64_HOOPS_EV_BASKET,   /* value: 2 */
    G64_HOOPS_EV_THREE,    /* value: 3 */
    G64_HOOPS_EV_DUNK,     /* value: 2 */
    G64_HOOPS_EV_BLOCK,
    G64_HOOPS_EV_STEAL,
    G64_HOOPS_EV_POWER,    /* value: the power-up's kind, 1 to 5 */
    G64_HOOPS_EV_FIRE,     /* a hot streak */
    G64_HOOPS_EV_SHOTCLOCK,
    G64_HOOPS_EV_GAMEOVER, /* value: the winning team */
    G64_HOOPS_EV_OVERTIME,
    G64_HOOPS_EV_TIPOFF
};

/* The power-ups' kinds. */
enum { G64_HOOPS_FIRE = 1, G64_HOOPS_SPEED, G64_HOOPS_BIG, G64_HOOPS_MAGNET, G64_HOOPS_FREEZE };

/* The script's calls. on 0 stops the match: in level 38 the level is given back as it was. A team has 1 to 4 places, a game lasts 1 to 10 minutes, the bots'
   difficulty is 1 (easy) to 3 (hard). New values start with the next game; during a tip-off they apply at once. */
void G64SetHoops(s32 on, s32 teamSize, s32 minutes, s32 difficulty, s32 powerups);
s32 G64HoopsScore(s32 team);
/* Frames left in the game, and on the shot clock. */
s32 G64HoopsClock(void);
s32 G64HoopsShotClock(void);
/* The phase (above); 5 while the overtime is played. */
s32 G64HoopsPhase(void);
/* A player's team: 0 RED, 1 BLUE, or -1. */
s32 G64HoopsTeam(s32 player);
/* The latest event: its kind, its player (-1 for a bot or none), its value and the match frame it came in. */
s32 G64HoopsEvent(s32 *player, s32 *team, s32 *value, s32 *frame);
s32 G64HoopsHasBall(s32 player);
/* 1 while the match runs in this level. */
s32 G64HoopsRunning(void);

/* The online game's side. G64HoopsInput runs the match's frame with this frame's buttons and sticks by player number,
   before the game's frame (src/rollback/engine_game.c). It returns 1 while the match runs: G64HoopsGameInput then
   gives what the game gets of each player's input. */
u32 G64HoopsInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players);
void G64HoopsGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY);

/* The game's side: the camera after MoveCam (main.c, g64players.c), the actors after the players' proxies, the
   court in the world's drawing, the level's end, the tint of the bots, the ball and the players' gloves (0 for another
   actor), the model of a parked ball (NULL for another actor), a glove's size, the bots' actors, and the hash (0
   while no script used the mode). */
void G64HoopsCamera(void);
void G64HoopsProxies(void);
void G64HoopsDraw(void);
void G64HoopsFree(void);
u32 G64HoopsTint(struct Actor *a);
struct Object *G64HoopsModel(struct Actor *a, f32 *time, f32 *size);
f32 G64HoopsSize(struct Actor *a);
s32 G64HoopsActor(struct Actor *a);
/* 1 for the level's landscape while the match runs: it is not drawn. */
s32 G64HoopsHideActor(struct Actor *a);
u32 G64HoopsHash(void);
/* The scorebug, from PrintOverlays (overlay.c): 1 when it drew, in a view draw only (g64hoopshud.h). */
s32 G64HoopsHud(void);

/* For tests: the ball's state (0 held, 1 flight, 2 loose, 3 dead), its holder (an entity: a player 0 to 15, a bot 16
   and up, or -1), its place, and the counts of shots, passes, makes, steals, blocks, changes of hands, dunks,
   power-ups taken, the players' own shots (dunks included) and passes, and the shoves that knocked the ball to
   another than its holder (0 to 10). G64HoopsTestEntity gives an
   entity's kind (0 none, 1 a player, 2 a bot), its team and its place. */
s32 G64HoopsTestBall(s32 *holder, f32 *x, f32 *y, f32 *z);
s32 G64HoopsTestCount(s32 which);
s32 G64HoopsTestEntity(s32 i, s32 *team, f32 *x, f32 *z);

#endif
