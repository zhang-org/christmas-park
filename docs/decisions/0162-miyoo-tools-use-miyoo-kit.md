# 0162: The Miyoo tools run miyoo-kit; Christmas Park is a pack

Date: 2026-12-15 · Status: accepted (Adam) · Adds to [0161](0161-load-over-wifi-same-as-sd-card.md) and [0113](0113-saving-crashes-jingle-bells.md)

## Decision
- **One tool makes cards and loads Miyoos: miyoo-kit** (`zhang-org/miyoo-kit`, a separate repo, kept next to this one as `../miyoo-kit`). It puts Onion, our base settings (theme, menu options, battery, boot to the main menu, the gift's settings of 0131) and each game onto a card or a Miyoo. Other games packed the same way go through it too, so one reset knows every game on a Miyoo and none of them gets wiped by another's tools.
- **Christmas Park is a "pack":** `tools/miyoo/pack.txt` lists every file it puts on a card, its saves, and the shared spots it holds (the GBA launch lines, the RetroArch settings, its startup scripts, the game lists, its Wi-Fi and port). Christmas Park wins any clash with another pack.
- **The kit's first job was to do exactly what our scripts did.** Its tests (in the kit repo) run our scripts and the kit on the same inputs and compare every byte: a card from `make-card.sh` and from `kit card make` are the same, except for the kit's receipt files (`.kit/base.manifest`, `ChristmasPark/pack.manifest`) and the clock file. The same for `deploy.sh`, `reset-miyoo.sh` and `setup-card.sh` against a pretend Miyoo.
- **Two steps (two PRs):**
  1. `tools/miyoo/pack.txt`, and a copy of the kit's pack check in `tools/miyoo/kit-lint/` (its `VERSION` file says which kit commit). `multiplayer/park/check.sh miyoo` runs it. A pack.txt that breaks the rules fails; a check that can't run (a kit bug, a missing file) only warns, so the kit can never block a Christmas Park release. Don't edit `kit-lint/`: the kit's `kit pack vendor-lint tools/miyoo/kit-lint` copies it again.
  2. `make-card.sh`, `reset-miyoo.sh`, `setup-card.sh`, `multiplayer/park/device/deploy.sh`, `make-card.ps1` and `setup-card.ps1` become short wrappers that run the kit with the same options. The old scripts stay, unchanged but for one line each (below), as `*-legacy.sh` and `*-legacy.ps1`, for at least one release.
- **Where the kit is:** `$MIYOO_KIT`, else `../miyoo-kit` next to this repo. Without it, the wrappers stop before changing anything and say how to get it (`git clone https://github.com/zhang-org/miyoo-kit.git ../miyoo-kit`), and that the `-legacy` scripts still work.
- **Windows:** the kit is plain `sh`, so on Windows it runs in Git Bash (Git for Windows). `make-card.ps1` and `setup-card.ps1` find Git Bash's `bash.exe` and run the `.sh` wrapper with it. Without Git for Windows they say how to install it. `.sh` and `.ps1` still do the same thing.
- **What changes for us** (Adam's answers, 2026-12-15):
  - `--keep-gbc` and a card without `--multiplayer` are not needed any more: the wrapper refuses them and points to `make-card-legacy.sh`. Every card now needs `--multiplayer`.
  - `setup-card.sh` does the full repair (`kit card repair`): the GBA launch lines, the three hotkeys off and the autosave, the guard and battery settings, not only the autosave, guard and battery. `--rom` and `--clear-state` still copy the ROM and set old save states aside (that part runs `setup-card-legacy.sh`). `--remove-guard` runs `setup-card-legacy.sh` alone.
  - `reset-miyoo.sh` takes the **Onion OS Setup folder** instead of a card image: the kit builds the image itself. A Miyoo that isn't on the kit's family list is reset exactly as before (`--name gift`, the default). For a Miyoo on that list, give its name with `--name`: its games' saves stay unless `--like-new`.
  - `make-card.sh --check` runs `kit card check`, which needs the kit's receipts: check a card made by `make-card-legacy.sh` with `make-card-legacy.sh --check`.
  - `deploy.sh` runs `kit ssh update`, which also checks every byte, backs up the game's saves first and writes a receipt. `MIYOO1_NAME` / `MIYOO2_NAME` give each Miyoo's family name (default `gift`).
- **The legacy copies:** `make-card-legacy.sh` (and `.ps1`) calls `setup-card-legacy.sh` (`.ps1`) instead of `setup-card.sh`; `reset-miyoo-legacy.sh` first warns not to use it on a Miyoo that holds other games, since it wipes everything that isn't Christmas Park. Nothing else in them changed.
- **`card-files/`, `card-leave-out.txt`, `scroll-icons.sh` stay here for now.** The kit has its own copies. They are deleted only after the wrappers have worked on a real Miyoo.

## Why
A second game for the family's Miyoos needs the same card-making and loading, and our `reset-miyoo.sh` would wipe it. One kit that knows every game, with Christmas Park described as a pack, fixes that without changing what Christmas Park puts on a Miyoo.
