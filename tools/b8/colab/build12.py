"""Build only the offline preview. No downloads and no access to hardware."""
import base64, gzip, hashlib, os, re, struct, subprocess
from pathlib import Path
here=Path(__file__).resolve().parent
root=here.parents[2]
os.chdir(root)
work=root/'docs/b8-lab/br12/web'
work.mkdir(parents=True,exist_ok=True)
source=(here/'webbuild10.py').read_text().split("code=r" + "'"*3)[1].split("'"*3)[0]
(work/'Web.c').write_text(source)
lab=Path('emulator/b8-lab')
out=work/'MIB2.wasm'
zig='third_party/rcd330-noname-mods/extracted/zig/zig'
subprocess.run([zig,'cc','-DSTUDIO_HD=1','-target','wasm32-wasi','-mexec-model=reactor','-O3','-ffp-contract=off','-DNDEBUG','-I.','-I'+str(lab),'-Wl,-z,stack-size=524288','-Wl,--strip-all','-o',str(out),str(work/'Web.c')],check=True)
blobs=[p.read_bytes() for p in (out,lab/'b8.raw',lab/'font.raw')]
assert all(tag in blobs[0] for tag in (b'inkLength',b'inkStride',b'preferences'))
assert len(blobs[1])==int(re.search(r'#define B8_BYTES (\d+)',(lab/'b8_assets.h').read_text()).group(1))
assert len(blobs[2])==3670912
package=gzip.compress(struct.pack('<III',*map(len,blobs))+b''.join(blobs),compresslevel=6,mtime=0)
face=next(Path('emulator/rcd330-fw/build/cache').glob('std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_*/stage/opt/gresfiles/VWThesis MQB Regular.ttf'))
assets={'__INSPECTION__':(here/'JettaInspection.png').read_bytes(),'__VIEWS__':(here/'JettaViews.png').read_bytes(),'__EA888__':(here/'EA888.webp').read_bytes(),'__BIN__':package,'__CAR__':(here.parent/'Art11/jetta.webp').read_bytes(),'__JETTA__':(here/'Jetta65.jpg').read_bytes(),'__VWFACE__':face.read_bytes()}
s=(here/'web10.html').read_text()
s=s.replace('/* VEHICLE_CSS */',(here/'vehicle.css').read_text())
s=s.replace('/* VEHICLE_JS */',(here/'vehicle.js').read_text())
assert 'atlasBytes!=='+str(len(blobs[1])) in s
for k,v in assets.items():
 assert s.count(k)==1,k
 s=s.replace(k,base64.b64encode(v).decode())
target=work/'MIB2-Jetta.html'
from startup_assets import embed,embed_ops,embed_instruments
s=embed(s,face.parent)
s=embed_ops(s,root/'emulator/redux-lab/gallery-5532/06-veiculo')
s=embed_instruments(s,root)
target.write_text(s)
print('WebKit',list(map(len,blobs)),hashlib.sha256(target.read_bytes()).hexdigest())
