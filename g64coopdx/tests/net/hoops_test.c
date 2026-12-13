/* The basketball mode's physics and geometry without the game (weemitt/src/game/g64hoopsphys.h): the shot solver,
 * baskets, misses off the rim, the floor, the board, the walls, no pass through the rim at shot speed, the landing
 * prediction, the shot's chance, the random numbers and the bots' geometry, and the Basketball Sim's higher hoops.
 * make hoops-unit runs it; make test does too. */
#include <stdio.h>

/* The hoops' rise (G64HP_RISE): 0 as in the arcade game, and 14 as in the Basketball Sim for risen(). */
static float testRise;
#define G64HP_RISE testRise
#include "../../weemitt/src/game/g64hoopsphys.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static int near(float a, float b, float eps) {
    return a - b < eps && b - a < eps;
}

static int near_vec(G64HPVec a, G64HPVec b, float eps) {
    return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
}

/* Runs a ball for up to frames frames. Returns all flags seen; *first_made is the frame of the first basket (0 for
   none). */
static int run(G64HPBall *b, int frames, int *first_made) {
    int i, all = 0;
    if (first_made)
        *first_made = 0;
    for (i = 1; i <= frames; i++) {
        int f = g64hp_ball_step(b);
        if ((f & G64HP_MADE) && first_made && !*first_made)
            *first_made = i;
        all |= f;
    }
    return all;
}

/* The solver: in free flight (high above everything, away from the court) the ball is on its target after n frames,
   for short and long flights, and also with more than 2 substeps. */
static void solver(void) {
    static const float from[][3] = {{0, 400, 1300}, {-300, 300, 1150}, {100, 600, 1450}, {0, 400, 1300}};
    static const float to[][3] = {{30, 400, 1310}, {300, 420, 1450}, {-200, 500, 1140}, {0, 900, 1300}};
    static const int frames[] = {14, 34, 20, 30};
    int i, ok = 1, many = 0;
    for (i = 0; i < 4; i++) {
        G64HPBall b;
        G64HPVec t = g64hp_vec(to[i][0], to[i][1], to[i][2]);
        int k;
        b.pos = g64hp_vec(from[i][0], from[i][1], from[i][2]);
        b.vel = g64hp_solve(b.pos, t, frames[i]);
        /* High above the court, inside the walls: no contact anywhere on the way. */
        many |= g64hp_substeps(b.vel) > 2;
        for (k = 0; k < frames[i]; k++)
            if (g64hp_ball_step(&b) != 0)
                ok = 0;
        if (!near_vec(b.pos, t, 0.05f)) {
            printf("     flight %d ends at %.4f %.4f %.4f\n", i, b.pos.x, b.pos.y, b.pos.z);
            ok = 0;
        }
        if (!near_vec(g64hp_flight_pos(g64hp_vec(from[i][0], from[i][1], from[i][2]),
                                       g64hp_solve(g64hp_vec(from[i][0], from[i][1], from[i][2]), t, frames[i]),
                                       frames[i]),
                      t, 0.05f))
            ok = 0;
    }
    check(ok, "solver: the ball is on its target after n frames in free flight");
    check(many, "solver: also with more than 2 substeps");
    check(g64hp_shot_frames(0) == 16 && g64hp_shot_frames(140) == 26 && g64hp_shot_frames(1000) == 46,
          "solver: a shot's flight is 16 + d / 14, at most 46");
    check(g64hp_pass_frames(10) == 6 && g64hp_pass_frames(220) == 20, "solver: a pass's flight is d / 11, at least 6");
}

/* A shot aimed at the rim center from p0: returns the flags; *frame the basket's frame. */
static int shot(G64HPVec p0, int hoop, int *made_frame, int *n) {
    G64HPBall b;
    b.pos = p0;
    *n = g64hp_shoot(p0, g64hp_make_target(hoop), &b.vel);
    return run(&b, *n + 30, made_frame);
}

static void baskets(void) {
    static const float spots[][2] = {{150, 1300}, {60, 1240}, {200, 1400}, {-30, 1300}, {250, 1300}, {240, 1180},
                                     {100, 1450}, {270, 1290}};
    int i, all = 1, swish = 1, hoop1 = 1, n, frame;
    for (i = 0; i < 8; i++) {
        G64HPVec p0 = g64hp_vec(spots[i][0], 40, spots[i][1]);
        int f;
        p0.y = g64hp_release_y(p0, 0, p0.y);
        f = shot(p0, 0, &frame, &n);
        if (!(f & G64HP_MADE0) || (f & G64HP_MADE1)) {
            printf("     shot from %.0f %.0f: flags 0x%x\n", p0.x, p0.z, f);
            all = 0;
        }
        /* It crosses the rim's height between frame n and n + 1 (aimed 1 above the rim). */
        if (frame != n + 1)
            swish = 0;
        p0.x = -p0.x;
        f = shot(p0, 1, &frame, &n);
        if (!(f & G64HP_MADE1) || (f & G64HP_MADE0))
            hoop1 = 0;
    }
    check(all, "basket: shots at the rim's center from 8 places go in (a layup from its release height)");
    check(swish, "basket: and they go in at the frame after the solver's n");
    check(hoop1, "basket: the same at hoop 1 counts for hoop 1");
    {
        /* A swish touches nothing before it is in. */
        G64HPBall b;
        int k, f = 0, n2;
        b.pos = g64hp_vec(150, 40, 1300);
        n2 = g64hp_shoot(b.pos, g64hp_make_target(0), &b.vel);
        for (k = 0; k <= n2; k++)
            f |= g64hp_ball_step(&b);
        check((f & G64HP_MADE0) && !(f & (G64HP_HIT_RIM | G64HP_HIT_BOARD)),
              "basket: a straight shot from 132 out is a swish: no rim, no board");
        /* After the basket it drops nearly straight down below the rim. */
        for (k = 0; k < 3; k++)
            g64hp_ball_step(&b);
        check(b.pos.y < 40 && g64hp_dist_xz(b.pos, g64hp_rim(0)) < 8, "basket: after it, the ball drops below the rim");
    }
    {
        /* Under the rim from the holder's height the ball rises into the rim; from the release height it goes in. */
        G64HPVec p0 = g64hp_vec(262, 40, 1300);
        int f, n2, fr;
        f = shot(p0, 0, &fr, &n2);
        check(!(f & G64HP_MADE) && (f & G64HP_HIT_RIM), "layup: from 20 out at height 40 it hits the rim from below");
        p0.y = g64hp_release_y(p0, 0, p0.y);
        f = shot(p0, 0, &fr, &n2);
        check(p0.y == G64HP_LAYUP_Y && (f & G64HP_MADE0), "layup: from the release height 60 it goes in");
        p0 = g64hp_vec(100, 40, 1300);
        check(g64hp_release_y(p0, 0, 40) == 40, "layup: farther out the release height is the holder's");
    }
    {
        /* A ball that goes up through the hoop from below is no basket. */
        G64HPBall b;
        b.pos = g64hp_vec(282, 30, 1300);
        b.vel = g64hp_vec(0, 8, 0);
        check(!(run(&b, 6, 0) & G64HP_MADE), "basket: up through the hoop is no basket");
    }
}

static void misses(void) {
    static const float spots[][2] = {{150, 1300}, {60, 1240}, {200, 1400}, {-30, 1300}, {100, 1450}, {250, 1200},
                                     {240, 1300}, {0, 1160}};
    static const char *names[] = {"short of the rim", "past the rim", "to the left", "to the right"};
    int way, made[4], iron = 1;
    for (way = 0; way < 4; way++) {
        int i, off, total = 0;
        made[way] = 0;
        for (i = 0; i < 8; i++)
            for (off = 12; off <= 18; off++) {
                G64HPBall b;
                G64HPVec p0 = g64hp_vec(spots[i][0], 40, spots[i][1]), t;
                int f;
                float o = (float)off;
                t = way == 0   ? g64hp_miss_target(p0, 0, -o, 0)
                    : way == 1 ? g64hp_miss_target(p0, 0, o, 0)
                    : way == 2 ? g64hp_miss_target(p0, 0, 0, o)
                               : g64hp_miss_target(p0, 0, 0, -o);
                b.pos = p0;
                g64hp_shoot(p0, t, &b.vel);
                f = run(&b, 80, 0);
                made[way] += (f & G64HP_MADE) != 0;
                iron &= (f & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) != 0;
                total++;
            }
        printf("     misses aimed %s: %d of %d went in\n", names[way], made[way], total);
    }
    check(iron, "miss: every shot aimed 12 to 18 off the center hits the rim or the board");
    check(made[0] <= 5 && made[2] <= 5 && made[3] <= 5, "miss: short of the rim or to its side, at most 5 of 56 go in");
    {
        /* Aimed 14 short: off the front of the rim, and out. */
        G64HPBall b;
        G64HPVec p0 = g64hp_vec(150, 40, 1300);
        int f;
        b.pos = p0;
        g64hp_shoot(p0, g64hp_miss_target(p0, 0, -14, 0), &b.vel);
        f = run(&b, 60, 0);
        check((f & G64HP_HIT_RIM) && !(f & G64HP_MADE), "miss: aimed at the front rim, it hits iron and does not go in");
        check(g64hp_dist_xz(b.pos, g64hp_rim(0)) > 40, "miss: and it bounces out, away from the hoop");
    }
}

/* A shooter's place for a grid: d from the rim's center in x and z, toward the court, turned by angle a (in steps
   of 0.15 radians, a sine and cosine from their series), at height y. 0 when it is off the gloves' bounds. */
static int grid_spot(int hoop, int d, int a, int y, G64HPVec *p) {
    float t = (float)a * 0.15f, t2 = t * t;
    float c = 1 - t2 / 2 + t2 * t2 / 24, s = t - t * t2 / 6 + t * t2 * t2 / 120;
    G64HPVec r = g64hp_rim(hoop);
    *p = g64hp_vec(r.x + (hoop ? c : -c) * (float)d, (float)y, r.z + s * (float)d);
    if (p->z < G64HP_BOUND_Z0 || p->z > G64HP_BOUND_Z1 || p->x < -G64HP_BOUND_X || p->x > G64HP_BOUND_X)
        return 0;
    p->y = g64hp_release_y(*p, hoop, p->y);
    return 1;
}

/* Made shots over the whole court: both hoops, every 5 units out to 520 (1 to 60 near the rim), heights from a
   standing glove's 36 to a high jump's 105, angles across the court. */
static void make_grid(void) {
    int hoop, d, y, a, total = 0, missed = 0;
    for (hoop = 0; hoop < 2; hoop++)
        for (d = 0; d <= 520; d += d < 60 ? 1 : 5)
            for (y = 36; y <= 105; y += 6)
                for (a = -9; a <= 9; a += 2) {
                    G64HPVec p0;
                    int f, n, frame;
                    if (!grid_spot(hoop, d, a, y, &p0))
                        continue;
                    f = shot(p0, hoop, &frame, &n);
                    total++;
                    if (!(f & (hoop ? G64HP_MADE1 : G64HP_MADE0))) {
                        if (missed < 5)
                            printf("     no basket: hoop %d from %.1f %.1f %.1f\n", hoop, p0.x, p0.y, p0.z);
                        missed++;
                    }
                }
    printf("     made shots: %d of %d went in\n", total - missed, total);
    check(missed == 0, "grid: every made shot within 520 goes in, at both hoops, from 36 to 105 high");
}

/* Missed shots over the same grid with g64hp_miss_shot: every one hits iron or the board and stays out. */
static void miss_grid(void) {
    int hoop, d, y, a, total = 0, made = 0, iron = 0, ways[4] = {0, 0, 0, 0};
    G64HPRng r;
    g64hp_rng_seed(&r, 7);
    for (hoop = 0; hoop < 2; hoop++)
        for (d = 0; d <= 520; d += d < 60 ? 2 : 10)
            for (y = 36; y <= 105; y += 9)
                for (a = -9; a <= 9; a += 3) {
                    G64HPVec p0;
                    G64HPBall b;
                    G64HPRng before = r;
                    int f, n;
                    if (!grid_spot(hoop, d, a, y, &p0))
                        continue;
                    b.pos = p0;
                    n = g64hp_miss_shot(&r, p0, hoop, &b.vel);
                    ways[g64hp_rng_range(&before, 0, 3)]++;
                    f = run(&b, n + 60, 0);
                    total++;
                    made += (f & G64HP_MADE) != 0;
                    iron += (f & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) != 0;
                }
    printf("     missed shots: %d of %d went in, %d hit iron or the board (first ways %d %d %d %d)\n", made, total,
           iron, ways[0], ways[1], ways[2], ways[3]);
    check(made == 0 && iron == total, "grid: every missed shot hits iron or the board and stays out, at both hoops");
}

static void floor_bounce(void) {
    G64HPBall b;
    float peak = 0, last = 1e9f;
    int i, falling = 0, peaks = 0, ok = 1, stopped = -1;
    b.pos = g64hp_vec(0, 100, 1300);
    b.vel = g64hp_vec(3, 0, 0);
    for (i = 0; i < 200; i++) {
        float y = b.pos.y;
        g64hp_ball_step(&b);
        if (b.pos.y < G64HP_BALL_R - 0.001f)
            ok = 0;
        if (b.pos.y < y)
            falling = 1;
        else if (falling && b.pos.y > y)
            falling = 0;
        if (!falling && b.pos.y > peak)
            peak = b.pos.y;
        if (falling && peak > 0) {
            if (peak >= last)
                ok = 0;
            last = peak;
            peak = 0;
            peaks++;
        }
        if (stopped < 0 && b.pos.y == G64HP_BALL_R && b.vel.x == 0 && b.vel.y == 0 && b.vel.z == 0)
            stopped = i;
    }
    check(ok && peaks >= 3, "floor: each bounce is lower than the one before, never under the floor");
    check(stopped >= 0, "floor: the ball comes to rest and stops");
    {
        G64HPVec at = b.pos;
        run(&b, 20, 0);
        check(at.x == b.pos.x && at.y == b.pos.y && at.z == b.pos.z && b.vel.y == 0, "floor: a resting ball stays where it is");
    }
}

static void board(void) {
    G64HPBall b;
    int f;
    /* Flat at the board's face, from the court's side, at the board's middle. */
    b.pos = g64hp_vec(270, 70, 1300);
    b.vel = g64hp_vec(6, 0.6f, 0);
    f = run(&b, 4, 0);
    check((f & G64HP_HIT_BOARD) && b.vel.x < 0 && near(b.vel.x, -3.6f, 0.01f) && b.pos.x <= 289.0f + 0.001f,
          "board: the ball turns back at 0.6 of its speed, in front of the face");
    b.pos = g64hp_vec(-270, 70, 1300);
    b.vel = g64hp_vec(-6, 0.6f, 2);
    f = run(&b, 4, 0);
    check((f & G64HP_HIT_BOARD) && near(b.vel.x, 3.6f, 0.01f) && near(b.vel.z, 2, 0.001f),
          "board: the same at hoop 1, and the speed along the face stays");
    /* Over the board's top edge: it goes past. */
    b.pos = g64hp_vec(270, 110, 1300);
    b.vel = g64hp_vec(6, 0.6f, 0);
    check(!(run(&b, 5, 0) & G64HP_HIT_BOARD), "board: a ball above the board passes over it");
    /* Fast at the board: it does not go through. */
    b.pos = g64hp_vec(250, 70, 1300);
    b.vel = g64hp_vec(30, 0.6f, 0);
    f = run(&b, 3, 0);
    check((f & G64HP_HIT_BOARD) && b.pos.x < G64HP_BOARD_X, "board: at 30 a frame it does not pass through");
}

static void walls(void) {
    G64HPBall b;
    int f;
    b.pos = g64hp_vec(0, 40, 1300);
    b.vel = g64hp_vec(0, 0.6f, 25);
    f = run(&b, 10, 0);
    check((f & G64HP_HIT_WALL) && b.vel.z < 0 && b.pos.z <= G64HP_WALL_Z1 - G64HP_BALL_R,
          "wall: the side wall turns the ball back");
    b.pos = g64hp_vec(310, 120, 1200);
    b.vel = g64hp_vec(10, 0.6f, 0);
    f = run(&b, 4, 0);
    check((f & G64HP_HIT_WALL) && b.vel.x < 0 && b.pos.x <= G64HP_WALL_X - G64HP_BALL_R,
          "wall: the end wall behind the hoop turns it back");
}

/* At shot speeds the ball never ends inside the rim's tube, nor passes through it. */
static void tunnel(void) {
    int ok = 1, hit = 1;
    float speed;
    for (speed = 4; speed <= 40; speed += 3) {
        int dir;
        for (dir = 0; dir < 4; dir++) {
            /* At the front rim (x 268), from the court's side, flat; and down onto it from above. */
            G64HPBall b;
            int f, k;
            /* Each starts 1.5 frames before its contact, at the rim's height (gravity drops it at most 1.8). */
            float lead = 1.5f * speed + G64HP_BALL_R + G64HP_RIM_TUBE;
            if (dir == 0) {
                b.pos = g64hp_vec(268 - lead, 56, 1300);
                b.vel = g64hp_vec(speed, 0, 0);
            } else if (dir == 1) {
                b.pos = g64hp_vec(268, 56 + lead, 1300);
                b.vel = g64hp_vec(0, -speed, 0);
            } else if (dir == 2) {
                b.pos = g64hp_vec(282, 56, 1286 - lead);
                b.vel = g64hp_vec(0, 0, speed);
            } else {
                b.pos = g64hp_vec(268 - lead * 0.7f, 56 + lead * 0.7f, 1300);
                b.vel = g64hp_vec(speed * 0.7f, -speed * 0.7f, 0);
            }
            f = 0;
            for (k = 0; k < 40; k++) {
                G64HPVec rim = g64hp_rim(0), q;
                float dx, dz, h, dist;
                f |= g64hp_ball_step(&b);
                dx = b.pos.x - rim.x;
                dz = b.pos.z - rim.z;
                h = g64hp_sqrt(dx * dx + dz * dz);
                if (h > 0) {
                    q = g64hp_vec(rim.x + dx * G64HP_RIM_R / h, rim.y, rim.z + dz * G64HP_RIM_R / h);
                    dist = g64hp_len(g64hp_sub(b.pos, q));
                    if (dist < G64HP_BALL_R + G64HP_RIM_TUBE - 0.01f)
                        ok = 0;
                }
                if (f & (G64HP_HIT_RIM | G64HP_HIT_BOARD))
                    break;
            }
            if (!(f & G64HP_HIT_RIM)) {
                printf("     no rim contact at speed %.0f, way %d\n", speed, dir);
                hit = 0;
            }
        }
    }
    check(hit, "rim: from 4 to 40 a frame, a ball at the rim touches it: flat, from above, from the side, at 45 degrees");
    check(ok, "rim: and it never ends a frame inside the rim's tube");
    {
        /* Fast along the rim's line straight at the tube: it comes back. */
        G64HPBall b;
        b.pos = g64hp_vec(220, 56, 1300);
        b.vel = g64hp_vec(30, G64HP_GRAVITY, 0);
        run(&b, 4, 0);
        check(b.pos.x < 282 - G64HP_RIM_R && b.vel.x < 0, "rim: at 30 a frame it bounces off the front rim");
    }
}

static void predict(void) {
    G64HPBall b, c;
    G64HPVec where, p0 = g64hp_vec(150, 40, 1300);
    int frames, i;
    b.pos = p0;
    g64hp_shoot(p0, g64hp_miss_target(p0, 0, 16, 0), &b.vel);
    frames = g64hp_predict(&b, 30, 60, &where);
    c = b;
    for (i = 0; i < frames; i++)
        g64hp_ball_step(&c);
    check(frames > 0 && where.x == c.pos.x && where.y == c.pos.y && where.z == c.pos.z && c.pos.y < 30 && c.vel.y <= 0,
          "predict: the landing is where the simulation is after that many frames");
    check(b.pos.x == p0.x && b.pos.y == p0.y && b.pos.z == p0.z, "predict: the ball itself does not move");
    b.pos = g64hp_vec(0, 600, 1300);
    b.vel = g64hp_vec(0, 0, 0);
    check(g64hp_predict(&b, 30, 5, &where) == -1, "predict: -1 when the frames are not enough");
}

static void chance(void) {
    check(near(g64hp_shot_chance(20, 500, 0, 1, 0, 0), 0.72f, 1e-6f), "chance: a layup 0.72");
    check(near(g64hp_shot_chance(100, 500, 0, 1, 0, 0), 0.58f - 60 * 0.0018f, 1e-6f), "chance: a two falls with distance");
    check(near(g64hp_shot_chance(200, 500, 0, 1, 0, 0), 0.40f - 50 * 0.0022f, 1e-6f), "chance: a three");
    check(near(g64hp_shot_chance(600, 500, 0, 1, 0, 0), 0.08f, 1e-6f), "chance: at least 0.08 before modifiers");
    check(near(g64hp_shot_chance(20, 10, 0, 1, 0, 0), 0.72f * 0.55f, 1e-6f), "chance: a close contest times 0.55");
    check(near(g64hp_shot_chance(20, 30, 0, 1, 0, 0), 0.72f * 0.78f, 1e-6f), "chance: a near contest times 0.78");
    check(near(g64hp_shot_chance(100, 500, 1, G64HP_EASY, 0, 0), (0.58f - 60 * 0.0018f) * 1.08f * 0.8f, 1e-6f),
          "chance: the jump shot and the difficulty");
    check(near(g64hp_shot_chance(20, 500, 0, G64HP_METER_PERFECT, G64HP_FIRE_BONUS, 0), 0.97f, 1e-6f),
          "chance: FIRE adds 0.3, at most 0.97");
    check(near(g64hp_shot_chance(20, 10, 0, 1, 0, 1), 0.72f * 0.75f, 1e-6f) &&
              near(g64hp_shot_chance(20, 30, 0, 1, 0, 1), 0.72f * 0.9f, 1e-6f),
          "chance: a perfect release, contested: times 0.75 close and 0.9 near");
    check(near(g64hp_shot_chance(151, 500, 1, G64HP_METER_PERFECT, 0, 1), 0.537f, 1e-3f) &&
              near(g64hp_shot_chance(151, 10, 1, G64HP_METER_PERFECT, 0, 1), 0.403f, 1e-3f),
          "chance: a perfect jump three goes in 54% open and 40% closely guarded");
    check(g64hp_meter_factor(7) == G64HP_METER_PERFECT && g64hp_meter_factor(4) == 1 &&
              g64hp_meter_factor(11) == 1 && g64hp_meter_factor(1) == G64HP_METER_EARLY &&
              g64hp_meter_factor(16) == G64HP_METER_LATE,
          "chance: the meter's windows");
    check(g64hp_beyond_arc(g64hp_vec(100, 0, 1300), 0) && !g64hp_beyond_arc(g64hp_vec(200, 0, 1300), 0) &&
              g64hp_beyond_arc(g64hp_vec(300, 0, 1445), 0) && g64hp_beyond_arc(g64hp_vec(-100, 0, 1300), 1),
          "chance: beyond the arc and the corner lines is a three");
    check(near(g64hp_dribble_y(0), 9, 1e-6f) && near(g64hp_dribble_y(5), 31, 1e-6f) &&
              near(g64hp_dribble_y(15), 31, 1e-6f),
          "dribble: on the floor at 0, at its top at 5");
}

static void rng(void) {
    G64HPRng r, s;
    uint32_t a[4];
    int i, ok = 1, hist[6] = {0}, in = 1, yes = 0;
    g64hp_rng_seed(&r, 12345);
    for (i = 0; i < 4; i++)
        a[i] = g64hp_rng_next(&r);
    printf("     rng(12345): %08x %08x %08x %08x\n", (unsigned)a[0], (unsigned)a[1], (unsigned)a[2], (unsigned)a[3]);
    check(a[0] == 0x479199b4u && a[1] == 0x30c2cbd5u && a[2] == 0x3b5fd909u && a[3] == 0x8ee55794u,
          "rng: a fixed sequence for a seed");
    g64hp_rng_seed(&s, 12345);
    for (i = 0; i < 4; i++)
        ok &= g64hp_rng_next(&s) == a[i];
    check(ok, "rng: the same seed gives the same numbers");
    g64hp_rng_seed(&s, 0);
    check(g64hp_rng_next(&s) != g64hp_rng_next(&s), "rng: the seed 0 works");
    for (i = 0; i < 6000; i++) {
        int v = g64hp_rng_range(&r, 9, 14);
        float f = g64hp_rng_float(&r);
        if (v < 9 || v > 14 || f < 0 || f >= 1)
            in = 0;
        else
            hist[v - 9]++;
        yes += g64hp_rng_chance(&r, 0.25f);
    }
    for (i = 0; i < 6; i++)
        in &= hist[i] > 800 && hist[i] < 1200;
    check(in, "rng: range and float stay in their bounds, evenly");
    check(yes > 1300 && yes < 1700, "rng: a chance of 0.25 comes about a quarter of the time");
    check(g64hp_rng_range(&r, 5, 5) == 5 && g64hp_rng_range(&r, 5, 2) == 5, "rng: an empty range gives lo");
}

static void geometry(void) {
    G64HPVec pts[4], p, w, v;
    float d;
    pts[0] = g64hp_vec(0, 0, 1300);
    pts[1] = g64hp_vec(50, 0, 1300);
    pts[2] = g64hp_vec(-30, 0, 1300);
    pts[3] = g64hp_vec(10, 99, 1300); /* y does not count */
    check(g64hp_nearest(g64hp_vec(12, 0, 1300), pts, 4, 0xF, &d) == 3 && near(d, 2, 1e-5f),
          "nearest: the nearest place in x and z");
    check(g64hp_nearest(g64hp_vec(12, 0, 1300), pts, 4, 0x6, &d) == 1 && near(d, 38, 1e-4f),
          "nearest: only the places in the mask");
    check(g64hp_nearest(pts[0], pts, 4, 0, &d) == -1 && d == G64HP_NOBODY, "nearest: none in the mask");
    check(near(g64hp_openness(g64hp_vec(-30, 0, 1340), pts, 4, 0x4), 40, 1e-4f), "openness: the nearest opponent");
    p = g64hp_between(g64hp_vec(100, 0, 1300), g64hp_rim(0), 22);
    check(near(p.x, 122, 1e-4f) && near(p.z, 1300, 1e-4f), "between: 22 from the man toward the hoop");
    check(g64hp_in_front(g64hp_vec(0, 0, 1300), g64hp_vec(200, 0, 1300), g64hp_vec(50, 0, 1310), 18) &&
              !g64hp_in_front(g64hp_vec(0, 0, 1300), g64hp_vec(200, 0, 1300), g64hp_vec(-50, 0, 1300), 18) &&
              !g64hp_in_front(g64hp_vec(0, 0, 1300), g64hp_vec(200, 0, 1300), g64hp_vec(50, 0, 1340), 18),
          "in front: ahead and near the line only");
    w = g64hp_dodge(g64hp_vec(0, 0, 1300), g64hp_vec(200, 0, 1300), g64hp_vec(50, 0, 1305), 30);
    check(near(w.x, 50, 1e-4f) && near(w.z, 1270, 1e-4f), "dodge: beside the defender, on the side away from him");
    w = g64hp_dodge(g64hp_vec(0, 0, 1300), g64hp_vec(200, 0, 1300), g64hp_vec(50, 0, 1360), 30);
    check(w.x == 200 && w.z == 1300, "dodge: the goal when the way is free");
    pts[3] = g64hp_vec(10, 99, 1340);
    check(g64hp_pick_dir(pts[0], g64hp_vec(-1, 0, 0.1f), pts, 4, 0xE) == 2 &&
              g64hp_pick_dir(pts[0], g64hp_vec(0, 0, 1), pts, 4, 0xE) == 3 &&
              g64hp_pick_dir(pts[0], g64hp_vec(0, 0, -1), pts, 4, 0xE) == -1,
          "pick: the place most in the stick's direction, none behind");
    w = g64hp_want(g64hp_vec(0, 0, 1300), g64hp_vec(30, 0, 1340), 5);
    check(near(w.x, 3, 1e-5f) && near(w.z, 4, 1e-5f), "want: toward the target at the top speed");
    w = g64hp_want(g64hp_vec(0, 0, 1300), g64hp_vec(3, 0, 1304), 5.1f);
    check(near(w.x, 3, 1e-5f) && near(w.z, 4, 1e-5f), "want: arrives in one frame when near");
    v = g64hp_vec(0, 0, 0);
    g64hp_approach(&v, g64hp_vec(10, 0, 0), 0.35f);
    check(near(v.x, 3.5f, 1e-6f), "approach: 0.35 of the way to the wanted velocity");
    p = g64hp_vec(400, 13, 1000);
    v = g64hp_vec(5, 0, -5);
    check(g64hp_clamp_court(&p, &v) && p.x == G64HP_BOUND_X && p.z == G64HP_BOUND_Z0 && v.x == 0 && v.z == 0,
          "clamp: on the court, the outward velocity 0");
    p = g64hp_vec(305, 0, 1300);
    v = g64hp_vec(3, 0, 0);
    check(g64hp_clamp_court(&p, &v) && p.x == G64HP_BEHIND_X && v.x == 0,
          "clamp: nobody stands behind the board");
    p = g64hp_vec(-305, 0, 1150);
    check(!g64hp_clamp_court(&p, NULL) && p.x == -305, "clamp: beside the board the court's bound holds");
    check(g64hp_quiet_pass(30, 30, 5) && !g64hp_quiet_pass(29, 29, 5) && !g64hp_quiet_pass(0, 139, 139) &&
              g64hp_quiet_pass(0, 140, 140) && !g64hp_quiet_pass(0, 100, 140) && !g64hp_quiet_pass(0, 299, 20) &&
              g64hp_quiet_pass(0, 300, 20) && !g64hp_quiet_pass(0, 300, 19),
          "quiet pass: an away player at 30 frames; a player who only moves the stick after 140 with the ball, or 20 "
          "after 300 without a button; never on a drive with a button pressed");
    check(g64hp_bots_wanted(3, 1, 1, 4) == 2 && g64hp_bots_wanted(1, 1, 2, 4) == 1 &&
              g64hp_bots_wanted(1, 2, 1, 4) == 0 && g64hp_bots_wanted(3, 4, 3, 4) == 0 &&
              g64hp_bots_wanted(4, 0, 0, 4) == 4 && g64hp_bots_wanted(3, 1, 8, 4) == 4,
          "bots: a team fills up to its size or to the other team's players");
    {
        G64HPVec vel, target;
        int n = g64hp_pass(g64hp_vec(0, 30, 1300), g64hp_vec(110, 13, 1300), g64hp_vec(0, 0, 2), 20, &vel, &target);
        G64HPVec at = g64hp_flight_pos(g64hp_vec(0, 30, 1300), vel, n);
        check(n == 10 && near(target.z, 1320, 1e-4f) && near_vec(at, target, 0.01f),
              "pass: led by the receiver's velocity times the flight, at the catch height");
    }
}

/* The sim variant: its shot chances, its misses over the grid, and out of bounds. */
static void sim(void) {
    int hoop, d, y, a, total = 0, made = 0, iron = 0, ok = 1;
    G64HPRng r;
    check(near(g64hp_sim_chance(20, 100, 0, 0, 1, 1), 0.80f, 0.005f) &&
              near(g64hp_sim_chance(100, 100, 0, 1, 1, 1), 0.46f, 0.005f) &&
              near(g64hp_sim_chance(200, 100, 0, 1, 1, 1), 0.16f, 0.005f),
          "sim: an open layup 0.80, a jump shot from 100 0.46, from 200 0.16");
    check(near(g64hp_sim_chance(100, 10, 0, 1, 1, 1), 0.46f * 0.55f, 0.005f) &&
              near(g64hp_sim_chance(100, 20, 0, 1, 1, 1), 0.46f * 0.72f, 0.005f) &&
              near(g64hp_sim_chance(100, 40, 0, 1, 1, 1), 0.46f * 0.88f, 0.005f),
          "sim: a defender close by lowers the chance");
    check(near(g64hp_sim_chance(100, 100, 4, 0, 1, 1), 0.46f * 0.82f * 0.96f, 0.005f) &&
              near(g64hp_sim_chance(20, 100, 4, 0, 1, 1), 0.80f, 0.005f),
          "sim: a shot on the run lowers it, but not a layup");
    check(near(g64hp_sim_chance(100, 100, 0, 1, g64hp_sim_timing(7), 1), 0.46f * 1.08f, 0.005f) &&
              near(g64hp_sim_chance(100, 100, 0, 1, g64hp_sim_timing(1), 1), 0.46f * 0.85f, 0.005f) &&
              near(g64hp_sim_chance(100, 100, 0, 1, g64hp_sim_timing(14), 1), 0.46f * 0.80f, 0.005f),
          "sim: a release at the jump's top raises it, an early or late one lowers it");
    for (d = 0; d <= 600; d += 5)
        for (a = 0; a < 4; a++) {
            float c = g64hp_sim_chance((float)d, (float)(a * 15), (float)a, a & 1, a ? 1.08f : 0.8f, a ? 1.06f : 0.9f);
            if (c < 0.02f || c > 0.92f)
                ok = 0;
        }
    check(ok, "sim: every chance lies from 0.02 to 0.92");
    g64hp_rng_seed(&r, 11);
    for (hoop = 0; hoop < 2; hoop++)
        for (d = 0; d <= 520; d += d < 60 ? 2 : 10)
            for (y = 36; y <= 105; y += 9)
                for (a = -9; a <= 9; a += 3) {
                    G64HPVec p0;
                    G64HPBall b;
                    int f, n;
                    if (!grid_spot(hoop, d, a, y, &p0))
                        continue;
                    b.pos = p0;
                    n = g64hp_sim_miss(&r, p0, hoop, &b.vel);
                    f = run(&b, n + 60, 0);
                    total++;
                    made += (f & G64HP_MADE) != 0;
                    iron += (f & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) != 0;
                }
    printf("     sim misses: %d of %d went in, %d hit iron or the board\n", made, total, iron);
    check(made == 0 && iron == total, "sim: every sim miss hits iron or the board and stays out, at both hoops");
    check(!g64hp_out(g64hp_vec(0, G64HP_BALL_R, 1300)) && !g64hp_out(g64hp_vec(319, G64HP_BALL_R, 1300)) &&
              g64hp_out(g64hp_vec(321, G64HP_BALL_R, 1300)) && g64hp_out(g64hp_vec(0, G64HP_BALL_R, 1129)) &&
              g64hp_out(g64hp_vec(0, G64HP_BALL_R, 1471)) && !g64hp_out(g64hp_vec(0, 2 * G64HP_BALL_R, 1471)),
          "sim: a low ball past the lines is out; one in the air is not");
}

/* The Basketball Sim's hoops, 14 higher: every height of a hoop goes up 14. A shot from 14 higher flies as the same shot
   at the lower hoop, 14 higher; made shots go in and misses stay out over the whole court. */
static void risen(void) {
    static const float spots[][2] = {{150, 1300}, {60, 1240}, {200, 1400}, {-30, 1300}, {250, 1300}, {240, 1180},
                                     {100, 1450}, {270, 1290}};
    int hoop, d, y, a, i, total = 0, missed = 0, made = 0, iron = 0, same = 1, landed = 1;
    G64HPRng r;
    G64HPVec lo, hi;
    testRise = 14.0f;
    g64hp_board_box(0, &lo, &hi);
    check(g64hp_rim(0).y == 70.0f && g64hp_rim(1).y == 70.0f && lo.y == 62.0f && hi.y == 102.0f &&
              G64HP_LAYUP_Y == 74.0f && g64hp_make_target(0).y == 71.0f,
          "risen: the rims at 70, the boards from 62 to 102, the layup's release at 74");
    for (i = 0; i < 8; i++)
        for (hoop = 0; hoop < 2; hoop++) {
            G64HPVec p0 = g64hp_vec(hoop ? -spots[i][0] : spots[i][0], 41, spots[i][1]);
            G64HPBall b0, b1;
            int k, n0, n1, f0 = 0, f1 = 0;
            testRise = 0.0f;
            p0.y = g64hp_release_y(p0, hoop, p0.y);
            b0.pos = p0;
            n0 = g64hp_shoot(p0, g64hp_make_target(hoop), &b0.vel);
            testRise = 14.0f;
            p0.y = g64hp_release_y(g64hp_vec(p0.x, 55, p0.z), hoop, 55);
            b1.pos = p0;
            n1 = g64hp_shoot(p0, g64hp_make_target(hoop), &b1.vel);
            for (k = 0; k <= n0 + 1; k++) {
                testRise = 0.0f;
                f0 |= g64hp_ball_step(&b0);
                testRise = 14.0f;
                f1 |= g64hp_ball_step(&b1);
                if (!near(b1.pos.x, b0.pos.x, 0.01f) || !near(b1.pos.z, b0.pos.z, 0.01f) ||
                    !near(b1.pos.y, b0.pos.y + 14.0f, 0.01f))
                    same = 0;
            }
            if (n0 != n1 || !(f0 & G64HP_MADE) || f0 != f1)
                same = 0;
        }
    check(same, "risen: a made shot from 14 higher flies as at the lower hoop, 14 higher, and goes in at the same frame");
    for (hoop = 0; hoop < 2; hoop++)
        for (d = 0; d <= 520; d += d < 60 ? 1 : 5)
            for (y = 36; y <= 105; y += 6)
                for (a = -9; a <= 9; a += 2) {
                    G64HPVec p0;
                    int f, n, frame;
                    if (!grid_spot(hoop, d, a, y + 14, &p0))
                        continue;
                    f = shot(p0, hoop, &frame, &n);
                    total++;
                    missed += !(f & (hoop ? G64HP_MADE1 : G64HP_MADE0));
                }
    printf("     risen made shots: %d of %d went in\n", total - missed, total);
    check(missed == 0, "risen: every made shot within 520 goes in, at both hoops, from 50 to 119 high");
    total = 0;
    g64hp_rng_seed(&r, 11);
    for (hoop = 0; hoop < 2; hoop++)
        for (d = 0; d <= 520; d += d < 60 ? 2 : 10)
            for (y = 36; y <= 105; y += 9)
                for (a = -9; a <= 9; a += 3) {
                    G64HPVec p0;
                    G64HPBall b;
                    int f, n;
                    if (!grid_spot(hoop, d, a, y + 14, &p0))
                        continue;
                    b.pos = p0;
                    n = g64hp_sim_miss(&r, p0, hoop, &b.vel);
                    f = run(&b, n + 60, 0);
                    total++;
                    made += (f & G64HP_MADE) != 0;
                    iron += (f & (G64HP_HIT_RIM | G64HP_HIT_BOARD)) != 0;
                }
    printf("     risen sim misses: %d of %d went in, %d hit iron or the board\n", made, total, iron);
    check(made == 0 && iron == total, "risen: every sim miss hits iron or the board and stays out, at both hoops");
    /* A miss off the rim comes down to a rebound's height 44 where the same miss 14 lower comes to 30. */
    for (i = 0; i < 8; i++) {
        G64HPVec p0 = g64hp_vec(spots[i][0], 41, spots[i][1]), w0, w1;
        G64HPBall b0, b1;
        G64HPRng r0, r1;
        int k0, k1;
        g64hp_rng_seed(&r0, (uint32_t)(i + 3));
        r1 = r0;
        testRise = 0.0f;
        b0.pos = p0;
        g64hp_sim_miss(&r0, p0, 0, &b0.vel);
        k0 = g64hp_predict(&b0, 30.0f, 200, &w0);
        testRise = 14.0f;
        b1.pos = g64hp_vec(p0.x, 55, p0.z);
        g64hp_sim_miss(&r1, b1.pos, 0, &b1.vel);
        k1 = g64hp_predict(&b1, 44.0f, 200, &w1);
        if (k0 < 0 || k0 != k1 || !near(w0.x, w1.x, 0.05f) || !near(w0.z, w1.z, 0.05f))
            landed = 0;
    }
    check(landed, "risen: a miss comes down to 44 at the frame and place the same miss 14 lower comes down to 30");
    testRise = 0.0f;
}

/* 5 on 5: places, their slots, the plays' partners, and the bots a team wants. */
static void five(void) {
    int p, q, ok = 1;
    check(g64hp_five_pos(-1) == G64HP_PG && g64hp_five_pos(0) == G64HP_PG && g64hp_five_pos(2) == G64HP_SF &&
              g64hp_five_pos(4) == G64HP_C && g64hp_five_pos(9) == G64HP_C,
          "five: the places by order, from the point guard to the center; a sixth is a center");
    for (p = G64HP_PG; p <= G64HP_C; p++) {
        int slot = g64hp_five_slot(p);
        if ((slot >> 1) == G64HP_SPOT_TOP)
            ok = 0;
        for (q = G64HP_PG; q < p; q++)
            if (g64hp_five_slot(q) == slot)
                ok = 0;
    }
    check(ok && (g64hp_five_slot(G64HP_PG) >> 1) == G64HP_SPOT_WING &&
              (g64hp_five_slot(G64HP_SG) >> 1) == G64HP_SPOT_WING &&
              (g64hp_five_slot(G64HP_SF) >> 1) == G64HP_SPOT_CORNER &&
              (g64hp_five_slot(G64HP_PF) >> 1) == G64HP_SPOT_CORNER &&
              (g64hp_five_slot(G64HP_C) >> 1) == G64HP_SPOT_POST,
          "five: the guards on the wings, the forwards in the corners, the center in the post; 5 slots, none the "
          "top, no two the same");
    check(!g64hp_five_partner(0, G64HP_PG) && !g64hp_five_partner(0, G64HP_SF) && g64hp_five_partner(0, G64HP_PF) &&
              g64hp_five_partner(0, G64HP_C) && g64hp_five_partner(1, G64HP_PG) && g64hp_five_partner(1, G64HP_SF) &&
              !g64hp_five_partner(1, G64HP_PF) && !g64hp_five_partner(1, G64HP_C),
          "five: a pick and roll or a post up takes a big, a give and go a guard or the small forward");
    check(g64hp_bots_wanted(5, 0, 0, 5) == 5 && g64hp_bots_wanted(5, 1, 0, 5) == 4 &&
              g64hp_bots_wanted(5, 0, 1, 5) == 5 &&
              g64hp_bots_wanted(5, 2, 6, 5) == 4 && g64hp_bots_wanted(5, 0, 7, 5) == 5 &&
              g64hp_bots_wanted(5, 8, 8, 5) == 0 && g64hp_bots_wanted(5, 5, 5, 5) == 0 &&
              g64hp_bots_wanted(3, 0, 6, 4) == 4,
          "five: bots fill a team to 5, or to the other team's players when they are more, at most 5; 16 players "
          "need none; 3 on 3 still takes at most 4");
}

int main(void) {
    solver();
    baskets();
    misses();
    make_grid();
    miss_grid();
    floor_bounce();
    board();
    walls();
    tunnel();
    predict();
    chance();
    rng();
    geometry();
    sim();
    risen();
    five();
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
