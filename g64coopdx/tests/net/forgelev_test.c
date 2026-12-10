/* Tests of the Forge's level writer (src/client/forgelev.c), without the game. The level here is made up: it holds
 * no game data.
 *
 * Usage: forgelev_test. Exits with 1 if a test fails. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/client/canvas.h"
#include "../../src/client/forgelev.h"
#include "../../src/client/levcheck.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

static uint8_t lev[4096];
static size_t levSize;

static void b16(int v) {
    lev[levSize++] = (uint8_t)(v >> 8);
    lev[levSize++] = (uint8_t)v;
}

static void bf(float f) {
    uint32_t v;
    memcpy(&v, &f, 4);
    b16((int)(v >> 16));
    b16((int)(v & 0xFFFF));
}

static void place(float x, float y, float z) {
    bf(x);
    bf(y);
    bf(z);
}

static float rf(const uint8_t *p) {
    uint32_t v = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    float f;
    memcpy(&f, &v, 4);
    return f;
}

/* The offsets of the level's tokens that make objects. */
static size_t atPlatA, atPlatB, atPlatC, atEnemyA, atEnemyB, atGarib1, atGarib2, atPickup;

static void platform_token(const char *name) {
    int i;
    b16(98);
    b16(0x1234);
    b16(0x5678);
    for (i = 0; i < 8; i++)
        lev[levSize++] = (uint8_t)(i < (int)strlen(name) ? name[i] : 0);
}

static void rest_instruction(void) {
    b16(154);
    b16(4);
    b16(0);
    b16(0), b16(0);
    b16(0), b16(1);
    bf(0), bf(0);
    b16(0), b16(0);
    b16(20);
}

static void make_level(void) {
    levSize = 4;
    memcpy(lev + levSize, "test", 5);
    levSize += 5;
    /* A static platform with a place and a tag. */
    atPlatA = levSize;
    platform_token("boxa");
    b16(166), place(10, 20, 30);
    b16(111), b16(0);
    /* A garib group with two garibs, between the platforms. */
    b16(133), b16(0), b16(1);
    atGarib1 = levSize;
    b16(134), place(1, 2, 3), b16(0), b16(0);
    atGarib2 = levSize;
    b16(134), place(4, 5, 6), b16(0), b16(0);
    /* A path platform with two points. */
    atPlatB = levSize;
    platform_token("boxb");
    b16(107), b16(10), place(100, 0, 0);
    b16(107), b16(10), place(200, 50, 0);
    b16(108), bf(2.0f);
    /* An enemy with a rest, then one with two instructions. */
    atEnemyA = levSize;
    b16(131), b16(3), b16(0), place(7, 8, 9), bf(1.5f);
    rest_instruction();
    b16(132);
    atEnemyB = levSize;
    b16(131), b16(3), b16(0), place(70, 80, 90), bf(-1.0f);
    rest_instruction();
    rest_instruction();
    b16(132);
    atPickup = levSize;
    b16(135), b16(5), b16(300), b16(300), place(11, 12, 13);
    /* A platform without a place. */
    atPlatC = levSize;
    platform_token("boxc");
    b16(0x7D00);
    lev[0] = (uint8_t)(levSize >> 24);
    lev[1] = (uint8_t)(levSize >> 16);
    lev[2] = (uint8_t)(levSize >> 8);
    lev[3] = (uint8_t)levSize;
}

/* The made-up level with a boss arena's parts before its end token: a puzzle that waits for an enemy's death, a
   puzzle that only sets the camera, a puzzle that starts a cameo, and the cameo with an instruction. */
static void make_boss_level(void) {
    make_level();
    levSize -= 2;
    /* NME_DEAD (24 + 9) of enemy 1, then START_MOVE (0 + 45). */
    b16(4), b16(7), b16(1), b16(149), b16(33), b16(1), b16(1);
    b16(150), b16(45), bf(10), b16(0), b16(0), b16(0), b16(4);
    /* SET_CAM_DIST (20 + 45). */
    b16(4), b16(150), b16(65), bf(150), b16(0), b16(0), b16(0), b16(0);
    /* START_CAMEO (36 + 45). */
    b16(4), b16(7), b16(1), b16(150), b16(81), b16(0), b16(0), b16(0), b16(0), b16(0), b16(0);
    /* A cameo with a ROTATE_ACTOR instruction. */
    b16(170), b16(171), b16(3), b16(-1), bf(8), b16(40), b16(2);
    b16(0x7D00);
    lev[0] = (uint8_t)(levSize >> 24);
    lev[1] = (uint8_t)(levSize >> 16);
    lev[2] = (uint8_t)(levSize >> 8);
    lev[3] = (uint8_t)levSize;
}

static G64ForgeObject object(int kind, size_t fileAt, int state, float x, float y, float z) {
    G64ForgeObject o;
    memset(&o, 0, sizeof o);
    o.kind = (uint8_t)kind;
    o.fileAt = fileAt ? (uint32_t)fileAt + 1 : 0;
    o.state = (uint8_t)state;
    o.anchor[0] = x, o.anchor[1] = y, o.anchor[2] = z;
    o.qw = 1.0f;
    o.flags = G64_FORGE_MOVABLE | G64_FORGE_TURNABLE;
    o.startYaw = -1.0f;
    return o;
}

/* The added objects' tokens: a pick-up's, whatever is asked for. */
static int fake_tokens(uint16_t what, const float pos[3], float yaw, uint8_t *out, int max) {
    uint32_t v;
    int k;
    (void)yaw;
    if (max < 20 || (what >> 12) != G64_FORGE_PICKUP)
        return 0;
    out[0] = 0, out[1] = 135;
    out[2] = 0, out[3] = (uint8_t)(what & 0xFF);
    out[4] = 1, out[5] = 44;
    out[6] = 1, out[7] = 44;
    for (k = 0; k < 3; k++) {
        memcpy(&v, &pos[k], 4);
        out[8 + 4 * k] = (uint8_t)(v >> 24);
        out[9 + 4 * k] = (uint8_t)(v >> 16);
        out[10 + 4 * k] = (uint8_t)(v >> 8);
        out[11 + 4 * k] = (uint8_t)v;
    }
    return 20;
}

/* The tokens of a level, in order. */
static int seen[256], seenCount;
static size_t seenAt[256];
static void see(void *user, size_t at, int token) {
    (void)user;
    if (seenCount < 256) {
        seenAt[seenCount] = at;
        seen[seenCount++] = token;
    }
}

static int count_of(const uint8_t *d, size_t n, int token) {
    size_t at;
    int i, c = 0;
    seenCount = 0;
    if (g64_lev_check(d, n, see, NULL, &at) != NULL)
        return -1;
    for (i = 0; i < seenCount; i++)
        c += seen[i] == token;
    return c;
}

/* Writes two inputs for the fuzz target (tests/fuzz/forgelev_fuzz.c) from the made-up level: the level without
   objects, and with one moved garib. An input is a count, 24 bytes for each object, and the level file. */
static void write_seeds(const char *prefix) {
    char path[600];
    uint8_t object[24];
    float at[3] = {9.0f, 8.0f, 7.0f};
    FILE *f;
    snprintf(path, sizeof path, "%s-0", prefix);
    f = fopen(path, "wb");
    if (f) {
        fputc(0, f);
        fwrite(lev, 1, levSize, f);
        fclose(f);
    }
    memset(object, 0, sizeof object);
    object[0] = G64_FORGE_GARIB;
    object[1] = G64_FORGE_EDITED;
    object[2] = G64_FORGE_MOVABLE;
    object[5] = (uint8_t)(atGarib1 + 1);
    object[6] = (uint8_t)((atGarib1 + 1) >> 8);
    memcpy(object + 7, at, 12);
    snprintf(path, sizeof path, "%s-1", prefix);
    f = fopen(path, "wb");
    if (f) {
        fputc(1, f);
        fwrite(object, 1, sizeof object, f);
        fwrite(lev, 1, levSize, f);
        fclose(f);
    }
    /* The boss arena's parts, for both strips. */
    make_boss_level();
    snprintf(path, sizeof path, "%s-2", prefix);
    f = fopen(path, "wb");
    if (f) {
        fputc(0, f);
        fwrite(lev, 1, levSize, f);
        fclose(f);
    }
    make_level();
}

int main(int argc, char **argv) {
    G64ForgeObject objs[8];
    uint8_t *out = NULL;
    size_t n = 0, at;
    const char *why;
    int changes = -1, ok, i;
    char name[40];
    make_level();
    if (argc > 1) {
        write_seeds(argv[1]);
        return 0;
    }
    check(g64_lev_check(lev, levSize, NULL, NULL, &at) == NULL, "the made-up level passes the structure check");

    why = g64_forge_level_write(lev, levSize, NULL, 0, fake_tokens, &out, &n, &changes);
    check(!why && n == levSize && memcmp(out, lev, n) == 0 && changes == 0,
          "a level without edits comes back with the same bytes");
    free(out);
    objs[0] = object(G64_FORGE_PLATFORM, atPlatA, 0, 99, 99, 99);
    objs[1] = object(G64_FORGE_ENEMY, atEnemyA, G64_FORGE_LOCKED, 99, 99, 99);
    why = g64_forge_level_write(lev, levSize, objs, 2, fake_tokens, &out, &n, &changes);
    check(!why && n == levSize && memcmp(out, lev, n) == 0 && changes == 0,
          "objects that no edit changed, a locked one too, leave the bytes as they are");
    free(out);

    /* Moves. */
    objs[0] = object(G64_FORGE_PLATFORM, atPlatA, G64_FORGE_EDITED, -1, -2, -3);
    objs[1] = object(G64_FORGE_PLATFORM, atPlatB, G64_FORGE_EDITED, 110, 5, -7);
    objs[1].flags = G64_FORGE_MOVABLE | G64_FORGE_PATH;
    objs[2] = object(G64_FORGE_ENEMY, atEnemyA, G64_FORGE_EDITED, 17, 18, 19);
    objs[2].startYaw = 0.25f;
    objs[3] = object(G64_FORGE_ENEMY, atEnemyB, G64_FORGE_EDITED, 71, 81, 91);
    objs[3].startYaw = -1.0f;
    objs[4] = object(G64_FORGE_GARIB, atGarib2, G64_FORGE_EDITED, 40, 50, 60);
    objs[5] = object(G64_FORGE_PICKUP, atPickup, G64_FORGE_EDITED, 21, 22, 23);
    why = g64_forge_level_write(lev, levSize, objs, 6, fake_tokens, &out, &n, &changes);
    ok = !why && n == levSize && changes == 6;
    if (ok) {
        ok &= rf(out + atPlatA + 16) == -1 && rf(out + atPlatA + 20) == -2 && rf(out + atPlatA + 24) == -3;
        /* Both path points moved by (10, 5, -7). */
        ok &= rf(out + atPlatB + 18) == 110 && rf(out + atPlatB + 22) == 5 && rf(out + atPlatB + 26) == -7;
        ok &= rf(out + atPlatB + 34) == 210 && rf(out + atPlatB + 38) == 55 && rf(out + atPlatB + 42) == -7;
        ok &= rf(out + atEnemyA + 6) == 17 && rf(out + atEnemyA + 14) == 19 && rf(out + atEnemyA + 18) == 0.25f;
        ok &= rf(out + atEnemyB + 6) == 71 && rf(out + atEnemyB + 18) == -1.0f;
        ok &= rf(out + atGarib2 + 2) == 40 && rf(out + atGarib1 + 2) == 1;
        ok &= rf(out + atPickup + 8) == 21 && rf(out + atPickup + 16) == 23 && out[atPickup + 3] == 5;
    }
    check(ok, "a move sets a platform's POS, shifts every point of a path, and sets an enemy's, a garib's and a "
              "pick-up's own fields; an enemy without a start turn keeps none");
    free(out);

    /* A turn: a LANDROT right after the PLATFORM token. A platform without a place gets a POS after it. */
    objs[0] = object(G64_FORGE_PLATFORM, atPlatA, G64_FORGE_EDITED, 10, 20, 30);
    objs[0].qy = 0.70710678f, objs[0].qw = 0.70710678f;
    objs[1] = object(G64_FORGE_PLATFORM, atPlatC, G64_FORGE_EDITED, 5, 6, 7);
    objs[1].qy = 1.0f, objs[1].qw = 0.0f;
    why = g64_forge_level_write(lev, levSize, objs, 2, fake_tokens, &out, &n, &changes);
    ok = !why && n == levSize + 14 + 28 && changes == 2;
    if (ok) {
        const uint8_t *p = out + atPlatA + 14, *c = out + atPlatC + 14 + 14;
        ok &= p[0] == 0 && p[1] == 147 && rf(p + 2) == 0 && fabsf(rf(p + 6) - 1.5707963f) < 1e-5f && rf(p + 10) == 0;
        ok &= p[14] == 0 && p[15] == 166 && rf(p + 16) == 10;
        ok &= c[0] == 0 && c[1] == 147 && fabsf(rf(c + 6) - 3.1415927f) < 1e-5f && c[14] == 0 && c[15] == 166 &&
              rf(c + 16) == 5 && rf(c + 24) == 7 && c[28] == 0x7D && c[29] == 0;
        ok &= ((size_t)out[0] << 24 | (size_t)out[1] << 16 | (size_t)out[2] << 8 | out[3]) == n;
    }
    check(ok, "a turned platform gets a LANDROT after its PLATFORM token, and one without a place gets a POS; the "
              "file's length is its new size");
    if (ok) {
        /* The turn is written again into the token that is there now. */
        uint8_t *again = NULL;
        size_t m = 0;
        objs[0].fileAt = (uint32_t)atPlatA + 1;
        objs[0].qy = 0.0f, objs[0].qw = 1.0f;
        why = g64_forge_level_write(out, n, objs, 1, fake_tokens, &again, &m, &changes);
        ok = !why && m == n && again[atPlatA + 15] == 147 && rf(again + atPlatA + 20) == 0.0f;
        check(ok, "a second turn of the saved level writes into the LANDROT that is there");
        free(again);
    }
    free(out);

    /* Deletes. */
    objs[0] = object(G64_FORGE_PLATFORM, atPlatB, G64_FORGE_DELETED | G64_FORGE_EDITED, 0, 0, 0);
    objs[1] = object(G64_FORGE_ENEMY, atEnemyB, G64_FORGE_DELETED, 0, 0, 0);
    objs[2] = object(G64_FORGE_GARIB, atGarib1, G64_FORGE_DELETED, 0, 0, 0);
    objs[3] = object(G64_FORGE_PICKUP, atPickup, G64_FORGE_DELETED, 0, 0, 0);
    why = g64_forge_level_write(lev, levSize, objs, 4, fake_tokens, &out, &n, &changes);
    ok = !why && changes == 4 && n == levSize - (14 + 16 + 16 + 6) - (22 + 28 + 28 + 2) - 18 - 20;
    if (ok)
        ok &= count_of(out, n, 98) == 2 && count_of(out, n, 107) == 0 && count_of(out, n, 108) == 0 &&
              count_of(out, n, 131) == 1 && count_of(out, n, 154) == 1 && count_of(out, n, 132) == 1 &&
              count_of(out, n, 134) == 1 && count_of(out, n, 135) == 0 && count_of(out, n, 111) == 1;
    check(ok, "a deleted platform goes with its path, an enemy with its instructions, a garib and a pick-up alone");
    free(out);

    /* Adds: before the end token. One that was deleted again leaves nothing. */
    objs[0] = object(G64_FORGE_PICKUP, 0, G64_FORGE_ADDED, 31, 32, 33);
    objs[0].what = G64_FORGE_WHAT(G64_FORGE_PICKUP, 4);
    objs[1] = object(G64_FORGE_PICKUP, 0, G64_FORGE_ADDED | G64_FORGE_DELETED, 1, 1, 1);
    objs[1].what = G64_FORGE_WHAT(G64_FORGE_PICKUP, 6);
    objs[2] = object(G64_FORGE_PICKUP, 0, 0, 1, 1, 1); /* one that the game made by itself */
    why = g64_forge_level_write(lev, levSize, objs, 3, fake_tokens, &out, &n, &changes);
    ok = !why && changes == 1 && n == levSize + 20 && memcmp(out + 4, lev + 4, levSize - 6) == 0 &&
         out[levSize - 2] == 0 && out[levSize - 1] == 135 && out[levSize + 1] == 4 && rf(out + levSize + 6) == 31 &&
         out[n - 2] == 0x7D && out[n - 1] == 0 && count_of(out, n, 135) == 2;
    check(ok, "an added object's tokens come before the end token; a deleted add and the game's own objects don't");
    free(out);

    /* Refusals. */
    objs[0] = object(G64_FORGE_PLATFORM, atPlatA + 2, G64_FORGE_EDITED, 1, 2, 3);
    ok = g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL && out == NULL;
    objs[0] = object(G64_FORGE_ENEMY, atPlatA, G64_FORGE_DELETED, 1, 2, 3);
    ok &= g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL;
    objs[0] = object(G64_FORGE_GARIB, 0, G64_FORGE_EDITED, 1, 2, 3);
    ok &= g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL;
    check(ok, "an edited object that names no token of its kind is refused");
    objs[0] = object(G64_FORGE_GARIB, atGarib1, G64_FORGE_EDITED, 1, 2, (float)HUGE_VAL);
    ok = g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL;
    objs[0] = object(G64_FORGE_PICKUP, atPickup, G64_FORGE_EDITED, 1, 200000.0f, 3);
    ok &= g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL;
    objs[0] = object(G64_FORGE_PICKUP, 0, G64_FORGE_ADDED, 1, 2, 3);
    objs[0].what = G64_FORGE_WHAT(G64_FORGE_ENEMY, 4);
    ok &= g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes) != NULL;
    ok &= g64_forge_level_write(lev, levSize - 1, NULL, 0, fake_tokens, &out, &n, &changes) != NULL;
    ok &= g64_forge_level_write(lev, 7, NULL, 0, fake_tokens, &out, &n, &changes) != NULL;
    check(ok, "a place that is no number or too far, an add without tokens and a cut file are refused");
    {
        /* A deleted platform whose mode a later token needs: VENT, PLATFORM, DUMMY, TERRAIN. */
        size_t keep = levSize, atP;
        int z;
        levSize -= 2;
        b16(162);
        for (z = 0; z < 15; z++)
            b16(0);
        atP = levSize;
        platform_token("boxd");
        b16(93);
        b16(106), b16(1);
        b16(0x7D00);
        lev[2] = (uint8_t)(levSize >> 8);
        lev[3] = (uint8_t)levSize;
        objs[0] = object(G64_FORGE_PLATFORM, atP, G64_FORGE_DELETED, 0, 0, 0);
        why = g64_forge_level_write(lev, levSize, objs, 1, fake_tokens, &out, &n, &changes);
        free(out);
        check(g64_lev_check(lev, levSize, NULL, NULL, &at) == NULL && why != NULL,
              "a delete that would change what a later token means is refused");
        levSize = keep;
        make_level();
    }
    /* The list names one platform's token two and three times, each with a move and a turn. */
    for (i = 0; i < 3; i++) {
        objs[i] = object(G64_FORGE_PLATFORM, atPlatA, G64_FORGE_EDITED, 10, 20, 30);
        objs[i].qy = 0.70710678f;
        objs[i].qw = 0.70710678f;
    }
    ok = g64_forge_level_write(lev, levSize, objs, 2, fake_tokens, &out, &n, &changes) != NULL && out == NULL;
    ok &= g64_forge_level_write(lev, levSize, objs, 3, fake_tokens, &out, &n, &changes) != NULL && out == NULL;
    objs[1] = object(G64_FORGE_GARIB, atGarib1, G64_FORGE_DELETED, 0, 0, 0);
    objs[2] = object(G64_FORGE_GARIB, atGarib1, G64_FORGE_EDITED, 1, 2, 3);
    ok &= g64_forge_level_write(lev, levSize, objs + 1, 2, fake_tokens, &out, &n, &changes) != NULL && out == NULL;
    check(ok, "a list that names one token for two or three objects is refused");
    g64_forge_folder_name("My  Jump Course #2!", name, sizeof name);
    ok = strcmp(name, "my-jump-course-2") == 0;
    g64_forge_folder_name("../..\\x", name, sizeof name);
    ok &= strcmp(name, "x") == 0;
    g64_forge_folder_name("///", name, sizeof name);
    ok &= strcmp(name, "level") == 0;
    g64_forge_folder_name("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefgh", name, sizeof name);
    ok &= strlen(name) == 36;
    for (i = 0; name[i]; i++)
        ok &= (name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9');
    check(ok, "a pack's folder name holds lower-case letters, digits and single dashes only");

    /* The boss arenas' strip (canvas.h). */
    make_boss_level();
    check(g64_lev_check(lev, levSize, NULL, NULL, &at) == NULL, "the made-up boss arena passes the structure check");
    why = g64_boss_strip(lev, levSize, &out, &n, &changes);
    ok = !why && g64_lev_check(out, n, NULL, NULL, &at) == NULL;
    ok = ok && count_of(out, n, 131) == 0 && count_of(out, n, 132) == 0 && count_of(out, n, 154) == 0;
    check(ok, "the boss strip leaves out every enemy with its instructions");
    ok = ok && count_of(out, n, 170) == 0 && count_of(out, n, 171) == 0;
    check(ok, "the boss strip leaves out the cameo with its instruction");
    ok = ok && count_of(out, n, 4) == 1 && count_of(out, n, 149) == 0 && count_of(out, n, 150) == 1 &&
         count_of(out, n, 7) == 0;
    for (i = 0; ok && i < seenCount; i++)
        if (seen[i] == 150)
            ok = out[seenAt[i] + 2] == 0 && out[seenAt[i] + 3] == 65;
    check(ok, "the boss strip leaves out the puzzles on an enemy and the one that starts the cameo, and keeps the "
              "camera's");
    ok = ok && count_of(out, n, 98) == 3 && count_of(out, n, 133) == 1 && count_of(out, n, 134) == 2 &&
         count_of(out, n, 135) == 1 && count_of(out, n, 166) == 1;
    check(ok, "the boss strip keeps the platforms, garibs and pick-ups");
    ok = ok && (size_t)(out[0] << 24 | out[1] << 16 | out[2] << 8 | out[3]) == n &&
         changes == 3 + 4 + 4 + 3 + 2;
    /* The two enemies (3 and 4 tokens), the two puzzles (4 and 3) and the cameo (2). */
    check(ok, "the stripped file's first word is its size, and the count of tokens left out is right");
    free(out);
    out = NULL;
    why = g64_canvas_strip(lev, levSize, &out, &n, &changes);
    check(!why && count_of(out, n, 4) == 0 && count_of(out, n, 150) == 0, "the canvas's strip leaves out every puzzle");
    free(out);
    {
        /* A puzzle, two cameos and a condition on an enemy. The fuzz target found it: the first strip left out the
           cameos, and a second strip then joined the condition to the puzzle. */
        static const uint8_t joined[] = {
            0x00, 0x00, 0x00, 0x71, 0x04, 0xff, 0x00, 0x00, 0x04, 0x00, 0xaa, 0x00, 0xab, 0x00, 0x06, 0x71,
            0x00, 0xa2, 0xfb, 0xff, 0x00, 0x00, 0x04, 0x00, 0xaa, 0x00, 0xab, 0x00, 0x06, 0x00, 0xa9, 0x2a,
            0x04, 0x19, 0x00, 0x00, 0x04, 0x00, 0x95, 0x00, 0x19, 0x00, 0x00, 0x95, 0x12, 0x7d, 0x00, 0x6a,
            0xdb, 0x00, 0xaa, 0x00, 0xab, 0x00, 0x06, 0x2a, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00, 0x04, 0x00,
            0xaa, 0x00, 0xab, 0x00, 0x06, 0x71, 0x00, 0xa2, 0xfb, 0xff, 0xdb, 0x00, 0xaa, 0x00, 0xab, 0x00,
            0x06, 0x71, 0x00, 0xc2, 0xfb, 0xff, 0xdb, 0x00, 0xaa, 0x00, 0xab, 0x00, 0x06, 0x2b, 0x00, 0x01,
            0xab, 0x00, 0xff, 0x00, 0xaa, 0x7d, 0x00, 0x00, 0x00, 0xaa, 0xff, 0xfb, 0x00, 0x00, 0xdb, 0x00,
            0x06
        };
        uint8_t *again = NULL;
        size_t m = 0;
        out = NULL;
        why = g64_boss_strip(joined, sizeof joined, &out, &n, &changes);
        ok = !why && count_of(out, n, 4) == 0 && count_of(out, n, 149) == 0 && changes == 6;
        ok = ok && g64_boss_strip(out, n, &again, &m, &changes) == NULL && changes == 0 && m == n &&
             memcmp(again, out, n) == 0;
        check(ok, "the boss strip runs again when a token it left out joined a condition to its puzzle");
        free(again);
        free(out);
    }
    printf("%s the Forge's level writer\n", failures ? "FAIL" : "ok  ");
    return failures != 0;
}
