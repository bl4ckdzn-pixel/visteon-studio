"""Extend a copy of the lab atlas for ARM only. No raw firmware input."""
import base64, io, json, sys
from pathlib import Path
from PIL import Image, ImageOps

def pack(base, resources, city, output, header, preview, widgets):
    export = json.loads(Path(resources).read_text())
    buf = bytearray(Path(base).read_bytes())
    defs = []
    def sprite(key, size, trim=True):
        src = city if key == 'city' else io.BytesIO(base64.b64decode(export[key]))
        im = Image.open(src).convert('RGBA')
        if trim:
            im = im.crop(im.getchannel('A').point(lambda a: 255 if a > 45 else 0).getbbox())
        layer = Image.new('RGBA', size)
        im = ImageOps.contain(im, size, Image.Resampling.LANCZOS)
        layer.paste(im, ((size[0]-im.width)//2,(size[1]-im.height)//2))
        ref = '{%d,%d,%d}' % (len(buf),*size)
        buf.extend(layer.convert('RGBa').tobytes())
        return ref
    for key,size in [('city',(800,351)),('androidauto',(205,93)),('carplay',(205,93)),('mirrorlink',(205,93)),('info',(34,34))]:
        defs.append('static const B8Sprite ui_'+key+'='+sprite(key,size,key!='city')+';')
    for key in 'back next note phoneUSB bluetooth17 list navigation media phone connect tint gear speaker house timer oil speed mode save fuel plus wheel compassVW thermo parkingVW check'.split():
        defs.append('static const B8Sprite ui_'+key+'='+sprite('icon_'+key,(24,24) if key in ('back','next') else (36,34))+';')
    for key,size in [('face',(286,286)),('shadow',(800,200)),('spotlight',(800,480))]:
        defs.append('static const B8Sprite ui_'+key+'='+sprite(key,size,False)+';')
    for hand in ['hour','minute','second']:
        refs=[]
        for n in range(60):
            src=Image.open(io.BytesIO(base64.b64decode(export[f'{hand}_{n:02}']))).convert('RGBA').resize((286,286), Image.Resampling.LANCZOS)
            left,top,right,bottom=src.getbbox()
            im=src.crop((left,top,right,bottom))
            refs.append('{{%d,%d,%d},%d,%d}'%(len(buf),*im.size,left,top))
            buf.extend(im.convert('RGBa').tobytes())
        defs.append('static const struct clock_frame ui_'+hand+'[]={'+','.join(refs)+'};')
    # Reuse the exact HTML sensor registration, graphics and vehicle crop.
    import re
    page = Path(preview).read_text()
    export.update(json.loads(re.search(r'const ops28=(\{.*?\});',page)[1]))
    sheet = Image.open(io.BytesIO(base64.b64decode(re.search(r"--views','url\(data:image/png;base64,([^)]*)",page)[1]))).convert("RGBA")
    roof = sheet.crop((17,466,827,886)).resize((410,213),Image.Resampling.LANCZOS)
    defs.append('static const B8Sprite ui_roof={%d,410,213};'%len(buf))
    buf.extend(roof.convert('RGBa').tobytes())
    for part in ['warning','close']:
        defs.append('static const B8Sprite ui_'+part+'='+sprite(part,(39,39),False)+';')
    def original(key):
        size=Image.open(io.BytesIO(base64.b64decode(export[key]))).size
        return sprite(key,size,False)
    zones=[]
    for i,key in enumerate(['vra','vrm','vlm','vla','hra','hrm','hlm','hla']):
        x,y,positions=json.loads(re.search(r'\b'+key+r':(\[.*?\]\]\])',page)[1])
        cells=[]
        for j,(u,v) in enumerate(positions):
            tex=key+str(j)+('soft' if j and key.endswith('a') else '')
            cells.append('{%s,%d,%d}'%(original(tex),u,v))
        zones.append('{%s,%d,%d,%d,{%s}}'%(original(key),x+(32 if i<4 else 590),y+107,len(cells),','.join(cells)))
    defs.append('static const struct {B8Sprite base;int x,y,n;struct clock_frame frame[11];} sectors[]={'+','.join(zones)+'};')
    # Lossless strips of HTML controls. Unchanged pixels are skipped for control states.
    import numpy as np
    import zipfile
    z = zipfile.ZipFile(widgets)
    def rgb(key):
        return np.array(Image.open(io.BytesIO(z.read(key+'.png'))).convert('RGB'))
    cache = {}
    def strip(data, x, y, base=None):
        h,w,_ = data.shape
        a = data.astype('uint32')
        codes = a[:,:,0]*65536+a[:,:,1]*256+a[:,:,2]
        if base is not None:
            codes[(data==base).all(axis=2)] = 1<<24
        codes = codes.ravel()
        idx=np.r_[0,np.flatnonzero(np.diff(codes))+1,len(codes)]
        words=((np.diff(idx).astype('uint64')<<25)|codes[idx[:-1]])
        # Split very long runs. Each record carries a length, opacity bit and RGB.
        lengths=words>>25
        runs = np.zeros((len(words),6),dtype='uint8')
        for i in range(3):
            runs[:,i]=(lengths>>(8*i))&255
            runs[:,i+3]=(words>>(8*i))&255
        runs[:,2]|=((words>>24)&1).astype('uint8')<<7
        blob=runs.tobytes()
        if blob not in cache:
            cache[blob]=len(buf)
            buf.extend(blob)
        return '{%d,%d,%d,%d,%d,%d}'%(cache[blob],len(words),x,y,w,h)
    defs.append('typedef struct {unsigned offset,runs;int x,y,w,h;} HTMLPart;')
    def array(name,parts):
        defs.append('static const HTMLPart html_'+name+'[]={'+','.join(parts)+'};')
    # UI17 keeps the live clock and hit regions independent of each visual layer.
    for name in ['stateVW','stateClear','vehicleList']:
        base=rgb(name)
        array(name,[strip(base[y:end],0,y) for y,end in [(42,91),(91,393),(393,480)]])
    for name in ['faceTitle','readTitle']:
        array(name,[strip(rgb(name+str(i))[42:104],0,42) for i in range(3)])
    for name,count in [('skin',3),('metric',10)]:
        ref=rgb(name+'0')[104:]
        array(name,[strip(ref,0,104)]+[strip(rgb(name+str(i))[104:],0,104,ref) for i in range(1,count)])
    ref,alt=rgb('metric0'),rgb('metricAlt')
    array('units17',[strip(alt[y:y+64,x:x+144],x,y,ref[y:y+64,x:x+144])
                    for x,y in [(328,215),(645,400),(168,400)]])
    clocks=[rgb('clock'+str(n)) for n in range(6)]
    stamps=[clocks[n//10][(n%10)*42:(n%10+1)*42] for n in range(60)]
    # Use the exact header raster for Normal, including compositor dithering after scroll.
    headers=stamps[:5]
    headers[2]=rgb('setup')[:42]
    headers.extend([rgb('setup1')[:42],rgb('setup2')[:42]])
    array('status',[strip(row,0,0) for row in headers])
    array('hour',[strip(row[:,350:400],350,0) for row in stamps[:24]])
    array('minute',[strip(row[:,400:450],400,0) for row in stamps])
    # Headers, content and docks are separate. The live status bar stays independent.
    for name in 'setup setup1 setup2 media sound balance volume queue phone extra prefs units34 about lang app appSet pages guide'.split():
        base=rgb(name)
        ys=[42,104,393,480]
        if name.startswith('setup'):ys=[42,104,162,220,277,335,393,480]
        array(name,[strip(base[y:end],0,y) for y,end in zip(ys,ys[1:])])
    for group,count,rects in [('sound',21,[(12,114,252,269),(274,114,252,269),(536,114,252,269)]),
                            ('balance',21,[(404,165,305,81),(404,246,305,84)]),
                            ('volume',101,[(100,224,600,108)])]:
        ref=rgb(group)
        parts=[]
        for n in range(count):
            frame=rgb(group+str(n))
            for x,y,w,h in rects:
                u=x-rects[0][0];v=y-rects[0][1]
                parts.append(strip(frame[v:v+h,u:u+w],x,y,ref[y:y+h,x:x+w]))
        array(group+'Values',parts)
    array('pad',[strip(rgb('pad'),104,114)])
    array('mode',[strip(rgb(key),20,320) for key in ['repeat','shuffle']])
    array('help',[strip(rgb('guide'+str(i)),0,42) for i in range(4)])
    a=rgb('imperial')
    array('units',[strip(a[k:m],400,110+k) for k,m in [(0,90),(90,188),(188,275)]])
    cur=Image.open(io.BytesIO(z.read('cursor.png'))).convert('RGBA')
    defs.append('static const B8Sprite ui_cursor={%d,76,76};'%len(buf))
    buf.extend(cur.convert('RGBa').tobytes())

    Path(output).write_bytes(buf)
    Path(header).write_text('struct clock_frame {B8Sprite sprite;int x,y;};\n'+'\n'.join(defs)+'\n#undef B8_BYTES\n#define B8_BYTES '+str(len(buf))+'\n')
if __name__=='__main__':
    pack(*sys.argv[1:])
