# claims.sh: the kit's own policy, as one stream the awk checks read (PLAN rules R4-R7): hooks.txt (who may hold each
# shared spot), onion.txt (Onion's places) and names.txt (the stems each known pack reserves). The checks themselves are
# in lib/claims.awk (a pack against the policy and other packs) and lib/receipt.awk (a receipt before any delete).
# Sourced, never run. Needs KIT_HOME. KIT_HOOKS, KIT_ONION and KIT_NAMES may point elsewhere (tests only).

# kit_policy_stream: HOOK, ONION and NAMES lines (tab-separated) from the three files, comments dropped, \r dropped
kit_policy_stream() {
  tr -d '\r' < "${KIT_HOOKS:-$KIT_HOME/hooks.txt}" | awk '
    /^[ \t]*(#|$)/ { next }
    { p = ""; for (i = 5; i <= NF; i++) p = p (p == "" ? "" : " ") $i
      printf "HOOK\t%s\t%s\t%s\t%s\t%s\n", $1, $2, $3, $4, (p == "" ? "-" : p) }'
  tr -d '\r' < "${KIT_ONION:-$KIT_HOME/onion.txt}" | awk '/^[ \t]*(#|$)/ { next } { printf "ONION\t%s\n", $1 }'
  tr -d '\r' < "${KIT_NAMES:-$KIT_HOME/names.txt}" | awk '
    /^[ \t]*(#|$)/ { next }
    { s = ""; for (i = 2; i <= NF; i++) s = s (s == "" ? "" : " ") $i; printf "NAMES\t%s\t%s\n", $1, s }'
}

# kit_hook_policy_problems: problems in hooks.txt itself (a test runs it): every row has 4+ columns, a known kind and
# sharing, and the exclusive install and runtime hooks belong to Christmas Park alone (a build step may be the base's)
kit_hook_policy_problems() {
  tr -d '\r' < "${KIT_HOOKS:-$KIT_HOME/hooks.txt}" | awk '
    /^[ \t]*(#|$)/ { next }
    NF < 5 { print "hooks.txt:" NR ": needs id, kind, sharing, holders and paths (or -)"; next }
    $2 !~ /^(install|runtime|build-step)$/ { print "hooks.txt:" NR ": unknown kind " $2 }
    $3 !~ /^(exclusive|shared|per-key|per-key-value)$/ { print "hooks.txt:" NR ": unknown sharing " $3 }
    $3 == "exclusive" && $4 != "christmas-park" && !($2 == "build-step" && $4 == "base") { print "hooks.txt:" NR ": the exclusive hook " $1 " must be Christmas Park'"'"'s (a build step may be the base'"'"'s)" }
    seen[$1]++ { print "hooks.txt:" NR ": " $1 " is there twice" }'
}
