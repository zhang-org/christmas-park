// Ping Pong connection study (0152; not part of the game). Included at the end of test.c when built by pongstudy.sh: `test pongstudy`.
// Two simulated Miyoos play 1 v 1 Ping Pong over Direct-like links (a Miyoo host, packets through Cloudflare's relay: a's leg + b's leg)
// or Server-like links (a Park server in a data centre, both Miyoos are joiners). Each "person" plays with the game's own CPU logic,
// fed from what their own screen shows (net.live), so a wrong guess makes them react to it, like a person would.
// Measured on every person's Miyoo, only while Ping Pong is being played:
//   rollbacks a second, frames replayed per rollback (average, 95%, most), the guess window (frames of the other person's buttons guessed),
//   the ball's visible correction on a rollback frame (pixels the drawn ball jumped compared with what the screen would have shown without the new buttons),
//   the other paddle's correction, "looked like a miss, then returned" (the screen showed the ball behind the receiver or a point, the certain game had the return),
//   points shown that never happened, returns shown that never happened, input delay (Net.delay) and Match.lag, frames the Miyoo stood still (stalls).
// And once per run, from the certain game: returns hit while the ball was already behind the paddle line ("came back from behind", the m->lag look).
// SHOWN: the same, of what games/pingpong.c's drawing really shows (shown(): smoothing and the pin), next to the game's own positions (what version 26 drew):
//   ball jumps (the drawn ball's speed changes by 6 px or more in one frame, not at a hit, bounce or point), the other player jumping (moves 6 px more than
//   walking in a frame), and the ball shown over 4 px behind a receiver who then returns it.
#include <math.h>
void pp_probe(const void *state, int32_t *o, int me);
enum { S_STAGE, S_PHASE, S_HITTER, S_HITS, S_SCORE, S_BX, S_BZ, S_BH, S_P0X, S_P1X, S_DZ, S_BOUNCES, S_LATE, S_LAG0, S_LAG1, S_CHARGING, S_TICK, S_HOLD, S_SHOT, S_WINNER,
       S_DX, S_DZZ, S_DH, S_D0X, S_D1X, S_DDZ, S_JRAW, S_JDRAWN, SN }; // S_D*: as drawn (shown())
#define SRING 8192
typedef struct { int f, room_phase; int32_t v[SN]; } Snap;
static Snap s_truth[SRING], s_drawn[DEVS][SRING];
typedef struct {
    double frames, rb, replayed, deep[64], delay, lag, stand, stalled, window, win[64];
    double corr_n, corr_sum, c2, c6, c12, corr_max, pad6, pad_max, sm6, sm_max; // ball corrections on rollback frames (pixels), paddle, after smoothing
    double sb_frames, sb_events, sb_pinned, sb_max, smp6, ghost, ghost_power, ghost_plain, ghost_frames, ghost_far, fake_point, fake_return, compared;
    double rb_drawn6, rb_drawn_max, rb_pad_drawn6, raw_ball6, shown_ball6, raw_pad6, shown_pad6, shown_max, raw_bmax, shown_sb_frames, shown_sb_events; // the real drawing (see the top)
} Study;
static Study st[DEVS];
static uint32_t t_hash[SRING], j_hash[DEVS][SRING]; static int j_hf[DEVS][SRING], t_hf[SRING]; static long hash_checks, hash_wrong;
static uint32_t fnv(const Room *r) { const uint8_t *b = (const uint8_t *)r; uint32_t h = 2166136261u; for (unsigned i = 0; i < sizeof *r; i++) h = (h ^ b[i]) * 16777619u; return h; }
static double study_changes;
static double t_hits, t_behind, t_behind_lag, t_behind_power, t_points, t_seconds;

static void snap_as(Snap *s, const Room *r, int f, int me) { // me: who draws it (-2: nobody, the drawing's memory isn't touched)
    s->f = f; s->room_phase = r->phase;
    if (r->phase == PLAY) pp_probe(r->state, s->v, me); else memset(s->v, 0, sizeof s->v);
}
static void snap(Snap *s, const Room *r, int f) { snap_as(s, r, f, -2); }
static int ok_snap(const Snap *s, int f) { return s->f == f && s->room_phase == PLAY && s->v[S_STAGE] == 2 /* MATCHES */; }
static int32_t d3(const int32_t *a, const int32_t *b) { int32_t x = abs(a[S_BX] - b[S_BX]), z = abs(a[S_BZ] - b[S_BZ]), h = abs(a[S_BH] - b[S_BH]); int32_t m = x > z ? x : z; return m > h ? m : h; }

static void compare(int i, int k, Study *e) { // drawn frame k on device i, against the certain game's frame k
    static int last_key[DEVS];
    const Snap *D = &s_drawn[i][k % SRING], *T = &s_truth[k % SRING];
    if (!ok_snap(D, k) || !ok_snap(T, k)) return;
    e->compared++;
    const int32_t *d = D->v, *t = T->v;
    // looked like a miss: the screen shows the receiver's ball behind them (or a point), the certain game already has their return in the same rally
    int same_rally = d[S_SCORE] == t[S_SCORE] || (d[S_PHASE] == 2 /* POINT */ && d[S_SCORE] == t[S_SCORE] + 1);
    int behind = d[S_PHASE] == 1 /* RALLY */ && d[S_HITS] && d[S_BOUNCES] >= 1 && d[S_DZ] > 4 * 65536 && !d[S_HOLD];
    int shown_point = d[S_PHASE] == 2 && d[S_SCORE] == t[S_SCORE] + 1 && t[S_PHASE] == 1;
    if (same_rally && (behind || shown_point) && t[S_HITS] > d[S_HITS] && t[S_HITTER] != d[S_HITTER]) {
        int key = t[S_SCORE] * 1000 + d[S_HITS] + 1;
        e->ghost_frames++;
        if (d[S_DZ] > 12 * 65536 || shown_point) e->ghost_far += key != last_key[i];
        if (key != last_key[i]) { e->ghost++; if (t[S_SHOT] == 1 || t[S_SHOT] == 2) e->ghost_power++; else e->ghost_plain++; }
        last_key[i] = key;
    }
    { // shown behind, then returned: whatever the reason (a guess, or the button delay), on this screen the ball is over 4 px behind the receiver, and the receiver returns it
        static int last_sb[DEVS];
        const Snap *L = &s_truth[(k + 30) % SRING];
        if (d[S_PHASE] == 1 && d[S_HITS] && d[S_BOUNCES] >= 1 && d[S_DZ] > 4 * 65536 && !d[S_HOLD] && ok_snap(L, k + 30) && L->v[S_SCORE] == d[S_SCORE] && L->v[S_HITS] > d[S_HITS]) {
            int key = d[S_SCORE] * 1000 + d[S_HITS] + 1, rec = !d[S_HITTER];
            e->sb_frames++; if (d[S_DZ] / 65536.0 > e->sb_max) e->sb_max = d[S_DZ] / 65536.0;
            if (!(d[S_CHARGING] >> rec & 1)) e->sb_pinned++; // a drawing that keeps the ball at the paddle of someone holding A or B would still show these
            if (key != last_sb[i]) e->sb_events++;
            last_sb[i] = key;
        }
    }
    { // the same, as drawn (the pin)
        static int last_sb2[DEVS];
        const Snap *L = &s_truth[(k + 30) % SRING];
        if (d[S_PHASE] == 1 && d[S_HITS] && d[S_BOUNCES] >= 1 && d[S_DDZ] > 4 * 65536 && !d[S_HOLD] && ok_snap(L, k + 30) && L->v[S_SCORE] == d[S_SCORE] && L->v[S_HITS] > d[S_HITS]) {
            int key = d[S_SCORE] * 1000 + d[S_HITS] + 1;
            e->shown_sb_frames++;
            if (key != last_sb2[i]) e->shown_sb_events++;
            last_sb2[i] = key;
        }
    } // a real point shown a frame early: fine
    if (d[S_PHASE] == 2 && t[S_PHASE] == 1 && d[S_SCORE] == t[S_SCORE] + 1) e->fake_point++; // frames showing a point the certain game doesn't have (yet)
    if (d[S_SCORE] == t[S_SCORE] && d[S_HITS] > t[S_HITS] && t[S_PHASE] == 2) e->fake_return++; // frames showing a return; the certain game has the point
}

static void pongstudy_run(int server, Leg a, Leg b, int seconds) {
    static Room shadow[DEVS];
    int n = 2 + server, cmp[DEVS] = { 0 }, mirror_f = 0;
    static Room mirror;
    in_air = now_ms = bytes = packets = 0; memset(stall_until, 0, sizeof stall_until);
    memset(net, 0, sizeof net); memset(hand, 0, sizeof hand); memset(s_truth, 0, sizeof s_truth); memset(s_drawn, 0, sizeof s_drawn);
    for (int i = 0; i < DEVS; i++) { ids[i] = owner[i] = i; leg[i] = i == n - 1 ? b : a; }
    if (server) leg[0] = (Leg){ 1, 1, 0, 0, 0 }; // the data centre itself
    per_leg = 1;
    server_room = server; host_up(0); server_room = 0; net[0].patient = 1;
    mirror = net[0].base; memset(j_hf, -1, sizeof j_hf); memset(t_hf, -1, sizeof t_hf);
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        legs_tick();
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000);
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < i * 400) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i);
            int bt = human(i, frame), lead = me->status == NET_ON && me->seat == 0;
            if (me->status == NET_ON && me->live.phase == LOBBY) bt = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= n - server ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : bt & BTN_A : 0;
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && me->seat >= 0 && me->live.seat[me->seat].locked) bt = 0;
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) bt = frame & 16 ? BTN_A : 0;
            int playing = me->status == NET_ON && me->seat >= 0 && me->live.phase == PLAY;
            static int prev_bt[DEVS]; static long changes, change_frames;
            if (playing) { // a person who plays from their own screen, and knows what their own thumb holds (not the delayed m->held)
                static Match m; m = me->live.m; m.held[me->seat] = prev_bt[i];
                bt = games[0]->cpu(me->live.state, &m, me->seat);
                changes += bt != prev_bt[i]; change_frames++; study_changes = changes * 60.0 / change_frames;
            }
            prev_bt[i] = bt;
            if (getenv("STUDY_FASTER") && playing) {} // (room for a faster player)
            int old_lf = me->livef, old_rb = me->rollbacks, old_rp = me->replayed, old_bf = me->basef;
            Row old_used = { 0 };
            if (playing && me->livef > 0) { shadow[i] = me->live; old_used = me->used[(me->livef - 1) & (HISTORY - 1)]; }
            net_tick(me, bt);
            if (i >= server && me->status == NET_ON && me->basef != old_bf && (me->basef & 7) == 0) { j_hash[i][me->basef % SRING] = fnv(&me->base); j_hf[i][me->basef % SRING] = me->basef; }
            if (!playing || me->live.phase != PLAY || me->seat < 0) continue;
            Study *e = &st[i];
            int s = me->seat, o = -1;
            for (int p = 0; p < MAXP; p++) if (p != s && me->live.seat[p].on && !me->live.seat[p].cpu) o = p;
            e->frames++; e->delay += me->delay; e->lag += me->live.m.lag[s]; e->stalled += me->stalled || me->lost;
            e->stand += me->livef == old_lf;
            if (me->rollbacks > old_rb) { e->rb++; e->replayed += me->replayed - old_rp; e->deep[clampi(me->replayed - old_rp, 0, 63)]++; }
            if (o >= 0) { // the guess window: frames of the other person's buttons that are guesses on this screen
                int k = me->livef - 1;
                while (k > me->final && !(me->rows[k & (HISTORY - 1)].known >> o & 1)) k--;
                int w = me->livef - 1 - k; e->window += w; e->win[clampi(w, 0, 63)]++;
            }
            Snap now, was_drawn; was_drawn.f = -1;
            if (me->livef == old_lf + 1 && me->rollbacks > old_rb && shadow[i].phase == PLAY && old_lf > 0) { // what the screen would draw without the new buttons
                static Room sh; sh = shadow[i];
                Row r = old_used; r.known = 0; r.in[s] = me->rows[old_lf & (HISTORY - 1)].in[s];
                room_step(&sh, &r);
                snap_as(&was_drawn, &sh, me->livef, s + 100);
            }
            snap_as(&now, &me->live, me->livef, s);
            if (ok_snap(&was_drawn, me->livef) && ok_snap(&now, me->livef) && was_drawn.v[S_SCORE] == now.v[S_SCORE]) { // the drawn ball and other player on a rollback frame, like the game's below
                const int32_t *a = was_drawn.v, *b = now.v;
                int32_t m3 = 0; for (int ax = 0; ax < 3; ax++) { int32_t dd = abs(a[S_DX + ax] - b[S_DX + ax]); if (dd > m3) m3 = dd; }
                double c = m3 / 65536.0; e->rb_drawn6 += c >= 6;
                if (c > e->rb_drawn_max) e->rb_drawn_max = c;
                if (o >= 0) e->rb_pad_drawn6 += abs(a[s ? S_D0X : S_D1X] - b[s ? S_D0X : S_D1X]) / 65536.0 >= 6;
            }
            if (s_drawn[i][me->livef % SRING].f != me->livef) s_drawn[i][me->livef % SRING] = now;
            // the visible correction: what this screen would show now without the new buttons (the old guess one frame on) against what it shows
            if (me->livef == old_lf + 1 && me->rollbacks > old_rb && shadow[i].phase == PLAY && old_lf > 0) {
                Row r = old_used; r.known = 0;
                r.in[s] = me->rows[old_lf & (HISTORY - 1)].in[s];
                room_step(&shadow[i], &r);
                Snap was; snap(&was, &shadow[i], me->livef);
                if (ok_snap(&was, me->livef) && ok_snap(&now, me->livef) && was.v[S_SCORE] == now.v[S_SCORE]) {
                    double c = d3(was.v, now.v) / 65536.0, pad = o >= 0 ? abs(was.v[s ? S_P0X : S_P1X] - now.v[s ? S_P0X : S_P1X]) / 65536.0 : 0;
                    // which paddle is the other's: table 0 has the two people, side 0 is the lower seat
                    e->corr_n++; e->corr_sum += c; e->c2 += c >= 2; e->c6 += c >= 6; e->c12 += c >= 12; if (c > e->corr_max) e->corr_max = c;
                    e->pad6 += pad >= 6; if (pad > e->pad_max) e->pad_max = pad;
                }
            }
            { // jumps on the screen: the game's own positions (version 26's drawing) and the drawn ones (shown())
                static Snap p1[DEVS], p2[DEVS];
                if (ok_snap(&now, me->livef) && now.v[S_JRAW] >= 0) { // the ball: shown() compares it with the frame before flown on (not at a hit, a serve or a point)
                    double r = now.v[S_JRAW] / 65536.0, w = now.v[S_JDRAWN] / 65536.0;
                    e->raw_ball6 += r >= 6; e->shown_ball6 += w >= 6; if (r > e->raw_bmax) e->raw_bmax = r; if (w > e->shown_max) e->shown_max = w;
                }
                if (ok_snap(&now, me->livef) && ok_snap(&p1[i], me->livef - 1)) {
                    const int32_t *a = now.v, *b = p1[i].v;
                    if (o >= 0 && a[S_PHASE] == b[S_PHASE] && a[S_SCORE] == b[S_SCORE]) {
                        int oi = s ? S_P0X : S_P1X, wi = s ? S_D0X : S_D1X; // table 0: side 0 is the lower seat
                        e->raw_pad6 += fabs((double)(a[oi] - b[oi])) / 65536.0 - 1.9 >= 6;
                        e->shown_pad6 += fabs((double)(a[wi] - b[wi])) / 65536.0 - 1.9 >= 6;
                    }
                }
                p2[i] = p1[i]; p1[i] = now;
            }
        }
        // the certain game, frame by frame (the room starter's or server's certain rows)
        const Net *h = &net[0];
        while (mirror_f <= h->final) {
            Row r = h->rows[mirror_f & (HISTORY - 1)];
            r.known = 0; for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0;
            Snap before = s_truth[mirror_f % SRING];
            room_step(&mirror, &r);
            mirror_f++;
            Snap *T = &s_truth[mirror_f % SRING]; snap(T, &mirror, mirror_f);
            if ((mirror_f & 7) == 0) { t_hash[mirror_f % SRING] = fnv(&mirror); t_hf[mirror_f % SRING] = mirror_f; }
            if (ok_snap(T, mirror_f)) {
                t_seconds += 1 / 60.0;
                if (ok_snap(&before, mirror_f - 1) && T->v[S_SCORE] == before.v[S_SCORE] && T->v[S_HITS] > before.v[S_HITS] && before.v[S_HITS] && T->v[S_SHOT] != 3) {
                    t_hits++;
                    if (before.v[S_DZ] > 4 * 65536) { t_behind++; if (T->v[S_SHOT] == 1 || T->v[S_SHOT] == 2) t_behind_power++; if (T->v[T->v[S_HITTER] ? S_LAG1 : S_LAG0]) t_behind_lag++; }
                }
                if (ok_snap(&before, mirror_f - 1) && T->v[S_SCORE] > before.v[S_SCORE]) t_points++;
            }
        }
        for (int i = server; i < n; i++) while (cmp[i] + 90 <= mirror_f) {
            int k = cmp[i]++; if (k > 0) compare(i, k, &st[i]);
            if ((k & 7) == 0 && j_hf[i][k % SRING] == k && t_hf[k % SRING] == k) { hash_checks++; hash_wrong += j_hash[i][k % SRING] != t_hash[k % SRING]; }
        }
    }
    per_leg = 0;
    for (int i = 0; i < in_air; i++) free(air[i].data);
}

static void pongstudy_case(const char *name, int server, Leg a, Leg b) {
    hash_checks = hash_wrong = 0;
    static const int seeds[] = { 12345, 777, 4242, 99 };
    int seconds = getenv("STUDY_SECONDS") ? atoi(getenv("STUDY_SECONDS")) : 150;
    Study all = { 0 };
    t_hits = t_behind = t_behind_lag = t_behind_power = t_points = t_seconds = 0;
    for (int k = 0; k < 4; k++) {
        dice = seeds[k]; memset(st, 0, sizeof st);
        pongstudy_run(server, a, b, seconds);
        for (int i = server; i < 2 + server; i++) { double *x = (double *)&all, *y = (double *)&st[i]; double cm = all.corr_max, pm = all.pad_max, sm = all.sm_max; for (unsigned j = 0; j < sizeof(Study) / sizeof(double); j++) x[j] += y[j]; all.corr_max = fmax(cm, st[i].corr_max); all.pad_max = fmax(pm, st[i].pad_max); all.sm_max = fmax(sm, st[i].sm_max); }
    }
    Study *e = &all;
    double mins = e->frames / 60 / 60, rs = 0, p95 = 0, most = 0, w95 = 0;
    for (int k = 0; k < 64; k++) { rs += e->deep[k]; if (e->deep[k]) most = k; }
    for (double sum = 0; p95 < 63 && (sum += e->deep[(int)p95]) < rs * 0.95; p95++) {}
    double wn = 0; for (int k = 0; k < 64; k++) wn += e->win[k];
    for (double sum = 0; w95 < 63 && (sum += e->win[(int)w95]) < wn * 0.95; w95++) {}
    printf("| %s | %.1f | %.2f (%.0f ms) | %.1f | %.1f | %.0f / %.0f | %.1f / %.0f | %.1f%% | %.2f | %.2f | %.0f | %.2f | %.0f | %.2f (%.0f%% power) | %.2f | %.1f | %.2f%% | %.2f%% | %.2f / %.1f / %.0f px / %.1f |\n",
           name, e->frames / 3600 / 8, e->delay / e->frames, e->delay / e->frames * 1000 / 60, e->rb / e->frames * 60, e->rb ? e->replayed / e->rb : 0, p95, most,
           e->window / e->frames, w95, 100 * e->corr_n / e->frames, e->c2 / mins, e->c6 / mins, e->corr_max, e->pad6 / mins, e->pad_max,
           e->ghost / mins, e->ghost ? 100 * e->ghost_power / e->ghost : 0, e->ghost_far / mins, e->compared ? e->fake_point / e->compared * 1000 : 0, 100 * e->stand / e->frames, 100 * e->stalled / e->frames, e->sb_events / mins, e->sb_frames / mins, e->sb_max, e->sb_pinned / mins);
    printf("|   SHOWN, rollback frames (a minute): ball jumps >= 6 px: game %.2f (biggest %.0f px), drawn %.2f (biggest %.0f px); other player >= 6 px: game %.2f, drawn %.2f\n",
           e->c6 / mins, e->corr_max, e->rb_drawn6 / mins, e->rb_drawn_max, e->pad6 / mins, e->rb_pad_drawn6 / mins);
    printf("|   SHOWN, every frame (a minute): ball jumps >= 6 px while flying: game %.2f (biggest %.0f px), drawn %.2f (biggest %.0f px); other player jumps >= 6 px: game %.2f, drawn %.2f; ball shown behind, then returned: game %.2f times (%.1f frames), drawn %.2f times (%.1f frames)\n",
           e->raw_ball6 / mins, e->raw_bmax, e->shown_ball6 / mins, e->shown_max, e->raw_pad6 / mins, e->shown_pad6 / mins, e->sb_events / mins, e->sb_frames / mins, e->shown_sb_events / mins, e->shown_sb_frames / mins);
    printf("|   same game on every Miyoo: %ld of %ld checks differ\n", hash_wrong, hash_checks);
    printf("|   certain game: %.0f returns, %.1f%% hit with the ball already over 4 px behind the paddle (%.1f%% of returns were power shots let go late, %.1f%% with m->lag > 0); %.1f points a minute; returns from behind %.2f a minute |\n",
           t_hits, t_hits ? 100 * t_behind / t_hits : 0, t_hits ? 100 * t_behind_power / t_hits : 0, t_hits ? 100 * t_behind_lag / t_hits : 0, t_seconds ? t_points / (t_seconds / 60) : 0, t_seconds ? t_behind / (t_seconds / 60) : 0);
}
static void pongstudy(void) {
    // one way, Miyoo to its nearest relay (Cloudflare) or to the server: ms, + up to jitter ms, lost per thousand, stalls
    Leg direct = { 12, 8, 2, 0, 0 },        // Direct, both near a Cloudflare city: A to B 24 to 40 ms one way (about 60 ms there and back)
        near40 = { 18, 6, 2, 0, 0 },        // Server, 40 to 55 ms there and back to iad
        far90 = { 40, 12, 2, 0, 0 },        // Server, 80 to 105 ms there and back to iad
        same = { 12, 8, 2, 0, 0 },          // Server with exactly Direct's legs: only the way it works differs
        hot = { 120, 60, 30, 5000, 400 };   // check.sh lagtest's phone hotspot
    const char *only = getenv("STUDY_ONLY");
    printf("| link | minutes per person | input delay, frames | rollbacks a second | frames replayed, average | 95%% / most | frames guessed, average / 95%% | rollback frames | ball jumps >= 2 px a minute | >= 6 px a minute | biggest, px | other paddle >= 6 px a minute | biggest | looked like a miss, then returned, a minute | ... ball over 12 px behind or a point shown | points shown that weren't, frames a 1000 | frames standing still | stalled | SHOWN BEHIND THEN RETURNED: times a minute / frames a minute / deepest / frames a minute if a held A or B pins the drawn ball |\n");
    printf("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    if (!only || strchr(only, 'd')) pongstudy_case("Direct (Cloudflare, 24-40 ms one way)", 0, direct, direct);
    if (!only || strchr(only, 's')) pongstudy_case("Server, same legs as Direct", 1, same, same);
    if (!only || strchr(only, 'n')) pongstudy_case("Server, 40-55 ms round trip", 1, near40, near40);
    if (!only || strchr(only, 'f')) pongstudy_case("Server, 80-105 ms round trip", 1, far90, far90);
    if (!only || strchr(only, 'h')) pongstudy_case("Direct, guest on hotspot", 0, direct, hot);
    if (!only || strchr(only, 'H')) pongstudy_case("Server 40-55, one on hotspot", 1, near40, hot);
}
