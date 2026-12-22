# Updates

The program looks for a newer release when it starts. A newer release shows the bar `UPDATE` on the start
screen's first page. Nothing is downloaded until the player chooses the bar. The player guide's page is
docs/guide/Settings.md ("Updates").

The code is in `src/update/`. `update.h` is what the program calls. `upcore.h` holds the parts that have no thread
and no network, and the tests and fuzz targets use them alone.

## The check

- It runs once, on a thread of its own, at the start. The start screen never waits for it.
- It asks `https://api.github.com/repos/Eddie-Lack/Glovebox-360/releases?per_page=1`. The request carries the
  User-Agent `g64coopdx-update` and nothing else about the player.
- It reads only `tag_name` from the answer, and skips drafts. The tag must be `vX.Y.Z`.
- The bar shows when the tag is newer than the program's version (`g64_version()`).
- Every failure is quiet: no bar, no message.
- A build that isn't a release never checks. Its version holds `+` (the build adds the commit) or starts with `dev`.
- The setting `CHECK FOR UPDATES` (settings.ini, `[updates]`, `check_updates`) turns the check off. It is on by
  default. Turning it on in the menu runs the check at once.

## Which download

Each archive holds the file `g64-build.txt` in the program's folder. It names the archive: for example
`glover-forge-windows-mods.zip`. The release workflow writes it. The program reads it at the start. A program
without the file, or with the name of another system's archive, shows no bar.

The download's address is made from the tag and that name:
`https://github.com/Eddie-Lack/Glovebox-360/releases/download/TAG/NAME`. GitHub answers with a redirect to its
file server, with a long signed address (about 540 characters in 2026). Addresses may be up to 4096 characters.
The program follows at most 5 redirects, over HTTPS only.

## The trust chain

1. The release workflow writes `SHA256SUMS`. Its first line is `version TAG`. Each other line is a download's
   SHA-256 hash and its name, as `sha256sum` writes them.
2. The workflow signs `SHA256SUMS` with the private key in the repository secret `G64_UPDATE_KEY`. The signature
   is `SHA256SUMS.sig`: 128 hex digits. Both files go into the release.
3. The program has the public key compiled in: `src/update/upkey.h`.
4. Before an update it downloads both files. It checks the signature with Monocypher's EdDSA
   (`crypto_eddsa_check`). Then it checks that the first line names the release it found. An older release's
   signed list can't stand in for a newer one's.
5. It downloads the archive and hashes it while it downloads. The hash must equal the list's hash for its name.
6. Only then does it unpack the archive.

TLS (mbedTLS, with the system's roots, read as the Archipelago client reads them) protects the connection. The
signature does not depend on it: a changed file on any server fails the hash or the signature.

Monocypher's EdDSA uses BLAKE2b, not SHA-512. OpenSSL can't make or check these signatures. `tools/g64sign.c` does
both:

    cc -O2 -o g64sign tools/g64sign.c third_party/monocypher/monocypher.c
    g64sign keygen PRIVATE PUBLIC        # a new pair; PRIVATE is written with mode 600
    G64_UPDATE_KEY=... g64sign sign FILE SIG
    g64sign check FILE SIG [PUBLIC]      # against upkey.h's key, or the file PUBLIC

## Unpacking

The readers are in `src/update/uparchive.c`. They take a zip (stored or deflated) or a tar.gz (with GNU long names
and pax paths). They refuse:

- absolute paths, drive letters, `..`, backslashes, empty parts, Windows device names and the characters Windows
  forbids
- links, devices, pipes and any other kind of entry that isn't a file or a folder
- two entries with the same name, in any case
- sizes over the limits in `upcore.h` (256 MB for a file, 1 GB in all, 4096 entries), and a size or CRC that
  doesn't match the data
- encrypted and zip64 entries, overlapping data, and data after the archive's end

The files go to `update/new/` in the user folder first. A file that already exists there is refused.

## Installing

The download and the checks run while the player does anything. The install itself waits for the start screen: a
game that starts during the download keeps its files until the player is back on the start screen
(`g64_update_hold`). An install that has begun ends before a game starts.

The program's folder is the folder of the running program. The user folder (saves, settings, packs from hosts) is
never touched.

1. A test file shows whether the program's folder can be written. If not, the bar says `NO ACCESS` and nothing
   changes.
2. Each new file is copied next to its target as `NAME.new`.
3. Each target is renamed to `NAME.old`, and `NAME.new` to `NAME`.
4. A failure in steps 2 or 3 undoes every step before it, in reverse.
5. On Linux the `.old` files go at once, and the program starts the new one with `execv`, with the same command
   line.
6. On Windows a running program can't be deleted. The `.old` names go into `g64-update-old.txt`, the new program
   starts with the same command line, and the old one ends. The next start deletes the listed files. It deletes
   only names that end in `.old` and pass the path check.

Files in the folder that the archive doesn't have stay. A file that a new release drops stays in the folder.

On Windows a path longer than 260 characters can't be written. The install then fails and undoes itself. The
releases' paths are under 60 characters.

## Rotating the key

1. Make a new pair with `g64sign keygen`. Keep the private file out of the repository.
2. Put the new public key in `src/update/upkey.h`, and release that program, still signed with the old key.
   Programs before it check that release with the old key, and install it.
3. Change the secret `G64_UPDATE_KEY` to the new private key. The next release is signed with it.

A lost private key works the same way, without step 2: programs with the old key show `FAILED` for every new
release, and their players download one release by hand.

## The secret

The repository secret `G64_UPDATE_KEY` holds the private key: 64 hex digits. A release run of
`.github/workflows/forge.yml` stops without it. Ordinary builds don't need it.

## Tests

| Test | What it covers |
| --- | --- |
| `make update-unit` (in `make test`) | versions, the release list, the marker, the signed list, URLs, HTTP heads and chunks, the archive readers with good and hostile archives (tests/net/update_archives.py), the install, its undo and the `.old` list |
| `make update-unit-windows` (in `make test-windows`) | the same under Wine |
| `make update-live` | the whole path against a test server, over HTTP and HTTPS, on Linux and under Wine: the check, the download through a long absolute redirect, the signature, the hash, the unpack, the install and the restart; an install held as a game holds it; a release build that ignores the test variables (it may ask GitHub itself, and shows no bar); a release signed with another key and a changed archive both fail with no change |
| `make updatewindow` | the bar in the window: shown with a newer release, not with the same version, the setting off and on (needs the ROM) |
| `make fuzz-update-json`, `-sums`, `-http`, `-zip`, `-targz` | the readers under libFuzzer (in `make fuzz`) |

The tests use variables that only builds that aren't releases read: `G64_UPDATE_TEST_URL` (the server, http
allowed), `G64_UPDATE_TEST_KEY` (a public key in hex), `G64_UPDATE_TEST_VERSION` (the program's version) and
`G64_UPDATE_TEST_BUILD` (the archive's name). `G64_AP_CA_FILE` adds a test server's certificate.

## Known limits

- No proxy support.
- A connection has no time limit of its own. Reads stop after 20 seconds without data.
- A file that a new release drops stays in the program's folder.
- Installs older than the first release with the updater have no `g64-build.txt`. They never show the bar.
