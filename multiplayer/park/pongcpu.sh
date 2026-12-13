#!/bin/sh
# pongcpu.sh: Ping Pong's CPU strength (decision 0152), see pongcpu.c. A few seconds.
cd "$(dirname "$0")" && mkdir -p build/pongcpu/games
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
echo "DEF(game_pingpong)" > build/pongcpu/games/list.h && sed 's|"games/list.h"|LIST|' room.c > build/pongcpu/room.c
clang -std=gnu11 -O2 -w -I. "-DLIST=\"build/pongcpu/games/list.h\"" ${PP:+"-DPP=\"$PP\""} -o build/pongcpu/test pongcpu.c build/pongcpu/room.c gfx.c build/assets.o || exit 1
build/pongcpu/test "$@"
