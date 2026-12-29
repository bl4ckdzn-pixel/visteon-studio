#!/usr/bin/env python3
"""Link a standalone ARM *bench executable* for the private 5532 LS QEMU stage.

The prepared tree comes from prepare_scene.py --objects-only. Supply its
extracted CMake object tree, both local table objects and either the six
local C objects or a pair of shared libraries. The latter requires the
passive LS reconstruction. This command neither runs the executable nor
changes the stage or builds an update archive.
"""
import argparse
from collections import Counter
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

LIVE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(LIVE))
from verify_native23 import IGDT_REFERENCE, digest, dump, functions, imports_from

# prepare_scene.py --objects-only at public source revision b9f86a66.
PREPARED_CMAKE = "cf6aa5416edb536f0c39f4f219bfa5112891677e20a87918131fab76b0af665d"
TABLES = ("igdt_tables_vw", "strings_vw")
UI23 = ("surface23", "link23", "launcher23", "native23", "igdt23", "texture23")
CORE, PAGE = "libui23.so", "libui23page.so"
HOST_CORE = {"ui23_host_vmf_start", "ui23_host_vmf_report", "ui23_host_vmf_lost",
             "ui23_host_vmf_idle", "ui23_vehicle_status"}
HOST_PAGE = {"ui23_igdt_start", "ui23_igdt_post", "ui23_igdt_pump", "ui23_igdt_uncovered",
             "ui23_native_prepare", "ui23_native_target", "ui23_native_pause", "ui23_native_stop"}
PAGE_CORE = {"ui23_launcher_start_xy", "ui23_background", "ui23_launcher_stop",
             "ui23_touch_generation", "ui23_launcher_step", "ui23_launcher_ready",
             "ui23_set_request_handler", "ui23_vehicle_status", "ui23_touch"}
PAGE_GL = {"glGetError", "glIsTexture", "glGetIntegerv", "glBindTexture",
           "glPixelStorei", "glTexSubImage2D"}
CORE_DEPS = {"libvmf_client.so", "libz.so.1", "libexpat.so.0", "libm.so.6",
             "libc.so.6", "libpthread.so.0", "librt.so.1"}
LIBRARIES = (
    "usr/lib/libQtCore.so.4", "opt/lib/libOSAL.so.1",
    "usr/lib/libGAL-fb.so", "usr/lib/libEGL-fb.so", "usr/lib/libGLESv2-fb.so.2.0.0",
    "usr/lib/libfreetype.so.6", "opt/lib/libvmf_client.so", "usr/lib/libts-1.0.so.0",
    "usr/lib/libz.so.1.2.5", "usr/lib/libexpat.so.0.5.0",
    "lib/libstdc++.so.6", "lib/libgcc_s.so.1",
)


def directory(value):
    path = Path(value).resolve()
    if not path.is_dir():
        raise argparse.ArgumentTypeError(f"expected an existing directory: {path}")
    return path


def local_file(root, path):
    # Some genuine stage libraries are relative symlinks within the stage.
    if not path.resolve(strict=True).is_relative_to(root) or not path.is_file():
        raise ValueError(f"expected a regular file inside {root}: {path}")
    return path


def check_arm(path, kind):
    with path.open("rb") as stream:
        header = stream.read(52)
    if (len(header) != 52 or header[:7] != b"\x7fELF\x01\x01\x01"
            or struct.unpack_from("<HH", header, 16) != (kind, 40)):
        raise ValueError(f"expected ELF32 little-endian ARM type {kind}: {path}")
    flags = struct.unpack_from("<I", header, 36)[0]
    if flags >> 24 != 5 or flags & 0x400:
        raise ValueError(f"expected ARM EABI5 without hard-float calling convention: {path}")


def dependencies(path, soname=None):
    info = dump("-p", path)
    deps = re.findall(r"^\s*NEEDED\s+(\S+)", info, re.M)
    names = re.findall(r"^\s*SONAME\s+(\S+)", info, re.M)
    if names != ([soname] if soname else []):
        raise ValueError(f"unexpected SONAME {names} for {path}")
    if (len(set(deps)) != len(deps) or any("/" in name for name in deps)
            or re.search(r"^\s*(?:RPATH|RUNPATH)\s", info, re.M)):
        raise ValueError(f"unexpected library path, duplicate or runpath in {path}")
    return deps


def shared_modules(root):
    """Check the two real UI23 ARM interfaces before linking or booting."""
    core, page = (local_file(root, root / name) for name in (CORE, PAGE))
    for path, needed in ((core, CORE_DEPS), (page, {CORE, "libGLESv2.so.2"})):
        check_arm(path, 3)
        if set(dependencies(path, path.name)) != needed:
            raise ValueError(f"unexpected dependencies in {path.name}")
    core_api, page_api = functions(core), functions(page)
    if (not (HOST_CORE | PAGE_CORE) <= core_api or not HOST_PAGE <= page_api
            or any(s.startswith("ui23_test") for s in core_api | page_api)
            or any(s.startswith("ui23_") for s in core_api & page_api)):
        raise ValueError("incomplete, test-only or conflicting UI23 APIs")
    if imports_from(page) != PAGE_CORE | PAGE_GL:
        raise ValueError("unexpected UI23 page imports")
    vmf = {s for s in imports_from(core) if s.startswith("nw_vmf_")}
    if vmf != {"nw_vmf_connect", "nw_vmf_disconnect", "nw_vmf_register_msg_group",
               "nw_vmf_timed_receive"}:
        raise ValueError("unexpected UI23 VMF transport imports")
    return [page, core]


def check_shared_host(path):
    """Only accept the unstripped passive application, not a shim or a test runner."""
    check_arm(path, 2)
    if digest(path) == IGDT_REFERENCE:
        raise ValueError("the original HMI does not use the UI23 modules")
    deps = dependencies(path)
    expected = {CORE, PAGE, "libvmf_client.so", "libQtCore.so.4", "libOSAL.so.1",
                "libEGL.so.1", "libGLESv2.so.2", "libts-1.0.so.0"}
    allowed = expected | CORE_DEPS | {"libfreetype.so.6", "libstdc++.so.6", "libgcc_s.so.1",
                                      "libdl.so.2", "libGAL.so"}
    if not expected <= set(deps) <= allowed:
        raise ValueError(f"expected direct UI23 and native application dependencies: {deps}")
    imports = imports_from(path)
    ui = {s for s in imports if s.startswith("ui23_")}
    if ui != HOST_CORE | HOST_PAGE:
        raise ValueError(f"unexpected UI23 host imports: {sorted(ui ^ (HOST_CORE | HOST_PAGE))}")
    if not {"nw_vmf_receive", "nw_vmf_register_msg_group"} <= imports:
        raise ValueError("missing reconstructed VMF receiver")
    # These vtables and entry points belong to the C++ application built
    # with --passive-ls. Neither a .so nor a standalone ABI probe suffices.
    markers = {"_ZTV13Ui23LsArtwork", "_ZTV15Ui23VmfListener", "_ZN9VmfThread3runEv",
               "_ZN12VPageManager8ShowPageEh", "_Z14Ui23SceneFrameb",
               "_Z14Ui23SceneInputRK14IgdtTouchEventy", "_Z14Ui23StampInputv",
               "_Z17Ui23DispatchTouchiiiRK14Ui23InputStamp",
               "_ZN11VMultiTouch13SigTouchEventE19Ui23QueuedTouchData",
               "_ZN12VDisplayTask12OnTouchEventE19Ui23QueuedTouchData"}
    definitions = {line.split()[-1] for line in dump("-t", path).splitlines()
                   if "*UND*" not in line and line.strip()}
    if not markers <= definitions or definitions & (HOST_CORE | HOST_PAGE):
        raise ValueError("expected an unstripped passive LS reconstruction without static UI23")
    return deps


def application_objects(prepared, root):
    manifest = local_file(prepared, prepared / "CMakeLists.txt")
    if digest(manifest) != PREPARED_CMAKE:
        raise ValueError("expected b9f86a66 prepared with prepare_scene.py --objects-only")
    cmake = manifest.read_text(encoding="utf-8")
    # CMake deduplicates repeated sources. Qt moc names flatten header paths.
    sources = set(re.findall(r"^\s*([\w/]+\.cpp)\s*$", cmake, re.M))
    headers = set(re.findall(r"^\s*([\w/]+)\.h\s*\)?\s*$", cmake, re.M))
    names = [Path(source).name + ".o" for source in sources]
    names += ["moc_" + stem.replace("/", "_") + ".cpp.o" for stem in headers]
    names += ["ui23_scene.cpp.o", "ui23_owner.cpp.o"]
    paths = sorted(root.rglob("*.cpp.o"))
    expected, found = Counter(names), Counter(path.name for path in paths)
    if expected != found:
        missing = list((expected - found).elements())[:8]
        extra = list((found - expected).elements())[:8]
        raise ValueError(f"expected {len(names)} objects, got {len(paths)}, "
                         f"missing {missing}, extra {extra}")
    checked = [local_file(root, path) for path in paths]
    # Older CMake manifests have the same filenames even when the host
    # never connected VMF to UI23. Check the call sites before linking.
    for unit, callbacks in (
        ("main.cpp.o", ("start", "report", "lost")),
        ("VmfThread.cpp.o", ("lost",)),
        ("ui23_owner.cpp.o", ("idle",)),
    ):
        path, = (p for p in checked if p.name == unit)
        undefined = {line.split()[-1] for line in dump("-t", path).splitlines()
                     if "*UND*" in line}
        missing = {"ui23_host_vmf_" + suffix for suffix in callbacks} - undefined
        if missing:
            raise ValueError(f"stale {unit}, missing host VMF imports {sorted(missing)}")
    return checked


def link(args):
    output = args.output.parent.resolve(strict=True) / args.output.name
    if output.suffix != ".arm" or output.is_relative_to(args.stage):
        raise ValueError("select a new .arm output in scratch outside the stage")
    if os.path.lexists(output):
        raise FileExistsError(f"refusing to overwrite {output}")

    reference = local_file(args.stage, args.stage / "opt/hmi")
    if digest(reference) != IGDT_REFERENCE:
        raise ValueError("expected the unmodified 5532 LS opt/hmi")
    zig = args.zig.resolve(strict=True)
    if not zig.is_file() or not os.access(zig, os.X_OK):
        raise ValueError(f"expected a Zig executable: {zig}")
    if subprocess.check_output([zig, "version"], text=True).strip() != "0.17.1":
        raise ValueError("expected Zig 0.17.1")

    objects = application_objects(args.prepared, args.objects)
    objects += [local_file(args.tables, args.tables / (name + ".o")) for name in TABLES]
    modules = []
    if args.shared_dir:
        modules = shared_modules(args.shared_dir)
    else:
        objects += [local_file(args.static_dir, args.static_dir / (name + ".o")) for name in UI23]
    libs = [local_file(args.stage, args.stage / name) for name in LIBRARIES]
    for path in objects:
        check_arm(path, 1)
    for path in libs:
        check_arm(path, 3)

    with tempfile.TemporaryDirectory(prefix=".ui23-link-", dir=output.parent) as work:
        executable = Path(work) / "hmi.arm"
        subprocess.run([
            "nice", "-n", "17", zig, "cc", "-target", "arm-linux-gnueabi.2.13",
            "-mcpu=cortex_a9+neon", "-mfloat-abi=softfp",
            "-Wl,--dynamic-linker=/lib/ld-linux.so.3", "-Wl,--no-undefined",
            "-Wl,--as-needed", "-Wl,-T," + str(LIVE / "surface23.ld"),
            *objects, *modules, *libs, "-lpthread", "-lm", "-lrt", "-ldl", "-o", executable,
        ], cwd=work, check=True)
        check_arm(executable, 2)
        if modules:
            deps = check_shared_host(executable)
        else:
            deps = dependencies(executable)
            if any(name.startswith("libui23") for name in deps):
                raise ValueError("unexpected dynamic UI23 dependency")
            if not {"libz.so.1", "libexpat.so.0", "libQtCore.so.4"}.issubset(deps):
                raise ValueError(f"incomplete bench dependencies: {deps}")
        checksum = digest(executable)
        # The same-filesystem hard link publishes only a fully checked ELF.
        # It also fails atomically if another process created the destination.
        os.link(executable, output)
    print("DT_NEEDED", ", ".join(deps))
    print("QEMU bench only", output, "sha256", checksum)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("objects", type=directory, help="extracted CMakeFiles/hmi.dir tree")
    parser.add_argument("--prepared", required=True, type=directory, help="prepared HMI sources")
    parser.add_argument("--stage", required=True, type=directory, help="read-only 5532 LS stage")
    parser.add_argument("--tables", required=True, type=directory, help="directory of local table .o files")
    ui = parser.add_mutually_exclusive_group(required=True)
    ui.add_argument("--static-dir", type=directory, help="directory of UI23 .o files")
    ui.add_argument("--shared-dir", type=directory, help="libui23.so and libui23page.so for passive LS")
    parser.add_argument("--zig", required=True, type=Path, help="path to Zig 0.17.1")
    parser.add_argument("--output", required=True, type=Path, help="new .arm file outside stage")
    try:
        link(parser.parse_args())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
