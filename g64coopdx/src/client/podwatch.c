/* g64coopdx: the camera director of Glod's watched races (podwatch.h). */
#include "podwatch.h"

#include <math.h>
#include <string.h>

#define SHOT_MIN 70       /* a shot's planned frames: 3.5 to 8 seconds at 20 frames a second */
#define SHOT_SPAN 90
#define WRECK_SHOT 50     /* a shot of a wreck */
#define EVENT_AFTER 30    /* an event cuts in only after this many frames of a shot */
#define BLOCKED_MOVING 3  /* frames in a row a moving camera may have something between it and the pod */
#define BLOCKED_FIXED 8   /* and a fixed camera */
#define FIGHT_NEAR 220.0f /* two pods of neighboring places this near fight for the place */
#define FIXED_NEAR 450.0f /* a fixed camera is this far ahead of the pod at least */
#define FIXED_FAR 2400.0f /* and this far at most */
#define FIXED_PAST 500.0f /* it is left once the pod is this far past it */
#define FIXED_LOST 3400.0f
#define ENGINES_AHEAD 70.0f

static uint32_t rnd(g64_podwatch *w) {
    uint32_t x = w->rng ? w->rng : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return x;
}

void g64_podwatch_reset(g64_podwatch *w, uint32_t seed) {
    memset(w, 0, sizeof *w);
    w->rng = seed ? seed : 1;
    w->focus = -1;
    w->holdShot = -1;
    w->recent[0] = w->recent[1] = w->recent[2] = -1;
    w->side = 1;
}

/* A pod the cameras can show: in the race, and not hidden while it waits to come back. */
static int shown(const g64_podwatch_race *r, int k) {
    return k >= 0 && k < r->count && k < G64_PODWATCH_PODS && r->pod[k].kind != 0 &&
           !((r->pod[k].state & 2) && !(r->pod[k].state & 1));
}

static float flat(float ax, float az, float bx, float bz) {
    return sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz));
}

/* The pod to show next: the leader, a fight for a place, a boost and the last lap count for a pod; the pod shown
   now and the pods shown lately count against it. */
static int pick_focus(g64_podwatch *w, const g64_podwatch_race *r) {
    int k, j, best = -1, bestScore = -1000;
    for (k = 0; k < r->count && k < G64_PODWATCH_PODS; k++) {
        const g64_podwatch_pod *p = &r->pod[k];
        int score = (int)(rnd(w) % 4);
        if (!shown(r, k))
            continue;
        if (p->place == 1)
            score += 3;
        for (j = 0; j < r->count && j < G64_PODWATCH_PODS; j++)
            if (j != k && shown(r, j) && (r->pod[j].place == p->place + 1 || r->pod[j].place == p->place - 1) &&
                flat(p->x, p->z, r->pod[j].x, r->pod[j].z) < FIGHT_NEAR) {
                score += 4;
                break;
            }
        if (p->state & 4)
            score += 2;
        if (p->state & 1)
            score -= 20;
        if (!p->finished && r->laps > 0 && p->lap >= r->laps - 1 && p->place <= 3) {
            score += 3;
            if (p->place == 1 && r->points > 0 && p->seg * 100 >= r->points * 80)
                score += 8;
        }
        if (p->finished && r->phase == 3)
            score -= 6;
        if (k == w->focus)
            score -= 4;
        for (j = 0; j < 3; j++)
            if (w->recent[j] == k)
                score -= 2;
        if (score > bestScore) {
            bestScore = score;
            best = k;
        }
    }
    return best;
}

/* The next shown pod after the focus, in the order of the places. */
static int next_pod(const g64_podwatch_race *r, int focus) {
    int place = shown(r, focus) ? r->pod[focus].place : 0, step, k;
    for (step = 1; step <= G64_PODWATCH_PODS; step++) {
        int want = (place - 1 + step) % G64_PODWATCH_PODS + 1;
        for (k = 0; k < r->count && k < G64_PODWATCH_PODS; k++)
            if (shown(r, k) && r->pod[k].place == want)
                return k;
    }
    for (k = 0; k < r->count && k < G64_PODWATCH_PODS; k++)
        if (shown(r, k) && k != focus)
            return k;
    return focus;
}

static void aim_of(const g64_podwatch_pod *p, float aim[3]) {
    aim[0] = p->x, aim[1] = p->y + 6.0f, aim[2] = p->z;
}

/* The view of the shot as the director's state has it. */
static void pose(const g64_podwatch *w, const g64_podwatch_race *r, g64_podwatch_view *v) {
    const g64_podwatch_pod *p = &r->pod[w->focus];
    float fx = w->face[0], fz = w->face[1], rx = -fz * (float)w->side, rz = fx * (float)w->side;
    float sp = sqrtf(p->vx * p->vx + p->vz * p->vz), d;
    aim_of(p, v->aim);
    v->focus = w->focus;
    v->shot = w->shot;
    v->fov = 60;
    switch (w->shot) {
    default:
    case G64_PODWATCH_CHASE:
        v->eye[0] = p->x - fx * 95.0f, v->eye[1] = p->y + 34.0f, v->eye[2] = p->z - fz * 95.0f;
        v->look[0] = p->x + fx * (160.0f + sp * 2.0f), v->look[1] = p->y + 8.0f, v->look[2] = p->z + fz * (160.0f + sp * 2.0f);
        v->fov = 64;
        break;
    case G64_PODWATCH_LOW:
        v->eye[0] = p->x - fx * 70.0f + rx * 14.0f, v->eye[1] = p->y + 12.0f, v->eye[2] = p->z - fz * 70.0f + rz * 14.0f;
        v->look[0] = p->x + fx * 120.0f, v->look[1] = p->y + 10.0f, v->look[2] = p->z + fz * 120.0f;
        v->fov = 72;
        break;
    case G64_PODWATCH_ONBOARD:
        v->eye[0] = p->x - fx * 18.0f, v->eye[1] = p->y + 26.0f, v->eye[2] = p->z - fz * 18.0f;
        v->look[0] = p->x + fx * 200.0f, v->look[1] = p->y + 8.0f, v->look[2] = p->z + fz * 200.0f;
        v->aim[0] = p->x + fx * ENGINES_AHEAD, v->aim[1] = p->y + 4.0f, v->aim[2] = p->z + fz * ENGINES_AHEAD;
        v->fov = 78;
        break;
    case G64_PODWATCH_FRONT:
        v->eye[0] = p->x + fx * 210.0f + rx * 20.0f, v->eye[1] = p->y + 30.0f, v->eye[2] = p->z + fz * 210.0f + rz * 20.0f;
        v->look[0] = p->x, v->look[1] = p->y + 10.0f, v->look[2] = p->z;
        v->fov = 56;
        break;
    case G64_PODWATCH_SIDE:
        v->eye[0] = p->x + rx * w->reach + fx * 60.0f, v->eye[1] = p->y + 36.0f, v->eye[2] = p->z + rz * w->reach + fz * 60.0f;
        v->look[0] = p->x + fx * 35.0f, v->look[1] = p->y + 6.0f, v->look[2] = p->z + fz * 35.0f;
        v->fov = 58;
        break;
    case G64_PODWATCH_HIGH:
        v->eye[0] = p->x - fx * 300.0f, v->eye[1] = p->y + 210.0f, v->eye[2] = p->z - fz * 300.0f;
        v->look[0] = p->x + fx * 140.0f, v->look[1] = p->y, v->look[2] = p->z + fz * 140.0f;
        break;
    case G64_PODWATCH_ARCH:
    case G64_PODWATCH_BANK:
        memcpy(v->eye, w->cam, sizeof v->eye);
        memcpy(v->look, v->aim, sizeof v->look);
        /* The lens closes on a pod far away. */
        d = sqrtf((p->x - w->cam[0]) * (p->x - w->cam[0]) + (p->y - w->cam[1]) * (p->y - w->cam[1]) +
                  (p->z - w->cam[2]) * (p->z - w->cam[2]));
        {
            /* Twice the angle whose tangent is 150 over the distance, from a short series: the same on every
               machine. Nearer than 150 units the lens is as open as it gets. */
            float t = d > 150.0f ? 150.0f / d : 1.0f, t2 = t * t;
            float half = t * (0.9998660f + t2 * (-0.3302995f + t2 * (0.1801410f + t2 * (-0.0851330f + t2 * 0.0208351f))));
            v->fov = (int)(2.0f * half * 57.29578f);
        }
        v->fov = v->fov < 24 ? 24 : v->fov > 62 ? 62 : v->fov;
        break;
    case G64_PODWATCH_SAFE:
        if (w->reach > 0.5f) {
            v->eye[0] = p->x - fx * 8.0f, v->eye[1] = p->y + 70.0f, v->eye[2] = p->z - fz * 8.0f;
            v->look[0] = p->x + fx * 140.0f, v->look[1] = p->y, v->look[2] = p->z + fz * 140.0f;
            v->fov = 70;
        } else {
            v->eye[0] = p->x - fx * 60.0f, v->eye[1] = p->y + 50.0f, v->eye[2] = p->z - fz * 60.0f;
            v->look[0] = p->x + fx * 120.0f, v->look[1] = p->y + 6.0f, v->look[2] = p->z + fz * 120.0f;
        }
        break;
    }
}

/* A fixed camera's place ahead of the pod: under an arch, or beside the road. 1 when one with a good place and a
   clear view of the pod was found. */
static int place_fixed(g64_podwatch *w, const g64_podwatch_race *r, const g64_podwatch_world *world, int shot) {
    const g64_podwatch_pod *p = &r->pod[w->focus];
    int n = r->points, j, tries = 0;
    float aim[3];
    if (n < 4 || world->point == NULL)
        return 0;
    aim_of(p, aim);
    for (j = p->seg + 3; j < p->seg + 3 + 90 && tries < 6; j++) {
        int k = r->loop ? j % n : j, a, b, side;
        float pt[4], pa[4], pb[4], dx, dz, len, d;
        if (k < 0 || k >= n)
            break;
        if (shot == G64_PODWATCH_ARCH ? k % 10 != 0 : (k % 10 < 3 || k % 10 > 7 || (j & 1)))
            continue;
        a = k > 0 ? k - 1 : r->loop ? n - 1 : 0;
        b = k + 1 < n ? k + 1 : r->loop ? 0 : n - 1;
        if (!world->point(world->ctx, k, pt) || !world->point(world->ctx, a, pa) || !world->point(world->ctx, b, pb))
            break;
        d = flat(p->x, p->z, pt[0], pt[2]);
        if (d < FIXED_NEAR)
            continue;
        if (d > FIXED_FAR)
            break;
        dx = pb[0] - pa[0], dz = pb[2] - pa[2];
        len = sqrtf(dx * dx + dz * dz);
        if (len < 0.01f)
            continue;
        dx /= len, dz /= len;
        for (side = 0; side < 2; side++) {
            float s = (float)(side ? -w->side : w->side), eye[3];
            float out = shot == G64_PODWATCH_ARCH ? pt[3] * 0.5f : pt[3] + 98.0f;
            eye[0] = pt[0] - dz * s * out;
            eye[1] = pt[1] + (shot == G64_PODWATCH_ARCH ? 112.0f : 95.0f);
            eye[2] = pt[2] + dx * s * out;
            tries++;
            if (world->sight(world->ctx, eye, aim) == 0) {
                memcpy(w->cam, eye, sizeof w->cam);
                w->way[0] = dx, w->way[1] = dz;
                return 1;
            }
        }
    }
    return 0;
}

/* Sets a shot up and gives what sight says of its view now; -1 when the shot has no place. */
static int try_shot(g64_podwatch *w, const g64_podwatch_race *r, const g64_podwatch_world *world, int shot) {
    g64_podwatch_view v;
    w->shot = shot;
    w->reach = 0.0f;
    if (shot == G64_PODWATCH_ARCH || shot == G64_PODWATCH_BANK)
        return place_fixed(w, r, world, shot) ? 0 : -1;
    if (shot == G64_PODWATCH_SIDE || shot == G64_PODWATCH_SAFE) {
        /* A side shot: far or near, on either side. The stand-in: behind the pod, or right over it. */
        static const float reach[2][2] = {{150.0f, 95.0f}, {0.0f, 1.0f}};
        int k, bad = 0, first = w->side;
        for (k = 0; k < (shot == G64_PODWATCH_SIDE ? 4 : 2); k++) {
            w->side = k < 2 ? first : -first;
            w->reach = reach[shot == G64_PODWATCH_SAFE][shot == G64_PODWATCH_SIDE ? k & 1 : k];
            pose(w, r, &v);
            bad = world->sight(world->ctx, v.eye, v.aim);
            if (bad == 0 || (shot == G64_PODWATCH_SAFE && !(bad & (G64_PODWATCH_UNDER_ROAD | G64_PODWATCH_IN_WALL))))
                break;
        }
        return bad;
    }
    pose(w, r, &v);
    return world->sight(world->ctx, v.eye, v.aim);
}

/* A new shot of the focus: a shot with a good place and a clear view, drawn by weight. Without one, a shot with a
   good place; then the chase camera; then the stand-in over the pod. */
static void cut(g64_podwatch *w, const g64_podwatch_race *r, const g64_podwatch_world *world, int wreck) {
    /* The weights during the race, in the countdown and of a wreck. */
    static const int weights[3][G64_PODWATCH_SAFE] = {
        {3, 2, 2, 2, 2, 2, 3, 2}, {0, 0, 0, 4, 2, 3, 0, 0}, {0, 0, 0, 0, 3, 3, 0, 0}};
    int left[G64_PODWATCH_SAFE], k, total, was = w->have ? w->shot : -1, second = -1, set = wreck ? 2 : r->phase == 2;
    w->side = (rnd(w) & 1) ? 1 : -1;
    w->since = 0;
    w->badFor = 0;
    w->length = wreck ? WRECK_SHOT : SHOT_MIN + (int)(rnd(w) % SHOT_SPAN);
    w->have = 1;
    w->cuts++;
    if (w->holdShot >= 0 && w->holdShot < G64_PODWATCH_SAFE) {
        int bad = try_shot(w, r, world, w->holdShot);
        if (bad >= 0 && !(bad & G64_PODWATCH_NEVER))
            goto done;
    }
    for (k = 0; k < G64_PODWATCH_SAFE; k++)
        left[k] = k == was ? 0 : weights[set][k];
    for (;;) {
        int at, bad;
        total = 0;
        for (k = 0; k < G64_PODWATCH_SAFE; k++)
            total += left[k];
        if (total <= 0)
            break;
        at = (int)(rnd(w) % (uint32_t)total);
        for (k = 0; k < G64_PODWATCH_SAFE; k++) {
            if (at < left[k])
                break;
            at -= left[k];
        }
        left[k] = 0;
        bad = try_shot(w, r, world, k);
        if (bad == 0)
            goto done;
        if (bad > 0 && !(bad & G64_PODWATCH_NEVER) && second < 0)
            second = k;
    }
    if (second >= 0 && second != G64_PODWATCH_SIDE && !(try_shot(w, r, world, second) & G64_PODWATCH_NEVER))
        goto done;
    k = try_shot(w, r, world, G64_PODWATCH_CHASE);
    if (!(k & G64_PODWATCH_NEVER))
        goto done;
    try_shot(w, r, world, G64_PODWATCH_SAFE);
done:
    w->kinds |= 1 << w->shot;
}

int g64_podwatch_frame(g64_podwatch *w, const g64_podwatch_race *r, const g64_podwatch_world *world, unsigned pressed,
                       g64_podwatch_view *out) {
    int k, any = 0, fresh, need = 0, refocus = 0, wreck = -1, fixed;
    for (k = 0; k < r->count && k < G64_PODWATCH_PODS; k++)
        any |= shown(r, k);
    if (!any || world == NULL || world->sight == NULL)
        return 0;
    /* Another race, or a frame far from the last: start again. */
    if (w->have && (r->frame < w->frame - 60 || r->frame > w->frame + 60))
        w->have = 0;
    fresh = !w->have || r->frame != w->frame;
    w->frame = r->frame;
    if (fresh) {
        w->since++;
    }
    /* A pod that blew up and was not shown since: the best placed one. */
    for (k = 0; k < r->count && k < G64_PODWATCH_PODS; k++) {
        if (!r->pod[k].kind || !(r->pod[k].state & 1))
            w->state[k] = 0;
        else if (!w->state[k] && w->have && (wreck < 0 || r->pod[k].place < r->pod[wreck].place))
            wreck = k;
    }
    if (pressed & G64_PODWATCH_AUTO) {
        w->holdFocus = 0;
        w->holdShot = -1;
        need = refocus = 1;
    }
    if (pressed & G64_PODWATCH_NEXT_POD) {
        w->holdFocus = 1;
        w->focus = next_pod(r, w->focus);
        need = 1;
    }
    if (pressed & G64_PODWATCH_NEXT_SHOT) {
        w->holdShot = ((w->have ? w->shot : -1) + 1) % G64_PODWATCH_SAFE;
        need = 1;
    }
    if (!w->have || !shown(r, w->focus))
        need = refocus = 1;
    else if (w->since >= w->length)
        need = 1, refocus = !w->holdFocus;
    fixed = w->have && (w->shot == G64_PODWATCH_ARCH || w->shot == G64_PODWATCH_BANK);
    if (fixed && !need) {
        const g64_podwatch_pod *p = &r->pod[w->focus];
        float dx = p->x - w->cam[0], dz = p->z - w->cam[2];
        if (dx * w->way[0] + dz * w->way[1] > FIXED_PAST || dx * dx + dz * dz > FIXED_LOST * FIXED_LOST)
            need = 1, refocus = !w->holdFocus;
    }
    if (wreck >= 0 && !w->holdFocus && w->since >= EVENT_AFTER && !need) {
        w->focus = wreck;
        w->state[wreck] = 1;
        need = 1;
    } else {
        wreck = -1;
    }
    if (need && refocus) {
        int f = w->holdFocus && shown(r, w->focus) ? w->focus : w->holdFocus ? next_pod(r, w->focus) : pick_focus(w, r);
        if (f != w->focus) {
            w->recent[2] = w->recent[1], w->recent[1] = w->recent[0], w->recent[0] = w->focus;
            w->focus = f;
        }
    }
    {
        /* The facing the cameras use turns a little slower than the pod. A new pod starts with its own. */
        const g64_podwatch_pod *p = &r->pod[w->focus];
        float fx = p->fx, fz = p->fz, len = sqrtf(fx * fx + fz * fz);
        if (len < 0.01f)
            fx = 0.0f, fz = 1.0f;
        else
            fx /= len, fz /= len;
        if (need && (refocus || !w->have || (pressed & G64_PODWATCH_NEXT_POD) || wreck >= 0)) {
            w->face[0] = fx, w->face[1] = fz;
        } else if (fresh) {
            float ax = w->face[0] * 0.6f + fx * 0.4f, az = w->face[1] * 0.6f + fz * 0.4f;
            len = sqrtf(ax * ax + az * az);
            if (len < 0.01f)
                ax = fx, az = fz;
            else
                ax /= len, az /= len;
            w->face[0] = ax, w->face[1] = az;
        }
    }
    if (need)
        cut(w, r, world, wreck >= 0);
    pose(w, r, out);
    out->bad = world->sight(world->ctx, out->eye, out->aim);
    fixed = w->shot == G64_PODWATCH_ARCH || w->shot == G64_PODWATCH_BANK;
    if (out->bad && w->shot != G64_PODWATCH_SAFE) {
        /* A bad place is left at once. Something between the camera and the pod may last a few frames. */
        if (fresh)
            w->badFor++;
        if ((out->bad & G64_PODWATCH_NEVER) || w->badFor > (fixed ? BLOCKED_FIXED : BLOCKED_MOVING)) {
            cut(w, r, world, 0);
            pose(w, r, out);
            out->bad = world->sight(world->ctx, out->eye, out->aim);
        }
    } else if (fresh) {
        w->badFor = 0;
    }
    return 1;
}
