#!/bin/sh
# pongstudy.sh: the Ping Pong connection study (decision 0152). Two simulated Miyoos play 1 v 1 Ping Pong over Direct-like and Server-like links,
# each played by the game's own CPU reading its own screen; prints a table (see pongstudy.c). About 10 s.
# STUDY_SECONDS per run (4 runs each, default 150), STUDY_ONLY=dsnfhH picks the links. NETC=path uses another net.c (to compare with an older one).
cd "$(dirname "$0")" && mkdir -p build/pongstudy/inc/games
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
echo "DEF(game_pingpong)" > build/pongstudy/inc/games/list.h && sed 's|"games/list.h"|LIST|' room.c > build/pongstudy/room.c
clang -std=gnu11 -O2 -w -DPONG_STUDY -I. "-DLIST=\"build/pongstudy/inc/games/list.h\"" \
    -o build/pongstudy/test test.c build/pongstudy/room.c gfx.c "${NETC:-net.c}" games/pingpong.c build/assets.o -lm || exit 1
build/pongstudy/test pongstudy
