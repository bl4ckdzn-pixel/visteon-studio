#!/usr/bin/env python3
"""python3 test_patch_vip.py <stock vipImage.bin>. Offline, no radio needed."""
import struct, sys
from pathlib import Path
import patch_vip as v

stock = Path(sys.argv[1]).read_bytes()
image, labels, size = v.patch(stock)
assert len(image) == len(stock) == 0x10000C

# The whole difference: two hooks, the new code, the version with its mark and the two sums.
changed = {i for i, (a, b) in enumerate(zip(stock, image)) if a != b}
allowed = (set(range(v.RX_HOOK, v.RX_HOOK + 4)) | set(range(v.TX_HOOK, v.TX_HOOK + 4)) |
           set(range(v.CODE, v.CODE + size)) | {v.MARK, v.VERSION + 3} |
           set(range(0x100004, 0x10000C)))
assert changed <= allowed
assert image[:0x10000] == stock[:0x10000]                 # boot manager and flash loader
assert image[0x100000:0x100004] == stock[0x100000:0x100004]  # boot sum
# Both loaders (0x3116, 0x91d6) leave the program unstarted unless this holds.
for i in (stock, image): assert sum(i[0xFFFFC:0x100000]) & 0xFF == i[0xFFFE0]
assert tuple(image[0xFFFFC:0x100000]) == (7, 5, 0, 4)
assert not any(stock[v.CODE:v.CODE + 0x1000])

# The updater compares the last word with the sum of everything before it.
words = struct.unpack(">3I", image[0x100000:])
assert words[0] == v.acc2(image[:0x8000])
assert words[1] == v.acc2(image[0x10000:0x100000])
assert words[2] == v.acc2(image[:0x100008])

# The stock acceptance table is untouched and never held the new IDs.
ids = struct.unpack_from("<41H", image, 0x5A274)
assert image[0x5A274:0x5A438] == stock[0x5A274:0x5A438]
assert not set(ids) & set(v.IDS) and len(set(ids) - {0xFFFF}) == 32

# The RAM of the queue has no reference in the stock image.
for at in range(0, len(stock) - 3, 2):
    value = struct.unpack_from("<I", stock, at)[0]
    assert not v.RAM <= value < v.RAM + 4 + 12 * v.SLOTS, hex(at)

for wrong in (stock[:-1], stock[:-1] + b"\0", image):       # never another version, never twice
    try: v.patch(wrong)
    except SystemExit: pass
    else: raise AssertionError("accepted a foreign image")
print(f"OK: {len(changed)} bytes differ, {size} bytes of code")
