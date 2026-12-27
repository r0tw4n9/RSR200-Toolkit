// The USB transport on Linux and macOS against a pretend FTDI library (mock_d3xx.cpp).
//
// By matthart, from a fork of this project's forerunner
// (https://github.com/matthart/RSR200-Toolkit, commit f88fd50), extended; see docs/origins.md.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "FTD3XXLoader.hpp"
#include "Transport.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <stdexcept>

#define CHECK(c) do { if (!(c)) throw std::runtime_error("line " + std::to_string(__LINE__) + ": " #c); } while (0)

using namespace rsr200;

static std::string listError(const std::string &lib)
{
    try { listUsb(lib); } catch (const std::exception &e) { return e.what(); }
    return "";
}

// Starts the stream and waits for packets, or for an error with `want` in it
static void stream(const std::string &lib, size_t packets, const char *want, std::vector<Bytes> &got, std::string &error)
{
    std::mutex m;
    std::condition_variable cv;
    auto dev = openUsb("SIM1", 0, lib);
    dev->start([&](const uint8_t *p) {
        std::lock_guard<std::mutex> lock(m);
        got.emplace_back(p, p + USB_PACKET_BYTES);
        cv.notify_all();
    }, [&](const std::string &e) {
        std::lock_guard<std::mutex> lock(m);
        if (error.find(want) == std::string::npos) error = e;
        cv.notify_all();
    });
    {
        std::unique_lock<std::mutex> lock(m);
        cv.wait_for(lock, std::chrono::seconds(5), [&] {
            return packets ? got.size() >= packets : error.find(want) != std::string::npos;
        });
    }
    dev->stop();
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    const std::string lib = argv[1];
    try {
        // no library, half a library: the message names the file and what is missing
        CHECK(listError("/nowhere/libftd3xx.so").find("/nowhere/libftd3xx.so") != std::string::npos);
        CHECK(listError(argv[2]).find("missing FT_Create, FT_ReadPipeEx") != std::string::npos);

        auto devices = listUsb(lib);
        CHECK(devices.size() == 2 && devices[0].serial == "SIM1" && devices[0].description == "RSR200 mock" && !devices[0].busy);
        CHECK(devices[1].serial == "SIM2" && devices[1].busy);
        setenv("MOCK_D3XX", "list", 1); // a failed search is not "no receiver"
        CHECK(listError(lib).find("FT_INSUFFICIENT_RESOURCES") != std::string::npos);
        setenv("MOCK_D3XX", "count", 1);
        CHECK(listUsb(lib).size() == 2);
        unsetenv("MOCK_D3XX");

        std::string err;
        {
            auto dev = openUsb("SIM1", 0, lib);
            CHECK(dev->write({1, 2, 3, 4}, err));
            CHECK(!dev->write({255, 2, 3, 4}, err) && err.find("wrote 3 of 4") != std::string::npos);
        }
        CHECK(openUsb("", 0, lib));
        bool refused = false;
        try { openUsb("SIM9", 0, lib); } catch (const std::exception &e) { refused = std::string(e.what()).find("FT_DEVICE_NOT_FOUND") != std::string::npos; }
        CHECK(refused);

        // 1000 bytes with a timeout, 3096, 4096: two whole packets in the right order
        std::vector<Bytes> p;
        stream(lib, 2, "-", p, err);
        CHECK(p.size() == 2);
        CHECK(std::all_of(p[0].begin(), p[0].begin() + 1000, [](uint8_t v) { return v == 0x11; }));
        CHECK(std::all_of(p[0].begin() + 1000, p[0].end(), [](uint8_t v) { return v == 0x22; }));
        CHECK(std::all_of(p[1].begin(), p[1].end(), [](uint8_t v) { return v == 0x33; }));

        setenv("MOCK_D3XX", "length", 1); // more bytes than the buffer holds: stop, don't read them
        p.clear();
        err.clear();
        stream(lib, 0, "more than asked for", p, err);
        CHECK(p.empty() && err.find("more than asked for") != std::string::npos);
    } catch (const std::exception &e) {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
    std::printf("all tests passed\n");
    return 0;
}
