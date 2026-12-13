#!/bin/sh
# lagstudy.sh: the connection study for every game (decision 0152, "the connection for every game"). Simulated Miyoos play every game over Direct, Server
# and hotspot links; prints a line a game per case (see lagstudy.c). CASES="D2 D4 S2 S4 S6 H2 HS" (the default; D: Direct, S: Server, H2: Direct with a
# guest on a hotspot, HS: Server with one on a hotspot; the number is the people, 2 to 10). A case may start with one more letter: L for everyone on one
# Wi-Fi (LAN or Nearby: LD2, LD4), F for the last person far away (FD3, FS4), P for pongstudy.sh's legs (PD2, PS2), A for Adam and Charly (0154: AS2, AD2; the
# first person 10 + up to 4 ms a leg, by the server in Virginia, everyone else 35 + up to 12 ms, in California). Other cases are refused.
# GAMES="Ping Pong,Snow Fort" picks games, SECS per run (default 60), SEEDS runs (3).
# NETC=path uses another net.c (to compare with an older one). Several minutes for everything.
cd "$(dirname "$0")" && mkdir -p build/lagstudy
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
clang -std=gnu11 -O2 -w -DLAG_STUDY -I. -o build/lagstudy/test test.c room.c gfx.c "${NETC:-net.c}" games/*.c build/assets.o -lm || exit 1
build/lagstudy/test lagstudy
