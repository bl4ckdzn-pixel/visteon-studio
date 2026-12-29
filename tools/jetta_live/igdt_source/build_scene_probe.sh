#!/bin/sh
# Host-only C++98 build. The caller prepares a source copy with its UI23
# scene call and the ui23_gl.inc include, then supplies its own GLES object.
set -eu
if [ "$#" != 2 ]; then
    echo "usage: $0 path/to/src/hmi path/to/tmp" >&2
    exit 2
fi
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
src=$(CDPATH= cd "$1" && pwd)
mkdir -p "$2"
out=$(CDPATH= cd "$2" && pwd)
obj=$(mktemp -d "$out/igdt-probe.XXXXXX")
trap 'rm -rf "$obj"' EXIT
cxx=${CXX:-c++}
set -- -std=c++98 -O2 -UNDEBUG -DUI23_SCENE_PROBE -I"$here" -I"$here/.." -I"$src"
for unit in gl scene runtime touch ovg textbuf strings; do
    source="$src/display/igdt/igdt_$unit.cpp"
    if [ "$unit" = gl ]; then
        # Only the GLES unit needs the declaration of the test power proxy.
        "$cxx" "$@" -DUI23_POWER_ONLY -include "$here/test_scene_support.cpp" \
            -c "$source" -o "$obj/igdt_gl.o"
    else
        "$cxx" "$@" -c "$source" -o "$obj/igdt_$unit.o"
    fi
done
"$cxx" "$@" -c "$here/test_scene_support.cpp" -o "$obj/test_scene_support.o"
"${AR:-ar}" rcs "$obj/libigdt_probe.a" "$obj"/*.o
mv "$obj/libigdt_probe.a" "$out/libigdt_probe.a"
