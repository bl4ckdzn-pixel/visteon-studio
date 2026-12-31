#!/bin/sh
# ARM display client for the private QEMU environment only.
set -eu
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
repo=$(CDPATH= cd "$here/../.." && pwd)
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
out=${VST_DISPLAY23_OUT:-"$repo/emulator/rcd330-fw/build/arm_gl"}
mkdir -p "$out"
tmp=$(mktemp -d "$out/.qemu23.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 -mfloat-abi=soft \
    -DVST_ARM23_DISPLAY -O2 -g0 -Wall -Wextra -Werror -Wl,-s -o "$tmp/display" "$here/display_arm23.c" -lrt
mv "$tmp/display" "$out/arm23-display"
