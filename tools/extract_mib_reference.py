#!/usr/bin/env python3
"""Extract only selected UI archives from a local owner-supplied QNX6 dump.
No credentials, logs, CarPlay configs, system binaries, or boot code."""
import hashlib,json,sys,zipfile
from pathlib import Path
from qnx6_inventory import FS
image=Path(sys.argv[1]); output=Path(sys.argv[2]); output.mkdir(parents=True,exist_ok=True)
inv=json.loads((output/'inventory.json').read_text())[0]
want={'/tsd/hmi/Resources/skin0/images.mcf','/tsd/hmi/Resources/skin1/images.mcf','/tsd/hmi/Resources/skin1/viewhandler.zip','/tsd/hmi/hmi/res/widgetfactory.res','/tsd/hmi/hmi/res/statemachines.res'}
want.update({'/tsd/hmi/Resources/skin0/imageidmap.res','/tsd/hmi/Resources/skin1/images.res','/tsd/hmi/Resources/skin1/view/skinanim.res'})
manifest=[]
with image.open('rb') as f:
 f.seek(446); p=f.read(16); import struct
 start,n=struct.unpack_from('<II',p,8); fs=FS(f,start,n)
 for row in inv['entries']:
  if row['path'] not in want: continue
  rec,mode,status=fs.inode(row['inode'])
  assert rec[0]==row['size'] and rec[0]<150_000_000
  name=row['path'].split('/')[-2]+'-'+Path(row['path']).name
  dest=output/name; h=hashlib.sha256()
  with dest.open('wb') as o:
   for offset in range(0,rec[0],1024*1024):
    b=fs.read(rec,offset,1024*1024);h.update(b);o.write(b)
  with dest.open('rb') as z: magic=z.read(16).hex()
  manifest.append(dict(source=row['path'],filename=name,size=rec[0],sha256=h.hexdigest(),magic=magic))
  print(name,rec[0],magic)
  if dest.suffix=='.zip':
   with zipfile.ZipFile(dest) as z:
    rows=[dict(name=i.filename,size=i.file_size) for i in z.infolist()]
    (output/'viewhandler-inventory.json').write_text(json.dumps(rows,indent=2))
    print('viewhandler files',len(rows), 'sample',[i['name'] for i in rows[:10]])
(output/'resource-manifest.json').write_text(json.dumps(manifest,indent=2))
