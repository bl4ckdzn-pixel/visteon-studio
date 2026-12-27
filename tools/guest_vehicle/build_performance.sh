#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
ZIG="$PWD/third_party/rcd330-noname-mods/extracted/zig/zig"
LIB="$(dirname "$(find emulator/rcd330-fw/build/cache -path '*5532-executivo-veiculo-GUEST*/stage/lib/libc.so.6' -print -quit)")"
lab=emulator/performance-pt
mkdir -p "$lab"
out="emulator/variants/5532-performance-nativa-${1:-BR}-QEMU-APENAS.tar"
test -r "$LIB/libc.so.6"
test ! -e "$out"
sh tools/guest_vehicle/check_preview.sh
"$ZIG" cc -target arm-linux-gnueabi -mcpu=arm1176jzf_s -fPIC -O2 -DVST_NATIVE_STYLE -DVST_PRO_VEHICLE -c tools/guest_vehicle/vehicle.c -o "$lab/vehicle.o"
"$ZIG" cc -target arm-linux-gnueabi -mcpu=arm1176jzf_s -shared -nostdlib -Wl,-T,emulator/redux-lab/rel-layout.ld -Wl,-soname,libvstudio_vehicle.so -o "$lab/libvstudio_vehicle.so" "$lab/vehicle.o" "$LIB/libc.so.6" "$LIB/libdl.so.2" "$LIB/libm.so.6" "$LIB/libgcc_s.so.1"
python3 tools/build_guest_vehicle_variant.py emulator/variants/5532-redesign-QEMU-APENAS.tar "$lab" "$out"
