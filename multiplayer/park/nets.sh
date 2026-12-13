#!/bin/sh
# The Wi-Fi networks this Miyoo remembers (decision 0151). Sourced by wifi.sh on the Miyoo, and by nets-test.sh on the Mac.
#
# $NETS/networks has one line per network: "last_used ssid secret flags"
#   last_used  seconds (date +%s) when the Miyoo was last on it, 0 if never
#   ssid       the name in hex
#   secret     "-" open, "p" + the password in hex, or "k" + a 64-digit key (what Onion writes as psk=... without quotes)
#   flags      "h": hidden (scan_ssid=1), or "-"
# Version (decisions 0153, 0156): $NETS/version holds the list's layout version; no such file is version 1 (this layout). A list
# from a newer game (a bigger number there) is left alone: read as well as this layout can, never written, and Onion's file
# isn't rewritten from it. A new layout raises NETS_VERSION and adds an upgrade step run from nets_lock (the old list kept as
# networks.v<N>.bak, the new one written next to it and renamed, then $NETS/version the same way) and a test in nets-test.sh.
# It is only on this Miyoo's SD card (Saves/CurrentProfile/christmas_park_wifi): make-card leaves that folder out
# (card-leave-out.txt) and deploy.sh never copies it. Onion's own file, $CONF, gets every remembered network back
# (nets_merge), so the Miyoo joins whichever is in range, also outside Christmas Park.
# Safety: names and passwords are only ever read by awk from files, never run as shell code and never written to a log.
# One exception: wifi.sh connect hands a new password to wpa_cli as an argument (the only way wpa_cli takes it), so for that
# moment root on this Miyoo could see it with ps.
# Only what wpa_supplicant can read goes into Onion's file (secret_ok, nets_valid): one bad network there and wpa_supplicant
# refuses the whole file, and the Miyoo has no Wi-Fi at all.
: "${CONF:=/appconfigs/wpa_supplicant.conf}" "${NETS:=/mnt/SDCARD/Saves/CurrentProfile/christmas_park_wifi}"
NETS_MAX=20 NETS_VERSION=1
LC_ALL=C; export LC_ALL

# awk functions every program below starts with
NETS_AWK='
# ORD: byte -> number. Only single bytes, the first number wins: an awk whose %c gives something else for 128-255 (UTF-8)
# leaves those bytes out, and hex() then gives "" for a text with them: such a network is skipped, never written wrong
function init(  i, c) { want = want ""; drop = drop ""; for (i = 1; i < 256; i++) { c = sprintf("%c", i); if (length(c) == 1 && !(c in ORD)) ORD[c] = i } HX = "0123456789abcdef" }
function hex(s,  i, o, c, ch) { o = ""; for (i = 1; i <= length(s); i++) { ch = substr(s, i, 1); if (!(ch in ORD)) return ""; c = ORD[ch]; o = o substr(HX, int(c / 16) + 1, 1) substr(HX, c % 16 + 1, 1) } return o }
function unhex(h,  i, o) { o = ""; h = tolower(h); for (i = 1; i < length(h); i += 2) o = o sprintf("%c", (index(HX, substr(h, i, 1)) - 1) * 16 + index(HX, substr(h, i + 1, 1)) - 1); return o }
function ishex(h) { return h != "" && h !~ /[^0-9a-fA-F]/ && length(h) % 2 == 0 }
# a name as iw prints it: other bytes, a backslash and spaces at the ends as \xNN. As hex
function iwhex(s,  i, o, c, h) { o = ""; for (i = 1; i <= length(s); i++) { c = substr(s, i, 1); if (c == "\\" && substr(s, i + 1, 1) == "x" && ishex(substr(s, i + 2, 2))) { o = o tolower(substr(s, i + 2, 2)); i += 3 } else { h = hex(c); if (h == "") return ""; o = o h } } return o }
# what wpa_supplicant accepts: a name of 1 to 32 bytes; a password of 8 to 63 letters (WPA allows only printable ASCII), a
# 64-digit key, or "-" (open). Anything else in Onion'"'"'s file makes wpa_supplicant refuse the whole file
function ssid_ok(h) { return ishex(h) && length(h) <= 64 }
function secret_ok(s,  h, i, c) {
    if (s == "-") return 1
    h = tolower(substr(s, 2))
    if (substr(s, 1, 1) == "k") return length(h) == 64 && ishex(h)
    if (substr(s, 1, 1) != "p" || !ishex(h) || length(h) < 16 || length(h) > 126) return 0
    for (i = 1; i < length(h); i += 2) { c = (index(HX, substr(h, i, 1)) - 1) * 16 + index(HX, substr(h, i + 1, 1)) - 1; if (c < 32 || c > 126) return 0 }
    return 1 }
function trim(s) { sub(/^[ \t]+/, "", s); sub(/[ \t\r]+$/, "", s); return s }
function lastq(s,  i) { for (i = length(s); i > 1; i--) if (substr(s, i, 1) == "\"") return i; return 0 }
# a wpa_supplicant string value: "text" up to the LAST quote (as wpa_supplicant reads it), or hex. As hex; "" if unreadable
function strval(v,  e) {
    if (substr(v, 1, 1) == "\"") { e = lastq(v); return e > 2 ? hex(substr(v, 2, e - 2)) : "" }
    return ishex(v) ? tolower(v) : "" }
# Reads one line of Onion'"'"'s wpa_supplicant.conf. Fills HEAD[1..heads] (lines outside the networks) and for every network n:
# LINES[n, 1..NL[n]], B_SSID[n] (hex), B_SECRET[n] ("" if we cannot use it: WEP, enterprise, broken), B_FLAGS[n], B_PARK[n],
# B_DROP[n] (wpa_supplicant would refuse the whole file for it: a password shorter than 8 or longer than 63, a name over 32 bytes)
function conf_line(line,  t, k, v, p) {
    t = trim(line)
    if (!inblock) {
        if (t ~ /^network[ \t]*=[ \t]*\{/) { inblock = 1; n = ++blocks; NL[n] = 0; B_SSID[n] = ""; B_PSK[n] = ""; B_KM[n] = ""; B_BAD[n] = 0; B_PARK[n] = 0; B_DROP[n] = 0; B_FLAGS[n] = "-"; return }
        if (t != "" && t !~ /^#/) HEAD[++heads] = t
        return }
    if (t ~ /^\}/) { inblock = 0; finish(n); return }
    if (t == "" || t ~ /^#/) return
    LINES[n, ++NL[n]] = t
    p = index(t, "="); if (!p) return
    k = trim(substr(t, 1, p - 1)); v = trim(substr(t, p + 1))
    if (k == "ssid") { B_SSID[n] = strval(v); if (B_SSID[n] == "" || length(B_SSID[n]) > 64) B_DROP[n] = 1 } # unreadable or too long
    else if (k == "psk") B_PSK[n] = v
    else if (k == "key_mgmt") B_KM[n] = v
    else if (k == "scan_ssid" && v == "1") B_FLAGS[n] = "h"
    else if (k == "id_str" && v == "\"park\"") B_PARK[n] = 1
    else if (k ~ /^wep_key|^eap$|^identity$|^password$/) B_BAD[n] = 1
}
function finish(n,  v, e) {
    v = B_PSK[n]; B_SECRET[n] = ""
    if (substr(v, 1, 1) == "\"") { e = lastq(v); if (e - 2 < 8 || e - 2 > 63) B_DROP[n] = 1 } # as wpa_supplicant counts it: up to the last quote
    else if (v != "" && v !~ /^ext:/ && !(length(v) == 64 && ishex(v))) B_DROP[n] = 1
    if (B_BAD[n] || B_DROP[n] || B_SSID[n] == "" || !ssid_ok(B_SSID[n])) return
    if (substr(v, 1, 1) == "\"") { e = lastq(v); if (e > 2) B_SECRET[n] = "p" hex(substr(v, 2, e - 2)) }
    else if (length(v) == 64 && ishex(v)) B_SECRET[n] = "k" tolower(v)
    else if (v == "" && B_KM[n] == "NONE") B_SECRET[n] = "-"
    if (!secret_ok(B_SECRET[n])) B_SECRET[n] = ""
}
# (names are compared as text: a name like "4e65742031" in hex would otherwise be read as a number, 0151)
# the remembered list: L_LAST[s], L_SECRET[s], L_FLAGS[s] by ssid hex
function list_line(  s) { if (NF < 4 || !ssid_ok($2) || !secret_ok($3)) return; s = $2 ""; if (!(s in L_LAST)) ORDER[++lists] = s; L_LAST[s] = $1 + 0; L_SECRET[s] = $3; L_FLAGS[s] = $4 }
'

nets_lock() { # one change at a time (the start of park.sh and a join can meet). A lock older than 10 s is taken over
    mkdir -p "$NETS" 2>/dev/null
    nets_t=0; until mkdir "$NETS/.lock" 2>/dev/null; do nets_t=$((nets_t + 1)); [ $nets_t -gt 10 ] && { rm -rf "$NETS/.lock"; mkdir "$NETS/.lock" 2>/dev/null; break; }; sleep 1; done
    nets_held=1
    nets_ready # every change reads the list first: it must be there, also empty
}
nets_unlock() { [ "$nets_held" = 1 ] && rmdir "$NETS/.lock" 2>/dev/null; nets_held=0; } # wifi.sh also calls it when it is stopped
nets_same() { [ -f "$1" ] && [ -f "$2" ] || return 1; if command -v cmp >/dev/null 2>&1; then cmp -s "$1" "$2"; else [ "$(md5sum < "$1")" = "$(md5sum < "$2")" ]; fi; }
nets_newer() { nets_v=$(head -n 1 "$NETS/version" 2>/dev/null | tr -cd 0-9); [ -n "$nets_v" ] && [ "$nets_v" -gt "$NETS_VERSION" ]; } # a newer game's list
nets_save() { # $1: the new list, in a file next to it. Only a list that changed is written, and always whole (rename). Never a newer game's list
    if nets_newer; then rm -f "$1"; return 0; fi
    if nets_same "$1" "$NETS/networks"; then rm -f "$1"; return 0; fi
    chmod 600 "$1" 2>/dev/null; mv -f "$1" "$NETS/networks"
}
nets_ready() { [ -f "$NETS/networks" ] || { mkdir -p "$NETS" && : > "$NETS/networks"; } 2>/dev/null; } # awk reads it first: it must be there, also empty
nets_conf() { nets_ready; [ -f "$CONF" ] && cat "$CONF"; return 0; }

# nets_learn SSID_HEX VIA_PARK [NOW]: this Miyoo is online on SSID_HEX: remember it (or that it was just used).
# VIA_PARK 1: wpa_supplicant says it is on one of our own blocks (id_str=park): the password we have works, only the time
# changes. 0: it is on one of Onion's: its password comes from Onion's file
nets_learn() {
    case "$1" in ''|*[!0-9a-f]*) return 1 ;; esac
    nets_lock
    nets_conf | awk -v LIST="$NETS/networks" -v want="$1" -v park="$2" -v now="${3:-$(date +%s)}" -v max=$NETS_MAX "$NETS_AWK"'
        BEGIN { init() }
        FILENAME == LIST { list_line(); next }
        { conf_line($0) }
        END {
            found = (want in L_LAST)
            if (park != 1 || !found) { # the block it is on: Onion'"'"'s first, then ours
                pick = ""
                for (i = 1; i <= blocks && pick == ""; i++) if (B_SSID[i] == want && !B_PARK[i] && B_SECRET[i] != "") pick = i
                for (i = 1; i <= blocks && pick == ""; i++) if (B_SSID[i] == want && B_SECRET[i] != "") pick = i
                if (pick == "" && !found) exit 0 # not in either: nothing to learn (WEP, enterprise...)
                if (pick != "") { if (!found) ORDER[++lists] = want; L_SECRET[want] = B_SECRET[pick]; L_FLAGS[want] = B_FLAGS[pick] }
            }
            newest = 0; for (s in L_LAST) if (s != want && L_LAST[s] > newest) newest = L_LAST[s]
            if (!(want in L_LAST) || L_LAST[want] < newest || now - L_LAST[want] > 21600 || L_LAST[want] > now) L_LAST[want] = now # not every time: the files only change when the order does
            print_list()
        }
        function print_list(  i, s, n) { for (i = 1; i <= lists; i++) { s = ORDER[i]; if (s in L_LAST) print L_LAST[s], s, L_SECRET[s], L_FLAGS[s] } }
    ' "$NETS/networks" - 2>/dev/null > "$NETS/networks.new.$$" || :
    nets_keep "$NETS/networks.new.$$"
    nets_unlock
}
nets_keep() { # the newest NETS_MAX, most recent first, then saved. Sorted in awk: no sort -k (BusyBox's may not have it), and
    # nothing in a pipe whose failure would go unseen. An empty result never replaces the list
    [ -s "$1" ] || { rm -f "$1"; return 0; }
    awk -v max=$NETS_MAX 'NF >= 4 && $2 ~ /^[0-9a-f]+$/ { L[++n] = $0; T[n] = $1 + 0 }
        END { for (i = 2; i <= n; i++) for (k = i; k > 1 && T[k] > T[k - 1]; k--) { t = T[k]; T[k] = T[k - 1]; T[k - 1] = t; t = L[k]; L[k] = L[k - 1]; L[k - 1] = t }
              for (i = 1; i <= n && i <= max; i++) print L[i] }' "$1" > "$1.s" 2>/dev/null && [ -s "$1.s" ] && rm -f "$1" && nets_save "$1.s" && return 0
    rm -f "$1" "$1.s"
}
# nets_add FILE [NOW]: a join from the Wi-Fi screen worked. FILE: line 1 the name in hex, line 2 the secret as above, line 3 "h"
# when it was typed in with "Other..." (a hidden network: scan_ssid=1), or nothing. A remembered one keeps its "h"
nets_add() {
    nets_lock
    awk -v WANT="$1" -v now="${2:-$(date +%s)}" "$NETS_AWK"'
        BEGIN { init() }
        FILENAME == WANT { if (FNR == 1) want = $0; if (FNR == 2) secret = $0; if (FNR == 3 && $0 == "h") hidden = 1; next }
        { list_line() }
        END {
            if (!ssid_ok(want) || !secret_ok(secret)) { for (i = 1; i <= lists; i++) { s = ORDER[i]; print L_LAST[s], s, L_SECRET[s], L_FLAGS[s] } exit 0 }
            want = tolower(want)
            if (!(want in L_LAST)) { ORDER[++lists] = want; L_FLAGS[want] = "-" }
            if (hidden) L_FLAGS[want] = "h"
            L_LAST[want] = now; L_SECRET[want] = secret
            for (i = 1; i <= lists; i++) { s = ORDER[i]; print L_LAST[s], s, L_SECRET[s], L_FLAGS[s] }
        }' "$1" "$NETS/networks" > "$NETS/networks.new.$$" 2>/dev/null
    nets_keep "$NETS/networks.new.$$"
    nets_unlock
}
# nets_secret SSID_HEX: prints what we know for it (list first, then Onion's file), or nothing
nets_secret() {
    case "$1" in ''|*[!0-9a-f]*) return 1 ;; esac
    nets_conf | awk -v LIST="$NETS/networks" -v want="$1" "$NETS_AWK"'
        BEGIN { init() }
        FILENAME == LIST { list_line(); next }
        { conf_line($0) }
        END { if (want in L_SECRET) { print L_SECRET[want]; exit }
              for (i = 1; i <= blocks; i++) if (B_SSID[i] == want && B_SECRET[i] != "") { print B_SECRET[i]; exit } }
    ' "$NETS/networks" - 2>/dev/null
}
# nets_known: every network this Miyoo knows, in hex, one a line: remembered ones and the ones in Onion's file
nets_known() {
    nets_conf | awk -v LIST="$NETS/networks" "$NETS_AWK"'
        BEGIN { init() }
        FILENAME == LIST { list_line(); next }
        { conf_line($0) }
        END { for (i = 1; i <= lists; i++) if (!(ORDER[i] in seen)) { seen[ORDER[i]] = 1; print ORDER[i] }
              for (i = 1; i <= blocks; i++) if (B_SSID[i] != "" && !(B_SSID[i] in seen)) { seen[B_SSID[i]] = 1; print B_SSID[i] } }
    ' "$NETS/networks" - 2>/dev/null
}
# nets_forget SSID_HEX: out of the list and out of Onion's file
nets_forget() {
    case "$1" in ''|*[!0-9a-f]*) return 1 ;; esac
    nets_lock
    awk -v drop="$1" '$2 "" != drop ""' "$NETS/networks" > "$NETS/networks.new.$$" 2>/dev/null && nets_save "$NETS/networks.new.$$"
    nets_unlock
    nets_merge "$1"
}
# nets_merge [DROP_HEX]: writes Onion's file again with every remembered network: Onion's header lines, then Onion's own
# networks we don't have (priority 0, so one with a wrong password doesn't hold up the others), then ours, the most recently
# used first (highest priority), marked id_str="park". A copy of the old file stays in $CONF.park-bak. Only a file that
# changes is written, always whole (rename): a power cut leaves the old one or the new one.
nets_merge() {
    nets_newer && return 0 # a newer game's list: Onion's file stays as that game wrote it
    [ -f "$CONF" ] && [ -z "${1:-}" ] && [ ! -s "$NETS/networks" ] && return 0 # nothing remembered yet (a gift Miyoo): Onion's file stays exactly as it is
    nets_lock
    nets_new="$CONF.park-new.$$"
    nets_conf | awk -v LIST="$NETS/networks" -v drop="${1:-}" "$NETS_AWK"'
        BEGIN { init() }
        FILENAME == LIST { list_line(); next }
        { conf_line($0) }
        END {
            if (inblock) B_DROP[blocks] = 1 # cut off at the end (no "}"): wpa_supplicant would refuse it
            ctrl = upd = 0
            for (i = 1; i <= heads; i++) { if (HEAD[i] ~ /^ctrl_interface=/) ctrl = 1; if (HEAD[i] ~ /^update_config=/) upd = 1 }
            if (!ctrl) print "ctrl_interface=/var/run/wpa_supplicant"
            for (i = 1; i <= heads; i++) print (HEAD[i] ~ /^update_config=/ ? "update_config=1" : HEAD[i])
            if (!upd) print "update_config=1"
            for (i = 1; i <= blocks; i++) { # Onion'"'"'s own
                if (B_PARK[i] || B_DROP[i] || (drop != "" && B_SSID[i] == drop)) continue # B_DROP: wpa_supplicant would refuse the file
                if (B_SSID[i] != "" && (B_SSID[i] in L_SECRET) && L_SECRET[B_SSID[i]] == B_SECRET[i]) continue # the same as ours
                print "\nnetwork={"
                for (k = 1; k <= NL[i]; k++) if (LINES[i, k] !~ /^priority[ \t]*=/) print "\t" LINES[i, k]
                print "\tpriority=0\n}"
            }
            n = 0; for (i = 1; i <= lists; i++) if (ORDER[i] != drop) SORTED[++n] = ORDER[i]
            for (i = 2; i <= n; i++) for (k = i; k > 1 && L_LAST[SORTED[k]] > L_LAST[SORTED[k - 1]]; k--) { t = SORTED[k]; SORTED[k] = SORTED[k - 1]; SORTED[k - 1] = t }
            for (i = 1; i <= n; i++) {
                s = SORTED[i]; name = unhex(s); sec = L_SECRET[s]
                print "\nnetwork={"
                print (name ~ /^[ -~]+$/ && name !~ /["\\]/ ? "\tssid=\"" name "\"" : "\tssid=" s) # plain names readable (Onion shows them), others in hex
                if (sec == "-") print "\tkey_mgmt=NONE"
                else if (substr(sec, 1, 1) == "k") print "\tpsk=" substr(sec, 2)
                else print "\tpsk=\"" unhex(substr(sec, 2)) "\""
                if (L_FLAGS[s] ~ /h/) print "\tscan_ssid=1"
                print "\tpriority=" (n - i + 1)
                print "\tid_str=\"park\"\n}"
            }
        }' "$NETS/networks" - > "$nets_new" 2>/dev/null
    if nets_valid "$nets_new"; then
        if nets_same "$nets_new" "$CONF"; then rm -f "$nets_new"
        else
            [ -f "$CONF" ] && cp -f "$CONF" "$CONF.park-bak"
            chmod 600 "$nets_new" 2>/dev/null; sync; mv -f "$nets_new" "$CONF"; sync
        fi
    else
        echo "nets: not writing $CONF, the new one looked wrong"; rm -f "$nets_new"
    fi
    nets_unlock
}
nets_valid() { # ctrl_interface on top, update_config, every network opened and closed and with a name. Ours also with psk= or key_mgmt=NONE.
    # Every name 1-32 bytes, every password 8-63 or a 64-digit key: what wpa_supplicant needs to read the file at all
    awk 'function size(v,  e, i) { if (substr(v, 1, 1) == "\"") { e = 0; for (i = length(v); i > 1; i--) if (substr(v, i, 1) == "\"") { e = i; break } return e ? e - 2 : -1 }
                                  return v != "" && v !~ /[^0-9a-fA-F]/ && length(v) % 2 == 0 ? length(v) / 2 : -1 }
         NR == 1 && $0 !~ /^ctrl_interface=/ { bad = 1 }
         /^update_config=1$/ { upd = 1 }
         /^network=\{$/ { if (open) bad = 1; open = 1; ssid = key = 0; next }
         /^\tid_str="park"$/ { park = 1 }
         /^\}$/ { if (!open || !ssid || (park && !key)) bad = 1; open = park = 0; next }
         open && /^\tssid=/ { ssid = 1; n = size(substr($0, 7)); if (n < 1 || n > 32) bad = 1 }
         open && /^\tpsk=/ { v = substr($0, 6); n = size(v); if (v !~ /^ext:/ && (substr(v, 1, 1) == "\"" ? n < 8 || n > 63 : n != 32)) bad = 1 }
         open && (/^\tpsk=/ || /^\tkey_mgmt=/ || /^\twep_key/) { key = 1 }
         END { exit bad || open || !upd || NR == 0 }' "$1"
}
# nets_want_ok FILE: a join's file (line 1 the name in hex, line 2 the secret, line 3 "h" or nothing, see nets_add) is something
# wpa_supplicant takes. 1: the name isn't (or there is more), 2: the secret isn't. Read from the file, never from a command line
nets_want_ok() {
    awk "$NETS_AWK"'BEGIN { init(); r = 1 } NR == 1 { r = ssid_ok($0) ? 2 : 1 } NR == 2 && r == 2 { r = secret_ok($0) ? 0 : 2 }
        NR == 3 && r == 0 && $0 != "h" && $0 != "" { r = 1 } NR > 3 { r = 1 } END { exit r }' "$1" 2>/dev/null
}
# nets_wifi_on FILE...: Adam, 0151: a join in our Wi-Fi screen worked, so Onion's own Wi-Fi setting goes on for good (wifi.sh
# restore then leaves the chip on, and Onion shows Wi-Fi on). Onion 4.3 keeps it as "wifi": 0 or 1 in /mnt/SDCARD/system.json
# (/appconfigs/system.json is a link to it, which /customer/app/jsonval reads), and a copy for each Miyoo in
# .tmp_update/config/system/<id>.json that it copies over system.json at every start (runtime.sh load_settings), so both change.
# Only the number after "wifi": changes; every other byte stays (also no newline at the end, as Onion writes it). A file without
# exactly one "wifi", or with it on already, isn't touched. A copy of the old file goes to $NETS/onion-NAME.bak (never in a gift
# card: card-leave-out.txt), the new one is written next to it, checked, and renamed over it (as Onion's runtime.sh does: mv)
NETS_WIFI_AWK='BEGIN { RS = "\001" } { t = t $0 } END {
    if (NR != 1) exit 1
    c = t; if (gsub(/"wifi"[ \t\r\n]*:[ \t\r\n]*[0-9]+/, "", c) != 1) exit 1
    match(t, /"wifi"[ \t\r\n]*:[ \t\r\n]*[0-9]+/); m = substr(t, RSTART, RLENGTH); v = m; sub(/^"wifi"[ \t\r\n]*:[ \t\r\n]*/, "", v)
    if (v == "1") exit 2
    if (set) printf "%s%s1%s", substr(t, 1, RSTART - 1), substr(m, 1, length(m) - length(v)), substr(t, RSTART + RLENGTH)
    exit 0 }'
nets_wifi_on() {
    for nets_f in "$@"; do
        [ -f "$nets_f" ] || continue
        awk -v set=0 "$NETS_WIFI_AWK" "$nets_f" 2>/dev/null; [ $? = 0 ] || continue # 2: on already, 1: not a file we know how to change
        nets_t="$nets_f.park-new.$$"
        nets_r=1; awk -v set=1 "$NETS_WIFI_AWK" "$nets_f" > "$nets_t" 2>/dev/null && { awk -v set=0 "$NETS_WIFI_AWK" "$nets_t" 2>/dev/null; nets_r=$?; }
        if [ $nets_r = 2 ] && [ -s "$nets_t" ]; then # the new one has exactly one "wifi", and it is on
            mkdir -p "$NETS" 2>/dev/null; cp -f "$nets_f" "$NETS/onion-${nets_f##*/}.bak"
            sync; mv -f "$nets_t" "$nets_f"; sync
            echo "nets: Onion's Wi-Fi setting is on now in $nets_f"
        else
            echo "nets: not writing $nets_f, the new one looked wrong"; rm -f "$nets_t"
        fi
    done
    return 0
}
# nets_strhex: a value wpa_cli prints (get_network ID ssid: "text" or hex) as hex
nets_strhex() { awk "$NETS_AWK"'BEGIN { init() } NR == 1 { h = strval(trim($0)); if (h != "") print h }'; }
# nets_newest: the remembered network the Miyoo was on last, in hex
nets_newest() { awk '$2 ~ /^[0-9a-f]+$/ { if ($1 + 0 >= t) { t = $1 + 0; s = $2 } } END { if (s != "") print s }' "$NETS/networks" 2>/dev/null; }
# nets_selftest: whether this Miyoo's awk turns every byte into hex the right way (wifi.sh selftest prints it). If not, names
# with letters like é are only skipped (hex() gives ""), never written wrong
nets_selftest() {
    nets_r=$(printf 'caf\303\251 \377\200x\n' | awk "$NETS_AWK"'BEGIN { init() } { n = 0; for (k in ORD) n++; print n, hex($0), (unhex("636166c3a9") == substr($0, 1, 5)) }' 2>&1)
    echo "nets selftest: $nets_r (right: 255 636166c3a920ff8078 1)"
    [ "$nets_r" = "255 636166c3a920ff8078 1" ]
}

# nets_unhex HEX: the bytes (for wpa_cli). Only octal escapes go into printf's format, so nothing in it is ever run or read as %
nets_unhex() { printf "$(printf '%s' "$1" | awk "$NETS_AWK"'BEGIN { init() } { h = tolower($0); for (i = 1; i < length(h); i += 2) printf "\\%03o", (index(HX, substr(h, i, 1)) - 1) * 16 + index(HX, substr(h, i + 1, 1)) - 1 }')"; }
# nets_link: reads "iw dev wlan0 link", prints "name_hex signal" of the network it is on, or nothing
nets_link() { awk "$NETS_AWK"'BEGIN { init() } /^[ \t]*SSID: / { t = $0; sub(/^[ \t]*SSID: /, "", t); h = iwhex(t) } /^[ \t]*signal:/ { s = int($2) } END { if (h != "") print h, (s ? s : -50) }'; }
# nets_scan [HERE_HEX [SIGNAL [IN_USE_HEX...]]]: reads iw's scan output, prints the Wi-Fi screen's list: "signal kind flags name" a line.
#   signal  dBm; -999 for a remembered network that isn't nearby
#   kind    o open, s password, w WEP, e enterprise (w and e can't be joined here), - not nearby
#   flags   k remembered (or in Onion's file), c the one it is on, u remembered and in use (wpa_supplicant is joining it, or the
#           Miyoo was on it last and isn't on another now): it can't be forgotten, like c. - none of these
#   name    hex. Christmas Park's own Nearby rooms (XPark-...) and hidden names are left out; a name seen twice keeps its best signal
nets_scan() {
    { nets_known | sed 's/^/known /'; [ -n "$1" ] && echo "here $1 ${2:--50}"; for u in $3; do echo "use $u"; done; cat; } | awk "$NETS_AWK"'
        BEGIN { init() }
        $1 == "known" && NF == 2 { K[$2] = 1; next }
        $1 == "here" && NF == 3 { here = $2 ""; here_s = $3 + 0; next }
        $1 == "use" && NF == 2 { U[$2 ""] = 1; next }
        /^BSS / { out(); inb = 1; next }
        /^[ \t]+signal:/ { s = int($2) }
        /^[ \t]+last seen:/ { age = $3 + 0 }
        /^[ \t]+SSID: / { t = $0; sub(/^[ \t]+SSID: /, "", t); name = t }
        /^[ \t]+capability:/ && /Privacy/ { priv = 1 }
        /^[ \t]+(RSN|WPA):/ { rsn = 1 }
        /Authentication suites:/ { if (/802\.1X/ && !/PSK/) ent = 1 }
        END {
            out()
            if (here != "" && !(here in S)) { S[here] = here_s; KIND[here] = "s" }
            for (h in K) if (!(h in S)) { S[h] = -999; KIND[h] = "-" }
            for (h in S) print S[h], KIND[h], (h == here ? "c" : (h in K) && (h in U) ? "u" : (h in K) ? "k" : "-"), h
        }
        function out(  h, k) {
            if (inb && name != "" && age <= 30000) {
                h = iwhex(name)
                if (h !~ /^(00)+$/ && substr(h, 1, 12) != "585061726b2d") { # hidden (zeros) and XPark-
                    k = ent ? "e" : rsn ? "s" : priv ? "w" : "o"
                    if (!(h in S) || s > S[h]) { S[h] = s; KIND[h] = k }
                }
            }
            inb = 0; name = ""; s = -100; age = 0; priv = rsn = ent = 0
        }'
}
