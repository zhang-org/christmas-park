#include "net.h"

#define ROWS_MAX 35 // rows in one Down: 30 bytes each, so a packet stays under link.c's PIECE (1100 bytes) and is never cut up
#define MAGIC 0x31504358u // "XCP1": change the number when the rules or packets change
enum { HELLO = 1, INPUT, BYE, STATE, ROWS, FULL, OLD, OUT, LATER };
typedef struct { uint32_t magic, version; uint8_t type, chr, count, delay; int32_t frame, have; int32_t since; uint32_t id; uint16_t in[22]; } Up; // in: the last count frames, oldest first (22 is 0.37 s, more than LATE_MAX + DELAY_MAX). since: their first frame after the last copy of the game they took (0150). HELLO with count 1: they lost us and try again by themselves. Keep its size, or an older version isn't told to update
typedef struct { uint32_t magic, version; uint8_t type, seat, count, delay; int32_t frame, final, first, lead, hash_frame; uint32_t hash, bars; Row rows[64]; } Down;
typedef struct { uint32_t magic, version; uint8_t type, seat; uint16_t since; int32_t frame, host_frame, taken; Room room; } State; // since, taken (0150): their own frames the host took, up to taken, after their copy at since (low 16 bits). taken fills what was padding: the size stays
_Static_assert(sizeof(Up) == 72, "an older version must still be told to update");
_Static_assert(offsetof(Down, rows) + ROWS_MAX * sizeof(Row) <= 1100, "one piece");

static uint32_t hash_of(const Room *r) {
    const uint32_t *w = (const uint32_t *)r;
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < sizeof *r / 4; i++) h = (h ^ w[i]) * 16777619u;
    return h;
}
static uint32_t version(void) { // both sides need the same games
    uint32_t v = sizeof(Room) * 31 + game_count;
    for (int g = 0; g < game_count; g++) v = v * 33 + games[g]->size * 7 + games[g]->max;
    return v * 33 + PARK_VERSION;
}
uint32_t net_version(void) { return version(); }
static Row *row(Net *n, int f) { return &n->rows[f & (HISTORY - 1)]; }
static int32_t screen_of(const Room *r, int p) { return on_map(r, p) ? -1 : (r->run & 0xFFFFFF) * 8 + r->phase; } // what p sees: the park map, or a screen of a game (0150 fixer: late taps never go on to the next one)
static int first(const Net *n) { return !n->server; } // the first seat a guest gets: 1, as a Miyoo host sits in seat 0. On a Park server 0

// Anyone whose buttons for a frame haven't arrived keeps holding what they held before.
static Row guess(Net *n, int f) {
    Row r = *row(n, f);
    if (f > n->newest) { // the host hasn't told us who is here yet
        if (!n->hosting) { r.present = row(n, n->newest)->present; r.away = row(n, n->newest)->away; r.lag = row(n, n->newest)->lag; } // the delay too: it rarely changes
    }
    for (int p = 0; p < MAXP; p++) {
        if (r.known >> p & 1 || !(r.present >> p & 1)) continue;
        r.in[p] = 0;
        // from the newest row the host sent: the ones after it aren't here yet, so they don't say who is here (with present 0 the guess was "lets go of everything")
        for (int k = f - 1 < n->newest ? f - 1 : n->newest; k > f - 60 && k >= 0; k--) {
            const Row *o = row(n, k);
            if (!(o->present >> p & 1)) break;
            if (o->known >> p & 1) { // but never repeat the character id someone joins with
                r.in[p] = k > 0 && row(n, k - 1)->present >> p & 1 ? o->in[p] : 0;
                break;
            }
        }
    }
    r.known = 0; // not part of the game
    for (int p = 0; p < MAXP; p++) if (!(r.present >> p & 1)) r.in[p] = 0;
    return r;
}
static bool same(const Row *a, const Row *b) { return a->present == b->present && a->away == b->away && a->order == b->order && a->lag == b->lag && !memcmp(a->in, b->in, sizeof a->in); }

static void advance(Net *n, int target) { // plays up to (not including) frame target
    while (n->basef <= n->final && n->basef < target) {
        Row r = guess(n, n->basef); // certain by now
        if (n->basef >= n->livef || !same(&r, &n->used[n->basef & (HISTORY - 1)])) n->dirty = 1;
        if (n->basef % 30 == 0) n->hash[n->basef & (HISTORY - 1)] = hash_of(&n->base);
        { int k = n->basef & (HISTORY - 1); n->screen[k] = (n->base.run & 0xFFFFFF) * 8 + n->base.phase; n->screen_map[k] = 0; for (int p = 0; p < MAXP; p++) n->screen_map[k] |= on_map(&n->base, p) << p; } // what was on when this frame's buttons were pressed (in_order())
        room_step(&n->base, &r);
        n->basef++;
    }
    for (int f = n->basef; f < n->livef && !n->dirty; f++) { Row r = guess(n, f); if (!same(&r, &n->used[f & (HISTORY - 1)])) n->dirty = 1; }
    if (n->dirty || n->livef < n->basef) {
        int depth = n->livef - n->basef;
        if (depth > 0) { n->rollbacks++; n->replayed += depth; if (depth > n->deepest) n->deepest = depth; }
        n->live = n->base; n->livef = n->basef; n->dirty = 0;
    }
    for (; n->livef < target; n->livef++) {
        Row r = guess(n, n->livef);
        n->used[n->livef & (HISTORY - 1)] = r;
        room_step(&n->live, &r);
    }
}

static void prepare(Net *n, SendTo send, void *ctx, int chr) {
    memset(n, 0, sizeof *n);
    n->send = send; n->ctx = ctx; n->chr = chr; n->final = -1; n->newest = -1; n->filled = -1; n->cut = LATE; n->bars = ~0u;
}
void net_host(Net *n, SendTo send, void *ctx, int chr, int game, uint32_t seed) {
    prepare(n, send, ctx, chr);
    n->hosting = 1; n->status = NET_ON;
    room_start(&n->base, seed, game);
    n->live = n->base;
}
void net_host_server(Net *n, SendTo send, void *ctx, int game, uint32_t seed) {
    net_host(n, send, ctx, 0, game, seed);
    n->server = n->patient = 1; n->seat = -1; n->cut = LATE_MAX;
    n->base.server = 1; n->live = n->base;
}
void net_join(Net *n, SendTo send, void *ctx, int chr, uint32_t id) { prepare(n, send, ctx, chr); n->id = id; n->status = NET_JOINING; n->seat = -1; }

static void fill_up(Net *n, Up *u, int type) { memset(u, 0, sizeof *u); u->magic = MAGIC; u->version = version(); u->type = type; u->chr = n->chr; u->id = n->id; }
static void fill_down(Down *d, int type, int seat) { memset(d, 0, offsetof(Down, rows)); d->magic = MAGIC; d->version = version(); d->type = type; d->seat = seat; }

void net_order(Net *n, int order) {
    n->order = order;
    int p = order & 15;
    if ((order & 0xF0) != ORDER_REMOVE || p < first(n) || p >= MAXP || !n->peer[p].used) return; // never the Miyoo host itself: that would close the room
    struct Peer *q = &n->peer[p];
    q->used = 0;
    n->out[n->outs++ & 15] = q->id;
    Down d; fill_down(&d, OUT, 0); n->send(n->ctx, q->addr, &d, offsetof(Down, rows)); // if it gets lost, they hear it at their next packet
}

void net_leave(Net *n) {
    for (int again = 0; again < 3; again++) {
        if (n->hosting) { for (int p = first(n); p < MAXP; p++) if (n->peer[p].used) { Down d; fill_down(&d, BYE, p); n->send(n->ctx, n->peer[p].addr, &d, offsetof(Down, rows)); } }
        else if (n->status == NET_ON || n->status == NET_JOINING) { Up u; fill_up(n, &u, BYE); n->send(n->ctx, 0, &u, sizeof u); }
    }
    n->status = NET_OFF;
}

// Whose packet is it? By address, or by the device's number when their address changed. NEW: someone new, WAIT: wait
enum { WAIT = -1, NEW = -2 };
static int seat_of(Net *n, int from, const Up *u) {
    for (int p = first(n); p < MAXP; p++) if (n->peer[p].used && n->peer[p].addr == from && n->peer[p].id == u->id) return p;
    for (int p = first(n); p < MAXP && u->id; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used || q->id != u->id) continue;
        if (n->clock - q->heard < 60) { // both talk: is the old address still on its way out, or are these two copies of one SD card?
            if (!q->doubt) q->doubt = n->clock;
            return n->clock - q->doubt < 240 ? WAIT : NEW;
        }
        q->addr = from; q->doubt = 0; q->want_state = 1; q->last_state = -99;
        return p;
    }
    return NEW;
}
// 0150: buttons that come too late are dropped, so a hiccup never holds up the others. But a request (net_ask: START, a command, a wish...) that comes too late
// goes into the first frame that isn't certain yet, once: newly (after a frame without it, if the frame before has it already), so the room acts on it once.
// Letting go of a request too: the frames that come too late are guessed from the last ones known, and must not go on repeating it
static void carry(Net *n, int p, int v, int was) {
    int f = n->final + 1;
    if (f <= n->peer[p].joined + 1) return;
    if (n->peer[p].q_at == f) f++; // unqueue() put a late tap there
    if (v <= GAME_KEYS) { if (!(row(n, f)->known >> p & 1)) { row(n, f)->in[p] = v; row(n, f)->known |= 1 << p; } (void)was; return; } // let go of a request: the guesses don't repeat it any more
    if (row(n, f - 1)->in[p] == v) { row(n, f)->in[p] = 0; row(n, f)->known |= 1 << p; f++; }
    row(n, f)->in[p] = v; row(n, f)->known |= 1 << p;
    n->carried++;
}
// 0150: outside a running game (the park map, the cabinet, the how-to, the teams screen, the results, Party Mode's pages, and anyone on the map while a game is on)
// a button that comes too late is never lost either: a moment later is better than never. In a game late buttons are still dropped, so it stays fair
static int taps(const Room *r, int p) { return !(r->phase == COUNT || r->phase == PLAY) || on_map(r, p); }
static void unqueue(Net *n, int f) { // the frame f becomes certain now: the late buttons go in, one change a frame, in the order they were pressed
    Row *o = row(n, f), *b = row(n, f - 1);
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used || (!q->qn && f > q->q_f) || q->q_at == f) continue; // q_at: once a frame (it may wait for someone else's buttons)
        if (q->qn && q->q_screen != screen_of(&n->base, p)) { q->qn = 0; q->q_last = 0; } // the screen changed since they pressed them (Adam, 0150): a tap on the results never skips the next how-to
        if (!(o->present >> p & 1)) { q->qn = 0; q->q_f = -1; continue; }
        if (o->known >> p & 1 && o->in[p] > GAME_KEYS) continue; // a request (carry()) goes first
        int before = b->in[p], v;
        if (!q->qn) v = q->q_last; // the rest of the frames that went this way: as the last one
        else {
            int newly = q->q[0] & ~q->q_was[0] & 63;
            if (before <= GAME_KEYS && before & newly) v = before & ~newly; // the frame before holds it already (a guess): let go for one frame, so it is a new press
            else { v = q->q_last = q->q[0]; q->qn--; memmove(q->q, q->q + 1, q->qn * sizeof *q->q); memmove(q->q_was, q->q_was + 1, q->qn * sizeof *q->q_was); n->carried++; }
        }
        o->in[p] = v; o->known |= 1 << p; q->q_at = f;
    }
}
// Their frames one after another, as they pressed them, also when a packet overtook an older one on the way (a phone's hotspot that stalls sends them all at once).
// A frame that came too late (the room decided it already) only counts when it starts or ends a request (carry()), or outside a running game (the queue, unqueue())
static void in_order(Net *n, int seat, int tap) {
    struct Peer *p = &n->peer[seat];
    if (p->copying) return; // 0150: a copy of the game is on its way: their frames wait. If they take it, they send again what we didn't take (joiner_receive()); if not, they go in after all
    for (;;) {
        int f = p->raw_f + 1, k = f % RAW;
        if (p->pend_f[k] != f) { // a frame is missing: wait a moment for an older packet, then go on without it
            int newer = 0;
            for (int j = 0; j < RAW; j++) newer |= p->pend_f[j] > f;
            if (!newer) { if (p->gap > 0) p->gap = 0; return; }
            if (!p->gap) p->gap = n->clock + 1;
            if (p->gap > 0 && n->clock + 1 - p->gap < GAP) return; // below 0: at once, see host_receive()
            while (p->pend_f[(p->raw_f + 1) % RAW] != p->raw_f + 1) p->raw_f++;
            if (p->gap > 0) p->gap = 0;
            continue;
        }
        if (p->gap > 0) p->gap = 0;
        int v = p->pend[k], was = p->raw, edge = v != was;
        p->raw = v; p->raw_f = f;
        if (f <= p->joined) continue;
        if (tap && (f <= n->final || p->qn || f <= p->q_f) && v <= GAME_KEYS && was <= GAME_KEYS) { // 0150: late outside a game (or after one that was): in order, a moment later
            if (edge) {
                if (!p->qn) { int h = f < n->basef && f > n->basef - HISTORY ? f & (HISTORY - 1) : -1; p->q_screen = h < 0 ? screen_of(&n->base, seat) : n->screen_map[h] >> seat & 1 ? -1 : n->screen[h]; } // the screen they pressed it on
                if (p->qn == TAPS) p->qn--;
                p->q[p->qn] = v; p->q_was[p->qn++] = was;
            }
            p->q_f = f;
            continue;
        }
        if (f <= n->final) { if (edge && (v > GAME_KEYS || was > GAME_KEYS)) carry(n, seat, v, was); continue; } // 0150: a request (or letting go of one) is never dropped for being late
        if (!tap || f >= n->livef + 100 || f <= p->q_f) continue; // in a game host_receive() put it in already
        Row *r = row(n, f);
        if (!(r->known >> seat & 1)) { r->in[seat] = v; r->known |= 1 << seat; }
    }
}
static void host_receive(Net *n, int from, const Up *u) {
    int free = -1; // the seat for someone new, -1: none
    Down d;
    if (u->version != version()) { fill_down(&d, OLD, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; }
    int seat = seat_of(n, from, u), again = u->type == INPUT || (u->type == HELLO && u->count);
    const Room *lr = &n->live; // a CPU that plays the game that is on (or starts now: "starts in 3...", the teams screen) keeps its seat: they wait until the results or the park (0145, 0148)
    int busy = 0;
    for (int p = MAXP - 1; p >= first(n); p--) if (!n->peer[p].used) {
        int cpu = lr->seat[p].on && lr->seat[p].cpu, plays = cpu && !lr->seat[p].late && ((lr->phase == LOBBY && lr->starting) || lr->phase == TEAMS || ((lr->phase == HOWTO || in_game(lr)) && lr->m.here[p]));
        if (plays) busy = 1; else if (!cpu || free < 0 || lr->seat[free].on) free = p; // rather a seat without a CPU in it, then a CPU that isn't playing
    }
    if (seat == WAIT) return;
    if (u->type == BYE) { if (seat >= 0) n->peer[seat].used = 0; return; }
    for (int i = 0; i < 16 && seat == NEW && u->id; i++) if (n->out[i] == u->id) {
        if (again) { fill_down(&d, OUT, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; }
        n->out[i] = 0; // they chose to come back
    }
    if (seat == NEW) {
        if (u->type != HELLO) return;
        if (free < 0 && busy) { fill_down(&d, LATER, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; } // "Joining after this game...": they knock again every 12 frames
        // a seat someone just left stays empty until everyone has seen them go
        if (free >= 0 && row(n, n->livef - 1)->present >> free & 1) return;
        if (free < 0) { fill_down(&d, FULL, 0); n->send(n->ctx, from, &d, offsetof(Down, rows)); return; } // only 10 is full: never because of the game (0145)
        n->peer[free] = (struct Peer){ .used = 1, .addr = from, .id = u->id, .chr = u->chr, .heard = n->clock, .frame = -1, .have = -1, .want_state = 1, .last_state = -99, .joined = n->livef, .raw_f = -1 };
        return;
    }
    struct Peer *p = &n->peer[seat];
    if (u->type == HELLO) {
        p->want_state = 1; p->knock = n->clock;
        if (again && !p->away) { p->away = 1; n->mine |= !n->server; p->steady = 0; } // they didn't hear us, but we heard them: our Wi-Fi. A Park server's line is fine: theirs
        return;
    }
    if (u->type != INPUT || u->count > sizeof u->in / sizeof u->in[0]) return;
    p->heard = n->clock;
    if (u->delay > DELAY_MAX) return;
    if (u->frame - u->delay > p->frame) p->frame = u->frame - u->delay;
    if (u->have == -2) { n->differ += !p->want_state; p->want_state = 1; } // their game differs from ours
    else if ((u->since >= p->copy_f || u->have >= p->copy_f) && (u->have > p->have || p->want_state)) { p->have = u->have; p->want_state = p->copying = 0; } // 0150: not a packet sent before they had a copy we
                                                                                                                                    // sent: it would ask for another at once, and on a slow connection they took one copy after the other
    if (u->have >= 0 && !p->want_state) p->trip[clampi((n->final - u->have) / 2, 0, 31)]++; // how old the newest rows they have are: the way there and back (measure())
    int tap = taps(&n->base, seat), now = u->since >= p->since; // base: the frames that become certain next. now: not a packet from before their last copy of the game
    if (u->since > p->since) { // they took a copy of the game: their frames start again there. What we hadn't taken (in_order() waits while a copy is on its way) they send again after it
        p->since = u->since; p->raw_f = u->since - 1; p->gap = 0;
        for (int j = 0; j < RAW; j++) p->pend_f[j] = -1;
    }
    if (now && !p->copying && u->frame - p->raw_f > RAW - 8) p->raw_f = u->frame - u->count; // far ahead (they were away): in order from here
    for (int i = 0; i < u->count; i++) {
        int f = u->frame - u->count + 1 + i;
        if (now && f >= p->since && f > p->raw_f && f - p->raw_f < RAW) { p->pend[f % RAW] = u->in[i]; p->pend_f[f % RAW] = f; } // for in_order()
        if (f <= n->final) { if (i == u->count - 1) n->late++; continue; }
        if (tap || f >= n->livef + 100 || f <= p->joined || f <= p->q_f) continue; // outside a running game in_order() puts them in, in order. q_f: unqueue() fills those frames
        Row *r = row(n, f);
        if (r->known >> seat & 1) continue;
        r->in[seat] = u->in[i]; r->known |= 1 << seat;
    }
    in_order(n, seat, tap);
}

static void joiner_receive(Net *n, const void *data, int size) {
    const Down *d = data;
    n->heard = n->clock;
    if (d->type == BYE || d->type == OUT) { n->status = d->type == OUT ? NET_OUT : NET_CLOSED; return; }
    if (n->status == NET_JOINING && d->type == FULL) { n->status = NET_FULL; return; }
    if (n->status == NET_JOINING && d->type == LATER) { n->later = 1; return; } // the room is there: keep knocking, without "Couldn't join"
    if (d->type == STATE && size == sizeof(State)) {
        const State *s = data;
        // 0150: a Park server that restarted (a Fly.io move or crash) starts the room again from its opener's ticket, at frame 0: its first copy for us has since 0, and
        // its frames are far behind the ones we knew. No copy from the same room is ever that old (2 s), so this is a new room: take it like the first copy on joining
        int restarted = n->status == NET_ON && n->base.server && s->since == 0 && s->host_frame + DROP < n->host_frame;
        if (restarted) { n->asks = n->ask_for = n->ask_gap = n->ask_last = n->keys_qn = n->later = 0; memset(n->own, 0, sizeof n->own); } // requests and taps were for the room that is gone
        else if (n->status == NET_ON && n->final >= s->frame && !n->stalled && !n->lost && n->resyncs >= 0) return; // an old copy
        else if (n->status == NET_ON && n->seat == s->seat && s->since != (uint16_t)n->since) return; // 0150: sent before the host heard we took the last one: it may have taken our frames after that one since, and we'd send them twice. If we need one, one comes
        if (!restarted && n->status == NET_ON && n->seat == s->seat && taps(&s->room, s->seat)) { // 0150: our taps the host hadn't taken go again, in order, after the copy
            int from = n->since, was = n->keys_base; // keys_base: what the host has when it took none of these frames
            if (s->taken >= n->since && s->taken <= n->filled) { from = s->taken + 1; was = n->keys_base = n->own[s->taken & (HISTORY - 1)]; }
            int again[TAPS], k = 0;
            for (int f = from > n->filled - HISTORY + 2 ? from : n->filled - HISTORY + 2; f <= n->filled; f++) { int v = n->own[f & (HISTORY - 1)]; if (v != was && k < TAPS) again[k++] = was = v; }
            if (k + n->keys_qn > TAPS) n->keys_qn = TAPS - k;
            if (k && !n->keys_qn) n->keys_screen = n->keys_certain = screen_of(&n->base, s->seat); // pressed before this copy: our certain game from then says on which screen
            memmove(n->keys_q + k, n->keys_q, n->keys_qn * sizeof *n->keys_q); memcpy(n->keys_q, again, k * sizeof *again); n->keys_qn += k;
        }
        n->base = s->room; n->basef = s->frame; n->final = s->frame - 1; n->dirty = 1;
        n->seat = s->seat; n->newest = s->frame - 1; n->host_frame = s->host_frame; n->drift = s->frame - s->host_frame; memset(n->hash, 0, sizeof n->hash); n->next_fix = n->clock + 30;
        for (int f = s->frame; f < s->frame + HISTORY; f++) memset(row(n, f), 0, sizeof(Row));
        n->livef = n->basef;
        n->live = n->base;
        n->filled = n->basef - 1;
        Row *before = row(n, s->frame - 1);
        memset(before, 0, sizeof *before);
        for (int p = 0; p < MAXP; p++) before->present |= (s->room.seat[p].on && !s->room.seat[p].cpu) << p;
        before->away = s->room.gone;
        if (n->resyncs < 0) n->resyncs = -n->resyncs;
        n->stalled = 0; n->ask_copy = n->asks > 0; // 0150: the rows of a request on its way may be inside the copy
        n->since = s->frame; // our frames start again here: the host puts them in order from here (in_order())

        n->status = NET_ON;
        return;
    }
    if (d->type != ROWS || n->status != NET_ON || size < (int)offsetof(Down, rows) + d->count * (int)sizeof(Row) || d->count > 64) return;
    if (d->first > n->final + 1) return; // a hole: the host sends it again
    int room_for = n->livef + 120 < n->basef + HISTORY - 60 ? n->livef + 120 : n->basef + HISTORY - 60; // 0150: joiner_tick() clears the row livef + 120 for reuse: one we keep must come before it
    for (int i = 0; i < d->count; i++) {
        int f = d->first + i;
        if (f <= n->final || f >= room_for) continue;
        Row *r = row(n, f), in = d->rows[i];
        if (f > d->final) { // not certain yet: keep our own buttons, and what we knew already
            for (int p = 0; p < MAXP; p++) if ((r->known & ~in.known) >> p & 1) { in.in[p] = r->in[p]; in.known |= 1 << p; }
            if (n->seat >= 0 && r->known >> n->seat & 1) in.in[n->seat] = r->in[n->seat];
        }
        *r = in;
        if (f > n->newest) n->newest = f;
    }
    int sure = d->final < d->first + d->count - 1 ? d->final : d->first + d->count - 1;
    if (sure >= room_for) sure = room_for - 1; // the rest comes again
    if (sure > n->final) n->final = sure;
    if (d->frame >= n->host_frame) { n->delay = d->delay > DELAY_MAX ? DELAY_MAX : d->delay; n->bars = d->bars; n->host_frame = d->frame; n->host_lead = d->lead; n->drift += ((n->livef + 2 - d->frame - d->lead) / 2.0f - n->drift) / 16; } // + 2: in step with the host. Without it we were a frame ahead, and saw the host's buttons a frame later than the host saw ours
    // Is our game still the same as the host's? If not, ask for a copy.
    if (d->hash_frame > 0 && d->hash_frame < n->basef && d->hash_frame > n->basef - HISTORY / 2 && n->hash[d->hash_frame & (HISTORY - 1)] &&
        n->hash[d->hash_frame & (HISTORY - 1)] != d->hash && n->resyncs >= 0) { n->resyncs = -(n->resyncs + 1); }
}

static void send_rows(Net *n, int f, int relay);
void net_receive(Net *n, int from, const void *data, int size) {
    uint32_t magic;
    if (size < 9) return;
    memcpy(&magic, data, 4);
    if (magic != MAGIC) return;
    if (n->hosting) { if (size == sizeof(Up)) { host_receive(n, from, data); if (n->server && n->livef > 0) send_rows(n, n->livef - 1, 1); } return; } // 0152: relay at once
    if (size < (int)offsetof(Down, rows)) return;
    if (((const Down *)data)->type == OLD) { n->status = NET_OLD; return; }
    if (((const Down *)data)->version == version()) joiner_receive(n, data, size);
}

static int send_every(const Net *n) { return humans(&n->live) > 4 ? 2 : 1; } // less often with many people, to keep the Wi-Fi free

static void own_buttons(Net *n, int f, int buttons) { // the frames up to f + delay that don't have them yet. A longer delay fills two at once, a shorter one skips a turn
    for (int k = n->filled + 1 > f ? n->filled + 1 : f; k <= f + n->delay; k++) {
        Row *r = row(n, k);
        if (k > n->final) { r->in[n->seat] = buttons; r->known |= 1 << n->seat; }
        n->own[k & (HISTORY - 1)] = buttons; // also when the room decided that frame already: see joiner_tick()
        n->filled = k;
    }
}
// 0152 (the connection for every game): on a server a button goes from a, in to the server, and out to b. The 85th percentile of a's age + b's age (each
// person's ages as they came, added in every way): finer than twice the worst one's, which jumps by 2 frames when the worst age goes from 2 to 3
static int pair_trip(const Net *n, int a, int b) {
    int c[63] = { 0 }, all = 0, sum = 0, v = 0;
    for (int i = 0; i < 32; i++) for (int j = 0; j < 32; j++) c[i + j] += n->peer[a].age[i] * n->peer[b].age[j];
    for (int i = 0; i < 63; i++) all += c[i];
    for (; v < 62 && (sum += c[v]) * 100LL < all * 85LL; v++) {}
    return v;
}
static void measure(Net *n, int f) { // how old are people's newest buttons, 85% of the time? Then everyone's delay
    int worst = 0, guests = 0, a = -1, b = -1, counted = 0; // a, b: the two slowest who count (pair_trip())
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        guests += q->used;
        if (!q->used || q->frame < 0) { n->bars |= 3u << p * 2; continue; }
        if (n->clock - q->heard > 30 || q->want_state) { if (n->clock - q->heard > 30) n->bars &= ~(3u << p * 2); continue; } // says nothing about the others' delay
        q->age[clampi(f - q->frame, 0, 31)]++;
        if (n->clock % 30 == 0) {
            int all = 0, sum = 0, v = 0;
            for (int i = 0; i < 32; i++) all += q->age[i];
            for (; v < 31 && (sum += q->age[v]) * 100 < all * 85; v++) {}
            q->slow = v; counted |= 1 << p; // (their ages count less below, after pair_trip())
            n->bars = (n->bars & ~(3u << p * 2)) | (uint32_t)(v < 6 ? 3 : v < 11 ? 2 : 1) << p * 2;
        }
        if (q->slow > worst) worst = q->slow;
        if (a < 0 || q->slow > n->peer[a].slow) { b = a; a = p; } else if (b < 0 || q->slow > n->peer[b].slow) b = p;
    }
    if (!n->server && n->clock % 30 == 0) { // 0150: the Miyoo running the room has bars too: from how old the rows its guests have are, there and back.
        int best = -1, any = 0, heard = 0;    // The best guest's: when the room's own Wi-Fi is bad, everyone's is slow; when only one guest's is, the others' are quick
        for (int p = first(n); p < MAXP; p++) {
            struct Peer *q = &n->peer[p];
            int all = 0, sum = 0, v = 0;
            if (!q->used) continue;
            any = 1;
            for (int i = 0; i < 32; i++) all += q->trip[i];
            for (; v < 31 && (sum += q->trip[v]) * 100 < all * 85; v++) {}
            for (int i = 0; i < 32; i++) q->trip[i] = q->trip[i] * 3 / 4;
            if (all && n->clock - q->heard <= 30 && !q->want_state) { heard++; if (best < 0 || v < best) best = v; }
        }
        if (heard == 1) best = -1; // 0150 (second audit): two Miyoos only: one slow guest can't tell whose Wi-Fi it is, so the room's own Miyoo keeps full bars (only the guest's drop)
        if (best >= 0 || !any || heard == 1) n->bars = (n->bars & ~3u) | (uint32_t)(best < 0 || best < 6 ? 3 : best < 11 ? 2 : 1); // in 2-frame steps: the way there and back is twice one guest's age
    }
    if (n->clock % 30) return;
    int trip = !n->server ? worst : a < 0 ? 0 : pair_trip(n, a, b < 0 ? a : b) - 1; // 2 people or more: the slowest two; one: as if two like them
    for (int p = first(n); p < MAXP; p++) for (int i = 0; i < 32 && counted >> p & 1; i++) n->peer[p].age[i] = n->peer[p].age[i] * 3 / 4; // the last 2 seconds count most
    // 0152 (the Ping Pong connection study, pongstudy.sh): on a Miyoo host a guest's buttons come one way, straight to the room. On a server they go in to the
    // server and out to the other Miyoos, so the delay covers both ways: twice the way in (counted in whole frames, rounded up, with up to a frame of the server's tick).
    // 0152 (the connection for every game, lagstudy.sh): in a game the delay covers the whole trip: worst on a Miyoo host, pair_trip() - 1 on a server (2 x worst - 2
    // before). One frame less (worst - 1 before) left the other people's buttons a guess for the last frame of the trip: 5 to 54 visible corrections a minute with
    // 2 to 4 people (LAN 27 to 78), now 0 to 1, for about one frame (17 ms) more on everyone's buttons, 1.4 on a server (decision 0152, "Connection").
    // The guest-to-guest way with 3 or more on a Miyoo host (in, then out again: twice as long) stays a guess: covering it cost 2 frames more (100 ms in all).
    // A game whose drawing hides the last frame by itself (GameDef.smooth: Ping Pong) keeps the frame under the trip: there the frame more showed nothing new.
    // Outside a game (the park map, menus) a correction of 3 frames is hardly visible: the delay stays 3 frames under the trip there, as before
    int smooth = in_game(&n->live) && n->live.game < game_count && games[n->live.game]->smooth; // Ping Pong's drawing hides the last frame: GameDef.smooth
    int want = clampi(in_game(&n->live) ? trip - smooth : (n->server ? worst * 2 - 2 : worst) - 3, 0, DELAY_MAX);
    if (want > n->delay) n->delay++;
    else if (want < n->delay - 1 || (!want && worst < 3)) n->delay -= n->delay > 0 && n->clock % 120 == 0;
    n->cut = clampi(worst - n->delay + 4, n->server || (n->patient && guests == 1) ? LATE_MAX : LATE, LATE_MAX);
}

// The rows to everyone (host_tick()), and on a server also right when someone's buttons arrive (relay, 0152): the others get them up to a frame sooner.
// A relay sends only rows, at most one packet per Miyoo per frame. 0152 (the connection for every game): with any number of people (it was only 4 or fewer):
// with 6 to 10 the timed packets go every 2 frames, and without the relay 32 to 51 corrections a minute were left, with it 3 to 7. Each Miyoo then gets about
// 85 packets a second, fewer than with 4 people (about 115)
static void send_rows(Net *n, int f, int relay) {
    int every = send_every(n);
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used || (relay && (q->want_state || q->relayed == n->clock))) continue;
        if (q->have >= 0 && q->have < f - 110 && q->steady > 20) q->want_state = 1; // too far behind to catch up with buttons alone. 0150: only once we hear them steadily again: after a stall their old packets come all at once, and told us they were behind when they weren't (a copy every few seconds on a hotspot)
        if (q->want_state) {
            if (n->clock - q->last_state < (q->away && !q->steady && n->clock - q->knock > 30 ? 120 : q->copying && q->since > 0 ? 60 : 30)) continue; // 0150: a copy on its way gets a second before the next: on a slow link the answer takes longer than half a second. Someone joining gets them as before
            static State s;
            memset(&s, 0, offsetof(State, room));
            s.magic = MAGIC; s.version = version(); s.type = STATE; s.seat = p; s.frame = n->basef; s.host_frame = f; s.room = n->base;
            s.since = (uint16_t)q->since; s.taken = q->raw_f;
            q->last_state = n->clock; q->have = n->basef - 1; n->copies++;
            if (!q->copying) { q->copying = 1; q->copy_f = n->basef; } // the first copy of these: any of them will do
            n->send(n->ctx, q->addr, &s, sizeof s);
            continue;
        }
        if (!relay && (n->clock + p) % every) continue;
        if (relay && n->filled < q->have + 1) continue; // 0152 (fixer): they have every row already: no empty packet
        if (relay) q->relayed = n->clock;
        Down d;
        fill_down(&d, ROWS, p);
        d.frame = f + 1; d.final = n->final; d.first = q->have + 1; d.lead = f + 1 - (q->frame + 1);
        if (d.first <= f + 120 - HISTORY) { q->want_state = 1; continue; } // 0150: those rows are gone (the row f + 120 reuses their place, see above): a copy of the game. Sending them gave the old copy they took on a stalling hotspot rows of zeros, and the game went apart
        d.delay = n->delay; d.bars = n->bars;
        if (!relay) q->flip = (q->flip + 1) & 3; // (a relay leaves the rhythm of the timed packets alone) 0150: when more rows are on their way than one packet holds, three packets of four go on where the one before stopped (a slow connection:
        if (q->flip && n->filled - d.first >= ROWS_MAX && q->chain >= d.first && q->chain < n->filled && q->chain - d.first < HISTORY / 2) d.first = q->chain + 1; // only ROWS_MAX rows each time they answer was too few, they fell behind and needed copies of the game)
        int count = n->filled - d.first + 1;
        if (count > ROWS_MAX) count = ROWS_MAX;
        if (count < 0) count = 0;
        d.count = count;
        for (int i = 0; i < count; i++) d.rows[i] = *row(n, d.first + i);
        if (!relay || d.first + count - 1 > q->chain) q->chain = d.first + count - 1;
        int h = (n->basef - 1) / 30 * 30;
        d.hash_frame = h; d.hash = n->hash[h & (HISTORY - 1)];
        n->send(n->ctx, q->addr, &d, offsetof(Down, rows) + count * sizeof(Row));
    }
}
static void host_tick(Net *n, int buttons) {
    int f = n->livef, here = !n->server, away = 0, guests = 0, quiet = 0; // a Park server isn't in a seat
    Row *r = row(n, f), *far = row(n, f + 120);
    memset(far, 0, sizeof *far); // rows are reused: clear the one that comes up next
    if (n->server) { int k = n->base.kick - 1; if (k >= 0 && k < MAXP && n->peer[k].used) net_order(n, ORDER_REMOVE | k); } // the boss removed someone: a Miyoo host's core.c does this, on a Park server we do
    measure(n, f);
    if (n->server) n->filled = f + n->delay; else own_buttons(n, f, f ? buttons : n->chr); // the server presses nothing
    for (int p = first(n); p < MAXP; p++) {
        struct Peer *q = &n->peer[p];
        if (!q->used) { r->known &= ~(1 << p); r->in[p] = 0; continue; }
        here |= 1 << p;
        int silent = n->clock - q->heard;
        q->steady = silent < 15 ? q->steady + (silent < 4) : 0;
        if (silent > DROP) q->away = 1;
        else if (q->steady > STEADY && !q->want_state && q->have > f - 60) q->away = 0;
        away |= q->away << p; guests++; quiet += silent > DROP * 3 / 4;
        if (!f || !(row(n, f - 1)->present >> p & 1)) { r->in[p] = q->chr; r->known |= 1 << p; q->joined = f; }
    }
    for (int p = first(n); p < MAXP; p++) { // 0148: a Miyoo that never comes back: a place on the park map silent for GHOST frames is freed (a puff of snow), they can join again.
        struct Peer *q = &n->peer[p];      // Not while it knocks to come back, and not when everyone is silent at once: that's our own Wi-Fi. On a break: after GHOST_BREAK
        if (q->used && n->clock - q->heard > (n->live.seat[p].brk ? GHOST_BREAK : GHOST) && n->clock - q->knock > DROP && parked(&n->live, p) && !(guests > 1 && quiet == guests)) { q->used = 0; here &= ~(1 << p); away &= ~(1 << p); r->known &= ~(1 << p); r->in[p] = 0; }
    }
    r->present = here; r->away = away; r->lag = n->delay; // Match.lag: the buttons in this row were pressed this many frames ago
    r->order = n->order | (n->mine || (guests > 1 && quiet == guests) ? ORDER_MINE : 0); // everyone silent at once: it's us
    n->order = n->mine = 0;
    n->newest = f;
    while (n->final < f) { // which frames are certain?
        Row *o = row(n, n->final + 1);
        int missing = 0;
        unqueue(n, n->final + 1);
        for (int p = first(n); p < MAXP; p++) if ((o->present & ~o->known) >> p & 1 && n->peer[p].used && n->clock - n->peer[p].heard < 30) missing = 1;
        if (missing && f - (n->final + 1) < n->cut) break;
        Row g = guess(n, n->final + 1);
        for (int p = first(n); p < MAXP; p++) if ((o->present & ~o->known) >> p & 1 && (!n->peer[p].used || n->clock - n->peer[p].heard >= 30)) g.in[p] = 0;
        memcpy(o->in, g.in, sizeof o->in);
        o->known = o->present;
        n->final++;
    }
    for (int k = f + 1; k <= n->filled; k++) { row(n, k)->present = here; row(n, k)->away = away; row(n, k)->lag = n->delay; } // our buttons for later go along; who is here and the delay may still change
    advance(n, f + 1);
    send_rows(n, f, 0);
}

static void keep_key(Net *n, int buttons, int writes) { // 0150: outside a running game a change of the buttons that no frame takes now (this Miyoo stands still, or lost the room for a moment) waits its turn
    if (buttons > GAME_KEYS) return;
    if ((!writes || n->keys_qn) && n->seat >= 0 && taps(&n->live, n->seat) && buttons != n->keys_was) { // after the ones waiting
        if (!n->keys_qn) { n->keys_screen = screen_of(&n->live, n->seat); n->keys_certain = screen_of(&n->base, n->seat); }
        if (n->keys_qn == TAPS) n->keys_qn--;
        n->keys_q[n->keys_qn++] = buttons;
    }
    n->keys_was = buttons;
}
static void joiner_tick(Net *n, int buttons) {
    Up u;
    if (n->status == NET_JOINING) {
        if (n->clock % 12 == 0) { fill_up(n, &u, HELLO); n->send(n->ctx, 0, &u, sizeof u); }
        if (n->clock - n->heard > 600) n->status = NET_LOST;
        return;
    }
    int silent = n->clock - n->heard;
    n->steady = silent < 15 ? n->steady + (silent < 4) : 0;
    if (silent > DROP) n->lost = 1; else if (n->steady > STEADY) n->lost = 0;
    if (n->lost && !n->steady) { // keep knocking, for as long as it takes
        keep_key(n, buttons, 0);
        if (n->clock % 12 == 0) { fill_up(n, &u, HELLO); u.count = 1; n->send(n->ctx, 0, &u, sizeof u); }
        return;
    }
    int steps = 1;
    if (n->drift > 10 || n->drift < -10) { steps = n->drift > 0 ? 0 : 6; n->drift += steps ? 5 : -1; n->next_fix = n->clock + 30; }
    else if (n->clock > n->next_fix && (n->drift > 0.8f || n->drift < -0.8f)) { steps = n->drift > 0 ? 0 : 2; n->drift += steps - 1; n->next_fix = n->clock + 12; }
    n->stalled = n->livef + steps > n->final + AHEAD;
    if (n->stalled) steps = 0;
    if (buttons <= GAME_KEYS) { // 0150: outside a running game, taps while this Miyoo stands still (it heard nothing for a while) go out when it goes on, in order, instead of never
        int writes = steps && n->filled < n->livef + steps - 1 + n->delay; // own_buttons() puts them in a frame now (not when the delay just got shorter: it skips a turn)
        keep_key(n, buttons, writes);
        // The screen changed since they waited: they were for the one before (0150). 0152 (fixer): what we show is partly a guess. After a copy of the game the room may still
        // hold taps of ours that came late (in_order()) and our copy doesn't have them yet: our guess then showed the next how-to for a moment (two A's in a row on the results),
        // and the taps waiting here were dropped for good. So only the certain game drops them: when its screen is neither the one they were pressed on nor the certain one then.
        // While the guess shows another screen than both, they wait (we send the buttons we sent last): sent now, they could land on the next how-to and skip it
        int hold = 0;
        if (n->keys_qn && n->final >= n->basef) advance(n, n->livef); // the rows that came since the last frame first: after a stall the first tap waiting went out before we saw the next how-to
        if (n->keys_qn) {
            int shown = screen_of(&n->live, n->seat), sure = screen_of(&n->base, n->seat);
            if (sure != n->keys_screen && sure != n->keys_certain) n->keys_qn = 0;
            else hold = shown != n->keys_screen && shown != sure;
        }
        if (writes && n->keys_qn) { if (hold) buttons = n->own[n->filled & (HISTORY - 1)]; else { buttons = n->keys_q[0]; memmove(n->keys_q, n->keys_q + 1, --n->keys_qn * sizeof *n->keys_q); } } // one change a frame, the newest last
    }
    for (int i = 0; i < steps; i++) {
        own_buttons(n, n->livef + i, buttons);
        memset(row(n, n->livef + i + 120), 0, sizeof(Row));
    }
    advance(n, n->livef + steps);
    if (n->clock % send_every(n)) return;
    fill_up(n, &u, INPUT);
    u.frame = n->filled; u.delay = clampi(n->filled - (n->livef - 1), 0, DELAY_MAX); u.have = n->resyncs < 0 ? -2 : n->final; u.since = n->since;
    int count = u.frame - n->final, most = sizeof u.in / sizeof u.in[0];
    if (n->seat >= 0 && taps(&n->live, n->seat)) count = most; // 0150: outside a running game also the frames the room decided already (it guessed ours): the room still takes a tap in them, a moment later
    u.count = clampi(count, 0, u.frame + 1 < most ? u.frame + 1 : most);
    for (int i = 0; i < u.count; i++) u.in[i] = n->own[(u.frame - u.count + 1 + i) & (HISTORY - 1)];
    n->send(n->ctx, 0, &u, sizeof u);
}

void net_ask(Net *n, int value) {
    if (value <= GAME_KEYS || value > 0xFFFF || n->seat < 0) return; // a game's buttons go as they are; the Park server has no seat
    if (n->asks == ASKS) n->asks--; // never happens: a person presses less than one request a frame. The newest wins
    n->ask[n->asks++] = value;
}
int net_asking(const Net *n, int value) { for (int i = 0; i < n->asks; i++) if (!value || n->ask[i] == value) return 1; return 0; }
int net_asked(const Net *n) { return n->asks ? n->ask[n->asks - 1] : 0; }
static int took(const Net *n) { // the room acted on the first request, the same on every Miyoo
    int v = n->ask[0], f = n->ask_from > n->final - 60 ? n->ask_from : n->final - 60, wish = v >= BTN_WISH && !IS_CMD(v); // a certain row moves on by 35 at most at once; older rows may be cleared for reuse
    if (n->ask_copy && n->base.last[n->seat] == v && (v != n->ask_last || n->basef > n->ask_from)) return 1; // a copy of the whole game came instead of the rows: the room's last buttons from us say it.
                                                                                                            // The same request as the one before: only a copy made after our first frame of this one, or it is the one before's
    if (n->ask_copy && wish && n->base.seat[n->seat].wish == (v == NO_WISH ? 0 : ((v & 31) | (v & 32 ? ENDLESS : 0)) + 1)) return 1; // ... or the wish it has (the room forgets a wish's buttons)
    for (; f <= n->final; f++) if (row((Net *)n, f)->in[n->seat] == v && (wish || row((Net *)n, f - 1)->in[n->seat] != v)) return 1; // a certain row has it newly (a wish counts on every frame)
    return 0;
}
static int let_go(const Net *n) { // the same request again: only once a certain row has our seat without it, or the room would see no change (Room.last)
    int f = n->ask_last_f + 1 > n->final - 60 ? n->ask_last_f + 1 : n->final - 60;
    if (n->ask_copy) { // a copy of the whole game came: the rows before it were cleared, so only the copy (Room.last) and the rows after it say whether the room saw it let go
        if (n->base.last[n->seat] != n->ask_last) return 1;
        if (f < n->basef) f = n->basef;
    }
    for (; f <= n->final; f++) if (row((Net *)n, f)->in[n->seat] != n->ask_last) return 1;
    return 0;
}
static int asking(Net *n, int buttons) { // what this Miyoo sends now
    if (n->seat < 0 || n->status != NET_ON) n->asks = n->ask_for = n->ask_gap = n->ask_last = 0;
    if (n->asks && n->ask_for > 0 && (took(n) || n->ask_for >= ASK_MAX)) { // done: the next
        n->ask_last = n->ask[0]; n->ask_last_f = n->filled;
        memmove(n->ask, n->ask + 1, --n->asks * sizeof *n->ask);
        n->ask_for = n->ask_copy = 0; n->ask_gap = 2;
    }
    if (n->ask_gap) { n->ask_gap--; return buttons; }
    if (!n->asks) return buttons;
    int cut_off = !n->hosting && (n->lost || n->stalled); // nothing goes out now: the time isn't counted, so a request made just before a long cut still gets there (ASK_MAX bounds only a room that hears us)
    if (n->ask_for <= 0 && n->ask[0] == n->ask_last && !let_go(n)) { if (cut_off || --n->ask_for > -ASK_MAX) return buttons; } // ask_for counts the wait below 0
    if (n->ask_for < 0) n->ask_for = 0;
    if (!n->ask_for) n->ask_from = n->filled + 1; // the first frame that gets it
    if (!cut_off || !n->ask_for) n->ask_for++;
    return n->ask[0];
}

void net_tick(Net *n, int buttons) {
    n->clock++;
    buttons = asking(n, buttons);
    if (n->hosting) host_tick(n, buttons);
    else if (n->status == NET_JOINING || n->status == NET_ON) joiner_tick(n, buttons);
}
