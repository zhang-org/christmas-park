#!/bin/sh
# volleystudy.sh: Snow Volleyball with CPUs and person bots (decision 0152), see volleystudy.c (SWITCH=1 a late crosshair switch, DRILL=1 the spike drill). VP=path compares another volley.c (V26=1 for version 26's controls).
cd "$(dirname "$0")" && mkdir -p build/volleystudy/games
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
echo "DEF(game_volley)" > build/volleystudy/games/list.h && sed 's|"games/list.h"|LIST|' room.c > build/volleystudy/room.c
clang -std=gnu11 -O2 -w -I. "-DLIST=\"build/volleystudy/games/list.h\"" ${VP:+"-DVP=\"$VP\""} ${V26:+-DV26} -o build/volleystudy/test volleystudy.c build/volleystudy/room.c gfx.c build/assets.o || exit 1
build/volleystudy/test "$@"
