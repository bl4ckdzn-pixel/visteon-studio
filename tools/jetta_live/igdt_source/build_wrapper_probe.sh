#!/bin/sh
# Host-only manual loop. Build a second archive alongside libigdt_probe.a
# without touching the input source tree or replacing the IGDT dispatcher.
set -eu
if [ "$#" != 2 ]; then
    echo "usage: $0 path/to/src/hmi path/to/tmp" >&2
    exit 2
fi
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
src=$(CDPATH= cd "$1" && pwd)
mkdir -p "$2"
out=$(CDPATH= cd "$2" && pwd)
obj=$(mktemp -d "$out/igdt-wrapper.XXXXXX")
trap 'rm -rf "$obj"' EXIT
inc="$out/wrapper_include"
mkdir -p "$inc"
cp "$here/test_wrapper_support.h" "$inc/"
for file in QtCore/QObject QtCore/QString QtCore/QThread QtCore/QTimer \
    control_logic/subsystem/diag/vdiagproxy.h control_logic/subsystem/display/vdisplayproxy.h \
    control_logic/vcontroltask.h display/page/base/basepage.h \
    display/page/base/pagemanager.h display/page/tuner/vtunermainpage.h; do
    mkdir -p "$inc/${file%/*}"
    printf '%s\n' '#include "test_wrapper_support.h"' > "$inc/$file"
done
# Public wrapper declarations for the test, without leaking Qt macros
# such as "slots" into the rest of the test translation unit.
cat > "$inc/igdt_probe_wrapper.h" <<'HEADER'
#include "display/igdt/extend/igdt_wrapper.h"
#undef Q_OBJECT
#undef signals
#undef slots
#undef emit
#undef SIGNAL
#undef SLOT
HEADER
cxx=${CXX:-c++}
set -- -std=c++98 -O2 -UNDEBUG -DHMI_HOST_TEST -I"$inc" -I"$here" -I"$here/.." -I"$src"
for unit in display/igdt/extend/igdt_wrapper display/igdt/extend/text_glow \
            display/igdt/igdt_keyfocus control_logic/mode/vbasefilter; do
    "$cxx" "$@" -c "$src/$unit.cpp" -o "$obj/${unit##*/}.o"
done
"$cxx" "$@" -c "$here/test_wrapper_support.cpp" -o "$obj/support.o"
"${AR:-ar}" rcs "$obj/libigdt_wrapper_probe.a" "$obj"/*.o
mv "$obj/libigdt_wrapper_probe.a" "$out/libigdt_wrapper_probe.a"
