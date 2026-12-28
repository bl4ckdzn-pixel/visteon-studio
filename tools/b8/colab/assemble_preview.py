"""Refresh the HTML shell without recompiling the validated WebAssembly binary."""
from pathlib import Path
import hashlib,re,base64
here=Path(__file__).resolve().parent
root=here.parents[2]
def refresh():
 path=root/'dist/MIB2-Jetta.html'
 prev=path.read_text()
 src=(here/'web10.html').read_text().replace('/* VEHICLE_CSS */',(here/'vehicle.css').read_text()).replace('/* VEHICLE_JS */',(here/'vehicle.js').read_text())
 for name in ['BIN','JETTA','CAR','INSPECTION','EA888','VIEWS','VWFACE']:
  marker='__'+name+'__'
  if name not in ('BIN','VWFACE'):
   asset={'CAR':here.parent/'Art11/jetta.webp','EA888':here/'EA888.webp','VIEWS':here/'JettaViews.png','INSPECTION':here/'JettaInspection.png','JETTA':here/'Jetta65.jpg'}[name]
   src=src.replace(marker,base64.b64encode(asset.read_bytes()).decode())
   continue
  left=src.index(marker)
  prefix=src[left-29:left]
  assert prev.count(prefix)==1
  pos=prev.index(prefix)+len(prefix)
  data=re.match('[A-Za-z0-9+/=]+',prev[pos:]).group()
  assert len(data)>1000
  src=src.replace(marker,data)
 assert not re.search(r'__[A-Z0-9]+__',src)
 from startup_assets import embed,embed_ops,embed_instruments
 src=embed(src,root/'emulator/redux-lab/gallery-5532/08-inicializacao')
 src=embed_ops(src,root/'emulator/redux-lab/gallery-5532/06-veiculo')
 src=embed_instruments(src,root)
 path.write_text(src)
 print(hashlib.sha256(src.encode()).hexdigest())
if __name__=='__main__':refresh()
