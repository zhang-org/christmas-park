#!/bin/sh
# lint.sh: checks a game's pack.txt against the kit's rules (PLAN rules R1-R11), alone or next to other packs that were
# there first. The same check as "kit pack check", in a form a game's repo keeps a copy of (PLAN section 4), so the
# game's own tests can check its pack without the kit: tools/vendor-lint.sh makes that copy, with a VERSION file.
# Plain POSIX sh and awk: the Mac, Linux, and Git Bash on Windows.
#
#   sh lint.sh <pack.txt> [--with <other pack.txt>]...
#
# Exit 0: the pack follows the rules. Exit 1: it breaks them (each problem is printed as file:line: message).
# Exit 2: the check couldn't run (a file of the check is missing, or no awk). A game's tests may treat 2 as a warning.

lint_here="$(cd "$(dirname "$0")" && pwd -P)" || exit 2
if [ -d "$lint_here/lib" ]; then KIT_HOME="$lint_here"                  # a copy: lint.sh next to lib/
else KIT_HOME="$(cd "$lint_here/.." && pwd -P)" || exit 2; fi          # the kit: lib/lint.sh
export KIT_HOME
for lint_f in lib/manifest.sh lib/claims.sh lib/rules.awk lib/parse.awk lib/claims.awk hooks.txt onion.txt names.txt; do
  [ -f "$KIT_HOME/$lint_f" ] || { echo "lint.sh: can't check: $KIT_HOME/$lint_f is missing." >&2; exit 2; }
done
command -v awk > /dev/null 2>&1 || { echo "lint.sh: can't check: no awk on this computer." >&2; exit 2; }

KIT_W="$(mktemp -d)" && [ -d "$KIT_W" ] || { echo "lint.sh: can't check: no temporary folder." >&2; exit 2; }
export KIT_W
trap 'rm -rf "$KIT_W"' EXIT
trap 'exit 130' INT TERM

. "$KIT_HOME/lib/claims.sh"
. "$KIT_HOME/lib/manifest.sh"

lint_me=""; lint_n=0
while [ $# -gt 0 ]; do
  case "$1" in
    --with) [ $# -ge 2 ] || { echo "lint.sh: --with needs a pack.txt" >&2; exit 2; }
            lint_n=$((lint_n + 1)); eval "lint_o$lint_n=\$2"; shift 2 ;;
    -h|--help) sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) echo "lint.sh: unknown option $1 (try --help)" >&2; exit 2 ;;
    *) [ -z "$lint_me" ] || { echo "lint.sh: one pack.txt at a time (and --with for the others)" >&2; exit 2; }; lint_me="$1"; shift ;;
  esac
done
[ -n "$lint_me" ] || { echo "usage: sh lint.sh <pack.txt> [--with <other pack.txt>]..." >&2; exit 2; }

# the others back into "$@", in order
set --; lint_i=0
while [ "$lint_i" -lt "$lint_n" ]; do lint_i=$((lint_i + 1)); eval "set -- \"\$@\" \"\$lint_o$lint_i\""; done

if kit_pack_check "$lint_me" "$@"; then echo "OK: $lint_me follows the kit's rules."; exit 0; fi
echo "Refused: $lint_me breaks the rules above."
exit 1
