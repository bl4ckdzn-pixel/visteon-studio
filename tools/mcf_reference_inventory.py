#!/usr/bin/env python3
"""Decode owner-provided MCF graphics for local offline analysis, never HMI installation.
Format observed with public MIB STD2 Toolbox documentation. Bounds checked, no dependency install."""
from pathlib import Path
import struct,zlib,sys,json,collections
root=Path(sys.argv[1])
def U32(b,o):return struct.unpack_from('<I',b,o)[0]
def png(w,h,channels,raw):
    def chunk(t,b):return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
    rows=b''.join(b'\0'+raw[i:i+w*channels] for i in range(0,len(raw),w*channels))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6 if channels==4 else 0,0,0,0))+chunk(b'IDAT',zlib.compress(rows,4))+chunk(b'IEND',b'')
mapping={}
mapfile=root/'skin0-imageidmap.res'
if mapfile.exists():
 b=mapfile.read_bytes();count=U32(b,24);o=32;names=[]
 if count>100000:raise ValueError('invalid path count')
 for _ in range(count):
    n=U32(b,o);o+=4
    if n>4096 or o+n*2+4>len(b):raise ValueError('map bounds')
    names.append(b[o:o+n*2].decode('utf-16-le',errors='replace').strip('\0'));o+=n*2+4
 if U32(b,o)==count:
    o+=4
    for name in names:
       id=U32(b,o);o+=4;mapping.setdefault(id,[]).append(name)
 print('mapping paths',count,'mapped IDs',len(mapping))
for file in sorted(root.glob('*images.mcf')):
 b=file.read_bytes();assert b[:8]==b'\x89MCF\r\n\x1a\n'; n=U32(b,48); toc=U32(b,32)
 assert n<=100000 and toc==n*16
 o=toc+56; dest=root/(file.stem+'-reference-png');dest.mkdir(exist_ok=True)
 results=[];bad=[]
 for i in range(n):
    if o+36>len(b): raise ValueError('truncated record')
    tag,id,constant,zsize,rawsize,one,unknown,w,h,mode,last=struct.unpack_from('<4sIIIIIIhhhh',b,o)
    data=o+36;end=data+zsize
    if end+4>len(b) or tag!=b'IMG ':raise ValueError(f'record bounds {i}')
    o=end+4
    channels={4096:1,4356:4}.get(mode)
    if not channels or not (0<w<=4096 and 0<h<=4096) or w*h*channels!=rawsize or rawsize>64*1024*1024:
       bad.append(dict(id=id,mode=mode,w=w,h=h,rawsize=rawsize));continue
    try:
       d=zlib.decompressobj();raw=d.decompress(b[data:end],rawsize+1)
       if len(raw)!=rawsize or not d.eof or len(d.unused_data)>3: raise ValueError('length or padding mismatch')
    except (zlib.error,ValueError) as err:
       bad.append(dict(id=id,mode=mode,w=w,h=h,rawsize=rawsize,error=str(err)));continue
    p=dest/f'{id:05d}.png';p.write_bytes(png(w,h,channels,raw))
    results.append(dict(id=id,width=w,height=h,channels=channels,file=p.name,possible_names=mapping.get(id,[]) if file.name.startswith('skin0-') else []))
 (dest/'index.json').write_text(json.dumps(results,indent=2,ensure_ascii=False))
 print(file.name,'decoded',len(results),'unsupported',len(bad),'dimensions',collections.Counter((r['width'],r['height']) for r in results).most_common(5))
 if bad: (dest/'unsupported.json').write_text(json.dumps(bad,indent=2))
