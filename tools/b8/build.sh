#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
ZIG="$PWD/third_party/rcd330-noname-mods/extracted/zig/zig"
LIB="$(dirname "$(find emulator/rcd330-fw/build/cache -path '*5532-executivo-veiculo-GUEST*/stage/lib/libc.so.6' -print -quit)")"
lab=emulator/b8-lab
mkdir -p "$lab"
out="emulator/variants/5532-passat-b8-${1:-BR}-QEMU-APENAS.tar"
test -r "$LIB/libc.so.6"
test ! -e "$out"
bash tools/b8/check.sh
pq=emulator/mib-reference/skin1-images-reference-png
cc tools/b8/oem_dials.c $(pkg-config --cflags --libs libpng) -o "$lab/oem_dials"
"$lab/oem_dials" "$pq/01709.png" "$pq/01764.png" > "$lab/pq_dials.h"
# Keep the base atlas for the web preview and add the native-only resources separately.
mkdir -p "$lab/ui16"
python3 tools/b8/colab/render_ui16.py dist/MIB2-Jetta.html "$lab/ui16/widgets.zip"
python3 - <<'PYTHON'
from pathlib import Path
from tools.b8.colab.startup_assets import embed_instruments
from tools.b8.pack_ui16 import pack
lab = Path('emulator/b8-lab')
json_file = lab/'ui16/art.json'
json_file.write_text(embed_instruments('/* OEM_INSTRUMENTS */{}',Path('.')))
pack(lab/'b8.raw',json_file,'tools/b8/MapaUI16.png',lab/'ui16/b8.raw',lab/'ui_assets.h','dist/MIB2-Jetta.html',lab/'ui16/widgets.zip')
PYTHON
cp "$lab/font.raw" "$lab/ui16/font.raw"
"$ZIG" cc -target arm-linux-gnueabi -mcpu=arm1176jzf_s -fPIC -O2 -DVST_B8 -DVST_PQ_DIALS -I"$lab" -DVST_NATIVE_STYLE -DVST_PRO_VEHICLE -c tools/guest_vehicle/vehicle.c -o "$lab/vehicle.o"
"$ZIG" cc -target arm-linux-gnueabi -mcpu=arm1176jzf_s -shared -nostdlib -Wl,-T,emulator/redux-lab/rel-layout.ld -Wl,-soname,libvstudio_vehicle.so -o "$lab/ui16/libvstudio_vehicle.so" "$lab/vehicle.o" "$LIB/libc.so.6" "$LIB/libdl.so.2" "$LIB/libm.so.6" "$LIB/libgcc_s.so.1"
python3 tools/build_guest_vehicle_variant.py emulator/variants/5532-redesign-QEMU-APENAS.tar "$lab/ui16" "$out" --b8
