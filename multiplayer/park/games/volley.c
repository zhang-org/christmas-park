// Snow Volleyball (rebuilt in version 27, decision 0152): two teams (1 vs 1 up to 3 vs 3; random teams get a CPU to even them out, chosen teams may be uneven, 1 vs 5)
// on a snowy court seen from the side and a little above, like Ice Hockey's rink: you run in all directions. Rally points: first to 5, 2 ahead, a 2:00 clock.
//
// WHO HITS NEXT. At any moment one person is "up": the one who plays the ball next, the person of the side where it comes down who is nearest to that spot
// (never who touched it last, unless they are a team of one). A new person only takes over when they are UPNEAR pixels nearer, so it doesn't flicker.
// up has a blinking yellow ring and a small arrow over the head. Only up can touch the ball, only while it comes down (vz <= 0), and at least GAP frames after
// the last touch: mashing A can never give two touches in a row while it still goes up (Adam, v26 feedback).
// A on the snow gets ready to pass for ARM frames (a new press again): the touch comes by itself when the ball is in reach (REACH across, from the feet to a bit
// over the head). Standing in the right place is the skill; a press that touches nothing costs nothing. B is a jump (half the run's speed goes on); in the air the touch is automatic.
// The 1st touch of a side is a bump (to the friend nearest the net), the 2nd a set (high, 20 px from the net, in front of the friend nearest it), the 3rd goes over
// (a lob to one of 9 spots picked by the D-pad, like a spike; none: the middle). A team of one may touch it 3 times in a row.
// A SPIKE: on the 2nd or 3rd touch (never the 1st), in the air within SPIKEX of the net, the ball at least NETH high. No second button: jump into the ball.
// The D-pad at that moment picks one of 9 spots on their side. Met at the top of your jump (|vz| <= PERFECT, frames 19 to 25 of the jump) it's a "Smash!"
// at 2.5 px a frame, else a "Spike!" at 1.75 (before 0152 a smash was about 4.5: too fast to return). The ball glows at the top of a ball you can spike: jump then.
// THE SERVE works like Ping Pong's: hold A, the marker climbs a meter; let go in the red box. Within 2 px a "Power serve!" (fast and flat), within 8 a good serve,
// else a soft one that gives the receiver EASY more reach. The D-pad held when you let go picks one of 9 spots. Held past the top: "Too slow! Try again".
// A serve is never a fault: it always goes over and lands inside. Someone who presses nothing for 20 s (IDLE_SERVE): a CPU serves for them, like in Ping Pong (0150).
// LAG (m->lag): a jump pressed late starts that many frames into the jump, the serve meter is judged where it was when they let go, and an A that arrives just
// after the ball left your reach still touches it (seen[]).
// Out: the ball lands outside the lines; the team that touched it last gives the point away. A net ball falls back. Who scored serves.
// The clock (2:00) stops while a point is cheered. When it runs out the rally still going is played out; a tie then: 30 seconds where the next point wins.
// Long rallies end by themselves: from the 9th time over (after the clock ran out: at once) an over without a D-pad goes into the gap, flatter each time.
// CPUs are weak on purpose (the chill rule, 0128): a normal ball they pass 97 times in 100; against a spike or a smash they start late and stand a step off,
// more so on a bigger team. They spike only on the 3rd touch, about 1 in 4, easy to read, and wait for the top of the jump (a Smash) about 1 in 5.
// Scale (0136): the court is 200 x 88 pixels, the people 1.25 times the mini size (20 pixels), the ball 5 pixels in radius.
#include "../park.h"

enum { W = 200, D = 88, NET = 100, NETH = 30, TOP = 76, LEFT = 20, BR = 5 }; // the court in pixels: W wide, D deep (far line at the top), the net's height
enum { G = 12, PG = 36, JUMP = 600, HANG = 130, HANGG = PG / 3, RUN = 450, RUND = 330 }; // fixed point per frame. Near the top of a jump it falls 3 times slower
enum { ACC = RUN / 3, ACCD = RUND / 3 };                          // running speeds up and slows down in 3 frames
enum { REACH = 22, AIRR = 18, LOW = 2, HIGH = 24, ALOW = 8, AHIGH = 26, HANDS = 7, EASY = 9, DIG = 4 }; // reach in pixels: on the snow across, from LOW to HIGH over the feet;
                                                                  // in the air AIRR, from ALOW to AHIGH. EASY: more for a soft serve, DIG for a spike, smash or power serve
enum { GAP = 12, ARM = 40, UPNEAR = 10, SPIKEX = 40, PERFECT = 36, BOOM = 6 }; // frames between touches, how long A stays ready, pixels nearer to take over "up",
                                                                  // a spike within SPIKEX of the net, a Smash with the jump's |vz| at most PERFECT
enum { SMASHV = 640, SPIKEV = 448, SERVET = 72, BUMPZ = 46, SETZ = 58, OVERZ = 50, GOODZ = 66, SOFTZ = 76 }; // a smash 2.5 px a frame, a spike 1.75; apexes in pixels
enum { MARKV = 192, TRACK = 48, BOXLO = 28, BOXN = 13 };          // the serve meter: 0.75 px a frame, 48 px tall; the red box's middle 28 to 40 px up
enum { SLOW = 18, SLOWER = 4, MISS = 26, MISSER = 5, SLOWS = 24, MISSS = 54, CPUSPIKE = 25, CPUTIMED = 20, SHIFT = 14, SHIFTD = 8 }; // the CPU, see cpu_late()
enum { WIN = 5, AHEAD = 2, TIME = 120 * 60, EXTRA = 30 * 60, CHEER = 110, LATE = 8, HINTT = 90, IDLE_SERVE = 1200 }; // IDLE_SERVE: 20 s, as in Ping Pong (0150)
enum { SERVE, RALLY, POINT };
enum { W_NONE, W_BUMP, W_SET, W_OVER, W_SPIKE, W_SERVE, W_NET, W_TWICE, W_OUT, W_ACE, W_SMASH };
enum { H_NONE, H_SLOW, H_FIRST };                                 // a hint for one person: "Too slow! Try again", "No spike on the 1st hit"
#define DIRS (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)
typedef struct {
    int32_t x, d, z, vx, vd;     // the feet: x across, d from the far line toward you, z up (from jump)
    int32_t jump, armed;         // jump: frames since the jump began (0: on the snow); armed: frames A stays ready
    int32_t flip, moving;
} Player;
typedef struct { int32_t x, d, z, vx, vd, vz; } Ball;
typedef struct {
    int32_t phase, t, time, extra;      // time: frames left. The clock stops while a point is cheered
    int32_t pts[2], serving, server, turn[2], rallies, hits, overs, late, since; // overs: times over this rally; late: how long the rally has gone on (see later()); since: the tick of the last touch
    int32_t holding, mark, box, waitrel; // the serve meter: A held, the marker and the red box's middle (ONE is a pixel), waiting for A to be let go after "Too slow"
    Ball b;
    int32_t on, touches, fast, served;   // the team that touches it now and how often it did; fast: 1 a spike, 2 a smash or power serve; served: a soft serve nobody touched yet
    int32_t up, last, credit[2], winner, lx, ld; // who plays it next (-1: nobody), who touched it last, each team's last toucher (for the results), the last point and where it landed
    int32_t word, wx, wy, wt, wp, boom;  // "Bump!" over someone's head; wp: who said it (-1: the net or the ball). boom: frames of a smash's burst
    int32_t seen[MAXP];                  // the last tick p was up and the ball in reach on the snow (for an A that arrives late)
    int32_t side[MAXP];                  // 0 left (red), 1 right (blue)
    int32_t hint[MAXP], hintt[MAXP];     // H_..., and when
    Player s[MAXP];
    int32_t rally, longest, smashes[MAXP]; // touches in this rally (the serve too), the most in one, each person's smashes: for the results page, only counted
    int32_t idle, bot;                   // 0152 (fixer): frames the serve waited for a person who pressed nothing (at IDLE_SERVE a CPU serves for them, like Ping Pong), and that CPU's buttons
} Volley;
_Static_assert(sizeof(Volley) == 4 * (4 + 11 + 4 + 6 + 4 + 7 + 6 + 4 * MAXP + 9 * MAXP + 2 + MAXP + 2), "Volley has padding");

static int dir(int t) { return t ? -1 : 1; } // toward the net
static int members(const Volley *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && g->side[p] == t; return n; }
static int rank(const Volley *g, const Match *m, int p) { int r = 0; for (int q = 0; q < p; q++) r += m->here[q] && g->side[q] == g->side[p]; return r; }
static int nth(const Volley *g, const Match *m, int t, int k) { // the k-th person of a team, round and round
    int n = members(g, m, t);
    if (!n) return -1;
    k %= n;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == t && !k--) return p;
    return -1;
}
static int at(int t, int far) { return (NET - dir(t) * far) * ONE; } // far pixels from the net, on side t
static int ours(int t, int x) { return (x < NET * ONE) == !t; }        // is x on side t?
static int64_t dist2(int dx, int dd) { dd = dd * 4 / 3; return (int64_t)dx * dx + (int64_t)dd * dd; } // depth looks shorter than it is
static int outside(const Ball *b, int by) { return b->x < -by * ONE || b->x > (W + by) * ONE || b->d < -by * ONE || b->d > (D + by) * ONE; } // past the lines
// where p waits: spots by how many are on the team. skip: the server stands at the back instead
static void spot(const Volley *g, const Match *m, int p, int skip, int *x, int *d) {
    static const uint8_t spots[6][5][2] = { { { 0 } }, { { 59, 44 } }, { { 34, 24 }, { 75, 64 } }, { { 32, 15 }, { 32, 73 }, { 80, 44 } },
                                            { { 27, 20 }, { 27, 68 }, { 77, 20 }, { 77, 68 } }, { { 25, 13 }, { 25, 75 }, { 52, 44 }, { 82, 15 }, { 82, 73 } } };
    int t = g->side[p], n = clampi(members(g, m, t) - (skip >= 0), 1, 5), r = clampi(rank(g, m, p) - (skip >= 0 && skip < p), 0, n - 1);
    *x = at(t, spots[n][r][0]); *d = spots[n][r][1] * ONE;
}
// The jump, age frames after it began: the height (0 or less: back on the snow), and how fast it goes up or down
static int jump_z(int age, int *vz) {
    int z = 0, v = JUMP;
    for (int k = 0; k < age && (k == 0 || z > 0); k++) { v -= abs(v) < HANG ? HANGG : PG; z += v; }
    if (vz) *vz = v;
    return z;
}

// ---- the snowball: one frame of flight. Returns 1 at the net, 3 on the snow
static int fly(Ball *b) {
    int was = b->x, r = 0;
    b->vz -= G; b->x += b->vx; b->d += b->vd; b->z += b->vz;
    if (b->x < -16 * ONE) { b->x = -16 * ONE; b->vx = abs(b->vx) / 3; } // the snow walls around the court
    if (b->x > (W + 16) * ONE) { b->x = (W + 16) * ONE; b->vx = -abs(b->vx) / 3; }
    if (b->d < -12 * ONE) { b->d = -12 * ONE; b->vd = abs(b->vd) / 3; }
    if (b->d > (D + 12) * ONE) { b->d = (D + 12) * ONE; b->vd = -abs(b->vd) / 3; }
    if ((was < NET * ONE) != (b->x < NET * ONE) && b->z < NETH * ONE) { // into the net: it falls back
        int s = was < NET * ONE ? -1 : 1;
        b->x = NET * ONE + s * (BR + 1) * ONE; b->vx = s * (abs(b->vx) / 3 + 30); b->vd /= 2;
        if (b->vz > 0) b->vz = 0;
        r = 1;
    }
    if (b->z <= 0) { b->z = 0; r = 3; }
    return r;
}
static int crosses(const Ball *from) { // does it get over the net?
    Ball b = *from;
    int side = b.x < NET * ONE;
    for (int i = 0; i < 400; i++) {
        int r = fly(&b);
        if (r) return 0;
        if (side ? b.x > (NET + BR) * ONE : b.x < (NET - BR) * ONE) return 1;
    }
    return 0;
}
static Ball land(const Ball *from, int *when) { // where it comes down on the snow
    Ball b = *from;
    int i = 0;
    while (i < 400 && fly(&b) != 3) i++;
    if (when) *when = i + 1;
    return b;
}
static void toss(Ball *b, int tx, int td, int apex) { // up through height apex (pixels), down on the snow at tx, td
    int h = apex * ONE - b->z;
    if (h < 8 * ONE) h = 8 * ONE;
    int vz = isqrt((int64_t)2 * G * h), T = vz / G + isqrt((int64_t)2 * (b->z + h) / G);
    b->vz = vz;
    b->vx = (tx - b->x) / (T > 1 ? T : 1);
    b->vd = (td - b->d) / (T > 1 ? T : 1);
}
static void straight(Ball *b, int tx, int td, int T) { // in T frames, down on the snow at tx, td
    b->vx = (tx - b->x) / T; b->vd = (td - b->d) / T;
    b->vz = (G * T * T / 2 - b->z) / T;
}
// Over the net to tx, td: T frames if it clears the net that way, else a little slower and higher, so it still lands right there
static void fire(Ball *b, int tx, int td, int T) { for (int k = 0; k < 60; k++, T += 2) { straight(b, tx, td, T); if (crosses(b)) return; } }
static void lob(Ball *b, int tx, int td, int apex) { for (int k = 0; k < 20; k++, apex += 4) { toss(b, tx, td, apex); if (crosses(b)) return; } }
// Somewhere on side t; gap: where nobody of them stands
static void target(Volley *g, Match *m, int t, int gap, int *x, int *d) {
    *x = at(t, 25 + rnd(m, NET - 38)); *d = (9 + rnd(m, D - 18)) * ONE;
    if (!gap) return;
    int far = -1;
    for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) {
        int sx = at(t, 25 + i * (NET - 38) / 4), sd = (9 + k * (D - 18) / 3) * ONE, near = 1 << 30;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && g->side[q] == t) { int e = (int)(dist2(g->s[q].x - sx, g->s[q].d - sd) / ONE / ONE); if (e < near) near = e; }
        if (near > far) { far = near; *x = sx; *d = sd; }
    }
}
// Where p's spike, over or serve goes on their side: one of 9 spots, by the d-pad pad. Toward their back line deep, back toward the net short, up and down the far and near side
static void spike_spot(const Volley *g, int p, int pad, int *x, int *d) {
    int t = g->side[p], back = t ? BTN_LEFT : BTN_RIGHT, front = t ? BTN_RIGHT : BTN_LEFT;
    *x = at(!t, pad & back ? 86 : pad & front ? 28 : 60);
    *d = (pad & BTN_UP ? 14 : pad & BTN_DOWN ? D - 14 : D / 2) * ONE;
}
static void say(Volley *g, const Match *m, int word, int p) { g->word = word; g->wx = g->s[p].x; g->wy = g->s[p].d; g->wt = m->tick; g->wp = p; }
static void hint(Volley *g, const Match *m, int p, int h) { g->hint[p] = h; g->hintt[p] = m->tick; }

static void place(Volley *g, Match *m) { // ready to serve
    int t = g->serving;
    if (!members(g, m, t)) t = g->serving = !t;
    g->server = nth(g, m, t, g->turn[t]);
    for (int p = 0; p < MAXP; p++) {
        Player *s = &g->s[p];
        *s = (Player){ .flip = g->side[p] };
        g->seen[p] = -1000;
        if (!m->here[p]) continue;
        if (p == g->server) { s->x = at(t, NET + 2); s->d = (D / 2 + (g->rallies * 17 % 3 - 1) * 18) * ONE; }
        else spot(g, m, p, g->side[p] == t ? g->server : -1, &s->x, &s->d);
    }
    g->phase = SERVE; g->t = 0; g->on = t; g->touches = 0; g->fast = 0; g->served = 0;
    g->holding = g->mark = g->waitrel = g->idle = g->bot = 0;
    g->up = g->last = g->credit[0] = g->credit[1] = -1;
}
static void start(void *state, Match *m) {
    Volley *g = state;
    int k = 0;
    for (int p = 0; p < MAXP; p++) g->side[p] = m->teams ? m->team[p] : m->here[p] ? k++ & 1 : 0;
    g->wt = -999; g->time = TIME;
    for (int p = 0; p < MAXP; p++) g->hintt[p] = -999;
    g->serving = rnd(m, 2);
    place(g, m);
}

// ---- who plays it next, and when a touch happens
// p may play the ball if it comes down on side t: never who touched it last, unless they're alone on their team
static int eligible(const Volley *g, const Match *m, int p, int t) { return m->here[p] && g->side[p] == t && !(p == g->last && g->on == t && members(g, m, t) > 1); }
static int how_far(const Volley *g, int p, const Ball *l) { return isqrt(dist2((g->s[p].x - l->x) / ONE, (g->s[p].d - l->d) / ONE)); } // pixels
static void pick_up(Volley *g, const Match *m) {
    if (g->phase != RALLY) { g->up = -1; return; }
    Ball l = land(&g->b, NULL);
    int t = !ours(0, l.x), best = -1, bd = 0;
    for (int q = 0; q < MAXP; q++) if (eligible(g, m, q, t)) { int e = how_far(g, q, &l); if (best < 0 || e < bd) { best = q; bd = e; } }
    if (g->up >= 0 && eligible(g, m, g->up, t) && how_far(g, g->up, &l) - bd < UPNEAR) return; // stays up unless someone is clearly nearer
    g->up = best;
}
// Is the ball b in reach of s (on the snow, or in a jump)?
static int in_reach(const Volley *g, const Player *s, const Ball *b) {
    int more = g->served ? EASY : g->fast ? DIG : 0, air = s->jump > 0, r = (air ? AIRR : REACH) + more, h = b->z - s->z;
    return dist2((b->x - s->x) / ONE, (b->d - s->d) / ONE) <= r * r && h >= (air ? ALOW : LOW) * ONE && h <= ((air ? AHIGH : HIGH) + more) * ONE;
}
// Everything but the reach: p is up, the ball on p's side and coming down, and the last touch was long enough ago
static int may_touch(const Volley *g, const Match *m, int p) {
    return g->phase == RALLY && p >= 0 && p == g->up && m->here[p] && ours(g->side[p], g->b.x) && g->b.vz <= 0 && m->tick - g->since >= GAP;
}
// Would a touch by p now be a spike (2nd or 3rd touch of the side, in the air by the net, the ball high)?
static int spikes(const Volley *g, int p, const Player *s, const Ball *b) {
    int n = g->on == g->side[p] ? g->touches : 0;
    return n >= 1 && n <= 2 && s->jump > 0 && abs(s->x - NET * ONE) <= SPIKEX * ONE && b->z >= NETH * ONE;
}
static int friend_of(const Volley *g, const Match *m, int p) { // p's friend nearest the net (never p), -1: alone
    int best = -1, bd = 0;
    for (int q = 0; q < MAXP; q++) {
        if (q == p || !m->here[q] || g->side[q] != g->side[p]) continue;
        int e = abs(g->s[q].x - NET * ONE);
        if (best < 0 || e < bd) { best = q; bd = e; }
    }
    return best;
}
// The ball goes over: how long the rally has gone on. From the 9th time over, or once the clock ran out, more every time
static int later(Volley *g) { if (g->overs >= LATE || !g->time) g->late++; g->overs++; return g->late; }

static void hit(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    Ball *b = &g->b;
    int t = g->side[p], x, d, air = s->jump > 0, spike = spikes(g, p, s, b), pad = m->held[p] & DIRS;
    if (g->on != t) { g->on = t; g->touches = 0; }
    int n = ++g->touches;
    g->hits++; g->rally++;
    g->last = p; g->credit[t] = p; g->fast = 0; g->served = 0; g->since = m->tick; s->armed = 0;
    for (int q = 0; q < MAXP; q++) g->seen[q] = -1000;
    if (!air) { // on the snow: the ball meets the hands, by the body
        int dx = b->x - s->x, dd = b->d - s->d, e = (int)isqrt(dist2(dx, dd));
        if (e > HANDS * ONE) { b->x = s->x + (int)((int64_t)dx * HANDS * ONE / e); b->d = s->d + (int)((int64_t)dd * HANDS * ONE / e); }
        if (b->z < 4 * ONE) b->z = 4 * ONE;
    }
    if (spike) { // down to the spot the d-pad picks (give or take a few pixels). At the top of the jump a Smash
        int vz;
        jump_z(s->jump, &vz);
        int smash = abs(vz) <= PERFECT, late = later(g);
        spike_spot(g, p, pad, &x, &d);
        x += (rnd(m, 9) - 4) * ONE; d += (rnd(m, 7) - 3) * ONE;
        int e = isqrt(dist2(x - b->x, d - b->d)), T = smash ? clampi(e / SMASHV, 28, 48) : clampi(e / SPIKEV, 36, 64);
        fire(b, x, d, T - (2 * late < 6 ? 2 * late : 6));
        say(g, m, smash ? W_SMASH : W_SPIKE, p); sfx(m, SFX_SMASH, EVERYONE);
        g->touches = 3; g->fast = smash ? 2 : 1;
        if (smash) { g->smashes[p]++; g->boom = BOOM; }
        g->up = -1;
    } else if (n >= 3) { // over: a lob to the spot the d-pad picks. A long rally: no d-pad goes into the gap, flatter every time
        int late = later(g);
        if (late > 0 && !pad) target(g, m, !t, 1, &x, &d); else spike_spot(g, p, pad, &x, &d);
        lob(b, x, d, late > 0 ? (OVERZ - 4 * late > 36 ? OVERZ - 4 * late : 36) : OVERZ);
        say(g, m, W_OVER, p); sfx(m, SFX_BUMP, EVERYONE);
        g->up = -1;
    } else { // a bump (to the friend nearest the net) or a set (high by the net, in front of the friend nearest it). Alone: in front of you
        int q = friend_of(g, m, p);
        d = q >= 0 ? g->s[q].d : s->d;
        toss(b, at(t, n == 1 ? 26 : 20), clampi(d, 14 * ONE, (D - 14) * ONE), n == 1 ? BUMPZ : SETZ);
        say(g, m, n == 1 ? W_BUMP : W_SET, p); sfx(m, SFX_BUMP, EVERYONE);
        g->up = q >= 0 ? q : p;
        if (n == 1 && air) hint(g, m, p, H_FIRST);
    }
    pick_up(g, m);
}

static void move(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    int t = g->side[p], btn = m->held[p], serving = g->phase == SERVE && p == g->server, began = 0;
    if (s->armed) s->armed--;
    s->moving = 0;
    if (g->phase != POINT) {
        int dx = !!(btn & BTN_RIGHT) - !!(btn & BTN_LEFT), dd = !!(btn & BTN_DOWN) - !!(btn & BTN_UP), run = dx && dd ? 181 : 256;
        if (!serving && m->pressed[p] & BTN_B && !s->jump) { s->jump = 1 + m->lag[p]; began = 1; s->vx /= 2; s->vd /= 2; sfx(m, SFX_JUMP, p); } // pressed lag frames ago: that far into the jump already.
                                                                                                                       // It keeps half the speed from before (0152 fixer: the whole speed carried a jump about 40 px past
                                                                                                                       // the ball, worse with a button delay): the d-pad held with B aims, it doesn't push
        if (s->jump) { // in the air: the speed of the run goes on. The d-pad only aims the spike (0152: steering moved you away from the ball you aimed at)
        } else if (serving) s->vx = s->vd = 0; // the server stands still: the d-pad aims the serve
        else { // running: up to speed, and to a stop, in a few frames
            s->vx += clampi(dx * RUN * run / 256 - s->vx, -ACC, ACC); s->vd += clampi(dd * RUND * run / 256 - s->vd, -ACCD, ACCD);
            s->moving = dx || dd;
            if (dx) s->flip = dx < 0;
        }
        if (g->phase == RALLY && m->pressed[p] & BTN_A) s->armed = ARM - m->lag[p];
    } else s->vx = s->vd = 0;
    s->x += s->vx; s->d += s->vd;
    int lo = t ? (NET + 8) * ONE : 4 * ONE, hi = t ? (W - 4) * ONE : (NET - 8) * ONE; // 4 in from the side lines: the far and near corners stay on the screen
    if (s->x < lo || s->x > hi) { s->x = clampi(s->x, lo, hi); s->vx = 0; } // your own side only
    if (s->d < -6 * ONE || s->d > (D + 6) * ONE) { s->d = clampi(s->d, -6 * ONE, (D + 6) * ONE); s->vd = 0; }
    if (s->jump) {
        if (!began) s->jump++;
        s->z = jump_z(s->jump, NULL);
        if (s->z <= 0) s->z = s->jump = 0;
    }
    if (!s->moving && g->phase == RALLY) s->flip = g->b.x < s->x; // watch the snowball
}

static void point(Volley *g, Match *m, int team) {
    g->pts[team]++;
    if (g->rally > g->longest) g->longest = g->rally;
    int c = g->credit[team];
    if (c >= 0 && m->here[c] && g->side[c] == team) m->own[c]++; // who of them touched it last
    g->winner = team; g->lx = g->b.x; g->ld = g->b.d;
    g->phase = POINT; g->t = 0; g->rallies++; g->fast = 0; g->served = 0; g->up = -1;
    if (g->serving != team) g->turn[team]++; // the serve comes back: the next one of the team serves
    g->serving = team;
    sfx(m, SFX_SPLASH, EVERYONE);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, g->side[p] == team ? SFX_CHEER : SFX_AWW, p);
}
static int won(const Volley *g) { int a = g->pts[0], b = g->pts[1]; return (a >= WIN || b >= WIN) && abs(a - b) >= AHEAD; }

// The serve, let go miss pixels from the red box: a power serve (fast and flat), a good one, or a soft one (pulled in toward the middle, easy to take)
static void serve(Volley *g, Match *m, int sv, int miss, int pad) {
    Ball *b = &g->b;
    int x, d, mx, md, q = miss <= 2 ? 2 : miss <= 8 ? 1 : 0;
    spike_spot(g, sv, pad & DIRS, &x, &d);
    spike_spot(g, sv, 0, &mx, &md);
    if (!q) { x = (x + mx) / 2; d = (d + md) / 2; }
    if (q == 2) fire(b, x, d, SERVET); else lob(b, x, d, q ? GOODZ : SOFTZ);
    g->phase = RALLY; g->t = 0; g->on = g->serving; g->touches = 3; g->overs = g->late = 0; g->fast = q == 2 ? 2 : 0; g->served = !q;
    g->holding = g->idle = g->bot = 0; g->since = m->tick;
    g->last = g->credit[g->serving] = sv; g->up = -1; g->rally = 1;
    say(g, m, q == 2 ? W_ACE : W_SERVE, sv); sfx(m, q == 2 ? SFX_SMASH : SFX_WHOOSH, EVERYONE);
    pick_up(g, m);
}

static int cpu_late(const Volley *g, const Match *m, int p, int late);
static void step(void *state, Match *m) {
    Volley *g = state;
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
    if (!members(g, m, 0) || !members(g, m, 1)) { // a whole team left: the team that stays wins
        int rest = members(g, m, 1) > 0, top = g->pts[0] > g->pts[1] ? g->pts[0] : g->pts[1];
        if (g->pts[rest] <= g->pts[!rest]) g->pts[rest] = top + 1;
        for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
        m->over = 1;
        return;
    }
    g->t++;
    if (g->boom) g->boom--;
    if (g->phase != POINT && g->time > 0) {
        g->time--;
        if (g->time && g->time <= 5 * 60 && g->time % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (!g->time) sfx(m, SFX_WHISTLE, EVERYONE);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p);

    if (g->phase == SERVE) {
        if (!g->time) { // time is up between points
            if (g->extra || g->pts[0] != g->pts[1]) { m->over = 1; return; }
            g->extra = 1; g->time = EXTRA; g->t = 0;
        }
        if (g->server < 0 || !m->here[g->server] || g->side[g->server] != g->serving) { place(g, m); return; } // the server left
        int sv = g->server, held = m->held[sv], pressed = m->pressed[sv], lag = m->lag[sv];
        if (!(m->cpus >> sv & 1) && !pressed) g->idle += g->idle < IDLE_SERVE; else g->idle = 0; // any new press: theirs again (a stuck button doesn't count)
        if (g->idle >= IDLE_SERVE) { // a CPU serves for them, from this state only: it sees its own buttons of the frame before (Volley.bot), never theirs
            Match c = *m; c.held[sv] = (uint16_t)g->bot;
            int b = cpu_late(g, &c, sv, 0);
            pressed = b & ~g->bot; held = g->bot = b; lag = 0;
        } else g->bot = 0;
        if (g->waitrel) { if (!(held & BTN_A)) g->waitrel = 0; } // after "Too slow": let go of A first
        else if (!g->holding && g->t > 30 && pressed & BTN_A) { g->holding = 1; g->mark = 0; g->box = (BOXLO + rnd(m, BOXN)) * ONE; sfx(m, SFX_SELECT, sv); }
        if (g->holding) {
            int mark = g->mark - lag * MARKV; // where the marker was when they let go (m->lag)
            if (held & BTN_A) {
                g->mark += MARKV;
                if (g->mark - lag * MARKV > TRACK * ONE) { g->holding = 0; g->waitrel = 1; hint(g, m, sv, H_SLOW); sfx(m, SFX_MISS, sv); }
            } else { serve(g, m, sv, (abs((mark > 0 ? mark : 0) - g->box) + ONE / 2) / ONE, held); return; }
        }
        Player *s = &g->s[sv]; // the ball in the server's hand, rising a little with the marker
        g->b = (Ball){ s->x + dir(g->serving) * 6 * ONE, s->d, 26 * ONE + (g->holding ? g->mark / 4 : abs(isin(g->t * 4)) * 4), 0, 0, 0 };
    } else if (g->phase == RALLY) {
        int r = fly(&g->b);
        if (r == 1) { sfx(m, SFX_BOUNCE, EVERYONE); g->word = W_NET; g->wx = NET * ONE; g->wy = g->b.d; g->wt = m->tick; g->wp = -1; }
        if (r == 3) {
            if (outside(&g->b, 1)) { g->word = W_OUT; g->wx = g->b.x; g->wy = g->b.d; g->wt = m->tick; g->wp = -1; point(g, m, !g->on); } // out: who touched it last gives the point away
            else point(g, m, ours(0, g->b.x));
        } else {
            pick_up(g, m);
            int p = g->up;
            if (may_touch(g, m, p)) {
                Player *s = &g->s[p];
                int reach = in_reach(g, s, &g->b);
                int then = !s->jump && m->pressed[p] & BTN_A && m->lag[p] && g->seen[p] >= m->tick - m->lag[p]; // it was in reach when A was pressed
                if ((reach && (s->jump || s->armed)) || then) hit(g, m, p);
                else if (reach && !s->jump) g->seen[p] = m->tick;
            }
            for (int q = 0; q < MAXP; q++) { // A from who touched it last, by the ball: a friend must take it
                const Player *s = &g->s[q];
                if (!(m->pressed[q] & BTN_A) || q != g->last || g->on != g->side[q] || members(g, m, g->side[q]) < 2 || !ours(g->side[q], g->b.x)) continue;
                if (dist2((g->b.x - s->x) / ONE, (g->b.d - s->d) / ONE) > (REACH + 8) * (REACH + 8) || (g->word == W_TWICE && g->wp == q && m->tick - g->wt < 36)) continue;
                say(g, m, W_TWICE, q);
            }
        }
    } else { // POINT: everyone cheers or sighs for a moment
        if (g->t < CHEER) return;
        if (won(g) || g->extra || (!g->time && g->pts[0] != g->pts[1])) { m->over = 1; return; } // in the extra time the next point wins
        place(g, m);
    }
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
}

// ---- the picture
static const Match both = { .teams = 1, .team = { 0, 1 } }; // the colors of the teams themselves
#define OUTLINE RGB(40, 40, 72)
#define PINK RGB(248, 112, 184)
static const uint16_t party[5] = { RGB(248, 224, 48), RGB(232, 48, 48), RGB(64, 120, 240), RGB(48, 168, 72), RGB(248, 128, 192) };
// The court is seen from the side and a little above: the far rows are a bit to the right
static int sx(int x, int d) { return LEFT + x / ONE + (D / 2 - d / ONE) / 4; }
static int sy(int d, int z) { return TOP + d / ONE - z / ONE; }
static void draw_tree(int x, int y) {
    static const char *const tree[] = {
        "....Y....", "...gGg...", "..gGRGg..", "..gGGGg..", ".gGYGGBg.", ".gGGGGGg.", "gGBGGGRGg", "gGGGGGGGg", ".gRGGYGg.", "gGGGGGGGg", "gGGGBGGGg", "ggggggggg", "....n....", "....n....",
    };
    art(tree, 14, x, y, 0);
}
static void draw_ball(int x, int y) {
    disc(x, y, BR + 1, BR + 1, OUTLINE);
    disc(x, y, BR, BR, RGB(176, 204, 240));
    disc(x - 1, y - 1, BR - 1, BR - 1, RGB(248, 248, 252));
    rect(x - 3, y - 3, 2, 2, RGB(255, 255, 255));
    rect(x + 1, y + 2, 2, 1, RGB(200, 216, 240));
}
static void court_line(int x0, int d0, int x1, int d1, int c) { line(sx(x0 * ONE, d0 * ONE), sy(d0 * ONE, 0), sx(x1 * ONE, d1 * ONE), sy(d1 * ONE, 0), c); }
static void draw_court(const Match *m) {
    for (int y = 15; y < 58; y += 5) { int k = (y - 15) * 32 / 43; rect(0, y, GW, 5, RGB(80 + k * 3, 132 + k * 2, 208 + k)); }
    for (int i = 0; i < 14; i++) { // snow falling in the sky
        int fx = (i * 53 + m->tick / (2 + i % 3) + isin(m->tick + i * 30) / 64) % GW, fy = 16 + (i * 37 + m->tick / (1 + i % 3)) % 42;
        rect(fx, fy, 1 + i % 2, 1 + i % 2, RGB(248, 248, 255));
    }
    disc(50, 66, 90, 16, RGB(208, 224, 246)); disc(196, 68, 96, 18, RGB(196, 214, 240));
    draw_tree(20, 50); draw_tree(66, 54); draw_tree(176, 52); draw_tree(224, 48);
    rect(0, 62, GW, GH - 62, RGB(236, 242, 250));
    for (int i = 0; i < 30; i++) rect((i * 67) % GW, 64 + (i * 41) % (GH - 66), 3, 1, RGB(208, 222, 244)); // marks in the snow
    for (int d = -4; d <= D + 4; d++) { // the court: packed snow, a little bluer, with a soft edge
        int c = d < 0 || d > D ? RGB(214, 228, 246) : RGB(198, 220, 246);
        rect(sx(-4 * ONE, d * ONE), TOP + d, W + 8, 1, c);
    }
    for (int i = 0; i < 2; i++) { int c = i ? RGB(255, 255, 255) : RGB(150, 176, 220), o = i ? 0 : 1; // the lines, with a shadow
        court_line(0, o, W, o, c); court_line(0, D + o, W, D + o, c); court_line(0, o, 0, D + o, c); court_line(W, o, W, D + o, c);
        court_line(NET - 34, o, NET - 34, D + o, c); court_line(NET + 34, o, NET + 34, D + o, c);
    }
}
static void draw_net(const Match *m, int front) { // front 0: the far post and the mesh; 1: the near post and the tape
    int mesh = RGB(112, 136, 188), d0 = -7, d1 = D + 7;
    if (!front) {
        for (int d = d0; d <= d1; d++) { // the mesh: a see-through band with holes
            int x = sx(NET * ONE, d * ONE), y = sy(d * ONE, NETH * ONE);
            shade(x, y, 1, NETH - 10, RGB(64, 84, 140), 9);
            if (d % 3 == 0) for (int k = 3; k < NETH - 10; k += 4) rect(x, y + k, 1, 1, RGB(236, 242, 252));
        }
        line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, 10 * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, 10 * ONE), mesh);
        court_line(NET, 0, NET, D, RGB(150, 176, 220));
    }
    int pd = front ? d1 : d0, px = sx(NET * ONE, pd * ONE), py = sy(pd * ONE, 0); // a candy cane post
    rect(px - 2, py - NETH - 4, 5, NETH + 5, OUTLINE);
    for (int y = py - NETH - 3; y < py; y += 4) rect(px - 1, y, 3, 4 < py - y ? 4 : py - y, (y - py) / 4 & 1 ? RGB(248, 248, 248) : RGB(216, 40, 48));
    disc(px, py - NETH - 5, 2, 2, RGB(248, 208, 48));
    if (front) { // the tape, with a string of lights
        for (int k = 0; k < 2; k++) line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, (NETH - k) * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, (NETH - k) * ONE), k ? RGB(248, 248, 252) : OUTLINE);
        line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, (NETH - 9) * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, (NETH - 9) * ONE), OUTLINE);
        for (int i = 0; i < 9; i++) { int d = d0 + 4 + i * (d1 - d0 - 8) / 8, on = (m->tick / 20 + i) % 5; rect(sx(NET * ONE, d * ONE) - 1, sy(d * ONE, (NETH + 1) * ONE), 2, 2, party[on]); }
    }
}
static int pose(const Volley *g, const Match *m, int p) {
    const Player *s = &g->s[p];
    if (g->phase == POINT && g->t > 8) return g->side[p] == g->winner ? MINI_CHEER : MINI_DOWN;
    if (g->phase == SERVE && p == g->server) return g->holding ? MINI_WINDUP + 2 : MINI_SIDE;
    if (p == g->last && m->tick - g->since < 10) return MINI_THROW + 2;
    if (s->jump) return MINI_WINDUP + 2;
    return MINI_SIDE + (s->moving ? walk_frame(m->tick) : 0);
}
static void banner(int y, const char *t, int color, int ink) {
    int w = text_width(t) + 14;
    rect(120 - w / 2, y, w, 16, color);
    text(120, y + 8, t, ink);
}
static void mini_bigger(const Sheet *sh, int f, int cx, int bottom, int flip) { // a mini person 5/4 as big (20 pixels), feet at bottom
    const uint16_t *px = sh->px + f * sh->w * sh->h;
    int left = cx - sh->w * 5 / 8, top = bottom - sh->h * 5 / 4;
    for (int y = 0; y < sh->h; y++)
        for (int x = 0; x < sh->w; x++, px++) {
            if (*px == CLEAR) continue;
            int u = flip ? sh->w - 1 - x : x;
            rect(left + u * 5 / 4, top + y * 5 / 4, (u + 1) * 5 / 4 - u * 5 / 4, (y + 1) * 5 / 4 - y * 5 / 4, *px);
        }
}
static void down_arrow(int x, int y, int c) { // a small arrow pointing down at someone's head, with an outline
    for (int i = 0; i < 4; i++) rect(x - 4 + i, y + i, 9 - 2 * i, 1, OUTLINE);
    rect(x - 2, y - 4, 5, 4, OUTLINE);
    for (int i = 0; i < 3; i++) rect(x - 3 + i, y + i, 7 - 2 * i, 1, c);
    rect(x - 1, y - 3, 3, 3, c);
}
static void draw_person(const Volley *g, const Match *m, int p, int me) {
    const Player *s = &g->s[p];
    int f = pose(g, m, p), hop = f == MINI_CHEER ? abs(isin(g->t * 6)) / 64 : 0;
    int x = sx(s->x, s->d), y = sy(s->d, s->z) - hop;
    mini_bigger(&art_mini[m->who[p]], f, x, y + 1, f == MINI_CHEER || f == MINI_DOWN ? 0 : s->flip);
    int top = y - 28 < 20 ? 20 : y - 28;
    if (p == me) sprite(&art_arrow, p == g->up ? m->tick / 4 & 1 : m->tick / 16 & 1, x, top - (p == g->up && m->tick / 4 & 1) * 2, 0); // your ball: your arrow bounces fast
    else if (p == g->up) down_arrow(x, top - 2 + (m->tick / 8 & 1), color_of(&both, g->side[p]));
}
static void ring(int x, int d, int k, int dot) { // the pink ring on the snow: where it lands (dot: the middle shrinks as it comes down), or where an aim sends it
    int lx = sx(x, d), ly = sy(d, 0);
    ellipse(lx, ly + 1, 9 + k, 4 + k / 2, OUTLINE); ellipse(lx, ly, 9 + k, 4 + k / 2, PINK); ellipse(lx, ly, 8 + k, 3 + k / 2, PINK); ellipse(lx, ly, 7 + k, 2 + k / 2, RGB(252, 196, 224));
    disc(lx, ly, dot, (dot + 1) / 2, PINK);
}
static void aim_mark(int x, int d, int tick) { // a spike's or serve's spot, live
    int mx = sx(x, d), my = sy(d, 0);
    disc(mx, my + 1, 6, 3, OUTLINE); disc(mx, my, 6, 3, PINK); disc(mx, my, 3, 1, tick / 4 & 1 ? PINK : RGB(248, 248, 252));
}
// Could up spike the ball that comes down now (their side touched it once or twice, it comes down by the net)?
static int spikeable(const Volley *g, const Ball *l) {
    return g->phase == RALLY && g->up >= 0 && g->on == g->side[g->up] && g->touches >= 1 && g->touches <= 2 && ours(g->side[g->up], g->b.x) && abs(l->x - NET * ONE) <= SPIKEX * ONE;
}
static void meter(const Volley *g) { // the serve meter next to the server, on the court side: the red box and the marker
    const Player *s = &g->s[g->server];
    int x = sx(s->x, s->d) + (g->serving ? -16 : 13), bottom = sy(s->d, 0) - 2, top = bottom - TRACK - 1;
    rect(x - 1, top - 1, 8, TRACK + 4, OUTLINE);
    rect(x, top, 6, TRACK + 2, RGB(248, 248, 252));
    int by = bottom - g->box / ONE;
    rect(x, by - 2, 6, 5, RGB(232, 48, 48));
    int my = bottom - clampi(g->mark / ONE, 0, TRACK);
    rect(x - 2, my, 10, 2, OUTLINE); rect(x - 1, my, 8, 1, RGB(248, 224, 48));
}
static void draw(const void *state, const Match *m, int me) {
    const Volley *g = state;
    const Ball *b = &g->b;
    char t[40];
    int when = 0;
    Ball l = land(b, &when);
    draw_court(m);
    // on the snow: everyone's ring in the team color (who just touched it: grey), then the pink ring where it lands, up's blinking ring, and the ball's shadow
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        const Player *s = &g->s[p];
        int x = sx(s->x, s->d), y = sy(s->d, 0), c = color_of(&both, g->side[p]);
        if (g->phase == RALLY && p == g->last && g->on == g->side[p] && members(g, m, g->side[p]) > 1 && ours(g->side[p], b->x)) c = RGB(150, 156, 172); // a friend must take the next one
        disc(x, y + 1, 9, 4, shade_of(&both, g->side[p])); disc(x, y, 9, 4, c); disc(x, y, 6, 2, RGB(176, 196, 228));
        if (!g->side[p]) for (int i = 0; i < 6; i++) { int a = i * 43 + 10; rect(x + icos(a) * 8 / 256 - 1, y + isin(a) * 3 / 256, 3, 1, RGB(248, 248, 248)); } // red has white stripes
    }
    if (g->phase == RALLY) {
        ring(l.x, l.d, m->tick / 6 % 3, clampi(when / 8, 1, 6));
        int p = g->up;
        if (p >= 0) { // up's ring blinks yellow and white, over the landing ring they stand on
            int x = sx(g->s[p].x, g->s[p].d), y = sy(g->s[p].d, 0), c = m->tick / 6 & 1 ? RGB(248, 248, 252) : RGB(248, 224, 48);
            ellipse(x, y + 1, 12, 6, OUTLINE); ellipse(x, y, 12, 6, c); ellipse(x, y, 11, 5, c); ellipse(x, y - 1, 12, 6, c);
        }
        if (p >= 0 && g->s[p].jump && spikeable(g, &l) && abs(g->s[p].x - NET * ONE) <= SPIKEX * ONE) { int x, d; spike_spot(g, p, m->held[p], &x, &d); aim_mark(x, d, m->tick); } // where a spike goes: the d-pad held now
    }
    if (g->phase == SERVE && g->holding && g->server >= 0) { int x, d; spike_spot(g, g->server, g->idle >= IDLE_SERVE ? g->bot : m->held[g->server], &x, &d); aim_mark(x, d, m->tick); } // where the serve goes
    int shx = sx(b->x, b->d), shy = sy(b->d, 0);
    if (g->phase != POINT) disc(shx, shy, clampi(6 - b->z / ONE / 16, 3, 6), 2, RGB(120, 140, 184)); // the ball's shadow
    draw_net(m, 0);
    if (g->phase != POINT && b->z > 12 * ONE) for (int y = shy - 4; y > sy(b->d, b->z) + 2; y -= 3) rect(shx, y, 1, 1, RGB(120, 160, 224)); // a dotted line down to the shadow: how high it is
    // everyone and the ball, from the back to the front
    int who[MAXP + 1], key[MAXP + 1], n = 0;
    for (int i = 0; i <= MAXP; i++) {
        if (i < MAXP && !m->here[i]) continue;
        int v = i < MAXP ? g->s[i].d * 2 + (i == me) : b->d * 2 + 1, k = n++;
        for (; k > 0 && key[k - 1] > v; k--) { key[k] = key[k - 1]; who[k] = who[k - 1]; }
        key[k] = v; who[k] = i;
    }
    int bx = sx(b->x, b->d), by = sy(b->d, b->z) - BR;
    for (int i = 0; i < n; i++) {
        int p = who[i];
        if (p < MAXP) { draw_person(g, m, p, me); continue; }
        if (g->phase == POINT) {
            int age = g->t, lx = sx(g->lx, g->ld), ly = sy(g->ld, 0);
            if (age < 18) sprite(&art_splat, age / 6, lx, ly - 4, 0);
            if (age < 30) for (int a = 0; a < 256; a += 32) rect(lx + icos(a) * (4 + age) / 256, ly - 4 + isin(a) * (2 + age / 2) / 256 - age / 3, 2, 2, RGB(248, 248, 255));
            if (age >= 12) draw_ball(lx, ly - BR + 2);
        } else if (by >= 20) {
            if (g->phase == RALLY && g->fast) for (int k = 3; k > 0; k--) disc(bx - b->vx * k * 2 / ONE, by + b->vz * k * 2 / ONE, BR - k, BR - k, RGB(200, 220, 248)); // a fast ball's trail
            if (spikeable(g, &l) && abs(b->vz) <= 2 * G) disc(bx, by, BR + 2, BR + 2, RGB(248, 224, 48)); // at the top of a ball you can spike: jump now
            draw_ball(bx, by);
        }
    }
    draw_net(m, 1);
    if (g->boom && g->wp >= 0) { // a smash: a burst at the hands
        const Player *s = &g->s[g->wp];
        int cx = sx(s->x, s->d), cy = sy(s->d, s->z) - 22, r = 6 + (BOOM - g->boom) * 2;
        for (int a = 0; a < 256; a += 32) line(cx + icos(a) * (r - 4) / 256, cy + isin(a) * (r - 4) / 256, cx + icos(a) * r / 256, cy + isin(a) * r / 256, RGB(248, 224, 48));
    }
    if (g->phase == SERVE && g->server >= 0 && g->holding) meter(g);
    if (g->phase != POINT && by < 20) { // above the picture: an arrow
        int k = m->tick / 8 % 2;
        disc(bx, 22 + k, 5, 4, OUTLINE); rect(bx - 3, 18 + k, 7, 3, OUTLINE);
        disc(bx, 22 + k, 4, 3, RGB(248, 248, 252));
    }
    if (g->word && m->tick - g->wt < 36) { // what that touch was
        static const char *const words[] = { "", "Bump!", "Set!", "Over!", "Spike!", "Serve!", "Net!", "Not twice!", "Out!", "Power serve!", "Smash!" };
        int age = m->tick - g->wt;
        int half = text_width(words[g->word]) / 2 + 3, wx = sx(g->wx, g->wy), wy = sy(g->wy, 0) - 38;
        if (g->wp >= 0) { const Player *s = &g->s[g->wp]; wx = sx(s->x, s->d); wy = sy(s->d, s->z) - 42; } // over the head and the arrow, even in a jump
        text(clampi(wx, half, GW - half), clampi(wy - age / 3, 26, GH), words[g->word], g->word == W_SMASH || g->word == W_ACE ? YELLOW : g->word == W_NET || g->word == W_TWICE || g->word == W_OUT ? RED : WHITE);
    }

    if (g->phase == POINT) {
        int side = g->winner, up = g->t < 8 ? (8 - g->t) * 5 : 0, end = won(g) || g->extra || (!g->time && g->pts[0] != g->pts[1]);
        for (int i = 0; i < 36; i++) { // confetti over the side that scored
            int cx = (side ? 124 : 4) + (i * 59 + isin(g->t * 3 + i * 40) / 40 + 400) % 112, cy = 16 + g->t * (3 + i % 3) / 2 - i * 37 % 90;
            if (cy > 15 && cy < GH) rect(cx, cy, 2 + i % 2, 2 + (g->t / 6 + i) % 2, party[i % 5]);
        }
        text_big(120, 38 - up, end ? (side ? "Blue wins!" : "Red wins!") : "Point!", side ? BLUE : RED, end ? 2 : 3);
        if (!end) { snprintf(t, sizeof t, "%s %d - %d %s", "Red", g->pts[0], g->pts[1], "Blue"); banner(163, t, OUTLINE, WHITE); }
    } else if (g->phase == SERVE) {
        int close = g->pts[0] >= WIN - 1 && g->pts[1] >= WIN - 1;
        if (g->extra) banner(18, "Next point wins!", OUTLINE, YELLOW);
        else if (g->rallies == 0 && me >= 0) banner(18, g->side[me] ? "You are blue, on the right" : "You are red, on the left", shade_of(&both, g->side[me]), WHITE);
        else if (g->rallies == 0) banner(18, "First to 5 points!", OUTLINE, WHITE);
        else if (close) banner(18, "2 points ahead to win!", OUTLINE, YELLOW);
        else if (g->server >= 0 && g->server != me) { snprintf(t, sizeof t, "%s serves", names[m->who[g->server]]); banner(18, t, OUTLINE, WHITE); }
    }
    // your own hint line at the bottom
    if (me >= 0 && g->phase != POINT) {
        const char *h = NULL;
        char cpu_line[48];
        if (g->phase == SERVE && g->idle >= IDLE_SERVE && g->server >= 0) { snprintf(cpu_line, sizeof cpu_line, "A CPU serves for %s", me == g->server ? "you" : names[m->who[g->server]]); h = cpu_line; } // 20 s without a button (IDLE_SERVE)
        else if (g->hint[me] == H_SLOW && m->tick - g->hintt[me] < HINTT) h = "Too slow! Try again";
        else if (g->hint[me] == H_FIRST && m->tick - g->hintt[me] < HINTT) h = "No spike on the 1st hit";
        else if (g->phase == SERVE && me == g->server) h = g->holding ? "Let go in the red box! +: Aim" : "Hold A to serve. +: Aim";
        else if (g->phase == RALLY && me == g->up) h = spikeable(g, &l) ? "Your ball! B: Jump to spike" : "Your ball! Stand on the ring, A";
        else if (g->phase == RALLY && g->up >= 0 && g->side[g->up] == g->side[me] && g->s[me].armed > 0) { snprintf(cpu_line, sizeof cpu_line, "%s plays this one", names[m->who[g->up]]); h = cpu_line; } // 0152 (fixer): A, but a friend is up
        if (h) { shade(0, 165, text_width(h) + 8, 15, OUTLINE, 20); text_at(4, 173, h, WHITE); } // on a dark band where the room's bottom line goes, so its "A CPU plays for you" covers it on a break
    }
    // the top bar, like Ice Hockey's, with each side's touches as 3 small snowballs
    rect(0, 0, GW, 15, OUTLINE);
    for (int i = 0; i < 2; i++) {
        int x = i ? GW - 88 : 0, mine = me >= 0 && g->side[me] == i, used = g->phase == RALLY && g->rally > 1 && g->on == i && ours(i, b->x) ? g->touches : 0;
        rect(x, 0, 88, 14, shade_of(&both, i));
        rect(x, 0, 88, 2, color_of(&both, i));
        snprintf(t, sizeof t, "%d", g->pts[i]);
        text(i ? GW - 83 : 82, 7, t, g->phase == POINT && g->winner == i && g->t / 8 % 2 ? YELLOW : WHITE);
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text_at(i ? GW - 2 - text_width(t) : 2, 7, t, mine ? YELLOW : WHITE); // the name at the outer edge, the touches next to the score
        for (int k = 0; k < 3; k++) { int px = i ? GW - 74 + k * 5 : 63 + k * 5; disc(px, 7, 2, 2, OUTLINE); if (k < used) disc(px, 7, 1, 1, RGB(248, 248, 252)); }
    }
    int sec = (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, g->extra || sec <= 10 ? RED : WHITE);
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // Adam jumps at the net and spikes; the ball shoots down past the tape onto the pink ring by Charly
    int k = tick % 64, up = k < 24 ? isin(k * 64 / 24 * 2) * 5 / 256 : k < 34 ? 5 - (k - 24) / 2 : 0; // up: Adam's jump, in pixels
    int f = k < 24 ? 0 : k < 40 ? k - 24 : 16, bx = k < 24 ? x + 18 : f < 6 ? x + 19 + f * 10 / 6 : x + 29 + (f - 6) * 11 / 10, by = k < 24 ? y + 9 - up : f < 6 ? y + 4 + f / 3 : y + 6 + (f - 6) * 2; // over the tape, then down // the ball: in Adam's hand, then down to the ring
    rect(x, y, 48, 22, RGB(132, 180, 236));
    rect(x, y, 48, 7, RGB(112, 160, 224));
    rect(x, y + 22, 48, 10, RGB(236, 242, 250));
    rect(x, y + 22, 48, 1, RGB(198, 220, 246));
    disc(x + 40, y + 27, 6, 2, PINK); disc(x + 40, y + 27, 4, 1, RGB(236, 242, 250)); // the aim ring
    rect(x + 23, y + 12, 2, 16, RGB(64, 64, 96)); // the post
    for (int j = 0; j < 7; j++) for (int i = 0; i < 6; i++) if ((i + j) % 2) rect(x + 21 + i, y + 14 + j, 1, 1, RGB(40, 40, 72)); // the mesh
    rect(x + 20, y + 12, 8, 2, RGB(248, 248, 252)); rect(x + 20, y + 21, 8, 1, RGB(248, 248, 252)); // the white tape at the top, the cord below
    sprite(&art_mini[ADAM], k < 34 ? MINI_THROW : MINI_SIDE, x + 11, y + 18 - up, 0);
    sprite(&art_mini[CHARLY], k < 40 ? MINI_WINDUP : MINI_CHEER, x + 39, y + 18, 1);
    if (k >= 40 && k < 48) disc(x + 40, y + 26, 5 - (k - 40) / 2, 1, RGB(248, 248, 252)); // a puff of snow where it lands
    disc(bx, by, 4, 4, RGB(40, 40, 72)); disc(bx, by, 3, 3, RGB(248, 248, 252)); // the ball, with its seams
    rect(bx - 2, by - 1, 5, 1, RGB(88, 136, 216)); rect(bx, by - 3, 1, 3, RGB(232, 72, 72));
}


static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int go(int dx, int dd) { return (dx > 3 * ONE ? BTN_RIGHT : dx < -3 * ONE ? BTN_LEFT : 0) | (dd > 3 * ONE ? BTN_DOWN : dd < -3 * ONE ? BTN_UP : 0); }
// In how many frames the ball comes down into p's reach on the snow where p stands (-1: not within 90)
static int hands_in(const Volley *g, int p) {
    Ball b = g->b;
    for (int k = 0; k < 90; k++) {
        if (b.vz <= 0 && b.z <= g->s[p].z + HIGH * ONE) return k;
        if (fly(&b) == 3) return k;
    }
    return -1;
}
// A jump begun now: at which frame of the jump it meets the ball for a spike (0: not at all, or not as a spike). The run goes on in the air (move())
static int jump_meets(const Volley *g, const Match *m, int p) {
    Volley v = *g; // only the parts in_reach() and spikes() read
    Player *s = &v.s[p];
    int t = g->side[p], lo = t ? (NET + 8) * ONE : 4 * ONE, hi = t ? (W - 4) * ONE : (NET - 8) * ONE;
    s->jump = 0;
    for (int k = 1; k < 45; k++) {
        if (fly(&v.b)) return 0;
        s->x = clampi(s->x + s->vx, lo, hi); s->d += s->vd;
        s->jump = k; s->z = jump_z(k, NULL);
        if (s->z <= 0) return 0;
        if (v.b.vz <= 0 && m->tick + k - g->since >= GAP && in_reach(&v, s, &v.b)) return spikes(&v, p, s, &v.b) ? k : 0;
    }
    return 0;
}
// The d-pad a CPU holds for its spike: easy to read (0140): half the time none (the middle of their court), else the one of the 9 spots nearest to one of them
static int spike_pad(const Volley *g, const Match *m, int p) {
    int back = g->side[p] ? BTN_LEFT : BTN_RIGHT, best = 0;
    int64_t be = -1;
    for (int i = 0; i < 9; i++) {
        int pad = (i % 3 == 0 ? back : i % 3 == 1 ? back ^ (BTN_LEFT | BTN_RIGHT) : 0) | (i / 3 == 0 ? BTN_UP : i / 3 == 1 ? BTN_DOWN : 0), x, d;
        spike_spot(g, p, pad, &x, &d);
        for (int q = 0; q < MAXP; q++) if (m->here[q] && g->side[q] != g->side[p]) { int64_t e = dist2(g->s[q].x - x, g->s[q].d - d); if (be < 0 || e < be) { be = e; best = pad; } }
    }
    return luck(m, p, 8, g->hits + g->rallies) % 10 < 5 ? 0 : best;
}
static int inner_pad(const Volley *g, unsigned u, int p) { // the middle of their court, or one of the 4 spots next to it (never a corner)
    int back = g->side[p] ? BTN_LEFT : BTN_RIGHT;
    static const int ways[5] = { 0, 1, 2, BTN_UP, BTN_DOWN };
    int w = ways[u % 5];
    return w == 1 ? back : w == 2 ? back ^ (BTN_LEFT | BTN_RIGHT) : w;
}
// How a CPU (or the how-to's demo) plays. ex, ed: how many pixels off it stands; slow: frames before it runs; spike: how often (of 100) it spikes a 3rd touch by the net;
// wait: frames before it serves; err: how many pixels off the red box it lets go; serve_pad, over_pad: where its serves and overs go; timed: it waits for the top of
// the jump (a Smash), else off frames early (off > 0) or late (off < 0); shift: off the ball, a step toward where it comes down
typedef struct { int ex, ed, slow, spike, wait, err, serve_pad, over_pad, timed, off, shift, aim; } Plan;
static int play(const Volley *g, const Match *m, int p, const Plan *k) {
    const Player *s = &g->s[p];
    int t = g->side[p], x, d;
    if (g->phase == SERVE) {
        if (p == g->server) {
            if (g->waitrel) return 0;
            if (!g->holding) return g->t > k->wait && !(m->held[p] & BTN_A) ? BTN_A : 0;
            return k->serve_pad | (g->mark < clampi(g->box + k->err * ONE, 4 * ONE, (TRACK - 2) * ONE) ? BTN_A : 0); // lets go err pixels off the box
        }
        spot(g, m, p, t == g->serving ? g->server : -1, &x, &d);
        return go(x - s->x, d - s->d);
    }
    if (g->phase != RALLY) return 0;
    int when;
    Ball l = land(&g->b, &when);
    int out = g->on != t && outside(&l, 3); // it will land out: let it
    if (s->jump) return g->up == p ? k->aim : 0; // in the air: hold where the spike goes
    if (g->up != p || out || !ours(t, l.x)) { // not mine: back to my spot, a step toward where it comes down (0141)
        spot(g, m, p, -1, &x, &d);
        if (k->shift && !out) { // a third of the way at most (only up or down when it goes over), so never onto a friend
            int dx = ours(t, l.x) ? l.x - x : 0, dd = l.d - d, cap = (ours(t, l.x) ? SHIFT : SHIFTD) * ONE, e = isqrt((int64_t)dx * dx + (int64_t)dd * dd);
            if (e > 0) { int c = e / 3 < cap ? e / 3 : cap; x += (int)((int64_t)dx * c / e); d += (int)((int64_t)dd * c / e); }
        }
        return go(x - s->x, d - s->d);
    }
    if (m->tick - g->since < k->slow) return 0; // a fast ball: it starts to run late
    int third = g->on == t && g->touches == 2, b = go(l.x + k->ex * ONE - s->x, l.d + k->ed * ONE - s->d);
    if (third && luck(m, p, 5, g->hits) < (unsigned)k->spike && abs(l.x - NET * ONE) < 38 * ONE) { // a spike: B when a jump now meets the ball at the frame of the jump it wants
        int age = jump_meets(g, m, p);
        if (age && age <= (k->timed ? 22 : 22 + k->off)) return BTN_B | k->aim;
    }
    int in = hands_in(g, p);
    if (in >= 0 && in <= 30 && s->armed <= in && !(m->held[p] & BTN_A)) b |= BTN_A; // ready in time
    if (third && in >= 0 && in <= 2) b = (b & ~DIRS) | k->over_pad;                  // over: hold where it goes
    return b;
}
#define DEMO_SKIP 0x8000 // room.c fast-forwards the how-to while seat 0's demo returns this
// The how-to: line 0 a rally (up's ring blinks, they pass), line 1 serves (a power serve into a deep corner; nobody plays the ball, and a rally from before skips ahead),
// line 2 a set and a Smash (it skips ahead to the first touch of a side)
static int demo(const void *state, const Match *m, int p, int line) {
    const Volley *g = state;
    int back = g->side[p] ? BTN_LEFT : BTN_RIGHT;
    Plan k = { .wait = 30, .serve_pad = line == 1 ? back | BTN_UP : 0, .spike = line == 2 ? 100 : 40, .timed = 1, .shift = 1, .aim = line == 2 ? back | BTN_DOWN : 0 };
    int skip = line == 1 ? g->phase == POINT || (g->phase == RALLY && g->rally > 1) : line == 2 ? !(g->phase == RALLY && ours(g->on, g->b.x) && g->touches >= 1 && g->touches <= 2) : 0;
    if (line == 1 && g->phase == RALLY) return skip ? DEMO_SKIP : 0;
    return play(g, m, p, &k) | (skip && !p ? DEMO_SKIP : 0);
}
// A normal ball (a bump, a set, a plain over or serve, before a long rally gets fast) a CPU almost always reaches and passes (0136): 97 in 100.
// Against a spike (fast 1) it starts to run (SLOW + SLOWER a friend) frames late and stands up to (MISS + MISSER a friend + 4 a point ahead) pixels off, 30 in 100 times
// right on it; against a smash or power serve (fast 2) SLOWS and MISSS instead. A bigger team passes well to itself, so each CPU on it is weaker.
// Its form (0144, cpu_form -2 to 2): each step about 1/8 sooner or later, nearer or further, and 3 in 100 more or less often at the top of the jump.
static int cpu_late(const Volley *g, const Match *m, int p, int late) { // late: it sees the game that many frames late (for bots)
    int form = cpu_form(m, p);
    int ahead = clampi(g->pts[g->side[p]] - g->pts[!g->side[p]], 0, 3), more = clampi(members(g, m, g->side[p]) - 1, 0, 4);
    int now = g->hits * 64 + g->rallies; // a new guess for every touch and every serve
    int theirs = g->on != g->side[p], slip = luck(m, p, 10, now) >= 97, normal = !g->fast && g->overs <= LATE; // a normal ball: 3 in 100 it slips up. Its own team's passes never
    Plan k = { .spike = CPUSPIKE, .wait = 50 + (int)luck(m, p, 4, g->rallies) * 3 / 4, .shift = 1 };
    if (g->phase == RALLY && theirs && (slip || !normal)) {
        int smash = g->fast == 2, miss = slip ? 100 : ((smash ? MISSS : MISS) + more * MISSER + ahead * 4 + g->late * 10) * (8 - form) / 8; // a long rally: worse every time over
        k.slow = ((smash ? SLOWS : SLOW) + more * SLOWER) * (8 - form) / 8 - late;
        int vx = g->b.vx, vd = g->b.vd, v = isqrt((int64_t)vx * vx + (int64_t)vd * vd);
        if ((int)luck(m, p, 3, now) < miss && v > 0) { // it misses: it stands a step to the side of the ball's way, just out of reach
            int e = (REACH + DIG + 4 + (int)luck(m, p, 1, now) % 10) * (luck(m, p, 2, now) & 1 ? 1 : -1);
            k.ex = -e * vd / v; k.ed = e * vx / v * 3 / 4; k.slow = 0; // it guessed wrong at once
        }
    }
    k.err = (int)(luck(m, p, 6, g->rallies) % 35) - 17; // its serve: 1 in 7 a power serve, to the middle or a spot next to it
    k.serve_pad = inner_pad(g, luck(m, p, 7, g->rallies), p);
    k.over_pad = luck(m, p, 9, g->hits) < 50 || g->overs >= LATE || !g->time ? 0 : inner_pad(g, luck(m, p, 11, g->hits), p); // a long rally: no d-pad, so into the gap
    unsigned u = luck(m, p, 15, g->hits);
    k.timed = (int)u < CPUTIMED + form * 3; // its spike: a Smash by luck, else 4 to 10 frames early or late
    k.off = (4 + (int)(u / 7 % 7)) * (u & 1 ? 1 : -1);
    k.aim = spike_pad(g, m, p);
    return play(g, m, p, &k);
}
static int cpu(const void *state, const Match *m, int p) { return cpu_late(state, m, p, 0); }

// The results page: the most smashes (3 or more), else the longest rally (0140) when it was longer than a serve and one bump, set and over
static int fun(const void *state, const Match *m, char *t, int size) {
    const Volley *g = state;
    int best = -1;
    for (int p = 0; p < MAXP; p++) if (g->smashes[p] >= 3 && (best < 0 || g->smashes[p] > g->smashes[best])) best = p;
    if (best >= 0) { snprintf(t, size, "Most smashes: %s (%d)", names[m->who[best]], (int)g->smashes[best]); return 1; }
    if (g->longest < 7) return 0;
    snprintf(t, size, "Longest rally: %d hits", (int)g->longest);
    return 1;
}

const GameDef game_volley = { "Snow Volleyball", "Pass it on and spike it over!", { "+: Run to the pink ring", "A: Pass. Hold A, let go: Serve", "B: Jump. 2nd or 3rd hit: Spike!" },
                             6, 0, SONG_PARTY, GAME(Volley), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "points", .own = "points", .balance = 1, .fun = fun };
