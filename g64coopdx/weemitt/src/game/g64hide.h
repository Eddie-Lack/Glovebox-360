/* g64coopdx: what a script may change for hide-and-seek game modes (g64hide.c, docs/scripts.md in the repository
   around this copy of weemitt): players held still, black screens, hidden name tags, watchers, hiders that look like
   an object of the level, the players' buttons, a score board and the session's seed. */
#ifndef G64HIDE_H
#define G64HIDE_H

struct Actor;
struct Object;

#define G64_HIDE_BOARD_LINES 8
#define G64_HIDE_BOARD_TEXT 40
#define G64_HIDE_PROPS 16
#define G64_HIDE_LEGEND_LINES 4
#define G64_HIDE_LEGEND_TEXT 24

/* The script's calls. A player is 0 to 15. */
void G64HideFreeze(s32 player, s32 on);
void G64HideBlind(s32 player, s32 on);
void G64HideNames(s32 on);
/* Player watches who: their glove and ball aren't drawn, and their screen shows who's view. -1 ends it. A watcher's
   stick and buttons do nothing. */
void G64HideWatch(s32 player, s32 who);
/* The objects a hider may look like: 0 is a garib when the level has garibs, then the small models of the level's
   platforms. */
s32 G64HidePropCount(void);
s32 G64HidePropName(s32 k, char *out, s32 size);
/* Player looks like prop k, or like themselves with k -1. Gives 1 when it did. */
s32 G64HideDisguise(s32 player, s32 k);
/* The buttons player held in the frame before this one, as the controller gave them. */
s32 G64HideButtons(s32 player);
/* Line 0 to 7 of the score board. An empty text takes the line away. */
void G64HideBoard(s32 line, const char *text);
/* Line 0 to 3 of the controls' legend, drawn in the lower right corner of the players who see it. An empty text takes
   the line away. G64HideLegendShow shows it to player (on 1) or takes it away (on 0). */
void G64HideLegend(s32 line, const char *text);
void G64HideLegendShow(s32 player, s32 on);
u32 G64HideSeed(void);

/* The online game's side. G64HideInput takes this frame's buttons by player number and gives the players whose stick
   and buttons do nothing in the game (engine_game.c). */
u32 G64HideInput(const u16 *buttons, s32 players);
/* The players who look like a prop: their stick walks, but the game gets none of their buttons (engine_game.c). A
   prop can't jump, slap, crawl or cartwheel. The script still reads their buttons (G64HideButtons). */
u32 G64HideButtonless(void);
/* What the client reads from the game it draws: whether names are hidden, whether a player's screen is black, whom a
   player watches (-1 nobody), and a line of the score board. */
s32 G64HideNamesHidden(void);
s32 G64HideIsBlind(s32 player);
s32 G64HideWatching(s32 player);
const char *G64HideBoardLine(s32 line);

/* The drawing, in a player's view only. G64HideView draws the black screen and the garibs that hiders look like.
   G64HideBoardView draws the board's lines, with the players' names in them already. G64HideModel gives the object
   that DrawActor draws for a hider's glove or ball, or NULL. */
void G64HideView(s32 player);
void G64HideBoardView(const char *const *lines, s32 count);
struct Object *G64HideModel(struct Actor *a, f32 *time, f32 *size);

/* The level's memory is freed: everything here starts again. */
void G64HideFree(void);
/* A number for the comparison between machines. 0 while no script has used these calls. */
u32 G64HideHash(void);

#endif
