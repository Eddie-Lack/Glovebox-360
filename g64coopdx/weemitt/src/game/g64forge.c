/* g64coopdx: the Forge's objects (g64forge.h): the list of what an edit may change, and the moves and turns. The
   parking of a player who edits is in g64players.c, with the players' slots. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "collect.h"
#include "collision.h"
#include "enums.h"
#include "game.h"
#include "maths.h"
#include "platform.h"
#include "g64players.h"
#include "g64forge.h"

void GetQuaternionFromXYZRot(Quat *quat, Vec3 *rot);

void QuaternionToMatrix(Quat *squat, Matrix *dmatrix);

/* ---- Finding an object by its place in the game's list */

static Platform *platform_at(s32 index) {
    Platform *p;
    s32 n = 0;
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next, n++)
        if (n == index)
            return p;
    return NULL;
}

static Collectable *pickup_at(s32 index) {
    Collectable *c;
    s32 n = 0;
    for (c = collectableList.head.next; c != &collectableList.head && c != NULL; c = c->next, n++)
        if (n == index)
            return c;
    return NULL;
}

/* Garibs count through the groups, in the lists' order. */
static Garib *garib_at(s32 index, GaribGroup **group) {
    GaribGroup *g;
    Garib *b;
    s32 n = 0;
    for (g = garibGroupList.head.next; g != &garibGroupList.head && g != NULL; g = g->next)
        for (b = g->garibs.head.next; b != &g->garibs.head && b != NULL; b = b->next, n++)
            if (n == index) {
                *group = g;
                return b;
            }
    return NULL;
}

/* ---- Which objects an edit may change */

static s32 has_child(const Platform *platform) {
    Platform *p;
    for (p = platformList.head.next; p != &platformList.head && p != NULL; p = p->next)
        if (p->parent == platform)
            return 1;
    return 0;
}

/* A platform's turn is about the vertical axis alone. */
static s32 upright(const Platform *p) {
    return p->actor.rotQuat.x == 0.0f && p->actor.rotQuat.z == 0.0f;
}

/* G64_FORGE_MOVABLE and G64_FORGE_TURNABLE for a platform. Platforms with parts that hold places in the world, or
   that follow another platform, stay as they are. */
static s32 platform_flags(const Platform *p) {
    s32 flags;
    if ((p->flags & 0x84) || p->actor.inst == NULL || p->actor.faces == NULL || p->actor.inst->obj == NULL
        || p->actor.inst->obj->mesh == NULL)
        return 0;
    if (p->parent || p->orbit || p->push || p->scale || p->link || p->crumble || p->confine || p->fan || p->teleport
        || p->catapult || p->restartGate || has_child(p))
        return 0;
    if (p->path && p->path->numPoints < 1)
        return 0;
    flags = G64_FORGE_MOVABLE;
    if (!p->motion && upright(p))
        flags |= G64_FORGE_TURNABLE;
    if (p->path)
        flags |= G64_FORGE_PATH;
    if (p->flags & 0x20000)
        flags |= G64_FORGE_STATIC;
    return flags;
}

static s32 platform_static(const Platform *p) {
    return (p->flags & 0x20000) != 0;
}

/* A path platform's anchor is its first path point; every other platform's is its own place. */
static Vec3 *platform_anchor(Platform *p) {
    if (p->path && p->path->numPoints >= 1 && p->path->points[0])
        return &p->path->points[0]->pos;
    return &p->actor.pos;
}

/* The enemies' names (the list of weemitt's developer view, devview.c). */
static const struct {
    s16 type;
    const char *name;
} enemyNames[] = {
    {SNEEZY, "Sneezy"}, {BOVVA, "Bovva"}, {CANNONBALL, "Cannonball"}, {SAMTEX, "Samtex"}, {MALLET, "Mallet"},
    {GENERALWU, "General Wu"}, {LIONFISH, "Lionfish"}, {CHESTER, "Chester"}, {KEG, "Keg"}, {REGGIE, "Reggie"},
    {SWISH, "Swish"}, {KNIGHT, "Knight"}, {ROBES, "Robes"}, {FUMBLE, "Fumble"}, {MIKE, "Mike"}, {RAPTOR, "Raptor"},
    {CRUMPET, "Crumpet"}, {TRACEY, "Tracey"}, {YOOFOW, "Yoofow"}, {OPEC, "Opec"}, {CYMON, "Cymon"},
    {SUCKER, "Sucker"}, {BUGLE, "Bugle"}, {DENIS, "Denis"}, {CHUCK, "Chuck"}, {HUBCHICKEN, "Hub chicken"},
    {FRANKIE, "Frankie"}, {KLOSET, "Kloset"}, {FLANNEL, "Flannel"}, {SELWYN_WHALE, "Selwyn whale"},
    {SELWYN_CRAB, "Selwyn crab"}, {SELWYN_FISH, "Selwyn fish"}, {ROBOT, "Robot"}, {EVIL_ROBOT, "Evil robot"},
    {SPANK, "Spank"}, {BABY_SPANK, "Baby Spank"}, {EVIL_GLOVE, "Evil glove"}, {DIBBER, "Dibber"}, {FLY, "Fly"},
    {SNAIL, "Snail"}, {BIGFISH, "Big fish"}, {LITTLEFISH, "Little fish"}, {LADYBIRD, "Ladybird"},
    {WEEVIL, "Weevil"}, {CATERPILLAR, "Caterpillar"}, {BUTTERFLY, "Butterfly"}, {SPIDER, "Spider"}, {BAT, "Bat"},
    {FROG, "Frog"}, {DRAGFLY, "Dragonfly"}, {NME_FROG, "Frog"},
};

static void set_name(G64ForgeObject *o, const char *name, s32 max) {
    s32 i;
    for (i = 0; i < max && i < (s32)sizeof(o->name) - 1 && name[i] >= 0x20 && name[i] < 0x7F; i++)
        o->name[i] = name[i];
    o->name[i] = 0;
}

static void set_vec(f32 out[3], const Vec3 *v) {
    out[0] = v->x;
    out[1] = v->y;
    out[2] = v->z;
}

static void clear_object(G64ForgeObject *o, s32 kind, s32 index) {
    s32 i;
    for (i = 0; i < (s32)sizeof(*o); i++)
        ((u8 *)o)[i] = 0;
    o->ref = G64_FORGE_REF(kind, index);
    o->kind = (u8)kind;
    o->qw = 1.0f;
}

static void describe_platform(Platform *p, s32 index, G64ForgeObject *o) {
    clear_object(o, G64_FORGE_PLATFORM, index);
    o->flags = (u8)platform_flags(p);
    o->type = p->actor.type;
    set_vec(o->anchor, platform_anchor(p));
    set_vec(o->draw, &p->actor.pos);
    o->radius = p->actor.radius;
    o->qy = p->actor.rotQuat.y;
    o->qw = p->actor.rotQuat.w;
    if (p->actor.inst && p->actor.inst->obj)
        set_name(o, p->actor.inst->obj->name, 8);
}

static s32 enemy_live(const Enemy *e) {
    return e->actor.inst != NULL && e->actor.active;
}

static void describe_enemy(Enemy *e, s32 index, G64ForgeObject *o) {
    u32 i;
    clear_object(o, G64_FORGE_ENEMY, index);
    o->flags = enemy_live(e) ? G64_FORGE_MOVABLE | G64_FORGE_TURNABLE : 0;
    o->type = e->actor.type;
    set_vec(o->anchor, &e->brain.startPos);
    set_vec(o->draw, &e->actor.pos);
    o->radius = e->actor.radius;
    o->yaw = e->actor.rot.y;
    for (i = 0; i < sizeof(enemyNames) / sizeof(enemyNames[0]); i++)
        if (enemyNames[i].type == e->actor.type)
            set_name(o, enemyNames[i].name, 19);
}

static void describe_garib(Garib *g, s32 index, G64ForgeObject *o) {
    clear_object(o, G64_FORGE_GARIB, index);
    o->flags = g->active == 1 ? G64_FORGE_MOVABLE : 0;
    o->type = g->type;
    set_vec(o->anchor, &g->sprite.pos);
    set_vec(o->draw, &g->sprite.pos);
    o->radius = 10.0f;
}

static void describe_pickup(Collectable *c, s32 index, G64ForgeObject *o) {
    clear_object(o, G64_FORGE_PICKUP, index);
    o->flags = c->active && c->actor.shadow ? G64_FORGE_MOVABLE : 0;
    o->type = c->type;
    set_vec(o->anchor, &c->actor.pos);
    set_vec(o->draw, &c->actor.pos);
    o->radius = 10.0f;
}

s32 G64ForgeObjects(G64ForgeObject *out, s32 max) {
    Platform *p;
    Collectable *c;
    GaribGroup *g;
    Garib *b;
    s32 n = 0, i;
    for (p = platformList.head.next, i = 0; p != &platformList.head && p != NULL && i < G64_FORGE_MAX_INDEX;
         p = p->next, i++)
        if (n < max && !(p->flags & 0x84) && p->actor.inst != NULL)
            describe_platform(p, i, &out[n++]);
    for (i = 0; i < numberOfEnemies && i < G64_FORGE_MAX_INDEX; i++)
        if (n < max && enemy_live(&enemies[i]))
            describe_enemy(&enemies[i], i, &out[n++]);
    i = 0;
    for (g = garibGroupList.head.next; g != &garibGroupList.head && g != NULL; g = g->next)
        for (b = g->garibs.head.next; b != &g->garibs.head && b != NULL; b = b->next, i++)
            if (n < max && i < G64_FORGE_MAX_INDEX && b->active == 1)
                describe_garib(b, i, &out[n++]);
    for (c = collectableList.head.next, i = 0; c != &collectableList.head && c != NULL && i < G64_FORGE_MAX_INDEX;
         c = c->next, i++)
        if (n < max && c->active)
            describe_pickup(c, i, &out[n++]);
    return n;
}

s32 G64ForgeFind(u16 ref, G64ForgeObject *out) {
    s32 kind = ref >> 12, index = ref & 0xFFF;
    GaribGroup *group;
    switch (kind) {
        case G64_FORGE_PLATFORM: {
            Platform *p = platform_at(index);
            if (!p)
                return 0;
            describe_platform(p, index, out);
            return 1;
        }
        case G64_FORGE_ENEMY:
            if (index >= numberOfEnemies)
                return 0;
            describe_enemy(&enemies[index], index, out);
            return 1;
        case G64_FORGE_GARIB: {
            Garib *g = garib_at(index, &group);
            if (!g)
                return 0;
            describe_garib(g, index, out);
            return 1;
        }
        case G64_FORGE_PICKUP: {
            Collectable *c = pickup_at(index);
            if (!c)
                return 0;
            describe_pickup(c, index, out);
            return 1;
        }
        default:
            return 0;
    }
}

/* ---- Moves */

/* 1 for a number an edit may use as a coordinate. NaN fails both tests. */
static s32 coord_ok(f32 v) {
    return v >= -G64_FORGE_MAX_COORD && v <= G64_FORGE_MAX_COORD;
}

/* A static platform's faces are places in the world that the game never builds again: they move with it. Only the
   plane's distance changes with a shift. */
static void shift_faces(Platform *p, const Vec3 *d) {
    s32 i, j, n = p->actor.inst->obj->mesh->numFaces;
    for (i = 0; i < n; i++) {
        CollFace *f = &p->actor.faces[i];
        for (j = 0; j < 3; j++) {
            f->edgeStart[j].x += d->x;
            f->edgeStart[j].y += d->y;
            f->edgeStart[j].z += d->z;
        }
        f->plane.d = -(f->edgeStart[0].x * f->plane.x + f->edgeStart[0].y * f->plane.y
                       + f->edgeStart[0].z * f->plane.z);
    }
}

static void move_platform(Platform *p, const Vec3 *to) {
    Vec3 *anchor = platform_anchor(p);
    Vec3 d;
    s32 i;
    d.x = to->x - anchor->x;
    d.y = to->y - anchor->y;
    d.z = to->z - anchor->z;
    if (p->path) {
        /* Each platform owns its path points (parse.c, PlatformAddPoint). */
        for (i = 0; i < p->path->numPoints && i < 20; i++)
            if (p->path->points[i]) {
                p->path->points[i]->pos.x += d.x;
                p->path->points[i]->pos.y += d.y;
                p->path->points[i]->pos.z += d.z;
            }
    }
    p->actor.pos.x += d.x, p->actor.pos.y += d.y, p->actor.pos.z += d.z;
    p->actor.prevPos.x += d.x, p->actor.prevPos.y += d.y, p->actor.prevPos.z += d.z;
    p->actor.platPrevPos.x += d.x, p->actor.platPrevPos.y += d.y, p->actor.platPrevPos.z += d.z;
    if (!p->path) {
        /* Without a path the anchor is the place itself: it takes the exact value, with no rounding from the sum. */
        p->actor.pos = *to;
    } else if (p->path->points[0]) {
        p->path->points[0]->pos = *to;
    }
    if (platform_static(p))
        shift_faces(p, &d);
    else
        RecalculatePlatformInfo(p);
}

static void move_enemy(Enemy *e, const Vec3 *to) {
    Vec3 d;
    d.x = to->x - e->brain.startPos.x;
    d.y = to->y - e->brain.startPos.y;
    d.z = to->z - e->brain.startPos.z;
    e->actor.pos.x += d.x, e->actor.pos.y += d.y, e->actor.pos.z += d.z;
    e->actor.prevPos.x += d.x, e->actor.prevPos.y += d.y, e->actor.prevPos.z += d.z;
    e->brain.target.x += d.x, e->brain.target.y += d.y, e->brain.target.z += d.z;
    /* The box an enemy keeps to, when it has one. */
    if (e->brain.area.size.x > 0.0f) {
        e->brain.area.pos.x += d.x, e->brain.area.pos.y += d.y, e->brain.area.pos.z += d.z;
    }
    e->brain.startPos = *to;
}

/* A garib's height over the ground and its group's middle and reach, as the level's parser sets them (parse.c). */
static void move_garib(Garib *garib, GaribGroup *group, const Vec3 *to) {
    Platform *platform;
    Garib *g;
    f32 radius = 1.0f, dist;
    garib->sprite.pos = *to;
    garib->velY = 0.0f;
    garib->altitude = Altitude(&garib->sprite.pos, PORT_OUT(Vec3, &garib->normal), &platform, 0);
    if (group->garibs.count < 1)
        return;
    ZERO_VECTOR(&group->pos);
    for (g = group->garibs.head.prev; g != &group->garibs.head && g != NULL; g = g->prev) {
        ADD_TO_VECTOR(&group->pos, &g->sprite.pos);
    }
    SCALE_VECTOR(&group->pos, 1.0f / group->garibs.count);
    for (g = group->garibs.head.prev; g != &group->garibs.head && g != NULL; g = g->prev) {
        dist = DistanceBetweenPoints(&group->pos, &g->sprite.pos);
        if (radius < dist)
            radius = dist;
    }
    group->radius = radius + 30.0f;
}

static void move_pickup(Collectable *c, const Vec3 *to) {
    Platform *platform;
    c->actor.pos = *to;
    c->actor.prevPos = *to;
    c->actor.shadow->altitude = Altitude(&c->actor.pos, PORT_OUT(Vec3, &c->actor.shadow->floor), &platform, 0);
}

s32 G64ForgeMove(s32 player, u16 ref, f32 x, f32 y, f32 z) {
    s32 kind = ref >> 12, index = ref & 0xFFF;
    Vec3 to;
    if (!G64ForgeParked(player) || !coord_ok(x) || !coord_ok(y) || !coord_ok(z))
        return 0;
    to.x = x;
    to.y = y;
    to.z = z;
    switch (kind) {
        case G64_FORGE_PLATFORM: {
            Platform *p = platform_at(index);
            if (!p || !(platform_flags(p) & G64_FORGE_MOVABLE))
                return 0;
            move_platform(p, &to);
            return 1;
        }
        case G64_FORGE_ENEMY:
            if (index >= numberOfEnemies || !enemy_live(&enemies[index]))
                return 0;
            move_enemy(&enemies[index], &to);
            return 1;
        case G64_FORGE_GARIB: {
            GaribGroup *group;
            Garib *g = garib_at(index, &group);
            if (!g || g->active != 1)
                return 0;
            move_garib(g, group, &to);
            return 1;
        }
        case G64_FORGE_PICKUP: {
            Collectable *c = pickup_at(index);
            if (!c || !c->active || !c->actor.shadow)
                return 0;
            move_pickup(c, &to);
            return 1;
        }
        default:
            return 0;
    }
}

/* ---- Turns */

/* v turned from the old turn to the new one: back through the old matrix (its transpose), then through the new, in
   the order CalculatePlatformInfo uses the matrix (platform.c). */
static void turn_vec(Vec3 *v, const Matrix *from, const Matrix *to) {
    f32 x = from->m[0][0] * v->x + from->m[0][1] * v->y + from->m[0][2] * v->z;
    f32 y = from->m[1][0] * v->x + from->m[1][1] * v->y + from->m[1][2] * v->z;
    f32 z = from->m[2][0] * v->x + from->m[2][1] * v->y + from->m[2][2] * v->z;
    v->x = to->m[0][0] * x + to->m[1][0] * y + to->m[2][0] * z;
    v->y = to->m[0][1] * x + to->m[1][1] * y + to->m[2][1] * z;
    v->z = to->m[0][2] * x + to->m[1][2] * y + to->m[2][2] * z;
}

/* A static platform's faces turn with it, about its place. The edges' lengths stay, and with them the marks that
   CheckForInnerEdges left there. The plane's own numbers follow CalculatePlaneInfoWithEdgeLens (collision.c). */
static void turn_faces(Platform *p, const Matrix *from, const Matrix *to) {
    s32 i, j, n = p->actor.inst->obj->mesh->numFaces;
    for (i = 0; i < n; i++) {
        CollFace *f = &p->actor.faces[i];
        Vec3 normal;
        f32 m;
        for (j = 0; j < 3; j++) {
            SUB_FROM_VECTOR(&f->edgeStart[j], &p->actor.pos);
            turn_vec(&f->edgeStart[j], from, to);
            ADD_TO_VECTOR(&f->edgeStart[j], &p->actor.pos);
            turn_vec(&f->edgeDir[j], from, to);
        }
        normal.x = f->plane.x, normal.y = f->plane.y, normal.z = f->plane.z;
        turn_vec(&normal, from, to);
        f->plane.x = normal.x, f->plane.y = normal.y, f->plane.z = normal.z;
        f->plane.d = -(f->edgeStart[0].x * f->plane.x + f->edgeStart[0].y * f->plane.y
                       + f->edgeStart[0].z * f->plane.z);
        m = MAX(ABS(f->plane.x), MAX(ABS(f->plane.y), ABS(f->plane.z)));
        if (m == ABS(f->plane.x)) {
            f->axis[0] = 1;
            f->axis[1] = 2;
        } else if (m == ABS(f->plane.y)) {
            f->axis[0] = 2;
            f->axis[1] = 0;
        } else {
            f->axis[0] = 0;
            f->axis[1] = 1;
        }
        f->proj[0] = (&f->edgeStart[1].x)[f->axis[0]] - (&f->edgeStart[0].x)[f->axis[0]];
        f->proj[1] = (&f->edgeStart[2].x)[f->axis[0]] - (&f->edgeStart[0].x)[f->axis[0]];
        f->proj[2] = (&f->edgeStart[1].x)[f->axis[1]] - (&f->edgeStart[0].x)[f->axis[1]];
        f->proj[3] = (&f->edgeStart[2].x)[f->axis[1]] - (&f->edgeStart[0].x)[f->axis[1]];
    }
}

s32 G64ForgeTurn(s32 player, u16 ref, f32 qy, f32 qw, f32 yaw) {
    s32 kind = ref >> 12, index = ref & 0xFFF;
    f32 len;
    if (!G64ForgeParked(player))
        return 0;
    if (kind == G64_FORGE_PLATFORM) {
        Platform *p = platform_at(index);
        Matrix from, to;
        Quat q;
        /* The quaternion must be a turn: of length 1, near enough. NaN fails. */
        len = qy * qy + qw * qw;
        if (!(len > 0.998f && len < 1.002f))
            return 0;
        if (!p || !(platform_flags(p) & G64_FORGE_TURNABLE))
            return 0;
        q.x = 0.0f;
        q.y = qy;
        q.z = 0.0f;
        q.w = qw;
        if (platform_static(p)) {
            QuaternionToMatrix(&p->actor.rotQuat, &from);
            QuaternionToMatrix(&q, &to);
            turn_faces(p, &from, &to);
            p->actor.rotQuat = q;
        } else {
            p->actor.rotQuat = q;
            RecalculatePlatformInfo(p);
        }
        return 1;
    }
    if (kind == G64_FORGE_ENEMY) {
        Enemy *e;
        if (index >= numberOfEnemies || !enemy_live(&enemies[index]) || !(yaw >= -7.0f && yaw <= 7.0f))
            return 0;
        e = &enemies[index];
        e->actor.rot.y = yaw;
        e->actor.rotAim.y = yaw;
        /* -1 means the enemy has no starting turn (enemy.c). */
        if (e->brain.startRot != -1.0f)
            e->brain.startRot = yaw;
        /* The draw uses the quaternion. An enemy that isn't updated (far from every glove) would keep the old one;
           MoveActor sets it the same way. */
        if (!(e->actor.flags & 0x4000))
            GetQuaternionFromXYZRot(&e->actor.rotQuat, &e->actor.rot);
        return 1;
    }
    return 0;
}

PORT_C_END
