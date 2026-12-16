#!/bin/sh
# Copies build/card/ChristmasPark to both Miyoos. It opens from the GBA game (Emu/GBA/launch.sh), like on an old gift card.
# The old layout only (Roms/GBA): a Miyoo the kit has moved to the Games entry (Roms/ChristmasPark) is refused: use deploy.sh.
# One Miyoo after the other, compressed, into a folder of its own first: only a complete copy replaces the old one
# (two at once over slow Wi-Fi ran out of time and could have left half a game on the card).
cd "$(dirname "$0")/../build/card" || exit 1
# Saves are never in it (0156): who.txt and its .scores and .settings stay as they are on each Miyoo (cp only replaces the files it brings)
! ls ChristmasPark | grep -qi '^who\.txt' || { echo "build/card/ChristmasPark has a who.txt in it: never copied over a Miyoo's saves"; exit 1; }
echo "built:   $(md5 -q ChristmasPark/park_libretro.so)"
for i in 1 2; do
    COPYFILE_DISABLE=1 tar cf - ChristmasPark | gzip -1 | T=500 ../../device/m $i 'cd /mnt/SDCARD && [ ! -d Roms/ChristmasPark ] || { cat > /dev/null; echo "Miyoo '$i' has the Games entry (Roms/ChristmasPark): refused, use deploy.sh (the kit)"; exit 1; }
        rm -rf /mnt/SDCARD/.park_new && mkdir /mnt/SDCARD/.park_new &&
        gunzip | tar xf - -C /mnt/SDCARD/.park_new && cp -r /mnt/SDCARD/.park_new/ChristmasPark/. /mnt/SDCARD/ChristmasPark/ &&
        rm -rf /mnt/SDCARD/.park_new && sync && echo "Miyoo '$i': $(md5sum /mnt/SDCARD/ChristmasPark/park_libretro.so | cut -d" " -f1)"' || echo "Miyoo $i: copy FAILED"
done
