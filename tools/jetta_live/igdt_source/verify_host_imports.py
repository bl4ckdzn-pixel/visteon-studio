"""Offline import check for the 3g ARM bench. Does not launch code or produce an update."""
import argparse
from pathlib import Path
import re
import tarfile
import tempfile

from link_bench import (check_arm, check_integrated_host, check_shared_host, directory, dump, imports_from,
                        local_file, shared_modules)
from verify_native23 import BACKUP, IGDT_REFERENCE, LS_SHA, digest

QT = "libQtCore.so.4"


def exported(table):
    result = set()
    for line in table.splitlines():
        fields = line.split()
        if (len(fields) < 6 or fields[1] not in ("g", "w") or "*UND*" in fields
                or ".hidden" in fields or ".internal" in fields):
            continue
        version = fields[-2] if len(fields) >= 7 else ""
        if not version.startswith("("):
            result.add((fields[-1], ""))
        if version:
            result.add((fields[-1], version.strip("()")))
    return result


def required(table):
    result = set()
    for line in table.splitlines():
        fields = line.split()
        if "*UND*" not in fields or "w" in fields[:-1]:
            continue
        version = fields[-2] if fields[-2].startswith("(") else ""
        result.add((fields[-1], version.strip("()")))
    return result


def copy_symbols(relocs):
    # Stock non-PIE can refer to Qt data via COPY relocations instead of UND.
    return set(re.findall(r"^\s*[0-9a-fA-F]+\s+R_ARM_COPY\s+(\S+)", relocs, re.M))


def verify(host, shared, stage):
    stock = local_file(stage, stage / "opt/hmi")
    needed = set(check_shared_host(host, with_popups=True) if shared else check_integrated_host(host, stock))
    modules = shared_modules(shared) if shared else []
    qt = local_file(stage, stage / "usr/lib" / QT)
    if digest(stock) != IGDT_REFERENCE or digest(BACKUP) != LS_SHA:
        raise ValueError("unexpected LS baseline")
    check_arm(qt, 3)
    for module in modules:
        needed.update(re.findall(r"^\s*NEEDED\s+(\S+)", dump("-p", module), re.M))
    needed.difference_update(m.name for m in modules)
    needed.remove(QT)
    needed.add("ld-linux.so.3")
    imports, provided = set(), set()
    for item in [host, *modules]:
        table = dump("-T", item)
        imports.update(required(table))
        if item != host:
            provided.update(exported(table))

    # Use the original TAR, not the emulated graphics drivers in the cache.
    # Only read the regular library behind each expected SONAME. No TAR paths
    # or symlinks are created on disk.
    with tarfile.open(BACKUP, "r:") as tar, tempfile.TemporaryDirectory() as tmp:
        names = set(tar.getnames())
        if any(Path(name).name.startswith("libQtCore.so") for name in names):
            raise ValueError("expected an LS update without the base Qt library")
        for name in sorted(needed):
            key = next((f"{base}/{name}" for base in ("opt/lib", "lib", "usr/lib")
                        if f"{base}/{name}" in names), None)
            if not key:
                raise ValueError(f"missing {name} in LS update")
            lib = Path(tmp) / "dependency.arm"
            with tar.extractfile(key) as src:
                lib.write_bytes(src.read())
            check_arm(lib, 3)
            provided.update(exported(dump("-T", lib)))

    unresolved = imports - provided
    qt_exports = exported(dump("-T", qt))
    if unresolved - qt_exports:
        raise ValueError(f"unresolved imports {sorted(unresolved - qt_exports)}")
    stock_qt = imports_from(stock) | copy_symbols(dump("-R", stock))
    extra = {name for name, _ in unresolved} - stock_qt
    if extra:
        raise ValueError(f"new imports relying on the Qt stand-in: {sorted(extra)}")
    print(f"ARM imports: {len(imports)} distinct strong references, "
          f"{len(imports - unresolved)} covered by LS archive or UI23 modules, "
          f"{len(unresolved)} Qt names also referenced by the stock HMI.")
    print("The device's Qt binary is absent. This checks symbol references only, not runtime ABI or boot.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("--shared-dir", type=directory, help="omit for the in-process UI23 build")
    parser.add_argument("--stage", type=directory, required=True)
    args = parser.parse_args()
    verify(args.host, args.shared_dir, args.stage)
