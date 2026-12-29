#!/bin/sh
# Cross-compile the read-only UI23.1 companion for the local 5532 LS bench.
# VST_UI23_LAB contains the generated headers, VST_5532_STAGE the OEM libraries.
set -eu
fail() { printf '%s\n' "$1" >&2; exit 1; }
[ "$#" -eq 1 ] && [ -n "$1" ] || fail "Uso: $0 caminho/jetta23-vmf"
out=$1
[ ! -e "$out" ] && [ ! -L "$out" ] || fail "Saída já existente: $out"

here=$(CDPATH= cd "$(dirname "$0")" && pwd)
repo=$(CDPATH= cd "$here/../.." && pwd)
lab=${VST_UI23_LAB:-"$repo/emulator/b8-lab/ui23"}
stage=${VST_5532_STAGE:-"$repo/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage"}
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
[ -x "$zig" ] || fail "Zig local ausente: $zig"
for header in ui_assets.h media22_assets.h pq_dials.h; do
    [ -r "$lab/$header" ] || fail "Verifique VST_UI23_LAB. Falta $lab/$header"
done
# The generator appends several revisions. Only the last definition applies.
size=$(awk '$1=="#define" && $2=="B8_BYTES" {n=$3} END {print n}' "$lab/ui_assets.h")
[ "$size" = 107446686 ] || fail "VST_UI23_LAB precisa apontar para a UI23.1 com B8_BYTES 107446686."
for file in opt/stdplus.ini opt/lib/libvmf_client.so usr/lib/libz.so.1.2.5; do
    [ -r "$stage/$file" ] || fail "Verifique VST_5532_STAGE. Falta $stage/$file"
done
grep -Eq '^CUSTM_PQ=5532[[:space:]]*$' "$stage/opt/stdplus.ini" &&
    grep -Eq '^PACK_TYPE=VW_PQ_PSS[[:space:]]*$' "$stage/opt/stdplus.ini" ||
    fail "VST_5532_STAGE precisa apontar para a referência 5532 LS."

tmp=$(mktemp -d "$(dirname "$out")/.jetta23.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
extra=""
if [ "${VST_ARM23_DISPLAY:-0}" = 1 ]; then extra="-DVST_ARM23_DISPLAY"; fi
nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 \
    -mfloat-abi=soft -O2 -g0 -Wl,-s -I"$lab" -I"$repo/emulator/b8-lab" \
    -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY $extra \
    "$here/main.c" -o "$tmp/jetta23-vmf" -L"$stage/opt/lib" -lvmf_client \
    "$stage/usr/lib/libz.so.1.2.5" -lpthread -lm -lrt

# Publish only the validated ARM32 executable. Never overwrite a previous build.
python3 -B - "$here" "$tmp/jetta23-vmf" "$out" <<'PY'
import hashlib
from pathlib import Path
import sys

sys.path.insert(0, sys.argv[1])
import prepare23

binary, out = map(Path, sys.argv[2:])
data = prepare23.listener(binary)
out.hardlink_to(binary)
print(hashlib.sha256(data).hexdigest(), out)
PY
