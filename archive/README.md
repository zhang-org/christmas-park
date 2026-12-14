# Archive

Old work that is no longer built, tested or shipped, kept instead of deleted. Adam and Charly both wrote parts of it, and it shows how the project got here. Moving it back is one `git mv`. Nothing in `gba/`, `multiplayer/`, `tools/` or CI uses anything in this folder ([decision 0158](../docs/decisions/0158-cleanup-and-archive.md)).

Don't add new work here. Only move things in when nothing uses them any more, and add a line to the tables below.

## `gbc/`: the Game Boy Color prototypes

The first two games, for the ModRetro Chromatic, built with GBDK-2020 (C). Moved from the repo root on 2026-12-14.

| Was | Now |
|---|---|
| `src/` (`common/`, `flappy/`, `pingpong/`) | `archive/gbc/src/` |
| `build.sh`, `build.ps1` | `archive/gbc/build.sh`, `archive/gbc/build.ps1` |
| `deploy.ps1` | `archive/gbc/deploy.ps1` |
| README.md's "Chromatic mini games" half | [gbc/README.md](gbc/README.md) |
| DEVELOPMENT_NOTES.md sections 1-6 and 9 | [gbc/NOTES.md](gbc/NOTES.md) |

They still build. The scripts work from their own folder, so they needed no changes: `archive/gbc/build.sh` (Mac, GBDK in `~/gbdk`) or `archive\gbc\build.ps1` (Windows, GBDK in `C:\gbdk`) writes `archive/gbc/build/flappy.gbc` and `pingpong.gbc` (ignored by git). GBDK warnings 158 and 110 are harmless.

## `multiplayer/`: the first two-player tests

From before the Christmas Park multiplayer park (decision [0118](../docs/decisions/0118-multiplayer.md)). Moved from `multiplayer/` on 2026-12-14, with the same layout, contents unchanged.

| Was | Now | What it is |
|---|---|---|
| `multiplayer/pingpong/` | `archive/multiplayer/pingpong/` | The first two-player Ping Pong core for the Miyoo |
| `multiplayer/netplay-test/` | `archive/multiplayer/netplay-test/` | RetroArch netplay measurements on two Miyoos (Docker and on-device scripts, `results.txt`) |
| `multiplayer/wifi-test/` | `archive/multiplayer/wifi-test/` | Wi-Fi link measurements (`wifitest.c`, direct link scripts) |
| `multiplayer/core/twodots.c`, `twodots_libretro.info`, `build.sh` | `archive/multiplayer/core/` | "Two Dots", the smallest libretro core, used by the netplay tests |

`netplay-test/`, `wifi-test/` and `core/` keep their layout, so their scripts still find each other. `pingpong/` doesn't build as it is any more: its `core.c` includes `../core/libretro.h`, which stayed in `multiplayer/core/` because the park uses it, and its `make_assets.py` looks for `../../gba`, now one level short.

`multiplayer/core/libretro.h` must stay where it is: `multiplayer/park/` and `multiplayer/server/` include it.
