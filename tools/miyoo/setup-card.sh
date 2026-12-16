#!/bin/bash
# Repairs an Onion OS SD card for Christmas Park with miyoo-kit's "kit card repair" (decisions 0113, 0162): RetroArch's
# SRAM autosave (autosave_interval = "5") and the three hotkeys off, Christmas Park's lines in Emu/GBA/launch.sh (title
# screen, Single-player / Multi-player), the save guard and title scripts, and Onion's low-battery options. Run it AFTER
# installing Onion and booting it once, and again after every Onion update, "Reinstall" or "Reset RetroArch configuration".
#
# Usage: tools/miyoo/setup-card.sh <card-folder> [--rom <christmas_park.gba>] [--clear-state] [--remove-guard] [--dry-run]
#   <card-folder>  where the SD card is mounted, e.g. /Volumes/ONION
#   --rom FILE     also copy the ROM to Roms/ChristmasPark/ (Roms/GBA/ on a card from before the Games entry) and set the
#                  game's save states aside as <name>.old,
#                  always: another version's state would freeze the new game (this part is setup-card-legacy.sh's)
#   --clear-state  only set the save states aside (if you copied a new ROM by hand)
#   --remove-guard take the save guard off the card again (its backups stay): runs setup-card-legacy.sh alone
#   --dry-run      only say what the repair would change
#
# Safe to run twice. Never touches save files (.srm/.sav). The kit is at $MIYOO_KIT, or ../miyoo-kit next to this repo.
# The repair needs this repo's builds (gba/christmas_park.gba, multiplayer/park/build/card/ChristmasPark), or --rom.
# setup-card-legacy.sh, the old script, is kept for one release. Change setup-card.ps1 (Windows) together with this.

HERE="$(cd "$(dirname "$0")" && pwd)"
KW_REPO="$(cd "$HERE/../.." && pwd)"
. "$HERE/kit-wrap.sh"

CARD=""; ROM=""; CLEAR=0; REMOVE=0; DRY=0
while [ $# -gt 0 ]; do
  case "$1" in
    --rom)          [ $# -ge 2 ] || kw_die "--rom needs a file name"; ROM="$2"; shift 2 ;;
    --clear-state)  CLEAR=1; shift ;;
    --remove-guard) REMOVE=1; shift ;;
    --dry-run)      DRY=1; shift ;;
    -h|--help)      sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*)             kw_die "unknown option: $1 (try --help)" ;;
    *)              [ -z "$CARD" ] || kw_die "only one card folder, please (got two: '$CARD' and '$1')"; CARD="$1"; shift ;;
  esac
done
[ -n "$CARD" ] || kw_die "give the card's folder, e.g.  $0 /Volumes/ONION   (try --help)"
[ -d "$CARD" ] || kw_die "'$CARD' is not a folder. Is the SD card plugged in and mounted?"
set --; [ -z "$ROM" ] || set -- --rom "$ROM"; [ "$CLEAR" = 0 ] || set -- "$@" --clear-state

# taking the guard off is the old script's job alone (the kit's repair puts it back)
if [ "$REMOVE" = 1 ]; then
  [ "$DRY" = 0 ] || kw_die "--remove-guard has no --dry-run."
  bash "$HERE/setup-card-legacy.sh" "$CARD" "$@" --remove-guard; exit $?
fi

kw_find_kit tools/miyoo/setup-card-legacy.sh
kw_packs "$ROM" ""
if [ "$DRY" = 1 ]; then sh "$KIT" card repair "$CARD" --dry-run; exit $?; fi
sh "$KIT" card repair "$CARD" || exit $?
[ $# -gt 0 ] || exit 0
# the ROM and its save states: setup-card-legacy.sh (its autosave, guard and battery steps find nothing left to change)
echo ""
echo "The ROM and its save states (setup-card-legacy.sh):"
bash "$HERE/setup-card-legacy.sh" "$CARD" "$@"
