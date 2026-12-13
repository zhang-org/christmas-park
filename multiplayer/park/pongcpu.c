// pongcpu.sh (0152): how strong Ping Pong's CPUs are, by form (cpu_form: -2 Easy .. +2 Hard, see CPU_STEP in games/pingpong.c).
//   pongcpu.sh A B [GAMES]        two CPUs, forms A and B, play 1 v 1
//   pongcpu.sh 0 B GAMES SKILL    a "person" (the how-to's player seeing the game 24, 18 or 12 frames late: SKILL 0 beginner, 1 normal, 2 good) plays a CPU of form B
// Prints who wins, how long a match takes, the average rally, and how often each side misses each kind of ball. PP=path plays another pingpong.c (to compare).
#ifndef PP
#define PP "games/pingpong.c"
#endif
#include PP
#include <stdlib.h>
static Pong ring[64];
static int person(const Match *m, int p, int skill) { // a person: the how-to's player, seeing the game 24/18/12 frames late, sometimes looking away
    static int lapse; static uint32_t dz = 99;
    dz ^= dz << 13; dz ^= dz >> 17; dz ^= dz << 5;
    if (lapse) { lapse--; return m->held[p] & (BTN_A | BTN_B); }
    if (dz % (400 + skill * 400) == 0) lapse = 20 + dz % 30;
    int late = 24 - skill * 6;
    const Pong *P = &ring[(m->tick - (m->tick > late ? late : m->tick)) & 63];
    return demo_table(&P->t[0], m, p, -1);
}
static int luck_for(int fa, int fb) { Match m = {0}; for (int l = 1; l < 100000; l++) { m.luck = l; if (cpu_form(&m, 0) == fa && cpu_form(&m, 1) == fb) return l; } return -1; }
int main(int argc, char **argv) {
    int fa = atoi(argv[1]), fb = atoi(argv[2]), games_n = argc > 3 ? atoi(argv[3]) : 200, skill = argc > 4 ? atoi(argv[4]) : -1; // skill >= 0: seat 0 is a person (0 beginner, 1 normal, 2 good)
    static uint64_t mem[GAME_BYTES / 8]; static Match m;
    long wins[2] = {0}, ticks = 0, points = 0, hits = 0, unfinished = 0;
    long err_by[4] = {0}, balls_by[4] = {0}, err1[4] = {0}, balls1[4] = {0}, rallies = 0, rally_hits = 0; // incoming to seat 0: plain/lob, power, smash, serve: returned or not
    for (int k = 0; k < games_n; k++) {
        memset(&m, 0, sizeof m); memset(mem, 0, sizeof mem);
        m.seed = 1000 + k * 7919; m.luck = luck_for(fa, fb); m.players = 2; m.here[0] = m.here[1] = 1; m.cpus = skill >= 0 ? 2 : 3; // who is a CPU (0152: a CPU tires only against a CPU) m.who[0] = 0; m.who[1] = 1;
        game_pingpong.start(mem, &m);
        Pong *P = (Pong *)mem; Table *g = &P->t[0];
        int last_hits = -1, last_score = 0, f = 0;
        for (; f < 60 * 60 * 30 && !m.over; f++) {
            ring[m.tick & 63] = *P;
            for (int p = 0; p < 2; p++) { int now = p == 0 && skill >= 0 ? person(&m, 0, skill) : game_pingpong.cpu(mem, &m, p); m.pressed[p] = now & ~m.held[p]; m.held[p] = now; }
            int before_hits = g->hits, before_score = g->score[0] + g->score[1], shot = g->shot, hitter = g->hitter, ph = g->phase;
            game_pingpong.step(mem, &m); m.tick++;
            if (ph == RALLY && g->hits != before_hits && hitter == 1) { int c = shot == SHOT_SERVE ? 3 : shot == SHOT_SMASH ? 2 : shot == SHOT_POWER ? 1 : 0; balls_by[c]++; } // seat 0 returned
            if (ph == RALLY && g->hits != before_hits && hitter == 0) { int c = shot == SHOT_SERVE ? 3 : shot == SHOT_SMASH ? 2 : shot == SHOT_POWER ? 1 : 0; balls1[c]++; }
            if (g->score[0] + g->score[1] != before_score && g->winner == 0 && hitter == 0) { int c = shot == SHOT_SERVE ? 3 : shot == SHOT_SMASH ? 2 : shot == SHOT_POWER ? 1 : 0; balls1[c]++; err1[c]++; }
            if (g->score[0] + g->score[1] != before_score) { rallies++; rally_hits += g->hits; }
            if (g->score[0] + g->score[1] != before_score && g->winner == 1 && hitter == 1) { int c = shot == SHOT_SERVE ? 3 : shot == SHOT_SMASH ? 2 : shot == SHOT_POWER ? 1 : 0; balls_by[c]++; err_by[c]++; }
            (void)last_hits; (void)last_score;
        }
        if (!m.over) unfinished++;
        ticks += f; points += g->score[0] + g->score[1]; hits += 0;
        if (m.over) wins[g->score[1] > g->score[0]]++;
    }
    printf("%s form %d vs %d: seat0 wins %.0f%%, %.0f s a match, %.1f points, unfinished %ld; seat 0 misses: plain/lob %.1f%% (%ld), power %.1f%% (%ld), smash %.1f%% (%ld), serve %.1f%% (%ld)\n",
        skill >= 0 ? (const char *[]){ "beginner", "normal", "good" }[skill] : "CPU", fa, fb, 100.0 * wins[0] / games_n, ticks / 60.0 / games_n, (double)points / games_n, unfinished,
        balls_by[0] ? 100.0 * err_by[0] / balls_by[0] : 0, balls_by[0], balls_by[1] ? 100.0 * err_by[1] / balls_by[1] : 0, balls_by[1], balls_by[2] ? 100.0 * err_by[2] / balls_by[2] : 0, balls_by[2], balls_by[3] ? 100.0 * err_by[3] / balls_by[3] : 0, balls_by[3]);
    printf("   rally %.1f hits; seat 1 (CPU) misses: plain/lob %.1f%% (%ld), power %.1f%% (%ld), smash %.1f%% (%ld), serve %.1f%% (%ld)\n", rallies ? (double)rally_hits / rallies : 0,
        balls1[0] ? 100.0 * err1[0] / balls1[0] : 0, balls1[0], balls1[1] ? 100.0 * err1[1] / balls1[1] : 0, balls1[1], balls1[2] ? 100.0 * err1[2] / balls1[2] : 0, balls1[2], balls1[3] ? 100.0 * err1[3] / balls1[3] : 0, balls1[3]);
}
