# 0164: The card-files cleanup (plan B3) waits for the wrappers on a real Miyoo and for the legacy scripts to go

Date: 2026-12-15 · Status: accepted (Adam) · Adds to [0162](0162-miyoo-tools-use-miyoo-kit.md)

## Decision
- **Plan B3** (miyoo-kit's plan, stage B step 3; PR #219 calls it the stage C cleanup): delete from `tools/miyoo/card-files/` the files that are now the kit's "base", not Christmas Park's: `Saves/CurrentProfile/theme/config.json`, `.tmp_update/config/keymap.json`, Onion's flag files in `.tmp_update/config/` (`.noAutoStart`, `.bgmMute`, `.showRecents`, `.muteVolume_`, `startup/app`, `startup/tab`), `.tmp_update/startup/boot_to_menu.sh` and `.tmp_update/startup/christmas_park_settings.sh`.
  - **These stay**, because they are Christmas Park's own and `tools/miyoo/kit-wrap.sh` sends them to the kit: `Roms/favourite.json`, `Roms/recentlist.json`, `.tmp_update/startup/christmas_park_title.sh`.
  - `card-leave-out.txt` stays while `multiplayer/park/check.sh` and `nets-test.sh` read it. `scroll-icons.sh` goes only if nothing reads it then.
- **It waits for both of these:**
  1. **The wrapper scripts have run once on a real Miyoo:** `make-card.sh`, `reset-miyoo.sh`, `setup-card.sh` and `multiplayer/park/device/deploy.sh`, not only the kit's own commands. The real-Miyoo test on 2026-12-15 ran the kit directly, so this isn't done yet.
  2. **The `*-legacy` scripts are retired** (0162 keeps them for at least one release). They still read `card-files/` and would break without it.
- Even then, only when Adam says go. It is its own PR: the files `make-card.sh` puts on a card must stay the same bytes (the kit's equivalence tests check that), and `tools/miyoo/pack.txt` changes with it if anything Christmas Park owns moves.

## Why
The kit has its own copy of these files, so ours are duplicates. But the legacy scripts are the fallback if the kit fails on a Miyoo, and they need these files until the wrappers are proven on real hardware.
