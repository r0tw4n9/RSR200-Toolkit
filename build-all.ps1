# Builds and installs everything in one go: RSR200 Control and rsr200_server
# (build-programs.ps1) and the RSR200 driver for every program you use, OnAir-SDR
# (MSYS2 UCRT64), SDRangel, FoxSDR and SDR++ (Visual Studio).
#
# The folders come from build-all.json next to this script (copy
# build-all.example.json and edit it). A program whose folder is empty or
# missing is skipped. Double-click build-all.cmd, or in PowerShell:
#   powershell -ExecutionPolicy Bypass -File .\build-all.ps1 [-Config my.json] [-Only onair,sdrpp] [-Trial <folder>]
#
# These two programs come first, so that a problem with a driver for another
# program cannot hold them back. Every step stands on its own: when one fails, the
# others still run, and the summary at the end says what is installed and what is not.
#
# -Trial <folder>: does everything, but installs into that folder only. No other
#   program, shortcut or environment variable is touched.
#
# Close the programs before you run it: Windows cannot replace a DLL that is in use.
#
# Needs what the single builds need: MSYS2 for OnAir, Visual Studio 2022 (or
# its Build Tools) with the C++ workload, CMake and Git for the others, vcpkg
# and PothosSDR for SDR++. See docs/build.md.
#
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [string]$Config = "",
    [string[]]$Only = @(),
    [string]$Trial = ""
)
$ErrorActionPreference = "Stop"
# -Only onair,sdrpp arrives as one string through powershell -File.
$suite = "control", "server"
$Only = @($Only | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim().ToLower() } | Where-Object { $_ })
foreach ($o in $Only) { if ($o -notin ($suite + "onair", "sdrangel", "foxsdr", "sdrpp")) { throw "Unknown name '$o' after -Only" } }
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
if ($Config -eq "") { $Config = Join-Path $root "build-all.json" }
if (-not (Test-Path $Config)) {
    $example = Join-Path $root "build-all.example.json"
    Copy-Item $example $Config
    Write-Host "Created $Config from build-all.example.json."
    Write-Host "Enter your folders there (leave a program empty to skip it), then run this again."
    exit 1
}
$cfg = Get-Content -Raw $Config | ConvertFrom-Json
function Get-Setting([string]$name, [string]$default = "") {
    $p = $cfg.PSObject.Properties[$name]
    if ($p -and $p.Value) { return [string]$p.Value }
    return $default
}
function Wanted([string]$name) { return ($Only.Count -eq 0) -or ($Only -contains $name) }

# One folder for everything that is not inside another program's folder:
#   <Root>\bin      the programs, FTD3XXWU.dll, start-*.cmd
#   <Root>\config   rsr200.conf
#   <Root>\data     made by RSR200 Control: where its window was
#   <Root>\modules  the RSR200 drivers for other programs: FoxSDR's, one folder per SoapySDR ABI, is used from here; onair, sdrangel
#                   and sdrpp are copies
$rsrRoot = Get-Setting "Root" "C:\radio\RSR200"
# Another installation in use, for example a radio program that brings its own RSR200 driver?
$inUse = [Environment]::GetEnvironmentVariable("RSR200_CONFIG", "User")
if ($Trial -eq "" -and $inUse -and $inUse -ne "none" -and (Test-Path $inUse) -and $inUse -ne (Join-Path $rsrRoot "config\rsr200.conf")) {
    Write-Host "The RSR200 settings in use belong to another folder: $inUse" -ForegroundColor Yellow
    Write-Host "If you go on, RSR200_CONFIG points to $rsrRoot\config from now on, and the RSR200 drivers"
    Write-Host "in the programs named in $Config are replaced. The settings file is copied unless one is there."
    Write-Host "To build without changing anything: build-all.cmd -Trial <folder>"
    # In quotes: without any input Read-Host gives nothing at all, and that must count as a no
    $answer = "$(Read-Host 'Go on? (y/n)')".Trim()
    if ($answer -match "^(y|yes|j|ja)$") { Write-Host "Going on." } else { Write-Host "Nothing was built."; exit 1 }
}
$ftdiDefault = Join-Path $rsrRoot "bin\FTD3XXWU.dll"
if ($Trial -ne "") {
    [void][System.IO.Directory]::CreateDirectory($Trial)
    $rsrRoot = Join-Path (Resolve-Path $Trial).Path "RSR200"
}
$bin = Join-Path $rsrRoot "bin"
$configDir = Join-Path $rsrRoot "config"
foreach ($d in $bin, $configDir, (Join-Path $rsrRoot "modules")) {
    if (-not (Test-Path $d)) { [void][System.IO.Directory]::CreateDirectory($d) }
}

# FTDI's FTD3XXWU.dll (64 bit) cannot come with this project: FTDI's licence
# does not allow passing it on, so you download it yourself. Without it
# nothing can open the RSR200, so the script stops here before building.
$ftdiDll = Get-Setting "FtdiDll" $ftdiDefault
if ($Trial -eq "" -and -not (Test-Path $ftdiDll)) { # an earlier install has it: the bin folder next to the config folder in use
    $used = [Environment]::GetEnvironmentVariable("RSR200_CONFIG", "User")
    if ($used -and $used -ne "none") {
        $there = Join-Path (Split-Path -Parent (Split-Path -Parent $used)) "bin\FTD3XXWU.dll"
        if (Test-Path $there) { Copy-Item $there $ftdiDll; Write-Host "Copied $there to $ftdiDll" }
    }
}
$ftdiMissing = [bool]($ftdiDll -and -not (Test-Path $ftdiDll))
function Show-FtdiNote {
    Write-Host ""
    Write-Host "ERROR: FTD3XXWU.dll is missing" -ForegroundColor Red
    Write-Host "Not found: $ftdiDll" -ForegroundColor Yellow
    Write-Host "This file is FTDI's USB library and has to be provided by you (it cannot be" -ForegroundColor Yellow
    Write-Host "included here). Without it no program can open the RSR200." -ForegroundColor Yellow
    Write-Host "  1. Download the D3XX driver package for Windows from" -ForegroundColor Yellow
    Write-Host "     https://ftdichip.com/drivers/d3xx-drivers/" -ForegroundColor Yellow
    Write-Host "  2. Unpack it and copy FTD3XXWU.dll from its x64 folder to" -ForegroundColor Yellow
    Write-Host "     $ftdiDll" -ForegroundColor Yellow
    Write-Host "     (the 64-bit one; the FTD3XXWU.dll next to HDSDR / Reuter's ExtIO is 32 bit)." -ForegroundColor Yellow
    Write-Host "  3. Run build-all again." -ForegroundColor Yellow
    Write-Host "(Another place: set FtdiDll in build-all.json to the file's full path.)" -ForegroundColor Yellow
    Write-Host ""
}
if ($ftdiMissing) {
    Show-FtdiNote
    Write-Host "Nothing was built." -ForegroundColor Red
    exit 1
}
$ftdiForSteps = $ftdiDll

# With -Trial, a stand-in for another program's folder: only what the build scripts read from it
function Get-Target([string]$name, [string]$real, [string[]]$folders, [string[]]$files = @()) {
    if ($Trial -eq "") { return $real }
    $there = Join-Path (Resolve-Path $Trial).Path $name
    foreach ($d in @($folders)) { [void][System.IO.Directory]::CreateDirectory((Join-Path $there $d)) }
    foreach ($f in $files) { Copy-Item (Join-Path $real $f) $there -Force }
    return $there
}

$onair = Get-Setting "OnAir"
$sdrangel = Get-Setting "SDRangel"
$foxsdr = Get-Setting "FoxSDR"
$sdrpp = Get-Setting "SDRpp"
$programs = @($suite | Where-Object { Wanted $_ })
$steps = @("Settings")
if ($programs.Count -gt 0) { $steps += "Programs" }
if ($onair -and (Wanted "onair")) { $steps += "OnAir" }
if ($sdrangel -and (Wanted "sdrangel")) { $steps += "SDRangel" }
if ($foxsdr -and (Wanted "foxsdr")) { $steps += "FoxSDR" }
if ($sdrpp -and (Wanted "sdrpp")) { $steps += "SDR++" }
Write-Host "Steps: $($steps -join ', '). This takes several minutes, and at times nothing new appears."
Write-Host "Please leave this window open until the summary is shown." -ForegroundColor Yellow

$results = [ordered]@{}
# Keeps a driver just built in <Root>\modules\<folder> as well.
function Keep-Driver([string]$file, [string]$folder) {
    $to = Join-Path $rsrRoot "modules\$folder"
    [void][System.IO.Directory]::CreateDirectory($to)
    Copy-Item $file $to -Force
}

function Run-Step([string]$name, [scriptblock]$body) {
    Write-Host ""
    Write-Host "######## Step $($steps.IndexOf($name) + 1) of $($steps.Count): $name ########" -ForegroundColor Cyan
    try {
        & $body
        $script:results[$name] = "OK"
    } catch {
        Write-Host "$name failed: $_" -ForegroundColor Red
        $script:results[$name] = "FAILED: $_"
    }
}

# --- Settings file: <Root>\config\rsr200.conf ---
Run-Step "Settings" {
    & (Join-Path $root "tools\setup-settings.ps1") -Folder $configDir -FtdiDll $ftdiForSteps -NoEnvironment:($Trial -ne "")
}

# --- RSR200 Control and rsr200_server ---
if ($programs.Count -gt 0) {
    Run-Step "Programs" {
        & (Join-Path $root "build-programs.ps1") -Install $bin -Only $programs -FtdiDll $ftdiForSteps -WelleIo (Get-Setting "WelleIo") -NoShortcut:($Trial -ne "")
    }
}


# --- OnAir-SDR: MinGW (MSYS2 UCRT64) against SoapySDR 0.8, as OnAir's own build ---
if ($onair -and (Wanted "onair")) {
    Run-Step "OnAir" {
        $msys = Get-Setting "Msys2" "C:\msys64"
        $bash = Join-Path $msys "usr\bin\bash.exe"
        if (-not (Test-Path $bash)) { throw "MSYS2 not found in $msys (setting Msys2). Install it from https://www.msys2.org" }
        if (-not (Test-Path (Join-Path $onair "lib\SoapySDR"))) { throw "$onair\lib\SoapySDR not found. Is OnAir the folder of OnAir.exe?" }
        $posix = & (Join-Path $msys "usr\bin\cygpath.exe") -u $root
        $env:MSYSTEM = "UCRT64"
        $env:CHERE_INVOKING = "1"
        & $bash -lc "cd '$posix/driver' && ./build-msys2.sh"
        if ($LASTEXITCODE -ne 0) { throw "build-msys2.sh failed" }
        Keep-Driver (Join-Path $root "driver\out\rsr200_onair.dll") "onair\0.8"
        $mods = Join-Path (Get-Target "OnAir" $onair @("lib\SoapySDR")) "lib\SoapySDR\modules0.8"
        if (-not (Test-Path $mods)) { [void][System.IO.Directory]::CreateDirectory($mods) }
        $old = Join-Path $mods "librsr200Support.dll"
        if (Test-Path $old) { Remove-Item -Force $old; Write-Host "Removed the old $old" }
        Copy-Item (Join-Path $root "driver\out\rsr200_onair.dll") $mods -Force
        Write-Host "Copied rsr200_onair.dll to $mods"
    }
}

# --- SDRangel: MSVC against SDRangel's own SoapySDR ABI ---
if ($sdrangel -and (Wanted "sdrangel")) {
    Run-Step "SDRangel" {
        & (Join-Path $root "plugins\sdrangel\build-sdrangel-module.ps1") -SdrangelInstall (Get-Target "SDRangel" $sdrangel @("lib") @("SoapySDR.dll")) -Keep (Join-Path $rsrRoot "modules\sdrangel")
    }
}

# --- FoxSDR: MSVC against FoxSDR's SoapySDR ABI, started through start-foxsdr.cmd ---
if ($foxsdr -and (Wanted "foxsdr")) {
    Run-Step "FoxSDR" {
        & (Join-Path $root "plugins\foxsdr\build-foxsdr-module.ps1") -FoxsdrInstall $foxsdr -FtdiDll $ftdiForSteps -Rsr200Root $rsrRoot -NoShortcut:($Trial -ne "")
    }
}

# --- SDR++: native module, built in the SDR++ source tree ---
if ($sdrpp -and (Wanted "sdrpp")) {
    Run-Step "SDR++" {
        & (Join-Path $root "plugins\sdrpp\build-sdrpp-module.ps1") -Vcpkg (Get-Setting "Vcpkg" "C:\vcpkg") -SdrppRef (Get-Setting "SdrppRef" "master") -SdrppInstall (Get-Target "SDRpp" $sdrpp @("modules"))
        Keep-Driver (Join-Path $root "plugins\sdrpp\out\rsr200_sdrpp.dll") "sdrpp"
    }
}

Write-Host ""
Write-Host "######## Summary ########" -ForegroundColor Cyan
$failed = $false
foreach ($k in $steps) {
    $v = $results[$k]
    if ($v -eq "OK") { Write-Host ("{0,-18} installed" -f $k) -ForegroundColor Green }
    else { Write-Host ("{0,-18} NOT installed, {1}" -f $k, $v) -ForegroundColor Red; $failed = $true }
}
if ($Trial -ne "") { Write-Host "Trial run: everything is in $Trial, nothing else was changed." }
if ($failed) {
    Write-Host "What is marked NOT installed is as it was before. The reason is in the text above." -ForegroundColor Yellow
    exit 1
}
Write-Host "Everything is installed."
