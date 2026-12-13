// pongcpu.sh (0152, person bots 0155): how strong Ping Pong's CPUs are, by form (cpu_form: -2 Easy .. +2 Hard, see CPU_STEP in games/pingpong.c).
//   pongcpu.sh A B [GAMES]          two CPUs, forms A and B, play 1 v 1
//   pongcpu.sh 0 B GAMES SKILL      a person bot (SKILL 0 beginner, 1 normal, 2 good, 3 Christmas Park's weak bot, 4 very weak, 5 expert: see PEOPLE) plays a CPU of form B
//   pongcpu.sh table [GAMES]        every person bot against every CPU form, and CPU against CPU: the tables in HANDOFF.md. Fails if a match never ends
// LAG=n: the person's buttons reach the game n frames late (their Miyoo's button delay; default 2: Direct and the Server on a good link, 33 ms).
// PP=path plays another pingpong.c (to compare with the version before: put it in build/old/games/ with links to the park's *.h in build/old/, it includes "../park.h").
// Prints who wins, how many points the person gets, how long a match and a rally are, and how often each side misses each kind of ball.
#ifndef PP
#define PP "games/pingpong.c"
#endif
#include PP
#include <stdlib.h>

// ---- People (0155). Modeled on Christmas Park's test bots (gba/src/games/pingpong.cpp, SBT_PONG_BOT: weak, average, human) and on what people do
// on a Miyoo: they look at their own screen and start moving after a reaction time (a new delay every ball), guess where the ball goes (wrong at
// first, better as it comes), walk there, and some of the time hold A or B for a power shot (always on a high floater for a good player), letting go
// a few frames early or late and aiming away from the CPU. Their buttons reach the game LAG frames late; the game judges a let-go by what they saw
// (m->lag), as on a real Miyoo. Now and then they look away (a slow start). They serve with the bar, a few pixels off the line.
// Their own dice, never the game's.
typedef struct {
    const char *name;
    int react, react_max;  // frames from the CPU's hit until they start moving (a new delay every ball)
    int guess, err;        // where they think it goes: off by up to guess px a second before it comes (less as it comes), and by up to err px at the end
    int power, power_lob;  // % of balls they try a power shot on when there's time; % of the CPU's high floaters (a lob: smash it!)
    int timing;            // let go up to this many frames early or late (the sweet spot is about 6 frames long)
    int slow_hold;         // start holding up to this many frames after they could (less meter: under 75% no PERFECT)
    int aims;              // hold Left/Right on the let-go, away from the CPU
    int serve_err, spin;   // the serve bar: let go up to this many px off the red line; % of spin serves (B)
    int lapse;             // 1 in this many balls they start late (looking away): 20 to 40 frames more
} Person;
static const Person PEOPLE[6] = { // Christmas Park's bots: weak 14 frames, 8 px, 20% smashes, 5 frames, 7 px; average 9, 5, 55%, 3, 4; human 15-20, 4, 90%, 3, 3
    { "beginner", 15, 22, 30, 10, 20, 40, 9, 20, 0, 9,  0, 15 },
    { "normal",   12, 16, 20,  6, 45, 75, 5, 10, 1, 6, 30, 30 },
    { "good",      9, 12, 12,  3, 75, 95, 3,  3, 1, 3, 50, 60 },
    { "Christmas Park's weak bot", 14, 14, 0, 8, 20, 20, 5, 0, 0, 7, 0, 1000000 }, // SKILL 3: its numbers exactly, to compare with Christmas Park (not in the table)
    { "very weak", 25, 35, 40, 15,  0,  0, 0,  0, 0, 12, 0,  8 }, // SKILL 4 (0155 fixer): slower and worse than the beginner, never a power shot (a small kid)
    { "expert",     7,  9,  8,  2, 90, 100, 2, 0, 1, 2, 50, 100 }, // SKILL 5 (0155 fixer): better than the good bot, to see whether anyone could ever lose to Hard
};
static uint32_t dz = 99;
static int dice(int n) { dz ^= dz << 13; dz ^= dz >> 17; dz ^= dz << 5; return (int)(dz % (uint32_t)n); }
static int pm(int n) { return n ? dice(2 * n + 1) - n : 0; } // -n .. n
typedef struct { int ball, seen_at, react, plan, power, key, aim, timing, slow, there, holding, err, guess, serve_err, serve_key, wait; long tries; } Mind;
static Mind mind;
// What the person presses now, from the game as their screen shows it now (g). It reaches the game LAG frames later
static int person(const Table *g, int s, const Person *k) {
    int d = side(s), held = mind.holding ? (mind.key > 0 ? BTN_A : BTN_B) : 0;
    const Player *me = &g->p[s];
    if (g->phase == SERVE) {
        mind.ball = -1; mind.holding = 0;
        if (g->server != s) return 0;
        if (!g->aiming) {
            if (g->wait_release) return 0;
            if (!mind.wait) mind.wait = 30 + dice(50);
            if (g->timer < mind.wait) return 0;
            mind.serve_err = pm(k->serve_err); mind.serve_key = dice(100) < k->spin ? BTN_B : BTN_A; mind.wait = 0;
            mind.aim = k->aims && dice(2) ? (dice(2) ? BTN_LEFT : BTN_RIGHT) : 0;
            return mind.serve_key;
        }
        return g->mark < (g->target + mind.serve_err) * PONE ? mind.serve_key : mind.aim; // let go when the marker looks at the line (give or take)
    }
    if (g->phase != RALLY) { mind.ball = -1; mind.holding = 0; return 0; }
    if (g->hitter == s) { // their own ball on its way: back towards the middle
        mind.ball = -1;
        if (mind.holding) return held;
        return me->x > PX(8) ? BTN_LEFT : me->x < PX(-8) ? BTN_RIGHT : 0;
    }
    if (g->hits != mind.ball) { // a new ball from the CPU (a serve: from the toss)
        mind.ball = g->hits; mind.seen_at = g->tick; mind.plan = 0; mind.holding = 0;
        mind.react = k->react + dice(k->react_max - k->react + 1) + (dice(k->lapse) == 0 ? 20 + dice(21) : 0);
        mind.err = pm(k->err); mind.guess = pm(k->guess);
    }
    if (g->tick - mind.seen_at < mind.react || g->serve_pending) return held; // still seeing where it goes (a serve: until its own bounce)
    Ball b = g->ball; int frames = 0;
    for (; frames < 150 && d * b.z < me->z - PX(2); frames++) step_ball(&b);
    int32_t land = d * b.x + PX(mind.err) + PX(mind.guess) * (frames < 60 ? frames : 60) / 60;
    if (!mind.plan) {
        mind.plan = 1;
        int lob = g->power == POWER_LOB && g->shot == SHOT_PLAIN;
        mind.power = dice(100) < (lob ? k->power_lob : k->power) && frames > 14;
        mind.tries += mind.power;
        mind.key = land >= me->x ? 1 : -1; // the ball on the strong side: forehand (A) when it comes on the right
        if (k->aims) { // away from the CPU (its x as they see it is -x): a forehand goes left, a backhand right, held the same way: wider
            mind.key = -g->p[!s].x > 0 ? 1 : -1;
            mind.aim = mind.key > 0 ? BTN_LEFT : BTN_RIGHT;
        } else mind.aim = 0;
        mind.timing = pm(k->timing); mind.slow = dice(k->slow_hold + 1); mind.there = 0;
    }
    int32_t to = land - (mind.power ? mind.key * PX(9) : 0), gap = to - me->x;
    int bt = gap > PX(2) ? BTN_RIGHT : gap < PX(-2) ? BTN_LEFT : 0;
    if (!mind.power) return bt;
    int key = mind.key > 0 ? BTN_A : BTN_B;
    if (mind.holding) { // holding: let go when the ball looks to be in the sweet spot, give or take
        if (g->bounces != 1) return key;
        if (reach_dz(g, s) + toward(&g->ball, s) * mind.timing < PX(-3)) return key;
        mind.holding = mind.power = 0; // (this ball is done: no new hold while the let-go is on its way)
        return mind.aim;
    }
    if (iabs(gap) <= PX(4) || frames <= 8 + 18 + 4) mind.there++; // there (or no more time): start holding, a little later for some
    if (mind.there > mind.slow) {
        if (frames < 10) { mind.power = 0; return bt; } // too late for a power shot: the automatic swing returns it
        mind.holding = 1;
        return key;
    }
    return bt;
}

static int luck_for(int fa, int fb) { Match m = {0}; for (int l = 1; l < 100000; l++) { m.luck = l; if (cpu_form(&m, 0) == fa && cpu_form(&m, 1) == fb) return l; } return -1; }
typedef struct { double win, share, secs, rally, tries, perfect, miss_plain, cpu_miss_plain; long unfinished; } Result;
static Result run_games(int fa, int fb, int games_n, int skill, int lag) {
    static uint64_t mem[GAME_BYTES / 8]; static Match m; static int out[64];
    long wins[2] = {0}, ticks = 0, pts[2] = {0}, unfinished = 0, rallies = 0, rally_hits = 0, perfects = 0;
    long err_by[4] = {0}, balls_by[4] = {0}, err1[4] = {0}, balls1[4] = {0};
    const Person *k = skill >= 0 ? &PEOPLE[skill] : NULL;
    dz = 99 + (uint32_t)(skill + 1) * 7 + (uint32_t)(fb + 2) * 131; memset(&mind, 0, sizeof mind);
    for (int n = 0; n < games_n; n++) {
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem); memset(out, 0, sizeof out); mind.ball = -1; mind.holding = 0;
        m.seed = 1000 + n * 7919; m.luck = luck_for(fa, fb); m.players = 2; m.here[0] = m.here[1] = 1; m.who[0] = 0; m.who[1] = 1;
        m.cpus = k ? 2 : 3; // who is a CPU (0152: a CPU tires sooner only against a CPU)
        game_pingpong.start(mem, &m);
        Pong *P = (Pong *)mem; Table *g = &P->t[0];
        int f = 0;
        for (; f < 60 * 60 * 30 && !m.over; f++) {
            for (int p = 0; p < 2; p++) {
                int now;
                if (p == 0 && k) { out[m.tick & 63] = person(g, g->seat[1] == 0, k); now = m.tick >= lag ? out[(m.tick - lag) & 63] : 0; m.lag[0] = (uint8_t)lag; }
                else now = game_pingpong.cpu(mem, &m, p);
                m.pressed[p] = now & ~m.held[p]; m.held[p] = now;
            }
            int before_hits = g->hits, before_score = g->score[0] + g->score[1], shot = g->shot, hitter = g->hitter, ph = g->phase;
            game_pingpong.step(mem, &m); m.tick++;
            int c = shot == SHOT_SERVE ? 3 : shot == SHOT_SMASH ? 2 : shot == SHOT_POWER ? 1 : 0;
            if (g->hits == before_hits + 1 && g->hitter == 0 && g->perfect && (g->shot == SHOT_POWER || g->shot == SHOT_SMASH)) perfects++;
            if (ph == RALLY && g->hits != before_hits && hitter == 1) balls_by[c]++; // seat 0 returned it
            if (ph == RALLY && g->hits != before_hits && hitter == 0) balls1[c]++;
            if (g->score[0] + g->score[1] != before_score) {
                rallies++; rally_hits += g->hits;
                if (g->winner == 0 && hitter == 0) { balls1[c]++; err1[c]++; }
                if (g->winner == 1 && hitter == 1) { balls_by[c]++; err_by[c]++; }
            }
        }
        if (!m.over) unfinished++;
        ticks += f; pts[0] += g->score[0]; pts[1] += g->score[1];
        if (m.over) wins[g->score[1] > g->score[0]]++;
    }
    Result r = { 100.0 * wins[0] / games_n, 100.0 * pts[0] / (pts[0] + pts[1] ? pts[0] + pts[1] : 1), ticks / 60.0 / games_n, rallies ? (double)rally_hits / rallies : 0,
                 (double)mind.tries / games_n, (double)perfects / games_n, balls_by[0] ? 100.0 * err_by[0] / balls_by[0] : 0, balls1[0] ? 100.0 * err1[0] / balls1[0] : 0, unfinished };
    if (getenv("VERBOSE")) {
        printf("%s form %d vs %d: seat0 wins %.0f%%, points %.0f%%, %.0f s a match, rally %.1f hits, unfinished %ld; power tries %.1f, perfect %.1f a match\n",
               k ? k->name : "CPU", fa, fb, r.win, r.share, r.secs, r.rally, unfinished, r.tries, r.perfect);
        printf("   seat 0 misses: plain/lob %.1f%% (%ld), power %.1f%% (%ld), smash %.1f%% (%ld), serve %.1f%% (%ld)\n", r.miss_plain, balls_by[0],
               balls_by[1] ? 100.0 * err_by[1] / balls_by[1] : 0, balls_by[1], balls_by[2] ? 100.0 * err_by[2] / balls_by[2] : 0, balls_by[2], balls_by[3] ? 100.0 * err_by[3] / balls_by[3] : 0, balls_by[3]);
        printf("   seat 1 (CPU) misses: plain/lob %.1f%% (%ld), power %.1f%% (%ld), smash %.1f%% (%ld), serve %.1f%% (%ld)\n", r.cpu_miss_plain, balls1[0],
               balls1[1] ? 100.0 * err1[1] / balls1[1] : 0, balls1[1], balls1[2] ? 100.0 * err1[2] / balls1[2] : 0, balls1[2], balls1[3] ? 100.0 * err1[3] / balls1[3] : 0, balls1[3]);
    }
    return r;
}
int main(int argc, char **argv) {
    int lag = getenv("LAG") ? atoi(getenv("LAG")) : 2;
    if (argc > 1 && !strcmp(argv[1], "table")) {
        int n = argc > 2 ? atoi(argv[2]) : 200, bad = 0;
        printf("Person bots against the CPU (%d matches each, button delay %d frames): matches won / points won. Match and rally: the normal bot\n", n, lag);
        printf("| CPU form | very weak | beginner | normal | good | expert | match | rally |\n|---|---|---|---|---|---|---|---|\n");
        static const int cols[5] = { 4, 0, 1, 2, 5 };
        for (int fb = -2; fb <= 2; fb++) {
            Result r[5];
            for (int c = 0; c < 5; c++) { r[c] = run_games(0, fb, n, cols[c], lag); bad += r[c].unfinished > 0; }
            printf("| %+d%s |", fb, fb == -2 ? " (Easy)" : fb == 2 ? " (Hard)" : "");
            for (int c = 0; c < 5; c++) printf(" %.0f%% / %.0f%% |", r[c].win, r[c].share);
            printf(" %.0f s | %.1f hits |\n", r[2].secs, r[2].rally);
        }
        printf("\nCPU against the same CPU:\n| CPU form | match | rally | unfinished |\n|---|---|---|---|\n");
        for (int f = -2; f <= 2; f++) { Result r = run_games(f, f, n, -1, 0); printf("| %+d | %.0f s | %.1f hits | %ld |\n", f, r.secs, r.rally, r.unfinished); bad += r.unfinished > 0; }
        return bad ? 1 : 0;
    }
    if (argc < 3) { fprintf(stderr, "pongcpu.sh A B [GAMES] [SKILL] | table [GAMES]\n"); return 2; }
    int fa = atoi(argv[1]), fb = atoi(argv[2]), games_n = argc > 3 ? atoi(argv[3]) : 200, skill = argc > 4 ? atoi(argv[4]) : -1;
    setenv("VERBOSE", "1", 1);
    Result r = run_games(fa, fb, games_n, skill, skill >= 0 ? lag : 0);
    return r.unfinished > 0;
}
