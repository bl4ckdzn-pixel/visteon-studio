# Full-frame replay, in two independent worker processes at most.
def cross():
    from pathlib import Path
    import subprocess,os,json,time,concurrent.futures
    os.chdir('/content/visteon-br7')
    src=Path("Matrix.c").read_text()
    i=src.index("static uint64_t fingerprint")
    j=src.index("static void save(",i)
    src=src[:i]+'''static unsigned char allPixels[sizeof pixels];
static uint64_t fingerprint(void){
  uint32_t a=2166136261u,b=5381;
  for(size_t i=0;i<sizeof pixels;i+=4){
    uint32_t x;memcpy(&x,fb+i,4);
    a=(a^x)*16777619u;b=(b*33u)^x;
  }
  return ((uint64_t)a<<32)|b;
}
'''+src[j:]
    assert 'uint64_t a=fingerprint();bDraw();assert(a==fingerprint());' in src
    src=src.replace('uint64_t a=fingerprint();bDraw();assert(a==fingerprint());','memcpy(allPixels,fb,sizeof pixels);uint64_t a=fingerprint();bDraw();assert(memcmp(allPixels,fb,sizeof pixels)==0);')
    Path('VerifyAll.c').write_text(src)
    def check(args):
        p=subprocess.run(args,capture_output=True,text=True,timeout=230)
        if p.returncode:raise RuntimeError(p.stderr[-350:])
        return p.stdout
    flags=['-include','string.h','-ffp-contract=off','-I.','-O3','VerifyAll.c','-lm','-o']
    check(['gcc','-march=native']+flags+['replay'])
    check(['arm-linux-gnueabi-gcc','-static','-march=armv7-a','-mfpu=vfpv3-d16','-mfloat-abi=softfp','-include','fcntl.h','-include','unistd.h']+flags+['replay-arm'])
    def compare(i):
        native=check(['./replay',str(i)]).splitlines()
        arm=check(['qemu-arm','-cpu','cortex-a9','./replay-arm',str(i)]).splitlines()
        assert len(native)==len(arm)==255
        print('Color',i,'identical',sum(a==b for a,b in zip(native,arm)),flush=True)
        return [(a,b) for a,b in zip(native,arm)]
    start=time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(2,len(os.sched_getaffinity(0)))) as pool:
        rows=sum(list(pool.map(compare,range(10))),[])
    dif=[(a,b) for a,b in rows if a!=b]
    Path('/content/all-check.json').write_text(json.dumps(dict(states=len(rows),identical=len(rows)-len(dif),diff=dif,draws=4*len(rows),seconds=round(time.monotonic()-start,2))))
    print('Checked',len(rows),'differences',len(dif),dif[:1],flush=True)
cross()
