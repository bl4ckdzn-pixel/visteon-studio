from pathlib import Path
import os, subprocess, json, zipfile, concurrent.futures, shutil, hashlib, time
from collections import Counter
def validate():
  archive=Path('/content/visual-br7.zip')
  sha=hashlib.sha256(archive.read_bytes()).hexdigest()
  assert sha=='85e585c490c437e6b48bd755263f8d54520f70d59c4f99cd3b09f5a5f1a64c58',sha
  work=Path('/content/visteon-br7');work.mkdir(exist_ok=True)
  with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and len(z.namelist())==12
    z.extractall(work)
  os.chdir(work)
  Path('frames').mkdir(exist_ok=True);Path('preview').mkdir(exist_ok=True)
  cc=shutil.which('gcc') or shutil.which('clang')
  def run(cmd):
    r=subprocess.run(cmd,capture_output=True,text=True,timeout=170)
    if r.returncode: raise RuntimeError(str(cmd)+' '+r.stdout[-250:]+' '+r.stderr[-1050:])
    return r.stdout
  print('Linux',os.uname().machine,'cc',cc, 'font',Path('font.raw').stat().st_size,flush=True)
  p=Path('tools/b8/preview.c')
  original=p.read_text()
  run([cc,'-O1','-I.','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie',str(p),'-lm','-o','sanity'])
  run(['./sanity'])
  print('Sanitizers OK',flush=True)
  p.write_text(original.replace('int main(void){','int originalPreview(void){'))
  run([cc,'-O3','-march=native','-I.','Matrix.c','-lm','-o','matrix'])
  run(['./matrix'])
  limit=len(os.sched_getaffinity(0))
  quota=Path('/sys/fs/cgroup/cpu.max')
  if quota.exists():
    q,period=quota.read_text().split()
    if q!='max':limit=min(limit,max(1,(int(q)+int(period)-1)//int(period)))
  workers=min(10,limit)
  print('workers',workers,flush=True)
  start=time.monotonic()
  with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
    reports=list(pool.map(lambda i:run(['./matrix',str(i)]),range(10)))
  lines=''.join(reports).splitlines();assert len(lines)==2550
  assert len({tuple(r.split(',')[:4]) for r in lines})==2550
  rows=Counter(int(r.split(',')[1]) for r in lines);assert len(rows)==17 and set(rows.values())=={150}
  Path('matriz.csv').write_text('cor,tela,perfil,carga,amostra\n'+'\n'.join(lines)+'\n')
  names=sorted(Path('frames').glob('*.ppm'))
  assert len(names)==36
  for k in ['20-inicio','21-cor']:
    group=[f for f in names if f.name.startswith(k)]
    assert len({hashlib.sha256(f.read_bytes()).digest() for f in group})==len(group)
  def png(path):
    assert path.stat().st_size==1152015 and path.read_bytes()[:15]==b'P6\n800 480\n255\n'
    if shutil.which('convert'):
      run(['convert',str(path),'-strip',str(path.with_suffix('.png'))])
    else:
      run(['ffmpeg','-v','error','-y','-threads','1','-i',str(path),'-threads','1',str(path.with_suffix('.png'))])
  with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:list(pool.map(png,names))
  info=dict(sha256=sha,telas=len(rows),estados=len(lines),quadros=len(lines)*2,imagens=len(names),workers=workers,sanitizers='ok',duracao=round(time.monotonic()-start,2))
  Path('testes.json').write_text(json.dumps(info,indent=2))
  with zipfile.ZipFile('/content/MIB2-Visual.zip','w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
    for f in names:z.write(f.with_suffix('.png'))
    for f in ('matriz.csv','testes.json'):z.write(f)
  print(info,flush=True)
validate()

