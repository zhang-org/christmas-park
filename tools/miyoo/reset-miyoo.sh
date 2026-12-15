#!/bin/bash
# Makes a Miyoo that is on Wi-Fi with SSH on exactly like a new card, over SSH, without taking its card out, with
# miyoo-kit's "kit ssh reset" (decisions 0161, 0162).
#
# Usage: tools/miyoo/reset-miyoo.sh <Onion setup folder> <Miyoo address> [--name <name>] [--rom <gba>] [--multiplayer <folder>]
#                                   [--backup <folder>] [--dry-run] [--no-wait] [--like-new] [--to-gift]
#   <Onion setup folder>  "Onion OS Setup", as for make-card.sh. The kit makes the card image itself (as make-card --ssh).
#   --name NAME    the Miyoo's name on the kit's family list, or gift (the default) for any other Miyoo. The kit reads the
#                  Miyoo's id first and stops if it isn't that Miyoo.
#   --rom, --multiplayer  default: gba/christmas_park.gba and multiplayer/park/build/card/ChristmasPark (build them first)
#   --backup DIR   where the Miyoo's saves and settings go first (default ~/Downloads/Miyoo/backups)
#   --dry-run      only say what would change
#   --no-wait      don't wait for it to be switched off and on
#   --like-new     a family Miyoo: its games' saves go too (backed up first). --to-gift: a family Miyoo becomes a gift one
#   At the end it asks you to switch the Miyoo off and on (POWER): `reboot` over SSH switches a Miyoo Mini Plus OFF.
#
# A Miyoo that isn't family becomes what reset-miyoo-legacy.sh made it: every file the image's, the saves gone (backed up
# first); only the swap file, the two files Onion holds open, the SSH key and the remembered Wi-Fi networks stay. A family
# Miyoo keeps its games and their saves. The kit is at $MIYOO_KIT, or ../miyoo-kit next to this repo.
# reset-miyoo-legacy.sh (it takes a card image) is kept for one release: never use it on a Miyoo with other games.

HERE="$(cd "$(dirname "$0")" && pwd)"
KW_REPO="$(cd "$HERE/../.." && pwd)"
. "$HERE/kit-wrap.sh"
export LC_ALL=C COPYFILE_DISABLE=1

SRC=""; HOST=""; NAME=gift; ROM=""; MULTI=""; BACKUP=""; OPTS=""
while [ $# -gt 0 ]; do
  case "$1" in
    --backup) [ $# -ge 2 ] || kw_die "--backup needs a folder"; BACKUP="$2"; shift 2 ;;
    --name)   [ $# -ge 2 ] || kw_die "--name needs the Miyoo's family name (or gift)"; NAME="$2"; shift 2 ;;
    --rom)    [ $# -ge 2 ] || kw_die "--rom needs a file name"; ROM="$2"; shift 2 ;;
    --multiplayer) [ $# -ge 2 ] || kw_die "--multiplayer needs a folder"; MULTI="$2"; shift 2 ;;
    --dry-run|--no-wait|--like-new|--to-gift) OPTS="$OPTS $1"; shift ;;
    -h|--help) sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) kw_die "unknown option: $1 (try --help)" ;;
    *) if [ -z "$SRC" ]; then SRC="$1"; elif [ -z "$HOST" ]; then HOST="$1"; else kw_die "too many names: '$1'"; fi; shift ;;
  esac
done
[ -n "$SRC" ] && [ -n "$HOST" ] || kw_die "give the Onion setup folder and the Miyoo's address (try --help)"
[ -d "$SRC" ] || kw_die "'$SRC' is not a folder."
[ ! -f "$SRC/.tmp_update/config/christmas_park/card" ] ||
  kw_die "'$SRC' is a card image made by make-card.sh. The kit makes the image itself now: give the Onion setup folder (\"Onion OS Setup\") instead. (reset-miyoo-legacy.sh still takes an image.)"

kw_find_kit tools/miyoo/reset-miyoo-legacy.sh
kw_packs "$ROM" "$MULTI"
[ -z "$BACKUP" ] || { KIT_BACKUP_DIR="$BACKUP"; export KIT_BACKUP_DIR; }
sh "$KIT" ssh reset "$HOST" --name "$NAME" --setup "$SRC" $OPTS
