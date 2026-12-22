/* A made-up installed program for the updater's whole path (tests/net/update_live.py). It runs the real updater
 * (src/update/update.h) from its own folder, as the window program does, and writes what it sees to result.txt
 * there:
 *
 * - When version.txt next to it says "old", it waits for the bar, chooses it, waits for the install and restarts.
 *   Each new value of the bar is a line "bar: VALUE". A failure ends it with "end: VALUE".
 * - When version.txt says "new", it is the restarted program: it runs the start's cleanup and writes
 *   "restarted: new".
 *
 * The test server and the key come from the test variables (update.h). G64_UPDATE_TEST_USER is the user folder.
 * LIVE_VERSION is the version the program reports (dev+test without it). LIVE_HOLD=1 holds the install as a game
 * does (g64_update_hold) for 3 seconds after the download, and writes "held: old" when nothing changed then. */
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/update/update.h"

static char dir[1024];

static void say(const char *line) {
    char path[1100];
    FILE *f;
    snprintf(path, sizeof path, "%sresult.txt", dir);
    f = fopen(path, "ab");
    if (f) {
        fprintf(f, "%s\n", line);
        fclose(f);
    }
}

static void pause_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

int main(int argc, char **argv) {
    char path[1100], version[16] = "", line[64], last[32] = "";
    const char *user = getenv("G64_UPDATE_TEST_USER");
    FILE *f;
    size_t n;
    int k;
#ifdef _WIN32
    DWORD len = GetModuleFileNameA(NULL, dir, sizeof dir);
    if (len == 0 || len >= sizeof dir)
        return 2;
    while (len && dir[len - 1] != '\\' && dir[len - 1] != '/')
        len--;
    dir[len] = 0;
#else
    ssize_t len = readlink("/proc/self/exe", dir, sizeof dir - 1);
    if (len <= 0)
        return 2;
    while (len && dir[len - 1] != '/')
        len--;
    dir[len] = 0;
#endif
    const char *version_of = getenv("LIVE_VERSION");
    int holding = getenv("LIVE_HOLD") != NULL, heldAt = -1;
    if (!user)
        return 2;
    if (!version_of)
        version_of = "dev+test";
    snprintf(path, sizeof path, "%sversion.txt", dir);
    f = fopen(path, "rb");
    if (f) {
        n = fread(version, 1, sizeof version - 1, f);
        version[n] = 0;
        fclose(f);
    }
    if (!strncmp(version, "new", 3)) {
        g64_update_start(argc, argv, "dev+test", dir, user, 0);
        say("restarted: new");
        return 0;
    }
    g64_update_start(argc, argv, version_of, dir, user, 1);
    for (k = 0; k < (getenv("LIVE_VERSION") ? 500 : 6000); k++) {
        char value[32];
        int shown = g64_update_bar(value, sizeof value);
        if (shown && strcmp(value, last) != 0) {
            snprintf(last, sizeof last, "%s", value);
            /* The percent shows as one line: the test only needs to know that it showed. */
            if (!strchr(value, '%') || !strcmp(value, "0%")) {
                snprintf(line, sizeof line, "bar: %s", value);
                say(line);
            }
            if (value[0] == 'v') {
                if (holding)
                    g64_update_hold(1);
                g64_update_choose();
            }
            if (!strcmp(value, "FAILED") || !strcmp(value, "NO ACCESS")) {
                snprintf(line, sizeof line, "end: %s", value);
                say(line);
                g64_update_stop();
                return 1;
            }
        }
        if (holding && heldAt < 0 && !strcmp(last, "100%"))
            heldAt = k;
        if (holding && heldAt >= 0 && k - heldAt >= 300) {
            /* 3 seconds after the download: the install still waits, and the files are the old ones. */
            char v[16] = "";
            snprintf(path, sizeof path, "%sversion.txt", dir);
            f = fopen(path, "rb");
            if (f) {
                n = fread(v, 1, sizeof v - 1, f);
                v[n] = 0;
                fclose(f);
            }
            if (!strcmp(last, "100%") && !strncmp(v, "old", 3))
                say("held: old");
            holding = 0;
            g64_update_hold(0);
        }
        if (g64_update_ready()) {
            say("ready");
            if (g64_update_restart() == 0)
                return 0;
            say("end: no restart");
            return 1;
        }
        pause_ms(10);
    }
    say(last[0] ? "end: timed out" : "end: no bar");
    g64_update_stop();
    return 1;
}
