/* A level pack as one file: a ZIP archive (docs/discovery/level-pack.md, "A pack as one file").
 *
 * The archive holds the pack's files at its top: pack.txt, and level.lev, script.lua, models.bin and about.txt where
 * the pack has them. Each is stored, not compressed. The reader takes nothing else: no folders, no other names, no
 * name twice, no encryption, no archive split over several files and no ZIP64. Every size, offset and count comes
 * from the file and is untrusted: each is checked against the archive's length before use, and each file's CRC-32
 * must match. The files' bytes are read where they lie in the archive, so a reader that keeps them copies them. */
#ifndef G64_PACKZIP_H
#define G64_PACKZIP_H

#include <stddef.h>
#include <stdint.h>

/* The most bytes of a pack's archive: its files at their largest, and room for the archive's own records. */
#define G64_PACK_ZIP_MAX (8u * 1024 * 1024)
/* The most bytes of about.txt. */
#define G64_PACK_ABOUT_MAX 4096

/* The files of an archive: each points into the archive's bytes, or is NULL with size 0 when the archive lacks it. */
typedef struct {
    const uint8_t *manifest, *lev, *script, *models, *about;
    size_t manifestSize, levSize, scriptSize, modelsSize, aboutSize;
} g64_pack_zip_files;

/* Reads an archive of n bytes. Returns 0 and fills out, or -1 with a message in err. The archive must have
 * pack.txt. The other files' contents are checked by the pack's reader (pack.h), not here. */
int g64_pack_zip_read(const uint8_t *zip, size_t n, g64_pack_zip_files *out, char *err, size_t errSize);

/* Writes an archive of the files that are not NULL, in the order of g64_pack_zip_files, each stored. Returns a buffer
 * that the caller frees and sets size, or NULL (no memory, or more than G64_PACK_ZIP_MAX bytes). */
uint8_t *g64_pack_zip_write(const g64_pack_zip_files *files, size_t *size);

/* The CRC-32 of ZIP, of n bytes. */
uint32_t g64_pack_zip_crc(const uint8_t *d, size_t n);

#endif
