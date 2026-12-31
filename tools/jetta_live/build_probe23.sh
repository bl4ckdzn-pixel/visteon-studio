#!/bin/sh
# Cross-compile the read-only Klima/BAP probe (klima_probe23.c) for the 5532
# unit. Read-only: one ordinary VMF subscription, no writes, no page grant, no
# CAN transmit. Never writes a head-unit update and never touches the central.
#   VST_UI23_LAB=... VST_5532_STAGE=... build_probe23.sh out/klima-probe
set -eu
fail() { printf '%s\n' "$1" >&2; exit 1; }
[ "$#" -eq 1 ] && [ -n "$1" ] || fail "Uso: $0 caminho/klima-probe"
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
for file in opt/stdplus.ini opt/lib/libvmf_client.so; do
    [ -r "$stage/$file" ] || fail "Verifique VST_5532_STAGE. Falta $stage/$file"
done
grep -Eq '^CUSTM_PQ=5532[[:space:]]*$' "$stage/opt/stdplus.ini" &&
    grep -Eq '^PACK_TYPE=VW_PQ_PSS[[:space:]]*$' "$stage/opt/stdplus.ini" ||
    fail "VST_5532_STAGE precisa apontar para a referência 5532 LS."

tmp=$(mktemp -d "$(dirname "$out")/.probe.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 \
    -mfloat-abi=soft -O2 -g0 -Wl,-s -I"$lab" -I"$repo/emulator/b8-lab" \
    -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY \
    "$here/klima_probe23.c" -o "$tmp/klima-probe" -L"$stage/opt/lib" -lvmf_client \
    -lpthread -lm -lrt
mv "$tmp/klima-probe" "$out"
printf 'Pronto: %s (ARM32, read-only). Copie para a unidade e rode alongside os serviços.\n' "$out"
