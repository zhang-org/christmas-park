#!/bin/sh
# Copies build/card/ChristmasPark to both Miyoos with miyoo-kit's "kit ssh update" (decision 0162). It opens from the
# Christmas Park game (Emu/ChristmasPark, which runs Emu/GBA/launch.sh), like on a gift card. One Miyoo after the other.
# The kit first checks which Miyoo answers and backs up the game's saves, then puts each changed file in under a new
# name and renames it (park.sh last), checks every byte and writes a receipt: a cut connection never leaves half a game.
# MIYOO1 and MIYOO2 are their addresses (as in device/m). MIYOO1_NAME and MIYOO2_NAME: each one's name on the kit's family
# list, or gift (the default). Options (like --dry-run) go to the kit. The kit is at $MIYOO_KIT, or ../miyoo-kit next to
# this repo. deploy-legacy.sh, the old script, is kept for one release.
cd "$(dirname "$0")/../build/card" || exit 1
# Saves are never in it (0156): who.txt and its .scores and .settings stay as they are on each Miyoo (the kit never copies a save)
! ls ChristmasPark | grep -qi '^who\.txt' || { echo "build/card/ChristmasPark has a who.txt in it: never copied over a Miyoo's saves"; exit 1; }
KW_REPO="$(cd ../../../.. && pwd)"
. "$KW_REPO/tools/miyoo/kit-wrap.sh"
kw_find_kit multiplayer/park/device/deploy-legacy.sh
kw_packs "" ""
echo "built:   $(kw_md5 ChristmasPark/park_libretro.so)"
for i in 1 2; do
    if [ $i = 1 ]; then h=${MIYOO1:-172.20.10.3}; n=${MIYOO1_NAME:-gift}; else h=${MIYOO2:-172.20.10.2}; n=${MIYOO2_NAME:-gift}; fi
    echo "Miyoo $i ($h):"
    if sh "$KIT" ssh update "$h" christmas-park --name "$n" "$@"; then echo "Miyoo $i: done"; else echo "Miyoo $i: copy FAILED"; fi
done
