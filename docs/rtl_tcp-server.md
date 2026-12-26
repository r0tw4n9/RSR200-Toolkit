# rtl_tcp server (for e.g. welle.io)

[welle.io](https://www.welle.io) (a DAB/DAB+ receiver) has no SoapySDR in its
Windows build; it takes RTL-SDR, Airspy and **rtl_tcp**. `rsr200_server.exe` serves
the RSR200 as an rtl_tcp server, so welle.io (or any other rtl_tcp client) can use it
as it is.


## What the server does

**Range:** DAB Band III is 174 - 240 MHz, within the RSR200's range of about
250 MHz on the VHF input. With the ADC clock of 131.1 MHz for 2.048 MSps, these
frequencies lie in the 3rd and 4th Nyquist zone; the driver handles that.

**The RSR200's own parameters: through the control port.** The rtl_tcp
protocol only knows frequency, sample rate and the gain of an RTL-SDR dongle, so
the rtl_tcp program itself cannot set the antenna, antenna power, RLA4
direction, VHF preamp, ADC combining or diversity (its gain is only mapped onto
the ATT roughly, see below). `rsr200_server` is therefore a **hub**: it holds the
USB connection, serves the I/Q stream to the rtl_tcp program, and opens a
**control port** next to it (127.0.0.1:55590) where any number of control tools
connect at the same time and change these settings while the stream runs:

* the RSR200 control panel, or any browser: open <http://127.0.0.1:55590/>
  (without the panel installed, a small built-in page with antenna, RLA4
  direction and diversity controls);
* scripts, over a plain TCP text protocol (`ncat 127.0.0.1 55590`, then
  `set antenna=HF2`).

The protocol is in [control-protocol.md](control-protocol.md); the
driver's control port inside OnAir speaks the same one. The start values still
come from the [settings file](settings.md#settings-file) (a section per program) and the
command line.

What it does:

* It listens on 127.0.0.1:1234 (`-a 0.0.0.0` for other computers, `-p` for
  another port) and announces itself as an R820T dongle with 29 gains.
* The client's gain 0 - 49.6 dB sets the ATT, -28 .. +7 dB. On top of that,
  a slow digital gain keeps the 8-bit stream at a good level
  (`digital_gain=<dB>` fixes it instead).
* Frequencies from 66 MHz use the VHF input, lower ones HF1 (`input1=...` on the
  command line fixes the input). The bias tee command switches +12 V on the input
  in use.
* The ADC clock can only be set in 0.1 MHz steps, so 2.048 MSps comes out as
  2.04844 MSps (131.1 MHz / 64). `rsr200_server` resamples to the exact rate the
  client asks for.
* Further settings as `key=value` on the command line (as in the device string,
  e.g. `vhf_preamp=true`, `ftdi_dll=C:\RSR200\FTD3XXWU.dll`), or in the
  [settings file](settings.md#settings-file). Without `input1` the input follows the
  frequency (HF1 below 66 MHz, else VHF), until a control tool picks an input
  or diversity (`auto_input=true` on the control port switches it back on).
* `port2=<port>`: the second port for channel 2 of [two receivers](settings.md#two-receivers)
  (default: main port + 1, `off` = none). A client there switches the RSR200
  from Parallel to `dsp_mode=dual`, and back when it leaves; the main port
  then carries channel 1. Each port gets the sample rate its program asks
  for: the RSR200 runs at the higher one and the other port is low-pass
  filtered down to its rate, so nothing from outside its band folds in.
  Each port has its own digital gain (`digital_gain2=<dB>` for port 2).
  If channel 2 tunes above 66 MHz (where HF2 ends) and channel 1 is on VHF,
  channel 2 moves to channel 1's input, and back to HF2 below 66 MHz.
  `port2_mode=auto|channel2|copy|off`: with `auto` (the default) a mode chosen
  in the panel (Diversity, Serial, Separate) stays, and port 2 gets a copy of
  channel 1 at its own rate; `channel2` always switches to two receivers,
  `copy` always serves a copy, `off` closes port 2 to clients. Port 2 on
  another computer: start with `-a 0.0.0.0` and connect to `<this PC>:1235`.
* **IQ recording** of what the RSR200 delivers (before resampling and the 8-bit
  conversion) as 16-bit stereo WAV at the receiver's rate, named like HDSDR's
  files (`RSR200_20261218_064500Z_7074kHz_RF.wav`, channel 2
  `RSR200-CH2_...`), so HDSDR, SDR# and others read the frequency. Start and
  stop it in the panel (Receiver > Record) or schedule it: `record_start=HH:MM`
  or `YYYY-MM-DD HH:MM` (local time) and `record_minutes=<n>`. Files go to
  `record_dir` (default `C:\radio\RSR200\recordings`, next to `config`); a
  new file starts at 2 GiB and when the frequency or rate changes. With
  nothing connected, a scheduled recording starts the receiver itself.
  `record_channels=1|2|both`.
* Control port: `control_port=<port>` (default 55590, `off` = none),
  `control_address=<address>` (default 127.0.0.1; `0.0.0.0` lets other
  computers in, without a password), `panel_dir=<folder>` with the panel's web
  files.

## One section per rtl_tcp program

`rsr200_server.exe` reads the section named by `section=<name>`, or `[rsr200_server]`
without it. So every rtl_tcp program can have settings of its own, for example
welle.io always on VHF and a shortwave program on HF1 with the RLA4:

```ini
[welle-io]
input1 = vhf
vhf_preamp = true

[shortwave]
input1 = hf1
ant1 = rla4
rla4_dir1 = 90
```

```bat
rsr200_server.exe section=welle-io
rsr200_server.exe section=shortwave -p 1235
```

Only one program can use the RSR200 at a time, so run one server at a time. A
different port per section (`-p`) just makes it easy to see in each program which
one it is meant for. `start-welle-io.cmd` starts the server with
`section=welle-io`, and `build-all` puts a `[welle-io]` section with
`input1 = vhf` into `rsr200.conf`. A file from an earlier version that had these
lines under `[rsr200_server]` is changed to `[welle-io]`.

## Use

1. Close the other programs that use the RSR200.
2. Run `start-welle-io.cmd` (or start `rsr200_server.exe` yourself).
3. In welle.io, once: **Settings > Hardware**, choose **rtl_tcp**, address
   `127.0.0.1`, port `1234`. Then scan or pick a channel.
4. For antenna, direction or diversity: open <http://127.0.0.1:55590/> or the
   control panel.

The server window logs the frequency, gain and sample rate the client sets, and
every change made through the control port.

To build it yourself (Windows or Linux), see [Build](build.md#rtl_tcp-server).
