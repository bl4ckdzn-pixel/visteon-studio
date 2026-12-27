from pathlib import Path
import hashlib, html, re, tempfile, subprocess, base64, json
root = Path(__file__).resolve().parents[3]
lab = root/'docs/b8-lab'
f = lab/'colab/br10/final'
report = lab/'qemu10f.log'
src = lab/'qemu10'
out = root/'dist/Galeria-MIB2-BR10.html'
labels = 'Status do veículo|Iluminação ambiente|Rádio FM|Climatronic|Painel personalizado|Adicionar página|Personalizar|Menu principal|Monitor de desempenho|Configurações|Consumidores de conforto|Ajustes do veículo|Mapa de demonstração|Trânsito|Car-Net|Som|Think Blue!|Destinos|Mídia|Tela de abertura|Perfil de condução|Idioma|Telefone'.split('|')
natives = {'menu-pt':'Menu principal','40-menu-2':'Outras funções','02-veiculo':'Status do veículo','clima':'Climatronic','temp':'Temperatura sincronizada','12-painel':'Monitor de desempenho','56-laptimer':'Cronômetro','58-volta':'Tempo por volta','03-modos':'Seleção de perfil','04-eco':'Eco','05-comfort':'Comfort','06-normal':'Normal','07-sport':'Sport','08-individual':'Individual','09-motor':'Configuração individual','10-viagem':'Computador de viagem','fm-mib':'Rádio FM','editor':'Adicionar página','pagina':'Turbo e óleo','42-cores':'Cores','45-automatico':'Cor por perfil','47-inicializacao':'Tela de abertura','52-abertura':'Boas-vindas','53-home':'Disposição de painéis','16-simulacao':'Dados simulados','24-radio':'Rádio nativo','25-media':'Mídia','26-phone':'Telefone','27-app':'App-Connect','28-som':'Som','30-volume':'Volume','31-balanco':'Balanço','32-equalizador':'Equalizador','33-display':'Tela','34-telefone':'Opções de telefone','35-bluetooth':'Bluetooth','36-app-info':'Informações de conexão','37-carnet':'Car-Net','38-navegacao':'Navegação','39-transito':'Trânsito','retorno-final':'Retorno ao menu'}
def image(file):
 data=file.read_bytes()
 assert data.startswith(b'\xff\xd8')
 return 'data:image/jpeg;base64,'+base64.b64encode(data).decode()
def group(name,records):
 return '<section id="'+name+'">'+''.join('<button><img loading="lazy" src="'+image(pic)+'" alt="'+html.escape(title)+'"><span>'+html.escape(title)+'</span></button>' for title,pic in records)+'</section>'
studio=group('Studio',[(label,f/('studio%d.jpg'%i)) for i,label in enumerate(labels)])
log=report.read_text(errors='replace')
assert 'testB8TouchRoutes\x27 passed' in log or re.search('testB8TouchRoutes.*passed',log)
records=re.findall('^B8 (\\S+) (-?\\d+) (-?\\d+)',log,re.M)
assert len(records)>90 and records[-1][0]=='retorno-final'
proof=[]
for name,page,layer in records:
 assert re.fullmatch('[A-Za-z0-9-]+',name)
 path=src/(name+'.ppm')
 data=path.read_bytes()
 assert data.startswith(b'P6\n800 480\n255\n') and len(data)==1152015 and path.stat().st_mtime >= (f/'launch.time').stat().st_mtime
 proof.append(dict(step=name,native=page,mib2=layer,sha256=hashlib.sha256(data).hexdigest()))
(f/'quadros-verificados.json').write_text(json.dumps(proof,indent=2))
with tempfile.TemporaryDirectory() as folder:
 tmp=Path(folder)
 for i,k in enumerate(natives):
  assert k in [r[0] for r in records]
  (tmp/(str(i)+'.ppm')).symlink_to(src/(k+'.ppm'))
 subprocess.run(['/opt/homebrew/bin/ffmpeg','-loglevel','error','-threads','1','-filter_threads','1','-start_number','0','-i',str(tmp/'%d.ppm'),'-q:v','2','-threads','1','-start_number','0',str(tmp/'%d.jpg')],check=True)
 guest=group('QEMU',[(v,tmp/(str(i)+'.jpg')) for i,v in enumerate(natives.values())])
template='''<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Jetta TSI • Galeria BR10</title>
<style>*{box-sizing:border-box}body{font:16px -apple-system,BlinkMacSystemFont,Arial,sans-serif;margin:0;background:#090c11;color:#f5f7ff}main{max-width:1470px;margin:auto;padding:22px 4vw}h1{font-size:clamp(24px,3vw,42px);margin:12px 0 8px;letter-spacing:-1px}p{color:#b7c2ce;max-width:76ch;line-height:1.45}nav{display:flex;gap:8px;position:sticky;top:0;background:#090c11;padding:12px 0;border-bottom:1px solid #32363d;flex-wrap:wrap}button,a,input{font:inherit;color:inherit;border:1px solid #343943;border-radius:6px;background:#12161d;padding:10px 14px;cursor:pointer;text-decoration:none}a{margin-left:auto}input{width:190px;cursor:text}button[aria-pressed=true],button:hover{background:#243952;border-color:#7fbaf8}section{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(360px,100%),1fr));gap:18px;padding:12px 0 60px}section button{padding:0;overflow:hidden;text-align:left}img{width:100%;display:block}span{display:block;padding:12px 15px}dialog{border:1px solid #424753;border-radius:10px;background:#11151a;color:white;padding:8px;max-width:96vw}dialog::backdrop{background:#000d}dialog img{max-width:86vw;width:auto;max-height:74vh;margin:auto}dialog footer{display:flex;align-items:center;justify-content:space-between;gap:6px;margin-top:8px}dialog span{padding:6px}[hidden]{display:none!important}</style>
<main><h1>Jetta TSI · Galeria BR10</h1><p>Capturas feitas no Mac. Selecione uma tela para ampliar. Use as setas para navegar e Esc para fechar.</p>
<nav><button data-tab="Studio">Studio · 23</button><button data-tab="QEMU">QEMU · 41</button><input type="search" placeholder="Buscar tela" aria-label="Buscar tela"><a href="MIB2-Jetta.html">Abrir simulador ↗</a></nav>
<p id="detail"></p>__CAPTURES__<dialog><img alt=""><footer><button id="prev">←</button><span></span><button id="next">→</button><button id="close">Fechar</button></footer></dialog></main>
<script>
const q=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)],dlg=q('dialog');let tab='Studio',visible=[],selected=0;
function filter(){const norm=v=>v.normalize('NFD').replace(/[\\u0300-\\u036f]/g,'').toLowerCase();const key=norm(q('input').value);for(let b of all('[data-tab]'))b.setAttribute('aria-pressed',String(b.dataset.tab===tab));for(let s of all('section'))s.hidden=s.id!==tab;visible=all('#'+tab+' button').filter(b=>!(b.hidden=!norm(b.innerText||b.textContent).includes(key)));q('#detail').textContent=visible.length?(tab==='Studio'?'Prévia interativa. Inclui mapa de demonstração e áudio de arquivos locais.':'Interface do sistema 5532 emulado. As telas de rádio, Bluetooth e App-Connect dependem de periféricos. As imagens não comprovam conexão com o veículo.'):'Nenhuma tela encontrada.'}
function show(i){selected=(i+visible.length)%visible.length;const pic=visible[selected].querySelector('img');q('dialog img').src=pic.src;q('dialog img').alt=pic.alt;q('dialog span').textContent=pic.alt;if(!dlg.open)dlg.showModal()}
all('section button').forEach(b=>b.onclick=()=>show(visible.indexOf(b)));all('[data-tab]').forEach(b=>b.onclick=()=>{tab=b.dataset.tab;filter()});q('input').oninput=filter;q('#prev').onclick=()=>show(selected-1);q('#next').onclick=()=>show(selected+1);q('#close').onclick=()=>dlg.close();dlg.onkeydown=e=>{if(e.key==='ArrowLeft')show(selected-1);if(e.key==='ArrowRight')show(selected+1)};filter();
</script></html>'''
htmlout=template.replace('QEMU · 41','QEMU · '+str(len(natives))).replace('__CAPTURES__',studio+guest)
assert htmlout.count('data:image/jpeg;')==len(natives)+len(labels)
out.write_text(htmlout)
print('Galeria',len(labels),len(natives),'rotas',len(records),out.stat().st_size)

