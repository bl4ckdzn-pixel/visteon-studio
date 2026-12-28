"""Extend the ARM atlas with the existing Jetta cabin and OEM climate controls.

Run in the Colab lab after extracting arm.raw, ui_assets.h and ac19.zip.
The ZIP contains sheet.jpg from sheet.src and the six original icon_ PNGs
(clima, fan, sim, frontVW, feetVW, windVW) from the reference's oem33 object.
"""
from pathlib import Path
import zipfile
from PIL import Image
import io

root = Path('/content/bench')
base = root/'arm.raw'
header = root/'ui_assets.h'
offset = base.stat().st_size
assert 'ui_cabin19' not in header.read_text()
extra = bytearray()
with zipfile.ZipFile('/content/ac19.zip') as ref, header.open('a') as out:
    print('\n#define CLIMATE19 1',file=out)
    for name in ['cabin19','clima','fan','sim','frontVW','feetVW','windVW']:
        if name=='cabin19':
            img=Image.open(io.BytesIO(ref.read('sheet.jpg'))).crop((0,617,1254,1254))
            img=img.resize((516,262),Image.Resampling.LANCZOS).convert('RGBA')
        else:
            img=Image.open(io.BytesIO(ref.read(name+'.png'))).convert('RGBA')
            img=img.crop(img.getchannel('A').point(lambda v:255 if v>45 else 0).getbbox())
            img.thumbnail((34,34),Image.Resampling.LANCZOS)
        print(f'static const B8Sprite ui_{name}={{{offset+len(extra)},{img.width},{img.height}}};',file=out)
        extra.extend(img.convert('RGBa').tobytes())
    print(f'#undef B8_BYTES\n#define B8_BYTES {offset+len(extra)}',file=out)
with base.open('ab') as out:
    out.write(extra)
(root/'extra.bin').write_bytes(extra)
with zipfile.ZipFile('/content/delta19.zip','w',8) as z:
    z.write(root/'extra.bin','extra.bin')
    z.write(header,'ui_assets.h')
