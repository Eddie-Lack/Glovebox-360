/* The level packs the player owns, and their removal from the start screen's MODS page.
 *
 * A pack the player owns lies directly in the packs folder of the program's folder for settings: a pack downloaded
 * from a host (a folder named by its id) or a save of the Forge (a folder whose name starts with forge-). Packs in
 * other folders, such as the program's own packs folder with the sample pack, are never removed.
 *
 * The rules of a removal:
 *   - the pack is named by the packs folder and one folder name, never by a free path
 *   - the name is one part of a path: not empty, not "." or "..", with no "/", "\" or ":"
 *   - the pack's folder is a folder, not a link (a symbolic link, or a junction on Windows)
 *   - every entry in it is a file, not a link and not a folder. Otherwise nothing is removed
 *   - the files go first, then the folder. Nothing is removed outside it
 *   - a pack as one archive (a name that ends in .zip) is a file, not a link, and only that file goes
 *
 * A new download takes the place of the older downloads of the same pack (g64_pack_replace_downloads). A download
 * is a folder named by an id: 32 digits of 0 to 9 and a to f. An older download is the same pack when its pack.txt has
 * the same name=, the same author= and the same level= as the new one's, each also equal when both lack it. A save
 * of the Forge, a folder with another name and a folder outside the packs folder never go.
 *
 * Paths are UTF-8, through u8file.h. */
#ifndef G64_PACKDIR_H
#define G64_PACKDIR_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when name may name a pack's folder inside a packs folder: one part of a path, as above. */
int g64_pack_folder_name_ok(const char *name);
/* When dir is packs, then one "/" or "\", then a name that g64_pack_folder_name_ok takes: returns that name, inside
   dir. Otherwise NULL. Only the text is compared: the folders aren't read. */
const char *g64_pack_owned_name(const char *packs, const char *dir);
/* Removes the pack folder packs/name and the files in it, or the archive packs/name, by the rules above. Returns 0, or -1 with a message in
   err; then nothing was removed, or the removal stopped at a file that couldn't be removed. */
int g64_pack_delete(const char *packs, const char *name, char *err, size_t errSize);
/* Removes the older downloads of the pack whose pack.txt is the manifestSize bytes at manifest, by the rule above
   and g64_pack_delete's. The folders named in keep, keepCount names of folders in packs, stay: the new download's own
   and those of the packs in use. Returns how many folders were removed. */
int g64_pack_replace_downloads(const char *packs, const unsigned char *manifest, size_t manifestSize,
                               const char *const *keep, int keepCount);

#ifdef __cplusplus
}
#endif

#endif
