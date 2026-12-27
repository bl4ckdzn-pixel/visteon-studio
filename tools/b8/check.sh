#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
lab="$root/emulator/b8-lab"
mkdir -p "$lab/preview"
swift tools/b8/Assets.swift
swift tools/b8/NativeMasks.swift
font="$(find emulator/rcd330-fw/build/cache -path '*5532_VW_PQ_ROW_LS_*/stage/opt/gresfiles/VWThesis MQB Regular.ttf' -print -quit)"
test -r "$font" || { echo "Ausente VWThesis MQB Regular no 5532" >&2; exit 1; }
swift tools/guest_vehicle/font_pro.swift "$lab/font.raw" "$font"
clang -I"$lab" -g -O1 -fsanitize=address,undefined tools/b8/preview.c -o "$lab/check"
cd "$lab"
./check
for i in preview/*.ppm; do sips -s format png "$i" --out "${i%.ppm}.png" >/dev/null;done
echo B8_CHECK_OK
