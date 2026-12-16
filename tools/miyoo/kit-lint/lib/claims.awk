# claims.awk: checks one parsed pack against the kit's policy and against other packs (PLAN rules R5-R11).
# Loaded after rules.awk. Input lines (tab-separated), made by lib/claims.sh:
#   HOOK  id kind sharing holders paths      from hooks.txt (paths space-separated, or -)
#   ONION pattern                            from onion.txt
#   NAMES pack stems                         from names.txt
#   ME    <record from parse.awk>            the pack being checked
#   OTHER pack <record from parse.awk>       a pack already known (Christmas Park first): it wins any clash (R9)
# Output: "E <line> <message>" for each problem of the pack being checked. Nothing printed means it passes.
BEGIN { FS = "\t" }
function err(l, m) { print "E\t" l "\t" m }
$1 == "HOOK" { HK[$2] = $3; HS[$2] = $4; HH[$2] = $5; HP[$2] = $6; next }
$1 == "ONION" { if ($2 ~ /^console:/) CONS[tolower(substr($2, 9))] = 1; else ON[++non] = $2; next }
$1 == "NAMES" { NM[$2] = $3; next }
$1 == "ME" {
  if ($2 == "H") { MH[$3] = $4; MHL[$3] = $5 }
  else if ($2 == "P") { np++; PK[np] = $3; PP[np] = $4; PF[np] = $5; PL[np] = $6 }
  else if ($2 == "K") { nk++; KI[nk] = $3; KK[nk] = $4; KV[nk] = $5; KL[nk] = $6; HELD[$3] = 1 }
  else if ($2 == "B") { nb++; BI[nb] = $3; BL[nb] = $4 }
  else if ($2 == "V") { nv++; VF[nv] = $3; VL[nv] = $6 }
  else if ($2 == "M") { nm++; MF[nm] = $3; MT[nm] = $4; ML[nm] = $5 }
  next
}
$1 == "OTHER" {
  o = $2
  if ($3 == "H" && $4 == "name") ON_NAME[o] = $5
  if ($3 == "H" && $4 == "names") OS[o] = $5
  if ($3 == "P") { no++; OP_O[no] = o; OP_K[no] = $4; OP_P[no] = $5 }
  if ($3 == "K") { nok++; OK_O[nok] = o; OK_I[nok] = $4; OK_K[nok] = $5; OK_V[nok] = $6 }
  if ($3 == "B") { nob++; OB_O[nob] = o; OB_I[nob] = $4 }
  next
}
function holder_ok(id, name,    n, h, i) {
  if (HH[id] == "*") return 1
  n = split(HH[id], h, ",")
  for (i = 1; i <= n; i++) if (h[i] == name) return 1
  return 0
}
function holders_words(id) { return (HH[id] == "*") ? "any pack" : HH[id] }
# hook_place(p): the hook whose paths meet p, or ""
function hook_place(p,    id, n, s, i) {
  for (id in HP) {
    if (HP[id] == "-") continue
    n = split(HP[id], s, " ")
    for (i = 1; i <= n; i++) if (glob_meet(p, s[i])) return id
  }
  return ""
}
function own_has(p,    i) {
  for (i = 1; i <= np; i++) if (PK[i] == "own" && tolower(PP[i]) == tolower(p)) return 1
  return 0
}
# own_flags(p): the flags of the pack's own line for p ("-" if none), or "" if it has none
function own_flags(p,    i) {
  for (i = 1; i <= np; i++) if (PK[i] == "own" && tolower(PP[i]) == tolower(p)) return PF[i]
  return ""
}
function has_flag(fl, f) { return ("," fl ",") ~ ("," f ",") }
# my_entry(p): the Games entry folder p is in, if it is one of this pack's (named with its stems), else ""
function my_entry(p,    d) { d = entry_dir(p); return (d != "" && stem_fits(d, stems)) ? d : "" }
END {
  me = MH["name"]; stems = MH["names"]; isbase = (me == "base")

  # ---- names (R7): the kit's own record wins over what a pack.txt says
  if (!isbase) {
    if (me in NM) {
      if (stems != NM[me]) err(MHL["names"], "the names must be exactly the ones the kit records for " me " in names.txt: " NM[me])
    }
    ns = split(stems, st, " ")
    for (o in NM) {
      if (o == me) continue
      n = split(NM[o], s, " ")
      for (i = 1; i <= ns; i++) for (j = 1; j <= n; j++)
        if (stems_meet(st[i], s[j])) err(MHL["names"], "the name stem '" st[i] "' clashes with " o "'s stem '" s[j] "' (capitals don't matter on FAT32)")
    }
    for (o in OS) {
      if (ON_NAME[o] == me || (ON_NAME[o] in NM)) continue
      n = split(OS[o], s, " ")
      for (i = 1; i <= ns; i++) for (j = 1; j <= n; j++)
        if (stems_meet(st[i], s[j])) err(MHL["names"], "the name stem '" st[i] "' clashes with " ON_NAME[o] "'s stem '" s[j] "'")
    }
  }

  # ---- each path: hook places, shape (R6), Onion's places (R4), other packs (R9)
  for (i = 1; i <= np; i++) {
    p = PP[i]; l = PL[i]
    for (j = 1; j < i; j++) if (PK[j] == PK[i] && tolower(PP[j]) == tolower(p)) { err(l, "'" p "' is listed twice (capitals don't matter on FAT32)"); break }
    if (PK[i] == "own" && PF[i] ~ /(^|,)secret(,|$)/ && PF[i] ~ /(^|,)gift-ok(,|$)/ && MH["audience"] == "family")
      err(l, "'" p "' is a family pack's secret marked gift-ok: a family pack's secret never goes on a gift card (R11)")
    h = hook_place(p)
    if (h != "") {
      if (!(HELD[h] && holder_ok(h, me)) && !isbase)
        err(l, "'" p "' is a shared place (the " h " hook): only " holders_words(h) " may hold it, and the pack must name the hook (R5)")
      continue
    }
    if (isbase) continue
    if (!shape_ok(p, stems)) { err(l, "'" p "' doesn't fit " me "'s own places and names (rule R6: <Stem>/, App/<Stem>/, Saves/<profile>/<stem>/, /tmp/<stem>/, its ROM, with stems " stems ")"); continue }
    if (PK[i] == "stage" && (substr(p, 1, 1) == "/" || tolower(p) ~ /^(saves|roms|\.tmp_update)\//)) { err(l, "'" p "': staging only goes inside the pack's own folders"); continue }
    for (j = 1; j <= non; j++) if (glob_meet(p, ON[j]) && !(my_entry(p) != "" && onion_place_skip(ON[j]))) { err(l, "'" p "' is Onion's place (" ON[j] " in onion.txt)"); break }
    if ((e = my_entry(p)) != "" && !(tolower(e) in GSEEN)) { GSEEN[tolower(e)] = 1; ng++; GF[ng] = e; GL[ng] = l }
    for (j = 1; j <= no; j++) if (glob_meet(p, OP_P[j])) { err(l, "'" p "' clashes with " OP_O[j] "'s " OP_K[j] " '" OP_P[j] "' (the pack already there wins, R9)"); break }
  }

  # ---- startup scripts must be named by a startup-script hook line, and the other way round
  for (i = 1; i <= np; i++)
    if (PK[i] == "own" && tolower(PP[i]) ~ /^\.tmp_update\/startup\//) {
      f = 0; for (j = 1; j <= nk; j++) if (KI[j] == "startup-script" && tolower(KK[j]) == tolower(PP[i])) f = 1
      if (!f && !isbase) err(PL[i], "'" PP[i] "' is a startup script: it needs a 'hook startup-script " PP[i] "' line")
    }

  # ---- hooks (R5, R8)
  for (i = 1; i <= nk; i++) {
    id = KI[i]; l = KL[i]
    if (!(id in HK) || HK[id] == "build-step") { err(l, "'" id "' is not a hook in the kit's hooks.txt"); continue }
    if (!holder_ok(id, me)) { err(l, me " may not hold the " id " hook: hooks.txt allows only " holders_words(id) " (a pack can't give itself a hook)"); continue }
    if (id == "rom-lists" || id == "startup-script") {
      if (!own_has(KK[i])) err(l, "'" KK[i] "' must also be an own file of the pack")
      if (hook_place(KK[i]) != id) {
        if (id != "startup-script" && shape_ok(KK[i], stems)) err(l, "'" KK[i] "' is the pack's own file; hooks are only for shared places (drop it from the " id " line: an own file is put and checked like any other)")
        else err(l, "'" KK[i] "' is not a place of the " id " hook (hooks.txt)")
      }
      if (id == "startup-script" && !shape_ok(KK[i], stems)) err(l, "'" KK[i] "' must be named with one of the pack's stems (" stems ")")
    }
    if (id == "update-keeps-settings") {
      t = KK[i]; gsub(/<id>/, "ID", t)
      if (hook_place(t) != id) err(l, "'" KK[i] "' is not a place of the update-keeps-settings hook (hooks.txt)")
    }
    for (j = 1; j <= nok; j++) {
      if (OK_I[j] != id) continue
      sh = HS[id]
      if (sh == "exclusive") { err(l, "the " id " hook is already held by " OK_O[j] " (one holder only; the pack already there wins)"); break }
      if (sh == "per-key" && tolower(OK_K[j]) == tolower(KK[i])) { err(l, "the " id " hook's '" KK[i] "' is already held by " OK_O[j]); break }
      if (sh == "per-key-value" && OK_K[j] == KK[i] && OK_V[j] != KV[i]) { err(l, "the " id " hook: " OK_O[j] " already sets " KK[i] " to \"" OK_V[j] "\" (rule R8: the older holder wins)"); break }
    }
  }
  for (i = 1; i <= nb; i++) {
    id = BI[i]
    if (HK[id] != "build-step") { err(BL[i], "'" id "' is not a build step in hooks.txt"); continue }
    if (!holder_ok(id, me)) { err(BL[i], me " may not use the build step " id " (hooks.txt allows only " holders_words(id) ")"); continue }
    for (j = 1; j <= nob; j++) if (OB_I[j] == id && HS[id] == "exclusive") { err(BL[i], "the build step " id " is already " OB_O[j] "'s"); break }
  }

  # ---- the pack's own Games entries (stage F): Emu/<F>/ and Roms/<F>/, named with its stems, never Onion's console
  # names; each with its config.json (its shown name is the config.json's "label", checked by kit pack build), launch.sh, game list and cache, and a game file
  for (i = 1; i <= ng; i++) {
    F = GF[i]; l = GL[i]
    if (tolower(F) in CONS) { err(l, F " is one of Onion's own console folders: a pack's Games entry needs its own name, so a game added later goes under Onion's entry"); continue }
    split("Emu/" F "/config.json:onion-may-edit Emu/" F "/launch.sh:exec Roms/" F "/miyoogamelist.xml:- Roms/" F "/" F "_cache6.db:onion-may-edit", need, " ")
    for (j = 1; j <= 4; j++) {
      split(need[j], nf, ":"); fl = own_flags(nf[1])
      if (fl == "") { err(l, "the Games entry " F " needs 'own " nf[1] (nf[2] == "-" ? "" : " " nf[2]) "'" (nf[1] ~ /miyoogamelist/ ? " (the shown name, which survives Refresh roms)" : (nf[1] ~ /_cache6/ ? " (Onion's game list, made by the pack's build to match its miyoogamelist.xml)" : ""))); continue }
      if (nf[2] != "-" && !has_flag(fl, nf[2])) err(l, "the Games entry " F ": 'own " nf[1] "' must be marked " nf[2] (nf[2] == "onion-may-edit" ? " (Onion rewrites it)" : ""))
    }
    game = 0
    for (j = 1; j <= np; j++) if (PK[j] == "own") {
      q = tolower(PP[j]); b = tolower("Roms/" F "/")
      if (index(q, b) == 1 && substr(q, length(b) + 1) !~ /\// && q !~ /(miyoogamelist\.xml|_cache[0-9]*\.db)$/) game = 1
    }
    if (!game) err(l, "the Games entry " F " has no game file of its own in Roms/" F "/ (Onion lists an entry only when it has one)")
  }

  # ---- records-move (R2b): the old ROM place's records move to the new place, which is the pack's own file in one of
  # its Games entries; the file keeps its name (RetroArch's saves are named after it)
  for (i = 1; i <= nm; i++) {
    a = MF[i]; b = MT[i]; l = ML[i]
    na = split(a, ca, "/"); nb2 = split(b, cb, "/")
    if (tolower(ca[1]) != "roms" || na != 3) { err(l, "records-move: the old place '" a "' must be a game file in a Roms/<folder>/"); continue }
    if (!own_has(b)) { err(l, "records-move: '" b "' must be an own file of the pack"); continue }
    if (my_entry(b) == "" || tolower(cb[1]) != "roms" || nb2 != 3) { err(l, "records-move: '" b "' must be a game file in one of the pack's Games entries (Roms/<entry>/)"); continue }
    if (tolower(ca[3]) != tolower(cb[3])) { err(l, "records-move: the file keeps its name (" ca[3] " -> " cb[3] "): RetroArch's saves and states are named after it"); continue }
    if (own_has(a)) err(l, "records-move: '" a "' is still an own file: the old place goes when the records move")
    if (tolower(ca[2]) == tolower(cb[2])) err(l, "records-move: '" a "' and '" b "' are in the same folder")
  }

  # ---- saves move forward (R2b): a pack with saves says which save versions it has, and each names a save
  hassave = 0; for (i = 1; i <= np; i++) if (PK[i] == "save") hassave = 1
  if (hassave && nv == 0 && !isbase) err(0, "the pack has saves but no 'save-versions <save file> <version> <upgrade test>' line (rule R2b)")
  for (i = 1; i <= nv; i++) {
    f = 0; for (j = 1; j <= np; j++) if (PK[j] == "save" && glob_meet(VF[i], PP[j])) f = 1
    if (!f) err(VL[i], "'" VF[i] "' is not one of the pack's save lines")
  }
}
