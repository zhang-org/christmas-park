# 0165: An update keeps the Miyoo's own settings and changes only the ones it has to

Date: 2026-12-15 · Status: accepted (Adam) · Adds to [0131](0131-gift-settings-per-miyoo.md)

## Problem
[0131](0131-gift-settings-per-miyoo.md) makes the gift's settings win the first time a new card version starts on a Miyoo. That's right for a fresh card. But miyoo-kit can also update a Miyoo that's already in use: from an update ZIP that someone unzips over their card, or with `kit ssh update` over Wi-Fi. A full reset there would throw away that person's volume, brightness, sleep timer and the rest every time Christmas Park gets a new version.

## Decision
- **An update merges the settings one by one** instead of 0131's full reset:
  - **The theme is set** to the gift's theme, with its icons re-applied.
  - **Settings Christmas Park needs are set** too.
  - **Wi-Fi is never touched** ([0135](0135-loading-keeps-wifi-and-ssh.md), [0161](0161-load-over-wifi-same-as-sd-card.md)).
  - **Everything else is kept** as the Miyoo has it.
- **How the kit knows a Miyoo has the old card's settings:** `tools/miyoo/pack.txt` has
  `hook update-keeps-settings  .tmp_update/config/christmas_park/done-<id>  .tmp_update/config/christmas_park/card`
  (`<id>` is written as is; the kit fills in the Miyoo's id). The merge happens only when `done-<id>` exists and is the same as the card stamp before the update. After merging, the kit writes the new stamp to `card` and to `done-<id>`, so `christmas_park_settings.sh` doesn't reset anything at the next start.
  - **No `done-<id>`** (this Miyoo never started the card): the kit writes no settings, and the first start does 0131's full reset as before.
  - **`done-<id>` differs from the old stamp** (an earlier update never got its mark): the first start does one full 0131 reset. This is rare and harmless.
- **Over Wi-Fi (`kit ssh update`)**, Onion's menu is running and keeps its own copy of the settings. Onion copies `system.json` to `.tmp_update/config/system/<id>.json` at every game launch, and back the other way at every start. So the kit:
  - writes both files,
  - asks for the Miyoo to be switched off and on with POWER (the kit never restarts a Miyoo itself),
  - checks the theme afterwards and merges again if the menu wrote over it.
- **A fresh card, or a reset, still does 0131's full reset.** Which Miyoos get an update and which get a fresh card is the kit's choice, not this repo's.
- **Saves and records are not settings.** An update keeps them, as [0163](0163-saves-move-forward.md) says.

## Why
Adam: an update should "keep his settings that are correct and adjust to the new ones when needed". The theme counts as one to adjust: Adam chose to switch it back to the gift's theme.
