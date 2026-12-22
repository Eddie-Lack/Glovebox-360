/* Fuzz target for a pack's archive (src/client/packzip.c): the input is the archive's bytes. The reader must refuse
   or give files that lie inside the archive. The corpus starts with an archive of a small pack. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/packzip.h"

static void inside(const uint8_t *zip, size_t n, const uint8_t *d, size_t len) {
    if (d && (d < zip || len > n || d > zip + n - len))
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    g64_pack_zip_files f;
    char err[128];
    uint8_t *copy = malloc(size ? size : 1);
    if (!copy)
        return 0;
    memcpy(copy, data, size);
    if (g64_pack_zip_read(copy, size, &f, err, sizeof err) == 0) {
        size_t n2 = 0;
        uint8_t *again;
        inside(copy, size, f.manifest, f.manifestSize);
        inside(copy, size, f.lev, f.levSize);
        inside(copy, size, f.script, f.scriptSize);
        inside(copy, size, f.models, f.modelsSize);
        inside(copy, size, f.about, f.aboutSize);
        /* What was read writes an archive that reads back the same. */
        again = g64_pack_zip_write(&f, &n2);
        if (again) {
            g64_pack_zip_files g;
            if (g64_pack_zip_read(again, n2, &g, err, sizeof err) != 0 || g.manifestSize != f.manifestSize ||
                memcmp(g.manifest, f.manifest, f.manifestSize) != 0)
                abort();
            free(again);
        }
    }
    free(copy);
    return 0;
}
