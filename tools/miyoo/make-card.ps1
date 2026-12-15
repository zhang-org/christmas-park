<#
.SYNOPSIS
Makes a ready-to-gift Christmas Park SD card from an Onion setup folder, with miyoo-kit (decision 0162).

.DESCRIPTION
Same job as make-card.sh (the Mac version): it runs make-card.sh in Git Bash (Git for Windows), and that runs
miyoo-kit's "kit card make". Change both together. The card must be empty and FAT32. Nothing on it is formatted or
deleted, and the setup folder isn't changed. The kit is at $env:MIYOO_KIT, or ..\miyoo-kit next to this repo.
make-card-legacy.ps1, the old script, is kept for one release: it still does -KeepGbc, a card without -Multiplayer,
and -Check of its own cards. See docs/miyoo-setup.md. Works in Windows PowerShell 5.1.

.PARAMETER Source
The Onion setup folder.

.PARAMETER Card
The SD card (E:\) or an empty folder.

.PARAMETER Rom
christmas_park.gba

.PARAMETER KeepGbc
Not needed any more: use make-card-legacy.ps1 for that.

.PARAMETER Multiplayer
  The folder multiplayer\park\build\card\ChristmasPark: opening the game then first shows Single-player / Multi-player
  (decision 0119). Every card has it. Give it with -Check too.
.PARAMETER Ssh
Wi-Fi and SSH on (for Miyoos loaded over Wi-Fi with reset-miyoo.sh, decision 0161). Give it with -Check too.
.PARAMETER Check
Copy nothing: check a card made before. Use it after taking the card out and in again, before its first start.
.PARAMETER DryRun
Only say what the card would get.

.EXAMPLE
.\tools\miyoo\make-card.ps1 '.\Onion OS Setup' E:\ -Rom .\gba\christmas_park.gba -Multiplayer .\multiplayer\park\build\card\ChristmasPark
#>
param(
  [Parameter(Mandatory = $true, Position = 0)][string]$Source,
  [Parameter(Mandatory = $true, Position = 1)][string]$Card,
  [Parameter(Mandatory = $true)][string]$Rom,
  [switch]$KeepGbc,
  [string]$Multiplayer,
  [switch]$Ssh,
  [switch]$Check,
  [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'kit-wrap.ps1')

if ($KeepGbc) { Die "-KeepGbc isn't needed any more (decision 0162). For a card with the old Ping Pong, use .\tools\miyoo\make-card-legacy.ps1." }
if (-not $Multiplayer) { Die "give -Multiplayer .\multiplayer\park\build\card\ChristmasPark: every card has the multiplayer park now (decision 0162). For a card without it, use .\tools\miyoo\make-card-legacy.ps1." }
if (-not (Test-Path -LiteralPath $Multiplayer -PathType Container)) { Die "'$Multiplayer' is not the multiplayer build (multiplayer/park/build.sh makes it)." }
if (Get-ChildItem -LiteralPath $Multiplayer -Force | Where-Object { $_.Name -match '^who\.txt' }) {
  Die "'$Multiplayer' has a Miyoo's saves in it (who.txt): use the build folder (multiplayer/park/build.sh makes it), never a Miyoo's ChristmasPark folder."
}

$a = @((To-BashPath $Source), (To-BashPath $Card), '--rom', (To-BashPath $Rom), '--multiplayer', (To-BashPath $Multiplayer))
if ($Ssh) { $a += '--ssh' }
if ($Check) { $a += '--check' }
if ($DryRun) { $a += '--dry-run' }
exit (Invoke-Wrapper 'make-card.sh' $a 'make-card-legacy.ps1')
