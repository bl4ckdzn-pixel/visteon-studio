"""Build read-only UI23.1 resources for the native library. No firmware input.

Two asset layouts are accepted:

* the old UI23.1 lab (arm.raw, 107446686 bytes): the tail from ui_clima on;
* the UI23-Completo reference pack from pack_ref23.py (ui_assets.h defines
  PREVIEW_LEN): ui23ref.raw, media5532.raw, volume5532.raw and park5532.raw, in the lab directory or in its
  parent. The concatenated segments are embedded as they are; embedded23.h
  expands each one to the same absolute offset that views23.h uses.
"""
import re
import sys
import zlib
from pathlib import Path

FONT_BYTES = 3670912
VOLUME_BYTES = 14520  # rails, note and mute symbol (b8/Volume21.h)

PARK_BYTES = 518472   # Jetta from above and the sound symbol (tools/park_5532.py)


def resource(out, name, raw):
    compressed = zlib.compress(raw, 6)
    if zlib.decompress(compressed) != raw:
        raise ValueError(f"Round trip failed for {name}")
    # A string literal avoids a compiler syntax tree with millions of nodes.
    # The explicit size excludes the final NUL added to a C string.
    out.write(f"static const unsigned char {name}[{len(compressed)}] =\n")
    table = tuple(f"\\x{x:02x}" for x in range(256))
    for i in range(0, len(compressed), 128):
        out.write('"' + ''.join(map(table.__getitem__, compressed[i:i+128])) + '"\n')
    out.write(";\n")
    return len(compressed)


def define(header, name):
    found = re.findall(r"^#define\s+" + name + r"\s+(\d+)", header, re.M)
    if not found:
        raise ValueError(f"Missing #define {name}")
    return int(found[-1])


def sprite(header, name):
    found = re.findall(r"\b" + name + r"\s*=\s*\{(\d+),(\d+),(\d+)\}", header)
    if not found:
        raise ValueError(f"Missing sprite {name}")
    return tuple(map(int, found[-1]))


def beside(lab, name):
    for path in (lab / name, lab.parent / name):
        if path.is_file():
            return path
    raise ValueError(f"Missing {name} in {lab} or its parent")


def reference_assets(lab, header):
    """Segments of the reference pack, in the order views23.h reads them."""
    lengths = [define(header, "PREVIEW_LEN"), 468 * 223 * 4, 2985524,
               define(header, "LEN_JETTA"), define(header, "UI23_REF_EXTRA_LEN"),
               define(header, "UI23_REF_START_LEN")]
    atlas = beside(lab, "ui23ref.raw").read_bytes()
    if len(atlas) != sum(lengths):
        raise ValueError(f"ui23ref.raw has {len(atlas)} bytes, expected {sum(lengths)}")
    oem = define((lab / "media22_assets.h").read_text(), "OEM_BYTES")
    media = beside(lab, "media5532.raw").read_bytes()
    if len(media) != oem:
        raise ValueError(f"media5532.raw has {len(media)} bytes, expected {oem}")
    volume = beside(lab, "volume5532.raw").read_bytes()
    if len(volume) != VOLUME_BYTES:
        raise ValueError(f"volume5532.raw has {len(volume)} bytes, expected {VOLUME_BYTES}")
    park = beside(lab, "park5532.raw").read_bytes()
    if len(park) != PARK_BYTES:
        raise ValueError(f"park5532.raw has {len(park)} bytes, expected {PARK_BYTES}")
    return [("assets_z23", atlas), ("media_z23", media), ("volume_z23", volume), ("park_z23", park)]


def legacy_assets(lab, header):
    atlas = lab / "arm.raw"
    if atlas.stat().st_size != 107446686:
        raise ValueError("UI23.1 asset sizes do not match")
    base, width, height = sprite(header, "ui_clima")
    if (base, width, height) != (90908238, 30, 34) or sprite(header, "dpCabinSeats") != (94541250, 800, 342):
        raise ValueError("Unexpected UI23.1 layout")
    with atlas.open("rb") as f:
        f.seek(base)
        assets = f.read()
    if len(assets) != 107446686 - base:
        raise ValueError("Truncated UI23.1 atlas")
    return [("assets_z23", assets)]


def build(lab, dest):
    header = (lab / "ui_assets.h").read_text()
    font = (lab / "font.raw").read_bytes()
    if len(font) != FONT_BYTES or define(header, "B8_BYTES") != 107446686:
        raise ValueError("UI23.1 asset sizes do not match")
    reference = re.search(r"^#define\s+PREVIEW_LEN\b", header, re.M) is not None
    parts = reference_assets(lab, header) if reference else legacy_assets(lab, header)
    with dest.open("x") as out:
        size = sum(resource(out, key, data) for key, data in [("font_z23", font)] + parts)
    layout = "reference pack" if reference else "UI23.1"
    print(f"{layout} built-in assets: {size} compressed bytes")


if __name__ == "__main__":
    build(*map(Path, sys.argv[1:]))
