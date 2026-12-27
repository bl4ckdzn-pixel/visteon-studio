from pathlib import Path
import base64,hashlib,gzip
here=Path(__file__).resolve().parent
mac=here.name=='colab'
raw=here.parents[2]/'docs/b8-lab/colab/br10/web10.gz' if mac else Path('/tmp/web10.gz')
photo=here/'Jetta65.jpg' if mac else Path('/tmp/jetta.jpg')
assert hashlib.sha256(gzip.decompress(raw.read_bytes())).hexdigest()=='4756d0e94833b200b82208150971d461e1ac02b5852222cc19efb7369c36c293'
assert hashlib.sha256(photo.read_bytes()).hexdigest()=='66be8fe5dd45e02c85980b0191ebb1b74a6625e46d7db21b483a3b0e03e6e4ee'
def encode(p):return base64.b64encode(p.read_bytes()).decode()
data=(here/'web10.html').read_text().replace('__BIN__',encode(raw)).replace('__JETTA__',encode(photo))
out=here.parents[2]/'dist/MIB2-Jetta.html' if mac else Path('/mnt/data/MIB2-Jetta-Studio.html')
out.write_text(data)
print(out,hashlib.sha256(out.read_bytes()).hexdigest())
