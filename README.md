# RSR200-Toolkit: the Reuter RSR200 in OnAir, SDRangel, FoxSDR, SDR++ and welle.io

<p align="center">
<a href="https://github.com/r0tw4n9/RSR200-Toolkit/releases/latest"><img src="https://img.shields.io/github/v/release/r0tw4n9/RSR200-Toolkit?label=download" alt="Newest version"></a>
<a href="https://github.com/r0tw4n9/RSR200-Toolkit/releases"><img src="https://img.shields.io/github/downloads/r0tw4n9/RSR200-Toolkit/total" alt="Number of downloads"></a>
<a href="https://github.com/r0tw4n9/RSR200-Toolkit/actions/workflows/build.yml"><img src="https://github.com/r0tw4n9/RSR200-Toolkit/actions/workflows/build.yml/badge.svg?branch=main" alt="Automatic build"></a>
<img src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-lightgrey" alt="Platforms: Windows, Linux">
<a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-orange" alt="License: GPL-3.0-or-later"></a>
</p>

Drivers for the Reuter RSR200(B) direct-sampling receiver, over **USB** or **LAN**, without
Reuter's ExtIO DLL:

* a [SoapySDR](https://github.com/pothosware/SoapySDR) driver for [OnAir](https://on-air.dev),
  SDRangel and [FoxSDR](https://github.com/wonderingStars/foxsdr),
* a native module for [SDR++](https://www.sdrpp.org),
* `rsr200_server`, an [rtl_tcp server](docs/rtl_tcp-server.md) for programs such as
  [welle.io](https://www.welle.io),
* **RSR200 Control**, a [control panel](docs/panel.md) that sets antenna, RLA4 direction, ATT and
  diversity while a program streams.

<p align="center"><img src="docs/images/panel-hf1-rla4.png" width="300" alt="RSR200 control panel: HF1 with RLA4 direction picker"> <img src="docs/images/panel-diversity.png" width="300" alt="RSR200 control panel: diversity mixing with drag pad and level meter"></p>

> **AI notice.** This software was created with the help of AI: the code, the
> build scripts and this documentation were written largely by
> [Claude](https://claude.ai) (Anthropic's AI model), working with the maintainer.
> The maintainer directed the work, reviewed it and tested it on a real RSR200.
> AI-written code can contain mistakes that tests and a partial hardware test did
> not catch, so check that it behaves as you expect with your receiver and
> antennas. Like all of this project, it comes without any warranty (see the
> [License](#license)).

**Version 1.3.0**, see the [changelog](CHANGELOG.md).

## Start here

| | |
|---|---|
| [Install in your program](docs/install.md) | download, where each file goes, updating from an earlier version |
| [Control panel guide](docs/panel.md) | antenna, diversity, profiles, USB or LAN |
| [RSR200 settings](docs/settings.md) | every setting, the settings file, diversity, two receivers, LAN |
| [rtl_tcp server](docs/rtl_tcp-server.md) | welle.io and other rtl_tcp programs, IQ recording |
| [Control port protocol](docs/control-protocol.md) | for scripts and other tools |
| [Build](docs/build.md) | Windows and Linux |
| [How it works](docs/how-it-works.md) | the protocol, and what is assumed until somebody has checked it |

You also need FTDI's 64-bit `FTD3XXWU.dll`, which FTDI does not allow passing on:
[where to get it](docs/install.md#1-what-you-need-first).

## Tested with

Written from Reuter's protocol description *Datenprotokolle RSR200*, issue 0.52, for
**firmware 2.25**. The automatic tests run against a simulated RSR200. With a real RSR200 and an
RLA4 loop antenna on Windows, versions 1.0 and 1.1 were tried in OnAir-SDR 5.2, SDRangel 8.3.0,
SDR++ 1.3.2, FoxSDR 0.99.120 and welle.io 2.7. What of the newer parts has not been tried with a
real receiver is said in the [changelog](CHANGELOG.md). Please open an issue if something does
not work with your receiver.

## This repository

The drivers are developed together with other radio programs of the same author; what is here is
written from that source for each release. Issues are welcome here. A pull request is welcome too,
but it is taken over by hand and comes back with the next release instead of being merged.

## License

[GPL-3.0-or-later](LICENSE). Code and data by others: [Where things come from](docs/origins.md).
Not connected with Reuter Elektronik; RSR200, RLA4 and RAP2 are its products.
