// Ping Pong for two, the rules of Christmas Park's Ping Pong (Medium), but kinder (decision 0129): you reach a bit farther (+6 px to the side since 0168,
// it was +12), you walk faster, and the ball is slower, most of all early in a rally. Christmas Park's own game (gba/) stays as it was. First to 5 points, 2 ahead.
// Every CPU plays like Christmas Park's Medium CPU (0168, see "The CPU" below): it runs to the ball, places its returns, attacks your easy balls and floats.
// You hit the ball by yourself when you stand near it. Hold A (forehand) or B (backhand) and let go at the ball for a
// power shot; a high ball becomes a smash. Serve: hold A or B, let go when the marker is in the red box.
// Everyone sees themselves at the bottom of the screen. It's played in Ma Long's TV hall from Christmas Park (0134).
// The automatic swing and "Too late" go by time, not pixels (0134), and a person's buttons are judged by the frame they were pressed
// (m->lag: a slow connection delays them), from a few frames of history (Seen).
// TEAMS (0146): 2 people play exactly the above, 1 against 1 (GameDef.duel). 3 to 10 always play in two teams that the room evens out with CPUs
// (.add_up, .balance). The game starts on a pick screen: everyone picks who on the other team they want to play, a pick makes a pair at once
// (first come). A pick that loses the race (the same frame: the lower seat wins it, or a press after the one you point at was taken) does nothing
// but a miss sound: your cursor stays and you pick again, never someone you didn't point at. When only CPUs are left they pair up by themselves, the
// last two pair by themselves, and whoever has the host's powers (m->boss, 0145) can hold A to pair the rest at random. Someone left over because people left gets a
// CPU playing for one who left on the other team. Then every pair plays one match at its own table, all at the same time (a Table each, the 1 v 1
// game above). After your match you watch the closest match still on, "Waiting for 2 matches", and Left/Right shows the other tables (0148); the boss
// (m->boss), after their own match, can hold A: CPUs finish every match still on from the score as it is (Pong.finish), the rules don't change. When no person
// plays any match still on (only CPUs, or people on a break), those matches finish by themselves at once, fast and silent (Pong.skip, 0168): nobody waits
// for CPUs. A match won is +1 for the team; equal wins: more points over the whole team wins
// (m->score = wins * 4096 + points), still equal: a tie. Someone who leaves or is removed mid-match: a CPU finishes it for them (Table.bot), it counts.
// Party Mode and Team Party have it too (2 people: 1 v 1).
#include "../park.h"
void ui_page(const char *title, int tick); // gfx.c (room.h): the pick screen looks like the room's teams screen
void ui_hint(const char *t);

#define PONE 65536 // fixed point: 1 pixel
#define PX(v) ((int32_t)((v) * PONE))
#define TABLE_W PX(44) // half width; x 0 is the middle
#define TABLE_L PX(36.5) // half length; z 0 is the net, player 0 stands at +z, player 1 at -z
#define FLOOR PX(-10)
#define CHARGE_FULL 24
#define SWING 12
#define SMASH 12
#define SMASH_CONTACT 2
#define SERVE_SWING 14
#define SERVE_TRACK 58
#define POINT_PAUSE 80
#define CHEER 50
#define TRAIL 9
#define DONE_CHEER 90 // after the last point, before the results

enum { SERVE, RALLY, POINT, DONE };
enum { SHOT_PLAIN, SHOT_POWER, SHOT_SMASH, SHOT_SERVE };
enum { MSG_NONE, MSG_YOUR_SERVE, MSG_DEUCE, MSG_THEY_SERVE, MSG_TOO_SLOW, MSG_PERFECT_SERVE, MSG_PERFECT_SPIN, MSG_STRONG, MSG_WEAK,
       MSG_PERFECT_SMASH, MSG_PERFECT_SHOT, MSG_SMASH, MSG_POWER, MSG_BLOCK, MSG_SMASH_WIN, MSG_ACE, MSG_NICE, MSG_MISSED, MSG_NET, MSG_OUT,
       MSG_BAD_SERVE, MSG_YOU_WIN, MSG_THEY_WIN };
enum { HINT_NONE, HINT_EARLY, HINT_LATE, HINT_POWER, HINT_TOO_EARLY };

typedef struct { int32_t x, z, h, vx, vz, vh, spin, dip; } Ball; // h 0 is the table top
typedef struct { int32_t x, z, h; } Spot;
typedef struct {
    int32_t x, z;                     // as this player sees it: z is how far from the net
    int32_t moving, walk, swing, smash, serve_swing, paddle_side;
    Spot aim;                         // where the swing meets the ball (on the table, not as they see it)
    int32_t a_hold, b_hold, charging, charge; // charging: 1 forehand (A), -1 backhand (B)
    int32_t serve_dir;
    int32_t msg, msg_timer, msg_red, hint, hint_timer;
} Player;
// What a person saw at the start of a step: their buttons are judged against it when they reach the game late (m->lag)
#define SEEN 8 // more than LAG_MAX
typedef struct { Ball ball; int32_t phase, hitter, bounces, x[2], z[2]; } Seen; // (not the charge: all their buttons are late by the same, so it's right as it is)
typedef struct {
    uint32_t seed;
    int32_t seat[2]; // who plays on side 0 and side 1
    int32_t tick, phase, timer, server, first, winner;
    int32_t score[2];
    Player p[2];
    Ball ball;
    int32_t hitter, bounces, hits, whiffed, shot, perfect, hold;
    int32_t aiming, wait_release, mark, target; // the serve bar; aiming: 1 A, 2 B
    int32_t serve_pending, serve_tx, serve_tz, serve_frames, serve_spin, serve_dip;
    int32_t freeze, shake, flash, burst, cheer, trail;
    Spot burst_at, history[TRAIL];
    int32_t held[2];
    int32_t noises, noise_id[8], noise_who[8]; // the sounds of this step. who: 1 side 0 hears it, 2 side 1, 3 everyone
    int32_t lag[2], now, late; // lag: m->lag of each side. now: this step's place in seen[]. late: frames until a missed ball counts (see update_ball)
    Seen seen[SEEN];           // the start of the last SEEN steps
    int32_t longest;           // the most hits in one rally, for the results page (0140): only counted, it changes nothing
    int32_t bot[2];            // teams (0146): the buttons of the CPU that finishes a side's match for someone who left (m->here 0)
    int32_t idle;              // 0150 (second audit): frames the serve waited for a person who pressed nothing. At IDLE_SERVE a CPU serves for them
    int32_t power, serve_q, hit_tick, recv_x; // 0152, for the CPU: how hard the last shot was in Christmas Park's numbers (see POWER_), the serve's quality,
                                              // the tick it was hit (or the serve bounced), and where the one it goes to stood then
    int32_t cpu[2];            // 0168: a CPU plays this side now (set every step by table_step): only then do CPU_FLOAT, CPU_DRIVE and CPU_AIM count
    int32_t hit_x, came;       // 0168, for the CPU: where the hitter stood when they hit, and how hard the ball they returned was (Christmas Park's numbers)
    int32_t strain[2];         // 0168: power shots and smashes side s had to face this rally (a PERFECT counts 2, at most STRAIN_MAX): Christmas Park's "off balance"
} Table;

#define TABLES 5 // teams: at most 5 against 5
enum { PICK, INTRO, MATCHES }; // teams: the pick screen, "Get ready" at your table, the matches. Without teams it's MATCHES at once
typedef struct {
    int32_t stage, timer, tables, hold, holder; // hold: frames the boss (m->boss) has held A on the pick screen or, after their match, to let CPUs finish; holder: that boss (a new boss starts again)
    int32_t finish;      // 0148: the boss held A after their match: CPUs finish every match still on, from the score as it is (the points and win-by-2 stay)
    int8_t table[MAXP];  // each seat's table, -1: none (yet)
    int8_t cur[MAXP];    // the pick screen: whom on the other team they point at (a seat)
    int8_t watch[MAXP];  // after their match: the table they watch, -1: their own
    int8_t bot[MAXP];    // the pick screen: a CPU, or one playing for someone (they hold CPU_MARK)
    int8_t jump[MAXP];   // the pick screen: frames since the cursor moved by itself (whom it was on left); A doesn't pick while a press may still be from before
    int8_t in[MAXP];     // in the game at the start (to know who left)
    int32_t wins[2], points[2]; // by team: matches won, points over all its matches
    Table t[TABLES];
    int16_t still[MAXP]; // 0150 (second audit): the pick screen: frames without a button from them. At IDLE_PICK a CPU picks for them (they count as a CPU there)
    int32_t skip;        // 0168: every match still on was CPU against CPU: they finish by themselves, SKIP_STEPS steps a frame (Pong.finish is set too)
} Pong;
#define CPU_MARK (BTN_L | BTN_R | BTN_X | BTN_Y) // what cpu() holds on the pick screen: "I'm a CPU, pair me with anyone". A person never needs all four
#define FAST 0x8000      // room.c's DEMO_SKIP: the how-to skips the pick screen and the "Get ready"
#define PICK_WAIT 20     // the pick screen ignores buttons this long: a press left over from before
#define JUMP_WAIT (LAG_MAX + 2) // after the cursor moved by itself, A misses this long: the press may have been made at whom it was on
#define HOLD_PAIR 90     // the boss (m->boss) holds A this long: the rest are paired at random (like the room's HOLD_GO)
#define INTRO_FRAMES 90
#define WIN_SCORE 4096   // m->score in teams: wins * WIN_SCORE + points
// Ping Pong never waits for ever (Adam, 0150's second audit): 20 seconds without a button from the one who serves (or who still has to pick), and a CPU
// serves (or picks) for them. 20, not 10, so a short connection problem doesn't hand it over. Points and win-by-2 stay. Their START menu may be open
// (m->menus): the other player's hint says so
#define IDLE_SERVE 1200
#define IDLE_PICK 1200



#define GRAVITY PX(0.08)
#define X_LIMIT PX(62)
#define Z_MIN PX(44)
#define Z_START PX(46)
#define Z_MAX PX(54)
#define REACH_X PX(28) // Christmas Park: 22 and 6. Wider here: returning was too hard (decision 0129). It was 34 (+12) until version 30; Adam found that too
                       // obvious and halved the extra (0168): +6. A charged swing follows it (+6 on the strong side, -8 on the other: 34 and 20, Christmas Park 28 and 14)
#define REACH_BACK PX(10)
// The automatic swing waits until the ball is this many frames from you. Christmas Park waits until it's 4 pixels in front (AUTO_HIT_FRONT, its
// decision 0040: later, so there's time to start a charged hit). Its balls come at 1.1 to 1.6 pixels a frame (Medium), so that is about 3 frames.
// This ball is slower, so 4 pixels came too early here (0134): time, not pixels
#define AUTO_FRAMES 3
#define EARLY_FRAMES 5 // ... but if waiting would miss the ball (it drops too low or goes out of reach), it still swings from this many frames
#define LATE_FRAMES 3 // held A or B too long: a soft block ("Too late!") this many frames after the ball reached you. Christmas Park: 4 pixels
#define HIT_MIN_H PX(-7)
#define POINTS 5
// Not in Christmas Park: its rules are for playing the computer, and two people would rally forever.
#define FAST_REACH PX(27) // the automatic swing reaches less far for a charged shot or a perfect serve ...
#define FLOAT_FRAMES 64 // ... and floats it back high, ready to be smashed
#define HEAT 6 // and the longer the rally, the faster the plain returns (Christmas Park: half as much) and the charged shots (up to this many frames)
#define WIDE 12 // after this many hits the plain returns stop going to the middle: wider and wider, and after twice as many faster and flatter too. So someone also gets a point when nobody ever charges

// 0168: what a CPU holds to tell the game how it returns a ball. Only on a side a CPU plays (Table.cpu): a person's L, R, X and Y do nothing in Ping Pong.
// Christmas Park's CPU chooses its shot itself (think_cpu, cpu_hit); this CPU only has buttons, so these say it
#define CPU_AIM_L BTN_L // its plain return goes to its left ...
#define CPU_AIM_R BTN_R // ... or its right, 6 to 30 px from the middle (Christmas Park: cpu_aim_x for its normal shot), not to the middle like yours
#define CPU_FLOAT BTN_X // a slow, high floater (its PLAN_WEAK) on a ball the automatic swing would return plainly: smash it!
#define CPU_DRIVE BTN_Y // a plain return of a power shot or smash, where the automatic swing would float it (its PLAN_NORMAL on your smash)
#define STRAIN_MAX 6    // Christmas Park's TIRED_MAX: after this many power shots in a rally (a PERFECT counts 2) the CPU can't dive or read your wind-up

enum { TOUCH_NONE, TOUCH_NET, TOUCH_TABLE, TOUCH_FLOOR };
// How hard a shot is for the CPU, Christmas Park's numbers (gba/src/games/pingpong.cpp, its CPU's "difficulty" is this + how far it must run): a lob, a plain
// return, a power shot or smash plus up to POWER_CHARGE for a full meter and POWER_PERFECT for a PERFECT one. The serves are in serve()
enum { POWER_LOB = 8, POWER_PLAIN = 12, POWER_DRIVE = 36, POWER_SMASH = 50, POWER_CHARGE = 20, POWER_PERFECT = 26 };

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
static int32_t imax(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t mul(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b / PONE); }
static int side(int p) { return p ? -1 : 1; } // turns the table's x and z into what player p sees, and back
static int range(Table *g, int lo, int hi) {
    g->seed ^= g->seed << 13; g->seed ^= g->seed >> 17; g->seed ^= g->seed << 5;
    return lo + (int)(g->seed % (uint32_t)(hi - lo + 1));
}
static void noise(Table *g, int id, int who) {
    if (g->noises < 8) { g->noise_id[g->noises] = id; g->noise_who[g->noises++] = who; }
}
static void say(Table *g, int p, int msg, int frames) { g->p[p].msg = msg; g->p[p].msg_timer = frames; g->p[p].msg_red = 0; }
static void hint(Table *g, int p, int h) { g->p[p].hint = h; g->p[p].hint_timer = 45; }
static Spot ball_spot(const Table *g) { return (Spot){ g->ball.x, g->ball.z, g->ball.h }; }

// ---- the ball
static int over_table(const Ball *b) { return iabs(b->x) <= TABLE_W && iabs(b->z) <= TABLE_L; }

static int step_ball(Ball *b) {
    int32_t old = b->z;
    b->vx += b->spin;
    b->x += b->vx;
    b->z += b->vz;
    b->vh -= GRAVITY + b->dip;
    b->h += b->vh;
    if (((old < 0 && b->z >= 0) || (old > 0 && b->z <= 0)) && b->h < PX(7) && b->h > PX(-2) && iabs(b->x) <= TABLE_W + PX(3)) {
        b->z = old < 0 ? -PONE : PONE;
        b->vz = -b->vz / 5;
        b->vx /= 2;
        b->spin = 0;
        if (b->vh > 0) b->vh = 0;
        return TOUCH_NET;
    }
    if (b->vh >= 0) return TOUCH_NONE;
    if (over_table(b) && b->h <= 0 && b->h - b->vh > PX(-3)) {
        b->h = b->dip = 0;
        b->vh = -mul(b->vh, PX(0.8));
        b->vx += b->spin * 14; // spin makes it jump sideways
        b->spin /= 2;
        if (b->vh < PX(0.3)) { b->vh = 0; b->vx = mul(b->vx, PX(0.7)); b->vz = mul(b->vz, PX(0.7)); }
        return TOUCH_TABLE;
    }
    if (b->h <= FLOOR) {
        b->h = FLOOR;
        b->dip = b->spin = 0;
        b->vh = b->vh / -2;
        b->vx = mul(b->vx, PX(0.7));
        b->vz = mul(b->vz, PX(0.7));
        if (b->vh < PX(0.3)) b->vh = 0;
        return TOUCH_FLOOR;
    }
    return TOUCH_NONE;
}

// Lands the ball on (tx, tz) after n frames, or more if the net is in the way.
static void plan(Ball *b, int32_t tx, int32_t tz, int n, int least) {
    int32_t gravity = GRAVITY + b->dip;
    if (n < least) n = least;
    for (int i = 0; i < 30; i++, n += 2) {
        int t = n * (n + 1) / 2;
        b->vx = (tx - b->x - b->spin * t) / n;
        b->vz = (tz - b->z) / n;
        b->vh = (gravity * t - b->h) / n;
        if (!b->vz || (b->z > 0) == (b->vz > 0)) return;
        int at = (iabs(b->z) + iabs(b->vz) - 1) / iabs(b->vz); // the frame it crosses the net
        if (at >= n || b->h + b->vh * at - gravity * (at * (at + 1) / 2) >= PX(11)) return;
    }
}

// ---- points
static int deuce(const Table *g) { return g->score[0] >= POINTS - 1 && g->score[1] >= POINTS - 1; }
static int match_over(const Table *g) {
    return (g->score[0] >= POINTS || g->score[1] >= POINTS) && iabs(g->score[0] - g->score[1]) >= 2;
}

static void hold_ball(Table *g) {
    const Player *s = &g->p[g->server];
    int d = side(g->server);
    g->ball = (Ball){ d * (s->x + PX(9) * s->serve_dir), d * (s->z - PX(2)), PX(2 + g->timer / 8 % 2), 0, 0, 0, 0, 0 };
}

static void start_serve(Table *g) {
    int played = g->score[0] + g->score[1];
    g->phase = SERVE;
    g->timer = 0;
    g->server = (g->first + (deuce(g) ? played : played / 2)) % 2;
    g->hits = g->bounces = g->whiffed = g->hold = g->serve_pending = g->aiming = g->trail = 0;
    g->strain[0] = g->strain[1] = 0;
    g->wait_release = 1;
    for (int p = 0; p < 2; p++) { g->p[p].charging = g->p[p].charge = 0; g->p[p].z = Z_START; }
    g->p[g->server].serve_dir = g->p[g->server].x > 0 ? -1 : 1;
    say(g, g->server, deuce(g) && g->score[0] == g->score[1] ? MSG_DEUCE : MSG_YOUR_SERVE, 70);
    say(g, !g->server, MSG_THEY_SERVE, 70);
    hold_ball(g);
}

static void award(Table *g, int winner, int good, int bad) {
    g->winner = winner;
    g->score[winner]++;
    if (g->hits > g->longest) g->longest = g->hits;
    g->phase = POINT;
    g->timer = g->serve_pending = g->aiming = 0;
    g->cheer = CHEER;
    for (int p = 0; p < 2; p++) g->p[p].charging = g->p[p].charge = 0;
    say(g, winner, good, POINT_PAUSE);
    say(g, !winner, bad, POINT_PAUSE);
    g->p[!winner].msg_red = 1;
    noise(g, SFX_POINT, 1 << winner);
    noise(g, SFX_MISS, 1 << !winner);
    if (g->hits >= 10) noise(g, SFX_CHEER, 3); // a long rally
}
static void fault(Table *g, int msg) { award(g, !g->hitter, msg, msg); }
static void receiver_failed(Table *g) {
    award(g, g->hitter, g->shot == SHOT_SMASH ? MSG_SMASH_WIN : g->shot == SHOT_SERVE ? MSG_ACE : MSG_NICE, MSG_MISSED);
}
// The receiver missed it. But someone holding A or B whose buttons come late (m->lag) may have let go in time: wait for that first
static int holding(const Table *g, int p) { // holding A or B, or on their own Miyoo already (m->lag)
    int hold = g->p[p].a_hold > g->p[p].b_hold ? g->p[p].a_hold : g->p[p].b_hold;
    return g->p[p].charging || (hold && hold + g->lag[p] >= 8);
}
static void missed(Table *g) {
    int p = !g->hitter;
    if (g->lag[p] && holding(g, p)) { if (!g->late) g->late = g->lag[p]; }
    else receiver_failed(g);
}

// ---- shots
static void start_trail(Table *g, int frames) {
    g->trail = frames;
    for (int i = 0; i < TRAIL; i++) g->history[i] = ball_spot(g);
}
static void big_hit(Table *g, int trail) { // PERFECT: everything stops for a moment
    start_trail(g, trail);
    g->freeze = 7;
    g->shake = 14;
    g->flash = 12;
    g->burst = 14;
    g->burst_at = ball_spot(g);
    noise(g, SFX_WHOOSH, 3);
    noise(g, SFX_PP_PERFECT, 3);
}
static void after_hit(Table *g, int p, int shot) {
    g->hit_tick = g->tick; g->recv_x = g->p[!p].x;
    g->hit_x = g->p[p].x; g->came = shot == SHOT_SERVE ? 0 : g->power; // (for the CPU: g->power is still the ball p just returned)
    g->hitter = p;
    g->shot = shot;
    g->bounces = g->whiffed = g->trail = g->late = 0;
    g->hits++;
    g->phase = RALLY;
}
static void swing(Table *g, int p, Spot at) {
    Player *me = &g->p[p];
    me->swing = SWING;
    me->smash = me->serve_swing = 0;
    me->paddle_side = side(p) * at.x >= me->x ? 1 : -1;
    me->aim = at;
}

static void push(Table *g, int p, int n, int32_t depth) { // no button, or held too long
    int32_t tx = clamp(g->ball.x / 2, PX(-16), PX(16));
    int wide = clamp((g->hits - WIDE) * 2, 0, 34), aim = g->cpu[p] && n < FLOAT_FRAMES ? (g->held[p] & CPU_AIM_L ? -1 : g->held[p] & CPU_AIM_R ? 1 : 0) : 0;
    if (aim) tx = side(p) * aim * range(g, 6, 30) * PONE; // 0168: a CPU places its plain return, like Christmas Park's
    else if (wide) tx = clamp(tx + range(g, -wide, wide) * PONE, PX(-36), PX(36));
    swing(g, p, ball_spot(g));
    g->ball.spin = 0;
    g->ball.dip = n < 26 ? (26 - n) * PX(0.015) : 0;
    plan(&g->ball, tx, -side(p) * depth, n, 16);
    g->p[p].charging = g->p[p].charge = 0;
    after_hit(g, p, SHOT_PLAIN);
    g->power = n >= FLOAT_FRAMES ? POWER_LOB : POWER_PLAIN; // a float or "Too late": a lob
    noise(g, SFX_PADDLE, 3);
}

static int32_t reach_dz(const Table *g, int p) { return side(p) * g->ball.z - g->p[p].z; }
static int32_t toward(const Ball *b, int p) { int32_t v = side(p) * b->vz; return v > PX(0.25) ? v : PX(0.25); } // how fast it comes at p (a frame's worth of dz)

// The game as it is now, and as person p saw it when they pressed what reaches the game now: the start of the step m->lag frames ago (after: its end)
static Seen seen_now(const Table *g) {
    Seen s = { g->ball, g->phase, g->hitter, g->bounces, { g->p[0].x, g->p[1].x }, { g->p[0].z, g->p[1].z } };
    return s;
}
static Seen seen_by(const Table *g, int p, int after) {
    int k = g->lag[p] - after;
    if (k > g->now) k = g->now;
    return k < 0 ? seen_now(g) : g->seen[(g->now - k) % SEEN];
}
static int32_t seen_dz(const Seen *s, int p) { return side(p) * s->ball.z - s->z[p]; }
static int charged_reach(const Seen *s, int p, int charging) {
    int32_t dx = (side(p) * s->ball.x - s->x[p]) * charging, dz = seen_dz(s, p); // dx > 0: the strong side
    return s->ball.h >= HIT_MIN_H && dz >= PX(-20) && dz <= REACH_BACK && dx <= REACH_X + PX(6) && dx >= -(REACH_X - PX(8));
}

// Let go of A or B: judged by what they saw when they let go
static void release(Table *g, int p, int b) {
    Player *me = &g->p[p];
    Seen s = seen_by(g, p, 0);
    if (g->hitter == p || s.hitter == p || s.phase != RALLY || s.bounces != 1 || !charged_reach(&s, p, me->charging)) { // swung at nothing
        if (s.hitter != p && seen_dz(&s, p) < 0) hint(g, p, HINT_TOO_EARLY);
        swing(g, p, (Spot){ side(p) * (me->x + me->charging * PX(12)), side(p) * me->z, PX(8) });
        me->charging = me->charge = 0;
        noise(g, SFX_WHOOSH, 3);
        return;
    }
    int32_t dz = seen_dz(&s, p);
    int pct = me->charge * 100 / CHARGE_FULL, sweet = dz >= PX(-9) && dz <= PX(3), perfect = pct >= 75 && sweet, high = g->ball.h >= PX(16);
    g->strain[!p] = clampi(g->strain[!p] + (perfect ? 2 : 1), 0, STRAIN_MAX); // 0168: the other side is a bit more off balance this rally (only the CPU minds)
    int to = -me->charging, aim = b & BTN_LEFT ? -1 : b & BTN_RIGHT ? 1 : 0; // forehand goes left, backhand right
    int width = (aim == to ? 38 : aim == -to ? 12 : 26) - range(g, 0, perfect ? 2 : 8);
    int slow = high ? 37 : 44, fast = high ? 23 : 30; // a bit slower than Christmas Park (34, 40, 20, 27)
    if (width > 36) width = 36;
    me->smash = SMASH;
    me->swing = me->serve_swing = 0;
    me->paddle_side = me->charging;
    me->aim = ball_spot(g);
    g->ball.spin = g->ball.dip = 0;
    plan(&g->ball, side(p) * to * width * PONE, -side(p) * PX(24), slow - (slow - fast) * pct / 100 - (perfect ? 4 : 0) - clamp(g->hits / 2, 0, HEAT), 14);
    me->charging = me->charge = 0;
    after_hit(g, p, high ? SHOT_SMASH : SHOT_POWER);
    g->power = (high ? POWER_SMASH : POWER_DRIVE) + POWER_CHARGE * pct / 100 + (perfect ? POWER_PERFECT : 0);
    g->hold = SMASH_CONTACT; // the ball waits for the paddle
    g->perfect = perfect;
    say(g, p, perfect ? (high ? MSG_PERFECT_SMASH : MSG_PERFECT_SHOT) : high ? MSG_SMASH : MSG_POWER, perfect ? 50 : 36);
    if (!perfect) hint(g, p, dz < PX(-9) ? HINT_EARLY : dz > PX(3) ? HINT_LATE : HINT_POWER);
}

static void charge(Table *g, int p, int b) {
    Player *me = &g->p[p];
    me->a_hold = b & BTN_A ? me->a_hold + 1 : 0;
    me->b_hold = b & BTN_B ? me->b_hold + 1 : 0;
    if (g->phase != RALLY) { me->charging = me->charge = 0; return; }
    if (!me->charging) {
        int hold = me->a_hold >= 8 ? me->a_hold : me->b_hold;
        if (hold < 8) return;
        me->charging = me->a_hold >= 8 ? 1 : -1;
        me->charge = clamp(hold - 8, 0, CHARGE_FULL);
    } else if (b & (me->charging > 0 ? BTN_A : BTN_B)) {
        if (me->charge == CHARGE_FULL - 1) noise(g, SFX_PP_CHARGED, 1 << p);
        if (me->charge < CHARGE_FULL) me->charge++;
    } else release(g, p, b);
}

static void move(Table *g, int p, int b) {
    Player *me = &g->p[p];
    int32_t x = me->x, z = me->z, part = me->charging ? PX(0.4) : PONE;
    int serving = g->phase == SERVE && g->server == p;
    if (g->phase != DONE && !(serving && g->aiming)) {
        if (b & BTN_LEFT) me->x -= mul(PX(1.9), part);
        else if (b & BTN_RIGHT) me->x += mul(PX(1.9), part);
    }
    if (g->phase != DONE && !serving) {
        if (b & BTN_UP) me->z -= mul(PX(0.8), part);
        else if (b & BTN_DOWN) me->z += mul(PX(0.8), part);
    }
    me->x = clamp(me->x, -X_LIMIT, X_LIMIT);
    me->z = clamp(me->z, Z_MIN, Z_MAX);
    me->moving = me->x != x || me->z != z;
    me->walk = me->moving ? me->walk + 1 : 0;
}

// ---- the serve: hold, and let go when the marker is in the red box
static void serve(Table *g, int b, int quality) { // 0 weak, 1 ok, 2 strong, 3 perfect
    static const int8_t fast_frames[4] = { 52, 46, 40, 31 }, spin_frames[4] = { 62, 59, 55, 51 }; // slower than Christmas Park: easier to return
    static const int32_t spins[4] = { PX(0.008), PX(0.015), PX(0.022), PX(0.03) };
    static const int8_t serve_fast_power[4] = { 10, 20, 32, 46 }, serve_spin_power[4] = { 8, 18, 32, 48 }; // Christmas Park's SERVE_FAST_POWER, SERVE_SPIN_POWER
    // Christmas Park has 21 for a perfect fast serve (24 on Easy): between two people that was an ace far too often
    int p = g->server, s = side(p), top = g->aiming == 1, aim = b & BTN_LEFT ? -1 : b & BTN_RIGHT ? 1 : 0;
    Player *me = &g->p[p];
    me->serve_swing = SERVE_SWING;
    me->swing = me->smash = 0;
    g->serve_tx = s * (aim ? aim * 30 : range(g, -18, 18)) * PONE;
    g->serve_tz = -s * PX(top ? 26 : 18);
    g->serve_frames = top ? fast_frames[quality] : spin_frames[quality];
    g->serve_spin = top ? 0 : s * (aim ? aim : range(g, 0, 1) ? 1 : -1) * spins[quality];
    g->serve_dip = top && quality == 3 ? PX(0.2) : 0;
    int32_t first = clamp(g->ball.x + (g->serve_tx - g->ball.x) / 4, PX(-40), PX(40));
    g->ball.spin = g->ball.dip = 0;
    plan(&g->ball, first, s * PX(20), g->serve_dip ? 11 : 12, g->serve_dip ? 1 : 16);
    g->aiming = 0;
    after_hit(g, p, SHOT_SERVE);
    g->power = top ? serve_fast_power[quality] : serve_spin_power[quality]; g->serve_q = quality * 2 + top; // (for the CPU)
    g->serve_pending = 1;
    g->perfect = quality == 3;
    if (quality == 3) big_hit(g, 30);
    else noise(g, SFX_PADDLE, 3);
    if (quality != 1) say(g, p, quality == 3 ? (top ? MSG_PERFECT_SERVE : MSG_PERFECT_SPIN) : quality ? MSG_STRONG : MSG_WEAK, quality == 3 ? 40 : 30);
}

static void serve_bar(Table *g, int b, int pressed) {
    Player *me = &g->p[g->server];
    int s = side(g->server);
    if (g->wait_release) {
        if (!(b & (BTN_A | BTN_B))) g->wait_release = 0;
        return;
    }
    if (!g->aiming) {
        me->serve_dir = me->x > 0 ? -1 : 1;
        if (!(pressed & (BTN_A | BTN_B))) return;
        g->aiming = pressed & BTN_A ? 1 : 2;
        g->mark = 0;
        g->target = range(g, 26, 50);
    }
    g->mark += PX(0.8);
    int32_t mark = g->mark - g->lag[g->server] * PX(0.8); // where it was when they let go (m->lag)
    if (mark >= SERVE_TRACK * PONE) {
        g->aiming = 0;
        g->wait_release = 1;
        noise(g, SFX_BUMP, 1 << g->server);
        say(g, g->server, MSG_TOO_SLOW, 50);
        return;
    }
    int32_t f = g->mark / g->target, h = PX(4) + mul(f, PONE - f) * 120; // falls back to the paddle at the red box
    g->ball.x = s * (me->x + PX(6) * me->serve_dir);
    g->ball.z = s * (me->z - PX(3));
    g->ball.h = h > 0 ? h : 0;
    if (b & (g->aiming == 1 ? BTN_A : BTN_B)) return;
    int miss = (iabs(mark - g->target * PONE) + PONE / 2) / PONE, quality = miss <= 1 ? 3 : miss <= 7 ? 2 : miss <= 12 ? 1 : 0;
    if (quality != 3) hint(g, g->server, mark < g->target * PONE ? HINT_EARLY : HINT_LATE);
    serve(g, b, quality);
}

// Can the receiver get to this serve?
static int serve_reachable(const Table *g) {
    Ball b = g->ball;
    for (int f = 0, landed = 0; f < 200; f++) {
        int c = step_ball(&b);
        if (c == TOUCH_NET || (c == TOUCH_FLOOR && !landed)) return 1; // a fault anyway
        if (c == TOUCH_TABLE) landed = 1;
        if (landed && (c == TOUCH_FLOOR || -side(g->hitter) * b.z >= Z_START)) return iabs(b.x) <= X_LIMIT - PX(4);
    }
    return 1;
}

static void serve_bounce(Table *g) {
    Ball from = g->ball;
    for (int i = 0; i < 7; i++) {
        g->ball = from;
        g->ball.spin = g->serve_spin;
        g->ball.dip = g->serve_dip;
        plan(&g->ball, g->serve_tx, g->serve_tz, g->serve_frames, 16);
        if (serve_reachable(g)) break;
        if (i < 2 && g->serve_spin) g->serve_spin /= 2;
        else g->serve_tx = g->serve_tx / 5 * 4;
    }
    if (g->perfect) start_trail(g, 40);
    g->hit_tick = g->tick; g->recv_x = g->p[!g->hitter].x; // the CPU sees where it really goes from here
}

static void update_ball(Table *g) {
    if (g->phase == POINT && (iabs(g->ball.x) > PX(160) || iabs(g->ball.z) > PX(110))) return;
    int c = step_ball(&g->ball);
    if (g->phase == POINT) {
        if (c > TOUCH_NET && g->ball.vh > PX(0.6)) noise(g, SFX_BOUNCE, 3);
        return;
    }
    if (c) noise(g, c == TOUCH_NET ? SFX_BUMP : SFX_BOUNCE, 3);
    if (g->late) return; // already missed
    if (c == TOUCH_NET) fault(g, MSG_NET);
    else if (c == TOUCH_TABLE) {
        int own = (g->ball.z > 0 ? 0 : 1) == g->hitter;
        g->trail = 0;
        if (g->serve_pending) {
            g->serve_pending = 0;
            if (own) serve_bounce(g);
            else fault(g, MSG_BAD_SERVE);
        } else if (own) fault(g, MSG_NET);
        else if (++g->bounces >= 2) missed(g);
    } else if (c == TOUCH_FLOOR) {
        if (g->bounces) missed(g);
        else fault(g, MSG_OUT);
    }
}

// the ball drops too low or gets out of reach by the next frame: then the automatic swing doesn't wait for AUTO_FRAMES
static int soon_gone(const Table *g, int p, int hard) {
    Ball b = g->ball;
    step_ball(&b);
    return b.h < HIT_MIN_H || iabs(side(p) * b.x - g->p[p].x) > (hard ? FAST_REACH : REACH_X);
}
static void check_hit(Table *g) {
    int p = !g->hitter;
    const Player *me = &g->p[p];
    if (g->phase != RALLY) return;
    if (me->charging) { // held too long: just a soft block (a fast ball may be gone by the next frame). Judged by what they saw (m->lag)
        Seen s = seen_by(g, p, 1);
        int32_t dz = seen_dz(&s, p), v = toward(&s.ball, p);
        if (s.phase == RALLY && s.hitter != p && s.bounces == 1 && charged_reach(&s, p, me->charging) && (dz >= LATE_FRAMES * v || dz + v > REACH_BACK)) {
            push(g, p, 70, PX(18));
            say(g, p, MSG_BLOCK, 40);
        }
        return;
    }
    if (g->bounces != 1 || g->late) return; // standing still is fine: the automatic swing always works
    if (holding(g, p)) return; // on their own Miyoo they already hold A or B for a power shot (m->lag): it comes in a moment
    int32_t dx = iabs(side(p) * g->ball.x - me->x), dz = reach_dz(g, p), v = toward(&g->ball, p);
    int hard = g->shot == SHOT_POWER || g->shot == SHOT_SMASH || (g->shot == SHOT_SERVE && g->perfect);
    if (g->ball.h >= HIT_MIN_H && dz >= -(soon_gone(g, p, hard) ? EARLY_FRAMES : AUTO_FRAMES) * v && dz <= REACH_BACK && dx <= (hard ? FAST_REACH : REACH_X)) {
        int cpu = g->cpu[p] ? g->held[p] : 0; // 0168: a CPU may float an easy ball or drive back a hard one (CPU_FLOAT, CPU_DRIVE)
        if (hard ? !(cpu & CPU_DRIVE) : cpu & CPU_FLOAT) push(g, p, FLOAT_FRAMES, PX(18));
        else push(g, p, 58 - clamp(g->hits, 0, 38), PX(22)); // slow at first, faster as the rally goes on
    } else if (!g->whiffed && dz > REACH_BACK && dx <= REACH_X + PX(14)) {
        g->whiffed = 1;
        swing(g, p, ball_spot(g));
        noise(g, SFX_WHOOSH, 3);
    }
}

static void count_down(int32_t *v) { if (*v > 0) --*v; }

static void table_start(Table *g, Match *m, int a, int b) { // a on side 0, b on side 1
    g->seat[0] = a; g->seat[1] = b;
    g->seed = 1 + (uint32_t)rnd(m, 1 << 30);
    for (int p = 0; p < 2; p++) { g->held[p] = ~0; g->p[p].paddle_side = 1; }
    range(g, 0, 1);
    g->first = range(g, 0, 1);
    start_serve(g);
}
static void start(void *state, Match *m) {
    Pong *P = state;
    int n = 0, seat[2] = { 0, 1 };
    for (int p = 0; p < MAXP; p++) { P->table[p] = P->watch[p] = -1; P->cur[p] = p; P->in[p] = m->here[p]; }
    if (m->teams) { // the tables come after the pick screen. 1 against 1 in teams (a Team Party of 2): nothing to pick, the room's 3-2-1 is enough
        int a = -1, b = -1;
        for (int p = 0; p < MAXP; p++) if (m->here[p]) { if (m->team[p]) b = b < 0 ? p : MAXP; else a = a < 0 ? p : MAXP; }
        if (a < 0 || b < 0 || a == MAXP || b == MAXP) { P->stage = PICK; return; }
        P->stage = MATCHES; P->tables = 1; P->table[a] = P->table[b] = 0;
        table_start(&P->t[0], m, a, b);
        return;
    }
    for (int p = 0; p < MAXP && n < 2; p++) if (m->here[p]) seat[n++] = p;
    P->stage = MATCHES; P->tables = 1;
    P->table[seat[0]] = P->table[seat[1]] = 0;
    table_start(&P->t[0], m, seat[0], seat[1]);
}

static void play(Table *g, const int buttons[2]) {
    int pressed[2] = { buttons[0] & ~g->held[0], buttons[1] & ~g->held[1] };
    g->now = g->tick;
    g->seen[g->now % SEEN] = seen_now(g);
    g->tick++;
    count_down(&g->shake); count_down(&g->flash); count_down(&g->burst); count_down(&g->cheer);
    if (g->freeze > 0) { g->freeze--; return; } // held[] stays, so a press now still counts after
    g->held[0] = buttons[0]; g->held[1] = buttons[1];

    for (int p = 0; p < 2; p++) {
        Player *me = &g->p[p];
        count_down(&me->msg_timer); count_down(&me->hint_timer);
        count_down(&me->swing); count_down(&me->smash); count_down(&me->serve_swing);
    }
    for (int p = 0; p < 2; p++) { charge(g, p, buttons[p]); move(g, p, buttons[p]); }
    g->timer++;
    if (g->phase == SERVE) {
        hold_ball(g);
        serve_bar(g, buttons[g->server], pressed[g->server]);
    } else if (g->phase == RALLY) {
        if (g->hold > 0) {
            if (--g->hold == 0) {
                if (g->perfect) big_hit(g, 40);
                else { start_trail(g, 40); noise(g, SFX_SMASH, 3); }
            }
        } else if (g->late && --g->late == 0) receiver_failed(g); // their late buttons didn't hit it
        else { update_ball(g); check_hit(g); }
    } else if (g->phase == POINT) {
        update_ball(g);
        if (g->timer >= POINT_PAUSE) {
            if (match_over(g)) {
                g->phase = DONE;
                g->timer = 0;
                say(g, g->winner, MSG_YOU_WIN, DONE_CHEER);
                say(g, !g->winner, MSG_THEY_WIN, DONE_CHEER);
                g->cheer = 150;
                noise(g, SFX_RECORD, 1 << g->winner);
                noise(g, SFX_LOSE, 1 << !g->winner);
                noise(g, SFX_CHEER, 3);
            } else start_serve(g);
        }
    }
    count_down(&g->trail);
    memmove(g->history + 1, g->history, sizeof g->history - sizeof g->history[0]);
    g->history[0] = ball_spot(g);
}

static int finished(const Table *g) { return g->phase == DONE && g->timer >= DONE_CHEER; }
static int cpu_table(const Table *g, const Match *m, int p, int held, int vs_cpu);
static int by_cpu(const Pong *P, const Table *g, const Match *m, int s) { int q = g->seat[s]; return !m->here[q] || P->finish || m->cpus >> q & 1 || (s == g->server && g->idle >= IDLE_SERVE); } // a CPU plays side s now (0152: it tires only against a CPU)
static int person_at(const Table *g, const Match *m, int s) { int q = g->seat[s]; return m->here[q] && !(m->cpus >> q & 1); } // a person plays side s (not a CPU, not on a break)
static void table_step(Pong *P, int k, Match *m, int quiet) { // quiet: a step of CPUs finishing by themselves (0168): no sounds
    Table *g = &P->t[k];
    int buttons[2], server = g->seat[g->server];
    if (g->phase == SERVE && m->here[server] && !P->finish && !m->pressed[server]) g->idle += g->idle < IDLE_SERVE; else g->idle = 0; // any button: theirs again.
        // Only new presses count, on purpose: a held A serves by itself (the aim bar runs out), and a stuck button or a thumb resting on the D-pad must not make it wait for ever
    for (int s = 0; s < 2; s++) {
        int q = g->seat[s];
        if (m->here[q] && !P->finish && !(s == g->server && g->idle >= IDLE_SERVE)) { buttons[s] = m->held[q]; g->lag[s] = clampi(m->lag[q], 0, LAG_MAX); g->cpu[s] = m->cpus >> q & 1; continue; }
        buttons[s] = g->bot[s] = cpu_table(g, m, q, g->bot[s], by_cpu(P, g, m, !s)); // they left (teams), or the boss let CPUs finish (0148): a CPU finishes their match (0146), from this state only, like cpu()
        g->lag[s] = 0; g->cpu[s] = 1;
    }
    g->noises = 0;
    play(g, buttons);
    if (quiet) return;
    for (int i = 0; i < g->noises; i++) {
        if (g->noise_who[i] != 3) { if (m->here[g->seat[g->noise_who[i] - 1]]) sfx(m, g->noise_id[i], g->seat[g->noise_who[i] - 1]); }
        else if (!m->teams) sfx(m, g->noise_id[i], EVERYONE);
        else for (int q = 0; q < MAXP; q++) if (m->here[q] && (P->table[q] == k ? P->watch[q] < 0 : P->watch[q] == k)) sfx(m, g->noise_id[i], q); // in teams: who is at this table or watches it
    }
}

// ---- teams (0146): the pick screen
static int free_(const Pong *P, const Match *m, int p) { return p >= 0 && p < MAXP && m->here[p] && P->table[p] < 0; }
static int free_on(const Pong *P, const Match *m, int team) { int n = 0; for (int p = 0; p < MAXP; p++) n += free_(P, m, p) && m->team[p] == team; return n; }
static int next_free(const Pong *P, const Match *m, int team, int from, int dir) { // the next one without a partner on that team, from seat from (not it), round and round. -1: nobody
    for (int i = 1; i <= MAXP; i++) { int q = ((from + dir * i) % MAXP + MAXP) % MAXP; if (free_(P, m, q) && m->team[q] == team) return q; }
    return -1;
}
static int other(const Match *m, int p, int at) { return at >= 0 && at < MAXP && m->here[at] && m->team[at] != m->team[p]; } // someone on the other team, with a partner or not
static void pair(Pong *P, Match *m, int a, int b) {
    if (m->team[a]) { int t = a; a = b; b = t; } // red on side 0
    int k = P->tables++;
    P->table[a] = P->table[b] = k;
    P->t[k].seat[0] = a; P->t[k].seat[1] = b;
    sfx(m, SFX_CONFIRM, EVERYONE);
}
static void pair_rest(Pong *P, Match *m) { // at random, from the seed
    for (int p = 0; p < MAXP; p++) if (free_(P, m, p) && m->team[p] == 0 && free_on(P, m, 1)) {
        int skip = rnd(m, free_on(P, m, 1)), q = 0;
        while (!free_(P, m, q) || m->team[q] != 1 || skip--) q++;
        pair(P, m, p, q);
    }
}
static int all_bots(const Pong *P, const Match *m) { for (int p = 0; p < MAXP; p++) if (free_(P, m, p) && !P->bot[p]) return 0; return 1; }
static void pick_step(Pong *P, Match *m) {
    for (int p = 0; p < MAXP; p++) { // a CPU, or someone who pressed nothing for IDLE_PICK frames: a CPU picks for them (0150), until their next button
        P->still[p] = !m->here[p] || m->pressed[p] ? 0 : P->still[p] + (P->still[p] < IDLE_PICK);
        P->bot[p] = m->here[p] && (m->held[p] == CPU_MARK || P->still[p] >= IDLE_PICK);
    }
    for (int p = 0; p < MAXP; p++) { // in seat order: on the same frame the lower seat gets the one they both want, the other one hears a miss
        if (!free_(P, m, p)) continue;
        int them = !m->team[p], at = P->cur[p], b = m->tick >= PICK_WAIT && !P->bot[p] ? m->pressed[p] : 0;
        if (P->jump[p] < JUMP_WAIT) P->jump[p]++;
        if (!other(m, p, at)) { // never on someone yet, or they left: the cursor moves by itself, and A waits a moment (a press on its way was meant for them)
            int to = next_free(P, m, them, p, 1);
            P->cur[p] = to < 0 ? p : to;
            P->jump[p] = m->tick < PICK_WAIT ? JUMP_WAIT : 0;
            if (b & BTN_A) sfx(m, SFX_MISS, p);
            continue;
        }
        if (b & BTN_A) { // only whom the cursor is on: taken (by someone faster) or just moved by itself is a miss, and the cursor stays
            if (free_(P, m, at) && P->jump[p] >= JUMP_WAIT) pair(P, m, p, at); else sfx(m, SFX_MISS, p);
            continue;
        }
        if (b & (BTN_UP | BTN_DOWN)) { int to = next_free(P, m, them, at, b & BTN_UP ? -1 : 1); if (to >= 0 && to != at) { P->cur[p] = to; sfx(m, SFX_SELECT, p); } }
    }
    int boss = m->boss >= 0 && m->boss < MAXP ? m->boss : 0; // the host's powers (0145), not seat 0: the room starter may not even know the game
    if (boss != P->holder) { P->hold = 0; P->holder = boss; } // the powers moved: the new boss starts with a new press
    if (m->here[boss] && m->held[boss] & BTN_A && m->tick >= PICK_WAIT && (P->hold || m->pressed[boss] & BTN_A)) P->hold++; else P->hold = 0; // only a new press
    if (P->hold >= HOLD_PAIR) pair_rest(P, m);
    int red = free_on(P, m, 0), blue = free_on(P, m, 1);
    if (red == 1 && blue == 1) pair_rest(P, m); // no choice left
    else if (red && blue && all_bots(P, m)) pair_rest(P, m); // only CPUs left: they pair up by themselves
    if (free_on(P, m, 0) && free_on(P, m, 1)) return;
    for (int p = 0; p < MAXP; p++) if (free_(P, m, p)) { // left over, because people left: a CPU plays for one who left on the other team, in seat order. The teams start
        int q = 0;                                        // even, so there always is one (if not, they sit out and watch)
        while (q < MAXP && (!P->in[q] || m->here[q] || P->table[q] >= 0 || m->team[q] == m->team[p])) q++;
        if (q == MAXP) continue;
        pair(P, m, p, q);
    }
    P->stage = INTRO; P->timer = 0; // everyone who can play has a partner
    for (int k = 0; k < P->tables; k++) table_start(&P->t[k], m, P->t[k].seat[0], P->t[k].seat[1]);
    for (int p = 0; p < MAXP; p++) P->watch[p] = P->table[p] < 0 ? 0 : -1;
}

static void tally(Pong *P, Match *m) { // the teams' wins and points, and everyone's m->score
    P->wins[0] = P->wins[1] = P->points[0] = P->points[1] = 0;
    for (int k = 0; k < P->tables; k++) {
        const Table *g = &P->t[k];
        for (int s = 0; s < 2; s++) P->points[m->team[g->seat[s]] & 1] += g->score[s];
        if (g->phase == DONE && g->winner >= 0) P->wins[m->team[g->seat[g->winner]] & 1]++;
    }
    for (int p = 0; p < MAXP; p++) { int t = m->team[p] & 1; m->score[p] = P->wins[t] * WIN_SCORE + clampi(P->points[t], 0, WIN_SCORE - 1); }
}
// 0148: the match still on that is the closest (the fewest points apart, then the most points played), -1: none. Who has finished watches it first
static int closest(const Pong *P) {
    int best = -1, key = 0;
    for (int k = 0; k < P->tables; k++) {
        const Table *g = &P->t[k];
        if (finished(g)) continue;
        int apart = g->score[0] > g->score[1] ? g->score[0] - g->score[1] : g->score[1] - g->score[0], v = apart * 256 - (g->score[0] + g->score[1]);
        if (best < 0 || v < key) { best = k; key = v; }
    }
    return best;
}
static int matches_on(const Pong *P) { int n = 0; for (int k = 0; k < P->tables; k++) n += !finished(&P->t[k]); return n; }
// 0168 (Charly: "you should be able to skip CPU vs CPU matches so you don't have to wait"): a person still plays one of the matches that are on.
// When none does (everyone left at those tables is a CPU: the room's, one on a break, or one playing for someone who left), the matches finish by
// themselves at once: Pong.finish as when the boss holds A (0148), and SKIP_STEPS steps a frame, so even a whole match is over in about 2 seconds.
// The same game, the same rules and points, from the score as it is; only faster, and without sounds. The boss's hold A is as before: it lets CPUs finish
// matches people still play, at the normal speed
#define SKIP_STEPS 60 // about 1 us a step on a Mac, so perhaps 20 on a Miyoo: 60 steps at 5 tables is about 6 ms a frame (1 to 2 at the usual 1 or 2 tables)
static int people_playing(const Pong *P, const Match *m) {
    for (int k = 0; k < P->tables; k++) if (!finished(&P->t[k]) && (person_at(&P->t[k], m, 0) || person_at(&P->t[k], m, 1))) return 1;
    return 0;
}
// 0148: the boss may let CPUs finish the other matches once their own is over (or they have none), while another one is still on
static int can_finish(const Pong *P, const Match *m, int p) {
    return P->stage == MATCHES && !P->finish && p >= 0 && p < MAXP && p == m->boss && m->here[p] && (P->table[p] < 0 || finished(&P->t[P->table[p]])) && matches_on(P);
}
static void step(void *state, Match *m) {
    Pong *P = state;
    if (!m->teams) { // 1 against 1: exactly as before 0146
        Table *g = &P->t[0];
        table_step(P, 0, m, 0);
        for (int p = 0; p < 2; p++) m->score[g->seat[p]] = g->score[p];
        if (finished(g)) m->over = 1;
        return;
    }
    P->timer++;
    if (P->stage == PICK) pick_step(P, m);
    else if (P->stage == INTRO) { if (P->timer >= INTRO_FRAMES) { P->stage = MATCHES; P->timer = 0; P->hold = 0; sfx(m, SFX_GO, EVERYONE); } }
    else {
        int done = 1;
        if (!P->skip && matches_on(P) && !people_playing(P, m)) { // 0168: only CPUs play the matches still on: they finish by themselves, nobody waits for them
            P->skip = P->finish = 1; P->hold = 0;
            for (int p = 0; p < MAXP; p++) if (P->table[p] >= 0 && P->watch[p] < 0) P->watch[p] = P->table[p];
        }
        for (int k = 0; k < P->tables; k++) {
            Table *g = &P->t[k];
            table_step(P, k, m, 0); // also when it's over: they still cheer. Someone who left: a CPU finishes it
            for (int i = 0; P->skip && i < SKIP_STEPS && !finished(g); i++) table_step(P, k, m, 1); // 0168: fast, the rules as they are, from the score as it is
            done &= finished(g);
        }
        int near = closest(P);
        for (int p = 0; p < MAXP; p++) if (m->here[p]) { // after their match: the closest match still on, and Left/Right switches the table they watch
            int k = P->table[p];
            if (k >= 0 && P->watch[p] < 0) {
                if (!finished(&P->t[k])) continue;
                P->watch[p] = near >= 0 ? near : k; // their own table when none is still on
                continue;
            }
            int w = P->watch[p];
            if (w >= 0 && w < P->tables && near >= 0 && P->t[w].phase == DONE && P->t[w].timer == DONE_CHEER) { P->watch[p] = near; continue; } // the match they watched just ended: the closest one left
            int step = m->pressed[p] & BTN_LEFT ? P->tables - 1 : m->pressed[p] & BTN_RIGHT ? 1 : 0;
            if (step && P->tables > 1) { P->watch[p] = (P->watch[p] + step) % P->tables; sfx(m, SFX_SELECT, p); }
        }
        int boss = m->boss >= 0 && m->boss < MAXP ? m->boss : 0; // 0148: the boss holds A (a new press, like on the pick screen): CPUs finish the other matches
        if (boss != P->holder) { P->hold = 0; P->holder = boss; }
        if (can_finish(P, m, boss) && m->held[boss] & BTN_A && (P->hold || m->pressed[boss] & BTN_A)) P->hold++; else P->hold = 0;
        if (P->hold >= HOLD_PAIR) {
            P->finish = 1; P->hold = 0;
            for (int p = 0; p < MAXP; p++) if (P->table[p] >= 0 && P->watch[p] < 0) P->watch[p] = P->table[p]; // still at their table: they watch it now, and Left/Right shows the others
            sfx(m, SFX_CONFIRM, EVERYONE);
        }
        if (done) m->over = 1;
    }
    tally(P, m);
    if (!P->tables && P->stage != PICK) m->over = 1;
}

// ---- drawing. Positions are from the middle of a 240x160 screen, like in Christmas Park.
// What the screen shows of the ball and the two players (0152, the connection study). Only the drawing: the game (Table) is never touched, the memory is
// here, by who looks (me + 1) and table, outside the Room. Two things:
// SMOOTHING: when a late button changes the game (a rollback), the ball or the other player would jump. The jump goes into an offset that shrinks to nothing
//   in 3 frames instead. The ball: the frame before stepped once (step_ball) is where it should be now; any difference is a correction. A player: walking is
//   at most 1.9 px a frame, more is a correction. A point, a serve or a frame skipped shows it as it is.
// PIN: someone holding A or B for a power shot whose letting go hasn't arrived yet (their button delay, or the guess of the other Miyoo) would see the ball fly
//   past their paddle and then come back from behind it. While they hold, the drawn ball stops at their paddle for up to PIN frames past it (more than the
//   longest delay, LAG_MAX), then catches up over 3 frames: a real miss still shows, a moment later. For the one who holds only when their buttons have a delay
//   (Table.lag): without one their own Miyoo knows at once when they let go. The others always: they only see it when the buttons arrive
#define PIN (LAG_MAX + 3)
typedef struct { int32_t tick, hits, phase, score, pending, hold, freeze, valid; Ball last; Spot drawn; int32_t off[3], x[2], z[2], ox[2], oz[2]; Spot out; int32_t out_x[2], out_z[2], jump[2]; } Shown; // jump: pongstudy.sh's measure
static Shown shown_mem[MAXP + 1][TABLES];
static int32_t settle(int32_t v) { v = v * 2 / 3; return iabs(v) < PONE / 8 ? 0 : v; }
static int32_t settle_walk(int32_t v) { v -= clamp(v / 3, -PX(4), PX(4)); return iabs(v) < PONE / 8 ? 0 : v; } // a player: at most 4 px a frame more than walking
static int holding(const Table *g, int p);
static const Shown *shown(const Table *g, int me, int k) {
    Shown *S = &shown_mem[clampi(me + 1, 0, MAXP)][clampi(k, 0, TABLES - 1)];
    if (S->valid && g->tick == S->tick) return S; // drawn again in the same frame
    int on = S->valid && g->tick == S->tick + 1 && g->score[0] + g->score[1] == S->score && g->phase == S->phase, rally = on && g->phase == RALLY;
    int32_t at[3] = { g->ball.x, g->ball.z, g->ball.h }, e3[3] = { 0, 0, 0 }, calm = rally && g->hits == S->hits && g->serve_pending == S->pending && !S->hold && !S->freeze;
    if (rally) { // the ball goes on from where it was drawn, as it flies (a hit only changes where it flies next); a difference is a correction, shown over a few frames
        Ball e = S->last;
        if (!S->freeze && !S->hold && !(g->hold == SMASH_CONTACT - 1 && g->hits != S->hits)) step_ball(&e); // it waited for the paddle, or everything stopped
        e3[0] = e.x; e3[1] = e.z; e3[2] = e.h;
        S->off[0] = settle(S->drawn.x - S->last.x) + e.x - at[0]; S->off[1] = settle(S->drawn.z - S->last.z) + e.z - at[1]; S->off[2] = settle(S->drawn.h - S->last.h) + e.h - at[2];
    } else if (on || (S->valid && g->tick == S->tick + 1 && g->score[0] + g->score[1] == S->score && S->phase == SERVE && g->phase == RALLY)) { // in the server's hand, and the serve:
        int32_t was[3] = { S->last.x, S->last.z, S->last.h }, drawn[3] = { S->drawn.x, S->drawn.z, S->drawn.h };          // it never moves more than 4 px a frame
        for (int i = 0; i < 3; i++) S->off[i] = settle(drawn[i] - was[i]) + was[i] - at[i] + clamp(at[i] - was[i], -PX(4), PX(4));
    } else S->off[0] = S->off[1] = S->off[2] = 0;
    for (int i = 0; i < 3; i++) if (iabs(S->off[i]) > PX(40)) S->off[0] = S->off[1] = S->off[2] = 0; // far off (a different shot altogether): as it is
    Spot d = { at[0] + S->off[0], at[1] + S->off[1], at[2] + S->off[2] };
    int r = !g->hitter;
    if (g->phase == RALLY && g->bounces == 1 && !g->hold && holding(g, r) && (me != g->seat[r] || g->lag[r] > 0)) { // the pin. 0152 (fixer): for the one who holds only with a button delay:
                                                                                                         // on their own Miyoo their letting go is known at once, and a real miss shows as it happens
        int32_t past = reach_dz(g, r), v = toward(&g->ball, r), drawn = side(r) * d.z - g->p[r].z;
        int n = past > 0 ? past / v : 0;
        if (past > 0 && drawn > 0 && n < PIN + 3) { if (n >= PIN) drawn = drawn * (n - PIN + 1) / 4; else drawn = 0; d.z = side(r) * (g->p[r].z + drawn); }
    }
    S->out = d;
    S->jump[0] = S->jump[1] = -1;
    if (calm) { // how far the game's ball and the drawn one moved apart from flying on (the largest of x, z, h)
        int32_t was[3] = { S->last.x, S->last.z, S->last.h }, drawn[3] = { S->drawn.x, S->drawn.z, S->drawn.h }, now[3] = { d.x, d.z, d.h };
        S->jump[0] = S->jump[1] = 0;
        for (int i = 0; i < 3; i++) { S->jump[0] = imax(S->jump[0], iabs(at[i] - e3[i])); S->jump[1] = imax(S->jump[1], iabs(now[i] - drawn[i] - (e3[i] - was[i]))); }
    }
    for (int p = 0; p < 2; p++) { // the players: never faster than walking
        if (on) {
            int32_t dx = g->p[p].x - S->x[p], dz = g->p[p].z - S->z[p];
            S->ox[p] -= dx - clamp(dx, -PX(2), PX(2)); S->oz[p] -= dz - clamp(dz, -PX(1), PX(1));
            if (iabs(S->ox[p]) > PX(60) || iabs(S->oz[p]) > PX(20)) S->ox[p] = S->oz[p] = 0;
        } else S->ox[p] = S->oz[p] = 0;
        S->out_x[p] = g->p[p].x + S->ox[p]; S->out_z[p] = g->p[p].z + S->oz[p];
        S->x[p] = g->p[p].x; S->z[p] = g->p[p].z;
        S->ox[p] = settle_walk(S->ox[p]); S->oz[p] = settle_walk(S->oz[p]);
    }
    S->drawn = d; S->last = g->ball; S->tick = g->tick; S->hits = g->hits; S->phase = g->phase; S->score = g->score[0] + g->score[1];
    S->pending = g->serve_pending; S->hold = g->hold; S->freeze = g->freeze; S->valid = 1;
    return S;
}
typedef struct { const Table *g; const Match *m; int me, view, ox, oy; const Shown *s; } View; // view: the side at the bottom; ox, oy: the shake, of everything but the messages. s: what is shown
static void put(const View *v, const Sheet *s, int frame, int x, int y, int flip) { sprite(s, frame, x + 120 + v->ox, y + 80 + v->oy, flip); }
static void say_at(int x, int y, const char *t, int ink) { text(x + 120, y + 80, t, ink); }
static int px(int32_t v) { return (v + (v < 0 ? -PONE / 2 : PONE / 2)) / PONE; }
static int flip_view(const View *v) { return v->view ? -1 : 1; }
static int spot_x(const View *v, Spot s) { return px(flip_view(v) * s.x); }
static int spot_y(const View *v, Spot s) { return px(flip_view(v) * s.z - s.h) + 5; }
static int center_y(const View *v, int p) { return px(p == v->view ? v->s->out_z[p] : -v->s->out_z[p]) + 1; }
static int who(const View *v, int p) { return v->m->who[v->g->seat[p]]; }

typedef struct { int t, x, y, frame, side; } Key;

static void draw_actor(const View *v, int p) {
    const Player *me = &v->g->p[p];
    int near = p == v->view, m = near ? 1 : -1; // the far player is seen from the front: their right is screen left
    int x = m * px(v->s->out_x[p]), cy = center_y(v, p), side = m * me->paddle_side, charge = m * me->charging, dir = m * me->serve_dir;
    int stance = v->g->phase == SERVE && v->g->server == p && v->g->aiming, cheering = v->g->phase == DONE && v->g->winner == p;
    int st = SMASH - me->smash, lift = !me->smash ? 0 : st < 4 ? st : st < 8 ? 8 - st : 0;
    int frame = near ? 3 : 0, flip = 0;
    if (cheering) frame = 11;
    else if (me->smash && st < 4) { frame = 6; flip = side < 0; }
    else if (stance || me->serve_swing) { frame = 6; flip = dir < 0; lift = stance ? -2 : 0; }
    else if (charge) { frame = 6; flip = charge < 0; }
    else if (me->moving) { int step = me->walk / 6 % 4; frame += step == 1 ? 1 : step == 3 ? 2 : 0; }
    if (cheering) lift = v->g->timer / 8 % 2 * 3;
    put(v, &art_people[who(v, p)], frame, x, cy - lift, flip);

    int f = 0, s = side, hx = x + side * 9, hy = cy + 3; // the paddle
    int ax = spot_x(v, me->aim) - side * 3, ay = spot_y(v, me->aim);
    if (cheering) hy = cy - 10 - lift;
    else if (me->smash) { // from low and back, through the ball, to high on the other side
        int top = cy - lift, k = 0;
        Key mine[] = { { 0, x + side * 11, top + 8, 3, side }, { SMASH_CONTACT, ax, ay, 1, side }, { 4, x + side * 5, top - 7, 4, side },
                       { 6, x - side, top - 13, 0, side }, { 8, x - side * 7, top - 15, 0, -side }, { SMASH, x - side * 7, top - 15, 0, -side } };
        Key far[] = { { 0, x + side * 11, top + 8, 3, side }, { SMASH_CONTACT, ax, ay, 1, side }, { 4, x + side * 3, top + 9, 1, side },
                      { 6, x - side * 5, top + 11, 1, -side }, { 8, x - side * 10, top + 8, 4, -side }, { SMASH, x - side * 10, top + 8, 4, -side } };
        const Key *keys = near ? mine : far;
        while (k < 4 && st >= keys[k + 1].t) k++;
        const Key *a = keys + k, *b = a + 1;
        int n = st - a->t, d = b->t - a->t;
        hx = a->x + (b->x - a->x) * n / d;
        hy = a->y + (b->y - a->y) * n / d;
        if (n * 2 >= d) a = b;
        f = a->frame; s = a->side;
    } else if (me->swing) {
        int t = SWING - me->swing + 1;
        if (t <= 3) { f = 1; hx += (ax - hx) * t / 3; hy += (ay - hy) * t / 3; }
        else if (t <= 8) { f = 2; hx = (hx + ax) / 2; hy = (hy + ay) / 2 + 2; }
    } else if (me->serve_swing) {
        int t = SERVE_SWING - me->serve_swing + 1;
        s = dir;
        if (t <= 3) { f = 2; s = -dir; hx = x - 9 * dir; hy = cy + 6; }
        else if (t <= 8) { f = 1; hx = x - 9 * dir + 21 * dir * (t - 3) / 5; hy = cy + 6 - 2 * (t - 3); }
        else { hx = x + 13 * dir; hy = cy - 9; }
    } else if (stance) { f = 2; s = -dir; hx = x - 9 * dir; hy = cy + 6; }
    else if (charge) { // winds up back and down as the meter fills, and trembles when it's full
        int c = me->charge, half = CHARGE_FULL / 2;
        f = c < half ? 1 : 3;
        s = charge;
        hx = x + charge * (9 + (c < half ? c * 4 / CHARGE_FULL : 2)) + (c == CHARGE_FULL && v->g->tick & 2 ? 1 : 0);
        hy = cy + 3 + (c < half ? c * 4 / CHARGE_FULL : 2 + (c - half) * 6 / CHARGE_FULL);
    }
    put(v, &art_pp_paddle, f, hx, hy, s < 0);
}

// The table's net and posts stand in front of something small at x, y on the far side: drawn over it again
static void cover(const View *v, int x, int y) {
    for (int b = y + 76; b < y + 84; b++)
        for (int a = x + 116; a < x + 124; a++) {
            if (a < 0 || b < 0 || a >= GW || b >= GH) continue;
            int table = art_pp_table.px[b * art_pp_table.w + a], post = a < 76 || a > 163;
            if (table != CLEAR && (post ? b > 75 && b < 89 : b == 78 || (b > 76 && b < 86 && table != 0x339a && table != 0xffdf))) rect(a + v->ox, b + v->oy, 1, 1, table); // not the holes
        }
}

// Ma Long's TV hall (Christmas Park's make_pingpong_arena.py): camera flashes in the far stands, the LIVE light blinks
static void draw_scenery(const View *v) {
    int t = v->g->tick;
    for (int i = 0; i < 4; i++) { // like Christmas Park's animate_arena()
        int period = 41 + i * 13, phase = (t + i * 29) % period, k = (t + i * 29) / period * 7 + i * 31;
        if (phase < 9) put(v, &art_pp_sparkle, phase / 3, 52 + k * 37 % 136 - 120, 20 + k * 23 % 14 - 80, 0);
    }
    put(v, &art_pp_tally, t % 60 >= 40, 9 - 120, 7 - 80, 0);
}
// The score panel is on the TV picture, in front of everyone: the cards are where the hall's were, with whose score is whose under it
static void draw_score(const View *v) {
    static const int8_t cards[4] = { 4, 14, 27, 37 };
    int a = v->g->score[v->view] % 100, b = v->g->score[!v->view] % 100, digits[4] = { a / 10, a % 10, 10 + b / 10, 10 + b % 10 };
    put(v, &art_pp_panel, 0, art_pp_panel.w / 2 - 120, 99 + art_pp_panel.h / 2 - 80, 0); // its top left at 0, 99
    for (int i = 0; i < 4; i++) put(v, &art_pp_digits, digits[i], cards[i] - 115, 34, 0);
    for (int i = 0; i < 2; i++) put(v, &art_mini[who(v, i ? !v->view : v->view)], MINI_DOWN, i ? -83 : -106, 60, 0);
}

// A ball, or its shadow on the floor or the table. Over the far edge of the floor it falls down along the wall
#define WALL PX(-55)
static void draw_shadow(const View *v, Spot s, int frame, int on_table) {
    int32_t z = flip_view(v) * s.z;
    int x = spot_x(v, s), y = px(z < WALL ? WALL : z) + (on_table ? 5 : 15);
    put(v, &art_pp_shadow, frame, x, y, 0);
    if (z < 0) cover(v, x, y);
}
static void draw_ball(const View *v, Spot s, int frame, int stay) { // stay: a high ball that can still be hit stays in the picture
    int32_t z = flip_view(v) * s.z, wall = WALL - (s.h < 0 ? (s.h - FLOOR) / 2 : PX(5));
    int x = spot_x(v, s), y = px((z < wall ? wall : z) - s.h) + 5;
    if (stay && z > -Z_MAX - REACH_BACK && y < -76) y = -76;
    put(v, &art_pp_ball, frame, x, y, 0);
    if (z < 0) cover(v, x, y);
}
enum { BEHIND, MIDDLE, FRONT }; // behind the far player or the table's end, or in front of the near player
static int layer(const View *v, Spot s) {
    int32_t z = flip_view(v) * s.z;
    return z < -v->g->p[!v->view].z || (z < -TABLE_L && s.h < 0) ? BEHIND : z > v->g->p[v->view].z ? FRONT : MIDDLE;
}
static void draw_balls(const View *v, int which) { // the trail, then the ball
    const Table *g = v->g;
    Spot at = v->s->out;
    if (g->phase == DONE || (g->phase == POINT && g->timer > POINT_PAUSE - 10)) return;
    if (g->trail) for (int i = 2; i < TRAIL; i += 3) if (layer(v, g->history[i]) == which) draw_ball(v, g->history[i], 0, 0);
    if (layer(v, at) == which) draw_ball(v, at, at.h > PX(24) ? 2 : at.h < PX(-4) ? 0 : 1, 1);
}

// The people behind the ball, or the ones in front of it. On the side stands, like Christmas Park's ARENA_SPOTS (feet on a step), and the last
// one films behind the TV camera in the corner
static void draw_crowd(const View *v, int front) {
    static const int8_t spots[8][3] = { { -106, -35, 1 }, { -88, -28, 1 }, { -106, -7, 1 }, { -88, 0, 1 }, { 106, -35, -1 }, { 88, -28, -1 }, { 106, -7, -1 }, { 111, 48, -1 } };
    for (int c = 0, n = 0; c < 10 && n < 8; c++) {
        if (c == who(v, 0) || c == who(v, 1)) continue;
        if ((px(flip_view(v) * v->s->out.z) + 15 < spots[n][1] + 13) != front) { n++; continue; }
        int hop = v->g->cheer && (v->g->cheer / 6 + n) % 2 == 0 ? 3 : 0;
        put(v, &art_crowd[c], n == 7 ? 0 : v->g->cheer ? 2 : 1, spots[n][0], spots[n][1] - (n == 7 ? 0 : hop), spots[n][2] < 0);
        n++;
    }
    if (front) put(v, &art_pp_tvcam, 0, 95, 54, 0); // in front of the one filming
}

static void message(const View *v, char line[40]) {
    static const char *const texts[] = { "", "Your serve!", "Deuce! Your serve", " serves", "Too slow! Try again", "Perfect serve!", "Perfect spin!", "Strong serve!",
        "Weak serve...", "PERFECT SMASH!", "PERFECT SHOT!", "Smash!", "Power shot!", "Too late! Weak return", "Smash winner!", "Ace!", "Nice shot!", "Missed it!",
        "Net!", "Out!", "Bad serve!", "You win!", " wins!" };
    int msg = v->g->p[v->view].msg, name = who(v, !v->view);
    if (v->me < 0 && (msg == MSG_YOUR_SERVE || msg == MSG_DEUCE || msg == MSG_YOU_WIN)) { // a watcher isn't "you"
        msg = msg == MSG_YOU_WIN ? MSG_THEY_WIN : MSG_THEY_SERVE;
        name = who(v, v->view);
    }
    snprintf(line, 40, "%s%s", texts[msg][0] == ' ' ? names[name] : "", texts[msg]);
}

static void draw_table(const Table *g, const Match *m, int me_seat, int view, int looks, int k) { // me_seat: -1 for a watcher. view: the side at the bottom. looks, k: who looks, at which table (shown())
    View look = { g, m, me_seat, view, 0, 0, shown(g, looks, k) }, *v = &look;
    static const char *const hints[] = { "", "Early", "Late", "More power", "Too early" };
    const Player *me = &g->p[v->view];
    char line[40];
    int cy = center_y(v, v->view), x = px(v->s->out_x[v->view]);
    Spot at = v->s->out;
    Ball seen_ball = { at.x, at.z, at.h, 0, 0, 0, 0, 0 };
    int32_t z = flip_view(v) * at.z;
    int hidden = g->phase == DONE || (g->phase == POINT && g->timer > POINT_PAUSE - 10), on_table = over_table(&seen_ball) && at.h >= 0;
    int shadow = at.h - (on_table ? 0 : FLOOR) > PX(20), far_shadow = !on_table && z < -TABLE_L + PX(2);
    if (g->shake) {
        int k = g->shake > 7 ? 2 : 1;
        v->ox = g->shake % 4 < 2 ? k : -k;
        v->oy = g->shake % 3 == 0 ? k : -k;
    }
    if (g->shake) sprite(&art_pp_arena, 0, 128, 90, 0); // under the shaken one, for the edges
    sprite(&art_pp_arena, 0, 128 + v->ox, 90 + v->oy, 0);
    draw_scenery(v);
    snprintf(line, sizeof line, "%s vs %s", names[who(v, v->view)], names[who(v, !v->view)]);
    say_at(v->ox, v->oy - 71, line, WHITE); // on the TV's names bar
    if (!hidden && far_shadow) draw_shadow(v, at, shadow, on_table);
    draw_balls(v, BEHIND);
    draw_actor(v, !v->view);
    sprite(&art_pp_table, 0, 128 + v->ox, 90 + v->oy, 0);
    if (!hidden && !far_shadow) draw_shadow(v, at, shadow, on_table);
    if (g->tick && me->msg_timer) { // under the ball, so it never hides it
        message(v, line);
        say_at(0, -14, line, me->msg_red ? WHITE : me->msg == MSG_YOU_WIN || (me->msg >= MSG_PERFECT_SERVE && me->msg <= MSG_PERFECT_SPIN) ||
        (me->msg >= MSG_PERFECT_SMASH && me->msg <= MSG_POWER) || g->phase == POINT ? YELLOW : WHITE);
    }
    if (me->hint_timer) say_at(clampi(x, -38, 38), cy - 26, hints[me->hint], WHITE); // not over the score or the crowd
    draw_crowd(v, 0);
    draw_balls(v, MIDDLE);
    draw_crowd(v, 1);
    draw_actor(v, v->view);
    draw_balls(v, FRONT);
    draw_score(v); // over someone standing next to it (0134)
    if (me->charging) put(v, &art_pp_vmeter, me->charge * 8 / CHARGE_FULL, x + me->charging * 21, cy - 2, 0);
    if (g->phase == SERVE && g->server == v->view && g->aiming) {
        int left = x - 20 * me->serve_dir, bottom = cy + 14;
        put(v, &art_pp_vbar, 1, left, bottom - 16, 0);
        put(v, &art_pp_vbar, 0, left, bottom - 48, 0);
        put(v, &art_pp_vzone, 1, left, bottom - 2 - g->target, 0);
        put(v, &art_pp_vmark, 0, left, bottom - 2 - clampi(px(g->mark), 0, SERVE_TRACK), 0); // (with m->lag it goes a bit past the top)
    }
    if (g->burst) put(v, &art_pp_burst, g->burst <= 7, spot_x(v, g->burst_at), spot_y(v, g->burst_at), 0);
    if (!g->tick) say_at(x, cy - 24, me_seat < 0 ? names[who(v, v->view)] : "You", YELLOW); // during the countdown
    if (g->phase == SERVE && g->server == v->view && me_seat >= 0) text_at(4, 168, g->aiming ? "Let go in the red box! Left/Right: aim" : "Hold A: fast serve  B: spin serve", WHITE);
    else if (g->phase == SERVE && me_seat >= 0 && (m->menus >> g->seat[g->server] & 1 || g->idle >= IDLE_SERVE)) { // 0150: why the serve doesn't come. After 20 s a CPU serves for them
        snprintf(line, sizeof line, g->idle >= IDLE_SERVE ? "A CPU serves for %s" : "%s has the menu open", names[m->who[g->seat[g->server]]]); text_at(4, 168, line, WHITE);
    }
    if (g->flash) shade(0, 0, GW, GH, 0xFFFF, g->flash * 8 / 5); // PERFECT: white, fading
}

// ---- teams (0146): the pick screen, the top bar with both teams' wins, and watching the other tables
static const uint16_t team_ink[2] = { RGB(224, 56, 56), RGB(56, 112, 232) }, team_pale[2] = { RGB(255, 216, 216), RGB(208, 224, 255) };
static void draw_wins(const Pong *P, int right, int cy, int mine) { // Red 2 - 1 Blue, two boxes ending at right; your team's (mine) has a yellow edge
    char t[8];
    for (int b = 1; b >= 0; b--) {
        snprintf(t, sizeof t, "%d", (int)P->wins[b]);
        int w = text_width(t) + 8;
        right -= w;
        rect(right - 1, cy - 8, w + 2, 16, b == mine ? RGB(255, 224, 64) : RGB(16, 24, 72)); rect(right, cy - 7, w, 14, team_ink[b]); text(right + w / 2, cy, t, WHITE);
        if (b) { right -= 9; rect(right - 1, cy - 8, 11, 16, RGB(16, 24, 72)); text(right + 4, cy, "-", WHITE); right -= 1; }
    }
}
static void draw_pick(const Pong *P, const Match *m, int me) {
    char t[48];
    int row[2] = { 0, 0 }, mine = me >= 0 && free_(P, m, me) ? 1 : 0, left = 0;
    ui_page("Pick who you play", m->tick);
    for (int b = 0; b < 2; b++) {
        int n = 0;
        for (int p = 0; p < MAXP; p++) n += m->here[p] && m->team[p] == b;
        rect(4 + b * 118, 20, 114, 126, team_ink[b]); rect(6 + b * 118, 36, 110, 108, team_pale[b]);
        text(61 + b * 118, 28, b ? "Blue" : "Red", WHITE);
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == b) {
            int k = row[b]++, pitch = n > 5 ? 104 / n : 21, h = pitch < 20 ? pitch : 20, x = 8 + b * 118, y = (n > 5 ? 39 + pitch / 2 : 47) + k * pitch, at = P->table[p];
            left += at < 0;
            if (p == me) rect(x - 1, y - h / 2, 107, h, RGB(255, 236, 128));
            else if (at >= 0) rect(x - 1, y - h / 2, 107, h, b ? RGB(176, 184, 208) : RGB(208, 176, 184)); // has a partner: grey
            if (mine && P->cur[me] == p) { frame(x - 1, y - h / 2, 107, h, RGB(232, 40, 48)); frame(x, y - h / 2 + 1, 105, h - 2, RGB(232, 40, 48)); } // your cursor
            sprite(&art_mini[m->who[p]], at >= 0 && (m->tick / 16 + p) % 2 ? MINI_CHEER : MINI_DOWN, x + 8, y, 0);
            text_at(x + 20, y + 1, names[m->who[p]], p == me ? RED : DARK);
            if (at >= 0) { // the table they play at: the same number on both sides
                snprintf(t, sizeof t, "%d", at + 1);
                rect(x + 88, y - 7, 14, 14, RGB(16, 24, 72)); rect(x + 89, y - 6, 12, 12, RGB(40, 104, 216)); text(x + 95, y, t, WHITE);
            } else if (P->bot[p]) { rect(x + 74, y - 7, 28, 13, RGB(112, 120, 136)); text(x + 88, y, "CPU", WHITE); }
        }
    }
    if (me >= 0 && P->table[me] >= 0) { const Table *g = &P->t[P->table[me]]; snprintf(t, sizeof t, "You play %s at table %d!", names[m->who[g->seat[g->seat[0] == me]]], P->table[me] + 1); }
    else if (mine && other(m, me, P->cur[me]) && !free_(P, m, P->cur[me])) snprintf(t, sizeof t, "%s is taken: pick again!", names[m->who[P->cur[me]]]); // they lost the race
    else snprintf(t, sizeof t, mine ? "Who do you want to play?" : "Everyone picks who they play");
    text(120, 157, t, YELLOW);
    if (P->hold) { rect(70, 147, 100, 3, RGB(16, 24, 72)); rect(70, 147, P->hold * 100 / HOLD_PAIR, 3, RGB(48, 200, 88)); } // the boss holds A: the rest at random
    if (mine) ui_hint(me == m->boss && left > 2 ? "A: Play them  Hold A: Pair all  +: Choose" : "A: Play them  +: Choose");
    else if (me >= 0 && me == m->boss && left > 1) ui_hint("Hold A: Pair the rest at random");
    else {
        int open = -1; // 0150: someone who still has to pick has their START menu open (after 20 s a CPU picks for them)
        for (int p = 0; p < MAXP && open < 0; p++) if (free_(P, m, p) && m->menus >> p & 1) open = p;
        if (open >= 0) { snprintf(t, sizeof t, "%s has the menu open", names[m->who[open]]); ui_hint(t); } else ui_hint("Waiting for the others to pick");
    }
}
static void draw(const void *state, const Match *m, int me) {
    const Pong *P = state;
    if (!m->teams) { draw_table(&P->t[0], m, me, me == P->t[0].seat[1], me, 0); return; } // 1 against 1: as before 0146
    if (P->stage == PICK) { draw_pick(P, m, me); return; }
    int own = me >= 0 ? P->table[me] : -1, k = own >= 0 && P->watch[me] < 0 ? own : me >= 0 && P->watch[me] >= 0 ? P->watch[me] : 0;
    const Table *g = &P->t[k < P->tables ? k : 0];
    char t[48];
    if (!P->tables) { fill(RGB(16, 24, 72)); return; }
    if (k == own) draw_table(g, m, me, me == g->seat[1], me, k);
    else draw_table(g, m, -1, me >= 0 && m->team[g->seat[1]] == m->team[me], me, k); // someone else's table: your team at the bottom
    draw_wins(P, 236, 8, me >= 0 ? m->team[me] : -1);
    if (P->stage == INTRO) {
        snprintf(t, sizeof t, own >= 0 ? "Table %d: get ready!" : "Table %d", k + 1);
        rect(120 - text_width(t) / 2 - 6, 59, text_width(t) + 12, 15, RGB(16, 24, 72)); text(120, 66, t, YELLOW);
        return;
    }
    int on = matches_on(P);
    if (on && (k != own || own < 0 || finished(&P->t[own]) || P->finish)) { // 0148: watching while matches are still on: how many, over the hint (the news line is at the top)
        if (P->skip) snprintf(t, sizeof t, on == 1 ? "CPUs finish the last match" : "CPUs finish the last %d matches", on); // 0168: only CPUs left, fast
        else snprintf(t, sizeof t, "Waiting for %d match%s", on, on == 1 ? "" : "es");
        rect(120 - text_width(t) / 2 - 6, 146, text_width(t) + 12, 15, RGB(16, 24, 72)); text(120, 153, t, YELLOW);
    }
    if (can_finish(P, m, me)) { // the boss: "CPUs finish the other matches", a green bar while A is held
        ui_hint(P->tables > 1 ? "Hold A: CPUs finish the rest  +: Tables" : "Hold A: CPUs finish the rest");
        if (P->hold) { rect(70, 161, 100, 3, RGB(16, 24, 72)); rect(70, 161, P->hold * 100 / HOLD_PAIR, 3, RGB(48, 200, 88)); }
    } else if (P->finish && own >= 0 && k == own && !finished(g)) ui_hint(P->tables > 1 ? "A CPU finishes your match  +: Tables" : "A CPU finishes your match");
    else if (k != own || (own >= 0 && finished(g)) || P->finish) {
        snprintf(t, sizeof t, P->tables > 1 ? "Table %d of %d  +: Other tables" : "Table %d of %d", k + 1, (int)P->tables);
        ui_hint(t);
    }
}

static void icon(int x, int y, int tick) { // a big paddle on the blue table, and the ball bounces off it
    int t = tick % 60, k = t < 30 ? t : 60 - t, ink = RGB(32, 24, 40), hit = k < 4;
    rect(x, y, 48, 32, RGB(40, 104, 216));
    rect(x, y + 2, 48, 1, RGB(248, 248, 248)); rect(x, y + 29, 48, 1, RGB(248, 248, 248));
    rect(x + 32, y, 3, 32, ink); // the net
    for (int i = 1; i < 32; i += 3) rect(x + 33, y + i, 1, 1, RGB(200, 208, 224));
    x += hit;
    for (int e = 1; e >= 0; e--) for (int i = 0; i < 9; i++) rect(x + 3 + i - e, y + 25 - i - e, 4 + 2 * e, 4 + 2 * e, e ? ink : RGB(208, 152, 88)); // the handle, and its edge
    disc(x + 17, y + 13, 10, 10, ink); disc(x + 17, y + 13, 9, 9, RGB(232, 48, 48));
    disc(x + 14, y + 9, 2, 2, RGB(248, 152, 136));
    x -= hit;
    int bx = x + 29 + k * 14 / 30, by = y + 13 - k / 6;
    for (int e = 1; e >= 0; e--) for (int i = 0; i < 3; i++) rect(bx - 3 + i - e, by - 1 - i - e, 7 - 2 * i + 2 * e, 3 + 2 * i + 2 * e, e ? ink : RGB(248, 248, 248));
}

// The how-to: line 0 runs after the other one's shots, line 1 and 2 hit hard with A and with B.
static int demo_table(const Table *g, const Match *m, int p, int line) {
    int s = p == g->seat[1], d = side(s), frames = 0, down = m->held[p] & (BTN_A | BTN_B);
    const Player *me = &g->p[s];
    if (g->phase == SERVE) {
        int key = line == 2 ? BTN_B : BTN_A;
        if (g->server != s || g->timer < 20) return 0;
        return g->aiming ? (g->mark < (g->target - 3) * PONE ? down : 0) : key;
    }
    if (g->phase != RALLY) return 0;
    int32_t to = 0;
    if (g->hitter != s && !g->serve_pending) { // where will the ball be when it gets to me?
        Ball b = g->ball;
        for (; frames < 150 && d * b.z < me->z - PX(2); frames++) step_ball(&b);
        to = d * b.x;
    }
    int hard = me->charging || (line < 0 ? g->hits & 2 : line ? !s : s), key = line == 2 || (line <= 0 && g->hits & 4) ? BTN_B : BTN_A, b = 0;
    if (me->charging) key = me->charging > 0 ? BTN_A : BTN_B;
    if (frames && hard) to -= (key == BTN_A ? 1 : -1) * PX(9); // the ball on the strong side
    if (me->x < to - PX(2)) b = BTN_RIGHT; else if (me->x > to + PX(2)) b = BTN_LEFT;
    if (hard && g->hitter != s && !g->serve_pending && frames < 44 && (g->bounces != 1 || reach_dz(g, s) < PX(-5))) b |= key;
    return b;
}

// The CPU (0168): every CPU plays like Christmas Park's Ping Pong CPU on Medium (gba/src/games/pingpong.cpp: LEVELS[1], think_cpu(), cpu_hit(),
// move_cpu(), read_wind_up()), against people and against CPUs alike. Adam chose it after Charly's playtest ("mine just stood in the middle and usually
// returned every shot"). Until version 29 it was between Christmas Park's Easy and Hard by its form (0152, mostly near Easy), only attacked while it
// wasn't ahead and never at deuce (0155), and its plain returns went to the middle like everyone's, so it hardly ever had to move or made you move.
// Like there, every ball you hit is rated once: how hard your shot is (Table.power, Christmas Park's numbers) plus how far it must run for the time it has
// (its speed; it dives for your power shots and smashes, less as a rally wears it down: Table.strain) plus a small wobble. Then, like think_cpu():
// - too hard (miss_from 92): it misses, standing just out of reach. A PERFECT smash it still blocks back now and then (35%, 80% when it goes close to it);
// - hard (weak_from 62, and a growing chance from 36): a slow, high floater (smash it!). A strong serve comes back as one 3 times in 10;
// - easy (under attack_below 20, or a floater of yours): it attacks with a power shot (a fifth to a third of the meter, never PERFECT), away from you;
// - the rest: a plain return, placed like its normal shot (away from you half the time, 6 to 30 px from the middle), also on your power shot when it
//   isn't hard enough for a floater. A PERFECT fast serve it gets back 7 times in 10 (mostly as a floater), a PERFECT spin serve 3 times in 4.
// It stands with the ball on the side of its paddle for the shot it chose, starts running only after its reaction time (10 frames), and after its own
// shot walks a third of the way back to the middle, a moment later after a hard ball. While you hold A or B for a power shot it reads where it will go
// and drifts that way, slowly (after 12 frames of charge, up to 14 px, less when off balance). It serves from a corner, mostly across the table, ok or
// strong on the serve bar (never PERFECT), with spin 1 time in 5.
// What stays kinder for people (0129): your reach, your walking speed, the slow ball early in a rally, the automatic swing and its timing, the floater
// when you return a hard ball. This CPU walks as fast as you and reaches as far; it misses what Christmas Park's would miss. Its shots are the game's
// shots (the automatic swing's speed, the power shot's), so the ball is no faster than before: it only tells the game where to put it (CPU_AIM_L ...).
// Every ball and serve is decided from a hash of m->seed and the score (luck()), never from a die: cpu() reads the state only, so every Miyoo agrees.
typedef struct { int16_t react, speed, miss, weak_from, weak_range, attack, perfect_back, close_back, smash_save, fast_back, fast_float, spin_back, strong_float,
                 dash, read_delay, read_shift, serve_off, spin, pct_lo, pct_hi; } Level;
// Christmas Park's Medium: reaction 10, speed 1.1 (hundredths here), miss_from 92, weak_from 62 (range 26), attack_below 20, perfect_return 35 (+45 close),
// smash_save 0, perfect_serve_return 70 (80% as a floater), perfect_spin_return 75, good_serve_floater 30, smash_dash 1.4, read_delay 12, read_shift 14.
// Its serve (52 frames, between Easy's 58 and Hard's 44) is here between ok and strong on the bar (serve_off: Easy was 11, Hard 5); its attack
// (40 frames, between 46 and 34) a power shot with 20 to 32% of the meter (Easy was 0-15%, Hard 40-50%)
static const Level CPU_MEDIUM = { 10, 110, 92, 62, 26, 20, 35, 45, 0, 70, 80, 75, 30, 140, 12, 14, 8, 20, 20, 32 };
// Not in Christmas Park (its CPU only ever plays you): when a CPU plays a CPU, after TIRED_FROM hits in a rally every ball is a bit harder for it (+6 a hit:
// 10 hits are like a power shot), or two CPUs would rally for minutes. Against a person it tires only after TIRED_PERSON hits (0152): a long rally still ends.
// Christmas Park's long rallies end because its balls get faster; here the plain returns speed up and go wide too (HEAT, WIDE) for everyone
#define TIRED_PERSON 16
#define TIRED_FROM 4
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
enum { PLAN_ATTACK, PLAN_NORMAL, PLAN_WEAK, PLAN_ERROR };
// How the CPU answers the ball on its way to it (the rating above, Christmas Park's think_cpu())
static int cpu_plan(const Table *g, const Level *L, uint32_t ball, int s, int32_t land, int frames, int vs_cpu) {
    int hard = g->shot == SHOT_POWER || g->shot == SHOT_SMASH, perfect = g->perfect && hard, serve = g->shot == SHOT_SERVE, q = g->serve_q >> 1;
    int total = frames + g->tick - g->hit_tick, avail = total - L->react > 1 ? total - L->react : 1;
    int dash = hard ? 100 + (L->dash - 100) * (STRAIN_MAX - g->strain[s]) / STRAIN_MAX : 100; // it dives for a power shot, less when off balance
    // How far it must run for the time it has, rated the way Christmas Park rates it: its reach (14 px, the ball 7 px to the side) and its speed, so a
    // ball is as hard here as the same ball there (this CPU walks like a person, and reaches as far, but it misses what Christmas Park's would miss)
    int32_t dist = iabs(land - g->recv_x) - PX(14 - 7);
    int run = dist > 0 ? (int)((int64_t)dist * 100 / ((int64_t)PX(1) * L->speed / 100 * dash / 100 * avail)) : 0; // in hundredths: 100 is only just
    int from = vs_cpu ? TIRED_FROM : TIRED_PERSON, tired = g->hits > from ? (g->hits - from) * 6 : 0; // a long rally tires it (see TIRED_FROM)
    int difficulty = g->power + run * 60 / 100 + tired + luck(ball, 20, 20, 17) - 8, start = L->weak_from - L->weak_range;
    int weak = difficulty <= start ? 0 : clampi((difficulty - start) * 100 / L->weak_range, 0, 100), plan = -1;
    if (serve && q == 2 && weak < L->strong_float) weak = L->strong_float; // a strong serve: often a floater
    if (difficulty >= L->miss) plan = PLAN_ERROR;
    else if (difficulty >= L->weak_from || luck(ball, 25, 25, 100) < weak) plan = PLAN_WEAK;
    else if (serve && difficulty >= L->miss - 12) plan = PLAN_WEAK; // a serve close to an ace: it just gets it back
    if (perfect && plan == PLAN_ERROR) { if (luck(ball, 22, 22, 100) < L->perfect_back + (dist < PX(18) ? L->close_back : 0)) plan = PLAN_WEAK; } // it blocks it back
    else if (plan < 0) plan = difficulty < L->attack || g->power == POWER_LOB ? PLAN_ATTACK : PLAN_NORMAL; // an easy ball, or a floater of yours: attack it
    if (hard && !perfect && plan == PLAN_ERROR && luck(ball, 23, 23, 100) < L->smash_save) plan = PLAN_WEAK;
    if (serve && q == 3) { // a PERFECT serve
        if (g->serve_q & 1) plan = luck(ball, 21, 21, 100) >= L->fast_back ? PLAN_ERROR : luck(ball, 26, 26, 100) < L->fast_float ? PLAN_WEAK : PLAN_NORMAL;
        else plan = luck(ball, 21, 21, 100) < L->spin_back ? PLAN_WEAK : PLAN_ERROR;
    }
    return plan;
}
static int toward_x(int32_t from, int32_t to, int32_t near) { return to > from + near ? BTN_RIGHT : to < from - near ? BTN_LEFT : 0; }
static int cpu_table(const Table *g, const Match *m, int p, int held, int vs_cpu) { // held: what it held the frame before (m->held[p], or Table.bot for someone who left). vs_cpu: a CPU plays the other side
    int s = p == g->seat[1], d = side(s), down = held & (BTN_A | BTN_B), walk = held & (BTN_LEFT | BTN_RIGHT);
    const Player *me = &g->p[s], *you = &g->p[!s];
    uint32_t match = m->seed + p * 1299709u, ball = match + g->hits * 7919u + (g->score[0] * 32 + g->score[1]) * 104729u;
    const Level *L = &CPU_MEDIUM;
    int32_t near = walk ? PX(2) : PX(6), away = -you->x > 0 ? -1 : 1; // where the other one stands, as this CPU sees it, is -you->x: away is the other side
    int aim = luck(ball, 2, 2, 5);
    aim = aim < 2 ? BTN_LEFT : aim < 4 ? BTN_RIGHT : 0;
    if (g->phase == SERVE) {
        if (g->server != s) return 0;
        int stand_in = g->idle >= IDLE_SERVE; // only serving for a person who pressed nothing for 20 s (0150): from where they stand, an ok serve aimed anywhere
        if (!g->aiming) { // from a corner (Christmas Park: CPU_SERVE_CORNER_X 34), then the serve bar
            int32_t corner = (luck(ball, 1, 7, 2) ? 1 : -1) * PX(34);
            int b = g->wait_release || g->timer > 150 || stand_in ? 0 : toward_x(me->x, corner, near);
            if (b) return b;
            return g->timer > 45 + luck(ball, 1, 3, 50) && !g->wait_release && !down ? luck(ball, g->target, 4, 100) < L->spin && !stand_in ? BTN_B : BTN_A : 0;
        }
        int off = (stand_in ? 11 : L->serve_off) - 3 + luck(ball, g->target, 5, 7); // in pixels on the bar: never a PERFECT serve
        if (luck(ball, g->target, 6, 2)) off = -off;
        int across = stand_in ? aim : luck(ball, 1, 8, 4) ? (me->x > 0 ? BTN_LEFT : BTN_RIGHT) : me->x > 0 ? BTN_RIGHT : BTN_LEFT; // mostly across the table, now and then down the line
        return g->mark < (g->target + off) * PONE ? down | (g->mark > 12 * PONE ? across : 0) : across;
    }
    if (g->phase != RALLY) return 0;
    if (g->hitter == s) { // its own shot on its way: a third of the way back to the middle, after a hard ball a moment later (RECOVER_FROM_POWER 30, 60%)
        if (down) return 0; // (it just let go)
        if (you->charging && you->charge >= L->read_delay) { // it reads your wind-up: a forehand (A) goes to your left, its right. Slowly (READ_SPEED 0.4)
            int32_t to = you->charging * PX(L->read_shift) * (STRAIN_MAX - g->strain[s]) / STRAIN_MAX;
            return g->tick % 9 < 2 ? toward_x(me->x, to, PX(2)) : 0;
        }
        if (g->tick - g->hit_tick < imax(0, g->came - 30) * 60 / 100) return 0;
        return toward_x(me->x, g->hit_x / 3, near);
    }
    if (g->serve_pending) return 0; // the other one's serve: it looks where it goes once it has bounced
    if (g->tick - g->hit_tick < L->react) return down; // still seeing where it goes
    Ball f = g->ball;
    int frames = 0;
    for (; frames < 150 && d * f.z < me->z - PX(2); frames++) step_ball(&f);
    int32_t land = d * f.x, to;
    int plan = cpu_plan(g, L, ball, s, land, frames, vs_cpu);
    int hard = g->shot == SHOT_POWER || g->shot == SHOT_SMASH || (g->shot == SHOT_SERVE && g->perfect); // the automatic swing floats these back
    int dir = luck(ball, 9, 9, 2) ? away : luck(ball, 10, 10, 2) ? 1 : -1; // its plain return: away from you half the time
    int key = me->charging ? me->charging : away < 0 ? 1 : -1; // an attack: a forehand goes to its left, a backhand to its right: away from you
    if (plan == PLAN_ERROR) to = land + (me->x >= land ? 1 : -1) * ((hard ? FAST_REACH : REACH_X) + PX(6)); // just out of reach, on its side of the ball
    else if (plan == PLAN_ATTACK || me->charging) to = land - key * PX(9); // the ball on the strong side
    else if (plan == PLAN_NORMAL) to = land - dir * PX(7); // the ball on the side of its paddle for that shot (CPU_HAND_OFFSET)
    else to = land;
    int32_t gap = to - me->x;
    int b = toward_x(me->x, to, near);
    int sig = plan == PLAN_WEAK ? (hard ? 0 : CPU_FLOAT) : (dir < 0 ? CPU_AIM_L : CPU_AIM_R) | (hard ? CPU_DRIVE : 0); // how the automatic swing returns it
    if (plan == PLAN_ERROR) sig = 0;
    if (plan != PLAN_ATTACK && !me->charging) return b | sig;
    // Christmas Park's Medium attack takes 40 frames and goes 16 to 34 px to the side away from you. Here a power shot with 20 to 32% of the meter takes as
    // long, and a smash (on a high ball: a floater of yours) with up to 8%, the slowest there is (37 frames), held neither way: 18 to 26 px to that side
    int lob = g->power == POWER_LOB, lo = lob ? 0 : L->pct_lo, hi = lob ? 8 : L->pct_hi;
    int pct = lo + luck(ball, 13, 13, hi - lo + 1), need = 8 + pct * CHARGE_FULL / 100 + 3; // frames of holding for that much of the meter
    int let_go = luck(ball, 11, 11, 11) - 8; // where the ball is then: -8 to 2, the sweet spot (it never fills the meter enough for a PERFECT)
    if (!down && (frames > need || frames < 12 || iabs(gap) > PX(10))) return b | (frames < 12 ? sig : 0); // not yet, not there yet, or too late to start: a plain return
    if (down && me->charging && me->charge * 100 / CHARGE_FULL > pct + 10) return 0; // enough: it lets go (a little early, never a full meter)
    if (g->bounces == 1 && reach_dz(g, s) >= PX(let_go) - d * g->ball.vz) return 0;
    if (frames < 6) b = 0;
    return b | (down ? down : key > 0 ? BTN_A : BTN_B);
}

// In teams: a CPU (or one playing for someone) holds CPU_MARK on the pick screen and plays its own table's match
static int cpu(const void *state, const Match *m, int p) {
    const Pong *P = state;
    if (P->stage == PICK) return CPU_MARK;
    if (P->stage != MATCHES || P->table[p] < 0 || finished(&P->t[P->table[p]])) return 0;
    const Table *g = &P->t[P->table[p]];
    return cpu_table(g, m, p, m->held[p], by_cpu(P, g, m, p != g->seat[1]));
}
static int demo(const void *state, const Match *m, int p, int line) { // the how-to (4 people): in teams the pick and "Get ready" are skipped
    const Pong *P = state;
    if (P->stage == PICK) return CPU_MARK | (p ? 0 : FAST);
    if (P->stage == INTRO) return p ? 0 : FAST;
    if (P->table[p] < 0 || finished(&P->t[P->table[p]])) return 0;
    return demo_table(&P->t[P->table[p]], m, p, line);
}

// The results page (0140): the longest rally, when it was worth one. In teams (0146): when equal wins were decided by points, that first
static int fun(const void *state, const Match *m, char *t, int size) {
    const Pong *P = state;
    int longest = 0;
    for (int k = 0; k < P->tables; k++) if (P->t[k].longest > longest) longest = P->t[k].longest;
    if (m->teams && P->wins[0] == P->wins[1] && P->points[0] != P->points[1]) {
        int b = P->points[1] > P->points[0];
        snprintf(t, size, "Tied: %s won on points, %d-%d", b ? "Blue" : "Red", (int)P->points[b], (int)P->points[!b]);
        return 1;
    }
    if (longest < 4) return 0;
    snprintf(t, size, "Longest rally: %d hits", longest);
    return 1;
}
// The results page: 1 against 1 "5 points" (as .shows did before 0146); in teams each person's match, always with the words (Adam, 0146): "won 5-3",
// "lost 2-5" (your points first). The room cuts a long name instead (.cut_names). A match that didn't end (the game ended early): just "2-1"
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Pong *P = state;
    if (!m->teams) { snprintf(t, size, m->score[p] == 1 ? "%d point" : "%d points", (int)m->score[p]); return 1; }
    if (P->table[p] < 0 || P->stage != MATCHES) return 0;
    const Table *g = &P->t[P->table[p]];
    int s = g->seat[1] == p, won = g->phase == DONE && g->winner == s, lost = g->phase == DONE && g->winner == !s;
    snprintf(t, size, won ? "won %d-%d" : lost ? "lost %d-%d" : "%d-%d", (int)g->score[s], (int)g->score[!s]);
    return 1;
}
static int team_result(const void *state, const Match *m, int team, char *t, int size, int brief) { // on top of a team's column: "3 wins", and the points when they decided
    const Pong *P = state;                                                                            // (brief, it's tight: only the points, the fun line says the rest)
    int w = P->wins[team];
    (void)m;
    if (P->wins[0] == P->wins[1] && P->points[0] != P->points[1]) { if (brief) snprintf(t, size, "%d pts", (int)P->points[team]); else snprintf(t, size, "%d wins, %d pts", w, (int)P->points[team]); }
    else snprintf(t, size, w == 1 ? "%d win" : "%d wins", w);
    return 1;
}

const GameDef game_pingpong = { "Ping Pong", "First to 5 points, 2 ahead", { "+: Move. You hit by yourself", "A: Hold, let go to serve, smash", "B: The same with your backhand" },
                                10, 0, SONG_PINGPONG, GAME(Pong), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .charge = 1, .shows = SHOWS_SCORE, .unit = "points", .result = result, .fun = fun,
                                .balance = 1, .add_up = 1, .duel = 1, .team_result = team_result, .cut_names = 1, .smooth = 1, // 0146: 2 people 1 v 1, 3 to 10 in even teams of 1 v 1 matches. 0152: shown()
                                .team_goal = "Win more matches than them", .team_how = { "+: Pick who you play, then move", "A: Hold, let go to serve, smash", "B: The same with your backhand" } };

#ifdef PONG_STUDY // pongstudy.sh (0152): what the game and the screen show of table 0. me: who draws it (-2: nobody, the drawing's memory isn't touched)
void pp_probe(const void *state, int32_t *o, int me) {
    const Pong *P = state; const Table *g = &P->t[0];
    int rec = !g->hitter;
    o[0] = P->stage; o[1] = g->phase; o[2] = g->hitter; o[3] = g->hits; o[4] = g->score[0] + g->score[1];
    o[5] = g->ball.x; o[6] = g->ball.z; o[7] = g->ball.h; o[8] = g->p[0].x; o[9] = g->p[1].x;
    o[10] = side(rec) * g->ball.z - g->p[rec].z; // how far past the receiver's paddle line (>0: behind them)
    o[11] = g->bounces; o[12] = g->late; o[13] = g->lag[0]; o[14] = g->lag[1]; o[15] = (g->p[0].charging != 0) | (g->p[1].charging != 0) << 1;
    o[16] = g->tick; o[17] = g->hold; o[18] = g->shot; o[19] = g->winner;
    if (me < -1) { o[20] = o[5]; o[21] = o[6]; o[22] = o[7]; o[23] = o[8]; o[24] = o[9]; o[25] = o[10]; o[26] = o[27] = -1; return; }
    Shown keep = shown_mem[(me % 100) + 1][0], *S = (Shown *)shown(g, me % 100, 0), copy = *S; // me + 100: what it would draw, without remembering it
    if (me >= 100) { shown_mem[me - 100 + 1][0] = keep; S = &copy; }
    o[20] = S->out.x; o[21] = S->out.z; o[22] = S->out.h; o[23] = S->out_x[0]; o[24] = S->out_x[1]; o[25] = side(rec) * S->out.z - S->out_z[rec]; o[26] = S->jump[0]; o[27] = S->jump[1];
}
#endif
