# kit-wrap.sh: what the Miyoo tool wrappers share (decision 0162): find miyoo-kit, and write the packs list it reads for
# this run. Sourced by make-card.sh, reset-miyoo.sh, setup-card.sh and multiplayer/park/device/deploy.sh; never run.
# Needs KW_REPO (this repo's top folder). Plain sh: the Mac, and Git Bash on Windows.
#
# The kit:        $MIYOO_KIT, else ../miyoo-kit next to this repo.
# The packs list: the kit reads where each game is from a packs list (its packs.example.txt says how). For this run it
#                 gets Christmas Park's lines for THIS checkout (tools/miyoo/pack.txt, and the ROM and multiplayer build
#                 given, else the ones built here), plus any other game's lines from ~/.config/miyoo-kit/packs.txt (or
#                 $KIT_PACKS), so a reset still knows every game on a Miyoo.

kw_die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
kw_md5() { md5 -q "$1" 2>/dev/null || md5sum < "$1" | cut -d' ' -f1; }

# kw_find_kit LEGACY: sets KIT to the kit's command, or stops (having changed nothing) and says how to get it.
# KW_LEGACY (the .ps1 wrappers set it) names the old script to use instead of LEGACY.
kw_find_kit() {
  kw_k="${MIYOO_KIT:-$(dirname "$KW_REPO")/miyoo-kit}"
  if [ ! -f "$kw_k/kit" ]; then
    { echo "ERROR: this script now runs miyoo-kit (decision 0162), and it isn't at '$kw_k'. Nothing was changed."
      echo "  Get it once, next to this repo (it is private: ask Adam for access):"
      echo "    git clone https://github.com/zhang-org/miyoo-kit.git \"$(dirname "$KW_REPO")/miyoo-kit\""
      echo "  or set MIYOO_KIT to the folder it is in. Until then the old script still works: ${KW_LEGACY:-$1}"
    } >&2
    exit 1
  fi
  KIT="$(cd "$kw_k" && pwd)/kit"
}

# kw_packs ROM MULTI: writes this run's packs list and exports KIT_PACKS. ROM and MULTI may be empty: then the ones built
# in this repo (gba/christmas_park.gba, multiplayer/park/build/card/ChristmasPark). Given ones are copied to a temporary
# folder first, because a packs list can't hold names with spaces.
kw_packs() {
  kw_rom=gba/christmas_park.gba; kw_multi=multiplayer/park/build/card/ChristmasPark
  KW_T="$(mktemp -d)" && [ -d "$KW_T" ] || kw_die "no temporary folder."
  trap 'rm -rf "$KW_T"' EXIT
  case "$KW_T" in *[[:space:]]*) kw_die "the temporary folder '$KW_T' has a space in its name." ;; esac
  if [ -n "$1" ]; then
    [ -f "$1" ] || kw_die "ROM file '$1' not found."
    cp "$1" "$KW_T/christmas_park.gba" || kw_die "could not read '$1'."; kw_rom="$KW_T/christmas_park.gba"
  fi
  if [ -n "$2" ]; then
    [ -f "$2/park_libretro.so" ] && [ -f "$2/park.sh" ] || kw_die "'$2' is not the multiplayer build (multiplayer/park/build.sh makes it)."
    [ -z "$(ls "$2" | grep -i '^who\.txt')" ] || kw_die "'$2' has a Miyoo's saves in it (who.txt): use the build folder (multiplayer/park/build.sh makes it), never a Miyoo's ChristmasPark folder."
    mkdir "$KW_T/ChristmasPark" && cp "$2"/* "$KW_T/ChristmasPark/" || kw_die "could not read '$2'."; kw_multi="$KW_T/ChristmasPark"
  fi
  case "$kw_multi" in /*) kw_d="$kw_multi" ;; *) kw_d="$KW_REPO/$kw_multi" ;; esac
  [ ! -d "$kw_d" ] || [ -f "$kw_d/christmas_park.png" ] || kw_die "the multiplayer build '$kw_d' is older than the Games entry (no christmas_park.png): run multiplayer/park/build.sh again."
  kw_list="${KIT_PACKS:-$HOME/.config/miyoo-kit/packs.txt}"
  {
    [ ! -f "$kw_list" ] || tr -d '\r' < "$kw_list" | awk '$1 != "christmas-park"'
    printf 'christmas-park repo %s\n' "$KW_REPO"
    printf 'christmas-park %s\n' \
      "pack tools/miyoo/pack.txt" \
      "put ChristmasPark/ $kw_multi" \
      "put Emu/ChristmasPark/ tools/miyoo/games-entry/Emu/ChristmasPark" \
      "put Roms/ChristmasPark/christmas_park.gba $kw_rom" \
      "put Roms/ChristmasPark/Imgs/christmas_park.png tools/miyoo/christmas_park.png" \
      "put Roms/ChristmasPark/miyoogamelist.xml tools/miyoo/games-entry/Roms/ChristmasPark/miyoogamelist.xml" \
      "put Roms/ChristmasPark/ChristmasPark_cache6.db tools/miyoo/games-entry/Roms/ChristmasPark/ChristmasPark_cache6.db" \
      "put Roms/favourite.json tools/miyoo/games-entry/Roms/favourite.json" \
      "put Roms/recentlist.json tools/miyoo/games-entry/Roms/recentlist.json" \
      "put .tmp_update/startup/christmas_park_guard.sh tools/miyoo/christmas_park_guard.sh" \
      "put .tmp_update/startup/christmas_park_title.sh tools/miyoo/card-files/.tmp_update/startup/christmas_park_title.sh"
  } > "$KW_T/packs.txt" || kw_die "could not write the packs list."
  KIT_PACKS="$KW_T/packs.txt"; export KIT_PACKS
}
