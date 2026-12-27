# Build

Only needed if you want to build the files yourself instead of taking them from the
[Releases](https://github.com/r0tw4n9/RSR200-Toolkit/releases) page. Where each file goes
afterwards is in [Install in your program](install.md).

## Everything at once (Windows)

`build-all.cmd` builds RSR200 Control, `rsr200_server` and the driver for every program you use,
installs them, and prints a summary at the end:

1. Install what the single builds need: MSYS2 for OnAir (see [OnAir](#onair-msys2)),
   Visual Studio 2022 Build Tools with the C++ workload, CMake and Git for the
   others, vcpkg and PothosSDR for SDR++ (see [SDR++](#sdr)).
2. Close the programs, since Windows cannot replace a DLL that is in use.
3. If another program brought an RSR200 driver and settings of its own, `build-all` shows which
   settings file is in use and asks before it goes on: `RSR200_CONFIG` then points to this
   installation, and the drivers in the programs you named are replaced. To build without
   changing any of that, use `build-all.cmd -Trial <folder>`.
4. Double-click `build-all.cmd`. On the first run it creates `build-all.json` from
   `build-all.example.json` and stops. Enter your folders there; leave a program empty to skip
   it. Then double-click it again.

`Root` is the RSR200's own folder, for everything that is not inside a program's folder:

| Folder | What is in it |
|---|---|
| `C:\radio\RSR200\bin` | `FTD3XXWU.dll`, `rsr200_server.exe`, `rsr200_control.exe`, `start-welle-io.cmd`, `start-foxsdr.cmd` |
| `C:\radio\RSR200\config` | the [settings file](settings.md#settings-file) `rsr200.conf` |
| `C:\radio\RSR200\data` | where the window of RSR200 Control was; the program makes it |
| `C:\radio\RSR200\modules` | the drivers. FoxSDR's, one folder per SoapySDR ABI (`0.9`), is used from there; the others are copies |

The script creates `rsr200.conf`, or copies the one used so far (the one `RSR200_CONFIG` names,
else the one in `%APPDATA%\SoapyRSR200`; the old file stays), writes the DLL's path into it, and
sets the user environment variable `RSR200_CONFIG` to it. If `FTD3XXWU.dll` is not in `bin` (or at
`FtdiDll`, if you set that), it stops before building and says where to download it.

`build-all.cmd -Only onair,sdrpp` builds only some (names: onair, sdrangel, foxsdr, sdrpp, server,
control). `build-all.cmd -Trial C:\temp\trial` goes through all steps but installs into that
folder only; `tools\package.ps1 -Trial C:\temp\trial` makes the zip of a release from it.

## Control panel app

`build-programs.ps1 -Only control` with Visual Studio 2022. It fetches the
[webview](https://github.com/webview/webview) library; the window is WebView2, part of Windows 10 and 11.

## rtl_tcp server

`build-programs.ps1 -Only server` with Visual Studio 2022. It needs no SoapySDR.

## Linux

```sh
sudo apt install cmake g++ git libgtk-3-dev libwebkit2gtk-4.1-dev libsoapysdr-dev
./build-linux.sh                  # rsr200_server, RSR200 Control and the SoapySDR driver, then the tests
sudo ./build-linux.sh --install   # to /usr/local, with the udev rule for the RSR200
```

For USB put `libftd3xx.so` from FTDI's [D3XX for Linux](https://ftdichip.com/drivers/d3xx-drivers/)
into `/usr/local/lib`; over LAN it is not needed. Not yet tried with a real RSR200 on Linux. The
same script builds on macOS, which has hardly been tried.

## OnAir (MSYS2)

You need Windows 10/11, 64 bit. The module must be built with the same
toolchain as OnAir's Windows build (MSYS2 **UCRT64**) and for the same SoapySDR
ABI. OnAir brings its own **SoapySDR 0.8** (its log says "SoapySDR 0.8.0"), so
the script builds SoapySDR 0.8.1 (same ABI "0.8" and device interface) into
`deps/` and the module against it. MSYS2's own soapysdr package is 0.9 and does
**not** fit OnAir. A module built with Visual Studio or PothosSDR will not load
either.

1. Install MSYS2 from <https://www.msys2.org>.
2. Open **MSYS2 UCRT64** from the Start menu (not "MSYS2 MSYS", not "MINGW64").
3. Go to the `driver` folder and run the build script:

   ```sh
   cd /c/Users/<you>/Desktop/RSR200-Toolkit/driver
   ./build-msys2.sh
   ```

   It installs git, the compiler and CMake with pacman, builds SoapySDR 0.8.1,
   builds the module, runs the tests and puts `rsr200_onair.dll` into `out/`.
   For a program that uses SoapySDR 0.9, run `SOAPY_VERSION=0.9.0 ./build-msys2.sh`.

If the folder is in a GitHub repository, `.github/workflows/windows.yml` builds
the same DLL there and offers it for download under the workflow run.

## FoxSDR

[FoxSDR](https://github.com/wonderingStars/foxsdr) reaches radios it has no own
driver for through SoapySDR. Its Windows build brings an MSVC `SoapySDR.dll`
from vcpkg (SoapySDR 0.9.0, ABI "0.9" at the time of writing), so it needs its
own build of the driver. FoxSDR shows no driver settings: use the
[settings file](settings.md#settings-file) for antenna power, RLA4 direction, preamp,
CH2 and the rest. The input (HF1, VHF, HF2) is FoxSDR's antenna choice, and ATT
is its gain.

Needs Visual Studio 2022 (or its Build Tools) with the C++ workload, CMake and Git,
as for SDRangel below. In PowerShell, in the `plugins\foxsdr` folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build-foxsdr-module.ps1 -FoxsdrInstall "C:\Program Files\FoxSDR" -FtdiDll "C:\RSR200\FTD3XXWU.dll"
```

It reads the ABI from FoxSDR's `SoapySDR.dll`, builds that SoapySDR version and
the driver, runs the tests, and then:

* copies `rsr200_foxsdr.dll` to `<Rsr200Root>\modules\<ABI>` (for example
  `C:\radio\RSR200\modules\0.9` with `-Rsr200Root C:\radio\RSR200`, as
  build-all does; without it to `%LOCALAPPDATA%\SoapyRSR200\modules<ABI>`),
* writes `start-foxsdr.cmd` (in `<Rsr200Root>\bin`, else next to that folder) and a desktop shortcut
  **FoxSDR (RSR200)** to it. The starter sets `SOAPY_SDR_PLUGIN_PATH` for FoxSDR
  alone and starts `foxsdr-slint.exe` (`-FoxsdrExe cascade.exe` for the older
  program). FoxSDR reads that variable to find extra modules. The starter also
  sets `RSR200_SECTION=cascade`, so the driver reads the `[cascade]` section of
  `rsr200.conf` whichever FoxSDR program loads it,
* with `-Rsr200Root` or `-SettingsFolder` creates `rsr200.conf` there with a `[cascade]` section to fill in, if there is no settings file yet. `-FtdiDll` writes the path of the
  x64 `FTD3XXWU.dll` into it, since FoxSDR's own folder is write-protected.

The script does **not** set `SOAPY_SDR_PLUGIN_PATH` for your user: every SoapySDR
program would then load this driver, and a program with an `rsr200` driver of its
own (WavViewDX) could no longer open the receiver ("SoapySDR::Device::make() no
match"). Version 1.1.0 of the script did set it; the script now takes such entries
out of the user variable again. `-NoPluginPath` only builds.

## SDR++

Current SDR++ releases no longer include SoapySDR support, so the `plugins/sdrpp/`
folder has a native SDR++ source module, `rsr200_source`. It uses the same
RSR200 code as the SoapySDR driver (`driver/src/Receiver.cpp`). It has the same
settings, in SDR++'s source menu: device, ADC clock, sample rate, sample width,
input (HF1/VHF/HF2), gain (ATT), antenna power +12 V, VHF preamp, ADC combining,
auto ATT, GPS clock control and I/Q swap, plus a status line (temperature, GPS,
overload, lost packets).

An SDR++ module must be built with Visual Studio, from the same SDR++ source as
the `sdrpp_core.dll` it loads into.

1. Install:
   * Visual Studio 2022 (Community or the free Build Tools) with **Desktop development with C++**.
     Visual Studio *Code* is a different program and does not include the C++ compiler. Quickest install:
     `winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"`
   * [CMake](https://cmake.org) and [Git](https://git-scm.com)
   * [vcpkg](https://vcpkg.io): `git clone https://github.com/microsoft/vcpkg C:\vcpkg` then `C:\vcpkg\bootstrap-vcpkg.bat`
   * [PothosSDR](https://downloads.myriadrf.org/builds/PothosSDR/) into `C:\Program Files\PothosSDR` (SDR++ takes its volk library from there)
2. In PowerShell, in the `plugins\sdrpp` folder:

   ```powershell
   Set-ExecutionPolicy -Scope Process Bypass
   .\build-sdrpp-module.ps1 -Vcpkg C:\vcpkg -SdrppInstall "C:\path\to\your\sdrpp"
   ```

   It installs fftw3, glfw3 and zstd with vcpkg, gets the SDR++ source, adds the
   module, builds only the SDR++ core and `rsr200_source`, and copies
   `rsr200_sdrpp.dll` into your SDR++ `modules` folder (and removes an old
   `rsr200_source.dll`). `-SdrppRef` picks the
   SDR++ version to build against (a tag or commit; default `master`, which
   matches a recent nightly).

If SDR++ crashes when it loads the module, the module was built from a different
SDR++ version than the one you run: build again with `-SdrppRef` set to your
version, or run the `sdrpp.exe` from `plugins\sdrpp\work\build\Release` together with it.

## SDRangel

SDRangel uses SoapySDR drivers, but its Windows build brings its own
`SoapySDR.dll`, built with Visual Studio. Current builds use SoapySDR commit
`1667b4e` (ABI "0.8-3"), so drivers go in `lib\SoapySDR\modules0.8-3`. The
`modules0.7` folder that the installer creates is a leftover and is not used.
The driver must be built the same way, so it is a different DLL from the OnAir one.

You need Visual Studio 2022 or its Build Tools with the C++ workload (see "SDR++"
above), CMake and Git. In PowerShell, in the `plugins\sdrangel` folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build-sdrangel-module.ps1 -SdrangelInstall "C:\Program Files\SDRangel"
```

It reads the ABI from SDRangel's own `SoapySDR.dll`, builds the matching SoapySDR
with Visual Studio, then the driver and its tests, and copies `rsr200_sdrangel.dll`
into `lib\SoapySDR\modules<ABI>` (creating that folder). Writing to
`C:\Program Files` needs an administrator PowerShell; otherwise copy
`plugins\sdrangel\out\rsr200_sdrangel.dll` there yourself. To force a version, pass
`-SoapyRef` with a SoapySDR tag or commit.

## Test without a program

In the MSYS2 UCRT64 shell, in the `driver` folder, with `FTD3XXWU.dll` there or on the PATH.
Use the SoapySDRUtil that the script built (0.8.1): MSYS2's own one is 0.9 and
does not load a module built for OnAir.

```sh
export PATH="$PWD/deps/soapysdr-0.8.1/bin:$PATH" SOAPY_SDR_PLUGIN_PATH="$PWD/out"   # works for SoapySDRUtil
SoapySDRUtil --info          # must say "ABI Version: v0.8" and list rsr200
SoapySDRUtil --probe="driver=rsr200"
SoapySDRUtil --args="driver=rsr200" --rate=7.8125e6 --direction=RX
```

The last command streams and prints the rate it receives; stop it with Ctrl+C.
`--probe` lists the settings, sample rates and sensors and shows the serial
number and firmware the receiver reported.
