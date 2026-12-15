#!/bin/sh
# Tests nets.sh (the remembered Wi-Fi networks, decision 0151) on the Mac with made-up files: no Miyoo, no real passwords.
# ./nets-test.sh prints every check and "all N passed", or what failed (and exits 1). DOCKER=1 also runs it in BusyBox (like the Miyoo).
cd "$(dirname "$0")" || exit 1
if [ "$DOCKER" = 1 ] && [ -z "$IN_BUSYBOX" ]; then
    docker run --rm -e IN_BUSYBOX=1 -v "$PWD/../..":/r -w /r/multiplayer/park busybox:1.31 sh nets-test.sh || exit 1
fi
here=$PWD
work=$(mktemp -d 2>/dev/null || mktemp -d -t nets) || exit 1
trap 'rm -rf "$work"' EXIT
CONF=$work/appconfigs/wpa_supplicant.conf NETS=$work/sd/christmas_park_wifi
mkdir -p "$work/appconfigs"
. "$here/nets.sh"
cd "$work" || exit 1 # a name or password that ran as shell code would make files here
ok=0; bad=0; tab=$(printf "\t")
check() { if eval "$2"; then ok=$((ok + 1)); echo "ok   $1"; else bad=$((bad + 1)); echo "FAIL $1"; echo "     $2"; fi; }
hexof() { printf '%s' "$1" | od -An -v -tx1 | tr -d ' \n'; }
onion() { # what Onion's Wi-Fi settings write: exactly one network
    printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n\nnetwork={\n\tssid="%s"\n\tpsk="%s"\n}\n' "$1" "$2" > "$CONF"
}
# What wpa_supplicant reads from the file, the way it reads it (config.c): a quoted value runs to the LAST quote, a # after
# that last quote starts a comment, anything else is hex. Prints "ssid_hex secret priority park" for every network.
wpa_reads() {
    awk "$NETS_AWK"'
        BEGIN { init() }
        { t = $0; sub(/^[ \t]+/, "", t); f = index(t, "\""); if (f) { l = lastq(t) } else l = 0; c = index(substr(t, l + 1), "#"); if (c) t = substr(t, 1, l + c - 1); t = trim(t) }
        t ~ /^network=\{/ { inn = 1; s = p = km = ""; pr = 0; pk = 0; next }
        t == "}" { print s, (p != "" ? p : km == "NONE" ? "-" : "?"), pr, pk; inn = 0; next }
        inn { k = substr(t, 1, index(t, "=") - 1); v = substr(t, index(t, "=") + 1)
              if (k == "ssid") s = strval(v); if (k == "psk") p = substr(v, 1, 1) == "\"" ? "p" strval(v) : "k" v; if (k == "key_mgmt") km = v
              if (k == "priority") pr = v; if (k == "id_str") pk = v == "\"park\"" }' "$CONF"
}
line_of() { wpa_reads | awk -v s="$(hexof "$1")" '$1 "" == s ""'; }
prio() { line_of "$1" | awk '{ print $3; exit }'; }
listed() { awk -v s="$(hexof "$1")" '$2 "" == s ""' "$NETS/networks" 2>/dev/null | grep -q .; }

echo "== 0. Nothing remembered yet (a new gift Miyoo)"
printf '# Onion\nctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n\nnetwork={\n  ssid="Their Home"\n  psk="their pass"\n}\n' > "$CONF"; cp "$CONF" "$work/before"
nets_merge
check "Onion's file isn't touched" 'cmp -s "$CONF" "$work/before" && [ ! -e "$CONF.park-bak" ]'
check "and nothing is remembered without being online" '[ ! -s "$NETS/networks" ]'

echo "== 1. Onion's file with one network, the Miyoo is online on it"
onion "URHome" "snow flake 42"
nets_learn "$(hexof URHome)" 0 1000
check "it is remembered" 'listed URHome'
check "with its password" '[ "$(awk "{ print \$3 }" "$NETS/networks")" = "p$(hexof "snow flake 42")" ]'
nets_merge
check "Onion's file still has it, once" '[ "$(wpa_reads | wc -l | tr -d " ")" = 1 ] && [ "$(line_of URHome | cut -d" " -f2)" = "p$(hexof "snow flake 42")" ]'
check "the header stays first" '[ "$(sed -n 1p "$CONF")" = "ctrl_interface=/var/run/wpa_supplicant" ] && grep -qx "update_config=1" "$CONF"'
check "a copy of the old file is kept" 'grep -q "^${tab}psk=\"snow flake 42\"" "$CONF.park-bak"'
check "the file is valid" 'nets_valid "$CONF"'

echo "== 2. Onion joins another network: it writes only that one"
weird_name='A'"'"'s "$(touch pw1)`touch pw2`\é' # 31 bytes: a Wi-Fi name has at most 32
weird_pass='p"a#s s$(reboot)`x`\n%s\\ '"'"'end'
onion "$weird_name" "$weird_pass"
check "(Onion's file has one network now)" '[ "$(wpa_reads | wc -l | tr -d " ")" = 1 ]'
nets_learn "$(hexof "$weird_name")" 0 2000
check "the new one is remembered" 'listed "$weird_name"'
check "the old one too" 'listed URHome'
nets_merge
check "both are back in Onion's file" '[ "$(wpa_reads | wc -l | tr -d " ")" = 2 ]'
check "the odd name reads back exactly" 'line_of "$weird_name" | grep -q .'
check "the odd password reads back exactly" '[ "$(line_of "$weird_name" | cut -d" " -f2)" = "p$(hexof "$weird_pass")" ]'
check "the odd name is written in hex (Onion's quotes can't hold it)" 'grep -q "^${tab}ssid=$(hexof "$weird_name")$" "$CONF"'
check "the plain name stays readable" 'grep -q "^${tab}ssid=\"URHome\"$" "$CONF"'
check "most recently used first: higher priority" '[ "$(prio "$weird_name")" -gt "$(prio URHome)" ]'
check "nothing ran: no shell code from a name or password" '[ ! -e "$work/pw1" ] && [ ! -e "$work/pw2" ]'
check "the backup is Onion's one-network file" '[ "$(grep -c "network={" "$CONF.park-bak")" = 1 ]'
check "valid" 'nets_valid "$CONF"'

echo "== 3. The same again changes nothing (no needless writes)"
cp "$CONF" "$work/before"; cp "$NETS/networks" "$work/list-before"
nets_learn "$(hexof "$weird_name")" 1 2100; nets_merge
check "Onion's file is the same" 'cmp -s "$CONF" "$work/before"'
check "the list is the same" 'cmp -s "$NETS/networks" "$work/list-before"'

echo "== 4. Back on the first one (wpa_supplicant says it is on our own block)"
nets_learn "$(hexof URHome)" 1 3000; nets_merge
check "now it is first" '[ "$(prio URHome)" -gt "$(prio "$weird_name")" ]'
check "its password didn't change" '[ "$(line_of URHome | cut -d" " -f2)" = "p$(hexof "snow flake 42")" ]'

echo "== 5. A password changed in Onion's settings for a network we know"
onion "URHome" "new password!"
nets_learn "$(hexof URHome)" 0 4000; nets_merge
check "the new password is remembered" '[ "$(line_of URHome | cut -d" " -f2)" = "p$(hexof "new password!")" ]'
check "only one URHome in the file" '[ "$(line_of URHome | wc -l | tr -d " ")" = 1 ]'
check "the other one is still there" 'line_of "$weird_name" | grep -q .'

echo "== 6. Onion wrote a network the Miyoo hasn't been online on yet: it is kept, below ours"
onion "Cafe Wifi" "maybe wrong"
nets_merge
check "Onion's own network is kept" 'line_of "Cafe Wifi" | grep -q .'
check "at priority 0, not marked as ours" '[ "$(line_of "Cafe Wifi" | cut -d" " -f3,4)" = "0 0" ]'
check "but not remembered" '! listed "Cafe Wifi"'
check "ours are back too" 'line_of URHome | grep -q . && line_of "$weird_name" | grep -q .'
nets_merge; cp "$CONF" "$work/before"; nets_merge
check "merging twice is the same as once" 'cmp -s "$CONF" "$work/before"'
check "it shows as known" 'nets_known | grep -qx "$(hexof "Cafe Wifi")"'
check "and Onion's password can be used" '[ "$(nets_secret "$(hexof "Cafe Wifi")")" = "p$(hexof "maybe wrong")" ]'

echo "== 7. Joined from the Wi-Fi screen: an open network and a hidden one from Onion"
printf '%s\n-\n' "$(hexof "Library Guest")" > "$work/want"
nets_add "$work/want" 5000; nets_merge
check "the open network is remembered" 'listed "Library Guest"'
check "and written with key_mgmt=NONE" '[ "$(line_of "Library Guest" | cut -d" " -f2)" = "-" ]'
check "it is the newest" '[ "$(prio "Library Guest")" -gt "$(prio URHome)" ]'
printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n\nnetwork={\n\tssid="Hidden Den"\n\tscan_ssid=1\n\tpsk=%s\n\tpriority=5\n}\n' \
    0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef > "$CONF"
nets_learn "$(hexof "Hidden Den")" 0 6000; nets_merge
check "a raw 64-digit key is kept as it was" '[ "$(line_of "Hidden Den" | cut -d" " -f2)" = "k0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef" ]'
check "hidden stays hidden (scan_ssid=1)" 'awk "/ssid=\"Hidden Den\"/ { f = 1 } f && /scan_ssid=1/ { ok = 1 } /^}/ { f = 0 } END { exit !ok }" "$CONF"'
check "Onion's old priority line is gone" '[ "$(grep -c "priority=5" "$CONF")" = 0 ]'
check "valid" 'nets_valid "$CONF"'

echo "== 8. Forget"
nets_forget "$(hexof URHome)"
check "out of the list" '! listed URHome'
check "out of Onion's file" '! line_of URHome | grep -q .'
check "the others stay" 'line_of "Library Guest" | grep -q . && line_of "Hidden Den" | grep -q . && line_of "$weird_name" | grep -q .'
onion "Cafe Wifi" "maybe wrong"; nets_merge; nets_forget "$(hexof "Cafe Wifi")"
check "forgetting Onion's own network takes it out of its file" '! line_of "Cafe Wifi" | grep -q .'
check "a forgotten one doesn't come back with the next merge" 'nets_merge; ! line_of URHome | grep -q .'
printf '%s\np%s\n' "$(hexof "Net 1")" "$(hexof "password 1")" > "$work/want"; nets_add "$work/want" 6500
printf '%s\np%s\n' "$(hexof "Net 2")" "$(hexof "password 2")" > "$work/want"; nets_add "$work/want" 6501; nets_forget "$(hexof "Net 1")"
check "forgetting a name whose hex looks like a number (4e65742031) keeps the others" 'listed "Net 2" && ! listed "Net 1"'
check "nets_forget refuses a name that isn't hex" '! nets_forget "\$(touch $work/pwned3)" && [ ! -e "$work/pwned3" ]'

echo "== 9. At most $NETS_MAX remembered: the oldest go"
i=1; while [ $i -le 25 ]; do printf '%s\np%s\n' "$(hexof "Net $i")" "$(hexof "password $i")" > "$work/want"; nets_add "$work/want" $((7000 + i)); i=$((i + 1)); done
nets_merge
check "$NETS_MAX in the list" '[ "$(wc -l < "$NETS/networks" | tr -d " ")" = $NETS_MAX ]'
check "the newest is there, the oldest isn't" 'listed "Net 25" && ! listed "Net 1" && ! listed URHome'
check "priorities $NETS_MAX down to 1" '[ "$(prio "Net 25")" = $NETS_MAX ] && [ "$(wpa_reads | awk "\$4 == 1" | sort -k3n | head -1 | cut -d" " -f3)" = 1 ]'
check "valid" 'nets_valid "$CONF"'

echo "== 10. Bad and missing files"
rm -f "$CONF"; rm -rf "$NETS"
nets_learn "$(hexof Nowhere)" 0 9000
check "no files: nothing learned, no error" '[ ! -s "$NETS/networks" ]'
printf '%s\np%s\n' "$(hexof "First Net")" "$(hexof "first pass")" > "$work/want"; nets_add "$work/want" 9100; nets_merge
check "a Miyoo without Onion's file gets a whole new one" 'nets_valid "$CONF" && line_of "First Net" | grep -q .'
printf 'garbage line\n9 zz p00 -\n1 41 x -\n' >> "$NETS/networks"
nets_merge
check "broken lines in the list are skipped" 'nets_valid "$CONF" && [ "$(wpa_reads | wc -l | tr -d " ")" = 1 ]'
printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\nnetwork={\n\tssid="Half\n' > "$CONF"; cp "$CONF" "$work/half"
nets_merge
check "a half-written network in Onion's file is dropped, the rest written" 'nets_valid "$CONF" && line_of "First Net" | grep -q .'
printf 'ctrl_interface=/var/run/wpa_supplicant\r\nupdate_config=1\r\n\r\nnetwork={\r\n\tssid="Windows"\r\n\tpsk="crlf pass"\r\n}\r\n' > "$CONF"
nets_learn "$(hexof Windows)" 0 9200; nets_merge
check "Windows line ends are read too" '[ "$(line_of Windows | cut -d" " -f2)" = "p$(hexof "crlf pass")" ]'
printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\nnetwork={\n\tssid="Old WEP"\n\tkey_mgmt=NONE\n\twep_key0="abcde"\n}\n' > "$CONF"
nets_learn "$(hexof "Old WEP")" 0 9300; nets_merge
check "a WEP network isn't remembered (we can't write it back right)" '! listed "Old WEP"'
check "but Onion's block for it is kept as it was" 'grep -q "wep_key0=\"abcde\"" "$CONF" && nets_valid "$CONF"'

echo "== 12. What the Wi-Fi screen gets (made-up iw output)"
check "nets_unhex gives the odd password back byte for byte" '[ "$(hexof "$(nets_unhex "$(hexof "$weird_pass")")")" = "$(hexof "$weird_pass")" ]'
check "and an odd name" '[ "$(hexof "$(nets_unhex "$(hexof "$weird_name")")")" = "$(hexof "$weird_name")" ]'
printf 'Connected to 11:22:33:44:55:66 (on wlan0)\n\tSSID: \\x20Space\\x5cSlash caf\\xc3\\xa9\\x20\n\tfreq: 2437\n\tsignal: -48 dBm\n' > "$work/link"
check "nets_link reads iw's escaped name and the signal" '[ "$(nets_link < "$work/link")" = "$(hexof " Space\\Slash café ") -48" ]'
rm -rf "$NETS"; onion "URHome" "snow flake 42"; nets_learn "$(hexof URHome)" 0 100
printf '%s\np%s\n' "$(hexof "Far Away Net")" "$(hexof "pw123456")" > "$work/want"; nets_add "$work/want" 50
cat > "$work/scan" <<'S'
BSS aa:aa:aa:aa:aa:01(on wlan0) -- associated
	freq: 2437
	signal: -45.00 dBm
	last seen: 10 ms ago
	SSID: URHome
	capability: ESS Privacy ShortSlotTime (0x0411)
	RSN:	 * Version: 1
		 * Authentication suites: PSK
BSS aa:aa:aa:aa:aa:02(on wlan0)
	signal: -71.00 dBm
	last seen: 200 ms ago
	SSID: URHome
	capability: ESS Privacy (0x0411)
	RSN:	 * Version: 1
BSS aa:aa:aa:aa:aa:03(on wlan0)
	signal: -60.00 dBm
	last seen: 100 ms ago
	SSID: Neighbour\x27s "Net"
	capability: ESS Privacy (0x0411)
	WPA:	 * Version: 1
BSS aa:aa:aa:aa:aa:04(on wlan0)
	signal: -80.00 dBm
	last seen: 100 ms ago
	SSID: Library Guest
	capability: ESS (0x0401)
BSS aa:aa:aa:aa:aa:05(on wlan0)
	signal: -50.00 dBm
	last seen: 100 ms ago
	SSID: XPark-A3-1f2
	capability: ESS Privacy (0x0411)
	RSN:	 * Version: 1
BSS aa:aa:aa:aa:aa:06(on wlan0)
	signal: -55.00 dBm
	last seen: 100 ms ago
	SSID: \x00\x00\x00\x00
	capability: ESS Privacy (0x0411)
BSS aa:aa:aa:aa:aa:07(on wlan0)
	signal: -65.00 dBm
	last seen: 100 ms ago
	SSID: School
	capability: ESS Privacy (0x0411)
	RSN:	 * Version: 1
		 * Authentication suites: IEEE 802.1X
BSS aa:aa:aa:aa:aa:08(on wlan0)
	signal: -66.00 dBm
	last seen: 100 ms ago
	SSID: Old Router
	capability: ESS Privacy (0x0411)
BSS aa:aa:aa:aa:aa:09(on wlan0)
	signal: -40.00 dBm
	last seen: 95000 ms ago
	SSID: Gone Long Ago
	capability: ESS (0x0401)
S
nets_scan "$(hexof URHome)" -45 < "$work/scan" > "$work/nets"
row() { awk -v h="$(hexof "$1")" '$4 "" == h "" { print $1, $2, $3 }' "$work/nets"; }
check "the one it is on: strongest signal, marked" '[ "$(row URHome)" = "-45 s c" ]'
check "a remembered one far away" '[ "$(row "Far Away Net")" = "-999 - k" ]'
check "an odd name with a password" '[ "$(row "Neighbour'"'"'s \"Net\"")" = "-60 s -" ]'
check "an open one" '[ "$(row "Library Guest")" = "-80 o -" ]'
check "enterprise and WEP are marked" '[ "$(row School)" = "-65 e -" ] && [ "$(row "Old Router")" = "-66 w -" ]'
check "our own rooms, hidden names and old results are left out" '[ -z "$(row XPark-A3-1f2)" ] && ! grep -q " 00000000$" "$work/nets" && [ -z "$(row "Gone Long Ago")" ]'
check "each name once" '[ "$(wc -l < "$work/nets" | tr -d " ")" = 6 ]'
printf "" | nets_scan "$(hexof URHome)" -52 > "$work/nets"
check "on a network the scan missed, it is still listed" '[ "$(row URHome)" = "-52 s c" ]'

echo "== 13. The list is never lost"
rm -rf "$NETS"; onion "URHome" "snow flake 42"
printf '%s\np%s\n' "$(hexof "First Join")" "$(hexof "first pass")" > "$work/want"; nets_add "$work/want" 100
check "a join with no list yet (a gift Miyoo) is remembered" 'listed "First Join"'
nets_merge
check "and goes into Onion's file, next to Onion's own" 'line_of "First Join" | grep -q . && line_of URHome | grep -q . && nets_valid "$CONF"'
mkdir -p "$work/bin"; printf '#!/bin/sh\nexit 1\n' > "$work/bin/sort"; chmod +x "$work/bin/sort"; cp "$NETS/networks" "$work/list-before"
PATH="$work/bin:$PATH" nets_learn "$(hexof URHome)" 0 200
check "a sort that fails (BusyBox's may not know -k) can't empty the list" 'listed "First Join" && listed URHome'
PATH="$work/bin:$PATH" nets_add "$work/want" 300
check "nor a join" '[ "$(wc -l < "$NETS/networks" | tr -d " ")" = 2 ]'
cp "$NETS/networks" "$work/list-before"
printf '' > "$work/keep"; nets_keep "$work/keep"
check "an empty new list never replaces the old one" 'cmp -s "$NETS/networks" "$work/list-before" && [ ! -e "$work/keep" ] && [ ! -e "$work/keep.s" ]'
printf 'nothing\n' > "$work/keep"; nets_keep "$work/keep"
check "nor one with only broken lines" 'cmp -s "$NETS/networks" "$work/list-before"'

echo "== 14. Only what wpa_supplicant reads goes into Onion's file"
onion "Short Pass" "short"
nets_learn "$(hexof "Short Pass")" 0 400; nets_merge
check "a password under 8 letters isn't remembered" '! listed "Short Pass"'
check "and its block leaves Onion's file (wpa_supplicant would refuse the whole file for it)" '! grep -q "psk=\"short\"" "$CONF" && nets_valid "$CONF" && line_of "First Join" | grep -q .'
check "a copy of the old file is kept" 'grep -q "psk=\"short\"" "$CONF.park-bak"'
long=$(printf '%064d' 0)x
onion "Long Pass" "$long"; nets_learn "$(hexof "Long Pass")" 0 500; nets_merge
check "nor one over 63" '! listed "Long Pass" && ! grep -q "Long Pass" "$CONF" && nets_valid "$CONF"'
printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\nnetwork={\n\tssid="%s"\n\tpsk="long enough"\n}\n' "A Name That Is Longer Than 32 Bytes" > "$CONF"
nets_learn "$(hexof "A Name That Is Longer Than 32 Bytes")" 0 600; nets_merge
check "nor a name over 32 bytes" '! listed "A Name That Is Longer Than 32 Bytes" && ! grep -q "Longer Than" "$CONF" && nets_valid "$CONF"'
printf '600 %s p%s -\n601 %s p%s -\n602 %s k%s -\n' "$(hexof "Bad 1")" "$(hexof "short")" "$(hexof "Bad 2")" "$(printf 'tab\there12' | od -An -v -tx1 | tr -d ' \n')" \
    "$(hexof "Bad 3")" 0123456789abcdef >> "$NETS/networks"
nets_merge
check "bad lines in the list are skipped: short, a tab, a short key" '! grep -q "Bad [123]" "$CONF" && ! grep -q "ssid=$(hexof "Bad 2")" "$CONF" && nets_valid "$CONF"'
for wrong in 'psk="short"' 'psk=0123' 'ssid="A Name That Is Longer Than 32 Bytes"' 'ssid=""'; do
    printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\nnetwork={\n\tssid="Ok"\n\tpsk="long enough"\n\t%s\n}\n' "$wrong" > "$work/bad.conf"
    check "nets_valid refuses $wrong" '! nets_valid "$work/bad.conf"'
done
printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\nnetwork={\n\tssid=4f6b\n\tpsk="exactly8"\n}\nnetwork={\n\tssid="Ok2"\n\tpsk=%s\n}\n' \
    0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef > "$work/good.conf"
check "and takes a hex name, 8 letters and a 64-digit key" 'nets_valid "$work/good.conf"'

echo "== 15. What a join takes (wifi.want)"
want() { printf '%s\n%s\n' "$1" "$2" > "$work/w"; nets_want_ok "$work/w"; echo $?; }
check "a name and a password" '[ "$(want "$(hexof Home)" "p$(hexof "pass word")")" = 0 ]'
check "open, and a 64-digit key" '[ "$(want "$(hexof Home)" -)" = 0 ] && [ "$(want "$(hexof Home)" k0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef)" = 0 ]'
check "not extra words for wpa_cli" '[ "$(want "$(hexof Home)" "pdeadbeef ; reboot")" = 2 ] && [ "$(want "$(hexof Home)" "k0123 extra")" = 2 ]'
check "not a short key, a short password, other letters" '[ "$(want "$(hexof Home)" k0123)" = 2 ] && [ "$(want "$(hexof Home)" "p$(hexof short)")" = 2 ] && [ "$(want "$(hexof Home)" p0a0a0a0a0a0a0a0a0a)" = 2 ]'
check "not a bad name" '[ "$(want "zz" -)" = 1 ] && [ "$(want "" -)" = 1 ] && [ "$(want "$(hexof "A Name That Is Longer Than 32 Bytes")" -)" = 1 ]'
check "nothing at all" 'printf "" > "$work/w"; ! nets_want_ok "$work/w"'

echo "== 16. Forget leaves the network in use alone (wifi.sh in_use)"
check "wpa_cli's name in quotes, as hex" '[ "$(printf "\"Adam'"'"'s \"iPhone\"\"\n" | nets_strhex)" = "$(hexof "Adam'"'"'s \"iPhone\"")" ]'
check "and in hex" '[ "$(printf "4f6b\n" | nets_strhex)" = 4f6b ]'
rm -rf "$NETS"; onion "URHome" "snow flake 42"; nets_learn "$(hexof URHome)" 0 100
printf '%s\np%s\n' "$(hexof Hotspot)" "$(hexof "pw123456")" > "$work/want"; nets_add "$work/want" 200
printf '%s\np%s\n' "$(hexof Old)" "$(hexof "pw123456")" > "$work/want"; nets_add "$work/want" 50
check "the one it was on last" '[ "$(nets_newest)" = "$(hexof Hotspot)" ]'
printf 'BSS aa:aa:aa:aa:aa:01(on wlan0)\n\tsignal: -50.00 dBm\n\tlast seen: 10 ms ago\n\tSSID: Hotspot\n\tcapability: ESS Privacy (0x0411)\n\tRSN:\t * Version: 1\n' > "$work/scan"
nets_scan "" "" "$(hexof Hotspot) $(hexof Nowhere)" < "$work/scan" > "$work/nets"
check "in a drop (not online) it shows as in use, not as forgettable" '[ "$(row Hotspot)" = "-50 s u" ] && [ "$(row Old)" = "-999 - k" ]'
check "an unknown network is never marked in use" '[ -z "$(row Nowhere)" ]'

echo "== 17. An awk that can't read every byte (BusyBox 1.20?) skips such names, never writes them wrong"
check "this awk reads every byte (on a Miyoo: wifi.sh selftest)" 'nets_selftest >/dev/null'
check "a byte awk can't map gives no hex at all" '[ "$(printf "caf\303\251\n" | awk "$NETS_AWK"'"'"'BEGIN { init(); delete ORD[sprintf("%c", 195)] } { print "[" hex($0) "]" iwhex($0) "]" }'"'"')" = "[]]" ]'

echo "== 18. Other...: a hidden network typed in on the Wi-Fi screen"
rm -rf "$NETS"; onion "URHome" "snow flake 42"; nets_learn "$(hexof URHome)" 0 100
printf '%s\np%s\nh\n' "$(hexof "Den Hidden")" "$(hexof "secret den 9")" > "$work/want"
check "wifi.want with h is taken" 'nets_want_ok "$work/want"'
nets_add "$work/want" 200; nets_merge
check "it is remembered as hidden" '[ "$(awk -v s="$(hexof "Den Hidden")" "\$2 \"\" == s \"\" { print \$3, \$4 }" "$NETS/networks")" = "p$(hexof "secret den 9") h" ]'
check "and written with scan_ssid=1" 'awk "/ssid=\"Den Hidden\"/ { f = 1 } f && /scan_ssid=1/ { ok = 1 } /^}/ { f = 0 } END { exit !ok }" "$CONF" && nets_valid "$CONF"'
check "the other one isn't hidden" '! awk "/ssid=\"URHome\"/ { f = 1 } f && /scan_ssid=1/ { ok = 1 } /^}/ { f = 0 } END { exit !ok }" "$CONF"'
printf '%s\n=\n' "$(hexof "Den Hidden")" > "$work/want2"; printf '%s\np%s\n' "$(hexof "Den Hidden")" "$(hexof "secret den 9")" > "$work/want2"; nets_add "$work/want2" 300
check "joined again from the list (no h), it stays hidden" '[ "$(awk -v s="$(hexof "Den Hidden")" "\$2 \"\" == s \"\" { print \$4 }" "$NETS/networks")" = h ]'
printf '%s\n-\nh\n' "$(hexof "Open Den")" > "$work/want"; nets_add "$work/want" 400; nets_merge
check "an open hidden one: key_mgmt=NONE and scan_ssid=1" '[ "$(line_of "Open Den" | cut -d" " -f2)" = "-" ] && awk "/ssid=\"Open Den\"/ { f = 1 } f && /scan_ssid=1/ { ok = 1 } /^}/ { f = 0 } END { exit !ok }" "$CONF"'
check "wifi.want: line 3 only h or nothing, no fourth line" '[ "$(want "$(hexof Home)" "-
h")" = 0 ] && [ "$(want "$(hexof Home)" "-
x")" = 1 ] && [ "$(want "$(hexof Home)" "-
h
more")" = 1 ]'
check "a name over 32 bytes from the keyboard is refused" '[ "$(want "$(hexof "A Name That Is Longer Than 32 Bytes")" "-
h")" = 1 ]'

echo "== 19. Onion's own Wi-Fi setting (nets_wifi_on)"
sysj=$work/sd/system.json devj=$work/sd/config/system/ABC123.json; mkdir -p "$work/sd/config/system"
onion_json() { # Onion 4.3's system.json as MainUI writes it: tabs, and no newline at the end
    printf '{\n\t"vol":\t2,\n\t"keymap":\t"L2,L,R2,R,X,A,B,Y",\n\t"mute":\t0,\n\t"theme":\t"/mnt/SDCARD/Themes/3DS mini by MarsTaco/",\n\t"wifi":\t%s,\n\t"fontsize":\t24\n}' "$1"
}
onion_json 0 > "$sysj"; onion_json 0 > "$devj"; onion_json 1 > "$work/want-on"
rm -f "$NETS"/onion-*.bak
nets_wifi_on "$sysj" "$devj" "$work/sd/not-there.json" > /dev/null
check "system.json: wifi 1 now, every other byte the same" 'cmp -s "$sysj" "$work/want-on"'
check "this Miyoo's own copy too (Onion copies it over system.json at every start)" 'cmp -s "$devj" "$work/want-on"'
check "backups of both, as they were" 'onion_json 0 | cmp -s - "$NETS/onion-system.json.bak" && onion_json 0 | cmp -s - "$NETS/onion-ABC123.json.bak"'
check "no half-written files left" '[ -z "$(ls "$work/sd" "$work/sd/config/system" | grep park-new)" ] && [ ! -e "$work/sd/not-there.json" ]'
cp "$sysj" "$work/before"; rm -f "$NETS"/onion-*.bak
nets_wifi_on "$sysj" > /dev/null
check "on already: not touched, no new backup" 'cmp -s "$sysj" "$work/before" && [ ! -e "$NETS/onion-system.json.bak" ]'
printf '{\n\t"vol":\t2\n}\n' > "$work/sd/nowifi.json"; cp "$work/sd/nowifi.json" "$work/before"
printf '{\n\t"wifi":\t0,\n\t"wifi":\t0\n}\n' > "$work/sd/twice.json"; cp "$work/sd/twice.json" "$work/before2"
nets_wifi_on "$work/sd/nowifi.json" "$work/sd/twice.json" > /dev/null
check "a file without \"wifi\", or with two, isn't touched" 'cmp -s "$work/sd/nowifi.json" "$work/before" && cmp -s "$work/sd/twice.json" "$work/before2"'
printf '{"vol": 5, "wifi" : 0, "x": "wifi"}\r\n' > "$work/sd/oneline.json"; nets_wifi_on "$work/sd/oneline.json" > /dev/null
printf '{"vol": 5, "wifi" : 1, "x": "wifi"}\r\n' > "$work/oneline-want"
check "other spacing and Windows line ends: only the number changes" 'cmp -s "$work/sd/oneline.json" "$work/oneline-want"'

echo "== 21. A list from a newer game (decision 0156): left alone, and Onion's file too"
onion "Older Home" "older pass 1"; nets_merge
printf '%s\np%s\n' "$(hexof "Kept Net")" "$(hexof "kept pass 1")" > "$work/want"; nets_add "$work/want" 7000; nets_merge
cp "$NETS/networks" "$work/list-before"; cp "$CONF" "$work/conf-before"
check "no version file: version 1, this layout" '! nets_newer && [ ! -e "$NETS/version" ]'
echo 2 > "$NETS/version"
check "version 2 is newer" 'nets_newer'
printf '%s\np%s\n' "$(hexof "New Net")" "$(hexof "new pass 1")" > "$work/want"; nets_add "$work/want" 7100; nets_learn "$(hexof "Kept Net")" 1 99999; nets_forget "$(hexof "Kept Net")"; nets_merge
check "the newer list isn't written" 'cmp -s "$NETS/networks" "$work/list-before" && ! ls "$NETS" | grep -q "networks.new"'
check "Onion's file isn't rewritten from it" 'cmp -s "$CONF" "$work/conf-before"'
check "what it remembers can still be read" '[ "$(nets_secret "$(hexof "Kept Net")")" = "p$(hexof "kept pass 1")" ]'
echo 1 > "$NETS/version"
nets_add "$work/want" 7100
check "version 1 written out: changes again" 'listed "New Net"'
rm -f "$NETS/version"

echo "== 20. wifi.sh connect and restore on a made-up Miyoo: Onion's setting changes only after a join that worked"
mk() { mkdir -p "$(dirname "$1")"; cat > "$1"; chmod +x "$1"; }
fake_miyoo() { # $1: ok or fail. A Miyoo on its hotspot (block 0), with Wi-Fi off in Onion
    R=$work/miyoo; rm -rf "$R"; F=$R/fake; mkdir -p "$F" "$R/bin" "$R/tmp/park" "$R/mnt/SDCARD/.tmp_update/config/system"
    echo "$1" > "$F/mode"; echo COMPLETED > "$F/state"; echo 0 > "$F/id"; : > "$F/axp"
    onion_json 0 > "$R/mnt/SDCARD/system.json"; onion_json 0 > "$R/mnt/SDCARD/.tmp_update/config/system/ABC123.json"
    mk "$R/mnt/SDCARD/miyoo/app/wpa_cli" <<'W'
#!/bin/sh
shift 2; d=$FAKE
case $1 in
status) echo "wpa_state=$(cat $d/state)"; echo "id=$(cat $d/id)"; [ "$(cat $d/id)" = 0 ] && echo id_str=park ;;
add_network) echo 1 ;;
select_network) if [ "$2" = 1 ] && [ "$(cat $d/mode)" = fail ]; then echo DISCONNECTED > $d/state; else echo COMPLETED > $d/state; echo "$2" > $d/id; fi; echo OK ;;
list_networks) [ "$(cat $d/state)" = DISCONNECTED ] && printf '1\tx\tany\t[TEMP-DISABLED]\n'; echo ;;
get_network) echo '"Hotspot"' ;;
*) echo OK ;;
esac
W
    mk "$R/mnt/SDCARD/miyoo/app/wpa_supplicant" <<'W'
#!/bin/sh
W
    mk "$R/mnt/SDCARD/.tmp_update/bin/iw" <<'W'
#!/bin/sh
[ "$3" = link ] || exit 0
[ "$(cat $FAKE/state)" = COMPLETED ] || { echo "Not connected."; exit 0; }
if [ "$(cat $FAKE/id)" = 1 ]; then n="Den Hidden"; else n=Hotspot; fi
printf 'Connected to aa:bb:cc:dd:ee:ff (on wlan0)\n\tSSID: %s\n\tsignal: -50 dBm\n' "$n"
W
    mk "$R/mnt/SDCARD/.tmp_update/bin/read_uuid" <<'W'
#!/bin/sh
echo ABC123
W
    mk "$R/customer/app/jsonval" <<'W'
#!/bin/sh
sed -n "s/.*\"$1\"[^0-9]*\([0-9][0-9]*\).*/\1/p" "$PARK_TEST_ROOT/mnt/SDCARD/system.json" | head -n 1
W
    mk "$R/customer/app/axp_test" <<'W'
#!/bin/sh
echo "$1" >> $FAKE/axp
W
    mk "$R/bin/ifconfig" <<'W'
#!/bin/sh
[ "$*" = wlan0 ] && printf 'wlan0     Link encap:Ethernet\n          inet addr:192.168.1.9  Bcast:192.168.1.255\n'
exit 0
W
    mk "$R/bin/pgrep" <<'W'
#!/bin/sh
case "$*" in *hostapd*|*retroarch*) exit 1 ;; esac
exit 0
W
    for c in killall udhcpc sleep insmod; do printf '#!/bin/sh\nexit 0\n' | mk "$R/bin/$c"; done
    printf 'ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n\nnetwork={\n\tssid="Hotspot"\n\tpsk="hotspot pass"\n}\n' > "$R/wpa.conf"
    cp "$R/mnt/SDCARD/system.json" "$work/sys-before"; cp "$R/wpa.conf" "$work/conf-before"
    printf '%s\np%s\nh\n' "$(hexof "Den Hidden")" "$(hexof "secret den 9")" > "$R/tmp/park/wifi.want"
}
miyoo() { FAKE=$F PARK_TEST_ROOT=$R CONF=$R/wpa.conf NETS=$R/nets PATH="$R/bin:$PATH" sh "$here/wifi.sh" "$@" >> "$R/log" 2>&1; }
fake_miyoo fail; miyoo connect
check "a wrong password: it says so and goes back to the hotspot" '[ "$(cat "$R/tmp/park/status")" = fail ] && [ "$(cat "$R/tmp/park/wifi.why")" = password ] && [ "$(cat "$F/id")" = 0 ]'
check "Onion's setting and its copy are untouched, no backup" 'cmp -s "$R/mnt/SDCARD/system.json" "$work/sys-before" && cmp -s "$R/mnt/SDCARD/.tmp_update/config/system/ABC123.json" "$work/sys-before" && [ -z "$(ls "$R/nets" 2>/dev/null | grep onion)" ]'
check "nothing remembered, Onion's Wi-Fi file the same" '[ ! -s "$R/nets/networks" ] && cmp -s "$R/wpa.conf" "$work/conf-before" && [ ! -e "$R/tmp/park/wifi.keep" ]'
miyoo restore
check "and at the end the chip goes off again, as Onion had it" '[ "$(cat "$F/axp")" = wifioff ] && cmp -s "$R/mnt/SDCARD/system.json" "$work/sys-before"'
fake_miyoo ok; miyoo remember
check "opening the game (remember) never changes Onion's setting" 'cmp -s "$R/mnt/SDCARD/system.json" "$work/sys-before"'
miyoo connect
check "a join that worked: ok, and the hidden network is remembered" '[ "$(cat "$R/tmp/park/status")" = ok ] && [ "$(awk -v s="$(hexof "Den Hidden")" "\$2 \"\" == s \"\" { print \$4 }" "$R/nets/networks")" = h ]'
check "with scan_ssid=1 in Onion's file" 'CONF=$R/wpa.conf; awk "/ssid=\"Den Hidden\"/ { f = 1 } f && /scan_ssid=1/ { ok = 1 } /^}/ { f = 0 } END { exit !ok }" "$R/wpa.conf"'
check "Onion's Wi-Fi setting is on now, in system.json and this Miyoo's copy" 'cmp -s "$R/mnt/SDCARD/system.json" "$work/want-on" && cmp -s "$R/mnt/SDCARD/.tmp_update/config/system/ABC123.json" "$work/want-on"'
check "backups kept, as they were" 'cmp -s "$R/nets/onion-system.json.bak" "$work/sys-before" && cmp -s "$R/nets/onion-ABC123.json.bak" "$work/sys-before"'
onion_json 0 > "$R/mnt/SDCARD/system.json" # something of Onion's writes the old setting back while the game is open
miyoo restore
check "restore puts it on again and leaves the chip on" 'cmp -s "$R/mnt/SDCARD/system.json" "$work/want-on" && [ ! -s "$F/axp" ]'
check "the password never reaches the log" '! grep -q "secret den" "$R/log" && ! grep -q "$(hexof "secret den 9")" "$R/log"'

echo "== 11. Never in a gift card"
grep -Ev '^(#|[[:space:]]*$)' "$here/../../tools/miyoo/card-leave-out.txt" | tr -d '\r' > "$work/out"
check "make-card leaves the remembered networks out" '[ -z "$(printf "Saves/CurrentProfile/christmas_park_wifi/networks\nSaves/CurrentProfile/christmas_park_wifi\nSaves/CurrentProfile/christmas_park_wifi/.lock\nchristmas_park_wifi/networks\nSaves/CurrentProfile/christmas_park_wifi/onion-system.json.bak\n" | grep -Evi -f "$work/out")" ]'
# The gift's system.json (decision 0161): Wi-Fi off on a plain card, on with --ssh. This runs make-card-legacy.sh's own
# want_system (miyoo-kit's card equals it, decision 0162; the kit's equivalence tests 10.1 and 10.2 check that).
sed -n '/^want_system() {/,/^}/p' "$here/../../tools/miyoo/make-card-legacy.sh" > "$work/want_system.sh"
gift_wifi() {  # gift_wifi <setup's wifi> <--ssh: 0 or 1>: prints the card's "wifi" value
    mkdir -p "$work/gs" && printf '{\n\t"vol":\t2,\n\t"mute":\t1,\n\t"wifi":\t%s,\n\t"theme":\t"/mnt/SDCARD/Themes/Old/"\n}' "$1" > "$work/gs/system.json"
    (SRC=$work/gs SSH=$2 THEME=New; . "$work/want_system.sh"; want_system) | tr -d '\t' | sed -n 's/^"wifi":\([0-9]*\),$/\1/p'
}
check "make-card-legacy.sh has its want_system to test" 'grep -q "^want_system() {" "$work/want_system.sh"'
check "a gift card (no --ssh) has Wi-Fi off, even when the setup's was on" '[ "$(gift_wifi 1 0)" = 0 ]'
check "an --ssh card has Wi-Fi on, even when the setup's was off" '[ "$(gift_wifi 0 1)" = 1 ]'
check "make-card never copies a Miyoo's own system.json" 'grep -qxF "^system\\.json\$" "$work/out"'
check "the build never copies it" '! grep -q christmas_park_wifi "$here/build.sh" "$here/device/deploy.sh"'

echo "$ok passed, $bad failed"
[ $bad = 0 ] || exit 1
echo "all $ok passed"
