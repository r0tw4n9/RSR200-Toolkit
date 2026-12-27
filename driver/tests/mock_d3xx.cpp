// A pretend FTDI D3XX library for Linux and macOS: two receivers, reads that are cut in
// the middle of a packet, one of them by a timeout. MOCK_D3XX in the environment makes it
// misbehave: "list" cannot list, "count" and "length" name more than was asked for.
// Written without our own header, so the test compares two descriptions of the interface.
//
// By matthart, from a fork of this project's forerunner
// (https://github.com/matthart/RSR200-Toolkit, commit f88fd50), extended; see docs/origins.md.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <thread>

extern "C" uint32_t FT_Close(void *) { return 0; }

#ifndef MOCK_INCOMPLETE // with it, a library that lacks the rest

struct Node {
    uint32_t flags, type, id, loc;
    char serial[16], description[32];
    void *handle;
};

static std::atomic<unsigned> reads{0};
static int handle;

static bool mode(const char *name)
{
    const char *m = std::getenv("MOCK_D3XX");
    return m && std::strcmp(m, name) == 0;
}

extern "C" {

uint32_t FT_Create(void *arg, uint32_t flags, void **out)
{
    if ((flags == 1 && std::strcmp(static_cast<const char *>(arg), "SIM1") == 0) || (flags == 16 && !arg)) {
        reads = 0;
        *out = &handle;
        return 0;
    }
    return 2; // FT_DEVICE_NOT_FOUND
}

uint32_t FT_AbortPipe(void *, uint8_t) { return 0; }

uint32_t FT_CreateDeviceInfoList(uint32_t *n)
{
    *n = mode("list") ? 0 : 2;
    return mode("list") ? 5 : 0; // FT_INSUFFICIENT_RESOURCES
}

uint32_t FT_GetDeviceInfoList(Node *nodes, uint32_t *n)
{
    if (*n != 2) return 6;
    nodes[0] = {0, 0, 0, 0, "SIM1", "RSR200 mock", nullptr};
    nodes[1] = {1, 0, 0, 0, "SIM2", "Second mock", nullptr};
    if (mode("count")) *n = 1000;
    return 0;
}

uint32_t FT_ReadPipeEx(void *h, uint8_t fifo, uint8_t *buf, uint32_t len, uint32_t *done, uint32_t timeout)
{
    *done = 0;
    if (h != &handle || fifo != 0 || timeout != 1000 || len < 4096) return 6;
    if (mode("length")) { *done = len + 1; return 0; }
    switch (reads++) {
    case 0: *done = 1000; std::memset(buf, 0x11, *done); return 19; // FT_TIMEOUT with data
    case 1: *done = 3096; std::memset(buf, 0x22, *done); return 0;
    case 2: *done = 4096; std::memset(buf, 0x33, *done); return 0;
    default: std::this_thread::sleep_for(std::chrono::milliseconds(15)); return 19;
    }
}

uint32_t FT_WritePipeEx(void *h, uint8_t fifo, uint8_t *buf, uint32_t len, uint32_t *done, uint32_t timeout)
{
    if (h != &handle || fifo != 0 || timeout != 1000 || !len) return 6;
    *done = buf[0] == 0xFF ? len - 1 : len; // 0xFF: one byte is lost
    return 0;
}

} // extern "C"
#endif
