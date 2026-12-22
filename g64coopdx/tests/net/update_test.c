/* The updater's parts without a network (src/update/upcore.h): the version compare, the release list, the marker,
 * SHA256SUMS and its signature, URLs, HTTP heads and chunks, the archive readers on good, bad and hostile archives
 * (made by tests/net/update_archives.py), and the install's steps and undo in a made-up program folder.
 *
 *     update_test ARCHIVES WORK
 *
 * ARCHIVES holds the archives; WORK is an empty folder for the test's files. */
#ifdef _WIN32
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

#include "../../src/update/upcore.h"
#include "../../third_party/monocypher/monocypher.h"
#include "../../weemitt/src/port/u8file.h"

static int failures, passes;

static void check(int ok, const char *what) {
    if (ok)
        passes++;
    else {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void put(const char *path, const char *text) {
    FILE *f = u8_fopen(path, "wb");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

/* The file's text, or "" when it can't be read. */
static const char *get(const char *path) {
    static char buf[4096];
    FILE *f = u8_fopen(path, "rb");
    size_t n = 0;
    buf[0] = 0;
    if (f) {
        n = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
    }
    buf[n] = 0;
    return buf;
}

static int exists(const char *path) {
    FILE *f = u8_fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

static void versions(void) {
    int v[3];
    check(up_version_parse("v0.18.2", v) == 0 && v[0] == 0 && v[1] == 18 && v[2] == 2, "v0.18.2 reads");
    check(up_version_parse("v1.2", v) < 0, "two numbers are no version");
    check(up_version_parse("v1.2.3+abc", v) < 0, "a build with a plus sign is no release");
    check(up_version_parse("1.2.3", v) < 0, "a version without v");
    check(up_version_parse("v1.2.3 ", v) < 0, "a space after the version");
    check(up_version_parse("v123456.0.0", v) < 0, "a number of 6 digits");
    check(up_version_newer("v0.18.2", "v0.18.1") == 1, "v0.18.2 is newer than v0.18.1");
    check(up_version_newer("v0.19.0", "v0.18.9") == 1, "v0.19.0 is newer than v0.18.9");
    check(up_version_newer("v1.0.0", "v0.99.99") == 1, "v1.0.0 is newer than v0.99.99");
    check(up_version_newer("v0.10.0", "v0.9.0") == 1, "numbers compare as numbers");
    check(up_version_newer("v0.18.1", "v0.18.1") == 0, "the same version isn't newer");
    check(up_version_newer("v0.18.0", "v0.18.1") == 0, "an older version isn't newer");
    check(up_version_newer("v0.18.2", "v0.18.1+abc1234") < 0, "a build that isn't a release doesn't compare");
    check(up_version_newer("v0.18.2", "dev+abc1234") < 0, "a dev build doesn't compare");
}

static void releases(void) {
    char tag[UP_TAG_MAX];
    static const char one[] = "[{\"url\":\"x\",\"tag_name\":\"v0.18.2\",\"draft\":false,\"prerelease\":true,"
                              "\"assets\":[{\"name\":\"a.zip\"}],\"body\":\"line\\nline \\u00e9\"}]";
    static const char draft[] = "[{\"tag_name\":\"v9.0.0\",\"draft\":true},{\"tag_name\":\"v0.18.3\",\"draft\":false}]";
    check(up_release_parse(one, strlen(one), tag, sizeof tag) == 0 && !strcmp(tag, "v0.18.2"), "the newest tag");
    check(up_release_parse(draft, strlen(draft), tag, sizeof tag) == 0 && !strcmp(tag, "v0.18.3"), "drafts skipped");
    check(up_release_parse("[]", 2, tag, sizeof tag) < 0, "an empty list");
    check(up_release_parse("{}", 2, tag, sizeof tag) < 0, "an object instead of a list");
    check(up_release_parse("[{\"tag_name\":\"latest\"}]", 23, tag, sizeof tag) < 0, "a tag that isn't a version");
    check(up_release_parse("[{\"tag_name\":\"v1.0.0\"}", 22, tag, sizeof tag) < 0, "cut JSON");
    check(up_release_parse("[{\"tag_name\":7}]", 16, tag, sizeof tag) < 0, "a number for the tag");
}

static void markers(void) {
    char a[UP_ASSET_MAX];
    check(up_marker_parse("glover-forge-windows-mods.zip\n", 30, a, sizeof a) == 0
              && !strcmp(a, "glover-forge-windows-mods.zip"), "a Windows marker");
    check(up_marker_parse("glover-forge-linux.tar.gz\r\n", 27, a, sizeof a) == 0, "a Linux marker with CRLF");
    check(up_marker_parse("../x.zip", 8, a, sizeof a) < 0, "a marker with a slash");
    check(up_marker_parse("a.exe", 5, a, sizeof a) < 0, "a marker of another kind");
    check(up_marker_parse("a.zip\nb.zip", 11, a, sizeof a) < 0, "two lines");
    check(up_marker_parse("", 0, a, sizeof a) < 0, "an empty marker");
#ifdef _WIN32
    check(up_asset_native("x.zip") && !up_asset_native("x.tar.gz"), "Windows takes a zip");
#else
    check(up_asset_native("x.tar.gz") && !up_asset_native("x.zip"), "Linux takes a tar.gz");
#endif
}

static void to_hex(const uint8_t *in, size_t n, char *out) {
    size_t i;
    for (i = 0; i < n; i++)
        sprintf(out + 2 * i, "%02x", in[i]);
}

static void sums(void) {
    /* A key made for this test alone. Nothing trusts it: release builds read only upkey.h's key. */
    uint8_t seed[32], secret[64], pub[32], other[32], sig[64], hash[32], want[32];
    char text[1024], sigHex[140];
    size_t k;
    for (k = 0; k < 32; k++)
        seed[k] = (uint8_t)(k * 5 + 3);
    crypto_eddsa_key_pair(secret, other, seed); /* another key's public half */
    for (k = 0; k < 32; k++)
        seed[k] = (uint8_t)(k * 7 + 1);
    crypto_eddsa_key_pair(secret, pub, seed); /* key_pair wipes the seed: it is made again first */
    for (k = 0; k < 32; k++)
        want[k] = (uint8_t)(0xa0 + k);
    strcpy(text, "version v0.18.2\n");
    to_hex(want, 32, text + strlen(text));
    strcat(text, "  glover-forge-windows.zip\n");
    strcat(text, "0000000000000000000000000000000000000000000000000000000000000000  glover-forge-linux.tar.gz\n");
    crypto_eddsa_sign(sig, secret, (const uint8_t *)text, strlen(text));
    to_hex(sig, 64, sigHex);
    strcat(sigHex, "\n");
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.2", "glover-forge-windows.zip", hash)
                  == 0 && !memcmp(hash, want, 32), "a signed list gives the asset's hash");
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), other, "v0.18.2", "glover-forge-windows.zip",
                        hash) < 0, "another key refuses it");
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.3", "glover-forge-windows.zip", hash)
              < 0, "the list of another release is refused");
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.2", "glover-forge-windows-mods.zip",
                        hash) < 0, "an asset that isn't listed");
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.2", "forge-windows.zip", hash) < 0,
          "the end of a listed name isn't the name");
    text[20] ^= 1;
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.2", "glover-forge-windows.zip", hash)
              < 0, "a changed list is refused");
    text[20] ^= 1;
    sigHex[3] = sigHex[3] == '0' ? '1' : '0';
    check(up_sums_check(text, strlen(text), sigHex, strlen(sigHex), pub, "v0.18.2", "glover-forge-windows.zip", hash)
              < 0, "a changed signature is refused");
    check(up_sums_check(text, strlen(text), "zz", 2, pub, "v0.18.2", "glover-forge-windows.zip", hash) < 0,
          "a signature that isn't hex");
}

typedef struct Got {
    char text[64];
    size_t len;
} Got;

static Got got;

static int collect(void *ctx, const uint8_t *d, size_t n) {
    Got *g = ctx;
    if (n > sizeof g->text - g->len)
        return -1;
    memcpy(g->text + g->len, d, n);
    g->len += n;
    return 0;
}

static void http(void) {
    int scheme, port, n;
    char host[UP_HOST_MAX], path[UP_URL_MAX], out[UP_URL_MAX];
    UpHead h;
    UpChunks c;
    static const char head1[] = "HTTP/1.1 200 OK\r\nContent-Length: 12\r\nX: y\r\n\r\nbody";
    static const char head2[] = "HTTP/1.1 302 Found\r\nLocation: https://objects.example.com/a?b=c\r\n\r\n";
    static const char head3[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    static const char chunks[] = "4\r\nWiki\r\n6;x=y\r\npedia \r\n0\r\nT: v\r\n\r\n";
    check(up_url_parse("https://api.github.com/repos/a/b/releases?per_page=1", &scheme, host, sizeof host, &port, path,
                       sizeof path) == 0 && scheme == 2 && port == 443 && !strcmp(host, "api.github.com")
              && !strcmp(path, "/repos/a/b/releases?per_page=1"), "an https URL");
    check(up_url_parse("http://127.0.0.1:8080", &scheme, host, sizeof host, &port, path, sizeof path) == 0
              && scheme == 1 && port == 8080 && !strcmp(path, "/"), "an http URL with a port");
    check(up_url_parse("ftp://x/y", &scheme, host, sizeof host, &port, path, sizeof path) < 0, "ftp");
    check(up_url_parse("https://us er@x/", &scheme, host, sizeof host, &port, path, sizeof path) < 0, "a user");
    check(up_url_parse("https://x/a b", &scheme, host, sizeof host, &port, path, sizeof path) < 0, "a space");
    check(up_url_parse("https://x:99999/", &scheme, host, sizeof host, &port, path, sizeof path) < 0, "a big port");
    check(up_url_join("https://github.com/a", "/b/c", out, sizeof out) == 0 && !strcmp(out, "https://github.com:443/b/c"),
          "a redirect's path");
    check(up_url_join("https://github.com/a", "//evil/b", out, sizeof out) < 0, "a redirect without a scheme");
    check(up_url_join("https://github.com/a", "b", out, sizeof out) < 0, "a relative redirect");
    n = up_http_head(head1, sizeof head1 - 1, &h);
    check(n == (int)sizeof head1 - 5 && h.status == 200 && h.length == 12 && !h.chunked, "a head with a length");
    check(up_http_head(head1, 20, &h) == 0, "a head that isn't whole yet");
    n = up_http_head(head2, sizeof head2 - 1, &h);
    check(n > 0 && h.status == 302 && !strcmp(h.location, "https://objects.example.com/a?b=c"), "a redirect");
    n = up_http_head(head3, sizeof head3 - 1, &h);
    check(n > 0 && h.chunked && h.length == -1, "a chunked head");
    check(up_http_head("HTTP/1.1 200 OK\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n", 58, &h) < 0,
          "two lengths");
    check(up_http_head("HTTP/1.1 200 OK\r\nContent-Length: -1\r\n\r\n", 40, &h) < 0, "a negative length");
    check(up_http_head("SSH-2.0\r\n\r\n", 11, &h) < 0, "not HTTP");
    {
        int r = 0;
        size_t k;
        got.len = 0;
        /* One byte at a time: the decoder keeps its place. */
        up_chunks_init(&c);
        for (k = 0; k < sizeof chunks - 1 && r == 0; k++)
            r = up_chunks_feed(&c, (const uint8_t *)chunks + k, 1, collect, &got);
        check(r == 1 && k == sizeof chunks - 1 && got.len == 10 && !memcmp(got.text, "Wikipedia ", 10),
              "chunks fed a byte at a time");
        got.len = 0;
        up_chunks_init(&c);
        r = up_chunks_feed(&c, (const uint8_t *)chunks, sizeof chunks - 1, collect, &got);
        check(r == 1 && got.len == 10, "chunks fed at once");
        up_chunks_init(&c);
        check(up_chunks_feed(&c, (const uint8_t *)"zz\r\n", 4, collect, &got) < 0, "a chunk size that isn't hex");
        up_chunks_init(&c);
        check(up_chunks_feed(&c, (const uint8_t *)"123456789\r\n", 11, collect, &got) < 0, "a huge chunk size");
        up_chunks_init(&c);
        check(up_chunks_feed(&c, (const uint8_t *)"2\r\nabX\n", 7, collect, &got) < 0, "no line end after data");
    }
    {
        /* GitHub's download answers with a long signed address on another host: about 540 characters in 2026. */
        static char head[3000], want[2000];
        size_t k;
        strcpy(want, "https://release-assets.githubusercontent.com/github-production-release-asset/1/2?X-Amz=a%2Fb+c");
        for (k = strlen(want); k < 1500; k += 4)
            strcat(want, "&a=b");
        snprintf(head, sizeof head, "HTTP/1.1 302 Found\r\nLocation: %s\r\nContent-Length: 0\r\n\r\n", want);
        n = up_http_head(head, strlen(head), &h);
        check(n > 0 && h.status == 302 && !strcmp(h.location, want), "a redirect of 1500 characters");
        check(up_url_join("https://github.com/x", want, out, sizeof out) == 0 && !strcmp(out, want)
                  && up_url_parse(out, &scheme, host, sizeof host, &port, path, sizeof path) == 0
                  && !strcmp(host, "release-assets.githubusercontent.com"), "its address is followed");
    }
}

/* ---- Archives ---- */

static char work[600];

static void path_of(char *out, size_t cap, const char *a, const char *b) {
    snprintf(out, cap, "%s/%s", a, b);
}

static void archives(const char *dir) {
    u8_dir d;
    const char *e;
    char names[64][260];
    int count = 0, k;
    if (u8_opendir(&d, dir) != 0) {
        check(0, "the archives' folder opens");
        return;
    }
    while ((e = u8_readdir(&d)) != NULL && count < 64)
        if (!strncmp(e, "good", 4) || !strncmp(e, "bad", 3))
            snprintf(names[count++], sizeof names[0], "%s", e);
    u8_closedir(&d);
    check(count >= 30, "the archives are there");
    for (k = 0; k < count; k++) {
        char archive[700], into[700], escaped[700], line[200];
        int zip = strstr(names[k], ".zip") != NULL, good = !strncmp(names[k], "good", 4), r;
        path_of(archive, sizeof archive, dir, names[k]);
        path_of(into, sizeof into, work, "unpack");
        up_remove_tree(into);
        u8_mkdir(into);
        strcat(into, "/");
        r = up_unpack(archive, into, zip);
        snprintf(line, sizeof line, "%s %s", names[k], good ? "unpacks" : "is refused");
        check(good ? r == 0 : r != 0, line);
        /* Nothing lands outside the folder, whatever the archive holds. */
        path_of(escaped, sizeof escaped, work, "escaped.txt");
        snprintf(line, sizeof line, "%s writes nothing outside its folder", names[k]);
        check(!exists(escaped), line);
        if (good) {
            char root[UP_DIR_MAX], file[UP_DIR_MAX + 256];
            check(up_unpacked_root(into, root, sizeof root) == 0, "the root with the marker is found");
            if (!strcmp(names[k], "good-python.zip")) {
                snprintf(file, sizeof file, "%ssub/b.txt", root);
                check(strlen(get(file)) == 900, "a deflated file's data");
                snprintf(file, sizeof file, "%ssub/a.txt", root);
                check(!strcmp(get(file), "stored"), "a stored file's data");
            } else {
                snprintf(file, sizeof file, "%sg64coopdx", root);
                check(!strcmp(get(file), "#!/bin/sh\necho new\n"), "the program's data");
#ifndef _WIN32
                {
                    struct stat st;
                    check(stat(file, &st) == 0 && (st.st_mode & 0100), "the program stays executable");
                }
#endif
                snprintf(file, sizeof file, "%spacks/a-very-long-folder-name-for-the-tar-reader/"
                         "a-very-long-folder-name-for-the-tar-reader/"
                         "file-with-a-long-name.txt", root);
                check(!strcmp(get(file), "long\n"), "a long name");
                snprintf(file, sizeof file, "%sempty.txt", root);
                check(exists(file) && get(file)[0] == 0, "an empty file");
            }
        }
    }
    {
        char into[700];
        path_of(into, sizeof into, work, "unpack");
        check(up_remove_tree(into) == 0, "the folder is removed");
    }
}

/* ---- The install ---- */

static void install(void) {
    char from[700], to[700], p[800], q[800];
    path_of(from, sizeof from, work, "stage/");
    path_of(to, sizeof to, work, "program/");
    up_remove_tree(from);
    up_remove_tree(to);
    u8_mkdir(from);
    u8_mkdir(to);
    /* The new release: the program, its marker, a pack in a new folder. */
    snprintf(p, sizeof p, "%sg64coopdx", from);
    put(p, "new program");
    snprintf(p, sizeof p, "%sg64-build.txt", from);
    put(p, "glover-forge-linux.tar.gz\n");
    snprintf(p, sizeof p, "%spacks", from);
    u8_mkdir(p);
    snprintf(p, sizeof p, "%spacks/new", from);
    u8_mkdir(p);
    snprintf(p, sizeof p, "%spacks/new/pack.txt", from);
    put(p, "new pack");
    /* The old install, with a file of the player's that the release doesn't have. */
    snprintf(p, sizeof p, "%sg64coopdx", to);
    put(p, "old program");
    snprintf(p, sizeof p, "%sg64-build.txt", to);
    put(p, "glover-forge-linux.tar.gz\n");
    snprintf(p, sizeof p, "%splayer.txt", to);
    put(p, "mine");

    /* A swap that fails after the first file: everything goes back. */
    up_install_fail_at = 1;
    check(up_install(from, to) == UP_INSTALL_FAILED, "a failed swap reports it");
    up_install_fail_at = -1;
    snprintf(p, sizeof p, "%sg64coopdx", to);
    check(!strcmp(get(p), "old program"), "the old program is back after the undo");
    snprintf(p, sizeof p, "%spacks/new/pack.txt", to);
    check(!exists(p), "a new file is gone after the undo");
    snprintf(p, sizeof p, "%spacks", to);
    {
        u8_dir d;
        int open = u8_opendir(&d, p) == 0;
        check(!open, "a new folder is gone after the undo");
        if (open)
            u8_closedir(&d);
    }
    snprintf(p, sizeof p, "%sg64coopdx.new", to);
    snprintf(q, sizeof q, "%sg64coopdx.old", to);
    check(!exists(p) && !exists(q), "no .new or .old file after the undo");

    check(up_install(from, to) == UP_INSTALL_OK, "the install");
    snprintf(p, sizeof p, "%sg64coopdx", to);
    check(!strcmp(get(p), "new program"), "the new program is in place");
    snprintf(p, sizeof p, "%spacks/new/pack.txt", to);
    check(!strcmp(get(p), "new pack"), "the new pack is in place");
    snprintf(p, sizeof p, "%splayer.txt", to);
    check(!strcmp(get(p), "mine"), "the player's own file stays");
    snprintf(p, sizeof p, "%sg64coopdx.new", to);
    check(!exists(p), "no .new file");
    snprintf(q, sizeof q, "%sg64coopdx.old", to);
#ifdef _WIN32
    check(exists(q), "the old program waits as .old for the next start");
    snprintf(p, sizeof p, "%sg64-update-old.txt", to);
    check(strstr(get(p), "g64coopdx.old") != NULL, "the list names it");
    up_cleanup(to);
    check(!exists(q) && !exists(p), "the next start removes the .old files and the list");
#else
    check(!exists(q), "no .old file on Linux");
#endif
    /* The list names only .old files inside the folder. */
    snprintf(p, sizeof p, "%sg64-update-old.txt", to);
    put(p, "../escaped.txt.old\nplayer.txt\n");
    snprintf(q, sizeof q, "%s/escaped.txt.old", work);
    put(q, "outside");
    up_cleanup(to);
    snprintf(q, sizeof q, "%s/escaped.txt.old", work);
    check(exists(q), "the list can't remove a file outside the folder");
    u8_remove(q);
    snprintf(q, sizeof q, "%splayer.txt", to);
    check(exists(q), "the list can't remove a file that isn't .old");

    /* A program folder that can't be written. */
    path_of(p, sizeof p, work, "missing/");
    check(up_install(from, p) == UP_INSTALL_NO_ACCESS, "a folder that can't be written changes nothing");
    up_remove_tree(from);
    from[strlen(from) - 1] = 0;
    to[strlen(to) - 1] = 0;
    up_remove_tree(from);
    check(up_remove_tree(to) == 0, "the made-up folders are removed");
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: update_test ARCHIVES WORK\n");
        return 2;
    }
    snprintf(work, sizeof work, "%s", argv[2]);
    versions();
    releases();
    markers();
    sums();
    http();
    archives(argv[1]);
    install();
    printf("update tests: %d passed, %d failed\n", passes, failures);
    return failures ? 1 : 0;
}
