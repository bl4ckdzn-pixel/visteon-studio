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
