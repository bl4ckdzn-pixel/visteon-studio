#!/usr/bin/env python3
"""Assemble an offline ARM UI23 dependency tree. No device output or execution."""
import argparse
from collections import deque
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import sys
import tarfile
import tempfile

from link_bench import check_arm, check_integrated_host, dependencies, dump
from verify_host_imports import exported, required
from verify_native23 import IGDT_REFERENCE, LS_SHA, digest

LIB_DIRS = ("opt/lib", "lib", "usr/lib")
LOADER = "ld-linux.so.3"
QT = "libQtCore.so.4"
BENCH_QT_SOURCE = "emulator/rcd330-fw/tools/prebuilt/libQtCore.so.4"
BENCH_QT_SHA = "8f331cff08aa307a591b2f820bbc21f687aae52182d068241d329e3a7fce2f63"
FONTS = ("opt/gresfiles/VWThesis MQB Light.ttf", "opt/gresfiles/VWThesis MQB Regular.ttf")
LIB_NAME = re.compile(r"(?:lib[A-Za-z0-9_.+-]+\.so(?:\.[0-9]+)*|ld-linux\.so\.3)")
ASSET = re.compile(r"gresfiles/[A-Za-z0-9_+.-]+\.bin")


def local_input(path, limit):
    # Only read local, regular files. Never follow a symlink in place of an input.
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    info = os.fstat(fd)
    if not stat.S_ISREG(info.st_mode) or not 0 < info.st_size <= limit:
        os.close(fd)
        raise ValueError(f"invalid input: {path}")
    return os.fdopen(fd, "rb")


def asset_paths(path):
    if path is None:
        return []
    with local_input(path, 1 << 20) as src:
        lines = src.read().decode("utf-8").splitlines()
    names = set()
    for line in lines:
        if not line:
            continue
        if not ASSET.fullmatch(line):
            raise ValueError(f"invalid asset path: {line!r}")
        names.add("opt/" + line)
    if not names:
        raise ValueError("empty asset selection")
    return sorted(names)


def verify_interpreter(path):
    """Verify the PT_INTERP of an already validated ARM ELF32 host."""
    data = path.read_bytes()
    offset, = struct.unpack_from("<I", data, 28)
    size, count = struct.unpack_from("<HH", data, 42)
    if size != 32 or offset + size * count > len(data):
        raise ValueError("invalid ELF program header table")
    interpreters = []
    for i in range(count):
        kind, pos, _, _, length = struct.unpack_from("<5I", data, offset + i * size)
        if kind == 3:
            if pos + length > len(data):
                raise ValueError("truncated ELF interpreter")
            interpreters.append(data[pos:pos + length])
    if interpreters != [f"/lib/{LOADER}\0".encode("ascii")]:
        raise ValueError("unexpected ARM interpreter")


def resolve_lib(members, name, directories=LIB_DIRS):
    """Resolve only relative library aliases within a single known TAR directory."""
    if not LIB_NAME.fullmatch(name):
        raise ValueError(f"unexpected library name: {name!r}")
    for base in directories:
        original = key = f"{base}/{name}"
        if key not in members:
            continue
        seen = set()
        while True:
            if key in seen or key not in members:
                raise ValueError(f"invalid library chain: {original}")
            seen.add(key)
            entry = members[key]
            if entry.isfile():
                return original, key
            if not entry.issym() or not re.fullmatch(r"[A-Za-z0-9_+-][A-Za-z0-9_.+-]*", entry.linkname):
                raise ValueError(f"invalid library alias: {key}")
            key = f"{base}/{entry.linkname}"
    return None


def pinned_qt(path):
    with local_input(path, 8 << 20) as src:
        data = src.read()
    if hashlib.sha256(data).hexdigest() != BENCH_QT_SHA:
        raise ValueError("unexpected bench Qt binary")
    return data


def compare_candidates(archive, members, name, data):
    # The LS TAR has two libgcc_s.so.1 entries in different directories.
    # Both must be byte-identical before collapsing them to one file.
    for base in LIB_DIRS:
        found = resolve_lib(members, name, (base,))
        if found and member_data(archive, members[found[1]]) != data:
            raise ValueError(f"conflicting LS library versions: {name}")


def verify_symbols(root, files):
    """Check strong references, including Qt's transitive libraries, offline."""
    symbols, imports = set(), {}
    for path, meta in files.items():
        if "needed" in meta:
            table = dump("-T", root / path)
            symbols.update(exported(table))
            imports[path] = required(table)
    for path, refs in imports.items():
        if refs - symbols:
            raise ValueError(f"unresolved strong references in {path}: {sorted(refs - symbols)[:5]}")
    return {path: len(refs) for path, refs in imports.items()}


def member_data(archive, entry):
    if not entry.isfile() or entry.issparse() or not 0 < entry.size <= 32 << 20:
        raise ValueError(f"expected a regular file: {entry.name}")
    with archive.extractfile(entry) as src:
        data = src.read()
    if len(data) != entry.size:
        raise ValueError(f"short member: {entry.name}")
    return data


def publish(source, destination):
    """Atomic exclusive directory rename including an already empty destination."""
    libc = ctypes.CDLL(None, use_errno=True)
    src, dest = os.fsencode(source), os.fsencode(destination)
    if sys.platform == "darwin":
        rc = libc.renamex_np(src, dest, 4)  # RENAME_EXCL
    elif sys.platform.startswith("linux") and hasattr(libc, "renameat2"):
        rc = libc.renameat2(-100, src, -100, dest, 1)  # AT_FDCWD, RENAME_NOREPLACE
    else:
        raise RuntimeError("exclusive directory rename unavailable")
    if rc:
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err), str(destination))


def populate(root, archive, hmi, assets, bench_qt=None):
    members = {m.name: m for m in archive.getmembers()}
    if len(members) != len(archive.getmembers()):
        raise ValueError("duplicate member names in LS reference")
    if bench_qt is not None and any(Path(name).name.startswith("libQtCore.so") for name in members):
        raise ValueError("cannot mix bench and OEM Qt")
    files = {}

    def put(name, data, origin, kind):
        path = root / name
        path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        checksum = hashlib.sha256(data).hexdigest()
        if checksum == IGDT_REFERENCE:
            raise ValueError("original HMI forbidden in UI23")
        with path.open("xb") as f:
            f.write(data)
        path.chmod(0o700 if kind in ("hmi", "loader") else 0o600)
        if digest(path) != checksum:
            raise ValueError(f"write failed: {name}")
        files[name] = dict(sha256=checksum, size=len(data), source=origin, kind=kind)
        return path

    with local_input(hmi, 64 << 20) as source:
        host = put("opt/hmi", source.read(), "UI23", "hmi")
    # The original executable only exists in a private scratch directory for
    # static comparison. No archive-derived filename is used for that copy.
    with tempfile.TemporaryDirectory() as scratch:
        original = Path(scratch) / "reference"
        original.write_bytes(member_data(archive, members["opt/hmi"]))
        direct = check_integrated_host(host, original)

    verify_interpreter(host)
    files["opt/hmi"]["interpreter"] = f"/lib/{LOADER}"
    files["opt/hmi"]["needed"] = direct
    pending = deque([LOADER, *direct])
    seen, missing = set(), []
    while pending:
        name = pending.popleft()
        if name in seen:
            continue
        seen.add(name)
        found = resolve_lib(members, name)
        if name == QT and bench_qt is not None:
            dest = f"usr/lib/{QT}"
            path = put(dest, pinned_qt(bench_qt), BENCH_QT_SOURCE, "bench_qt_only")
        elif found is None:
            missing.append(name)
            continue
        else:
            dest, key = found
            data = member_data(archive, members[key])
            if bench_qt is not None:
                compare_candidates(archive, members, name, data)
            kind = "loader" if name == LOADER else "library"
            path = put(dest, data, key, kind)
        check_arm(path, 3)
        children = dependencies(path, name)
        files[dest]["needed"] = children
        pending.extend(children)
    if f"lib/{LOADER}" not in files or missing != ([QT] if bench_qt is None else []):
        raise ValueError(f"unexpected missing libraries: {missing}")

    for key in (*FONTS, *assets):
        if key not in members:
            raise ValueError(f"missing LS asset: {key}")
        put(key, member_data(archive, members[key]), key, "font" if key in FONTS else "asset")

    report = dict(scope="Bancada ARM da UI23. Sem instalador USB.", installable=False,
                  stock_sha256=LS_SHA, entrypoint="opt/hmi", stock_hmi_included=False,
                  direct_needed=direct, missing_needed=missing, files=files,
                  limitations=["Qt da central ausente no TAR de referência.",
                               "Serviços de inicialização, dados, áudio e controle do visor e toque externos.",
                               "A seleção de recursos cobre apenas as telas informadas."])
    if bench_qt is not None:
        report.update(bench_qt=dict(source=BENCH_QT_SOURCE, sha256=BENCH_QT_SHA,
                                    path=f"usr/lib/{QT}", oem=False),
                      missing_oem=[QT], strong_imports_checked=verify_symbols(root, files))
        report["limitations"].append(
            "O Qt desta pasta serve apenas para bancada. O Qt original da central continua ausente. "
            "A análise estática não confirma a compatibilidade em execução.")
    with (root / "integracao.json").open("x", encoding="utf-8") as out:
        json.dump(report, out, indent=2, sort_keys=True, ensure_ascii=False)
        out.write("\n")
    return report


def assemble(stock, hmi, out, assets=None, bench_qt=None):
    if out.name != "UI23" or not out.parent.is_dir() or out.parent.is_symlink():
        raise ValueError("--out must be a new UI23 folder in an existing directory")
    if os.path.lexists(out):
        raise FileExistsError(out)
    selection = asset_paths(assets)
    with local_input(stock, 300 << 20) as src:
        if hashlib.file_digest(src, "sha256").hexdigest() != LS_SHA:
            raise ValueError("unexpected LS archive")
        src.seek(0)
        with tarfile.open(fileobj=src, mode="r:") as archive, \
                tempfile.TemporaryDirectory(dir=out.parent, prefix=".ui23-") as tmp:
            root = Path(tmp) / "UI23"
            root.mkdir(mode=0o700)
            report = populate(root, archive, hmi, selection, bench_qt=bench_qt)
            publish(root, out)
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for arg in ("stock", "hmi", "out"):
        cli.add_argument("--" + arg, type=Path, required=True)
    cli.add_argument("--assets", type=Path, help="List of gresfiles/*.bin paths, one per line")
    cli.add_argument("--bench-qt", type=Path, metavar="PATH",
                     help="Opt in to the pinned ARM Qt substitute from the QEMU bench. OEM Qt remains absent.")
    report = assemble(**vars(cli.parse_args()))
    print(f"UI23 bench, {len(report['files'])} files + manifest. Missing: {report['missing_needed']}")
    if "bench_qt" in report:
        print("Bench Qt only. OEM Qt is missing. Not installable.")
