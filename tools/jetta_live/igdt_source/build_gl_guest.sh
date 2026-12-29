#!/bin/sh
# Build the emulator-only renderer in a fresh directory. No writes to the
# image, the stage, the checkout of the reference shim or the device.
set -eu
home=$(CDPATH= cd "$(dirname "$0")"; pwd)
repo=$(CDPATH= cd "$home/../../.."; pwd)
out=${1:?pass a new output directory outside the stage}
STAGE=${VST_5532_STAGE:-"$repo/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage"}
ZIG=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
src="$repo/emulator/rcd330-fw/tools/arm_gl/gl_fb_shim.c"
test "$("$ZIG" version)" = "0.17.1"
test "$(shasum -a 256 "$src" | cut -c1-64)" = "21b9920f48700a6034e8018e1df99d9fa02ff1537a2d49fe7403c49b783cb09e"
python3 -B - "$out" "$STAGE" <<'PY'
from pathlib import Path
import sys
dst, stage = [Path(p).resolve() for p in sys.argv[1:]]
if dst.is_relative_to(stage):
    raise SystemExit("Use a fresh directory outside the stage")
dst.mkdir(mode=0o700)
PY
cd "$out"
cp "$src" gl_fb_shim.c
patch -s gl_fb_shim.c < "$home/qemu_gles.patch"
test "$(shasum -a 256 gl_fb_shim.c | cut -c1-64)" = "4da529297707e6c816ebb74f6535872937318748fe3f61e159ca242d3131c208"
nice -n 17 "${CC:-cc}" -O1 -g0 -I. -I"$home/.." "$home/test_texture_lifetime.c" "$home/../texture23.c" -o test_texture_lifetime -lm
nice -n 17 ./test_texture_lifetime
export ZIG_LOCAL_CACHE_DIR="$(pwd)/zig-local" ZIG_GLOBAL_CACHE_DIR="$(pwd)/zig-global"
export TMPDIR="$(pwd)/tmp"
mkdir -p "$TMPDIR" bin
lib=$(dirname "$ZIG")/lib
nice -n 17 "$ZIG" clang -target armv7a-linux-gnueabi -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp \
    -O3 -g0 -ftree-vectorize -ffast-math -ffunction-sections -fdata-sections -fPIC \
    -DNDEBUG -D__GLIBC_MINOR__=13 -U_TIME_BITS -U_FILE_OFFSET_BITS \
    -isystem "$lib/include" -isystem "$lib/libc/include/arm-linux-gnu" \
    -isystem "$lib/libc/include/generic-glibc" -isystem "$lib/libc/include/arm-linux-any" \
    -isystem "$lib/libc/include/any-linux-any" -c gl_fb_shim.c -o gl_fb_shim.arm.o
nice -n 17 "$ZIG" ld.lld -m armelf_linux_eabi --threads=1 -shared --gc-sections --hash-style=both -s -z now -z defs \
    -soname libEGL.so.1 -o bin/libEGL.so.1 gl_fb_shim.arm.o "$STAGE/lib/libc.so.6" "$STAGE/lib/libgcc_s.so.1"
ln -sfn libEGL.so.1 bin/libGLESv2.so.2
