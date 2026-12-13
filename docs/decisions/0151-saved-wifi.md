# 0151: The Miyoo remembers Wi-Fi networks, with our own Wi-Fi screen

Adam, 2026-12-12: switching Wi-Fi on a Miyoo means typing the password again every time.

**Why:** checked on both of Adam's Miyoos: Onion's Wi-Fi settings keep exactly one network in `/appconfigs/wpa_supplicant.conf` (and `update_config=1`). Joining another one replaces it. The Wi-Fi program itself (wpa_supplicant) can hold many networks and joins whichever is in range.

## What Adam decided

- **Christmas Park remembers every Wi-Fi the Miyoo connects to:** name and password, only on that Miyoo's SD card. That includes networks joined in Onion's own Wi-Fi settings.
- **It joins whichever remembered network is in range by itself,** like a phone.
- **Our own Wi-Fi screen in Christmas Park's Settings, like an iPhone:** at the top "My networks", the remembered ones in range (one press joins); below "Other networks", new ones, with an on-screen keyboard for the password the first time; a way to forget a network.
- **Gift cards start empty:** saved passwords never go into gift zips (`tools/miyoo/make-card`) or the public repo.

## Rules for building it

- Never break the connection Adam uses to reach the Miyoos (his phone's hotspot, SSH): decision 0135 and the "keep Wi-Fi and SSH" rule. A failed join goes back to the network that worked.
- Onion's own files keep working: if Onion rewrites `/appconfigs/wpa_supplicant.conf` with one network, Christmas Park puts the remembered ones back next time it runs. Keep a backup before writing it.

## Adam's answers after the build (2026-12-12)

- **Joining a network in our Wi-Fi screen turns the Miyoo's Wi-Fi on for good,** also in Onion's own setting, so a gift Miyoo whose Wi-Fi was off keeps it on after the game closes. Only joining a network on purpose in our screen does this; opening the screen or the game never changes Onion's Wi-Fi setting.
- **An "Other..." line** in our Wi-Fi screen adds a hidden network: type its name, then its password, with the same keyboard. It is remembered like any other network.
