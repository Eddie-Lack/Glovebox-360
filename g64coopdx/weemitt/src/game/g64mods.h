/* g64coopdx: what a level pack's script may change in the game for a game mode (g64mods.c, docs/scripts.md in the
   repository around this copy of weemitt). */
#ifndef G64MODS_H
#define G64MODS_H

struct Actor;

/* The surface: a flat plane over the whole level at a height, drawn as water (1) or lava (2), or none (0). It is only
   a picture: what it does to a glove is the script's. */
#define G64_SURFACE_NONE 0
#define G64_SURFACE_WATER 1
#define G64_SURFACE_LAVA 2
void G64SetSurface(s32 kind, f32 y);
/* While on, the level's exits take no player (G64CheckExit in g64players.c). */
void G64SetExitLock(s32 on);
s32 G64ModsExitLocked(void);

/* The first-person view: each player sees their own view from their glove's eyes. ALWAYS turns the view with the
   glove's facing; STEADY with its direction of travel. The client draws it (src/client/firstperson.h). */
#define G64_FIRST_PERSON_OFF 0
#define G64_FIRST_PERSON_ALWAYS 1
#define G64_FIRST_PERSON_STEADY 2
void G64SetFirstPerson(s32 mode);
s32 G64FirstPerson(void);

/* The direction of each player's first-person view, for a script (game.look). The view is each machine's own, so its
   direction comes to the game with the player's input, as the buttons do. A machine sends it only once a script has
   asked for it (G64LookWanted), and only while its player's view is first person.
   yaw is a turn about the up axis as 65536 steps, in the convention of camera.rot.y: the view looks along
   (sin yaw, cos yaw) in x and z. pitch is 0 for no direction, or else 32768 plus 32767 steps a quarter turn: more
   than 32768 looks up. */
void G64SetLooks(const u16 *yaw, const u16 *pitch, s32 players);
/* Marks the direction as wanted. Gives 1 and the direction in radians (yaw from -pi to pi, pitch from -pi/2 to pi/2)
   when the player's last input had one. */
s32 G64Look(s32 player, f32 *yaw, f32 *pitch);
s32 G64LookWanted(void);

/* Clones: up to G64_CLONES copies of players' gloves. Clone k follows player p's path from the frame it is set, delay
   frames behind, 1 to G64_CLONE_PATH - 1: it shows once the player has gone on for that many frames, where the glove
   was then. The game keeps the path of a player that a clone has named, from the first such frame, until the player
   leaves the level. */
#define G64_CLONES 64
#define G64_CLONE_PATH 600
void G64SetClone(s32 k, s32 player, s32 delay);
void G64RemoveClone(s32 k);
/* 1 and the clone's place when clone k is shown now. */
s32 G64ClonePosition(s32 k, f32 *x, f32 *y, f32 *z);

/* The level's garibs, the ordinary ones only, numbered from 0 in the order of the level's lists. A garib taken stays
   in the list. G64GaribState gives 1 and its place when it can be taken now, 0 and its place when it is taken or not
   out yet, and -1 when there's no garib with that number. */
s32 G64GaribTotal(void);
s32 G64GaribState(s32 k, f32 *x, f32 *y, f32 *z);
/* The level's enemies, by their place in its table (0 to G64EnemyTotal() - 1). G64EnemyState gives enemy k's place
   and kind, and returns 1 while it lives, 2 while it dies, 0 while it sleeps or is gone, and -1 for no enemy k. */
s32 G64EnemyTotal(void);
s32 G64EnemyState(s32 k, f32 *x, f32 *y, f32 *z, s32 *kind);
/* Sets the garib's color as 0xRRGGBB. The game multiplies it into the garib's picture, and adds three quarters of its
   blue: the picture has none. 0xFFFFFF is its own. */
s32 G64TintGarib(s32 k, u32 rgb);
/* For PrintSprite: 1 and the blue to add when a script colored this sprite's garib. */
struct GameSprite;
s32 G64ModsSpriteTint(struct GameSprite *sprite, u8 *envBlue);

/* The ball's forms (game.ball_forms): a mask of the forms R's change may give, a bit for each of BALL_MODE_NORMAL
   (rubber), BALL_MODE_BOWLING, BALL_MODE_BEARING and BALL_MODE_CRYSTAL (1 << form). G64_BALL_FORMS_ALL is the game's
   own rule. A ball in a form that the mask leaves out is changed into the first form it allows (G64ModsFrame). The
   Power Ball is in R's change while the game's cheat POWERBALL is on, as in the game. */
#define G64_BALL_FORMS_ALL ((1 << 0) | (1 << 1) | (1 << 3) | (1 << 6))
void G64SetBallForms(s32 mask);
s32 G64BallForms(void);
/* The pick-up that R's change gives the ball in the globals (ActivateCollectable's type: -1 for the rubber ball, 6 +
   form for the others), from the game's own choice. */
s32 G64ModsNextBall(s32 game);
/* 0 when R's change can't give the ball in the globals another form: the glove then doesn't start its spin. */
s32 G64ModsBallCanChange(void);
/* game.power_ball: on turns the game's cheat POWERBALL on, without its flash and message, and keeps it on. Off turns it
   off again when this turned it on. */
void G64SetPowerBall(s32 on);

/* Boosts for one player: a faster glove (G64_BOOST_SPEED: walking, running and rolling), a higher jump
   (G64_BOOST_JUMP: the jump and the double jump) and more power in the ball (G64_BOOST_BALL: throws, slaps and
   bounces). Each is a percent above the game's own, 0 to G64_BOOST_MAX. A script sets them (game.boost); Non-stop's
   option CATCH-UP gives them to the players who trail in level wins. All 0 is the game's own rule. */
#define G64_BOOST_SPEED 0
#define G64_BOOST_JUMP 1
#define G64_BOOST_BALL 2
#define G64_BOOST_MAX 100
void G64SetBoost(s32 player, s32 speed, s32 jump, s32 ball);
s32 G64Boost(s32 player, s32 kind);
/* The boost of the player in the globals. */
s32 G64BoostHere(s32 kind);
/* For the game: multiplies *v by the boost of the player in the globals, when they have one. */
void G64BoostScale(s32 kind, f32 *v);
/* Around the glove's input (ProcessInput): the glove's and the ball's top speeds and the glove's push, raised by the
   boost of the player in the globals, and put back after. */
void G64BoostInputBegin(void);
void G64BoostInputEnd(void);

/* The game's side: once a frame before the script runs (the clones' paths), after the players' proxies are updated
   (the clones' actors), in the world's drawing (the surface), and when the level's memory is freed. */
void G64ModsFrame(void);
void G64ModsProxies(void);
void G64ModsDrawSurface(void);
void G64ModsFree(void);
/* A clone's color, which DrawActor multiplies into the glove's (G64ActorTint), or 0 for an actor that isn't one. */
u32 G64ModsTint(struct Actor *a);
/* A number for the comparison between machines: the surface, the lock, the clones, the first-person view, the
   ball's forms and the boosts. 0 while
   no script has used them. The paths and the clones' actors are in the game's memory, which the state hash covers already. */
u32 G64ModsHash(void);

#endif
