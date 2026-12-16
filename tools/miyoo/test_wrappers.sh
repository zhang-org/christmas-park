#!/bin/sh
# Tests the wrappers make-card.sh, reset-miyoo.sh, setup-card.sh and multiplayer/park/device/deploy.sh (decision 0162)
# with a pretend miyoo-kit that only writes down how it was called: no kit, no card, no Miyoo, a few seconds. Each wrapper
# must give the kit the right command and options, the packs list for this checkout, and pass its exit code back; and
# without the kit it must stop, change nothing and say how to get it. (That the real kit then makes the same card as
# make-card-legacy.sh is tested in the kit's own repo: tests/equivalence.sh.) multiplayer/park/check.sh miyoo runs this.
#   sh tools/miyoo/test_wrappers.sh     prints every check and "all N passed", or what failed (and exits 1)
HERE="$(cd "$(dirname "$0")" && pwd)"
T="$(mktemp -d)" && T="$(cd "$T" && pwd -P)" || exit 1
trap 'rm -rf "$T"' EXIT
ok=0; bad=0
check() { if eval "$2"; then ok=$((ok + 1)); echo "ok   $1"; else bad=$((bad + 1)); echo "FAIL $1"; echo "     $2"; sed 's/^/     | /' "$T/out" | head -n 8; fi; }

# a copy laid out like this repo, with the pretend kit next to it (where the wrappers look first)
R="$T/repo"; mkdir -p "$R/tools/miyoo" "$R/multiplayer/park/device" "$R/multiplayer/park/build/card/ChristmasPark" "$R/gba"
cp "$HERE"/*.sh "$HERE/pack.txt" "$R/tools/miyoo/" && cp "$HERE/../../multiplayer/park/device/deploy.sh" "$R/multiplayer/park/device/" || exit 1
printf 'core\n' > "$R/multiplayer/park/build/card/ChristmasPark/park_libretro.so"; printf 'sh\n' > "$R/multiplayer/park/build/card/ChristmasPark/park.sh"
printf 'png\n' > "$R/multiplayer/park/build/card/ChristmasPark/christmas_park.png"
mkdir -p "$T/miyoo-kit"
cat > "$T/miyoo-kit/kit" <<'KIT'
#!/bin/sh
{ printf 'kit'; for a in "$@"; do printf ' [%s]' "$a"; done; echo; echo "backup ${KIT_BACKUP_DIR:-none}"; cat "$KIT_PACKS"; } >> "$FAKE_LOG"
exit "${FAKE_RC:-0}"
KIT
unset MIYOO_KIT KIT_BACKUP_DIR KW_LEGACY
export KIT_PACKS="$T/mine.txt" FAKE_LOG="$T/log"
printf '# my packs list\nothergame repo /somewhere/other\nchristmas-park repo /an/old/checkout\nchristmas-park pack /an/old/pack.txt\n' > "$KIT_PACKS"
# a ROM (byte 178 is 0x96, as in a GBA ROM header), a multiplayer build, a setup folder, an empty card
{ dd if=/dev/zero bs=178 count=1 2>/dev/null; printf '\226'; dd if=/dev/zero bs=13 count=1 2>/dev/null; } > "$T/christmas_park.gba"
mkdir -p "$T/multi" "$T/Onion OS Setup" "$T/card" && printf 'core\n' > "$T/multi/park_libretro.so" && printf 'sh\n' > "$T/multi/park.sh" && printf 'png\n' > "$T/multi/christmas_park.png"
MC="$R/tools/miyoo/make-card.sh"; RS="$R/tools/miyoo/reset-miyoo.sh"; SC="$R/tools/miyoo/setup-card.sh"; DP="$R/multiplayer/park/device/deploy.sh"
run() { : > "$FAKE_LOG"; "$@" > "$T/out" 2>&1; RC=$?; }
# with VAR=value ...: "VAR=value run ..." would keep VAR set after the function in a POSIX shell
with() { _v="$1"; shift; ( export "$_v"; run "$@"; echo "$RC" > "$T/rc" ); RC="$(cat "$T/rc")"; }
has() { grep -qF -- "$1" "$2"; }

echo "== make-card.sh"
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi"
check "runs kit card make with the card and the setup folder" '[ $RC = 0 ] && has "kit [card] [make] [$T/card] [--setup] [$T/Onion OS Setup]" "$FAKE_LOG"'
check "the kit next to the repo is found (../miyoo-kit)" '[ -s "$FAKE_LOG" ]'
check "the packs list: this checkout's Christmas Park" 'has "christmas-park repo $R" "$FAKE_LOG" && has "christmas-park pack tools/miyoo/pack.txt" "$FAKE_LOG"'
check "the packs list: the given ROM and multiplayer build (copied)" 'grep -q "^christmas-park put Roms/ChristmasPark/christmas_park.gba /.*/christmas_park.gba$" "$FAKE_LOG" && grep -q "^christmas-park put ChristmasPark/ /.*/ChristmasPark$" "$FAKE_LOG"'
check "the packs list: the small files from tools/miyoo" '[ "$(grep -c "^christmas-park put .* tools/miyoo/" "$FAKE_LOG")" = 8 ]'
check "the packs list: other games kept, the old Christmas Park lines dropped" 'has "othergame repo /somewhere/other" "$FAKE_LOG" && ! has "/an/old" "$FAKE_LOG"'
check "says to check it with --check" 'has "with --check at the end" "$T/out"'
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi" --ssh --dry-run
check "--ssh and --dry-run go to the kit" 'has "[--setup] [$T/Onion OS Setup] [--ssh] [--dry-run]" "$FAKE_LOG"'
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi" --ssh --check
check "--check runs kit card check --gift, with --ssh" '[ $RC = 0 ] && has "kit [card] [check] [$T/card] [--gift] [--setup] [$T/Onion OS Setup] [--ssh]" "$FAKE_LOG"'
with FAKE_RC=3 bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi"
check "the kit's exit code comes back" '[ $RC = 3 ]'
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi" --keep-gbc
check "--keep-gbc: refused, points to make-card-legacy.sh, no kit run" '[ $RC = 1 ] && has "make-card-legacy.sh" "$T/out" && [ ! -s "$FAKE_LOG" ]'
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba"
check "no --multiplayer: refused, points to make-card-legacy.sh" '[ $RC = 1 ] && has "make-card-legacy.sh" "$T/out" && [ ! -s "$FAKE_LOG" ]'
cp "$T/christmas_park.gba" "$T/christmas_park_dev.gba"
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park_dev.gba" --multiplayer "$T/multi"
check "the dev ROM: refused" '[ $RC = 1 ] && has "dev ROM" "$T/out" && [ ! -s "$FAKE_LOG" ]'
printf 'x\n' > "$T/multi/who.txt"
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi"
check "a multiplayer folder with saves (who.txt): refused" '[ $RC = 1 ] && has "who.txt" "$T/out" && [ ! -s "$FAKE_LOG" ]'
rm -f "$T/multi/who.txt"
rm -f "$T/multi/christmas_park.png"
run bash "$MC" "$T/Onion OS Setup" "$T/card" --rom "$T/christmas_park.gba" --multiplayer "$T/multi"
check "a multiplayer build from before the Games entry (no christmas_park.png): refused" '[ $RC = 1 ] && has "build.sh again" "$T/out" && [ ! -s "$FAKE_LOG" ]'
printf 'png\n' > "$T/multi/christmas_park.png"

echo "== reset-miyoo.sh"
run bash "$RS" "$T/Onion OS Setup" 192.168.1.23
check "runs kit ssh reset, --name gift by default, with the setup folder" '[ $RC = 0 ] && has "kit [ssh] [reset] [192.168.1.23] [--name] [gift] [--setup] [$T/Onion OS Setup]" "$FAKE_LOG"'
check "the repo's own ROM and build by default" 'has "christmas-park put Roms/ChristmasPark/christmas_park.gba gba/christmas_park.gba" "$FAKE_LOG" && has "christmas-park put Emu/ChristmasPark/ tools/miyoo/games-entry/Emu/ChristmasPark" "$FAKE_LOG" && has "christmas-park put ChristmasPark/ multiplayer/park/build/card/ChristmasPark" "$FAKE_LOG"'
check "other games kept (a family Miyoo's reset needs them)" 'has "othergame repo /somewhere/other" "$FAKE_LOG"'
run bash "$RS" "$T/Onion OS Setup" 192.168.1.23 --name test-miyoo --like-new --dry-run --no-wait --backup "$T/bk"
check "--name, --like-new, --dry-run, --no-wait go to the kit" 'has "[--name] [test-miyoo] [--setup] [$T/Onion OS Setup] [--like-new] [--dry-run] [--no-wait]" "$FAKE_LOG"'
check "--backup becomes KIT_BACKUP_DIR" 'has "backup $T/bk" "$FAKE_LOG"'
mkdir -p "$T/image/.tmp_update/config/christmas_park" && : > "$T/image/.tmp_update/config/christmas_park/card"
run bash "$RS" "$T/image" 192.168.1.23
check "a card image (the old way): refused, says to give the setup folder" '[ $RC = 1 ] && has "Onion setup folder" "$T/out" && has "reset-miyoo-legacy.sh" "$T/out" && [ ! -s "$FAKE_LOG" ]'
with FAKE_RC=1 bash "$RS" "$T/Onion OS Setup" 192.168.1.23
check "the kit's exit code comes back" '[ $RC = 1 ]'

echo "== setup-card.sh"
run bash "$SC" "$T/card"
check "runs kit card repair" '[ $RC = 0 ] && has "kit [card] [repair] [$T/card]" "$FAKE_LOG"'
run bash "$SC" "$T/card" --dry-run
check "--dry-run goes to the kit" 'has "kit [card] [repair] [$T/card] [--dry-run]" "$FAKE_LOG"'
with FAKE_RC=1 bash "$SC" "$T/card" --rom "$T/christmas_park.gba"
check "a failed repair stops before the ROM is copied" '[ $RC = 1 ] && ! has "setup-card-legacy" "$T/out"'
run bash "$SC" "$T/card" --rom "$T/christmas_park.gba"
check "--rom: the repair, then setup-card-legacy.sh for the ROM (on this fake card it stops: no Onion)" 'has "kit [card] [repair]" "$FAKE_LOG" && has "setup-card-legacy.sh" "$T/out" && has "not an Onion OS card" "$T/out" && [ $RC = 1 ]'
run bash "$SC" "$T/card" --remove-guard
check "--remove-guard: setup-card-legacy.sh alone, no kit" '[ ! -s "$FAKE_LOG" ] && has "not an Onion OS card" "$T/out"'

echo "== multiplayer/park/device/deploy.sh"
run sh "$DP"
check "kit ssh update christmas-park on both Miyoos, --name gift" 'has "kit [ssh] [update] [172.20.10.3] [christmas-park] [--name] [gift]" "$FAKE_LOG" && has "kit [ssh] [update] [172.20.10.2] [christmas-park] [--name] [gift]" "$FAKE_LOG"'
check "says the build's md5 and each Miyoo" 'has "built:   " "$T/out" && has "Miyoo 1: done" "$T/out" && has "Miyoo 2: done" "$T/out"'
( export MIYOO1=10.0.0.5 MIYOO1_NAME=test-miyoo; with FAKE_RC=1 sh "$DP" --dry-run )
check "MIYOO1, MIYOO1_NAME and options go to the kit; a failure says so" 'has "kit [ssh] [update] [10.0.0.5] [christmas-park] [--name] [test-miyoo] [--dry-run]" "$FAKE_LOG" && has "Miyoo 1: copy FAILED" "$T/out"'
printf 'x\n' > "$R/multiplayer/park/build/card/ChristmasPark/who.txt"
run sh "$DP"
check "a build with saves (who.txt): refused, no kit run" '[ $RC = 1 ] && has "who.txt" "$T/out" && [ ! -s "$FAKE_LOG" ]'
rm -f "$R/multiplayer/park/build/card/ChristmasPark/who.txt"

echo "== without the kit"
mv "$T/miyoo-kit" "$T/kit-away"
for w in "bash $MC|$T/Onion OS Setup|$T/card|--rom|$T/christmas_park.gba|--multiplayer|$T/multi" "bash $RS|$T/Onion OS Setup|192.168.1.23" "bash $SC|$T/card" "sh $DP"; do
  name="$(printf '%s' "$w" | cut -d'|' -f1 | sed 's|.*/||')"
  IFS='|'; set -- $w; unset IFS; sh_="$1"; shift
  run $sh_ "$@"
  check "$name: stops (exit 1), says how to get the kit and that the -legacy script works" '[ $RC = 1 ] && has "git clone https://github.com/zhang-org/miyoo-kit.git" "$T/out" && has "legacy" "$T/out" && has "Nothing was changed" "$T/out"'
done
check "nothing was written onto the card" '[ -z "$(ls -A "$T/card")" ]'
with MIYOO_KIT="$T/kit-away" bash "$SC" "$T/card"
check "MIYOO_KIT says where the kit is" '[ $RC = 0 ] && has "kit [card] [repair]" "$FAKE_LOG"'

echo "$ok passed, $bad failed"
[ $bad = 0 ] || exit 1
echo "all $ok passed"
