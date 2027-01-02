/* g64coopdx: the custom options' table (docs/guide/Custom.md in the repository around this copy of weemitt). One
   table serves the start screen's CUSTOM page, the settings file, the session's start message, the clamp of a value
   from the network and the game (g64custom.c). It holds no game types: the client's C and the launcher's C++ include
   it too.

   Each option is a whole number from min to max in steps of step from min. Its default is the game's own: with every
   option at its default the game plays as without the options. A value is shown by its name (names, a bar between two,
   one name for each step) or as the number and the unit. A unit of X means hundredths, shown as a factor. */
#ifndef G64CUSTOMDEF_H
#define G64CUSTOMDEF_H

enum {
    /* The basic options. */
    G64C_GRAVITY,
    G64C_GLOVE_SPEED,
    G64C_JUMP,
    G64C_BALL_SPEED,
    G64C_THROW,
    G64C_ENEMIES,
    G64C_DAMAGE,
    G64C_RUBBER,
    G64C_BOWLING,
    G64C_BEARING,
    G64C_CRYSTAL,
    G64C_POWER_BALL,
    G64C_KEEP_BALL,
    G64C_BALL_TIME,
    G64C_FIRST_PERSON,
    G64C_MIRROR,
    /* The advanced options. */
    G64C_CHECKPOINTS,
    G64C_ACCEL,
    G64C_BALL_ACCEL,
    G64C_SLIPPERY,
    G64C_CONTROLS,
    G64C_CAMERA,
    G64C_GLOVE_LOOK,
    G64C_ENEMY_LOOK,
    G64C_BIG_BALL,
    G64C_FISH_EYE,
    G64C_MAD_GARIBS,
    G64C_SPELL,
    /* The randomizer: a new roll in each level, from the session's seed. */
    G64C_RANDOM_BALLS,
    G64C_RANDOM_ENEMIES,
    /* Snow, snowfall and iced water in every level (g64xmas.c). A basic option. */
    G64C_CHRISTMAS,
    G64C_COUNT
};

/* DAMAGE's values. */
enum { G64C_DAMAGE_NONE, G64C_DAMAGE_NORMAL, G64C_DAMAGE_ONE_HIT };
/* ENEMY SPEED's values, from the slowest. */
enum { G64C_ENEMIES_FROZEN, G64C_ENEMIES_SLOW, G64C_ENEMIES_NORMAL, G64C_ENEMIES_FAST, G64C_ENEMIES_HYPER };

typedef struct {
    const char *key;   /* its name in the settings file */
    const char *label; /* its name on the page */
    short min, max, step, def;
    const char *unit;  /* after the number, or NULL */
    const char *names; /* the values' names with a bar between two, or NULL */
    int advanced;      /* shown with ADVANCED on */
} g64_custom_def;

static const g64_custom_def g64CustomDefs[G64C_COUNT] = {
    {"gravity", "GRAVITY", 25, 400, 25, 100, "X", 0, 0},
    {"glove_speed", "GLOVE SPEED", 25, 300, 25, 100, "X", 0, 0},
    {"jump", "JUMP HEIGHT", 25, 300, 25, 100, "X", 0, 0},
    {"ball_speed", "BALL SPEED", 25, 300, 25, 100, "X", 0, 0},
    {"throw", "THROW STRENGTH", 25, 300, 25, 100, "X", 0, 0},
    {"enemies", "ENEMY SPEED", 0, 4, 1, 2, 0, "FROZEN|SLOW|NORMAL|FAST|HYPER", 0},
    {"damage", "DAMAGE", 0, 2, 1, 1, 0, "NONE|NORMAL|ONE HIT", 0},
    {"rubber", "RUBBER BALL", 0, 1, 1, 1, 0, "NO|YES", 0},
    {"bowling", "BOWLING BALL", 0, 1, 1, 1, 0, "NO|YES", 0},
    {"bearing", "BALL BEARING", 0, 1, 1, 1, 0, "NO|YES", 0},
    {"crystal", "CRYSTAL BALL", 0, 1, 1, 1, 0, "NO|YES", 0},
    {"power_ball", "POWER BALL", 0, 1, 1, 0, 0, "OFF|ON", 0},
    {"keep_ball", "KEEP BALL", 0, 1, 1, 0, 0, "OFF|ON", 0},
    {"ball_time", "BALL TIME", 1, 10, 1, 3, "S", 0, 0},
    {"first_person", "FIRST PERSON", 0, 2, 1, 0, 0, "OFF|SPINNING|STEADY", 0},
    {"mirror", "MIRROR WORLD", 0, 1, 1, 0, 0, "OFF|ON", 0},
    {"checkpoints", "CHECKPOINTS", 0, 1, 1, 1, 0, "OFF|ON", 1},
    {"accel", "GLOVE ACCELERATION", 25, 300, 25, 100, "X", 0, 1},
    {"ball_accel", "BALL ACCELERATION", 25, 300, 25, 100, "X", 0, 1},
    {"slippery", "SLIPPERY FLOOR", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"controls", "CONTROLS", 0, 12, 1, 0, 0,
     "NORMAL|REVERSED|SWAP A B|SWAP B Z|INVERT X|INVERT Y|SIDEWAYS|NO C|TIPTOE|FULL TILT|EIGHT WAY|AUTO RUN|D-PAD ONLY",
     1},
    {"camera", "CAMERA", 0, 11, 1, 0, 0, "NORMAL|UPSIDE DOWN|TILTED|SWAY|ZOOM|FAR|CLOSE|BIRD|WORM|SPIN|SHAKE|NO HUD",
     1},
    {"glove_look", "GLOVE LOOK", 0, 7, 1, 0, 0, "NORMAL|TINY|HUGE|FLAT|LONG|HIDDEN|RAINBOW|WOBBLY", 1},
    {"enemy_look", "ENEMY LOOK", 0, 4, 1, 0, 0, "NORMAL|GIANT|TINY|FLAT|HIDDEN", 1},
    {"big_ball", "BIG BALL", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"fish_eye", "FISH EYE", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"mad_garibs", "MAD GARIBS", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"spell", "SPELL", 0, 5, 1, 0, 0, "NONE|HERCULES|SPEED|FROG|BOOMERANG|VANISH", 1},
    {"random_balls", "RANDOM BALLS", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"random_enemies", "RANDOM ENEMIES", 0, 1, 1, 0, 0, "OFF|ON", 1},
    {"christmas", "CHRISTMAS", 0, 1, 1, 0, 0, "OFF|ON", 0},
};

/* A value kept within option i's range and on its steps from min. An option that doesn't exist gives 0. */
static inline int g64_custom_clamp(int i, int v) {
    const g64_custom_def *d;
    if (i < 0 || i >= G64C_COUNT)
        return 0;
    d = &g64CustomDefs[i];
    if (v < d->min)
        v = d->min;
    if (v > d->max)
        v = d->max;
    return d->min + (v - d->min) / d->step * d->step;
}

/* Sets every value of v to its option's default. */
static inline void g64_custom_defaults(short v[G64C_COUNT]) {
    int i;
    for (i = 0; i < G64C_COUNT; i++)
        v[i] = g64CustomDefs[i].def;
}

/* 1 when every value of v is its option's default. */
static inline int g64_custom_all_default(const short v[G64C_COUNT]) {
    int i;
    for (i = 0; i < G64C_COUNT; i++)
        if (v[i] != g64CustomDefs[i].def)
            return 0;
    return 1;
}

/* The name of value v of option i, written into out (size bytes with the end), or the number and the unit. */
static inline void g64_custom_text(int i, int v, char *out, int size) {
    const g64_custom_def *d;
    const char *s;
    int k, n = 0;
    if (size <= 0)
        return;
    out[0] = 0;
    if (i < 0 || i >= G64C_COUNT)
        return;
    d = &g64CustomDefs[i];
    if (!d->names) {
        /* The unit X: the value is in hundredths, shown as a factor ("1.25X"). The start screen's font has no
           percent sign. */
        int hundredths = d->unit && d->unit[0] == 'X' && d->unit[1] == 0;
        int whole = hundredths ? v / 100 : v, frac = hundredths ? v % 100 : 0, len = 0, num;
        char digits[12];
        if (v < 0 && n + 1 < size)
            out[n++] = '-';
        num = whole < 0 ? -whole : whole;
        do {
            digits[len++] = (char)('0' + num % 10);
            num /= 10;
        } while (num && len < 11);
        while (len > 0 && n + 1 < size)
            out[n++] = digits[--len];
        if (frac < 0)
            frac = -frac;
        if (frac && n + 3 < size) {
            out[n++] = '.';
            out[n++] = (char)('0' + frac / 10);
            if (frac % 10)
                out[n++] = (char)('0' + frac % 10);
        }
        if (d->unit && !hundredths && n + 1 < size)
            out[n++] = ' ';
        for (s = d->unit; s && *s && n + 1 < size; s++)
            out[n++] = *s;
        out[n] = 0;
        return;
    }
    k = (v - d->min) / d->step;
    for (s = d->names; *s && k > 0; s++)
        if (*s == '|')
            k--;
    while (*s && *s != '|' && n + 1 < size)
        out[n++] = *s++;
    out[n] = 0;
}

#endif
