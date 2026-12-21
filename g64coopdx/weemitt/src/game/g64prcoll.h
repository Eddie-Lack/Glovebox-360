#ifndef G64PRCOLL_H
#define G64PRCOLL_H

/* g64coopdx: practice's collision view (milestone 13), a port of the practice ROM's collview.c. It reads the game's
   collision faces and spheres and changes nothing in the game. The client draws what it returns over this machine's
   picture (src/client/netplay.c, gfx_debug_tris and gfx_debug_lines). */

#ifdef __cplusplus
extern "C" {
#endif

/* A face: its corners, its normal and two colors, RGBA with red in the lowest byte. back is the color when the
   camera sees the face from behind; 0 leaves it out. */
typedef struct G64CollTri {
    float p[3][3];
    float n[3];
    unsigned int color, back;
} G64CollTri;

typedef struct G64CollLine {
    float a[3], b[3];
    unsigned int color;
} G64CollLine;

/* The view's settings, as the practice menu's Collision view sets them. */
enum { G64_COLL_OFF, G64_COLL_SEE_THROUGH, G64_COLL_ON_SURFACES };
enum { G64_COLL_BY_TERRAIN, G64_COLL_BY_KIND, G64_COLL_BY_OBJECT };
enum { G64_COLL_BACK_FAINT, G64_COLL_BACK_HIDE, G64_COLL_BACK_SAME };
enum { G64_COLL_WIRE_OFF, G64_COLL_WIRE_OVER, G64_COLL_WIRE_ALONE };
/* The bits of hidden: the faces left out. */
enum {
    G64_COLL_FLOORS = 1,
    G64_COLL_WALLS = 2,
    G64_COLL_CEILINGS = 4,
    G64_COLL_WATER = 8,
    G64_COLL_SLIPPERY = 16,
    G64_COLL_LOW_GRAVITY = 32,
    G64_COLL_LANDSCAPE = 64,
    G64_COLL_PLATFORMS = 128,
};
/* The kinds of faces, by the normal's y. */
enum { G64_COLL_FLAT, G64_COLL_STEEP, G64_COLL_WALL, G64_COLL_CEILING, G64_COLL_KINDS };

typedef struct G64CollSet {
    int colors, back, wire, info, spheres, enemySpheres, edges, holes;
    unsigned int hidden;
    float radius; /* around the glove; 0 for the whole level */
} G64CollSet;

/* A face under the glove or at the screen's center. state: 0 none, 1 this frame's, 2 the last one seen. */
typedef struct G64CollFaceInfo {
    int state, kind, terrain, back, platform, number, found;
    float normal[3], distance;
    char model[9];
} G64CollFaceInfo;

/* Room for one actor's faces while the view works: it lies outside the game's memory, with the caller. */
#define G64_COLL_MESH_FACES 4096
typedef struct G64CollEdge {
    short a, b, face, side;
} G64CollEdge;
typedef struct G64CollScratch {
    float corners[G64_COLL_MESH_FACES][3][3];
    float normals[G64_COLL_MESH_FACES][3];
    unsigned char drawn[G64_COLL_MESH_FACES];
    G64CollEdge edges[G64_COLL_MESH_FACES * 3];
} G64CollScratch;

typedef struct G64CollOut {
    G64CollScratch *scratch;
    G64CollTri *tris;
    int maxTris, triCount;
    G64CollLine *lines;
    int maxLines, lineCount;
    int faces; /* faces drawn */
    G64CollFaceInfo glove, center;
} G64CollOut;

/* Fills out with the collision view of the game's state now. eye and dir are the camera's place and the unit
   direction of the screen's center, for the center's face (dir NULL: none). out->glove and out->center keep the
   last face seen between calls. Returns 0 outside a level. */
int G64PracticeCollision(const G64CollSet *set, const float eye[3], const float dir[3], float far, G64CollOut *out);

/* The terrain's name in the face info: water, slippery, low grav, sticky or normal. */
const char *G64PracticeTerrainName(int terrain);

#ifdef __cplusplus
}
#endif

#endif
