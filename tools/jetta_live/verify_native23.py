"""Check native page dependencies against the owner's unmodified 5532 LS."""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tarfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from verify_jetta_5532 import BACKUP, LS_SHA, check_stage, digest

# Upstream docs/cfw-rootfs.md, dmaniaa/rcd330-fw b9f86a6651409a6b3a34aeaa5f08cf507ed4a043.
# Identical executable only. The OS, VIP and entire update are separate.
IGDT_REFERENCE = "44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2"


def dump(flag, path):
    return subprocess.check_output([os.environ.get("OBJDUMP", "objdump"), flag, path],
                                   text=True, env={**os.environ, "LC_ALL": "C"})


def functions(path):
    return {line.split()[-1] for line in dump("-T", path).splitlines()
            if re.search(r"\bDF\s+\.text\s+", line)}


def imports_from(path):
    return {line.split()[-1] for line in dump("-T", path).splitlines() if "*UND*" in line}


def verify_layers(hmi):
    """Read only the layer, root count and touch count of the two IGDT screens."""
    if digest(hmi) != IGDT_REFERENCE:
        raise ValueError("Unexpected HMI for the IGDT reference")
    data = hmi.read_bytes()
    # Layout of scr_table from the pinned src/hmi/tools/gen_igdt_tables.py.
    # The on-disk address is derived from the ELF load segment, not the RAM
    # layout of any running unit. This metadata cannot establish focus.
    phoff = struct.unpack_from("<I", data, 28)[0]
    size, count = struct.unpack_from("<HH", data, 42)
    table = 0x4536A4
    for index in range(count):
        kind, offset, base, _, length = struct.unpack_from("<5I", data, phoff + size*index)
        if kind == 1 and base <= table and table + 255*16 <= base + length:
            for screen, expected in ((0x0A, (0, 3, 60)), (0x1A, (25, 12, 4))):
                actual = struct.unpack_from("<BxBB", data, offset + table - base + 16*screen)
                if actual != expected:
                    raise ValueError("Unexpected IGDT screen layout")
            print("5532 LS screen table verified: vehicle layer 0 and OPS layer 25")
            return
    raise ValueError("Missing IGDT screen table")


def verify(stage, work):
    driver = "usr/lib/libGLESv2-fb.so.2.0.0"
    if digest(BACKUP) != LS_SHA:
        raise ValueError("Different 5532 LS archive")
    with tarfile.open(BACKUP, "r:") as archive:
        check_stage(archive, stage, [driver, "opt/hmi"])
        sym = archive.getmember("usr/lib/libGLESv2.so.2")
        if not sym.issym() or sym.linkname != Path(driver).name:
            raise ValueError("Unexpected 5532 GLES driver")
    page = work / "libui23page.so"
    raw = page.read_bytes()
    if raw[:6] != b"\x7fELF\x01\x01" or raw[16:20] != b"\x03\0\x28\0":
        raise ValueError("Expected an ARM32 page module")
    dynamic = dump("-p", page)
    if set(re.findall(r"NEEDED\s+(\S+)", dynamic)) != {"libui23.so", "libGLESv2.so.2"}:
        raise ValueError("Unexpected page dependency")
    exports = functions(page)
    if not all("ui23_native_" + name in exports for name in ("prepare","start","stop","pause","target","tick")):
        raise ValueError("Missing page entry point")
    if not {"ui23_igdt_start", "ui23_igdt_uncovered", "ui23_igdt_post", "ui23_igdt_pump"} <= exports:
        raise ValueError("Missing IGDT input adapter")
    imports = imports_from(page)
    gl = {"glIsTexture", "glGetError", "glGetIntegerv", "glPixelStorei", "glBindTexture", "glTexSubImage2D"}
    if not gl <= imports or not gl <= functions(stage / driver):
        raise ValueError("GLES functions unavailable in 5532 LS")
    if imports - functions(stage / driver) - functions(work / "libui23.so") - {"getenv"}:
        raise ValueError("Page imports outside GLES and UI23")
    print("ARM native page linked to", len(imports & functions(stage / driver)), "functions from the stock LS GLES driver")
    hmi = stage / "opt/hmi"
    verify_layers(hmi)
    # Linkage of page -> driver does not imply linkage of HMI -> page.
    deps = set(re.findall(r"NEEDED\s+(\S+)", dump("-p", hmi)))
    referenced = sorted(s for s in imports_from(hmi) & exports if s.startswith("ui23_"))
    print("Stock 5532 LS HMI matches IGDT reference. Direct dependency on page:",
          page.name in deps, "imported page functions:", referenced)


if __name__ == "__main__":
    verify(*map(Path, sys.argv[1:]))
