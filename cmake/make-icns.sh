#!/bin/sh
# make-icns.sh <in.ico> <out.icns>: the program icon for macOS. Runs on macOS only.
set -e
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/i.iconset" "$(dirname "$2")"
sips -s format png "$1" --out "$tmp/full.png" >/dev/null
for s in 16 32 128 256; do
    sips -z $s $s "$tmp/full.png" --out "$tmp/i.iconset/icon_${s}x${s}.png" >/dev/null
done
iconutil -c icns "$tmp/i.iconset" -o "$2"
