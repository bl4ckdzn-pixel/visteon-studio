"""Build read-only UI23.1 resources for the native library. No firmware input."""
import re
import sys
import zlib
from pathlib import Path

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

def build(lab, dest):
    atlas = lab / "arm.raw"
    header = (lab / "ui_assets.h").read_text()
    font = (lab / "font.raw").read_bytes()
    if atlas.stat().st_size != 107446686 or len(font) != 3670912:
        raise ValueError("UI23.1 asset sizes do not match")
    def sprite(name):
        m = re.search(r"\b" + name + r"\s*=\s*\{(\d+),(\d+),(\d+)\}", header)
        if not m:
            raise ValueError(f"Missing sprite {name}")
        return tuple(map(int, m.groups()))
    base, width, height = sprite("ui_clima")
    if (base, width, height) != (90908238, 30, 34) or sprite("dpCabinSeats") != (94541250, 800, 342):
        raise ValueError("Unexpected UI23.1 layout")
    with atlas.open("rb") as f:
        f.seek(base)
        assets = f.read()
    if len(assets) != 107446686 - base:
        raise ValueError("Truncated UI23.1 atlas")
    with dest.open("x") as out:
        size = sum(resource(out, key, data) for key, data in
                   [("font_z23",font), ("assets_z23",assets)])
    print(f"UI23.1 built-in assets: {size} compressed bytes")

if __name__ == "__main__":
    build(*map(Path, sys.argv[1:]))
