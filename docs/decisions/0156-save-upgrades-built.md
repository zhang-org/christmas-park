# 0156: Save upgrades, built: what a Miyoo saves, versions, and Reindeer Relay's old bests

Builds [0153](0153-save-upgrades.md) (save files carry a version and are upgraded when the game opens). Adam asked for it on 2026-12-12, the night before the version 27 playtest. **Everything marked "Claude's call" is for Adam to change.**

Multiplayer `PARK_VERSION` stays **27**: only files on each Miyoo change, never the room or the packets, so a Miyoo with this plays with v2.6.0 Miyoos.

## What a Miyoo saves (the inventory)

Multi-player, in `/mnt/SDCARD/ChristmasPark/` (`PARK_SAVE`, written by `core.c` and `room.c`):

| File | What | Version now | Where the version is |
|---|---|---|---|
| `who.txt` | who you are (character) and this Miyoo's own id | 1 | a last line `version 1` (older games read only the first two numbers) |
| `who.txt.scores` | endless top 5s, personal bests, each person's best run, wins, Party wins, lines of games that left | **2** | a first line `version 2` |
| `who.txt.settings` | music and sound on/off and volumes | 1 | a first line `version 1` |

In `Saves/CurrentProfile/christmas_park_wifi/` (written by `nets.sh`): `networks` (remembered Wi-Fi, 0151) is version 1; its version is a file `version` next to it (none: 1), so the awk that reads the list never sees a header. `onion-*.json.bak` and Onion's `wpa_supplicant.conf.park-bak` are backups of Onion's files, not ours to upgrade.

Not saves: `far.cfg` and `ca.pem` (the family secret and certificates, copied from the build, replaced by every update on purpose), everything in `/tmp/park` (gone at every start).

Single-player (the GBA game): `Saves/CurrentProfile/saves/mGBA/christmas_park.srm` already has its own versions and converter steps inside the save (decision [0066](0066-save-converter.md): save version 8, a v7 -> v8 step, two copies, a self-test in the dev ROM), and the save guard keeps backups in `Saves/CurrentProfile/christmas_park_backup/`. `park.sh` keeps `christmas_park.notes` (one note a line; the format never changes). **Nothing changed for the GBA game:** it was already done this way.

## How it works

- `save_upgrade()` in `room.c` (declared in `room.h`). When the game opens, `scores_load()`, `settings_load()` and `retro_load_game()` (who.txt) call it before they read.
- One step at a time (1 to 2, 2 to 3, ...). Before each step the old file is copied to `<name>.v<N>.bak` (written as `.new`, then renamed). The new file is written as `<name>.up`, flushed to the card (`fsync`), then renamed over the old one: a battery dying halfway leaves the old file or the new one, never half of one.
- A backup is never overwritten: a card that went back to an older game (which writes version 1 again) and then came forward keeps both, the second as `.v1.2.bak`.
- **A file from a newer game is left alone:** the game reads what it understands and still runs, but never writes that file (no records or settings saved that time). The same when an upgrade can't write (a full or locked card): the file stays as it was, and the next opening tries again.
- Every save is now written whole and renamed, also who.txt (before it was written in place).
- `nets.sh`: a list from a newer game is never written, and Onion's Wi-Fi file isn't rewritten from it.

## The first real upgrade: scores 1 -> 2, Reindeer Relay's old bests (Claude's call)

Before version 27 a person's Relay best was all their legs added up; since version 27 (v2.6.0) it is their fastest leg. 0152's fixer left the old ones in the lists, expecting new runs to push them out.

What the file can and can't tell: a line says the list (how many people), the time, who played and who was a CPU, but not the teams. So it can't tell whether that person ran one leg (then the time is right) or several (then it's a sum). And v2.6.0 already writes fastest legs into the same lines without a version, so after tomorrow's playtest a v2.6.0 file has both kinds mixed with nothing to tell them apart.

**Decision:** every Relay best in a version 1 file is **retired**: the line stays in the file with the same numbers, under the name `Reindeer Relay (legs added up)`. Every game (also v2.6.0 and older) keeps a line with a name it doesn't know, like a game that left the list (0129), so it is never lost, but it isn't shown or ranked. The Relay best lists start again with real fastest legs. Relay's wins and everything else stay exactly as they were. The untouched old file is in `who.txt.scores.v1.bak`.

Why not the other ways:
- **Keep them** (what v2.6.0 does): a list that says "fastest leg" would show sums, for some people for a long time (a best is only pushed out of a top 5 by 5 better ones in that same list).
- **Mark them "added up" in the lists:** needs a new kind of line and room in every list for a note; it would still show numbers that can't be compared with the rest.
- **Halve or split them:** there's no way to know how many legs or which.
- **Drop them:** loses them for good. Retiring keeps them, so a later version could show them on their own ("Old records") if Adam wants.

Cost: bests from tomorrow's v2.6.0 playtest (real fastest legs) are retired too, as they can't be told apart. They're in the file and in the backup. (A card that goes back to v2.6.0 and forward again is no longer retired a second time: see "Fixer" below.)

## Fixer (the review's four findings; Claude's calls)

1. **A card that goes back to v2.6.0 and forward again.** v2.6.0 drops the `version 2` line, so the file looked like version 1 again: its Relay bests (real fastest legs by then) were retired again, and each round trip made another backup. **Call:** the scores also carry their version as a last line `win 0 2 (save version)`. v2.6.0 and older read it as the wins of a game that left and write it back unchanged (checked with v2.6.0's own `room.c`: three opens through new, v2.6.0, new keep version 2, no second retirement, one `.v1.bak`). Its Relay best stays. Kept lines (games that left, retired ones) are written once even if an older game doubled them. If kept lines ever don't fit (16 kB, about 300 lines; v2.6.0 holds 4 kB), the file is no longer written at all rather than written without some of them.
   - **Still true, for Adam to change:** Relay bests from tonight's v2.6.0 playtest are retired on the first update, like the old sums. They stay in the file and `.v1.bak`. An "Old records" view could show them later.
2. **Saves that are frozen were silent.** **Call:** when a record or win can't be written (a newer game's file, an upgrade that failed, a full or locked card, too many kept lines), the results add "Records couldn't be saved!" and the Records page hint says "Records can't be saved now!  B: Back" (screens 399 and 400 in `screens.sh`). Before this a failed write of a normal save was silent too. Not done: who.txt and the settings (only frozen by a newer game's file, which means someone went back to an older version; the setting still works until the game closes) and the Wi-Fi list (same: only after going back to an older version, and the join itself did work). Those stay quiet.
3. **A last line without `\n`** would have had the version line glued onto it. **Fixed** in `save_upgrade()` for every file (who.txt, settings, scores), with a test for who.txt and settings.
4. **Running out of backup names** after 99 round trips. **Fixed:** a backup with exactly the same bytes is used again instead of copying the file once more, and names go up to `.v1.999.bak`. With fix 1 a round trip through v2.6.0 no longer upgrades at all.

`PARK_VERSION` still 27: only the files changed.

## The rule from now on

Every change to a save's layout raises its version, adds an upgrade step and a fixture test (`fixtures/saves/v<N>/`, `check.sh saves`), and updates the table above. An update that changes a save without one doesn't merge.

## Updates never overwrite saves

- `card-leave-out.txt` now also leaves out `ChristmasPark/who.txt*` (who.txt, .scores, .settings, backups, half-written copies). Before, a setup folder copied from a played Miyoo would have put that Miyoo's person, **its id** (two Miyoos with the same id confuse a room) and its records on every gift card made from it.
- `make-card.sh` and `make-card.ps1` refuse a `--multiplayer` folder with a who.txt in it (a Miyoo's own folder instead of the build).
- `device/deploy.sh` refuses to copy a build that has a who.txt in it; it already only adds and replaces the files the build brings (`cp -r`), so the saves on the Miyoo stay.
- Copying a new `ChristmasPark` folder (from a gift zip or the build) over the one on a Miyoo is safe: the folder never has saves in it, and copying a folder over another only replaces the files with the same names.
- `check.sh saves` checks all of this.
