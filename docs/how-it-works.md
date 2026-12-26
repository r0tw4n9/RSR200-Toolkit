# How it works

The RSR200 streams 4096-byte USB packets from power-on (endpoint 0x82): a
packet counter, 4080 bytes of IQ, then temperature, GPS correction, overload
flags and one embedded reply. Commands are short binary packets written to
endpoint 0x02, each with a 32-bit number, and the RSR200 answers inside the
stream. The module keeps the read queue full in a thread, matches each command
to its reply ("ping-pong", protocol 4.1), and never sends *Stream Stop* on USB,
because that would close the RSR200's transmit endpoint.

Files:

* `driver/src/RSR200Protocol.hpp`: packet layout, commands, replies, sample layouts
* `driver/src/Receiver.cpp`: the receiver control and IQ buffering, shared by SoapySDR and SDR++
* `driver/src/UsbTransport.cpp`: FTDI D3XX, loaded at run time (`src/FTD3XXLoader.*`)
* `driver/src/LanTransport.cpp`: the LAN port (TCP), its blocks handed on as USB-shaped packets
* `driver/src/Rsr200Device.cpp`: the SoapySDR device (a thin layer over `Receiver`)
* `plugins/sdrpp/rsr200_source/`: the SDR++ source module, `plugins/sdrpp/build-sdrpp-module.ps1` builds it
* `driver/src/Registration.cpp`: device search and registration as `rsr200`
* `driver/tests/test_rsr200.cpp`: tests against a simulated RSR200
* `driver/src/ControlServer.cpp`: the control port (see [control-protocol.md](control-protocol.md))
* `driver/src/ConfigFile.cpp`: the [settings file](settings.md#settings-file) and profiles
* `panel/index.html`: the [control panel](panel.md)
* `apps/rsr200_server/`, `apps/rsr200_control/`: the two programs

## Assumptions to check on the real receiver

* The tuning frequency is sent as the RF frequency, also above half the ADC
  clock. The protocol says the generator wraps such values itself.
* HF2 is read in "Separate" mode as the second of two channels, which halves the
  highest usable rate on HF2.
* Every FT60x device whose name does not contain "Lime" is offered as an RSR200.
* The RLA4 direction is sent as the DIR slider position (0..232) in variable 3
  (HF1/VHF) or 4 (HF2), with switch bits "power on" and "control". The
  protocol manual leaves this format to the antenna's own manual; it is taken
  from Reuter's ExtIO DLL V2.25.
* The RAP2 preselector gets the frequency in variable 6, in steps of 100 kHz
  (100 MHz = 1000), and 30010 for bypass, with the same switch bits. These
  values also come from watching what ExtIO V2.25 sends; only the values were
  taken, no code. Not tried with a real RAP2 yet.
* Diversity magnitude and phase use channel 9 of the 0xB0 command as described
  in the protocol manual (1/8192 per step, phase 0x8000 = -180 degrees).
