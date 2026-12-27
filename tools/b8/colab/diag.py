import os, shutil, subprocess
from pathlib import Path
os.chdir('/content/visteon-br6')
print([(x,bool(shutil.which(x))) for x in ('convert','ffmpeg','qemu-arm','arm-linux-gnueabi-gcc')])
Path('check.c').write_text(Path('Matrix.c').read_text().replace('assert(a==fingerprint());','if(a!=fingerprint())fprintf(stderr,"page=%d,mode=%d,state=%d\\n",p,m,param);'))
subprocess.run(['gcc','-O3','-I.','check.c','-o','check','-lm'],check=True)
r=subprocess.run(['./check','0'],capture_output=True,text=True)
print('unstable',sorted({line.split(',')[0] for line in r.stderr.splitlines()}),len(r.stderr.splitlines()))
print('privileged temporary runtime',os.geteuid()==0)
