/* The in-game menu: a menu bar with category windows, drawn with Dear ImGui over the game's frame. */
#include <cstdarg>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_sdl2.h"
extern "C" {
#include "frame.h"
#include "../gfx/gfx.h"
}
#include "log.h"
#include "menu.h"
#include "record.h"
#include "settings.h"
#include "g64version.h"
#ifdef PORT_STUDIO
#include "studio.h"
#ifdef PORT_STUDIO
extern "C" {
#include "../../../src/client/netplay.h"
#include "../game/g64customdef.h"
#include "../../../src/client/osk.h"
#include "../../../src/client/pausemenu.h"
}
#include "g64launcher.h"
#include "../../../src/archipelago/apclient.h"
#include "../game/g64models.h"
#include "../game/g64title.h"
#include "../game/g64practice.h"
/* The pause menu's styles other than the game's own (g64pausestyles.cpp). */
bool g64_pause_styles_draw();
bool g64_pause_styles_wanted();
#ifdef PORT_STUDIO
extern "C" int G64ApOn(void); /* weemitt/src/game/g64ap.h: 1 during an Archipelago run */
#endif
#endif
#endif

namespace {

bool menuOpen;
bool settingsDirty;
SDL_Window *gameWindow;
Settings *cfg;
char cfgPath[512];

struct Windows {
    bool graphics, audio, controls, enhancements, cheats, developer, log;
    /* g64coopdx: the online game's player list and chat, and the player's own choices. */
    bool players, chat, player, onlineCheats, modOptions, customOptions;
    /* g64coopdx: practice's Inspect window (milestone 10). */
    bool inspect;
    bool saveFile;
} win;

bool no_windows() {
    static const Windows none = {};
    return memcmp(&win, &none, sizeof win) == 0;
}

/* A line at the top of the window for a few seconds (menu_notice), and when it goes. */
char noticeText[200];
Uint32 noticeUntil;

/* The Controls window's top line after a binding took a key from another input, and when it goes. */
char movedText[160];
Uint32 movedUntil;

/* Rebinding: which input and key slot wait for a key press (-1: none). */
int rebindInput = -1;
int rebindSlot;
bool rebindPad;  /* the wait is for a controller button, not a key */
bool rebindDrawn; /* the button that waits was drawn in this frame */

/* Developer, frame step keys: which of them waits for a key press (0: none, 1: pause, 2: step). */
int rebindDev;

/* g64coopdx: the window's close button asks before it ends the program (menu_ask_quit): 1 the question opens in the
   next frame, 2 it shows. quitBar: the menu opened for it alone, and closes with it. */
static int quitAsked;
#ifdef PORT_STUDIO
static bool quitBar;
/* The same question for a level that this player would go to: the level they are in has edits that no save has, and they
   end when it does. -2 when it asks about the program. */
static int quitLevel = -2, quitTarget;
#endif

/* Hidden test option: WEEMITT_MENU_TEST=N opens the menu with every window after N frames, saves the next frame to
   weemitt-menu.ppm (or the file named by WEEMITT_MENU_SHOT) and quits. */
long testFrames = -1;
long frameCount;

void show_notice(const char *text) {
    snprintf(noticeText, sizeof(noticeText), "%s", text);
    noticeUntil = SDL_GetTicks() + 6000;
}

void save_settings() {
    if (settingsDirty) {
        settingsDirty = false;
        if (settings_save(cfg, cfgPath) != 0) {
            static bool told;

            plog_printf("weemitt: cannot write the settings to %s", cfgPath);
            if (!told) {
                told = true;
                show_notice("The settings could not be saved.");
            }
        }
    }
}

/* g64coopdx: the chat key's line (quickChat), whether it has had the keyboard yet, and a typed letter of the chat
   key that must not go into it. */
bool quickChat, quickFocused, skipText;
/* g64coopdx: Leave was clicked once in the Online game menu: it asks once more. Back to the lobby and Back to the
   hub ask the same way. */
bool leaveAsked, lobbyAsked, hubAsked;
/* g64coopdx: Bots was clicked once in the Debug menu while a game runs: the same question as Leave's. */
bool botsAsked;
/* g64coopdx: the Players window's Remove was clicked once for this player (-1: none). */
int kickAsked = -1;
/* g64coopdx: the menu offers Leave while solo runs, and the player chose it (menu_take_leave). */
bool soloOffer, soloLeave;
/* g64coopdx: the studio's parts drawn in this frame, for a test's log: the bar, (unused), Start a level, States,
   Points and search, Input. */
bool studioShown[6];
/* g64coopdx: the Chat window was on show in the last frame of the open menu. */
bool chatWasOpen;

/* The keys that were down when a line of text let go of the keyboard, up to HELD_KEYS of them: the Enter that sent
   a chat line, the Escape that closed it. Each gives the game nothing until it is let go (menu_takes_keys): Enter is
   Start by default, and would open the pause menu. */
#define HELD_KEYS 16
static int heldKeys[HELD_KEYS];
static int heldCount;

static void hold_back_keys() {
    int n = 0;
    const Uint8 *k = SDL_GetKeyboardState(&n);
    heldCount = 0;
    for (int sc = 0; sc < n && heldCount < HELD_KEYS; sc++) {
        if (k[sc]) {
            heldKeys[heldCount++] = sc;
        }
    }
}

/* True while one of those keys is still down. A key that was let go is forgotten. */
static bool keys_held_back() {
    int n = 0, kept = 0;
    const Uint8 *k = SDL_GetKeyboardState(&n);
    for (int i = 0; i < heldCount; i++) {
        if (heldKeys[i] < n && k[heldKeys[i]]) {
            heldKeys[kept++] = heldKeys[i];
        }
    }
    heldCount = kept;
    return kept > 0;
}

/* g64coopdx: the bar, its windows and the texts in ImGui's font grow with the window: whole and half steps of the
   window's height over 720 lines, and never smaller than at 720. A narrow window counts by its width. sc turns a
   width or a place for 720 lines into pixels. The font is made anew for each step, so its letters stay sharp. */
static float uiScale = 1.0f;
static ImGuiStyle baseStyle; /* the style at 720 lines */
static float sc(float v) { return v * uiScale; }
static ImVec2 sc(float x, float y) { return ImVec2(x * uiScale, y * uiScale); }

/* g64coopdx: a window or a list that scrolls shows a small arrow at its top right while more lies above, and one at
   its bottom right while more lies below. Call it in the window, the child, the combo's list or the list box, before
   its End. */
static void scroll_arrow(ImDrawList *dl, float x, float tip, float dir) {
    float w = ImGui::GetFontSize() * 0.45f, h = ImGui::GetFontSize() * 0.4f;
    ImVec2 a(x, tip), b(x - w, tip - dir * h), c(x + w, tip - dir * h);
    dl->AddTriangleFilled(ImVec2(a.x, a.y + dir * sc(1.5f)), ImVec2(b.x - sc(1.5f), b.y - dir * sc(1.0f)),
                          ImVec2(c.x + sc(1.5f), c.y - dir * sc(1.0f)), IM_COL32(0, 0, 0, 200));
    dl->AddTriangleFilled(a, b, c, IM_COL32(255, 255, 96, 255));
}

static void scroll_marks() {
    float at = ImGui::GetScrollY(), max = ImGui::GetScrollMaxY();
    if (max < 1.0f) {
        return;
    }
    ImGuiWindow *w = ImGui::GetCurrentWindow();
    ImRect r = w->InnerRect;
    float x = r.Max.x - ImGui::GetFontSize() * 0.7f;
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(w->Rect().Min, w->Rect().Max, false);
    if (at > 0.5f) {
        scroll_arrow(dl, x, r.Min.y + sc(3.0f), -1.0f);
    }
    if (at < max - 0.5f) {
        scroll_arrow(dl, x, r.Max.y - sc(3.0f), 1.0f);
    }
    dl->PopClipRect();
}

/* g64coopdx: a window that sizes itself to its contents stays no taller than the picture below the menu's bar. Its
   contents then scroll, and scroll_marks shows the arrows. */
static void fit_next_window() {
    float room = ImGui::GetIO().DisplaySize.y - ImGui::GetFrameHeight() - sc(4.0f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, room > sc(120.0f) ? room : sc(120.0f)));
}

/* g64coopdx: the menu's windows came from a controller's menu: the pause menu's Settings or the start screen's bars
   (menu_open_window). A menu that closes forgets it. */
static bool padOpened;
/* g64coopdx: one of those rows opened a window. The window closes with the menu, and the menu with the window. */
static bool rowWindow;

#ifdef PORT_STUDIO
/* g64coopdx: the pause menu's Menu opened the Esc menu (menu_open_pad). The bar's first menu takes the controller's
   focus on the next frame. padHeld holds the controller's buttons that were down when it opened: each counts only
   after it is let go. padFed holds the buttons that ImGui was last told are down. */
static int padBar;
static bool padBarFirst;
static int padHeld, padFed;
static int nav_held();
/* The keys that went down since the last frame: a short tap counts also when a frame takes longer than it. */
static Uint8 keysTapped[SDL_NUM_SCANCODES];
/* The Player window's name, and whether the window holds the present one. nameFocus: its field waits for the
   keyboard, until the key that opened the window is let go. */
static char playerName[17]; /* G64_NAME_MAX (session.h) and its end */
static bool nameShown, nameFocus;
/* The on-screen keyboard on a text field of the menu's windows (pad_text): the field's id (0 while it is closed), its
   buffer, whether the field was drawn in the last frame, and the controller's A that a field takes to open it. */
static g64_osk gameOsk;
static ImGuiID oskField;
static char *oskBuf;
static size_t oskSize;
static bool oskSeen;
/* The controller's A was pressed in the menu in this frame. */
static bool padANew;
/* A controller opened the Player window: the keyboard opens on its field at once. */
static bool oskAsked;
/* Frames in which the menu lights the controller's choice with no press of a direction: a window has just opened. */
static int padLight;
/* The bar's menu that was open last: a pick closes it, and the controller's choice goes back to it (bar_menu). */
static const char *padBarMenu;
/* The item that had the focus, and the one that was active, when the controller's A was pressed. */
static ImGuiID padANav, padAActive;
static int oskHeld;
static bool pad_text(char *buf, size_t size, const char *chars);
#endif

void set_open(bool open) {
#ifdef PORT_STUDIO
    /* The A that picked in a menu which the controller or the keys move is still down as the menu closes. */
    if (!open && menuOpen && padOpened && padFed != 0) {
        port_hold_buttons();
    }
#endif
    if (!open) {
        padOpened = false;
    }
    /* A test: G64_TEST_MENU_LOG=1 says in the log when the menu opens and closes (tests/rom/startscreen.py). */
    if (open != menuOpen && getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the menu is %s", open ? "open" : "closed");
    }
    if (!open && menuOpen) {
        /* A menu that closes while a text line has the keyboard: the keys that are down stay away from the game. */
        if (menu_takes_keys()) {
            hold_back_keys();
        }
        /* The closed menu gets no key events: the keys that are down now would stay down for it, and a line that
           opens later would take the Enter that is long let go as held. Every key counts as let go. */
        if (ImGui::GetCurrentContext() != NULL) {
            ImGui::GetIO().ClearEventsQueue();
            ImGui::GetIO().ClearInputKeys();
            /* ImGui keeps its lists and questions open while nothing draws them. The bar opens again without. */
            if (GImGui->OpenPopupStack.Size > 0) {
                ImGui::ClosePopupToLevel(0, false);
            }
        }
        if (rowWindow) {
            win.graphics = win.audio = win.controls = win.player = win.onlineCheats = win.saveFile = false;
        }
#ifdef PORT_STUDIO
        /* A name typed in the Player window counts, also when its field still has the keyboard. */
        if (nameShown && netplay_active() && strcmp(playerName, netplay_name()) != 0) {
            g64_set_player_name(playerName);
        }
#endif
    }
    menuOpen = open;
#ifdef PORT_STUDIO
    if (!open) {
        /* ImGui forgot the keys above: the controller's buttons that are down count as new when it opens again. */
        padFed = 0;
        padBar = 0;
        oskField = 0;
        nameShown = nameFocus = oskAsked = false;
        padLight = 0;
        padBarMenu = NULL;
    }
#endif
    if (!open) {
        quickChat = false;
        chatWasOpen = false;
        leaveAsked = false;
        lobbyAsked = false;
        hubAsked = false;
        botsAsked = false;
        kickAsked = -1;
        rowWindow = false;
        quitAsked = 0;
    }
    rebindDev = 0;
    rebindInput = -1;
    rebindPad = false;
    if (!open) {
        save_settings();
    }
}

/* The Controls window waits no more for a key or a button. */
static void end_rebind() {
    if (rebindInput >= 0 && !rebindPad && getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the wait for a key ended");
    }
    rebindInput = -1;
    rebindPad = false;
}

/* Says which input lost the binding to the new one, at the Controls window's top. */
void note_moved(const char *name, int from, int to) {
    if (from != to) {
        snprintf(movedText, sizeof(movedText), "%s was moved from %s to %s.", name, settings_input_name(from),
                 settings_input_name(to));
        movedUntil = SDL_GetTicks() + 6000;
    }
}

void bind_key(int input, int slot, int scancode) {
    int i, s;

    /* A key does one thing: take it away from any other input. */
    for (i = 0; i < IN_COUNT; i++) {
        for (s = 0; s < KEY_SLOTS; s++) {
            if (cfg->keys[i][s] == scancode && !(i == input && s == slot)) {
                cfg->keys[i][s] = 0;
                note_moved(SDL_GetScancodeName((SDL_Scancode)scancode), i, input);
            }
        }
    }
    cfg->keys[input][slot] = scancode;
    settingsDirty = true;
}

/* ---- Where the windows open. A window opens at its preferred place, or at the first free place that holds it,
   with no other window over it. Every window is kept inside the game window, also when that gets smaller. */

struct Placed {
    const char *name;
    ImVec2 pos, size;
    long frame;   /* the last frame it was drawn */
    int pending;  /* frames to wait before it is placed: its size is known after its first frame */
    bool done;    /* placed once: later it keeps the place it was given or dragged to, inside the game window */
};
Placed placed[24];
int placedCount;

Placed *placed_entry(const char *name) {
    for (int i = 0; i < placedCount; i++) {
        if (!strcmp(placed[i].name, name)) {
            return &placed[i];
        }
    }
    if (placedCount == (int)(sizeof(placed) / sizeof(placed[0]))) {
        return NULL;
    }
    placed[placedCount].name = name;
    placed[placedCount].frame = -10;
    return &placed[placedCount++];
}

/* The top of the free area: below the menu bar when it shows. */
float free_top() {
    return menuOpen ? ImGui::GetFrameHeight() + sc(4.0f) : sc(4.0f);
}

bool overlaps_other(const Placed *self, ImVec2 pos, ImVec2 size) {
    for (int i = 0; i < placedCount; i++) {
        const Placed &o = placed[i];

        if (&o == self || o.frame < frameCount - 1) {
            continue;
        }
        if (pos.x < o.pos.x + o.size.x && o.pos.x < pos.x + size.x && pos.y < o.pos.y + o.size.y
            && o.pos.y < pos.y + size.y) {
            return true;
        }
    }
    return false;
}

/* 1 when a window at the place would cover another window's title bar. */
bool covers_title(const Placed *self, ImVec2 pos, ImVec2 size) {
    float bar = ImGui::GetFrameHeight();

    for (int i = 0; i < placedCount; i++) {
        const Placed &o = placed[i];

        if (&o != self && o.frame >= frameCount - 1 && pos.x < o.pos.x + o.size.x && o.pos.x < pos.x + size.x
            && pos.y < o.pos.y + bar && o.pos.y < pos.y + size.y) {
            return true;
        }
    }
    return false;
}

/* Marks a fixed window (the studio bar) as taken space. */
void reserve_space(const char *name, ImVec2 pos, ImVec2 size) {
    Placed *e = placed_entry(name);

    if (e != NULL) {
        e->pos = pos;
        e->size = size;
        e->frame = frameCount;
    }
}

/* Call it after a successful Begin. */
void place_window(const char *name, ImVec2 preferred) {
    Placed *e = placed_entry(name);
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    ImVec2 size = ImGui::GetWindowSize();
    ImVec2 pos = ImGui::GetWindowPos();
    ImVec2 want = pos;
    float top = free_top();

    if (e == NULL) {
        return;
    }
    if (!e->done && e->pending == 0) {
        e->pending = 2;
    }
    if (e->pending > 0 && --e->pending == 0) {
        e->done = true;
        ImVec2 at = ImVec2(preferred.x, preferred.y < top ? top : preferred.y);
        bool found = at.x + size.x <= ds.x && at.y + size.y <= ds.y && !overlaps_other(e, at, size);

        for (float y = top; !found && y + size.y <= ds.y; y += sc(10.0f)) {
            for (float x = sc(4.0f); x + size.x <= ds.x; x += sc(10.0f)) {
                if (!overlaps_other(e, ImVec2(x, y), size)) {
                    at = ImVec2(x, y);
                    found = true;
                    break;
                }
            }
        }
        /* With no free place, the window goes lower until no title bar is under it. */
        for (int step = 1; !found && step <= placedCount; step++) {
            if (!covers_title(e, at, size)) {
                break;
            }
            at.y += ImGui::GetFrameHeight();
        }
        want = at;
    }
    /* Inside the game window: the right and bottom edges first, then the top left wins. */
    if (want.x + size.x > ds.x) want.x = ds.x - size.x;
    if (want.y + size.y > ds.y) want.y = ds.y - size.y;
    if (want.x < 0.0f) want.x = 0.0f;
    if (want.y < top) want.y = top;
    if (want.x != pos.x || want.y != pos.y) {
        ImGui::SetWindowPos(want);
        pos = want;
    }
    e->pos = pos;
    e->size = size;
    e->frame = frameCount;
}

#ifdef PORT_STUDIO
/* g64coopdx: at the window's right edge: the middle of the picture, where a tip shows, stays free. */
static void place_at_right(const char *name) {
    place_window(name, ImVec2(ImGui::GetIO().DisplaySize.x - ImGui::GetWindowSize().x - sc(10.0f), sc(30.0f)));
}
#endif

/* A button that asks first. It returns true when the question's "Yes" was pressed. */
bool confirm_button(const char *label, const char *question, const char *yes) {
    char id[160];
    bool done = false;
    int shown = (int)(strstr(label, "##") ? strstr(label, "##") - label : (long)strlen(label));

    snprintf(id, sizeof(id), "%.*s?##confirm_%s", shown, label, label);
    if (ImGui::Button(label)) {
        ImGui::OpenPopup(id);
    }
    if (ImGui::BeginPopupModal(id, NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(question);
        if (ImGui::Button(yes)) {
            done = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::EndPopup();
    }
    return done;
}

void placeholder(const char *label, const char *note = "Coming later") {
    ImGui::BeginDisabled();
    bool off = false;
    ImGui::Checkbox(label, &off);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", note);
    }
}

void placeholder_slider(const char *label, int value, int lo, int hi) {
    ImGui::BeginDisabled();
    ImGui::SliderInt(label, &value, lo, hi);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Coming later");
    }
}

/* The Graphics window's picture options. The renderer takes them from the settings each frame (platform.c). */
void image_options() {
    static const char *const filters[] = {"N64 (three-point)", "Bilinear", "Nearest"};
    static const char *const wides[] = {"Off (4:3 with bars)", "Stretch", "Extend view (Hor+)"};
    const int maxSamples = gfx_max_samples();
    int scale = cfg->renderScale;
    char text[40];

    if (ImGui::SliderInt("Resolution scale", &scale, RENDER_SCALE_MIN, RENDER_SCALE_MAX, "%d%%",
                         ImGuiSliderFlags_AlwaysClamp)) {
        cfg->renderScale = scale;
        settingsDirty = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##scale")) {
        cfg->renderScale = RENDER_SCALE_DEFAULT;
        settingsDirty = true;
    }

    snprintf(text, sizeof(text), cfg->msaa ? "%dx" : "Off", cfg->msaa);
    ImGui::SetNextItemWidth(sc(120.0f));
    if (ImGui::BeginCombo("Anti-aliasing (MSAA)", text)) {
        static const int levels[] = {0, 2, 4, 8};

        for (int i = 0; i < 4; i++) {
            bool usable = levels[i] == 0 || levels[i] <= maxSamples;

            snprintf(text, sizeof(text), levels[i] ? "%dx" : "Off", levels[i]);
            if (!usable) {
                ImGui::BeginDisabled();
            }
            if (ImGui::Selectable(text, cfg->msaa == levels[i])) {
                cfg->msaa = levels[i];
                settingsDirty = true;
            }
            if (!usable) {
                ImGui::EndDisabled();
            }
        }
        scroll_marks();
        ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(sc(200.0f));
    if (ImGui::Combo("Texture filtering", &cfg->texFilter, filters, 3)) {
        settingsDirty = true;
    }

    ImGui::SetNextItemWidth(sc(200.0f));
    if (ImGui::Combo("Widescreen", &cfg->widescreen, wides, 3)) {
        settingsDirty = true;
    }
    /* g64coopdx: the console picture (docs/console-faithful.md, G12). */
    if (menu_tools_hidden()) {
        bool console = cfg->consolePicture != 0;
        if (ImGui::Checkbox("Console picture", &console)) {
            cfg->consolePicture = console;
            settingsDirty = true;
        }
    }
}

static bool menu_online();

void graphics_window() {
    fit_next_window();
    if (!ImGui::Begin("Graphics", &win.graphics, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Graphics", sc(20, 40));
    ImGui::SeparatorText("Frame rate");
    if (menu_tools_hidden()) {
        /* g64coopdx: solo blends its frames only with solo_blend (docs/console-faithful.md, G8). An online game always
           blends them. */
        bool blend = cfg->soloBlend != 0;
        if (!menu_online() && ImGui::Checkbox("Blend frames", &blend)) {
            cfg->soloBlend = blend;
            settingsDirty = true;
        }
    } else {
        /* The order of PHYSICS_SMOOTH, PHYSICS_ORIGINAL and PHYSICS_FIXED. */
        static const char *const modes[] = {"Smooth (frame-rate independent)", "Original (interpolated)",
                                            "Original (no blending)"};
        int mode = cfg->physicsMode;

        ImGui::SetNextItemWidth(sc(260.0f));
        if (ImGui::Combo("Physics", &mode, modes, 3)) {
            cfg->physicsMode = mode;
            settingsDirty = true;
        }
    }
    bool vsync = cfg->vsync != 0;
    if (ImGui::Checkbox("VSync", &vsync)) {
        cfg->vsync = vsync;
        SDL_GL_SetSwapInterval(vsync ? 1 : 0);
        settingsDirty = true;
    }
    /* The slider runs from the lowest limit to one step past the highest, which stands for no limit. */
    int fps = cfg->maxFps > 0 ? cfg->maxFps : FPS_LIMIT_MAX + 1;
    ImGui::SetNextItemWidth(sc(200.0f));
    if (ImGui::SliderInt("Frame rate limit", &fps, FPS_LIMIT_MIN, FPS_LIMIT_MAX + 1,
                         fps > FPS_LIMIT_MAX ? "Unlimited" : "%d FPS", ImGuiSliderFlags_AlwaysClamp)) {
        cfg->maxFps = fps > FPS_LIMIT_MAX ? 0 : fps;
        settingsDirty = true;
    }
    ImGui::SeparatorText("Window");
    bool full = port_fullscreen() != 0;
    if (ImGui::Checkbox("Full screen", &full)) {
        port_set_fullscreen(full);
    }
    bool pauseMenu = cfg->pauseMenu != 0;
    if (ImGui::Checkbox("Pause while the menu is open", &pauseMenu)) {
        cfg->pauseMenu = pauseMenu;
        settingsDirty = true;
    }
    bool pauseFocus = cfg->pauseUnfocused != 0;
    if (ImGui::Checkbox("Pause when the window loses focus", &pauseFocus)) {
        cfg->pauseUnfocused = pauseFocus;
        settingsDirty = true;
    }
    ImGui::SeparatorText("Image");
    image_options();
    scroll_marks();
    ImGui::End();
}

void audio_window() {
    fit_next_window();
    if (!ImGui::Begin("Audio", &win.audio, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Audio", sc(20, 262));
    /* A test: G64_TEST_MENU_LOG=1 says what the window says about the sound, when it opens. */
    if (ImGui::IsWindowAppearing() && getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the Audio window says: %s", port_sound_problem()[0] ? port_sound_problem() : "-");
    }
    if (port_sound_problem()[0]) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + sc(380.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "%s", port_sound_problem());
        ImGui::PopTextWrapPos();
    }
    int volume = cfg->volume;
    if (ImGui::SliderInt("Master volume", &volume, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
        cfg->volume = volume;
        settingsDirty = true;
    }
    int music = cfg->musicVolume;
    if (ImGui::SliderInt("Music volume", &music, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
        cfg->musicVolume = music;
        settingsDirty = true;
    }
    int effects = cfg->effectsVolume;
    if (ImGui::SliderInt("Effects volume", &effects, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
        cfg->effectsVolume = effects;
        settingsDirty = true;
    }
#ifdef PORT_STUDIO
    /* g64coopdx: the start screen's music (soundout.h): the original (1) or none (2). */
    {
        static const char *const choices[2] = {"Original", "Off"};
        int now = port_menu_music() == 2 ? 1 : 0;
        ImGui::SetNextItemWidth(sc(160.0f));
        if (ImGui::BeginCombo("Menu music", choices[now])) {
            for (int i = 0; i < 2; i++) {
                if (ImGui::Selectable(choices[i], i == now)) {
                    port_set_menu_music(i + 1);
                }
            }
            scroll_marks();
            ImGui::EndCombo();
        }
    }
#endif
    bool mute = cfg->muteUnfocused != 0;
    if (ImGui::Checkbox("Mute when the window loses focus", &mute)) {
        cfg->muteUnfocused = mute;
        settingsDirty = true;
    }
    scroll_marks();
    ImGui::End();
}

void key_button(int input, int slot) {
    char label[64];
    int key = cfg->keys[input][slot];
    bool waiting = !rebindPad && rebindInput == input && rebindSlot == slot;

    snprintf(label, sizeof(label), "%s###key%d_%d", waiting ? "Press a key..." : key > 0 ? SDL_GetScancodeName((SDL_Scancode)key) : "(none)",
             input, slot);
    if (ImGui::Button(label, sc(130.0f, 0.0f))) {
        rebindInput = input;
        rebindSlot = slot;
        rebindPad = false;
        waiting = true;
        if (getenv("G64_TEST_MENU_LOG")) {
            plog_printf("menu test: waiting for a key");
        }
    }
    rebindDrawn |= waiting;
    /* A test: G64_TEST_MENU_LOG=1 says where the first key's button is, when it has moved, and when a wait for a key
       starts (tests/rom/pause_window.py). */
    if (input == 0 && slot == 0 && getenv("G64_TEST_MENU_LOG")) {
        static int lastX, lastY;
        ImVec2 at = ImGui::GetItemRectMin(), size = ImGui::GetItemRectSize();
        int x = (int)(at.x + size.x / 2), y = (int)(at.y + size.y / 2);
        if (x != lastX || y != lastY) {
            lastX = x;
            lastY = y;
            plog_printf("menu test: key button at %d %d", x, y);
        }
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        cfg->keys[input][slot] = 0;
        settingsDirty = true;
        rebindInput = -1;
    }
}

/* A control of the controller or the joystick does one thing: another input that has it loses it. An input whose last
   one it was gets the one that the new box had. With nothing to give back, A and Start keep theirs: a controller alone
   needs them to confirm. */
void bind_button(int (*binds)[KEY_SLOTS], const char *name, int input, int slot, int code) {
    int old = binds[input][slot];
    for (int i = 0; i < IN_COUNT; i++) {
        for (int s = 0; s < KEY_SLOTS; s++) {
            bool last = i != input;
            if (binds[i][s] != code || (i == input && s == slot)) {
                continue;
            }
            for (int k = 0; k < KEY_SLOTS; k++) {
                last = last && (k == s || binds[i][k] == 0);
            }
            if (last && old == 0 && (i == IN_A || i == IN_START)) {
                return;
            }
            binds[i][s] = last ? old : 0;
            note_moved(name, i, input);
        }
    }
    binds[input][slot] = code;
    settingsDirty = true;
}

void bind_joy(int input, int slot, int code) { bind_button(cfg->joys, settings_joy_name(code), input, slot, code); }
void bind_pad(int input, int slot, int code) { bind_button(cfg->pads, settings_pad_name(code), input, slot, code); }

void pad_button(int input, int slot, bool joy) {
    char label[64];
    int (*binds)[KEY_SLOTS] = joy ? cfg->joys : cfg->pads;
    int code = binds[input][slot];
    bool waiting = rebindPad && rebindInput == input && rebindSlot == slot;

    snprintf(label, sizeof(label), "%s###pad%d_%d", waiting ? "Press a button..." : joy ? settings_joy_name(code) : settings_pad_name(code), input, slot);
    if (ImGui::Button(label, sc(150.0f, 0.0f))) {
        rebindInput = input;
        rebindSlot = slot;
        rebindPad = true;
        waiting = true;
    }
    rebindDrawn |= waiting;
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        binds[input][slot] = 0;
        settingsDirty = true;
        rebindInput = -1;
    }
}

void input_groups(bool pad, bool joy = false) {
    static const struct { const char *title; int first, last; } groups[] = {
        {"Buttons", IN_A, IN_R},
        {"C buttons", IN_CUP, IN_CRIGHT},
        {"D-pad", IN_DUP, IN_DRIGHT},
        {"Control stick", IN_STICK_UP, IN_STICK_RIGHT},
    };
    for (const auto &g : groups) {
        ImGui::SeparatorText(pad && g.first == IN_STICK_UP ? (joy ? "Control stick (extra, axes 0 and 1 are analog)" : "Control stick (extra, the left stick is analog)") : g.title);
        if (ImGui::BeginTable(g.title, 3, ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("input", ImGuiTableColumnFlags_WidthFixed, sc(90.0f));
            for (int i = g.first; i <= g.last; i++) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(settings_input_name(i));
                for (int s = 0; s < KEY_SLOTS; s++) {
                    ImGui::TableNextColumn();
                    if (pad) {
                        pad_button(i, s, joy);
                    } else {
                        key_button(i, s);
                    }
                }
            }
            ImGui::EndTable();
        }
    }
}

static int controlsTab = -1;

#ifdef PORT_STUDIO
static bool menu_online();
#endif
/* g64coopdx: moves the window being built back inside the window's picture, below the bar, where it lies partly
   outside it. The pause menu opens the Controls and Player windows at fixed points, which a small window may not
   hold, and the game's window can get smaller. */
static void keep_on_screen() {
    ImVec2 d = ImGui::GetIO().DisplaySize, p = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
    float x = p.x + s.x > d.x ? d.x - s.x : p.x, y = p.y + s.y > d.y ? d.y - s.y : p.y;
    float top = ImGui::GetFrameHeight();
    x = x < 0.0f ? 0.0f : x;
    y = y < top ? top : y;
    if (x != p.x || y != p.y) {
        ImGui::SetWindowPos(ImVec2(x, y));
    }
}

/* g64coopdx: 1 in a game, where the pause menu's Settings hold the stick's settings. */
static bool controls_in_pause_menu() {
#ifdef PORT_STUDIO
    return menu_online();
#else
    return false;
#endif
}

void controls_window() {
    fit_next_window();
    if (!ImGui::Begin("Controls", &win.controls, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    keep_on_screen();
    /* The line keeps its place when it is empty: the table below does not move under the pointer. */
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "%s",
                       movedText[0] && SDL_GetTicks() < movedUntil ? movedText : " ");
    if (ImGui::BeginTabBar("controls_tabs")) {
        /* g64coopdx: the pause menu's KEYBOARD and CONTROLLER rows open the window on their tab, once
           (menu_open_controls). */
        bool pickKeys = controlsTab == 0, pickPad = controlsTab == 1;
        controlsTab = -1;
        if (ImGui::BeginTabItem("Keyboard", NULL, pickKeys ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (confirm_button("Reset to defaults", "Put every key back as it was at the start?", "Reset the keys")) {
                settings_default_keys(cfg);
                rebindInput = -1;
                settingsDirty = true;
            }
            input_groups(false);
            ImGui::EndTabItem();
        }
        /* WEEMITT_MENU_TAB=controller (test option) opens the window on this tab. */
        const char *tab = getenv("WEEMITT_MENU_TAB");
        bool pick = (testFrames >= 0 && frameCount == testFrames && tab && !strcmp(tab, "controller")) || pickPad;

        if (ImGui::BeginTabItem("Controller", NULL, pick ? ImGuiTabItemFlags_SetSelected : 0)) {
            char devName[128];
            int kind = port_input_device(devName, sizeof(devName));
            bool joy = kind == PORT_DEVICE_JOYSTICK;

            if (kind == PORT_DEVICE_NONE) {
                ImGui::TextUnformatted("Device: none connected");
            } else {
                ImGui::Text("Device: %s", devName);
                ImGui::Text("Type: %s", joy ? "Joystick (no SDL mapping)" : "Game controller");
            }
            if (ImGui::Button("Rescan")) {
                port_rescan_devices();
                rebindInput = -1;
            }
            if (confirm_button("Reset to defaults##pad",
                               "Put every controller binding, the dead zone and the full tilt back as they were?",
                               "Reset the controller")) {
                settings_default_pads(cfg);
                settings_default_joys(cfg);
                cfg->stickDead = STICK_DEAD_DEFAULT;
                cfg->stickRange = STICK_RANGE_DEFAULT;
                rebindInput = -1;
                settingsDirty = true;
            }
            /* g64coopdx: in a game the pause menu's Controls section has DEAD ZONE and FULL TILT AT. */
            if (!controls_in_pause_menu()) {
                ImGui::SeparatorText(joy ? "Stick (axes 0 and 1)" : "Left stick");
                ImGui::SetNextItemWidth(sc(200.0f));
                if (ImGui::SliderInt("Dead zone", &cfg->stickDead, 0, 50, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
                    settingsDirty = true;
                }
                ImGui::SetNextItemWidth(sc(200.0f));
                if (ImGui::SliderInt("Full tilt at", &cfg->stickRange, 50, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
                    settingsDirty = true;
                }
            }
            input_groups(true, joy);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    scroll_marks();
    ImGui::End();
}

void enhancements_window() {
    fit_next_window();
    if (!ImGui::Begin("Enhancements", &win.enhancements, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Enhancements", sc(20, 410));
    ImGui::TextUnformatted("The game draws at any frame rate. Graphics, Physics chooses how its logic runs.");
    ImGui::Separator();
    bool easy = cfg->easyBall != 0;
    if (ImGui::Checkbox("Easy ball controls", &easy)) {
        cfg->easyBall = easy;
        port_set_easy_ball(easy);
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("The N64 game reverses the stick while the glove stands on the ball, except on Easy.\n"
                          "With this on, every difficulty steers the ball the way Easy does.");
    }
    bool ballworld = cfg->ballworld != 0;
    if (ImGui::Checkbox("Ballworld", &ballworld)) {
        cfg->ballworld = ballworld;
        port_set_ballworld(ballworld);
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Play every level as the ball alone.");
    }
    if (port_save_locked) {
        ImGui::TextDisabled("Playing with the other save file's mode: progress is not saved until you restart.");
    } else if (ballworld != (port_save_ballworld != 0)) {
        ImGui::TextDisabled("Takes effect at the next level. Saves follow it at the next start.");
    }
    float follow = cfg->cameraFollow;
    if (ImGui::SliderFloat("Camera follow speed", &follow, 1.0f, 3.0f, "%.1fx", ImGuiSliderFlags_AlwaysClamp)) {
        cfg->cameraFollow = follow;
        port_set_camera_follow(follow);
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("How fast the camera catches up with the glove and turns behind it.\n"
                          "1.0x is the original game.");
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset##camfollow")) {
        cfg->cameraFollow = 1.0f;
        port_set_camera_follow(1.0f);
        settingsDirty = true;
    }
    bool skip = cfg->skipIntro != 0;
    if (ImGui::Checkbox("Skip intro videos", &skip)) {
        cfg->skipIntro = skip;
        port_set_skip_intro(skip);
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("At start-up, skips the logo scene and the fly-through and goes to the title menu,\n"
                          "as a press of Start would. It acts on the next start. The Space demo has neither scene.");
    }
    scroll_marks();
    ImGui::End();
}

/* One cheat option: the box shows the game's cheat bits as they are now, so a change in the pause menu shows here.
   A click turns the cheats on or off at once and keeps them on in later levels. locked holds the box on. */
void cheat_box(const char *label, int firstBit, int bits, int *setting, const char *tip, bool locked = false,
               bool gray = false) {
    unsigned long now = (unsigned long)port_get_cheat_bits();
    unsigned long mask = (unsigned long)bits << firstBit;
    bool on = locked || (now & mask) == mask;

    /* gray: the box shows the cheat as it is, and can't change it. */
    locked = locked || gray;
    if (locked) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Checkbox(label, &on)) {
        for (int i = 0; i < 32; i++) {
            if ((mask >> i) & 1) {
                port_set_cheat_bit(i, on);
            }
        }
        *setting = on;
        settingsDirty = true;
    }
    if (locked) {
        ImGui::EndDisabled();
    }
    /* g64coopdx: labels only, no tooltips (menu_tools_hidden is 1 in its program). */
    if (!menu_tools_hidden() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", tip);
    }
}

/* The names of the levels that "Go to level" starts: the game's level numbers 0 to 41. */
const char *const levelNames[] = {
    "Hub 1", "Hub 2", "Hub 3", "Hub 4", "Hub 5", "Hub 6", "Hub 7", "Hub 8", "Crystal cave", "Training course",
    "Atlantis 1", "Atlantis 2", "Atlantis 3", "Atlantis boss", "Atlantis bonus",
    "Carnival 1", "Carnival 2", "Carnival 3", "Carnival boss", "Carnival bonus",
    "Pirates 1", "Pirates 2", "Pirates 3", "Pirates boss", "Pirates bonus",
    "Prehistoric 1", "Prehistoric 2", "Prehistoric 3", "Prehistoric boss", "Prehistoric bonus",
    "Fear 1", "Fear 2", "Fear 3", "Fear boss", "Fear bonus",
    "Space 1", "Space 2", "Space 3", "Space boss 1", "Space boss, between", "Space boss 3", "Space bonus",
};

#ifdef PORT_STUDIO
/* A window that the settings keep open or closed: Begin with the setting as its close box. */
bool begin_kept(const char *name, int *setting, ImGuiWindowFlags flags) {
    bool open = *setting != 0;
    bool shown = ImGui::Begin(name, &open, flags);

    if (!open) {
        *setting = 0;
        settingsDirty = true;
    }
    return shown;
}

/* Asks before an action that starts a new timeline, when the old one holds points, a search or a result. The
   question is a popup of the window it is called in: id is its text, and an ending after ## that doesn't show. Returns
   true when the action should run now. */
bool new_timeline_ok(const char *id, bool clicked) {
    bool go = false;

    if (clicked) {
        if (studio_has_work()) {
            ImGui::OpenPopup(id);
        } else {
            go = true;
        }
    }
    if (ImGui::BeginPopupModal(id, NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::TextUnformatted(id, strstr(id, "##"));
        if (ImGui::Button("Go on")) {
            go = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    return go;
}

/* The studio bar: the timeline and its controls, at the bottom of the window. */
void studio_bar() {
    StudioInfo in;
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    char text[160];
    int frame;
    ImVec2 pos = ImVec2(sc(8.0f), ds.y - sc(104.0f));
    ImVec2 size = ImVec2(ds.x - sc(16.0f), sc(96.0f));

    studio_info(&in);
    frame = (int)in.frame;
    reserve_space("Studio", pos, size);
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.8f);
    ImGui::Begin("Studio", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetNextItemWidth(-1.0f);
    /* An empty timeline shows an empty bar that cannot be moved. */
    ImGui::BeginDisabled(in.length == 0);
    if (ImGui::SliderInt("##timeline", &frame, 0, in.length > 0 ? (int)in.length : 1, "frame %d")) {
        studio_request_seek(frame);
    }
    ImGui::EndDisabled();
    if (ImGui::Button("|<")) {
        studio_request_seek(0);
    }
    ImGui::SameLine();
    if (ImGui::Button("<<")) {
        studio_request_seek(in.frame - 20);
    }
    ImGui::SameLine();
    if (ImGui::Button("<")) {
        studio_request_seek(in.frame - 1);
    }
    ImGui::SameLine();
    if (ImGui::Button(in.paused ? "Play on from here" : "Pause")) {
        studio_set_paused(!in.paused);
    }
    ImGui::SameLine();
    if (ImGui::Button(">")) {
        studio_step_forward();
    }
    ImGui::SameLine();
    if (ImGui::Button(">>")) {
        studio_request_seek(in.frame + 20);
    }
    ImGui::SameLine();
    if (ImGui::Button(">|")) {
        studio_request_seek(in.length);
    }
    ImGui::SameLine();
    if (in.frame >= in.length) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Button("Play the recording")) {
        studio_play_recording();
    }
    if (in.frame >= in.length) {
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    /* No seconds: a frame's length differs from screen to screen, and the timeline doesn't keep it. */
    snprintf(text, sizeof(text), "Frame %ld of %ld. %ld saved states, %.0f MB.", in.frame, in.length, in.states,
             in.megabytes);
    ImGui::TextUnformatted(text);
    /* g64coopdx: labels only, no hint lines (menu_tools_hidden is 1 in its program). The guide has the controls. */
    if (!menu_tools_hidden()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", in.paused ? studio_controls_help() : "All C buttons together: pause.");
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
}

/* One button of the input display: lit when it is held. */
void show_button(const char *name, unsigned short buttons, unsigned short bit, bool changed) {
    ImVec4 on = changed ? ImVec4(1.0f, 0.6f, 0.2f, 1.0f) : ImVec4(0.3f, 0.8f, 0.3f, 1.0f);

    if (buttons & bit) {
        ImGui::TextColored(on, "%s", name);
    } else {
        ImGui::TextDisabled("%s", name);
    }
    ImGui::SameLine();
}

/* The input display: the stick and the buttons of the update that led to the frame on show, and of the next one. */
void studio_input_window() {
    static const struct { const char *name; unsigned short bit; } buttons[] = {
        {"A", 0x8000}, {"B", 0x4000}, {"Z", 0x2000}, {"S", 0x1000}, {"L", 0x0020}, {"R", 0x0010},
        {"C^", 0x0008}, {"Cv", 0x0004}, {"C<", 0x0002}, {"C>", 0x0001},
        {"D^", 0x0800}, {"Dv", 0x0400}, {"D<", 0x0200}, {"D>", 0x0100},
    };
    StudioInfo in;
    ImVec2 ds = ImGui::GetIO().DisplaySize;

    if (!begin_kept("Input", &cfg->studioInput, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }
    place_window("Input", ImVec2(sc(8.0f), ds.y - sc(230.0f)));
    studio_info(&in);
    for (int row = 0; row < 2; row++) {
        long f = row == 0 ? in.frame - 1 : in.frame;
        unsigned short b;
        signed char x, y;

        if (!studio_input_at(f, &b, &x, &y)) {
            ImGui::TextDisabled(row == 0 ? "To this frame: none" : "Next: none");
            continue;
        }
        bool changed = studio_input_changed(f) != 0;
        ImGui::Text(row == 0 ? "To frame %ld:" : "Next (%ld):", row == 0 ? in.frame : in.frame + 1);
        ImGui::SameLine(sc(110.0f));
        /* The stick as a dot in a box, and its numbers. */
        ImDrawList *dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        float r = ImGui::GetTextLineHeight() * 0.5f;
        ImVec2 c = ImVec2(p.x + r, p.y + r);
        dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), IM_COL32(160, 160, 160, 255));
        dl->AddCircleFilled(ImVec2(c.x + x / 80.0f * r, c.y - y / 80.0f * r), sc(2.5f),
                            changed ? IM_COL32(255, 150, 50, 255) : IM_COL32(80, 220, 80, 255));
        ImGui::Dummy(ImVec2(2.0f * r, 2.0f * r));
        ImGui::SameLine();
        ImGui::Text("%4d %4d ", x, y);
        ImGui::SameLine();
        for (const auto &bt : buttons) {
            show_button(bt.name, b, bt.bit, changed);
        }
        ImGui::NewLine();
    }
    ImGui::End();
}

/* The points and the search. */
void studio_search_window() {
    static float radius = 40.0f;
    static int workers = 0;
    static int limits = 2;
    static int minutes = 0;
    static const char *const limitNames[] = {"none", "loose", "strict"};
    const StudioPoint *points;
    int npoints = studio_points(&points);
    long start = studio_start_frame();
    StudioSearchInfo si;
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    int i;

    if (!begin_kept("Points and search", &cfg->studioSearch,
                    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Points and search", ImVec2(ds.x - sc(370.0f), sc(30.0f)));
    studio_search_info(&si);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + sc(340.0f));
    if (ImGui::Button("Start here")) {
        studio_mark_start();
    }
    ImGui::SameLine();
    if (start >= 0) {
        ImGui::Text("Start: frame %ld", start);
    } else {
        ImGui::TextDisabled("No start point");
    }
    ImGui::SetNextItemWidth(sc(120.0f));
    ImGui::SliderFloat("radius", &radius, 5.0f, 300.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::Button("Point: glove here")) {
        studio_add_place(0, radius);
    }
    ImGui::SameLine();
    if (ImGui::Button("Point: ball here")) {
        studio_add_place(1, radius);
    }
    if (ImGui::Button("Point: the level is done")) {
        studio_add_level_end();
    }
    for (i = 0; i < npoints; i++) {
        ImGui::PushID(i);
        if (ImGui::SmallButton("x")) {
            studio_remove_point(i);
        }
        ImGui::SameLine();
        if (points[i].place) {
            ImGui::TextWrapped("%s %d, frame %ld: %s at %.0f %.0f %.0f, radius %.0f", i + 1 == npoints ? "End" : "Point",
                               i + 1, points[i].frame, points[i].ofBall ? "ball" : "glove", points[i].at[0],
                               points[i].at[1], points[i].at[2], points[i].radius);
        } else {
            ImGui::TextWrapped("%s %d, frame %ld: the level is done", i + 1 == npoints ? "End" : "Point", i + 1,
                               points[i].frame);
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    ImGui::SetNextItemWidth(sc(120.0f));
    ImGui::SliderInt("workers (0: all)", &workers, 0, STUDIO_WORKERS_MAX, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetNextItemWidth(sc(120.0f));
    ImGui::Combo("input limits", &limits, limitNames, 3);
    if (!menu_tools_hidden() && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("What a runner can play.\nnone: any input on any frame.\nloose: presses and gaps of at least 2 "
                          "frames, the stick changes by at most 96 a frame.\nstrict: at least 3 frames, at most 48 a "
                          "frame.");
    }
    ImGui::SetNextItemWidth(sc(120.0f));
    ImGui::SliderInt("time limit", &minutes, 0, 120, minutes ? "%d min" : "none", ImGuiSliderFlags_AlwaysClamp);
    if (!si.running) {
        if (ImGui::Button("Search")) {
            studio_start_search(workers, minutes * 60.0, limitNames[limits]);
        }
    } else if (ImGui::Button("Stop the search")) {
        studio_stop_search();
    }
    if (si.running || si.seconds > 0.0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f s, %ld tries (%.0f a second)", si.seconds, si.tries,
                            si.seconds > 0.0 ? si.tries / si.seconds : 0.0);
    }
    if (si.message[0]) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "%s", si.message);
    }
    if (!si.folder[0]) {
        /* No search yet. */
    } else if (si.baseFrame >= 0) {
        ImGui::Text("Your route: the end at frame %ld%s", si.baseFrame, si.baseLoads ? " (with loads)" : "");
    } else if (si.baseFrame == -1) {
        ImGui::TextDisabled("Your route does not reach the end point.");
    }
    if (si.haveBest) {
        if (si.bestFrame >= 0) {
            long bestCost = si.bestFrame + (long)si.bestLoads * STUDIO_LOAD_FRAMES;

            ImGui::Text("Best: the end at frame %ld", si.bestFrame);
            if (si.bestLoads > 0) {
                ImGui::SameLine();
                ImGui::Text("after %d load%s (%ld with the loads)", si.bestLoads, si.bestLoads == 1 ? "" : "s",
                            bestCost);
            }
            if (!si.folder[0]) {
        /* No search yet. */
    } else if (si.baseFrame >= 0) {
                long baseCost = si.baseFrame + (long)si.baseLoads * STUDIO_LOAD_FRAMES;

                ImGui::Text("Gain: %ld frames with the loads", baseCost - bestCost);
            }
        } else {
            ImGui::Text("Not reached yet (progress %.1f)", si.progress);
        }
        if (ImGui::Button("Take the result")) {
            studio_take_result();
        }
        ImGui::SameLine();
    } else if (si.running) {
        ImGui::TextDisabled("Searching...");
    }
    if (studio_can_undo_take() && ImGui::Button("Undo the take")) {
        studio_undo_take();
    }
    if (si.takenFrame >= 0) {
        ImGui::Text("On the timeline: the result that ends at frame %ld", si.takenFrame);
    }
    if (si.folder[0]) {
        ImGui::TextDisabled("%s", si.folder);
    }
    {
        /* The folders are counted when the window appears and when a search starts or ends: the count looks at
           many file names. */
        static int folders = -1;
        static double mb;
        static bool wasRunning;

        if (folders < 0 || ImGui::IsWindowAppearing() || wasRunning != (si.running != 0)) {
            folders = studio_search_folders(&mb);
            wasRunning = si.running != 0;
        }
        if (folders > 1 && !si.running) {
            if (confirm_button("Delete old searches", "Delete the folders of the earlier searches?", "Delete them")) {
                studio_delete_old_searches();
                folders = -1;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%d folders, %.0f MB", folders, mb);
        }
    }
    ImGui::PopTextWrapPos();
    ImGui::End();
}

void studio_level_window() {
    static int levelPick = 0;
    bool canGo = port_goto_possible() != 0;
    bool clicked;

    if (!begin_kept("Start a level", &cfg->studioLevel, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Start a level", sc(20, 40));
    if (!menu_tools_hidden()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + sc(380.0f));
        ImGui::TextWrapped("The level starts at once, as the level select does (medium difficulty, save slot 6). "
                           "The timeline starts again from there.");
        ImGui::PopTextWrapPos();
    }
    ImGui::SetNextItemWidth(sc(200.0f));
    ImGui::Combo("Level", &levelPick, levelNames, (int)(sizeof(levelNames) / sizeof(levelNames[0])), 12);
    ImGui::SameLine();
    if (!canGo) {
        ImGui::BeginDisabled();
    }
    clicked = ImGui::Button("Start");
    if (!canGo) {
        ImGui::EndDisabled();
    }
    if (new_timeline_ok("Start a new timeline?##level", clicked) && port_goto_possible()) {
        studio_goto_level(levelPick);
    }
    if (!canGo && !menu_tools_hidden()) {
        ImGui::TextDisabled("This works in a level and in the title menu.");
    }
    ImGui::End();
}

/* A button that saves a file, or replaces the one of that name. It is as wide with either label. */
static bool save_button(const char *save, const char *replace, bool exists) {
    float a = ImGui::CalcTextSize(save).x, b = ImGui::CalcTextSize(replace).x;
    char label[64];

    snprintf(label, sizeof(label), "%s###%s", exists ? replace : save, save);
    return ImGui::Button(label, ImVec2((a > b ? a : b) + ImGui::GetStyle().FramePadding.x * 2.0f, 0.0f));
}

/* State files and route files in studio/states/ and studio/routes/ of the preference folder: a name box to save,
   lists to load from. */
void studio_states_window() {
    static char name[101];
    static char message[700];
    static char names[256][128];
    static char routes[256][128];
    static int count = -1;
    static int routeCount = 0;
    static int selected = -1;
    static int routeSelected = -1;
    /* Whether a state file and a route file have the name in the box. It is checked again when the name changes or a
       file is saved. */
    static char checkedName[sizeof(name)] = "";
    static int nameExists = -1, routeExists;
    const char *folder = studio_states_folder();
    char path[1024];
    StudioInfo in;
    int i;
    bool loadClicked;
    bool routeClicked;

    if (!begin_kept("States", &cfg->studioStates, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("States", sc(20, 40));
    if (count < 0 || ImGui::IsWindowAppearing()) {
        count = studio_list_states(names, 256);
        routeCount = studio_list_routes(routes, 256);
        selected = -1;
        routeSelected = -1;
    }
    studio_info(&in);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + sc(420.0f));
    if (!menu_tools_hidden()) {
        ImGui::TextUnformatted("A state holds the game's memory at one frame: do not share it. Only this build of "
                               "the studio loads it.");
    }
    ImGui::SetNextItemWidth(sc(220.0f));
    ImGui::InputTextWithHint("##name", "name", name, sizeof(name));
    if (nameExists < 0 || strcmp(checkedName, name) != 0) {
        snprintf(checkedName, sizeof(checkedName), "%s", name);
        nameExists = studio_state_exists(name);
        routeExists = studio_route_exists(name);
    }
    ImGui::SameLine();
    if (save_button("Save state", "Replace state", nameExists != 0)) {
        if (studio_state_path(name, path, sizeof(path), message, sizeof(message)) == 0
            && studio_save_state(path, message, sizeof(message)) == 0) {
            snprintf(message, sizeof(message), "Saved frame %ld as %s.", in.frame, name);
            count = studio_list_states(names, 256);
            selected = -1;
            nameExists = -1;
        }
    }
    ImGui::SameLine();
    if (save_button("Save the route", "Replace the route", routeExists != 0)) {
        if (studio_save_route(name, message, sizeof(message)) == 0) {
            snprintf(message, sizeof(message), "Saved the route of %ld frames as %s.", in.length, name);
            routeCount = studio_list_routes(routes, 256);
            routeSelected = -1;
            nameExists = -1;
        }
    }
    /* The line keeps its place when it is empty: the list below does not move. */
    if (nameExists && !menu_tools_hidden()) {
        ImGui::TextDisabled("Save state replaces the state of that name.");
    } else {
        ImGui::TextUnformatted(" ");
    }
    ImGui::Separator();
    if (ImGui::BeginListBox("##states", sc(320.0f, 130.0f))) {
        for (i = 0; i < count; i++) {
            if (ImGui::Selectable(names[i], selected == i)) {
                selected = i;
            }
        }
        scroll_marks();
        ImGui::EndListBox();
    }
    if (selected < 0) {
        ImGui::BeginDisabled();
    }
    loadClicked = ImGui::Button("Load state") && selected >= 0;
    if (selected < 0) {
        ImGui::EndDisabled();
    }
    if (new_timeline_ok("Start a new timeline?##state", loadClicked) && selected >= 0) {
        if (studio_listed_state_path(names[selected], path, sizeof(path)) == 0
            && studio_load_state(path, message, sizeof(message)) == 0) {
            snprintf(message, sizeof(message), "Loaded %s. The timeline starts again from it, paused.", names[selected]);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh the lists")) {
        count = studio_list_states(names, 256);
        routeCount = studio_list_routes(routes, 256);
        selected = -1;
        routeSelected = -1;
        nameExists = -1;
    }
    ImGui::SeparatorText("Routes");
    if (ImGui::BeginListBox("##routes", sc(320.0f, 90.0f))) {
        for (i = 0; i < routeCount; i++) {
            if (ImGui::Selectable(routes[i], routeSelected == i)) {
                routeSelected = i;
            }
        }
        scroll_marks();
        ImGui::EndListBox();
    }
    ImGui::BeginDisabled(routeSelected < 0);
    routeClicked = ImGui::Button("Load the route") && routeSelected >= 0;
    ImGui::EndDisabled();
    if (new_timeline_ok("Replace the timeline?##route", routeClicked) && routeSelected >= 0) {
        if (studio_load_route(routes[routeSelected], message, sizeof(message)) == 0) {
            snprintf(message, sizeof(message), "Loaded the route %s.", routes[routeSelected]);
        }
    }
    if (message[0]) {
        ImGui::TextUnformatted(message);
    }
    ImGui::TextDisabled("%s", folder != NULL ? folder : "No folder for the states.");
    ImGui::PopTextWrapPos();
    ImGui::End();
}
#endif


/* A test: G64_TEST_MENU_LOG=1 says where the last item is, in the window's pixels, once (tests/rom/menu.py). */
static void test_item_place(const char *what) {
    static char said[8][48];
    if (!getenv("G64_TEST_MENU_LOG") || !ImGui::IsItemVisible()) {
        return;
    }
    for (int i = 0; i < 8; i++) {
        if (strcmp(said[i], what) == 0) {
            return;
        }
        if (!said[i][0]) {
            snprintf(said[i], sizeof said[i], "%s", what);
            ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            plog_printf("menu test: %s at %d %d", what, (int)((a.x + b.x) / 2), (int)((a.y + b.y) / 2));
            return;
        }
    }
}

void cheats_window() {
    fit_next_window();
    if (!ImGui::Begin("Cheats", &win.cheats, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Cheats", sc(20, 410));
    bool demo = port_space_demo() != 0;
    /* g64coopdx: no hint line and no tooltips in its program. In an Archipelago run only the lives and the health
       change: the other cheats would open what the run's items open (docs/archipelago.md, "Cheats"). */
    bool hints = !menu_tools_hidden();
    bool ap = false;
#ifdef PORT_STUDIO
    ap = G64ApOn() != 0;
#endif

    if (hints) {
        ImGui::TextUnformatted("These use the game's own cheats.");
    }
    if (ImGui::IsWindowAppearing() && getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the Cheats window, cheat bits %08lx, level cheats gray: %d",
                    (unsigned long)port_get_cheat_bits(), ap ? 1 : 0);
    }
    bool pauseList = cfg->pauseCheats != 0;
    if (ap) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Checkbox("Cheat list in the pause menu", &pauseList)) {
        cfg->pauseCheats = pauseList;
        port_set_pause_cheats(pauseList);
        settingsDirty = true;
    }
    if (ap) {
        ImGui::EndDisabled();
    }
    if (hints && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("In the game's pause menu, R or Z opens a list of all the cheats to switch with A.\n"
                          "Off: R and Z do nothing there, as in the original game.");
    }
    ImGui::Separator();
    cheat_box("Infinite lives", 3, 1, &cfg->infiniteLives,
              demo ? "The Space demo keeps this on." : "The game's INFINITE LIVES cheat: losing a life costs nothing.", demo);
    cheat_box("Infinite health", 6, 1, &cfg->infiniteHealth,
              "The game's INFINITE ENERGY cheat: hits do not take hearts. Falls, drowning and crushing still kill.");
    cheat_box("Unlock all levels", 24, 3, &cfg->unlockAll,
              "The game's OPEN PORTALS and OPEN LEVELS cheats: every portal and bonus level in the hub is open.\n"
              "The save is not changed.", false, ap);
    cheat_box("Level select", 23, 1, &cfg->levelSelect,
              "The game's LEVEL SELECT cheat: the title menu shows the level select.", false, ap);
    ImGui::SeparatorText("Go to level");
    static int levelPick = 0;
    /* g64coopdx: the list opens on the level the glove is in. */
    if (ImGui::IsWindowAppearing() && port_game_level() >= 0 &&
        port_game_level() < (int)(sizeof(levelNames) / sizeof(levelNames[0]))) {
        levelPick = port_game_level();
    }
    ImGui::SetNextItemWidth(sc(200.0f));
    ImGui::Combo("Level", &levelPick, levelNames, (int)(sizeof(levelNames) / sizeof(levelNames[0])), 12);
    ImGui::SameLine();
    bool canGo = port_goto_possible() != 0 && !ap;
    if (!canGo) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Button("Go")) {
        ImGui::OpenPopup("Go to level?");
    }
    if (!canGo) {
        ImGui::EndDisabled();
    }
    bool goHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    if (ImGui::BeginPopupModal("Go to level?", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Start %s now?", levelNames[levelPick]);
        if (ImGui::Button("Go") && port_goto_possible() && !ap) {
            port_goto_level(levelPick);
            ImGui::CloseCurrentPopup();
            /* g64coopdx: the Esc menu closes, and the new level's title shows. */
            if (menu_tools_hidden()) {
                set_open(false);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (hints && goHovered) {
        ImGui::SetTooltip("Starts the level at once, as the level select does (medium difficulty, save slot 6).\n"
                          "The current level is left without saving. Your save slots are not used.\n"
                          "It works in a level and in the title menu, not in the Space demo.");
    }
    scroll_marks();
    ImGui::End();
}

bool showFps;

/* The name of a key for the Developer window ("(none)" for 0). */
const char *key_name(int scancode) {
    const char *name = scancode > 0 ? SDL_GetScancodeName((SDL_Scancode)scancode) : NULL;

    return name != NULL && name[0] != 0 ? name : "(none)";
}

void dev_key_button(const char *label, int which, int *key) {
    char text[64];

    snprintf(text, sizeof(text), "%s##devkey%d", rebindDev == which ? "Press a key..." : key_name(*key), which);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(sc(90.0f));
    if (ImGui::Button(text, sc(130.0f, 0.0f))) {
        rebindDev = which;
        rebindInput = -1;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Click, then press a key. Escape cancels. Right-click clears the key.");
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        *key = 0;
        settingsDirty = true;
        rebindDev = 0;
    }
}

/* One debug action: a button that puts the debug control's input into pad[4] for the next game frames. The game's
   own code then does the work. */
void debug_action_button(const char *label, int action, const char *tip, bool inLevel) {
    bool ok = inLevel && !port_debug_busy();

    ImGui::BeginDisabled(!ok);
    if (ImGui::Button(label)) {
        port_debug_action(action);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s%s", tip, inLevel ? "" : "\nOnly in a level.");
    }
}

/* The debug keys of one or two inputs as "5" or "9 / 0". */
void debug_keys(char *out, int size, int a, int b = -1) {
    if (b < 0) {
        snprintf(out, size, "%s", settings_scancode_name(settings_debug_key(a)));
    } else {
        snprintf(out, size, "%s / %s", settings_scancode_name(settings_debug_key(a)), settings_scancode_name(settings_debug_key(b)));
    }
}

/* Developer, Game debug: the debug code that the retail game still holds (docs/menu.md). */
void game_debug_section() {
    static const char *const padChoices[] = {"Off", "Second controller", "Keyboard (debug keys)"};
    static const char *const playbackNames[] = {"Off", "Record", "Play back"};
    char devName[128];
    long autoPlay = port_debug_autoplayback();
    long timerMode = port_debug_timer_mode();
    bool inLevel = port_debug_in_level() != 0;
    bool onTitle = port_debug_on_title() != 0;
    bool openWarning = false;

    /* The section is closed until opened; a menu test (WEEMITT_MENU_TEST) opens it. */
    if (testFrames >= 0) {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    }
    if (!ImGui::CollapsingHeader("Game debug")) {
        return;
    }
    ImGui::TextWrapped("The game still holds the team's debug code. It reads a fifth controller, pad[4], that the "
                       "retail game never fills. Nothing here changes the game while the debug controller is Off "
                       "and no button below is used.");
    ImGui::SetNextItemWidth(sc(220.0f));
    ImGui::Combo("Debug controller", &cfg->debugPad, padChoices, 3);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("What fills pad[4], once per game frame, in the same read as controller 1.\n"
                          "Second controller: the second game controller or joystick, with the bindings of the first.\n"
                          "Keyboard: the debug keys in the table below (the menu must be closed).\n"
                          "Not saved: the controller is Off at every start.");
    }
    if (cfg->debugPad == DEBUGPAD_SECOND) {
        int kind = port_debug_device(devName, sizeof(devName));

        if (kind == PORT_DEVICE_NONE) {
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "No second controller found. Plug one in.");
        } else {
            ImGui::TextDisabled("Using %s", devName);
        }
    } else if (cfg->debugPad == DEBUGPAD_KEYBOARD) {
        ImGui::TextDisabled("Close the menu (Escape) to use the debug keys.");
    }
    ImGui::TextDisabled("The debug pad is not part of an input recording (.rec).");

    if (testFrames >= 0) {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    }
    if (ImGui::TreeNode("Debug controls")) {
        if (ImGui::BeginTable("debugcontrols", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            struct Row {
                const char *input;
                int a, b;
                const char *effect;
            };
            const Row rows[] = {
                {"C-left, C-right", IN_CLEFT, IN_CRIGHT, "Move Glover (and the ball, if he holds it) to the previous or next platform."},
                {"L", IN_L, -1, "Mark every level and every garib as done in the current save slot. The game may save this."},
                {"Z", IN_Z, -1, "Cycle the timing bars: off, mode 1, mode 2 (1 and 2 both show them)."},
                {"Stick, B, A", IN_B, IN_A, "Move the helper box on x and z, up and down. (The stick keys are Home, End, Delete and Page Down.)"},
                {"Z held with stick, B, A", IN_Z, -1, "Change the size of the helper box."},
                {"D-pad left, right", IN_DLEFT, IN_DRIGHT, "Play the previous or next of the 61 songs."},
                {"D-pad right held, down held", IN_DRIGHT, IN_DDOWN, "Turn the background ambient light."},
                {"D-pad up held", IN_DUP, -1, "Make a ring of puffs at Glover."},
                {"R", IN_R, -1, "Toggle inertia: the hand's acceleration is divided by 3, or multiplied back."},
                {"A held, then B", IN_A, IN_B, "Quit to the menu. In record mode it first writes the recording."},
                {"C-up held, C-down held", IN_CUP, IN_CDOWN, "Push Glover (or the ball, when he holds it) up or down."},
                {"Start", IN_START, -1, "Hurt the ball."},
                {"Z, on the title menu", IN_Z, -1, "Cycle the recording mode: off, record, play back."},
            };

            ImGui::TableSetupColumn("Input");
            ImGui::TableSetupColumn("Debug key");
            ImGui::TableSetupColumn("Effect", ImGuiTableColumnFlags_WidthFixed, sc(340.0f));
            ImGui::TableHeadersRow();
            for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
                char keys[64];

                debug_keys(keys, sizeof(keys), rows[i].a, rows[i].b);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(rows[i].input);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(keys);
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", rows[i].effect);
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("The stick and the B and A keys move the helper box all the time, as on the debug ROM.");
        ImGui::TreePop();
    }

    ImGui::TextUnformatted("Actions (no second controller needed):");
    debug_action_button("Previous platform", PORT_DBG_PREV_PLATFORM, "C-left on pad[4] for one game frame.", inLevel);
    ImGui::SameLine();
    debug_action_button("Next platform", PORT_DBG_NEXT_PLATFORM, "C-right on pad[4] for one game frame.", inLevel);
    ImGui::SameLine();
    debug_action_button("Hurt ball", PORT_DBG_HURT, "Start on pad[4] for one game frame: the game calls HurtBall.", inLevel);
    debug_action_button("Previous song", PORT_DBG_PREV_SONG, "D-pad left on pad[4] for one game frame.", inLevel);
    ImGui::SameLine();
    debug_action_button("Next song", PORT_DBG_NEXT_SONG,
                        "D-pad right on pad[4] for one game frame. The same press also turns the ambient light a\n"
                        "little, as on the debug ROM.", inLevel);
    ImGui::SameLine();
    debug_action_button("Toggle inertia", PORT_DBG_INERTIA, "R on pad[4] for one game frame.", inLevel);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", port_debug_inertia() ? "(inertia on)" : "(inertia off)");
    debug_action_button("Quit to menu", PORT_DBG_QUIT,
                        "A held for one game frame, then A and B: the game leaves the level. In record mode it\n"
                        "writes the recording first.", inLevel);
    ImGui::SameLine();
    ImGui::BeginDisabled(!inLevel || port_debug_busy());
    if (ImGui::Button("Mark all levels done")) {
        openWarning = true;
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("L on pad[4] for one game frame. Asks first.%s", inLevel ? "" : "\nOnly in a level.");
    }
    if (openWarning) {
        ImGui::OpenPopup("Mark all levels done?");
    }
    if (ImGui::BeginPopupModal("Mark all levels done?", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("This marks every level and every garib as done in the current save slot.");
        ImGui::TextUnformatted("The game may write it to the save file. It cannot be undone here.");
        if (ImGui::Button("Mark them")) {
            port_debug_action(PORT_DBG_MARK_LEVELS);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::SeparatorText("Timing bars");
    debug_action_button("Timing bars", PORT_DBG_TIMING, "Z on pad[4] for one game frame: timerMode goes 0, 1, 2, 0.", inLevel);
    ImGui::SameLine();
    ImGui::TextDisabled("mode %ld (%s)", timerMode, timerMode ? "shown" : "off");
    ImGui::SetNextItemWidth(sc(200.0f));
    ImGui::SliderInt("Bar scale", &cfg->timerScale, 1, 64, "%dx", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("The bars show the game's own time, from the system clock, at 20000 clock ticks to the pixel\n"
                          "(0.43 ms). The PC does a frame's work in a few milliseconds, so the bars are\n"
                          "multiplied by this number. At 16x, one pixel is 0.027 ms.");
    }
    ImGui::TextWrapped("One bar row for each timer, from the top: Main (0), GRAPHICS (1), CONTROL (2), NEAR (3). "
                       "The sound and RSP timers (7 to 9) stay empty. The long lines mark one and two retraces "
                       "(16.7 and 33.3 ms) at the chosen scale. The bars show the latest game frame.");

    ImGui::SeparatorText("Recordings");
    ImGui::Text("Recording mode: %s", autoPlay >= 0 && autoPlay <= 2 ? playbackNames[autoPlay] : "?");
    ImGui::SameLine();
    ImGui::BeginDisabled(!onTitle || port_debug_busy());
    if (ImGui::Button("Cycle")) {
        port_debug_action(PORT_DBG_AUTOPLAY);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Z on pad[4] for one game frame. The title menu reads it: off, record, play back.%s",
                          onTitle ? "" : "\nOnly while the title menu shows.");
    }
    {
        char folder[512];

        port_record_folder(folder, sizeof(folder));
        ImGui::TextWrapped("Record: press Cycle once on the title menu, then start a level. To save the "
                           "recording, hold A and press B on the debug pad (the Quit to menu button). The file "
                           "is LEVELNAME.moo in %s", folder[0] ? folder : "(no save folder)");
    }
    ImGui::TextWrapped("Play back: the game plays the demo that the ROM holds for the level you start. A level "
                       "without one stops with \"LEVEL UNPLAYABLE - NO MOO FILE\".");
    ImGui::TextWrapped("The game's debug messages (PRINTF) go to the log. Turn on Write a log file, or open the "
                       "Log window.");
}

void developer_window() {
    /* The window grows with its content, up to the height of the display. Then it scrolls. */
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, ImGui::GetIO().DisplaySize.y - sc(50.0f)));
    fit_next_window();
    if (!ImGui::Begin("Developer", &win.developer, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_window("Developer", sc(250, 40));
    ImGui::Checkbox("Show FPS", &showFps);
    ImGui::Text("%.1f FPS, %.2f ms a frame", ImGui::GetIO().Framerate,
                ImGui::GetIO().Framerate > 0.0f ? 1000.0f / ImGui::GetIO().Framerate : 0.0f);
    if (cfg->fpsCap > 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Unlimited is capped at %d FPS%s", cfg->fpsCap,
                           cfg->physicsMode == PHYSICS_ORIGINAL ? "" : " (10 times the game's rate)");
    }
    ImGui::SeparatorText("Log");
    bool logging = plog_file_active() != 0;
    if (ImGui::Checkbox("Write a log file", &logging)) {
        char path[512];

        plog_path(path, sizeof(path));
        cfg->logFile = logging && plog_set_file(path) == 0;
        if (!logging) {
            plog_set_file(NULL);
        }
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Writes the game's messages, the program's errors and a crash report to the log file.\n"
                          "A Windows build has no console, so this file is where they can be read.");
    }
    char logPathText[512];
    plog_path(logPathText, sizeof(logPathText));
    ImGui::TextWrapped("%s", logPathText[0] ? logPathText : "(no save folder)");
    if (ImGui::Button("Open folder")) {
        plog_open_folder();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Log window", &win.log);
    bool verbose = cfg->logVerbose != 0;
    if (ImGui::Checkbox("Verbose", &verbose)) {
        cfg->logVerbose = verbose;
        plog_set_verbose(verbose);
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Also logs the frame rate, the game mode and the level once a second.");
    }
    ImGui::SeparatorText("Record input");
    bool recording = cfg->recordInput != 0;
    if (ImGui::Checkbox("Record input (from the next start)", &recording)) {
        cfg->recordInput = recording;
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Writes the length of every update and every controller value the game reads to a\n"
                          "weemitt-DATE-TIME.rec file, from the start of the program. A developer can replay the file\n"
                          "to see the same run. The file holds your save and no data from the ROM.");
    }
    if (rec_active()) {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Recording to:");
        ImGui::TextWrapped("%s", rec_path());
    } else {
        char folder[512];

        rec_folder(folder, sizeof(folder));
        ImGui::TextWrapped("Folder: %s", folder[0] ? folder : "(no save folder)");
        if (recording) {
            ImGui::TextUnformatted("Recording starts the next time the program starts.");
        }
    }
    if (ImGui::Button("Open folder##rec")) {
        plog_open_folder();
    }
    ImGui::SeparatorText("Frame step");
    bool paused = cfg->pauseLogic != 0;
    if (ImGui::Checkbox("Pause game logic", &paused)) {
        cfg->pauseLogic = paused;
        cfg->stepRequests = 0;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Stops the game's logic. The picture keeps drawing and the menu keeps working.\n"
                          "In the Smooth physics mode the pause starts when the original frame in progress ends.");
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!paused);
    if (ImGui::Button("Step") && cfg->stepRequests < 4) {
        cfg->stepRequests++;
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Runs exactly one original frame of the game's logic (one update of the length 1).\n"
                          "The frame reads the controller as it is now. Works with both physics modes.");
    }
    dev_key_button("Pause key", 1, &cfg->pauseKey);
    dev_key_button("Step key", 2, &cfg->stepKey);
    ImGui::TextDisabled("%s pauses and resumes. %s runs one frame (it pauses first).", key_name(cfg->pauseKey),
                        key_name(cfg->stepKey));
    ImGui::SeparatorText("Overlays");
    bool collision = cfg->showCollision != 0;
    if (ImGui::Checkbox("Show collision", &collision)) {
        cfg->showCollision = collision;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Draws the faces that the game collides with, near the glove, as lines over the 3D view,\n"
                          "and the collision spheres of the glove, the ball and the enemies near them.");
    }
    ImGui::Indent();
    bool depth = cfg->collisionDepth != 0;
    if (ImGui::Checkbox("Hide lines behind surfaces", &depth)) {
        cfg->collisionDepth = depth;
    }
    {
        /* One box per kind of line, in its own colour. */
        static const struct {
            const char *name;
            unsigned int bit;
            ImVec4 color;
        } kinds[] = {
            {"floor", PORT_COLL_FLOOR, ImVec4(0.24f, 0.9f, 0.31f, 1.0f)},
            {"wall", PORT_COLL_WALL, ImVec4(1.0f, 0.59f, 0.12f, 1.0f)},
            {"ceiling", PORT_COLL_CEILING, ImVec4(0.86f, 0.31f, 0.94f, 1.0f)},
            {"platform", PORT_COLL_PLATFORM, ImVec4(0.27f, 0.55f, 1.0f, 1.0f)},
            {"water", PORT_COLL_WATER, ImVec4(0.16f, 0.9f, 0.94f, 1.0f)},
            {"hurts", PORT_COLL_HURT, ImVec4(1.0f, 0.2f, 0.2f, 1.0f)},
            {"glove", PORT_COLL_HAND, ImVec4(1.0f, 0.92f, 0.24f, 1.0f)},
            {"ball", PORT_COLL_BALL, ImVec4(1.0f, 1.0f, 1.0f, 1.0f)},
            {"enemy", PORT_COLL_ENEMY, ImVec4(1.0f, 0.43f, 0.43f, 1.0f)},
        };
        unsigned int types = (unsigned int)cfg->collisionTypes;
        float x0 = ImGui::GetCursorPosX();

        for (size_t k = 0; k < sizeof(kinds) / sizeof(kinds[0]); k++) {
            if (k % 3 != 0) {
                ImGui::SameLine(x0 + sc(90.0f) * (float)(k % 3));
            }
            ImGui::PushStyleColor(ImGuiCol_Text, kinds[k].color);
            ImGui::PushStyleColor(ImGuiCol_CheckMark, kinds[k].color);
            if (ImGui::CheckboxFlags(kinds[k].name, &types, kinds[k].bit)) {
                cfg->collisionTypes = (int)types;
                settingsDirty = true;
            }
            ImGui::PopStyleColor(2);
        }
        if (ImGui::SmallButton("All##colltypes")) {
            cfg->collisionTypes = PORT_COLL_ALL;
            settingsDirty = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("None##colltypes")) {
            cfg->collisionTypes = 0;
            settingsDirty = true;
        }
    }
    ImGui::Unindent();
    bool names = cfg->showNames != 0;
    if (ImGui::Checkbox("Show object names", &names)) {
        cfg->showNames = names;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Writes a name at each actor near the glove: the enemy type, or the model's name from the\n"
                          "level file for platforms, pick-ups and the rest.");
    }
    ImGui::SetNextItemWidth(sc(200.0f));
    if (ImGui::SliderInt("Overlay range", &cfg->debugRange, DEBUG_RANGE_MIN, DEBUG_RANGE_MAX, "%d units",
                         ImGuiSliderFlags_AlwaysClamp)) {
        settingsDirty = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("How far from the glove the collision lines and the names reach, in game units.");
    }
    game_debug_section();
    scroll_marks();
    ImGui::End();
}

bool logAutoScroll = true;

void log_window() {
    ImGui::SetNextWindowSize(sc(520, 260), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Log", &win.log)) {
        ImGui::End();
        return;
    }
    place_window("Log", sc(20, 440));
    if (ImGui::Button("Clear")) {
        plog_ring_clear();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &logAutoScroll);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", plog_file_active() ? "also written to the log file" : "log file off");
    ImGui::Separator();
    ImGui::BeginChild("lines", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    unsigned total = plog_ring_total();
    unsigned first = total > LOG_RING_LINES ? total - LOG_RING_LINES : 0;
    char line[LOG_LINE_SIZE];
    for (unsigned n = first; n < total; n++) {
        if (plog_ring_get(n, line, sizeof(line))) {
            ImGui::TextUnformatted(line);
        }
    }
    if (logAutoScroll) {
        ImGui::SetScrollHereY(1.0f);
    }
    scroll_marks();
    ImGui::EndChild();
    ImGui::End();
}

#ifdef PORT_STUDIO
/* g64coopdx: the online game's players. The host can remove one, after a second click. */
static void players_window() {
    fit_next_window();
    if (!ImGui::Begin("Players", &win.players, ImGuiWindowFlags_AlwaysAutoResize)) {
        kickAsked = -1;
        ImGui::End();
        return;
    }
    keep_on_screen();
    int n = netplay_players(), me = netplay_me();
    /* The question goes with its player: another one may take the place. */
    if (kickAsked >= 0 && (kickAsked >= n || !netplay_player_present(kickAsked) || netplay_player_gone(kickAsked))) {
        kickAsked = -1;
    }
    if (netplay_failed()) {
        /* The game has ended for this player: the window says why, in place of a list that is no longer true. */
        ImGui::TextUnformatted(netplay_failure());
        ImGui::End();
        return;
    }
    if (netplay_room_code()[0]) {
        /* Every player can hand the code out: players join a running game while it has places. */
        ImGui::Text("Room code: %s", netplay_room_code());
        ImGui::SameLine();
        if (ImGui::SmallButton("Copy")) {
            SDL_SetClipboardText(netplay_room_code());
        }
        ImGui::Separator();
    }
    /* One row a player, in columns: the place, the name, the level, and the host's Remove. */
    if (ImGui::BeginTable("players", 4, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
        for (int p = 0; p < n; p++) {
            const char *name = netplay_display_name(p);
            /* A place that nobody has taken, or whose player left, is not listed. */
            if (!netplay_player_present(p)) {
                continue;
            }
            ImGui::PushID(p);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%2d", p + 1);
            ImGui::TableNextColumn();
            ImGui::Text("%s%s%s", name, p == 0 ? "  (host)" : "", p == me ? "  (you)" : "");
            /* The level the player is in, by the names that g64pack levels prints. */
            ImGui::TableNextColumn();
            if (netplay_player_level(p) >= 0) {
                ImGui::TextDisabled("%s", netplay_level_name(netplay_player_level(p)));
            }
            ImGui::TableNextColumn();
            if (netplay_player_gone(p)) {
                ImGui::TextDisabled("gone");
            } else if (me == 0 && p != 0) {
                if (kickAsked == p) {
                    /* No stands where Remove was, and is as wide: a double click on Remove removes nobody. The same ID
                       keeps the controller's choice there. */
                    ImVec2 pad = ImGui::GetStyle().FramePadding;
                    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(pad.x, 0.0f));
                    if (ImGui::Button("No###kick", ImVec2(ImGui::CalcTextSize("Remove").x + pad.x * 2.0f, 0.0f))) {
                        kickAsked = -1;
                    }
                    ImGui::PopStyleVar();
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Really remove?")) {
                        netplay_kick(p);
                        kickAsked = -1;
                    }
                } else if (ImGui::SmallButton("Remove###kick")) {
                    kickAsked = p;
                }
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    scroll_marks();
    ImGui::End();
}

/* g64coopdx: the online game's cheats (src/client/netplay.h, docs/playing-online.md, "Cheats"). Labels only. Each
   click asks the host, who puts the change into the games on a confirmed frame. The boxes show the game's state: a
   change shows once it has happened. A player who may not use cheats sees the window with everything disabled. */
static int cheatTarget = -1, cheatLevel;

/* A test: G64_TEST_CHEATS=FRAME opens the Cheats window at that drawn frame of an online game, and the log says
   where each of its controls is, when it has moved (tests/rom/cheats_window.py). */
static int cheatMarks = -1;
static void cheat_mark(const char *what) {
    static struct {
        char name[40];
        int x, y;
    } seen[128];
    static int count;
    int i;
    if (cheatMarks <= 0) {
        return;
    }
    int x = (int)((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f);
    /* A box's label can be wide: the mark is on the box at its left. */
    x = (int)ImGui::GetItemRectMin().x + 9 < x ? (int)ImGui::GetItemRectMin().x + 9 : x;
    int y = (int)((ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
    for (i = 0; i < count && strcmp(seen[i].name, what) != 0; i++) {
    }
    if (i == count) {
        if (count == 128) {
            return;
        }
        snprintf(seen[count++].name, sizeof seen[0].name, "%s", what);
        seen[i].x = seen[i].y = -100;
    }
    if (abs(seen[i].x - x) > 1 || abs(seen[i].y - y) > 1) {
        seen[i].x = x;
        seen[i].y = y;
        plog_printf("g64coopdx: cheats: [%s] at %d %d", what, x, y);
    }
}

/* 1 when script number s has an option that the window shows. */
static bool script_has_options(int s) {
    const g64_pack_option *o = netplay_options(s);
    for (int n = 0; o != NULL && n < G64_PACK_OPTIONS; n++) {
        if (o[n].set && !o[n].hidden) {
            return true;
        }
    }
    return false;
}

/* The options of one script. named: its pack's name stands over them. */
static void script_options(int s, bool named) {
    const g64_pack_option *o = netplay_options(s);
    ImGui::PushID(s);
    if (named) {
        ImGui::SeparatorText(netplay_script_name(s));
    }
    for (int n = 0; n < G64_PACK_OPTIONS; n++) {
        if (!o[n].set || o[n].hidden) {
            continue;
        }
        int v = netplay_option(s, n);
        ImGui::PushID(n);
        if (o[n].flags) {
            /* An option with flags: a box for each flag, under the option's label. */
            ImGui::SeparatorText(o[n].label);
            for (int b = 0; b < o[n].flags; b++) {
                char name[G64_OPTION_NAME];
                bool on = ((v >> b) & 1) != 0;
                g64_pack_option_flag(&o[n], b, name, sizeof name);
                if (ImGui::Checkbox(name, &on)) {
                    v = on ? v | (1 << b) : v & ~(1 << b);
                    netplay_set_option(s, n, v);
                }
            }
            ImGui::PopID();
            continue;
        }
        if (g64_pack_option_switch(&o[n])) {
            /* A switch: a box. */
            bool on = v != 0;
            if (ImGui::Checkbox(o[n].label, &on)) {
                netplay_set_option(s, n, on ? 1 : 0);
            }
            ImGui::PopID();
            continue;
        }
        if (o[n].names[0]) {
            /* Named values: a list. */
            char shown[40];
            g64_pack_option_text(&o[n], v, shown, sizeof shown);
            ImGui::SetNextItemWidth(sc(160.0f));
            if (ImGui::BeginCombo(o[n].label, shown)) {
                for (int at = o[n].min; at <= o[n].max; at += o[n].step) {
                    char name[40];
                    g64_pack_option_text(&o[n], at, name, sizeof name);
                    if (ImGui::Selectable(name, at == v)) {
                        netplay_set_option(s, n, at);
                    }
                }
                scroll_marks();
                ImGui::EndCombo();
            }
            ImGui::PopID();
            continue;
        }
        ImGui::SetNextItemWidth(sc(160.0f));
        /* The slider moves in the option's steps from its lowest value. It takes no typed number: that would be the
           count of steps. */
        int steps = (o[n].max - o[n].min) / o[n].step, at = (v - o[n].min) / o[n].step;
        char shown[40];
        g64_pack_option_text(&o[n], v, shown, sizeof shown);
        if (ImGui::SliderInt(o[n].label, &at, 0, steps, shown,
                             ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput)) {
            netplay_set_option(s, n, o[n].min + at * o[n].step);
        }
        ImGui::PopID();
    }
    ImGui::PopID();
}

/* g64coopdx: the packs' options during a game this machine hosts (src/client/packopts.h). Labels only: each
   option's label, its unit and its values' names come from its pack's script. A change reaches every level a few frames later. */
static void mod_options_window() {
    int with = 0;
    fit_next_window();
    if (!ImGui::Begin("Mod options", &win.modOptions, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_at_right("Mod options");
    for (int s = 0; s < netplay_scripts(); s++) {
        with += script_has_options(s);
    }
    for (int s = 0; s < netplay_scripts(); s++) {
        if (script_has_options(s)) {
            script_options(s, with > 1);
        }
    }
    scroll_marks();
    ImGui::End();
}

/* Sends target (a player, or -1 for everyone) to a level, -1 for the hub. It asks first when this player would leave
   edits that no save has. */
static void send_to_level(int target, int level) {
    int me = netplay_me();
    if (netplay_unsaved() && (target == me || target < 0) && level != netplay_player_level(me)) {
        quitAsked = 1;
        quitBar = false;
        quitLevel = level;
        quitTarget = target;
        return;
    }
    netplay_cheat_send(target, level);
}

/* g64coopdx: the custom options during a game (the CUSTOM page's, weemitt's g64customdef.h). Labels only. The host
   changes them, and every level has a change a few frames later. A joiner sees the values. */
static void custom_options_window() {
    static bool advanced;
    bool host = netplay_custom_may_change() != 0;
    fit_next_window();
    if (!ImGui::Begin("Custom", &win.customOptions, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_at_right("Custom");
    ImGui::Checkbox("ADVANCED", &advanced);
    for (int i = 0; i < G64C_COUNT; i++) {
        const g64_custom_def *d = &g64CustomDefs[i];
        if ((d->advanced && !advanced) || !netplay_custom_has(i)) {
            continue;
        }
        int v = netplay_custom_value(i);
        char shown[40];
        g64_custom_text(i, v, shown, sizeof shown);
        ImGui::PushID(i);
        if (!host) {
            ImGui::Text("%s  %s", d->label, shown);
            ImGui::PopID();
            continue;
        }
        ImGui::SetNextItemWidth(sc(160.0f));
        int steps = (d->max - d->min) / d->step, at = (v - d->min) / d->step;
        if (ImGui::SliderInt(d->label, &at, 0, steps, shown,
                             ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput)) {
            netplay_set_custom_value(i, d->min + at * d->step);
        }
        ImGui::PopID();
    }
    scroll_marks();
    ImGui::End();
}

static void online_cheats_window() {
    const netplay_cheat_view *v = netplay_cheats();
    char text[48];
    fit_next_window();
    if (!ImGui::Begin("Cheats##online", &win.onlineCheats, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_at_right("Cheats##online");
    if (cheatTarget >= netplay_players() || (cheatTarget >= 0 && !netplay_player_present(cheatTarget))) {
        cheatTarget = -1;
    }
    /* The Level list starts at this player's level each time the window opens, as Level select does. */
    if (ImGui::IsWindowAppearing()) {
        int mine = netplay_player_level(netplay_me());
        if (mine >= 0 && mine < NETPLAY_HOST_LEVELS) {
            cheatLevel = mine;
        }
        if (cheatMarks > 0) {
            plog_printf("cheats: the level list starts at %d", cheatLevel);
        }
    }
    /* Singleplayer's tools play alone: no switch for everyone, no other player and no other player's level. */
    bool alone = netplay_single() != 0;
    if (alone) {
        cheatTarget = -1;
    }
    /* The host's switch. The others see it as it is. */
    if (!alone) {
        ImGui::BeginDisabled(!v->host);
        bool open = v->open != 0;
        if (ImGui::Checkbox("Cheats for everyone", &open)) {
            netplay_cheat_open(open);
        }
        cheat_mark("everyone");
        ImGui::EndDisabled();
    }
    /* A player who may not use cheats sees the rest of the window clearly dimmed: the style's own dim is faint. */
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 0.3f);
    ImGui::BeginDisabled(!v->allowed);
    ImGui::PopStyleVar();
    /* The session's cheats, by the names of weemitt's own Cheats window. */
    bool health = (v->held & (1u << 6)) != 0;
    if (ImGui::Checkbox("Infinite health", &health)) {
        netplay_cheat_set(6, health, -1);
    }
    cheat_mark("health");
    bool unlock = (v->held & (3u << 24)) == (3u << 24);
    if (ImGui::Checkbox("Unlock all levels", &unlock)) {
        netplay_cheat_set(24, unlock, -1);
        netplay_cheat_set(25, unlock, -1);
    }
    cheat_mark("unlock");

    ImGui::SeparatorText("Player");
    ImGui::SetNextItemWidth(sc(220.0f));
    if (!alone && ImGui::BeginCombo("##player", cheatTarget < 0 ? "Everyone" : netplay_display_name(cheatTarget))) {
        if (ImGui::Selectable("Everyone", cheatTarget < 0)) {
            cheatTarget = -1;
        }
        cheat_mark("player everyone");
        for (int p = 0; p < netplay_players(); p++) {
            if (!netplay_player_present(p)) {
                continue;
            }
            ImGui::PushID(p);
            if (ImGui::Selectable(netplay_display_name(p), cheatTarget == p)) {
                cheatTarget = p;
            }
            snprintf(text, sizeof text, "player %d", p + 1);
            cheat_mark(text);
            ImGui::PopID();
        }
        scroll_marks();
        ImGui::EndCombo();
    }
    if (!alone) {
        cheat_mark("player");
    }
    if (ImGui::Button("Refill health")) {
        netplay_cheat_health(cheatTarget);
    }
    cheat_mark("refill");
    ImGui::SameLine();
    if (ImGui::Button("Back to checkpoint")) {
        netplay_cheat_checkpoint(cheatTarget);
    }
    cheat_mark("checkpoint");

    ImGui::SeparatorText("Level");
    ImGui::SetNextItemWidth(sc(220.0f));
    if (ImGui::BeginCombo("##level", netplay_level_name(cheatLevel), ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < NETPLAY_HOST_LEVELS; i++) {
            if (ImGui::Selectable(netplay_level_name(i), cheatLevel == i)) {
                cheatLevel = i;
            }
            snprintf(text, sizeof text, "level %d", i);
            cheat_mark(text);
        }
        scroll_marks();
        ImGui::EndCombo();
    }
    cheat_mark("level");
    ImGui::SameLine();
    if (ImGui::Button("Go")) {
        send_to_level(cheatTarget, cheatLevel);
    }
    cheat_mark("go");
    if (!alone) {
        if (ImGui::Button("To my level")) {
            int mine = netplay_player_level(netplay_me());
            if (mine >= 0 && mine < NETPLAY_HOST_LEVELS) {
                send_to_level(cheatTarget, mine);
            }
        }
        cheat_mark("mine");
        ImGui::SameLine();
    }
    if (ImGui::Button("To the hub")) {
        send_to_level(cheatTarget, -1);
    }
    cheat_mark("hub");

    /* The game's own list, with its names. A box is a cheat that stays on. A spell is each player's own: it has a
       button for on and one for off. The others act once. */
    ImGui::SeparatorText("Game");
    if (ImGui::BeginTable("list", 2, ImGuiTableFlags_SizingFixedFit)) {
        for (int i = 0; i < NETPLAY_CHEATS; i++) {
            const char *name = netplay_cheat_name(i);
            /* Three cheats do nothing online, and aren't listed: INFINITE LIVES (a death takes no life), SECRET
               CHEAT (read only when the Carnival bonus level loads, and a level starts without it) and LEVEL SELECT
               (the title menu's). */
            if (!name[0] || i == 3 || i == 21 || i == 23) {
                continue;
            }
            /* INFINITE ENERGY, OPEN PORTALS and OPEN LEVELS have their boxes at the top of the window. */
            if (i == 6 || i == 24 || i == 25) {
                continue;
            }
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            snprintf(text, sizeof text, "cheat %d", i);
            /* The player whose own cheats the row shows: the chosen one, or this player for everyone. A player in
               another level has a game that this machine doesn't run. */
            int whose = (cheatTarget < 0 ? netplay_me() : cheatTarget) & 15;
            bool there = ((v->here >> whose) & 1) != 0;
            if (i == 22) {
                /* ALL CHEATS OFF! is for this player's own level. */
                if (ImGui::Button(name)) {
                    netplay_cheat_set(i, 1, -1);
                }
                cheat_mark(text);
            } else if (i == 11 || i == 12) {
                /* A camera turn is for the chosen players. */
                ImGui::BeginDisabled(!there || !((v->player_usable[whose] >> i) & 1));
                if (ImGui::Button(name)) {
                    netplay_cheat_set(i, 1, cheatTarget);
                }
                cheat_mark(text);
                ImGui::EndDisabled();
            } else if (i >= 14 && i <= 20) {
                /* A spell is the chosen player's own. A box that is off is disabled while the game refuses the
                   spell for them. */
                bool on = (v->player_on[whose] & (1u << i)) != 0;
                ImGui::BeginDisabled(!there || (!on && !((v->player_usable[whose] >> i) & 1)));
                if (ImGui::Checkbox(name, &on)) {
                    netplay_cheat_set(i, on, cheatTarget);
                }
                cheat_mark(text);
                ImGui::EndDisabled();
            } else {
                /* A cheat of the whole level. A box that is off is disabled while the game refuses the cheat for
                   a player in the level. */
                bool on = ((v->on | v->held) & (1u << i)) != 0;
                ImGui::BeginDisabled(!on && !((v->player_usable[netplay_me() & 15] >> i) & 1));
                if (ImGui::Checkbox(name, &on)) {
                    netplay_cheat_set(i, on, -1);
                }
                cheat_mark(text);
                ImGui::EndDisabled();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    scroll_marks();
    ImGui::End();
}

/* g64coopdx: the chat. The lines come from other players: they're shown as text, never as a format. */
static char chatInput[81];

/* A test: G64_TEST_CHAT_FOCUS=FRAME opens the Chat window at that drawn frame of an online game and gives its line
   the keyboard. The test then types into it as a player would (tests/rom/startscreen.py). */
static bool chatFocus;

static void chat_window() {
    ImGui::SetNextWindowSize(sc(440, 260), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Chat", &win.chat)) {
        ImGui::End();
        return;
    }
    keep_on_screen();
    ImGui::BeginChild("lines", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), true);
    ImGui::PushTextWrapPos(0.0f);
    for (int i = 0; i < netplay_chat_count(); i++) {
        ImGui::TextUnformatted(netplay_chat_line(i));
    }
    ImGui::PopTextWrapPos();
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - sc(20.0f)) {
        ImGui::SetScrollHereY(1.0f);
    }
    scroll_marks();
    ImGui::EndChild();
    ImGui::SetNextItemWidth(-sc(60.0f));
    if (chatFocus) {
        ImGui::SetKeyboardFocusHere();
        chatFocus = false;
        if (getenv("G64_TEST_CHAT_FOCUS")) {
            plog_printf("menu test: the chat's line has the keyboard");
        }
    }
    bool entered = ImGui::InputText("##say", chatInput, sizeof(chatInput), ImGuiInputTextFlags_EnterReturnsTrue);
    /* The controller's keyboard: Start or OK sends the line. */
    entered |= pad_text(chatInput, sizeof chatInput,
                        "AaBbCcDdEeFfGgHhIiJjKkLlMmNnOoPpQqRrSsTtUuVvWwXxYyZz0123456789.,!?'-:/*_()&@#+= ");
    /* ImGui takes the A that opens the keyboard as the line's Enter. */
    entered = entered && !menu_osk_open();
    ImGui::SameLine();
    bool send = ImGui::Button("Send") || entered;
    if (send && chatInput[0]) {
        netplay_chat_send(chatInput);
        chatInput[0] = 0;
    }
    if (send) {
        /* Enter ends the typing in the line. The line gets the keyboard again in the next frame, for the next
           line of chat. Until then no text line is active: the Enter that is still down must not reach the game,
           where it is Start. */
        chatFocus = true;
        hold_back_keys();
    }
    ImGui::End();
}

/* g64coopdx: the chat key's line. Y opens it over the picture with the keyboard; Enter sends the line and closes it,
   and Escape closes it. The Chat window has the lines. */
static void quick_chat_window() {
    ImVec2 size = ImGui::GetIO().DisplaySize;
    /* Below the game's chat lines, whose place is a share of the picture's height, and inside the picture. */
    float tall = ImGui::GetFrameHeight() + ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().WindowPadding.y * 2.0f;
    float y = size.y * 5.0f / 6.0f;
    ImGui::SetNextWindowPos(ImVec2(sc(20.0f), y > size.y - tall ? size.y - tall : y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(size.x * 0.6f < sc(300.0f) ? sc(300.0f) : size.x * 0.6f, 0.0f), ImGuiCond_Always);
    if (!ImGui::Begin("Chat##quick", NULL, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-1.0f);
    if (!quickFocused) {
        ImGui::SetKeyboardFocusHere();
        quickFocused = true;
    }
    if (ImGui::InputText("##quicksay", chatInput, sizeof(chatInput), ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (chatInput[0]) {
            netplay_chat_send(chatInput);
            chatInput[0] = 0;
        }
        set_open(false);
    }
    ImGui::End();
}

/* g64coopdx: where player p's name tag goes in the window: its text, and its top left and bottom right corners in
   pixels. False when p has no name tag, or it is off the picture. */
static bool name_tag_place(const GfxSceneView *view, ImVec2 size, int p, char *text, int textSize, ImVec2 *at,
                           ImVec2 *end) {
    float x, y, z, sx, sy, depth;
    if (!netplay_tag(p, &x, &y, &z) || !netplay_player_present(p)) {
        return false;
    }
    /* Just above the glove: its place is about its middle. */
    if (!gfx_scene_project(view, x, y + 22.0f, z, &sx, &sy, &depth)) {
        return false;
    }
    if (sx < view->frameX || sx > view->frameX + view->frameW || sy < view->frameY || sy > view->frameY + view->frameH) {
        return false;
    }
    snprintf(text, (size_t)textSize, "%s", netplay_display_name(p));
    ImVec2 box = ImGui::CalcTextSize(text);
    *at = ImVec2(sx * size.x - box.x * 0.5f, sy * size.y - box.y);
    *end = ImVec2(at->x + box.x, at->y + box.y);
    return true;
}

/* g64coopdx: each other player's name over their glove, where the last drawn picture has it. It changes nothing in
   the game. */
static void draw_name_tags() {
    GfxSceneView view;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList *list = ImGui::GetBackgroundDrawList();

    if (!gfx_scene_view(&view)) {
        return;
    }
    for (int p = 0; p < netplay_players(); p++) {
        char text[24];
        ImVec2 at, end;
        if (!name_tag_place(&view, size, p, text, (int)sizeof(text), &at, &end)) {
            continue;
        }
        list->AddRectFilled(ImVec2(at.x - sc(3.0f), at.y - sc(1.0f)), ImVec2(end.x + sc(3.0f), end.y + sc(1.0f)),
                            IM_COL32(0, 0, 0, 140), sc(3.0f));
        list->AddText(at, IM_COL32(255, 255, 255, 255), text);
    }
}

/* The font at 720 lines' size, for the parts with a scale of their own. */
static ImFont *plainFont;

/* The look at 720 lines for as long as it lives: the Forge's panel and practice's HUD grow by a scale of their own. */
struct PlainLook {
    ImGuiStyle style = ImGui::GetStyle();
    float scale = uiScale;
    PlainLook() {
        ImGui::GetStyle() = baseStyle;
        uiScale = 1.0f;
        ImGui::PushFont(plainFont);
    }
    ~PlainLook() {
        ImGui::PopFont();
        uiScale = scale;
        ImGui::GetStyle() = style;
    }
};

/* g64coopdx: the font of the texts over the balls: ImGui's own font, made at five times its size (menu_init). */
static ImFont *ballFont;

/* g64coopdx: the text that a level pack's script shows over a player's ball (game.ball_text), such as a countdown,
   where the last drawn picture has the ball. Large, yellow, with a dark outline. It changes nothing in the game. */
/* An Archipelago run's notice (src/archipelago/apclient.h): the item that came and who sent it, at the top of the
   picture, in the ball texts' font with their outline. */
static void draw_ap_notice() {
    char text[80];
    float alpha;
    static char logged[80];
    if (!g64_launcher_ap() || !ap_client_notice(text, (int)sizeof text, &alpha)) {
        return;
    }
    /* The log names each notice once (tests). */
    if (strcmp(text, logged) != 0) {
        snprintf(logged, sizeof logged, "%s", text);
        printf("archipelago notice: %s\n", text);
        fflush(stdout);
    }
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList *list = ImGui::GetForegroundDrawList();
    ImFont *font = ballFont != NULL ? ballFont : ImGui::GetFont();
    float px = size.y / 1080.0f * 56.0f;
    px = px < 28.0f ? 28.0f : px;
    float edge = px / 16.0f < 1.5f ? 1.5f : px / 16.0f;
    ImVec2 textSize = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    if (textSize.x > size.x - 2.0f * px) {
        px *= (size.x - 2.0f * px) / textSize.x;
        textSize = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    }
    ImVec2 at = ImVec2((size.x - textSize.x) * 0.5f, size.y * 0.12f);
    int a = (int)(alpha * 255.0f);
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (dx || dy) {
                list->AddText(font, px, ImVec2(at.x + dx * edge, at.y + dy * edge), IM_COL32(40, 20, 0, a), text);
            }
        }
    }
    list->AddText(font, px, at, IM_COL32(255, 225, 40, a), text);
}

/* An Archipelago run's status, as icons and numbers only (docs/archipelago.md, "In the game"):
   - a crossed ring in the top right corner while the connection is lost (gray, it blinks) or the room no longer takes
     the run (red);
   - in the hub, a padlock over each portal whose key is missing;
   - while the game's pause menu is open, a strip at the top: the six worlds' keys in the hub's order, under each the
     keys of its three doors when the run has door keys, then a crystal with the crystals held and needed, and a star
     for the garib locate spell. A dark icon is one the player doesn't hold. */
extern "C" {
typedef struct {
    unsigned worldKeys, doorKeys;
    int doorKeysOn, crystals, placed, needed, locateSpell, paused, inHub;
    int portalThere[6], portalShut[6];
    float portal[6][3];
} G64ApHud;
int G64ApHudInfo(G64ApHud *out);
}

static void ap_key_icon(ImDrawList *list, ImVec2 at, float s, ImU32 col) {
    /* A key: a ring, a stem to the right and two teeth. */
    list->AddCircle(ImVec2(at.x - s * 0.25f, at.y), s * 0.2f, col, 16, s * 0.1f);
    list->AddLine(ImVec2(at.x - s * 0.05f, at.y), ImVec2(at.x + s * 0.45f, at.y), col, s * 0.1f);
    list->AddLine(ImVec2(at.x + s * 0.25f, at.y), ImVec2(at.x + s * 0.25f, at.y + s * 0.18f), col, s * 0.1f);
    list->AddLine(ImVec2(at.x + s * 0.42f, at.y), ImVec2(at.x + s * 0.42f, at.y + s * 0.18f), col, s * 0.1f);
}

static void ap_lock_icon(ImDrawList *list, ImVec2 at, float s, ImU32 col, ImU32 edge) {
    /* A padlock: a body and a shackle. */
    list->PathArcTo(ImVec2(at.x, at.y - s * 0.1f), s * 0.22f, 3.14159f, 6.28318f, 12);
    list->PathStroke(edge, 0, s * 0.2f);
    list->PathArcTo(ImVec2(at.x, at.y - s * 0.1f), s * 0.22f, 3.14159f, 6.28318f, 12);
    list->PathStroke(col, 0, s * 0.1f);
    list->AddRectFilled(ImVec2(at.x - s * 0.36f, at.y - s * 0.14f), ImVec2(at.x + s * 0.36f, at.y + s * 0.44f), edge, s * 0.08f);
    list->AddRectFilled(ImVec2(at.x - s * 0.3f, at.y - s * 0.08f), ImVec2(at.x + s * 0.3f, at.y + s * 0.38f), col, s * 0.06f);
}

static bool ap_status_shows(const G64ApHud *hud, bool have) {
    int status = ap_client_status();
    if (status == AP_CLIENT_AWAY || status == AP_CLIENT_GONE) {
        return true;
    }
    if (!have) {
        return false;
    }
    if (hud->paused) {
        return true;
    }
    for (int p = 0; p < 6 && hud->inHub; p++) {
        if (hud->portalThere[p] && hud->portalShut[p]) {
            return true;
        }
    }
    /* A crystal that waits to be placed in the cave. */
    return hud->inHub && hud->crystals > hud->placed;
}

static void draw_ap_status() {
    G64ApHud hud;
    if (!g64_launcher_ap()) {
        return;
    }
    bool have = G64ApHudInfo(&hud) != 0;
    if (!ap_status_shows(&hud, have)) {
        return;
    }
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList *list = ImGui::GetForegroundDrawList();
    float u = size.y / 1080.0f * 64.0f;
    u = u < 28.0f ? 28.0f : u;
    int status = ap_client_status();
    static int logged = -1;
    int state = (status == AP_CLIENT_GONE ? 2 : status == AP_CLIENT_AWAY ? 1 : 0) | (have && hud.paused ? 4 : 0);
    if (state != logged) {
        /* The log names each change once (tests). */
        logged = state;
        printf("archipelago status: link %s%s\n", (state & 3) == 2 ? "gone" : (state & 3) == 1 ? "away" : "up",
               (state & 4) ? ", items shown" : "");
        fflush(stdout);
    }
    if (status == AP_CLIENT_AWAY || status == AP_CLIENT_GONE) {
        /* The crossed ring. Away blinks about once a second. */
        bool gone = status == AP_CLIENT_GONE;
        int a = gone ? 255 : (SDL_GetTicks() / 500) % 2 ? 235 : 110;
        ImVec2 at = ImVec2(size.x - u * 0.9f, u * 0.9f);
        ImU32 col = gone ? IM_COL32(235, 50, 40, a) : IM_COL32(200, 200, 200, a);
        list->AddCircle(at, u * 0.42f, IM_COL32(20, 20, 20, a), 24, u * 0.2f);
        list->AddCircle(at, u * 0.42f, col, 24, u * 0.11f);
        list->AddLine(ImVec2(at.x - u * 0.3f, at.y + u * 0.3f), ImVec2(at.x + u * 0.3f, at.y - u * 0.3f), col, u * 0.11f);
    }
    if (!have) {
        return;
    }
    if (hud.inHub && !hud.paused) {
        GfxSceneView view;
        if (gfx_scene_view(&view)) {
            for (int p = 0; p < 6; p++) {
                float sx, sy, depth;
                if (!hud.portalThere[p] || !hud.portalShut[p] ||
                    !gfx_scene_project(&view, hud.portal[p][0], hud.portal[p][1] + 60.0f, hud.portal[p][2], &sx, &sy,
                                       &depth)) {
                    continue;
                }
                if (sx < view.frameX || sx > view.frameX + view.frameW || sy < view.frameY ||
                    sy > view.frameY + view.frameH) {
                    continue;
                }
                ap_lock_icon(list, ImVec2(sx * size.x, sy * size.y), u * 0.8f, IM_COL32(235, 200, 60, 255),
                             IM_COL32(40, 25, 0, 255));
            }
        }
    }
    if (hud.inHub && !hud.paused && hud.crystals > hud.placed) {
        /* In the hub, a crystal in the top left corner while one waits to be placed in the cave, with their number. */
        ImFont *font = ballFont != NULL ? ballFont : ImGui::GetFont();
        ImVec2 at = ImVec2(u * 0.9f, u * 0.9f);
        char count[8];
        list->AddQuadFilled(ImVec2(at.x, at.y - u * 0.42f), ImVec2(at.x + u * 0.28f, at.y), ImVec2(at.x, at.y + u * 0.42f),
                            ImVec2(at.x - u * 0.28f, at.y), IM_COL32(120, 220, 255, 255));
        list->AddQuad(ImVec2(at.x, at.y - u * 0.42f), ImVec2(at.x + u * 0.28f, at.y), ImVec2(at.x, at.y + u * 0.42f),
                      ImVec2(at.x - u * 0.28f, at.y), IM_COL32(20, 40, 70, 255), u * 0.06f);
        snprintf(count, sizeof count, "%d", hud.crystals - hud.placed);
        list->AddText(font, u * 0.75f, ImVec2(at.x + u * 0.42f, at.y - u * 0.4f), IM_COL32(255, 255, 255, 255), count);
    }
    if (hud.paused) {
        ImFont *font = ballFont != NULL ? ballFont : ImGui::GetFont();
        ImU32 lit = IM_COL32(255, 225, 40, 255), dark = IM_COL32(70, 70, 80, 255);
        float step = u * 1.25f, width = step * 6 + u * 4.2f, left = (size.x - width) * 0.5f, top = u * 0.45f;
        float height = hud.doorKeysOn ? u * 1.75f : u * 1.15f;
        list->AddRectFilled(ImVec2(left - u * 0.3f, top - u * 0.1f), ImVec2(left + width + u * 0.3f, top + height),
                            IM_COL32(10, 10, 20, 170), u * 0.25f);
        for (int w = 0; w < 6; w++) {
            ImVec2 at = ImVec2(left + step * (w + 0.5f), top + u * 0.5f);
            ap_key_icon(list, at, u, (hud.worldKeys >> w & 1) ? lit : dark);
            for (int k = 0; k < 3 && hud.doorKeysOn; k++) {
                /* The world's level 2, level 3 and boss doors, as three small keys. */
                ap_key_icon(list, ImVec2(at.x + (k - 1) * u * 0.38f, top + u * 1.3f), u * 0.36f,
                            (hud.doorKeys >> (w * 3 + k) & 1) ? lit : dark);
            }
        }
        {
            /* The crystal, then the crystals held and the crystals the goal needs. */
            ImVec2 at = ImVec2(left + step * 6 + u * 0.55f, top + u * 0.5f);
            char count[16];
            ImU32 blue = IM_COL32(120, 220, 255, 255);
            list->AddQuadFilled(ImVec2(at.x, at.y - u * 0.42f), ImVec2(at.x + u * 0.28f, at.y), ImVec2(at.x, at.y + u * 0.42f),
                                ImVec2(at.x - u * 0.28f, at.y), blue);
            list->AddQuad(ImVec2(at.x, at.y - u * 0.42f), ImVec2(at.x + u * 0.28f, at.y), ImVec2(at.x, at.y + u * 0.42f),
                          ImVec2(at.x - u * 0.28f, at.y), IM_COL32(20, 40, 70, 255), u * 0.06f);
            snprintf(count, sizeof count, "%d/%d", hud.crystals > hud.placed ? hud.crystals : hud.placed, hud.needed);
            /* The count is yellow once the cave holds the crystals the goal needs. */
            list->AddText(font, u * 0.75f, ImVec2(at.x + u * 0.45f, at.y - u * 0.4f),
                          hud.placed >= hud.needed ? lit : IM_COL32(255, 255, 255, 255), count);
        }
        {
            /* The star: the garib locate spell. */
            ImVec2 at = ImVec2(left + step * 6 + u * 3.55f, top + u * 0.5f);
            ImU32 col = hud.locateSpell ? lit : dark;
            for (int i = 0; i < 5; i++) {
                float a0 = -1.5708f + i * 1.25664f, a1 = a0 + 2.51327f;
                list->AddLine(ImVec2(at.x + cosf(a0) * u * 0.42f, at.y + sinf(a0) * u * 0.42f),
                              ImVec2(at.x + cosf(a1) * u * 0.42f, at.y + sinf(a1) * u * 0.42f), col, u * 0.09f);
            }
        }
    }
}

/* The Esc menu's Practice (the Game menu of Singleplayer's one-player sessions): the pause menu's tools for the
   mouse. Step keeps the menu open: each click runs one frame. */
static void practice_menu() {
    static const char *const slots[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
    static const char *const slows[] = {"Off", "1/2", "1/3", "1/4"};
    if (ImGui::MenuItem("Save state")) {
        netplay_practice_save();
    }
    if (ImGui::MenuItem("Load state", NULL, false, netplay_practice_can_load() != 0)) {
        netplay_practice_load();
    }
    if (ImGui::BeginMenu("Slot")) {
        for (int k = 0; k < NETPLAY_PRACTICE_SLOTS; k++) {
            if (ImGui::MenuItem(slots[k], netplay_practice_slot_level(k) >= 0 ? "*" : NULL,
                                k == netplay_practice_slot())) {
                netplay_practice_set_slot(k);
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Reset level")) {
        netplay_practice_reset();
    }
    if (ImGui::MenuItem("Frame advance", NULL, netplay_practice_paused() != 0)) {
        netplay_practice_set_paused(!netplay_practice_paused());
    }
    if (ImGui::Selectable("Step", false,
                          ImGuiSelectableFlags_DontClosePopups |
                              (netplay_practice_paused() ? 0 : ImGuiSelectableFlags_Disabled))) {
        netplay_practice_step();
    }
    if (ImGui::BeginMenu("Slow motion")) {
        for (int k = 1; k <= 4; k++) {
            if (ImGui::MenuItem(slows[k - 1], NULL, netplay_practice_slow() == k)) {
                netplay_practice_set_slow(k);
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("HUD", NULL, netplay_practice_hud() != 0)) {
        netplay_practice_set_hud(!netplay_practice_hud());
    }
    /* Milestone 10. */
    ImGui::Separator();
    if (ImGui::MenuItem("Ghost", NULL, netplay_practice_ghost_on() != 0)) {
        netplay_practice_set_ghost(!netplay_practice_ghost_on());
    }
    if (ImGui::BeginMenu("Random numbers")) {
        static const char *const rules[] = {"Normal", "Hold", "Level start"};
        for (int k = 0; k < 3; k++) {
            if (ImGui::MenuItem(rules[k], NULL, netplay_practice_rng_mode() == k)) {
                netplay_practice_rng(k);
            }
        }
        if (ImGui::Selectable("One call", false, ImGuiSelectableFlags_DontClosePopups)) {
            netplay_practice_rng(G64_RNG_DO_STEP);
        }
        ImGui::EndMenu();
    }
    ImGui::MenuItem("Inspect", NULL, &win.inspect);
    ImGui::MenuItem("Save file", NULL, &win.saveFile);
    if (ImGui::MenuItem("Trainers", NULL, netplay_practice_trainers_on() != 0)) {
        netplay_practice_set_trainers(!netplay_practice_trainers_on());
    }
}

/* Practice's save editor (milestone 10): solo's save file, its levels and its all-garib marks, five a world (three
   levels, the boss and the bonus level). The window's copy changes until Save writes it. */
static struct {
    int file;           /* 0 to 5; -1 before the first look */
    unsigned levels, garibs;
    int writable;
    netplay_save_file files[NETPLAY_SAVE_FILES];
} saveEdit = {-1, 0, 0, 0, {}};

/* Reads the file from the disk: on the window's first look, a file's pick and after Save. */
static void save_edit_load(int file) {
    unsigned levels, garibs;
    netplay_save_files(saveEdit.files);
    saveEdit.file = file;
    saveEdit.writable = netplay_save_bits(file, &levels, &garibs);
    saveEdit.levels = levels;
    saveEdit.garibs = garibs;
}

static void save_file_window() {
    static const char *const worlds[] = {"Atlantis", "Carnival", "Pirates", "Prehistoric", "Fortress of Fear",
                                                "Out of This World"};
    static const char *const parts[] = {"1", "2", "3", "Boss", "Bonus"};
    const netplay_save_file *files = saveEdit.files;
    if (saveEdit.file < 0) {
        save_edit_load(0);
    }
    fit_next_window();
    if (!ImGui::Begin("Save file", &win.saveFile, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    place_at_right("Save file");
    for (int i = 0; i < NETPLAY_SAVE_FILES; i++) {
        char label[24];
        snprintf(label, sizeof label, "%d %s", i + 1, files[i].used ? files[i].name : "-");
        if (i > 0) {
            ImGui::SameLine();
        }
        if (ImGui::RadioButton(label, saveEdit.file == i)) {
            save_edit_load(i);
        }
    }
    ImGui::BeginDisabled(!saveEdit.writable);
    for (int g = 0; g < 2; g++) {
        unsigned *bits = g == 0 ? &saveEdit.levels : &saveEdit.garibs;
        ImGui::SeparatorText(g == 0 ? "Levels" : "Garibs");
        ImGui::PushID(g);
        if (ImGui::BeginTable("bits", 6, ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("");
            for (int k = 0; k < 5; k++) {
                ImGui::TableSetupColumn(parts[k]);
            }
            ImGui::TableHeadersRow();
            for (int w = 0; w < 6; w++) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(worlds[w]);
                for (int k = 0; k < 5; k++) {
                    unsigned bit = 1u << (w * 5 + k);
                    bool on = (*bits & bit) != 0;
                    ImGui::TableNextColumn();
                    ImGui::PushID(w * 5 + k);
                    if (ImGui::Checkbox("##bit", &on)) {
                        *bits = on ? *bits | bit : *bits & ~bit;
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
        ImGui::PopID();
    }
    if (ImGui::Button("Save")) {
        netplay_save_put(saveEdit.file, saveEdit.levels, saveEdit.garibs);
        save_edit_load(saveEdit.file);
    }
    ImGui::EndDisabled();
    scroll_marks();
    ImGui::End();
}

/* Practice's Inspect (milestone 10): the glove, the ball, the camera, the random numbers and the actors nearest the
   glove, as the frame drawn last had them. Labels and numbers only. */
static void inspect_window() {
    G64Inspect in;
    /* The first time, at the picture's left edge, below the menu's bar. The window's width is known only after its
       first frame: a place measured from the right edge would leave it partly outside. */
    ImGui::SetNextWindowPos(ImVec2(sc(10.0f), ImGui::GetFrameHeight() + sc(6.0f)), ImGuiCond_FirstUseEver);
    fit_next_window();
    if (!ImGui::Begin("Inspect", &win.inspect, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    keep_on_screen();
    if (netplay_practice_inspect(&in)) {
        static const char *const rules[] = {"Normal", "Hold", "Level start"};
        ImGui::Text("Level %d  Time %d  Frame %d", in.level, in.levelFrames, in.framesRun);
        ImGui::SeparatorText("Glove");
        ImGui::Text("Pos %.2f %.2f %.2f", in.glove.pos[0], in.glove.pos[1], in.glove.pos[2]);
        ImGui::Text("Vel %.3f %.3f %.3f", in.glove.vel[0], in.glove.vel[1], in.glove.vel[2]);
        ImGui::Text("Action %d  Time %d  Lock %d  Ground %d", in.glove.action, in.glove.actionTime, in.glove.lock,
                    in.glove.onGround);
        ImGui::Text("Health %d  Lives %d  Garibs %d", in.glove.health, in.glove.lives, in.glove.garibs);
        ImGui::SeparatorText("Ball");
        ImGui::Text("Pos %.2f %.2f %.2f", in.ball.pos[0], in.ball.pos[1], in.ball.pos[2]);
        ImGui::Text("Vel %.3f %.3f %.3f", in.ball.vel[0], in.ball.vel[1], in.ball.vel[2]);
        ImGui::Text("Form %d  Ground %d  Held %d", in.ball.form, in.ball.onGround, in.ball.held);
        ImGui::SeparatorText("Camera");
        ImGui::Text("Pos %.2f %.2f %.2f", in.camera[0], in.camera[1], in.camera[2]);
        ImGui::Text("Focus %.2f %.2f %.2f", in.focus[0], in.focus[1], in.focus[2]);
        ImGui::Text("Angle %.3f", in.cameraAngle);
        ImGui::SeparatorText("Random numbers");
        ImGui::Text("Seed %08X  Calls %u", in.seed, in.calls);
        ImGui::Text("Rule %s  %08X", in.rngMode >= 0 && in.rngMode < 3 ? rules[in.rngMode] : "?", in.rngSeed);
        ImGui::SeparatorText("Actors");
        ImGui::Text("Count %d", in.actors);
        if (ImGui::BeginTable("actors", 5, ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("Type");
            ImGui::TableSetupColumn("Mode");
            ImGui::TableSetupColumn("Hits");
            ImGui::TableSetupColumn("Pos");
            ImGui::TableSetupColumn("Dist");
            ImGui::TableHeadersRow();
            for (int k = 0; k < in.actorCount; k++) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d", in.actor[k].type);
                ImGui::TableNextColumn();
                ImGui::Text("%d", in.actor[k].mode);
                ImGui::TableNextColumn();
                ImGui::Text("%d", in.actor[k].hits);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f %.1f %.1f", in.actor[k].pos[0], in.actor[k].pos[1], in.actor[k].pos[2]);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", in.actor[k].distance);
            }
            ImGui::EndTable();
        }
        {
            /* A test: G64_TEST_PRACTICE_LOG says once that the window shows the game's state. */
            static bool told;
            if (!told && getenv("G64_TEST_PRACTICE_LOG")) {
                told = true;
                plog_printf("practice: inspect shows level %d, %d actors, seed %08x", in.level, in.actors, in.seed);
            }
        }
    }
    scroll_marks();
    ImGui::End();
}

/* Practice's ghost (milestone 10): the best run's glove at this frame, a see-through glove drawn over the picture.
   Only this machine's picture changes: the game's memory doesn't. */
static void draw_practice_ghost() {
    GfxSceneView view;
    float pos[3], sx, sy, depth, tx, ty, tdepth;
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    if (!netplay_practice_ghost(pos) || !gfx_scene_view(&view) ||
        !gfx_scene_project(&view, pos[0], pos[1], pos[2], &sx, &sy, &depth) ||
        !gfx_scene_project(&view, pos[0], pos[1] + 12.0f, pos[2], &tx, &ty, &tdepth)) {
        return;
    }
    /* The places are parts of the window's size: off the picture, no ghost. */
    if (sx < view.frameX || sx > view.frameX + view.frameW || sy < view.frameY || sy > view.frameY + view.frameH) {
        return;
    }
    ImVec2 size = ImGui::GetIO().DisplaySize;
    sx *= size.x;
    sy *= size.y;
    ty *= size.y;
    /* The glove's size on the screen: 12 units up from its middle. */
    float u = fabsf(sy - ty);
    if (getenv("G64_TEST_PRACTICE_LOG")) {
        static int told;
        if (!told) {
            told = 1;
            plog_printf("practice: the ghost draws at %.0f %.0f, size %.0f, in %.0fx%.0f", sx, sy, u, size.x, size.y);
        }
    }
    if (u < 4.0f || u > 400.0f) {
        return;
    }
    ImU32 fill = IM_COL32(200, 230, 255, 90), edge = IM_COL32(255, 255, 255, 150);
    ImVec2 palm(sx, sy + u * 0.2f);
    list->AddEllipseFilled(palm, u * 0.75f, u * 0.8f, fill);
    list->AddEllipse(palm, u * 0.75f, u * 0.8f, edge, 0.0f, 0, 1.5f);
    /* Three fingers up and a thumb to the side. */
    for (int k = 0; k < 3; k++) {
        ImVec2 at(sx + (k - 1) * u * 0.48f, sy - u * 0.75f);
        list->AddEllipseFilled(at, u * 0.22f, u * 0.5f, fill);
        list->AddEllipse(at, u * 0.22f, u * 0.5f, edge, 0.0f, 0, 1.5f);
    }
    ImVec2 thumb(sx - u * 0.9f, sy + u * 0.05f);
    list->AddEllipseFilled(thumb, u * 0.4f, u * 0.2f, fill, -0.6f);
    list->AddEllipse(thumb, u * 0.4f, u * 0.2f, edge, -0.6f, 0, 1.5f);
}

/* The box of the N64's screen in the game's picture: 4:3, as large as fits. Gives its top left corner, and returns the
   window's pixels for each of its 320 by 240 points. */
static float practice_box(float *ox, float *oy) {
    GfxSceneView view;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float fx = 0.0f, fy = 0.0f, fw = size.x, fh = size.y;
    if (gfx_scene_view(&view) && view.frameW > 0 && view.frameH > 0) {
        fx = view.frameX * size.x;
        fy = view.frameY * size.y;
        fw = view.frameW * size.x;
        fh = view.frameH * size.y;
    }
    float bw = fw, bh = fw * 3.0f / 4.0f;
    if (bh > fh) {
        bh = fh;
        bw = fh * 4.0f / 3.0f;
    }
    *ox = fx + (fw - bw) * 0.5f;
    *oy = fy + (fh - bh) * 0.5f;
    return bw / 320.0f;
}

/* Practice's HUD (docs/console-faithful.md, milestone 8): the in-game timer, the level's frames, the glove's place
   and speed, the controller the game got, and frame advance, slow motion and the slot. Top left, over the picture.
   Labels only. */
/* g64coopdx: the practice menu, its HUD and its message (milestone 11, src/client/prtools.h). netplay.c gives a
   list of rectangles and lines of text on a 320 by 240 screen; it is drawn here in a 4:3 box in the middle of the
   game's picture, with the practice ROM's 5 by 7 font as runs of pixels. Nothing here changes the game. */
static void draw_practice_menu() {
    static pr_draw d;
    float ox, oy, s;
    if (!netplay_practice_draw(&d) || d.count == 0) {
        return;
    }
    s = practice_box(&ox, &oy);
    /* Under the Esc menu's windows. */
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    for (int i = 0; i < d.count; i++) {
        const pr_draw_item *it = &d.item[i];
        unsigned c = it->rgba;
        ImU32 col = IM_COL32(c >> 24, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
        if (!it->text) {
            list->AddRectFilled(ImVec2(ox + it->x0 * s, oy + it->y0 * s), ImVec2(ox + it->x1 * s, oy + it->y1 * s),
                                col);
            continue;
        }
        for (int pass = it->shadow ? 0 : 1; pass < 2; pass++) {
            ImU32 pc = pass == 0 ? IM_COL32(0, 0, 0, c & 0xFF) : col;
            int x = it->x0 + (pass == 0 ? 1 : 0), y = it->y0 + (pass == 0 ? 1 : 0);
            for (const char *p = it->s; *p; p++, x += PR_TEXT_ADVANCE) {
                int ch = (unsigned char)*p;
                if (ch < PR_FONT_FIRST || ch >= PR_FONT_FIRST + PR_FONT_COUNT) {
                    ch = '?';
                }
                const uint8_t *g = pr_font[ch - PR_FONT_FIRST];
                for (int row = 0; row < PR_FONT_HEIGHT; row++) {
                    /* Bit 4 is the left pixel: each run of set bits is one rectangle. */
                    for (int bit = 4; bit >= 0;) {
                        if (!((g[row] >> bit) & 1)) {
                            bit--;
                            continue;
                        }
                        int start = 4 - bit;
                        while (bit >= 0 && ((g[row] >> bit) & 1)) {
                            bit--;
                        }
                        int end = 4 - bit;
                        list->AddRectFilled(ImVec2(ox + (x + start) * s, oy + (y + row) * s),
                                            ImVec2(ox + (x + end) * s, oy + (y + row + 1) * s), pc);
                    }
                }
            }
        }
    }
}

static void draw_practice_hud() {
    netplay_practice_info info;
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    ImFont *font = ImGui::GetFont();
    float px = ImGui::GetIO().DisplaySize.y / 1080.0f * 30.0f;
    char lines[12][96];
    int n = 0;
    if (!netplay_practice_read(&info)) {
        return;
    }
    px = px < 14.0f ? 14.0f : px;
    {
        int t = info.levelFrames, minutes = t / 1200, seconds = t / 20 % 60, hundredths = t % 20 * 5;
        snprintf(lines[n++], sizeof lines[0], "TIME %d:%02d.%02d  %d", minutes, seconds, hundredths, t);
    }
    snprintf(lines[n++], sizeof lines[0], "FRAME %d", info.framesRun);
    snprintf(lines[n++], sizeof lines[0], "POS %.1f %.1f %.1f", info.pos[0], info.pos[1], info.pos[2]);
    snprintf(lines[n++], sizeof lines[0], "SPEED %.2f  Y %.2f",
             sqrtf(info.vel[0] * info.vel[0] + info.vel[2] * info.vel[2]), info.vel[1]);
    {
        /* The buttons the game got this frame, in the N64's order, then the stick. */
        static const struct {
            unsigned bit;
            const char *name;
        } names[] = {{0x8000, "A"},    {0x4000, "B"},     {0x2000, "Z"},     {0x0020, "L"},     {0x0010, "R"},
                     {0x0008, "CU"},   {0x0004, "CD"},    {0x0002, "CL"},    {0x0001, "CR"},    {0x0800, "DU"},
                     {0x0400, "DD"},   {0x0200, "DL"},    {0x0100, "DR"}};
        size_t len = 0;
        len += (size_t)snprintf(lines[n], sizeof lines[0], "IN");
        for (size_t k = 0; k < sizeof names / sizeof names[0] && len < sizeof lines[0]; k++) {
            if (info.buttons & names[k].bit) {
                len += (size_t)snprintf(lines[n] + len, sizeof lines[0] - len, " %s", names[k].name);
            }
        }
        if (len < sizeof lines[0]) {
            snprintf(lines[n] + len, sizeof lines[0] - len, "  %d %d", info.stickX, info.stickY);
        }
        n++;
    }
    {
        char slow[16] = "";
        if (netplay_practice_slow() > 1) {
            snprintf(slow, sizeof slow, "  1/%d", netplay_practice_slow());
        }
        snprintf(lines[n++], sizeof lines[0], "SLOT %d%s%s%s", netplay_practice_slot() + 1,
                 netplay_practice_slot_level(netplay_practice_slot()) >= 0 ? " *" : "",
                 netplay_practice_paused() ? "  FRAME ADVANCE" : "", slow);
    }
    /* Milestone 10: the lag counter, the random numbers, the level's best time and the last level's end. */
    snprintf(lines[n++], sizeof lines[0], "LAG %d", info.lag);
    snprintf(lines[n++], sizeof lines[0], "RNG %08X  %u%s", info.rngSeed, info.rngCalls,
             info.rngMode == G64_RNG_LOCK ? "  HOLD" : info.rngMode == G64_RNG_START ? "  LEVEL START" : "");
    if (info.best > 0) {
        int t = info.best;
        snprintf(lines[n++], sizeof lines[0], "BEST %d:%02d.%02d", t / 1200, t / 20 % 60, t % 20 * 5);
    } else {
        snprintf(lines[n++], sizeof lines[0], "BEST -");
    }
    if (info.lastLevel >= 0) {
        int t = info.last;
        snprintf(lines[n++], sizeof lines[0], "LAST %d:%02d.%02d%s", t / 1200, t / 20 % 60, t % 20 * 5,
                 info.lastBest ? "  NEW BEST" : info.lastModified ? "  MODIFIED" : "");
    }
    if (info.modified) {
        snprintf(lines[n++], sizeof lines[0], "MODIFIED");
    }
    /* Below the game's counters at the top, on a dark panel. */
    float top = ImGui::GetIO().DisplaySize.y * 0.2f, wide = 0.0f;
    for (int i = 0; i < n; i++) {
        float w = font->CalcTextSizeA(px, FLT_MAX, 0.0f, lines[i]).x;
        wide = w > wide ? w : wide;
    }
    list->AddRectFilled(ImVec2(px * 0.3f, top - px * 0.3f),
                        ImVec2(px * 0.9f + wide, top + (float)n * px * 1.1f + px * 0.2f), IM_COL32(0, 0, 0, 150),
                        px * 0.2f);
    for (int i = 0; i < n; i++) {
        ImVec2 at = ImVec2(px * 0.6f, top + (float)i * px * 1.1f);
        list->AddText(font, px, at, IM_COL32(255, 255, 255, 255), lines[i]);
    }
}

/* Practice's trainers (milestone 10): the L mash and the MBZ-L, top right, below the game's counters. Labels and
   numbers only. A line under way shows its count; a finished one, its result. */
static void draw_practice_trainers() {
    G64TrainerView v;
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    ImFont *font = ImGui::GetFont();
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float px = size.y / 1080.0f * 30.0f;
    char lines[3][96];
    if (!netplay_practice_trainers(&v)) {
        return;
    }
    px = px < 14.0f ? 14.0f : px;
    {
        static const char *const grades[] = {"SLOPPY", "OK", "GOOD"};
        const G64MashRun *r = v.mashing ? &v.mash : &v.mashLast;
        if (!v.mashing && v.mashRuns == 0) {
            snprintf(lines[0], sizeof lines[0], "L MASH -");
        } else {
            snprintf(lines[0], sizeof lines[0], "L MASH %d  %d  %.1f%s%s", r->presses, r->onTime,
                     v.mashing ? r->speed : r->peak, v.mashing ? "" : "  ", v.mashing ? "" : grades[G64MashGrade(r)]);
        }
    }
    {
        const G64MbzTry *t = &v.mbzLast;
        char verdict[24];
        int d = G64MbzVerdict(t);
        if (d == 100) {
            snprintf(verdict, sizeof verdict, "NO AIM");
        } else if (d == 101) {
            snprintf(verdict, sizeof verdict, "NO Z");
        } else if (d == 102) {
            snprintf(verdict, sizeof verdict, "NO L");
        } else if (d == 0) {
            snprintf(verdict, sizeof verdict, "ON TIME");
        } else {
            snprintf(verdict, sizeof verdict, "%s %d", d < 0 ? "EARLY" : "LATE", d < 0 ? -d : d);
        }
        if (v.mbzOn) {
            snprintf(lines[1], sizeof lines[1], "MBZ-L %c  %d", v.mbz.start, v.mbzFrame);
        } else if (v.mbzTries == 0) {
            snprintf(lines[1], sizeof lines[1], "MBZ-L -");
        } else {
            snprintf(lines[1], sizeof lines[1], "MBZ-L %c  %.1f  %.1f  %s", t->start, t->before, t->peak, verdict);
        }
    }
    {
        /* Line keeper (milestone 13): the C button that keeps the walk on its line, the view's turn off it in
           degrees, the C taps of the last 20 frames and the drift. A finished walk shows its drift. */
        float off = v.lineCross < 0.0f ? -v.lineCross : v.lineCross;
        if (v.lineLive) {
            snprintf(lines[2], sizeof lines[2], "LINE %s  %+.1f  C %d  OFF %.1f %s",
                     v.lineAdvice == 1 ? "C-RIGHT" : v.lineAdvice == 2 ? "C-LEFT" : "OK", v.lineErr * 57.29578f,
                     v.lineShare, off, v.lineCross < 0.0f ? "L" : "R");
        } else if (v.lineWalks > 0) {
            float last = v.lineLastCross < 0.0f ? -v.lineLastCross : v.lineLastCross;
            snprintf(lines[2], sizeof lines[2], "LINE %dF OFF %.1f %s", v.lineLastFrames, last,
                     v.lineLastCross < 0.0f ? "L" : "R");
        } else {
            snprintf(lines[2], sizeof lines[2], "LINE -");
        }
    }
    {
        static bool told;
        if (!told && getenv("G64_TEST_PRACTICE_LOG")) {
            told = true;
            plog_printf("practice: the trainers show %s | %s | %s", lines[0], lines[1], lines[2]);
        }
    }
    /* Each trainer's row in the practice menu is its own switch (milestone 12). Milestone 14's panels follow: Moon
       Pound aim, boss windows and wall clip, in the practice ROM's words and colors. The trainers' log's lines go
       under them, or at the place that HUD layout gives them. */
    static const ImU32 colors[] = {IM_COL32(255, 255, 255, 255), IM_COL32(96, 255, 96, 255),
                                   IM_COL32(255, 224, 112, 255), IM_COL32(255, 80, 80, 255),
                                   IM_COL32(112, 120, 136, 255), IM_COL32(192, 208, 255, 255)};
    enum { WHITE, GREEN, YELLOW, RED, DIM, LABEL };
    struct Row {
        char text[64];
        int color;
        int strip; /* 1: the Moon Pound aim's cells */
    };
    Row rows[48];
    int count = 0, mask = netplay_practice_trainer_rows();
    auto add = [&](int color, const char *fmt, ...) {
        if (count >= 48) {
            return;
        }
        va_list args;
        va_start(args, fmt);
        vsnprintf(rows[count].text, sizeof rows[count].text, fmt, args);
        va_end(args);
        rows[count].color = color;
        rows[count].strip = 0;
        count++;
    };
    for (int i = 0; i < 3; i++) {
        if ((mask >> i) & 1) {
            add(WHITE, "%s", lines[i]);
        }
    }
    int baseCount = count;
    if ((mask & 8) && (v.bits & G64_TRAINER_MOON)) {
        static const char *const why[] = {"", "", "IN WATER", "GLOVE SCALED", "NO FACES"};
        const G64MoonView *m = &v.moon;
        if (!m->live) {
            if (m->why >= G64_MW_SCALE && m->why <= G64_MW_NO_FACES) {
                add(DIM, "MOON POUND %s", why[m->why]);
            }
        } else {
            add(LABEL, "MOON POUND%s%s%s", (m->flags & G64_MOWF_NO_EXIT) ? "  NO EXIT" : "",
                (m->flags & G64_MOWF_FULL) ? "  FULL" : "", (m->flags & G64_MOWF_CANDS) ? "  HOLES?" : "");
            if (count < 48) {
                rows[count].text[0] = 0;
                rows[count].color = WHITE;
                rows[count].strip = 1;
                count++;
            }
            if (!m->hasTarget) {
                add(DIM, "NO HOLE NEAR");
            } else {
                add(WHITE, "AIM %+.2f %+.2f", m->dx, m->dz);
                if (m->zoneKnown && m->dist == 0.0f) {
                    add(GREEN, "DIST 0.00 INSIDE");
                } else {
                    add(m->zoneKnown ? YELLOW : WHITE, "DIST %.2f%s", m->dist, m->zoneKnown ? " TO CLIP" : "");
                }
                if (m->dist > 0.0f && fabsf(m->stickX) <= 79.0f && fabsf(m->stickY) <= 79.0f) {
                    add(LABEL, "STICK %+.0f %+.0f", m->stickX, m->stickY);
                } else if (m->dist > 0.0f) {
                    add(DIM, "STICK TOO FAR");
                }
                add(m->phase >= 0.2f && m->phase <= 1.9f ? GREEN : DIM, "PHASE %.2f", m->phase);
            }
        }
    }
    if ((mask & 16) && (v.bits & G64_TRAINER_BOSS) && v.boss.live) {
        const G64BossView *b = &v.boss;
        char a[32];
        /* The last 8 events, newest first, four to a row. */
        for (int r = 0; r < 2 && r * 4 < b->nEvents; r++) {
            char row[64] = "";
            for (int i = r * 4; i < r * 4 + 4 && i < b->nEvents && i < G64_BOSS_EVENTS; i++) {
                G64BossEventToken(a, sizeof a, &b->events[i]);
                size_t n = strlen(row);
                snprintf(row + n, sizeof row - n, "%s%-9s", n ? " " : "", a);
            }
            add(DIM, "%s", row);
        }
        if (b->boss == G64_BOSS_ATLANTIS) {
            static const char *const names[] = {"WHALE", "CRAB", "FISH", "DEAD"};
            add(LABEL, "ATLANTIS %s  HITS %d/%d", names[b->phase & 3], b->maxHits - b->hits, b->maxHits);
        } else if (b->boss == G64_BOSS_PREHIST) {
            add(LABEL, "PREHISTORIC  HITS %d/%d", b->maxHits - b->hits, b->maxHits);
        } else {
            add(LABEL, "SPACE  L%d R%d HEAD %d", b->part[0], b->part[1], b->part[2]);
        }
        if (b->boss == G64_BOSS_SPACE) {
            static const char *const parts[] = {"LEFT", "RIGHT", "HEAD"};
            for (int i = 0; i < 3; i++) {
                int c = G64BossWindowText(a, sizeof a, &b->win[i]);
                add(c, "%-5s %d  %s", parts[i], b->part[i], a);
            }
        } else {
            int c = G64BossWindowText(a, sizeof a, &b->win[0]);
            add(c, "WINDOW %s", a);
        }
        if (b->nEvents > 0) {
            int c = G64BossEventText(a, sizeof a, &b->events[0]);
            /* The newest event stays bright for 2 seconds (40 game frames). */
            add(b->frame2 - b->lastFrame2 < 40 ? c : DIM, "%s", a);
        } else {
            add(DIM, "NO EVENT YET");
        }
        if (b->boss == G64_BOSS_ATLANTIS) {
            if (b->phase == 0) {
                if (b->flags & G64_BWF_TOUCH_GROUND) {
                    add(YELLOW, "TOUCH: BALL NOT FREE");
                } else if (b->flags & G64_BWF_TOUCH_NOW) {
                    add(WHITE, "TOUCHING WHALE");
                }
            } else if (b->phase == 1) {
                if (b->crab > 0) {
                    add(b->crab > 20 ? GREEN : YELLOW, "CRAB KILL WITHIN %d", b->crab);
                } else if (b->crab == 0) {
                    add(RED, "CRAB GETS UP");
                } else {
                    add(DIM, "CRAB UP: FLIP IT");
                }
            } else if (b->phase == 2) {
                if (b->fish >= 0) {
                    add(b->fish > 20 ? GREEN : YELLOW, "FISH STUN %d", b->fish);
                } else {
                    add(DIM, "FISH FLYING");
                }
            }
        } else if (b->boss == G64_BOSS_PREHIST) {
            if (b->flags & G64_BWF_SNOW_READY) {
                add(GREEN, "SNOWBALL READY");
            } else {
                add(DIM, "BALL R %.1f V %.1f", b->ballRadius, b->ballSpeed);
            }
        } else {
            if (b->away > 0) {
                add(RED, "AWAY %d", b->away);
            }
            if (b->lasers >= 0) {
                if (b->flags & G64_BWF_LEAVE) {
                    add(RED, "LASERS 0 LEAVES AFTER");
                } else {
                    add(b->lasers <= 2 ? RED : WHITE, "LASERS %d", b->lasers);
                }
            }
            add(b->reload > 0 ? YELLOW : GREEN, "RELOAD %d  SHOTS %d", b->reload, b->shots);
        }
    }
    if ((mask & 32) && (v.bits & G64_TRAINER_CLIP)) {
        static const char *const verdicts[] = {"IN", "TOO FAR", "TOO CLOSE", "TOO SLOW"};
        int live = v.clipLive, result = v.clipHas && (v.clipAge <= 8 || (v.held & 32));
        if (live) {
            add(WHITE, "WALL %.1f  SPEED %.1f", v.clipDist, v.clipSpeed);
            add(v.clipVerdict == G64_CV_IN ? GREEN : RED, "WINDOW %.1f TO %.1f", v.clipLo, v.clipHi);
            switch (v.clipVerdict) {
            case G64_CV_IN: {
                float low = v.clipDist - v.clipLo, high = v.clipHi - v.clipDist;
                add(GREEN, "Z NOW: IN (%.1f TO SPARE)", low < high ? low : high);
                break;
            }
            case G64_CV_FAR:
                add(RED, "Z NOW: TOO FAR BY %.1f", v.clipDist - v.clipHi);
                break;
            case G64_CV_NEAR:
                add(RED, "Z NOW: TOO CLOSE BY %.1f", v.clipLo - v.clipDist);
                break;
            default:
                add(RED, "Z NOW: TOO SLOW, NEEDS %.1f", v.clipMin);
                break;
            }
            if (v.clipAngled) {
                add(YELLOW, "WALL AT AN ANGLE: A GUESS");
            }
        }
        if (result) {
            add(v.clipRVerdict == G64_CV_IN ? GREEN : RED, "CANCEL AT %.1f: %s", v.clipRDist,
                verdicts[v.clipRVerdict & 3]);
            if (v.clipRAt < 0) {
                add(DIM, "R: NOT YET");
            } else {
                add(v.clipRAt == 1 ? GREEN : YELLOW, "R +%d%s", v.clipRAt, v.clipRAt == 1 ? " ON TIME" : "");
            }
            if (v.clipOutcome == G64_CO_CLIPPED) {
                add(GREEN, "CLIPPED (%.1f BEHIND)", -v.clipBehind);
            } else if (v.clipOutcome == G64_CO_NO_CLIP) {
                add(RED, "NO CLIP");
            }
        }
    }
    const char *logLines[10];
    int logColors[10];
    int logCount = netplay_practice_trainer_log(logLines, logColors, 10), lx, ly;
    bool logApart = netplay_practice_trainer_log_place(&lx, &ly) != 0;
    if (!logApart) {
        for (int i = 0; i < logCount; i++) {
            add(logColors[i], "%s", logLines[i]);
        }
    }
    {
        static int toldCount = -1;
        if (count != toldCount && getenv("G64_TEST_PRACTICE_LOG")) {
            toldCount = count;
            for (int i = 0; i < count; i++) {
                if (!rows[i].strip && i >= baseCount) {
                    plog_printf("practice: the trainers' panel: %s", rows[i].text);
                }
            }
        }
    }
    float line = px * 1.1f, cell = px * 1.6f;
    if (count > 0) {
        /* Below the practice menu's status lines at the right (netplay.c, pr_status), or higher when the panel is too
           long for that. */
        float ox, oy, s = practice_box(&ox, &oy), high = size.y * 0.2f, wide = 8.0f * cell;
        float top = fminf(oy + 80.0f * s, size.y - (float)count * line - px * 0.5f);
        top = top < high ? high : top;
        for (int i = 0; i < count; i++) {
            float w = font->CalcTextSizeA(px, FLT_MAX, 0.0f, rows[i].text).x;
            wide = w > wide ? w : wide;
        }
        float left = size.x - px * 0.9f - wide;
        list->AddRectFilled(ImVec2(left - px * 0.3f, top - px * 0.3f),
                            ImVec2(size.x - px * 0.3f, top + (float)count * line + px * 0.2f), IM_COL32(0, 0, 0, 150),
                            px * 0.2f);
        for (int i = 0; i < count; i++) {
            float y = top + (float)i * line;
            if (rows[i].strip) {
                /* Z 1 to 8 frames from now: green clips, red lands, olive falls into the void, dark is gray. */
                for (int k = 0; k < G64_MOON_CELLS; k++) {
                    int c = v.moon.cell[k];
                    ImU32 back = c == G64_MC_CLIP   ? IM_COL32(40, 160, 40, 255)
                                 : c == G64_MC_LAND ? IM_COL32(192, 40, 40, 255)
                                 : c == G64_MC_VOID ? IM_COL32(112, 112, 40, 255)
                                                    : IM_COL32(48, 56, 64, 255);
                    char label[4];
                    float x = left + (float)k * cell;
                    list->AddRectFilled(ImVec2(x, y), ImVec2(x + cell - 2.0f, y + px), back);
                    if (k == v.moon.aimCell) {
                        list->AddRectFilled(ImVec2(x, y + px), ImVec2(x + cell - 2.0f, y + px + 2.0f),
                                            colors[WHITE]);
                    }
                    snprintf(label, sizeof label, "+%d", k + 1);
                    list->AddText(font, px * 0.8f, ImVec2(x + 2.0f, y + px * 0.1f),
                                  colors[c == G64_MC_GREY || c == G64_MC_NO_Z ? DIM : WHITE], label);
                }
                continue;
            }
            list->AddText(font, px, ImVec2(left, y), colors[rows[i].color % 6], rows[i].text);
        }
    }
    if (logApart && logCount > 0) {
        /* x is the log's right edge, in units of 2 pixels of a 320 by 240 picture. */
        float right = size.x * (float)(lx * 2) / 320.0f, top = size.y * (float)(ly * 2) / 240.0f, wide = 0.0f;
        for (int i = 0; i < logCount; i++) {
            float w = font->CalcTextSizeA(px, FLT_MAX, 0.0f, logLines[i]).x;
            wide = w > wide ? w : wide;
        }
        right = right < wide + px ? wide + px : right > size.x - px * 0.3f ? size.x - px * 0.3f : right;
        list->AddRectFilled(ImVec2(right - wide - px * 0.3f, top - px * 0.3f),
                            ImVec2(right + px * 0.3f, top + (float)logCount * line + px * 0.2f),
                            IM_COL32(0, 0, 0, 150), px * 0.2f);
        for (int i = 0; i < logCount; i++) {
            list->AddText(font, px, ImVec2(right - wide, top + (float)i * line), colors[logColors[i] % 6],
                          logLines[i]);
        }
    }
}

static void draw_ball_texts() {
    GfxSceneView view;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    ImFont *font = ballFont != NULL ? ballFont : ImGui::GetFont();
    /* About 65 pixels high in a window 1080 pixels high, and never smaller than 40. */
    float px = size.y / 1080.0f * 65.0f;
    float edge;

    if (!gfx_scene_view(&view)) {
        return;
    }
    px = px < 40.0f ? 40.0f : px;
    edge = px / 16.0f < 1.5f ? 1.5f : px / 16.0f;
    for (int p = 0; p < netplay_players(); p++) {
        float x, y, z, sx, sy, depth;
        char text[16];
        if (!netplay_ball_text(p, &x, &y, &z, text, (int)sizeof(text)) || !netplay_player_present(p)) {
            continue;
        }
        /* Over the ball: its place is its middle. */
        if (!gfx_scene_project(&view, x, y + 18.0f, z, &sx, &sy, &depth)) {
            continue;
        }
        if (sx < view.frameX || sx > view.frameX + view.frameW || sy < view.frameY || sy > view.frameY + view.frameH) {
            continue;
        }
        ImVec2 textSize = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
        ImVec2 at = ImVec2(sx * size.x - textSize.x * 0.5f, sy * size.y - textSize.y);
        /* A ball next to a glove: the text goes over that player's name tag, not on it. A second pass catches a tag
           that the first move put the text on. */
        for (int pass = 0; pass < 2 && netplay_name_tags(); pass++) {
            for (int q = 0; q < netplay_players(); q++) {
                char name[24];
                ImVec2 tagAt, tagEnd;
                if (name_tag_place(&view, size, q, name, (int)sizeof(name), &tagAt, &tagEnd) &&
                    at.x < tagEnd.x + sc(3.0f) && at.x + textSize.x > tagAt.x - sc(3.0f) && at.y < tagEnd.y + sc(1.0f) &&
                    at.y + textSize.y > tagAt.y - sc(1.0f)) {
                    at.y = tagAt.y - sc(2.0f) - textSize.y;
                }
            }
        }
        {
            /* The whole text, with its outline, stays inside the picture. */
            float left = view.frameX * size.x + edge, top = view.frameY * size.y + edge;
            float right = (view.frameX + view.frameW) * size.x - edge - textSize.x;
            float bottom = (view.frameY + view.frameH) * size.y - edge - textSize.y;
            at.x = at.x > right ? right : at.x < left ? left : at.x;
            at.y = at.y > bottom ? bottom : at.y < top ? top : at.y;
        }
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx != 0 || dy != 0) {
                    list->AddText(font, px, ImVec2(at.x + dx * edge, at.y + dy * edge), IM_COL32(40, 20, 0, 255), text);
                }
            }
        }
        list->AddText(font, px, at, IM_COL32(255, 225, 40, 255), text);
    }
}
#endif

#ifdef PORT_STUDIO
/* g64coopdx: the Forge's panel and its marks over the picture (src/client/netplay.h). Labels and icons only. The pad
   doesn't move a focus in it: every row has its own pad button (docs/playing-online.md, "Forge"). */
static bool forgeTyping;   /* a number field of the panel has the keyboard */
static bool forgeShown;    /* the panel was drawn in the last frame */
static bool forgeUnfocus;  /* a press outside the panel: its number field lets go of the keyboard */
static ImVec2 forgePanelMin, forgePanelMax; /* the panel's rectangle in the last frame */

/* 1 while a field of the Forge's panel has the keyboard: no key is the game's or the menu's then. */
static bool forge_typing() {
    return !menuOpen && forgeTyping && netplay_active() && netplay_forge_active();
}

/* A place's spot in the window, in pixels, and an object's radius there: the point at its radius to the edit
   camera's right. The same seen from any side. Returns false behind the camera. */
static bool forge_spot(const GfxSceneView *view, const float right[3], const float at[3], float radius, ImVec2 *spot,
                       float *r) {
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float sx, sy, tx, ty, depth;

    if (!gfx_scene_project(view, at[0], at[1], at[2], &sx, &sy, &depth)) {
        return false;
    }
    *spot = ImVec2(sx * size.x, sy * size.y);
    *r = 0.0f;
    if (gfx_scene_project(view, at[0] + right[0] * radius, at[1] + right[1] * radius, at[2] + right[2] * radius, &tx,
                          &ty, &depth)) {
        float dx = (tx - sx) * size.x, dy = (ty - sy) * size.y;
        *r = sqrtf(dx * dx + dy * dy);
    }
    return true;
}

/* A ring round a place of the world, as large as the object looks there. Returns its middle and radius. */
static bool forge_ring(const GfxSceneView *view, const float right[3], const float at[3], float radius, ImU32 color,
                       float thick, float least, ImVec2 *mid, float *rr) {
    ImVec2 size = ImGui::GetIO().DisplaySize, c;
    float r;

    if (!forge_spot(view, right, at, radius, &c, &r)) {
        return false;
    }
    r = r < least ? least : r > size.y * 0.45f ? size.y * 0.45f : r;
    ImGui::GetBackgroundDrawList()->AddCircle(c, r, color, 48, thick);
    if (mid != NULL) {
        *mid = c;
        *rr = r;
    }
    return true;
}

static ImU32 forge_kind_color(int kind, int alpha) {
    switch (kind) {
        case 0: return IM_COL32(210, 160, 90, alpha);
        case 1: return IM_COL32(235, 80, 80, alpha);
        case 2: return IM_COL32(245, 210, 50, alpha);
        default: return IM_COL32(90, 190, 240, alpha);
    }
}

/* A small picture for each kind of object: a slab, a spiked ball, a coin, a heart-like gem. */
static void forge_icon(int kind, bool locked) {
    ImDrawList *list = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float s = ImGui::GetTextLineHeight();
    ImVec2 c = ImVec2(p.x + s * 0.5f, p.y + s * 0.5f);

    switch (kind) {
        case 0:
            list->AddRectFilled(ImVec2(p.x, c.y - s * 0.2f), ImVec2(p.x + s, c.y + s * 0.2f), forge_kind_color(0, 255), 2.0f);
            break;
        case 1:
            list->AddTriangleFilled(ImVec2(c.x, p.y), ImVec2(p.x + s, p.y + s), ImVec2(p.x, p.y + s), forge_kind_color(1, 255));
            break;
        case 2:
            list->AddCircleFilled(c, s * 0.45f, forge_kind_color(2, 255), 16);
            break;
        default:
            list->AddQuadFilled(ImVec2(c.x, p.y), ImVec2(p.x + s, c.y), ImVec2(c.x, p.y + s), ImVec2(p.x, c.y),
                                forge_kind_color(3, 255));
            break;
    }
    ImGui::Dummy(ImVec2(s, s));
    if (locked) {
        /* A padlock. */
        ImGui::SameLine();
        p = ImGui::GetCursorScreenPos();
        list->AddCircle(ImVec2(p.x + s * 0.5f, p.y + s * 0.38f), s * 0.26f, IM_COL32(230, 230, 230, 255), 12, 2.0f);
        list->AddRectFilled(ImVec2(p.x + s * 0.12f, p.y + s * 0.42f), ImVec2(p.x + s * 0.88f, p.y + s),
                            IM_COL32(230, 230, 230, 255), 2.0f);
        ImGui::Dummy(ImVec2(s, s));
    }
}

/* A kind's picture alone, in a square of side s at p. */
static void forge_kind_shape(ImDrawList *list, ImVec2 p, float s, int kind, int alpha) {
    ImVec2 c = ImVec2(p.x + s * 0.5f, p.y + s * 0.5f);

    switch (kind) {
        case 0:
            list->AddRectFilled(ImVec2(p.x, c.y - s * 0.2f), ImVec2(p.x + s, c.y + s * 0.2f), forge_kind_color(0, alpha), 2.0f);
            break;
        case 1:
            list->AddTriangleFilled(ImVec2(c.x, p.y), ImVec2(p.x + s, p.y + s), ImVec2(p.x, p.y + s), forge_kind_color(1, alpha));
            break;
        case 2:
            list->AddCircleFilled(c, s * 0.45f, forge_kind_color(2, alpha), 16);
            break;
        default:
            list->AddQuadFilled(ImVec2(c.x, p.y), ImVec2(p.x + s, c.y), ImVec2(c.x, p.y + s), ImVec2(p.x, c.y),
                                forge_kind_color(3, alpha));
            break;
    }
}

/* A padlock in a square of side s at p. */
static void forge_padlock(ImDrawList *list, ImVec2 p, float s, ImU32 color) {
    list->AddCircle(ImVec2(p.x + s * 0.5f, p.y + s * 0.38f), s * 0.26f, color, 12, 2.0f);
    list->AddRectFilled(ImVec2(p.x + s * 0.12f, p.y + s * 0.42f), ImVec2(p.x + s * 0.88f, p.y + s), color, 2.0f);
}

/* A red cross on the line: something was refused. A green check mark: something was done. */
static void forge_cross() {
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float s = ImGui::GetFrameHeight();
    ImDrawList *list = ImGui::GetWindowDrawList();
    list->AddLine(ImVec2(p.x + 4.0f, p.y + 4.0f), ImVec2(p.x + s - 4.0f, p.y + s - 4.0f), IM_COL32(240, 60, 60, 255), 3.0f);
    list->AddLine(ImVec2(p.x + s - 4.0f, p.y + 4.0f), ImVec2(p.x + 4.0f, p.y + s - 4.0f), IM_COL32(240, 60, 60, 255), 3.0f);
    ImGui::Dummy(ImVec2(s, s));
}

/* How far a held button has come: a ring that fills. */
static void forge_hold(float part) {
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float s = ImGui::GetFrameHeight();
    ImDrawList *list = ImGui::GetWindowDrawList();
    ImVec2 c = ImVec2(p.x + s * 0.5f, p.y + s * 0.5f);
    list->AddCircle(c, s * 0.36f, IM_COL32(110, 110, 110, 255), 24, 2.0f);
    if (part > 0.0f) {
        list->PathArcTo(c, s * 0.36f, -1.5708f, -1.5708f + 6.2832f * (part > 1.0f ? 1.0f : part), 24);
        list->PathStroke(IM_COL32(255, 255, 255, 255), 0, 3.0f);
    }
    ImGui::Dummy(ImVec2(s, s));
}

static void forge_check() {
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float s = ImGui::GetFrameHeight();
    ImDrawList *list = ImGui::GetWindowDrawList();
    list->AddLine(ImVec2(p.x + s * 0.15f, p.y + s * 0.55f), ImVec2(p.x + s * 0.4f, p.y + s * 0.8f), IM_COL32(70, 220, 90, 255), 3.0f);
    list->AddLine(ImVec2(p.x + s * 0.4f, p.y + s * 0.8f), ImVec2(p.x + s * 0.85f, p.y + s * 0.2f), IM_COL32(70, 220, 90, 255), 3.0f);
    ImGui::Dummy(ImVec2(s, s));
}

/* An hourglass: edit mode waits for the game. */
static void forge_hourglass(ImDrawList *list, ImVec2 c, float s, ImU32 color) {
    list->AddTriangleFilled(ImVec2(c.x - s, c.y - s), ImVec2(c.x + s, c.y - s), c, color);
    list->AddTriangleFilled(ImVec2(c.x - s, c.y + s), ImVec2(c.x + s, c.y + s), c, color);
    list->AddLine(ImVec2(c.x - s * 1.2f, c.y - s), ImVec2(c.x + s * 1.2f, c.y - s), color, 2.0f);
    list->AddLine(ImVec2(c.x - s * 1.2f, c.y + s), ImVec2(c.x + s * 1.2f, c.y + s), color, 2.0f);
}

/* A pad button's mark beside a row, for a player who uses the pad: a letter in a dark round box. */
static void forge_glyph(const char *label) {
    ImDrawList *list = ImGui::GetWindowDrawList();
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 t = ImGui::CalcTextSize(label);
    float h = ImGui::GetFrameHeight(), w = t.x + h * 0.6f;
    if (w < h) {
        w = h;
    }
    list->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(20, 20, 20, 230), h * 0.5f);
    list->AddRect(p, ImVec2(p.x + w, p.y + h), IM_COL32(200, 200, 200, 255), h * 0.5f, 0, 1.5f);
    list->AddText(ImVec2(p.x + (w - t.x) * 0.5f, p.y + (h - t.y) * 0.5f), IM_COL32(255, 255, 255, 255), label);
    ImGui::Dummy(ImVec2(w, h));
}

/* The pad's D-pad beside a row: a cross with one arm lit (0 up, 1 down). */
static void forge_dpad(int arm) {
    ImDrawList *list = ImGui::GetWindowDrawList();
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = ImGui::GetFrameHeight(), a = h / 3.0f;
    ImU32 dim = IM_COL32(110, 110, 110, 255), lit = IM_COL32(255, 255, 255, 255);
    list->AddRectFilled(ImVec2(p.x + a, p.y), ImVec2(p.x + 2 * a, p.y + h), dim);
    list->AddRectFilled(ImVec2(p.x, p.y + a), ImVec2(p.x + h, p.y + 2 * a), dim);
    if (arm == 0) {
        list->AddRectFilled(ImVec2(p.x + a, p.y), ImVec2(p.x + 2 * a, p.y + a), lit);
    } else {
        list->AddRectFilled(ImVec2(p.x + a, p.y + 2 * a), ImVec2(p.x + 2 * a, p.y + h), lit);
    }
    ImGui::Dummy(ImVec2(h, h));
}

/* The pad's D-pad with two arms lit: left and right (0), or up and down (1). */
static void forge_dpad_pair(int vertical) {
    ImDrawList *list = ImGui::GetWindowDrawList();
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = ImGui::GetFrameHeight(), a = h / 3.0f;
    ImU32 dim = IM_COL32(110, 110, 110, 255), lit = IM_COL32(255, 255, 255, 255);
    list->AddRectFilled(ImVec2(p.x + a, p.y), ImVec2(p.x + 2 * a, p.y + h), vertical ? lit : dim);
    list->AddRectFilled(ImVec2(p.x, p.y + a), ImVec2(p.x + h, p.y + 2 * a), vertical ? dim : lit);
    list->AddRectFilled(ImVec2(p.x + a, p.y + a), ImVec2(p.x + 2 * a, p.y + 2 * a), dim);
    ImGui::Dummy(ImVec2(h, h));
}

/* The save's name takes printable ASCII, as a pack's name must be. */
static int forge_name_filter(ImGuiInputTextCallbackData *data) {
    return data->EventChar >= 0x20 && data->EventChar <= 0x7E ? 0 : 1;
}

/* A label in a column of its own, then the field on the same line. */
static void forge_label(const char *label, float width) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(width);
}

static void forge_panel(float barRoom) {
    const netplay_forge_view *v = netplay_forge_panel();
    ImVec2 size = ImGui::GetIO().DisplaySize;
    GfxSceneView view;
    bool haveView = gfx_scene_view(&view) && view.valid && view.frameW > 0 && view.frameH > 0;
    bool waiting = netplay_forge_waiting() != 0;
    static float place[3], yaw;
    static bool editing[4];
    static ImVec2 lastSize = ImVec2(180.0f, 120.0f);
    bool typing = false;
    /* Everything grows with the window: the game's own text does too. */
    float scale = size.y / 720.0f < 1.0f ? 1.0f : size.y / 720.0f > 2.5f ? 2.5f : size.y / 720.0f;
    float px0 = 0.0f, py0 = 0.0f, px1 = size.x, py1 = size.y;
    ImDrawList *bg = ImGui::GetBackgroundDrawList();

    forgeShown = true;
    if (forgeUnfocus) {
        ImGui::SetWindowFocus(NULL);
        forgeUnfocus = false;
    }
    if (haveView) {
        px0 = view.frameX * size.x, py0 = view.frameY * size.y;
        px1 = (view.frameX + view.frameW) * size.x, py1 = (view.frameY + view.frameH) * size.y;
        /* The picture's frame: orange in edit mode, gray while edit mode waits. */
        bg->AddRect(ImVec2(px0 + 1.5f * scale, py0 + 1.5f * scale), ImVec2(px1 - 1.5f * scale, py1 - 1.5f * scale),
                    waiting ? IM_COL32(170, 170, 170, 160) : IM_COL32(255, 160, 30, 220), 0.0f, 0, 3.0f * scale);
    }
    if (haveView && !waiting) {
        ImVec2 c;
        float r;
        /* Nothing is drawn outside the picture: a place behind its edge has a spot in the black bars. */
        bg->PushClipRect(ImVec2(px0, py0), ImVec2(px1, py1), true);
        /* A small mark on each object that can be picked: its kind's color; gray and square when it is fixed. */
        for (int i = 0; i < v->marks; i++) {
            const netplay_forge_mark *m = &v->mark[i];
            if (!forge_spot(&view, v->right, m->at, m->radius, &c, &r)) {
                continue;
            }
            /* The panel covers this one. */
            float pm = 8.0f * scale;
            if (c.x > forgePanelMin.x - pm && c.x < forgePanelMax.x + pm && c.y > forgePanelMin.y - pm
                && c.y < forgePanelMax.y + pm) {
                continue;
            }
            float d = 5.0f * scale;
            if (m->padlock) {
                /* A player locked it: a small padlock in its kind's color. */
                float ps = 13.0f * scale;
                bg->AddRectFilled(ImVec2(c.x - ps * 0.6f, c.y - ps * 0.6f), ImVec2(c.x + ps * 0.6f, c.y + ps * 0.6f),
                                  IM_COL32(0, 0, 0, 170), 3.0f);
                forge_padlock(bg, ImVec2(c.x - ps * 0.5f, c.y - ps * 0.5f), ps, forge_kind_color(m->kind, 255));
            } else if (m->locked) {
                d = 3.5f * scale;
                bg->AddRectFilled(ImVec2(c.x - d - 1.5f, c.y - d - 1.5f), ImVec2(c.x + d + 1.5f, c.y + d + 1.5f),
                                  IM_COL32(0, 0, 0, 170));
                bg->AddRectFilled(ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d), IM_COL32(160, 160, 160, 230));
            } else {
                bg->AddCircleFilled(c, d + 2.0f * scale, IM_COL32(255, 255, 255, 230), 16);
                bg->AddCircleFilled(c, d, forge_kind_color(m->kind, 255), 16);
            }
        }
        if (v->haveAim) {
            forge_ring(&view, v->right, v->aim, v->aimRadius, IM_COL32(255, 255, 255, 220), 2.0f * scale, 12.0f * scale,
                       NULL, NULL);
        }
        if (v->havePicked) {
            ImVec2 mid;
            float rr;
            ImU32 color = v->locked ? IM_COL32(230, 90, 90, 255) : IM_COL32(255, 210, 60, 255);
            if (forge_ring(&view, v->right, v->pickedAt, v->pickedRadius, color, 3.0f * scale, 14.0f * scale, &mid, &rr)) {
                /* The way the object faces: a tick from the ring's middle toward its front. */
                if (v->haveFront && forge_spot(&view, v->right, v->pickedFront, 0.0f, &c, &r)) {
                    float dx = c.x - mid.x, dy = c.y - mid.y, len = sqrtf(dx * dx + dy * dy);
                    if (len > 1.0f) {
                        bg->AddLine(ImVec2(mid.x + dx / len * rr * 0.6f, mid.y + dy / len * rr * 0.6f),
                                    ImVec2(mid.x + dx / len * rr * 1.25f, mid.y + dy / len * rr * 1.25f), color, 3.0f * scale);
                    }
                }
            }
        }
        if (v->haveRefused) {
            /* The object whose undo was refused: a red ring that beats. */
            float beat = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 12.0f);
            forge_ring(&view, v->right, v->refusedAt, v->refusedRadius, IM_COL32(240, 50, 50, (int)(140 + 115 * beat)),
                       (3.0f + 2.0f * beat) * scale, 18.0f * scale, NULL, NULL);
        }
        if (v->missedPick) {
            /* A pick that found nothing: a small red cross where it aimed. */
            ImVec2 m = v->missX >= 0.0f ? ImVec2(v->missX * size.x, v->missY * size.y)
                                         : ImVec2((px0 + px1) * 0.5f, (py0 + py1) * 0.5f);
            float d = 7.0f * scale;
            bg->AddLine(ImVec2(m.x - d, m.y - d), ImVec2(m.x + d, m.y + d), IM_COL32(240, 60, 60, 255), 2.5f * scale);
            bg->AddLine(ImVec2(m.x + d, m.y - d), ImVec2(m.x - d, m.y + d), IM_COL32(240, 60, 60, 255), 2.5f * scale);
        }
        if (!v->aimMouse) {
            /* The pad aims at the picture's middle: a cross with a dark edge. */
            c = ImVec2((px0 + px1) * 0.5f, (py0 + py1) * 0.5f);
            float d = 9.0f * scale;
            bg->AddLine(ImVec2(c.x - d, c.y), ImVec2(c.x + d, c.y), IM_COL32(0, 0, 0, 200), 4.5f * scale);
            bg->AddLine(ImVec2(c.x, c.y - d), ImVec2(c.x, c.y + d), IM_COL32(0, 0, 0, 200), 4.5f * scale);
            bg->AddLine(ImVec2(c.x - d, c.y), ImVec2(c.x + d, c.y), IM_COL32(255, 255, 255, 240), 2.0f * scale);
            bg->AddLine(ImVec2(c.x, c.y - d), ImVec2(c.x, c.y + d), IM_COL32(255, 255, 255, 240), 2.0f * scale);
        }
        bg->PopClipRect();
    }
    /* The panel stands in the black bar right of the picture when it fits there; otherwise in the picture's top right
       corner, inside the frame. */
    {
        float margin = 12.0f * scale, x, y;
        if (size.x - px1 >= lastSize.x + 2.0f * margin) {
            x = size.x - margin;
            y = barRoom + margin;
        } else {
            x = px1 - margin;
            y = barRoom + py0 + margin;
        }
        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    }
    ImGui::SetNextWindowBgAlpha(0.85f);
    if (!ImGui::Begin("Forge", NULL,
                      ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove
                          | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize
                          | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        forgeTyping = false;
        forgePanelMin = forgePanelMax = ImVec2(0.0f, 0.0f);
        return;
    }
    forgePanelMin = ImGui::GetWindowPos();
    forgePanelMax = ImVec2(forgePanelMin.x + ImGui::GetWindowSize().x, forgePanelMin.y + ImGui::GetWindowSize().y);
    ImGui::SetWindowFontScale(scale);
    if (waiting) {
        float s = ImGui::GetTextLineHeight();
        ImVec2 p = ImGui::GetCursorScreenPos();
        forge_hourglass(ImGui::GetWindowDrawList(), ImVec2(p.x + s, p.y + s), s * 0.6f, IM_COL32(230, 230, 230, 255));
        ImGui::Dummy(ImVec2(s * 2.0f, s * 2.0f));
        lastSize = ImGui::GetWindowSize();
        ImGui::End();
        forgeTyping = false;
        return;
    }
    float labelW = ImGui::CalcTextSize("Snap").x + 10.0f * scale;
    bool pad = !v->aimMouse;
    ImGui::PushItemWidth(90.0f * scale);
    if (v->picked) {
        static const char *const axis[3] = {"X", "Y", "Z"};

        forge_icon(v->kind, v->locked != 0 && !v->padlock);
        if (v->padlock) {
            /* A player's lock: a yellow padlock. A gray one is an object that the Forge can't change. */
            ImGui::SameLine();
            ImVec2 lp = ImGui::GetCursorScreenPos();
            float ls = ImGui::GetTextLineHeight();
            forge_padlock(ImGui::GetWindowDrawList(), lp, ls, IM_COL32(255, 210, 60, 255));
            ImGui::Dummy(ImVec2(ls, ls));
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(v->name);
        for (int k = 0; k < 3; k++) {
            char id[8];
            if (!editing[k]) {
                place[k] = v->pos[k];
            }
            forge_label(axis[k], labelW);
            if (v->locked) {
                ImGui::Text("%.1f", v->pos[k]);
                continue;
            }
            snprintf(id, sizeof id, "##%s", axis[k]);
            /* Enter, or leaving the field, moves the object. */
            ImGui::InputFloat(id, &place[k], 0.0f, 0.0f, "%.1f");
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                netplay_forge_set_place(place[0], place[1], place[2]);
            }
            editing[k] = ImGui::IsItemActive();
            typing |= editing[k];
        }
        if (v->turnable) {
            static const char *const snaps[4] = {"Off", "15", "45", "90"};
            static const int degrees[4] = {0, 15, 45, 90};
            int snap = v->snap == 15 ? 1 : v->snap == 45 ? 2 : v->snap == 90 ? 3 : 0;

            if (!editing[3]) {
                yaw = v->yaw;
            }
            forge_label("Yaw", labelW);
            ImGui::InputFloat("##Yaw", &yaw, 0.0f, 0.0f, "%.1f");
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                netplay_forge_set_yaw(yaw);
            }
            editing[3] = ImGui::IsItemActive();
            typing |= editing[3];
            if (pad && !v->palette) {
                forge_glyph("LB");
                forge_glyph("RB");
            }
            forge_label("Snap", labelW);
            if (ImGui::Combo("##Snap", &snap, snaps, 4)) {
                netplay_forge_set_snap(degrees[snap]);
            }
            if (pad && !v->palette) {
                forge_glyph("X");
            }
            if (ImGui::Button("Reset")) {
                netplay_forge_press(NETPLAY_FORGE_RESET);
            }
            if (pad && !v->palette) {
                forge_glyph("Y");
            }
        }
        /* Copy, delete and lock the picked object. With the pad, Y and X do the first two while the palette is
           open, and a click of the left stick locks. */
        ImGui::BeginDisabled(!v->copyable);
        if (ImGui::Button("Copy")) {
            netplay_forge_press(NETPLAY_FORGE_COPY);
        }
        ImGui::EndDisabled();
        if (pad && v->palette) {
            forge_glyph("Y");
        }
        if (v->editRefused == NETPLAY_FORGE_AT_COPY) {
            forge_cross();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!v->deletable);
        if (ImGui::Button("Delete")) {
            netplay_forge_press(NETPLAY_FORGE_DELETE);
        }
        ImGui::EndDisabled();
        if (pad && v->palette) {
            forge_glyph("X");
        }
        if (v->editRefused == NETPLAY_FORGE_AT_DELETE) {
            forge_cross();
        }
        if (v->padlock) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.58f, 0.10f, 1.0f));
        }
        bool lockPressed = ImGui::Button("Lock");
        if (v->padlock) {
            ImGui::PopStyleColor();
        }
        if (lockPressed) {
            netplay_forge_press(NETPLAY_FORGE_LOCK);
        }
        if (pad && !v->palette) {
            forge_glyph("LS");
        }
        if (v->editRefused == NETPLAY_FORGE_AT_LOCK) {
            forge_cross();
        }
        ImGui::Separator();
    }
    /* The palette: a button opens it. Its tabs are the four kinds, and its rows what the level's banks hold of the
       kind. A click on a row adds that thing; with the pad, A adds the lit row. A row that doesn't fit now is dim,
       with a red dot. */
    {
        static int shownRow = -1, shownKind = -1;
        if (v->palette) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        bool toggle = ImGui::Button("Add");
        if (v->palette) {
            ImGui::PopStyleColor();
        }
        if (toggle) {
            netplay_forge_press(NETPLAY_FORGE_PALETTE);
        }
        if (pad) {
            forge_glyph(v->palette ? "B" : "RS");
        }
        if (v->editRefused == NETPLAY_FORGE_AT_ADD) {
            forge_cross();
        }
        if (v->palette) {
            float s = ImGui::GetFrameHeight();
            ImDrawList *list = ImGui::GetWindowDrawList();
            for (int k = 0; k < 4; k++) {
                char id[12];
                snprintf(id, sizeof id, "##kind%d", k);
                if (k > 0) {
                    ImGui::SameLine();
                }
                ImVec2 p = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton(id, ImVec2(s * 1.5f, s))) {
                    netplay_forge_palette_choose(k, -1);
                }
                if (k == v->paletteKind) {
                    list->AddRectFilled(p, ImVec2(p.x + s * 1.5f, p.y + s), IM_COL32(255, 160, 30, 90), 3.0f);
                    list->AddRect(p, ImVec2(p.x + s * 1.5f, p.y + s), IM_COL32(255, 160, 30, 255), 3.0f, 0, 2.0f);
                } else if (ImGui::IsItemHovered()) {
                    list->AddRect(p, ImVec2(p.x + s * 1.5f, p.y + s), IM_COL32(200, 200, 200, 200), 3.0f);
                }
                forge_kind_shape(list, ImVec2(p.x + s * 0.4f, p.y + s * 0.15f), s * 0.7f, k, 255);
            }
            if (pad) {
                forge_dpad_pair(0);
            }
            /* The list is as tall as the window leaves room for, up to 16 rows. */
            float rowH = ImGui::GetTextLineHeightWithSpacing();
            float room = (size.y - ImGui::GetCursorScreenPos().y - 150.0f * scale) / rowH;
            /* A short list is as tall as its rows. */
            room = room < 6.5f ? 6.5f : room > 16.5f ? 16.5f : room;
            if ((float)v->paletteCount + 1.0f < room) {
                room = (float)v->paletteCount + 1.0f;
            }
            ImGui::BeginChild("##choices", ImVec2(190.0f * scale, rowH * room), true);
            for (int i = 0; i < v->paletteCount; i++) {
                const netplay_forge_choice *c = &v->choices[i];
                char row[40];
                /* A line between the models of the level's own platforms and the banks' other models. */
                if (i > 0 && v->choices[i - 1].level && !c->level) {
                    ImGui::Separator();
                }
                snprintf(row, sizeof row, "%s##c%d", c->name, i);
                if (!c->fits) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.55f, 0.55f, 1.0f));
                }
                if (ImGui::Selectable(row, i == v->paletteChoice)) {
                    netplay_forge_palette_choose(v->paletteKind, i);
                    netplay_forge_press(NETPLAY_FORGE_ADD);
                }
                if (!c->fits) {
                    ImGui::PopStyleColor();
                    ImVec2 a = ImGui::GetItemRectMax();
                    float r = ImGui::GetTextLineHeight() * 0.22f;
                    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(a.x - r * 2.5f, a.y - ImGui::GetTextLineHeight() * 0.5f), r,
                                                                IM_COL32(230, 60, 60, 255), 12);
                }
                if (v->paletteKind == 0) {
                    /* The model's size: one to four small blocks, at the row's right. */
                    ImVec2 a = ImGui::GetItemRectMax();
                    float b = ImGui::GetTextLineHeight() * 0.28f, y = a.y - ImGui::GetTextLineHeight() * 0.5f;
                    float x = a.x - b * 5.0f - (c->fits ? 0.0f : b * 3.0f);
                    for (int k = 0; k < 4; k++) {
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(x - (float)k * b * 1.4f - b, y - b * 0.5f - (float)(3 - k) * 0.0f), ImVec2(x - (float)k * b * 1.4f, y + b * 0.5f),
                            3 - k <= c->size ? IM_COL32(200, 200, 200, c->fits ? 255 : 120) : IM_COL32(80, 80, 80, 160));
                    }
                }
                /* The row that the pad or the keys moved to comes into sight. */
                if (i == v->paletteChoice && (shownRow != i || shownKind != v->paletteKind)) {
                    ImGui::SetScrollHereY(0.5f);
                }
            }
            shownRow = v->paletteChoice;
            shownKind = v->paletteKind;
            scroll_marks();
            ImGui::EndChild();
            if (pad) {
                forge_dpad_pair(1);
                forge_glyph("A");
            }
        } else {
            shownRow = -1;
        }
        ImGui::Separator();
    }
    ImGui::BeginDisabled(v->undo == 0);
    if (ImGui::Button("Undo")) {
        netplay_forge_press(NETPLAY_FORGE_UNDO);
    }
    ImGui::EndDisabled();
    /* The palette takes the D-pad while it is open. */
    if (pad && !v->palette) {
        forge_dpad(1);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(v->redo == 0);
    if (ImGui::Button("Redo")) {
        netplay_forge_press(NETPLAY_FORGE_REDO);
    }
    ImGui::EndDisabled();
    if (pad && !v->palette) {
        forge_dpad(0);
    }
    if (v->refused) {
        /* A red cross: the host refused the undo or redo. */
        forge_cross();
    }
    /* The back sides of faces that the game shows from one side only: see-through, in this picture only. */
    {
        bool back = netplay_forge_back_sides() != 0;
        if (ImGui::Checkbox("Back sides", &back)) {
            netplay_forge_set_back_sides(back);
            plog_printf("g64coopdx: forge: back sides %s", back ? "on" : "off");
        }
        /* For tests: G64_TEST_FORGE_PANEL makes the log say where the box is, when it has moved. */
        static int logOn = -1, lastX, lastY;
        ImVec2 box = ImVec2(ImGui::GetItemRectMin().x + ImGui::GetFrameHeight() * 0.5f,
                            (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
        if (logOn < 0) {
            logOn = getenv("G64_TEST_FORGE_PANEL") != NULL;
        }
        if (logOn && (abs((int)box.x - lastX) > 1 || abs((int)box.y - lastY) > 1)) {
            lastX = (int)box.x;
            lastY = (int)box.y;
            plog_printf("g64coopdx: forge: back sides box at %d %d", lastX, lastY);
        }
    }
    /* The save: the pack's name, and the button. A check mark for two seconds when the pack was written, a red
       cross when it wasn't. */
    {
        static char name[33];
        static bool naming;
        if (!naming) {
            snprintf(name, sizeof name, "%s", v->saveName);
        }
        forge_label("Name", labelW);
        ImGui::PushItemWidth(150.0f * scale);
        ImGui::InputText("##Name", name, sizeof name, ImGuiInputTextFlags_CallbackCharFilter, forge_name_filter);
        ImGui::PopItemWidth();
        {
            /* For tests: G64_TEST_FORGE_PANEL makes the log say where the name's field is, when it has moved. */
            static int logOn = -1, lastX, lastY;
            ImVec2 mid = ImVec2((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f,
                                (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
            if (logOn < 0) {
                logOn = getenv("G64_TEST_FORGE_PANEL") != NULL;
            }
            if (logOn && (abs((int)mid.x - lastX) > 1 || abs((int)mid.y - lastY) > 1)) {
                lastX = (int)mid.x;
                lastY = (int)mid.y;
                plog_printf("g64coopdx: forge: name field at %d %d", lastX, lastY);
            }
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            netplay_forge_set_save_name(name);
        }
        naming = ImGui::IsItemActive();
        typing |= naming;
        if (ImGui::Button("Save")) {
            netplay_forge_set_save_name(name);
            netplay_forge_press(NETPLAY_FORGE_SAVE);
        }
        if (v->unsaved) {
            /* Edits that no save has: a dot on the button's corner. */
            ImVec2 a = ImGui::GetItemRectMax(), b = ImGui::GetItemRectMin();
            float r = ImGui::GetTextLineHeight() * 0.2f;
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(a.x - r * 0.2f, b.y + r * 0.2f), r,
                                                        IM_COL32(255, 160, 30, 255), 12);
        }
        if (pad && (v->palette || !v->picked)) {
            /* The pad saves with both bumpers held for a second. */
            forge_glyph("LB");
            forge_glyph("RB");
            forge_hold(v->saveHold);
        }
        if (v->saved > 0) {
            forge_check();
        } else if (v->saved < 0) {
            forge_cross();
        }
    }
    if (!v->picked) {
        ImGui::Text("Speed  %gx", (double)v->speed);
    }
    ImGui::PopItemWidth();
    lastSize = ImGui::GetWindowSize();
    ImGui::End();
    forgeTyping = typing;
}
#endif

#ifdef PORT_STUDIO
static bool menu_online();

/* g64coopdx: a name takes only what both of the game's fonts draw, as on the start screen. */
static int name_filter(ImGuiInputTextCallbackData *data) {
    return data->EventChar < 128 && G64TitleDrawable((char)data->EventChar) ? 0 : 1;
}

/* g64coopdx: the player's own choices. On the start screen and in solo it holds the mouse's sensitivity. In a game
   the pause menu's Settings hold every choice (g64settings.h), and the window holds only the name: the pause menu's
   NAME row opens it. A new name goes to every machine with the list of players. */
static void player_window() {
    fit_next_window();
    if (!ImGui::Begin(menu_online() ? "Player###Player" : "Camera###Player", &win.player,
                      ImGuiWindowFlags_AlwaysAutoResize)) {
        nameShown = false;
        ImGui::End();
        return;
    }
    keep_on_screen();
    if (menu_online()) {
        /* The name is taken when its field lets go of the keyboard. */
        if (!nameShown) {
            snprintf(playerName, sizeof(playerName), "%s", netplay_name());
            nameShown = true;
        }
        if (nameFocus && nav_held() == 0) {
            ImGui::SetKeyboardFocusHere();
            nameFocus = false;
        }
        ImGui::SetNextItemWidth(sc(160.0f));
        ImGui::InputText("Name", playerName, sizeof(playerName), ImGuiInputTextFlags_CallbackCharFilter, name_filter);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            g64_set_player_name(playerName);
        }
        /* The controller's keyboard: the letters that the game's fonts draw, as name_filter takes them. */
        if (pad_text(playerName, sizeof playerName, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!'*,-./:? ")) {
            g64_set_player_name(playerName);
        }
    } else {
        int sens = port_mouse_sensitivity();
        ImGui::SetNextItemWidth(sc(160.0f));
        if (ImGui::SliderInt("Mouse sensitivity", &sens, 1, 40, "%d", ImGuiSliderFlags_AlwaysClamp)) {
            port_set_mouse_sensitivity(sens);
        }
    }
    scroll_marks();
    ImGui::End();
}
#endif

/* g64coopdx: 1 in an online game. The menu then offers only what is the player's own: the picture, the sound and
   the controls, the log, and the choices of the online pause menu. The studio, the enhancements, the cheats and
   the developer tools would change one machine's game only. */
static bool menu_online() {
#ifdef PORT_STUDIO
    return netplay_active() != 0;
#else
    return false;
#endif
}

/* A menu item for a window that the settings keep open or closed. */
void menu_toggle(const char *label, int *setting) {
    bool on = *setting != 0;

    if (ImGui::MenuItem(label, NULL, &on)) {
        *setting = on;
        settingsDirty = true;
    }
}

#ifdef PORT_STUDIO
/* g64coopdx: the keys that move a menu that padOpened marks, as port_pad_nav gives the controller's: the arrows and
   Enter, and in a game the player's own keys for the stick, the D-pad and A, which move the pause menu too. Only the
   start screen and the open pause menu leave the keys to the menu. */
static int key_nav() {
    static const struct {
        int input, bit;
    } own[] = {{IN_DUP, G64_PAD_UP},          {IN_DDOWN, G64_PAD_DOWN},        {IN_DLEFT, G64_PAD_LEFT},
               {IN_DRIGHT, G64_PAD_RIGHT},    {IN_STICK_UP, G64_PAD_UP},       {IN_STICK_DOWN, G64_PAD_DOWN},
               {IN_STICK_LEFT, G64_PAD_LEFT}, {IN_STICK_RIGHT, G64_PAD_RIGHT}, {IN_A, G64_PAD_A}};
    const Uint8 *now = SDL_GetKeyboardState(NULL);
    Uint8 k[SDL_NUM_SCANCODES];
    bool game = menu_online();
    int held = 0;

    if (game && !netplay_pause_open()) {
        return 0;
    }
    for (int i = 0; i < SDL_NUM_SCANCODES; i++) {
        k[i] = now[i] | keysTapped[i];
    }
    held |= (k[SDL_SCANCODE_UP] ? G64_PAD_UP : 0) | (k[SDL_SCANCODE_DOWN] ? G64_PAD_DOWN : 0) |
            (k[SDL_SCANCODE_LEFT] ? G64_PAD_LEFT : 0) | (k[SDL_SCANCODE_RIGHT] ? G64_PAD_RIGHT : 0) |
            (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER] ? G64_PAD_A : 0);
    for (size_t i = 0; game && i < sizeof own / sizeof own[0]; i++) {
        held |= settings_input_down(cfg, k, own[i].input) ? own[i].bit : 0;
    }
    return held;
}

/* The controller's buttons and the keys that are down now for the menu. */
static int nav_held() { return port_pad_nav() | key_nav(); }

/* A button or a key was given to an input: it moves nothing in the menu until it is let go. The input's button shows
   the controller's choice again, which the wait hid. */
static void hold_nav() {
    padHeld = nav_held();
    padLight = 1;
}
#else
static void hold_nav() {}
#endif

#ifdef PORT_STUDIO
/* g64coopdx: call right after a text field. The controller's A on it opens the on-screen keyboard (src/client/osk.h)
   in place of the computer's keys: the field lets go, and the keyboard types into its buffer. The field needn't be
   active: ImGui makes it so only for the computer's keys. Returns true in the frame after Start or OK finished the
   text: the caller then takes it as the field's Enter. */
static bool pad_text(char *buf, size_t size, const char *chars) {
    ImGuiID id = ImGui::GetItemID();
    if (oskField == 0 && padOpened && (oskAsked || (padANew && (padANav == id || padAActive == id)))) {
        g64_osk_open(&gameOsk, buf, (int)size - 1, chars, 0);
        oskField = id;
        oskBuf = buf;
        oskSize = size;
        oskAsked = false;
        /* The A that opened the keyboard types nothing: it counts only after it is let go. */
        oskHeld = port_pad_nav() | G64_PAD_A;
        if (getenv("G64_TEST_MENU_LOG")) {
            plog_printf("menu test: the keyboard is open");
        }
    }
    if (oskField != id) {
        return false;
    }
    /* An active field would write its own text over the keyboard's. */
    if (ImGui::IsItemActive()) {
        ImGui::ClearActiveID();
    }
    oskSeen = true;
    if (gameOsk.done) {
        oskField = 0;
        padLight = 1;
        if (getenv("G64_TEST_MENU_LOG")) {
            plog_printf("menu test: the keyboard finished: %s", buf);
        }
        return true;
    }
    return false;
}

/* The keyboard's window: the text, then the keys, the chosen one lit. A click presses a key too. */
static void osk_window() {
    ImVec2 size = ImGui::GetIO().DisplaySize;
    char shown[G64_OSK_TEXT], label[8];
    ImGui::SetNextWindowPos(ImVec2(size.x * 0.5f, size.y - sc(12.0f)), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    if (!ImGui::Begin("Keyboard", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse |
                                            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::End();
        return;
    }
    /* In front of every window, also of one that takes the focus later. The keyboard itself takes no focus. */
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    g64_osk_shown(&gameOsk, shown, sizeof shown);
    ImGui::Text("%s_", shown);
    ImGui::Separator();
    float key = ImGui::GetFrameHeight() * 1.3f, gap = ImGui::GetStyle().ItemSpacing.x;
    float whole = key * G64_OSK_COLS + gap * (G64_OSK_COLS - 1);
    for (int r = 0; r < g64_osk_rows(&gameOsk); r++) {
        int cols = g64_osk_cols(&gameOsk, r);
        for (int c = 0; c < cols; c++) {
            int kind = g64_osk_key(&gameOsk, r, c, label, sizeof label);
            bool chosen = r == gameOsk.row && c == gameOsk.col;
            float w = kind == G64_OSK_KEY_CHAR ? key : (whole - gap * (cols - 1)) / cols;
            if (c > 0) {
                ImGui::SameLine();
            }
            if (chosen) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            }
            ImGui::PushID(r * 16 + c);
            if (ImGui::Button(label, ImVec2(w, key))) {
                gameOsk.row = r;
                gameOsk.col = c;
                if (g64_osk_press(&gameOsk, G64_OSK_A)) {
                    snprintf(oskBuf, oskSize, "%s", gameOsk.text);
                }
            }
            ImGui::PopID();
            if (chosen) {
                ImGui::PopStyleColor();
            }
        }
    }
    ImGui::End();
}

/* g64coopdx: the bar's first menu takes the controller's focus after the pause menu's Menu, for a few frames, or after
   a pick the menu that was open. Down or A then opens it. The focus that FocusWindow asks for would go to the next item
   of the bar: the request is dropped. */
static void pad_bar_focus(const char *label) {
    bool mine = padBarMenu != NULL ? strcmp(padBarMenu, label) == 0 : padBarFirst;
    padBarFirst = false;
    if (padBar <= 0 || !mine) {
        return;
    }
    padBar--;
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    if (GImGui->NavId != ImGui::GetItemID() && getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the controller is on the bar's %s", label);
    }
    ImGui::FocusWindow(window);
    ImGui::SetFocusID(ImGui::GetItemID(), window);
    GImGui->NavInitRequest = false;
    GImGui->NavInitResult.ID = 0;
    GImGui->NavDisableHighlight = false;
    GImGui->NavDisableMouseHover = true;
}
#endif

/* The program's version at the bar's right end, where the bar has room. */
static void bar_version(void) {
    const char *v = g64_version();
    float w = ImGui::CalcTextSize(v).x;

    if (ImGui::GetCursorPosX() + w + sc(28.0f) < ImGui::GetWindowWidth()) {
        ImGui::SameLine(ImGui::GetWindowWidth() - w - sc(12.0f));
        ImGui::TextDisabled("%s", v);
    }
}

/* A menu of the bar. A closed menu can take the controller's focus. */
static bool bar_menu(const char *label, bool enabled = true) {
    bool open = ImGui::BeginMenu(label, enabled);
#ifdef PORT_STUDIO
    if (open) {
        padBarMenu = label;
    } else {
        pad_bar_focus(label);
    }
    padBarFirst = false;
#endif
    return open;
}

#ifdef PORT_STUDIO
/* The Esc bar's Studio menu: the pause, and the studio's windows. */
static void studio_menu() {
    if (ImGui::BeginMenu("Studio")) {
        if (ImGui::MenuItem("Pause", "all C buttons", studio_paused() != 0)) {
            studio_set_paused(!studio_paused());
        }
        ImGui::Separator();
        /* The windows' choices are kept in settings.ini. */
        menu_toggle("Points and search", &cfg->studioSearch);
        menu_toggle("Input display", &cfg->studioInput);
        menu_toggle("Start a level", &cfg->studioLevel);
        menu_toggle("Save and load states", &cfg->studioStates);
        ImGui::EndMenu();
    }
}
#endif

/* The Esc bar's Debug menu: the log, and the bots that play each pack of MODS in turn (g64launcher.cpp). */
static void debug_menu() {
    if (!bar_menu("Debug")) {
        return;
    }
    if (ImGui::BeginMenu("Log")) {
        ImGui::MenuItem("Log window", NULL, &win.log);
        ImGui::EndMenu();
    }
#ifdef PORT_STUDIO
    if (!menu_studio()) {
        /* Turning the bots on ends the game that runs: it asks once more, as Leave does. */
        bool on = g64_bots() != 0, pick = false;
        if (on || (!menu_online() && !soloOffer) || (menu_online() && netplay_failed())) {
            pick = ImGui::MenuItem("Bots", NULL, on);
        } else if (!botsAsked) {
            botsAsked = ImGui::Selectable("Bots", false, ImGuiSelectableFlags_DontClosePopups);
        } else {
            ImGui::TextDisabled("%s", menu_online() ? netplay_leave_question() : "Leave?");
            pick = ImGui::MenuItem("Yes");
            if (ImGui::Selectable("No", false, ImGuiSelectableFlags_DontClosePopups)) {
                botsAsked = false;
            }
        }
        if (pick) {
            g64_set_bots(!on, cfg->botMinutes, cfg->botPlayers);
            /* The game that runs now ends: the start screen starts the bots' first game, or is the player's again. */
            if (menu_online()) {
                netplay_leave();
            } else if (soloOffer) {
                soloLeave = true;
            }
            set_open(false);
        }
        ImGui::SetNextItemWidth(sc(120.0f));
        if (ImGui::SliderInt("Minutes", &cfg->botMinutes, 1, 120, "%d", ImGuiSliderFlags_AlwaysClamp)) {
            g64_set_bots(g64_bots(), cfg->botMinutes, cfg->botPlayers);
            settingsDirty = true;
        }
    }
#endif
    ImGui::EndMenu();
}

void menu_bar() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
#ifdef PORT_STUDIO
    padBarFirst = true;
#endif
    /* g64coopdx: in a game the settings are in the pause menu's Settings (netplay.c), and the windows it opens. The
       start screen and solo keep this menu: they have no such pause menu. Nor has a game that failed for this
       player: its pause menu is gone until the player leaves. */
    bool settingsMenu = !menu_online();
#ifdef PORT_STUDIO
    /* Singleplayer's tools have the same bar as solo: Settings, Game and Log. */
    settingsMenu = settingsMenu || netplay_failed() || netplay_single();
#endif
    {
        static int told = -1;
        if (getenv("G64_TEST_MENU_LOG") && told != (int)settingsMenu) {
            told = settingsMenu;
            plog_printf("menu test: the Esc bar has Settings: %s", settingsMenu ? "yes" : "no");
        }
    }
    if (settingsMenu && bar_menu("Settings")) {
        ImGui::MenuItem("Graphics", NULL, &win.graphics);
        ImGui::MenuItem("Audio", NULL, &win.audio);
        ImGui::MenuItem("Controls", NULL, &win.controls);
#ifdef PORT_STUDIO
        /* Outside a game the window holds the mouse's sensitivity, as the start screen's CAMERA does. */
        ImGui::MenuItem(menu_online() ? "Player" : "Camera", NULL, &win.player);
#endif
        ImGui::EndMenu();
    }
#ifdef PORT_STUDIO
    if (menu_online()) {
        /* Singleplayer's tools play alone: no players to list and no chat. Each has the Cheats window. */
        bool single = netplay_single() != 0;
        if (bar_menu(single ? "Game" : "Online game")) {
            /* The same choices as the controller's pause menu (netplay.c), for the mouse. Item 0 is Continue. After
               the game has ended for this player, only leaving is left. */
            bool over = netplay_failed() != 0;
            if (!over) {
                if (!single) {
                    ImGui::MenuItem("Players", NULL, &win.players);
                    ImGui::MenuItem("Chat", NULL, &win.chat);
                }
                if (netplay_cheats_offered())
                    ImGui::MenuItem("Cheats", NULL, &win.onlineCheats);
                /* The pack's options, for the host of a game whose pack has some. */
                if (netplay_has_options())
                    ImGui::MenuItem("Mod options", NULL, &win.modOptions);
                /* The custom options: the host changes them, a joiner sees them. */
                if (netplay_custom_shows())
                    ImGui::MenuItem("Custom", NULL, &win.customOptions);
                /* The Forge's edit mode, as Tab and the pad's Back switch it. Only the level editor has it. */
                if (netplay_editor() &&
                    ImGui::MenuItem("Forge", "Tab", netplay_forge_active() || netplay_forge_waiting())) {
                    netplay_forge_toggle();
                    set_open(false);
                }
                ImGui::Separator();
            }
            /* The rows come from the pause menu's table (pausemenu.h), with what each one is. */
            for (int i = 0; i < netplay_pause_items(); i++) {
                int id = netplay_pause_item_id(i);
                /* After the game has ended, only Leave is left. */
                if (over && id != G64_PAUSE_ROW_LEAVE) {
                    continue;
                }
                /* Leave and the other rows that ask do it once more, as Remove does. After the game has ended there's
                   nothing to ask. */
                if (netplay_pause_item_asks(i) && !over) {
                    bool &asked = id == G64_PAUSE_ROW_LOBBY ? lobbyAsked : id == G64_PAUSE_ROW_HUB ? hubAsked : leaveAsked;
                    if (!asked) {
                        if (ImGui::Selectable(netplay_pause_item(i), false, ImGuiSelectableFlags_DontClosePopups)) {
                            asked = true;
                        }
                    } else {
                        ImGui::TextDisabled("%s", netplay_row_question(id));
                        if (ImGui::MenuItem("Yes")) {
                            netplay_pause_pick(i);
                            set_open(false);
                        }
                        if (ImGui::Selectable("No", false, ImGuiSelectableFlags_DontClosePopups)) {
                            asked = false;
                        }
                    }
                    continue;
                }
                /* Singleplayer's tools have Settings on the bar. */
                if (single && id == G64_PAUSE_ROW_SETTINGS) {
                    continue;
                }
                /* Practice: the same tools as the pause menu's list. */
                if (id == G64_PAUSE_ROW_PRACTICE) {
                    if (ImGui::BeginMenu(netplay_pause_item(i))) {
                        practice_menu();
                        ImGui::EndMenu();
                    }
                    continue;
                }
                /* Checkpoint: the gates this player reached, by their numbers, the checkpoint ticked. */
                if (id == G64_PAUSE_ROW_CHECKPOINT) {
                    fit_next_window();
                    if (ImGui::BeginMenu(netplay_pause_item(i))) {
                        int current, count = netplay_checkpoints(&current);
                        for (int k = 0; k < (count > 0 ? count : 1); k++) {
                            if (ImGui::MenuItem(netplay_checkpoint_name(count > 0 ? k : -1), NULL, k == current)) {
                                netplay_checkpoint_go(count > 0 ? k : -1);
                                netplay_pause_close();
                                set_open(false);
                            }
                        }
                        scroll_marks();
                        ImGui::EndMenu();
                    }
                    continue;
                }
                /* Level select: the levels by their names, gray while this player may not use it. */
                if (id == G64_PAUSE_ROW_LEVELS) {
                    fit_next_window();
                    if (ImGui::BeginMenu(netplay_pause_item(i), netplay_level_select_allowed() != 0)) {
                        int here = netplay_player_level(netplay_me());
                        for (int level = 0; level < NETPLAY_HOST_LEVELS; level++) {
                            if (ImGui::MenuItem(netplay_level_name(level), NULL, level == here)) {
                                if (netplay_unsaved() && level != here) {
                                    send_to_level(netplay_me(), level);
                                    quitBar = true;
                                } else {
                                    netplay_level_select(level);
                                    netplay_pause_close();
                                    set_open(false);
                                }
                            }
                        }
                        scroll_marks();
                        ImGui::EndMenu();
                    }
                    continue;
                }
                if (ImGui::MenuItem(netplay_pause_item(i), NULL, false, !netplay_pause_item_gray(i))) {
                    netplay_pause_pick(i);
                    set_open(false);
                }
            }
            ImGui::EndMenu();
        }
        debug_menu();
        if (netplay_failed()) {
            ImGui::TextDisabled("   %s", netplay_failure());
        }
        bar_version();
        ImGui::EndMainMenuBar();
        return;
    }
#endif
    if (menu_tools_hidden()) {
        /* Playing alone: the cheats, the settings, leaving the game and the log only. Leave asks once more, as in the
           online game. */
        bool gameMenu = soloOffer && bar_menu("Game");
        if (soloOffer) {
            test_item_place("solo's Game menu");
        }
        if (gameMenu) {
            /* g64coopdx: the game's own cheats, the same settings as SINGLEPLAYER's OPTIONS. Each is off at first.
               STUDIO has no cheats: they change the logic, which the timeline's recorded input would not replay. */
            if (!menu_studio()) {
                ImGui::MenuItem("Cheats", NULL, &win.cheats);
                test_item_place("solo's Cheats item");
                ImGui::Separator();
            }
            if (!leaveAsked) {
                if (ImGui::Selectable("Leave", false, ImGuiSelectableFlags_DontClosePopups)) {
                    leaveAsked = true;
                }
                test_item_place("solo's Leave item");
            } else {
                ImGui::TextDisabled("%s", "Leave?");
                if (ImGui::MenuItem("Yes")) {
                    soloLeave = true;
                    set_open(false);
                }
                test_item_place("solo's Yes item");
                if (ImGui::Selectable("No", false, ImGuiSelectableFlags_DontClosePopups)) {
                    leaveAsked = false;
                }
            }
            ImGui::EndMenu();
        }
#ifdef PORT_STUDIO
        {
            static int told = -1;
            if (getenv("G64_TEST_MENU_LOG") && told != menu_studio()) {
                told = menu_studio();
                plog_printf("menu test: the Esc bar has Studio: %s", told ? "yes" : "no");
            }
        }
        /* g64coopdx: STUDIO's own menu (menu_studio): the studio's windows, as weemitt's studio had them. */
        if (menu_studio()) {
            studio_menu();
        }
#endif
        debug_menu();
        bar_version();
        ImGui::EndMainMenuBar();
        return;
    }
#ifdef PORT_STUDIO
    /* The Enhancements and Cheats change the game's logic, which the timeline's recorded input would not replay. */
    studio_menu();
#else
    /* One click opens each of these windows: they are items of the bar itself. */
    ImGui::MenuItem("Enhancements", NULL, &win.enhancements);
    ImGui::MenuItem("Cheats", NULL, &win.cheats);
#endif
    if (ImGui::BeginMenu("Developer")) {
        ImGui::MenuItem("Developer tools", NULL, &win.developer);
        ImGui::MenuItem("Log window", NULL, &win.log);
        ImGui::EndMenu();
    }
    bar_version();
    ImGui::EndMainMenuBar();
}

/* The colour of an actor's name by kind. */
ImU32 label_color(int kind) {
    switch (kind) {
        case PORT_DEBUG_HAND: return IM_COL32(255, 235, 60, 255);
        case PORT_DEBUG_BALL: return IM_COL32(255, 255, 255, 255);
        case PORT_DEBUG_ENEMY: return IM_COL32(255, 120, 120, 255);
        case PORT_DEBUG_PLATFORM: return IM_COL32(120, 170, 255, 255);
        case PORT_DEBUG_COLLECTABLE: return IM_COL32(120, 255, 140, 255);
    }
    return IM_COL32(220, 220, 220, 255);
}

/* Developer, Show object names: a label at each actor near the glove that is on the screen. The position is
   projected with the camera of the latest drawn frame, so the labels follow the picture. */
void draw_object_names() {
    enum { MAX_LABELS = 160, MAX_SHOWN = 100 };
    static PortDebugLabel labels[MAX_LABELS];
    GfxSceneView view;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList *list = ImGui::GetBackgroundDrawList();
    ImVec2 placed[MAX_SHOWN];
    int shown = 0;
    long n;

    if (!gfx_scene_view(&view)) {
        return;
    }
    n = port_debug_labels(labels, MAX_LABELS, (float)cfg->debugRange);
    for (long i = 0; i < n && shown < MAX_SHOWN; i++) {
        float sx, sy, depth;
        ImVec2 box;
        ImVec2 at;
        const char *text = labels[i].name;
        ImVec2 textSize = ImGui::CalcTextSize(text);

        if (!gfx_scene_project(&view, labels[i].pos[0], labels[i].pos[1], labels[i].pos[2], &sx, &sy, &depth)) {
            continue;
        }
        /* Only the picture's own area counts as the screen. */
        if (sx < view.frameX || sx > view.frameX + view.frameW || sy < view.frameY || sy > view.frameY + view.frameH) {
            continue;
        }
        at = ImVec2(sx * size.x, sy * size.y);
        box = ImVec2(at.x - textSize.x * 0.5f, at.y - textSize.y - sc(6.0f));
        /* A label that would lie on one already drawn moves down, to the next free row. */
        for (int tries = 0; tries < 6; tries++) {
            bool clash = false;

            for (int k = 0; k < shown; k++) {
                if (fabsf(placed[k].x - box.x) < textSize.x + sc(8.0f) &&
                    fabsf(placed[k].y - box.y) < textSize.y + sc(2.0f)) {
                    clash = true;
                    break;
                }
            }
            if (!clash) {
                break;
            }
            box.y += textSize.y + sc(3.0f);
        }
        placed[shown++] = box;
        list->AddCircleFilled(at, sc(2.5f), label_color(labels[i].kind));
        list->AddRectFilled(ImVec2(box.x - sc(3.0f), box.y - sc(1.0f)),
                            ImVec2(box.x + textSize.x + sc(3.0f), box.y + textSize.y + sc(1.0f)),
                            IM_COL32(0, 0, 0, 160), sc(2.0f));
        list->AddText(box, label_color(labels[i].kind), text);
    }
}

void save_test_shot(int w, int h) {
#ifdef _WIN32
#define GL_CALL __attribute__((stdcall))
#else
#define GL_CALL
#endif
    typedef void (GL_CALL *ReadPixels)(int, int, int, int, unsigned, unsigned, void *);
    ReadPixels rp = (ReadPixels)SDL_GL_GetProcAddress("glReadPixels");
    const char *path = getenv("WEEMITT_MENU_SHOT");
    unsigned char *px = (unsigned char *)malloc((size_t)w * h * 3);
    FILE *f = fopen(path ? path : "weemitt-menu.ppm", "wb");

    if (rp && px && f) {
        rp(0, 0, w, h, 0x1907 /* GL_RGB */, 0x1401 /* GL_UNSIGNED_BYTE */, px);
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (int y = h - 1; y >= 0; y--) {
            fwrite(px + (size_t)y * w * 3, 3, (size_t)w, f);
        }
    }
    if (f) fclose(f);
    free(px);
}

}  // namespace

/* g64coopdx: the switch for the developer tools, the tooltips and the hint lines (menu.h). The studio build, which is
   the online program, has them off: the menu doesn't show them, and their keys and variables do nothing. The studio's
   own tools follow menu_studio. */
extern "C" int menu_tools_hidden(void) {
#ifdef PORT_STUDIO
    return 1;
#else
    return 0;
#endif
}

/* g64coopdx: the studio's tools are on only in STUDIO (menu.h). */
static bool studioOn;

extern "C" int menu_studio(void) {
#ifdef PORT_STUDIO
    return studioOn;
#else
    return 0;
#endif
}

extern "C" void menu_set_studio(int on) {
    studioOn = on != 0;
}

/* A test: the Esc menu opens with each of the studio's windows asked for (G64_TEST_STUDIO_WINDOWS in platform.c). Only
   STUDIO draws them. */
/* A test: the Esc menu opens with practice's Inspect window (G64_TEST_INSPECT in platform.c). */
/* A test: the Save file window opens on a file, takes the bits and saves (G64_TEST_SAVE_EDIT in platform.c). */
extern "C" void menu_test_save_edit(int file, unsigned levels, unsigned garibs) {
#ifdef PORT_STUDIO
    win.saveFile = true;
    set_open(true);
    plog_printf("practice: the save editor opens on file %d", file + 1);
    save_edit_load(file);
    saveEdit.levels = levels;
    saveEdit.garibs = garibs;
    netplay_save_put(file, levels, garibs);
    save_edit_load(file);
#else
    (void)file;
    (void)levels;
    (void)garibs;
#endif
}

extern "C" void menu_test_inspect(void) {
#ifdef PORT_STUDIO
    win.inspect = true;
    set_open(true);
#endif
}

extern "C" void menu_test_studio_windows(void) {
#ifdef PORT_STUDIO
    cfg->studioSearch = cfg->studioInput = cfg->studioLevel = cfg->studioStates = 1;
    set_open(true);
#endif
}

/* The font at the present scale. */
static void add_fonts() {
    ImFontAtlas *fonts = ImGui::GetIO().Fonts;
    ImFontConfig font;

    font.SizePixels = 13.0f * uiScale;
    font.OversampleH = font.OversampleV = 1;
    font.PixelSnapH = true;
    [[maybe_unused]] ImFont *first = fonts->AddFontDefault(&font);
#ifdef PORT_STUDIO
    /* g64coopdx: the default font first, so it stays the default, then the same font five times as large for the
       texts over the balls (draw_ball_texts). */
    font = ImFontConfig();
    font.SizePixels = 65.0f;
    ballFont = fonts->AddFontDefault(&font);
    plainFont = uiScale == 1.0f ? first : fonts->AddFontDefault();
#endif
}

/* Takes the scale for the window's present size. When it changes, the font, the style and the windows that were
   placed or sized before follow it. Call it before ImGui's frame begins. */
static void fit_scale() {
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float s = size.y / 720.0f < size.x / 960.0f ? size.y / 720.0f : size.x / 960.0f;

    s = floorf(s * 2.0f) * 0.5f;
    s = s < 1.0f ? 1.0f : s > 6.0f ? 6.0f : s;
    if (s == uiScale || size.x <= 0.0f) {
        return;
    }
    float by = s / uiScale;
    uiScale = s;
    if (getenv("G64_TEST_MENU_LOG")) {
        plog_printf("menu test: the windows' scale is %.1f", s);
    }
    ImGui_ImplOpenGL3_DestroyFontsTexture();
    ImGui::GetIO().Fonts->Clear();
    add_fonts();
    ImGui_ImplOpenGL3_CreateFontsTexture();
    ImGui::GetStyle() = baseStyle;
    ImGui::GetStyle().ScaleAllSizes(s);
    for (ImGuiWindow *w : GImGui->Windows) {
        ImVec2 *const parts[] = {&w->Pos, &w->Size, &w->SizeFull, &w->ContentSize};
        for (ImVec2 *v : parts) {
            *v = ImTrunc(ImVec2(v->x * by, v->y * by));
        }
    }
}

extern "C" {

void menu_init(SDL_Window *window, SDL_GLContext gl, Settings *st) {
    gameWindow = window;
    cfg = st;
    settings_path(cfgPath, sizeof(cfgPath));
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = NULL;
    /* No keyboard navigation: the arrow keys and the others go to the game while the menu is open. */
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 4.0f;
    baseStyle = ImGui::GetStyle();
    add_fonts();
    ImGui_ImplSDL2_InitForOpenGL(window, gl);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    plog_ring_enable();
    const char *t = getenv("WEEMITT_MENU_TEST");
    if (t) {
        testFrames = atol(t);
    }
}

void menu_shutdown(void) {
    save_settings();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
}

int menu_handle_event(const SDL_Event *e) {
    if (rebindInput >= 0 && rebindPad) {
        char devName[8];
        bool joy = port_input_device(devName, sizeof(devName)) == PORT_DEVICE_JOYSTICK;
        int code = 0;

        if (joy) {
            if (e->type == SDL_JOYBUTTONDOWN) {
                code = settings_joy_code_from_button(e->jbutton.button);
            } else if (e->type == SDL_JOYAXISMOTION) {
                code = settings_joy_code_from_axis(e->jaxis.axis, e->jaxis.value);
            } else if (e->type == SDL_JOYHATMOTION) {
                code = settings_joy_code_from_hat(e->jhat.hat, e->jhat.value);
            }
        } else if (e->type == SDL_CONTROLLERBUTTONDOWN) {
            code = e->cbutton.button + 1;
        } else if (e->type == SDL_CONTROLLERAXISMOTION) {
            code = settings_pad_code_from_axis(e->caxis.axis, e->caxis.value);
        }
        if (code > 0) {
            if (joy) {
                bind_joy(rebindInput, rebindSlot, code);
            } else {
                bind_pad(rebindInput, rebindSlot, code);
            }
            rebindInput = -1;
            rebindPad = false;
            hold_nav();
            return 1;
        }
    }
    if (rebindDev != 0 && e->type == SDL_KEYDOWN && !e->key.repeat) {
        if (e->key.keysym.scancode != SDL_SCANCODE_ESCAPE) {
            int *mine = rebindDev == 1 ? &cfg->pauseKey : &cfg->stepKey;
            int *other = rebindDev == 1 ? &cfg->stepKey : &cfg->pauseKey;

            /* A key does one thing: the other frame step key gives it up. */
            if (*other == (int)e->key.keysym.scancode) {
                *other = 0;
            }
            *mine = e->key.keysym.scancode;
            settingsDirty = true;
        }
        rebindDev = 0;
        return 1;
    }
#ifdef PORT_STUDIO
    /* g64coopdx: the letter of the chat key arrives as text right after the key: it isn't typed into the line. */
    if (skipText && e->type == SDL_TEXTINPUT) {
        skipText = false;
        return 1;
    }
    if (e->type == SDL_KEYDOWN) {
        skipText = false;
    }
    /* g64coopdx: Y opens the chat's line in an online game, unless the player gave Y to an input. */
    if (e->type == SDL_KEYDOWN && !e->key.repeat && e->key.keysym.scancode == SDL_SCANCODE_Y && !menuOpen &&
        menu_online() && !netplay_failed() && rebindInput < 0 && !forge_typing()) {
        bool bound = false;
        for (int i = 0; i < IN_COUNT; i++) {
            for (int s = 0; s < KEY_SLOTS; s++) {
                bound |= cfg->keys[i][s] == SDL_SCANCODE_Y;
            }
        }
        if (!bound) {
            set_open(true);
            quickChat = true;
            quickFocused = false;
            skipText = SDL_IsTextInputActive() == SDL_TRUE;
            return 1;
        }
    }
#endif
    if (e->type == SDL_KEYDOWN && !e->key.repeat) {
        SDL_Scancode sc = e->key.keysym.scancode;

        if (rebindInput >= 0) {
            if (sc != SDL_SCANCODE_ESCAPE && !rebindPad) {
                bind_key(rebindInput, rebindSlot, sc);
            }
            rebindInput = -1;
            rebindPad = false;
            hold_nav();
            return 1;
        }
#ifdef PORT_STUDIO
        /* g64coopdx: in the Forge, Esc first ends the typing in a field, then closes the palette. Only then it
           opens the menu. */
        if (sc == SDL_SCANCODE_ESCAPE && !menuOpen && forge_typing()) {
            forgeUnfocus = true;
            return 1;
        }
        if (sc == SDL_SCANCODE_ESCAPE && !menuOpen && netplay_active() && netplay_forge_active() &&
            netplay_forge_panel()->palette) {
            netplay_forge_press(NETPLAY_FORGE_CLOSE);
            return 1;
        }
#endif
        if (sc == SDL_SCANCODE_ESCAPE) {
            if (!menu_question_close()) {
                set_open(!menuOpen);
            }
            return 1;
        }
    }
#ifdef PORT_STUDIO
    if (!menuOpen && netplay_active() && netplay_forge_active() && forgeShown) {
        /* g64coopdx: the Forge's panel shows with the menu closed: the mouse works on it, and its number fields take
           the keyboard while one of them is typed in. */
        bool mouse = e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP || e->type == SDL_MOUSEMOTION
                     || e->type == SDL_MOUSEWHEEL;
        bool keys = e->type == SDL_KEYDOWN || e->type == SDL_KEYUP || e->type == SDL_TEXTINPUT;
        if (mouse || keys) {
            ImGui_ImplSDL2_ProcessEvent(e);
        }
        /* A press outside the panel ends the typing there, and applies the number. It picks and drops nothing. */
        if (e->type == SDL_MOUSEBUTTONDOWN && !ImGui::GetIO().WantCaptureMouse && forgeTyping) {
            forgeUnfocus = true;
            return 1;
        }
        return (mouse && e->type != SDL_MOUSEMOTION && ImGui::GetIO().WantCaptureMouse) || (keys && forgeTyping);
    }
    if (!menuOpen && studio_paused() && menu_studio()) {
        /* The studio bar shows while paused: the mouse works on it. */
        ImGui_ImplSDL2_ProcessEvent(e);
        return (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP || e->type == SDL_MOUSEMOTION
                || e->type == SDL_MOUSEWHEEL) && ImGui::GetIO().WantCaptureMouse;
    }
#endif
    if (menuOpen) {
#ifdef PORT_STUDIO
        if (e->type == SDL_KEYDOWN && !e->key.repeat && e->key.keysym.scancode < SDL_NUM_SCANCODES) {
            keysTapped[e->key.keysym.scancode] = 1;
        }
#endif
        ImGui_ImplSDL2_ProcessEvent(e);
        /* Keys that act on the window (F11, Alt+Enter) still reach the platform layer. */
        return e->type != SDL_JOYDEVICEADDED && e->type != SDL_JOYDEVICEREMOVED && e->type != SDL_CONTROLLERDEVICEADDED
               && e->type != SDL_CONTROLLERDEVICEREMOVED && e->type != SDL_KEYDOWN && e->type != SDL_KEYUP && e->type != SDL_QUIT && e->type != SDL_WINDOWEVENT;
    }
    return 0;
}

int menu_is_open(void) {
    return menuOpen;
}

int menu_takes_keys(void) {
#ifdef PORT_STUDIO
    if (forge_typing()) {
        return 1;
    }
#endif
    if (keys_held_back()) {
        return 1;
    }
    if (!menuOpen) {
        return 0;
    }
    if (rebindInput >= 0 || rebindDev != 0) {
        return 1;
    }
#ifdef PORT_STUDIO
    if (quickChat) {
        return 1;
    }
#endif
    return ImGui::GetCurrentContext() != NULL && ImGui::GetIO().WantTextInput;
}

void menu_open(void) {
    set_open(true);
}

void menu_set_open(int open) {
    set_open(open != 0);
}

int menu_rebinding(void) {
    return rebindInput >= 0;
}

int menu_rebinding_pad(void) {
    return rebindInput >= 0 && rebindPad;
}

int menu_osk_open(void) {
#ifdef PORT_STUDIO
    return menuOpen && oskField != 0;
#else
    return 0;
#endif
}

int menu_question_close(void) {
    if (!menuOpen || ImGui::GetCurrentContext() == NULL || GImGui->OpenPopupStack.Size == 0) {
        return 0;
    }
    /* The questions are the only modal popups. The bar's lists are popups too. */
    int last = GImGui->OpenPopupStack.Size - 1;
    ImGuiWindow *w = GImGui->OpenPopupStack[last].Window;
    if (w == NULL || !(w->Flags & ImGuiWindowFlags_Modal)) {
        return 0;
    }
    ImGui::ClosePopupToLevel(last, true);
    return 1;
}

int menu_pad_window(void) {
    return padOpened && menuOpen &&
           (win.graphics || win.audio || win.controls || win.player || win.onlineCheats || win.saveFile);
}

void menu_close_windows(void) {
    memset(&win, 0, sizeof win);
    padOpened = false;
    end_rebind();
}

#ifdef PORT_STUDIO
void menu_open_pad(void) {
    set_open(true);
    padOpened = true;
    padBar = 3;
    padBarMenu = NULL;
    padHeld = nav_held();
}
#endif

void menu_open_window(int which) {
    set_open(true);
    padOpened = true;
    rowWindow = true;
#ifdef PORT_STUDIO
    /* The A that opened the window counts only after it is let go. */
    padHeld = nav_held();
    /* The keyboard types the name at once. A controller gets the on-screen keyboard. */
    nameFocus = which == MENU_WINDOW_PLAYER && port_pad_nav() == 0;
    oskAsked = which == MENU_WINDOW_PLAYER && menu_online() && port_pad_nav() != 0;
    padLight = SDL_GetMouseState(NULL, NULL) != 0 ? 0 : 4;
    /* The window takes the focus and starts on its first item each time. ImGui counts no frames while the menu is
       closed: a window that closed with it would not count as new, and keep the focus its X had. */
    if (ImGui::GetCurrentContext() != NULL) {
        ImGui::FocusWindow(NULL);
        for (ImGuiWindow *w : GImGui->Windows) {
            w->LastFrameActive = -1;
        }
    }
#endif
    win.graphics = which == MENU_WINDOW_GRAPHICS;
    win.audio = which == MENU_WINDOW_AUDIO;
    win.controls = which == MENU_WINDOW_CONTROLS;
    win.player = which == MENU_WINDOW_PLAYER;
    win.onlineCheats = which == MENU_WINDOW_CHEATS;
    win.saveFile = which == MENU_WINDOW_SAVE_FILE;
}

void menu_open_controls(int tab) {
    menu_open_window(MENU_WINDOW_CONTROLS);
    controlsTab = tab == 1 ? 1 : 0;
}

void menu_offer_leave(int on) {
    soloOffer = on != 0;
    soloLeave = false;
}

int menu_take_leave(void) {
    int r = soloLeave ? 1 : 0;
    soloLeave = false;
    return r;
}

void menu_notice(const char *text) {
    show_notice(text);
}

void menu_settings_changed(void) {
    settingsDirty = true;
}

#ifdef PORT_STUDIO
int menu_ask_quit(void) {
    if (quitAsked) {
        return 0;
    }
    quitBar = !menuOpen || quickChat;
    quickChat = false;
    set_open(true);
    quitAsked = 1;
    quitLevel = -2;
    return 1;
}

/* The question that menu_ask_quit asks. Yes closes the window once more, which ends the program. */
static void quit_question() {
    const char *id = "Leave###quit";
    if (quitAsked == 0) {
        return;
    }
    if (quitAsked == 1) {
        quitAsked = 2;
        ImGui::OpenPopup(id);
    }
    ImVec2 all = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(all.x * 0.5f, all.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal(id, NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::TextUnformatted(netplay_leave_question());
        if (ImGui::Button("Yes")) {
            if (quitLevel != -2) {
                netplay_cheat_send(quitTarget, quitLevel);
                quitLevel = -2;
                ImGui::CloseCurrentPopup();
                netplay_pause_close();
            } else {
                SDL_Event q;
                memset(&q, 0, sizeof q);
                q.type = SDL_QUIT;
                SDL_PushEvent(&q);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("No")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::EndPopup();
        return;
    }
    quitAsked = 0;
    quitLevel = -2;
    if (quitBar) {
        set_open(false);
    }
}

/* g64coopdx: the controller moves in a menu that a controller opened: the pause menu's Menu and Settings, and the
   start screen's bars. Its D-pad (or stick) and A reach ImGui as a gamepad's, from the controller's own mapping. B is
   not given: it closes the menu (platform.c). Nothing reaches ImGui while a Controls window waits for a button or the
   chat's line is open. */
static void pad_nav_feed() {
    static const struct {
        int bit;
        ImGuiKey key;
    } keys[] = {{G64_PAD_UP, ImGuiKey_GamepadDpadUp},       {G64_PAD_DOWN, ImGuiKey_GamepadDpadDown},
                {G64_PAD_LEFT, ImGuiKey_GamepadDpadLeft},   {G64_PAD_RIGHT, ImGuiKey_GamepadDpadRight},
                {G64_PAD_A, ImGuiKey_GamepadFaceDown}};
    ImGuiIO &io = ImGui::GetIO();
    int now = 0;

    /* The keyboard closes when its field is no longer drawn. */
    if (oskField != 0 && !oskSeen) {
        oskField = 0;
    }
    oskSeen = false;
    padANew = false;
    /* A window that opens shows which of its items has the controller, once ImGui has chosen the first one. */
    if (padLight > 0 && menuOpen && padOpened && GImGui->NavId != 0) {
        padLight--;
        GImGui->NavDisableHighlight = false;
        GImGui->NavDisableMouseHover = true;
    }
    if (oskField != 0 && menuOpen) {
        /* The keyboard has the controller: ImGui gets nothing from it. A move repeats every quarter second while it
           is held. */
        static Uint32 at;
        int held = port_pad_nav(), edge = held & ~oskHeld, dirs = held & (G64_PAD_UP | G64_PAD_DOWN | G64_PAD_LEFT |
                                                                            G64_PAD_RIGHT), press = 0;
        if (dirs != 0 && ((edge & dirs) || SDL_GetTicks() - at > 250)) {
            press |= (dirs & G64_PAD_UP)     ? G64_OSK_UP
                     : (dirs & G64_PAD_DOWN) ? G64_OSK_DOWN
                     : (dirs & G64_PAD_LEFT) ? G64_OSK_LEFT
                                             : G64_OSK_RIGHT;
            at = SDL_GetTicks();
        }
        press |= (edge & G64_PAD_A ? G64_OSK_A : 0) | (edge & G64_PAD_B ? G64_OSK_B : 0) |
                 (edge & G64_PAD_START ? G64_OSK_START : 0);
        if (press != 0 && g64_osk_press(&gameOsk, press)) {
            snprintf(oskBuf, oskSize, "%s", gameOsk.text);
            if (getenv("G64_TEST_MENU_LOG")) {
                plog_printf("menu test: the keyboard's text: %s", gameOsk.text);
            }
        }
        oskHeld = held;
        /* The buttons that are down count as held for ImGui once the keyboard closes. */
        padHeld = held;
    } else if (menuOpen && padOpened && !quickChat && !menu_rebinding()) {
        int pads = port_pad_nav(), typed = key_nav();
        now = pads | typed;
        oskHeld = pads;
        padHeld &= now;
        /* A key that types, or is half of Alt+Enter, moves nothing until it is let go. */
        if (io.WantTextInput || (SDL_GetModState() & KMOD_ALT)) {
            padHeld |= typed & ~pads;
        }
        now &= ~padHeld;
        if (now != 0) {
            padBar = 0;
        }
        if ((now & pads & G64_PAD_A) && !(padFed & G64_PAD_A)) {
            padANew = true;
            padANav = GImGui->NavId;
            padAActive = GImGui->ActiveId;
        }
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    } else {
        padHeld = 0;
        padBar = 0;
    }
    memset(keysTapped, 0, sizeof keysTapped);
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        bool down = (now & keys[i].bit) != 0;
        if (down != ((padFed & keys[i].bit) != 0)) {
            io.AddKeyEvent(keys[i].key, down);
        }
    }
    padFed = now;
    /* A test: G64_TEST_MENU_LOG=1 says which of the menu's windows are open when that changes
       (tests/rom/pause_window.py). */
    if (getenv("G64_TEST_MENU_LOG")) {
        static const struct {
            const char *name;
            const bool *on;
        } shown[] = {{"Graphics", &win.graphics}, {"Audio", &win.audio},     {"Controls", &win.controls},
                     {"Player", &win.player},     {"Players", &win.players}, {"Chat", &win.chat},
                     {"Cheats", &win.onlineCheats}, {"Mod options", &win.modOptions},
                     {"Custom", &win.customOptions}, {"Save file", &win.saveFile},
                     {"Log", &win.log}};
        static char was[160];
        char line[160] = "";
        for (size_t i = 0; i < sizeof shown / sizeof shown[0]; i++) {
            if (*shown[i].on) {
                snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s", line[0] ? ", " : "", shown[i].name);
            }
        }
        if (strcmp(line, was) != 0) {
            snprintf(was, sizeof was, "%s", line);
            plog_printf("menu test: windows open: %s", line[0] ? line : "none");
        }
    }
}
#endif

void menu_draw(SDL_Window *window) {
    frameCount++;
    rebindDrawn = false;
#ifdef PORT_STUDIO
    {
        static long chatAt = -2;
        static long onlineFrames;
        if (chatAt == -2) {
            chatAt = getenv("G64_TEST_CHAT_FOCUS") ? atol(getenv("G64_TEST_CHAT_FOCUS")) : -1;
        }
        if (menu_online() && onlineFrames + 1 == chatAt) {
            set_open(true);
            win.chat = true;
            chatFocus = true;
        }
        if (cheatMarks < 0) {
            cheatMarks = getenv("G64_TEST_CHEATS") ? atoi(getenv("G64_TEST_CHEATS")) : 0;
        }
        if (menu_online() && ++onlineFrames == cheatMarks) {
            set_open(true);
            win.onlineCheats = true;
        }
        /* Singleplayer's CHEATS opens the Cheats window when its game starts. A controller that chose the level moves in
           the window, and the game gets nothing from it until B or Start closes the window (read_input). */
        static bool wasOnline;
        bool online = menu_online();
        if (online && !wasOnline && netplay_single() == NETPLAY_SINGLE_CHEATS) {
            if (port_pad_last()) {
                menu_open_window(MENU_WINDOW_CHEATS);
            } else {
                set_open(true);
                win.onlineCheats = true;
            }
        }
        wasOnline = online;
    }
    g64_bots_frame();
    g64_glod_frame();
#endif
    if (menu_tools_hidden()) {
        cfg->showCollision = cfg->collisionDepth = cfg->showNames = cfg->pauseLogic = 0;
        cfg->debugPad = DEBUGPAD_OFF;
    }
    if (testFrames >= 0 && frameCount == testFrames) {
        /* WEEMITT_MENU_WINDOWS=none keeps the menu closed and =developer opens only the Developer window. A list
           such as graphics,audio,cheats opens those windows (also controls, enhancements, log, and in the studio
           level and states). */
        const char *which = getenv("WEEMITT_MENU_WINDOWS");
        /* WEEMITT_OVERLAYS=collision,depth,names,pause turns the Developer window's tools on. */
        const char *tools = getenv("WEEMITT_OVERLAYS");

        if (menu_tools_hidden()) {
            tools = NULL;
        }
        if (which == NULL || strcmp(which, "none") != 0) {
            set_open(true);
            if (which != NULL && !strcmp(which, "developer") && !menu_tools_hidden()) {
                win.developer = true;
            } else if (which != NULL && strchr(which, ',') != NULL) {
                win.graphics = strstr(which, "graphics") != NULL;
                win.audio = strstr(which, "audio") != NULL;
                win.controls = strstr(which, "controls") != NULL;
                win.enhancements = strstr(which, "enhancements") != NULL;
                win.cheats = strstr(which, "cheats") != NULL;
                win.log = strstr(which, "log") != NULL;
                cfg->studioLevel = strstr(which, "level") != NULL;
                cfg->studioStates = strstr(which, "states") != NULL;
            } else {
                win.graphics = win.audio = win.controls = win.enhancements = win.cheats = win.developer = win.log = true;
                win.players = win.chat = win.player = true;
                showFps = true;
            }
        }
        if (tools != NULL) {
            cfg->showCollision = strstr(tools, "collision") != NULL;
            cfg->collisionDepth = strstr(tools, "depth") != NULL;
            cfg->showNames = strstr(tools, "names") != NULL;
            cfg->pauseLogic = strstr(tools, "pause") != NULL;
        }
        plog_printf("menu test: the log window shows the latest lines");
    }
    bool notice = noticeText[0] && SDL_GetTicks() < noticeUntil;
#ifdef PORT_STUDIO
    /* The name tags wait while the pause menu's pane shows: the pane is over the picture. */
    bool tags = menu_online() && netplay_name_tags() && !netplay_failed() && !netplay_pause_shown();
    /* The texts over the balls wait while the pause menu's pane shows, as the name tags do. */
    bool ballTexts = menu_online() && netplay_ball_texts() && !netplay_failed() && !netplay_pause_shown();
    bool practiceHud = menu_online() && netplay_practice() && netplay_practice_hud();
    bool practiceTrainers = menu_online() && netplay_practice() && netplay_practice_trainers_on() &&
                            !netplay_pause_shown();
    float ghostAt[3];
    bool practiceGhost = menu_online() && netplay_practice() && !netplay_pause_shown() && netplay_practice_ghost(ghostAt);
    int flash = menu_online() ? netplay_flash() : 0;
    /* The Forge's panel and marks wait while the pause menu's pane shows, as the name tags do. */
    bool forge = menu_online() && (netplay_forge_active() || netplay_forge_waiting()) && !netplay_failed() &&
                 !netplay_pause_shown();
    if (!forge) {
        forgeShown = forgeTyping = false;
    }
    /* An Archipelago run's notice draws over solo's picture too (draw_ap_notice). */
    bool apNotice = g64_launcher_ap() && ap_client_notice_waiting();
    /* The pause menu in a style other than the game's own draws here (g64pausestyles.cpp). */
    bool pauseStyled = menu_online() && !netplay_failed() && g64_pause_styles_wanted();
    /* The program's version shows while the pause menu does. The open bar has it too, and its windows may lie there. */
    bool pauseVersion = menu_online() && netplay_pause_shown() && !menuOpen;
    {
        /* Its status draws over solo's picture too (draw_ap_status). */
        G64ApHud apHud;
        if (g64_launcher_ap() && ap_status_shows(&apHud, G64ApHudInfo(&apHud) != 0)) {
            apNotice = true;
        }
    }
    if (!menuOpen && !showFps && !rec_active() && !cfg->showNames && !cfg->pauseLogic && testFrames < 0
        && !studio_paused() && !tags && !ballTexts && !forge && !notice && !apNotice && flash == 0
        && !pauseStyled && !pauseVersion && !practiceHud && !practiceGhost && !practiceTrainers) {
        return;
    }
#else
    if (!menuOpen && !showFps && !rec_active() && !cfg->showNames && !cfg->pauseLogic && testFrames < 0 && !notice) {
        return;
    }
#endif
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    fit_scale();
#ifdef PORT_STUDIO
    pad_nav_feed();
#endif
    ImGui::NewFrame();
    /* A text field (the chat's line, a number typed in a window) needs SDL's text input, which the backend no longer
       turns on. The start screen turns it off when it ends (g64launcher.cpp). It stays on after this. */
    if (ImGui::GetIO().WantTextInput && !SDL_IsTextInputActive()) {
        SDL_StartTextInput();
    }
#ifdef PORT_STUDIO
    for (bool &b : studioShown) {
        b = false;
    }
    if (tags) {
        draw_name_tags();
    }
    if (ballTexts) {
        draw_ball_texts();
    }
    if (practiceGhost) {
        draw_practice_ghost();
    }
    if (practiceHud) {
        PlainLook plain;
        draw_practice_hud();
    }
    if (practiceTrainers) {
        PlainLook plain;
        draw_practice_trainers();
    }
    if (menu_online() && netplay_practice()) {
        draw_practice_menu();
        if (netplay_practice_take_save_file()) {
            /* Over the pause menu, which stops the game and leaves the keys and the controller to the window. */
            if (!netplay_pause_open()) {
                netplay_pause_toggle();
            }
            menu_open_window(MENU_WINDOW_SAVE_FILE);
        }
    }
    if (flash > 0) {
        /* Non-stop's flash over a move between instances, over the whole picture. */
        ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize,
                                                      IM_COL32(255, 255, 255, flash));
    }
    if (pauseStyled) {
        g64_pause_styles_draw();
    }
#ifdef PORT_STUDIO
    if (pauseVersion) {
        /* The program's version in the pause menu, at the picture's bottom right, in every style. */
        const char *v = g64_version();
        ImVec2 size = ImGui::CalcTextSize(v), all = ImGui::GetIO().DisplaySize;
        ImVec2 at(all.x - size.x - sc(12.0f), all.y - size.y - sc(10.0f));

        ImGui::GetForegroundDrawList()->AddText(ImVec2(at.x + sc(1.0f), at.y + sc(1.0f)), IM_COL32(0, 0, 0, 200), v);
        ImGui::GetForegroundDrawList()->AddText(at, IM_COL32(235, 235, 245, 230), v);
    }
#endif
    draw_ap_notice();
    draw_ap_status();
    if (forge) {
        float barRoom = menuOpen ? sc(34.0f) : 0.0f;
        PlainLook plain;
        forge_panel(barRoom);
    }
    if (menu_osk_open()) {
        osk_window();
    }
    if (menuOpen && quickChat) {
        quick_chat_window();
    } else
#endif
    if (menuOpen) {
        menu_bar();
#ifdef PORT_STUDIO
        /* A pick closed the bar's list, and ImGui left the controller with no choice: the bar has it again. */
        if (padOpened && GImGui->OpenPopupStack.Size == 0 && GImGui->NavId == 0 && no_windows()) {
            padBar = 3;
        }
        /* ImGui looks for a window's first item once, in its first frame. The Cheats window's items may all be disabled
           then: it looks again. */
        if (padLight > 0 && GImGui->NavId == 0 && GImGui->NavWindow != NULL && !GImGui->NavInitRequest) {
            ImGui::NavInitWindow(GImGui->NavWindow, false);
        }
#endif
        /* Fresh windows start in a tidy cascade below the bar. */
        ImGui::SetNextWindowPos(sc(20, 40), ImGuiCond_FirstUseEver);
        if (win.graphics) graphics_window();
        ImGui::SetNextWindowPos(sc(20, 262), ImGuiCond_FirstUseEver);
        if (win.audio) audio_window();
        ImGui::SetNextWindowPos(sc(480, 40), ImGuiCond_FirstUseEver);
        if (win.controls) controls_window();
#ifdef PORT_STUDIO
        {
            /* g64coopdx: in a small window the Player window starts inside it. */
            float right = ImGui::GetIO().DisplaySize.x - sc(330.0f);
            right = right > sc(480.0f) ? sc(480.0f) : right < sc(10.0f) ? sc(10.0f) : right;
            ImGui::SetNextWindowPos(ImVec2(right, sc(300.0f)),
                                    ImGuiCond_FirstUseEver);
        }
        if (win.player) player_window();
#endif
        /* g64coopdx: not in an online game (menu_online), and not where the tools are hidden. */
        if (!menu_online() && !menu_tools_hidden()) {
            ImGui::SetNextWindowPos(sc(20, 410), ImGuiCond_FirstUseEver);
            if (win.enhancements) enhancements_window();
            ImGui::SetNextWindowPos(sc(20, 560), ImGuiCond_FirstUseEver);
            if (win.cheats) cheats_window();
            ImGui::SetNextWindowPos(sc(250, 40), ImGuiCond_FirstUseEver);
            if (win.developer) developer_window();
        }
        /* g64coopdx: solo (CONTINUE, NEW GAME and an Archipelago run) has the Cheats window in its Game menu. STUDIO
           has none: the timeline's input would not replay a cheat. */
        if (!menu_online() && menu_tools_hidden() && soloOffer && !menu_studio()) {
            ImGui::SetNextWindowPos(sc(20, 40), ImGuiCond_FirstUseEver);
            if (win.cheats) cheats_window();
        }
        if (win.log) log_window();
#ifdef PORT_STUDIO
        /* g64coopdx: the studio's windows show in STUDIO only (menu_studio). */
        if (!menu_online() && menu_studio()) {
            if (cfg->studioLevel) studio_level_window();
            if (cfg->studioStates) studio_states_window();
            studioShown[2] = cfg->studioLevel != 0;
            studioShown[3] = cfg->studioStates != 0;
        }
        if (menu_online()) {
            /* In a small window the Players window starts at the top left: the Cheats window takes the right. */
            bool small = ImGui::GetIO().DisplaySize.x < sc(900.0f);
            ImGui::SetNextWindowPos(small ? sc(10, 40) : sc(250, 300), ImGuiCond_FirstUseEver);
            if (win.players) players_window();
            else kickAsked = -1;
            /* The chat's line stays inside a small window: the window starts 280 points above its bottom. */
            float chatY = ImGui::GetIO().DisplaySize.y - sc(280.0f);
            chatY = chatY < sc(40.0f) ? sc(40.0f) : chatY > sc(420.0f) ? sc(420.0f) : chatY;
            ImGui::SetNextWindowPos(ImVec2(sc(20.0f), chatY), ImGuiCond_FirstUseEver);
            /* A Chat window that opens gives its line the keyboard. */
            if (win.chat && !chatWasOpen) {
                chatFocus = true;
            }
            chatWasOpen = win.chat;
            if (win.chat) chat_window();
            /* Each of these starts at the right edge (place_at_right). */
            auto at_right = []() {
                ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - sc(10.0f), sc(30.0f)),
                                        ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
            };
            if (win.onlineCheats && netplay_cheats_offered()) {
                at_right();
                online_cheats_window();
            }
            if (win.modOptions && netplay_has_options()) {
                at_right();
                mod_options_window();
            }
            if (win.customOptions && netplay_custom_shows()) {
                at_right();
                custom_options_window();
            }
            if (win.saveFile && netplay_practice()) {
                at_right();
                save_file_window();
            }
            if (win.inspect && netplay_practice()) {
                inspect_window();
            } else {
                netplay_practice_inspect_off();
            }
        }
#endif
        /* The window that a row opened is closed with its X: the page or the pause menu under it takes the keys and
           the mouse again. A window that the bar opened since, or an open list of the bar, keeps the menu. */
        if (rowWindow && GImGui->OpenPopupStack.Size == 0 && no_windows()) {
            set_open(false);
        }
#ifdef PORT_STUDIO
        quit_question();
        /* The Controls window starts on its first tab, and may turn to the other one: its first item is gone then. */
        if (padLight > 0 && GImGui->NavId != 0 && !GImGui->NavIdIsAlive) {
            GImGui->NavId = 0;
        }
#endif
    }
    /* The Controls window was closed or shows its other tab: it waits no more. */
    if (rebindInput >= 0 && !rebindDrawn) {
        end_rebind();
    }
#ifdef PORT_STUDIO
    if ((menuOpen || studio_paused()) && !menu_online() && menu_studio()) {
        studio_bar();
        if (cfg->studioSearch) studio_search_window();
        if (cfg->studioInput) studio_input_window();
        studioShown[0] = true;
        studioShown[4] = cfg->studioSearch != 0;
        studioShown[5] = cfg->studioInput != 0;
    }
    if (menuOpen && !menu_online() && getenv("G64_TEST_MENU_LOG")) {
        /* A test: which of the studio's parts draw while the Esc menu is open (tests/rom/menu.py). */
        static char told[200];
        char now[200];
        snprintf(now, sizeof now, "bar %d, Start a level %d, States %d, Points and search %d, Input %d",
                 studioShown[0], studioShown[2], studioShown[3], studioShown[4], studioShown[5]);
        if (strcmp(now, told) != 0) {
            snprintf(told, sizeof told, "%s", now);
            plog_printf("menu test: the studio's parts: %s", now);
        }
    }
#endif
    if (showFps) {
        char text[48];

        snprintf(text, sizeof(text), cfg->fpsCap > 0 ? "%.0f FPS (cap %d)" : "%.0f FPS", ImGui::GetIO().Framerate, cfg->fpsCap);
        /* The overlay texts lie under the menu's windows (the background list). */
        ImGui::GetBackgroundDrawList()->AddText(sc(8.0f, menuOpen ? 28.0f : 6.0f), IM_COL32(255, 255, 0, 255), text);
    }
    if (cfg->showNames) {
        draw_object_names();
    }
    if (cfg->pauseLogic) {
        char text[96];
        ImVec2 size = ImGui::GetIO().DisplaySize;
        float top = sc(menuOpen ? 26.0f : 4.0f);
        ImVec2 textSize;

        snprintf(text, sizeof(text), "PAUSED   %s: step   %s: resume", key_name(cfg->stepKey), key_name(cfg->pauseKey));
        textSize = ImGui::CalcTextSize(text);
        ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2((size.x - textSize.x) * 0.5f - sc(6.0f), top),
                                                      ImVec2((size.x + textSize.x) * 0.5f + sc(6.0f),
                                                             top + textSize.y + sc(4.0f)),
                                                      IM_COL32(0, 0, 0, 170), sc(3.0f));
        ImGui::GetBackgroundDrawList()->AddText(ImVec2((size.x - textSize.x) * 0.5f, top + sc(2.0f)),
                                                IM_COL32(255, 200, 60, 255), text);
    }
    if (rec_active()) {
        /* The marker sits at the right edge, so it never covers the FPS text. */
        float x = ImGui::GetIO().DisplaySize.x - sc(44.0f);

        ImGui::GetBackgroundDrawList()->AddCircleFilled(ImVec2(x, sc(menuOpen ? 36.0f : 14.0f)), sc(5.0f),
                                                        IM_COL32(230, 30, 30, 255));
        ImGui::GetBackgroundDrawList()->AddText(ImVec2(x + sc(10.0f), sc(menuOpen ? 28.0f : 6.0f)),
                                                IM_COL32(255, 255, 255, 255), "REC");
    }
#ifdef PORT_STUDIO
    if (menu_online() && netplay_host_silent()) {
        /* g64coopdx: the host has sent nothing for a while. An hourglass in the top left corner until it does. */
        float s = ImGui::GetTextLineHeight();
        ImVec2 c(s * 1.6f, sc(menuOpen ? 34.0f : 6.0f) + s * 1.6f);
        ImGui::GetForegroundDrawList()->AddCircleFilled(c, s * 1.2f, IM_COL32(0, 0, 0, 170), 20);
        forge_hourglass(ImGui::GetForegroundDrawList(), c, s * 0.7f, IM_COL32(255, 200, 60, 255));
    }
#endif
    if (notice) {
        /* menu_notice: a line in a box at the top middle, over everything. */
        ImVec2 size = ImGui::GetIO().DisplaySize;
        ImVec2 textSize = ImGui::CalcTextSize(noticeText);
        float top = sc(30.0f);

        ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2((size.x - textSize.x) * 0.5f - sc(8.0f), top),
                                                      ImVec2((size.x + textSize.x) * 0.5f + sc(8.0f),
                                                             top + textSize.y + sc(8.0f)),
                                                      IM_COL32(60, 20, 20, 230), sc(4.0f));
        ImGui::GetForegroundDrawList()->AddText(ImVec2((size.x - textSize.x) * 0.5f, top + sc(4.0f)),
                                                IM_COL32(255, 230, 200, 255), noticeText);
    }
    ImGui::Render();
#ifdef PORT_STUDIO
    /* The backend polls SDL's controller itself while the flag is on: it is on only between the feed and here. */
    ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    ImGui::GetIO().BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
#endif
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (testFrames >= 0 && frameCount == testFrames + 3) {
        int w, h;
        const char *rects = getenv("WEEMITT_MENU_RECTS");

        SDL_GL_GetDrawableSize(window, &w, &h);
        save_test_shot(w, h);
        if (rects != NULL) {
            /* Test option: the menu's windows as "NAME X Y W H" lines, after a "display W H" line. */
            FILE *f = fopen(rects, "w");

            if (f != NULL) {
                fprintf(f, "display %.0f %.0f\n", ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
                for (int i = 0; i < placedCount; i++) {
                    if (placed[i].frame >= frameCount - 1) {
                        fprintf(f, "%s|%.0f %.0f %.0f %.0f\n", placed[i].name, placed[i].pos.x, placed[i].pos.y,
                                placed[i].size.x, placed[i].size.y);
                    }
                }
                fclose(f);
            }
        }
        SDL_Event q;
        q.type = SDL_QUIT;
        SDL_PushEvent(&q);
    }
}

}  // extern "C"
