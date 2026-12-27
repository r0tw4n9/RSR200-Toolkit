# RSR200 control port, protocol version 1

The control port lets external tools (the RSR200 control panel, a browser, a
script) read and change the receiver's settings while a program streams from
it. Two programs offer it, with the same protocol, so a tool works with both:

| Host | When | `host=` |
|---|---|---|
| `rsr200_server` (rtl_tcp server, Windows and Linux) | always on, unless `control_port=off` | `rsr200_server` |
| the SoapySDR driver inside OnAir, SDRangel, FoxSDR... | while the receiver is open, unless `control_port=off` | the program, e.g. `onair` |

Only one program can hold the RSR200 at a time, so both listen on the same
default address: **TCP 127.0.0.1:55590**. `control_port=<port>` and
`control_address=<address>` change it (`control_address=0.0.0.0` for other
computers in the network; there is no password, so only on a network you trust).

The code is `driver/src/ControlServer.hpp/.cpp`, without SoapySDR, for both hosts.

## Two ways in, one protocol

* **Raw TCP** (telnet, netcat, Python): text lines in UTF-8, ending in `\n`
  (`\r\n` is accepted). The server waits 0.3 s for the client to speak first;
  then it sends its greeting.
* **HTTP on the same port**, for browsers and WebView windows:
  * `GET /` serves the panel page: `index.html` and its files from the folder
    given by `panel_dir=<folder>`, or without it the panel built into the
    program (`panel/index.html`, embedded at build time).
  * `GET /ws` upgrades to a WebSocket (RFC 6455). Each text frame from the
    server holds one line, without `\n`. A frame from the client may hold one
    line or several separated by `\n`.
  * Only `Host:` names that cannot belong to another site are served:
    `localhost`, IPv4 or `[IPv6]` addresses (against DNS rebinding). A
    WebSocket with an `Origin:` header is accepted only from `http://` pages on
    such a host. Other requests get `403`.

## Lines from the server

```
RSR200 1 host=rsr200_server version=0.8.0     greeting, once, first line
state <key>=<value>                        a value; after the greeting all of them,
                                           later each change, to every client
ok                                         the last command worked
error <text>                               the last command failed, nothing more was done
log <text>                                 a line of the host's console log ("client
                                           127.0.0.1 connected", "frequency 220.000000 MHz")
pong                                       answer to ping
info <text>                                text for people (help)
```

After the greeting the server sends `state` for every key, without an `ok`,
then the last 200 `log` lines, so a panel can fill its activity list.
From then on it polls 4 times a second (and at once after a `set`) and sends
`state` for each key whose value changed, whoever changed it: a panel, the
host program (OnAir's own dialog, an rtl_tcp client's frequency), or the
receiver itself (sensors). An empty value (`state temperature=`) means "no
valid value right now".

## Commands from the client

| Command | Answer |
|---|---|
| `get` | `state` for every key, then `ok` |
| `get <key> [<key> ...]` | `state` for each, then `ok`; `error unknown key <key>` |
| `set <key>=<value> [<key>=<value> ...]` | `ok`, or `error <key>: <reason>`. Applied in order; stops at the first error. The new values come back as `state` lines to every client. |
| `ping` | `pong` |
| `help` | `info ...`, then `ok` |
| `quit` | closes the connection |

With several pairs, values contain no spaces. With one pair whose value has
spaces (`set profile=Evening DX`), the value is the rest of the line; a
`state` line's value is always the rest of the line. Unknown commands get `error unknown command ...`.

### Who is in control

`state control=external` means tools may `set`. `state control=host` means the
host program is in charge (the driver's "Control" setting is "This
program", key `control=host`; "External panel" is `control=external`): every `set`
is refused with `error control=host`, and a panel should grey out its controls
but keep showing the values. `control` itself is read-only for clients; only
the host program switches it. `rsr200_server` is always `external`: it has no
controls of its own.

## Keys

Writable (as in the driver's settings, see [settings.md](settings.md#settings)):

| Key | Values |
|---|---|
| `antenna` | `HF1`, `VHF` (channel 1), `HF2` (channel 2 alone) |
| `input1` | `hf1`, `vhf` |
| `input2` | `ch1` (channel 1's input), `hf2` |
| `dsp_mode` | `parallel`, `serial_lower`, `serial_upper`, `diversity`, `separate`, `dual` (two receivers: channel 1 and channel 2 each with its own input, ATT and frequency, two streams) |
| `div_magnitude` | 0 .. 8, weight of channel 2 in the diversity sum |
| `div_phase` | -180 .. 180 degrees, phase of channel 2 in the sum |
| `ant1`, `ant2` | `off`, `12v`, `rla4`, for `ant1` on VHF also `rap2` (antenna control of HF1/VHF, HF2) |
| `rap2_filter` | `auto`, `bypass` (RAP2: filter by frequency, or straight through) |
| `rla4_dir1`, `rla4_dir2` | 0 .. 180 degrees, RLA4 direction |
| `gain1`, `gain2` | -28 .. 7 dB, attenuator of each channel |
| `vhf_preamp` | `true`, `false` |
| `auto_att` | 0 .. 5, automatic attenuator threshold, 0 = off |
| `auto_att_hold` | µs the automatic attenuator stays on, default 100000. The receiver counts it in 24 bits of ADC clocks, so at most about 134000 µs at 125 MHz; reading it gives the value in use. |
| `adc_clock` | 70 .. 200 MHz in 0.1 MHz steps (moves the sample rate) |
| `auto_clock` | `true`: the ADC clock moves to reach the requested rate |
| `auto_input` | `true`: the input follows the frequency, VHF from 66 MHz, below it `auto_hf`. Writable. Setting `antenna` or `input1` turns it off (`rsr200_server` keeps its own key of the same name, see below) |
| `auto_hf` | `hf1` or `hf2`: the input `auto_input` takes below 66 MHz. Writable; follows the HF input picked last |
| `gps_control` | `true`: GPS disciplines the clock |
| `bits` | `auto`, `16`, `24` on USB |
| `iq_swap` | `true`, `false` |
| `lan` | `off` (USB) or the RSR200's address, `<ip>[:port]`: moves the running receiver to that link and saves `lan` in the program's section of rsr200.conf. Takes a few seconds; on failure the receiver stays where it was and the error says so |
| `lan_search` | write-only: `1` searches the local networks for RSR200s (each IPv4 network up to a /22, plus 192.168.1.10; only the version request is sent, nothing that stops a stream). Takes a few seconds; the result comes as `lan_found` |
| `lan_found` | read-only: the last search's result, `<address> <serial> <firmware> free` or `<address> 0 - busy` entries separated by `\|`, `none` when nothing answered, empty before the first search. `lan_searching` is `true` while it runs |
| `packets_reset` | any value: sets `packets`, `packets_lost`, `packets_dropped` back to 0 (write-only) |

Read-only:

| Key | Meaning |
|---|---|
| `control` | `external` or `host`, see above |
| `serial`, `firmware` | e.g. `0025`, `2.25` |
| `driver_version` | version of this code, e.g. `0.8.0` |
| `link` | `usb` or `lan` |
| `address` | the RSR200's IP address with `link=lan`, else empty |
| `frequency` | Hz, as the host program set it |
| `frequency2` | Hz of channel 2 with `dsp_mode=dual` (else the same as `frequency`) |
| `dual_streams` | `true` when the host can deliver two streams (SoapySDR channels 0 and 1, or `rsr200_server`'s second port): the panel offers Two receivers only then |
| `sample_rate`, `rate_actual` | Hz the RSR200 delivers (the same value) |
| `decimation` | ADC clock / sample rate, e.g. `64` |
| `channels` | channels on USB, `1` or `2` |
| `att` | dB, attenuator of the delivered channel |
| `packets`, `packets_lost`, `packets_dropped` | USB packets received, lost on the way (counter gaps), dropped because the program read too slowly |
| `level2` | as `level`, for channel 2 with `dsp_mode=dual` |
| `level` | power of the delivered I/Q in dBFS (0 = full scale), averaged over about 64k samples; empty while nothing streams. For a noise bar and a "find the null" sweep of `div_phase`/`div_magnitude`. |
| `temperature` | °C |
| `gps_correction` | Hz. GPS control on: the correction the RSR200 applies (0.5 Hz steps). Off: how far the clock is off (0.1 Hz steps). Empty without GPS and while settling |
| `gps_locked` | `true` while the GPS gives a valid value |
| `gps_state` | `no_fix`, `settling` (a new measurement after a clock or `gps_control` change: 3 s on, 12 s off), `regulating` or `measuring` |
| `gps_ppb` | `gps_correction` relative to the ADC clock. Regulating: how far the oscillator would be off without GPS |
| `gps_error_ppb` | how far the ADC clock, and so every frequency, is off now: `0.00` while regulating, the measured error with GPS control off. At f MHz a signal is off by ppb × f / 1000 Hz |
| `gps_resolution_ppb` | one step of the measurement: 0.5 Hz (regulating) or 0.1 Hz (measuring) relative to the ADC clock, e.g. `4.00` / `0.80` at 125 MHz |
| `gps_wander_ppb`, `gps_wander_minutes` | peak-to-peak spread of the GPS value over the last 10 minutes (one sample a second), and the minutes it covers; empty for the first minute |
| `overload`, `overload1`, `overload2` | `true` while an ADC overloads |
| `overload_hf1`, `overload_hf2`, `overload_vhf` | e.g. `123 14`: USB packets with an overload of this input since the start, short ones included, and the dBm at the socket the last one took at least (± 3 dB, from the attenuator set then) |
| `auto_att_active` | `true` while the automatic attenuator is active |

Host-specific keys, `rsr200_server`:

| Key | Meaning |
|---|---|
| `auto_input` | `true`: HF1 below 66 MHz, VHF above, by the client's frequency. Writable; setting `antenna`, `input1`, `input2` or `dsp_mode` sets it to `false`, so the frequency no longer moves the input away from what the panel chose. |
| `digital_gain`, `digital_gain2` | `auto` or dB of the 8-bit output's digital gain of port 1 / port 2. Writable. |
| `digital_gain_db`, `digital_gain_db2` | the digital gain in use, dB |
| `client` | address of the connected rtl_tcp client, empty without one |
| `clients` | number of rtl_tcp clients, `0` or `1` |
| `listen` | address:port of the rtl_tcp server, e.g. `127.0.0.1:1234` |
| `rate_requested` | Hz the rtl_tcp client asked for, empty without a client |
| `resampling` | `true` when `rsr200_server` resamples to `rate_requested` |
| `client_gain` | dB of tuner gain the client set, empty without one |
| `listen2` | address:port of the second rtl_tcp port (channel 2 of two receivers), empty when off |
| `client2`, `rate_requested2`, `resampling2`, `client_gain2` | as `client`, `rate_requested`, `resampling` and `client_gain`, for the second port |
| `rate`, `rate2` | Hz each port delivers to its client (what it asked for), empty without a client. The RSR200 runs at the higher of the two (`rate_actual`); the other port is filtered down to its own rate. |
| `lagging`, `lagging2` | `true` while that port's client takes the samples too slowly and some are dropped |
| `port2_mode` | what the second port does. Writable. `auto` (default): with Parallel a client there switches to `dsp_mode=dual` and back when it leaves; in Diversity, Serial or Separate the mode stays and port 2 gets a copy of channel 1. `channel2`: always switch to two receivers. `copy`: always a copy of channel 1 (own rate and digital gain, its tuning is ignored). `off`: no client (one connected is dropped). |
| `port2_state` | what port 2 delivers now: `channel2`, `copy` or `off` (without a client: what it would deliver) |
| `record` | `true` while an IQ recording runs. Writable: `true` starts, `false` stops |
| `record_channels` | `1`, `2` or `both`. Writable. `2` and `both` record channel 2 with `dsp_mode=dual` |
| `record_dir` | folder for the WAV files. Writable while no recording runs |
| `record_start` | local start time of a scheduled recording, `YYYY-MM-DD HH:MM` (`HH:MM` is accepted when writing: the next such time); empty = none. Writable |
| `record_minutes` | length in minutes, `0` = until stopped. Writable; also ends a recording started by hand |
| `record_file` | the file(s) being written, `|` between channel 1 and channel 2 |
| `record_seconds`, `record_bytes` | length and size of the running recording |
| `record_error` | why the last recording stopped (disk full, folder not writable), else empty |

### Profiles

Named sets of settings in the settings file `rsr200.conf`, in sections
`[profile NAME]`. A program's section picks the one loaded at start with
`profile = NAME`. See [settings.md](settings.md#settings-file). Hosts without a settings file
(`config=none`) have none of these keys.

| Key | |
|---|---|
| `profiles` | read-only: all names, separated by `\|`, in file order |
| `profile` | the active profile, empty if none. **Write** a name to load it: its values are set one by one, `antenna` first; `error` names the first key that was refused, the others are still set. |
| `profile_dirty` | read-only: `true` once a setting differs from the active profile |
| `profile_bands` | `NAME=RANGE\|...` of the profiles that have a band (`band = 3.5-3.8`, MHz). Read-only. |
| `profile_band` | **Write** `NAME\|3.5-3.8` to give a profile a band, `NAME\|` to take it away. |
| `band_auto` | `true`: while `control=external`, tuning into a profile's band loads that profile once (the narrowest band wins). **Write** `false` to turn it off for this program (written as `band_auto = false` into its section). |
| `band_profile` | the band profile loaded by the frequency, empty outside every band. Read-only. |
| `profile_startup` | the profile this program loads at start. **Write** a name to change it (written as `profile = NAME` into the program's section), or nothing (`set profile_startup=`) for none. |
| `profile_save` | write-only: saves the current settings under this name (new, or replaces it) and makes it active |
| `profile_rename` | write-only: `old\|new` |
| `profile_delete` | write-only: deletes it, and `profile =` lines that pick it |

Names: up to 40 characters, spaces allowed (`set profile=Evening DX`), not
`# ; | [ ] =`. Case is ignored when looking a name up. A profile saves the
host's profile keys: for the receiver `input1`, `input2`, `dsp_mode`,
`div_magnitude`, `div_phase`, `ant1`, `ant2`, `rla4_dir1`, `rla4_dir2`, `rap2_filter`,
`gain1`, `gain2`, `vhf_preamp`, `auto_att_hold`, `auto_att`, `gps_control`,
`iq_swap` (not the ADC clock or sample width, which follow the program's sample
rate); `rsr200_server` adds `auto_input`, `digital_gain` and `digital_gain2`. Saving rewrites
only that profile's section; comments and the rest of the file stay.

A tool should ignore keys it does not know: later versions add keys, and the
greeting's number goes up only for changes that break existing tools.

## Example

```
$ ncat 127.0.0.1 55590
RSR200 1 host=rsr200_server version=0.8.0
state address=
state ant1=off
state antenna=VHF
...
set antenna=HF1 ant1=rla4 rla4_dir1=45
ok
state ant1=rla4
state antenna=HF1
state auto_input=false
state input1=hf1
state rla4_dir1=45.0
set control=host
error control: read-only, set it in the program
```
