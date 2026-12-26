# Builds rsr200_control.exe and rsr200_server.exe with Visual Studio and, with -Install, puts
# them into a folder. The drivers are built by build-all.ps1, which calls this script too.
#
# Needs: Visual Studio 2022 or its Build Tools with the C++ workload, CMake, Git, and
# internet at the first run (CMake fetches the webview library).
#
#   powershell -ExecutionPolicy Bypass -File .\build-programs.ps1 [-Install C:\radio\RSR200\bin]
#       [-Only control,server] [-NoShortcut] [-FtdiDll <file>] [-WelleIo <folder>]
#
# -FtdiDll: the x64 FTD3XXWU.dll, copied next to the programs.
# -WelleIo: welle.io's folder; creates start-welle-io.cmd, which starts rsr200_server and welle.io.
#
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [string]$Install = "",
    [string[]]$Only = @(),
    [string]$FtdiDll = "",
    [string]$WelleIo = "",
    [switch]$NoShortcut
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$exes = [ordered]@{ "control" = "rsr200_control.exe"; "server" = "rsr200_server.exe" }
$Only = @($Only | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim().ToLower() } | Where-Object { $_ })
foreach ($o in $Only) { if (-not $exes.Contains($o)) { throw "Unknown program '$o'. Known: $($exes.Keys -join ', ')" } }
$want = @($exes.Keys | Where-Object { $Only.Count -eq 0 -or $Only -contains $_ })
$build = Join-Path $root "build"

$flags = @($exes.Keys | ForEach-Object { "-DRSR200_$($_.ToUpper())=$(if ($want -contains $_) { 'ON' } else { 'OFF' })" })
cmake -S $root -B $build -A x64 @flags
if ($LASTEXITCODE -ne 0) { throw "configure failed" }
cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "build failed" }

$out = Join-Path $root "out"
[void][System.IO.Directory]::CreateDirectory($out)
$files = @($want | ForEach-Object { Join-Path $build "apps\rsr200_$_\Release\$($exes[$_])" })
if ($want -contains "server") { $files += Join-Path $root "panel\rsr200-control.cmd" }
$files += (Join-Path $root "LICENSE"), (Join-Path $root "THIRD-PARTY-LICENSES.txt")
Copy-Item $files $out -Force
Write-Host "Built: $(($files | ForEach-Object { Split-Path -Leaf $_ }) -join ', ') in $out"
if ($Install -eq "") { return }

[void][System.IO.Directory]::CreateDirectory($Install)
$Install = (Resolve-Path $Install).Path
Copy-Item $files $Install -Force
Write-Host "Copied to $Install"
$ftdiHere = Join-Path $Install "FTD3XXWU.dll"
if ($FtdiDll -ne "" -and [System.IO.Path]::GetFullPath($FtdiDll) -ne $ftdiHere) {
    if (-not (Test-Path $FtdiDll)) { throw "$FtdiDll not found" }
    Copy-Item $FtdiDll $Install -Force
}
if (-not (Test-Path $ftdiHere)) { Write-Warning "FTD3XXWU.dll is not in ${Install}: rsr200_server will not find an RSR200 on USB (LAN works)." }

if ($WelleIo -ne "" -and $want -contains "server") {
    $welleExe = Join-Path $WelleIo "welle-io.exe"
    if (-not (Test-Path $welleExe)) { Write-Warning "$welleExe not found; start-welle-io.cmd starts it anyway." }
    $cmd = Join-Path $Install "start-welle-io.cmd"
    @(
        '@echo off'
        'rem Starts the RSR200 rtl_tcp server in its own window, then welle.io.'
        'rem In welle.io choose rtl_tcp, address 127.0.0.1, port 1234 (once).'
        'rem section=welle-io: the server reads [welle-io] of rsr200.conf (VHF input).'
        'start "RSR200 rtl_tcp server (welle.io)" "%~dp0rsr200_server.exe" section=welle-io %*'
        'timeout /t 3 /nobreak >nul'
        "start """" ""$welleExe"""
    ) | Set-Content -Encoding ASCII $cmd
    Write-Host "Created $cmd"
}

if (-not $NoShortcut -and $want -contains "control") {
    try {
        $sc = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath("Desktop")) "RSR200 Control.lnk"))
        $sc.TargetPath = Join-Path $Install $exes["control"]
        $sc.WorkingDirectory = $Install
        $sc.Description = "RSR200 control panel"
        $sc.Save()
        Write-Host "Created the desktop shortcut RSR200 Control"
    } catch {
        Write-Warning "No desktop shortcut created ($_). The program is in $Install."
    }
}
