/* The updater's parts (docs/updates.md): the version compare, the readers of the release list, the marker file,
 * SHA256SUMS and its signature, the HTTP answer's head and chunks, the zip and tar.gz readers, and the install steps.
 * Everything that comes from the network or from an archive is untrusted. The readers check every length, count and
 * path, and each has a fuzz target (tests/fuzz/update_fuzz.c). update.h runs them on a thread. */
#ifndef G64_UPCORE_H
#define G64_UPCORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Versions ---- */

/* A release's tag: v, then three numbers of at most 5 digits each, and nothing after them. Returns 0 and the numbers,
   or -1. */
int up_version_parse(const char *tag, int out[3]);
/* 1 when tag is a release newer than current, 0 when not, -1 when either is not a release's version. A build that is
   not a release (a version with a plus sign, or dev) is never a release's version. */
int up_version_newer(const char *tag, const char *current);

/* ---- The release list ---- */

#define UP_JSON_MAX (512u * 1024u)
#define UP_TAG_MAX 24
/* The newest release's tag in GitHub's release list (a JSON array of releases, newest first). Drafts are skipped.
   Returns 0, or -1 when the text isn't such a list or the tag isn't a release's version. */
int up_release_parse(const char *json, size_t len, char *tag, size_t cap);

/* ---- The marker file ---- */

#define UP_ASSET_MAX 64
/* The marker file (g64-build.txt): the name of the download this install came from, on one line. Returns 0 and the
   name, or -1. A name has letters, digits, dots and hyphens, and ends in .zip or .tar.gz. */
int up_marker_parse(const char *text, size_t len, char *asset, size_t cap);
/* 1 when the asset is this system's kind: .zip on Windows, .tar.gz elsewhere. */
int up_asset_native(const char *asset);

/* ---- SHA256SUMS and its signature ---- */

#define UP_SUMS_MAX (16u * 1024u)
/* Checks the signature (128 hex digits, perhaps with a line end) of sums with the public key, then reads sums. Its
   first line must be "version TAG" with the expected tag; each other line is 64 hex digits, two spaces and a file
   name. Returns 0 and the asset's hash in hash, or -1 when the signature is bad, the version isn't tag, a line is
   bad, or the asset isn't listed. */
int up_sums_check(const char *sums, size_t len, const char *sig, size_t sigLen, const uint8_t publicKey[32],
                  const char *tag, const char *asset, uint8_t hash[32]);
/* The reading of sums alone, after its signature was checked: the version line and the asset's hash. */
int up_sums_find(const char *sums, size_t len, const char *tag, const char *asset, uint8_t hash[32]);
/* 64 hex digits into 32 bytes; hex holds at least 64 characters. Returns 0, or -1. */
int up_hex32(const char *hex, uint8_t out[32]);

/* ---- URLs and HTTP answers ---- */

#define UP_URL_MAX 4096
#define UP_HOST_MAX 256
/* An http:// or https:// URL: scheme 1 for http, 2 for https; the port (80 or 443 without one); the path with its
   query, "/" without one. Returns 0, or -1 when it isn't such a URL. The host has letters, digits, dots and hyphens. */
int up_url_parse(const char *url, int *scheme, char *host, size_t hostCap, int *port, char *path, size_t pathCap);
/* A redirect's Location, made whole against the URL it came from. Returns 0, or -1. */
int up_url_join(const char *base, const char *location, char *out, size_t cap);

#define UP_HEAD_MAX 16384
typedef struct UpHead {
    int status;          /* 200, 302 and the others */
    long long length;    /* Content-Length, or -1 */
    int chunked;         /* Transfer-Encoding: chunked */
    char location[UP_URL_MAX];
} UpHead;
/* Reads an answer's head. Returns its length with the blank line, 0 when more is needed, or -1 when it isn't one. */
int up_http_head(const char *buf, size_t len, UpHead *head);

/* The chunked body's decoder. Feed it what comes; it hands on the data. */
typedef struct UpChunks {
    int state;
    unsigned long long left; /* bytes left in the chunk, or the size read so far */
    int digits;
    int done;
} UpChunks;
typedef int (*UpData)(void *ctx, const uint8_t *data, size_t len); /* returns 0 to go on */
void up_chunks_init(UpChunks *c);
/* Returns 0 to go on, 1 when the body has ended, -1 when it isn't chunked data or data refused it. */
int up_chunks_feed(UpChunks *c, const uint8_t *in, size_t len, UpData data, void *ctx);

/* ---- Archives ---- */

#define UP_PATH_MAX 400
#define UP_ENTRIES_MAX 4096
#define UP_FILE_MAX (256ull << 20)
#define UP_TOTAL_MAX (1ull << 30)
#define UP_ARCHIVE_MAX (512ull << 20)

/* 1 when an archive's path is a safe relative path: no absolute path, drive, backslash, colon, empty part, "." or
   "..", control character, Windows device name or part that ends in a dot or a space; at most UP_PATH_MAX bytes and
   16 parts. A trailing slash (a folder's) is allowed. */
int up_path_ok(const char *path);

/* What a reader hands on: each entry's start, its data in pieces, and its end. A callback returns 0 to go on. */
typedef struct UpSink {
    void *ctx;
    int (*begin)(void *ctx, const char *path, int folder, int executable);
    int (*data)(void *ctx, const uint8_t *data, size_t len);
    int (*end)(void *ctx);
} UpSink;

/* Where a reader reads: read_at reads len bytes at an offset, and returns 0 when it read them all. */
typedef struct UpSource {
    void *ctx;
    unsigned long long size;
    int (*read_at)(void *ctx, unsigned long long at, uint8_t *buf, size_t len);
} UpSource;

/* A zip archive: stored or deflated entries, no zip64, no encryption, no links. Every entry's CRC and sizes are
   checked. Returns 0, or -1. */
int up_zip_read(const UpSource *src, const UpSink *sink);
/* A tar.gz archive: regular files and folders only, GNU long names and pax paths. Returns 0, or -1. */
int up_targz_read(const UpSource *src, const UpSink *sink);
/* A source over bytes in memory. */
void up_source_memory(UpSource *src, const uint8_t *data, size_t len);

/* ---- Files ---- */

#define UP_DIR_MAX 1024
/* Writes the archive's entries into the folder dir (which must exist). Returns 0, or -1. */
int up_unpack(const char *archive, const char *dir, int zip);
/* The root of an unpacked archive: dir when it holds g64-build.txt, or its one folder when that holds it. root gets
   the path with its trailing slash. Returns 0, or -1. */
int up_unpacked_root(const char *dir, char *root, size_t cap);
/* Deletes a folder and everything in it. Links are removed, never followed. Returns 0, or -1. */
int up_remove_tree(const char *dir);

/* The result of up_install. */
#define UP_INSTALL_OK 0
#define UP_INSTALL_FAILED -1
#define UP_INSTALL_NO_ACCESS -2
/* Puts every file of the folder from into the folder to (the program's folder, with its trailing slash), with the
   same relative paths: copies first (as NAME.new), then renames each old file to NAME.old and the new one in its
   place. A failure undoes every step. Files of to that from doesn't hold stay. On Linux the .old files are removed at
   once; on Windows they're listed in g64-update-old.txt, which up_cleanup reads at the next start. */
int up_install(const char *from, const char *to);
/* For tests: the swap of this file (its number in the list) fails, and every step before it must be undone. -1 for
   none. */
extern int up_install_fail_at;
/* Removes the .old files that g64-update-old.txt lists in the folder dir, and the list when they're all gone. */
void up_cleanup(const char *dir);

#ifdef __cplusplus
}
#endif

#endif
