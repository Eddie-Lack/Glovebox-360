/* The VR mode's controllers (vrinput.h). */
#include "vrinput.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void g64_vr_pad_reset(g64_vr_pad *p) {
    memset(p, 0, sizeof *p);
    p->turnMode = G64_VR_TURN_SNAP;
}

/* A trigger or a grip with its hysteresis. */
static int press(int held, float v) {
    return held ? v >= G64_VR_RELEASE : v >= G64_VR_PRESS;
}

/* A stick's axis past the dead zone, from 0 to 1 either way. */
static float axis(float v) {
    float a = fabsf(v);
    if (a <= G64_VR_DEAD)
        return 0.0f;
    a = (a - G64_VR_DEAD) / (1.0f - G64_VR_DEAD);
    if (a > 1.0f)
        a = 1.0f;
    return v < 0.0f ? -a : a;
}

static int8_t n64_axis(float v) {
    long r = lroundf(v * 80.0f);
    return (int8_t)(r < -80 ? -80 : r > 80 ? 80 : r);
}

void g64_vr_pad_map(g64_vr_pad *p, const g64_vr_controls *in, float dt, g64_vr_pad_out *out) {
    g64_vr_controls c;
    float ax, ay;
    int side = 0;

    memset(out, 0, sizeof *out);
    if (in == NULL || !in->active) {
        /* No input: everything lets go. A held menu button neither recenters nor sends Start. */
        int mode = p->turnMode;
        g64_vr_pad_reset(p);
        p->turnMode = mode;
        return;
    }
    c = *in;

    /* Triggers and grips. */
    p->z = press(p->z, c.rt);
    p->l = press(p->l, c.lt);
    p->r = press(p->r, c.rg);
    p->dpad = press(p->dpad, c.lg);
    if (p->z)
        out->buttons |= G64_VR_N64_Z;
    if (p->l)
        out->buttons |= G64_VR_N64_L;
    if (p->r)
        out->buttons |= G64_VR_N64_R;
    if (c.a)
        out->buttons |= G64_VR_N64_A;
    if (c.b)
        out->buttons |= G64_VR_N64_B;
    if (c.x)
        out->buttons |= G64_VR_N64_CLEFT;
    if (c.y)
        out->buttons |= G64_VR_N64_CRIGHT;

    /* The left stick: the stick, or with the left grip the d-pad. */
    if (p->dpad) {
        if (c.ly >= G64_VR_DPAD)
            out->buttons |= G64_VR_N64_DUP;
        else if (c.ly <= -G64_VR_DPAD)
            out->buttons |= G64_VR_N64_DDOWN;
        if (c.lx <= -G64_VR_DPAD)
            out->buttons |= G64_VR_N64_DLEFT;
        else if (c.lx >= G64_VR_DPAD)
            out->buttons |= G64_VR_N64_DRIGHT;
    } else {
        float x = axis(c.lx), y = axis(c.ly), m = sqrtf(x * x + y * y);
        /* A round stick: its corners reach 1, not 1.41. */
        if (m > 1.0f) {
            x /= m;
            y /= m;
        }
        out->x = n64_axis(x);
        out->y = n64_axis(y);
    }

    /* The right stick: its larger axis only. Up and down press C-up and C-down; sideways turns. */
    ax = fabsf(c.rx);
    ay = fabsf(c.ry);
    p->cUp = p->cUp ? c.ry >= G64_VR_STICK_RELEASE : (c.ry >= G64_VR_STICK_PRESS && ay > ax);
    p->cDown = p->cDown ? c.ry <= -G64_VR_STICK_RELEASE : (c.ry <= -G64_VR_STICK_PRESS && ay > ax);
    if (p->cUp)
        out->buttons |= G64_VR_N64_CUP;
    if (p->cDown)
        out->buttons |= G64_VR_N64_CDOWN;
    if (!p->cUp && !p->cDown && ax > ay)
        side = c.rx > 0.0f ? 1 : -1;
    if (p->turnMode == G64_VR_TURN_SMOOTH) {
        p->snapSide = 0;
        if (side)
            out->turn = -axis(c.rx) * G64_VR_SMOOTH_RATE * dt;
    } else {
        if (p->snapSide && ax < G64_VR_STICK_RELEASE)
            p->snapSide = 0;
        if (!p->snapSide && side && ax >= G64_VR_STICK_PRESS) {
            /* Right turns right: the heading's yaw falls. */
            out->turn = side > 0 ? -G64_VR_SNAP : G64_VR_SNAP;
            p->snapSide = side;
        }
    }

    /* The menu button: Start when a short press comes up; held, a recenter. */
    if (c.menu) {
        if (!p->menu) {
            p->menu = 1;
            p->menuTime = 0.0f;
            p->recentered = 0;
        } else {
            p->menuTime += dt;
        }
        if (!p->recentered && p->menuTime >= G64_VR_RECENTER_HOLD) {
            p->recentered = 1;
            out->recenter = 1;
        }
    } else if (p->menu) {
        p->menu = 0;
        if (!p->recentered)
            out->buttons |= G64_VR_N64_START;
        p->recentered = 0;
    }
}

void g64_vr_pad_merge(const g64_vr_pad_out *vr, uint16_t *buttons, int8_t *x, int8_t *y) {
    *buttons = (uint16_t)(*buttons | vr->buttons);
    if (vr->x != 0 || vr->y != 0) {
        *x = vr->x;
        *y = vr->y;
    }
}

static float maxf(float a, float b) {
    return a > b ? a : b;
}

void g64_vr_controls_fold(g64_vr_controls *a, const g64_vr_controls *b) {
    if (!b->active)
        return;
    if (!a->active) {
        *a = *b;
        return;
    }
    a->lx = b->lx;
    a->ly = b->ly;
    a->rx = b->rx;
    a->ry = b->ry;
    a->lt = maxf(a->lt, b->lt);
    a->rt = maxf(a->rt, b->rt);
    a->lg = maxf(a->lg, b->lg);
    a->rg = maxf(a->rg, b->rg);
    a->a |= b->a;
    a->b |= b->b;
    a->x |= b->x;
    a->y |= b->y;
    a->menu |= b->menu;
}

static float clamp1(float v) {
    return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
}

int g64_vr_test_controls(const char *text, uint32_t frame, g64_vr_controls *c) {
    const char *v = text;
    int any = 0;

    memset(c, 0, sizeof *c);
    c->active = 1;
    while (v && *v) {
        unsigned from, to;
        char letters[16];
        float f[8];
        if (sscanf(v, "%u-%u:%15[ABXYM-]:%f:%f:%f:%f:%f:%f:%f:%f", &from, &to, letters, &f[0], &f[1], &f[2], &f[3],
                   &f[4], &f[5], &f[6], &f[7]) == 11) {
            any = 1;
            if (frame >= from && frame <= to) {
                c->a = strchr(letters, 'A') != NULL;
                c->b = strchr(letters, 'B') != NULL;
                c->x = strchr(letters, 'X') != NULL;
                c->y = strchr(letters, 'Y') != NULL;
                c->menu = strchr(letters, 'M') != NULL;
                c->lx = clamp1(f[0]);
                c->ly = clamp1(f[1]);
                c->rx = clamp1(f[2]);
                c->ry = clamp1(f[3]);
                c->lt = clamp1(f[4]);
                c->rt = clamp1(f[5]);
                c->lg = clamp1(f[6]);
                c->rg = clamp1(f[7]);
            }
        }
        v = strchr(v, ';');
        v = v ? v + 1 : NULL;
    }
    return any;
}
