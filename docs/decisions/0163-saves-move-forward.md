# 0163: Saves move forward: no update overwrites a save, and the Miyoo tools never touch one except to reset

Date: 2026-12-15 · Status: accepted (Adam) · Adds to [0153](0153-save-upgrades.md), [0156](0156-save-upgrades-built.md) and [0162](0162-miyoo-tools-use-miyoo-kit.md)

## Decision
- **The save rule (Adam, 2026-12-15): an update never overwrites a save by default.** A new version always converts older saves to its own format and keeps a backup of the old one. A save it can't convert is left as it is and reported, never replaced. 0153 and 0156 already did this for the multiplayer park's files; this makes it the rule for every update, by any route (SD card, `deploy.sh`, `reset-miyoo.sh`, `setup-card.sh`).
- **What that means for Christmas Park:**
  - `ChristmasPark/who.txt`, `who.txt.scores` and `who.txt.settings` keep their version lines, their one-step-at-a-time upgrades and their `.vN.bak` copies, as 0156 built them. A new format is a new version with an upgrade step and a test (`multiplayer/park/check.sh`), never a file that replaces the old one.
  - **A build never contains a save.** `make-card` and `deploy.sh` already refuse a multiplayer folder with a `who.txt` in it; keep it that way.
  - **When a save format changes, change its `save-versions` line in `tools/miyoo/pack.txt` in the same PR** (it names the file, its current version and the test that upgrades it). miyoo-kit's pack check (`multiplayer/park/check.sh miyoo`) checks every save has one.
  - The GBA ROM's own save (`.srm`) has had its converter since [0066](0066-save-converter.md); the same rule applies to it.
- **What the Miyoo tools promise (miyoo-kit's promise M2, in its words):** "The kit never writes or deletes a save, with two exceptions: `kit ssh restore-saves`, which moves the existing save aside first, and a reset that wipes saves (any reset of a Miyoo not on the family list, or a family Miyoo's reset with --like-new), which always backs the saves up to the Mac first and stops if the backup fails. A family Miyoo's normal reset keeps every game's saves and Onion's records (play history, recent lists, battery log, rom screenshots)."
  - So `make-card.sh`, `setup-card.sh` and `deploy.sh` never touch a save; only `reset-miyoo.sh` can wipe one, and only after a backup.
- For those with access to the private kit repo: its `docs/PLAN.md`, rule R2b (saves move forward) and promise M2. This file says everything Christmas Park needs, so nobody here has to follow that link.

## Why
The family's Miyoos hold months of records and progress by Christmas. An update that loses them is worse than no update. With the Miyoo tools now in one kit (0162), the rule is written once for every tool instead of per script.
