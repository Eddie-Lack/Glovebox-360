/* The players' names in a script's texts: {N} stands for player N's name (game.board, game.hud_text). The text is
 * the game's state, the same on every machine. The names are put in on each machine as it draws. */
#ifndef G64_NAMETEXT_H
#define G64_NAMETEXT_H

#include <stddef.h>

/* The most characters of a name that a text shows. */
#define G64_NAMETEXT_NAME 12

/* Writes from into out, which holds size bytes, with each {N}, N from 0 to players - 1, as name(N). Any other text in
 * braces stays as it is. What doesn't fit is cut. */
static inline void g64_names_text(const char *from, char *out, size_t size, const char *(*name)(int), int players) {
    size_t at = 0;
    if (size == 0)
        return;
    while (*from && at + 1 < size) {
        int who = -1, used = 0;
        if (from[0] == '{' && from[1] >= '0' && from[1] <= '9') {
            who = from[1] - '0';
            used = 2;
            if (from[2] >= '0' && from[2] <= '9') {
                who = who * 10 + from[2] - '0';
                used = 3;
            }
            if (from[used] != '}' || who >= players)
                who = -1;
        }
        if (who >= 0) {
            const char *n = name(who);
            int k;
            for (k = 0; k < G64_NAMETEXT_NAME && n[k] && at + 1 < size; k++)
                out[at++] = n[k];
            from += used + 1;
        } else {
            out[at++] = *from++;
        }
    }
    out[at] = 0;
}

#endif
