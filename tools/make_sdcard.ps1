<#
.SYNOPSIS
  Builds the SD card folder layout for The Orange Box NX2 (and optionally Team Fortress 2)
  from the APKs and game files you own.

.DESCRIPTION
  Does the same thing as docs/SETUP.md, automatically:
    * pulls the arm64 libraries, extras_dir.vpk and fonts out of the APKs (an APK is just a ZIP file)
    * copies your game data folders next to them
  The result is a folder called "switch" inside -OutDir. Copy that folder to the root of your SD card.

  Nothing is downloaded and nothing is written outside -OutDir.

.PARAMETER OutDir        Where to build the layout (a "switch" folder is created inside it).
.PARAMETER EngineApk     The Source Engine Android APK (source-engine-v1.17.0025.apk).
.PARAMETER EpisodicApk   The episodic APK (episodic-1.06_96.apk). Needed for Episode One/Two.
.PARAMETER SteamHl2Dir   Your Steam "Half-Life 2" folder (steamapps\common\Half-Life 2), on the steam_legacy branch.
.PARAMETER Tf2Apk        Optional: the Team Fortress 2 ReClassic Android APK (tf2legacy-v1.0.0.apk).
.PARAMETER Tf2DataDir    Optional: the TF2 ReClassic cache folder that contains hl2, platform and tf2legacy.
.PARAMETER NroDir        Optional: folder holding the built hl2_nx2.nro (and tf2_nx2.nro) to copy in.
.PARAMETER MenuDir       Optional: a finished "menu" folder (see docs/MENU_ASSETS.md) to copy in.
.PARAMETER SkipGameData  Only extract libraries/fonts, do not copy the (large) game data folders.

.EXAMPLE
  .\make_sdcard.ps1 -OutDir D:\sd -EngineApk .\source-engine-v1.17.0025.apk -EpisodicApk .\episodic-1.06_96.apk `
      -SteamHl2Dir "C:\Program Files (x86)\Steam\steamapps\common\Half-Life 2"
#>
[CmdletBinding()]
param(
  [Parameter(Mandatory)] [string] $OutDir,
  [Parameter(Mandatory)] [string] $EngineApk,
  [string] $EpisodicApk,
  [string] $SteamHl2Dir,
  [string] $Tf2Apk,
  [string] $Tf2DataDir,
  [string] $NroDir,
  [string] $MenuDir,
  [switch] $SkipGameData
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem

$fontNames = 'dejavusans.ttf', 'dejavusans-bold.ttf', 'DroidSansFallback.ttf',
             'LiberationMono-Regular.ttf', 'Itim-Regular.otf'

# Extracts the entries of an APK (a ZIP) for which $map returns a destination path.
function Expand-Apk([string] $apk, [scriptblock] $map) {
  $zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $apk))
  try {
    foreach ($e in $zip.Entries) {
      if ($e.FullName.EndsWith('/')) { continue }
      $dest = & $map $e.FullName
      if ($dest) {
        New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
        [IO.Compression.ZipFileExtensions]::ExtractToFile($e, $dest, $true)
      }
    }
  } finally { $zip.Dispose() }
}

function Copy-Tree([string] $from, [string] $to) {
  if (-not (Test-Path $from)) { throw "Missing folder: $from" }
  Write-Host "  copying $from"
  robocopy $from $to /E /NFL /NDL /NJH /NJS /NP | Out-Null
  if ($LASTEXITCODE -ge 8) { throw "robocopy failed ($LASTEXITCODE) for $from" }
}

$hl2 = Join-Path $OutDir 'switch\hl2_nx'
Write-Host "== Half-Life 2 / Episodes -> $hl2"

# --- engine APK: 27 arm64 libs, extras_dir.vpk, fonts -------------------------------------
Expand-Apk $EngineApk {
  param($n)
  if ($n -like 'lib/arm64-v8a/*.so') { return Join-Path $hl2 ('lib\' + (Split-Path $n -Leaf)) }
  if ($n -eq 'assets/extras_dir.vpk') { return Join-Path $hl2 'assets\extras_dir.vpk' }
  if ($n -match '^assets/([^/]+)$' -and $fontNames -contains $Matches[1]) { return Join-Path $hl2 ('files\' + $Matches[1]) }
}
$libCount = (Get-ChildItem (Join-Path $hl2 'lib') -Filter *.so -File).Count
Write-Host "  engine libraries: $libCount (expected 27)"
if ($libCount -ne 27) { Write-Warning 'Expected 27 .so files. Is this the right (arm64) Source Engine APK?' }

# --- episodic APK: libclient.so + libserver.so --------------------------------------------
if ($EpisodicApk) {
  Expand-Apk $EpisodicApk {
    param($n)
    if ($n -match '^lib/arm64-v8a/(libclient|libserver)\.so$') { return Join-Path $hl2 ('lib\episodic\' + $Matches[1] + '.so') }
  }
  Write-Host "  episodic libraries: $((Get-ChildItem (Join-Path $hl2 'lib\episodic') -File).Count) (expected 2)"
} else {
  Write-Warning 'No -EpisodicApk given: Episode One/Two will not be playable.'
}

# --- game data from Steam -------------------------------------------------------------------
if ($SteamHl2Dir -and -not $SkipGameData) {
  foreach ($d in 'hl2', 'platform', 'episodic', 'ep2') {
    if (Test-Path (Join-Path $SteamHl2Dir $d)) { Copy-Tree (Join-Path $SteamHl2Dir $d) (Join-Path $hl2 $d) }
    else { Write-Warning "Steam folder has no '$d' (is that game installed?)" }
  }
}

# --- Team Fortress 2 ------------------------------------------------------------------------
if ($Tf2Apk) {
  $tf2 = Join-Path $OutDir 'switch\tf2_nx'
  Write-Host "== Team Fortress 2 -> $tf2"
  Expand-Apk $Tf2Apk {
    param($n)
    if ($n -like 'lib/arm64-v8a/*.so') { return Join-Path $tf2 ('lib\' + (Split-Path $n -Leaf)) }
    if ($n -eq 'assets/extras_dir.vpk') { return Join-Path $tf2 'assets\extras_dir.vpk' }
    if ($n -match '^assets/([^/]+)$' -and $fontNames -contains $Matches[1]) { return Join-Path $tf2 ('files\' + $Matches[1]) }
  }
  $n2 = (Get-ChildItem (Join-Path $tf2 'lib') -Filter *.so -File).Count
  Write-Host "  TF2 libraries: $n2 (expected 29)"
  if ($Tf2DataDir -and -not $SkipGameData) {
    foreach ($d in 'hl2', 'platform', 'tf2legacy') { Copy-Tree (Join-Path $Tf2DataDir $d) (Join-Path $tf2 $d) }
  }
}

# --- optional extras ------------------------------------------------------------------------
if ($NroDir) {
  foreach ($f in 'hl2_nx2.nro') {
    if (Test-Path (Join-Path $NroDir $f)) { Copy-Item (Join-Path $NroDir $f) $hl2 -Force }
  }
  if ($Tf2Apk -and (Test-Path (Join-Path $NroDir 'tf2_nx2.nro'))) {
    Copy-Item (Join-Path $NroDir 'tf2_nx2.nro') (Join-Path $OutDir 'switch\tf2_nx') -Force
  }
}
if ($MenuDir) { Copy-Tree $MenuDir (Join-Path $hl2 'menu') }

Write-Host ''
Write-Host "Done. Copy '$(Join-Path $OutDir 'switch')' to the root of your SD card."
