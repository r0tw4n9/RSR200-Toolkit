// Byte transport between the module and an RSR200.
// UsbTransport talks to the real device through FTDI D3XX (Windows);
// the tests use a simulated RSR200 behind the same interface.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "RSR200Protocol.hpp"

#include <functional>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace rsr200 {

struct UsbDeviceInfo {
    std::string serial;      // FT601 serial number string
    std::string description; // FT601 description string
    unsigned index = 0;
    bool busy = false;       // already opened by another program
};

class Transport {
public:
    // Called from the transport's reader thread with one whole 4096-byte packet.
    typedef std::function<void(const uint8_t *packet)> PacketHandler;
    // Called from the reader thread when reading fails, with a description.
    typedef std::function<void(const std::string &what)> ErrorHandler;

    virtual ~Transport() = default;
    virtual void start(PacketHandler onPacket, ErrorHandler onError) = 0;
    virtual void stop() = 0;
    virtual bool write(const Bytes &command, std::string &error) = 0;
    virtual std::string describe() const = 0;
    // The interface byte of "Datenübertragung": USB, or LAN for the TCP link
    virtual uint8_t interfaceId() const { return IF_USB; }
};

// FTDI D3XX USB transport. Throws std::runtime_error when the device cannot be opened.
// ftdiDll: empty = FTD3XXWU.dll, then FTD3XX.dll.
std::unique_ptr<Transport> openUsb(const std::string &serial, int index, const std::string &ftdiDll);

// LAN transport: the RSR200's TCP server. address = "host" or "host:port"
// (default 192.168.1.10:55557). Throws std::runtime_error when it can't connect.
std::unique_ptr<Transport> openLan(const std::string &address);

// LAN when args has lan=<ip>[:port] (or lan=on for the default address), else USB
// (serial, usb_index, ftdi_dll).
std::unique_ptr<Transport> openTransport(const std::map<std::string, std::string> &args);

struct LanDeviceInfo {
    std::string address;    // "192.168.1.10" (":port" when not 55557)
    uint32_t serial = 0;    // from the version report
    uint32_t firmware = 0;
    bool busy = false;      // the port accepts, but no version report: another program is connected, or not an RSR200
};

// Searches the local networks for RSR200s on LAN (tries the TCP port on each address of each
// local IPv4 network, up to a /22, and 192.168.1.10), except those in `skip`: Reuter's RAP1 takes
// one connection at a time and must not be called. Takes about timeoutMs per 256 addresses.
std::vector<LanDeviceInfo> findLan(int port = 55557, int timeoutMs = 400, const std::vector<std::string> &skip = {});
// The IPv4 address the network knows for a RAP1 by its usual name RSW34; opens no connection to it.
std::vector<std::string> rap1ByName();
// Connections to all addresses in the local networks that accept one on a TCP port, except
// those in `skip`; the caller listens on them and closes them (to look for a RAP1 or a KiwiSDR).
std::vector<std::pair<std::string, intptr_t>> connectLan(int port, int timeoutMs, const std::vector<std::string> &skip);
// This computer's IPv4 networks in the home (private addresses): address and mask, host byte order.
std::vector<std::pair<uint32_t, uint32_t>> homeNetworks();
// The same as findLan for given IPv4 addresses (tests, or a typed list).
std::vector<LanDeviceInfo> probeLan(const std::vector<std::string> &addresses, int port = 55557, int timeoutMs = 400);

// Lists FT60x devices. Throws std::runtime_error when no FTDI D3XX library loads.
std::vector<UsbDeviceInfo> listUsb(const std::string &ftdiDll);

} // namespace rsr200
