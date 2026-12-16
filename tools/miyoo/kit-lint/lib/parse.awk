# parse.awk: reads one pack.txt or base.txt (PLAN v2 5.1, v1 4.2) and prints it as records, one a line, fields
# separated by tabs. Loaded after rules.awk. The caller strips \r first (files edited on Windows).
#   H  key  value  line          header: pack name title audience version build names onion-min onion-max
#   P  kind  path  flags  line   own save state tmp stage runtime-temp (flags comma-separated, or -)
#   K  hook  key  value  line    a hook line; key and value depend on the hook (see below)
#   B  step  line                build-step
#   V  file  version  test  line save-versions
#   X  kind  value  line         reads, maybe, process, pidfile, env, tool: never claims (v1 4.2), kept for later lint
#   S  class  key  line          settings-enforced|settings-required|settings-never <key> (base.txt, PLAN G.4a)
#   M  from  to  line  off  hex  records-move <old ROM path> <new ROM path> [header <offset> <hex>]: Onion's records that
#                                name the old path move to the new one (lib/records.sh, rule R2b). off and hex (- - when
#                                not given): an older version of the old ROM counts as the pack's if it has these bytes there
#   E  line  message             something wrong; the caller refuses the pack
#
# Hook lines:
#   hook gba-launch after-line N <text>    K gba-launch after-line:N <text>   (text is the rest of the line, as it is,
#   hook gba-launch at-end <text>          K gba-launch at-end <text>          # included; it may be empty: a blank line)
#   hook retroarch-settings <key> "<value>"   K retroarch-settings <key> <value>
#   hook rom-lists <path>...               K rom-lists <path> -   (one record each; every path must be an own file)
#   hook startup-script <path>             K startup-script <path> -
#   hook update-keeps-settings <done-<id> path> <card path>
#                                          K update-keeps-settings <done path> <card path>  (<id> kept literally)
#   hook port <number>                     K port <number> -
#   hook netdev <name>                     K netdev <name> -
#   hook <other id>                        K <id> - -
function err(m) { print "E\t" NR "\t" m; bad = 1 }
function rest(s, n,    i) {            # the text after the first n words of s, leading blanks removed
  for (i = 0; i < n; i++) { sub(/^[ \t]*[^ \t]+/, "", s) }
  sub(/^[ \t]+/, "", s); return s
}
function hdr(k, v) {
  if (k in H) { err("'" k "' is given twice"); return }
  H[k] = v; print "H\t" k "\t" v "\t" NR
}
BEGIN {
  OWNFLAGS = " exec secret gift-ok optional onion-may-edit card-only "
  first = 1
}
{
  raw = $0
  if (raw ~ /^[ \t]*(#|$)/) next
  line = raw
  # a comment starts at a # after a blank, except in a gba-launch line (its text is shell, kept as it is)
  if (!(raw ~ /^[ \t]*hook[ \t]+gba-launch[ \t]/)) { sub(/[ \t]+#.*$/, "", line) }
  n = split(line, w, /[ \t]+/)
  if (w[1] == "") { for (i = 1; i < n; i++) w[i] = w[i + 1]; n-- }
  k = w[1]
  if (first) {
    first = 0
    if (k != "pack") { err("the first line must be 'pack 1'"); }
    else if (w[2] == "0") { err("'pack 0' is a draft receipt's format, not a pack.txt (write 'pack 1')"); next }
    else if (w[2] != "1" || n != 2) { err("format '" w[2] "' is not one this kit knows (it reads 'pack 1')"); next }
    else { hdr("pack", "1"); next }
  }
  if (k == "pack") { err("'pack' must be the first line, once"); next }
  if (k == "role") { err("'role' is gone in plan version 2: every pack is a pack, and the base has its own base.txt. Delete the line"); next }
  if (k == "name") {
    if (n != 2 || w[2] !~ /^[a-z][a-z0-9-]*$/) { err("the name must be one word of small letters, digits and -, like christmas-park"); next }
    hdr("name", w[2]); next
  }
  if (k == "title" || k == "version") {
    v = rest(line, 1)
    if (v == "") { err("'" k "' needs a text"); next }
    if (v ~ /[^ -~]/ || index(v, "\t")) { err("'" k "' must be plain ASCII"); next }
    hdr(k, v); next
  }
  if (k == "audience") {
    if (n != 2 || (w[2] != "gift" && w[2] != "family")) { err("audience must be 'gift' (every Miyoo) or 'family' (family Miyoos only)"); next }
    hdr(k, w[2]); next
  }
  if (k == "build") {
    if (n != 2 || w[2] !~ /^[0-9]+$/) { err("build must be a whole number that only goes up (for example the commit time in seconds)"); next }
    hdr(k, w[2]); next
  }
  if (k == "names") {
    if (n < 2) { err("'names' needs at least one name stem"); next }
    v = ""
    for (i = 2; i <= n; i++) {
      if (w[i] !~ /^[A-Za-z0-9_]+$/) { err("the name stem '" w[i] "' must be letters, digits and _ only"); next }
      v = v (v == "" ? "" : " ") w[i]
    }
    hdr(k, v); next
  }
  if (k == "onion-min" || k == "onion-max") {
    if (n != 2 || !version_ok(w[2])) { err("'" k "' needs an Onion version, like v4.3.1-1"); next }
    hdr(k, w[2]); next
  }
  if (k == "own") {
    if (n < 2) { err("'own' needs a path"); next }
    p = w[2]
    m = path_problem(p, 0, 0); if (m != "") { err("the path '" p "' has " m); next }
    fl = ""; sec = 0; gok = 0
    for (i = 3; i <= n; i++) {
      if (index(OWNFLAGS, " " w[i] " ") == 0) { err("'" w[i] "' is not an own flag (exec secret gift-ok optional onion-may-edit card-only)"); next }
      if (w[i] == "secret") sec = 1
      if (w[i] == "gift-ok") gok = 1
      fl = fl (fl == "" ? "" : ",") w[i]
    }
    if (gok && !sec) { err("'gift-ok' only goes with 'secret'"); next }
    print "P\town\t" p "\t" (fl == "" ? "-" : fl) "\t" NR; next
  }
  if (k == "save") {
    if (n < 2 || n > 3 || (n == 3 && w[3] != "secret")) { err("'save <pattern> [secret]'"); next }
    m = path_problem(w[2], 1, 0); if (m != "") { err("the path '" w[2] "' has " m); next }
    print "P\tsave\t" w[2] "\t" (n == 3 ? "secret" : "-") "\t" NR; next
  }
  if (k == "state" || k == "tmp" || k == "stage" || k == "runtime-temp") {
    if (n < 2) { err("'" k "' needs a path"); next }
    for (i = 2; i <= n; i++) {
      p = w[i]
      if (k == "tmp" && substr(p, 1, 5) != "/tmp/") { err("a tmp path must start with /tmp/ ('" p "')"); continue }
      m = path_problem(p, 1, (k == "tmp" || k == "runtime-temp")); if (m != "") { err("the path '" p "' has " m); continue }
      print "P\t" k "\t" p "\t-\t" NR
    }
    next
  }
  if (k == "hook") {
    if (n < 2) { err("'hook' needs a hook id (hooks.txt)"); next }
    id = w[2]
    if (id !~ /^[a-z][a-z0-9-]*$/) { err("'" id "' is not a hook id"); next }
    if (id == "gba-launch") {
      if (w[3] == "after-line") {
        if (w[4] !~ /^[1-9][0-9]*$/) { err("'hook gba-launch after-line N <text>': N must be a line number"); next }
        print "K\t" id "\tafter-line:" w[4] "\t" rest(raw, 4) "\t" NR; next
      }
      if (w[3] == "at-end") { print "K\t" id "\tat-end\t" rest(raw, 3) "\t" NR; next }
      err("'hook gba-launch' takes 'after-line N <text>' or 'at-end <text>'"); next
    }
    if (id == "retroarch-settings") {
      v = rest(line, 3)
      if (n < 4 || w[3] !~ /^[a-z0-9_]+$/ || v !~ /^"[^"]*"$/) { err("'hook retroarch-settings <key> \"<value>\"' (the value in double quotes)"); next }
      print "K\t" id "\t" w[3] "\t" substr(v, 2, length(v) - 2) "\t" NR; next
    }
    if (id == "rom-lists") {
      if (n < 3) { err("'hook rom-lists <path>...' needs the list files it ships"); next }
      for (i = 3; i <= n; i++) {
        m = path_problem(w[i], 0, 0); if (m != "") { err("the path '" w[i] "' has " m); continue }
        print "K\t" id "\t" w[i] "\t-\t" NR
      }
      next
    }
    if (id == "startup-script") {
      if (n != 3) { err("'hook startup-script <path>': one script a line"); next }
      m = path_problem(w[3], 0, 0); if (m != "") { err("the path '" w[3] "' has " m); next }
      print "K\t" id "\t" w[3] "\t-\t" NR; next
    }
    if (id == "update-keeps-settings") {
      if (n != 4 || index(w[3], "<id>") == 0) { err("'hook update-keeps-settings <done path with <id>> <card path>' (two card paths; <id> stands for the Miyoo's id)"); next }
      t = w[3]; gsub(/<id>/, "ID", t)
      m = path_problem(t, 0, 0); if (m != "") { err("the path '" w[3] "' has " m); next }
      m = path_problem(w[4], 0, 0); if (m != "") { err("the path '" w[4] "' has " m); next }
      print "K\t" id "\t" w[3] "\t" w[4] "\t" NR; next
    }
    if (id == "port") {
      if (n != 3 || w[3] !~ /^[0-9]+$/ || w[3] + 0 < 1 || w[3] + 0 > 65535) { err("'hook port <number>'"); next }
      print "K\t" id "\t" w[3] "\t-\t" NR; next
    }
    if (id == "netdev") {
      if (n != 3 || w[3] !~ /^[a-z][a-z0-9]*$/) { err("'hook netdev <name>', like wlan1"); next }
      print "K\t" id "\t" w[3] "\t-\t" NR; next
    }
    if (n != 2) { err("'hook " id "' takes nothing more"); next }
    print "K\t" id "\t-\t-\t" NR; next
  }
  if (k == "games-entry") { err("'games-entry' is gone: the shown name is the \"label\" in Emu/<Stem>/config.json (kit plan stage F); delete this line"); next }
  if (k == "records-move") {
    if (n != 3 && !(n == 6 && w[4] == "header")) { err("'records-move <old ROM path> <new ROM path> [header <offset> <hex bytes>]'"); next }
    m = path_problem(w[2], 0, 0); if (m != "") { err("the path '" w[2] "' has " m); next }
    m = path_problem(w[3], 0, 0); if (m != "") { err("the path '" w[3] "' has " m); next }
    if (n == 3) { print "M\t" w[2] "\t" w[3] "\t" NR "\t-\t-"; next }
    # the header proof: an older version of the old ROM (whose md5 nobody kept) is the pack's when these bytes are at
    # this offset (decimal); 4 to 32 bytes, so a header (a GBA title at 160) and not a guess
    if (w[5] !~ /^[0-9]+$/ || length(w[5]) > 7 || (w[5] ~ /^0./)) { err("records-move header: the offset '" w[5] "' must be a whole number of bytes (decimal, under 10000000)"); next }
    if (w[6] !~ /^([0-9a-f][0-9a-f])+$/ || length(w[6]) < 8 || length(w[6]) > 64) { err("records-move header: '" w[6] "' must be 4 to 32 bytes in lowercase hex (e.g. 584d4153205041524b000000)"); next }
    print "M\t" w[2] "\t" w[3] "\t" NR "\t" w[5] "\t" w[6]; next
  }
  if (k == "settings-enforced" || k == "settings-required" || k == "settings-never") {   # PLAN G.4a: base.txt only
    if (n != 2 || w[2] !~ /^[a-z][a-z0-9_]*$/) { err("'" k " <key>' (one key of Onion's system.json)"); next }
    c = substr(k, 10)
    if (w[2] in SETK) { err("the setting '" w[2] "' is already " SETK[w[2]] ": a key has one class"); next }
    SETK[w[2]] = c; print "S\t" c "\t" w[2] "\t" NR; next
  }
  if (k == "build-step") {
    if (n != 2 || w[2] !~ /^[a-z][a-z0-9-]*$/) { err("'build-step <id>' (one id from hooks.txt)"); next }
    print "B\t" w[2] "\t" NR; next
  }
  if (k == "save-versions") {
    if (n != 4) { err("'save-versions <save file> <version> <upgrade test>' (rule R2b)"); next }
    m = path_problem(w[2], 1, 0); if (m != "") { err("the path '" w[2] "' has " m); next }
    if (w[3] !~ /^[1-9][0-9]*$/) { err("the save version must be a whole number from 1"); next }
    m = path_problem(w[4], 0, 0); if (m != "") { err("the upgrade test path '" w[4] "' has " m); next }
    print "V\t" w[2] "\t" w[3] "\t" w[4] "\t" NR; next
  }
  if (k == "action" || k == "port" || k == "netdev") {
    err("'" k "' lines became runtime hooks in plan version 2: write 'hook " (k == "action" ? w[2] : k " " w[2]) "'"); next
  }
  if (k == "reads" || k == "maybe") {   # never claims: what the game only reads, or might write (settled by an audit)
    if (n < 2) { err("'" k "' needs paths"); next }
    for (i = 2; i <= n; i++) { m = path_problem(w[i], 1, 1); if (m != "") { err("the path '" w[i] "' has " m); continue }; print "X\t" k "\t" w[i] "\t" NR }
    next
  }
  if (k == "process") {                 # the start of a background program's command line, stopped before an update
    v = rest(line, 1); if (v == "") { err("'process' needs the start of a command line"); next }
    print "X\tprocess\t" v "\t" NR; next
  }
  if (k == "pidfile") {
    if (n != 2 || substr(w[2], 1, 5) != "/tmp/") { err("'pidfile </tmp/...>'"); next }
    m = path_problem(w[2], 0, 1); if (m != "") { err("the path '" w[2] "' has " m); next }
    print "X\tpidfile\t" w[2] "\t" NR; next
  }
  if (k == "env") {
    if (n < 2) { err("'env NAME=default ...'"); next }
    for (i = 2; i <= n; i++) {
      if (w[i] !~ /^[A-Z][A-Z0-9_]*=./) { err("'" w[i] "' is not NAME=default"); continue }
      print "X\tenv\t" w[i] "\t" NR
    }
    next
  }
  if (k == "tool") {
    if (n < 3) { err("'tool <name> <what it does to the card>'"); next }
    print "X\ttool\t" rest(line, 1) "\t" NR; next
  }
  err("'" k "' is not a line this kit knows")
}
END {
  if (first) { print "E\t0\tthe file is empty"; exit }
  split("name title audience version build names", need, " ")
  for (i = 1; i <= 6; i++) if (!(need[i] in H) && ("pack" in H)) print "E\t0\tthe header line '" need[i] "' is missing"
  if (("onion-min" in H) && ("onion-max" in H) && vcmp(H["onion-min"], H["onion-max"]) > 0) print "E\t0\tonion-min is newer than onion-max"
}
