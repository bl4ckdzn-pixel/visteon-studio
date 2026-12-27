from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
import hashlib
root=Path(__file__).resolve().parents[3]
out=root/'docs/b8-lab/colab/visual-br10.zip'
files=['tools/b8/'+name for name in ('Dashboard.h','JLanguages.h','Jetta.h','VisualOptions.h','Personalization.h','preview.c')]
files+=['tools/guest_vehicle/'+name for name in ('preview.c','style_render.h','style_data.h','vehicle_pro.h')]
files+=['tools/b8/colab/Matrix.c','emulator/b8-lab/font.raw','emulator/b8-lab/b8.raw','emulator/b8-lab/b8_assets.h']
with ZipFile(out,'w',compression=ZIP_DEFLATED,compresslevel=2) as z:
 for f in files:
  p=root/f
  assert (not p.is_symlink()) and p.is_file()
  data=p.read_bytes()
  if not f.endswith('.raw'):
   assert not any(a in data for a in (b'/Users/',b'BEGIN PRIVATE KEY',b'Bearer ',b'Authorization:'))
  z.writestr(p.name if f.startswith('emulator/') or f.endswith('Matrix.c') else f,data)
print(len(files),'arquivos',out.stat().st_size,hashlib.sha256(out.read_bytes()).hexdigest())
