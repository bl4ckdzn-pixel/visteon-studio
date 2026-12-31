#!/bin/sh
# Builds the mirroring receiver for the radio on Linux x86-64 (used on Colab).
# Needs git, make, perl, python3 and zig 0.13 (or the ziglang 0.13.0 package).
# Usage: build.sh WORK OUTPUT. WORK keeps the libraries between runs.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
work=${1:-work}; out=${2:-tela23}
mkdir -p "$work"; D=$(cd "$work" && pwd)
Z=$(command -v zig || echo "python3 -m ziglang")
# zig's glibc stub gives stdout, stderr and environ one address. Objects built apart
# with -fPIC avoid the copies that would merge them; the end of this script checks it.
T="-target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 -fPIC"
printf '#!/bin/sh\nexec %s cc %s "$@"\n' "$Z" "$T" > "$D/cc23"
printf '#!/bin/sh\nexec %s ar "$@"\n' "$Z" > "$D/ar23"
printf '#!/bin/sh\nexec %s ranlib "$@"\n' "$Z" > "$D/ranlib23"
chmod +x "$D/cc23" "$D/ar23" "$D/ranlib23"
get() { [ -d "$D/$3" ] || git clone -q --depth 1 -b "$2" "$1" "$D/$3"; }
get https://github.com/openssl/openssl openssl-3.0.15 openssl
get https://github.com/FFmpeg/FFmpeg n7.1 ffmpeg
get https://github.com/libimobiledevice/libplist 2.6.0 libplist
get https://github.com/FDH2/UxPlay v1.73.7 UxPlay
[ "$(git -C "$D/UxPlay" rev-parse HEAD)" = df67c212a433cf6dda3676dd40c097900d24e645 ]
[ "$(git -C "$D/libplist" rev-parse HEAD)" = 2117b8fdb6b4096455bd2041a63e59a028120136 ]
if [ ! -f "$D/pre/lib/libcrypto.a" ]; then (
    cd "$D/openssl"
    # Kernel 3.0 and glibc 2.13 have neither getrandom nor getentropy.
    CC="$D/cc23" AR="$D/ar23" RANLIB="$D/ranlib23" ./Configure linux-armv4 no-shared no-tests no-dso \
        no-engine no-ui-console no-async no-legacy --with-rand-seed=devrandom --prefix="$D/pre" --libdir=lib
    make -j4 build_libs; make install_dev
); fi
if [ ! -f "$D/pre/lib/libavcodec.a" ]; then (
    cd "$D/ffmpeg"
    ./configure --prefix="$D/pre" --enable-cross-compile --target-os=linux --arch=arm --cc="$D/cc23" \
        --ar="$D/ar23" --ranlib="$D/ranlib23" --nm=nm --disable-everything --disable-programs --disable-doc \
        --disable-autodetect --disable-network --disable-avformat --disable-avfilter --disable-avdevice \
        --disable-swscale --disable-swresample --disable-postproc --enable-decoder=aac \
        --enable-decoder=aac_fixed --disable-asm --enable-static --enable-pic --disable-debug
    # The test finds the function, but zig carries no <sys/sysctl.h>.
    sed -i 's/^#define HAVE_SYSCTL 1/#define HAVE_SYSCTL 0/' config.h
    make -j4; make install
); fi
rm -rf "$D/obj"; mkdir -p "$D/obj"
F="-O2 -g0 -w -std=gnu11 -ffunction-sections -fdata-sections -DPLIST_210 -I$here/names -I$D/pre/include"
F="$F -I$D/UxPlay/lib -I$D/UxPlay/lib/playfair -I$D/UxPlay/lib/llhttp"
P="$D/libplist"
for f in "$P"/src/*.c "$P"/libcnary/node.c "$P"/libcnary/node_list.c; do
    "$D/cc23" $F -DPACKAGE_VERSION='"2.6.0"' -DHAVE_STRNDUP -DHAVE_GMTIME_R -DHAVE_TIMEGM -DHAVE_TM_TM_GMTOFF -DHAVE_TM_TM_ZONE \
        -I"$P/include" -I"$P/libcnary/include" -I"$P/src" -c "$f" -o "$D/obj/pl_$(basename "$f").o"
done
F="$F -I$P/include"
for f in "$D"/UxPlay/lib/*.c "$D"/UxPlay/lib/playfair/*.c "$D"/UxPlay/lib/llhttp/*.c; do
    "$D/cc23" $F -c "$f" -o "$D/obj/ux_$(basename "$(dirname "$f")")_$(basename "$f").o"
done
"$D/cc23" $F -Wall -c "$here/tela23.c" -o "$D/obj/tela23.o"
"$D/cc23" $F -c "$here/stat23.c" -o "$D/obj/stat23.o"
"$D/cc23" "$D"/obj/*.o -L"$D/pre/lib" -Wl,--gc-sections -Wl,-s -rdynamic \
    -lavcodec -lavutil -lcrypto -ldl -lpthread -lm -lrt -o "$out"
python3 - "$out" <<'P'
import re,sys
d=open(sys.argv[1],'rb').read()
v={tuple(map(int,x.split(b'.'))) for x in re.findall(rb'GLIBC_(\d+(?:\.\d+)+)',d)}
assert v and max(v)<=(2,13),max(v)
P
if readelf -rW "$out" | grep R_ARM_COPY; then echo "glibc variables merged" >&2; exit 1; fi
sha256sum "$out"
