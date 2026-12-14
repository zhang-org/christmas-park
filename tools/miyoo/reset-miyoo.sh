#!/bin/bash
# Makes a Miyoo that is on Wi-Fi with SSH on exactly like a new gift card, over SSH, without taking its card out.
#
# Usage: tools/miyoo/reset-miyoo.sh <card image> <Miyoo address> [--backup <folder>] [--dry-run] [--no-wait]
#   <card image>   an EMPTY folder made by make-card.sh first, for example:
#                  tools/miyoo/make-card.sh "Onion OS Setup" /tmp/card --rom gba/christmas_park.gba --multiplayer multiplayer/park/build/card/ChristmasPark
#   --backup DIR   where the Miyoo's saves and settings go first (default ~/Downloads/Miyoo/backups)
#   --dry-run      only say what would change
#   --no-wait      don't wait for it to be switched off and on (the gift's settings apply at its next start)
#   At the end it asks you to switch the Miyoo off and on (POWER): `reboot` over SSH switches a Miyoo Mini Plus OFF,
#   even plugged in. It waits for it to come back on Wi-Fi and checks the gift's settings and Wi-Fi.
#
# Afterwards every file on the card is the image's, and nothing else is on it (old saves, records, save states, play
# times, old ChristmasPark_v* folders, logs, screenshots), EXCEPT what keeps it reachable (decision 0135, never cut a
# Miyoo off): Onion's SSH and network settings, the Wi-Fi networks Christmas Park remembers, Onion's per-Miyoo settings
# file (christmas_park_settings.sh puts the gift's settings in it at the next start, keeping Wi-Fi on) and the swap file
# in use (cachefile). Wi-Fi passwords Onion saved (/appconfigs, the Miyoo's own memory) are never on the card.
# A gift Miyoo still has SSH on and the networks it knows: see docs/miyoo-setup.md, "Reset a Miyoo over Wi-Fi".
# Onion's login is onion/onion (multiplayer/park/device/ask).

HERE="$(cd "$(dirname "$0")" && pwd)"
say()  { printf '%s\n' "$*"; }
die()  { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
export LC_ALL=C COPYFILE_DISABLE=1

IMG=""; HOST=""; BACKUP="$HOME/Downloads/Miyoo/backups"; DRY=0; REBOOT=1
while [ $# -gt 0 ]; do
  case "$1" in
    --backup) [ $# -ge 2 ] || die "--backup needs a folder"; BACKUP="$2"; shift 2 ;;
    --dry-run) DRY=1; shift ;;
    --no-wait) REBOOT=0; shift ;;
    -h|--help) sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) die "unknown option: $1 (try --help)" ;;
    *) if [ -z "$IMG" ]; then IMG="$1"; elif [ -z "$HOST" ]; then HOST="$1"; else die "too many names: '$1'"; fi; shift ;;
  esac
done
[ -n "$IMG" ] && [ -n "$HOST" ] || die "give the card image and the Miyoo's address (try --help)"
IMG="$(cd "$IMG" 2>/dev/null && pwd -P)" || die "'$IMG' is not a folder."
for F in .tmp_update/runtime.sh .tmp_update/config/christmas_park/card Roms/GBA/christmas_park.gba Emu/GBA/launch.sh system.json; do
  [ -e "$IMG/$F" ] || die "'$IMG' is not a card made by make-card.sh: $F is missing."
done
[ -z "$(ls "$IMG/ChristmasPark" 2>/dev/null | grep -i '^who\.txt')" ] || die "the image has a Miyoo's saves in it (who.txt)."

ASK="$HERE/../../multiplayer/park/device/ask"
KNOWN="$HOME/.ssh/miyoo_known_hosts"
run() {  # run a command on the Miyoo; stdin goes through
  SSH_ASKPASS="$ASK" SSH_ASKPASS_REQUIRE=force ssh -o LogLevel=ERROR -o ConnectTimeout=8 -o ServerAliveInterval=10 \
    -o StrictHostKeyChecking=no -o UserKnownHostsFile="$KNOWN" -o PubkeyAuthentication=no -o NumberOfPasswordPrompts=1 \
    -o HostKeyAlgorithms=+ssh-rsa "onion@$HOST" "$@"
}
WORK="$(mktemp -d)" && [ -d "$WORK" ] || die "no temporary folder."
trap 'rm -rf "${WORK:?}"' EXIT

# What stays as the Miyoo has it (paths on the card, regular expressions)
cat > "$WORK/keep" <<'LIST'
^cachefile$
^miyoo/app/MainUI$
^RetroArch/retroarch$
^\.tmp_update/config/(\.sshState|\.authsshState|\.password\.txt|passwd|group|\.net_service_restart\.json|\.hotspotState_?|\.keepServicesAlive_?|bftpd\.conf|bftpdauth\.conf|smb\.conf|hostapd\.conf|hotspot_wpa_supplicant\.conf|dnsmasq\.conf|dhcp\.leases|\.ntpState_?|\.httpState_?|\.ftpState_?|\.authftpState|\.authhttpState|\.smbdState_?|\.telnetState_?)$
^\.tmp_update/etc/dropbear/
^miyoo/app/(lang|lang_backup|skin)/
^Themes/[^/]+/icons_before/
^Themes/[^/]+/skin/\.batt-perc\.png$
^Saves/CurrentProfile/christmas_park_wifi/
LIST
keepf() { awk -F'\t' 'NR == FNR { p[++n] = $0; next } { for (i = 1; i <= n; i++) if ($1 ~ p[i]) next; print }' "$WORK/keep" "${1:--}"; }
nfc() { python3 -c 'import sys, unicodedata; [sys.stdout.write(unicodedata.normalize("NFC", l)) for l in sys.stdin]'; }

say "Miyoo $HOST:"
ID="$(run '/mnt/SDCARD/.tmp_update/bin/read_uuid 2>/dev/null')" || die "no answer over SSH from $HOST (on Wi-Fi, SSH on in Onion's Network settings?)."
[ -n "$ID" ] || die "$HOST answers, but is it a Miyoo with Onion? (no read_uuid)"
printf '^\\.tmp_update/config/system/%s\\.json$\n' "$ID" >> "$WORK/keep"   # its own settings file (another Miyoo's goes)
WIFI="$(run 'grep -o "\"wifi\":[[:space:]]*[0-9]*" /mnt/SDCARD/system.json | grep -o "[0-9]*$"')"
say "  id $ID, Wi-Fi in its settings: ${WIFI:-?}"

# 1. Back up what a reset takes away that a person made: saves, records, settings
if [ "$DRY" = 0 ]; then
  mkdir -p "$BACKUP" || die "can't make '$BACKUP'."
  B="$BACKUP/miyoo-$ID-$(date +%Y-%m-%d-%H%M).tar"
  run 'cd /mnt/SDCARD && tar -cf - Saves .tmp_update/config system.json $(ls -d ChristmasPark* 2>/dev/null | while read d; do ls "$d"/who.txt* 2>/dev/null; done) 2>/dev/null' > "$B" || die "the backup failed. Nothing was changed."
  [ "$(wc -c < "$B")" -gt 10000 ] || die "the backup looks empty ($B). Nothing was changed."
  say "  backup: $B ($(( $(wc -c < "$B") / 1024 )) KB)"
fi

# 2. Compare every file
say "  comparing every file (a few minutes) ..."
run 'cd /mnt/SDCARD && find . -type f -print0 | xargs -0 md5sum' | sed 's|  \./|  |' | awk '{ h = $1; sub(/^[^ ]+  /, ""); print $0 "\t" h }' | nfc | sort > "$WORK/there" \
  || die "could not list the card."
[ "$(wc -l < "$WORK/there")" -gt 500 ] || die "the Miyoo's file list looks incomplete ($(wc -l < "$WORK/there") files). Nothing was changed."
(cd "$IMG" && find . -type f -exec md5 -r {} + 2>/dev/null || find . -type f -exec md5sum {} +) | sed -E 's|^([0-9a-f]+) +\./|\1  |' | awk '{ h = $1; sub(/^[^ ]+  /, ""); print $0 "\t" h }' | nfc | sort > "$WORK/want"
cut -f1 "$WORK/there" | keepf | sort > "$WORK/there_paths"
cut -f1 "$WORK/want" | keepf | sort > "$WORK/want_paths"
# FAT32 ignores capitals: compare names in lower case for what to delete
tr 'A-Z' 'a-z' < "$WORK/want_paths" | sort > "$WORK/want_lower"
while IFS= read -r P; do grep -qxF "$(printf '%s' "$P" | tr 'A-Z' 'a-z')" "$WORK/want_lower" || printf '%s\n' "$P"; done < "$WORK/there_paths" > "$WORK/delete"
keepf "$WORK/want" | comm -23 - <(keepf "$WORK/there") | cut -f1 > "$WORK/send"
say "  to delete: $(wc -l < "$WORK/delete" | tr -d ' ') files; to copy: $(wc -l < "$WORK/send" | tr -d ' ') files ($(cd "$IMG" && tr '\n' '\0' < "$WORK/send" | xargs -0 cat 2>/dev/null | wc -c | awk '{ printf "%d", $1 / 1048576 }') MB)"
# Onion's own programs must be the same Onion: replacing them while it runs isn't safe
ONION="$(cat "$WORK/send" "$WORK/delete" | grep -E '^(\.tmp_update/(bin|lib|script|res|cores)/|miyoo/|RetroArch/[^/]*$)' | head -n 5)"
if [ "$DRY" = 1 ]; then
  say "  would delete:"; sed 's/^/    /' "$WORK/delete" | cat
  say "  would copy:";   sed 's/^/    /' "$WORK/send" | cat
  [ -z "$ONION" ] || say "  STOP: Onion's own files differ, a real run would refuse: $ONION"
  exit 0
fi
[ -z "$ONION" ] || die "this Miyoo's Onion differs from the image's (for example $ONION). Make this card on a computer instead (make-card.sh). Nothing was changed."

# 3. Delete, then copy (each file to a new name first, then renamed: a cut connection never leaves half a file)
if [ -s "$WORK/delete" ]; then
  tr '\n' '\0' < "$WORK/delete" | run 'cd /mnt/SDCARD && xargs -0 rm -f' || die "deleting failed (the card is part done: run this again)."
fi
if [ -s "$WORK/send" ]; then
  (cd "$IMG" && tr '\n' '\0' < "$WORK/send" | tar -cf - --null -T - -s '|$|.reset-new|') | \
    run 'cd /mnt/SDCARD && tar -xf - && find . -name "*.reset-new" -type f | while IFS= read -r f; do mv -f "$f" "${f%.reset-new}"; done' \
    || die "copying failed (the card is part done: run this again)."
fi
# the image's folders, also empty ones (the consoles' game folders)
(cd "$IMG" && find . -mindepth 1 -type d | sed 's|^\./||') | tr '\n' '\0' | run 'cd /mnt/SDCARD && xargs -0 mkdir -p' || die "could not make the folders."
# folders the image doesn't have (old ChristmasPark_v*, empty save folders of old games)
(cd "$IMG" && find . -type d | sed 's|^\./||' | tr 'A-Z' 'a-z' | sort) > "$WORK/want_dirs"
run 'cd /mnt/SDCARD && find . -depth -type d | sed "s|^\./||"' | grep -v '^\.$' > "$WORK/there_dirs"
while IFS= read -r D; do
  printf '%s\n' "$D" | grep -Eq '^(Saves/CurrentProfile/christmas_park_wifi|\.tmp_update/config/system)(/|$)' && continue
  grep -qxF "$(printf '%s' "$D" | tr 'A-Z' 'a-z')" "$WORK/want_dirs" || printf '%s\n' "$D"
done < "$WORK/there_dirs" | tr '\n' '\0' | run 'cd /mnt/SDCARD && xargs -0 rmdir 2>/dev/null; true'
# Wi-Fi stays as the Miyoo had it; the gift's settings apply again at the next start (christmas_park_settings.sh)
[ -z "$WIFI" ] || run "sed -i 's/\(\"wifi\":[[:space:]]*\)[0-9]*/\1$WIFI/' /mnt/SDCARD/system.json"
run 'rm -f /mnt/SDCARD/.tmp_update/config/christmas_park/done-*; sync' || die "could not finish."

# 4. Check
say "  checking ..."
run 'cd /mnt/SDCARD && find . -type f -print0 | xargs -0 md5sum' | sed 's|  \./|  |' | awk '{ h = $1; sub(/^[^ ]+  /, ""); print $0 "\t" h }' | nfc | sort > "$WORK/after"
keepf "$WORK/after" | grep -v '^system\.json	' > "$WORK/a"
keepf "$WORK/want" | grep -v '^system\.json	' > "$WORK/w"
if ! cmp -s "$WORK/a" "$WORK/w"; then
  say "  DIFFERENT:"; diff "$WORK/w" "$WORK/a" | head -n 20
  die "the card is not like the image. Run this again; if it happens twice, make the card on a computer."
fi
say "  every file is the image's ($(wc -l < "$WORK/w" | tr -d ' ') files), plus its SSH, network and Wi-Fi settings."

# 5. The person switches it off and on (`reboot` would switch it off for good), so the gift's settings apply now
if [ "$REBOOT" = 1 ]; then
  say ""
  say "  >>> Now switch this Miyoo OFF and ON again (hold POWER, then press it). Waiting up to 15 minutes ..."
  for i in $(seq 1 180); do run true 2>/dev/null || break; sleep 5; done        # until it's gone
  for i in $(seq 1 180); do sleep 5; run true 2>/dev/null && break; done        # until it's back
  run true 2>/dev/null || die "it didn't come back on Wi-Fi in 15 minutes. Check it's on; then run this again with --dry-run to see it's fine."
  sleep 10
  DONE="$(run "cat /mnt/SDCARD/.tmp_update/config/christmas_park/done-$ID 2>/dev/null")"
  [ "$DONE" = "$(cat "$IMG/.tmp_update/config/christmas_park/card")" ] && say "  the gift's settings are on." || say "  WARNING: the gift's settings didn't apply at the start."
  say "  Wi-Fi in its settings now: $(run 'grep -o "\"wifi\":[[:space:]]*[0-9]*" /mnt/SDCARD/system.json | grep -o "[0-9]*$"')"
fi
say "Done: $HOST is like a new gift card."
