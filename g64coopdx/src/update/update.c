/* The updater's thread and state (update.h). */
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif

#include "update.h"
#include "upcore.h"
#include "upkey.h"
#include "upnet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mbedtls/sha256.h>

#include "../../weemitt/src/port/u8file.h"

#define REPO "Eddie-Lack/Glovebox-360"
#define LIST_URL "https://api.github.com/repos/" REPO "/releases?per_page=1"
#define DOWNLOAD_URL "https://github.com/" REPO "/releases/download/"

enum { S_NONE, S_CHECKING, S_AVAILABLE, S_DOWNLOADING, S_INSTALLING, S_FAILED, S_NO_ACCESS, S_READY };

#ifdef _WIN32
typedef CRITICAL_SECTION Lock;
static void lock_init(Lock *l) { InitializeCriticalSection(l); }
static void lock(Lock *l) { EnterCriticalSection(l); }
static void unlock(Lock *l) { LeaveCriticalSection(l); }
#else
typedef pthread_mutex_t Lock;
static void lock_init(Lock *l) { pthread_mutex_init(l, NULL); }
static void lock(Lock *l) { pthread_mutex_lock(l); }
static void unlock(Lock *l) { pthread_mutex_unlock(l); }
#endif

static struct {
    int ready; /* g64_update_start has run */
    Lock lock;
    int state, checked, running;
    volatile int cancel;
    volatile int held; /* g64_update_hold */
    unsigned long long got;
    long long total;
    char tag[UP_TAG_MAX];
    char version[64];
    char asset[UP_ASSET_MAX];
    char base[256]; /* the test server's base, or empty */
    uint8_t key[32];
    char programDir[512], userDir[512];
    int argc;
    char **argv;
    char self[UP_DIR_MAX];
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
#endif
} up;

static void set_state(int s) {
    lock(&up.lock);
    up.state = s;
    unlock(&up.lock);
}

/* ---- The check ---- */

typedef struct Buffer {
    char *data;
    size_t len, cap;
} Buffer;

static int to_buffer(void *ctx, const uint8_t *data, size_t len) {
    Buffer *b = ctx;
    if (len > b->cap - b->len)
        return -1;
    memcpy(b->data + b->len, data, len);
    b->len += len;
    return 0;
}

static int get_text(const char *url, Buffer *b, size_t cap, const char *accept) {
    UpGet g;
    b->data = malloc(cap + 1);
    b->len = 0;
    b->cap = cap;
    if (!b->data)
        return -1;
    memset(&g, 0, sizeof g);
    g.data = to_buffer;
    g.ctx = b;
    g.max = cap;
    g.accept = accept;
    g.allowHttp = up.base[0] != 0;
    g.cancel = &up.cancel;
    if (up_get(url, &g) != 0) {
        free(b->data);
        b->data = NULL;
        return -1;
    }
    b->data[b->len] = 0;
    return 0;
}

static void download_url(char *out, size_t cap, const char *name) {
    if (up.base[0])
        snprintf(out, cap, "%s/download/%s/%s", up.base, up.tag, name);
    else
        snprintf(out, cap, DOWNLOAD_URL "%s/%s", up.tag, name);
}

static void check_job(void) {
    char url[UP_URL_MAX], tag[UP_TAG_MAX];
    Buffer b;
    int newer = 0;
    if (up.base[0])
        snprintf(url, sizeof url, "%s/releases", up.base);
    else
        snprintf(url, sizeof url, "%s", LIST_URL);
    if (get_text(url, &b, UP_JSON_MAX, "application/vnd.github+json") == 0) {
        if (up_release_parse(b.data, b.len, tag, sizeof tag) == 0 && up_version_newer(tag, up.version) == 1) {
            lock(&up.lock);
            strcpy(up.tag, tag);
            unlock(&up.lock);
            newer = 1;
        }
        free(b.data);
    }
    /* No answer, a bad answer or no newer release: the start screen shows nothing. */
    set_state(newer ? S_AVAILABLE : S_NONE);
}

/* ---- The install ---- */

typedef struct Download {
    FILE *f;
    mbedtls_sha256_context sha;
} Download;

static int to_file(void *ctx, const uint8_t *data, size_t len) {
    Download *d = ctx;
    mbedtls_sha256_update(&d->sha, data, len);
    return fwrite(data, 1, len, d->f) == len ? 0 : -1;
}

/* Copies the GET's progress for the bar from time to time: up_get calls to_file through here. */
typedef struct Progress {
    UpGet *g;
    Download *d;
} Progress;

static int with_progress(void *ctx, const uint8_t *data, size_t len) {
    Progress *p = ctx;
    lock(&up.lock);
    up.got = p->g->got;
    up.total = p->g->total;
    unlock(&up.lock);
    return to_file(p->d, data, len);
}

static int writable(const char *dir) {
    char probe[600];
    FILE *f;
    snprintf(probe, sizeof probe, "%sg64-update-probe.tmp", dir);
    f = u8_fopen(probe, "wb");
    if (!f)
        return 0;
    fclose(f);
    u8_remove(probe);
    return 1;
}

static int install_job(void) {
    char url[UP_URL_MAX], stage[600], archive[UP_DIR_MAX], unpacked[UP_DIR_MAX], root[UP_DIR_MAX];
    char marker[UP_DIR_MAX + 16], name[UP_ASSET_MAX], text[UP_ASSET_MAX + 4];
    Buffer sums = {0}, sig = {0};
    uint8_t want[32], got[32];
    Download d;
    Progress p;
    UpGet g;
    FILE *f;
    int r, zip = strstr(up.asset, ".zip") != NULL;
    size_t n;
    if (!writable(up.programDir))
        return S_NO_ACCESS;
    /* The staging folder, in the user folder: update/, empty. */
    snprintf(stage, sizeof stage, "%supdate", up.userDir);
    up_remove_tree(stage);
    if (u8_mkdir(stage) != 0)
        return S_FAILED;
    /* The signed list of hashes first: a release without one, or with a bad signature, downloads nothing more. */
    download_url(url, sizeof url, "SHA256SUMS");
    if (get_text(url, &sums, UP_SUMS_MAX, NULL) != 0)
        return S_FAILED;
    download_url(url, sizeof url, "SHA256SUMS.sig");
    if (get_text(url, &sig, 1024, NULL) != 0) {
        free(sums.data);
        return S_FAILED;
    }
    r = up_sums_check(sums.data, sums.len, sig.data, sig.len, up.key, up.tag, up.asset, want);
    free(sums.data);
    free(sig.data);
    if (r != 0)
        return S_FAILED;
    /* The archive, hashed as it comes. */
    snprintf(archive, sizeof archive, "%s/%s", stage, up.asset);
    d.f = u8_fopen(archive, "wb");
    if (!d.f)
        return S_FAILED;
    mbedtls_sha256_init(&d.sha);
    mbedtls_sha256_starts(&d.sha, 0);
    memset(&g, 0, sizeof g);
    p.g = &g;
    p.d = &d;
    g.data = with_progress;
    g.ctx = &p;
    g.max = UP_ARCHIVE_MAX;
    g.allowHttp = up.base[0] != 0;
    g.cancel = &up.cancel;
    download_url(url, sizeof url, up.asset);
    r = up_get(url, &g);
    mbedtls_sha256_finish(&d.sha, got);
    mbedtls_sha256_free(&d.sha);
    if (fclose(d.f) != 0)
        r = -1;
    if (r != 0 || memcmp(got, want, 32) != 0)
        return S_FAILED;
    /* A game started during the download: the install waits for the start screen. The test and the state's change
       are one step under the lock: g64_update_hold sees either no install or one that has begun. */
    for (;;) {
        int held;
        lock(&up.lock);
        held = up.held;
        if (!held && !up.cancel)
            up.state = S_INSTALLING;
        unlock(&up.lock);
        if (up.cancel)
            return S_FAILED;
        if (!held)
            break;
#ifdef _WIN32
        Sleep(50);
#else
        usleep(50000);
#endif
    }
    /* Unpacked into update/new/, whose root holds the marker of the same download. */
    snprintf(unpacked, sizeof unpacked, "%s/new/", stage);
    snprintf(marker, sizeof marker, "%s/new", stage);
    if (u8_mkdir(marker) != 0 || up_unpack(archive, unpacked, zip) != 0
        || up_unpacked_root(unpacked, root, sizeof root) != 0)
        return S_FAILED;
    snprintf(marker, sizeof marker, "%sg64-build.txt", root);
    f = u8_fopen(marker, "rb");
    if (!f)
        return S_FAILED;
    n = fread(text, 1, sizeof text, f);
    fclose(f);
    if (up_marker_parse(text, n, name, sizeof name) != 0 || strcmp(name, up.asset) != 0)
        return S_FAILED;
    r = up_install(root, up.programDir);
    return r == UP_INSTALL_OK ? S_READY : r == UP_INSTALL_NO_ACCESS ? S_NO_ACCESS : S_FAILED;
}

#ifdef _WIN32
static DWORD WINAPI run(LPVOID arg)
#else
static void *run(void *arg)
#endif
{
    int checking = arg != NULL;
    if (checking) {
        check_job();
    } else {
        int s = install_job();
        char stage[600];
        snprintf(stage, sizeof stage, "%supdate", up.userDir);
        up_remove_tree(stage);
        set_state(s);
    }
    lock(&up.lock);
    up.running = 0;
    unlock(&up.lock);
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

static int start_thread(int checking) {
    void *arg = checking ? (void *)&up : NULL;
    lock(&up.lock);
    if (up.running) {
        unlock(&up.lock);
        return -1;
    }
    up.running = 1;
    unlock(&up.lock);
#ifdef _WIN32
    if (up.thread)
        CloseHandle(up.thread);
    up.thread = CreateThread(NULL, 0, run, arg, 0, NULL);
    if (up.thread)
        return 0;
#else
    if (pthread_create(&up.thread, NULL, run, arg) == 0) {
        pthread_detach(up.thread);
        return 0;
    }
#endif
    lock(&up.lock);
    up.running = 0;
    unlock(&up.lock);
    return -1;
}

/* ---- The window's side ---- */

static int release_build(const char *v) {
    return v && strchr(v, '+') == NULL && strncmp(v, "dev", 3) != 0;
}

void g64_update_start(int argc, char **argv, const char *version, const char *programDir, const char *userDir,
                      int check) {
    char path[600], text[UP_ASSET_MAX + 4];
    FILE *f;
    size_t n;
    if (up.ready || !programDir || !userDir || strlen(programDir) >= sizeof up.programDir
        || strlen(userDir) >= sizeof up.userDir)
        return;
    lock_init(&up.lock);
    up.ready = 1;
    up.argc = argc;
    up.argv = argv;
    snprintf(up.programDir, sizeof up.programDir, "%s", programDir);
    snprintf(up.userDir, sizeof up.userDir, "%s", userDir);
    snprintf(up.version, sizeof up.version, "%s", version ? version : "dev");
    memcpy(up.key, g64UpdatePublicKey, 32);
#ifdef _WIN32
    {
        wchar_t w[U8_WIDE_MAX];
        DWORD k = GetModuleFileNameW(NULL, w, U8_WIDE_MAX);
        if (k == 0 || k >= U8_WIDE_MAX
            || WideCharToMultiByte(CP_UTF8, 0, w, -1, up.self, (int)sizeof up.self, NULL, NULL) <= 0)
            up.self[0] = 0;
    }
#else
    {
        ssize_t k = readlink("/proc/self/exe", up.self, sizeof up.self - 1);
        up.self[k > 0 ? k : 0] = 0;
    }
#endif
    /* The last update's old files, on Windows. */
    up_cleanup(up.programDir);
    if (!release_build(up.version)) {
        /* A build that isn't a release checks only for a test. */
        const char *base = getenv("G64_UPDATE_TEST_URL"), *key = getenv("G64_UPDATE_TEST_KEY");
        const char *pretend = getenv("G64_UPDATE_TEST_VERSION");
        if (!base || !key || !pretend || strlen(base) >= sizeof up.base || strlen(key) < 64
            || up_hex32(key, up.key) != 0 || strlen(pretend) >= sizeof up.version)
            return;
        strcpy(up.base, base);
        strcpy(up.version, pretend);
        if (getenv("G64_UPDATE_TEST_BUILD")) {
            const char *b = getenv("G64_UPDATE_TEST_BUILD");
            if (up_marker_parse(b, strlen(b), up.asset, sizeof up.asset) != 0)
                return;
        }
    }
    if (!up.asset[0]) {
        /* The download this install came from: the marker that the release's archive put next to the program. */
        snprintf(path, sizeof path, "%sg64-build.txt", up.programDir);
        f = u8_fopen(path, "rb");
        if (!f)
            return;
        n = fread(text, 1, sizeof text, f);
        fclose(f);
        if (up_marker_parse(text, n, up.asset, sizeof up.asset) != 0) {
            up.asset[0] = 0;
            return;
        }
    }
    if (!up_asset_native(up.asset) || !up.self[0]) {
        up.asset[0] = 0;
        return;
    }
    if (check)
        g64_update_check_now();
}

void g64_update_check_now(void) {
    if (!up.ready || !up.asset[0])
        return;
    lock(&up.lock);
    if (up.checked || up.running) {
        unlock(&up.lock);
        return;
    }
    up.checked = 1;
    up.state = S_CHECKING;
    unlock(&up.lock);
    if (start_thread(1) != 0)
        set_state(S_NONE);
}

int g64_update_bar(char *value, size_t cap) {
    int s;
    char tag[UP_TAG_MAX];
    unsigned long long got;
    long long total;
    if (!up.ready || cap == 0)
        return 0;
    lock(&up.lock);
    s = up.state;
    strcpy(tag, up.tag);
    got = up.got;
    total = up.total;
    unlock(&up.lock);
    switch (s) {
    case S_AVAILABLE: snprintf(value, cap, "%s", tag); return 1;
    case S_DOWNLOADING:
        if (total > 0)
            snprintf(value, cap, "%d%%", (int)(got * 100 / (unsigned long long)total));
        else
            snprintf(value, cap, "0%%");
        return 1;
    case S_INSTALLING: snprintf(value, cap, "INSTALLING"); return 1;
    case S_READY: snprintf(value, cap, "RESTARTING"); return 1;
    case S_FAILED: snprintf(value, cap, "FAILED"); return 1;
    case S_NO_ACCESS: snprintf(value, cap, "NO ACCESS"); return 1;
    default: return 0;
    }
}

void g64_update_choose(void) {
    int s;
    if (!up.ready)
        return;
    lock(&up.lock);
    s = up.state;
    if ((s == S_AVAILABLE || s == S_FAILED || s == S_NO_ACCESS) && !up.running) {
        up.state = S_DOWNLOADING;
        up.got = 0;
        up.total = -1;
    } else {
        s = -1;
    }
    unlock(&up.lock);
    if (s >= 0 && start_thread(0) != 0)
        set_state(S_FAILED);
}

int g64_update_ready(void) {
    int s;
    if (!up.ready)
        return 0;
    lock(&up.lock);
    s = up.state;
    unlock(&up.lock);
    return s == S_READY;
}

int g64_update_restart(void) {
    if (!g64_update_ready() || !up.self[0])
        return -1;
#ifdef _WIN32
    {
        wchar_t exe[U8_WIDE_MAX], *line = GetCommandLineW(), *copy;
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        size_t n = wcslen(line) + 1;
        if (!u8_wide(up.self, exe, U8_WIDE_MAX))
            return -1;
        copy = malloc(n * sizeof *copy);
        if (!copy)
            return -1;
        memcpy(copy, line, n * sizeof *copy);
        memset(&si, 0, sizeof si);
        si.cb = sizeof si;
        if (!CreateProcessW(exe, copy, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            free(copy);
            return -1;
        }
        free(copy);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 0;
    }
#else
    fflush(stdout);
    fflush(stderr);
    execv(up.self, up.argv);
    return -1;
#endif
}

void g64_update_hold(int held) {
    int k;
    if (!up.ready)
        return;
    lock(&up.lock);
    up.held = held;
    unlock(&up.lock);
    /* An install that has begun ends before the game starts. */
    for (k = 0; held && k < 3000; k++) {
        int busy;
        lock(&up.lock);
        busy = up.running && up.state == S_INSTALLING;
        unlock(&up.lock);
        if (!busy)
            break;
#ifdef _WIN32
        Sleep(10);
#else
        usleep(10000);
#endif
    }
}

void g64_update_stop(void) {
    int k;
    if (!up.ready)
        return;
    up.cancel = 1;
    /* A check or a download stops at its next read. An install is short and is waited for: half an install would
       leave the program's folder mixed. Its own undo puts the old files back on a failure. */
    for (k = 0; k < 3000; k++) {
        int running, s;
        lock(&up.lock);
        running = up.running;
        s = up.state;
        unlock(&up.lock);
        if (!running || s != S_INSTALLING)
            break;
#ifdef _WIN32
        Sleep(10);
#else
        usleep(10000);
#endif
    }
}
