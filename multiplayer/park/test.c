// Checks on the Mac, no Miyoo needed.
//   test GAME [PICTURE_DIR]   one game: random buttons with 2 and with the most players, people leaving, replays, and pictures
//   test lagtest              measures Far away with a connection of its own for each Miyoo, and with a server (decision 0147)
//   test net                  up to 10 players over a simulated bad Wi-Fi: everyone must see exactly the same game. Also lost connections, pauses and the host's choices (decision 0127)
#include <assert.h>
#include <sys/stat.h>
#include <time.h>
#include <math.h>
#include "net.h"
enum { NEWS_BACK = 4, NEWS_BREAK = 11, NEWS_GOES_ON = 12, NEWS_BOSS = 13, NEWS_BOSS_LEFT = 14, NEWS_BOSS_BREAK = 15, NEWS_PICKS = 16 }; // Room.news, as in room.c

static uint32_t dice = 12345;
static int roll(int n) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return dice % n; }

static void picture(const Room *r, int me, const char *dir, const char *name) {
    char path[600];
    room_draw(r, me);
    if (!dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", GW, GH);
    for (int i = 0; i < GW * GH; i++) { int c = small[i]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
// Seat 0 stands in front of the game cabinet when the room opens (0145), facing down (0148): Up turns to it, A opens it, A again on Start!, then the 3 seconds of "starts in 3...". Others press nothing
static void cabinet_start(Room *r, Row *row) {
    uint16_t keep[MAXP];
    memcpy(keep, row->in, sizeof keep); memset(row->in, 0, sizeof row->in);
    for (int f = 0; f < 6; f++) { row->in[0] = f == 0 ? BTN_UP : f == 2 || f == 4 ? BTN_A : 0; room_step(r, row); }
    for (int f = 0; f < 200 && r->phase == LOBBY && r->starting; f++) room_step(r, row);
    memcpy(row->in, keep, sizeof keep);
}
// Holds a direction for a while, sometimes with L or R, and taps A, B, X and Y.
static int buttons(int p, int f) {
    static int dir[MAXP + 2], until[MAXP + 2]; // by device: a Park server and 11 people in the tests
    if (f >= until[p] || f < 5) { static const uint16_t d[12] = { 0, 1, 2, 4, 8, 5, 6, 9, 10, BTN_L, BTN_R, BTN_L | BTN_RIGHT }; dir[p] = d[roll(12)]; until[p] = f + 5 + roll(40); }
    return dir[p] | (roll(7) == 0 ? BTN_A : 0) | (roll(12) == 0 ? BTN_B : 0) | (roll(20) == 0 ? BTN_X : 0) | (roll(20) == 0 ? BTN_Y : 0);
}

static int test_teams; // one_game() in teams: 1 random, 2 chosen by hand, seat 1 alone against everyone (0142, .add_up)
static void one_game(int g, int n, int leave, const char *dir) {
    static Room r, was, again;
    static Row log[32];
    static uint16_t before[GW * GH];
    char name[80];
    int f = 0, t = 0, shots = 0;
    double slow = 0, spent = 0;
    int most = 0, dir_ok = g & ENDLESS ? 100 : 0;
    int moved = 0;
    room_start(&r, 77 + n, g);
    r.team_mode = test_teams;
    int cap = strcmp(games[g & 31]->name, "Find the Elf") && strcmp(games[g & 31]->name, "Ping Pong") ? 11 : 40; // Find the Elf has no clock: random button-mashers can take long (0143; 4 in far seats took 35 minutes once).
                                                                                                                    // Ping Pong: nobody presses anything, a CPU serves for them after 20 s every time (0150)
    for (; f < 60 * 60 * cap; f++) {
        Row row = { .present = (1 << n) - 1 };
        for (int p = 0; p < n; p++) row.in[p] = f == 0 ? p : leave == 2 ? 0 : buttons(p, f);
        if (leave == 3) { // the same people, but in seats 0, 9, 8, ...: what happens after others left the room
            Row far = { .present = 1 };
            far.in[0] = row.in[0];
            for (int p = 1; p < n; p++) { far.present |= 1 << (MAXP - p); far.in[MAXP - p] = row.in[p]; }
            row = far;
        }
        if (leave == 1 && r.phase == PLAY) for (int p = 1; p < n; p++) if (r.m.tick > 400 + p * 300 || !r.seat[p].on) row.present &= ~(1 << p);
        if (r.phase == LOBBY) for (int p = 0; p < MAXP; p++) if (f) row.in[p] = p == 0 && (f == 40 || f == 45) ? BTN_A : p == 0 && f == 35 ? BTN_UP : 0; // seat 0 stands at the game cabinet: Up faces it (0148), A opens it, A on Start! (0145)
        if (r.phase == TEAMS) for (int p = 0; p < MAXP; p++) row.in[p] = f & 1 ? BTN_A : 0;
        if (r.phase == TEAMS && f % 16 == 0 && !moved) { moved = 1; for (int p = 0; p < MAXP; p++) r.seat[p].side = p != 1; } // before the copy for the replays
        if (r.phase == RESULT) memset(row.in, 0, sizeof row.in);
        if (r.phase == HOWTO) for (int p = 0; p < MAXP; p++) row.in[p] = f & 1 ? BTN_A : 0;
        if (f % 16 == 0) was = r;
        log[f % 16] = row;
        int phase = r.phase;
        clock_t c = clock();
        room_step(&r, &row);
        double ms = (clock() - c) / 1000.0;
        if (phase == HOWTO && r.phase != HOWTO && r.m.teams && (games[g & 31]->balance || games[g & 31]->add_up) && team_count(&r.m, 0) != team_count(&r.m, 1) && r.m.players < games[g & 31]->max) { printf("%s: the room didn't even out the teams with a CPU\n", game_name(g)); exit(1); }
        if (phase == PLAY) { spent += ms; if (ms > slow) slow = ms; t = r.m.tick; if (r.m.points < most) { printf("%s: the points went down\n", game_name(g)); exit(1); } most = r.m.points; }
        if (f % 16 == 15) { // replay 16 frames: first with wrong buttons, then the right ones
            again = was;
            for (int k = 0; k < 16; k++) { Row bad = log[k]; bad.in[n - 1] ^= BTN_A | BTN_RIGHT; room_step(&again, &bad); }
            again = was;
            for (int k = 0; k < 16; k++) room_step(&again, &log[k]);
            if (memcmp(&again, &r, sizeof r)) { printf("%s: a replay gave a DIFFERENT game (frame %d). Is there a static, global or uninitialized variable in step()?\n", game_name(g), f); exit(1); }
        }
        if (f % 97 == 0) { // drawing must not change anything, and must fill the whole picture
            again = r;
            fill(0x1234); room_draw(&r, f % 3 ? (f / 97) % MAXP : -1); memcpy(before, small, sizeof small);
            fill(0xEDCB); room_draw(&r, f % 3 ? (f / 97) % MAXP : -1);
            if (memcmp(before, small, sizeof small)) { printf("%s: draw() leaves old pixels or isn't the same twice (frame %d)\n", game_name(g), f); exit(1); }
            if (memcmp(&again, &r, sizeof r)) { printf("%s: draw() changed the state\n", game_name(g)); exit(1); }
        }
        static const int at[6] = { 60, 400, 900, 1500, 2400, 3600 };
        if (dir && !leave && r.phase == PLAY && shots < 6 && r.m.tick == at[shots]) { snprintf(name, sizeof name, "%dp-%d", n + dir_ok, at[shots++]); picture(&r, 0, dir, name); }
        if (dir && !leave && r.phase == HOWTO && r.timer == 20) { snprintf(name, sizeof name, "%dp-howto", n + dir_ok); picture(&r, 1, dir, name); }
        if (dir && !leave && r.phase == FINISH && r.timer == 50) { snprintf(name, sizeof name, "%dp-finish", n + dir_ok); picture(&r, 0, dir, name); }
        if (r.phase == RESULT && r.timer == 100) {
            const GameDef *d = games[g & 31];
            char fun[64] = "";
            if (!leave) scores_add(&r, 0); // bests, wins, "Your best" (0140): seat 0 is this Miyoo
            if (!strcmp(d->name, "Stop the Clock")) for (int p = 0; p < MAXP; p++) if (!(r.cast >> p & 1) && r.m.shown[p]) { printf("Stop the Clock: an empty seat %d has time off\n", p); exit(1); } // fixer (0150): an empty seat gets no time off (0152: only rounds stopped in time add time)
            if (d->fun && d->fun(r.state, &r.m, fun, sizeof fun) && text_width(fun) > 200) printf("  the fun line is too wide: %d pixels of 200: %s\n", text_width(fun), fun);
            if (dir && !leave) { snprintf(name, sizeof name, "%dp-result", n + dir_ok); picture(&r, 0, dir, name); }
            break;
        }
    }
    printf("  %2d players%s%s: %d s", n, test_teams == 1 ? " in random teams" : test_teams == 2 ? " in teams 1 against the rest" : "", leave == 1 ? ", all but one leave" : leave == 2 ? ", nobody presses anything" : leave == 3 ? ", far seats" : "", t / 60);
    if (r.m.endless) printf(", ENDLESS: %d points", (int)r.m.points);
    else if (games[g & 31]->together) printf(", %d stars", (int)r.m.stars);
    else { printf(", scores"); for (int p = 0; p < MAXP; p++) if (r.m.here[p] || p < n) printf(" %d", (int)r.m.score[p]); }
    printf("; step %.3f ms on average, %.2f at most (with the sanitizers)\n", t ? spent / t : 0, slow);
    if (leave == 2 && !strcmp(games[g & 31]->name, "Find the Elf")) { assert(r.phase == PLAY && t > 60 * 600 && !r.m.score[0] && !r.m.score[1]); return; } // no clock: it waits for anyone to find the elf (0127)
                                                                                                                                                       // Ping Pong doesn't wait for ever any more (0150): after 20 s a CPU serves for them
    if (r.phase != RESULT) { printf("%s NEVER ENDS\n", game_name(g)); exit(1); }
    if (r.m.endless && leave == 2 && t > 120 * 60) { printf("%s: nobody presses anything, and it goes on for more than 2 minutes\n", game_name(g)); exit(1); }
}

// "Play again" (0134): the host chooses it on a single game's results and everyone presses A. change: 0 the same people, 1 the last one leaves on the results, 2 someone joins there.
// The same game and teams with a new run; with nobody gone or new also exactly the same CPUs. Random teams stay at most one apart, and an .even game (Curling) even
static void again_story(int g, int n, int change) {
    static Room r;
    const GameDef *d = games[g];
    Row row = { .present = (1 << n) - 1 };
    int side[MAXP], cpu[MAXP], run, f;
    room_start(&r, 31 + n + change, g);
    for (int p = 0; p < n; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (f = 0; f < 40; f++) room_step(&r, &row);
    if (d->teams == TEAMS_CAN && n > 2) r.team_mode = 1; // random teams
    cabinet_start(&r, &row);
    for (f = 0; f < 60 * 60 * 3 && r.phase != RESULT; f++) {
        for (int p = 0; p < MAXP; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0;
        if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; // the end of the game doesn't matter here
        room_step(&r, &row);
    }
    memset(row.in, 0, sizeof row.in);
    assert(r.phase == RESULT && r.party_at < 0);
    for (int p = 0; p < MAXP; p++) { side[p] = r.seat[p].on ? r.seat[p].side : -1; cpu[p] = r.seat[p].on && r.seat[p].cpu ? r.seat[p].cursor : -1; }
    run = r.run;
    if (change == 1) row.present &= ~(1 << (n - 1));
    if (change == 2) { int p = 0; while (p < MAXP && r.seat[p].on) p++; if (p == MAXP) return; row.present |= 1 << p; row.in[p] = pick_order[9 - p % 10]; room_step(&r, &row); row.in[p] = 0; }
    for (f = 0; f < 400; f++) room_step(&r, &row);
    assert(r.again == 1 && r.phase == RESULT && r.boss == 0 && waits(&r) == 1); // "Play again" first; only the one who picked chooses (0145)
    for (int p = 1; p < MAXP; p++) row.in[p] = BTN_A; // the others press A: nothing happens
    room_step(&r, &row); memset(row.in, 0, sizeof row.in); room_step(&r, &row);
    assert(r.phase == RESULT && !r.sure);
    for (int k = 0; k < 4; k++) { row.in[0] = k % 2 ? 0 : BTN_A; room_step(&r, &row); if (!k) assert(r.sure && r.phase == RESULT); } // A, and A again: "This is for everyone"
    for (f = 0; f < 5 && r.phase == RESULT; f++) room_step(&r, &row);
    int total = people(&r);
    if (total < 2 || total > d->max) { assert(r.phase == LOBBY); return; } // too few or too many: the lobby
    if (d->even && r.m.teams && r.phase == LOBBY) return; // Curling that can't be made even: the lobby
    assert(r.phase == HOWTO && r.game == g && r.run != run && r.m.players == total);
    int a = team_count(&r.m, 0), b = team_count(&r.m, 1);
    if (!change) for (int p = 0; p < MAXP; p++) assert(side[p] == (r.seat[p].on ? r.seat[p].side : -1) && cpu[p] == (r.seat[p].on && r.seat[p].cpu ? r.seat[p].cursor : -1));
    if (r.m.teams) assert(a && b && abs(a - b) <= 1);
    if (r.m.teams && (d->even || (d->balance && total < d->max))) assert(a == b);
    if (!r.m.teams) assert(!a || !b); // everyone for themselves stays that way
}
static void again_stories(int g) {
    const GameDef *d = games[g];
    for (int change = 0; change < 3; change++) {
        again_story(g, 2, change);
        if (d->max > 3) { again_story(g, 3, change); again_story(g, 4, change); }
        if (d->max > 5) again_story(g, d->max - 1, change);
    }
}

static void alone_story(int g, int at) { // the only other person leaves during the how-to or 3-2-1: back to the lobby, no game, no results for one
    static Room r;
    Row row = { .present = 3, .in = { 0, 1 } };
    room_start(&r, 9, g);
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 40; f++) room_step(&r, &row);
    cabinet_start(&r, &row);
    for (int f = 0; f < 600 && r.phase != at; f++) { row.in[0] = row.in[1] = r.phase == HOWTO && f & 1 ? BTN_A : 0; room_step(&r, &row); }
    assert(r.phase == at);
    row.present = 1; memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 3; f++) room_step(&r, &row);
    assert(r.phase == LOBBY && people(&r) == 1);
}

// ---- the simulated Wi-Fi
typedef struct { int at, from, to, size; void *data; } Packet;
static Packet air[20000];
static int in_air, now_ms, bytes, packets;
static int patient; // the host is far away, see LATE_MAX
static int server_room; // device 0 is a Park server (0147): no seat, presses nothing. The people are devices 1 and up
#define DEVS (MAXP + 2) // devices: a Park server, 10 people and one more who finds the room full
static struct Wifi { int delay, jitter, loss, hiccup; } wifi; // ms, ms, percent, one in this many packets waits 150 ms more
static Net net[DEVS];
static int ids[DEVS], owner[80], cut[DEVS]; // everyone's address, whose address it is, and who is out of reach
// lagtest: every Miyoo has its own way to the internet (a "leg"). A packet from a to b goes a's leg, then b's leg, like through Cloudflare's relay
typedef struct { int delay, jitter, loss, stall_every, stall_ms; } Leg; // one way: ms, up to this many ms more, per thousand lost, one stall of up to stall_ms about every stall_every ms
static Leg leg[DEVS];
static int per_leg, stall_until[DEVS];
static int one_hotspot; // every Miyoo with stalls is on the same phone's hotspot: they all stop at once (Adam, 0150)
static void legs_tick(void) { // a phone's hotspot sometimes stops for a moment: what is sent or arrives then waits until it's over
    for (int i = 0; i < DEVS; i++)
        if (leg[i].stall_every && stall_until[i] < now_ms && roll(leg[i].stall_every) == 0) {
            stall_until[i] = now_ms + leg[i].stall_ms / 3 + roll(leg[i].stall_ms * 2 / 3 + 1);
            for (int k = 0; k < DEVS && one_hotspot; k++) if (leg[k].stall_every) stall_until[k] = stall_until[i];
        }
}
static void air_send(void *ctx, int to, const void *d, int size) {
    int from = *(int *)ctx;
    packets++; bytes += size;
    int a = owner[from], b = owner[to], at;
    if (per_leg) {
        if (roll(1000) < leg[a].loss || roll(1000) < leg[b].loss || cut[a]) return;
        at = (stall_until[a] > now_ms ? stall_until[a] : now_ms) + leg[a].delay + roll(leg[a].jitter + 1) + leg[b].delay + roll(leg[b].jitter + 1);
        if (at < stall_until[b]) at = stall_until[b];
    } else {
        if (roll(100) < wifi.loss || cut[owner[from]]) return;
        at = now_ms + wifi.delay + roll(wifi.jitter + 1) + (wifi.hiccup && roll(wifi.hiccup) == 0 ? 150 : 0);
    }
    assert(in_air < 20000);
    Packet *k = &air[in_air++];
    *k = (Packet){ at, from, to, size, malloc(size) };
    memcpy(k->data, d, size);
}
static void deliver(void) {
    for (int i = 0; i < in_air;) {
        if (air[i].at > now_ms) { i++; continue; }
        Packet k = air[i];
        air[i] = air[--in_air];
        int i = owner[k.to];
        if (net[i].status != NET_OFF && !cut[i] && ids[i] == k.to) net_receive(&net[i], k.from, k.data, k.size);
        free(k.data);
    }
}
static void host_up(int game) { if (server_room) net_host_server(&net[0], air_send, &ids[0], game, 99); else net_host(&net[0], air_send, &ids[0], 0, game, 99); }
static void network(int n, struct Wifi w, const char *what, int trouble, int cpus) { // cpus: the host adds 3, then one person joins in the lobby and one in the middle of a game, each in a seat of their own: the CPUs stay (0145)
    static Room truth[HISTORY * 4];
    int checks = 0, wrong = 0, seconds = getenv("SECONDS_LONG") ? atoi(getenv("SECONDS_LONG")) : 60;
    wifi = w; in_air = now_ms = bytes = packets = 0; memset(truth, 0, sizeof truth);
    memset(net, 0, sizeof net);
    for (int i = 0; i < DEVS; i++) ids[i] = owner[i] = i;
    int begin[DEVS], played = 0, rejoined = 0, gone = 0, delayed = 0, lagged = 0; // frames with a delay, and with Match.lag (0134) in a game
    host_up(0); if (!server_room) net[0].patient = patient;
    int folk = n - server_room; // people: a Park server is none
    for (int i = 0; i < n; i++) begin[i] = cpus ? i * i * 5000 : i * 400;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000); // screens differ a little: 60.00 to 60.18 a second
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < begin[i]) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i); // some like the same character
            if (trouble && i == n - 1 && now_ms > 20000 && now_ms < 24000) continue; // one freezes for 4 seconds
            if (trouble && i == n - 2 && i && now_ms > 30000 && now_ms < 45000) continue; // one is switched off and joins again later
            if (trouble && i == n - 2 && i && now_ms >= 45000 && !rejoined) { rejoined = 1; net_join(me, air_send, &ids[i], 1, 100 + i); }
            int b = buttons(i, frame), lead = server_room ? me->status == NET_ON && me->seat == 0 : !i; // lead: in seat 0, starts the games (on a Park server a person like the others)
            if (me->status == NET_ON && me->live.phase == LOBBY) b = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= (cpus ? 2 : folk) ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : b & BTN_A : 0; // the room starter turns to the cabinet now and then (0148)
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && i && me->live.seat[server_room ? me->seat : i].locked) b &= 15 | BTN_B; // they walk and run round the park map (0145), never at the cabinet
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0; // everyone gets ready
            if (cpus && !i && frame < 200) b = frame % 10 ? 0 : frame == 40 || frame == 60 || frame == 80 || frame == 100 ? BTN_A : frame == 50 || frame == 30 ? BTN_UP : frame == 70 || frame == 90 ? BTN_RIGHT : frame == 110 || frame == 120 ? BTN_B : 0; // open the cabinet, 3 CPUs, close it
            if (cpus && !i && frame == 150) assert(people(&me->live) == 4 && humans(&me->live) == 1);
            int old = me->basef;
            net_tick(me, b);
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (me->live.phase == PLAY) played++;
            if (i == 0 && me->base.phase == PLAY && me->base.m.tick > 1) { delayed += me->delay > 0; lagged += me->base.m.lag[0] > 0; for (int p = 0; p < MAXP; p++) assert(me->base.m.lag[p] <= LAG_MAX && (!me->base.seat[p].cpu || !me->base.m.lag[p])); }
            if (i == 0 && now_ms > 40000 && now_ms < 44000) gone = humans(&me->live) == folk && me->live.gone;
            if (i && me->status == NET_ON && me->basef != old && me->basef <= net[0].basef) {
                const Room *t = &truth[me->basef % (HISTORY * 4)];
                if (t->frame == me->basef) { checks++; wrong += memcmp(t, &me->base, sizeof *t) != 0; }
            }
        }
    }
    int on = 0, apart = 0;
    for (int i = 0; i < n; i++) { on += net[i].status == NET_ON; if (i && net[i].status == NET_ON && abs(net[i].livef - net[0].livef) > apart) apart = abs(net[i].livef - net[0].livef); }
    printf("  %2d players, %-22s: %d compared, %d different; %s replays %.1f frames a second, deepest %d, too late %d; delay %d; joiner %.1f, deepest %d; at most %d frames apart; resyncs %d; host %d kB/s, %d packets/s\n", folk, what, checks, wrong, server_room ? "server" : "host",
           net[0].replayed / (float)seconds, net[0].deepest, net[0].late, net[0].delay, net[1].replayed / (float)seconds, net[1].deepest, apart, abs(net[n - 1].resyncs), bytes / 1000 / seconds, packets / seconds);
    if (wrong || checks <= 1000 || played <= 1000) printf("    wrong %d checks %d played %d apart %d\n", wrong, checks, played, apart);
    assert(!wrong && checks > 1000 && played > 1000 && apart <= 8 + (w.delay + w.jitter) / 16);
    assert(!delayed == !lagged); // the delay reaches the games as m->lag
    assert(on == n && gone == trouble);
    assert(humans(&net[0].live) == folk && people(&net[0].live) == (cpus ? cpus : folk));
    if (server_room) assert(net[0].seat < 0 && net[0].live.server && net[0].peer[0].used); // seat 0 is a person's
    for (int i = 0; i < in_air; i++) free(air[i].data);
}

// ---- lagtest (decision 0147): what people feel Far away, when each Miyoo has its own connection. Measures, checks nothing but "everyone sees the same game".
// server: device 0 is the Park server in a data centre (net_host_server): no seat, never plays. Whoever is in seat 0 starts the games.
// own_delay: each person's buttons wait as long as their own connection needs, instead of everyone the worst one's (overrides Net.delay from outside, Row.lag is then wrong for the games)
typedef struct { double play, delay, rollbacks, replayed, deep[64], stalled, frames, cut, presses, lost, late; } Feel;
static struct Hand { int dir, until, a_from, a_to, b_from, b_to; } hand[DEVS]; // cleared for each run
static int human(int p, int f) { // more like a person than buttons(): a direction for 0.2 to 0.8 s, a tap of A (5 to 8 frames) about every second, B now and then, sometimes held
    struct Hand *h = &hand[p];
    if (f >= h->until) { static const uint16_t d[9] = { 0, 1, 2, 4, 8, 5, 6, 9, 10 }; h->dir = d[roll(9)]; h->until = f + 12 + roll(38); }
    if (f >= h->a_to + 4 && roll(60) == 0) { h->a_from = f; h->a_to = f + 5 + roll(4); }
    if (f >= h->b_to + 4 && roll(150) == 0) { h->b_from = f; h->b_to = f + 5 + (roll(3) ? roll(4) : 20 + roll(30)); }
    return h->dir | (f >= h->a_from && f < h->a_to ? BTN_A : 0) | (f >= h->b_from && f < h->b_to ? BTN_B : 0);
}
static Feel feel[DEVS];
static uint16_t sent[DEVS][4096]; static int sent_f[DEVS][4096];
static double paused, play_seconds;
static int press_ok[DEVS];
static void lagrun(int n, int game, int server, int own_delay, int seconds) {
    static Room truth[HISTORY * 4];
    static uint16_t known[HISTORY];
    int checks = 0, wrong = 0, filled[DEVS], mine[MAXP] = { 0 };
    in_air = now_ms = bytes = packets = 0; memset(truth, 0, sizeof truth); memset(stall_until, 0, sizeof stall_until);
    memset(net, 0, sizeof net); memset(sent_f, -1, sizeof sent_f); memset(hand, 0, sizeof hand);
    for (int i = 0; i < DEVS; i++) { ids[i] = owner[i] = i; filled[i] = -1; }
    server_room = server; host_up(game); server_room = 0; net[0].patient = 1;
    for (now_ms = 0; now_ms < seconds * 1000; now_ms++) {
        legs_tick();
        deliver();
        for (int i = 0; i < n; i++) {
            int ms = now_ms + i * 5, frame = (int)(ms * (int64_t)(60000 + i * 20) / 1000000);
            if (frame == (int)((ms - 1) * (int64_t)(60000 + i * 20) / 1000000) || now_ms < i * 400) continue;
            Net *me = &net[i];
            if (i && me->status == NET_OFF) net_join(me, air_send, &ids[i], i % 3, 100 + i);
            int b = human(i, frame), lead = me->status == NET_ON && me->seat == 0; // the room starter, or on a Park server the person in seat 0: starts the games
            if (me->status == NET_ON && me->live.phase == LOBBY) b = !lead ? frame & 16 ? BTN_A | BTN_RIGHT : 0 : humans(&me->live) >= n - server ? frame % 64 < 4 && me->live.picker != 1 ? BTN_UP : b & BTN_A : 0; // Up: faces the cabinet (0148)
            if (me->status == NET_ON && me->live.phase == LOBBY && !lead && me->seat >= 0 && me->live.seat[me->seat].locked) b = 0;
            if (me->status == NET_ON && me->live.phase != LOBBY && me->live.phase != PLAY) b = frame & 16 ? BTN_A : 0;
            if (own_delay && me->status == NET_ON) { // each their own: what the host measured for their buttons, with the in-game rule of measure()
                if (!i && me->clock % 30 == 0) for (int p = 0; p < MAXP; p++) mine[p] = clampi(me->peer[p].slow - 1, 0, DELAY_MAX);
                me->delay = i ? mine[me->seat >= 0 ? me->seat : 0] : 0; // the host's own buttons need no wait to reach the host (the server has none)
            }
            int old = me->basef, rb = me->rollbacks, rp = me->replayed, final = me->final;
            if (!i) for (int f = me->final + 1; f <= me->livef; f++) known[f & (HISTORY - 1)] = me->rows[f & (HISTORY - 1)].known;
            net_tick(me, b);
            int s = me->seat; // a Miyoo host: 0, the server: -1
            if (me->status == NET_ON && s >= 0) {
                if (me->filled < filled[i]) filled[i] = me->filled;
                for (int k = filled[i] + 1; k <= me->filled; k++) { sent[i][k & 4095] = me->rows[k & (HISTORY - 1)].in[s]; sent_f[i][k & 4095] = k; }
                filled[i] = me->filled;
            }
            if (i == 0) for (int f = old; f < me->basef; f++) if (f == me->basef - 1) truth[(f + 1) % (HISTORY * 4)] = me->base;
            if (i && me->status == NET_ON && me->basef != old && me->basef <= net[0].basef) {
                const Room *t = &truth[me->basef % (HISTORY * 4)];
                if (t->frame == me->basef) { checks++; wrong += memcmp(t, &me->base, sizeof *t) != 0; }
            }
            if (net[0].live.phase != PLAY) continue;
            Feel *e = &feel[i];
            e->play++; e->delay += me->delay; e->stalled += me->stalled || me->lost || me->status != NET_ON;
            if (me->rollbacks > rb) { e->rollbacks++; e->replayed += me->replayed - rp; e->deep[clampi(me->replayed - rp, 0, 63)]++; }
            if (i) continue;
            play_seconds += 1 / 60.0;
            paused += (me->live.wait || me->live.gone || me->live.pause) / 60.0;
            for (int f = final + 1; f <= me->final; f++) { // frames that just became certain: whose buttons came too late, and were presses lost?
                const Row *r = &me->rows[f & (HISTORY - 1)];
                for (int d = 1; d < n; d++) {
                    int p = net[d].seat;
                    if (net[d].status != NET_ON || p < 0 || !(r->present >> p & 1)) continue;
                    Feel *x = &feel[d];
                    x->frames++; x->cut += !(known[f & (HISTORY - 1)] >> p & 1);
                    if (sent_f[d][f & 4095] != f) continue;
                    int a = sent[d][f & 4095] & BTN_A, before = sent_f[d][(f - 1) & 4095] == f - 1 && sent[d][(f - 1) & 4095] & BTN_A, got = r->in[p] & BTN_A;
                    if (a && !before) { x->presses++; x->late += !got; press_ok[d] = got; } // a press: does any of its frames count? Does it start on time?
                    else if (a) press_ok[d] |= got;
                    else if (before) x->lost += !press_ok[d];
                }
            }
        }
    }
    for (int i = 0; i < in_air; i++) free(air[i].data);
    assert(!wrong && checks > 1000);
}
static void lagtest(const char *what, int n, int game, int server, int own_delay, Leg host, Leg guest, Leg odd, int odd_one) { // odd: the leg of device odd_one (a guest), -1: none
    static const int seeds[] = { 12345, 777, 4242 };
    double sec = 0, pause = 0;
    Feel good = { 0 }, bad = { 0 };
    for (int s = 0; s < 3; s++) {
        dice = seeds[s]; per_leg = 1; memset(feel, 0, sizeof feel); paused = play_seconds = 0;
        for (int i = 0; i < DEVS; i++) leg[i] = i ? i == odd_one ? odd : guest : host;
        lagrun(n, game, server, own_delay, 90);
        sec += play_seconds; pause += paused;
        for (int i = server; i < n; i++) { // the referee isn't a person
            Feel *to = (i == 0 && host.delay > guest.delay && !server) || i == odd_one ? &bad : &good, *e = &feel[i];
            double *a = (double *)to, *b = (double *)e;
            for (unsigned k = 0; k < sizeof(Feel) / sizeof(double); k++) a[k] += b[k];
        }
    }
    per_leg = 0;
    for (int w = 0; w < 2; w++) {
        Feel *e = w ? &bad : &good;
        if (!e->play) continue;
        double all = 0, sum = 0; int p95 = 0, most = 0;
        for (int k = 0; k < 64; k++) { all += e->deep[k]; if (e->deep[k]) most = k; }
        for (; p95 < 63 && (sum += e->deep[p95]) < all * 0.95; p95++) {}
        printf("| %s | %d | %s | %.1f (%.0f ms) | %.1f | %.1f | %d | %d | %.1f%% | %.1f%% | %.2f%% | %.2f%% | %.1f s |\n", w ? "" : what, n - server, w ? "on the hotspot" : "good Wi-Fi",
               e->delay / e->play, e->delay / e->play * 1000 / 60, e->rollbacks / e->play * 60, e->rollbacks ? e->replayed / e->rollbacks : 0, p95, most,
               e->frames ? 100 * e->cut / e->frames : 0, e->presses ? 100 * e->late / e->presses : 0, e->presses ? 100 * e->lost / e->presses : 0, 100 * e->stalled / e->play, sec ? pause / sec * 60 : 0);
    }
}
static void lagtests(void) {
    // ms one way from a Miyoo to Cloudflare (or to the server), up to +jitter, lost per thousand, stalls
    Leg good = { 40, 10, 5, 0, 0 }, hotspot = { 120, 60, 30, 5000, 400 }, dc = { 8, 2, 0, 0, 0 }, near = { 20, 6, 5, 0, 0 }; // dc: the referee in a data centre near the family
    printf("| scenario | players | who | button delay, frames | rollbacks a second | frames replayed, average | 95%% at most | most | buttons cut | presses late | presses lost | frames stalled | paused, s a minute |\n");
    printf("|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int g = 0; g < game_count; g++) {
        const char *name = games[g]->name;
        int sizes[3] = { 4, 8, 2 }; // 2: only Ping Pong, 1 against 1 (0147: with a server that takes no seat, now it can be measured)
        for (int z = 0; z < 3; z++) {
            if (z == 2 && strcmp(name, "Ping Pong")) continue;
            int n = sizes[z];
            if (n > games[g]->max) { if (z == 1) continue; n = games[g]->max; }
            char t[80];
            snprintf(t, sizeof t, "%s a) everyone good", name); lagtest(t, n, g, 0, 0, good, good, good, -1);
            if (!g && !z) { snprintf(t, sizeof t, "%s a') everyone good, 20 ms", name); lagtest(t, n, g, 0, 0, near, near, near, -1); }
            snprintf(t, sizeof t, "%s b) host on hotspot", name); lagtest(t, n, g, 0, 0, hotspot, good, good, -1);
            snprintf(t, sizeof t, "%s b+e) b + own delay each", name); lagtest(t, n, g, 0, 1, hotspot, good, good, -1);
            snprintf(t, sizeof t, "%s c) a guest on hotspot", name); lagtest(t, n, g, 0, 0, good, good, hotspot, n - 1);
            snprintf(t, sizeof t, "%s e) c + own delay each", name); lagtest(t, n, g, 0, 1, good, good, hotspot, n - 1);
            snprintf(t, sizeof t, "%s d) server, everyone good", name); lagtest(t, n + 1, g, 1, 0, dc, good, good, -1);
            snprintf(t, sizeof t, "%s d) server, one on hotspot", name); lagtest(t, n + 1, g, 1, 0, dc, good, hotspot, n);
            snprintf(t, sizeof t, "%s d+e) server, hotspot, own delay", name); lagtest(t, n + 1, g, 1, 1, dc, good, hotspot, n);
        }
    }
}

// ---- stories: what happens when people drop out, walk away or leave. n devices that behave normally, until the story changes something
static int count_cut, cut_all, cut_n; static uint16_t cut_known[HISTORY]; // 0150: how many buttons the server had to guess because they came too late
static int n_dev, lead, lazy[DEVS], press[DEVS], press_for[DEVS], waited, changes, counted, told_cpu;
static int watch = -1, watch_f, taps_a, taps_b, opens, closes, sures, unsures; // 0150: presses of A and B by seat watch in the certain rows, and what they did: the cabinet opened and closed, "Play again?" asked and taken back
static void watch_rows(void) { // steps a copy of the server's certain game frame by frame, so a change that lasts one frame counts too
    static Room mirror;
    const Net *h = &net[0];
    if (watch < 0) { mirror = h->base; watch_f = h->basef; return; }
    for (; watch_f <= h->final; watch_f++) {
        Row r = h->rows[watch_f & (HISTORY - 1)];
        int now = r.in[watch], was = h->rows[(watch_f - 1) & (HISTORY - 1)].in[watch], open = mirror.picker == watch + 1, sure = mirror.phase == RESULT && mirror.sure;
        if (now > GAME_KEYS) now = 0;
        if (was > GAME_KEYS) was = 0;
        taps_a += now & BTN_A && !(was & BTN_A); taps_b += now & BTN_B && !(was & BTN_B);
        r.known = 0; for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0;
        room_step(&mirror, &r);
        int o = mirror.picker == watch + 1, u = mirror.phase == RESULT && mirror.sure;
        opens += o && !open; closes += !o && open; sures += u && !sure; unsures += !u && sure && mirror.phase == RESULT;
    }
}
static void run(int ms) {
    static int was;
    for (int end = now_ms + ms; now_ms < end; now_ms++) {
        if (per_leg) legs_tick();
        deliver();
        for (int i = 0; i < n_dev; i++) {
            if ((now_ms + i * 5) * 60 / 1000 == (now_ms - 1 + i * 5) * 60 / 1000 || net[i].status == NET_OFF) continue;
            Net *me = &net[i];
            const Room *r = &me->live;
            int b = buttons(i, me->clock) & 15, tap = me->clock % 16 < 8 ? BTN_A : 0;
            if (me->status == NET_ON && me->seat >= 0 && r->phase != PLAY) b = r->phase == LOBBY ? i && !r->seat[me->seat].locked ? tap | BTN_RIGHT * !!tap : 0 : r->phase == COUNT ? 0 : tap;
            if (me->status == NET_ON && me->seat == r->boss && r->phase == RESULT && r->party_at < 0 && r->again && again_fits(r)) b = tap ? r->sure ? BTN_B : BTN_RIGHT : 0; // the boss chooses "Back to the park", then A, A
            if (me->status == NET_ON && r->phase == PLAY && r->game < game_count && !strcmp(games[r->game]->name, "Ping Pong") && me->clock % 64 < 4) b |= me->clock & 64 ? BTN_B : BTN_A; // it waits for a pick and a serve (0146: also in Party Mode): A or B now and then
                                                                                                                       // (B too: a B kept down after a pause (.charge) waits for a new press)
            if (lazy[i]) b = 0;
            if (press_for[i]) { press_for[i]--; b = press[i]; }
            if (!i && count_cut) { int fin = me->final; for (int f = fin + 1; f <= me->livef; f++) cut_known[f & (HISTORY - 1)] = me->rows[f & (HISTORY - 1)].known; net_tick(me, b); for (int f = fin + 1; f <= me->final; f++) for (int p = 0; p < MAXP; p++) if (me->rows[f & (HISTORY - 1)].present >> p & 1 && me->peer[p].used) { cut_all++; cut_n += !(cut_known[f & (HISTORY - 1)] >> p & 1); } continue; }
            if (!i && !me->server && me->status == NET_ON && me->base.kick > 1 && me->base.kick <= MAXP && me->peer[me->base.kick - 1].used) net_order(me, ORDER_REMOVE | (me->base.kick - 1)); // as core.c: the boss removed someone
            net_tick(me, b);
        }
        watch_rows();
        const Room *h = &net[0].live;
        waited |= h->wait; changes += !!(h->wait) != was; was = !!h->wait; counted |= h->thaw > 0 && !h->wait && !h->pause; told_cpu |= h->news == 3 && h->news_at > h->frame - 5;
    }
}
static void tap(int i, int b) { press[i] = b; press_for[i] = 8; run(400); }
static void ask(int i, int v) { net_ask(&net[i], v); } // a request, as core.c sends it (0150): until the room has it
static void start(void) { // the room starter (on a Park server whoever is in seat 0) opens the game cabinet and starts (0145). Then 3 seconds of "starts in 3...". A tap lost on bad Wi-Fi: again
    tap(lead, BTN_UP); tap(lead, BTN_A); tap(lead, BTN_A);
    for (int k = 0; k < 8 && net[0].live.phase == LOBBY && !net[0].live.starting; k++) {
        const Room *r = &net[0].live;
        int other = r->picker && r->picker != net[lead].seat + 1 ? r->picker - 1 : -1; // someone else opened it first (a random A at the cabinet): they close it
        for (int i = 0; i < n_dev && other >= 0; i++) if (net[i].status == NET_ON && net[i].seat == other) { tap(i, BTN_B); other = -2; }
        if (other != -2) tap(lead, !at_cabinet(r, net[lead].seat) ? BTN_UP : BTN_A);
    }
}
static void until_(int phase, int line) {
    for (int k = 0; k < 12000 && net[0].live.phase != phase; k++) run(100); // 20 minutes: a Party Mode of 5 games with Snow Volleyball (2:30 at most, a CPU serves after 20 s) and the podium
    if (net[0].live.phase != phase) { const Room *r = &net[0].live; printf("line %d: phase %d, not %d. Waits for %x, gone %x, paused by %d; picker %d starting %d, lead %d in seat %d at the cabinet %d (%d,%d face %d)\n", line, (int)r->phase, phase, waits(r), (int)r->gone, (int)r->pause,
                                                                (int)r->picker, (int)r->starting, lead, net[lead].seat, at_cabinet(r, net[lead].seat), r->walk[net[lead].seat].cx, r->walk[net[lead].seat].cy, r->walk[net[lead].seat].face); exit(1); }
}
#define until(phase) until_(phase, __LINE__)
static void fresh(void) { waited = changes = counted = told_cpu = 0; }
static void begin(int n, int game, struct Wifi w) {
    for (int i = 0; i < in_air; i++) free(air[i].data);
    wifi = w; in_air = now_ms = bytes = 0; n_dev = n;
    memset(net, 0, sizeof net); memset(lazy, 0, sizeof lazy); memset(cut, 0, sizeof cut); memset(press_for, 0, sizeof press_for);
    for (int i = 0; i < DEVS; i++) ids[i] = owner[i] = i;
    host_up(game);
    for (int i = 1; i < n; i++) net_join(&net[i], air_send, &ids[i], i, 100 + i);
    run(3000);
    assert(humans(&net[0].live) == n - server_room);
    lead = 0;
    for (int i = 1; i < n && server_room; i++) if (net[i].seat == 0) lead = i; // on a Park server the first to arrive has seat 0
    assert(net[lead].seat == 0);
    tap(lead, BTN_UP); assert(at_cabinet(&net[0].live, 0)); // the room starter faces down at first (0148): Up turns to the cabinet
    fresh();
}
static void move_house(int i) { static int next; next = next % 50 + 1; ids[i] = 20 + next; owner[ids[i]] = i; } // a new address
static void all_same(const char *what) { // after 1.5 good seconds: the host's game and everyone's, at the same frame
    static Room a;
    struct Wifi w = wifi;
    wifi = (struct Wifi){ 3, 3, 0, 0 };
    run(1500);
    int n = 0;
    for (int i = 1; i < n_dev; i++) if (net[i].status == NET_ON) {
        Net *x = net[0].basef < net[i].basef ? &net[0] : &net[i], *y = x == &net[0] ? &net[i] : &net[0];
        a = x->base;
        for (int f = x->basef; f < y->basef; f++) { Row r = y->rows[f & (HISTORY - 1)]; r.known = 0; for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0; room_step(&a, &r); }
        if (!(!memcmp(&a, &y->base, sizeof a) && abs(net[i].livef - net[0].livef) < 8 && !net[i].resyncs)) printf("    not the same: device %d, same game %d, frames apart %d, resyncs %d\n", i, !memcmp(&a, &y->base, sizeof a), net[i].livef - net[0].livef, net[i].resyncs);
        assert(!memcmp(&a, &y->base, sizeof a) && abs(net[i].livef - net[0].livef) < 8 && !net[i].resyncs);
        n++;
    }
    wifi = w;
    printf("  ok: %s (%d devices the same)\n", what, n + 1);
}
static int seat_of(int i) { return net[i].seat; }
#define H net[0].live
static int dev_of(int seat) { for (int i = 1; i < n_dev; i++) if (net[i].status == NET_ON && net[i].seat == seat) return i; return -1; }
static int boss_dev(void) { for (int i = net[0].server; i < n_dev; i++) if (net[i].status == NET_ON && net[i].seat == H.boss) return i; return -1; }
static void stories(void) {
    struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(3, 0, ok); start(); until(PLAY); fresh();
    cut[1] = 1; run(1000); cut[1] = 0; run(3000);
    assert(!waited && !counted); all_same("1 second hiccup: no pause");

    run(8000); fresh(); // a 3 second drop
    cut[1] = 1; run(1800); assert(!H.wait);
    run(600); assert(H.wait == 1 << seat_of(1) && H.phase == PLAY && net[2].live.wait == H.wait);
    int s = seat_of(1), t = H.m.tick, chr = H.m.who[s], points = H.m.score[s];
    run(600); assert(H.m.tick == t && net[1].lost);
    cut[1] = 0; run(400); assert(H.wait);
    for (int k = 0; k < 20 && H.wait; k++) run(100); // back within 2.4 s: a lost first state copy is only sent again 0.5 to 2 s later, so the Wi-Fi's luck decides
    assert(!H.wait && H.thaw && H.m.tick == t && !net[1].lost); run(1000); assert(H.m.tick == t); run(1600);
    assert(H.m.tick > t && seat_of(1) == s && H.m.who[s] == chr && H.m.score[s] >= points && counted && changes == 2 && net[1].live.m.here[s]);
    all_same("3 second drop: pause, back, 3-2-1, same seat and score");

    t = H.m.tick; points = H.m.score[s]; fresh(); cut[1] = 1; run(120000); assert(H.wait && H.m.tick < t + 200 && net[1].status == NET_ON && net[1].lost);
    move_house(1); cut[1] = 0; run(1500); assert(!H.wait); run(1500);
    assert(seat_of(1) == s && H.m.here[s] && H.m.who[s] == chr && H.m.score[s] >= points && humans(&H) == 3 && changes == 2 && !told_cpu);
    all_same("gone for 2 minutes, back from a new address");

    fresh(); cut[1] = 1; run(2500); assert(!waited && told_cpu && H.seat[s].stand && net[2].live.seat[s].stand); t = H.m.tick; run(1000); assert(H.m.tick > t + 50);
    cut[1] = 0; run(1200); assert(!H.seat[s].stand && H.news == 4 && H.seat[s].helped && H.m.here[s] && !net[1].live.seat[s].stand);
    all_same("3rd drop: a CPU, no pause, and the place back");

    begin(3, 0, ok); start(); until(PLAY); fresh(); // flapping
    s = seat_of(2); cut[2] = 1; run(2500); for (int k = 0; k < 20; k++) { cut[2] = k & 1; run(k & 1 ? 500 : 250); }
    assert(H.wait && changes == 1 && H.seat[s].drops == 1); cut[2] = 0; run(4000); assert(!H.wait && changes == 2); all_same("flapping: one pause, no flicker");
    fresh(); cut[2] = 1; run(5000); net_leave(&net[2]); ids[2] = 2; move_house(2); cut[2] = 0; net_join(&net[2], air_send, &ids[2], 5, 102); run(4000);
    assert(seat_of(2) == s && !H.wait && humans(&H) == 3 && H.m.here[s]); all_same("switched off and joined again: the old seat");

    begin(4, 0, ok); start(); until(PLAY); s = seat_of(1); // the host's choices
    lazy[1] = 1; run(1000); net_order(&net[0], ORDER_CPU | s); run(1000); assert(H.seat[s].stand && H.news == 3); run(3000); assert(H.seat[s].stand);
    tap(1, BTN_LEFT); assert(!H.seat[s].stand && H.news == 4); all_same("CPU for someone who walked away, until they press something");
    cut[1] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_CPU | s); run(3000); assert(!H.wait && H.seat[s].stand && !H.thaw); cut[1] = 0; run(1500); assert(!H.seat[s].stand); all_same("CPU for someone who is gone, until they are back");
    cut[1] = 1; run(2500); assert(H.wait); // the 2nd time it still waits
    net_order(&net[0], ORDER_WITHOUT | s); run(3500); assert(!H.wait && !H.m.here[s] && H.seat[s].on && H.phase == PLAY); cut[1] = 0; run(1500); assert(H.seat[s].on && !H.m.here[s] && net[1].status == NET_ON); all_same("going on without someone: they keep their seat and watch");
    lazy[1] = 0; s = seat_of(2); cut[2] = 1; run(2500); assert(H.wait); net_order(&net[0], ORDER_REMOVE | s); run(3500); assert(!H.wait && humans(&H) == 3 && H.news == 2);
    cut[2] = 0; run(2000); assert(net[2].status == NET_OUT && humans(&H) == 3); net_join(&net[2], air_send, &ids[2], 2, 102); run(1500); assert(net[2].status == NET_ON && humans(&H) == 4); all_same("removed while gone: told when back, can join again");
    net_order(&net[0], ORDER_REMOVE | seat_of(3)); run(1000); assert(net[3].status == NET_OUT && humans(&H) == 3); run(5000); assert(humans(&H) == 3); all_same("removed: doesn't come back by itself");
    cut[1] = 1; run(2500); net_order(&net[0], ORDER_LOBBY); run(500); assert(H.phase == LOBBY && !H.wait && H.gone); cut[1] = 0; run(1500); assert(!H.gone && humans(&H) == 3 && H.phase == LOBBY); all_same("back to the lobby while someone is gone");

    begin(3, 0, ok); start(); until(PLAY); run(1000); s = seat_of(1); // START (0150): only the boss (here the room starter, who picked the game) pauses it for everyone
    t = H.m.tick; ask(1, BTN_PAUSE); run(600); assert(!H.pause && H.m.tick > t + 20); // a guest: only their own menu, the game goes on
    ask(0, BTN_PAUSE); run(400); assert(H.pause == 1 && net[2].live.pause == 1); t = H.m.tick; run(60000); assert(H.m.tick == t);
    ask(1, BTN_GO); ask(2, BTN_GO); run(1000); assert(H.pause == 1); ask(0, BTN_GO); run(1000); assert(!H.pause && H.thaw && H.m.tick == t); run(2000); assert(H.m.tick > t);
    ask(0, BTN_PAUSE); run(400); assert(H.pause == 1); ask(0, BTN_GO); run(400); assert(!H.pause); run(2500); net_leave(&net[1]); run(400); assert(!H.pause && H.phase == PLAY);
    all_same("START: only the boss pauses for everyone and goes on; a guest's START is their own menu");
    run(2500); fresh(); net_leave(&net[2]); run(500); assert(!waited && H.phase == FINISH && H.news == 1); until(RESULT); until(LOBBY); all_same("leaving on purpose: no pause, and the result with too few people");

    for (int k = 0; k < 2; k++) { // gone in the lobby, the how-to, the teams, the results
        begin(3, k ? 2 : 0, ok); s = seat_of(1); cut[1] = 1; run(5000); assert(humans(&H) == 3 && H.gone == 1 << s); cut[1] = 0; run(1500); assert(!H.gone && H.phase == LOBBY);
        tap(0, BTN_A); // the cabinet
        if (k) { for (int q = 0; q < 3; q++) tap(0, BTN_RIGHT); tap(0, BTN_A); tap(0, BTN_RIGHT); } // Choose teams
        lazy[1] = 1; press[0] = BTN_A; press_for[0] = 8; run(3400);
        assert(H.phase == (k ? TEAMS : HOWTO));
        cut[1] = 1; run(60000); assert(H.phase == (k ? TEAMS : HOWTO) && waits(&H) == 1 << s); lazy[1] = 0; cut[1] = 0; until(PLAY); assert(!H.wait && H.m.here[s]);
        until(FINISH); lazy[1] = 1; lazy[0] = 1; until(RESULT); cut[1] = 1; run(60000); assert(H.phase == RESULT && waits(&H) == 1 && H.boss == 0); lazy[0] = 0; until(LOBBY); cut[1] = 0; lazy[1] = 0; run(3000);
        all_same(k ? "gone in the lobby and the teams; the results only wait for who picked (0145)" : "gone in the lobby and the how-to; the results only wait for who picked (0145)");
    }
    begin(3, 0, ok); s = seat_of(1); start(); lazy[1] = 1; run(30000); assert(H.phase == HOWTO); net_order(&net[0], ORDER_GO); run(500); assert(H.phase == COUNT && !H.seat[s].stand); until(RESULT); lazy[0] = 1; run(60000); assert(H.phase == RESULT); lazy[0] = 0; until(LOBBY); all_same("the host starts from the how-to (0152: nobody becomes a CPU for not pressing A); the results wait for them only");

    begin(4, game_count, ok); start(); // Party Mode, someone gone in every kind of screen
    s = seat_of(3); until(HOWTO); lazy[3] = 1; cut[3] = 1; run(5000); assert(H.phase == HOWTO); lazy[3] = 0; cut[3] = 0; until(PLAY); run(3000); cut[3] = 1; run(4000); assert(H.wait == 1 << s); cut[3] = 0; until(RESULT); points = H.seat[s].points;
    lazy[3] = 1; cut[3] = 1; lazy[0] = 1; run(20000); assert(H.phase == RESULT && H.party_at == 0 && waits(&H) == 1); // Party Mode's pages between games: only the picker goes on (0145), not someone who is gone
    cut[3] = 0; move_house(3); run(2000); lazy[0] = 0; until(HOWTO); lazy[3] = 0; until(PLAY); assert(H.party_at == 1 && H.seat[s].points == points && H.m.here[s]);
    cut[3] = 1; run(3000); net_order(&net[0], ORDER_CPU | s); until(RESULT); until(PLAY); assert(H.party_at == 2 && H.seat[s].stand); cut[3] = 0; until(PODIUM); lazy[2] = lazy[0] = 1; run(90000); assert(H.phase == PODIUM && waits(&H) == 1); lazy[0] = 0; until(LOBBY); lazy[2] = 0; // the podium too: only the picker
    all_same("Party Mode: gone in the how-to, the game and the results");

    begin(4, 0, ok); start(); until(PLAY); // the host is the one who is gone
    for (int k = 0; k < 4; k++) { cut[0] = 1; run(4000); assert(net[1].lost && net[2].lost && H.wait); cut[0] = 0; run(4500); assert(!H.wait && !net[1].lost && humans(&H) == 4 && !told_cpu); }
    all_same("the host's own connection, 4 times: everyone waits, no CPUs");

    begin(2, 0, good); net_join(&net[2], air_send, &ids[2], 7, 101); n_dev = 3; run(6000); assert(humans(&H) == 3 && seat_of(1) != seat_of(2)); all_same("two copies of one SD card");

    begin(2, 1, ok); start(); until(PLAY); lazy[0] = lazy[1] = 1; run(15 * 60000); assert(H.phase != PLAY || H.m.score[0] + H.m.score[1] > 0); all_same("Ping Pong: 15 minutes without a button: a CPU serves for them after 20 s (0150), it goes on");

    begin(10, 0, bad); start(); until(PLAY); fresh();
    cut[4] = cut[7] = 1; run(4000); assert(H.wait == (1 << seat_of(4) | 1 << seat_of(7))); cut[4] = 0; run(2500); assert(H.wait == 1 << seat_of(7)); move_house(7); cut[7] = 0; run(6000); assert(!H.wait && humans(&H) == 10);
    all_same("10 players on bad Wi-Fi, two gone at once");

    for (int round = 0; round < (getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 12); round++) { // anything, at any moment
        static const int orders[] = { ORDER_CPU, ORDER_REMOVE, ORDER_WITHOUT, ORDER_LOBBY, ORDER_GO };
        int srv = round % 4 == 3, n = 2 + roll(7) + srv; // every 4th round on a Park server: device 0 has no seat
        server_room = srv; begin(n, round % 3 == 2 ? game_count : round % 6 == 3 && game_count > 3 ? 3 : round % 3 * 2, round & 1 ? bad : ok); server_room = 0; // 0152 (fixer): every other Stop the Clock round is Snow Volleyball
        for (int k = 0; k < 120; k++) {
            int i = 1 + roll(n - 1), what = roll(12), boss = srv ? boss_dev() : 0;
            if (what < 4) cut[i] ^= 1;
            if (what == 4) move_house(i);
            if (what == 5) { int v = roll(2) ? BTN_PAUSE : BTN_GO; if (roll(2)) ask(i, v); else { press[i] = v; press_for[i] = 12; } } // as core.c sends it (0150), or only 12 frames
            if (what == 6 && boss >= 0) { int v = roll(2) ? BTN_PAUSE : BTN_GO; if (roll(2)) ask(boss, v); else { press[boss] = v; press_for[boss] = 12; } }
            if (what == 7 && !srv) net_order(&net[0], orders[roll(5)] | i);
            if (what == 7 && srv && boss > 0) ask(boss, BTN_CMD | orders[roll(5)] | (net[i].seat >= 0 ? net[i].seat : 0)); // the boss's orders as commands
            if (what == 8) { if (roll(2)) net_leave(&net[i]); net_join(&net[i], air_send, &ids[i], i, 100 + i); }
            if (what == 9) lazy[i] ^= 1;
            if (what == 10) cut[0] = !roll(3);
            if (what == 11) { int v = WISH(roll(3)); if (!roll(3)) v = BTN_WISH | roll(63); if (roll(2)) ask(i, v); else { press[i] = v; press_for[i] = 12; } if (!roll(4)) ask(i, roll(2) ? CMD_ALIVE : CMD_TAKE); }
            int l = srv ? dev_of(0) : 0;
            if (H.phase == LOBBY && roll(2) && l >= 0) { press[l] = BTN_A; press_for[l] = 8; }
            run(roll(3000));
        }
        memset(cut, 0, sizeof cut); memset(lazy, 0, sizeof lazy); run(3000);
        for (int i = 1; i < n; i++) if (net[i].status != NET_ON) net_join(&net[i], air_send, &ids[i], i, 100 + i);
        run(6000);
        if (H.gone || H.wait || humans(&H) != n - srv) { printf("round %d%s: %d of %d people, gone %x, waits for %x\n", round, srv ? " (Park server)" : "", humans(&H), n - srv, (int)H.gone, (int)H.wait); for (int i = 0; i < n; i++) printf("  %d: status %d seat %d lost %d stalled %d final %d live %d base %d resyncs %d drift %.1f\n", i, net[i].status, net[i].seat, net[i].lost, net[i].stalled, net[i].final, net[i].livef, net[i].basef, net[i].resyncs, net[i].drift); exit(1); }
        int boss = srv ? boss_dev() : 0; assert(boss >= 0);
        ask(boss, BTN_GO); run(4000); assert(!H.pause && !H.thaw);
        until(H.phase == LOBBY ? LOBBY : H.party_at >= 0 ? PODIUM : RESULT);
        all_same(srv ? "chaos on a Park server" : "chaos");
    }
}
static void wish_(int i, int b) { press[i] = b; press_for[i] = 12; run(500); }
static int wants(int i) { for (int k = 1; k < n_dev; k++) if (net[k].status == NET_ON) assert(net[k].live.seat[seat_of(i)].wish == H.seat[seat_of(i)].wish); return H.seat[seat_of(i)].wish - 1; } // the same on every device. -1: nothing
static void wish_stories(void) { // Stop the Clock 0, Ping Pong 1 (2 to 10 people, 0146), Ice Hockey 2
    struct Wifi ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin(4, 0, ok);
    wish_(1, WISH(2)); assert(wants(1) == 2 && top_wish(&H) == 2); wish_(1, WISH(PARTY)); assert(wants(1) == PARTY && top_wish(&H) == PARTY); wish_(1, NO_WISH); assert(wants(1) < 0 && top_wish(&H) < 0);
    wish_(0, WISH(2)); wish_(2, WISH(0 | ENDLESS)); wish_(3, WISH(20)); assert(wants(0) == 2 && wants(2) < 0 && wants(3) < 0); wish_(0, NO_WISH); assert(wants(0) < 0); // the room starter too (0145); games that don't exist
    wish_(1, WISH(1)); wish_(2, WISH(1)); wish_(3, WISH(2)); assert(wants(1) == 1 && top_wish(&H) == 1 && H.phase == LOBBY && !H.game && !H.picking && !H.focus && H.seat[1].locked); // Ping Pong fits 4 people since 0146: two wish it
    all_same("wishes: set, moved, taken back; nothing else changes");
    int s = seat_of(3); cut[3] = 1; run(5000); assert(H.gone && wants(3) == 2); cut[3] = 0; run(1500); assert(seat_of(3) == s && wants(3) == 2);
    cut[3] = 1; run(5000); move_house(3); cut[3] = 0; run(2000); assert(!H.gone && wants(3) == 2); all_same("a wish stays when the connection drops");
    net_leave(&net[3]); run(500); assert(top_wish(&H) == 1); // 1 and 2 still wish Ping Pong (fits 3 since 0146)
    net_join(&net[3], air_send, &ids[3], 3, 103); run(1500); assert(humans(&H) == 4 && wants(3) < 0); all_same("a wish goes when they leave");
    wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); lazy[1] = 1;
    tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(30); press[1] = WISH(19); press_for[1] = 60; run(6000); assert(H.phase == HOWTO && !H.seat[seat_of(1)].page && !H.seat[seat_of(1)].ready && wants(1) == 0); // still sending a wish when the host starts: not a button
    lazy[1] = 0; until(PLAY); run(300); assert(wants(1) < 0 && wants(2) == 2 && wants(3) == PARTY); until(LOBBY); assert(wants(2) == 2); all_same("a wish goes once the game was played");
    begin(4, PARTY, ok); wish_(1, WISH(0)); wish_(2, WISH(2)); wish_(3, WISH(PARTY)); start(); until(PLAY); run(300); assert(wants(3) < 0 && (wants(1) < 0) == !H.game && (wants(2) < 0) == (H.game == 2)); all_same("Party Mode, and the games in it");
    begin(10, 0, bad); for (int i = 1; i < 10; i++) { press[i] = WISH(i % 3 ? 2 : PARTY); press_for[i] = 12; } run(2000); for (int i = 1; i < 10; i++) assert(wants(i) == (i % 3 ? 2 : PARTY));
    assert(top_wish(&H) == 2); cut[4] = 1; run(4000); for (int i = 1; i < 10; i += 2) { press[i] = NO_WISH; press_for[i] = 12; } run(2000); cut[4] = 0; run(3000); assert(wants(4) == 2 && wants(5) < 0 && wants(6) == PARTY); all_same("10 people wish at once on bad Wi-Fi");
}
static void pingpong_teams(void) { // Ping Pong in teams (0146): 3 against 3 pick their partners at the same moment on bad Wi-Fi, then CPUs play for everyone but the host
    struct Wifi bad = { 15, 50, 10, 100 };
    int g = -1;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) g = k;
    if (g < 0) return;
    begin(6, g, bad); start(); until(PLAY); run(1000); assert(H.m.teams && H.phase == PLAY && !H.m.over);
    for (int i = 0; i < 6; i++) { press[i] = BTN_A; press_for[i] = 20; }
    run(3000); all_same("Ping Pong in teams: everyone picks at once on bad Wi-Fi");
    for (int i = 1; i < 6; i++) lazy[i] = 1;
    run(500); // their last taps are on their way: a press that arrives after the order would end the CPU's turn at once
    for (int i = 1; i < 6; i++) { net_order(&net[0], ORDER_CPU | seat_of(i)); run(300); }
    for (int k = 0; k < 3000 && H.phase != FINISH && H.phase != RESULT; k++) { press[0] = k & 1 ? BTN_A : 0; press_for[0] = 30; run(500); } // the host serves now and then
    until(RESULT); assert(H.m.teams && count_here(&H.m) == 6);
    all_same("Ping Pong in teams: CPUs play for five, every match ends");
    for (int n = 2; n <= 3; n++) { // Party Mode has Ping Pong since 0146: 2 people 1 v 1, 3 in teams with a CPU; it never stalls the party
        int played = 0;
        begin(n, game_count, (struct Wifi){ 6, 20, 2, 400 }); start();
        for (int k = 0; k < 20000 && H.phase != PODIUM; k++) { run(100); if (H.phase == PLAY && H.game == g) { played = 1; assert(H.m.teams == (n > 2)); } }
        assert(played && H.phase == PODIUM);
        all_same(n > 2 ? "Party Mode: Ping Pong in teams for 3" : "Party Mode: Ping Pong 1 v 1 for 2");
    }
}
// Ping Pong's pick screen and leavers (0146), on the game alone. PongHead: the start of games/pingpong.c's Pong (keep it the same)
typedef struct { int32_t stage, timer, tables, hold, holder, finish; int8_t table[MAXP], cur[MAXP], watch[MAXP]; } PongHead;
static void pong_frame(const GameDef *d, void *st, Match *m, const uint16_t *b) { // b: people's buttons; CPUs (and nobody) by d->cpu
    for (int p = 0; p < MAXP; p++) { int now = !m->here[p] ? 0 : b ? b[p] : d->cpu(st, m, p); m->pressed[p] = now & ~m->held[p]; m->held[p] = now; m->lag[p] = 0; }
    d->step(st, m); m->tick++;
}
static void pong_picks(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    uint16_t none[MAXP] = { 0 }, b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 4242; m.luck = 77; m.teams = 1; m.players = 6;
    for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2, 4; blue 1, 3, 5
    d->start(st, &m);
    for (int f = 0; f < 30; f++) pong_frame(d, st, &m, none);
    assert(P->stage == 0 && P->cur[0] == 1 && P->cur[2] == 3 && P->cur[4] == 5); // everyone points at someone on the other team
    memcpy(b, none, sizeof b); b[2] = BTN_UP; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); assert(P->cur[2] == 1); // 2 moves onto 1 too
    memcpy(b, none, sizeof b); b[0] = b[2] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); // the same frame: the lower seat gets 1
    assert(P->table[0] >= 0 && P->table[0] == P->table[1] && P->table[2] < 0 && P->cur[2] == 1); // 2 lost the race: nothing, the cursor stays on 1
    memcpy(b, none, sizeof b); b[2] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none);
    assert(P->table[2] < 0 && P->cur[2] == 1 && P->tables == 1); // a late press at someone taken: still nothing
    assert(P->cur[5] == 0); // 5 pointed at 0, who is taken now: the cursor stays there
    memcpy(b, none, sizeof b); b[5] = BTN_A; b[2] = BTN_DOWN; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); // 5 picks 0 anyway (a miss) while 2 moves on to 3
    assert(P->table[5] < 0 && P->cur[5] == 0 && P->table[2] < 0 && P->cur[2] == 3);
    m.here[5] = 0; pong_frame(d, st, &m, none); // 4 pointed at 5, who leaves: the cursor moves by itself (to 3), and A right after doesn't pick
    assert(P->cur[4] == 3 && P->stage == 0);
    memcpy(b, none, sizeof b); b[4] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none); assert(P->table[4] < 0);
    memcpy(b, none, sizeof b); b[2] = BTN_A; pong_frame(d, st, &m, b); // 2 and 3: the last free pair on blue. 4 is left over: a CPU plays for 5, who left
    assert(P->stage != 0 && P->tables == 3 && P->table[2] == P->table[3] && P->table[4] >= 0 && P->table[4] == P->table[5]);
    for (int f = 0; f < 60 * 60 * 30 && !m.over; f++) { if (f == 600) m.here[1] = 0; pong_frame(d, st, &m, NULL); } // 1 leaves mid-match: a CPU finishes it
    assert(m.over && m.score[0] == m.score[2] && m.score[1] == m.score[3] && m.score[0] / 4096 + m.score[1] / 4096 == 3); // every match ended and counted
    printf("  ok: Ping Pong picks: a lost race is a miss, the cursor stays; a CPU plays for who left, also in the middle of a match\n");
}
static void pong_hold(void) { // "Hold A: Pair the rest" belongs to the boss (m->boss, 0145), not to seat 0: Dad holding A to pick someone pairs nobody else
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    uint16_t none[MAXP] = { 0 }, b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 99; m.luck = 5; m.teams = 1; m.players = 10; m.boss = 3; // a guest picked the game
    for (int p = 0; p < 10; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; }
    d->start(st, &m);
    for (int f = 0; f < 30; f++) pong_frame(d, st, &m, none);
    memcpy(b, none, sizeof b); b[0] = BTN_A;
    for (int f = 0; f < 200; f++) pong_frame(d, st, &m, b); // seat 0 picks someone and keeps holding A: only their own pair
    assert(P->stage == 0 && P->tables == 1 && P->table[0] >= 0 && !P->hold);
    memcpy(b, none, sizeof b); b[3] = BTN_A;
    for (int f = 0; f < 60; f++) pong_frame(d, st, &m, b); // the boss picks too, and holds
    assert(P->stage == 0 && P->tables == 2 && P->table[3] >= 0 && P->hold == 60);
    m.boss = 5; pong_frame(d, st, &m, b); assert(!P->hold && P->holder == 5); // the powers moved (3 dropped them): 3's hold no longer counts
    m.boss = 3; for (int f = 0; f < 10; f++) pong_frame(d, st, &m, b); assert(!P->hold); // back to 3, still holding: it needs a new press
    pong_frame(d, st, &m, none);
    for (int f = 0; f < 89; f++) pong_frame(d, st, &m, b);
    assert(P->stage == 0 && P->tables == 2);
    pong_frame(d, st, &m, b); // HOLD_PAIR (90) frames: the rest at random
    assert(P->stage != 0 && P->tables == 5);
    for (int p = 0; p < 10; p++) assert(P->table[p] >= 0);
    printf("  ok: Ping Pong: the boss (not seat 0) holds A to pair the rest; a new boss starts again\n");
}
// 0148: after your match you watch a match still on, and the boss (only after their own match) holds A: CPUs finish the other matches from the score as it is.
// Seat 1 is a person who only taps Left now and then: their match waits for their serve (0150: a server who presses something is waited for), so it is still
// on when the boss holds A (0168: since the CPU plays like Medium, a person who never presses lost before the boss's match was over)
static void pong_mixed(const GameDef *d, void *st, Match *m, const int *b) { // b[p] < 0: a CPU
    for (int p = 0; p < MAXP; p++) { int now = !m->here[p] ? 0 : b[p] < 0 ? d->cpu(st, m, p) : b[p]; m->pressed[p] = now & ~m->held[p]; m->held[p] = now; m->lag[p] = 0; }
    d->step(st, m); m->tick++;
}
static void pong_finish(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    int b[MAXP];
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 31; m.luck = 8; m.teams = 1; m.players = 6; m.boss = 0;
    for (int p = 0; p < MAXP; p++) b[p] = p < 6 ? -1 : 0;
    for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2, 4; blue 1, 3, 5
    d->start(st, &m);
    b[1] = 0; for (int f = 0; f < 30; f++) pong_mixed(d, st, &m, b);
    b[1] = BTN_A; pong_mixed(d, st, &m, b); b[1] = 0; pong_mixed(d, st, &m, b); // 1 picks 2; the CPUs pair up by themselves
    assert(P->stage != 0 && P->tables == 3 && P->table[1] == P->table[2] && P->table[0] != P->table[1]);
    int f = 0;
    for (; f < 60 * 60 * 20 && P->watch[0] < 0; f++) { b[1] = f % 600 == 300 ? BTN_LEFT : 0; pong_mixed(d, st, &m, b); } // a CPU plays the boss's match
    assert(P->watch[0] >= 0 && !m.over && !P->finish);
    assert(P->watch[0] != P->table[0]); // a match is still on (at least 1's): they watch one of those, not their own finished table
    b[0] = BTN_A; for (int k = 0; k < 89; k++) pong_mixed(d, st, &m, b);
    assert(!P->finish && P->hold == 89);
    pong_mixed(d, st, &m, b); assert(P->finish && P->watch[1] == P->table[1]); // HOLD_PAIR frames: CPUs finish; 1 now watches their own table
    b[0] = 0;
    for (f = 0; f < 60 * 60 * 20 && !m.over; f++) pong_mixed(d, st, &m, b);
    assert(m.over && m.score[0] / 4096 + m.score[1] / 4096 == 3); // every match ended (1's too, without a button from 1: a CPU serves for them) and counted
    printf("  ok: Ping Pong: you watch a match still on, and only the boss after their match lets CPUs finish the rest\n");
}
// 0150 (second audit): Ping Pong never waits for ever. 20 s without a button from the one who serves (or who still has to pick) and a CPU does it for them.
// PongFull/TableHead: the start of games/pingpong.c's Pong and Table (keep them the same)
typedef struct { uint32_t seed; int32_t seat[2], tick, phase, timer, server, first, winner, score[2]; } TableHead;
typedef struct { int32_t stage, timer, tables, hold, holder, finish; int8_t table[MAXP], cur[MAXP], watch[MAXP], bot[MAXP], jump[MAXP], in[MAXP]; int32_t wins[2], points[2]; TableHead t0; } PongFull;
static void pong_idle(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongFull *P = (const PongFull *)st;
    const TableHead *T = &P->t0;
    uint16_t none[MAXP] = { 0 }, b[MAXP];
    for (int poke = 0; poke < 2; poke++) { // 1 v 1, nobody presses anything (poke: the server taps Left every 10 s, so they're there, just slow)
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
        m.seed = 555 + poke; m.luck = 3; m.players = 2; m.here[0] = m.here[1] = 1; m.who[0] = 0; m.who[1] = 1;
        d->start(st, &m);
        int f = 0, served = -1, server = T->seat[T->server];
        for (; f < 60 * 60 && served < 0; f++) {
            memcpy(b, none, sizeof b);
            if (poke && f % 600 == 300) b[server] = BTN_LEFT;
            pong_frame(d, st, &m, b);
            if (T->phase != 0) served = f; // SERVE is 0
        }
        if (poke) assert(served < 0); // they press something now and then: it waits, as before
        else assert(served >= 1190 && served < 1200 + 300); // a CPU served for them after 20 s
        if (!poke) printf("  ok: Ping Pong: nobody serves for 20 s: a CPU serves for them (after %.1f s); a server who presses something now and then is waited for\n", served / 60.0);
    }
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem); // the pick screen, 3 against 3: 0 picks 1, nobody else presses anything
    m.seed = 4243; m.luck = 7; m.teams = 1; m.players = 6;
    for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; }
    m.boss = 4; // and the boss is idle too, so nobody holds A
    d->start(st, &m);
    for (int f = 0; f < 30; f++) pong_frame(d, st, &m, none);
    memcpy(b, none, sizeof b); b[0] = BTN_A; pong_frame(d, st, &m, b); pong_frame(d, st, &m, none);
    assert(P->table[0] >= 0 && P->table[0] == P->table[1] && P->stage == 0);
    int f = 32;
    for (; f < 1190; f++) pong_frame(d, st, &m, none);
    assert(P->stage == 0 && P->tables == 1); // still picking
    for (; f < 1300 && P->stage == 0; f++) pong_frame(d, st, &m, none);
    assert(P->stage != 0 && P->tables == 3);
    printf("  ok: Ping Pong's pick screen: who presses nothing for 20 s is paired by a CPU (at %.1f s)\n", f / 60.0);
}
// 0155, 0168: Ping Pong's CPU attacks an easy ball (a plain return it needn't run far for) with a power shot, as Christmas Park's Medium CPU does. Since 0168
// against a person and against a CPU alike, at any score. The person here is the how-to's player (plain returns only), seat 1 a CPU (12 matches).
// Mode 1: against a CPU (Match.cpus). Mode 2: the person leaves after 30 s (here[0] 0: a CPU plays for them). Every match ends
static void pong_attack(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    const TableHead *T = &((const PongFull *)mem)->t0;
    long held[3] = { 0 }, pts[3][2] = { { 0 } };
    for (int mode = 0; mode < 3; mode++) for (int luck = 1; luck <= 12; luck++) {
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
        m.seed = 900 + luck; m.luck = luck; m.players = 2; m.here[0] = m.here[1] = 1; m.who[0] = 0; m.who[1] = 1; m.cpus = mode == 1 ? 3 : 2;
        d->start(mem, &m);
        int left_at = -1; // mode 2: the score when they left
        for (int f = 0; f < 60 * 60 * 15 && !m.over; f++) {
            if (mode == 2 && f == 60 * 30) { m.here[0] = 0; left_at = T->score[0] + T->score[1]; }
            for (int p = 0; p < 2; p++) { int now = p ? d->cpu(mem, &m, 1) : m.here[0] ? d->demo(mem, &m, 0, 0) : 0; m.pressed[p] = now & ~m.held[p]; m.held[p] = now; m.lag[p] = 0; }
            int counts = mode < 2 || (left_at >= 0 && T->score[0] + T->score[1] > left_at); // mode 2: from the first point after they left
            if (counts && T->phase == 1 && m.held[1] & (BTN_A | BTN_B)) held[mode]++; // RALLY: the CPU holds A or B for a power shot
            d->step(mem, &m); m.tick++;
        }
        assert(m.over); // every match ends
        pts[mode][0] += T->score[0]; pts[mode][1] += T->score[1];
    }
    assert(held[0] > 0 && held[1] > 0 && held[2] > 0);
    printf("  ok: Ping Pong's CPU attacks easy balls against everyone (0168): it held A/B %ld frames against a person, %ld against a CPU, %ld after the person left; the how-to player won %ld of %ld points\n", held[0], held[1], held[2], pts[0][0], pts[0][0] + pts[0][1]);
}
// 0168 (Charly): nobody waits for matches only CPUs play. 3 against 3: seats 0 and 1 are people (played here by the CPU's buttons, but not CPUs: Match.cpus),
// the other four the room's CPUs. While a person still plays, nothing is skipped; once both people's matches are over, the CPU-only matches still on finish by
// themselves within a few seconds (Pong.finish), every match counts. Then: everyone a CPU from the start (all on a break): every match is over at once
static void pong_skip(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Ping Pong")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    void *st = mem;
    const PongHead *P = (const PongHead *)st;
    int b[MAXP];
    for (int all = 0; all < 2; all++) for (int luck = 1; luck <= 6; luck++) {
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
        m.seed = 4000 + luck; m.luck = luck; m.teams = 1; m.players = 6; m.boss = 0; m.cpus = all ? 0x3F : 0x3C;
        for (int p = 0; p < MAXP; p++) b[p] = p < 6 ? -1 : 0;
        for (int p = 0; p < 6; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; }
        d->start(st, &m);
        int f = 0, people_done = -1, matches = -1;
        for (; f < 60 * 60 * 30 && !m.over; f++) {
            pong_mixed(d, st, &m, b);
            if (P->stage == 2 && matches < 0) matches = f; // MATCHES
            if (people_done < 0 && P->stage == 2 && P->watch[0] >= 0 && P->watch[1] >= 0) people_done = f;
            if (!all && people_done < 0) assert(!P->finish); // a person still plays: nothing is skipped (and nobody held A)
        }
        assert(m.over && m.score[0] / 4096 + m.score[1] / 4096 == 3); // every match ended and counted
        int wait = f - (all ? matches : people_done); // everyone a CPU from the start: whole matches from 0-0 at every table, up to about 5 s
        if (wait > (all ? 8 : 4) * 60) { printf("Ping Pong: CPU-only matches took %.1f s to finish by themselves\n", wait / 60.0); exit(1); }
        if (luck == 1) printf("  ok: Ping Pong: CPU-only matches finish by themselves (0168): %.1f s after the %s\n", wait / 60.0, all ? "start, everyone a CPU" : "people's matches ended");
    }
}
// Curling 2 v 2 (version 24): each person throws 2 stones in a row, the teams taking turns; someone who leaves: the teammate throws the rest.
// CurlHead: the start of games/curling.c's Curl (keep it the same)
typedef struct { int32_t phase, t, end, turn, turns, lead, thrower; } CurlHead;
static int curl_game(const GameDef *d, int setup, int idle, int leave_at, int threw[2][16], int *left) { // setup: m->setup (1: 8 stones a team, 0157). idle: nobody presses anything (CPUs neither).
                                                                                                         // leave_at: in end 0 at this turn, the thrower leaves while aiming (-1: nobody). Returns who left
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    static const uint16_t none[MAXP];
    const CurlHead *g = (const CurlHead *)mem;
    memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
    m.seed = 31337; m.luck = 9; m.teams = 1; m.players = 4; m.setup = setup;
    for (int p = 0; p < 4; p++) { m.here[p] = 1; m.who[p] = p; m.team[p] = p & 1; } // red 0, 2; blue 1, 3
    for (int e = 0; e < 2; e++) for (int i = 0; i < 16; i++) threw[e][i] = -1;
    d->start(mem, &m);
    assert(g->turns == (setup ? 16 : 8));
    int gone = -1, was = g->phase, score_seen = 0, skipped = 0;
    for (int f = 0; f < 60 * 60 * 20 && !m.over; f++) {
        if (gone < 0 && leave_at >= 0 && g->end == 0 && g->phase == 0 && g->turn == leave_at && g->t >= 5) { gone = g->thrower; m.here[gone] = 0; } // AIM, before the CPU presses A
        int turn = g->turn, end = g->end;
        pong_frame(d, mem, &m, idle ? none : NULL);
        if (was == 0 && g->phase == 1 && g->end < 2 && g->turn >= 0 && g->turn < 16) threw[g->end][g->turn] = g->thrower; // AIM to SLIDE: they threw
        skipped += was == 0 && (g->turn != turn || g->end != end) && g->phase != 1; // a turn nobody played (20 s)
        score_seen |= g->phase == 2;
        was = g->phase;
        if (g->phase == 0 && g->turn == 0 && g->end < 2) left[g->end] = g->lead; // who threw first in each end
    }
    assert(m.over && score_seen);
    if (idle && skipped != 2 * g->turns) { printf("Curling, nobody plays, %d stones a team: %d turns skipped, not %d\n", setup ? 8 : 4, skipped, 2 * (int)g->turns); exit(1); }
    if (idle) printf("  ok: Curling, %d stones a team, nobody plays: every turn skipped after 20 s, the game ends after %d s\n", setup ? 8 : 4, (int)m.tick / 60);
    return gone;
}
static void curling_pairs(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Curling")) d = games[k];
    if (!d) return;
    for (int setup = 0; setup < 2; setup++) { // 4 stones a team, and 8 (Setup, 0157): 16 throws an end, each of 2 v 2 throws 4, still 2 in a row
        int threw[2][16], lead[2] = { -1, -1 }, turns = setup ? 16 : 8;
        curl_game(d, setup, 0, -1, threw, lead);
        for (int e = 0; e < 2; e++) {
            int n[4] = { 0 };
            for (int i = 0; i < turns; i++) {
                int team = i % 2 ? !lead[e] : lead[e], k = i / 2, want = team + 2 * ((k / 2 + e) % 2); // red 0, 2; blue 1, 3: two in a row, a different one starts each end
                if (threw[e][i] != want) { printf("Curling 2 v 2, %d stones a team: end %d, stone %d thrown by %d, not %d\n", turns / 2, e, i, threw[e][i], want); exit(1); }
                n[want]++;
            }
            for (int p = 0; p < 4; p++) assert(n[p] == turns / 4);
        }
        int gone = curl_game(d, setup, 0, 2, threw, lead), mate = gone ^ 2; // 2 v 2: the teammate is 2 seats away
        assert(gone >= 0 && threw[0][2] == mate); // left while aiming: the teammate throws that same stone
        for (int e = 0; e < 2; e++) for (int i = e ? 0 : 2; i < turns; i++) {
            int team = i % 2 ? !lead[e] : lead[e];
            assert(threw[e][i] >= 0 && threw[e][i] != gone); // no stone skipped
            if (team == (gone & 1)) assert(threw[e][i] == mate);
        }
        curl_game(d, setup, 1, -1, threw, lead);
    }
    printf("  ok: Curling 2 v 2, 4 and 8 stones a team: two stones each in a row; one who leaves while aiming: the teammate throws the rest, every end scores\n");
}
// Snow Brawl's Up+B (version 24): once each time in the air; landing, a hit or the edge gives it back.
// BrawlMan: games/brawl.c's Man (keep it the same; start() is checked against it below)
typedef struct {
    int32_t x, y, vx, vy, cx, cy, out_at, by_at;
    int16_t dmg, lives, face, ground, jumps, lift, drop, stun, safe;
    int16_t atk, atk_t, charge, cool, want_a, hitmask, boost, kos, by, resp, cloud, idle, walking;
    int16_t shield, guard, dizzy, roll, roll_dir, roll_cool, hang, hang_side, regrab, freeze, chain, chain_t, hold_a;
    int16_t throw_cool, drop_wait;
    int16_t age_a, age_up, age_down, age_side;
} BrawlMan;
static void brawl_frame(const GameDef *d, void *st, Match *m, int b0, int b1) { uint16_t b[MAXP] = { b0, b1 }; pong_frame(d, st, m, b); }
static void brawl_start(const GameDef *d, void *st, Match *m) {
    memset(m, 0, sizeof *m); memset(st, 0, GAME_BYTES);
    m->seed = 777; m->luck = 3; m->players = 2;
    for (int p = 0; p < 2; p++) { m->here[p] = 1; m->who[p] = p; }
    d->start(st, m);
    const BrawlMan *q = (const BrawlMan *)st;
    for (int p = 0; p < 2; p++) assert(q[p].lives == 3 && q[p].ground == 1 && q[p].lift == 1 && q[p].by == -1 && (q[p].face == 1 || q[p].face == -1)); // the mirror fits
}
static void brawl_lift(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Snow Brawl")) d = games[k];
    if (!d) return;
    static uint64_t mem[GAME_BYTES / 8];
    static Match m;
    BrawlMan *q = (BrawlMan *)mem;
    brawl_start(d, mem, &m);
    brawl_frame(d, mem, &m, BTN_UP, 0); brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0); // Up+B on the ground
    assert(q[0].vy < 0 && !q[0].lift && !q[0].ground && q[0].atk);
    int f = 0;
    for (; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0); // the rising hit ends in the air
    assert(!q[0].atk && !q[0].ground);
    brawl_frame(d, mem, &m, BTN_UP, 0);
    int vy = q[0].vy;
    brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0); // a second Up+B in the air: the hit, but no lift
    assert(q[0].atk && !q[0].lift && q[0].vy == vy + 52 && !q[0].ground); // only gravity (GRAV)
    for (f = 0; f < 300 && !q[0].ground; f++) brawl_frame(d, mem, &m, 0, 0);
    assert(q[0].ground && q[0].lift); // landing gives it back
    for (f = 0; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0);
    brawl_frame(d, mem, &m, BTN_UP, 0); brawl_frame(d, mem, &m, BTN_UP | BTN_B, 0);
    for (f = 0; f < 30 && q[0].atk; f++) brawl_frame(d, mem, &m, 0, 0);
    assert(!q[0].lift && !q[0].ground && !q[0].atk && !q[0].dmg);
    q[1].x = q[0].x + 6 * ONE; q[1].y = q[0].y; q[1].vx = 0; q[1].vy = q[0].vy; q[1].ground = 0; q[1].atk = 0; q[1].cool = 0; // seat 1 next to them in the air: A, an air hit all around
    brawl_frame(d, mem, &m, 0, BTN_A);
    for (f = 0; f < 20 && !q[0].dmg; f++) { assert(!q[0].ground); brawl_frame(d, mem, &m, 0, 0); }
    assert(q[0].dmg > 0 && q[0].lift); // a hit gives it back
    brawl_start(d, mem, &m); // the edge: falling next to the main floor's left side (240 wide: the floor is 34 to 206)
    q[0].x = (120 - 240 * 36 / 100 - 10) * ONE; q[0].y = (126 + 20) * ONE; q[0].vx = q[0].vy = 0; q[0].ground = 0; q[0].lift = 0;
    brawl_frame(d, mem, &m, 0, 0);
    assert(q[0].hang && q[0].lift); // the edge gives it back
    printf("  ok: Snow Brawl: Up+B lifts once in the air; landing, a hit or the edge gives it back\n");
}
// Snowball Dodge's blizzard (0152): a careful player who stands still and rolls just before each wall reaches them gets through every wall, at every
// spot of the arena. DodgeHead: the start of games/dodge.c's Dodge (keep it the same). Before 0152 a wall came every second and the roll takes 1.5 s
typedef struct { int32_t x, y; int16_t vx, vy; uint8_t kind, warn, bounces, target, owner, sound, zero[2]; } DodgeBall;
typedef struct { int32_t x, y; int8_t dx, dy, look; uint8_t hearts, flip, roll, wait, safe, moving, snowman, hop, ready, warm, soon, zero[2]; } DodgeGuy;
typedef struct { int32_t hw, hh, t, round, blizzard, wins[MAXP], wave, next, out_tick, ending, next_fx, next_puff, heart_x, heart_y, heart, grab, grabbed, wt, kind, kind2, attacks, aimed[MAXP]; DodgeGuy guy[MAXP]; DodgeBall ball[64]; } DodgeHead;
static void dodge_blizzard(void) {
    const GameDef *d = NULL;
    for (int g = 0; g < game_count; g++) if (!strcmp(games[g]->name, "Snowball Dodge")) d = games[g];
    if (!d) return;
    static _Alignas(8) uint8_t st[GAME_BYTES];
    DodgeHead *g = (DodgeHead *)st;
    int walls = 0, worst = 1 << 30, tries = 0;
    for (int n = 2; n <= 10; n += 2) for (int spot = 0; spot < 9; spot++, tries++) { // short rounds (2 people) and one long one; everyone stands still at one of 9 spots
        Match m;
        memset(&m, 0, sizeof m); memset(st, 0, sizeof st);
        m.seed = 901 + spot; m.luck = 5; m.players = n;
        for (int p = 0; p < n; p++) { m.here[p] = 1; m.who[p] = p; }
        d->start(st, &m);
        assert(g->hw == 102 && g->blizzard > 1000 && g->guy[0].hearts >= 2); // the mirror fits
        g->t = g->blizzard - 30; g->wave = 0; g->next = 30; // the blizzard is about to start: no other snowballs
        memset(g->ball, 0, sizeof g->ball);
        for (int p = 0; p < n; p++) { g->guy[p].x = ((spot % 3 - 1) * 80 + p * 3) * ONE; g->guy[p].y = ((spot / 3 - 1) * 45 + p % 2 * 4) * ONE; g->guy[p].dx = g->guy[p].dy = 0; g->guy[p].wait = 0; }
        int hearts[MAXP], last_hit = -1000, arrive[MAXP];
        for (int p = 0; p < n; p++) { hearts[p] = g->guy[p].hearts; arrive[p] = -1000; }
        while (!m.over && !g->ending && g->t < g->blizzard + 16 * 60) {
            uint16_t b[MAXP] = { 0 };
            for (int p = 0; p < n; p++) { // careful: A when a ball would reach them within 6 frames, counting its warning
                const DodgeGuy *u = &g->guy[p];
                int soon = 0;
                for (int i = 0; i < 54; i++) {
                    const DodgeBall *o = &g->ball[i];
                    if (!o->kind) continue;
                    for (int k = o->warn + 1; k <= 6 && !soon; k++) { int fly = k - o->warn, dx = abs(o->x + o->vx * fly - u->x), dy = abs(o->y + o->vy * fly - u->y - ONE); soon = dx < 9 * ONE && dy < 9 * ONE; }
                }
                if (soon && !u->roll) { if (m.tick - arrive[p] > 30 && arrive[p] > 0 && m.tick - arrive[p] < worst) worst = m.tick - arrive[p]; if (m.tick - arrive[p] > 30) arrive[p] = m.tick; }
                b[p] = soon && !u->wait && !u->roll && !(m.held[p] & BTN_A) ? BTN_A : 0;
            }
            pong_frame(d, st, &m, b);
            for (int p = 0; p < n; p++) if (g->guy[p].hearts < hearts[p]) last_hit = g->t;
            if (last_hit == g->t) { printf("Snowball Dodge: a careful player was hit by the blizzard (%d people, spot %d, %d frames into it)\n", n, spot, g->t - g->blizzard); exit(1); }
        }
        walls += g->wave;
    }
    printf("  ok: Snowball Dodge's blizzard: a careful player who rolls just in time gets through all %d walls (%d tries, walls reach someone at least %d frames apart, the roll is back after 90)\n", walls, tries, worst);
}
// Snow Volleyball (rebuilt in version 27, 0152, then redone like Beach Volley Folly's feel): the serve (tap and hold), who touches (anyone but the last, never
// going up, nearest hands then seat), the swing, where touches go, spikes with the crosshair, blocks, the CPUs' late look at the crosshair, lag, and the rules that stay.
// VolleyHead: games/volley.c's Volley (keep it the same; its size is checked below)
typedef struct { int32_t x, d, z, vx, vd, jump, swing, flip, moving, ax, ad, missed; } VPlayer;
typedef struct { int32_t x, d, z, vx, vd, vz, dive; } VBall;
typedef struct {
    int32_t phase, t, time, extra, pts[2], serving, server, turn[2], rallies, hits, overs, late, since, holding, mark, box, waitrel;
    VBall b;
    int32_t on, touches, fast, served, star, last, credit[2], winner, lx, ld, word, wx, wy, wt, wp, boom, seen[MAXP], side[MAXP], hint[MAXP], hintt[MAXP];
    VPlayer s[MAXP];
    int32_t rally, longest, smashes[MAXP], idle, bot, flying, aim[2][32];
    VBall past[16];
    int32_t trail[MAXP][16][2];
} VolleyHead;
enum { V_SERVE, V_RALLY, V_POINT, VW_BUMP = 1, VW_SET, VW_OVER, VW_SPIKE, VW_SERVE, VW_NET, VW_TWICE, VW_OUT, VW_ACE, VW_SMASH, VW_BLOCK, VH_SLOW = 1, VH_FIRST = 2 };
enum { VSWING = 12, VREST = 5, VMISSREST = 20, VGRACE = 8, VMARKV = 192, VG = 18, VSERVET = 40, VGOODZ = 62, VSETZ = 56 };
#define VNET (100 * ONE)
static const GameDef *vd_;
static _Alignas(8) uint8_t vst[GAME_BYTES];
static VolleyHead *const V = (VolleyHead *)vst;
static Match vm;
static void vgame(int red, int blue, int serving) { // red in seats 0.., blue after them; serving: which team serves first
    memset(&vm, 0, sizeof vm); memset(vst, 0, sizeof vst);
    vm.seed = 4711 + red * 10 + blue; vm.luck = 3; vm.teams = 1; vm.players = red + blue;
    for (int p = 0; p < red + blue; p++) { vm.here[p] = 1; vm.who[p] = p; vm.team[p] = p >= red; }
    vd_->start(vst, &vm);
    if (V->serving != serving) { V->serving = serving; V->server = -1; } // step() places a new server
}
static void vframe(const uint16_t *b, int lag) { // people's buttons (NULL: nobody presses anything), everyone's lag
    for (int p = 0; p < MAXP; p++) { int now = vm.here[p] && b ? b[p] : 0; vm.pressed[p] = now & ~vm.held[p]; vm.held[p] = now; vm.lag[p] = vm.here[p] ? lag : 0; }
    vd_->step(vst, &vm); vm.tick++;
}
static void vnone(int frames) { for (int f = 0; f < frames; f++) vframe(NULL, 0); }
static void vshot(const char *dir, const char *name, int me) {
    if (!dir) return;
    char path[600];
    vd_->draw(vst, &vm, me);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", GW, GH);
    for (int i = 0; i < GW * GH; i++) { int c = small[i]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
static int vside(int x) { return x >= VNET; }
static _Alignas(8) uint8_t vkeep[GAME_BYTES]; static Match vkm;
static void vsave(void) { vkm = vm; memcpy(vkeep, vst, sizeof vkeep); }
static void vload(void) { vm = vkm; memcpy(vst, vkeep, sizeof vkeep); }
// Where the ball comes down if nobody touches it (the game itself, played on a copy): x, d, and in how many frames
static int vland(int *x, int *d) {
    static _Alignas(8) uint8_t keep[GAME_BYTES]; Match km = vm; memcpy(keep, vst, sizeof keep);
    int f = 0;
    while (V->phase == V_RALLY && f < 600) { vframe(NULL, 0); f++; }
    *x = V->lx; *d = V->ld;
    memcpy(vst, keep, sizeof keep); vm = km;
    return f;
}
// A perfectly timed A: on a copy, would p touch the ball this frame with A added to b? Then add it
static void vperfect(uint16_t *b, int p) {
    static _Alignas(8) uint8_t keep[GAME_BYTES]; Match km = vm; memcpy(keep, vst, sizeof keep);
    uint16_t t[MAXP]; memcpy(t, b, sizeof t); t[p] |= BTN_A;
    int hits = V->hits; vframe(t, 0);
    int ok = V->hits != hits && V->last == p;
    memcpy(vst, keep, sizeof keep); vm = km;
    if (ok) b[p] |= BTN_A; else b[p] &= ~BTN_A;
}
static void vspot(int t, int pad, int *x, int *d) { // spike_spot() of a player on side t
    int back = t ? BTN_LEFT : BTN_RIGHT, front = t ? BTN_RIGHT : BTN_LEFT, far = pad & back ? 86 : pad & front ? 28 : 60;
    *x = (100 + (t ? -1 : 1) * far) * ONE; *d = (pad & BTN_UP ? 14 : pad & BTN_DOWN ? 88 - 14 : 44) * ONE;
}
static int vjump_z(int age) { int z = 0, v = 600; for (int k = 0; k < age && (k == 0 || z > 0); k++) { v -= abs(v) < 130 ? 12 : 36; z += v; } return z; }
// The server of a fresh game holds A, lets go when the marker is off pixels past the box (lag: buttons that late, the let-go that much later). Returns the frames held.
// off 99: a tap (3 frames)
static int vserve(int off, int pad, int lag) {
    uint16_t b[MAXP] = { 0 };
    vnone(40);
    assert(V->phase == V_SERVE && V->server >= 0);
    int sv = V->server, f = 0;
    b[sv] = BTN_A | pad; vframe(b, lag);
    assert(V->holding);
    if (off == 99) { vframe(b, lag); vframe(b, lag); f = 2; }
    else while (V->mark - lag * VMARKV < V->box + off * ONE && f < 200) { vframe(b, lag); f++; }
    b[sv] = pad; vframe(b, lag);
    return f;
}
// A rally made by hand: red v blue, the ball b on side on after touches touches, last touched by last
static void vrally(int red, int blue, int on, int touches, int last, VBall b) {
    vgame(red, blue, 1); vnone(5);
    V->phase = V_RALLY; V->on = on; V->touches = touches; V->last = last; V->since = vm.tick - 100; V->star = -1; V->b = b;
}
static void vstand(int p, int x, int d) { V->s[p].x = x; V->s[p].d = d; for (int i = 0; i < 8; i++) { V->trail[p][i][0] = x; V->trail[p][i][1] = d; } } // put p there, as if standing there a while (trail[]: a late B jumps from there, 0154)
static int vwhoosh(int p, int from) { int n = 0; for (int k = from; k != vm.next_noise; k = (k + 1) & 15) n += vm.noise[k].id == SFX_WHOOSH && vm.noise[k].who == p; return n; }
static void volley_rules(const char *dir) {
    vd_ = NULL;
    for (int g = 0; g < game_count; g++) if (!strcmp(games[g]->name, "Snow Volleyball")) vd_ = games[g];
    if (!vd_) return;
    const GameDef *d = vd_;
    assert(sizeof(VolleyHead) == (size_t)d->size && d->charge == 1);
    uint16_t b[MAXP];
    // R1: the serve. A tap: a plain serve. Held: in the box a power serve (40 frames, 0167), 5 px off a plain one (apex 62), 15 px off a soft one. Past the top: "Too slow!"
    vgame(1, 1, 0); vserve(99, 0, 0);
    assert(V->phase == V_RALLY && V->word == VW_SERVE && !V->fast && !V->served);
    { int top = 0; while (V->phase == V_RALLY) { if (V->b.z > top) top = V->b.z; vnone(1); } assert(top >= (VGOODZ - 2) * ONE && top <= (VGOODZ + 4) * ONE); }
    vgame(1, 1, 0); vserve(0, 0, 0);
    assert(V->phase == V_RALLY && V->word == VW_ACE && V->fast == 2 && !V->served);
    { int f = 1; while (V->phase == V_RALLY) { vnone(1); f++; } assert(f >= VSERVET - 2 && f <= VSERVET + 2); }
    vgame(1, 1, 0); vserve(5, 0, 0);
    assert(V->word == VW_SERVE && !V->fast && !V->served);
    vgame(1, 1, 0); vserve(-15, 0, 0);
    assert(V->word == VW_SERVE && !V->fast && V->served);
    vgame(1, 1, 0); vnone(40);
    { int sv = V->server, pts = V->pts[0] + V->pts[1]; memset(b, 0, sizeof b); b[sv] = BTN_A;
      for (int f = 0; f < 70; f++) vframe(b, 0);
      assert(V->phase == V_SERVE && !V->holding && V->waitrel && V->hint[sv] == VH_SLOW && V->pts[0] + V->pts[1] == pts);
      vshot(dir, "vl-slow", sv);
      for (int f = 0; f < 30; f++) vframe(b, 0); assert(!V->holding); // still held: nothing
      vnone(1); b[sv] = BTN_A; vframe(b, 0); assert(V->holding); } // let go, then a new hold
    printf("  ok: Volleyball's serve: a tap is a plain serve; held, let go in the box a power serve (40 frames), 5 px off a plain one, 15 px off a soft one; held too long \"Too slow!\"\n");

    // R2: lag. The same let-go (and the same tap) with lag 0 and 4 is the same serve
    for (int off = -15; off <= 5; off += 5) { int q[2]; for (int k = 0; k < 2; k++) { vgame(1, 1, 0); vserve(off, 0, k * 4); q[k] = V->fast * 10 + V->served; } assert(q[0] == q[1]); }
    { int q[2]; for (int k = 0; k < 2; k++) { vgame(1, 1, 0); vserve(99, 0, k * 4); q[k] = V->fast * 10 + V->served + V->word * 100; } assert(q[0] == q[1]); }
    printf("  ok: a let-go or a tap 4 frames late (m->lag 4) gives the same serve\n");

    // R3: every serve goes over and lands inside, near its spot: 9 d-pads x 4 kinds (tap, power, plain, soft) x both sides x two places of the server
    { int worst = 0, n = 0;
      static const int offs[4] = { 99, 0, -5, -15 };
      for (int t = 0; t < 2; t++) for (int at = 0; at < 2; at++) for (int pad = 0; pad < 9; pad++) for (int kind = 0; kind < 4; kind++) {
        int pd = (pad % 3 == 1 ? BTN_LEFT : pad % 3 == 2 ? BTN_RIGHT : 0) | (pad / 3 == 1 ? BTN_UP : pad / 3 == 2 ? BTN_DOWN : 0);
        vgame(2, 2, t); vnone(5); V->s[V->server].d = (44 + (at ? 18 : -18)) * ONE;
        for (int p = 0; p < 4; p++) if (V->side[p] != t) { V->s[p].x = (t ? 6 : 194) * ONE; V->s[p].d = (p & 1 ? 2 : 86) * ONE; } // nobody under it
        vserve(offs[kind], pd, 0);
        int soft = V->served, x, dd, mx, md;
        vspot(t, pd, &x, &dd); vspot(t, 0, &mx, &md);
        if (soft) { x = (x + mx) / 2; dd = (dd + md) / 2; }
        while (V->phase == V_RALLY) vnone(1);
        int e = abs(V->lx - x) > abs(V->ld - dd) ? abs(V->lx - x) : abs(V->ld - dd);
        assert(vside(V->lx) != t && V->lx > 0 && V->lx < 200 * ONE && V->ld > 0 && V->ld < 88 * ONE && V->word != VW_OUT && V->winner == t);
        if (e > worst) worst = e;
        n++;
      }
      assert(worst <= 8 * ONE);
      printf("  ok: %d serves (9 spots, tap, power, plain and soft, both sides, two places): all over the net and inside, at most %d px from their spot\n", n, (worst + ONE - 1) / ONE); }

    // R4: A from the others does nothing; 10 s without buttons it waits. 0152 (fixer): after 20 s without a press from the server a CPU serves for them, like Ping Pong (IDLE_SERVE)
    vgame(2, 2, 0); { int time = V->time; vnone(600); assert(V->phase == V_SERVE && !V->holding && V->time == time - 600);
      memset(b, 0, sizeof b); for (int f = 0; f < 120; f++) { for (int p = 0; p < 4; p++) b[p] = p != V->server && f & 1 ? BTN_A : 0; vframe(b, 0); }
      assert(V->phase == V_SERVE && !V->holding);
      int f = 0; while (V->phase == V_SERVE && V->idle < 1200 && f < 1200) { vnone(1); f++; } // 20 s in all (the others' A doesn't count), then a few more for the CPU's serve
      assert(f >= 1200 - 720 - 2 && f <= 1200 - 720 + 2 && V->phase == V_SERVE); vnone(20); vshot(dir, "vl-idle", V->server);
      f = 0; while (V->phase == V_SERVE && f < 400) { vnone(1); f++; }
      assert(V->phase == V_RALLY && V->idle == 0);
      vgame(2, 2, 0); vnone(40); // a server who presses something now and then is waited for
      for (int k = 0; k < 6; k++) { memset(b, 0, sizeof b); b[V->server] = BTN_UP; vframe(b, 0); vnone(400); }
      assert(V->phase == V_SERVE && V->idle < 1200);
      // a stuck A: "Too slow", then 20 s later a CPU serves
      vgame(2, 2, 0); vnone(40); memset(b, 0, sizeof b); b[V->server] = BTN_A; f = 0; while (V->phase == V_SERVE && f < 1600) { vframe(b, 0); f++; }
      assert(V->phase == V_RALLY && f > 1200); }
    printf("  ok: A from the others does nothing; 20 s without a press from the server: a CPU serves for them (also with A stuck down); .charge is set\n");

    // R5: 3 v 3, everyone runs under it, mashes A every other frame and B now and then, 50 rallies
    { int touches = 0, rallies = 0, crossed = 0, thirds = 0, others = 0, blocks = 0;
      for (int k = 0; rallies < 50 && k < 40; k++) {
        vgame(3, 3, k & 1); vm.seed += k;
        int pending = -1, lk = -1, lx = 0, ld = 0; // after a 3rd touch: the side it must reach
        while (!vm.over && rallies < 50) {
            if (lk != V->hits * 1000 + V->rallies + V->phase * 100000) { lk = V->hits * 1000 + V->rallies + V->phase * 100000; if (V->phase == V_RALLY) vland(&lx, &ld); }
            for (int p = 0; p < 6; p++) { const VPlayer *u = &V->s[p]; int go = V->phase == V_RALLY && vside(lx) == V->side[p] ? (lx > u->x + 2 * ONE ? BTN_RIGHT : lx < u->x - 2 * ONE ? BTN_LEFT : 0) | (ld > u->d + 2 * ONE ? BTN_DOWN : ld < u->d - 2 * ONE ? BTN_UP : 0) : 0;
                b[p] = go | ((vm.tick + p) % (k & 1 ? 90 : 40) == 0 ? BTN_B : (vm.tick + p) & 1 ? BTN_A : 0); } // everyone runs under it and mashes
            if (V->phase == V_SERVE && V->holding && V->mark >= V->box) b[V->server] = 0;
            int hits = V->hits, last = V->last, on = V->on, n = V->touches, vz = V->b.vz, since = V->since, star = V->star, r = V->rallies, phase = V->phase;
            vframe(b, 0);
            if (V->rallies != r) { rallies++; if (pending >= 0) assert(vside(V->lx) == pending || V->word == VW_OUT); pending = -1; }
            if (V->word == VW_NET && V->wt == vm.tick - 1) pending = -1; // the net threw it back: their side may play it again (over again)
            if (V->hits == hits || phase != V_RALLY) continue;
            if (V->word == VW_BLOCK && V->wt == vm.tick - 1) { blocks++; pending = V->touches == 3 ? !V->on : -1; continue; } // a block: back over (a stuff), or a free 1st touch
            touches++;
            int t = V->side[V->last];
            assert(vz - VG <= 0);                                 // coming down
            assert(vm.tick - 1 - since >= 12);                    // 12 frames since the last touch
            assert(!(V->last == last && on == t));                // never twice in a row on a team of three
            assert(V->touches <= 3 && (on != t || V->touches == n + 1 || V->touches == 3));
            others += V->last != star;
            if (pending >= 0) { assert(t == pending); crossed++; pending = -1; }
            if (V->touches == 3) { pending = !t; thirds++; }
        }
      }
      assert(rallies >= 50);
      printf("  ok: mashing A and B in 3 v 3 (%d touches in 50 rallies, %d blocks): never while it goes up, never 12 frames apart, never twice in a row, at most 3 a side, %d by someone who wasn't the star, every 3rd touch went over (%d played on the other side, %d of the rest came down there)\n", touches, blocks, others, crossed, thirds - crossed); }

    // R6: who touches. Anyone of the side, not only the star; never who touched it last; never going up; two at once: the nearest hands, then the lower seat
    { vrally(2, 2, 1, 3, 2, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 46 * ONE; V->s[1].d = 50 * ONE; // seat 0 right under it (the star), seat 1 a step off
      memset(b, 0, sizeof b);
      for (int f = 0; f < 60 && !V->hits; f++) { b[1] = 0; vperfect(b, 1); vframe(b, 0); assert(V->star == 0 || V->hits); }
      assert(V->hits == 1 && V->last == 1);
      // who touched it last can't, however well they swing: it falls by them
      vrally(2, 2, 0, 1, 1, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[1].x = 40 * ONE; V->s[1].d = 44 * ONE; V->s[0].x = 10 * ONE; V->s[0].d = 10 * ONE;
      memset(b, 0, sizeof b);
      for (int f = 0; f < 80 && V->phase == V_RALLY; f++) { b[1] = f % 3 ? 0 : BTN_A; vframe(b, 0); }
      assert(V->phase == V_POINT && V->hits == 0 && V->winner == 1);
      // going up: the ball rises through seat 0's hands while they swing: the touch comes only once it comes down
      vrally(1, 1, 1, 3, 1, (VBall){ 40 * ONE, 44 * ONE, 6 * ONE, 0, 0, 2 * ONE });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
      memset(b, 0, sizeof b);
      { int vz = 0; for (int f = 0; f < 120 && !V->hits && V->phase == V_RALLY; f++) { b[0] = f % 2 ? 0 : BTN_A; vz = V->b.vz; vframe(b, 0); }
        assert(V->hits == 1 && vz - VG <= 0); }
      // two swing on the same frame: as near (mirror places): the lower seat; seat 1 2 px nearer: seat 1
      for (int k = 0; k < 2; k++) {
          vrally(2, 2, 1, 3, 2, (VBall){ 40 * ONE, 44 * ONE, 21 * ONE, 0, 0, 0 });
          V->s[0].x = 40 * ONE; V->s[0].d = 38 * ONE; V->s[1].x = 40 * ONE; V->s[1].d = (k ? 48 : 50) * ONE;
          memset(b, 0, sizeof b); b[0] = b[1] = BTN_A; vframe(b, 0);
          assert(V->hits == 1 && V->last == k); }
      // the star: hysteresis. Right under it, 7 px off: seat 0; as near: stays; 13 px nearer: takes over; the star leaves: someone else
      vrally(2, 2, 1, 3, 2, (VBall){ 40 * ONE, 44 * ONE, 60 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 40 * ONE; V->s[1].d = 51 * ONE;
      vnone(1); assert(V->star == 0);
      V->s[0].d = 37 * ONE; vnone(1); assert(V->star == 0);
      V->star = 1; vnone(1); assert(V->star == 1);
      vrally(2, 2, 1, 3, 2, (VBall){ 40 * ONE, 44 * ONE, 60 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 40 * ONE; V->s[1].x = 40 * ONE; V->s[1].d = 48 * ONE;
      int changes = 0, was; vnone(1); was = V->star;
      for (int f = 0; f < 60; f++) { vnone(1); changes += V->star != was; was = V->star; V->b.z = 60 * ONE; V->b.vz = 0; }
      assert(changes <= 1);
      int other = !V->star; V->s[other].d = 44 * ONE; V->s[V->star].d = 62 * ONE; vnone(1); assert(V->star == other);
      V->b.z = 60 * ONE; V->b.vz = 0; vm.here[V->star] = 0; vnone(1); assert(V->star == !other && vm.here[V->star]); vm.here[other] = 1; }
    printf("  ok: anyone of the side touches (not only the star); who touched it last can't; never while it goes up; two swinging at once: the nearer hands, as near the lower seat; the star stays when two stand as near, moves to someone 10 px nearer\n");

    // R7: the swing. A at once: a swing of 11 frames, with a sound, also when it misses; too early it misses; a press during the swing or its rest starts nothing
    { vrally(1, 1, 1, 3, 1, (VBall){ 40 * ONE, 44 * ONE, 260 * ONE, 0, 0, 0 }); // high: two swings and their rests are over before it comes down
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
      memset(b, 0, sizeof b);
      int from = vm.next_noise; b[0] = BTN_A; vframe(b, 0); assert(V->s[0].swing == VSWING + VREST && vwhoosh(0, from) == 1);
      for (int f = 1; f <= VSWING + VREST; f++) { b[0] = f & 1 ? 0 : BTN_A; from = vm.next_noise; vframe(b, 0); assert(vwhoosh(0, from) == 0); } // during the swing and its rest: nothing, nothing waits (0157)
      assert(V->s[0].swing == 0); // a first miss: the plain rest
      from = vm.next_noise; b[0] = BTN_A; vframe(b, 0); assert(V->s[0].swing == VSWING + VREST && vwhoosh(0, from) == 1); // a quick retry swings
      for (int f = 1; f < VSWING + VMISSREST; f++) { b[0] = f & 1 ? 0 : BTN_A; from = vm.next_noise; vframe(b, 0); assert(vwhoosh(0, from) == 0); } // a second miss soon after: the long rest (mashing, 0157)
      assert(V->s[0].swing == -1);
      b[0] = 0; vframe(b, 0); assert(V->s[0].swing == 0);
      from = vm.next_noise; b[0] = BTN_A; vframe(b, 0); b[0] = 0; assert(V->s[0].swing == VSWING + VREST && vwhoosh(0, from) == 1); // free again: a swing
      while (V->s[0].swing) vnone(1);
      assert(!V->hits); // too early: the swings were over before the ball came down
      while (!V->hits && V->phase == V_RALLY) { vperfect(b, 0); from = vm.next_noise; vframe(b, 0); }
      assert(V->hits == 1 && V->word == VW_BUMP && vwhoosh(0, from) == 1); }
    { vrally(1, 1, 1, 3, 1, (VBall){ 40 * ONE, 44 * ONE, 90 * ONE, 0, 0, 0 }); // an A only during the swing itself: nothing waits
      memset(b, 0, sizeof b); b[0] = BTN_A; vframe(b, 0); b[0] = 0; vnone(4); b[0] = BTN_A; vframe(b, 0); b[0] = 0;
      int from = vm.next_noise; for (int f = 0; f < VSWING + VMISSREST; f++) vframe(b, 0); assert(vwhoosh(0, from) == 0 && V->s[0].swing == 0); }
    { vrally(1, 1, 1, 3, 1, (VBall){ 20 * ONE, 44 * ONE, 16 * ONE, 3 * ONE, 0, 0 }); // 0157: across at head height; a person's A up to 8 frames after it left the reach still plays it, 10 frames after doesn't
      for (int late = 6; late <= 10; late += 4) {
        vrally(1, 1, 1, 3, 1, (VBall){ 20 * ONE, 44 * ONE, 16 * ONE, 3 * ONE, 0, 0 }); V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
        int seen = 0, left = 0; memset(b, 0, sizeof b);
        for (int f = 0; f < 40 && !left; f++) { vnone(1); if (V->seen[0] & 1) seen = 1; else if (seen) left = vm.tick; V->b.vz = 0; V->b.z = 16 * ONE; }
        assert(seen && left && !V->hits);
        for (int f = 1; f < late; f++) { vnone(1); V->b.vz = 0; V->b.z = 16 * ONE; }
        b[0] = BTN_A; vframe(b, 0); b[0] = 0;
        assert(late <= VGRACE ? V->hits == 1 && V->last == 0 : V->hits == 0);
      } }
    printf("  ok: A swings at once (12 frames and 5 of rest, a sound every swing, also a miss); an A in a swing or its rest does nothing; a second miss soon after a first rests 20 frames (0157); a swing too early misses; one in time passes; an A up to 8 frames after the ball went past still plays it\n");

    // R8: where touches go. The 1st up to the nearest friend (about 1 s), the 2nd on the snow a high set by the net, the 3rd on the snow plain over to the d-pad's spot
    { vrally(3, 3, 1, 3, 3, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 30 * ONE; V->s[1].d = 70 * ONE; V->s[2].x = 80 * ONE; V->s[2].d = 20 * ONE;
      memset(b, 0, sizeof b);
      while (!V->hits && V->phase == V_RALLY) { vperfect(b, 0); vframe(b, 0); }
      assert(V->hits == 1 && V->last == 0 && V->word == VW_BUMP);
      int x, dd, f = vland(&x, &dd); assert(abs(x - 30 * ONE) <= 3 * ONE && abs(dd - 70 * ONE) <= 3 * ONE);
      int air = 0; while (V->phase == V_RALLY && !(V->b.vz < 0 && V->b.z <= 14 * ONE)) { vnone(1); air++; } // to hand height
      assert(air >= 48 && air <= 66);
      printf("  ok: the 1st touch goes up to the nearest friend (lands within 3 px of them), %d frames to their hands (%d to the snow)\n", air, f);
      vrally(3, 3, 0, 1, 1, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 30 * ONE; V->s[1].d = 70 * ONE; V->s[2].x = 80 * ONE; V->s[2].d = 20 * ONE;
      while (!V->hits && V->phase == V_RALLY) { vperfect(b, 0); vframe(b, 0); }
      assert(V->word == VW_SET && V->touches == 2);
      vland(&x, &dd); assert(abs(x - 84 * ONE) <= 3 * ONE && abs(dd - 20 * ONE) <= 3 * ONE);
      { int top = 0; vsave(); while (V->phase == V_RALLY) { if (V->b.z > top) top = V->b.z; vnone(1); } vload(); assert(top >= (VSETZ - 2) * ONE); }
      vrally(3, 3, 0, 2, 1, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
      while (!V->hits && V->phase == V_RALLY) { uint16_t c[MAXP] = { BTN_RIGHT | BTN_UP }; vperfect(c, 0); b[0] = c[0] & BTN_A ? c[0] : 0; vframe(b, 0); }
      assert(V->word == VW_OVER && V->touches == 3);
      { int sx, sd; vland(&x, &dd); vspot(0, BTN_RIGHT | BTN_UP, &sx, &sd); assert(abs(x - sx) <= 4 * ONE && abs(dd - sd) <= 4 * ONE); }
      // a 1st touch from a jump by the net: a plain bump that stays on their side, and "No spike on the 1st hit"
      int ok = 0;
      for (int wait = 0; wait < 40 && !ok; wait++) {
          vrally(1, 1, 1, 3, 1, (VBall){ 80 * ONE, 44 * ONE, 60 * ONE, 0, 0, 0 });
          V->s[0].x = 80 * ONE; V->s[0].d = 44 * ONE;
          vnone(wait); memset(b, 0, sizeof b); b[0] = BTN_B; vframe(b, 0); b[0] = 0;
          for (int f = 0; f < 50 && V->phase == V_RALLY && !V->hits; f++) { b[0] = 0; if (V->s[0].jump) vperfect(b, 0); vframe(b, 0); }
          if (V->hits && V->s[0].jump) {
              assert(V->word == VW_BUMP && V->touches == 1 && V->on == 0 && V->hint[0] == VH_FIRST);
              vland(&x, &dd); assert(!vside(x)); ok = 1;
              vnone(2); vshot(dir, "vl-first", 0);
          }
      }
      assert(ok); }
    printf("  ok: the 2nd touch on the snow is a high set 16 px from the net in front of the friend nearest it; the 3rd a plain ball over to the d-pad's spot; a jump on the 1st touch is a bump (\"No spike on the 1st hit\")\n");

    // R9: the crosshair. B: it starts across the net from you; the d-pad slides it 3 px a frame (diagonal 2.1), it stays on their court; everyone sees it
    { vrally(1, 1, 0, 1, 0, (VBall){ 70 * ONE, 44 * ONE, 90 * ONE, 0, 0, 0 });
      V->s[0].x = 85 * ONE; V->s[0].d = 30 * ONE;
      memset(b, 0, sizeof b); b[0] = BTN_B; vframe(b, 0);
      assert(V->s[0].jump && V->s[0].ax == 150 * ONE && V->s[0].ad == 30 * ONE);
      for (int f = 0; f < 10; f++) { b[0] = BTN_RIGHT; vframe(b, 0); }
      assert(V->s[0].ax == 180 * ONE && V->s[0].ad == 30 * ONE);
      for (int f = 0; f < 10; f++) { b[0] = BTN_LEFT | BTN_DOWN; vframe(b, 0); }
      assert(V->s[0].ax == 180 * ONE - 10 * (768 * 181 / 256) && V->s[0].ad == 30 * ONE + 10 * (768 * 181 / 256));
      vshot(dir, "vl-crosshair", 0); vshot(dir, "vl-crosshair-other", 1);
      for (int f = 0; f < 6 && V->s[0].jump; f++) { b[0] = BTN_LEFT | BTN_UP; vframe(b, 0); }
      for (int f = 0; f < 40 && V->s[0].jump; f++) { b[0] = BTN_RIGHT | BTN_UP; vframe(b, 0); }
      assert(V->s[0].ax <= 194 * ONE && V->s[0].ad >= 6 * ONE); }
    printf("  ok: the crosshair starts across the net from you, slides 3 px a frame with the d-pad (diagonal 2.1), and stays on the other court\n");

    // R10: spikes. Alone (1 v 1): bump, set and spike; B timed so the hands meet the set at the top of the jump: Smash!, else a Spike, to the crosshair
    { static _Alignas(8) uint8_t keep[GAME_BYTES]; Match km; int words[25], bumps = 0, worst = 0;
      vrally(1, 1, 1, 3, 1, (VBall){ 50 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 50 * ONE; V->s[0].d = 44 * ONE;
      memset(b, 0, sizeof b);
      for (int k = 0; k < 2; k++) { // the bump, then the set: run under it, A in time
          int hits = V->hits, x = 0, dd = 0, at = -1;
          while (V->phase == V_RALLY && V->hits == hits) {
              if (at != V->hits) { vland(&x, &dd); at = V->hits; }
              b[0] = (x > V->s[0].x + 2 * ONE ? BTN_RIGHT : x < V->s[0].x - 2 * ONE ? BTN_LEFT : 0) | (dd > V->s[0].d + 2 * ONE ? BTN_DOWN : dd < V->s[0].d - 2 * ONE ? BTN_UP : 0);
              vperfect(b, 0); vframe(b, 0); }
          if (k == 0) { vland(&x, &dd); assert(V->word == VW_BUMP && abs(x - 74 * ONE) <= 3 * ONE); bumps++; } // alone: in front of them, 26 px from the net
      }
      assert(V->word == VW_SET && V->touches == 2);
      int x, dd; vland(&x, &dd); // stand right under where it comes down
      while (V->b.vz > 16 * VG) { b[0] = (x > V->s[0].x + ONE ? BTN_RIGHT : x < V->s[0].x - ONE ? BTN_LEFT : 0) | (dd > V->s[0].d + ONE ? BTN_DOWN : dd < V->s[0].d - ONE ? BTN_UP : 0); vframe(b, 0); }
      b[0] = 0; vframe(b, 0);
      km = vm; memcpy(keep, vst, sizeof keep); // 15 frames before the top
      for (int shift = -12; shift <= 12; shift++) {
          vm = km; memcpy(vst, keep, sizeof keep); b[0] = 0;
          for (int f = 0; f < 15 + shift; f++) vframe(b, 0);
          if (!shift && dir) vshot(dir, "vl-glow", 0);
          b[0] = BTN_B; vframe(b, 0);
          int hits = V->hits, ax = 0, ad = 0;
          for (int f = 0; f < 50 && V->phase == V_RALLY && V->hits == hits; f++) { b[0] = BTN_DOWN; ax = V->s[0].ax; ad = V->s[0].ad; vperfect(b, 0); vframe(b, 0); }
          words[shift + 12] = V->hits != hits ? V->word : 0;
          if (V->word == VW_SMASH && dir) { static int shot; if (!shot++) { vnone(3); vshot(dir, "vl-smash", 0); vshot(dir, "vl-smash-other", 1); } }
          if (words[shift + 12] == VW_SMASH || words[shift + 12] == VW_SPIKE) { int lx, ld; vland(&lx, &ld); assert(vside(lx) && V->touches == 3);
              int e = abs(lx - ax) > abs(ld - ad) ? abs(lx - ax) : abs(ld - ad); if (e > worst) worst = e; }
      }
      int first = -1, lastS = -1, spikes = 0;
      for (int k = 0; k < 25; k++) { if (words[k] == VW_SMASH) { if (first < 0) first = k; lastS = k; } spikes += words[k] == VW_SPIKE; }
      assert(bumps == 1 && first >= 0 && lastS - first <= 8 && spikes >= 4 && worst <= 4 * ONE);
      for (int k = first; k <= lastS; k++) assert(words[k] == VW_SMASH);
      printf("  ok: alone (1 v 1): bump, set and spike; B so the hands meet the set at the top of the jump: Smash!, else a Spike (");
      for (int k = 0; k < 25; k++) printf("%c", words[k] == VW_SMASH ? 'S' : words[k] == VW_SPIKE ? 's' : words[k] ? 'o' : '.'); printf(" from 12 early to 12 late), on the crosshair within %d px\n", (worst + ONE - 1) / ONE); }
    // a spike on the 2nd touch, 2 v 2: seat 0 passes to seat 1 by the net, who jumps into it, slides the crosshair and spikes
    { vrally(2, 2, 1, 3, 2, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 82 * ONE; V->s[1].d = 30 * ONE;
      memset(b, 0, sizeof b);
      while (V->phase == V_RALLY && !V->hits) { vperfect(b, 0); vframe(b, 0); }
      assert(V->word == VW_BUMP && V->hits == 1); b[0] = 0;
      static _Alignas(8) uint8_t keep[GAME_BYTES]; Match km = vm; memcpy(keep, vst, sizeof keep); int ok = 0;
      for (int wait = 0; wait < 60 && !ok; wait++) {
          vm = km; memcpy(vst, keep, sizeof keep);
          memset(b, 0, sizeof b); vnone(wait); b[1] = BTN_B; vframe(b, 0);
          int ax = 0, ad = 0;
          for (int f = 0; f < 50 && V->hits == 1 && V->phase == V_RALLY; f++) { b[1] = BTN_RIGHT | BTN_DOWN; ax = V->s[1].ax; ad = V->s[1].ad; vperfect(b, 1); vframe(b, 0); }
          if (V->hits == 2 && (V->word == VW_SMASH || V->word == VW_SPIKE)) { int lx, ld; vland(&lx, &ld); assert(vside(lx) && abs(lx - ax) <= 4 * ONE && abs(ld - ad) <= 4 * ONE && ax > 150 * ONE); ok = 1; }
      }
      assert(ok); }
    printf("  ok: 2 v 2: the pass goes to the friend by the net, who jumps, slides the crosshair and spikes it on the 2nd touch onto the crosshair\n");

    // R11: spikes by hand-made places: far from the net an over, the ball low a set, a 1st touch a bump; how fast a Smash and a Spike fly (not capped, not slowed by the net)
    { int age_top = 22, age_up = 8; double sm_lo = 9, sm_hi = 0, sp_lo = 9, sp_hi = 0;
      for (int kind = 0; kind < 5; kind++) for (int pad = 0; pad < 3; pad++) for (int dp = 0; dp < 3; dp++) {
        int from = kind == 2 ? 50 : 30;
        vrally(1, 1, kind == 4, kind == 4 ? 3 : kind == 3 ? 1 : 2, 1, (VBall){ 0 });
        V->s[0].x = (100 - from) * ONE; V->s[0].d = 44 * ONE;
        V->s[0].jump = kind == 1 ? age_up : kind == 3 ? 4 : age_top; V->s[0].z = vjump_z(V->s[0].jump); V->s[0].swing = VSWING + VREST;
        int sx, sd; vspot(0, (pad == 1 ? BTN_RIGHT : pad == 2 ? BTN_LEFT : 0) | (dp == 1 ? BTN_UP : dp == 2 ? BTN_DOWN : 0), &sx, &sd);
        V->s[0].ax = sx; V->s[0].ad = sd;
        V->b = (VBall){ V->s[0].x + 3 * ONE, 44 * ONE, V->s[0].z + (kind == 3 ? 14 : 24) * ONE, 0, 0, 0 };
        if (kind == 3) V->b.z = 25 * ONE; // under 30 px
        vnone(1);
        assert(V->hits == 1);
        if (kind == 2) { assert(V->word == VW_OVER); continue; }
        if (kind == 3) { assert(V->word == VW_SET); continue; }
        if (kind == 4) { assert(V->word == VW_BUMP); continue; }
        assert(V->word == (kind == 0 ? VW_SMASH : VW_SPIKE));
        int x0 = V->b.x, d0 = V->b.d, f = 0;
        while (V->phase == V_RALLY && f < 200) { vnone(1); f++; }
        assert(abs(V->lx - sx) <= 4 * ONE && abs(V->ld - sd) <= 4 * ONE);
        double dx = (V->lx - x0) / 256.0, dd = (V->ld - d0) / 256.0 * 4 / 3, v = sqrt(dx * dx + dd * dd) / f;
        int want = (int)(sqrt(dx * dx + dd * dd) * 256 / (kind == 0 ? 1152 : 768)), clamped = kind == 0 ? want <= 10 || want >= 40 : want <= 14 || want >= 44;
        if (f > want + 1) clamped = 1;
        if (!clamped) { if (kind == 0) { if (v < sm_lo) sm_lo = v; if (v > sm_hi) sm_hi = v; } else { if (v < sp_lo) sp_lo = v; if (v > sp_hi) sp_hi = v; } }
      }
      assert(sm_lo >= 4.2 && sm_hi <= 4.8 && sp_lo >= 2.8 && sp_hi <= 3.2); // 0167: a Smash 4.5 (was 3.5)
      printf("  ok: in the air 50 px from the net an over, the ball under 30 px a set, a 1st touch a bump; a Smash flies %.2f to %.2f px a frame, a Spike %.2f to %.2f (running: 1.76), onto the crosshair\n", sm_lo, sm_hi, sp_lo, sp_hi); }

    // R12: blocks. A spike crossing the net at a jumping blocker's hands: in the middle it drops back on the spiker's side; off the middle it pops up as a free 1st
    // touch on the blocker's side (the blocker may take it); on the snow or away from the net: no block
    for (int k = 0; k < 4; k++) {
        vrally(1, 1, 0, 3, 0, (VBall){ 97 * ONE, 44 * ONE, 36 * ONE, 3 * ONE, 0, -ONE });
        V->fast = 1; V->flying = 1;
        V->s[1].x = (k == 3 ? 130 : 110) * ONE; V->s[1].d = (k == 1 ? 50 : 44) * ONE; V->s[1].jump = k == 2 ? 0 : 6; V->s[1].z = k == 2 ? 0 : vjump_z(7);
        V->s[0].x = 40 * ONE; V->s[0].d = 80 * ONE;
        vnone(2);
        if (k >= 2) { assert(V->word != VW_BLOCK && V->hits == 0); continue; }
        assert(V->word == VW_BLOCK && V->wp == 1 && V->on == 1 && !V->fast);
        int x, dd; vland(&x, &dd);
        if (k == 0) { assert(!vside(x) && V->touches == 3 && V->last == 1 && V->b.vx < 0); vshot(dir, "vl-block", 0); while (V->phase == V_RALLY) vnone(1); assert(V->winner == 1); }
        else { assert(vside(x) && V->touches == 0 && V->last == -1); memset(b, 0, sizeof b);
            while (V->phase == V_RALLY && V->hits == 1) { b[1] = (x > V->s[1].x + 2 * ONE ? BTN_RIGHT : x < V->s[1].x - 2 * ONE ? BTN_LEFT : 0) | (dd > V->s[1].d + 2 * ONE ? BTN_DOWN : dd < V->s[1].d - 2 * ONE ? BTN_UP : 0); vperfect(b, 1); vframe(b, 0); }
            assert(V->hits == 2 && V->last == 1 && V->touches == 1); }
    }
    printf("  ok: blocks: a spike at the middle of a jumping blocker's hands drops back on the spiker's side (the blocker's point), off the middle it pops up as a free 1st touch the blocker may take; on the snow or 30 px from the net no block\n");

    // R13: a CPU runs to where the crosshair was REACT frames ago: a switch fools it for a while
    { int early = -1, after = -1;
      vrally(1, 1, 0, 1, 0, (VBall){ 70 * ONE, 44 * ONE, 90 * ONE, 0, 0, 0 });
      V->s[0].x = 85 * ONE; V->s[0].d = 44 * ONE;
      for (int f = 0; f < 70; f++) {
          V->s[0].jump = 10; V->s[0].z = vjump_z(10); V->b = (VBall){ 70 * ONE, 44 * ONE, 90 * ONE, 0, 0, 0 }; // seat 0 hangs in the air under a ball that hangs too
          if (f < 40) { V->s[0].ax = 186 * ONE; V->s[0].ad = 14 * ONE; } else { V->s[0].ax = 120 * ONE; V->s[0].ad = 80 * ONE; } // the switch at frame 40
          memset(b, 0, sizeof b); b[1] = d->cpu(vst, &vm, 1) & GAME_KEYS;
          if (f == 45) early = b[1]; if (f == 68) after = b[1];
          vframe(b, 0); }
      assert(!(early & (BTN_LEFT | BTN_DOWN)) && (after & BTN_LEFT) && (after & BTN_DOWN)); }
    printf("  ok: a CPU runs to the crosshair as it was REACT frames ago: 5 frames after a switch it still goes the old way, 28 frames after the new one\n");

    // R14: lag. B 4 frames late jumps as one 4 frames earlier (the same Smash or Spike); A 4 frames late just after the ball left the reach still touches it (seen[])
    { int words[2], vx[2];
      for (int k = 0; k < 2; k++) {
        vrally(1, 1, 0, 2, 0, (VBall){ 82 * ONE, 44 * ONE, 56 * ONE, 0, 0, 0 });
        vstand(0, 80 * ONE, 44 * ONE);
        memset(b, 0, sizeof b);
        vnone(k ? 4 : 0); b[0] = BTN_B; vframe(b, k ? 4 : 0); b[0] = 0;
        int hits = V->hits; for (int f = 0; f < 60 && V->hits == hits && V->phase == V_RALLY; f++) { b[0] = 0; vperfect(b, 0); vframe(b, 0); }
        words[k] = V->word; vx[k] = V->b.vx;
      }
      assert(words[0] == words[1] && vx[0] == vx[1] && (words[0] == VW_SMASH || words[0] == VW_SPIKE)); }
    { vrally(1, 1, 1, 3, 1, (VBall){ 20 * ONE, 44 * ONE, 16 * ONE, 3 * ONE, 0, 0 }); // across, at head height, from behind
      V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
      int seen = 0, left = 0;
      memset(b, 0, sizeof b);
      for (int f = 0; f < 40 && !left; f++) { vnone(1); if (V->seen[0] & 1) seen = 1; else if (seen) left = vm.tick; V->b.vz = 0; V->b.z = 16 * ONE; }
      assert(seen && left && !V->hits);
      b[0] = BTN_A; vframe(b, 4); assert(V->hits == 1 && V->last == 0); }
    printf("  ok: lag: B 4 frames late jumps as one 4 frames earlier (the same Smash or Spike); A 4 frames late just after the ball left your reach still touches it\n");

    // R18 (0154, slow links): a late A swings in full from when it arrives; a ball in reach since A was pressed is touched as it was then (a Smash at the top of
    // the jump stays a Smash, the same shot); a late B jumps from where they stood when they pressed it (the same jump as on time); B then A, both late, spikes
    // as on time; over 2 frames of delay the hands reach a little further (4 px at 5 frames), never at 2
    { vrally(1, 1, 1, 3, 1, (VBall){ 40 * ONE, 44 * ONE, 90 * ONE, 0, 0, 0 }); V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE;
      memset(b, 0, sizeof b); b[0] = BTN_A; vframe(b, 4); assert(V->s[0].swing == VSWING + VREST); } // was 4 frames shorter: SWING + REST - lag
    { int smash_now = 0, smash_judged = 0;
      for (int age = 14; age <= 30; age++) {
        int word[2], vx[2], vz[2];
        for (int k = 0; k < 2; k++) { // k 0: A on time at the frame it's pressed; k 1: the same A 4 frames late
            vrally(1, 1, 0, 2, 1, (VBall){ 0 });
            V->s[0].x = 72 * ONE; V->s[0].d = 44 * ONE; V->s[0].jump = age; V->s[0].z = vjump_z(age); V->s[0].ax = 150 * ONE; V->s[0].ad = 30 * ONE;
            memset(b, 0, sizeof b);
            for (int f = 0; f <= 4 * k && !V->hits; f++) {
                V->b = (VBall){ V->s[0].x + 3 * ONE, 44 * ONE, V->s[0].z + 22 * ONE, 0, 0, 0 }; // hangs at the hands
                b[0] = f == 4 * k ? BTN_A : 0; vframe(b, 4 * k);
            }
            assert(V->hits == 1 && V->last == 0); word[k] = V->word; vx[k] = V->b.vx; vz[k] = V->b.vz;
        }
        assert(word[0] == word[1] && vx[0] == vx[1] && vz[0] == vz[1] && (word[0] == VW_SMASH || word[0] == VW_SPIKE));
        smash_judged += word[0] == VW_SMASH;
        if (word[0] == VW_SMASH) { // judged at the frame it arrived instead, it would often be a Spike: then it matters
            vrally(1, 1, 0, 2, 1, (VBall){ 0 }); V->s[0].x = 72 * ONE; V->s[0].d = 44 * ONE; V->s[0].jump = age + 4; V->s[0].z = vjump_z(age + 4); V->s[0].ax = 150 * ONE; V->s[0].ad = 30 * ONE;
            V->b = (VBall){ V->s[0].x + 3 * ONE, 44 * ONE, V->s[0].z + 22 * ONE, 0, 0, 0 }; memset(b, 0, sizeof b); b[0] = BTN_A; vframe(b, 0); smash_now += V->word == VW_SMASH; }
      }
      assert(smash_judged >= 3 && smash_now < smash_judged); }
    { int x[2][2], d[2][2], z[2][2], j[2][2];
      for (int k = 0; k < 2; k++) { // running right (and down), B: on time, or 4 frames late
        vrally(1, 1, 1, 3, 1, (VBall){ 150 * ONE, 44 * ONE, 300 * ONE, 0, 0, 0 }); V->s[0].x = 20 * ONE; V->s[0].d = 30 * ONE;
        memset(b, 0, sizeof b); b[0] = BTN_RIGHT | BTN_DOWN; for (int f = 0; f < 20; f++) vframe(b, 0);
        for (int f = 0; f < 10; f++) { b[0] = BTN_RIGHT | BTN_DOWN | (f == 4 * k ? BTN_B : 0); vframe(b, f == 4 * k ? 4 * k : 0);
            if (f == 4 || f == 9) { int i = f == 9; x[k][i] = V->s[0].x; d[k][i] = V->s[0].d; z[k][i] = V->s[0].z; j[k][i] = V->s[0].jump; } }
      }
      for (int i = 0; i < 2; i++) assert(x[0][i] == x[1][i] && d[0][i] == d[1][i] && z[0][i] == z[1][i] && j[0][i] == j[1][i] && j[0][i] > 0); }
    { int word[2], vx[2];
      for (int k = 0; k < 2; k++) { // B, and A a frame later: on time, or both 4 frames late. The ball hangs 40 px up, out of reach on the snow, in reach in the air
        vrally(1, 1, 0, 2, 1, (VBall){ 0 }); vstand(0, 70 * ONE, 44 * ONE);
        memset(b, 0, sizeof b);
        for (int f = 0; f < 12 && !V->hits; f++) {
            V->b = (VBall){ 73 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 };
            b[0] = f == 4 * k ? BTN_B : f == 4 * k + 1 ? BTN_A : 0; vframe(b, 4 * k);
        }
        assert(V->hits == 1); word[k] = V->word; vx[k] = V->b.vx;
      }
      assert(word[0] == VW_SPIKE && word[1] == word[0] && vx[0] == vx[1]); }
    for (int far = 24; far <= 31; far++) for (int lag = 0; lag <= 6; lag++) { // the ball far px across from the feet (24 is the reach), at hand height
        vrally(1, 1, 1, 3, 1, (VBall){ 0 }); vstand(0, 40 * ONE, 44 * ONE);
        memset(b, 0, sizeof b);
        for (int f = 0; f < 8 && !V->hits; f++) { V->b = (VBall){ (40 + far) * ONE, 44 * ONE, 14 * ONE, 0, 0, 0 }; b[0] = f == 0 ? BTN_A : 0; vframe(b, lag); }
        static const int more[7] = { 0, 0, 0, 1, 3, 4, 6 }; // 3 frames of delay: 1 px more, 4: 3, 5: 4, 6: 6
        assert((V->hits == 1) == (far <= 24 + more[lag]));
    }
    printf("  ok: slow links (0154): a late A swings in full; a ball in reach since A was pressed is the same shot as on time (a Smash at the top stays one); a late B is the same jump as on time; B then A, both late, spikes as on time; over 2 frames of delay a little more reach\n");

    // R15: rules that stay
    { vgame(2, 2, 0); assert(V->time == 120 * 60);
      V->pts[0] = 5; V->pts[1] = 4; V->phase = V_SERVE; V->time = 1; vnone(2); assert(vm.over); // 5-4: not 2 ahead, but time ran out between points: over (not a tie)
      vgame(2, 2, 0); V->pts[0] = V->pts[1] = 3; V->time = 1; vnone(2); assert(!vm.over && V->extra && V->time > 29 * 60); // a tie: 30 s, next point wins
      vgame(2, 2, 0); vm.here[2] = vm.here[3] = 0; vnone(1); assert(vm.over && vm.score[0] > vm.score[2]); // a whole team left
      vrally(1, 1, 0, 3, 0, (VBall){ 90 * ONE, 44 * ONE, 10 * ONE, 2 * ONE, 0, 0 }); V->since = vm.tick; // a net ball falls back
      vnone(8); assert(V->b.x < VNET);
      vrally(1, 1, 0, 3, 0, (VBall){ 150 * ONE, 44 * ONE, 20 * ONE, 3 * ONE, 0, 0 }); V->credit[0] = 0; V->credit[1] = 1; V->since = vm.tick; // out gives the point away
      while (V->phase == V_RALLY) vnone(1);
      assert(V->word == VW_OUT && V->winner == 1 && V->pts[1] == 1 && vm.own[1] == 1);
      for (int k = 0; k < 20; k++) { vgame(2, 2, k & 1); vm.luck = k * 7; while (!vm.over) { for (int p = 0; p < 4; p++) b[p] = d->cpu(vst, &vm, p); vframe(b, 0); } // a whole game of CPUs
        int a = V->pts[0], c = V->pts[1]; assert((a >= 5 || c >= 5) && abs(a - c) >= 2 || V->extra || a != c || !V->time); }
    }
    printf("  ok: the rules stay: first to 5, 2 ahead, the 2:00 clock, 30 s where the next point wins, a team that leaves loses, net balls fall back, out gives the point away\n");

    // R17 (0152 fixer, round 2): who touched it last shows no crosshair (and the CPUs don't see a threat); a CPU that touched it last doesn't swing at it;
    // a stuffed block can be dug
    { for (int k = 0; k < 2; k++) {
        vrally(2, 2, 0, 1, k ? 1 : 0, (VBall){ 80 * ONE, 44 * ONE, 70 * ONE, 0, 0, 0 });
        V->s[0].x = 92 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 30 * ONE; V->s[1].d = 20 * ONE;
        int shown = 0;
        for (int f = 0; f < 6; f++) { V->s[0].jump = 8; V->s[0].z = vjump_z(8); V->b = (VBall){ 80 * ONE, 44 * ONE, 70 * ONE, 0, 0, 0 }; vnone(1); shown |= V->aim[0][(vm.tick - 1) % 32] != 0; }
        assert(shown == k); } // k 0: seat 0 touched it last: no crosshair; k 1: seat 1 did: seat 0's crosshair shows
      for (int k = 0; k < 2; k++) {
        vrally(2, 2, 0, 1, k ? 1 : 0, (VBall){ 40 * ONE, 44 * ONE, 40 * ONE, 0, 0, 0 });
        V->s[0].x = 40 * ONE; V->s[0].d = 44 * ONE; V->s[1].x = 46 * ONE; V->s[1].d = 50 * ONE;
        int swung = 0;
        for (int f = 0; f < 80 && V->phase == V_RALLY && !V->hits; f++) { swung |= d->cpu(vst, &vm, 0) & BTN_A; vnone(1); }
        assert(!!swung == k); } // k 0: seat 0 touched it last: the CPU lets its friend take it; k 1: it swings
      int dug = 0;
      for (int at = 0; at < 3; at++) { // a stuff: whoever stands under it on the spiker's side, swinging in time, digs it
        vrally(1, 1, 0, 3, 0, (VBall){ 97 * ONE, 44 * ONE, 36 * ONE, 3 * ONE, 0, -ONE });
        V->fast = 1; V->flying = 1;
        V->s[1].x = 110 * ONE; V->s[1].d = 44 * ONE; V->s[1].jump = 6; V->s[1].z = vjump_z(7);
        V->s[0].x = (40 + 40 * at) * ONE; V->s[0].d = 44 * ONE;
        while (V->word != VW_BLOCK && V->phase == V_RALLY) vnone(1);
        assert(V->word == VW_BLOCK && V->touches == 3 && V->on == 1);
        V->s[0].x = (86 + 2 * at) * ONE; V->s[0].d = V->b.d; V->s[0].jump = V->s[0].z = V->s[0].swing = 0; V->s[0].vx = V->s[0].vd = 0;
        memset(b, 0, sizeof b);
        while (V->phase == V_RALLY && V->hits == 1) { b[0] = 0; vperfect(b, 0); vframe(b, 0); }
        dug += V->hits == 2 && V->last == 0 && V->touches == 1; }
      assert(dug == 3); }
    printf("  ok: who touched it last shows no crosshair and a CPU that touched it last doesn't swing; a stuffed block can be dug by whoever stands under it\n");

    // R16 and pictures: drawing never changes the state, for everyone and for nobody
    { vgame(3, 3, 0); for (int f = 0; f < 3000 && !vm.over; f++) { for (int p = 0; p < 6; p++) b[p] = d->cpu(vst, &vm, p); vframe(b, 0);
        if (f % 37 == 0) { static uint8_t was[GAME_BYTES]; memcpy(was, vst, sizeof was); for (int me = -1; me < 6; me++) { fill(0); d->draw(vst, &vm, me); } assert(!memcmp(was, vst, sizeof was)); } } }
    // pictures: the meter (red and blue serving, held past a tap), a tap's serve, rallies of CPUs (the star, the grey ring, the landing ring, the touch pips)
    if (dir) {
        for (int t = 0; t < 2; t++) { vgame(2, 2, t); vnone(40); memset(b, 0, sizeof b); b[V->server] = BTN_A | (t ? BTN_LEFT : BTN_RIGHT) | BTN_UP; for (int f = 0; f < 30; f++) vframe(b, 0);
            vshot(dir, t ? "vl-meter-blue" : "vl-meter-red", V->server); vshot(dir, t ? "vl-meter-blue-other" : "vl-meter-red-other", (V->server + 1) % 4); }
        vgame(2, 2, 0); vnone(40); vshot(dir, "vl-serve-line", V->server);
        vgame(3, 3, 0); for (int f = 0; f < 60 * 40; f++) { for (int p = 0; p < 6; p++) b[p] = d->cpu(vst, &vm, p); vframe(b, 0);
            static int shots; char name[40];
            if (V->phase == V_RALLY && V->touches >= 1 && V->touches <= 2 && V->star >= 0 && V->side[V->star] == V->on && shots < 6 && f % 7 == 0) {
                snprintf(name, sizeof name, "vl-rally-%d", shots); vshot(dir, name, shots & 1 ? V->star : V->last); shots++; } }
    }
    // the how-to (as room.c runs it: a new line every 3 s, DEMO_SKIP fast-forwards): line 2 shows a Smash and line 3 a Block in every 3 s (0167)
    { vgame(2, 2, 0); vm.teams = 1; int missing = 0;
      for (int w = 0; w < 15; w++) { int seen = 0, line = w % 3;
        for (int t = 0; t < 180; t++) for (int k = 0; k < 120; k++) {
            for (int p = 0; p < 4; p++) b[p] = d->demo(vst, &vm, p, line) & GAME_KEYS;
            int wt = V->wt; vframe(b, 0); if (V->wt != wt) seen |= 1 << V->word;
            if (vm.over) vgame(2, 2, 0);
            if (!(d->demo(vst, &vm, 0, line) & 0x8000)) break;
        }
        if ((line == 1 && !(seen >> VW_SMASH & 1)) || (line == 2 && !(seen >> VW_BLOCK & 1))) missing++; }
      assert(!missing); }
    printf("  ok: the how-to shows a Smash on line 2 and a Block on line 3, every time, within their 3 seconds\n");
    printf("  ok: Volleyball's drawing changes nothing (every seat and nobody); the state has no padding (static assert in volley.c)\n");
}
// Stop the Clock (0152): CPUs press every round, mostly a little early, only now and then over; a round over 0 adds no time, and
// equal points go to who stopped more rounds in time, then less time off. ClockHead: games/clock.c's Clock (keep it the same)
typedef struct { int32_t round, phase, t, stopped[MAXP], slam[MAXP], place[MAXP], points[MAXP], total[MAXP], won[MAXP], made[MAXP], took[3][MAXP], close_off, close_p; } ClockHead;
static void clock_stories(void) {
    const GameDef *d = NULL;
    for (int k = 0; k < game_count; k++) if (!strcmp(games[k]->name, "Stop the Clock")) d = games[k];
    if (!d) return;
    static _Alignas(8) uint8_t st[GAME_BYTES];
    ClockHead *g = (ClockHead *)st;
    assert(d->size == sizeof(ClockHead)); // the mirror fits
    int rounds = 0, over = 0, within = 0, worst = 0, never = 0;
    long early = 0; // frames early, all stops
    for (int game = 0; game < 300; game++) { // 10 CPUs, 300 games
        Match m;
        memset(&m, 0, sizeof m); memset(st, 0, sizeof st);
        m.seed = 4000 + game * 7919; m.luck = game * 31 + 3; m.players = 10;
        for (int p = 0; p < 10; p++) { m.here[p] = 1; m.who[p] = p; }
        d->start(st, &m);
        int pressed[MAXP] = { 0 };
        while (!m.over) {
            int was = g->phase;
            pong_frame(d, st, &m, NULL);
            if (was == 1 && g->phase == 2) for (int p = 0; p < 10; p++) { // a round just ended
                rounds++;
                if (!g->stopped[p]) { over++; continue; }
                pressed[p]++;
                int off = 600 - g->stopped[p];
                early += off; within += off <= 60; if (off > worst) worst = off;
            }
        }
        for (int p = 0; p < 10; p++) never += !pressed[p];
    }
    int stopped = rounds - over;
    if (over * 100 > rounds * 20 || over * 100 < rounds * 4 || within * 100 < stopped * 75 || worst > 150 || never * 100 > 300 * 10 * 2) {
        printf("Stop the Clock: CPUs went over in %d of %d rounds, %d of %d stopped within 1 s (worst %d frames early), %d never pressed in a game\n", over, rounds, within, stopped, worst, never);
        exit(1);
    }
    // two people (a press before frame t counts at t + 1): A stops 0.08 s early in round 1, then goes over twice; B stops 1 s early (A was closer), then 2 s early when A went over
    static const int16_t when[2][3] = { { 594, 0, 0 }, { 540, 480, 0 } };
    Match m;
    memset(&m, 0, sizeof m); memset(st, 0, sizeof st);
    m.seed = 77; m.players = 2;
    for (int p = 0; p < 2; p++) { m.here[p] = 1; m.who[p] = p; }
    d->start(st, &m);
    while (!m.over) {
        uint16_t b[MAXP] = { 0 };
        for (int p = 0; p < 2; p++) b[p] = g->phase == 1 && when[p][g->round] && g->t == when[p][g->round] ? BTN_A : 0;
        pong_frame(d, st, &m, b);
    }
    assert(g->won[0] == 3 && g->won[1] == 3);                  // equal points
    assert(g->made[0] == 1 && g->made[1] == 2);                // A stopped 1 round in time, B 2
    assert(m.shown[0] == 5 && m.shown[1] == 59 + 119);         // only the rounds stopped in time add time: no 5 s for a round over 0
    assert(g->took[0][0] == 6 && !g->took[1][0] && !g->took[2][0] && g->took[1][1] == 120);
    assert(m.score[1] > m.score[0]);                           // more rounds stopped wins the tie, though A was closer in total
    char t[48];
    m.players = 6; for (int p = 2; p < 6; p++) m.here[p] = 1;  // the two columns' line: the rounds stopped and their time
    d->result(st, &m, 1, t, sizeof t);
    if (strcmp(t, "3 pts, 2.96 s") || text_width(t) > 92) { printf("Stop the Clock: \"%s\" is %d px\n", t, text_width(t)); exit(1); }
    assert(d->result(st, &m, 2, t, sizeof t) && !strcmp(t, "0 pts, all over"));
    printf("  ok: Stop the Clock: CPUs press every round (over 0 in %d of %d rounds, %d of %d stops within 1 s, at most %d frames early, %d of 3000 never pressed in a game), "
           "%.2f s early on average; a round over 0 adds no time; equal points: more rounds stopped wins\n", over, rounds, within, stopped, worst, never, early / 60.0 / stopped);
}
static int held_for; // the host's finger on A for some frames, like core.c counts it
static void finger(int frames, int b) { press[0] = b; press_for[0] = 9999; for (int was = net[0].clock, last = held_for < 0; frames > 0; run(1)) if (net[0].clock != was) { was = net[0].clock; held_for = hold_on(&H, 0, held_for < 0 ? 0 : held_for, b, last ? 0 : b); last = 1; frames--; } press_for[0] = b ? 9999 : 0; }
static void hold_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(3, 0, ok); start(); lazy[0] = lazy[1] = 1; held_for = 0; run(4500); assert(H.phase == HOWTO);
    tap(0, BTN_A); assert(!H.seat[0].ready); finger(1, BTN_A); held_for = -1; finger(200, BTN_A); assert(H.seat[0].ready && held_for == 0); // the press that made them ready
    finger(5, 0); finger(80, BTN_A); assert(held_for == 80); finger(2, 0); assert(!held_for && H.phase == HOWTO); finger(HOLD_GO, BTN_A); assert(held_for == HOLD_GO && waits(&H) == 1 << seat_of(1)); finger(2, 0);
    net_order(&net[0], ORDER_GO); run(300); assert(H.phase == COUNT); finger(40, BTN_A); assert(!held_for); finger(2, 0); // nobody to wait for
    lazy[0] = 0; until(RESULT); lazy[0] = 1; run(6000); finger(60, BTN_A); assert(!held_for && H.phase == RESULT); finger(2, 0); lazy[0] = lazy[1] = 0; until(LOBBY); // a single game's results: only the boss chooses, nobody to wait for (0145)
    all_same("the host holds A to go on");
}
static void wish_endless(int g) { // the endless version is its own wish
    static Room r;
    room_start(&r, 5, g | ENDLESS);
    for (int f = 0; f < 2000 && r.phase != PLAY; f++) {
        Row row = { .present = 7, .in = { 0, 1, 2 } };
        if (f) for (int p = 0; p < 3; p++) row.in[p] = f == 10 && p ? WISH(p == 1 ? g : g | ENDLESS) : f == 38 && !p ? BTN_UP : ((f == 40 || f == 42) && !p) || (r.phase == HOWTO && f & 1) ? BTN_A : 0; // Up faces the cabinet (0148), A opens it, Start!
        room_step(&r, &row);
        if (f == 20) assert(r.seat[1].wish == (games[g]->endless->only ? 0 : g + 1) && r.seat[2].wish == (g | ENDLESS) + 1);
    }
    assert(r.phase == PLAY && r.seat[1].wish == (games[g]->endless->only ? 0 : g + 1) && !r.seat[2].wish);
}
static void pause_buttons(void) { // a charge held into the pause doesn't fire, a button pressed during it doesn't either
    static Room r;
    Row row = { .present = 3 };
    room_start(&r, 5, 1);
#define STEP(k, a, b) for (int i = 0; i < (k); i++) { row.in[0] = r.frame ? (a) : 0; row.in[1] = r.frame ? (b) : 1; room_step(&r, &row); }
#define CABINET_START STEP(1, BTN_UP, 0) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(181, 0, 0) // open the cabinet, Start!, 3 seconds (0145)
    STEP(40, 0, 0) CABINET_START while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
    STEP(30, 0, 0) STEP(5, BTN_A, 0) STEP(1, BTN_A | BTN_PAUSE, BTN_A)
    STEP(50, 0, BTN_B) assert(r.pause == 1 && r.m.held[0] == BTN_A);
    STEP(1, BTN_GO, BTN_B) STEP(134, 0, BTN_B) assert(r.thaw == 1); STEP(3, 0, BTN_B) assert(!r.thaw && r.m.held[0] == BTN_A && !r.m.held[1] && !r.m.pressed[1]);
    STEP(2, BTN_A, 0) assert(r.m.held[0] == BTN_A && !r.m.pressed[0]); STEP(1, 0, BTN_B) assert(!r.m.held[0] && r.m.pressed[1] == BTN_B);
    STEP(5, 0, 0) row.present = 7; STEP(5, 0, 0) row.in[2] = BTN_PAUSE; STEP(2, 0, 0) assert(r.seat[2].on && !r.m.here[2] && !r.pause); row.in[2] = 0; // someone who watches can't pause it
    room_start(&r, 5, 0); row.present = 3; // a game without charging: let go during the pause is let go, and the next press counts
    STEP(40, 0, 0) CABINET_START while (r.phase != PLAY) { STEP(1, 0, 0) STEP(1, r.phase == HOWTO ? BTN_A : 0, r.phase == HOWTO ? BTN_A : 0) }
    STEP(5, 0, 0) STEP(5, BTN_B, BTN_B) STEP(1, BTN_PAUSE, BTN_B) STEP(9, 0, BTN_B) STEP(1, BTN_GO, BTN_B) STEP(137, 0, BTN_B) assert(!r.thaw && !r.m.held[0] && r.m.held[1] == BTN_B && !r.m.pressed[1]);
    STEP(1, BTN_B, 0) assert(r.m.pressed[0] == BTN_B && !r.m.held[1]);
    STEP(3, 0, 0) STEP(1, BTN_L, BTN_R | BTN_A) assert(r.m.held[0] == BTN_L && r.m.pressed[0] == BTN_L && r.m.held[1] == (BTN_R | BTN_A)); // L and R reach the game (0130)
    STEP(5, BTN_L, 0) STEP(1, BTN_L | BTN_PAUSE, BTN_R) STEP(9, BTN_L, BTN_R) STEP(1, BTN_GO, BTN_R) STEP(137, BTN_L, BTN_R) assert(!r.thaw && r.m.held[0] == BTN_L && !r.m.held[1]); // L held into the pause counts, R pressed during it doesn't
    STEP(1, 0, 0) STEP(1, 0, BTN_R) assert(r.m.pressed[1] == BTN_R);
    STEP(3, 0, 0) STEP(1, BTN_X, BTN_Y | BTN_UP) assert(r.m.held[0] == BTN_X && r.m.pressed[0] == BTN_X && r.m.held[1] == (BTN_Y | BTN_UP) && r.m.pressed[1] == (BTN_Y | BTN_UP)); // X and Y too (0132)
    STEP(5, 0, 0) STEP(1, BTN_PAUSE, 0) STEP(9, 0, BTN_X) STEP(1, BTN_GO, BTN_X) STEP(137, 0, BTN_X) assert(!r.thaw && !r.m.held[1]); STEP(1, 0, 0) STEP(1, 0, BTN_X) assert(r.m.pressed[1] == BTN_X);
    printf("  ok: buttons held into a pause or pressed during it, L, R, X and Y\n");
}
static void chosen_teams(void) { // 0132: the host moves CPUs, uneven teams stay uneven (no extra CPU), and nobody starts with an empty team
    static Room r;
    int hockey = 0;
    while (hockey < game_count && strcmp(games[hockey]->name, "Ice Hockey")) hockey++;
    if (hockey == game_count) return;
    Row row = { .present = 3 };
    room_start(&r, 5, hockey);
    STEP(40, 0, 0)
    for (int p = 2; p < 5; p++) r.seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p + 3, .side = p & 1 };
    r.team_mode = 2;
    CABINET_START assert(r.phase == TEAMS && !r.pick);
    for (int p = 0; p < 5; p++) r.seat[p].side = p > 1; // red: the host and the guest, blue: 3 CPUs
    STEP(1, 0, BTN_RIGHT) STEP(1, 0, 0) assert(r.seat[1].side == 1);
    for (int k = 0; k < 8 && r.seat[r.pick].cpu == 0; k++) { STEP(1, BTN_DOWN, 0) STEP(1, 0, 0) }
    int c = r.pick; assert(r.seat[c].cpu && r.seat[c].side == 1);
    STEP(1, BTN_LEFT, 0) STEP(1, 0, 0) assert(r.seat[c].side == 0 && !r.seat[0].ready); // the host moved a CPU to red: 2 against 3
    for (int p = 0; p < 5; p++) r.seat[p].side = 1; // everyone blue: it can't start
    STEP(40, BTN_A, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, BTN_A) STEP(30, 0, 0) assert(r.phase == TEAMS);
    STEP(1, 0, BTN_LEFT) STEP(1, 0, 0) STEP(1, 0, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, 0) STEP(5, 0, 0) // the guest alone on red: 1 against 4
    assert(r.phase == HOWTO && people(&r) == 5 && team_count(&r.m, 0) == 1 && team_count(&r.m, 1) == 4 && r.m.team[1] == 0);
    static GameDef sum; // the same with .add_up (0142): CPUs even out the teams also when they were chosen by hand
    const GameDef *was = games[hockey];
    sum = *was; sum.add_up = 1; games[hockey] = &sum;
    { Row back = { .present = 3, .order = ORDER_LOBBY }; room_step(&r, &back); }
    assert(r.phase == LOBBY);
    STEP(40, 0, 0)
    for (int p = 2; p < 5; p++) r.seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p + 3, .side = 1 };
    r.team_mode = 2;
    CABINET_START assert(r.phase == TEAMS);
    for (int p = 0; p < 5; p++) r.seat[p].side = p > 0;
    STEP(40, BTN_A, BTN_A) STEP(1, 0, 0) STEP(1, BTN_A, BTN_A) STEP(5, 0, 0)
    assert(r.phase == HOWTO && team_count(&r.m, 0) == 4 && team_count(&r.m, 1) == 4);
    games[hockey] = was;
    printf("  ok: teams chosen by hand, with CPUs, uneven; with .add_up evened out\n");
}
// Team Party (0142): Party Mode's settings box, teams made once (random or chosen) and kept, a CPU for odd numbers, only team games, 1 point a game, the Decider, the podium
static void party_step(Room *r, Row *row, int n, int win) { // one frame of a party: everyone presses A on the how-to and the results; a game ends after 2 seconds, won by team win (-1: a tie)
    for (int p = 0; p < MAXP; p++) row->in[p] = (r->phase == HOWTO || ((r->phase == RESULT || r->phase == PODIUM) && r->timer > 200)) && r->frame & 1 && p < n ? BTN_A : 0;
    if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1;
    if (r->phase == FINISH) for (int p = 0; p < MAXP; p++) r->m.score[p] = win >= 0 && r->m.team[p] == win; // after the game's last step
    room_step(r, row);
}
static void team_party_story(int n, int chosen, int first_win) {
    static Room r;
    Row row = { .present = (1 << n) - 1 };
    int side[MAXP], games_ = 0, at = -1, deciders = first_win < 0 ? DECIDERS : 0;
    room_start(&r, 11 + n, PARTY);
    for (int p = 0; p < n; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 40; f++) room_step(&r, &row);
    row.in[0] = BTN_UP; room_step(&r, &row); row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); assert(r.picker == 1); // the cabinet: Up faces it (0148)
    r.party = 0; r.focus = 3; // 3 games. The settings box: A opens it, Right, Down, Right (Random teams), Right again (Choose), A closes
    int keys[] = { BTN_A, BTN_RIGHT, BTN_DOWN, BTN_RIGHT, chosen ? BTN_RIGHT : 0, BTN_A };
    for (int k = 0; k < 6; k++) { row.in[0] = keys[k]; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); if (!k) assert(r.picking == 3); }
    assert(!r.picking && r.party == 1 && r.party_teams == 1 + chosen);
    r.party = 0; r.focus = 0;
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row); // "Party Mode starts in 3..."
    if (chosen) { // everyone on red but seat 1: 1 against n - 1
        assert(r.phase == TEAMS && r.game == PARTY && room_song(&r) == SONG_MAP);
        for (int p = 0; p < n; p++) r.seat[p].side = p == 1;
        for (int f = 0; f < 60; f++) { for (int p = 0; p < n; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        if (n - 1 > PARTY_MAX / 2) { // more than 5 on a team: no CPU could even it out, so it doesn't start (0143): not with A, not with the hold-to-go
            assert(r.phase == TEAMS && !r.seat[0].ready && news_width(&r) && news_width(&r) <= 236); // the news line: "Too many on one team! Even them out"
            row.order = ORDER_GO; room_step(&r, &row); row.order = 0;
            assert(r.phase == TEAMS && !r.seat[0].ready);
            for (int p = 0; p < n; p++) assert(r.seat[p].side == (p == 1)); // nobody was moved
            for (int p = 2, red = n - 1; red > PARTY_MAX / 2; p++) { r.seat[p].side = 1; red--; } // they even it out themselves: 5 against the rest
            for (int f = 0; f < 60 && r.phase == TEAMS; f++) { for (int p = 0; p < n; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        }
    }
    for (int f = 0; f < 60 * 60 * 10 && r.phase != PODIUM; f++) {
        if (r.phase == HOWTO && r.party_at != at) { // a new game of the party
            const GameDef *d = games[r.game];
            int extra = 0;
            at = r.party_at; games_++;
            for (int p = 0; p < MAXP; p++) extra += r.seat[p].on && r.seat[p].extra == EXTRA_PARTY;
            assert(r.m.teams && d->teams != TEAMS_NO && !d->together && team_count(&r.m, 0) == team_count(&r.m, 1));
            assert(extra == (chosen ? n - 1 > PARTY_MAX / 2 ? PARTY_MAX - n : n - 2 : n % 2));
            if (games_ == 1) for (int p = 0; p < MAXP; p++) side[p] = r.seat[p].on ? r.seat[p].side : -1;
            for (int p = 0; p < MAXP; p++) assert(side[p] == (r.seat[p].on ? r.seat[p].side : -1)); // the same teams, the same CPU
            assert(r.decider == (at >= 3 ? at - 2 : 0));
        }
        party_step(&r, &row, n, games_ == 1 ? first_win : -1);
    }
    assert(r.phase == PODIUM && games_ == 3 + deciders && r.decider == deciders);
    if (first_win >= 0) assert(r.tally[first_win] == 3 && r.tally[!first_win] == 2);
    else assert(r.tally[0] == 3 + DECIDERS && r.tally[1] == 3 + DECIDERS);
    for (int p = 0; p < MAXP; p++) if (r.seat[p].on) assert(r.seat[p].points == r.tally[r.seat[p].side]);
    int got = scores_party(&r, 0); // Party wins: everyone on the winning team (no CPUs); none in a tie
    assert(first_win < 0 ? !got : got > 0); assert(!scores_party(&r, 0)); // only once
    for (int f = 0; f < 400 && r.phase == PODIUM; f++) party_step(&r, &row, n, -1);
    assert(r.phase == LOBBY);
    for (int p = 0; p < MAXP; p++) assert(!r.seat[p].extra);
}
static void team_parties(void) {
    int hockey = 0;
    while (hockey < game_count && strcmp(games[hockey]->name, "Ice Hockey")) hockey++;
    if (hockey == game_count) return;
    team_party_story(3, 0, 1); team_party_story(4, 0, 0); team_party_story(5, 0, -1); team_party_story(3, 1, 0); team_party_story(4, 1, 1); team_party_story(8, 1, 0); team_party_story(9, 1, 1); // 1 v 7 and 1 v 8 by hand: at most 5 on a team, it won't start until they move
    Match m = { .players = 6, .teams = 1, .team = { 0, 1, 0, 1, 0, 1 }, .own = { 3, 1, 2, OWN_NONE, 0, 4 } };
    team_sum(&m); assert(m.score[0] == 5 && m.score[2] == 5 && m.score[1] == 5 && m.score[5] == 5 && m.score[3] == 5); m.own[0] = 4; team_sum(&m); assert(m.score[4] == 6 && m.score[1] == 5);
    assert(place_points(&m, 1) == 6 && place_points(&m, 6) == 1 && place_points(&m, 0) == 0);
    printf("  ok: Team Party: random and chosen teams kept, a CPU evens them, only team games, the Decider\n");
}
static void guesses(void) { // a joiner guesses that the host keeps holding what it held, also when it plays several frames past the host's newest row
    begin(2, 0, (struct Wifi){ 200, 0, 0, 0 }); // longer than the longest delay
    press[0] = BTN_RIGHT; press_for[0] = 99999;
    run(2000);
    int wrong = 0, ahead = 0;
    for (int ms = 0; ms < 1000; ms++) { run(1); wrong += net[1].used[(net[1].livef - 1) & (HISTORY - 1)].in[0] != BTN_RIGHT; ahead += net[1].livef - 1 > net[1].newest + 1; }
    press_for[0] = 0;
    assert(ahead > 500 && !wrong);
    printf("  ok: guesses\n");
}
static void hints(void) { // "Waiting for" any two people fits in the bottom line
    static Room r;
    Row row = { .present = 1023 };
    for (int p = 0; p < 10; p++) row.in[p] = p;
    room_start(&r, 5, 2); room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    for (int f = 0; f < 60; f++) room_step(&r, &row);
    static const int at[] = { LOBBY, TEAMS, HOWTO, RESULT, PODIUM };
    for (int k = 0; k < 5; k++) for (int a = 0; a < 10; a++) for (int b = 0; b < a; b++) for (int me = 0; me < 10; me++) {
        if (me == a || me == b || (me && me != (b ? 0 : a == 1 ? 2 : 1))) continue; // the host, and one guest if the host is waited for
        r.phase = at[k]; r.timer = 400; r.gone = 1 << a | 1 << b;
        for (int p = 0; p < 10; p++) { r.m.here[p] = 1; r.m.who[p] = pick_order[r.seat[p].cursor]; r.seat[p].ready = p != a && p != b; }
        room_draw(&r, me);
        for (int y = 165; y < GH; y++) for (int x = 0; x < 4; x++) if (small[y * GW + x] != small[165 * GW] || small[y * GW + GW - 1 - x] != small[165 * GW]) { printf("phase %d: the hint is too wide for %s\n", at[k], who_are(&r, r.gone)); exit(1); }
    }
    printf("  ok: hints with two names\n");
}
static void records(void) { // the old file still loads, wins are counted right, and the records of games that were taken out stay in the file
    static Room r;
    const char *path = "build/net/scores";
    FILE *f = fopen(path, "w"); fprintf(f, "1 30 3 0 Stop the Clock\n1 40 3 0 1 Stop the Clock\nwin 1 7 Ping Pong\n3 412 1023 0 1 Avalanche Run\nwin 4 3 Gift Vault\n"
                                         "best 1 5 3 0 1 Ping Pong\nbest 4 9 1023 0 2 Ping Pong\nbest 12 9 3 0 1 Ping Pong\nmine 1 4 99 Stop the Clock\nparty 2 4\nbest 0 3 1 0 1 Gift Vault\n"); fclose(f); // 0140's lines
    scores_load(path); assert(scores_best(0, -1, NULL) == 40 && scores_best(1 | BESTS, -1, NULL) == 9 && scores_best(1 | BESTS, 1, NULL) == 5 && !scores_best(1, -1, NULL));
    room_start(&r, 5, 1); r.run = 77;
    for (int p = 0; p < 3; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.seat[p].place = p == 2; r.m.score[p] = p != 2; } // 0 and 1 share the first place, but a CPU helped 0
    r.cast = 7; // who played (0150: the places come from their scores)
    r.seat[0].helped = 1; scores_add(&r, 0); scores_add(&r, 0);
    char all[1000] = ""; f = fopen(path, "r"); all[fread(all, 1, 999, f)] = 0; fclose(f);
    assert(strstr(all, "win 1 8 Ping Pong") && !strstr(all, "win 0 1 Ping Pong") && strstr(all, "win 0 2 " SAVE_KEEP "\n") && strstr(all, "1 30 3 0 -1 Stop the Clock") && strstr(all, "1 40 3 0 1 Stop the Clock") && strstr(all, "3 412 1023 0 1 Avalanche Run\n") && strstr(all, "win 4 3 Gift Vault\n"));
    assert(strstr(all, "best 1 5 3 0 1 Ping Pong\n") && strstr(all, "best 4 9 1023 0 2 Ping Pong\n") && !strstr(all, "best 12") && strstr(all, "mine 1 1 40 Stop the Clock\n") && strstr(all, "mine 1 4 99 Stop the Clock\n")
           && strstr(all, "party 2 4\n") && strstr(all, "best 0 3 1 0 1 Gift Vault\n"));
    // fixer (0150): a game for two that one person quit (behind) gives the one who stayed no win; with 3, someone who left ahead still wins, as on the results
    room_start(&r, 5, 1); r.run = 78;
    for (int p = 0; p < 2; p++) { r.m.who[p] = 2 + p; r.m.score[p] = p == 0; }
    r.m.here[0] = 1; r.cast = 3; r.quit = 2; r.was[1] = r.seat[1]; scores_add(&r, 0);
    f = fopen(path, "r"); all[fread(all, 1, 999, f)] = 0; fclose(f); assert(!strstr(all, "win 2 ") && !strstr(all, "win 3 "));
    room_start(&r, 5, 1); r.run = 79;
    for (int p = 0; p < 3; p++) { r.m.who[p] = 2 + p; r.m.here[p] = p != 2; r.m.score[p] = p == 2; }
    r.cast = 7; r.quit = 4; r.was[2] = r.seat[2]; scores_add(&r, 0);
    f = fopen(path, "r"); all[fread(all, 1, 999, f)] = 0; fclose(f); assert(!strstr(all, "win 2 ") && !strstr(all, "win 3 ") && strstr(all, "win 4 1 Ping Pong\n"));
    printf("  ok: records\n");
}

// The park map (0145): the cabinet's lock, the 3 seconds, joining while a game is on, the boss's powers
static void step_(Room *r, Row *row, int frames) { for (int f = 0; f < frames; f++) room_step(r, row); }
static void press_(Room *r, Row *row, int p, int b) { row->in[p] = b; room_step(r, row); row->in[p] = 0; room_step(r, row); }
static void walk_to(Room *r, Row *row, int p, int cx, int cy, int face) { // straight there, the long way first; then turn
    static const int bits[4] = { BTN_DOWN, BTN_UP, BTN_LEFT, BTN_RIGHT };
    for (int k = 0; k < 600 && (r->walk[p].cx != cx || r->walk[p].cy != cy || r->walk[p].left); k++) {
        const Walker *w = &r->walk[p];
        int ys = w->cy == CAB_Y && w->cy != cy ? w->cy < cy ? BTN_DOWN : BTN_UP : 0; // off the cabinet's row first
        row->in[p] = w->left ? bits[w->face] : ys ? ys : w->cx < cx ? BTN_RIGHT : w->cx > cx ? BTN_LEFT : w->cy < cy ? BTN_DOWN : BTN_UP;
        room_step(r, row);
    }
    row->in[p] = 0; room_step(r, row);
    assert(r->walk[p].cx == cx && r->walk[p].cy == cy);
    if (r->walk[p].face != face) { press_(r, row, p, bits[face]); }
    assert(r->walk[p].face == face && !r->walk[p].left);
}
static void park_stories(void) {
    static Room r;
    Row row = { .present = 15, .in = { 0, 1, 2, 3 } };
    room_start(&r, 5, 0);
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    assert(r.phase == LOBBY && !at_cabinet(&r, 0) && r.walk[0].face == FACE_DOWN && !at_cabinet(&r, 1) && on_map(&r, 3)); // the room starter faces down too (0148)
    press_(&r, &row, 0, BTN_A); assert(!r.picker); press_(&r, &row, 0, BTN_UP); assert(at_cabinet(&r, 0) && r.walk[0].cy == 18); // a curious A: a snowball, not the cabinet. Up turns to it
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); walk_to(&r, &row, 2, 16, 17, FACE_LEFT); // three people at the cabinet
    assert(at_cabinet(&r, 1) && at_cabinet(&r, 2));
    row.in[2] = row.in[1] = BTN_A; room_step(&r, &row); memset(row.in, 0, sizeof row.in); room_step(&r, &row);
    assert(r.picker == 2 && r.boss == 1); // the same frame: the lower seat
    press_(&r, &row, 0, BTN_A); press_(&r, &row, 2, BTN_A); assert(r.picker == 2); // no taking over
    press_(&r, &row, 1, BTN_RIGHT); press_(&r, &row, 1, BTN_A); assert(r.picking == 1); // the game list
    int pong = 0; while (pong < game_count && lobby_size(pong) != 2) pong++;
    if (pong < game_count) { int was = r.game; r.pick = pong; r.tab = TAB_ALL; press_(&r, &row, 1, BTN_A); assert(r.game == was && r.picking == 1); } // 4 people: a game for 2 is gray, and can't be picked
    assert(r.watch == 5); // 0 and 2 pressed A there while 1 picked: they watch
    press_(&r, &row, 1, BTN_B); press_(&r, &row, 1, BTN_B); // closed. 0152: someone who watches picks now, the first by seat after the picker; they are told, the cabinet shows them
    assert(r.picker == 3 && r.boss == 2 && r.news == NEWS_PICKS && r.news_who == pick_order[r.seat[2].cursor] && r.watch == 1);
    press_(&r, &row, 1, BTN_A); assert(r.picker == 3 && r.watch == 3); // the old picker comes back: they watch, they don't take it back
    row.in[2] = CMD_WHO; step_(&r, &row, 12); row.in[2] = 0; step_(&r, &row, 1); assert(r.picker == 1 && r.boss == 0 && !r.seat[2].locked); // the picker chose another character: on to the next watcher (seat 0, round the seats)
    press_(&r, &row, 0, BTN_B); assert(r.picker == 2 && !r.watch); // and on: seat 1
    press_(&r, &row, 2, BTN_RIGHT); press_(&r, &row, 2, BTN_A); assert(r.seat[2].locked && r.seat[2].cursor == 4 && !at_cabinet(&r, 2)); // back, next to the tree, facing down
    assert(r.picker == 2); press_(&r, &row, 1, BTN_A); assert(r.starting > 170); // Start!
    step_(&r, &row, 60); press_(&r, &row, 1, BTN_B); assert(!r.starting && r.picker == 2 && r.phase == LOBBY); // changed their mind
    press_(&r, &row, 1, BTN_A); step_(&r, &row, 60); row.present = 13; step_(&r, &row, 2); assert(r.starting && !r.picker && r.boss == 2 && r.phase == LOBBY); // the picker left during the 3 seconds:
    step_(&r, &row, 200); assert(r.phase == HOWTO && r.boss == 2 && r.m.players == 3 && !r.seat[1].on);                                                         // it starts anyway, the boss passes on (0148)
    row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 40); assert(r.phase == LOBBY && !r.picker);
    row.present = 15; row.in[1] = 7; step_(&r, &row, 1); row.in[1] = 0; step_(&r, &row, 40); assert(r.seat[1].locked && r.news == 8); // "NAME joined!"
    walk_to(&r, &row, 3, 15, 18, FACE_UP); press_(&r, &row, 3, BTN_A); assert(r.picker == 4); press_(&r, &row, 3, BTN_A); step_(&r, &row, 200);
    assert(r.phase == HOWTO && r.boss == 3 && !r.picker && r.m.here[0] && r.m.here[3]);
    for (int f = 0; f < 600 && r.phase != PLAY; f++) { for (int p = 0; p < 4; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in);
    row.present = 31; row.in[4] = 9; step_(&r, &row, 1); row.in[4] = 0; step_(&r, &row, 5); // someone joins while the game is on
    assert(r.phase == PLAY && r.seat[4].on && r.seat[4].locked && !r.m.here[4] && on_map(&r, 4) && r.m.players == 4);
    int x = r.walk[4].cx; row.in[4] = BTN_LEFT | BTN_B; step_(&r, &row, 30); row.in[4] = 0; step_(&r, &row, 20); assert(r.walk[4].cx < x); // they walk on their own
    row.present = 31 & ~8; step_(&r, &row, 2); assert(r.boss == 0); // the boss left: the next one by seat (the room starter here)
    row.present = 31 & ~(8 | 4 | 2); step_(&r, &row, 2); // too few left: the park, everyone round the cabinet
    for (int f = 0; f < 600 && r.phase != RESULT; f++) room_step(&r, &row);
    assert(r.phase == RESULT && waits(&r) == 1 && r.again == 1); // the results: Play again first, only the boss chooses
    step_(&r, &row, 300); press_(&r, &row, 4, BTN_A); assert(r.phase == RESULT && !r.sure); // the one who wasn't playing can't
    press_(&r, &row, 0, BTN_RIGHT); assert(!r.again); press_(&r, &row, 0, BTN_A); assert(r.sure && r.phase == RESULT); press_(&r, &row, 0, BTN_A); step_(&r, &row, 5);
    assert(r.phase == LOBBY && !r.picker && r.seat[4].shown == 1 && r.again == 1);
    printf("  ok: the park map: the cabinet's lock, the 3 seconds, a new character, joining while a game is on, the boss passes on\n");
}
static int heard(const Room *r, int id, int who);
static void party_nobody_story(void) { // fixer (found by the chaos test): every person in a game of Party Mode was taken out of it ("Going on without"). Its pages went on by themselves only for no one: stuck for good
    static Room r;
    Row row = { .present = 7 };
    room_start(&r, 31, PARTY);
    for (int p = 0; p < 3; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    row.in[0] = BTN_UP; room_step(&r, &row); row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row);
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 300 && r.phase == LOBBY; f++) room_step(&r, &row);
    for (int f = 0; f < 3000 && r.phase != PLAY; f++) party_step(&r, &row, 3, 0);
    assert(r.phase == PLAY && r.party_at == 0);
    for (int p = 0; p < 3; p++) { row.order = ORDER_WITHOUT | p; room_step(&r, &row); row.order = 0; room_step(&r, &row); }
    assert(!r.m.here[0] && !r.m.here[1] && !r.m.here[2]);
    for (int f = 0; f < 60 * 120 && !(r.phase == HOWTO && r.party_at == 1); f++) { if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; party_step(&r, &row, 3, 0); }
    assert(r.phase == HOWTO && r.party_at == 1 && r.m.here[0] && r.m.here[1] && r.m.here[2]); // the next game, for everyone
    printf("  ok: a game of Party Mode that nobody played goes on to the next one by itself\n");
}
static void extras_stories(void) { // 0145's fun on the map: a snowball only splats, the benches, the reindeer
    static Room r;
    Row row = { .present = 3, .in = { 0, 1 } };
    room_start(&r, 5, 0);
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    walk_to(&r, &row, 1, 15, 21, FACE_DOWN); walk_to(&r, &row, 0, 15, 19, FACE_DOWN);
    Seat was = r.seat[1];
    press_(&r, &row, 0, BTN_A); assert(r.walk[0].ball > 0 && r.walk[0].hit == 2 && !r.picker); // facing someone 2 cells away: at them
    step_(&r, &row, 30); assert(r.walk[1].splat > 0 && !r.walk[0].ball && !memcmp(&was, &r.seat[1], sizeof was)); // a splat, nothing else
    assert(heard(&r, SFX_THUD, 0) && heard(&r, SFX_THUD, 1) && !heard(&r, SFX_LAND, 1)); // with its own thud (0148), for the thrower and who it hit
    step_(&r, &row, 60); assert(!r.walk[1].splat);
    press_(&r, &row, 0, BTN_A); walk_to(&r, &row, 1, 15, 18, FACE_UP); step_(&r, &row, 30); assert(r.walk[1].splat > 0); // it follows them, even past the thrower
    walk_to(&r, &row, 1, 14, 18, FACE_LEFT); press_(&r, &row, 1, BTN_A); assert(r.walk[1].ball > 0 && !r.walk[1].hit); step_(&r, &row, 30); assert(r.walk[1].ball < 0); // nobody: on the snow
    walk_to(&r, &row, 1, 12, 18, FACE_LEFT); walk_to(&r, &row, 1, 12, 7, FACE_UP); walk_to(&r, &row, 1, 8, 7, FACE_UP);
    press_(&r, &row, 1, BTN_A); assert(r.walk[1].sit == 3); step_(&r, &row, 30); assert(r.walk[1].sit == 3); // a bench
    press_(&r, &row, 1, BTN_DOWN); assert(!r.walk[1].sit && r.walk[1].cy == 7); // any button stands up, where they were
    walk_to(&r, &row, 1, 5, 6, FACE_UP); press_(&r, &row, 1, BTN_A); assert(r.deer && r.glow > 200 && !r.walk[1].ball); // the reindeer
    step_(&r, &row, 240); assert(!r.deer && !r.glow);
    row.present = 1; step_(&r, &row, 2); assert(r.walk[1].puff < 0); step_(&r, &row, 40); assert(!r.walk[1].puff); // left: a puff of snow
    printf("  ok: the map's extras: snowballs, benches, the reindeer, a puff when someone leaves\n");
}
static void to_cabinet_by(int i, int s) { // Miyoo i (seat s) walks to the cabinet's left side: 14,17 facing right
    for (int k = 0; k < 400 && !at_cabinet(&H, s); k++) {
        const Walker *w = &net[i].live.walk[s];
        press[i] = w->left ? 0 : w->cy == 17 && w->cx != 14 ? BTN_DOWN : w->cx > 14 ? BTN_LEFT : w->cx < 14 ? BTN_RIGHT : w->cy > 17 ? BTN_UP : w->cy < 17 ? BTN_DOWN : BTN_RIGHT; press_for[i] = 1; run(20);
    }
    assert(at_cabinet(&H, s));
}
static void to_cabinet(int s) { to_cabinet_by(1, s); }
static void boss_stories(void) { // a guest picks: the host's old powers are theirs, sent as commands; the room starter's Miyoo removes for them
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(4, 0, ok);
    int s = seat_of(1), t = seat_of(2), u = seat_of(3);
    to_cabinet(s);
    tap(1, BTN_A); assert(H.picker == s + 1 && H.boss == s);
    tap(0, BTN_A); assert(H.picker == s + 1); // the room starter is just another guest now
    tap(1, BTN_A); until(HOWTO); assert(H.boss == s && net[2].live.boss == s);
    lazy[2] = 1; run(5000); assert(H.phase == HOWTO && waits(&H) == 1 << t);
    press[1] = BTN_CMD | ORDER_GO; press_for[1] = 12; run(600); assert(H.phase == COUNT); // the boss's "Don't wait any longer"
    lazy[2] = 0; until(PLAY); run(2000);
    press[1] = BTN_PAUSE; press_for[1] = 12; run(500); assert(H.pause == s + 1); // the boss paused, then chose in the START menu: the order also lets the game go on (core.c, close_menu)
    lazy[3] = 1; fresh(); press[1] = BTN_CMD | ORDER_CPU | u; press_for[1] = 12; run(600); assert(!H.pause && H.seat[u].stand && told_cpu); lazy[3] = 0;
    press[1] = BTN_CMD | ORDER_CPU | 12; press_for[1] = 12; run(300); assert(H.phase == PLAY); // a number past the seats: nothing
    press[1] = BTN_CMD | ORDER_REMOVE | u; press_for[1] = 12; run(1500); assert(net[3].status == NET_OUT && !H.seat[u].on && humans(&H) == 3 && !H.kick); // removed by a guest boss
    press[2] = BTN_CMD | ORDER_LOBBY; press_for[2] = 12; run(500); assert(H.phase == PLAY); // not the boss: nothing
    press[1] = BTN_CMD | ORDER_LOBBY; press_for[1] = 12; run(500); assert(H.phase == LOBBY); // the boss: back to the park
    all_same("a guest picks: their orders, also removing someone");
    net_join(&net[3], air_send, &ids[3], 3, 103); run(2000); assert(humans(&H) == 4);
    to_cabinet(s); tap(1, BTN_A); tap(1, BTN_A); until(HOWTO); cut[1] = 1; run(5000); assert(H.boss == s && H.gone >> s & 1); run(7000); assert(H.boss != s && H.gone >> s & 1); cut[1] = 0; run(3000); assert(H.boss != s); // dropped: still the boss after 5 s (0150), the powers moved on after about 10 s and stay there
    all_same("the boss drops: the next one by seat");
}
static void net_review_stories(void) { // Adam's answers to the review of 0145, over the simulated Wi-Fi: the same on every Miyoo
    struct Wifi ok = { 6, 20, 2, 400 };
    // A CPU makes room: 2 people fill the room with CPUs at the cabinet (R: as many as fit), then a 3rd joins in a CPU's seat
    begin(2, 0, ok); n_dev = 3;
    tap(0, BTN_A); tap(0, BTN_UP); tap(0, BTN_TAB | BTN_RIGHT); assert(people(&H) == 10 && humans(&H) == 2);
    tap(0, BTN_B); tap(0, BTN_B); assert(!H.picker);
    net_join(&net[2], air_send, &ids[2], 9, 102); run(300); int s = seat_of(2);
    assert(net[2].status == NET_ON && s > 1 && humans(&H) == 3 && people(&H) == 10 && !H.seat[s].cpu); // never "room full" while CPUs sit there
    run(3000); assert(on_map(&H, s)); all_same("a person joins a full room of CPUs: a CPU gives way");
    // ... and during a game: a running game never loses a CPU (0148). They wait on "Joining after this game..." until the results, then a CPU makes room
    start(); until(PLAY); run(1000); n_dev = 4; net_join(&net[3], air_send, &ids[3], 8, 103); run(13000);
    assert(H.phase == PLAY && net[3].status == NET_JOINING && net[3].later && humans(&H) == 3 && count_here(&H.m) == 10); // not "Couldn't join" after 10 seconds either
    until(RESULT); run(1500); int t = seat_of(3);
    assert(net[3].status == NET_ON && t > 1 && !H.seat[t].cpu && humans(&H) == 4 && people(&H) == 10);
    all_same("a person joins a full room during a game: they wait until the results, then a CPU makes room");
    // Late joiners wait: someone joins during "starts in 3..."
    begin(3, 0, ok); n_dev = 4; tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(500); assert(H.starting);
    net_join(&net[3], air_send, &ids[3], 7, 103); run(800); s = seat_of(3); assert(s > 0 && H.phase == LOBBY && H.starting && H.seat[s].late);
    until(HOWTO); assert(!H.m.here[s] && H.m.players == 3 && on_map(&H, s)); until(PLAY); assert(!H.m.here[s]);
    all_same("someone joins during the 3 seconds: the game starts without them");
    // ... and on the teams screen (Ice Hockey, Choose teams)
    begin(3, 2, ok); n_dev = 4; tap(0, BTN_A); for (int q = 0; q < 3; q++) tap(0, BTN_RIGHT); tap(0, BTN_A); tap(0, BTN_RIGHT); // the teams button: Choose teams
    lazy[1] = 1; press[0] = BTN_A; press_for[0] = 8; run(3400); assert(H.phase == TEAMS);
    net_join(&net[3], air_send, &ids[3], 7, 103); run(1500); s = seat_of(3); assert(H.phase == TEAMS && H.seat[s].late && on_map(&H, s));
    lazy[1] = 0; until(HOWTO); assert(!H.m.here[s] && H.m.players == 3); until(PLAY);
    all_same("someone joins on the teams screen: the game starts without them");
    // The picker keeps the cabinet through a short hiccup (under 1 second); a real drop frees it
    begin(3, 0, ok); s = seat_of(1); to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1);
    cut[1] = 1; run(900); cut[1] = 0; run(1500); assert(H.picker == s + 1 && H.boss == s);
    tap(1, BTN_A); assert(H.starting); cut[1] = 1; run(700); cut[1] = 0; until(HOWTO); assert(H.boss == s); // also during the 3 seconds
    all_same("the picker keeps the cabinet through a hiccup under a second");
    press[1] = BTN_CMD | ORDER_LOBBY; press_for[1] = 12; run(1000); assert(H.phase == LOBBY);
    to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1); cut[1] = 1; run(4000); assert(!H.picker); cut[1] = 0; run(3000); assert(!H.picker);
    all_same("a picker gone for longer: the cabinet is free");
}
// ---- the Park server (0147): device 0 is the server, with no seat. The people are devices 1 to n, the first to arrive in seat 0
static void begin_server(int n, int game, struct Wifi w) { server_room = 1; begin(n + 1, game, w); server_room = 0; }
static void server_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 };
    begin_server(3, 0, ok); // who joins: seats 0, 1 and 2, none for the server
    assert(net[0].seat < 0 && H.server && net[1].live.server && humans(&H) == 3 && people(&H) == 3 && lead > 0 && !H.seat[3].on);
    for (int i = 1; i < 4; i++) assert(net[i].seat >= 0 && net[i].seat < 3 && H.seat[net[i].seat].on && !H.seat[net[i].seat].cpu);
    start(); until(PLAY); assert(H.m.players == 3 && H.boss == 0 && H.m.here[0]); // seat 0 picked and plays like anyone
    all_same("Park server: 3 people in seats 0 to 2, the one in seat 0 picks and plays");
    lazy[lead] = 1; until(RESULT); run(4000); assert(H.phase == RESULT && H.again); // only the boss goes on: Play again is first (0145)
    tap(lead, BTN_A); tap(lead, BTN_A); run(500); assert(H.phase != RESULT && H.phase != LOBBY && H.m.players == 3); lazy[lead] = 0;
    until(PLAY); all_same("Park server: Play again");
    int s = seat_of(2), t = seat_of(3), copies = net[0].copies;
    fresh(); cut[2] = 1; run(3000); assert(H.wait == 1 << s); cut[2] = 0; for (int k = 0; k < 30 && H.wait; k++) run(100); assert(!H.wait); run(3000);
    assert(seat_of(2) == s && H.m.here[s] && !told_cpu); all_same("Park server: a 3 second drop, back in the same seat");
    cut[lead] = 1; run(3000); assert(H.wait == 1); cut[lead] = 0; for (int k = 0; k < 30 && H.wait; k++) run(100); assert(!H.wait && seat_of(lead) == 0); run(3000);
    all_same("Park server: seat 0 drops like anyone; the room waits for them, nobody closes it");
    cut[2] = 1; run(60000); move_house(2); cut[2] = 0; run(4000); assert(seat_of(2) == s && humans(&H) == 3 && !H.wait); all_same("Park server: gone for a minute, back from a new address");
    assert(net[0].copies > copies && !net[0].differ); // copies for who came back, never because a game differed
    printf("  ok: the server sent %d copies of the whole game (3 people came, 3 came back), no game differed\n", net[0].copies);
    if (H.phase != PLAY) { until(LOBBY); run(1500); to_cabinet_by(lead, 0); tap(lead, BTN_A); tap(lead, BTN_A); until(PLAY); } // a game is on: the one before may be over by now, with other Wi-Fi luck
    fresh(); cut[0] = 1; run(4000); assert(net[1].lost && net[2].lost && H.wait); cut[0] = 0; run(4500); assert(!H.wait && !net[1].lost && humans(&H) == 3 && !told_cpu);
    all_same("Park server: the server's own line drops: everyone waits, no CPUs");
    int b = boss_dev(), o = 0;
    for (int i = 1; i < 4; i++) if (i != b && i != lead) o = i; // neither the boss nor in seat 0
    assert(b > 0 && o > 0 && seat_of(lead) == 0);
    press[o] = BTN_CMD | ORDER_REMOVE | 0; press_for[o] = 12; run(800); assert(net[lead].status == NET_ON); // not the boss: nothing
    t = seat_of(o); press[b] = BTN_CMD | ORDER_REMOVE | t; press_for[b] = 12; run(1500); assert(net[o].status == NET_OUT && !H.seat[t].on && humans(&H) == 2 && !H.kick); // the boss removes: the server does it
    all_same("Park server: the boss removes someone, the server takes them out");
    net_join(&net[o], air_send, &ids[o], 3, 100 + o); run(2000); assert(net[o].status == NET_ON && humans(&H) == 3);
    press[b] = BTN_CMD | ORDER_LOBBY; press_for[b] = 12; run(1000); assert(H.phase == LOBBY);
    t = seat_of(o); to_cabinet_by(o, t); tap(o, BTN_A); assert(H.picker == t + 1 && H.boss == t); tap(o, BTN_A); until(HOWTO);
    press[o] = BTN_CMD | ORDER_REMOVE | 0; press_for[o] = 12; run(1500); assert(net[lead].status == NET_OUT && !H.seat[0].on && humans(&H) == 2 && !H.kick); // seat 0 too: it's a person here
    all_same("Park server: a guest boss removes the person in seat 0");
    net_join(&net[lead], air_send, &ids[lead], 4, 100 + lead); run(2000); assert(net[lead].status == NET_ON && humans(&H) == 3 && seat_of(lead) == 0);
    until(PLAY); for (int k = 0; k < 20 && !H.seat[0].locked; k++) tap(lead, BTN_A); // 0152: a join slower than the how-to is still on "Who are you?" (the test's taps stop in a game): say who they are
    run(1000); assert(count_here(&H.m) == 2 && !H.m.here[0] && on_map(&H, 0)); all_same("... and comes back to the park map: the game goes on without them");
    // Breaks: seat 0 takes a break; a CPU plays the next game for them
    press[o] = BTN_CMD | ORDER_LOBBY; press_for[o] = 12; run(800); until(LOBBY);
    press[lead] = CMD_BREAK; press_for[lead] = 12; lazy[lead] = 1; run(600); assert(H.seat[0].stand && H.seat[0].brk && H.walk[0].sit);
    to_cabinet_by(o, t); tap(o, BTN_A); tap(o, BTN_A); until(PLAY); run(2000); assert(H.m.here[0] && H.seat[0].stand && H.seat[0].helped && H.boss == t);
    all_same("Park server: seat 0 on a break, a CPU plays for them");
    lazy[lead] = 0; run(1500); assert(!H.seat[0].stand);
    // Everyone leaves: nothing breaks; the next to come gets seat 0 and picks
    for (int i = 1; i < 4; i++) net_leave(&net[i]);
    run(2000); assert(humans(&H) == 0 && net[0].status == NET_ON);
    net_join(&net[2], air_send, &ids[2], 2, 102); run(3000); assert(net[2].status == NET_ON && seat_of(2) == 0 && humans(&H) == 1);
    net_join(&net[1], air_send, &ids[1], 1, 101); run(3000); assert(humans(&H) == 2);
    lead = 2; until(LOBBY); start(); until(PLAY); assert(H.boss == 0 && H.m.players == 2); all_same("Park server: everyone left; who comes next has seat 0 and plays");
    // A place on the park map that never comes back is freed, seat 0 too
    begin_server(3, 0, ok); cut[lead] = 1; run(62000); assert(!H.seat[0].on && humans(&H) == 2 && !net[0].peer[0].used);
    cut[lead] = 0; run(6000); assert(net[lead].status == NET_ON && humans(&H) == 3); all_same("Park server: seat 0 silent for a minute is freed, and joins again");
    // Ping Pong 1 against 1: 2 people fill it, the server takes no seat
    begin_server(2, 1, ok); start(); until(PLAY); assert(H.m.players == 2 && count_here(&H.m) == 2 && !strcmp(games[H.game]->name, "Ping Pong")); run(5000);
    all_same("Park server: Ping Pong, 1 against 1");
    // 10 people: every seat is a person's. An 11th finds it full
    begin_server(10, 0, bad); assert(humans(&H) == 10 && people(&H) == 10);
    n_dev = 12; net_join(&net[11], air_send, &ids[11], 3, 111); run(2000); assert(net[11].status == NET_FULL); n_dev = 11;
    start(); until(PLAY); assert(H.m.players == 10); all_same("Park server: 10 people, and the 11th is told it's full");
}
// Not next to each other (Adam, 2026-12-12): the room starter walks off, the room starter's own Wi-Fi drops, a late joiner on a full room of CPUs
static void play_to(Room *r, Row *row, int n, int phase) { for (int f = 0; f < 60 * 60 * 3 && r->phase != phase; f++) { for (int p = 0; p < n; p++) row->in[p] = (r->phase == HOWTO || r->phase == TEAMS) && f & 1 ? BTN_A : 0; if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1; room_step(r, row); } memset(row->in, 0, sizeof row->in); assert(r->phase == phase); }
static void starter_stories(void) {
    static Room r;
    Row row = { .present = 7, .in = { 0, 1, 2 } };
    room_start(&r, 31, 0); step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); press_(&r, &row, 1, BTN_A); assert(r.picker == 2);
    press_(&r, &row, 1, BTN_A); assert(r.starting > 170);
    row.in[2] = CMD_WHO; step_(&r, &row, 12); row.in[2] = 0; step_(&r, &row, 1); assert(r.starting && r.seat[2].locked && r.picker == 2); // "Change character" never calls the start off (0145)
    step_(&r, &row, 60); row.in[1] = CMD_WHO; step_(&r, &row, 12); row.in[1] = 0; step_(&r, &row, 1); assert(r.starting && r.picker == 2); // not even the picker's: only B
    play_to(&r, &row, 3, PLAY); assert(r.boss == 1 && r.m.here[0]);
    row.order = ORDER_CPU | 0; room_step(&r, &row); row.order = 0; assert(r.seat[0].stand && r.boss == 1); // the boss lets a CPU play for the room starter, who walked off
    step_(&r, &row, 120); assert(r.seat[0].stand && r.phase == PLAY);
    press_(&r, &row, 0, BTN_LEFT); assert(!r.seat[0].stand && r.m.here[0]); // back: any button
    row.order = ORDER_WITHOUT | 0; room_step(&r, &row); row.order = 0; assert(!r.m.here[0] && on_map(&r, 0) && r.seat[0].on && r.boss == 1); // or the game goes on without them
    row.order = ORDER_REMOVE | 0; room_step(&r, &row); row.order = 0; assert(!r.kick && r.seat[0].on); // never removed: that would close the room
    // Someone on the map wishes during a game: it counts (START > Games)
    row.present |= 8; row.in[3] = pick_order[5]; step_(&r, &row, 1); row.in[3] = 0; step_(&r, &row, 5); assert(on_map(&r, 3) && !r.m.here[3]);
    row.in[3] = WISH(2); step_(&r, &row, 12); row.in[3] = 0; step_(&r, &row, 1); assert(r.seat[3].wish == 3);
    // The boss changes on the results: the new one starts on "Play again" (0145)
    play_to(&r, &row, 4, RESULT); step_(&r, &row, 400); assert(r.boss == 1 && r.again);
    press_(&r, &row, 1, BTN_RIGHT); assert(!r.again);
    row.present &= ~2; step_(&r, &row, 2); assert(r.boss != 1 && r.again == again_fits(&r));
    printf("  ok: the room starter walks off: a CPU plays for them or the game goes on without them; no new character in the 3 seconds; wishes during a game\n");
}
static void opener_cut(void) { // the room starter's own Wi-Fi drops for 30 seconds: a guest keeps the open cabinet, a guest boss keeps the results
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(4, 0, ok);
    int s = seat_of(1);
    to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1 && H.boss == s);
    cut[0] = 1; run(30000); cut[0] = 0; run(5000);
    assert(H.picker == s + 1 && H.boss == s && net[1].live.picker == s + 1);
    all_same("the room starter's Wi-Fi drops for 30 seconds: the picker keeps the cabinet");
    tap(1, BTN_A); until(HOWTO);
    for (int k = 0; k < 8000 && H.phase != FINISH; k++) run(50);
    lazy[1] = 1; until(RESULT); assert(H.boss == s);
    cut[0] = 1; run(30000); cut[0] = 0; run(5000);
    assert(H.phase == RESULT && H.boss == s);
    lazy[1] = 0;
    all_same("... and a guest boss keeps the results");
}
static void full_join_story(void) { // a full room of CPUs: someone who joins during "starts in 3..." waits until it is over, so no CPU leaves the game that starts
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(2, 0, ok); n_dev = 3;
    tap(0, BTN_A); tap(0, BTN_UP); tap(0, BTN_TAB | BTN_RIGHT); assert(people(&H) == 10 && humans(&H) == 2);
    tap(0, BTN_B); tap(0, BTN_B); assert(!H.picker);
    tap(0, BTN_A); press[0] = BTN_A; press_for[0] = 8; run(500); assert(H.starting);
    net_join(&net[2], air_send, &ids[2], 9, 102); run(800); assert(H.starting && net[2].status == NET_JOINING && humans(&H) == 2);
    until(HOWTO); assert(H.m.players == 10 && people(&H) == 10);
    run(3000); assert(net[2].status == NET_JOINING && net[2].later && H.m.players == 10); // "Joining after this game..." (0148): no CPU leaves the game
    until(RESULT); run(1500); int s = seat_of(2); assert(net[2].status == NET_ON && s > 1 && !H.seat[s].cpu && H.seat[s].on && people(&H) == 10); // a CPU makes room on the results
    all_same("someone joins a full room of CPUs during the 3 seconds: they wait until the results, the start stays as it was");
}
// Someone joins on the teams screen, also when the room is now too big for the game (0145, Adam's answers to the review): the game starts without them,
// they walk the map and play the next one. Never a game for more than .max
static void teams_join_story(int g) {
    static Room r;
    const GameDef *d = games[g];
    if (d->max >= MAXP || d->even || (d->teams != TEAMS_ALWAYS && (d->teams != TEAMS_CAN || d->max < 3))) return;
    Row row = { .present = (1 << d->max) - 1 };
    room_start(&r, 9, g);
    for (int p = 0; p < d->max; p++) row.in[p] = p;
    step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.team_mode = 2; // teams chosen by hand
    cabinet_start(&r, &row); assert(r.phase == TEAMS);
    int j = d->max;
    row.present |= 1 << j; row.in[j] = j; step_(&r, &row, 1); row.in[j] = 0; step_(&r, &row, 2);
    assert(r.phase == TEAMS && r.seat[j].late && on_map(&r, j) && people(&r) == d->max && humans(&r) == d->max + 1); // still the teams screen, without them
    for (int f = 0; f < 120 && r.phase == TEAMS; f++) { for (int p = 0; p <= j; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); } // their A: a snowball on the map
    assert(r.phase == HOWTO && !r.m.here[j] && r.m.players == d->max && !r.seat[j].late && on_map(&r, j));
    for (int f = 0; f < 60 * 60 * 3 && r.phase != RESULT; f++) { for (int p = 0; p <= j; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in);
    assert(r.phase == RESULT && !again_fits(&r)); // too many for "Play again": only "Back to the park"
    step_(&r, &row, 400); press_(&r, &row, r.boss, BTN_A); press_(&r, &row, r.boss, BTN_A); step_(&r, &row, 2);
    assert(r.phase == LOBBY && on_map(&r, j));
    printf("  ok: someone joins on the teams screen (%d people is too many): the game starts without them\n", d->max + 1);
}

// Adam's answers to the review of 0145 (2026-12-12)
static void to_lobby_(Room *r, Row *row) { row->order = ORDER_LOBBY; room_step(r, row); row->order = 0; step_(r, row, 40); }
static void join_seat(Room *r, Row *row, int p, int chr) { row->present |= 1 << p; row->in[p] = chr; room_step(r, row); row->in[p] = 0; room_step(r, row); }
static void cpu_room(Room *r, Row *row, int humans_, int g) { // humans_ people in seats 0.., CPUs in every other seat: 10 seats taken
    room_start(r, 21, g);
    *row = (Row){ .present = (1 << humans_) - 1 };
    for (int p = 0; p < humans_; p++) row->in[p] = pick_order[p];
    step_(r, row, 1); memset(row->in, 0, sizeof row->in); step_(r, row, 40);
    for (int p = humans_; p < MAXP; p++) r->seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p, .side = p & 1 };
    step_(r, row, 2);
}
static void hush(Room *r) { for (int i = 0; i < 16; i++) r->m.noise[i].id = -1; }
static void free_one(Room *r, Row *row, int p) { for (int k = 0; k < 10 && !r->seat[p].locked; k++) { press_(r, row, p, BTN_RIGHT); press_(r, row, p, BTN_A); } } // "Who are you?": the next free one
static int heard(const Room *r, int id, int who) { int n = 0; for (int i = 0; i < 16; i++) n += r->m.noise[i].id == id && r->m.noise[i].who == who; return n; }
static void review_stories(void) {
    static Room r;
    Row row;
    // A CPU makes room: 2 people and 8 CPUs, a person joins in a CPU's seat. The CPU leaves with a puff of snow; the room is only full with 10 people
    cpu_room(&r, &row, 2, 0); assert(people(&r) == 10 && humans(&r) == 2 && r.seat[5].cpu && on_map(&r, 5));
    join_seat(&r, &row, 5, pick_order[5]); // as the character the CPU was
    assert(r.seat[5].on && !r.seat[5].cpu && r.seat[5].locked && r.poof > 20 && people(&r) == 10 && humans(&r) == 3);
    step_(&r, &row, 40); assert(r.news == 8 && !r.poof && on_map(&r, 5)); // "NAME joined!"
    for (int p = 2; p < MAXP; p++) if (p != 5) join_seat(&r, &row, p, pick_order[p]); // 10 people: every CPU gave way
    assert(humans(&r) == 10 && people(&r) == 10);
    for (int p = 0; p < MAXP; p++) assert(!r.seat[p].cpu);
    // ... also while a game is on: the CPU leaves the game, the person walks the map and plays the next one
    cpu_room(&r, &row, 2, 0); cabinet_start(&r, &row);
    for (int f = 0; f < 600 && r.phase != PLAY; f++) { for (int p = 0; p < 2; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 30);
    assert(r.phase == PLAY && r.m.here[7] && r.m.players == 10);
    join_seat(&r, &row, 7, pick_order[7]); step_(&r, &row, 5);
    assert(r.phase == PLAY && !r.m.here[7] && !r.seat[7].cpu && on_map(&r, 7) && count_here(&r.m) == 9);
    // Late joiners wait: someone joins during "starts in 3..."; it isn't called off, the game starts without them, and they play the next one
    room_start(&r, 23, 0); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    press_(&r, &row, 0, BTN_UP); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); assert(r.starting > 170);
    step_(&r, &row, 40); join_seat(&r, &row, 3, pick_order[8]); assert(r.starting && r.seat[3].late && on_map(&r, 3)); // a free character: on the map at once
    step_(&r, &row, 20); join_seat(&r, &row, 4, pick_order[0]); assert(r.starting && r.seat[4].late && !r.seat[4].locked); // someone's character: still choosing, that doesn't call it off either
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row);
    assert(r.phase == HOWTO && r.m.players == 3 && !r.m.here[3] && !r.m.here[4] && on_map(&r, 3) && !r.seat[3].late);
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) { for (int p = 0; p < 3; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 400);
    press_(&r, &row, 4, BTN_RIGHT); press_(&r, &row, 4, BTN_RIGHT); press_(&r, &row, 4, BTN_A); assert(r.seat[4].locked); // they choose someone free meanwhile
    assert(r.phase == RESULT && r.again && again_fits(&r)); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 2);
    assert(r.phase == HOWTO && r.m.here[3] && r.m.here[4] && r.m.players == 5); // "Play again": now they play
    // ... and B calls the 3 seconds off: who joined meanwhile is no longer late
    to_lobby_(&r, &row); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 30); row.present &= ~16; step_(&r, &row, 2);
    join_seat(&r, &row, 4, pick_order[7]); assert(r.seat[4].late); press_(&r, &row, 0, BTN_B); assert(!r.starting && !r.seat[4].late && people(&r) == 5);
    printf("  ok: a CPU makes room for a person (also in a game); late joiners during the 3 seconds wait for the next game\n");

    // Join sounds: one door for everyone per join on the park; while a game is on only the one who joins hears theirs (not over everyone's game)
    room_start(&r, 31, 0); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    hush(&r); join_seat(&r, &row, 3, pick_order[8]); step_(&r, &row, 5); // a free character
    assert(heard(&r, SFX_DOOR, EVERYONE) == 1 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && on_map(&r, 3));
    hush(&r); join_seat(&r, &row, 4, pick_order[0]); step_(&r, &row, 5); assert(!r.seat[4].locked && heard(&r, SFX_DOOR, EVERYONE) == 0); // someone's character: choosing, quiet
    free_one(&r, &row, 4); step_(&r, &row, 3);
    assert(r.seat[4].locked && heard(&r, SFX_CONFIRM, 4) == 1 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && heard(&r, SFX_DOOR, EVERYONE) == 1);
    cabinet_start(&r, &row); play_to(&r, &row, 5, PLAY);
    hush(&r); join_seat(&r, &row, 5, pick_order[0]); step_(&r, &row, 2); free_one(&r, &row, 5); step_(&r, &row, 3);
    assert(r.phase == PLAY && r.seat[5].locked && on_map(&r, 5) && heard(&r, SFX_DOOR, EVERYONE) == 0 && heard(&r, SFX_CONFIRM, EVERYONE) == 0 && heard(&r, SFX_DOOR, 5) == 1);
    printf("  ok: one join sound for everyone on the park, none over a game\n");

    // Party Mode's pages between games: only the picker presses A, like a single game's results
    room_start(&r, 25, PARTY); row = (Row){ .present = 7, .in = { 0, 1, 2 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.party = 0; cabinet_start(&r, &row); assert(r.phase == HOWTO && r.party_at == 0 && r.boss == 0);
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) { for (int p = 0; p < 3; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 400);
    assert(r.phase == RESULT && waits(&r) == 1);
    for (int k = 0; k < 4; k++) { press_(&r, &row, 1, BTN_A); press_(&r, &row, 2, BTN_A | BTN_B); } assert(r.phase == RESULT && r.party_at == 0); // the others: nothing
    press_(&r, &row, 0, BTN_A); step_(&r, &row, 2); assert(r.phase == HOWTO && r.party_at == 1); // the picker: the next game
    printf("  ok: Party Mode's pages between games: only the picker goes on\n");

    // A Team Party's win only counts for people who played at least one of its games: someone who joins during its last game isn't counted
    const char *path = "build/net/scores-party";
    remove(path); scores_load(path);
    room_start(&r, 27, PARTY); row = (Row){ .present = 15, .in = { 0, 1, 2, 3 } }; step_(&r, &row, 1); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    r.party = 0; r.party_teams = 1; cabinet_start(&r, &row); assert(r.phase == HOWTO && team_party(&r));
    for (int f = 0; f < 60 * 60 * 10 && r.phase != PODIUM; f++) {
        if (r.phase == PLAY && r.party_at == 2 && !r.seat[4].on) { row.present |= 16; row.in[4] = ALYSSA; room_step(&r, &row); row.in[4] = 0; continue; } // joins during the last game
        party_step(&r, &row, 4, r.party_at == 2 ? -1 : 0);
    }
    assert(r.phase == PODIUM && r.seat[4].on && !r.seat[4].played && r.seat[0].played && r.tally[0] > r.tally[1]);
    r.seat[4].side = 0; // on the winning team, but didn't play
    assert(scores_party(&r, 4) > 0);
    { char all[400] = ""; FILE *f = fopen(path, "r"); all[fread(all, 1, sizeof all - 1, f)] = 0; fclose(f);
      char not_[20]; snprintf(not_, sizeof not_, "party %d ", ALYSSA); assert(!strstr(all, not_) && strstr(all, "party ")); }
    printf("  ok: a Team Party's win only counts for who played one of its games\n");
}

// 0148: people who step away, the picker and the boss who walk off, joining and leaving. One room, no network
static void cmd_(Room *r, Row *row, int p, int c) { row->in[p] = c; step_(r, row, 12); row->in[p] = 0; step_(r, row, 1); } // a command from p's Miyoo (core.c sends it for 12 frames)
static void room_of(Room *r, Row *row, int n, int g, uint32_t seed) { room_start(r, seed, g); *row = (Row){ .present = (1 << n) - 1 }; for (int p = 0; p < n; p++) row->in[p] = p; step_(r, row, 1); memset(row->in, 0, sizeof row->in); step_(r, row, 40); }
static void howto_by(Room *r, Row *row, int mask) { // only these press A, until they are ready. If that is everyone, until the how-to is over
    for (int f = 0; f < 600 && r->phase == HOWTO && ((waits(r) & mask) || f < 2 || !(waits(r) & ~mask)); f++) { for (int p = 0; p < MAXP; p++) row->in[p] = mask >> p & 1 && waits(r) >> p & 1 && f & 1 ? BTN_A : 0; room_step(r, row); }
    memset(row->in, 0, sizeof row->in);
}
static void to_results(Room *r, Row *row) { for (int f = 0; f < 60 * 60 && r->phase != RESULT; f++) { if (r->phase == PLAY && r->m.tick > 120) r->m.over = 1; room_step(r, row); } assert(r->phase == RESULT); }
// Fixer (0150 audit): the CPUs that only even out the teams make room. Someone who joins goes to the team with fewer people, not fewer seats;
// "Play again" with teams chosen by hand drops a CPU that isn't needed any more, instead of adding one to the other team too
static void count_sides(const Room *r, int *people_, int *cpus) { for (int b = 0; b < 2; b++) people_[b] = cpus[b] = 0; for (int p = 0; p < MAXP; p++) if (r->seat[p].on && !r->seat[p].late) { if (r->seat[p].cpu) cpus[r->seat[p].side & 1]++; else people_[r->seat[p].side & 1]++; } }
// Curling (0157, Adam on version 28): with 3 or 4 (CPUs count) the teams may be chosen by hand, always even: at most 2 on a team, CPUs fill the smaller one.
// 2 people alone stay 1 v 1 without a teams screen. And the first turn of an end waits until the end's box is gone: no aiming, no power, no clock
static void curling_teams(int g) {
    static Room r;
    Row row;
    int h[2], c[2];
    static const struct { int people, cpus; int8_t side[4]; int red_people, blue_people, cpus_red, cpus_blue, starts; } plays[] = {
        { 2, 2, { 0, 0, 1, 1 }, 2, 0, 0, 2, 1 }, // both people against 2 CPUs (Adam's)
        { 2, 2, { 0, 1, 0, 1 }, 1, 1, 1, 1, 1 }, // each with a CPU
        { 2, 1, { 0, 0, 1 }, 2, 0, 0, 2, 1 },    // 2 people against a CPU: a second CPU joins it
        { 3, 1, { 0, 0, 0, 1 }, 3, 0, 0, 1, 0 }, // 3 against 1: never starts ("At most 2 on a team!")
        { 3, 1, { 0, 0, 1, 1 }, 2, 1, 0, 1, 1 }, // 3 people and a CPU, 2 v 2
        { 3, 0, { 0, 0, 1 }, 2, 1, 0, 1, 1 },    // 3 people, 2 v 1: a CPU joins the 1
    };
    for (int k = 0; k < (int)(sizeof plays / sizeof *plays); k++) {
        int n = plays[k].people, all = n + plays[k].cpus;
        room_of(&r, &row, n, g, 40 + k);
        for (int p = n; p < all; p++) r.seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p + 3 };
        r.team_mode = 2; cabinet_start(&r, &row);
        if (r.phase != TEAMS) { printf("Curling: %d people and %d CPUs get no teams screen\n", n, plays[k].cpus); exit(1); }
        for (int p = 0; p < all; p++) r.seat[p].side = plays[k].side[p];
        for (int f = 0; f < 300 && r.phase == TEAMS; f++) { for (int p = 0; p < n; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        memset(row.in, 0, sizeof row.in);
        if (!plays[k].starts) { assert(r.phase == TEAMS); continue; }
        count_sides(&r, h, c);
        if (r.phase != HOWTO || !r.m.teams || team_count(&r.m, 0) != team_count(&r.m, 1) || h[0] != plays[k].red_people || h[1] != plays[k].blue_people || c[0] != plays[k].cpus_red || c[1] != plays[k].cpus_blue) {
            printf("Curling, teams chosen by hand, %d people and %d CPUs: phase %d, red %d people %d CPUs, blue %d people %d CPUs\n", n, plays[k].cpus, r.phase, h[0], c[0], h[1], c[1]); exit(1);
        }
    }
    room_of(&r, &row, 2, g, 60); r.team_mode = 2; cabinet_start(&r, &row); // 2 people alone: 1 v 1, no teams screen
    assert(r.phase == HOWTO && r.m.teams && team_count(&r.m, 0) == 1 && team_count(&r.m, 1) == 1);
    for (int two = 0; two < 2; two++) { // the box at the start of the end: 120 frames for 1 v 1, 200 for 2 v 2 (the order). The thrower mashes A and holds Down all the time
        room_of(&r, &row, 2 + 2 * two, g, 70 + two); r.team_mode = 1; cabinet_start(&r, &row);
        for (int f = 0; f < 600 && r.phase != PLAY; f++) { for (int p = 0; p < MAXP; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; room_step(&r, &row); }
        assert(r.phase == PLAY && r.m.tick == 0);
        const CurlHead *cg = (const CurlHead *)r.state;
        int box = two ? 200 : 120;
        for (int f = 0; f < box + 40; f++) {
            for (int p = 0; p < MAXP; p++) row.in[p] = p == cg->thrower ? BTN_DOWN | (f & 1 && f < box ? BTN_A : 0) : 0; // A only while the box is up
            int tick = r.m.tick;
            room_step(&r, &row);
            if (tick < box && (cg->phase != 0 || cg->t != 0)) { printf("Curling: the turn started under the end's box (tick %d, t %d)\n", tick, (int)cg->t); exit(1); }
        }
        assert(r.phase == PLAY && cg->phase == 0 && cg->turn == 0 && cg->t > 30); // after the box: the turn and its clock run
    }
    printf("  ok: Curling: teams chosen by hand with 3 or 4 (CPUs fill to 2 v 2, never 3 v 1); 2 alone: 1 v 1; the first turn waits for the end's box\n");
    // Setup (0157): the picker picks 8 stones a team at the cabinet; it is part of the room, so every Miyoo starts the same game. Party Mode: always 4
    room_of(&r, &row, 3, g, 80);
    press_(&r, &row, 0, BTN_UP); press_(&r, &row, 0, BTN_A); step_(&r, &row, 30); assert(r.picker == 1);
    for (int k = 0; k < 3; k++) press_(&r, &row, 0, BTN_RIGHT);
    assert(r.focus == 3); press_(&r, &row, 0, BTN_A); assert(r.picking == 3 && r.pick == 0 && !r.setup);
    press_(&r, &row, 1, BTN_RIGHT); assert(!r.setup); // only the picker
    press_(&r, &row, 0, BTN_RIGHT); assert(r.setup == 1);
    press_(&r, &row, 0, BTN_DOWN); press_(&r, &row, 0, BTN_RIGHT); assert(r.pick == 1 && r.team_mode == 2); // the teams row: 3 people may choose
    press_(&r, &row, 0, BTN_LEFT); assert(r.team_mode == 1);
    press_(&r, &row, 0, BTN_A); assert(r.picking == 0 && r.setup == 1);
    press_(&r, &row, 0, BTN_RIGHT); press_(&r, &row, 0, BTN_A); // Start!
    for (int f = 0; f < 300 && r.phase != HOWTO; f++) room_step(&r, &row);
    const CurlHead *cg = (const CurlHead *)r.state;
    assert(r.phase == HOWTO && r.m.setup == 1 && cg->turns == 16);
    room_of(&r, &row, 2, PARTY, 81); r.setup = 1; // a Party: Curling as its second game
    cabinet_start(&r, &row);
    int curl_seen = 0;
    for (int f = 0; f < 60 * 60 * 3 && r.phase != PODIUM && !curl_seen; f++) {
        if (r.phase == RESULT && r.party_at == 0) r.used = ~(1 << g);
        party_step(&r, &row, 2, 0);
        if (r.phase == HOWTO && r.game == g) { assert(r.m.setup == 0 && cg->turns == 8); curl_seen = 1; }
    }
    assert(curl_seen);
    printf("  ok: Curling's Setup: the picker chooses 8 stones a team (16 an end), the teams too; Party Mode plays 4\n");
}
static void even_team_stories(void) {
    static Room r;
    Row row;
    int h[2], c[2];
    // a Team Party of 5 with random teams: 3 against 2 and a CPU. A 6th joins on the results of game 1, in a seat that isn't the CPU's: 3 against 3, no CPU
    row = (Row){ .present = 31 };
    room_start(&r, 16, PARTY);
    for (int p = 0; p < 5; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in);
    step_(&r, &row, 40);
    row.in[0] = BTN_UP; room_step(&r, &row); row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row);
    r.party = 0; r.focus = 3;
    int keys[] = { BTN_A, BTN_RIGHT, BTN_DOWN, BTN_RIGHT, BTN_A };
    for (int k = 0; k < 5; k++) { row.in[0] = keys[k]; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row); }
    assert(r.party_teams == 1);
    r.party = 0; r.focus = 0; row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row);
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) party_step(&r, &row, 5, 0);
    count_sides(&r, h, c); assert(r.phase == RESULT && h[0] + h[1] == 5 && c[0] + c[1] == 1);
    int j = 0, at = r.party_at;
    while (r.seat[j].on) j++;
    j++; // not the CPU's seat (the first free one): the next
    row.present |= 1 << j; row.in[j] = 7; room_step(&r, &row); row.in[j] = 0;
    for (int f = 0; f < 60 * 60 && !(r.phase == HOWTO && r.party_at != at); f++) party_step(&r, &row, 5, 0);
    count_sides(&r, h, c); assert(r.phase == HOWTO && h[0] == 3 && h[1] == 3 && !c[0] && !c[1]);
    // Ping Pong, teams chosen by hand, 3 against 2 and a CPU. Someone on red leaves on the results: Play again is 2 against 2, no CPU
    int pp = 0;
    while (pp < game_count && strcmp(games[pp]->name, "Ping Pong")) pp++;
    for (int join = 0; join < 2 && pp < game_count; join++) {
        room_of(&r, &row, 5, pp, 23); r.team_mode = 2; cabinet_start(&r, &row); assert(r.phase == TEAMS);
        for (int p = 0; p < 5; p++) r.seat[p].side = p >= 3;
        for (int f = 0; f < 600 && r.phase == TEAMS; f++) { for (int p = 0; p < 5; p++) row.in[p] = f & 1 && f > 30 ? BTN_A : 0; room_step(&r, &row); }
        memset(row.in, 0, sizeof row.in);
        count_sides(&r, h, c); assert(h[0] == 3 && h[1] == 2 && !c[0] && c[1] == 1);
        for (int f = 0; f < 60 * 60 * 5 && r.phase != RESULT; f++) { for (int p = 0; p < 5; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : r.phase == PLAY && f % 64 < 4 ? (f & 64 ? BTN_B : BTN_A) : 0; if (r.phase == PLAY && r.m.tick > 600) r.m.over = 1; room_step(&r, &row); } // Ping Pong waits for picks and serves
        memset(row.in, 0, sizeof row.in); assert(r.phase == RESULT);
        if (join) { int k = 0; while (r.seat[k].on) k++; k++; row.present |= 1 << k; row.in[k] = 7; room_step(&r, &row); row.in[k] = 0; } // ... or someone joins, not in the CPU's seat: 3 against 3
        else row.present &= ~(1 << 1);
        step_(&r, &row, 400);
        press_(&r, &row, r.boss, BTN_A); press_(&r, &row, r.boss, BTN_A); step_(&r, &row, 2);
        count_sides(&r, h, c); assert(r.phase == HOWTO && h[0] == 2 + join && h[1] == 2 + join && !c[0] && !c[1]);
    }
    printf("  ok: someone who joins goes to the team with fewer people; a CPU that only evened out the teams makes room (Team Party, Play again with chosen teams)\n");
}
// 0148's looks and sounds: random Ping Pong teams put 2 people on opposite sides; the teams screen plays the park's song, the how-to the game's
static void looks_stories(void) {
    static Room r;
    Row row;
    int pong = -1, hockey = -1;
    for (int g = 0; g < game_count; g++) { if (!strcmp(games[g]->name, "Ping Pong")) pong = g; if (!strcmp(games[g]->name, "Ice Hockey")) hockey = g; }
    for (int seed = 1; pong >= 0 && seed <= 40; seed++) { // 2 people and a CPU: always 2 v 2, each person with a CPU, so the people play each other
        room_of(&r, &row, 2, pong, seed);
        r.seat[2] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = 5, .shown = 1 }; step_(&r, &row, 2);
        cabinet_start(&r, &row); assert(r.phase == HOWTO && r.m.teams && r.m.here[0] && r.m.here[1]);
        assert(r.seat[0].side != r.seat[1].side && people(&r) == 4);
    }
    if (pong >= 0) for (int tab = TAB_VERSUS; tab <= TAB_TEAMS; tab++) { int list[48], n = grid_list(tab, 0, list), at = 0; while (at < n && list[at] != pong) at++; assert(at < n); } // on the Versus and the Teams tab
    if (hockey >= 0) {
        r.game = hockey; r.party_at = -1; r.phase = TEAMS; assert(room_song(&r) == SONG_MAP);
        r.phase = HOWTO; assert(room_song(&r) == games[hockey]->song);
        r.phase = LOBBY; assert(room_song(&r) == SONG_MAP);
    }
    printf("  ok: Ping Pong's random teams put 2 people on opposite sides, it is on Versus and Teams; the teams screen plays the park's song\n");
}
static void break_stories(void) {
    static Room r;
    Row row;
    // The room opener faces down like everyone else: a curious first A is a snowball, not the cabinet
    room_of(&r, &row, 3, 0, 41);
    assert(r.walk[0].face == FACE_DOWN && !at_cabinet(&r, 0)); press_(&r, &row, 0, BTN_A); assert(!r.picker && r.walk[0].ball > 0);
    // Take a break on the map: a bench, nobody moves them, and the next game a CPU plays for them
    cmd_(&r, &row, 1, CMD_BREAK);
    assert(r.seat[1].stand && r.seat[1].rest && r.walk[1].sit >= 1 && r.walk[1].sit <= 3 && r.news == NEWS_BREAK && r.news_who == pick_order[r.seat[1].cursor]);
    Walker was = r.walk[1]; step_(&r, &row, 300); assert(r.walk[1].sit == was.sit && r.walk[1].cx == was.cx && r.walk[1].cy == was.cy && r.seat[1].stand);
    cabinet_start(&r, &row); assert(r.phase == HOWTO && r.m.here[1] && r.seat[1].ready && !(waits(&r) >> 1 & 1)); // never waited for
    howto_by(&r, &row, 1 | 4); assert(r.phase == COUNT && r.seat[1].stand);
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    step_(&r, &row, 60); assert(r.phase == PLAY && r.seat[1].stand && r.seat[1].helped);
    // ... and in a game: the boss pauses, then takes a break from the START menu. The pause lifts, a CPU plays for them. Anyone else: their menu, no pause (0150)
    row.in[2] = BTN_PAUSE; step_(&r, &row, 2); row.in[2] = 0; step_(&r, &row, 2); assert(!r.pause);
    row.in[0] = BTN_PAUSE; step_(&r, &row, 2); row.in[0] = 0; step_(&r, &row, 2); assert(r.pause == 1);
    cmd_(&r, &row, 0, CMD_BREAK); assert(!r.pause && r.seat[0].stand && r.news == NEWS_BOSS_BREAK && r.news_who == pick_order[r.seat[0].cursor] && r.news_by == pick_order[r.seat[r.boss].cursor]); press_(&r, &row, 0, BTN_UP); assert(!r.seat[0].stand); // "Adam on a break, Charly is boss"
    cmd_(&r, &row, 2, CMD_BREAK); assert(!r.pause && r.seat[2].stand && r.news == NEWS_BREAK);
    to_results(&r, &row); step_(&r, &row, 400); press_(&r, &row, 0, BTN_A); press_(&r, &row, 0, BTN_A); step_(&r, &row, 2);
    assert(r.phase == HOWTO && r.m.here[1] && r.m.here[2] && r.seat[1].stand && r.seat[2].stand); // "Play again": still on their break, every next game
    row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 5);
    assert(r.phase == LOBBY && r.walk[1].sit && r.walk[2].sit && r.walk[1].sit != r.walk[2].sit && r.walk[1].sit <= 3 && r.walk[2].sit <= 3); // back in the park: each on a bench of their own
    // Any button brings them back: they stand up next to the bench
    press_(&r, &row, 1, BTN_LEFT); assert(!r.seat[1].stand && !r.seat[1].rest && !r.walk[1].sit && r.news == NEWS_BACK);
    printf("  ok: take a break on the map and in a game: a bench and a Break tag, a CPU plays every game, any button brings them back\n");

    // The picker puts someone on the map on a break; nobody else can, and never more than a break
    press_(&r, &row, 0, BTN_A); assert(r.picker == 1); // the room starter is round the cabinet again, facing it
    row.order = ORDER_CPU | 1; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); assert(r.seat[1].stand && r.walk[1].sit && r.seat[1].on);
    press_(&r, &row, 1, BTN_A); assert(!r.seat[1].stand);
    cmd_(&r, &row, 1, BTN_CMD | ORDER_CPU | 0); assert(!r.seat[0].stand); // not the picker: nothing
    press_(&r, &row, 2, BTN_UP); assert(!r.seat[2].stand); // seat 2 was still on a break: a button brings them back
    press_(&r, &row, 0, BTN_B); assert(!r.picker); // closed
    cmd_(&r, &row, 2, CMD_TREE); walk_to(&r, &row, 2, 14, 17, FACE_RIGHT); press_(&r, &row, 2, BTN_A); assert(r.picker == 3); // a guest picks
    row.order = ORDER_CPU | 1; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); assert(!r.seat[1].stand); // the room starter isn't the picker now
    cmd_(&r, &row, 2, BTN_CMD | ORDER_CPU | 0); assert(r.seat[0].stand && r.walk[0].sit && r.seat[0].on); // the guest picker puts the room starter on a break
    cmd_(&r, &row, 2, BTN_CMD | ORDER_REMOVE | 1); assert(r.seat[1].on && !r.kick); // never more than a break
    press_(&r, &row, 0, BTN_RIGHT); assert(!r.seat[0].stand);
    printf("  ok: the picker puts someone on a break on the map, nobody else can, never more than that\n");

    // 0152: on the how-to the boss starts the game (held A, or "Start the game"): nobody who didn't press A becomes a CPU, they play
    room_of(&r, &row, 3, 0, 43); cabinet_start(&r, &row); howto_by(&r, &row, 1); assert(r.phase == HOWTO && waits(&r) == 6);
    row.order = ORDER_GO; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 50);
    assert(r.phase == COUNT && !r.seat[1].stand && !r.seat[2].stand && !r.seat[0].stand);
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    row.in[2] = BTN_RIGHT; step_(&r, &row, 3); assert(r.m.held[2] & BTN_RIGHT); row.in[2] = 0; // they play themselves
    cmd_(&r, &row, 1, CMD_BREAK); assert(r.seat[1].stand); // a CPU only for who chooses "Take a break: a CPU plays"
    printf("  ok: the boss starts the game from the how-to: nobody becomes a CPU for not pressing A, only by choosing it\n");

    // The picker leaves, or takes a break, during "starts in 3...": it starts anyway, the boss passes on
    room_of(&r, &row, 3, 0, 45); walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); press_(&r, &row, 1, BTN_A); press_(&r, &row, 1, BTN_A); assert(r.starting > 170 && r.picker == 2);
    step_(&r, &row, 30); cmd_(&r, &row, 1, CMD_BREAK); assert(r.starting && !r.picker && r.boss != 1);
    for (int f = 0; f < 200 && r.phase == LOBBY; f++) room_step(&r, &row);
    assert(r.phase == HOWTO && r.m.here[1] && r.seat[1].stand && r.boss == 2 && r.m.players == 3);
    printf("  ok: the picker takes a break or leaves during the 3 seconds: the game starts anyway\n");
}
static void fixer_stories(void) { // the review of 0148
    static Room r;
    Row row;
    // A short Wi-Fi drop never ends a break: only their own button does (Seat.brk). On the map, then in a game
    room_of(&r, &row, 3, 0, 61); cmd_(&r, &row, 1, CMD_BREAK); assert(r.seat[1].stand && r.seat[1].brk && r.walk[1].sit);
    row.away = 2; step_(&r, &row, 200); row.away = 0; step_(&r, &row, 5); assert(r.seat[1].stand && r.walk[1].sit && r.news == NEWS_BREAK);
    cmd_(&r, &row, 1, CMD_ALIVE); assert(r.seat[1].stand); // a button in their menu doesn't either
    cabinet_start(&r, &row); howto_by(&r, &row, 1 | 4); for (int f = 0; f < 300 && r.phase != PLAY; f++) room_step(&r, &row);
    cmd_(&r, &row, 2, CMD_BREAK); row.away = 6; step_(&r, &row, 180); row.away = 0; step_(&r, &row, 5); assert(r.phase == PLAY && r.seat[1].stand && r.seat[2].stand && !r.wait);
    press_(&r, &row, 2, BTN_UP); assert(!r.seat[2].stand && !r.seat[2].brk);
    printf("  ok: a short Wi-Fi drop never ends a break, a button does\n");
    // Everyone on a break: the results wait, CPUs never start games by themselves
    cmd_(&r, &row, 0, CMD_BREAK); cmd_(&r, &row, 2, CMD_BREAK); assert(r.seat[0].stand && r.seat[1].stand && r.seat[2].stand);
    to_results(&r, &row); step_(&r, &row, 60 * 60 * 5); assert(r.phase == RESULT && r.timer > 60 * 60 * 4);
    press_(&r, &row, 2, BTN_LEFT); assert(!r.seat[2].stand && r.boss == 2 && r.phase == RESULT && waits(&r) == 4); // back: they choose
    printf("  ok: everyone on a break: the results wait for someone to come back\n");
    // A button in a menu counts: a picker busy in Settings (CMD_ALIVE every 5 s) is never gone on for
    room_of(&r, &row, 3, 0, 63); walk_to(&r, &row, 0, 14, 17, FACE_RIGHT); press_(&r, &row, 0, BTN_A); assert(r.picker == 1);
    walk_to(&r, &row, 1, 16, 17, FACE_LEFT); assert(at_cabinet(&r, 1));
    for (int k = 0; k < 30; k++) { step_(&r, &row, 300); cmd_(&r, &row, 0, CMD_ALIVE); assert(!can_take(&r, 1)); }
    assert(r.picker == 1 && !r.seat[0].stand); step_(&r, &row, IDLE_CABINET); assert(can_take(&r, 1));
    printf("  ok: a picker who presses buttons in a menu is never gone on for\n");
    // 0152: the how-to waits only for the boss, ready or not. After 30 seconds without a button from them anyone in the game may start it (ready or not); nobody becomes a CPU
    room_of(&r, &row, 3, 0, 65); cabinet_start(&r, &row); howto_by(&r, &row, 1 | 2); assert(r.phase == HOWTO && waits(&r) == 4 && r.seat[0].ready);
    step_(&r, &row, IDLE_BOSS - 60); assert(!can_take(&r, 1) && !can_take(&r, 2)); step_(&r, &row, 60); assert(can_take(&r, 1) && can_take(&r, 2) && !can_take(&r, 0));
    cmd_(&r, &row, 2, CMD_TAKE); step_(&r, &row, 40); assert(r.phase == COUNT && r.boss == 2 && !r.seat[0].stand && !r.seat[1].stand && !r.seat[2].stand && r.news == NEWS_GOES_ON);
    printf("  ok: a boss who does nothing on the how-to: after 30 seconds anyone in the game starts it, nobody becomes a CPU\n");
}
static void take_stories(void) { // after a long time without a button, someone goes on for the picker or the boss (0148)
    static Room r;
    Row row;
    // The cabinet: never while the picker presses buttons; after 60 seconds without one, someone else at the cabinet
    room_of(&r, &row, 3, 0, 51); cabinet_start(&r, &row); row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 2); // back round the cabinet
    press_(&r, &row, 0, BTN_A); assert(r.picker == 1);
    walk_to(&r, &row, 1, 14, 17, FACE_RIGHT); assert(!at_cabinet(&r, 2));
    for (int k = 0; k < 100; k++) { step_(&r, &row, 98); press_(&r, &row, 0, k & 1 ? BTN_LEFT : BTN_RIGHT); assert(!can_take(&r, 1)); } // 2.7 minutes of a picker who looks round
    cmd_(&r, &row, 1, CMD_TAKE); assert(r.picker == 1);
    step_(&r, &row, IDLE_CABINET - 200); assert(!can_take(&r, 1)); cmd_(&r, &row, 1, CMD_TAKE); assert(r.picker == 1); // 59 seconds: not yet
    step_(&r, &row, 200); assert(can_take(&r, 1) && !can_take(&r, 2) && !can_take(&r, 0)); // 2 isn't at the cabinet
    cmd_(&r, &row, 1, CMD_TAKE);
    assert(r.picker == 2 && r.boss == 1 && r.news == NEWS_GOES_ON && r.news_who == pick_order[r.seat[1].cursor] && r.news_by == pick_order[r.seat[0].cursor] && !can_take(&r, 0));
    printf("  ok: the cabinet: never while the picker presses buttons, after 60 seconds someone at it goes on for them\n");

    // The boss on the how-to: 30 seconds, then anyone in the game starts it (0152: ready or not, and nobody becomes a CPU)
    room_of(&r, &row, 3, 0, 53); cabinet_start(&r, &row); howto_by(&r, &row, 2); assert(r.phase == HOWTO && r.boss == 0 && waits(&r) == 5);
    step_(&r, &row, IDLE_BOSS - 60); assert(!can_take(&r, 1)); step_(&r, &row, 60); assert(can_take(&r, 1) && can_take(&r, 2));
    cmd_(&r, &row, 1, CMD_TAKE); step_(&r, &row, 40); assert(r.phase == COUNT && r.boss == 1 && !r.seat[0].stand && !r.seat[2].stand && r.news == NEWS_GOES_ON);
    cmd_(&r, &row, 0, CMD_BREAK); cmd_(&r, &row, 2, CMD_BREAK); assert(r.seat[0].stand && r.seat[2].stand); // CPUs for the next part: they chose it
    // ... in a "Waiting for" pause: a CPU plays for whom it waits for
    for (int f = 0; f < 200 && r.phase != PLAY; f++) room_step(&r, &row);
    press_(&r, &row, 0, BTN_UP); press_(&r, &row, 2, BTN_UP); assert(!r.seat[0].stand && !r.seat[2].stand); step_(&r, &row, 60);
    row.away = 4; step_(&r, &row, 5); assert(r.wait == 4 && r.boss == 1);
    step_(&r, &row, IDLE_BOSS - 30); assert(!can_take(&r, 0)); step_(&r, &row, 40); assert(can_take(&r, 0) && !can_take(&r, 1));
    cmd_(&r, &row, 0, CMD_TAKE); assert(!r.wait && r.seat[2].stand && r.boss == 0);
    row.away = 0; step_(&r, &row, 200); assert(!r.seat[2].stand && r.phase == PLAY && !r.thaw); // connected again: theirs again
    // ... in a START pause (only the boss pauses, 0150) when the boss presses nothing more
    row.in[0] = BTN_PAUSE; step_(&r, &row, 2); row.in[0] = 0; step_(&r, &row, IDLE_BOSS + 10); assert(r.pause == 1 && can_take(&r, 1) && can_take(&r, 2));
    cmd_(&r, &row, 1, CMD_TAKE); assert(!r.pause && r.boss == 1 && r.thaw);
    // ... on the results: on with the choice that shows ("Play again")
    to_results(&r, &row); step_(&r, &row, 300); assert(r.boss == 1 && !can_take(&r, 0)); step_(&r, &row, IDLE_BOSS); assert(can_take(&r, 0) && can_take(&r, 2));
    cmd_(&r, &row, 2, CMD_TAKE); assert(r.phase == HOWTO && r.boss == 2 && r.m.players == 3);
    printf("  ok: the boss, 30 seconds: the how-to, a lost connection's pause, a START pause, the results\n");

    // ... the teams screen (Ice Hockey, choose teams)
    room_of(&r, &row, 4, 2, 55); r.team_mode = 2; cabinet_start(&r, &row); assert(r.phase == TEAMS);
    step_(&r, &row, 30); press_(&r, &row, 1, BTN_A); press_(&r, &row, 2, BTN_A); step_(&r, &row, IDLE_BOSS + 10); assert(can_take(&r, 1) && !can_take(&r, 3));
    cmd_(&r, &row, 1, CMD_TAKE); assert(r.phase == HOWTO && r.boss == 1 && r.seat[0].stand && r.seat[3].stand);
    // ... and Party Mode's pages between games and its podium
    room_of(&r, &row, 3, PARTY, 57); r.party = 0; cabinet_start(&r, &row); assert(r.party_at == 0);
    for (int k = 0; k < 3; k++) {
        howto_by(&r, &row, 7); to_results(&r, &row); step_(&r, &row, 400 + IDLE_BOSS); int b = r.boss, q = (b + 1) % 3;
        assert(can_take(&r, q)); cmd_(&r, &row, q, CMD_TAKE); assert(r.boss == q && (k < 2 ? r.phase == HOWTO && r.party_at == k + 1 : r.phase == PODIUM));
    }
    step_(&r, &row, 180 + IDLE_BOSS); assert(can_take(&r, (r.boss + 1) % 3)); cmd_(&r, &row, (r.boss + 1) % 3, CMD_TAKE); assert(r.phase == LOBBY);
    printf("  ok: the boss, 30 seconds: the teams screen, Party Mode's pages and its podium\n");
}
static void net_away_stories(void) { // 0148 over the simulated Wi-Fi: the same on every Miyoo
    struct Wifi ok = { 6, 20, 2, 400 };
    // Take a break on the map: a CPU plays the next game for them; a button brings them back
    begin(3, 0, ok); int s = seat_of(1), t = seat_of(2);
    press[1] = CMD_BREAK; press_for[1] = 12; run(600); assert(H.seat[s].stand && H.walk[s].sit && net[2].live.seat[s].stand);
    lazy[1] = 1; start(); until(PLAY); run(2000); assert(H.m.here[s] && H.seat[s].stand && H.seat[s].helped);
    all_same("take a break on the map: a CPU plays the next game for them");
    lazy[1] = 0; run(1500); assert(!H.seat[s].stand);
    ask(2, BTN_PAUSE); run(300); assert(!H.pause); ask(2, CMD_BREAK); lazy[2] = 1; run(600); assert(!H.pause && H.seat[t].stand); // in a game, from the START menu: only the boss pauses (0150)
    lazy[2] = 0; run(1500); assert(!H.seat[t].stand);
    ask(0, BTN_PAUSE); run(300); assert(H.pause == 1); ask(0, CMD_BREAK); lazy[0] = 1; run(600); assert(!H.pause && H.seat[0].stand); lazy[0] = 0; run(1500); assert(!H.seat[0].stand);
    all_same("take a break in a game: a CPU plays; the boss's pause lifts"); lazy[2] = 0; run(1500); assert(!H.seat[t].stand);
    // The picker leaves during "starts in 3...": the game starts anyway
    begin(3, 0, ok); s = seat_of(1); to_cabinet(s); tap(1, BTN_A); assert(H.picker == s + 1); press[1] = BTN_A; press_for[1] = 8; run(600); assert(H.starting);
    net_leave(&net[1]); run(400); assert(H.starting && !H.picker && H.boss != s); until(HOWTO); assert(H.m.players == 2 && H.boss == seat_of(2) || H.boss == 0);
    all_same("the picker leaves during the 3 seconds: the game starts anyway");
    // The cabinet: a picker who doesn't press anything for a minute; Miyoo 1 goes on for them
    begin(3, 0, ok); s = seat_of(1); tap(0, BTN_A); assert(H.picker == 1); to_cabinet(s);
    for (int k = 0; k < 4; k++) { run(20000); tap(0, k & 1 ? BTN_LEFT : BTN_RIGHT); } // the picker looks round now and then: never taken over
    press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.picker == 1);
    run(61000); assert(can_take(&H, s)); press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.picker == s + 1 && H.boss == s && net[2].live.picker == s + 1);
    all_same("a picker who pressed nothing for a minute: someone at the cabinet goes on for them");
    // The boss on the how-to: 30 seconds, then Miyoo 1 starts the game; nobody becomes a CPU (0152)
    begin(3, 0, ok); s = seat_of(1); t = seat_of(2); lazy[0] = lazy[2] = 1; start(); until(HOWTO); run(29000); press[1] = CMD_TAKE; press_for[1] = 12; run(500); assert(H.phase == HOWTO);
    run(2000); assert(can_take(&H, s)); press[1] = CMD_TAKE; press_for[1] = 12; run(1000); assert(H.phase == COUNT && H.boss == s && !H.seat[0].stand && !H.seat[t].stand);
    until(PLAY); run(1000); all_same("a boss who pressed nothing for 30 seconds on the how-to: someone starts it, nobody becomes a CPU");
    lazy[0] = lazy[2] = 0; run(2000); assert(!H.seat[0].stand && !H.seat[t].stand);
    // A Miyoo that never comes back: its place on the park map is freed after a minute (not while it knocks, not in a game); it can join again
    begin(3, 0, ok); s = seat_of(2); cut[2] = 1; run(55000); assert(H.seat[s].on && H.gone >> s & 1);
    run(7000); assert(!H.seat[s].on && humans(&H) == 2 && !(net[0].peer[s].used) && !net[1].live.seat[s].on);
    printf("  ok: a place on the park map silent for a minute is freed\n");
    cut[2] = 0; run(6000); assert(net[2].status == NET_ON && humans(&H) == 3 && H.seat[seat_of(2)].on);
    all_same("... and that Miyoo joins again by itself");
    s = seat_of(2); press[2] = CMD_BREAK; press_for[2] = 12; lazy[2] = 1; run(600); assert(H.seat[s].brk); cut[2] = 1; run(120000); assert(H.seat[s].on && H.seat[s].stand && H.walk[s].sit); // on a break, put down: 10 minutes
    cut[2] = 0; run(4000); assert(H.seat[s].on && H.seat[s].stand); lazy[2] = 0; press[2] = BTN_UP; press_for[2] = 8; run(1500); assert(!H.seat[s].stand);
    all_same("a Miyoo on a break that sleeps for 2 minutes keeps its place and its break");
    start(); until(PLAY); s = seat_of(2); cut[2] = 1; run(70000); assert(H.seat[s].on && H.wait >> s & 1); cut[2] = 0; run(4000); assert(!H.wait && H.seat[s].on);
    all_same("in a game a lost place waits, also for over a minute");
}
// ---- 0152 (feedback on version 26): hold A to start, the cabinet's hand-off, a break without a cloud
static void feedback_stories(void) {
    static Room r;
    Row row;
    // Hold A to start: on the how-to only the boss's held A counts (hold_on), ready or not, and not before the page is up. Nobody else can
    room_of(&r, &row, 3, 0, 71); cabinet_start(&r, &row); assert(r.phase == HOWTO && r.boss == 0 && !r.seat[0].ready);
    assert(!hold_on(&r, 0, 0, BTN_A, BTN_A) || r.timer >= 30); step_(&r, &row, 40);
    assert(hold_on(&r, 0, 0, BTN_A, BTN_A) == 1 && hold_on(&r, 0, 1, BTN_A, 0) == 2 && hold_on(&r, 0, HOLD_GO, BTN_A, 0) == HOLD_GO && !hold_on(&r, 0, 5, 0, 0)); // the boss, not ready yet
    assert(!hold_on(&r, 1, 0, BTN_A, BTN_A) && !hold_on(&r, 2, 0, BTN_A, BTN_A)); // nobody else
    press_(&r, &row, 1, BTN_A); press_(&r, &row, 1, BTN_A); assert(r.seat[1].ready && r.phase == HOWTO); // anyone else's A only shows they're ready
    step_(&r, &row, 600); assert(r.phase == HOWTO); // the room never starts by itself while the boss is here
    row.order = ORDER_GO; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 5); // what core.c sends when the boss's bar is full
    assert(r.phase == COUNT && !r.seat[0].stand && !r.seat[1].stand && !r.seat[2].stand && r.m.here[2]);
    printf("  ok: hold A to start: only the boss, ready or not; the others' A shows they're ready; nobody becomes a CPU\n");
    // Everyone ready starts it too, without holding (a boss alone with CPUs taps A twice)
    room_of(&r, &row, 3, 0, 72); cabinet_start(&r, &row); howto_by(&r, &row, 7); assert(r.phase == COUNT);
    printf("  ok: everyone ready: it starts without holding\n");

    // The cabinet's hand-off: the picker closes it while two watch; the first watcher after them picks (their face on the cabinet, "You pick the game now!").
    // The old picker comes back: they watch. Someone at the cabinet who never pressed A doesn't get it. Walking away stops watching
    room_of(&r, &row, 4, 0, 73);
    walk_to(&r, &row, 0, 14, 17, FACE_RIGHT); walk_to(&r, &row, 1, 16, 17, FACE_LEFT); walk_to(&r, &row, 2, 15, 18, FACE_UP);
    press_(&r, &row, 2, BTN_A); assert(r.picker == 3);
    press_(&r, &row, 1, BTN_A); assert(r.watch == 2); // 1 watches; 0 stands there without pressing A
    press_(&r, &row, 2, BTN_B); assert(r.picker == 2 && r.boss == 1 && r.news == NEWS_PICKS && r.news_who == pick_order[r.seat[1].cursor] && !r.watch);
    press_(&r, &row, 2, BTN_A); assert(r.picker == 2 && r.watch == 4); // the old picker comes back: watching, not picking
    press_(&r, &row, 2, BTN_DOWN); step_(&r, &row, 20); assert(!r.watch); // walked away: not watching
    press_(&r, &row, 1, BTN_B); assert(!r.picker); // nobody watches: free, also for 0 who stands there
    press_(&r, &row, 0, BTN_A); assert(r.picker == 1);
    walk_to(&r, &row, 3, 15, 18, FACE_UP); press_(&r, &row, 3, BTN_A); assert(r.watch == 8);
    cmd_(&r, &row, 0, CMD_BREAK); assert(r.picker == 4 && r.boss == 3 && r.news == NEWS_PICKS); // the picker takes a break: the watcher picks
    row.present = 7; step_(&r, &row, 3); assert(!r.picker && !r.seat[3].on); // the new picker leaves, nobody watching: free
    printf("  ok: the cabinet's hand-off: the first watcher picks and is told; the old picker comes back as a watcher; leaving or a break hands it on too\n");

    // Take a break: the puff of snow they sat down in fades (it stayed over them like a cloud). All three benches taken: on the snow, no puff
    room_of(&r, &row, 5, 0, 74);
    for (int p = 1; p <= 4; p++) cmd_(&r, &row, p, CMD_BREAK);
    step_(&r, &row, 40);
    for (int p = 1; p <= 4; p++) assert(r.walk[p].sit && r.walk[p].puff <= 0);
    int benches = 0, snow_ = 0; for (int p = 1; p <= 4; p++) { benches |= r.walk[p].sit < 4 ? 1 << r.walk[p].sit : 0; snow_ += r.walk[p].sit == 4; }
    assert(benches == 14 && snow_ == 1); // one each on the 3 benches, the 4th on the snow
    printf("  ok: a break: no cloud over them; 3 benches, one each, then the snow\n");
}
static void net_feedback_stories(void) { // 0152 over the simulated Wi-Fi: the same on every Miyoo
    struct Wifi ok = { 6, 20, 2, 400 };
    begin(3, 0, ok); int s = seat_of(1);
    tap(0, BTN_A); assert(H.picker == 1);
    to_cabinet(s); tap(1, BTN_A); assert(H.picker == 1 && H.watch == 1 << s);
    tap(0, BTN_B); run(500); assert(H.picker == s + 1 && H.boss == s && net[1].live.picker == s + 1 && net[2].live.picker == s + 1 && H.news == NEWS_PICKS);
    tap(0, BTN_A); run(300); assert(H.picker == s + 1 && H.watch == 1);
    all_same("the cabinet's hand-off: the one watching picks now, the old picker watches");
    tap(1, BTN_A); run(400); assert(H.starting); until(HOWTO); assert(H.boss == s);
    // 0154 fixer: core.c only sends the held A from the boss's own how-to screen, so wait until the guest boss's Miyoo shows it. The room's Miyoo shows it
    // a few frames sooner, and a request sent from the boss's last frames on the park map was taken there (no powers on the map) and never came again:
    // with ROUNDS=150 the chaos rounds left the dice so that the story failed, though the game was right
    for (int k = 0; k < 100 && net[1].live.phase != HOWTO; k++) run(10);
    assert(net[1].live.phase == HOWTO);
    ask(1, BTN_CMD | ORDER_GO); run(600); assert(H.phase == COUNT && !H.seat[0].stand && !H.seat[seat_of(2)].stand); // a guest boss's held A
    until(PLAY); all_same("a guest boss holds A on the how-to: it starts, nobody becomes a CPU");
}
// ---- 0150 in one room: only the boss pauses for everyone and lets it go on. Anyone else's START opens their own menu and the game goes on (core.c)
static void pause_rules(void) {
    static Room r;
    Row row;
    room_of(&r, &row, 3, 0, 9); cabinet_start(&r, &row); play_to(&r, &row, 3, PLAY); step_(&r, &row, 30);
    assert(r.boss == 0 && r.phase == PLAY);
    int t = r.m.tick;
    press_(&r, &row, 1, BTN_PAUSE); press_(&r, &row, 2, BTN_PAUSE); step_(&r, &row, 10); assert(!r.pause && r.m.tick > t); // guests: nothing for everyone
    press_(&r, &row, 0, BTN_PAUSE); assert(r.pause == 1); t = r.m.tick; step_(&r, &row, 120); assert(r.m.tick == t); // the boss: paused for everyone
    press_(&r, &row, 1, BTN_GO); step_(&r, &row, 200); assert(r.pause == 1 && r.m.tick == t); // a guest can't go on
    press_(&r, &row, 0, BTN_GO); assert(!r.pause && r.thaw); step_(&r, &row, 200); assert(r.m.tick > t);
    for (int p = 0; p < 3; p++) { cmd_(&r, &row, p, CMD_ALIVE); cmd_(&r, &row, p, CMD_TAKE); assert(!r.pause && !r.thaw); } // BTN_PAUSE's bit is in these: never a pause
    row.in[1] = BTN_TAB | BTN_RIGHT; step_(&r, &row, 3); assert(!(r.m.held[1] & BTN_RIGHT)); row.in[1] = BTN_RIGHT; step_(&r, &row, 1); assert(r.m.held[1] & BTN_RIGHT); row.in[1] = 0; // a request's other bits are never a game's buttons
    press_(&r, &row, 0, BTN_PAUSE); assert(r.pause == 1);
    row.away = 1; step_(&r, &row, 180); assert(r.boss == 0 && r.pause == 1 && r.wait == 1); // the boss's connection drops for 3 s (0150): still the boss, the pause waits with them like the room waits for them
    row.away = 0; step_(&r, &row, 3); assert(!r.wait && r.pause == 1 && r.boss == 0); t = r.m.tick; step_(&r, &row, 120); assert(r.m.tick == t); // back: still paused, until the boss goes on
    press_(&r, &row, 0, BTN_GO); assert(!r.pause && r.thaw); step_(&r, &row, 200); assert(r.m.tick > t);
    press_(&r, &row, 0, BTN_PAUSE); assert(r.pause == 1);
    row.away = 1; step_(&r, &row, BOSS_KEEP - 4); assert(r.boss == 0 && r.pause == 1); // gone for almost 10 s in all (2 s of DROP before the room hears it)
    step_(&r, &row, 6); assert(r.boss != 0 && !r.pause && r.wait == 1 && r.news == NEWS_BOSS && r.news_who == pick_order[r.seat[r.boss].cursor]); // then the powers move on, with the news; the room waits for them
    row.away = 0; step_(&r, &row, 3); assert(!r.wait && !r.pause && r.thaw && r.boss != 0); // back: the new boss stays the boss
    int b = r.boss; press_(&r, &row, 0, BTN_PAUSE); step_(&r, &row, 3); assert(!r.pause); press_(&r, &row, b, BTN_PAUSE); assert(r.pause == b + 1); // the new boss pauses, the old one doesn't
    cmd_(&r, &row, b, CMD_BREAK); assert(!r.pause && r.seat[b].stand && r.boss != b && r.news == NEWS_BOSS_BREAK && r.news_who == pick_order[r.seat[b].cursor]); // a break lifts it, and the powers move on
    int c = r.boss; step_(&r, &row, 60); press_(&r, &row, b, BTN_UP); assert(!r.seat[b].stand && r.boss == b && r.news == NEWS_BOSS && r.news_who == pick_order[r.seat[b].cursor]); // back from the break: the boss again
    cmd_(&r, &row, b, CMD_BREAK); assert(r.boss == c); press_(&r, &row, b, BTN_UP); assert(r.boss == b); row.present &= ~(1 << b); step_(&r, &row, 2); // ... every time. Then they leave:
    assert(r.boss != b && r.news == NEWS_BOSS_LEFT && r.news_who == pick_order[r.seat[b].cursor] && r.news_by == pick_order[r.seat[r.boss].cursor]);
    printf("  ok: only the boss pauses and goes on; commands and requests never count as buttons; the boss and the pause stay through a short drop, move after 10 s, come back after a break\n");
    // 0150: a menu left open closes when a new game starts (room_new_game() for core.c): from the map into the how-to or the teams screen, the next round after Play again. Never inside one game
    room_of(&r, &row, 3, 0, 19); int32_t run = r.run, ph = r.phase; assert(!room_new_game(&r, &run, &ph));
    step_(&r, &row, 30); assert(!room_new_game(&r, &run, &ph)); cabinet_start(&r, &row); assert(r.phase == HOWTO && room_new_game(&r, &run, &ph));
    for (int f = 0; f < 60 * 60 && r.phase != RESULT; f++) { for (int p = 0; p < 3; p++) row.in[p] = r.phase == HOWTO && f & 1 ? BTN_A : 0; if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1; room_step(&r, &row); assert(!room_new_game(&r, &run, &ph)); }
    memset(row.in, 0, sizeof row.in); step_(&r, &row, 400); assert(!room_new_game(&r, &run, &ph));
    press_(&r, &row, r.boss, BTN_A); press_(&r, &row, r.boss, BTN_A); step_(&r, &row, 2); assert(r.phase == HOWTO && room_new_game(&r, &run, &ph)); // Play again
    row.order = ORDER_LOBBY; step_(&r, &row, 1); row.order = 0; step_(&r, &row, 5); assert(r.phase == LOBBY && !room_new_game(&r, &run, &ph)); // back to the park: not a new game
    room_of(&r, &row, 4, 2, 21); r.team_mode = 2; run = r.run; ph = r.phase; cabinet_start(&r, &row); assert(r.phase == TEAMS && room_new_game(&r, &run, &ph)); // Ice Hockey, choose teams
    for (int f = 0; f < 600 && r.phase == TEAMS; f++) { for (int p = 0; p < 4; p++) row.in[p] = f & 1 ? BTN_A : 0; room_step(&r, &row); }
    assert(r.phase == HOWTO && !room_new_game(&r, &run, &ph)); // the teams screen and its how-to are one game
    printf("  ok: a new game (map to how-to or teams, Play again) closes a menu left open; inside one game never\n");
}
// ---- 0150: Adam's two Miyoos on one weak phone hotspot, in a Park server room. Every Miyoo's way out is the hotspot (they all stop at once), the server is in a data centre.
// The hotspot stops about every second for up to half a second: a quarter of all buttons reach the server too late and are dropped (version 25 dropped START too)
static Leg hot_leg = { 120, 60, 30, 1000, 500 }, dc_leg = { 8, 2, 0, 0, 0 };
static void hotspot_on(void) { per_leg = one_hotspot = 1; memset(stall_until, 0, sizeof stall_until); for (int i = 0; i < DEVS; i++) leg[i] = i || !net[0].server ? hot_leg : dc_leg; }
static void hotspot_off(void) { per_leg = one_hotspot = 0; }
static void play_on(int b) { // a game is on, picked by Miyoo b (the boss). After a long story the game may be over: b picks it again on good Wi-Fi
    if (H.phase == PLAY) return;
    int was = per_leg, s = seat_of(b), l[DEVS];
    memcpy(l, lazy, sizeof l); memset(lazy, 0, sizeof lazy);
    hotspot_off(); until(LOBBY); run(1500); to_cabinet_by(b, s); tap(b, BTN_A); tap(b, BTN_A); until(PLAY); run(1000); assert(H.boss == s);
    memcpy(lazy, l, sizeof l);
    if (was) hotspot_on();
}
static int asks_done(int i, int ms) { // the request is in a certain row
    for (int t = 0; t < ms && net[i].asks; t += 16) run(16);
    if (net[i].asks) printf("    device %d: %d requests left, %d (0x%x) for %d frames from %d; final %d live %d, the server's final %d live %d; status %d lost %d stalled %d copy %d; room last 0x%x\n", i, net[i].asks, net[i].ask[0], net[i].ask[0], net[i].ask_for, net[i].ask_from,
                            net[i].final, net[i].livef, net[0].final, net[0].livef, net[i].status, net[i].lost, net[i].stalled, net[i].ask_copy, net[i].seat >= 0 ? H.last[net[i].seat] : 0);
    return !net[i].asks;
}
static int wait_ms = 4000; // how long a request may take: longer when every button is late
static void old_way(int b, int s, int tries, int all) { // START held for 12 frames, as version 25 sent it, and the guessed "Keep playing" of version 25's menu. all: it must always reach the room now
    int got = 0, flips = 0;
    count_cut = 1; cut_all = cut_n = 0;
    for (int k = 0; k < tries; k++) {
        play_on(b);
        press[b] = BTN_PAUSE; press_for[b] = 12;
        int was = -1;
        for (int t = 0; t < wait_ms / 16; t++) { run(16); int now = net[b].live.pause == s + 1; flips += was >= 0 && now != was; was = now; }
        got += H.pause == s + 1;
        for (int g = 0; g < 4 && H.pause; g++) { ask(b, BTN_GO); asks_done(b, wait_ms); run(500); }
        run(3000);
    }
    count_cut = 0;
    printf("  START held for 12 frames (version 25): %.0f%% of all buttons came too late; START reached the room %d times of %d, the guess came and went %d times\n", 100.0 * cut_n / (cut_all + 1), got, tries, flips - got);
    assert(got == tries || !all);
}
static void boss_pause(int b, int s, int tries, const char *what) { // the new way: the boss's START is asked until the room has it. The menu follows the certain room: it changes once
    for (int k = 0; k < tries; k++) {
        play_on(b);
        int t = H.m.tick, flips = 0, was = 0;
        ask(b, BTN_PAUSE);
        for (int ms = 0; ms < wait_ms && (net[b].asks || !net[b].base.pause); ms += 16) { run(16); int now = net[b].base.pause == s + 1; flips += now != was; was = now; }
        if (H.pause != s + 1 || net[b].base.pause != s + 1 || flips != 1) { printf("%s, try %d: pause %d, the boss's certain room %d, flips %d; boss %d seat %d, asks %d (%d for %d frames)\n", what, k, (int)H.pause, (int)net[b].base.pause, flips, (int)H.boss, s, net[b].asks, net[b].ask[0], net[b].ask_for); exit(1); }
        run(1500); t = H.m.tick; run(1000); assert(H.m.tick == t && H.pause == s + 1); // paused for everyone
        ask(b, BTN_GO); assert(asks_done(b, wait_ms)); run(200); assert(!H.pause); run(3000); assert(H.m.tick > t);
    }
    printf("  ok: %s: the boss's START paused it %d times of %d, the menu's word changed once each time\n", what, tries, tries);
}
static void hotspot_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 };
    begin_server(2, 1, ok); start(); until(PLAY); run(2000); hotspot_on(); run(3000); // Ping Pong: nobody serves (lazy), so it never ends
    int b = boss_dev(), o = b == 1 ? 2 : 1, s = seat_of(b), t;
    lazy[1] = lazy[2] = 1;
    old_way(b, s, 20, 1); // late, but carried on by the server (net.c, carry())
    boss_pause(b, s, 40, "Park server, both on one weak hotspot");
    // Anyone else's START (0150): their menu, and the game goes on. Their BTN_PAUSE or BTN_GO does nothing
    t = H.m.tick; ask(o, BTN_PAUSE); assert(asks_done(o, 4000)); run(1000); assert(!H.pause && H.m.tick > t + 30);
    ask(b, BTN_PAUSE); assert(asks_done(b, 4000)); run(500); assert(H.pause == s + 1); ask(o, BTN_GO); assert(asks_done(o, 4000)); run(1000); assert(H.pause == s + 1);
    ask(b, BTN_GO); assert(asks_done(b, 4000)); run(4000); assert(!H.pause);
    hotspot_off(); all_same("only the boss pauses for everyone; anyone else's START or Continue does nothing to the game"); hotspot_on();
    // Every request reaches the room on the hotspot: CMD_ALIVE and CMD_TAKE never pause (BTN_PAUSE's bit), a break, the boss's orders
    for (int k = 0; k < 10; k++) { ask(o, CMD_ALIVE); ask(b, CMD_ALIVE); ask(o, CMD_TAKE); assert(asks_done(o, 6000) && asks_done(b, 6000)); assert(!H.pause && !H.wait); }
    int so = seat_of(o);
    for (int k = 0; k < 10; k++) { ask(o, CMD_BREAK); assert(asks_done(o, 4000)); run(300); assert(H.seat[so].stand && H.seat[so].brk); ask(o, BTN_GO); assert(asks_done(o, 4000)); run(300); assert(!H.seat[so].stand); }
    hotspot_off(); all_same("hotspot: commands with BTN_PAUSE's bit never pause; \"Take a break\" and back, 10 times"); hotspot_on();
    for (int k = 0; k < 6; k++) { // the boss's order as a command: back to the park, then the same game again
        ask(b, BTN_CMD | ORDER_LOBBY); assert(asks_done(b, 4000)); run(300); assert(H.phase == LOBBY);
        play_on(b);
    }
    printf("  ok: hotspot: \"Back to the park\" from the boss, 6 times of 6\n");
    // Wishes and the cabinet's tabs (BTN_TAB) reach the room every time
    ask(b, BTN_CMD | ORDER_LOBBY); assert(asks_done(b, 4000)); run(1000); assert(H.phase == LOBBY);
    for (int k = 0; k < 10; k++) { int c = k % 3; ask(o, WISH(c)); assert(asks_done(o, 4000)); run(300); assert(H.seat[so].wish == c + 1); ask(o, NO_WISH); assert(asks_done(o, 4000)); run(300); assert(!H.seat[so].wish); }
    hotspot_off(); memset(lazy, 0, sizeof lazy); to_cabinet_by(b, s); tap(b, BTN_A); tap(b, BTN_RIGHT); tap(b, BTN_A); assert(H.picker == s + 1 && H.picking == 1); lazy[1] = lazy[2] = 1; hotspot_on(); // the cabinet's game grid
    int tab = H.tab;
    for (int k = 0; k < 10; k++) { ask(b, BTN_TAB | BTN_RIGHT); assert(asks_done(b, 4000)); } // ten presses of R, one after another: each counts once
    run(500); assert(H.tab == (tab + 10) % TABS);
    ask(b, BTN_TAB | BTN_LEFT); ask(b, BTN_TAB | BTN_LEFT); ask(b, BTN_TAB | BTN_LEFT); assert(asks_done(b, 8000)); run(500); assert(H.tab == (tab + 7) % TABS); // three quick presses of L: three tabs
    printf("  ok: hotspot: wishes 10 of 10, the cabinet's tabs 13 of 13\n");
    // R twice on the hotspot, and a copy of the whole game (STATE) is sent the moment the first R is done, before the room has seen it let go: the second R still counts (net.c let_go())
    for (int k = 0; k < 20; k++) {
        tab = H.tab; ask(b, BTN_TAB | BTN_RIGHT); ask(b, BTN_TAB | BTN_RIGHT);
        for (int ms = 0; ms < 4000 && net[b].asks == 2; ms += 16) run(16);
        net[0].peer[s].want_state = 1; assert(asks_done(b, 6000)); run(1000);
        if (H.tab != (tab + 2) % TABS) { printf("R twice with a copy between, try %d: the tab moved %d, not 2\n", k, (H.tab - tab + TABS) % TABS); exit(1); }
    }
    printf("  ok: hotspot: R twice with a copy of the game between them: both count, 20 of 20\n");
    net[b].resyncs = 0; // those copies were ours, not a game that differed
    hotspot_on();
    hotspot_off(); all_same("hotspot: wishes and the tabs, the same on every Miyoo");
    // The same with a Miyoo host on the hotspot (Direct) and on home Wi-Fi: the room starter is the boss, the other one only opens a menu
    begin(2, 0, ok); start(); until(PLAY); run(2000); hotspot_on(); run(3000);
    b = boss_dev(); s = seat_of(b);
    boss_pause(b, s, 10, "Direct, both on one weak hotspot");
    t = H.m.tick; ask(1, BTN_PAUSE); assert(asks_done(1, 4000)); run(1000); assert(!H.pause && H.m.tick > t + 30);
    hotspot_off(); all_same("Direct on the hotspot: the room starter pauses, the guest doesn't");
    begin(3, 0, (struct Wifi){ 15, 50, 10, 100 }); start(); until(PLAY); run(2000); // bad home Wi-Fi: a guest picks the next game and is the boss
    ask(0, BTN_CMD | ORDER_LOBBY); run(100); net_order(&net[0], ORDER_LOBBY); run(1500); until(LOBBY);
    b = 2; s = seat_of(2); to_cabinet_by(2, s); tap(2, BTN_A); assert(H.picker == s + 1); tap(2, BTN_A); until(PLAY); run(2000); assert(H.boss == s);
    boss_pause(2, s, 10, "bad home Wi-Fi, a guest is the boss");
    t = H.m.tick; ask(0, BTN_PAUSE); ask(1, BTN_PAUSE); assert(asks_done(0, 4000) && asks_done(1, 4000)); run(1000); assert(!H.pause && H.m.tick > t + 30); // the room starter isn't the boss now
    all_same("bad home Wi-Fi: the guest boss pauses, the room starter only opens a menu");
    // Slower still: 300 ms each way and steady. A guest can't get ahead of the server far enough (net.c's AHEAD), so every button comes too late (see HANDOFF.md). Requests still get there
    Leg keep = hot_leg; hot_leg = (Leg){ 300, 50, 20, 0, 0 }; wait_ms = 10000;
    begin_server(2, 1, ok); start(); until(PLAY); run(2000); hotspot_on(); run(3000); lazy[1] = lazy[2] = 1;
    b = boss_dev(); s = seat_of(b); o = b == 1 ? 2 : 1;
    old_way(b, s, 5, 0); boss_pause(b, s, 5, "Park server, 300 ms each way: every button late");
    t = H.m.tick; ask(o, BTN_PAUSE); assert(asks_done(o, wait_ms)); run(1000); assert(!H.pause && H.m.tick > t + 30);
    hot_leg = keep; wait_ms = 4000; hotspot_off(); all_same("every button late: START, Continue and requests still reach the room");
    // A request made just before the Miyoo loses the room for a long while (1, 5, 12 s) still gets there when it is back: the time it can't go out isn't counted (net.c asking())
    begin_server(2, 1, ok); start(); until(PLAY); run(2000); lazy[1] = lazy[2] = 1;
    b = boss_dev(); o = b == 1 ? 2 : 1; so = seat_of(o);
    static const int secs[3] = { 1, 5, 12 };
    for (int k = 0; k < 3; k++) {
        ask(o, CMD_BREAK); cut[o] = 1; run(secs[k] * 1000); cut[o] = 0; assert(asks_done(o, 8000)); run(500);
        if (!H.seat[so].stand) { printf("a break asked before a %d s cut never got there\n", secs[k]); exit(1); }
        ask(o, BTN_GO); assert(asks_done(o, 4000)); run(500); assert(!H.seat[so].stand);
    }
    printf("  ok: a request made just before a cut of 1, 5 or 12 s still reaches the room\n");
    all_same("requests across a long cut");
}
// ---- 0150, Adam's answers to the audit: taps outside a game are never lost, the boss keeps the powers through a short drop, the room's own Miyoo has bars too
static void watch_from(int seat) { watch = -1; watch_rows(); watch = seat; taps_a = taps_b = opens = closes = sures = unsures = 0; }
static void walk_to_cell(int i, int s, int cx, int cy, int ms) { // closed loop, like a person: a direction while on a cell in what this Miyoo sees, until the room has them there
    for (int t = 0; t < ms && (H.walk[s].cx != cx || H.walk[s].cy != cy || H.walk[s].left); t += 20) {
        const Walker *w = &net[i].live.walk[s];
        press[i] = w->left ? 0 : w->cx < cx ? BTN_RIGHT : w->cx > cx ? BTN_LEFT : w->cy < cy ? BTN_DOWN : w->cy > cy ? BTN_UP : 0; press_for[i] = 1; run(20);
    }
}
static int tap_dice = -1; // tap_sweep()
static void tap_story(const char *what, Leg l, int server, int results) { // a guest taps A and B 30 times each at the game cabinet (opens, closes) or on the results as the boss ("Play again?", B)
    struct Wifi ok = { 6, 20, 2, 400 };
    Leg keep = hot_leg;
    if (tap_dice >= 0 || getenv("TAPSEED")) dice = (tap_dice >= 0 ? tap_dice : atoi(getenv("TAPSEED"))) + server * 7 + results * 13 + l.delay; // TAPSEED=n: other dice for each story
    if (server) begin_server(2, 0, ok); else begin(2, 0, ok);
    int o = server ? lead == 1 ? 2 : 1 : 1, s = seat_of(o);
    for (int i = 0; i < n_dev; i++) lazy[i] = 1;
    if (results) { play_on(o); until(RESULT); run(2000); assert(H.boss == s && !H.sure); }
    else { to_cabinet_by(o, s); run(500); }
    hot_leg = l; hotspot_on(); run(2000); watch_from(s);
    int was = net[0].carried;
    for (int k = 0; k < 30; k++) { tap(o, BTN_A); tap(o, BTN_B); }
    run(8000); hotspot_off(); run(4000); // a copy of the game that came late on the last stall: a few seconds to catch up with the room again
    int a = taps_a, b = taps_b, did = results ? sures : opens, undid = results ? unsures : closes;
    watch = -1; hot_leg = keep;
    printf("  %s %s: A %d of 30, B %d of 30 (%s %d, %s %d); %d late taps carried\n", results ? "results" : "cabinet", what, a, b, results ? "asked" : "opened", did, results ? "taken back" : "closed", undid, net[0].carried - was);
    assert(a == 30 && b == 30 && did == 30 && undid == 30);
    if (results) { all_same("taps on the results"); return; }
    hotspot_on(); // walking on the map arrives
    walk_to_cell(o, s, 4, 18, 30000); walk_to_cell(o, s, 24, 18, 30000); walk_to_cell(o, s, 14, 18, 30000); run(4000); walk_to_cell(o, s, 14, 18, 20000); hotspot_off(); run(2000); walk_to_cell(o, s, 14, 18, 10000); run(1000); // along the open rows round the cabinet. A late step may still come after they stopped (0150: never lost): like a person, one more look
    if (H.walk[s].cx != 14 || H.walk[s].cy != 18) { printf("  walking %s: at %d,%d, not 14,18\n", what, H.walk[s].cx, H.walk[s].cy); exit(1); }
    all_same("taps and walking on the map");
}
static void tap_stories(void) {
    static const Leg links[3] = { { 120, 60, 30, 1000, 500 }, { 150, 100, 30, 3000, 1500 }, { 250, 30, 10, 0, 0 } };
    static const char *const names_[3] = { "hotspot 120 ms, stalls 0.5 s", "hotspot 150 ms, stalls 1.5 s", "250 ms each way, steady" };
    char t[80];
    for (int k = 0; k < 3; k++) for (int server = 0; server < 2; server++) {
        snprintf(t, sizeof t, "%s, %s", server ? "Park server" : "Direct", names_[k]);
        tap_story(t, links[k], server, 0); tap_story(t, links[k], server, 1);
    }
    printf("  ok: outside a game every tap reaches the room, also late (30 of 30 on every link)\n");
}
// 0152 (fixer): the worst link with other dice. Two bugs showed on some dice only: after a copy of the game the joiner's guess showed the next how-to for a moment
// (the room still had late taps of theirs) and the taps waiting on the Miyoo were dropped (net.c, the keys queue), and a boss whose taps came through was "gone" long
// enough between copies to lose the powers (room.c keep_boss(): a press that arrives counts). 8 dice, Direct and the server, the results and the cabinet
static void tap_sweep(void) {
    static const Leg worst = { 150, 100, 30, 3000, 1500 };
    for (int d = 0; d < 8; d++) for (int server = 0; server < 2; server++) { tap_dice = 100 + d; tap_story(server ? "Server, stalls 1.5 s, other dice" : "Direct, stalls 1.5 s, other dice", worst, server, d & 1); }
    tap_dice = -1;
    printf("  ok: 16 more tap stories on the worst link with other dice: every tap counts\n");
}
static void late_tap_story(int server) { // fixer: taps that reach the room late on the results stay on the results. They never land on the next game's how-to and skip it for them
    struct Wifi ok = { 6, 20, 2, 400 };
    if (server) begin_server(2, 0, ok); else begin(2, 0, ok);
    int b = server ? 1 : 0, o = server ? 2 : 1, s = seat_of(o);
    for (int i = 0; i < n_dev; i++) lazy[i] = 1;
    play_on(b); until(RESULT); run(2000); assert(H.boss == seat_of(b) && H.boss != s && !H.sure);
    per_leg = 1; one_hotspot = 0; memset(stall_until, 0, sizeof stall_until);
    for (int i = 0; i < DEVS; i++) leg[i] = (Leg){ 20, 5, 0, 0, 0 };
    stall_until[o] = now_ms + 1500; // their hotspot stops for 1.5 s, while they tap A on the results; the boss chooses Play again meanwhile
    for (int k = 0; k < 12; k++) { press[o] = BTN_A; press_for[o] = 3; if (k == 1 || k == 4) { press[b] = BTN_A; press_for[b] = 3; } run(100); }
    run(3000); per_leg = 0;
    printf("  late taps on the results, %s: the next how-to %s for them\n", server ? "Park server" : "Direct", H.seat[s].ready ? "was SKIPPED" : "waits");
    assert(H.phase == HOWTO && !H.seat[s].ready && !H.seat[s].page);
    tap(o, BTN_A); tap(o, BTN_A); assert(H.seat[s].ready); // their own taps on the how-to still count
    all_same("late taps stay on their screen");
}
static void boss_cut_stories(void) {
    struct Wifi ok = { 6, 20, 2, 400 };
    begin_server(3, 0, ok); start(); until(PLAY); run(1000);
    int b = boss_dev(), s = seat_of(b), t;
    ask(b, BTN_PAUSE); assert(asks_done(b, 4000)); run(300); assert(H.pause == s + 1);
    cut[b] = 1; run(3000); assert(H.boss == s && H.pause == s + 1 && H.wait >> s & 1); // a 3 s cut: still the boss, still paused
    cut[b] = 0; run(3000); assert(H.boss == s && H.pause == s + 1 && !H.wait); t = H.m.tick; run(1000); assert(H.m.tick == t);
    ask(b, BTN_GO); assert(asks_done(b, 4000)); run(4000); assert(!H.pause && H.m.tick > t);
    all_same("a 3 s cut: the boss keeps the powers and the pause, and goes on");
    ask(b, BTN_PAUSE); assert(asks_done(b, 4000)); run(300); assert(H.pause == s + 1);
    cut[b] = 1; run(9000); assert(H.boss == s && H.pause == s + 1); run(3000); // a 12 s cut: after about 10 s the powers move on, with the news, and the pause goes
    assert(H.boss != s && !H.pause && H.wait >> s & 1 && H.news == NEWS_BOSS && H.news_who == pick_order[H.seat[H.boss].cursor]);
    for (int i = 1; i < n_dev; i++) if (i != b) assert(net[i].base.boss == H.boss && net[i].base.news == NEWS_BOSS);
    cut[b] = 0; run(5000); assert(H.boss != s && !H.wait && H.seat[s].on);
    all_same("a 12 s cut: the powers move on after 10 s, with the news");
    int c = boss_dev(), cs = seat_of(c), d;
    lazy[c] = 1; ask(c, CMD_BREAK); assert(asks_done(c, 4000)); run(500); d = H.boss; assert(H.seat[cs].stand && d != cs && H.news == NEWS_BOSS_BREAK);
    lazy[c] = 0; tap(c, BTN_UP); run(500); assert(!H.seat[cs].stand && H.boss == cs && H.news == NEWS_BOSS && H.news_who == pick_order[H.seat[cs].cursor]);
    all_same("a boss back from a break takes the powers back");
}
static void relay_story(int people) { // 0152 (fixer): the server passes rows on at once (net.c send_rows(), relay). People on one phone's hotspot that stops for up to 1.5 s.
    struct Wifi ok = { 6, 20, 2, 400 };          // 0152 (the connection for every game): with any number of people, so also 8 (the relay was only 4 or fewer before)
    Leg keep = hot_leg;
    begin_server(people, 2, ok); start(); until(PLAY); run(1000); // Ice Hockey, in teams
    int copies = net[0].copies, was = net[0].differ;
    hot_leg = (Leg){ 150, 100, 30, 3000, 1500 }; hotspot_on(); run(20000); hotspot_off(); run(4000); hot_leg = keep;
    printf("  relay, %d on the server, hotspot 150 ms, stalls 1.5 s: %d copies of the game, %d different\n", people, net[0].copies - copies, net[0].differ - was);
    assert(net[0].differ == was && humans(&H) == people);
    all_same(people > 4 ? "relay with 8 on a stalling hotspot" : "relay with 4 on a stalling hotspot");
}
static void host_bars_story(void) { // Direct with 3: the Miyoo running the room has its own bars, measured from how late its rows reach the guests
    struct Wifi ok = { 6, 20, 2, 400 };
    Leg good = { 20, 6, 5, 0, 0 }, bad = { 150, 60, 10, 0, 0 };
    begin(3, 0, ok); run(1000);
    per_leg = 1; one_hotspot = 0; memset(stall_until, 0, sizeof stall_until);
    for (int i = 0; i < DEVS; i++) leg[i] = good;
    run(6000); assert((net[0].bars & 3) == 3 && (net[1].bars & 3) == 3);
    leg[0] = bad; run(6000); int host = net[0].bars & 3, seen = net[1].bars & 3; // the room's own Wi-Fi is the bad one
    leg[0] = good; leg[2] = bad; run(6000); int host2 = net[0].bars & 3, guest2 = net[0].bars >> seat_of(2) * 2 & 3; // only one guest's
    per_leg = 0;
    printf("  the room's own Miyoo: good Wi-Fi 3 bars; its own Wi-Fi bad: %d bars (a guest sees %d); a guest's bad: the room %d, that guest %d\n", host, seen, host2, guest2);
    assert(host < 3 && seen == host && host2 == 3 && guest2 < 3);
    run(1000); all_same("the room's own Miyoo has bars");
    // Two Miyoos only (Adam, 0150's second audit): one slow guest can't say whose Wi-Fi it is, so the room's own Miyoo keeps full bars; only the guest's drop
    begin(2, 0, ok); run(1000);
    per_leg = 1; one_hotspot = 0; memset(stall_until, 0, sizeof stall_until);
    for (int i = 0; i < DEVS; i++) leg[i] = good;
    run(4000); assert((net[0].bars & 3) == 3);
    leg[0] = bad; run(6000); int two = net[0].bars & 3, two_seen = net[1].bars & 3, two_guest = net[0].bars >> seat_of(1) * 2 & 3;
    leg[0] = good; leg[1] = bad; run(6000); int two2 = net[0].bars & 3, two2_guest = net[0].bars >> seat_of(1) * 2 & 3;
    per_leg = 0;
    printf("  two Miyoos: the room's own Wi-Fi bad: the room %d bars (the guest sees %d), the guest %d; the guest's bad: the room %d, the guest %d\n", two, two_seen, two_guest, two2, two2_guest);
    assert(two == 3 && two_seen == 3 && two_guest < 3 && two2 == 3 && two2_guest < 3);
    run(1000); all_same("two Miyoos: the room keeps full bars");
}
// Adam's answers to the second audit (0150), in one room: a START menu that is open is known to the game, someone who leaves stays on the results,
// and a Party win counts for someone a CPU played for, with "CPU helped" on the podium
static void audit2_stories(void) {
    static Room r;
    static Room v;
    Row row;
    // BTN_MENU: their own START menu is open in a game that goes on. The room notes it, nothing is pressed, no pause; never on the map
    room_of(&r, &row, 2, 1, 71); // Ping Pong (check.sh net builds Stop the Clock, Ping Pong, Ice Hockey)
    row.in[1] = BTN_MENU; step_(&r, &row, 3); assert(!r.menus && !r.m.menus); row.in[1] = 0; step_(&r, &row, 2);
    cabinet_start(&r, &row); howto_by(&r, &row, 3);
    for (int f = 0; f < 300 && r.phase != PLAY; f++) room_step(&r, &row);
    step_(&r, &row, 30); assert(r.phase == PLAY);
    row.in[1] = BTN_A; step_(&r, &row, 1); row.in[1] = BTN_MENU; step_(&r, &row, 5);
    assert(r.menus == 2 && r.m.menus == 2 && !r.m.held[1] && !r.pause && !r.wait);
    row.in[1] = BTN_A; step_(&r, &row, 1); assert(!r.menus && r.m.pressed[1] & BTN_A); row.in[1] = 0; step_(&r, &row, 1); // closed: a new press counts again
    v = r; for (int i = 0; i < 2; i++) { fill(0); room_draw(&v, i); } assert(!memcmp(&v, &r, sizeof r));
    printf("  ok: an open START menu in a game is known to the room (Match.menus), presses nothing and never pauses; on the map it means nothing\n");

    // Someone who leaves during the game stays on the results with what they did; the places come from everyone who played (0150)
    room_of(&r, &row, 3, 0, 72); // Stop the Clock, 3 people
    cabinet_start(&r, &row); howto_by(&r, &row, 7);
    for (int f = 0; f < 300 && r.phase != PLAY; f++) room_step(&r, &row);
    assert(r.cast == 7 && !r.quit);
    step_(&r, &row, 60); row.present = 3; step_(&r, &row, 2); assert(!r.m.here[2] && r.cast == 7 && r.quit == 4 && r.was[2].on); // seat 2 left
    r.m.over = 1;
    for (int f = 0; f < 300 && r.phase != RESULT; f++) { if (r.phase == FINISH) { r.m.score[0] = 1; r.m.score[1] = 0; r.m.score[2] = 5; } room_step(&r, &row); }
    assert(r.phase == RESULT && r.was[2].place == 0 && r.seat[0].place == 1 && r.seat[1].place == 2 && !r.seat[2].on); // the one who left was first: the others 2nd and 3rd
    row.present = 1; step_(&r, &row, 2); assert(r.quit == 6 && r.was[1].place == 2); // seat 1 leaves on the results: still on them, 3rd
    row.present = 5; row.in[2] = 3; step_(&r, &row, 1); row.in[2] = 0; step_(&r, &row, 2); // someone new sits in seat 2: on the park map, the results stay
    assert(r.seat[2].on && !r.m.here[2] && on_map(&r, 2) && r.was[2].place == 0 && r.quit == 6);
    v = r; for (int i = 0; i < 3; i++) { fill(0); room_draw(&v, i); } assert(!memcmp(&v, &r, sizeof r));
    printf("  ok: who leaves stays on the results, marked \"left\", and the places come from everyone who played: also when someone new takes their seat\n");

    // Party Mode: seat 1 takes a break and a CPU plays all the party for them. They win it: the win counts, and the podium says a CPU helped
    room_start(&r, 33, PARTY); row = (Row){ .present = 7 };
    for (int p = 0; p < 3; p++) row.in[p] = p;
    room_step(&r, &row); memset(row.in, 0, sizeof row.in); step_(&r, &row, 40);
    cmd_(&r, &row, 1, CMD_BREAK); assert(r.seat[1].stand);
    row.in[0] = BTN_UP; room_step(&r, &row); row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0; room_step(&r, &row);
    row.in[0] = BTN_A; room_step(&r, &row); row.in[0] = 0;
    for (int f = 0; f < 300 && r.phase == LOBBY; f++) room_step(&r, &row);
    for (int f = 0; f < 60 * 60 * 10 && r.phase != PODIUM; f++) {
        for (int p = 0; p < MAXP; p++) row.in[p] = (r.phase == HOWTO || ((r.phase == RESULT) && r.timer > 200)) && r.frame & 1 && p != 1 && p < 3 ? BTN_A : 0;
        if (r.phase == PLAY && r.m.tick > 120) r.m.over = 1;
        if (r.phase == FINISH) for (int p = 0; p < MAXP; p++) r.m.score[p] = p == 1; // the CPU playing for seat 1 wins every game
        room_step(&r, &row);
    }
    assert(r.phase == PODIUM && r.seat[1].stand && r.seat[1].aided && r.seat[1].played && !r.seat[0].aided && r.seat[1].points > r.seat[0].points);
    int wins = scores_party(&r, 0); assert(wins > 0); // the Party win counts for them
    step_(&r, &row, 300);
    row.present = 3; step_(&r, &row, 2); assert(r.quit == 4 && r.was[2].on); // seat 2 leaves during the podium: still on it
    v = r; for (int i = 0; i < 2; i++) { fill(0); room_draw(&v, i); } assert(!memcmp(&v, &r, sizeof r));
    printf("  ok: Party Mode: a CPU played every game for someone on a break: their Party win counts, the podium says \"CPU helped\"; who leaves the podium stays on it\n");
}
#ifdef PONG_STUDY
#include "pongstudy.c" // pongstudy.sh: the Ping Pong connection study (0152)
#endif
#ifdef LAG_STUDY
#include "lagstudy.c" // lagstudy.sh: the connection study for every game (0152)
#endif
// ---- Saves (decisions 0153, 0156): version 1 files from fixtures/saves/v1 (as v2.6.0 and older wrote them) come out right.
// check.sh saves. Every change to a save's layout adds a fixture folder and a check here
static int file_text(const char *path, char *out, int size) { FILE *f = fopen(path, "rb"); if (!f) { out[0] = 0; return 0; } int n = (int)fread(out, 1, size - 1, f); out[n] = 0; fclose(f); return 1; }
static int same_file(const char *a, const char *b) { static char x[20000], y[20000]; return file_text(a, x, sizeof x) && file_text(b, y, sizeof y) && !strcmp(x, y); }
static void put_file(const char *path, const char *text) { FILE *f = fopen(path, "w"); fputs(text, f); fclose(f); }
static int exists(const char *path) { FILE *f = fopen(path, "r"); if (f) fclose(f); return f != NULL; }
static int game_named(const char *name) { for (int g = 0; g < game_count; g++) if (!strcmp(games[g]->name, name)) return g; printf("no game %s in this build\n", name); exit(1); }
static void copy_file(const char *from, const char *to) { static char t[20000]; assert(file_text(from, t, sizeof t)); put_file(to, t); }
static int lines_of(const char *text, const char *line) { int n = 0; size_t k = strlen(line); for (const char *p = text; (p = strstr(p, line)); p += k) n += p == text || p[-1] == '\n'; return n; } // whole lines that start with it
static void step_test(int from, const char *line, FILE *out) { (void)from; if (line) fputs(line, out); } // a made-up next version: the same lines
static void saves_test(const char *fixtures) {
    char from[300], path[300], bak[300], text[20000], old[20000];
    int relay = game_named("Reindeer Relay"), pong = game_named("Ping Pong"), clock_ = game_named("Stop the Clock");
    mkdir("build/saves/t", 0777);
    // 1. the scores: version 1 -> 2 (0156)
    snprintf(from, sizeof from, "%s/who.txt.scores", fixtures); snprintf(path, sizeof path, "build/saves/t/who.txt.scores"); snprintf(bak, sizeof bak, "%s.v1.bak", path);
    copy_file(from, path); file_text(from, old, sizeof old);
    assert(save_version(path) == 1 && save_version("build/saves/t/none") == 0);
    scores_load(path);
    file_text(path, text, sizeof text);
    assert(save_version(path) == SCORES_VERSION && !strncmp(text, "version 2\n", 10) && lines_of(text, "version") == 1 && lines_of(text, "win 0 2 " SAVE_KEEP "\n") == 1);
    assert(same_file(bak, from)); // the old file, exactly as it was
    assert(!exists("build/saves/t/who.txt.scores.up") && !exists("build/saves/t/who.txt.scores.v1.bak.new"));
    int checked = 0;
    for (char *l = strtok(old, "\n"); l; l = strtok(NULL, "\n"), checked++) { // every line is still there: the same, or a Relay best retired with the same numbers
        char want[200];
        int n = (int)strlen(l) - (int)strlen("Reindeer Relay");
        if (!strncmp(l, "best ", 5) && n > 0 && !strcmp(l + n, "Reindeer Relay")) snprintf(want, sizeof want, "%.*s%s\n", n, l, RELAY_RETIRED);
        else snprintf(want, sizeof want, "%s\n", l);
        if (!strstr(text, want)) { printf("lost in the upgrade: %s", want); exit(1); }
    }
    assert(lines_of(text, "best ") == 6 && strstr(text, "best 1 1490 3 0 0 " RELAY_RETIRED "\n") && strstr(text, "best 7 733 15 12 3 " RELAY_RETIRED "\n"));
    assert(strstr(text, "win 0 2 Reindeer Relay\n") && strstr(text, "win 3 1 Reindeer Relay\n")); // Relay's wins stay as they were
    assert(!scores_best(relay | BESTS, -1, NULL)); // no added-up legs in the lists
    assert(scores_best(pong | BESTS, -1, NULL) == 9 && scores_best(pong | BESTS, 1, NULL) == 5 && scores_best(clock_, -1, NULL) == 40 && scores_writable());
    int retired = 0; for (const char *q = text; (q = strstr(q, RELAY_RETIRED)); q++) retired++;
    assert(retired == 3);
    printf("  ok: scores version 1 -> 2: nothing lost (%d lines), Relay's %d added-up bests retired, the old file in .v1.bak\n", checked, retired);
    // a new Relay best after the upgrade goes in the list, and the retired ones stay in the file
    static Room r;
    room_start(&r, 5, relay); r.run = 501; r.size = 2;
    for (int p = 0; p < 2; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.m.own[p] = 600 + p; r.seat[p].place = p; r.m.score[p] = 2 - p; }
    r.cast = 3; r.crew = 3;
    scores_add(&r, 0);
    file_text(path, text, sizeof text);
    assert(scores_best(relay | BESTS, -1, NULL) == 600 && lines_of(text, "version") == 1 && strstr(text, "best 1 600 3 0 0 Reindeer Relay\n") && strstr(text, "best 1 1622 3 0 1 " RELAY_RETIRED "\n") && strstr(text, "party 7 1\n") && strstr(text, "3 412 1023 0 1 Avalanche Run\n"));
    copy_file(path, "build/saves/t/snap");
    scores_load(path); assert(same_file(path, "build/saves/t/snap") && !exists("build/saves/t/who.txt.scores.v2.bak")); // opened again: version 2 already, nothing changes
    printf("  ok: after the upgrade a new Relay best (%d frames) is in the list, the retired ones stay in the file, opening again changes nothing\n", scores_best(relay | BESTS, -1, NULL));
    // 2. a backup is never overwritten: a card that went back to an older game (it writes version 1 again) and then came to this one
    put_file(path, "version 1\nbest 2 999 3 0 1 Reindeer Relay\n");
    char first_bak[20000]; file_text(bak, first_bak, sizeof first_bak);
    scores_load(path);
    file_text(bak, text, sizeof text); assert(!strcmp(text, first_bak)); // the first backup as it was
    file_text("build/saves/t/who.txt.scores.v1.2.bak", text, sizeof text); assert(!strcmp(text, "version 1\nbest 2 999 3 0 1 Reindeer Relay\n"));
    printf("  ok: a second upgrade keeps the first backup and writes .v1.2.bak\n");
    // 2b (fixer). Back to v2.6.0 and forward again: v2.6.0 drops "version 2" but keeps "win 0 2 (save version)" like a game
    // that left, and writes its kept lines (retired ones too) after its own. Its Relay bests are real fastest legs: they stay
    put_file(path, "best 1 1490 3 0 0 " RELAY_RETIRED "\nbest 2 590 7 0 1 Reindeer Relay\nbest 1 9 3 0 1 Ping Pong\nwin 0 2 " SAVE_KEEP "\nbest 1 1490 3 0 0 " RELAY_RETIRED "\n");
    copy_file(path, "build/saves/t/snap");
    assert(save_version(path) == 2);
    scores_load(path);
    assert(same_file(path, "build/saves/t/snap") && !exists("build/saves/t/who.txt.scores.v1.3.bak") && scores_best(relay | BESTS, -1, NULL) == 590 && scores_writable());
    room_start(&r, 5, pong); r.run = 503; r.size = 2;
    for (int p = 0; p < 2; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.m.score[p] = 11 - 11 * p; r.seat[p].place = p; }
    r.cast = 3; r.crew = 3; scores_add(&r, 0);
    file_text(path, text, sizeof text);
    assert(lines_of(text, "best 1 1490 3 0 0 " RELAY_RETIRED "\n") == 1 && lines_of(text, "win 0 2 " SAVE_KEEP "\n") == 1 && strstr(text, "best 2 590 7 0 1 Reindeer Relay\n") && !strncmp(text, "version 2\n", 10) && !scores_unsaved());
    printf("  ok: a card that went back to v2.6.0 stays version 2: its Relay bests stay, no new backup, a doubled kept line is written once\n");
    // 2c (fixer). A backup with the same bytes is used again, not copied a second time
    put_file(path, "version 1\nbest 2 999 3 0 1 Reindeer Relay\n"); // the same as .v1.2.bak
    scores_load(path); assert(save_version(path) == 2 && !exists("build/saves/t/who.txt.scores.v1.3.bak"));
    printf("  ok: the same old file again uses its backup (no .v1.3.bak), so a card can't run out of backup names\n");
    // 3. a newer game's file: left alone, the game still runs
    put_file(path, "version 9\nbest 1 5 3 0 1 Ping Pong\nsomething new 1 2 3\n"); copy_file(path, "build/saves/t/snap");
    scores_load(path);
    assert(!scores_writable() && scores_best(pong | BESTS, -1, NULL) == 5); // read as well as this game can
    room_start(&r, 5, relay); r.run = 502; r.size = 2;
    for (int p = 0; p < 2; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.m.own[p] = 500; r.seat[p].place = p; }
    r.cast = 3; r.crew = 3; scores_add(&r, 0);
    assert(same_file(path, "build/saves/t/snap") && !exists("build/saves/t/who.txt.scores.v9.bak") && scores_unsaved());
    put_file(path, "best 1 5 3 0 1 Ping Pong\nwin 0 9 " SAVE_KEEP "\n"); // a newer game's file after v2.6.0 dropped its "version 9"
    scores_load(path); assert(!scores_writable() && save_version(path) == 9 && !scores_unsaved());
    printf("  ok: a newer game's scores (version 9, also only in its kept line) are read, never written, and the results say so\n");
    // 3b (fixer). More kept lines than fit: the file is never written without some of them
    { static char big[20000]; int n = 0;
      for (int k = 0; n < 17000; k++) n += snprintf(big + n, sizeof big - n, "1 %d 3 0 1 Gone %d\n", k + 1, k);
      snprintf(big + n, sizeof big - n, "version 2\n");
      put_file(path, big); copy_file(path, "build/saves/t/snap");
      scores_load(path); assert(!scores_writable());
      room_start(&r, 5, relay); r.run = 504; r.size = 2;
      for (int p = 0; p < 2; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.m.own[p] = 500; r.seat[p].place = p; }
      r.cast = 3; r.crew = 3; scores_add(&r, 0);
      assert(same_file(path, "build/saves/t/snap") && scores_unsaved()); }
    printf("  ok: more kept lines than fit: the file stays whole, not written, and the results say so\n");
    // 4. an upgrade that can't write (a full or locked card): the file stays as it was, and isn't written later either
    mkdir("build/saves/ro", 0777); snprintf(path, sizeof path, "build/saves/ro/who.txt.scores"); copy_file(from, path); chmod("build/saves/ro", 0555);
    scores_load(path);
    assert(same_file(path, from) && !scores_writable() && scores_best(relay | BESTS, -1, NULL) == 733); // read: the old lists, Relay's sums too, for this time
    room_start(&r, 5, relay); r.run = 505; r.size = 2;
    for (int p = 0; p < 2; p++) { r.m.here[p] = 1; r.m.who[p] = p; r.m.own[p] = 400; r.seat[p].place = p; }
    r.cast = 3; r.crew = 3; scores_add(&r, 0); assert(scores_unsaved() && same_file(path, from)); // the results say "Records couldn't be saved!"
    chmod("build/saves/ro", 0777);
    scores_load(path); assert(scores_writable() && save_version(path) == 2 && same_file("build/saves/ro/who.txt.scores.v1.bak", from)); // the next time it works
    printf("  ok: an upgrade that can't write leaves the file as it was, and works the next time\n");
    // 5. who.txt and the settings: version 1 needs no upgrade (no backup, not a byte changed). A made-up version 2 shows the
    // steps keep the lines: who.txt's version goes last, so a game before 0156 still reads its character and id
    snprintf(from, sizeof from, "%s/who.txt", fixtures); snprintf(path, sizeof path, "build/saves/t/who.txt"); copy_file(from, path);
    assert(save_upgrade(path, WHO_VERSION, 1, NULL) == 1 && same_file(path, from) && !exists("build/saves/t/who.txt.v1.bak"));
    assert(save_upgrade(path, 2, 1, step_test) == 2 && same_file("build/saves/t/who.txt.v1.bak", from));
    file_text(path, text, sizeof text); assert(!strcmp(text, "3\n2864434397\nversion 2\n"));
    { int c; unsigned id; FILE *f = fopen(path, "r"); assert(fscanf(f, "%d", &c) == 1 && fscanf(f, "%u", &id) == 1 && c == 3 && id == 2864434397u); fclose(f); }
    snprintf(from, sizeof from, "%s/who.txt.settings", fixtures); snprintf(path, sizeof path, "build/saves/t/who.txt.settings"); copy_file(from, path);
    assert(save_upgrade(path, SETTINGS_VERSION, 0, NULL) == 1 && same_file(path, from));
    assert(save_upgrade(path, 2, 0, NULL) == 2); file_text(path, text, sizeof text); assert(!strncmp(text, "version 2\nmusic 0\nsound 1\nmusic_volume 3\nsound_volume 5\n", 50));
    assert(save_upgrade(path, 1, 0, NULL) == 2 && save_version(path) == 2); // never downgraded
    // (fixer) a last line without "\n": the version line goes on its own line, for who.txt (at the end) and the settings
    put_file("build/saves/t/who2.txt", "3\n2864434397");
    assert(save_upgrade("build/saves/t/who2.txt", 2, 1, NULL) == 2 && save_version("build/saves/t/who2.txt") == 2);
    file_text("build/saves/t/who2.txt", text, sizeof text); assert(!strcmp(text, "3\n2864434397\nversion 2\n"));
    put_file("build/saves/t/set2", "music 0\nsound_volume 5");
    assert(save_upgrade("build/saves/t/set2", 3, 0, NULL) == 3);
    file_text("build/saves/t/set2", text, sizeof text); assert(!strcmp(text, "version 3\nmusic 0\nsound_volume 5\n"));
    printf("  ok: who.txt and settings: version 1 untouched; a version line at the end keeps who.txt readable by older games; never downgraded\n");
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
#ifdef PONG_STUDY
    if (!strcmp(argv[1], "pongstudy")) { pongstudy(); return 0; }
#endif
#ifdef LAG_STUDY
    if (!strcmp(argv[1], "lagstudy")) { setvbuf(stdout, NULL, _IONBF, 0); lagstudy(); return 0; }
#endif
    setvbuf(stdout, NULL, _IONBF, 0); // a failed check still shows the lines before it
    if (!strcmp(argv[1], "saves")) { saves_test(argc > 2 ? argv[2] : "fixtures/saves/v1"); return 0; }
    if (!strcmp(argv[1], "lagtest")) { lagtests(); return 0; }
    if (!strcmp(argv[1], "hotspot")) { if (getenv("HOT")) sscanf(getenv("HOT"), "%d %d %d %d %d", &hot_leg.delay, &hot_leg.jitter, &hot_leg.loss, &hot_leg.stall_every, &hot_leg.stall_ms); hotspot_stories(); tap_stories(); tap_sweep(); late_tap_story(0); late_tap_story(1); boss_cut_stories(); host_bars_story(); relay_story(4); relay_story(8); return 0; }
    if (!strcmp(argv[1], "net")) {
        pause_rules(); if (!getenv("NO_HOT")) { hotspot_stories(); tap_stories(); tap_sweep(); } late_tap_story(0); late_tap_story(1); boss_cut_stories(); host_bars_story(); relay_story(4); relay_story(8); guesses(); pause_buttons(); chosen_teams(); team_parties(); even_team_stories(); party_nobody_story(); audit2_stories(); hints(); records(); park_stories(); extras_stories(); wish_stories(); hold_stories(); boss_stories(); starter_stories(); opener_cut(); net_review_stories(); full_join_story(); review_stories(); looks_stories(); break_stories(); fixer_stories(); take_stories(); net_away_stories(); pingpong_teams(); server_stories(); stories(); feedback_stories(); net_feedback_stories();
        for (int g = 0; g < game_count; g++) { again_stories(g); alone_story(g, HOWTO); alone_story(g, COUNT); }
        printf("  ok: Play again in %d games, also when someone leaves or joins on the results; alone in the how-to or 3-2-1: the lobby\n", game_count);
        struct Wifi good = { 3, 6, 0, 0 }, ok = { 6, 20, 2, 400 }, bad = { 15, 50, 10, 100 }, hotspot = { 60, 70, 5, 60 }, steady = { 70, 10, 1, 0 };
        network(2, good, "good Wi-Fi", 0, 0); network(2, bad, "bad Wi-Fi", 0, 0); network(4, ok, "normal Wi-Fi", 0, 0);
        network(10, ok, "normal Wi-Fi", 0, 0); network(4, ok, "freeze and rejoin", 1, 0); network(10, bad, "bad, freeze and rejoin", 1, 0);
        network(3, bad, "bad, with CPUs", 0, 6);
        server_room = 1; network(3, ok, "Park server", 0, 0); network(11, ok, "Park server, 10 people", 0, 0); network(5, bad, "Park server, freeze", 1, 0); network(3, hotspot, "Park server, hotspot", 0, 0); server_room = 0;
        patient = 1; network(2, steady, "far away", 0, 0); network(2, hotspot, "far away, hotspot", 0, 0); network(4, hotspot, "far away, hotspot", 1, 0);
        return 0;
    }
    for (int g = 0; g < game_count; g++) {
        if (strcmp(games[g]->name, argv[1]) && atoi(argv[1]) != g + 1) continue;
        const GameDef *d = games[g];
        printf("%s: state %d of %d bytes\n", d->name, d->size, GAME_BYTES);
        assert(d->size <= GAME_BYTES && strlen(d->name) <= 16 && strlen(d->goal) <= 38);
        if (text_width(d->goal) > 165 && !(d->endless && d->endless->only)) printf("  goal is too wide: %d pixels of 165\n", text_width(d->goal)); // the lobby's box
        for (int i = 0; i < 3; i++) if (d->how[i] && text_width(d->how[i]) > 190) printf("  how-to line %d is too wide\n", i + 1);
        if (d->team_goal && text_width(d->team_goal) > 165) printf("  team goal is too wide: %d pixels of 165\n", text_width(d->team_goal));
        for (int i = 0; i < 3; i++) if (d->team_how[i] && text_width(d->team_how[i]) > 190) printf("  team how-to line %d is too wide\n", i + 1);
        one_game(g, 2, 0, argc > 2 ? argv[2] : NULL);
        if (d->max > 2) one_game(g, d->max, 0, argc > 2 ? argv[2] : NULL);
        one_game(g, d->max, 1, NULL);
        one_game(g, d->max, 2, NULL);
        one_game(g, 2, 3, NULL);
        if (d->max > 2) one_game(g, 4, 3, NULL);
        if (d->balance && d->max > 3) { one_game(g, 3, 0, NULL); if (d->max > 5) one_game(g, 5, 0, NULL); } // the room adds a CPU to the smaller team
        if (d->add_up && d->max > 3) { // the team version that adds up (0142): random teams, and teams chosen by hand 1 against 3 or 4. CPUs even them out
            test_teams = 1; one_game(g, 3, 0, argc > 2 ? argv[2] : NULL); one_game(g, 5, 0, NULL); one_game(g, 4, 1, NULL);
            test_teams = 2; one_game(g, 4, 0, NULL); if (d->max > 5) one_game(g, 5, 0, NULL);
            test_teams = 0;
        }
        if (!strcmp(d->name, "Ping Pong")) { pong_picks(); pong_hold(); pong_finish(); pong_idle(); pong_attack(); pong_skip(); }
        if (!strcmp(d->name, "Curling")) { curling_pairs(); curling_teams(g); }
        if (!strcmp(d->name, "Snow Brawl")) brawl_lift();
        if (!strcmp(d->name, "Snowball Dodge")) dodge_blizzard();
        if (!strcmp(d->name, "Stop the Clock")) clock_stories();
        if (!strcmp(d->name, "Snow Volleyball")) volley_rules(argc > 2 ? argv[2] : NULL);
        again_stories(g); printf("  ok: Play again, also when someone leaves or joins on the results\n");
        teams_join_story(g);
        if (!d->endless) return 0;
        wish_endless(g);
        assert(strlen(d->endless->goal) <= 38 && d->endless->unit && d->endless->min > 0);
        if (text_width(d->endless->goal) > 165) printf("  endless goal is too wide: %d pixels of 165\n", text_width(d->endless->goal));
        for (int i = 0; i < 3; i++) if (d->endless->how[i] && text_width(d->endless->how[i]) > 190) printf("  endless how-to line %d is too wide\n", i + 1);
        g |= ENDLESS; // pictures: 102p is 2 people
        if (d->endless->min == 1) { one_game(g, 1, 0, argc > 2 ? argv[2] : NULL); one_game(g, 1, 2, NULL); }
        one_game(g, 2, 0, argc > 2 ? argv[2] : NULL); one_game(g, d->max, 0, argc > 2 ? argv[2] : NULL);
        one_game(g, d->max, 1, NULL); one_game(g, d->max, 2, NULL); one_game(g, 2, 3, NULL);
        return 0;
    }
    printf("no such game\n");
    return 1;
}
