#!/bin/sh
# Build a renderer archive and its public headers. The host supplies the
# display and input callbacks and links libc, libm, zlib and Expat.
set -eu
# For this soft-float ABI target zig turns vfp2 off and forbids vectors in plain code. NEON is then dropped without a word.
neon="-Xclang -target-feature -Xclang +vfp2 -Xclang -target-feature -Xclang +neon -mimplicit-float"
if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "Usage: VST_UI23_LAB=assets $0 NEW_OUTPUT_DIRECTORY" >&2
    exit 2
fi
case "$1" in
    /*) out=$1 ;;
    *) out=$PWD/$1 ;;
esac
if [ -e "$out" ] || [ -L "$out" ]; then
    echo "Output already exists: $out" >&2
    exit 1
fi
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
repo=$(CDPATH= cd "$here/../.." && pwd)
lab=${VST_UI23_LAB:?Set VST_UI23_LAB to the generated UI23.1 asset directory}
lab=$(CDPATH= cd "$lab" && pwd)
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
tmp=$(mktemp -d "$(dirname "$out")/.portable23.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

nice -n 17 python3 -B "$here/embed23.py" "$lab" "$tmp/ui23_resources.h"
nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon \
    -mfloat-abi=softfp -std=gnu11 -O3 -g0 -fPIC -ffunction-sections -fdata-sections \
    -I"$tmp" -I"$lab" -I"$repo/emulator/b8-lab" -DVST_PQ_DIALS -DVST_UI21 \
    -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY -DVST_EMBEDDED23 \
    -c "$here/surface23.c" -o "$tmp/surface23.o"

mkdir "$tmp/UI23"
archive="$tmp/UI23/libui23.a"
nice -n 17 "$zig" ar rcsD "$archive" "$tmp/surface23.o"
[ "$("$zig" ar t "$archive")" = surface23.o ]
cp "$here/surface23.h" "$here/climate23_types.h" "$here/command23.h" "$tmp/UI23/"
python3 -B - "$tmp/surface23.o" <<'PY'
import os, re, subprocess, sys

obj = sys.argv[1]
with open(obj, 'rb') as stream:
    header = stream.read(52)
flags = int.from_bytes(header[36:40], 'little')
if (header[:6] != b'\x7fELF\x01\x01' or header[16:20] != b'\x01\0\x28\0'
        or flags >> 24 != 5 or flags & 0x400):
    raise SystemExit("Expected an ARM32 EABI5 relocatable object without hard-float ABI")

table = subprocess.check_output([os.environ.get("OBJDUMP", "objdump"), "-t", obj],
                                text=True, env={**os.environ, "LC_ALL": "C"})
imports = {line.split()[-1] for line in table.splitlines() if "*UND*" in line}
allowed = set("""
    bcmp memchr memcmp memcpy memmove memset mmap munmap snprintf strchr strcmp
    strlen strspn strcpy malloc free fprintf stderr lround atan2 cos fmax fmin fmod hypot round sin sqrt uncompress
    XML_Parse XML_ParserCreate XML_ParserFree XML_SetCharacterDataHandler
    XML_SetElementHandler XML_SetUserData
""".split())
unexpected = {name for name in imports - allowed if not name.startswith("__aeabi_")}
if unexpected or "uncompress" not in imports:
    raise SystemExit(f"Unexpected UI23 imports or missing zlib: {sorted(unexpected)}")
exports = set(re.findall(r"^\S+\s+g\s+F\s+\S+\s+\S+\s+(\S+)$", table, re.M))
required = {"ui23_preload", "ui23_use_primary_menu", "ui23_start", "ui23_stop",
            "ui23_draw_granted", "ui23_touch", "ui23_input_report", "ui23_indicate",
            "ui23_update_state", "ui23_take_order", "ui23_preferences", "ui23_restore_preferences"}
if not required <= exports or any(not name.startswith("ui23_") for name in exports):
    raise SystemExit(f"Unexpected UI23 exports: {sorted(exports)}")
print(f"ARM EABI5: {len(exports)} renderer functions, {len(imports)} verified imports")
PY
# Publish only after all checks pass. mkdir also rejects concurrent writers.
mkdir "$out"
mv "$tmp/UI23" "$out/UI23"
printf '%s\n' "$out/UI23/libui23.a"
