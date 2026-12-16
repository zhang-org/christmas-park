# Making a Miyoo SD card for Christmas Park

For Adam and Charly. One command makes a card that is ready to gift. Why it needs more than copying the ROM: the game saves at once, but only into the emulator's memory, and Onion as it ships doesn't write that to the card until the game is closed ([decision 0113](decisions/0113-saving-crashes-jingle-bells.md)).

## Before the first card: get miyoo-kit

Since [decision 0162](decisions/0162-miyoo-tools-use-miyoo-kit.md) the scripts here (`make-card`, `reset-miyoo`, `setup-card`, `multiplayer/park/device/deploy.sh`) are short wrappers around **miyoo-kit**, a separate repo that makes cards and loads Miyoos for every game packed the same way. Christmas Park's part of it is `tools/miyoo/pack.txt`. Get the kit once, **next to this repo** (it is private: Adam adds you):

- **Mac**, in Terminal, from this repo's folder: `git clone https://github.com/zhang-org/miyoo-kit.git ../miyoo-kit`
- **Windows:** the kit is plain `sh`, so it needs **Git for Windows** (it brings Git Bash). Install it from <https://git-scm.com/download/win> with the default choices, open a new PowerShell window, then from this repo's folder: `git clone https://github.com/zhang-org/miyoo-kit.git ..\miyoo-kit`. The `.ps1` scripts find Git Bash themselves.

Somewhere else? Set `MIYOO_KIT` to its folder. Update it with `git -C ../miyoo-kit pull`. Without the kit the scripts stop before changing anything and say so; the old scripts are still there for one release as `*-legacy.sh` / `*-legacy.ps1` (`make-card-legacy.sh`, `reset-miyoo-legacy.sh`, `setup-card-legacy.sh`, `multiplayer/park/device/deploy-legacy.sh`).

## A new card

You need the **Onion setup folder** (`Onion OS Setup`: Onion v4.3.1-1, already installed). It is not in the repo, and must never be: the repo is public and the folder holds BIOS files. Git ignores it in the repo's main folder.

1. **Format the card as FAT32.** Everything on it is lost. Mac: Disk Utility, pick the card itself (not the volume under it), Erase, "MS-DOS (FAT)", "Master Boot Record". Windows can't do it for cards over 32 GB: see [Onion's guide](https://onionui.github.io/docs/installation/fresh).
2. **Run make-card** from the repo folder. It needs about 1.5 GB and some minutes.
   - Mac: `tools/miyoo/make-card.sh "Onion OS Setup" /Volumes/ONION --rom gba/christmas_park.gba --multiplayer multiplayer/park/build/card/ChristmasPark`
   - Windows: `.\tools\miyoo\make-card.ps1 '.\Onion OS Setup' E:\ -Rom .\gba\christmas_park.gba -Multiplayer .\multiplayer\park\build\card\ChristmasPark`
   - Add `--dry-run` (`-DryRun`) to only see what it would copy.

   Always make the card this way. Dragging the folder in Finder misses the hidden `.tmp_update` folder, and adds hidden files that Onion shows as games.
3. **Check it:** eject the card (on a Mac the kit ejects it for you), put it back in, and run the same command with `--check` at the end (Windows `-Check`). It must say "All the same".

   `make-card.sh --check` (kit card check) compares a card with a fresh one. On a card that has already been started in a Miyoo, it first says so (with that Miyoo's id), lists Onion's own first-start changes separately, and only calls the card bad if something else differs.

That's a finished card. Besides Onion and the game it has the kit's small receipt files, `.kit/base.manifest` and `ChristmasPark/pack.manifest`: they say what the kit put there, so later updates and resets know which files are whose. It never formats or deletes anything, only takes an empty card, and doesn't change the setup folder.

**Every start**, the first one too, opens Onion's main menu, even if the Miyoo was switched off or lost power in a game ([decision 0115](decisions/0115-boot-to-main-menu.md)). Christmas Park is under Favorites, as the only favourite, and in Recents. The main menu's game tab is called **Games** (Onion's "Game Consoles"), and Christmas Park is its own entry there, "Christmas Park" with a Christmas tree icon. Onion's "GBA" entry appears only once someone adds a GBA game of their own, and such a game never shows inside "Christmas Park" (miyoo-kit's plan, stage F). There is no old game, save or play time on it. To go back to starting in the last game: Apps, Tweaks, System, Startup, "Auto-resume last game".

**What it changes** compared with the setup folder:

| | |
|---|---|
| RetroArch | `autosave_interval = "5"` (was off) |
| Hotkeys off | MENU+L2 (load state), MENU+R2 (save state), MENU+R (fast forward) |
| Wi-Fi | off, saves battery (Settings turns it on) |
| Battery | Onion's red icon below 20%, save and exit at 5% |
| Start | always the main menu, never a game (Onion's "Auto-resume last game" is off) |
| Christmas Park | always starts at its title screen, also after switching off in the game; only going back from the GameSwitcher (MENU in the game) keeps your place. Other games go on where you left off, as Onion does it |
| Games tab | "Games" instead of "Game Consoles" (the kit's base); Christmas Park is its own entry, in `Emu/ChristmasPark` and `Roms/ChristmasPark` |
| MENU button | on Onion's screens it opens the options, with "Refresh roms" in a game list (Onion's default opens the GameSwitcher); in a game it still opens the GameSwitcher |
| Favourites, Recents | Christmas Park is the only favourite, with its cover picture. The Recents tab is on and starts with Christmas Park in it. Onion shows four of the five icons, so a small scroll bar under the selected one shows all five ([decision 0126](decisions/0126-main-menu-scroll-bar.md)) |
| Games menu | NES, SNES, GB, GBC, GBA, Atari 2600, PSX; empty until you put games in `Roms/FC`, `SFC`, `GB`, `GBC`, `GBA`, `ATARI`, `PS` |
| Look | theme "3DS mini by MarsTaco" (the others are still there), battery percentage shown |
| Sound | menu music off, mute off; games and menu clicks keep their sound |
| New | the save guard (below) |

Volume, brightness and the 15-minute sleep stay as in the setup folder. What isn't copied is listed in the kit's `base/leave-out.txt` (it was `tools/miyoo/card-leave-out.txt`). The old Game Boy Color Ping Pong (`--keep-gbc`) and cards without multiplayer are only in `make-card-legacy.sh`.

**Multiplayer** (in every release since v2.0.0, and on every card). `--multiplayer multiplayer/park/build/card/ChristmasPark` (`-Multiplayer`) makes Christmas Park open with a Single-player / Multi-player screen. It also makes Settings > Multi-player in the GBA game work (decision 0125). `multiplayer/park/build.sh` makes that folder (Mac only for now). Give the option with `--check` too. Nearby games need no Wi-Fi settings; LAN (called Home Wi-Fi before version 27), Direct (called Far away before version 25) and Server (called Park server before version 27) need the Miyoo connected to Wi-Fi once in Onion's settings.

## Test one card on a real Miyoo

Once per new version of these scripts. Then erase that card and make it again, so nobody gets your test save.

1. **Power cut:** earn a high score or an ornament (a small disk blinks in the top right). **Wait 15 seconds**, then take the battery out while it's on and not charging. (Holding POWER saves properly, so it proves nothing.) Start again: the main menu must open. Open the game: it must still be there.
2. **Repair:** switch off. On the computer, replace `Saves/CurrentProfile/saves/mGBA/christmas_park.srm` with an empty file of the same name. Start again and open the game: everything must be back.
3. **Battery warning:** unplugged, in Onion's Terminal app (install it with Package Manager), type `echo 14 > /tmp/percBat`, then start the game. Within 25 seconds a yellow line at the bottom left says "Battery low: 14%. Please charge me!" for about 9 seconds.
4. **Is the guard running?** After playing, `Saves/CurrentProfile/christmas_park_backup/mGBA/new.srm` is on the card.

## Reset a Miyoo over Wi-Fi

How Adam loads the gift Miyoos ([decision 0161](decisions/0161-load-over-wifi-same-as-sd-card.md)): each Miyoo on the same Wi-Fi as the Mac, with SSH on (Onion: Apps, Tweaks, Network, SSH). No card comes out. Mac only for now (on Windows the same `.sh` command should work in Git Bash, but nobody has tried it).

**A Miyoo straight out of the box is loaded by SD card the first time.** It has no Onion yet, so it has no SSH.
1. Make its card with `--ssh` (step 1 below, onto the empty FAT32 card), put it in and switch it on.
2. Join your Wi-Fi once in Onion's Settings (a new Miyoo knows no network). SSH is already on, from the card.
3. Every later load can go over Wi-Fi with `reset-miyoo.sh`.

The Miyoo's address is in Onion's Settings, Network, or on your router.

1. Build the game as for a new card (`gba/christmas_park.gba`, `multiplayer/park/build/card/ChristmasPark`). The kit makes the card image itself, with Wi-Fi and SSH on, as `make-card --ssh` would.
2. For each Miyoo: `tools/miyoo/reset-miyoo.sh "Onion OS Setup" <its address>`. Run it with `--dry-run` first to see what it would change.
   - It first reads the Miyoo's id. A Miyoo on the kit's family list needs `--name <its name>`: its other games and every game's saves stay (`--like-new` wipes the saves too, after the backup). Any other Miyoo is `--name gift`, the default, and is reset exactly as before.
   - It backs up the Miyoo's saves and settings to `~/Downloads/Miyoo/backups/`.
   - It makes every file on the card the image's (about 8 minutes over Wi-Fi), then checks every file.
   - It then asks you to **switch the Miyoo off and on**, and checks that the gift's settings applied with Wi-Fi still on.

**The same Miyoo as an SD card.** The fallback if Wi-Fi doesn't work: make a card with `make-card.sh ... --ssh` (Windows `-Ssh`) onto an empty FAT32 card and put it in. The result is the same Miyoo.
- **Removed:** saves, records, save states, play times, old `ChristmasPark_v*` folders, logs, and Onion's settings for that Miyoo.
- **Kept, only because a card can't hold them:**
  - the swap file in use;
  - the two files Onion mounts while it runs;
  - the Miyoo's SSH key;
  - the networks Christmas Park remembers.
- **Wi-Fi passwords:** the ones Onion saved are in the Miyoo's own memory, so both ways keep them.
- **Onion's own programs:** the reset refuses a Miyoo whose Onion differs from the image's. Use an SD card for that one.
- **Never use `reset-miyoo-legacy.sh` on a Miyoo that holds other games:** it wipes everything that isn't Christmas Park. The kit's reset knows every game.

**Updating the game on the two test Miyoos** (`multiplayer/park/device/deploy.sh`, addresses `MIYOO1`, `MIYOO2`) now runs `kit ssh update`: it backs up the game's saves first, checks every byte and writes the receipt. A Miyoo on the kit's family list needs its name in `MIYOO1_NAME` / `MIYOO2_NAME`.

- **Never `reboot` a Miyoo over SSH:** a Miyoo Mini Plus switches OFF instead, even plugged in. Use POWER.
- A Miyoo loaded either way keeps SSH on (onion/onion) and knows the networks it was on. Adam chose that for the gift Miyoos (0161). The card zips for others are made without `--ssh`.
- **SSH keys and card swaps:** each SD card carries its own SSH key, so a Miyoo with a new card looks like a new machine. The kit doesn't keep Miyoo SSH keys (it identifies each Miyoo by its id instead), so swapping cards never blocks it. `reset-miyoo-legacy.sh` still uses `~/.ssh/miyoo_known_hosts`: after a card swap, run `ssh-keygen -R <address> -f ~/.ssh/miyoo_known_hosts` once.

## The save guard

`christmas_park_guard.sh`, in `.tmp_update/startup/` on the card. Onion runs it at every start.
- **At the start, before a game can open:** if the save is missing, empty, cut short or damaged, the newest good backup goes back. If only one of its three save files is damaged, only that one. A good save is never replaced.
- **While a game runs:** every 3 seconds it makes Linux write everything to the card. When the save changed, it checks that it's whole and backs it up: the last two, and the save from before a "new game" (`keep.srm`).
- **Battery:** a message at 20, 15 and 10%, not while charging. If it can't be shown, the Miyoo buzzes three times.

**Progress is on the card about 10 seconds after the disk blinks, at worst** (RetroArch 5, the guard 3, writing 1 or 2). Without the guard it would be up to 40. If the power goes in the very moment the save is written, the backup is used: that can lose the last thing saved.

## A card that's already in use

Saves are kept. Switch off, card in the computer, then:
- Mac: `tools/miyoo/setup-card.sh /Volumes/ONION --rom gba/christmas_park.gba`
- Windows: `.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba`

It repairs what Christmas Park needs on the card (`kit card repair`): the autosave, the three hotkeys off, Christmas Park's lines in `Emu/GBA/launch.sh` (title screen, Single-player / Multi-player), the guard and title scripts, and the battery options. With `--rom` it then puts the new version on the card under the same name (so the save still belongs to it) and sets the old version's save states aside as `.old` (**a state from an older version can freeze the new one**: a state from v0.7.2 or older freezes v0.8 and later); that part is `setup-card-legacy.sh`'s. It doesn't change Wi-Fi or menus. Safe to run twice; `--dry-run` shows what the repair would change. **Run it again after every Onion update, reinstall or reset.**

- **Copied the ROM by hand, or the game starts with a frozen or black picture:** run it with `--clear-state` (`-ClearState`).
- **It says DIFFERENT:** that file overrides the autosave. Set `autosave_interval = "5"` in it and run the script again.
- **Start fresh.** One save file: press L on the game's save file screen. The whole card: switch off and delete `christmas_park.srm` in `Saves/CurrentProfile/saves/mGBA/` (and `gpSP/`) **and** the folder `Saves/CurrentProfile/christmas_park_backup`, or the guard brings the old save back. Then run it with `--clear-state`.
- **Get an old save back:** switch off, copy `keep.srm` (or `old.srm`) from `christmas_park_backup/mGBA/` over `saves/mGBA/christmas_park.srm`, then run it with `--clear-state`.
- **Remove the guard:** `--remove-guard` (`-RemoveGuard`).
- **Don't set Onion's "Save and exit" above 5% by hand:** at or below that number Onion closes the game within 15 seconds and switches off, every time, even while charging.

## Notes for whoever maintains this

- **The scripts are wrappers** (decision 0162): they find the kit, give it a packs list for this checkout (Christmas Park's `tools/miyoo/pack.txt`, the ROM and build, plus any other game's lines from `~/.config/miyoo-kit/packs.txt`) and run it with the same options. The work is in the kit. `tools/miyoo/kit-wrap.sh` and `kit-wrap.ps1` hold what they share. The `.ps1` ones run the `.sh` ones in Git Bash, so Mac and Windows run the same steps. `tools/miyoo/test_wrappers.sh` tests them with a pretend kit; `multiplayer/park/check.sh miyoo` runs it and checks `pack.txt` with the kit's rules (`tools/miyoo/kit-lint/`, a copy: don't edit it).
- **What Christmas Park puts on a card** is in `tools/miyoo/pack.txt`. Changing it (a new file in `ChristmasPark/`, a startup script, a RetroArch setting) means changing the kit's copy too.
- The `*-legacy` scripts are the old ones, kept for one release; the kit's tests prove its card equals theirs. Change each `.sh` together with its `.ps1`. **The `.ps1` files have not been run on Windows yet:** try the first one on an empty folder instead of a card.
- `card-files/`, `card-leave-out.txt` and `scroll-icons.sh` stay here until the wrappers have worked on a real Miyoo; the kit has its own copies (its `base/`).
- The setup's Onion starts GBA games with mGBA (32 KB saves, in `saves/mGBA/`). Newer Onion versions use gpSP (128 KB, `saves/gpSP/`). The guard handles both.
- `card-files/` is copied onto the card as it is (it has hidden files): the favourite, Recents, the menu options and the battery percentage. In `.tmp_update/config/`, `.name` means on and `.name_` off.
- **Starting in the main menu** is `.noAutoStart` (Onion then deletes `cmd_to_run.sh`, the last game, at every start), 0 in `startup/tab` and `startup/app` (both in `.tmp_update/config/`), and `.tmp_update/startup/boot_to_menu.sh`. That last one is for power lost while the GameSwitcher (MENU in a game) is open: Onion would open it again.
- **Starting at the title screen** is `.tmp_update/startup/christmas_park_title.sh`. It renames the game's automatic save state to `.old` at every boot, and when the game is opened from the menu: make-card adds a line to `Emu/GBA/launch.sh` for that. An Onion update can take that line out; then only the boot part works.
- **The main menu's scroll bar** is drawn into the theme's icons by `scroll-icons.sh` (the kit runs its own copy). It needs ffmpeg; without it the card has no scroll bar and the kit says so. On Windows that means ffmpeg on Git Bash's PATH (`make-card-legacy.ps1` never drew it).
- The card has no `active_theme` file on purpose. At the first start Onion sees that it doesn't match `system.json` and applies the theme itself.
- **The gift's settings win once per Miyoo and card version** (decision 0131). Onion keeps a settings file per Miyoo in `.tmp_update/config/system/<id>.json` (theme, volume, brightness, sleep, Wi-Fi) and copies it over `system.json` at every start. On a card that a Miyoo used before, even one whose files were deleted but not formatted (Onion's folders are hidden), the old theme would come back. So make-card also writes the gift's settings to `.tmp_update/config/christmas_park/system.json` with a version stamp (`card`), and `.tmp_update/startup/christmas_park_settings.sh` puts them back the first time that card version starts on a Miyoo, applies the theme's icons and saves them as that Miyoo's own. Later changes on that Miyoo stay until the next card. **A setting the gift needs goes in `card-files/` or in make-card's `want_system`, never only on one Miyoo:** whatever is set by hand on a Miyoo doesn't reach the zip.
- PSX needs no BIOS file: the core has a built-in substitute. A few games may still want a real one.
- **The Games entry** (miyoo-kit's plan, stage F): `tools/miyoo/games-entry/` holds what the kit puts on the card for it. `Emu/ChristmasPark/config.json` (the name and icon), `Emu/ChristmasPark/launch.sh` (one line: it runs Onion's own `Emu/GBA/launch.sh`, so the game gets the same core and the same saves as any GBA game, and Christmas Park's title and multi-player lines in that file still work), `Roms/ChristmasPark/miyoogamelist.xml` (the name "Christmas Park", which survives "Refresh roms") and `ChristmasPark_cache6.db`, Onion's game list made to match it by `make-cache.sh` (Mac, sqlite3; kept until a real Miyoo shows Onion builds it from the gamelist alone). The icon is drawn by `multiplayer/park/make_icon.py` (Pillow) into `christmas_park_icon.png`, which `multiplayer/park/build.sh` copies into `ChristmasPark/` as `christmas_park.png`.
- **What survives what:** "Refresh roms" rebuilds the list from `miyoogamelist.xml`, so the name stays "Christmas Park" (before the Games entry it became `christmas_park`). An Onion update puts Onion's `Emu/GBA/launch.sh` back without Christmas Park's lines; `kit ssh status` says so and `kit ssh repair` (or `setup-card.sh`) puts them back, as before. `Emu/ChristmasPark/` is no Onion package, so an update leaves it alone.
- **Moving a Miyoo from the old layout** (the game in `Roms/GBA`, until v2.8.x): the kit does it once, at the next update, repair or family reset, after backing everything up to the computer. It moves the favourites, recents, play history and GameSwitcher screenshots to the new place; saves don't move (they go by core and game name). Not yet updated, a Miyoo keeps working as before.
- **The `*-legacy` scripts know only the old layout.** `card-files/Roms/favourite.json` and `recentlist.json` stay in the old layout for them; the kit's are in `games-entry/Roms/`. `setup-card-legacy` puts the ROM where the card has it (`Roms/ChristmasPark` if that folder is there, never a second copy). `reset-miyoo-legacy.sh` and `deploy-legacy.sh` refuse a Miyoo that has `Roms/ChristmasPark`.
- `SH=dash dash tools/miyoo/test_guard.sh` tests the guard (about a minute); again with `CORE=gpSP`.
