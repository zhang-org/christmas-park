# 0153: Updates never lose saves: save files carry a version and are upgraded when the game opens

Adam, 2026-12-12: when we update the game on someone's SD card and the saved files change shape (records, progress, high scores, settings, remembered Wi-Fi), their old records and progress must not be lost. The old files are converted to the new layout. He asked whether that can be a script that runs at boot.

## Decision (Claude's recommendation, Adam to confirm)

- **Every save file says its own version** (a version line or field at the start). A file without one is version 1.
- **The upgrade runs when Christmas Park opens, not when the Miyoo boots.** The game is what reads the files, so it always sees them in the right shape. It works the same whether the update came from a gift zip, `make-card` or a copy over SSH, and Onion's own startup is left alone.
- **Upgrades go one step at a time** (1 to 2, 2 to 3, ...), so a card that missed several updates still comes out right.
- **Before changing a file, the old one is kept** next to it (`<name>.v<old version>.bak`), and the new file is written to a temporary name and then renamed, so a battery dying halfway never leaves a broken save.
- **A file from a newer version than the game knows is left alone** (it's never "downgraded").
- **Every change to a save layout comes with its upgrade step and a test** that loads an old file and checks that nothing was lost. An update that changes a save without an upgrade step is not allowed to merge.
- **Updates never overwrite saves.** Gift zips and copies only replace the game's own files; `card-leave-out.txt` keeps the saves folders out (as it already does for remembered Wi-Fi).

Nothing is built yet: the first change that needs a new save layout builds this along with it.
