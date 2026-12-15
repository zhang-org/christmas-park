#!/bin/bash
# Makes a ready-to-gift Christmas Park SD card from an Onion setup folder, with miyoo-kit (decision 0162).
#
# Usage: tools/miyoo/make-card.sh <Onion setup folder> <SD card or empty folder> --rom <christmas_park.gba> --multiplayer <folder> [--ssh] [--check] [--dry-run]
#   --multiplayer  the folder multiplayer/park/build/card/ChristmasPark (multiplayer/park/build.sh makes it): opening the
#               game first shows Single-player / Multi-player (decision 0119). Every card has it. Give it with --check too.
#   --ssh       Wi-Fi and SSH on (for Miyoos we load over Wi-Fi with reset-miyoo.sh, decision 0161). Give it with --check too.
#   --check     copy nothing: check a card made before ("kit card check --gift"). Use it after taking the card out and in
#               again, before its first start.
#   --dry-run   only say what the card would get
#
# The card must be empty and FAT32. Nothing on it is formatted or deleted, and the setup folder isn't changed. This runs
# miyoo-kit's "kit card make" (found at $MIYOO_KIT, or ../miyoo-kit next to this repo). The card is the same as
# make-card-legacy.sh's, plus the kit's receipts (.kit/, ChristmasPark/pack.manifest). make-card-legacy.sh, the old
# script, is kept for one release: it still does --keep-gbc, a card without --multiplayer, and --check of its own cards.
# See docs/miyoo-setup.md. Change make-card.ps1 (Windows) together with this.

HERE="$(cd "$(dirname "$0")" && pwd)"
KW_REPO="$(cd "$HERE/../.." && pwd)"
. "$HERE/kit-wrap.sh"
LEGACY=tools/miyoo/make-card-legacy.sh
export LC_ALL=C COPYFILE_DISABLE=1      # (no ._ files)

SRC=""; DST=""; ROM=""; CHECK=0; MULTI=""; SSH=0; DRY=0
while [ $# -gt 0 ]; do
  case "$1" in
    --rom)      [ $# -ge 2 ] || kw_die "--rom needs a file name"; ROM="$2"; shift 2 ;;
    --keep-gbc) kw_die "--keep-gbc isn't needed any more (decision 0162). For a card with the old Ping Pong, use $LEGACY." ;;
    --check)    CHECK=1; shift ;;
    --ssh)      SSH=1; shift ;;
    --dry-run)  DRY=1; shift ;;
    --multiplayer) [ $# -ge 2 ] || kw_die "--multiplayer needs a folder"; MULTI="$2"; shift 2
                [ -f "$MULTI/park_libretro.so" ] && [ -f "$MULTI/park.sh" ] || kw_die "'$MULTI' is not the multiplayer build (multiplayer/park/build.sh makes it)."
                [ -z "$(ls "$MULTI" | grep -i '^who\.txt')" ] || kw_die "'$MULTI' has a Miyoo's saves in it (who.txt): use the build folder (multiplayer/park/build.sh makes it), never a Miyoo's ChristmasPark folder." ;;
    -h|--help)  sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*)         kw_die "unknown option: $1 (try --help)" ;;
    *)          if [ -z "$SRC" ]; then SRC="$1"; elif [ -z "$DST" ]; then DST="$1"; else kw_die "too many names: '$1' (put names with spaces in quotes)"; fi; shift ;;
  esac
done
[ -n "$SRC" ] && [ -n "$DST" ] && [ -n "$ROM" ] || kw_die "give the setup folder, the card and --rom <christmas_park.gba> (try --help)"
[ -n "$MULTI" ] || kw_die "give --multiplayer multiplayer/park/build/card/ChristmasPark: every card has the multiplayer park now (decision 0162). For a card without it, use $LEGACY."
[ -f "$ROM" ] || kw_die "ROM file '$ROM' not found."
case "$(basename "$ROM")" in *dev*) kw_die "'$ROM' looks like the dev ROM. Use christmas_park.gba." ;; esac
[ "$(dd if="$ROM" bs=1 skip=178 count=1 2>/dev/null | od -An -tx1 | tr -d ' \n')" = 96 ] || kw_die "'$ROM' is not a GBA ROM."
[ "$CHECK" = 0 ] || [ "$DRY" = 0 ] || kw_die "--check only reads: it has no --dry-run."

kw_find_kit "$LEGACY"
kw_packs "$ROM" "$MULTI"
set --; [ "$SSH" = 0 ] || set -- --ssh
if [ "$CHECK" = 1 ]; then
  sh "$KIT" card check "$DST" --gift --setup "$SRC" "$@"; R=$?
  [ "$R" = 0 ] || [ -f "$DST/.kit/base.manifest" ] || echo "(This card has no kit receipts: if make-card-legacy.sh made it, check it with $LEGACY --check.)"
  exit $R
fi
[ "$DRY" = 0 ] || set -- "$@" --dry-run
sh "$KIT" card make "$DST" --setup "$SRC" "$@"; R=$?
[ "$R" != 0 ] || [ "$DRY" = 1 ] || echo "With this script: put the card back in and run the same command with --check at the end. Then it's ready."
exit $R
