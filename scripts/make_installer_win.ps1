# Builds the Windows installers (VST3 + standalone, x64) of the Groove Knobs plugins:
#   dist\<Plugin>-<version>-Windows-Setup.exe (+ .sha256)
#   powershell -ExecutionPolicy Bypass -File scripts\make_installer_win.ps1 [-Plugin FF|BT|BW|PP|SIB|KL|SL|CR|HS|BL|DC|HU|Connect|Suite|All] [-SkipBuild]
# -Plugin Connect: dist\GrooveKnobsConnect-<version>-Windows-Setup.exe (Groove Knobs Connect alone);
# the suite installer also installs Connect (component "connect").
# Requires Visual Studio 2022 and Inno Setup 6 (winget install JRSoftware.InnoSetup).
#
# Free public download: without an Authenticode certificate, Windows
# SmartScreen shows "Windows protected your PC" (More info > Run anyway).
# To sign, set WIN_SIGN_CERT (path to .pfx) and WIN_SIGN_PASSWORD.
param([string]$Plugin = "All", [switch]$SkipBuild)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Ids = Get-Content (Join-Path $Root "cmake\GrooveIds.cmake") -Raw
$Build = Join-Path $Root "build-win"

# On GitHub Actions, a failure is also shown as an annotation (readable
# without signing in, unlike the log): its first error lines
function Report($Lines, $Pattern, $What) {
  $hits = $Lines | ForEach-Object { "$_" } | Select-String -Pattern $Pattern -Context 0,2 | Select-Object -First 25 |
    ForEach-Object { (@($_.Line) + $_.Context.PostContext) -join " | " }
  if ($env:GITHUB_ACTIONS) { Write-Host ("::error title=$What::" + (($hits -join "%0A") -replace "::", ": :")) }
  throw "$What failed"
}

if (-not $SkipBuild) {
  cmake -S $Root -B $Build -G "Visual Studio 17 2022" -A x64 -DGK_COPY_PLUGINS=OFF
  if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
  cmake --build $Build --config Release --parallel 2>&1 | Tee-Object -Variable BuildOut
  if ($LASTEXITCODE -ne 0) { Report $BuildOut "error|fatal" "Build" }
  ctest --test-dir $Build -C Release --output-on-failure 2>&1 | Tee-Object -Variable TestOut
  if ($LASTEXITCODE -ne 0) { Report $TestOut "FAILED|Failed|failed|with expansion|error|Exception" "Tests" }
}

function Sign($file) {
  if ($env:WIN_SIGN_CERT) {
    signtool sign /f $env:WIN_SIGN_CERT /p $env:WIN_SIGN_PASSWORD /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 $file
  }
}

# SHA-256 of the final (signed) installer, next to it: <Setup>.exe.sha256 —
# to paste in the site's admin (Groove Knobs Connect checks it against the
# signed manifest before running the installer)
function Write-Sha($file) {
  $h = (Get-FileHash $file -Algorithm SHA256).Hash.ToLower()
  Set-Content -Path "$file.sha256" -Value $h -NoNewline -Encoding ascii
  Write-Host "SHA-256: $h"
}

$Iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (-not $Iscc) { $Iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" }

$All = @{
  FF = @{ Name = "French Filter"; File = "FrenchFilter"; Dir = "french_filter\FrenchFilter_artefacts" };
  BT = @{ Name = "Boogie Trio";   File = "BoogieTrio";   Dir = "boogie_trio\BoogieTrio_artefacts" };
  BW = @{ Name = "Backwash";      File = "Backwash";     Dir = "backwash\Backwash_artefacts" };
  PP = @{ Name = "Pew Pew";       File = "PewPew";       Dir = "pew_pew\PewPew_artefacts" };
  SIB = @{ Name = "Sing It Back"; File = "SingItBack";   Dir = "sing_it_back\SingItBack_artefacts" };
  KL = @{ Name = "Kick Lock";     File = "KickLock";     Dir = "kick_lock\KickLock_artefacts" };
  SL = @{ Name = "Slapper";       File = "Slapper";      Dir = "slapper\Slapper_artefacts" };
  CR = @{ Name = "Crackle";       File = "Crackle";      Dir = "crackle\Crackle_artefacts" };
  HS = @{ Name = "Head Spin";     File = "HeadSpin";     Dir = "headspin\HeadSpin_artefacts" };
  BL = @{ Name = "Ballroom";      File = "Ballroom";     Dir = "ballroom\Ballroom_artefacts" };
  DC = @{ Name = "Daft Chunk";    File = "DaftChunk";    Dir = "daft_chunk\DaftChunk_artefacts" };
  HU = @{ Name = "Hands Up";      File = "HandsUp";      Dir = "hands_up\HandsUp_artefacts" }
}
$Targets = if ($Plugin -eq "All") { @("FF", "BT", "BW", "PP", "SIB", "KL", "SL", "CR", "HS", "BL", "DC", "HU") } elseif ($Plugin -eq "Suite" -or $Plugin -eq "Connect") { @() } else { @($Plugin) }

# Groove Knobs Connect: its own installer (with -Plugin Connect or All), and the suite's "connect" component
$ConnectArt = Join-Path $Build "apps\connect\GrooveKnobsConnect_artefacts\Release"
$ConnectExe = Join-Path $ConnectArt "Groove Knobs Connect.exe"
if ($Plugin -eq "All" -or $Plugin -eq "Suite" -or $Plugin -eq "Connect") { Sign $ConnectExe }
if ($Plugin -eq "All" -or $Plugin -eq "Connect") {
  $ConnectVersion = [regex]::Match($Ids, "set\(CONNECT_VERSION\s+`"([^`"]+)`"").Groups[1].Value
  & $Iscc "/DMyAppVersion=$ConnectVersion" "/DConnectDir=$ConnectArt" (Join-Path $Root "installer\windows\GrooveKnobsConnect.iss") 2>&1 | Tee-Object -Variable IsccOut
  if ($LASTEXITCODE -ne 0) { Report $IsccOut "Error|error|not found|cannot|No files" "Inno Setup (Connect)" }
  $Setup = Join-Path $Root ("dist\GrooveKnobsConnect-$ConnectVersion-Windows-Setup.exe")
  Sign $Setup
  Write-Sha $Setup
  Write-Host "Installer: $Setup"
}

foreach ($P in $Targets) {
  $Info = $All[$P]
  $Version = [regex]::Match($Ids, "set\(${P}_VERSION\s+`"([^`"]+)`"").Groups[1].Value
  $Art = Join-Path $Build ("plugins\" + $Info.Dir + "\Release")
  Sign (Join-Path $Art ("Standalone\" + $Info.Name + ".exe"))
  Get-ChildItem (Join-Path $Art ("VST3\" + $Info.Name + ".vst3")) -Recurse -Filter *.vst3 -File | ForEach-Object { Sign $_.FullName }
  $SendArt = Join-Path $Build "plugins\kick_lock_send\KickLockSend_artefacts\Release"
  if ($P -eq "KL") { Get-ChildItem (Join-Path $SendArt "VST3\Kick Lock Send.vst3") -Recurse -Filter *.vst3 -File | ForEach-Object { Sign $_.FullName } }
  & $Iscc "/DPlugin=$P" "/DMyAppVersion=$Version" "/DBuildDir=$Art" "/DSendDir=$SendArt" (Join-Path $Root "installer\windows\GrooveKnobs.iss") 2>&1 | Tee-Object -Variable IsccOut
  if ($LASTEXITCODE -ne 0) { Report $IsccOut "Error|error|not found|cannot|No files" "Inno Setup ($P)" }
  $Setup = Join-Path $Root ("dist\" + $Info.File + "-$Version-Windows-Setup.exe")
  Sign $Setup
  Write-Sha $Setup
  Write-Host "Installer: $Setup"
}

# The whole suite in one installer (with -Plugin All or -Plugin Suite)
if ($Plugin -eq "All" -or $Plugin -eq "Suite") {
  $SuiteVersion = [regex]::Match($Ids, "set\(GK_SUITE_VERSION\s+`"([^`"]+)`"").Groups[1].Value
  $Behind = @()
  # (HU: not in the suite yet, its own version)
  foreach ($P in ($All.Keys | Where-Object { $_ -ne "HU" })) {
    $V = [regex]::Match($Ids, "set\(${P}_VERSION\s+`"([^`"]+)`"").Groups[1].Value
    if ($V -ne $SuiteVersion) { $Behind += "$P is $V but the suite is $SuiteVersion (cmake/GrooveIds.cmake)" }
  }
  # -Plugin All: a plug-in released alone runs ahead of the suite, skip it
  if ($Behind.Count -gt 0) {
    if ($Plugin -eq "Suite") { throw ($Behind -join "; ") }
    Write-Host ("Suite skipped: " + ($Behind -join "; "))
  } else {
  & $Iscc "/DMyAppVersion=$SuiteVersion" "/DBuildRoot=$(Join-Path $Build 'plugins')" "/DConnectDir=$ConnectArt" (Join-Path $Root "installer\windows\GrooveKnobsSuite.iss") 2>&1 | Tee-Object -Variable IsccOut
  if ($LASTEXITCODE -ne 0) { Report $IsccOut "Error|error|not found|cannot|No files" "Inno Setup (suite)" }
  $Setup = Join-Path $Root ("dist\GrooveKnobs-$SuiteVersion-Windows-Setup.exe")
  Sign $Setup
  Write-Sha $Setup
  Write-Host "Installer: $Setup"
  }
}
