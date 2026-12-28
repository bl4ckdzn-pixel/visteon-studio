import subprocess as sp,os
from pathlib import Path
os.chdir('/content/bench')
if not list(Path('/usr/share/fonts').rglob('NotoColorEmoji.ttf')):
 sp.run(['apt-get','download','fonts-noto-color-emoji'],check=True)
 sp.run(['dpkg-deb','-x',str(next(Path('.').glob('fonts-noto*.deb'))),'noto'],check=True)
from PIL import ImageFont,ImageDraw,Image
font=ImageFont.truetype(str(next(iter(list(Path('/usr/share/fonts').rglob('NotoColorEmoji.ttf'))+list(Path('noto').rglob('NotoColorEmoji.ttf'))))),109)
for i,f in enumerate(["🇧🇷","🇺🇸","🇪🇸"]):
 a=Image.new('RGBA',(160,160));ImageDraw.Draw(a).text((0,0),f,font=font,embedded_color=True)
 a=a.crop(a.getbbox());a.thumbnail((46,34),Image.Resampling.LANCZOS);a.save('flag%d.png'%i)
 print(a.size)
import zipfile
base=Path('arm.raw')
assert 'ui_flag19' not in Path('ui_assets.h').read_text()
with open('ui_assets.h','a') as out,base.open('ab') as atlas,open('extra.bin','ab') as extra:
 print('static const B8Sprite ui_flag19[]={',file=out)
 for i in range(3):
  img=Image.open('flag%d.png'%i)
  print(f'{{{atlas.tell()},{img.width},{img.height}}},',file=out)
  data=img.convert('RGBa').tobytes()
  atlas.write(data)
  extra.write(data)
 print('};\n#undef B8_BYTES\n#define B8_BYTES',atlas.tell(),file=out)
with zipfile.ZipFile('/content/deltaFlags.zip','w',8) as z:
 z.write('extra.bin')
 z.write('ui_assets.h')
