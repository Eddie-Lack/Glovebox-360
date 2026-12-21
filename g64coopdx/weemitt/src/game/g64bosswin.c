/* g64coopdx: practice's boss window trainer (g64bosswin.h). A port of the practice ROM's bosswin.c. It reads the
   Atlantis boss, the Prehistoric boss and the last Space fight. It writes nothing to the game. */
PORT_C_BEGIN
#include "common.h"
#include "actor.h"
#include "platform.h"
#include "bullet.h"
#include "hand.h"
#include "ball.h"
#include "game.h"
#include "g64bosswin.h"

extern s32 frameCount, frameCount2;
extern u8 gamePaused;
extern u8 portionHealth[3];
extern u8 immuneCount[3];
extern s32 spaceBossReload;

#define TOUCHED 0x04000000 /* an actor's flag: the ball or a shot touched it (collision.c) */
#define BULLET_SPACEBALL 25
#define PREHIST_GAP 34
#define CRAB_FLIPPED 200 /* the crab's scratch jumps to 250 when it is flipped */
#define CRAB_KILL_MIN 31 /* the crab dies to a second hit while scratch is above this after the pass's decrement */
#define FISH_STUN 100

/* What the trainer read from the fight. */
typedef struct BossSnap {
    s32 n;      /* frameCount: the pass that comes next */
    u32 frame2; /* frameCount2 */
    int boss, hits;
    s32 flags0; /* enemies[0].actor.flags */
    /* Atlantis */
    s32 scratch[3];
    s32 stunFlags; /* the fish's brain flags: bit 0 is the stun */
    s16 delay0;
    f32 rotVelY;
    int touch;  /* the ball touches the whale: the flag, or the spheres overlap */
    int ballAir; /* the ball is off the ground and free, and Glover is alive: a touch counts */
    /* Prehistoric */
    s16 anim;
    f32 animTime, animSpeed, ballRadius, ballSpeed;
    /* Space */
    u8 immune[3], portion[3];
    int moving[2]; /* a shot touched the left, the right shoulder */
    s32 reload, away, lasers;
    int shots;
} BossSnap;

typedef struct Chan {
    s32 hitPass;  /* the pass of the part's last hit; -1: none seen */
    s32 openPass; /* the pass from which its window was seen open since then; -1: not yet */
    int touching; /* a touch is going on (one event for each) */
} Chan;

static BossSnap cur, prev;
static struct {
    int havePrev;
    Chan ch[G64_BCH_COUNT];
    G64BossEvent ev[G64_BOSS_EVENTS];
    int nEv;
    unsigned total;
    u32 lastFrame2;
    s32 flipPass, stunPass;
    int stunOn;
    int prehistLeft;
    G64BossView view;
} bw;

static f32 Abs(f32 v) { return v < 0.0f ? -v : v; }
static int finite_f(f32 v) { return v == v && v < 3.0e38f && v > -3.0e38f; }

/* 1 when a shot touched the platform with this tag: its path's moving is above 0, which the boss makes a hit. */
static int plat_touched(int tag) {
    Platform *p = platformList.head.next;
    int i;
    for (i = 0; i < 400 && p != NULL && p != &platformList.head; i++, p = p->next)
        if (p->tag == tag)
            return p->path != NULL && p->path->moving > 0;
    return 0;
}

static int count_shots(void) {
    Bullet *head = &bulletList.head, *p = head->next;
    int n = 0, i;
    for (i = 0; i < 64 && p != NULL && p != head; i++, p = p->next)
        n += p->type == BULLET_SPACEBALL;
    return n;
}

/* ---- The reading */

static int read_atlantis(BossSnap *b, Enemy *e) {
    ActorObject *wo = e->actor.obj, *bo = ball.obj;
    int i;
    for (i = 0; i < 3; i++)
        b->scratch[i] = enemies[i].brain.scratch;
    b->stunFlags = enemies[2].brain.flags;
    b->delay0 = e->brain.delayTimer;
    b->rotVelY = e->actor.rotVel.y;
    if (wo == NULL || bo == NULL || !finite_f(b->rotVelY))
        return 0;
    /* The whale's one sphere is at its position (sphere flag 0x20): the game's own test is two radii and a
       distance. */
    b->touch = (b->flags0 & TOUCHED) != 0;
    if ((wo->spheres[0].flags & 0x20) && wo->spheres[0].radius > 0.0f) {
        f32 dx = ball.pos.x - e->actor.pos.x, dy = ball.pos.y - e->actor.pos.y, dz = ball.pos.z - e->actor.pos.z;
        f32 r = wo->spheres[0].radius + bo->spheres[0].radius;
        b->touch |= dx * dx + dy * dy + dz * dz <= r * r;
    }
    b->ballAir = bo->onGround == 0 && handControl.deathTimer == 0 && (ball.link == NULL || handControl.releaseTimer != 0);
    return 1;
}

static int read_prehist(BossSnap *b, Enemy *e) {
    AnimState *an = e->actor.anim;
    ActorObject *bo = ball.obj;
    if (an == NULL || bo == NULL)
        return 0;
    b->animTime = an->time;
    b->animSpeed = an->speed;
    b->ballRadius = bo->spheres[0].radius;
    b->anim = an->current;
    b->ballSpeed = sqrtf(ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z);
    return finite_f(b->animTime) && finite_f(b->animSpeed) && finite_f(b->ballRadius) && finite_f(b->ballSpeed);
}

static int read_space(BossSnap *b, Enemy *e) {
    int i;
    if (!finite_f(e->brain.scratchF))
        return 0;
    b->lasers = (s32)e->brain.scratchF;
    for (i = 0; i < 3; i++) {
        b->immune[i] = immuneCount[i];
        b->portion[i] = portionHealth[i];
    }
    b->moving[0] = plat_touched(1) | plat_touched(4);
    b->moving[1] = plat_touched(2) | plat_touched(5);
    b->reload = spaceBossReload;
    b->away = e->brain.scratch;
    b->shots = count_shots();
    return 1;
}

static int boss_read(void) {
    BossSnap *b = &cur;
    Enemy *e = &enemies[0];
    int level = gameInfo.level, boss, type;
    if (level == ATLANTISBOSS) {
        boss = G64_BOSS_ATLANTIS;
        type = SELWYN_WHALE;
    } else if (level == PREHISTORICBOSS) {
        boss = G64_BOSS_PREHIST;
        type = FLANNEL;
    } else if (level == SPACEBOSS3) {
        boss = G64_BOSS_SPACE;
        type = EVIL_ROBOT;
    } else {
        return 0;
    }
    if (gameInfo.mode != 4 || !GameBeingPlayed() || gamePaused || (gameInfo.exitFlags & 1) || gameInfo.cameoActive != 0)
        return 0;
    if (e->actor.type != type || e->actor.active == 0 || e->actor.state == NULL)
        return 0;
    b->n = frameCount;
    b->frame2 = (u32)frameCount2;
    b->boss = boss;
    b->hits = e->actor.state->hits;
    b->flags0 = e->actor.flags;
    switch (boss) {
        case G64_BOSS_ATLANTIS:
            return read_atlantis(b, e);
        case G64_BOSS_PREHIST:
            return read_prehist(b, e);
        default:
            return read_space(b, e);
    }
}

/* ---- The logic */

static void clear_state(void) {
    int i;
    memset(&bw, 0, sizeof bw);
    for (i = 0; i < G64_BCH_COUNT; i++)
        bw.ch[i].hitPass = bw.ch[i].openPass = -1;
    bw.flipPass = bw.stunPass = -1;
}

void G64BossReset(void) {
    unsigned total = bw.total;
    clear_state();
    /* The count goes on: the client logs each new event once. */
    bw.total = total;
}

static int clamp16(int v) { return v < -30000 ? -30000 : v > 30000 ? 30000 : v; }

static void push(int kind, int chan, int why, int late, int gap, int n) {
    int i;
    for (i = G64_BOSS_EVENTS - 1; i > 0; i--)
        bw.ev[i] = bw.ev[i - 1];
    bw.ev[0].kind = kind;
    bw.ev[0].chan = chan;
    bw.ev[0].why = why;
    bw.ev[0].late = late < -1 ? -1 : late > 120 ? 120 : late;
    bw.ev[0].gap = clamp16(gap);
    bw.ev[0].n = clamp16(n);
    if (bw.nEv < G64_BOSS_EVENTS)
        bw.nEv++;
    bw.total++;
    bw.lastFrame2 = cur.frame2;
}

/* A hit of part ch in pass pass. */
static void record_hit(int ch, int kind, int pass) {
    Chan *c = &bw.ch[ch];
    int timed = c->hitPass >= 0 && c->openPass >= 0;
    int gap = c->hitPass >= 0 ? pass - c->hitPass : 0;
    int late = timed ? (pass > c->openPass ? pass - c->openPass : 0) : -1;
    push(kind, ch, 0, late, gap, 0);
    c->hitPass = pass;
    c->openPass = -1;
    /* The touch that made the hit may go on for a few passes. It is not an early touch. */
    c->touching = 1;
}

/* The window of part ch: open when a touch in this pass counts, else left passes until it does. The first pass that
   is seen open after a hit is the opening pass. */
static void window(int ch, int open, int left, G64BossWin *w) {
    Chan *c = &bw.ch[ch];
    if (open) {
        if (c->openPass < 0)
            c->openPass = cur.n;
        if (c->hitPass < 0) {
            w->state = G64_BWS_READY;
            w->n = 0;
        } else {
            w->state = G64_BWS_OPEN;
            w->n = clamp16(cur.n - c->openPass);
        }
    } else {
        c->openPass = -1;
        w->state = G64_BWS_CLOSED;
        w->n = clamp16(left);
    }
}

/* Passes until a touch counts in the whale: the game wipes its wait when the spin has slowed below 0.05, and each
   pass the drag multiplies the spin by 0.95. 0: a touch in this pass counts. */
static int whale_left(const BossSnap *s) {
    f32 v = Abs(s->rotVelY);
    int k;
    if (s->delay0 == 0 || s->scratch[0] == 2)
        return 0;
    for (k = 0; k < 100; k++) {
        v *= 0.95f;
        if (v < 0.05f)
            return k;
    }
    return 100;
}

static void step_atlantis(G64BossView *v) {
    const BossSnap *s = &cur, *p = &prev;
    int phase = s->hits >= 3 ? 0 : s->hits == 2 ? 1 : s->hits == 1 ? 2 : 3;
    int pass = s->n - 1;
    v->phase = phase;
    v->maxHits = 5;
    /* Hits. The whale takes three; the crab and the fish each die from one more. */
    if (bw.havePrev && s->hits < p->hits) {
        if (p->hits >= 3)
            record_hit(G64_BCH_WHALE, s->hits == 2 ? G64_BEK_SPLIT : G64_BEK_HIT, pass);
        else if (p->hits == 2)
            push(G64_BEK_KILL, G64_BCH_CRAB, 0, -1, bw.flipPass >= 0 ? pass - bw.flipPass : 0, 0);
        else
            push(G64_BEK_KILL, G64_BCH_FISH, 0, -1, bw.stunPass >= 0 ? pass - bw.stunPass : 0, 0);
    }
    v->nWin = 1;
    v->win[0].state = G64_BWS_NONE;
    if (phase == 0) {
        int left = whale_left(s);
        Chan *c = &bw.ch[G64_BCH_WHALE];
        window(G64_BCH_WHALE, left == 0, left, &v->win[0]);
        if (s->touch && s->ballAir) {
            v->flags |= G64_BWF_TOUCH_NOW;
            /* A touch while the window is closed is one event; the ball may stay inside for several passes. */
            if (left > 0 && !c->touching)
                push(G64_BEK_EARLY, G64_BCH_WHALE, G64_BWY_EARLY, -1, 0, left);
            c->touching = 1;
        } else {
            c->touching = 0;
            if (s->touch)
                v->flags |= G64_BWF_TOUCH_GROUND;
        }
    }
    /* The crab: flipped when scratch jumps to 250; a second hit kills it while scratch stays above 31. */
    v->crab = -1;
    if (phase == 1) {
        s32 sc = s->scratch[1];
        if (bw.havePrev && p->scratch[1] < CRAB_FLIPPED && sc >= CRAB_FLIPPED)
            bw.flipPass = pass;
        if (sc > CRAB_KILL_MIN)
            v->crab = clamp16(sc - CRAB_KILL_MIN - 1);
        else if (sc >= 10)
            v->crab = 0;
    }
    /* The fish: stunned from the crash landing until it flies again (100 passes). */
    v->fish = -1;
    if (phase == 2) {
        if (s->stunFlags & 1) {
            if (!bw.stunOn) {
                bw.stunOn = 1;
                bw.stunPass = s->n;
            }
            v->fish = clamp16(FISH_STUN - (s->n - bw.stunPass));
            if (v->fish < 0)
                v->fish = 0;
        } else {
            bw.stunOn = 0;
        }
    }
}

static void step_prehist(G64BossView *v) {
    const BossSnap *s = &cur, *p = &prev;
    Chan *c = &bw.ch[G64_BCH_PREHIST];
    int pass = s->n - 1, hurt = s->anim == 12 || s->anim == 3, left;
    v->maxHits = 3;
    v->nWin = 1;
    if (bw.havePrev && s->hits < p->hits) {
        record_hit(G64_BCH_PREHIST, G64_BEK_HIT, pass);
    } else if (bw.havePrev && (s->flags0 & TOUCHED) && p->n == s->n - 1 && s->hits > 0 && s->hits == p->hits) {
        /* The ball touched the boss, was shattered and gave no hit. The reason is from the reading before that pass:
           the boss's animation then, the ball's speed and size. */
        int pHurt = p->anim == 12 || p->anim == 3;
        if (pHurt)
            push(G64_BEK_LOST, G64_BCH_PREHIST, G64_BWY_HURT, -1, 0, bw.prehistLeft);
        else if (p->ballSpeed <= 3.0f)
            push(G64_BEK_LOST, G64_BCH_PREHIST, G64_BWY_SLOW, -1, 0, 0);
        else if (p->ballRadius <= 9.0f)
            push(G64_BEK_LOST, G64_BCH_PREHIST, G64_BWY_SMALL, -1, 0, 0);
        else
            push(G64_BEK_LOST, G64_BCH_PREHIST, G64_BWY_UNKNOWN, -1, 0, 0);
    }
    /* The window: the boss is hurt while its animation is 12 or 3. It opens 34 passes after the hit; with no hit seen
       the animation's time gives the rest (the two animations end at frame 66). */
    if (s->hits == 0) {
        v->win[0].state = G64_BWS_NONE;
    } else {
        if (c->hitPass >= 0)
            left = c->hitPass + PREHIST_GAP - s->n;
        else if (s->animSpeed > 0.1f)
            left = (int)((66.0f - s->animTime) / s->animSpeed);
        else
            left = 1;
        window(G64_BCH_PREHIST, !hurt, left < 1 ? 1 : left, &v->win[0]);
    }
    bw.prehistLeft = v->win[0].state == G64_BWS_CLOSED ? v->win[0].n : 0;
    v->ballRadius = s->ballRadius;
    v->ballSpeed = s->ballSpeed;
    if (s->ballRadius > 9.0f && s->ballSpeed > 3.0f)
        v->flags |= G64_BWF_SNOW_READY;
}

static void step_space(G64BossView *v) {
    const BossSnap *s = &cur, *p = &prev;
    int pass = s->n - 1, head = s->hits == 1, i;
    v->maxHits = 3;
    v->nWin = 3;
    for (i = 0; i < 3; i++)
        v->part[i] = s->portion[i];
    for (i = 0; i < 3; i++)
        if (bw.havePrev && s->portion[i] < p->portion[i])
            record_hit(G64_BCH_LEFT + i, G64_BEK_HIT, pass);
    for (i = 0; i < 3; i++) {
        G64BossWin *w = &v->win[i];
        Chan *c = &bw.ch[G64_BCH_LEFT + i];
        int alive = i < 2 ? s->portion[i] > 0 && s->hits >= 2 : head && s->portion[2] > 0;
        /* A shoulder's count is 20 after its hit, and the boss's pass counts it down before it looks at a touch; the
           head looks first (NMEProcessEvilRobot). */
        int left = i < 2 ? s->immune[i] - 1 : s->immune[2];
        int touch = i < 2 ? s->moving[i] : (s->flags0 & TOUCHED) != 0;
        w->state = G64_BWS_NONE;
        w->n = 0;
        if (!alive) {
            c->touching = 0;
            continue;
        }
        if (left < 0)
            left = 0;
        window(G64_BCH_LEFT + i, left == 0, left, w);
        /* A touch that the boss throws away: the shot is gone and nothing was hit. */
        if (touch && left > 0)
            push(G64_BEK_LOST, G64_BCH_LEFT + i, G64_BWY_EARLY, -1, 0, left);
    }
    v->lasers = head ? clamp16(s->lasers) : -1;
    if (head && s->lasers <= 0)
        v->flags |= G64_BWF_LEAVE;
    v->away = s->away > 1 ? clamp16(s->away) : 0;
    v->reload = clamp16(s->reload);
    v->shots = s->shots;
}

int G64BossStep(G64BossView *out) {
    G64BossView *v = &bw.view;
    int i;
    if (!boss_read()) {
        if (bw.havePrev)
            G64BossReset();
        memset(out, 0, sizeof *out);
        out->total = bw.total;
        return 0;
    }
    /* A new fight, or the same one started again: the level's frame count went back, or the boss's health went up. */
    if (bw.havePrev && (prev.boss != cur.boss || cur.n < prev.n || cur.hits > prev.hits ||
                        (cur.boss == G64_BOSS_SPACE && (cur.portion[0] > prev.portion[0] ||
                                                         cur.portion[1] > prev.portion[1] ||
                                                         cur.portion[2] > prev.portion[2]))))
        G64BossReset();
    v->flags = 0;
    v->lasers = -1;
    v->crab = -1;
    v->fish = -1;
    v->away = v->reload = v->shots = v->phase = v->nWin = 0;
    for (i = 0; i < 3; i++) {
        v->win[i].state = G64_BWS_NONE;
        v->win[i].n = 0;
        v->part[i] = 0;
    }
    switch (cur.boss) {
        case G64_BOSS_ATLANTIS:
            step_atlantis(v);
            break;
        case G64_BOSS_PREHIST:
            step_prehist(v);
            break;
        default:
            step_space(v);
            break;
    }
    v->live = 1;
    v->boss = cur.boss;
    v->hits = cur.hits < 0 ? 0 : cur.hits;
    v->frame2 = cur.frame2;
    v->lastFrame2 = bw.lastFrame2;
    v->nEvents = bw.nEv;
    v->total = bw.total;
    for (i = 0; i < G64_BOSS_EVENTS; i++)
        v->events[i] = bw.ev[i];
    prev = cur;
    bw.havePrev = 1;
    *out = *v;
    return 1;
}

/* ---- The texts */

char G64BossLetter(int chan) {
    static const char letters[G64_BCH_COUNT] = {'W', 'C', 'F', 'P', 'L', 'R', 'H'};
    return chan >= 0 && chan < G64_BCH_COUNT ? letters[chan] : '?';
}

/* "FIRST", "ON TIME", or "+2 (0.1S)". */
static const char *late_text(char *buf, int size, int late) {
    if (late < 0)
        snprintf(buf, size, "FIRST");
    else if (late == 0)
        snprintf(buf, size, "ON TIME");
    else
        snprintf(buf, size, "+%d (%d.%dS)", late, late / 20, late * 5 % 10);
    return buf;
}

static int late_color(int late) { return late < 0 ? 0 : late == 0 ? 1 : late <= 3 ? 2 : 3; }

static const char *why_text(const G64BossEvent *e, char *buf, int size) {
    switch (e->why) {
        case G64_BWY_EARLY:
            snprintf(buf, size, "%d EARLY", e->n);
            break;
        case G64_BWY_HURT:
            snprintf(buf, size, "BOSS HURT %d", e->n);
            break;
        case G64_BWY_SLOW:
            snprintf(buf, size, "TOO SLOW");
            break;
        case G64_BWY_SMALL:
            snprintf(buf, size, "NOT SNOWBALL");
            break;
        default:
            snprintf(buf, size, "NO HIT");
            break;
    }
    return buf;
}

int G64BossEventText(char *buf, int size, const G64BossEvent *e) {
    char a[24];
    switch (e->kind) {
        case G64_BEK_HIT:
        case G64_BEK_SPLIT:
            if (e->gap > 0)
                snprintf(buf, size, "%s %d %s", e->kind == G64_BEK_SPLIT ? "SPLIT" : "HIT", e->gap,
                         late_text(a, sizeof a, e->late));
            else
                snprintf(buf, size, "%s %s", e->kind == G64_BEK_SPLIT ? "SPLIT" : "HIT", late_text(a, sizeof a, e->late));
            return late_color(e->late);
        case G64_BEK_KILL:
            snprintf(buf, size, "%s DEAD", e->chan == G64_BCH_CRAB ? "CRAB" : "FISH");
            return 1;
        case G64_BEK_EARLY:
            snprintf(buf, size, "TOUCH %d EARLY", e->n);
            return 2;
        case G64_BEK_LOST:
            snprintf(buf, size, "LOST %s", why_text(e, a, sizeof a));
            return 3;
        default:
            snprintf(buf, size, "-");
            return 4;
    }
}

int G64BossEventToken(char *buf, int size, const G64BossEvent *e) {
    char c = G64BossLetter(e->chan);
    switch (e->kind) {
        case G64_BEK_HIT:
        case G64_BEK_SPLIT:
            if (e->gap > 0) {
                if (e->late < 0) {
                    snprintf(buf, size, "%c%d", c, e->gap);
                    return 0;
                }
                snprintf(buf, size, "%c%d +%d", c, e->gap, e->late);
                return late_color(e->late);
            }
            snprintf(buf, size, "%c1ST", c);
            return 0;
        case G64_BEK_KILL:
            snprintf(buf, size, "%cDEAD", c);
            return 1;
        case G64_BEK_EARLY:
            snprintf(buf, size, "%cE%d", c, e->n);
            return 2;
        default:
            if (e->why == G64_BWY_EARLY)
                snprintf(buf, size, "%cX E%d", c, e->n);
            else if (e->why == G64_BWY_HURT)
                snprintf(buf, size, "%cX H%d", c, e->n);
            else
                snprintf(buf, size, "%cX %s", c, e->why == G64_BWY_SLOW ? "SLOW" : e->why == G64_BWY_SMALL ? "SMALL" : "?");
            return 3;
    }
}

int G64BossWindowText(char *buf, int size, const G64BossWin *w) {
    switch (w->state) {
        case G64_BWS_CLOSED:
            snprintf(buf, size, "IN %d", w->n);
            return w->n <= 5 ? 2 : 0;
        case G64_BWS_OPEN:
            snprintf(buf, size, "OPEN +%d", w->n);
            return 1;
        case G64_BWS_READY:
            snprintf(buf, size, "OPEN");
            return 1;
        default:
            snprintf(buf, size, "-");
            return 4;
    }
}

PORT_C_END
