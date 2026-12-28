"""Read-only comparison for the private LS reference and UI21 display bench.

No extraction, device access, code execution from the TAR, or install option.
Print only artifact-level measurements. Requires Python 3.11 or newer.
"""
from pathlib import Path
import hashlib
import json
import re
import tarfile

ROOT = Path(__file__).resolve().parents[1] / "emulator"
BACKUP = ROOT / "firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
GUEST = ROOT / "variants/5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar"
LS_SHA = "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f"
ART = [("popup_volume_value_" + layer + "_" + part, width * 11)
       for layer in ("bg", "fg") for part, width in (("ml", 10), ("mc", 28), ("mr", 10))]
ART += [("popup_volume_icon_entertaiment", 39 * 39), ("main_page_status_line_mute", 39 * 27)]


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def startup_references(archive):
    """Report command mentions only. A conditional branch need not run."""
    code = b"\n".join(read(archive, k) for k in ("etc/rc.d/rcS", "opt/launch.sh"))
    commands = b"\n".join(line.partition(b"#")[0] for line in code.splitlines())
    return [name for name in ("camera", "vmf", "hal_init", "pwr_agent", "jetta21")
            if re.search(rb"/" + name.encode() + rb"(?=[\s&]|$)", commands)]


def read(tar, name, limit=65536):
    item = tar.getmember(name)
    if not item.isfile() or item.size > limit:
        raise ValueError("Unexpected member " + name)
    with tar.extractfile(item) as stream:
        return stream.read()


def unpack_rgba(data, pixels):
    """Decode the eight 5532 RLE RGBA sprites. No resampling or color changes."""
    raw = bytearray()
    i = 0
    while i < len(data):
        op = data[i]
        i += 1
        n = 1 + (op & 127)
        size = 4 if op & 128 else 4 * n
        if i + size > len(data) or len(raw) + n * 4 > 4 * pixels:
            raise ValueError("Invalid 5532 texture")
        raw.extend(data[i:i+size] * (n if op & 128 else 1))
        i += size
    if len(raw) != pixels * 4:
        raise ValueError("Incomplete 5532 texture")
    return raw


def compare(original, bench):
    checksum = digest(original)
    if checksum != LS_SHA:
        raise ValueError("Unrecognized reference. Expected the preserved 5532 LS package.")
    with tarfile.open(original, "r:") as stock, tarfile.open(bench, "r:") as guest:
        a, b = set(stock.getnames()), set(guest.getnames())
        if len(b) != len(guest.getmembers()):
            raise ValueError("Duplicate bench members")
        if {"config.txt", "u-boot.bin", "script", "opt/hmi", "opt/gresfiles"} & b or any(
                k.startswith(("script/", "opt/gresfiles/")) for k in b):
            raise ValueError("Unexpected installation or HMI files on the bench")
        if (read(guest, "etc/rc.d/rcS").splitlines()[-1] != b"exec /opt/launch.sh"
                or read(guest, "opt/launch.sh").splitlines()[-1] != b"exec /opt/vstudio/jetta21"):
            raise ValueError("Unexpected display startup path")
        art = b"".join(unpack_rgba(read(stock, "opt/gresfiles/img_" + key + "_ovg.bin"), pixels)
                       for key, pixels in ART)
        if art != read(guest, "opt/vstudio/volume5532.raw"):
            raise ValueError("UI21 volume sprites differ from LS")
        checked = [k for k in a if k.lower().endswith((".wav", ".mp3", ".ogg"))]
        same = {}
        for key in ["kernelImage", "vipImage.bin", "opt/audio_proc", "opt/carplayd",
                    "opt/camera", "opt/launch.sh", "etc/rc.d/rcS", *sorted(checked)]:
            same[key] = key in b and read(stock, key, 1 << 26) == read(guest, key, 1 << 26)
        if not checked or any(not same[key] for key in checked):
            raise ValueError("Sound files differ")
        sizes = {k: guest.getmember(k).size for k in sorted(b) if k.startswith("opt/vstudio/")}
        cfg = read(stock, "config.txt").decode("ascii", "ignore")
        updates = [key for key in ("kernel_update", "bootloader_update", "vip_update",
                                   "bt_update", "middleware_update")
                   if re.search(rf"(?m)^\s*{key}\s*:\s*1\s*$", cfg)]
        return dict(scope="QEMU only", vehicle_installable=False,
                    installed_version_reported_by_owner="5516", reference_sha256=checksum,
                    reference_enabled_updates=updates,
                    startup_references=dict(reference=startup_references(stock),
                                            bench=startup_references(guest)),
                    bench_excludes_original_hmi="opt/hmi" not in b,
                    reference_hmi_sha256=hashlib.sha256(read(stock, "opt/hmi", 1 << 24)).hexdigest(),
                    reference_fields=[s for s in read(stock, "opt/stdplus.ini").decode("ascii", "ignore")
                                      .splitlines() if s.startswith(("CUSTM_PQ=", "CODINGS=", "PACK_TYPE="))],
                    reference_entries=len(a), reference_hmi_bytes=stock.getmember("opt/hmi").size,
                    reference_graphics=sum(k.startswith("opt/gresfiles/") for k in a),
                    reference_popup_volume=sum("/img_popup_volume_" in k for k in a),
                    bench_sha256=digest(bench), bench_entries=len(b), bench_files_bytes=sizes,
                    bench_payload_bytes=sum(sizes.values()), identical_volume_sprites=len(ART),
                    identical_audio_files=len(checked), byte_identical=same)


if __name__ == "__main__":
    print(json.dumps(compare(BACKUP, GUEST), indent=2))
