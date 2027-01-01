#!/bin/bash
# Builds the complete UI23 program (ui23.arm) in two parts.
#   build_hmi23.sh pack WORK    source bundle and remote script for a Linux machine (Google Colab)
#   build_hmi23.sh link WORK    links WORK/hmi_objects.tgz on this Mac with the tables of the owner's 5532 LS
# Only public sources and this repository go in the bundle. The firmware, the tables made from it and the data of
# the radio stay on this Mac. Between the two parts:
#   colab new -s hmi; colab upload -s hmi WORK/src.tgz /content/src.tgz; colab exec -s hmi -f WORK/run.py
#   colab download -s hmi /content/hmi_objects.tgz WORK/hmi_objects.tgz
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
step=${1:?pack or link}
mkdir -p "${2:?work folder}"
work=$(cd "$2" && pwd)
hmi=$repo/third_party/rcd330-fw-3b3e3d43/src/hmi
zig=$repo/third_party/rcd330-noname-mods/extracted/zig/zig
lab=${VST_UI23_LAB:-$repo/.build/arte-ui23/pack/lab}
stage=${VST_STAGE:-$repo/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage}
cd "$repo"

if [ "$step" = pack ]; then
    rm -rf "$work/prepared" "$work/up"
    python3 -B "$here/prepare_scene.py" "$hmi" "$work/prepared" --objects-only
    mkdir -p "$work/up/rcd/tools" "$work/up/rcd/src" "$work/up/rcd/jetta_bridge/main"
    cp -R "$work/prepared" "$work/up/rcd/src/hmi"
    cp -R "$repo/tools/jetta_live" "$work/up/rcd/jetta_live"
    rm -rf "$work/up/rcd/jetta_live/evidence"
    cp "$repo"/tools/jetta_bridge/main/*.h "$work/up/rcd/jetta_bridge/main/"
    # The functions that fetch the pinned public headers and build moc come from the reference project itself.
    upstream=$work/build_hmi.sh
    [ -s "$upstream" ] || curl -fsSL -o "$upstream" \
        https://raw.githubusercontent.com/dmaniaa/rcd330-fw/3b3e3d4362e1bc050787db4ed559ff75a8f7787f/tools/build_hmi.sh
    {
        sed -n '1,/^FORCE=0/p' "$upstream"
        sed -n '/^# Scratch dirs created/,/^\[\[ \$NO_ASSETS/p' "$upstream" | sed '$d'
        cat <<'EOF'
python3 - <<'PY'
import json, urllib.request, hashlib
e = json.load(urllib.request.urlopen("https://ziglang.org/download/index.json"))["0.17.1"]["x86_64-linux"]
data = urllib.request.urlopen(e["tarball"]).read()
assert hashlib.sha256(data).hexdigest() == e["shasum"], "zig sha mismatch"
open("/tmp/zig.tar.xz", "wb").write(data)
PY
mkdir -p /opt/zig && tar -xJf /tmp/zig.tar.xz -C /opt/zig --strip-components=1
export PATH=/opt/zig:$PATH
command -v ninja >/dev/null || pip -q install ninja
pip -q install 'cmake>=3.20,<4'
hash -r
EMPTY_SYSROOT="$OUT_DIR/empty-sysroot"
mkdir -p "$THIRD_PARTY_DIR" "$GEN_DIR" "$EMPTY_SYSROOT"
fetch_gcc46_headers
fetch_qt474_headers
fetch_freetype248_headers
build_host_moc
cmake -S "$SRC_DIR" -B "$CMAKE_BUILD_DIR" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$SRC_DIR/cmake/zig-armv7-toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DRCD330_SYSROOT="$EMPTY_SYSROOT" \
    -DRCD330_GCC46_DIR="$THIRD_PARTY_DIR/gcc46" \
    -DRCD330_QT474_DIR="$THIRD_PARTY_DIR/qt474" \
    -DRCD330_FT248_DIR="$THIRD_PARTY_DIR/freetype248" \
    -DRCD330_MOC_EXECUTABLE="$OUT_DIR/host-tools/moc" \
    -DRCD330_GEN_DIR="$GEN_DIR" \
    -DUI23_SOURCE_DIR="$ROOT_DIR/jetta_live/igdt_source"
cmake --build "$CMAKE_BUILD_DIR" --target hmi -j "$(nproc)"
cd "$CMAKE_BUILD_DIR/CMakeFiles" && tar -czf /content/hmi_objects.tgz hmi.dir
EOF
    } > "$work/up/rcd/tools/colab_hmi.sh"
    bash -n "$work/up/rcd/tools/colab_hmi.sh"
    if find "$work/up" -size +2M | grep .; then echo "Unexpected large file in the bundle" >&2; exit 1; fi
    (cd "$work/up" && COPYFILE_DISABLE=1 tar czf ../src.tgz rcd)
    cat > "$work/run.py" <<'EOF'
import subprocess
open('/content/c.sh', 'w').write('''cd /content; rm -rf rcd hmi_objects.tgz
tar --warning=no-unknown-keyword -xzf src.tgz
(bash rcd/tools/colab_hmi.sh; echo EXIT=$?) > build.log 2>&1
''')
subprocess.Popen("nohup bash /content/c.sh >/dev/null 2>&1", shell=True, start_new_session=True)
print("started")
EOF
    ls -la "$work/src.tgz"
elif [ "$step" = link ]; then
    rm -rf "$work/objects" "$work/tables" "$work/ui23" "$work/ui23.arm"
    mkdir -p "$work/objects" "$work/tables" "$work/ui23"
    tar -xzf "$work/hmi_objects.tgz" -C "$work/objects"
    [ "$(shasum -a 256 "$stage/opt/hmi" | cut -c1-64)" = 44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2 ]
    python3 -B "$hmi/tools/gen_igdt_tables.py" --hmi "$stage/opt/hmi" --out "$work/tables/igdt_tables_vw.cpp" > /dev/null
    python3 -B "$hmi/tools/gen_strings.py" --hmi "$stage/opt/hmi" --out "$work/tables/strings_vw.cpp" > /dev/null
    for t in igdt_tables_vw strings_vw; do
        nice "$zig" cc -x c++ -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon -mfloat-abi=softfp -nostdinc++ -std=c++98 \
            -O2 -g0 -fno-exceptions -fno-rtti -I"$hmi" -c "$work/tables/$t.cpp" -o "$work/tables/$t.o"
    done
    python3 -B tools/jetta_live/embed23.py "$lab" "$work/ui23_resources.h"
    # For this soft-float ABI zig drops NEON without a word unless it is switched on again.
    jobs=
    for f in surface23 link23 launcher23 native23 igdt23 texture23; do
        nice "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon -Xclang -target-feature -Xclang +vfp2 \
            -Xclang -target-feature -Xclang +neon -mimplicit-float -mfloat-abi=softfp -std=gnu11 -O3 -g0 -fPIC \
            -ffunction-sections -fdata-sections -I"$work" -I"$lab" -I emulator/b8-lab -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 \
            -DVST_UI23 -DVST_TELEMETRY -DVST_EMBEDDED23 -c "tools/jetta_live/$f.c" -o "$work/ui23/$f.o" &
        jobs="$jobs $!"
    done
    for j in $jobs; do wait "$j"; done
    nice python3 -B "$here/link_bench.py" "$work/objects/hmi.dir" --prepared "$work/prepared" --stage "$stage" \
        --tables "$work/tables" --static-dir "$work/ui23" --zig "$zig" --output "$work/ui23.arm"
    shasum -a 256 "$work/ui23.arm"
else
    echo "pack or link" >&2; exit 2
fi
