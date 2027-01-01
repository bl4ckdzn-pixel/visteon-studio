#!/bin/sh
# Run the RAM-only IGDT scene probe and cross-compile its adapter, without
# modifying the public HMI sources or creating an installable package.
set -eu
# Only the driver of the unit has these. texture23.c looks before it calls them.
direct="-Wl,-U,_glTexDirectVIV -Wl,-U,_glTexDirectInvalidateVIV -Wl,-U,_glReadPixels -Wl,-U,_glDisableVertexAttribArray"
home=$(CDPATH= cd "$(dirname "$0")" && pwd)
here=$(CDPATH= cd "$home/.." && pwd)
repo=$(CDPATH= cd "$here/../.." && pwd)
src=${VST_IGDT_SRC:?Set VST_IGDT_SRC to the public b9f86a66 src/hmi directory}
lab=${VST_UI23_LAB:?Set VST_UI23_LAB to the generated UI23.1 asset directory}
src=$(CDPATH= cd "$src" && pwd)
lab=$(CDPATH= cd "$lab" && pwd)
zig=${ZIG:-"$repo/third_party/rcd330-noname-mods/extracted/zig/zig"}
stack=${VST_IGDT_ARM_LIBS:-}
if [ -n "$stack" ]; then
    stack=$(CDPATH= cd "$stack" && pwd)
    stage=${VST_5532_STAGE:-"$repo/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage"}
    stage=$(CDPATH= cd "$stage" && pwd)
    grep -Eq '^CUSTM_PQ=5532[[:space:]]*$' "$stage/opt/stdplus.ini"
    grep -Eq '^AP_VER=7\.5\.0\.3[[:space:]]*$' "$stage/opt/stdplus.ini"
fi
tmp=$(mktemp -d)
tmp=$(CDPATH= cd "$tmp" && pwd)
log="$tmp/check.log"
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

cd "$tmp"
# Keep diagnostics outside the redirected shell, even when a tool exits early.
set +e
(
    set -eu
    case "$(uname -s)" in
        Darwin) dead=-Wl,-dead_strip ;;
        *) dead=-Wl,--gc-sections ;;
    esac
    nice -n 17 "${CXX:-c++}" -std=c++98 -O2 -UNDEBUG -I"$src" \
        -ffunction-sections -fdata-sections "$home/test_ui23_gl.cpp" "$dead" -o gl_test
    nice -n 17 ./gl_test
    echo "OK: private GL quad, texture orientation, scissor and GL errors"
    set -- --passive-ls
    if [ -f "$src/display/page/popup/vsafecodelockedpopuppage.h" ]; then set --; fi
    nice -n 17 python3 -B "$home/prepare_scene.py" "$src" "$tmp/hmi" "$@"
    nice -n 17 "${CXX:-c++}" -std=c++98 -Wall -Wextra -Werror -UNDEBUG \
        -I"$here" -I"$tmp/hmi" "$home/test_park_contact.cpp" -o park_contact
    ./park_contact
    launcher="${VST_HB_SOURCE:-$repo/third_party/rcd330-noname-mods/tools/homebrew}"
    if [ -n "${VST_HB_SOURCE:-}" ] || [ -f "$launcher/hb_launcher.c" ]; then
        nice -n 17 python3 -B "$here/homebrew/test_launcher.py" "$launcher"
    else
        echo "SKIP: public homebrew sources absent, parent session not exercised"
    fi
    nice -n 17 "${CXX:-c++}" -std=c++98 -UNDEBUG -I"$tmp/hmi" -I"$home" -I"$here" \
        "$home/test_vmf_listener.cpp" "$tmp/hmi/service/vmf/vmf_frame.cpp" -o vmf_listener
    ./vmf_listener
    ./vmf_listener fail
    if [ -f "$src/display/page/popup/vsafecodelockedpopuppage.h" ]; then
        nice -n 17 "${CXX:-c++}" -std=c++98 -Wall -Wextra -Werror -UNDEBUG -DUI23_COMMANDS_TEST \
            -I"$home" -I"$here" -I"$tmp/hmi" "$home/ui23_commands.cpp" "$home/test_commands.cpp" \
            "$tmp/hmi/control_logic/subsystem/bt/bt_state.cpp" \
            "$tmp/hmi/control_logic/subsystem/bt/bt_browse.cpp" \
            "$tmp/hmi/display/page/media/media_format.cpp" \
            "$tmp/hmi/display/page/tuner/tuner_format.cpp" -o commands
        ./commands
    fi
    nice -n 17 python3 -B "$home/prepare_gl_probe.py" \
        "$repo/emulator/rcd330-fw/tools/arm_gl/gl_fb_shim.c" "$tmp/gl_probe.c"
    nice -n 17 "${CC:-cc}" -std=c11 -O2 -c "$tmp/gl_probe.c"
    nice -n 17 sh "$home/build_scene_probe.sh" "$tmp/hmi" "$tmp"
    nice -n 17 sh "$home/build_wrapper_probe.sh" "$tmp/hmi" "$tmp"
    nice -n 17 python3 -B "$here/embed23.py" "$lab" "$tmp/ui23_resources.h"
    nice -n 17 "${CC:-cc}" -std=gnu11 -O1 -I"$here" -I"$lab" -I"$tmp" \
        -I"$repo/emulator/b8-lab" -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 \
        -DVST_UI23 -DVST_TELEMETRY -DVST_EMBEDDED23 -c "$here/surface23.c" \
        "$here/link23.c" "$here/launcher23.c" "$here/native23.c" \
        "$here/igdt23.c" "$here/texture23.c"
    nice -n 17 "${CXX:-c++}" -std=c++11 -UNDEBUG -I"$tmp/hmi" -I"$home" -I"$here" \
        "$home/test_direct_host.cpp" "$tmp/hmi/service/vmf/vmf_frame.cpp" \
        surface23.o link23.o -lm -lz -lexpat $direct -o direct_host
    nice -n 17 ./direct_host
    for variant in scene owner; do
      set --
      if [ "$variant" = owner ]; then
        set -- -DUI23_TEST_SOURCE_OWNER "$home/ui23_owner.cpp"
      fi
      nice -n 17 "${CXX:-c++}" -std=c++98 -O2 -UNDEBUG -DUI23_SCENE_PROBE "$@" \
        -I"$tmp/wrapper_include" -I"$home" -I"$here" -I"$tmp/hmi" \
        "$home/ui23_scene.cpp" "$home/test_scene.cpp" "$home/test_scene_tables.cpp" \
        surface23.o link23.o launcher23.o native23.o igdt23.o texture23.o \
        libigdt_wrapper_probe.a libigdt_probe.a gl_probe.o -lm -lz -lexpat $direct -o "$variant"
      result=0
      nice -n 17 "./$variant" >"$tmp/$variant.out" || result=$?
      printf '\n'
      cat "$tmp/$variant.out"
      [ "$result" -eq 0 ] || exit "$result"

      nice -n 17 "$zig" cc -target arm-linux-gnueabi.2.13 -mcpu=cortex_a9 \
        -mfloat-abi=soft -nostdinc++ -std=c++98 -O2 -g0 -fPIC -fno-exceptions \
        -fno-rtti -c -I"$tmp/hmi" -I"$home" -I"$here" "$home/ui23_$variant.cpp" \
        -o "$tmp/$variant.arm.o"
      kind=$(LC_ALL=C file -b "$tmp/$variant.arm.o")
      case "$kind" in
        "ELF 32-bit LSB relocatable, ARM,"*) echo "OK: $variant.arm.o $kind" ;;
        *) echo "Unexpected adapter object format: $kind" >&2; exit 1 ;;
      esac
    done
    nice -n 17 "${CXX:-c++}" -std=c++98 -O2 -UNDEBUG -DUI23_SCENE_PROBE -DUI23_TEST_OVERLAY \
        -I"$tmp/wrapper_include" -I"$home" -I"$here" -I"$tmp/hmi" \
        "$home/ui23_scene.cpp" "$home/test_scene.cpp" "$home/test_scene_tables.cpp" \
        surface23.o link23.o launcher23.o native23.o igdt23.o texture23.o \
        libigdt_wrapper_probe.a libigdt_probe.a gl_probe.o -lm -lz -lexpat $direct -o overlay
    nice -n 17 ./overlay
    nice -n 17 "${CXX:-c++}" -std=c++98 -O2 -UNDEBUG -DUI23_SCENE_PROBE \
        -DUI23_TEST_SOURCE_OWNER -DUI23_TEST_SOURCE_VMF -I"$tmp/wrapper_include" \
        -I"$home" -I"$here" -I"$tmp/hmi" "$home/ui23_owner.cpp" "$home/ui23_scene.cpp" \
        "$home/test_scene.cpp" "$home/test_scene_tables.cpp" "$tmp/hmi/service/vmf/vmf_frame.cpp" \
        surface23.o link23.o launcher23.o native23.o igdt23.o texture23.o \
        libigdt_wrapper_probe.a libigdt_probe.a gl_probe.o -lm -lz -lexpat $direct -o vmf_owner
    nice -n 17 ./vmf_owner
    if [ -n "$stack" ]; then
        nice -n 17 python3 -B "$src/tools/gen_igdt_tables.py" \
            --hmi "$stage/opt/hmi" --out "$tmp/igdt_tables_vw.cpp"
        nice -n 17 "${CXX:-c++}" -std=c++98 -O1 -I"$tmp/hmi" -c "$tmp/igdt_tables_vw.cpp" -o ls.o
        nice -n 17 "${CXX:-c++}" -std=c++98 -O1 -UNDEBUG -I"$tmp/hmi" -I"$home" -I"$here" \
            "$home/test_park_touch.cpp" ls.o libigdt_probe.a -o park_touch
        nice -n 17 ./park_touch
        ln -s "$stage/opt/gresfiles" "$tmp/gresfiles"
        nice -n 17 "${CXX:-c++}" -std=c++98 -O2 -UNDEBUG -DUI23_SCENE_PROBE \
            -DUI23_TEST_SOURCE_OWNER -DUI23_TEST_LS_SCENE -I"$tmp/wrapper_include" \
            -I"$home" -I"$here" -I"$tmp/hmi" "$home/ui23_owner.cpp" "$home/ui23_scene.cpp" \
            "$home/test_scene.cpp" ls.o surface23.o link23.o launcher23.o native23.o \
            igdt23.o texture23.o libigdt_wrapper_probe.a libigdt_probe.a gl_probe.o \
            -lm -lz -lexpat $direct -o ls_scene
        nice -n 17 ./ls_scene >"$tmp/ls.log" 2>&1 || { cat "$tmp/ls.log"; exit 1; }
        cat "$tmp/ls.log"
        if grep -q 'ovg load failed:' "$tmp/ls.log"; then
            echo 'Missing or invalid LS artwork' >&2
            exit 1
        fi
        nice -n 17 python3 -B "$home/prepare_page_probe.py" "$tmp/hmi" "$tmp/stack.inc"
        nice -n 17 "${CXX:-c++}" -std=c++98 -O1 -UNDEBUG -DUI23_SCENE_PROBE \
            -DUI23_TEST_PAGE_STACK -DUI23_TEST_SOURCE_VMF "$tmp/hmi/service/vmf/vmf_frame.cpp" \
            -I"$tmp/wrapper_include" -I"$home" -I"$here" \
            -I"$tmp/hmi" -I"$tmp" "$home/ui23_owner.cpp" "$home/ui23_scene.cpp" \
            "$home/test_scene.cpp" ls.o surface23.o link23.o launcher23.o native23.o \
            igdt23.o texture23.o libigdt_wrapper_probe.a libigdt_probe.a gl_probe.o \
            -lm -lz -lexpat $direct -o page_stack
        for id in f9 52 0a direct primary authorized; do
            nice -n 17 ./page_stack "$id" >"$tmp/stack-$id.log" 2>&1 || { cat "$tmp/stack-$id.log"; exit 1; }
            cat "$tmp/stack-$id.log"
            if grep -q 'ovg load failed:' "$tmp/stack-$id.log"; then exit 1; fi
        done
        cp "$stack/libui23.so" "$stack/libui23page.so" "$tmp/"
        nice -n 17 python3 -B "$here/verify_native23.py" "$stage" "$tmp"
        nice -n 17 sh "$home/build_arm_scene.sh" "$tmp/hmi" "$tmp" "$stage" "$tmp"
        nice -n 17 python3 -B "$here/verify_surface23_arm.py" --scene "$stage" \
            "$repo/emulator/rcd330-fw/qemu/build/qemu-system-arm" "$tmp"
    fi
) >"$log" 2>&1
status=$?
set -e
if [ "$status" -ne 0 ]; then
    cat "$log" >&2
    exit "$status"
fi
grep -E '^(OK:|PASS OPS|5532 LS:|Stock 5532 LS HMI)' "$log"
