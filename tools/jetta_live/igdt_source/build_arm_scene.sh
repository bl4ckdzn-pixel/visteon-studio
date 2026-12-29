#!/bin/sh
# RAM-only owner probe for QEMU. Inputs are a prepared public hmi tree,
# an output directory with gl_probe.c, a read-only stage and both ARM modules.
# No firmware files or upstream sources are written by this script.
set -eu
if [ "$#" -ne 4 ]; then
    echo "usage: $0 prepared-hmi output-dir stage libui23-dir" >&2
    exit 2
fi
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
repo=$(CDPATH= cd "$here/../../.." && pwd)
src=$(CDPATH= cd "$1" && pwd)
out=$(CDPATH= cd "$2" && pwd)
stage=$(CDPATH= cd "$3" && pwd)
stack=$(CDPATH= cd "$4" && pwd)
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
zig=$(realpath "$(command -v "$zig")")
abort_src="${zig%/*}/lib/libcxx/src/verbose_abort.cpp"
runtime="$stage/lib/libstdc++.so.6.0.16"
for file in "$out/gl_probe.c" "$out/igdt_tables_vw.cpp" "$stack/libui23.so" "$stack/libui23page.so" "$runtime" "$abort_src"; do
    if [ ! -f "$file" ]; then
        echo "Missing ARM probe input: $file" >&2
        exit 1
    fi
done

work=$(mktemp -d "$out/igdt-arm.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
cd "$work"
# Reuse the same translation units and test doubles as the host probe.
# Keep native and cross objects separate, even when sharing output-dir.
cat > compiler <<'DRIVER'
#!/bin/sh
case "${0##*/}" in
    ar) exec nice -n 17 "$zig" ar "$@" ;;
    cxx) set -- c++ -fno-exceptions "$@" ;;
    cc) set -- cc "$@" ;;
    *) exit 2 ;;
esac
exec nice -n 17 "$zig" "$@" -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 \
    -mfloat-abi=soft -g0 -O1 -ffunction-sections -fdata-sections
DRIVER
chmod +x compiler
for driver in cc cxx ar; do ln -s compiler "$driver"; done
CXX="$work/cxx"
AR="$work/ar"
export CXX AR zig
sh "$here/build_wrapper_probe.sh" "$src" "$work"
sh "$here/build_scene_probe.sh" "$src" "$work"
# The ARM tests load the exact page shared object verified against the LS
# driver. Only the disposable guest uses this in-memory graphics backend.
./cc -std=gnu11 -fPIC -shared -Wl,-z,defs -Wl,-soname,libGLESv2.so.2 \
    -Wl,-T,"$here/../surface23.ld" "$out/gl_probe.c" -lm -o libGLESv2.so.2
./cxx -std=c++98 -I"$src" -c "$src/service/vmf/vmf_frame.cpp" -o vmf_frame.o
for unit in test_scene ui23_owner ui23_scene test_scene_tables; do
    ./cxx -std=c++98 -UNDEBUG -DUI23_SCENE_PROBE -DUI23_TEST_SOURCE_OWNER \
        -DUI23_TEST_SOURCE_VMF \
        -I"$work/wrapper_include" -I"$here" -I"$here/.." -I"$src" \
        -c "$here/$unit.cpp"
done

# Keep the stock dispatch tables distinct from the flat-color owner fixture.
./cxx -std=c++98 -Dg_igdtTablesVw=g_ui23LsTouchTables -I"$src" \
    -c "$out/igdt_tables_vw.cpp" -o ls_tables.o
./cxx -std=c++98 -Dg_igdtTablesVw=g_ui23LsTouchTables -DUI23_LS_TOUCH_PROBE -UNDEBUG \
    -I"$src" -I"$here" -I"$here/.." -c "$here/test_park_touch.cpp" -o ls_touch.o

# Zig 0.17.1 libc++ headers use external instantiations for std::string.
# Build only the operations used by igdt_ovg and Zig's own abort helper.
# The stage provides the C++ ABI (allocation, RTTI), never STL objects.
cat > string98.cpp <<'INSTANTIATE'
#include <string>
typedef std::string::size_type sz;
template void std::string::__grow_by(sz,sz,sz,sz,sz,sz);
template void std::string::__grow_by_and_replace(sz,sz,sz,sz,sz,sz,const char*);
template std::string& std::string::append(const char*,sz);
template std::string& std::string::assign(const char*);
template void std::string::push_back(char);
template std::string& std::string::append(const char*);
INSTANTIATE
./cxx -std=c++98 -c string98.cpp
./cxx -std=c++17 -c "$abort_src"
# Make the VMF test transport in the executable visible to libui23.so.
./cc -Wl,--export-dynamic -Wl,--gc-sections test_scene.o ui23_owner.o \
    ui23_scene.o vmf_frame.o test_scene_tables.o ls_tables.o ls_touch.o \
    libigdt_wrapper_probe.a libigdt_probe.a string98.o verbose_abort.o \
    -L"$stack" -lui23page -lui23 ./libGLESv2.so.2 "$runtime" -lm -ldl -lpthread -o owner.arm
mv owner.arm "$out/owner.arm"

# Run each page-stack scenario in a fresh process using the LS tables.
./cxx -std=c++98 -I"$src" -c "$out/igdt_tables_vw.cpp" -o ls_real.o
./cxx -std=c++98 -UNDEBUG -DUI23_SCENE_PROBE -DUI23_TEST_PAGE_STACK \
    -DUI23_TEST_SOURCE_VMF \
    -I"$work/wrapper_include" -I"$here" -I"$here/.." -I"$src" -I"$out" \
    -c "$here/test_scene.cpp" -o stack_test.o
./cc -Wl,--export-dynamic -Wl,--gc-sections stack_test.o ui23_owner.o \
    ui23_scene.o vmf_frame.o ls_real.o libigdt_wrapper_probe.a libigdt_probe.a string98.o verbose_abort.o \
    -L"$stack" -lui23page -lui23 ./libGLESv2.so.2 "$runtime" -lm -ldl -lpthread -o stack.arm
mv libGLESv2.so.2 "$out/gl_probe.arm.so"
mv stack.arm "$out/stack.arm"
