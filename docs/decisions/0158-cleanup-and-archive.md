# 0158: Old work goes to archive/, old notes go to history files, and the decisions get an index

Date: 2026-12-14 · Status: accepted (Adam approved the overnight cleanup and its defaults: archive instead of delete, byte-identical builds, a heads-up for Charly) · Replaces nothing. Earlier decision files are not edited.

## Why

The repo had grown four kinds of clutter that made it hard for a new agent to find what is current: the old Game Boy Color prototypes at the root next to the GBA game, old multiplayer test folders next to the park, `multiplayer/HANDOFF.md` and `multiplayer/PLAYTEST.md` that were mostly dated diaries (600 and 430 lines), and 150 decision files with no way to see which ones were replaced.

## What we decided

- **`archive/` holds old work that nothing builds, tests or ships any more.** It is kept, not deleted: Adam and Charly both wrote it, and moving something back is one `git mv`. [archive/README.md](../../archive/README.md) lists what is there, where it came from, and whether it still builds.
  - `archive/gbc/`: the GBC prototypes (`src/`, `build.sh`, `build.ps1`, `deploy.ps1`), with the GBC half of the old README and DEVELOPMENT_NOTES sections 1-6 and 9. Its scripts still build from their own folder.
  - `archive/multiplayer/`: `pingpong/`, `netplay-test/`, `wifi-test/` and the Two Dots sample core. `multiplayer/core/libretro.h` stays where it is: the park includes it.
  - Don't add new work to `archive/`. Move something in only when nothing uses it, and add it to archive/README.md.
- **Dated notes go to `multiplayer/history/`.** `HANDOFF.md` keeps "Where it stands now", the lasting rules and the newest "State on ..." section. When you add a new "State on ..." section, move the one before it to the top of `history/handoff-history.md` (newest first, unchanged apart from link paths). `PLAYTEST.md` keeps the checks for every version and the newest version's list; older lists go to the top of `history/playtest-history.md` the same way.
- **DEVELOPMENT_NOTES.md is the GBA notes.** Its section numbers (7, 8, 10, 11, 12) stay as they are, because code comments and decision files cite them. Don't renumber them.
- **[docs/decisions/README.md](README.md) is the index.** Every new decision adds a line there, under its topic, saying what it replaces, and moves the topic's "Read first" line if needed. The decision files themselves are still never edited.
- **Builds stay byte-identical in cleanups.** A cleanup PR may not change the gift ROM, the dev ROM or the multiplayer core. If a tidy-up changes a hash, it is not a cleanup: it goes in its own PR with a playtest.
