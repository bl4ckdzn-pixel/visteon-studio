"""Prepare a local 5532 QEMU bench with the UI23.1 VMF panel alongside the OEM HMI.

Only local inputs are read. No installer, extraction or vehicle/device access.
Python 3.11 or newer.
"""
import argparse
import copy
import gzip
import io
from pathlib import Path
import shutil
import sys
import tarfile
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from probe_jetta_5532 import ATLAS, fingerprint, included, staged_name
from verify_jetta_5532 import BACKUP, GUEST23, LS_SHA, digest, inspect_ui23, read

UI23_SHA = "3e1127ae2cf8c8ca06ea748500578bbc7c48b87988dacae868adec515844a07f"
LAUNCH = "opt/launch.sh"
CLIENT = "opt/vstudio/jetta23-vmf"
DISPLAY = "opt/vstudio/arm23-display"
FONT = "opt/vstudio/font.raw"
ART = (ATLAS, "opt/vstudio/media5532.raw")
COMPACT = "opt/vstudio/discover.raw"
# UI23.1 ui_assets.h: dpFront.offset up to the final B8_BYTES.
DISCOVER_START = 90_948_418
DISCOVER_END = 107_446_686

# 5532 launch.sh returns after starting the OEM services. The client retries
# its VMF subscription while they come up. Atomic mkdir in the guest's tmpfs
# admits only one listener per boot, even if launch.sh is invoked twice.
START = b"""
(
    umask 077
    mkdir /tmp/jetta-panel || exit 0
    exec /opt/vstudio/jetta23-vmf </dev/null >/tmp/jetta-panel/boot.log 2>&1
) &
"""


# The reader starts even if there is no virtual display. Only the isolated
# test adapter may touch the QEMU framebuffer. It is never used for a car.
NATIVE_FRAME = b"UI23 private frame "
START_ARM = b"""
(
    umask 077
    mkdir /tmp/jetta-panel || exit 0
    /opt/vstudio/jetta23-vmf </dev/null >/dev/null 2>/dev/console &
    reader=$!
    case " $(cat /proc/cmdline) " in
        *" vst.arm23=1 "*) /opt/vstudio/arm23-display </dev/null >/dev/console 2>&1 & ;;
    esac
    wait "$reader"
) &
"""


def arm_elf(data):
    return (data[:6] == b"\x7fELF\x01\x01" and data[18:20] == b"\x28\x00"
            and int.from_bytes(data[16:18], "little") in (2, 3))


def display_client(binary):
    if not binary.is_file() or binary.stat().st_size > 8 << 20:
        raise ValueError("Expected a local QEMU display client")
    data = binary.read_bytes()
    required = (b"vst.arm23=1", b"/proc/cmdline", b"/dev/fb0", b"/dev/event1",
                b"/tmp/jetta-panel/display", b"VST-ARM23 display ready")
    if (not arm_elf(data) or not all(k in data for k in required)
            or any(k in data for k in (b"nw_vmf_send", b"/dev/mtd"))):
        raise ValueError("Expected the QEMU-only ARM32 display client")
    return data


def listener(binary):
    """Reject wrong builds early. These markers are not proof of runtime behavior."""
    if not binary.is_file() or binary.stat().st_size > 8 << 20:
        raise ValueError("Expected a local VMF panel executable")
    data = binary.read_bytes()
    validate_listener(data)
    return data


def validate_listener(data):
    required = (b"nw_vmf_connect", b"nw_vmf_register_msg_group", b"nw_vmf_receive",
                b"nw_vmf_disconnect", b"/tmp/jetta-panel", b"/opt/vstudio/font.raw")
    forbidden = (b"nw_vmf_send", b"/dev/input", b"/dev/fb", b"/dev/event", b"/dev/mtd")
    if (not arm_elf(data)
            or not all(marker in data for marker in required)
            or any(marker in data for marker in forbidden)):
        raise ValueError("Expected the ARM32 receive-only VMF panel")


def compact_size(atlas):
    if not atlas.isfile() or atlas.size != DISCOVER_END:
        raise ValueError("Unexpected UI23.1 atlas size")
    return DISCOVER_END - DISCOVER_START


def add_resource(dst, guest, name, tmp):
    item = copy.copy(guest.getmember(ATLAS if name == COMPACT else name))
    if not item.isfile() or not item.size:
        raise ValueError("Missing UI23 resource " + name)
    item.mode = 0o444
    with guest.extractfile(item) as stream:
        if name == COMPACT:
            stream.seek(DISCOVER_START)
            item.name, item.size = COMPACT, compact_size(item)
            dst.addfile(item, stream)
            return
        if name != ATLAS:
            dst.addfile(item, stream)
            return
        # Keep both the target's boot footprint and host RAM use bounded.
        with tempfile.TemporaryFile(dir=tmp) as packed:
            with gzip.GzipFile(filename="", fileobj=packed, mode="wb", compresslevel=1, mtime=0) as z:
                shutil.copyfileobj(stream, z, 1 << 20)
            item.name, item.size = staged_name(name), packed.tell()
            packed.seek(0)
            dst.addfile(item, packed)


def validate(stock, guest, path, data, resources, display=None):
    programs = {CLIENT: data}
    if display is not None:
        if resources != (FONT, COMPACT):
            raise ValueError("ARM23 needs the compact Discover atlas")
        programs[DISPLAY] = display
    startup = START if display is None else START_ARM
    assets = {staged_name(k): k for k in resources}
    expected = [key for key in stock.getnames() if included(key)] + [*programs, *assets]
    with tarfile.open(path, "r:") as result:
        if result.getnames() != expected or len(expected) != len(set(expected)):
            raise ValueError("Unexpected QEMU manifest")
        for item in result:
            name = item.name
            if name in programs:
                program = programs[name]
                if not item.isfile() or item.mode != 0o555 or read(result, name, len(program)) != program:
                    raise ValueError("Changed ARM program: " + name)
                continue
            source = guest if name in assets else stock
            old = source.getmember(ATLAS if name == COMPACT else assets.get(name, name))
            mode = 0o444 if name in assets else old.mode & 0o7777
            if item.mode != mode or item.type != old.type or item.linkname != old.linkname:
                raise ValueError("Changed type, link or permissions for " + name)
            if name == LAUNCH:
                if read(result, name) != read(stock, name) + startup:
                    raise ValueError("Changed startup")
            elif name == COMPACT:
                if item.size != compact_size(old):
                    raise ValueError("Unexpected compact atlas length")
                with guest.extractfile(old) as src, result.extractfile(item) as raw:
                    src.seek(DISCOVER_START)
                    while chunk := src.read(1 << 20):
                        if raw.read(len(chunk)) != chunk:
                            raise ValueError("Changed compact UI23.1 atlas")
            elif name == staged_name(ATLAS):
                with guest.extractfile(old) as src, result.extractfile(item) as raw, \
                        gzip.GzipFile(fileobj=raw, mode="rb") as atlas:
                    while chunk := src.read(1 << 20):
                        if atlas.read(len(chunk)) != chunk:
                            raise ValueError("Changed UI23 atlas")
                    if atlas.read(1):
                        raise ValueError("Excess UI23 atlas data")
            elif fingerprint(result, item) != fingerprint(source, old):
                raise ValueError("Changed contents for " + name)


def prepare(binary, out, assets=False, compact=False, display=None):
    if assets and compact:
        raise ValueError("Choose either --assets or --compact")
    out = out.absolute()
    if not out.name.endswith("-QEMU-APENAS.tar"):
        raise ValueError("Use a *-QEMU-APENAS.tar output name")
    if out.parent.resolve().is_relative_to(BACKUP.parent.resolve()):
        raise ValueError("Output cannot be in the private firmware directory")
    if out.exists() or out.is_symlink():
        raise FileExistsError(out)
    data = listener(binary)
    arm = out.name.startswith("5532-ARM23-")
    if b"fm.ready" in data or (arm and any(x in data for x in
            (b"/proc/cmdline", b"vst.arm23=", b"/dev/console", b"J22_RGB_START"))):
        raise ValueError("Rebuild the ARM23 reader without emulator dependencies")
    if arm != (display is not None) or arm != (NATIVE_FRAME in data):
        raise ValueError("Use the ARM23 reader, --display and 5532-ARM23-*-QEMU-APENAS.tar together")
    if arm and not compact:
        raise ValueError("ARM23 needs --compact")
    viewer = display_client(display) if arm else None
    startup = START_ARM if arm else START
    if digest(BACKUP) != LS_SHA or digest(GUEST23) != UI23_SHA:
        raise ValueError("Expected the preserved 5532 LS and UI23.1 QEMU archives")
    resources = (FONT, COMPACT) if compact else (FONT, *ART) if assets else (FONT,)
    with tarfile.open(BACKUP, "r:") as stock, tarfile.open(GUEST23, "r:") as guest:
        inspect_ui23(guest)
        launch = read(stock, LAUNCH)
        if b"/opt/vstudio/" in launch or not stock.getmember("opt/hmi").isfile():
            raise ValueError("Expected the original 5532 startup and HMI")
        with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
            path = Path(tmp) / "bench.tar"
            with tarfile.open(path, "x:") as dst:
                for old in stock:
                    if not included(old.name):
                        continue
                    item = copy.copy(old)
                    if old.name == LAUNCH:
                        item.size = len(launch) + len(startup)
                        dst.addfile(item, io.BytesIO(launch + startup))
                    else:
                        dst.addfile(item, stock.extractfile(old) if old.isfile() else None)
                for name, program in ((CLIENT, data), (DISPLAY, viewer)):
                    if program is not None:
                        client = tarfile.TarInfo(name)
                        client.size, client.mode = len(program), 0o555
                        dst.addfile(client, io.BytesIO(program))
                for name in resources:
                    add_resource(dst, guest, name, tmp)
            validate(stock, guest, path, data, resources, viewer)
            out.hardlink_to(path)
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("binary", type=Path, help="ARM32 VMF client")
    cli.add_argument("out", type=Path, help="New local *-QEMU-APENAS.tar path")
    cli.add_argument("--display", type=Path, help="Bundle the QEMU-only ARM23 display client")
    art = cli.add_mutually_exclusive_group()
    art.add_argument("--assets", action="store_true",
                     help="Include the optional UI23.1 b8.raw.gz and media5532.raw alongside font.raw")
    art.add_argument("--compact", action="store_true",
                     help="Include just the raw UI23.1 Discover sprites alongside font.raw")
    args = cli.parse_args()
    print(prepare(args.binary, args.out, args.assets, args.compact, args.display))
