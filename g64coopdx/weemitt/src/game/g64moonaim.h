/* g64coopdx: practice's Moon Pound aim, the wall scan of the wall-clip trainer and the hole marks of the collision
   view (g64moonaim.c). A port of the practice ROM's moonaim.c. It reads the game and writes nothing to it. */
#ifndef G64MOONAIM_H
#define G64MOONAIM_H

#ifdef __cplusplus
extern "C" {
#endif

/* A slam played forward for Z on each of the next 8 reads: cell k is Z on the read k + 1 frames from now. */
#define G64_MOON_CELLS 8
enum { G64_MC_GREY, G64_MC_LAND, G64_MC_CLIP, G64_MC_NO_Z, G64_MC_VOID };
/* Why the aim is not live. */
enum { G64_MW_OK, G64_MW_NOT_JUMP, G64_MW_WATER, G64_MW_SCALE, G64_MW_NO_FACES };
/* G64MoonView.flags */
#define G64_MOWF_FULL 0x02    /* more faces than the buffer holds: the nearest are kept */
#define G64_MOWF_NO_EXIT 0x04 /* the hub's Space exit would not open */
#define G64_MOWF_A_HELD 0x08  /* A is down and the jump still lifts: every cell is gray */
#define G64_MOWF_CANDS 0x10   /* the list of holes may miss some */

/* What the trainer reads from the game after a frame. */
typedef struct G64MoonIn {
    float pos[3], vel[3]; /* the glove's */
    float radius;         /* the glove's first collision sphere */
    float gravity;
    float handFriction;
    float slamRadius; /* the radius that the slam grows to: 16 * levelHandScale / 0.05 */
    float camYaw;
    int actionLock, actionTime, mode, waterState, onGround, aHeld;
    int scaled; /* Hercules or the last boss: the glove's radius does not follow the rule */
    int noExit;
} G64MoonIn;

typedef struct G64MoonView {
    int live, why, aimCell, hasTarget;
    unsigned char cell[G64_MOON_CELLS];
    int zoneKnown, flags, faces, cands, rebuilds, sims;
    float col[2];    /* the fall column (x, z) of the aim cell */
    float vtx[3];    /* the vertex that the hole belongs to */
    float target[2]; /* the hole's center (x, z) */
    float dx, dz;    /* from the column to the target */
    float dist;      /* the distance to show */
    float phase;     /* the center's height above the vertex in the pass before the cross */
    float fwd, right; /* dx, dz turned by the camera: up and right on the screen */
    float stickX, stickY; /* the stick that moves the column onto the target if tapped for one read */
    float hover;     /* the height of the slam's hover for the aim cell */
} G64MoonView;

/* The nearest wall in front of a ball. */
typedef struct G64WallHit {
    int found;
    float dist;   /* from the ball's center to the wall's plane */
    float speedN; /* the ball's speed along the wall's normal, towards the wall positive */
    float cosA;   /* 1: the ball's direction is the wall's normal */
    float point[3], normal[3];
} G64WallHit;

/* Forgets the face buffer (a level start, a load, the trainer turned on). */
void G64MoonReset(void);
/* One game frame. */
void G64MoonStep(const G64MoonIn *in, G64MoonView *out);
/* The nearest wall that a ball at pos reaches along its horizontal velocity vel. 1 if there is one. */
int G64MoonWallScan(const float pos[3], const float vel[3], G64WallHit *out);
/* The holes around a point (the collision view's Moon Pound holes): a build of the faces near it, then each hole's
   center for a glove center one unit above its vertex. Returns the count; capped is 1 when the list stopped. */
#define G64_MOON_HOLES 64
int G64MoonHoles(const float center[3], float out[G64_MOON_HOLES][3], int *capped);

#ifdef __cplusplus
}
#endif

#endif
