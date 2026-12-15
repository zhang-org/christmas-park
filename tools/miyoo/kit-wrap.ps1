# kit-wrap.ps1: what make-card.ps1 and setup-card.ps1 share (decision 0162). Dot-sourced, never run. They run the .sh
# wrapper of the same name in Git Bash (Git for Windows), and that runs miyoo-kit, which is plain sh: so the Mac and
# Windows run the very same steps. Works in Windows PowerShell 5.1.

function Die($t) { Write-Host "ERROR: $t" -ForegroundColor Red; exit 1 }

# Git Bash's bash.exe, or $null. Never Windows' own bash.exe in System32: that one starts WSL, another Linux.
function Find-GitBash {
  $c = @()
  foreach ($d in $env:ProgramFiles, $env:ProgramW6432, ${env:ProgramFiles(x86)}) { if ($d) { $c += (Join-Path $d 'Git\bin\bash.exe') } }
  if ($env:LOCALAPPDATA) { $c += (Join-Path $env:LOCALAPPDATA 'Programs\Git\bin\bash.exe') }
  $git = Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($git) { $c += (Join-Path (Split-Path (Split-Path $git.Path)) 'bin\bash.exe') }   # ...\Git\cmd\git.exe -> ...\Git\bin\bash.exe
  $b = Get-Command bash -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($b) { $c += $b.Path }
  foreach ($p in $c) {
    if ($p -and ($p -notmatch '\\(System32|SysWOW64|Sysnative|WindowsApps)\\') -and (Test-Path -LiteralPath $p -PathType Leaf)) { return $p }
  }
  return $null
}

# a Windows path (relative or full, like E:\ or .\gba\christmas_park.gba) as Git Bash writes it (/e/, /c/Users/...)
function To-BashPath([string]$p) {
  $full = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($p)
  if ($full -match '^([A-Za-z]):\\?(.*)$') { return '/' + $Matches[1].ToLower() + '/' + ($Matches[2] -replace '\\', '/') }
  Die "'$p' is not on a drive with a letter (like C:\ or E:\), so Git Bash can't reach it."
}

# Invoke-Wrapper SCRIPT ARGS LEGACY: runs tools\miyoo\SCRIPT in Git Bash with ARGS; returns its exit code
function Invoke-Wrapper([string]$script, [string[]]$a, [string]$legacy) {
  $bash = Find-GitBash
  if (-not $bash) {
    Write-Host "ERROR: this script now runs miyoo-kit in Git Bash (decision 0162), and Git for Windows isn't installed. Nothing was changed." -ForegroundColor Red
    Write-Host "  Install it from https://git-scm.com/download/win (the default choices are fine), open a new PowerShell window, and run this again."
    Write-Host "  Until then the old script still works: .\tools\miyoo\$legacy"
    return 1
  }
  $keepKit = $env:MIYOO_KIT; $keepLegacy = $env:KW_LEGACY
  try {
    if ($env:MIYOO_KIT -match '^[A-Za-z]:') { $env:MIYOO_KIT = To-BashPath $env:MIYOO_KIT }
    $env:KW_LEGACY = ".\tools\miyoo\$legacy"
    # (Out-Host: what bash prints goes to the screen, not into this function's return value)
    & $bash (To-BashPath (Join-Path $PSScriptRoot $script)) @a | Out-Host
    return $LASTEXITCODE
  } finally { $env:MIYOO_KIT = $keepKit; $env:KW_LEGACY = $keepLegacy }
}
