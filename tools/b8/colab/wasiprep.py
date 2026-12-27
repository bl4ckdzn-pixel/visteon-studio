import os,subprocess,shutil
def prep_web():
    if not shutil.which("clang-14"):
        p=subprocess.run(["apt-get","-y","-qq","--no-install-recommends","install","wasi-libc","clang-14","lld-14","libclang-rt-14-dev-wasm32"],capture_output=True,text=True,env={**os.environ,"DEBIAN_FRONTEND":"noninteractive"},timeout=160)
        if p.returncode:raise RuntimeError(p.stderr[-500:])
    print(shutil.which('clang-14'),shutil.which('wasm-ld-14'))
prep_web()
