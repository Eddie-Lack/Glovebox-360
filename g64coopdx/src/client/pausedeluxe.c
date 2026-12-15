#include "pausedeluxe.h"

#include <stddef.h>

/* Each row is a label and up to six values that A, left and right go round. None of them does anything. */
#define VALUES 6
typedef struct {
    const char *label;
    const char *values[VALUES];
} deluxe_row;

#define ROWS 10
typedef struct {
    const char *name, *badge;
    deluxe_row rows[ROWS];
} deluxe_menu;

static const deluxe_menu menus[] = {
    {"Pause Intelligence", "NEW",
     {{"Predictive unpause", {"ON", "OFF", "PREDICTED"}},
      {"Pause confidence", {"97%", "98%", "99%", "100%", "101%"}},
      {"Hyper-pause", {"OFF", "ON", "TURBO"}},
      {"Pause the pause", {"NO", "YES", "RECURSIVELY"}},
      {"Pause latency", {"0.000 S", "0.0000 S", "NEGATIVE"}},
      {"Resume strategy", {"HOLISTIC", "AGILE", "SYNERGISTIC", "VIBES"}},
      {"Pause depth", {"SHALLOW", "DEEP", "DEEPER", "PROFOUND"}},
      {"Explain this pause", {"BRIEFLY", "AT LENGTH", "IN A POEM"}}}},
    {"Glove Analytics", "BETA",
     {{"Finger telemetry", {"5 OF 5", "4 OF 5", "6 OF 5"}},
      {"Thumb sentiment", {"POSITIVE", "NEUTRAL", "THUMBS UP"}},
      {"Grip forecast", {"SUNNY", "FIRM", "SLIPPERY"}},
      {"Wave frequency", {"1 HZ", "2 HZ", "HELLO"}},
      {"Glove dashboard", {"OPEN", "OPENER", "OPENEST"}},
      {"Export to spreadsheet", {"NO", "STILL NO"}},
      {"Palm reading", {"LONG LIFE", "GARIBS AHEAD", "UNCLEAR"}}}},
    {"Experience Optimizer", "",
     {{"Fun level", {"MAXIMUM", "MAXIMUM+", "ULTRA"}},
      {"Optimize the optimizer", {"ON", "OFF", "OPTIMIZING"}},
      {"Engagement synergy", {"LOW", "MEDIUM", "HIGH", "SYNERGIZED"}},
      {"Delight injection", {"0 MG", "50 MG", "100 MG"}},
      {"Joy buffering", {"ENABLED", "BUFFERING..."}},
      {"Paradigm", {"SHIFTED", "UNSHIFTED", "SIDEWAYS"}},
      {"Leverage", {"MAXIMIZED", "LEVERAGED"}},
      {"Experience version", {"2.0", "3.0", "4.0 PRO", "INFINITY"}}}},
    {"Vibe Engine", "HOT",
     {{"Vibe", {"IMMACULATE", "CHILL", "CHAOTIC"}},
      {"Vibe check", {"PASSED", "PASSED AGAIN"}},
      {"Aura", {"GOLD", "TEAL", "INVISIBLE"}},
      {"Mood lighting", {"WARM", "COOL", "LAVA"}},
      {"Ambient sparkle", {"ON", "MORE", "BLINDING"}},
      {"Emoji density", {"1 PER ROW", "10 PER ROW", "YES"}},
      {"Cozy mode", {"OFF", "BLANKET", "CAMPFIRE"}}}},
    {"Garib Ledger", "",
     {{"Garib wallet", {"SYNCED", "SYNCING", "OVERFLOWING"}},
      {"Mint a garib", {"NOT NOW", "LATER", "NEVER"}},
      {"Garib yield", {"7%", "70%", "700%"}},
      {"Proof of glove", {"VERIFIED", "PENDING"}},
      {"Smart garib", {"OFF", "CLEVER", "GENIUS"}},
      {"Decentralize garibs", {"NO", "PARTLY", "TOTALLY"}}}},
    {"Menu Menu", "",
     {{"Menus in this menu", {"1", "2", "TOO MANY"}},
      {"Submenu depth", {"1", "2", "3", "BOTTOMLESS"}},
      {"Menu about menus", {"ON", "OFF", "META"}},
      {"Sort options by", {"VIBE", "COLOR", "FLAVOR", "RANDOM"}},
      {"Option count", {"LOTS", "MORE", "ALL OF THEM"}},
      {"Hide this option", {"NO", "TRY IT"}},
      {"Show hidden options", {"NONE HIDDEN", "ALL SHOWN"}}}},
    {"Cloud Pause Sync", "PRO",
     {{"Upload my pauses", {"ON", "OFF", "ALREADY DONE"}},
      {"Cloud region", {"FLUFFY", "STORMY", "CIRRUS"}},
      {"Pause backups", {"3 COPIES", "300 COPIES"}},
      {"Sync interval", {"ALWAYS", "NEVER", "SOMETIMES"}},
      {"Offline mode", {"ONLINE", "OFFLINE", "BOTH"}},
      {"Bandwidth", {"PLENTY", "SOME", "A TRICKLE"}}}},
    {"Advanced Advanced", "",
     {{"Expert mode", {"OFF", "ON", "WIZARD"}},
      {"Untangle the splines", {"YES", "TWICE"}},
      {"Flux level", {"LOW", "MEDIUM", "FULL"}},
      {"Polygon politeness", {"POLITE", "VERY POLITE"}},
      {"Frame vibes per second", {"60", "120", "EVERY"}},
      {"Debug the debugger", {"OFF", "ON"}},
      {"Edit config.cfg.cfg", {"NO", "MAYBE"}},
      {"Restore defaults", {"RESTORED", "EXTRA RESTORED"}}}},
    {"Accessibility+", "",
     {{"Larger large text", {"LARGE", "LARGER", "HUGE"}},
      {"Contrast contrast", {"HIGH", "HIGHER"}},
      {"Read menu aloud", {"OFF", "WHISPER", "SHOUT"}},
      {"Slow motion menus", {"OFF", "ON", "GLACIAL"}},
      {"Color of colors", {"COLORFUL", "MORE COLORFUL"}}}},
    {"Achievements", "3",
     {{"Paused once", {"UNLOCKED"}},
      {"Paused twice", {"UNLOCKED"}},
      {"Opened this menu", {"UNLOCKED"}},
      {"Read every option", {"IN PROGRESS", "ALMOST"}},
      {"Changed nothing", {"UNLOCKED", "STILL UNLOCKED"}},
      {"Touched grass", {"LOCKED"}},
      {"Golden pause", {"0.1%", "0.01%"}}}},
    {"Terms and Conditions", "",
     {{"I agree", {"YES", "OF COURSE"}},
      {"I really agree", {"YES", "ABSOLUTELY"}},
      {"I read the terms", {"NO", "SURE"}},
      {"Share my vibes", {"WITH FRIENDS", "WITH GARIBS"}},
      {"Cookie policy", {"CHOCOLATE", "OATMEAL"}},
      {"Version of terms", {"7.3.1", "7.3.2"}}}},
    {"System Diagnostics", "",
     {{"Everything", {"FINE", "VERY FINE"}},
      {"Reactor temperature", {"NOMINAL", "TOASTY"}},
      {"Garib integrity", {"100%", "99.9%"}},
      {"Ball pressure", {"BOUNCY", "BOUNCIER"}},
      {"Glove firmware", {"UP TO DATE", "UPDATING..."}},
      {"Run diagnostics", {"DONE", "DONE AGAIN"}},
      {"Hidden errors", {"0", "ALSO 0"}}}},
};

#define MENUS ((int)(sizeof menus / sizeof menus[0]))
static unsigned char at[MENUS][ROWS];

static int rows_of(int m) {
    int n = 0;
    while (n < ROWS && menus[m].rows[n].label != NULL)
        n++;
    return n;
}

static int values_of(int m, int r) {
    int n = 0;
    while (n < VALUES && menus[m].rows[r].values[n] != NULL)
        n++;
    return n;
}

const char *g64_deluxe_hub_title(void) { return "Synergy Center"; }
int g64_deluxe_menus(void) { return MENUS; }
const char *g64_deluxe_menu(int m) { return m >= 0 && m < MENUS ? menus[m].name : ""; }
const char *g64_deluxe_badge(int m) { return m >= 0 && m < MENUS ? menus[m].badge : ""; }
int g64_deluxe_rows(int m) { return m >= 0 && m < MENUS ? rows_of(m) : 0; }

const char *g64_deluxe_label(int m, int r) {
    return m >= 0 && m < MENUS && r >= 0 && r < rows_of(m) ? menus[m].rows[r].label : "";
}

const char *g64_deluxe_value(int m, int r) {
    if (m < 0 || m >= MENUS || r < 0 || r >= rows_of(m))
        return "";
    return menus[m].rows[r].values[at[m][r] % values_of(m, r)];
}

void g64_deluxe_change(int m, int r, int change) {
    int n;
    if (m < 0 || m >= MENUS || r < 0 || r >= rows_of(m))
        return;
    n = values_of(m, r);
    at[m][r] = (unsigned char)((at[m][r] + (change < 0 ? n - 1 : 1)) % n);
}

const char *g64_deluxe_ticker(unsigned step) {
    static const char *const lines[] = {
        "Now with 40% more menu",
        "Your pause is important to us",
        "Synergizing your synergy...",
        "Tip: every option does nothing",
        "Pause responsibly",
        "Powered by premium vibes",
        "Recalibrating the garibs...",
        "This menu has a menu",
    };
    return lines[step % (sizeof lines / sizeof lines[0])];
}
