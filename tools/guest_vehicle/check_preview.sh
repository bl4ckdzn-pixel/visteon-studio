#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
lab=emulator/performance-pt
mkdir -p "$lab/preview"
if [ ! -s "$lab/font.raw" ] || [ tools/guest_vehicle/font_pro.swift -nt "$lab/font.raw" ]; then
    swift tools/guest_vehicle/font_pro.swift "$lab/font.raw"
fi
clang -O1 -g -fsanitize=undefined,address tools/guest_vehicle/preview.c -o "$lab/check"
"$lab/check" "$lab/font.raw" "$lab/preview"
for idx in 0 1 2 3; do sips -s format png "$lab/preview/preview-$idx.ppm" --out "$lab/preview/preview-$idx.png" >/dev/null; done
