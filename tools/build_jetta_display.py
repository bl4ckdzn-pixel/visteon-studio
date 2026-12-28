"""Assemble a UI20, UI21, UI22 or UI23 test guest locally. Never write a head-unit update."""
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
echo "JETTA21: ARM display bench"
exec /opt/vstudio/jetta21
"""
VOLUME_DIGEST = "7cfa2894825681477bc58a04b6db1866df28a808f456ae72bd65241d53ec1204"


def volume_art():
    """Decode only the original, local 5532 rail and media icons, without resizing."""
    from PIL import Image
    root = Path(__file__).resolve().parents[1] / "emulator/redux-lab/gallery-5532"
    assets = [(f"99-outros/img_popup_volume_value_{layer}_{part}.png", (width, 11))
              for layer in ("bg", "fg") for part, width in (("ml", 10), ("mc", 28), ("mr", 10))]
    assets += [("10-icones/img_popup_volume_icon_entertaiment.png", (39, 39)),
               ("01-menu-principal/img_main_page_status_line_mute.png", (39, 27))]
    payload = bytearray()
    for file, size in assets:
        with Image.open(root / file) as image:
            if image.size != size:
                raise ValueError(f"Unexpected dimensions for {file}")
            payload.extend(image.convert("RGBA").tobytes())
    if hashlib.sha256(payload).hexdigest() != VOLUME_DIGEST:
        raise ValueError("Volume artwork differs from the local 5532 LS reference")
    return bytes(payload)


def assemble(source, lab, out):
    version = "20" if out.name.endswith("-UI20-JETTA-BR10-QEMU-APENAS.tar") else "21"
    if out.name.endswith(("-UI22-JETTA-BR10-QEMU-APENAS.tar","-UI23-JETTA-BR10-QEMU-APENAS.tar")):
        from media_5532 import local_art, header
        version = "23" if "-UI23-" in out.name else "22"
        art, face = local_art()
        if ((lab / "media5532.raw").read_bytes() != art or
            (lab / "media22_assets.h").read_text() != header() or
            (lab / "VWThesis MQB Regular.ttf").read_bytes() != face):
            raise ValueError("Regenerate local 5532 graphics before building UI22")
    binary = "jetta" + version
    assets = {"arm.raw": "b8.raw", "font.raw": "font.raw", binary: binary}
    if version in ("22","23"):
        assets["media5532.raw"] = "media5532.raw"
    if source.name != "5532-redesign-QEMU-APENAS.tar" or not out.name.endswith(f"-UI{version}-JETTA-BR10-QEMU-APENAS.tar"):
        raise ValueError("Use only the QEMU base and UI20, UI21, UI22 or UI23 QEMU output")
    if out.exists():
        raise FileExistsError(out)
    with (lab / binary).open("rb") as stream:
        header = stream.read(20)
        if header[:6] != b"\x7fELF\x01\x01" or header[18:20] != b"\x28\x00":
            raise ValueError("Expected a little-endian ARM32 binary")
    if (lab / "font.raw").stat().st_size != 3670912:
        raise ValueError("Unexpected font atlas")
    sizes = [int(line.split()[2]) for line in (lab / "ui_assets.h").read_text().splitlines()
             if line.startswith("#define B8_BYTES ")]
    if not sizes or (lab / "arm.raw").stat().st_size != sizes[-1]:
        raise ValueError("The atlas does not match ui_assets.h")
    pending = {"etc/rc.d/rcS": BOOT, "opt/launch.sh": LAUNCH.replace(b"21", version.encode("ascii"))}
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
            if version in ("21","22","23"):
                volume = volume_art()
                entry = tarfile.TarInfo("opt/vstudio/volume5532.raw")
                entry.size = len(volume)
                dst.addfile(entry, io.BytesIO(volume))
            for name, target in assets.items():
                entry = tarfile.TarInfo("opt/vstudio/" + target)
                entry.mode = 0o755 if name == binary else 0o644
                path = lab / name
                entry.size = path.stat().st_size
                with path.open("rb") as stream:
                    dst.addfile(entry, stream)
        out.hardlink_to(staged)
    with out.open("rb") as stream:
        print(out.name, hashlib.file_digest(stream, "sha256").hexdigest())


if __name__ == "__main__":
    assemble(*map(Path, sys.argv[1:]))
