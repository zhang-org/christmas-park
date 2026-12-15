# manifest.sh: reads pack.txt and base.txt, checks them, and writes and checks receipts (PLAN v2 5.1-5.2, v1 4.2-4.3).
# Sourced, never run. Needs KIT_HOME (the kit's folder) and KIT_W (an empty work folder of this run), and
# lib/platform.sh and lib/claims.sh sourced first.

KIT_AWK_RULES="$KIT_HOME/lib/rules.awk"

# kit_parse FILE: the file as records (see lib/parse.awk). \r is dropped (a file saved on Windows reads the same).
kit_parse() {
  tr -d '\r' < "$1" | awk -f "$KIT_AWK_RULES" -f "$KIT_HOME/lib/parse.awk"
}

# kit_parse_into FILE RECORDS-OUT: problems of the file as "file:line: message" lines on stdout; records into RECORDS-OUT
kit_parse_into() {
  kit_parse "$1" > "$2"
  awk -F'\t' -v f="$1" '$1 == "E" { print f ($2 == 0 ? "" : ":" $2) ": " $3 }' "$2"
}

# kit_header RECORDS KEY: one header value
kit_header() { awk -F'\t' -v k="$2" '$1 == "H" && $2 == k { print $3; exit }' "$1"; }

# kit_pack_check PACK.TXT [OTHER-PACK.TXT ...]: every problem of the pack, alone and next to the others (which were
# there first and win any clash). Prints "file:line: message" lines; returns 1 if there is any.
kit_pack_check() {
  _me="$1"; shift
  [ -f "$_me" ] || { echo "$_me: there is no such file"; return 1; }
  _p="$(kit_parse_into "$_me" "$KIT_W/me.rec")"
  if [ -n "$_p" ]; then printf '%s\n' "$_p"; return 1; fi
  : > "$KIT_W/others.rec"; _n=0
  for _o in "$@"; do
    _n=$((_n + 1))
    _p="$(kit_parse_into "$_o" "$KIT_W/o$_n.rec")"
    if [ -n "$_p" ]; then printf '%s\n' "$_p"; echo "$_o: the other pack must be right before $_me can be checked against it"; return 1; fi
    _on="$(kit_header "$KIT_W/o$_n.rec" name)"
    [ "$_on" != "$(kit_header "$KIT_W/me.rec" name)" ] || continue   # an older copy of the same pack
    sed "s/^/OTHER	$_on	/" "$KIT_W/o$_n.rec" >> "$KIT_W/others.rec"
  done
  _p="$({ kit_policy_stream; sed 's/^/ME	/' "$KIT_W/me.rec"; cat "$KIT_W/others.rec"; } |
          awk -f "$KIT_AWK_RULES" -f "$KIT_HOME/lib/claims.awk" | sort -t'	' -k2,2n -k3 | uniq |
          awk -F'\t' -v f="$_me" '{ print f ($2 == 0 ? "" : ":" $2) ": " $3 }')"
  if [ -n "$_p" ]; then printf '%s\n' "$_p"; return 1; fi
  return 0
}

# ---- receipts -------------------------------------------------------------------------------------------------------
# A receipt: the pack's header, one "file <md5> <size> <path>" line for each file the kit wrote, and a last line
# "end <md5 of every line above>". <PackDir>/pack.manifest for a pack (PackDir: its first name stem), and
# .kit/base.manifest for the base. "pack 0" receipts are drafts (an SD card script made before the kit may write them).

# kit_receipt_write PACK.TXT FILES OUT [EXTRA]: FILES has "md5 size path" lines. Writes the receipt to OUT. EXTRA, if
# given, is a file of more lines that go after the file lines (the base's receipt: "option", "hook" and "step" lines,
# which never allow deleting anything; see kit_image_receipts in lib/image.sh).
kit_receipt_write() {
  kit_parse "$1" > "$KIT_W/rw.rec" || return 1
  ! grep -q '^E	' "$KIT_W/rw.rec" || return 1
  {
    echo "pack 1"
    echo "# receipt written by miyoo-kit: every file it put here for this pack, with its md5 and size"
    for _k in name title audience version build names; do
      printf '%s %s\n' "$_k" "$(kit_header "$KIT_W/rw.rec" "$_k")"
    done
    awk '{ print "file", $1, $2, $3 }' "$2" | sort -k4
    [ -z "${4:-}" ] || cat "$4"
  } > "$KIT_W/rw.body" || return 1
  { cat "$KIT_W/rw.body"; printf 'end %s\n' "$(kit_md5 "$KIT_W/rw.body")"; } > "$3"
}

# kit_receipt_read RECEIPT WHERE PACK.TXT [OTHER-PACK.TXT ...]: may this receipt be trusted for deleting?
#   WHERE: where the receipt sits on the card (like ChristmasPark/pack.manifest), as its folder is really spelled.
#   PACK.TXT: the kit's own record of the pack whose folder it is (never the receipt's word).
# Prints one first line: "none", "ok", "draft <why>" or "bad <why>"; after ok or draft, "md5 size path" a line.
# Anything but "ok" means: delete nothing.
kit_receipt_read() {
  _r="$1"; _where="$2"; _pk="$3"; shift 3
  [ -f "$_r" ] || { echo "none"; return 0; }
  tr -d '\r' < "$_r" > "$KIT_W/rr.all"
  _last="$(tail -n 1 "$KIT_W/rr.all")"
  case "$_last" in
    "end "*) ;;
    *) echo "bad it has no end line (it was cut off, or isn't a receipt)"; return 0 ;;
  esac
  sed '$d' "$KIT_W/rr.all" > "$KIT_W/rr.body"
  [ "${_last#end }" = "$(kit_md5 "$KIT_W/rr.body")" ] || { echo "bad its end line doesn't match the lines above it (changed or damaged)"; return 0; }
  _p="$(kit_parse_into "$_pk" "$KIT_W/rr.rec")"
  [ -z "$_p" ] || { echo "bad the kit can't read $_pk"; return 0; }
  : > "$KIT_W/rr.others"; _n=0
  for _o in "$@"; do
    _n=$((_n + 1)); kit_parse "$_o" > "$KIT_W/rro$_n.rec"
    sed "s/^/OTHER	$(kit_header "$KIT_W/rro$_n.rec" name)	/" "$KIT_W/rro$_n.rec" >> "$KIT_W/rr.others"
  done
  { kit_policy_stream; sed 's/^/ME	/' "$KIT_W/rr.rec"; cat "$KIT_W/rr.others"
    printf 'WHERE\t%s\n' "$_where"; sed 's/^/R	/' "$KIT_W/rr.body"; } |
    awk -f "$KIT_AWK_RULES" -f "$KIT_HOME/lib/receipt.awk"
}

# ---- small checks other parts use -------------------------------------------------------------------------------------

# kit_vcmp A B: prints -1, 0 or 1 (Onion versions, like v4.3.1-1; see vcmp in lib/rules.awk)
kit_vcmp() { KIT_A="$1" KIT_B="$2" kit_awk_eval 'BEGIN { print vcmp(ENVIRON["KIT_A"], ENVIRON["KIT_B"]) }'; }

# kit_path_problem PATH: nothing if PATH is a good card path (plain ASCII, FAT32-safe, relative, no ..), else why not
kit_path_problem() { KIT_A="$1" kit_awk_eval 'BEGIN { m = path_problem(ENVIRON["KIT_A"], 0, 0); if (m != "") print m }'; }

# kit_awk_eval PROGRAM: runs a short awk PROGRAM with the functions of lib/rules.awk (awk can't mix -f with a program on
# the command line, so it goes in a file of this run first). Values go in through ENVIRON: -v would read \ as an escape.
kit_awk_eval() {
  export KIT_A KIT_B KIT_C
  printf '%s\n' "$1" > "$KIT_W/eval.awk"
  awk -f "$KIT_AWK_RULES" -f "$KIT_W/eval.awk"
}
