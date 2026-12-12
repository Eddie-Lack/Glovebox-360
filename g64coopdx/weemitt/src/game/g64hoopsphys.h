/* g64coopdx: the basketball mode's physics and geometry (g64hoops.c), as pure functions on plain numbers. They use
   only + - * / and square roots, which every machine computes to the same bits. The game includes this file in
   g64hoops.c, and tests/net/hoops_test.c tests it without the game. The game compiles it as C++ too.

   Units are the game's world units. Times are logic frames (20 a second). The court lies on the canvas's floor at
   y = 0, with its long axis along x. Hoop 0 is at +x: RED (team 0) attacks it. Hoop 1 is at -x: BLUE attacks it.

   The ball moves in this order each frame: gravity changes its velocity, then it moves by its velocity. The move is
   split into substeps for the contact tests. Each substep moves the ball by an equal part of the frame's velocity.
   Without contacts, the ball's place after N frames is therefore the same as with one whole move a frame, and the
   shot solver's velocity takes the ball to its target in exactly N frames. */
#ifndef G64HOOPSPHYS_H
#define G64HOOPSPHYS_H

#include <stdint.h>

/* The court (section 2 of the design). */
#define G64HP_CENTER_X 0.0f
#define G64HP_CENTER_Z 1300.0f
#define G64HP_COURT_X 320.0f /* the court is x -320..320 */
#define G64HP_COURT_Z0 1130.0f
#define G64HP_COURT_Z1 1470.0f
#define G64HP_RIM_X 282.0f /* rim centers at x = +-282 */
/* The hoops' rise. The rim's height (G64HP_RIM_Y), the board's (G64HP_BOARD_Y0 and G64HP_BOARD_Y1) and the layup's
   (G64HP_LAYUP_Y) are their base heights plus G64HP_RISE. The base heights (the _0 and _BASE names) are the arcade's.
   The court is built at them, and the post (G64HP_POST_TOP0) has no risen height: a draw stretches it (g64hoops.c).
   G64HP_RISE is 0 unless the file that includes this one defines it first. The game defines it as the variant's
   rise (g64hoops.c): the Basketball Sim's hoops stand higher than the arcade's. */
#ifndef G64HP_RISE
#define G64HP_RISE 0.0f
#endif
#define G64HP_RIM_Y0 56.0f
#define G64HP_RIM_Y (G64HP_RIM_Y0 + G64HP_RISE)
#define G64HP_RIM_Z 1300.0f
#define G64HP_RIM_R 14.0f    /* the rim's inner radius */
#define G64HP_RIM_TUBE 1.5f  /* the rim tube's radius */
#define G64HP_BOARD_X 298.0f /* the board's face toward the court */
#define G64HP_BOARD_DEPTH 2.0f
#define G64HP_BOARD_Z0 1270.0f
#define G64HP_BOARD_Z1 1330.0f
#define G64HP_BOARD_BASE0 48.0f
#define G64HP_BOARD_BASE1 88.0f
#define G64HP_BOARD_Y0 (G64HP_BOARD_BASE0 + G64HP_RISE)
#define G64HP_BOARD_Y1 (G64HP_BOARD_BASE1 + G64HP_RISE)
#define G64HP_POST_X 336.0f
#define G64HP_POST_TOP0 92.0f
#define G64HP_THREE_R 150.0f      /* the three-point arc's radius around the rim center, in x and z */
#define G64HP_THREE_CORNER 140.0f /* the straight corner lines at z = 1300 +- 140 */
#define G64HP_KEY_LEN 110.0f      /* the key runs from the baseline 110 into the court */
#define G64HP_KEY_HALF 45.0f      /* and z 1300 +- 45 */
#define G64HP_CIRCLE_R 45.0f      /* the center circle */
/* Gloves and bots stay inside these bounds. */
#define G64HP_BOUND_X 312.0f
#define G64HP_BOUND_Z0 1138.0f
#define G64HP_BOUND_Z1 1462.0f
/* The ball's invisible walls. The ball's surface touches them. */
#define G64HP_WALL_X 330.0f
#define G64HP_WALL_Z0 1120.0f
#define G64HP_WALL_Z1 1480.0f

/* The ball (section 5). */
#define G64HP_BALL_R 9.0f
#define G64HP_GRAVITY 0.6f
#define G64HP_FLOOR_BOUNCE 0.72f
#define G64HP_FLOOR_SLIDE 0.92f /* x and z speed kept at each floor contact */
#define G64HP_REST_SPEED 1.2f   /* a floor bounce slower than this ends the bounce */
#define G64HP_ROLL 0.85f        /* x and z speed kept again at a contact that ends in rest */
#define G64HP_STOP_SPEED 0.1f   /* a resting ball slower than this stops */
#define G64HP_WALL_BOUNCE 0.6f
#define G64HP_BOARD_BOUNCE 0.6f
#define G64HP_RIM_BOUNCE 0.55f
#define G64HP_RIM_SLIDE 0.9f /* the part of the velocity along the rim kept at a rim contact */
#define G64HP_MAKE_R (G64HP_RIM_R - 2.0f)
#define G64HP_MAKE_SLOW 0.2f /* x and z speed kept after a basket: the ball drops through */
/* At least 2 substeps a frame, more for a fast ball: no substep moves more than G64HP_SUBSTEP_LEN. The ball's
   contact zones are deeper than that. A ball at shot speed never passes through the rim or the board. */
#define G64HP_SUBSTEPS 2
#define G64HP_SUBSTEP_LEN 6.0f
#define G64HP_SUBSTEPS_MAX 8

/* What a step of the ball touched. A basket names the hoop. */
#define G64HP_HIT_FLOOR 0x01
#define G64HP_HIT_RIM 0x02
#define G64HP_HIT_BOARD 0x04
#define G64HP_HIT_WALL 0x08
#define G64HP_MADE0 0x10 /* a basket in hoop 0 (+x): RED scores */
#define G64HP_MADE1 0x20 /* a basket in hoop 1 (-x): BLUE scores */
#define G64HP_MADE (G64HP_MADE0 | G64HP_MADE1)

/* Shots (section 5). */
#define G64HP_SHOT_MIN 14
#define G64HP_SHOT_MAX 46
#define G64HP_PASS_MIN 6
#define G64HP_NOBODY 99999.0f /* the openness with no opponent */

typedef struct {
    float x, y, z;
} G64HPVec;

typedef struct {
    G64HPVec pos, vel;
} G64HPBall;

/* The mode's random numbers: a counter and a mixing function. Any state is valid, 0 too. */
typedef struct {
    uint32_t s;
} G64HPRng;

/* Vectors. */

static inline float g64hp_sqrt(float v) {
    return v > 0.0f ? __builtin_sqrtf(v) : 0.0f;
}

static inline G64HPVec g64hp_vec(float x, float y, float z) {
    G64HPVec v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static inline G64HPVec g64hp_add(G64HPVec a, G64HPVec b) {
    return g64hp_vec(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline G64HPVec g64hp_sub(G64HPVec a, G64HPVec b) {
    return g64hp_vec(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline G64HPVec g64hp_scale(G64HPVec a, float k) {
    return g64hp_vec(a.x * k, a.y * k, a.z * k);
}

static inline float g64hp_dot(G64HPVec a, G64HPVec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline float g64hp_len(G64HPVec a) {
    return g64hp_sqrt(g64hp_dot(a, a));
}

/* Distances in x and z only. */
static inline float g64hp_dist2_xz(G64HPVec a, G64HPVec b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return dx * dx + dz * dz;
}

static inline float g64hp_dist_xz(G64HPVec a, G64HPVec b) {
    return g64hp_sqrt(g64hp_dist2_xz(a, b));
}

/* The unit vector from a toward b in x and z (y 0), or 0 when they are at the same place. */
static inline G64HPVec g64hp_dir_xz(G64HPVec a, G64HPVec b) {
    float dx = b.x - a.x, dz = b.z - a.z, d = g64hp_sqrt(dx * dx + dz * dz);
    if (d <= 0.0f)
        return g64hp_vec(0.0f, 0.0f, 0.0f);
    return g64hp_vec(dx / d, 0.0f, dz / d);
}

static inline float g64hp_clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* The court's places. */

/* The rim center of hoop 0 (+x) or 1 (-x). */
static inline G64HPVec g64hp_rim(int hoop) {
    return g64hp_vec(hoop ? -G64HP_RIM_X : G64HP_RIM_X, G64HP_RIM_Y, G64HP_RIM_Z);
}

/* The hoop a team attacks: RED (0) attacks hoop 0, BLUE (1) attacks hoop 1. */
static inline int g64hp_target_hoop(int team) {
    return team ? 1 : 0;
}

/* Whether a shot from pos at the hoop is a three: beyond the arc, or beyond a corner line. */
static inline int g64hp_beyond_arc(G64HPVec pos, int hoop) {
    G64HPVec rim = g64hp_rim(hoop);
    float dz = pos.z - rim.z;
    if (dz > G64HP_THREE_CORNER || dz < -G64HP_THREE_CORNER)
        return 1;
    return g64hp_dist2_xz(pos, rim) > G64HP_THREE_R * G64HP_THREE_R;
}

/* Holds a place inside a box in x and z. A velocity part that points out of the box at a side it touches becomes
   0. vel may be NULL. Returns 1 when the place moved. */
static inline int g64hp_clamp_box(G64HPVec *pos, G64HPVec *vel, float x0, float x1, float z0, float z1) {
    int moved = 0;
    if (pos->x < x0) {
        pos->x = x0;
        moved = 1;
        if (vel && vel->x < 0.0f)
            vel->x = 0.0f;
    } else if (pos->x > x1) {
        pos->x = x1;
        moved = 1;
        if (vel && vel->x > 0.0f)
            vel->x = 0.0f;
    }
    if (pos->z < z0) {
        pos->z = z0;
        moved = 1;
        if (vel && vel->z < 0.0f)
            vel->z = 0.0f;
    } else if (pos->z > z1) {
        pos->z = z1;
        moved = 1;
        if (vel && vel->z > 0.0f)
            vel->z = 0.0f;
    }
    return moved;
}

/* Holds a glove or a bot on the court. Behind a board (its width and 8 more on each side) the bound is
   G64HP_BEHIND_X: nobody stands behind the board. */
#define G64HP_BEHIND_X 292.0f
static inline int g64hp_clamp_court(G64HPVec *pos, G64HPVec *vel) {
    int moved = g64hp_clamp_box(pos, vel, -G64HP_BOUND_X, G64HP_BOUND_X, G64HP_BOUND_Z0, G64HP_BOUND_Z1);
    if (pos->z > G64HP_BOARD_Z0 - 8.0f && pos->z < G64HP_BOARD_Z1 + 8.0f
        && (pos->x > G64HP_BEHIND_X || pos->x < -G64HP_BEHIND_X)) {
        float s = pos->x < 0.0f ? -1.0f : 1.0f;
        pos->x = s * G64HP_BEHIND_X;
        moved = 1;
        if (vel && vel->x * s > 0.0f)
            vel->x = 0.0f;
    }
    return moved;
}

/* The bots a team wants: its places (size, or the other team's players when they are more) less its own players,
   from 0 to max. */
static inline int g64hp_bots_wanted(int size, int mine, int others, int max) {
    int want = (others > size ? others : size) - mine;
    return want < 0 ? 0 : want > max ? max : want;
}

/* 5 on 5: each team's places, in the order of its entities (players first, then bots): the point guard, the shooting
   guard, the small forward, the power forward and the center. A sixth and later are centers too. */
enum { G64HP_PG, G64HP_SG, G64HP_SF, G64HP_PF, G64HP_C };
static inline int g64hp_five_pos(int rank) {
    return rank < G64HP_PG ? G64HP_PG : rank > G64HP_C ? G64HP_C : rank;
}

/* The offense's spots around the rim: the top, a wing, a corner and the post. A slot is a spot times 2, plus 1 for
   one side and 0 for the other. */
enum { G64HP_SPOT_TOP, G64HP_SPOT_WING, G64HP_SPOT_CORNER, G64HP_SPOT_POST };

/* 5 on 5: a place's slot without the ball. The guards take the wings, the forwards the corners and the center the
   post. The ball's holder takes the top, and the holder's own slot stays empty. */
static inline int g64hp_five_slot(int pos) {
    static const int slot[5] = {G64HP_SPOT_WING * 2, G64HP_SPOT_WING * 2 + 1, G64HP_SPOT_CORNER * 2,
                                G64HP_SPOT_CORNER * 2 + 1, G64HP_SPOT_POST * 2 + 1};
    return slot[g64hp_five_pos(pos)];
}

/* 5 on 5: 1 when a place suits the handler's partner in a play. A pick and roll and a post up take a big (the power
   forward or the center). A give and go (give 1) takes a guard or the small forward. */
static inline int g64hp_five_partner(int give, int pos) {
    pos = g64hp_five_pos(pos);
    return give ? pos <= G64HP_SF : pos >= G64HP_PF;
}

/* 1 when a player who holds the ball passes it by themselves. idle: frames without a button or the stick. quiet:
   frames without A, B, Z, R or L. hold: frames with the ball. A player away passes after 30 idle frames. A player who
   only moves the stick passes after holding the ball 140 frames without a button, or after 20 when they pressed no
   button for 300 frames. */
static inline int g64hp_quiet_pass(int idle, int quiet, int hold) {
    if (idle >= 30)
        return 1;
    return quiet >= hold && (hold >= 140 || (quiet >= 300 && hold >= 20));
}

/* The ball's contacts. Each returns 1 on a contact. */

/* The floor at y = 0. A slow bounce ends: the ball rests, and slows more. */
static inline int g64hp_floor_contact(G64HPBall *b) {
    if (b->pos.y >= G64HP_BALL_R)
        return 0;
    b->pos.y = G64HP_BALL_R;
    if (b->vel.y < 0.0f)
        b->vel.y = -b->vel.y * G64HP_FLOOR_BOUNCE;
    b->vel.x *= G64HP_FLOOR_SLIDE;
    b->vel.z *= G64HP_FLOOR_SLIDE;
    if (b->vel.y < G64HP_REST_SPEED) {
        b->vel.y = 0.0f;
        b->vel.x *= G64HP_ROLL;
        b->vel.z *= G64HP_ROLL;
        if (b->vel.x * b->vel.x + b->vel.z * b->vel.z < G64HP_STOP_SPEED * G64HP_STOP_SPEED) {
            b->vel.x = 0.0f;
            b->vel.z = 0.0f;
        }
    }
    return 1;
}

/* The four walls around the court. */
static inline int g64hp_wall_contact(G64HPBall *b) {
    int hit = 0;
    float xmax = G64HP_WALL_X - G64HP_BALL_R;
    float zmin = G64HP_WALL_Z0 + G64HP_BALL_R, zmax = G64HP_WALL_Z1 - G64HP_BALL_R;
    if (b->pos.x > xmax) {
        b->pos.x = xmax;
        if (b->vel.x > 0.0f)
            b->vel.x = -b->vel.x * G64HP_WALL_BOUNCE;
        hit = 1;
    } else if (b->pos.x < -xmax) {
        b->pos.x = -xmax;
        if (b->vel.x < 0.0f)
            b->vel.x = -b->vel.x * G64HP_WALL_BOUNCE;
        hit = 1;
    }
    if (b->pos.z > zmax) {
        b->pos.z = zmax;
        if (b->vel.z > 0.0f)
            b->vel.z = -b->vel.z * G64HP_WALL_BOUNCE;
        hit = 1;
    } else if (b->pos.z < zmin) {
        b->pos.z = zmin;
        if (b->vel.z < 0.0f)
            b->vel.z = -b->vel.z * G64HP_WALL_BOUNCE;
        hit = 1;
    }
    return hit;
}

/* Pushes the ball out of a surface along the unit normal n, to the distance d from the surface point q. The velocity
   part along n, when it points into the surface, turns around times bounce. The rest is kept times slide. */
static inline void g64hp_push_out(G64HPBall *b, G64HPVec q, G64HPVec n, float d, float bounce, float slide) {
    float vn = g64hp_dot(b->vel, n);
    b->pos = g64hp_add(q, g64hp_scale(n, d));
    if (vn < 0.0f) {
        G64HPVec vt = g64hp_sub(b->vel, g64hp_scale(n, vn));
        b->vel = g64hp_add(g64hp_scale(vt, slide), g64hp_scale(n, -vn * bounce));
    }
}

/* A box in x, y and z, against the ball's sphere. Outside the box, the ball touches it when the box's nearest point
   is nearer than the ball's radius. A center inside the box goes out by the side it is nearest to. */
static inline int g64hp_box_contact(G64HPBall *b, G64HPVec lo, G64HPVec hi, float bounce) {
    G64HPVec c = b->pos, q, n;
    float d2, d;
    q.x = g64hp_clampf(c.x, lo.x, hi.x);
    q.y = g64hp_clampf(c.y, lo.y, hi.y);
    q.z = g64hp_clampf(c.z, lo.z, hi.z);
    n = g64hp_sub(c, q);
    d2 = g64hp_dot(n, n);
    if (d2 >= G64HP_BALL_R * G64HP_BALL_R)
        return 0;
    if (d2 > 0.0f) {
        d = g64hp_sqrt(d2);
        g64hp_push_out(b, q, g64hp_scale(n, 1.0f / d), G64HP_BALL_R, bounce, 1.0f);
        return 1;
    } else {
        /* The center is inside: the smallest of the six ways out. */
        float pen[6];
        int i, best = 0;
        pen[0] = c.x - lo.x;
        pen[1] = hi.x - c.x;
        pen[2] = c.y - lo.y;
        pen[3] = hi.y - c.y;
        pen[4] = c.z - lo.z;
        pen[5] = hi.z - c.z;
        for (i = 1; i < 6; i++)
            if (pen[i] < pen[best])
                best = i;
        n = g64hp_vec(0.0f, 0.0f, 0.0f);
        q = c;
        switch (best) {
        case 0: n.x = -1.0f; q.x = lo.x; break;
        case 1: n.x = 1.0f; q.x = hi.x; break;
        case 2: n.y = -1.0f; q.y = lo.y; break;
        case 3: n.y = 1.0f; q.y = hi.y; break;
        case 4: n.z = -1.0f; q.z = lo.z; break;
        default: n.z = 1.0f; q.z = hi.z; break;
        }
        g64hp_push_out(b, q, n, G64HP_BALL_R, bounce, 1.0f);
        return 1;
    }
}

/* The box of hoop's backboard. Its face toward the court is at x = +-298. */
static inline void g64hp_board_box(int hoop, G64HPVec *lo, G64HPVec *hi) {
    float x0 = G64HP_BOARD_X, x1 = G64HP_BOARD_X + G64HP_BOARD_DEPTH;
    if (hoop) {
        float t = x0;
        x0 = -x1;
        x1 = -t;
    }
    *lo = g64hp_vec(x0, G64HP_BOARD_Y0, G64HP_BOARD_Z0);
    *hi = g64hp_vec(x1, G64HP_BOARD_Y1, G64HP_BOARD_Z1);
}

static inline int g64hp_board_contact(G64HPBall *b, int hoop) {
    G64HPVec lo, hi;
    g64hp_board_box(hoop, &lo, &hi);
    return g64hp_box_contact(b, lo, hi, G64HP_BOARD_BOUNCE);
}

/* The rim: a flat circle of tube. The tube's nearest point is on the circle, in the direction of the ball's center
   from the rim's center in x and z. The ball touches the rim when that point is nearer than its radius plus the
   tube's. */
static inline int g64hp_rim_contact(G64HPBall *b, int hoop) {
    G64HPVec rim = g64hp_rim(hoop), q, n;
    float dx = b->pos.x - rim.x, dz = b->pos.z - rim.z, h = g64hp_sqrt(dx * dx + dz * dz), d;
    const float reach = G64HP_BALL_R + G64HP_RIM_TUBE;
    /* On the rim's axis every point of the circle is 14 away: no contact. */
    if (h <= 0.0f)
        return 0;
    q = g64hp_vec(rim.x + dx * G64HP_RIM_R / h, rim.y, rim.z + dz * G64HP_RIM_R / h);
    n = g64hp_sub(b->pos, q);
    d = g64hp_len(n);
    if (d >= reach || d <= 0.0f)
        return 0;
    g64hp_push_out(b, q, g64hp_scale(n, 1.0f / d), reach, G64HP_RIM_BOUNCE, G64HP_RIM_SLIDE);
    return 1;
}

/* A basket: the ball's center went down through the rim's height within G64HP_MAKE_R of its center (at the place
   where it crossed). Returns the G64HP_MADE bit of the hoop, or 0. */
static inline int g64hp_make_test(G64HPVec from, G64HPVec to) {
    int hoop;
    float t, x, z;
    if (!(from.y > G64HP_RIM_Y && to.y <= G64HP_RIM_Y))
        return 0;
    t = (from.y - G64HP_RIM_Y) / (from.y - to.y);
    x = from.x + (to.x - from.x) * t;
    z = from.z + (to.z - from.z) * t;
    for (hoop = 0; hoop < 2; hoop++) {
        G64HPVec rim = g64hp_rim(hoop);
        float dx = x - rim.x, dz = z - rim.z;
        if (dx * dx + dz * dz < G64HP_MAKE_R * G64HP_MAKE_R)
            return hoop ? G64HP_MADE1 : G64HP_MADE0;
    }
    return 0;
}

/* The number of substeps for a frame's velocity. */
static inline int g64hp_substeps(G64HPVec vel) {
    int n = (int)(g64hp_len(vel) / G64HP_SUBSTEP_LEN) + 1;
    return n < G64HP_SUBSTEPS ? G64HP_SUBSTEPS : n > G64HP_SUBSTEPS_MAX ? G64HP_SUBSTEPS_MAX : n;
}

/* One frame of a free ball: gravity, then the move in substeps with the contacts after each. Returns the
   G64HP_HIT_ and G64HP_MADE bits. After a basket the ball keeps G64HP_MAKE_SLOW of its speed in x and z. */
static inline int g64hp_ball_step(G64HPBall *b) {
    int flags = 0, i, n;
    b->vel.y -= G64HP_GRAVITY;
    n = g64hp_substeps(b->vel);
    for (i = 0; i < n; i++) {
        G64HPVec from = b->pos;
        int made;
        /* Each substep's part from the velocity as it is now: a contact in an earlier substep changes it. */
        b->pos.x += b->vel.x / (float)n;
        b->pos.y += b->vel.y / (float)n;
        b->pos.z += b->vel.z / (float)n;
        made = g64hp_make_test(from, b->pos);
        if (made && b->vel.y < 0.0f && !(flags & G64HP_MADE)) {
            flags |= made;
            b->vel.x *= G64HP_MAKE_SLOW;
            b->vel.z *= G64HP_MAKE_SLOW;
        }
        if (g64hp_rim_contact(b, 0) | g64hp_rim_contact(b, 1))
            flags |= G64HP_HIT_RIM;
        if (g64hp_board_contact(b, 0) | g64hp_board_contact(b, 1))
            flags |= G64HP_HIT_BOARD;
        if (g64hp_wall_contact(b))
            flags |= G64HP_HIT_WALL;
        if (g64hp_floor_contact(b))
            flags |= G64HP_HIT_FLOOR;
    }
    return flags;
}

/* Shots and passes. */

/* The velocity that takes a ball from p0 to target in exactly n frames of g64hp_ball_step without contacts. */
static inline G64HPVec g64hp_solve(G64HPVec p0, G64HPVec target, int n) {
    float fn = (float)(n < 1 ? 1 : n);
    G64HPVec v;
    v.x = (target.x - p0.x) / fn;
    v.z = (target.z - p0.z) / fn;
    v.y = (target.y - p0.y + G64HP_GRAVITY * fn * (fn + 1.0f) * 0.5f) / fn;
    return v;
}

/* Where a ball launched at vel from p0 is after n frames without contacts. */
static inline G64HPVec g64hp_flight_pos(G64HPVec p0, G64HPVec vel, int n) {
    float fn = (float)n;
    return g64hp_vec(p0.x + vel.x * fn, p0.y + vel.y * fn - G64HP_GRAVITY * fn * (fn + 1.0f) * 0.5f,
                     p0.z + vel.z * fn);
}

/* A shot's flight in frames: 16 + d / 14 for the distance d in x and z, 14 to 46. With at most 34 (the design's
   first number) the flat flights of shots from 410 or farther hit the front rim and never went in. */
static inline int g64hp_shot_frames(float d) {
    int n = 16 + (int)(d / 14.0f);
    return n < G64HP_SHOT_MIN ? G64HP_SHOT_MIN : n > G64HP_SHOT_MAX ? G64HP_SHOT_MAX : n;
}

/* A made shot's target: 1 above the rim's center. */
static inline G64HPVec g64hp_make_target(int hoop) {
    G64HPVec t = g64hp_rim(hoop);
    t.y += 1.0f;
    return t;
}

/* A missed shot's target from the shooter at from: along the shot's line in x and z, offset units past the rim's
   center (a negative offset is short of it, on the front of the rim), and side units to the side; 1 above the rim.
   Every offset of 12 to 18 hits iron or the board. Many still go in: about 1 in 5 short of the rim, 1 in 10 to its
   side, and 1 in 2 past it (the board stops the ball above the hoop). g64hp_miss_shot picks a miss that stays out. */
static inline G64HPVec g64hp_miss_target(G64HPVec from, int hoop, float offset, float side) {
    G64HPVec rim = g64hp_rim(hoop), f = g64hp_dir_xz(from, rim);
    if (f.x == 0.0f && f.z == 0.0f)
        f = g64hp_vec(hoop ? -1.0f : 1.0f, 0.0f, 0.0f);
    return g64hp_vec(rim.x + f.x * offset - f.z * side, rim.y + 1.0f, rim.z + f.z * offset + f.x * side);
}

/* A missed shot's target on the board's face beside the rim, at 10 above it: side units (12 to 18) plus 6 from the
   rim's center in z, on the side away from the shooter. It bounces off the board and away from the hoop. */
static inline G64HPVec g64hp_board_target(G64HPVec from, int hoop, float side) {
    G64HPVec rim = g64hp_rim(hoop);
    float s = from.z >= rim.z ? -1.0f : 1.0f, x = G64HP_BOARD_X - G64HP_BALL_R;
    return g64hp_vec(hoop ? -x : x, rim.y + 10.0f, rim.z + s * (side + 6.0f));
}

/* A shot from near the rim needs a high start: within G64HP_LAYUP_R of the rim's center in x and z, a ball that
   starts below G64HP_LAYUP_Y rises into the rim from below. A layup or a jump shot there leaves the glove at its
   jump's top. */
#define G64HP_LAYUP_R 32.0f
#define G64HP_LAYUP_Y (60.0f + G64HP_RISE)

/* The height a shot from (x, z) at the hoop should start at, from the holder's ball height y. */
static inline float g64hp_release_y(G64HPVec from, int hoop, float y) {
    if (g64hp_dist2_xz(from, g64hp_rim(hoop)) < G64HP_LAYUP_R * G64HP_LAYUP_R && y < G64HP_LAYUP_Y)
        return G64HP_LAYUP_Y;
    return y;
}

/* The shot from p0 at the target: its velocity, and its flight in frames as the return value. */
static inline int g64hp_shoot(G64HPVec p0, G64HPVec target, G64HPVec *vel) {
    int n = g64hp_shot_frames(g64hp_dist_xz(p0, target));
    *vel = g64hp_solve(p0, target, n);
    return n;
}

/* A missed shot from p0 at the hoop: its velocity, and its flight in frames as the return value. It takes two
   numbers from r: a way (short of the rim, its left, its right, or the board) and an offset of 12 to 18. Each way
   from that one on is run with g64hp_ball_step until one hits the rim or the board and stays out. The board's way
   is taken without a run: no measured shot of it went in. */
static inline int g64hp_miss_shot(G64HPRng *r, G64HPVec p0, int hoop, G64HPVec *vel);

/* A pass's flight in frames for the distance d: d / 11, at least 6. */
static inline int g64hp_pass_frames(float d) {
    int n = (int)(d / 11.0f);
    return n < G64HP_PASS_MIN ? G64HP_PASS_MIN : n;
}

/* A pass from p0 to a receiver at to, moving at rvel a frame: the ball arrives at the receiver's place after the
   flight (led by rvel times the flight) at the height y. Writes the velocity and the target. Returns the flight. */
static inline int g64hp_pass(G64HPVec p0, G64HPVec to, G64HPVec rvel, float y, G64HPVec *vel, G64HPVec *target) {
    int n = g64hp_pass_frames(g64hp_dist_xz(p0, to));
    G64HPVec t = g64hp_vec(to.x + rvel.x * (float)n, y, to.z + rvel.z * (float)n);
    g64hp_clamp_court(&t, 0);
    *vel = g64hp_solve(p0, t, n);
    if (target)
        *target = t;
    return n;
}

/* The landing: runs a copy of the ball with g64hp_ball_step until its center is below height while going down, for
   at most max frames. Writes that place. Returns the frames it took, or -1 when max frames were not enough (then
   the place after max frames). */
static inline int g64hp_predict(const G64HPBall *ball, float height, int max, G64HPVec *where) {
    G64HPBall b = *ball;
    int i;
    for (i = 1; i <= max; i++) {
        g64hp_ball_step(&b);
        if (b.pos.y < height && b.vel.y <= 0.0f) {
            *where = b.pos;
            return i;
        }
    }
    *where = b.pos;
    return -1;
}

/* The chance of a shot before the human's meter and the bot's difficulty (section 5), for the distance d in x and z
   to the rim's center: a layup under 40, a two to 150, a three beyond. */
static inline float g64hp_base_chance(float d) {
    float c;
    if (d < 40.0f)
        return 0.72f;
    if (d <= 150.0f)
        return 0.58f - (d - 40.0f) * 0.0018f;
    c = 0.40f - (d - 150.0f) * 0.0022f;
    return c < 0.08f ? 0.08f : c;
}

#define G64HP_CONTEST_CLOSE 22.0f
#define G64HP_CONTEST_NEAR 40.0f
#define G64HP_AIR_BONUS 1.08f
#define G64HP_FIRE_BONUS 0.3f
#define G64HP_CHANCE_CAP 0.97f
/* The human's meter and the bots' difficulty, as factors. */
#define G64HP_METER_PERFECT 1.25f
#define G64HP_METER_NORMAL 1.0f
#define G64HP_METER_EARLY 0.8f
#define G64HP_METER_LATE 0.7f
#define G64HP_EASY 0.8f
#define G64HP_NORMAL 1.0f
#define G64HP_HARD 1.1f

/* The meter's factor for a release at meter m (frames): 6 to 9 perfect, 3 to 5 or 10 to 12 normal, under 3 early;
   above 12 the late factor (the shot goes by itself at 16). */
static inline float g64hp_meter_factor(int m) {
    if (m >= 6 && m <= 9)
        return G64HP_METER_PERFECT;
    if (m >= 3 && m <= 12)
        return G64HP_METER_NORMAL;
    return m < 3 ? G64HP_METER_EARLY : G64HP_METER_LATE;
}

/* A shot's chance: the base for the distance d, times the contest by the nearest opponent at contest (in x and z),
   times the jump shot's bonus when air is set, times factor (the meter's or the difficulty's, or both multiplied),
   plus bonus (G64HP_FIRE_BONUS for FIRE or a hot streak, or 0). A perfect release (perfect set) is hurt less by the
   contest. At most G64HP_CHANCE_CAP, at least 0. */
static inline float g64hp_shot_chance(float d, float contest, int air, float factor, float bonus, int perfect) {
    float c = g64hp_base_chance(d);
    if (contest < G64HP_CONTEST_CLOSE)
        c *= perfect ? 0.75f : 0.55f;
    else if (contest < G64HP_CONTEST_NEAR)
        c *= perfect ? 0.9f : 0.78f;
    if (air)
        c *= G64HP_AIR_BONUS;
    c = c * factor + bonus;
    return c > G64HP_CHANCE_CAP ? G64HP_CHANCE_CAP : c < 0.0f ? 0.0f : c;
}

/* The dribble's height above the floor (the ball's center) at frame f: a bounce every 10 frames. */
static inline float g64hp_dribble_y(uint32_t f) {
    float u = ((float)(int)(f % 10u) - 5.0f) / 5.0f;
    return G64HP_BALL_R + 22.0f * (1.0f - u * u);
}

/* Random numbers. */

static inline void g64hp_rng_seed(G64HPRng *r, uint32_t seed) {
    r->s = seed;
}

static inline uint32_t g64hp_rng_next(G64HPRng *r) {
    uint32_t z;
    r->s += 0x9E3779B9u;
    z = r->s;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
}

/* An integer from lo to hi, both included. */
static inline int g64hp_rng_range(G64HPRng *r, int lo, int hi) {
    if (hi <= lo)
        return lo;
    return lo + (int)(g64hp_rng_next(r) % (uint32_t)(hi - lo + 1));
}

/* A number from 0 up to (not including) 1, with 24 bits. */
static inline float g64hp_rng_float(G64HPRng *r) {
    return (float)(g64hp_rng_next(r) >> 8) * (1.0f / 16777216.0f);
}

/* 1 with the chance p (0 to 1). */
static inline int g64hp_rng_chance(G64HPRng *r, float p) {
    return g64hp_rng_float(r) < p;
}

/* The bots' geometry. Places are compared in x and z. A mask's bit i allows place i (at most 32 places). */

/* The allowed place nearest to from. Writes its distance when dist is not NULL (G64HP_NOBODY with none). Returns its
   index, or -1. Ties go to the lower index. */
static inline int g64hp_nearest(G64HPVec from, const G64HPVec *pts, int n, uint32_t mask, float *dist) {
    int i, best = -1;
    float bd = 0.0f;
    for (i = 0; i < n && i < 32; i++) {
        float d;
        if (!(mask & (1u << i)))
            continue;
        d = g64hp_dist2_xz(from, pts[i]);
        if (best < 0 || d < bd) {
            best = i;
            bd = d;
        }
    }
    if (dist)
        *dist = best < 0 ? G64HP_NOBODY : g64hp_sqrt(bd);
    return best;
}

/* How open a place is: the distance to the nearest opponent (the places in mask), or G64HP_NOBODY. */
static inline float g64hp_openness(G64HPVec at, const G64HPVec *pts, int n, uint32_t opponents) {
    float d;
    g64hp_nearest(at, pts, n, opponents, &d);
    return d;
}

/* The place dist from man toward the hoop (a defender's spot between his man and the hoop). y is man's. */
static inline G64HPVec g64hp_between(G64HPVec man, G64HPVec hoop, float dist) {
    G64HPVec f = g64hp_dir_xz(man, hoop);
    return g64hp_vec(man.x + f.x * dist, man.y, man.z + f.z * dist);
}

/* Whether other is in front of pos on the way to goal: ahead of pos, not past goal, and within half of the line. */
static inline int g64hp_in_front(G64HPVec pos, G64HPVec goal, G64HPVec other, float half) {
    G64HPVec f = g64hp_dir_xz(pos, goal);
    float rx = other.x - pos.x, rz = other.z - pos.z;
    float along = rx * f.x + rz * f.z, side = rz * f.x - rx * f.z;
    if (along <= 0.0f || along > g64hp_dist_xz(pos, goal))
        return 0;
    return side < half && side > -half;
}

/* An aim point that goes around a defender in front of pos on the way to goal: beside the defender, offset units
   to the side away from him. With no defender in the way (within offset of the line), the goal itself. */
static inline G64HPVec g64hp_dodge(G64HPVec pos, G64HPVec goal, G64HPVec defender, float offset) {
    G64HPVec f = g64hp_dir_xz(pos, goal);
    float rx = defender.x - pos.x, rz = defender.z - pos.z;
    float along = rx * f.x + rz * f.z, side = rz * f.x - rx * f.z, s;
    if (!g64hp_in_front(pos, goal, defender, offset))
        return goal;
    /* The side away from the defender: the line's left (+) when he is on its right, and the other way. */
    s = side >= 0.0f ? -offset : offset;
    return g64hp_vec(pos.x + f.x * along - f.z * s, goal.y, pos.z + f.z * along + f.x * s);
}

/* The allowed place most in the direction dir (x and z, any length) from from: the largest cosine. Places at from
   itself or behind it (cosine 0 or less) are not chosen. Returns the index, or -1. */
static inline int g64hp_pick_dir(G64HPVec from, G64HPVec dir, const G64HPVec *pts, int n, uint32_t mask) {
    int i, best = -1;
    float bc = 0.0f, dl = g64hp_sqrt(dir.x * dir.x + dir.z * dir.z);
    if (dl <= 0.0f)
        return -1;
    for (i = 0; i < n && i < 32; i++) {
        float d, c;
        if (!(mask & (1u << i)))
            continue;
        d = g64hp_dist_xz(from, pts[i]);
        if (d <= 0.0f)
            continue;
        c = ((pts[i].x - from.x) * dir.x + (pts[i].z - from.z) * dir.z) / (d * dl);
        if (c > bc) {
            best = i;
            bc = c;
        }
    }
    return best;
}

/* The wanted velocity (x and z) toward target, at most max a frame: it arrives in one frame when nearer. */
static inline G64HPVec g64hp_want(G64HPVec pos, G64HPVec target, float max) {
    float dx = target.x - pos.x, dz = target.z - pos.z, d = g64hp_sqrt(dx * dx + dz * dz);
    if (d <= max)
        return g64hp_vec(dx, 0.0f, dz);
    return g64hp_vec(dx * max / d, 0.0f, dz * max / d);
}

/* One frame of a body's velocity (x and z) toward the wanted velocity: vel += (want - vel) * k. */
static inline void g64hp_approach(G64HPVec *vel, G64HPVec want, float k) {
    vel->x += (want.x - vel->x) * k;
    vel->z += (want.z - vel->z) * k;
}

static inline int g64hp_miss_shot(G64HPRng *r, G64HPVec p0, int hoop, G64HPVec *vel) {
    int way = g64hp_rng_range(r, 0, 3), i, n = 0;
    float o = (float)g64hp_rng_range(r, 12, 18);
    for (i = 0; i < 4; i++, way = (way + 1) & 3) {
        G64HPVec t;
        G64HPBall b;
        int k, all = 0;
        if (way == 0)
            t = g64hp_miss_target(p0, hoop, -o, 0.0f);
        else if (way == 1)
            t = g64hp_miss_target(p0, hoop, 0.0f, o);
        else if (way == 2)
            t = g64hp_miss_target(p0, hoop, 0.0f, -o);
        else
            t = g64hp_board_target(p0, hoop, o);
        b.pos = p0;
        n = g64hp_shoot(p0, t, &b.vel);
        *vel = b.vel;
        if (way == 3)
            break;
        for (k = 0; k < n + 60 && !(all & G64HP_MADE); k++)
            all |= g64hp_ball_step(&b);
        if (!(all & G64HP_MADE) && (all & (G64HP_HIT_RIM | G64HP_HIT_BOARD)))
            break;
    }
    return n;
}

/* ---- The sim variant (Basketball Sim) */

/* The sim's base chance for the distance d to the rim's center: a layup or a hook under 40, then less with distance,
   and faster beyond 100 and beyond the arc. */
static inline float g64hp_sim_base(float d) {
    float c;
    if (d < 40.0f)
        return 0.80f;
    if (d < 100.0f)
        return 0.52f - (d - 40.0f) * 0.0010f;
    if (d < 150.0f)
        return 0.46f - (d - 100.0f) * 0.0016f;
    c = 0.36f - (d - 150.0f) * 0.0040f;
    return c < 0.05f ? 0.05f : c;
}

/* The release's timing for B held m frames: 6 to 9 near the jump's top, 3 to 5 or 10 to 12 fair, under 3 early, and
   late above 12 (the shot goes by itself at 16). */
static inline float g64hp_sim_timing(int m) {
    if (m >= 6 && m <= 9)
        return 1.08f;
    if (m >= 3 && m <= 12)
        return 1.0f;
    return m < 3 ? 0.85f : 0.80f;
}

/* A sim shot's chance. d: the distance to the rim's center. gap: the nearest defender's distance over his reach,
   already doubled for one behind the shooter and shortened for one with hands up. speed: the shooter's speed at the
   release, a frame. air: a jump shot. timing: g64hp_sim_timing's, or 1 for a bot. factor: the bots' difficulty, or 1.
   From 0.02 to 0.92. */
static inline float g64hp_sim_chance(float d, float gap, float speed, int air, float timing, float factor) {
    float c = g64hp_sim_base(d);
    if (gap < 18.0f)
        c *= 0.55f;
    else if (gap < 30.0f)
        c *= 0.72f;
    else if (gap < 45.0f)
        c *= 0.88f;
    if (d >= 40.0f) {
        if (speed >= 3.0f)
            c *= 0.82f;
        else if (speed >= 1.0f)
            c *= 0.94f;
        if (!air)
            c *= 0.96f;
    }
    c = c * timing * factor;
    return c > 0.92f ? 0.92f : c < 0.02f ? 0.02f : c;
}

/* A sim miss from p0: as g64hp_miss_shot, with an offset by distance. Shots from under 100 miss by 12 to 14, from
   under the arc by 12 to 16, threes by 15 to 18: a long miss bounces farther. It takes the same two numbers from r.
   Every way is run, the board's too, until one hits the rim or the board and stays out. */
static inline int g64hp_sim_miss(G64HPRng *r, G64HPVec p0, int hoop, G64HPVec *vel) {
    float d = g64hp_dist_xz(p0, g64hp_rim(hoop));
    int lo = d < 100.0f ? 12 : d < 150.0f ? 12 : 15, hi = d < 100.0f ? 14 : d < 150.0f ? 16 : 18;
    int way = g64hp_rng_range(r, 0, 3), i, n = 0;
    float o = (float)g64hp_rng_range(r, lo, hi);
    for (i = 0; i < 4; i++, way = (way + 1) & 3) {
        G64HPVec t;
        G64HPBall b;
        int k, all = 0;
        if (way == 0)
            t = g64hp_miss_target(p0, hoop, -o, 0.0f);
        else if (way == 1)
            t = g64hp_miss_target(p0, hoop, 0.0f, o);
        else if (way == 2)
            t = g64hp_miss_target(p0, hoop, 0.0f, -o);
        else
            t = g64hp_board_target(p0, hoop, o);
        b.pos = p0;
        n = g64hp_shoot(p0, t, &b.vel);
        *vel = b.vel;
        for (k = 0; k < n + 60 && !(all & G64HP_MADE); k++)
            all |= g64hp_ball_step(&b);
        if (!(all & G64HP_MADE) && (all & (G64HP_HIT_RIM | G64HP_HIT_BOARD)))
            break;
    }
    return n;
}

/* 1 when the ball is out of bounds: low (its center under two radii) and outside the lines. */
static inline int g64hp_out(G64HPVec ball) {
    if (ball.y >= 2.0f * G64HP_BALL_R)
        return 0;
    return ball.x > G64HP_COURT_X || ball.x < -G64HP_COURT_X || ball.z < G64HP_COURT_Z0 || ball.z > G64HP_COURT_Z1;
}

#endif
