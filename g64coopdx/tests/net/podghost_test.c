/* Glod's ghost files (src/client/podghost.c): a ghost written and read back, its name, and damaged files. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../src/client/podghost.h"

static int failed;
static g64_podghost g, back;
static uint8_t buf[G64_PODGHOST_MAX];

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

int main(void) {
    char name[64];
    size_t n;
    uint32_t k;
    int w;
    g.track = 9, g.racer = 2, g.frames = 600, g.time = 590;
    for (k = 0; k < g.frames; k++)
        for (w = 0; w < G64_PODGHOST_WORDS; w++)
            g.pose[k][w] = w >= 3 && w <= 6 ? 0.5f : (float)k * 3.25f - (float)w * 100.0f;
    n = g64_podghost_write(&g, buf);
    check(n == 16 + 600 * G64_PODGHOST_WORDS * 4 + 4, "a ghost of 600 poses writes its header, poses and checksum");
    check(g64_podghost_read(buf, n, &back) && back.track == 9 && back.racer == 2 && back.time == 590 &&
              back.frames == 600 && memcmp(back.pose, g.pose, sizeof g.pose[0] * 600) == 0,
          "it reads back the same");
    check(g64_podghost_name(9, 2, name, sizeof name) && strcmp(name, "glod-ghost-9-2.bin") == 0 &&
              !g64_podghost_name(43, 2, name, sizeof name) && !g64_podghost_name(9, 24, name, sizeof name),
          "its name, and none for a wrong track or racer");
    buf[100] ^= 1;
    check(!g64_podghost_read(buf, n, &back) && back.frames == 0, "a changed byte: the checksum refuses it");
    buf[100] ^= 1;
    check(!g64_podghost_read(buf, n - 1, &back) && !g64_podghost_read(buf, n + 1, &back),
          "a file a byte short or long is refused");
    g.pose[5][0] = NAN;
    check(g64_podghost_write(&g, buf) == 0, "a pose that isn't a number is not written");
    g.pose[5][0] = 0.0f;
    g.pose[5][3] = 3.0f;
    check(g64_podghost_write(&g, buf) == 0, "a facing past 2 is not written");
    g.pose[5][3] = 0.5f;
    g.time = 601;
    check(g64_podghost_write(&g, buf) == 0, "a finish after the last pose is not written");
    g.time = 590;
    g.frames = G64_PODGHOST_FRAMES + 1;
    check(g64_podghost_write(&g, buf) == 0, "too many poses are not written");
    printf("ok: %d failures\n", failed);
    return failed != 0;
}
