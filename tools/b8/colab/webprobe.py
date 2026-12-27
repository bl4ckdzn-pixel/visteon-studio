import os,shutil,subprocess
os.chdir('/content/visteon-br6')
print(shutil.which('emcc'),shutil.which('clang'),shutil.which('wasm-ld'))
print(subprocess.getoutput('apt-cache policy wasi-libc libclang-rt-14-dev-wasm32 clang-14 lld-14 emscripten|grep -E "^\\w|Candidate"').replace('\n',' '))
print(subprocess.getoutput("du -h font.raw b8.raw"))
print(subprocess.getoutput('grep -E "^(static (uint|int|void|double)|#include)" tools/guest_vehicle/preview.c |head -13').replace('\n',' '))
