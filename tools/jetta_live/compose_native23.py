"""Assemble the native 5532 LS page and host objects, without an installer.

Inputs are the two local reference archives, the existing embedded UI23
renderer and public b9f86a66 or 3b3e3d43 headers. Nothing from a TAR is executed. No
application, updater, launch script, device data or OEM binary is exported.
"""
import argparse
from hashlib import sha256
from pathlib import Path
from shutil import copyfile
import subprocess
import tarfile
from tempfile import TemporaryDirectory
import zlib

from igdt_source.link_bench import shared_modules, PAGE_GL
from verify_native23 import IGDT_REFERENCE, functions, verify_layers, dump, imports_from
from verify_jetta_5532 import LS_SHA, digest

LIVE = Path(__file__).resolve().parent
IGDT = LIVE / "igdt_source"
UI_SHA = "3e1127ae2cf8c8ca06ea748500578bbc7c48b87988dacae868adec515844a07f"
# libui23.so with the UI23-Completo reference art (pack_ref23.py + embed23.py).
CORE_SHA = "335939d64c3002cc4ad6b87e2b2044bcdbc1fcb126edc7f731a4a5daef882eb8"
# Embedded resources: font.raw, ui23ref.raw (concatenated segments) and media5532.raw.
REF_RESOURCES = {
    "font.raw": (3670912, "296bb3199eec8baf428f4f8577e887c6d761a0b5f367b64d43578fe9cb7d19d0"),
    "ui23ref.raw": (36455208, "16b8cf0accb6da431baeedee3898abc67549c6433db7335a7d25d6599da0b515"),
    "media5532.raw": (2581828, "2e81e58eb0fa953f7ff4024274ef870414e2ed3f94a42f257bea19ecc71e2a85"),
    "volume5532.raw": (14520, "7cfa2894825681477bc58a04b6db1866df28a808f456ae72bd65241d53ec1204"),
    "park5532.raw": (518472, "3b72041ddbdf00234b3a5a828484c4e788be311c5591f11b3c63710e243590e3"),
}
HEADERS = {
    "igdt_scene": "3d913ce5ef3009a87dd199ed278f56ff393a689ef32950f2c284c2fbdf654994",
    "igdt_runtime": "758c521abcf4e727d1a5b39f73ed31f237ee4c50a347b2e1f2dde270106d9f45",
    "igdt_tables": "6920786bdc96140477640ae5a3e3cb4c437a6f3efb64c58fac232c9910f0dbf4",
    "igdt_touch": "e6b44464fd7f7ab081929bde7977d57f04bc94fd4a27686b96f519aa6af11972",
}


def entry(archive, name, offset=0):
    member = archive.getmember(name)
    if not member.isfile() or offset >= member.size:
        raise ValueError(f"Missing reference component {name}")
    with archive.extractfile(member) as f:
        f.seek(offset)
        return f.read()


def check_resources(renderer):
    # Each reference resource is one zlib stream inside the renderer. Find it
    # by its pinned length and SHA-256, without trusting any offset.
    found = {}
    view = memoryview(renderer)
    at = renderer.find(b"\x78\x9c")
    while at >= 0 and len(found) < len(REF_RESOURCES):
        stream = zlib.decompressobj()
        try:
            raw = stream.decompress(view[at:])
        except zlib.error:
            raw = b""
        if stream.eof:
            for name, (size, expected) in REF_RESOURCES.items():
                if name not in found and len(raw) == size and sha256(raw).hexdigest() == expected:
                    found[name] = at
                    print(f"UI23 {name} matches {size} bytes")
        at = renderer.find(b"\x78\x9c", at + 1)
    missing = set(REF_RESOURCES) - set(found)
    if missing:
        raise ValueError(f"Different UI23 resource in ARM renderer: {sorted(missing)}")


def compose(opts):
    if digest(opts.stock) != LS_SHA or digest(opts.ui23) != UI_SHA:
        raise ValueError("Expected the 5532 PQ ROW LS and UI23.1 reference archives")
    core = opts.core.read_bytes()
    if sha256(core).hexdigest() != CORE_SHA:
        raise ValueError("Expected the embedded UI23 reference renderer")
    if opts.out.exists() or opts.out.is_symlink():
        raise FileExistsError(opts.out)
    for header, expected in HEADERS.items():
        if digest(opts.hmi / "display/igdt" / (header + ".h")) != expected:
            raise ValueError(f"Expected public b9f86a66 or 3b3e3d43: {header}.h")
    check_resources(core)
    with TemporaryDirectory() as scratch:
        root = Path(scratch).resolve()
        driver = root / "libGLESv2.so.2"
        vmf = root / "libvmf_client.so"
        host = root / "hmi"
        with tarfile.open(opts.stock, "r:") as ls:
            host.write_bytes(entry(ls, "opt/hmi"))
            driver.write_bytes(entry(ls, "usr/lib/libGLESv2-fb.so.2.0.0"))
            vmf.write_bytes(entry(ls, "opt/lib/libvmf_client.so"))
        if digest(host) != IGDT_REFERENCE or not PAGE_GL <= functions(driver):
            raise ValueError("Unexpected LS display runtime")
        verify_layers(host)
        (root / "libui23.so").write_bytes(core)
        compiler = [opts.zig, "cc", "-target", "arm-linux-gnueabi.2.13", "-mcpu=cortex_a9",
                    "-mfloat-abi=soft", "-O2", "-g0", "-fPIC"]
        subprocess.run(compiler + ["-shared", "-Wl,-z,defs", "-Wl,-s", "-Wl,-soname,libui23page.so",
                       f"-Wl,-T,{LIVE}/surface23.ld", LIVE / "native23.c", LIVE / "igdt23.c",
                       LIVE / "texture23.c", f"-L{root}", "-lui23", driver, "-o", "libui23page.so"],
                       check=True, cwd=root)
        page, lib = shared_modules(root)
        if not {s for s in imports_from(lib) if s.startswith("nw_vmf_")} <= functions(vmf):
            raise ValueError("VMF imports do not resolve in the original runtime")
        objects = []
        for unit in ("ui23_owner", "ui23_scene"):
            objects.append(unit + ".o")
            subprocess.run(compiler + ["-nostdinc++", "-std=c++98", "-fno-exceptions", "-fno-rtti",
                           "-I", opts.hmi, "-I", IGDT, "-I", LIVE, "-c", IGDT / (unit + ".cpp"),
                           "-o", objects[-1]], check=True, cwd=root)
        adapter = root / "libui23host.a"
        subprocess.run([opts.zig, "ar", "rcsD", adapter, *objects], check=True, cwd=root)
        print("Stock HMI directly needs UI23 page:", page.name in dump("-p", host))
        opts.out.mkdir(mode=0o700, parents=True, exist_ok=False)
        for file in (lib, page, adapter):
            copyfile(file, opts.out / file.name)
            print(digest(file), file.name)
        print("ARM link inputs only. No OEM HMI or USB update generated.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stock", "ui23", "core", "hmi", "zig", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    for key, value in vars(args).items():
        setattr(args, key, value.absolute())
    compose(args)
