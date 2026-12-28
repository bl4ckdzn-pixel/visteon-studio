"""Compare unscaled QEMU frames with the corresponding HTML states, excluding live time."""
from pathlib import Path
import sys,zipfile,io
from PIL import Image,ImageChops
folder=Path(sys.argv[1])
assets=zipfile.ZipFile(sys.argv[2])
def load(name):
    return Image.open(io.BytesIO(assets.read(name+'.png'))).convert('RGB')
def compare(frame,ref):
    actual=Image.open(folder/(frame+'.ppm')).convert('RGB')
    assert actual.size==ref.size==(800,480)
    diff=ImageChops.difference(actual,ref)
    diff.paste((0,0,0),(350,0,450,42))
    count=0 if diff.getbbox() is None else sum(1 for pixel in diff.getdata() if pixel!=(0,0,0))
    print(frame,count,diff.getbbox())
    return count
failed=0
for frame,name in [('settings','setup'),('setup-more','setup1'),('setup-last','setup2'),('units','units34'),('key-MEDIA-25','media'),('key-PHONE-26','phone'),('key-APP-27','app'),('equalizer','sound'),('balance','balance'),('volume','volume')]:
    failed+=compare(frame,load(name))
eq=load('sound')
eq.paste(load('sound11').crop((0,0,252,269)),(12,114))
failed+=compare('bass-1',eq)
if failed:raise SystemExit(1)
