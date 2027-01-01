#!/bin/sh
# VST_TEST_ARM=1 adds an isolated ARM runtime test. VST_TEST_NATIVE23=1
# also loads the resulting modules in a second guest with the LS services.
set -eu
# For this soft-float ABI target zig turns vfp2 off and forbids vectors in plain code. NEON is then dropped without a word.
neon="-Xclang -target-feature -Xclang +vfp2 -Xclang -target-feature -Xclang +neon -mimplicit-float"
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
repo=$(CDPATH= cd "$here/../.." && pwd)
lab=${VST_UI23_LAB:?Set VST_UI23_LAB to the generated UI23.1 asset directory}
lab=$(CDPATH= cd "$lab" && pwd)
stage=${VST_5532_STAGE:-"$repo/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage"}
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
tmp=$(mktemp -d)
tmp=$(CDPATH= cd "$tmp" && pwd)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
grep -Eq '^CUSTM_PQ=5532[[:space:]]*$' "$stage/opt/stdplus.ini"
grep -Eq '^PACK_TYPE=VW_PQ_PSS[[:space:]]*$' "$stage/opt/stdplus.ini"
grep -Eq '^AP_VER=7\.5\.0\.3[[:space:]]*$' "$stage/opt/stdplus.ini"
# Two layouts: the reference pack from pack_ref23.py (ui23ref.raw and
# media5532.raw beside the lab) or the old UI23.1 atlas (arm.raw).
python3 -B - "$lab" "$tmp" <<'PY'
import re, shutil, sys
from pathlib import Path
lab, tmp = map(Path, sys.argv[1:])
def beside(name):
    for path in (lab / name, lab.parent / name):
        if path.is_file():
            return path
    raise SystemExit(f"Missing {name} beside {lab}")
if re.search(r"^#define\s+PREVIEW_LEN\b", (lab / "ui_assets.h").read_text(), re.M):
    shutil.copyfile(beside("ui23ref.raw"), tmp / "discover.raw")
    for name in ("media5532.raw", "volume5532.raw"):
        shutil.copyfile(beside(name), tmp / name)
    raise SystemExit(0)
src = lab / "arm.raw"
if src.stat().st_size != 107446686:
    raise SystemExit("Expected the full UI23.1 atlas")
with src.open("rb") as f, (tmp / "discover.raw").open("xb") as d:
    f.seek(90908238)
    shutil.copyfileobj(f, d)
PY
set -- -std=gnu11 -O2 -g0 -fPIC -ffunction-sections -fdata-sections \
    -I"$lab" -I"$repo/emulator/b8-lab" -DVST_PQ_DIALS -DVST_UI21 \
    -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY "$here/surface23.c"
nice -n 17 "${CC:-cc}" "$@" "$here/test_surface23.c" -lm -lexpat -o "$tmp/test"
nice -n 17 "${CC:-cc}" -std=gnu11 -O2 -w -I"$lab" -I"$repo/emulator/b8-lab" -DVST_PQ_DIALS -DVST_UI21 \
    -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY "$here/test_links23.c" -lm -lexpat -o "$tmp/links"
nice -n 17 "${CC:-cc}" -std=gnu11 -O2 -w -I"$lab" -I"$repo/emulator/b8-lab" -DVST_PQ_DIALS -DVST_UI21 \
    -DVST_UI22 -DVST_UI23 -DVST_TELEMETRY "$here/test_motion23.c" -lm -lexpat -o "$tmp/motion"
nice -n 17 python3 -B "$here/embed23.py" "$lab" "$tmp/ui23_resources.h"
set -- "$@" -DVST_EMBEDDED23 -I"$tmp"
nice -n 17 "${CC:-cc}" "$@" "$here/test_surface23.c" -lm -lz -lexpat -o "$tmp/builtin"
nice -n 17 "${CC:-cc}" "$@" "$here/link23.c" "$here/launcher23.c" "$here/test_launcher23.c" \
    -lm -lz -lexpat -o "$tmp/launch"
mkdir "$tmp/run"
nice -n 17 "${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$here/test_touch_owner23.c" -o "$tmp/touch_owner"
nice -n 17 "${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$here/test_texture23.c" "$here/texture23.c" -o "$tmp/texture"
(cd "$tmp/run" && "$tmp/touch_owner" && "$tmp/texture" &&
    for i in 0 1 2 3; do "$tmp/texture" $i || exit 1; done)
if [ -n "${VST_IGDT_SRC:-}" ]; then
    nice -n 17 "${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
        -c "$here/igdt23.c" -o "$tmp/igdt23.o"
    nice -n 17 "${CXX:-c++}" -std=c++98 -pedantic-errors -Wall -Wextra -Werror \
        -I"$VST_IGDT_SRC" "$here/test_igdt_reference23.cpp" \
        "$VST_IGDT_SRC/display/igdt/igdt_touch.cpp" "$VST_IGDT_SRC/display/igdt/igdt_runtime.cpp" \
        "$tmp/igdt23.o" -o "$tmp/igdt_reference"
    (cd "$tmp/run" && "$tmp/igdt_reference")
fi
nice -n 17 "${CC:-cc}" "$@" "$here/link23.c" "$here/launcher23.c" \
    "$here/native23.c" "$here/igdt23.c" "$here/texture23.c" "$here/test_native23.c" \
    -lm -lz -lexpat -o "$tmp/page"
(cd "$tmp/run" && nice -n 17 "$tmp/page")
(cd "$tmp/run" && nice -n 17 "$tmp/launch" "$stage/etc/pointercal")
(cd "$tmp/run" && nice -n 17 "$tmp/links" "$lab/font.raw" "$tmp/discover.raw")
(cd "$tmp/run" && nice -n 17 "$tmp/motion" "$lab/font.raw" "$tmp/discover.raw")
(cd "$tmp/run" && nice -n 17 "$tmp/test" "$lab/font.raw" "$tmp/discover.raw" "$tmp/raw.rgb")
(cd "$tmp/run" && nice -n 17 "$tmp/builtin" missing-font missing-atlas "$tmp/builtin.rgb")
cmp "$tmp/raw.rgb" "$tmp/builtin.rgb"
test -s "$tmp/raw.rgb"
test -z "$(ls -A "$tmp/run")"
guest_tests=0
if [ "${VST_TEST_VMF23:-0}" = 1 ] || [ "${VST_TEST_PQ23:-0}" = 1 ] ||
   [ "${VST_TEST_CLIMATE23:-0}" = 1 ] || [ "${VST_TEST_LATE23:-0}" = 1 ] ||
   [ "${VST_TEST_OPS23:-0}" = 1 ] || [ "${VST_TEST_VIP23:-0}" = 1 ]; then
    guest_tests=1
    set -- "$@" -DVST_VMF23_TEST
fi
if [ "${VST_TEST_NATIVE23:-0}" = 1 ]; then
    [ "$guest_tests" = 0 ] || {
        echo "Native page test needs libraries without VMF instrumentation." >&2
        exit 1
    }
    VST_TEST_ARM=1
fi
nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon \
    -mfloat-abi=softfp "$@" -shared -Wl,-z,defs -Wl,-s -Wl,-soname,libui23.so \
    -Wl,-T,"$here/surface23.ld" \
    -o "$tmp/libui23.so" "$here/link23.c" "$here/launcher23.c" -lm "$stage/usr/lib/libz.so.1.2.5" "$stage/usr/lib/libexpat.so.0.5.0" \
    -L"$stage/opt/lib" -lvmf_client -Wl,--no-as-needed "$stage/lib/libpthread.so.0" "$stage/lib/librt.so.1"
python3 -B - "$tmp/libui23.so" "$stage" <<'PY'
from pathlib import Path
import os, re, subprocess, sys
lib, stage = map(Path, sys.argv[1:])
def dump(flag, *paths):
    return subprocess.check_output([os.environ.get('OBJDUMP','objdump'), flag, *paths],
                                   text=True, env={**os.environ,'LC_ALL':'C'})
data = lib.read_bytes()
if data[:6] != b'\x7fELF\x01\x01' or data[16:20] != b'\x03\0\x28\0':
    raise SystemExit("Expected ARM32 ELF shared object")
for name in [b'/dev/',b'panel.rgb',b'panel.new',b'vst.arm23',b'/opt/vstudio/',b'J22_RGB',b'QEMU']:
    if name in data:
        raise SystemExit(f"Unexpected dependency {name!r}")
dynamic = dump('-p',lib)
tags = {k:int(v,16) for k,v in re.findall(r'^\s*(REL|RELSZ|JMPREL)\s+(0x[0-9a-fA-F]+)',dynamic,re.M)}
if len(tags)!=3 or tags['REL']+tags['RELSZ']!=tags['JMPREL']:
    raise SystemExit("The 5532 LS loader needs adjacent relocation tables")
needed = set(re.findall(r'NEEDED\s+(\S+)',dynamic))
if needed != {'libc.so.6','libm.so.6','libz.so.1','libexpat.so.0',
              'libvmf_client.so','libpthread.so.0','librt.so.1'}:
    raise SystemExit(f"Unexpected library list {needed}")
def symbols(table, undefined):
    result = set()
    for line in table.splitlines():
        if ('*UND*' in line) != undefined or 'GLIBC_' not in line:
            continue
        version, name = line.split()[-2:]
        result.add((name,version.strip('()')))
    return result
table = dump('-T',lib)
for export in ('ui23_preload','ui23_host_vmf_start','ui23_host_vmf_report','ui23_host_vmf_lost','ui23_host_vmf_idle',
               'ui23_link_open','ui23_link_frame','ui23_link_close','ui23_input_report','ui23_calibrate',
               'ui23_launcher_start','ui23_launcher_step','ui23_launcher_stop','ui23_launcher_ready',
               'ui23_launcher_start_xy','ui23_touch_generation','ui23_vehicle_gaps'):
    if not re.search(r'^.*\bDF\s+\.text\s+.*\b'+export+'$',table,re.M):
        raise SystemExit(f"Missing UI23 export {export}")
other = [s.split()[-1] for s in table.splitlines() if '*UND*' in s and 'GLIBC_' not in s]
expat = {'XML_ParserCreate','XML_ParserFree','XML_SetUserData','XML_SetElementHandler',
         'XML_SetCharacterDataHandler','XML_Parse'}
vmf = {'nw_vmf_connect','nw_vmf_disconnect','nw_vmf_register_msg_group','nw_vmf_timed_receive'}
if set(other) != expat | {'uncompress'} | vmf:
    raise SystemExit(f"Unexpected unversioned symbols {other}")
for soname, required in [('usr/lib/libz.so.1',{'uncompress'}),('usr/lib/libexpat.so.0',expat),
                         ('opt/lib/libvmf_client.so',vmf)]:
    provided = dump('-T',stage/soname)
    for symbol in required:
        if not re.search(r'^.*\bDF\s+\.text\s+.*\b'+symbol+'$',provided,re.M):
            raise SystemExit(f"Missing {symbol} in stock {soname}")
imports = symbols(table,True)
if not imports or len(imports)+len(other) != table.count('*UND*'):
    raise SystemExit("Unexpected unversioned symbol or table format")
if any(name in {'fopen','fread','fwrite','open','write'} for name, version in imports):
    raise SystemExit("Built-in renderer should not require file I/O")
exports = symbols(dump('-T',stage/'lib/libc.so.6',stage/'lib/libm.so.6'),False)
if imports-exports:
    raise SystemExit(f"Missing stock symbols {imports-exports}")
print(f"ARM32 link OK. {len(data)} bytes, {len(imports)+len(other)} imports found in 5532 LS including VMF")
PY
if [ "${VST_TEST_ARM:-0}" = 1 ]; then
    # This component is for an integrated native page. Link against the
    # actual LS driver, not the similarly named QEMU software renderer.
    nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon -mfloat-abi=softfp \
        -O2 -g0 -fPIC -shared -Wl,-z,defs -Wl,-s -Wl,-soname,libui23page.so \
        -Wl,-T,"$here/surface23.ld" "$here/native23.c" "$here/igdt23.c" "$here/texture23.c" \
        -L"$tmp" -lui23 "$stage/usr/lib/libGLESv2-fb.so.2.0.0" -o "$tmp/libui23page.so"
    nice -n 17 python3 -B "$here/verify_native23.py" "$stage" "$tmp"
    nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon -mfloat-abi=softfp \
        -O2 -g0 -UNDEBUG -DVST_TEST_INIT -DVST_EMBEDDED23 "$here/test_surface23.c" \
        "$here/native23.c" "$here/igdt23.c" "$here/texture23.c" "$here/test_native23.c" \
        -L"$tmp" -lui23 -Wl,--export-dynamic -Wl,-s -o "$tmp/runner"
    nice -n 17 python3 -B "$here/verify_surface23_arm.py" "$stage" \
        "$repo/emulator/rcd330-fw/qemu/build/qemu-system-arm" "$tmp"
fi

if [ "${VST_TEST_NATIVE23:-0}" = 1 ]; then
    nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon -mfloat-abi=softfp \
        -O2 -g0 "$here/test_native_guest23.c" -L"$tmp" -lui23page -lui23 \
        -Wl,-s -Wl,-T,"$here/surface23.ld" -lrt -o "$tmp/observe"
    # Keep the original ignition-on regression and allow the stock boot
    # sequence with an observer synchronized to a specific OEM service.
    set -- --native
    if [ -n "${VST_UI23_OBSERVE_AT:-}" ]; then
        set -- "$@" --observe-at "$VST_UI23_OBSERVE_AT"
    fi
    if [ "${VST_UI23_SPI_START:-0}" = 1 ]; then
        set -- "$@" --spi-start
    fi
    if [ "${VST_UI23_BUFFERED:-0}" = 1 ]; then
        set -- "$@" --buffered
    fi
    if [ "${VST_UI23_PACE_ARM:-0}" = 1 ]; then
        set -- "$@" --pace-arm
    fi
    if [ "${VST_UI23_PANEL_POWER:-0}" = 1 ]; then
        set -- "$@" --panel-power
    fi
    nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp" "$@"
fi

# Optional lab component only. Never retain a build with test-only exports.
if [ -n "${VST_UI23_COMPONENT:-}" ]; then
    [ "$guest_tests" = 0 ] && [ "${VST_TEST_ARM:-0}" = 1 ] || {
        echo "Component output requires the isolated ARM test only." >&2
        exit 1
    }
    python3 -B - "$tmp/libui23.so" "$VST_UI23_COMPONENT" <<'PY'
from pathlib import Path
import sys
source, target = map(Path, sys.argv[1:])
blob = source.read_bytes()
page = target.with_name('libui23page.so')
if page.exists() or page.is_symlink() or target.name != 'libui23.so' or b'ui23_test_reports' in blob:
    raise SystemExit("Expected a UI23 lab library without the VMF test interface")
with target.open('xb') as stream:
    stream.write(blob)
with page.open('xb') as stream:
    stream.write(source.with_name('libui23page.so').read_bytes())
print("ARM lab libraries only, require a display owner:", target, page)
PY
fi

if [ "$guest_tests" = 1 ]; then
    nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9+neon $neon -mfloat-abi=softfp \
        -O2 -g0 -DVST_VMF23_TEST "$here/test_vmf23_guest.c" \
        -L"$tmp" -lui23 -lpthread -lrt \
        -Wl,-T,"$here/surface23.ld" -Wl,-s -o "$tmp/observe"
    if [ "${VST_TEST_VMF23:-0}" = 1 ]; then
        nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp"
    fi
    if [ "${VST_TEST_LATE23:-0}" = 1 ]; then
        mkdir "$tmp/late"
        cp "$tmp/libui23.so" "$tmp/observe" "$tmp/late/"
        nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp/late" --late
    fi
    if [ "${VST_TEST_OPS23:-0}" = 1 ]; then
        mkdir "$tmp/ops"
        cp "$tmp/libui23.so" "$tmp/observe" "$tmp/ops/"
        nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp/ops" --ops
    fi
    if [ "${VST_TEST_PQ23:-0}" = 1 ]; then
        mkdir "$tmp/trip"
        cp "$tmp/libui23.so" "$tmp/observe" "$tmp/trip/"
        nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp/trip" --trip
    fi
    if [ "${VST_TEST_CLIMATE23:-0}" = 1 ]; then
        mkdir "$tmp/climate"
        cp "$tmp/libui23.so" "$tmp/observe" "$tmp/climate/"
        nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp/climate" --climate
    fi
    # Same test with an adapted copy of the CAN processor (tools/vip_climate).
    if [ "${VST_TEST_VIP23:-0}" = 1 ]; then
        # Parking sensors, trip computer, wake-up and late start must not notice it.
        for mode in --climate --ops --trip --late ""; do
            mkdir "$tmp/vip$mode"
            cp "$tmp/libui23.so" "$tmp/observe" "$tmp/vip$mode/"
            nice -n 17 python3 -B "$here/verify_vmf23_guest.py" "$stage" "$tmp/vip$mode" --climate-vip $mode
        done
    fi
fi
