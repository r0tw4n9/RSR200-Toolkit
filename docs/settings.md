# RSR200 settings

Everything the driver (OnAir, SDRangel, FoxSDR), the SDR++ module
and `rsr200_server` accept: settings, device arguments, the
settings file `rsr200.conf` and profiles. Most of it can also be set in the
[control panel](panel.md) without typing anything.

## What the driver supports

| | |
|---|---|
| Inputs ("antenna") | `HF1` (default), `VHF`, `HF2` |
| Frequency | 0 - 250 MHz. The RSR200 covers 1 kHz to about 250 MHz: HF1/HF2 up to 66 MHz, VHF above (above half the ADC clock in a higher Nyquist zone) |
| Sample rates | ADC clock / 2, 4, 8, 16, 32, 64. At the default 125 MHz that is 62.5, 31.25, 15.625, 7.8125, 3.90625 and 1.953125 MSps. With the `auto_clock` setting the ADC clock moves to reach the rate asked for |
| Gain | one element `ATT`, -28 to +7 dB in 1 dB steps (the RSR200's attenuator, 0 dB = attenuator value 7). It sets the channel you listen to: channel 2 for HF2, else channel 1. `gain1`/`gain2` set each channel |
| Sample width | 24 bit up to about 33 MSps, 16 bit above it (setting `bits`) |
| Stream formats | CF32 and CS16. One RX channel, or two with `dsp_mode=dual` (two receivers: SoapySDR channels 0 and 1) |
| Connection | USB 3, or LAN with `lan=<ip>` (see [LAN](#lan)) |
| Sensors | `temperature`, `gps_correction`, `gps_state`, `gps_ppb`, `gps_error_ppb`, `gps_resolution_ppb`, `gps_wander_ppb` (see [control protocol](control-protocol.md)), `overload`, `overload1`, `overload2`, `auto_att_active`, `lost_packets`, `dropped_packets` |

## Settings

Settings (in OnAir: **Radio settings**, in this order):

| Key | Shown as | Values | |
|---|---|---|---|
| `control` | Control | host / external | Who sets antenna, supply, direction, ATT and diversity: this program (default) or the [control panel](panel.md). With `external` the program's own values for them are ignored |
| `input1` | CH1 input | hf1 / vhf | Input of channel 1 |
| `vhf_preamp` | CH1 VHF preamp | true / false | The 24 dB VHF preamplifier |
| `ant1` | CH1 antenna | off / 12v / rla4 / rap2 | Control unit 1, on HF1 or VHF (whichever channel 1 uses): off, plain +12 V, RLA4 (+12 V with direction data), or RAP2 (the preselector for VHF, +12 V with the frequency). Given while channel 1 is on HF1, `rap2` waits for the VHF input |
| `rap2_filter` | (panel, receiver) | auto / bypass | RAP2: its band filter follows the frequency (70-83, 83-109, 109-169, 169-300 MHz; outside that it is bypassed), or straight through. Reuter's own program uses an ADC clock of 120 MHz up to 108 MHz, 200 MHz up to 169 MHz and 160 MHz above; the driver leaves the clock as you set it. Not tried with a real RAP2 yet |
| `rla4_dir1` | CH1 RLA4 direction | 0 - 180 (degrees) | Direction of an RLA4 on channel 1's input, in 15 degree steps in the program menus (any value works in a device string). Reaches the antenna after about 0.1 s |
| `gain1` | CH1 ATT | -28 - 7 (dB) | ATT of channel 1 |
| `input2` | CH2 input | ch1 / hf2 | Channel 2 on channel 1's signal (default) or on HF2 |
| `dsp_mode` | CH2 ADC combining | parallel / serial_lower / serial_upper / diversity / separate / dual | Par, SerL, SerU, Div of the RSR200 panel; separate = channel 2 alone; dual = [two receivers](#two-receivers) |
| `div_magnitude` | CH2 diversity magnitude | 0.000 - 8.000 | Diversity: channel 2 is multiplied by this before it is added (1.000 = unchanged) |
| `div_phase` | CH2 diversity phase | -180.00 - 180.00 (degrees) | Diversity: phase of channel 2 |
| `ant2` | CH2 antenna | off / 12v / rla4 | Control unit 2, always on HF2 |
| `rla4_dir2` | CH2 RLA4 direction | 0 - 180 (degrees) | As `rla4_dir1`, for HF2 |
| `gain2` | CH2 ATT | -28 - 7 (dB) | ATT of channel 2. While channel 2 is on channel 1's signal in Par/SerL/SerU, it follows `gain1` |
| `adc_clock` | ADC clock | 70.0 - 200.0 (MHz) | Default 125.0. It decides the Nyquist zones (see the RSR200 manual, 5.1) |
| `auto_clock` | Exact sample rates | true / false | Change the ADC clock to hit the sample rate exactly (default false) |
| `auto_input` | Input by frequency | true / false | VHF from 66 MHz, below it HF1 (or HF2, see `auto_hf`). On by default unless `antenna` or `input1` is given. Picking an input by hand (`antenna`, `input1`) turns it off; antenna `Auto` turns it on. Leaves Diversity and two channels alone |
| `auto_hf` | HF input for Auto | hf1 / hf2 | The input `auto_input` takes below 66 MHz. Follows the HF input picked last by hand |
| `bits` | Sample width | auto / 16 / 24 | Sample width on USB |
| `auto_att` | Auto attenuator threshold | 0 - 5 | 0 = off, 1..5 = -6 .. -30 dB threshold. When on, all data is 12 dB lower |
| `auto_att_hold` | Auto attenuator hold time | µs | Default 100000; at most 2^24 ADC clocks (about 134000 µs at 125 MHz) |
| `gps_control` | GPS clock control | true / false | GPS correction of the ADC clock (default on) |
| `iq_swap` | Swap I and Q | true / false | Mirror the spectrum, only if signals appear on the wrong side |

Still accepted in device strings, but not listed: `antenna_power=true` (= `ant1=12v`,
or `ant2=12v` while receiving HF2 alone) and `div_input2` (= `input2`).

Programs that show no driver settings (FoxSDR) can take all of these from a
[settings file](#settings-file).

The SoapySDR "antenna" (HF1, VHF, HF2) is a shortcut: HF1 and VHF set `input1`
and leave CH2 alone mode; HF2 sets `input2=hf2` and `dsp_mode=separate`.

## Device arguments

Device arguments, for a device string such as `driver=rsr200,adc_clock=120`:

| Key | |
|---|---|
| `serial` | FT601 serial number, if more than one FT60x device is attached |
| `usb_index` | open the n-th FT60x device instead |
| `ftdi_dll` | file name or full path of the FTDI DLL, e.g. `C:\RSR200\FTD3XXWU.dll` |
| `antenna` | `HF1`, `VHF` or `HF2` |
| `gain` | ATT in dB, -28 .. 7 |
| any setting above | e.g. `ant1=12v`, `vhf_preamp=true`, `adc_clock=120`; applied when the device opens |

Example for an active antenna on HF1 that needs +12 V:
`driver=rsr200,input1=hf1,ant1=12v`

Example with an RLA4 on HF1 turned to 90 degrees:
`driver=rsr200,antenna=HF1,ant1=rla4,rla4_dir1=90`

Example for diversity with an RLA4 on HF1 and a +12 V antenna on HF2:
`driver=rsr200,input1=hf1,ant1=rla4,input2=hf2,ant2=12v,dsp_mode=diversity,div_phase=180`

## Two receivers

With `dsp_mode=dual` each ADC is a receiver of its own: channel 1 on HF1 or
VHF, channel 2 on HF2 (or on channel 1's input with `input2=ch1`), each with
its own ATT, antenna supply, RLA4 direction and frequency. The program gets two
streams:

* **SDRangel** (and other programs that open two SoapySDR channels): a stream
  with channels 0 and 1 switches to two receivers by itself, and channel 1
  takes HF2. Each channel has its own frequency and `ATT`.
* **rsr200_server**: the second port (main port + 1, so 1235) serves channel 2
  to a second rtl_tcp program; connecting to it switches from Parallel to two
  receivers, and back when it leaves. Each port runs at its own sample rate
  and digital gain. In Diversity or Serial port 2 gets a copy of channel 1
  (`port2_mode`, see [rtl_tcp-server.md](rtl_tcp-server.md)).
* OnAir and SDR++ take one stream; they keep using the other modes.

The RSR200 sends both channels at the same sample rate (SoapySDR programs get
that one rate; rsr200_server filters each port down to its own). In the control panel, the HF1+2 tab
shows **Two receivers** (only when the program can take the second stream) with
CH1 and CH2 side by side.

## LAN

The RSR200's LAN port (TCP 55557, one client at a time) works instead of USB:
add `lan=192.168.1.10` (the RSR200's address; `lan=on` means that default
address, `lan=<ip>:<port>` another port) to the device string or to the
program's section of the [settings file](#settings-file), or pick USB or LAN
in the control panel (Receiver > Settings > Connection): it switches while the
program runs and saves `lan` in that program's section for its next start. In
SDR++ choose **RSR200 over LAN** in the device list and enter the address. No
FTDI DLL is needed for LAN. The RSR200 takes its address by DHCP during about 5 s after power
on, else it keeps its stored one (default 192.168.1.10).

Gigabit Ethernet carries about 110 MB/s, so LAN reaches 15.6 MSps with 24-bit
samples or 31 MSps with 16 bit (`bits=auto` picks 16 bit from 15.6 MSps on);
faster rates need USB. Tested against a simulated RSR200 only so far; UDP
(port 55558) is not used.

## Antenna diversity

Set `input2=hf2` and `dsp_mode=diversity`. The RSR200 then adds channel 2
(HF2) to channel 1 (HF1 or VHF) in its own hardware and sends one stream. With
`input2=ch1` the same setting makes a variable notch filter (manual 6.4). To null an interfering signal (manual 5.4.2):

1. Bring the interferer to about the same level in both channels with `gain1`
   and `gain2` (to compare, switch between parallel and "CH2 alone").
2. In diversity mode, set `div_phase` near 180 and turn it until the
   interferer is weakest, then trim `div_magnitude` around 1.000. Alternate
   between the two in small steps.

The best phase can change after a restart of the RSR200 or a change of the ADC
clock (manual 6.4).

The [control panel](panel.md#diversity) does the same with a drag pad, a level
meter and **Find null**.

## Settings file

Some SoapySDR programs, FoxSDR among them, show only the antenna, gain, sample
rate and frequency, and none of the driver settings above. For them the driver
reads a plain text file each time the receiver opens:

* the file named by the device argument `config=C:\path\file.conf`
  (`config=none` turns the file off),
* else the file named by the environment variable `RSR200_CONFIG`. `build-all`
  and `tools\setup-settings.ps1 -Folder C:\radio\RSR200\config` set it to
  `<folder>\rsr200.conf`,
* else `%APPDATA%\SoapyRSR200\rsr200.conf` on Windows,
  `~/.config/SoapyRSR200/rsr200.conf` on Linux and
  `~/Library/Application Support/SoapyRSR200/rsr200.conf` on macOS.

`driver/rsr200.conf.example` is the file to start from: sections for FoxSDR and for
welle.io.

```ini
# RSR200 settings. Keys and values as in the settings table above.
ftdi_dll = C:\radio\RSR200\bin\FTD3XXWU.dll

[cascade]          # only in FoxSDR (cascade.exe)
ant1 = rla4
rla4_dir1 = 90
vhf_preamp = false

[welle-io]         # rsr200_server.exe section=welle-io (welle.io)
input1 = vhf

[rsr200_server]       # rsr200_server.exe without section= (other rtl_tcp programs)
input1 = hf1
```

Lines before the first `[section]` apply in every program. A `[section]` names a
program by its .exe name, with or without `.exe`, or is picked with the
argument `section=<name>` (in a device string, or on the `rsr200_server.exe` command
line) or the environment variable `RSR200_SECTION`. `[*]` starts lines for every program again. Arguments in the device string
or on the command line win over the file.

Put the settings into a program's section, for example `[cascade]` for FoxSDR. A program that shows the
settings itself (OnAir, SDRangel) does not know about values from the file, so its
menu would show something else than the receiver does. The program's own choices
of input (antenna), gain and sample rate still win over the file, because the
program sets them after the receiver has opened. To apply a changed file, close the
radio in the program and open it again. The driver logs which values it took
from the file (`RSR200: settings file ...`).

## Profiles

A profile is a named set of settings in the same file, in a section
`[profile NAME]`. A program's section picks the profile it loads at start with
`profile = NAME`:

```ini
[profile Evening DX]
ant1 = rla4
rla4_dir1 = 45
dsp_mode = diversity
input2 = hf2

[profile DAB]
input1 = vhf
vhf_preamp = true

[rsr200_server]
profile = Evening DX

[welle-io]
profile = DAB
```

Order, later wins: lines for every program, the profile, the program's own
section, the device string or command line. The control panel (and the
built-in page of the control port) lists, loads, saves, renames and deletes
profiles and picks the one loaded at start; it changes only that one section
or `profile =` line and keeps comments and everything else in the file.
Names: up to 40 characters, spaces allowed, not `# ; | [ ] =`.

**Band profiles.** A profile can have a frequency range, `band = 3.5-3.8` (MHz,
or `3500-3800 kHz`). While the panel is in control, tuning the program into
that range loads the profile by itself, once; it stays until you tune into
another profile's band (the narrowest band wins where bands overlap). In the
panel: Receiver → Profiles → **+ Band** under a profile. `band_auto = false` in a
program's section (the checkbox above the list) turns it off for that program.

```ini
[profile 80 m RLA4]
band = 3.5-3.8
ant1 = rla4
rla4_dir1 = 45
gain1 = -7
```
