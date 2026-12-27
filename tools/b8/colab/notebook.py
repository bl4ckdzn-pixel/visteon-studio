# Execute in the project to regenerate the single-user, offline input notebook.
from pathlib import Path
import base64, hashlib, json, ast, zipfile
here=Path(__file__).resolve().parent
project=here.parents[2]
d=project/'docs/b8-lab/colab'
release=d/'br7'
snapshot=d/'visual-br7.zip'
source=snapshot.read_bytes()
assert hashlib.sha256(source).hexdigest()=='85e585c490c437e6b48bd755263f8d54520f70d59c4f99cd3b09f5a5f1a64c58'
with zipfile.ZipFile(snapshot) as z:
 assert len(z.namelist())==12 and z.testzip() is None
 assert all('..' not in Path(name).parts and not name.startswith('/') for name in z.namelist())
checks=json.loads((release/'all-check.json').read_text())
assert checks['states']==checks['identical']==2550 and not checks['diff']
cells=[]
def cell(kind,body,collapsed=False):
 meta={'cellView':'form'} if collapsed else {}
 row={'cell_type':kind,'metadata':meta,'source':body.splitlines(keepends=True),'id':'mib2-'+str(len(cells))}
 if kind=='code':
  ast.parse(body)
  row.update(execution_count=None,outputs=[])
 cells.append(row)
def md(text):cell('markdown',text)
def code(text,hide=False):cell('code',text,hide)
md("""# Visteon Studio · Jetta MIB2
## Verificação visual BR7
Escolha **Ambiente de execução → Executar tudo** em uma sessão CPU nova do Colab. A comparação usa até dois processos de emulação ARM em paralelo. O teste nativo distribui as dez cores entre os núcleos permitidos.
 
Os 12 arquivos de entrada já estão incluídos. Este caderno é privado e contém seus recursos gráficos de teste. Ele grava somente na máquina virtual em /content e instala ferramentas de compilação nessa sessão Linux. Não requer Google Drive, Mac conectado ou telefone.

A simulação reproduz o painel de 800 × 480. Valores de condução, consumo, óleo e turbo são fictícios. O sistema da central, os serviços de rádio, uma conexão real com o carro e o CarPlay ficam fora destes testes.""")
encoded=base64.b64encode(source).decode()
code("""#@title 1. Conferir o pacote de entrada
from pathlib import Path
import os,base64,hashlib
assert Path('/content').is_dir(), 'Use este caderno no Google Colab.'
os.chdir('/content')
packed=base64.b64decode('''"""+'\n'.join(encoded[n:n+128] for n in range(0,len(encoded),128))+"""''')
assert hashlib.sha256(packed).hexdigest()=='85e585c490c437e6b48bd755263f8d54520f70d59c4f99cd3b09f5a5f1a64c58'
Path('/content/visual-br7.zip').write_bytes(packed)
print('Entrada conferida · 12 arquivos')
""",True)
for name,caption in [('verify','2. Testar o desenho das telas no Linux e gerar 36 capturas'),('armcheck','3. Comparar as 36 imagens com o ARM Cortex-A9 emulado'),('fullcheck','4. Verificar 2.550 combinações de tela, perfil, cor e carga')]:
 code('#@title '+caption+'\n'+(here/(name+'.py')).read_text(),True)
md('## Resultado da sua execução\nConfirme as comparações abaixo e escolha uma tela para ampliar. As duas verificações precisam passar para gerar o pacote de imagens e relatórios.')
code('''#@title 5. Conferir o relatório e preparar os resultados
from pathlib import Path
import json,zipfile
d=Path('/content')
report=json.loads((d/'all-check.json').read_text())
samples=json.loads((d/'arm-results.json').read_text())
assert report["identical"]==report["states"]==2550 and not report["diff"],report
assert samples["pixel_identical"]==samples["frames"]==36 and not samples["diff"],samples
archive=d/'MIB2-Visual.zip'
with zipfile.ZipFile(archive,'a') as z:
 for name in ('arm-results.json','all-check.json'):
  if name not in z.namelist():z.write(d/name,name)
print('2.550 combinações passaram. As 36 imagens são idênticas nas duas plataformas.')
print('Para salvar, abra Arquivos e baixe MIB2-Visual.zip.')
''')
code('''#@title 6. Navegar pelas capturas
from IPython.display import display,Image
import ipywidgets as widgets
frames=sorted((Path('/content/visteon-br7/frames')).glob('*.png'))
def show_frame(tela):
 display(Image(filename=str(tela),width=800))
widgets.interact(show_frame,tela=widgets.Dropdown(options=[(f.stem,f) for f in frames],value=frames[5],description='Tela'))
''')
notebook={'nbformat':4,'nbformat_minor':5,'metadata':{'kernelspec':{'name':'python3','display_name':'Python 3','language':'python'},'colab':{'name':'Visteon-MIB2.ipynb','provenance':[]}},'cells':cells}
dest=project/'dist/Visteon-MIB2.ipynb'
dest.write_text(json.dumps(notebook,ensure_ascii=False,separators=(',',':')))
assert not any(x in dest.read_text() for x in ['/Users/', 'user.library-', 'eyJhbGciOiJIUzI1NiIs'])
print(dest.name,len(cells),hashlib.sha256(dest.read_bytes()).hexdigest())
with zipfile.ZipFile(release/'MIB2-Visual.zip') as r,zipfile.ZipFile(project/'dist/MIB2-Resultados.zip','w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
 for name in r.namelist():z.writestr(name,r.read(name))
 for name in ('arm-results.json','all-check.json'):z.write(release/name,name)

