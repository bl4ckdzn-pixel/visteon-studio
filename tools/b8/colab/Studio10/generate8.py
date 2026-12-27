from pathlib import Path
s=Path("web.html").read_text()
def edit(a,b):
 global s
 assert a in s,a
 s=s.replace(a,b)
edit('</style>',Path('extra.css').read_text()+'\n</style>')
edit('<small id="kind">','<div id="editBar"><span id="rate" title="Taxa de ciclos da interface">— fps</span><button id="customize">Personalizar</button><button id="addPage">＋ Adicionar página</button></div><small id="kind">')
edit('<div id="cover">','<div id="glass" hidden></div><div id="cover">')
edit("const labels=", "const labels=")
edit("const palette=",'''labels.splice(1,0,'Rádio','Clima');targets.splice(1,0,'fm','ac');
const palette=''')
edit("  if(native||!engine)return;","  if(view||native||!engine)return;")
edit("  $('#desc').textContent=names", "  if(force||p!==lastPage)$('#desc').textContent=names")
edit("    sticky=bits;", "    sticky=bits;if(prefs8.visual!==bits){prefs8.visual=bits;save8()}")
edit("  ctx.putImageData(frame,0,0);","  ctx.putImageData(frame,0,0);paintCar(p);")
edit(" if(p===-1)", " if(typeof p==='string')return show(p);\n if(p===-1)")
edit(" native=0;img.hidden=true;booting=false;$('#note').hidden=true;engine.change(p);draw(true)"," closeView();native=0;img.hidden=true;booting=false;$('#note').hidden=true;engine.change(p);draw(true);slide(canvas)")
edit("function shot(id){","function shot(id){\n if(id===24)return show('fm');")
edit(" prev=engine.page();const next=engine.press(x,y);draw(true);",""" prev=engine.page();
 if((prev===0||prev===9)&&y>=420){
    if(x>=162&&x<311)return show('ac');
    if(x>=311&&x<483)return show('pages');
    if(x>=483&&x<650)return show('new');
    if(prev===9&&x>685)return show(prefs8.pages.length?'custom':'pages')
 }
 if(prev===6&&y>=250&&y<317)return go(1);
 const next=engine.press(x,y);draw(true);if(prev!==engine.page())slide(canvas);""")
s=s[:s.index('function animate()')]+s[s.index("document.addEventListener('keydown'"):]
edit("keydown',e=>{","keydown',e=>{if(e.target?.tagName==='INPUT')return;")
edit(' const gz=',' await sheet.decode();\n paths.splice(1,0,pict.radio,pict.clima);\n const gz=')
edit("let prefs='008610';try{prefs=localStorage.getItem('visteon.sim.v7')||prefs}catch(e){}","let prefs='008610';try{prefs=prefs8.visual||localStorage.getItem('visteon.sim.v7')||prefs}catch(e){}")
edit("last=performance.now();setInterval(animate,85)",'resetMeter();requestAnimationFrame(animate)')
edit('start().catch',Path("studio.js").read_text()+'\nstart().catch')
edit("Toque em Veículo para mudar a cor do carro","Toque em Veículo para ver seu Jetta")
edit("Toque em Veículo ou abra a segunda página","Abra Páginas ou toque na seta para ver mais")
Path('web8.html').write_text(s)
