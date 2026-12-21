/* g64coopdx: a pack's options. A game mode's script declares each option with a call of game.option whose arguments
   are written out in its text: game.option(n, "LABEL", default, min, max[, step[, "UNIT"]]) (docs/scripts.md,
   "Options"). The last text may instead name each value, with a bar between two names: "OFF|LOW|HIGH". Or it names
   the option's flags, with a plus sign between two: "FAST+BIG+LOUD". A flag is one bit of the value, the first name
   bit 0. The menu reads the script's text for them, without running it, and shows each as a row whose value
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
/* The names of an option's values: at most G64_OPTION_NAMES - 1 characters with the bars, each name 1 to
   G64_OPTION_NAME - 1 characters, one name for each value from min to max in its steps, at most 16 names. */
#define G64_OPTION_NAMES 64
#define G64_OPTION_NAME 16
#define G64_OPTION_MAX_NAMES 16

typedef struct {
    int set; /* 1 when the script declares option n */
    char label[G64_OPTION_LABEL];
    char unit[G64_OPTION_UNIT];
    int def, min, max, step;
    /* The values' names, with a bar between two, or empty: the value is then shown as a number and the unit. */
    char names[G64_OPTION_NAMES];
    /* How many flags the option has, or 0: names then holds the flags' names, with a plus sign between two. */
    int flags;
    /* 1 when the label starts with an underscore: the menus don't show the option. A program sets it. */
    int hidden;
} g64_pack_option;

/* Reads the options that a script's text declares. The first declaration of each number counts. A call whose
   arguments aren't all plain numbers and texts, or are out of range, is skipped. Returns how many it found. */
int g64_pack_options(const char *script, size_t size, g64_pack_option out[G64_PACK_OPTIONS]);

/* A value kept within an option's range and on its steps from min. */
int g64_pack_option_clamp(const g64_pack_option *o, int value);

/* The value as the menu shows it: its name, or the number and the unit. Writes at most size bytes with the end. */
void g64_pack_option_text(const g64_pack_option *o, int value, char *out, size_t size);
/* The name of flag k of an option with flags. Returns 0, with an empty text, when the option has no such flag. */
int g64_pack_option_flag(const g64_pack_option *o, int k, char *out, size_t size);
/* 1 when the option is a switch: no flags, and the two values 0 and 1. */
int g64_pack_option_switch(const g64_pack_option *o);

#ifdef __cplusplus
}
#endif

#endif
