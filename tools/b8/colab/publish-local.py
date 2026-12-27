from pathlib import Path
import base64, json, hashlib, tempfile
here=Path(__file__).resolve().parent
root=here.parents[2]
folder=root/'docs/b8-lab/qemu5'
base=root/'docs/b8-lab/colab/br7'
dist=root/'dist'
data=base/'web7.gz'
assert hashlib.sha256(data.read_bytes()).hexdigest()=='70fb498ab5903acdf6bf3e1a040bbb8ae1949815acad871c7f3e0f2462c86a43'
b64=lambda f:base64.b64encode(f.read_bytes()).decode()
photos={str(i):'data:image/png;base64,'+b64(next(folder.glob(str(i)+'-*.png'))) for i in [24,25,26,27,28,30,32,33,34,36]}
photos['29']='data:image/png;base64,'+b64(folder/'setup-br.png')
source=(here/'Viewer.html').read_text().replace('__BIN__',b64(data)).replace('__SHOTS__',json.dumps(photos,separators=(',',':')))
dest=dist/'MIB2-Jetta.html'
dest.write_text(source)
print('HTML',hashlib.sha256(dest.read_bytes()).hexdigest())
test=(here/'verify-web.js').read_text()
(base/'test.html').write_text(source.replace("start().catch",test+"\nstart().then(verify).then(result=>{document.title=result}).catch"))
