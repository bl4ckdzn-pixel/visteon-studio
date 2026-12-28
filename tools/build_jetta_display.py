"""Assemble a UI20 test guest locally. Never write a head-unit update."""
import copy
import hashlib
import io
import sys
import tarfile
import tempfile
from pathlib import Path

BOOT = b"#!/bin/sh\nexec /opt/launch.sh\n"
LAUNCH = b"""#!/bin/sh
unset LD_PRELOAD
echo /sbin/mdev > /proc/sys/kernel/hotplug
# The deferred phase registers the virtual Atmel touchscreen.
cat /proc/deferred_initcalls >/dev/null &
echo "JETTA20: ARM display bench"
exec /opt/vstudio/jetta20
"""
ASSETS = {"arm.raw": "b8.raw", "font.raw": "font.raw", "jetta20": "jetta20"}


def assemble(source, lab, out):
    if source.name != "5532-redesign-QEMU-APENAS.tar" or not out.name.endswith("-UI20-JETTA-BR10-QEMU-APENAS.tar"):
        raise ValueError("Use only the QEMU base and UI20 QEMU output")
    if out.exists():
        raise FileExistsError(out)
    with (lab / "jetta20").open("rb") as stream:
        header = stream.read(20)
        if header[:6] != b"\x7fELF\x01\x01" or header[18:20] != b"\x28\x00":
            raise ValueError("Expected a little-endian ARM32 binary")
    if (lab / "font.raw").stat().st_size != 3670912:
        raise ValueError("Unexpected font atlas")
    sizes = [int(line.split()[2]) for line in (lab / "ui_assets.h").read_text().splitlines()
             if line.startswith("#define B8_BYTES ")]
    if not sizes or (lab / "arm.raw").stat().st_size != sizes[-1]:
        raise ValueError("The atlas does not match ui_assets.h")
    pending = {"etc/rc.d/rcS": BOOT, "opt/launch.sh": LAUNCH}
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        staged = Path(tmp) / "guest.tar"
        with tarfile.open(source) as base, tarfile.open(staged, "x") as dst:
            for item in base:
                key = item.name.removeprefix("./")
                if key in ("opt/hmi", "opt/gresfiles") or key.startswith("opt/gresfiles/"):
                    continue
                if key in ("script", "config.txt", "u-boot.bin") or key.startswith(("script/", "opt/vstudio/")):
                    raise ValueError("Unexpected base for display test")
                if key in pending:
                    data = pending.pop(key)
                    entry = copy.copy(item)
                    entry.size = len(data)
                    dst.addfile(entry, io.BytesIO(data))
                else:
                    dst.addfile(item, base.extractfile(item) if item.isfile() else None)
            if pending:
                raise ValueError("QEMU startup files missing")
            for name, target in ASSETS.items():
                entry = tarfile.TarInfo("opt/vstudio/" + target)
                entry.mode = 0o755 if name == "jetta20" else 0o644
                path = lab / name
                entry.size = path.stat().st_size
                with path.open("rb") as stream:
                    dst.addfile(entry, stream)
        out.hardlink_to(staged)
    with out.open("rb") as stream:
        print(out.name, hashlib.file_digest(stream, "sha256").hexdigest())


if __name__ == "__main__":
    assemble(*map(Path, sys.argv[1:]))
