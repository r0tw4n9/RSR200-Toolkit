# Where things come from

The protocol comes from Reuter's documents *Datenprotokolle RSR200* (issue 0.52) and the
RSR200 manual (V2.25). No Reuter code is included. A few values (RLA4 direction, RAP2
frequency) were read off what Reuter's ExtIO DLL V2.25 sends; see
[How it works](how-it-works.md#assumptions-to-check-on-the-real-receiver).

| Part | From | Author | Licence |
|---|---|---|---|
| A lost network connection does not end the program (`SocketCompat.hpp`), the layout check of FTDI's device list, the pretend FTDI library and its test (`mock_d3xx.cpp`, `test_d3xx.cpp`) | [matthart's fork](https://github.com/matthart/RSR200-Toolkit) of this project, commit f88fd50; changed and extended. The clearer messages about FTDI's library, the check of the length it reports and opening the panel with `open` on macOS are written after the fork's changes | matthart | GPL-3.0-or-later |
| [webview](https://github.com/webview/webview) 0.12.0, the window of RSR200 Control | fetched when building | Serge Zaitsev, Steffen André Langnes | MIT |
| [WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2), its declarations, on Windows | fetched when building | Microsoft | BSD-3-Clause |
| [SoapySDR](https://github.com/pothosware/SoapySDR) | the interface of the driver | Josh Blum and others | Boost Software License 1.0 |
| [SDR++](https://github.com/AlexandreRouma/SDRPlusPlus) | the interface of its module, fetched when building | Alexandre Rouma and others | GPL-3.0 |
| FTDI D3XX, the USB connection | loaded at run time, **not included**: FTDI does not allow passing it on | FTDI | FTDI's own licence |

The licence texts are in [THIRD-PARTY-LICENSES.txt](../THIRD-PARTY-LICENSES.txt).
