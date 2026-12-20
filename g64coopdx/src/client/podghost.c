/* Glod's ghost files (podghost.h). */
#include "podghost.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define GHOST_VERSION 1
#define GHOST_TRACKS 43
#define GHOST_RACERS 24

static uint32_t fnv(const uint8_t *d, size_t n) {
    uint32_t h = 2166136261u;
    size_t k;
    for (k = 0; k < n; k++)
        h = (h ^ d[k]) * 16777619u;
    return h;
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

static float get_float(const uint8_t *p) {
    uint32_t v = get32(p);
    float f;
    memcpy(&f, &v, sizeof f);
    return f;
}

int g64_podghost_pose_ok(const float *pose) {
    int k;
    for (k = 0; k < G64_PODGHOST_WORDS; k++) {
        float v = pose[k];
        float reach = k >= 3 && k <= 6 ? 2.0f : G64_PODGHOST_REACH;
        if (!isfinite(v) || v < -reach || v > reach)
            return 0;
    }
    return 1;
}

static int head_ok(int track, int racer, uint32_t time, uint32_t frames) {
    return track >= 0 && track < GHOST_TRACKS && racer >= 0 && racer < GHOST_RACERS && frames >= 1 &&
           frames <= G64_PODGHOST_FRAMES && time >= 1 && time <= frames;
}

int g64_podghost_read(const uint8_t *data, size_t len, g64_podghost *g) {
    uint32_t frames, time, k, w;
    size_t want;
    g->frames = 0;
    g->time = 0;
    if (data == NULL || len < 20 || memcmp(data, "GLGH", 4) != 0 || (data[4] | data[5] << 8) != GHOST_VERSION)
        return 0;
    time = get32(data + 8);
    frames = get32(data + 12);
    if (!head_ok(data[6], data[7], time, frames))
        return 0;
    want = 16 + (size_t)frames * G64_PODGHOST_WORDS * 4 + 4;
    if (len != want || fnv(data, want - 4) != get32(data + want - 4))
        return 0;
    for (k = 0; k < frames; k++) {
        for (w = 0; w < G64_PODGHOST_WORDS; w++)
            g->pose[k][w] = get_float(data + 16 + ((size_t)k * G64_PODGHOST_WORDS + w) * 4);
        if (!g64_podghost_pose_ok(g->pose[k]))
            return 0;
    }
    g->track = data[6];
    g->racer = data[7];
    g->time = time;
    g->frames = frames;
    return 1;
}

size_t g64_podghost_write(const g64_podghost *g, uint8_t *out) {
    uint32_t k, w;
    size_t at = 16;
    if (!head_ok(g->track, g->racer, g->time, g->frames))
        return 0;
    for (k = 0; k < g->frames; k++)
        if (!g64_podghost_pose_ok(g->pose[k]))
            return 0;
    memcpy(out, "GLGH", 4);
    out[4] = GHOST_VERSION, out[5] = 0;
    out[6] = (uint8_t)g->track, out[7] = (uint8_t)g->racer;
    put32(out + 8, g->time);
    put32(out + 12, g->frames);
    for (k = 0; k < g->frames; k++)
        for (w = 0; w < G64_PODGHOST_WORDS; w++, at += 4) {
            uint32_t v;
            memcpy(&v, &g->pose[k][w], sizeof v);
            put32(out + at, v);
        }
    put32(out + at, fnv(out, at));
    return at + 4;
}

int g64_podghost_name(int track, int racer, char *out, size_t size) {
    if (track < 0 || track >= GHOST_TRACKS || racer < 0 || racer >= GHOST_RACERS)
        return 0;
    snprintf(out, size, "glod-ghost-%d-%d.bin", track, racer);
    return 1;
}
