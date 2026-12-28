"""Package the local display simulator in one HTML document, without an ARM image."""
from pathlib import Path
import argparse, gzip, base64, json, subprocess, sys, tempfile
parser=argparse.ArgumentParser()
parser.add_argument('output',type=Path)
parser.add_argument('--demos', action='store_true',
                    help='Also build Climatizacao.html and Aquecimento.html beside the main simulator')
parser.add_argument('--assets',type=Path,default=Path('emulator/b8-lab/ui23'))
parser.add_argument('--zig',default='third_party/rcd330-noname-mods/extracted/zig/zig')
args=parser.parse_args()
if args.demos and args.output.name.lower() in ('climatizacao.html', 'aquecimento.html'):
    parser.error('Choose a main output distinct from the two demo files')
here=Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
from build_jetta_display import volume_art
subprocess.run(["swift",str(here/"DiscoverArt.swift"),str(args.assets)],check=True)
def packed(file):
    return base64.b64encode(gzip.compress(file.read_bytes(),compresslevel=1,mtime=0)).decode()
with tempfile.TemporaryDirectory() as d:
    module=Path(d)/'display.wasm'
    subprocess.run([args.zig,'cc','-I'+str(args.assets),'-Iemulator/b8-lab','-DVST_PQ_DIALS',
        '-DVST_UI21','-DVST_UI22','-DVST_UI23','-target','wasm32-wasi','-mexec-model=reactor',
        '-O2','-s',str(here/'web23.c'),'-o',str(module),'-lm'],check=True)
    data=[packed(module)]+[packed(args.assets/name) for name in ('arm.raw','font.raw','media5532.raw')]
    data.append(base64.b64encode(gzip.compress(volume_art(),mtime=0)).decode())
    template=(here/'web23.html').read_text()
    html = template.replace('/*ASSETS*/[]', json.dumps(data))
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(html)
    if args.demos:
        for name, tour in [('Climatizacao', 'todas'), ('Aquecimento', 'bancos')]:
            demo = html.replace('<body>', f'<body data-tour="{tour}">', 1)
            args.output.with_name(name + '.html').write_text(demo)
