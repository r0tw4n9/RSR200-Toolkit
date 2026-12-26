# Puts the RSR200 settings file rsr200.conf into a folder of your choice and
# points the driver to it (user environment variable RSR200_CONFIG).
#
#   powershell -ExecutionPolicy Bypass -File .\tools\setup-settings.ps1 -Folder C:\radio\RSR200\config [-FtdiDll C:\radio\RSR200\bin\FTD3XXWU.dll]
#
# An existing rsr200.conf there is kept. Without one, the file that was used so
# far is copied (the one RSR200_CONFIG names, else the one in the settings folder
# below %APPDATA%); the old file stays as it is. Without any, it starts from
# rsr200.conf.example. A [welle-io] section is added if missing.
#
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [Parameter(Mandatory = $true)][string]$Folder,
    [string]$FtdiDll = "",
    [switch]$NoEnvironment # only the file, RSR200_CONFIG stays as it is
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
[void][System.IO.Directory]::CreateDirectory($Folder)
$conf = Join-Path $Folder "rsr200.conf"

if (-not (Test-Path $conf)) {
    $used = @([Environment]::GetEnvironmentVariable("RSR200_CONFIG", "User"), $env:RSR200_CONFIG, (Join-Path $env:APPDATA "SoapyRSR200\rsr200.conf")) |
        Where-Object { $_ -and $_ -ne "none" -and (Test-Path $_) } | Select-Object -First 1
    if ($used) {
        Copy-Item $used $conf
        Write-Host "Copied $used to $conf"
    } else {
        $text = Get-Content -Raw (Join-Path $root "driver\rsr200.conf.example")
        if ($FtdiDll -ne "") { $text = $text.Replace("# ftdi_dll = C:\path\to\FTD3XXWU.dll", "ftdi_dll = $FtdiDll") }
        Set-Content -Encoding ASCII -NoNewline -Path $conf -Value $text
        Write-Host "Created $conf"
    }
}
$text = Get-Content -Raw $conf
if ($FtdiDll -ne "" -and $text -match '(?m)^[ \t]*ftdi_dll[ \t]*=.*$' -and $Matches[0].Trim() -ne "ftdi_dll = $FtdiDll") {
    $text = [regex]::Replace($text, '(?m)^[ \t]*ftdi_dll[ \t]*=[^\r\n]*', "ftdi_dll = $($FtdiDll.Replace('$', '$$'))")
    Set-Content -Encoding ASCII -NoNewline -Path $conf -Value $text
    Write-Host "Set ftdi_dll = $FtdiDll in $conf"
}
if ($text -notmatch '(?im)^\s*\[welle-io\]') {
    Add-Content -Encoding ASCII -Path $conf -Value "`r`n[welle-io]`r`n# welle.io (DAB, Band III) through rsr200_server.exe section=welle-io: always the VHF input.`r`ninput1 = vhf`r`n# vhf_preamp = true`r`n"
    Write-Host "Added a [welle-io] section (VHF input) to $conf"
}

if (-not $NoEnvironment -and [Environment]::GetEnvironmentVariable("RSR200_CONFIG", "User") -ne $conf) {
    [Environment]::SetEnvironmentVariable("RSR200_CONFIG", $conf, "User")
    Write-Host "Set RSR200_CONFIG=$conf for your user (programs started from now on read it)"
}
Write-Host "Settings file: $conf"
