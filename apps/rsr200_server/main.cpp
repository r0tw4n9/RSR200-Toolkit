// rsr200_server: serves the RSR200 as an rtl_tcp server, so that programs with an
// rtl_tcp input (welle.io, and many others) can use it without a driver of their own.
//
// rtl_tcp protocol: on connect the server sends 12 bytes, "RTL0", the tuner
// type and the number of tuner gains (both 32 bit big-endian). Then it streams
// interleaved unsigned 8-bit I/Q (128 = zero). The client sends 5-byte commands:
// one command byte and a 32-bit big-endian parameter.
//
// Usage: rsr200_server [-a address] [-p port] [key=value ...]
//   key=value: the same device arguments and settings as the SoapySDR driver
//   (docs/settings.md), e.g. ant1=rla4 vhf_preamp=true ftdi_dll=C:\RSR200\FTD3XXWU.dll.
//   The settings file rsr200.conf is read too: the section [rsr200_server], or
//   [name] with section=name (one per client program).
//
// Hub: next to the rtl_tcp client, any number of control tools (the RSR200
// control panel, a browser, scripts) connect to the control port, 55590 by
// default, and switch antenna, direction or diversity while the stream runs.
// Protocol: docs/control-protocol.md. Windows and Linux.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ConfigFile.hpp"
#include "ControlServer.hpp"
#include "Receiver.hpp"
#include "Recorder.hpp"
#include "Transport.hpp"
#include "Version.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <tlhelp32.h> // after winsock2.h, which brings windows.h
typedef SOCKET socket_t;
#define CLOSESOCK closesocket
static const socket_t BAD_SOCKET = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int socket_t;
#define CLOSESOCK close
static const socket_t BAD_SOCKET = -1;
#endif

using namespace rsr200;

namespace {

std::mutex gLogMutex;
std::atomic<rsr200::ControlServer *> gControl{nullptr}; // gets every log line too
std::atomic<bool> gStop{false}, gStreaming{false};      // the program is asked to end; the stream thread runs

void logLine(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    {
        std::lock_guard<std::mutex> lock(gLogMutex);
        std::fprintf(stderr, "%s\n", buf);
        std::fflush(stderr);
    }
    if (rsr200::ControlServer *c = gControl.load()) c->log(buf);
}

void receiverLog(LogLevel level, const std::string &msg)
{
    if (level == LOG_DEBUG) return;
    logLine("%s%s", level == LOG_ERROR ? "ERROR: " : level == LOG_WARNING ? "WARNING: " : "", msg.c_str());
}

// What welle.io and other clients expect from an R820T dongle: 29 gains, 0 .. 49.6 dB.
constexpr uint32_t TUNER_R820T = 5;
constexpr uint32_t R820T_GAIN_COUNT = 29;
const double R820T_GAINS[R820T_GAIN_COUNT] = {0.0,  0.9,  1.4,  2.7,  3.7,  7.7,  8.7,  12.5, 14.4, 15.7,
                                              16.6, 19.7, 20.7, 22.9, 25.4, 28.0, 29.7, 32.8, 33.8, 36.4,
                                              37.2, 38.6, 40.2, 42.1, 43.4, 43.9, 44.5, 48.0, 49.6};

// Above this the VHF input is used, below it HF1 (unless input1 is given).
constexpr double VHF_FROM_HZ = 66e6;

struct Options {
    std::string address = "127.0.0.1";
    int port = 1234;
    Args args;
};

void usage()
{
    std::fprintf(stderr,
                 "rsr200_server %s: the Reuter RSR200 as an rtl_tcp server\n"
                 "Usage: rsr200_server [-a address] [-p port] [key=value ...]\n"
                 "  -a  address to listen on (default 127.0.0.1; 0.0.0.0 = all)\n"
                 "  -p  port (default 1234)\n"
                 "  key=value: device arguments and settings as in docs/settings.md,\n"
                 "  e.g. ant1=rla4 vhf_preamp=true ftdi_dll=C:\\RSR200\\FTD3XXWU.dll\n"
                 "  digital_gain=<dB>, digital_gain2=<dB> fix the digital gain of port 1 / 2\n"
                 "  (default: automatic).\n"
                 "  control_port=<port> for the control panel (default 55590, off = none),\n"
                 "  control_address=<address> (default 127.0.0.1), panel_dir=<folder> with\n"
                 "  the panel's web files (default: the built-in page).\n"
                 "  section=<name> reads [name] of rsr200.conf (default [rsr200_server]),\n"
                 "  so each rtl_tcp program can have its own settings.\n"
                 "  config=<file> names the settings file (default: RSR200_CONFIG).\n"
                 "  lan=<ip>[:port] uses the RSR200's LAN port instead of USB (lan=on:\n"
                 "  192.168.1.10:55557).\n"
                 "  port2=<port>: second rtl_tcp port, channel 2 of two receivers\n"
                 "  (default: port + 1, off = none). port2_mode=auto|channel2|copy|off: auto\n"
                 "  switches Parallel to two receivers while port 2 is used and back after;\n"
                 "  in Diversity or Serial port 2 gets a copy of channel 1 (default auto).\n"
                 "  Each port gets the rate its program asks for; the RSR200 runs at the higher.\n"
                 "  stdin=stop: end when the standard input closes (for programs that start this one).\n"
                 "  record_dir=<folder>, record_channels=1|2|both, record_start=[YYYY-MM-DD ]HH:MM\n"
                 "  (local time), record_minutes=<n>: IQ recording as WAV (16 bit).\n",
                 RSR200_VERSION);
}

bool parseOptions(int argc, char **argv, Options &o)
{
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if ((a == "-a" || a == "-p") && i + 1 < argc) {
            std::string v = argv[++i];
            if (a == "-a") o.address = v;
            else o.port = std::atoi(v.c_str());
        } else if (a == "-h" || a == "--help" || a == "/?") {
            return false;
        } else if (a.find('=') != std::string::npos) {
            size_t eq = a.find('=');
            o.args[a.substr(0, eq)] = a.substr(eq + 1);
        } else {
            std::fprintf(stderr, "Unknown argument: %s\n", a.c_str());
            return false;
        }
    }
    return o.port > 0 && o.port < 65536;
}

std::string argOf(const Args &args, const char *key)
{
    auto it = args.find(key);
    return it == args.end() ? std::string() : it->second;
}

bool sendAll(socket_t s, const uint8_t *p, size_t n)
{
    while (n > 0) {
        int sent = ::send(s, reinterpret_cast<const char *>(p), int(std::min<size_t>(n, 1 << 20)), 0);
        if (sent <= 0) return false;
        p += sent;
        n -= size_t(sent);
    }
    return true;
}

bool recvAll(socket_t s, uint8_t *p, size_t n)
{
    while (n > 0) {
        int got = ::recv(s, reinterpret_cast<char *>(p), int(n), 0);
        if (got <= 0) return false;
        p += got;
        n -= size_t(got);
    }
    return true;
}

uint32_t be32(const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

void putBe32(uint8_t *p, uint32_t v)
{
    p[0] = uint8_t(v >> 24);
    p[1] = uint8_t(v >> 16);
    p[2] = uint8_t(v >> 8);
    p[3] = uint8_t(v);
}

} // namespace

// Changes the sample rate. Two cases:
// - Small factors (the ADC clock can be set in 0.1 MHz steps only, so 2.048 MSps
//   comes out as 2.04844 MSps = 131.1 MHz / 64; DAB decoders want the exact
//   rate): cubic (Catmull-Rom) interpolation of the complex samples.
// - Lower rates (two receivers: the RSR200 sends both channels at one rate,
//   the higher of the two the programs ask for): a windowed-sinc low-pass at
//   the output rate, evaluated at each output instant, so nothing outside the
//   program's band folds in. Flat to 0.4 x the output rate, -74 dB from 0.6 x.
// The history makes the blocks join without a gap. setRates may come from
// another thread than process.
class Resampler {
public:
    // in/out: input and output sample rate
    void setRates(double in, double out)
    {
        std::lock_guard<std::mutex> lock(_m);
        const double step = out > 0 && in > 0 ? in / out : 1.0;
        if (std::fabs(step - _step) < 1e-12) return;
        const bool wasSinc = _sinc;
        _step = step;
        _sinc = step > SINC_FROM;
        if (_sinc) design();
        if (_sinc != wasSinc || _sinc) { // start the new filter from silence
            _pos = _sinc ? double(_half) : 1.0;
            _hist.assign(_sinc ? size_t(2 * _half + 1) * 2 : 6, 0.0f);
        }
    }
    double step() const
    {
        std::lock_guard<std::mutex> lock(_m);
        return _step;
    }
    bool filtering() const
    {
        std::lock_guard<std::mutex> lock(_m);
        return _sinc;
    }

    // in: n interleaved I/Q samples; out: the resampled ones
    const float *process(const float *in, size_t n, size_t &outN)
    {
        std::lock_guard<std::mutex> lock(_m);
        const double step = _step;
        if (std::fabs(step - 1.0) < 1e-9) {
            outN = n;
            return in;
        }
        const size_t histN = _hist.size() / 2;
        _buf.resize((histN + n) * 2);
        std::memcpy(_buf.data(), _hist.data(), _hist.size() * sizeof(float));
        std::memcpy(_buf.data() + _hist.size(), in, n * 2 * sizeof(float));
        const size_t total = histN + n;
        _out.clear();
        if (_sinc) {
            const int half = _half;
            const double P = double(PHASES);
            while (_pos + double(half) + 1 < double(total)) {
                const long i = long(_pos);
                const double frac = _pos - double(i);
                float sumI = 0, sumQ = 0;
                // taps j = i-half+1 .. i+half at distance x = _pos - j = frac + (i - j)
                for (int k = -half + 1; k <= half; k++) {
                    const double x = frac - double(k); // in -half .. +half
                    const double t = (x + double(half)) * P;
                    const size_t ti = size_t(t);
                    const float w = float(t - double(ti));
                    const float h = _table[ti] + (_table[ti + 1] - _table[ti]) * w;
                    const float *s = &_buf[size_t(i + k) * 2];
                    sumI += s[0] * h;
                    sumQ += s[1] * h;
                }
                _out.push_back(sumI);
                _out.push_back(sumQ);
                _pos += step;
            }
        } else {
            while (_pos + 2 < double(total)) {
                size_t i = size_t(_pos);
                float t = float(_pos - double(i));
                for (int c = 0; c < 2; c++) {
                    float y0 = _buf[(i - 1) * 2 + c], y1 = _buf[i * 2 + c], y2 = _buf[(i + 1) * 2 + c], y3 = _buf[(i + 2) * 2 + c];
                    float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
                    float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
                    float d = -0.5f * y0 + 0.5f * y2;
                    _out.push_back(((a * t + b) * t + d) * t + y1);
                }
                _pos += step;
            }
        }
        std::memcpy(_hist.data(), _buf.data() + (total - histN) * 2, _hist.size() * sizeof(float));
        _pos -= double(total - histN);
        outN = _out.size() / 2;
        return _out.data();
    }

private:
    static constexpr double SINC_FROM = 1.05; // below this the cubic interpolation is enough
    static constexpr int PHASES = 256;        // table points per input sample

    // Windowed sinc (Blackman) with its cutoff in the middle of the transition
    // 0.4 .. 0.6 x the output rate; about 27.5 x step taps.
    void design()
    {
        const double fc = 0.5 / _step, width = 0.2 / _step; // cycles per input sample
        _half = std::max(4, int(std::ceil(2.75 / width)));
        const double pi = 3.14159265358979323846;
        const size_t n = size_t(2 * _half * PHASES + 2);
        _table.assign(n, 0.0f);
        for (size_t j = 0; j + 1 < n; j++) {
            const double x = double(j) / PHASES - double(_half); // -half .. +half
            const double a = 2 * pi * fc * x;
            const double sinc = std::fabs(x) < 1e-12 ? 1.0 : std::sin(a) / a;
            const double u = (x + double(_half)) / (2.0 * double(_half)); // 0 .. 1
            const double w = 0.42 - 0.5 * std::cos(2 * pi * u) + 0.08 * std::cos(4 * pi * u);
            _table[j] = float(2 * fc * sinc * w);
        }
    }

    mutable std::mutex _m;
    double _step = 1.0;
    bool _sinc = false;
    int _half = 0;
    std::vector<float> _table;
    double _pos = 1.0;
    std::vector<float> _hist = std::vector<float>(6, 0.0f);
    std::vector<float> _buf, _out;
};

// What port 2 does (port2_mode): channel 2 of two receivers when the DSP mode
// allows it (auto), always channel 2 (channel2), a copy of channel 1 (copy) or
// nothing (off).
enum Port2Mode { PORT2_AUTO, PORT2_CHANNEL2, PORT2_COPY, PORT2_OFF };

const char *port2ModeName(int m)
{
    return m == PORT2_CHANNEL2 ? "channel2" : m == PORT2_COPY ? "copy" : m == PORT2_OFF ? "off" : "auto";
}

bool parsePort2Mode(const std::string &v, int &m)
{
    if (v == "auto") m = PORT2_AUTO;
    else if (v == "channel2") m = PORT2_CHANNEL2;
    else if (v == "copy") m = PORT2_COPY;
    else if (v == "off") m = PORT2_OFF;
    else return false;
    return true;
}

// What the rtl_tcp sessions, the stream and the control port share. Index 0 is
// the client of the main port (channel 1), 1 the client of the second port
// (channel 2 with two receivers, or a copy of channel 1).
struct Shared {
    std::atomic<bool> autoInput{true};      // HF1 below 66 MHz, VHF above
    std::atomic<bool> autoGain[2];          // digital gain set by the AGC, per port
    std::atomic<double> digitalGainDb[2];   // the digital gain in use, per port
    std::mutex clientMutex;
    std::string client[2];                  // address of the rtl_tcp client, "" = none
    std::atomic<double> clientRate[2];      // sample rate the client asked for, Hz
    std::atomic<double> clientGain[2];      // the client's tuner gain, dB; < 0 = not set
    std::atomic<bool> lagging[2];           // the client takes the samples too slowly
    std::string listen, listen2;            // address:port of the rtl_tcp ports, set before the control port starts
    std::atomic<int> port2Mode{PORT2_AUTO};
    Recorder recorder;

    // The resamplers of the connected clients; the hardware rate follows them.
    std::mutex rateMutex;
    Resampler *resampler[2] = {nullptr, nullptr};

    // What the server switched when port 2 connected, put back when it leaves.
    // A change from the panel or a profile (dsp_mode, input2, antenna) cancels it.
    std::mutex port2Mutex;
    bool restorePending = false;
    std::string restoreDsp, restoreInput2;
    bool input2Moved = false;  // channel 2 put on channel 1's input (VHF) by the server
    std::string input2Warned;  // the last input warning for channel 2, so it is said once

    // Closes the client of port 2 (port2_mode=off while it is connected)
    std::function<void()> dropPort2;

    Shared()
    {
        for (int c = 0; c < 2; c++) {
            autoGain[c] = true;
            digitalGainDb[c] = 30.0;
            clientRate[c] = 0;
            clientGain[c] = -1;
            lagging[c] = false;
        }
    }
};

// Port 2 gets channel 2 now (else a copy of channel 1).
bool port2Channel2(Receiver &rx, const Shared &shared)
{
    const int m = shared.port2Mode;
    return m != PORT2_COPY && m != PORT2_OFF && rx.dual();
}

// What port 2 delivers: off, channel2, or copy. For auto without a client:
// what it would deliver if one connected now.
std::string port2State(Receiver &rx, Shared &shared)
{
    if (shared.listen2.empty() || shared.port2Mode == PORT2_OFF) return "off";
    if (shared.port2Mode == PORT2_COPY) return "copy";
    if (rx.dual()) return "channel2";
    bool connected;
    {
        std::lock_guard<std::mutex> lock(shared.clientMutex);
        connected = !shared.client[1].empty();
    }
    if (shared.port2Mode == PORT2_CHANNEL2) return connected ? "copy" : "channel2";
    return !connected && rx.readSetting("dsp_mode") == "parallel" ? "channel2" : "copy";
}

// Port 2 connected, or its mode changed while connected: switch to two
// receivers where port2_mode asks for it, and remember what to put back.
void enterPort2(Receiver &rx, Shared &shared)
{
    const int m = shared.port2Mode;
    if (m != PORT2_AUTO && m != PORT2_CHANNEL2) return;
    const std::string dsp = rx.readSetting("dsp_mode");
    if (dsp == "dual") return;
    if (m == PORT2_AUTO && dsp != "parallel") {
        logLine("CH2: dsp_mode=%s stays (set in the panel): port 2 gets a copy of channel 1", dsp.c_str());
        return;
    }
    try {
        const std::string in2 = rx.readSetting("input2");
        rx.writeSetting("input2", "hf2"); // its own antenna; the panel can put it on CH1's input
        rx.writeSetting("dsp_mode", "dual");
        {
            std::lock_guard<std::mutex> lock(shared.port2Mutex);
            shared.restorePending = true;
            shared.restoreDsp = dsp;
            shared.restoreInput2 = in2;
            shared.input2Moved = false;
            shared.input2Warned.clear();
        }
        logLine("CH2: two receivers (dsp_mode=dual): the main port gets channel 1 (HF1/VHF), this one channel 2 (HF2); "
                "back to dsp_mode=%s when it leaves", dsp.c_str());
    } catch (const std::exception &e) {
        logLine("ERROR: %s", e.what());
    }
}

// Port 2's client left (or port2_mode=copy): put back what enterPort2 switched.
void leavePort2(Receiver &rx, Shared &shared)
{
    std::string dsp, in2;
    {
        std::lock_guard<std::mutex> lock(shared.port2Mutex);
        if (!shared.restorePending) return;
        shared.restorePending = false;
        dsp = shared.restoreDsp;
        in2 = shared.restoreInput2;
    }
    try {
        if (rx.readSetting("dsp_mode") != "dual") return; // changed since: leave it
        rx.writeSetting("dsp_mode", dsp);
        rx.writeSetting("input2", in2);
        logLine("CH2: back to dsp_mode=%s", dsp.c_str());
    } catch (const std::exception &e) {
        logLine("ERROR: %s", e.what());
    }
}

// The panel or a profile chose the mode or the inputs: nothing to put back.
void forgetPort2Restore(Shared &shared)
{
    std::lock_guard<std::mutex> lock(shared.port2Mutex);
    shared.restorePending = false;
    shared.input2Moved = false;
}

// After a frequency change of either channel with two receivers: channel 2
// on an input that can receive its frequency. HF2 covers 0 .. 66 MHz; above,
// channel 2 needs channel 1's input on VHF. Changes only what cannot receive.
void fitChannel2(Receiver &rx, Shared &shared)
{
    if (!port2Channel2(rx, shared)) return;
    try {
        const double f2 = rx.frequency2();
        const bool vhf1 = rx.readSetting("input1") == "vhf";
        const bool onCh1 = rx.readSetting("input2") == "ch1";
        std::string warn;
        if (f2 >= VHF_FROM_HZ) {
            if (vhf1 && !onCh1) {
                rx.writeSetting("input2", "ch1");
                {
                    std::lock_guard<std::mutex> lock(shared.port2Mutex);
                    shared.input2Moved = true;
                }
                logLine("CH2: %.3f MHz is above HF2 (66 MHz): channel 2 now on channel 1's input (VHF)", f2 / 1e6);
            } else if (!vhf1) {
                warn = "CH2: %.3f MHz needs the VHF input, but channel 1 is on HF1 and HF2 ends at 66 MHz";
            }
        } else if (onCh1 && vhf1) {
            bool moved;
            {
                std::lock_guard<std::mutex> lock(shared.port2Mutex);
                moved = shared.input2Moved;
                shared.input2Moved = false;
            }
            rx.writeSetting("input2", "hf2");
            logLine(moved ? "CH2: %.3f MHz: channel 2 back on HF2"
                          : "CH2: %.3f MHz is below VHF (66 MHz): channel 2 now on HF2, channel 1 stays on VHF", f2 / 1e6);
        }
        std::lock_guard<std::mutex> lock(shared.port2Mutex);
        if (warn != shared.input2Warned) {
            shared.input2Warned = warn;
            if (!warn.empty()) logLine(("WARNING: " + warn).c_str(), f2 / 1e6);
        }
    } catch (const std::exception &e) {
        logLine("ERROR: %s", e.what());
    }
}

// The RSR200 sends both channels at one rate: the higher of the rates the two
// clients ask for. Each client's resampler then brings it to its own rate.
// Returns the hardware rate before the change.
double updateRates(Receiver &rx, Shared &shared)
{
    std::lock_guard<std::mutex> lock(shared.rateMutex);
    const double before = rx.sampleRate();
    double want = 0;
    for (int c = 0; c < 2; c++)
        if (shared.resampler[c]) want = std::max(want, shared.clientRate[c].load());
    if (want > 0) rx.setSampleRate(want);
    const double hw = rx.sampleRate();
    for (int c = 0; c < 2; c++) {
        if (!shared.resampler[c]) continue;
        const double r = shared.clientRate[c] > 0 ? shared.clientRate[c].load() : hw;
        shared.resampler[c]->setRates(hw, r);
    }
    return before;
}

// One client connection: applies its commands to the receiver. Channel 0 is
// the main port; channel 1 the second port, which gets channel 2 of two
// receivers (dsp_mode=dual): its own frequency (setFrequency2) and ATT (gain2).
// As a copy of channel 1 it only chooses its own rate and digital gain.
class Session {
public:
    Session(Receiver &rx, Shared &shared, unsigned ch) : _rx(rx), _shared(shared), _ch(ch) {}

    // Handles one 5-byte command.
    void command(uint8_t cmd, uint32_t param)
    {
        try {
            switch (cmd) {
            case 0x01: setFrequency(double(param)); break;
            case 0x02: setRate(double(param)); break;
            case 0x03: break; // gain mode: the gain is always set by the client or the AGC below
            case 0x04: setTunerGain(int32_t(param) / 10.0); break;
            case 0x0d: // gain by index
                if (param < R820T_GAIN_COUNT) setTunerGain(R820T_GAINS[param]);
                break;
            case 0x0e: // bias tee: +12 V on the input in use
                if (copyOnly("antenna power")) break;
                _rx.writeSetting(antennaUnit(), param ? "12v" : "off");
                logLine("%santenna power %s (%s)", prefix(), param ? "on" : "off", antennaUnit());
                break;
            case 0x05: // frequency correction: the RSR200's clock is GPS controlled
            case 0x06: // IF gain
            case 0x07: // test mode
            case 0x08: // RTL AGC
            case 0x09: // direct sampling
            case 0x0a: // offset tuning
            case 0x0b: // RTL xtal
            case 0x0c: // tuner xtal
                break;
            default: logLine("%scommand 0x%02x (%u) ignored", prefix(), cmd, param); break;
            }
        } catch (const std::exception &e) {
            logLine("ERROR: %scommand 0x%02x: %s", prefix(), cmd, e.what());
        }
    }

    // Converts float I/Q (full scale 1.0) to unsigned 8 bit with the digital gain.
    void toU8(const float *in, size_t samples, std::vector<uint8_t> &out)
    {
        out.resize(samples * 2);
        const bool autoGain = _shared.autoGain[_ch];
        if (!autoGain) _gainDb = _shared.digitalGainDb[_ch].load();
        float g = float(std::pow(10.0, _gainDb / 20.0) * 127.0);
        double power = 0;
        for (size_t i = 0; i < samples * 2; i++) {
            float v = in[i] * g;
            power += double(v) * v;
            long q = std::lround(v + 127.5f);
            out[i] = uint8_t(std::min(255L, std::max(0L, q)));
        }
        if (autoGain && samples > 0) {
            // Keep the RMS at about 1/5 of full scale: room for OFDM peaks,
            // well above the 8-bit noise floor. Slow, at most 1 dB per block.
            double rms = std::sqrt(power / double(samples * 2)) / 127.0;
            if (rms > 0) {
                double errDb = 20 * std::log10(0.2 / rms);
                double step = std::max(-1.0, std::min(1.0, errDb * 0.1));
                _gainDb = std::max(-10.0, std::min(80.0, _gainDb + step));
                _shared.digitalGainDb[_ch] = _gainDb; // what the panel shows
            }
        }
    }

    Resampler resampler;

    void setRate(double rate)
    {
        _shared.clientRate[_ch] = rate;
        const double before = updateRates(_rx, _shared);
        const double hw = _rx.sampleRate();
        const bool filtered = resampler.filtering();
        logLine("%ssample rate %.6f MSps: the RSR200 runs at %.6f MSps%s", prefix(), rate / 1e6, hw / 1e6,
                filtered ? ", filtered down to this port's rate"
                         : std::fabs(resampler.step() - 1.0) > 1e-9 ? ", resampled to the exact rate" : "");
        if (std::fabs(hw - before) > 0.5) {
            std::lock_guard<std::mutex> lock(_shared.clientMutex);
            const unsigned o = _ch ^ 1;
            if (!_shared.client[o].empty())
                logLine("%sthe RSR200 now runs at %.6f MSps for the other port; this port still gets its %.6f MSps",
                        o == 1 ? "CH2: " : "", hw / 1e6, _shared.clientRate[o] / 1e6);
        }
    }

    unsigned channel() const { return _ch; }

private:
    const char *prefix() const { return _ch == 1 ? "CH2: " : ""; }

    // The antenna control unit of the input this port receives: unit 2 sits on HF2.
    const char *antennaUnit() const
    {
        if (_ch == 1) return _rx.readSetting("input2") == "hf2" ? "ant2" : "ant1";
        return _rx.antenna() == "HF2" ? "ant2" : "ant1";
    }

    // Port 2 as a copy of channel 1 tunes nothing: says so once per copy period.
    bool copyOnly(const char *what)
    {
        if (_ch != 1 || port2Channel2(_rx, _shared)) {
            _copyNoted = false;
            return false;
        }
        if (!_copyNoted)
            logLine("CH2: %s ignored: port 2 gets a copy of channel 1 (dsp_mode=%s, port2_mode=%s)", what,
                    _rx.readSetting("dsp_mode").c_str(), port2ModeName(_shared.port2Mode));
        _copyNoted = true;
        return true;
    }

    void setFrequency(double hz)
    {
        if (_ch == 1) {
            if (copyOnly("tuning")) return;
            _rx.setFrequency2(hz);
            logLine("CH2: frequency %.6f MHz", hz / 1e6);
            fitChannel2(_rx, _shared);
            return;
        }
        if (_shared.autoInput && _rx.antenna() != "HF2") {
            bool vhf = hz >= VHF_FROM_HZ;
            if (vhf != (_rx.readSetting("input1") == "vhf")) {
                _rx.writeSetting("input1", vhf ? "vhf" : "hf1");
                logLine("input %s", vhf ? "VHF" : "HF1");
            }
        }
        _rx.setFrequency(hz);
        logLine("frequency %.6f MHz%s", hz / 1e6, hz > 250e6 ? " (above the RSR200's range of about 250 MHz)" : "");
        fitChannel2(_rx, _shared); // channel 1's input moved: channel 2 may have been on it
    }

    // The client's tuner gain 0 .. 49.6 dB sets the ATT, -28 .. +7 dB.
    void setTunerGain(double dB)
    {
        if (copyOnly("gain")) return;
        double att = std::max(double(GAIN_MIN_DB), std::min(double(GAIN_MAX_DB), GAIN_MIN_DB + dB));
        if (_ch == 1) _rx.writeSetting("gain2", std::to_string(int(std::round(att))));
        else _rx.setGain(std::round(att));
        _shared.clientGain[_ch] = dB;
        logLine("%sgain %.1f dB -> ATT %+d dB", prefix(), dB, int(std::round(att)));
    }

    Receiver &_rx;
    Shared &_shared;
    const unsigned _ch;
    double _gainDb = 30.0;
    bool _copyNoted = false;
};

// A connected rtl_tcp client: the stream thread converts the samples and
// queues them, the client's own thread sends them.
struct Client {
    Client(Receiver &rx, Shared &shared, unsigned ch, socket_t s) : session(rx, shared, ch), sock(s), _shared(shared) {}
    Session session;
    socket_t sock;
    std::atomic<bool> alive{true};
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::vector<uint8_t>> queue;
    bool lagging = false;

    // From the stream thread: n interleaved float pairs at the RSR200's rate.
    void push(const float *iq, size_t n)
    {
        size_t m2 = 0;
        const float *res = session.resampler.process(iq, n, m2);
        std::vector<uint8_t> out;
        session.toU8(res, m2, out);
        std::lock_guard<std::mutex> lock(m);
        if (queue.size() >= 64) { // about 0.5 s behind: drop rather than fall further behind
            if (!lagging) logLine("WARNING: %sclient too slow, samples dropped", session.channel() == 1 ? "CH2: " : "");
            lagging = true;
            _shared.lagging[session.channel()] = true;
            return;
        }
        lagging = false;
        _shared.lagging[session.channel()] = false;
        queue.push_back(std::move(out));
        cv.notify_one();
    }

private:
    Shared &_shared;
};

// The control port's view of rsr200_server: the receiver's keys plus
// auto_input, digital_gain, the clients and the recorder.
ControlServer::Host controlHost(Receiver &rx, Shared &shared, const ConfigFile &cfg, const Args &args)
{
    Args openArgs;
    for (const char *k : {"serial", "usb_index", "ftdi_dll"})
        if (args.count(k)) openArgs[k] = args.at(k);
    ControlServer::Host h;
    h.name = "rsr200_server";
    h.configPath = cfg.path;
    h.section = cfg.section;
    h.loadedProfile = cfg.loadedProfile;
    h.profileKeys = receiverProfileKeys();
    h.profileKeys.push_back("auto_input"); // after the inputs, which turn it off
    h.profileKeys.push_back("digital_gain");
    h.profileKeys.push_back("digital_gain2");
    h.state = [&rx, &shared]() {
        Args s = receiverControlState(rx);
        s["control"] = "external"; // rsr200_server has no GUI of its own: the panel is in charge
        s["dual_streams"] = "true"; // the second port gets channel 2 of two receivers
        s["auto_input"] = shared.autoInput ? "true" : "false";
        char b[32];
        for (int c = 0; c < 2; c++) {
            const std::string n = c ? "2" : "";
            std::snprintf(b, sizeof(b), "%.1f", shared.digitalGainDb[c].load());
            s["digital_gain" + n] = shared.autoGain[c] ? "auto" : b;
            s["digital_gain_db" + n] = b;
        }
        s["listen"] = shared.listen;
        s["listen2"] = shared.listen2;
        s["port2_mode"] = port2ModeName(shared.port2Mode);
        s["port2_state"] = port2State(rx, shared);
        const double hw = rx.sampleRate();
        {
            std::lock_guard<std::mutex> lock(shared.clientMutex);
            s["client"] = shared.client[0];
            s["client2"] = shared.client[1];
            s["clients"] = std::to_string(int(!shared.client[0].empty()) + int(!shared.client[1].empty()));
            for (int c = 0; c < 2; c++) {
                const std::string n = c ? "2" : "";
                const bool connected = !shared.client[c].empty();
                const double want = shared.clientRate[c].load();
                std::snprintf(b, sizeof(b), "%.0f", want);
                s["rate_requested" + n] = connected && want > 0 ? b : "";
                s["rate" + n] = connected && want > 0 ? b : ""; // what the port delivers
                std::snprintf(b, sizeof(b), "%.1f", shared.clientGain[c].load());
                s["client_gain" + n] = connected && shared.clientGain[c] >= 0 ? b : "";
                s["resampling" + n] = connected && want > 0 && std::fabs(want - hw) > 0.5 ? "true" : "false";
                s["lagging" + n] = connected && shared.lagging[c] ? "true" : "false";
            }
        }
        Recorder &r = shared.recorder;
        s["record"] = r.on() ? "true" : "false";
        s["record_channels"] = r.channels();
        s["record_dir"] = r.dir();
        s["record_file"] = r.file();
        std::snprintf(b, sizeof(b), "%.0f", r.seconds());
        s["record_seconds"] = b;
        s["record_bytes"] = std::to_string(r.bytes());
        s["record_start"] = r.startAt();
        std::snprintf(b, sizeof(b), "%g", r.minutes());
        s["record_minutes"] = b;
        s["record_error"] = r.error();
        return s;
    };
    h.set = [&rx, &shared, openArgs](const std::string &key, const std::string &value) -> std::string {
        if (key == "lan") return receiverRelink(rx, value, openArgs);
        if (key == "auto_input") {
            if (value != "true" && value != "false") return "true or false";
            shared.autoInput = value == "true";
            return "";
        }
        if (key == "digital_gain" || key == "digital_gain2") {
            const int c = key == "digital_gain2" ? 1 : 0;
            if (value == "auto") {
                shared.autoGain[c] = true;
                return "";
            }
            char *end = nullptr;
            double v = std::strtod(value.c_str(), &end);
            if (end == value.c_str() || *end) return "auto or dB";
            shared.autoGain[c] = false;
            shared.digitalGainDb[c] = std::max(-10.0, std::min(80.0, v));
            return "";
        }
        if (key == "port2_mode") {
            int m;
            if (!parsePort2Mode(value, m)) return "auto, channel2, copy or off";
            if (shared.listen2.empty()) return "port 2 is not open (port2=off)";
            shared.port2Mode = m;
            bool connected;
            {
                std::lock_guard<std::mutex> lock(shared.clientMutex);
                connected = !shared.client[1].empty();
            }
            if (connected) {
                if (m == PORT2_OFF) {
                    leavePort2(rx, shared);
                    if (shared.dropPort2) shared.dropPort2();
                } else if (m == PORT2_COPY) {
                    leavePort2(rx, shared);
                } else {
                    enterPort2(rx, shared);
                }
            }
            logLine("port 2: %s", m == PORT2_OFF ? "off" : m == PORT2_COPY ? "copy of channel 1" : m == PORT2_CHANNEL2 ? "always channel 2" : "automatic");
            return "";
        }
        Recorder &r = shared.recorder;
        if (key == "record") {
            if (value != "true" && value != "false") return "true or false";
            if (value == "true") r.start();
            else r.stop();
            logLine(value == "true" ? "recording on" : "recording stopped");
            return "";
        }
        if (key == "record_channels") return r.setChannels(value);
        if (key == "record_dir") {
            if (r.on()) return "stop the recording first";
            r.setDir(value);
            return "";
        }
        if (key == "record_start") {
            std::string e = r.setStartAt(value);
            if (e.empty()) logLine(value.empty() ? "no scheduled recording" : "recording scheduled for %s", r.startAt().c_str());
            return e;
        }
        if (key == "record_minutes") return r.setMinutes(value);
        if (key == "adc_clock" || key == "auto_clock") return "set by the rtl_tcp client's sample rate";
        std::string e = receiverControlSet(rx, key, value);
        if (e.empty() && (key == "antenna" || key == "input1" || key == "input2" || key == "dsp_mode")) {
            shared.autoInput = false; // the panel chose the input: no more switching by frequency
            if (key != "input1") forgetPort2Restore(shared); // and the mode: nothing to put back
            else fitChannel2(rx, shared);                    // channel 2 may have been on channel 1's input
        }
        return e;
    };
    return h;
}

socket_t listenOn(const std::string &address, int port)
{
    socket_t listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == BAD_SOCKET) return BAD_SOCKET;
    int yes = 1;
    ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&yes), sizeof(yes));
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(uint16_t(port));
    if (::inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1 ||
        ::bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0 || ::listen(listener, 1) != 0) {
        CLOSESOCK(listener);
        return BAD_SOCKET;
    }
    return listener;
}

void shutdownSocket(socket_t sock)
{
#ifdef _WIN32
    ::shutdown(sock, SD_BOTH);
#else
    ::shutdown(sock, SHUT_RDWR);
#endif
}

// The clients of both ports, for the stream thread.
struct Clients {
    std::mutex m;
    std::shared_ptr<Client> c[2];
    std::shared_ptr<Client> get(unsigned ch)
    {
        std::lock_guard<std::mutex> lock(m);
        return c[ch];
    }
    bool any()
    {
        std::lock_guard<std::mutex> lock(m);
        return c[0] || c[1];
    }
};

// Accepts one client at a time on a port and serves it until it goes away.
void servePort(Receiver &rx, Shared &shared, Clients &clients, socket_t listener, unsigned ch)
{
    int yes = 1;
    for (;;) {
        sockaddr_in peer;
        socklen_t peerLen = sizeof(peer);
        socket_t sock = ::accept(listener, reinterpret_cast<sockaddr *>(&peer), &peerLen);
        if (sock == BAD_SOCKET) continue;
        char peerText[64] = "?";
        ::inet_ntop(AF_INET, &peer.sin_addr, peerText, sizeof(peerText));
        const char *pre = ch == 1 ? "CH2: " : "";
        if (ch == 1 && shared.port2Mode == PORT2_OFF) {
            logLine("CH2: client %s refused: port 2 is off (port2_mode=off)", peerText);
            CLOSESOCK(sock);
            continue;
        }
        logLine("%sclient %s connected", pre, peerText);
        ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&yes), sizeof(yes));
        if (ch == 1) enterPort2(rx, shared);

        uint8_t header[12] = {'R', 'T', 'L', '0'};
        putBe32(header + 4, TUNER_R820T);
        putBe32(header + 8, R820T_GAIN_COUNT);
        auto client = std::make_shared<Client>(rx, shared, ch, sock);
        bool other;
        {
            std::lock_guard<std::mutex> lock(shared.clientMutex);
            shared.client[ch] = peerText;
            other = !shared.client[ch ^ 1].empty();
        }
        {
            std::lock_guard<std::mutex> lock(shared.rateMutex);
            shared.resampler[ch] = &client->session.resampler;
        }
        // Until the client asks for its rate: rtl_tcp's 2.048 MSps, or what the other port runs at
        client->session.setRate(other ? rx.sampleRate() : 2.048e6);
        client->alive = sendAll(sock, header, sizeof(header));
        {
            std::lock_guard<std::mutex> lock(clients.m);
            clients.c[ch] = client;
        }

        std::thread commands([client]() {
            uint8_t c[5];
            while (client->alive && recvAll(client->sock, c, sizeof(c))) client->session.command(c[0], be32(c + 1));
            client->alive = false;
            client->cv.notify_all();
        });
        while (client->alive) {
            std::vector<uint8_t> out;
            {
                std::unique_lock<std::mutex> lock(client->m);
                client->cv.wait_for(lock, std::chrono::milliseconds(200), [&] { return !client->queue.empty() || !client->alive; });
                if (client->queue.empty()) continue;
                out = std::move(client->queue.front());
                client->queue.pop_front();
            }
            if (!sendAll(sock, out.data(), out.size())) client->alive = false;
        }
        {
            std::lock_guard<std::mutex> lock(clients.m);
            clients.c[ch].reset();
        }
        {
            std::lock_guard<std::mutex> lock(shared.rateMutex);
            shared.resampler[ch] = nullptr; // the hardware rate stays: no gap for the other port
        }
        shutdownSocket(sock);
        CLOSESOCK(sock);
        commands.join();
        {
            std::lock_guard<std::mutex> lock(shared.clientMutex);
            shared.client[ch].clear();
            shared.clientGain[ch] = -1;
            shared.clientRate[ch] = 0;
            shared.lagging[ch] = false;
        }
        if (ch == 1) leavePort2(rx, shared);
        logLine("%sclient %s disconnected", pre, peerText);
    }
}

// The stream: runs while a client is connected or a recording wants it, and
// hands every block to the clients and the recorder.
void streamLoop(Receiver &rx, Shared &shared, Clients &clients)
{
    const size_t block = 16384;
    std::vector<float> iq1(block * 2), iq2(block * 2);
    bool active = false;
    int lastPort2 = -1; // what port 2 got last: 1 = channel 2, 0 = copy of channel 1
    auto lastWarn = std::chrono::steady_clock::time_point();
    gStreaming = true;
    for (;;) {
        if (gStop) {
            shared.recorder.stop();
            try {
                if (active) rx.deactivate();
            } catch (const std::exception &) {
            }
            gStreaming = false;
            return;
        }
        const std::time_t now = std::time(nullptr);
        shared.recorder.tick(now);
        std::string note = shared.recorder.takeNote();
        if (!note.empty()) logLine("%s", note.c_str());
        const bool need = clients.any() || shared.recorder.wantsStream(now);
        try {
            if (need && !active) {
                rx.activate();
                active = true;
            } else if (!need && active) {
                rx.deactivate();
                active = false;
            }
        } catch (const std::exception &e) {
            logLine("ERROR: %s", e.what());
        }
        if (!active) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        const bool dual = rx.dual();
        int n = rx.read2(iq1.data(), dual ? iq2.data() : nullptr, block, Format::CF32, 200000);
        if (n == READ_TIMEOUT) continue;
        if (n == READ_OVERFLOW) {
            auto t = std::chrono::steady_clock::now();
            if (t - lastWarn > std::chrono::seconds(5)) logLine("WARNING: samples lost (USB too slow)");
            lastWarn = t;
            continue;
        }
        if (n <= 0) continue;
        if (auto c = clients.get(0)) c->push(iq1.data(), size_t(n));
        if (auto c = clients.get(1)) {
            const bool ch2 = dual && port2Channel2(rx, shared);
            if (lastPort2 >= 0 && int(ch2) != lastPort2)
                logLine(ch2 ? "CH2: port 2 now gets channel 2" : "CH2: port 2 now gets a copy of channel 1 (dsp_mode=%s)",
                        rx.readSetting("dsp_mode").c_str());
            lastPort2 = int(ch2);
            c->push(ch2 ? iq2.data() : iq1.data(), size_t(n));
        } else {
            lastPort2 = -1;
        }
        shared.recorder.write(iq1.data(), dual ? iq2.data() : nullptr, size_t(n), rx.sampleRate(), rx.frequency(), rx.frequency2());
    }
}

// Where recordings go by default: "recordings" next to the settings file's
// folder (C:\radio\RSR200\config -> C:\radio\RSR200\recordings), else here.
std::string defaultRecordDir(const ConfigFile &cfg)
{
    std::string p = cfg.path;
    size_t slash = p.find_last_of("/\\");
    if (p.empty() || slash == std::string::npos) return "recordings";
    std::string dir = p.substr(0, slash);
    size_t up = dir.find_last_of("/\\");
    std::string last = up == std::string::npos ? dir : dir.substr(up + 1);
    for (auto &c : last) c = char(std::tolower(uint8_t(c)));
    if (last == "config" && up != std::string::npos) dir = dir.substr(0, up);
    return dir + (p.find('\\') != std::string::npos ? "\\recordings" : "/recordings");
}


// stdin=stop (RSR200 Server, the window): the program that started this one closes our
// input, or is gone. The recording is finished and the receiver's stream stopped first.
void stopWithInput()
{
    std::thread([] {
        char c; // not getchar: the program could not exit while that waits
#ifdef _WIN32
        DWORD n = 0;
        while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), &c, 1, &n, nullptr) && n == 1) {}
#else
        while (::read(0, &c, 1) == 1) {}
#endif
        gStop = true;
        for (int i = 0; i < 40 && gStreaming; i++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::_Exit(0);
    }).detach();
}

#ifdef _WIN32
// A double click in Explorer opens the window (rsr200_server_window.exe, when it is there)
// with the same arguments, instead of a text window. Started from a command line, a script,
// the task scheduler or as a service, this program stays what it is.
bool openedWindowInstead()
{
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e;
    e.dwSize = sizeof(e);
    DWORD parent = 0;
    for (BOOL more = Process32FirstW(all, &e); more && !parent; more = Process32NextW(all, &e))
        if (e.th32ProcessID == GetCurrentProcessId()) parent = e.th32ParentProcessID;
    bool explorer = false;
    for (BOOL more = Process32FirstW(all, &e); more && !explorer; more = Process32NextW(all, &e))
        explorer = e.th32ProcessID == parent && _wcsicmp(e.szExeFile, L"explorer.exe") == 0;
    CloseHandle(all);
    if (!explorer) return false;

    std::vector<wchar_t> me(32768);
    const DWORD n = GetModuleFileNameW(nullptr, me.data(), DWORD(me.size()));
    if (!n || n >= me.size()) return false;
    std::wstring exe(me.data(), n);
    exe = exe.substr(0, exe.find_last_of(L'\\') + 1) + L"rsr200_server_window.exe";
    const wchar_t *rest = GetCommandLineW(); // skip the program's own name, quoted or not
    if (*rest == L'"') {
        for (rest++; *rest && *rest != L'"'; rest++) {}
        if (*rest) rest++;
    } else {
        while (*rest && *rest != L' ' && *rest != L'\t') rest++;
    }
    std::wstring line = L"\"" + exe + L"\"" + rest;
    line.push_back(L'\0');
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    std::memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessW(exe.c_str(), &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
#endif

int main(int argc, char **argv)
{
#ifdef _WIN32
    if (openedWindowInstead()) return 0;
#endif
    Options opt;
    if (!parseOptions(argc, argv, opt)) {
        usage();
        return 2;
    }
    logLine("rsr200_server %s", RSR200_VERSION);
    if (argOf(opt.args, "stdin") == "stop") stopWithInput();
    opt.args.erase("stdin");

    // section=<name>: one section per rtl_tcp client, e.g. [welle-io] on VHF and
    // [rsr200_server] (the default, the exe's name) for the others.
    ConfigFile cfg = loadConfig(configPath(argOf(opt.args, "config")), argOf(opt.args, "section"));
    std::string added;
    Args args = mergeConfig(opt.args, cfg, added);
    if (cfg.found) {
        for (const auto &w : cfg.warnings) logLine("WARNING: %s, %s", cfg.path.c_str(), w.c_str());
        std::string sec = effectiveSection(argOf(opt.args, "section"));
        logLine("settings file %s, section [%s]%s: %s", cfg.path.c_str(), sec.c_str(),
                cfg.loadedProfile.empty() ? "" : (", profile \"" + cfg.loadedProfile + "\"").c_str(),
                added.empty() ? "nothing to add" : added.c_str());
    }
    // rtl_tcp clients ask for exact rates such as 2.048 MSps: move the ADC clock.
    if (!args.count("auto_clock")) args["auto_clock"] = "true";
    // 8 bit go out; 16 bit on USB are plenty and halve the USB load.
    if (!args.count("bits")) args["bits"] = "16";

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        logLine("ERROR: WSAStartup failed");
        return 1;
    }
#else
    std::signal(SIGPIPE, SIG_IGN); // a client that goes away must not end the server
#endif
    static Shared shared; // static: the port threads outlive main's scope in the tests
    shared.autoInput = argOf(args, "input1").empty() && argOf(args, "antenna").empty();
    if (!argOf(args, "auto_input").empty()) shared.autoInput = argOf(args, "auto_input") == "true";
    for (int c = 0; c < 2; c++) {
        std::string dg = argOf(args, c ? "digital_gain2" : "digital_gain");
        if (!dg.empty() && dg != "auto") {
            shared.autoGain[c] = false;
            shared.digitalGainDb[c] = std::atof(dg.c_str());
        }
    }
    {
        int m = PORT2_AUTO;
        const std::string pm = argOf(args, "port2_mode");
        if (!pm.empty() && !parsePort2Mode(pm, m)) logLine("WARNING: port2_mode=%s: auto, channel2, copy or off; using auto", pm.c_str());
        shared.port2Mode = m;
    }
    shared.recorder.setDir(argOf(args, "record_dir").empty() ? defaultRecordDir(cfg) : argOf(args, "record_dir"));
    if (!argOf(args, "record_channels").empty()) shared.recorder.setChannels(argOf(args, "record_channels"));
    if (!argOf(args, "record_minutes").empty()) shared.recorder.setMinutes(argOf(args, "record_minutes"));
    if (!argOf(args, "record_start").empty()) {
        std::string e = shared.recorder.setStartAt(argOf(args, "record_start"));
        if (!e.empty()) logLine("WARNING: record_start: %s", e.c_str());
        else logLine("recording scheduled for %s", shared.recorder.startAt().c_str());
    }

    static std::unique_ptr<Receiver> rx;
    try {
        auto transport = openTransport(args);
        rx.reset(new Receiver(std::move(transport), args, receiverLog));
    } catch (const std::exception &e) {
        logLine("ERROR: %s", e.what());
        return 1;
    }
    logLine("RSR200 serial %04u, firmware %s, %s", unsigned(rx->serial()), rx->firmwareText().c_str(), rx->connection().c_str());

    shared.listen = opt.address + ":" + std::to_string(opt.port);
    // The second port, for channel 2 of two receivers: port2=<port> (default main port + 1, off = none)
    const std::string p2 = argOf(args, "port2");
    const int port2 = p2 == "off" || p2 == "0" ? 0 : p2.empty() ? opt.port + 1 : std::atoi(p2.c_str());
    if (port2 > 0) shared.listen2 = opt.address + ":" + std::to_string(port2);

    // Control port for the panel and other tools, next to the rtl_tcp client
    static std::unique_ptr<ControlServer> control;
    const std::string cport = argOf(args, "control_port");
    if (cport != "off" && cport != "0" && cport != "false") {
        int p = cport.empty() ? CONTROL_DEFAULT_PORT : std::atoi(cport.c_str());
        std::string caddr = argOf(args, "control_address");
        if (caddr.empty()) caddr = "127.0.0.1";
        control.reset(new ControlServer(controlHost(*rx, shared, cfg, args), receiverLog));
        control->setWebRoot(argOf(args, "panel_dir"));
        std::string err;
        if (control->start(caddr, p, err)) {
            gControl = control.get();
            logLine("control port %s:%d - open http://%s:%d/ for the control panel", caddr.c_str(), control->port(),
                    caddr == "0.0.0.0" ? "127.0.0.1" : caddr.c_str(), control->port());
        } else {
            logLine("WARNING: control port: %s; running without it", err.c_str());
            control.reset();
        }
    }

    socket_t listener = listenOn(opt.address, opt.port);
    if (listener == BAD_SOCKET) {
        logLine("ERROR: cannot listen on %s:%d (is another rtl_tcp server running?)", opt.address.c_str(), opt.port);
        return 1;
    }
    logLine("listening on %s:%d - in welle.io choose rtl_tcp with this address and port", opt.address.c_str(), opt.port);
    static Clients clients;
    shared.dropPort2 = []() {
        if (auto c = clients.get(1)) {
            c->alive = false;
            shutdownSocket(c->sock); // ends the client's blocking receive
            c->cv.notify_all();
        }
    };
    if (port2 > 0) {
        socket_t l2 = listenOn(opt.address, port2);
        if (l2 == BAD_SOCKET) {
            logLine("WARNING: cannot listen on %s:%d for channel 2 (port2=off turns it off)", opt.address.c_str(), port2);
            shared.listen2.clear();
        } else {
            logLine("channel 2 (two receivers) on %s:%d, port2_mode=%s", opt.address.c_str(), port2, port2ModeName(shared.port2Mode));
            std::thread([l2]() { servePort(*rx, shared, clients, l2, 1); }).detach();
        }
    }
    std::thread([]() { streamLoop(*rx, shared, clients); }).detach();
    servePort(*rx, shared, clients, listener, 0);
    return 0;
}
