<#
.SYNOPSIS
Repairs an Onion OS SD card for Christmas Park with miyoo-kit's "kit card repair" (decisions 0113, 0162).

.DESCRIPTION
Same job as setup-card.sh (the Mac version): it runs setup-card.sh in Git Bash (Git for Windows). Change both together.
It puts back RetroArch's SRAM autosave (autosave_interval = "5") and the three hotkeys off, Christmas Park's lines in
Emu\GBA\launch.sh, the save guard and title scripts, and Onion's low-battery options. Run it AFTER installing Onion and
booting it once, and again after every Onion update, "Reinstall" or "Reset RetroArch configuration".
Safe to run twice. Never touches save files (.srm/.sav). The kit is at $env:MIYOO_KIT, or ..\miyoo-kit next to this
repo. setup-card-legacy.ps1, the old script, is kept for one release. See docs/miyoo-setup.md. Works in Windows
PowerShell 5.1.

.PARAMETER Card
The card's drive or folder, e.g. E:\

.PARAMETER Rom
Optional: also copy this ROM to Roms\ChristmasPark\ (Roms\GBA\ on a card from before the Games entry) and set the game's save states aside as <name>.old,
always: another version's state would freeze the new game (this part runs setup-card-legacy.sh).

.PARAMETER ClearState
Only set the save states aside (if you copied a new ROM by hand).

.PARAMETER RemoveGuard
Take the save guard off the card again (its backups stay): runs setup-card-legacy.sh alone.

.PARAMETER DryRun
Only say what the repair would change.

.EXAMPLE
.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba
#>
param(
  [Parameter(Mandatory = $true, Position = 0)][string]$Card,
  [string]$Rom = "",
  [switch]$ClearState,
  [switch]$RemoveGuard,
  [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'kit-wrap.ps1')

$a = @((To-BashPath $Card))
if ($Rom) { $a += @('--rom', (To-BashPath $Rom)) }
if ($ClearState) { $a += '--clear-state' }
if ($RemoveGuard) { $a += '--remove-guard' }
if ($DryRun) { $a += '--dry-run' }
exit (Invoke-Wrapper 'setup-card.sh' $a 'setup-card-legacy.ps1')
