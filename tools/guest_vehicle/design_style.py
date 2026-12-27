"""Generate tiny bitmap masks and page fingerprints for English and Portuguese QEMU captures.
Only recognizes the audited header and row text, preserving the real HMI widgets.
"""
from PIL import Image
from pathlib import Path
import random
root=Path(__file__).resolve().parents[2]; dest=root/'tools/guest_vehicle/style_data.h'
base=root/'docs/emulacao-executivo'
# Coordinates match real HMI captures; skip unknown languages or labels.
pages=[('menu-4-SETUP',1554,[(99,671),(166,825),(235,346)]),
 ('sub-sound',1553,[(99,671),(166,685),(235,635)]),
 ('sub-screen',1552,[(99,825),(166,670)]),
 ('sub-language',382 if False else 346,[]),
 ('sub-phone-settings',1556,[(99,290),(166,613)]),
 ('menu-06-radio-setup',1550,[(99,841),(166,671)]),
 ('sub-app-info',829,[])]
im=[Image.open(base/(n+'.png')).convert('RGB') for n,_,_ in pages]
pt_sources=[('pt-settings',1554,[(99,671),(166,825),(235,346)]),('pt-volume',1553,[(99,671),(166,685),(235,635)]),('pt-screen',1552,[(99,825),(166,670)]),('pt-language',346,[]),('pt-phone-settings',1556,[(99,290),(166,613)]),('pt-radio-settings',1550,[(99,841),(166,671)]),('pt-app-info',829,[]),('pt-app',290,[]),('pt-equalizer',1553,[])]
for item in pt_sources:
 path=root/'docs/pt-reference'/(item[0]+'.png')
 if path.exists():pages.append(item);im.append(Image.open(path).convert('RGB'))
rng=random.Random(5532); parts=['/* Generated from local reference masks, and audited native frame fingerprints. */','struct vpoint { unsigned short x,y; };']
def pointstr(p):return '{'+','.join(map(str,p))+'}'
def lum(im,x,y):return min(im.getpixel((x,y)))
def signatures(image,bounds,threshold,light=True,exclude=()):
 x0,y0,x1,y1=bounds
 c=[(x,y) for y in range(y0,y1) for x in range(x0,x1) if (lum(image,x,y)>=threshold if light else max(image.getpixel((x,y)))<threshold)]
 if exclude and light:
  c.sort(key=lambda p:sum(lum(a,*p)>200 for a in exclude))
  # Prefer distinguishing strokes.
  c=c[:max(96,len(c)//3)]
 rng.shuffle(c);return c[:32]
icons={1551,1570,1576,1584}
for j,(n,ic,rows) in enumerate(pages):
 icons.add(ic); pp=signatures(im[j],(20,7,490,48),212,True,[x for i,x in enumerate(im) if j!=i])
 if len(pp)<32:raise ValueError(n)
 parts.append('static const struct vpoint head'+str(j)+'[32]={'+','.join(map(pointstr,pp))+'};')
 for k,(y,i) in enumerate(rows):
  icons.add(i)
  ps=signatures(im[j],(45,y-18,350,y+20),100,False)
  if len(ps)<32:raise ValueError(n+' row')
  parts.append('static const struct vpoint row'+str(j)+'_'+str(k)+'[32]={'+','.join(map(pointstr,ps))+'};')
app=Image.open(base/'menu-3-APP.png').convert('RGB')
ps=signatures(app,(180,126,640,220),208)
parts.append('static const struct vpoint app_head[32]={'+','.join(map(pointstr,ps))+'};')
radio=Image.open(base/'menu-5-RADIO.png').convert('RGB')
points=[]
for bounds in [(35,64,63,96),(737,64,762,96),(145,204,165,229),(445,204,465,229)]:
 points.extend(signatures(radio,bounds,210)[:8])
assert len(points)==32
parts.append('static const struct vpoint radio_invariant[32]={'+','.join(map(pointstr,points))+'};')
for i in sorted(icons):
 a=Image.open(root/'emulator/mib-reference/skin1-images-reference-png'/f'{i:05}.png').convert('RGBA').getchannel('A')
 a=a.crop(a.getbbox());s=min(29/a.width,29/a.height);a=a.resize((int(a.width*s),int(a.height*s)),Image.Resampling.LANCZOS)
 m=Image.new('L',(32,32));m.paste(a,((32-a.width)//2,(32-a.height)//2))
 parts.append(f'static const unsigned char ico{i}[1024]={{'+','.join(str(n) for n in m.getdata())+'};')
parts.append('struct vst_row { const struct vpoint *sig; const unsigned char *ico; int y; };')
parts.append('struct vst_page { const struct vpoint *head; const unsigned char *ico; struct vst_row rows[3]; };')
parts.append('static const struct vst_page styles[]={')
for j,(n,i,rows) in enumerate(pages):
 r=['{row%d_%d,ico%d,%d}'%(j,k,i,y) for k,(y,i) in enumerate(rows)]
 r+=['{0,0,0}']*(3-len(r))
 parts.append('{head%d,ico%d,{%s}},'%(j,i,','.join(r)))
parts.append('};')
dest.write_text('\n'.join(parts)+'\n')
