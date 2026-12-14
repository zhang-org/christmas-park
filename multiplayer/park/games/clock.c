// Stop the Clock, a game show (decision 0144; it was a Pico Park room with buttons on the floor, 0132 and 0134).
// A big light-up board over the stage counts down from 10. Everyone stands behind their own podium, in their color, with a
// big button on top. After a few seconds the lights go down and the board shows "?.??": count on in your head and press A
// to slam your button just before 0. One press a round, no taking it back. When someone presses, their podium's lamp
// lights up, so you see THAT they stopped (not their time), which tempts you to stop too.
// The round ends the moment the clock reaches 0: a clock still running then went over and gets nothing (decision 0132).
// With a button delay (0134) a press counts from when it was made (m->lag), and the round waits those few frames past 0 for it.
// Then the lights come back and every podium shows its time, one by one, the closest last after a drumroll. Of the stopped
// clocks the closest gets 3 points, the next 2, the next 1. Three rounds; the numbers hide a little sooner each round
// (4, 3.5, then 3 s). Equal points: more rounds stopped in time is better, then less time off in those rounds (0152: a round
// that went over adds no time, it just isn't one of the rounds you stopped). The last scores show your three rounds' times.
// Up to 5 people stand in one row; more stand in two, the back row raised like bleachers.
// Teams (0142, .add_up): the same rounds and points. Your points go in m->own and your team's score is its people's points
// added up (the room evens the teams with CPUs); equal totals are a tie. Podiums are in the team colors, friends side by side,
// and the teams' totals show at the top right.
// Sounds: your own button's click is only yours (0137), so nobody hears when someone else stops.
// This is the example game: a state struct, start, step, draw, and the GameDef at the bottom.
#include "../park.h"

enum { ROUNDS = 3, START = 600 };                      // frames: the clock starts at 10.00 and the round ends at 0.00
enum { READY_T = 100, DRUM = 45, REVEAL = 330, TOTALS = 250 }; // frames: before the clock starts, the drumroll before the closest, the answers, the scores
enum { READY, RUN, ANSWER };
enum { SLAM = 14 };                                    // frames a press shows: the hand comes down on the button

typedef struct {
    int32_t round, phase, t;
    int32_t stopped[MAXP];             // the frame of the round their clock was stopped, 0: not yet (or went over)
    int32_t slam[MAXP];                // frames left of slamming the button
    int32_t place[MAXP], points[MAXP]; // this round: how many people were closer, and what they got
    int32_t total[MAXP], won[MAXP];    // all rounds: frames off in the rounds stopped in time, and points
    int32_t made[MAXP];                // all rounds: how many were stopped in time (0152)
    int32_t took[ROUNDS][MAXP];        // every round's time off + 1 (0: went over, or not in it), for the last scores (0152)
    int32_t close_off, close_p;        // the closest anyone stopped (frames before 0) and who (seat + 1, 0: nobody yet), for the results page (0140)
} Clock;

static int visible(const Clock *g) { return 240 - 30 * g->round; } // how long the numbers show: 4 s, 3.5 s, then 3 s
static int hidden(const Clock *g) { return g->phase == RUN && g->t >= visible(g); }
static int off(const Clock *g, int p) { return START - g->stopped[p]; } // time off of a stopped clock
static int winners(const Clock *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && g->stopped[p] && !g->place[p]; return n; }
// the answers appear one by one, the closest last after a drumroll (only when someone stopped in time)
static int shown_at(const Clock *g, const Match *m, int p) { return 30 + 100 * (m->players - 1 - g->place[p]) / m->players + (!g->place[p] && g->stopped[p] ? DRUM : 0); }
static int answering(const Clock *g, const Match *m, int p) { return g->phase == ANSWER && g->t >= shown_at(g, m, p) && g->t < TOTALS; }

static void start(void *state, Match *m) {
    Clock *g = state;
    (void)m;
    g->phase = READY;
}

static void score(Clock *g, Match *m) { // points first; equal points: more rounds stopped, then less time off. Teams: the team's points added up
    for (int p = 0; p < MAXP; p++) {
        if (m->teams) m->own[p] = g->won[p]; else m->score[p] = g->won[p] * 65536 + g->made[p] * 4096 - clampi(g->total[p], 0, 4095); // total: at most 3 x 600
        m->shown[p] = g->total[p];
    }
    team_sum(m);
}
static void give_points(Clock *g, Match *m) {
    int n = count_here(m);
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue; // left: like a clock that went over, one round fewer stopped (0150: who left stays on the results, and mustn't win by leaving)
        for (int q = 0; q < MAXP; q++) g->place[p] += m->here[q] && g->stopped[q] && g->stopped[q] > g->stopped[p]; // only stopped clocks are ranked
        g->points[p] = !g->stopped[p] ? 0 : g->place[p] == 0 ? 3 : g->place[p] == 1 && n >= 3 ? 2 : g->place[p] == 2 && n >= 4 ? 1 : 0;
        g->won[p] += g->points[p];
        if (g->stopped[p]) { g->total[p] += off(g, p); g->made[p]++; g->took[g->round][p] = off(g, p) + 1; }
        if (g->stopped[p] && (!g->close_p || START - g->stopped[p] < g->close_off)) { g->close_off = START - g->stopped[p]; g->close_p = p + 1; }
    }
    score(g, m);
}

static void step(void *state, Match *m) {
    Clock *g = state;
    g->t++;
    for (int p = 0; p < MAXP; p++) if (g->slam[p]) g->slam[p]--;
    if (g->phase == READY) {
        if (g->t == 1) sfx(m, g->round == ROUNDS - 1 ? SFX_WHISTLE : SFX_SELECT, EVERYONE); // look up, a new round
        if (g->t < READY_T) return;
        g->phase = RUN;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == RUN) {
        if (g->t < visible(g) && g->t % 60 == 0) sfx(m, SFX_TICK, EVERYONE);
        if (g->t == visible(g)) sfx(m, SFX_LIGHT_OUT, EVERYONE); // the lights go down: count on in your head
        for (int p = 0; p < MAXP; p++) {
            int when = g->t - m->lag[p] > 1 ? g->t - m->lag[p] : 1; // button delay: when it was really pressed
            if (!m->here[p] || g->stopped[p] || !(m->pressed[p] & BTN_A) || when > START) continue;
            g->stopped[p] = when;
            g->slam[p] = SLAM;
            sfx(m, SFX_BUTTON, p); // only for whoever pressed it (a CPU's goes to its own seat, so nobody hears it)
        }
        int waiting = 0, late = 0;
        for (int p = 0; p < MAXP; p++) {
            waiting += m->here[p] && !g->stopped[p];
            if (m->here[p] && m->lag[p] > late) late = m->lag[p];
        }
        if (waiting && g->t < START + late) return;
        give_points(g, m);
        g->phase = ANSWER;
        g->t = 0;
    } else {
        int last = 30 + 100 * (m->players - 1) / m->players; // the drumroll before the closest
        if (winners(g, m) && g->t >= last && g->t < last + DRUM && g->t % 5 == 0) sfx(m, SFX_TICK_FAST, EVERYONE);
        for (int p = 0; p < MAXP; p++)
            if (m->here[p] && g->t == shown_at(g, m, p)) sfx(m, !g->stopped[p] ? SFX_AWW : off(g, p) <= 3 ? SFX_PERFECT : !g->place[p] ? SFX_CHEER : g->points[p] ? SFX_POINT : SFX_MISS, p);
        if (g->t < REVEAL) return;
        if (g->round == ROUNDS - 1) { m->over = 1; return; }
        g->round++;
        g->phase = READY;
        g->t = 0;
        for (int p = 0; p < MAXP; p++) g->stopped[p] = g->place[p] = g->points[p] = g->slam[p] = 0;
    }
}

// ---- drawing
// a clock's time as "3.50" or "-0.40"
static void seconds(char t[20], int frames) { snprintf(t, 20, "%s%d.%02d", frames < 0 ? "-" : "", abs(frames) / 60, abs(frames) % 60 * 100 / 60); }

// Where everyone's podium stands: its middle and its top. In seat order (in teams, each team together, red on the left).
// Up to 5 in one row; more in two, the back row (the bigger half) raised
enum { ROW1 = 124, BACK = 94, FRONT = 136 };
static void podium_at(const Match *m, int p, int *x, int *y, int *w) {
    int order = 0, n = 0;
    for (int q = 0; q < MAXP; q++) {
        if (!m->here[q]) continue;
        n++;
        if (m->teams ? m->team[q] < m->team[p] || (m->team[q] == m->team[p] && q < p) : q < p) order++;
    }
    int back = n > 5 ? (n + 1) / 2 : n, row = order >= back, count = row ? n - back : back, i = row ? order - back : order;
    int slot = 224 / count < 46 ? 224 / count : 46;
    *x = 120 - slot * count / 2 + slot * i + slot / 2;
    *y = n <= 5 ? ROW1 : row ? FRONT : BACK;
    *w = slot - 8 < 34 ? slot - 8 : 34;
}

static void beam(int top_x, int bottom_x, int y0, int y1, int w0, int w1, int amount) { // a spotlight's cone, row by row
    for (int y = y0; y < y1; y++) {
        int k = y - y0, h = y1 - y0, cx = top_x + (bottom_x - top_x) * k / h, w = w0 + (w1 - w0) * k / h;
        shade(cx - w / 2, y, w, 1, RGB(255, 244, 200), amount);
    }
}

static void draw_stage(const Clock *g, const Match *m, int floor) {
    rect(0, 15, GW, floor - 15, RGB(36, 22, 60));                         // the back wall, dark purple
    for (int i = 0; i < 24; i++) {                                         // twinkly lights on it
        int x = (i * 53 + 11) % 224 + 8, y = 22 + (i * 37) % (floor - 34), on = (m->tick / 20 + i) % 4;
        rect(x, y, 1, 1, on ? RGB(120, 96, 168) : RGB(248, 224, 140));
    }
    rect(0, floor, GW, 166 - floor, RGB(150, 92, 52));                     // the stage's wooden floor
    rect(0, floor, GW, 2, RGB(214, 150, 92));
    for (int y = floor + 6; y < 166; y += 6) rect(0, y, GW, 1, RGB(120, 72, 40));
    if (floor < FRONT) { rect(0, BACK + 22, GW, 2, RGB(214, 150, 92)); rect(0, BACK + 24, GW, FRONT - BACK - 24, RGB(120, 72, 40)); } // the riser for the back row
    for (int s = 0; s < 2; s++) {                                          // the red curtains at the sides, in folds
        int x0 = s ? GW - 18 : 0;
        rect(x0, 15, 18, 151, RGB(150, 20, 36));
        for (int k = 0; k < 3; k++) rect(x0 + 2 + k * 6, 15, 2, 151, RGB(196, 40, 56));
        rect(s ? x0 : x0 + 17, 15, 1, 151, RGB(90, 10, 24));
    }
    rect(0, 15, GW, 6, RGB(150, 20, 36));                                  // the top drape, scalloped
    for (int x = 0; x < GW; x += 16) disc(x + 8, 21, 8, 4, RGB(150, 20, 36));
    rect(0, 15, GW, 2, RGB(232, 184, 64));
    if (g->phase == RUN && hidden(g)) return;
    beam(30, 70, 22, floor + 6, 6, 40, 5);                                 // two spotlights on the stage
    beam(210, 170, 22, floor + 6, 6, 40, 5);
}

static void draw_board(const Clock *g, const Match *m) {
    char t[20];
    int x = 52, y = 26, w = 136, h = 44, lit = !hidden(g);
    rect(x - 3, y - 3, w + 6, h + 6, RGB(120, 80, 24));                    // the gold frame
    rect(x - 2, y - 2, w + 4, h + 4, RGB(232, 184, 64));
    rect(x, y, w, h, RGB(16, 12, 28));
    for (int i = 0; i < 34; i++) {                                         // the bulbs round the edge, chasing (still when the lights are down)
        int bx = i < 17 ? x + 4 + i * 8 : x + 4 + (i - 17) * 8, by = i < 17 ? y - 1 : y + h + 1, on = lit ? (i + m->tick / 6) % 3 == 0 : 0;
        rect(bx - 1, by - 1, 3, 2, on ? RGB(255, 248, 200) : lit ? RGB(200, 140, 40) : RGB(80, 56, 24));
    }
    rect(x + 1, y + 1, w - 2, 1, RGB(40, 32, 64));
    if (g->phase == ANSWER) {
        int n = winners(g, m), who = 0, at = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && g->stopped[p] && !g->place[p]) { who = m->who[p]; at = shown_at(g, m, p); }
        text(120, y + 12, n ? "Closest:" : "Everyone", WHITE);
        if (!n) text(120, y + 30, "went over!", RED);
        else text_big(120, y + 31, g->t < at ? "???" : n > 1 ? "A tie!" : names[who], YELLOW, g->t < at || n > 1 || text_width(names[who]) > 60 ? 1 : 2);
        return;
    }
    int now = g->phase == RUN ? START - g->t : START;
    seconds(t, now); // every digit runs, the hundredths too (0157: they stood at 0 when it only moved 10 times a second)
    text_big(120, y + 24, lit ? t : "?.??", !lit ? RED : g->phase == READY ? YELLOW : GREEN, 3);
}

// A person behind their podium with a big button on top. The podium's window is its lamp: dark while the clock runs, lit
// once they pressed (not their time), then their time, then their points
static void draw_podium(const Clock *g, const Match *m, int p, int me) {
    char t[20];
    int x, y, w;
    podium_at(m, p, &x, &y, &w);
    int won = answering(g, m, p) && g->stopped[p] && !g->place[p], late = answering(g, m, p) && !g->stopped[p];
    int frame = won ? MINI_CHEER : late ? MINI_HIT : g->slam[p] ? MINI_THROW + 2 : MINI_DOWN;
    mini(m, p, frame, x, y - 10 + (g->slam[p] ? 3 : 0) - (won ? g->t / 8 % 2 * 2 : 0), 0, me);
    int c = color_of(m, p), s = shade_of(m, p);
    rect(x - w / 2 - 2, y, w + 4, 4, RGB(240, 232, 216));                  // the top
    rect(x - w / 2 - 2, y + 3, w + 4, 1, RGB(160, 150, 140));
    rect(x - w / 2, y + 4, w, 22, s);                                      // the body in their color
    rect(x - w / 2, y + 4, w, 2, c);
    rect(x - w / 2, y + 23, w, 3, c);
    int pressed = g->stopped[p] || g->phase == ANSWER, down = g->slam[p] || pressed;
    rect(x - 6, y - 2, 12, 2, RGB(48, 40, 48));                            // the button
    if (down) rect(x - 5, y - 3, 10, 1, pressed ? RGB(255, 232, 120) : c);
    else { disc(x, y - 4, 5, 3, RGB(200, 32, 40)); disc(x, y - 5, 4, 2, RGB(248, 72, 72)); rect(x - 2, y - 6, 2, 1, RGB(255, 200, 200)); }
    // the window
    int lit = g->stopped[p] && g->phase == RUN, ww = w - 6 < 28 ? w - 6 : 28;
    rect(x - ww / 2 - 1, y + 8, ww + 2, 13, RGB(24, 20, 32));
    rect(x - ww / 2, y + 9, ww, 11, lit ? RGB(255, 216, 72) : RGB(40, 36, 56));
    if (lit) { rect(x - ww / 2, y + 9, ww, 2, RGB(255, 248, 200)); text(x, y + 15, ww >= 24 ? "STOP" : "!", DARK); }
    if (answering(g, m, p)) {
        if (!g->stopped[p]) strcpy(t, "over"); else seconds(t, START - g->stopped[p]);
        text(x, y + 15, t, !g->stopped[p] ? RED : g->place[p] ? WHITE : YELLOW);
    } else if (g->phase == ANSWER && g->t >= TOTALS) {
        snprintf(t, sizeof t, "%d", (int)g->won[p]);
        text(x, y + 15, t, YELLOW);
    }
}
static void draw_gain(const Clock *g, const Match *m, int p) { // "+3" over their head for the round's points (beside it in the front row)
    char t[8];
    int x, y, w;
    if (!answering(g, m, p) || !g->points[p]) return;
    podium_at(m, p, &x, &y, &w);
    int rise = clampi((g->t - shown_at(g, m, p)) / 3, 0, 6);
    snprintf(t, sizeof t, "+%d", (int)g->points[p]);
    if (y == FRONT) { x += 15; y += 16; rise = 0; } // the front row of two: beside the head, not on a window of the back row
    rect(x - text_width(t) / 2 - 2, y - 30 - rise, text_width(t) + 4, 12, RGB(24, 24, 40));
    text(x, y - 24 - rise, t, GREEN);
}

static void draw(const void *state, const Match *m, int me) {
    const Clock *g = state;
    char t[48], s[20];
    int two = count_here(m) > 5, floor = two ? FRONT + 26 : ROW1 + 26;
    draw_stage(g, m, two ? BACK + 22 : floor);
    // the closest gets a spotlight of their own once they're shown
    for (int p = 0; p < MAXP; p++)
        if (m->here[p] && answering(g, m, p) && g->stopped[p] && !g->place[p]) { int x, y, w; podium_at(m, p, &x, &y, &w); beam(120, x, 72, y + 26, 8, w + 10, 7); }
    for (int row = 0; row < 2; row++) // the back row first
        for (int p = 0; p < MAXP; p++) {
            int x, y, w;
            if (!m->here[p]) continue;
            podium_at(m, p, &x, &y, &w);
            if ((y == FRONT) == row) draw_podium(g, m, p, me);
        }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) draw_gain(g, m, p);
    if (hidden(g)) { // the lights are down: only the board and the lit lamps glow
        shade(0, 15, GW, 151, RGB(8, 8, 32), 16);
        for (int p = 0; p < MAXP; p++) {
            int x, y, w;
            if (!m->here[p] || !g->stopped[p]) continue;
            podium_at(m, p, &x, &y, &w);
            int ww = w - 6 < 28 ? w - 6 : 28;
            rect(x - ww / 2, y + 9, ww, 11, RGB(255, 216, 72));
            text(x, y + 15, ww >= 24 ? "STOP" : "!", DARK);
        }
        if (me >= 0 && m->here[me]) { int x, y, w; podium_at(m, me, &x, &y, &w); sprite(&art_arrow, m->tick / 16 & 1, x, y - 26, 0); } // yours, in the dark too
    }
    draw_board(g, m);
    // the top bar
    rect(0, 0, GW, 15, RGB(24, 16, 40));
    snprintf(t, sizeof t, "Round %d of %d", (int)g->round + 1, ROUNDS);
    text_at(4, 7, t, WHITE);
    if (m->teams) { // the teams' points added up, top right: red, then blue. They change when the totals show on the podiums
        int total[2] = { 0, 0 }, right = GW - 3;
        for (int p = 0; p < MAXP; p++) if (m->own[p] != OWN_NONE) total[m->team[p] & 1] += m->own[p] - (g->phase == ANSWER && g->t < TOTALS ? g->points[p] : 0);
        for (int b = 1; b >= 0; b--) {
            snprintf(t, sizeof t, "%d", (int)total[b]);
            int w = text_width(t) + 8;
            right -= w;
            rect(right, 0, w, 14, b ? RGB(24, 56, 144) : RGB(136, 24, 32)); rect(right + 1, 1, w - 2, 12, b ? RGB(56, 112, 232) : RGB(224, 56, 56));
            text(right + w / 2, 7, t, WHITE);
            if (b) { right -= 9; text(right + 4, 7, "-", WHITE); right -= 1; }
        }
    }
    // your own line at the bottom
    rect(0, 166, GW, 14, RGB(24, 16, 40));
    if (me < 0 || !m->here[me]) return;
    const char *say = t;
    if (g->phase == READY) say = g->round == 0 ? "A: stop your clock just before 0!" : g->round == ROUNDS - 1 ? "Last round!" : "Get ready to count!";
    else if (g->phase == RUN && g->stopped[me]) say = "You stopped. Shh!";
    else if (g->phase == RUN) say = !hidden(g) ? "Count along with the clock!" : "Keep counting... A before 0!";
    else if (g->t >= shown_at(g, m, me) && g->t < TOTALS) {
        seconds(s, START - g->stopped[me]);
        snprintf(t, sizeof t, "You were %s seconds off", s);
        say = !g->stopped[me] ? "Too late: you went over 0!" : off(g, me) <= 3 ? "Perfect!" : t;
    } else if (g->round == ROUNDS - 1 && g->t >= TOTALS) { // the last scores: your three rounds (0152)
        strcpy(t, "Yours:");
        for (int k = 0; k < ROUNDS; k++) {
            if (g->took[k][me]) seconds(s, g->took[k][me] - 1); else strcpy(s, "Over");
            snprintf(t + strlen(t), sizeof t - strlen(t), "  %s", s);
        }
    } else say = "";
    text(120, 173, say, WHITE);
}

static void icon(int x, int y, int tick) { // the board counts and hides, a person slams the button on their podium
    int t = tick % 160, dark = t >= 60, cx = x + 24, press = t >= 110 && t < 124;
    char s[8];
    rect(x, y, 48, 32, RGB(36, 22, 60));
    rect(x, y + 28, 48, 4, RGB(150, 92, 52));
    rect(x, y, 4, 32, RGB(150, 20, 36)); rect(x + 44, y, 4, 32, RGB(150, 20, 36));
    rect(cx - 15, y + 1, 30, 11, RGB(232, 184, 64)); rect(cx - 14, y + 2, 28, 9, RGB(16, 12, 28));
    snprintf(s, sizeof s, "%d", 9 - t / 20);
    text(cx, y + 7, dark ? "?" : s, dark ? RED : GREEN);
    rect(cx - 5, y + 15 + press, 10, 6, RGB(248, 224, 176));               // a head
    rect(cx - 9, y + 21, 18, 9, RGB(56, 112, 232));                        // the podium
    rect(cx - 9, y + 21, 18, 2, RGB(240, 232, 216));
    if (t >= 110) rect(cx - 3, y + 20, 6, 1, RGB(255, 232, 120));
    else { rect(cx - 3, y + 18, 6, 3, RGB(224, 48, 56)); rect(cx - 2, y + 18, 2, 1, RGB(255, 160, 160)); }
    if (t >= 110) rect(cx - 6, y + 24, 12, 4, RGB(255, 216, 72));         // its lamp lights up
    if (dark) shade(x + 4, y + 13, 40, 19, RGB(8, 8, 32), 12);
}

// A CPU counts like a person and presses every round (0152): mostly a little early, up to about a second, and only now and then
// it loses count and goes over. That keeps it weak by being early, not by missing: you beat it by stopping closer. Its form
// (cpu_form, 0144) makes it count closer or looser by about an eighth a step, and lose count less or more often
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int press_at(const Clock *g, int p, int when) { return g->phase == RUN && !g->stopped[p] && g->t >= when ? BTN_A : 0; }
enum { CPU_EARLY = 60, CPU_SLIP = 7 }; // frames: how early it presses at most (before its form), and 1 in CPU_SLIP (before its form) rounds it goes over
static int cpu_when(const Match *m, int round, int p) { // the frame of the round it presses at (more than START: it went over)
    uint32_t s = m->seed + round * 977;
    int form = cpu_form(m, p), early = (luck(s, p, 1, CPU_EARLY + 1) + luck(s, p, 2, CPU_EARLY + 1)) / 2 * (8 - form) / 8; // mostly about half a second
    if (!luck(s, p, 3, CPU_SLIP + form)) return START + 1 + luck(s, p, 4, 40);                                             // lost count: over
    if (!luck(s, p, 5, 6 + form)) early += 30 + luck(s, p, 6, 30);                                                       // lost count the other way: well early
    return START - early > 1 ? START - early : 1;
}
static int cpu(const void *state, const Match *m, int p) {
    const Clock *g = state;
    return press_at(g, p, cpu_when(m, g->round, p));
}
// The how-to: everyone presses near 0, seat 2 goes over
static int demo(const void *state, const Match *m, int p, int line) {
    static const int16_t error[4] = { -5, -25, 20, -40 };
    (void)line;
    (void)m;
    return press_at(state, p, START + error[p & 3]);
}

// The results page: the places come from the points, and equal points from the rounds stopped in time and their time off, so
// show those. With more than 5 people the page has two columns and the number goes on a line of its own: "7 pts, 0.84 s" (0140;
// 0152: the time off of the rounds stopped in time only, a round over 0 adds nothing; "all over" if none was; "2 of 3" doesn't fit). With 5 or fewer it goes next to the name,
// where Party Mode leaves only about 50 pixels: just the points
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Clock *g = state;
    char s[20];
    seconds(s, g->total[p]);
    if (count_here(m) > 5 && !g->made[p]) snprintf(t, size, "%d pt%s, all over", (int)g->won[p], g->won[p] == 1 ? "" : "s");
    else if (count_here(m) > 5) snprintf(t, size, "%d pt%s, %s s", (int)g->won[p], g->won[p] == 1 ? "" : "s", s);
    else snprintf(t, size, "%d point%s", (int)g->won[p], g->won[p] == 1 ? "" : "s");
    return 1;
}

// The results page (0140): the closest anyone stopped their clock, if it was close
static int fun(const void *state, const Match *m, char *t, int size) {
    const Clock *g = state;
    char s[20];
    if (!g->close_p || g->close_off >= 120) return 0;
    seconds(s, g->close_off);
    snprintf(t, size, "Closest stop: %s, %s s", names[m->who[g->close_p - 1]], s);
    return 1;
}

const GameDef game_clock = { "Stop the Clock", "Stop it just before 0!",
                             { "A: Stop your clock before 0", "It hides: count in your head!", "Closest 3 points. Over 0: none" },
                             10, 0, SONG_NONE, GAME(Clock), start, step, draw, TEAMS_CAN, icon, demo, cpu, // no music: it would help or spoil the counting
                             .result = result, .unused = BTN_B | BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN, .fun = fun,
                             .own = "points", .add_up = 1, .team_goal = "Most points together wins!",
                             .team_how = { "A: Stop your clock before 0", "It hides: count in your head!", "Your team's points add up" } };
