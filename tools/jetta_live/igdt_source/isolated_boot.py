"""Filter one local QEMU newc image. No extraction, device or installer."""
import gzip
import hashlib
import json
from pathlib import Path
import stat

from assemble_ui23 import (ASSET, BENCH_QT_SHA, FONTS, IGDT_REFERENCE, LIB_DIRS, LIB_NAME,
                           LS_SHA, local_input, member_data)


def check(ok, name):
    if not ok:
        raise ValueError("Invalid isolated UI23 bench input: " + str(name))


def selected_art(folder, hmi, stock, report):
    """Only the integrated host and byte-identical LS artwork are imported."""
    root = folder.resolve(strict=True)
    check(not folder.is_symlink() and root.name == "UI23" and hmi == root / "opt/hmi"
          and report.get("host_needed"), "embedded UI23 host")
    with local_input(root / "integracao.json", 4 << 20) as stream:
        manifest = json.load(stream)
    check(manifest["entrypoint"] == "opt/hmi" and manifest["stock_sha256"] == LS_SHA
          and manifest["stock_hmi_included"] is False and manifest["installable"] is False,
          "manifest")
    files = manifest["files"]
    host = files["opt/hmi"]
    check(host["kind"] == "hmi" and host["source"] == "UI23"
          and host["sha256"] == report["sha256"]["opt/hmi"] != IGDT_REFERENCE
          and host["needed"] == report["host_needed"], "host manifest")
    art = {}
    actual = set()
    for path in root.rglob("*"):
        check(not path.is_symlink(), path)
        if path.is_dir():
            continue
        name = path.relative_to(root).as_posix()
        if name == "integracao.json":
            continue
        actual.add(name)
        with local_input(path, 64 << 20) as stream:
            data = stream.read()
        info = files[name]
        check(info["size"] == len(data) and info["sha256"] == hashlib.sha256(data).hexdigest(), name)
        if name == "opt/hmi":
            continue
        if name.startswith("opt/gresfiles/"):
            check((name in FONTS or ASSET.fullmatch(name[4:])) and info["source"] == name
                  and info["kind"] == ("font" if name in FONTS else "asset")
                  and not data.startswith((b"#!", b"\x7fELF"))
                  and data == member_data(stock, stock.getmember(name)), name)
            art[name] = data
        else:
            # Never overlay libraries, scripts or services from the folder.
            check(info["kind"] in ("library", "loader", "bench_qt_only")
                  and path.parent.relative_to(root).as_posix() in LIB_DIRS
                  and LIB_NAME.fullmatch(path.name) and data.startswith(b"\x7fELF"), name)
            if name == "usr/lib/libQtCore.so.4":
                check(info["sha256"] == BENCH_QT_SHA, name)
    check(actual == set(files) and set(FONTS) < set(art), "file inventory")
    report["isolated_art"] = {"assets": len(art)-len(FONTS), "fonts": len(FONTS),
                              "stock_hmi_in_ram": False, "services": "unchanged QEMU guest"}
    return art


def filter_guest(cache, ram, art):
    """Retain the cached services verbatim, discard ALL old art and opt/hmi."""
    required = set(art) | {"opt", "opt/gresfiles", "opt/hmi", "usr/lib/libQtCore.so.4"}
    with gzip.open(cache, "rb") as src, gzip.open(ram, "xb", compresslevel=1) as dst:
        while True:
            header = src.read(110)
            check(len(header) == 110 and header[:6] == b"070701", "newc")
            fields = [int(header[i:i+8], 16) for i in range(6, 110, 8)]
            mode, n, size = fields[1], fields[11], fields[6]
            check(0 < n <= 4096 and size <= 64 << 20, "record sizes")
            raw = src.read(n + (-(110+n) % 4))
            payload = src.read(size + (-size % 4))
            check(len(raw) >= n and raw[n-1] == 0 and b"\0" not in raw[:n-1]
                  and len(payload) >= size, "malformed record")
            name = raw[:n-1].decode().removeprefix("./")
            check(name == "." or (not name.startswith("/") and ".." not in name.split("/")
                                   and str(Path(name)) == name), name)
            if name in required:
                required.remove(name)
            if name in ("opt", "opt/gresfiles"):
                check(stat.S_ISDIR(mode), name)
            if name == "usr/lib/libQtCore.so.4":
                check(hashlib.sha256(payload[:size]).hexdigest() == BENCH_QT_SHA, name)
            if name == "opt/hmi" or name.startswith("opt/gresfiles/"):
                if name == "opt/hmi":
                    check(hashlib.sha256(payload[:size]).hexdigest() == IGDT_REFERENCE, name)
                continue
            dst.write(header + raw + payload)
            if name == "TRAILER!!!":
                check(not required and not any(src.read(4097)) and not src.read(1), "cache inventory")
                break
