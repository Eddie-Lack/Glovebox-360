/* Glod's racers and pod models without the game (weemitt/src/game/g64podroster.h and g64podmodels.h). make pod-unit
 * runs it; make test does too. */
#include <stdio.h>
#include <string.h>

typedef short s16;
typedef unsigned char u8;

#include "../../weemitt/src/game/g64podroster.h"
#include "../../weemitt/src/game/g64podmodels.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static void test_stats(void) {
    int k, s, open = 0, locked = 0, secret = 0, sumsOk = 1, rangesOk = 1, namesOk = 1;
    for (k = 0; k < G64PR_RACERS; k++) {
        const G64PRRacer *r = &g64prRacers[k];
        int sum = 0, strong = 0, weak = 0, j;
        for (s = 0; s < 7; s++) {
            int v = r->stats[s];
            sum += v;
            strong += v >= 130 && v <= 160;
            weak += v >= 50 && v <= 70;
            if (!(v >= 50 && v <= 70) && !(v >= 80 && v <= 120) && !(v >= 130 && v <= 160))
                rangesOk = 0;
        }
        /* Glover and Button are all round, and the Wizard is high in everything. */
        if (k == 23) {
            sumsOk &= sum == 980;
        } else {
            sumsOk &= sum >= 660 && sum <= 740;
            if (k != 0 && k != 15 && (strong < 1 || weak < 1))
                rangesOk = 0;
        }
        open += r->open == G64PR_OPEN;
        locked += r->open == G64PR_LOCKED;
        secret += r->open == G64PR_SECRET;
        if (strlen(r->name) == 0 || strlen(r->pod) == 0)
            namesOk = 0;
        for (j = 0; j < k; j++)
            if (!strcmp(g64prRacers[j].name, r->name) || !strcmp(g64prRacers[j].pod, r->pod))
                namesOk = 0;
    }
    check(sumsOk, "each racer's stats sum to 700 give or take 40, the Wizard's to 980");
    check(rangesOk, "each stat is weak, middle or strong, and each racer but the all-round ones has a strong and a weak");
    check(open == 16 && locked == 6 && secret == 2, "16 open, 6 locked, 2 secret");
    check(namesOk, "every name and pod name is its own");
    check(g64pr_open_mask() == 0xFFFFu, "the open racers are the first 16");
}

static void test_steps(void) {
    uint32_t open = g64pr_open_mask();
    check(g64pr_step(0, 1, open) == 1 && g64pr_step(0, -1, open) == 15, "a step from the first goes round");
    check(g64pr_step(15, 1, open) == 0, "a step past the last open racer comes back to the first");
    check(g64pr_step(3, 1, 1u << 3) == 3, "with one racer open, a step stays");
    check(g64pr_valid(20, open) == 0 && g64pr_valid(5, open) == 5 && g64pr_valid(-4, open) == 0 &&
              g64pr_valid(99, open) == 0,
          "a racer that is not open becomes the next open one");
    check(g64pr_step(22, 1, open | (1u << 23)) == 23, "a secret racer that is open is in the steps");
}

static void test_bots(void) {
    uint32_t open = g64pr_open_mask(), taken = (1u << 0) | (1u << 5);
    int32_t a[15], b[15], k, j, distinct = 1, allOpen = 1, same = 1, other = 0;
    g64pr_bot_racers(open, taken, 1234, 14, a);
    g64pr_bot_racers(open, taken, 1234, 14, b);
    for (k = 0; k < 14; k++) {
        allOpen &= (open & (1u << a[k])) != 0 && !(taken & (1u << a[k]));
        for (j = 0; j < k; j++)
            distinct &= a[k] != a[j];
    }
    check(distinct && allOpen, "14 bots get 14 open racers that no player has");
    g64pr_bot_racers(open, taken, 1234, 14, b);
    for (k = 0; k < 14; k++)
        same &= a[k] == b[k];
    check(same, "the same seed gives the same racers");
    g64pr_bot_racers(open, taken, 4321, 14, b);
    for (k = 0; k < 14; k++)
        other += a[k] != b[k];
    check(other > 0, "another seed gives another order");
    g64pr_bot_racers(1u << 2, 1u << 2, 7, 3, a);
    check(a[0] == 2 && a[1] == 2 && a[2] == 2, "with every open racer taken, the bots share them");
    g64pr_bot_racers(0, 0, 7, 2, a);
    check(a[0] == 0 && a[1] == 0, "with none open, the bots take the first");
}

static void test_models(void) {
    int m, k, t, batchesOk = 1, sizeOk = 1, used = 1, drawn = 0, effects = 0;
    /* Each racer's set, then each racer's set for the far view. The effects' shapes between them have their own check. */
    for (m = 0; m < G64_POD_SETS * 3; m++) {
        const G64PodMesh *mesh = &g64PodMeshes[m];
        int lo[3] = {99999, 99999, 99999}, hi[3] = {-99999, -99999, -99999};
        if (m / 3 == G64_POD_EFFECTS) {
            effects += mesh->count > 0;
            continue;
        }
        /* A pilot from the game has no mesh. */
        if (m % 3 == 2) {
            if (mesh->count < 1)
                continue;
            drawn++;
        } else if (mesh->count < 1) {
            used = 0;
        }
        for (k = mesh->first; k < mesh->first + mesh->count; k++) {
            const G64PodBatch *b = &g64PodBatches[k];
            if (b->verts < 3 || b->verts > 32 || b->tris < 1 || b->vert + b->verts > G64_POD_MODEL_VERTS)
                batchesOk = 0;
            for (t = b->tri; t < b->tri + b->tris; t++)
                if (g64PodTris[t][0] >= b->verts || g64PodTris[t][1] >= b->verts || g64PodTris[t][2] >= b->verts)
                    batchesOk = 0;
            for (t = b->vert; t < b->vert + b->verts; t++) {
                int a;
                for (a = 0; a < 3; a++) {
                    lo[a] = g64PodVerts[t][a] < lo[a] ? g64PodVerts[t][a] : lo[a];
                    hi[a] = g64PodVerts[t][a] > hi[a] ? g64PodVerts[t][a] : hi[a];
                }
            }
        }
        /* A cockpit fits in 36 by 30 by 44 units round the pod's place, an engine in 22 by 34 by 44, a pilot in 14 by
           16 by 12. */
        if (m % 3 == 2) {
            if (hi[0] - lo[0] > 14 * G64_POD_MODEL_SCALE || hi[1] - lo[1] > 16 * G64_POD_MODEL_SCALE ||
                hi[2] - lo[2] > 12 * G64_POD_MODEL_SCALE || lo[1] < -G64_POD_MODEL_SCALE)
                sizeOk = 0;
        } else if (m % 3 == 0) {
            if (hi[0] - lo[0] > 36 * G64_POD_MODEL_SCALE || hi[1] - lo[1] > 30 * G64_POD_MODEL_SCALE ||
                hi[2] - lo[2] > 44 * G64_POD_MODEL_SCALE)
                sizeOk = 0;
        } else if (hi[0] - lo[0] > 22 * G64_POD_MODEL_SCALE || hi[1] - lo[1] > 34 * G64_POD_MODEL_SCALE ||
                   hi[2] - lo[2] > 44 * G64_POD_MODEL_SCALE) {
            sizeOk = 0;
        }
        if (!sizeOk) {
            printf("     mesh %d: %d %d %d\n", m, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
            sizeOk = 1;
            used = 0;
        }
    }
    check(G64_POD_MODELS == G64PR_RACERS, "a model for each racer");
    check(G64_POD_SETS == 2 * G64PR_RACERS + 1 && G64_POD_FAR == G64_POD_EFFECTS + 1 && effects == 3,
          "a far model for each racer, and the three shapes of the effects");
    check(batchesOk, "each batch has 3 to 32 vertices and its triangles' corners are in it");
    check(used, "every cockpit, engine and pilot fits its size, and every cockpit and engine has a batch");
    check(drawn == 20, "the 10 racers of Glod's own have a pilot drawn from scratch, in both sets");
}

int main(void) {
    test_stats();
    test_steps();
    test_bots();
    test_models();
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
