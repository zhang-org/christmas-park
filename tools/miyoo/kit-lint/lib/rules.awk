# rules.awk: awk functions every kit check shares. Loaded with "awk -f lib/rules.awk -f <program>".
# POSIX awk only (the Mac's BSD awk and Git Bash's gawk). Run with LC_ALL=C so text is compared byte by byte.

# ---- names (FAT32, ASCII) -----------------------------------------------------------------------------------------

# path_problem(p, pattern, absok): "" if p is a good card path, else what is wrong with it, in plain words.
#   pattern=1: * is allowed (matches within one name).  absok=1: may start with / (/tmp/..., /appconfigs/...).
#   A trailing / means a folder.
function path_problem(p, pattern, absok,    n, c, i, start, x, u, base) {
  if (p == "") return "an empty path"
  if (p ~ /[^ -~]/) return "letters that aren't plain ASCII"
  if (p ~ /[ \t]/) return "a space in it"
  if (substr(p, 1, 1) == "/" && !absok) return "it starts with / (paths are from the top of the card)"
  if (index(p, "//")) return "a double /"
  x = p
  if (substr(x, length(x), 1) == "/") x = substr(x, 1, length(x) - 1)
  n = split(x, c, "/")
  start = (substr(p, 1, 1) == "/") ? 2 : 1
  if (n < start) return "no name in it"
  for (i = start; i <= n; i++) {
    if (c[i] == "") return "an empty name in it"
    if (c[i] == "." || c[i] == "..") return "a . or .. in it"
    if (c[i] ~ /[\\:"<>|?]/) return "a character FAT32 can't hold (\\ : \" < > | ?) in '" c[i] "'"
    if (!pattern && index(c[i], "*")) return "a * in it (only save, state, tmp, stage and runtime-temp lines take patterns)"
    if (c[i] ~ /[. ]$/) return "a name ending in a dot or space ('" c[i] "'), which FAT32 drops"
    if (length(c[i]) > 255) return "a name longer than 255 characters"
    u = tolower(c[i]); base = u; sub(/\..*$/, "", base)
    if (base ~ /^(con|prn|aux|nul|com[1-9]|lpt[1-9])$/) return "a name FAT32 and Windows keep for devices ('" c[i] "')"
  }
  return ""
}

# ---- patterns ------------------------------------------------------------------------------------------------------

# glob_meet(a, b): 1 if some path could match both patterns. Capitals don't matter. * matches any characters within
# one name (never a /). A trailing / means the folder and everything in it; a folder and a file of the same name meet.
function glob_meet(a, b,    k) {
  GM_a = tolower(a); GM_b = tolower(b); GM_ad = 0; GM_bd = 0
  if (substr(GM_a, length(GM_a), 1) == "/") { GM_ad = 1; GM_a = substr(GM_a, 1, length(GM_a) - 1) }
  if (substr(GM_b, length(GM_b), 1) == "/") { GM_bd = 1; GM_b = substr(GM_b, 1, length(GM_b) - 1) }
  GM_la = length(GM_a); GM_lb = length(GM_b)
  for (k in GM_m) delete GM_m[k]
  return gm_(1, 1)
}
function gm_(i, j,    k, ca, cb, r) {
  k = i "," j
  if (k in GM_m) return GM_m[k]
  ca = (i <= GM_la) ? substr(GM_a, i, 1) : ""
  cb = (j <= GM_lb) ? substr(GM_b, j, 1) : ""
  if (i > GM_la && j > GM_lb) r = 1
  else if (i > GM_la) r = (GM_ad && cb == "/") || (cb == "*" && gm_(i, j + 1))
  else if (j > GM_lb) r = (GM_bd && ca == "/") || (ca == "*" && gm_(i + 1, j))
  else if (ca == "*") r = gm_(i + 1, j) || (cb != "/" && gm_(i, j + 1))
  else if (cb == "*") r = gm_(i, j + 1) || (ca != "/" && gm_(i + 1, j))
  else r = (ca == cb) && gm_(i + 1, j + 1)
  GM_m[k] = r ? 1 : 0
  return GM_m[k]
}

# ---- names a pack reserves (rules R6, R7) --------------------------------------------------------------------------

# stem_fits(name, stems): 1 if name (one leading dot allowed) starts with one of the stems (space-separated).
function stem_fits(name, stems,    x, n, s, i) {
  x = tolower(name); if (substr(x, 1, 1) == ".") x = substr(x, 2)
  n = split(tolower(stems), s, " ")
  for (i = 1; i <= n; i++) if (s[i] != "" && index(x, s[i]) == 1) return 1
  return 0
}
# stems_meet(a, b): 1 if one stem is the start of the other (capitals don't matter)
function stems_meet(a, b) {
  a = tolower(a); b = tolower(b)
  return index(a, b) == 1 || index(b, a) == 1
}

# shape_ok(p, stems): 1 if p has one of the shapes a pack may own (R6), named with one of its stems:
#   <Stem>...                                   at the top of the card (one leading dot allowed: .park_new/)
#   App/<Stem>...                               its Apps entry
#   Saves/<profile>/<stem>...                   its save folder (profile: *Profile, CurrentProfile, GuestProfile, MainProfile)
#   Saves/<profile>/{saves,states}/<core>/<stem>...   its RetroArch save files (Christmas Park's mGBA files)
#   .tmp_update/startup/<stem>*.sh              a startup script (only with the startup-script hook)
#   Roms/<SYSTEM>/<stem>..., Roms/<SYSTEM>/Imgs/<stem>...   its ROM and picture
#   Emu/<Stem>/..., Roms/<Stem>/...             its own entry in Onion's Games tab (stage F: config.json, launch.sh, the game list and cache, a game)
#   /tmp/<stem>...                              its scratch
function shape_ok(p, stems,    x, n, c, l1, pr, l3) {
  x = p; if (substr(x, length(x), 1) == "/") x = substr(x, 1, length(x) - 1)
  n = split(x, c, "/")
  if (substr(p, 1, 1) == "/") return (n >= 3 && c[2] == "tmp" && stem_fits(c[3], stems))
  l1 = tolower(c[1])
  if (l1 == "app") return (n >= 2 && stem_fits(c[2], stems))
  if (l1 == "saves") {
    if (n < 3) return 0
    pr = tolower(c[2])
    if (pr != "*profile" && pr != "currentprofile" && pr != "guestprofile" && pr != "mainprofile") return 0
    l3 = tolower(c[3])
    if (l3 == "saves" || l3 == "states") return (n == 5 && c[4] !~ /\*/ && stem_fits(c[5], stems))
    return stem_fits(c[3], stems)
  }
  if (l1 == ".tmp_update") return (n == 3 && tolower(c[2]) == "startup" && stem_fits(c[3], stems) && tolower(c[3]) ~ /\.sh$/)
  if (l1 == "emu" && n >= 3 && stem_fits(c[2], stems)) return 1
  if (l1 == "roms") {
    if (n >= 3 && stem_fits(c[2], stems)) return 1
    if (n == 3) return stem_fits(c[3], stems)
    if (n == 4 && tolower(c[3]) == "imgs") return stem_fits(c[4], stems)
    return 0
  }
  return stem_fits(c[1], stems)
}

# entry_dir(p): the folder of a Games entry path (Emu/<F>/... or Roms/<F>/..., at least one name below it), or ""
function entry_dir(p,    n, c, l1) {
  n = split(p, c, "/"); l1 = tolower(c[1])
  if ((l1 == "emu" || l1 == "roms") && n >= 3 && c[2] != "" && c[2] !~ /\*/) return c[2]
  return ""
}
# onion_place_skip(pattern): 1 if an onion.txt pattern covers a pack's own Games entry only as Onion's general places
# do (Emu/, the game lists' caches and json files): those don't stop a pack from owning Emu/<Stem>/ and Roms/<Stem>/
function onion_place_skip(g,    l) {
  l = tolower(g)
  return (l == "emu/" || l == "roms/*/*_cache*.db" || l == "roms/*/*.json")
}
# onion_rewrites(p): 1 if Onion itself rewrites this file now and then, so a pack's copy of it may differ from the
# receipt without anyone else having touched it: an entry's config.json (its icon re-apply, themeSwitcher
# --reapply_icons) and a game list cache (Refresh roms). Such a file is still the pack's to remove when it goes.
function onion_rewrites(p,    l) {
  l = tolower(p)
  return (l ~ /^(app|emu|rapp)\/[^\/]+\/config\.json$/ || l ~ /^roms\/[^\/]+\/[^\/]*_cache[0-9]*\.db$/)
}

# ---- Onion versions ------------------------------------------------------------------------------------------------

# vcmp(a, b): -1, 0 or 1. "v4.3.1-1" style: a leading v is dropped; numbers compare as numbers; a part with letters
# (beta, rc2) is a pre-release, older than no part at all; "4.3.1" equals "4.3.1-0"; "4.3.1-1" is newer than "4.3.1".
function vcmp(a, b,    na, nb, ta, tb, i, x, y, xn, yn) {
  na = vsplit_(a, ta); nb = vsplit_(b, tb)
  for (i = 1; i <= na || i <= nb; i++) {
    x = (i <= na) ? ta[i] : ""; y = (i <= nb) ? tb[i] : ""
    xn = (x ~ /^[0-9]+$/); yn = (y ~ /^[0-9]+$/)
    if (x == "" && yn) x = "0"
    if (y == "" && xn) y = "0"
    if (x == y) continue
    if (x == "") return 1          # y is a pre-release
    if (y == "") return -1
    xn = (x ~ /^[0-9]+$/); yn = (y ~ /^[0-9]+$/)
    if (xn && yn) { if (x + 0 < y + 0) return -1; if (x + 0 > y + 0) return 1; continue }
    if (xn) return 1               # a number is newer than a pre-release word
    if (yn) return -1
    return (x < y) ? -1 : 1
  }
  return 0
}
function vsplit_(v, t,    n, s) {
  v = tolower(v); sub(/^v/, "", v)
  n = 0
  while (v != "") {
    if (match(v, /^[0-9]+/) || match(v, /^[a-z]+/)) { s = substr(v, 1, RLENGTH); v = substr(v, RLENGTH + 1); t[++n] = s }
    else v = substr(v, 2)
  }
  return n
}
# version_ok(v): 1 if v looks like an Onion version
function version_ok(v) { return v ~ /^v?[0-9]+(\.[0-9]+)*(-[0-9A-Za-z]+)*$/ }

# ---- the Onion setup folder ----------------------------------------------------------------------------------------

# pack_named(p, stems): 1 if p is in a pack's places and named with one of its stems, at any depth below them: the top
# of the card, App/<name>, anywhere under Roms/ or Saves/, or .tmp_update/startup/<name>. kit card make never copies
# such a path from the Onion setup folder (an old copy of the game, its saves or backups, a family game's folder on a
# folder copied from a family Miyoo): the pack brings its own, or it stays off the card. This is what Christmas Park's
# card-leave-out.txt did for its own names (christmas_park*, who.txt, christmas_park_backup, christmas_park_guard*).
function pack_named(p, stems,    n, c, i, l1) {
  n = split(p, c, "/"); l1 = tolower(c[1])
  if (stem_fits(c[1], stems)) return 1
  if (l1 == "app") return (n >= 2 && stem_fits(c[2], stems))
  if (l1 == "roms" || l1 == "saves") { for (i = 2; i <= n; i++) if (stem_fits(c[i], stems)) return 1; return 0 }
  if (l1 == ".tmp_update") return (n >= 3 && tolower(c[2]) == "startup" && stem_fits(c[3], stems))
  return 0
}
# glob_ere(g): a pack.txt pattern (* within one name; a trailing / for a folder and all in it) as an extended regular
# expression for grep -Ei, anchored at both ends
function glob_ere(g,    dir, out, i, c) {
  dir = (substr(g, length(g), 1) == "/"); if (dir) g = substr(g, 1, length(g) - 1)
  out = "^"
  for (i = 1; i <= length(g); i++) {
    c = substr(g, i, 1)
    if (c == "*") out = out "[^/]*"
    else if (index(".[]()^$+?{}|\\", c)) out = out "\\" c
    else out = out c
  }
  return out (dir ? "(/|$)" : "$")
}
