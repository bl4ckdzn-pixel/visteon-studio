#!/usr/bin/env python3
"""Build a new QEMU-only runtime tar with our ARM vehicle extension.
Never an OEM update package; no updater, bootloader or installation script."""
import copy,io,tarfile,sys,hashlib,json
from pathlib import Path
source,lab,out=map(Path,sys.argv[1:4])
assert not out.exists() and source.resolve()!=out.resolve()
n=lambda x:x.removeprefix('./')
add={'opt/lib/libvstudio_vehicle.so':lab/'libvstudio_vehicle.so','opt/vstudio/font.raw':lab/'font.raw'}
if len(sys.argv)>4:
 assert sys.argv[4]=='--b8'
 add['opt/vstudio/b8.raw']=lab/'b8.raw'
# Keep the UI17 atlas out of the initial kernel DMA allocation.
packed=any(tag in out.name for tag in ('UI17-JETTA-','UI18-JETTA-','UI19-JETTA-')) and 'opt/vstudio/b8.raw' in add
if packed:
 import gzip
 atlas=add.pop('opt/vstudio/b8.raw')
 compressed=lab/'b8.raw.gz'
 compressed.write_bytes(gzip.compress(atlas.read_bytes(),compresslevel=1,mtime=0))
 add['opt/vstudio/b8.raw.gz']=compressed
seen=set();tmp=out.with_suffix('.tmp')
with tarfile.open(source) as src,tarfile.open(tmp,'w',format=tarfile.PAX_FORMAT) as dst:
 for m in src:
  k=n(m.name)
  assert k not in ('config.txt','u-boot.bin','script') and not k.startswith('script/')
  assert k not in add
  if k=='opt/launch.sh':
   data=src.extractfile(m).read(); assert data.startswith(b'#!/bin/sh\n')
   text=b'export LD_PRELOAD="/opt/lib/libvstudio_vehicle.so${LD_PRELOAD:+:$LD_PRELOAD}"\n'
   data=data.replace(b'#!/bin/sh\n',b'#!/bin/sh\n'+text,1)
   if packed:
    unpack=b'(/bin/gzip -dc /opt/vstudio/b8.raw.gz > /opt/vstudio/b8.tmp && mv /opt/vstudio/b8.tmp /opt/vstudio/b8.raw || echo "VST-B8: atlas unavailable" >&2) &\n'
    data=data.replace(b'#!/bin/sh\n',b'#!/bin/sh\n'+unpack,1)
   m=copy.copy(m);m.size=len(data);dst.addfile(m,io.BytesIO(data));seen.add(k)
  else: dst.addfile(m,src.extractfile(m) if m.isfile() else None)
 assert seen=={'opt/launch.sh'}
 folder=tarfile.TarInfo('opt/vstudio');folder.type=tarfile.DIRTYPE;folder.mode=0o755;dst.addfile(folder)
 for k,p in add.items():
  m=tarfile.TarInfo(k);data=p.read_bytes();m.size=len(data);m.mode=0o755 if k.endswith('.so') else 0o644;dst.addfile(m,io.BytesIO(data))
with tarfile.open(tmp) as t:
 names={n(x.name) for x in t};assert 'opt/hmi' in names and 'config.txt' not in names and set(add)<=names
tmp.rename(out)
print(out.name,hashlib.sha256(out.read_bytes()).hexdigest())
