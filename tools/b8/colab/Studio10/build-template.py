from pathlib import Path
import json
exec(Path('generate8.py').read_text())
s=Path("web8.html").read_text()
D={}
for f in ['locale.tsv','studio-strings.tsv']:
 for row in Path(f).read_text().splitlines():
  k,*v=row.split('|');D[k]=v
edit('<span id="rate"', '<select aria-label="Idioma" id="langs"><option value="0">PT-BR</option><option value="1">EN</option><option value="2">ES</option></select><span id="rate"')
edit('<section>', '<input type="file" id="music" accept="audio/*" hidden><section>')
edit("const shots=__SHOTS__;","")
edit('let engine,ram,native=0,prev=0','let engine,ram,native=0,prev=0')
edit("  ctx.putImageData(frame,0,0);paintCar(p);","  ctx.putImageData(frame,0,0);if(force)translate($('footer'));")
s=s[:s.index('function paintCar(p)')]+s[s.index('function topBar()'):]
s=s[:s.index('function shot(id)')]+s[s.index('function press(e)'):]
edit(' if(native)return pick(native,x,y);','')
s=s[:s.index(' if((prev===0||prev===9)')]+''' if((prev===0||prev===9)&&y>=420){
    if(x>=64&&x<143)return show('lang');
    if(x>=143&&x<300)return show('ac');
    if(x>=300&&x<462)return show('pages');
    if(x>=462&&x<690)return show('new')
 }
 if(prev===0&&x<200&&y>=32&&y<227)return show('fm');
 if(prev===6&&y>=249&&y<316)return show('ac');
 if(prev===1&&x>280&&y>110&&y<390)return show('extra');
 if(prev===13&&y<=68&&x>=545){return show('lights')}
 if(prev===13&&y<104&&x<92)return go(9);
 if(prev===9&&x>=600&&y>=227&&y<420)return show('setup');
 '''+s[s.index('const next=engine.press'):]
edit(" if(next)shot(({1:24,2:25,4:27,5:26,9:28,16:29})[next]);"," if(next)show(({1:'fm',2:'media',4:'app',5:'phone',9:'sound',16:'setup'})[next]||'app');")
edit(" let markup='',hint=", " let markup=layers(),hint=")
edit(" glass.innerHTML=markup;glass.hidden=false;img.hidden=true;"," glass.innerHTML=markup;glass.hidden=false;img.hidden=true;if(view==='ac')drawCabin();translate(glass);")
edit("$('#tip').textContent=hint;$('#mode').textContent='Simulação local';","$('#tip').textContent=t(hint);$('#mode').textContent=t('Simulação local');")
edit(" if(a==='menu')return", " if(routeExtra(a,key))return;\n if(a==='menu')return")
edit("const fresh=()=>({pages:[]","const fresh=()=>({lang:0,eq:[65,0,0,0,0],pages:[]")
edit("  if(d.hz===30)", "  if([0,1,2].includes(d.lang))a.lang=d.lang;\n  if(Array.isArray(d.eq)&&d.eq.length===5)a.eq=d.eq.map((v,i)=>bounded(v,i?-10:0,i?10:100,a.eq[i]));\n  if(d.hz===30)")
edit(" $('#cover').hidden=true;", " language(prefs8.lang);setSound();$('#cover').hidden=true;")
edit("$('#mode').textContent='Simulação local'","$('#mode').textContent=t('Simulação local')")
edit("Toque em Veículo para ver seu Jetta","Abra Climatronic para ajustar as duas zonas")
edit(" $('#desc').textContent=names", " $('#desc').textContent=names") if " $('#desc').textContent=names" in s else None
edit("' km/h   ·   Carga '", "' km/h   ·   '+t('Carga do motor')+' '")
edit("'   ·   Pausa'","'   ·   '+t('Pausa')")
edit("r=[.72,.88,1,1.27,1][m]","r=engine.factor()")
edit("['go:16','Tela Home','home']","['extra','Mais funções','list']")
edit("['go:16','Tela Home','home']","['extra','Mais funções','list']") if "['go:16','Tela Home','home']" in s else None
edit("$('#note').textContent=t;","$('#note').textContent=translateNote(t);")
edit('const pict=', 'const translateNote=label=>t(label);\nconst pict=')
edit("return '<div class=\"title\">'","return '<div class=\"title\">'")
edit("esc(s)+'</span>'","esc(s)+'</span>'")
edit("if([2,3,15,16].includes(engine.page()))engine.change(0);","if([2,3,15,16].includes(engine.page()))engine.change(0);")
edit("function draw(force=false){","function draw(force=false){")
edit("start().catch",Path("layers.js").read_text().replace('__DICT__',json.dumps(D,ensure_ascii=False,separators=(',',':')))+'\nstart().catch')
edit(" if(view==='lang')return", """ if(view==='lights')return s+title('Iluminação ambiente','backLights')+'<div class="stack">'+['Manual','Automático','Desligada'].map((v,i)=>btn('setLight:'+i,v,(engine.stat(8)?2:+sticky[1])===i?'check':'')).join('')+'</div>'+bar([home,toClima,['go:13','Cores','tint']]);
 if(view==='lang')return""")
edit(" if(a==='music'){",""" if(a==='backLights'){go(13);return true}
 if(a==='setLight'){
   go(13);
   if(+key===2){engine.press(488,244);engine.press(679,34)}
   else engine.press(+key===0?691:478,245);
   draw(true);return true
 }
 if(a==='music'){""")
edit("const api=await WebAssembly.instantiate","const api=await WebAssembly.instantiate")
edit("go(17);booting=true;","go(17);booting=true;")
edit("document.addEventListener('visibilitychange',resetMeter);","""document.addEventListener('visibilitychange',resetMeter);
let dragging=false,pointerX=0,pointerY=0,cancelNext=false;
canvas.style.touchAction='none';
canvas.onpointerdown=e=>{pointerX=e.clientX;pointerY=e.clientY;cancelNext=false;dragging=engine&&engine.page()===13&&(e.clientY-canvas.getBoundingClientRect().top)/canvas.clientHeight>0.64&&((e.clientY-canvas.getBoundingClientRect().top)/canvas.clientHeight<.81)};
canvas.onpointermove=e=>{
 if(!dragging||!e.buttons)return;
 const x=Math.floor((e.clientX-canvas.getBoundingClientRect().left)*800/canvas.clientWidth);
 if(x>=88&&x<718){engine.press(x,346);draw(true);cancelNext=true}
};
canvas.onpointerup=e=>{
 if(!dragging&&engine&&[0,9].includes(engine.page())&&Math.abs(e.clientX-pointerX)>46&&Math.abs(e.clientY-pointerY)<60){cancelNext=true;go(e.clientX<pointerX?9:0)}
 dragging=false;
};
canvas.onpointercancel=()=>dragging=false;
canvas.onclick=e=>{if(cancelNext){cancelNext=false;return}press(e)};""")
Path("web10.html").write_text(s)
