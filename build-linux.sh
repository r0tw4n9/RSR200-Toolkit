#!/bin/sh
# Builds rsr200_server, RSR200 Control and the SoapySDR driver on Linux (and macOS) and runs the tests.
#
#   ./build-linux.sh                  builds into build/
#   sudo ./build-linux.sh --install   Linux: also installs to /usr/local, with the udev rule
#
# Linux:  sudo apt install cmake g++ git libgtk-3-dev libwebkit2gtk-4.1-dev libsoapysdr-dev
# FTDI's library for USB (libftd3xx.so) is loaded at run time and not needed for building.
#
# SPDX-License-Identifier: GPL-3.0-or-later
set -e
here=$(cd "$(dirname "$0")" && pwd)
build="$here/build"
jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)
cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release -DRSR200_BUILD_TESTS=ON
cmake --build "$build" -j"$jobs"
ctest --test-dir "$build" --output-on-failure --timeout 300 -j2
if [ "$1" = --install ]; then
    if [ "$(uname)" = Darwin ]; then echo "Installing is for Linux only; the programs are in $build/apps."; exit 1; fi
    cmake --install "$build" --prefix /usr/local
    install -m 644 "$here/apps/rsr200_server/60-rsr200.rules" /etc/udev/rules.d/60-rsr200.rules
    udevadm control --reload-rules 2>/dev/null || true
    echo "Installed to /usr/local; replug the RSR200."
    if ! ldconfig -p 2>/dev/null | grep -q libftd3xx.so; then
        echo "For the RSR200 on USB still needed: libftd3xx.so from FTDI's D3XX for Linux in /usr/local/lib (then: sudo ldconfig)."
    fi
fi
