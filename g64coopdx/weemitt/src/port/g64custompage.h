/* g64coopdx: the start screen's CUSTOM page (docs/guide/Custom.md in the repository around this copy of weemitt).
   g64launcher.cpp includes this file once, before build_once. It needs the launcher's rows, packs and pages.

   HOSTING opens HOST GAME's CUSTOM while the session waits. It has no START there, and its changes go to the
   session at once.

   SINGLEPLAYER's CUSTOM plays a save file's level, or Non-stop, with the options. HOST GAME's CUSTOM sets the
   options that the host's next game takes. Where a Non-stop pack has an option of the same name, as for the balls, the
   page shows the pack's alone, and the custom option plays at its default. The options are kept in custom.txt in the program's folder for settings,
   one key=value line each (the keys of g64customdef.h), with advanced= and nonstop=. */
#ifndef G64CUSTOMPAGE_H
#define G64CUSTOMPAGE_H

#include "../game/g64customdef.h"

static short customValue[G64C_COUNT];
static int customLoaded, customAdvanced;
/* The advanced options that the page shows with ADVANCED OFF: those not at their defaults when the page opened or
   ADVANCED was switched. An option that reaches its default keeps its row until then. */
static unsigned char customShown[G64C_COUNT];
/* SINGLEPLAYER's Non-stop pack (its folder), or empty for none. HOST GAME's is the chosen pack. */
static char customNonstop[1024];

static void custom_path(char *out, size_t size) {
    char *pref = SDL_GetPrefPath(PORT_PREF_ORG, PORT_PREF_APP);
    snprintf(out, size, "%scustom.txt", pref ? pref : "");
    if (pref)
        SDL_free(pref);
}

/* Reads custom.txt once. A missing file, an unknown key or a value out of range gives the defaults' values. */
static void custom_load(void) {
    char path[1100], line[1200];
    FILE *f;
    if (customLoaded)
        return;
    customLoaded = 1;
    g64_custom_defaults(customValue);
    custom_path(path, sizeof path);
    f = u8_fopen(path, "r");
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        int i;
        line[strcspn(line, "\r\n")] = 0;
        if (!eq)
            continue;
        *eq++ = 0;
        if (!strcmp(line, "advanced"))
            customAdvanced = atoi(eq) != 0;
        else if (!strcmp(line, "nonstop"))
            snprintf(customNonstop, sizeof customNonstop, "%s", eq);
        for (i = 0; i < G64C_COUNT; i++)
            if (i != G64C_CHRISTMAS && !strcmp(line, g64CustomDefs[i].key))
                customValue[i] = (short)g64_custom_clamp(i, atoi(eq));
    }
    fclose(f);
}

/* The Non-stop packs: the packs of the group NON-STOP. */
static int custom_is_nonstop(int m) {
    return m >= 0 && m < packCount && !strcmp(packList[m].group, "NON-STOP") && packList[m].start >= 0;
}

static int custom_nonstop_any(void) {
    int m;
    for (m = 0; m < packCount; m++)
        if (custom_is_nonstop(m))
            return 1;
    return 0;
}

/* HOST GAME's Non-stop pack, or -1. */
static int custom_host_nonstop(void) {
    return custom_is_nonstop(packChoice) ? packChoice : -1;
}

/* The page's Non-stop pack now, or -1. */
static int custom_nonstop_now(void) {
    if (customFrom == PAGE_HOST)
        return custom_host_nonstop();
    {
        int m = customNonstop[0] ? pack_by_dir(customNonstop) : -1;
        return custom_is_nonstop(m) ? m : -1;
    }
}

/* 1 when Non-stop pack ns (-1: none) has an option of its own for custom option i. The pack's row is then the only one
   on the page, and the custom option plays at its default. CHRISTMAS is never on the page: SETTINGS has its toggle,
   and the start adds it (netplay_set_christmas). */
static int custom_pack_has(int ns, int i) {
    int k;
    if (i == G64C_CHRISTMAS)
        return 1;
    for (k = 0; ns >= 0 && k < G64_PACK_OPTIONS; k++)
        if (packList[ns].opts[k].set && !strcmp(packList[ns].opts[k].label, g64CustomDefs[i].label))
            return 1;
    return 0;
}

/* The options that a game with Non-stop pack ns (-1: none) plays with. */
static void custom_played(int ns, short out[G64C_COUNT]) {
    int i;
    custom_load();
    for (i = 0; i < G64C_COUNT; i++)
        out[i] = custom_pack_has(ns, i) ? g64CustomDefs[i].def : customValue[i];
}

/* 1 when Non-stop pack ns (-1: none) has an option that isn't at its default. */
static int custom_pack_changed(int ns) {
    int k;
    for (k = 0; ns >= 0 && k < G64_PACK_OPTIONS; k++)
        if (packList[ns].opts[k].set && packList[ns].optValue[k] != packList[ns].opts[k].def)
            return 1;
    return 0;
}

/* HOST GAME's CUSTOM bar: DEFAULT, or CHANGED when the page's DEFAULTS has something to do. */
static const char *custom_host_label(void) {
    short v[G64C_COUNT];
    int ns = custom_host_nonstop();
    custom_played(ns, v);
    return g64_custom_all_default(v) && !custom_pack_changed(ns) ? "DEFAULT" : "CHANGED";
}

/* Once a frame while the session waits: the host's next game takes the options. A change of the pack may change them
   too. */
static void custom_to_session(void) {
    short v[G64C_COUNT];
    custom_played(custom_host_nonstop(), v);
    netplay_lobby_custom(v);
}

/* The page's options from the session that waits: a game may have changed them. An option that the pack has keeps the
   host's own value. */
static void custom_from_session(void) {
    short v[G64C_COUNT];
    int i, ns = custom_host_nonstop();
    custom_load();
    if (!netplay_lobby_custom_values(v))
        return;
    for (i = 0; i < G64C_COUNT; i++)
        if (!custom_pack_has(ns, i))
            customValue[i] = v[i];
}

static void custom_save(void) {
    char path[1100];
    FILE *f;
    int i;
    custom_path(path, sizeof path);
    f = u8_fopen(path, "w");
    if (!f)
        return;
    for (i = 0; i < G64C_COUNT; i++)
        if (i != G64C_CHRISTMAS)
            fprintf(f, "%s=%d\n", g64CustomDefs[i].key, customValue[i]);
    fprintf(f, "advanced=%d\nnonstop=%s\n", customAdvanced, customNonstop);
    fclose(f);
}

/* Arms the options for the next start (netplay_set_custom), with Non-stop pack ns or -1. */
static void custom_arm(int ns) {
    short v[G64C_COUNT];
    custom_played(ns, v);
    netplay_set_custom(v);
}

static void custom_log(int i) {
    char text[32];
    if (!getenv("G64_LAUNCHER_LOG"))
        return;
    g64_custom_text(i, customValue[i], text, sizeof text);
    printf("start screen custom: %s %s\n", g64CustomDefs[i].label, text);
    fflush(stdout);
}

/* NON-STOP's next value: off, then each Non-stop pack in the order of the folders' names, and round again. On HOST
   GAME, off gives back the pack that was the choice before. */
static void custom_nonstop_step(launcher *L, int change, const unsigned char *rom, unsigned long romSize) {
    int list[PACKS_MAX + 1], n = 0, at = 0, m, k, now = custom_nonstop_now();
    list[n++] = -1;
    for (m = 0; m < packCount; m++)
        if (custom_is_nonstop(m)) {
            for (k = n++; k > 1 && strcmp(packList[list[k - 1]].real, packList[m].real) > 0; k--)
                list[k] = list[k - 1];
            list[k] = m;
        }
    for (k = 1; k < n; k++)
        if (list[k] == now)
            at = k;
    at = (at + (change < 0 ? n - 1 : 1)) % n;
    m = list[at];
    if (customFrom == PAGE_HOST) {
        if (now < 0) {
            snprintf(nonstopBefore, sizeof nonstopBefore, "%s", packChoice >= 0 ? packList[packChoice].dir : "");
            nonstopBeforeLevel = netplay_host_level();
            nonstopBeforeBalls = netplay_host_any_ball();
        } else if (m < 0) {
            m = pack_by_dir(nonstopBefore);
        }
        choose_pack(L, m, rom, romSize);
    } else {
        snprintf(customNonstop, sizeof customNonstop, "%s", m >= 0 ? packList[m].dir : "");
        custom_save();
    }
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen custom: NON-STOP %s\n", custom_is_nonstop(m) ? packList[m].variant : "OFF");
        fflush(stdout);
    }
}

/* Option i one step left or right. A slider stops at its ends; a list of names goes round. */
static void custom_step(int i, int change) {
    const g64_custom_def *d = &g64CustomDefs[i];
    int v = customValue[i] + (change > 0 ? d->step : -d->step);
    if (d->names)
        v = v > d->max ? d->min : v < d->min ? d->max : v;
    customValue[i] = (short)g64_custom_clamp(i, v);
    custom_save();
    custom_log(i);
}

/* A slider's value at a click on its track, in thousandths from its left end. */
static void custom_fill(int i, int permille) {
    const g64_custom_def *d = &g64CustomDefs[i];
    int steps = (d->max - d->min) / d->step;
    customValue[i] = (short)g64_custom_clamp(i, d->min + (permille * steps + 500) / 1000 * d->step);
    custom_save();
    custom_log(i);
}

/* Every option that the page shows goes back to its default, the Non-stop pack's own too. */
static void custom_defaults(void) {
    int ns = custom_nonstop_now(), k;
    g64_custom_defaults(customValue);
    custom_save();
    if (custom_pack_changed(ns)) {
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (packList[ns].opts[k].set)
                packList[ns].optValue[k] = packList[ns].opts[k].def;
        save_mod_options();
    }
    if (getenv("G64_LAUNCHER_LOG")) {
        printf("start screen custom: DEFAULTS\n");
        fflush(stdout);
    }
}

static void custom_option_row(int i) {
    const g64_custom_def *d = &g64CustomDefs[i];
    char text[32];
    g64_custom_text(i, customValue[i], text, sizeof text);
    if (add_row(R_CUSTOM_OPT, d->label, text, G64_TITLE_ARROWS, i) && !d->names)
        G64TitleRowFill((customValue[i] - d->min) * 1000 / (d->max - d->min));
}

/* Decides which advanced options the page shows with ADVANCED OFF: no changed option plays unseen. */
static void custom_show_changed(void) {
    int i;
    for (i = 0; i < G64C_COUNT; i++)
        customShown[i] = customValue[i] != g64CustomDefs[i].def;
}

/* The page's rows: PLAY or START, DEFAULTS, NON-STOP and its options, BALLS on HOST GAME, the basic options,
   ADVANCED, then the advanced options. */
static void custom_rows(launcher *L) {
    int i, ns;
    short played[G64C_COUNT];
    custom_load();
    if (builtPage != PAGE_CUSTOM)
        custom_show_changed();
    G64TitlePage("CUSTOM");
    /* While the session waits, HOSTING's START NOW starts the game. */
    if (customFrom == PAGE_HOST) {
        if (!L->connecting)
            add_row(R_HOST, "START", "", packLocal ? G64_TITLE_OFF : 0);
    } else
        add_row(R_CUSTOM_PLAY, "PLAY", "", 0);
    ns = custom_nonstop_now();
    custom_played(ns, played);
    add_row(R_CUSTOM_DEFAULTS, "DEFAULTS", "",
            g64_custom_all_default(played) && !custom_pack_changed(ns) ? G64_TITLE_OFF : 0);
    if (custom_nonstop_any())
        add_row(R_CUSTOM_NONSTOP, "NON-STOP", ns >= 0 ? packList[ns].variant : "OFF", G64_TITLE_ARROWS);
    if (ns >= 0) {
        /* The pack's own options, as on its page in MODS (R_MOD_OPTION reads the pack from modDir). */
        int k;
        snprintf(L->modDir, sizeof L->modDir, "%s", packList[ns].dir);
        for (k = 0; k < G64_PACK_OPTIONS; k++)
            if (packList[ns].opts[k].set)
                add_row(R_MOD_OPTION, packList[ns].opts[k].label, option_text(&packList[ns], k), G64_TITLE_ARROWS,
                        k);
    }
    if (customFrom == PAGE_HOST)
        add_row(R_ANY_BALL, "BALLS", netplay_host_any_ball() ? "SHARED" : "OWN", G64_TITLE_ARROWS);
    for (i = 0; i < G64C_COUNT; i++)
        if (!g64CustomDefs[i].advanced && !custom_pack_has(ns, i))
            custom_option_row(i);
    add_row(R_CUSTOM_ADVANCED, "ADVANCED", customAdvanced ? "ON" : "OFF", G64_TITLE_ARROWS);
    for (i = 0; i < G64C_COUNT; i++)
        if (g64CustomDefs[i].advanced && (customAdvanced || customShown[i]) && !custom_pack_has(ns, i))
            custom_option_row(i);
}

#endif
