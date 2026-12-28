"""Build a QEMU-only storage probe. OEM starts as usual, UI21 stays inert.

No graphical or service takeover, no installation metadata, no device I/O.
"""
import copy
import gzip
import hashlib
import io
import json
from pathlib import Path
import tarfile
import tempfile

from verify_jetta_5532 import BACKUP, GUEST, ROOT, compare, digest, startup_references

PROBE = ROOT / "variants/5532-OEM-UI21-COMPACTA-QEMU-APENAS.tar"
MEASURED_GUEST = "3b087e56c0e6aff741ff638faaec86b8658a5f50d9903d1ef60d4bf3bb834528"
PAYLOAD = {"opt/vstudio/" + name for name in ("jetta21", "font.raw", "b8.raw", "volume5532.raw")}


ATLAS = "opt/vstudio/b8.raw"


def staged_name(name):
    return name + ".gz" if name == ATLAS else name


def included(name):
    return name not in {"script", "config.txt", "u-boot.bin"} and not name.startswith("script/")


def fingerprint(tar, item):
    if item.isfile():
        with tar.extractfile(item) as stream:
            return hashlib.file_digest(stream, "sha256").hexdigest()
    return item.linkname


def check(stock, guest, path):
    originals = {i.name for i in stock.getmembers() if included(i.name)}
    with tarfile.open(path, "r:") as staged:
        names = staged.getnames()
        if set(names) != originals | {staged_name(k) for k in PAYLOAD} or len(names) != len(set(names)):
            raise ValueError("Unexpected entries")
        for item in staged.getmembers():
            packed = item.name == staged_name(ATLAS)
            key = ATLAS if packed else item.name
            extra = key in PAYLOAD
            source = guest if extra else stock
            base = source.getmember(key)
            if item.type != base.type or item.mode != (0o444 if extra else base.mode & 0o7777):
                raise ValueError("Changed type or permissions: " + item.name)
            if packed:
                with staged.extractfile(item) as raw, gzip.GzipFile(fileobj=raw, mode="rb") as decoded:
                    data = decoded.read(base.size + 1)
                    if len(data) != base.size or hashlib.sha256(data).hexdigest() != fingerprint(source, base):
                        raise ValueError("Unexpected atlas")
            elif fingerprint(staged, item) != fingerprint(source, base):
                raise ValueError("Changed entry: " + item.name)
        if startup_references(staged) != startup_references(stock):
            raise ValueError("Unexpected startup changes")
        return dict(scope="QEMU only", vehicle_installable=False, ui21_enabled=False,
                    preserved_entries=len(originals), inert_files=len(PAYLOAD),
                    atlas_bytes=guest.getmember(ATLAS).size,
                    atlas_gzip_bytes=staged.getmember(staged_name(ATLAS)).size,
                    startup_references=startup_references(staged),
                    staged_bytes=path.stat().st_size, staged_sha256=digest(path))


def prepare():
    info = compare(BACKUP, GUEST)
    if info["bench_sha256"] != MEASURED_GUEST or set(info["bench_files_bytes"]) != PAYLOAD:
        raise ValueError("Expected the tested UI21 guest")
    with tarfile.open(BACKUP, "r:") as stock, tarfile.open(GUEST, "r:") as guest:
        if PROBE.exists():
            return check(stock, guest, PROBE)
        with tempfile.TemporaryDirectory(dir=PROBE.parent) as tmp:
            path = Path(tmp) / "probe.tar"
            with tarfile.open(path, "x:") as dst:
                for entry in stock:
                    if included(entry.name):
                        dst.addfile(copy.copy(entry), stock.extractfile(entry) if entry.isfile() else None)
                for key in sorted(PAYLOAD):
                    entry = copy.copy(guest.getmember(key))
                    entry.mode = 0o444
                    if key == ATLAS:
                        with guest.extractfile(entry) as raw:
                            data = gzip.compress(raw.read(), compresslevel=1, mtime=0)
                        entry.name, entry.size = staged_name(key), len(data)
                        dst.addfile(entry, io.BytesIO(data))
                    else:
                        dst.addfile(entry, guest.extractfile(entry))
            result = check(stock, guest, path)
            PROBE.hardlink_to(path)
            return result


if __name__ == "__main__":
    print(json.dumps(prepare(), indent=2))
