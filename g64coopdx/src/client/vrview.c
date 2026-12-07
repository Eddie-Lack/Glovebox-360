/* The VR view's math (vrview.h). */
#include "vrview.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

static float unitsPerMeter = G64_VR_UNITS_PER_METER;

void g64_vr_set_units_per_meter(float units) {
    unitsPerMeter = units < 1.0f ? 1.0f : units > 1000.0f ? 1000.0f : units;
}

float g64_vr_units_per_meter(void) {
    return unitsPerMeter;
}

float g64_vr_scale_units(int scale) {
    /* The eye stands 23 units over the floor: 0.6 m, 1.64 m and 2.3 m. */
    switch (scale) {
    case G64_VR_SCALE_SMALL:
        return 23.0f / 0.6f;
    case G64_VR_SCALE_TALL:
        return 10.0f;
    default:
        return G64_VR_UNITS_PER_METER;
    }
}

g64_vr_quat g64_vr_quat_identity(void) {
    g64_vr_quat q = {0.0f, 0.0f, 0.0f, 1.0f};
    return q;
}

g64_vr_quat g64_vr_quat_mul(g64_vr_quat a, g64_vr_quat b) {
    g64_vr_quat r;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return r;
}

g64_vr_quat g64_vr_quat_conj(g64_vr_quat q) {
    q.x = -q.x;
    q.y = -q.y;
    q.z = -q.z;
    return q;
}

g64_vr_quat g64_vr_quat_normalize(g64_vr_quat q) {
    float n = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (n < 1e-6f)
        return g64_vr_quat_identity();
    q.x /= n;
    q.y /= n;
    q.z /= n;
    q.w /= n;
    return q;
}

g64_vr_quat g64_vr_quat_axis(float x, float y, float z, float angle) {
    g64_vr_quat q;
    float s = sinf(angle * 0.5f);
    q.x = x * s;
    q.y = y * s;
    q.z = z * s;
    q.w = cosf(angle * 0.5f);
    return q;
}

g64_vr_quat g64_vr_quat_yaw_pitch(float yaw, float pitch) {
    return g64_vr_quat_mul(g64_vr_quat_axis(0.0f, 1.0f, 0.0f, yaw), g64_vr_quat_axis(1.0f, 0.0f, 0.0f, pitch));
}

g64_vr_quat g64_vr_quat_slerp(g64_vr_quat a, g64_vr_quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, ka, kb;
    g64_vr_quat r;
    if (d < 0.0f) {
        d = -d;
        b.x = -b.x;
        b.y = -b.y;
        b.z = -b.z;
        b.w = -b.w;
    }
    if (d > 0.9995f) {
        /* Nearly the same: a straight blend is as good. */
        ka = 1.0f - t;
        kb = t;
    } else {
        float angle = acosf(d), s = sinf(angle);
        ka = sinf((1.0f - t) * angle) / s;
        kb = sinf(t * angle) / s;
    }
    r.x = a.x * ka + b.x * kb;
    r.y = a.y * ka + b.y * kb;
    r.z = a.z * ka + b.z * kb;
    r.w = a.w * ka + b.w * kb;
    return g64_vr_quat_normalize(r);
}

void g64_vr_quat_rotate(g64_vr_quat q, const float v[3], float out[3]) {
    /* t = 2 (q.xyz x v); v' = v + w t + q.xyz x t */
    float tx = 2.0f * (q.y * v[2] - q.z * v[1]);
    float ty = 2.0f * (q.z * v[0] - q.x * v[2]);
    float tz = 2.0f * (q.x * v[1] - q.y * v[0]);
    out[0] = v[0] + q.w * tx + (q.y * tz - q.z * ty);
    out[1] = v[1] + q.w * ty + (q.z * tx - q.x * tz);
    out[2] = v[2] + q.w * tz + (q.x * ty - q.y * tx);
}

void g64_vr_yaw_pitch(g64_vr_quat q, float *yaw, float *pitch) {
    static const float ahead[3] = {0.0f, 0.0f, -1.0f};
    float f[3];
    g64_vr_quat_rotate(g64_vr_quat_normalize(q), ahead, f);
    *yaw = atan2f(-f[0], -f[2]);
    *pitch = asinf(f[1] < -1.0f ? -1.0f : f[1] > 1.0f ? 1.0f : f[1]);
}

void g64_vr_mat_mul(float r[16], const float a[16], const float b[16]) {
    int i, j, k;
    for (j = 0; j < 4; j++) {
        for (i = 0; i < 4; i++) {
            float s = 0.0f;
            for (k = 0; k < 4; k++)
                s += a[k * 4 + i] * b[j * 4 + k];
            r[j * 4 + i] = s;
        }
    }
}

/* The rotation of q as a matrix, OpenGL's order. */
static void quat_matrix(g64_vr_quat q, float m[16]) {
    static const float axes[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    int c, r;
    memset(m, 0, 16 * sizeof(float));
    for (c = 0; c < 3; c++) {
        float v[3];
        g64_vr_quat_rotate(q, axes[c], v);
        for (r = 0; r < 3; r++)
            m[c * 4 + r] = v[r];
    }
    m[15] = 1.0f;
}

void g64_vr_pose_matrix(const g64_vr_pose *p, float scale, float m[16]) {
    float rot[16], t[3];
    int r, c;
    quat_matrix(g64_vr_quat_normalize(p->orientation), rot);
    memset(m, 0, 16 * sizeof(float));
    /* The transpose of the rotation, and the place turned back. */
    for (c = 0; c < 3; c++)
        for (r = 0; r < 3; r++)
            m[c * 4 + r] = rot[r * 4 + c];
    for (r = 0; r < 3; r++)
        t[r] = p->position[r] * scale;
    for (r = 0; r < 3; r++)
        m[12 + r] = -(m[r] * t[0] + m[4 + r] * t[1] + m[8 + r] * t[2]);
    m[15] = 1.0f;
}

int g64_vr_mat_inverse(float r[16], const float m[16]) {
    float a[4][8];
    int i, j, k;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            a[i][j] = m[j * 4 + i];
            a[i][4 + j] = i == j ? 1.0f : 0.0f;
        }
    }
    /* Gauss-Jordan with the largest pivot in each column. */
    for (i = 0; i < 4; i++) {
        int best = i;
        float piv;
        for (k = i + 1; k < 4; k++)
            if (fabsf(a[k][i]) > fabsf(a[best][i]))
                best = k;
        if (fabsf(a[best][i]) < 1e-12f)
            return 0;
        if (best != i) {
            for (j = 0; j < 8; j++) {
                float t = a[i][j];
                a[i][j] = a[best][j];
                a[best][j] = t;
            }
        }
        piv = a[i][i];
        for (j = 0; j < 8; j++)
            a[i][j] /= piv;
        for (k = 0; k < 4; k++) {
            float f = a[k][i];
            if (k == i || f == 0.0f)
                continue;
            for (j = 0; j < 8; j++)
                a[k][j] -= f * a[i][j];
        }
    }
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            r[j * 4 + i] = a[i][4 + j];
    return 1;
}

void g64_vr_projection(const g64_vr_fov *fov, float near, float far, float m[16]) {
    float l = tanf(fov->left), r = tanf(fov->right), u = tanf(fov->up), d = tanf(fov->down);
    memset(m, 0, 16 * sizeof(float));
    m[0] = 2.0f / (r - l);
    m[5] = 2.0f / (u - d);
    m[8] = (r + l) / (r - l);
    m[9] = (u + d) / (u - d);
    m[10] = -(far + near) / (far - near);
    m[11] = -1.0f;
    m[14] = -2.0f * far * near / (far - near);
}

void g64_vr_game_projection(float fovDegrees, float near, float far, float m[16]) {
    float t = tanf(fovDegrees * PI_F / 360.0f);
    g64_vr_fov fov;
    fov.up = atanf(t);
    fov.down = -fov.up;
    fov.right = atanf(t * 4.0f / 3.0f);
    fov.left = -fov.right;
    g64_vr_projection(&fov, near, far, m);
}

int g64_vr_cover_fov(const g64_vr_eye eyes[2]) {
    float h = 0.0f, v = 0.0f, need;
    int i, deg;
    for (i = 0; i < 2; i++) {
        const g64_vr_fov *f = &eyes[i].fov;
        float a[4];
        int k;
        a[0] = -f->left, a[1] = f->right, a[2] = f->up, a[3] = -f->down;
        for (k = 0; k < 4; k++) {
            float t = tanf(fminf(a[k] + G64_VR_MARGIN, 1.5f));
            if (k < 2 && t > h)
                h = t;
            if (k >= 2 && t > v)
                v = t;
        }
    }
    need = v > h * 0.75f ? v : h * 0.75f;
    deg = (int)ceilf(2.0f * atanf(need) * 180.0f / PI_F);
    return deg < 30 ? 30 : deg > 170 ? 170 : deg;
}

void g64_vr_eye_view(g64_vr_quat build, const g64_vr_pose *head, const g64_vr_eye *eye, float out[16]) {
    g64_vr_pose world;
    float off[3], view[16], rot[16];
    int k;
    /* The eye in the frame the head moves in: the head's pose, then the eye's pose in the head. */
    world.orientation = g64_vr_quat_mul(g64_vr_quat_normalize(head->orientation), eye->pose.orientation);
    g64_vr_quat_rotate(g64_vr_quat_normalize(head->orientation), eye->pose.position, off);
    for (k = 0; k < 3; k++)
        world.position[k] = head->position[k] + off[k];
    g64_vr_pose_matrix(&world, unitsPerMeter, view);
    /* The game's camera is that frame turned by the build orientation. */
    quat_matrix(g64_vr_quat_normalize(build), rot);
    g64_vr_mat_mul(out, view, rot);
}

void g64_vr_eye_draw_make(g64_vr_quat build, const g64_vr_pose *head, const g64_vr_eye *eye, float gameFov,
                          g64_vr_eye_draw *out) {
    const float a = G64_VR_PANEL_TAN_X, b = G64_VR_PANEL_TAN_Y, d = G64_VR_PANEL_DIST * unitsPerMeter;
    float e[16], h[16], k[16], p[16], ip[16], ed[16];
    int r;

    g64_vr_eye_view(build, head, eye, out->view);
    out->tanLeft = tanf(eye->fov.left);
    out->tanRight = tanf(eye->fov.right);
    out->tanUp = tanf(eye->fov.up);
    out->tanDown = tanf(eye->fov.down);

    /* The panel stands in the head's space: K takes the head's space to the eye's clip space. */
    g64_vr_projection(&eye->fov, 1.0f, 10000.0f, e);
    g64_vr_pose_matrix(&eye->pose, unitsPerMeter, h);
    g64_vr_mat_mul(k, e, h);
    /* A point of the game's clip space (x, y, z, w) stands at (a d x, b d y, -d w, w) on the panel. Its depth keeps
       z / w: the eye's w is d w there, and z becomes d z. */
    memset(out->panel, 0, sizeof out->panel);
    for (r = 0; r < 4; r++) {
        if (r == 2)
            continue;
        out->panel[0 * 4 + r] = k[0 * 4 + r] * a * d;
        out->panel[1 * 4 + r] = k[1 * 4 + r] * b * d;
        out->panel[3 * 4 + r] = -k[2 * 4 + r] * d + k[3 * 4 + r];
    }
    out->panel[2 * 4 + 2] = d;

    /* The sky: a point of the game's screen at its own field of view, unprojected far away, then seen by the eye. */
    g64_vr_game_projection(gameFov, 1.0f, 10000.0f, p);
    if (!g64_vr_mat_inverse(ip, p))
        memset(ip, 0, sizeof ip);
    g64_vr_mat_mul(ed, e, out->view);
    g64_vr_mat_mul(out->sky, ed, ip);

    /* The sky's cylinder: a direction in the camera's level frame is turned by the build's pitch into the camera's
       frame, then seen by the eye. */
    {
        float yaw, pitch, pm[16];
        g64_vr_yaw_pitch(g64_vr_quat_normalize(build), &yaw, &pitch);
        out->skyPitch = pitch;
        quat_matrix(g64_vr_quat_axis(1.0f, 0.0f, 0.0f, -pitch), pm);
        g64_vr_mat_mul(out->skyYaw, ed, pm);
    }
}

void g64_vr_sky_direction(float x, float y, float pixelsPerRadian, float gameFov, float pitch, float dir[3]) {
    float yaw = (x - 160.0f) / (pixelsPerRadian > 1e-3f ? pixelsPerRadian : 1e-3f);
    float up = atanf((1.0f - y / 120.0f) * tanf(gameFov * PI_F / 360.0f)) + pitch;
    if (up > 1.55f)
        up = 1.55f;
    if (up < -1.55f)
        up = -1.55f;
    dir[0] = sinf(yaw) * cosf(up);
    dir[1] = sinf(up);
    dir[2] = -cosf(yaw) * cosf(up);
}

void g64_vr_center_make(const g64_vr_pose *raw, g64_vr_pose *center) {
    float yaw, pitch;

    g64_vr_yaw_pitch(raw->orientation, &yaw, &pitch);
    center->orientation = g64_vr_quat_yaw_pitch(yaw, 0.0f);
    memcpy(center->position, raw->position, sizeof center->position);
}

void g64_vr_center_apply(const g64_vr_pose *center, const g64_vr_pose *raw, g64_vr_pose *out) {
    g64_vr_quat inv = g64_vr_quat_conj(center->orientation);
    float rel[3];

    rel[0] = raw->position[0] - center->position[0];
    rel[1] = raw->position[1] - center->position[1];
    rel[2] = raw->position[2] - center->position[2];
    out->orientation = g64_vr_quat_normalize(g64_vr_quat_mul(inv, raw->orientation));
    g64_vr_quat_rotate(inv, rel, out->position);
}

void g64_vr_test_eyes(g64_vr_eye eyes[2]) {
    int i;
    memset(eyes, 0, 2 * sizeof eyes[0]);
    for (i = 0; i < 2; i++) {
        eyes[i].pose.orientation = g64_vr_quat_identity();
        eyes[i].pose.position[0] = i == 0 ? -0.032f : 0.032f;
        eyes[i].fov.left = eyes[i].fov.down = -50.0f * PI_F / 180.0f;
        eyes[i].fov.right = eyes[i].fov.up = 50.0f * PI_F / 180.0f;
    }
}

void g64_vr_test_head(double frames, g64_vr_pose *head) {
    float yaw = 0.5f * (float)sin(2.0 * 3.14159265358979 * frames / 200.0);
    float pitch = 0.2f * (float)sin(2.0 * 3.14159265358979 * frames / 300.0);
    memset(head, 0, sizeof *head);
    head->orientation = g64_vr_quat_yaw_pitch(yaw, pitch);
}
