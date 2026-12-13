#!/bin/sh
# Runs on a Miyoo, started by the core in the background. Links the Miyoos directly, without a router.
#   wifi.sh host NAME     opens the Wi-Fi network NAME
#   wifi.sh scan          keeps /tmp/park/rooms up to date: "signal name" for every Christmas Park network nearby
#   wifi.sh join NAME     joins it
#   wifi.sh lan           makes sure this Miyoo is on its normal Wi-Fi, for home Wi-Fi and far away games
#   wifi.sh off           unlinks from the other Miyoos
#   wifi.sh restore       puts the normal Wi-Fi back the way Onion had it (off on gift cards). park.sh does this at the end
#   wifi.sh remember      remembers the Wi-Fi it is on and writes every remembered one into Onion's file (0151). park.sh, at the start
#   wifi.sh nets          the Wi-Fi screen (0151): keeps /tmp/park/nets up to date, see nets_scan in nets.sh
#   wifi.sh connect       joins the network in /tmp/park/wifi.want (Wi-Fi screen), or goes back to the one it was on. Once it
#                         worked, Onion's own Wi-Fi setting goes on for good (Adam, 0151: nets_wifi_on)
#   wifi.sh forget HEX    forgets a remembered network (never one in use: see in_use)
#   wifi.sh selftest      whether this Miyoo's awk reads every byte right (nets_selftest), for a playtest over SSH. Changes nothing
# The remembered networks: nets.sh. /tmp/park/status gets "ok" or "fail". Onion's own hotspot files are never touched. Onion's main menu must be closed:
# it restarts the normal Wi-Fi by itself.
# PARK_TEST_ROOT: only nets-test.sh sets it (a made-up Miyoo in a folder on the Mac). On a Miyoo it is empty and every path is the real one
root=${PARK_TEST_ROOT:-}
run=$root/tmp/park; sys=$root/mnt/SDCARD/.tmp_update; app=$root/mnt/SDCARD/miyoo/app; cust=$root/customer/app
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte
unset LD_PRELOAD # it would upset the Wi-Fi programs
iw=$sys/bin/iw; key=christmaspark # not a secret: it only keeps other devices from joining by accident
mkdir -p $run
echo "$(date +%T) $*" # never a password: they reach wifi.sh in a file (wifi.want), not as arguments, so never in this log (0151)
. "$(dirname "$0")/nets.sh"
[ "$1" = selftest ] && { nets_selftest; exit $?; }
trap 'nets_unlock; exit 1' TERM # a newer command stops this one: never leave the remembered networks locked

# A new command replaces the one that is still busy. "remember" runs beside the others: it only changes files, always whole
mine() { [ "$(cat $run/wifi.pid 2>/dev/null)" = $$ ]; } # still the newest command: only it may write what the screens show
if [ "$1" != remember ]; then
    old=$(cat $run/wifi.pid 2>/dev/null)
    echo $$ > $run/wifi.pid
    if [ -n "$old" ] && [ "$old" != $$ ] && grep -q wifi.sh /proc/$old/cmdline 2>/dev/null; then kill "$old"; sleep 1; fi
    killall iw 2>/dev/null # a scan the old command left running would block the next one ("scan deny")
    rm -f $run/status $run/wifi.why $run/wifi.step
fi
say() { echo "$(date +%T) $1 $2"; mine && echo "$1" > $run/status; }
step() { mine && echo "$1" > $run/wifi.step; } # how far a join is, for the Wi-Fi screen

quiet() { # stop everything that uses the Wi-Fi. Never kill -9 hostapd: the next start would fail
    killall udhcpc wpa_supplicant hostapd 2>/dev/null
    i=0; while [ $i -lt 5 ] && { pgrep hostapd || pgrep wpa_supplicant; } >/dev/null; do sleep 1; i=$((i + 1)); done
    pgrep wpa_supplicant >/dev/null && killall -9 wpa_supplicant
    pgrep hostapd >/dev/null || rm -rf /var/run/hostapd/wlan1
    ifconfig wlan1 0.0.0.0 down 2>/dev/null
}
power() { # the Wi-Fi chip is off on gift cards
    ifconfig wlan0 >/dev/null 2>&1 && return 0
    grep -q 8188fu /proc/modules || insmod $root/mnt/SDCARD/8188fu.ko
    $cust/axp_test wifion
    i=0; while [ $i -lt 10 ]; do ifconfig wlan0 >/dev/null 2>&1 && { sleep 1; return 0; }; sleep 1; i=$((i + 1)); done
    return 1
}
awake() { for d in wlan0 wlan1; do $iw dev $d set power_save off 2>/dev/null; done; } # with power saving the link froze 10-15 times a minute

linked() { pgrep hostapd >/dev/null || ifconfig wlan0 2>/dev/null | grep -q 'inet addr:10\.77\.'; } # to other Miyoos
online() { ifconfig wlan0 2>/dev/null | grep 'inet addr:' | grep -qv 'addr:10\.77\.' && $iw dev wlan0 link 2>/dev/null | grep -q Connected && { ! pgrep wpa_supplicant >/dev/null || [ "$(state)" = COMPLETED ]; }; } # on the normal Wi-Fi (the address stays while it's only disconnected)
cli="$app/wpa_cli -i wlan0" # talks to the normal Wi-Fi's wpa_supplicant
state() { $cli status 2>/dev/null | sed -n 's/^wpa_state=//p'; } # the normal Wi-Fi's wpa_supplicant: COMPLETED, DISCONNECTED, SCANNING, ASSOCIATING...
wanted() { [ "$($cust/jsonval wifi 2>/dev/null)" = 1 ] && grep -q 'ssid=' "$CONF"; } # Wi-Fi is on in Onion and set up
home() { # connects to the normal Wi-Fi, if one is set up
    grep -q 'ssid=' "$CONF" || return 1
    ifconfig wlan0 up
    pgrep wpa_supplicant >/dev/null || $app/wpa_supplicant -B -D nl80211 -iwlan0 -c "$CONF"
    pgrep udhcpc >/dev/null || udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 </dev/null &
}

# 0151: the Wi-Fi it is on, as hex and signal ("" when it isn't on one); whether wpa_supplicant is on one of our own blocks
on_now() { online && $iw dev wlan0 link 2>/dev/null | nets_link; }
# the networks forget must leave alone: the one wpa_supplicant is on or joining (also in a short drop, when "online" says no),
# and while it isn't online, the one it was on last. Hex, one a line
in_use() {
    use_id=$($cli status 2>/dev/null | sed -n 's/^id=//p') # not $id: connect uses that
    case $use_id in ''|*[!0-9]*) ;; *) $cli get_network "$use_id" ssid 2>/dev/null | tail -n 1 | nets_strhex ;; esac
    online || nets_newest
}
via_park() { $cli status 2>/dev/null | grep -qx 'id_str=park' && echo 1 || echo 0; }
remember_now() { # learns the network it is on, then puts every remembered one into Onion's file. Never restarts the Wi-Fi
    here=$(on_now | cut -d' ' -f1)
    [ -n "$here" ] && nets_learn "$here" "$(via_park)"
    nets_merge
}
dhcp() { killall udhcpc 2>/dev/null; udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 </dev/null & } # a fresh address (its start clears the old one)
addressed() { ifconfig wlan0 2>/dev/null | grep 'inet addr:' | grep -qv 'addr:10\.77\.'; }
# Adam, 0151: a join in our Wi-Fi screen worked: Onion's Wi-Fi setting goes on for good, in system.json and in this Miyoo's own
# copy of it (see nets_wifi_on). wifi.keep: restore puts it on again, in case something of Onion's wrote the old setting back meanwhile
onion_on() {
    touch $run/wifi.keep
    uuid=$($sys/bin/read_uuid 2>/dev/null); case $uuid in ''|*[!0-9A-Za-z_-]*) uuid= ;; esac
    nets_wifi_on $root/mnt/SDCARD/system.json ${uuid:+"$sys/config/system/$uuid.json"}
}

[ "$1" = remember ] && { remember_now; echo "$(date +%T) remembered"; exit 0; }
touch $root/tmp/dont_restart_wifi # Onion's network check leaves the Wi-Fi alone
case $1 in
host)
    power || { say fail "no Wi-Fi chip"; exit 1; }
    quiet
    ifconfig wlan0 0.0.0.0 up
    # the emptiest of the three channels that don't overlap
    # (at most 8 seconds: the chip can hang in a scan, and the room would never open)
    $iw dev wlan0 scan > $run/scan.out 2>/dev/null & s=$!
    i=0; while kill -0 $s 2>/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done
    kill $s 2>/dev/null
    channel=$(awk '/freq:/ { f = int($2) } /signal:/ { c = (f - 2407) / 5; w = $2 > -60 ? 4 : $2 > -75 ? 2 : 1
        n[c < 4 ? 1 : c < 9 ? 6 : 11] += w } END { b = 1; if (n[6] + 0 < n[b] + 0) b = 6; if (n[11] + 0 < n[b] + 0) b = 11; print b }' $run/scan.out)
    ifconfig wlan1 up; ifconfig wlan0 down
    ifconfig wlan1 10.76.0.1 netmask 255.254.0.0
    cat > $run/hostapd.conf <<C
ctrl_interface=/var/run/hostapd
interface=wlan1
driver=nl80211
ssid=$2
channel=${channel:-6}
hw_mode=g
ieee80211n=1
wmm_enabled=1
auth_algs=1
wpa=2
wpa_key_mgmt=WPA-PSK
rsn_pairwise=CCMP
wpa_passphrase=$key
wpa_group_rekey=0
C
    for try in 1 2 3; do
        $sys/bin/hostapd -B -i wlan1 $run/hostapd.conf && sleep 1 && pgrep hostapd >/dev/null && break
        rm -rf /var/run/hostapd/wlan1; sleep 1
    done
    pgrep hostapd >/dev/null || { say fail "hostapd"; exit 1; }
    ifconfig wlan1 10.76.0.1 netmask 255.254.0.0
    awake
    say ok "channel $channel"
    # The core keeps $run/room up to date: "people max game playing", as 4 hex bytes without spaces. It goes into the network's
    # beacon, so others see it in their room list before they join.
    told=; ctl="$sys/bin/hostapd_cli -p /var/run/hostapd -i wlan1"
    while [ "$(cat $run/wifi.pid)" = $$ ] && pgrep retroarch >/dev/null; do
        now=$(cat $run/room 2>/dev/null)
        [ ${#now} = 8 ] && [ "$now" != "$told" ] && $ctl set vendor_elements dd0758504b$now >/dev/null && $ctl update_beacon >/dev/null && told=$now
        sleep 1
    done ;;
scan) # scan near: Nearby rooms only, off the normal Wi-Fi: the chip (8188fu) refuses to scan while it is busy on a Wi-Fi ("scan abort!!
    # BusyTraffic") or while wpa_supplicant looks for a network that isn't there ("scan deny"), so a Miyoo with saved Wi-Fi found no rooms (0136).
    # scan (home Wi-Fi): also gets on the normal Wi-Fi, to find rooms there
    power || { say fail "no Wi-Fi chip"; exit 1; }
    # Nearby: the normal Wi-Fi only disconnects (wpa_cli), so the chip is free to scan and Home Wi-Fi or Far away is back in a second,
    # not 6-9 seconds after a restart (0138). Linked to other Miyoos: all off
    if linked; then quiet; elif [ "$2" = near ] && pgrep wpa_supplicant >/dev/null; then $cli disconnect >/dev/null; fi
    ifconfig wlan0 up
    [ "$2" = near ] || online || home
    while [ "$(cat $run/wifi.pid)" = $$ ] && pgrep retroarch >/dev/null; do
        # one scan at most 8 seconds: a stuck one is stopped and the next one tries again
        $iw dev wlan0 scan -u > $run/scan.out 2>/dev/null & s=$!
        i=0; while kill -0 $s 2>/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done
        kill $s 2>/dev/null
        # the room's own 4 bytes (see host) become "people max game playing" behind the name
        awk 'function hex(t) { return (index("0123456789abcdef", substr(t, 1, 1)) - 1) * 16 + index("0123456789abcdef", substr(t, 2, 1)) - 1 }
            function out() { if (name != "") print s, name more; name = more = "" }
            /^BSS/ { out(); age = 0 } /signal:/ { s = int($2) } /last seen:/ { age = $3 } /SSID: XPark-/ { if (age < 8000) name = $2 }
            /OUI 58:50:4b, data:/ { more = " " hex($6) " " hex($7) " " hex($8) " " hex($9) } END { out() }' $run/scan.out | sort -rn > $run/rooms.new
        [ "$(cat $run/wifi.pid)" = $$ ] && mv $run/rooms.new $run/rooms
        sleep 1
    done ;;
join)
    quiet
    ifconfig wlan0 0.0.0.0 up
    printf 'ctrl_interface=/var/run/wpa_supplicant\nnetwork={\n\tssid="%s"\n\tpsk="%s"\n\tkey_mgmt=WPA-PSK\n}\n' "$2" $key > $run/wpa.conf
    set -- $(sed 's/:/ /g' /sys/class/net/wlan0/address) # everyone has their own address, made from the chip's number
    me=10.77.$(printf %d 0x$5).$(printf %d 0x$6)
    $app/wpa_supplicant -B -D nl80211 -iwlan0 -c $run/wpa.conf
    ifconfig wlan0 $me netmask 255.254.0.0
    awake
    # the room's network: a closed room can still be in the list for a while (the chip keeps old scan results), so give up after 12 s
    i=0; until $iw dev wlan0 link 2>/dev/null | grep -q Connected; do i=$((i + 1)); [ $i -gt 12 ] && { say fail "room gone"; exit 1; }; sleep 1; done
    start=$(date +%s)
    until ping -c 1 -W 1 10.76.0.1 >/dev/null 2>&1; do
        [ $(($(date +%s) - start)) -gt 30 ] && { say fail "no answer from the host"; exit 1; }
    done
    awake
    say ok $me ;;
lan)
    power || { say fail "no Wi-Fi chip"; exit 1; }
    linked && quiet
    # after a Nearby search it is only disconnected: reconnect. Never while it is still connecting: that starts it over (0138)
    online || { pgrep wpa_supplicant >/dev/null && [ "$(state)" = DISCONNECTED ] && $cli reconnect >/dev/null; home; } || { say fail "no Wi-Fi set up"; exit 1; }
    # connected but no address yet: udhcpc may be waiting ~20 s before it asks again, so ask now (every 3 s)
    i=0; until online; do i=$((i + 1)); [ $i -gt 45 ] && { say fail "not connected"; exit 1; }
        [ $((i % 3)) = 1 ] && $iw dev wlan0 link 2>/dev/null | grep -q Connected && killall -USR1 udhcpc 2>/dev/null; sleep 1; done
    awake
    # the Wi-Fi's name, for the screens (0138). iw writes other bytes as \xNN: the core turns them into letters
    i=0; until [ -s $run/ssid.new ] || [ $i -gt 5 ]; do $iw dev wlan0 link 2>/dev/null | sed -n 's/^[[:space:]]*SSID: //p' > $run/ssid.new; i=$((i + 1)); [ -s $run/ssid.new ] || sleep 1; done
    mine && mv $run/ssid.new $run/ssid
    say ok
    remember_now ;; # 0151
off) # the core says this after every Nearby game, try or search: the normal Wi-Fi starts coming back at once, not only when it's needed
    linked && quiet
    wanted && { home; [ "$(state)" = DISCONNECTED ] && $cli reconnect >/dev/null && sleep 2 && killall -USR1 udhcpc 2>/dev/null; } ;;
nets) # the Wi-Fi screen (0151). Never disconnects: the chip often won't scan while it is on a Wi-Fi, so wpa_supplicant is asked
    # to scan (it waits for a quiet moment) and its results are read from the chip. Without wpa_supplicant iw scans itself.
    # Every scan makes the link wait a moment (Adam reaches the Miyoo over it with SSH): one when the screen opens, then every
    # 20 s while it is on a Wi-Fi (every 6 s off one). In between only the last results are read again, which costs nothing
    power || { say fail "no Wi-Fi chip"; exit 1; }
    linked && quiet
    ifconfig wlan0 up
    pgrep wpa_supplicant >/dev/null || home # like a phone: a remembered network in range is joined by itself
    first=1 asked=0
    while mine && pgrep retroarch >/dev/null; do
        rm -f $run/nets.out
        on=0; online && on=1
        if pgrep wpa_supplicant >/dev/null; then
            now=$(date +%s); gap=6; [ $on = 1 ] && gap=20
            [ $((now - asked)) -ge $gap ] && { $cli scan >/dev/null; asked=$now; sleep 3; }
            $iw dev wlan0 scan dump > $run/nets.out 2>/dev/null
        fi
        # iw's own scan only when it isn't on a Wi-Fi: on one it would hold up the link for seconds (the one it is on is listed anyway)
        if [ $on = 0 ] && ! grep -q '^BSS' $run/nets.out 2>/dev/null; then
            $iw dev wlan0 scan > $run/nets.out 2>/dev/null & s=$!
            i=0; while kill -0 $s 2>/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done
            kill $s 2>/dev/null
        fi
        set -- $(on_now)
        use=$(in_use | grep -x '[0-9a-f][0-9a-f]*' | tr '\n' ' ')
        nets_scan "$1" "$2" "$use" < $run/nets.out > $run/nets.new 2>/dev/null
        mine && mv $run/nets.new $run/nets
        [ -n "$first" ] && { say ok; first=; }
        sleep 2
    done ;;
connect) # the Wi-Fi screen joins a network (0151). $run/wifi.want: line 1 the name in hex, line 2 "-" open, "p" + the password in hex,
    # or "=" the remembered one. Steps go to $run/wifi.step (look, join, check, address, back), why it failed to $run/wifi.why
    # (password, gone, address, none). Onion's file only changes once it worked; a failure goes back to the network it was on.
    try=$run/wifi.try
    mv -f $run/wifi.want $try 2>/dev/null || { say fail; exit 1; }
    ssid=$(sed -n 1p $try); secret=$(sed -n 2p $try)
    case $ssid in ''|*[!0-9a-f]*) rm -f $try; mine && echo none > $run/wifi.why; say fail "no name"; exit 1 ;; esac
    hidden=$(sed -n 3p $try) # "h": typed in with "Other..." (a hidden network)
    if [ "$secret" = = ]; then secret=$(nets_secret $ssid); printf '%s\n%s\n%s\n' $ssid "$secret" "$hidden" > $try; fi
    # exactly what wpa_supplicant takes, nothing else (a hand-edited wifi.want could hold anything): the name 1-32 bytes in hex,
    # "-", "p" + a password of 8-63 printable letters in hex, or "k" + 64 hex digits, then "h" or nothing
    nets_want_ok $try; case $? in
    0) ;;
    1) rm -f $try; mine && echo none > $run/wifi.why; say fail "bad name"; exit 1 ;;
    *) rm -f $try; mine && echo password > $run/wifi.why; say fail "no password"; exit 1 ;;
    esac
    power || { rm -f $try; mine && echo none > $run/wifi.why; say fail "no Wi-Fi chip"; exit 1; }
    linked && quiet
    ifconfig wlan0 up
    [ -f "$CONF" ] || nets_merge # a Miyoo that never had Wi-Fi: a file with no networks yet
    pgrep wpa_supplicant >/dev/null || { $app/wpa_supplicant -B -D nl80211 -iwlan0 -c "$CONF"; sleep 1; }
    prev=; online && prev=$($cli status | sed -n 's/^id=//p') # where it goes back to
    step look
    id=$($cli add_network | tail -n 1)
    case $id in ''|*[!0-9]*) rm -f $try; mine && echo none > $run/wifi.why; say fail "add_network"; exit 1 ;; esac
    ok=$($cli set_network $id ssid $ssid)
    case $secret in
    -) ok=$ok$($cli set_network $id key_mgmt NONE) ;;
    k*) ok=$ok$($cli set_network $id psk ${secret#k}) ;;
    *) ok=$ok$($cli set_network $id psk "\"$(nets_unhex ${secret#p})\"") ;; # one argument: wpa_cli hands it on as it is. The only
       # moment a password is on a command line (wpa_cli takes it no other way): root on this Miyoo could see it with ps meanwhile
    esac
    $cli set_network $id scan_ssid 1 >/dev/null # hidden networks too (one typed in with "Other..." is only found this way)
    result=
    if [ "$ok" != OKOK ]; then result=password # wpa_supplicant refuses a password shorter than 8 or longer than 63
    else
        $cli select_network $id >/dev/null
        # wrong password: wpa_supplicant gets to the handshake and drops out again, or turns the network off for a while
        hs=0 drops=0 t=0 seen=0
        while :; do
            st=$(state)
            case $st in
            AUTHENTICATING|ASSOCIATING|ASSOCIATED) step join; seen=1 ;;
            4WAY_HANDSHAKE|GROUP_HANDSHAKE) step check; seen=1; hs=1 ;;
            COMPLETED) [ "$($cli status | sed -n 's/^id=//p')" = "$id" ] && break ;;
            *) [ $hs = 1 ] && { drops=$((drops + 1)); hs=0; } ;;
            esac
            $cli list_networks 2>/dev/null | awk -v id=$id '$1 == id && /TEMP-DISABLED/ { f = 1 } END { exit !f }' && { result=$([ "$secret" = - ] && echo gone || echo password); break; }
            [ $drops -ge 2 ] && { result=password; break; }
            t=$((t + 1)); [ $t -gt 40 ] || { [ $t -gt 15 ] && [ $seen = 0 ]; } && { result=$([ $hs = 1 ] || [ $drops -gt 0 ] && echo password || echo gone); break; }
            sleep 1
        done
        if [ -z "$result" ]; then
            step address
            dhcp; sleep 1
            t=0; until addressed; do t=$((t + 1)); [ $t -gt 20 ] && { result=address; break; }; [ $((t % 5)) = 0 ] && killall -USR1 udhcpc 2>/dev/null; sleep 1; done
        fi
    fi
    if [ -z "$result" ]; then
        $cli enable_network all >/dev/null # select_network turned the others off: back on, so it can move to them later
        nets_add $try; rm -f $try
        nets_merge
        onion_on # only here: never when the screen or the game opens, never after a failed join
        awake
        $iw dev wlan0 link 2>/dev/null | sed -n 's/^[[:space:]]*SSID: //p' > $run/ssid.new; mine && mv $run/ssid.new $run/ssid
        say ok
    else
        rm -f $try
        $cli remove_network $id >/dev/null
        step back
        if [ -n "$prev" ]; then $cli select_network $prev >/dev/null; fi
        $cli enable_network all >/dev/null
        [ -n "$prev" ] || $cli reconnect >/dev/null
        dhcp
        t=0; until online || [ $t -gt 30 ]; do t=$((t + 1)); [ $((t % 5)) = 0 ] && killall -USR1 udhcpc 2>/dev/null; sleep 1; done
        $iw dev wlan0 link 2>/dev/null | sed -n 's/^[[:space:]]*SSID: //p' > $run/ssid.new; mine && mv $run/ssid.new $run/ssid
        mine && echo $result > $run/wifi.why
        say fail "$result"
    fi ;;
forget) # 0151. Never one in use (in_use), nor the one it is on: the Miyoo must keep the Wi-Fi it uses, also through a short drop
    case $2 in ''|*[!0-9a-f]*) say fail "no name"; exit 1 ;; esac
    { on_now | cut -d' ' -f1; in_use; } | grep -qx "$2" && { say fail "in use"; exit 1; }
    nets_forget "$2"
    say ok ;;
restore)
    remember_now # 0151: Onion's file gets every remembered network, so the Miyoo joins whichever is in range outside the game too
    rm -f $run/wifi.want $run/wifi.try
    [ -f $run/wifi.keep ] && onion_on # joined in our screen this time: Onion's Wi-Fi setting stays on (it changes nothing if it is on already)
    quiet
    rm -f $root/tmp/dont_restart_wifi
    if [ "$($cust/jsonval wifi)" = 1 ]; then
        ifconfig wlan0 0.0.0.0 down; sleep 1; ifconfig wlan0 up
        $app/wpa_supplicant -B -D nl80211 -iwlan0 -c "$CONF"
        udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 </dev/null &
        $iw dev wlan0 set power_save on
    else
        $cust/axp_test wifioff
    fi
    echo "$(date +%T) restored" ;;
esac
exit 0
