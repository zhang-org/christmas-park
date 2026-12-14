# 0161: Loading over Wi-Fi gives the same Miyoo as an SD card

Date: 2026-12-14 · Status: accepted (Adam) · Adds to [0131](0131-gift-settings-per-miyoo.md) and [0135](0135-loading-keeps-wifi-and-ssh.md)

## Decision
- **Gift Miyoos keep Wi-Fi and SSH on.** Adam will load every gift Miyoo over SSH on his home Wi-Fi, and everyone is at his house on Christmas. Their Wi-Fi stays on and SSH answers (Onion's login, onion/onion).
- **Two ways to load a Miyoo, with the same result:**
  - **Over Wi-Fi:** `tools/miyoo/reset-miyoo.sh`.
  - **By SD card**, Adam's fallback: `tools/miyoo/make-card.sh ... --ssh` (`make-card.ps1 ... -Ssh`).
  - **What `--ssh` adds** to a normal gift card: Wi-Fi on in `system.json` and in the gift's settings, Onion's SSH flags (`.tmp_update/config/.sshState`, `.authsshState`), and SSH on in Onion's own record of its network services (`.net_service_restart.json`).
  - **`reset-miyoo.sh` refuses any other image.** It makes every file on the Miyoo the image's, including Onion's settings for that Miyoo, which it deletes, and the theme's working copies. So the Miyoo's next start is a new card's first start.
- **What only the Wi-Fi way keeps,** because a card can't hold it or Onion is using it:
  - the swap file in use (`cachefile`);
  - the two files Onion mounts while it runs (`miyoo/app/MainUI`, `RetroArch/retroarch`);
  - the Miyoo's SSH key (`.tmp_update/etc/dropbear/`);
  - the Wi-Fi networks Christmas Park remembers (`Saves/CurrentProfile/christmas_park_wifi`, [0151](0151-saved-wifi.md)).
- **Wi-Fi passwords:** both ways keep the ones Onion saved, because they live in the Miyoo's own memory (`/appconfigs`), not on the card. So a Miyoo loaded by SD card still joins the networks it knows.
- **Normal gift cards** (`make-card.sh` without `--ssh`, the card zips) are unchanged: Wi-Fi off on a new Miyoo, SSH off.

## Why
Adam wants to be able to load everything from an SD card if Wi-Fi doesn't work, and to get exactly the same Miyoo that way.

## Learned while testing (2026-12-14)
- `reboot` over SSH switches a Miyoo Mini Plus off, even when it's plugged in. The reset asks for POWER instead.
- `miyoo/app/MainUI` is 0 bytes on a card: Onion mounts its own menu program over it while it runs.
- Busybox's `find -exec md5sum {} +` skips files. Use `find -print0 | xargs -0 md5sum`.
- Onion's `sendkeys` doesn't reach RetroArch, and SSH stops while a game runs.
