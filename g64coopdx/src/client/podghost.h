/* Glod's ghosts (docs/podrace/plan.md, section 10): a time trial's run, kept in a file on this machine
 * (glod-ghost-TRACK-RACER.bin beside glod.sav) and drawn in the next runs of that track and racer.
 *
 * A ghost is the pod's pose at each frame of the race's clock, from the start to the finish. The file, numbers
 * little-endian:
 *   0   "GLGH"
 *   4   the version (u16, 1), the track (u8, a level 0 to 42), the racer (u8, 0 to 23)
 *   8   the finish time in frames (u32), the number of poses (u32)
 *   16  the poses: G64_PODGHOST_WORDS floats each (podghost.c lists them)
 *   end the checksum (u32, FNV-1a of every byte before it)
 * The file is the player's, and may be damaged: every byte is checked before use. tests/fuzz/podghost_fuzz.c fuzzes
 * the reader. */
#ifndef G64_PODGHOST_H
#define G64_PODGHOST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_PODGHOST_WORDS 13           /* x, y, z, fx, fz, pitch, roll, each engine's x, y, z */
#define G64_PODGHOST_FRAMES (20 * 60 * 10) /* 10 minutes of frames */
#define G64_PODGHOST_MAX (16 + G64_PODGHOST_FRAMES * G64_PODGHOST_WORDS * 4 + 4)
#define G64_PODGHOST_REACH 1000000.0f   /* a place's numbers stay within this */

typedef struct {
    int track, racer;
    uint32_t time;    /* the finish time in frames */
    uint32_t frames;  /* the poses */
    float pose[G64_PODGHOST_FRAMES][G64_PODGHOST_WORDS];
} g64_podghost;

/* 1 for a pose that a ghost may hold: every number finite and in reach, the facing and the tilts at most 2. */
int g64_podghost_pose_ok(const float *pose);
/* Reads a ghost from len bytes into g. 1 when the file is whole and every value is right; else 0, and g is empty. */
int g64_podghost_read(const uint8_t *data, size_t len, g64_podghost *g);
/* Writes g into out, which holds at least G64_PODGHOST_MAX bytes; returns the length, or 0 for a ghost that is not
   right. */
size_t g64_podghost_write(const g64_podghost *g, uint8_t *out);
/* The file's name for a track and racer, such as glod-ghost-9-2.bin; 0 for a wrong track or racer. */
int g64_podghost_name(int track, int racer, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
