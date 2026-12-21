/* g64coopdx: practice's collision view (g64prcoll.h; docs/console-faithful.md, milestone 13). A port of the practice
   ROM's collview.c. On the console it builds display lists from a cache, a little each frame. Here every face is
   worked out again on each call: the faces of the landscape as the game placed them (actor.faces), and those of each
   platform from its mesh and its place now (a platform's stored faces are only brought up to date when something is
   near, devview.c). It only reads the game's memory. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "platform.h"
#include "hand.h"
#include "ball.h"
#include "game.h"
#include "g64prcoll.h"
#include "g64moonaim.h"

void QuaternionToMatrix(Quat *q, f32 mf[4][4]);
void RotateVectorByQuaternion(Vec3 *out, Vec3 *v, Quat *q);

/* The rows of the game's terrain table. */
#define TERRAIN_COUNT 14
#define TERRAIN_WATER 5
#define FLOOR_Y 0.3f
#define CEILING_Y -0.3f
#define FACE_ALPHA 0x60
#define CONTACT_ALPHA 0xA0
#define SPHERE_ALPHA 0x90
#define MAX_ACTORS 1024
#define MAX_PLATFORMS 256
#define MAX_FACES G64_COLL_MESH_FACES

/* An RGB color as 0xRRGGBB with an alpha, in the renderer's order: red in the lowest byte. */
static unsigned int rgba(unsigned int rgb, unsigned int a) {
    return ((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | (a << 24);
}

static const unsigned int objectColors[] = {0xFF5050, 0x50E050, 0x5080FF, 0xE050E0, 0x40E0E0,
                                            0xFF9030, 0xA070FF, 0xFF70B0, 0x70B0FF, 0x309070};

/* The kinds of faces that terrain row t is, as hidden bits, and its color in "by terrain" (0: by the slope). */
static unsigned int terrain_bits(int t, unsigned int *color) {
    unsigned int bits = 0;
    *color = 0;
    if (t == TERRAIN_WATER) {
        *color = 0x30C0F0;
        bits |= G64_COLL_WATER;
    }
    if (t >= 0 && t < TERRAIN_COUNT) {
        f32 slip = terrain[t].slip, gravity = terrain[t].gravityScale;
        if (slip > 1.0f)
            bits |= G64_COLL_SLIPPERY;
        if (gravity < 1.0f)
            bits |= G64_COLL_LOW_GRAVITY;
        if (*color == 0)
            *color = slip > 1.0f ? 0xE0F0FF : gravity < 1.0f ? 0xFF9020 : slip < 1.0f ? 0xD040D0 : 0;
    }
    return bits;
}

const char *G64PracticeTerrainName(int t) {
    unsigned int color, bits = terrain_bits(t, &color);
    return bits & G64_COLL_WATER         ? "water"
           : bits & G64_COLL_SLIPPERY    ? "slippery"
           : bits & G64_COLL_LOW_GRAVITY ? "low grav"
           : color                       ? "sticky"
                                         : "normal";
}

/* The normal's y above which a floor of terrain row t is flat: the glove does not slide on it (CheckPlaneForSliding).
   No sliding on low gravity. */
static f32 flat_y(int t) {
    if (t >= 0 && t < TERRAIN_COUNT && terrain[t].gravityScale >= 1.0f && terrain[t].handSlideScale > 0.25f) {
        f32 y = 1.0f - 0.25f / terrain[t].handSlideScale;
        return y > FLOOR_Y ? y : FLOOR_Y;
    }
    return FLOOR_Y;
}

static int kind_of(f32 y, int t) {
    return y > flat_y(t) ? G64_COLL_FLAT : y > FLOOR_Y ? G64_COLL_STEEP : y >= CEILING_Y ? G64_COLL_WALL : G64_COLL_CEILING;
}

static int shown(const G64CollSet *s, int kind, int t, int platform) {
    unsigned int color, skip = s->hidden;
    return !(skip & (platform ? G64_COLL_PLATFORMS : G64_COLL_LANDSCAPE)) && !(skip & terrain_bits(t, &color)) &&
           !(skip & (kind <= G64_COLL_STEEP ? G64_COLL_FLOORS : kind == G64_COLL_WALL ? G64_COLL_WALLS : G64_COLL_CEILINGS));
}

static unsigned int face_color(const G64CollSet *s, int kind, int t, int actorIndex) {
    static const unsigned int slope[G64_COLL_KINDS] = {0x40E040, 0xC0E030, 0x4070FF, 0xFF4040};
    static const unsigned int kinds[G64_COLL_KINDS] = {0x40E040, 0x40E040, 0x4070FF, 0xFF4040};
    unsigned int special;
    if (s->colors == G64_COLL_BY_OBJECT)
        return objectColors[actorIndex % (int)(sizeof objectColors / sizeof objectColors[0])];
    if (s->colors == G64_COLL_BY_KIND)
        return kinds[kind];
    terrain_bits(t, &special);
    return special ? special : slope[kind];
}

static void vcopy(float *out, const Vec3 *v) {
    out[0] = v->x;
    out[1] = v->y;
    out[2] = v->z;
}

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void cross3(const float *a, const float *b, float *n) {
    n[0] = a[1] * b[2] - a[2] * b[1];
    n[1] = a[2] * b[0] - a[0] * b[2];
    n[2] = a[0] * b[1] - a[1] * b[0];
}

static int near_point(const float *c, const float *p, float rangeSq) {
    float dx = p[0] - c[0], dy = p[1] - c[1], dz = p[2] - c[2];
    return rangeSq <= 0.0f || dx * dx + dy * dy + dz * dz <= rangeSq;
}

static void add_line(G64CollOut *o, const float *a, const float *b, unsigned int color) {
    G64CollLine *l;
    if (o->lineCount >= o->maxLines)
        return;
    l = &o->lines[o->lineCount++];
    memcpy(l->a, a, sizeof l->a);
    memcpy(l->b, b, sizeof l->b);
    l->color = color;
}

static void add_tri(G64CollOut *o, float p[3][3], const float *n, unsigned int color, unsigned int back) {
    G64CollTri *t;
    if (o->triCount >= o->maxTris)
        return;
    t = &o->tris[o->triCount++];
    memcpy(t->p, p, sizeof t->p);
    memcpy(t->n, n, sizeof t->n);
    t->color = color;
    t->back = back;
}

/* One face of the view, in its colors. */
static void add_face(const G64CollSet *s, G64CollOut *o, float p[3][3], const float *n, unsigned int rgb) {
    unsigned int front = rgba(rgb, FACE_ALPHA);
    unsigned int back = s->back == G64_COLL_BACK_HIDE ? 0 : s->back == G64_COLL_BACK_SAME ? front : rgba(rgb, FACE_ALPHA / 4);
    o->faces++;
    if (s->wire != G64_COLL_WIRE_ALONE)
        add_tri(o, p, n, front, back);
    if (s->wire != G64_COLL_WIRE_OFF) {
        unsigned int line = rgba(rgb, 0xFF);
        add_line(o, p[0], p[1], line);
        add_line(o, p[1], p[2], line);
        add_line(o, p[2], p[0], line);
    }
}

/* The open edges of a mesh: those that only one face has. The edges are sorted by their two vertices. The game's
   code keeps no array of its own: every static of it is in the game's state. */
typedef G64CollEdge Edge;

static int edge_less(const Edge *x, const Edge *y) { return x->a != y->a ? x->a < y->a : x->b < y->b; }

static void sort_edges(Edge *edges, int n) {
    /* A heap sort: no recursion, no library call with a callback. */
    int start, end, root, child;
    Edge t;
    for (start = n / 2 - 1; start >= 0; start--) {
        for (root = start; (child = 2 * root + 1) < n; root = child) {
            if (child + 1 < n && edge_less(&edges[child], &edges[child + 1]))
                child++;
            if (!edge_less(&edges[root], &edges[child]))
                break;
            t = edges[root];
            edges[root] = edges[child];
            edges[child] = t;
        }
    }
    for (end = n - 1; end > 0; end--) {
        t = edges[0];
        edges[0] = edges[end];
        edges[end] = t;
        for (root = 0; (child = 2 * root + 1) < end; root = child) {
            if (child + 1 < end && edge_less(&edges[child], &edges[child + 1]))
                child++;
            if (!edge_less(&edges[root], &edges[child]))
                break;
            t = edges[root];
            edges[root] = edges[child];
            edges[child] = t;
        }
    }
}

/* corners: each face's corners in the world, face by face; drawn: the faces in the view. */
static void add_open_edges(G64CollOut *o, const Mesh *mesh, float (*corners)[3][3], const u8 *drawn) {
    Edge *edges = o->scratch->edges;
    int nf = mesh->numFaces, n = 0, i, j;
    const MeshFace *faces = mesh->faces;
    if (nf <= 0 || nf > MAX_FACES)
        return;
    for (i = 0; i < nf; i++)
        for (j = 0; j < 3; j++) {
            s16 a = faces[i][j], b = faces[i][(j + 1) % 3];
            edges[n].a = a < b ? a : b;
            edges[n].b = a < b ? b : a;
            edges[n].face = (s16)i;
            edges[n].side = (s16)j;
            n++;
        }
    sort_edges(edges, n);
    for (i = 0; i < n; i = j) {
        for (j = i + 1; j < n && edges[j].a == edges[i].a && edges[j].b == edges[i].b; j++)
            ;
        if (j - i == 1 && drawn[edges[i].face]) {
            int f = edges[i].face, k = edges[i].side;
            add_line(o, corners[f][k], corners[f][(k + 1) % 3], rgba(0xFF20A0, 0xFF));
        }
    }
}

#define faceCorners (o->scratch->corners)
#define faceNormals (o->scratch->normals)
#define faceDrawn (o->scratch->drawn)

/* One actor's faces: the landscape's as the game placed them, a platform's from its mesh. */
static int actor_faces(G64CollOut *o, Actor *a, int platform) {
    Mesh *mesh;
    int i, j, nf;
    if (a->inst == NULL || a->inst->obj == NULL || (mesh = a->inst->obj->mesh) == NULL || a->faces == NULL)
        return 0;
    nf = mesh->numFaces;
    if (nf <= 0 || nf > MAX_FACES)
        return 0;
    if (!platform) {
        for (i = 0; i < nf; i++) {
            CollFace *f = &a->faces[i];
            for (j = 0; j < 3; j++)
                vcopy(faceCorners[i][j], &f->edgeStart[j]);
            faceNormals[i][0] = f->plane.x;
            faceNormals[i][1] = f->plane.y;
            faceNormals[i][2] = f->plane.z;
        }
    } else {
        f32 m[4][4];
        QuaternionToMatrix(&a->rotQuat, m);
        for (i = 0; i < nf; i++) {
            float e1[3], e2[3], len;
            int k;
            for (j = 0; j < 3; j++) {
                Vec3 *v = &mesh->verts[mesh->faces[i][j]];
                f32 x = a->scale.x * v->x, y = a->scale.y * v->y, z = a->scale.z * v->z;
                faceCorners[i][j][0] = m[0][0] * x + m[1][0] * y + m[2][0] * z + a->pos.x;
                faceCorners[i][j][1] = m[0][1] * x + m[1][1] * y + m[2][1] * z + a->pos.y;
                faceCorners[i][j][2] = m[0][2] * x + m[1][2] * y + m[2][2] * z + a->pos.z;
            }
            for (k = 0; k < 3; k++) {
                e1[k] = faceCorners[i][1][k] - faceCorners[i][0][k];
                e2[k] = faceCorners[i][2][k] - faceCorners[i][0][k];
            }
            /* The stored face's normal has the same direction (InitPlanes). */
            cross3(e1, e2, faceNormals[i]);
            len = sqrtf(dot3(faceNormals[i], faceNormals[i]));
            for (k = 0; k < 3; k++)
                faceNormals[i][k] = len > 0.0f ? faceNormals[i][k] / len : 0.0f;
            if (len > 0.0f && a->faces[i].plane.x * faceNormals[i][0] + a->faces[i].plane.y * faceNormals[i][1] +
                                      a->faces[i].plane.z * faceNormals[i][2] < 0.0f)
                for (k = 0; k < 3; k++)
                    faceNormals[i][k] = -faceNormals[i][k];
        }
    }
    return nf;
}

/* The ray from the eye: the nearest face it meets (Moller and Trumbore's test). */
static int ray_face(const float *eye, const float *dir, float p[3][3], float *t) {
    float e1[3], e2[3], h[3], s[3], q[3], a, f, u, v;
    int k;
    for (k = 0; k < 3; k++) {
        e1[k] = p[1][k] - p[0][k];
        e2[k] = p[2][k] - p[0][k];
    }
    cross3(dir, e2, h);
    a = dot3(e1, h);
    if (a > -1e-6f && a < 1e-6f)
        return 0;
    f = 1.0f / a;
    for (k = 0; k < 3; k++)
        s[k] = eye[k] - p[0][k];
    u = f * dot3(s, h);
    if (u < 0.0f || u > 1.0f)
        return 0;
    cross3(s, e1, q);
    v = f * dot3(dir, q);
    if (v < 0.0f || u + v > 1.0f)
        return 0;
    *t = f * dot3(e2, q);
    return *t > 0.0f;
}

static void set_info(G64CollFaceInfo *info, Actor *a, int platform, int number, const float *n, int t) {
    int i = 0;
    info->state = 1;
    info->normal[0] = n[0];
    info->normal[1] = n[1];
    info->normal[2] = n[2];
    info->terrain = t;
    info->kind = kind_of(n[1], t);
    info->platform = platform;
    info->number = number;
    info->found = a != NULL;
    if (a != NULL && a->inst != NULL && a->inst->obj != NULL)
        for (; i < 8 && a->inst->obj->name[i] != '\0'; i++)
            info->model[i] = a->inst->obj->name[i];
    info->model[i] = '\0';
}

/* An icosahedron around a collision sphere. */
static const float icoVerts[12][3] = {
    {-0.525731f, 0.850651f, 0.0f}, {0.525731f, 0.850651f, 0.0f}, {-0.525731f, -0.850651f, 0.0f},
    {0.525731f, -0.850651f, 0.0f}, {0.0f, -0.525731f, 0.850651f}, {0.0f, 0.525731f, 0.850651f},
    {0.0f, -0.525731f, -0.850651f}, {0.0f, 0.525731f, -0.850651f}, {0.850651f, 0.0f, -0.525731f},
    {0.850651f, 0.0f, 0.525731f}, {-0.850651f, 0.0f, -0.525731f}, {-0.850651f, 0.0f, 0.525731f}};
static const u8 icoFaces[20][3] = {{0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
                                   {11, 10, 2}, {10, 7, 6}, {7, 1, 8},  {3, 9, 4},  {3, 4, 2},   {3, 2, 6}, {3, 6, 8},
                                   {3, 8, 9},  {4, 9, 5},  {2, 4, 11}, {6, 2, 10}, {8, 6, 7},   {9, 8, 1}};

static void add_spheres(G64CollOut *o, Actor *a, unsigned int rgb) {
    int j, f, k;
    if (a->obj == NULL || a->obj->numSpheres > 8)
        return;
    for (j = 0; j < a->obj->numSpheres; j++) {
        CollSphere *s = &a->obj->spheres[j];
        Vec3 c;
        float r = s->radius;
        if (!(r > 0.0f && r < 10000.0f))
            continue;
        /* The sphere's place, as CalcCollisionSpheres finds it. */
        if (s->flags & 0x20) {
            c = a->pos;
        } else if (s->flags & 0x10) {
            c = s->pos;
        } else {
            RotateVectorByQuaternion(&c, &s->pos, &a->rotQuat);
            c.x += a->pos.x;
            c.y += a->pos.y;
            c.z += a->pos.z;
        }
        for (f = 0; f < 20; f++) {
            float p[3][3], n[3] = {0.0f, 0.0f, 0.0f};
            for (k = 0; k < 3; k++) {
                const float *v = icoVerts[icoFaces[f][k]];
                p[k][0] = c.x + v[0] * r;
                p[k][1] = c.y + v[1] * r;
                p[k][2] = c.z + v[2] * r;
                n[0] += v[0];
                n[1] += v[1];
                n[2] += v[2];
            }
            add_tri(o, p, n, rgba(rgb, SPHERE_ALPHA), rgba(rgb, SPHERE_ALPHA));
        }
    }
}

static int is_enemy(int type) { return (type >= SNEEZY && type <= NME_FROG && type != 6); }

/* The faces that the glove and the ball touched on the last game frame: white, as the game has them. */
static void add_contacts(G64CollOut *o, const float *centerFace, float centerCorners[3][3]) {
    const void *seen[9];
    int n = 0, a, k, j;
    for (a = 0; a < 2; a++) {
        ActorObject *obj = a == 0 ? hand.obj : ball.obj;
        for (k = 0; obj != NULL && k < 4; k++) {
            CollFace *f = (CollFace *)(struct Plane *)obj->planes[k];
            float p[3][3], nn[3];
            int dup = 0;
            if (f == NULL)
                continue;
            for (j = 0; j < n; j++)
                dup |= seen[j] == f;
            if (dup)
                continue;
            seen[n++] = f;
            for (j = 0; j < 3; j++)
                vcopy(p[j], &f->edgeStart[j]);
            nn[0] = f->plane.x;
            nn[1] = f->plane.y;
            nn[2] = f->plane.z;
            add_tri(o, p, nn, rgba(0xFFFFFF, CONTACT_ALPHA), rgba(0xFFFFFF, CONTACT_ALPHA));
        }
    }
    if (centerFace != NULL)
        add_tri(o, centerCorners, centerFace, rgba(0xFFE040, 0xA0), rgba(0xFFE040, 0xA0));
}

/* The Moon Pound holes (g64moonaim.h): a violet post on each, 24 units high and 3 wide, turned to the camera. */
#define HOLE_HEIGHT 24.0f
#define HOLE_HALF_WIDTH 1.5f
#define HOLE_RGB 0xB050FF
#define HOLE_DRAW_MAX 40
static void add_holes(G64CollOut *o, const float *c, const float *eye) {
    static float holes[G64_MOON_HOLES][3];
    int capped, n = G64MoonHoles(c, holes, &capped), i, k;
    unsigned int color = rgba(HOLE_RGB, 0xFF);
    for (i = 0; i < n && i < HOLE_DRAW_MAX; i++) {
        float d[3] = {0.0f, HOLE_HEIGHT, 0.0f}, v[3], side[3], q[4][3], t[3][3], nrm[3], len;
        for (k = 0; k < 3; k++)
            v[k] = eye[k] - (holes[i][k] + d[k] * 0.5f);
        cross3(d, v, side);
        len = sqrtf(dot3(side, side));
        /* A post seen from straight above or below is a dot. */
        if (!(len > 1e-3f))
            continue;
        for (k = 0; k < 3; k++) {
            side[k] *= HOLE_HALF_WIDTH / len;
            q[0][k] = holes[i][k] + side[k];
            q[1][k] = holes[i][k] - side[k];
            q[2][k] = holes[i][k] + d[k] + side[k];
            q[3][k] = holes[i][k] + d[k] - side[k];
            nrm[k] = v[k];
        }
        len = sqrtf(dot3(nrm, nrm));
        for (k = 0; k < 3; k++)
            nrm[k] = len > 0.0f ? nrm[k] / len : 0.0f;
        memcpy(t[0], q[0], sizeof t[0]);
        memcpy(t[1], q[1], sizeof t[1]);
        memcpy(t[2], q[2], sizeof t[2]);
        add_tri(o, t, nrm, color, color);
        memcpy(t[0], q[1], sizeof t[0]);
        memcpy(t[1], q[3], sizeof t[1]);
        memcpy(t[2], q[2], sizeof t[2]);
        add_tri(o, t, nrm, color, color);
    }
}

int G64PracticeCollision(const G64CollSet *s, const float eye[3], const float dir[3], float far, G64CollOut *o) {
    float c[3], rangeSq = s->radius > 0.0f ? s->radius * s->radius : 0.0f;
    float best = far, centerCorners[3][3], centerNormal[3];
    int index = 0, pass, centerHit = 0, i, j;
    G64CollFaceInfo center;

    o->triCount = o->lineCount = o->faces = 0;
    if (o->scratch == NULL || !GameBeingPlayed() || hand.obj == NULL || hand.inst == NULL)
        return 0;
    vcopy(c, &hand.pos);
    memset(&center, 0, sizeof center);
    /* The platforms, then the landscape, as the ROM's view walks them. */
    for (pass = 0; pass < 2; pass++) {
        Platform *p = platformList.head.next;
        Actor *a = collisionList.head.collNext;
        int count = 0;
        for (;;) {
            Actor *actor;
            int platform = pass == 0, nf;
            if (platform) {
                if (p == &platformList.head || p == NULL || count++ >= MAX_PLATFORMS)
                    break;
                Platform *cur = p;
                actor = &cur->actor;
                p = p->next;
                if ((cur->flags & 0x84) || actor->faces == NULL)
                    continue;
            } else {
                if (a == &collisionList.head || a == NULL || count++ >= MAX_ACTORS)
                    break;
                actor = a;
                a = a->collNext;
                if (actor->type != LANDSCAPE_ACTOR)
                    continue;
            }
            nf = actor_faces(o, actor, platform);
            if (nf == 0)
                continue;
            for (i = 0; i < nf; i++) {
                int t = actor->faces[i].terrain, kind = kind_of(faceNormals[i][1], t);
                float d;
                faceDrawn[i] = 0;
                if (dir != NULL && ray_face(eye, dir, faceCorners[i], &d) && d < best) {
                    best = d;
                    centerHit = 1;
                    memcpy(centerCorners, faceCorners[i], sizeof centerCorners);
                    memcpy(centerNormal, faceNormals[i], sizeof centerNormal);
                    set_info(&center, actor, platform, i, faceNormals[i], t);
                    center.distance = d;
                    center.back = dot3(faceNormals[i], dir) > 0.0f;
                }
                if (!shown(s, kind, t, platform))
                    continue;
                if (!near_point(c, faceCorners[i][0], rangeSq) && !near_point(c, faceCorners[i][1], rangeSq) &&
                    !near_point(c, faceCorners[i][2], rangeSq))
                    continue;
                faceDrawn[i] = 1;
                add_face(s, o, faceCorners[i], faceNormals[i], face_color(s, kind, t, index));
            }
            if (s->edges)
                add_open_edges(o, actor->inst->obj->mesh, faceCorners, faceDrawn);
            index++;
        }
    }
    /* The glove's face: of those it touched, the one whose normal points most upwards. While the glove stands the
       game does not test every face on every frame: the last one stays. */
    {
        CollFace *pick = NULL;
        float up = -2.0f;
        for (i = 0; i < 4; i++) {
            CollFace *f = (CollFace *)(struct Plane *)hand.obj->planes[i];
            if (f != NULL && f->plane.y > up) {
                up = f->plane.y;
                pick = f;
            }
        }
        if (pick != NULL) {
            float n[3] = {pick->plane.x, pick->plane.y, pick->plane.z};
            Actor *owner = NULL;
            int number = 0, platform = 0;
            /* The actor whose faces hold it. */
            for (pass = 0; pass < 2 && owner == NULL; pass++) {
                Platform *p = platformList.head.next;
                Actor *a = collisionList.head.collNext;
                for (j = 0; j < (pass ? MAX_ACTORS : MAX_PLATFORMS); j++) {
                    Actor *actor;
                    if (pass == 0) {
                        if (p == &platformList.head || p == NULL)
                            break;
                        actor = &p->actor;
                        p = p->next;
                    } else {
                        if (a == &collisionList.head || a == NULL)
                            break;
                        actor = a;
                        a = a->collNext;
                    }
                    if (actor->faces != NULL && actor->inst != NULL && actor->inst->obj != NULL &&
                        actor->inst->obj->mesh != NULL && pick >= &actor->faces[0] &&
                        pick < &actor->faces[0] + actor->inst->obj->mesh->numFaces) {
                        owner = actor;
                        number = (int)(pick - &actor->faces[0]);
                        platform = pass == 0;
                        break;
                    }
                }
            }
            set_info(&o->glove, owner, platform, number, n, pick->terrain);
            o->glove.back = 0;
        } else if (o->glove.state == 1 && !hand.obj->onGround) {
            o->glove.state = 2;
        }
    }
    if (dir != NULL) {
        if (centerHit)
            o->center = center;
        else
            o->center.state = 0;
    }
    if (s->spheres) {
        add_spheres(o, &hand, 0x30F0F0);
        add_spheres(o, &ball, 0x4050FF);
    }
    if (s->enemySpheres) {
        Actor *a = actorList.head.next;
        for (i = 0; i < 400 && a != NULL && a != &actorList.head; i++, a = a->next)
            if (is_enemy(a->type) && near_point(c, &a->pos.x, rangeSq))
                add_spheres(o, a, 0xFF6030);
    }
    add_contacts(o, s->info && centerHit ? centerNormal : NULL, centerCorners);
    if (s->holes && eye != NULL)
        add_holes(o, c, eye);
    return 1;
}

PORT_C_END
