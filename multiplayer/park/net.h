// The connection. Everyone sends their buttons to the host, the host sends everyone's buttons to all. Each Miyoo plays on
// without waiting, guesses that others keep holding the same buttons, and replays the last frames when a guess was wrong.
// The host measures how old everyone's buttons are, and picks the delay. It decides what counts: in a game buttons more than LATE frames late are dropped, so a hiccup never holds up the others.
// Outside a running game (the park map, menus, results) a late button is never dropped: it goes into the next frames, in order (0150).
// Silent for DROP frames: the host marks them "away" in the rows and the room pauses. Their seat stays theirs until they leave or the host removes them.
#pragma once
#include "room.h"

#define HISTORY 256
#define LATE 9        // frames the host waits for someone's buttons (0.15 s); up to LATE_MAX if a connection is always that slow
#define LATE_MAX 18
// Far away with two people (patient) it's always LATE_MAX: a phone's hotspot often stops for a moment, and a lost press is worse than a jump.
// On a Park server (net_host_server) always, however many people: the server hears everyone sooner, so it can wait longer (0147)
#define DELAY_MAX LAG_MAX // 6: a slow connection: buttons count up to this many frames later, for everyone the same, and are sent at once. So they arrive in time
#define AHEAD 45      // frames a joiner plays on without hearing from the host
#define DROP 120      // frames without a word before everyone waits for them (decision 0127)
#define STEADY 30     // frames of packets before someone is back
#define ASKS 8        // requests waiting (net_ask)
#define TAPS 48       // 0150: buttons that came too late outside a running game, waiting for a frame (Peer.q)
#define RAW 128       // 0150: frames of someone's buttons kept to put them in order (Peer.pend)
#define GAP 30        // frames the host waits for a missing frame of someone's buttons (an older packet still on its way) before it goes on without it
#define ASK_MAX 600   // frames a request is sent at most (10 s), counted only while it can go out: a Miyoo that lost the room still gets it there when it is back
enum { NET_OFF, NET_JOINING, NET_ON, NET_CLOSED, NET_LOST, NET_FULL, NET_OLD, NET_OUT };
typedef void (*SendTo)(void *ctx, int to, const void *data, int n); // to: an address number; joiners only use 0, the host

typedef struct {
    int hosting, status, seat, chr;
    SendTo send;
    void *ctx;
    Room base, live;                    // base: every button is certain. live: the newest frame, partly guessed
    int basef, livef, final, dirty;     // the next frame of each; rows up to final are certain
    Row rows[HISTORY], used[HISTORY];
    uint16_t own[HISTORY];              // joiner: our own buttons by frame, also for frames the host decided without them (0150)
    int clock, heard;                   // ticks since the start, and when the host last spoke
    int host_frame, newest;             // joiner: the host's frame
    float drift;                        // how many frames too early we are
    int delay, cut, filled;             // now; the host's LATE; the last frame that has our own buttons
    uint32_t bars;                      // everyone's connection, 2 bits a seat: 3 good, 2 fair, 1 bad, 0 silent
    uint32_t id;                        // this device's own number: with it they get their seat back from any address
    int lost, steady;                   // joiner: the host is silent, we keep trying; frames of packets in a row
    int later;                          // joiner: the room is full of people and CPUs that play the game that is on: "Joining after this game..." (0148)
    int patient;                        // host: see LATE_MAX. Set it after net_host()
    int server;                         // host: a Park server (0147). It has no seat of its own (seat -1): seat 0 is a person like any other, or empty
    int copies, differ;                 // host: copies of the whole game sent (STATE: when someone arrives, comes back, or every 2 s to someone silent),
                                        // and how often someone's game differed from ours (should be 0: more means a Miyoo computes something differently)
    int order, mine;                    // host: what net_order() wants; the silence was our own connection's fault
    uint32_t out[16]; int outs;         // host: who was removed. They may come back, but not by themselves
    int host_lead, next_fix, stalled, resyncs, rollbacks, replayed, deepest, late, carried; // carried: host, requests that came too late and went into the next frame (0150)
    struct Peer { int used, addr, chr, heard, frame, have, since, want_state, last_state, joined, slow, away, steady, doubt, knock, raw, raw_f, qn, q_f, q_last, q_at, q_screen, gap, chain, flip, copy_f, copying, relayed, pend_f[RAW]; uint32_t id; uint16_t age[32], trip[32], q[TAPS], q_was[TAPS], pend[RAW]; } peer[MAXP]; // host only, by seat.
                                        // raw, raw_f: their newest frame heard so far, late or not, and its buttons (0150: a request that comes too late is carried, see host_receive())
                                        // trip: how long our rows take to reach them and their answer to come back, for our own bars (0150).
                                        // q, qn: outside a running game, their buttons that came too late, in order (with the buttons before each), for the next frames that become certain (0150, unqueue()).
                                        // q_screen: the screen they saw when they pressed the first of them (net.c screen_of()). When it changed since, they are dropped (Adam, 0150): a tap on the results never skips the next how-to.
                                        // q_f: their newest frame that went that way (its row never takes their buttons directly); q_last: the last one put in a row.
                                        // pend, pend_f: their frames as they came (by frame % RAW), for in_order(); gap: since when one is missing (clock + 1); since: see Up.since.
                                        // chain: the last row the packet before sent them; flip: when more rows wait than one packet holds, three packets of four go on from there (host_tick()). copy_f: the frame of the first copy sent them since they need one (copying:
                                        // a copy is on its way, in_order() waits; State.taken tells them which of their frames we took). relayed: the clock of the last relay (server, 0152: send_rows())
    uint32_t hash[HISTORY];             // host: the state before each frame, to notice if someone's game differs
    int32_t screen[HISTORY]; uint16_t screen_map[HISTORY]; // host: the room's screen before each certain frame (run and phase), and who was on the park map: where a late tap was pressed (0150, in_order())
    int ask[ASKS], asks, ask_from, ask_for, ask_gap, ask_copy; // requests (net_ask) in order; the first frame the first went in; frames it has been sent (below 0: waited); frames of plain
                                        // buttons before the next; a copy of the whole game (STATE) came while it was on its way
    int ask_last, ask_last_f;           // the request before, and our last frame then: the same again waits until the room has seen it let go
    int since;                          // joiner: the frame of the last copy of the game we took: our own frames start there (0150)
    int keys_was, keys_q[TAPS], keys_qn, keys_base, keys_screen, keys_certain; // joiner (0150): the buttons last frame; changes no frame took (it stood still or lost the room) outside a running game, sent in order when it goes on. keys_base: our buttons as the host has them when our frames start again (a copy).
                                        // keys_screen: what we saw when the first of them waited, keys_certain: the certain game's screen then. When both changed since, they are dropped (like Peer.q_screen)
} Net;

void net_host(Net *n, SendTo send, void *ctx, int chr, int game, uint32_t seed);
// The Park server (0147): a host that is nobody. Its seat is -1, it presses nothing, all 10 seats are for people and CPUs.
// It removes whom the boss removes by itself (Room.kick), and always waits LATE_MAX for late buttons. The rooms it makes have Room.server set
void net_host_server(Net *n, SendTo send, void *ctx, int game, uint32_t seed);
uint32_t net_version(void);             // the number both sides must have: the Park server's WELCOME carries it, so a Miyoo can say "update" before it joins
void net_join(Net *n, SendTo send, void *ctx, int chr, uint32_t id); // id: any number, always the same on one device
void net_receive(Net *n, int from, const void *data, int size);
void net_tick(Net *n, int buttons);     // once per frame of the screen
void net_leave(Net *n);
void net_order(Net *n, int order);     // the host decides something, see ORDER_ in room.h
// A request to the room (0150): BTN_PAUSE, BTN_GO, BTN_TAB, a wish, a command (BTN_CMD ...): anything that isn't a game's button. It is sent instead of the buttons
// until a certain row (one the host decided) has it, newly, in this Miyoo's seat, however late the host drops buttons on a bad connection. Then the next one, after 2 frames
// of the plain buttons (so the same request twice is two). Requests never count twice: the room only acts on a change (Room.last)
void net_ask(Net *n, int value);
int net_asking(const Net *n, int value); // value is still on its way (0: any request)
int net_asked(const Net *n);             // the newest request still on its way, 0: none
