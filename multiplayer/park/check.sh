#!/bin/sh
# check.sh NAME: tests games/NAME.c alone and puts pictures in build/NAME/*.png. check.sh net: tests the connection.
# check.sh net and hotspot play clock pingpong hockey volley: volley last, the stories use the first three by number (0152 fixer: Volleyball is in the chaos rounds and Party Mode too).
# check.sh hotspot: only the bad-hotspot stories of 0150 (HOT="delay jitter loss% stall_every stall_ms" changes the link). check.sh lagtest: measures what people feel Far away when each Miyoo has its own connection, and with a server (decision 0147). Prints a table, about a minute.
# check.sh saves: the save files (decisions 0153, 0156): old versions from fixtures/saves load with nothing lost (test.c saves_test and savecheck.c,
# which opens them the way the game does), and updates never carry or replace saves (card-leave-out.txt, build.sh, device/deploy.sh).
# check.sh miyoo: the Miyoo tools (decision 0162): tools/miyoo/pack.txt against miyoo-kit's rules, with the copy of the kit's
# check in tools/miyoo/kit-lint. A pack.txt that breaks them fails; a check that can't run only warns (a kit bug never blocks a release).
# Then the wrappers (make-card.sh, reset-miyoo.sh, setup-card.sh, device/deploy.sh) with a pretend kit: tools/miyoo/test_wrappers.sh.
# Needs the assets (make_assets.py). Fast: a few seconds.
cd "$(dirname "$0")" && { [ ! -d "build/$1" ] || chmod -R u+w "build/$1"; } && rm -rf "build/$1" && mkdir -p build/$1 # (chmod: the saves check makes a folder read-only)
if [ "$1" = miyoo ]; then
    sh ../../tools/miyoo/kit-lint/lint.sh ../../tools/miyoo/pack.txt; r=$?
    [ $r != 1 ] || { echo "tools/miyoo/pack.txt breaks miyoo-kit's rules (above): fix it, or change the kit's rules first"; exit 1; }
    [ $r = 0 ] || echo "WARNING: the kit's pack check couldn't run (exit $r), so tools/miyoo/pack.txt is unchecked. Copy it again from the kit: kit pack vendor-lint tools/miyoo/kit-lint"
    sh ../../tools/miyoo/test_wrappers.sh || exit 1
    echo "all Miyoo tool checks passed"; exit 0
fi
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
g=$1; [ "$g" = net ] || [ "$g" = hotspot ] && g="clock pingpong hockey volley"; [ "$g" = lagtest ] && g="hockey volley pingpong"; [ "$g" = saves ] && g="clock pingpong relay"
mkdir -p build/$1/inc/games && for k in $g; do echo "DEF(game_$k)"; done > build/$1/inc/games/list.h && sed 's|"games/list.h"|LIST|' room.c > build/$1/room.c
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-missing-field-initializers -I. "-DLIST=\"build/$1/inc/games/list.h\"" \
    -o build/$1/test test.c build/$1/room.c gfx.c net.c $(printf 'games/%s.c ' $g) build/assets.o || exit 1
[ "$1" = net ] && { build/net/test net; exit; }
[ "$1" = lagtest ] && { build/lagtest/test lagtest; exit; }
[ "$1" = hotspot ] && { build/hotspot/test hotspot; exit; }
if [ "$1" = saves ]; then
    build/saves/test saves fixtures/saves/v1 || exit 1
    clang -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -I. -I../core -o build/saves/savecheck savecheck.c link.c net.c room.c gfx.c games/*.c build/assets.o assets/sounds.c assets/sounds.S || exit 1
    build/saves/savecheck fixtures/saves/v1 build/saves/core || exit 1
    grep -Ev '^(#|[[:space:]]*$)' ../../tools/miyoo/card-leave-out.txt | tr -d '\r' > build/saves/out
    left=$(printf 'ChristmasPark/who.txt\nChristmasPark/who.txt.scores\nChristmasPark/who.txt.settings\nChristmasPark/who.txt.scores.v1.bak\nChristmasPark/WHO.TXT.new\nChristmasPark/who.txt.scores.up\nSaves/CurrentProfile/christmas_park_wifi/networks\nSaves/CurrentProfile/christmas_park_wifi/version\nSaves/CurrentProfile/saves/mGBA/christmas_park.srm\nSaves/CurrentProfile/saves/mGBA/christmas_park.notes\n' | grep -Evi -f build/saves/out)
    [ -z "$left" ] || { echo "make-card would copy these saves onto a card: $left"; exit 1; }
    kept=$(printf 'ChristmasPark/park_libretro.so\nChristmasPark/park.sh\nChristmasPark/far.cfg\nChristmasPark/wifi.sh\n' | grep -Evi -f build/saves/out | wc -l | tr -d ' ')
    [ "$kept" = 4 ] || { echo "card-leave-out.txt leaves the game's own files out"; exit 1; }
    ! grep -q 'who\.txt' build.sh || { echo "build.sh must never put a who.txt in the build"; exit 1; }
    grep -q "who" device/deploy.sh && grep -q 'who\.txt' ../../tools/miyoo/make-card.sh && grep -q 'who\\.txt' ../../tools/miyoo/make-card.ps1 || { echo "deploy.sh and make-card must refuse a folder with saves"; exit 1; }
    echo "  ok: saves never go on a card or over a Miyoo's own (card-leave-out.txt, build.sh, deploy.sh, make-card)"
    echo "all save checks passed"; exit 0
fi
build/$1/test 1 build/$1 || exit 1
cd build/$1 && for f in *.ppm; do ffmpeg -v error -y -i $f -vf scale=480:-1:flags=neighbor ${f%.ppm}.png; done
ffmpeg -v error -y -pattern_type glob -i '*p-[0-9]*.ppm' -vf "scale=480:-1:flags=neighbor,tile=3x4:padding=6" -frames:v 1 sheet.png
ffmpeg -v error -y -pattern_type glob -i '*p-[fhr]*.ppm' -vf "scale=480:-1:flags=neighbor,tile=3x2:padding=6" -frames:v 1 cards.png
rm -f *.ppm; ls sheet.png cards.png
