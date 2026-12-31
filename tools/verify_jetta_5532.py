"""Read-only comparison for the private LS reference and UI21/UI23 display benches.

No extraction, device access, code execution from the TAR, or install option.
Print only artifact-level measurements. Requires Python 3.11 or newer.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import tarfile

ROOT = Path(__file__).resolve().parents[1] / "emulator"
BACKUP = ROOT / "firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
GUEST = ROOT / "variants/5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar"
LS_SHA = "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f"
# The owner identified the installed update. Persistent coding, calibration
# on the head unit and the physical CAN bus have not been read back.
OWNER_REPORT = dict(installed_version_reported_by_owner="5532",
                    installed_package_reported_by_owner=BACKUP.name,
                    original_radio_reported_by_owner="RCD 510",
                    vehicle_can_variant=None)
LS_COMPONENTS = (
    "etc/rc.d/rcS", "opt/launch.sh", "opt/hal_init", "opt/pwr_agent",
    "opt/hmi", "etc/ts.conf", "etc/pointercal", "opt/feature_config.ini",
    "opt/stdplus.ini", "opt/vmf", "opt/lib/libvmf_client.so", "opt/nw_vmf_ctrl.dat",
    "opt/vgw", "opt/exlap", "opt/diag", "usr/lib/libexpat.so.0.5.0",
)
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
    return [name for name in ("camera", "vmf", "hal_init", "pwr_agent", "vgw", "jetta21", "jetta23")
            if re.search(rb"/" + name.encode() + rb"(?=[\s&]|$)", commands)]


def read(tar, name, limit=65536):
    item = tar.getmember(name)
    if not item.isfile() or item.size > limit:
        raise ValueError("Unexpected member " + name)
    with tar.extractfile(item) as stream:
        return stream.read()


def check_stage(stock, stage, paths=LS_COMPONENTS):
    """Compare the unpacked OEM inputs, excluding the emulator's writable PSS."""
    for name in paths:
        path = stage / name
        item = stock.getmember(name)
        if (path.is_symlink() or not path.is_file() or path.stat().st_size != item.size
                or read(stock, name, 1 << 24) != path.read_bytes()):
            raise ValueError("5532 LS component mismatch: " + name)
    return list(paths)


# Community PQ RX inventory, rcd330-fw/docs/uhv-nar-analysis/
# pq-ican-dbc-and-rcd330-mapping.md §2.2. Compare identifiers only.
PQ_RX_REFERENCE = frozenset((
    0x2C1, 0x359, 0x35B, 0x367, 0x369, 0x470, 0x497, 0x4DA,
    0x4DB, 0x523, 0x527, 0x555, 0x56F, 0x571, 0x575, 0x5C1,
    0x60E, 0x621, 0x625, 0x629, 0x62B, 0x62D, 0x635, 0x651,
    0x653, 0x655, 0x65D, 0x678, 0x67C, 0x6D6, 0x6D8, 0x6DA,
))


def pq_rx_comparison(vip):
    """Static candidate list in the verified LS TAR only. No claim about bus traffic."""
    # File position in this package including its header. No 5624 offsets.
    slots = struct.unpack_from("<38H", vip, 0x5A276)
    ids = set(slots) - {0xffff}
    if not PQ_RX_REFERENCE.issubset(ids) or any(key > 0x7ff for key in ids):
        raise ValueError("Unrecognized PQ RX candidate list")
    return dict(matches_reference=ids == PQ_RX_REFERENCE, unique_ids=len(ids),
                bap_ops=0x6DA in ids, bap_ops_02=0x678 in ids, bap_clima=0x6DB in ids,
                mfa_ids=[hex(key) for key in (0x629, 0x62B, 0x62D, 0x529) if key in ids],
                motor7=0x555 in ids,
                mclima_ids=[hex(key) for key in (0x3E1, 0x3E3, 0x5E1, 0x5E3) if key in ids])


def native_references(stock):
    """Static references in the LS package. None imply a live signal or a grant."""
    hmi = read(stock, "opt/hmi", 1 << 24)
    exlap = set(read(stock, "opt/exlap", 1 << 24).split(b"\0"))
    features = dict(re.findall(r"(?m)^(\w+)[ \t]*=[ \t]*(\w+)",
                               read(stock, "opt/feature_config.ini").decode("ascii")))
    shell = read(stock, "opt/launch.sh").decode("ascii", "ignore")
    power = read(stock, "opt/pwr_agent", 1 << 24)
    boot = re.compile(r"^[ \t]*(?:\./|/opt/)hmi(?:\s|$)", re.MULTILINE)
    env = dict(re.findall(r"(?m)^[ \t]*export[ \t]+(\w+)=([^\s#]+)", shell))
    scripts = {key: read(stock, "script/" + key + "_app_update.sh")
               for key in ("before", "after")}
    return dict(
        exlap_catalog_strings=[s for s in (
            "currentOutputPower", "currentTorque", "absChargingAirPressure",
            "relChargingAirPressure", "coolantTemperature", "cycleConsumptionPrimary",
            "seatHeater_zone1", "seatHeater_zone2") if s.encode() in exlap],
        build_features={k: features.get(k) for k in (
            "PLATFORM", "BRAND", "NEWBAP_ATTR", "EXLAP_ATTR", "OPS_ATTR", "CLIMATE_ATTR", "RVC_ATTR")},
        launch_exports={k: env.get(k) for k in (
            "QWS_DISPLAY", "QWS_MOUSE_PROTO", "TSLIB_TSDEVICE", "TSLIB_CALIBFILE")},
        hmi_startup=dict(
            direct_shell_command=bool(boot.search(shell)),
            power_agent_commands=[s.decode("ascii") for s in power.split(b"\0")
                                  if s.isascii() and boot.match(s.decode("ascii"))]),
        hmi_display_input_strings=[s for s in (
            "fbGetDisplayByIndex", "fbCreateWindow", "eglCreateWindowSurface",
            "eglSwapBuffers", "ts_open", "ts_read")
            if b"\0" + s.encode() + b"\0" in hmi],
        hmi_strings=[s for s in ("MSG_BAP_IPCL_SENSOR_FRONT", "MSG_BAP_IPCL_SENSOR_REAR",
                                 "Climate main Start", "vClimate_seatheater_popup Start",
                                 "CopylogtoSDHandler", "STD+6.5_DebugInfo")
                     if s.encode() in hmi],
        pss_media_scan_commented={key: b"BACKUP_PSS" in data and
                                  bool(re.search(rb"(?m)^[ \t]*#[ \t]*list_alldir /media\s*$", data))
                                  and not re.search(rb"(?m)^[ \t]*list_alldir /media\b", data)
                                  for key, data in scripts.items()})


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
                    **OWNER_REPORT, reference_sha256=checksum,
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


GUEST23 = ROOT / "variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar"


def inspect_ui23(guest):
    """Validate the separation of the display bench from update media."""
    names = set(guest.getnames())
    if len(names) != len(guest.getmembers()):
        raise ValueError("Duplicate UI23 members")
    forbidden = {"config.txt", "script", "u-boot.bin", "opt/hmi"}
    if forbidden & names or any(k.startswith("script/") for k in names):
        raise ValueError("Unexpected HMI or update files in UI23")
    if (read(guest, "etc/rc.d/rcS").splitlines()[-1] != b"exec /opt/launch.sh"
            or read(guest, "opt/launch.sh").splitlines()[-1] != b"exec /opt/vstudio/jetta23"
            or startup_references(guest) != ["jetta23"]):
        raise ValueError("Unexpected UI23 startup")
    program = guest.getmember("opt/vstudio/jetta23")
    if not program.isfile() or not program.size or not program.mode & 0o111:
        raise ValueError("Missing UI23 program")
    return dict(entries=len(names), startup_references=startup_references(guest),
                original_hmi=False, update_scripts=False, vehicle_installable=False)


def row_report_comparison(stock):
    """Compare component labels with ergosteur's 5532 ROW report (0888b66).

    These are the checksums available in the report, not authenticity checks.
    The caller independently checks the exact local LS archive before parsing.
    """
    expected = {
        "opt/hmi": "85eebc48bcb6099ba4c22038841e3907",
        "opt/launch.sh": "c2485273bdcaf3fd34d32e73eec8bd18",
        "vipImage.bin": "6ab4e48a9f6d7402f0f253ee8e2c655b",
    }
    label = re.search(rb"(?m)^AP_VER=([0-9.]+)\s*$", read(stock, "opt/stdplus.ini"))
    if not label:
        raise ValueError("Missing LS application version")
    matches = {path: hashlib.md5(read(stock, path, 1 << 24), usedforsecurity=False).hexdigest() == value
               for path, value in expected.items()}
    return dict(ls_ap_ver=label[1].decode("ascii"), row_report_ap_ver="5.9.9.9",
                published_checksum_matches=matches)


def compare_ui23(original, bench):
    if digest(original) != LS_SHA:
        raise ValueError("Different LS reference")
    with tarfile.open(original, "r:") as stock, tarfile.open(bench, "r:") as guest:
        flags = re.findall(rb"(?m)^\s*(\w+_update)\s*:\s*1\s*$", read(stock, "config.txt"))
        reference = dict(sha256=LS_SHA, entries=len(stock.getmembers()),
                         original_hmi=stock.getmember("opt/hmi").isfile(),
                         includes_ui23="opt/vstudio/jetta23" in stock.getnames(),
                         startup_references=startup_references(stock),
                         enabled_updates=[f.decode("ascii") for f in flags],
                         static_references=native_references(stock),
                         row_report_comparison=row_report_comparison(stock),
                         candidate_pq_rx=pq_rx_comparison(read(stock, "vipImage.bin", 1 << 24)))
        return dict(scope="QEMU only", **OWNER_REPORT, reference=reference,
                    ui23=dict(sha256=digest(bench), **inspect_ui23(guest)))


if __name__ == "__main__":
    import argparse
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--ui23", action="store_true", help="Check UI23 instead of UI21")
    result = compare_ui23(BACKUP, GUEST23) if cli.parse_args().ui23 else compare(BACKUP, GUEST)
    print(json.dumps(result, indent=2))
