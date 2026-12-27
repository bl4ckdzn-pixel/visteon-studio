# System packages in Google's disposable VM only. No iPhone or full firmware.
import os, subprocess, shutil, json, time, hashlib
from pathlib import Path
def armcheck():
    os.chdir('/content/visteon-br7')
    def run(cmd,timeout=120):
        r=subprocess.run(cmd,capture_output=True,text=True,timeout=timeout,env={**os.environ,'DEBIAN_FRONTEND':'noninteractive'})
        if r.returncode:raise RuntimeError(r.stderr[-1000:])
    if not (shutil.which('arm-linux-gnueabi-gcc') and shutil.which('qemu-arm')):
        run(['apt-get','-qq','update'])
        run(['apt-get','-y','-qq','--no-install-recommends','install','gcc-arm-linux-gnueabi','libc6-dev-armel-cross','qemu-user'])
    run(['arm-linux-gnueabi-gcc','-O3','-march=armv7-a','-mfpu=vfpv3-d16','-mfloat-abi=softfp','-ffp-contract=off','-static','-include','fcntl.h','-include','unistd.h','-I.','Matrix.c','-lm','-o','matrix-arm'])
    print('ARM Linux 32-bit',flush=True)
    temp=Path('arm');temp.mkdir(exist_ok=True)
    for f in ['font.raw','b8.raw']:shutil.copyfile(f,temp/f)
    os.chdir(temp); Path('frames').mkdir(exist_ok=True)
    run(['qemu-arm','-cpu','cortex-a9','../matrix-arm'])
    frames=sorted(Path('frames').glob('*.ppm'))
    assert len(frames)==36
    def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
    paired=[p.name for p in frames if digest(p)==digest(Path('..')/p)]
    result={'frames':len(frames),'pixel_identical':len(paired),'diff':[p.name for p in frames if p.name not in paired]}
    Path('/content/arm-results.json').write_text(json.dumps(result))
    print(result,flush=True)
armcheck()
