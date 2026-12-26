# Install in your program

For the ready-built files, on Windows 10 or 11, 64 bit. On Linux you
[build the programs yourself](build.md#linux).

## 1. What you need first

* The RSR200 works with Reuter's own software, with the USB driver "FTDI
  SuperSpeed-FIFO Bridge" installed. (Over LAN no USB driver is needed, see
  [LAN](settings.md#lan).)
* FTDI's **64-bit** `FTD3XXWU.dll`. It is not part of this project, because
  FTDI does not allow passing it on. Download the D3XX driver package from
  <https://ftdichip.com/drivers/d3xx-drivers/> and take the file from its
  **x64** folder. The `FTD3XXWU.dll` next to HDSDR belongs to Reuter's 32-bit
  ExtIO DLL and does not work here. With the old USB driver ("FTDI FT601 USB
  3.0 Bridge Device") use the x64 `FTD3XX.dll` instead.
* Close HDSDR and any other program that uses the RSR200: only one program at
  a time can open it.

## 2. Download

Get the zip from the [Releases](https://github.com/r0tw4n9/RSR200-Toolkit/releases) page (under
**Assets**) and unpack it, for example so that `C:\radio\RSR200\bin` is there afterwards. You only
need the driver of the program you use:

| File in the zip | For | Copy to |
|---|---|---|
| `modules\onair\0.8\rsr200_onair.dll` | OnAir-SDR | `<OnAir folder>\lib\SoapySDR\modules0.8` |
| `modules\sdrangel\0.8-3\rsr200_sdrangel.dll` | SDRangel | `<SDRangel folder>\lib\SoapySDR\modules0.8-3` |
| `modules\0.9\rsr200_foxsdr.dll` | FoxSDR | stays there, with a starter, see [FoxSDR](#foxsdr) |
| `modules\sdrpp\rsr200_sdrpp.dll` | SDR++ | `<SDR++ folder>\modules` |
| `bin\rsr200_server.exe` | welle.io and other rtl_tcp programs | stays there |
| `bin\rsr200_control.exe` | the [control panel](panel.md), for every program | stays there |
| `config\rsr200.conf.example` | the [settings file](settings.md#settings-file) | the same folder, renamed to `rsr200.conf` |

Windows may warn about a downloaded file ("Windows protected your PC"): choose
**More info > Run anyway**, or right-click the zip > **Properties** > **Unblock** before you unpack it.

## Coming from an earlier version

Close the radio programs and put the new files in the place of the old ones. Your settings stay:
the driver reads the same `rsr200.conf` as before, the one `RSR200_CONFIG` names or
`%APPDATA%\SoapyRSR200\rsr200.conf`, and what you set inside OnAir, SDR++ or SDRangel is kept by
those programs.

* From 1.0.0: delete the files with the old names, `librsr200Support.dll` (OnAir),
  `rsr200Support.dll` (SDRangel) and `rsr200_source.dll` (SDR++). Two copies of the driver in one
  folder get in each other's way.
* New since 1.1.0: antenna supply is kept for each input. After the update check that the input
  with your active antenna still has its +12 V.
* If another program has installed an RSR200 driver of its own, copying a file from this zip over
  it replaces that driver. Keep only one of the two in each radio program.
* `rsr200_tcp.exe` is now `rsr200_server.exe`. A section `[rsr200_tcp]` in `rsr200.conf` still counts.

## OnAir

1. Copy `FTD3XXWU.dll` (64 bit) next to `OnAir.exe`.
2. Copy `rsr200_onair.dll` into `<OnAir folder>\lib\SoapySDR\modules0.8` (next
   to `libremoteSupport.dll`) and start OnAir again.
3. Pick **Reuter RSR200 [serial]** in the source list. If it is not there, use
   the SoapySDR device string `driver=rsr200`.
4. The RSR200's own settings (inputs, antennas, RLA4 direction, ATT, ADC
   combining, ...) are in OnAir's left panel under **Radio settings**
   ("Radioeinstellungen" in German). The section is collapsed at first, so it
   is easy to miss:

   ![OnAir radio settings for the RSR200](onair-radio-settings.png)

If OnAir's log says "Windows error 193", the `FTD3XXWU.dll` is the 32-bit one.

**Known OnAir bug:** OnAir 5.2 does not send a radio setting to a running
receiver when it is set back to its default value. For example, CH1 antenna
`RLA4` → `Off` leaves the antenna power on, and CH1 input `VHF` → `HF1` stays
on VHF. Stop the radio and start it again: OnAir then sends all settings. This
is reported as [adswill/OnAir-SDR#945](https://github.com/adswill/OnAir-SDR/issues/945).
The [control panel](panel.md) does not have this problem.

## SDRangel

1. Copy `FTD3XXWU.dll` (64 bit) next to `sdrangel.exe`.
2. Create the folder `<SDRangel folder>\lib\SoapySDR\modules0.8-3` and copy
   `rsr200_sdrangel.dll` into it. (The `modules0.7` folder that SDRangel's
   installer creates is a leftover and is not used.) In `C:\Program Files`
   Windows asks for administrator rights.
3. Start SDRangel with the `--soapy` option, for example with a shortcut to
   `sdrangel.exe --soapy`. Without it SDRangel does not look for SoapySDR
   devices at all.
4. Add an Rx device and pick **SoapySDR ... Reuter RSR200**. Input (antenna),
   ATT gain, sample rate and the settings are in the SoapySDR device panel.

## FoxSDR

FoxSDR finds extra drivers only through the variable `SOAPY_SDR_PLUGIN_PATH`.
Do **not** set it for your whole user account: other programs would then load
this driver too, and a program with an RSR200 driver of its own (WavViewDX)
could no longer open the receiver. Start FoxSDR with a small starter instead:

1. Copy `rsr200_foxsdr.dll` into `C:\radio\RSR200\modules\0.9` and
   `FTD3XXWU.dll` into `C:\radio\RSR200\bin`. The release notes say which
   SoapySDR version the file is built for; if it is 0.8, use `modules\0.8`
   here and in the starter.
2. Create `C:\radio\RSR200\bin\start-foxsdr.cmd` with Notepad, with these lines
   (change the FoxSDR folder if yours is elsewhere):

   ```bat
   @echo off
   set "SOAPY_SDR_PLUGIN_PATH=C:\radio\RSR200\modules\0.9;%SOAPY_SDR_PLUGIN_PATH%"
   set "RSR200_SECTION=cascade"
   start "" "C:\radio\FoxSDR\foxsdr-slint.exe" %*
   ```

   Then right-click it > **Send to > Desktop (create shortcut)**.
3. Put `ftdi_dll = C:\radio\RSR200\bin\FTD3XXWU.dll` into `rsr200.conf` (see
   [Settings file](#settings-file)).
4. Start FoxSDR with that shortcut (started from its own shortcut, FoxSDR does
   not see the driver) and pick **Reuter RSR200 [serial]** in its
   source list. The input is FoxSDR's antenna choice, ATT is its gain.

FoxSDR shows no other driver settings. Set antenna power, RLA4 direction and
the rest in the [control panel](panel.md), or in the `[cascade]` section of
`rsr200.conf`, then close and open the radio again.

## SDR++

1. Copy `FTD3XXWU.dll` (64 bit) next to `sdrpp.exe`.
2. Copy `rsr200_sdrpp.dll` into SDR++'s `modules` folder.
3. Start SDR++. In **Module Manager**, add an instance of type `rsr200_source`
   (name it e.g. "RSR200") and press **+**. Then pick **RSR200** as the source.
4. The menu has a CH1 block (input, VHF preamp, antenna, RLA4 direction, ATT),
   a CH2 block (input, ADC combining, antenna, RLA4 direction, ATT) and the
   receiver settings. For LAN choose **RSR200 over LAN** in the device list.
5. For the control panel set **Control** to **External panel**. The menu's CH1,
   CH2 and receiver controls are then greyed out and follow what the panel
   sets; SDR++ keeps those values for the next start.

The SDR++ module is built for a recent SDR++ nightly. If SDR++ crashes when it
loads the module, your SDR++ is a different version: update SDR++ to a
current nightly, or [build the module](build.md#sdr) for your version.

## welle.io (and other rtl_tcp programs)

welle.io has no SoapySDR on Windows, so `rsr200_server.exe` serves the RSR200 as an rtl_tcp server.

1. Copy `FTD3XXWU.dll` next to `rsr200_server.exe`.
2. Start `rsr200_server.exe section=welle-io` (for example with a shortcut, with `section=welle-io`
   added to its target) and leave its window open.
3. In welle.io, once: **Settings > Hardware**, choose **rtl_tcp**, address `127.0.0.1`, port
   `1234`. Then scan or pick a channel.

More in [rtl_tcp server](rtl_tcp-server.md).

## The control panel

Copy `rsr200_control.exe` into `C:\radio\RSR200\bin` and make a desktop
shortcut to it. Start your program's stream first, then the panel. How to use
it: [Control panel guide](panel.md).

## Settings file

Programs that show few settings (FoxSDR, welle.io) take the rest from a text
file, `rsr200.conf`. Rename `driver/rsr200.conf.example` to `rsr200.conf`, put it into
`C:\radio\RSR200\config` and tell the driver where it is, once: Start menu >
"Edit environment variables for your account" > **New**, name `RSR200_CONFIG`,
value `C:\radio\RSR200\config\rsr200.conf`. Without that variable the driver
looks in `%APPDATA%\SoapyRSR200\rsr200.conf`. What goes into the file:
[RSR200 settings](settings.md#settings-file).

RSR200 Control keeps the place of its window in the folder `data` beside `bin`, or in
`%APPDATA%\SoapyRSR200` if you used it before.
