/* g64coopdx: what a script may change for hide-and-seek game modes (g64hide.c, docs/scripts.md in the repository
   around this copy of weemitt): players held still, black screens, hidden name tags, watchers, hiders that look like
   an object of the level, the players' buttons, a score board and the session's seed. */
#ifndef G64HIDE_H
#define G64HIDE_H

struct Actor;
struct Object;

#define G64_HIDE_BOARD_LINES 8
#define G64_HIDE_BOARD_TEXT 40
#define G64_HIDE_PROPS 24
#define G64_HIDE_LEGEND_LINES 6
/* How high a prop may rise above its glove: about one and a half of the glove's double jumps. */
#define G64_HIDE_LIFT 95
#define G64_HIDE_LEGEND_TEXT 24

/* The legend's buttons: a script writes [A], [B], [Z], [L], [R], [S] (Start), [CU], [CD], [CL], [CR], [DU], [DD],
   [DL] or [DR]. Each machine draws the name of what its player presses for it (G64SetInputLabels). The numbers
   follow the inputs of the port's settings.h: A, B, Z, Start, L, R, C-up, C-down, C-left, C-right, D-up, D-down,
   D-left, D-right. */
#define G64_HIDE_INPUTS 14
/* This machine's names of the inputs for the legend, such as "SPACE" for A on a keyboard. fn gives NULL or "" for an
   input it has no name for: the legend draws the N64 button's name. With fn NULL every input has its N64 name. Only
   the drawing uses it: the game's state never holds it. */
void G64SetInputLabels(const char *(*fn)(s32 input));
/* This machine's name of an input, or NULL for the N64 button's own name. */
const char *G64InputLabel(s32 input);
/* A tip's line as this machine draws it: each of the N64's button pictures becomes the name of what the player
   presses (G64SetInputLabels). Returns 1 when out differs from text. Only the drawing uses it. */
s32 G64TipLabels(const char *text, char *out, s32 size);
/* In a view: while player looks like a prop that has risen, the view's camera and the point it looks at rise with it.
   For the view only: the client loads the game's state again after the view. */
void G64HideRaiseView(s32 player);

/* The script's calls. A player is 0 to 15. */
void G64HideFreeze(s32 player, s32 on);
void G64HideBlind(s32 player, s32 on);
void G64HideNames(s32 on);
/* Player watches who: their glove and ball aren't drawn, and their screen shows who's view. -1 ends it. A watcher's
   stick and buttons do nothing. */
void G64HideWatch(s32 player, s32 who);
/* The objects a hider may look like: 0 is a garib when the level has one, then the small models of the level's
   platforms, then the basic props that every level loads. */
s32 G64HidePropCount(void);
s32 G64HidePropName(s32 k, char *out, s32 size);
/* Player looks like prop k, or like themselves with k -1. Gives 1 when it did. A player who stops looking like a prop
   loses the prop's height and turn. */
s32 G64HideDisguise(s32 player, s32 k);
/* The place of player's prop: the glove's place, raised by the prop's height. 1 while player looks like a prop. */
s32 G64HidePropPosition(s32 player, f32 *x, f32 *y, f32 *z);
/* Player's prop calls out: Glover's voice at the prop's place. */
void G64HideCallOut(s32 player);
/* The buttons player held in the frame before this one, as the controller gave them. */
s32 G64HideButtons(s32 player);
/* Player p's stick of the frame before, x and y from -80 to 80. 0 for a player who isn't one. */
s32 G64HideStick(s32 player, s32 *x, s32 *y);
/* Line 0 to 7 of the score board. An empty text takes the line away. */
void G64HideBoard(s32 line, const char *text);
/* Line 0 to 5 of the controls' legend, drawn in the lower right corner of the players who see it. An empty text takes
   the line away. G64HideLegendShow shows it to player (on 1) or takes it away (on 0). */
void G64HideLegend(s32 line, const char *text);
void G64HideLegendShow(s32 player, s32 on);
u32 G64HideSeed(void);

/* The online game's side. G64HideInput takes this frame's buttons and sticks by player number and gives the players
   whose stick and buttons do nothing in the game (engine_game.c). It moves the props that aren't held: A raises a prop,
   B lowers it, and with Z held the stick and the C buttons turn it. */
u32 G64HideInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players);
/* The buttons of player that the game gets. A prop walks with the stick and the D-pad, and the C buttons other than
   C-up move the camera. Z takes the stick and the C buttons for the turn. The game gets no other button of a prop: it
   can't jump, slap, crawl or cartwheel. The script still reads every button (G64HideButtons). */
u16 G64HideGameButtons(s32 player, u16 buttons);
/* The players whose stick the game doesn't get: props that hold Z. */
u32 G64HideStickTaken(void);
/* A prop's glove is a ghost: out of play while its player looks like a prop. G64HideInput makes it one once the glove
   may leave play (not dying, not held), and brings it back, on the ground, when the player stops looking like a prop.
   Nothing hurts or kills a ghost, nothing touches it, it doesn't fall and it has no shadow. Its ball is parked out of
   the game. G64HideGhost: 1 while player's glove is one. G64HideGlobalsGhost: the same for the player in the game's
   variables. G64HideGhostStep: in place of the glove's and the ball's own update (main.c, g64players.c), moves the
   ghost in the globals with its stick over the ground, and gives 1; 0 for a glove that isn't a ghost. */
s32 G64HideGhost(s32 player);
s32 G64HideGlobalsGhost(void);
/* A player who looks like a prop is safe from the moment the script makes them one, also while their glove still
   plays its level's opening and isn't a ghost yet: nothing hurts or kills it, and it loses no life. G64HideSafe: 1 for
   such a player. G64HideGlobalsSafe: the same for the player in the game's variables. */
s32 G64HideSafe(s32 player);
s32 G64HideGlobalsSafe(void);
s32 G64HideGhostStep(void);
/* For tests: player's glove as bits: 1 a ghost, 2 its shadow is on, 4 its collisions are on, 8 its ball is parked, 16
   in the look-around mode, 32 the player is in the game's variables (slot 0). */
s32 G64HideTestGhost(s32 player);
/* What the client reads from the game it draws: whether names are hidden, whether a player's screen is black, whom a
   player watches (-1 nobody), and a line of the score board. */
s32 G64HideNamesHidden(void);
/* One player's name tag, hidden from the others or shown (game.hide_name). G64HideNameHidden is 1 when no tag shows
   the player's name, by this or by G64HideNames. */
void G64HideName(s32 player, s32 on);
s32 G64HideNameHidden(s32 player);
s32 G64HideIsBlind(s32 player);
s32 G64HideWatching(s32 player);
const char *G64HideBoardLine(s32 line);

/* The drawing, in a player's view only. G64HideView draws the black screen and the garibs that hiders look like.
   G64HideBoardView draws the board's lines, with the players' names in them already. G64HideModel gives the object
   that DrawActor draws for a hider's glove or ball, or NULL. */
void G64HideView(s32 player);
void G64HideBoardView(const char *const *lines, s32 count);
struct Object *G64HideModel(struct Actor *a, f32 *time, f32 *size);
/* For a prop's glove: 1, with the place and the turn that DrawActor draws it with. pos and q may be NULL. */
s32 G64HidePose(struct Actor *a, Vec3 *pos, Quat *q);

/* The level's memory is freed: everything here starts again. */
void G64HideFree(void);
/* A number for the comparison between machines. 0 while no script has used these calls. */
u32 G64HideHash(void);

#endif
