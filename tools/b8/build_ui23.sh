#!/bin/sh
# Use only the local 5532 resources and the QEMU base. No vehicle update output.
set -eu
cd "$(dirname "$0")/../.."
lab="${VST_UI23_LAB:-$PWD/emulator/b8-lab/ui23}"
zig="${ZIG:-third_party/rcd330-noname-mods/extracted/zig/zig}"
base=emulator/variants/5532-redesign-QEMU-APENAS.tar
out=emulator/variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar
case "${1:-}" in
    --check) ;;
    '') if test -e "$out"; then echo "Imagem existente preservada. Use --check ou arquive $out antes de recompilar." >&2; exit 1; fi ;;
    *) echo "Uso: $0 [--check]" >&2; exit 2 ;;
esac
for file in arm.raw pq_dials.h ui_assets.h; do
    test -r "$lab/$file" || { echo "Recurso local ausente: $lab/$file" >&2; exit 1; }
done
swift tools/b8/DiscoverArt.swift "$lab"
python3 tools/media_5532.py "$lab"
swift tools/guest_vehicle/font_pro.swift "$lab/font.raw" "$lab/VWThesis MQB Regular.ttf" --discover
check_only="${1:-}"
set -- -I"$lab" -Iemulator/b8-lab -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 -DVST_UI23
cc -O0 -Wno-unused-function "$@" tools/b8/preview23.c -o "$lab/check"
(cd "$lab" && ./check)
if test "$check_only" = --check; then exit 0; fi
"$zig" cc "$@" -target arm-linux-musleabi -static -mcpu=arm1176jzf_s -O2 -s \
    -DVST_B8 -DVST_NATIVE_STYLE -DVST_PRO_VEHICLE tools/guest_vehicle/jetta_qemu.c -lm -o "$lab/jetta23"
python3 tools/build_jetta_display.py "$base" "$lab" "$out"
