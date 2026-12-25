/* What a level pack's script draws on the players' screens (src/port/g64lua.c: game.hud_text, game.hud_box). The
 * items are part of the game's state: every machine has the same, and a rollback takes them back. Each machine
 * draws those for its own player (weemitt's g64players.c, G64HudView), in the picture's own 320 by 240 points. */
#ifndef G64_HUD_H
#define G64_HUD_H

#define G64_HUD_MAX 96
#define G64_HUD_TEXT 40

typedef struct {
    signed char player;  /* the player whose screen shows it, or -1 for every player */
    unsigned char kind;  /* 1 a text, 2 a box, 3 a text in the board's letters from its top left end */
    unsigned char size;  /* a text's size, 1 to 3 */
    unsigned char alpha; /* a box's alpha, 0 to 255 */
    short x, y, w, h;    /* a text's middle (kind 3: its top left end), or a box's middle and size */
    unsigned int color;  /* 0xRRGGBB */
    char text[G64_HUD_TEXT + 1];
} G64HudItem;

/* The items that player's screen shows now, in the order the script made them. Returns how many, up to max. */
int G64LuaHud(int player, G64HudItem *out, int max);
/* Draws them (weemitt's g64players.c). */
void G64HudView(const G64HudItem *items, int count);

#endif
