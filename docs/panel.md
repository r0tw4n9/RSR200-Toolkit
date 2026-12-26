# Control panel guide

A small window next to OnAir (or SDR++, SDRangel, FoxSDR, welle.io with `rsr200_server`)
for what the programs' settings lists make clumsy: antenna and supply, RLA4
direction, ATT, the five ways the two ADCs work together, and diversity mixing
with a live level meter and "Find null". A Receiver tab shows temperature,
GPS, clock, sample rate, packets and the program's log, has the other settings,
the profiles of `rsr200.conf` and diagnostics. Two layouts: a window (collapses
to one line) and a strip across the screen in three sizes.

![The control panel as a strip across the screen](images/panel-strip.png)

<p align="center"><img src="images/panel-receiver.png" width="300" alt="Receiver tab: temperature, GPS, clock, rates, packets and the program's log"></p>

## Start it

The driver, the SDR++ module and `rsr200_server` all serve it, the same page, from memory:

1. Start the stream in the program as usual. The driver opens its control port
   (127.0.0.1:55590) with the receiver.
2. Open the panel: the **RSR200 Control** app (desktop shortcut, see below), or
   `rsr200-control.cmd` / `panel/rsr200-control.sh` (Edge, Chrome or Chromium as a
   small app window), or http://127.0.0.1:55590/ in any browser.
3. In the program's RSR200 settings set **Control** to **External panel**.
   Until then the panel shows the values but its buttons are greyed out, and
   its banner says who is in control. `rsr200_server` has no controls of its own,
   so there the panel is always in control.



## The tabs

| Tab | What you do there |
|---|---|
| **VHF** | VHF input (66 to about 250 MHz): preamp, antenna supply, ATT. |
| **HF1** | HF1 input: antenna supply off / +12 V / RLA4, the RLA4 direction picker (15 degree steps), ATT. |
| **HF2** | The same for HF2, received on its own. |
| **HF1+2** | Both inputs together. Pick one of the ways the two ADCs work together: **Par** (parallel), **SerL**, **SerU** (serial, lower or upper half), **Div** (diversity) or **Sep** (HF2 alone); each button explains itself. With a program that takes two streams it also offers **Two receivers** with CH1 and CH2 side by side. |
| **Receiver** | Sub-tabs **Status** (temperature, GPS, ADC clock, sample rate, packets, the program's log), **Settings** (ADC clock, sample width, auto ATT and its hold time, I/Q swap, USB or LAN, warnings), **Profiles**, **Record** (only with `rsr200_server`) and **Diagnostics** (trends, overload and auto ATT counters, confirmed values). |

The head of the panel shows the input, frequency and who is in control. It
turns amber, then red, when the receiver gets warm (65 and 75 °C by default,
Receiver > Settings > Warnings) and warns on ADC overload and a missing GPS
correction.

## Diversity

In **HF1+2** choose **Div**. The RSR200 then adds HF2 to HF1 in its own
hardware.

1. Choose the goal: **Cancel interference** (null a noise source or an
   interfering station) or **Boost weak signal**.
2. Bring the signal to about the same level on both inputs with **HF1 ATT** and
   **HF2 ATT**.
3. Drag the knob on the pad: the angle is the phase of HF2, the distance from
   the centre its level against HF1. The level meter shows the result live.
   **−1 / −.1 / +.1 / +1** and **−0.5 / +0.5** make fine steps.
4. Or press **Find null** (or **Find peak**): the panel steps through the
   phase and level and stays at the best place. It needs a running stream,
   since the level comes from the samples.

**Reset** goes back to the middle. The best place can change after a restart
of the RSR200 or a change of the ADC clock. The same with plain settings is
described in [RSR200 settings](settings.md#antenna-diversity).

## Profiles

A profile is a named set of settings (antenna, direction, mode, ATT, ...) kept
in `rsr200.conf`. The profile bar at the bottom loads one with a click and
jumps to its tab; Receiver > Profiles saves, renames and deletes them and picks
the one each program loads at start. **+ Band** gives a profile a frequency
range: tuning the program into it loads the profile by itself. The file format
is in [RSR200 settings](settings.md#profiles).

## USB or LAN

Receiver > Settings > Connection switches between USB and LAN while the
program runs and saves the choice for that program's next start. See
[LAN](settings.md#lan).

**Search the network** finds RSR200s on the local network without typing an
address: it tries port 55557 on every address of each local IPv4 network (up
to a /22, about a thousand addresses) and 192.168.1.10, and asks each one that
answers for its version (nothing that would stop a stream). It takes a few
seconds. **Use** next to a result switches to it. An RSR200 that another
program is using does not answer, or shows as busy.

## Window, pin and layouts

The pin button keeps the panel on top of all other windows, and the window
grows and shrinks with its content (switching from Diversity to Serial low makes
it shorter). That works best in the panel app; in an Edge/Chrome app window too,
and Chrome or Edge 116+ can pin a browser tab's panel as a small window. Firefox
shows the panel but cannot pin it. The panel reconnects by itself when the
program restarts the stream, and the app waits for the receiver if it starts
first.

**Layout:** a window that collapses to one line or a
strip across the screen in three sizes (one line, compact, full).

**The panel app** (`rsr200_control.exe` on Windows) is a small window without
browser frame that shows the same page through the system's web view
(WebView2 on Windows 10/11, WebKitGTK on Linux). It remembers where its window
was. `rsr200_control <port>` connects to another port. On Wayland the
compositor decides whether a window may stay on top. To build it, see
[Build](build.md#control-panel-app).


**Update check:** once a day the panel asks GitHub whether there is a newer
release and shows a note with a link. It never downloads or installs anything;
Receiver > Settings > Warnings turns it off.

## Control port options

Device arguments or settings file keys: `control=external` (start with the
panel in control), `control_port=<port>` (default 55590, `off` = no control
port), `control_address=<address>` (default 127.0.0.1; `0.0.0.0` lets other
computers in, without a password), `panel_dir=<folder>` (serve the panel from
files instead, for trying changes). Only one program can hold the port: a
second receiver or program runs without it and says so in its log.

The panel's source is `panel/index.html` (one file, no external files); the
protocol, for scripts and other tools, is in [control-protocol.md](control-protocol.md).

Not done yet: control data for RFA2 and RAP1 (only off, +12 V, RLA4 and
RAP2 are offered) and firmware update. Use Reuter's own software for a firmware
update.
