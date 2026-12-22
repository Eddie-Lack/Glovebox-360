/* The updater (docs/updates.md). At the start a thread asks GitHub for the newest release. When it is newer than this
 * build, the start screen's first page shows the bar UPDATE with its version. A on the bar downloads the release's
 * archive for this install, checks it against the signed SHA256SUMS, unpacks it, puts its files in the program's
 * folder and starts the new program. Nothing here ever waits on the network: the window's thread only reads the
 * state.
 *
 * Builds that aren't releases (a version with a plus sign, or dev) don't check. Only they read the test variables:
 * G64_UPDATE_TEST_URL (the base of a test server: BASE/releases, BASE/download/TAG/NAME; http:// is allowed),
 * G64_UPDATE_TEST_KEY (the public key in hex), G64_UPDATE_TEST_VERSION (the version this build pretends to be) and
 * G64_UPDATE_TEST_BUILD (the download this install pretends to come from). */
#ifndef G64_UPDATE_H
#define G64_UPDATE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* At the program's start: keeps the command line for the restart, removes the .old files of the last update, and
   starts the check when check is 1. programDir and userDir end with a slash. */
void g64_update_start(int argc, char **argv, const char *version, const char *programDir, const char *userDir,
                      int check);
/* Starts the check now when it hasn't run (the setting was turned on). */
void g64_update_check_now(void);
/* 1 when the bar shows, with its value in value: the version, the download's percent, INSTALLING, FAILED or
   NO ACCESS. */
int g64_update_bar(char *value, size_t cap);
/* A on the bar: the download and the install start, or start again after a failure. */
void g64_update_choose(void);
/* 1 when the new program is in place: the start screen closes, and the program calls g64_update_restart. */
int g64_update_ready(void);
/* Starts the new program with the same command line. On Linux it takes this process's place; on Windows it starts,
   and this program then ends. Returns 0 when the new program started (Windows), or -1. */
int g64_update_restart(void);
/* 1 while a game plays: a download that ends waits before it installs, until the start screen shows again (0). */
void g64_update_hold(int held);
/* At the program's end: stops a check or a download. An install that has begun is waited for. */
void g64_update_stop(void);

#ifdef __cplusplus
}
#endif

#endif
