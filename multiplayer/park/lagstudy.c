// The connection study for every game (0152, "the connection for every game"; not part of the game). Included at the end of test.c when built by
// lagstudy.sh: `test lagstudy`. Simulated Miyoos play each game over Direct-like links (a Miyoo host, packets through Cloudflare's relay: a's leg + b's leg),
// Server-like links (a Park server in a data centre, every Miyoo a joiner) and a phone's hotspot. The people press like human() in test.c.
// On every person's Miyoo, only while a game is played (not paused, not in a 3-2-1 thaw), each frame:
//   own delay: Net.delay, frames your own buttons wait (Direct and Server alike)
//   rollbacks a minute; visible corrections a minute: a rollback frame whose picture differs from what the screen would have shown without the new buttons
//   (a copy of the Miyoo's Net one frame on, without the packets that came); big: 100 px or more; score: the shown score changed
//   late sounds: a sound in the corrected picture's last 12 frames that the guess didn't have (an outcome heard late); ghost sounds: the guess had it, the truth not
//   guessed: frames of the newest picture that still guess someone's buttons (average)
// lagstudy.sh prints one line a game per case: CASE|game|people|seconds played|own delay|rollbacks/min|visible/min|big/min|score/min|late sounds/min|ghost sounds/min|guessed|packets a second a person (sent by anyone)|delay changes a minute
static void no_send(void *ctx, int to, const void *d, int size) { (void)ctx; (void)to; (void)d; (void)size; }
static Net shadow[DEVS];
static int have_shadow[DEVS], last_delay[DEVS];
static uint16_t pic_a[GW * GH], pic_prev[DEVS][GW * GH];
typedef struct { double frames, rb, vis, big, score, delay, ghost, latesfx, guessed, packets, secs, changes; } Vis;
static int sfx_missing(const Room *a, const Room *b, int me) { // sounds a has (for me, in its last 12 frames) that b hasn't
    int n = 0;
    for (int i = 0; i < 16; i++) {
        const Noise *x = &a->m.noise[i];
        if (x->id <= 0 || (x->who != EVERYONE && x->who != me) || a->frame - x->tick > 12 || a->frame < x->tick) continue;
        int found = 0;
        for (int j = 0; j < 16; j++) { const Noise *y = &b->m.noise[j]; found |= y->id == x->id && abs(y->tick - x->tick) <= 5; }
        n += !found;
    }
    return n;
}
static double diag[4];
static int diffpx(const uint16_t *a, const uint16_t *b) { int n = 0; for (int i = 0; i < GW * GH; i++) n += a[i] != b[i]; return n; }
static void feelrun(int n, int game, int seconds, int srv, Vis *v) {
    in_air = now_ms = bytes = packets = 0; memset(stall_until, 0, sizeof stall_until);
    memset(net, 0, sizeof net); memset(hand, 0, sizeof hand); memset(have_shadow, 0, sizeof have_shadow);
    for (int i = 0; i < DEVS; i++) ids[i] = owner[i] = i;
    server_room = srv; host_up(game); server_room = 0; net[0].patient = 1; n += srv;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        legs_tick();
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000);
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < i * 400) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i);
            int b = human(i, frame), lead = me->status == NET_ON && me->seat == 0;
            if (me->status == NET_ON && me->live.phase == LOBBY) b = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= n - srv ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : b & BTN_A : 0;
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && me->seat >= 0 && me->live.seat[me->seat].locked) b = 0;
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0;
            int measure = me->status == NET_ON && me->live.phase == PLAY && me->seat >= 0 && !me->live.wait && !me->live.pause && have_shadow[i] && shadow[i].live.phase == PLAY;
            if (measure) { shadow[i].send = no_send; net_tick(&shadow[i], b); }
            if (getenv("TRACE") && !i && me->clock % 60 == 0) { printf("  t %d phase %d delay %d slow", now_ms / 1000, me->live.phase, me->delay); for (int p = 0; p < 6; p++) if (me->peer[p].used) printf(" %d", me->peer[p].slow); printf("\n"); }
            int rb = me->rollbacks;
            net_tick(me, b);
            if (measure && me->live.phase == PLAY && shadow[i].livef == me->livef && !me->live.wait && !me->live.pause && !me->live.thaw && !shadow[i].live.wait && !shadow[i].live.pause && !shadow[i].live.thaw) {
                v->frames++; v->delay += me->delay; v->changes += me->delay != last_delay[i];
                { int k = me->livef - 1; while (k > me->final && (me->rows[k & (HISTORY - 1)].present & ~me->rows[k & (HISTORY - 1)].known & ~(1u << me->seat))) k--; v->guessed += me->livef - 1 - k; }
                room_draw(&me->live, me->seat); memcpy(pic_a, small, sizeof pic_a);
                if (me->rollbacks > rb) {
                    v->rb++;
                    room_draw(&shadow[i].live, me->seat);
                    int d = diffpx(pic_a, small);
                    if (d) { v->vis++; v->big += d >= 100; }
                    if (memcmp(shadow[i].live.m.score, me->live.m.score, sizeof me->live.m.score)) v->score++;
                    v->ghost += sfx_missing(&shadow[i].live, &me->live, me->seat) > 0; v->latesfx += sfx_missing(&me->live, &shadow[i].live, me->seat) > 0;
                }
                memcpy(pic_prev[i], pic_a, sizeof pic_a);
            }
            if (getenv("DIAG") && i > srv && me->status == NET_ON && me->live.phase == PLAY) { diag[0] += me->livef - net[0].livef; diag[1] += me->filled - net[0].filled; diag[2] += me->filled > net[0].filled; diag[3]++; }
            shadow[i] = *me; have_shadow[i] = 1; last_delay[i] = me->delay;
        }
    }
    if (getenv("DIAG")) printf("  end: room phase %d, people %d, delay %d, statuses %d %d %d\n", net[0].live.phase, humans(&net[0].live), net[0].delay, net[1].status, net[2].status, net[3].status);
    v->packets += packets; v->secs += seconds * (double)(n - srv);
    for (int i = 0; i < in_air; i++) free(air[i].data);
}
static void lagstudy(void) {
    const char *only = getenv("GAMES"), *cases = getenv("CASES") ? getenv("CASES") : "D2 D4 S2 S4 S6 H2 HS";
    int secs = getenv("SECS") ? atoi(getenv("SECS")) : 60, nseeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 3;
    Leg direct = { 15, 7, 5, 0, 0 }, slow = { 45, 10, 5, 0, 0 }, near = { 2, 4, 2, 0, 0 }, pong = { 12, 8, 2, 0, 0 }, hot = { 120, 60, 30, 5000, 400 }, dc = { 8, 2, 0, 0, 0 }, adam = { 10, 4, 2, 0, 0 }, charly = { 35, 12, 2, 0, 0 }; // one way to the relay or server: ms, + up to ms, lost per thousand, stalls
    char c[8]; const char *p = cases; int len;
    while (sscanf(p, "%7s%n", c, &len) == 1) {
        p += len;
        const char *k = c + (c[0] == 'F' || c[0] == 'L' || c[0] == 'P' || c[0] == 'A'); // A: Adam and Charly (0154): the first person 10 + up to 4 ms a leg (East Coast, by the server in Virginia), everyone else 35 + up to 12 ms (California) // P: pongstudy.sh's legs (Direct 12 + up to 8 ms a leg, the server 1 ms from its data centre) // F: the last person is far away (a steady but slower leg). L: everyone on one Wi-Fi (LAN or Nearby)
        int ac = c[0] == 'A', lan = c[0] == 'L', ps = c[0] == 'P', far = c[0] == 'F', srv = k[0] == 'S' || (k[0] == 'H' && k[1] == 'S'), hs = k[0] == 'H', n = hs ? 2 : atoi(k + 1);
        if (hs ? strcmp(k, "H2") && strcmp(k, "HS") : (k[0] != 'D' && k[0] != 'S') || n < 2 || n > MAXP) { printf("%s: not a case (see lagstudy.sh)\n", c); continue; }
        for (int g = 0; g < game_count; g++) {
            if (only && !strstr(only, games[g]->name)) continue;
            int np = n > games[g]->max ? games[g]->max : n;
            if (n > 4 && np <= 4) continue; // more than 4 only where the game takes them
            Vis v = { 0 };
            static const int seeds[] = { 12345, 777, 4242, 99, 31337 };
            for (int s = 0; s < nseeds; s++) {
                dice = seeds[s]; per_leg = 1;
                for (int i = 0; i < DEVS; i++) leg[i] = hs && i == np - 1 + srv ? hot : far && i == np - 1 + srv ? slow : lan ? near : ps ? pong : ac ? (i == srv ? adam : charly) : direct;
                if (srv) leg[0] = ps || ac ? (Leg){ 1, 1, 0, 0, 0 } : dc;
                feelrun(np, g, secs, srv, &v);
            }
            per_leg = 0;
            if (getenv("DIAG")) { printf("  guests: live - room's live %.2f, filled - room's filled %.2f, ahead of the room's rows %.0f%%\n", diag[0] / (diag[3] + !diag[3]), diag[1] / (diag[3] + !diag[3]), 100 * diag[2] / (diag[3] + !diag[3])); memset(diag, 0, sizeof diag); }
            double f = v.frames ? v.frames : 1, min = f / 3600;
            printf("%s|%s|%d|%.0f|%.2f|%.1f|%.1f|%.1f|%.2f|%.2f|%.2f|%.2f|%.0f|%.2f\n", c, games[g]->name, np, v.frames / 60, v.delay / f, v.rb / min, v.vis / min, v.big / min, v.score / min, v.latesfx / min, v.ghost / min, v.guessed / f, v.packets / v.secs, v.changes / min);
        }
    }
}
