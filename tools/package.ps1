# Makes the zip for a release from a trial build:
#
#   .\build-all.cmd -Trial C:\temp\trial
#   powershell -ExecutionPolicy Bypass -File .\tools\package.ps1 -Trial C:\temp\trial
#
# Only the files named here go in. FTDI's FTD3XXWU.dll, which the trial needs and has, never
# does (its licence), nor rsr200.conf (your settings) or the starters (your folders).
#
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [Parameter(Mandatory = $true)][string]$Trial,
    [string]$Out = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$from = Join-Path $Trial "RSR200"
if ($Out -eq "") { $Out = Join-Path $root "out" }
$version = (Select-String -Path (Join-Path $root "driver/src/Version.hpp") -Pattern 'define RSR200_VERSION "([^"]+)"').Matches[0].Groups[1].Value
$name = "rsr200-toolkit-$version-windows-x64"
$stage = Join-Path $Out $name
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }

$bin = "rsr200_control.exe", "rsr200_server.exe", "rsr200-control.cmd"
foreach ($d in "bin", "modules", "config") { [void][System.IO.Directory]::CreateDirectory((Join-Path $stage $d)) }
foreach ($f in $bin) { Copy-Item (Join-Path $from "bin/$f") (Join-Path $stage "bin") }
$modules = (Resolve-Path (Join-Path $from "modules")).Path
$found = @(Get-ChildItem -Recurse -File $modules | Where-Object { $_.Name -match '^rsr200_(onair|sdrangel|foxsdr|sdrpp)\.dll$' })
foreach ($d in "onair", "sdrangel", "foxsdr", "sdrpp") { if ($found.Name -notcontains "rsr200_$d.dll") { throw "rsr200_$d.dll is not in $modules" } }
foreach ($f in $found) {
    $to = Join-Path $stage ("modules" + $f.DirectoryName.Substring($modules.Length))
    [void][System.IO.Directory]::CreateDirectory($to)
    Copy-Item $f.FullName $to
}
Copy-Item (Join-Path $root "driver/rsr200.conf.example") (Join-Path $stage "config")
Copy-Item (Join-Path $root "LICENSE"), (Join-Path $root "THIRD-PARTY-LICENSES.txt"), (Join-Path $root "README.md"), (Join-Path $root "CHANGELOG.md") $stage
Copy-Item -Recurse (Join-Path $root "docs") $stage
if (Get-ChildItem -Recurse $stage | Where-Object { $_.Name -like "*ftd3xx*" -or $_.Name -eq "rsr200.conf" }) { throw "a file that must not be shipped is in $stage" }

# Not Compress-Archive: in Windows PowerShell 5.1 it writes "\" into the zip, and some programs then make no folders
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$stage = (Resolve-Path $stage).Path
$zip = "$stage.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($f in Get-ChildItem -Recurse -File $stage) {
        $entry = $name + $f.FullName.Substring($stage.Length).Replace("\", "/")
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $f.FullName, $entry, [System.IO.Compression.CompressionLevel]::Optimal)
    }
} finally { $archive.Dispose() }
"$((Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower())  $name.zip" | Set-Content -Encoding ASCII (Join-Path $Out "SHA256SUMS.txt")
Write-Host "Made $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB) and SHA256SUMS.txt"
