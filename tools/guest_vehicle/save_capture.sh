#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p "$2"
for frame in "$1"/guest-*.ppm "$1"/pt-*.ppm; do
  test -f "$frame" || continue
  f=$(basename "$frame" .ppm)
  sips -s format png "$frame" --out "$2/$f.png" >/dev/null
done
grep -E 'VST-GUEST|VST-STYLE|VPageManager::ShowPage' "$1/boot.log" > "$2/navigation.log" || true
