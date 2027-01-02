/* g64coopdx: the start screen of the online program. It opens when the program starts without options (from a double
   click): host an online game, join one by its room code, or play alone. It looks like the game's title menu: the
   game's own title screen runs behind it (platform.c) and draws its pages (weemitt's g64title.c). It connects
   through g64coopdx's netplay.c, which keeps the window drawing while it waits. */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wctype.h>
#include "../game/g64title.h"
#include "../game/g64models.h"
#include "g64launcher.h"
#include "g64version.h"
#include "prefpath.h"
#include "menu.h"
#include "../../../src/client/netplay.h"
#include "../../../src/client/pausestyle.h"
#include "../../../src/client/packdir.h"
#include "../../../src/client/packopts.h"
extern "C" {
#include "../../../src/client/pack.h"
#include "../../../src/client/packzip.h"
#include "../../../src/client/swaps.h"
}
#include "../../../src/client/osk.h"
extern "C" {
#include "../../../src/client/podtour.h"
}
#include "../../../src/archipelago/apclient.h"
#include "../../../src/update/update.h"
/* The Archipelago mode's start options, in the game (weemitt/src/game/g64ap.h). */
extern "C" void G64ApSetStart(int keepIntro, int keepTip);
#include "u8file.h"
#include "log.h"
#include "../gfx/gfx.h"
extern "C" {
#include "../../../src/client/soundout.h"
}
#include "../../../src/session/session.h"
extern "C" {
const char *g64_level_name(int level);
}

/* The characters of a room code (the relay's relayCodeChars): no I, O, 0 or 1, which are easy to mix up. */
static const char codeChars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

/* A room code's character in capitals, or 0 when a room code can't hold it. */
static char code_char(char c) {
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    return c && strchr(codeChars, c) ? c : 0;
}

/* The characters a controller steps through on a name or a title: those that the game's fonts draw. */
static const char textChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!'*,-./:? ";

/* The player's colors: a palette, or custom. Each color is chosen (G64_COLOR_SET plus 0xRRGGBB) or automatic (0, the
   color of the player's number). The colors multiply the glove's and the ball's own: white keeps them. The menu's
   words are in capitals, as the game writes its own menu items.

   The player also chooses a model for the glove and one for the ball (g64models.h). The Cross-Stitch palette is
   Cross-Stitch's own model in its own colors: while it's chosen, the glove's model is Cross-Stitch.

   They're kept in colors.txt, in the program's own folder: the palette's number, the two custom colors and the two
   models. */
typedef struct {
    const char *name;
    unsigned glove, ball;
    const char *model; /* the glove's model, by its name in g64models.c, or NULL for the player's choice */
} palette;
static const palette palettes[] = {
    {"AUTOMATIC", 0, 0, NULL},
    {"CLASSIC", G64_COLOR_SET | 0xFFFFFF, G64_COLOR_SET | 0xFFFFFF, NULL},
    {"CROSS-STITCH", G64_COLOR_SET | 0xFFFFFF, G64_COLOR_SET | 0xFFFFFF, "CROSS-STITCH"},
    {"BLUE", G64_COLOR_SET | 0x60A0FF, G64_COLOR_SET | 0x60A0FF, NULL},
    {"GREEN", G64_COLOR_SET | 0x70FF70, G64_COLOR_SET | 0x70FF70, NULL},
    {"YELLOW", G64_COLOR_SET | 0xFFE040, G64_COLOR_SET | 0xFFE040, NULL},
    {"RED", G64_COLOR_SET | 0xFF6060, G64_COLOR_SET | 0xFF6060, NULL},
    {"PURPLE", G64_COLOR_SET | 0xC070FF, G64_COLOR_SET | 0xC070FF, NULL},
    {"ORANGE", G64_COLOR_SET | 0xFFA040, G64_COLOR_SET | 0xFFA040, NULL},
    {"CYAN", G64_COLOR_SET | 0x60FFFF, G64_COLOR_SET | 0x60FFFF, NULL},
};
#define PALETTES ((int)(sizeof palettes / sizeof palettes[0]))
#define CUSTOM PALETTES
static int choice;
static unsigned custom[2] = {G64_COLOR_SET | 0xFFFFFF, G64_COLOR_SET | 0xFFFFFF};
static int models[2]; /* the player's choice for the glove and the ball */
static int colorsLoaded;

/* The model that's drawn for the glove (G64_MODEL_GLOVE) or the ball: the palette's, or the player's choice. */
static int model_of(int kind) {
    int i;
    if (kind == G64_MODEL_GLOVE && choice < CUSTOM && palettes[choice].model) {
        for (i = 0; i < G64ModelCount(kind); i++)
            if (!strcmp(G64ModelLabel(kind, i), palettes[choice].model))
                return i;
    }
    return models[kind] >= 0 && models[kind] < G64ModelCount(kind) ? models[kind] : 0;
}

/* The glove's and the ball's color words, each with its model's number. */
static unsigned color_word(int kind) {
    unsigned c = choice == CUSTOM ? custom[kind] : kind == G64_MODEL_GLOVE ? palettes[choice].glove : palettes[choice].ball;
    return c | ((unsigned)model_of(kind) << G64_MODEL_SHIFT);
}

static void colors_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%scolors.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

static void apply_colors(void) {
    netplay_set_colors(color_word(G64_MODEL_GLOVE), color_word(G64_MODEL_BALL));
}

static void read_colors(void) {
    char path[1024];
    FILE *f;
    int c;
    unsigned g, b;
    int mg = 0, mb = 0;
    colorsLoaded = 1;
    colors_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (f) {
        /* A file from before the models has three numbers. */
        int n = fscanf(f, "%d %x %x %d %d", &c, &g, &b, &mg, &mb);
        if (n >= 3 && c >= 0 && c <= CUSTOM) {
            choice = c;
            custom[0] = G64_COLOR_SET | (g & 0xFFFFFF);
            custom[1] = G64_COLOR_SET | (b & 0xFFFFFF);
        }
        if (n == 5) {
            models[0] = mg >= 0 && mg < G64ModelCount(G64_MODEL_GLOVE) ? mg : 0;
            models[1] = mb >= 0 && mb < G64ModelCount(G64_MODEL_BALL) ? mb : 0;
        }
        fclose(f);
    }
}

/* The saved colors and models, for this machine's player. */
static void load_colors(void) {
    read_colors();
    apply_colors();
}

static void save_colors(void) {
    char path[1024];
    FILE *f;
    colors_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%d %06x %06x %d %d\n", choice, custom[0] & 0xFFFFFF, custom[1] & 0xFFFFFF, models[0], models[1]);
        fclose(f);
    }
}

/* The player's name, kept in name.txt in the program's own folder. */
static char nameText[17];
static int nameLoaded;

static void name_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%sname.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

static void load_name(void) {
    char path[1024];
    FILE *f;
    nameLoaded = 1;
    /* A name given on the command line stays. */
    if (!netplay_name_chosen()) {
        name_path(path, sizeof path);
        f = u8_fopen(path, "r");
        if (f) {
            if (fgets(nameText, sizeof nameText, f))
                nameText[strcspn(nameText, "\r\n")] = 0;
            fclose(f);
            /* "Player" was the name of everyone who typed none: now such a player is "Player N". */
            if (!strcmp(nameText, "Player"))
                nameText[0] = 0;
        }
        if (nameText[0])
            netplay_set_name(nameText);
    }
    snprintf(nameText, sizeof nameText, "%s", netplay_name());
}

void g64_load_name(void) {
    if (!nameLoaded)
        load_name();
}

void g64_save_name(void) {
    char path[1024];
    FILE *f;
    name_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%s\n", netplay_name());
        fclose(f);
    }
}

static void save_name(void) {
    netplay_set_name(nameText);
    g64_save_name();
}

/* The save file that solo played last (g64_solo_file_played), kept in solo-last.txt as its number, 1 to 6. */
static int soloLast = -2; /* -2 not read yet, -1 none */

static void solo_last_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%ssolo-last.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

static int solo_last(void) {
    if (soloLast == -2) {
        char path[1024];
        FILE *f;
        int n = 0;
        soloLast = -1;
        solo_last_path(path, sizeof path);
        f = u8_fopen(path, "r");
        if (f) {
            if (fscanf(f, "%d", &n) == 1 && n >= 1 && n <= NETPLAY_SAVE_FILES)
                soloLast = n - 1;
            fclose(f);
        }
    }
    return soloLast;
}

void g64_solo_file_played(int slot) {
    char path[1024];
    FILE *f;
    if (slot < 0 || slot >= NETPLAY_SAVE_FILES || slot == solo_last())
        return;
    soloLast = slot;
    solo_last_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%d\n", slot + 1);
        fclose(f);
    }
}

/* The player's other choices, kept in options.txt in the program's own folder: the input delay, and the host's
   choices on HOST GAME (the players, the ball controls, the balls, the worlds, the list and its title). The first
   line holds the numbers, the second the title, the third the pack's folder and the fourth the start level. The fifth
   holds the host's own LEVEL and BALLS (ownLevel). Each line after it is an add-on's folder. */
static int optionsLoaded;
static int savedWanted;
static char savedPack[1024]; /* the folder of the pack chosen on HOST GAME, or "" */
/* The LEVEL and the BALLS that the host set by hand. A chosen pack may put its own on the bars (pack_rules), and these
   come back when it goes. ownLevel is -1 until they are known. */
static int ownLevel = -1, ownBalls;
/* The add-ons: packs of a script alone that play with the chosen pack, by their folders, in the order they were added
   (netplay_set_addons). */
#define ADDONS_MAX 3
static char addonSel[ADDONS_MAX][1024];
static int addonSelCount;

static void options_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%soptions.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

/* Reads the first line's numbers into v (OPTION_NUMBERS of them). The numbers a line lacks keep their value in v.
   Returns how many it held, at most OPTION_NUMBERS. A file from before the name tags has six numbers, and one from
   before the scorebug seven. */
#define OPTION_NUMBERS 8
static int read_option_numbers(FILE *f, int *v) {
    char line[256];
    int n = 0, at = 0, used;
    if (!fgets(line, sizeof line, f))
        return 0;
    while (n < OPTION_NUMBERS && sscanf(line + at, "%d%n", &v[n], &used) == 1) {
        at += used;
        n++;
    }
    return n;
}

void g64_load_options(int host) {
    char path[1024], title[64] = "";
    FILE *f;
    /* The input delay, the players wanted, the ball controls, any ball, any world, listed, the name tags and the
       scorebug. */
    int v[OPTION_NUMBERS] = {0, 0, 0, 0, 0, 0, 1, 1};
    if (optionsLoaded)
        return;
    optionsLoaded = 1;
    options_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (!f)
        return;
    if (read_option_numbers(f, v) >= 6) {
        netplay_set_input_delay(v[0]);
        netplay_set_name_tags(v[6]);
        netplay_set_scorebug(v[7]);
        if (host) {
            savedWanted = v[1] >= 2 && v[1] <= 16 ? v[1] : 0;
            netplay_set_normal_ball(v[2] != 0);
            netplay_set_any_ball(v[3] != 0);
            netplay_set_any_world(v[4] != 0);
            if (fgets(title, sizeof title, f))
                title[strcspn(title, "\r\n")] = 0;
            netplay_set_public(v[5] != 0, title);
            if (fgets(savedPack, sizeof savedPack, f)) {
                int startLevel;
                savedPack[strcspn(savedPack, "\r\n")] = 0;
                /* A file from before the LEVEL bar has no fourth line. */
                if (fscanf(f, "%d", &startLevel) == 1) {
                    char line[1026];
                    int level, balls;
                    netplay_set_host_level(startLevel);
                    /* The rest of its line. A file from before the add-ons were kept ends there. */
                    if (fgets(line, sizeof line, f) && fgets(line, sizeof line, f) &&
                        sscanf(line, "%d %d", &level, &balls) == 2 && level >= 0 && level < NETPLAY_HOST_LEVELS) {
                        ownLevel = level;
                        ownBalls = balls != 0;
                        while (addonSelCount < ADDONS_MAX && fgets(line, sizeof line, f)) {
                            line[strcspn(line, "\r\n")] = 0;
                            if (line[0])
                                snprintf(addonSel[addonSelCount++], sizeof addonSel[0], "%.1023s", line);
                        }
                    }
                }
            }
        }
    }
    fclose(f);
}

static void save_options(int wanted) {
    char path[1024];
    FILE *f;
    int i;
    options_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%d %d %d %d %d %d %d %d\n%s\n%s\n%d\n%d %d\n", netplay_input_delay(), wanted,
                netplay_host_normal_ball(), netplay_host_any_ball(), netplay_host_any_world(), netplay_public(),
                netplay_name_tags(), netplay_scorebug(), netplay_public_title(), savedPack, netplay_host_level(),
                ownLevel >= 0 ? ownLevel : netplay_host_level(), ownLevel >= 0 ? ownBalls : netplay_host_any_ball());
        for (i = 0; i < addonSelCount; i++)
            fprintf(f, "%s\n", addonSel[i]);
        fclose(f);
    }
}

/* The OPTIONS for the Esc menu (g64launcher.h). */
int g64_palette_count(void) { return PALETTES; }
const char *g64_palette_name(int i) { return i >= 0 && i < PALETTES ? palettes[i].name : "CUSTOM"; }
int g64_palette(void) {
    /* Read, not applied: a game started with colors from elsewhere keeps them until the player changes one. */
    if (!colorsLoaded)
        read_colors();
    return choice;
}
void g64_set_palette(int i) {
    if (!colorsLoaded)
        read_colors();
    choice = i >= 0 && i <= CUSTOM ? i : 0;
    save_colors();
    apply_colors();
}
int g64_model(int kind) {
    if (!colorsLoaded)
        read_colors();
    return kind == G64_MODEL_GLOVE || kind == G64_MODEL_BALL ? models[kind] : 0;
}
void g64_set_model(int kind, int i) {
    if (!colorsLoaded)
        read_colors();
    if ((kind != G64_MODEL_GLOVE && kind != G64_MODEL_BALL) || i < 0 || i >= G64ModelCount(kind))
        return;
    models[kind] = i;
    save_colors();
    apply_colors();
}
unsigned g64_custom_color(int kind) {
    if (!colorsLoaded)
        read_colors();
    return kind == G64_MODEL_GLOVE || kind == G64_MODEL_BALL ? custom[kind] & 0xFFFFFF : 0;
}
void g64_set_custom_color(int kind, unsigned rgb) {
    if (!colorsLoaded)
        read_colors();
    if (kind != G64_MODEL_GLOVE && kind != G64_MODEL_BALL)
        return;
    custom[kind] = G64_COLOR_SET | (rgb & 0xFFFFFF);
    save_colors();
    apply_colors();
}
/* Writes this machine's own choices, the name tags and the scorebug, into options.txt, and with withDelay the input
   delay too. Only they change: during a game the host's choices in this program may not be the ones saved. */
static void save_own_options(int withDelay) {
    /* The rest holds the folders of the pack and of the add-ons. */
    char path[1024], rest[(1 + ADDONS_MAX) * 1024 + 256] = "";
    int v[OPTION_NUMBERS] = {netplay_input_delay(), 0, 0, 0, 0, 0, 1, 1};
    FILE *f;
    options_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (f) {
        size_t n;
        read_option_numbers(f, v);
        n = fread(rest, 1, sizeof rest - 1, f);
        rest[n] = 0;
        fclose(f);
    } else {
        snprintf(rest, sizeof rest, "\n\n");
    }
    if (withDelay)
        v[0] = netplay_input_delay();
    v[6] = netplay_name_tags();
    v[7] = netplay_scorebug();
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%d %d %d %d %d %d %d %d\n%s", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], rest);
        fclose(f);
    }
}

void g64_set_name_tags(int on) {
    netplay_set_name_tags(on);
    save_own_options(0);
}

void g64_set_scorebug(int style) {
    netplay_set_scorebug(style);
    save_own_options(0);
}
void g64_set_player_name(const char *name) {
    netplay_set_name(name);
    g64_save_name();
}

/* The level packs that HOST GAME offers: each folder with a pack.txt in "packs" next to the program, in "packs" in
   the folder the program was started in, and the packs kept from hosts (in "packs" in the program's own folder). The
   name is the one in pack.txt. The pack itself is read only when it's chosen (netplay_set_pack). */
#define PACKS_MAX 128
/* Where a pack comes from: a folder next to the program or the command line, a download from a host, or a save of
   the Forge (a folder whose name starts with forge-). */
enum { FROM_FOLDER, FROM_DOWNLOAD, FROM_SAVE };
typedef struct {
    char dir[1024];
    char real[1100]; /* dir as real_path gives it: two paths to one folder are the same pack */
    char name[33];
    int level; /* the level that pack.txt names, or -1 */
    int start; /* the start= level of a pack of a script alone, or -1 */
    int from;
    int owned;          /* the pack lies directly in packsOwned: the player may delete it */
    int checked;        /* 0 not checked yet, 1 passed MODS's CHECK, -1 failed it */
    char check[16];     /* the check's short result: OK, or the failed check's name */
    char checkWhy[300]; /* why it failed */
    int gameData;       /* 1 the pack holds game data, 0 not, -1 it doesn't load, -2 not known yet */
    char about[240];    /* what the pack is, from its about.txt: shown on MODS for the highlighted pack */
    /* MODS shows the packs of one group as one bar (about.txt's group=). The pack's page has a bar named pick= that
       steps through the group's packs, each shown by its variant=. */
    char group[24], pick[24], variant[24];
    int startOnly; /* about.txt's levels=start: a pack of a script alone that plays only at its start= level */
    int players;   /* about.txt's players=: the fewest players it needs, or 0 */
    g64_pack_option opts[G64_PACK_OPTIONS]; /* the options its script declares (packopts.h) */
    int optValue[G64_PACK_OPTIONS];         /* the values the host has set for them */
} pack_entry;
static pack_entry packList[PACKS_MAX];
/* The packs folder in the program's folder for settings: downloads and the Forge's saves. The player owns the packs
   in it. */
static char packsOwned[1100];
static int packCount;
static int packChoice = -1; /* the chosen pack in packList, or -1 for none */
static int addon_at(int m);
/* The pack that was the choice before HOST GAME's CUSTOM turned NON-STOP on, by its folder, or "", and the LEVEL and
   BALLS bars then (custom_nonstop_step). */
static char nonstopBefore[1024];
static int nonstopBeforeLevel, nonstopBeforeBalls;
static int packLocal;       /* the chosen pack holds a level of the game: it is never sent to another player */

/* Reads a pack's name and level from its pack.txt. Returns 0 when the file has no name. */
/* A pack whose pack.txt names no level: a script alone, for the game's own levels. */
#define PACK_ALL_LEVELS (-2)

/* A pack's file read as lines, from its folder or from its archive (g64_pack_file). */
typedef struct {
    uint8_t *d;
    size_t n, at;
} pack_text;

static int pack_text_open(pack_text *t, const char *dir, const char *name, size_t max) {
    t->n = t->at = 0;
    t->d = g64_pack_file(dir, name, max, &t->n);
    return t->d != NULL;
}

/* As fgets: the next line with its line feed, cut to size - 1 bytes. NULL after the last. */
static char *pack_text_gets(char *line, int size, pack_text *t) {
    int k = 0;
    if (t->at >= t->n || size < 2)
        return NULL;
    while (t->at < t->n && k < size - 1) {
        char c = (char)t->d[t->at++];
        line[k++] = c;
        if (c == '\n')
            break;
    }
    line[k] = 0;
    return line;
}

static void pack_text_close(pack_text *t) {
    free(t->d);
    t->d = NULL;
}

static int read_pack_txt(const char *dir, char *name, size_t size, int *level, int *start) {
    char line[128];
    pack_text f;
    name[0] = 0;
    *level = PACK_ALL_LEVELS;
    *start = -1;
    if (!pack_text_open(&f, dir, "pack.txt", G64_PACK_MANIFEST_MAX)) {
        *level = -1;
        return 0;
    }
    while (pack_text_gets(line, sizeof line, &f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "name=", 5))
            snprintf(name, size, "%.32s", line + 5);
        else if (!strncmp(line, "level=", 6))
            *level = atoi(line + 6);
        else if (!strncmp(line, "start=", 6))
            *start = atoi(line + 6);
    }
    pack_text_close(&f);
    return name[0] != 0;
}

/* 1 for a text that the game's fonts draw as nothing: only spaces, or characters they lack. */
static int blank(const char *text) {
    for (; *text; text++)
        if (*text != ' ' && G64TitleDrawable(*text))
            return 0;
    return 1;
}

/* A pack's about.txt: a few sentences that say what it is, and lines of key=value for the menu: group=, pick= and
   variant=. It stays on this machine: it isn't part of the pack that a host sends, nor of its hash. The sentences'
   lines are joined with spaces. */
static void read_about(const char *dir, pack_entry *e) {
    char line[256];
    size_t n = 0, size = sizeof e->about;
    pack_text f;
    e->about[0] = e->group[0] = e->pick[0] = e->variant[0] = 0;
    e->startOnly = e->players = 0;
    if (!pack_text_open(&f, dir, "about.txt", G64_PACK_ABOUT_MAX))
        return;
    while (pack_text_gets(line, sizeof line, &f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0])
            continue;
        if (!strncmp(line, "group=", 6))
            snprintf(e->group, sizeof e->group, "%.23s", line + 6);
        else if (!strncmp(line, "pick=", 5))
            snprintf(e->pick, sizeof e->pick, "%.23s", line + 5);
        else if (!strncmp(line, "variant=", 8))
            snprintf(e->variant, sizeof e->variant, "%.23s", line + 8);
        else if (!strcmp(line, "levels=start"))
            e->startOnly = 1;
        else if (!strncmp(line, "players=", 8)) {
            e->players = atoi(line + 8);
            if (e->players < 0 || e->players > 16)
                e->players = 0;
        }
        else if (n + 1 < size) {
            n += (size_t)snprintf(e->about + n, size - n, "%s%s", n ? " " : "", line);
            if (n >= size)
                n = size - 1;
        }
    }
    pack_text_close(&f);
}

/* The options that a pack's script declares, and their values: the defaults, then the ones the player set
   (mod-options.txt in the program's folder for settings, a line of the pack's name, the option's number and its
   value, separated by tabs). */
static void options_file(char *path, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(path, size, "%smod-options.txt", pref ? pref : "");
    SDL_free(pref);
}

static void read_options(const char *dir, pack_entry *e) {
    char path[1100], line[128];
    static char script[256 * 1024];
    size_t got = 0;
    int k;
    FILE *f;
    {
        size_t n = 0;
        uint8_t *s = g64_pack_file(dir, "script.lua", sizeof script, &n);
        if (s) {
            memcpy(script, s, n);
            got = n;
            free(s);
        }
    }
    g64_pack_options(script, got, e->opts);
    for (k = 0; k < G64_PACK_OPTIONS; k++)
        e->optValue[k] = e->opts[k].def;
    options_file(path, sizeof path);
    f = u8_fopen(path, "r");
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, '\t'), *tab2;
        if (!tab)
            continue;
        *tab = 0;
        tab2 = strchr(tab + 1, '\t');
        if (!tab2 || strcmp(line, e->name) != 0)
            continue;
        k = atoi(tab + 1);
        if (k >= 0 && k < G64_PACK_OPTIONS && e->opts[k].set)
            e->optValue[k] = g64_pack_option_clamp(&e->opts[k], atoi(tab2 + 1));
    }
    fclose(f);
}

/* Writes every pack's values that differ from its defaults, and keeps the lines of packs that aren't listed now. */
static void save_mod_options(void) {
    char path[1100], line[128], kept[4096];
    size_t keptLen = 0;
    int i, k;
    FILE *f;
    options_file(path, sizeof path);
    kept[0] = 0;
    f = u8_fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char name[128];
            int listed = 0;
            snprintf(name, sizeof name, "%s", line);
            name[strcspn(name, "\t")] = 0;
            for (i = 0; i < packCount && !listed; i++)
                listed = !strcmp(packList[i].name, name);
            if (!listed && strchr(line, '\t') && keptLen + strlen(line) + 2 < sizeof kept) {
                keptLen += (size_t)snprintf(kept + keptLen, sizeof kept - keptLen, "%s%s", line,
                                            line[strlen(line) - 1] == '\n' ? "" : "\n");
            }
        }
        fclose(f);
    }
    f = u8_fopen(path, "w");
    if (!f)
        return;
    fputs(kept, f);
    for (i = 0; i < packCount; i++)
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (packList[i].opts[k].set && packList[i].optValue[k] != packList[i].opts[k].def)
                fprintf(f, "%s\t%d\t%d\n", packList[i].name, k, packList[i].optValue[k]);
    fclose(f);
}

/* A folder's or a file's full path, the same for every way to write it. A path that doesn't exist stays as it is. */
static void real_path(const char *path, char *out, size_t size) {
#ifdef _WIN32
    wchar_t w[U8_WIDE_MAX], full[U8_WIDE_MAX], *c;
    if (u8_wide(path, w, U8_WIDE_MAX) && _wfullpath(full, w, U8_WIDE_MAX)) {
        /* Windows takes a name in capitals and in small letters as the same. */
        for (c = full; *c; c++)
            *c = (wchar_t)towlower(*c);
        if (WideCharToMultiByte(65001u, 0ul, full, -1, out, (int)size, NULL, NULL) > 0)
            return;
    }
    snprintf(out, size, "%s", path);
#else
    char *full = realpath(path, NULL);
    snprintf(out, size, "%s", full ? full : path);
    free(full);
#endif
}

/* A pack by its folder, as its number in packList, or -1 when it isn't listed. */
static int pack_by_dir(const char *dir) {
    char real[sizeof packList[0].real];
    int i;
    for (i = 0; i < packCount; i++)
        if (!strcmp(packList[i].dir, dir))
            return i;
    if (!dir[0])
        return -1;
    real_path(dir, real, sizeof real);
    for (i = 0; i < packCount; i++)
        if (!strcmp(packList[i].real, real))
            return i;
    return -1;
}

static void add_pack(const char *dir, const char *name, int level, int start, int from) {
    pack_entry *e;
    if (packCount >= PACKS_MAX || pack_by_dir(dir) >= 0)
        return;
    e = &packList[packCount];
    memset(e, 0, sizeof *e);
    snprintf(e->dir, sizeof e->dir, "%s", dir);
    real_path(dir, e->real, sizeof e->real);
    snprintf(e->name, sizeof e->name, "%s", name);
    /* A name that draws as nothing would be an empty bar: the folder's name shows in its place. */
    if (blank(name)) {
        const char *base = strrchr(dir, '/');
        snprintf(e->name, sizeof e->name, "%.32s", base ? base + 1 : dir);
    }
    e->level = level;
    e->start = level == PACK_ALL_LEVELS && start >= 0 && start < NETPLAY_HOST_LEVELS ? start : -1;
    e->from = from;
    e->owned = g64_pack_owned_name(packsOwned, dir) != NULL;
    read_about(dir, e);
    read_options(dir, e);
    e->gameData = -2;
    packCount++;
}

static int by_dir(const void *a, const void *b) {
    return strcmp(((const pack_entry *)a)->dir, ((const pack_entry *)b)->dir);
}

/* The packs in a folder, in the order of their folders' names. In the program's folder for settings (pref 1), a pack
   is a download, or a save of the Forge. */
static void scan_packs(const char *base, int pref) {
    u8_dir d;
    const char *e;
    int first = packCount;
    if (u8_opendir(&d, base) != 0)
        return;
    while ((e = u8_readdir(&d)) != NULL) {
        char dir[1024], name[33];
        int level, start;
        if (e[0] == '.')
            continue;
        snprintf(dir, sizeof dir, "%s/%s", base, e);
        if (read_pack_txt(dir, name, sizeof name, &level, &start))
            add_pack(dir, name, level, start, !pref ? FROM_FOLDER : !strncmp(e, "forge-", 6) ? FROM_SAVE : FROM_DOWNLOAD);
    }
    u8_closedir(&d);
    qsort(packList + first, (size_t)(packCount - first), sizeof packList[0], by_dir);
}

/* Lists the packs again from their folders. The pack loaded now (--pack, or the choice) comes first. Returns its
   number in the list, or -1. */
static int list_packs(void) {
    char *base = SDL_GetBasePath(), *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    char dir[1100];
    int loaded = -1;
    packCount = 0;
    packsOwned[0] = 0;
    if (pref)
        snprintf(packsOwned, sizeof packsOwned, "%spacks", pref);
    if (netplay_pack_dir()[0]) {
        char name[33];
        int level, start;
        const char *owned = g64_pack_owned_name(packsOwned, netplay_pack_dir());
        read_pack_txt(netplay_pack_dir(), name, sizeof name, &level, &start);
        /* A download or a save of the Forge keeps where it comes from when it is the choice. */
        add_pack(netplay_pack_dir(), netplay_pack_name(), level, start,
                 !owned ? FROM_FOLDER : !strncmp(owned, "forge-", 6) ? FROM_SAVE : FROM_DOWNLOAD);
        loaded = 0;
    }
    if (base) {
        snprintf(dir, sizeof dir, "%spacks", base);
        scan_packs(dir, 0);
        SDL_free(base);
    }
    scan_packs("packs", 0);
    if (pref) {
        snprintf(dir, sizeof dir, "%spacks", pref);
        scan_packs(dir, 1);
        SDL_free(pref);
    }
    return loaded;
}

/* The start screen's LEVEL and BALLS for pack m, the one just loaded, or -1 for none: the pack's own level or its
   start= level, and Non-stop's SHARED balls, or else the host's own. The host can change both after. */
static void pack_rules(int m) {
    int level = ownLevel, balls = ownBalls;
    if (m >= 0 && nonstopBefore[0] && !strcmp(packList[m].dir, nonstopBefore)) {
        /* CUSTOM's NON-STOP goes back to the pack from before it, with the bars as they were. */
        level = nonstopBeforeLevel;
        balls = nonstopBeforeBalls;
        nonstopBefore[0] = 0;
    } else if (m >= 0) {
        if (netplay_pack_start() >= 0)
            level = netplay_pack_start();
        /* The LEVEL bar doesn't have every level that a pack may name. */
        else if (netplay_pack_level() >= 0 && netplay_pack_level() < NETPLAY_HOST_LEVELS)
            level = netplay_pack_level();
        if (netplay_pack_nonstop())
            balls = 1;
    }
    netplay_set_host_level(level);
    netplay_set_any_ball(balls);
}

/* The host changed LEVEL or BALLS by hand: the value is the host's own. */
static void own_rules(int levelChanged) {
    if (levelChanged)
        ownLevel = nonstopBeforeLevel = netplay_host_level();
    else
        ownBalls = nonstopBeforeBalls = netplay_host_any_ball();
}

/* The add-on that a game alone plays as its pack (start_single), by its folder, or empty. That game takes the other
   add-ons. */
static char addonAlone[1024];

/* The add-ons for the next game, in their order. Returns how many. */
static int addons_given(const char *dirs[ADDONS_MAX]) {
    int i, n = 0;
    for (i = 0; i < addonSelCount; i++)
        if (strcmp(addonSel[i], addonAlone) != 0)
            dirs[n++] = addonSel[i];
    return n;
}

/* Gives the online program the add-ons. When the packs can't play together, the add-on added last goes, and the reason
   is in err. */
static int give_addons(char *err, size_t errSize) {
    const char *dirs[ADDONS_MAX];
    int i, r;
    r = netplay_set_addons(dirs, addons_given(dirs), err, errSize);
    if (r != 0) {
        char again[300];
        if (addonSelCount > 0)
            addonSelCount--;
        netplay_set_addons(dirs, addons_given(dirs), again, sizeof again);
    }
    /* A test: G64_LAUNCHER_LOG=1 prints the add-ons. */
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen add-ons:");
        for (i = 0; i < netplay_addon_count(); i++)
            printf(" %s;", netplay_addon_name(i));
        printf("\n");
        fflush(stdout);
    }
    return r;
}

/* Takes out the add-ons whose packs aren't listed any more. Returns 1 when one went. */
static int drop_gone_addons(void) {
    int i, n = 0, m, gone;
    for (i = 0; i < addonSelCount; i++) {
        m = pack_by_dir(addonSel[i]);
        if (m >= 0)
            snprintf(addonSel[n++], sizeof addonSel[0], "%s", packList[m].dir);
    }
    gone = n < addonSelCount;
    addonSelCount = n;
    return gone;
}

/* Lists the packs again during the start screen: after a delete, and when a page with packs opens. A save of the
   level editor or a download shows without a restart. The choice and the checks' results stay with their packs. A
   chosen pack or an add-on whose folder is gone no longer plays. */
static void refresh_packs(void) {
    static pack_entry old[PACKS_MAX];
    char chosen[1024];
    int oldCount = packCount, i, j;
    memcpy(old, packList, sizeof old);
    snprintf(chosen, sizeof chosen, "%s", packChoice >= 0 ? packList[packChoice].dir : "");
    list_packs();
    packChoice = pack_by_dir(chosen);
    for (i = 0; i < packCount; i++)
        for (j = 0; j < oldCount; j++)
            if (!strcmp(old[j].real, packList[i].real)) {
                packList[i].checked = old[j].checked;
                packList[i].gameData = old[j].gameData;
                snprintf(packList[i].check, sizeof packList[i].check, "%s", old[j].check);
                snprintf(packList[i].checkWhy, sizeof packList[i].checkWhy, "%s", old[j].checkWhy);
            }
    if (chosen[0] && packChoice < 0) {
        char err[200];
        netplay_set_pack(NULL, err, sizeof err);
        savedPack[0] = 0;
        pack_rules(-1);
    }
    /* A session that waits keeps its packs. */
    if (!netplay_lobby_host() && drop_gone_addons()) {
        char err[300];
        give_addons(err, sizeof err);
    }
}

static void find_packs(void) {
    static int visited;
    char err[300];
    /* A pack from the command line (--pack) comes first, and is the choice. */
    packChoice = list_packs();
    /* Else the pack chosen last time, when it's still there and still loads. */
    if (packChoice < 0 && savedPack[0]) {
        int m = pack_by_dir(savedPack);
        if (m >= 0 && netplay_set_pack(packList[m].dir, err, sizeof err) == 0) {
            packChoice = m;
            snprintf(savedPack, sizeof savedPack, "%s", packList[m].dir);
        }
    }
    /* The add-ons from last time that are still there, unless the command line gives its own (--add-pack). */
    if (!visited && netplay_addon_count() > 0)
        addonSelCount = 0;
    visited = 1;
    addonAlone[0] = 0;
    if (drop_gone_addons() || addonSelCount > 0)
        give_addons(err, sizeof err);
    if (ownLevel < 0) {
        ownLevel = netplay_host_level();
        ownBalls = netplay_host_any_ball();
    }
}

/* The colors a custom choice steps through, for the glove and for the ball. */
typedef struct {
    const char *name;
    unsigned rgb;
} named_color;
static const named_color shades[] = {
    {"WHITE", 0xFFFFFF},  {"GRAY", 0x909090},     {"SLATE", 0x3A3A44}, {"BLACK", 0x000000},  {"RED", 0xFF4040},
    {"DARK RED", 0x8C1A1A}, {"ORANGE", 0xFFA040}, {"YELLOW", 0xFFE040}, {"LIME", 0xA0FF40},  {"GREEN", 0x40C040},
    {"TEAL", 0x40C0A0},   {"CYAN", 0x60FFFF},     {"SKY", 0x60A0FF},   {"BLUE", 0x4060FF},   {"PURPLE", 0xC070FF},
    {"PINK", 0xFF80C0},   {"BROWN", 0x8C5A2A},
};
#define SHADES ((int)(sizeof shades / sizeof shades[0]))

/* The shade of a custom color, or -1 when the saved color is none of them. */
static int shade_of(unsigned c) {
    int i;
    for (i = 0; i < SHADES; i++)
        if (shades[i].rgb == (c & 0xFFFFFF))
            return i;
    return -1;
}

int g64_shade_count(void) { return SHADES; }
const char *g64_shade_name(int i) { return i >= 0 && i < SHADES ? shades[i].name : "SAVED"; }
unsigned g64_shade_rgb(int i) { return i >= 0 && i < SHADES ? shades[i].rgb : 0xFFFFFF; }
int g64_shade_of(unsigned rgb) { return shade_of(rgb); }

static void step_shade(unsigned *c, int d) {
    int i = shade_of(*c);
    i = i < 0 ? 0 : (i + d + SHADES) % SHADES;
    *c = G64_COLOR_SET | shades[i].rgb;
}

/* The page that the start screen shows. The first page leads to SINGLEPLAYER, MULTIPLAYER, LEVEL EDITOR, SETTINGS and
   MODS. MULTIPLAYER leads to HOST GAME and JOIN GAME, SETTINGS to PLAYER, CAMERA and ONLINE, LEVEL EDITOR to EDIT
   LEVEL, EDIT PACK and MY LEVELS. SINGLEPLAYER leads to PRACTICE, CUSTOM, ARCHIPELAGO and OPTIONS, and starts
   STUDIO. HOST GAME leads to CUSTOM too. PRACTICE's LEVEL SELECT and CHEATS, and SINGLEPLAYER's CUSTOM's PLAY, lead
   to SAVE FILE and then to the levels, LOAD PACK to the packs. OPTIONS leads to solo's own settings in
   two pages, GAME and CHEATS. MODS leads to each pack's own page. PLAY on a pack's page and a pack on LOAD PACK lead to
   the pack's levels when the pack is a script alone. */
enum {
    PAGE_MAIN, PAGE_HOST, PAGE_JOIN, PAGE_WAIT, PAGE_SINGLE, PAGE_MULTI, PAGE_EDITOR, PAGE_SETTINGS, PAGE_MODS,
    PAGE_PLAYER, PAGE_CAMERA, PAGE_ONLINE, PAGE_LEVELS, PAGE_PACKS, PAGE_SAVES, PAGE_FILES, PAGE_PLAY, PAGE_LOAD,
    PAGE_MOD, PAGE_PACK_LEVELS, PAGE_AP, PAGE_SOLO_OPTIONS, PAGE_SOLO_GAME, PAGE_SOLO_CHEATS, PAGE_PRACTICE,
    /* Glod's tournament (packs-extra/glod): the slots, a new slot's name, the garage, the parts, one part line,
       the junkyard and a race's results. */
    PAGE_GLOD, PAGE_GLOD_NEW, PAGE_GLOD_GARAGE, PAGE_GLOD_PARTS, PAGE_GLOD_LINE, PAGE_GLOD_JUNK, PAGE_GLOD_RESULT,
    /* A slot's modes, and a race's choices outside the tournament. */
    PAGE_GLOD_MODES, PAGE_GLOD_SETUP,
    /* A slot's codes and its cheats. */
    PAGE_GLOD_CODE, PAGE_GLOD_CHEATS,
    /* HOST GAME's pack's options. */
    PAGE_HOST_OPTIONS,
    /* SINGLEPLAYER's and HOST GAME's CUSTOM (g64custompage.h). */
    PAGE_CUSTOM,
    /* MODS's SWAPS: the swap packs, and one swap pack's page (src/client/swaps.h). */
    PAGE_SWAPS, PAGE_SWAP,
    /* SETTINGS's APPEARANCE: PLAYER, the menu's style and the pause menu's style. */
    PAGE_APPEARANCE,
};
/* What a row does. */
enum {
    R_HOST_PAGE, R_JOIN_PAGE, R_QUIT,
    R_SINGLE_PAGE, R_MULTI_PAGE, R_EDITOR_PAGE, R_SETTINGS_PAGE, R_MODS_PAGE, R_PLAYER_PAGE, R_CAMERA_PAGE,
    R_ONLINE_PAGE, R_CONTROLS, R_PICTURE, R_SOUND, R_MOD, R_GRAY,
    R_PLAYERS, R_BALL_CONTROLS, R_ANY_BALL, R_ANY_WORLD, R_LEVEL, R_LISTED, R_TITLE, R_PACK, R_HOST, R_HOST_OPTIONS, R_TRY,
    R_CODE, R_JOIN, R_ROOM, R_ROOM_NONE,
    R_NAME, R_GLOVE_MODEL, R_BALL_MODEL, R_COLORS, R_GLOVE, R_BALL, R_DELAY, R_SENSITIVITY, R_FREE_CAMERA, R_INVERT_Y, R_VR, R_VR_TURN, R_VR_SCALE, R_TAGS,
    R_COPY, R_START_NOW, R_CANCEL, R_PACK_YES, R_PACK_NO, R_LEAVE_YES, R_LEAVE_NO,
    R_CANVAS, R_LEVELS_PAGE, R_PACKS_PAGE, R_SAVES_PAGE, R_EDIT_LEVEL, R_EDIT_PACK,
    R_CONTINUE, R_NEW_GAME, R_LEVEL_SELECT, R_CHEATS, R_LOAD_PAGE, R_FILE, R_PLAY_LEVEL, R_LOAD_PACK,
    R_AP_PAGE, R_AP_SERVER, R_AP_SLOT, R_AP_PASSWORD, R_AP_CONNECT, R_AP_INTRO, R_AP_TIP,
    R_MOD_PICK, R_MOD_OPTION, R_MOD_CHOOSE, R_MOD_ADD, R_MOD_PLAY, R_MOD_EDIT, R_MOD_CHECK, R_MOD_DELETE, R_DELETE_YES, R_DELETE_NO, R_PACK_LEVEL,
    /* The settings that only the pause menu shows (g64settings.h). */
    R_SCOREBUG, R_PAUSE_STYLE, R_FULLSCREEN, R_VSYNC, R_MAX_FPS, R_RENDER_SCALE, R_MSAA, R_TEX_FILTER, R_WIDESCREEN, R_VOLUME,
    R_MUSIC_VOLUME, R_EFFECTS_VOLUME, R_MENU_MUSIC, R_MUTE_UNFOCUSED, R_KEYBOARD, R_CONTROLLER, R_STICK_DEAD,
    R_STICK_RANGE,
    /* SINGLEPLAYER's OPTIONS: solo's own settings (settings.ini's [solo]). Every one is off in the console's game. */
    R_SOLO_EASY_BALL, R_SOLO_BALLWORLD, R_SOLO_CAMERA_FOLLOW, R_SOLO_CHOSIS, R_SOLO_MODELS, R_SOLO_PAUSE_CHEATS,
    R_SOLO_INFINITE_LIVES, R_SOLO_INFINITE_HEALTH, R_SOLO_UNLOCK_ALL, R_SOLO_LEVEL_SELECT, R_SOLO_FREE_CAMERA,
    R_SOLO_RECORD_INPUT, R_SOLO_SKIP_BOOT,
    R_OPTIONS_PAGE,
    /* MODS's SWAPS, a swap pack's bar, and its page's bars. */
    R_SWAPS_PAGE, R_SWAP, R_SWAP_USE, R_SWAP_UP, R_SWAP_DOWN,
    /* OPTIONS leads to its two pages: GAME (how solo plays) and CHEATS (the cheats held on). */
    R_SOLO_GAME_PAGE, R_SOLO_CHEATS_PAGE,
    /* SINGLEPLAYER's PRACTICE: the one-player sessions with practice's tools (docs/console-faithful.md, milestone 8). */
    R_PRACTICE_PAGE,
    /* SINGLEPLAYER's STUDIO: the game with the studio's tools (docs/console-faithful.md, milestone 9). */
    R_STUDIO,
    /* SETTINGS's APPEARANCE, and the start screen's menu style there (g64title.h). */
    R_APPEARANCE_PAGE, R_MENU_STYLE,
    /* APPEARANCE's CHRISTMAS: the custom option of every game this player starts (g64xmas.h). */
    R_CHRISTMAS,
    /* Solo's console options (docs/console-faithful.md, milestone 2). Each one's console value comes first. */
    R_CONSOLE_SHORT_TAPS, R_CONSOLE_STICK, R_CONSOLE_BLEND, R_CONSOLE_SOUND, R_CONSOLE_PICTURE,
    /* Glod's tournament. */
    R_GLOD_PAGE, R_GLOD_SLOT, R_GLOD_NAME, R_GLOD_CREATE, R_GLOD_DELETE, R_GLOD_RACE, R_GLOD_DIFF, R_GLOD_CIRCUIT,
    R_GLOD_SPLIT, R_GLOD_RACER, R_GLOD_PARTS, R_GLOD_JUNK, R_GLOD_HELPERS, R_GLOD_LINE, R_GLOD_BUY, R_GLOD_SELL,
    R_GLOD_REPAIR, R_GLOD_JUNK_PART, R_GLOD_NEXT, R_GLOD_MODE, R_GLOD_TRACK, R_GLOD_FREE_RACER, R_GLOD_LAPS,
    R_GLOD_BOTS, R_GLOD_FREE_DIFF, R_GLOD_REVERSE, R_GLOD_STOCK, R_GLOD_GO,
    R_GLOD_CODES, R_GLOD_CODE, R_GLOD_CODE_OK, R_GLOD_CHEATS, R_GLOD_CHEAT, R_GLOD_MIRROR, R_GLOD_AUTO,
    /* CUSTOM (g64custompage.h): the page, an option (its number in room), ADVANCED, NON-STOP, DEFAULTS and PLAY. */
    R_CUSTOM_PAGE, R_CUSTOM_OPT, R_CUSTOM_ADVANCED, R_CUSTOM_NONSTOP, R_CUSTOM_DEFAULTS, R_CUSTOM_PLAY,
    /* The updater (src/update/update.h): the first page's UPDATE, and ONLINE's CHECK FOR UPDATES. */
    R_UPDATE, R_UPDATE_CHECK,
};

/* Each console option's setting, label and two values (the value for 0, then for 1), from R_CONSOLE_SHORT_TAPS on. */
static const struct {
    int setting;
    const char *label, *off, *on;
} consoleRows[] = {
    {PORT_SET_SOLO_SHORT_TAPS, "SHORT TAPS", "NO", "YES"},
    {PORT_SET_SOLO_ROUND_STICK, "STICK", "OCTAGON", "ROUND"},
    {PORT_SET_SOLO_BLEND, "BLEND FRAMES", "NO", "YES"},
    {PORT_SET_SOLO_LONG_SOUND, "SOUND DELAY", "SHORT", "LONG"},
    {PORT_SET_CONSOLE_PICTURE, "CONSOLE PICTURE", "NO", "YES"},
};
static_assert(sizeof consoleRows / sizeof consoleRows[0] == R_CONSOLE_PICTURE - R_CONSOLE_SHORT_TAPS + 1,
              "a setting and a label for each console row");

/* The PORT_SET_ number of each yes-or-no row of SINGLEPLAYER's OPTIONS, from R_SOLO_EASY_BALL on (0 for CAMERA
   FOLLOW, which has its own steps). */
static const int soloSettings[] = {
    PORT_SET_SOLO_EASY_BALL,      PORT_SET_SOLO_BALLWORLD,     0,
    PORT_SET_SOLO_CHOSIS,         PORT_SET_SOLO_MODELS,        PORT_SET_SOLO_PAUSE_CHEATS,
    PORT_SET_SOLO_INFINITE_LIVES, PORT_SET_SOLO_INFINITE_HEALTH, PORT_SET_SOLO_UNLOCK_ALL,
    PORT_SET_SOLO_LEVEL_SELECT,   PORT_SET_SOLO_FREE_CAMERA,   PORT_SET_SOLO_RECORD_INPUT,
    PORT_SET_SOLO_SKIP_BOOT,
};
static const char *const soloLabels[] = {
    "EASY BALL",      "BALLWORLD",       "CAMERA FOLLOW", "CHOSIS",      "MY GLOVE AND BALL",  "PAUSE CHEAT LIST",
    "INFINITE LIVES", "INFINITE HEALTH", "UNLOCK ALL LEVELS", "LEVEL SELECT CHEAT", "SOLO FREE CAMERA", "RECORD INPUT",
    "SKIP TITLE",
};
static_assert(sizeof soloSettings / sizeof soloSettings[0] == R_SOLO_SKIP_BOOT - R_SOLO_EASY_BALL + 1 &&
                  sizeof soloLabels / sizeof soloLabels[0] == R_SOLO_SKIP_BOOT - R_SOLO_EASY_BALL + 1,
              "a setting and a label for each OPTIONS row");

/* The settings' rows that the start screen and the pause menu share (g64settings.h). Each row is built in one place,
   and each change is made in one place: g64_setting_change. */
static_assert(G64_SETTING_OFF == G64_TITLE_OFF && G64_SETTING_ARROWS == G64_TITLE_ARROWS &&
                  G64_SETTING_TEXT == G64_TITLE_TEXT,
              "the settings' flags are the start screen's");
static void save_own_options(int withDelay);

const char *g64_settings_label(int section) {
    static const char *const names[G64_SETTINGS_SECTIONS] = {"Graphics", "Audio", "Controls", "Player", "Appearance"};
    if (section == G64_SETTINGS_APPEARANCE_PAUSE)
        return "Pause menu";
    if (section == G64_SETTINGS_APPEARANCE_LOOK)
        return "Glove and ball";
    return section >= 0 && section < G64_SETTINGS_SECTIONS ? names[section] : "";
}

/* The frame rate limit's steps, with 0 for no limit after the last. */
static const int fpsSteps[] = {30, 60, 120, 144, 240, 0};
#define FPS_STEPS ((int)(sizeof fpsSteps / sizeof fpsSteps[0]))
/* The basketball scorebug's styles in the list's order (netplay_set_scorebug's numbers), as the Player window has them. */
static const int bugStyles[5] = {1, 2, 3, 4, 0};
static const char *const bugNames[5] = {"CORNER", "BAR", "ARCADE", "RETRO", "OFF"};
static int bug_index(void) {
    int i;
    for (i = 0; i < 5; i++)
        if (bugStyles[i] == netplay_scorebug())
            return i;
    return 0;
}
/* The anti-aliasing levels that this GPU can draw. */
static const int msaaLevels[] = {0, 2, 4, 8};
static int msaa_usable(int i) {
    return msaaLevels[i] == 0 || msaaLevels[i] <= gfx_max_samples();
}

/* An Archipelago run's start: 1 keeps the castle intro, 1 keeps Mr Tip's first tip (archipelago.txt). */
static int apKeepIntro, apKeepTip;
static void save_ap_fields(void);

/* One row of a list, by its R_ number. Returns 0 when the row isn't shown now. */
static int setting_row(int list, int id, G64SettingRow *r) {
    char *v = r->value;
    size_t n = sizeof r->value;
    r->id = id;
    r->flags = G64_SETTING_ARROWS;
    v[0] = 0;
    switch (id) {
    case R_NAME:
        r->label = "NAME";
        if (list == G64_SETTINGS_TITLE_PLAYER) {
            snprintf(v, n, "%s", nameText);
            r->flags = G64_SETTING_TEXT;
        } else {
            /* With no name chosen, the name that the other players see. */
            snprintf(v, n, "%s", netplay_name()[0] ? netplay_name() : netplay_display_name(netplay_me()));
            r->flags = G64_SETTING_WINDOW;
        }
        return 1;
    case R_GLOVE_MODEL:
        r->label = "GLOVE MODEL";
        snprintf(v, n, "%s", G64ModelLabel(G64_MODEL_GLOVE, model_of(G64_MODEL_GLOVE)));
        /* The palette that fixes the model leaves no choice. */
        if (choice < CUSTOM && palettes[choice].model != NULL)
            r->flags = G64_SETTING_OFF;
        return 1;
    case R_BALL_MODEL:
        r->label = "BALL MODEL";
        snprintf(v, n, "%s", G64ModelLabel(G64_MODEL_BALL, model_of(G64_MODEL_BALL)));
        return 1;
    case R_COLORS:
        r->label = "COLORS";
        snprintf(v, n, "%s", choice == CUSTOM ? "CUSTOM" : palettes[choice].name);
        return 1;
    case R_GLOVE:
    case R_BALL: {
        int s = shade_of(custom[id == R_GLOVE ? 0 : 1]);
        if (choice != CUSTOM)
            return 0;
        r->label = id == R_GLOVE ? "GLOVE COLOR" : "BALL COLOR";
        snprintf(v, n, "%s", s >= 0 ? shades[s].name : "SAVED");
        return 1;
    }
    case R_DELAY:
        r->label = "INPUT DELAY";
        snprintf(v, n, "%d", netplay_input_delay());
        return 1;
    case R_SENSITIVITY:
        r->label = "SENSITIVITY";
        snprintf(v, n, "%d", port_mouse_sensitivity());
        return 1;
    case R_FREE_CAMERA:
        /* In Singleplayer's one-player sessions the row is solo's own (port_set_free_camera). */
        r->label = netplay_single() ? "SOLO FREE CAMERA" : "FREE CAMERA";
        snprintf(v, n, "%s", port_free_camera() ? "YES" : "NO");
        return 1;
    case R_INVERT_Y:
        r->label = "INVERT Y";
        snprintf(v, n, "%s", port_invert_y() ? "YES" : "NO");
        return 1;
    case R_AP_INTRO:
        r->label = "CASTLE INTRO";
        snprintf(v, n, "%s", apKeepIntro ? "YES" : "NO");
        return 1;
    case R_AP_TIP:
        r->label = "FIRST TIP";
        snprintf(v, n, "%s", apKeepTip ? "YES" : "NO");
        return 1;
    case R_VR:
        /* VR in a headset (docs/vr.md): on, each game starts it, as --vr does. */
        r->label = "VR";
        snprintf(v, n, "%s", port_vr() ? "YES" : "NO");
        return 1;
    case R_VR_TURN:
        r->label = "VR TURN";
        snprintf(v, n, "%s", port_vr_turn() ? "SMOOTH" : "SNAP");
        return 1;
    case R_VR_SCALE:
        r->label = "VR SCALE";
        snprintf(v, n, "%s", port_vr_scale() == 0 ? "SMALL" : port_vr_scale() == 2 ? "TALL" : "HUMAN");
        return 1;
    case R_UPDATE_CHECK:
        r->label = "CHECK FOR UPDATES";
        snprintf(v, n, "%s", port_setting(PORT_SET_UPDATE_CHECK) ? "YES" : "NO");
        return 1;
    case R_TAGS:
        r->label = "NAME TAGS";
        snprintf(v, n, "%s", netplay_name_tags() ? "YES" : "NO");
        return 1;
    case R_SCOREBUG:
        r->label = "SCOREBUG";
        snprintf(v, n, "%s", bugNames[bug_index()]);
        return 1;
    case R_PAUSE_STYLE:
        r->label = "PAUSE MENU";
        snprintf(v, n, "%s", g64_pause_style_name(port_setting(PORT_SET_PAUSE_STYLE)));
        return 1;
    case R_CHRISTMAS:
        r->label = "CHRISTMAS";
        snprintf(v, n, "%s", port_setting(PORT_SET_CHRISTMAS) ? "ON" : "OFF");
        return 1;
    case R_MENU_STYLE: {
        static const char *const names[G64_TITLE_STYLES] = {"GLOVER", "LIST", "BANDS", "TILES", "WHEEL"};
        r->label = "MENU STYLE";
        r->flags = G64_SETTING_ARROWS;
        snprintf(v, n, "%s", names[port_setting(PORT_SET_MENU_STYLE) % G64_TITLE_STYLES]);
        return 1;
    }
    case R_FULLSCREEN:
        r->label = "FULL SCREEN";
        snprintf(v, n, "%s", port_fullscreen() ? "YES" : "NO");
        return 1;
    case R_VSYNC:
        r->label = "VSYNC";
        snprintf(v, n, "%s", port_setting(PORT_SET_VSYNC) ? "YES" : "NO");
        return 1;
    case R_MAX_FPS:
        r->label = "FRAME RATE LIMIT";
        if (port_setting(PORT_SET_MAX_FPS) > 0)
            snprintf(v, n, "%d", port_setting(PORT_SET_MAX_FPS));
        else
            snprintf(v, n, "UNLIMITED");
        return 1;
    case R_RENDER_SCALE:
        r->label = "RESOLUTION SCALE";
        snprintf(v, n, "%d", port_setting(PORT_SET_RENDER_SCALE));
        return 1;
    case R_MSAA:
        r->label = "ANTI-ALIASING";
        if (port_setting(PORT_SET_MSAA) > 0)
            snprintf(v, n, "%dX", port_setting(PORT_SET_MSAA));
        else
            snprintf(v, n, "OFF");
        return 1;
    case R_TEX_FILTER: {
        static const char *const names[3] = {"N64", "BILINEAR", "NEAREST"};
        int f = port_setting(PORT_SET_TEX_FILTER);
        r->label = "TEXTURE FILTERING";
        snprintf(v, n, "%s", names[f >= 0 && f < 3 ? f : 0]);
        return 1;
    }
    case R_WIDESCREEN: {
        static const char *const names[3] = {"OFF", "STRETCH", "EXTEND VIEW"};
        int w = port_setting(PORT_SET_WIDESCREEN);
        r->label = "WIDESCREEN";
        snprintf(v, n, "%s", names[w >= 0 && w < 3 ? w : 0]);
        return 1;
    }
    case R_VOLUME:
    case R_MUSIC_VOLUME:
    case R_EFFECTS_VOLUME:
        r->label = id == R_VOLUME ? "MASTER VOLUME" : id == R_MUSIC_VOLUME ? "MUSIC VOLUME" : "EFFECTS VOLUME";
        snprintf(v, n, "%d", port_setting(id == R_VOLUME         ? PORT_SET_VOLUME
                                          : id == R_MUSIC_VOLUME ? PORT_SET_MUSIC_VOLUME
                                                                 : PORT_SET_EFFECTS_VOLUME));
        return 1;
    case R_MENU_MUSIC:
        r->label = "MENU MUSIC";
        snprintf(v, n, "%s", port_menu_music() == 2 ? "OFF" : "ORIGINAL");
        return 1;
    case R_MUTE_UNFOCUSED:
        r->label = "MUTE UNFOCUSED";
        snprintf(v, n, "%s", port_setting(PORT_SET_MUTE_UNFOCUSED) ? "YES" : "NO");
        return 1;
    case R_KEYBOARD:
    case R_CONTROLLER:
        r->label = id == R_KEYBOARD ? "KEYBOARD" : "CONTROLLER";
        r->flags = G64_SETTING_WINDOW;
        return 1;
    case R_STICK_DEAD:
        r->label = "DEAD ZONE";
        snprintf(v, n, "%d", port_setting(PORT_SET_STICK_DEAD));
        return 1;
    case R_STICK_RANGE:
        r->label = "FULL TILT AT";
        snprintf(v, n, "%d", port_setting(PORT_SET_STICK_RANGE));
        return 1;
    case R_SOLO_CAMERA_FOLLOW:
        /* The speed in percent of the game's own. */
        r->label = soloLabels[id - R_SOLO_EASY_BALL];
        snprintf(v, n, "%d", port_setting(PORT_SET_SOLO_CAMERA_FOLLOW));
        return 1;
    default:
        if (id >= R_SOLO_EASY_BALL && id <= R_SOLO_SKIP_BOOT) {
            r->label = soloLabels[id - R_SOLO_EASY_BALL];
            snprintf(v, n, "%s", port_setting(soloSettings[id - R_SOLO_EASY_BALL]) ? "YES" : "NO");
            return 1;
        }
        if (id >= R_CONSOLE_SHORT_TAPS && id <= R_CONSOLE_PICTURE) {
            int k = id - R_CONSOLE_SHORT_TAPS;
            r->label = consoleRows[k].label;
            snprintf(v, n, "%s", port_setting(consoleRows[k].setting) ? consoleRows[k].on : consoleRows[k].off);
            return 1;
        }
        return 0;
    }
}

int g64_settings_rows(int list, G64SettingRow *rows, int max) {
    static const int graphics[] = {R_FULLSCREEN, R_VSYNC,      R_MAX_FPS,    R_RENDER_SCALE,
                                   R_MSAA,       R_TEX_FILTER, R_WIDESCREEN, R_CONSOLE_PICTURE};
    static const int titleConsole[] = {R_CONSOLE_SHORT_TAPS, R_CONSOLE_STICK, R_CONSOLE_BLEND, R_CONSOLE_SOUND,
                                       R_CONSOLE_PICTURE};
    static const int audio[] = {R_VOLUME, R_MUSIC_VOLUME, R_EFFECTS_VOLUME, R_MENU_MUSIC, R_MUTE_UNFOCUSED};
    static const int controls[] = {R_KEYBOARD, R_CONTROLLER, R_STICK_DEAD, R_STICK_RANGE};
    /* The pause menu's Player has the player's own settings; how the glove and the ball look is in Appearance. */
    static const int player[] = {R_NAME, R_SENSITIVITY, R_FREE_CAMERA, R_INVERT_Y, R_TAGS, R_SCOREBUG};
    static const int titlePlayer[] = {R_NAME, R_GLOVE_MODEL, R_BALL_MODEL, R_COLORS, R_GLOVE, R_BALL};
    static const int titleAppearance[] = {R_MENU_STYLE, R_PAUSE_STYLE, R_CHRISTMAS};
    static const int appearancePause[] = {R_PAUSE_STYLE};
    static const int appearanceLook[] = {R_GLOVE_MODEL, R_BALL_MODEL, R_COLORS, R_GLOVE, R_BALL};
    static const int titleCamera[] = {R_SENSITIVITY, R_FREE_CAMERA, R_INVERT_Y, R_VR, R_VR_TURN, R_VR_SCALE};
    static const int titleOnline[] = {R_DELAY, R_TAGS, R_UPDATE_CHECK};
    static const int titleSolo[] = {R_SOLO_SKIP_BOOT,       R_SOLO_EASY_BALL,      R_SOLO_BALLWORLD,
                                    R_SOLO_CAMERA_FOLLOW,   R_SOLO_CHOSIS,         R_SOLO_MODELS,
                                    R_SOLO_PAUSE_CHEATS,    R_SOLO_INFINITE_LIVES, R_SOLO_INFINITE_HEALTH,
                                    R_SOLO_UNLOCK_ALL,      R_SOLO_LEVEL_SELECT,   R_SOLO_FREE_CAMERA,
                                    R_SOLO_RECORD_INPUT};
    /* OPTIONS's two pages: GAME, how solo plays (with the console options last), and CHEATS, the cheats it holds
       on. */
    static const int titleSoloGame[] = {R_SOLO_SKIP_BOOT,     R_SOLO_EASY_BALL,     R_SOLO_BALLWORLD, R_SOLO_CAMERA_FOLLOW,
                                        R_SOLO_CHOSIS,        R_SOLO_MODELS,        R_SOLO_FREE_CAMERA, R_SOLO_RECORD_INPUT,
                                        R_CONSOLE_SHORT_TAPS, R_CONSOLE_STICK,      R_CONSOLE_BLEND,  R_CONSOLE_SOUND,
                                        R_CONSOLE_PICTURE};
    static const int titleSoloCheats[] = {R_SOLO_PAUSE_CHEATS, R_SOLO_INFINITE_LIVES, R_SOLO_INFINITE_HEALTH,
                                          R_SOLO_UNLOCK_ALL, R_SOLO_LEVEL_SELECT};
    static const struct {
        const int *ids;
        int count;
    } lists[] = {
        /* Appearance (G64_SETTINGS_APPEARANCE) holds lists, not rows: the pause menu shows its two lists. */
        {graphics, 8}, {audio, 5}, {controls, 4}, {player, 6}, {NULL, 0}, {titlePlayer, 6}, {titleCamera, 6},
        {titleOnline, 3}, {titleSolo, 13}, {appearancePause, 1}, {appearanceLook, 5}, {titleSoloGame, 13},
        {titleSoloCheats, 5}, {titleConsole, 5}, {titleAppearance, 3},
    };
    static_assert(G64_SETTINGS_TITLE_SOLO == 8 && G64_SETTINGS_APPEARANCE_LOOK == 10 &&
                      G64_SETTINGS_TITLE_SOLO_CHEATS == 12 && G64_SETTINGS_TITLE_CONSOLE == 13 &&
                      G64_SETTINGS_TITLE_APPEARANCE == 14,
                  "a list for each number");
    int i, n = 0;
    if (list < 0 || list >= (int)(sizeof lists / sizeof lists[0]))
        return 0;
    if (!colorsLoaded)
        read_colors();
    for (i = 0; i < lists[list].count && n < max; i++)
        if (setting_row(list, lists[list].ids[i], &rows[n]))
            n++;
    return n;
}

/* A number that steps by step between min and max, from a value that may lie between the steps. */
static int step_number(int value, int change, int step, int min, int max) {
    int v = change > 0 ? (value / step + 1) * step : ((value + step - 1) / step - 1) * step;
    return v < min ? min : v > max ? max : v;
}

void g64_setting_change(int id, int change) {
    if (!colorsLoaded)
        read_colors();
    change = change < 0 ? -1 : 1;
    switch (id) {
    case R_COLORS:
        choice = (choice + change + CUSTOM + 1) % (CUSTOM + 1);
        apply_colors();
        save_colors();
        break;
    case R_GLOVE_MODEL:
    case R_BALL_MODEL: {
        int kind = id == R_GLOVE_MODEL ? G64_MODEL_GLOVE : G64_MODEL_BALL, n = G64ModelCount(kind);
        if (kind == G64_MODEL_GLOVE && choice < CUSTOM && palettes[choice].model != NULL)
            break;
        models[kind] = (model_of(kind) + change + n) % n;
        apply_colors();
        save_colors();
        break;
    }
    case R_GLOVE:
    case R_BALL:
        step_shade(&custom[id == R_GLOVE ? 0 : 1], change);
        apply_colors();
        save_colors();
        break;
    case R_DELAY: {
        int d = netplay_input_delay() + change;
        netplay_set_input_delay(d < 0 ? 0 : d > 8 ? 8 : d);
        save_own_options(1);
        break;
    }
    case R_SENSITIVITY:
        port_set_mouse_sensitivity(port_mouse_sensitivity() + change);
        break;
    case R_FREE_CAMERA:
        port_set_free_camera(!port_free_camera());
        break;
    case R_AP_INTRO:
        apKeepIntro = !apKeepIntro;
        save_ap_fields();
        break;
    case R_AP_TIP:
        apKeepTip = !apKeepTip;
        save_ap_fields();
        break;
    case R_INVERT_Y:
        port_set_invert_y(!port_invert_y());
        break;
    case R_VR:
        port_set_vr(!port_vr());
        break;
    case R_VR_TURN:
        port_set_vr_turn(!port_vr_turn());
        break;
    case R_VR_SCALE:
        port_set_vr_scale((port_vr_scale() + change + 3) % 3);
        break;
    case R_TAGS:
        g64_set_name_tags(!netplay_name_tags());
        break;
    case R_SCOREBUG:
        g64_set_scorebug(bugStyles[(bug_index() + change + 5) % 5]);
        break;
    case R_PAUSE_STYLE:
        port_set_setting(PORT_SET_PAUSE_STYLE, (port_setting(PORT_SET_PAUSE_STYLE) + change + G64_PAUSE_STYLES) %
                                                   G64_PAUSE_STYLES);
        break;
    case R_CHRISTMAS:
        port_set_setting(PORT_SET_CHRISTMAS, !port_setting(PORT_SET_CHRISTMAS));
        break;
    case R_MENU_STYLE:
        port_set_setting(PORT_SET_MENU_STYLE, (port_setting(PORT_SET_MENU_STYLE) + change + G64_TITLE_STYLES) %
                                                  G64_TITLE_STYLES);
        break;
    case R_FULLSCREEN:
        port_set_fullscreen(!port_fullscreen());
        break;
    case R_VSYNC:
        port_set_setting(PORT_SET_VSYNC, !port_setting(PORT_SET_VSYNC));
        break;
    case R_MAX_FPS: {
        /* A value between the steps goes to the next step up, or down. No limit is past the last step. */
        int now = port_setting(PORT_SET_MAX_FPS), i, at = FPS_STEPS - 1;
        for (i = 0; i < FPS_STEPS - 1; i++)
            if (now > 0 && fpsSteps[i] >= now) {
                at = i;
                break;
            }
        if (change > 0 && (at == FPS_STEPS - 1 || fpsSteps[at] == now))
            at++;
        else if (change < 0)
            at--;
        at = at < 0 ? 0 : at >= FPS_STEPS ? FPS_STEPS - 1 : at;
        port_set_setting(PORT_SET_MAX_FPS, fpsSteps[at]);
        break;
    }
    case R_RENDER_SCALE:
        port_set_setting(PORT_SET_RENDER_SCALE,
                         step_number(port_setting(PORT_SET_RENDER_SCALE), change, 25, RENDER_SCALE_MIN, RENDER_SCALE_MAX));
        break;
    case R_MSAA: {
        int now = port_setting(PORT_SET_MSAA), i, at = 0, k;
        for (i = 0; i < 4; i++)
            if (msaaLevels[i] == now)
                at = i;
        /* Round the levels, past those this GPU can't draw. */
        for (k = 0; k < 4; k++) {
            at = (at + change + 4) % 4;
            if (msaa_usable(at))
                break;
        }
        port_set_setting(PORT_SET_MSAA, msaaLevels[at]);
        break;
    }
    case R_TEX_FILTER:
        port_set_setting(PORT_SET_TEX_FILTER, (port_setting(PORT_SET_TEX_FILTER) + change + 3) % 3);
        break;
    case R_WIDESCREEN:
        port_set_setting(PORT_SET_WIDESCREEN, (port_setting(PORT_SET_WIDESCREEN) + change + 3) % 3);
        break;
    case R_VOLUME:
    case R_MUSIC_VOLUME:
    case R_EFFECTS_VOLUME: {
        int which = id == R_VOLUME ? PORT_SET_VOLUME : id == R_MUSIC_VOLUME ? PORT_SET_MUSIC_VOLUME : PORT_SET_EFFECTS_VOLUME;
        port_set_setting(which, step_number(port_setting(which), change, 10, 0, 100));
        break;
    }
    case R_MENU_MUSIC:
        port_set_menu_music(port_menu_music() == 2 ? 1 : 2);
        break;
    case R_MUTE_UNFOCUSED:
        port_set_setting(PORT_SET_MUTE_UNFOCUSED, !port_setting(PORT_SET_MUTE_UNFOCUSED));
        break;
    case R_UPDATE_CHECK:
        port_set_setting(PORT_SET_UPDATE_CHECK, !port_setting(PORT_SET_UPDATE_CHECK));
        /* Turned on: the check runs now, once. */
        if (port_setting(PORT_SET_UPDATE_CHECK))
            g64_update_check_now();
        break;
    case R_STICK_DEAD:
        port_set_setting(PORT_SET_STICK_DEAD, step_number(port_setting(PORT_SET_STICK_DEAD), change, 5, 0, 50));
        break;
    case R_STICK_RANGE:
        port_set_setting(PORT_SET_STICK_RANGE, step_number(port_setting(PORT_SET_STICK_RANGE), change, 5, 50, 100));
        break;
    case R_SOLO_CAMERA_FOLLOW:
        port_set_setting(PORT_SET_SOLO_CAMERA_FOLLOW,
                         step_number(port_setting(PORT_SET_SOLO_CAMERA_FOLLOW), change, 25, 100, 300));
        break;
    default:
        if (id >= R_SOLO_EASY_BALL && id <= R_SOLO_SKIP_BOOT) {
            int which = soloSettings[id - R_SOLO_EASY_BALL];
            port_set_setting(which, !port_setting(which));
        }
        if (id >= R_CONSOLE_SHORT_TAPS && id <= R_CONSOLE_PICTURE) {
            int which = consoleRows[id - R_CONSOLE_SHORT_TAPS].setting;
            port_set_setting(which, !port_setting(which));
        }
        break;
    }
}

int g64_setting_counts(int id) {
    switch (id) {
    case R_DELAY:
    case R_SENSITIVITY:
    case R_MAX_FPS:
    case R_RENDER_SCALE:
    case R_VOLUME:
    case R_MUSIC_VOLUME:
    case R_EFFECTS_VOLUME:
    case R_STICK_DEAD:
    case R_STICK_RANGE:
    case R_SOLO_CAMERA_FOLLOW: return 1;
    default: return 0;
    }
}

void g64_menu_open_pad(void) { menu_open_pad(); }

void g64_setting_open(int id) {
    if (getenv("G64_TEST_MENU_LOG"))
        plog_printf("menu test: window %s", id == R_NAME ? "Player" : "Controls");
    if (id == R_NAME)
        menu_open_window(MENU_WINDOW_PLAYER);
    else if (id == R_KEYBOARD || id == R_CONTROLLER)
        menu_open_controls(id == R_KEYBOARD ? 0 : 1);
}

/* Whether the row is one that g64_setting_change changes. */
static int setting_owned(int id) {
    return (id >= R_NAME && id <= R_TAGS) || (id >= R_SCOREBUG && id <= R_SOLO_SKIP_BOOT) || id == R_AP_INTRO ||
           id == R_AP_TIP || (id >= R_CONSOLE_SHORT_TAPS && id <= R_CONSOLE_PICTURE) || id == R_UPDATE_CHECK ||
           id == R_MENU_STYLE || id == R_CHRISTMAS;
}

/* The pack's levels (PAGE_PACK_LEVELS): the page they were opened from, PAGE_MOD or PAGE_LOAD. */
static int packLevelsFrom = PAGE_MOD;

/* Singleplayer's tool on SAVE FILE and the levels' page: NETPLAY_SINGLE_LEVELS or NETPLAY_SINGLE_CHEATS. */
/* Archipelago (PAGE_AP): the fields, the wait for the first connection, and the run that solo starts next. */
static char apServer[128] = "archipelago.gg:";
/* The on-screen keyboard's letters for Archipelago's fields: a slot's name is case-sensitive, and "_" is among the
   marks. */
static const char apChars[] = "AaBbCcDdEeFfGgHhIiJjKkLlMmNnOoPpQqRrSsTtUuVvWwXxYyZz0123456789_!'*,-./:? ";

static char apSlot[64];
static char apPassword[64];

/* A room's link, as room pages and chats share it: archipelago://slot:password@host:port. Pasted into SERVER, its
   parts go to their own fields. A %XX in the slot or the password is that byte, when it is printable. */
static void split_ap_link() {
    static const char scheme[] = "archipelago://";
    char *at = strrchr(apServer, '@'), *user = apServer, *colon, rest[sizeof apServer];
    size_t k;
    for (k = 0; scheme[k]; k++)
        if (toupper((unsigned char)apServer[k]) != toupper((unsigned char)scheme[k]))
            break;
    if (scheme[k] == 0)
        user += k;
    if (at == NULL || at < user)
        return;
    *at = 0;
    snprintf(rest, sizeof rest, "%s", at + 1);
    colon = strchr(user, ':');
    if (colon)
        *colon = 0;
    for (int part = 0; part < 2; part++) {
        const char *in = part == 0 ? user : colon ? colon + 1 : "";
        char *out = part == 0 ? apSlot : apPassword;
        size_t cap = part == 0 ? sizeof apSlot : sizeof apPassword, n = 0;
        if (part == 1 && !colon)
            break;
        for (; *in && n + 1 < cap; in++) {
            unsigned v;
            if (in[0] == '%' && isxdigit((unsigned char)in[1]) && isxdigit((unsigned char)in[2]) &&
                sscanf(in + 1, "%2x", &v) == 1 && v >= 32 && v < 127) {
                out[n++] = (char)v;
                in += 2;
            } else if (*in >= 32 && *in < 127) {
                out[n++] = *in;
            }
        }
        out[n] = 0;
    }
    snprintf(apServer, sizeof apServer, "%s", rest);
}
static int apWaiting;
/* 1 when the last good connection used a password (archipelago.txt's third line). The password itself is not kept. */
static int apUsedPassword;
static int soloAp;
/* 1 when the game alone that starts now is SINGLEPLAYER's STUDIO (g64_launcher_studio). */
static int soloStudio;

static int singleTool = NETPLAY_SINGLE_LEVELS;
/* The page that opened CUSTOM (PAGE_SINGLE or PAGE_HOST), and 1 while SAVE FILE and the levels come from its PLAY. */
static int customFrom = PAGE_SINGLE, customPlay;

/* The page that B goes back to, and the row there that led to the page. */
/* Glod's mode on its pages: 0 the tournament, then FREE PLAY, TIME TRIAL, GARIB DASH, BALL RUN and LAST GLOVE. */
static int glodMode;

static int parent_of(int page, int *what) {
    switch (page) {
        case PAGE_HOST: *what = R_HOST_PAGE; return PAGE_MULTI;
        case PAGE_HOST_OPTIONS: *what = R_HOST_OPTIONS; return PAGE_HOST;
        case PAGE_JOIN: *what = R_JOIN_PAGE; return PAGE_MULTI;
        case PAGE_PLAYER: *what = R_PLAYER_PAGE; return PAGE_APPEARANCE;
        case PAGE_APPEARANCE: *what = R_APPEARANCE_PAGE; return PAGE_SETTINGS;
        case PAGE_CAMERA: *what = R_CAMERA_PAGE; return PAGE_SETTINGS;
        case PAGE_ONLINE: *what = R_ONLINE_PAGE; return PAGE_SETTINGS;
        case PAGE_SINGLE: *what = R_SINGLE_PAGE; return PAGE_MAIN;
        case PAGE_PRACTICE: *what = R_PRACTICE_PAGE; return PAGE_SINGLE;
        case PAGE_MULTI: *what = R_MULTI_PAGE; return PAGE_MAIN;
        case PAGE_EDITOR: *what = R_EDITOR_PAGE; return PAGE_MAIN;
        case PAGE_SETTINGS: *what = R_SETTINGS_PAGE; return PAGE_MAIN;
        case PAGE_MODS: *what = R_MODS_PAGE; return PAGE_MAIN;
        case PAGE_MOD: *what = R_MOD; return PAGE_MODS;
        case PAGE_SWAPS: *what = R_SWAPS_PAGE; return PAGE_MODS;
        case PAGE_LEVELS: *what = R_LEVELS_PAGE; return PAGE_EDITOR;
        case PAGE_PACKS: *what = R_PACKS_PAGE; return PAGE_EDITOR;
        case PAGE_SAVES: *what = R_SAVES_PAGE; return PAGE_EDITOR;
        case PAGE_CUSTOM: *what = R_CUSTOM_PAGE; return customFrom;
        case PAGE_FILES:
            if (customPlay) {
                *what = R_CUSTOM_PLAY;
                return PAGE_CUSTOM;
            }
            *what = singleTool == NETPLAY_SINGLE_CHEATS ? R_CHEATS : R_LEVEL_SELECT; return PAGE_PRACTICE;
        case PAGE_PLAY: *what = R_FILE; return PAGE_FILES;
        case PAGE_LOAD: *what = R_LOAD_PAGE; return PAGE_PRACTICE;
        case PAGE_AP: *what = R_AP_PAGE; return PAGE_SINGLE;
        case PAGE_SOLO_OPTIONS: *what = R_OPTIONS_PAGE; return PAGE_SINGLE;
        case PAGE_SOLO_GAME: *what = R_SOLO_GAME_PAGE; return PAGE_SOLO_OPTIONS;
        case PAGE_SOLO_CHEATS: *what = R_SOLO_CHEATS_PAGE; return PAGE_SOLO_OPTIONS;
        case PAGE_PACK_LEVELS: *what = packLevelsFrom == PAGE_LOAD ? R_LOAD_PACK : R_MOD_PLAY; return packLevelsFrom;
        case PAGE_GLOD: *what = R_GLOD_PAGE; return PAGE_SINGLE;
        case PAGE_GLOD_NEW: *what = R_GLOD_SLOT; return PAGE_GLOD;
        case PAGE_GLOD_MODES: *what = R_GLOD_SLOT; return PAGE_GLOD;
        case PAGE_GLOD_GARAGE: *what = R_GLOD_MODE; return PAGE_GLOD_MODES;
        case PAGE_GLOD_SETUP: *what = R_GLOD_MODE; return PAGE_GLOD_MODES;
        case PAGE_GLOD_CODE: *what = R_GLOD_CODES; return PAGE_GLOD_MODES;
        case PAGE_GLOD_CHEATS: *what = R_GLOD_CHEATS; return PAGE_GLOD_MODES;
        case PAGE_GLOD_PARTS: *what = R_GLOD_PARTS; return PAGE_GLOD_GARAGE;
        case PAGE_GLOD_LINE: *what = R_GLOD_LINE; return PAGE_GLOD_PARTS;
        case PAGE_GLOD_JUNK: *what = R_GLOD_JUNK; return PAGE_GLOD_GARAGE;
        case PAGE_GLOD_RESULT:
            *what = glodMode == 0 ? R_GLOD_RACE : R_GLOD_GO;
            return glodMode == 0 ? PAGE_GLOD_GARAGE : PAGE_GLOD_SETUP;
        default: *what = -1; return PAGE_MAIN;
    }
}

/* The level behind each page (g64_backdrop), by its number in the game. */
static int backdrop_of(int page) {
    switch (page) {
        case PAGE_SINGLE:
        case PAGE_PRACTICE:
        case PAGE_AP:
        case PAGE_GLOD:
        case PAGE_GLOD_NEW:
        case PAGE_GLOD_GARAGE:
        case PAGE_GLOD_PARTS:
        case PAGE_GLOD_LINE:
        case PAGE_GLOD_JUNK:
        case PAGE_GLOD_RESULT:
        case PAGE_GLOD_MODES:
        case PAGE_GLOD_SETUP:
        case PAGE_GLOD_CODE:
        case PAGE_GLOD_CHEATS:
        case PAGE_SOLO_OPTIONS:
        case PAGE_SOLO_GAME:
        case PAGE_SOLO_CHEATS:
        case PAGE_FILES:
        case PAGE_PLAY:
        case PAGE_LOAD: return 25;     /* Prehistoric 1 */
        case PAGE_MULTI:
        case PAGE_HOST:
        case PAGE_HOST_OPTIONS:
        case PAGE_JOIN:
        case PAGE_WAIT: return 15;     /* Carnival 1 */
        case PAGE_EDITOR:
        case PAGE_LEVELS:
        case PAGE_PACKS:
        case PAGE_SAVES: return 22;    /* Pirates 3 */
        case PAGE_PACK_LEVELS: return packLevelsFrom == PAGE_LOAD ? 25 : 35;
        case PAGE_CUSTOM: return customFrom == PAGE_HOST ? 15 : 25;
        case PAGE_MODS:
        case PAGE_MOD:
        case PAGE_SWAPS:
        case PAGE_SWAP: return 35;     /* Space 1 */
        case PAGE_SETTINGS:
        case PAGE_APPEARANCE:
        case PAGE_PLAYER:
        case PAGE_CAMERA:
        case PAGE_ONLINE: return 30;   /* Fear 1 */
        default: return 10;            /* Atlantis 1 */
    }
}

typedef struct {
    int what;
    int room; /* R_ROOM: the open game's number in the list */
    int flags;
} row_info;

/* A page offers all its rows to add_row. The game draws a window of G64_TITLE_ROWS of them, from the row rowFirst
   on (the launcher's optTop). rows holds the rows in the window; L.selected counts from its first. */
/* MODS has the most: NONE, the packs and SWAPS. */
#define ROWS_ALL (PACKS_MAX + 2)
static row_info rows[G64_TITLE_ROWS_MAX];
static int rowCount;
static int rowFirst;
/* All the page's rows, and each one's flags. */
static int rowAll;
static int rowFlagsAll[ROWS_ALL];
/* The first of all the rows whose what is rowWhat (the launcher's selectWhat), or -1. */
static int rowWhat = -1, rowWhatAt = -1;
/* The page that was built last, and what its chosen row was. */
static int builtPage = -1, builtWhat = -1;

/* The rows that the window holds in the menu's style (settings.ini's menu_style). */
static int rows_shown(void) {
    G64TitleStyle(port_setting(PORT_SET_MENU_STYLE));
    return G64TitleRowsShown();
}

/* The grid of tiles has five tiles a line: in the TILES style the window starts at a line's first row. */
#define GRID_LINE 5
static int grid_style(void) {
    return port_setting(PORT_SET_MENU_STYLE) == G64_TITLE_STYLE_TILES;
}

/* The page's row t for a move in the grid: -1 when there is none, G64_TITLE_OFF when it is gray, else 0. */
static int grid_row(int t) {
    return t < 0 || t >= rowAll ? -1 : t < ROWS_ALL ? rowFlagsAll[t] & G64_TITLE_OFF : 0;
}

/* The labels of the window's rows, for the tests' log. */
static char rowLabels[G64_TITLE_ROWS_MAX][24];
/* Returns 1 when the row is in the window: G64TitleRowFill then means this row. */
static int add_row(int what, const char *label, const char *value, int flags, int room = 0) {
    int at = rowAll++;
    if (at < ROWS_ALL)
        rowFlagsAll[at] = flags;
    if (what == rowWhat && rowWhatAt < 0)
        rowWhatAt = at;
    if (at < rowFirst || rowCount >= rows_shown())
        return 0;
    rows[rowCount].what = what;
    rows[rowCount].room = room;
    rows[rowCount].flags = flags;
    snprintf(rowLabels[rowCount], sizeof rowLabels[0], "%s", label);
    rowCount++;
    G64TitleRow(label, value, flags);
    return 1;
}

/* A test: G64_LAUNCHER_LOG=1 prints each note of the page on the standard output when it's new. */
static char logNotes[16][64];
static int logNoteCount;

/* Back in the lobby, every note is new again. */
static void log_note_forget(void) {
    logNoteCount = 0;
}

static void log_note(const char *text) {
    int i;
    if (!getenv("G64_LAUNCHER_LOG"))
        return;
    /* A long note is kept cut: it is the same note when its kept part is the same. */
    for (i = 0; i < logNoteCount; i++)
        if (!strncmp(logNotes[i], text, sizeof logNotes[0] - 1))
            return;
    printf("start screen note: %s\n", text);
    fflush(stdout);
    snprintf(logNotes[logNoteCount % 16], sizeof logNotes[0], "%s", text);
    if (logNoteCount < 16)
        logNoteCount++;
}

/* Small text below the rows, broken into lines of at most 30 characters: the menu's column is no wider. */
#define NOTE_LINE 30
static void note(const char *text, unsigned rgb) {
    char line[64];
    const char *s = text;
    log_note(text);
    while (*s) {
        int n = (int)strlen(s), cut = n;
        if (n > NOTE_LINE) {
            cut = NOTE_LINE;
            while (cut > NOTE_LINE / 2 && s[cut] != ' ')
                cut--;
            if (s[cut] != ' ')
                cut = NOTE_LINE;
        }
        snprintf(line, sizeof line, "%.*s", cut, s);
        G64TitleNote(line, rgb);
        s += cut;
        while (*s == ' ')
            s++;
    }
}

#define RED 0xFF7878u
#define YELLOW 0xFFD278u

/* The most names a panel shows. */
#define PANEL_NAMES 8

/* The levels of EDIT LEVEL, LEVEL SELECT and CHEATS: those a game can start in (0 to 41), but Space boss 2 (39). That
   level is a scene between the boss's parts: the game goes on to level 40 by itself, about 650 frames in, and edit
   mode never starts there. Edit mode starts in Crystal cave (8) at once, and in Atlantis bonus (14) after its
   opening. Crystal cave plays as in the game: on CHOSIS, it goes on to the closing scene. */
#define EDITOR_LEVELS 42
/* The hubs, levels 0 to 7. */
#define EDITOR_HUBS 8
static int editable(int level) {
    return level >= 0 && level < EDITOR_LEVELS && level != 39;
}
static int editable_count(void) {
    int i, n = 0;
    for (i = 0; i < EDITOR_LEVELS; i++)
        n += editable(i);
    return n;
}

/* A pack that the editor opens: its level is one the editor opens, or it names none. A pack of a script alone
   isn't one. */
static int pack_editable(int m) {
    int lv = packList[m].level;
    return (lv < 0 && lv != PACK_ALL_LEVELS) || editable(lv);
}

/* The packs of EDIT PACK (all of them) or MY LEVELS (the Forge's saves), the ones the editor opens first. Returns how
   many; with list, their numbers in packList. */
static int editor_packs(int page, int *list) {
    int i, pass, n = 0;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < packCount; i++)
            if ((page == PAGE_PACKS || packList[i].from == FROM_SAVE) && pack_editable(i) == !pass) {
                if (list)
                    list[n] = i;
                n++;
            }
    return n;
}

/* The open games that the join page shows at once, below the code and Join. */
#define ROOMS_SHOWN (rows_shown() - 2)
/* The number of rows of the long pages, before the page is built: when the page was built last, the build counts
   them (top_max). TITLE is there only while LISTED is YES, and the pack's SOLO only with a pack. */
static int page_rows(int page) {
    if (page == PAGE_HOST)
        return 8 + (netplay_public() ? 1 : 0) + (packChoice >= 0 ? 1 : 0);
    if (page == PAGE_MODS)
        return packCount + 2;
    if (page == PAGE_SWAPS) {
        const g64_swap_pack *sp;
        int n = g64_swaps_list(&sp);
        return n > 0 ? n : 1;
    }
    if (page == PAGE_LEVELS || page == PAGE_PLAY || page == PAGE_PACK_LEVELS)
        return editable_count();
    if (page == PAGE_LOAD)
        return packCount > 0 ? packCount : 1;
    if (page == PAGE_PACKS || page == PAGE_SAVES)
        return editor_packs(page, NULL) > 0 ? editor_packs(page, NULL) : 1;
    return 0;
}

/* The last first row of the window: the window's last row is the page's last. */
static int top_max(int page) {
    int n = page == builtPage ? rowAll : page_rows(page), shown = rows_shown();
    int top = n > shown ? n - shown : 0;
    return grid_style() ? (top + GRID_LINE - 1) / GRID_LINE * GRID_LINE : top;
}

/* 1 when the built page's rows from a up to b are all gray. */
static int rows_gray(int a, int b) {
    while (a < b && a < ROWS_ALL && (rowFlagsAll[a] & G64_TITLE_OFF))
        a++;
    return a >= b;
}

/* The window's first row that shows the page's row s, from the first row it has now. The wheel keeps the chosen row
   in the window's middle. The first row that can be chosen brings the gray rows above it, and the last one those
   below it. */
static int top_for(int page, int top, int s) {
    int shown = rows_shown(), max = top_max(page);
    if (G64TitleCentered())
        top = s - shown / 2;
    else if (grid_style() && s < top)
        top = s - s % GRID_LINE;
    else if (grid_style() && s >= top + shown)
        top = s - s % GRID_LINE - (shown - GRID_LINE);
    else if (s < top)
        top = s;
    else if (s >= top + shown)
        top = s - (shown - 1);
    if (page == builtPage && !G64TitleCentered()) {
        if (s >= max && rows_gray(s + 1, rowAll))
            top = max;
        if (s < shown && rows_gray(0, s))
            top = 0;
    }
    return top > max ? max : top < 0 ? 0 : top;
}

/* A page with more rows than the window scrolls. JOIN GAME keeps CODE and JOIN at the top and scrolls its open games
   (roomTop). */
static int scrolls(int page) {
    return page != PAGE_JOIN && top_max(page) > 0;
}

/* The start screen's state. */
typedef struct {
    int page, back, selected;
    int connecting, hosting, copied;
    int wanted;
    int roomTop; /* the first open game that the join page shows */
    int optTop;  /* the first row that the options page shows */
    int selectWhat; /* when not -1: the row that is chosen when the page is next built (a row's what) */
    int startNowWait; /* a new hosted game: START NOW is chosen when it first shows */
    int roomsSeen;  /* the number of open games when the join page was last built */
    int trying;     /* the wait is for a game alone: a pack's test (R_TRY) or the level editor */
    int backWhat;   /* the row chosen on the page that B goes back to from the wait */
    int leaveAsk;   /* the host asked to leave the HOSTING page: it asks once more */
    int leaveWhat;  /* the row that was chosen before that question */
    int waitSub;    /* 0, or the page that HOSTING opened while the session waits (PAGE_CUSTOM, PAGE_HOST_OPTIONS) */
    int file;       /* the save file chosen on SAVE FILE, 0 to 5 */
    char modDir[1024]; /* the pack whose page shows (PAGE_MOD), by its folder */
    char playDir[1024]; /* the pack whose levels show (PAGE_PACK_LEVELS), by its folder */
    int deleteAsk;     /* the pack's page asks whether to delete it */
    int swapAt;        /* the swap pack whose page shows (PAGE_SWAP), by its place on the list */
    Uint32 quietAt;    /* when the page last changed under the player's hands (quiet_start) */
    int quiet;         /* 1 while quietAt counts */
    int quietGame;     /* the quiet time of a joiner who comes out of a game */
    int roomsMoved;    /* the open games moved on the page since the mouse last moved */
    netplay_save_file files[NETPLAY_SAVE_FILES]; /* solo's save files, read when SINGLEPLAYER or SAVE FILE shows */
    char code[NETPLAY_ROOM_CODE + 1];
    char title[33];
    char error[320];
    const char *relay;
} launcher;

/* A page that comes up by itself or after a click, or a list that lost the chosen game: for a moment, A and a click do
   nothing. The second of two quick presses was meant for the page before. */
#define QUIET_MS 300
/* A joiner who comes out of a game may still press the game's buttons, which would leave the room. Each press starts
   this longer time again. */
#define QUIET_GAME_MS 2000
static void quiet_start(launcher *L) {
    L->quiet = 1;
    L->quietAt = SDL_GetTicks();
}

static int quiet_now(launcher *L) {
    if (L->quiet && SDL_GetTicks() - L->quietAt >= (L->quietGame ? QUIET_GAME_MS : QUIET_MS))
        L->quiet = L->quietGame = 0;
    return L->quiet;
}

/* The players of the last online game, shown as friends. They're kept in friends.txt in the program's folder for
   settings, one name a line. */
#define FRIENDS_MAX 8
static char friends[FRIENDS_MAX][64];
static int friendCount;

static void friends_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%sfriends.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

/* After a game, its players. Else the list in the file. */
static void load_friends(void) {
    char path[1024], line[64];
    FILE *f;
    int i;
    friends_path(path, sizeof path);
    if (netplay_last_count() > 0) {
        friendCount = 0;
        for (i = 0; i < netplay_last_count() && friendCount < FRIENDS_MAX; i++)
            snprintf(friends[friendCount++], sizeof friends[0], "%s", netplay_last_name(i));
        f = u8_fopen(path, "w");
        if (f) {
            for (i = 0; i < friendCount; i++)
                fprintf(f, "%s\n", friends[i]);
            fclose(f);
        }
        return;
    }
    if (friendCount > 0)
        return;
    f = u8_fopen(path, "r");
    if (!f)
        return;
    while (friendCount < FRIENDS_MAX && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0])
            snprintf(friends[friendCount++], sizeof friends[0], "%s", line);
    }
    fclose(f);
}

/* A text in capitals, as the menu writes its words. */
static const char *upper(const char *text) {
    static char out[4][64];
    static int at;
    char *o = out[at++ & 3];
    size_t i;
    for (i = 0; text[i] && i + 1 < sizeof out[0]; i++)
        o[i] = text[i] >= 'a' && text[i] <= 'z' ? (char)(text[i] - 'a' + 'A') : text[i];
    o[i] = 0;
    return o;
}

/* A panel row's mark in a chosen color, or none for the color of the player's number. */
static unsigned mark_of(unsigned word) {
    return (word & G64_COLOR_SET) ? G64_TITLE_COLOR_SET | (word & 0xFFFFFF) : 0;
}

/* ---- Glod's tournament (packs-extra/glod; docs/podrace/plan.md, sections 6 to 9, 13 and 14)

   SINGLEPLAYER shows GLOD when the Glod pack is installed. Its pages keep the 4 slots of glod.sav, in the program's
   own folder. A race is the pack's session alone (start_single) with the race's options; the session ends a while
   after its race (netplay_set_pod_end), and the start screen opens on the results. */
static G64PodSlot glodSlots[G64_PODSAVE_SLOTS];
static int glodSlot, glodLine, glodRacing;
static char glodName[G64_PODSAVE_NAME + 1];
static G64PTOutcome glodOutcome;
static int glodLevel;
/* The race's options, which take the place of the pack's own in the next start (send_options). */
static int glodValues[G64_PACK_OPTIONS], glodUse;
static unsigned glodSet;

static const char *const glodDiffs[G64PE_DIFFS] = {"ROOKIE", "PRO", "ACE", "WIZARD"};
#define GLOD_MODES 7
enum { GLOD_TOUR, GLOD_FREE, GLOD_TRIAL, GLOD_DASH, GLOD_BALL, GLOD_LAST, GLOD_WATCH };
static const char *const glodModes[GLOD_MODES] = {"TOURNAMENT", "FREE PLAY", "TIME TRIAL", "GARIB DASH", "BALL RUN",
                                                  "LAST GLOVE", "WATCH"};
/* 1 when the next race starts by itself on another track, GLOD_AUTO_SECONDS after a race's end. */
#define GLOD_AUTO_SECONDS 20
static int glodAuto;
/* The game that runs: 1 when it goes on to the next race by itself. Its last race: 0 not over yet, 1 over with nothing to
   keep, 2 its results are in the slot. */
static int glodNext, glodKept;
/* A race outside the tournament: its track, racer, laps, bots and their difficulty, the reverse way, and stock parts
   (1) or the slot's (0). */
static int glodTrack = -1, glodFreeRacer = -1, glodLaps = 3, glodBots = 7, glodFreeDiff = 1, glodReverse, glodStock;
/* The last race's time and garibs, for the results, and 1 when it may keep a best time and a ghost (glod_timed). */
static int glodTime, glodGaribs, glodTimed;
/* The cup that TOURNAMENT shows: its difficulty, circuit and racer (glod_cup). */
static int glodCupDiff, glodCupCircuit, glodCupRacer;
/* The code being typed, the cheats held on (bits of g64_podtour_cheats), and the mirrored track in free play. */
static char glodCode[16];
static unsigned glodCheatsOn;
static int glodMirror;
static const char *const glodCheats[G64PT_CHEATS] = {"INVINCIBLE", "ENDLESS BOOST", "AUTOPILOT", "BIG HEADS",
                                                     "LINE VIEW"};
/* The time trial's ghost of the track and racer, from its file; glodGhostOn 0 for none. */
static g64_podghost glodGhost;
static int glodGhostOn;
static const char *const glodSplits[G64PE_SPLITS] = {"SHARE", "TOP 3", "WINNER"};
static const char *const glodLines[G64PE_LINES] = {"THRUSTERS", "INTAKES", "FINS", "SKIDS", "FLAPS", "RADIATORS",
                                                   "PATCH KITS"};

/* The Glod pack in the pack list, or -1. */
static int glod_pack(void) {
    int i;
    for (i = 0; i < packCount; i++) {
        size_t n = strlen(packList[i].dir);
        if (n >= 4 && !strcmp(packList[i].dir + n - 4, "glod") && (n == 4 || packList[i].dir[n - 5] == '/' ||
                                                                    packList[i].dir[n - 5] == '\\'))
            return i;
    }
    return -1;
}

static void glod_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%sglod.sav", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

/* Reads glod.sav. A missing or damaged file gives empty slots; a damaged slot reads as empty. */
static void glod_load(void) {
    static uint8_t data[G64_PODSAVE_SIZE + 64];
    char path[1024];
    size_t n = 0;
    FILE *f;
    glod_path(path, sizeof path);
    f = u8_fopen(path, "rb");
    if (f) {
        n = fread(data, 1, sizeof data, f);
        fclose(f);
    }
    g64_podsave_read(data, n, glodSlots);
}

/* Writes glod.sav to a new file, then puts it in the old one's place. */
static void glod_save(void) {
    static uint8_t data[G64_PODSAVE_SIZE];
    char path[1024], tmp[1040];
    size_t n = g64_podsave_write(glodSlots, data, sizeof data);
    FILE *f;
    if (n == 0)
        return;
    glod_path(path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.new", path);
    f = u8_fopen(tmp, "wb");
    if (!f)
        return;
    if (fwrite(data, 1, n, f) != n) {
        fclose(f);
        return;
    }
    if (fclose(f) == 0)
        u8_replace(tmp, path);
}

/* Online, a player races with the slot they opened last: its number is kept in glod-slot.txt. The pick (its racer
   and parts) goes to netplay, which sends it to the host in an online game of the pack Glod. */
static void glod_slot_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%sglod-slot.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

static void glod_online_pick(void) {
    static G64PodSlot slots[G64_PODSAVE_SLOTS];
    static uint8_t data[G64_PODSAVE_SIZE + 64];
    char path[1024];
    int slot = -1, grade[G64PE_LINES], cond[G64PE_LINES], k;
    size_t n = 0;
    FILE *f;
    glod_slot_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (f) {
        if (fscanf(f, "%d", &slot) != 1)
            slot = -1;
        fclose(f);
    }
    glod_path(path, sizeof path);
    f = u8_fopen(path, "rb");
    if (f) {
        n = fread(data, 1, sizeof data, f);
        fclose(f);
    }
    g64_podsave_read(data, n, slots);
    if (slot < 0 || slot >= G64_PODSAVE_SLOTS || !slots[slot].used) {
        netplay_set_pod_pick(-1, NULL, NULL);
        return;
    }
    for (k = 0; k < G64PE_LINES; k++) {
        grade[k] = slots[slot].parts[k].grade;
        cond[k] = slots[slot].parts[k].cond;
    }
    netplay_set_pod_pick(slots[slot].racer, grade, cond);
}

static void glod_keep_slot(int slot) {
    char path[1024];
    FILE *f;
    glod_slot_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (f) {
        fprintf(f, "%d\n", slot);
        fclose(f);
    }
}

static G64PodSlot *glod_slot(void) {
    return glodSlot >= 0 && glodSlot < G64_PODSAVE_SLOTS ? &glodSlots[glodSlot] : &glodSlots[0];
}

/* TOURNAMENT shows the slot's own cup. */
static void glod_cup_own(void) {
    const G64PodSlot *s = glod_slot();
    glodCupDiff = s->diff;
    glodCupCircuit = s->circuit;
    glodCupRacer = s->racer;
}

/* The slot with the cup that TOURNAMENT shows. Another cup than the slot's own starts at its first race. The slot's
   own cup stays as it is until RACE starts the other one. */
static G64PodSlot glod_cup(void) {
    G64PodSlot cup = *glod_slot();
    if ((glodCupDiff != cup.diff || glodCupCircuit != cup.circuit) &&
        g64_podtour_choose(&cup, glodCupDiff, glodCupCircuit))
        cup.racer = glodCupRacer;
    return cup;
}

/* TOURNAMENT shows cup. It becomes the slot's when the slot's own has no race or bag to lose. */
static void glod_cup_show(const G64PodSlot *cup) {
    G64PodSlot *s = glod_slot();
    glodCupDiff = cup->diff;
    glodCupCircuit = cup->circuit;
    glodCupRacer = cup->racer;
    if (s->race == 0 && s->bags == 0)
        *s = *cup;
}

/* 1 when a race with the setup page's choices may keep a best time and a ghost: they are of 3 laps on the track as it
   is, without the cheats that make a race easier. Last Glove keeps none: it ends when one pod is left. */
static int glod_timed(void) {
    const G64PodSlot *s = glod_slot();
    return glodMode != GLOD_LAST && glodLaps == G64PT_LAPS && !glodReverse && !(glodMirror && g64_podtour_mirror_open(s)) &&
           !(glodCheatsOn & g64_podtour_cheats(s) & G64PT_TIMELESS);
}

/* 1 when the name typed for a new slot has more than spaces. */
static int glod_named(void) {
    return glodName[strspn(glodName, " ")] != 0;
}

/* A place as the HUD writes it: 1ST, 2ND, 3RD, 4TH. */
static const char *glod_place(int place) {
    static char t[8];
    const char *end = place % 100 >= 11 && place % 100 <= 13 ? "TH"
                      : place % 10 == 1                      ? "ST"
                      : place % 10 == 2                      ? "ND"
                      : place % 10 == 3                      ? "RD"
                                                             : "TH";
    snprintf(t, sizeof t, "%d%s", place, end);
    return t;
}

static const char *glod_number(int n) {
    static char t[4][16];
    static int at;
    at = (at + 1) % 4;
    snprintf(t[at], sizeof t[at], "%d", n);
    return t[at];
}

/* A time in frames (20 a second) as the HUD writes it: 1:23.4. */
static const char *glod_time(int frames) {
    static char t[2][16];
    static int at;
    at = (at + 1) % 2;
    snprintf(t[at], sizeof t[at], "%d:%02d.%d", frames / 1200, frames / 20 % 60, frames % 20 / 2);
    return t[at];
}

/* The setup's track and racer: an open one each, the first if the one chosen is not. */
static void glod_free_check(void) {
    G64PodSlot *s = glod_slot();
    int32_t tracks[G64PE_LEVELS];
    int n = g64_podtour_tracks(s, tracks), k;
    for (k = 0; k < n && tracks[k] != glodTrack; k++)
        ;
    if (k == n)
        glodTrack = n > 0 ? tracks[0] : -1;
    if (glodFreeRacer < 0 || glodFreeRacer >= G64PR_RACERS || !(s->open & (1u << glodFreeRacer)))
        glodFreeRacer = s->racer;
    if (!g64_podtour_diff_open(s, glodFreeDiff))
        glodFreeDiff = 0;
}

/* A part as its bar shows it: the grade and the condition. */
static const char *glod_part(int grade, int cond) {
    static char t[2][24];
    static int at;
    at = (at + 1) % 2;
    if (grade <= 1)
        snprintf(t[at], sizeof t[at], "1");
    else
        snprintf(t[at], sizeof t[at], "%d  %d%%", grade, cond);
    return t[at];
}

static void glod_rows(int page) {
    G64PodSlot *s = glod_slot();
    int k, count;
    switch (page) {
        case PAGE_GLOD:
            G64TitlePage("GLOD");
            for (k = 0; k < G64_PODSAVE_SLOTS; k++) {
                char label[16];
                snprintf(label, sizeof label, "SLOT %d", k + 1);
                add_row(R_GLOD_SLOT, label, glodSlots[k].used ? glodSlots[k].name : "EMPTY", 0, k);
            }
            break;
        case PAGE_GLOD_NEW:
            G64TitlePage("NAME");
            add_row(R_GLOD_NAME, "NAME", glodName, G64_TITLE_TEXT);
            add_row(R_GLOD_CREATE, "TOURNAMENT", "", glod_named() ? 0 : G64_TITLE_OFF);
            break;
        case PAGE_GLOD_GARAGE: {
            const G64PodSlot cup = glod_cup();
            int level = g64_podtour_level(&cup), race = g64_podtour_race_of(&cup, &count);
            int price = s->helpers < G64PE_HELPERS ? g64pe_helper_price(s->helpers) : -1;
            char of[16], helpers[24];
            snprintf(of, sizeof of, "%d/%d", race, count);
            G64TitlePage("TOURNAMENT");
            add_row(R_GRAY, s->name, glod_number(s->money), G64_TITLE_OFF);
            add_row(R_GLOD_RACE, "RACE", level >= 0 ? g64peTrackNames[level] : "", level >= 0 ? 0 : G64_TITLE_OFF);
            add_row(R_GLOD_DIFF, "DIFFICULTY", glodDiffs[cup.diff], G64_TITLE_ARROWS);
            add_row(R_GLOD_CIRCUIT, g64peCircuitNames[cup.circuit], of, G64_TITLE_ARROWS);
            add_row(R_GLOD_SPLIT, glodSplits[s->split], "", G64_TITLE_ARROWS);
            {
                char bags[16];
                int b, got = 0;
                for (b = 0; b < count; b++)
                    got += (cup.bags >> b) & 1;
                snprintf(bags, sizeof bags, "%d/%d", got, count);
                add_row(R_GRAY, "BAGS", bags, G64_TITLE_OFF);
            }
            add_row(R_GLOD_RACER, "RACER", g64prRacers[cup.racer].name, cup.race == 0 ? G64_TITLE_ARROWS : G64_TITLE_OFF);
            add_row(R_GLOD_PARTS, "PARTS", "", 0);
            add_row(R_GLOD_JUNK, "JUNKYARD", "", 0);
            /* The helpers hired, and the next one's price. */
            if (price >= 0)
                snprintf(helpers, sizeof helpers, "%d/%d  %d", s->helpers, G64PE_HELPERS, price);
            else
                snprintf(helpers, sizeof helpers, "%d/%d", s->helpers, G64PE_HELPERS);
            add_row(R_GLOD_HELPERS, "HELPERS", helpers, price >= 0 && price <= s->money ? 0 : G64_TITLE_OFF);
            break;
        }
        case PAGE_GLOD_PARTS:
            G64TitlePage("PARTS");
            for (k = 0; k < G64PE_LINES; k++)
                add_row(R_GLOD_LINE, glodLines[k], glod_part(s->parts[k].grade, s->parts[k].cond), 0, k);
            break;
        case PAGE_GLOD_LINE: {
            G64PEPart *part = &s->parts[glodLine];
            int buy = g64_podtour_buy_price(s, glodLine);
            G64TitlePage(glodLines[glodLine]);
            add_row(R_GRAY, s->name, glod_number(s->money), G64_TITLE_OFF);
            add_row(R_GRAY, glodLines[glodLine], glod_part(part->grade, part->cond), G64_TITLE_OFF);
            add_row(R_GLOD_BUY, "BUY", buy >= 0 ? glod_number(buy) : "", buy >= 0 && buy <= s->money ? 0 : G64_TITLE_OFF);
            add_row(R_GLOD_SELL, "SELL", part->grade >= 2 ? glod_number(g64pe_trade_in(*part)) : "",
                    part->grade >= 2 ? 0 : G64_TITLE_OFF);
            add_row(R_GLOD_REPAIR, "REPAIR",
                    part->grade >= 2 && part->cond < 100 ? glod_number(g64pe_repair_price(*part)) : "",
                    part->grade >= 2 && part->cond < 100 && g64pe_repair_price(*part) <= s->money ? 0
                                                                                                   : G64_TITLE_OFF);
            break;
        }
        case PAGE_GLOD_JUNK:
            G64TitlePage("JUNKYARD");
            add_row(R_GRAY, s->name, glod_number(s->money), G64_TITLE_OFF);
            for (k = 0; k < G64PE_JUNK; k++) {
                G64PEJunk j;
                char v[32];
                int on = g64_podtour_junk(s, k, &j);
                snprintf(v, sizeof v, "%s  %d", glod_part(j.grade, j.cond), j.price);
                add_row(R_GLOD_JUNK_PART, glodLines[j.line], on ? v : "",
                        on && j.price <= s->money + g64pe_trade_in(s->parts[j.line]) ? 0 : G64_TITLE_OFF, k);
            }
            break;
        case PAGE_GLOD_RESULT: {
            G64PTOutcome *o = &glodOutcome;
            G64TitlePage(glodLevel >= 0 && glodLevel < G64PE_LEVELS ? g64peTrackNames[glodLevel] : "GLOD");
            add_row(R_GRAY, "PLACE", o->place > 0 ? glod_place(o->place) : "", G64_TITLE_OFF);
            if (glodMode != GLOD_TOUR) {
                if (glodTime > 0)
                    add_row(R_GRAY, "TIME", glod_time(glodTime), G64_TITLE_OFF);
                if (glodMode == GLOD_DASH)
                    add_row(R_GRAY, "GARIBS", glod_number(glodGaribs), G64_TITLE_OFF);
                if (o->best)
                    add_row(R_GRAY, "BEST", glod_time(glodTime), G64_TITLE_OFF);
                add_row(R_GLOD_NEXT, "NEXT", "", 0);
                break;
            }
            add_row(R_GRAY, "PRIZE", glod_number(o->prize - o->cost), G64_TITLE_OFF);
            if (o->bag)
                add_row(R_GRAY, "GARIB BAG", "", G64_TITLE_OFF);
            if (o->bagBonus > 0)
                add_row(R_GRAY, "BAG BONUS", glod_number(o->bagBonus), G64_TITLE_OFF);
            if (o->newRacer > 0)
                add_row(R_GRAY, "NEW RACER", g64prRacers[o->newRacer - 1].name, G64_TITLE_OFF);
            if (o->circuitPlace > 0)
                add_row(R_GRAY, g64peCircuitNames[s->circuit], glod_place(o->circuitPlace), G64_TITLE_OFF);
            if (o->newCircuit > 0)
                add_row(R_GRAY, "NEW CIRCUIT", g64peCircuitNames[o->newCircuit - 1], G64_TITLE_OFF);
            add_row(R_GLOD_NEXT, o->onward ? "NEXT" : "RETRY", "", 0);
            break;
        }
        case PAGE_GLOD_MODES:
            G64TitlePage(s->name);
            for (k = 0; k < GLOD_MODES; k++)
                add_row(R_GLOD_MODE, glodModes[k], "", 0, k);
            add_row(R_GLOD_CODES, "CODES", "", 0);
            if (g64_podtour_cheats(s))
                add_row(R_GLOD_CHEATS, "CHEATS", "", 0);
            add_row(R_GLOD_DELETE, "DELETE", "", 0);
            break;
        case PAGE_GLOD_SETUP: {
            int level = glodTrack;
            G64TitlePage(glodModes[glodMode]);
            add_row(R_GLOD_TRACK, "TRACK", level >= 0 ? g64peTrackNames[level] : "", G64_TITLE_ARROWS);
            /* A watched race has 16 computer racers, and no racer or parts of the player's. */
            if (glodMode != GLOD_WATCH)
                add_row(R_GLOD_FREE_RACER, "RACER", g64prRacers[glodFreeRacer].name, G64_TITLE_ARROWS);
            add_row(R_GLOD_LAPS, "LAPS", glod_number(glodLaps), G64_TITLE_ARROWS);
            if (glodMode != GLOD_TRIAL) {
                if (glodMode != GLOD_WATCH)
                    add_row(R_GLOD_BOTS, "BOTS", glod_number(glodBots), G64_TITLE_ARROWS);
                add_row(R_GLOD_FREE_DIFF, "DIFFICULTY", glodDiffs[glodFreeDiff], G64_TITLE_ARROWS);
            }
            add_row(R_GLOD_REVERSE, "REVERSE", glodReverse ? "ON" : "OFF", G64_TITLE_ARROWS);
            if (glodMode != GLOD_WATCH)
                add_row(R_GLOD_STOCK, "PARTS", glodStock ? "STOCK" : "MY PARTS", G64_TITLE_ARROWS);
            if (g64_podtour_mirror_open(s))
                add_row(R_GLOD_MIRROR, "MIRROR", glodMirror ? "ON" : "OFF", G64_TITLE_ARROWS);
            if (glodMode != GLOD_TRIAL)
                add_row(R_GLOD_AUTO, "AUTO NEXT", glodAuto ? "ON" : "OFF", G64_TITLE_ARROWS);
            if (level >= 0 && s->best[level] > 0 && glodMode != GLOD_WATCH && glod_timed())
                add_row(R_GRAY, "BEST", glod_time(s->best[level]), G64_TITLE_OFF);
            add_row(R_GLOD_GO, "RACE", "", level >= 0 ? 0 : G64_TITLE_OFF);
            break;
        }
        case PAGE_GLOD_CODE:
            G64TitlePage("CODES");
            add_row(R_GLOD_CODE, "CODE", glodCode, G64_TITLE_TEXT);
            add_row(R_GLOD_CODE_OK, "OK", "", glodCode[0] ? 0 : G64_TITLE_OFF);
            break;
        case PAGE_GLOD_CHEATS: {
            uint32_t found = g64_podtour_cheats(s);
            G64TitlePage("CHEATS");
            for (k = 0; k < G64PT_CHEATS; k++)
                if (found & (1u << k))
                    add_row(R_GLOD_CHEAT, glodCheats[k], glodCheatsOn & (1u << k) ? "ON" : "OFF", G64_TITLE_ARROWS, k);
            break;
        }
        default:
            break;
    }
}

/* Left and right on a garage bar: the next open difficulty, circuit, split or racer. */
static void glod_step(int what, int change) {
    G64PodSlot *s = glod_slot(), cup;
    int k, v;
    switch (what) {
        case R_GLOD_DIFF:
            for (k = 1, v = glodCupDiff; k <= G64PE_DIFFS; k++) {
                v = (glodCupDiff + change * k + G64PE_DIFFS * 4) % G64PE_DIFFS;
                if (g64_podtour_diff_open(s, v))
                    break;
            }
            glodCupDiff = v;
            if (!g64pe_circuit_open(&s->progress, v, glodCupCircuit))
                glodCupCircuit = 0;
            cup = glod_cup();
            glod_cup_show(&cup);
            break;
        case R_GLOD_CIRCUIT:
            for (k = 1, v = glodCupCircuit; k <= G64PE_CIRCUITS; k++) {
                v = (glodCupCircuit + change * k + G64PE_CIRCUITS * 4) % G64PE_CIRCUITS;
                if (g64pe_circuit_open(&s->progress, glodCupDiff, v))
                    break;
            }
            glodCupCircuit = v;
            cup = glod_cup();
            glod_cup_show(&cup);
            break;
        case R_GLOD_SPLIT:
            s->split = (s->split + change + G64PE_SPLITS) % G64PE_SPLITS;
            break;
        case R_GLOD_RACER:
            cup = glod_cup();
            if (cup.race == 0) {
                cup.racer = g64pr_step(cup.racer, change, cup.open);
                if (cup.diff == s->diff && cup.circuit == s->circuit)
                    s->racer = cup.racer;
                glod_cup_show(&cup);
            }
            break;
        case R_GLOD_TRACK: {
            int32_t tracks[G64PE_LEVELS];
            int n = g64_podtour_tracks(s, tracks);
            for (k = 0; k < n && tracks[k] != glodTrack; k++)
                ;
            if (n > 0)
                glodTrack = tracks[((k < n ? k : 0) + change + n) % n];
            return;
        }
        case R_GLOD_FREE_RACER:
            glodFreeRacer = g64pr_step(glodFreeRacer, change, s->open);
            return;
        case R_GLOD_LAPS:
            glodLaps = (glodLaps - 1 + change + 9) % 9 + 1;
            return;
        case R_GLOD_BOTS:
            glodBots = (glodBots + change + 16) % 16;
            return;
        case R_GLOD_FREE_DIFF:
            for (k = 1; k <= G64PE_DIFFS; k++) {
                v = (glodFreeDiff + change * k + G64PE_DIFFS * 4) % G64PE_DIFFS;
                if (g64_podtour_diff_open(s, v))
                    break;
            }
            glodFreeDiff = v;
            return;
        case R_GLOD_REVERSE:
            glodReverse = !glodReverse;
            return;
        case R_GLOD_STOCK:
            glodStock = !glodStock;
            return;
        case R_GLOD_MIRROR:
            glodMirror = !glodMirror;
            return;
        case R_GLOD_AUTO:
            glodAuto = !glodAuto;
            return;
        default:
            return;
    }
    glod_save();
}

/* The panel with the player: the name and the palette, the glove's and the ball's models. Then the friends. */
static void player_panels(void) {
    unsigned g = color_word(G64_MODEL_GLOVE), b = color_word(G64_MODEL_BALL);
    int i;
    /* The glove and the ball stand above the panels when there's room: with one panel. */
    G64TitleGlove(friendCount == 0);
    G64TitlePanel("PLAYER");
    G64TitlePanelRow(!blank(nameText) ? nameText : netplay_name()[0] ? netplay_name() : "PLAYER", choice == CUSTOM ? "CUSTOM" : palettes[choice].name, mark_of(g));
    G64TitlePanelRow("GLOVE", upper(G64ModelLabel(G64_MODEL_GLOVE, model_of(G64_MODEL_GLOVE))), mark_of(g));
    G64TitlePanelRow("BALL", upper(G64ModelLabel(G64_MODEL_BALL, model_of(G64_MODEL_BALL))), mark_of(b));
    if (friendCount > 0) {
        G64TitlePanel("FRIENDS");
        for (i = 0; i < friendCount; i++)
            G64TitlePanelRow(friends[i], "", 0);
    }
}

static const char *origin_of(int from) {
    return from == FROM_SAVE ? "SAVED" : from == FROM_DOWNLOAD ? "DOWNLOADED" : "FOLDER";
}

#define GREEN_MARK (G64_TITLE_COLOR_SET | 0x50E050u)
#define GRAY_MARK (G64_TITLE_COLOR_SET | 0x606060u)
#define RED_MARK (G64_TITLE_COLOR_SET | 0xE05050u)

/* A pack's level as its rows show it. */
static const char *pack_level_label(int level) {
    if (level == PACK_ALL_LEVELS)
        return "ALL LEVELS";
    return level >= 0 ? upper(g64_level_name(level)) : "";
}

/* The first pack of i's group in the list, or i for a pack without a group. */
static int group_first(int i) {
    int j;
    if (!packList[i].group[0])
        return i;
    for (j = 0; j < i; j++)
        if (!strcmp(packList[j].group, packList[i].group))
            return j;
    return i;
}

/* The pack that the bar of i's group opens: the chosen one if it is in the group, else the one last shown, else
   the group's first. */
static char groupShown[1024];
static int group_member(int i) {
    int j;
    if (!packList[i].group[0])
        return i;
    if (packChoice >= 0 && !strcmp(packList[packChoice].group, packList[i].group))
        return packChoice;
    for (j = 0; j < packCount; j++)
        if (!strcmp(packList[j].dir, groupShown) && !strcmp(packList[j].group, packList[i].group))
            return j;
    return group_first(i);
}

/* The next pack of m's group after it (step 1) or before it (step -1), round the group. The order is that of the
   folders' names: the list itself starts with the chosen pack. */
static int group_step(int m, int step) {
    int j, next = -1, end = m;
    for (j = 0; j < packCount; j++) {
        if (strcmp(packList[j].group, packList[m].group) != 0)
            continue;
        if (strcmp(packList[j].real, packList[m].real) * step > 0 &&
            (next < 0 || strcmp(packList[j].real, packList[next].real) * step < 0))
            next = j;
        if (strcmp(packList[j].real, packList[end].real) * step < 0)
            end = j;
    }
    return next >= 0 ? next : end;
}

/* An option's value as its bar shows it: the value's name, or the number and the script's unit. */
static const char *option_text(const pack_entry *e, int k) {
    static char t[32];
    g64_pack_option_text(&e->opts[k], e->optValue[k], t, sizeof t);
    return t;
}

/* A pack's option rows: a bar for each option, and a bar for each flag of an option with flags. A row's number is
   the option's, plus 256 times the flag's number and one. The texts stay as they are until the page is built
   again. */
static void option_rows(int m) {
    static char flagName[G64_PACK_OPTIONS * G64_OPTION_MAX_NAMES][G64_OPTION_NAME];
    int k, b, n = 0;
    for (k = 0; k < G64_PACK_OPTIONS; k++) {
        const g64_pack_option *o = &packList[m].opts[k];
        if (!o->set || o->hidden)
            continue;
        if (!o->flags) {
            add_row(R_MOD_OPTION, o->label, option_text(&packList[m], k), G64_TITLE_ARROWS, k);
            continue;
        }
        for (b = 0; b < o->flags; b++, n++) {
            g64_pack_option_flag(o, b, flagName[n], sizeof flagName[n]);
            add_row(R_MOD_OPTION, flagName[n], (packList[m].optValue[k] >> b) & 1 ? "ON" : "OFF", G64_TITLE_ARROWS,
                    k | (b + 1) << 8);
        }
    }
}

/* 1 when a pack declares an option. */
static int pack_has_options(int m) {
    int k;
    for (k = 0; m >= 0 && m < packCount && k < G64_PACK_OPTIONS; k++)
        if (packList[m].opts[k].set && !packList[m].opts[k].hidden)
            return 1;
    return 0;
}

/* The values that the host has set for the options of the pack in dir, in values, with a bit in the result for each
   option the pack declares. */
static unsigned dir_options(const char *dir, int values[G64_PACK_OPTIONS]) {
    unsigned set = 0;
    int i, k;
    for (k = 0; k < G64_PACK_OPTIONS; k++)
        values[k] = 0;
    for (i = 0; dir && i < packCount; i++) {
        if (strcmp(packList[i].dir, dir) != 0)
            continue;
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (packList[i].opts[k].set) {
                values[k] = packList[i].optValue[k];
                set |= 1u << k;
            }
        break;
    }
    return set;
}

/* Gives the online program the values of the add-ons' options for the game that starts now. */
static void send_addon_options(void) {
    const char *dirs[ADDONS_MAX];
    int values[G64_PACK_OPTIONS], i, n = addons_given(dirs);
    for (i = 0; i < n; i++) {
        unsigned set = dir_options(dirs[i], values);
        netplay_set_addon_options(i, values, set);
    }
}

/* Gives the online program the values of the pack in dir (NULL: none) for the game that starts now. */
static void send_options(const char *dir) {
    int values[G64_PACK_OPTIONS], k, i;
    unsigned set = 0;
    if (glodUse) {
        glodUse = 0;
        netplay_set_pack_options(glodValues, glodSet);
        return;
    }
    for (k = 0; k < G64_PACK_OPTIONS; k++)
        values[k] = 0;
    for (i = 0; dir && i < packCount; i++) {
        if (strcmp(packList[i].dir, dir) != 0)
            continue;
        for (k = 0; k < G64_PACK_OPTIONS; k++) {
            if (packList[i].opts[k].set) {
                values[k] = packList[i].optValue[k];
                set |= 1u << k;
            }
        }
        break;
    }
    netplay_set_pack_options(values, set);
}

/* Back in the lobby: the host may have changed the options during the game. The start screen takes the values of the
   pack's options (addon -1) or an add-on's, as OPTIONS sets them. */
static int options_from_session(int m, int addon) {
    int values[G64_PACK_OPTIONS], k, v, changed = 0;
    if (m < 0 || m >= packCount || !netplay_next_options(addon, values))
        return 0;
    for (k = 0; k < G64_PACK_OPTIONS; k++) {
        const g64_pack_option *o = &packList[m].opts[k];
        if (!o->set || o->hidden)
            continue;
        v = g64_pack_option_clamp(o, values[k]);
        changed |= v != packList[m].optValue[k];
        packList[m].optValue[k] = v;
    }
    return changed;
}

static void all_options_from_session(void) {
    const char *dirs[ADDONS_MAX];
    int i, n = addons_given(dirs), changed = options_from_session(packChoice, -1);
    for (i = 0; i < n; i++)
        changed |= options_from_session(pack_by_dir(dirs[i]), i);
    if (changed)
        save_mod_options();
}

/* The level a pack's rows show: its own level, or the start level of a pack of a script alone. */
static int pack_shown_level(const pack_entry *e) {
    return e->level == PACK_ALL_LEVELS && e->start >= 0 ? e->start : e->level;
}

/* A pack's panel rows TYPE, FROM and PLAYERS: a level pack or a game mode, where it comes from, and the fewest
   players it needs. */
static void pack_kind_rows(const pack_entry *e) {
    G64TitlePanelRow("TYPE", e->level == PACK_ALL_LEVELS ? "GAME MODE" : "LEVEL PACK", 0);
    G64TitlePanelRow("FROM", origin_of(e->from), 0);
    if (e->players > 1) {
        char n[16];
        snprintf(n, sizeof n, "%d+", e->players);
        G64TitlePanelRow("PLAYERS", n, 0);
    }
}

/* MODS's panel for the highlighted bar: the pack's name, what it is, and its facts. NONE (-1) has its own words.
   -2 shows nothing. */
static void pack_panels(int shown) {
    const pack_entry *e;
    if (shown == -1) {
        G64TitlePanel("NONE");
        G64TitlePanelText("Glover as it was meant to be played.");
        if (packChoice < 0 && addonSelCount == 0)
            G64TitlePanelRow("CHOSEN", "", GREEN_MARK);
        return;
    }
    if (shown < 0 || shown >= packCount)
        return;
    e = &packList[shown];
    G64TitlePanel(e->name);
    if (e->about[0])
        G64TitlePanelText(e->about);
    pack_kind_rows(e);
    if (pack_shown_level(e) >= 0 || e->level == PACK_ALL_LEVELS)
        G64TitlePanelRow("LEVEL", pack_level_label(pack_shown_level(e)), 0);
    if (e->checked)
        G64TitlePanelRow("CHECK", e->check, e->checked > 0 ? GREEN_MARK : RED_MARK);
    if (shown == packChoice)
        G64TitlePanelRow("CHOSEN", "", GREEN_MARK);
}

/* The pack whose page shows, as its number in packList, or -1 when it's gone. */
static int mod_index(const launcher *L) {
    return pack_by_dir(L->modDir);
}

/* The facts on a pack's page: where it comes from, its level, whether it holds game data, and its check. */
static void mod_panel(int i) {
    const pack_entry *e = &packList[i];
    G64TitlePanel(e->name);
    if (e->about[0])
        G64TitlePanelText(e->about);
    pack_kind_rows(e);
    if (pack_shown_level(e) >= 0 || e->level == PACK_ALL_LEVELS)
        G64TitlePanelRow("LEVEL", pack_level_label(pack_shown_level(e)), 0);
    if (e->gameData >= 0)
        G64TitlePanelRow("GAME DATA", e->gameData ? "YES" : "NO", 0);
    if (e->checked)
        G64TitlePanelRow("CHECK", e->check, e->checked > 0 ? GREEN_MARK : RED_MARK);
    if (i == packChoice)
        G64TitlePanelRow("CHOSEN", "", GREEN_MARK);
}

/* A swap pack's panel: its name, what swap.txt says of it, and its pictures, or why it can't be used. */
static void swap_panel(int i) {
    const g64_swap_pack *sp;
    int n = g64_swaps_list(&sp);
    char text[24];
    if (i < 0 || i >= n)
        return;
    sp += i;
    G64TitlePanel(sp->ok ? sp->info.name : sp->folder);
    if (sp->ok && sp->info.description[0])
        G64TitlePanelText(sp->info.description);
    if (sp->ok && sp->info.author[0])
        G64TitlePanelRow("AUTHOR", sp->info.author, 0);
    if (sp->ok && sp->info.version[0])
        G64TitlePanelRow("VERSION", sp->info.version, 0);
    if (sp->on && sp->ok) {
        snprintf(text, sizeof text, "%d", sp->used);
        G64TitlePanelRow("PICTURES", text, 0);
        if (sp->sounds > 0) {
            snprintf(text, sizeof text, "%d", sp->soundsUsed);
            G64TitlePanelRow("SOUNDS", text, 0);
        }
        if (sp->models > 0) {
            snprintf(text, sizeof text, "%d", sp->modelsUsed);
            G64TitlePanelRow("MODELS", text, 0);
        }
    }
    if (sp->why[0])
        G64TitlePanelText(sp->why);
}

static void choose_pack(launcher *L, int next, const unsigned char *rom, unsigned long romSize);
/* While the session waits: 1 while HOSTING's choice of pack isn't the session's yet, and when it last changed. */
static int lobbyPackWait;
static unsigned lobbyPackAt;
#include "g64custompage.h"

/* On JOINING: the host's choices for the next game, from the room's list. Each custom option that isn't at its
   default has a row. names is how many rows the panel of players has: the two panels share the right side, from the
   tag down, and the other styles' notes stand there too (g64title.c, note_places). */
static void setup_panel(launcher *L, int names) {
    netplay_setup s;
    char text[32];
    int i, changed = 0, rules, all, left;
    int room = (port_setting(PORT_SET_MENU_STYLE) == G64_TITLE_STYLE_GLOVER ? 11
                : netplay_pack_asking()                                     ? 6
                                                                            : 9) - names;
    room = room > 8 ? 8 : room; /* a panel's rows (g64title.c, PANEL_ROWS) */
    if (L->hosting || L->leaveAsk || !netplay_lobby_setup(&s))
        return;
    for (i = 0; i < G64C_COUNT; i++)
        if (s.custom[i] != g64CustomDefs[i].def)
            changed++;
    /* The rules show while there is room for them all. Else those at their defaults go first, then the last of the
       options, and CUSTOM says how many. With the most players there is room for two rows: LEVEL goes for CUSTOM. */
    rules = 3 + (changed ? changed : 1);
    all = rules <= room - 2;
    if (!all)
        rules = (s.normalBall != 0) + (s.anyBall != 0) + (s.anyWorld != 0) + changed;
    G64TitlePanel("NEXT GAME");
    if (room > 2 || rules == 0)
        G64TitlePanelRow("LEVEL", upper(netplay_level_name(s.level)), 0);
    G64TitlePanelRow("PACK", s.pack[0] ? s.pack : "NONE", 0);
    room = room > 2 ? room - 2 : 1;
    left = rules <= room ? rules : room - 1;
    if ((all || s.normalBall) && left > 0 && left--)
        G64TitlePanelRow("BALL CONTROLS", s.normalBall ? "NORMAL" : "EASY", 0);
    if ((all || s.anyBall) && left > 0 && left--)
        G64TitlePanelRow("BALLS", s.anyBall ? "SHARED" : "OWN", 0);
    if ((all || s.anyWorld) && left > 0 && left--)
        G64TitlePanelRow("WORLDS", s.anyWorld ? "ANY" : "TOGETHER", 0);
    if (all && !changed)
        G64TitlePanelRow("CUSTOM", "DEFAULT", 0);
    for (i = 0; i < G64C_COUNT; i++)
        if (s.custom[i] != g64CustomDefs[i].def && left > 0 && left--) {
            g64_custom_text(i, s.custom[i], text, sizeof text);
            G64TitlePanelRow(g64CustomDefs[i].label, text, 0);
        }
    if (rules > room) {
        snprintf(text, sizeof text, "+%d", rules - (room - 1));
        G64TitlePanelRow("CUSTOM", text, 0);
    }
    if (getenv("G64_LAUNCHER_LOG")) {
        /* For tests: the host's choices, when they change. */
        static char said[600];
        char line[600];
        size_t at = (size_t)snprintf(line, sizeof line, "start screen next game: level %d, pack %s, balls %s",
                                     s.level, s.pack[0] ? s.pack : "NONE", s.anyBall ? "SHARED" : "OWN");
        for (i = 0; i < G64C_COUNT && at < sizeof line; i++)
            if (s.custom[i] != g64CustomDefs[i].def) {
                g64_custom_text(i, s.custom[i], text, sizeof text);
                at += (size_t)snprintf(line + at, sizeof line - at, ", %s %s", g64CustomDefs[i].label, text);
            }
        if (strcmp(said, line) != 0) {
            snprintf(said, sizeof said, "%s", line);
            printf("%s\n", line);
            fflush(stdout);
        }
    }
}

/* Builds the page's rows and text for the game to draw. With adjust, it returns 0 when the window of rows had to
   move: the page is then built again. The rows' words are in capitals, as the game writes its own menu items. The
   page has no help lines: only the rows, their values, the room code while hosting, how the wait goes, an error,
   the facts about a level pack that the player is asked to take, and on MODS what each pack is (its about.txt). */
/* The bar UPDATE's value, empty when it doesn't show. */
static char updateValue[24];

static int build_once(launcher *L, int adjust) {
    const char *room = netplay_room_code();
    int i, samePage;
    static int asking;

    /* The host's pack was answered, or its offer went: the second of two quick presses must not take the bar that
       comes next. */
    if (asking && !netplay_pack_asking())
        quiet_start(L);
    asking = netplay_pack_asking();
    /* While the session waits, the host may open CUSTOM and the pack's OPTIONS from HOSTING. */
    if (!(L->connecting && L->hosting && netplay_lobby_host()))
        L->waitSub = 0;
    if (L->connecting)
        L->page = L->waitSub ? L->waitSub : PAGE_WAIT;
    samePage = L->page == builtPage;
    if (L->page == PAGE_JOIN)
        L->optTop = 0;
    {
        /* The bar UPDATE comes when the check ends, while the page may show: the choice stays on its row. */
        char v[24];
        if (!g64_update_bar(v, sizeof v))
            v[0] = 0;
        if (!!v[0] != !!updateValue[0] && L->page == PAGE_MAIN && samePage && L->selectWhat < 0 && L->selected >= 0
            && L->selected < rowCount)
            L->selectWhat = rows[L->selected].what;
        /* The first page opens on SINGLEPLAYER, also with the bar: a quick A doesn't start an update. */
        if (v[0] && L->page == PAGE_MAIN && !samePage && L->selectWhat < 0 && L->selected <= 0)
            L->selectWhat = R_SINGLE_PAGE;
        if (strcmp(v, updateValue) != 0 && getenv("G64_LAUNCHER_LOG")) {
            /* A test: G64_LAUNCHER_LOG=1 prints the bar's value when it changes. */
            printf("start screen update: %s\n", v[0] ? v : "none");
            fflush(stdout);
        }
        snprintf(updateValue, sizeof updateValue, "%s", v);
    }
    rowCount = 0;
    rowAll = 0;
    rowFirst = L->optTop;
    rowWhat = L->selectWhat;
    rowWhatAt = -1;
    G64TitleLayout(1);
    switch (L->page) {
        case PAGE_MAIN:
            G64TitlePage("");
            /* UPDATE comes first when a newer release is out (src/update/update.h). Its value is the release's
               version, then the download's percent and how the install goes. */
            if (updateValue[0])
                add_row(R_UPDATE, "UPDATE", updateValue, 0);
            add_row(R_SINGLE_PAGE, "SINGLEPLAYER", "", 0);
            add_row(R_MULTI_PAGE, "MULTIPLAYER", "", 0);
            add_row(R_EDITOR_PAGE, "LEVEL EDITOR", "", 0);
            add_row(R_SETTINGS_PAGE, "SETTINGS", "", 0);
            add_row(R_MODS_PAGE, "MODS", "", 0);
            add_row(R_QUIT, "EXIT", "", 0);
            player_panels();
            break;
        case PAGE_SINGLE: {
            /* CONTINUE: solo goes on at once with the file it played last. NEW GAME: solo's file select with its
               NEW GAME pressed, where the player picks the file and types the name. Both are the game as it is,
               without practice's tools. PRACTICE holds the one-player sessions, which have them. STUDIO is the game
               with the studio's timeline and windows. The first page keeps its six bars: PRACTICE and STUDIO are
               here. */
            int last = solo_last();
            G64TitlePage("SINGLEPLAYER");
            add_row(R_CONTINUE, "CONTINUE", last >= 0 && L->files[last].used ? L->files[last].name : "",
                    last >= 0 && L->files[last].used ? G64_TITLE_CUT : G64_TITLE_OFF);
            add_row(R_NEW_GAME, "NEW GAME", "", 0);
            add_row(R_PRACTICE_PAGE, "PRACTICE", "", 0);
            add_row(R_STUDIO, "STUDIO", "", 0);
            add_row(R_CUSTOM_PAGE, "CUSTOM", "", 0);
            add_row(R_AP_PAGE, "ARCHIPELAGO", "", 0);
            if (glod_pack() >= 0)
                add_row(R_GLOD_PAGE, "GLOD", "", 0);
            add_row(R_OPTIONS_PAGE, "OPTIONS", "", 0);
            player_panels();
            break;
        }
        case PAGE_GLOD:
        case PAGE_GLOD_NEW:
        case PAGE_GLOD_GARAGE:
        case PAGE_GLOD_PARTS:
        case PAGE_GLOD_LINE:
        case PAGE_GLOD_JUNK:
        case PAGE_GLOD_RESULT:
        case PAGE_GLOD_MODES:
        case PAGE_GLOD_SETUP:
        case PAGE_GLOD_CODE:
        case PAGE_GLOD_CHEATS:
            if (L->page == PAGE_GLOD_MODES && L->deleteAsk) {
                /* DELETE asks first, as on a pack's page in MODS. */
                G64TitlePage("DELETE?");
                add_row(R_DELETE_YES, "YES", "", 0);
                add_row(R_DELETE_NO, "NO", "", 0);
            } else {
                glod_rows(L->page);
            }
            player_panels();
            break;
        case PAGE_PRACTICE:
            /* LEVEL SELECT and CHEATS play a save file alone with the online game's rules, LOAD PACK a pack. Each
               has practice's tools: the pause menu's Practice. */
            G64TitlePage("PRACTICE");
            add_row(R_LEVEL_SELECT, "LEVEL SELECT", "", 0);
            add_row(R_CHEATS, "CHEATS", "", 0);
            add_row(R_LOAD_PAGE, "LOAD PACK", "", packCount > 0 ? 0 : G64_TITLE_OFF);
            player_panels();
            break;
        case PAGE_AP: {
            /* Archipelago (docs/archipelago.md): the server, the slot's name and the room's password, then CONNECT.
               The password shows as stars. */
            char stars[sizeof apPassword];
            size_t k, n = strlen(apPassword);
            for (k = 0; k < n; k++)
                stars[k] = '*';
            stars[n] = 0;
            G64TitlePage("ARCHIPELAGO");
            add_row(R_AP_SERVER, "SERVER", apServer, G64_TITLE_TEXT | G64_TITLE_CASE);
            add_row(R_AP_SLOT, "SLOT", apSlot, G64_TITLE_TEXT | G64_TITLE_CASE);
            add_row(R_AP_PASSWORD, "PASSWORD", stars, G64_TITLE_TEXT | G64_TITLE_CASE);
            /* While it connects the row stays lit: the cursor stays on it, and B stops the connection. CONNECT is
               gray until SERVER holds an address that can be connected to: "archipelago.gg:" alone has no port. */
            add_row(R_AP_CONNECT, apWaiting ? "CONNECTING" : "CONNECT", "",
                    apWaiting || (ap_client_address_ok(apServer) && apSlot[0]) ? 0 : G64_TITLE_OFF);
            /* A new run's start: YES keeps the castle intro or Mr Tip's first tip. */
            {
                G64SettingRow r;
                for (i = R_AP_INTRO; i <= R_AP_TIP; i++)
                    if (setting_row(G64_SETTINGS_TITLE_PLAYER, i, &r))
                        add_row(r.id, r.label, r.value, r.flags);
            }
            break;
        }
        case PAGE_FILES:
            /* The six files with their levels done. An empty file plays as a new game: its bar isn't gray. The
               row's room is the file's number. */
            G64TitlePage("SAVE FILE");
            for (i = 0; i < NETPLAY_SAVE_FILES; i++) {
                char done[8];
                snprintf(done, sizeof done, "%d/30", L->files[i].levels);
                add_row(R_FILE, L->files[i].used ? L->files[i].name : "EMPTY", L->files[i].used ? done : "", 0, i);
            }
            break;
        case PAGE_PLAY: {
            /* The levels as on EDIT LEVEL. The row's room is the level's number. */
            G64TitlePage(singleTool == NETPLAY_SINGLE_CHEATS ? "CHEATS" : "LEVEL SELECT");
            for (i = 0; i < EDITOR_LEVELS; i++)
                if (editable(i))
                    add_row(R_PLAY_LEVEL, upper(netplay_level_name(i)), "", 0, i);
            break;
        }
        case PAGE_LOAD: {
            /* Every pack by its name. The row's room is the pack's number in packList. The chosen pack's level and
               facts are in its panel, as on MODS. */
            G64TitlePage("LOAD PACK");
            if (packCount == 0)
                add_row(R_GRAY, "NONE", "", G64_TITLE_OFF);
            for (i = 0; i < packCount; i++) {
                /* A group's packs are one bar, as on MODS: the pack that MODS's page has picked in the group. */
                int m = group_member(i), lv = packList[m].level;
                if (group_first(i) != i)
                    continue;
                add_row(R_LOAD_PACK, packList[i].group[0] ? packList[i].group : packList[i].name, "",
                        lv >= 0 || lv == PACK_ALL_LEVELS ? 0 : G64_TITLE_OFF, m);
            }
            break;
        }
        case PAGE_MULTI:
            G64TitlePage("MULTIPLAYER");
            add_row(R_HOST_PAGE, "HOST GAME", "", 0);
            add_row(R_JOIN_PAGE, "JOIN GAME", "", 0);
            player_panels();
            break;
        case PAGE_EDITOR:
            G64TitlePage("LEVEL EDITOR");
            add_row(R_CANVAS, "CANVAS", "", 0);
            add_row(R_LEVELS_PAGE, "EDIT LEVEL", "", 0);
            add_row(R_PACKS_PAGE, "EDIT PACK", "", packCount > 0 ? 0 : G64_TITLE_OFF);
            add_row(R_SAVES_PAGE, "MY LEVELS", "", editor_packs(PAGE_SAVES, NULL) > 0 ? 0 : G64_TITLE_OFF);
            break;
        case PAGE_LEVELS: {
            /* The levels by their names, the hubs last: they hold little to edit. The row's room is the level's
               number. */
            G64TitlePage("EDIT LEVEL");
            for (i = 0; i < EDITOR_LEVELS; i++) {
                int lv = (i + EDITOR_HUBS) % EDITOR_LEVELS;
                if (editable(lv))
                    add_row(R_EDIT_LEVEL, upper(netplay_level_name(lv)), "", 0, lv);
            }
            break;
        }
        case PAGE_PACKS:
        case PAGE_SAVES: {
            /* The packs, the ones the editor opens first. The row's room is the pack's number in packList. A pack
               the editor doesn't open is gray, last. */
            int list[PACKS_MAX], n = editor_packs(L->page, list);
            G64TitlePage(L->page == PAGE_PACKS ? "EDIT PACK" : "MY LEVELS");
            if (n == 0)
                add_row(R_GRAY, "NONE", "", G64_TITLE_OFF);
            /* The bar holds the name alone. The panel shows the level. */
            for (i = 0; i < n; i++)
                add_row(R_EDIT_PACK, packList[list[i]].name, "", pack_editable(list[i]) ? 0 : G64_TITLE_OFF, list[i]);
            break;
        }
        case PAGE_PACK_LEVELS: {
            /* A pack of a script alone plays in the game's own levels: the levels as on LEVEL SELECT, under the
               title LEVEL. The panel names the pack. The row's room is the level's number. */
            int m = pack_by_dir(L->playDir);
            if (m < 0) {
                L->page = packLevelsFrom;
                G64TitlePage("");
                break;
            }
            G64TitlePage("LEVEL");
            for (i = 0; i < EDITOR_LEVELS; i++)
                if (editable(i))
                    add_row(R_PACK_LEVEL, upper(netplay_level_name(i)), "", 0, i);
            break;
        }
        case PAGE_SETTINGS:
            G64TitlePage("SETTINGS");
            add_row(R_APPEARANCE_PAGE, "APPEARANCE", "", 0);
            add_row(R_CAMERA_PAGE, "CAMERA", "", 0);
            add_row(R_ONLINE_PAGE, "ONLINE", "", 0);
            add_row(R_CONTROLS, "CONTROLS", "", 0);
            add_row(R_PICTURE, "GRAPHICS", "", 0);
            add_row(R_SOUND, "AUDIO", "", 0);
            break;
        case PAGE_MODS: {
            G64TitlePage("MODS");
            /* NONE and each pack. The row's room is the pack's number, -1 for none. */
            /* The chosen row, NONE included, says CHOSEN. A click on NONE turns every mod off. */
            add_row(R_MOD, "NONE", packChoice < 0 && addonSelCount == 0 ? "CHOSEN" : "", 0, -1);
            for (i = 0; i < packCount; i++) {
                /* A group's packs are one bar, where the group's first pack is. Its room is the pack it opens. */
                int m = group_member(i);
                const char *value;
                if (group_first(i) != i)
                    continue;
                value = m == packChoice ? "CHOSEN" : addon_at(m) >= 0 ? "ADDED" : packList[m].check;
                add_row(R_MOD, packList[i].group[0] ? packList[i].group : packList[i].name, value, 0, m);
            }
            add_row(R_SWAPS_PAGE, "SWAPS", "", 0);
            {
                /* A test: G64_LAUNCHER_LOG=1 prints the list of packs when it changes. */
                static char said[PACKS_MAX * 56 + 32], line[sizeof said];
                int n = snprintf(line, sizeof line, "start screen mods:");
                for (i = 0; i < packCount && n > 0 && (size_t)n < sizeof line; i++)
                    n += snprintf(line + n, sizeof line - (size_t)n, " %s%s%s%s;", packList[i].name,
                                  packList[i].check[0] ? " (" : "", packList[i].check, packList[i].check[0] ? ")" : "");
                if (getenv("G64_LAUNCHER_LOG") && strcmp(said, line) != 0) {
                    snprintf(said, sizeof said, "%s", line);
                    printf("%s\n", line);
                    fflush(stdout);
                }
            }
            break;
        }
        case PAGE_SWAPS: {
            /* The swap packs in the order of the list, each ON or OFF. The row's room is the pack's place. A pack
               whose swap.txt can't be read is gray. */
            const g64_swap_pack *sp;
            int n = g64_swaps_list(&sp);
            char line[1600];
            int k = snprintf(line, sizeof line, "start screen swaps:");
            G64TitlePage("SWAPS");
            if (n == 0)
                add_row(R_GRAY, "NONE", "", G64_TITLE_OFF);
            for (i = 0; i < n; i++) {
                add_row(R_SWAP, sp[i].ok ? sp[i].info.name : sp[i].folder, !sp[i].ok ? "" : sp[i].on ? "ON" : "OFF",
                        sp[i].ok ? 0 : G64_TITLE_OFF, i);
                if (k > 0 && (size_t)k < sizeof line)
                    k += snprintf(line + k, sizeof line - (size_t)k, " %s %s;", sp[i].folder, sp[i].on ? "on" : "off");
            }
            {
                /* A test: G64_LAUNCHER_LOG=1 prints the list when it changes. */
                static char said[1600];
                if (getenv("G64_LAUNCHER_LOG") && strcmp(said, line) != 0) {
                    snprintf(said, sizeof said, "%s", line);
                    printf("%s\n", line);
                    fflush(stdout);
                }
            }
            break;
        }
        case PAGE_SWAP: {
            /* A swap pack's page: USE turns it on or off, MOVE UP and MOVE DOWN change its place on the list. */
            const g64_swap_pack *sp;
            int n = g64_swaps_list(&sp), at = L->swapAt;
            if (at < 0 || at >= n) {
                L->page = PAGE_SWAPS;
                G64TitlePage("SWAPS");
                break;
            }
            G64TitlePage(sp[at].ok ? sp[at].info.name : sp[at].folder);
            add_row(R_SWAP_USE, "USE", sp[at].on ? "ON" : "OFF", sp[at].ok ? 0 : G64_TITLE_OFF, at);
            add_row(R_SWAP_UP, "MOVE UP", "", at > 0 ? 0 : G64_TITLE_OFF, at);
            add_row(R_SWAP_DOWN, "MOVE DOWN", "", at < n - 1 ? 0 : G64_TITLE_OFF, at);
            break;
        }
        case PAGE_MOD: {
            /* A pack's page: CHOOSE (for HOST GAME), PLAY (alone, as LOAD PACK), EDIT (as EDIT PACK), CHECK and
               DELETE. Only a pack the player owns can be deleted. DELETE asks first, with NO chosen. */
            int m = mod_index(L);
            if (m < 0) {
                L->page = PAGE_MODS;
                L->deleteAsk = 0;
                G64TitlePage("MODS");
                break;
            }
            if (L->deleteAsk) {
                G64TitlePage("DELETE?");
                add_row(R_DELETE_YES, "YES", "", 0);
                add_row(R_DELETE_NO, "NO", "", 0);
            } else {
                int lv = packList[m].level, k;
                G64TitlePage(packList[m].group[0] ? packList[m].group : packList[m].name);
                /* A group's page steps through its packs. */
                if (packList[m].group[0])
                    add_row(R_MOD_PICK, packList[m].pick[0] ? packList[m].pick : "MODE",
                            packList[m].variant[0] ? packList[m].variant : packList[m].name,
                            G64_TITLE_ARROWS, m);
                /* After a failed CHECK the pack can't be chosen or played. A chosen pack can still be taken back. */
                int broken = packList[m].checked < 0;
                add_row(R_MOD_CHOOSE, "CHOOSE", m == packChoice ? "CHOSEN" : "",
                        broken && m != packChoice ? G64_TITLE_OFF : 0, m);
                /* A pack of a script alone may also play as an add-on, with the chosen pack. */
                if (lv == PACK_ALL_LEVELS)
                    add_row(R_MOD_ADD, "ADD", addon_at(m) >= 0 ? "ADDED" : "",
                            addon_at(m) < 0 && (broken || m == packChoice || addonSelCount >= ADDONS_MAX) ? G64_TITLE_OFF
                                                                                                            : 0,
                            m);
                add_row(R_MOD_PLAY, "PLAY", "", (lv >= 0 || lv == PACK_ALL_LEVELS) && !broken ? 0 : G64_TITLE_OFF, m);
                option_rows(m);
                add_row(R_MOD_EDIT, "EDIT", "", lv >= 0 && editable(lv) ? 0 : G64_TITLE_OFF, m);
                add_row(R_MOD_CHECK, "CHECK", packList[m].check, 0, m);
                add_row(R_MOD_DELETE, "DELETE", "", packList[m].owned ? 0 : G64_TITLE_OFF, m);
            }
            {
                /* A test: G64_LAUNCHER_LOG=1 prints the pack's page when it changes: its facts and its gray bars. */
                static char said[1200];
                char line[1200];
                snprintf(line, sizeof line, "start screen pack: %s, %s, game data %s, gray:%s%s%s%s", packList[m].name,
                         origin_of(packList[m].from),
                         packList[m].gameData > 0 ? "YES" : packList[m].gameData == 0 ? "NO" : "-",
                         packList[m].checked < 0 && m != packChoice ? " CHOOSE" : "",
                         (packList[m].level >= 0 || packList[m].level == PACK_ALL_LEVELS) && packList[m].checked >= 0
                             ? "" : " PLAY",
                         packList[m].level >= 0 && editable(packList[m].level) ? "" : " EDIT",
                         packList[m].owned ? "" : " DELETE");
                if (getenv("G64_LAUNCHER_LOG") && strcmp(said, line) != 0) {
                    snprintf(said, sizeof said, "%s", line);
                    printf("%s\n", line);
                    fflush(stdout);
                }
            }
            break;
        }
        case PAGE_HOST_OPTIONS: {
            /* The options of HOST GAME's pack: the same bars as on the pack's page in MODS. */
            int m = mod_index(L);
            if (m < 0 || m != packChoice) {
                L->page = PAGE_HOST;
                G64TitlePage("HOST GAME");
                break;
            }
            G64TitlePage(packList[m].name);
            option_rows(m);
            break;
        }
        case PAGE_HOST: {
            char n[8];
            snprintf(n, sizeof n, "%d", L->wanted);
            G64TitlePage("HOST GAME");
#define ROW(...) add_row(__VA_ARGS__)
            /* The bars in the order of their use: what most hosts set, START, then the game's rules. */
            ROW(R_PLAYERS, "PLAYERS", n, G64_TITLE_ARROWS);
            /* The level the game starts in, by the names of the list of players. */
            ROW(R_LEVEL, "LEVEL", netplay_level_name(netplay_host_level()), G64_TITLE_ARROWS);
            /* A pack made from a level of the game stays on this machine: its name is orange, and START is gray.
               SOLO plays it. */
            {
                /* The chosen pack, and how many add-ons play with it. */
                char packName[48];
                if (addonSelCount > 0)
                    snprintf(packName, sizeof packName, "%s +%d", packChoice >= 0 ? packList[packChoice].name : "NONE",
                             addonSelCount);
                else
                    snprintf(packName, sizeof packName, "%s", packChoice >= 0 ? packList[packChoice].name : "NONE");
                ROW(R_PACK, "PACK", packName,
                    (packCount > 0 ? G64_TITLE_ARROWS : G64_TITLE_OFF) | (packLocal ? G64_TITLE_HERE : 0));
            }
            {
                /* A test: G64_LAUNCHER_LOG=1 prints whether the chosen pack stays on this machine, when it changes. */
                static int said = -1;
                if (getenv("G64_LAUNCHER_LOG") && packChoice >= 0 && said != packLocal) {
                    said = packLocal;
                    printf("start screen: the pack %s\n", packLocal ? "stays on this machine" : "can be sent");
                    fflush(stdout);
                }
            }
            ROW(R_HOST, "START", "", packLocal ? G64_TITLE_OFF : 0);
            /* With a pack: the pack's level alone, at once (--try-pack). */
            if (packChoice >= 0)
                ROW(R_TRY, "SOLO", "", 0);
            /* The chosen pack's options, on a page of their own. */
            if (pack_has_options(packChoice))
                ROW(R_HOST_OPTIONS, "OPTIONS", "", 0);
            ROW(R_BALL_CONTROLS, "BALL CONTROLS", netplay_host_normal_ball() ? "NORMAL" : "EASY", G64_TITLE_ARROWS);
            ROW(R_ANY_BALL, "BALLS", netplay_host_any_ball() ? "SHARED" : "OWN", G64_TITLE_ARROWS);
            ROW(R_ANY_WORLD, "WORLDS", netplay_host_any_world() ? "ANY" : "TOGETHER", G64_TITLE_ARROWS);
            ROW(R_LISTED, "LISTED", netplay_public() ? "YES" : "NO", G64_TITLE_ARROWS);
            if (netplay_public())
                ROW(R_TITLE, "TITLE", L->title, G64_TITLE_TEXT);
            ROW(R_CUSTOM_PAGE, "CUSTOM", custom_host_label(), 0);
#undef ROW
            break;
        }
        case PAGE_JOIN: {
            /* The open games below the code: as many as fit, from roomTop on. Moving past the last one shows the
               next. */
            int n = netplay_rooms_count();
            if (L->roomTop > n - ROOMS_SHOWN)
                L->roomTop = n - ROOMS_SHOWN;
            if (L->roomTop < 0)
                L->roomTop = 0;
            G64TitlePage("JOIN GAME");
            add_row(R_CODE, "CODE", L->code, G64_TITLE_TEXT);
            add_row(R_JOIN, "JOIN", "", strlen(L->code) == NETPLAY_ROOM_CODE ? 0 : G64_TITLE_OFF);
            /* The list's state when it has no game: gray, as a label. */
            if (netplay_rooms_offline())
                add_row(R_ROOM_NONE, "OFFLINE", "", G64_TITLE_OFF);
            else if (n == 0)
                add_row(R_ROOM_NONE, "NO GAMES", "", G64_TITLE_OFF);
            /* Each game by its host's title. The chosen game's players and ping are in the panel. */
            for (i = L->roomTop; i < n && rowCount < rows_shown(); i++) {
                const net_room *r = netplay_room(i);
                add_row(R_ROOM, blank(r->title) ? "GAME" : r->title, "", 0, i);
            }
            break;
        }
        case PAGE_CUSTOM:
            custom_rows(L);
            break;
        case PAGE_SOLO_OPTIONS:
            /* Solo's settings in two pages: how the game plays, and the cheats it holds on. */
            G64TitlePage("OPTIONS");
            add_row(R_SOLO_GAME_PAGE, "GAME", "", 0);
            add_row(R_SOLO_CHEATS_PAGE, "CHEATS", "", 0);
            break;
        case PAGE_PLAYER:
        case PAGE_APPEARANCE:
        case PAGE_CAMERA:
        case PAGE_ONLINE:
        case PAGE_SOLO_GAME:
        case PAGE_SOLO_CHEATS: {
            /* The rows that the pause menu's Settings share (g64_settings_rows). */
            G64SettingRow set[G64_SETTING_ROWS];
            int list = L->page == PAGE_PLAYER   ? G64_SETTINGS_TITLE_PLAYER
                       : L->page == PAGE_APPEARANCE ? G64_SETTINGS_TITLE_APPEARANCE
                       : L->page == PAGE_CAMERA ? G64_SETTINGS_TITLE_CAMERA
                       : L->page == PAGE_ONLINE ? G64_SETTINGS_TITLE_ONLINE
                       : L->page == PAGE_SOLO_GAME ? G64_SETTINGS_TITLE_SOLO_GAME
                                                   : G64_SETTINGS_TITLE_SOLO_CHEATS;
            int n = g64_settings_rows(list, set, G64_SETTING_ROWS);
            G64TitlePage(L->page == PAGE_PLAYER   ? "PLAYER"
                         : L->page == PAGE_APPEARANCE ? "APPEARANCE"
                         : L->page == PAGE_CAMERA ? "CAMERA"
                         : L->page == PAGE_ONLINE ? "ONLINE"
                         : L->page == PAGE_SOLO_GAME ? "GAME"
                                                     : "CHEATS");
            if (L->page == PAGE_APPEARANCE)
                add_row(R_PLAYER_PAGE, "PLAYER", "", 0);
            for (i = 0; i < n; i++)
                add_row(set[i].id, set[i].label, set[i].value, set[i].flags);
            if (L->page == PAGE_PLAYER)
                player_panels();
            break;
        }
        case PAGE_WAIT:
            if (!samePage)
                quiet_start(L);
            G64TitlePage(L->leaveAsk ? upper(netplay_leave_question()) : L->hosting ? "HOSTING" : "JOINING");
            if (L->leaveAsk) {
                /* Before the room goes: the same question as the pause menu's Leave, as the page's heading. */
                log_note(netplay_leave_question());
                add_row(R_LEAVE_YES, "YES", "", 0);
                add_row(R_LEAVE_NO, "NO", "", 0);
            } else if (netplay_pack_asking()) {
                /* A new offer: its first bar is chosen. A test: G64_LAUNCHER_LOG=1 prints the offer's name. */
                static unsigned asked;
                if (asked != netplay_pack_serial()) {
                    asked = netplay_pack_serial();
                    L->selectWhat = R_PACK_YES;
                    quiet_start(L);
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen pack offer: %s\n", netplay_offer_name());
                        fflush(stdout);
                    }
                }
                add_row(R_PACK_YES, netplay_pack_kept() ? "PLAY WITH THE PACK" : "DOWNLOAD AND PLAY", "", 0);
                add_row(R_PACK_NO, "LEAVE", "", 0);
            } else {
                if (L->hosting && room[0])
                    add_row(R_COPY, L->copied ? "COPIED" : "COPY CODE", "", 0);
                if (L->hosting && (room[0] || !L->relay[0])) {
                    add_row(R_START_NOW, "START NOW", "", 0);
                    /* The host's cursor starts on START NOW, below COPY CODE. */
                    if (L->startNowWait && L->selectWhat < 0)
                        L->selectWhat = R_START_NOW;
                    if (L->startNowWait)
                        quiet_start(L);
                    L->startNowWait = 0;
                }
                add_row(R_CANCEL, "CANCEL", "", 0);
                /* While the session waits the host may change the next game: HOST GAME's bars, with players in. */
                if (L->hosting && netplay_lobby_host()) {
                    add_row(R_LEVEL, "LEVEL", netplay_level_name(netplay_host_level()), G64_TITLE_ARROWS);
                    {
                        /* The chosen pack, and how many add-ons play with it, as on HOST GAME. */
                        char packName[48];
                        if (addonSelCount > 0)
                            snprintf(packName, sizeof packName, "%s +%d",
                                     packChoice >= 0 ? packList[packChoice].name : "NONE", addonSelCount);
                        else
                            snprintf(packName, sizeof packName, "%s",
                                     packChoice >= 0 ? packList[packChoice].name : "NONE");
                        add_row(R_PACK, "PACK", packName, packCount > 0 ? G64_TITLE_ARROWS : G64_TITLE_OFF);
                    }
                    if (pack_has_options(packChoice))
                        add_row(R_HOST_OPTIONS, "OPTIONS", "", 0);
                    add_row(R_BALL_CONTROLS, "BALL CONTROLS", netplay_host_normal_ball() ? "NORMAL" : "EASY",
                            G64_TITLE_ARROWS);
                    add_row(R_ANY_BALL, "BALLS", netplay_host_any_ball() ? "SHARED" : "OWN", G64_TITLE_ARROWS);
                    add_row(R_ANY_WORLD, "WORLDS", netplay_host_any_world() ? "ANY" : "TOGETHER", G64_TITLE_ARROWS);
                    add_row(R_CUSTOM_PAGE, "CUSTOM", custom_host_label(), 0);
                }
            }
            break;
    }
    builtPage = L->page;
    if (getenv("G64_LAUNCHER_LOG") && L->connecting && rowCount > 0 && L->selected >= 0 && L->selected < rowCount) {
        /* A test: the chosen bar while the session waits, when it changes. */
        static char said[64];
        if (strcmp(said, rowLabels[L->selected]) != 0) {
            snprintf(said, sizeof said, "%s", rowLabels[L->selected]);
            printf("start screen bar: %s\n", said);
            fflush(stdout);
        }
    }
    /* Rows above or below the window show as arrows at the bars' left. JOIN GAME scrolls its open games alone. */
    {
        int up = rowFirst > 0, down = rowAll > rowFirst + rowCount;
        static int said = -1;
        if (L->page == PAGE_JOIN) {
            up = L->roomTop > 0;
            down = L->roomTop + (rowCount > 2 ? rowCount - 2 : 0) < netplay_rooms_count();
        }
        G64TitleScroll(up, down, rowFirst);
        /* A test: G64_LAUNCHER_LOG=1 prints the arrows when they or the page change. */
        if (getenv("G64_LAUNCHER_LOG") && said != (up | down << 1 | L->page << 2)) {
            said = up | down << 1 | L->page << 2;
            printf("start screen scroll: up %d down %d\n", up, down);
            fflush(stdout);
        }
    }

    /* The window stays inside the page. The row that selectWhat asks for comes into it when it's outside. A page that
       opens at a row (show_row) counted its rows only now: that row comes into the window too. */
    if (adjust) {
        int top = rowFirst, seen = 0;
        for (i = 0; i < rowCount && L->selectWhat >= 0; i++)
            seen |= rows[i].what == L->selectWhat;
        if (L->selectWhat >= 0 && !seen && rowWhatAt >= 0)
            top = top_for(L->page, rowFirst, rowWhatAt);
        if (L->selectWhat < 0 && !samePage && (L->selected >= rowCount || G64TitleCentered()) &&
            rowFirst + L->selected < rowAll)
            top = top_for(L->page, rowFirst, rowFirst + L->selected);
        if (top > top_max(L->page))
            top = top_max(L->page);
        if (top < 0)
            top = 0;
        if (top != rowFirst) {
            /* The choice stays on its row when the window moves, also when a row came or went. */
            if (samePage || L->selectWhat < 0)
                L->selected += rowFirst - top;
            L->optTop = top;
            return 0;
        }
    }

    if (L->selectWhat >= 0) {
        for (i = 0; i < rowCount; i++)
            if (rows[i].what == L->selectWhat)
                L->selected = i;
        L->selectWhat = -1;
    }
    /* The chosen row is one that isn't grayed out. A row that went gray while it was chosen, as DEFAULTS after its own
       press, stays chosen: the next quick press must not reach another row. */
    if (L->selected >= rowCount)
        L->selected = rowCount - 1;
    if (L->selected < 0)
        L->selected = 0;
    if (rowCount > 0 && (rows[L->selected].flags & G64_TITLE_OFF) &&
        !(samePage && rows[L->selected].what == builtWhat)) {
        for (i = 0; i < rowCount; i++)
            if (!(rows[i].flags & G64_TITLE_OFF)) {
                L->selected = i;
                break;
            }
    }
    G64TitleSelect(L->selected);
    builtWhat = rowCount > 0 ? rows[L->selected].what : -1;

    /* The room code that the host sends to the other players, and the level pack that the host offers: its name,
       its size and the warning are what the player decides on. */
    /* The panels at the right: the highlighted pack, the room and who is in it. */
    if (L->page == PAGE_MODS)
        pack_panels(rowCount > 0 && rows[L->selected].what == R_MOD ? rows[L->selected].room : -2);
    if (L->page == PAGE_SWAPS && rowCount > 0 && rows[L->selected].what == R_SWAP)
        swap_panel(rows[L->selected].room);
    if (L->page == PAGE_SWAP)
        swap_panel(L->swapAt);
    /* The chosen open game: its players, whether its game has started, and its ping. */
    if (L->page == PAGE_JOIN && rowCount > 0 && rows[L->selected].what == R_ROOM &&
        netplay_room(rows[L->selected].room) != NULL) {
        const net_room *r = netplay_room(rows[L->selected].room);
        int ping = netplay_room_ping(rows[L->selected].room);
        char text[24];
        G64TitlePanel(blank(r->title) ? "GAME" : r->title);
        snprintf(text, sizeof text, "%d/%d", r->joined, r->wanted);
        G64TitlePanelRow("PLAYERS", text, 0);
        G64TitlePanelRow("STARTED", (r->flags & NET_ROOM_STARTED) ? "YES" : "NO", 0);
        if (ping > 0) {
            snprintf(text, sizeof text, "%d MS", ping > 999 ? 999 : ping);
            G64TitlePanelRow("PING", text, 0);
        }
    }
    if (L->page == PAGE_LOAD && rowCount > 0 && rows[L->selected].what == R_LOAD_PACK)
        mod_panel(rows[L->selected].room);
    if ((L->page == PAGE_PACKS || L->page == PAGE_SAVES) && rowCount > 0 && rows[L->selected].what == R_EDIT_PACK)
        mod_panel(rows[L->selected].room);
    if (L->page == PAGE_PACK_LEVELS && pack_by_dir(L->playDir) >= 0)
        mod_panel(pack_by_dir(L->playDir));
    if (L->page == PAGE_MOD && mod_index(L) >= 0) {
        mod_panel(mod_index(L));
    }
    if (L->page == PAGE_WAIT) {
        const char *names[PANEL_NAMES];
        int got = netplay_wait_roster(names, PANEL_NAMES), n = 0;
        for (i = 0; i < got; i++)
            if (names[i][0])
                names[n++] = names[i];
        if (getenv("G64_LAUNCHER_LOG")) {
            /* For tests: the panel's names, when they change. */
            static char shown[256];
            char now[sizeof shown];
            size_t at = 0;
            now[0] = 0;
            for (i = 0; i < n && at < sizeof now; i++)
                at += (size_t)snprintf(now + at, sizeof now - at, "%s%s", i ? ", " : "", names[i]);
            if (strcmp(now, shown) != 0) {
                snprintf(shown, sizeof shown, "%s", now);
                printf("start screen players: %s\n", now);
                fflush(stdout);
            }
        }
        if (L->hosting && room[0]) {
            G64TitlePanel("ROOM");
            G64TitlePanelBig(room);
        }
        if (n > 0) {
            char count[24];
            if (L->hosting)
                snprintf(count, sizeof count, "PLAYERS %d/%d", n, L->wanted);
            else if (netplay_wait_roster_host() > 0)
                snprintf(count, sizeof count, "PLAYERS %d/%d", n, netplay_wait_roster_host());
            else
                snprintf(count, sizeof count, "PLAYERS");
            G64TitlePanel(count);
            /* The question of a pack stands above the panels in the other styles: only the first names have room. */
            if (netplay_pack_asking() && port_setting(PORT_SET_MENU_STYLE) != G64_TITLE_STYLE_GLOVER && n > 4)
                n = 4;
            for (i = 0; i < n; i++)
                G64TitlePanelRow(names[i], i == 0 && netplay_wait_roster_host() ? "HOST" : "", 0);
        }
        setup_panel(L, n);
    }
    {
        /* A test: G64_LAUNCHER_LOG=1 prints the page's heading when the page changes. */
        static int shownPage = -1;
        static const char *const pageNames[] = {"MAIN",         "HOST GAME", "JOIN GAME", "WAIT",  "SINGLEPLAYER",
                                                "MULTIPLAYER",  "LEVEL EDITOR", "SETTINGS", "MODS", "PLAYER",
                                                "CAMERA",       "ONLINE",       "EDIT LEVEL", "EDIT PACK",
                                                "MY LEVELS",    "SAVE FILE",    "LEVEL SELECT", "LOAD PACK",
                                                "PACK",         "PACK LEVELS",  "ARCHIPELAGO",  "OPTIONS",
                                                "OPTIONS GAME", "OPTIONS CHEATS", "PRACTICE",
                                                "GLOD",         "GLOD NAME",    "GLOD GARAGE",  "GLOD PARTS",
                                                "GLOD LINE",    "GLOD JUNKYARD", "GLOD RESULT",  "GLOD MODES",
                                                "GLOD SETUP",   "GLOD CODES",   "GLOD CHEATS",
                                                "HOST OPTIONS", "CUSTOM",       "SWAPS",        "SWAP",
                                                "APPEARANCE"};
        static_assert(sizeof pageNames / sizeof pageNames[0] == PAGE_APPEARANCE + 1, "a name for every page");
        if (getenv("G64_LAUNCHER_LOG") && L->page != shownPage) {
            shownPage = L->page;
            printf("start screen page: %s\n", L->page == PAGE_PLAY && singleTool == NETPLAY_SINGLE_CHEATS
                                                       ? "CHEATS"
                                                       : pageNames[L->page]);
            /* The labels of the rows that show. */
            printf("start screen rows:");
            for (i = 0; i < rowCount; i++)
                printf("%s %s", i ? "," : "", rowLabels[i]);
            printf("\n");
            fflush(stdout);
        }
        /* And the chosen row, counted from 0 among all the page's rows. */
        static int saidRow = -1;
        int row = rowCount > 0 ? L->page << 8 | (rowFirst + L->selected) : -1;
        if (getenv("G64_LAUNCHER_LOG") && row != saidRow) {
            saidRow = row;
            if (rowCount > 0)
                printf("start screen row %d: %s\n", rowFirst + L->selected, rowLabels[L->selected]);
            fflush(stdout);
        }
    }
    /* The level behind the page, and its name at the top right. */
    g64_backdrop(backdrop_of(L->page));
    G64TitleTag(upper(g64_level_name(backdrop_of(L->page))));
    G64TitleVersion(L->page == PAGE_MAIN ? upper(g64_version()) : "");
    if (L->page == PAGE_WAIT) {
        /* How the wait goes: the relay, the players who are in, the download of a pack. */
        if (!L->leaveAsk && !netplay_pack_asking() && netplay_wait_status()[0])
            note(netplay_wait_status(), 0xFFFFFF);
        if (netplay_pack_asking()) {
            char line[320], models[48] = "";
            /* A pack's models are most of its size: up to 4 MB, about 16 seconds of download. */
            if (netplay_offer_models() > 0) {
                snprintf(models, sizeof models, ", models: %u KB", (unsigned)((netplay_offer_models() + 1023) / 1024));
            }
            snprintf(line, sizeof line, "%s: %s, %u KB%s%s", netplay_offer_count() > 1 ? "Level packs" : "Level pack",
                     netplay_offer_name(),
                     (unsigned)((netplay_offer_size() + 1023) / 1024), netplay_offer_script() ? ", with a script" : "",
                     models);
            note(line, 0xFFFFFF);
            note("A pack changes the game on your computer. The program checks it before use, but the check does "
                 "not catch everything. Take a pack only from a host you trust.",
                 YELLOW);
        }
    }
    if (L->error[0])
        note(L->error, RED);
    G64TitleColors(color_word(G64_MODEL_GLOVE), color_word(G64_MODEL_BALL));
    return 1;
}

/* The on-screen keyboard (src/client/osk.h) on a bar of typed text: the controller's A opens it, and it takes the
   controller until Start or its OK. oskWhat is the bar's R_ number, or -1 while it is closed. */
static g64_osk osk;
static int oskWhat = -1;

static const char *osk_heading(int what) {
    switch (what) {
    case R_NAME: return "NAME";
    case R_TITLE: return "TITLE";
    case R_CODE: return "CODE";
    case R_AP_SERVER: return "SERVER";
    case R_AP_SLOT: return "SLOT";
    case R_GLOD_NAME: return "NAME";
    case R_GLOD_CODE: return "CODE";
    default: return "PASSWORD";
    }
}

/* Puts a pasted text into code when it holds a whole room code and no other letters. Returns 1 when it did. */
static int paste_code(const char *text, char code[NETPLAY_ROOM_CODE + 1]) {
    char c, in[NETPLAY_ROOM_CODE + 1];
    int n = 0;
    for (; *text; text++)
        if ((c = code_char(*text)) != 0) {
            if (n == NETPLAY_ROOM_CODE)
                return 0;
            in[n++] = c;
        }
    if (n != NETPLAY_ROOM_CODE)
        return 0;
    in[n] = 0;
    memcpy(code, in, sizeof in);
    return 1;
}

/* Asks the relay for the open games again. The choice stays on its game where the list changes. When that game is
   gone, a press that is on its way joins nothing (quiet_start). */
static void rooms_follow(launcher *L, const char *relay) {
    char code[NETPLAY_ROOM_CODE + 1] = "";
    int was = -1, at, n, top;
    if (L->page == PAGE_JOIN && builtPage == PAGE_JOIN && L->selected >= 0 && L->selected < rowCount &&
        rows[L->selected].what == R_ROOM && netplay_room(rows[L->selected].room) != NULL) {
        was = rows[L->selected].room;
        snprintf(code, sizeof code, "%s", netplay_room(was)->code);
    }
    netplay_rooms_refresh(relay);
    if (was < 0)
        return;
    n = netplay_rooms_count();
    for (at = 0; at < n && strcmp(netplay_room(at)->code, code) != 0; at++)
        ;
    if (at < n && at == was)
        return;
    L->roomsMoved = 1;
    if (at >= n) {
        quiet_start(L);
        return;
    }
    /* The bar keeps its place in the window where the list's ends allow it. */
    top = L->roomTop + at - was;
    if (top > n - ROOMS_SHOWN)
        top = n - ROOMS_SHOWN;
    if (top < 0)
        top = 0;
    L->roomTop = top;
    L->selected = 2 + at - top;
}

/* Builds the page. When its window of rows moves, the page is built again. */
static void build_page(launcher *L) {
    if (!build_once(L, 1))
        build_once(L, 0);
    if (oskWhat >= 0) {
        char shown[G64_OSK_TEXT], label[8];
        int r, c;
        g64_osk_shown(&osk, shown, sizeof shown);
        G64TitleKeyboard(osk_heading(oskWhat), shown, osk.cases ? G64_TITLE_CASE : 0);
        for (r = 0; r < g64_osk_rows(&osk); r++)
            for (c = 0; c < g64_osk_cols(&osk, r); c++) {
                int kind = g64_osk_key(&osk, r, c, label, sizeof label);
                G64TitleKeyboardKey(r, label, (r == osk.row && c == osk.col ? G64_TITLE_KEY_CHOSEN : 0) |
                                                  (kind != G64_OSK_KEY_CHAR ? G64_TITLE_KEY_WIDE : 0) |
                                                  (kind == G64_OSK_KEY_CHAR && label[0] >= 'a' && label[0] <= 'z'
                                                       ? G64_TITLE_KEY_SMALL
                                                       : 0));
            }
    }
}

/* Opens the keyboard on a bar's text, or closes it (what -1). */
static void osk_set(int what, const char *text, int limit) {
    if (what >= 0) {
        const char *set = what == R_CODE                                        ? codeChars
                          : (what == R_NAME || what == R_TITLE || what == R_GLOD_NAME || what == R_GLOD_CODE) ? textChars
                                                                                        : apChars;
        g64_osk_open(&osk, text, limit, set, what == R_AP_PASSWORD);
    }
    if (getenv("G64_LAUNCHER_LOG") && what != oskWhat) {
        if (what >= 0)
            printf("start screen keyboard: %s\n", osk_heading(what));
        else
            printf("start screen keyboard: closed\n");
        fflush(stdout);
    }
    oskWhat = what;
}

/* The keyboard's text after typed keys changed the bar's text: the chosen key stays. */
static void osk_sync(const char *text) {
    /* From the copy: the open clears osk, its characters too. */
    g64_osk k = osk;
    g64_osk_open(&osk, text, k.limit, k.chars, k.mask);
    osk.row = k.row;
    osk.col = k.col;
    osk.small = k.small;
}

/* The keyboard's text into the bar's buffer, cut to its size. */
static void osk_copy(char *buf, size_t size) {
    size_t m = strlen(osk.text);
    if (m >= size)
        m = size - 1;
    memcpy(buf, osk.text, m);
    buf[m] = 0;
}

/* A test: G64_LAUNCHER_LOG says the keyboard's text after each change. */
static void osk_log(void) {
    if (getenv("G64_LAUNCHER_LOG")) {
        char shown[G64_OSK_TEXT];
        g64_osk_shown(&osk, shown, sizeof shown);
        printf("start screen keyboard text: %s\n", shown);
        fflush(stdout);
    }
}

/* Chooses the page's row at (counted among all its rows), with the window around it. */
static void show_row(launcher *L, int at) {
    L->optTop = top_for(L->page, 0, at);
    L->selected = at - L->optTop;
}

/* While the session waits: the session takes HOSTING's choice of pack once the choice settles. That is when the bar
   isn't chosen, when one and a half seconds have passed, or now (START NOW). A pack that is refused gives the choice
   back to the session's pack, with the reason. */
static void lobby_pack_settle(launcher *L, int now) {
    char err[300];
    int selectedPack = L->page == PAGE_WAIT && rowCount > 0 && rows[L->selected].what == R_PACK;
    if (!lobbyPackWait || !netplay_lobby_host())
        return;
    if (!now && selectedPack && SDL_GetTicks() - lobbyPackAt < 1500)
        return;
    lobbyPackWait = 0;
    if (strcmp(packChoice >= 0 ? packList[packChoice].dir : "", netplay_pack_dir()) == 0)
        return;
    if (netplay_lobby_set_pack(packChoice >= 0 ? packList[packChoice].dir : NULL, err, sizeof err) != 0) {
        snprintf(L->error, sizeof L->error, "%s", err);
        packChoice = netplay_pack_dir()[0] ? pack_by_dir(netplay_pack_dir()) : -1;
        if (getenv("G64_LAUNCHER_LOG")) {
            printf("start screen pack refused: %s\n", err);
            fflush(stdout);
        }
    } else {
        /* As on HOST GAME. */
        pack_rules(packChoice);
    }
    snprintf(savedPack, sizeof savedPack, "%s", packChoice >= 0 ? packList[packChoice].dir : "");
    save_options(L->wanted);
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen session pack: %s\n", packChoice >= 0 ? packList[packChoice].name : "NONE");
        printf("start screen level: %d\n", netplay_host_level());
        fflush(stdout);
    }
}

/* The place of pack m among the add-ons, or -1. */
static int addon_at(int m) {
    int i;
    for (i = 0; m >= 0 && m < packCount && i < addonSelCount; i++)
        if (!strcmp(addonSel[i], packList[m].dir))
            return i;
    return -1;
}

/* Gives the online program the add-ons and keeps them for the next start. Packs that can't play together say why. */
static void apply_addons(launcher *L) {
    char err[300];
    if (give_addons(err, sizeof err) != 0)
        snprintf(L->error, sizeof L->error, "%s", err);
    save_options(L->wanted);
}

/* ADD on pack m's page: m plays as an add-on, or no longer does. */
static void toggle_addon(launcher *L, int m) {
    int at = addon_at(m), i;
    if (at >= 0) {
        for (i = at + 1; i < addonSelCount; i++)
            memcpy(addonSel[i - 1], addonSel[i], sizeof addonSel[0]);
        addonSelCount--;
    } else if (addonSelCount < ADDONS_MAX && m >= 0 && m < packCount && m != packChoice) {
        snprintf(addonSel[addonSelCount++], sizeof addonSel[0], "%s", packList[m].dir);
    }
    apply_addons(L);
}

/* Chooses a pack (-1: none) for HOST GAME. The pack is read at once: a pack that doesn't load says why, and isn't
   chosen. The choice is kept for the next start. */
static void choose_pack(launcher *L, int next, const unsigned char *rom, unsigned long romSize) {
    char err[300];
    /* A pack that is an add-on stops being one when it's chosen. While the session waits, the add-ons stay: the
       session refuses a list with the same pack twice, with the reason. */
    if (!L->connecting && next >= 0 && addon_at(next) >= 0) {
        int at = addon_at(next), i;
        for (i = at + 1; i < addonSelCount; i++)
            memcpy(addonSel[i - 1], addonSel[i], sizeof addonSel[0]);
        addonSelCount--;
        apply_addons(L);
    }
    if (L->connecting) {
        /* While the session waits: the bar shows the choice at once, and the session takes it once the choice
           settles (lobby_pack_settle). Each pack the bar only passes isn't offered to the players. */
        if (!netplay_lobby_host())
            return;
        lobbyPackAt = SDL_GetTicks();
        lobbyPackWait = 1;
        L->error[0] = 0;
    } else if (next >= 0 && netplay_set_pack(packList[next].dir, err, sizeof err) != 0) {
        /* A refused pack leaves the choice as it was. */
        snprintf(L->error, sizeof L->error, "%s", err);
        if (packChoice >= 0 && next != packChoice &&
            netplay_set_pack(packList[packChoice].dir, err, sizeof err) == 0)
            return;
        netplay_set_pack(NULL, err, sizeof err);
        next = -1;
    } else if (next < 0) {
        netplay_set_pack(NULL, err, sizeof err);
    }
    if (!L->connecting && next != packChoice)
        pack_rules(next);
    packChoice = next;
    packLocal = !L->connecting && next >= 0 && netplay_pack_local(rom, romSize);
    snprintf(savedPack, sizeof savedPack, "%s", next >= 0 ? packList[next].dir : "");
    save_options(L->wanted);
    /* A test: G64_LAUNCHER_LOG=1 prints the choice. */
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen balls: %s\n", netplay_host_any_ball() ? "SHARED" : "OWN");
        printf("start screen choice: %s\n", next >= 0 ? packList[next].name : "NONE");
        printf("start screen level: %d\n", netplay_host_level());
        fflush(stdout);
    }
}

/* The place of pack i's bar on MODS: NONE, then one bar for each pack without a group and for each group. */
static int mods_bar(int i) {
    int at = 0, j;
    for (j = 0; i >= 0 && i < packCount && j <= group_first(i); j++)
        at += group_first(j) == j;
    return at;
}

/* MODS, with pack i's row chosen (-1: NONE). */
static void mods_show(launcher *L, int i) {
    L->page = PAGE_MODS;
    L->deleteAsk = 0;
    show_row(L, mods_bar(i));
}

/* MODS's CHECK on pack i: the checks a host runs before it offers a pack. */
static void check_pack(int i, const unsigned char *rom, unsigned long romSize) {
    pack_entry *e = &packList[i];
    e->checked = netplay_check_pack(e->dir, rom, romSize, e->check, sizeof e->check, e->checkWhy,
                                    sizeof e->checkWhy) == 0 ? 1 : -1;
    /* Why it failed goes to the log. The pack's panel shows the part that failed. */
    if (e->checked < 0)
        plog_printf("g64coopdx: the check of the pack %s failed: %s", e->name, e->checkWhy);
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen check: %s: %s%s%s\n", e->name, e->check, e->checked < 0 ? ": " : "",
               e->checked < 0 ? e->checkWhy : "");
        fflush(stdout);
    }
}

/* DELETE's YES on pack i: removes its folder, when the player owns it (packdir.h). The chosen pack's deletion sets the
   choice to NONE. Then the list is read again. */
static void delete_pack(launcher *L, int i, const unsigned char *rom, unsigned long romSize) {
    char err[200], name[40];
    const char *folder = g64_pack_owned_name(packsOwned, packList[i].dir);
    int gone, at = mods_bar(i), last;
    snprintf(name, sizeof name, "%s", packList[i].name);
    if (!packList[i].owned || !folder) {
        snprintf(L->error, sizeof L->error, "this pack can't be deleted");
        return;
    }
    if (i == packChoice)
        choose_pack(L, -1, rom, romSize);
    gone = g64_pack_delete(packsOwned, folder, err, sizeof err) == 0;
    if (!gone)
        snprintf(L->error, sizeof L->error, "%s", err);
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen delete: %s: %s\n", name, gone ? "deleted" : err);
        fflush(stdout);
    }
    refresh_packs();
    save_options(L->wanted);
    L->deleteAsk = 0;
    if (gone) {
        /* The pack that took its place on the list is chosen. */
        last = mods_bar(packCount - 1);
        L->page = PAGE_MODS;
        show_row(L, at < last ? at : last);
    }
}

/* The row to fix after a failed connection: the field the reason points at. */
static int ap_reason_row(int reason) {
    switch (reason) {
        case AP_REASON_ADDRESS:
        case AP_REASON_CONNECT:
        case AP_REASON_TLS: return R_AP_SERVER;
        case AP_REASON_SLOT:
        case AP_REASON_GAME: return R_AP_SLOT;
        case AP_REASON_PASSWORD: return R_AP_PASSWORD;
        default: return R_AP_CONNECT;
    }
}

/* The start screen's label for a failed connection (apclient.h's reasons). */
static const char *ap_reason_label(int reason) {
    switch (reason) {
        case AP_REASON_ADDRESS: return "BAD ADDRESS";
        case AP_REASON_CONNECT: return "NO SERVER";
        case AP_REASON_TLS: return "SECURE CONNECTION FAILED";
        case AP_REASON_SLOT: return "NO SUCH SLOT";
        case AP_REASON_PASSWORD: return "WRONG PASSWORD";
        case AP_REASON_GAME: return "SLOT IS NOT GLOVER PC";
        case AP_REASON_VERSION: return "WRONG VERSION";
        case AP_REASON_SAVE: return "SAVE DAMAGED";
        default: return "SERVER ERROR";
    }
}

/* Archipelago's server and slot, kept in archipelago.txt in the program's folder: one on each line. The password
   is not kept. */
static void ap_fields_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%sarchipelago.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

static void load_ap_fields(void) {
    char path[700], line[160];
    FILE *f;
    ap_fields_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (!f)
        return;
    if (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        snprintf(apServer, sizeof apServer, "%s", line);
    }
    if (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        snprintf(apSlot, sizeof apSlot, "%s", line);
    }
    if (fgets(line, sizeof line, f))
        apUsedPassword = strncmp(line, "password", 8) == 0;
    if (fgets(line, sizeof line, f))
        apKeepIntro = strncmp(line, "intro", 5) == 0;
    if (fgets(line, sizeof line, f))
        apKeepTip = strncmp(line, "tip", 3) == 0;
    fclose(f);
}

static void save_ap_fields(void) {
    char path[700];
    FILE *f;
    ap_fields_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (!f)
        return;
    fprintf(f, "%s\n%s\n%s\n%s\n%s\n", apServer, apSlot, apUsedPassword ? "password" : "", apKeepIntro ? "intro" : "",
            apKeepTip ? "tip" : "");
    fclose(f);
}

int g64_launcher_ap(void) {
    return soloAp;
}

int g64_launcher_studio(void) {
    return soloStudio;
}

void g64_launcher_ap_done(void) {
    soloAp = 0;
}

/* The file that CONTINUE goes on with, for the next solo start, or -1 for the file select. */
static int soloContinueSlot = -1;
/* 1: the next solo start presses the file select's NEW GAME (G64SoloNewGame). */
static int soloNewGame;

/* The reason the last game didn't start (g64_launcher_error), shown once by the next start screen. */
static char startError[320];

void g64_launcher_error(const char *text) {
    snprintf(startError, sizeof startError, "%s", text ? text : "");
}

void g64_launcher_solo(void) {
    /* The game's own glove and ball, unless OPTIONS asks for the player's. */
    int own = port_setting(PORT_SET_SOLO_MODELS);
    G64SoloModels(own ? color_word(G64_MODEL_GLOVE) : 0, own ? color_word(G64_MODEL_BALL) : 0);
    G64SoloStart();
    /* The console's boot, unless OPTIONS skips it. An Archipelago run starts at the file select. */
    G64SoloBoot(!soloAp && !port_setting(PORT_SET_SOLO_SKIP_BOOT));
    G64SoloChosis(port_setting(PORT_SET_SOLO_CHOSIS));
    /* An Archipelago run plays its own file 0, which the game makes when it is empty (G64SoloFillSave). The game's
       mode and items go in now: the start screen's end gave the game its memory back. */
    if (soloAp) {
        soloContinueSlot = 0;
        G64ApSetStart(apKeepIntro, apKeepTip);
        ap_client_game_start();
    }
    G64SoloContinue(soloContinueSlot);
    if (soloNewGame)
        G64SoloNewGame();
    soloContinueSlot = -1;
    soloNewGame = 0;
}

/* After a game alone that never began: the start screen's own choices come back (the start, the pack, the add-ons). */
static void editor_gone(launcher *L, const unsigned char *rom, unsigned long romSize) {
    netplay_set_start_alone(0);
    netplay_set_start_level(-1);
    L->trying = 0;
    choose_pack(L, packChoice, rom, romSize);
    if (addonAlone[0]) {
        char err[300];
        addonAlone[0] = 0;
        give_addons(err, sizeof err);
    }
}

/* Starts hosting, or joining the room code. Returns 1 when it started. */
static int start(launcher *L, const unsigned char *rom, unsigned long romSize, const char *joinCode, int back) {
    char err[160];
    L->error[0] = 0;
    /* A hosted game waits for START NOW, also when every place is taken. */
    netplay_set_wait_start(joinCode == NULL);
    if (netplay_start(NULL, 0, L->relay, joinCode, joinCode ? 0 : L->wanted, 0, rom, romSize, err, sizeof err) != 0) {
        snprintf(L->error, sizeof L->error, "%s", err);
        return 0;
    }
    L->connecting = 1;
    L->hosting = joinCode == NULL;
    L->startNowWait = L->hosting;
    /* A join from the list keeps its code: the JOIN page shows it after a failure. */
    if (joinCode && joinCode != L->code)
        snprintf(L->code, sizeof L->code, "%s", joinCode);
    L->copied = 0;
    L->back = back;
    L->backWhat = joinCode ? R_JOIN : R_HOST;
    L->selected = 0;
    return 1;
}

/* The page and the bar that started the last game, or -1: the start screen opens there after it. A session's bar is
   resumeWhat (a row's what), since the game started from the waiting page. */
static int resumePage = -1, resumeSelected, resumeTop, resumeWhat = -1;

static void resume_here(const launcher *L) {
    resumePage = L->page;
    resumeSelected = L->selected;
    resumeTop = L->optTop;
}

/* Starts the level editor alone, at once: the canvas, a level of the game, or a pack (netplay_start_editor). Nobody
   else is in it until the player invites friends from the pause menu. B goes back to the row that started it.
   Returns 1 when it started. */
static int start_editor(launcher *L, const unsigned char *rom, unsigned long romSize, int level, int canvas,
                        const char *packDir) {
    char err[200];
    L->error[0] = 0;
    send_options(packDir);
    if (netplay_start_editor(level, canvas, packDir, L->relay, rom, romSize, err, sizeof err) != 0) {
        editor_gone(L, rom, romSize);
        snprintf(L->error, sizeof L->error, "%s", err);
        return 0;
    }
    L->connecting = 1;
    L->hosting = 1;
    L->trying = 1;
    L->copied = 0;
    L->back = L->page;
    L->backWhat = L->selected < rowCount ? rows[L->selected].what : -1;
    resume_here(L);
    L->selected = 0;
    return 1;
}

/* Starts one of Singleplayer's tools alone, at once (netplay_start_single): LEVEL SELECT or CHEATS with save file
   L->file at level, or LOAD PACK with a pack. practice: the game has the practice tools, as the games started from
   PRACTICE do. B on the wait goes back to the row that started it. Returns 1 when it started. */
static int start_single(launcher *L, const unsigned char *rom, unsigned long romSize, int mode, int practice,
                        int level, const char *packDir) {
    char err[200];
    L->error[0] = 0;
    /* A pack that is an add-on too plays once. After the game, or when it doesn't start, it is an add-on again. */
    if (mode == NETPLAY_SINGLE_PACK && packDir && addon_at(pack_by_dir(packDir)) >= 0) {
        snprintf(addonAlone, sizeof addonAlone, "%s", packDir);
        give_addons(err, sizeof err);
    }
    send_options(packDir);
    send_addon_options();
    if (netplay_start_single(mode, practice, L->file, level, packDir, rom, romSize, err, sizeof err) != 0) {
        editor_gone(L, rom, romSize);
        snprintf(L->error, sizeof L->error, "%s", err);
        return 0;
    }
    /* CONTINUE goes on with this file from now on. An empty file has nothing to go on with. */
    if (mode != NETPLAY_SINGLE_PACK && L->files[L->file].used)
        g64_solo_file_played(L->file);
    L->connecting = 1;
    L->hosting = 1;
    L->trying = 1;
    L->copied = 0;
    L->back = L->page;
    L->backWhat = L->selected < rowCount ? rows[L->selected].what : -1;
    resume_here(L);
    L->selected = 0;
    return 1;
}

/* The Debug menu's Bots (menu.cpp): bots play each pack of MODS in turn, each for botsMinutes, and round again.
   botsNext is the pack the next visit of the start screen starts. */
static int botsOn, botsMinutes = 20, botsPlayers = 4, botsNext, botsFailed;
static Uint32 botsSince, botsLength = 20 * 60000u;
static bool botsLeaving;

int g64_bots(void) {
    return botsOn;
}

void g64_set_bots(int on, int minutes, int players) {
    botsMinutes = minutes < 1 ? 1 : minutes;
    botsLength = (Uint32)botsMinutes * 60000u;
    botsPlayers = players < 1 ? 1 : players > 16 ? 16 : players;
    if (on && !botsOn) {
        /* The run starts at the chosen pack, or at the list's first. */
        botsNext = packChoice >= 0 ? packChoice : 0;
        botsFailed = 0;
    }
    botsOn = on != 0;
    if (!botsOn)
        netplay_set_bots(0);
}

/* Once a frame of a game: the bots' game ends when its time is up, and so does a game that stopped. */
void g64_bots_frame(void) {
    if (!botsOn || !netplay_bots() || netplay_quit_requested())
        return;
    if (botsLeaving) {
        netplay_leave();
    } else if (SDL_GetTicks() - botsSince >= botsLength || netplay_failed()) {
        plog_printf("g64coopdx: bots: %s", netplay_failed() ? netplay_failure() : "the time is up");
        botsLeaving = true;
        netplay_leave();
    }
}

/* Starts the bots' game of the next pack that can be played. With none, the run ends. */
static void bots_play(launcher *L, const unsigned char *rom, unsigned long romSize) {
    int tries;
    for (tries = 0; tries < packCount; tries++) {
        int m = botsNext % packCount, need;
        botsNext = (m + 1) % packCount;
        if (packList[m].checked < 0 || (packList[m].level < 0 && packList[m].level != PACK_ALL_LEVELS))
            continue;
        need = packList[m].players > botsPlayers ? packList[m].players : botsPlayers;
        netplay_set_bots(need > 16 ? 16 : need);
        if (start_single(L, rom, romSize, NETPLAY_SINGLE_PACK, 0,
                         packList[m].level == PACK_ALL_LEVELS ? packList[m].start : -1, packList[m].dir)) {
            plog_printf("g64coopdx: bots: %s, %d players, %d minutes", packList[m].name, need, botsMinutes);
            botsSince = SDL_GetTicks();
            botsLeaving = false;
            botsFailed = 0;
            return;
        }
        plog_printf("g64coopdx: bots: %s did not start: %s", packList[m].name, L->error);
        /* Every pack failed since the last game: the run ends. */
        if (++botsFailed >= packCount)
            break;
    }
    botsOn = 0;
    netplay_set_bots(0);
}

/* Starts the slot's next race: the Glod pack alone at the race's track, with the tournament's options (the pack's
   script: LAPS, BOTS, DIFFICULTY, REVERSE, RACER and each part line's bonus). */
/* The ghost file of a track and racer in the program's own folder. */
static int glod_ghost_path(int track, int racer, char *out, size_t size) {
    char name[64], *pref;
    if (!g64_podghost_name(track, racer, name, sizeof name))
        return 0;
    pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%s%s", pref ? pref : "", name);
    if (pref)
        SDL_free(pref);
    return 1;
}

/* Reads the ghost of a track and racer into glodGhost. A missing or damaged file gives none. */
static void glod_ghost_load(int track, int racer) {
    static uint8_t data[G64_PODGHOST_MAX + 1];
    char path[1024];
    size_t n = 0;
    FILE *f;
    glodGhostOn = 0;
    if (!glod_ghost_path(track, racer, path, sizeof path) || (f = u8_fopen(path, "rb")) == NULL)
        return;
    n = fread(data, 1, sizeof data, f);
    fclose(f);
    glodGhostOn = g64_podghost_read(data, n, &glodGhost) && glodGhost.track == track && glodGhost.racer == racer;
}

/* Writes a run as the ghost of its track and racer: to a new file, then in the old one's place. */
static void glod_ghost_save(const g64_podghost *g) {
    static uint8_t data[G64_PODGHOST_MAX];
    char path[1024], tmp[1040];
    size_t n = g64_podghost_write(g, data);
    FILE *f;
    if (n == 0 || !glod_ghost_path(g->track, g->racer, path, sizeof path))
        return;
    snprintf(tmp, sizeof tmp, "%s.new", path);
    f = u8_fopen(tmp, "wb");
    if (!f)
        return;
    if (fwrite(data, 1, n, f) != n) {
        fclose(f);
        return;
    }
    if (fclose(f) == 0)
        u8_replace(tmp, path);
}

/* Starts the next race: the tournament's, or the setup page's in the mode chosen. The race's options take the place
   of the pack's own (send_options). */
static int glod_race(launcher *L, const unsigned char *rom, unsigned long romSize) {
    int tour = glodMode == GLOD_TOUR;
    G64PodSlot cup = tour ? glod_cup() : *glod_slot();
    const G64PodSlot *sl = &cup;
    int values[G64_PACK_OPTIONS], bonus[G64PE_LINES], k, pack = glod_pack();
    int level = tour ? g64_podtour_level(sl) : glodTrack;
    int racer = tour ? sl->racer : glodFreeRacer;
    int autoNext = glodAuto && !tour && glodMode != GLOD_TRIAL;
    unsigned set = 0;
    if (pack < 0 || level < 0 || level >= G64PE_LEVELS || racer < 0 || racer >= G64PR_RACERS)
        return 0;
    memset(values, 0, sizeof values);
    values[0] = tour ? G64PT_LAPS : glodLaps;
    values[1] = tour ? G64PT_BOTS : glodMode == GLOD_TRIAL ? 0 : glodBots;
    values[2] = (tour ? sl->diff : glodFreeDiff) + 1;
    values[3] = tour ? 0 : glodReverse;
    values[4] = racer + 1;
    g64_podtour_bonus(sl, bonus);
    /* The part lines' bonuses, 6 bits each, three to an option. */
    for (k = 0; k < G64PE_LINES; k++)
        if (tour || !glodStock)
            values[5 + k / 3] |= (bonus[k] < 0 ? 0 : bonus[k] > 60 ? 60 : bonus[k]) << (6 * (k % 3));
    values[8] = autoNext ? GLOD_AUTO_SECONDS : 0;
    /* The game's modes: 0 the race, 1 Garib Dash, 2 Ball Run, 3 Last Glove, 4 a watched race. */
    values[12] = glodMode == GLOD_DASH ? 1 : glodMode == GLOD_BALL ? 2 : glodMode == GLOD_LAST ? 3
                 : glodMode == GLOD_WATCH ? 4 : 0;
    /* The cheats (found and held on) and the mirror play only outside the tournament. */
    /* The tournament's hidden garib bag. */
    values[9] = tour;
    values[14] = tour ? 0 : (int)(glodCheatsOn & g64_podtour_cheats(sl));
    values[15] = !tour && glodMirror && g64_podtour_mirror_open(sl);
    for (k = 0; k <= 15; k++)
        set |= 1u << k;
    memcpy(glodValues, values, sizeof glodValues);
    glodSet = set;
    glodUse = 1;
    /* With the next race due by itself, the session goes on after a race: the player leaves through the pause
       menu. */
    netplay_set_pod_end(!autoNext);
    netplay_set_pod_cup(tour);
    glodTimed = !tour && glod_timed();
    /* A time trial races its ghost, and keeps the run. */
    glodGhostOn = 0;
    if (glodMode == GLOD_TRIAL && glodTimed)
        glod_ghost_load(level, racer);
    netplay_pod_ghost(glodGhostOn ? &glodGhost : NULL, glodMode == GLOD_TRIAL && glodTimed);
    /* A race has the pack's rules alone. */
    netplay_set_no_addons();
    if (!start_single(L, rom, romSize, NETPLAY_SINGLE_PACK, 0, level, packList[pack].dir)) {
        glodUse = 0;
        netplay_set_pod_end(0);
        netplay_set_pod_cup(0);
        netplay_pod_ghost(NULL, 0);
        return 0;
    }
    if (tour) {
        /* The cup that starts is the slot's from here on. */
        *glod_slot() = cup;
        glod_save();
    }
    glodRacing = 1;
    glodNext = autoNext;
    glodKept = 0;
    glodLevel = level;
    return 1;
}

/* Puts the results of the race that ran last into the slot and the results page. 0 for a race left before its end. */
static int glod_keep(void) {
    netplay_pod_record r[16];
    G64PTRecord t[16];
    int n, k, level;
    uint32_t seed = 0x5EED6100u;
    n = netplay_pod_results(r, 16, &level);
    /* A race on another track, or with other rules, than the one that started keeps no best time and no ghost. The
       tournament has no way to one. The next race by itself is on another track, with the same rules. */
    if (netplay_pod_changed() || (level != glodLevel && !glodNext)) {
        glodTimed = 0;
        netplay_pod_ghost(NULL, 0);
        if (glodMode == GLOD_TOUR)
            n = 0;
    }
    if (n > 0)
        glodLevel = level;
    glodTime = glodGaribs = 0;
    for (k = 0; k < n; k++) {
        t[k].kind = r[k].kind;
        t[k].racer = r[k].racer;
        t[k].place = r[k].place;
        t[k].finished = r[k].finished;
        t[k].clock = r[k].clock;
        t[k].hurt = r[k].hurt;
        t[k].blasts = r[k].blasts;
        t[k].bag = r[k].bag;
        seed = seed * 31u + (uint32_t)r[k].clock + (uint32_t)r[k].racer * 7u;
    }
    /* A race left before its end has no results: the slot stays as it was. */
    memset(&glodOutcome, 0, sizeof glodOutcome);
    for (k = 0; k < n && !(t[k].kind == 1 && t[k].place > 0); k++)
        ;
    if (k == n)
        return 0;
    glodTime = r[k].finished ? r[k].clock : 0;
    glodGaribs = r[k].garibs;
    if (glodMode == GLOD_TOUR) {
        g64_podtour_result(glod_slot(), t, n, seed, &glodOutcome);
        glod_cup_own();
    } else {
        const g64_podghost *run = netplay_pod_ghost_run();
        g64_podtour_free_result(glod_slot(), glodLevel, t, n, glodTimed, &glodOutcome);
        /* A time trial's run is the track's and racer's ghost when it is the faster. */
        if (glodMode == GLOD_TRIAL && run != NULL && run->racer == r[k].racer &&
            (!glodGhostOn || run->time < glodGhost.time)) {
            g64_podghost *keep = (g64_podghost *)run;
            keep->track = glodLevel;
            glod_ghost_save(keep);
        }
    }
    glod_save();
    return 1;
}

/* Once a frame of a game. With the next race due by itself, each race's results go into the slot at its end. */
void g64_glod_frame(void) {
    netplay_pod_record r;
    int level, over;
    if (!glodRacing || !glodNext)
        return;
    over = netplay_pod_results(&r, 1, &level) > 0;
    if (!over)
        glodKept = 0;
    else if (glodKept == 0) {
        glodKept = glod_keep() ? 2 : 1;
        if (glodKept == 2)
            plog_printf("g64coopdx: Glod: kept the race in level %d%s", glodLevel, glodOutcome.best ? ", a best time" : "");
    }
}

/* Back from a race: its results go into the slot, and the start screen opens on them. */
static void glod_back(launcher *L) {
    int kept;
    if (!glodRacing)
        return;
    kept = glodKept ? glodKept == 2 : glod_keep();
    glodRacing = glodNext = glodKept = 0;
    netplay_set_pod_end(0);
    netplay_set_pod_cup(0);
    netplay_pod_ghost(NULL, 0);
    if (!kept)
        return;
    L->page = PAGE_GLOD_RESULT;
    L->selected = 0;
    L->optTop = 0;
}

/* The levels of pack m, a pack of a script alone, opened from page from (PAGE_MOD or PAGE_LOAD). The pack's start=
   level is chosen, or else HOST GAME's LEVEL bar's level. */
static void pack_levels_show(launcher *L, int m, int from) {
    int level = packList[m].start >= 0 ? packList[m].start : netplay_host_level(), at = 0, i;
    snprintf(L->playDir, sizeof L->playDir, "%s", packList[m].dir);
    packLevelsFrom = from;
    L->page = PAGE_PACK_LEVELS;
    L->error[0] = 0;
    for (i = 0; i < level && i < EDITOR_LEVELS; i++)
        at += editable(i);
    if (at >= editable_count())
        at = editable_count() - 1;
    show_row(L, at);
}

/* The start screen's music (soundout.h): the mode that plays, -1 for none yet, and the volumes it plays at. */
static int menuMusicOn, menuMusicMode = -1, menuVolumes[2] = {-1, -1};

/* Once a frame: the music follows the player's choice (OPTIONS or the menu's Audio window) and the volumes. */
static void menu_music_tick(void) {
    int master, music;
    if (!menuMusicOn)
        return;
    port_menu_sound(&master, &music);
    if (master != menuVolumes[0] || music != menuVolumes[1]) {
        menuVolumes[0] = master;
        menuVolumes[1] = music;
        soundout_volumes(master, music, 100);
    }
    if (port_menu_music() != menuMusicMode) {
        menuMusicMode = port_menu_music();
        soundout_menu_music(menuMusicMode);
    }
    soundout_tick();
}

static int launcher_run(SDL_Window *window, const unsigned char *rom, unsigned long romSize, const char *relay,
                        int *level, int *players);

int g64_launcher(SDL_Window *window, const unsigned char *rom, unsigned long romSize, const char *relay, int *level,
                 int *players) {
    int master, music, r;
    /* The start screen plays the menu theme through the online game's sound player (soundout.h). Nothing of it
       reaches a game's state. */
    menuMusicOn = port_menu_sound(&master, &music) && soundout_open(rom, romSize) == 0;
    menuMusicMode = -1;
    menuVolumes[0] = menuVolumes[1] = -1;
    menu_music_tick();
    r = launcher_run(window, rom, romSize, relay, level, players);
    /* Glod: the pick for an online game, from the slot opened last. */
    glod_online_pick();
    /* The start screen hid the system's cursor: the game's pointer stood in for it. */
    SDL_ShowCursor(SDL_ENABLE);
    /* A game or SOLO comes next: the song stops, and songs from now on play as the game's. */
    if (menuMusicOn)
        soundout_menu_music(G64_MENU_OFF);
    menuMusicOn = 0;
    return r;
}

/* The mouse's place in the game's 320x240 picture, from its place in the window. Returns 0 before the first picture. */
static int mouse_picture(SDL_Window *window, int wx, int wy, float *x, float *y) {
    GfxSceneView v;
    int w = 0, h = 0;
    gfx_scene_view(&v);
    SDL_GetWindowSize(window, &w, &h);
    if (w <= 0 || h <= 0 || v.frameW <= 0.0f || v.frameH <= 0.0f)
        return 0;
    *x = ((float)wx / (float)w - v.frameX) / v.frameW * 320.0f;
    *y = ((float)wy / (float)h - v.frameY) / v.frameH * 240.0f;
    return 1;
}

static int launcher_run(SDL_Window *window, const unsigned char *rom, unsigned long romSize, const char *relay,
                        int *level, int *players) {
    static launcher L;
    /* The mouse: in use since it last moved (the pointer stands at it), until a key or the controller is used. */
    int mouseOn = 0;
    float mouseX = 160.0f, mouseY = 120.0f;
    /* The mouse counts once it stands 6 pixels away from its place now and from the window's middle: a game that held
       the mouse lets go of it as it ends, and that moves the pointer to the middle. */
    int mouseFree = 0, fromX = 0, fromY = 0;
    int printed = 0;
    /* A test: G64_LAUNCHER_AUTO=host or join:CODE presses Host or Join at once, and list joins the first open game.
       G64_LAUNCHER_PACK=yes or no answers the host's level pack. */
    const char *autoPress = getenv("G64_LAUNCHER_AUTO");
    const char *accept = getenv("G64_LAUNCHER_PACK");
    /* A test: G64_LAUNCHER_START=N presses START NOW once N players are in a hosted game (not in the lobby) and the
       choice of pack has settled. N:MS presses it MS milliseconds after that. */
    int startAt = getenv("G64_LAUNCHER_START") ? atoi(getenv("G64_LAUNCHER_START")) : 0;
    int startWait = getenv("G64_LAUNCHER_START") && strchr(getenv("G64_LAUNCHER_START"), ':')
                        ? atoi(strchr(getenv("G64_LAUNCHER_START"), ':') + 1)
                        : 0;
    Uint32 startSeen = 0;
    int startSeenSet = 0;
    /* A test: G64_LAUNCHER_ROUNDS lists what each visit of the start screen does, one after another and round again,
       split by commas: alone (host, and start at once), solo (Singleplayer's NEW GAME), studio (STUDIO), host2 (host, and start with
       2 players), list (join the first open game), canvas (the level editor's CANVAS), levels (LEVEL SELECT with
       CHOSIS at Atlantis 1) or editlevel (EDIT LEVEL's Atlantis 1) (tests/rom/menu.py). */
    static int round;
    int soloNow = 0;
    int studioNow = 0;
    /* A game alone from here is solo unless STUDIO is pressed. */
    soloStudio = 0;
    /* Back from a game to the lobby (netplay_lobby): the start screen opens on the waiting page of the same
       session. The tests' presses don't count here. */
    int lobby = netplay_in_lobby();
    if (lobby) {
        autoPress = NULL;
        accept = NULL;
    }
    if (getenv("G64_LAUNCHER_ROUNDS") && !lobby) {
        static char what[16];
        const char *r = getenv("G64_LAUNCHER_ROUNDS");
        int n = 0, i;
        for (i = 0; r[i]; i++)
            n += r[i] == ',';
        n++;
        {
            int k = round % n;
            const char *at = r;
            size_t len;
            while (k-- > 0)
                at = strchr(at, ',') + 1;
            len = strchr(at, ',') ? (size_t)(strchr(at, ',') - at) : strlen(at);
            snprintf(what, sizeof what, "%.*s", (int)len, at);
        }
        printf("start screen round %d: %s\n", round + 1, what);
        fflush(stdout);
        round++;
        autoPress = NULL;
        startAt = 0;
        if (!strcmp(what, "alone")) {
            autoPress = "host";
            startAt = 1;
        } else if (!strcmp(what, "host2")) {
            autoPress = "host";
            startAt = 2;
        } else if (!strcmp(what, "list")) {
            autoPress = "list";
        } else if (!strcmp(what, "solo")) {
            soloNow = 30;
        } else if (!strcmp(what, "studio")) {
            studioNow = 30;
        } else if (!strcmp(what, "canvas")) {
            autoPress = "canvas";
        } else if (!strcmp(what, "levels") || !strcmp(what, "editlevel")) {
            autoPress = what;
        }
    }
    /* A test: G64_LAUNCHER_KEYS lists keys that the start screen gets one after another, four a second: up,
       down, left, right, a, b, back (backspace), a word to type (t:WORD), or the controller's A and right (pa, pr).
       A semicolon starts the keys of the next visit. */
    int testPad = 0; /* the test keys pa, pb, pu, pd, pl, pr and ps: the controller's buttons, for one frame */
    const char *keys = getenv("G64_LAUNCHER_KEYS");
    if (keys && strchr(keys, ';') && !lobby) {
        static char visitKeys[4096];
        static int visit;
        const char *at = keys, *end;
        int v;
        for (v = 0; v < visit && at; v++) {
            at = strchr(at, ';');
            at = at ? at + 1 : NULL;
        }
        visit++;
        visitKeys[0] = 0;
        if (at) {
            end = strchr(at, ';');
            snprintf(visitKeys, sizeof visitKeys, "%.*s", (int)(end ? end - at : (long)strlen(at)), at);
        }
        keys = visitKeys;
    }
    int keyFrame = 0;
    /* The tests' keys and START NOW are for the first visit: in the lobby the test presses the keys itself. */
    if (lobby) {
        keys = NULL;
        startAt = 0;
    }
    Uint32 padAt = 0;
    /* The controller's buttons that are down as the start screen opens count as held: a button still down from the
       game (the A that answered Back to the lobby's Yes) doesn't press the page's first bar. */
    int padHeld = g64_title_pad();

    if (!colorsLoaded)
        load_colors();
    if (!nameLoaded)
        load_name();
    {
        static int apLoaded;
        if (!apLoaded)
            load_ap_fields();
        apLoaded = 1;
    }
    g64_load_options(1);
    /* In the lobby the session's pack stays: no pack is loaded here. */
    if (!lobby)
        find_packs();
    load_friends();
    packLocal = packChoice >= 0 && netplay_pack_local(rom, romSize);
    if (L.wanted == 0) {
        L.wanted = *players >= 2 && *players <= 16 ? *players : savedWanted ? savedWanted : 2;
        snprintf(L.title, sizeof L.title, "%s", netplay_public_title());
    }
    L.selectWhat = -1;
    L.roomsSeen = -1;
    netplay_save_files(L.files);
    L.relay = relay;
    L.page = PAGE_MAIN;
    L.selected = 0;
    L.optTop = 0;
    L.trying = 0;
    L.deleteAsk = 0;
    L.leaveAsk = 0;
    L.copied = 0;
    L.connecting = 0;
    snprintf(L.error, sizeof L.error, "%s", startError);
    startError[0] = 0;
    /* Back from a game: the page it started from, at the same bar. The tests' rounds start from the first page. */
    if (!lobby && resumePage >= 0 && !getenv("G64_LAUNCHER_ROUNDS")) {
        L.page = resumePage;
        L.selected = resumeSelected;
        L.optTop = resumeTop;
        L.selectWhat = resumeWhat;
    }
    resumePage = resumeWhat = -1;
    /* Back from a Glod race: its results. */
    if (!lobby)
        glod_back(&L);
    if (lobby) {
        /* The host's HOSTING page or a joiner's JOINING page. B leaves the session as before the first game. */
        L.connecting = 1;
        L.hosting = netplay_is_host();
        L.back = L.hosting ? PAGE_HOST : PAGE_JOIN;
        L.backWhat = L.hosting ? R_HOST : R_JOIN;
        L.page = PAGE_WAIT;
        if (L.hosting && netplay_players() >= 2)
            L.wanted = netplay_players();
        /* The host's START NOW is chosen, the joiner's CANCEL. */
        L.selectWhat = L.hosting ? R_START_NOW : R_CANCEL;
        L.waitSub = 0;
        quiet_start(&L);
        L.quietGame = !L.hosting;
        /* The options as the game left them: the host may have changed them during it. */
        if (L.hosting) {
            custom_from_session();
            all_options_from_session();
        }
        log_note_forget();
        if (getenv("G64_LAUNCHER_LOG")) {
            printf("start screen: back in the lobby, %s\n", L.hosting ? "hosting" : "joining");
            fflush(stdout);
        }
    }
    if (autoPress && !strncmp(autoPress, "join:", 5))
        snprintf(L.code, sizeof L.code, "%s", autoPress + 5);
    G64TitleOn(1);
    /* A test: G64_LAUNCHER_TURN=ANGLE holds the glove and the ball still at that turn, in radians. */
    if (getenv("G64_LAUNCHER_TURN"))
        G64TitleTurn(1, (float)atof(getenv("G64_LAUNCHER_TURN")));
    SDL_StartTextInput();
    SDL_GetMouseState(&fromX, &fromY);

    for (;;) {
        SDL_Event e;
        /* A test: G64_TEST_BOTS=SECONDS or SECONDS:PLAYERS turns the Debug menu's Bots on at the first start screen,
           with games of that many seconds. */
        {
            static int asked;
            const char *t = getenv("G64_TEST_BOTS");
            if (t && !asked) {
                asked = 1;
                g64_set_bots(1, 1, strchr(t, ':') ? atoi(strchr(t, ':') + 1) : 4);
                botsLength = (Uint32)atoi(t) * 1000u;
            }
        }
        /* The Debug menu's Bots: the next pack's game starts here. */
        if (botsOn && !L.connecting && !lobby) {
            /* With no pack to play, the run ends: left on, it would start by itself once a pack shows, such as a
               save of the level editor. */
            if (packCount > 0)
                bots_play(&L, rom, romSize);
            else
                g64_set_bots(0, botsMinutes, botsPlayers);
        }
        /* The player's input in this frame: a move up or down, left or right, a press of A or B, typed text. erase is
           2 for a Backspace that repeats. */
        int move = 0, change = 0, pressA = 0, pressB = 0, erase = 0, what, pageMove = 0;
        /* A came from a click, or the click was on a value's minus or plus. */
        int clicked = 0;
        /* The controller's own A: on a text row it opens the on-screen keyboard. Its Z takes a letter away. */
        int padA = 0, padErase = 0;
        /* The controller's presses for the on-screen keyboard while it is open (G64_OSK_ bits). */
        int oskPress = 0;
        /* A key or the controller was used: the pointer goes back to the chosen bar. The mouse wheel's notches. */
        int keysUsed = 0, wheel = 0, mouseMoved = 0;
        char typed[64] = "";
        const char *room;

        while (SDL_PollEvent(&e)) {
            port_note_device(&e);
            if (e.type == SDL_QUIT) {
                netplay_cancel();
                G64TitleOn(0);
                SDL_StopTextInput();
                return -1;
            }
            /* F11 and Alt+Enter switch full screen, as in the game (platform.c). Alt+Enter presses no row. */
            if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                (e.key.keysym.sym == SDLK_F11 ||
                 ((e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) &&
                  (e.key.keysym.mod & KMOD_ALT)))) {
                port_set_fullscreen(!port_fullscreen());
                continue;
            }
            /* A held Escape is one press, also for the menu. */
            if (e.type == SDL_KEYDOWN && e.key.repeat && e.key.keysym.sym == SDLK_ESCAPE)
                continue;
            /* Escape on the first page opens the menu with the player's settings (the picture, the sound, the
               controls), as it does in the game. While it's open, the start screen takes no input. */
            if (menu_is_open() || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE && L.page == PAGE_MAIN &&
                                   !L.connecting)) {
                if (menu_handle_event(&e) || e.type == SDL_KEYDOWN || e.type == SDL_KEYUP || e.type == SDL_TEXTINPUT)
                    continue;
            }
            /* The mouse: moving it over a bar chooses the bar, a left click presses it (or its minus or plus), a
               right click goes back, and the wheel scrolls a long list. A click on nothing or on a gray bar does
               nothing. While the Esc menu is open, the mouse is its own. */
            if (menu_is_open() && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN ||
                                   e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEWHEEL))
                continue;
            if (e.type == SDL_MOUSEMOTION) {
                int w = 0, h = 0;
                SDL_GetWindowSize(window, &w, &h);
                mouseFree |= abs(e.motion.x - fromX) + abs(e.motion.y - fromY) >= 6 &&
                             abs(e.motion.x - w / 2) + abs(e.motion.y - h / 2) >= 6;
                if (mouseFree && mouse_picture(window, e.motion.x, e.motion.y, &mouseX, &mouseY)) {
                    /* A test: G64_LAUNCHER_LOG=1 prints that the pointer stands at the mouse. */
                    if (!mouseOn && getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen pointer: the mouse\n");
                        fflush(stdout);
                    }
                    mouseOn = 1;
                    mouseMoved = 1;
                    L.roomsMoved = 0;
                }
                continue;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN) {
                if (e.button.button == SDL_BUTTON_RIGHT) {
                    pressB = 1;
                } else if (e.button.button == SDL_BUTTON_LEFT &&
                           mouse_picture(window, e.button.x, e.button.y, &mouseX, &mouseY)) {
                    int part, r = G64TitleHit(mouseX, mouseY, &part);
                    if (quiet_now(&L))
                        continue;
                    /* The open games moved under a mouse that rests: the click is for the game it chose. */
                    if (mouseOn && L.roomsMoved && L.page == PAGE_JOIN && r >= 0 && r < rowCount &&
                        rows[r].what == R_ROOM && rows[L.selected].what == R_ROOM)
                        r = L.selected;
                    mouseOn = 1;
                    clicked = 1;
                    if (r == G64_TITLE_HIT_BACK)
                        pressB = 1;
                    else if (r >= 0 && r < rowCount && !(rows[r].flags & G64_TITLE_OFF)) {
                        L.selected = r;
                        int fill = rows[r].what == R_CUSTOM_OPT && part == 0 ? G64TitleFillAt(r, mouseX) : -1;
                        if (fill >= 0)
                            custom_fill(rows[r].room, fill);
                        else if (part != 0)
                            change = part;
                        else
                            pressA = 1;
                    }
                }
                continue;
            }
            if (e.type == SDL_MOUSEWHEEL) {
                wheel += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
                continue;
            }
            if (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT)
                keysUsed = 1;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_UP)
                    move = -1;
                else if (k == SDLK_DOWN || k == SDLK_TAB)
                    move = 1;
                else if (k == SDLK_PAGEUP)
                    pageMove = -1;
                else if (k == SDLK_PAGEDOWN)
                    pageMove = 1;
                else if (k == SDLK_LEFT)
                    change = -1;
                else if (k == SDLK_RIGHT)
                    change = 1;
                else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
                    pressA |= !e.key.repeat;
                else if (k == SDLK_ESCAPE)
                    pressB = 1;
                else if (k == SDLK_BACKSPACE)
                    erase = e.key.repeat ? 2 : 1;
                else if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) {
                    char *clip = SDL_GetClipboardText();
                    if (clip && L.page == PAGE_JOIN && !L.connecting && paste_code(clip, L.code)) {
                        /* A whole room code takes the old one's place, whichever row is chosen. */
                        typed[0] = 0;
                        L.selectWhat = R_JOIN;
                        L.error[0] = 0;
                    } else if (clip) {
                        snprintf(typed, sizeof typed, "%s", clip);
                    }
                    SDL_free(clip);
                }
            } else if (e.type == SDL_TEXTINPUT) {
                size_t n = strlen(typed);
                snprintf(typed + n, sizeof typed - n, "%s", e.text.text);
            }
        }
        if (keys && *keys && ++keyFrame % 15 == 0) {
            const char *end = strchr(keys, ',');
            size_t n = end ? (size_t)(end - keys) : strlen(keys);
            if (n == 2 && !strncmp(keys, "up", 2))
                move = -1;
            else if (n == 4 && !strncmp(keys, "down", 4))
                move = 1;
            else if (n == 4 && !strncmp(keys, "left", 4))
                change = -1;
            else if (n == 5 && !strncmp(keys, "right", 5))
                change = 1;
            else if (n == 1 && keys[0] == 'a')
                pressA = 1;
            else if (n == 1 && keys[0] == 'b')
                pressB = 1;
            else if (n == 4 && !strncmp(keys, "back", 4))
                erase = 1;
            else if (n == 2 && !strncmp(keys, "pa", 2))
                testPad |= G64_PAD_A;
            else if (n == 2 && !strncmp(keys, "pr", 2))
                testPad |= G64_PAD_RIGHT;
            else if (n == 2 && !strncmp(keys, "pl", 2))
                testPad |= G64_PAD_LEFT;
            else if (n == 2 && !strncmp(keys, "pu", 2))
                testPad |= G64_PAD_UP;
            else if (n == 2 && !strncmp(keys, "pd", 2))
                testPad |= G64_PAD_DOWN;
            else if (n == 2 && !strncmp(keys, "ps", 2))
                testPad |= G64_PAD_START | G64_PAD_A;
            else if (n == 2 && !strncmp(keys, "pb", 2))
                testPad |= G64_PAD_B;
            else if (n > 2 && !strncmp(keys, "t:", 2))
                snprintf(typed, sizeof typed, "%.*s", (int)(n - 2), keys + 2);
            keys = end ? end + 1 : keys + n;
        }
        /* The controller, as the game reads it. A move repeats every quarter second while it's held; A, B and Z act
           once for each press. */
        {
            /* A B given to an input in the Controls window doesn't close it, also on the frame it's taken. */
            static int rebinding;
            int raw = g64_title_pad() | testPad, held = raw;
            testPad = 0;
            /* While the Esc menu is open, the start screen takes no buttons. B closes the menu: a window that a
               setting's bar opened has no other way to close from the controller. */
            if (menu_is_open()) {
                if ((raw & ~padHeld) & G64_PAD_B && !rebinding && !menu_rebinding_pad() && !menu_osk_open() &&
                    !menu_question_close()) {
                    menu_close_windows();
                    menu_set_open(0);
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen window: closed by the controller\n");
                        fflush(stdout);
                    }
                }
                held = 0;
            }
            rebinding = menu_rebinding_pad();
            /* The keyboard takes the controller while it is open: the page gets nothing from it. A move repeats
               every quarter second while it's held. Start finishes; it is also A for the page. */
            if (oskWhat >= 0 && !menu_is_open()) {
                int dirs = held & (G64_PAD_UP | G64_PAD_DOWN | G64_PAD_LEFT | G64_PAD_RIGHT), edge = held & ~padHeld;
                if (dirs != 0 && ((edge & dirs) || SDL_GetTicks() - padAt > 250)) {
                    oskPress |= (dirs & G64_PAD_UP)     ? G64_OSK_UP
                                : (dirs & G64_PAD_DOWN) ? G64_OSK_DOWN
                                : (dirs & G64_PAD_LEFT) ? G64_OSK_LEFT
                                                        : G64_OSK_RIGHT;
                    padAt = SDL_GetTicks();
                }
                if (edge & G64_PAD_START)
                    oskPress |= G64_OSK_START;
                else if (edge & G64_PAD_A)
                    oskPress |= G64_OSK_A;
                if (edge & G64_PAD_B)
                    oskPress |= G64_OSK_B;
                if (edge)
                    keysUsed = 1;
                held = 0;
            }
            int dir = held & (G64_PAD_UP | G64_PAD_DOWN | G64_PAD_LEFT | G64_PAD_RIGHT);
            int now = held & ~padHeld;
            if (dir != 0 && ((now & dir) || SDL_GetTicks() - padAt > 250)) {
                if (dir & G64_PAD_UP)
                    move = -1;
                else if (dir & G64_PAD_DOWN)
                    move = 1;
                else
                    change = (dir & G64_PAD_LEFT) ? -1 : 1;
                padAt = SDL_GetTicks();
            }
            if (now & G64_PAD_A)
                pressA = padA = 1;
            if (now & G64_PAD_B)
                pressB = 1;
            if (now & G64_PAD_Z)
                padErase = 1;
            if (now)
                keysUsed = 1;
            /* The buttons down now count as held, also while the menu is open: the B that closes it doesn't go
               back a page as well. */
            padHeld = raw;
        }
        if (keysUsed)
            mouseOn = 0;
        /* The wheel scrolls a long list: up shows the rows before. It stops at the list's ends. */
        if (wheel != 0) {
            if (G64TitleCentered() && L.page != PAGE_JOIN) {
                /* The wheel style turns with the mouse's wheel: the choice moves. */
                move = wheel > 0 ? -1 : 1;
            } else if (scrolls(L.page)) {
                L.optTop -= wheel * (grid_style() ? GRID_LINE : 1);
                if (L.optTop > top_max(L.page))
                    L.optTop = top_max(L.page);
                if (L.optTop < 0)
                    L.optTop = 0;
            } else if (L.page == PAGE_JOIN) {
                int n = netplay_rooms_count();
                L.roomTop -= wheel;
                if (L.roomTop > n - ROOMS_SHOWN)
                    L.roomTop = n - ROOMS_SHOWN;
                if (L.roomTop < 0)
                    L.roomTop = 0;
            }
            mouseMoved = 1;
        }

        if (g64_update_ready()) {
            /* UPDATE put the new program in place: the start screen closes, and platform.c starts it. */
            netplay_cancel();
            G64TitleOn(0);
            SDL_StopTextInput();
            return -1;
        }
        if (apWaiting) {
            ap_client_frame();
            if (ap_client_status() == AP_CLIENT_READY) {
                /* The fields are kept only once they have worked. */
                apUsedPassword = apPassword[0] != 0;
                save_ap_fields();
                apWaiting = 0;
                soloAp = 1;
                soloNewGame = 0;
                resume_here(&L);
                netplay_rooms_close();
                G64TitleOn(0);
                SDL_StopTextInput();
                return 0;
            }
            if (ap_client_status() == AP_CLIENT_FAILED) {
                snprintf(L.error, sizeof L.error, "%s", ap_reason_label(ap_client_reason()));
                L.selectWhat = ap_reason_row(ap_client_reason());
                ap_client_end();
                apWaiting = 0;
                build_page(&L);
            }
        }
        if (L.connecting && L.hosting && netplay_lobby_host()) {
            /* The host's latest choices: the session shows them to the joiners, and the start takes them. */
            lobby_pack_settle(&L, 0);
            /* The room doesn't start before START NOW (netplay_set_wait_start), nor while a new choice of pack
               settles. */
            netplay_lobby_hold(lobbyPackWait);
            send_options(packChoice >= 0 ? packList[packChoice].dir : NULL);
            send_addon_options();
            custom_to_session();
            netplay_lobby_update();
        }
        if (L.connecting) {
            int r = netplay_poll();
            if (r > 0) {
                *level = netplay_level();
                *players = netplay_players();
                if (!L.trying) {
                    resumePage = L.back;
                    resumeWhat = L.backWhat;
                    resumeSelected = resumeTop = 0;
                }
                G64TitleOn(0);
                SDL_StopTextInput();
                return 1;
            }
            if (r < 0) {
                snprintf(L.error, sizeof L.error, "%s", netplay_error());
                L.roomsSeen = -1;
                L.leaveAsk = 0;
                netplay_cancel();
                L.connecting = 0;
                L.page = L.back;
                L.selectWhat = L.backWhat;
                L.optTop = top_max(L.page);
                if (L.trying)
                    editor_gone(&L, rom, romSize);
                /* A download may have come in before the game failed. */
                refresh_packs();
            }
        }
        room = netplay_room_code();
        if (L.connecting && L.hosting && room[0] && !printed) {
            printf("g64coopdx: Room code: %s\n", room);
            fflush(stdout);
            printed = 1;
        }
        /* The open games that hosts have listed, for this build. The titles are other players' text. */
        if (!L.connecting && (L.page == PAGE_JOIN || (autoPress && !strcmp(autoPress, "list"))))
            rooms_follow(&L, relay);

        /* An error from before goes when the list of open games changes. The first list after the error only
           counts the games. */
        if (!L.connecting && L.page == PAGE_JOIN && netplay_rooms_count() >= 0) {
            if (L.roomsSeen >= 0 && netplay_rooms_count() != L.roomsSeen)
                L.error[0] = 0;
            L.roomsSeen = netplay_rooms_count();
        }

        build_page(&L);

        /* The mouse over a bar chooses it. Only a move counts (or the wheel, which moves the rows under it): a mouse
           that rests leaves the keys' choice alone. */
        if (mouseOn && mouseMoved && !menu_is_open()) {
            int part, r = G64TitleHit(mouseX, mouseY, &part);
            /* On Archipelago's page a bar of typed text keeps the typing until a click or a key chooses another: a
               nudge of the mouse must not send the next letters to another field. */
            if (L.page == PAGE_AP && rowCount > 0 && (rows[L.selected].flags & G64_TITLE_TEXT))
                r = -1;
            /* The wheel turns when its choice changes: the mouse over a row doesn't choose it, a click does. */
            if (G64TitleCentered())
                r = -1;
            if (r >= 0 && r < rowCount && !(rows[r].flags & G64_TITLE_OFF))
                L.selected = r;
        }

        /* The tests' presses. solo is Singleplayer's NEW GAME. */
        if (studioNow > 0 && --studioNow == 0) {
            soloStudio = 1;
            soloContinueSlot = -1;
            soloNewGame = 0;
            netplay_rooms_close();
            G64TitleOn(0);
            SDL_StopTextInput();
            return 0;
        }
        if (soloNow > 0 && --soloNow == 0) {
            soloContinueSlot = -1;
            soloNewGame = 1;
            netplay_rooms_close();
            G64TitleOn(0);
            SDL_StopTextInput();
            return 0;
        }
        if (autoPress && !L.connecting) {
            if (!strcmp(autoPress, "host")) {
                custom_arm(custom_host_nonstop());
                if (start(&L, rom, romSize, NULL, PAGE_HOST)) {
                    printed = 0;
                }
                autoPress = NULL;
            } else if (!strncmp(autoPress, "join:", 5)) {
                start(&L, rom, romSize, L.code, PAGE_JOIN);
                autoPress = NULL;
            } else if (!strcmp(autoPress, "canvas")) {
                start_editor(&L, rom, romSize, -1, 1, NULL);
                autoPress = NULL;
            } else if (!strcmp(autoPress, "levels")) {
                L.file = 1;
                start_single(&L, rom, romSize, NETPLAY_SINGLE_LEVELS, 1, 10, NULL);
                autoPress = NULL;
            } else if (!strcmp(autoPress, "editlevel")) {
                start_editor(&L, rom, romSize, 10, 0, NULL);
                autoPress = NULL;
            } else if (!strcmp(autoPress, "list") && netplay_rooms_count() > 0) {
                const net_room *r = netplay_room(0);
                char c[NETPLAY_ROOM_CODE + 1];
                snprintf(c, sizeof c, "%s", r->code);
                start(&L, rom, romSize, c, PAGE_JOIN);
                autoPress = NULL;
            }
        }
        if (quiet_now(&L)) {
            if (L.quietGame && (pressA || pressB)) {
                L.quietAt = SDL_GetTicks();
                pressB = 0;
            }
            pressA = padA = 0;
            if (clicked)
                change = 0;
        }

        /* As START NOW: once the choice of pack has settled. */
        if (startAt > 0 && L.connecting && L.hosting && netplay_joined() >= startAt && !lobbyPackWait) {
            if (!startSeenSet) {
                startSeen = SDL_GetTicks();
                startSeenSet = 1;
            }
            if (SDL_GetTicks() - startSeen >= (Uint32)(startWait > 0 ? startWait : 0)) {
                lobby_pack_settle(&L, 1);
                netplay_start_now();
                startAt = 0;
            }
        }
        if (accept && netplay_pack_asking()) {
            netplay_pack_answer(!strcmp(accept, "yes"));
            accept = NULL;
        }

        /* On the list of open games, moving past its first or last shown game shows the one before or after. */
        if (move != 0 && L.page == PAGE_JOIN && rowCount > 2 && rows[L.selected].what == R_ROOM) {
            int n = netplay_rooms_count();
            if (move > 0 && L.selected == rowCount - 1 && L.roomTop + ROOMS_SHOWN < n) {
                L.roomTop++;
                move = 0;
            } else if (move < 0 && L.selected == 2 && L.roomTop > 0) {
                L.roomTop--;
                move = 0;
            }
        }
        /* In the grid of tiles, left and right go to the tile beside, and up and down to the tile above or below.
           Down goes to the nearest tile of the next line when no tile is straight below. */
        if ((change != 0 || move != 0) && rowCount > 0 && G64TitleColumns() > 1 && (!L.connecting || L.waitSub)) {
            int cols = G64TitleColumns(), s = rowFirst + L.selected, step = change != 0 ? change : move * cols;
            int t = s + step, k;
            /* Past gray tiles, as a list does. */
            while (grid_row(t) == G64_TITLE_OFF)
                t += step;
            /* No tile straight below: the nearest one in the lines below that isn't gray, the first such line. */
            if (step == cols && grid_row(t) < 0) {
                t = -1;
                for (k = (s / cols + 1) * cols; k < rowAll; k++) {
                    int apart = abs(k % cols - s % cols), best = t < 0 ? cols : abs(t % cols - s % cols);
                    if (t >= 0 && k / cols != t / cols)
                        break;
                    if (grid_row(k) == 0 && apart < best)
                        t = k;
                }
            }
            if (grid_row(t) == 0) {
                L.optTop = top_for(L.page, L.optTop, t);
                L.selected = t - L.optTop;
                build_page(&L);
            }
            change = 0;
            move = 0;
        }
        /* In a long list, left and right (and Page Up and Page Down) move a window's worth of rows. They stop at
           the list's ends. */
        if (rowCount > 0 && scrolls(L.page) &&
            (pageMove != 0 ||
             (change != 0 && !(rows[L.selected].flags & (G64_TITLE_ARROWS | G64_TITLE_TEXT))))) {
            int s = rowFirst + L.selected + (pageMove != 0 ? pageMove : change) * rows_shown();
            int d = s < rowFirst + L.selected ? 1 : -1;
            s = s < 0 ? 0 : s >= rowAll ? rowAll - 1 : s;
            while (s >= 0 && s < rowAll && s < ROWS_ALL && (rowFlagsAll[s] & G64_TITLE_OFF))
                s += d;
            if (s >= 0 && s < rowAll) {
                L.optTop = top_for(L.page, L.optTop, s);
                L.selected = s - L.optTop;
                build_page(&L);
            }
            change = 0;
        }
        /* Up and down go to the next row that isn't grayed out. Past the first or last row, the choice goes round to
           the other end. The window of rows follows the choice. */
        if (move != 0 && rowCount > 0 && rowAll > 0) {
            int i, was = rowFirst + L.selected, s = was;
            for (i = 0; i < rowAll; i++) {
                s = (s + move + rowAll) % rowAll;
                if (s >= ROWS_ALL || !(rowFlagsAll[s] & G64_TITLE_OFF))
                    break;
            }
            /* JOIN GAME's open games scroll by themselves: going round shows their other end (build_once keeps roomTop
               inside the list). */
            if (L.page == PAGE_JOIN && (move > 0 ? s < was : s > was))
                L.roomTop = move > 0 ? 0 : netplay_rooms_count();
            L.optTop = top_for(L.page, L.optTop, s);
            L.selected = s - L.optTop;
            build_page(&L);
        }
        what = rowCount > 0 ? rows[L.selected].what : -1;

        /* Typing goes into the chosen row when it holds text: the name, the title or the room code. Backspace
           takes a character away there; elsewhere it goes back, as B does. */
        /* The keyboard closes when another bar is chosen, and Escape or a right click closes it. */
        if (oskWhat >= 0 && (oskWhat != what || pressB)) {
            osk_set(-1, "", 0);
            pressB = 0;
            build_page(&L);
        }
        if (what == R_AP_SERVER || what == R_AP_SLOT || what == R_AP_PASSWORD) {
            /* Archipelago's fields keep any printable character as typed: a slot's name is case-sensitive, and
               the page draws what the font has. The controller steps through the menu's letters. */
            char *buf = what == R_AP_SERVER ? apServer : what == R_AP_SLOT ? apSlot : apPassword;
            size_t size = what == R_AP_SERVER ? sizeof apServer : what == R_AP_SLOT ? sizeof apSlot : sizeof apPassword;
            size_t n = strlen(buf);
            const char *t;
            int changed = 0;
            if (!apWaiting) {
                if ((erase || padErase) && n > 0) {
                    buf[--n] = 0;
                    changed = 1;
                }
                for (t = typed; *t; t++)
                    if (*t >= 32 && *t < 127 && n + 1 < size) {
                        buf[n++] = *t;
                        buf[n] = 0;
                        changed = 1;
                    }
                /* The controller's A opens the keyboard; while it is open, its keys type. */
                if (padA && oskWhat < 0) {
                    osk_set(what, buf, (int)size - 1);
                    pressA = 0;
                    build_page(&L);
                } else if (oskWhat == what && oskPress) {
                    if (g64_osk_press(&osk, oskPress)) {
                        osk_copy(buf, size);
                        changed = 1;
                        osk_log();
                    }
                    if (osk.done)
                        osk_set(-1, "", 0);
                    build_page(&L);
                } else if (oskWhat == what && changed) {
                    osk_sync(buf);
                }
                if (changed && what == R_AP_SERVER) {
                    split_ap_link();
                    if (oskWhat == what)
                        osk_sync(buf);
                }
            }
            if (changed) {
                /* The reason of the last failure goes once the player changes a field. */
                L.error[0] = 0;
                build_page(&L);
            }
        } else if (what == R_NAME || what == R_TITLE || what == R_CODE || what == R_GLOD_NAME || what == R_GLOD_CODE) {
            char *buf = what == R_NAME        ? nameText
                        : what == R_TITLE     ? L.title
                        : what == R_GLOD_NAME ? glodName
                        : what == R_GLOD_CODE ? glodCode
                                              : L.code;
            size_t size = what == R_NAME        ? sizeof nameText
                          : what == R_TITLE     ? sizeof L.title
                          : what == R_GLOD_NAME ? sizeof glodName
                          : what == R_GLOD_CODE ? sizeof glodCode
                                                : sizeof L.code;
            size_t n = strlen(buf);
            int changed = 0;
            const char *t;
            /* The controller's Z takes the last letter away, as Backspace does. */
            if ((erase || padErase) && n > 0) {
                buf[--n] = 0;
                changed = 1;
            }
            for (t = typed; *t; t++) {
                /* A name or a title takes only what the game's fonts draw: other players see it in them. */
                char c = what == R_CODE ? code_char(*t) : G64TitleDrawable(*t) ? *t : 0;
                if (c && n + 1 < size) {
                    buf[n++] = c;
                    buf[n] = 0;
                    changed = 1;
                }
            }
            /* The controller's A opens the keyboard; while it is open, its keys type. A complete room code too: it may
               be wrong or an old one. Enter on it joins. */
            if (padA && oskWhat < 0) {
                osk_set(what, buf, what == R_CODE ? NETPLAY_ROOM_CODE : (int)size - 1);
                pressA = 0;
                build_page(&L);
            } else if (oskWhat == what && oskPress) {
                if (g64_osk_press(&osk, oskPress)) {
                    osk_copy(buf, size);
                    changed = 1;
                    osk_log();
                }
                if (osk.done) {
                    osk_set(-1, "", 0);
                    /* The next A joins. */
                    if (what == R_CODE && strlen(L.code) == NETPLAY_ROOM_CODE)
                        L.selectWhat = R_JOIN;
                }
                build_page(&L);
            } else if (oskWhat == what && changed) {
                osk_sync(buf);
            }
            if (changed && what == R_NAME)
                save_name();
            if (changed && what == R_TITLE) {
                netplay_set_public(netplay_public(), L.title);
                save_options(L.wanted);
            }
        } else if (erase == 1 && !L.connecting) {
            /* Backspace doesn't cancel a wait: on that page only B, Escape and CANCEL do. */
            pressB = 1;
        }
        /* A NAME left empty, or with spaces alone, is the name that the program uses: it shows once the row isn't
           chosen. */
        if (what != R_NAME && blank(nameText))
            snprintf(nameText, sizeof nameText, "%s", netplay_name());
        /* A move to another row takes an old error away. */
        if ((move != 0 || change != 0) && !L.connecting)
            L.error[0] = 0;

        /* A row that went gray under the choice (build_once) takes no press and no change. */
        if (rowCount > 0 && (rows[L.selected].flags & G64_TITLE_OFF))
            pressA = change = 0;
        /* A on a value (a click on its middle too) steps it as right does. */
        if (pressA && rowCount > 0 && (rows[L.selected].flags & G64_TITLE_ARROWS) &&
            !(rows[L.selected].flags & G64_TITLE_TEXT) && !(rows[L.selected].flags & G64_TITLE_OFF)) {
            pressA = 0;
            change = 1;
        }
        /* Left and right change a value. */
        if (change != 0) {
            switch (what) {
                case R_MOD_PICK: {
                    /* The group's next pack. When the group's pack was the choice, the choice goes with it. */
                    int m = mod_index(&L), next;
                    if (m < 0)
                        break;
                    next = group_step(m, change);
                    snprintf(L.modDir, sizeof L.modDir, "%s", packList[next].dir);
                    snprintf(groupShown, sizeof groupShown, "%s", packList[next].dir);
                    if (packList[next].gameData == -2)
                        packList[next].gameData = netplay_pack_game_data(packList[next].dir, rom, romSize);
                    if (m == packChoice)
                        choose_pack(&L, next, rom, romSize);
                    break;
                }
                case R_MOD_OPTION: {
                    int m = mod_index(&L), k = rows[L.selected].room & 255, flag = (rows[L.selected].room >> 8) - 1;
                    g64_pack_option *o;
                    if (m < 0 || k < 0 || k >= G64_PACK_OPTIONS || !packList[m].opts[k].set)
                        break;
                    o = &packList[m].opts[k];
                    if (flag >= 0) {
                        /* One flag of an option with flags: on or off. */
                        char name[G64_OPTION_NAME];
                        if (flag >= o->flags)
                            break;
                        packList[m].optValue[k] = g64_pack_option_clamp(o, packList[m].optValue[k] ^ (1 << flag));
                        save_mod_options();
                        g64_pack_option_flag(o, flag, name, sizeof name);
                        if (getenv("G64_LAUNCHER_LOG")) {
                            printf("start screen option: %s: %s %s %s\n", packList[m].name, o->label, name,
                                   (packList[m].optValue[k] >> flag) & 1 ? "ON" : "OFF");
                            fflush(stdout);
                        }
                        break;
                    }
                    /* Past either end the value goes round to the other. */
                    if (change > 0 && packList[m].optValue[k] + o->step > o->max)
                        packList[m].optValue[k] = o->min;
                    else if (change < 0 && packList[m].optValue[k] - o->step < o->min)
                        packList[m].optValue[k] = g64_pack_option_clamp(o, o->max);
                    else
                        packList[m].optValue[k] = g64_pack_option_clamp(o, packList[m].optValue[k] + change * o->step);
                    save_mod_options();
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen option: %s: %s %s\n", packList[m].name, o->label,
                               option_text(&packList[m], k));
                        fflush(stdout);
                    }
                    break;
                }
                case R_GLOD_DIFF:
                case R_GLOD_CIRCUIT:
                case R_GLOD_SPLIT:
                case R_GLOD_RACER:
                case R_GLOD_TRACK:
                case R_GLOD_FREE_RACER:
                case R_GLOD_LAPS:
                case R_GLOD_BOTS:
                case R_GLOD_FREE_DIFF:
                case R_GLOD_REVERSE:
                case R_GLOD_STOCK:
                case R_GLOD_MIRROR:
                case R_GLOD_AUTO:
                    glod_step(what, change);
                    build_page(&L);
                    break;
                case R_GLOD_CHEAT:
                    glodCheatsOn ^= 1u << rows[L.selected].room;
                    build_page(&L);
                    break;
                case R_CUSTOM_OPT:
                    if (rows[L.selected].room >= 0 && rows[L.selected].room < G64C_COUNT)
                        custom_step(rows[L.selected].room, change);
                    break;
                case R_CUSTOM_ADVANCED:
                    customAdvanced = !customAdvanced;
                    custom_show_changed();
                    custom_save();
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen custom: ADVANCED %s\n", customAdvanced ? "ON" : "OFF");
                        fflush(stdout);
                    }
                    break;
                case R_CUSTOM_NONSTOP:
                    custom_nonstop_step(&L, change, rom, romSize);
                    break;
                case R_PLAYERS:
                    L.wanted += change;
                    L.wanted = L.wanted < 2 ? 16 : L.wanted > 16 ? 2 : L.wanted;
                    save_options(L.wanted);
                    break;
                case R_BALL_CONTROLS:
                    netplay_set_normal_ball(!netplay_host_normal_ball());
                    save_options(L.wanted);
                    break;
                case R_ANY_BALL:
                    netplay_set_any_ball(!netplay_host_any_ball());
                    own_rules(0);
                    save_options(L.wanted);
                    break;
                case R_ANY_WORLD:
                    netplay_set_any_world(!netplay_host_any_world());
                    save_options(L.wanted);
                    break;
                case R_LISTED:
                    netplay_set_public(!netplay_public(), L.title);
                    save_options(L.wanted);
                    break;
                case R_LEVEL:
                    netplay_set_host_level((netplay_host_level() + change + NETPLAY_HOST_LEVELS) % NETPLAY_HOST_LEVELS);
                    own_rules(1);
                    save_options(L.wanted);
                    break;
                case R_PACK: {
                    /* The packs and none, one after another. An add-on is passed over, and so is a pack that doesn't
                       load. While the session waits, a pack that holds game data is too: it can't go to the
                       players. */
                    int next = packChoice, k;
                    nonstopBefore[0] = 0;
                    for (k = 0; k <= packCount; k++) {
                        next = next + change < -1 ? packCount - 1 : next + change >= packCount ? -1 : next + change;
                        if (addon_at(next) >= 0)
                            continue;
                        if (L.connecting && next >= 0) {
                            if (packList[next].gameData == -2)
                                packList[next].gameData = netplay_pack_game_data(packList[next].dir, rom, romSize);
                            if (packList[next].gameData > 0)
                                continue;
                        }
                        L.error[0] = 0;
                        choose_pack(&L, next, rom, romSize);
                        if (packChoice == next)
                            break;
                    }
                    change = 0;
                    break;
                }
                default:
                    /* The settings' rows (g64_settings_rows). */
                    if (setting_owned(what))
                        g64_setting_change(what, change);
                    /* The start screen writes the host's choices with them, as before. */
                    if (what == R_TAGS || what == R_DELAY)
                        save_options(L.wanted);
                    break;
            }
        }

        /* A presses the chosen row. */
        int clickPage = clicked && pressA ? L.page : -1, clickAsk = L.deleteAsk, clickLeave = L.leaveAsk;
        if (pressA) {
            switch (what) {
                case R_HOST_PAGE:
                case R_JOIN_PAGE:
                case R_SINGLE_PAGE:
                case R_MULTI_PAGE:
                case R_EDITOR_PAGE:
                case R_SETTINGS_PAGE:
                case R_MODS_PAGE:
                case R_PLAYER_PAGE:
                case R_APPEARANCE_PAGE:
                case R_CAMERA_PAGE:
                case R_ONLINE_PAGE:
                case R_LEVELS_PAGE:
                case R_PACKS_PAGE:
                case R_SAVES_PAGE:
                case R_OPTIONS_PAGE:
                case R_SOLO_GAME_PAGE:
                case R_SOLO_CHEATS_PAGE:
                case R_PRACTICE_PAGE:
                    L.page = what == R_HOST_PAGE       ? PAGE_HOST
                             : what == R_JOIN_PAGE     ? PAGE_JOIN
                             : what == R_SINGLE_PAGE   ? PAGE_SINGLE
                             : what == R_MULTI_PAGE    ? PAGE_MULTI
                             : what == R_EDITOR_PAGE   ? PAGE_EDITOR
                             : what == R_SETTINGS_PAGE ? PAGE_SETTINGS
                             : what == R_MODS_PAGE     ? PAGE_MODS
                             : what == R_PLAYER_PAGE   ? PAGE_PLAYER
                             : what == R_APPEARANCE_PAGE ? PAGE_APPEARANCE
                             : what == R_CAMERA_PAGE   ? PAGE_CAMERA
                             : what == R_LEVELS_PAGE   ? PAGE_LEVELS
                             : what == R_PACKS_PAGE    ? PAGE_PACKS
                             : what == R_SAVES_PAGE    ? PAGE_SAVES
                             : what == R_OPTIONS_PAGE  ? PAGE_SOLO_OPTIONS
                             : what == R_SOLO_GAME_PAGE ? PAGE_SOLO_GAME
                             : what == R_SOLO_CHEATS_PAGE ? PAGE_SOLO_CHEATS
                             : what == R_PRACTICE_PAGE ? PAGE_PRACTICE
                                                       : PAGE_ONLINE;
                    L.selected = 0;
                    L.optTop = 0;
                    L.error[0] = 0;
                    if (L.page == PAGE_SINGLE || L.page == PAGE_PRACTICE)
                        netplay_save_files(L.files);
                    /* The pages with packs read the list again: a pack may have come or gone. */
                    if (L.page == PAGE_MODS || L.page == PAGE_PACKS || L.page == PAGE_SAVES || L.page == PAGE_EDITOR ||
                        L.page == PAGE_SINGLE || L.page == PAGE_PRACTICE)
                        refresh_packs();
                    /* MODS opens on the chosen pack. */
                    if (L.page == PAGE_MODS && packChoice >= 0)
                        mods_show(&L, packChoice);
                    break;
                case R_CONTROLS:
                case R_PICTURE:
                case R_SOUND:
                    menu_open_window(what == R_CONTROLS ? MENU_WINDOW_CONTROLS
                                     : what == R_PICTURE ? MENU_WINDOW_GRAPHICS
                                                         : MENU_WINDOW_AUDIO);
                    /* A test: G64_LAUNCHER_LOG=1 prints the window that opens. */
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen window: %s\n", what == R_CONTROLS ? "CONTROLS"
                                                         : what == R_PICTURE ? "GRAPHICS"
                                                                             : "AUDIO");
                        fflush(stdout);
                    }
                    break;
                case R_MOD:
                    /* NONE is chosen at once. A pack opens its page. */
                    if (rows[L.selected].room < 0) {
                        nonstopBefore[0] = 0;
                        choose_pack(&L, -1, rom, romSize);
                        addonSelCount = 0;
                        apply_addons(&L);
                    } else {
                        int m = rows[L.selected].room;
                        snprintf(L.modDir, sizeof L.modDir, "%s", packList[m].dir);
                        snprintf(groupShown, sizeof groupShown, "%s", packList[m].dir);
                        if (packList[m].gameData == -2)
                            packList[m].gameData = netplay_pack_game_data(packList[m].dir, rom, romSize);
                        L.page = PAGE_MOD;
                        L.deleteAsk = 0;
                        L.selected = 0;
                        L.optTop = 0;
                        L.error[0] = 0;
                    }
                    break;
                case R_SWAPS_PAGE:
                    /* The list is read again: a swap pack may have come or gone. */
                    g64_swaps_load();
                    L.page = PAGE_SWAPS;
                    L.selected = 0;
                    L.optTop = 0;
                    L.error[0] = 0;
                    break;
                case R_SWAP:
                    L.swapAt = rows[L.selected].room;
                    L.page = PAGE_SWAP;
                    L.selected = 0;
                    L.optTop = 0;
                    break;
                case R_SWAP_USE: {
                    const g64_swap_pack *sp;
                    int n = g64_swaps_list(&sp);
                    if (L.swapAt >= 0 && L.swapAt < n)
                        g64_swaps_set_on(L.swapAt, !sp[L.swapAt].on);
                    break;
                }
                case R_SWAP_UP:
                case R_SWAP_DOWN: {
                    /* The page follows the pack to its new place, and its bar stays chosen. */
                    const g64_swap_pack *sp;
                    int n = g64_swaps_list(&sp), step = what == R_SWAP_UP ? -1 : 1;
                    if (L.swapAt + step >= 0 && L.swapAt + step < n) {
                        g64_swaps_move(L.swapAt, step);
                        L.swapAt += step;
                    }
                    L.selectWhat = what;
                    break;
                }
                case R_MOD_ADD: {
                    int m = rows[L.selected].room;
                    toggle_addon(&L, m);
                    if (!L.error[0])
                        mods_show(&L, m);
                    break;
                }
                case R_MOD_CHOOSE:
                {
                    /* CHOOSE on the chosen pack takes the choice back: no mod is chosen. MODS then shows the pack's
                       row without CHOSEN. */
                    int m = rows[L.selected].room;
                    nonstopBefore[0] = 0;
                    choose_pack(&L, m == packChoice ? -1 : m, rom, romSize);
                    if (!L.error[0])
                        mods_show(&L, m);
                    break;
                }
                case R_MOD_PLAY:
                case R_LOAD_PACK: {
                    /* A pack with its own level plays there at once, and so does a pack that plays only at its
                       start= level. Another pack of a script alone asks for the level. */
                    int m = rows[L.selected].room;
                    if (packList[m].level == PACK_ALL_LEVELS && packList[m].startOnly && packList[m].start >= 0)
                        start_single(&L, rom, romSize, NETPLAY_SINGLE_PACK, what == R_LOAD_PACK, packList[m].start,
                                     packList[m].dir);
                    else if (packList[m].level == PACK_ALL_LEVELS)
                        pack_levels_show(&L, m, what == R_MOD_PLAY ? PAGE_MOD : PAGE_LOAD);
                    else
                        start_single(&L, rom, romSize, NETPLAY_SINGLE_PACK, what == R_LOAD_PACK, -1, packList[m].dir);
                    break;
                }
                case R_PACK_LEVEL: {
                    int m = pack_by_dir(L.playDir);
                    if (m >= 0)
                        start_single(&L, rom, romSize, NETPLAY_SINGLE_PACK, packLevelsFrom == PAGE_LOAD, rows[L.selected].room,
                                     packList[m].dir);
                    break;
                }
                case R_MOD_EDIT:
                    start_editor(&L, rom, romSize, -1, 0, packList[rows[L.selected].room].dir);
                    break;
                case R_MOD_CHECK:
                    check_pack(rows[L.selected].room, rom, romSize);
                    break;
                case R_MOD_DELETE:
                case R_GLOD_DELETE:
                    L.deleteAsk = 1;
                    L.selected = 1;
                    L.optTop = 0;
                    break;
                case R_DELETE_YES:
                    quiet_start(&L);
                    if (L.page == PAGE_GLOD_MODES) {
                        L.deleteAsk = 0;
                        memset(glod_slot(), 0, sizeof(G64PodSlot));
                        glod_save();
                        L.page = PAGE_GLOD;
                        L.selected = glodSlot;
                        L.optTop = 0;
                    } else if (mod_index(&L) >= 0)
                        delete_pack(&L, mod_index(&L), rom, romSize);
                    break;
                case R_DELETE_NO:
                    L.deleteAsk = 0;
                    L.selectWhat = L.page == PAGE_GLOD_MODES ? R_GLOD_DELETE : R_MOD_DELETE;
                    break;
                case R_CANVAS:
                    start_editor(&L, rom, romSize, -1, 1, NULL);
                    break;
                case R_EDIT_LEVEL:
                    start_editor(&L, rom, romSize, rows[L.selected].room, 0, NULL);
                    break;
                case R_EDIT_PACK:
                    start_editor(&L, rom, romSize, -1, 0, packList[rows[L.selected].room].dir);
                    break;
                case R_AP_PAGE:
                    L.page = PAGE_AP;
                    /* The page opens where the player has something to do: the server or the slot when one is empty,
                       the password when the last good connection used one, and CONNECT otherwise. */
                    L.selectWhat = !apServer[0] ? R_AP_SERVER
                                   : !apSlot[0] ? R_AP_SLOT
                                   : apUsedPassword && !apPassword[0] ? R_AP_PASSWORD
                                                                      : R_AP_CONNECT;
                    L.selected = 0;
                    L.optTop = 0;
                    L.error[0] = 0;
                    break;
                case R_AP_CONNECT:
                    if (!apWaiting && ap_client_address_ok(apServer) && apSlot[0]) {
                        char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
                        char folder[700];
                        snprintf(folder, sizeof folder, "%sarchipelago", pref ? pref : "");
                        if (pref)
                            SDL_free(pref);
                        L.error[0] = 0;
                        if (ap_client_begin(apServer, apSlot, apPassword, folder) == 0)
                            apWaiting = 1;
                        L.selectWhat = R_AP_CONNECT;
                        build_page(&L);
                    }
                    break;
                case R_CONTINUE:
                    soloAp = 0;
                    soloContinueSlot = solo_last();
                    soloNewGame = 0;
                    resume_here(&L);
                    netplay_rooms_close();
                    G64TitleOn(0);
                    SDL_StopTextInput();
                    return 0;
                case R_GLOD_PAGE:
                    glod_load();
                    L.page = PAGE_GLOD;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_SLOT:
                    glodSlot = rows[L.selected].room;
                    glodName[0] = 0;
                    glod_keep_slot(glodSlot);
                    glod_cup_own();
                    L.page = glod_slot()->used ? PAGE_GLOD_MODES : PAGE_GLOD_NEW;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_CREATE:
                    if (!glod_named())
                        break;
                    g64_podsave_new(glod_slot(), glodName);
                    glod_save();
                    glod_cup_own();
                    L.page = PAGE_GLOD_MODES;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_CODES:
                case R_GLOD_CHEATS:
                    glodCode[0] = 0;
                    L.page = what == R_GLOD_CODES ? PAGE_GLOD_CODE : PAGE_GLOD_CHEATS;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_CODE_OK: {
                    /* A good code is kept in the slot. The page goes back to the modes, which may show CHEATS now. */
                    int c = g64_podtour_code(glod_slot(), glodCode);
                    glodCode[0] = 0;
                    if (getenv("G64_LAUNCHER_LOG"))
                        printf("start screen: Glod code %d\n", c);
                    if (c >= 0) {
                        glod_save();
                        L.page = PAGE_GLOD_MODES;
                        L.selectWhat = R_GLOD_CODES;
                    }
                    L.optTop = 0;
                    build_page(&L);
                    break;
                }
                case R_GLOD_CHEAT:
                    glodCheatsOn ^= 1u << rows[L.selected].room;
                    build_page(&L);
                    break;
                case R_GLOD_RACE:
                case R_GLOD_GO:
                    if (!glod_race(&L, rom, romSize))
                        build_page(&L);
                    break;
                case R_GLOD_MODE:
                    glodMode = rows[L.selected].room;
                    glod_free_check();
                    L.page = glodMode == GLOD_TOUR ? PAGE_GLOD_GARAGE : PAGE_GLOD_SETUP;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_PARTS:
                case R_GLOD_JUNK:
                case R_GLOD_LINE:
                case R_GLOD_NEXT:
                    if (what == R_GLOD_LINE)
                        glodLine = rows[L.selected].room;
                    L.page = what == R_GLOD_PARTS ? PAGE_GLOD_PARTS
                             : what == R_GLOD_JUNK ? PAGE_GLOD_JUNK
                             : what == R_GLOD_LINE ? PAGE_GLOD_LINE
                             : glodMode == GLOD_TOUR ? PAGE_GLOD_GARAGE
                                                     : PAGE_GLOD_SETUP;
                    L.selected = 0;
                    L.optTop = 0;
                    build_page(&L);
                    break;
                case R_GLOD_BUY:
                case R_GLOD_SELL:
                case R_GLOD_REPAIR:
                case R_GLOD_JUNK_PART:
                case R_GLOD_HELPERS: {
                    G64PodSlot *sl = glod_slot();
                    int done = what == R_GLOD_BUY      ? g64_podtour_buy(sl, glodLine)
                               : what == R_GLOD_SELL   ? g64_podtour_sell(sl, glodLine)
                               : what == R_GLOD_REPAIR ? g64_podtour_repair(sl, glodLine)
                               : what == R_GLOD_HELPERS ? g64_podtour_helper(sl)
                                                        : g64_podtour_junk_buy(sl, rows[L.selected].room);
                    if (done)
                        glod_save();
                    build_page(&L);
                    break;
                }
                case R_STUDIO:
                    /* The game at power-on, with the studio's timeline and windows (platform.c). Its save stays in
                       memory, and solo's file and options don't take part. */
                    soloAp = 0;
                    soloStudio = 1;
                    soloContinueSlot = -1;
                    soloNewGame = 0;
                    resume_here(&L);
                    netplay_rooms_close();
                    G64TitleOn(0);
                    SDL_StopTextInput();
                    return 0;
                case R_NEW_GAME:
                    soloAp = 0;
                    soloContinueSlot = -1;
                    soloNewGame = 1;
                    resume_here(&L);
                    netplay_rooms_close();
                    G64TitleOn(0);
                    SDL_StopTextInput();
                    return 0;
                case R_LEVEL_SELECT:
                case R_CHEATS: {
                    /* SAVE FILE opens on the file played last, or else on the first file that isn't empty. */
                    int last = solo_last(), f;
                    customPlay = 0;
                    singleTool = what == R_CHEATS ? NETPLAY_SINGLE_CHEATS : NETPLAY_SINGLE_LEVELS;
                    netplay_save_files(L.files);
                    L.page = PAGE_FILES;
                    if (last < 0 || !L.files[last].used)
                        for (last = 0, f = NETPLAY_SAVE_FILES - 1; f >= 0; f--)
                            if (L.files[f].used)
                                last = f;
                    show_row(&L, last);
                    L.error[0] = 0;
                    break;
                }
                case R_FILE:
                    L.file = rows[L.selected].room;
                    L.page = PAGE_PLAY;
                    L.optTop = 0;
                    L.selected = 0;
                    L.error[0] = 0;
                    break;
                case R_LOAD_PAGE:
                    refresh_packs();
                    L.page = PAGE_LOAD;
                    L.optTop = 0;
                    L.selected = 0;
                    L.error[0] = 0;
                    break;
                case R_PLAY_LEVEL:
                    if (customPlay)
                        custom_arm(-1);
                    start_single(&L, rom, romSize, singleTool, !customPlay, rows[L.selected].room, NULL);
                    break;
                case R_CUSTOM_PAGE:
                    customFrom = L.connecting ? PAGE_HOST : L.page;
                    custom_load();
                    /* While the session waits: the page shows the session's options, and changes go to it. */
                    if (L.connecting) {
                        custom_from_session();
                        L.waitSub = PAGE_CUSTOM;
                    }
                    L.page = PAGE_CUSTOM;
                    L.selected = 0;
                    L.optTop = 0;
                    L.error[0] = 0;
                    refresh_packs();
                    if (getenv("G64_LAUNCHER_LOG")) {
                        printf("start screen custom page: %s\n", customFrom == PAGE_HOST ? "HOST GAME" : "SINGLEPLAYER");
                        fflush(stdout);
                    }
                    break;
                case R_CUSTOM_DEFAULTS:
                    custom_defaults();
                    break;
                case R_CUSTOM_PLAY: {
                    /* Non-stop at its start, or else SAVE FILE and the levels, as LEVEL SELECT. */
                    int ns = custom_nonstop_now(), last = solo_last(), f;
                    if (ns >= 0) {
                        custom_arm(ns);
                        netplay_set_no_addons();
                        start_single(&L, rom, romSize, NETPLAY_SINGLE_PACK, 0, packList[ns].start, packList[ns].dir);
                        break;
                    }
                    customPlay = 1;
                    singleTool = NETPLAY_SINGLE_LEVELS;
                    netplay_save_files(L.files);
                    L.page = PAGE_FILES;
                    if (last < 0 || !L.files[last].used)
                        for (last = 0, f = NETPLAY_SAVE_FILES - 1; f >= 0; f--)
                            if (L.files[f].used)
                                last = f;
                    show_row(&L, last);
                    L.error[0] = 0;
                    break;
                }
                case R_UPDATE:
                    g64_update_choose();
                    break;
                case R_QUIT:
                    netplay_cancel();
                    G64TitleOn(0);
                    SDL_StopTextInput();
                    return -1;
                case R_HOST_OPTIONS:
                    if (packChoice < 0)
                        break;
                    snprintf(L.modDir, sizeof L.modDir, "%s", packList[packChoice].dir);
                    if (L.connecting)
                        L.waitSub = PAGE_HOST_OPTIONS;
                    L.page = PAGE_HOST_OPTIONS;
                    L.selected = 0;
                    L.optTop = 0;
                    break;
                case R_TRY: {
                    /* The pack's level alone: a game hosted on this machine, with no relay, that starts at once in
                       the pack's level. Nobody else can join it. */
                    char err[160];
                    netplay_set_start_alone(1);
                    netplay_set_wait_start(0);
                    netplay_set_start_level(netplay_pack_level());
                    send_options(packChoice >= 0 ? packList[packChoice].dir : NULL);
                    send_addon_options();
                    custom_arm(custom_host_nonstop());
                    L.error[0] = 0;
                    if (netplay_start(NULL, 0, NULL, NULL, 2, 0, rom, romSize, err, sizeof err) != 0) {
                        snprintf(L.error, sizeof L.error, "%s", err);
                        netplay_set_start_alone(0);
                        netplay_set_start_level(-1);
                    } else {
                        L.connecting = 1;
                        L.hosting = 1;
                        L.trying = 1;
                        L.copied = 0;
                        L.back = PAGE_HOST;
                        L.backWhat = R_TRY;
                        resume_here(&L);
                        L.selected = 0;
                    }
                    break;
                }
                case R_HOST:
                    if (packLocal)
                        break;
                    send_options(packChoice >= 0 ? packList[packChoice].dir : NULL);
                    send_addon_options();
                    custom_arm(custom_host_nonstop());
                    if (start(&L, rom, romSize, NULL, L.page == PAGE_CUSTOM ? PAGE_CUSTOM : PAGE_HOST))
                        printed = 0;
                    break;
                case R_CODE:
                case R_JOIN:
                    if (strlen(L.code) == NETPLAY_ROOM_CODE)
                        start(&L, rom, romSize, L.code, PAGE_JOIN);
                    break;
                case R_ROOM: {
                    const net_room *r = netplay_room(rows[L.selected].room);
                    char c[NETPLAY_ROOM_CODE + 1];
                    if (r != NULL) {
                        snprintf(c, sizeof c, "%s", r->code);
                        start(&L, rom, romSize, c, PAGE_JOIN);
                    }
                    break;
                }
                case R_COPY:
                    SDL_SetClipboardText(room);
                    L.copied = 1;
                    break;
                case R_START_NOW:
                    lobby_pack_settle(&L, 1);
                    netplay_start_now();
                    break;
                case R_CANCEL:
                    pressB = 1;
                    break;
                case R_PACK_YES:
                case R_PACK_NO:
                    netplay_pack_answer(what == R_PACK_YES);
                    break;
                case R_LEAVE_YES:
                    L.leaveAsk = 0;
                    pressB = 2; /* the answer: leave */
                    break;
                case R_LEAVE_NO:
                    L.leaveAsk = 0;
                    L.selectWhat = L.leaveWhat;
                    break;
                default:
                    break;
            }
        }
        /* B on ARCHIPELAGO while it connects stops the connection and stays on the page. */
        if (pressB && apWaiting) {
            ap_client_end();
            apWaiting = 0;
            pressB = 0;
            L.selectWhat = R_AP_CONNECT;
            build_page(&L);
        }
        /* B goes back to the first page. On a waiting page it cancels. */
        /* A host leaving the HOSTING page is asked once more: the room goes for everyone in it. B again keeps it. */
        /* B on a page that HOSTING opened goes back to HOSTING. */
        if (pressB == 1 && L.connecting && L.waitSub) {
            L.selectWhat = L.waitSub == PAGE_CUSTOM ? R_CUSTOM_PAGE : R_HOST_OPTIONS;
            L.waitSub = 0;
            L.page = PAGE_WAIT;
            pressB = 0;
        }
        if (pressB == 1 && L.connecting && L.hosting && !L.trying) {
            L.leaveAsk = !L.leaveAsk;
            L.selected = 1;
            if (L.leaveAsk)
                L.leaveWhat = what;
            else
                L.selectWhat = L.leaveWhat;
            pressB = 0;
        }
        /* B on a pack's page: from DELETE? back to the page, from the page back to MODS on the pack's row. */
        /* B on a pack's levels: back to the pack's page at PLAY, or to LOAD PACK at the pack. */
        if (pressB && !L.connecting && L.page == PAGE_PACK_LEVELS) {
            int m = pack_by_dir(L.playDir);
            L.page = packLevelsFrom;
            if (packLevelsFrom == PAGE_LOAD && m >= 0) {
                /* LOAD PACK's bar of the pack: one bar for each pack without a group and for each group. */
                int at = -1, j;
                for (j = 0; j <= group_first(m); j++)
                    if (group_first(j) == j)
                        at++;
                show_row(&L, at < 0 ? 0 : at);
            } else {
                L.selectWhat = R_MOD_PLAY;
                L.optTop = 0;
            }
            L.error[0] = 0;
            pressB = 0;
        }
        /* B on a swap pack's page: back to SWAPS on the pack's bar. */
        if (pressB && !L.connecting && L.page == PAGE_SWAP) {
            L.page = PAGE_SWAPS;
            show_row(&L, L.swapAt < 0 ? 0 : L.swapAt);
            pressB = 0;
        }
        if (pressB && !L.connecting && L.page == PAGE_MOD) {
            if (L.deleteAsk) {
                L.deleteAsk = 0;
                L.selectWhat = R_MOD_DELETE;
            } else {
                mods_show(&L, mod_index(&L));
            }
            L.error[0] = 0;
            pressB = 0;
        }
        /* B on GLOD's DELETE? keeps the slot. */
        if (pressB && !L.connecting && L.page == PAGE_GLOD_MODES && L.deleteAsk) {
            L.deleteAsk = 0;
            L.selectWhat = R_GLOD_DELETE;
            pressB = 0;
        }
        if (pressB) {
            if (L.connecting) {
                netplay_cancel();
                L.connecting = 0;
                L.page = L.back;
                L.selectWhat = L.backWhat;
                L.optTop = top_max(L.page);
                if (L.trying)
                    editor_gone(&L, rom, romSize);
                refresh_packs();
            } else if (L.page != PAGE_MAIN) {
                int from;
                L.page = parent_of(L.page, &from);
                L.selectWhat = from;
                L.optTop = 0;
                /* OPTIONS may have changed which save file solo uses, or made CHOSIS. */
                if (L.page == PAGE_SINGLE)
                    netplay_save_files(L.files);
                /* The save files, and Glod's slots, modes and part lines, share one kind of bar each: the one that
                   was opened is chosen again. */
                {
                    int at = from == R_FILE        ? L.file
                             : from == R_GLOD_SLOT ? glodSlot
                             : from == R_GLOD_MODE ? glodMode
                             : from == R_GLOD_LINE ? glodLine
                                                   : -1;
                    if (at >= 0) {
                        L.selectWhat = -1;
                        show_row(&L, at);
                    }
                }
            }
            L.error[0] = 0;
        }
        /* The second click of a double click does nothing on the page that the first one opened. The keys and the
           controller stay quick: a player who knows the way presses them faster than that. */
        if (clickPage >= 0 && (L.page != clickPage || L.deleteAsk != clickAsk || L.leaveAsk != clickLeave))
            quiet_start(&L);

        /* The page with this frame's changes, then the game's frame. The game's pointer stands at the mouse while
           the mouse is in use. The system's cursor shows only while the Esc menu is open (its windows show it). */
        build_page(&L);
        G64TitlePointer(mouseOn && !menu_is_open(), mouseX, mouseY);
        if (!menu_is_open())
            SDL_ShowCursor(SDL_DISABLE);
        g64_title_frame(window);
        menu_music_tick();
        menu_draw(window);
        SDL_GL_SwapWindow(window);
        SDL_Delay(10);
    }
}


/* The online game's pause menu, its chat lines over the picture and a script's line are drawn by the game itself,
   in the game's own style (netplay.c calls G64MenuView, G64ChatView and G64LineView before each picture). Nothing
   of them is drawn here. */
void g64_pause_draw(SDL_Window *window) {
    (void)window;
}
