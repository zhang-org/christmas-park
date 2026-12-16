// volleystudy.sh (0152): how Snow Volleyball plays with CPUs and with "people" (bots), for the numbers in HANDOFF.md.
//   volleystudy.sh RED BLUE [GAMES] [SKILL]   RED people against BLUE CPUs (RED CPUs too when SKILL is missing or -1).
//   SKILL 0 beginner, 1 normal, 2 good: a person reacts 24, 18 or 12 frames after each touch, stands a few pixels off, sometimes looks away,
//   and times jumps and serves so-so (better with skill). LAG=4: the people's buttons arrive 4 frames late (m->lag 4). VP=path plays another volley.c (version 26 to compare).
//   SWITCH=1: the person bots slide their crosshair to another spot over the last 12 frames before a spike (a late switch).
//   DRILL=1 volleystudy.sh 1 CPUS N: N spikes against CPUS CPUs, the crosshair kept on one spot or switched late (see drill()).
//   0154 (slow links): BOTH=1 puts person bots on both sides (rally lengths between people). WHY=1 also says why balls fell on the people's side and what their
//   touches were. With LAG a bot keeps running while its B is on its way, and plays as if it jumped when it pressed B (it knows it did); OLDBOT=1 is the bot before 0154.
//   STRAIGHT=1 (0167): the person bots never slide the crosshair, as someone new does: every spike goes straight across, where a blocker stands.
//   LAGSTEP=4,5,6,5 (0154 fixer): the people's delay steps through these, LAGEVERY frames each (default 180, 3 s), instead of a fixed LAG.
// Prints the people's share of points, game and point length, touches a point, and how often the CPUs return each kind of ball.
#ifndef VP
#define VP "games/volley.c"
#endif
#include VP
#include <stdlib.h>
static uint32_t dz = 2463534242u;
static int roll(int n) { dz ^= dz << 13; dz ^= dz >> 17; dz ^= dz << 5; return dz % n; }
static uint16_t sent[64][MAXP]; // what each bot pressed, by tick % 64 (LAG: it reaches the game lag frames later)
static int32_t stood[64][MAXP][2]; // where each one stood (x, d) after each step, by tick % 64: what a person saw
static int person_early[MAXP], person_tap[MAXP], person_late[MAXP], person_ex[MAXP], person_ed[MAXP], person_off[MAXP], person_timed[MAXP], person_err[MAXP], lapse[MAXP], seen_hits[MAXP];
#ifdef V26
// Version 26's controls: run under it and A, toss and A at the top to serve, B then A to spike. The game's own play() with a person's errors
static int person(const Volley *g, const Match *m, int p, int skill) {
    int lo, hi;
    toss_window(1, &lo, &hi);
    int top = (lo + hi) / 2 + person_err[p] / 3;
    if (g->phase == RALLY && m->tick - g->since < person_late[p]) return 0;
    return play(g, m, p, person_ex[p], person_ed[p], 30 + 20 * skill, 40, top, 0, 2, 1, person_timed[p] ? 100 : 0, 0);
}
#else
static int person(const Volley *g, const Match *m, int p, int skill) {
    (void)skill;
    int back = g->side[p] ? BTN_LEFT : BTN_RIGHT;
    static const int pads[9] = { 0, 1, 2, BTN_UP, BTN_DOWN, 1 | BTN_UP, 1 | BTN_DOWN, 2 | BTN_UP, 2 | BTN_DOWN };
    int pd = pads[(g->hits * 7 + p) % 9], pad = (pd & 1 ? back : pd & 2 ? back ^ (BTN_LEFT | BTN_RIGHT) : 0) | (pd & (BTN_UP | BTN_DOWN));
    int sw = getenv("SWITCH") ? pads[(g->hits * 5 + p + 4) % 9] : 0, swpad = (sw & 1 ? back : sw & 2 ? back ^ (BTN_LEFT | BTN_RIGHT) : 0) | (sw & (BTN_UP | BTN_DOWN)); // SWITCH=1: a late switch of the crosshair
    if (swpad == pad) swpad = pad ^ (BTN_UP | BTN_DOWN) ? (pad & (BTN_UP | BTN_DOWN) ? pad ^ (BTN_UP | BTN_DOWN) : pad | BTN_UP) : BTN_UP;
    Plan k = { .ex = person_ex[p], .ed = person_ed[p], .slow = person_late[p], .spike = 30 + 20 * skill, .spike2 = 1, .wait = 40, .err = person_err[p], .serve_pad = pad, .over_pad = pad,
               .timed = person_timed[p], .off = person_off[p], .aim = pad, .early = person_early[p], .react = 14 - 2 * skill, .tap = person_tap[p], .sw_pad = swpad, .sw_at = getenv("SWITCH") ? 12 : 0 };
    int lag = m->lag[p];
    static Volley a; a = *g; // 0154: a person knows they pressed B: if it hasn't counted yet, they play as if they jumped then (where the game will put them, see move())
    for (int i = lag; i >= 1 && !getenv("OLDBOT"); i--) {
        int t0 = m->tick - i;
        if (g->s[p].jump || t0 < 2 || !(sent[t0 & 63][p] & BTN_B) || sent[(t0 - 1) & 63][p] & BTN_B) continue;
        Player *s = &a.s[p]; const int32_t *p1 = stood[(t0 - 1) & 63][p], *p2 = stood[(t0 - 2) & 63][p];
        s->vx = (p1[0] - p2[0]) / 2; s->vd = (p1[1] - p2[1]) / 2; s->x = p1[0] + s->vx * i; s->d = p1[1] + s->vd * i; s->jump = i; s->z = jump_z(i, NULL);
        s->ax = at(!g->side[p], 50); s->ad = s->d; keep_aim(g->side[p], &s->ax, &s->ad);
        g = &a; break;
    }
    Volley v = *g; // a person on a slow link knows where they'll be by the time the buttons count: they steer from there
    if (getenv("FEEL")) { // FEEL=1 (0154): they feel the buttons they pressed that haven't counted yet, and steer from where those take them (not a straight line on)
        static Match c; c = *m;
        for (int i = 0; i < lag; i++) { int b = sent[(m->tick - lag + i) & 63][p], was = i ? sent[(m->tick - lag + i - 1) & 63][p] : m->held[p]; c.held[p] = b; c.pressed[p] = b & ~was & ~(BTN_A | BTN_B); move(&v, &c, p); }
    } else if (!v.s[p].jump) { v.s[p].x += v.s[p].vx * lag; v.s[p].d += v.s[p].vd * lag; }
    int b = play(&v, m, p, &k), now = play(g, m, p, &k);
    int dirs = b & DIRS;
    if (lag && b & BTN_B && !g->s[p].jump && !getenv("OLDBOT")) dirs = sent[(m->tick - 1) & 63][p] & DIRS; // 0154: deciding to jump, a person keeps holding the way they ran until they see the jump
    if (getenv("STRAIGHT") && g->s[p].jump) dirs = 0; // STRAIGHT=1: they never slide the crosshair (it stays straight across the net from where they jumped)
    return dirs | (now & (BTN_A | BTN_B)); // A and B: when it meets the ball from where they are now (the game counts a late A or B from when it was pressed)
}
#endif
// DRILL=1 volleystudy.sh 1 CPUS N: a person on red spikes N times against CPUS CPUs: 22 frames in the air with the crosshair on spot A from the jump on,
// spiked on the 2nd touch; half the time it stays on A, half the time it slides to spot B over the last 12 frames (a late switch). How often do the CPUs return it?
static void drill(int blue, int n) {
    static uint64_t mem[GAME_BYTES / 8]; static Match m;
    static const int pads[9] = { 0, BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_LEFT | BTN_UP, BTN_LEFT | BTN_DOWN, BTN_RIGHT | BTN_UP, BTN_RIGHT | BTN_DOWN };
    for (int sw = 0; sw < 2; sw++) {
        long ok = 0, tries = 0, blocked = 0, apart = 0;
        for (int k = 0; k < n; k++) {
            memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
            m.seed = 1000 + k * 7919; m.luck = 77 + k * 31; m.players = 1 + blue; m.teams = 1;
            for (int p = 0; p <= blue; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p > 0; }
            game_volley.start(mem, &m);
            Volley *g = (Volley *)mem;
            for (int f = 0; f < 60; f++) { for (int p = 0; p <= blue; p++) { int b = p ? game_volley.cpu(mem, &m, p) : 0; m.pressed[p] = b & ~m.held[p]; m.held[p] = b; } g->time = TIME; if (g->phase == SERVE) g->t = 0; game_volley.step(mem, &m); m.tick++; } // everyone to their spot
            int ax, ad, bx, bd, a = roll(9), c = (a + 1 + roll(8)) % 9;
            spike_spot(g, 0, pads[a], &ax, &ad); spike_spot(g, 0, pads[c], &bx, &bd);
            apart += isqrt(dist2(ax - bx, ad - bd)) / ONE;
            g->phase = RALLY; g->on = 0; g->touches = 1; g->last = 0; g->since = m.tick - 100; g->served = g->fast = 0; g->overs = g->late = 0;
            Player *s = &g->s[0]; *s = (Player){ .x = 80 * ONE, .d = (20 + roll(48)) * ONE };
            int hit = 0;
            for (int f = 0; f < 200 && g->phase == RALLY; f++) {
                int b0 = 0;
                if (!hit) {
                    if (f < 22) g->b = (Ball){ s->x + 3 * ONE, s->d, s->z + 60 * ONE, 0, 0, 0, 0 }; else g->b = (Ball){ s->x + 3 * ONE, s->d, s->z + 20 * ONE, 0, 0, 0, 0 };
                    if (f == 0) b0 = BTN_B;
                    if (f == 1) { s->ax = ax; s->ad = ad; }
                    int tx = sw && f >= 22 - 12 ? bx : ax, td = sw && f >= 22 - 12 ? bd : ad;
                    if (f >= 1) b0 |= go(tx - s->ax, td - s->ad);
                    if (f == 22) b0 |= BTN_A;
                }
                int hits = g->hits;
                for (int p = 0; p <= blue; p++) { int b = p ? game_volley.cpu(mem, &m, p) : b0; m.pressed[p] = b & ~m.held[p]; m.held[p] = b; }
                game_volley.step(mem, &m); m.tick++;
                if (g->hits != hits && !hit) { hit = 1; if (g->word != W_SPIKE && g->word != W_SMASH) break; tries++; continue; }
                if (hit && g->hits != hits) { if (g->word == W_BLOCK) blocked++; else if (g->side[g->last] == 1) ok++; break; }
            }
        }
        printf("  1 v %d drill, %s: CPUs return %.0f%% of %ld spikes (%ld blocked; A and B %ld px apart on average)\n", blue, sw ? "a late switch from A to B over the last 12 frames" : "the crosshair on A all along", 100.0 * ok / (tries ? tries : 1), tries, blocked, apart / (n ? n : 1));
    }
}
static int luck_for(int n) { Match m = {0}; for (int l = 1; l < 100000; l++) { m.luck = l; int ok = 1; for (int p = 0; p < n; p++) ok &= cpu_form(&m, p) == 0; if (ok) return l; } return 1; }
int main(int argc, char **argv) {
    int red = atoi(argv[1]), blue = atoi(argv[2]), games_n = argc > 3 ? atoi(argv[3]) : 200, skill = argc > 4 ? atoi(argv[4]) : -1, lag = getenv("LAG") ? atoi(getenv("LAG")) : 0;
    if (getenv("DRILL")) { drill(blue, games_n); return 0; }
    int steps[16], steps_n = 0, every = getenv("LAGEVERY") ? atoi(getenv("LAGEVERY")) : 180; // LAGSTEP=4,5,6,5: the people's delay steps through these
    for (char *t = getenv("LAGSTEP"); t && *t && steps_n < 16; ) { steps[steps_n++] = (int)strtol(t, &t, 10); if (*t == ',') t++; else break; }
    if (steps_n) lag = steps[0];
    int form0 = getenv("FORM0") != NULL, both = getenv("BOTH") != NULL; // every CPU of form 0 (else each game's luck)
    static uint64_t mem[GAME_BYTES / 8]; static Match m;
    long pts[2] = {0}, ticks = 0, points = 0, touches = 0, point_frames = 0, long_points = 0, unfinished = 0, wins[2] = {0};
    long lost_kind[8] = {0}, lost_n = 0, own_after[4] = {0}, won_kind[8] = {0};
    long ptouch[4] = {0}, why[6] = {0}; int rf0[MAXP], rf1[MAXP], sws[MAXP][8], swn[MAXP], was_sw[MAXP], seg = -1; // WHY=1: why the people let a ball fall on their side
    long netz_n[3] = {0}, netz[3] = {0}, netz_lo[3] = {0}, spd_n[3] = {0}, spd_f[3] = {0}, spd_px[3] = {0}, pblk[3] = {0}, bjumps = 0, pspk = 0, psmash = 0, cpu_spk = 0; int jwhy[MAXP]; // the people's spikes and smashes; CPU blocks of them by why the CPU jumped: 0 its block plan, 1 for its own spike, 2 else
    long in_n[3] = {0}, in_ok[3] = {0}, pin_n[3] = {0}, pin_ok[3] = {0}, pend_people = 0, third = 0, third_spike = 0, third_smash = 0, early_spikes = 0, cpu_smash_in = 0, blocks = 0, spikes_all = 0, aimed_n = 0, aimed_ok = 0; int pend_aimed = 0;
    for (int k = 0; k < games_n; k++) {
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem); memset(sent, 0, sizeof sent); memset(stood, 0, sizeof stood);
        int n = red + blue;
        m.seed = 1000 + k * 7919; m.luck = form0 ? luck_for(n) : 77 + k * 31; m.players = n; m.teams = 1;
        for (int p = 0; p < n; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p >= red; person_late[p] = 24 - 6 * (skill > 0 ? skill : 0); lapse[p] = 0; seen_hits[p] = -1; }
        game_volley.start(mem, &m);
        Volley *g = (Volley *)mem;
        int was_hits = 0, was_rallies = 0, start_tick = 0, rally_touches = 0;
        int pend = -1, pend_side = 0; // a ball going over to a CPU side: its kind (0 normal, 1 spike, 2 smash or power serve), returned?
        while (!m.over && m.tick < 60 * 600) {
            for (int p = 0; p < n; p++) {
                int b, human = skill >= 0 && (m.team[p] == 0 || both); // BOTH=1: people on both sides (blue too)
                if (!human) b = game_volley.cpu(mem, &m, p);
                else {
                    if (seen_hits[p] != g->hits + g->rallies * 1000) { // a new touch: a new little error
                        seen_hits[p] = g->hits + g->rallies * 1000; int e = 16 - 5 * skill;
                        person_ex[p] = roll(2 * e + 1) - e; person_ed[p] = roll(2 * e + 1) - e; person_timed[p] = roll(100) < 25 + 25 * skill;
                        person_off[p] = (3 + roll(8)) * (roll(2) ? 1 : -1); person_err[p] = roll(2 * (14 - 4 * skill) + 1) - (14 - 4 * skill);
                        person_early[p] = 2 + roll(12 - 2 * skill); person_tap[p] = roll(2); // a swing pressed 2 to 13 frames before the ball comes (beginner; good: 2 to 9): over 10 it misses
                    }
                    if (lapse[p]) { lapse[p]--; b = 0; } else { if (!roll(400 + skill * 400)) lapse[p] = 20 + roll(30); b = person(g, &m, p, skill); }
                    // a person sees their screen lag frames before the game: they press as if it were now, it arrives lag frames later
                }
                sent[m.tick & 63][p] = b;
                int now_lag = lag;
                if (steps_n && human) { // LAGSTEP (0154 fixer): the delay moves between the steps every LAGEVERY frames, as a real link's does (lagstudy: about every 2 minutes between 4 and 6)
                    now_lag = steps[(m.tick / every) % steps_n];
                    int was = m.tick ? steps[((m.tick - 1) / every) % steps_n] : now_lag;
                    b = m.tick >= now_lag ? sent[(m.tick - now_lag) & 63][p] : 0;
                    for (int k = now_lag + 1; k < was && m.tick >= k; k++) b |= sent[(m.tick - k) & 63][p]; // shorter now: the frames skipped come too, never lost
                } else if (human && lag) b = m.tick >= lag ? sent[(m.tick - lag) & 63][p] : 0;
                m.pressed[p] = b & ~m.held[p]; m.held[p] = b; m.lag[p] = human ? now_lag : 0;
            }
            for (int p = 0; p < n; p++) if (!(skill >= 0 && (m.team[p] == 0 || both)) && m.pressed[p] & BTN_B && !g->s[p].jump && g->phase != SERVE) { // why a CPU jumps (judged before the step, as cpu() saw it)
                int th = threat(g, &m, !g->side[p]);
                jwhy[p] = th >= 0 && luck(&m, p, 14, g->hits + g->rallies * 64) < CPUBLOCK ? 0 : g->on == g->side[p] ? 1 : 2;
                bjumps += jwhy[p] == 0;
            }
            int b_on = g->on, b_touches = g->touches, b_phase = g->phase, b_fast = g->fast, b_x = g->b.x, b_fly = g->flying, b_word = g->word;
            for (int p = 0; p < n; p++) was_sw[p] = g->s[p].swing;
            game_volley.step(mem, &m); m.tick++;
            for (int p = 0; p < n; p++) { stood[(m.tick - 1) & 63][p][0] = g->s[p].x; stood[(m.tick - 1) & 63][p][1] = g->s[p].d; }
            if (seg != g->hits || (b_phase == SERVE && g->phase == RALLY)) { seg = g->hits; for (int p = 0; p < n; p++) { rf0[p] = rf1[p] = -1; swn[p] = 0; } } // a new touch or point: start over
            for (int p = 0; p < n && g->phase == RALLY; p++) {
                if (in_reach(g, &g->s[p], &g->b) && may_touch(g, &m, p, m.tick - 1)) { if (rf0[p] < 0) rf0[p] = m.tick - 1; rf1[p] = m.tick - 1; }
                if (g->s[p].swing > REST && g->s[p].swing > was_sw[p] && swn[p] < 8) sws[p][swn[p]++] = m.tick - 1 - (SWING + REST - g->s[p].swing); // when it was pressed
            }
            if (b_fly && g->phase == RALLY && (b_x < NET * ONE) != (g->b.x < NET * ONE)) { int i = b_word == W_SMASH; netz_n[i]++; netz[i] += g->b.z / ONE; netz_lo[i] += g->b.z / ONE <= 40; } // how high a spike crosses the net (a blocker's hands reach about 34 + 19 px)
            if ((g->word == W_SPIKE || g->word == W_SMASH || g->word == W_ACE) && g->wt == m.tick - 1) { // how fast (0167): pixels across a frame until it comes down
                int when = 0, i = g->word == W_SPIKE ? 0 : g->word == W_SMASH ? 1 : 2; Ball l = land(&g->b, &when);
                spd_n[i]++; spd_f[i] += when; spd_px[i] += isqrt(dist2(l.x - g->b.x, l.d - g->b.d) * 9 / 16) / ONE; // dist2 counts depth 4/3: back to plain pixels, about
            }
            if (g->word == W_BLOCK && g->wt == m.tick - 1) { blocks++; if (skill >= 0 && m.team[g->wp] == 1 && !both) pblk[jwhy[g->wp]]++; }
            if ((g->word == W_SPIKE || g->word == W_SMASH) && g->wt == m.tick - 1 && skill >= 0) { if (m.team[g->wp] == 0) { pspk++; psmash += g->word == W_SMASH; } else cpu_spk++; }
            if ((g->word == W_SPIKE || g->word == W_SMASH) && g->wt == m.tick - 1) spikes_all++;
            if (g->hits != was_hits && g->last >= 0 && skill >= 0 && m.team[g->last] == 0) { int w = g->word; ptouch[w == W_SPIKE ? 1 : w == W_SMASH ? 2 : g->s[g->last].jump > 0 ? 3 : 0]++; } // WHY=1: the people's touches
            if (g->hits != was_hits && g->last >= 0) { // a touch (not the reset of a new point, where nobody touched it yet)
                int p = g->last, w = g->word, cpu_side = !(skill >= 0 && m.team[p] == 0);
                rally_touches++;
                if (pend >= 0 && g->side[p] == pend_side) { if (pend_people) pin_ok[pend]++; else in_ok[pend]++; aimed_ok += pend_aimed; pend = -1; }
                int nth = (b_on == g->side[p] ? b_touches : 0) + 1;
                if (cpu_side && nth == 3 && w != W_SPIKE && w != W_SMASH) third++;
                if (cpu_side && (w == W_SPIKE || w == W_SMASH)) { if (nth == 3) { third++; third_spike++; third_smash += w == W_SMASH; } else early_spikes++; }
                if (g->touches == 3 || w == W_SPIKE || w == W_SMASH) { // over: to the other side
                    int kind = w == W_SMASH ? 2 : w == W_SPIKE ? 1 : 0, other = !g->side[p];
                    int cpus = 1; for (int q = 0; q < n; q++) if (g->side[q] == other && skill >= 0 && m.team[q] == 0) cpus = 0;
                    Ball l = land(&g->b, NULL);
                    if (!outside(&l, 0)) { pend = kind; pend_side = other; pend_people = !cpus; if (cpus) in_n[kind]++; else pin_n[kind]++;
                        pend_aimed = kind && cpus && skill >= 0 && g->s[p].jump >= 16; aimed_n += pend_aimed; } else pend = -1; // a person's spike with the crosshair up 16 frames or more
                }
                was_hits = g->hits;
            }
            if (b_phase == SERVE && g->phase == RALLY) { // a serve
                start_tick = m.tick; rally_touches = 1;
                int kind = g->fast == 2 ? 2 : 0, other = !g->serving;
                int cpus = 1; for (int q = 0; q < n; q++) if (g->side[q] == other && skill >= 0 && m.team[q] == 0) cpus = 0;
                pend = kind; pend_side = other; pend_people = !cpus; pend_aimed = 0; if (cpus) in_n[kind]++; else pin_n[kind]++;
            }
            if (g->rallies != was_rallies && skill >= 0 && g->winner == 1 && g->word != W_OUT && !ours(1, g->lx)) { // it fell on the people's side: 0 nobody in reach, 1 in reach but no swing, 2 swung too early, 3 too late, 4 a swing that covered it
                int c = 0;
                for (int p = 0; p < n; p++) if (m.team[p] == 0 && rf0[p] >= 0) { int k = 1; for (int i = 0; i < swn[p]; i++) { int a = sws[p][i]; int kk = a + SWING - 1 < rf0[p] ? 2 : a > rf1[p] ? 3 : 4; if (kk > k) k = kk; } if (k > c) c = k; }
                why[c]++; why[5] += b_fast > 0;
            }
            if (g->rallies != was_rallies && skill >= 0 && g->winner == 1) { lost_n++; // why people lost the point: 0 out by them, 1 landed on them after a plain ball, 2 spike, 3 smash/power, 4 net/fell on their own side
                int lt = g->last >= 0 ? g->side[g->last] : -1;
                lost_kind[g->word == W_OUT && lt == 0 ? 0 : lt == 0 ? 4 : b_fast == 2 ? 3 : b_fast == 1 ? 2 : 1]++; if (lt == 0) own_after[b_touches < 4 ? b_touches : 3]++; }
            if (g->rallies != was_rallies && skill >= 0 && g->winner == 0) { int lt = g->last >= 0 ? g->side[g->last] : -1; won_kind[g->word == W_OUT && lt == 1 ? 0 : lt == 1 ? 4 : b_fast == 2 ? 3 : b_fast == 1 ? 2 : 1]++; }
            if (g->rallies != was_rallies) { points++; touches += rally_touches; point_frames += m.tick - start_tick; long_points += m.tick - start_tick > 12 * 60; pend = -1; was_rallies = g->rallies; }
        }
        if (!m.over) unfinished++;
        ticks += m.tick; pts[0] += g->pts[0]; pts[1] += g->pts[1]; wins[g->pts[1] > g->pts[0]]++;
    }
    printf("%d v %d, %s, %d games%s: red (%s) wins %.0f%%, red's share of points %.1f%%\n", red, blue, skill < 0 ? "CPUs" : skill == 0 ? "beginner people" : skill == 1 ? "normal people" : "good people",
           games_n, lag ? " LAG" : "", skill < 0 ? "CPUs" : "people", 100.0 * wins[0] / games_n, 100.0 * pts[0] / (pts[0] + pts[1]));
    printf("  game %.0f s, point %.1f s (%.1f%% over 12 s), %.1f touches a point%s\n", ticks / 60.0 / games_n, point_frames / 60.0 / (points ? points : 1), 100.0 * long_points / (points ? points : 1), (double)touches / (points ? points : 1), unfinished ? ", SOME NEVER END" : "");
    printf("  CPUs return: normal %.0f%% (%ld), spikes %.0f%% (%ld), smashes and power serves %.0f%% (%ld)\n", 100.0 * in_ok[0] / (in_n[0] ? in_n[0] : 1), in_n[0], 100.0 * in_ok[1] / (in_n[1] ? in_n[1] : 1), in_n[1], 100.0 * in_ok[2] / (in_n[2] ? in_n[2] : 1), in_n[2]);
    printf("  CPU 3rd touches: %ld, spiked %.0f%%, of those smashes %.0f%%; CPU spikes on the 1st or 2nd touch: %ld\n", third, 100.0 * third_spike / (third ? third : 1), 100.0 * third_smash / (third_spike ? third_spike : 1), early_spikes);
    if (skill >= 0) printf("  people return: normal %.0f%% (%ld), spikes %.0f%% (%ld), smashes and power serves %.0f%% (%ld)\n", 100.0 * pin_ok[0] / (pin_n[0] ? pin_n[0] : 1), pin_n[0], 100.0 * pin_ok[1] / (pin_n[1] ? pin_n[1] : 1), pin_n[1], 100.0 * pin_ok[2] / (pin_n[2] ? pin_n[2] : 1), pin_n[2]);
    if (lost_n) printf("  people lost points: out %ld, plain ball landed %ld, spike %ld, smash/power %ld, on their own side %ld\n", lost_kind[0], lost_kind[1], lost_kind[2], lost_kind[3], lost_kind[4]);
    if (skill >= 0) printf("  people won points: CPU out %ld, plain ball landed %ld, spike %ld, smash/power %ld, CPU's own side %ld\n", won_kind[0], won_kind[1], won_kind[2], won_kind[3], won_kind[4]);
    if (skill >= 0) printf("  people's own-side losses after their touch 1: %ld, 2: %ld, 3: %ld\n", own_after[1], own_after[2], own_after[3]);
    if (skill >= 0) printf("  CPUs return the people's spikes made 16 or more frames into the jump (the crosshair seen a while): %.0f%% (%ld)%s\n", 100.0 * aimed_ok / (aimed_n ? aimed_n : 1), aimed_n, getenv("SWITCH") ? ", with a late switch (the last 12 frames)" : "");
    if (getenv("WHY")) printf("  the people's touches: on the snow %ld, spikes %ld, smashes %ld, in the air but no spike %ld\n", ptouch[0], ptouch[1], ptouch[2], ptouch[3]);
    if (getenv("WHY")) printf("  balls that fell on the people's side: nobody in reach %ld, in reach but no swing %ld, swung too early %ld, too late %ld, a swing covered it %ld (fast balls %ld)\n", why[0], why[1], why[2], why[3], why[4], why[5]);
    printf("  spikes %ld, blocks %ld (%.1f%% of spikes)\n", spikes_all, blocks, 100.0 * blocks / (spikes_all ? spikes_all : 1));
    if (skill >= 0) printf("  people's spikes %ld (smashes %ld): CPUs blocked %.1f%% (%ld by a block plan, %ld in the air for their own spike, %ld else; %ld block jumps); CPU spikes %ld (%.2f a point)\n", pspk, psmash, 100.0 * (pblk[0] + pblk[1] + pblk[2]) / (pspk ? pspk : 1), pblk[0], pblk[1], pblk[2], bjumps, cpu_spk, (double)cpu_spk / (points ? points : 1));
    for (int i = 0; i < 3; i++) if (spd_n[i]) printf("  %s: %ld, %.1f frames in the air, %.2f px a frame\n", i == 0 ? "spikes" : i == 1 ? "smashes" : "power serves", spd_n[i], (double)spd_f[i] / spd_n[i], (double)spd_px[i] / spd_f[i]);
    for (int i = 0; i < 2; i++) if (netz_n[i]) printf("  %s cross the net %.1f px high on average, %.0f%% at 40 px or lower\n", i ? "smashes" : "spikes", (double)netz[i] / netz_n[i], 100.0 * netz_lo[i] / netz_n[i]);
    (void)cpu_smash_in;
}
