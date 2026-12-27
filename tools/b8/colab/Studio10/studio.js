// Browser-only surfaces operate on the same simulation state as the C instruments.
const glass=$('#glass'),rate=$('#rate'),sheet=new Image();
sheet.src='data:image/jpeg;base64,__JETTA__';
glass.style.setProperty('--sheet','url('+sheet.src+')');
function resize(){glass.style.transform='scale('+(canvas.clientWidth/800)+')'}
new ResizeObserver(resize).observe(canvas); resize();
const pict={home:paths[0],car:paths[1],sport:paths[2],mode:paths[3],tint:paths[4],power:paths[5],sim:paths[6],back:'M15 4l-8 8 8 8',next:'M9 4l8 8-8 8',plus:'M4 12h16M12 4v16',edit:'M4 20l1-5L17 3l4 4L9 19z M14 6l4 4',check:'M4 12l5 5L20 6',list:'M7 5h14M7 12h14M7 19h14M3 5h.4M3 12h.4M3 19h.4',radio:'M3 7h18v13H3zM3 7L16 2M13 11h5M13 15h4M10 14a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0',clima:'M12 2v20M9 4l3 3 3-3M9 20l3-3 3 3M3 7l18 10M3 17L21 7M3 11l4-2-1-4M18 19l-1-4 4-2M3 13l4 2-1 4M18 5l-1 4 4 2',fan:'M12 12C-2 7 9-2 13 4L12 12C17-2 26 9 20 13L12 12C26 17 15 26 11 20L12 12C7 26-2 15 4 11Z',save:'M4 3h13l4 4v14H4zM8 3v6h8V3M8 21v-8h9v8',oil:'M6 10h10v8H6zM6 10L2 8v5l4 3M11 9V6M8 6h6M16 11l5-2M21 12v2',fuel:'M3 21h12M5 21V3h8v18M5 10h8M13 13h3v4a2 2 0 0 0 4 0V8l-4-4',reset:'M4 11a8 8 0 1 1 2 7M4 5v6h6',flag:'M5 21V3l14 3-14 6M11 5v4',trash:'M3 6h18M6 6l1 15h10l1-15M9 3h6M10 10v7M14 10v7'};
function icon(k){return k?'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="'+pict[k]+'"/></svg>':''}
function esc(v){return String(v).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function btn(id,text,k='',cls='',label=''){return '<button type="button" data-do="'+id+'" class="'+cls+'"'+(label?' aria-label="'+esc(label)+'"':'')+'>'+icon(k)+text+'</button>'}
const info={car:['Jetta','car',1],fm:['Rádio','radio','fm'],ac:['Clima','clima','ac'],mode:['Condução','mode',4],boost:['Turbo','sport',3],oil:['Óleo','oil',3],power:['Potência','flag',3],rpm:['Giro','sport',3],speed:['Velocidade','sport',8],fuel:['Consumo','fuel',2],cool:['Água','clima',3],g:['Força G','sim',3]};
const favorites=[887,921,947,985,1017,1033,1051,1079,0,0,0,0,0,0,0];
const fresh=()=>({pages:[],hz:60,bank:0,freq:947,stations:favorites.slice(),temp:[21,21],fan:3,ac:true,auto:true,sync:true,air:0,rec:false,visual:''});
const bounded=(v,l,h,f)=>Number.isFinite(v)&&v>=l&&v<=h?v:f;
const prefKey='visteon.studio.v8';
function restore(data){
 const a=fresh();
 try{
  const d=JSON.parse(data);
  for(const k of ['ac','auto','sync','rec'])if(typeof d[k]==='boolean')a[k]=d[k];
  for(const [k,l,h] of [['freq',875,1080],['fan',0,7],['air',0,2],['bank',0,2]])if(Number.isInteger(d[k]))a[k]=bounded(d[k],l,h,a[k]);
  if(d.hz===30)a.hz=30;
  if(typeof d.visual==='string'&&/^[0-9][01][0-9][0-6][01][0-2]$/.test(d.visual))a.visual=d.visual;
  if(Array.isArray(d.temp)&&d.temp.length===2)a.temp=d.temp.map(v=>Math.round(bounded(v,16,30,21)*2)/2);
  if(Array.isArray(d.stations)&&d.stations.length===15)a.stations=d.stations.map(v=>Number.isInteger(v)?bounded(v,875,1080,0):0);
  if(Array.isArray(d.pages))for(const p of d.pages.slice(0,30)){
    if(typeof p?.title!=='string'||!Array.isArray(p.items))continue;
    const items=[...new Set(p.items.filter(k=>typeof k==='string'&&Object.hasOwn(info,k)))].slice(0,4);
    if(items.length)a.pages.push({title:p.title.trim().slice(0,24)||'Meu painel',items})
  }
 }catch{}
 return a
}
function loadOptions(){
 const encoded='STUDIO_OPTIONS_BASE64';
 try{if(encoded.length>25)return restore(new TextDecoder().decode(Uint8Array.from(atob(encoded),v=>v.charCodeAt(0))))}catch{}
 try{return restore(localStorage.getItem(prefKey))}catch{return fresh()}
}
let prefs8=loadOptions(),view='',draft=null,selected=0,fromView='',manual=false,storeStation=false,justSaved=false;
function save8(){
 const s=JSON.stringify(prefs8);
 try{if(window.webkit?.messageHandlers?.studioSave){window.webkit.messageHandlers.studioSave.postMessage(s);return}localStorage.setItem(prefKey,s)}catch{notice('Neste navegador, os ajustes duram apenas até fechar.')}
}
function setActive(){
 document.querySelectorAll('nav button').forEach((b,i)=>b.setAttribute('aria-pressed',String(targets[i]===view)))
}
function paintCar(p){
 if(!sheet.naturalWidth)return;
 const w=sheet.width,h=sheet.height;
 function car(x,y,ww,hh){ctx.drawImage(sheet,0,0,w,Math.floor(h*.485),x,y,ww,hh)}
 function caption(s,x,y,size=20){ctx.font='500 '+size+'px -apple-system, sans-serif';ctx.fillStyle='#f6f7fa';ctx.fillText(s,x,y)}
 ctx.save();
 if(p===1){
   ctx.fillStyle='#050609';ctx.fillRect(275,108,525,284);
   ctx.fillStyle='#000';ctx.fillRect(275,109,525,279);
   car(275,119,525,254);
   caption('Jetta TSI',82,208,26);ctx.fillStyle='#c5c7ce';ctx.fillText('MK6.5',82,240)
 }else if(p===16){
   const slot=(3-Number(sticky[5]))%3,xx=slot?457:12,yy=slot===2?209:50;
   ctx.fillStyle='#040509';ctx.fillRect(xx,yy,slot?329:434,slot?150:310);
   if(slot)car(xx+42,yy+26,245,119);else car(xx+12,yy+48,409,199);
   caption('Jetta TSI',xx+16,yy+23);
   if(!slot)caption('Nenhum registro.',xx+139,yy+270)
 }else if(p===6){
   ctx.fillStyle='#111316';ctx.fillRect(489,251,250,64);ctx.textAlign='right';caption('Jetta MK6.5',724,293,23)
 }else if(p===13){
   ctx.drawImage(sheet,0,h*.494,w,h*.506,12,108,400,204);
   ctx.strokeStyle=palette[engine.stat(3)];ctx.lineWidth=2.8;ctx.shadowBlur=7;ctx.shadowColor=ctx.strokeStyle;ctx.globalAlpha=.13+.096*Number(sticky[2]);
   for(const a of [[18,236,42,227,77,222],[244,220,346,220,389,232]]){ctx.beginPath();ctx.moveTo(a[0],a[1]);ctx.lineTo(a[2],a[3]);ctx.lineTo(a[4],a[5]);ctx.stroke()}
 }else if(p===0||p===9){
   ctx.textAlign='center';ctx.fillStyle='#020305';ctx.fillRect(170,421,460,59);caption('Clima',233,457,20);
   caption('Páginas'+(prefs8.pages.length?'  ·  '+prefs8.pages.length:''),398,457,20);caption('+ Adicionar',563,457,20);
   ctx.fillStyle=palette[engine.stat(3)];ctx.fillRect(351,474,93,2);
   if(p===9)caption('›',754,462,40);
 }
 ctx.restore()
}
function topBar(){return '<div class="top"><span>'+icon('car')+names[engine.stat(2)]+'</span><time>'+time()+'</time><span>21,0 °C</span></div>'}
function time(){return new Date().toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})}
function bar(rows){return '<div class="bar">'+rows.map(a=>btn(...a)).join('')+'</div>'}
function title(s,back='menu',right=''){return '<div class="title">'+btn(back,'','back','','Voltar')+'<span class="nameSlot">'+esc(s)+'</span>'+(right||btn('menu','','home','','Menu'))+'</div>'}
const home=['menu','Menu','home'],toClima=['ac','Clima','clima'],toFM=['fm','Rádio','radio'],create=['new','Adicionar página','plus'];
function fmt(n,d=1){return n.toFixed(d).replace('.',',')}
function mhz(n){return fmt(n/10)}
function drawFM(){
 const p=prefs8;
 let s=topBar()+'<div class="tuner">'+btn('prevFM','','back','','Frequência anterior')+'<span>'+mhz(p.freq)+' MHz</span>'+btn('nextFM','','next','','Próxima frequência')+'</div><div class="sub">'+(manual?'Sintonia manual':storeStation?'Toque na posição que deseja gravar':'FM &nbsp; · &nbsp; Estéreo')+'</div>';
 if(manual)s+='<div class="scale"><input id="dial" type="range" aria-label="Frequência FM" min="875" max="1080" value="'+p.freq+'"><span>87,5</span><span>93</span><span>98</span><span>103</span><span>108</span></div><div class="line">'+btn('yesFM','Confirmar','check','metal')+'</div>';
 else{
  s+='<div class="presets">';
  for(let i=p.bank*5;i<p.bank*5+5;i++){
   const f=p.stations[i];
   s+=btn('station:'+i,'<b>'+ (i+1)+'</b><span>'+(f?mhz(f)+' FM':'Livre')+'</span>','','preset '+(f===p.freq?'on':''))}
  s+='</div><div class="banks">'+[0,1,2].map(i=>btn('bank:'+i,'','',p.bank===i?'live':'','Grupo '+(i+1))).join('')+'</div>'
 }
 return s+bar([['menu','Menu','home'],['listFM','Emissoras','list'],['manual','Manual','sim',manual?'on':''],['storeFM',storeStation?'Cancelar':'Memorizar','save',storeStation?'on':''],['prefs','Ajustes','edit']])
}
function airArt(){
 const p=prefs8;if(!p.fan)return '';
 const pathsAir=[['M266 135Q200 180 92 192','M316 135Q383 180 489 192'],['M259 134Q216 210 224 267','M321 134Q364 210 356 267'],['M209 89Q223 45 243 18','M371 89Q357 45 337 18']];
 return '<svg viewBox="0 0 580 280" class="streams" style="animation-duration:'+(1.85-p.fan*.17)+'s">'+pathsAir[p.air].map((path,i)=>'<path d="'+path+'" stroke="'+(p.temp[i]>=25?'#ff974e':p.ac?'#60c7ff':'#d0d6d9')+'"/>').join('')+'</svg>'
}
function drawAC(){
 const p=prefs8,seat=i=>'<div class="seat">'+btn('heat:'+i,'+','','metal','Aumentar temperatura '+(i?'direita':'esquerda'))+'<strong>'+fmt(p.temp[i])+'°</strong>'+btn('cold:'+i,'−','','metal','Diminuir temperatura '+(i?'direita':'esquerda'))+'</div>';
 return '<div class="split">'+btn('menu','','back','metal','Menu')+'<span>Climatronic</span>'+btn('toggle',p.fan?'Ligado':'Desligado','power','metal '+(p.fan?'on':''))+'</div><div class="clima">'+seat(0)+'<div class="cabin">'+airArt()+'</div>'+seat(1)+'</div><div class="fans">'+btn('slower','−','','metal','Reduzir ventilador')+icon('fan')+Array.from({length:7},(_,i)=>'<i class="'+(i<p.fan?'lit':'')+'"></i>').join('')+btn('faster','+','','metal','Aumentar ventilador')+'</div>'+bar([home,['acOn','A/C','clima',p.ac&&p.fan?'on':''],['auto','AUTO','fan',p.auto&&p.fan?'on':''],['sync','SYNC','sim',p.sync?'on':''],['air',['Frente','Pés','Vidro'][p.air],'next'],['rec','Recircular','reset',p.rec&&p.fan?'on':'']])
}
function adjust(k){
 const s=engine.stat(0),l=engine.stat(1),m=engine.stat(2),r=[.72,.88,1,1.27,1][m];
 const num=(v,u,d=0)=>fmt(v,d)+' <small>'+u+'</small>';
 const readings={speed:num(s,'km/h'),oil:num(86+l*.23*r,'°C'),boost:num(l*.0165*r+s/360,'bar',2),cool:num(88+l*.08,'°C'),power:num(l*1.18*r,'kW'),rpm:num(800+s*(14+4*r)+l*25*r,'rpm'),fuel:num(s/(.8+s*(.045+l*.0008*r)),'km/l',1),g:num(Math.hypot((l-30)*.0075,(s-60)*.005),'g',2),mode:names[m],ac:prefs8.fan?fmt(prefs8.temp[0])+'° · '+fmt(prefs8.temp[1])+'°':'Desligado',fm:mhz(prefs8.freq)+' <small>FM</small>'};
 return k==='car'?'<div class="miniCar"></div>':'<span class="reading">'+icon(info[k][1])+readings[k]+'</span>'
}
function custom(){
 const p=prefs8.pages[selected];
 return topBar()+title(p.title,'pages',btn('edit','Editar','edit'))+'<div class="tiles n'+p.items.length+'">'+p.items.map(k=>btn('widget:'+k,'<span class="tileTitle">'+info[k][0]+'</span>'+adjust(k))).join('')+'</div>'+bar([home,['prior','Anterior','back'],['pages',(selected+1)+' / '+prefs8.pages.length,'list'],['next','Próxima','next'],create])
}
function editor(){
 const choices=Object.entries(info).map(([k,[t,i]])=>btn('pick:'+k,(draft.items.includes(k)?(draft.items.indexOf(k)+1)+' · ':'')+t,draft.items.includes(k)?'':i,'opt '+(draft.items.includes(k)?'selected':''))).join('');
 return topBar()+title(draft.index<0?'Adicionar página':'Editar página','cancel',btn('savePage','Salvar','check'))+'<div class="line"><input id="pageName" aria-label="Nome da página" type="text" maxlength="24" value="'+esc(draft.title)+'" placeholder="Nome da página"><span class="caption">Escolha até 4 itens na ordem desejada</span></div><div class="grid opts">'+choices+'</div>'+bar([['cancel','Cancelar','back'],draft.index<0?['empty','Limpar','reset']:['remove','Excluir','trash'],['savePage','Salvar página','check','on']])
}
function renderView(){
 if(!view)return;
 const p=prefs8;
 let markup='',hint='Use Menu para voltar';
 if(view==='ac'){markup=drawAC();hint='Clima simulado · Mude a saída de ar ao lado de SYNC'}
 if(view==='fm'){markup=drawFM();hint='Rádio simulado · Sem áudio ao vivo'}
 if(view==='listFM'){markup=topBar()+title('Emissoras FM','fm')+'<div class="stack">'+[...new Set(favorites.concat(p.stations))].filter(Boolean).sort((a,b)=>a-b).map(f=>btn('freq:'+f,mhz(f)+' MHz <span>'+(p.freq===f?'Sintonizada':'FM')+'</span>')).join('')+'</div>'+bar([home,toFM,['manual','Manual','sim']]);hint='Frequências de demonstração'}
 if(view==='prefs'){
  const opts=[['pages','Minhas páginas','list'],create,['go:13','Cores','tint'],['go:14','Inicialização','power'],['go:16','Tela Home','home'],['go:8','Simular dados','sim'],toFM,toClima,['hz','Meta de '+p.hz+' fps','sport']];
  markup=topBar()+title('Personalizar')+'<div class="grid">'+opts.map(v=>btn(...v,'metal')).join('')+'</div>'+bar([home,['go:1','Veículo','car'],['go:3','Sport','sport'],['go:4','Modos','mode']]);
  hint='As mudanças são salvas neste dispositivo'
 }
 if(view==='pages'){
  markup=topBar()+title('Minhas páginas','menu',btn(...create))+'<div class="stack">'+(p.pages.length?p.pages.map((q,i)=>btn('page:'+i,esc(q.title)+'<span>'+q.items.length+(q.items.length===1?' item':' itens')+' &nbsp; ›</span>')).join(''):'<div style="text-align:center;margin:50px 0 25px">Combine de 1 a 4 itens na sua primeira página.</div><div class="line">'+btn(...create,'metal')+'</div>')+'</div>'+bar([home,toFM,toClima,['prefs','Personalizar','edit']]);
  hint='Para mudar a ordem dos itens, abra a página e toque em Editar'
 }
 if(view==='editor'){markup=editor();hint='Toque de novo em um item para removê-lo'}
 if(view==='custom'){markup=custom();hint='Toque em um painel para abrir sua tela'}
 if(view==='confirm'){markup=topBar()+title('Excluir página','cancelRemove')+'<div class="line" style="height:180px">Excluir “'+esc(p.pages[selected].title)+'”?</div><div class="line">'+btn('cancelRemove','Cancelar','back','metal')+btn('delete','Excluir página','trash','metal')+'</div>'}
 glass.innerHTML=markup;glass.hidden=false;img.hidden=true;
 $('#tip').textContent=hint;$('#mode').textContent='Simulação local';setActive();
}
function show(v){
 if(!engine)return;
 if(v==='new'||v==='edit'){
  if(v==='new'&&prefs8.pages.length>=30)return notice('Limite de 30 páginas. Edite uma das existentes.');
  draft=v==='new'?{index:-1,title:'Painel '+(prefs8.pages.length+1),items:[]}:{index:selected,title:prefs8.pages[selected].title,items:prefs8.pages[selected].items.slice()};
  v='editor'
 }
 if(v==='custom'&&!prefs8.pages.length)v='pages';
 if(v==='fm'&&view!=='fm'){manual=false;storeStation=false}
 if(!view)prev=engine.page();
 native=0;booting=false;$('#note').hidden=true;
 if([2,3,15,16].includes(engine.page()))engine.change(0);
 view=v;renderView();resize();slide(glass)
}
function slide(el){
 if(!matchMedia('(prefers-reduced-motion: reduce)').matches)el.animate([{opacity:.58},{opacity:1}],{duration:135,easing:'ease-out'})
}
function closeView(){glass.hidden=true;glass.replaceChildren();view='';draft=null}
function finish(v){save8();show(v)}
function action(id){
 let [a,key]=id.split(':'),n=Number(key),p=prefs8;
 if(a==='menu')return go(0);
 if(a==='go')return go(n);
 if(a==='page'){selected=n;return show('custom')}
 if(a==='widget'){const dest=info[key][2];return typeof dest==='number'?go(dest):show(dest)}
 if(a==='pick'){
   const ix=draft.items.indexOf(key);
   if(ix>=0)draft.items.splice(ix,1);else if(draft.items.length<4)draft.items.push(key);else return notice('Escolha no máximo quatro itens.');
   return renderView()
 }
 if(a==='savePage'){
   if(!draft.items.length)return notice('Escolha pelo menos um item.');
   const title=draft.title.trim();if(!title){$('#pageName').focus();return notice('Dê um nome à página.')}
   selected=draft.index<0?p.pages.length:draft.index;
   p.pages[selected]={title,items:draft.items.slice()};draft=null;return finish('custom')
 }
 if(a==='cancel')return show(draft.index<0?'pages':'custom');
 if(a==='empty'){draft.items=[];return renderView()}
 if(a==='remove')return show('confirm');
 if(a==='cancelRemove')return show('editor');
 if(a==='delete'){p.pages.splice(selected,1);selected=0;draft=null;return finish('pages')}
 if(a==='prior'||a==='next'){selected=(selected+p.pages.length+(a==='prior'?-1:1))%p.pages.length;return show('custom')}
 if(['ac','fm','prefs','pages','edit','new','listFM'].includes(a))return show(a);
 if(a==='hz'){p.hz=p.hz===60?30:60;resetMeter()}
 if(a==='bank')p.bank=n;
 if(a==='freq'){p.freq=n;return finish('fm')}
 if(a==='manual'){if(view!=='fm')show('fm');manual=!manual;storeStation=false}
 if(a==='yesFM')manual=false;
 if(a==='storeFM'){manual=false;storeStation=!storeStation}
 if(a==='station'){
   if(storeStation||!p.stations[n]){p.stations[n]=p.freq;storeStation=false;notice('Frequência salva na posição '+(n+1))}
   else p.freq=p.stations[n]
 }
 if(a==='prevFM'||a==='nextFM'){
   const step=a==='nextFM'?1:-1;
   if(manual)p.freq=875+(p.freq-875+step+206)%206;
   else {const f=[...new Set(p.stations.concat(favorites))].filter(Boolean).sort((a,b)=>step*(a-b));p.freq=f.find(t=>step*(t-p.freq)>0)||f[0]}
 }
 if(a==='sync'){p.sync=!p.sync;if(p.sync)p.temp[1]=p.temp[0]}
 if(a==='heat'||a==='cold'){
  p.temp[n]=Math.min(30,Math.max(16,p.temp[n]+(a==='heat'?.5:-.5)));
  if(n===1)p.sync=false;
  if(p.sync)p.temp[1]=p.temp[0]
 }
 if(a==='toggle')p.fan=p.fan?0:3;
 if(a==='rec'||a==='acOn'){p.fan=p.fan||3;const k=a==='rec'?'rec':'ac';p[k]=!p[k]}
 if(a==='auto'){p.auto=!p.auto||!p.fan;if(p.auto){p.fan=3;p.air=0;p.ac=true}}
 if(a==='air'){p.air=(p.air+1)%3;p.auto=false;p.fan=p.fan||3}
 if(a==='slower'||a==='faster'){p.fan=Math.min(7,Math.max(0,p.fan+(a==='faster'?1:-1)));p.auto=false}
 save8();renderView()
}
glass.addEventListener('click',e=>{const b=e.target.closest('button[data-do]');if(b)action(b.dataset.do)});
glass.addEventListener('input',e=>{
 if(e.target.id==='pageName')draft.title=e.target.value.slice(0,24);
 if(e.target.id==='dial'){prefs8.freq=+e.target.value;$('.tuner span').textContent=mhz(prefs8.freq)+' MHz';save8()}
});
$('#addPage').onclick=()=>show('new');$('#customize').onclick=()=>show('prefs');
let sw=0,swY=0;
glass.addEventListener('touchstart',e=>{sw=e.touches[0].clientX;swY=e.touches[0].clientY},{passive:true});
glass.addEventListener('touchend',e=>{
 if(!['custom','fm'].includes(view)||view==='fm'&&manual)return;
 const x=e.changedTouches[0].clientX-sw,y=e.changedTouches[0].clientY-swY;
 if(Math.abs(x)<48||Math.abs(x)<Math.abs(y)*1.2)return;
 if(e.cancelable)e.preventDefault();if(view==='custom')action(x<0?'next':'prior');else action('bank:'+((prefs8.bank+(x<0?1:2))%3))
},{passive:false});
let frameClock=0,meterStart=0,ticks=0,msTick=0,renderCount=0;
function resetMeter(){meterStart=last=frameClock=performance.now();ticks=0;rate.textContent='— fps'}
function animate(now){
 requestAnimationFrame(animate);
 if(document.hidden||now<frameClock-.8)return;
 const interval=1000/prefs8.hz;
 frameClock=now-frameClock>interval?now+interval:frameClock+interval;
 ticks++;
 if(now-meterStart>=1000){
   rate.textContent=Math.round(ticks*1000/(now-meterStart))+' fps';meterStart=now;ticks=0;
   const clock=glass.querySelector('time');if(clock)clock.textContent=time();
 }
 const p=engine.page(),active=!view&&!native&&[2,3,15,16].includes(p);
 if(!active&&now-last<500)return;
 const dt=Math.max(0,Math.min(1,(now-last)/1000));last=now;
 engine.update(dt);
 if(active){draw();renderCount++}
}
document.addEventListener('visibilitychange',resetMeter);
