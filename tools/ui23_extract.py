#!/usr/bin/env python3
"""Extract real UI23 sprites from emulator/b8-lab/ui23/arm.raw.

ui_assets.h declares `static const B8Sprite name={offset,w,h};` where offset is
a byte offset into arm.raw and each pixel is 4 bytes. The jetta23 framebuffer
shim runs with swap_rb=1, so the stored byte order is B,G,R,A; we swap to RGBA
for PNG. Only the plain B8Sprite icons are extracted here (not the RLE html_*
compositions, whose entries carry a `runs` field).

Usage: ui23_extract.py <arm.raw> <ui_assets.h> <out-dir> [--order rgba|bgra]
"""
import re
import sys
from pathlib import Path
from PIL import Image

raw_path, hdr_path, out_dir = sys.argv[1], sys.argv[2], sys.argv[3]
order = "bgra"
if "--order" in sys.argv:
    order = sys.argv[sys.argv.index("--order") + 1]

out = Path(out_dir)
out.mkdir(parents=True, exist_ok=True)
raw = Path(raw_path).read_bytes()
text = Path(hdr_path).read_text()

# B8Sprite name={offset,w,h};  (exactly three ints => no runs field => raw RGBA)
pat = re.compile(r"B8Sprite\s+(\w+)\s*=\s*\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}")
n = 0
for m in pat.finditer(text):
    name, off, w, h = m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))
    size = w * h * 4
    if off + size > len(raw):
        print(f"skip {name}: out of range ({off}+{size} > {len(raw)})")
        continue
    buf = bytearray(raw[off:off + size])
    if order == "bgra":
        buf[0::4], buf[2::4] = buf[2::4], buf[0::4]  # swap B and R
    img = Image.frombytes("RGBA", (w, h), bytes(buf))
    img.save(out / f"{name}.png")
    n += 1
print(f"extracted {n} sprites ({order}) to {out}")
