"""Check guest-rendered controls against the HTML states in the same resource export."""
from PIL import Image, ImageChops
from zipfile import ZipFile
import io, sys
from pathlib import Path

def compare(path):
    z=ZipFile(path)
    def png(name): return Image.open(io.BytesIO(z.read(name+'.png'))).convert('RGB')
    errors=[]
    def check(name,image):
        actual=Image.open('preview/'+name+'.ppm')
        diff=ImageChops.difference(actual,image)
        diff.paste((0,0,0),(350,0,450,42))
        if diff.getbbox():errors.append((name,diff.getbbox()))
    pages='setup setup1 setup2 media sound volume balance queue phone extra prefs units34 about lang app appSet'.split()
    for name in pages:check(name,png(name))
    for i in range(4):
        frame=png('guide')
        frame.paste(png('guide'+str(i)),(0,42))
        check('help'+str(i),frame)
    for i in range(21):
        frame=png('sound')
        if i!=10:
            state=png('sound'+str(i))
            for x in [0,262,524]:
                frame.paste(state.crop((x,0,x+252,269)),(12+x,114))
        check('eq'+str(i),frame)
    for i in range(101):
        frame=png('volume')
        if i!=65:frame.paste(png('volume'+str(i)),(100,224))
        check('vol'+str(i),frame)
    print('142 comparisons, excluding time. Differences:',len(errors),errors[:12])
    assert not errors
if __name__=='__main__':compare(sys.argv[1])
