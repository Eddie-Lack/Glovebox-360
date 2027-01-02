/* The display list interpreter: the F3DEX 1.21 and Sprite2D microcode commands and the RDP commands they carry.

   This file does the RSP's work on the CPU: it transforms and lights vertices, computes fog, culls triangles and
   tracks the RDP's state. Triangles and rectangles go to gfx_render.c, which batches them. */
#include <math.h>
#include <string.h>

#include "gfx_host.h"

#include "gfx_internal.h"

/* F3DEX opcodes. */
#define G_MTX 0x01
#define G_MOVEMEM 0x03
#define G_VTX 0x04
#define G_DL 0x06
#define G_SPRITE2D_BASE 0x09
#define G_TRI2 0xB1
#define G_MODIFYVTX 0xB2
#define G_CLEARGEOMETRYMODE 0xB6
#define G_SETGEOMETRYMODE 0xB7
#define G_ENDDL 0xB8
#define G_SETOTHERMODE_L 0xB9
#define G_SETOTHERMODE_H 0xBA
#define G_TEXTURE 0xBB
#define G_MOVEWORD 0xBC
#define G_POPMTX 0xBD
#define G_CULLDL 0xBE
#define G_TRI1 0xBF
/* Sprite2D opcodes that differ from F3DEX's. */
#define G_SPRITE2D_SCALEFLIP 0xBE
#define G_SPRITE2D_DRAW 0xBD
/* RDP opcodes. */
#define G_TEXRECT 0xE4
#define G_TEXRECTFLIP 0xE5
#define G_SETSCISSOR 0xED
#define G_SETPRIMDEPTH 0xEE
#define G_SETOTHERMODE 0xEF
#define G_LOADTLUT 0xF0
#define G_SETTILESIZE 0xF2
#define G_LOADBLOCK 0xF3
#define G_LOADTILE 0xF4
#define G_SETTILE 0xF5
#define G_FILLRECT 0xF6
#define G_SETFILLCOLOR 0xF7
#define G_SETFOGCOLOR 0xF8
#define G_SETBLENDCOLOR 0xF9
#define G_SETPRIMCOLOR 0xFA
#define G_SETENVCOLOR 0xFB
#define G_SETCOMBINE 0xFC
#define G_SETTIMG 0xFD
#define G_SETCIMG 0xFF

/* G_MOVEMEM and G_MOVEWORD indices. */
#define G_MV_VIEWPORT 0x80
#define G_MV_LOOKATY 0x82
#define G_MV_LOOKATX 0x84
#define G_MV_L0 0x86
#define G_MV_L7 0x94
#define G_MW_NUMLIGHT 0x02
#define G_MW_SEGMENT 0x06
#define G_MW_FOG 0x08
#define G_MW_LIGHTCOL 0x0A

/* G_MTX flags. */
#define G_MTX_PROJECTION 0x01
#define G_MTX_LOAD 0x02
#define G_MTX_PUSH 0x04

#define NUM_VERTICES 64
#define STACK_DEPTH 32
#define MAX_DL_DEPTH 16
#define MAX_COMMANDS 100000

GfxRdp gfxRdp;

/* Widescreen (GFX_WIDE_HORPLUS): the factor by which the view is widened, 1 for none. Every x coordinate that
   reaches the renderer is divided by it, which makes the N64's 4:3 screen a centred area of the wider frame. The 3D
   view (a perspective projection and a viewport over the whole screen width) also draws what lies beyond the area's
   sides, which the N64's view cut off. */
static float wideK = 1.0f;

void gfx_dl_set_wide(float wide) {
    wideK = wide < 1.0f ? 1.0f : wide;
}

/* g64coopdx: the HUD's sides (gfx_hud_side), for the game's two frame lists. The marks of a list rise with their
   addresses. */
#define HUD_MARKS 64
typedef struct HudList {
    u32 lo, hi;
    int count;
    u32 addr[HUD_MARKS];
    s8 side[HUD_MARKS];
} HudList;
static HudList hudLists[2];
static int hudNext;
static int hudList = -1; /* the list of the command that runs now, -1 for none */
static int hudIndex;     /* the marks at or before that command */
static int hudSide;      /* its side */

void gfx_hud_frame(unsigned int lo, unsigned int hi) {
    int i;

    for (i = 0; i < 2; i++) {
        if (hudLists[i].lo == lo) {
            break;
        }
    }
    if (i == 2) {
        i = hudNext;
        hudNext ^= 1;
    }
    hudLists[i].lo = lo;
    hudLists[i].hi = hi;
    hudLists[i].count = 0;
    hudList = -1;
}

void gfx_hud_side(unsigned int addr, int side) {
    HudList *l = NULL;
    int i;

    for (i = 0; i < 2; i++) {
        if (addr >= hudLists[i].lo && addr < hudLists[i].hi) {
            l = &hudLists[i];
        }
    }
    if (l == NULL) {
        return;
    }
    side = side < 0 ? -1 : side > 2 ? 0 : side;
    /* A mark with the side of the one before it changes nothing. Nothing was drawn since the last mark: it takes
       the new side. */
    if (l->count > 0 && l->side[l->count - 1] == side) {
        return;
    } else if (l->count > 0 && l->addr[l->count - 1] == addr) {
        l->side[l->count - 1] = (s8)side;
    } else if (l->count > 0 && l->addr[l->count - 1] > addr) {
        return;
    } else if (l->count < HUD_MARKS - 1 || (l->count < HUD_MARKS && side == 0)) {
        /* The last mark is kept for a side of 0: a full list doesn't move the rest of the frame. */
        l->addr[l->count] = addr;
        l->side[l->count] = (s8)side;
        l->count++;
    }
    hudList = -1;
}

void gfx_hud_hold(int on) {
    static HudList held[2];
    static int heldNext;

    if (on) {
        memcpy(held, hudLists, sizeof held);
        heldNext = hudNext;
    } else {
        memcpy(hudLists, held, sizeof held);
        hudNext = heldNext;
    }
    hudList = -1;
}

/* The side of the command at addr in a list that a task runs. */
static void hud_at(u32 addr) {
    const HudList *l;
    int i;

    if (hudList < 0 || addr < hudLists[hudList].lo || addr >= hudLists[hudList].hi) {
        hudList = -1;
        hudIndex = 0;
        for (i = 0; i < 2; i++) {
            if (hudLists[i].count > 0 && addr >= hudLists[i].lo && addr < hudLists[i].hi) {
                hudList = i;
            }
        }
        if (hudList < 0) {
            hudSide = 0;
            return;
        }
    }
    l = &hudLists[hudList];
    if (hudIndex > 0 && l->addr[hudIndex - 1] > addr) {
        hudIndex = 0;
    }
    while (hudIndex < l->count && l->addr[hudIndex] <= addr) {
        hudIndex++;
    }
    hudSide = hudIndex > 0 ? l->side[hudIndex - 1] : 0;
}

/* A vertex in the RSP's buffer: as the GPU gets it, and its clip codes for G_CULLDL. */
typedef struct RspVertex {
    GfxVertex v;
    float world[3]; /* g64coopdx: the point in the world, through the model matrix alone (the game's view is part of
                       its projection) */
    u8 clip;
    u8 wide;  /* drawn with the widened 3D view (see view_is_wide) */
} RspVertex;

typedef struct Light {
    float r, g, b;
    float x, y, z;
} Light;

GfxSceneView gfxScene;
/* 1 after the scene camera was taken from a matrix, until the next vertex load reads the viewport. */
static int scenePending;

static struct {
    u32 segments[16];
    u32 segmentSet;     /* bit n: the game set segment n */
    float mvStack[STACK_DEPTH][16];
    int mvDepth;        /* index of the top matrix */
    float proj[16];
    float mvp[16];
    int mvpValid;
    RspVertex vtx[NUM_VERTICES];
    float vpScale[2], vpTrans[2];
    float fogMul, fogOff;
    int numLights;
    Light lights[8];
    float lookAt[2][3];
    float texScale[2];
    u32 sprite;         /* Sprite2D: address of the uSprite, 0 for none */
    float spriteScale[2];
    int spriteFlip[2];
    int sprite2d;       /* the task runs the Sprite2D microcode */
    u32 cfb[2];
    u32 colorImage;
    u32 pc;             /* address of the command after the one being run */
    u32 pathHash;       /* the stable display list addresses of the call path (interpolation) */
    int mvRec[STACK_DEPTH]; /* the interpolation record of each matrix on the stack */
    int projRec;
    int dry;            /* a recording pass: matrices and clip codes only, nothing is drawn */
    int mirrored;       /* g64coopdx: 1 while the loaded perspective is flipped left to right (gfx_set_mirror) */
    int host;           /* the host translator's walk (gfx_hostgfx.c): dry, and each command is reported */
    int noCull;         /* G_CULLDL never ends a list: the host's walk follows every list, and so does its recording */
    float lastMtx[16];  /* the matrix of the latest G_MTX, after the interpolation */
    int lastMtxBlended; /* 1 when the interpolation changed it */
    int tinted;         /* g64coopdx: vertex colors are multiplied by tint (G_NOOP with a tint word, below) */
    float tint[3];
    /* g64coopdx: while texPairs isn't 0, a texture image at texFrom[k] is read at texTo[k] (G_NOOP, below). */
    int texPairs;
    u32 texFrom[8];
    u32 texTo[8];
    u32 mtxName;        /* g64coopdx: the name of the model matrices that follow, or 0 (G_NOOP 6, below) */
    int modelPending;   /* g64coopdx: a model swap's kind + 1, drawn at the next model matrix (gfx_swap.c) */
    int modelSkip;      /* g64coopdx: the named glove's or ball's own triangles are left out */
    int outline;        /* g64coopdx: the triangles belong to a start screen bar, outlined in black (G_NOOP, below) */
    int winter;         /* g64coopdx: the triangles take snow (1) or are iced water (2) (G_NOOP 8, below) */
    float thin[3];      /* g64coopdx: a thin section of the ice as its words come (G_NOOP 9, below) */
    int thinFill;
    /* g64coopdx: an eye's picture (gfx_dl_set_eye). proj is then the eye's projection, and these keep the game's. */
    float gameProj[16]; /* the projection as the game's commands made it; proj when no eye is set */
    float loadedP[16];  /* the latest projection loaded (G_MTX_LOAD): the game's perspective */
    float gameInv[16];  /* the inverse of gameProj, when gameInvValid */
    int gameInvValid;
    int eyeKind;        /* EYE_ below: what the eye made of the latest projection */
} rsp;

/* g64coopdx: Glod's mirrored tracks (gfx_set_mirror). */
static int mirror;

/* g64coopdx: what an eye makes of a projection (eye_projection). */
#define EYE_PANEL 0     /* the screen's parts: on the head-locked panel */
#define EYE_SCENE 1     /* the scene: the eye's view and projection */
#define EYE_HEAD 2      /* a view from the camera's own place (the fades): the eye's projection, held to the head */

/* g64coopdx: the eye whose picture is drawn now, if any. */
static struct {
    int on;
    GfxEye e;
} eye;

/* How screen_vertex places a rectangle's corners in an eye's picture. */
#define SCREEN_PANEL 0  /* on the panel */
#define SCREEN_EYE 1    /* the corners are the eye's own pixels: a 3D sprite moved into the eye, or a fill of the
                           whole screen, which covers the eye */
#define SCREEN_SKY 2    /* far away, where the game's own view would show it: a backdrop */
static int screenMap;

/* ---- Addresses and memory. */

/* A KSEG0 or KSEG1 address (0x80000000-0xBFFFFFFF) loses its top bits, as libultra's K0_TO_PHYSICAL does. Other
   values are host addresses and stay as they are. */
static u32 phys_addr(u32 a) {
    return (a >= 0x80000000u && a < 0xC0000000u) ? a & 0x1FFFFFFF : a;
}

/* The address an RSP command points to: a segment address when the game set that segment, otherwise as above. */
static u32 seg_addr(u32 a) {
    u32 seg = a >> 24;

    if (seg != 0 && seg < 16 && (rsp.segmentSet & (1u << seg))) {
        return rsp.segments[seg] + (a & 0xFFFFFF);
    }
    return phys_addr(a);
}

static s16 s16_at(const u8 *p) {
    s16 v;
    memcpy(&v, p, 2);
    return v;
}

static u32 u32_at(const u8 *p) {
    u32 v;
    memcpy(&v, p, 4);
    return v;
}

/* ---- Matrices: row-major 4x4, multiplying row vectors as the N64 does. */

static void mat_identity(float *m) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

/* r = a * b. r may not be a or b. */
static void mat_mul(float *r, const float *a, const float *b) {
    int i;
    int j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            r[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j]
                           + a[i * 4 + 3] * b[12 + j];
        }
    }
}

/* An Mtx: 16 integer halves in the first 32 bytes, then 16 fraction halves, two to a word. */
static int read_matrix(u32 addr, float *m) {
    const u8 *p = gfx_mem(addr, 64);
    int k;

    if (p == NULL) {
        return 0;
    }
    for (k = 0; k < 16; k++) {
        u32 wi = u32_at(p + (k >> 1) * 4);
        u32 wf = u32_at(p + 32 + (k >> 1) * 4);
        u32 hi = (k & 1) ? (wi & 0xFFFF) : (wi >> 16);
        u32 lo = (k & 1) ? (wf & 0xFFFF) : (wf >> 16);
        m[k] = (float)(s32)((hi << 16) | lo) / 65536.0f;
    }
    return 1;
}

/* The address that the matrix just loaded is used for: the next vertex load or display list call, found by reading
   ahead. 1 when that address is in a buffer that the game rebuilds every frame, 0 when there is none. */
static u32 next_use(u32 pc) {
    int k;

    for (k = 0; k < 48; k++) {
        const u8 *p = gfx_mem(pc, 8);
        u32 op;
        u32 a;

        if (p == NULL) {
            return 0;
        }
        op = u32_at(p) >> 24;
        if (op == G_VTX || op == G_DL) {
            a = seg_addr(u32_at(p + 4));
            return gfx_interp_is_volatile(a) ? 1 : a;
        }
        if (op == G_MTX || op == G_POPMTX || op == G_ENDDL) {
            return 0;
        }
        pc += 8;
    }
    return 0;
}

/* g64coopdx: the eye's projection, with the depth terms of the game's perspective p: the depth, the fog and the
   sprites' depth stay as the game made them. */
static void eye_frustum(const float *p, float *e) {
    float s = -p[11];
    float w = eye.e.tanRight - eye.e.tanLeft;
    float h = eye.e.tanUp - eye.e.tanDown;

    memset(e, 0, 16 * sizeof(float));
    e[0] = s * 2.0f / w;
    e[5] = s * 2.0f / h;
    e[8] = s * (eye.e.tanRight + eye.e.tanLeft) / w;
    e[9] = s * (eye.e.tanUp + eye.e.tanDown) / h;
    e[10] = p[10];
    e[11] = p[11];
    e[14] = p[14];
    e[15] = p[15];
}

/* g64coopdx: an eye's picture replaces the projection the game just made (rsp.gameProj). The game's SetupViewing loads
   its perspective and multiplies the camera's view into it: the eye then has the camera's view, the eye's view from
   the camera and the eye's projection. ClearViewing multiplies a view from the camera's own place: its parts (the
   fades) stay before the head. Any other projection draws the screen's parts: on the panel. mul is 1 for a
   G_MTX_MUL, whose matrix is m. */
static void eye_projection(int mul, const float *m) {
    const float *p = rsp.loadedP;
    float e[16];
    float t[16];

    if (mul && p[11] != 0.0f && p[3] == 0.0f && p[7] == 0.0f) {
        eye_frustum(p, e);
        if ((fabsf(rsp.gameProj[12] - p[12]) + fabsf(rsp.gameProj[13] - p[13]) + fabsf(rsp.gameProj[14] - p[14]))
            > 0.01f) {
            mat_mul(t, m, eye.e.view);
            mat_mul(rsp.proj, t, e);
            rsp.eyeKind = EYE_SCENE;
        } else {
            mat_mul(rsp.proj, m, e);
            rsp.eyeKind = EYE_HEAD;
        }
        return;
    }
    mat_mul(rsp.proj, rsp.gameProj, eye.e.panel);
    rsp.eyeKind = EYE_PANEL;
}

/* g64coopdx: the wrapping backdrops already drawn all round in this eye: their image and their place in a turn. The
   game draws such a backdrop twice, side by side; the cylinder takes it once. */
#define SKY_SEEN_MAX 8
static struct {
    u32 addr;
    float phase;
} skySeen[SKY_SEEN_MAX];
static int skySeenCount;

void gfx_dl_set_eye(const GfxEye *e) {
    eye.on = e != NULL;
    if (e != NULL) {
        eye.e = *e;
    }
    skySeenCount = 0;
}

/* r = a * b for a row vector. */
static void vec_mul(float *r, const float *a, const float *m) {
    int k;

    for (k = 0; k < 4; k++) {
        r[k] = a[0] * m[k] + a[1] * m[4 + k] + a[2] * m[8 + k] + a[3] * m[12 + k];
    }
}

/* The inverse of a 4x4 matrix, by Gauss-Jordan elimination. Returns 0 when it has none. */
static int mat_inverse(float *r, const float *m) {
    float a[4][8];
    int i;
    int j;
    int k;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            a[i][j] = m[i * 4 + j];
            a[i][4 + j] = i == j ? 1.0f : 0.0f;
        }
    }
    for (i = 0; i < 4; i++) {
        int best = i;
        float piv;

        for (k = i + 1; k < 4; k++) {
            if (fabsf(a[k][i]) > fabsf(a[best][i])) {
                best = k;
            }
        }
        if (fabsf(a[best][i]) < 1e-12f) {
            return 0;
        }
        for (j = 0; j < 8; j++) {
            float x = a[i][j];
            a[i][j] = a[best][j];
            a[best][j] = x;
        }
        piv = a[i][i];
        for (j = 0; j < 8; j++) {
            a[i][j] /= piv;
        }
        for (k = 0; k < 4; k++) {
            float f = a[k][i];
            if (k != i && f != 0.0f) {
                for (j = 0; j < 8; j++) {
                    a[k][j] -= f * a[i][j];
                }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            r[i * 4 + j] = a[i][4 + j];
        }
    }
    return 1;
}

/* g64coopdx: a 3D sprite that the game placed on its screen (r: left, top, right, bottom in pixels; z its depth in
   clip space), moved into the eye's picture. The game's PrintSprite sizes a sprite by its distance times the field of
   view, not by the field of view's tangent. Its size here is the one it has at the game's own field of view
   (GfxEye.gameFov). Returns 0 when the eye can't see it. */
static int sprite_to_eye(float *r, float z, float *zEye) {
    const float *p = rsp.loadedP;
    float ndc[4];
    float world[4];
    float clip[4];
    float game[4];
    float wideFov;
    float tanOwn;
    float k;
    float sx;
    float sy;
    float cx;
    float cy;
    float hx;
    float hy;

    if (!rsp.gameInvValid) {
        if (!mat_inverse(rsp.gameInv, rsp.gameProj)) {
            return 0;
        }
        rsp.gameInvValid = 1;
    }
    if (rsp.vpScale[0] == 0.0f || rsp.vpScale[1] == 0.0f || p[5] == 0.0f || eye.e.gameFov <= 0.0f) {
        return 0;
    }
    ndc[0] = ((r[0] + r[2]) * 0.5f - rsp.vpTrans[0]) / rsp.vpScale[0];
    ndc[1] = (rsp.vpTrans[1] - (r[1] + r[3]) * 0.5f) / rsp.vpScale[1];
    ndc[2] = z;
    ndc[3] = 1.0f;
    vec_mul(world, ndc, rsp.gameInv);
    if (fabsf(world[3]) < 1e-9f) {
        return 0;
    }
    world[0] /= world[3];
    world[1] /= world[3];
    world[2] /= world[3];
    world[3] = 1.0f;
    vec_mul(game, world, rsp.gameProj);
    vec_mul(clip, world, rsp.proj);
    if (clip[3] <= 1e-4f || game[3] <= 1e-4f) {
        return 0;
    }
    /* The sprite's half size in world units, at the game's own field of view. */
    wideFov = 2.0f * atanf(-p[11] / p[5]);
    tanOwn = tanf(eye.e.gameFov * 3.14159265f / 360.0f);
    k = game[3] * (wideFov * 180.0f / 3.14159265f / eye.e.gameFov) * tanOwn / -p[11];
    sx = (r[2] - r[0]) * 0.5f / rsp.vpScale[0] * k * 4.0f / 3.0f;
    sy = (r[3] - r[1]) * 0.5f / rsp.vpScale[1] * k;
    /* Its middle and half size in the eye's clip space, then in the eye's pixels of a 320x240 screen. */
    cx = clip[0] / clip[3];
    cy = clip[1] / clip[3];
    hx = sx * -p[11] * 2.0f / (eye.e.tanRight - eye.e.tanLeft) / clip[3];
    hy = sy * -p[11] * 2.0f / (eye.e.tanUp - eye.e.tanDown) / clip[3];
    r[0] = (cx - hx + 1.0f) * (SCREEN_W / 2);
    r[2] = (cx + hx + 1.0f) * (SCREEN_W / 2);
    r[1] = (1.0f - (cy + hy)) * (SCREEN_H / 2);
    r[3] = (1.0f - (cy - hy)) * (SCREEN_H / 2);
    *zEye = clip[2] / clip[3];
    return 1;
}

/* g64coopdx: how the eye shows a rectangle of the screen: a fill of the whole screen covers the eye; the rest goes on
   the panel. */
static int screen_map_for(float x0, float y0, float x1, float y1) {
    return x0 <= 0.0f && y0 <= 0.0f && x1 >= SCREEN_W && y1 >= SCREEN_H ? SCREEN_EYE : SCREEN_PANEL;
}

static void matrix(u32 w0, u32 w1) {
    u32 flags = (w0 >> 16) & 0xFF;
    float m[16];
    float r[16];
    int rec = -2;

    if (!read_matrix(seg_addr(w1), m)) {
        rsp.lastMtxBlended = -1;
        return;
    }
    rsp.lastMtxBlended = 0;
    if (gfxInterpMode) {
        int kind = (flags & G_MTX_PROJECTION) ? ((flags & G_MTX_LOAD) ? 1 : 2) : 0;
        int parent = (flags & G_MTX_LOAD) ? -1 : kind ? rsp.projRec : rsp.mvRec[rsp.mvDepth];
        /* g64coopdx: a named matrix (G_NOOP 6, below) pairs only with the same name's. */
        u32 lkey = rsp.mtxName && !kind ? gfx_interp_mix(gfx_interp_mix(rsp.pathHash, kind), rsp.mtxName)
                                        : gfx_interp_mix(rsp.pathHash, kind);
        u32 key = gfx_interp_mix(lkey, next_use(rsp.pc));

        if (gfxInterpMode == 1) {
            rec = gfx_interp_record_mtx(key, lkey, parent, kind, m);
        } else {
            float before[16];

            memcpy(before, m, sizeof(before));
            rec = gfx_interp_draw_mtx(key, parent, kind, m);
            rsp.lastMtxBlended = memcmp(before, m, sizeof(before)) != 0;
        }
    }
    memcpy(rsp.lastMtx, m, sizeof(m));
    if (flags & G_MTX_PROJECTION) {
        if (flags & G_MTX_LOAD) {
            memcpy(rsp.proj, m, sizeof(m));
            memcpy(rsp.loadedP, m, sizeof(m));
        } else {
            mat_mul(r, m, rsp.gameProj);
            /* The game's SetupViewing loads the perspective and multiplies the camera's view matrix into it. Its
               ClearViewing does the same with a view from the origin, which leaves the last row as it was. */
            if (!rsp.dry
                && (fabsf(r[12] - rsp.gameProj[12]) + fabsf(r[13] - rsp.gameProj[13]) + fabsf(r[14] - rsp.gameProj[14]))
                       > 0.01f) {
                memcpy(gfxScene.vp, r, sizeof(r));
                gfxScene.valid = 1;
                scenePending = 1;
            }
            memcpy(rsp.proj, r, sizeof(r));
        }
        memcpy(rsp.gameProj, rsp.proj, sizeof(rsp.proj));
        rsp.gameInvValid = 0;
        /* g64coopdx: a mirrored view negates clip space's x for a perspective (its w comes from z). The game's own
           projection stays as it was. */
        rsp.mirrored = mirror && !eye.on && rsp.proj[11] != 0.0f;
        if (rsp.mirrored) {
            rsp.proj[0] = -rsp.proj[0], rsp.proj[4] = -rsp.proj[4];
            rsp.proj[8] = -rsp.proj[8], rsp.proj[12] = -rsp.proj[12];
        }
        if (eye.on && !rsp.dry && !rsp.host) {
            eye_projection(!(flags & G_MTX_LOAD), m);
        }
        rsp.projRec = rec;
    } else {
        float *top = rsp.mvStack[rsp.mvDepth];
        if (flags & G_MTX_LOAD) {
            memcpy(r, m, sizeof(m));
        } else {
            mat_mul(r, m, top);
        }
        if ((flags & G_MTX_PUSH) && rsp.mvDepth < STACK_DEPTH - 1) {
            rsp.mvDepth++;
        }
        memcpy(rsp.mvStack[rsp.mvDepth], r, sizeof(r));
        rsp.mvRec[rsp.mvDepth] = rec;
    }
    rsp.mvpValid = 0;
    if (gfxInterpMode == 2 && gfx_interp_track != 0 && !(flags & G_MTX_PROJECTION)) {
        u32 lkey = gfx_interp_mix(rsp.pathHash, 0);
        if (gfx_interp_mix(lkey, next_use(rsp.pc)) == gfx_interp_track) {
            const float *mv = rsp.mvStack[rsp.mvDepth];
            const float *pj = rsp.proj;
            float c[4];
            int k;

            for (k = 0; k < 4; k++) {
                c[k] = mv[12] * pj[k] + mv[13] * pj[4 + k] + mv[14] * pj[8 + k] + mv[15] * pj[12 + k];
            }
            float len = sqrtf(mv[0] * mv[0] + mv[1] * mv[1] + mv[2] * mv[2]);
            float tip[4];

            /* A point 10 units along the model's x axis shows the turn on the screen. */
            for (k = 0; k < 4; k++) {
                tip[k] = (mv[12] + 10.0f * mv[0] / len) * pj[k] + (mv[13] + 10.0f * mv[1] / len) * pj[4 + k]
                         + (mv[14] + 10.0f * mv[2] / len) * pj[8 + k] + mv[15] * pj[12 + k];
            }
            gfx_log("track t=%.3f world %.2f %.2f %.2f screen %.2f %.2f tip %.2f %.2f", gfx_interp_time(), mv[12], mv[13],
                    mv[14], rsp.vpTrans[0] + c[0] / c[3] * rsp.vpScale[0], rsp.vpTrans[1] - c[1] / c[3] * rsp.vpScale[1],
                    rsp.vpTrans[0] + tip[0] / tip[3] * rsp.vpScale[0], rsp.vpTrans[1] - tip[1] / tip[3] * rsp.vpScale[1]);
        }
    }
}

static const float *current_mvp(void) {
    if (!rsp.mvpValid) {
        mat_mul(rsp.mvp, rsp.mvStack[rsp.mvDepth], rsp.proj);
        rsp.mvpValid = 1;
    }
    return rsp.mvp;
}

/* True when what the game draws now is the 3D view over the whole screen width: a perspective projection (its
   w comes from the position, not 1) and a viewport that spans the screen from its left to its right edge. Only then
   does a wider frame show more of the world. Some objects load the camera with the projection. Their w then can
   come from x and y as well as z. */
static int view_is_wide(void) {
    float left = rsp.vpTrans[0] - rsp.vpScale[0];
    float right = rsp.vpTrans[0] + rsp.vpScale[0];

    return wideK > 1.0f && (rsp.proj[3] != 0.0f || rsp.proj[7] != 0.0f || rsp.proj[11] != 0.0f) && left <= 0.5f
           && right >= SCREEN_W - 0.5f;
}

/* ---- Vertices. */

/* The fog amount for a vertex in clip space, from 0 to 1. */
static float fog_amount(const GfxVertex *v) {
    float f;

    if (gfxLayer.on && gfxLayer.noFog) {
        return 0.0f;
    }
    if (v->w < 0.0f) {
        return 1.0f;
    }
    f = v->w != 0.0f ? (v->z / v->w) * rsp.fogMul + rsp.fogOff : 0.0f;
    f = f < 0.0f ? 0.0f : f > 255.0f ? 255.0f : f;
    return f / 255.0f;
}

static void load_vertices(u32 addr, int n, int v0) {
    const u8 *p = gfx_mem(seg_addr(addr), (u32)n * 16);
    const float *m = current_mvp();
    const float *mv = rsp.mvStack[rsp.mvDepth];
    u32 gm = gfxRdp.geometryMode;
    /* The viewport maps clip space to the N64's screen; these factors map it on to OpenGL's clip space for a
       320x240 screen, y up. */
    float kx = rsp.vpScale[0] / (SCREEN_W / 2);
    float ox = rsp.vpTrans[0] / (SCREEN_W / 2) - 1.0f;
    float ky = rsp.vpScale[1] / (SCREEN_H / 2);
    float oy = 1.0f - rsp.vpTrans[1] / (SCREEN_H / 2);
    int wide = view_is_wide();
    /* The clip codes (for G_CULLDL) cover the wider view. */
    float reach = wide ? wideK : 1.0f;
    /* g64coopdx: the fade and the star wipe (gfx_hud_side 2) cover the whole frame: their 4:3 picture is stretched
       over it. */
    float narrow = hudSide == 2 ? 1.0f : wideK;
    int i;

    if (p == NULL || rsp.host) {
        return;
    }
    if (scenePending) {
        scenePending = 0;
        gfxScene.vpScale[0] = rsp.vpScale[0];
        gfxScene.vpScale[1] = rsp.vpScale[1];
        gfxScene.vpTrans[0] = rsp.vpTrans[0];
        gfxScene.vpTrans[1] = rsp.vpTrans[1];
    }
    for (i = 0; i < n && v0 + i < NUM_VERTICES; i++, p += 16) {
        RspVertex *rv = &rsp.vtx[v0 + i];
        GfxVertex *v = &rv->v;
        float x = s16_at(p);
        float y = s16_at(p + 2);
        float z = s16_at(p + 4);
        float s = s16_at(p + 8);
        float t = s16_at(p + 10);
        float cx = x * m[0] + y * m[4] + z * m[8] + m[12];
        float cy = x * m[1] + y * m[5] + z * m[9] + m[13];
        float cz = x * m[2] + y * m[6] + z * m[10] + m[14];
        float cw = x * m[3] + y * m[7] + z * m[11] + m[15];

        rv->clip = (cx < -cw * reach ? 1 : 0) | (cx > cw * reach ? 2 : 0) | (cy < -cw ? 4 : 0) | (cy > cw ? 8 : 0)
                   | (cz > cw ? 16 : 0) | (cw < 0 ? 32 : 0);
        rv->wide = (u8)(wide || hudSide == 2);
        if (rsp.dry) {
            continue;
        }
        v->x = (cx * kx + cw * ox) / narrow;
        v->y = cy * ky + cw * oy;
        v->z = cz;
        v->w = cw;
        v->s = s * rsp.texScale[0] / 32.0f;
        v->t = t * rsp.texScale[1] / 32.0f;
        v->snow = v->ice = v->wx = v->wz = 0.0f;
        rv->world[0] = x * mv[0] + y * mv[4] + z * mv[8] + mv[12];
        rv->world[1] = x * mv[1] + y * mv[5] + z * mv[9] + mv[13];
        rv->world[2] = x * mv[2] + y * mv[6] + z * mv[10] + mv[14];
        if (gm & GM_LIGHTING) {
            /* The normal in eye space, then the ambient light plus each directional light. */
            float nx = (s8)p[12];
            float ny = (s8)p[13];
            float nz = (s8)p[14];
            float tx = nx * mv[0] + ny * mv[4] + nz * mv[8];
            float ty = nx * mv[1] + ny * mv[5] + nz * mv[9];
            float tz = nx * mv[2] + ny * mv[6] + nz * mv[10];
            float len = sqrtf(tx * tx + ty * ty + tz * tz);
            const Light *amb = &rsp.lights[rsp.numLights];
            float r = amb->r;
            float g = amb->g;
            float b = amb->b;
            int k;

            if (len > 0.0f) {
                tx /= len;
                ty /= len;
                tz /= len;
            }
            for (k = 0; k < rsp.numLights; k++) {
                const Light *l = &rsp.lights[k];
                float d = tx * l->x + ty * l->y + tz * l->z;
                if (d > 0.0f) {
                    r += l->r * d;
                    g += l->g * d;
                    b += l->b * d;
                }
            }
            v->r = r < 1.0f ? r : 1.0f;
            v->g = g < 1.0f ? g : 1.0f;
            v->b = b < 1.0f ? b : 1.0f;
            if (gm & GM_TEXGEN) {
                /* The texture coordinates follow the normal, as for a reflection map: 0 to 1 across the sphere,
                   times the G_TEXTURE scale in units of 1/1024 texel. */
                float gs = tx * rsp.lookAt[0][0] + ty * rsp.lookAt[0][1] + tz * rsp.lookAt[0][2];
                float gt = tx * rsp.lookAt[1][0] + ty * rsp.lookAt[1][1] + tz * rsp.lookAt[1][2];
                if (gm & GM_TEXGEN_LINEAR) {
                    gs = acosf(-(gs < -1.0f ? -1.0f : gs > 1.0f ? 1.0f : gs)) / 3.14159265f;
                    gt = acosf(-(gt < -1.0f ? -1.0f : gt > 1.0f ? 1.0f : gt)) / 3.14159265f;
                } else {
                    gs = gs * 0.5f + 0.5f;
                    gt = gt * 0.5f + 0.5f;
                }
                v->s = gs * rsp.texScale[0] * 1024.0f;
                v->t = gt * rsp.texScale[1] * 1024.0f;
            }
        } else {
            v->r = p[12] / 255.0f;
            v->g = p[13] / 255.0f;
            v->b = p[14] / 255.0f;
        }
        if (rsp.tinted) {
            v->r *= rsp.tint[0];
            v->g *= rsp.tint[1];
            v->b *= rsp.tint[2];
        }
        v->a = p[15] / 255.0f;
        if (gm & GM_FOG) {
            /* The RSP puts the fog amount in the shade alpha. */
            v->a = fog_amount(v);
        }
    }
}

static void modify_vertex(int i, u32 where, u32 val) {
    GfxVertex *v;

    if (i >= NUM_VERTICES) {
        return;
    }
    v = &rsp.vtx[i].v;
    if (where == 0x10) {
        v->r = (val >> 24) / 255.0f;
        v->g = ((val >> 16) & 0xFF) / 255.0f;
        v->b = ((val >> 8) & 0xFF) / 255.0f;
        v->a = (val & 0xFF) / 255.0f;
    } else if (where == 0x14) {
        v->s = (s16)(val >> 16) / 32.0f;
        v->t = (s16)(val & 0xFFFF) / 32.0f;
    }
}

/* G_CULLDL: true when every vertex in the range is outside the same side of the view volume. */
static int cull_vertices(int first, int last) {
    u8 all = 0x3F;
    int i;

    for (i = first; i <= last && i < NUM_VERTICES; i++) {
        all &= rsp.vtx[i].clip;
    }
    return all != 0;
}

/* Clips a triangle against the near plane (z >= -w) as the RSP does: a new vertex's attributes are linear in clip
   space, and its fog amount comes from its own depth. OpenGL would clip too, but it computes a new vertex's
   screen-linear attributes for screen-space interpolation across the whole triangle, which has no meaning when a
   vertex is behind the eye. Returns the number of vertices of the clipped polygon (0, 3 or 4). */
static int clip_near(const GfxVertex *in, GfxVertex *out) {
    int n = 0;
    int i;
    int k;

    for (i = 0; i < 3; i++) {
        const GfxVertex *a = &in[i];
        const GfxVertex *b = &in[(i + 1) % 3];
        float da = a->z + a->w;
        float db = b->z + b->w;

        if (da >= 0.0f) {
            out[n++] = *a;
        }
        if ((da >= 0.0f) != (db >= 0.0f)) {
            const float *fa = &a->x;
            const float *fb = &b->x;
            float *fo = &out[n++].x;
            float t = da / (da - db);
            for (k = 0; k < (int)(sizeof(GfxVertex) / sizeof(float)); k++) {
                fo[k] = fa[k] + (fb[k] - fa[k]) * t;
            }
            if (gfxRdp.geometryMode & GM_FOG) {
                out[n - 1].a = fog_amount(&out[n - 1]);
            }
        }
    }
    return n;
}

/* g64coopdx: the Forge's back sides (gfx_set_back_faces). */
static int backFaces;

void gfx_set_back_faces(int on) {
    backFaces = on != 0;
}

void gfx_set_mirror(int on) {
    mirror = on != 0;
}

/* g64coopdx: a start screen bar's outline. The triangle is drawn four times in black below the bar, one N64 point
   to the left, the right, up and down, as the bars' texts are outlined (g64title.c). Clip space spans the 320 by 240
   points of the screen, and the view's widening divides x. */
static void outline_copies(const GfxVertex *poly, int n, int wide) {
    static const float dir[4][2] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}};
    static const int corner[6] = {0, 1, 2, 0, 2, 3};
    GfxVertex v[24];
    int count = 0;
    int d;
    int k;

    for (d = 0; d < 4; d++) {
        float dx = dir[d][0] * 2.0f / SCREEN_W / wideK;
        float dy = dir[d][1] * 2.0f / SCREEN_H;
        for (k = 0; k < (n == 4 ? 6 : 3); k++) {
            v[count] = poly[corner[k]];
            v[count].x += dx * v[count].w;
            v[count].y += dy * v[count].w;
            count++;
        }
    }
    gfx_render_outline(1);
    if (gfx_prepare(GFX_PRIM_TRIANGLE, 0, NULL, NULL, wide)) {
        gfx_add_vertices(v, count);
    }
    gfx_render_outline(0);
}

/* g64coopdx: the custom option CHRISTMAS (G_NOOP 8). Snow lies on a triangle that faces up: all of it on a flat
   one, none on one steeper than about 55 degrees. A triangle's front is the side its corners run around
   counterclockwise. Iced water is every triangle of a water's surface. */
#define SNOW_FROM 0.55f
#define SNOW_FULL 0.8f
static void winter_triangle(GfxVertex *tri, const float *a, const float *b, const float *c) {
    float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
    float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
    float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    float up = len > 0.0f ? ny / len : 0.0f;
    float snow = up <= SNOW_FROM ? 0.0f : up >= SNOW_FULL ? 1.0f : (up - SNOW_FROM) / (SNOW_FULL - SNOW_FROM);
    const float *w[3] = {a, b, c};
    int k;

    for (k = 0; k < 3; k++) {
        tri[k].snow = rsp.winter == 1 ? snow : 0.0f;
        tri[k].ice = rsp.winter == 2 ? 1.0f : 0.0f;
        tri[k].wx = w[k][0];
        tri[k].wz = w[k][2];
    }
}

static void triangle(int i0, int i1, int i2) {
    const GfxVertex *a;
    int back = 0;
    u32 cull = gfxRdp.geometryMode & (GM_CULL_FRONT | GM_CULL_BACK);
    GfxVertex tri[3];
    GfxVertex clipped[6];
    GfxVertex *poly = tri;

    /* g64coopdx: a model swap draws in this glove's or ball's place (G_NOOP 6). */
    if (rsp.modelSkip) {
        return;
    }
    int n = 3;

    if (i0 >= NUM_VERTICES || i1 >= NUM_VERTICES || i2 >= NUM_VERTICES) {
        return;
    }
    a = &rsp.vtx[i0].v;
    tri[0] = *a;
    tri[1] = rsp.vtx[i1].v;
    tri[2] = rsp.vtx[i2].v;
    if (!(gfxRdp.geometryMode & GM_SMOOTH)) {
        /* Flat shading: the first vertex's colour for the whole triangle. */
        tri[1].r = tri[2].r = a->r;
        tri[1].g = tri[2].g = a->g;
        tri[1].b = tri[2].b = a->b;
    }
    if (rsp.winter) {
        winter_triangle(tri, rsp.vtx[i0].world, rsp.vtx[i1].world, rsp.vtx[i2].world);
    }
    if (tri[0].z + tri[0].w < 0.0f || tri[1].z + tri[1].w < 0.0f || tri[2].z + tri[2].w < 0.0f) {
        poly = clipped;
        n = clip_near(tri, clipped);
        if (n < 3) {
            return;
        }
    }
    /* Culling, in screen space after clipping. */
    if (cull && poly[0].w > 0.0f && poly[1].w > 0.0f && poly[2].w > 0.0f) {
        float ax = poly[0].x / poly[0].w;
        float ay = poly[0].y / poly[0].w;
        float area = (poly[1].x / poly[1].w - ax) * (poly[2].y / poly[2].w - ay)
                     - (poly[1].y / poly[1].w - ay) * (poly[2].x / poly[2].w - ax);
        /* A mirrored view turns each triangle's winding over. */
        if (rsp.mirrored) {
            area = -area;
        }
        if ((area < 0.0f && (cull & GM_CULL_BACK)) || (area > 0.0f && (cull & GM_CULL_FRONT))) {
            /* The Forge's back sides: a back face of a solid surface is drawn see-through, after the scene. */
            if (!backFaces || area >= 0.0f || !(gfxRdp.geometryMode & GM_ZBUFFER) || gfxLayer.on) {
                return;
            }
            back = 1;
        }
    }
    if (rsp.outline) {
        outline_copies(poly, n, rsp.vtx[i0].wide);
    }
    if (back) {
        gfx_render_back(1);
    }
    if (gfx_prepare(GFX_PRIM_TRIANGLE, 0, NULL, NULL, rsp.vtx[i0].wide)) {
        gfx_add_vertices(poly, 3);
        if (n == 4) {
            /* The second half of a quadrilateral: vertices 0, 2 and 3. */
            poly[4] = poly[0];
            poly[5] = poly[2];
            gfx_add_vertices(poly + 3, 3);
        }
    }
    if (back) {
        gfx_render_back(0);
    }
}

/* ---- Rectangles. Coordinates are N64 screen pixels. */

static void screen_vertex(GfxVertex *v, float x, float y, float z, float s, float t, const float *shade) {
    v->x = (x / (SCREEN_W / 2) - 1.0f) / wideK;
    v->y = 1.0f - y / (SCREEN_H / 2);
    v->z = z;
    v->w = 1.0f;
    v->snow = v->ice = v->wx = v->wz = 0.0f;
    if (eye.on && screenMap != SCREEN_EYE) {
        /* g64coopdx: the corner in the eye's clip space (gfx_dl_set_eye). The panel keeps the depth; a backdrop lies
           far away along the way the game's own view would show it, and keeps its depth too. */
        float n[4] = {x / (SCREEN_W / 2) - 1.0f, 1.0f - y / (SCREEN_H / 2), z, 1.0f};
        float c[4];
        const float *m = eye.e.panel;
        int k;

        if (screenMap == SCREEN_SKY) {
            m = eye.e.sky;
            n[2] = 1.0f;
        }
        for (k = 0; k < 4; k++) {
            c[k] = m[k] * n[0] + m[4 + k] * n[1] + m[8 + k] * n[2] + m[12 + k] * n[3];
        }
        v->x = c[0];
        v->y = c[1];
        v->w = c[3];
        z = z < -0.9999f ? -0.9999f : z > 0.9999f ? 0.9999f : z;
        v->z = screenMap == SCREEN_SKY ? z * c[3] : c[2];
    }
    v->r = shade[0];
    v->g = shade[1];
    v->b = shade[2];
    v->a = shade[3];
    v->s = s;
    v->t = t;
}

/* Two triangles. st holds the texture coordinates at the corners (x0, y0), (x1, y0), (x1, y1), (x0, y1). */
static void quad(float x0, float y0, float x1, float y1, float z, const float st[4][2], const float *shade) {
    GfxVertex v[6];

    screen_vertex(&v[0], x0, y0, z, st[0][0], st[0][1], shade);
    screen_vertex(&v[1], x1, y0, z, st[1][0], st[1][1], shade);
    screen_vertex(&v[2], x1, y1, z, st[2][0], st[2][1], shade);
    v[3] = v[0];
    v[4] = v[2];
    screen_vertex(&v[5], x0, y1, z, st[3][0], st[3][1], shade);
    gfx_add_vertices(v, 6);
}

/* A rectangle's depth in clip space: the primitive depth with G_ZS_PRIM, otherwise the nearest. The game computes
   a 3D sprite's primitive depth as (z_ndc * 511 + 511) * 32 (PrintSprite), so z_ndc is the depth / 16352 - 1. A
   divisor of 16384 puts a sprite nearer than its place: a sprite 500 units away then shows through a wall up to 20 units in front of it. */
static float rect_depth(void) {
    if (gfxRdp.otherL & RM_ZS_PRIM) {
        return gfxRdp.primDepth / 16352.0f - 1.0f;
    }
    return -1.0f;
}

/* A rectangle that spans the whole screen width (a fade, a bar, a backdrop) is stretched to the whole widened
   frame. Returns 1 when it was. */
static int stretch_to_frame(float *x0, float *x1) {
    float extra = (wideK - 1.0f) * (SCREEN_W / 2);

    if (wideK > 1.0f && *x0 <= 0.0f && *x1 >= SCREEN_W) {
        *x0 -= extra;
        *x1 += extra;
        return 1;
    }
    return 0;
}

/* g64coopdx: a HUD part on a side of the screen (gfx_hud_side) moves to that edge of the widened frame. Returns 1
   when it moved. */
static int hud_to_edge(float *x0, float *x1) {
    float shift = hudSide * (wideK - 1.0f) * (SCREEN_W / 2);

    if ((hudSide != -1 && hudSide != 1) || wideK <= 1.0f) {
        return 0;
    }
    *x0 += shift;
    *x1 += shift;
    return 1;
}

static int is_framebuffer(u32 addr) {
    addr &= 0x1FFFFFFF;
    return (rsp.cfb[0] && addr == (rsp.cfb[0] & 0x1FFFFFFF)) || (rsp.cfb[1] && addr == (rsp.cfb[1] & 0x1FFFFFFF));
}

static void fill_rect(float ulx, float uly, float lrx, float lry) {
    static const float noTex[4][2];
    static const float noShade[4];

    if (CYCLE_TYPE(gfxRdp.otherH) == CYC_FILL) {
        u32 c = gfxRdp.fillColor >> 16;
        float col[4];
        int depth;

        /* Fill mode includes the lower right edge. */
        lrx += 1.0f;
        lry += 1.0f;
        /* A fill of anything but a frame buffer clears the depth buffer. Without the frame buffers' addresses,
           the depth buffer's clear value (G_MAXFBZ) tells. */
        if (rsp.cfb[0] || rsp.cfb[1]) {
            depth = !is_framebuffer(rsp.colorImage);
        } else {
            depth = gfxRdp.fillColor == 0xFFFCFFFCu;
        }
        if (depth) {
            gfx_clear_depth();
            return;
        }
        col[0] = ((c >> 11) & 0x1F) / 31.0f;
        col[1] = ((c >> 6) & 0x1F) / 31.0f;
        col[2] = ((c >> 1) & 0x1F) / 31.0f;
        col[3] = 1.0f;
        if (ulx <= 0 && uly <= 0 && lrx >= SCREEN_W && lry >= SCREEN_H && gfxRdp.scissor[0] == 0
            && gfxRdp.scissor[1] == 0 && gfxRdp.scissor[2] >= SCREEN_W * 4 && gfxRdp.scissor[3] >= SCREEN_H * 4) {
            gfx_clear_color(col);
            return;
        }
        {
            int wide = hud_to_edge(&ulx, &lrx) || stretch_to_frame(&ulx, &lrx);

            screenMap = screen_map_for(ulx, uly, lrx, lry);
            if (gfx_prepare(GFX_PRIM_FILL, 0, NULL, NULL, wide)) {
                quad(ulx, uly, lrx, lry, -1.0f, noTex, col);
            }
            screenMap = SCREEN_PANEL;
        }
        return;
    }
    /* In 1-cycle and 2-cycle mode the RDP leaves out the lower right edge. Here it is included, as the browser
       port's renderer does: a full-screen fade then covers the last row and column too. */
    {
        float x1 = lrx + 1.0f;
        int wide = !(gfxRdp.otherL & RM_ZS_PRIM) ? hud_to_edge(&ulx, &x1) || stretch_to_frame(&ulx, &x1) : view_is_wide();

        screenMap = screen_map_for(ulx, uly, x1, lry + 1.0f);
        if (gfx_prepare(GFX_PRIM_RECT, 0, NULL, NULL, wide)) {
            quad(ulx, uly, x1, lry + 1.0f, rect_depth(), noTex, noShade);
        }
        screenMap = SCREEN_PANEL;
    }
}

/* G_TEXRECT and G_TEXRECTFLIP; h1 and h2 are the two words that follow (s and t; dsdx and dtdy). */
static void tex_rect(u32 w0, u32 w1, u32 h1, u32 h2, int flip) {
    static const float noShade[4];
    float lrx = ((w0 >> 12) & 0xFFF) / 4.0f;
    float lry = (w0 & 0xFFF) / 4.0f;
    int tile = (w1 >> 24) & 7;
    float ulx = ((w1 >> 12) & 0xFFF) / 4.0f;
    float uly = (w1 & 0xFFF) / 4.0f;
    float s = (s16)(h1 >> 16) / 32.0f;
    float t = (s16)(h1 & 0xFFFF) / 32.0f;
    float dsdx = (s16)(h2 >> 16) / 1024.0f;
    float dtdy = (s16)(h2 & 0xFFFF) / 1024.0f;
    float st[4][2];
    float ds;
    float dt;
    float rectZ = 0.0f;
    int haveZ = 0;
    int wide = 0;

    if (CYCLE_TYPE(gfxRdp.otherH) == CYC_COPY) {
        /* Copy mode steps four texels per dsdx unit and includes the lower right edge. */
        dsdx /= 4.0f;
        lrx += 1.0f;
        lry += 1.0f;
    }
    if (lrx <= ulx || lry <= uly) {
        return;
    }
    if (gfxInterpMode) {
        /* The rectangle is named by the texture it shows and the part of it (s, t and their steps). */
        GfxTexDesc desc;
        GfxSampler samp;

        if (gfx_tex_describe_tile(tile, &desc, &samp)) {
            const GfxTile *tl = &gfxRdp.tiles[tile];
            u32 key = gfx_interp_mix(gfx_interp_mix(gfx_interp_mix(desc.addr, desc.stride), h1), h2);
            float rc[4];
            GfxRectView view;
            const GfxRectView *v3d = NULL;

            key = gfx_interp_mix(gfx_interp_mix(key, tl->uls | tl->ult << 12), tl->lrs | tl->lrt << 12);
            key = gfx_interp_mix(key, desc.fmt | desc.siz << 4 | flip << 8);
            rc[0] = ulx, rc[1] = uly, rc[2] = lrx, rc[3] = lry;
            if (gfxRdp.otherL & RM_ZS_PRIM) {
                /* A 3D sprite: the game placed it with the latest camera. */
                memcpy(view.vp, rsp.gameProj, sizeof(view.vp));
                view.vpScale[0] = rsp.vpScale[0], view.vpScale[1] = rsp.vpScale[1];
                view.vpTrans[0] = rsp.vpTrans[0], view.vpTrans[1] = rsp.vpTrans[1];
                view.z = rect_depth();
                v3d = &view;
            }
            if (gfxInterpMode == 1) {
                gfx_interp_record_rect(key, gfx_interp_mix(desc.addr, desc.stride), rc, v3d);
            } else if (gfx_interp_draw_rect(key, rc, v3d, &rectZ)) {
                haveZ = 1;
            }
            ulx = rc[0], uly = rc[1], lrx = rc[2], lry = rc[3];
        }
    }
    if (rsp.host) {
        /* The host draws it as two triangles at this depth: the primitive depth, or near the front. */
        gfx_host_texrect(ulx, uly, lrx, lry, haveZ ? rectZ : (gfxRdp.otherL & RM_ZS_PRIM) ? rect_depth() : -0.99f, tile,
                         s, t, dsdx, dtdy, flip);
        return;
    }
    if (rsp.dry) {
        return;
    }
    /* g64coopdx: in an eye's picture a 3D sprite moves into the eye; other rectangles go on the panel. */
    if (eye.on) {
        float rc[4] = {ulx, uly, lrx, lry};

        screenMap = screen_map_for(ulx, uly, lrx, lry);
        if ((gfxRdp.otherL & RM_ZS_PRIM) && rsp.eyeKind == EYE_SCENE) {
            if (!sprite_to_eye(rc, haveZ ? rectZ : rect_depth(), &rectZ)) {
                return;
            }
            haveZ = 1;
            screenMap = SCREEN_EYE;
            /* The texture keeps its texels: the steps follow the new size. */
            if (!flip) {
                dsdx *= (lrx - ulx) / (rc[2] - rc[0]);
                dtdy *= (lry - uly) / (rc[3] - rc[1]);
            } else {
                dsdx *= (lry - uly) / (rc[3] - rc[1]);
                dtdy *= (lrx - ulx) / (rc[2] - rc[0]);
            }
            ulx = rc[0], uly = rc[1], lrx = rc[2], lry = rc[3];
        }
    }
    /* A 3D sprite lies in the widened view. A HUD part on a side of the screen moves to that edge of the frame.
       Other rectangles stay in the 4:3 area. */
    if (gfxRdp.otherL & RM_ZS_PRIM) {
        wide = view_is_wide();
    } else if (!eye.on) {
        wide = hud_to_edge(&ulx, &lrx);
    }
    if (!gfx_prepare(GFX_PRIM_TEXRECT, tile, NULL, NULL, wide)) {
        screenMap = SCREEN_PANEL;
        return;
    }
    if (!flip) {
        ds = (lrx - ulx) * dsdx;
        dt = (lry - uly) * dtdy;
        st[0][0] = s, st[0][1] = t;
        st[1][0] = s + ds, st[1][1] = t;
        st[2][0] = s + ds, st[2][1] = t + dt;
        st[3][0] = s, st[3][1] = t + dt;
    } else {
        /* s runs down the screen and t across it. */
        ds = (lry - uly) * dsdx;
        dt = (lrx - ulx) * dtdy;
        st[0][0] = s, st[0][1] = t;
        st[1][0] = s, st[1][1] = t + dt;
        st[2][0] = s + ds, st[2][1] = t + dt;
        st[3][0] = s + ds, st[3][1] = t;
    }
    quad(ulx, uly, lrx, lry, haveZ ? rectZ : rect_depth(), st, noShade);
    screenMap = SCREEN_PANEL;
}

/* g64coopdx: a point of a backdrop on the sky's cylinder, in the eye's clip space. The math is vrview.c's
   g64_vr_sky_direction. */
static void sky_vertex(GfxVertex *v, float x, float y, float s, float t, const float *shade) {
    const float *m = eye.e.skyYaw;
    float yaw = (x - SCREEN_W / 2) / eye.e.skyPerRad;
    float up = atanf((1.0f - y / (SCREEN_H / 2)) * tanf(eye.e.gameFov * 3.14159265f / 360.0f)) + eye.e.skyPitch;
    float d[3];
    float c[4];
    int k;

    up = up > 1.55f ? 1.55f : up < -1.55f ? -1.55f : up;
    d[0] = sinf(yaw) * cosf(up);
    d[1] = sinf(up);
    d[2] = -cosf(yaw) * cosf(up);
    for (k = 0; k < 4; k++) {
        c[k] = m[k] * d[0] + m[4 + k] * d[1] + m[8 + k] * d[2];
    }
    v->x = c[0];
    v->y = c[1];
    v->w = c[3];
    /* Far away, as the backdrop's depth on the screen: the nearest depth, which the game's backdrops have. */
    v->z = -0.9999f * c[3];
    v->snow = v->ice = v->wx = v->wz = 0.0f;
    v->r = shade[0];
    v->g = shade[1];
    v->b = shade[2];
    v->a = shade[3];
    v->s = s;
    v->t = t;
}

/* g64coopdx: the part xa to xb of a backdrop drawn at x0, y0 to x1, y1, on the sky's cylinder, in small pieces: a
   piece's straight edges stay close to the cylinder. st as for quad. */
static void sky_strip(float x0, float y0, float x1, float y1, float xa, float xb, const float st[4][2],
                      const float *shade) {
    int cols = (int)ceilf((xb - xa) / (eye.e.skyPerRad * 0.08f));
    const int rows = 6;
    int i;
    int j;

    if (xb <= xa || x1 == x0 || y1 == y0) {
        return;
    }
    cols = cols < 1 ? 1 : cols > 256 ? 256 : cols;
    for (i = 0; i < cols; i++) {
        float xs[2];
        float us[2];

        xs[0] = xa + (xb - xa) * i / cols;
        xs[1] = xa + (xb - xa) * (i + 1) / cols;
        us[0] = (xs[0] - x0) / (x1 - x0);
        us[1] = (xs[1] - x0) / (x1 - x0);
        for (j = 0; j < rows; j++) {
            float vs[2] = {(float)j / rows, (float)(j + 1) / rows};
            GfxVertex q[4];
            GfxVertex tri[6];
            int k;

            for (k = 0; k < 4; k++) {
                float u = us[k == 1 || k == 2];
                float w = vs[k >= 2];
                /* st's corners: (x0, y0), (x1, y0), (x1, y1), (x0, y1). */
                float s = (st[0][0] + (st[1][0] - st[0][0]) * u) * (1.0f - w) + (st[3][0] + (st[2][0] - st[3][0]) * u) * w;
                float t = (st[0][1] + (st[1][1] - st[0][1]) * u) * (1.0f - w) + (st[3][1] + (st[2][1] - st[3][1]) * u) * w;
                sky_vertex(&q[k], xs[k == 1 || k == 2], y0 + (y1 - y0) * w, s, t, shade);
            }
            tri[0] = q[0];
            tri[1] = q[1];
            tri[2] = q[2];
            tri[3] = q[0];
            tri[4] = q[2];
            tri[5] = q[3];
            gfx_add_vertices(tri, 6);
        }
    }
}

/* g64coopdx: a backdrop on the sky's cylinder. One as wide as the wrapping backdrop (skyPeriod) is repeated all round,
   once for each of its places in a turn; any other is drawn where the game put it. */
static void sky_cylinder(u32 addr, float x0, float y0, float x1, float y1, const float st[4][2], const float *shade) {
    float full = 2.0f * 3.14159265f * eye.e.skyPerRad;
    float from = SCREEN_W / 2 - full / 2;
    float period = eye.e.skyPeriod;
    float phase;
    float base;
    int i;

    if (period <= 0.0f || fabsf((x1 - x0) - period) > 1.0f || full < period) {
        sky_strip(x0, y0, x1, y1, x0, x1, st, shade);
        return;
    }
    phase = fmodf(x0 - from, period);
    if (phase < 0.0f) {
        phase += period;
    }
    for (i = 0; i < skySeenCount; i++) {
        float d = fabsf(skySeen[i].phase - phase);
        if (skySeen[i].addr == addr && (d < 0.5f || d > period - 0.5f)) {
            return;
        }
    }
    if (skySeenCount < SKY_SEEN_MAX) {
        skySeen[skySeenCount].addr = addr;
        skySeen[skySeenCount].phase = phase;
        skySeenCount++;
    }
    /* The copies from the turn's start (behind, to the left) to its end (behind, to the right), each cut at the ends:
       one whole turn, without overlap. */
    for (base = from + phase - period; base < from + full; base += period) {
        float a = base < from ? from : base;
        float b = base + period > from + full ? from + full : base + period;
        sky_strip(base, y0, base + period, y1, a, b, st, shade);
    }
}

/* ---- Sprite2D microcode (backdrops). The microcode loads the image in strips and draws a texture rectangle for
   each, with the RDP state the game set up. Here the whole image is one texture. */

static void sprite_draw(u32 w1) {
    static const float noShade[4];
    const u8 *p = rsp.sprite ? gfx_mem(rsp.sprite, 20) : NULL;
    GfxTexDesc desc;
    GfxSampler samp;
    u32 src;
    u32 tlut;
    int stride;
    int width;
    int height;
    int fmt;
    int siz;
    int offS;
    int offT;
    float x0;
    float y0;
    float x1;
    float y1;
    float st[4][2];
    float s0;
    float s1;
    float t0;
    float t1;
    int wide;
    int i;

    if (p == NULL) {
        return;
    }
    src = seg_addr(u32_at(p));
    tlut = seg_addr(u32_at(p + 4));
    stride = s16_at(p + 8);
    width = s16_at(p + 10);
    height = s16_at(p + 12);
    fmt = p[14] & 7;
    siz = p[15] & 3;
    offS = s16_at(p + 16);
    offT = s16_at(p + 18);
    if (width <= 0 || height <= 0 || stride <= 0 || src == 0) {
        return;
    }
    memset(&desc, 0, sizeof(desc));
    desc.fmt = fmt;
    desc.siz = siz;
    desc.width = width > 1024 ? 1024 : width;
    desc.height = height > 1024 ? 1024 : height;
    /* Bytes per row and the sub-image's first texel; a 4-bit texel is half a byte. */
    desc.stride = siz == SIZ_4B ? (u32)stride / 2 : (u32)stride << (siz - 1);
    desc.addr = src + desc.stride * offT + (siz == SIZ_4B ? offS / 2 : offS << (siz - 1));
    if (siz <= SIZ_8B && TEX_LUT(gfxRdp.otherH) != 0 && tlut != 0) {
        desc.fmt = FMT_CI;
        desc.palType = TEX_LUT(gfxRdp.otherH);
        for (i = 0; i < (siz == SIZ_4B ? 1 : 16); i++) {
            desc.pal[i] = tlut + i * 32;
        }
    }
    gfx_tex_clamp_sampler(&samp, desc.width, desc.height);

    /* The position is in quarter pixels; the scale is texels per pixel in 1/1024 units. */
    x0 = (s16)(w1 >> 16) / 4.0f;
    y0 = (s16)(w1 & 0xFFFF) / 4.0f;
    x1 = x0 + width / rsp.spriteScale[0];
    y1 = y0 + height / rsp.spriteScale[1];
    s0 = rsp.spriteFlip[0] ? width - 1 : 0;
    s1 = rsp.spriteFlip[0] ? -1 : width;
    t0 = rsp.spriteFlip[1] ? height - 1 : 0;
    t1 = rsp.spriteFlip[1] ? -1 : height;
    st[0][0] = s0, st[0][1] = t0;
    st[1][0] = s1, st[1][1] = t0;
    st[2][0] = s1, st[2][1] = t1;
    st[3][0] = s0, st[3][1] = t1;
    if (gfxInterpMode) {
        /* A backdrop is named by its image and its place in it. */
        u32 key = gfx_interp_mix(gfx_interp_mix(desc.addr, desc.stride), desc.width | desc.height << 16);
        float rc[4];

        key = gfx_interp_mix(key, desc.fmt | desc.siz << 4 | rsp.spriteFlip[0] << 8 | rsp.spriteFlip[1] << 9);
        rc[0] = x0, rc[1] = y0, rc[2] = x1, rc[3] = y1;
        if (gfxInterpMode == 1) {
            gfx_interp_record_rect(key, gfx_interp_mix(desc.addr, desc.stride), rc, NULL);
        } else {
            gfx_interp_draw_rect(key, rc, NULL, NULL);
            x0 = rc[0], y0 = rc[1], x1 = rc[2], y1 = rc[3];
        }
    }
    /* g64coopdx: a mirrored view (gfx_set_mirror) flips the backdrop too: its place about the picture's middle and
       its image. The sky then turns the way the level does. */
    if (mirror && !eye.on) {
        float a = SCREEN_W - x1;
        x1 = SCREEN_W - x0;
        x0 = a;
        for (i = 0; i < 4; i++)
            st[i][0] = st[i][0] == s0 ? s1 : s0;
    }
    /* g64coopdx: a widened frame shows the backdrop beyond the 4:3 area's sides, at its own scale. A sky repeats
       across the screen (Backdrop's wrap): the game draws the image once more where one copy leaves a gap in the 4:3
       area. A copy that reaches the area's left or right edge has no other copy beyond that edge. Here more whole
       copies continue it out to the frame's edge. A backdrop that doesn't repeat (a picture, marked with
       gfx_hud_side 2) is stretched over the frame. */
    wide = wideK > 1.0f && !eye.on;
    if (wide && hudSide == 2) {
        stretch_to_frame(&x0, &x1);
    }
    screenMap = SCREEN_SKY;
    if (!rsp.dry && gfx_prepare(GFX_PRIM_TEXRECT, 0, &desc, &samp, wide)) {
        if (eye.on && eye.e.skyPerRad > 0.0f) {
            sky_cylinder(desc.addr, x0, y0, x1, y1, st, noShade);
        } else {
            quad(x0, y0, x1, y1, -1.0f, st, noShade);
        }
        if (wide && hudSide != 2) {
            float extra = (wideK - 1.0f) * (SCREEN_W / 2);
            float w = x1 - x0;
            float x;

            if (x0 <= 0.0f && w >= 1.0f) {
                for (x = x0 - w; x + w > -extra; x -= w) {
                    quad(x, y0, x + w, y1, -1.0f, st, noShade);
                }
            }
            if (x1 >= SCREEN_W && w >= 1.0f) {
                for (x = x1; x < SCREEN_W + extra; x += w) {
                    quad(x, y0, x + w, y1, -1.0f, st, noShade);
                }
            }
        }
    }
    screenMap = SCREEN_PANEL;
}

/* ---- Other RSP commands. */

static void move_mem(u32 index, u32 addr) {
    const u8 *p;

    addr = seg_addr(addr);
    if (index == G_MV_VIEWPORT) {
        if ((p = gfx_mem(addr, 16)) != NULL) {
            rsp.vpScale[0] = s16_at(p) / 4.0f;
            rsp.vpScale[1] = s16_at(p + 2) / 4.0f;
            rsp.vpTrans[0] = s16_at(p + 8) / 4.0f;
            rsp.vpTrans[1] = s16_at(p + 10) / 4.0f;
            if (gfxInterpMode) {
                gfx_interp_viewport(rsp.vpScale, rsp.vpTrans, gfxInterpMode == 1);
            }
        }
    } else if (index == G_MV_LOOKATX || index == G_MV_LOOKATY) {
        /* A LookAt direction: signed bytes at offset 8, like a light's. */
        if ((p = gfx_mem(addr, 16)) != NULL) {
            float *d = rsp.lookAt[index == G_MV_LOOKATY ? 1 : 0];
            d[0] = (s8)p[8] / 127.0f;
            d[1] = (s8)p[9] / 127.0f;
            d[2] = (s8)p[10] / 127.0f;
        }
    } else if (index >= G_MV_L0 && index <= G_MV_L7) {
        /* A Light: colour bytes, then a normalised direction as signed bytes at offset 8. */
        if ((p = gfx_mem(addr, 16)) != NULL) {
            Light *l = &rsp.lights[(index - G_MV_L0) >> 1];
            l->r = p[0] / 255.0f;
            l->g = p[1] / 255.0f;
            l->b = p[2] / 255.0f;
            l->x = (s8)p[8] / 127.0f;
            l->y = (s8)p[9] / 127.0f;
            l->z = (s8)p[10] / 127.0f;
        }
    }
}

static void move_word(u32 index, u32 offset, u32 data) {
    switch (index) {
        case G_MW_NUMLIGHT:
            /* (lights + 1) * 32 + 0x80000000 */
            rsp.numLights = (int)((data - 0x80000000u) >> 5) - 1;
            if (rsp.numLights < 0) {
                rsp.numLights = 0;
            }
            if (rsp.numLights > 7) {
                rsp.numLights = 7;
            }
            break;
        case G_MW_SEGMENT:
            rsp.segments[(offset >> 2) & 0xF] = phys_addr(data);
            rsp.segmentSet |= 1u << ((offset >> 2) & 0xF);
            break;
        case G_MW_FOG:
            rsp.fogMul = (s16)(data >> 16);
            rsp.fogOff = (s16)(data & 0xFFFF);
            break;
        case G_MW_LIGHTCOL:
            if ((offset & 7) == 0) {
                Light *l = &rsp.lights[(offset >> 5) & 7];
                l->r = (data >> 24) / 255.0f;
                l->g = ((data >> 16) & 0xFF) / 255.0f;
                l->b = ((data >> 8) & 0xFF) / 255.0f;
            }
            break;
        default:
            break;
    }
}

static void unpack_color(float *c, u32 w) {
    c[0] = (w >> 24) / 255.0f;
    c[1] = ((w >> 16) & 0xFF) / 255.0f;
    c[2] = ((w >> 8) & 0xFF) / 255.0f;
    c[3] = (w & 0xFF) / 255.0f;
}

static u32 othermode_mask(u32 w0) {
    u32 shift = (w0 >> 8) & 0xFF;
    u32 len = w0 & 0xFF;
    u32 bits = len >= 32 ? 0xFFFFFFFFu : (1u << len) - 1;

    return shift >= 32 ? 0 : bits << shift;
}

/* Every command but the display list controls and the ones that take more than one word. */
static void run_list(u32 addr, int depth);

static void command(u32 op, u32 w0, u32 w1) {
    GfxTile *t;

    if (rsp.dry && op != G_MTX && op != G_VTX && op != G_POPMTX && op != G_MOVEWORD && op != G_MOVEMEM
        && op != G_SETTIMG && op != G_LOADBLOCK && op != G_LOADTILE && op != G_LOADTLUT && op != G_SETTILE
        && op != G_SETTILESIZE && op != G_SPRITE2D_BASE && op != G_CULLDL && op != G_SETOTHERMODE_H
        && op != G_SETOTHERMODE_L && op != G_SETOTHERMODE && op != G_SETPRIMDEPTH
        && !(op == 0xC0 && (w0 & 0xFFFFFF) >= 5 && (w0 & 0xFFFFFF) <= 7)) {
        /* The rectangles need the cycle type, the depth source and the primitive depth. g64coopdx: and the marks of a
           group of rectangles, the matrices' names and the frame's move limit (G_NOOP 5 to 7, below). */
        return;
    }

    switch (op) {
        case G_MTX:
            matrix(w0, w1);
            /* g64coopdx: a model swap in place of a named glove or ball (G_NOOP 6, below): drawn with the first
               model matrix after the name. Its list keeps to the matrix it finds. */
            if (rsp.modelPending && !rsp.host && !(((w0 >> 16) & 0xFF) & G_MTX_PROJECTION)) {
                int kind = rsp.modelPending - 1;
                rsp.modelPending = 0;
                rsp.modelSkip = 0;
                run_list(GFX_MODEL_LIST(kind), 1);
                rsp.modelSkip = 1;
            }
            break;
        case G_MOVEMEM:
            move_mem((w0 >> 16) & 0xFF, w1);
            break;
        case G_VTX:
            load_vertices(w1, (w0 >> 10) & 0x3F, ((w0 >> 16) & 0xFF) >> 1);
            break;
        case G_SPRITE2D_BASE:
            if (rsp.sprite2d) {
                rsp.sprite = seg_addr(w1);
            }
            break;
        case G_TRI1:
            if (!rsp.sprite2d) {
                triangle(((w1 >> 16) & 0xFF) >> 1, ((w1 >> 8) & 0xFF) >> 1, (w1 & 0xFF) >> 1);
            }
            break;
        case G_TRI2:
            triangle(((w0 >> 16) & 0xFF) >> 1, ((w0 >> 8) & 0xFF) >> 1, (w0 & 0xFF) >> 1);
            triangle(((w1 >> 16) & 0xFF) >> 1, ((w1 >> 8) & 0xFF) >> 1, (w1 & 0xFF) >> 1);
            break;
        case G_MODIFYVTX:
            modify_vertex((w0 & 0xFFFF) >> 1, (w0 >> 16) & 0xFF, w1);
            break;
        case G_POPMTX: /* G_SPRITE2D_DRAW in the Sprite2D microcode */
            if (rsp.sprite2d) {
                sprite_draw(w1);
            } else if (rsp.mvDepth > 0) {
                rsp.mvDepth--;
                rsp.mvpValid = 0;
            }
            break;
        case G_CULLDL: /* G_SPRITE2D_SCALEFLIP in the Sprite2D microcode; G_CULLDL is handled by run_list */
            if (rsp.sprite2d) {
                u32 sx = w1 >> 16;
                u32 sy = w1 & 0xFFFF;
                rsp.spriteScale[0] = (sx ? sx : 1024) / 1024.0f;
                rsp.spriteScale[1] = (sy ? sy : 1024) / 1024.0f;
                rsp.spriteFlip[0] = ((w0 >> 8) & 0xFF) != 0;
                rsp.spriteFlip[1] = (w0 & 0xFF) != 0;
            }
            break;
        case G_MOVEWORD:
            /* F3DEX 1.x keeps the index in the low byte and the offset above it (G_MOVEMEM is the other way). */
            move_word(w0 & 0xFF, (w0 >> 8) & 0xFFFF, w1);
            break;
        case G_TEXTURE:
            rsp.texScale[0] = (w1 >> 16) ? (w1 >> 16) / 65536.0f : 1.0f / 65536.0f;
            rsp.texScale[1] = (w1 & 0xFFFF) ? (w1 & 0xFFFF) / 65536.0f : 1.0f / 65536.0f;
            gfxRdp.texTile = (w0 >> 8) & 7;
            gfxRdp.texOn = (w0 & 0xFF) != 0;
            gfx_state_changed();
            break;
        case G_SETOTHERMODE_H: {
            u32 mask = othermode_mask(w0);
            gfxRdp.otherH = (gfxRdp.otherH & ~mask) | (w1 & mask);
            gfx_state_changed();
            break;
        }
        case G_SETOTHERMODE_L: {
            u32 mask = othermode_mask(w0);
            gfxRdp.otherL = (gfxRdp.otherL & ~mask) | (w1 & mask);
            gfx_state_changed();
            break;
        }
        case G_SETOTHERMODE:
            gfxRdp.otherH = w0 & 0xFFFFFF;
            gfxRdp.otherL = w1;
            gfx_state_changed();
            break;
        case G_SETGEOMETRYMODE:
            gfxRdp.geometryMode |= w1;
            gfx_state_changed();
            break;
        case G_CLEARGEOMETRYMODE:
            gfxRdp.geometryMode &= ~w1;
            gfx_state_changed();
            break;
        case G_SETSCISSOR:
            gfxRdp.scissor[0] = (w0 >> 12) & 0xFFF;
            gfxRdp.scissor[1] = w0 & 0xFFF;
            gfxRdp.scissor[2] = (w1 >> 12) & 0xFFF;
            gfxRdp.scissor[3] = w1 & 0xFFF;
            gfx_state_changed();
            break;
        case G_SETPRIMDEPTH:
            gfxRdp.primDepth = w1 >> 16;
            break;
        case G_LOADTLUT:
            gfx_tex_load_tlut((w1 >> 24) & 7, (w1 >> 14) & 0x3FF);
            gfx_state_changed();
            break;
        case G_SETTILESIZE:
            t = &gfxRdp.tiles[(w1 >> 24) & 7];
            t->uls = (w0 >> 12) & 0xFFF;
            t->ult = w0 & 0xFFF;
            t->lrs = (w1 >> 12) & 0xFFF;
            t->lrt = w1 & 0xFFF;
            gfx_state_changed();
            break;
        case G_LOADBLOCK:
            gfx_tex_load_block((w1 >> 24) & 7, (w0 >> 12) & 0xFFF, w0 & 0xFFF, (w1 >> 12) & 0xFFF, w1 & 0xFFF);
            gfx_state_changed();
            break;
        case G_LOADTILE:
            gfx_tex_load_tile((w1 >> 24) & 7, (w0 >> 12) & 0xFFF, w0 & 0xFFF, (w1 >> 12) & 0xFFF, w1 & 0xFFF);
            gfx_state_changed();
            break;
        case G_SETTILE:
            t = &gfxRdp.tiles[(w1 >> 24) & 7];
            t->fmt = (w0 >> 21) & 7;
            t->siz = (w0 >> 19) & 3;
            t->line = (w0 >> 9) & 0x1FF;
            t->tmem = w0 & 0x1FF;
            t->pal = (w1 >> 20) & 0xF;
            t->cmt = (w1 >> 18) & 3;
            t->maskt = (w1 >> 14) & 0xF;
            t->shiftt = (w1 >> 10) & 0xF;
            t->cms = (w1 >> 8) & 3;
            t->masks = (w1 >> 4) & 0xF;
            t->shifts = w1 & 0xF;
            gfx_state_changed();
            break;
        case G_FILLRECT:
            fill_rect(((w1 >> 12) & 0xFFF) / 4.0f, (w1 & 0xFFF) / 4.0f, ((w0 >> 12) & 0xFFF) / 4.0f,
                      (w0 & 0xFFF) / 4.0f);
            break;
        case G_SETFILLCOLOR:
            gfxRdp.fillColor = w1;
            break;
        case G_SETFOGCOLOR:
            unpack_color(gfxRdp.fog, w1);
            gfx_state_changed();
            break;
        case G_SETBLENDCOLOR:
            unpack_color(gfxRdp.blend, w1);
            gfx_state_changed();
            break;
        case G_SETPRIMCOLOR:
            unpack_color(gfxRdp.prim, w1);
            gfxRdp.primLod = (w0 & 0xFF) / 255.0f;
            gfx_state_changed();
            break;
        case G_SETENVCOLOR:
            unpack_color(gfxRdp.env, w1);
            gfx_state_changed();
            break;
        case G_SETCOMBINE:
            if (gfxRdp.mux0 != (w0 & 0xFFFFFF) || gfxRdp.mux1 != w1) {
                gfxRdp.mux0 = w0 & 0xFFFFFF;
                gfxRdp.mux1 = w1;
                gfx_state_changed();
            }
            break;
        case G_SETTIMG: {
            int k;
            /* g64coopdx: an image that an inset takes the place of (gfx_inset_alias). */
            u32 inset = gfx_inset_alias_of(w1);
            if (inset != 0) {
                w1 = inset;
            }
            for (k = 0; k < rsp.texPairs; k++) {
                if (w1 == rsp.texFrom[k]) {
                    w1 = rsp.texTo[k];
                    break;
                }
            }
            gfx_tex_set_image((w0 >> 21) & 7, (w0 >> 19) & 3, (w0 & 0xFFF) + 1, seg_addr(w1));
            break;
        }
        case G_SETCIMG:
            rsp.colorImage = seg_addr(w1);
            break;
        case 0xC0:
            /* G_NOOP. g64coopdx's player colors use it (src/game/g64players.c): a word 0x67RRGGBB multiplies the
               following vertices' colors by RR, GG and BB out of 255, and 0x67000000 ends it. On the N64 it does
               nothing. */
            /* The low bits of the first word choose g64coopdx's other use: 1 gives a texture image's address, 2
               the address to read in its place (another player's own ball or glove texture), 3 ends them all. */
            if ((w0 & 0xFFFFFF) == 1) {
                if (rsp.texPairs < 8) {
                    rsp.texFrom[rsp.texPairs] = w1;
                }
            } else if ((w0 & 0xFFFFFF) == 2) {
                if (rsp.texPairs < 8) {
                    rsp.texTo[rsp.texPairs++] = w1;
                }
            } else if ((w0 & 0xFFFFFF) == 3) {
                rsp.texPairs = 0;
            } else if ((w0 & 0xFFFFFF) == 4) {
                /* 4: a start screen bar, outlined in black (src/game/object.c). A second word of 1 starts it, 0 ends
                   it. A layer's draw and the recording passes draw no outline. */
                if (w1 == 1 && !rsp.outline && !rsp.dry && !gfxLayer.on) {
                    rsp.outline = 1;
                    gfx_render_outline(0);
                } else if (w1 == 0 && rsp.outline) {
                    rsp.outline = 0;
                    gfx_render_outline_end();
                }
            } else if ((w0 & 0xFFFFFF) == 5) {
                /* 5: the rectangles that follow, up to a second word of 0, are a group that blends as one between
                   game frames (the online pause menu's pane, src/game/overlay.c). */
                gfx_interp_rect_group(w1 != 0);
            } else if ((w0 & 0xFFFFFF) == 6) {
                /* 6: the model matrices that follow have the name in the second word, up to a second word of 0. A
                   named matrix blends only with the matrix of the same name in the frame before. A mode that draws
                   many copies of one shape close together names them (Glod's pods, src/game/g64pod.c): the nearest
                   copy of the frame before is often another part. */
                rsp.mtxName = w1;
                /* g64coopdx: a glove's or ball's name starts a model swap's place; the end of the name ends it. */
                rsp.modelPending = (w1 >> 24) == 0x03 && gfx_swap_model_has((int)(w1 & 1)) ? (int)(w1 & 1) + 1 : 0;
                rsp.modelSkip = 0;
            } else if ((w0 & 0xFFFFFF) == 8) {
                /* 8: the custom option CHRISTMAS (src/game/object.c). The triangles that follow take snow (a second
                   word of 1) or are iced water (2), up to a second word of 0. */
                rsp.winter = w1 <= 2 ? (int)w1 : 0;
            } else if ((w0 & 0xFFFFFF) == 9) {
                /* 9: a thin section of that ice, in three commands: the bits of its x, its z and its radius. */
                memcpy(&rsp.thin[rsp.thinFill], &w1, sizeof(float));
                if (++rsp.thinFill == 3) {
                    rsp.thinFill = 0;
                    gfx_render_thin(rsp.thin[0], rsp.thin[1], rsp.thin[2]);
                }
            } else if ((w0 & 0xFFFFFF) == 7) {
                /* 7: the farthest move between two game frames that still blends, for this frame's models and
                   camera, in world units. 0 is the renderer's own limits. Glod's pods move faster than they allow. */
                gfx_interp_move_limit((float)w1);
            } else if ((w1 >> 24) == 0x67) {
                rsp.tinted = (w1 & 0xFFFFFF) != 0;
                rsp.tint[0] = ((w1 >> 16) & 0xFF) / 255.0f;
                rsp.tint[1] = ((w1 >> 8) & 0xFF) / 255.0f;
                rsp.tint[2] = (w1 & 0xFF) / 255.0f;
            }
            break;
        default:
            break;
    }
}

/* A layer: the mark that holds the command at addr, a word of the game's memory as the marks have it. A list that a
   command calls keeps that command's layer. */
static void layer_at(u32 addr) {
    while (gfxLayer.next < gfxLayer.count && gfxLayer.marks[gfxLayer.next].addr <= addr) {
        gfxLayer.kind = gfxLayer.marks[gfxLayer.next].layer;
        gfxLayer.next++;
    }
}

static void run_list(u32 addr, int depth) {
    u32 pc = seg_addr(addr);
    u32 start = pc;
    int n;

    for (n = 0; n < MAX_COMMANDS; n++) {
        const u8 *p = gfx_mem(pc, 8);
        u32 w0;
        u32 w1;
        u32 op;

        if (p == NULL) {
            return;
        }
        if (gfxLayer.on && depth == 0) {
            layer_at(addr + (pc - start));
        }
        if (depth == 0) {
            hudSide = 0;
            if (wideK > 1.0f && !eye.on) {
                hud_at(addr + (pc - start));
            }
        }
        w0 = u32_at(p);
        w1 = u32_at(p + 4);
        pc += 8;
        op = w0 >> 24;
        if (op == G_DL) {
            if (depth < MAX_DL_DEPTH) {
                u32 savedPath = rsp.pathHash;
                u32 target = seg_addr(w1);

                if (gfxInterpMode && !gfx_interp_is_volatile(target)) {
                    rsp.pathHash = gfx_interp_mix(savedPath, target);
                }
                if (rsp.host) {
                    gfx_host_call(depth + 1);
                }
                run_list(w1, depth + 1);
                if (rsp.host) {
                    gfx_host_return(w0, depth + 1);
                }
                rsp.pathHash = savedPath;
            }
            if ((w0 >> 16) & 0xFF) {
                return; /* a branch: the list does not come back */
            }
            continue;
        }
        if (op == G_ENDDL) {
            return;
        }
        if (op == G_CULLDL && rsp.host) {
            /* The host's microcode tests the clip codes of its own view. */
            gfx_host_command(op, w0, w1, pc);
            continue;
        }
        if (op == G_CULLDL && !rsp.sprite2d && !rsp.noCull) {
            if (cull_vertices((w0 & 0xFFFF) >> 1, (w1 & 0xFFFF) >> 1)) {
                return;
            }
            continue;
        }
        if (op == G_TEXRECT || op == G_TEXRECTFLIP) {
            /* The texture coordinates follow in the next two commands' second words. */
            const u8 *h = gfx_mem(pc, 16);
            if (h == NULL) {
                return;
            }
            tex_rect(w0, w1, u32_at(h + 4), u32_at(h + 12), op == G_TEXRECTFLIP);
            pc += 16;
            continue;
        }
        rsp.pc = pc;
        command(op, w0, w1);
        if (rsp.host) {
            gfx_host_command(op, w0, w1, pc);
        }
    }
}

/* ---- Frames and tasks. */

void gfx_dl_set_framebuffers(u32 cfb0, u32 cfb1) {
    rsp.cfb[0] = cfb0;
    rsp.cfb[1] = cfb1;
}

/* The state every frame starts with, as the browser port's renderer resets it. */
void gfx_dl_begin_frame(void) {
    int i;

    if (!rsp.dry) {
        gfxScene.valid = 0;
        scenePending = 0;
    }
    rsp.segmentSet = 0;
    memset(rsp.segments, 0, sizeof(rsp.segments));
    rsp.mvDepth = 0;
    mat_identity(rsp.mvStack[0]);
    mat_identity(rsp.proj);
    mat_identity(rsp.gameProj);
    mat_identity(rsp.loadedP);
    rsp.gameInvValid = 0;
    rsp.eyeKind = EYE_PANEL;
    if (eye.on) {
        memcpy(rsp.proj, eye.e.panel, sizeof(rsp.proj));
    }
    screenMap = SCREEN_PANEL;
    rsp.mvpValid = 0;
    memset(rsp.vtx, 0, sizeof(rsp.vtx));
    for (i = 0; i < NUM_VERTICES; i++) {
        rsp.vtx[i].v.w = 1.0f;
        rsp.vtx[i].v.r = rsp.vtx[i].v.g = rsp.vtx[i].v.b = rsp.vtx[i].v.a = 1.0f;
    }
    rsp.vpScale[0] = rsp.vpTrans[0] = SCREEN_W / 2;
    rsp.vpScale[1] = rsp.vpTrans[1] = SCREEN_H / 2;
    rsp.fogMul = rsp.fogOff = 0.0f;
    rsp.numLights = 0;
    rsp.tinted = 0;
    rsp.texPairs = 0;
    rsp.outline = 0;
    rsp.winter = 0;
    rsp.thinFill = 0;
    gfx_interp_rect_group(0);
    memset(rsp.lights, 0, sizeof(rsp.lights));
    for (i = 0; i < 8; i++) {
        rsp.lights[i].z = 1.0f;
    }
    memset(rsp.lookAt, 0, sizeof(rsp.lookAt));
    rsp.lookAt[0][0] = 1.0f;
    rsp.lookAt[1][1] = 1.0f;
    rsp.texScale[0] = rsp.texScale[1] = 1.0f;
    rsp.sprite = 0;
    rsp.spriteScale[0] = rsp.spriteScale[1] = 1.0f;
    rsp.spriteFlip[0] = rsp.spriteFlip[1] = 0;
    rsp.colorImage = 0;
    rsp.pathHash = 0;
    rsp.mtxName = 0;
    rsp.modelPending = 0;
    rsp.modelSkip = 0;
    gfxLayer.kind = 0;
    gfxLayer.next = 0;
    rsp.projRec = -1;
    for (i = 0; i < STACK_DEPTH; i++) {
        rsp.mvRec[i] = -1;
    }

    memset(&gfxRdp, 0, sizeof(gfxRdp));
    for (i = 0; i < 4; i++) {
        gfxRdp.prim[i] = gfxRdp.env[i] = 1.0f;
    }
    gfxRdp.fog[3] = 1.0f;
    gfxRdp.scissor[2] = SCREEN_W * 4;
    gfxRdp.scissor[3] = SCREEN_H * 4;
    gfx_tex_begin_frame();
    gfx_state_changed();
}

void gfx_dl_run_task(u32 addr, int sprite2d) {
    rsp.sprite2d = sprite2d;
    run_list(addr, 0);
}

/* The host translator's walk of the F3DEX tasks (gfx_hostgfx.c): a dry pass that reports each command, blending the
   matrices when gfx_interp_begin_draw allows. */
void gfx_dl_host_walk(const GfxTask *tasks, int count) {
    int i;

    rsp.dry = 1;
    rsp.host = 1;
    gfx_dl_begin_frame();
    for (i = 0; i < count; i++) {
        if (!tasks[i].sprite2d) {
            gfx_host_task(i);
            gfx_dl_run_task(tasks[i].addr, 0);
            gfx_host_return(0, 0);
        }
    }
    rsp.host = 0;
    rsp.dry = 0;
}

void gfx_dl_set_cull(int on) {
    rsp.noCull = !on;
}

void gfx_dl_view(float *proj, float *vpScale, float *vpTrans) {
    memcpy(proj, rsp.proj, sizeof(rsp.proj));
    vpScale[0] = rsp.vpScale[0];
    vpScale[1] = rsp.vpScale[1];
    vpTrans[0] = rsp.vpTrans[0];
    vpTrans[1] = rsp.vpTrans[1];
}

u32 gfx_dl_seg_addr(u32 addr) {
    return seg_addr(addr);
}

void gfx_dl_modelview(float *m) {
    memcpy(m, rsp.mvStack[rsp.mvDepth], sizeof(rsp.mvStack[0]));
}

int gfx_dl_last_matrix(float *m) {
    memcpy(m, rsp.lastMtx, sizeof(rsp.lastMtx));
    return rsp.lastMtxBlended;
}

/* Runs the tasks as a recording pass for the interpolation: the matrices and the clip codes, nothing drawn. */
void gfx_dl_record(const GfxTask *tasks, int count, int cut) {
    int i;

    gfx_interp_begin_record(cut);
    if (gfxInterpMode == 1) {
        rsp.dry = 1;
        gfx_dl_begin_frame();
        for (i = 0; i < count; i++) {
            gfx_dl_run_task(tasks[i].addr, tasks[i].sprite2d);
        }
        rsp.dry = 0;
    }
    gfx_interp_end_record();
}
