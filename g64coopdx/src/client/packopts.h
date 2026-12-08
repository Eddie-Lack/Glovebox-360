/* g64coopdx: a pack's options. A game mode's script declares each option with a call of game.option whose arguments
   are written out in its text: game.option(n, "LABEL", default, min, max[, step[, "UNIT"]]) (docs/scripts.md,
   "Options"). The menu reads the script's text for them, without running it, and shows each as a row whose value
   the host changes. The value reaches every machine as one of the session's values (instances.h,
   g64_ihost_set_option). A script comes from the network when it is a host's pack: the reader checks everything. */
#ifndef G64_PACKOPTS_H
#define G64_PACKOPTS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_PACK_OPTIONS 16
#define G64_OPTION_LABEL 24
#define G64_OPTION_UNIT 8
#define G64_OPTION_LIMIT 1000000

typedef struct {
    int set; /* 1 when the script declares option n */
    char label[G64_OPTION_LABEL];
    char unit[G64_OPTION_UNIT];
    int def, min, max, step;
} g64_pack_option;

/* Reads the options that a script's text declares. The first declaration of each number counts. A call whose
   arguments aren't all plain numbers and texts, or are out of range, is skipped. Returns how many it found. */
int g64_pack_options(const char *script, size_t size, g64_pack_option out[G64_PACK_OPTIONS]);

/* A value kept within an option's range and on its steps from min. */
int g64_pack_option_clamp(const g64_pack_option *o, int value);

#ifdef __cplusplus
}
#endif

#endif
